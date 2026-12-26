// p6_botmenu.h -- M-P6-19 (MODERN.md): the menu for multiplayer bots, reached
// from Host: how many and what they are like (CFolderBots), and who each of
// them is (CFolderBot).  Native port only (NOLF_NATIVE).

#ifndef __P6_BOTMENU_H__
#define __P6_BOTMENU_H__

#ifdef NOLF_NATIVE

#include "BaseFolder.h"
#include "NetDefs.h"

class CFolderBots : public CBaseFolder
{
public:
	CFolderBots();

	LTBOOL	Build();
	void	OnFocus(LTBOOL bFocus);
	LTBOOL	Render(HSURFACE hDestSurf);

	enum { SKILLS = 9, SLIDERS };		// (what presets set, and how many there are)

protected:
	uint32	OnCommand(uint32 dwCommand, uint32 dwParam1, uint32 dwParam2);
	void	AddOne(int i);
	int		PresetNow();				// the one the sliders are at, or "your own"

	CCycleCtrl*		m_pPresetCtrl;
	CSliderCtrl*	m_apSliders[SLIDERS];	// (s_aSliders)
	int				m_anValues[SLIDERS], m_anWere[SLIDERS];
	int				m_nPreset, m_nPresetWas;
	LTBOOL			m_bMakeRoom;
};

class CFolderBot : public CBaseFolder
{
public:
	CFolderBot();

	LTBOOL	Build();
	void	Term();
	void	Escape();
	void	OnFocus(LTBOOL bFocus);
	void	CreateInterfaceSFX();
	LTBOOL	OnLButtonUp(int x, int y);
	LTBOOL	OnRButtonUp(int x, int y);

protected:
	uint32	OnCommand(uint32 dwCommand, uint32 dwParam1, uint32 dwParam2);
	void	ListFigures();
	void	ListWeapons();
	void	Load();						// the bot m_nBot is, into the controls
	void	Save();						// ..and back
	void	ShowFigure();
	void	Typed();					// the name is done

	enum { MOST_FIGURES = 64, MOST_WEAPONS = 64 };

	CLTGUITextItemCtrl*	m_pLabel;
	CLTGUIEditCtrl*		m_pEdit;
	CCycleCtrl*			m_pFigureCtrl;
	CCycleCtrl*			m_pWeaponCtrl;
	char	m_szName[MAX_PLAYER_NAME], m_szOldName[MAX_PLAYER_NAME];
	char	m_aszFigures[MOST_FIGURES][64];
	int		m_anWeapons[MOST_WEAPONS];	// (ids; the first in the list is "any")
	int		m_nFigures, m_nWeapons;
	int		m_nPick, m_nBot;			// the control's, and the one shown
	int		m_nTeam, m_nFigure, m_nWeapon;
};

#endif // NOLF_NATIVE

#endif // __P6_BOTMENU_H__
