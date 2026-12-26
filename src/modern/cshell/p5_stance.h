// p5_stance.h -- M-P5-36 (MODERN.md): lying down, the slide and the dive.
// See p5_stance.cpp.  Native port only (NOLF_NATIVE).

#ifndef __P5_STANCE_H__
#define __P5_STANCE_H__

#ifdef NOLF_NATIVE
class CMoveMgr;

enum P5Stance { P5ST_NONE, P5ST_PRONE, P5ST_SLIDE, P5ST_DIVE };

void     P5Stance_Init();
void     P5Stance_Reset();								// a level begins
bool     P5Stance_Command(int nCommand, bool bOn);		// Duck, Jump and Prone come through here; whether it is taken
P5Stance P5Stance_Is();
bool     P5Stance_Low();								// any of them
float    P5Stance_Dims();								// half her height then, or 0
void     P5Stance_MoveFlags(uint32* pdwFlags);
void     P5Stance_Move(CMoveMgr* pMove, float fTime);	// once a frame, before she is moved
bool     P5Stance_Stays();								// M-P5-37: fallen, and not to go anywhere yet
float    P5Stance_Speed();								// what the walking speed is times
void     P5Stance_AdjustCamera(LTVector& vEye);			// her eyes, wherever the view is
float    P5Stance_Roll();								// of the view in first person
float    P5Stance_Share(P5Stance eStance);				// how much of it there is to be seen, 0..1
void     P5Stance_Shares(float* pShare, P5Stance eStance, float fTime);	// each on its way to 0 or 1
float    P5Stance_Head();								// M-P5-37: which way her head is from her feet then, in the world
float    P5Stance_Crawl();								// how far she has crawled, in turns of her legs (radians)
#endif

#endif // __P5_STANCE_H__
