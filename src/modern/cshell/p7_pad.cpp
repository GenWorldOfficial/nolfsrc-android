// ----------------------------------------------------------------------- //
//
// MODULE  : p7_pad.cpp
//
// PURPOSE : Package P7 (MODERN.md): the controller, the client's half.
//           See p7_pad.h.
//
//           The pad is read once a frame (P7Pad_Update), while the game's
//           window is the foreground one, through engine/p7_padread.h --
//           the same reader the engine's ##gamepad device uses, so the
//           test pad (NOLFSRC_PADTEST) drives both.
//
//           Look (M-P7-03): the right stick past a radial dead zone
//           (PadLookDeadZone), the rest of its travel rescaled to 0..1
//           and raised to PadLookCurve (fine aim near the centre), is a
//           turn rate: 180 degrees a second across, 120 up and down, times
//           PadLookSpeed, times the frame time.  It is added to the
//           mouse's yaw and pitch offsets, so it slows with the zoom as
//           they do; PadInvertY turns the stick's pitch over (the mouse's
//           own invert applies to both).
//
//           Movement (M-P7-04): the left stick past PadMoveDeadZone is a
//           direction and a deflection.  The direction sets the movement
//           flags (by octant: what the animations and the server see) and
//           the acceleration; the deflection sets the speed: past
//           three-quarters it runs (the Speed command, held, turns that
//           over, as Shift does the keyboard's run), below it walks at a
//           share of the walk speed, never less than a third.
//
//           On a vehicle (the motorcycle, the snowmobile) the stick is
//           its throttle and brake (up, down) and steering (left, right),
//           the flags VehicleMgr reads; boost is the Speed button's still.
//
//           Menus (M-P7-05): outside play, the d-pad or the left stick is
//           the arrow keys (repeating while held), A is Enter, B and
//           Start are Escape; in play Start is Escape (the menu), and A,
//           in a cut-scene or on the death screen, Space (skip, go on).  The
//           keys go through the client shell's own OnKeyDown / OnKeyUp
//           (IClientShell's), as the engine delivers a key.  Not while the Controls folder
//           is waiting for a control to bind.
//
//           Modern build only (NOLFSRC_MODERN).
//
// ----------------------------------------------------------------------- //

#include "stdafx.h"
#include "GameClientShell.h"
#include "VehicleMgr.h"
#include "InterfaceMgr.h"
#include "CommandIDs.h"
#include "SharedMovement.h"
#include "VarTrack.h"
#include "cshell/p7_pad.h"
#include "cshell/p7_rumble.h"
#include "cshell/p5_bullettime.h"
#include "cshell/p5_third.h"
#include "cshell/p6_tactical.h"
#include "cshell/p8_vr.h"
#include "cshell/p6_secret.h"
#include "engine/p7_padread.h"

#include <math.h>

extern CGameClientShell*	g_pGameClientShell;
extern HWND					g_hMainWnd;			// GameClientShell.cpp

#ifdef NOLF_NATIVE
extern "C" void plat_SetInPlay(int bInPlay);	// native/plat: for the touch controls
extern "C" int  plat_KeysLook(int nKeys);
extern "C" void plat_TakeGyro(float* pRight, float* pDown);
extern "C" void plat_LookLog(int nRX, int nRY, int nMouseX, int nMouseY, int nYaw, int nPitch);
#endif

namespace
{
	VarTrack	s_vtLookSpeed;
	VarTrack	s_vtLookCurve;
	VarTrack	s_vtLookDeadZone;
	VarTrack	s_vtMoveDeadZone;
	VarTrack	s_vtInvertY;
#ifdef NOLF_NATIVE
	VarTrack	s_vtGyro;
	VarTrack	s_vtGyroSpeed;
#endif

	const float	c_fYawRate		= 3.14159265f;			// 180 degrees a second
	const float	c_fPitchRate	= 3.14159265f * 2 / 3;	// 120
	const float	c_fRunAt		= 0.75f;				// of the stick's travel past the dead zone
	const float	c_fMinWalk		= 1.0f / 3;
	const float	c_fRepeatDelay	= 0.4f;					// menu keys: first repeat, then every
	const float	c_fRepeatRate	= 0.12f;

	P7PadState	s_Pad;
	bool		s_bPad;									// connected, and the game has the foreground
	float		s_fFrameTime;
	float		s_fMoveX, s_fMoveY, s_fMoveMag;			// past the dead zone; 0 when not moving
	float		s_fLookX, s_fLookY;
	bool		s_bCapture;
#ifdef NOLF_NATIVE
	int			s_nKeysLook = 15;						// the turning and looking keys to heed (plat_KeysLook)
#endif

	// The menu keys: what is held, and the repeat timer.
	WORD		s_wPrevButtons;
	bool		s_bPopupSeen;		// a popup shows, and the buttons were let go since
	int			s_nHeldKey;
	float		s_fHeldTime;
	float		s_fNextRepeat;

	float ReadVar(VarTrack& vt, float fDefault)
	{
		return vt.IsInitted() ? vt.GetFloat() : fDefault;
	}

	// A stick, -32768..32767 a side (y up positive), past a radial dead
	// zone: its direction kept, its length rescaled from the dead zone's
	// edge to 1.  Returns the length.
	float Stick(SHORT nX, SHORT nY, float fDeadZone, float* pX, float* pY)
	{
		float fX = nX / 32767.0f, fY = nY / 32767.0f;
		float fLen = (float)sqrt(fX * fX + fY * fY);
		float fScaled;

		if (fDeadZone < 0.0f) fDeadZone = 0.0f;
		if (fDeadZone > 0.9f) fDeadZone = 0.9f;

		if (fLen <= fDeadZone)
		{
			*pX = *pY = 0.0f;
			return 0.0f;
		}

		fScaled = (fLen - fDeadZone) / (1.0f - fDeadZone);
		if (fScaled > 1.0f)
			fScaled = 1.0f;

		*pX = fX / fLen * fScaled;
		*pY = fY / fLen * fScaled;
		return fScaled;
	}

	// Through IClientShell, where the engine calls them (public there).
	void PressKey(int nKey)
	{
		IClientShell* pShell = g_pGameClientShell;

		pShell->OnKeyDown(nKey, 1);
		pShell->OnKeyUp(nKey);
	}

	bool InPlay()
	{
		return g_pInterfaceMgr && g_pInterfaceMgr->GetGameState() == GS_PLAYING;
	}

	// The arrow key the d-pad or the left stick holds, or 0.
	int MenuDirection()
	{
		float fX, fY;

		if (s_Pad.wButtons & P7PAD_DPAD_UP)		return VK_UP;
		if (s_Pad.wButtons & P7PAD_DPAD_DOWN)	return VK_DOWN;
		if (s_Pad.wButtons & P7PAD_DPAD_LEFT)	return VK_LEFT;
		if (s_Pad.wButtons & P7PAD_DPAD_RIGHT)	return VK_RIGHT;

		if (Stick(s_Pad.sThumbLX, s_Pad.sThumbLY, 0.5f, &fX, &fY) <= 0.0f)
			return 0;

		if (fabs(fY) >= fabs(fX))
			return fY > 0.0f ? VK_UP : VK_DOWN;

		return fX > 0.0f ? VK_RIGHT : VK_LEFT;
	}

	void UpdateMenus(WORD wPressed)
	{
		int nKey;

		if (InPlay())
		{
			s_bPopupSeen = false;

			if (wPressed & P7PAD_START)
				PressKey(VK_ESCAPE);

			// A skips a cut-scene, and goes on from the death screen: both
			// take Space (any key, for the second), and A's own binding
			// (Jump) is a command, not a key.
			if ((wPressed & P7PAD_A) &&
				(g_pGameClientShell->IsUsingExternalCamera() || g_pGameClientShell->IsPlayerDead()))
				PressKey(VK_SPACE);

			s_nHeldKey = 0;
			return;
		}

		if (s_bCapture)
		{
			s_nHeldKey = 0;
			return;
		}

		// The text of something picked up: every button a hand would try closes
		// it, the one that picked it up too (Activate: the game is paused, and
		// that command is not read).
		if (g_pInterfaceMgr && g_pInterfaceMgr->GetGameState() == GS_POPUP)
		{
			const WORD wClose = P7PAD_A | P7PAD_B | P7PAD_X | P7PAD_Y | P7PAD_START;

			// (once the press that opened it is let go)
			if (!(s_Pad.wButtons & wClose))
				s_bPopupSeen = true;
			else if (s_bPopupSeen && (wPressed & wClose))
				PressKey(VK_ESCAPE);

			s_nHeldKey = 0;
			return;
		}

		s_bPopupSeen = false;

		// The films before the menu: A goes on to the next, and nothing else
		// does, least of all a stick that was brushed
		if (g_pInterfaceMgr && (g_pInterfaceMgr->GetGameState() == GS_MOVIE || g_pInterfaceMgr->GetGameState() == GS_SPLASHSCREEN))
		{
			if (wPressed & P7PAD_A)
				PressKey(VK_RETURN);
			s_nHeldKey = 0;
			return;
		}

		if (wPressed & P7PAD_A)
			PressKey(VK_RETURN);

		if (wPressed & (P7PAD_B | P7PAD_START))
			PressKey(VK_ESCAPE);

		nKey = MenuDirection();

		if (nKey != s_nHeldKey)
		{
			s_nHeldKey    = nKey;
			s_fHeldTime   = 0.0f;
			s_fNextRepeat = c_fRepeatDelay;

			if (nKey)
				PressKey(nKey);
		}
		else if (nKey)
		{
			s_fHeldTime += s_fFrameTime;

			if (s_fHeldTime >= s_fNextRepeat)
			{
				s_fNextRepeat += c_fRepeatRate;
				PressKey(nKey);
			}
		}
	}
}

#ifdef NOLF_NATIVE
// M-P5-35: every button of a controller has its work.  Two of the d-pad's have
// a second one when they are held: what they are bound to waits until they are
// let go, and is not done if they were held.  (In the hands of the player: by
// the clock, not by the game's time, which may be slowed.)
namespace
{
	struct PadHold { WORD wButton; int nTap, nHeld; bool bDown, bDone; DWORD dwSince; };

	PadHold	s_aHolds[] =
	{
		{ P7PAD_DPAD_UP, COMMAND_ID_NEXT_AMMO, COMMAND_ID_THIRD_PERSON },
		{ P7PAD_DPAD_LEFT, COMMAND_ID_FLASHLIGHT, COMMAND_ID_SHOULDER }
	};
	const int	c_nHolds = sizeof(s_aHolds) / sizeof(s_aHolds[0]);
	const DWORD	c_dwHold = 350;				// milliseconds
	bool		s_bTapping;

	// M-P7-18: whether a button of the controller has it, or (pTrigger) whether
	// that one is bound to anything
	bool PadHas(const char* pAction, const char* pTrigger = LTNULL)
	{
		DeviceBinding* pFirst = g_pLTClient->GetDeviceBindings(DEVICETYPE_JOYSTICK);
		bool bHas = false;

		for (DeviceBinding* p = pFirst; p; p = p->pNext)
			for (GameAction* pHas = p->pActionHead; pHas; pHas = pHas->pNext)
				if ((pAction && !_stricmp(pHas->strActionName, pAction)) || (pTrigger && !_stricmp(p->strTriggerName, pTrigger)))
					bHas = true;
		if (pFirst)
			g_pLTClient->FreeDeviceBindings(pFirst);
		return bHas;
	}

	void Command(int nCommand)
	{
		IClientShell* pShell = g_pGameClientShell;

		s_bTapping = true;
		pShell->OnCommandOn(nCommand);
		pShell->OnCommandOff(nCommand);
		s_bTapping = false;
	}

	void UpdateHolds()
	{
		for (int i = 0; i < c_nHolds; i++)
		{
			PadHold& h = s_aHolds[i];

			if (!h.bDown)
				continue;
			if (!InPlay())
				h.bDone = true;				// (a menu came up)
			else if (!h.bDone && GetTickCount() - h.dwSince >= c_dwHold)
			{
				h.bDone = true;
				Command(h.nHeld);
			}
		}
	}
}

bool P7Pad_Hold(int nCommand, bool bOn)
{
	if (s_bTapping)
		return false;

	for (int i = 0; i < c_nHolds; i++)
	{
		PadHold&   h = s_aHolds[i];
		P7PadState pad;

		if (nCommand != h.nTap)
			continue;

		if (bOn)
		{
			// (the button itself, not a key bound to the same; and the
			// shoulders only where they are seen)
			if (!InPlay() || (g_pGameClientShell->GetGameType() != SINGLE && !(P6Tac_On() && h.nHeld == COMMAND_ID_SHOULDER)) ||
				(h.nHeld == COMMAND_ID_SHOULDER && !P5Third_On()) ||
				!P7PadRead_Available() || !P7PadRead_State(&pad) || !(pad.wButtons & h.wButton))
				return false;
			// (nor where there are buttons on the back, and one has it)
			if (GetConsoleInt("BackButtons", 0) && PadHas(CommandName(h.nHeld)))
				return false;
			h.bDown = true;
			h.bDone = false;
			h.dwSince = GetTickCount();
			return true;
		}
		if (!h.bDown)
			return false;
		h.bDown = false;
		if (!h.bDone && InPlay())
			Command(h.nTap);
		return true;
	}
	return false;
}
#endif

void P7Pad_InitVars()
{
	s_vtLookSpeed.Init(g_pLTClient, "PadLookSpeed", LTNULL, 1.0f);
	s_vtLookCurve.Init(g_pLTClient, "PadLookCurve", LTNULL, 2.0f);
	s_vtLookDeadZone.Init(g_pLTClient, "PadLookDeadZone", LTNULL, 0.15f);
	s_vtMoveDeadZone.Init(g_pLTClient, "PadMoveDeadZone", LTNULL, 0.2f);
	s_vtInvertY.Init(g_pLTClient, "PadInvertY", LTNULL, 0.0f);
#ifdef NOLF_NATIVE
	s_vtGyro.Init(g_pLTClient, "GyroAim", LTNULL, 1.0f);
	s_vtGyroSpeed.Init(g_pLTClient, "GyroSpeed", LTNULL, 1.5f);
	P7Rumble_Init();
#endif
}

void P7Pad_ApplyDefaultBindings()
{
	FILE* pFile = fopen("defctrls.cfg", "r");
	char  szLine[256];
#ifdef NOLF_NATIVE
	// The game directory may be an original one, whose defctrls.cfg knows no
	// controller: these are what gamedir/defctrls.cfg.patch adds.
	static const char* const s_Defaults[][2] =
	{
		{ "Right Trigger", "Fire" }, { "Left Trigger", "ToggleZoom" }, { "A Button", "Jump" },
		{ "B Button", "Duck" }, { "X Button", "Activate" }, { "Y Button", "Reload" },
		{ "Right Bumper", "NextWeapon" }, { "Left Bumper", "PrevWeapon" }, { "Back", "Mission" },
		{ "Left Stick Click", "LeanLeft" }, { "Right Stick Click", "LeanRight" }, { "D-Pad Up", "NextAmmo" },
		{ "D-Pad Down", "HolsterWeapon" }, { "D-Pad Left", "FlashLight" }, { "D-Pad Right", "BulletTime" },
		{ "M1 Button", "ThirdPersonView" }, { "M2 Button", "SwapShoulder" }		// M-P7-18
	};
	int i;

	g_pLTClient->RunConsoleString("AddAction ToggleZoom 81");
	g_pLTClient->RunConsoleString("AddAction LeanLeft 82");
	g_pLTClient->RunConsoleString("AddAction LeanRight 83");
	g_pLTClient->RunConsoleString("AddAction BulletTime 84");
	g_pLTClient->RunConsoleString("AddAction Kick 85");
	g_pLTClient->RunConsoleString("AddAction ThirdPersonView 86");
	g_pLTClient->RunConsoleString("AddAction SwapShoulder 87");
	g_pLTClient->RunConsoleString("AddAction Prone 88");
	g_pLTClient->RunConsoleString("enabledevice \"##gamepad\"");
	for (i = 0; i < (int)(sizeof(s_Defaults) / sizeof(s_Defaults[0])); i++)
	{
		_snprintf(szLine, sizeof(szLine), "rangebind \"##gamepad\" \"%s\" 0.000000 0.000000 \"%s\"",
			s_Defaults[i][0], s_Defaults[i][1]);
		g_pLTClient->RunConsoleString(szLine);
	}
#endif

	if (!pFile)
		return;

	while (fgets(szLine, sizeof(szLine), pFile))
	{
		char* p = szLine + strlen(szLine);

		while (p > szLine && (p[-1] == '\n' || p[-1] == '\r'))
			*--p = '\0';

		if (strstr(szLine, "\"##gamepad\""))
			g_pLTClient->RunConsoleString(szLine);
	}

	fclose(pFile);

	// (a defctrls.cfg from before there was leaning)
	P7Pad_BindLean(false);
}

// M-P5-20: the sticks' clicks lean, where they still do what they did by
// default before (Speed, which the stick's own travel has, and CenterView);
// and, asked to, the keys Q and G, where they do nothing.
//
// M-P5-21: likewise the d-pad's right (it was Score, which Tab has) and V for
// bullet time.  M-P5-35: B and Z, for third person and its shoulders.  nHave
// is what the config already has: 1 leaning, 2 bullet time, 3 third person, 4 lying down
// (P).
void P7Pad_BindLean(bool bKeys, int nHave)
{
	static const struct { int nDevice; const char *pDevice, *pTrigger, *pWas, *pLean, *pKey; int nNew; } s_Lean[] =
	{
		{ DEVICETYPE_JOYSTICK, "##gamepad", "Left Stick Click", "Speed", "LeanLeft", "", 1 },
		{ DEVICETYPE_JOYSTICK, "##gamepad", "Right Stick Click", "CenterView", "LeanRight", "", 1 },
#ifdef NOLF_NATIVE
		{ DEVICETYPE_JOYSTICK, "##gamepad", "D-Pad Right", "Score", "BulletTime", "", 2 },
		{ DEVICETYPE_KEYBOARD, "##keyboard", "##47", LTNULL, "BulletTime", "V", 2 },
		{ DEVICETYPE_KEYBOARD, "##keyboard", "##48", LTNULL, "ThirdPersonView", "B", 3 },
		{ DEVICETYPE_KEYBOARD, "##keyboard", "##44", LTNULL, "SwapShoulder", "Z", 3 },
		{ DEVICETYPE_KEYBOARD, "##keyboard", "##25", LTNULL, "Prone", "P", 4 },
#endif
		{ DEVICETYPE_KEYBOARD, "##keyboard", "##16", LTNULL, "LeanLeft", "Q", 1 },
		{ DEVICETYPE_KEYBOARD, "##keyboard", "##34", LTNULL, "LeanRight", "G", 1 }
	};
	int i;

	for (i = 0; i < (int)(sizeof(s_Lean) / sizeof(s_Lean[0])); i++)
	{
		if (s_Lean[i].nNew <= nHave || (!bKeys && !s_Lean[i].pWas))
			continue;

		DeviceBinding *pBindings = g_pLTClient->GetDeviceBindings(s_Lean[i].nDevice), *pBinding;
		bool bBind = !s_Lean[i].pWas;
		char szCmd[160];

		for (pBinding = pBindings; pBinding; pBinding = pBinding->pNext)
		{
			if (!pBinding->pActionHead)
				continue;

			// a key goes by its name here, by its number in the command
			if (s_Lean[i].pWas)
			{
				if (!_stricmp(pBinding->strDeviceName, s_Lean[i].pDevice) &&
					!_stricmp(pBinding->strTriggerName, s_Lean[i].pTrigger))
					bBind = !_stricmp(pBinding->pActionHead->strActionName, s_Lean[i].pWas);
			}
			else if (!_stricmp(pBinding->strTriggerName, s_Lean[i].pKey) ||
				!_stricmp(pBinding->strTriggerName, s_Lean[i].pTrigger) ||
				!_stricmp(pBinding->pActionHead->strActionName, s_Lean[i].pLean))
			{
				bBind = false;
			}
		}

		if (pBindings)
			g_pLTClient->FreeDeviceBindings(pBindings);

		if (!bBind)
			continue;

		_snprintf(szCmd, sizeof(szCmd), "rangebind \"%s\" \"%s\" 0 0 \"\"", s_Lean[i].pDevice, s_Lean[i].pTrigger);
		g_pLTClient->RunConsoleString(szCmd);
		_snprintf(szCmd, sizeof(szCmd), "rangebind \"%s\" \"%s\" 0.000000 0.000000 \"%s\"", s_Lean[i].pDevice,
			s_Lean[i].pTrigger, s_Lean[i].pLean);
		g_pLTClient->RunConsoleString(szCmd);
	}
}

void P7Pad_RestoreDefaultBindings()
{
	DeviceBinding* pBindings = g_pLTClient->GetDeviceBindings(DEVICETYPE_JOYSTICK);
	DeviceBinding* pBinding;

	for (pBinding = pBindings; pBinding; pBinding = pBinding->pNext)
	{
		char szCmd[160];

		if (_stricmp(pBinding->strDeviceName, "##gamepad"))
			continue;

		_snprintf(szCmd, sizeof(szCmd), "rangebind \"##gamepad\" \"%s\" 0 0 \"\"",
			pBinding->strTriggerName);
		szCmd[sizeof(szCmd) - 1] = '\0';
		g_pLTClient->RunConsoleString(szCmd);
	}

	if (pBindings)
		g_pLTClient->FreeDeviceBindings(pBindings);

	P7Pad_ApplyDefaultBindings();
}

#ifdef NOLF_NATIVE
// The config may be one from before there was a controller: its first use
// with nothing bound to it binds the defaults.
static void P7Pad_FirstUse()
{
	static bool s_bDone;
	DeviceBinding *pBindings, *pBinding;
	bool bBound = false;

	if (s_bDone)
		return;

	s_bDone   = true;
	pBindings = g_pLTClient->GetDeviceBindings(DEVICETYPE_JOYSTICK);

	for (pBinding = pBindings; pBinding; pBinding = pBinding->pNext)
	{
		if (!_stricmp(pBinding->strDeviceName, "##gamepad") && pBinding->pActionHead)
			bBound = true;
	}

	if (pBindings)
		g_pLTClient->FreeDeviceBindings(pBindings);

	if (!bBound)
		P7Pad_ApplyDefaultBindings();

	// M-P7-18: a config from before the back's buttons: once, where neither
	// they nor what they would do are bound
	if (!GetConsoleInt("BackButtonsBound", 0))
	{
		if (!PadHas("ThirdPersonView", "M1 Button"))
			g_pLTClient->RunConsoleString("rangebind \"##gamepad\" \"M1 Button\" 0.000000 0.000000 \"ThirdPersonView\"");
		if (!PadHas("SwapShoulder", "M2 Button"))
			g_pLTClient->RunConsoleString("rangebind \"##gamepad\" \"M2 Button\" 0.000000 0.000000 \"SwapShoulder\"");
		WriteConsoleInt("BackButtonsBound", 1);
	}
}
#endif

void P7Pad_Update(float fFrameTime)
{
	WORD wPressed;

	s_fFrameTime = fFrameTime;

	s_bPad = P7PadRead_Available() && GetForegroundWindow() == g_hMainWnd &&
	         P7PadRead_State(&s_Pad);

	if (!s_bPad)
		memset(&s_Pad, 0, sizeof(s_Pad));

#ifdef NOLF_NATIVE
	plat_SetInPlay(InPlay());
	s_nKeysLook = plat_KeysLook(
		(g_pLTClient->IsCommandOn(COMMAND_ID_LEFT) ? 1 : 0) | (g_pLTClient->IsCommandOn(COMMAND_ID_RIGHT) ? 2 : 0) |
		(g_pLTClient->IsCommandOn(COMMAND_ID_LOOKUP) ? 4 : 0) | (g_pLTClient->IsCommandOn(COMMAND_ID_LOOKDOWN) ? 8 : 0));
	if (s_bPad)
		P7Pad_FirstUse();
#endif

#ifdef NOLF_NATIVE
	UpdateHolds();
#endif

	wPressed       = s_Pad.wButtons & ~s_wPrevButtons;
	s_wPrevButtons = s_Pad.wButtons;
#ifdef NOLF_NATIVE
	if ((wPressed & (P7PAD_M1 | P7PAD_M2)) && !GetConsoleInt("BackButtons", 0))
		WriteConsoleInt("BackButtons", 1);		// this one has them
#endif

	if (InPlay())
	{
		s_fMoveMag = Stick(s_Pad.sThumbLX, s_Pad.sThumbLY, ReadVar(s_vtMoveDeadZone, 0.2f),
		                   &s_fMoveX, &s_fMoveY);
		Stick(s_Pad.sThumbRX, s_Pad.sThumbRY, ReadVar(s_vtLookDeadZone, 0.15f), &s_fLookX, &s_fLookY);
	}
	else
	{
		s_fMoveX = s_fMoveY = s_fMoveMag = 0.0f;
		s_fLookX = s_fLookY = 0.0f;
	}

#ifdef NOLF_NATIVE
	if (P6Secret_Update(s_Pad))		// M-P6-23
	{
		s_nHeldKey    = MenuDirection();	// (the menu does not take what is still pressed)
		s_fHeldTime   = 0.0f;
		s_fNextRepeat = c_fRepeatDelay;
		return;
	}
#endif
	UpdateMenus(wPressed);
}

void P7Pad_AddLook(float* pOffsets)
{
	float fLen = (float)sqrt(s_fLookX * s_fLookX + s_fLookY * s_fLookY);
	float fScale, fCurve;
#ifdef NOLF_NATIVE
	int nMouseX = (int)(pOffsets[0] * 10000), nMouseY = (int)(pOffsets[1] * 10000);

	// M-P7-12: turning the handheld aims, always, beside the stick and by the
	// player's own time; up is up, however the mouse has it.  A vehicle is
	// steered by hand.
	float fRight = 0.0f, fDown = 0.0f;

	plat_TakeGyro(&fRight, &fDown);
	if (ReadVar(s_vtGyro, 1.0f) != 0.0f && (!g_pGameClientShell->GetMoveMgr()->GetVehicleMgr()->IsVehiclePhysics() ||
		g_pGameClientShell->GetMoveMgr()->GetVehicleMgr()->FreeLook()))		// (M-P5-44)
	{
		float fSpeed = ReadVar(s_vtGyroSpeed, 1.5f);

		pOffsets[0] += fRight * fSpeed;
		pOffsets[1] += g_pInterfaceMgr->GetSettings()->MouseInvertY() ? -fDown * fSpeed : fDown * fSpeed;
	}

	if (fLen <= 0.0f)
	{
		plat_LookLog(s_Pad.sThumbRX, s_Pad.sThumbRY, nMouseX, nMouseY, nMouseX, nMouseY);
		return;
	}
#else

	if (fLen <= 0.0f)
		return;
#endif

	// The curve on the length, so the direction stays the stick's.
	fCurve = ReadVar(s_vtLookCurve, 2.0f);
	if (fCurve < 1.0f)
		fCurve = 1.0f;

	// (M-P5-21: at the player's own pace in bullet time)
	fScale = (float)pow(fLen, fCurve) / fLen * ReadVar(s_vtLookSpeed, 1.0f) * P5Bullet_RealTime(s_fFrameTime);

	pOffsets[0] += s_fLookX * fScale * c_fYawRate;

	// The stick's up is the camera's pitch down (negative) unless inverted.
	if (ReadVar(s_vtInvertY, 0.0f) != 0.0f)
		pOffsets[1] += s_fLookY * fScale * c_fPitchRate;
	else
		pOffsets[1] -= s_fLookY * fScale * c_fPitchRate;

#ifdef NOLF_NATIVE
	plat_LookLog(s_Pad.sThumbRX, s_Pad.sThumbRY, nMouseX, nMouseY, (int)(pOffsets[0] * 10000), (int)(pOffsets[1] * 10000));
#endif
}

bool P7Pad_GetMove(float* pRight, float* pForward)
{
	if (s_fMoveMag <= 0.0f)
		return false;

	*pRight   = s_fMoveX;
	*pForward = s_fMoveY;
	return true;
}

void P7Pad_MoveFlags(uint32* pdwFlags)
{
	const float c_fOctant = 0.3827f;		// sin(22.5 degrees)
	bool bRun;

	if (s_fMoveMag <= 0.0f)
		return;

	if (s_fMoveY >  c_fOctant * s_fMoveMag) *pdwFlags |= BC_CFLG_FORWARD;
	if (s_fMoveY < -c_fOctant * s_fMoveMag) *pdwFlags |= BC_CFLG_REVERSE;
	if (s_fMoveX >  c_fOctant * s_fMoveMag) *pdwFlags |= BC_CFLG_STRAFE_RIGHT;
	if (s_fMoveX < -c_fOctant * s_fMoveMag) *pdwFlags |= BC_CFLG_STRAFE_LEFT;

	// The deflection decides walking and running, not RunLock; Speed held
	// turns it over.
	bRun = s_fMoveMag >= c_fRunAt;
	if (g_pLTClient->IsCommandOn(COMMAND_ID_RUN))
		bRun = !bRun;

	if (bRun)
		*pdwFlags |= BC_CFLG_RUN;
	else
		*pdwFlags &= ~BC_CFLG_RUN;
}

void P7Pad_VehicleFlags(uint32* pdwFlags)
{
	const float c_fOctant = 0.3827f;		// sin(22.5 degrees)

#ifdef NOLF_NATIVE
	// M-P8-17: in a headset the triggers are the throttle and the brake
	CVehicleMgr* pRide = g_pGameClientShell->GetMoveMgr()->GetVehicleMgr();
	if (P8VR_On() && InPlay() && pRide->Action())
	{
		// M-P5-44: a hand with a gun shoots with its trigger, and the free one
		// has the throttle; with none in either it is as it was
		const bool bLeftGun = P8VR_HandGun(0), bRightGun = P8VR_HandGun(1);
		const bool bLeft = s_Pad.bLeftTrigger > 80, bRight = s_Pad.bRightTrigger > 80;
		if ((bRight && !bRightGun) || (bLeft && !bLeftGun && bRightGun))
			*pdwFlags |= BC_CFLG_FORWARD;
		if (bLeft && !bLeftGun && !bRightGun)
		{
			*pdwFlags |= BC_CFLG_REVERSE;
			*pdwFlags &= ~BC_CFLG_FORWARD;
		}
		float fSteer = P8VR_RideStick();
		if (fSteer > 0.4f)  *pdwFlags |= BC_CFLG_RIGHT;
		if (fSteer < -0.4f) *pdwFlags |= BC_CFLG_LEFT;
	}
	else if (P8VR_On() && InPlay())
	{
		if (s_Pad.bRightTrigger > 80)
			*pdwFlags |= BC_CFLG_FORWARD;
		if (s_Pad.bLeftTrigger > 80)
		{
			*pdwFlags |= BC_CFLG_REVERSE;
			*pdwFlags &= ~BC_CFLG_FORWARD;
		}
	}
#endif
	if (s_fMoveMag <= 0.0f)
		return;

	// Forward and reverse as VehicleMgr has them: reverse wins.
	if (s_fMoveY < -c_fOctant * s_fMoveMag)
	{
		*pdwFlags |= BC_CFLG_REVERSE;
		*pdwFlags &= ~BC_CFLG_FORWARD;
	}
	else if (s_fMoveY > c_fOctant * s_fMoveMag)
	{
		*pdwFlags |= BC_CFLG_FORWARD;
	}

	if (s_fMoveX >  c_fOctant * s_fMoveMag) *pdwFlags |= BC_CFLG_RIGHT;
	if (s_fMoveX < -c_fOctant * s_fMoveMag) *pdwFlags |= BC_CFLG_LEFT;
}

float P7Pad_SpeedScale()
{
	float fScale;

	if (s_fMoveMag <= 0.0f || s_fMoveMag >= c_fRunAt)
		return 1.0f;

	fScale = s_fMoveMag / c_fRunAt;
	return fScale < c_fMinWalk ? c_fMinWalk : fScale;
}

// The commands that turn the view at one speed (Left, Right, LookUp,
// LookDown, as keys): not while the stick turns it.
bool P7Pad_KeysTurn(int nCommand)
{
#ifdef NOLF_NATIVE
	int nBit = nCommand == COMMAND_ID_LEFT ? 1 : nCommand == COMMAND_ID_RIGHT ? 2 : nCommand == COMMAND_ID_LOOKUP ? 4 : 8;

	return (s_nKeysLook & nBit) != 0;
#else
	return true;
#endif
}

void P7Pad_SetCapture(bool bCapture)
{
	s_bCapture = bCapture;
}
