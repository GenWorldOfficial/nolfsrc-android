// ----------------------------------------------------------------------- //
//
// MODULE  : p5_kick.cpp
//
// PURPOSE : Package P5 (MODERN.md), M-P5-27: a kick, with any weapon in hand.
//
//           Reload kicks when there is nothing to reload, until the Kick
//           action has a button of its own.  The server finds what is in
//           front of the foot (object/p5_kick.cpp): who stands firm stumbles
//           back, who is staggering already goes down and gets up again.
//           Bodies are the client's ragdolls, and are shoved from here.
//
//           Single player and the native port only (NOLF_NATIVE).
//
// ----------------------------------------------------------------------- //

#include "stdafx.h"
#include "cshell/p5_kick.h"
#include "cshell/p5_stance.h"
#include "cshell/p6_tactical.h"

#ifdef NOLF_NATIVE

#include "GameClientShell.h"
#include "InterfaceMgr.h"
#include "ClientUtilities.h"
#include "CommandIDs.h"
#include "MsgIDs.h"
#include "VehicleMgr.h"
#include "VarTrack.h"
#include "ClientSoundMgr.h"
#include "cshell/p5_ragdoll.h"
#include "cshell/p8_fist.h"
#include "cshell/p7_rumble.h"
#include "cshell/p5_third.h"

extern CGameClientShell*	g_pGameClientShell;

namespace
{
	VarTrack	s_vtKick;
	VarTrack	s_vtTime;

	const float	c_fView = 0.32f;		// seconds the view moves
	const float	c_fLands = 0.11f;		// and until the foot is there
	float		s_fLast = -100.0f;		// when the last one was, game time
	bool		s_bOut;					// it is on its way

	bool Allowed()
	{
		if (!g_pGameClientShell || !g_pInterfaceMgr || !P6Tac_Moves() ||
			!g_pGameClientShell->IsPlayerInWorld() || g_pGameClientShell->IsPlayerDead() ||
			g_pGameClientShell->IsUsingExternalCamera() || g_pInterfaceMgr->GetGameState() != GS_PLAYING)
			return false;

		CMoveMgr* pMove = g_pGameClientShell->GetMoveMgr();
		return pMove && !P5Stance_Low() && pMove->GetObject() && !pMove->IsFreeMovement() && !pMove->IsBodyInLiquid() &&
			!pMove->IsBodyOnLadder() && !pMove->IsZipCordOn() &&
			!(pMove->GetVehicleMgr() && pMove->GetVehicleMgr()->IsVehiclePhysics());
	}

	// whether Kick has a button of its own, on anything
	bool HasButton()
	{
		static const int s_aDevices[] = { DEVICETYPE_KEYBOARD, DEVICETYPE_MOUSE, DEVICETYPE_JOYSTICK };
		const char* pName = CommandName(COMMAND_ID_KICK);
		bool bHas = false;

		for (int i = 0; i < 3; i++)
		{
			DeviceBinding* pFirst = g_pLTClient->GetDeviceBindings(s_aDevices[i]);
			for (DeviceBinding* p = pFirst; p; p = p->pNext)
				for (GameAction* pAction = p->pActionHead; pAction; pAction = pAction->pNext)
					if (!_stricmp(pAction->strActionName, pName))
						bHas = true;
			if (pFirst)
				g_pLTClient->FreeDeviceBindings(pFirst);
		}
		return bHas;
	}

	// 0 to 1 and back: quickly out, slower home
	float View()
	{
		float f = (g_pLTClient->GetTime() - s_fLast) / c_fView;

		if (f <= 0.0f || f >= 1.0f)
			return 0.0f;
		return f < 0.3f ? f / 0.3f : (1.0f - f) / 0.7f;
	}
}

void P5Kick_Init()
{
	char szCmd[128];

	s_vtKick.Init(g_pLTClient, "ReloadKicks", LTNULL, 1.0f);
	s_vtTime.Init(g_pLTClient, "KickTime", LTNULL, 0.8f);
	sprintf(szCmd, "AddAction %s %d", CommandName(COMMAND_ID_KICK), COMMAND_ID_KICK);
	g_pLTClient->RunConsoleString(szCmd);
}

void P5Kick_Command()
{
	float fNow = g_pLTClient->GetTime();
	float fTime = s_vtTime.IsInitted() ? s_vtTime.GetFloat() : 0.8f;

	if (fTime < 0.3f) fTime = 0.3f;
	if (!Allowed() || (fNow >= s_fLast && fNow - s_fLast < fTime))
		return;
	s_fLast = fNow;
	s_bOut = true;
	g_pClientSoundMgr->PlaySoundLocal("Guns\\Snd\\Karatechop\\fire.wav", SOUNDPRIORITY_PLAYER_HIGH, 0, 80, 0.8f);
	if (P5Third_On())
		P5Third_Kick();		// M-P5-34
	else
		P5Leg_Start();
}

// What is before the foot, for how it feels (the server finds it for itself)
static LTBOOL NotHer(HOBJECT hObj, void* pUserData)
{
	return hObj != g_pLTClient->GetClientObject() && hObj != (HOBJECT)pUserData;
}

static bool Meets(const LTVector& vFrom, const LTVector& vDir)
{
	IntersectQuery query;
	IntersectInfo  info;

	query.m_From = vFrom;
	query.m_To = vFrom + vDir * 90.0f;
	query.m_Flags = INTERSECT_OBJECTS | IGNORE_NONSOLID;
	query.m_FilterFn = NotHer;
	query.m_pUserData = g_pGameClientShell->GetMoveMgr()->GetObject();
	return g_pLTClient->IntersectSegment(&query, &info) != LTFALSE;
}

// The foot is there: what it meets is what is there now
static void Land()
{
	LTRotation rRot;
	LTVector   vUp, vRight, vForward, vPos = P5Third_On() ? P5Third_Eye() : g_pGameClientShell->GetPlayerCamera()->GetPos();

	g_pLTClient->SetupEuler(&rRot, g_pGameClientShell->GetPitch(), g_pGameClientShell->GetYaw(), 0.0f);
	g_pLTClient->GetRotationVectors(&rRot, &vUp, &vRight, &vForward);

	HMESSAGEWRITE hMessage = g_pLTClient->StartMessage(MID_PLAYER_CLIENTMSG);
	g_pLTClient->WriteToMessageByte(hMessage, CP_KICK);
	g_pLTClient->WriteToMessageVector(hMessage, &vForward);
	g_pLTClient->EndMessage(hMessage);

	// M-P8-38: a foot leaves a bruise too
	P8Met    met;
	LTVector vFoot = vPos - LTVector(0.0f, 30.0f, 0.0f);
	bool     bMet = false;
	// (M-P5-53: from the air also at who is under it)
	for (int i = 0; i < 6 && !bMet; i++)
	{
		LTVector vTo = vForward - LTVector(0.0f, 0.28f * i, 0.0f);
		vTo.Norm();
		bMet = P8Fist_Meets(vFoot, vFoot + vTo * (i ? 105.0f : 85.0f), 9.0f, &met);
		if (bMet)
			P5Body_Struck(met.hObj, LTNULL, met.vAt, vTo, 1.0f, false, met.bHead, false);
	}

	bool bBody = P5Ragdoll_Kick(vPos, vForward);
	P7Rumble_Kick(bBody || bMet || Meets(vPos, vForward));		// M-P7-16
}

void P5Kick_Update()
{
	float fSince = g_pLTClient->GetTime() - s_fLast;

	if (!Allowed())
	{
		// (a menu only holds it up)
		if (!g_pInterfaceMgr || g_pInterfaceMgr->GetGameState() == GS_PLAYING)
			P5Kick_Reset();
		return;
	}
	if (s_bOut && fSince >= c_fLands)
	{
		s_bOut = false;
		Land();
	}
	P5Leg_Update();
}

void P5Kick_Reset()
{
	s_bOut = false;
	P5Leg_End();
}

void P5Kick_Reload()
{
	if ((!s_vtKick.IsInitted() || s_vtKick.GetFloat() != 0.0f) && !HasButton())
		P5Kick_Command();
}

// she leans back from it
float P5Kick_Pitch() { return -DEG2RAD(2.6f) * View(); }
float P5Kick_Roll()  { return DEG2RAD(1.4f) * View(); }

#endif // NOLF_NATIVE
