// ----------------------------------------------------------------------- //
//
// MODULE  : p8_knife.cpp
//
// PURPOSE : Package P8 (MODERN.md), M-P8-25: a knife, in a headset.
//
//           It is in a sheath on her chest, for either hand's grip.  In the
//           hand the trigger turns it over: the point up, or down.  Pushed
//           point first it goes in, drawn past with its edge it cuts, each as
//           hard as the hand does it.  Wherever it goes in it is stuck: it is
//           his who has it in him, the hand on it goes along, and it is out
//           again when it is pulled out the way it came (M-P8-26).  Its edge at
//           a throat kills, and nobody hears it.  Let go of while it is in it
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
	// M-P8-38: how far it was drawn through him since that last hurt, and slid out by itself
	float		s_fDragged, s_fSlip, s_fCutWait;
	bool		s_bNewCut;
	float		s_fWet, s_fDrip;			// M-P8-37: it drips for a while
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
	bool		s_bIn;						// it is stuck in somebody, or something, and in the hand
	bool		s_bWorld;					// ..something
	LTVector	s_vWound;
	// M-P8-26: stuck: where the hand was when it was deepest, and last; how much deeper it
	// is than when it went in, and may be, metres; and how far it is on its way out
	LTVector	s_vRoomIn, s_vRoomLast;
	float		s_fDeep, s_fDeepest, s_fPull, s_fShown;
	LTVector	s_vBaseAt, s_vBaseZ, s_vBaseY;	// ..and where it would be, no deeper than it went in
	// out again it is back in the hand in a moment; the hand is seen where it is till then
	float		s_fBack;
	LTVector	s_vBackAt, s_vBackZ, s_vBackY, s_aHandAt[4];
	bool		s_bHandOff;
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
		if (s_bWorld)
		{
			pO->Init();
			a[0].Init(1.0f, 0.0f, 0.0f);
			a[1].Init(0.0f, 1.0f, 0.0f);
			a[2].Init(0.0f, 0.0f, 1.0f);
			return true;
		}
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
	// It goes where he goes in whom it is, or was: he may have died since, or fallen: then
	// it is in what there is of him now.  False: there is nothing it could be in
	bool Follow(float fTime)
	{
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
			return true;						// (it waits where it is)
		if (!(s_hIn || s_bPin || s_bWorld) || !Frame(&o, a))
			return false;
		s_vAt = o + a[0] * s_vOff.x + a[1] * s_vOff.y + a[2] * s_vOff.z;
		Point(a[0] * s_aOff[0].x + a[1] * s_aOff[0].y + a[2] * s_aOff[0].z, a[0] * s_aOff[1].x + a[1] * s_aOff[1].y + a[2] * s_aOff[1].z);
		if (!s_bWorld)
			s_fBlood = 1.0f;
		return true;
	}
	// M-P8-38: which joint of his gives when it is pulled at: a trunk above the hips
	const char* Gives(const char* pNode)
	{
		return !pNode ? "" : !_stricmp(pNode, "Torso_node") || !_stricmp(pNode, "Left_armu_node") || !_stricmp(pNode, "Right_armu_node") ? "Torso_u_node" : pNode;
	}
	// ..and how far he has given: on a spring, so that he comes back when it is out
	struct { HOBJECT hObj; HMODELNODE hNode; LTVector vArm, vIs, vVel, vTo; } s_Lean;

	void LeanFrom()
	{
		LTransform tr;
		s_Lean.hObj = LTNULL;
		if (!s_hIn || g_pModelLT->GetNode(s_hIn, s_szNode, s_Lean.hNode) != LT_OK || g_pModelLT->GetNodeTransform(s_hIn, s_Lean.hNode, tr, LTTRUE) != LT_OK)
			return;
		s_Lean.vArm = Along(c_fTip) - tr.m_Pos;
		if (!_stricmp(s_szNode, "Torso_u_node") || s_Lean.vArm.Mag() < 7.0f)
			s_Lean.vArm.Init(0.0f, 17.0f, 0.0f);
		s_Lean.vIs.Init();
		s_Lean.vVel.Init();
		s_Lean.vTo.Init();
		s_Lean.hObj = s_hIn;
	}
	void LeanOn(float fTime)
	{
		if (!s_Lean.hObj)
			return;
		if (!(s_eIs == HAND && s_bIn && s_hIn == s_Lean.hObj && !s_bPin))
			s_Lean.vTo.Init();
		for (float f = fTime; f > 0.0001f; f -= 0.008f)
		{
			float t = f < 0.008f ? f : 0.008f;
			s_Lean.vVel += ((s_Lean.vTo - s_Lean.vIs) * 230.0f - s_Lean.vVel * 15.0f) * t;
			s_Lean.vIs += s_Lean.vVel * t;
		}
		if (!Lives(s_Lean.hObj) || (!s_bIn && s_Lean.vIs.Mag() < 0.05f && s_Lean.vVel.Mag() < 1.0f))
			s_Lean.hObj = LTNULL;
	}

	bool StickIn(HOBJECT hObj, const char* pNode)
	{
		pNode = Gives(pNode);
		LTVector v;
		s_bWorld = false;
		s_hIn = hObj;
		s_fSeeks = 0.0f;
		// (one who is down and lives is a ragdoll: joints do not say where he is)
		s_bPin = P5Ragdoll_Pin(Along(c_fGuard), Along(c_fTip), 20.0f, hObj, &s_Pin, &v);
		strncpy(s_szNode, pNode ? pNode : "", sizeof(s_szNode) - 1);
		s_fAge = 0.0f;
		if (!Fasten())
			return false;
		s_eIs = STUCK;
		LeanFrom();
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
		s_bPin = s_bWorld = false;
	}
	void Sheathe(bool bHeard)
	{
		s_eIs = SHEATH;
		s_hIn = LTNULL;
		s_bPin = s_bIn = s_bWorld = false;
		s_fBack = 0.0f;
		s_fBlood *= 0.6f;					// (it is wiped, more or less)
		if (bHeard)
			Heard("Guns\\Snd\\Barrette\\deselect.wav", s_vSheath, 300.0f, 80);
	}

	// ---- in the hand ---------------------------------------------------------

	// it is not where the hand has it: the hand is seen with it all the same (P8Knife_Hand)
	void Moves(const LTVector& vAt, const LTVector& vZ, const LTVector& vY)
	{
		s_aHandAt[0] = s_vAt;
		s_aHandAt[1] = s_vX;
		s_aHandAt[2] = s_vY;
		s_aHandAt[3] = s_vZ;
		s_vAt = vAt;
		Point(vZ, vY);
		s_bHandOff = true;
	}

	void Hold(const P8KnifeHand& h, float fTime)
	{
		float fTo = s_bTurned ? 1.0f : 0.0f, fStep = fTime / 0.16f;
		s_fTurned += fTo > s_fTurned ? __min(fStep, fTo - s_fTurned) : -__min(fStep, s_fTurned - fTo);
		float f = s_fTurned * s_fTurned * (3.0f - 2.0f * s_fTurned) * MATH_PI;
		// over the knuckles, and half round itself, so that the edge is out again
		LTVector vZ = h.vUp * (float)cos(f) + h.vFront * (float)sin(f), vY = h.vFront * (float)cos(f) - h.vUp * (float)sin(f);
		s_vAt = h.vAt;
		Point(vZ, About(vY, vZ, f));
		s_bHandOff = false;
		if (s_fBack > 0.0f)
		{
			s_fBack -= fTime / 0.10f;
			float b = Clamp01(s_fBack);
			Moves(s_vAt + (s_vBackAt - s_vAt) * b, s_vZ + (s_vBackZ - s_vZ) * b, s_vY + (s_vBackY - s_vY) * b);
		}
	}

	void Take(int nHand, const P8KnifeHand& h, bool bPulled)
	{
		// (turned as it came)
		s_bTurned = s_eIs != SHEATH && s_vZ.Dot(h.vUp) < -0.2f;
		s_fTurned = s_bTurned ? 1.0f : 0.0f;
		// (M-P8-26: what is stuck stays so until it is pulled out)
		const bool bStuck = s_eIs == STUCK || (s_eIs == HAND && s_bIn);
		s_eIs = HAND;
		s_nHand = nHand;
		s_fBack = 0.0f;
		s_bMoves = false;
		if (bStuck)
		{
			if (!s_bIn)
				s_bNewCut = true, s_fDragged = s_fSlip = 0.0f, s_fDeep = s_fDeepest = s_fShown = 0.0f, s_vBaseAt = s_vAt, s_vBaseZ = s_vZ, s_vBaseY = s_vY;
			s_bIn = true;
			s_vRoomIn = s_vRoomLast = h.vRoom;
			s_fPull = 0.0f;
		}
		else
		{
			s_hIn = LTNULL;
			s_bPin = s_bIn = s_bWorld = false;
		}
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
		// (M-P8-26: it is stuck, and stays)
		if (s_bIn)
		{
			s_bIn = s_bHandOff = false;
			s_eIs = STUCK;
			s_fAge = 0.0f;
			if (!s_fSeeks)
				Fasten();
			return;
		}
		if ((s_vAt - s_vSheath).Mag() < 0.17f * s_fUnits && s_bSheath)
		{
			P7Rumble_Hand(s_nHand, 0.5f, 35);
			Sheathe(true);
			return;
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
		s_bPin = s_bIn = s_bWorld = false;
		if (s_vVel.Mag() > 3.0f * s_fUnits)
			Heard("Snd\\Event\\swingsword.wav", s_vAt, 400.0f, 55);
	}

	// It has gone in, and is stuck there: how deep by how hard it was, or is pushed yet
	void Sticks(const P8KnifeHand& h, float fHow)
	{
		s_bIn = true;
		s_fDeep = 0.0f;
		s_fDeepest = s_bWorld ? 0.035f : 0.055f + 0.095f * fHow;
		s_fShown = s_fPull = s_fSlip = s_fDragged = 0.0f;
		s_bNewCut = true;
		s_vRoomIn = s_vRoomLast = h.vRoom;
		s_fSeeks = s_fBack = 0.0f;
		s_eIs = HAND;
		s_vBaseAt = s_vAt; s_vBaseZ = s_vZ; s_vBaseY = s_vY;
	}
	// ..and out
	void Out(const LTVector& vWay)
	{
		s_bIn = false;
		s_vBackAt = s_vAt;
		s_vBackZ = s_vZ;
		s_vBackY = s_vY;
		s_fBack = 1.0f;
		s_fWait = 0.22f;
		s_bMoves = false;
		s_hIn = LTNULL;
		P7Rumble_Hand(s_nHand, 0.85f, 70);
		if (s_bWorld)
			Heard("Guns\\Snd\\impacts\\wood\\impact2.wav", s_vAt, 300.0f, 35);
		else
		{
			P5Blood_Spurt(s_vWound, s_vZ * -1.0f, 1.6f);
			P5Blood_Cut(Along(c_fTip), vWay, 0.3f);
			// M-P8-38: and he comes with it a little
			if (s_bPin)
				P5Ragdoll_Tug(s_Pin, s_vZ * -16.0f, 0.04f);
			else
				s_Lean.vVel += s_vZ * -90.0f;
			Heard("Guns\\Snd\\impacts\\flesh\\impact2.wav", s_vAt, 300.0f, 60);
		}
		s_bPin = s_bWorld = false;
	}

	// M-P8-38: the hand goes to the side: the edge goes through him that way, its flat side
	// hardly does; what it does not cut pulls at him.  False: it has come out at the side
	bool Drags(const LTVector& d, float fTime)
	{
		LTVector    vSide = d - s_vZ * d.Dot(s_vZ);
		const float f = vSide.Mag() / s_fUnits;
		s_fCutWait -= fTime;
		if (f < 0.015f)
			return true;
		const LTVector vDir = vSide * (1.0f / (f * s_fUnits)), vWas = Along(c_fTip);
		const float    e = vDir.Dot(s_vY), fEase = e > 0.0f ? 0.15f + 0.85f * e : 0.15f - 0.2f * e;
		float          fGoes = (f - 0.012f) * (1.0f - (float)exp(-12.0f * fEase * fTime));
		fGoes = __min(fGoes, 0.9f * fTime);
		s_vAt += vDir * (fGoes * s_fUnits);
		s_vRoomIn += vDir * (fGoes * s_fUnits);
		Fasten();
		s_vBaseAt = s_vAt;
		const LTVector vAt = Along(c_fTip);
		P5Marks_Grow(s_hIn, s_hIn ? LTNULL : &s_Pin, vWas, vAt, s_vZ * -1.0f, s_bNewCut);
		s_bNewCut = false;
		s_fWet = 7.0f;
		s_fDragged += fGoes;
		if (s_fDragged < 0.03f || s_fCutWait > 0.0f)
			return true;
		s_fDragged = 0.0f;
		s_fCutWait = 0.13f;

		const float    fHow = Clamp01(fGoes / (0.9f * fTime));
		const LTVector vFrom = vAt - s_vZ * 2.0f, vTo = vAt + s_vZ * (s_fDeep * c_fSize);
		if (s_hIn)
		{
			P8Met met;
			if (!P8Fist_Meets(vFrom, vTo, 2.5f, &met) || met.hObj != s_hIn)
			{
				Out(vDir);
				return false;
			}
			P8Fist_Cut(met, vDir, 0.02f + 0.45f * fHow, P8F_BLADE);
			if (!s_bPin && _stricmp(s_szNode, Gives(met.pNode)))
			{
				strncpy(s_szNode, Gives(met.pNode), sizeof(s_szNode) - 1);
				Fasten();
				LeanFrom();
			}
		}
		else
		{
			P5Pin    pin;
			LTVector v;
			if (!P5Ragdoll_Pin(vFrom, vTo, 2.5f, LTNULL, &pin, &v) || pin.pDoll != s_Pin.pDoll)
			{
				Out(vDir);
				return false;
			}
			if (pin.nPart != s_Pin.nPart)
			{
				s_Pin = pin;
				Fasten();
			}
		}
		Heard("Guns\\Snd\\impacts\\flesh\\impact2.wav", vAt, 350.0f, 45 + (int)(30.0f * fHow));
		P5Blood_Spurt(vAt, s_vZ * -1.0f, 0.6f + 0.8f * fHow);
		P5Blood_Cut(vAt, vDir, 0.3f + 0.4f * fHow);
		P7Rumble_Hand(s_nHand, 0.35f + 0.5f * fHow, 45);
		return true;
	}

	// The hand is on it, and it is stuck
	void Stuck(const P8KnifeHand& h, float fTime)
	{
		// how the hand has it, were it free
		LTVector vIsAt = s_vAt, vIsX = s_vX, vIsY = s_vY, vIsZ = s_vZ, vBaseWas = s_vBaseAt;
		s_vAt = s_vBaseAt;
		Point(s_vBaseZ, s_vBaseY);
		if (!Follow(fTime))
		{
			s_vAt = vIsAt;
			Point(vIsZ, vIsY);
			Out(vIsZ * -1.0f);
			return;
		}
		s_vBaseAt = s_vAt; s_vBaseZ = s_vZ; s_vBaseY = s_vY;
		// (a hand that is suddenly elsewhere was turned with her, or lost from sight)
		LTVector vStep = h.vRoom - s_vRoomLast;
		if (vStep.Mag() > 25.0f * s_fUnits * (fTime < 0.02f ? 0.02f : fTime))
			s_vRoomIn += vStep;
		s_vRoomLast = h.vRoom;

		LTVector d = h.vRoom - s_vRoomIn;
		if (!s_bWorld && fTime > 0.0f && s_fSeeks <= 0.0f)
		{
			// M-P8-38: a body that comes along is pulled at the less
			if (s_bPin)
			{
				LTVector u = Unit(d, s_vZ);
				float    f = (s_vBaseAt - vBaseWas).Dot(u);
				if (f > 0.0f)
					s_vRoomIn += u * __min(f, d.Mag());
			}
			if (!Drags(h.vRoom - s_vRoomIn, fTime))
				return;
			d = h.vRoom - s_vRoomIn;
		}
		float    fIn = d.Dot(s_vZ);
		if (fIn > 0.0f)
		{
			s_vRoomIn += s_vZ * fIn;
			d -= s_vZ * fIn;
			float fMore = fIn / s_fUnits;
			s_fSlip = __max(0.0f, s_fSlip - fMore);
			s_fDeepest = __min(__max(s_fDeepest, s_fDeep + fMore), s_bWorld ? 0.05f : 0.155f);
			fIn = 0.0f;
		}
		if (!s_bWorld && -fIn / s_fUnits > 0.025f)
			s_fSlip += -fIn / s_fUnits * 1.1f * fTime;	// (pulled at for long enough it slides out)
		const float fPull = -fIn / s_fUnits + s_fSlip, fAside = (d - s_vZ * fIn).Mag() / s_fUnits;
		s_fDeep += (s_fDeepest - s_fDeep) * (1.0f - (float)exp(-28.0f * fTime));
		if (fPull > s_fPull + 0.012f)
		{
			// (it gives a little, and drags)
			P7Rumble_Hand(s_nHand, 0.25f + 4.0f * fPull, 25);
			s_fPull = fPull;
			if (!s_bWorld)
				P5Blood_Spurt(s_vWound, s_vZ * -1.0f, 0.35f);
		}
		else if (fPull < s_fPull)
			s_fPull = fPull;
		s_fShown = s_fDeep - 0.45f * __max(0.0f, __min(fPull, s_fDeep + 0.05f));
		s_vAt += s_vZ * (s_fShown * c_fSize);
		s_vWound = Along(c_fTip) - s_vZ * ((s_fShown + 0.03f) * c_fSize);
		if (!s_bWorld && fTime > 0.0f)
		{
			if (s_bPin)
			{
				LTVector    vBy = vIsAt - s_vBaseAt;
				const float f = vBy.Dot(s_vZ), g = d.Dot(s_vZ);
				// (out of him as far as the hand pulls, however deep it had gone in)
				P5Ragdoll_Tug(s_Pin, vBy - s_vZ * f + s_vZ * __min(__min(f, g), 0.0f), fTime);
			}
			else
			{
				LTVector    vBy = d * 2.2f;
				const float f = vBy.Mag();
				s_Lean.vTo = f > 0.01f ? vBy * (8.0f * (1.0f - (float)exp(-f / 8.0f)) / f) : vBy;
			}
		}

		// the hand goes with it
		LTVector vAt = s_vAt, vZ = s_vZ, vY = s_vY;
		s_vAt = vIsAt; s_vX = vIsX; s_vY = vIsY; s_vZ = vIsZ;
		Moves(vAt, vZ, vY);

		// pulled out the way it came, or torn out, or he is gone from it
		const float fGap = (vIsAt - vAt).Mag() / s_fUnits;
		if (fPull > 0.085f || fAside > 0.24f || fGap > (s_bPin && !s_hIn ? 0.40f : 0.60f))
			Out(Unit(s_aMoves[2], s_vZ * -1.0f));
	}

	void Cuts(const P8KnifeHand& h, float fTime)
	{
		if (s_fWet > 0.0f)
		{
			s_fWet -= fTime;
			if ((s_fDrip -= fTime) <= 0.0f)
			{
				P5Blood_Drip(Along(c_fTip));
				s_fDrip = GetRandom(0.08f, 0.2f) + (7.0f - s_fWet) * 0.09f;
			}
		}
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

		if (s_fWait <= 0.0f)
		{
			// M-P8-26: its edge at a throat, however slowly it is drawn over it
			const bool bPoint = fInto > 0.7f * fNeeds && fInto > fTip * 0.55f;
			if (!bPoint && fTip > 0.45f * fNeeds && P8Fist_Throat(Along(c_fGuard + 0.015f), Along(c_fTip - 0.005f), 2.2f, &met) &&
				(met.vAt - Along(0.14f)).Dot(s_vY) > -1.5f)
			{
				LTVector vDir = Unit(s_aMoves[2], s_vY), vSide = s_vX * (vDir.Dot(s_vX) < 0.0f ? -1.0f : 1.0f);
				P8Fist_Cut(met, vDir, 1.0f, P8F_BLADE);
				s_fBlood = 1.0f;
				s_fWet = 7.0f;
				LTVector vFront = s_vY * -1.0f;
				P5Marks_Add(met.hObj, LTNULL, met.vAt, s_vX, &vFront, s_vAt, false, 1.0f);
				P5Blood_Cut(met.vAt + s_vY * -4.0f, Unit(vSide - s_vY * 0.7f, vDir), 1.0f);
				P5Blood_Spurt(met.vAt + s_vY * -4.0f, s_vY * -1.0f, 2.2f);
				Flesh(met.vAt);
				P7Rumble_Hand(s_nHand, 0.9f, 140);
				s_fWait = 0.6f;
			}
			// point first
			else if (bPoint)
			{
				float fHow = Clamp01((fInto - 0.7f * fNeeds) / 3.2f);
				bool  bHe = P8Fist_Meets(s_aWorldWas[2], aWorld[2], 0.8f, &met);
				ClientIntersectInfo info;
				if (bHe || P5Ragdoll_Pin(s_aWorldWas[2], aWorld[2], 0.8f, LTNULL, &pin, &vAt))
				{
					if (bHe)
						P8Fist_Cut(met, s_vZ, fHow < 0.05f ? 0.05f : fHow, P8F_BLADE | P8F_STAB);
					else
					{
						P5Ragdoll_Punch(s_aWorldWas[2], aWorld[2], s_vZ, 0.2f + 0.3f * fHow);
						Flesh(aWorld[2]);
					}
					s_vWound = aWorld[2];
					s_fBlood = Clamp01(s_fBlood + 0.7f);
					s_fWet = 7.0f;
					LTVector vBack = s_vZ * -1.0f;
					P5Marks_Add(bHe ? met.hObj : LTNULL, bHe ? LTNULL : &pin, aWorld[2], s_vX, &vBack, s_vAt, true, fHow);
					P5Blood_Cut(aWorld[2], s_vZ * -1.0f, 0.5f + 0.5f * fHow);
					P7Rumble_Hand(s_nHand, 0.7f + 0.3f * fHow, 110);
					bool bStuck = bHe && StickIn(met.hObj, met.pNode);
					if (!bHe)
					{
						s_hIn = LTNULL;
						s_Pin = pin;
						s_bPin = true;
						s_bWorld = false;
						bStuck = Fasten();
					}
					if (bStuck)
						Sticks(h, fHow);
					s_eIs = HAND;
					s_fWait = 0.15f;
				}
				// wood and earth hold it too
				else if (fInto > 1.8f * fNeeds && Ray(s_aWorldWas[2], aWorld[2] + s_vZ * 0.5f, &info) && Soft(GetSurfaceType(info)) &&
					fabs(info.m_Plane.m_Normal.Dot(s_vZ)) > 0.5f)
				{
					SurfaceType e = GetSurfaceType(info);
					P8Fist_Tell(info.m_Point, s_vZ, 0.2f + 0.8f * fHow, P8F_BLADE);
					Strikes(info.m_Point, e, 90);
					P7Rumble_Hand(s_nHand, 0.8f, 80);
					s_vAt = info.m_Point - s_vZ * (c_fTip * c_fSize);
					s_hIn = LTNULL;
					s_bPin = false;
					s_bWorld = true;
					Fasten();
					Sticks(h, fHow);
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
					s_fBlood = Clamp01(s_fBlood + 0.4f);
					s_fWet = 7.0f;
					P5Marks_Add(bHe ? met.hObj : LTNULL, bHe ? LTNULL : &pin, aWorld[i], Across(s_vZ, vDir), LTNULL, s_vAt, false, fHow);
					P5Blood_Cut(aWorld[i], vDir, 0.5f + 0.5f * fHow);
					P5Blood_Spurt(aWorld[i], Unit(s_vAt - aWorld[i], vDir), 0.5f + 0.7f * fHow);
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
				s_fBlood = Clamp01(s_fBlood + 0.7f);
				LTVector vBack = vWay * -1.0f;
				P5Marks_Add(bHe ? met.hObj : LTNULL, bHe ? LTNULL : &pin, vHit, s_vX, &vBack, vFrom, true, fHow);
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
				s_bWorld = true;
				s_fAge = 0.0f;
				Fasten();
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
	s_bPin = s_bIn = s_bSheath = s_bWorld = s_bHandOff = false;
	s_fBack = 0.0f;
	s_Lean.hObj = LTNULL;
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

	LeanOn(fTime);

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
			if (s_bIn)
				Let(vBody);
			else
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
			if (s_bIn)
				Stuck(pHands[o], 0.0f);
		}
		else if (bToggle ? aPress[s_nHand] : aLet[s_nHand])
		{
			if (s_bIn)
				Stuck(h, 0.0f);
			Let(vBody);
		}
		else if (s_bIn)
			Stuck(h, fTime);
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
			if (!Follow(fTime))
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
			// (M-P8-26: what is stuck has to be pulled out yet)
			bool bBody = bOn && s_eIs == STUCK;
			if (!bBody)
				Heard("Guns\\Snd\\Barrette\\select.wav", h.vAt, 300.0f, 90);
			if (!bOn)
			{
				s_eIs = SHEATH;
				s_bIn = s_bWorld = false;
				s_fBlood *= 0.25f;
			}
			Take(i, h, bBody);
			Hold(h, 0.0f);
			if (s_bIn)
				Stuck(h, 0.0f);
			break;
		}
	}
	if (s_eIs == SHEATH)
	{
		s_vAt = s_vSheath;
		Point(s_vSheathZ, s_vSheathY);
	}
}

// M-P8-26: a hand of the renderer's (columns: three axes and a place), from where the
// player's is to where it is on a knife that does not come along
bool P8Knife_Hand(int nHand, float* p)
{
	if (!P8Knife_In(nHand) || !s_bHandOff)
		return false;
	const LTVector aTo[3] = { s_vX, s_vY, s_vZ };
	for (int k = 0; k < 4; k++)
	{
		LTVector v(p[k], p[4 + k], p[8 + k]), w(0.0f, 0.0f, 0.0f);
		if (k == 3)
			v -= s_aHandAt[0];
		for (int i = 0; i < 3; i++)
			w += aTo[i] * v.Dot(s_aHandAt[1 + i]);
		if (k == 3)
			w += s_vAt;
		p[k] = w.x;
		p[4 + k] = w.y;
		p[8 + k] = w.z;
	}
	return true;
}

bool P8Knife_Pulls(HOBJECT hObj) { return hObj && s_Lean.hObj == hObj; }

void P8Knife_Node(HOBJECT hObj, HMODELNODE hNode, LTMatrix* pMat)
{
	if (!pMat || !P8Knife_Pulls(hObj) || hNode != s_Lean.hNode)
		return;
	const LTVector a = Unit(s_Lean.vArm, LTVector(0.0f, 1.0f, 0.0f)), b = Unit(s_Lean.vArm + s_Lean.vIs, a), x = Across(a, b);
	const float    f = x.Mag();
	if (f < 0.0005f)
		return;
	const LTVector k = x * (1.0f / f);
	const float    fTurn = (float)atan2(f, a.Dot(b));
	for (int c = 0; c < 3; c++)
	{
		LTVector v = About(LTVector(pMat->m[0][c], pMat->m[1][c], pMat->m[2][c]), k, fTurn);
		pMat->m[0][c] = v.x;
		pMat->m[1][c] = v.y;
		pMat->m[2][c] = v.z;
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
