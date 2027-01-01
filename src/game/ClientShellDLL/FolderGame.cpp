// FolderGame.cpp: implementation of the CFolderGame class.
//
//////////////////////////////////////////////////////////////////////
#include "stdafx.h"
#include "FolderGame.h"
#include "FolderMgr.h"
#include "FolderCommands.h"
#include "ClientRes.h"

#include "GameClientShell.h"
#include "GameSettings.h"
#ifdef NOLFSRC_MODERN
// M-P5-12, M-P5-19: quick switch and crouch toggle strings
#include "cres/p5.h"
#include "cres/p1.h"
#include "cshell/p3_ui.h"
#include "cshell/p8_vr.h"
#endif


namespace
{
	int kGap = 0;
	int kWidth = 0;
}

#ifdef NOLF_NATIVE
// M-P1-43: in a headset at a PC the settings are others than those the launcher reads
extern "C" int plat_Handheld();
static LTBOOL Updates() { return !P8VR_On() || plat_Handheld(); }
#endif

extern VarTrack	g_vtSubtitles;
extern VarTrack g_vtHUDLayout;

//////////////////////////////////////////////////////////////////////
// Construction/Destruction
//////////////////////////////////////////////////////////////////////

CFolderGame::CFolderGame()
{
	m_nDifficulty = 2;
    m_nSubtitles  = 0;
    m_bGore = LTFALSE;
	m_bFadeBodies = LTFALSE;
	m_bAlwaysRun = LTTRUE;
	m_nLayout = 0;
	m_nHeadBob = 0;
	m_nWeaponSway = 0;
	m_nPickupMsgDur = 0;
	m_bObjMessages = LTTRUE;
#ifdef NOLFSRC_MODERN
	// M-P5-12
	m_bQuickSwitch = LTFALSE;
	// M-P5-19
	m_bCrouchToggle = LTFALSE;
	// M-P5-20
	m_bLeanToggle = LTTRUE;
	m_nBlood = 100;
	m_nMagazines = 120;
	m_nHandling = 100;
	m_bUpdates = LTTRUE;
#endif

}

CFolderGame::~CFolderGame()
{

}

// Build the folder
LTBOOL CFolderGame::Build()
{

	CreateTitle(IDS_TITLE_GAME_OPTIONS);
	CGameSettings* pSettings = g_pInterfaceMgr->GetSettings();

	if (g_pLayoutMgr->HasCustomValue(FOLDER_ID_GAME,"ColumnWidth"))
		kGap = g_pLayoutMgr->GetFolderCustomInt(FOLDER_ID_GAME,"ColumnWidth");
	if (g_pLayoutMgr->HasCustomValue(FOLDER_ID_GAME,"SliderWidth"))
		kWidth = g_pLayoutMgr->GetFolderCustomInt(FOLDER_ID_GAME,"SliderWidth");
#ifdef NOLFSRC_MODERN
	// M-P3-03: the columns scale with the menu page
	kGap = P3_MenuLen(kGap);
	kWidth = P3_MenuLen(kWidth);
#endif

	//crosshair menu
	AddTextItem(IDS_CONTROLS_CROSSHAIR, FOLDER_CMD_CROSSHAIR, IDS_HELP_CROSSHAIRMENU);

	CCycleCtrl *pCycle = AddCycleItem(IDS_DISPLAY_SUBTITLES,IDS_HELP_SUBTITLES,kGap-25,25,&m_nSubtitles);
	pCycle->AddString(IDS_OFF);
	pCycle->AddString(IDS_ON);

	if (pSettings && pSettings->IsGoreAllowed())
	{
		CToggleCtrl *pGore = AddToggle(IDS_DISPLAY_GORE,IDS_HELP_GORE,kGap,&m_bGore);
		pGore->SetOnString(IDS_ON);
		pGore->SetOffString(IDS_OFF);
#ifdef NOLF_NATIVE
		// M-P5-24
		CSliderCtrl *pBlood=AddSlider(IDS_P5_BLOOD, IDS_P5_HELP_BLOOD, kGap, kWidth, &m_nBlood);
		pBlood->SetSliderRange(0, 300);
		pBlood->SetSliderIncrement(25);
		pBlood->SetNumericDisplay(LTTRUE);
#endif
	}

#ifdef NOLF_NATIVE
	// M-P8-16
	if (P8VR_On())
	{
		CSliderCtrl *pMagazines=AddSlider(IDS_P8_MAGAZINES, IDS_P8_HELP_MAGAZINES, kGap, kWidth, &m_nMagazines);
		pMagazines->SetSliderRange(30, 600);
		pMagazines->SetSliderIncrement(30);
		pMagazines->SetNumericDisplay(LTTRUE);
		// M-P8-28
		CSliderCtrl *pHandling=AddSlider(IDS_P8_SOUNDS, IDS_P8_HELP_SOUNDS, kGap, kWidth, &m_nHandling);
		pHandling->SetSliderRange(0, 200);
		pHandling->SetSliderIncrement(10);
		pHandling->SetNumericDisplay(LTTRUE);
	}
#endif

	CToggleCtrl *pFadeBodies = AddToggle(IDS_FADEBODIES,IDS_HELP_FADEBODIES,kGap,&m_bFadeBodies);
	pFadeBodies->SetOnString(IDS_YES);
	pFadeBodies->SetOffString(IDS_NO);

	//always run
	CToggleCtrl* pToggle = AddToggle(IDS_ADVCONTROLS_RUNLOCK, IDS_HELP_RUNLOCK, kGap, &m_bAlwaysRun );
	pToggle->SetOnString(IDS_YES);
	pToggle->SetOffString(IDS_NO);

#ifdef NOLFSRC_MODERN
	// M-P5-19: crouch toggle
	pToggle = AddToggle(IDS_P5_CROUCHTOGGLE, IDS_P5_HELP_CROUCHTOGGLE, kGap, &m_bCrouchToggle );
	pToggle->SetOnString(IDS_YES);
	pToggle->SetOffString(IDS_NO);

	// M-P5-20: lean toggle
	pToggle = AddToggle(IDS_P5_LEANTOGGLE, IDS_P5_HELP_LEANTOGGLE, kGap, &m_bLeanToggle );
	pToggle->SetOnString(IDS_YES);
	pToggle->SetOffString(IDS_NO);
#endif

	// Add the Difficulty option
	m_pDifficultyCtrl = AddCycleItem(IDS_DIFFICULTY,IDS_HELP_DIFFICULTY,kGap-25,25,&m_nDifficulty);
	m_pDifficultyCtrl->AddString(IDS_NEW_EASY);
	m_pDifficultyCtrl->AddString(IDS_NEW_MEDIUM);
	m_pDifficultyCtrl->AddString(IDS_NEW_HARD);
	m_pDifficultyCtrl->AddString(IDS_NEW_INSANE);

#ifndef NOLFSRC_MODERN	// M-P3-25: with the HUD's size, in Interface options
	pCycle = AddCycleItem(IDS_HUDLAYOUT,IDS_HELP_HUDLAYOUT,kGap-25,25,&m_nLayout);
	for (int hl = 0; hl < g_pLayoutMgr->GetNumHUDLayouts(); hl++)
	{
		pCycle->AddString(g_pLayoutMgr->GetLayoutName(hl));
	}
#endif

	CSliderCtrl *pSlider=AddSlider(IDS_HEADBOB, IDS_HELP_HEADBOB, kGap, kWidth, &m_nHeadBob);
	pSlider->SetSliderRange(0, 10);
	pSlider->SetSliderIncrement(1);

	pSlider=AddSlider(IDS_WEAPONSWAY, IDS_HELP_WEAPONSWAY, kGap, kWidth, &m_nWeaponSway);
	pSlider->SetSliderRange(0, 10);
	pSlider->SetSliderIncrement(1);

	pSlider=AddSlider(IDS_PICKUP_MSG_DUR, IDS_HELP_PICKUP_MSG_DUR, kGap, kWidth, &m_nPickupMsgDur);
	pSlider->SetSliderRange(0, 10);
	pSlider->SetSliderIncrement(1);

	pToggle = AddToggle(IDS_OBJECTIVE_MSGS, IDS_HELP_OBJECTIVE_MSGS, kGap, &m_bObjMessages );
	pToggle->SetOnString(IDS_YES);
	pToggle->SetOffString(IDS_NO);

#ifdef NOLFSRC_MODERN
	// M-P5-12: quick switch
	pToggle = AddToggle(IDS_P5_QUICKSWITCH, IDS_P5_HELP_QUICKSWITCH, kGap, &m_bQuickSwitch );
	pToggle->SetOnString(IDS_YES);
	pToggle->SetOffString(IDS_NO);
#endif
#ifdef NOLF_NATIVE
	// M-P1-43
	if (Updates())
	{
		pToggle = AddToggle(IDS_P1_UPDATES, IDS_P1_HELP_UPDATES, kGap, &m_bUpdates );
		pToggle->SetOnString(IDS_YES);
		pToggle->SetOffString(IDS_NO);
	}
#endif
	// Make sure to call the base class
	if (! CBaseFolder::Build()) return LTFALSE;

	UseBack(LTTRUE,LTTRUE);
	return LTTRUE;
}

uint32 CFolderGame::OnCommand(uint32 dwCommand, uint32 dwParam1, uint32 dwParam2)
{
	switch(dwCommand)
	{
	case FOLDER_CMD_CROSSHAIR:
		{
			m_pFolderMgr->SetCurrentFolder(FOLDER_ID_CROSSHAIR);
			break;
		}
	default:
		return CBaseFolder::OnCommand(dwCommand,dwParam1,dwParam2);
	}
	return 1;
};

void CFolderGame::OnFocus(LTBOOL bFocus)
{
	CGameSettings *pSettings = g_pInterfaceMgr->GetSettings();
	if (bFocus)
	{
	
		m_bGore = pSettings->Gore();
		m_nDifficulty = g_pGameClientShell->GetDifficulty();
		m_bFadeBodies = g_pGameClientShell->GetFadeBodies();
		m_nSubtitles = (int)g_vtSubtitles.GetFloat();
		m_bAlwaysRun = pSettings->RunLock();

		m_nLayout = (int)g_vtHUDLayout.GetFloat();

		m_nHeadBob = (int)(10.0f * GetConsoleFloat("HeadBob",1.0f));
		m_nWeaponSway = (int)(10.0f * GetConsoleFloat("WeaponSway",1.0f));
		m_nPickupMsgDur = (int)(2.0f * GetConsoleFloat("PickupMessageDuration",5.0f));
		m_bObjMessages = ( GetConsoleInt("ObjectiveMessages",1) > 0 );
#ifdef NOLFSRC_MODERN
		// M-P5-12
		m_bQuickSwitch = ( GetConsoleInt("QuickSwitch",0) > 0 );
		// M-P5-19
		m_bCrouchToggle = ( GetConsoleInt("CrouchToggle",0) > 0 );
		// M-P5-20
		m_bLeanToggle = ( GetConsoleInt("LeanToggle",1) > 0 );
		m_bUpdates = ( GetConsoleInt("UpdateCheck",1) > 0 );
		m_nBlood = (int)(100.0f * GetConsoleFloat("BloodAmount",1.0f) + 0.5f);
		m_nMagazines = (int)GetConsoleFloat("VRMagazineTime",120.0f);
		m_nMagazines = m_nMagazines < 30 ? 30 : m_nMagazines > 600 ? 600 : m_nMagazines;
		m_nHandling = (int)(GetConsoleFloat("VRHandlingSounds",100.0f) + 0.5f);
		m_nHandling = m_nHandling < 0 ? 0 : m_nHandling > 200 ? 200 : m_nHandling;
#endif

        UpdateData(LTFALSE);
	}
	else
	{
		UpdateData();

		pSettings->SetBoolVar("Gore",m_bGore);
		g_vtSubtitles.WriteFloat((LTFLOAT)m_nSubtitles);
#ifndef NOLFSRC_MODERN
		g_vtHUDLayout.WriteFloat((LTFLOAT)m_nLayout);
#endif
		WriteConsoleInt("Difficulty",m_nDifficulty);
		g_pGameClientShell->SetDifficulty((GameDifficulty)m_nDifficulty);
		WriteConsoleInt("FadeBodies",(int)m_bFadeBodies);
		g_pGameClientShell->SetFadeBodies(m_bFadeBodies);
		pSettings->SetBoolVar("RunLock",m_bAlwaysRun);

		WriteConsoleFloat("HeadBob",((LTFLOAT)m_nHeadBob / 10.0f));
		WriteConsoleFloat("WeaponSway",((LTFLOAT)m_nWeaponSway / 10.0f));
		WriteConsoleFloat("PickupMessageDuration",((LTFLOAT)m_nPickupMsgDur / 2.0f));
		WriteConsoleInt("ObjectiveMessages",m_bObjMessages);
#ifdef NOLFSRC_MODERN
		// M-P5-12
		WriteConsoleInt("QuickSwitch",(int)m_bQuickSwitch);
		// M-P5-19
		WriteConsoleInt("CrouchToggle",(int)m_bCrouchToggle);
		// M-P5-20
		WriteConsoleInt("LeanToggle",(int)m_bLeanToggle);
#ifdef NOLF_NATIVE
		if (Updates())
			WriteConsoleInt("UpdateCheck",(int)m_bUpdates);
		WriteConsoleFloat("BloodAmount",(LTFLOAT)m_nBlood / 100.0f);
		if (P8VR_On())
		{
			WriteConsoleFloat("VRMagazineTime",(LTFLOAT)m_nMagazines);
			WriteConsoleFloat("VRHandlingSounds",(LTFLOAT)m_nHandling);
		}
#endif
#endif

		g_pLTClient->WriteConfigFile("autoexec.cfg");


	}
	CBaseFolder::OnFocus(bFocus);
}


