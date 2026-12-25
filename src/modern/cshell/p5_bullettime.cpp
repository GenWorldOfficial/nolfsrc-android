// ----------------------------------------------------------------------- //
//
// MODULE  : p5_bullettime.cpp
//
// PURPOSE : Package P5 (MODERN.md), M-P5-21: bullet time.
//
//           The BulletTime command slows the game's clock, which client and
//           server both go by (time_GetTime, through native/plat's
//           plat_GameClock), to BulletTimeSpeed of its pace; everything
//           follows: enemies, bullets, doors, animations.  Sounds play lower
//           (the mixer asks for the pace); music and film do not.  Aiming
//           with the stick keeps its speed (P5Bullet_RealTime), as the
//           mouse's does.
//
//           It lasts BulletTimeLength seconds of the player's own time and
//           comes back in three times that.  Again, and it ends early.
//           Not in menus, scenes, conversations, or when dead.
//
//           While the panel is open over the game (Android devices with one
//           screen, p7_panel.cpp) the clock goes at PanelTimeSpeed of its
//           pace, a little slower; that takes nothing from the meter.
//
//           Single player and the native port only (NOLF_NATIVE).
//
// ----------------------------------------------------------------------- //

#include "stdafx.h"
#include "cshell/p5_bullettime.h"

#ifdef NOLF_NATIVE

#include "GameClientShell.h"
#include "InterfaceMgr.h"
#include "ClientUtilities.h"
#include "CommandIDs.h"
#include "VarTrack.h"

extern CGameClientShell*	g_pGameClientShell;

extern "C" void plat_SetTimeScale(int nThousandths);	// native/plat/nolfplat_system.cpp
extern "C" int  plat_PanelOver();						// native/plat/nolfplat_panel.cpp

namespace
{
	VarTrack	s_vtSpeed;
	VarTrack	s_vtLength;
	VarTrack	s_vtPanel;

	const float	c_fLeast	= 0.15f;	// of the meter, to begin
	const float	c_fEase		= 0.25f;	// seconds from one pace to the other

	bool		s_bOn;
	float		s_fMeter = 1.0f;
	float		s_fPace = 1.0f;
	DWORD		s_dwLast;

	bool Allowed()
	{
		return g_pGameClientShell && g_pInterfaceMgr && g_pGameClientShell->GetGameType() == SINGLE &&
			g_pGameClientShell->IsPlayerInWorld() && !g_pGameClientShell->IsPlayerDead() &&
			!g_pGameClientShell->IsUsingExternalCamera() && g_pInterfaceMgr->GetGameState() == GS_PLAYING;
	}
}

void P5Bullet_Init()
{
	char szCmd[128];

	s_vtSpeed.Init(g_pLTClient, "BulletTimeSpeed", LTNULL, 0.35f);
	s_vtLength.Init(g_pLTClient, "BulletTimeLength", LTNULL, 7.0f);
	s_vtPanel.Init(g_pLTClient, "PanelTimeSpeed", LTNULL, 0.7f);
	sprintf(szCmd, "AddAction %s %d", CommandName(COMMAND_ID_BULLET_TIME), COMMAND_ID_BULLET_TIME);
	g_pLTClient->RunConsoleString(szCmd);
}

void P5Bullet_Command()
{
	s_bOn = !s_bOn && Allowed() && s_fMeter >= c_fLeast;
}

void P5Bullet_Reset()
{
	s_bOn = false;
	s_fMeter = 1.0f;
}

void P5Bullet_Update()
{
	DWORD dwNow = timeGetTime();
	float fReal = s_dwLast ? (dwNow - s_dwLast) * 0.001f : 0.0f;
	float fSpeed = s_vtSpeed.IsInitted() ? s_vtSpeed.GetFloat() : 0.35f;
	float fLength = s_vtLength.IsInitted() ? s_vtLength.GetFloat() : 7.0f;
	bool  bAllowed = Allowed();
	float fGoal, fStep;

	s_dwLast = dwNow;
	if (fReal > 0.25f) fReal = 0.25f;
	if (fSpeed < 0.1f) fSpeed = 0.1f;
	if (fSpeed > 1.0f) fSpeed = 1.0f;
	if (fLength < 1.0f) fLength = 1.0f;

	if (bAllowed)
	{
		s_fMeter += s_bOn ? -fReal / fLength : fReal / (fLength * 3.0f);
		if (s_fMeter > 1.0f) s_fMeter = 1.0f;
		if (s_fMeter <= 0.0f)
		{
			s_fMeter = 0.0f;
			s_bOn = false;
		}
	}
	else if (g_pGameClientShell && g_pGameClientShell->IsPlayerInWorld() &&
		(g_pGameClientShell->IsPlayerDead() || g_pGameClientShell->IsUsingExternalCamera()))
	{
		s_bOn = false;
	}

	// menus run at full speed, and it goes on after them
	fGoal = s_bOn && bAllowed ? fSpeed : 1.0f;

	if (bAllowed && plat_PanelOver())
	{
		float fPanel = s_vtPanel.IsInitted() ? s_vtPanel.GetFloat() : 0.7f;
		if (fPanel < 0.1f) fPanel = 0.1f;
		if (fPanel < fGoal) fGoal = fPanel;
	}

	fStep = fReal / c_fEase * (fSpeed < 0.7f ? 1.0f - fSpeed : 0.3f);

	if (!bAllowed)			s_fPace = fGoal;
	else if (s_fPace < fGoal)	s_fPace = s_fPace + fStep < fGoal ? s_fPace + fStep : fGoal;
	else if (s_fPace > fGoal)	s_fPace = s_fPace - fStep > fGoal ? s_fPace - fStep : fGoal;

	plat_SetTimeScale((int)(s_fPace * 1000.0f + 0.5f));
}

float P5Bullet_RealTime(float fTime)
{
	return fTime / s_fPace;
}

void P5Bullet_Draw(HSURFACE hScreen, float fScale)
{
	if (s_fMeter >= 1.0f && !s_bOn)
		return;

	uint32 nWidth = 0, nHeight = 0;
	g_pLTClient->GetSurfaceDims(hScreen, &nWidth, &nHeight);

	int x = (int)(17.0f * nWidth / 640), y = (int)(nHeight * 0.90f), w = (int)(74 * fScale), h = (int)(4 * fScale);
	LTRect rcBack(x - 1, y - 1, x + w + 1, y + h + 1), rcBar(x, y, x + (int)(w * s_fMeter), y + h);

	g_pLTClient->FillRect(hScreen, &rcBack, SETRGB(20, 20, 20));
	g_pLTClient->FillRect(hScreen, &rcBar, s_bOn ? SETRGB(255, 210, 60) : SETRGB(150, 125, 50));
}

#endif // NOLF_NATIVE
