// p7_foldercontroller.cpp -- the Controller options folder (MODERN.md,
// M-P7-06): the right stick's look speed and direction, both sticks' dead
// zones (cshell/p7_pad.cpp reads them), and the controller's default
// buttons back (defctrls.cfg's ##gamepad lines; the keyboard's and the
// mouse's are left alone). The buttons themselves are bound in Controls'
// Customize, like any key.

#include "stdafx.h"
#include "FolderMgr.h"
#include "FolderCommands.h"
#include "ClientRes.h"
#include "InterfaceMgr.h"
#include "cshell/p3_ui.h"
#include "cshell/p7_pad.h"
#include "cshell/p8_vr.h"
#include "cshell/p7_foldercontroller.h"

namespace
{
	int kGap = 250;
	int kWidth = 160;

	void ConfirmCallBack(LTBOOL bReturn, void* pData)
	{
		CFolderController* pFolder = (CFolderController*)pData;
		if (pFolder)
			pFolder->ConfirmRestore(bReturn);
	}

	int Percent(const char* pVar, float fDefault)
	{
		return (int)(100.0f * GetConsoleFloat((char*)pVar, fDefault) + 0.5f);
	}
}

CFolderController::CFolderController()
{
	m_nLookSpeed = 100;
	m_bZoomHold = LTTRUE;
	m_bGyro = LTTRUE;
	m_nGyroSpeed = 150;
	m_nRumble = 100;
	m_bGripToggle = LTFALSE;
	m_bHandReload = LTTRUE;
	m_bSmoothTurn = LTTRUE;
	m_nTurnSpeed = 120;
	m_nGunTilt = 0;
	m_nSteady = 100;
	m_bInvertLook = LTFALSE;
	m_nLookDeadZone = 15;
	m_nMoveDeadZone = 20;
}

CFolderController::~CFolderController()
{
}

LTBOOL CFolderController::Build()
{
	CreateTitle(IDS_P7_TITLE_CONTROLLER);

	if (g_pLayoutMgr->HasCustomValue(FOLDER_ID_CONTROLLER,"ColumnWidth"))
		kGap = g_pLayoutMgr->GetFolderCustomInt(FOLDER_ID_CONTROLLER,"ColumnWidth");
	if (g_pLayoutMgr->HasCustomValue(FOLDER_ID_CONTROLLER,"SliderWidth"))
		kWidth = g_pLayoutMgr->GetFolderCustomInt(FOLDER_ID_CONTROLLER,"SliderWidth");
	kGap = P3_MenuLen(kGap);
	kWidth = P3_MenuLen(kWidth);

	CSliderCtrl *pSlider;
	CToggleCtrl *pToggle;
#ifdef NOLF_NATIVE
	if (P8VR_On())			// M-P8-01: the head looks, the stick turns
	{
		// M-P8-22: the world, and the hands and guns in it
		pSlider = AddSlider(IDS_P7_VRWORLD, IDS_P7_HELP_VRWORLD, kGap, kWidth, &m_nWorld);
		pSlider->SetSliderRange(70, 150);
		pSlider->SetSliderIncrement(5);
		pSlider->SetNumericDisplay(LTTRUE);

		pToggle = AddToggle(IDS_P7_VRSMOOTH, IDS_P7_HELP_VRSMOOTH, kGap, &m_bSmoothTurn);
		pToggle->SetOnString(IDS_YES);
		pToggle->SetOffString(IDS_NO);

		pSlider = AddSlider(IDS_P7_VRTURN, IDS_P7_HELP_VRTURN, kGap, kWidth, &m_nTurnSpeed);
		pSlider->SetSliderRange(30, 300);
		pSlider->SetSliderIncrement(10);
		pSlider->SetNumericDisplay(LTTRUE);
	}
	else
#endif
	{
	pSlider = AddSlider(IDS_P7_LOOK_SPEED, IDS_P7_HELP_LOOK_SPEED, kGap, kWidth, &m_nLookSpeed);
	pSlider->SetSliderRange(25, 300);
	pSlider->SetSliderIncrement(25);
	pSlider->SetNumericDisplay(LTTRUE);

	pToggle = AddToggle(IDS_P7_INVERT_LOOK, IDS_P7_HELP_INVERT_LOOK, kGap, &m_bInvertLook);
	pToggle->SetOnString(IDS_YES);
	pToggle->SetOffString(IDS_NO);
	}

#ifdef NOLF_NATIVE
	// M-P5-40
	pToggle = AddToggle(IDS_P7_ZOOMHOLD, IDS_P7_HELP_ZOOMHOLD, kGap, &m_bZoomHold);
	pToggle->SetOnString(IDS_YES);
	pToggle->SetOffString(IDS_NO);

	// M-P8-06: a headset's controllers instead of a handheld's gyroscope
	if (P8VR_On())
	{
		pToggle = AddToggle(IDS_P7_VRGRIP, IDS_P7_HELP_VRGRIP, kGap, &m_bGripToggle);
		pToggle->SetOnString(IDS_YES);
		pToggle->SetOffString(IDS_NO);

		pToggle = AddToggle(IDS_P7_VRRELOAD, IDS_P7_HELP_VRRELOAD, kGap, &m_bHandReload);
		pToggle->SetOnString(IDS_YES);
		pToggle->SetOffString(IDS_NO);

		pSlider = AddSlider(IDS_P7_VRTILT, IDS_P7_HELP_VRTILT, kGap, kWidth, &m_nGunTilt);
		pSlider->SetSliderRange(-30, 30);
		pSlider->SetSliderIncrement(2);
		pSlider->SetNumericDisplay(LTTRUE);

		pSlider = AddSlider(IDS_P7_VRSTEADY, IDS_P7_HELP_VRSTEADY, kGap, kWidth, &m_nSteady);
		pSlider->SetSliderRange(0, 300);
		pSlider->SetSliderIncrement(25);
		pSlider->SetNumericDisplay(LTTRUE);
	}
	else
	{
	// M-P7-12
	pToggle = AddToggle(IDS_P7_GYRO, IDS_P7_HELP_GYRO, kGap, &m_bGyro);
	pToggle->SetOnString(IDS_ON);
	pToggle->SetOffString(IDS_OFF);

	pSlider = AddSlider(IDS_P7_GYRO_SPEED, IDS_P7_HELP_GYRO_SPEED, kGap, kWidth, &m_nGyroSpeed);
	pSlider->SetSliderRange(25, 400);
	pSlider->SetSliderIncrement(25);
	pSlider->SetNumericDisplay(LTTRUE);
	}

	// M-P7-16
	pSlider = AddSlider(IDS_P7_RUMBLE, IDS_P7_HELP_RUMBLE, kGap, kWidth, &m_nRumble);
	pSlider->SetSliderRange(0, 100);
	pSlider->SetSliderIncrement(10);
	pSlider->SetNumericDisplay(LTTRUE);
#endif

#ifdef NOLF_NATIVE
	if (!P8VR_On())
#endif
	{
	pSlider = AddSlider(IDS_P7_LOOK_DEADZONE, IDS_P7_HELP_LOOK_DEADZONE, kGap, kWidth, &m_nLookDeadZone);
	pSlider->SetSliderRange(0, 50);
	pSlider->SetSliderIncrement(5);
	pSlider->SetNumericDisplay(LTTRUE);

	}

	pSlider = AddSlider(IDS_P7_MOVE_DEADZONE, IDS_P7_HELP_MOVE_DEADZONE, kGap, kWidth, &m_nMoveDeadZone);
	pSlider->SetSliderRange(0, 50);
	pSlider->SetSliderIncrement(5);
	pSlider->SetNumericDisplay(LTTRUE);

	AddTextItem(IDS_P7_RESTORE, FOLDER_CMD_RESET_DEFAULTS, IDS_P7_HELP_RESTORE);

	// Make sure to call the base class
	if (!CBaseFolder::Build()) return LTFALSE;

	UseBack(LTTRUE, LTTRUE);
	return LTTRUE;
}

uint32 CFolderController::OnCommand(uint32 dwCommand, uint32 dwParam1, uint32 dwParam2)
{
	if (dwCommand == FOLDER_CMD_RESET_DEFAULTS)
	{
		HSTRING hString = g_pLTClient->FormatString(IDS_P7_CONFIRM_RESTORE);
		g_pInterfaceMgr->ShowMessageBox(hString, LTMB_YESNO, ConfirmCallBack, this, LTFALSE);
		g_pLTClient->FreeString(hString);
		return 1;
	}

	return CBaseFolder::OnCommand(dwCommand, dwParam1, dwParam2);
}

void CFolderController::ConfirmRestore(LTBOOL bYes)
{
	if (!bYes)
		return;

	P7Pad_RestoreDefaultBindings();
	g_pLTClient->WriteConfigFile("autoexec.cfg");
}

void CFolderController::OnFocus(LTBOOL bFocus)
{
	if (bFocus)
	{
		m_nLookSpeed = Percent("PadLookSpeed", 1.0f);
		m_bInvertLook = (GetConsoleInt("PadInvertY", 0) != 0);
		m_bZoomHold = (GetConsoleInt("ZoomHold", 1) != 0);
		m_bGyro = (GetConsoleInt("GyroAim", 1) != 0);
		m_nGyroSpeed = Percent("GyroSpeed", 1.5f);
		m_nRumble = Percent("Rumble", 1.0f);
		m_bGripToggle = (GetConsoleInt("VRGripToggle", 0) != 0);
		m_bHandReload = (GetConsoleInt("VRManualReload", 1) != 0);
		m_bSmoothTurn = (GetConsoleFloat("VRSnapTurn", 0.0f) <= 0.0f);
		m_nTurnSpeed = (int)floor(GetConsoleFloat("VRTurnSpeed", 120.0f) + 0.5f);
		m_nGunTilt = (int)floor(GetConsoleFloat("VRGunPitch", 0.0f) + 0.5f);
		m_nSteady = Percent("VRSteady", 1.0f);
		m_nWorld = m_nWorldWas = P8VR_WorldSize();
		m_nLookDeadZone = Percent("PadLookDeadZone", 0.15f);
		m_nMoveDeadZone = Percent("PadMoveDeadZone", 0.2f);

		UpdateData(LTFALSE);
	}
	else
	{
		UpdateData();

		WriteConsoleFloat("PadLookSpeed", (LTFLOAT)m_nLookSpeed / 100.0f);
		WriteConsoleInt("PadInvertY", m_bInvertLook ? 1 : 0);
#ifdef NOLF_NATIVE
		WriteConsoleInt("ZoomHold", m_bZoomHold ? 1 : 0);
		WriteConsoleInt("GyroAim", m_bGyro ? 1 : 0);
		WriteConsoleFloat("GyroSpeed", (LTFLOAT)m_nGyroSpeed / 100.0f);
		WriteConsoleFloat("Rumble", (LTFLOAT)m_nRumble / 100.0f);
		if (P8VR_On())
		{
			WriteConsoleInt("VRGripToggle", m_bGripToggle ? 1 : 0);
			WriteConsoleInt("VRManualReload", m_bHandReload ? 1 : 0);
			// (the size of the steps is kept, if it was set)
			if (m_bSmoothTurn)
				WriteConsoleFloat("VRSnapTurn", 0.0f);
			else if (GetConsoleFloat("VRSnapTurn", 0.0f) <= 0.0f)
				WriteConsoleFloat("VRSnapTurn", 45.0f);
			WriteConsoleFloat("VRTurnSpeed", (LTFLOAT)m_nTurnSpeed);
			WriteConsoleFloat("VRGunPitch", (LTFLOAT)m_nGunTilt);
			if (m_nWorld != m_nWorldWas)
				WriteConsoleFloat("VRScale", P8VR_ScaleOf(m_nWorld));
			WriteConsoleFloat("VRSteady", (LTFLOAT)m_nSteady / 100.0f);
		}
#endif
		WriteConsoleFloat("PadLookDeadZone", (LTFLOAT)m_nLookDeadZone / 100.0f);
		WriteConsoleFloat("PadMoveDeadZone", (LTFLOAT)m_nMoveDeadZone / 100.0f);

		g_pLTClient->WriteConfigFile("autoexec.cfg");
	}
	CBaseFolder::OnFocus(bFocus);
}
