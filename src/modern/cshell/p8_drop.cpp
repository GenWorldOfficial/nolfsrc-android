// ----------------------------------------------------------------------- //
//
// MODULE  : p8_drop.cpp
//
// PURPOSE : Package P8 (MODERN.md), M-P8-06: in a headset the weapon is held
//           by the controller's grip, and falls when that is let go of.  Here
//           it falls: with what the hand gave it, off walls, to the floor,
//           where it lies on its side until she has it again (p8_vr.cpp).
//
//           It is only to be seen: for the game she carries it all the time,
//           so no weapon and no round is ever lost.
//
//           Native port only (NOLF_NATIVE).
//
// ----------------------------------------------------------------------- //

#include "stdafx.h"
#include "cshell/p8_drop.h"

#ifdef NOLF_NATIVE

#include "ClientSoundMgr.h"
#include "CommonUtilities.h"
#include "WeaponMgr.h"

#include <math.h>

namespace
{
	HLOCALOBJ	s_hObj;
	LTVector	s_vPos, s_vVel, s_vTurn;
	LTVector	s_vR, s_vU, s_vF;
	LTVector	s_vFloor;				// what it lies on
	bool		s_bLies;
	int			s_nBounced;

	const float	c_fHalf = 2.0f;			// half as thick as a weapon is

	// (LTVector::Cross is the other way about)
	LTVector Across(const LTVector& a, const LTVector& b)
	{
		return LTVector(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
	}

	LTVector Unit(const LTVector& v, const LTVector& vElse)
	{
		float f = v.Mag();
		return f > 0.0001f ? v * (1.0f / f) : vElse;
	}

	void Place()
	{
		// (these models lie on their side: their up is the weapon's right)
		LTRotation rRot;
		g_pLTClient->AlignRotation(&rRot, &s_vF, &s_vR);
		g_pLTClient->SetObjectRotation(s_hObj, &rRot);
		g_pLTClient->SetObjectPos(s_hObj, &s_vPos);
	}

	void Rotate(const LTVector& vAxis, float f)
	{
		float c = (float)cos(f), s = (float)sin(f);
		s_vF = Unit(s_vF * c + Across(vAxis, s_vF) * s + vAxis * (vAxis.Dot(s_vF) * (1.0f - c)), s_vF);
		s_vU = s_vU * c + Across(vAxis, s_vU) * s + vAxis * (vAxis.Dot(s_vU) * (1.0f - c));
		s_vU = Unit(s_vU - s_vF * s_vU.Dot(s_vF), s_vU);
		s_vR = Across(s_vU, s_vF);
	}

	bool Ray(const LTVector& vFrom, const LTVector& vTo, IntersectInfo* pInfo)
	{
		ClientIntersectQuery query;
		query.m_From  = vFrom;
		query.m_To    = vTo;
		query.m_Flags = IGNORE_NONSOLID | INTERSECT_HPOLY;
		return g_pLTClient->IntersectSegment(&query, pInfo) && IsMainWorld(pInfo->m_hObject);
	}
}

void P8Drop_Start(WEAPON* pWeapon, const LTVector& vPos, const LTVector& vRight, const LTVector& vUp, const LTVector& vForward,
				  const LTVector& vVel, const LTVector& vTurn, float fReach)
{
	P8Drop_End();
	if (!pWeapon || !pWeapon->szHHModel[0])
		return;

	ObjectCreateStruct theStruct;
	INIT_OBJECTCREATESTRUCT(theStruct);
	theStruct.m_ObjectType = OT_MODEL;
	theStruct.m_Flags = FLAG_VISIBLE;
	theStruct.m_Flags2 = FLAG2_DYNAMICDIRLIGHT;
	theStruct.m_Pos = vPos;
	theStruct.m_Rotation.Init();
	theStruct.m_Scale = pWeapon->vHHScale;
	SAFE_STRCPY(theStruct.m_Filename, pWeapon->szHHModel);
	SAFE_STRCPY(theStruct.m_SkinName, pWeapon->szHHSkin);
	s_hObj = g_pLTClient->CreateObject(&theStruct);
	if (!s_hObj)
		return;

	// Other people's weapons are drawn larger than life; this one is as large
	// as it was in the hand
	HMODELSOCKET hSocket;
	LTransform   tr;
	if (g_pModelLT->GetSocket(s_hObj, "Flash", hSocket) == LT_OK && g_pModelLT->GetSocketTransform(s_hObj, hSocket, tr, LTTRUE) == LT_OK)
	{
		float f = (tr.m_Pos - vPos).Mag();
		f = f > 1.0f ? fReach / f : 1.0f;
		LTVector vScale = pWeapon->vHHScale * (f < 0.3f ? 0.3f : f > 1.3f ? 1.3f : f);
		g_pLTClient->SetObjectScale(s_hObj, &vScale);
	}

	s_vPos = vPos;
	s_vVel = vVel;
	s_vTurn = vTurn;
	s_vR = vRight;
	s_vU = vUp;
	s_vF = vForward;
	s_bLies = false;
	s_nBounced = 0;
	Place();
}

void P8Drop_Update(float fTime)
{
	if (!s_hObj)
		return;
	if (fTime > 0.1f)
		fTime = 0.1f;

	if (s_bLies)
	{
		// onto its side, whichever is nearer
		LTVector vSide = s_vFloor * (s_vR.Dot(s_vFloor) < 0.0f ? -1.0f : 1.0f);
		float    f = 1.0f - (float)exp(-14.0f * fTime);
		LTVector vR = Unit(s_vR + (vSide - s_vR) * f, vSide);
		s_vF = Unit(s_vF - vR * s_vF.Dot(vR), s_vF);
		s_vR = vR;
		s_vU = Across(s_vF, s_vR);
		Place();
		return;
	}

	s_vVel.y -= 580.0f * fTime;
	float fTurn = s_vTurn.Mag();
	if (fTurn > 0.01f)
		Rotate(s_vTurn * (1.0f / fTurn), fTurn * fTime);

	IntersectInfo info;
	LTVector vTo = s_vPos + s_vVel * fTime, vWay = Unit(s_vVel, LTVector(0, -1, 0));
	if (Ray(s_vPos, vTo + vWay * c_fHalf, &info))
	{
		LTVector n = info.m_Plane.m_Normal;
		float    fInto = s_vVel.Dot(n);

		s_vPos = info.m_Point + n * c_fHalf;
		s_vVel = (s_vVel - n * (fInto * 1.3f)) * 0.55f;
		s_vTurn = s_vTurn * 0.4f + Across(n, s_vVel) * 0.05f;
		if (fInto < -60.0f && s_nBounced < 4)
		{
			char szName[64];
			sprintf(szName, "SFX\\Debris\\Snd\\SmallMetal\\gib_%d.wav", GetRandom(1, 2));
			g_pClientSoundMgr->PlaySoundFromPos(s_vPos, szName, 600.0f, SOUNDPRIORITY_MISC_LOW, 0, s_nBounced ? 45 : 80);
		}
		s_nBounced++;
		if (n.y > 0.6f && (s_vVel.Mag() < 50.0f || s_nBounced > 5))
		{
			s_bLies = true;
			s_vFloor = n;
		}
	}
	else
		s_vPos = vTo;
	Place();
}

void P8Drop_End()
{
	if (s_hObj)
		g_pLTClient->DeleteObject(s_hObj);
	s_hObj = LTNULL;
}

#endif // NOLF_NATIVE
