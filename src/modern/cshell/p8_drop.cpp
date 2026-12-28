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
	struct Fallen
	{
		HLOCALOBJ	hObj;
		LTVector	vPos, vVel, vTurn;
		LTVector	vR, vU, vF;
		LTVector	vFloor;				// what it lies on
		bool		bLies;
		int			nBounced;
		float		fAge;
	};
	Fallen		s_a[2];					// the right hand's, and the left's (M-P8-15)
	Fallen*		s_p = s_a;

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

	void End()
	{
		if (s_p->hObj)
			g_pLTClient->DeleteObject(s_p->hObj);
		s_p->hObj = LTNULL;
	}

	void Place()
	{
		// (these models lie on their side: their up is the weapon's right)
		LTRotation rRot;
		g_pLTClient->AlignRotation(&rRot, &s_p->vF, &s_p->vR);
		g_pLTClient->SetObjectRotation(s_p->hObj, &rRot);
		g_pLTClient->SetObjectPos(s_p->hObj, &s_p->vPos);
	}

	void Rotate(const LTVector& vAxis, float f)
	{
		float c = (float)cos(f), s = (float)sin(f);
		s_p->vF = Unit(s_p->vF * c + Across(vAxis, s_p->vF) * s + vAxis * (vAxis.Dot(s_p->vF) * (1.0f - c)), s_p->vF);
		s_p->vU = s_p->vU * c + Across(vAxis, s_p->vU) * s + vAxis * (vAxis.Dot(s_p->vU) * (1.0f - c));
		s_p->vU = Unit(s_p->vU - s_p->vF * s_p->vU.Dot(s_p->vF), s_p->vU);
		s_p->vR = Across(s_p->vU, s_p->vF);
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
				  const LTVector& vVel, const LTVector& vTurn, float fReach, int nHand)
{
	s_p = &s_a[nHand ? 1 : 0];
	End();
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
	s_p->hObj = g_pLTClient->CreateObject(&theStruct);
	if (!s_p->hObj)
		return;

	// Other people's weapons are drawn larger than life; this one is as large
	// as it was in the hand
	HMODELSOCKET hSocket;
	LTransform   tr;
	if (g_pModelLT->GetSocket(s_p->hObj, "Flash", hSocket) == LT_OK && g_pModelLT->GetSocketTransform(s_p->hObj, hSocket, tr, LTTRUE) == LT_OK)
	{
		float f = (tr.m_Pos - vPos).Mag();
		f = f > 1.0f ? fReach / f : 1.0f;
		LTVector vScale = pWeapon->vHHScale * (f < 0.3f ? 0.3f : f > 1.3f ? 1.3f : f);
		g_pLTClient->SetObjectScale(s_p->hObj, &vScale);
	}

	s_p->vPos = vPos;
	s_p->vVel = vVel;
	s_p->vTurn = vTurn;
	s_p->vR = vRight;
	s_p->vU = vUp;
	s_p->vF = vForward;
	s_p->bLies = false;
	s_p->fAge = 0.0f;
	s_p->nBounced = 0;
	Place();
}

static void Falls(float fTime)
{
	if (!s_p->hObj)
		return;
	// (the left hand's is at its place on her again before long)
	s_p->fAge += fTime;
	if (s_p == &s_a[1] && s_p->fAge > 4.0f)
	{
		End();
		return;
	}
	if (fTime > 0.1f)
		fTime = 0.1f;

	if (s_p->bLies)
	{
		// onto its side, whichever is nearer
		LTVector vSide = s_p->vFloor * (s_p->vR.Dot(s_p->vFloor) < 0.0f ? -1.0f : 1.0f);
		float    f = 1.0f - (float)exp(-14.0f * fTime);
		LTVector vR = Unit(s_p->vR + (vSide - s_p->vR) * f, vSide);
		s_p->vF = Unit(s_p->vF - vR * s_p->vF.Dot(vR), s_p->vF);
		s_p->vR = vR;
		s_p->vU = Across(s_p->vF, s_p->vR);
		Place();
		return;
	}

	s_p->vVel.y -= 580.0f * fTime;
	float fTurn = s_p->vTurn.Mag();
	if (fTurn > 0.01f)
		Rotate(s_p->vTurn * (1.0f / fTurn), fTurn * fTime);

	IntersectInfo info;
	LTVector vTo = s_p->vPos + s_p->vVel * fTime, vWay = Unit(s_p->vVel, LTVector(0, -1, 0));
	if (Ray(s_p->vPos, vTo + vWay * c_fHalf, &info))
	{
		LTVector n = info.m_Plane.m_Normal;
		float    fInto = s_p->vVel.Dot(n);

		s_p->vPos = info.m_Point + n * c_fHalf;
		s_p->vVel = (s_p->vVel - n * (fInto * 1.3f)) * 0.55f;
		s_p->vTurn = s_p->vTurn * 0.4f + Across(n, s_p->vVel) * 0.05f;
		if (fInto < -60.0f && s_p->nBounced < 4)
		{
			char szName[64];
			sprintf(szName, "SFX\\Debris\\Snd\\SmallMetal\\gib_%d.wav", GetRandom(1, 2));
			g_pClientSoundMgr->PlaySoundFromPos(s_p->vPos, szName, 600.0f, SOUNDPRIORITY_MISC_LOW, 0, s_p->nBounced ? 45 : 80);
		}
		s_p->nBounced++;
		if (n.y > 0.6f && (s_p->vVel.Mag() < 50.0f || s_p->nBounced > 5))
		{
			s_p->bLies = true;
			s_p->vFloor = n;
		}
	}
	else
		s_p->vPos = vTo;
	Place();
}

void P8Drop_Update(float fTime)
{
	for (int i = 0; i < 2; i++)
	{
		s_p = &s_a[i];
		Falls(fTime);
	}
}

bool P8Drop_Left(bool bEnd)
{
	bool b = s_a[1].hObj != LTNULL;
	if (b && bEnd)
	{
		s_p = &s_a[1];
		End();
	}
	return b;
}

void P8Drop_End(bool bBoth)
{
	for (int i = 0; i < (bBoth ? 2 : 1); i++)
	{
		s_p = &s_a[i];
		End();
	}
}

#endif // NOLF_NATIVE
