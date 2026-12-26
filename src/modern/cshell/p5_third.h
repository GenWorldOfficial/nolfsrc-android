// p5_third.h -- M-P5-34 (MODERN.md): over the shoulder.
// See p5_third.cpp.  Native port only (NOLF_NATIVE).

#ifndef __P5_THIRD_H__
#define __P5_THIRD_H__

#ifdef NOLF_NATIVE
void  P5Third_Init();
void  P5Third_Reset();									// a level begins
void  P5Third_Toggle();									// the cheat, and its key (M-P5-35)
void  P5Third_Shoulder();								// M-P5-35: the camera to the other shoulder
bool  P5Third_Wanted();									// it is switched on
bool  P5Third_On();										// and that is what is seen now
void  P5Third_Update(float fTime);						// once a frame
bool  P5Third_Zoom(int nCommand);						// a zoom command; whether it meant to aim
float P5Third_Fov();									// what the field of view is times
void  P5Third_Camera(LTVector& vPos, LTRotation& rRot);
void  P5Third_Pose(float fTime);						// her body, before it is drawn
bool  P5Third_Chain(HOBJECT hBody, NodeControlFn pFn, void* pUser);	// the game's own node control; whether it is taken
void  P5Third_Kick();
bool  P5Third_Look(LTVector& vFrom, LTVector& vDir);	// from her eyes to what the reticle is on
bool  P5Third_Blocked(int nWidth, int nHeight, int* pX, int* pY);	// something is in the way of that: where on the screen
LTVector P5Third_Eye();
#endif

#endif // __P5_THIRD_H__
