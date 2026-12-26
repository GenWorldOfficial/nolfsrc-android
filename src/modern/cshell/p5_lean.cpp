// ----------------------------------------------------------------------- //
//
// MODULE  : p5_lean.cpp
//
// PURPOSE : Package P5 (MODERN.md), M-P5-20: leaning around corners, after
//           Rainbow Six Siege's.
//
//           LeanLeft and LeanRight slide the view sideways (LeanDistance
//           units, falling a little, as a head does) and tilt it
//           (LeanAngle degrees) in LeanTime seconds.  Pressing one again
//           stands up straight, pressing the other goes over to that side;
//           with LeanToggle 0 it lasts while the button is held.
//
//           - Standing or crouched, aiming, shooting and reloading are as
//             ever.  Shots leave from the leaned view, since the game takes
//             them from the camera.
//           - The view stops short of what is beside it (Clear): next to a
//             wall there is no leaning into it.
//           - One moves at a walk.  Running straight ahead for a moment
//             ends it, as sprinting does in Siege, and so do jumping,
//             ladders, water, vehicles, dying and scenes.
//           - The server is told how far the head is out (CP_LEAN), so that
//             enemies see and hit what shows, and that only
//             (object/p5_lean.cpp).
//
//           Single player only: other players' games would show nothing of
//           it.  Modern build only (NOLFSRC_MODERN).
//
// ----------------------------------------------------------------------- //

#include "stdafx.h"
#include "GameClientShell.h"
#include "InterfaceMgr.h"
#include "VehicleMgr.h"
#include "ClientUtilities.h"
#include "CommandIDs.h"
#include "SharedMovement.h"
#include "MsgIDs.h"
#include "VarTrack.h"
#include "cshell/p5_lean.h"
#include "cshell/p5_third.h"
#include "cshell/p5_stance.h"
#include "cshell/p6_tactical.h"

#include <math.h>

extern CGameClientShell*	g_pGameClientShell;

namespace
{
	VarTrack	s_vtDistance;
	VarTrack	s_vtAngle;
	VarTrack	s_vtTime;
	VarTrack	s_vtToggle;

	const float	c_fDrop			= 0.2f;		// how far the head falls, of the way it goes sideways
	const float	c_fMargin		= 12.0f;	// between the view and a wall
	const float	c_fRunEnds		= 0.4f;		// seconds of running ahead
	const float	c_fSendEvery	= 0.05f;	// seconds, to the server
	const float	c_fSendMoved	= 2.0f;		// units

	int			s_nWant;		// -1 left, 1 right, 0 upright
	float		s_fLean;		// where it is on the way there, -1..1
	float		s_fClear = 1;	// how much of the way is free of walls, 0..1
	float		s_fNow;			// what the view has now, -1..1
	float		s_fRunning;		// seconds
	float		s_fFrameTime;
	LTVector	s_vOffset;		// from the upright view
	LTVector	s_vSent;		// the server's
	float		s_fSince;		// seconds since it was sent

	float ReadVar(VarTrack& vt, float fDefault, float fMin, float fMax)
	{
		float f = vt.IsInitted() ? vt.GetFloat() : fDefault;

		return f < fMin ? fMin : f > fMax ? fMax : f;
	}

	float Distance()	{ return ReadVar(s_vtDistance, 32.0f, 0.0f, 48.0f); }

	bool Allowed()
	{
		CMoveMgr* pMove;

		if (!g_pGameClientShell || !g_pInterfaceMgr)
			return false;

#ifdef NOLF_NATIVE
		if (!P6Tac_Moves())		// M-P6-18
			return false;
#else
		if (g_pGameClientShell->GetGameType() != SINGLE)
			return false;
#endif
		if (!g_pGameClientShell->IsPlayerInWorld() ||
			g_pGameClientShell->IsPlayerDead() || g_pGameClientShell->IsSpectatorMode() ||
			g_pGameClientShell->IsUsingExternalCamera())
			return false;
#ifdef NOLF_NATIVE
		if (P5Stance_Low())		// M-P5-36
			return false;
		if (!g_pGameClientShell->IsFirstPerson() && !P5Third_On())		// M-P5-34
			return false;
#else
		if (!g_pGameClientShell->IsFirstPerson())
			return false;
#endif

		pMove = g_pGameClientShell->GetMoveMgr();

		return pMove && pMove->GetObject() && !pMove->IsFreeMovement() && !pMove->IsBodyInLiquid() &&
			!pMove->IsBodyOnLadder() && !pMove->IsZipCordOn() &&
			!(pMove->GetVehicleMgr() && pMove->GetVehicleMgr()->IsVehiclePhysics());
	}

	// How much of the way from vPos by vWay is free, 0..1, with a margin
	// kept at its end.  A few lines beside each other, since what is drawn
	// near the view is wider than a point: the head, and the gun before it.
	float Clear(const LTVector& vPos, const LTVector& vWay, const LTVector& vForward)
	{
		HOBJECT hFilter[] = { g_pLTClient->GetClientObject(), g_pGameClientShell->GetMoveMgr()->GetObject(), LTNULL };
		float   fLen = vWay.Mag(), fFree = 1.0f;
		int     i;

		if (fLen < 0.1f)
			return 1.0f;

		for (i = 0; i < 5; i++)
		{
			LTVector vFrom = vPos;
			IntersectQuery query;
			IntersectInfo info;

			if (i == 1) vFrom += vForward * 8.0f;
			if (i == 2) vFrom -= vForward * 6.0f;
			if (i == 3) vFrom.y += 5.0f;
			if (i == 4) vFrom.y -= 12.0f;

			query.m_From       = vFrom;
			query.m_To         = vFrom + vWay * ((fLen + c_fMargin) / fLen);
			query.m_Flags      = INTERSECT_OBJECTS | IGNORE_NONSOLID;
			query.m_FilterFn   = ObjListFilterFn;
			query.m_pUserData  = hFilter;

			if (g_pLTClient->IntersectSegment(&query, &info))
			{
				LTVector vHit = info.m_Point - vFrom;
				float    f = (vHit.Mag() - c_fMargin) / fLen;

				if (f < fFree)
					fFree = f < 0.0f ? 0.0f : f;
			}
		}

		return fFree;
	}

	// The server hears of it only when it has changed.
	void Send()
	{
		LTVector vDiff = s_vOffset - s_vSent;
		bool     bUpright = s_vOffset.MagSqr() < 0.01f;

		s_fSince += s_fFrameTime;

		if (bUpright ? s_vSent.MagSqr() < 0.01f : (vDiff.MagSqr() < c_fSendMoved * c_fSendMoved || s_fSince < c_fSendEvery))
			return;

		if (bUpright)
			s_vOffset.Init();

		HMESSAGEWRITE hMessage = g_pLTClient->StartMessage(MID_PLAYER_CLIENTMSG);
		g_pLTClient->WriteToMessageByte(hMessage, CP_LEAN);
		g_pLTClient->WriteToMessageVector(hMessage, &s_vOffset);
		g_pLTClient->EndMessage(hMessage);

		s_vSent  = s_vOffset;
		s_fSince = 0.0f;
	}
}

void P5Lean_Init()
{
	char szCmd[128];

	s_vtDistance.Init(g_pLTClient, "LeanDistance", LTNULL, 32.0f);
	s_vtAngle.Init(g_pLTClient, "LeanAngle", LTNULL, 15.0f);
	s_vtTime.Init(g_pLTClient, "LeanTime", LTNULL, 0.2f);
	s_vtToggle.Init(g_pLTClient, "LeanToggle", LTNULL, 1.0f);

	// (as P5_OnEngineInitialized has it for ToggleZoom)
	sprintf(szCmd, "AddAction %s %d", CommandName(COMMAND_ID_LEAN_LEFT), COMMAND_ID_LEAN_LEFT);
	g_pLTClient->RunConsoleString(szCmd);
	sprintf(szCmd, "AddAction %s %d", CommandName(COMMAND_ID_LEAN_RIGHT), COMMAND_ID_LEAN_RIGHT);
	g_pLTClient->RunConsoleString(szCmd);
}

void P5Lean_Reset()
{
	s_nWant = 0;
	s_fLean = s_fNow = s_fRunning = s_fSince = 0.0f;
	s_fClear = 1.0f;
	s_vOffset.Init();
	s_vSent.Init();
}

void P5Lean_Command(int nCommand, bool bOn)
{
	int nSide = nCommand == COMMAND_ID_LEAN_LEFT ? -1 : 1;

	if (ReadVar(s_vtToggle, 1.0f, 0.0f, 1.0f) != 0.0f)
	{
		if (bOn)
			s_nWant = s_nWant == nSide || !Allowed() ? 0 : nSide;
	}
	else if (bOn)
	{
		s_nWant = Allowed() ? nSide : 0;
	}
	else if (s_nWant == nSide)
	{
		// the other one may be held still
		s_nWant = g_pLTClient->IsCommandOn(nSide < 0 ? COMMAND_ID_LEAN_RIGHT : COMMAND_ID_LEAN_LEFT) ? -nSide : 0;
	}

	s_fRunning = 0.0f;
}

void P5Lean_Update(float fFrameTime)
{
	s_fFrameTime = fFrameTime;

	if (Allowed())
		return;

	// Upright at once: the view is another camera's, or somebody's who swims,
	// climbs, drives or is dead.
	s_nWant = 0;
	s_fLean = s_fNow = 0.0f;
	s_vOffset.Init();

	if (s_vSent.MagSqr() > 0.0f)
	{
		if (g_pGameClientShell && g_pGameClientShell->IsPlayerInWorld())
			Send();
		else
			s_vSent.Init();
	}
}

void P5Lean_MoveFlags(uint32* pdwFlags)
{
	const uint32 dwWays = BC_CFLG_FORWARD | BC_CFLG_REVERSE | BC_CFLG_STRAFE_LEFT | BC_CFLG_STRAFE_RIGHT;

	if (!s_nWant)
		return;

	if (*pdwFlags & BC_CFLG_JUMP)
	{
		s_nWant = 0;
		return;
	}

	if ((*pdwFlags & dwWays) == BC_CFLG_FORWARD && (*pdwFlags & BC_CFLG_RUN) && !(*pdwFlags & BC_CFLG_DUCK))
	{
		s_fRunning += s_fFrameTime;

		if (s_fRunning > c_fRunEnds)
		{
			s_nWant = 0;
			return;
		}
	}
	else
	{
		s_fRunning = 0.0f;
	}

	*pdwFlags &= ~BC_CFLG_RUN;
}

void P5Lean_AdjustCamera(LTVector& vPos)
{
	float fStep = s_fFrameTime / ReadVar(s_vtTime, 0.2f, 0.01f, 2.0f);
	float fGoal = (float)s_nWant, fWay, fSide, fDistance = Distance();
	LTRotation rRot;
	LTVector vUp, vRight, vForward, vWay;

	// at an even pace, eased at both ends
	if (s_fLean < fGoal)
		s_fLean = s_fLean + fStep < fGoal ? s_fLean + fStep : fGoal;
	else if (s_fLean > fGoal)
		s_fLean = s_fLean - fStep > fGoal ? s_fLean - fStep : fGoal;

	if (s_fLean == 0.0f)
	{
		s_fNow = 0.0f;
		s_fClear = 1.0f;
		s_vOffset.Init();
		Send();
		return;
	}

	fSide = s_fLean < 0.0f ? -1.0f : 1.0f;
	fWay  = s_fLean * fSide;
	fWay  = fWay * fWay * (3.0f - 2.0f * fWay);

	g_pLTClient->SetupEuler(&rRot, 0.0f, g_pGameClientShell->GetYaw(), 0.0f);
	g_pLTClient->GetRotationVectors(&rRot, &vUp, &vRight, &vForward);

	vWay    = vRight * (fSide * fDistance);
	vWay.y -= fDistance * c_fDrop;

	// Back from a wall at once, out again as it goes away in its own time.
	float fClear = Clear(vPos, vWay, vForward);
	if (fClear < s_fClear || (s_fNow != 0.0f && s_fNow * fSide < 0.0f))
		s_fClear = fClear;
	else
		s_fClear = s_fClear + fStep < fClear ? s_fClear + fStep : fClear;

	if (fWay > s_fClear)
		fWay = s_fClear;

	s_fNow    = fWay * fSide;
	s_vOffset = vRight * (s_fNow * fDistance);
	s_vOffset.y -= fWay * fWay * fDistance * c_fDrop;

	vPos += s_vOffset;
	Send();
}

float P5Lean_Amount() { return s_fNow; }

float P5Lean_Roll()
{
	// (positive: the head to its left)
	return -s_fNow * DEG2RAD(ReadVar(s_vtAngle, 15.0f, 0.0f, 45.0f));
}
