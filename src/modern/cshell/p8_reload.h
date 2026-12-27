// p8_reload.h -- package P8 (MODERN.md), M-P8-03: reloading by hand in a
// headset.  See p8_reload.cpp.  Native port only (NOLF_NATIVE).

#ifndef __P8_RELOAD_H__
#define __P8_RELOAD_H__

#ifdef NOLF_NATIVE

struct WEAPON;

// What it is told each frame (p8_vr.cpp).  "Held": the weapon straight, its
// handle at the origin, in the model's units
struct P8Hands
{
	WEAPON*  pWeapon;
	bool     bGun;				// it is in the right hand
	bool     bLeft;				// the left is known
	LTVector vLeft;				// where, held
	LTVector aLeft[3];			// its axes, held: along the thumb's side of the handle, along the fingers, across
	LTVector vUp;				// the room's up, held
	float    fUnit;				// metres to a unit
	float    fDown, fAway;		// the left hand from the head, metres: below, and to the side
	float    fGrip;
	float    fTime;
};
// A joint of the model, with what hangs on it, and where to: rows, held
struct P8Move { int nNode; LTVector aRow[3]; LTVector vTo; };

void P8Reload_Init();
void P8Reload_New(const char* pModel);			// another weapon, whole
int  P8Reload_Update(const P8Hands& h, P8Move* pMoves, int nMost);	// how many
bool P8Reload_Busy();							// the left hand has something, or something to do
bool P8Reload_Can();							// this weapon, in this hand
bool P8Reload_Blocks();							// it does not fire as it is
void P8Reload_Click();							// the trigger was pulled all the same
bool P8Reload_Button(bool bAll);				// the magazine out, the slide home; false: nothing to do

#endif

#endif // __P8_RELOAD_H__
