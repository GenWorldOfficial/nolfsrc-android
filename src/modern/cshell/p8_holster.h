// p8_holster.h -- package P8 (MODERN.md), M-P8-07: weapons on her body, in a
// headset.  See p8_holster.cpp.  Native port only (NOLF_NATIVE).

#ifndef __P8_HOLSTER_H__
#define __P8_HOLSTER_H__

#ifdef NOLF_NATIVE

struct WEAPON;

enum { P8H_NONE, P8H_SHOULDER, P8H_HIP, P8H_LEFT, P8H_NUM };

// In metres, from her head: to her right, up, before her
void P8Holster_Init();
bool P8Holster_On();
bool P8Holster_Belt(const LTVector& vHand, float fEyes);		// M-P8-15: a hand is before the belt
int  P8Holster_At(const LTVector& vHand, float fEyes);		// which one a hand is at
int  P8Holster_For(const WEAPON* pWeapon);					// where that one belongs
int  P8Holster_Has(int nSlot);								// the weapon that hangs there, or WMGR_INVALID_ID
void P8Holster_Put(int nSlot, int nWeaponId);
void P8Holster_Place(int nSlot, float fEyes, LTVector& vAt, LTVector& vF, LTVector& vU);
void P8Holster_Show(int nSlot, int nWeaponId, const LTVector& vAt, const LTVector& vF, const LTVector& vR, float fReach);	// in the world
void P8Holster_Hide(int nSlot);

// (p8_vr.cpp) from its handle to its muzzle, in the models' units; 0: no such weapon
float P8VR_Length(const WEAPON* pWeapon);

#endif

#endif // __P8_HOLSTER_H__
