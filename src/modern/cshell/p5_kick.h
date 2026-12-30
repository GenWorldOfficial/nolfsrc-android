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
void  P5Kick_Update();		// once the camera is where it is this frame
void  P5Kick_Reset();		// a world ends

// M-P5-28: the leg, p5_kickleg.cpp
void  P5Leg_Model(const char* pModel, const char* pSkin1, const char* pSkin2);	// what the player looks like
bool  P5Leg_Wears(char* pModel, char* pSkin1, char* pSkin2);	// (MAX_CS_FILENAME_LEN each)
void  P5Leg_Start();
void  P5Leg_Update();
void  P5Leg_End();

#endif

#endif // __P5_KICK_H__
