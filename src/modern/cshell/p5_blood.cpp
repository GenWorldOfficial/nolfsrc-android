// ----------------------------------------------------------------------- //
//
// MODULE  : p5_blood.cpp
//
// PURPOSE : Package P5 (MODERN.md), M-P5-24: blood.
//
//           A bullet that hits someone leaves a red mist in the air, most
//           of it behind him, and drops that fly on, fall and stain the
//           floor.  The wounds of a ragdoll (p5_ragdoll.cpp) spurt, drip and
//           soak the cloth, and a pool spreads under him.
//
//           Everything in the air is two particle systems, one for mist and
//           one for drops, whose particles are moved here; they stay before
//           the camera, so that the engine never takes them for out of
//           sight.  Stains are the game's own blood sprites.  All of it is
//           in the light of the place it is in.
//
//           M-P5-32: a bullet also tears bits out of him, which fly, bounce,
//           leave blood where they hit and lie there for a while; what goes
//           through him splashes the wall behind and runs down it.  A hit in
//           the head is the worst.
//
//           "Gore" off means none, BloodAmount how much (0: only the
//           retail game's), and the mpexorbitantamounts cheat doubles it.
//
// ----------------------------------------------------------------------- //

#include "stdafx.h"
#include "cshell/p5_blood.h"
#include "cshell/p5_ragdoll.h"

#ifdef NOLF_NATIVE

#include "GameClientShell.h"
#include "InterfaceMgr.h"
#include "SurfaceFunctions.h"
#include "vrgun.h"
#include "VarTrack.h"
#include "ClientSoundMgr.h"

extern CGameClientShell* g_pGameClientShell;

namespace
{
	const int c_nMist = 480, c_nDrops = 480, c_nPatches = 48, c_nStains = 4000, c_nBits = 72;

	struct Bit
	{
		LTVector vPos, vVel, vColor;
		float    fLeft, fLife, fSize, fGrow, fAlpha;
	};

	// Particles of one kind.
	struct Cloud
	{
		HLOCALOBJ    hObj;
		LTParticle** ppParts;
		Bit*         pBits;
		int          nBits, nNext, nSeen;
		bool         bShown;						// M-P5-51: there was something in it the last time
	};

	struct Stain
	{
		HLOCALOBJ hObj;
		float     fWait, fAge, fGrow, fFrom, fTo, fLife;
		float     fRun;							// how far it runs down the wall, or 0
		LTVector  vTop;
		bool      bPool;
		bool      bStill;						// M-P5-51: it has spread, and does not fade yet
	};

	// Something of him.  It is two particles, so that it is no ball.
	struct Piece
	{
		LTVector vPos, vVel, vOff, vColor;
		float    fLeft, fSize, fTrail;
		int      nBounced;
		bool     bLies;
	};

	Bit         s_aMist[c_nMist + c_nPatches], s_aDrops[c_nDrops];
	LTParticle* s_apMist[c_nMist + c_nPatches];
	LTParticle* s_apDrops[c_nDrops];
	Cloud       s_Mist  = { LTNULL, s_apMist, s_aMist, c_nMist, 0, 0 };
	Cloud       s_Drops = { LTNULL, s_apDrops, s_aDrops, c_nDrops, 0, 0 };
	Bit         s_aBits[c_nBits * 2];
	LTParticle* s_apBits[c_nBits * 2];
	Cloud       s_Bits  = { LTNULL, s_apBits, s_aBits, 0, 0, 0 };
	Piece       s_aPieces[c_nBits];
	int         s_nPiece;
	float       s_fSplat;						// until the next is heard
	float       s_fMuch;						// what was spilt just now: a shotgun's pellets share it
	Stain       s_aStains[c_nStains];
	int         s_nStain, s_nPatch;
	float       s_fSinceBody = 10.0f;			// since a ragdoll was hit
	VarTrack    s_vtAmount, s_vtChunks, s_vtStay, s_vtStains, s_vtSnow;

	// M-P5-54: snow drinks it: a soft stain about what fell there, wider and deeper
	// the more falls. One for each place, not for each drop
#ifdef __ANDROID__
	const int c_nSoaks = 160;
#else
	const int c_nSoaks = 256;
#endif
	struct Soak
	{
		HLOCALOBJ hObj;
		LTVector  vAt, vOut;
		float     fMuch;						// how much fell: the square of how wide it gets
		float     fMost;						// no wider than the snow is there
		float     fWide, fDeep;					// now
		float     fWait, fAge;
		bool      bStill, bGoes;
	};
	Soak        s_aSoaks[c_nSoaks];
	int         s_nSoak;

	float Rnd(float a, float b) { return GetRandom(a, b); }
	LTVector RndVec(float f)				// (in a ball: a box is seen to be one)
	{
		LTVector v(Rnd(-1.0f, 1.0f), Rnd(-1.0f, 1.0f), Rnd(-1.0f, 1.0f));
		float    m = v.Mag();
		return v * (m > 1.0f ? f / m * Rnd(0.6f, 1.0f) : f);
	}

	// How bright blood is there, 0..1: it has no light of its own.
	float Shade(const LTVector& vAt)
	{
		LTVector vPos = vAt, vColor(255, 255, 255);

		if (g_pLTClient->GetPointShade(&vPos, &vColor) != LT_OK)
			return 0.7f;

		float f = (vColor.x + vColor.y + vColor.z) / (3.0f * 160.0f);
		return f < 0.0f ? 0.3f : f > 1.0f ? 1.0f : 0.3f + 0.7f * f;
	}

	bool Ray(const LTVector& vFrom, const LTVector& vTo, IntersectInfo* pInfo)
	{
		ClientIntersectQuery query;

		query.m_From  = vFrom;
		query.m_To    = vTo;
		query.m_Flags = IGNORE_NONSOLID | INTERSECT_HPOLY;
		if (!g_pLTClient->IntersectSegment(&query, pInfo) || !IsMainWorld(pInfo->m_hObject))
			return false;

		SurfaceType eType = GetSurfaceType(*pInfo);
		return eType != ST_SKY && eType != ST_INVISIBLE;
	}

	Bit& Add(Cloud& c, const LTVector& vPos, const LTVector& vVel, float fLife, float fSize, float fGrow, float fAlpha,
			 const LTVector& vColor)
	{
		Bit& b = c.pBits[c.nNext];
		c.nNext = (c.nNext + 1) % c.nBits;
		b.vPos = vPos; b.vVel = vVel; b.vColor = vColor;
		b.fLeft = b.fLife = fLife; b.fSize = fSize; b.fGrow = fGrow; b.fAlpha = fAlpha;
		return b;
	}

	void Mist(const LTVector& vPos, const LTVector& vVel, float fLife, float fSize, float fAlpha, float fLight)
	{
		Add(s_Mist, vPos, vVel, fLife, fSize, fSize * 2.2f, fAlpha, LTVector(Rnd(150, 205), Rnd(6, 16), Rnd(6, 14)) * fLight);
	}

	void Drop(const LTVector& vPos, const LTVector& vVel, float fSize, float fLight)
	{
		Add(s_Drops, vPos, vVel, Rnd(0.5f, 1.1f), fSize, 0.0f, 1.0f, LTVector(Rnd(165, 225), 7, 7) * fLight);
	}

	void Leave(Stain& s)
	{
		if (s.hObj)
			g_pLTClient->DeleteObject(s.hObj);
		s.hObj = LTNULL;
	}

	// M-P5-52: blood stays where it is. Only so many stains are kept: the oldest
	// fade away for the new.
	bool Stays()
	{
		if (!s_vtStay.IsInitted())
			s_vtStay.Init(g_pLTClient, "BloodStay", NULL, 1.0f);
		return s_vtStay.GetFloat() != 0.0f;
	}

	int Most()
	{
		if (!s_vtStains.IsInitted())
#ifdef __ANDROID__
			s_vtStains.Init(g_pLTClient, "BloodStains", NULL, 1000.0f);
#else
			s_vtStains.Init(g_pLTClient, "BloodStains", NULL, 2000.0f);
#endif
		int n = (int)s_vtStains.GetFloat();
		return n < 100 ? 100 : n > c_nStains ? c_nStains : n;
	}

	bool Snow(const IntersectInfo& info)
	{
		IntersectInfo i = info;
		return (int)GetSurfaceType(i) == 71;	// (SURFACE.txt)
	}

	// How far the snow goes on about there, as level as it is: not over an edge, nor
	// onto stone.
	float SnowAbout(const IntersectInfo& info)
	{
		static const float s_aFar[4] = { 16.0f, 34.0f, 56.0f, 80.0f };
		const LTVector n = info.m_Plane.m_Normal;
		LTVector       vA(n.y, -n.x, 0.0f);
		vA.Norm();
		const LTVector vB = n.Cross(vA);
		float          fMost = s_aFar[3];

		for (int k = 0; k < 6; k++)
		{
			const float    a = k * MATH_CIRCLE / 6.0f;
			const LTVector vWay = vA * (float)cos(a) + vB * (float)sin(a);
			for (int i = 0; i < 4 && s_aFar[i] <= fMost; i++)
			{
				const float    fOff = 4.0f + s_aFar[i] * 0.10f;
				const LTVector v = info.m_Point + vWay * s_aFar[i];
				IntersectInfo  there;
				if (!Ray(v + n * fOff, v - n * fOff, &there) || !Snow(there))
				{
					fMost = i ? s_aFar[i - 1] : 9.0f;
					break;
				}
			}
		}
		return fMost;
	}

	void LeaveSoak(Soak& s)
	{
		if (s.hObj)
			g_pLTClient->DeleteObject(s.hObj);
		s.hObj = LTNULL;
	}

	void Drink(const IntersectInfo& info, float fSize, float fWait)
	{
		if (!s_vtSnow.IsInitted())
			s_vtSnow.Init(g_pLTClient, "BloodSnow", NULL, 1.0f);
		float fHow = s_vtSnow.GetFloat();
		if (fHow <= 0.0f || info.m_Plane.m_Normal.y < 0.3f || !Snow(info))
			return;
		fHow = fHow > 3.0f ? 3.0f : fHow;

		// (a stain's picture is 64 from its middle to its side)
		const float    fWide = (fSize * 64.0f * 1.2f + 4.0f) * fHow;
		const LTVector vOut = info.m_Plane.m_Normal;

		for (int i = 0; i < c_nSoaks; i++)
		{
			Soak& s = s_aSoaks[i];
			if (!s.hObj || s.bGoes || s.vOut.Dot(vOut) < 0.85f)
				continue;
			const LTVector v = info.m_Point - s.vAt;
			const float    fNow = (float)sqrt(s.fMuch), fReach = (fNow < s.fMost ? fNow : s.fMost) * 0.7f + 4.0f;
			if (v.MagSqr() < fReach * fReach && fabs(v.Dot(s.vOut)) < 8.0f)
			{
				s.fMuch += fWide * fWide * 0.35f;
				s.bStill = false;
				return;
			}
		}

		Soak& s = s_aSoaks[s_nSoak];
		s_nSoak = (s_nSoak + 1) % c_nSoaks;
		LeaveSoak(s);
		for (int i = 0; i < 6; i++)				// (the next to go, slowly)
		{
			s_aSoaks[(s_nSoak + i) % c_nSoaks].bGoes = true;
			s_aSoaks[(s_nSoak + i) % c_nSoaks].bStill = false;
		}

		ObjectCreateStruct create;
		LTVector           vNormal = vOut;
		INIT_OBJECTCREATESTRUCT(create);
		create.m_ObjectType = OT_SPRITE;
		create.m_Flags = FLAG_ROTATEABLESPRITE | FLAG_NOLIGHT | FLAG_FOGDISABLE;
		create.m_Pos = info.m_Point + vOut * 0.6f;
		SAFE_STRCPY(create.m_Filename, "Sfx\\Test\\Spr\\BloodL1.spr");	// (the renderer has a picture of its own for it)
		g_pLTClient->AlignRotation(&create.m_Rotation, &vNormal, LTNULL);
		g_pLTClient->RotateAroundAxis(&create.m_Rotation, &vNormal, Rnd(0.0f, MATH_CIRCLE));
		s.hObj = g_pLTClient->CreateObject(&create);
		if (!s.hObj)
			return;
		uint32 dwFlags = 0;
		g_pLTClient->Common()->GetObjectFlags(s.hObj, OFT_Flags2, dwFlags);
		g_pLTClient->Common()->SetObjectFlags(s.hObj, OFT_Flags2, dwFlags | FLAG2_MULTIPLY);

		s.vAt = info.m_Point;
		s.vOut = vOut;
		s.fMuch = fWide * fWide;
		s.fMost = SnowAbout(info) * 1.1f;
		s.fWide = fWide * 0.5f;
		s.fDeep = s.fAge = 0.0f;
		s.fWait = fWait;
		s.bStill = s.bGoes = false;
	}

	void MoveSoaks(float fTime)
	{
		for (int i = 0; i < c_nSoaks; i++)
		{
			Soak& s = s_aSoaks[i];
			if (!s.hObj || s.bStill)
				continue;
			s.fAge += fTime;
			if (s.fAge < s.fWait)
				continue;
			if (!Stays() && s.fAge > 60.0f)
				s.bGoes = true;

			// fast at first, and it creeps on for a while
			float fWide = (float)sqrt(s.fMuch), fDeep = s.bGoes ? 0.0f : 0.95f - 0.45f * (float)exp(-s.fMuch / 1100.0f);
			fWide = fWide < s.fMost ? fWide : s.fMost;
			s.fWide += (fWide - s.fWide) * (1.0f - (float)exp(-fTime / 4.0f));
			s.fDeep += (fDeep - s.fDeep) * (1.0f - (float)exp(-fTime / 1.5f));
			if (s.bGoes && s.fDeep < 0.02f)
			{
				LeaveSoak(s);
				continue;
			}
			s.bStill = Stays() && !s.bGoes && fabs(fWide - s.fWide) < 0.15f && fabs(fDeep - s.fDeep) < 0.01f;

			LTVector vScale(s.fWide / 64.0f, s.fWide / 64.0f, VRGUN_SOAK);
			g_pLTClient->SetObjectScale(s.hObj, &vScale);
			g_pLTClient->SetObjectColor(s.hObj, s.fDeep, s.fDeep, s.fDeep, 1.0f);
			g_pLTClient->SetObjectFlags(s.hObj, FLAG_VISIBLE | FLAG_ROTATEABLESPRITE | FLAG_NOLIGHT | FLAG_FOGDISABLE);
		}
	}

	Stain* MakeStain(const IntersectInfo& info, float fFrom, float fTo, float fGrow, float fWait, float fLife, float fRun = 0.0f,
					 const char* pFile = LTNULL, bool bMultiply = true)
	{
		const int  nMost = Most();
		const bool bPool = fLife >= 90.0f;

		s_nStain %= nMost;
		static const char* const s_aFiles[4] = { "Sfx\\Test\\Spr\\BloodL1.spr", "Sfx\\Test\\Spr\\BloodL2.spr",
												 "Sfx\\Test\\Spr\\BloodL3.spr", "Sfx\\Test\\Spr\\BloodL4.spr" };
		LTVector           vNormal = info.m_Plane.m_Normal;
		ObjectCreateStruct create;

		// M-P5-33: (a pool is not wiped away by the next few drops)
		for (int i = 0; i < 48 && s_aStains[s_nStain].hObj && s_aStains[s_nStain].bPool && s_aStains[s_nStain].fAge < 60.0f; i++)
			s_nStain = (s_nStain + 1) % nMost;
		Stain&             s = s_aStains[s_nStain];

		s_nStain = (s_nStain + 1) % nMost;
		Leave(s);
		if (Stays())
		{
			fLife = 1.0e9f;
			for (int i = 0; i < 24; i++)	// (those whose turn is next)
			{
				Stain& old = s_aStains[(s_nStain + i) % nMost];
				float  fEnd = old.fAge - old.fWait + 5.0f;
				if (old.hObj && old.fLife > fEnd && !(old.bPool && old.fAge < 60.0f))
				{
					old.fLife = fEnd;
					old.bStill = false;
				}
			}
		}

		INIT_OBJECTCREATESTRUCT(create);
		create.m_ObjectType = OT_SPRITE;
		create.m_Flags = FLAG_ROTATEABLESPRITE | FLAG_NOLIGHT | FLAG_FOGDISABLE;
		create.m_Pos = info.m_Point + vNormal * Rnd(0.5f, 1.5f);
		SAFE_STRCPY(create.m_Filename, pFile ? pFile : s_aFiles[GetRandom(0, 3)]);
		LTVector vUp(0, 1, 0);
		g_pLTClient->AlignRotation(&create.m_Rotation, &vNormal, fRun > 0.0f ? &vUp : LTNULL);
		if (fRun <= 0.0f)
			g_pLTClient->RotateAroundAxis(&create.m_Rotation, &vNormal, Rnd(0.0f, MATH_CIRCLE));

		s.hObj = g_pLTClient->CreateObject(&create);
		if (!s.hObj)
			return LTNULL;

		uint32 dwFlags = 0;
		g_pLTClient->Common()->GetObjectFlags(s.hObj, OFT_Flags2, dwFlags);
		g_pLTClient->Common()->SetObjectFlags(s.hObj, OFT_Flags2, bMultiply ? dwFlags | FLAG2_MULTIPLY : dwFlags & ~FLAG2_MULTIPLY);

		s.fFrom = fFrom; s.fTo = fTo; s.fGrow = fGrow; s.fWait = fWait; s.fLife = fLife;
		s.fAge = 0.0f;
		s.bStill = false;
		s.bPool = bPool;
		s.fRun = fRun;
		s.vTop = create.m_Pos;
		if (bMultiply && fRun <= 0.0f)
			Drink(info, fFrom > fTo ? fFrom : fTo, fWait);
		return &s;
	}

	// What went through him, on the wall behind: more of it the nearer, and it runs.
	void Splash(const LTVector& vAt, const LTVector& vDir, float fPower)
	{
		int n = (int)(2.0f + 4.0f * fPower), i, k;

		for (i = 0; i < n; i++)
		{
			IntersectInfo info;
			LTVector      vWay = vDir + RndVec(i ? 0.34f : 0.05f);

			if (!Ray(vAt, vAt + vWay * 260.0f, &info))
				continue;

			float fFar = (info.m_Point - vAt).Mag(), f = 1.0f - fFar / 300.0f;
			float fSize = Rnd(0.10f, 0.24f) * (i ? 1.0f : 1.6f) * (0.5f + 0.5f * f) * (0.7f + 0.3f * fPower);

			MakeStain(info, fSize * 0.6f, fSize, 0.15f, fFar / 900.0f, Rnd(35.0f, 60.0f));
			if (info.m_Plane.m_Normal.y > 0.4f || info.m_Plane.m_Normal.y < -0.4f || GetRandom(0, 2) == 0)
				continue;
			for (k = GetRandom(1, 2); k > 0; k--)
			{
				IntersectInfo run = info, wall;
				LTVector      vSide(info.m_Plane.m_Normal.z, 0, -info.m_Plane.m_Normal.x);
				LTVector      vTop = info.m_Point + vSide * Rnd(-14.0f, 14.0f) * fSize * 2.0f, vBack = info.m_Plane.m_Normal * 4.0f;
				float         fRun = Rnd(14.0f, 52.0f) * (0.6f + 0.4f * fPower);

				// (not past the wall's edge, nor into the floor)
				if (!Ray(vTop + vBack, vTop - vBack, &wall) || !Ray(vTop + vBack - LTVector(0, fRun, 0), vTop - vBack - LTVector(0, fRun, 0), &wall))
					continue;
				run.m_Point = vTop;
				MakeStain(run, Rnd(0.022f, 0.045f), 0.0f, Rnd(2.5f, 6.0f), fFar / 900.0f + Rnd(0.1f, 0.5f), Rnd(30.0f, 50.0f), fRun);
			}
		}
	}

	void Throw(const LTVector& vAt, const LTVector& vVel, float fSize, float fLight)
	{
		Piece& c = s_aPieces[s_nPiece];
		bool   bPale = GetRandom(0, 5) == 0;		// (some of it is not flesh)

		s_nPiece = (s_nPiece + 1) % c_nBits;
		c.vPos = vAt;
		c.vVel = vVel;
		c.vOff = RndVec(fSize * 0.7f);
		c.vColor = (bPale ? LTVector(215, 165, 145) : LTVector(Rnd(150, 215), Rnd(14, 34), Rnd(12, 26))) * fLight;
		c.fSize = bPale ? fSize * 0.6f : fSize;
		c.fLeft = Rnd(14.0f, 24.0f);
		c.fTrail = 0.0f;
		c.nBounced = 0;
		c.bLies = false;
	}

	// They fly, bounce once or twice, and lie; one that lies costs nothing more.
	void MovePieces(float fTime)
	{
		s_fSplat -= fTime;
		for (int i = 0; i < c_nBits; i++)
		{
			Piece& c = s_aPieces[i];

			if (c.fLeft <= 0.0f)
				continue;
			c.fLeft -= fTime;
			if (!c.bLies)
			{
				IntersectInfo info;

				c.vVel.y -= 900.0f * fTime;
				LTVector vTo = c.vPos + c.vVel * fTime;
				if (Ray(c.vPos, vTo, &info))
				{
					LTVector n = info.m_Plane.m_Normal;
					float    fInto = c.vVel.Dot(n), fHard = -fInto;

					c.vPos = info.m_Point + n * (c.fSize * 0.4f + 0.2f);
					c.vVel = (c.vVel - n * (fInto * 1.25f)) * 0.45f;
					if (c.nBounced++ < 2)
						MakeStain(info, 0.04f, Rnd(0.05f, 0.11f) * (0.6f + c.fSize * 0.4f), 0.4f, 0.0f, Rnd(25.0f, 45.0f));
					if (fHard > 150.0f && s_fSplat <= 0.0f)
					{
						s_fSplat = 0.25f;
						g_pClientSoundMgr->PlaySoundFromPos(c.vPos, (char*)(GetRandom(0, 1) ? "Guns\\Snd\\Impacts\\Flesh\\impact1.wav" :
							"Guns\\Snd\\Impacts\\Flesh\\impact2.wav"), 350.0f, SOUNDPRIORITY_MISC_LOW, 0, 45);
					}
					if (n.y > 0.6f && (c.vVel.Mag() < 60.0f || c.nBounced > 3))
						c.bLies = true;
				}
				else
					c.vPos = vTo;
				if (c.fLeft < 8.0f || c.vPos.y < -30000.0f)
					c.fLeft = 0.0f;		// (it never came down)

				c.fTrail -= fTime;
				if (c.fTrail <= 0.0f && c.nBounced == 0)
				{
					c.fTrail = 0.035f;
					Drop(c.vPos, c.vVel * 0.25f + RndVec(12.0f), Rnd(0.2f, 0.45f), Shade(c.vPos));
				}
			}

			for (int k = 0; k < 2; k++)
			{
				Bit& b = s_aBits[i * 2 + k];

				b.vPos = k ? c.vPos + c.vOff : c.vPos;
				b.vColor = k ? c.vColor * 0.7f : c.vColor;
				b.fSize = k ? c.fSize * 0.75f : c.fSize;
				b.fAlpha = 1.0f;
				b.fLife = 3.0f;
				b.fLeft = c.fLeft;
			}
		}
	}

	// Where a drop that leaves vAt at vVel comes down.
	void Land(const LTVector& vAt, const LTVector& vVel, float fSize)
	{
		const float   c_fStep = 0.12f;
		LTVector      v = vAt, vNow = vVel;
		IntersectInfo info;

		for (int i = 0; i < 7; i++)
		{
			LTVector vTo = v + vNow * c_fStep;
			if (Ray(v, vTo, &info))
			{
				MakeStain(info, fSize, fSize, 0.0f, i * c_fStep, Rnd(20.0f, 40.0f));
				return;
			}
			v = vTo;
			vNow.y -= 800.0f * c_fStep;
		}
	}

	bool Ready(Cloud& c, char* pTexture, int nAll)
	{
		if (c.hObj)
			return true;

		ObjectCreateStruct create;
		INIT_OBJECTCREATESTRUCT(create);
		create.m_ObjectType = OT_PARTICLESYSTEM;
		create.m_Flags = 0;
		create.m_Rotation.Init();
		c.hObj = g_pLTClient->CreateObject(&create);
		if (!c.hObj)
			return false;

		g_pLTClient->SetupParticleSystem(c.hObj, pTexture, 0.0f, PS_NEVERDIE | PS_DUMB, 4000.0f);

		LTVector    vNone(0, 0, 0);
		LTParticle *pPart, *pTail;
		int         i = 0;

		g_pLTClient->AddParticles(c.hObj, nAll, &vNone, &vNone, &vNone, &vNone, &vNone, &vNone, 1000.0f, 1000.0f);
		if (g_pLTClient->GetParticles(c.hObj, &pPart, &pTail))
			for (; pPart && pPart != pTail && i < nAll; pPart = pPart->m_pNext)
				c.ppParts[i++] = pPart;
		c.nSeen = i;
		return i > 0;
	}

	void Move(Cloud& c, int nAll, const LTVector& vCenter, float fTime, float fFall, float fDrag)
	{
		bool  bAny = false;
		float fKeep = (float)exp(-fDrag * fTime);

		// M-P5-51: (nothing in the air, and nothing to take away)
		for (int k = 0; k < nAll && !bAny; k++)
			bAny = c.pBits[k].fLeft > 0.0f;
		if (!bAny && !c.bShown)
			return;
		c.bShown = bAny;

		for (int i = 0; i < nAll; i++)
		{
			Bit& b = c.pBits[i];

			if (b.fLeft > 0.0f)
			{
				bAny = true;
				if (i < c.nBits)
				{
					b.vVel = b.vVel * fKeep;
					b.vVel.y -= fFall * fTime;
					b.vPos = b.vPos + b.vVel * fTime;
					b.fSize += b.fGrow * fTime;
				}
				b.fLeft -= fTime;
			}

			if (!c.hObj || i >= c.nSeen)
				continue;

			LTParticle* p = c.ppParts[i];
			if (b.fLeft > 0.0f)
			{
				LTVector vPos = b.vPos - vCenter;
				float    f = b.fLeft / b.fLife * 1.5f;

				g_pLTClient->SetParticlePos(c.hObj, p, &vPos);
				p->m_Size = b.fSize;
				p->m_Color = b.vColor;
				p->m_Alpha = b.fAlpha * (f < 1.0f ? f : 1.0f);
			}
			else if (p->m_Size != 0.0f)
			{
				LTVector vNone(0, 0, 0);

				g_pLTClient->SetParticlePos(c.hObj, p, &vNone);
				p->m_Size = p->m_Alpha = 0.0f;
			}
		}

		if (c.hObj)
		{
			LTVector vPos = vCenter;

			g_pLTClient->SetObjectPos(c.hObj, &vPos);
			g_pLTClient->SetObjectFlags(c.hObj, bAny ? FLAG_VISIBLE : 0);
		}
	}
}

void P5Blood_Init()
{
	s_vtAmount.Init(g_pLTClient, "BloodAmount", LTNULL, 1.0f);
	s_vtChunks.Init(g_pLTClient, "GoreChunks", LTNULL, 1.0f);
}

bool P5Blood_Gore()
{
	CGameSettings* pSettings = g_pInterfaceMgr ? g_pInterfaceMgr->GetSettings() : LTNULL;
	return pSettings && pSettings->Gore();
}

float P5Blood_Amount()
{
	CGameSettings* pSettings = g_pInterfaceMgr ? g_pInterfaceMgr->GetSettings() : LTNULL;

	if (!pSettings || !pSettings->Gore() || !s_vtAmount.IsInitted())
		return 0.0f;

	float f = s_vtAmount.GetFloat();
	f = f < 0.0f ? 0.0f : f > 4.0f ? 4.0f : f;
	return GetConsoleInt("BigBlood", 0) ? f * 2.0f : f;
}

void P5Blood_Hit(const LTVector& vAt, const LTVector& vDir, bool bBody, float fDamage, bool bHead, bool bLight)
{
	float    fAmount = P5Blood_Amount();
	LTVector vCam;
	int      i, n;

	// (a shot into a ragdoll is seen here before the server tells of it, and
	// there where the server has the body)
	if (bBody)
		s_fSinceBody = 0.0f;
	else if (s_fSinceBody < 0.2f)
		return;
	if (fAmount <= 0.0f)
		return;

	g_pLTClient->GetObjectPos(g_pGameClientShell->GetCamera(), &vCam);
	vCam = vCam - vAt;
	if (vCam.Mag() < 45.0f)
		return;				// (the player's own: not in his eyes)

	// the harder it hits the more; and of many at once each brings less
	float fPower = fDamage / 40.0f;
	fPower = (fPower < 0.6f ? 0.6f : fPower > 1.8f ? 1.8f : fPower) * (bHead ? 1.7f : bLight ? 0.65f : 1.0f);		// (M-P5-32: bLight: a pistol's)
	float fShare = 1.0f / (1.0f + s_fMuch);
	s_fMuch += 1.0f;
	fAmount *= fPower * fShare;

	float    fLight = Shade(vAt);
	LTVector vOut = vAt + vDir * 10.0f;
	int      nMost = 40;

	// behind him a cloud, before him a puff
	for (n = (int)((bHead ? 14 : 22) * fAmount + 0.5f), i = 0; i < n && i < nMost * 2; i++)
		Mist(vOut + RndVec(3.0f), vDir * Rnd(20.0f, 420.0f) + RndVec(bHead ? 120.0f : 80.0f) + LTVector(0, 20, 0), Rnd(0.4f, 1.4f), Rnd(1.6f, 4.4f),
			 Rnd(0.5f, 0.95f), fLight);
	for (n = (int)(10 * fAmount + 0.5f), i = 0; i < n && i < nMost; i++)
		Mist(vAt - vDir * 3.0f + RndVec(1.5f), vDir * Rnd(-190.0f, -20.0f) + RndVec(60.0f), Rnd(0.3f, 0.8f), Rnd(1.0f, 2.8f),
			 Rnd(0.6f, 1.0f), fLight);

	for (n = (int)(26 * fAmount + 0.5f), i = 0; i < n && i < nMost * 2; i++)
	{
		LTVector vVel = vDir * Rnd(60.0f, 420.0f) + RndVec(85.0f) + LTVector(0, 70, 0);
		Drop(i % 4 ? vOut : vAt, i % 4 ? vVel : vVel * -0.35f, Rnd(0.25f, 0.9f), fLight);
		if (i % 5 == 0)
			Land(vOut, vVel, Rnd(0.06f, 0.18f));
	}

	Splash(vOut, vDir, fAmount > 2.5f ? 2.5f : fAmount);

	float fChunks = s_vtChunks.IsInitted() ? s_vtChunks.GetFloat() : 1.0f;
	fChunks = fChunks < 0.0f ? 0.0f : fChunks > 3.0f ? 3.0f : fChunks;
	n = (int)((bHead ? 5.0f : bLight ? 0.6f : 3.0f) * fAmount * fChunks + Rnd(0.0f, 1.0f));
	for (i = 0; i < n && i < 24; i++)
	{
		// most go on with the bullet, a few come back
		LTVector vVel = vDir * (i % 4 ? Rnd(70.0f, 330.0f) : Rnd(-120.0f, -30.0f)) + RndVec(95.0f) + LTVector(0, Rnd(40.0f, bHead ? 260.0f : 170.0f), 0);
		Throw(vOut + RndVec(2.0f), vVel, Rnd(0.55f, bHead ? 1.5f : 1.25f), fLight);
	}
}

// M-P5-33: something has come off him there and goes along vDir.
void P5Blood_Gib(const LTVector& vAt, const LTVector& vDir, float fBig)
{
	float    fAmount = P5Blood_Amount() * fBig, fLight = Shade(vAt);
	LTVector vFrom = vAt;
	LTVector vCam;
	int      i, n;

	if (fAmount <= 0.0f)
		return;

	g_pLTClient->GetObjectPos(g_pGameClientShell->GetCamera(), &vCam);
	vCam = vCam - vAt;
	bool bNear = vCam.Mag() < 45.0f;		// (what is in the air there would be all she sees)

	for (n = (int)(26 * fAmount), i = 0; !bNear && i < n && i < 80; i++)
		Mist(vAt + RndVec(4.0f), vDir * Rnd(0.0f, 230.0f) + RndVec(130.0f) + LTVector(0, 30, 0), Rnd(0.4f, 1.3f), Rnd(2.0f, 5.0f), Rnd(0.55f, 0.95f), fLight);
	for (n = (int)(44 * fAmount), i = 0; i < n && i < 120; i++)
	{
		LTVector vVel = vDir * Rnd(10.0f, 280.0f) + RndVec(170.0f) + LTVector(0, 110, 0);
		if (!bNear)
			Drop(vAt + RndVec(2.0f), vVel, Rnd(0.3f, 1.0f), fLight);
		if (i % 6 == 0)
			Land(vAt, vVel, Rnd(0.08f, 0.22f));
	}

	float fChunks = s_vtChunks.IsInitted() ? s_vtChunks.GetFloat() : 1.0f;
	fChunks = fChunks < 0.0f ? 0.0f : fChunks > 3.0f ? 3.0f : fChunks;
	for (n = (int)(9 * fAmount * fChunks), i = 0; i < n && i < 36; i++)
		Throw(vAt + RndVec(3.0f), vDir * Rnd(20.0f, 240.0f) + RndVec(150.0f) + LTVector(0, Rnd(60.0f, 260.0f), 0), Rnd(0.6f, 1.8f), fLight);

	Splash(vAt, vDir, fAmount > 2.0f ? 2.0f : fAmount);
	g_pClientSoundMgr->PlaySoundFromPos(vFrom, (char*)(GetRandom(0, 1) ? "Sfx\\Debris\\Snd\\Food\\Gib_1.wav" :
		"Sfx\\Debris\\Snd\\Food\\Gib_2.wav"), 900.0f, SOUNDPRIORITY_MISC_MEDIUM);
	g_pClientSoundMgr->PlaySoundFromPos(vFrom, "Guns\\Snd\\Impacts\\Projectile\\Flesh\\impact1.wav", 900.0f, SOUNDPRIORITY_MISC_MEDIUM);
}

void P5Blood_Spurt(const LTVector& vAt, const LTVector& vOut, float fHow)
{
	float fLight = Shade(vAt);
	int   n = (int)(4 * fHow * P5Blood_Amount() + Rnd(0.0f, 1.0f));

	for (int i = 0; i < n; i++)
		Drop(vAt + RndVec(0.5f), vOut * (Rnd(60.0f, 130.0f) * (0.4f + 0.6f * fHow)) + RndVec(14.0f) + LTVector(0, 40, 0),
			 Rnd(0.25f, 0.65f), fLight);
	if (n)
		Mist(vAt + vOut * 2.0f, vOut * Rnd(30.0f, 70.0f) + RndVec(10.0f), Rnd(0.3f, 0.6f), Rnd(0.8f, 1.6f), 0.7f * fHow, fLight);
}

void P5Blood_Cut(const LTVector& vAt, const LTVector& vDir, float fHow)
{
	float fAmount = P5Blood_Amount() * (0.35f + 0.65f * fHow), fLight = Shade(vAt);
	int   i, n;

	if (fAmount <= 0.0f)
		return;
	for (n = (int)(18 * fAmount + 0.5f), i = 0; i < n && i < 40; i++)
	{
		LTVector vVel = vDir * Rnd(40.0f, 250.0f) + RndVec(50.0f) + LTVector(0, 55, 0);
		Drop(vAt + RndVec(1.0f), vVel, Rnd(0.22f, 0.7f), fLight);
		if (i % 5 == 0)
			Land(vAt, vVel, Rnd(0.05f, 0.14f));
	}
	for (n = (int)(5 * fAmount + 0.5f), i = 0; i < n && i < 12; i++)
		Mist(vAt + RndVec(1.0f), vDir * Rnd(20.0f, 140.0f) + RndVec(25.0f), Rnd(0.25f, 0.6f), Rnd(0.8f, 2.2f), Rnd(0.4f, 0.8f), fLight);
	Splash(vAt, vDir, fAmount > 1.2f ? 0.6f : fAmount * 0.5f);
}

void P5Blood_Drip(const LTVector& vFrom)
{
	if (P5Blood_Amount() > 0.0f)
		Land(vFrom, RndVec(25.0f), Rnd(0.03f, 0.08f));
}

void P5Blood_Smear(const LTVector& vOver)
{
	IntersectInfo info;

	if (P5Blood_Amount() > 0.0f && Ray(vOver + LTVector(0, 4, 0), vOver - LTVector(0, 22, 0), &info) && info.m_Plane.m_Normal.y > 0.6f)
		MakeStain(info, 0.08f, Rnd(0.10f, 0.19f), 0.5f, 0.0f, Rnd(35.0f, 60.0f));
}

void P5Blood_Hand(const LTVector& vAt, const LTVector& vOut)
{
	IntersectInfo info;

	if (P5Blood_Amount() > 0.0f && Ray(vAt + vOut * 3.0f, vAt - vOut * 9.0f, &info))
		MakeStain(info, 0.06f, Rnd(0.07f, 0.13f), 0.3f, 0.0f, Rnd(35.0f, 60.0f));
}

void P5Blood_Splat(const IntersectInfo& info, const char* pFile, float fFrom, float fTo, bool bMultiply, float fLife)
{
	MakeStain(info, fFrom, fTo, fFrom == fTo ? 0.0f : 3.0f, 0.0f, fLife, 0.0f, pFile, bMultiply);
}

void P5Blood_Pool(const LTVector& vOver)
{
	float         fAmount = P5Blood_Amount();
	IntersectInfo info, edge;

	if (fAmount <= 0.0f || !Ray(vOver + LTVector(0, 6, 0), vOver - LTVector(0, 40, 0), &info) || info.m_Plane.m_Normal.y < (Snow(info) ? 0.45f : 0.7f))
		return;

	float fSize = (fAmount < 1.0f ? 0.6f + 0.4f * fAmount : fAmount > 2.0f ? 1.4f : 0.6f + 0.4f * fAmount) * 0.75f;
	for (int i = 0; i < 4; i++)
	{
		// several, a little apart, are no circle; and none over an edge
		LTVector v = vOver + LTVector(Rnd(-9.0f, 9.0f), 0, Rnd(-9.0f, 9.0f)) * (i ? 1.0f : 0.0f);
		float    f = fSize * Rnd(0.6f, 1.0f);
		int      k;

		if (!Ray(v + LTVector(0, 6, 0), v - LTVector(0, 40, 0), &edge))
			continue;
		const bool bSnow = Snow(edge);			// M-P5-54: (a drift is steep)
		if (edge.m_Plane.m_Normal.y < (bSnow ? 0.45f : 0.7f))
			continue;
		for (k = 0; k < 4; k++)
		{
			IntersectInfo side;
			LTVector      vSide = edge.m_Point + LTVector(k == 0 ? 1.0f : k == 1 ? -1.0f : 0.0f, 0, k == 2 ? 1.0f : k == 3 ? -1.0f : 0.0f) * (f * 32.0f);
			if (bSnow)
			{
				const LTVector n = edge.m_Plane.m_Normal, d = vSide - edge.m_Point;
				vSide.y -= (d.x * n.x + d.z * n.z) / n.y;
			}
			if (!Ray(vSide + LTVector(0, 6, 0), vSide - LTVector(0, 8, 0), &side))
				f *= 0.6f;
		}
		MakeStain(edge, f * 0.12f, f, Rnd(6.0f, 11.0f), i * 0.4f, 90.0f);
	}
}

int P5Blood_NewPatch()
{
	s_nPatch = (s_nPatch + 1) % c_nPatches;
	return s_nPatch;
}

void P5Blood_Patch(int nPatch, const LTVector& vAt, float fSize)
{
	Bit& b = s_aMist[c_nMist + nPatch];

	b.vPos = vAt;
	b.vColor = LTVector(95, 4, 4) * Shade(vAt);
	b.fSize = fSize;
	b.fAlpha = 0.95f;
	b.fLeft = b.fLife = 0.2f;
}

void P5Blood_Update(float fTime)
{
	int i;

	s_fSinceBody += fTime;
	P5Marks_Update(fTime);		// M-P8-37
	s_fMuch *= (float)exp(-12.0f * fTime);
	MovePieces(fTime);

	bool bAir = false;
	for (i = 0; i < c_nMist + c_nPatches && !bAir; i++)  bAir = s_aMist[i].fLeft > 0.0f;
	for (i = 0; i < c_nDrops && !bAir; i++)				 bAir = s_aDrops[i].fLeft > 0.0f;

	bool bBits = false;
	for (i = 0; i < c_nBits && !bBits; i++)				 bBits = s_aPieces[i].fLeft > 0.0f;
	if (bBits)
		Ready(s_Bits, "SFX\\Smoke\\SprTex\\Smk02.dtx", c_nBits * 2);
	if (bAir)
	{
		Ready(s_Mist, "SFX\\Smoke\\SprTex\\Smoke2_10.dtx", c_nMist + c_nPatches);
		Ready(s_Drops, "SFX\\Smoke\\SprTex\\Smk02.dtx", c_nDrops);
	}

	if (s_Mist.hObj || s_Drops.hObj || s_Bits.hObj)
	{
		LTVector   vPos, vR, vU, vF;
		LTRotation rRot;

		g_pLTClient->GetObjectPos(g_pGameClientShell->GetCamera(), &vPos);
		g_pLTClient->GetObjectRotation(g_pGameClientShell->GetCamera(), &rRot);
		g_pLTClient->GetRotationVectors(&rRot, &vU, &vR, &vF);
		vPos = vPos + vF * 40.0f;
		Move(s_Mist, c_nMist + c_nPatches, vPos, fTime, 22.0f, 5.0f);
		Move(s_Drops, c_nDrops, vPos, fTime, 800.0f, 0.4f);
		Move(s_Bits, c_nBits * 2, vPos, fTime, 0.0f, 0.0f);
	}

	for (i = 0; i < c_nStains; i++)
	{
		Stain& s = s_aStains[i];

		if (!s.hObj)
			continue;

		s.fAge += fTime;
		float fAge = s.fAge - s.fWait;
		if (fAge < 0.0f)
			continue;
		if (fAge > s.fLife)
		{
			Leave(s);
			continue;
		}

		// it spreads fast, then slowly
		float    f = s.fGrow > 0.0f && fAge < s.fGrow ? 1.0f - fAge / s.fGrow : 0.0f;
		float    fScale = s.fTo + (s.fFrom - s.fTo) * f * f;
		float    fFade = (s.fLife - fAge) / 5.0f;

		if (s.bStill && fFade >= 1.0f)
			continue;			// (as it was)
		s.bStill = f == 0.0f && fFade >= 1.0f;

		LTVector vScale(fScale, fScale, 1.0f);

		// one that runs: as wide as ever, longer and longer, from where it began
		// (the picture is 128 to a side)
		if (s.fRun > 0.0f)
		{
			float    fLong = s.fRun * (1.0f - f * f);
			LTVector vMiddle = s.vTop - LTVector(0, fLong * 0.5f, 0);

			vScale = LTVector(s.fFrom, fLong / 128.0f + 0.01f, 1.0f);
			g_pLTClient->SetObjectPos(s.hObj, &vMiddle);
		}

		g_pLTClient->SetObjectScale(s.hObj, &vScale);
		g_pLTClient->SetObjectColor(s.hObj, 1.0f, 1.0f, 1.0f, fFade < 1.0f ? fFade : 1.0f);
		g_pLTClient->SetObjectFlags(s.hObj, FLAG_VISIBLE | FLAG_ROTATEABLESPRITE | FLAG_NOLIGHT | FLAG_FOGDISABLE);
	}
	MoveSoaks(fTime);
}

void P5Blood_Reset()
{
	int i;

	P5Marks_Reset();

	for (i = 0; i < c_nStains; i++)
		Leave(s_aStains[i]);
	for (i = 0; i < c_nSoaks; i++)
		LeaveSoak(s_aSoaks[i]);
	if (s_Mist.hObj)  g_pLTClient->DeleteObject(s_Mist.hObj);
	if (s_Drops.hObj) g_pLTClient->DeleteObject(s_Drops.hObj);
	if (s_Bits.hObj)  g_pLTClient->DeleteObject(s_Bits.hObj);
	s_Mist.hObj = s_Drops.hObj = s_Bits.hObj = LTNULL;
	for (i = 0; i < c_nBits; i++)			   s_aPieces[i].fLeft = 0.0f;
	for (i = 0; i < c_nBits * 2; i++)		   s_aBits[i].fLeft = 0.0f;
	for (i = 0; i < c_nMist + c_nPatches; i++) s_aMist[i].fLeft = 0.0f;
	for (i = 0; i < c_nDrops; i++)			   s_aDrops[i].fLeft = 0.0f;
}

#endif // NOLF_NATIVE
