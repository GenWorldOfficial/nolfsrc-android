// ----------------------------------------------------------------------- //
//
// MODULE  : p8_knife.cpp
//
// PURPOSE : Package P8 (MODERN.md), M-P8-25: a knife, in a headset.
//
//           It is in a sheath on her chest, for either hand's grip.  In the
//           hand the trigger turns it over: the point up, or down.  Pushed
//           point first it goes in, drawn past with its edge it cuts, each as
//           hard as the hand does it.  Let go of while it is in somebody it
//           stays there; thrown it flies, and sticks in people, wood and
//           earth, and falls off stone and metal.  A hand at the empty sheath
//           has it back, wherever it was.
//
//           The game knows nothing of it: it is no weapon of hers, and what it
//           does is told as a fist's blows are (CP_PUNCH, object/p5_kick.cpp).
//           Its shape: native/arms/knife.py.
//
//           VRKnife 0: there is none.  VRKnifeDown, VRKnifeRight: where the
//           sheath is, centimetres more than it would be.  VRKnifeSpeed: how
//           fast it must be to do anything, 1 as made.  VRKnifeAim: how much a
//           throw is helped, 0 not at all.
//
//           Native port only (NOLF_NATIVE).
//
// ----------------------------------------------------------------------- //

#include "stdafx.h"
#include "cshell/p8_knife.h"

#ifdef NOLF_NATIVE

#include "GameClientShell.h"
#include "ClientSoundMgr.h"
#include "CommonUtilities.h"
#include "SurfaceFunctions.h"
#include "VarTrack.h"
#include "cshell/p5_blood.h"
#include "cshell/p5_ragdoll.h"
#include "cshell/p7_rumble.h"
#include "cshell/p8_fist.h"
#include "../vrgun.h"

#include <math.h>

extern CGameClientShell* g_pGameClientShell;

namespace
{
	const float	c_fSize = 59.0f;		// units a metre of it: it is as large as her hands are
	const float	c_fTip = 0.232f, c_fGuard = 0.062f, c_fPommel = -0.067f, c_fHeavy = 0.050f;	// metres, along it
	const float	c_fFalls = 400.0f;		// (a little less than all else does)

	enum Where { SHEATH, HAND, FLIES, LIES, STUCK };

	VarTrack	s_vtOn, s_vtDown, s_vtRight, s_vtSpeed, s_vtAim;

	Where		s_eIs = SHEATH;
	int			s_nHand;					// HAND: whose
	bool		s_aWas[2], s_aMine[2];		// the grips; one that is still for the knife alone
	bool		s_aNear[2];
	bool		s_bTurned, s_bTrigger;
	float		s_fTurned;					// 0 the point up, 1 down
	LTVector	s_vAt, s_vX, s_vY, s_vZ;	// the handle's middle; its side, edge, blade
	LTVector	s_vVel, s_vSpin;
	float		s_fAge, s_fBlood, s_fUnits = 53.6f;
	int			s_nBounced;
	LTVector	s_vFloor;

	// in the hand: how its point and its middle move, by the arm alone
	LTVector	s_aRoomWas[3], s_aWorldWas[3], s_aMoves[3];
	bool		s_bMoves;
	bool		s_bIn;						// it is in somebody
	LTVector	s_vWound;
	float		s_fWait, s_fClink, s_fSwish;

	// what it sticks in: a joint of one who lives, a part of a body; neither: the world
	HOBJECT		s_hIn;
	char		s_szNode[40];
	P5Pin		s_Pin;
	bool		s_bPin;
	float		s_fSeeks;					// he has died: his body is about to be there
	LTVector	s_vOff, s_aOff[2];			// its place, blade and edge in that one's axes

	LTVector	s_vSheath, s_vSheathZ, s_vSheathY;
	bool		s_bSheath;

	float Var(VarTrack& vt, float f) { return vt.IsInitted() ? vt.GetFloat() : f; }
	LTVector Across(const LTVector& a, const LTVector& b)
	{
		return LTVector(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
	}
	LTVector Unit(const LTVector& v, const LTVector& vElse)
	{
		float f = v.Mag();
		return f > 0.0001f ? v * (1.0f / f) : vElse;
	}
	LTVector About(const LTVector& v, const LTVector& k, float f)
	{
		float c = (float)cos(f), s = (float)sin(f);
		return v * c + Across(k, v) * s + k * (k.Dot(v) * (1.0f - c));
	}
	float Clamp01(float f) { return f < 0.0f ? 0.0f : f > 1.0f ? 1.0f : f; }
	LTVector Along(float f) { return s_vAt + s_vZ * (f * c_fSize); }		// metres from the handle's middle

	void Point(const LTVector& vZ, const LTVector& vY)
	{
		s_vZ = Unit(vZ, LTVector(0.0f, 0.0f, 1.0f));
		s_vY = Unit(vY - s_vZ * vY.Dot(s_vZ), Unit(Across(s_vZ, LTVector(0.31f, 0.93f, 0.17f)), LTVector(0.0f, 1.0f, 0.0f)));
		s_vX = Across(s_vY, s_vZ);
	}

	void Heard(const char* pName, const LTVector& vAt, float fRadius, int nVolume)
	{
		LTVector v = vAt;
		g_pClientSoundMgr->PlaySoundFromPos(v, (char*)pName, fRadius, SOUNDPRIORITY_PLAYER_MEDIUM, 0, nVolume);
	}
	void Flesh(const LTVector& vAt) { Heard(GetRandom(0, 1) ? "Guns\\Snd\\impacts\\flesh\\impact1.wav" : "Guns\\Snd\\impacts\\flesh\\impact2.wav", vAt, 500.0f, 90); }

	LTBOOL NoPeople(HOBJECT hObj, void*)
	{
		uint32 nType = g_pLTClient->GetObjectType(hObj);
		return nType != OT_MODEL && nType != OT_CONTAINER && nType != OT_SPRITE;
	}
	bool Ray(const LTVector& vFrom, const LTVector& vTo, ClientIntersectInfo* pInfo)
	{
		ClientIntersectQuery q;
		q.m_From = vFrom;
		q.m_To = vTo;
		q.m_Flags = INTERSECT_OBJECTS | IGNORE_NONSOLID | INTERSECT_HPOLY;
		q.m_FilterFn = NoPeople;
		return g_pLTClient->IntersectSegment(&q, pInfo) != LTFALSE;
	}
	// what a point goes into, and what it glances off
	bool Soft(SurfaceType e)
	{
		switch (e)
		{
			case 10 : case 11 :				// stone
			case 20 : case 21 : case 23 :	// metal
			case 40 : case 41 :				// glass
			case 101 : case 9 : case 8 : case 205 :
				return false;
		}
		return true;
	}
	void Strikes(const LTVector& vAt, SurfaceType e, int nVolume)
	{
		if (e == 20 || e == 21 || e == 23 || e == 101 || e == 9)
			Heard("Guns\\Snd\\impacts\\metal_sm\\impact1.wav", vAt, 700.0f, nVolume);
		else if (Soft(e))
			Heard(GetRandom(0, 1) ? "Guns\\Snd\\impacts\\wood\\impact1.wav" : "Guns\\Snd\\impacts\\wood\\impact2.wav", vAt, 600.0f, nVolume * 7 / 10);
		else
			Heard(GetRandom(0, 1) ? "SFX\\Debris\\Snd\\SmallMetal\\gib_1.wav" : "SFX\\Debris\\Snd\\SmallMetal\\gib_2.wav", vAt, 700.0f, nVolume);
	}

	// ---- what it is stuck in -------------------------------------------------

	bool Frame(LTVector* pO, LTVector* a)
	{
		if (s_bPin)
			return P5Ragdoll_PinAt(s_Pin, pO, a);
		HMODELNODE h;
		LTransform tr;
		if (!s_hIn)
			return false;
		if (g_pModelLT->GetNode(s_hIn, s_szNode, h) != LT_OK || g_pModelLT->GetNodeTransform(s_hIn, h, tr, LTTRUE) != LT_OK)
			return false;
		*pO = tr.m_Pos;
		g_pMathLT->GetRotationVectors(tr.m_Rot, a[0], a[1], a[2]);
		return true;
	}
	bool Fasten()
	{
		LTVector o, a[3];
		if (!Frame(&o, a))
			return false;
		LTVector d = s_vAt - o;
		s_vOff.Init(d.Dot(a[0]), d.Dot(a[1]), d.Dot(a[2]));
		s_aOff[0].Init(s_vZ.Dot(a[0]), s_vZ.Dot(a[1]), s_vZ.Dot(a[2]));
		s_aOff[1].Init(s_vY.Dot(a[0]), s_vY.Dot(a[1]), s_vY.Dot(a[2]));
		return true;
	}
	bool Lives(HOBJECT hObj)				// he is there still, and no body yet
	{
		CSpecialFXList* pList = g_pGameClientShell->GetSFXMgr()->GetFXList(SFX_CHARACTER_ID);
		for (int i = 0; pList && i < pList->GetSize(); i++)
			if ((*pList)[i] && (*pList)[i]->GetServerObj() == hObj)
				return true;
		return false;
	}
	bool StickIn(HOBJECT hObj, const char* pNode)
	{
		LTVector v;
		s_hIn = hObj;
		s_fSeeks = 0.0f;
		// (one who is down and lives is a ragdoll: joints do not say where he is)
		s_bPin = P5Ragdoll_Pin(Along(c_fGuard), Along(c_fTip), 20.0f, hObj, &s_Pin, &v);
		strncpy(s_szNode, pNode ? pNode : "", sizeof(s_szNode) - 1);
		s_fAge = 0.0f;
		if (!Fasten())
			return false;
		s_eIs = STUCK;
		return true;
	}

	void Fall(const LTVector& vVel)
	{
		s_eIs = FLIES;
		s_vVel = vVel;
		s_vSpin.Init();
		s_fAge = 0.0f;
		s_nBounced = 3;
		s_hIn = LTNULL;
		s_bPin = false;
	}
	void Sheathe(bool bHeard)
	{
		s_eIs = SHEATH;
		s_hIn = LTNULL;
		s_bPin = s_bIn = false;
		s_fBlood *= 0.25f;					// (it is wiped)
		if (bHeard)
			Heard("Guns\\Snd\\Barrette\\deselect.wav", s_vSheath, 300.0f, 80);
	}

	// ---- in the hand ---------------------------------------------------------

	void Hold(const P8KnifeHand& h, float fTime)
	{
		float fTo = s_bTurned ? 1.0f : 0.0f, fStep = fTime / 0.16f;
		s_fTurned += fTo > s_fTurned ? __min(fStep, fTo - s_fTurned) : -__min(fStep, s_fTurned - fTo);
		float f = s_fTurned * s_fTurned * (3.0f - 2.0f * s_fTurned) * MATH_PI;
		// over the knuckles, and half round itself, so that the edge is out again
		LTVector vZ = h.vUp * (float)cos(f) + h.vFront * (float)sin(f), vY = h.vFront * (float)cos(f) - h.vUp * (float)sin(f);
		s_vAt = h.vAt;
		Point(vZ, About(vY, vZ, f));
	}

	void Take(int nHand, const P8KnifeHand& h, bool bPulled)
	{
		// (turned as it came)
		s_bTurned = s_eIs != SHEATH && s_vZ.Dot(h.vUp) < -0.2f;
		s_fTurned = s_bTurned ? 1.0f : 0.0f;
		s_eIs = HAND;
		s_nHand = nHand;
		s_hIn = LTNULL;
		s_bPin = s_bMoves = s_bIn = false;
		s_bTrigger = true;
		s_aMine[nHand] = true;
		s_fWait = 0.15f;
		P7Rumble_Hand(nHand, bPulled ? 0.8f : 0.55f, bPulled ? 90 : 40);
	}

	// Whom it was meant for: he who is nearly in its way is in it, as far as it was off
	LTVector Meant(const LTVector& vVel)
	{
		const float fSpeed = vVel.Mag(), fMost = DEG2RAD(9.0f) * Var(s_vtAim, 1.0f);
		LTVector    vBest = vVel;
		float       fBest = fMost;
		CSpecialFXList* pList = g_pGameClientShell->GetSFXMgr()->GetFXList(SFX_CHARACTER_ID);
		for (int i = 0; pList && i < pList->GetSize(); i++)
		{
			HOBJECT      hObj = (*pList)[i] ? (*pList)[i]->GetServerObj() : LTNULL;
			HMODELNODE   h;
			LTransform   tr;
			ClientIntersectInfo info;
			if (!hObj || hObj == g_pLTClient->GetClientObject() || g_pModelLT->GetNode(hObj, "Torso_u_node", h) != LT_OK ||
				g_pModelLT->GetNodeTransform(hObj, h, tr, LTTRUE) != LT_OK)
				continue;
			LTVector d = tr.m_Pos - s_vAt;
			float    fFar = d.Mag(), fTime = fFar / fSpeed;
			if (fFar > 18.0f * s_fUnits || fFar < 10.0f)
				continue;
			d.y += 0.5f * c_fFalls * fTime * fTime;			// (it falls on its way)
			LTVector vTo = Unit(d, vVel);
			float    f = vTo.Dot(vVel) / fSpeed;
			f = f > 0.9999f ? 0.0f : (float)acos(f < -1.0f ? -1.0f : f);
			if (f < fBest && !Ray(s_vAt, tr.m_Pos, &info))
			{
				fBest = f;
				vBest = vTo * fSpeed;
			}
		}
		return vBest;
	}

	// It is let go of
	void Let(const LTVector& vBody)
	{
		LTVector v;
		P8Met    met;
		if ((s_vAt - s_vSheath).Mag() < 0.17f * s_fUnits && s_bSheath)
		{
			P7Rumble_Hand(s_nHand, 0.5f, 35);
			Sheathe(true);
			return;
		}
		if (s_bIn)
		{
			if (P8Fist_Meets(Along(c_fGuard), Along(c_fTip), 4.0f, &met) && StickIn(met.hObj, met.pNode))
				return;
			s_bPin = P5Ragdoll_Pin(Along(c_fGuard), Along(c_fTip), 4.0f, LTNULL, &s_Pin, &v);
			s_hIn = LTNULL;
			s_fAge = 0.0f;
			if (s_bPin && Fasten())
			{
				s_eIs = STUCK;
				return;
			}
		}
		// thrown: as fast as its middle, turning as the hand turned it
		LTVector vHand = s_aMoves[0], vTip = s_aMoves[2];
		LTVector vMid = vHand + (vTip - vHand) * (c_fHeavy / c_fTip);
		LTVector vSpin = Across(s_vZ, vTip - vHand) * (1.0f / (c_fTip * c_fSize));
		float    fTurn = vSpin.Mag();
		s_eIs = FLIES;
		s_vVel = vMid * 1.7f;
		if (s_vVel.Mag() > 3.5f * s_fUnits)
			s_vVel = Meant(s_vVel);
		s_vVel += vBody;
		s_vSpin = fTurn > 22.0f ? vSpin * (22.0f / fTurn) : vSpin;
		s_fAge = 0.0f;
		s_nBounced = 0;
		s_hIn = LTNULL;
		s_bPin = s_bIn = false;
		if (s_vVel.Mag() > 3.0f * s_fUnits)
			Heard("Snd\\Event\\swingsword.wav", s_vAt, 400.0f, 55);
	}

	void Cuts(const P8KnifeHand& h, float fTime)
	{
		// the hand, the middle of the blade, its point
		static const float s_aAt[3] = { 0.0f, 0.150f, c_fTip };
		LTVector aWorld[3];
		// (a hand that is suddenly elsewhere was lost from sight, and struck nobody)
		if (fTime > 0.0f && (h.vRoom + s_vZ * (c_fTip * c_fSize) - s_aRoomWas[2]).Mag() > 25.0f * s_fUnits * (fTime < 0.02f ? 0.02f : fTime))
			s_bMoves = false;
		for (int i = 0; i < 3; i++)
		{
			LTVector vRoom = h.vRoom + s_vZ * (s_aAt[i] * c_fSize);
			aWorld[i] = Along(s_aAt[i]);
			if (s_bMoves && fTime > 0.0f)
				s_aMoves[i] += ((vRoom - s_aRoomWas[i]) * (1.0f / fTime) - s_aMoves[i]) * (1.0f - (float)exp(-45.0f * fTime));
			else
			{
				s_aMoves[i].Init();
				s_aWorldWas[i] = aWorld[i];
			}
			s_aRoomWas[i] = vRoom;
		}
		s_bMoves = true;
		s_fWait -= fTime;
		s_fClink -= fTime;
		s_fSwish -= fTime;

		const float fNeeds = Var(s_vtSpeed, 1.0f);
		const float fTip = s_aMoves[2].Mag() / s_fUnits;		// metres a second
		const float fInto = s_aMoves[2].Dot(s_vZ) / s_fUnits;
		const float fPast = (s_aMoves[1] - s_vZ * s_aMoves[1].Dot(s_vZ)).Mag() / s_fUnits;
		P8Met       met;
		P5Pin       pin;
		LTVector    vAt;

		if (fTip > 5.5f && s_fSwish <= 0.0f)
		{
			Heard("Snd\\Event\\swingsword.wav", aWorld[2], 300.0f, (int)(25.0f + 5.0f * __min(fTip, 11.0f)));
			s_fSwish = 0.35f;
		}

		// it is in: until it is drawn out
		if (s_bIn)
		{
			LTVector vFrom = Along(0.150f);
			// (it holds a little: he staggers)
			if (!P8Fist_Meets(vFrom, aWorld[2], 3.0f, &met) && !P5Ragdoll_Pin(vFrom, aWorld[2], 3.0f, LTNULL, &pin, &vAt))
			{
				s_bIn = false;
				s_fWait = 0.12f;
				P5Blood_Spurt(s_vWound, s_vZ * -1.0f, 1.0f);
				P5Blood_Cut(aWorld[2], Unit(s_aMoves[2], s_vZ * -1.0f), 0.25f);
				P7Rumble_Hand(s_nHand, 0.45f, 50);
				Heard("Guns\\Snd\\impacts\\flesh\\impact2.wav", aWorld[2], 300.0f, 45);
			}
			else
			{
				// (it is felt moving in there)
				if (fTip > 0.25f)
					P7Rumble_Hand(s_nHand, 0.12f + 0.1f * __min(fTip, 2.0f), 20);
				s_vWound = aWorld[2] - s_vZ * 5.0f;
			}
		}
		else if (s_fWait <= 0.0f)
		{
			// point first
			if (fInto > 1.0f * fNeeds && fInto > fTip * 0.72f)
			{
				float fHow = Clamp01((fInto - 1.0f * fNeeds) / 3.2f);
				bool  bHe = P8Fist_Meets(s_aWorldWas[2], aWorld[2], 0.4f, &met);
				if (bHe || P5Ragdoll_Pin(s_aWorldWas[2], aWorld[2], 0.4f, LTNULL, &pin, &vAt))
				{
					if (bHe)
						P8Fist_Cut(met, s_vZ, fHow < 0.05f ? 0.05f : fHow, P8F_BLADE | P8F_STAB);
					else
					{
						P5Ragdoll_Punch(s_aWorldWas[2], aWorld[2], s_vZ, 0.2f + 0.3f * fHow);
						Flesh(aWorld[2]);
					}
					s_bIn = true;
					s_vWound = aWorld[2];
					s_fBlood = Clamp01(s_fBlood + 0.55f);
					P5Blood_Cut(aWorld[2], s_vZ * -1.0f, 0.35f + 0.5f * fHow);
					P7Rumble_Hand(s_nHand, 0.7f + 0.3f * fHow, 110);
				}
			}
			// or its edge past him
			else if (fPast > 1.7f * fNeeds)
			{
				float    fHow = Clamp01((fPast - 1.7f * fNeeds) / 5.0f);
				LTVector vDir = Unit(s_aMoves[1] - s_vZ * s_aMoves[1].Dot(s_vZ), s_vY);
				for (int i = 2; i > 0; i--)
				{
					bool bHe = P8Fist_Meets(s_aWorldWas[i], aWorld[i], 0.8f, &met);
					if (!bHe && !P5Ragdoll_Pin(s_aWorldWas[i], aWorld[i], 0.8f, LTNULL, &pin, &vAt))
						continue;
					// (the back of it cuts nobody much)
					if (vDir.Dot(s_vY) < -0.5f)
						fHow *= 0.4f;
					if (bHe)
						P8Fist_Cut(met, vDir, fHow < 0.02f ? 0.02f : fHow, P8F_BLADE);
					else
					{
						P5Ragdoll_Punch(s_aWorldWas[i], aWorld[i], vDir, 0.15f + 0.4f * fHow);
						Flesh(aWorld[i]);
					}
					s_fBlood = Clamp01(s_fBlood + 0.25f);
					P5Blood_Cut(aWorld[i], vDir, 0.25f + 0.75f * fHow);
					P7Rumble_Hand(s_nHand, 0.5f + 0.5f * fHow, 60);
					s_fWait = 0.24f;
					break;
				}
			}
		}

		// a wall, a window, a crate
		if (!s_bIn && s_fClink <= 0.0f && fTip > 1.6f)
		{
			ClientIntersectInfo info;
			if (Ray(Along(c_fGuard), aWorld[2], &info) || Ray(s_aWorldWas[2], aWorld[2], &info))
			{
				SurfaceType e = GetSurfaceType(info);
				Strikes(info.m_Point, e, (int)(35.0f + 8.0f * __min(fTip, 7.0f)));
				P8Fist_Tell(info.m_Point, Unit(s_aMoves[2], s_vZ), 0.2f + 0.8f * Clamp01(fTip / 8.0f), P8F_BLADE);
				P7Rumble_Hand(s_nHand, 0.35f + 0.06f * __min(fTip, 8.0f), 35);
				s_fClink = 0.25f;
			}
		}
		for (int i = 0; i < 3; i++)
			s_aWorldWas[i] = aWorld[i];
	}

	// ---- in the air ----------------------------------------------------------

	void Turn(const LTVector& vHeavy, float fTime)
	{
		float f = s_vSpin.Mag();
		if (f > 0.01f)
		{
			LTVector k = s_vSpin * (1.0f / f), vZ = About(s_vZ, k, f * fTime);
			Point(vZ, About(s_vY, k, f * fTime));
		}
		s_vAt = vHeavy - s_vZ * (c_fHeavy * c_fSize);
	}

	void Flies(float fTime)
	{
		LTVector vFrom = Along(c_fHeavy);
		s_vVel.y -= c_fFalls * fTime;
		LTVector vTo = vFrom + s_vVel * fTime, vWay = Unit(s_vVel, LTVector(0.0f, -1.0f, 0.0f)), v;
		const float fSpeed = s_vVel.Mag() / s_fUnits, fHalf = 4.5f;

		if (!s_nBounced && fSpeed > 2.5f)
		{
			P8Met met;
			P5Pin pin;
			bool  bHe = P8Fist_Meets(vFrom, vTo + vWay * fHalf, 2.5f, &met);
			if (bHe || P5Ragdoll_Pin(vFrom, vTo + vWay * fHalf, 2.0f, LTNULL, &pin, &v))
			{
				float fHow = Clamp01((fSpeed - 2.5f) / 9.0f);
				LTVector vHit = bHe ? met.vAt : v;
				s_nBounced = 1;
				if (bHe)
					P8Fist_Cut(met, vWay, 0.1f + 0.9f * fHow, P8F_BLADE | P8F_THROWN | (fSpeed > 3.5f ? P8F_STAB : 0));
				else
				{
					P5Ragdoll_Punch(vFrom, vTo + vWay * fHalf, vWay, 0.3f + 0.4f * fHow);
					Flesh(vHit);
				}
				P5Blood_Cut(vHit - vWay * 3.0f, vWay * -1.0f, 0.4f + 0.5f * fHow);
				s_fBlood = Clamp01(s_fBlood + 0.5f);
				if (fSpeed > 3.5f && s_vZ.Dot(vWay) > -0.45f)
				{
					// it goes in point first (as good as she is with it)
					Point(vWay * 1.6f + s_vZ, s_vY);
					s_vAt = vHit - vWay * 1.0f - s_vZ * ((c_fTip - 0.045f) * c_fSize);
					if (bHe && StickIn(met.hObj, met.pNode))
						return;
					if (!bHe)
					{
						s_Pin = pin;
						s_bPin = true;
						s_fAge = 0.0f;
						if (Fasten())
						{
							s_eIs = STUCK;
							return;
						}
					}
				}
				s_vVel = vWay * (-0.15f * s_vVel.Mag());
				s_vSpin *= -0.4f;
				return;
			}
		}

		ClientIntersectInfo info;
		if (Ray(vFrom, vTo + vWay * fHalf, &info))
		{
			LTVector    n = info.m_Plane.m_Normal;
			SurfaceType e = GetSurfaceType(info);
			if (n.Dot(vWay) > 0.0f)
				n *= -1.0f;
			if (!s_nBounced && fSpeed > 2.0f)
				P8Fist_Tell(info.m_Point, vWay, Clamp01(fSpeed / 10.0f) * 0.9f + 0.1f, P8F_BLADE | P8F_THROWN);
			if (!s_nBounced && fSpeed > 3.5f && Soft(e) && -vWay.Dot(n) > 0.35f && s_vZ.Dot(vWay) > -0.45f)
			{
				Point(vWay * 1.6f + s_vZ, s_vY);
				s_vAt = info.m_Point - s_vZ * ((c_fTip - 0.030f) * c_fSize);
				s_eIs = STUCK;
				s_hIn = LTNULL;
				s_bPin = false;
				s_fAge = 0.0f;
				Strikes(info.m_Point, e, 100);
				return;
			}
			float fDown = s_vVel.Dot(n);
			if (fDown < -50.0f && s_nBounced < 5)
				Strikes(info.m_Point, e, s_nBounced ? 40 : 85);
			s_vVel = (s_vVel - n * (fDown * 1.35f)) * 0.5f;
			s_vSpin = s_vSpin * -0.45f + Across(n, s_vVel) * 0.06f;
			s_nBounced++;
			Turn(info.m_Point + n * (fHalf * 0.35f), fTime);
			if (n.y > 0.6f && (s_vVel.Mag() < 50.0f || s_nBounced > 6))
			{
				s_eIs = LIES;
				s_vFloor = n;
				s_vAt = info.m_Point + n * 0.7f - s_vZ * (c_fHeavy * c_fSize);
			}
			return;
		}
		Turn(vTo, fTime);
	}

	float Far(const LTVector& vHand)			// from its handle, metres of the room
	{
		LTVector a = Along(c_fPommel), u = Along(c_fGuard) - a;
		float    f = Clamp01((vHand - a).Dot(u) / u.Dot(u));
		return (vHand - a - u * f).Mag() / s_fUnits;
	}
}

void P8Knife_Init()
{
	s_vtOn.Init(g_pLTClient, "VRKnife", LTNULL, 1.0f);
	s_vtDown.Init(g_pLTClient, "VRKnifeDown", LTNULL, 0.0f);
	s_vtRight.Init(g_pLTClient, "VRKnifeRight", LTNULL, 0.0f);
	s_vtSpeed.Init(g_pLTClient, "VRKnifeSpeed", LTNULL, 1.0f);
	s_vtAim.Init(g_pLTClient, "VRKnifeAim", LTNULL, 1.0f);
}

bool P8Knife_On() { return Var(s_vtOn, 1.0f) != 0.0f; }
bool P8Knife_In(int nHand) { return s_eIs == HAND && s_nHand == nHand; }
bool P8Knife_Has(int nHand) { return P8Knife_In(nHand) || s_aMine[nHand & 1]; }
LTVector P8Knife_Place()
{
	return LTVector(-0.10f + Var(s_vtRight, 0.0f) * 0.01f, -0.43f - Var(s_vtDown, 0.0f) * 0.01f, 0.11f);
}

void P8Knife_Reset()
{
	s_eIs = SHEATH;
	s_hIn = LTNULL;
	s_bPin = s_bIn = s_bSheath = false;
	s_aMine[0] = s_aMine[1] = false;
	s_fBlood = 0.0f;
}

void P8Knife_Update(const P8KnifeHand* pHands, const LTVector& vSheath, const LTVector& vBlade, const LTVector& vEdge,
					const LTVector& vBody, float fUnits, bool bToggle, float fTime)
{
	if (!P8Knife_On())
	{
		P8Knife_Reset();
		return;
	}
	s_fUnits = fUnits;
	s_vSheath = vSheath;
	s_vSheathZ = vBlade;
	s_vSheathY = vEdge;
	s_bSheath = true;
	if (fTime > 0.1f)
		fTime = 0.1f;

	bool aPress[2], aLet[2];
	for (int i = 0; i < 2; i++)
	{
		bool b = pHands[i].bKnown && pHands[i].fGrip > (s_aWas[i] ? 0.25f : 0.6f);
		aPress[i] = b && !s_aWas[i];
		aLet[i] = !b && s_aWas[i];
		s_aWas[i] = b;
		if (!b && !P8Knife_In(i))
			s_aMine[i] = false;
	}

	if (s_eIs == HAND)
	{
		const P8KnifeHand& h = pHands[s_nHand];
		const int          o = 1 - s_nHand;
		if (!h.bKnown)
		{
			Sheathe(false);
			return;
		}
		if (h.fTrigger > 0.6f && !s_bTrigger && !s_bIn)
		{
			s_bTurned = !s_bTurned;
			P7Rumble_Hand(s_nHand, 0.35f, 30);
			Heard("Guns\\Snd\\Barrette\\select.wav", s_vAt, 200.0f, 45);
			s_bTrigger = true;
		}
		else if (h.fTrigger < 0.3f)
			s_bTrigger = false;
		Hold(h, fTime);
		// into the other hand
		if (aPress[o] && pHands[o].bFree && Far(pHands[o].vAt) < 0.15f)
		{
			Take(o, pHands[o], false);
			Hold(pHands[o], 0.0f);
		}
		else if (bToggle ? aPress[s_nHand] : aLet[s_nHand])
			Let(vBody);
		else
			Cuts(h, fTime);
	}
	else
	{
		s_fAge += fTime;
		if (s_eIs == FLIES)
			Flies(fTime);
		else if (s_eIs == LIES)
		{
			// onto its side
			LTVector vSide = s_vFloor * (s_vX.Dot(s_vFloor) < 0.0f ? -1.0f : 1.0f), vMid = Along(c_fHeavy);
			LTVector vX = Unit(s_vX + (vSide - s_vX) * (1.0f - (float)exp(-14.0f * fTime)), vSide);
			LTVector vZ = Unit(s_vZ - vX * s_vZ.Dot(vX), s_vZ);
			Point(vZ, Across(vZ, vX));
			s_vAt = vMid - s_vZ * (c_fHeavy * c_fSize);
		}
		else if (s_eIs == STUCK && (s_hIn || s_bPin || s_fSeeks > 0.0f))
		{
			// he may have died since, or fallen: then it is in what there is of him now
			LTVector o, a[3], v;
			if (s_hIn && !s_bPin && P5Ragdoll_Pin(Along(c_fGuard), Along(c_fTip), 30.0f, s_hIn, &s_Pin, &v))
			{
				s_bPin = true;
				Fasten();
			}
			else if (s_hIn && !Lives(s_hIn))
			{
				s_hIn = LTNULL;
				s_fSeeks = s_bPin ? 0.0f : 0.7f;
			}
			if (s_fSeeks > 0.0f)
			{
				s_fSeeks -= fTime;
				s_bPin = P5Ragdoll_Pin(Along(c_fGuard), Along(c_fTip), 30.0f, LTNULL, &s_Pin, &v);
				if (s_bPin)
				{
					s_fSeeks = 0.0f;
					Fasten();
				}
			}
			if (s_fSeeks > 0.0f)
				;									// (it waits where it is)
			else if ((s_hIn || s_bPin) && Frame(&o, a))
			{
				s_vAt = o + a[0] * s_vOff.x + a[1] * s_vOff.y + a[2] * s_vOff.z;
				Point(a[0] * s_aOff[0].x + a[1] * s_aOff[0].y + a[2] * s_aOff[0].z, a[0] * s_aOff[1].x + a[1] * s_aOff[1].y + a[2] * s_aOff[1].z);
				s_fBlood = 1.0f;
			}
			else
				Fall(LTVector(0.0f, 0.0f, 0.0f));
		}
		if (s_eIs == FLIES && (s_fAge > 8.0f || (s_vAt - pHands[0].vAt).Mag() > 6000.0f))
			Sheathe(false);

		// a hand that closes at it, or at the sheath
		for (int i = 0; i < 2; i++)
		{
			const P8KnifeHand& h = pHands[i];
			bool bAt = false, bOn = false;
			if (h.bKnown && h.bFree)
			{
				bOn = s_eIs != SHEATH && Far(h.vAt) < (s_eIs == FLIES ? 0.26f : 0.15f) && s_fAge > 0.25f;
				bAt = (h.vAt - s_vSheath).Mag() < 0.14f * s_fUnits;
			}
			if ((bAt || bOn) && !s_aNear[i] && !s_aWas[i])
				P7Rumble_Hand(i, 0.2f, 15);
			s_aNear[i] = bAt || bOn;
			if (!aPress[i] || !(bAt || bOn))
				continue;
			bool bBody = bOn && s_eIs == STUCK && (s_hIn || s_bPin);
			if (bBody)
			{
				P5Blood_Spurt(Along(c_fTip - 0.05f), s_vZ * -1.0f, 1.0f);
				Heard("Guns\\Snd\\impacts\\flesh\\impact2.wav", s_vAt, 300.0f, 55);
			}
			else
				Heard("Guns\\Snd\\Barrette\\select.wav", h.vAt, 300.0f, 90);
			if (!bOn)
			{
				s_eIs = SHEATH;
				s_fBlood *= 0.25f;
			}
			Take(i, h, bBody);
			Hold(h, 0.0f);
			break;
		}
	}
	if (s_eIs == SHEATH)
	{
		s_vAt = s_vSheath;
		Point(s_vSheathZ, s_vSheathY);
	}
}

void P8Knife_Show(VRGun* g)
{
	g->nKnife = 0;
	if (!P8Knife_On() || !s_bSheath)
		return;
	g->nKnife = 3;
	g->fKnife = c_fSize;
	g->fKnifeBlood = s_fBlood;
	const LTVector vX = Across(s_vSheathY, s_vSheathZ);
	const LTVector* aRow[2][4] = { { &s_vAt, &s_vX, &s_vY, &s_vZ }, { &s_vSheath, &vX, &s_vSheathY, &s_vSheathZ } };
	for (int n = 0; n < 2; n++)
		for (int i = 0; i < 4; i++)
		{
			float* p = (n ? g->Sheath : g->Knife) + i * 3;
			p[0] = aRow[n][i]->x;
			p[1] = aRow[n][i]->y;
			p[2] = aRow[n][i]->z;
		}
}

#endif // NOLF_NATIVE
