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
#include "cshell/p8_litter.h"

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
		float		fReach;
		const char*	pBare;				// M-P8-39: it is the model that was in the hand
		int			nId, nAmmo, nClip;	// M-P8-19: whose it is, and what is in it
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
		LTRotation rRot;
		if (s_p->pBare)
		{
			// by the handle, as the hand had it (p8_second.cpp)
			LTVector vNone(0.0f, 0.0f, 0.0f), vOne(1.0f, 1.0f, 1.0f), a[3], vTo;
			const LTVector &R = s_p->vR, &U = s_p->vU, &F = s_p->vF;
			const float f = P8VR_Scale();
			rRot.Init();
			g_pLTClient->SetObjectPos(s_p->hObj, &vNone, LTTRUE);
			g_pLTClient->SetObjectRotation(s_p->hObj, &rRot);
			g_pLTClient->SetObjectScale(s_p->hObj, &vOne);
			if (P8VR_HeldBy(s_p->hObj, s_p->pBare, a, vTo))
			{
				LTVector vAt = s_p->vPos + (R * vTo.x + U * vTo.y + F * vTo.z) * f, vScale(f, f, f);
				LTVector vUp = R * a[0].y + U * a[1].y + F * a[2].y, vAhead = R * a[0].z + U * a[1].z + F * a[2].z;
				g_pLTClient->AlignRotation(&rRot, &vAhead, &vUp);
				g_pLTClient->SetObjectScale(s_p->hObj, &vScale);
				g_pLTClient->SetObjectRotation(s_p->hObj, &rRot);
				g_pLTClient->SetObjectPos(s_p->hObj, &vAt, LTTRUE);
			}
			return;
		}
		// (these models lie on their side: their up is the weapon's right)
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
	// M-P8-39: the same that was in the hand, and so as large.  Other people's, which
	// it was, are made larger than life, each as much as somebody saw fit
	SAFE_STRCPY(theStruct.m_Filename, pWeapon->szPVModel);
	SAFE_STRCPY(theStruct.m_SkinName, pWeapon->szPVSkin);
	s_p->pBare = LTNULL;
	s_p->hObj = g_pLTClient->CreateObject(&theStruct);
	if (s_p->hObj)
	{
		LTVector a[3], vTo;
		HMODELANIM hAni = g_pLTClient->GetAnimIndex(s_p->hObj, "Idle_0");
		if (hAni != INVALID_MODEL_ANIM)
			g_pLTClient->SetModelAnimation(s_p->hObj, hAni);
		g_pLTClient->SetModelLooping(s_p->hObj, LTFALSE);
		if (P8VR_HeldBy(s_p->hObj, pWeapon->szPVModel, a, vTo))
			s_p->pBare = pWeapon->szPVModel;
		else
			End();
	}
	if (!s_p->hObj)
	{
		theStruct.m_Scale = pWeapon->vHHScale;
		SAFE_STRCPY(theStruct.m_Filename, pWeapon->szHHModel);
		SAFE_STRCPY(theStruct.m_SkinName, pWeapon->szHHSkin);
		s_p->hObj = g_pLTClient->CreateObject(&theStruct);
	}
	if (!s_p->hObj)
		return;

	// Other people's weapons are drawn larger than life; this one is as large
	// as it was in the hand
	HMODELSOCKET hSocket;
	LTransform   tr;
	if (!s_p->pBare && g_pModelLT->GetSocket(s_p->hObj, "Flash", hSocket) == LT_OK && g_pModelLT->GetSocketTransform(s_p->hObj, hSocket, tr, LTTRUE) == LT_OK)
	{
		float f = (tr.m_Pos - vPos).Mag();
		f = f > 1.0f ? fReach / f : 1.0f;
		LTVector vScale = pWeapon->vHHScale * (f < 0.3f ? 0.3f : f > 1.3f ? 1.3f : f);
		g_pLTClient->SetObjectScale(s_p->hObj, &vScale);
	}

	s_p->fReach = fReach;
	s_p->nId = pWeapon->nId;
	s_p->nAmmo = s_p->nClip = 0;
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
	// (the other one's is at its place on her again after a while)
	s_p->fAge += fTime;
	if (s_p == &s_a[1] && s_p->fAge > 20.0f)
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

HOBJECT P8Drop_Bare(int n) { return s_a[n].hObj && s_a[n].pBare ? s_a[n].hObj : LTNULL; }

// M-P8-19: it is there for whichever hand takes it
bool P8Drop_Has(int n) { return s_a[n].hObj != LTNULL; }
bool P8Drop_Flies(int n) { return s_a[n].hObj && !s_a[n].bLies && s_a[n].nBounced < 2 && s_a[n].fAge < 4.0f; }
int  P8Drop_Id() { return s_a[1].hObj ? s_a[1].nId : WMGR_INVALID_ID; }

void P8Drop_Where(int n, LTVector& vAt, LTVector& vF, LTVector& vU)
{
	vAt = s_a[n].vPos;
	vF = s_a[n].vF;
	vU = s_a[n].vU;
}

float P8Drop_Far(int n, const LTVector& vHand)
{
	const Fallen& p = s_a[n];
	float f = (vHand - p.vPos).Dot(p.vF), fMost = p.fReach * 0.8f;
	return (vHand - p.vPos - p.vF * (f < 0.0f ? 0.0f : f > fMost ? fMost : f)).Mag();
}

void P8Drop_Loaded(int nAmmo, int nClip)
{
	s_a[1].nAmmo = nAmmo;
	s_a[1].nClip = nClip;
}

void P8Drop_Rounds(int& nId, int& nAmmo, int& nClip)
{
	nId = P8Drop_Id();
	nAmmo = s_a[1].nAmmo;
	nClip = s_a[1].nClip;
}

// The weapon's becomes the other one, where it lies
void P8Drop_Other(int nId, int nAmmo, int nClip)
{
	s_p = &s_a[1];
	End();
	s_a[1] = s_a[0];
	s_a[0].hObj = LTNULL;
	s_a[1].nId = nId;
	s_a[1].fAge = 0.0f;
	P8Drop_Loaded(nAmmo, nClip);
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
