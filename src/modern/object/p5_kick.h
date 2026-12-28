// p5_kick.h -- M-P5-27 (MODERN.md): the player's kick, the server's side.
// See p5_kick.cpp.  Native port only (NOLF_NATIVE).

#ifndef __P5_KICK_SERVER_H__
#define __P5_KICK_SERVER_H__

#ifdef NOLF_NATIVE

class CPlayerObj;

const LTFLOAT c_fP5KickDamage	= 3.465f;		// most of them have 25 hit points
const LTFLOAT c_fP5KickPlayers	= 23.1f;	// ..and players in a tactical game 100
const LTFLOAT c_fP5KickStumble	= 1.3f;		// seconds until he fights again
const LTFLOAT c_fP5KickDown		= 0.6f;		// seconds on the ground, before he gets up
const LTFLOAT c_fP5KickHits		= 2.0f;		// two hits within these seconds stagger him
const LTFLOAT c_fP5KickSpeed	= 209.0f;	// he goes back so fast
const LTFLOAT c_fP5KickSlow		= 340.0f;	// and slows down so much a second: 64 units

void P5Kick_Do(CPlayerObj* pPlayer, LTVector vDir);
void P8Punch_Do(CPlayerObj* pPlayer, LTVector vAt, LTVector vHow, uint8 nFlags);	// M-P8-04

#endif

#endif // __P5_KICK_SERVER_H__
