// p8_drop.h -- package P8 (MODERN.md), M-P8-06: a weapon let go of in a
// headset.  See p8_drop.cpp.  Native port only (NOLF_NATIVE).

#ifndef __P8_DROP_H__
#define __P8_DROP_H__

#ifdef NOLF_NATIVE

struct WEAPON;

// From the hand: where, its axes, how it moves (units a second), and turns
// (about what, radians a second); how far its muzzle is from there
void P8Drop_Start(WEAPON* pWeapon, const LTVector& vPos, const LTVector& vRight, const LTVector& vUp, const LTVector& vForward,
				  const LTVector& vVel, const LTVector& vTurn, float fReach, int nHand = 0);	// nHand 1: the left's
bool P8Drop_Left(bool bEnd);					// the left hand's lies there still
// M-P8-19: 0 the weapon, 1 the other hand's
bool P8Drop_Has(int n);
HOBJECT P8Drop_Bare(int n);			// M-P8-39: the model that has arms, which are not to be seen
bool P8Drop_Flies(int n);						// it is in the air
void P8Drop_Where(int n, LTVector& vAt, LTVector& vF, LTVector& vU);
float P8Drop_Far(int n, const LTVector& vHand);	// from it, units
int  P8Drop_Id();								// which weapon the other one is, or WMGR_INVALID_ID
void P8Drop_Loaded(int nAmmo, int nClip);		// ..and what is in it
void P8Drop_Rounds(int& nId, int& nAmmo, int& nClip);
void P8Drop_Other(int nId, int nAmmo, int nClip);	// the weapon that lies there is the other one from now on
void P8Drop_Update(float fTime);
void P8Drop_End(bool bBoth = false);			// she has it again (the right hand's)

#endif

#endif // __P8_DROP_H__
