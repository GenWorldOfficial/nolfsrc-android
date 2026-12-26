// p6_tactical.h -- M-P6-18 (MODERN.md): tactical multiplayer, the server's
// side.  See p6_tactical.cpp.  Native port only (NOLF_NATIVE).

#ifndef __P6_TACTICAL_SERVER_H__
#define __P6_TACTICAL_SERVER_H__

#ifdef NOLF_NATIVE

#include "p6_mode.h"

class CPlayerObj;

void P6Tac_Level(int nMode, int nRounds, int nRoundTime);						// a level begins
int  P6Tac_Mode();
bool P6Tac_On();									// this level is a tactical one
bool P6Tac_Rounds();
bool P6Tac_RoundIsLong();							// time to look for who is left
bool P6Tac_Body(CPlayerObj* pPlayer, uint8 nFlags, int8 nLean, uint8 nHead);	// CP_BODY
void P6Tac_Update();
bool P6Tac_MayRespawn(CPlayerObj* pPlayer);			// or he is to watch
CPlayerObj* P6Tac_Shot(HOBJECT hBy, const LTVector& vFrom, const LTVector& vTo, HOBJECT* pNot, int nNot, float fMore, LTVector* pAt, int* pPart);	// whom it meets first
const char* P6Tac_Node(int nPart, int nTry);		// ..and what the original calls that part of him
bool P6Tac_LevelOver(bool* pTime);					// of rounds

#endif

#endif // __P6_TACTICAL_SERVER_H__
