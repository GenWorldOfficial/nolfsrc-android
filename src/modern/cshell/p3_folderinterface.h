// p3_folderinterface.h -- the Interface options folder (MODERN.md, M-P3-13).
// Modern build only: reached from Options.

#ifndef P3_FOLDERINTERFACE_H
#define P3_FOLDERINTERFACE_H

#include "BaseFolder.h"

class CFolderInterface : public CBaseFolder
{
public:
	CFolderInterface();
	virtual ~CFolderInterface();

	// Build the folder
    LTBOOL  Build();
    void    OnFocus(LTBOOL bFocus);

protected:
	LTBOOL	m_bHUD;				// ShowHUD (M-P3-24)
	int		m_nLayout;			// HUDLayout
	int		m_nHUDScale;		// UIScale, in percent
	int		m_nTextScale;		// UITextScale, in percent (M-P3-25)
	int		m_nFramerate;		// FramerateLimit, as its choice (M-P1-25)
	LTBOOL	m_bShowFramerate;	// ShowFramerate
	LTBOOL	m_bCinematics4x3;	// RestrictCinematicsTo4x3
	LTBOOL	m_bGotyMenu;		// UseGotyMenu
};

#endif // P3_FOLDERINTERFACE_H
