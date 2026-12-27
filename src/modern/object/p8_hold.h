// p8_hold.h -- M-P8-07 (MODERN.md): the living, held; the server's side.
// See p8_hold.cpp.  Native port only (NOLF_NATIVE).

#ifndef __P8_HOLD_SERVER_H__
#define __P8_HOLD_SERVER_H__

#ifdef NOLF_NATIVE

class CPlayerObj;

void P8Hold_Do(CPlayerObj* pPlayer, uint8 nWhat, HOBJECT hObj, LTVector vPull);
void P8Take_Do(CPlayerObj* pPlayer, HOBJECT hObj);		// M-P8-12

#endif

#endif // __P8_HOLD_SERVER_H__
