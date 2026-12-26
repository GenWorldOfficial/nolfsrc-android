// ----------------------------------------------------------------------- //
//
// MODULE  : p5_lean.h
//
// PURPOSE : Package P5 (MODERN.md), M-P5-20: leaning around corners.  See
//           p5_lean.cpp.  Compiled only with NOLFSRC_MODERN.
//
// ----------------------------------------------------------------------- //

#ifndef __P5_LEAN_H__
#define __P5_LEAN_H__

void  P5Lean_Init();								// console variables and actions (P5_OnEngineInitialized)
void  P5Lean_Reset();								// upright at once: a new level, a loaded game
void  P5Lean_Command(int nCommand, bool bOn);		// LeanLeft and LeanRight, pressed and let go
void  P5Lean_Update(float fFrameTime);				// once a frame (CGameClientShell::Update)
void  P5Lean_MoveFlags(uint32* pdwFlags);			// leaning is done walking (CMoveMgr, VehicleMgr has none of it)
void  P5Lean_AdjustCamera(LTVector& vPos);			// the first-person camera's place
float P5Lean_Amount();								// how far out it is, -1 (left) to 1
float P5Lean_Roll();								// and its tilt, radians

#endif // __P5_LEAN_H__
