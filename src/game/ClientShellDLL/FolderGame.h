// FolderGame.h: interface for the CFolderGame class.
//
//////////////////////////////////////////////////////////////////////

#ifndef _FOLDER_GAME_H_
#define _FOLDER_GAME_H_

#if _MSC_VER > 1000
#pragma once
#endif // _MSC_VER > 1000

#include "BaseFolder.h"

class CFolderGame : public CBaseFolder
{
public:
	CFolderGame();
	virtual ~CFolderGame();

	// Build the folder
    LTBOOL   Build();
    void    OnFocus(LTBOOL bFocus);


protected:


    uint32  OnCommand(uint32 dwCommand, uint32 dwParam1, uint32 dwParam2);

protected:
    int		            m_nSubtitles;
    LTBOOL				m_bGore;
    LTBOOL				m_bFadeBodies;
	int					m_nDifficulty;
	LTBOOL				m_bAlwaysRun;
	int					m_nLayout;
	int					m_nHeadBob;
	int					m_nWeaponSway;
	int					m_nPickupMsgDur;
	LTBOOL				m_bObjMessages;
#ifdef NOLFSRC_MODERN
	// M-P5-12
	LTBOOL				m_bQuickSwitch;
	// M-P5-19
	LTBOOL				m_bCrouchToggle;
	LTBOOL				m_bLeanToggle;		// M-P5-20
	int					m_nBlood;			// M-P5-24
	int					m_nMagazines;		// M-P8-16
	int					m_nHandling;		// M-P8-28
	LTBOOL				m_bUpdates;			// M-P1-43
#endif

	CLTGUICycleCtrl		*m_pDifficultyCtrl;			// The difficulty control

};

#endif // _FOLDER_GAME_H_