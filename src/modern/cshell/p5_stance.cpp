// ----------------------------------------------------------------------- //
//
// MODULE  : p5_stance.cpp
//
// PURPOSE : Package P5 (MODERN.md), M-P5-36: lower than crouching.
//
//           Prone: Duck twice quickly, or the Prone control.  She lies on the
//           ground and crawls; she is as low as she looks, for walls (what
//           is as high as a table is crawled under), for shots and for who
//           looks for her.  Duck again to crouch, Jump or Prone to stand;
//           not where there is no room for it.
//
//           Slide: Duck at a run.  Feet first, a little faster than the run,
//           and then crouched, or up again if Duck was let go.
//
//           Dive: Duck in the air of a jump at a run, or the Prone control at
//           a run.  Head first, whichever way she runs, and prone where she
//           lands.
//
//           Down there she lies one way, whichever way she looks (M-P5-37):
//           on her belly, a side or her back, as what she looks at is before
//           her head, beside her or past her feet.  Crawling turns her.
//
//           The server is asked for the crouching animations meanwhile, and
//           told how low she is (plat_Stance).  What is seen of her is posed
//           in p5_third.cpp.
//
//           The native port only (NOLF_NATIVE), and single player.
//
// ----------------------------------------------------------------------- //

#include "stdafx.h"
#include "cshell/p8_vr.h"
#include "cshell/p5_stance.h"

#ifdef NOLF_NATIVE

#include "GameClientShell.h"
#include "InterfaceMgr.h"
#include "ClientUtilities.h"
#include "CommandIDs.h"
#include "SharedMovement.h"
#include "VehicleMgr.h"
#include "VarTrack.h"
#include "cshell/p5_gameplay.h"
#include "cshell/p7_rumble.h"
#include "cshell/p6_tactical.h"

extern CGameClientShell* g_pGameClientShell;

// native/plat/nolfplat_system.cpp: half her height, for the server; 0: as ever
extern "C" void plat_Stance(float fDims);

namespace
{
	const float c_fLow      = 14.0f;		// half her height, lying
	const float c_fCrouch   = 31.5f;		// ..and crouching: the animations'
	const float c_fSlides   = 0.85f;		// seconds
	const float c_fSkids    = 0.35f;		// ..on her belly after a dive
	const DWORD c_dwTwice   = 320;			// milliseconds between two presses that are one
	const DWORD c_dwTwicePulled = 520;		// ..and in a headset, where it is a stick
	const float c_fAtARun   = 190.0f;		// units a second

	VarTrack s_vtOn, s_vtSlide, s_vtDive, s_vtCrawl;

	P5Stance s_eIs;
	float    s_fSince;						// seconds of it
	DWORD    s_dwPressed;					// Duck, the last time
	bool     s_bPressed;
	bool     s_bThenProne;					// the slide ends lying
	bool     s_bEatJump;					// Jump got her up, and is still held
	bool     s_bLook;						// a level begins: is there room to stand?
	bool     s_bLanded;
	bool     s_bStay;						// ..and lies as she fell, until the player lets go of where he went
	LTVector s_vWay;						// of the slide or the dive
	float    s_fFast;
	float    s_fHeld;						// seconds it has got nowhere
	LTVector s_vWas;

	float    s_fEye = 90.0f;				// her eyes, from the ground
	bool     s_bEye;						// they are ours
	float    s_fBack;						// seconds since they are to go back
	float    s_fEyeTime;
	float    s_aShare[P5ST_DIVE + 1];
	float    s_fCrawl;
	float    s_fHead;						// from her feet to her head: an angle in the world

	float Var(VarTrack& vt, float f) { return vt.IsInitted() ? vt.GetFloat() : f; }
	float Near(float f, float fTo, float fRate, float fTime) { return fTo + (f - fTo) * (float)exp(-fRate * fTime); }

	CMoveMgr* Mover() { return g_pGameClientShell ? g_pGameClientShell->GetMoveMgr() : LTNULL; }

	bool Allowed()
	{
		CMoveMgr* pMove = Mover();

		return Var(s_vtOn, 1.0f) != 0.0f && pMove && pMove->GetObject() && P6Tac_Moves() &&
			g_pGameClientShell->IsPlayerInWorld() && !g_pGameClientShell->IsPlayerDead() &&
			!g_pGameClientShell->IsSpectatorMode() && !g_pGameClientShell->IsUsingExternalCamera() &&
			!pMove->IsFreeMovement() && !pMove->IsBodyInLiquid() && !pMove->IsBodyOnLadder() && !pMove->IsZipCordOn() &&
			!(pMove->GetVehicleMgr() && pMove->GetVehicleMgr()->IsVehiclePhysics());
	}

	LTBOOL WorldOnly(HOBJECT hObj, void*)
	{
		uint32 nType = g_pLTClient->GetObjectType(hObj);
		return nType != OT_MODEL && nType != OT_CONTAINER && nType != OT_SPRITE;
	}

	// The ground she is on, as the box that moves has it.
	float Floor()
	{
		LTVector vPos, vDims;
		g_pLTClient->GetObjectPos(Mover()->GetObject(), &vPos);
		g_pLTClient->Physics()->GetObjectDims(Mover()->GetObject(), &vDims);
		return vPos.y - vDims.y;
	}

	bool Free(const LTVector& vFrom, const LTVector& vTo)
	{
		ClientIntersectQuery query;
		ClientIntersectInfo  info;

		query.m_From     = vFrom;
		query.m_To       = vTo;
		query.m_Flags    = INTERSECT_OBJECTS | IGNORE_NONSOLID;
		query.m_FilterFn = WorldOnly;
		return !g_pLTClient->IntersectSegment(&query, &info);
	}

	// Whether there is room over vPos for somebody 2 * fDims high.
	bool Room(const LTVector& vPos, float fDims)
	{
		float fFloor = Floor();

		for (int i = 0; i < 9; i++)
		{
			LTVector vFrom(vPos.x + (i % 3 - 1) * 23.0f, fFloor + 12.0f, vPos.z + (i / 3 - 1) * 23.0f), vTo = vFrom;
			vTo.y = fFloor + fDims * 2.0f + 1.0f;
			if (!Free(vFrom, vTo))
				return false;
		}
		return true;
	}

	float Turn(float a)
	{
		while (a > MATH_PI)	 a -= MATH_CIRCLE;
		while (a < -MATH_PI) a += MATH_CIRCLE;
		return a;
	}

	void Be(P5Stance e)
	{
		if (s_eIs == P5ST_NONE && e != P5ST_NONE)
			s_fHead = g_pGameClientShell->GetYaw();
		if (e != s_eIs)
			s_fSince = 0.0f;
		s_eIs = e;
		if (e != P5ST_SLIDE)
			s_bThenProne = false;
		s_fHeld = 0.0f;
		plat_Stance(P5Stance_Dims());
	}

	// Up, to a crouch or on her feet: as Duck has it. Or not, for want of room.
	// (Just under the edge of something, she backs out from there.)
	bool Rise()
	{
		LTVector vPos;
		HOBJECT  hObj = Mover()->GetObject();
		float    fBack = g_pGameClientShell->GetYaw() + MATH_PI;

		g_pLTClient->GetObjectPos(hObj, &vPos);
		if (Room(vPos, c_fCrouch))
		{
			Be(P5ST_NONE);
			return true;
		}
		for (int nFar = 1; nFar <= 3; nFar++)
			for (int i = 0; i < 8; i++)
			{
				float    f = fBack + (i + 1) / 2 * (i & 1 ? 1.0f : -1.0f) * MATH_PI / 4;
				LTVector vWay((float)sin(f), 0, (float)cos(f)), vTo = vPos + vWay * (nFar * 11.0f);

				if (Free(vPos, vTo + vWay * 24.0f) && Room(vTo, c_fCrouch))
				{
					g_pLTClient->Physics()->MoveObject(hObj, &vTo, 0);
					Be(P5ST_NONE);
					return true;
				}
			}
		Be(P5ST_PRONE);
		return false;
	}

	// How she goes along the ground, if at a run; and if bAhead the way she looks.
	bool Running(LTVector* pWay, float* pFast, bool bAhead)
	{
		LTVector v = Mover()->GetVelocity();
		float    fYaw = g_pGameClientShell->GetYaw(), f;

		v.y = 0.0f;
		f = v.Mag();
		if (f < c_fAtARun)
			return false;
		*pWay = v * (1.0f / f);
		*pFast = f;
		return !bAhead || pWay->x * (float)sin(fYaw) + pWay->z * (float)cos(fYaw) > 0.35f;
	}

	void Lie()
	{
		Be(P5ST_PRONE);
		P5_ResetCrouchToggle();				// (Duck is to crouch from here)
	}

	bool Dive()
	{
		CMoveMgr* pMove = Mover();

		if (Var(s_vtDive, 1.0f) == 0.0f || !Running(&s_vWay, &s_fFast, false))
			return false;
		bool bGround = pMove->P5HasGround() != LTFALSE;
		Be(P5ST_DIVE);
		s_fHead = (float)atan2(s_vWay.x, s_vWay.z);
		s_bLanded = false;
		s_fFast = (s_fFast < 300.0f ? 300.0f : s_fFast) * 1.12f;
		if (s_fFast > 360.0f)
			s_fFast = 360.0f;
		pMove->P5Launch(bGround ? 0.55f : 0.22f);
		P5_ResetCrouchToggle();
		return true;
	}

	bool Slide()
	{
		if (Var(s_vtSlide, 1.0f) == 0.0f || !Mover()->P5HasGround() || !Running(&s_vWay, &s_fFast, true))
			return false;
		Be(P5ST_SLIDE);
		s_fHead = (float)atan2(-s_vWay.x, -s_vWay.z);		// (feet first)
		s_fFast = (s_fFast < 280.0f ? 280.0f : s_fFast) * 1.25f;
		if (s_fFast > 370.0f)
			s_fFast = 370.0f;
		g_pClientSoundMgr->PlaySoundLocal("Chars\\Snd\\jump2.wav", SOUNDPRIORITY_PLAYER_HIGH, 0, 60, 0.8f);
		return true;
	}

	void Press()			// Duck, however it is set to work
	{
		DWORD dwNow = GetTickCount();
		bool  bTwice = s_bPressed && dwNow - s_dwPressed < (P8VR_On() ? c_dwTwicePulled : c_dwTwice);

		s_dwPressed = dwNow;
		s_bPressed = !bTwice;

		switch (s_eIs)
		{
			case P5ST_PRONE:
				Rise();
				s_bPressed = false;
				break;
			case P5ST_SLIDE:
				if (bTwice)
				{
					s_bThenProne = true;
					P5_ResetCrouchToggle();
				}
				break;
			case P5ST_DIVE:
				break;
			default:
				if (bTwice)
				{
					if (Mover()->P5HasGround())
						Lie();
				}
				else if (!Mover()->P5HasGround())
					Dive();
				else
					Slide();
				break;
		}
	}
}

void P5Stance_Init()
{
	char szCmd[128];

	s_vtOn.Init(g_pLTClient, "Prone", LTNULL, 1.0f);
	s_vtSlide.Init(g_pLTClient, "Slide", LTNULL, 1.0f);
	s_vtDive.Init(g_pLTClient, "Dive", LTNULL, 1.0f);
	s_vtCrawl.Init(g_pLTClient, "CrawlSpeed", LTNULL, 1.0f);
	sprintf(szCmd, "AddAction %s %d", CommandName(COMMAND_ID_PRONE), COMMAND_ID_PRONE);
	g_pLTClient->RunConsoleString(szCmd);
}

void P5Stance_Reset()
{
	s_eIs = P5ST_NONE;
	s_fSince = s_fHeld = s_fBack = 0.0f;
	s_bPressed = s_bThenProne = s_bEatJump = s_bEye = s_bStay = false;
	s_bLook = true;
	for (int i = 0; i <= P5ST_DIVE; i++)
		s_aShare[i] = 0.0f;
	plat_Stance(0.0f);
}

P5Stance P5Stance_Is()	{ return s_eIs; }
bool     P5Stance_Low()	{ return s_eIs != P5ST_NONE; }
float    P5Stance_Dims() { return s_eIs == P5ST_NONE ? 0.0f : c_fLow; }
float    P5Stance_Crawl() { return s_fCrawl; }
float    P5Stance_Head() { return s_fHead; }

float P5Stance_Share(P5Stance e)
{
	float f = s_aShare[e];
	return f * f * (3.0f - 2.0f * f);
}

bool P5Stance_Command(int nCommand, bool bOn)
{
	bool bAllowed = Allowed();

	if (nCommand == COMMAND_ID_DUCK)
	{
		if (bAllowed && (bOn || P5_IsCrouchToggle()))
			Press();
		return false;						// (it is Duck all the same)
	}
	if (!bOn || !bAllowed)
		return false;

	if (nCommand == COMMAND_ID_JUMP)
	{
		if (s_eIs == P5ST_NONE || s_eIs == P5ST_DIVE)
			return false;
		s_bEatJump = true;
		if (Rise())
			P5_ResetCrouchToggle();
		return true;
	}
	if (nCommand == COMMAND_ID_PRONE)
	{
		if (s_eIs == P5ST_PRONE)
		{
			if (Rise())
				P5_ResetCrouchToggle();
		}
		else if (s_eIs == P5ST_SLIDE)
			s_bThenProne = true;
		else if (s_eIs == P5ST_NONE && !Dive() && Mover()->P5HasGround())
			Lie();
		return true;
	}
	return false;
}

void P5Stance_MoveFlags(uint32* pdwFlags)
{
	if (s_bEatJump)
	{
		if (g_pLTClient->IsCommandOn(COMMAND_ID_JUMP))
			*pdwFlags &= ~BC_CFLG_JUMP;
		else
			s_bEatJump = false;
	}
	if (s_eIs == P5ST_NONE)
		return;
	if (s_bStay)
	{
		const uint32 c_dwWays = BC_CFLG_FORWARD | BC_CFLG_REVERSE | BC_CFLG_STRAFE_RIGHT | BC_CFLG_STRAFE_LEFT;
		float fTo = (float)cos(s_fHead - g_pGameClientShell->GetYaw());
		// (straight on she may go on, and on her back away: neither turns her)
		if (s_eIs != P5ST_PRONE || !(*pdwFlags & c_dwWays) || fTo > 0.8f || (fTo < -0.8f && (*pdwFlags & BC_CFLG_REVERSE)))
			s_bStay = false;
		else
			*pdwFlags &= ~(c_dwWays | BC_CFLG_MOVING);
	}
	*pdwFlags |= BC_CFLG_DUCK;
	*pdwFlags &= ~(BC_CFLG_JUMP | BC_CFLG_RUN);
}

bool P5Stance_Stays() { return s_bStay; }

float P5Stance_Speed() { return s_eIs == P5ST_PRONE ? 0.42f * Var(s_vtCrawl, 1.0f) : 1.0f; }

void P5Stance_Shares(float* pShare, P5Stance eStance, float fTime)
{
	for (int i = P5ST_PRONE; i <= P5ST_DIVE; i++)
	{
		// (from one to another as fast as that comes: she is not to rise between)
		float fRate = (eStance != P5ST_NONE ? (int)eStance : i) == P5ST_PRONE ? 3.6f : 5.5f, fTo = i == eStance ? 1.0f : 0.0f;
		pShare[i] = pShare[i] < fTo ? pShare[i] + fRate * fTime : pShare[i] - fRate * fTime;
		if ((fTo > 0.0f) == (pShare[i] > fTo) || pShare[i] < 0.0f)
			pShare[i] = fTo;
	}
}

void P5Stance_Move(CMoveMgr* pMove, float fTime)
{
	// what is seen follows
	P5Stance_Shares(s_aShare, s_eIs, fTime);
	s_fEyeTime = fTime;

	if (!Allowed())
	{
		if (s_eIs != P5ST_NONE)
			Be(P5ST_NONE);
		return;
	}
	if (s_bLook)							// (saved where she had crawled to)
	{
		s_bLook = false;
		LTVector vHere;
		g_pLTClient->GetObjectPos(pMove->GetObject(), &vHere);
		if (s_eIs == P5ST_NONE && !Room(vHere, c_fCrouch))
			Be(P5ST_PRONE);
	}
	if (s_eIs == P5ST_NONE)
		return;

	LTVector vVel = pMove->GetVelocity(), vPos, vNone(0, 0, 0);
	g_pLTClient->GetObjectPos(pMove->GetObject(), &vPos);
	LTVector vWent = vPos - s_vWas;
	vWent.y = 0.0f;
	float    fWent = fTime > 0.0001f ? vWent.Mag() / fTime : 0.0f;
	bool     bFirst = s_fSince == 0.0f;
	s_vWas = vPos;
	s_fSince += fTime;

	if (s_eIs == P5ST_PRONE)
	{
		if (fWent < 400.0f)
		{
			float fYaw = g_pGameClientShell->GetYaw();
			bool  bBack = vWent.x * (float)sin(fYaw) + vWent.z * (float)cos(fYaw) < -0.01f;

			// she crawls where she looks; or on her back, away from it
			if (fWent > 10.0f)
			{
				float fFrom = Turn(fYaw - s_fHead);
				float fTo = Turn((bBack && (float)fabs(fFrom) > 1.4f ? fYaw + MATH_PI : fYaw) - s_fHead);
				float fMost = 4.2f * fTime;
				fTo *= 1.0f - (float)exp(-7.0f * fTime);
				s_fHead = Turn(s_fHead + (fTo > fMost ? fMost : fTo < -fMost ? -fMost : fTo));
			}
			bBack = vWent.x * (float)sin(s_fHead) + vWent.z * (float)cos(s_fHead) < -0.01f;
			s_fCrawl += (bBack ? -1.0f : 1.0f) * fWent * fTime * 0.105f;
		}
		return;
	}

	// a wall
	if (!bFirst && fWent < s_fFast * 0.2f)
		s_fHeld += fTime;
	else
		s_fHeld = 0.0f;

	float fFast = s_fFast;
	if (s_eIs == P5ST_SLIDE)
	{
		float f = s_fSince / c_fSlides;
		if (f >= 1.0f || s_fHeld > 0.09f)
		{
			if (s_bThenProne)
				Lie();
			else
				Rise();
			return;
		}
		// (off an edge it goes on as it was)
		fFast *= 1.0f - 0.68f * f * f;
	}
	else
	{
		if (!s_bLanded && s_fSince > 0.12f && pMove->IsOnGround())
		{
			s_bLanded = true;
			s_fSince = 0.0f;
			P7Rumble_Land(60.0f, 1000.0f);
		}
		if (s_bLanded)
		{
			float f = s_fSince / c_fSkids;
			if (f >= 1.0f || s_fHeld > 0.09f)
			{
				Lie();
				s_bStay = true;
				return;
			}
			fFast *= 0.62f * (1.0f - f);
		}
		else if (s_fHeld > 0.09f)
			fFast = s_fFast = 0.0f;			// (down along the wall)
	}
	vVel.x = s_vWay.x * fFast;
	vVel.z = s_vWay.z * fFast;
	g_pLTClient->Physics()->SetAcceleration(pMove->GetObject(), &vNone);
	pMove->SetVelocity(vVel);
}

void P5Stance_AdjustCamera(LTVector& vEye)
{
	CMoveMgr* pMove = Mover();
	float     fFloor, fRetail, fTo;

	if (!pMove || !pMove->GetObject())
		return;
	fFloor  = Floor();
	fRetail = vEye.y - fFloor;

	if (s_eIs == P5ST_NONE)
	{
		if (!s_bEye)
		{
			s_fEye = fRetail;
			return;
		}
		s_fBack += s_fEyeTime;
		fTo = fRetail;
	}
	else
	{
		s_bEye = true;
		s_fBack = 0.0f;
		fTo = s_eIs == P5ST_PRONE ? 17.0f : 25.0f;
	}
	s_fEye = Near(s_fEye, fTo, s_eIs == P5ST_NONE ? 9.0f + s_fBack * 20.0f : 9.0f, s_fEyeTime);
	if (s_eIs == P5ST_NONE && (float)fabs(s_fEye - fTo) < 0.4f)
		s_bEye = false;
	s_fEyeTime = 0.0f;
	vEye.y = fFloor + s_fEye;
}

// (in first person, over to the side she dives to)
float P5Stance_Roll()
{
	float f = g_pGameClientShell ? (float)sin(s_fHead - g_pGameClientShell->GetYaw()) : 0.0f;
	return P5Stance_Share(P5ST_SLIDE) * -0.07f - P5Stance_Share(P5ST_DIVE) * 0.16f * f;
}

#endif // NOLF_NATIVE
