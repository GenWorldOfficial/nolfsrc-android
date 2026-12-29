// p8_hold.h -- package P8 (MODERN.md), M-P8-07: hands that take hold of the
// living.  See p8_hold.cpp.  Native port only (NOLF_NATIVE).

#ifndef __P8_HOLD_H__
#define __P8_HOLD_H__

#ifdef NOLF_NATIVE

void P8Hold_Init();
bool P8Hold_Near(const LTVector& vAt);					// a wrist, a weapon or a leg to take
bool P8Hold_Take(int nHand, const LTVector& vAt);
bool P8Hold_Pull(int nHand, const LTVector& vAt, float fScale, float fTime);	// each frame; false: he is out of the hand
void P8Hold_Let(int nHand, const LTVector* pVel = LTNULL);	// how the hand moves
bool P8Hold_Died(int nHand);							// ..because he died: there is a body soon
int  P8Hold_Limb(int nHand);							// ..by which it had him: arms, legs; the left first; -1: anywhere
void P8Hold_Loose(HOBJECT hObj);						// the server says so

// The held arm or leg goes where the hand has it (NodeController.cpp)
bool P8Hold_Has(HOBJECT hObj);
void P8Hold_Node(HOBJECT hObj, HMODELNODE hNode, LTMatrix* pMat);

#endif

#endif // __P8_HOLD_H__
