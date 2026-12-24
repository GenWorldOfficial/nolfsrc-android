// p8_vr.h -- package P8 (MODERN.md): the player's view in a headset.  See
// p8_vr.cpp.  Native port only (NOLF_NATIVE).

#ifndef __P8_VR_H__
#define __P8_VR_H__

#ifdef NOLF_NATIVE

void P8VR_Init();							// console variables (P5_OnEngineInitialized)
bool P8VR_On();								// the program was started for a headset, and has one
bool P8VR_View();							// the player's view is the headset's now

// CGameClientShell's camera: where it is, and the way she looks
void P8VR_Camera(LTVector& vPos);
bool P8VR_Look(LTFLOAT* pYaw, LTFLOAT* pPitch, float* pOffsets);
void P8VR_BeginScene(HLOCALOBJ hCamera);	// before RenderCamera

// A fade over the whole view, 0 to 1; false: draw it flat
bool P8VR_Fade(LTFLOAT fDark);

#endif

#endif // __P8_VR_H__
