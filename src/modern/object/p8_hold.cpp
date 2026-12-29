// ----------------------------------------------------------------------- //
//
// MODULE  : p8_hold.cpp
//
// PURPOSE : Package P8 (MODERN.md), M-P8-07: those whom the player takes hold
//           of (the client's side is cshell/p8_hold.cpp).
//
//           By the wrist or the weapon anybody hostile can be held, unless he
//           lies, flies, dives or has a part to play; by the leg only who does
//           not know that she is there.  He does not fight meanwhile.  Pulled
//           over, he falls and gets up as one who was kicked (p5_kick.cpp).
//
//           M-P8-20: taken hold of anywhere he goes limp at once: a ragdoll
//           that hangs in her hand for as long as she likes, and gets up a
//           moment after it is out of it.
//
// ----------------------------------------------------------------------- //

#include "stdafx.h"

#ifdef NOLF_NATIVE

#include "PlayerObj.h"
#include "Camera.h"
#include "AIHuman.h"
#include "CharacterAlignment.h"
#include "ServerUtilities.h"
#include "ServerSoundMgr.h"
#include "MsgIDs.h"
#include "SFXMsgIds.h"
#include "object/p5_kick.h"
#include "object/p8_hold.h"

#include <math.h>

static const LTFLOAT c_fHoldAlert	= 3.0f;		// seconds until he tears himself loose
static const LTFLOAT c_fHoldUnaware	= 4.5f;		// ..and one who is taken by surprise
static const LTFLOAT c_fSurprise	= 0.6f;		// one who has seen her only since then is taken by surprise
static const LTFLOAT c_fHoldAgain	= 1.5f;		// so long he looks out for her hands then
static const LTFLOAT c_fFirm		= 0.25f;	// how hard one must be pulled who stands firm
static const LTFLOAT c_fDownArm		= 1.2f;		// seconds on the ground
static const LTFLOAT c_fDownLeg		= 2.5f;
static const LTFLOAT c_fDownLimp	= 1.3f;		// ..since she let go of him
static const LTFLOAT c_fHurtArm		= 2.0f;		// (most have 25 hit points)
static const LTFLOAT c_fHurtLeg		= 4.0f;

static void TellLoose(HOBJECT hObj)
{
	HMESSAGEWRITE hMessage = g_pLTServer->StartMessage(LTNULL, MID_SFX_MESSAGE);
	g_pLTServer->WriteToMessageByte(hMessage, SFX_CHARACTER_ID);
	g_pLTServer->WriteToMessageObject(hMessage, hObj);
	g_pLTServer->WriteToMessageByte(hMessage, CFX_LOOSE_MSG);
	g_pLTServer->EndMessage2(hMessage, MESSAGE_GUARANTEED);
}

void P8Hold_Do(CPlayerObj* pPlayer, uint8 nWhat, HOBJECT hObj, LTVector vPull)
{
	LTVector vPos, vAt;
	LTFLOAT  fHow = vPull.Mag();
	uint8    nDo = nWhat & CPG_DO;

	if (!pPlayer || !hObj || !IsKindOf(hObj, "CAI"))
		return;
	CAIHuman* pAI = IsKindOf(hObj, "CAIHuman") ? (CAIHuman*)g_pLTServer->HandleToObject(hObj) : LTNULL;
	g_pLTServer->GetObjectPos(pPlayer->m_hObject, &vPos);
	g_pLTServer->GetObjectPos(hObj, &vAt);

	// (a NaN fails too)
	bool bOk = pAI && !pPlayer->IsDead() && (vAt - vPos).Mag() < 200.0f && fHow < 1.01f;
	const bool bLimp = (nWhat & CPG_LIMP) != 0;
	nWhat &= ~(CPG_DO | CPG_LIMP);
	if (nDo == CPG_LET)
	{
		if (bOk)
			pAI->P8Let();
		return;
	}
	if (nDo == CPG_TAKE)
		bOk = bOk && (bLimp ? pAI->P8Limp(pPlayer) : pAI->P8Take(pPlayer, nWhat == CPG_LEG));
	else
	{
		if (bOk && fHow > 0.001f)
			pAI->P8Pull(pPlayer, nWhat == CPG_LEG, vPull * (1.0f / fHow), fHow);
		return;
	}
	if (!bOk)
		TellLoose(hObj);
}

// M-P8-20: she has him, wherever she took hold of him
LTBOOL CAIHuman::P8Limp(CPlayerObj* pPlayer)
{
	if (!m_pHumanState || !GetAnimationContext() || m_damage.IsDead() || !m_damage.GetCanDamage() ||
		IsScuba() || IsParatrooper() || m_damage.IsCantDamageType(DT_STUN) ||
		GetAlignement(pPlayer->GetCharacterClass(), GetCharacterClass()) != HATE)
		return LTFALSE;

	switch (m_pHumanState->GetType())
	{
		case CAIHumanState::eStateUnconscious :
			// (kicked over, or in her other hand; one who sleeps, or is just getting up, not)
			if (!((CAIHumanStateUnconscious*)m_pHumanState)->Lies() || !m_nP5Doll)
				return LTFALSE;
			m_nP8Holds = m_bP8Limp ? m_nP8Holds + 1 : 1;
			m_bP8Limp = LTTRUE;
			return LTTRUE;
		case CAIHumanState::eStateParaDive :
		case CAIHumanState::eStateParaShoot :
		case CAIHumanState::eStateParaDie :
		case CAIHumanState::eStateParaEscape :
		case CAIHumanState::eStateHeliAttack :
		case CAIHumanState::eStateScotBox :
		case CAIHumanState::eStateScotWin :
		case CAIHumanState::eStateIngeSing :
			return LTFALSE;
	}
	if (m_pHumanState->DelayChangeState())
		return LTFALSE;

	if (!P8Interrupt())
		return LTFALSE;
	Target(pPlayer->m_hObject);
	m_afHurt[0] = m_afHurt[1] = -100.0f;
	m_vKick.Init();
	SetState(CAIHumanState::eStateUnconscious);
	if (!m_pHumanState)
		return LTFALSE;
	((CAIHumanStateUnconscious*)m_pHumanState)->SetKicked(LTTRUE, c_fDownLimp);
	m_nP8Holds = 1;
	m_bP8Limp = LTTRUE;
	return LTTRUE;
}

LTBOOL CAIHuman::P8Take(CPlayerObj* pPlayer, LTBOOL bLeg)
{
	if (!m_pHumanState || !GetAnimationContext() || m_damage.IsDead() || !m_damage.GetCanDamage() ||
		m_pHumanState->DelayChangeState() || IsScuba() || IsParatrooper() ||
		m_damage.IsCantDamageType(DT_STUN) ||
		GetAlignement(pPlayer->GetCharacterClass(), GetCharacterClass()) != HATE)
		return LTFALSE;

	// (the other hand has him already)
	if (m_nP8Holds > 0)
	{
		if (bLeg && !m_bP8Unaware)
			return LTFALSE;
		m_nP8Holds++;
		return LTTRUE;
	}

	LTBOOL bUnaware = !IsAlert() || g_pLTServer->GetTime() - m_fP8Knows < c_fSurprise;
	switch (m_pHumanState->GetType())
	{
		case CAIHumanState::eStateStunned :		// (he stumbles: he knows)
			bUnaware = LTFALSE;
			break;
		case CAIHumanState::eStateUnconscious :
		case CAIHumanState::eStateParaDive :
		case CAIHumanState::eStateParaShoot :
		case CAIHumanState::eStateParaDie :
		case CAIHumanState::eStateParaEscape :
		case CAIHumanState::eStateHeliAttack :
		case CAIHumanState::eStateScotBox :
		case CAIHumanState::eStateScotWin :
		case CAIHumanState::eStateIngeSing :
			return LTFALSE;
	}
	if (!bUnaware && (bLeg || g_pLTServer->GetTime() < m_fP8Wary))
		return LTFALSE;

	if (!P8Interrupt())
		return LTFALSE;
	m_bP8Unaware = bUnaware;
	m_nP8Holds = 1;
	Target(pPlayer->m_hObject);
	SetState(CAIHumanState::eStateStunned);
	if (m_pHumanState)
		((CAIHumanStateStunned*)m_pHumanState)->SetHeld(bUnaware ? c_fHoldUnaware : c_fHoldAlert);
	return LTTRUE;
}

void CAIHuman::P8Let()
{
	if (m_nP8Holds <= 0 || --m_nP8Holds > 0)
		return;
	m_bP8Limp = LTFALSE;
	if (m_pHumanState && m_pHumanState->GetType() == CAIHumanState::eStateStunned)
		((CAIHumanStateStunned*)m_pHumanState)->SetHeld(0.3f);
}

void CAIHuman::P8Pull(CPlayerObj* pPlayer, LTBOOL bLeg, const LTVector& vDir, LTFLOAT fHow)
{
	if (m_nP8Holds <= 0 || !m_pHumanState || m_damage.IsDead() || m_pHumanState->GetType() != CAIHumanState::eStateStunned ||
		m_pHumanState->DelayChangeState())
		return;
	// both hands, or his guard down: less will do
	if (!m_bP8Unaware && !bLeg && fHow < (m_nP8Holds > 1 ? c_fFirm * 0.4f : c_fFirm))
		return;

	LTVector vFlat(vDir.x, 0.0f, vDir.z), vPos;
	if (vFlat.Mag() < 0.2f)
	{
		// straight down, or up by the leg: towards her
		g_pLTServer->GetObjectPos(pPlayer->m_hObject, &vPos);
		vFlat = vPos - m_vPos;
		vFlat.y = 0.0f;
	}
	if (vFlat.Mag() < 0.01f)
		return;
	vFlat.Norm();

	DamageStruct damage;
	damage.eType = DT_UNSPECIFIED;
	damage.fDamage = bLeg ? c_fHurtLeg : c_fHurtArm;
	damage.hDamager = pPlayer->m_hObject;
	damage.vDir = vFlat;
	m_bKicking = LTTRUE;
	damage.DoDamage(pPlayer, m_hObject);
	m_bKicking = LTFALSE;
	if (m_damage.IsDead() || !m_pHumanState)
		return;

	Target(pPlayer->m_hObject);
	m_afHurt[0] = m_afHurt[1] = -100.0f;
	// By the arm he falls the way he is pulled; a leg that is pulled away
	// from under him lets him fall the other way
	LTBOOL bBack = HitFromFront(bLeg ? vFlat * -1.0f : vFlat);
	m_vKick = vFlat * (bLeg ? 55.0f : 85.0f + 45.0f * fHow);
	SetState(CAIHumanState::eStateUnconscious);
	if (m_pHumanState)
		((CAIHumanStateUnconscious*)m_pHumanState)->SetKicked(bBack, bLeg ? c_fDownLeg : c_fDownArm);
	g_pServerSoundMgr->PlaySoundFromPos(m_vPos, "Guns\\Snd\\impacts\\hand\\gen\\impact1.wav", 800.0f, SOUNDPRIORITY_MISC_HIGH);
}

// Whatever ended it: her hand is told
void CAIHuman::P8Update()
{
	if (!IsAlert() && m_pHumanState && m_pHumanState->GetType() != CAIHumanState::eStateStunned &&
		m_pHumanState->GetType() != CAIHumanState::eStateUnconscious)
		m_fP8Knows = g_pLTServer->GetTime();
	if (m_nP8Holds > 0 && m_bP8Limp && !m_damage.IsDead() && IsKickedDown() && ((CAIHumanStateUnconscious*)m_pHumanState)->Lies())
	{
		((CAIHumanStateUnconscious*)m_pHumanState)->Stay(c_fDownLimp);
		return;
	}
	if (m_nP8Holds <= 0 || (!m_bP8Limp && !m_damage.IsDead() && m_pHumanState && m_pHumanState->GetType() == CAIHumanState::eStateStunned))
		return;
	m_nP8Holds = 0;
	m_bP8Limp = LTFALSE;
	m_fP8Wary = g_pLTServer->GetTime() + c_fHoldAgain;
	if (!m_damage.IsDead())
		TellLoose(m_hObject);
}

// M-P8-12: what the left hand points at (cshell/p8_take.cpp) is hers: a weapon
// or ammunition as if she had walked over it, the rest as if she had used it
void P8Take_Do(CPlayerObj* pPlayer, HOBJECT hObj)
{
	LTVector vPos, vAt;
	if (!pPlayer || !hObj || pPlayer->IsDead() || Camera::IsActive())
		return;
	g_pLTServer->GetObjectPos(pPlayer->m_hObject, &vPos);
	g_pLTServer->GetObjectPos(hObj, &vAt);
	if ((vAt - vPos).Mag() > 600.0f || !(g_pLTServer->GetObjectFlags(hObj) & FLAG_VISIBLE))
		return;

	if (IsKindOf(hObj, "PickupItem"))
	{
		// (one that is not to be touched is not to be had)
		BaseClass* pItem = (BaseClass*)g_pLTServer->HandleToObject(hObj);
		if (pItem && (g_pLTServer->GetObjectFlags(hObj) & FLAG_TOUCH_NOTIFY))
			pItem->EngineMessageFn(MID_TOUCHNOTIFY, pPlayer->m_hObject, 0.0f);
	}
	else if (g_pLTServer->GetObjectUserFlags(hObj) & USRFLG_CAN_ACTIVATE)
		SendTriggerMsgToObject(pPlayer, hObj, LTFALSE, "ACTIVATE");
}

#endif // NOLF_NATIVE
