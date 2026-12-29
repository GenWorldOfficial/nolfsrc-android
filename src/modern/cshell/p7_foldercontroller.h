// p7_foldercontroller.h -- the Controller options folder (MODERN.md,
// M-P7-06). Modern build only: reached from Controls.

#ifndef P7_FOLDERCONTROLLER_H
#define P7_FOLDERCONTROLLER_H

#include "BaseFolder.h"

class CFolderController : public CBaseFolder
{
public:
	CFolderController();
	virtual ~CFolderController();

	// Build the folder
    LTBOOL  Build();
    void    OnFocus(LTBOOL bFocus);
    uint32  OnCommand(uint32 dwCommand, uint32 dwParam1, uint32 dwParam2);

	void	ConfirmRestore(LTBOOL bYes);

protected:
	int		m_nLookSpeed;
	LTBOOL	m_bGyro;
	LTBOOL	m_bZoomHold;
	int		m_nGyroSpeed;
	int		m_nRumble;
	LTBOOL	m_bGripToggle;		// M-P8-06
	LTBOOL	m_bHandReload;		// M-P8-03
	LTBOOL	m_bSmoothTurn;		// M-P8-01
	int		m_nTurnSpeed;
	int		m_nGunTilt;
	int		m_nWorld, m_nWorldWas;	// M-P8-22: percent
	int		m_nSteady;			// Rumble, in percent
	LTBOOL	m_bInvertLook;		// PadInvertY
	int		m_nLookDeadZone;	// PadLookDeadZone, in percent
	int		m_nMoveDeadZone;	// PadMoveDeadZone, in percent
};

#endif // P7_FOLDERCONTROLLER_H
