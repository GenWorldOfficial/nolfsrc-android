// p5_shots.h -- M-P5-38 (MODERN.md): bullets that fly, the server's side.
// See p5_shots.cpp.  Native port only (NOLF_NATIVE).

#ifndef __P5_SHOTS_SERVER_H__
#define __P5_SHOTS_SERVER_H__

#ifdef NOLF_NATIVE

class CProjectile;
class CWeapon;
struct WFireInfo;

CProjectile* P5Shots_New(CWeapon* pWeapon, WFireInfo& info);	// one to be fired, or LTNULL: at once, as ever
bool         P5Shots_Launch(CProjectile* pProj);				// it was one of those, and is on its way
void         P5Shots_Aim(WFireInfo& info, const LTVector& vStraight, int nVectors);	// M-P8-11: hers go where the hand points
bool         P5Shots_NotHer(HOBJECT hObj);						// (the player's box is not what they hit)
void         P5Shots_Gone(HOBJECT hWho);						// he who fired is no more
void         P5Shots_Update();
void         P5Shots_Reset();									// a level ends or begins

#endif

#endif // __P5_SHOTS_SERVER_H__
