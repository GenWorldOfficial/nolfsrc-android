// ----------------------------------------------------------------------- //
//
// MODULE  : p8_second.cpp
//
// PURPOSE : Package P8 (MODERN.md), M-P8-15: a weapon of its own in the left
//           hand, in a headset.
//
//           The game knows one weapon: the right hand's, with its model, its
//           animations and its hands.  The left hand's is another: her
//           own model of it, without the arms that belong to that (the renderer
//           leaves them out), a magazine and a trigger of its own.  A
//           weapon that has its handle in that hand shoots (M-P8-19: any); a rifle
//           that it has by the fore-end is only carried, so that the right hand can
//           draw a pistol, and shoots again when that one takes its handle.
//           The rounds are out of the same pockets.  The server makes the
//           shot with the weapon that the message names (CPlayerObj::
//           HandleWeaponFireMessage), and not the one it thinks is in hand.
//
//           Which hand has what, and how it is passed from one to the other,
//           is p8_vr.cpp's.  With both hands full nobody takes a magazine: a
//           weapon that is held to the belt is loaded there.
//
//           VRSecondGun 0: none of this.  Single player only.
//
//           Native port only (NOLF_NATIVE).
//
// ----------------------------------------------------------------------- //

#include "stdafx.h"
#include "cshell/p8_second.h"

#ifdef NOLF_NATIVE

#include "GameClientShell.h"
#include "CharacterFX.h"
#include "ClientSoundMgr.h"
#include "ClientUtilities.h"
#include "CommonUtilities.h"
#include "MsgIDs.h"
#include "MuzzleFlashFX.h"
#include "VarTrack.h"
#include "WeaponMgr.h"
#include "cshell/p5_ragdoll.h"
#include "cshell/p5_shots.h"
#include "cshell/p7_rumble.h"
#include "cshell/p8_drop.h"
#include "cshell/p8_holster.h"
#include "cshell/p8_reload.h"
#include "cshell/p8_vr.h"
#include "cshell/p8_sounds.h"

#include <math.h>

extern CGameClientShell* g_pGameClientShell;
extern LTBOOL g_bInfiniteAmmo;

namespace
{
	VarTrack		s_vtOn, s_vtRecoil, s_vtSteady, s_vtFlash;
	int				s_nId = WMGR_INVALID_ID, s_nAmmo, s_nClip;
	bool			s_bLong;
	P8Lies			s_Lies;
	float			s_fFrom;
	bool			s_bPulled;			// the trigger, still
	bool			s_bFires;			// ..and it has fired since
	float			s_fShot, s_fKick;
	float			s_fLoads;			// it is being loaded: seconds yet
	bool			s_bDraws;			// M-P8-28: it was drawn, and not heard yet
	bool			s_bShed;			// M-P8-42: its magazine is out, or its rounds
	bool			s_bOpens;			// ..and it is open
	float			s_fOpens, s_aSwing[12];	// how far, and how that is
	int				s_nSwing = -1;
	bool			s_bAtBelt;
	LTVector		s_vF, s_vU, s_vWasF;	// without the hand's trembling
	bool			s_bSteady;
	LTVector		s_vShownAt, s_vShownR;	// where its handle is drawn, and its right
	HLOCALOBJ		s_hObj;
	HMODELANIM		s_nIdle, s_nFire;
	struct Part { HLOCALOBJ hObj; HMODELSOCKET hSocket; LTVector vScale; bool bSilencer; };
	Part			s_aParts[2];		// a silencer, a scope
	CMuzzleFlashFX	s_Flash;
	float			s_fFlash;

	float Var(VarTrack& vt, float f) { return vt.IsInitted() ? vt.GetFloat() : f; }
	WEAPON* Weapon() { return s_nId == WMGR_INVALID_ID ? LTNULL : g_pWeaponMgr->GetWeapon((uint8)s_nId); }
	CPlayerStats* Stats() { return g_pGameClientShell->GetPlayerStats(); }

	// (LTVector::Cross is the other way about)
	LTVector Across(const LTVector& a, const LTVector& b)
	{
		return LTVector(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
	}

	bool Endless(WEAPON* p) { return g_bInfiniteAmmo || p->bInfiniteAmmo; }

	// what there is of these rounds for this weapon, the other's own left out
	int Has(WEAPON* pWeapon, int nAmmo)
	{
		if (Endless(pWeapon))
			return 1000;
		CWeaponModel* pModel = g_pGameClientShell->GetWeaponModel();
		int n = Stats() ? (int)Stats()->GetAmmoCount((uint8)nAmmo) : 0;
		if (pModel && pModel->GetWeapon() && pModel->GetAmmoId() == nAmmo && !pModel->IsMeleeWeapon())
			n -= pModel->GetAmmoInClip();
		return n > 0 ? n : 0;
	}
	int Full(WEAPON* pWeapon, int nAmmo)
	{
		int n = Has(pWeapon, nAmmo);
		return pWeapon->nShotsPerClip > 0 && n > pWeapon->nShotsPerClip ? pWeapon->nShotsPerClip : n;
	}
	void ItsSound(WEAPON* pWeapon, int n)
	{
		while (n > 0 && !pWeapon->szReloadSounds[n][0])
			n--;
		if (pWeapon->szReloadSounds[n][0])
			g_pClientSoundMgr->PlaySoundLocal(pWeapon->szReloadSounds[n], SOUNDPRIORITY_PLAYER_HIGH);
	}

	HLOCALOBJ Model(const char* pFile, const char* pSkin, const LTVector& vAt, const char* pHands = LTNULL)
	{
		ObjectCreateStruct theStruct;
		INIT_OBJECTCREATESTRUCT(theStruct);
		theStruct.m_ObjectType = OT_MODEL;
		theStruct.m_Flags = FLAG_VISIBLE;
		theStruct.m_Flags2 = FLAG2_DYNAMICDIRLIGHT;
		theStruct.m_Pos = vAt;
		theStruct.m_Rotation.Init();
		SAFE_STRCPY(theStruct.m_Filename, pFile);
		SAFE_STRCPY(theStruct.m_SkinNames[0], pSkin);
		if (pHands)
			SAFE_STRCPY(theStruct.m_SkinNames[1], pHands);
		return g_pLTClient->CreateObject(&theStruct);
	}
	void Remove()
	{
		for (int i = 0; i < 2; i++)
		{
			if (s_aParts[i].hObj)
				g_pLTClient->DeleteObject(s_aParts[i].hObj);
			s_aParts[i].hObj = LTNULL;
		}
		if (s_hObj)
			g_pLTClient->DeleteObject(s_hObj);
		s_hObj = LTNULL;
	}
	// what she has for it of that kind
	MOD* Has(WEAPON* pWeapon, ModType eType)
	{
		MOD* pBest = LTNULL;
		for (int i = 0; i < pWeapon->nNumModTypes; i++)
		{
			MOD* p = g_pWeaponMgr->GetMod((uint8)pWeapon->aModTypes[i]);
			if (p && p->eType == eType && Stats()->HaveMod((uint8)p->nId) && (!pBest || p->nPriority > pBest->nPriority))
				pBest = p;
		}
		return pBest;
	}
	void Create(WEAPON* pWeapon, const LTVector& vAt)
	{
		// M-P8-32: with her hands (CWeaponModel::CreateWeaponModel)
		CCharacterFX* pFX = g_pGameClientShell->GetMoveMgr()->GetCharacterFX();
		s_hObj = Model(pWeapon->szPVModel, pWeapon->szPVSkin, vAt,
			g_pModelButeMgr->GetHandsSkinFilename(pFX ? pFX->GetModelStyle() : eModelStyleDefault));
		if (!s_hObj)
			return;
		s_nIdle = g_pLTClient->GetAnimIndex(s_hObj, "Idle_0");
		s_nFire = g_pLTClient->GetAnimIndex(s_hObj, "Fire");
		if (s_nIdle != INVALID_MODEL_ANIM)
			g_pLTClient->SetModelAnimation(s_hObj, s_nIdle);
		g_pLTClient->SetModelLooping(s_hObj, LTFALSE);
		for (int i = 0; i < 2; i++)
		{
			Part& t = s_aParts[i];
			MOD*  p = Has(pWeapon, i ? SCOPE : SILENCER);
			if (!p || !p->szSocket[0] || !p->szAttachModel[0] || g_pModelLT->GetSocket(s_hObj, p->szSocket, t.hSocket) != LT_OK)
				continue;
			t.hObj = Model(p->szAttachModel, p->szAttachSkin, vAt);
			t.vScale = p->vAttachScale;
			t.bSilencer = i == 0;
		}
	}
	// Its joint is where the hand has it, whatever the animation does with it (as
	// p8_vr.cpp does for the right one: HoldBy)
	void Show(WEAPON* pWeapon, const P8SecondHand& h, const LTVector& vAt, const LTVector& vR, const LTVector& vU, const LTVector& vF)
	{
		if (!s_hObj)
			Create(pWeapon, vAt);
		if (!s_hObj)
			return;
		if (s_nFire != INVALID_MODEL_ANIM && g_pLTClient->GetModelAnimation(s_hObj) == s_nFire && (g_pLTClient->GetModelPlaybackState(s_hObj) & MS_PLAYDONE))
		{
			g_pLTClient->SetModelAnimation(s_hObj, s_nIdle);
			g_pLTClient->SetModelLooping(s_hObj, LTFALSE);
		}
		LTVector   vNone(0.0f, 0.0f, 0.0f), vOne(1.0f, 1.0f, 1.0f), a[3], vJoint;
		LTRotation rRot;
		LTransform tr;
		rRot.Init();
		g_pLTClient->SetObjectPos(s_hObj, &vNone, LTTRUE);
		g_pLTClient->SetObjectRotation(s_hObj, &rRot);
		g_pLTClient->SetObjectScale(s_hObj, &vOne);
		if (g_pModelLT->GetNodeTransform(s_hObj, (HMODELNODE)h.nNode, tr, LTTRUE) != LT_OK)
			return;
		g_pMathLT->GetRotationVectors(tr.m_Rot, a[0], a[1], a[2]);
		vJoint = tr.m_Pos;
		LTVector vZ = Across(h.vX, h.vY), aHeld[3];
		aHeld[0] = a[0] * h.vX.x + a[1] * h.vY.x + a[2] * vZ.x;
		aHeld[1] = a[0] * h.vX.y + a[1] * h.vY.y + a[2] * vZ.y;
		aHeld[2] = a[0] * h.vX.z + a[1] * h.vY.z + a[2] * vZ.z;
		LTVector v = vJoint + a[0] * h.vHandle.x + a[1] * h.vHandle.y + a[2] * h.vHandle.z;
		LTVector vPos = vAt - (vR * aHeld[0].Dot(v) + vU * aHeld[1].Dot(v) + vF * aHeld[2].Dot(v)) * h.fScale;
		LTVector vUp = vR * aHeld[0].y + vU * aHeld[1].y + vF * aHeld[2].y, vAhead = vR * aHeld[0].z + vU * aHeld[1].z + vF * aHeld[2].z;
		LTVector vScale(h.fScale, h.fScale, h.fScale);
		g_pLTClient->AlignRotation(&rRot, &vAhead, &vUp);
		g_pLTClient->SetObjectScale(s_hObj, &vScale);
		g_pLTClient->SetObjectRotation(s_hObj, &rRot);
		// (where it is on it, before it is moved)
		for (int i = 0; i < 2; i++)
		{
			Part& t = s_aParts[i];
			if (!t.hObj || g_pModelLT->GetSocketTransform(s_hObj, t.hSocket, tr, LTTRUE) != LT_OK)
				continue;
			LTVector   vOn = vPos + tr.m_Pos, vSize = t.vScale * h.fScale;
			LTRotation rOn = tr.m_Rot;
			const char* pName = strrchr(pWeapon->szPVModel, '\\');
			if (t.bSilencer && pName && _strnicmp(pName + 1, "Walther_pv", 10) == 0)
			{
				// (P8VR_Silencer)
				LTVector vAhead1 = vF, vUp1 = vU;
				vOn = vAt + (vR * 0.009f + vU * 0.474f + vF * 1.28f) * h.fScale;
				g_pLTClient->AlignRotation(&rOn, &vAhead1, &vUp1);
			}
			g_pLTClient->SetObjectScale(t.hObj, &vSize);
			g_pLTClient->SetObjectRotation(t.hObj, &rOn);
			g_pLTClient->SetObjectPos(t.hObj, &vOn, LTTRUE);
		}
		g_pLTClient->SetObjectPos(s_hObj, &vPos, LTTRUE);
	}

	void Steady(LTVector& vF, LTVector& vU, float fTime)
	{
		float fHow = Var(s_vtSteady, 1.0f);
		if (!s_bSteady || fHow <= 0.0f || fTime <= 0.0f || fTime > 0.2f)
		{
			s_vF = s_vWasF = vF;
			s_vU = vU;
			s_bSteady = true;
			return;
		}
		float fSpeed = (vF - s_vWasF).Mag() / fTime;
		s_vWasF = vF;
		float f = 1.0f - (float)exp(-6.2832f * (3.2f / fHow + fSpeed * 14.0f) * fTime);
		s_vF += (vF - s_vF) * f;
		s_vU += (vU - s_vU) * f;
		s_vF.Norm();
		s_vU -= s_vF * s_vU.Dot(s_vF);
		s_vU.Norm();
		vF = s_vF;
		vU = s_vU;
	}

	// (somebody is no wall: p8_vr.cpp)
	LTBOOL WallFn(HOBJECT hObj, void* pUserData)
	{
		uint32 dwUser = 0;
		if (g_pLTClient->GetObjectUserFlags(hObj, &dwUser) == LT_OK && (dwUser & USRFLG_CHARACTER))
			return LTFALSE;
		return ObjListFilterFn(hObj, pUserData);
	}

	void Shoot(WEAPON* pWeapon, const LTVector& vMuzzle, const LTVector& vHand, LTVector vF, LTVector vU)
	{
		AMMO* pAmmo = g_pWeaponMgr->GetAmmo((uint8)s_nAmmo);
		if (!pAmmo)
			return;

		// not one that was put through a wall
		HOBJECT hFilter[] = { g_pLTClient->GetClientObject(), g_pGameClientShell->GetMoveMgr()->GetObject(), LTNULL };
		IntersectQuery q;
		IntersectInfo  i;
		g_pLTClient->GetObjectPos(g_pGameClientShell->GetCamera(), &q.m_From);
		q.m_To = vMuzzle;
		q.m_Flags = INTERSECT_OBJECTS | IGNORE_NONSOLID;
		q.m_FilterFn = WallFn;
		q.m_pUserData = hFilter;
		LTVector vFrom = vMuzzle;
		if (g_pLTClient->IntersectSegment(&q, &i))
		{
			LTVector vDir = q.m_From - i.m_Point;
			if (vDir.Mag() > 0.1f)
				vDir.Norm();
			vFrom = i.m_Point + vDir * 2.0f;
		}

		if (s_nClip > 0)
			s_nClip--;
		if (!Endless(pWeapon) && Stats())
			Stats()->UpdateAmmo((uint8)s_nId, (uint8)s_nAmmo, Stats()->GetAmmoCount((uint8)s_nAmmo) - 1, LTFALSE, LTFALSE);

		if (pAmmo->eType == VECTOR && !(pAmmo->eInstDamageType == DT_BULLET && P5Shots_Fly()))
			P5Ragdoll_Shot(vFrom, vF, (float)pWeapon->nRange, (float)pAmmo->nInstDamage, P5Shots_Light(s_nId));
		LTVector vHere(0.0f, 0.0f, 0.0f);
		const bool bSilent = Has(pWeapon, SILENCER) != LTNULL;
		PlayWeaponSound(pWeapon, vHere, bSilent ? PSI_SILENCED_FIRE : PSI_FIRE, LTTRUE);
		if (s_hObj && s_nFire != INVALID_MODEL_ANIM)
		{
			g_pLTClient->SetModelAnimation(s_hObj, s_nFire);
			g_pLTClient->SetModelLooping(s_hObj, LTFALSE);
			g_pLTClient->ResetModelAnimation(s_hObj);
		}
		P7Rumble_Hand(P8VR_Hand(0), 0.9f, 60);

	HMESSAGEWRITE hWrite = g_pLTClient->StartMessage(MID_WEAPON_FIRE);
		g_pLTClient->WriteToMessageVector(hWrite, (LTVector*)&vMuzzle);
		g_pLTClient->WriteToMessageVector(hWrite, &vFrom);
		g_pLTClient->WriteToMessageVector(hWrite, &vF);
		g_pLTClient->WriteToMessageByte(hWrite, (uint8)GetRandom(2, 255));
		g_pLTClient->WriteToMessageByte(hWrite, (uint8)s_nId);
		g_pLTClient->WriteToMessageByte(hWrite, (uint8)s_nAmmo);
		g_pLTClient->WriteToMessageByte(hWrite, 2);			// (no other fire: the other hand)
		g_pLTClient->WriteToMessageByte(hWrite, 0);
		g_pLTClient->WriteToMessageDWord(hWrite, (int)(g_pLTClient->GetTime() * 1000.0f));
		g_pLTClient->EndMessage2(hWrite, MESSAGE_NAGGLEFAST);

		s_fKick = s_fKick * 0.6f + Var(s_vtRecoil, 1.0f);
		if (pWeapon->pHHMuzzleFX && !bSilent)
		{
			// (others' are made to be seen from afar)
			static char s_aCopy[sizeof(WEAPON)], s_aFX[sizeof(CMuzzleFX)], s_aParticles[sizeof(CParticleMuzzleFX)];
			memcpy(s_aCopy, pWeapon, sizeof(s_aCopy));
			memcpy(s_aFX, pWeapon->pHHMuzzleFX, sizeof(s_aFX));
			CMuzzleFX* pFX = (CMuzzleFX*)s_aFX;
			((WEAPON*)s_aCopy)->pHHMuzzleFX = pFX;
			if (pFX->pPMuzzleFX)
			{
				memcpy(s_aParticles, pFX->pPMuzzleFX, sizeof(s_aParticles));
				CParticleMuzzleFX* p = (CParticleMuzzleFX*)s_aParticles;
				float f = Var(s_vtFlash, 0.35f);
				p->fLength *= f;
				p->fRadius *= f;
				p->fMaxScale *= f;
				pFX->pPMuzzleFX = p;
			}
			pFX->pScaleFX = LTNULL;
			MUZZLEFLASHCREATESTRUCT mf;
			mf.bPlayerView = LTFALSE;
			mf.pWeapon = (WEAPON*)s_aCopy;
			mf.vPos = vMuzzle;
			g_pLTClient->AlignRotation(&mf.rRot, &vF, &vU);
			s_Flash.Setup(mf);
			s_Flash.Show();
			s_fFlash = pWeapon->pHHMuzzleFX->fDuration > 0.03f ? pWeapon->pHHMuzzleFX->fDuration : 0.03f;
		}
	}
}

void P8Second_Init()
{
	s_vtOn.Init(g_pLTClient, "VRSecondGun", LTNULL, 1.0f);
	s_vtRecoil.Init(g_pLTClient, "VRRecoil", LTNULL, 1.0f);
	s_vtFlash.Init(g_pLTClient, "VRMuzzleFlash", LTNULL, 0.35f);
	s_vtSteady.Init(g_pLTClient, "VRSteady", LTNULL, 1.0f);
}

bool P8Second_Can() { return Var(s_vtOn, 1.0f) != 0.0f && g_pGameClientShell && !g_pGameClientShell->IsMultiplayerGame(); }
bool P8Second_On() { return s_nId != WMGR_INVALID_ID; }
int  P8Second_Id() { return s_nId; }
bool P8Second_Busy() { return s_fLoads > 0.0f || s_bPulled || s_fKick > 0.05f; }
bool P8Second_Long() { return P8Second_On() && s_bLong; }
int  P8Second_Clip() { return s_nClip; }
int  P8Second_Uses(int nAmmoId) { return P8Second_On() && !s_bLong && nAmmoId == s_nAmmo ? s_nClip : 0; }
P8Lies& P8Second_Lies() { return s_Lies; }

bool P8Second_Fires(const WEAPON* pWeapon)
{
	if (!pWeapon || P8Holster_For(pWeapon) == P8H_NONE)
		return false;
	AMMO* pAmmo = g_pWeaponMgr->GetAmmo((uint8)pWeapon->nDefaultAmmoType);
	return pAmmo && (pAmmo->eType == VECTOR || pAmmo->eType == PROJECTILE);
}

void P8Second_Take(int nWeaponId, int nAmmoId, int nClip, bool bLong, const P8Lies& lies, float fFrom)
{
	P8Second_End();
	s_nId = nWeaponId;
	s_nAmmo = nAmmoId;
	s_nClip = nClip;
	s_bLong = bLong;
	s_Lies = lies;
	s_fFrom = fFrom;
	s_bFires = false;
	s_bPulled = true;				// (one that is pulled already does nothing)
	s_fKick = s_fLoads = 0.0f;
	s_bAtBelt = true;
	s_bSteady = false;
}

int P8Second_Draw(int nWeaponId)
{
	WEAPON* pWeapon = g_pWeaponMgr->GetWeapon((uint8)nWeaponId);
	if (!pWeapon)
		return 0;
	int nAmmo = pWeapon->nDefaultAmmoType;
	for (int i = 0; i < pWeapon->nNumAmmoTypes && Has(pWeapon, nAmmo) <= 0; i++)
		nAmmo = pWeapon->aAmmoTypes[i];
	P8Lies lies;
	lies.vAt.Init();
	lies.vF.Init();
	lies.vU.Init();
	P8Second_Take(nWeaponId, nAmmo, 0, false, lies, 0.0f);
	s_nClip = Full(pWeapon, nAmmo);
	P8Drop_Left(true);
	P7Rumble_Hand(P8VR_Hand(0), 0.6f, 40);
	s_bDraws = true;						// (heard when it is known where: P8Second_Update)
	return s_nClip;
}

float P8Second_From(float fTime)
{
	s_fFrom = s_fFrom > fTime * 5.0f ? s_fFrom - fTime * 5.0f : 0.0f;
	return s_fFrom * s_fFrom * (3.0f - 2.0f * s_fFrom);
}

void P8Second_Hide()
{
	Remove();
	s_Flash.Hide();
	s_fFlash = 0.0f;
}

HOBJECT P8Second_Object() { return s_hObj; }
void P8Second_Mirror(LTVector& vAt, LTVector& vR)
{
	vAt = s_vShownAt;
	vR = s_vShownR;
}

void P8Second_End()
{
	P8Second_Hide();
	s_nId = WMGR_INVALID_ID;
	s_bLong = false;
	s_bShed = s_bOpens = false;
	s_fOpens = 0.0f;
	s_nClip = 0;
}

void P8Second_Button(const P8SecondHand& h)
{
	WEAPON* pWeapon = Weapon();
	if (!pWeapon || s_bLong || s_fLoads > 0.0f || P8Reload_Loads(pWeapon) < 0)
		return;
	LTVector vF = h.vF, vU = h.vU;
	const LTVector aAxes[3] = { Across(vU, vF), vU, vF };
	float aRows[12];
	if (P8Reload_Swung(pWeapon, 1.0f, h.vAt, aAxes, h.fScale, aRows) >= 0)
	{
		// a revolver, and what else opens: the button opens it and shuts it again
		s_bOpens = !s_bOpens;
		P8Sound_Play(pWeapon, s_bOpens ? P8S_OPEN : P8S_SHUT, h.vAt);
		P7Rumble_Hand(P8VR_Hand(0), 0.5f, 35);
		if (s_bOpens)
		{
			s_nClip = 0;
			s_bShed = true;
		}
		return;
	}
	if (s_bShed)
		return;
	P8Reload_Shed(pWeapon, h.vAt, aAxes, h.fScale, s_nClip, s_nAmmo);
	if (!P8Sound_Play(pWeapon, P8S_OUT, h.vAt))
		ItsSound(pWeapon, 0);
	P7Rumble_Hand(P8VR_Hand(0), 0.5f, 35);
	s_nClip = 0;			// (they are counted with all the others: none is lost)
	s_bShed = true;
}

int P8Second_Swing(float* pRows)
{
	if (!P8Second_On() || s_nSwing < 0)
		return -1;
	memcpy(pRows, s_aSwing, sizeof(s_aSwing));
	return s_nSwing;
}

int P8Second_Out() { WEAPON* p = s_bShed ? Weapon() : LTNULL; return p ? P8Reload_Loads(p) : -1; }

void P8Second_Fall(const P8SecondHand& h)
{
	if (WEAPON* pWeapon = Weapon())
		P8Drop_Start(pWeapon, h.vAt, h.vR, h.vU, h.vF, h.vVel * 1.2f, h.vTurn, h.fReach, 1);
	P8Drop_Loaded(s_nAmmo, s_nClip);
	P7Rumble_Hand(P8VR_Hand(0), 0.25f, 25);
	P8Second_End();
}

// Before the scene is drawn: where it is now, and what its trigger does
void P8Second_Update(const P8SecondHand& h, bool bPlay)
{
	WEAPON* pWeapon = Weapon();
	if (!pWeapon)
		return;
	if (!Stats() || !Stats()->HaveWeapon((uint8)s_nId))
	{
		P8Second_End();
		return;
	}
	if (!bPlay || !h.bKnown)
	{
		P8Second_Hide();
		s_bPulled = true;
		s_bSteady = false;
		return;
	}

	LTVector vF = h.vF, vU = h.vU, vR;
	Steady(vF, vU, h.fTime);
	vR = Across(vU, vF);
	LTVector vMuzzle = h.vAt + vR * h.vMuzzle.x + vU * h.vMuzzle.y + vF * h.vMuzzle.z;

	if (s_bDraws)							// M-P8-28
		P8Sound_Draw(pWeapon, h.vAt, true);
	s_bDraws = false;

	if (!s_bLong)
	{
		// (the right one took rounds that were counted for this one, or they were lost)
		int nMost = Has(pWeapon, s_nAmmo);
		if (s_nClip > nMost)
			s_nClip = nMost;

		// at the belt it is loaded
		if (s_fLoads > 0.0f)
		{
			s_fLoads -= h.fTime;
			if (s_fLoads <= 0.0f)
			{
				if (!P8Sound_Play(pWeapon, P8S_SEAT, h.vAt))
					ItsSound(pWeapon, 1);
				if (!P8Sound_Play(pWeapon, P8S_SHUT, h.vAt, 1.0f, 230) && s_nClip <= 0)
					P8Sound_Play(pWeapon, P8S_HOME, h.vAt, 1.0f, 230);
				s_nClip = Full(pWeapon, s_nAmmo);
				s_bShed = s_bOpens = false;
				P7Rumble_Hand(P8VR_Hand(0), 0.7f, 50);
			}
		}
		else if (h.bBelt && !s_bAtBelt)
		{
			// (nothing left of these rounds: others it takes)
			if (nMost <= 0)
				for (int i = 0; i < pWeapon->nNumAmmoTypes; i++)
					if (Has(pWeapon, pWeapon->aAmmoTypes[i]) > 0)
					{
						s_nAmmo = pWeapon->aAmmoTypes[i];
						s_nClip = 0;
						break;
					}
			if (s_nClip < Full(pWeapon, s_nAmmo))
			{
				const LTVector aAxes[3] = { vR, vU, vF };
				if (!s_bShed)
					P8Reload_Shed(pWeapon, h.vAt, aAxes, h.fScale, s_nClip, s_nAmmo);		// M-P8-16
				s_fLoads = 0.45f;
				if (P8Sound_Play(pWeapon, P8S_OUT, h.vAt) || P8Sound_Play(pWeapon, P8S_OPEN, h.vAt))
					P8Sound_Play(pWeapon, P8S_TOUCH, h.vAt, 1.0f, 340);
				else
					ItsSound(pWeapon, 0);
				P7Rumble_Hand(P8VR_Hand(0), 0.4f, 30);
			}
		}
		s_bAtBelt = h.bBelt;

		bool bPulled = h.fTrigger > (s_bPulled ? 0.35f : 0.55f);
		float fNow = g_pLTClient->GetTime(), fSince = fNow - s_fShot, fLeast = pWeapon->m_nFireDelay * 0.001f;
		if (fLeast < 0.11f) fLeast = 0.11f;
		if (fLeast > 0.4f)	fLeast = 0.4f;
		// (what has a magazine like that goes on by itself; and loads itself at the belt)
		const bool bAuto = pWeapon->nShotsPerClip >= 20 && s_nClip > 0;
		if (bPulled && (!s_bPulled || (bAuto && s_bFires)) && s_fLoads <= 0.0f && !s_bOpens)
		{
			if (s_nClip <= 0)
			{
				if (pWeapon->szDryFireSound[0])
					g_pClientSoundMgr->PlaySoundLocal(pWeapon->szDryFireSound, SOUNDPRIORITY_PLAYER_HIGH);
				P7Rumble_Hand(P8VR_Hand(0), 0.25f, 20);
			}
			else if (fSince < 0.0f || fSince > fLeast)
			{
				s_fShot = fNow;
				s_bFires = true;
				Shoot(pWeapon, vMuzzle, h.vHand, vF, vU);
			}
			else if (!s_bPulled)
				bPulled = false;			// (too soon: as soon as it can)
		}
		s_bPulled = bPulled;
		s_bFires = s_bFires && bPulled;
	}

	// it kicks, to the eye
	LTVector vAt = h.vAt;
	s_fKick *= (float)exp(-16.0f * h.fTime);
	if (s_fKick > 0.01f)
	{
		float f = DEG2RAD(s_fKick * 3.5f), c = (float)cos(f), s = (float)sin(f);
		vAt -= vF * (s_fKick * 1.2f * h.fCm);
		LTVector v = vF * c + vU * s;
		vU = vU * c - vF * s;
		vF = v;
	}
	Show(pWeapon, h, vAt, vR, vU, vF);
	s_fOpens += s_bOpens ? 7.0f * h.fTime : -7.0f * h.fTime;
	s_fOpens = s_fOpens < 0.0f ? 0.0f : s_fOpens > 1.0f ? 1.0f : s_fOpens;
	{
		const LTVector aNow[3] = { vR, vU, vF };
		s_nSwing = s_fOpens > 0.0f ? P8Reload_Swung(pWeapon, s_fOpens, vAt, aNow, h.fScale, s_aSwing) : -1;
	}
	s_vShownAt = vAt;
	s_vShownR = vR;

	if (s_fFlash > 0.0f)
	{
		LTRotation rRot;
		LTVector   v = vAt + vR * h.vMuzzle.x + vU * h.vMuzzle.y + vF * h.vMuzzle.z;
		s_fFlash -= h.fTime;
		g_pLTClient->AlignRotation(&rRot, &vF, &vU);
		if (s_fFlash > 0.0f)
		{
			s_Flash.SetPos(v, v);
			s_Flash.SetRot(rRot);
		}
		else
			s_Flash.Hide();
	}
}

#endif // NOLF_NATIVE
