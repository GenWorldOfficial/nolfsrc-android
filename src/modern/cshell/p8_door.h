// p8_door.h -- M-P5-42 (MODERN.md): a hand of the headset's at a door.  See
// p8_door.cpp.  Native port only (NOLF_NATIVE).

#ifndef __P8_DOOR_H__
#define __P8_DOOR_H__

#ifdef NOLF_NATIVE

bool P8Door_Near(const LTVector& vAt);					// there is one to take hold of
bool P8Door_Take(int nHand, const LTVector& vAt);		// 0: the left hand; it has it
bool P8Door_Pull(int nHand, const LTVector& vAt, float fScale, float fTime);	// false: it slipped off
void P8Door_Let(int nHand);
void P8Door_Walk(HLOCALOBJ hBody, const LTVector& vWay);	// she wants to go that way

#endif

#endif // __P8_DOOR_H__
