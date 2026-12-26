// ----------------------------------------------------------------------- //
//
// MODULE  : p6_botmove.cpp
//
// PURPOSE : Package P6 (MODERN.md), M-P6-19: how a bot moves, and where to.
//
//           A person is moved by his own client, and the server only follows.
//           A bot is moved here, by the same physics: he is given a speed
//           over the floor, and the engine does walls, steps and falling
//           (CPlayerObj::P6BotMove).
//
//           He goes from one place he knows to another: where players come
//           in, and where things lie to be picked up.  By straight ways,
//           walked in thought first (P6BotMove_Walk): not into walls, off
//           high edges or into water, until the ways through the level are
//           known (p6_botnav.cpp).  From then on he goes by routes, with
//           jumps, ladders and doors, and goes straight only to
//           dodge, or where no route begins.
//
//           The native port only (NOLF_NATIVE).
//
// ----------------------------------------------------------------------- //

#include "stdafx.h"

#ifdef NOLF_NATIVE

#include "PlayerObj.h"
#include "GameServerShell.h"
#include "GameStartPoint.h"
#include "PickupItem.h"
#include "ContainerCodes.h"
#include "object/p6_bots.h"
#include "object/p6_botmove.h"
#include "object/p6_botnav.h"
#include "object/p6_botstance.h"
#include "object/p6_botteam.h"
#include "object/p6_botwits.h"
#include "Door.h"

extern CGameServerShell* g_pGameServerShell;

namespace
{
	const float c_fHalf  = 53.1f;			// of a person's height
	const float c_fStep  = 24.0f;			// he walks in thought by these
	const float c_fClimb = 30.0f;			// (a stair the physics take is 32)
	const float c_fHop   = 60.0f;			// ..and what he jumps on (he jumps 75 high)
	const float c_fDrop  = 250.0f;			// a fall from 300 hurts
	const float c_fRun   = 285.0f;			// how fast he comes to an edge, about
	const float c_fPull  = 2000.0f;			// gravity
	const float c_fSpeedUp = 1800.0f;		// a second, to get going and to stop
	const float c_fTurn  = 9.0f;			// radians a second, at the most

	enum { c_nBots = 15, c_nPlaces = 160, c_nWas = 8, c_nPath = 512 };

	struct Mover
	{
		LTVector vGoal, vLast, vVel;		// vVel: over the floor
		LTVector vAt;						// the update before
		LTVector aWas[c_nWas];				// where he has been
		int      nWas, nStuck;
		bool     bGoal, bBack, bDodge, bAfter;
		float    fSince, fCheck, fWait, fJump;
		float    fYaw, fPitch, fNew;

		// his route (p6_botnav.h)
		uint16   aPath[c_nPath];
		int      nPath, nAt;				// how long, and to which of them he goes now
		float    fTries;					// till he asks for one again
		bool     bAsked, bOff, bDoor;		// waits for an answer; is in the air, or on a ladder: no turning back
		float    fSkip, fDoor, fWaits;		// till he looks for a short cut, or a door; how long he has waited
		float    fHang, fMeet;				// how long he has hung in the air; till he looks who is in his way
		LTVector vHere;						// he has got no farther than this from here,
		float    fHere;						// ..for so long
		bool     bAside;					// he keeps to the right, past somebody
		bool     bGoTo, bThere, bBlocked;	// (BotWish::vGoTo)
		LTVector vGoTo;
		bool     bErrand;					// (BotWish::vErrand)
		LTVector vErrand;
		float    fNoErrand;					// there is no way there: for so long he goes elsewhere
		bool     bAskedErrand;
		int      nNoErrand;					// ..and so many times there was none
	};

	Mover    s_a[c_nBots];
	LTVector s_aPlaces[c_nPlaces];
	int      s_aSpots[c_nPlaces];			// ..on the routes, or -1; -2: not looked yet
	bool     s_aThings[c_nPlaces];			// something to pick up, or a start point
	int      s_nPlaces = -1;				// -1: not looked yet

	float Flat(const LTVector& v) { return (float)sqrt(v.x * v.x + v.z * v.z); }

	float Angle(float f)
	{
		while (f > MATH_PI)  f -= MATH_CIRCLE;
		while (f < -MATH_PI) f += MATH_CIRCLE;
		return f;
	}

	LTBOOL NoPeople(HOBJECT hObj, void*)
	{
		// (nor a volume: the ray would stop on water)
		return !IsCharacter(hObj) && !IsCharacterHitBox(hObj) && g_pLTServer->GetObjectType(hObj) != OT_CONTAINER && !IsKindOf(hObj, "Body");
	}

	// Is there something ahead he can only jump on?  How high its top is over
	// his feet, or 0.
	float Ledge(const LTVector& vAt, const LTVector& vDir, float fAhead)
	{
		LTVector vUp(0.0f, c_fHop + 6.0f, 0.0f), vTo = vAt + vDir * fAhead, vFloor;

		if (P6BotMove_Hits(vAt, vAt + vUp + LTVector(0.0f, c_fHalf, 0.0f)))		// (room to jump)
			return 0.0f;
		vTo.y = vAt.y - c_fHalf + c_fHop + 6.0f;
		if (P6BotMove_Hits(LTVector(vAt.x, vTo.y, vAt.z), vTo + vDir * 20.0f) ||
			P6BotMove_Hits(vAt + LTVector(0.0f, c_fHalf + c_fHop - 10.0f, 0.0f), vTo + vDir * 20.0f + LTVector(0.0f, 2.0f * c_fHalf - 10.0f, 0.0f)) ||
			!P6BotMove_Hits(vTo, vTo - LTVector(0.0f, c_fHop + 6.0f - c_fClimb, 0.0f), &vFloor))
			return 0.0f;
		return vFloor.y - (vAt.y - c_fHalf);
	}

	void AddPlace(HOBJECT hObj, bool bThing)
	{
		LTVector v;
		if (s_nPlaces >= c_nPlaces)
			return;
		g_pLTServer->GetObjectPos(hObj, &v);
		v.y += 5.0f;
		if (P6BotMove_Hits(v, v - LTVector(0.0f, 1000.0f, 0.0f), &v))
		{
			v.y += c_fHalf;
			s_aThings[s_nPlaces] = bThing;
			s_aSpots[s_nPlaces] = -2;
			s_aPlaces[s_nPlaces++] = v;
		}
	}

	void Look()
	{
		HCLASS  hStart = g_pLTServer->GetClass("GameStartPoint"), hItem = g_pLTServer->GetClass("PickupItem");
		HOBJECT hObj;

		s_nPlaces = 0;
		for (int n = 0; n < 2; n++)
		{
			for (hObj = n ? g_pLTServer->GetNextInactiveObject(LTNULL) : g_pLTServer->GetNextObject(LTNULL); hObj;
				hObj = n ? g_pLTServer->GetNextInactiveObject(hObj) : g_pLTServer->GetNextObject(hObj))
			{
				HCLASS hClass = g_pLTServer->GetObjectClass(hObj);
				if (hItem && g_pLTServer->IsKindOf(hClass, hItem))
					AddPlace(hObj, true);
				else if (hStart && g_pLTServer->IsKindOf(hClass, hStart) &&
					((GameStartPoint*)g_pLTServer->HandleToObject(hObj))->GetGameType() == g_pGameServerShell->GetGameType())
					AddPlace(hObj, false);
			}
		}
	}

	// How far from where he has been lately
	float Fresh(const Mover& m, const LTVector& v)
	{
		float fBest = 1500.0f;
		for (int i = 0; i < c_nWas && i < m.nWas; i++)
		{
			float f = Flat(v - m.aWas[i]) + 2.0f * (float)fabs(v.y - m.aWas[i].y);
			if (f < fBest)
				fBest = f;
		}
		return fBest;
	}

	void NextGoal(Mover& m, const LTVector& vPos, bool bNeeds)
	{
		LTVector vEnd, vBest;
		float    fBest = 0.0f;

		// a place he knows, by a straight way
		if (m.nStuck == 0)
		{
			for (int nTry = 0; nTry < 14 && s_nPlaces > 0; nTry++)
			{
				int nPlace = GetRandom(0, s_nPlaces - 1);
				const LTVector& v = s_aPlaces[nPlace];
				LTVector vDir = v - vPos;
				float    fLen = Flat(vDir), fFresh = Fresh(m, v);
				if (bNeeds && s_aThings[nPlace])
					fFresh *= 3.0f;
				if (fLen < 120.0f || fLen > 2500.0f || fFresh < 150.0f || fFresh * GetRandom(0.6f, 1.4f) < fBest)
					continue;
				vDir.y = 0.0f;
				if (P6BotMove_Walk(vPos, vDir, fLen, &vEnd) > fLen - 35.0f && (float)fabs(vEnd.y - v.y) < 50.0f)
				{
					vBest = vEnd;
					fBest = fFresh;
				}
			}
		}

		// or where there is room: always looked at, for places alone would
		// keep him in the room they are in
		if (fBest < 700.0f || GetRandom(0, 3) == 0)
		{
			float fOff = GetRandom(0.0f, MATH_CIRCLE);
			for (int i = 0; i < 20; i++)
			{
				float    fWay = fOff + i * (MATH_CIRCLE / 20.0f);
				LTVector vDir((float)sin(fWay), 0.0f, (float)cos(fWay));
				float    fLen = P6BotMove_Walk(vPos, vDir, m.nStuck ? 250.0f : 1200.0f, &vEnd);
				if (fLen < 50.0f)
					continue;
				float f = (Fresh(m, vEnd) * 0.8f + fLen * 0.3f) * GetRandom(0.6f, 1.2f);
				if (f > fBest)
				{
					vBest = vEnd;
					fBest = f;
				}
			}
		}

		// He stands too close to something for any of that: a few steps by a
		// narrower look, or by the floor alone.  The physics hold him if there
		// is a wall.
		for (int i = 0; i < 24 && fBest <= 0.0f; i++)
		{
			float fWay = GetRandom(0.0f, MATH_CIRCLE);
			if (P6BotMove_Walk(vPos, LTVector((float)sin(fWay), 0.0f, (float)cos(fWay)), 80.0f, &vEnd, i < 16 ? 10.0f : 0.0f) > 35.0f)
			{
				vBest = vEnd;
				fBest = 1.0f;
			}
		}
		m.bGoal = fBest > 0.0f;
		m.fSince = 0.0f;
		m.fCheck = 0.0f;
		m.vLast = vPos;
		if (m.bGoal)
			m.vGoal = vBest;
		m.nStuck = 0;
	}

	// A place to go to by a route: one of some, where he has not been and that
	// is not at the other end of the world
	void AskRoute(int nBot, Mover& m, int nFrom, const LTVector& vFrom, bool bNeeds)
	{
		int   nBest = -1;
		float fBest = 0.0f;
		m.bAskedErrand = false;
		if (m.bErrand && m.fNoErrand <= 0.0f)
		{
			int nTo = P6BotNav_Near(m.vErrand);
			if (nTo < 0)
				nTo = P6BotNav_Near(m.vErrand, true);
			if (nTo == nFrom)
			{
				m.fTries = 0.5f;
				return;
			}
			if (nTo >= 0)
			{
				m.bAsked = m.bAskedErrand = true;
				P6BotNav_Ask(nBot, nFrom, nTo, false);
				return;
			}
			m.fNoErrand = 5.0f;
		}
		for (int nTry = 0; nTry < 10 && s_nPlaces > 0; nTry++)
		{
			int i = GetRandom(0, s_nPlaces - 1);
			if (s_aSpots[i] == -2)
				s_aSpots[i] = P6BotNav_Near(s_aPlaces[i]);
			if (s_aSpots[i] < 0 || s_aSpots[i] == nFrom)
				continue;
			float fLen = (s_aPlaces[i] - vFrom).Mag();
			if (fLen < 200.0f)
				continue;
			float f = (Fresh(m, s_aPlaces[i]) + 300.0f) / (1.0f + fLen / 4000.0f) * (bNeeds && s_aThings[i] ? 3.0f : 1.0f) *
				GetRandom(0.5f, 1.5f);
			if (f > fBest)
			{
				fBest = f;
				nBest = i;
			}
		}
		if (nBest < 0)
			return;
		m.bAsked = true;
		P6BotNav_Ask(nBot, nFrom, s_aSpots[nBest], true);
	}

	void NoRoute(int nBot, Mover& m)
	{
		m.nPath = 0;
		m.bAsked = m.bOff = false;
		m.fWaits = 0.0f;
		P6BotNav_Forget(nBot);
	}

	LTBOOL OnlyPeople(HOBJECT hObj, void* pMe) { return IsPlayer(hObj) && hObj != (HOBJECT)pMe; }

	// Is somebody in his way?
	bool Somebody(HOBJECT hMe, const LTVector& vPos, const LTVector& vWay, float fFar)
	{
		LTVector vSide(vWay.z * 20.0f, 0.0f, -vWay.x * 20.0f);
		for (int i = -1; i <= 1; i++)
		{
			IntersectQuery q;
			IntersectInfo  info;
			q.m_From      = vPos + vSide * (float)i;
			q.m_To        = q.m_From + vWay * fFar;
			q.m_Flags     = INTERSECT_OBJECTS | IGNORE_NONSOLID;
			q.m_FilterFn  = OnlyPeople;
			q.m_pUserData = hMe;
			if (g_pLTServer->IntersectSegment(&q, &info) && info.m_hObject && IsPlayer(info.m_hObject))
				return true;
		}
		return false;
	}

	// A door before him, that is not open: he opens it, or waits for it.
	// True while he has to stand
	bool AtDoor(CPlayerObj* pPlayer, const LTVector& vPos, const LTVector& vWay)
	{
		IntersectQuery q;
		IntersectInfo  i;
		q.m_From     = vPos;
		q.m_To       = vPos + vWay * 85.0f;
		q.m_Flags    = IGNORE_NONSOLID | INTERSECT_OBJECTS | INTERSECT_HPOLY;
		q.m_FilterFn = NoPeople;
		if (!g_pLTServer->IntersectSegment(&q, &i) || !i.m_hObject || !P6BotNav_Opens(i.m_hObject))
			return false;
		Door* pDoor = (Door*)g_pLTServer->HandleToObject(i.m_hObject);
		if (pDoor->GetState() == DOORSTATE_CLOSED || pDoor->GetState() == DOORSTATE_CLOSING)
		{
			// (others open when one comes near: on)
			if (!(pDoor->P6Flags() & DF_ACTIVATETRIGGER))
				return false;
			pPlayer->P6BotUse(vPos, vWay);
		}
		return pDoor->GetState() == DOORSTATE_OPENING;
	}

	// To the left or the right of whom he looks at, a few steps
	void NextDodge(Mover& m, const LTVector& vPos, float fYaw)
	{
		float fSide = GetRandom(0, 1) ? 1.0f : -1.0f;
		m.bGoal = false;
		for (int i = 0; i < 3 && !m.bGoal; i++, fSide = -fSide)
		{
			float    fWay = fYaw + fSide * (i == 2 ? MATH_PI : MATH_HALFPI + GetRandom(-0.5f, 0.4f));
			LTVector vEnd;
			if (P6BotMove_Walk(vPos, LTVector((float)sin(fWay), 0.0f, (float)cos(fWay)), GetRandom(90.0f, 260.0f), &vEnd) > 45.0f)
			{
				m.vGoal = vEnd;
				m.bGoal = true;
			}
		}
		m.fSince = m.fCheck = 0.0f;
		m.vLast = vPos;
		m.nStuck = 0;
	}

	float Turn(float fFrom, float fTo, float fTime)
	{
		float f = Angle(fTo - fFrom) * (1.0f - (float)exp(-12.0f * fTime)), fMost = c_fTurn * fTime;
		return Angle(fFrom + (f > fMost ? fMost : f < -fMost ? -fMost : f));
	}
}

static bool  s_bDoors;		// doors that open count as open
static float Walk(const LTVector& vFrom, LTVector vDir, float fLen, LTVector* pEnd, float fWide);

bool P6BotMove_Hits(const LTVector& vFrom, const LTVector& vTo, LTVector* pAt)
{
	if (s_bDoors)
		return P6BotNav_Hits(vFrom, vTo, pAt);
	IntersectQuery q;
	IntersectInfo  i;
	q.m_From     = vFrom;
	q.m_To       = vTo;
	q.m_Flags    = IGNORE_NONSOLID | INTERSECT_OBJECTS | INTERSECT_HPOLY;
	q.m_FilterFn = NoPeople;
	if (!g_pLTServer->IntersectSegment(&q, &i))
		return false;
	if (pAt)
		*pAt = i.m_Point;
	return true;
}

float P6BotMove_Walk(const LTVector& vFrom, LTVector vDir, float fLen, LTVector* pEnd, float fWide, bool bDoors)
{
	s_bDoors = bDoors;
	float f = Walk(vFrom, vDir, fLen, pEnd, fWide);
	s_bDoors = false;
	return f;
}

static float Walk(const LTVector& vFrom, LTVector vDir, float fLen, LTVector* pEnd, float fWide)
{
	LTVector vAt = vFrom, vFloor;
	float    fDone = 0.0f;
	LTVector vEdge;							// of the last drop
	float    fEdge = 0.0f, fNeeds = 0.0f;	// ..and how far on he comes down, running
	bool     bCut = false, bWet = IsLiquid(GetContainerCode(g_pLTServer, vFrom - LTVector(0.0f, 20.0f, 0.0f))) != LTFALSE;

	vDir.y = 0.0f;
	vDir.Norm();
	LTVector vSide(vDir.z, 0.0f, -vDir.x);
	vSide *= fWide;
	*pEnd = vAt;
	bCut = true;
	while (true)
	{
		if (fDone >= fLen)
		{
			bCut = false;
			break;
		}
		float    fStep = fLen - fDone < c_fStep ? fLen - fDone : c_fStep;
		LTVector vTo = vAt + vDir * fStep, vFront = vTo + vDir * fWide;
		LTVector vLow(0.0f, -c_fHalf + c_fClimb + 4.0f, 0.0f), vHigh(0.0f, c_fHalf - 8.0f, 0.0f);

		if (fWide > 0.0f && (P6BotMove_Hits(vAt + vLow, vFront + vLow) || P6BotMove_Hits(vAt + vHigh, vFront + vHigh) ||
			P6BotMove_Hits(vTo - vSide, vTo + vSide)))
		{
			// up a ledge, by a jump
			float fUp = Ledge(vAt, vDir, fWide + 14.0f);
			if (fUp <= 0.0f)
				break;
			vAt += vDir * (fWide + 14.0f);
			vAt.y += fUp;
			fDone += fWide + 14.0f;
			*pEnd = vAt;
			continue;
		}
		if (!P6BotMove_Hits(vTo + LTVector(0.0f, 10.0f, 0.0f), vTo - LTVector(0.0f, c_fHalf + c_fDrop, 0.0f), &vFloor))
			break;
		vTo.y = vFloor.y + c_fHalf;
		if (vTo.y - vAt.y > c_fClimb && Ledge(vAt, vDir, fStep) <= 0.0f)
			break;

		ContainerCode eIn = GetContainerCode(g_pLTServer, vTo - LTVector(0.0f, 20.0f, 0.0f));
		if ((IsLiquid(eIn) && !bWet) || eIn == CC_ENDLESS_FALL || eIn == CC_ELECTRICITY || eIn == CC_POISON_GAS)
			break;
		if (vAt.y - vTo.y > 40.0f)
		{
			if (fDone < fEdge + fNeeds)		// (over another edge before he is down)
				break;
			vEdge = vAt;
			fEdge = fDone;
			fNeeds = c_fRun * (float)sqrt(2.0f * (vAt.y - vTo.y) / c_fPull) + 30.0f;
		}
		vAt = vTo;
		fDone += fStep;
		*pEnd = vAt;
	}
	if (fNeeds > 0.0f && fDone < fEdge + fNeeds)
	{
		*pEnd = vEdge;
		fDone = fEdge;
		bCut = true;
	}
	if (bCut && fWide > 0.0f && fDone > 0.0f)		// not to the very edge, or the wall
	{
		float fBack = fDone < 60.0f ? fDone * 0.5f : 30.0f;
		*pEnd -= vDir * fBack;
		fDone -= fBack;
	}
	return fDone;
}

void P6BotMove_Level()
{
	s_nPlaces = -1;
	P6BotWits_Level();
	P6BotNav_Level();
	P6BotTeam_Level();
}

void P6BotMove_Spawned(int nBot)
{
	Mover& m = s_a[nBot];
	memset((void*)&m, 0, sizeof(m));
	P6BotNav_Forget(nBot);
	P6BotStance_Spawned(nBot);
	m.fNew = 1.0f;
}

bool P6BotMove_There(int nBot)   { return s_a[nBot].bGoTo && s_a[nBot].bThere; }
bool P6BotMove_Blocked(int nBot) { return s_a[nBot].bGoTo && s_a[nBot].bBlocked; }

void P6BotMove_Way(int nBot, float* pYaw, float* pPitch)
{
	*pYaw = s_a[nBot].fYaw;
	*pPitch = s_a[nBot].fPitch;
}

void P6BotMove_Begin()
{
	static float s_fDone = -1.0f;
	if (s_nPlaces < 0)
		Look();
	float fNow = g_pLTServer->GetTime();
	if (fNow != s_fDone)
		P6BotNav_Update(s_aPlaces, s_nPlaces);
	s_fDone = fNow;
}

// On along his route: what speed he wants, over the floor or (*pFly) through
// the air.  False: there is none, or not any more.
static bool Follow(int nBot, Mover& m, CPlayerObj* pPlayer, const LTVector& vPos, bool bGround, float fTime, LTVector* pWant, bool* pJump, bool* pFly, bool* pStands)
{
	float fRun = pPlayer->P6RunSpeed();

	*pFly = *pStands = false;
	while (m.nAt < m.nPath)
	{
		int      nTo = m.aPath[m.nAt], nFrom = m.nAt ? m.aPath[m.nAt - 1] : nTo;
		int      nKind = m.nAt ? P6BotNav_Kind(nFrom, nTo) : BOTWAY_WALK;
		int      nNext = m.nAt + 1 < m.nPath ? P6BotNav_Kind(nTo, m.aPath[m.nAt + 1]) : BOTWAY_NONE;
		LTVector vTo = P6BotNav_Pos(nTo), vWay = vTo - vPos;
		float    fFlat = Flat(vWay);

		// There?  Exactly, if something other than walking comes next
		bool bThere = nKind == BOTWAY_LADDER ? fFlat < 8.0f && fabs(vWay.y) < 9.0f :
			fFlat < (nNext == BOTWAY_WALK || nNext == BOTWAY_NONE ? 28.0f : 12.0f) && fabs(vWay.y) < 45.0f &&
			(bGround || (nKind != BOTWAY_JUMP && nKind != BOTWAY_DROP));
		if (bThere)
		{
			m.nAt++;
			m.fCheck = m.fWaits = 0.0f;
			m.vLast = vPos;
			m.bOff = false;
			LTVector vOn = m.nAt < m.nPath ? P6BotNav_Pos(m.aPath[m.nAt]) - vPos : LTVector(0, 0, 0);
			if (nNext == BOTWAY_JUMP && (vOn.y < 20.0f || Flat(vOn) < 100.0f))		// (else before the ledge)
			{
				*pJump = true;
				m.bOff = true;
			}
			continue;
		}

		if (nKind == BOTWAY_LADDER)
		{
			// Level with the higher of the two, over, and down again
			LTVector vFrom = P6BotNav_Pos(nFrom);
			float    fLevel = (vFrom.y > vTo.y ? vFrom.y : vTo.y) + 2.0f;
			m.bOff = *pFly = true;
			if (fFlat >= 5.0f)
			{
				if (vPos.y < fLevel - 4.0f)
					vWay = LTVector(0.0f, fLevel - vPos.y, 0.0f);
				else
					vWay.y = 0.0f;
			}
			float fLen = vWay.Mag(), f = pPlayer->P6LadderSpeed();
			if (fLen * 12.0f < f)
				f = fLen * 12.0f + 20.0f;
			vWay.Norm(f);
			*pWant = vWay;
			return true;
		}

		// Fallen beside it, or carried off
		if (bGround && (vWay.y > (nKind == BOTWAY_JUMP ? 95.0f : 60.0f + fFlat) || fFlat > 900.0f))
			return false;

		// A short cut, where it is all walking
		m.fSkip -= fTime;
		if (m.fSkip <= 0.0f && bGround && nKind == BOTWAY_WALK && !m.bOff)
		{
			static const int aAhead[] = { 9, 5, 3, 2 };
			m.fSkip = 0.12f + 0.01f * (nBot & 7);
			for (int i = 0; i < 4; i++)
			{
				int nAt = m.nAt + aAhead[i], k = m.nAt;
				if (nAt >= m.nPath)
					continue;
				while (k < nAt && P6BotNav_Kind(m.aPath[k], m.aPath[k + 1]) == BOTWAY_WALK)
					k++;
				if (k < nAt)
					continue;
				LTVector vEnd, v = P6BotNav_Pos(m.aPath[nAt]), d = v - vPos;
				float    fLen = Flat(d);
				if (fLen < 850.0f &&		// (more counts as carried off, above; spots may be 100 apart)
					P6BotMove_Walk(vPos, d, fLen, &vEnd, 26.0f, true) >= fLen - 1.0f && fabs(vEnd.y - v.y) < 25.0f)
				{
					m.nAt = nAt;
					break;
				}
			}
			if (m.aPath[m.nAt] != nTo)
				continue;
		}

		vWay.y = 0.0f;
		vWay.Norm();

		// A ledge he has to jump on, now that he is before it
		if (nKind == BOTWAY_JUMP && bGround && !m.bOff && vTo.y - vPos.y > c_fClimb && m.fJump <= 0.0f)
		{
			LTVector vLow = vPos - LTVector(0.0f, c_fHalf - c_fClimb - 4.0f, 0.0f);
			if (P6BotNav_Hits(vLow, vLow + vWay * 50.0f))
			{
				*pJump = true;
				m.bOff = true;
				m.fCheck = 0.0f;
			}
		}

		// A door in the way
		if (m.fDoor <= 0.0f && bGround)
		{
			m.fDoor = 0.25f;
			m.bDoor = AtDoor(pPlayer, vPos, vWay);
		}
		if (m.bDoor)
		{
			m.fWaits += fTime;
			*pStands = m.fWaits < 5.0f;
			if (*pStands)
				fRun = 0.0f;
		}
		// Somebody comes his way: both keep to the right, if there is room
		m.fMeet -= fTime;
		if (m.fMeet <= 0.0f && bGround && nKind == BOTWAY_WALK)
		{
			LTVector vRight(vWay.z, 0.0f, -vWay.x), vEnd;
			m.bAside = Somebody(pPlayer->m_hObject, vPos, vWay, 110.0f) && P6BotMove_Walk(vPos, vWay + vRight, 60.0f, &vEnd, 24.0f, true) > 25.0f;
			m.fMeet = m.bAside ? 0.3f : 0.15f;
		}
		if (m.bAside && bGround && nKind == BOTWAY_WALK)
		{
			vWay += LTVector(vWay.z, 0.0f, -vWay.x);
			vWay.Norm();
		}
		if (!bGround && fFlat * 9.0f < fRun)		// (in the air: down on it, not over it)
			fRun = fFlat * 9.0f;
		*pWant = vWay * fRun;
		return true;
	}

	if (m.nPath)
		m.aWas[m.nWas++ % c_nWas] = vPos;
	if (m.nWas >= 2 * c_nWas)
		m.nWas -= c_nWas;
	return false;
}

void P6BotMove_Update(int nBot, CPlayerObj* pPlayer, const BotWish& wish, float fTime)
{
	Mover&   m = s_a[nBot];
	LTVector vPos, vWant(0, 0, 0);
	bool     bJump = false, bFly = false, bStands = false;

	vPos = P6BotStance_Stood(pPlayer);		// (however low he is)
	P6BotMove_Begin();
	if (m.fNew <= 0.0f && Flat(vPos - m.vAt) > 200.0f)		// (a new round, or a teleport)
		P6BotMove_Spawned(nBot);
	float fMoved = (vPos - m.vAt).Mag();
	m.vAt = vPos;
	if (m.fNew > 0.0f)			// (just come in: the way he was turned)
	{
		LTRotation rRot;
		LTVector   vU, vR, vF;
		g_pLTServer->GetObjectRotation(pPlayer->m_hObject, &rRot);
		g_pLTServer->GetRotationVectors(&rRot, &vU, &vR, &vF);
		m.fYaw = (float)atan2(vF.x, vF.z);
		m.fNew = 0.0f;
	}

	CollisionInfo info;
	info.m_hObject = LTNULL;
	g_pLTServer->GetStandingOn(pPlayer->m_hObject, &info);
	bool bGround = info.m_hObject != LTNULL;
	// (between two edges, on neither: as good as standing)
	m.fHang = bGround && m.fHang < 0.3f || fMoved > 40.0f * fTime ? 0.0f : m.fHang + fTime;
	if (m.fHang > 0.3f)
		bGround = true;

	m.fDoor -= fTime;
	m.fTries -= fTime;
	m.fNoErrand -= fTime;
	if (m.bOff && bGround && m.nAt < m.nPath && m.nAt > 0 && P6BotNav_Kind(m.aPath[m.nAt - 1], m.aPath[m.nAt]) != BOTWAY_LADDER &&
		m.fCheck > 0.25f)
		m.bOff = false;			// (down again, wherever)

	// To a spot near by, or just staying: his route waits
	bool bLow = P6BotStance_Is(nBot) != BOTIS_UP;
	bool bGoTo = wish.bGoTo && !m.bOff && !bLow, bHold = (wish.bHold && !m.bOff) || bLow;
	if (bGoTo && (!m.bGoTo || (wish.vGoTo - m.vGoTo).Mag() > 1.0f))
	{
		NoRoute(nBot, m);
		m.bGoal = m.bThere = m.bBlocked = false;
		m.vGoTo = wish.vGoTo;
		m.fCheck = 0.0f;
		m.vLast = vPos;
	}
	m.bGoTo = wish.bGoTo;

	// He sees somebody: to and fro, but not off a ladder.  Or has lost him:
	// after him, straight or by a route.
	bool bDodge = wish.bDodge && !m.bOff && !wish.bGoTo;
	if (bDodge != m.bDodge)
	{
		m.bGoal = false;
		NoRoute(nBot, m);
	}
	if (wish.bAfter && !m.bAfter && !m.bOff && !bGoTo && !bHold)
	{
		LTVector vWay = wish.vAfter - vPos, vEnd;
		float    fFar = Flat(vWay), fLen = P6BotMove_Walk(vPos, vWay, fFar, &vEnd);
		int      nTo = -1, nFrom = -1;
		NoRoute(nBot, m);
		if (P6BotNav_Ready() && fLen < fFar - 60.0f)
		{
			nTo = P6BotNav_Near(wish.vAfter);
			nFrom = P6BotNav_Near(vPos);
		}
		if (nTo >= 0 && nFrom >= 0 && nTo != nFrom)
		{
			P6BotNav_Ask(nBot, nFrom, nTo, false);
			m.bAsked = true;
			m.bGoal = false;
		}
		else if (fLen > 60.0f)
		{
			m.vGoal = vEnd;
			m.bGoal = true;
			m.fSince = m.fCheck = 0.0f;
			m.vLast = vPos;
		}
	}

	// An errand, or its end has moved: on along what he has for a few spots,
	// and from there by a new route
	if (!wish.bErrand || wish.bAfter || bDodge || bGoTo || bHold)
		m.bErrand = false;
	else if (!m.bErrand || (wish.vErrand - m.vErrand).Mag() > 100.0f + 0.15f * (wish.vErrand - vPos).Mag())
	{
		m.bErrand = true;
		m.vErrand = wish.vErrand;
		m.bGoal = false;
		if (m.fNoErrand <= 0.0f)
		{
			if (m.nPath > m.nAt + 3)
				m.nPath = m.nAt + 3;
			m.bAsked = false;
			m.fTries = 0.0f;
			P6BotNav_Forget(nBot);
		}
	}
	m.bDodge = bDodge;
	m.bAfter = wish.bAfter && (m.bAfter || (!m.bOff && !bGoTo && !bHold));

	m.fSince += fTime;
	m.fCheck += fTime;

	// By a route
	bool bRoute = false;
	if (bGoTo || bHold)
	{
		LTVector vWay = m.vGoTo - vPos;
		float    fFar = Flat(vWay);
		m.bThere = bGoTo && fFar < 14.0f;
		if (bGoTo && !bHold && !m.bThere)
		{
			vWay.y = 0.0f;
			vWay.Norm(fFar * 9.0f < pPlayer->P6RunSpeed() ? fFar * 9.0f : pPlayer->P6RunSpeed());
			vWant = vWay;
			if (m.fCheck > 0.5f)
			{
				m.bBlocked = Flat(vPos - m.vLast) < 20.0f;
				m.fCheck = 0.0f;
				m.vLast = vPos;
			}
		}
		else
		{
			m.fCheck = 0.0f;
			m.vLast = vPos;
		}
	}
	else if (!bDodge && P6BotNav_Ready())
	{
		if (m.nPath)
		{
			bRoute = Follow(nBot, m, pPlayer, vPos, bGround, fTime, &vWant, &bJump, &bFly, &bStands);
			if (!bRoute)
			{
				m.nPath = 0;
				m.bOff = false;
			}
			// (the next one in time, not to stand and wait for it)
			else if (!m.bAsked && m.nAt + 10 >= m.nPath && m.fTries <= 0.0f)
				AskRoute(nBot, m, m.aPath[m.nPath - 1], P6BotNav_Pos(m.aPath[m.nPath - 1]), wish.bNeeds);
		}
		if (!bRoute && !m.bGoal && m.bAsked)
		{
			int n = P6BotNav_Answer(nBot, m.aPath, c_nPath);
			if (n >= 0)
			{
				m.bAsked = false;
				m.nPath = n > 1 ? n : 0;
				m.nAt = 0;
				m.fCheck = m.fWaits = m.fSkip = 0.0f;
				m.vLast = vPos;
				if (!m.nPath && m.bAskedErrand)
				{
					// (to find that out is the longest search there is)
					m.fNoErrand = 8.0f * (1 << m.nNoErrand);
					if (m.nNoErrand < 3)
						m.nNoErrand++;
				}
				else if (!m.nPath)
					m.fTries = 3.0f;
				else
				{
					if (m.bAskedErrand)
						m.nNoErrand = 0;
					bRoute = Follow(nBot, m, pPlayer, vPos, bGround, fTime, &vWant, &bJump, &bFly, &bStands);
				}
			}
		}
		if (!bRoute && !m.bGoal && !m.bAsked && bGround && m.nStuck == 0 && m.fTries <= 0.0f)
		{
			int n = P6BotNav_Near(vPos);
			if (n >= 0)
				AskRoute(nBot, m, n, vPos, wish.bNeeds);
			else
				m.fTries = 1.0f;
		}
	}
	if (bRoute)
	{
		m.bGoal = false;
		if (bStands)
		{
			m.fCheck = 0.0f;
			m.vLast = vPos;
		}
		else if (m.fCheck > 0.7f)
		{
			if ((vPos - m.vLast).Mag() < 25.0f)
			{
				// (the way is not to blame if somebody stands in it)
				LTVector vOn = P6BotNav_Pos(m.aPath[m.nAt]) - vPos;
				if (!bFly)			// (up or down a ladder, there too)
					vOn.y = 0.0f;
				vOn.Norm();
				if (m.nAt > 0 && !Somebody(pPlayer->m_hObject, vPos, vOn, 90.0f))
					P6BotNav_Failed(m.aPath[m.nAt - 1], m.aPath[m.nAt]);
				NoRoute(nBot, m);
				m.nStuck = 1;
				bRoute = bFly = false;
			}
			m.fCheck = 0.0f;
			m.vLast = vPos;
		}
	}

	// Or straight.  Is he there, or does he get nowhere?
	if (!bRoute && !bGoTo && !bHold)
	{
		if (m.bGoal && Flat(m.vGoal - vPos) < 30.0f)
		{
			if (!bDodge)
				m.aWas[m.nWas++ % c_nWas] = vPos;
			if (m.nWas >= 2 * c_nWas)
				m.nWas -= c_nWas;
			m.bGoal = false;
		}
		else if (m.bGoal && m.fCheck > 0.5f)
		{
			if (Flat(vPos - m.vLast) < 25.0f)
			{
				m.bGoal = false;
				m.nStuck = 1;
			}
			m.fCheck = 0.0f;
			m.vLast = vPos;
		}
		// (where routes are known, only for a moment)
		if (m.bGoal && m.fSince > (bDodge ? 1.2f : P6BotNav_Ready() && !wish.bAfter ? 1.5f : 15.0f))
			m.bGoal = false;

		// (looking for a way costs: one of them in each update, and not in the air)
		// (nor when he can ask for a route in the next)
		bool bMay = bDodge || !P6BotNav_Ready() || m.fTries > 0.0f || m.nStuck;
		static float s_fLooked;
		float fNow = g_pLTServer->GetTime();
		if (m.fWait > 0.0f)
			m.fWait -= fTime;
		else if (bMay && !m.bGoal && !m.bAsked && bGround && (fNow != s_fLooked))
		{
			s_fLooked = fNow;
			if (bDodge)
				NextDodge(m, vPos, wish.fYaw);
			else
				NextGoal(m, vPos, wish.bNeeds);
			if (!m.bGoal)
				m.fWait = 0.4f;
		}
		if (m.bGoal)
		{
			vWant = m.vGoal - vPos;
			vWant.y = 0.0f;
			vWant.Norm(pPlayer->P6RunSpeed());
		}
	}

	if (bFly || (m.bOff && !bGround) || bJump)
		m.vVel = vWant;
	else if (bGround || bRoute)
	{
		LTVector vMore = vWant - m.vVel;
		vMore.y = 0.0f;
		m.vVel.y = 0.0f;
		float f = Flat(vMore), fMost = c_fSpeedUp * fTime;
		m.vVel += f > fMost ? vMore * (fMost / f) : vMore;
	}

	// Wedged in, whatever he tries: a jump now and then, and after ten seconds
	// he is put on the nearest spot that is known to be good
	m.fHere += fTime;
	if ((vPos - m.vHere).Mag() > 60.0f || bStands || bDodge || bGoTo || Flat(vWant) < 1.0f)
	{
		m.vHere = vPos;
		m.fHere = 0.0f;
	}
	else if (m.fHere > 10.0f && P6BotNav_Ready())
	{
		int n = P6BotNav_Near(vPos, true);
		if (n >= 0)
		{
			LTVector v = P6BotNav_Pos(n) + LTVector(0.0f, 1.0f, 0.0f);
			g_pLTServer->SetObjectPos(pPlayer->m_hObject, &v);
			m.vAt = v;
		}
		NoRoute(nBot, m);
		m.bGoal = false;
		m.fHere = 0.0f;
	}
	else if (m.fHere > 2.0f && bGround && !bFly && m.fJump < -1.0f)
		bJump = true;

	float fSpeed = Flat(m.vVel);
	m.fJump = bJump ? 0.6f : m.fJump - fTime;
	if (!bFly && !bJump && bGround && (m.bGoal || bRoute || bGoTo) && !bLow && fSpeed > 25.0f && m.fJump <= 0.0f)
	{
		LTVector vWay = vWant;
		vWay.Norm();
		bJump = Ledge(vPos, vWay, 48.0f) > c_fClimb + 1.0f || Ledge(vPos, vWay, 30.0f) > c_fClimb + 1.0f;
		if (bJump)
			m.fJump = 0.6f;
	}
	float fYaw = wish.bLook ? wish.fYaw : fSpeed > 40.0f ? (float)atan2(m.vVel.x, m.vVel.z) : m.fYaw;
	m.fYaw = Turn(m.fYaw, fYaw, fTime);
	m.fPitch = Turn(m.fPitch, wish.bLook ? wish.fPitch : 0.0f, fTime);

	// Down he goes, or leans, or is in the middle of it
	BotPose pose;
	bool    bWas = P6BotStance_Is(nBot) != BOTIS_UP;
	if (P6BotStance_Update(nBot, pPlayer, vPos, bGround, bFly || m.bOff || bJump, wish, m.fYaw, fTime, &m.vVel, &pose) && !bWas)
		m.bGoal = false;
	if (bJump && pose.nIs == BOTIS_UP)
		pose.fJump = 1.0f;

	pPlayer->P6BotMove(m.vVel, m.fYaw, m.fPitch, pose, bGround, wish.bFires, bFly, &m.bBack);
}

#endif // NOLF_NATIVE
