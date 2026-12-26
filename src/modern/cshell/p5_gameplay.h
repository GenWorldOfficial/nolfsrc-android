// ----------------------------------------------------------------------- //
//
// MODULE  : p5_gameplay.h
//
// PURPOSE : The modern build's gameplay and crash fixes and features in
//           CShell.dll (package P5 of MODERN.md). Compiled only with
//           NOLFSRC_MODERN.
//
// ----------------------------------------------------------------------- //

#ifndef __P5_GAMEPLAY_H__
#define __P5_GAMEPLAY_H__

#include "ModelButeMgr.h"

// Called once from CGameClientShell::OnEngineInitialized: creates P5's
// console variables and the ToggleZoom action.
void		P5_OnEngineInitialized();

// M-P5-06: ms if it names a style of the model bute file, else the
// default style.
ModelStyle	P5_ValidModelStyle(ModelStyle ms);

// M-P5-09: the value of a console variable, "" if there is none.
const char*	P5_GetConsoleStr(char* szKey);

// M-P5-10: fit the ammo HUD surface (nWidth x nHeight wanted) to the
// screen; TRUE if the current one (rcHUD) has to be made again.
LTBOOL		P5_FitAmmoHUD(int & nWidth, int nHeight, const LTRect & rcHUD);

// M-P5-12: quick switch.
LTBOOL		P5_QuickSwitchOn();
void		P5_QuickSwitchSelect(uint8 nWeaponId);	// the chooser's new selection
float		P5_ChooserDelay(float fDelay);			// how long the weapon chooser stays open

// M-P5-13: the command a ToggleZoom press stands for (zoom in a step, or
// out from the last step), given the current zoom step.
int			P5_ToggleZoomCommand(int nZoomView);

#ifdef NOLF_NATIVE
// M-P5-40: hold to zoom (ZoomHold): zoomed for as long as the ToggleZoom
// button is down.  With a scope, next/previous weapon change its step then.
bool		P5Zoom_Press();							// the button went down; whether it is held to zoom
bool		P5Zoom_Step(int nCommand);				// whether this command changes the scope's step
int			P5Zoom_Out(int nZoomView);				// the step that a ZOOM_OUT goes to
bool		P5Zoom_LettingGo();						// out at once, whatever it was doing
void		P5Zoom_Update();						// once a frame
#endif

// M-P5-14: model shadows, at the end of a cinematic (in place of the
// retail restore) and when a world has started.
void		P5_OnCinematicCameraOff();
void		P5_OnWorldStarted();

// M-P5-18: the ammo each weapon was last used with. Remember it whenever
// a weapon gets an ammo type; on a weapon change, the remembered one if the
// player still has some, else WMGR_INVALID_ID (and the retail choice).
// Kept for the session, not in saved games.
void		P5_RememberAmmo(uint8 nWeaponId, uint8 nAmmoId);
int			P5_RememberedAmmo(uint8 nWeaponId);

// M-P5-19: crouch toggle. Every frame: with CrouchToggle on, the Duck
// control toggles crouching instead of holding it (the engine's command
// toggle), except where Duck does something else (swimming down, climbing
// down a ladder, a vehicle's brake) or the player is dead.
void		P5_UpdateCrouchToggle();
bool		P5_IsCrouchToggle();		// Duck is pressed on and off
void		P5_ResetCrouchToggle();		// off, if it is

#endif // __P5_GAMEPLAY_H__
