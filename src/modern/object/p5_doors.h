// p5_doors.h -- M-P5-42 (MODERN.md): doors that swing.  See p5_doors.cpp; the
// door's own part is in RotatingDoor.h.  Native port only (NOLF_NATIVE).

#ifndef __P5_DOORS_H__
#define __P5_DOORS_H__

#ifdef NOLF_NATIVE

class CPlayerObj;

// A foot (or a fist) meets it at vAt; false: it is none that swings
LTBOOL P5Door_Kick(CPlayerObj* pPlayer, HOBJECT hObj, const LTVector& vAt, const LTVector& vDir, LTBOOL bKick);
void P5Door_Hand(CPlayerObj* pPlayer, uint8 nDo, HOBJECT hObj, const LTVector& vAt);	// CP_DOOR

#endif

#endif // __P5_DOORS_H__
