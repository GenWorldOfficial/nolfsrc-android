// p8_drop.h -- package P8 (MODERN.md), M-P8-06: a weapon let go of in a
// headset.  See p8_drop.cpp.  Native port only (NOLF_NATIVE).

#ifndef __P8_DROP_H__
#define __P8_DROP_H__

#ifdef NOLF_NATIVE

struct WEAPON;

// From the hand: where, its axes, how it moves (units a second), and turns
// (about what, radians a second); how far its muzzle is from there
void P8Drop_Start(WEAPON* pWeapon, const LTVector& vPos, const LTVector& vRight, const LTVector& vUp, const LTVector& vForward,
				  const LTVector& vVel, const LTVector& vTurn, float fReach);
void P8Drop_Update(float fTime);
void P8Drop_End();

#endif

#endif // __P8_DROP_H__
