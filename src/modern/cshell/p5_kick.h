// p5_kick.h -- M-P5-27 (MODERN.md): a kick. See p5_kick.cpp.
// Native port only (NOLF_NATIVE).

#ifndef __P5_KICK_H__
#define __P5_KICK_H__

#ifdef NOLF_NATIVE

void  P5Kick_Init();		// console variables and the action (P5_OnEngineInitialized)
void  P5Kick_Command();		// Kick pressed
void  P5Kick_Reload();		// Reload pressed, with nothing to reload
float P5Kick_Pitch();		// what the view does meanwhile, radians
float P5Kick_Roll();

#endif

#endif // __P5_KICK_H__
