// p5_shots.h -- M-P5-38 (MODERN.md): bullets that fly, as they are seen and
// heard.  See p5_shots.cpp.  Native port only (NOLF_NATIVE).

#ifndef __P5_SHOTS_H__
#define __P5_SHOTS_H__

#ifdef NOLF_NATIVE
class P5Drawing;

void P5Shots_Init();
void P5Shots_Reset();								// a level ends or begins
void P5Shots_Update(float fTime);					// once a frame
void P5Shots_Draw(P5Drawing& d);					// from p5_debris.cpp
bool P5Shots_Fly();									// bullets do, in this game
bool P5Shots_Light(int nWeapon);						// M-P5-32: a pistol's bullet: small holes
bool P5Shots_InBody(const LTVector& vAt);			// the player's bullet that ended there is in one who lies there: his ragdoll bleeds
#endif

#endif // __P5_SHOTS_H__
