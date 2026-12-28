// p8_take.h -- package P8 (MODERN.md), M-P8-12: what the left hand points at is
// taken with X.  See p8_take.cpp.  Native port only (NOLF_NATIVE).
#ifndef __P8_TAKE_H__
#define __P8_TAKE_H__
#ifdef NOLF_NATIVE
void P8Take_Init();
void P8Take_Hand(int n);		// M-P8-19: the right one (1), while the left has the weapon
// Each frame: where the left hand is and points, and whether it can.  True: there
// is something for it, at vAt
bool P8Take_Update(bool bOn, const LTVector& vHand, const LTVector& vDir, LTVector& vAt);
// The button (CGameClientShell::DoActivate).  True: it is done.  Else vPos and vDir
// are where to look for a door or a switch, if the hand points at one
bool P8Take_Press(LTVector& vPos, LTVector& vDir);
#endif
#endif // __P8_TAKE_H__
