// p8_vr.h -- package P8 (MODERN.md): the player's view in a headset.  See
// p8_vr.cpp.  Native port only (NOLF_NATIVE).

#ifndef __P8_VR_H__
#define __P8_VR_H__

#ifdef NOLF_NATIVE

struct WEAPON;

void P8VR_Init();							// console variables (P5_OnEngineInitialized)
bool P8VR_CloseUp();						// M-P8-27: she can walk up to people as near as hands need
bool P8VR_On();								// the program was started for a headset, and has one
bool P8VR_View();							// the player's view is the headset's now
// M-P8-17: nothing is flat but films
bool P8VR_Scene();							// the last scene was drawn for the headset, whoever's eyes it has
bool P8VR_Rides();							// she drives something
class CVehicleMgr;
float P8VR_Metre();							// the game's units in a metre of the room
int  P8VR_WorldSize();						// M-P8-22: the same as a size, percent, and back
float P8VR_ScaleOf(int nPercent);
void P8VR_Turned(float fHow);				// M-P5-44: the vehicle turned her by this
void P8VR_Bars(CVehicleMgr* pRide);			// M-P5-44: its handlebars, this frame
bool P8VR_HandGun(int nHand);				// ..whether that real hand, 0 left or 1 right, has a gun
float P8VR_RideStick();						// ..and the right stick, across: it steers as well
bool P8VR_Vehicle(HOBJECT hObj);				// this is it, and is to be seen under her
void P8VR_Behind(HLOCALOBJ hCamera, bool bFog);	// a menu is drawn next: the world as it stands goes behind it
void P8VR_Room(int nState);					// GameState: what is around the player while there is no world

// CGameClientShell's camera: where it is, and the way she looks
void P8VR_Camera(LTVector& vPos);
bool P8VR_Look(LTFLOAT* pYaw, LTFLOAT* pPitch, float* pOffsets);
void P8VR_BeginScene(HLOCALOBJ hCamera);	// before RenderCamera

// M-P8-02: the weapon in the right hand.  P8VR_Hold puts it there, once it is
// placed for this frame, and says where the camera would be that sees it as
// the game thinks of it; false: it is before the eyes.  Then P8VR_Aim is where
// shots start and go, P8VR_ToWorld a place in the weapon's space.
bool P8VR_Hands();
void P8VR_Mounted(HOBJECT hSilencer, HOBJECT hLaser, HOBJECT hScope);
bool P8VR_Hold(HOBJECT hObj, WEAPON* pWeapon, bool bIdle, bool bMelee, bool bReload, LTVector& vCam, LTRotation& rCam,
			   LTVector& vFlashOffset, LTVector& vFlash);
bool P8VR_Aim(LTVector& vFrom, LTRotation& rRot);
LTVector P8VR_ToWorld(const LTVector& v);
bool P8VR_AimAngles(LTVector& vPitchYaw);
bool P8VR_Scope();							// M-P8-08: it has one that is looked through as it is
void P8VR_Fired();							// it kicks
// M-P8-06: she let go of it; nothing can be done with it until she has it again
float P8VR_Spread();								// how much of a weapon's own spread there is
void P8VR_Silencer(LTVector& vPos, LTRotation& rRot);	// where it is put on the weapon
bool P8VR_LeftHas();							// the left hand holds it, the right one is off it
int  P8VR_Hand(int n);							// M-P8-19: the real hand, 0 left or 1 right, for the weapon's (1) or the other (0)
bool P8VR_Empty();
void P8VR_Reset();							// another world

// A fade over the whole view, 0 to 1; false: draw it flat
bool P8VR_Fade(LTFLOAT fDark);

#endif

#endif // __P8_VR_H__
