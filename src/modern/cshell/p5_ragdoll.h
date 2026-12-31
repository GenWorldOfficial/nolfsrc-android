// p5_ragdoll.h -- M-P5-22 (MODERN.md): bodies fall as they are pushed.
// See p5_ragdoll.cpp.  Native port only (NOLF_NATIVE).

#ifndef __P5_RAGDOLL_H__
#define __P5_RAGDOLL_H__

#ifdef NOLF_NATIVE

class CP5Ragdoll;

void        P5Ragdoll_Init();								// console variables
CP5Ragdoll* P5Ragdoll_Start(HOBJECT hBody, int nBodyState, const LTVector* pPush, const char* pNode);	// LTNULL: this body keeps its death animation
CP5Ragdoll* P5Ragdoll_Rest(HOBJECT hBody, int nBodyState);	// one that lies there already: likewise
// M-P5-43: how he is seen, every frame, so that he becomes one as he was; one who is only
// kicked over, until he gets up (false: he has)
void        P5Ragdoll_Seen(HOBJECT hObj);
CP5Ragdoll* P5Ragdoll_Down(HOBJECT hObj, int nDoll, const LTVector& vPush);
void        P5Ragdoll_Rise(CP5Ragdoll* pDoll);
bool        P5Ragdoll_DownUpdate(CP5Ragdoll* pDoll);
void        P5Ragdoll_Blast(const LTVector& vAt, float fRadius);	// an explosion
void        P5Ragdoll_Update(CP5Ragdoll* pDoll);			// once a frame
void        P5Ragdoll_Shot(const LTVector& vFrom, const LTVector& vDir, float fRange, float fDamage, bool bLight = false);	// the player's bullet
bool        P5Ragdoll_Kick(const LTVector& vFrom, const LTVector& vDir);		// M-P5-27: her foot; whether it met a body
// M-P8-04: hands (0 the left, 1 the right).  A fist that meets a body, which it
// moves; a hand takes hold of one near it, pulls it where it goes, and lets go
bool        P5Ragdoll_Punch(const LTVector& vFrom, const LTVector& vTo, const LTVector& vDir, float fHow);
bool        P5Ragdoll_Near(const LTVector& vAt);
bool        P5Ragdoll_Grab(int nHand, const LTVector& vAt);
bool        P5Ragdoll_Keep(int nHand, const LTVector& vAt, int nLimb);	// M-P8-07: he died, held by that (p8_hold.cpp)
bool        P5Ragdoll_On();
bool        P5Ragdoll_Living(HOBJECT hObj, const LTVector& vFrom, const LTVector& vTo, float* pFar, LTVector* pAt, int* pWhere = 0);	// ..he is one now: how far from that way, and where (a P8W_)
bool        P5Ragdoll_Throat(HOBJECT hObj, LTVector* pFrom, LTVector* pTo);	// M-P8-26: he is one: his neck
bool        P5Ragdoll_Seize(int nHand, HOBJECT hObj, const LTVector& vAt);	// M-P8-20: he lives
bool        P5Ragdoll_Pull(int nHand, const LTVector& vTo);		// each frame; false: it has slipped away
void        P5Ragdoll_Let(int nHand, const LTVector& vVel);
// M-P8-25: a place on a body, to which something is stuck: the nearest to that way (hObj:
// only on his), and each frame where it is and how it is turned; false: he is no longer there
struct P5Pin { CP5Ragdoll* pDoll; int nPart; float fAlong; };
bool        P5Ragdoll_Pin(const LTVector& vFrom, const LTVector& vTo, float fMost, HOBJECT hObj, P5Pin* pPin, LTVector* pAt);
bool        P5Ragdoll_PinAt(const P5Pin& pin, LTVector* pAt, LTVector* pAxes);
// M-P8-37: what a blade leaves on him, alive (hObj) or a body (pPin): where it went
// through him, what its cut is square to, which way is out of him (LTNULL: to vHand)
void        P5Marks_Add(HOBJECT hObj, const P5Pin* pPin, const LTVector& vAt, const LTVector& vSquare, const LTVector* pOut,
						const LTVector& vHand, bool bStab, float fHow);
// M-P8-38: the cut that a blade in him makes as it is drawn on, from where to where; vOut:
// out of him; bNew: another one
void        P5Marks_Grow(HOBJECT hObj, const P5Pin* pPin, const LTVector& vFrom, const LTVector& vTo, const LTVector& vOut, bool bNew);
// ..who is hit with a fist, a foot, a weapon: how that sounds, and the bruise
void        P5Body_Struck(HOBJECT hObj, const P5Pin* pPin, const LTVector& vAt, const LTVector& vDir, float fHow, bool bGun, bool bHead, bool bHeard);
void        P5Ragdoll_PunchHim(HOBJECT hObj, const LTVector& vAt, const LTVector& vDir, float fHow);	// he lives, and lies there or hangs
void        P5Ragdoll_Tug(const P5Pin& pin, const LTVector& vBy, float fTime);	// something stuck in him is pulled that far off
void        P5Marks_Update(float fTime);
void        P5Marks_Reset();
void        P5Ragdoll_End(CP5Ragdoll* pDoll);				// the body goes

#endif

#endif // __P5_RAGDOLL_H__
