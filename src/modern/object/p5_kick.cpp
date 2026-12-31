// ----------------------------------------------------------------------- //
//
// MODULE  : p5_kick.cpp
//
// PURPOSE : Package P5 (MODERN.md), M-P5-27: what the player's kick meets
//           (the client's side is cshell/p5_kick.cpp).
//
//           An enemy goes down (M-P5-43): back a step and over, as a ragdoll
//           for as long as he lies there, and then gets up again from there,
//           in the animations of the sleeping gas's victims.  A fist or a
//           door does that only to one who is staggering already, from two
//           hits within two seconds or a stun; who stands firm stumbles.
//           It hurts little.  He does not go through walls or over edges.
//
// ----------------------------------------------------------------------- //

#include "stdafx.h"

#ifdef NOLF_NATIVE

#include "PlayerObj.h"
#include "AIHuman.h"
#include "CinematicTrigger.h"
#include "AIVolumeMgr.h"
#include "CharacterMgr.h"
#include "CharacterAlignment.h"
#include "ServerUtilities.h"
#include "ServerSoundMgr.h"
#include "object/p5_kick.h"
#include "object/p6_tactical.h"
#include "object/p5_doors.h"
#include "P5Pace.h"
#include "SFXMsgIds.h"

#include <math.h>

extern "C" int plat_RagdollNote(const float* pPos, const float* pPush, const char* pNode);	// native/plat/nolfplat_system.cpp
extern "C" int plat_RagdollWhere(int nDoll, float* pPos);
extern "C" int plat_RagdollLies(int nDoll, float* pLies, int bAsk);

static const LTFLOAT c_fReach  = 100.0f;	// middle to middle; two who touch are 48 apart
static const LTFLOAT c_fAcross = 0.7f;		// cosine: how far to the side
static const LTFLOAT c_fOver   = 45.0f;		// M-P5-53: so far over his head her feet may be
static const LTFLOAT c_fCone   = 130.0f;	// ..and how far she reaches where she looks
static const LTFLOAT c_fWide   = 0.77f;		// cosine: 40 degrees about that
enum { c_nMost = 8 };						// M-P5-49: so many at once

static void Thud(LTVector vPos, LTBOOL bHard)
{
	char* pName = (char*)(bHard ? "Guns\\Snd\\impacts\\hand\\wood\\impact1.wav" : "Guns\\Snd\\impacts\\hand\\gen\\impact1.wav");
	g_pServerSoundMgr->PlaySoundFromPos(vPos, pName, 800.0f, SOUNDPRIORITY_MISC_HIGH);
}

static LTBOOL NoPeople(HOBJECT hObj, void* pUserData)
{
	return hObj != (HOBJECT)pUserData && !IsCharacter(hObj) && !IsCharacterHitBox(hObj);
}

static LTBOOL IsBlocked(HOBJECT hPlayer, const LTVector& vFrom, const LTVector& vTo, IntersectInfo* pInfo)
{
	IntersectQuery query;

	query.m_From = vFrom;
	query.m_To = vTo;
	query.m_Flags = INTERSECT_OBJECTS | IGNORE_NONSOLID;
	query.m_FilterFn = NoPeople;
	query.m_pUserData = hPlayer;
	return g_pLTServer->IntersectSegment(&query, pInfo);
}

// M-P5-53: whether the foot gets to him: in front of her, also when she is in the air
// and a little over him, and anywhere in a cone about where she looks.  How far he is,
// across, and where on him it lands, 0 his feet, 1 the top of his head
static bool Reaches(const LTVector& vPos, LTFLOAT fHalf, const LTVector& vDir, const LTVector& vFlat, HOBJECT hObj, LTVector& vAt, LTFLOAT& fFar, LTFLOAT& fWhere)
{
	LTVector vDims, vWay;
	g_pLTServer->GetObjectPos(hObj, &vAt);
	g_pLTServer->GetObjectDims(hObj, &vDims);
	vWay = vAt - vPos;
	const LTFLOAT fDown = vWay.y;
	vWay.y = 0.0f;
	fFar = vWay.Mag();

	LTFLOAT fAcross = (LTFLOAT)sqrt(vDir.x * vDir.x + vDir.z * vDir.z);
	LTFLOAT fFoot = vPos.y + vDir.y * (fAcross > 0.2f ? fFar / fAcross : fFar * 5.0f);
	if (fFoot > vAt.y + vDims.y) fFoot = vAt.y + vDims.y;
	if (fFoot < vAt.y - vDims.y) fFoot = vAt.y - vDims.y;
	fWhere = vDims.y > 1.0f ? (fFoot - vAt.y + vDims.y) / (2.0f * vDims.y) : 0.5f;

	const LTFLOAT fOver = -fDown - fHalf - vDims.y, fUnder = fDown - vDims.y - fHalf;
	const bool    bFront = fFar <= 1.0f || vWay.Dot(vFlat) >= fFar * c_fAcross;
	if (fabs(fDown) <= 60.0f && fFar < c_fReach && bFront)
		return true;
	if (fOver <= c_fOver && fUnder <= 15.0f && fFar < c_fReach - (fOver > 0.0f ? fOver * 0.6f : 0.0f) && (bFront || (fOver > -12.0f && fFar < 34.0f)))
		return true;
	LTVector v(vWay.x, fFoot - vPos.y, vWay.z);
	const LTFLOAT f = v.Mag();
	return f < c_fCone && v.Dot(vDir) > f * c_fWide;
}

// One whom the foot meets
static void Meet(CPlayerObj* pPlayer, HOBJECT hMet, const LTVector& vDir, bool bHeard, LTFLOAT fWhere)
{
	const LTBOOL  bHead = fWhere > 0.82f;
	const LTFLOAT fHow = bHead ? 1.6f : fWhere < 0.28f ? 0.8f : 1.0f;		// M-P5-53: where it lands
	LTVector vAt;

	g_pLTServer->GetObjectPos(hMet, &vAt);
	if (IsPlayer(hMet))					// M-P6-18: another player
	{
		DamageStruct damage;
		((CCharacter*)g_pLTServer->HandleToObject(hMet))->P5Booted();
		damage.eType = DT_MELEE;
		damage.fDamage = c_fP5KickPlayers * fHow;
		damage.hDamager = pPlayer->m_hObject;
		damage.vDir = vDir;
		damage.DoDamage(pPlayer, hMet);
		if (bHeard)
			Thud(vAt, LTFALSE);
		return;
	}

	CAI* pAI = (CAI*)g_pLTServer->HandleToObject(hMet);
	if (IsKindOf(hMet, "CAIHuman"))
	{
		if (((CAIHuman*)pAI)->Kick(pPlayer, vDir, fHow, bHead) && bHeard)
			Thud(vAt, LTFALSE);
	}
	else if (GetAlignement(pPlayer->GetCharacterClass(), pAI->GetCharacterClass()) == HATE)
	{
		DamageStruct damage;
		damage.eType = DT_UNSPECIFIED;
		damage.fDamage = c_fP5KickDamage * fHow;
		damage.hDamager = pPlayer->m_hObject;
		damage.vDir = vDir;
		damage.DoDamage(pPlayer, hMet);
		if (bHeard)
			Thud(vAt, LTFALSE);
	}
}

void P5Kick_Do(CPlayerObj* pPlayer, LTVector vDir)
{
	LTVector      vPos, vFlat(vDir.x, 0.0f, vDir.z);
	IntersectInfo info;
	HOBJECT       hObj = LTNULL, ahMet[c_nMost];
	LTVector      avWay[c_nMost];
	LTFLOAT       afFar[c_nMost], afWhere[c_nMost], fMag = vDir.Mag();
	int           nMet = 0, i;

	// (a NaN fails too)
	if (!pPlayer || !(fMag > 0.5f && fMag < 2.0f) || pPlayer->IsDead())
		return;
	if (vFlat.Mag() < 0.05f)
	{
		// (straight down, at who is under her: the way she is turned)
		LTRotation rRot;
		LTVector   vUp, vRight;
		g_pLTServer->GetObjectRotation(pPlayer->m_hObject, &rRot);
		g_pLTServer->GetRotationVectors(&rRot, &vUp, &vRight, &vFlat);
		vFlat.y = 0.0f;
		if (vFlat.Mag() < 0.05f)
			return;
	}
	vFlat.Norm();
	vDir *= 1.0f / fMag;
	LTVector vHers;
	g_pLTServer->GetObjectPos(pPlayer->m_hObject, &vPos);
	g_pLTServer->GetObjectDims(pPlayer->m_hObject, &vHers);

	while ((hObj = g_pLTServer->GetNextObject(hObj)) != LTNULL)
	{
		if (hObj == pPlayer->m_hObject || g_pLTServer->GetObjectType(hObj) != OT_MODEL || (!IsKindOf(hObj, "CAI") && !(P6Tac_On() && IsPlayer(hObj) && !((CPlayerObj*)g_pLTServer->HandleToObject(hObj))->IsDead())))
			continue;

		LTVector vAt, vWay;
		LTFLOAT  fFar, fWhere;
		if (!Reaches(vPos, vHers.y, vDir, vFlat, hObj, vAt, fFar, fWhere) || IsBlocked(pPlayer->m_hObject, vPos, vAt, &info))
			continue;
		vWay = vAt - vPos;
		vWay.y = 0.0f;

		// M-P5-49: everybody who is there, the nearest first
		if (nMet == c_nMost && afFar[nMet - 1] <= fFar)
			continue;
		if (nMet < c_nMost)
			nMet++;
		for (i = nMet - 1; i > 0 && afFar[i - 1] > fFar; i--)
		{
			ahMet[i] = ahMet[i - 1];
			avWay[i] = avWay[i - 1];
			afFar[i] = afFar[i - 1];
			afWhere[i] = afWhere[i - 1];
		}
		ahMet[i] = hObj;
		avWay[i] = fFar > 1.0f ? vWay * (1.0f / fFar) : vFlat;
		afFar[i] = fFar;
		afWhere[i] = fWhere;
	}

	for (i = 0; i < nMet; i++)
	{
		// (each goes a little to his own side, and not through the next)
		LTVector vGoes = vFlat * 0.65f + avWay[i] * 0.35f;
		vGoes.Norm();
		Meet(pPlayer, ahMet[i], vGoes, i < 2, afWhere[i]);
	}
	if (nMet)
		return;

	// Nobody there: the wall, or what else is before her.  Glass and crates
	// take it as they do the chop.
	LTVector vFoot = vPos + LTVector(0.0f, 10.0f, 0.0f);
	if (IsBlocked(pPlayer->m_hObject, vFoot, vFoot + vDir * 80.0f, &info))
	{
		Thud(info.m_Point, LTTRUE);
		P5Door_Kick(pPlayer, info.m_hObject, info.m_Point, vDir, LTTRUE);		// M-P5-42
		if (info.m_hObject && !IsMainWorld(info.m_hObject))
		{
			DamageStruct damage;
			damage.eType = DT_MELEE;
			damage.fDamage = 25.0f;
			damage.hDamager = pPlayer->m_hObject;
			damage.vDir = vDir;
			damage.DoDamage(pPlayer, info.m_hObject);
		}
	}
}

// M-P8-26: the joint of his that is nearest to where he was cut
static ModelNode WhereCut(CCharacter* pChar, const LTVector& vAt, bool bThroat)
{
	ModelSkeleton eSkeleton = pChar->GetModelSkeleton();
	ModelNode     eBest = eModelNodeInvalid;
	LTFLOAT       fBest = 1.0e9f;
	int           cNodes = g_pModelButeMgr->GetSkeletonNumNodes(eSkeleton);

	for (int i = 0; i < cNodes; i++)
	{
		const char* pName = g_pModelButeMgr->GetSkeletonNodeName(eSkeleton, (ModelNode)i);
		HMODELNODE  hNode;
		LTransform  tr;
		if (!pName || !pName[0])
			continue;
		if (bThroat)
		{
			if (!_stricmp(pName, "Neck_node"))
				return (ModelNode)i;
			continue;
		}
		if (g_pModelLT->GetNode(pChar->m_hObject, (char*)pName, hNode) != LT_OK || g_pModelLT->GetNodeTransform(pChar->m_hObject, hNode, tr, LTTRUE) != LT_OK)
			continue;
		LTFLOAT f = (tr.m_Pos - vAt).Mag();
		if (f < fBest)
		{
			fBest = f;
			eBest = (ModelNode)i;
		}
	}
	return eBest;
}

// M-P8-04: what a fist or a swung weapon met in the headset's room.  The
// client says where and how hard; whether there is somebody is looked up here.
void P8Punch_Do(CPlayerObj* pPlayer, LTVector vAt, LTVector vHow, uint8 nFlags)
{
	LTVector vPos;
	HOBJECT  hObj = LTNULL, hBest = LTNULL;
	LTFLOAT  fHow = vHow.Mag(), fBest = 30.0f;		// from the box he stands in

	if (!pPlayer || !(fHow > 0.001f && fHow < 1.01f) || pPlayer->IsDead())
		return;
	g_pLTServer->GetObjectPos(pPlayer->m_hObject, &vPos);
	// M-P8-25: 4 a blade, 8 its point, 16 it was thrown
	const bool bBlade = (nFlags & 4) != 0, bStab = (nFlags & 8) != 0, bThrown = bBlade && (nFlags & 16) != 0;
	if (!((vAt - vPos).Mag() < (bThrown ? 3000.0f : 140.0f)))
		return;
	LTVector vDir = vHow * (1.0f / fHow), vFlat(vDir.x, 0.0f, vDir.z);
	if (vFlat.Mag() < 0.1f)
		vFlat = vAt - vPos, vFlat.y = 0.0f;
	if (vFlat.Mag() < 0.01f)
		return;
	vFlat.Norm();

	bool bGun = (nFlags & 1) != 0, bHead = (nFlags & 2) != 0;
	while ((hObj = g_pLTServer->GetNextObject(hObj)) != LTNULL)
	{
		// (M-P6-21: in a tactical game the other players)
		if (hObj == pPlayer->m_hObject || g_pLTServer->GetObjectType(hObj) != OT_MODEL ||
			(!IsKindOf(hObj, "CAI") && !(P6Tac_On() && IsPlayer(hObj) && !((CPlayerObj*)g_pLTServer->HandleToObject(hObj))->IsDead())))
			continue;

		LTVector v, vDims;
		g_pLTServer->GetObjectPos(hObj, &v);
		g_pLTServer->GetObjectDims(hObj, &vDims);
		v -= vAt;
		if (fabs(v.y) > vDims.y + 20.0f)
			continue;
		v.y = 0.0f;
		LTFLOAT f = v.Mag() - vDims.x;
		if (f < fBest)
		{
			fBest = f;
			hBest = hObj;
		}
	}

		if (hBest)
	{
		// most have 25 hit points: a good punch takes four, one to the head
		// more; who does not know she is there has his guard down
		CAI*    pAI = (CAI*)g_pLTServer->HandleToObject(hBest);
		LTFLOAT fDamage = (bGun ? 2.5f : 1.2f) + (bGun ? 5.5f : 3.6f) * fHow;
		if (bHead)
			fDamage *= 1.6f;
		if (bBlade)
			// two stabs, or one to the head or neck; some cuts more; and one for him who
			// does not know that she is there
			fDamage = (bThrown ? 15.0f + 11.0f * fHow : bStab ? 12.0f + 12.0f * fHow : 5.0f + 8.0f * fHow);
		// M-P8-26: and where: 1 head, 2 throat, 3 chest, 4 belly, 5 arm, 6 leg
		const int nWhere = nFlags >> 5;
		if (bBlade)
		{
			static const LTFLOAT s_aHow[8] = { 1.0f, 5.0f, 8.0f, 1.45f, 1.0f, 0.5f, 0.65f, 1.0f };
			fDamage *= s_aHow[nWhere];
			if (nWhere == 2 && fDamage < 100.0f)
				fDamage = 100.0f;
			((CCharacter*)pAI)->SetModelNodeLastHit(WhereCut((CCharacter*)pAI, vAt, nWhere == 2));
			((CCharacter*)pAI)->P8SetCut(nWhere == 2 ? 2 : 1);
		}
		else if (IsPlayer(hBest))
			((CCharacter*)pAI)->SetModelNodeLastHit(eModelNodeInvalid);
		if (IsPlayer(hBest))
		{
			DamageStruct damage;
			damage.eType = DT_MELEE;
			damage.fDamage = fDamage * (bBlade ? 2.5f : 4.0f);		// (they have 100)
			damage.hDamager = pPlayer->m_hObject;
			damage.vDir = vFlat;
			damage.DoDamage(pPlayer, hBest);
			if (!((CPlayerObj*)pAI)->IsDead())
				((CCharacter*)pAI)->P8SetCut(0);
			Thud(vAt, LTFALSE);
			return;
		}
		if (IsKindOf(hBest, "CAIHuman"))
		{
			if (bBlade)
			{
				if (!((CAIHuman*)pAI)->IsAlert())
					fDamage *= bStab ? 4.0f : 2.5f;
				if (((CAIHuman*)pAI)->Blow(pPlayer, vFlat, fDamage, bStab ? 0.01f : 0.15f, bStab || fHow > 0.5f, LTFALSE))
					g_pServerSoundMgr->PlaySoundFromPos(vAt, (char*)(GetRandom(0, 1) ? "Guns\\Snd\\impacts\\flesh\\impact1.wav" : "Guns\\Snd\\impacts\\flesh\\impact2.wav"), nWhere == 2 ? 200.0f : 500.0f, SOUNDPRIORITY_MISC_HIGH);
				if (!pAI->IsDead())
					pAI->P8SetCut(0);
				return;
			}
			if (!((CAIHuman*)pAI)->IsAlert())
				fDamage *= bHead && fHow > 0.45f ? 8.0f : 2.5f;
			if (((CAIHuman*)pAI)->Blow(pPlayer, vFlat, fDamage, 0.25f + 0.45f * fHow, fHow > 0.3f, fHow > 0.55f) &&
				g_pGameServerShell->GetGameType() != SINGLE)		// (M-P8-38: alone, her own side has it heard)
				Thud(vAt, LTFALSE);
		}
		else if (GetAlignement(pPlayer->GetCharacterClass(), pAI->GetCharacterClass()) == HATE)
		{
			DamageStruct damage;
			damage.eType = DT_UNSPECIFIED;
			damage.fDamage = fDamage;
			damage.hDamager = pPlayer->m_hObject;
			damage.vDir = vFlat;
			damage.DoDamage(pPlayer, hBest);
			Thud(vAt, LTFALSE);
		}
		return;
	}

	// a window, a crate
	IntersectInfo info;
	if (IsBlocked(pPlayer->m_hObject, vAt - vDir * 16.0f, vAt + vDir * 14.0f, &info))
	{
		if (!bBlade)
		{
			Thud(info.m_Point, LTTRUE);
			P5Door_Kick(pPlayer, info.m_hObject, info.m_Point, vDir, LTFALSE);	// M-P5-42
		}
		if (info.m_hObject && !IsMainWorld(info.m_hObject))
		{
			DamageStruct damage;
			damage.eType = DT_MELEE;
			damage.fDamage = 25.0f;
			damage.hDamager = pPlayer->m_hObject;
			damage.vDir = vDir;
			damage.DoDamage(pPlayer, info.m_hObject);
		}
	}
}

// ----------------------------------------------------------------------- //
//	The one who is kicked

static LTBOOL s_bAtHead;		// M-P5-53: he does not fold over a foot that comes there

LTBOOL CAIHuman::Kick(CPlayerObj* pPlayer, const LTVector& vDir, LTFLOAT fHow, LTBOOL bHead)
{
	s_bAtHead = bHead;
	return Blow(pPlayer, vDir, c_fP5KickDamage * fHow, 1.0f, LTTRUE, 2);		// (2: he need not stagger first)
}

// M-P8-27: who talks to another, or plays a part in something the level has going on, was
// out of reach of hands and feet, though not of bullets.  Now that is over, as it is when
// he is shot at; but for what has a camera of its own: that is a scene of the story
LTBOOL CAIHuman::P8Interrupt()
{
	if (!IsControlledByCinematicTrigger())
		return LTTRUE;
	CinematicTrigger* pScene = IsKindOf(m_hCinematicTrigger, "CinematicTrigger") ? (CinematicTrigger*)g_pLTServer->HandleToObject(m_hCinematicTrigger) : LTNULL;
	if (pScene && pScene->HasCamera())
		return LTFALSE;
	StopCinematicTrigger();
	KillDialogueSound();
	return LTTRUE;
}

LTBOOL CAIHuman::Blow(CPlayerObj* pPlayer, const LTVector& vDir, LTFLOAT fDamage, LTFLOAT fPush, LTBOOL bStumbles, LTBOOL bFalls)
{
	CAIHumanState::AIHumanStateType eState;

	if (!m_pHumanState || !GetAnimationContext() || m_damage.IsDead() || !m_damage.GetCanDamage() ||
		GetAlignement(pPlayer->GetCharacterClass(), GetCharacterClass()) != HATE || !P8Interrupt())
		return LTFALSE;

	// (M-P8-38: who is on his way for help is hurt as others are, but goes on)
	const LTBOOL bGoesOn = m_pHumanState->DelayChangeState();
	LTBOOL bStaggered = WasStaggered();
	eState = m_pHumanState->GetType();
	if (bFalls == 2)					// M-P5-49: (Kick)
		P5Booted();

	DamageStruct damage;
	damage.eType = DT_UNSPECIFIED;
	damage.fDamage = fDamage;
	damage.hDamager = pPlayer->m_hObject;
	damage.vDir = vDir;
	m_bKicking = LTTRUE;
	damage.DoDamage(pPlayer, m_hObject);
	m_bKicking = LTFALSE;

	// Who lies there stays there; and there are those who do not stumble:
	// the two with fights of their own, and whoever flies, drives or dives
	if (m_damage.IsDead() || !m_pHumanState || bGoesOn || IsScuba() || IsParatrooper())
		return LTTRUE;
	switch (eState)
	{
		case CAIHumanState::eStateUnconscious :
		case CAIHumanState::eStateParaDive :
		case CAIHumanState::eStateParaShoot :
		case CAIHumanState::eStateParaDie :
		case CAIHumanState::eStateParaEscape :
		case CAIHumanState::eStateHeliAttack :
		case CAIHumanState::eStateScotBox :
		case CAIHumanState::eStateScotWin :
		case CAIHumanState::eStateIngeSing :
			return LTTRUE;
	}
	if (m_damage.IsCantDamageType(DT_STUN))
		return LTTRUE;

	Target(pPlayer->m_hObject);
	m_vKick = vDir * (bStaggered && bFalls != 2 ? c_fP5KickSpeed * 0.7f : c_fP5KickSpeed) * fPush;
	LTBOOL bGut = bFalls == 2;
	bFalls = bGut || (bFalls && bStaggered);
	// (one who stumbles already goes on with that)
	if (!bFalls && (!bStumbles || eState == CAIHumanState::eStateStunned))
	{
		m_afHurt[0] = m_afHurt[1];
		m_afHurt[1] = g_pLTServer->GetTime();
		return LTTRUE;
	}
	m_afHurt[0] = m_afHurt[1] = -100.0f;

	if (bFalls)
	{
		SetState(CAIHumanState::eStateUnconscious);
		m_bP5Gut = bGut && !s_bAtHead;
		if (m_pHumanState)
			((CAIHumanStateUnconscious*)m_pHumanState)->SetKicked(HitFromFront(vDir));
		m_bP5Gut = LTFALSE;
	}
	else
	{
		SetState(CAIHumanState::eStateStunned);
		if (m_pHumanState)
			((CAIHumanStateStunned*)m_pHumanState)->SetKicked(c_fP5KickStumble);
	}
	return LTTRUE;
}

// He is off his balance: hit twice within a short time, or stunned.
LTBOOL CAIHuman::WasStaggered()
{
	return (m_pHumanState && m_pHumanState->GetType() == CAIHumanState::eStateStunned) ||
		g_pLTServer->GetTime() - m_afHurt[0] < c_fP5KickHits;
}

// A bullet has hit him.  What comes at the same moment, as shot does, is one.
void CAIHuman::Hurt(const DamageStruct& damage)
{
	LTFLOAT fNow = g_pLTServer->GetTime();

	if (m_bKicking || damage.fDamage <= 0.0f || !damage.hDamager || !IsPlayer(damage.hDamager) || fNow - m_afHurt[1] < 0.03f)
		return;
	m_afHurt[0] = m_afHurt[1];
	m_afHurt[1] = fNow;
}

LTBOOL CAIHuman::IsKickedDown()
{
	return m_pHumanState && m_pHumanState->GetType() == CAIHumanState::eStateUnconscious &&
		((CAIHumanStateUnconscious*)m_pHumanState)->IsKicked();
}

// M-P5-43: he is a ragdoll from here on, if the client has them (cshell/
// p5_ragdoll.cpp).  Here the fall goes on as an animation, for one that has not
void CAIHuman::P5Down()
{
	if (g_pGameServerShell->GetGameType() != SINGLE)
		return;
	m_nP5Doll = plat_RagdollNote(&m_vPos.x, &m_vKick.x, "@down");
	P5Tell(m_nP5Doll);
}

void CAIHuman::P5Tell(int nDoll)
{
	HMESSAGEWRITE hMessage = g_pLTServer->StartMessage(LTNULL, MID_SFX_MESSAGE);
	g_pLTServer->WriteToMessageByte(hMessage, SFX_CHARACTER_ID);
	g_pLTServer->WriteToMessageObject(hMessage, m_hObject);
	g_pLTServer->WriteToMessageByte(hMessage, CFX_DOWN_MSG);
	g_pLTServer->WriteToMessageDWord(hMessage, (uint32)nDoll);
	// (M-P5-49: up is not used, and says that it was her foot, in the stomach)
	LTVector vPush(m_vKick.x, m_bP5Gut ? 1.0f : 0.0f, m_vKick.z);
	g_pLTServer->WriteToMessageVector(hMessage, &vPush);
	g_pLTServer->EndMessage2(hMessage, MESSAGE_GUARANTEED);
}

// ..and gets up: turned so that the animation begins as he lies.  False: he was
// none
LTBOOL CAIHuman::P5Up(LTBOOL* pbBack)
{
	LTFLOAT aLies[3];
	int     nDoll = m_nP5Doll;

	if (nDoll)
		P5Settle();
	m_nP5Doll = 0;
	if (!nDoll)
		return LTFALSE;
	LTBOOL bLay = plat_RagdollLies(nDoll, aLies, 1);
	m_vKick.Init();
	P5Tell(0);
	if (!bLay || (aLies[0] == 0.0f && aLies[1] == 0.0f))
		return LTFALSE;

	// on his back his head is behind him, on his face before him
	*pbBack = aLies[2] > 0.0f;
	LTVector   vUp(0.0f, 1.0f, 0.0f), vDir(aLies[0], 0.0f, aLies[1]);
	LTRotation rRot;
	if (*pbBack)
		vDir *= -1.0f;
	g_pLTServer->AlignRotation(&rRot, &vDir, &vUp);
	g_pLTServer->SetObjectRotation(m_hObject, &rRot);
	return LTTRUE;
}

// The original's animations for this take their time: they run faster for so
// many seconds, here and, since each side counts for itself, on the client.
void CAIHuman::PlayKicked(const char* pAni, LTFLOAT fPace, LTFLOAT fTime, LTBOOL bStay)
{
	GetAnimationContext()->SetSpecial(pAni);
	if (bStay)
		GetAnimationContext()->LingerSpecial();
	else
		GetAnimationContext()->PlaySpecial();
	m_fPace = fPace;
	m_fPaceEnds = g_pLTServer->GetTime() + fTime;

	HMESSAGEWRITE hMessage = g_pLTServer->StartMessage(LTNULL, MID_SFX_MESSAGE);
	g_pLTServer->WriteToMessageByte(hMessage, SFX_CHARACTER_ID);
	g_pLTServer->WriteToMessageObject(hMessage, m_hObject);
	g_pLTServer->WriteToMessageByte(hMessage, CFX_PACE_MSG);
	g_pLTServer->WriteToMessageFloat(hMessage, fPace);
	g_pLTServer->WriteToMessageFloat(hMessage, fTime);
	g_pLTServer->EndMessage2(hMessage, MESSAGE_GUARANTEED);
}

// M-P8-20: carried, thrown, or fallen off something: on the floor under the
// ragdoll he gets up.  A long fall hurts him as it would her
void CAIHuman::P5Settle()
{
	LTVector      vDoll;
	IntersectInfo info;

	if (plat_RagdollWhere(m_nP5Doll, &vDoll.x) <= 0)
		return;
	LTVector v = vDoll - m_vPos;
	LTFLOAT  fDown = -v.y - m_vDims.y;		// (below where he would stand)
	v.y = 0.0f;
	if (v.Mag() < 50.0f && fabs(fDown) < 30.0f)
		return;
	if (!IsBlocked(m_hObject, vDoll + LTVector(0.0f, 12.0f, 0.0f), vDoll - LTVector(0.0f, 120.0f, 0.0f), &info))
		return;
	LTVector vTo = info.m_Point + LTVector(0.0f, m_vDims.y + 1.0f, 0.0f);
	LTFLOAT  fFell = m_vPos.y - vTo.y;
	g_pLTServer->TeleportObject(m_hObject, &vTo);
	g_pLTServer->GetObjectPos(m_hObject, &m_vPos);
	if (fFell > 260.0f)
	{
		HOBJECT      hPlayer = LTNULL;
		DamageStruct damage;
		while ((hPlayer = g_pLTServer->GetNextObject(hPlayer)) != LTNULL && !IsPlayer(hPlayer)) {}
		damage.eType = DT_UNSPECIFIED;
		damage.fDamage = (fFell - 200.0f) * 0.12f;
		damage.hDamager = hPlayer ? hPlayer : m_hObject;
		damage.vDir = LTVector(0.0f, -1.0f, 0.0f);
		m_bKicking = LTTRUE;
		damage.DoDamage(this, m_hObject);
		m_bKicking = LTFALSE;
	}
}

// Back he goes, while there is floor, and room that he knows his way about in.
void CAIHuman::UpdateKick()
{
	LTFLOAT fTime = g_pLTServer->GetFrameTime(), fSpeed = m_vKick.Mag();
	IntersectInfo info;

	if (g_pLTServer->GetTime() < m_fPaceEnds)
		P5Kick_Hurry(m_hObject, m_fPace, fTime);

	// M-P5-43: where the ragdoll goes he goes, as far as he may
	LTVector vDoll;
	int      nDoll = m_nP5Doll ? plat_RagdollWhere(m_nP5Doll, &vDoll.x) : 0;
	if (nDoll == 1 || nDoll == 2)
	{
		// (it lies somewhere that he did not get to)
		if (nDoll == 2 && !m_bP8Limp)
		{
			P5Settle();
			if (m_damage.IsDead())
				return;
		}
		vDoll -= m_vPos;
		vDoll.y = 0.0f;
		LTFLOAT fFar = vDoll.Mag();
		if (fFar < 1.0f || fTime < 0.0001f)
			return;
		m_vKick = vDoll * ((fFar / fTime > 500.0f ? 500.0f : fFar / fTime) / fFar);
		fSpeed = m_vKick.Mag();
	}
	if (fSpeed < 1.0f)
		return;

	LTFLOAT  fLess = nDoll == 1 || nDoll == 2 ? fSpeed : fSpeed - c_fP5KickSlow * fTime;
	LTVector vTo = m_vPos + m_vKick * fTime, vWay = m_vKick * (1.0f / fSpeed);

	if (fLess < 1.0f || m_damage.IsDead())
	{
		m_vKick.Init();
		return;
	}
	m_vKick *= fLess / fSpeed;

	// a wall behind him, or a drop under where he would stand
	LTVector vEdge = vTo + vWay * (GetRadius() * 0.7f);
	if (IsBlocked(m_hObject, m_vPos, vTo + vWay * GetRadius(), &info) ||
		!IsBlocked(m_hObject, vEdge, vEdge - LTVector(0.0f, m_vDims.y + 24.0f, 0.0f), &info) ||
		(!m_bP8Limp && HasLastVolume() && !GetLastVolume()->Inside2dLoose(vTo, GetRadius()) &&
			!g_pAIVolumeMgr->FindContainingVolume(vTo, m_vDims.y * 2.0f)))
	{
		m_vKick.Init();
		return;
	}
	if (fabs(info.m_Point.y + m_vDims.y - vTo.y) < 24.0f)
		vTo.y = info.m_Point.y + m_vDims.y;
	Move(vTo);
}

#endif // NOLF_NATIVE
