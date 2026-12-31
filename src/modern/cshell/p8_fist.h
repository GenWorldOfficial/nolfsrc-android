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
	bool     bBusy;				// M-P8-38: it has, at the weapon: only who is in its way is struck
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

// M-P8-25: for the knife (p8_knife.cpp).  Whom that way meets: the nearest within fThick;
// and what the server is told of it: CP_PUNCH's flags
enum { P8F_GUN = 1, P8F_HEAD = 2, P8F_BLADE = 4, P8F_STAB = 8, P8F_THROWN = 16,
	P8F_WHERE = 32 };		// ..times one of these (three bits)
enum { P8W_NONE, P8W_HEAD, P8W_THROAT, P8W_CHEST, P8W_BELLY, P8W_ARM, P8W_LEG };		// M-P8-26
struct P8Met { HOBJECT hObj; int nPart; bool bHead; const char* pNode; LTVector vAt; int nWhere; };
bool P8Fist_Meets(const LTVector& vFrom, const LTVector& vTo, float fThick, P8Met* pMet);
bool P8Fist_Throat(const LTVector& vFrom, const LTVector& vTo, float fThick, P8Met* pMet);	// whose throat: a blade lies from the one to the other
void P8Fist_Cut(const P8Met& met, const LTVector& vDir, float fHow, int nFlags);
void P8Fist_Tell(const LTVector& vAt, const LTVector& vDir, float fHow, int nFlags);

#endif

#endif // __P8_FIST_H__
