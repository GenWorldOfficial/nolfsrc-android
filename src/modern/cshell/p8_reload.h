// p8_reload.h -- package P8 (MODERN.md), M-P8-03: reloading by hand in a
// headset.  See p8_reload.cpp.  Native port only (NOLF_NATIVE).

#ifndef __P8_RELOAD_H__
#define __P8_RELOAD_H__

#ifdef NOLF_NATIVE

struct WEAPON;
struct VRGun;

// What it is told each frame (p8_vr.cpp).  "Held": the weapon straight, its
// handle at the origin, in the model's units
struct P8Hands
{
	WEAPON*  pWeapon;
	bool     bGun;				// it is in the right hand
	int      nHand;				// the one that works: the left (0), or the right while the left holds the weapon
	bool     bLeft;				// it is known (what follows says "left", and means that one)
	LTVector vLeft;				// where, held
	LTVector aLeft[3];			// its axes, held: along the thumb's side of the handle, along the fingers, across
	LTVector vUp;				// the room's up, held
	float    fUnit;				// metres to a unit
	bool     bBoth;				// the left holds the weapon with the right
	LTVector vGun, aGun[3];		// the handle in the world, and the weapon's axes there: right, up, forward
	float    fWorld;			// units of the world to one of the model's
	LTVector vLeftVel;			// how the left hand moves: units of the world a second
	float    fFlick;			// how fast the weapon is flicked to the right, 1: enough to shut a revolver
	float    fDown, fAway;		// the left hand from the head, metres: below, and to the side
	float    fGrip;
	float    fTime;
};
// A joint of the model, with what hangs on it, and where to: rows, held
// Where the left hand is to be seen while it has something that is on rails: held
struct P8Pose { bool bOn; LTVector vAt, vThumb, vFingers; };
// The speed loader's body in the world: its middle, right, up, forward
struct P8Loader { bool bOn; LTVector vAt, a[3]; };
struct P8Move { int nNode; LTVector aRow[3]; LTVector vTo; };

void P8Reload_Init();
void P8Reload_New(const char* pModel);			// another weapon, whole
int  P8Reload_Update(const P8Hands& h, P8Move* pMoves, int nMost);	// how many
void P8Reload_Shot();							// it was fired
bool P8Reload_Bolt();							// it wants its bolt worked after each shot
bool P8Reload_Open();							// its barrel is not where it was
void P8Reload_Shown(P8Pose* pPose, P8Loader* pLoader);
void P8Reload_Rounds(VRGun* pGun);				// M-P8-14: the cartridges that are seen
bool P8Reload_Again();							// the left hand is free again, and still squeezed: once
bool P8Reload_Belt();							// M-P8-15: the other hand is full: held to the belt it is loaded
void P8Reload_Shed(WEAPON* pWeapon, const LTVector& vGun, const LTVector* pAxes, float fWorld, int nRounds, int nAmmo);	// M-P8-16: that one's magazine falls out
float P8Reload_Near(const LTVector& vHand);		// how far what a hand could take of it is, metres
bool P8Reload_Busy();							// the left hand has something, or something to do
bool P8Reload_Can();							// this weapon, in this hand
bool P8Reload_Blocks();							// it does not fire as it is
void P8Reload_Click();							// the trigger was pulled all the same
int  P8Reload_Loads(WEAPON* pWeapon);			// M-P8-42: the joint of its magazine, or of what it is loaded with; or -1
int  P8Reload_Swung(WEAPON* pWeapon, float f, const LTVector& vGun, const LTVector* pAxes, float fWorld, float* pRows);
bool P8Reload_Button(bool bAll);				// the magazine out, the slide home; false: nothing to do

#endif

#endif // __P8_RELOAD_H__
