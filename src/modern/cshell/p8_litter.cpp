// ----------------------------------------------------------------------- //
//
// MODULE  : p8_litter.cpp
//
// PURPOSE : Package P8 (MODERN.md), M-P8-16: in a headset every magazine that
//           falls stays where it fell, for as long as the player wants it to.
//
//           A magazine is a joint of its weapon's model.  What lies about is
//           that model again, for each, of which the renderer draws that joint
//           and nothing else (mr_models.cpp: known by its user flags); it is
//           lit where it lies.  Speed loaders are drawn as the one in the hand.
//
//           VRMagazineTime: seconds; 600 and more, till the level ends.
//
//           Native port only (NOLF_NATIVE).
//
// ----------------------------------------------------------------------- //

#include "stdafx.h"
#include "cshell/p8_litter.h"

#ifdef NOLF_NATIVE

#include "ClientSoundMgr.h"
#include "CommonUtilities.h"
#include "GameClientShell.h"
#include "VarTrack.h"
#include "WeaponMgr.h"
#include "vrgun.h"

#include <math.h>

extern CGameClientShell* g_pGameClientShell;

// (LTVector::Cross is the other way about)
static LTVector Across(const LTVector& a, const LTVector& b)
{
	return LTVector(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
}

static void Turned(P8Thing& t, const LTVector& vAxis, float f)
{
	float c = (float)cos(f), s = (float)sin(f);
	for (int i = 0; i < 3; i++)
		t.a[i] = t.a[i] * c + Across(vAxis, t.a[i]) * s + vAxis * (vAxis.Dot(t.a[i]) * (1.0f - c));
}
void P8Thing_Falls(P8Thing& t, float fTime)
{
	if (!t.bOn)
		return;
	fTime = fTime > 0.1f ? 0.1f : fTime;
	t.fAge += fTime;
	if (t.bLies)
	{
		// onto its flat side
		LTVector vSide = t.vFloor * (t.a[0].Dot(t.vFloor) < 0.0f ? -1.0f : 1.0f), vAxis = Across(t.a[0], vSide);
		float    fSin = vAxis.Mag();
		if (fSin > 0.001f)
			Turned(t, vAxis * (1.0f / fSin), (float)atan2(fSin, t.a[0].Dot(vSide)) * (1.0f - (float)exp(-12.0f * fTime)));
		return;
	}
	t.vVel.y -= 580.0f * fTime;
	float fTurn = t.vTurn.Mag();
	if (fTurn > 0.01f)
		Turned(t, t.vTurn * (1.0f / fTurn), fTurn * fTime);

	ClientIntersectQuery query;
	IntersectInfo info;
	LTVector vTo = t.vAt + t.vVel * fTime, vWay = t.vVel;
	vWay = vWay.Mag() > 0.001f ? vWay * (1.0f / vWay.Mag()) : LTVector(0.0f, -1.0f, 0.0f);
	query.m_From  = t.vAt;
	query.m_To    = vTo + vWay * t.fThick;
	query.m_Flags = IGNORE_NONSOLID | INTERSECT_HPOLY;
	if (!g_pLTClient->IntersectSegment(&query, &info) || !IsMainWorld(info.m_hObject))
	{
		t.vAt = vTo;
		t.bOn = t.fAge < 6.0f;		// (it fell out of the world)
		return;
	}
	LTVector n = info.m_Plane.m_Normal;
	float    fInto = t.vVel.Dot(n);
	t.vAt = info.m_Point + n * t.fThick;
	t.vVel = (t.vVel - n * (fInto * 1.25f)) * 0.5f;
	t.vTurn = t.vTurn * 0.5f + Across(n, t.vVel) * 0.04f;
	if (fInto < -60.0f && t.nBounced < 3)
	{
		char szName[64];
		sprintf(szName, "SFX\\Debris\\Snd\\SmallMetal\\gib_%d.wav", GetRandom(1, 2));
		g_pClientSoundMgr->PlaySoundFromPos(t.vAt, szName, 400.0f, SOUNDPRIORITY_MISC_LOW, 0, t.nBounced ? 25 : 50);
	}
	t.nBounced++;
	if (n.y > 0.6f && (t.vVel.Mag() < 60.0f || t.nBounced > 4))
	{
		t.bLies = true;
		t.vFloor = n;
		t.fAge = 0.0f;
	}
}

namespace
{
	struct Piece
	{
		P8Thing			t;
		float			fSince;			// how long it has been there
		HLOCALOBJ		hObj;			// or LTNULL: a speed loader, whose middle is at vMiddle
		LTVector		vMiddle;
		LTVector		vNode, vUp, vAhead;	// the joint, from what is held, and the model's axes: in the thing's
		P8LitterRound	aRounds[P8LITTER_ROUNDS];
		int				nRounds;
	};
	enum { MOST = 150 };				// (the oldest goes)
	Piece		s_a[MOST];
	int			s_n;
	VarTrack	s_vtTime;

	void Remove(int i)
	{
		if (s_a[i].hObj)
			g_pLTClient->DeleteObject(s_a[i].hObj);
		for (; i < s_n - 1; i++)
			s_a[i] = s_a[i + 1];
		s_n--;
	}
	Piece& Add(const P8Thing& t)
	{
		if (s_n >= MOST)
			Remove(0);
		Piece& p = s_a[s_n++];
		p.t = t;
		p.t.bOn = true;
		p.fSince = 0.0f;
		p.hObj = LTNULL;
		p.nRounds = 0;
		return p;
	}
	LTVector From(const P8Thing& t, const LTVector& v) { return t.a[0] * v.x + t.a[1] * v.y + t.a[2] * v.z; }
	// into the thing's axes: they are at right angles, but one may be the other way
	LTVector Into(const P8Thing& t, const LTVector& v) { return LTVector(t.a[0].Dot(v), t.a[1].Dot(v), t.a[2].Dot(v)); }

	void Place(Piece& p)
	{
		LTVector   vPos = p.t.vAt + From(p.t, p.vNode), vUp = From(p.t, p.vUp), vAhead = From(p.t, p.vAhead);
		LTRotation rRot;
		g_pLTClient->AlignRotation(&rRot, &vAhead, &vUp);
		g_pLTClient->SetObjectRotation(p.hObj, &rRot);
		g_pLTClient->SetObjectPos(p.hObj, &vPos);
	}
}

void P8Litter_Init()
{
	s_vtTime.Init(g_pLTClient, "VRMagazineTime", LTNULL, 120.0f);
}

void P8Litter_Loader(const P8Thing& t, const LTVector& vMiddle)
{
	Piece& p = Add(t);
	p.vMiddle = Into(t, vMiddle);
}

void P8Litter_Magazine(const P8Thing& t, WEAPON* pWeapon, int nNode, const LTVector& vHeld, float fWorld, const P8LitterRound* pRounds, int nRounds)
{
	ObjectCreateStruct theStruct;
	INIT_OBJECTCREATESTRUCT(theStruct);
	theStruct.m_ObjectType = OT_MODEL;
	theStruct.m_Flags2 = FLAG2_DYNAMICDIRLIGHT;
	theStruct.m_Pos.Init();
	theStruct.m_Rotation.Init();
	SAFE_STRCPY(theStruct.m_Filename, pWeapon->szPVModel);
	SAFE_STRCPY(theStruct.m_SkinName, pWeapon->szPVSkin);
	HLOCALOBJ hObj = g_pLTClient->CreateObject(&theStruct);
	if (!hObj)
		return;
	HMODELANIM nIdle = g_pLTClient->GetAnimIndex(hObj, "Idle_0");
	if (nIdle != INVALID_MODEL_ANIM)
		g_pLTClient->SetModelAnimation(hObj, nIdle);
	g_pLTClient->SetModelLooping(hObj, LTFALSE);

	// as it is at rest in the weapon, where its joint is, and which way it lies
	LTVector   a[3], vTo;
	LTransform tr;
	if (!P8VR_HeldBy(hObj, pWeapon->szPVModel, a, vTo) || g_pModelLT->GetNodeTransform(hObj, (HMODELNODE)nNode, tr, LTTRUE) != LT_OK)
	{
		g_pLTClient->DeleteObject(hObj);
		return;
	}
	Piece&   p = Add(t);
	LTVector v = tr.m_Pos;
	p.hObj = hObj;
	p.vNode = (LTVector(a[0].Dot(v), a[1].Dot(v), a[2].Dot(v)) + vTo - vHeld) * fWorld;
	p.vUp.Init(a[0].y, a[1].y, a[2].y);
	p.vAhead.Init(a[0].z, a[1].z, a[2].z);
	for (p.nRounds = 0; p.nRounds < nRounds && p.nRounds < P8LITTER_ROUNDS; p.nRounds++)
		p.aRounds[p.nRounds] = pRounds[p.nRounds];
	LTVector vScale(fWorld, fWorld, fWorld);
	g_pLTClient->SetObjectScale(hObj, &vScale);
	g_pLTClient->SetObjectUserFlags(hObj, VRGUN_LITTER | (uint32)nNode);
	Place(p);
	g_pLTClient->SetObjectFlags(hObj, g_pLTClient->GetObjectFlags(hObj) | FLAG_VISIBLE);
}

void P8Litter_Update(float fTime, VRGun* pGun)
{
	float    fMost = s_vtTime.IsInitted() ? s_vtTime.GetFloat() : 120.0f;
	LTVector vCam(0.0f, 0.0f, 0.0f);
	if (pGun)
		g_pLTClient->GetObjectPos(g_pGameClientShell->GetCamera(), &vCam);

	for (int i = s_n - 1; i >= 0; i--)
	{
		Piece& p = s_a[i];
		p.fSince += fTime;
		bool bMoves = !p.t.bLies || p.t.fAge < 1.5f;
		if (bMoves)
			P8Thing_Falls(p.t, fTime);
		if (!p.t.bOn || (fMost < 600.0f && p.fSince > (fMost < 1.0f ? 1.0f : fMost)))
		{
			Remove(i);
			continue;
		}
		if (p.hObj && bMoves)
			Place(p);
		if (!pGun)
			continue;
		LTVector v = p.t.vAt - vCam;
		if (!p.hObj)
		{
			if (pGun->nLitter >= (int)(sizeof(pGun->Litter) / sizeof(pGun->Litter[0])))
				continue;
			LTVector        vAt = p.t.vAt + From(p.t, p.vMiddle);
			const LTVector* aRow[4] = { &vAt, &p.t.a[0], &p.t.a[1], &p.t.a[2] };
			float*          pTo = pGun->Litter[pGun->nLitter++];
			for (int k = 0; k < 4; k++)
			{
				pTo[k * 3] = aRow[k]->x;
				pTo[k * 3 + 1] = aRow[k]->y;
				pTo[k * 3 + 2] = aRow[k]->z;
			}
			continue;
		}
		// (its cartridges are not to be seen from farther away)
		for (int k = 0; k < p.nRounds && v.MagSqr() < 420.0f * 420.0f; k++)
		{
			if (pGun->nRounds >= (int)(sizeof(pGun->Round) / sizeof(pGun->Round[0])))
				break;
			const P8LitterRound& r = p.aRounds[k];
			if (k >= 2 && r.nTip != VRGUN_FOLLOWER && v.MagSqr() > 150.0f * 150.0f)
				continue;				// (M-P8-42: nor those below them)
			const LTVector vAlong = From(p.t, r.vAlong), vUp = From(p.t, r.vUp);
			LTVector vAt = p.t.vAt + From(p.t, r.vAt) - vAlong * (r.nTip == VRGUN_FOLLOWER ? 0.0f : r.fLong * 0.5f);
			auto&    o = pGun->Round[pGun->nRounds++];
			o.At[0] = vAt.x;		o.At[1] = vAt.y;		o.At[2] = vAt.z;
			o.Along[0] = vAlong.x;	o.Along[1] = vAlong.y;	o.Along[2] = vAlong.z;
			o.Up[0] = vUp.x;		o.Up[1] = vUp.y;		o.Up[2] = vUp.z;
			o.fLong = r.fLong;
			o.fBullet = r.fBullet;
			o.fWide = r.fWide;
			o.nTip = r.nTip;
			o.bNeck = r.bNeck;
		}
	}
}

void P8Litter_End()
{
	while (s_n > 0)
		Remove(s_n - 1);
}

#endif // NOLF_NATIVE
