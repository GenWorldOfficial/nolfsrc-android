// ----------------------------------------------------------------------- //
//
// MODULE  : p6_botnav.cpp
//
// PURPOSE : Package P6 (MODERN.md), M-P6-19: the ways through a level, for
//           bots.
//
//           No multiplayer level says where one can walk, so the game finds
//           out.  From where players come in and where things lie, it stands
//           a person in thought on a grid of 64 units (32 in doorways and
//           the like), and tries each of the
//           eight ways on from there: walking, falling, or by a jump, onto
//           a ledge or over a gap.  Ladders are climbed through in thought.
//           Doors that open count as open.  (No lifts: the one there is in the
//           multiplayer levels, in Abduction, goes up to a closed shaft.)
//
//           That takes a level some seconds of work, done a few milliseconds
//           in each update while the game goes on, and then kept in the
//           folder Routes, by a number made from what stands in the level.
//
//           Then bots ask for routes (P6BotNav_Ask).  One search goes on at
//           a time, a part of it in each update.  A way where bots got stuck
//           is dear for a while, and after some times closed.
//
//           The native port only (NOLF_NATIVE).
//
// ----------------------------------------------------------------------- //

#include "stdafx.h"

#ifdef NOLF_NATIVE

#include <mmsystem.h>
#include "ServerUtilities.h"
#include "ContainerCodes.h"
#include "Door.h"
#include "object/p6_botnav.h"

namespace
{
	const float c_fGrid  = 32.0f;			// (every second line of it, but for narrow places)
	const float c_fOff   = 0.37f;			// off the lines that levels are built on: a ray in the very plane of a
											// wall's edge hits what is not there
	const float c_fHalf  = 53.1f;			// of a person's height
	const float c_fWide  = 25.0f;			// ..and width
	const float c_fClimb = 32.5f;			// a stair
	const float c_fHop   = 82.0f;			// onto this he jumps
	const float c_fDrop  = 250.0f;			// a fall from 300 hurts
	const float c_fLeap  = 150.0f;			// over a gap, from spot to spot
	const float c_fFar   = 185.0f;			// ..and to lower ground
	const float c_fRung  = 40.0f;

	const uint32 c_nMagic = 0x3954524e;		// "NRT9": change it with anything here that changes the ways
	const uint32 c_nWork  = 4;				// milliseconds in an update, to work them out
	const int    c_nLooks = 6000;			// spots looked at in an update, to search

	enum { c_nMost = 60000, c_nCells = 16384, c_nBots = 15, c_nFails = 64, c_nNone = 0xffff };

	struct Spot
	{
		int16  x, y, z;
		uint8  bLadder, bFails;				// (somebody got stuck on the way on from here)
		uint16 aTo[8];						// the grid's eight ways: to where
		uint8  aKind[8];
		uint16 nMore;						// other ways: the first of them
		uint16 nCell;						// the next one in the same cell of the table
	};
	struct More { uint16 nTo, nNext; uint32 nKind; };

	template <class T> struct List			// (of plain things)
	{
		T*  p;
		int n, nRoom;
		void Clear() { n = 0; }
		int  Add(const T& t)
		{
			if (n == nRoom)
			{
				nRoom = nRoom ? nRoom * 2 : 1024;
				p = (T*)realloc(p, nRoom * sizeof(T));
			}
			p[n] = t;
			return n++;
		}
		void Room(int nNew)
		{
			if (nNew > nRoom)
			{
				nRoom = nNew;
				p = (T*)realloc(p, nRoom * sizeof(T));
			}
			n = nNew;
		}
	};

	struct Open  { float f; uint16 nSpot; };
	struct Known { float f; uint16 nFrom, nTime; };
	struct Fail  { uint16 nFrom, nTo; int nTimes; float fTill; };
	struct Ask   { bool bAsks, bDone, bElse; uint16 nFrom, nTo; int n; uint16* p; };

	enum { AT_START, AT_FLOOD, AT_LADDERS, AT_DONE };

	List<Spot>    s_Spots;
	List<More>    s_More;
	List<HOBJECT> s_Ladders;
	List<int>     s_Part;							// which spots belong together (while the ways are worked out)
	List<int>     s_Places;						// the spots of the places
	List<LTVector> s_Starts;						// everybody's, whatever is played
	uint16 s_aCells[c_nCells];
	int    s_nWide = 1;							// the grid: every second line, or every fourth in a huge level
	int    s_nAt = AT_START, s_nSeed, s_nNext, s_nThing, s_nStitch;
	uint32 s_nLevel;							// the number of the file
	float  s_fWorked;
	Fail   s_aFails[c_nFails];

	Ask         s_aAsks[c_nBots];
	int         s_nAsker = -1, s_nLastAsker;
	uint16      s_nTime;
	List<Open>  s_Open;
	List<Known> s_Known;

	const int c_aX[8] = { 1, 1, 0, -1, -1, -1, 0, 1 }, c_aZ[8] = { 0, 1, 1, 1, 0, -1, -1, -1 };

	LTVector V(float x, float y, float z) { return LTVector(x, y, z); }
	LTVector At(const Spot& s) { return LTVector(s.x + c_fOff, (float)s.y, s.z + c_fOff); }
	float  Line(int g) { return g * c_fGrid + c_fOff; }

	LTBOOL Solid(HOBJECT hObj, void*)
	{
		return !IsCharacter(hObj) && !IsCharacterHitBox(hObj) && g_pLTServer->GetObjectType(hObj) != OT_CONTAINER && !IsKindOf(hObj, "Body") && !P6BotNav_Opens(hObj);
	}

	bool Hits(const LTVector& a, const LTVector& b, LTVector* pAt = LTNULL) { return P6BotNav_Hits(a, b, pAt); }

	int Cell(int gx, int gz) { return (int)(((uint32)gx * 73856093u ^ (uint32)gz * 19349663u) % c_nCells); }

	int Find(int gx, int gz, float y, float fNear)
	{
		int x = gx * (int)c_fGrid, z = gz * (int)c_fGrid;
		for (int n = s_aCells[Cell(gx, gz)]; n != c_nNone; n = s_Spots.p[n].nCell)
		{
			const Spot& s = s_Spots.p[n];
			if (s.x == x && s.z == z && !s.bLadder && fabs(s.y - y) < fNear)
				return n;
		}
		return -1;
	}

	int NewSpot(const LTVector& v, bool bLadder)
	{
		if (s_Spots.n >= c_nMost)
			return -1;
		Spot s;
		memset(&s, 0, sizeof(s));
		s.x = (int16)floor(v.x);
		s.y = (int16)floor(v.y + 0.5f);
		s.z = (int16)floor(v.z);
		s.bLadder = bLadder;
		s.nMore = s.nCell = c_nNone;
		for (int i = 0; i < 8; i++)
			s.aTo[i] = c_nNone;
		return s_Spots.Add(s);
	}

	int Stand(int gx, int gz, float y)
	{
		int n = Find(gx, gz, y, 22.0f);
		if (n < 0)
		{
			n = NewSpot(V(Line(gx), y, Line(gz)), false);
			if (n >= 0)
			{
				int c = Cell(gx, gz);
				s_Spots.p[n].nCell = s_aCells[c];
				s_aCells[c] = (uint16)n;
			}
		}
		return n;
	}

	void Also(int nFrom, int nTo, int nKind)
	{
		if (nFrom < 0 || nTo < 0 || s_More.n >= c_nNone - 1)
			return;
		More m;
		m.nTo = (uint16)nTo;
		m.nKind = nKind;
		m.nNext = s_Spots.p[nFrom].nMore;
		s_Spots.p[nFrom].nMore = (uint16)s_More.Add(m);
	}

	bool Bad(const LTVector& v)
	{
		ContainerCode e = GetContainerCode(g_pLTServer, v - V(0, 20.0f, 0));
		return IsLiquid(e) || e == CC_ENDLESS_FALL || e == CC_ELECTRICITY || e == CC_POISON_GAS;
	}

	// The middle of one who stands under here; not above the ray's start
	bool Floor(const LTVector& vFrom, float fDown, float* pY)
	{
		LTVector vHit;
		if (!Hits(vFrom, vFrom - V(0, fDown, 0), &vHit))
			return false;
		*pY = vHit.y + c_fHalf;
		return true;
	}

	// Is there room for him?
	bool Fits(const LTVector& v)
	{
		static const float aUp[3] = { -c_fHalf + c_fClimb + 4.0f, 5.0f, c_fHalf - 8.0f };
		for (int i = 0; i < 3; i++)
		{
			LTVector m = v + V(0, aUp[i], 0);
			if (Hits(m - V(c_fWide, 0, 0), m + V(c_fWide, 0, 0)) || Hits(m - V(0, 0, c_fWide), m + V(0, 0, c_fWide)))
				return false;
		}
		return !Hits(v, v + V(0, c_fHalf - 1.0f, 0));
	}

	// ..for all of the box he is, to its corners
	bool FitsAll(const LTVector& v)
	{
		for (int i = -2; i <= 2; i++)
		{
			LTVector m = v + V(0, i * 26.0f, 0);
			if (Hits(m - V(24.3f, 0, 24.3f), m + V(24.3f, 0, 24.3f)) || Hits(m - V(24.3f, 0, -24.3f), m + V(24.3f, 0, -24.3f)))
				return false;
		}
		return Fits(v);
	}

	// ..and all the way from a to b, through the air
	bool Clear(const LTVector& a, const LTVector& b, float fFeet)
	{
		LTVector d = b - a;
		d.y = 0.0f;
		if (d.MagSqr() < 1.0f)
			d = V(1, 0, 0);
		d.Norm();
		LTVector s(d.z * 22.0f, 0.0f, -d.x * 22.0f), f(0, -c_fHalf + fFeet, 0), h(0, c_fHalf - 6.0f, 0);
		return !Hits(a + f, b + f) && !Hits(a + h, b + h) && !Hits(a + s, b + s) && !Hits(a - s, b - s) &&
			!Hits(a + f + s, b + f + s) && !Hits(a + f - s, b + f - s);
	}

	// Along the floor, up and down stairs and slopes
	bool Walks(const LTVector& vFrom, float x, float z, float* pY)
	{
		LTVector d(x - vFrom.x, 0.0f, z - vFrom.z), v = vFrom;
		float    fLen = d.Mag();
		int      nSteps = (int)(fLen / 23.0f) + 1;
		d *= 1.0f / fLen;
		LTVector s(d.z * c_fWide, 0.0f, -d.x * c_fWide), vLow(0, -c_fHalf + c_fClimb + 4.0f, 0), vHigh(0, c_fHalf - 8.0f, 0);

		for (int i = 0; i < nSteps; i++)
		{
			LTVector t = v + d * (fLen / nSteps), vFront = t + d * c_fWide;
			if (Hits(v + vLow, vFront + vLow) || Hits(v + vHigh, vFront + vHigh) || Hits(t - s, t + s))
				return false;
			if (!Floor(t + V(0, 10.0f, 0), c_fHalf + 10.0f + c_fClimb + 10.0f, &t.y) || t.y - v.y > c_fClimb || Bad(t))
				return false;
			v = t;
		}
		*pY = v.y;
		return Fits(v);
	}

	// By a fall or a jump to that column: how, or BOTWAY_NONE
	int Leaps(const LTVector& vFrom, float x, float z, float* pY)
	{
		float    fLen = (float)sqrt((x - vFrom.x) * (x - vFrom.x) + (z - vFrom.z) * (z - vFrom.z));
		float    fRoom = c_fHop + 6.0f;				// how far up he can jump here
		LTVector t(x, 0.0f, z), vHit;

		if (Hits(vFrom, vFrom + V(0, c_fHalf + fRoom, 0), &vHit))
			fRoom = vHit.y - vFrom.y - c_fHalf;
		t.y = vFrom.y - c_fHalf + (fRoom > c_fClimb ? fRoom : c_fClimb);
		if (!Floor(t, t.y - (vFrom.y - c_fHalf) + c_fDrop, &t.y) || Bad(t) || !Fits(t))
			return BOTWAY_NONE;

		float fUp = t.y - vFrom.y;
		if (fLen > c_fLeap && fUp > -20.0f)
			return BOTWAY_NONE;

		// Straight over, and down there, with nothing bad or deep before it;
		// if that will not do, by a jump
		if (fLen < 135.0f && fUp < -c_fClimb && Clear(vFrom, V(x, vFrom.y, z), c_fClimb + 4.0f) && Clear(V(x, vFrom.y, z), t, 4.0f))
		{
			LTVector m = (vFrom + V(x, vFrom.y, z)) * 0.5f;
			if (fLen < 100.0f || (Floor(m, c_fHalf + c_fDrop, &m.y) && !Bad(m)))
			{
				*pY = t.y;
				return BOTWAY_DROP;
			}
		}
		float fTop = (fUp > 0.0f ? fUp : 0.0f) + (fRoom < fUp + 12.0f ? 3.0f : 12.0f);
		if (fTop > fRoom)
			return BOTWAY_NONE;
		LTVector a = vFrom + V(0, fTop, 0), b(x, a.y, z);
		if (!Clear(a, b, 2.0f) || Hits(b, t))
			return BOTWAY_NONE;
		*pY = t.y;
		return BOTWAY_JUMP;
	}

	// A doorway or a passage, that the grid's lines may miss
	bool Narrow(const LTVector& v)
	{
		for (int i = 0; i < 4; i++)
		{
			LTVector d = V(c_aX[i] * (i & 1 ? 57.0f : 80.0f), 0, c_aZ[i] * (i & 1 ? 57.0f : 80.0f));
			if (Hits(v, v + d) && Hits(v, v - d))
				return true;
		}
		return false;
	}

	void Expand(int n)
	{
		LTVector v = At(s_Spots.p[n]);
		int      gx = (int)floor(v.x / c_fGrid + 0.5f), gz = (int)floor(v.z / c_fGrid + 0.5f);

		if (s_Spots.p[n].bLadder)
			return;
		for (int i = 0; i < 8; i++)
		{
			if (s_Spots.p[n].aTo[i] != c_nNone)
				continue;

			// The next one of the grid, or halfway there in a narrow place
			float y;
			int   nKind = BOTWAY_NONE, x = 0, z = 0, k;
			bool  bHalf = ((gx | gz) & (2 * s_nWide - 1)) != 0;
			for (k = 0; k < 2 && nKind == BOTWAY_NONE; k++)
			{
				int nStep = (k == 0) != bHalf ? 2 * s_nWide : s_nWide;
				x = gx + nStep * c_aX[i];
				z = gz + nStep * c_aZ[i];
				if (Walks(v, Line(x), Line(z), &y) && (!((x | z) & (2 * s_nWide - 1)) || Narrow(V(Line(x), y, Line(z)))))
					nKind = BOTWAY_WALK;
			}
			for (k = 1; k <= 2 && nKind == BOTWAY_NONE && !bHalf; k++)
			{
				if (k * 2.0f * s_nWide * c_fGrid * (i & 1 ? 1.4143f : 1.0f) > c_fFar)
					break;
				x = gx + 2 * k * s_nWide * c_aX[i];
				z = gz + 2 * k * s_nWide * c_aZ[i];
				nKind = Leaps(v, Line(x), Line(z), &y);
			}
			if (nKind == BOTWAY_NONE)
				continue;
			int nTo = Stand(x, z, y);
			if (nTo < 0 || nTo == n)
				continue;
			s_Spots.p[n].aTo[i] = (uint16)nTo;
			s_Spots.p[n].aKind[i] = (uint8)nKind;
			// (walking goes both ways)
			if (nKind == BOTWAY_WALK && fabs(y - v.y) < c_fClimb && s_Spots.p[nTo].aTo[i ^ 4] == c_nNone)
			{
				s_Spots.p[nTo].aTo[i ^ 4] = (uint16)n;
				s_Spots.p[nTo].aKind[i ^ 4] = BOTWAY_WALK;
			}
		}
	}

	// All ways on from a spot, one after the other
	bool Next(int n, int* pAt, int* pTo)
	{
		const Spot& s = s_Spots.p[n];
		while (*pAt < 8)
			if ((*pTo = s.aTo[(*pAt)++]) != c_nNone)
				return true;
		int m = *pAt == 8 ? s.nMore : *pAt - 9;
		if (m == c_nNone)
			return false;
		*pTo = s_More.p[m].nTo;
		*pAt = s_More.p[m].nNext + 9;
		return true;
	}

	// Which spots belong together, so that one gets from each to each and back
	// (Tarjan's way to find that)
	void Parts()
	{
		List<int> Low = { 0 }, Num = { 0 }, At = { 0 }, Path = { 0 }, Stack = { 0 };
		int nNum = 0, nPart = 0, i;
		Low.Room(s_Spots.n);
		Num.Room(s_Spots.n);
		At.Room(s_Spots.n);
		s_Part.Room(s_Spots.n);
		for (i = 0; i < s_Spots.n; i++)
		{
			Num.p[i] = At.p[i] = 0;
			s_Part.p[i] = -1;
		}
		for (i = 0; i < s_Spots.n; i++)
		{
			if (Num.p[i])
				continue;
			Path.Add(i);
			Stack.Add(i);
			Num.p[i] = Low.p[i] = ++nNum;
			while (Path.n)
			{
				int n = Path.p[Path.n - 1], nTo;
				if (Next(n, &At.p[n], &nTo))
				{
					if (!Num.p[nTo])
					{
						Path.Add(nTo);
						Stack.Add(nTo);
						Num.p[nTo] = Low.p[nTo] = ++nNum;
					}
					else if (s_Part.p[nTo] < 0 && Num.p[nTo] < Low.p[n])
						Low.p[n] = Num.p[nTo];
					continue;
				}
				Path.n--;
				if (Path.n && Low.p[n] < Low.p[Path.p[Path.n - 1]])
					Low.p[Path.p[Path.n - 1]] = Low.p[n];
				if (Low.p[n] == Num.p[n])
				{
					int k;
					do
					{
						k = Stack.p[--Stack.n];
						s_Part.p[k] = nPart;
					} while (k != n);
					nPart++;
				}
			}
		}
		free(Low.p);
		free(Num.p);
		free(At.p);
		free(Path.p);
		free(Stack.p);
	}

	// From here to spots of other parts, off the grid's eight ways
	void Stitch(int n)
	{
		if (s_Spots.p[n].bLadder)
			return;
		LTVector v = At(s_Spots.p[n]);
		int      gx = (int)floor(v.x / c_fGrid + 0.5f), gz = (int)floor(v.z / c_fGrid + 0.5f), nDone = 0;
		for (int i = -4; i <= 4; i++)
			for (int j = -4; j <= 4; j++)
				for (int m = s_aCells[Cell(gx + i, gz + j)]; m != c_nNone && nDone < 2; m = s_Spots.p[m].nCell)
				{
					if (s_Part.p[m] == s_Part.p[n])
						continue;
					LTVector t = At(s_Spots.p[m]);
					float    x = t.x - v.x, z = t.z - v.z, y;
					if (x * x + z * z > c_fLeap * c_fLeap || t.y - v.y > c_fHop || t.y - v.y < -c_fDrop || P6BotNav_Kind(n, m) != BOTWAY_NONE)
						continue;
					int nKind = Walks(v, t.x, t.z, &y) && fabs(y - t.y) < 8.0f ? BOTWAY_WALK : Leaps(v, t.x, t.z, &y);
					if (nKind == BOTWAY_NONE || fabs(y - t.y) > 8.0f)
						continue;
					Also(n, m, nKind);
					nDone++;
				}
	}

	// From anywhere to the grid
	void Seed(const LTVector& v)
	{
		int gx = (int)floor(v.x / c_fGrid), gz = (int)floor(v.z / c_fGrid);
		for (int i = 1 - 2 * s_nWide; i <= 2 * s_nWide; i++)
			for (int j = 1 - 2 * s_nWide; j <= 2 * s_nWide; j++)
			{
				float y;
				if (((gx + i) | (gz + j)) & (2 * s_nWide - 1))
					continue;
				if (Walks(v, Line(gx + i), Line(gz + j), &y))
					Stand(gx + i, gz + j, y);
			}
	}

	void Begin()
	{
		s_Spots.Clear();
		s_More.Clear();
		memset(s_aCells, 0xff, sizeof(s_aCells));
		s_nSeed = s_nNext = s_nThing = 0;
		s_nStitch = -1;
	}

	// A ladder is a volume before the wall.  Where in it is there room to go
	// up?  Then rungs of spots there, and the ways on and off.
	void Ladder(HOBJECT hObj)
	{
		LTVector p, d;
		g_pLTServer->GetObjectPos(hObj, &p);
		g_pLTServer->GetObjectDims(hObj, &d);

		float    fTop = p.y + d.y + c_fHalf, fLow;
		LTVector vCol;
		float    fBest = 0.0f, fFrom = 0.0f;
		bool     bTop = false;			// (all the way: no need to look on)
		for (int nOff = 0; nOff <= 6 && !bTop; nOff++)
			for (int i = 0; i < (nOff ? 8 : 1) && !bTop; i++)
			{
				LTVector v((float)floor(p.x) + c_aX[i] * nOff * 8.0f + c_fOff, 0.0f, (float)floor(p.z) + c_aZ[i] * nOff * 8.0f + c_fOff);
				if (fabs(v.x - p.x) > d.x + 22.0f || fabs(v.z - p.z) > d.z + 22.0f)
					continue;
				if (!Floor(V(v.x, p.y - d.y + 40.0f, v.z), 160.0f, &fLow))
					fLow = p.y - d.y + c_fHalf;
				float y = fLow;
				while (y < fTop && FitsAll(V(v.x, y, v.z)))
					y += 20.0f;
				if (y - fLow > fBest + 30.0f)
				{
					fBest = y - fLow;
					vCol = v;
					fFrom = fLow;
					bTop = y >= fTop;
				}
			}
		if (fBest < 60.0f)
			return;

		int   nLast = -1, nRungs = (int)(fBest / c_fRung) + 1;
		float fEnd = fFrom + fBest < fTop ? fFrom + fBest - 20.0f : fTop;
		int   aDone[64], nDone = 0;
		for (int r = 0; r <= nRungs; r++)
		{
			float y = fFrom + r * c_fRung;
			if (y > fEnd)
				y = fEnd;
			LTVector v(vCol.x, y, vCol.z);
			int n = NewSpot(v, true);
			if (n < 0)
				return;
			if (nLast >= 0)
			{
				Also(nLast, n, BOTWAY_LADDER);
				Also(n, nLast, BOTWAY_LADDER);
			}
			nLast = n;

			int gx = (int)floor(v.x / c_fGrid + 0.5f), gz = (int)floor(v.z / c_fGrid + 0.5f);
			gx &= ~1;
			gz &= ~1;
			for (int i = -4; i <= 4; i += 2)
				for (int j = -4; j <= 4; j += 2)
				{
					LTVector t(Line(gx + i), 0.0f, Line(gz + j));
					if ((t.x - v.x) * (t.x - v.x) + (t.z - v.z) * (t.z - v.z) > 115.0f * 115.0f)
						continue;
					if (!Floor(V(t.x, y, t.z), c_fHalf + 26.0f, &t.y) || fabs(t.y - y) > 26.0f || !Fits(t) || Bad(t))
						continue;
					float fOver = (t.y > y ? t.y : y) + 3.0f;
					if (!Clear(V(v.x, fOver, v.z), V(t.x, fOver, t.z), 4.0f))
						continue;
					int nTo = Stand(gx + i, gz + j, t.y);
					bool bNew = nTo >= 0;
					for (int k = 0; k < nDone; k++)
						bNew &= aDone[k] != nTo;
					if (!bNew || nDone >= 64)
						continue;
					aDone[nDone++] = nTo;
					Also(n, nTo, BOTWAY_LADDER);
					Also(nTo, n, BOTWAY_LADDER);
				}
			if (y >= fEnd)
				break;
		}
	}

	bool IsDoor(HOBJECT hObj)
	{
		return IsKindOf(hObj, "Door") && !IsKindOf(hObj, "Switch") && !IsKindOf(hObj, "Breakable") && !IsKindOf(hObj, "WorldModelDebris");
	}

	// What stands in this level: ladders, and a number for it all
	void LookRound()
	{
		uint32 nSum = 0, nAll = 0;
		s_Ladders.Clear();
		s_Starts.Clear();
		for (int n = 0; n < 2; n++)
			for (HOBJECT h = n ? g_pLTServer->GetNextInactiveObject(LTNULL) : g_pLTServer->GetNextObject(LTNULL); h;
				h = n ? g_pLTServer->GetNextInactiveObject(h) : g_pLTServer->GetNextObject(h))
			{
				LTVector p;
				uint16   nCode = 0;
				g_pLTServer->GetObjectPos(h, &p);
				if (g_pLTServer->GetObjectType(h) == OT_CONTAINER && g_pLTServer->GetContainerCode(h, &nCode) && nCode == CC_LADDER)
					s_Ladders.Add(h);
				else if (IsDoor(h))
					p = ((Door*)g_pLTServer->HandleToObject(h))->P6ClosedPos();
				else if (IsKindOf(h, "GameStartPoint"))
				{
					LTVector v = p + V(0, 5.0f, 0);
					if (Floor(v, 1000.0f, &v.y))
						s_Starts.Add(v);
				}
				else
					continue;
				// (in whatever order they come)
				uint32 k = (uint32)(int)floor(p.x + 0.5f) * 2654435761u ^ (uint32)(int)floor(p.y + 0.5f) * 40503u ^ (uint32)(int)floor(p.z + 0.5f) * 2246822519u;
				nSum += k ^ (k >> 15);
				nAll++;
			}
		s_nLevel = nSum * 31u + nAll;
	}

	void FileName(char* s) { sprintf(s, "Routes\\%08x.way", s_nLevel); }

	bool Load()
	{
		char   sName[64];
		uint32 aHead[4];
		FileName(sName);
		FILE* f = fopen(sName, "rb");
		if (!f)
			return false;
		bool bOk = fread(aHead, 4, 4, f) == 4 && aHead[0] == c_nMagic && aHead[1] == s_nLevel && aHead[2] <= c_nMost && aHead[3] < c_nNone;
		if (bOk)
		{
			s_Spots.Room(aHead[2]);
			s_More.Room(aHead[3]);
			bOk = fread(s_Spots.p, sizeof(Spot), aHead[2], f) == aHead[2] && fread(s_More.p, sizeof(More), aHead[3], f) == aHead[3];
		}
		fclose(f);
		memset(s_aCells, 0xff, sizeof(s_aCells));
		// (nothing in it is believed that would lead outside)
		for (int n = 0; bOk && n < s_Spots.n; n++)
		{
			Spot& s = s_Spots.p[n];
			s.bFails = 0;
			for (int i = 0; i < 8; i++)
				bOk &= s.aTo[i] == c_nNone || s.aTo[i] < s_Spots.n;
			bOk &= s.nMore == c_nNone || s.nMore < s_More.n;
			if (!s.bLadder)
			{
				int c = Cell((int)floor(s.x / c_fGrid + 0.5f), (int)floor(s.z / c_fGrid + 0.5f));
				s.nCell = s_aCells[c];
				s_aCells[c] = (uint16)n;
			}
		}
		for (int m = 0; bOk && m < s_More.n; m++)
			bOk &= s_More.p[m].nTo < s_Spots.n && (s_More.p[m].nNext == c_nNone || s_More.p[m].nNext < m);
		if (!bOk)
		{
			s_Spots.Clear();
			s_More.Clear();
			memset(s_aCells, 0xff, sizeof(s_aCells));
		}
		return bOk;
	}

	void Save()
	{
		char   sName[64];
		uint32 aHead[4] = { c_nMagic, s_nLevel, (uint32)s_Spots.n, (uint32)s_More.n };
		FileName(sName);
		CreateDirectory("Routes", LTNULL);
		FILE* f = fopen(sName, "wb");
		if (!f)
			return;
		bool bOk = fwrite(aHead, 4, 4, f) == 4 && fwrite(s_Spots.p, sizeof(Spot), s_Spots.n, f) == (size_t)s_Spots.n &&
			fwrite(s_More.p, sizeof(More), s_More.n, f) == (size_t)s_More.n;
		fclose(f);
		if (!bOk)
			remove(sName);
	}

	// ------------------------------------------------------------------- //

	void Push(float f, int n)
	{
		Open o;
		o.f = f;
		o.nSpot = (uint16)n;
		int i = s_Open.Add(o);
		while (i > 0 && s_Open.p[(i - 1) / 2].f > f)
		{
			s_Open.p[i] = s_Open.p[(i - 1) / 2];
			i = (i - 1) / 2;
		}
		s_Open.p[i] = o;
	}

	Open Pop()
	{
		Open oTop = s_Open.p[0], o = s_Open.p[--s_Open.n];
		int  i = 0;
		while (true)
		{
			int c = 2 * i + 1;
			if (c >= s_Open.n)
				break;
			if (c + 1 < s_Open.n && s_Open.p[c + 1].f < s_Open.p[c].f)
				c++;
			if (s_Open.p[c].f >= o.f)
				break;
			s_Open.p[i] = s_Open.p[c];
			i = c;
		}
		if (s_Open.n > 0)
			s_Open.p[i] = o;
		return oTop;
	}

	float Far(int a, int b)
	{
		const Spot& p = s_Spots.p[a], & q = s_Spots.p[b];
		float x = (float)(p.x - q.x), y = (float)(p.y - q.y), z = (float)(p.z - q.z);
		return (float)sqrt(x * x + y * y + z * z);
	}

	void Try(int nBot, int nFrom, int nTo, int nKind, int nGoal)
	{
		// Longer than it is: what is awkward; what bots got stuck at; and a
		// little of anything, another for each bot, so that they do not all go
		// the same way
		float f = Far(nFrom, nTo);
		if (nKind == BOTWAY_DROP)			f += 60.0f;
		else if (nKind == BOTWAY_JUMP)		f += 130.0f;
		else if (nKind == BOTWAY_LADDER)	f = f * 1.8f + 15.0f;
		uint32 h = (((uint32)nTo >> 3) * 2654435761u) ^ ((uint32)(nBot + 1) * 40503u);
		f *= 1.0f + 0.5f * ((h >> 11) & 255) / 255.0f;
		for (int i = 0; i < c_nFails && s_Spots.p[nFrom].bFails; i++)
		{
			const Fail& b = s_aFails[i];
			if (b.nTimes && b.nFrom == nFrom && b.nTo == nTo)
			{
				if (b.nTimes >= 4)
					return;
				if (b.fTill > g_pLTServer->GetTime())
					f += 1500.0f;
			}
		}
		f += s_Known.p[nFrom].f;

		Known& k = s_Known.p[nTo];
		if (k.nTime == s_nTime && k.f <= f)
			return;
		k.nTime = s_nTime;
		k.nFrom = (uint16)nFrom;
		k.f = f;
		Push(f + Far(nTo, nGoal), nTo);
	}

	void Search()
	{
		if (s_nAsker < 0)
		{
			for (int i = 1; i <= c_nBots && s_nAsker < 0; i++)
				if (s_aAsks[(s_nLastAsker + i) % c_nBots].bAsks)
					s_nAsker = (s_nLastAsker + i) % c_nBots;
			if (s_nAsker < 0)
				return;
			s_nLastAsker = s_nAsker;
			if (s_Known.n != s_Spots.n || ++s_nTime == 0)
			{
				s_Known.Room(s_Spots.n);
				memset(s_Known.p, 0, s_Spots.n * sizeof(Known));
				s_nTime = 1;
			}
			s_Open.Clear();
			int n = s_aAsks[s_nAsker].nFrom;
			s_Known.p[n].nTime = s_nTime;
			s_Known.p[n].nFrom = c_nNone;
			s_Known.p[n].f = 0.0f;
			Push(0.0f, n);
		}

		Ask& a = s_aAsks[s_nAsker];
		int  nFound = -1;
		for (int i = 0; i < c_nLooks && s_Open.n > 0; i++)
		{
			Open o = Pop();
			int  n = o.nSpot;
			if (n == a.nTo)
			{
				nFound = n;
				break;
			}
			if (o.f > s_Known.p[n].f + Far(n, a.nTo) + 1.0f)		// (a better way there was found since)
				continue;
			const Spot& s = s_Spots.p[n];
			for (int k = 0; k < 8; k++)
				if (s.aTo[k] != c_nNone)
					Try(s_nAsker, n, s.aTo[k], s.aKind[k], a.nTo);
			for (int m = s.nMore; m != c_nNone; m = s_More.p[m].nNext)
				Try(s_nAsker, n, s_More.p[m].nTo, s_More.p[m].nKind, a.nTo);
		}
		if (nFound < 0 && s_Open.n > 0)
			return;

		// There is none: but now it is known where he can get to, so to one of
		// the places there, the less near the better, or to any spot
		for (int i = 0; nFound < 0 && a.bElse && i < 60; i++)
		{
			int n = i < 40 ? (s_Places.n ? s_Places.p[GetRandom(0, s_Places.n - 1)] : -1) : GetRandom(0, s_Spots.n - 1);
			if (n >= 0 && n != a.nFrom && s_Known.p[n].nTime == s_nTime && s_Known.p[n].f > 900.0f - i * 15.0f)
				nFound = n;
		}

		a.n = 0;
		if (nFound >= 0)
		{
			int n, nAll = 0;
			for (n = nFound; n != c_nNone; n = s_Known.p[n].nFrom)
				nAll++;
			a.p = (uint16*)realloc(a.p, nAll * sizeof(uint16));
			a.n = nAll;
			for (n = nFound; n != c_nNone; n = s_Known.p[n].nFrom)
				a.p[--nAll] = (uint16)n;
		}
		a.bAsks = false;
		a.bDone = true;
		s_nAsker = -1;
	}
}

bool P6BotNav_Opens(HOBJECT hObj)
{
	if (!IsDoor(hObj))
		return false;
	Door* pDoor = (Door*)g_pLTServer->HandleToObject(hObj);
	if (pDoor->IsLocked() || pDoor->P6Flags() & DF_STARTOPEN)		// (as it stands, then: Castle's drawbridges)
		return false;
	if (IsKindOf(hObj, "RotatingDoor"))		// (hinged ones are of those)
		return true;
	LTVector d;
	g_pLTServer->GetObjectDims(hObj, &d);
	return d.y > 30.0f && (pDoor->P6OpenPos() - pDoor->P6ClosedPos()).Mag() > 40.0f;
}

bool P6BotNav_Hits(const LTVector& vFrom, const LTVector& vTo, LTVector* pAt, HOBJECT* phWhat)
{
	IntersectQuery q;
	IntersectInfo  i;
	q.m_From     = vFrom;
	q.m_To       = vTo;
	q.m_Flags    = IGNORE_NONSOLID | INTERSECT_OBJECTS | INTERSECT_HPOLY;
	q.m_FilterFn = Solid;
	if (!g_pLTServer->IntersectSegment(&q, &i))
		return false;
	if (pAt)
		*pAt = i.m_Point;
	if (phWhat)
		*phWhat = i.m_hObject;
	return true;
}

void P6BotNav_Level()
{
	s_nAt = AT_START;
	s_nAsker = -1;
	s_Spots.Clear();
	s_More.Clear();
	s_Known.Clear();
	s_Places.Clear();
	memset(s_aFails, 0, sizeof(s_aFails));
	for (int i = 0; i < c_nBots; i++)
		P6BotNav_Forget(i);
}

void P6BotNav_Update(const LTVector* pPlaces, int nPlaces)
{
	if (s_nAt == AT_DONE)
	{
		if (!s_Places.n)
			for (int i = 0; i < nPlaces; i++)
				s_Places.Add(P6BotNav_Near(pPlaces[i]));
		Search();
		return;
	}

	uint32 nBegan = timeGetTime();
	if (s_nAt == AT_START)
	{
		memset(s_aCells, 0xff, sizeof(s_aCells));
		LookRound();
		s_fWorked = g_pLTServer->GetTime();
		if (Load())
		{
			s_nAt = AT_DONE;
			g_pLTServer->CPrint("Bots know the ways here: %d spots", s_Spots.n);
			return;
		}
		s_nWide = 1;
		Begin();
		s_nAt = AT_FLOOD;
	}
	while (timeGetTime() - nBegan < c_nWork)
	{
		if (s_Spots.n >= c_nMost && s_nWide == 1)
		{
			s_nWide = 2;
			Begin();
		}
		else if (s_nSeed < nPlaces + s_Starts.n)
		{
			Seed(s_nSeed < nPlaces ? pPlaces[s_nSeed] : s_Starts.p[s_nSeed - nPlaces]);
			s_nSeed++;
		}
		else if (s_nNext < s_Spots.n)
			Expand(s_nNext++);
		else if (s_nThing < s_Ladders.n)
			Ladder(s_Ladders.p[s_nThing++]);
		else if (s_nStitch < 0)
		{
			Parts();
			s_nStitch = 0;
		}
		else if (s_nStitch < s_Spots.n)
			Stitch(s_nStitch++);
		else
		{
			s_nAt = AT_DONE;
			Save();
			g_pLTServer->CPrint("Bots have found the ways here: %d spots, in %.0f seconds", s_Spots.n, g_pLTServer->GetTime() - s_fWorked);
			break;
		}
	}
}

bool P6BotNav_Ready() { return s_nAt == AT_DONE && s_Spots.n > 0; }

int P6BotNav_Near(const LTVector& v, bool bAny)
{
	int   gx = (int)floor(v.x / c_fGrid + 0.5f), gz = (int)floor(v.z / c_fGrid + 0.5f), nBest = -1;
	float fBest = 1e9f;

	for (int i = -4; i <= 4; i++)
		for (int j = -4; j <= 4; j++)
			for (int n = s_aCells[Cell(gx + i, gz + j)]; n != c_nNone; n = s_Spots.p[n].nCell)
			{
				LTVector t = At(s_Spots.p[n]), d = t - v;
				if (fabs(d.x) > 5.0f * c_fGrid || fabs(d.z) > 5.0f * c_fGrid || fabs(d.y) > 70.0f)
					continue;
				d.y *= 3.0f;
				float f = d.MagSqr();
				if (f >= fBest || (!bAny && (Hits(v, t) || Hits(v - V(0, 18.0f, 0), t - V(0, 18.0f, 0)))))
					continue;
				fBest = f;
				nBest = n;
			}
	return nBest;
}

LTVector P6BotNav_Pos(int n)
{
	return n >= 0 && n < s_Spots.n ? At(s_Spots.p[n]) : LTVector(0, 0, 0);
}

int P6BotNav_Kind(int nFrom, int nTo)
{
	if (nFrom < 0 || nFrom >= s_Spots.n)
		return BOTWAY_NONE;
	const Spot& s = s_Spots.p[nFrom];
	for (int i = 0; i < 8; i++)
		if (s.aTo[i] == nTo)
			return s.aKind[i];
	for (int m = s.nMore; m != c_nNone; m = s_More.p[m].nNext)
		if (s_More.p[m].nTo == nTo)
			return s_More.p[m].nKind;
	return BOTWAY_NONE;
}

void P6BotNav_Ask(int nBot, int nFrom, int nTo, bool bElse)
{
	P6BotNav_Forget(nBot);
	Ask& a = s_aAsks[nBot];
	if (nFrom < 0 || nTo < 0 || nFrom >= s_Spots.n || nTo >= s_Spots.n)
		a.bDone = true;
	else
	{
		a.nFrom = (uint16)nFrom;
		a.nTo = (uint16)nTo;
		a.bAsks = true;
		a.bElse = bElse;
	}
}

int P6BotNav_Answer(int nBot, uint16* pSpots, int nMost)
{
	Ask& a = s_aAsks[nBot];
	if (!a.bDone)
		return a.bAsks ? -1 : 0;
	a.bDone = false;
	int n = a.n < nMost ? a.n : nMost;
	memcpy(pSpots, a.p, n * sizeof(uint16));
	return n;
}

void P6BotNav_Forget(int nBot)
{
	if (s_nAsker == nBot)
		s_nAsker = -1;
	s_aAsks[nBot].bAsks = s_aAsks[nBot].bDone = false;
	s_aAsks[nBot].n = 0;
}

void P6BotNav_Failed(int nFrom, int nTo)
{
	int nAt = 0;
	for (int i = 0; i < c_nFails; i++)
	{
		if (s_aFails[i].nTimes && s_aFails[i].nFrom == nFrom && s_aFails[i].nTo == nTo)
		{
			nAt = i;
			break;
		}
		if (s_aFails[i].nTimes < s_aFails[nAt].nTimes || (s_aFails[i].nTimes == s_aFails[nAt].nTimes && s_aFails[i].fTill < s_aFails[nAt].fTill))
			nAt = i;
	}
	Fail& f = s_aFails[nAt];
	if (f.nFrom != nFrom || f.nTo != nTo)
		f.nTimes = 0;
	f.nFrom = (uint16)nFrom;
	f.nTo = (uint16)nTo;
	s_Spots.p[nFrom].bFails = 1;
	f.nTimes++;
	f.fTill = g_pLTServer->GetTime() + 40.0f;
}

#endif // NOLF_NATIVE
