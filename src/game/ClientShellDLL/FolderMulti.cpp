// FolderMulti.cpp: implementation of the CFolderMulti class.
//
//////////////////////////////////////////////////////////////////////
#include "stdafx.h"
#include "FolderMulti.h"
#include "FolderMgr.h"
#include "FolderCommands.h"
#include "ClientRes.h"
#ifdef NOLF_NATIVE
#include "p6_mode.h"
#include "cres/p6.h"
#include "ClientUtilities.h"
#endif

#include "GameClientShell.h"
extern CGameClientShell* g_pGameClientShell;

namespace
{
	const uint32 FOLDER_CMD_JOIN_LAN = FOLDER_CMD_CUSTOM+1;
	const uint32 FOLDER_CMD_HOST_TAC = FOLDER_CMD_CUSTOM+2;
	const uint32 FOLDER_CMD_HOST_VR = FOLDER_CMD_CUSTOM+3;
}

//////////////////////////////////////////////////////////////////////
// Construction/Destruction
//////////////////////////////////////////////////////////////////////

CFolderMulti::CFolderMulti()
{
	int x = 0;
}

CFolderMulti::~CFolderMulti()
{

}

// Build the folder
LTBOOL CFolderMulti::Build()
{

	CreateTitle(IDS_TITLE_MULTI);

	AddTextItem(IDS_PLAYER_SETUP,	FOLDER_CMD_PLAYER,		IDS_HELP_PLAYER);
	AddTextItem(IDS_JOIN,			FOLDER_CMD_JOIN,		IDS_HELP_JOIN);
	AddTextItem(IDS_JOIN_LAN,		FOLDER_CMD_JOIN_LAN,	IDS_HELP_JOIN_LAN);
	AddTextItem(IDS_HOST,			FOLDER_CMD_HOST,		IDS_HELP_HOST);
#ifdef NOLF_NATIVE
	AddTextItem(IDS_P6_HOST_TAC,	FOLDER_CMD_HOST_TAC,	IDS_P6_HELP_HOST_TAC);	// M-P6-18
	AddTextItem(IDS_P6_HOST_VR,		FOLDER_CMD_HOST_VR,		IDS_P6_HELP_HOST_VR);	// M-P6-21
#endif

 	// Make sure to call the base class
	return CBaseFolder::Build();
}

uint32 CFolderMulti::OnCommand(uint32 dwCommand, uint32 dwParam1, uint32 dwParam2)
{
	switch(dwCommand)
	{
	case FOLDER_CMD_PLAYER:
		{
			m_pFolderMgr->SetCurrentFolder(FOLDER_ID_PLAYER);
			break;
		}
	case FOLDER_CMD_JOIN:
		{
			m_pFolderMgr->SetCurrentFolder(FOLDER_ID_JOIN);
			break;
		}
	case FOLDER_CMD_JOIN_LAN:
		{
			m_pFolderMgr->SetCurrentFolder(FOLDER_ID_JOIN_LAN);
			break;
		}
#ifdef NOLF_NATIVE
	case FOLDER_CMD_HOST_VR:		// M-P6-21
	case FOLDER_CMD_HOST_TAC:		// M-P6-18: the playlist, chosen already
		{
			WriteConsoleFloat("NetGameType", (float)(dwCommand == FOLDER_CMD_HOST_VR ? P6MODE_VR_ALL : P6MODE_TAC_ALL));
			m_pFolderMgr->SetCurrentFolder(FOLDER_ID_HOST);
			break;
		}
#endif
	case FOLDER_CMD_HOST:
		{
			m_pFolderMgr->SetCurrentFolder(FOLDER_ID_HOST);
			break;
		}
	default:
		return CBaseFolder::OnCommand(dwCommand,dwParam1,dwParam2);
	}
	return 1;
};


// Change in focus
void    CFolderMulti::OnFocus(LTBOOL bFocus)
{
	if (bFocus)
	{
        UpdateData(LTFALSE);
	}
	else
	{
		UpdateData();
	}
	CBaseFolder::OnFocus(bFocus);
}

