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
bool  P5Third_At(LTVector& vAt);						// M-P8-36: and where that is
bool  P5Third_Look(LTVector& vFrom, LTVector& vDir);	// from her eyes to what the reticle is on
bool  P5Third_Blocked(int nWidth, int nHeight, int* pX, int* pY);	// something is in the way of that: where on the screen
LTVector P5Third_Eye();

// M-P6-18: the other players of a tactical game
void  P5Others_Hear(HMESSAGEREAD hMessage);				// MID_P6_BODIES
void  P5Others_Pose(float fTime);						// once a frame, before they are drawn
void  P5Others_Gone(HOBJECT hObj);
float P5Others_Dims(HOBJECT hObj);						// half his height lying, or 0
bool  P5Others_Shot(const LTVector& vFrom, const LTVector& vTo, float fMore, LTVector* pAt, HOBJECT* phObj);	// whom it meets first
LTBOOL P5Others_Filter(HOBJECT hObj, void* pUserData);	// ObjListFilterFn, and not them
bool  P5Others_Where(int& nWhich, LTVector& vPos);		// one of those who live
#endif

#endif // __P5_THIRD_H__
