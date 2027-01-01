// FolderMain.cpp: implementation of the CFolderMain class.
//
//////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "FolderMain.h"
#include "FolderMgr.h"
#include "LayoutMgr.h"
#include "FolderCommands.h"
#include "ClientRes.h"
#include "WinUtil.h"
#include "GameClientShell.h"
#include "ModelButeMgr.h"
#ifdef NOLF_NATIVE
#include "figure.h"
#include "cshell/p6_secret.h"
#endif

extern CGameClientShell* g_pGameClientShell;
namespace
{
	void QuitCallBack(LTBOOL bReturn, void *pData)
	{
		CFolderMain *pThisFolder = (CFolderMain *)pData;
		if (bReturn && pThisFolder)
			pThisFolder->SendCommand(FOLDER_CMD_EXIT,0,0);
	}
}

//////////////////////////////////////////////////////////////////////
// Construction/Destruction
//////////////////////////////////////////////////////////////////////

CFolderMain::CFolderMain()
{
    m_BuildVersion = LTNULL;
    m_pResume = LTNULL;
#ifdef NOLF_NATIVE
	m_dwFanfare = 0;
#endif
}

CFolderMain::~CFolderMain()
{
    if (g_pLTClient && m_BuildVersion)
	{
        g_pLTClient->FreeString(m_BuildVersion);
	}

}


// Build the folder
LTBOOL CFolderMain::Build()
{

	SetTitleColor(SETRGB(192,224,128));

	// CreateTitle(IDS_TITLE_MAINMENU);

    LTIntPt pos = g_pLayoutMgr->GetFolderCustomPoint((eFolderID)m_nFolderID,"SinglePlayerPos");
	AddLink(IDS_SINGLEPLAYER,	FOLDER_CMD_SINGLE_PLAYER,	IDS_HELP_SINGLEPLAYER,	pos.x,	pos.y);

	pos = g_pLayoutMgr->GetFolderCustomPoint((eFolderID)m_nFolderID,"ResumePos");
	m_pResume = AddLink(IDS_CONTINUE_GAME, FOLDER_CMD_CONTINUE_GAME, IDS_HELP_CONTINUE_GAME, pos.x, pos.y);

	pos = g_pLayoutMgr->GetFolderCustomPoint((eFolderID)m_nFolderID,"MultiPlayerPos");
	CLTGUITextItemCtrl* pCtrl = AddLink(IDS_MULTIPLAYER,	FOLDER_CMD_MULTI_PLAYER,	IDS_HELP_MULTIPLAYER,	pos.x,	pos.y);

	pos = g_pLayoutMgr->GetFolderCustomPoint((eFolderID)m_nFolderID,"OptionsPos");
	AddLink(IDS_OPTIONS,FOLDER_CMD_OPTIONS,	IDS_HELP_OPTIONS,pos.x,	pos.y);

	pos = g_pLayoutMgr->GetFolderCustomPoint((eFolderID)m_nFolderID,"QuitPos");
	AddLink(IDS_EXIT,FOLDER_CMD_QUIT,IDS_HELP_EXIT,	pos.x,	pos.y);

	m_BuildVersion = g_pLTClient->CreateString((char*)g_pVersionMgr->GetVersion());
	m_BuildPos = g_pLayoutMgr->GetFolderCustomPoint((eFolderID)m_nFolderID,"VersionPos");

 	// Make sure to call the base class
	if (!CBaseFolder::Build()) return LTFALSE;

    UseArrows(LTFALSE);
    UseBack(LTFALSE);

	return LTTRUE;

}

#ifdef NOLF_NATIVE
// M-P6-23: he stands where she does, for as long as the fanfare lasts
void CFolderMain::ShowRunner()
{
	HOBJECT hCamera = g_pGameClientShell->GetInterfaceCamera();
	INT_CHAR* pChar = g_pLayoutMgr->GetFolderCharacter((eFolderID)m_nFolderID);
	if (!hCamera || !pChar)
		return;

	char szModel[64], szFile[128], szAnim[128], szSkin[] = FIGURE_SKIN, szHead[] = FIGURE_HEAD;
	SAFE_STRCPY(szModel, FIGURE_BASE);
	char* pStyle = strchr(szModel, ',');
	*pStyle++ = '\0';
	const char* pFile = g_pModelButeMgr->GetMultiModelFilename(g_pModelButeMgr->GetModelId(szModel), g_pModelButeMgr->GetStyle(pStyle));
	if (!pFile)
		return;
	SAFE_STRCPY(szFile, pFile);

	g_pInterfaceMgr->RemoveInterfaceSFX(&m_CharSFX);
	m_CharSFX.Reset();
	m_CharSFX.Term();
	ClearAttachFX();

	LTVector vPos, vU, vR, vF;
	g_pLTClient->GetObjectPos(hCamera, &vPos);
	g_pLTClient->GetObjectRotation(hCamera, &m_rRunner);
	g_pLTClient->GetRotationVectors(&m_rRunner, &vU, &vR, &vF);
	g_pLTClient->RotateAroundAxis(&m_rRunner, &vU, MATH_PI);

	BSCREATESTRUCT bcs;
	bcs.vPos = vPos + vF * pChar->vPos.z + vR * pChar->vPos.x + vU * pChar->vPos.y;
	bcs.rRot = m_rRunner;
	VEC_SET(bcs.vInitialScale, pChar->fScale, pChar->fScale, pChar->fScale);
	VEC_SET(bcs.vFinalScale, pChar->fScale, pChar->fScale, pChar->fScale);
	VEC_SET(bcs.vInitialColor, 1.0f, 1.0f, 1.0f);
	VEC_SET(bcs.vFinalColor, 1.0f, 1.0f, 1.0f);
	bcs.bUseUserColors = LTTRUE;
	bcs.pFilename = szFile;
	bcs.pSkin = szSkin;
	bcs.pSkin2 = szHead;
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
	g_pLayoutMgr->GetFolderCustomString(FOLDER_ID_PLAYER, "CharAnim", szAnim, sizeof(szAnim));
	HMODELANIM hAnim = g_pLTClient->GetAnimIndex(m_CharSFX.GetObject(), szAnim);
	if (hAnim != -1)
		g_pLTClient->SetModelAnimation(m_CharSFX.GetObject(), hAnim);
}

void CFolderMain::UpdateInterfaceSFX()
{
	if (P6Secret_Found())
	{
		m_dwFanfare = GetTickCount() | 1;
		ShowRunner();
		P6Secret_Play();
	}
	if (m_dwFanfare)
	{
		const float t = (GetTickCount() - m_dwFanfare) * 0.001f;
		if (t >= P6SECRET_LONG)
		{
			m_dwFanfare = 0;
			RemoveInterfaceSFX();		// (she is back)
			CreateInterfaceSFX();
		}
		else if (m_CharSFX.GetObject())
		{
			// he spins in, and comes to rest as the growl comes again
			const float f = t < P6SECRET_HIT ? 1.0f - t / P6SECRET_HIT : 0.0f;
			LTRotation  r = m_rRunner;
			LTVector    vUp(0.0f, 1.0f, 0.0f);
			g_pLTClient->RotateAroundAxis(&r, &vUp, f * f * 2.0f * MATH_CIRCLE);
			g_pLTClient->SetObjectRotation(m_CharSFX.GetObject(), &r);
		}
	}
	CBaseFolder::UpdateInterfaceSFX();
}
#endif

void CFolderMain::OnFocus(LTBOOL bFocus)
{
#ifdef NOLF_NATIVE
	m_dwFanfare = 0;
	P6Secret_Found();
#endif
	if (bFocus)
	{
		SetSelection(-1);
		m_pResume->RemoveAll();
        HLOCALOBJ hPlayerObj = g_pLTClient->GetClientObject();
		if (g_pGameClientShell->IsInWorld() && hPlayerObj && !g_pGameClientShell->IsPlayerDead())
		{
			m_pResume->AddString(IDS_RESUME);
			m_pResume->SetHelpID(IDS_HELP_RESUME);
			m_pResume->CLTGUICtrl::Create(FOLDER_CMD_RESUME,0,0);
            m_pResume->Enable(LTTRUE);
		}
		else
		{
			m_pResume->AddString(IDS_CONTINUE_GAME);
			m_pResume->SetHelpID(IDS_HELP_CONTINUE_GAME);
			m_pResume->CLTGUICtrl::Create(FOLDER_CMD_CONTINUE_GAME,0,0);
			char strSaveGameSetting[256];
			memset (strSaveGameSetting, 0, 256);
			char strKey[32] = "Continue";
			CWinUtil::WinGetPrivateProfileString (GAME_NAME, strKey, "", strSaveGameSetting, 256, SAVEGAMEINI_FILENAME);
			m_pResume->Enable( (strlen (strSaveGameSetting) > 0) );
		}
	}
	CBaseFolder::OnFocus(bFocus);
}

CLTGUITextItemCtrl* CFolderMain::AddLink(int stringID, uint32 commandID, int helpID, int xpos, int ypos)
{
    HSTRING hTxt=g_pLTClient->FormatString(stringID);
	CLTGUITextItemCtrl* pCtrl= CreateTextItem(stringID,commandID,helpID);

    LTIntPt pos(xpos ,ypos);
	AddFixedControl(pCtrl,pos);

	return pCtrl;

}

uint32 CFolderMain::OnCommand(uint32 dwCommand, uint32 dwParam1, uint32 dwParam2)
{
	switch(dwCommand)
	{
	case FOLDER_CMD_SINGLE_PLAYER:
		{
			m_pFolderMgr->SetCurrentFolder(FOLDER_ID_SINGLE);
			break;
		}
	case FOLDER_CMD_MULTI_PLAYER:
		{
			m_pFolderMgr->SetCurrentFolder(FOLDER_ID_MULTIPLAYER);
			break;

		}
	case FOLDER_CMD_OPTIONS:
		{
			m_pFolderMgr->SetCurrentFolder(FOLDER_ID_OPTIONS);
			break;
		}
	case FOLDER_CMD_QUIT:
		{
            HSTRING hString = g_pLTClient->FormatString(IDS_SUREWANTQUIT);
			g_pInterfaceMgr->ShowMessageBox(hString,LTMB_YESNO,QuitCallBack,this);
			g_pLTClient->FreeString(hString);
			break;
		}
	case FOLDER_CMD_EXIT:
		{
#ifdef _DEMO
			g_pInterfaceMgr->ShowDemoScreens(LTTRUE);
#else
            g_pLTClient->Shutdown();
#endif
			break;
		}
	case FOLDER_CMD_RESUME:
		{
			Escape();
			break;
		}
	case FOLDER_CMD_CONTINUE_GAME:
		{
			char strSaveGameSetting[256];
			memset (strSaveGameSetting, 0, 256);
			char strKey[32] = "Continue";
			CWinUtil::WinGetPrivateProfileString (GAME_NAME, strKey, "", strSaveGameSetting, 256, SAVEGAMEINI_FILENAME);
			char* pWorldName = strtok(strSaveGameSetting,"|");
            char* pFileName = strtok(LTNULL,"|");
			if (g_pGameClientShell->LoadGame(pWorldName, pFileName))
			{
				g_pInterfaceMgr->ChangeState(GS_PLAYING);
				return 1;
			}
			break;
		}
	default:
		return CBaseFolder::OnCommand(dwCommand,dwParam1,dwParam2);
	}
	return 1;
};

// Folder specific rendering
LTBOOL   CFolderMain::Render(HSURFACE hDestSurf)
{
	if (CBaseFolder::Render(hDestSurf))
	{
		CLTGUIFont* pFont = g_pInterfaceResMgr->GetHelpFont();

#ifdef NOLFSRC_MODERN
		// M-P3-20: in the screen's corner, by the screen's ratios
		pFont->Draw(m_BuildVersion, hDestSurf, (int)((float)m_BuildPos.x * g_pInterfaceResMgr->GetXRatio()),
			(int)((float)m_BuildPos.y * g_pInterfaceResMgr->GetYRatio()), LTF_JUSTIFY_RIGHT, kBlack);
#else
		pFont->Draw(m_BuildVersion, hDestSurf, m_BuildPos.x+g_pInterfaceResMgr->GetXOffset(), 
			m_BuildPos.y+g_pInterfaceResMgr->GetYOffset(), LTF_JUSTIFY_RIGHT, kBlack);
#endif

/* font test 
		pFont = g_pInterfaceResMgr->GetTitleFont();
        LTIntPt pos(320+g_pInterfaceResMgr->GetXOffset(),50+g_pInterfaceResMgr->GetYOffset());
		int ht = pFont->GetHeight();
		pFont->Draw("! \" # $ % & ' ( ) *",hDestSurf,pos.x,pos.y,LTF_JUSTIFY_LEFT);
		pos.y += ht;
		pFont->Draw("+ , - . / 0 1 2 3 4",hDestSurf,pos.x,pos.y,LTF_JUSTIFY_LEFT);
		pos.y += ht;
		pFont->Draw("5 6 7 8 9 : ; < = > ?",hDestSurf,pos.x,pos.y,LTF_JUSTIFY_LEFT);
		pos.y += ht;
		pFont->Draw("@ A B C D E F G H",hDestSurf,pos.x,pos.y,LTF_JUSTIFY_LEFT);
		pos.y += ht;
		pFont->Draw("I J K L M N O P Q",hDestSurf,pos.x,pos.y,LTF_JUSTIFY_LEFT);
		pos.y += ht;
		pFont->Draw("R S T U V W X Y Z",hDestSurf,pos.x,pos.y,LTF_JUSTIFY_LEFT);
		pos.y += ht;
		pFont->Draw("[ \\ ] # _ ` a b c",hDestSurf,pos.x,pos.y,LTF_JUSTIFY_LEFT);
		pos.y += ht;
		pFont->Draw("d e f g h i j k l",hDestSurf,pos.x,pos.y,LTF_JUSTIFY_LEFT);
		pos.y += ht;
		pFont->Draw("m n o p q r s t u",hDestSurf,pos.x,pos.y,LTF_JUSTIFY_LEFT);
		pos.y += ht;
		pFont->Draw("v w x y z { | } ~",hDestSurf,pos.x,pos.y,LTF_JUSTIFY_LEFT);
/*
		pFont = g_pInterfaceResMgr->GetMsgForeFont();
        pos = LTIntPt(320+g_pInterfaceResMgr->GetXOffset(),50+g_pInterfaceResMgr->GetYOffset());
		ht = pFont->GetHeight();
		pFont->Draw("! \" # $ % & ' ( ) *",hDestSurf,pos.x,pos.y,LTF_JUSTIFY_LEFT, kWhite);
		pos.y += ht;
		pFont->Draw("+ , - . / 0 1 2 3 4",hDestSurf,pos.x,pos.y,LTF_JUSTIFY_LEFT, kWhite);
		pos.y += ht;
		pFont->Draw("5 6 7 8 9 : ; < = > ?",hDestSurf,pos.x,pos.y,LTF_JUSTIFY_LEFT, kWhite);
		pos.y += ht;
		pFont->Draw("@ A B C D E F G H",hDestSurf,pos.x,pos.y,LTF_JUSTIFY_LEFT, kWhite);
		pos.y += ht;
		pFont->Draw("I J K L M N O P Q",hDestSurf,pos.x,pos.y,LTF_JUSTIFY_LEFT, kWhite);
		pos.y += ht;
		pFont->Draw("R S T U V W X Y Z",hDestSurf,pos.x,pos.y,LTF_JUSTIFY_LEFT, kWhite);
		pos.y += ht;
		pFont->Draw("[ \\ ] # _ ` a b c",hDestSurf,pos.x,pos.y,LTF_JUSTIFY_LEFT, kWhite);
		pos.y += ht;
		pFont->Draw("d e f g h i j k l",hDestSurf,pos.x,pos.y,LTF_JUSTIFY_LEFT, kWhite);
		pos.y += ht;
		pFont->Draw("m n o p q r s t u",hDestSurf,pos.x,pos.y,LTF_JUSTIFY_LEFT, kWhite);
		pos.y += ht;
		pFont->Draw("v w x y z { | } ~",hDestSurf,pos.x,pos.y,LTF_JUSTIFY_LEFT, kWhite);

//	*/
#ifdef NOLF_NATIVE
		if (m_dwFanfare)
			P6Secret_Draw(hDestSurf, (GetTickCount() - m_dwFanfare) * 0.001f);
#endif
        return LTTRUE;
	}

    return LTFALSE;

}


void CFolderMain::Escape()
{
	//quit or return to game?
    HLOCALOBJ hPlayerObj = g_pLTClient->GetClientObject();
	if (g_pGameClientShell->IsInWorld() && hPlayerObj && 
		(!g_pGameClientShell->IsPlayerDead() || g_pGameClientShell->GetGameType() != SINGLE))
	{
		g_pInterfaceMgr->ChangeState(GS_PLAYING);
	}

//	CBaseFolder::Escape();
}

/******************************************************************/

LTBOOL CFolderMain::OnUp()
{
#ifdef NOLF_NATIVE
	if (P6Secret_Holding())
		return LTTRUE;
#endif
	int select;
	if (m_nSelection == kNoSelection)
		select = -1;
	else
		select = FixedIndex(m_nSelection);

	do
	{
		select--;

		if (select < 0)
			select = (int)m_fixedControlArray.GetSize()-1;
	} while (!m_fixedControlArray[select]->IsEnabled());

	SetSelection(FixedIndex(select));

    return LTTRUE;
}

/******************************************************************/

LTBOOL CFolderMain::OnDown()
{
#ifdef NOLF_NATIVE
	if (P6Secret_Holding())
		return LTTRUE;
#endif
	int select;
	if (m_nSelection == kNoSelection)
		select = -1;
	else
		select = FixedIndex(m_nSelection);
	do
	{
		select++;

		if (select >= (int)m_fixedControlArray.GetSize())
			select = 0;
	} while (!m_fixedControlArray[select]->IsEnabled());

	SetSelection(FixedIndex(select));

    return LTTRUE;
}
