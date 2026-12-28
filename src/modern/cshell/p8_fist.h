// p8_fist.h -- package P8 (MODERN.md), M-P8-04: fists, and hands that take
// hold.  See p8_fist.cpp.  Native port only (NOLF_NATIVE).

#ifndef __P8_FIST_H__
#define __P8_FIST_H__

#ifdef NOLF_NATIVE

// A hand, each frame (p8_vr.cpp): in the world, but how it moves is what the
// player's own arm does, without her walking and turning
struct P8Fist
{
	bool     bKnown;
	bool     bStrikes;			// it has nothing better to do
	bool     bTakes;			// it is free to take hold of something
	bool     bGun;				// there is a weapon in it, from vBack to vFront
	LTVector vAt, vVel;			// units a second
	LTVector vTurn;				// about what, radians a second
	LTVector vFront, vBack;
	float    fGrip;
};

void P8Fist_Init();
void P8Fist_Update(const P8Fist* pHands, float fScale, float fTime);	// the left, the right; units a metre
bool P8Fist_Holds(int nHand);
bool P8Fist_Near(const LTVector& vAt);			// there is something it could take
bool P8Fist_Take(int nHand, const LTVector& vAt);		// at once, if there is something
void P8Fist_Reset();

#endif

#endif // __P8_FIST_H__
