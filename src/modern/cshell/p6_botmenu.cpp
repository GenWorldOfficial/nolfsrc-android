// ----------------------------------------------------------------------- //
//
// MODULE  : p6_botmenu.cpp
//
// PURPOSE : Package P6 (MODERN.md), M-P6-19: the menu for multiplayer bots.
//
//           Everything in it is a console variable of the host's, which
//           p6_bots.cpp tells the server: so what is changed here in the
//           middle of a game counts at once.  A preset is only a set of
//           values for the sliders, and is never kept: the menu shows the
//           one the sliders are at.
//
//           The native port only (NOLF_NATIVE).
//
// ----------------------------------------------------------------------- //

#include "stdafx.h"

#ifdef NOLF_NATIVE

#include "FolderMgr.h"
#include "FolderCommands.h"
#include "ClientRes.h"
#include "InterfaceMgr.h"
#include "GameClientShell.h"
#include "WeaponMgr.h"
#include "CommonUtilities.h"
#include "p6_botwho.h"
#include "figure.h"
#include "cshell/p6_secret.h"
#include "cshell/p3_ui.h"
#include "cshell/p5_gameplay.h"
#include "cshell/p6_multiplayer.h"
#include "cshell/p6_botmenu.h"
#include "cres/p6.h"

extern CGameClientShell* g_pGameClientShell;

namespace
{
	enum
	{
		CMD_PRESET = FOLDER_CMD_CUSTOM + 1,
		CMD_EACH,
		CMD_BOT,
		CMD_NAME,
		CMD_FIGURE
	};

	// The sliders, whole numbers: the variable is so many times as much
	struct SliderIs
	{
		const char* pVar;
		float       fDefault, fUnit;
		int         nName, nHelp, nMin, nMax, nStep;
	};
	const SliderIs s_aSliders[CFolderBots::SLIDERS] =
	{
		{ "NetBots",          0.0f, 1.0f,   IDS_P6_BOTS_MANY,       IDS_P6_HELP_BOTS_MANY,       0, P6BOTS_MOST, 1 },
		{ "NetBotReaction",   0.5f, 0.001f, IDS_P6_BOTS_REACTION,   IDS_P6_HELP_BOTS_REACTION,   0, 2000, 100 },
		{ "NetBotSpread",     3.0f, 1.0f,   IDS_P6_BOTS_SPREAD,     IDS_P6_HELP_BOTS_SPREAD,     0, 12, 1 },
		{ "NetBotAggression", 1.0f, 0.01f,  IDS_P6_BOTS_AGGRESSION, IDS_P6_HELP_BOTS_AGGRESSION, 0, 200, 25 },
		{ "NetBotDives",      1.0f, 0.01f,  IDS_P6_BOTS_DIVES,      IDS_P6_HELP_BOTS_MOVES,      0, 300, 25 },
		{ "NetBotSlides",     1.0f, 0.01f,  IDS_P6_BOTS_SLIDES,     IDS_P6_HELP_BOTS_MOVES,      0, 300, 25 },
		{ "NetBotLeans",      1.0f, 0.01f,  IDS_P6_BOTS_LEANS,      IDS_P6_HELP_BOTS_MOVES,      0, 300, 25 },
		{ "NetBotLies",       1.0f, 0.01f,  IDS_P6_BOTS_LIES,       IDS_P6_HELP_BOTS_MOVES,      0, 300, 25 },
		{ "NetBotKicks",      1.0f, 0.01f,  IDS_P6_BOTS_KICKS,      IDS_P6_HELP_BOTS_MOVES,      0, 300, 25 },
		// (no preset says anything of this one)
		{ "NetBotsFollow",    1.0f, 1.0f,   IDS_P6_BOTS_FOLLOW,     IDS_P6_HELP_BOTS_FOLLOW,     0, 4, 1 },
	};

	// (sliders 1 to SKILLS - 1: a preset says nothing of how many)
	enum { PRESETS = 4 };
	const int s_aPresets[PRESETS][CFolderBots::SKILLS - 1] =
	{
		{ 1000, 6,  50,  50,  50,  50,  50,  50 },		// Easy
		{  500, 3, 100, 100, 100, 100, 100, 100 },		// Normal: the defaults
		{  200, 1, 150, 125, 100, 150, 100, 125 },		// Hard
		{  400, 2, 150, 300, 300, 200, 150, 200 },		// Acrobat
	};
	const int s_aPresetNames[PRESETS + 1] =
		{ IDS_P6_BOTS_EASY, IDS_P6_BOTS_NORMAL, IDS_P6_BOTS_HARD, IDS_P6_BOTS_ACROBAT, IDS_P6_BOTS_OWN };

	const char* BotVar(int nBot, const char* pWhat)
	{
		static char s_szVar[32];
		sprintf(s_szVar, "NetBot%d%s", nBot + 1, pWhat);
		return s_szVar;
	}

	// (only what is not as it was: autoexec.cfg does not fill with defaults)
	void WriteBot(int nBot, const char* pWhat, const char* pValue, const char* pDefault)
	{
		char* pVar = (char*)BotVar(nBot, pWhat);
		const char* pIs = P5_GetConsoleStr(pVar);
		if (strcmp(pIs[0] ? pIs : pDefault, pValue) != 0)
			WriteConsoleString(pVar, (char*)pValue);
	}

	void AddText(CCycleCtrl* pCtrl, const char* pText)
	{
		HSTRING hText = g_pLTClient->CreateString((char*)pText);
		pCtrl->AddString(hText);
		g_pLTClient->FreeString(hText);
	}

	int __cdecl ByName(const void* a, const void* b) { return strcmp((const char*)a, (const char*)b); }
}

// ----------------------------------------------------------------------- //
//	How many, and what they are like
// ----------------------------------------------------------------------- //

CFolderBots::CFolderBots()
{
	m_pPresetCtrl = LTNULL;
	memset(m_apSliders, 0, sizeof(m_apSliders));
	memset(m_anValues, 0, sizeof(m_anValues));
	memset(m_anWere, 0, sizeof(m_anWere));
	m_nPreset = m_nPresetWas = 1;
	m_bMakeRoom = LTFALSE;
}

LTBOOL CFolderBots::Build()
{
	int nGap = 250;

	CreateTitle(IDS_P6_TITLE_BOTS);
	if (g_pLayoutMgr->HasCustomValue(FOLDER_ID_BOTS, "ColumnWidth"))
		nGap = g_pLayoutMgr->GetFolderCustomInt(FOLDER_ID_BOTS, "ColumnWidth");
	nGap = P3_MenuLen(nGap);

	for (int i = 0; i < SKILLS; i++)
	{
		if (i == 1)
		{
			CToggleCtrl* pToggle = AddToggle(IDS_P6_BOTS_ROOM, IDS_P6_HELP_BOTS_ROOM, nGap, &m_bMakeRoom);
			pToggle->SetOnString(IDS_YES);
			pToggle->SetOffString(IDS_NO);
			AddOne(SKILLS);
			AddTextItem(IDS_P6_BOTS_EACH, CMD_EACH, IDS_P6_HELP_BOTS_EACH);

			m_pPresetCtrl = AddCycleItem(IDS_P6_BOTS_PRESET, IDS_P6_HELP_BOTS_PRESET, nGap - 25, 25, &m_nPreset);
			for (int n = 0; n <= PRESETS; n++)
				m_pPresetCtrl->AddString(s_aPresetNames[n]);
			m_pPresetCtrl->NotifyOnChange(CMD_PRESET, this);
		}
		AddOne(i);
	}

	if (!CBaseFolder::Build()) return LTFALSE;
	UseBack(LTTRUE, LTTRUE);
	return LTTRUE;
}

void CFolderBots::AddOne(int i)
{
	int nGap = 250, nWidth = 160;
	if (g_pLayoutMgr->HasCustomValue(FOLDER_ID_BOTS, "ColumnWidth"))
		nGap = g_pLayoutMgr->GetFolderCustomInt(FOLDER_ID_BOTS, "ColumnWidth");
	if (g_pLayoutMgr->HasCustomValue(FOLDER_ID_BOTS, "SliderWidth"))
		nWidth = g_pLayoutMgr->GetFolderCustomInt(FOLDER_ID_BOTS, "SliderWidth");

	const SliderIs& s = s_aSliders[i];
	m_apSliders[i] = AddSlider(s.nName, s.nHelp, P3_MenuLen(nGap), P3_MenuLen(nWidth), &m_anValues[i]);
	m_apSliders[i]->SetSliderRange(s.nMin, s.nMax);
	m_apSliders[i]->SetSliderIncrement(s.nStep);
	m_apSliders[i]->SetNumericDisplay(LTTRUE);
}

int CFolderBots::PresetNow()
{
	for (int n = 0; n < PRESETS; n++)
	{
		int i = 1;
		while (i < SKILLS && m_apSliders[i]->GetSliderPos() == s_aPresets[n][i - 1])
			i++;
		if (i == SKILLS)
			return n;
	}
	return PRESETS;
}

uint32 CFolderBots::OnCommand(uint32 dwCommand, uint32 dwParam1, uint32 dwParam2)
{
	switch (dwCommand)
	{
	case CMD_EACH:
		m_pFolderMgr->SetCurrentFolder(FOLDER_ID_BOT);
		return 1;

	case CMD_PRESET:
		{
			UpdateData();
			if (m_nPreset == m_nPresetWas)
				return 1;
			// ("your own" is nothing to choose: past it)
			if (m_nPreset >= PRESETS)
				m_nPreset = m_nPresetWas == 0 ? PRESETS - 1 : 0;
			m_nPresetWas = m_nPreset;
			for (int i = 1; i < SKILLS; i++)
				m_anValues[i] = s_aPresets[m_nPreset][i - 1];
			UpdateData(LTFALSE);
			return 1;
		}
	}
	return CBaseFolder::OnCommand(dwCommand, dwParam1, dwParam2);
}

LTBOOL CFolderBots::Render(HSURFACE hDestSurf)
{
	// (a slider tells nobody that it was moved)
	int nNow = PresetNow();
	if (nNow != m_nPresetWas)
	{
		UpdateData();
		m_nPreset = m_nPresetWas = nNow;
		UpdateData(LTFALSE);
	}
	return CBaseFolder::Render(hDestSurf);
}

void CFolderBots::OnFocus(LTBOOL bFocus)
{
	if (bFocus)
	{
		for (int i = 0; i < SLIDERS; i++)
		{
			const SliderIs& s = s_aSliders[i];
			int n = (int)(GetConsoleFloat((char*)s.pVar, s.fDefault) / s.fUnit + 0.5f);
			m_anValues[i] = n < s.nMin ? s.nMin : n > s.nMax ? s.nMax : n;
		}
		m_bMakeRoom = GetConsoleInt("NetBotsMakeRoom", 0) != 0;
		UpdateData(LTFALSE);
		for (int i = 0; i < SLIDERS; i++)
			m_anWere[i] = m_apSliders[i]->GetSliderPos();
		m_nPreset = m_nPresetWas = PresetNow();
		UpdateData(LTFALSE);
	}
	else
	{
		UpdateData();
		// (a value between two steps, typed in by hand, stays if nobody moves it)
		for (int i = 0; i < SLIDERS; i++)
		{
			if (m_anValues[i] != m_anWere[i])
				WriteConsoleFloat((char*)s_aSliders[i].pVar, m_anValues[i] * s_aSliders[i].fUnit);
		}
		WriteConsoleInt("NetBotsMakeRoom", m_bMakeRoom ? 1 : 0);
		g_pLTClient->WriteConfigFile("autoexec.cfg");
	}
	CBaseFolder::OnFocus(bFocus);
}

// ----------------------------------------------------------------------- //
//	Who each of them is
// ----------------------------------------------------------------------- //

CFolderBot::CFolderBot()
{
	m_pLabel = LTNULL;
	m_pEdit = LTNULL;
	m_pFigureCtrl = m_pWeaponCtrl = LTNULL;
	m_szName[0] = m_szOldName[0] = '\0';
	m_nFigures = m_nWeapons = 0;
	m_nPick = m_nBot = 0;
	m_nTeam = m_nFigure = m_nWeapon = 0;
}

LTBOOL CFolderBot::Build()
{
	int nGap = P3_MenuLen(130);

	CreateTitle(IDS_P6_TITLE_BOT);

	CCycleCtrl* pCycle = AddCycleItem(IDS_P6_BOT_WHICH, IDS_P6_HELP_BOT_WHICH, nGap - 25, 25, &m_nPick);
	for (int i = 0; i < P6BOTS_MOST; i++)
	{
		char szNumber[24];
		sprintf(szNumber, "%d of %d", i + 1, (int)P6BOTS_MOST);
		AddText(pCycle, szNumber);
	}
	pCycle->NotifyOnChange(CMD_BOT, this);

	m_pLabel = CreateTextItem(IDS_PLAYER_NAME, CMD_NAME, IDS_P6_HELP_BOT_NAME);
	m_pEdit = CreateEditCtrl(" ", CMD_NAME, LTNULL, m_szName, sizeof(m_szName), 25, LTTRUE);
	m_pEdit->EnableCursor();
	m_pEdit->Enable(LTFALSE);
	m_pEdit->SetAlignment(LTF_JUSTIFY_CENTER);
	CGroupCtrl* pGroup = AddGroup(P3_MenuLen(300), m_pLabel->GetHeight(), IDS_P6_HELP_BOT_NAME);
	LTIntPt offset(0, 0);
	pGroup->AddControl(m_pLabel, offset, LTTRUE);
	offset.x = nGap;
	pGroup->AddControl(m_pEdit, offset, LTFALSE);

	m_pFigureCtrl = AddCycleItem(IDS_PLAYER_MODEL, plat_FigureRead(LTNULL, 0, 0) > 0 ? IDS_P6_HELP_FIGURE : IDS_P6_HELP_BOT_FIGURE, nGap - 25, 25, &m_nFigure);
	m_pFigureCtrl->NotifyOnChange(CMD_FIGURE, this);

	pCycle = AddCycleItem(IDS_PLAYER_TEAM, IDS_P6_HELP_BOT_TEAM, nGap - 25, 25, &m_nTeam);
	pCycle->AddString(IDS_PLAYER_EITHER);
	pCycle->AddString(IDS_PLAYER_UNITY);
	pCycle->AddString(IDS_PLAYER_HARM);

	m_pWeaponCtrl = AddCycleItem(IDS_P6_BOT_WEAPON, IDS_P6_HELP_BOT_WEAPON, nGap - 25, 25, &m_nWeapon);

	if (!CBaseFolder::Build()) return LTFALSE;
	UseBack(LTTRUE, LTTRUE);
	return LTTRUE;
}

void CFolderBot::Term()
{
	if (m_pFigureCtrl)
		m_pFigureCtrl->RemoveAll();
	if (m_pWeaponCtrl)
		m_pWeaponCtrl->RemoveAll();
	CBaseFolder::Term();
}

// (as CFolderPlayer::BuildModelList)
void CFolderBot::ListFigures()
{
	m_pFigureCtrl->RemoveAll();
	m_nFigures = 0;

	FileEntry* pFiles = g_pLTClient->GetFileList("chars\\models\\multi");
	for (FileEntry* p = pFiles; p && m_nFigures < MOST_FIGURES; p = p->m_pNext)
	{
		char szTemp[128], szTag[128];
		if (p->m_Type != TYPE_FILE)
			continue;
		SAFE_STRCPY(szTemp, p->m_pBaseFilename);
		strupr(szTemp);
		char* pEnd = strstr(szTemp, "_MULTI.ABC");
		if (!pEnd)
			continue;
		*pEnd = '\0';
		SAFE_STRCPY(szTag, szTemp);
		_strlwr(szTag);
		char* pStyle = strchr(szTemp, '_');
		if (!pStyle || !g_pModelButeMgr->GetButeMgr()->Exist(szTag))
			continue;
		*pStyle = ',';
		SAFE_STRCPY(m_aszFigures[m_nFigures], szTemp);
		m_nFigures++;
	}
	if (pFiles)
		g_pLTClient->FreeFileList(pFiles);

	const bool bRunner = plat_FigureRead(LTNULL, 0, 0) > 0 && P6Secret_Open();		// M-P6-23
	m_pFigureCtrl->SetHelpID(bRunner ? IDS_P6_HELP_FIGURE : IDS_P6_HELP_BOT_FIGURE);
	if (bRunner && m_nFigures < MOST_FIGURES)
	{
		SAFE_STRCPY(m_aszFigures[m_nFigures], FIGURE_NAME);		// M-P6-20
		m_nFigures++;
	}
	qsort(m_aszFigures, m_nFigures, sizeof(m_aszFigures[0]), ByName);
	for (int i = 0; i < m_nFigures; i++)
		AddText(m_pFigureCtrl, m_aszFigures[i]);
}

// The ones a bot can use (P6BotFight), among those a game may start with
void CFolderBot::ListWeapons()
{
	m_pWeaponCtrl->RemoveAll();
	m_nWeapons = 0;
	m_pWeaponCtrl->AddString(IDS_P6_BOT_ANYWEAPON);
	for (int n = g_pWeaponMgr->GetFirstWeaponCommandId() + 1; n <= g_pWeaponMgr->GetLastWeaponCommandId() && m_nWeapons < MOST_WEAPONS; n++)
	{
		WEAPON* pWeapon = g_pWeaponMgr->GetWeapon(g_pWeaponMgr->GetWeaponId(n));
		AMMO*   pAmmo = pWeapon ? g_pWeaponMgr->GetAmmo(pWeapon->nDefaultAmmoType) : LTNULL;
		if (!pAmmo || !pWeapon->bCanBeDefault || pWeapon->bGadget || pAmmo->eType != VECTOR || pWeapon->nRange <= 1000)
			continue;
		m_pWeaponCtrl->AddString(pWeapon->nNameId);
		m_anWeapons[m_nWeapons++] = pWeapon->nId;
	}
}

void CFolderBot::Load()
{
	const char* p = P5_GetConsoleStr((char*)BotVar(m_nBot, "Name"));
	SAFE_STRCPY(m_szName, p[0] ? p : c_aP6BotNames[m_nBot]);

	m_nTeam = GetConsoleInt((char*)BotVar(m_nBot, "Team"), TEAM_AUTO);
	if (m_nTeam != TEAM_1 && m_nTeam != TEAM_2)
		m_nTeam = TEAM_AUTO;

	m_nFigure = 0;
	p = P5_GetConsoleStr((char*)BotVar(m_nBot, "Figure"));
	for (int nTry = 0; nTry < 2; nTry++, p = c_aP6BotFigures[m_nBot])
	{
		int i = 0;
		while (i < m_nFigures && stricmp(p, m_aszFigures[i]) != 0)
			i++;
		if (i < m_nFigures)
		{
			m_nFigure = i;
			break;
		}
	}

	m_nWeapon = 0;
	p = P5_GetConsoleStr((char*)BotVar(m_nBot, "Weapon"));
	for (int i = 0; i < m_nWeapons; i++)
	{
		if (stricmp(p, g_pWeaponMgr->GetWeapon(m_anWeapons[i])->szName) == 0)
			m_nWeapon = i + 1;
	}
	UpdateData(LTFALSE);
}

void CFolderBot::Save()
{
	char szTeam[8];
	sprintf(szTeam, "%d", m_nTeam);
	WriteBot(m_nBot, "Name", m_szName, c_aP6BotNames[m_nBot]);
	if (m_nFigure >= 0 && m_nFigure < m_nFigures)
		WriteBot(m_nBot, "Figure", m_aszFigures[m_nFigure], c_aP6BotFigures[m_nBot]);
	if (m_nTeam != GetConsoleInt((char*)BotVar(m_nBot, "Team"), TEAM_AUTO))
		WriteConsoleString((char*)BotVar(m_nBot, "Team"), szTeam);
	WriteBot(m_nBot, "Weapon", m_nWeapon > 0 && m_nWeapon <= m_nWeapons ? g_pWeaponMgr->GetWeapon(m_anWeapons[m_nWeapon - 1])->szName :
		P6BOTS_ANYWEAPON, P6BOTS_ANYWEAPON);
}

void CFolderBot::Typed()
{
	SetCapture(LTNULL);
	P6_Typing(LTFALSE);
	m_pEdit->UpdateData();

	// (it goes through the console, in quotes; and nobody is without a name)
	char* pTo = m_szName;
	for (char* p = m_szName; *p; p++)
	{
		if (*p != '"' && (*p != ' ' || pTo != m_szName))
			*pTo++ = *p;
	}
	*pTo = '\0';
	FilterFormatChars(m_szName);
	if (!m_szName[0])
		SAFE_STRCPY(m_szName, c_aP6BotNames[m_nBot]);
	m_pEdit->UpdateData(LTFALSE);

	m_pEdit->SetColor(m_hNonSelectedColor, m_hNonSelectedColor, m_hNonSelectedColor);
	m_pEdit->Select(LTFALSE);
	m_pLabel->Select(LTTRUE);
	ForceMouseUpdate();
}

uint32 CFolderBot::OnCommand(uint32 dwCommand, uint32 dwParam1, uint32 dwParam2)
{
	switch (dwCommand)
	{
	case CMD_BOT:
		UpdateData();
		if (m_nPick != m_nBot)
		{
			Save();
			m_nBot = m_nPick;
			Load();
			ShowFigure();
		}
		return 1;

	case CMD_FIGURE:
		UpdateData();
		ShowFigure();
		return 1;

	case CMD_NAME:
		if (GetCapture())
		{
			Typed();
		}
		else
		{
			SAFE_STRCPY(m_szOldName, m_szName);
			SetCapture(m_pEdit);
			P6_Typing(LTTRUE);		// M-P6-16
			m_pEdit->SetColor(m_hSelectedColor, m_hSelectedColor, m_hSelectedColor);
			m_pEdit->Select(LTTRUE);
			m_pLabel->Select(LTFALSE);
		}
		return 1;
	}
	return CBaseFolder::OnCommand(dwCommand, dwParam1, dwParam2);
}

void CFolderBot::Escape()
{
	if (GetCapture())
	{
		SAFE_STRCPY(m_szName, m_szOldName);
		m_pEdit->UpdateData(LTFALSE);
		Typed();
	}
	else
		CBaseFolder::Escape();
}

LTBOOL CFolderBot::OnLButtonUp(int x, int y)
{
	return GetCapture() ? m_pEdit->OnEnter() : CBaseFolder::OnLButtonUp(x, y);
}

LTBOOL CFolderBot::OnRButtonUp(int x, int y)
{
	if (GetCapture())
	{
		Escape();
		return LTTRUE;
	}
	return CBaseFolder::OnRButtonUp(x, y);
}

void CFolderBot::OnFocus(LTBOOL bFocus)
{
	if (bFocus)
	{
		ListFigures();
		ListWeapons();
		Load();
	}
	else
	{
		if (GetCapture())
			Escape();
		UpdateData();
		Save();
		g_pLTClient->FreeUnusedModels();
		g_pLTClient->WriteConfigFile("autoexec.cfg");
	}
	CBaseFolder::OnFocus(bFocus);
}

void CFolderBot::CreateInterfaceSFX()
{
	ShowFigure();
	CBaseFolder::CreateInterfaceSFX();
}

// He stands beside the list, where a player's own figure does in his menu
// (CFolderPlayer::CreatePlayerModel; the places are that page's).
void CFolderBot::ShowFigure()
{
	const eFolderID eLike = FOLDER_ID_PLAYER;
	HOBJECT hCamera = g_pGameClientShell->GetInterfaceCamera();
	if (!hCamera || m_nFigure < 0 || m_nFigure >= m_nFigures)
		return;

	char szModel[64], szTag[64], szAnim[128], szFile[128], szSkin[256], szHead[256];
	const bool bFigure = Figure_Is(m_aszFigures[m_nFigure]);	// M-P6-20
	SAFE_STRCPY(szModel, bFigure ? FIGURE_BASE : m_aszFigures[m_nFigure]);
	SAFE_STRCPY(szTag, szModel);
	char* pStyle = strchr(szModel, ',');
	*pStyle++ = '\0';
	*strchr(szTag, ',') = '_';
	_strlwr(szTag);

	const char* pFile = g_pModelButeMgr->GetMultiModelFilename(g_pModelButeMgr->GetModelId(szModel), g_pModelButeMgr->GetStyle(pStyle));
	if (!pFile)
		return;
	SAFE_STRCPY(szFile, pFile);
	SAFE_STRCPY(szSkin, (const char*)g_pModelButeMgr->GetButeMgr()->GetString(szTag, "Skin0"));
	SAFE_STRCPY(szHead, (const char*)g_pModelButeMgr->GetButeMgr()->GetString(szTag, "Head0"));
	if (bFigure)
	{
		SAFE_STRCPY(szSkin, "Default," FIGURE_SKIN);
		SAFE_STRCPY(szHead, "Default," FIGURE_HEAD);
	}
	char* pSkin = strchr(szSkin, ',');
	char* pHead = strchr(szHead, ',');
	if (!pSkin || !pHead)
		return;

	LTVector   vPos, vU, vR, vF;
	LTRotation rRot;
	g_pLTClient->GetObjectPos(hCamera, &vPos);
	g_pLTClient->GetObjectRotation(hCamera, &rRot);
	g_pLTClient->GetRotationVectors(&rRot, &vU, &vR, &vF);
	LTVector vAt = g_pLayoutMgr->GetFolderCustomVector(eLike, "CharPos");
	float    fScale = g_pLayoutMgr->GetFolderCustomFloat(eLike, "CharScale");
	g_pLTClient->RotateAroundAxis(&rRot, &vU, MATH_PI + DEG2RAD(g_pLayoutMgr->GetFolderCustomFloat(eLike, "CharRotation")));
	vPos += vF * vAt.z + vR * vAt.x + vU * vAt.y;

	BSCREATESTRUCT bcs;
	bcs.vPos = vPos;
	bcs.rRot = rRot;
	VEC_SET(bcs.vInitialScale, fScale, fScale, fScale);
	VEC_SET(bcs.vFinalScale, fScale, fScale, fScale);
	VEC_SET(bcs.vInitialColor, 1.0f, 1.0f, 1.0f);
	VEC_SET(bcs.vFinalColor, 1.0f, 1.0f, 1.0f);
	bcs.bUseUserColors = LTTRUE;
	bcs.pFilename = szFile;
	bcs.pSkin = pSkin + 1;
	bcs.pSkin2 = pHead + 1;
	bcs.dwFlags = FLAG_VISIBLE | FLAG_FOGDISABLE | FLAG_NOLIGHT;
	bcs.nType = OT_MODEL;
	bcs.fInitialAlpha = 1.0f;
	bcs.fFinalAlpha = 1.0f;
	bcs.fLifeTime = 1000000.0f;
	bcs.bLoop = LTTRUE;

	if (!m_CharSFX.Init(&bcs))
		return;
	m_CharSFX.CreateObject(g_pLTClient);
	g_pInterfaceMgr->AddInterfaceSFX(&m_CharSFX, IFX_WORLD);
	if (!m_CharSFX.GetObject())
		return;
	g_pLayoutMgr->GetFolderCustomString(eLike, "CharAnim", szAnim, sizeof(szAnim));
	HMODELANIM hAnim = g_pLTClient->GetAnimIndex(m_CharSFX.GetObject(), szAnim);
	if (hAnim != -1)
		g_pLTClient->SetModelAnimation(m_CharSFX.GetObject(), hAnim);

	// What belongs to him: a hat, glasses
	ClearAttachFX();
	int aReq[MAX_INT_ATTACHMENTS];
	int nReq = g_pAttachButeMgr->GetRequirementIDs(szModel, pStyle, aReq, MAX_INT_ATTACHMENTS);
	for (int i = 0; i < nReq; i++)
	{
		INT_ATTACH acs;
		CString    sSocket = g_pAttachButeMgr->GetRequirementSocket(aReq[i]);
		acs.fScale = fScale;
		acs.nAttachmentID = g_pAttachButeMgr->GetRequirementAttachment(aReq[i]);
		acs.pszSocket = (char*)(LPCTSTR)sSocket;
		CreateAttachFX(&acs);
	}
}

#endif // NOLF_NATIVE
