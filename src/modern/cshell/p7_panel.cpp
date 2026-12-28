// ----------------------------------------------------------------------- //
//
// MODULE  : p7_panel.cpp
//
// PURPOSE : Package P7 (MODERN.md), M-P7-10: the second screen of a
//           handheld that has one (native/android: Panel.java).
//
//           Ten times a second, while there is such a screen, the state it
//           shows is written as text, a line an item, its fields between
//           tabs, and handed to the platform (native/plat/nolfplat_panel.cpp),
//           which passes it on when it differs from the last:
//
//             mode    play, scene, talk, note, dead, pause or menu
//             title   the level's name
//             typed   what has been typed so far          (while there is something to say)
//             health  now, most           armor   now, most
//             clip    in the clip, besides, icon, name   (the weapon in hand)
//             weapon  id, name, icon, in hand, count (-1 none to count), gadget
//             key     number, id, name, icon, in hand, count, carried   (M-P7-11: keys 1 to 9)
//             ammo    id, name, icon, in use, count      (for the weapon in hand)
//             goal    done, text
//             choice  text                               (mode talk)
//             line    kind, number, text                 (the last c_nLines)
//
//           An icon is a picture's file name; the pictures go over once
//           each, as pixels.  What is touched comes back as text too:
//
//             weapon <id>, ammo <id>, choice <n>, save, load, holster,
//             key <n> (the weapon in hand goes on that key)
//
//           and is done as the player's own keys would do it, by the
//           commands bound to them.
//
//           Native port only (NOLF_NATIVE).
//
// ----------------------------------------------------------------------- //

#include "stdafx.h"
#include "cshell/p7_panel.h"

#ifdef NOLF_NATIVE

#include "GameClientShell.h"
#include "InterfaceMgr.h"
#include "CommandIDs.h"
#include "ClientUtilities.h"
#include "cshell/p3_ui.h"
#include "WeaponMgr.h"

#include <stdarg.h>

extern CGameClientShell*	g_pGameClientShell;

// native/plat/nolfplat_panel.cpp
extern "C" int  plat_PanelOn();											// 0: no such screen; another number for each new one
extern "C" void plat_PanelState(const char* pState);
extern "C" void plat_PanelPicture(const char* pName, int nWidth, int nHeight, const unsigned int* pPixels);
extern "C" int  plat_PanelCommand(char* pBuf, int nSize);				// the next thing touched, if any

namespace
{
	const float	c_fEvery	= 0.1f;		// seconds
	const int	c_nLines	= 40;
	const int	c_nKeys		= 9;
	const int	c_nLineLen	= 600;
	const int	c_nChoices	= 9;
	const int	c_nPictures	= 160;
	const int	c_nMaxSide	= 128;		// of a picture

	struct Line
	{
		int		nKind;
		int		nNumber;
		char	szText[c_nLineLen];
	};

	Line		s_Lines[c_nLines];		// the newest at (s_nLines - 1) % c_nLines
	int			s_nLines;

	char		s_szChoices[c_nChoices][200];
	int			s_nChoices;

	char		s_szPictures[c_nPictures][WMGR_MAX_FILE_PATH];	// those already over
	int			s_nPictures;

	int			s_nScreen;				// plat_PanelOn's
	float		s_fWait;

	char		s_szTitle[128];

	char		s_szState[40000];
	int			s_nState;

	// Text on its way into a field: no tabs or line ends.
	void CopyText(char* pTo, const char* pFrom, int nSize)
	{
		int n = 0;

		for (; pFrom && *pFrom && n < nSize - 1; pFrom++)
		{
			char c = (*pFrom == '\t' || *pFrom == '\r' || *pFrom == '\n') ? ' ' : *pFrom;

			if (c != ' ' || (n && pTo[n - 1] != ' '))
				pTo[n++] = c;
		}

		while (n && pTo[n - 1] == ' ')
			n--;

		pTo[n] = '\0';
	}

	void Put(const char* pFormat, ...)
	{
		va_list args;
		int     n;

		va_start(args, pFormat);
		n = _vsnprintf(s_szState + s_nState, sizeof(s_szState) - s_nState, pFormat, args);
		va_end(args);

		if (n > 0 && n < (int)sizeof(s_szState) - s_nState)
			s_nState += n;
		else
			s_szState[s_nState] = '\0';		// (no room: left out)
	}

	// A string of the resources, as a field.
	const char* Text(int nId)
	{
		static char s_szText[256];
		HSTRING     hText = nId ? g_pLTClient->FormatString(nId) : LTNULL;

		CopyText(s_szText, hText ? g_pLTClient->GetStringData(hText) : "", sizeof(s_szText));

		if (hText)
			g_pLTClient->FreeString(hText);

		return s_szText;
	}

	// The picture's pixels go over before its name does.
	const char* Picture(const char* pFile)
	{
		static unsigned int s_Pixels[c_nMaxSide * c_nMaxSide];
		HSURFACE hSurf;
		uint32   nWidth = 0, nHeight = 0, x, y;
		int      i;

		if (!pFile || !pFile[0])
			return "";

		for (i = 0; i < s_nPictures; i++)
			if (!_stricmp(s_szPictures[i], pFile))
				return pFile;

		if (s_nPictures == c_nPictures)
			return "";

		strncpy(s_szPictures[s_nPictures], pFile, WMGR_MAX_FILE_PATH - 1);
		s_nPictures++;

		hSurf = g_pLTClient->CreateSurfaceFromBitmap((char*)pFile);
		if (!hSurf)
			return pFile;

		g_pLTClient->GetSurfaceDims(hSurf, &nWidth, &nHeight);

		if (nWidth && nHeight && nWidth <= (uint32)c_nMaxSide && nHeight <= (uint32)c_nMaxSide)
		{
			for (y = 0; y < nHeight; y++)
			{
				for (x = 0; x < nWidth; x++)
				{
					HLTCOLOR nColor = 0;

					g_pLTClient->GetPixel(hSurf, x, y, &nColor);
					nColor &= 0xffffff;
					s_Pixels[y * nWidth + x] = nColor == 0xff00ff ? 0 : 0xff000000 | nColor;
				}
			}

			plat_PanelPicture(pFile, (int)nWidth, (int)nHeight, s_Pixels);
		}

		g_pLTClient->DeleteSurface(hSurf);
		return pFile;
	}

	const char* Mode()
	{
		if (!g_pGameClientShell->IsPlayerInWorld())
			return "menu";

		switch (g_pInterfaceMgr->GetGameState())
		{
			case GS_PLAYING :
				if (g_pGameClientShell->IsPlayerDead())
					return "dead";
				return g_pGameClientShell->IsUsingExternalCamera() ? "scene" : "play";

			case GS_DIALOGUE :	return "talk";
			case GS_POPUP :		return "note";
			case GS_FAILURE :	return "dead";
			default :			return "pause";
		}
	}

	void PutGoals(ObjectivesList* pGoals, int bDone)
	{
		for (int i = 0; i < pGoals->nNumObjectives; i++)
			Put("goal\t%d\t%s\n", bDone, Text(pGoals->dwObjectives[i]));
	}

	int WeaponCount(CPlayerStats* pStats, WEAPON* pWeapon)
	{
		int nCount = 0;

		if (pWeapon->bInfiniteAmmo)
			return -1;

		for (int i = 0; i < pWeapon->nNumAmmoTypes; i++)
			nCount += pStats->GetAmmoCount(pWeapon->aAmmoTypes[i]);

		return nCount;
	}

	// M-P7-11: what is on the keys 1 to 9
	void PutKeys(CPlayerStats* pStats, int nHand)
	{
		for (int i = 0; i < c_nKeys; i++)
		{
			int     nId = pStats->P7BoundWeapon(i);
			WEAPON* pWeapon = g_pWeaponMgr->IsValidWeapon(nId) ? g_pWeaponMgr->GetWeapon(nId) : LTNULL;

			if (!pWeapon)
				continue;

			const char* pIcon = Picture(pWeapon->szIcon);
			Put("key\t%d\t%d\t%s\t%s\t%d\t%d\t%d\n", i + 1, nId, Text(pWeapon->nNameId), pIcon, nId == nHand,
				WeaponCount(pStats, pWeapon), pStats->HaveWeapon(nId) ? 1 : 0);
		}
	}

	// As the menu for it does (CFolderWeaponControls::WriteBindings).
	void SetKey(int nKey, int nWeapon)
	{
		int            nNumber = 1 + g_pWeaponMgr->GetCommandId(nWeapon) - COMMAND_ID_WEAPON_BASE;
		DeviceBinding* pBindings;
		char           szCmd[160];

		if (nNumber < 1 || nNumber > 1 + COMMAND_ID_WEAPON_MAX - COMMAND_ID_WEAPON_BASE)
			return;

		pBindings = g_pLTClient->GetDeviceBindings(DEVICETYPE_KEYBOARD);
		if (!pBindings)
			return;

		_snprintf(szCmd, sizeof(szCmd) - 1, "rangebind \"%s\" \"%d\" 0 0 \"Weapon_%d\"", pBindings->strDeviceName, nKey,
			nNumber == 10 ? 0 : nNumber);
		szCmd[sizeof(szCmd) - 1] = '\0';
		g_pLTClient->FreeDeviceBindings(pBindings);
		g_pLTClient->RunConsoleString(szCmd);
		g_pGameClientShell->GetPlayerStats()->UpdateWeaponBindings();
		g_pLTClient->WriteConfigFile("autoexec.cfg");
	}

	void PutWeapons(CPlayerStats* pStats, CWeaponModel* pModel)
	{
		int nHand = pModel->GetWeaponId();
		int nCommand, i;

		for (nCommand = g_pWeaponMgr->GetFirstWeaponCommandId(); nCommand <= g_pWeaponMgr->GetLastWeaponCommandId(); nCommand++)
		{
			int     nId = g_pWeaponMgr->GetWeaponId(nCommand);
			WEAPON* pWeapon = g_pWeaponMgr->GetWeapon(nId);
			int     nCount = 0;

			if (!pWeapon || !pStats->HaveWeapon(nId))
				continue;

			for (i = 0; i < pWeapon->nNumAmmoTypes; i++)
				nCount += pStats->GetAmmoCount(pWeapon->aAmmoTypes[i]);

			if (pWeapon->bInfiniteAmmo)
				nCount = -1;
			else if (!nCount && pWeapon->bHideWhenEmpty)
				continue;

			const char* pIcon = Picture(pWeapon->szIcon);
			Put("weapon\t%d\t%s\t%s\t%d\t%d\t%d\n", nId, Text(pWeapon->nNameId), pIcon, nId == nHand, nCount,
				pWeapon->IsAGadget() ? 1 : 0);
		}

		WEAPON* pHand = g_pWeaponMgr->IsValidWeapon(nHand) ? g_pWeaponMgr->GetWeapon(nHand) : LTNULL;
		if (!pHand || !pStats->HaveWeapon(nHand))
			return;

		int nAmmo = pModel->GetAmmoId();

		for (i = 0; i < pHand->nNumAmmoTypes; i++)
		{
			AMMO* pAmmo = g_pWeaponMgr->GetAmmo(pHand->aAmmoTypes[i]);
			int   nCount = pStats->GetAmmoCount(pHand->aAmmoTypes[i]);

			if (!pAmmo || (!nCount && pAmmo->nId != nAmmo) || pHand->bInfiniteAmmo)
				continue;

			const char* pIcon = Picture(pAmmo->szIcon);
			Put("ammo\t%d\t%s\t%s\t%d\t%d\n", pAmmo->nId, Text(pAmmo->nNameId), pIcon, pAmmo->nId == nAmmo, nCount);

			if (pAmmo->nId == nAmmo)
			{
				// as the HUD has it (CPlayerStats::UpdatePlayerAmmo)
				int nClip = pModel->GetAmmoInClip();

				Put("clip\t%d\t%d\t%s\t%s\n", nClip, nCount > nClip ? nCount - nClip : 0, pIcon, Text(pAmmo->nNameId));
			}
		}
	}

	void PutState()
	{
		CPlayerStats* pStats = g_pGameClientShell->GetPlayerStats();
		CWeaponModel* pModel = g_pGameClientShell->GetWeaponModel();
		const char*   pMode = Mode();
		int           i;

		s_nState = 0;
		s_szState[0] = '\0';
		Put("mode\t%s\n", pMode);

		if (strcmp(pMode, "menu") && pStats && pModel && g_pWeaponMgr)
		{
			Put("title\t%s\n", s_szTitle);
			Put("hud\t%d\n", P3_ShowHUD() ? 1 : 0);

			const char* pTyped = g_pInterfaceMgr->GetMessageMgr()->P7Typed();
			if (pTyped)
			{
				char szTyped[128];

				CopyText(szTyped, pTyped, sizeof(szTyped));
				Put("typed\t%s\n", szTyped);
			}

			Put("health\t%d\t%d\n", (int)pStats->GetHealth(), (int)pStats->GetMaxHealth());
			Put("armor\t%d\t%d\n", (int)pStats->GetArmor(), (int)pStats->GetMaxArmor());
			PutKeys(pStats, pModel->GetWeaponId());
			PutWeapons(pStats, pModel);
			PutGoals(pStats->GetObjectives(), 0);
			PutGoals(pStats->GetCompletedObjectives(), 1);

			if (!strcmp(pMode, "talk"))
				for (i = 0; i < s_nChoices; i++)
					Put("choice\t%s\n", s_szChoices[i]);
			else
				s_nChoices = 0;
		}

		for (i = s_nLines > c_nLines ? s_nLines - c_nLines : 0; i < s_nLines; i++)
		{
			const Line& l = s_Lines[i % c_nLines];

			Put("line\t%d\t%d\t%s\n", l.nKind, l.nNumber, l.szText);
		}

		plat_PanelState(s_szState);
	}

	// Through IClientShell, where the engine calls them (public there).
	void PressKey(int nKey)
	{
		IClientShell* pShell = g_pGameClientShell;

		pShell->OnKeyDown(nKey, 1);
		pShell->OnKeyUp(nKey);
	}

	void DoCommand(int nCommand)
	{
		IClientShell* pShell = g_pGameClientShell;

		pShell->OnCommandOn(nCommand);
		pShell->OnCommandOff(nCommand);
	}

	void Touched(const char* pCommand)
	{
		const char*   pMode = Mode();
		const bool    bPlay = !strcmp(pMode, "play");
		CWeaponModel* pModel = g_pGameClientShell->GetWeaponModel();
		int           n;

		if (sscanf(pCommand, "weapon %d", &n) == 1)
		{
			if (bPlay && pModel && !pModel->IsDisabled() && g_pWeaponMgr->IsValidWeapon(n))
				DoCommand(g_pWeaponMgr->GetCommandId(n));
		}
		else if (sscanf(pCommand, "ammo %d", &n) == 1)
		{
			CPlayerStats* pStats = g_pGameClientShell->GetPlayerStats();

			if (bPlay && pModel && !pModel->IsDisabled() && g_pWeaponMgr->IsValidAmmoType(n) && pStats->GetAmmoCount(n) > 0)
				pModel->ChangeAmmo(n);
		}
		else if (sscanf(pCommand, "choice %d", &n) == 1)
		{
			if (!strcmp(pMode, "talk") && n >= 0 && n < s_nChoices)
			{
				int i;

				for (i = 0; i < s_nChoices; i++) PressKey(VK_UP);
				for (i = 0; i < n; i++) PressKey(VK_DOWN);
				PressKey(VK_RETURN);
			}
		}
		else if (!strcmp(pCommand, "holster"))
		{
			if (bPlay && pModel && !pModel->IsDisabled())
				DoCommand(COMMAND_ID_HOLSTER);
		}
		else if (sscanf(pCommand, "key %d", &n) == 1)
		{
			if (bPlay && pModel && n >= 1 && n <= c_nKeys && g_pWeaponMgr->IsValidWeapon(pModel->GetWeaponId()))
				SetKey(n, pModel->GetWeaponId());
		}
		else if (!strcmp(pCommand, "hud"))		// M-P3-24
		{
			WriteConsoleInt((char*)P3_HUDVar(), P3_ShowHUD() ? 0 : 1);
			g_pLTClient->WriteConfigFile("autoexec.cfg");
		}
		else if (!strcmp(pCommand, "save"))
		{
			if (bPlay)
				DoCommand(COMMAND_ID_QUICKSAVE);
		}
		else if (!strcmp(pCommand, "load"))
		{
			if (bPlay || !strcmp(pMode, "dead"))
				DoCommand(COMMAND_ID_QUICKLOAD);
		}
	}
}

void P7Panel_AddLine(P7PanelLine eKind, const char* pText)
{
	char szText[c_nLineLen];

	CopyText(szText, pText, sizeof(szText));

	if (!szText[0])
		return;

	Line& last = s_Lines[(s_nLines + c_nLines - 1) % c_nLines];

	if (s_nLines && last.nKind == eKind && !strcmp(last.szText, szText))
		return;

	Line& l = s_Lines[s_nLines % c_nLines];

	l.nKind = eKind;
	l.nNumber = s_nLines++;
	strcpy(l.szText, szText);
}

void P7Panel_SetTitle(const char* pText)
{
	CopyText(s_szTitle, pText, sizeof(s_szTitle));
}

void P7Panel_SetChoice(int nChoice, const char* pText)
{
	if (nChoice < 0 || nChoice >= c_nChoices)
		return;

	CopyText(s_szChoices[nChoice], pText, sizeof(s_szChoices[0]));
	s_nChoices = nChoice + 1;
}

void P7Panel_Update(float fFrameTime)
{
	char szCommand[80];
	int  nScreen = plat_PanelOn();

	if (!nScreen || !g_pInterfaceMgr || !g_pGameClientShell)
		return;

	if (nScreen != s_nScreen)
	{
		s_nScreen = nScreen;
		s_nPictures = 0;
		s_fWait = 0.0f;
	}

	while (plat_PanelCommand(szCommand, sizeof(szCommand)))
	{
		Touched(szCommand);
		s_fWait = 0.0f;
	}

	s_fWait -= fFrameTime;

	if (s_fWait > 0.0f)
		return;

	s_fWait = c_fEvery;
	PutState();
}

#endif // NOLF_NATIVE
