// p6_tactical.h -- M-P6-18 (MODERN.md): tactical multiplayer, the client's
// side.  See p6_tactical.cpp; the others' bodies are posed in p5_third.cpp.
// Native port only (NOLF_NATIVE).

#ifndef __P6_TACTICAL_CLIENT_H__
#define __P6_TACTICAL_CLIENT_H__

#ifdef NOLF_NATIVE

#include "p6_mode.h"

void P6Tac_SetMode(int nMode);					// MID_MULTIPLAYER_DATA
bool P6Tac_On();								// the game is a tactical one
bool P6Tac_TeamRounds();						// ..whose teams score by rounds
void P6Tac_Wins(int nTeam1, int nTeam2);
bool P6Tac_Moves();								// a game with prone, slide, dive, leaning, the kick
bool P6Tac_Outside();							// M-P8-36: in a headset, but the game is not one for headsets: seen from behind her
bool P6Tac_Watches();							// the player is dead, and looks on
void P6Tac_NextOne();							// ..at another one
void P6Tac_Watch(HLOCALOBJ hCamera);			// the camera there, before it draws
void P6Tac_Send(int nWay, bool bRun, float fLean, float fHead, float fTime);	// how the player holds himself, when it changes
void P6Tac_Hands(const LTVector& vRight, const LTVector& vLeft, const LTVector& vWay);	// M-P6-21
void P6Tac_Hosted(int nChoice, NetGame* pGame);	// the levels and kinds of a game that is hosted

#endif

#endif // __P6_TACTICAL_CLIENT_H__
