// ----------------------------------------------------------------------- //
//
// MODULE  : p8_holster.cpp
//
// PURPOSE : Package P8 (MODERN.md), M-P8-07: the places on her body where
//           weapons hang, in a headset: a long one over the right shoulder, a
//           pistol at the right hip.
//
//           A weapon that is let go of at its place hangs there; an empty
//           hand's grip takes it from there.  Until she has put one there
//           herself, the shoulder has the weapon of the key 0, or the long one
//           she carries that is the next before it, and the hip the first
//           pistol of the keys, from 1 on.
//
//           M-P8-15: and another pistol at the left hip, for the left hand; if
//           she has only one, there are two of it (VRTwins 0: there are not).
//
//           VRHolsters 0: none of this.  VRHolsterReach: how near the hand
//           must be, 1 as made.  VRHipDown, VRHipRight: where the hip's is,
//           centimetres more than it would be.
//
//           Native port only (NOLF_NATIVE).
//
// ----------------------------------------------------------------------- //

#include "stdafx.h"
#include "cshell/p8_holster.h"

#ifdef NOLF_NATIVE

#include "GameClientShell.h"
#include "CommandIDs.h"
#include "VarTrack.h"
#include "WeaponMgr.h"
#include "cshell/p8_second.h"

#include <math.h>

extern CGameClientShell* g_pGameClientShell;

namespace
{
	VarTrack	s_vtOn, s_vtReach, s_vtDown, s_vtRight, s_vtTwins;
	int			s_aPut[P8H_NUM] = { WMGR_INVALID_ID, WMGR_INVALID_ID, WMGR_INVALID_ID, WMGR_INVALID_ID };

	struct Shown { HLOCALOBJ hObj; int nId; };
	Shown		s_aShown[P8H_NUM];

	const float	c_fLong = 1.8f;			// (as p8_vr.cpp has it for two hands)

	float Var(VarTrack& vt, float f) { return vt.IsInitted() ? vt.GetFloat() : f; }

	bool Fits(int nId, int nSlot)
	{
		CPlayerStats* pStats = g_pGameClientShell->GetPlayerStats();
		return nId != WMGR_INVALID_ID && pStats && pStats->HaveWeapon((uint8)nId) && P8Holster_For(g_pWeaponMgr->GetWeapon(nId)) == (nSlot == P8H_LEFT ? P8H_HIP : nSlot) &&
			(nSlot != P8H_LEFT || P8Second_Fires(g_pWeaponMgr->GetWeapon(nId)));
	}
	int OfCommand(int nCommand)
	{
		return nCommand < g_pWeaponMgr->GetFirstWeaponCommandId() || nCommand > g_pWeaponMgr->GetLastWeaponCommandId() ?
			WMGR_INVALID_ID : g_pWeaponMgr->GetWeaponId((uint8)nCommand);
	}
	// from her head to the place
	LTVector Where(int nSlot, float fEyes)
	{
		if (nSlot == P8H_SHOULDER)
			return LTVector(0.19f, -0.08f, -0.17f);
		// (where hips are, for one as tall; one who sits has them nearer)
		float fDown = fEyes * 0.40f;
		fDown = fDown < 0.50f ? 0.50f : fDown > 0.70f ? 0.70f : fDown;
		return LTVector((0.22f + Var(s_vtRight, 0.0f) * 0.01f) * (nSlot == P8H_LEFT ? -1.0f : 1.0f), -fDown - 0.10f - Var(s_vtDown, 0.0f) * 0.01f, -0.02f);
	}
}

void P8Holster_Init()
{
	s_vtOn.Init(g_pLTClient, "VRHolsters", LTNULL, 1.0f);
	s_vtReach.Init(g_pLTClient, "VRHolsterReach", LTNULL, 1.0f);
	s_vtDown.Init(g_pLTClient, "VRHipDown", LTNULL, 0.0f);
	s_vtRight.Init(g_pLTClient, "VRHipRight", LTNULL, 0.0f);
	s_vtTwins.Init(g_pLTClient, "VRTwins", LTNULL, 1.0f);
}

bool P8Holster_On() { return Var(s_vtOn, 1.0f) != 0.0f; }

int P8Holster_At(const LTVector& vHand, float fEyes)
{
	float fReach = Var(s_vtReach, 1.0f);
	if (!P8Holster_On())
		return P8H_NONE;
	// (a rifle that is aimed has its handle before the face)
	// (M-P8-19: and it is over either shoulder: each hand has its own)
	const LTVector vOver((float)fabs(vHand.x), vHand.y, vHand.z);
	if (vHand.z < 0.02f && (vOver - Where(P8H_SHOULDER, fEyes)).Mag() < 0.25f * fReach)
		return P8H_SHOULDER;
	if ((vHand - Where(P8H_HIP, fEyes)).Mag() < 0.19f * fReach)
		return P8H_HIP;
	return P8Second_Can() && (vHand - Where(P8H_LEFT, fEyes)).Mag() < 0.19f * fReach ? P8H_LEFT : P8H_NONE;
}

bool P8Holster_Belt(const LTVector& vHand, float fEyes)
{
	LTVector v = vHand - Where(P8H_HIP, fEyes);
	v.x = vHand.x;
	return fabs(v.x) < 0.13f && v.y > -0.12f && v.y < 0.24f && v.z > -0.08f && v.z < 0.30f;
}

int P8Holster_For(const WEAPON* pWeapon)
{
	float f = P8VR_Length(pWeapon);
	return f <= 0.0f ? P8H_NONE : f > c_fLong ? P8H_SHOULDER : P8H_HIP;
}

int P8Holster_Has(int nSlot)
{
	if (nSlot <= P8H_NONE || nSlot >= P8H_NUM || !P8Holster_On() || !g_pWeaponMgr)
		return WMGR_INVALID_ID;
	// (M-P8-15: what the left hand has is not there; and at the left hip hangs
	// another than at the right one, or in the right hand)
	int nNot = P8Second_Id(), nNot2 = WMGR_INVALID_ID;
	if (nSlot == P8H_LEFT)
	{
		if (!P8Second_Can() || (P8Second_On() && !P8Second_Long()))
			return WMGR_INVALID_ID;
		CWeaponModel* pModel = g_pGameClientShell->GetWeaponModel();
		nNot = P8Holster_Has(P8H_HIP);
		nNot2 = pModel && pModel->GetWeapon() ? pModel->GetWeapon()->nId : WMGR_INVALID_ID;
	}
	if (s_aPut[nSlot] != nNot && s_aPut[nSlot] != nNot2 && Fits(s_aPut[nSlot], nSlot))
		return s_aPut[nSlot];

	int nFirst = g_pWeaponMgr->GetFirstWeaponCommandId(), nLast = g_pWeaponMgr->GetLastWeaponCommandId();
	const int nZero = COMMAND_ID_WEAPON_BASE + 9;			// (the key 0 is the tenth)
	if (nSlot == P8H_SHOULDER)
		for (int n = nZero; n >= nFirst; n--)
			if (OfCommand(n) != nNot && Fits(OfCommand(n), nSlot))
				return OfCommand(n);
	for (int n = nSlot == P8H_SHOULDER ? nZero + 1 : nFirst; n <= nLast; n++)
		if (OfCommand(n) != nNot && OfCommand(n) != nNot2 && Fits(OfCommand(n), nSlot))
			return OfCommand(n);
	// (she has no other: two of the same)
	if (nSlot != P8H_SHOULDER && Var(s_vtTwins, 1.0f) != 0.0f)
	{
		if (Fits(nNot, nSlot))
			return nNot;
		if (Fits(nNot2, nSlot))
			return nNot2;
	}
	return WMGR_INVALID_ID;
}

void P8Holster_Put(int nSlot, int nWeaponId)
{
	if (nSlot > P8H_NONE && nSlot < P8H_NUM)
		s_aPut[nSlot] = nWeaponId;
}

void P8Holster_Place(int nSlot, float fEyes, LTVector& vAt, LTVector& vF, LTVector& vU)
{
	vAt = Where(nSlot, fEyes);
	if (nSlot == P8H_SHOULDER)
	{
		// across the back, its handle up by the shoulder
		vF.Init(-0.42f, -0.90f, -0.12f);
		vU.Init(0.0f, 0.13f, -0.99f);
	}
	else
	{
		vF.Init(0.06f, -0.98f, -0.18f);
		vU.Init(0.0f, -0.18f, 0.98f);
	}
	vF.Norm();
	vU -= vF * vU.Dot(vF);
	vU.Norm();
}

void P8Holster_Hide(int nSlot)
{
	Shown& s = s_aShown[nSlot];
	if (s.hObj)
		g_pLTClient->DeleteObject(s.hObj);
	s.hObj = LTNULL;
	s.nId = WMGR_INVALID_ID;
}

void P8Holster_Show(int nSlot, int nWeaponId, const LTVector& vAt, const LTVector& vF, const LTVector& vR, float fReach)
{
	Shown&  s = s_aShown[nSlot];
	WEAPON* pWeapon = nWeaponId == WMGR_INVALID_ID ? LTNULL : g_pWeaponMgr->GetWeapon(nWeaponId);

	if (!pWeapon || !pWeapon->szHHModel[0])
	{
		P8Holster_Hide(nSlot);
		return;
	}
	if (s.hObj && s.nId != nWeaponId)
		P8Holster_Hide(nSlot);
	if (!s.hObj)
	{
		ObjectCreateStruct theStruct;
		INIT_OBJECTCREATESTRUCT(theStruct);
		theStruct.m_ObjectType = OT_MODEL;
		theStruct.m_Flags = FLAG_VISIBLE;
		theStruct.m_Flags2 = FLAG2_DYNAMICDIRLIGHT;
		theStruct.m_Pos = vAt;
		theStruct.m_Rotation.Init();
		theStruct.m_Scale = pWeapon->vHHScale;
		SAFE_STRCPY(theStruct.m_Filename, pWeapon->szHHModel);
		SAFE_STRCPY(theStruct.m_SkinName, pWeapon->szHHSkin);
		s.hObj = g_pLTClient->CreateObject(&theStruct);
		if (!s.hObj)
			return;
		s.nId = nWeaponId;

		// (as large as it is in the hand: p8_drop.cpp)
		HMODELSOCKET hSocket;
		LTransform   tr;
		if (g_pModelLT->GetSocket(s.hObj, "Flash", hSocket) == LT_OK && g_pModelLT->GetSocketTransform(s.hObj, hSocket, tr, LTTRUE) == LT_OK)
		{
			float f = (tr.m_Pos - vAt).Mag();
			f = f > 1.0f ? fReach / f : 1.0f;
			LTVector vScale = pWeapon->vHHScale * (f < 0.3f ? 0.3f : f > 1.3f ? 1.3f : f);
			g_pLTClient->SetObjectScale(s.hObj, &vScale);
		}
	}
	// (these models lie on their side: their up is the weapon's right)
	LTVector   vPos = vAt, vAhead = vF, vUp = vR;
	LTRotation rRot;
	g_pLTClient->AlignRotation(&rRot, &vAhead, &vUp);
	g_pLTClient->SetObjectRotation(s.hObj, &rRot);
	g_pLTClient->SetObjectPos(s.hObj, &vPos);
}

#endif // NOLF_NATIVE
