// p5_blood.h -- M-P5-24 (MODERN.md): blood in the air and on the ground.
// See p5_blood.cpp.  Native port only (NOLF_NATIVE).

#ifndef __P5_BLOOD_H__
#define __P5_BLOOD_H__

#ifdef NOLF_NATIVE
void  P5Blood_Init();
void  P5Blood_Update(float fTime);			// once a frame
void  P5Blood_Reset();						// a level ends or begins
bool  P5Blood_Gore();		// M-P8-38: whether the game shows any
float P5Blood_Amount();						// 0: none is wanted
void  P5Blood_Hit(const LTVector& vAt, const LTVector& vDir, bool bBody, float fDamage = 40.0f, bool bHead = false, bool bLight = false);	// a bullet, on its way along vDir; bBody: into a ragdoll
void  P5Blood_Gib(const LTVector& vAt, const LTVector& vDir, float fBig);			// something comes off: 1 a limb
void  P5Blood_Spurt(const LTVector& vAt, const LTVector& vOut, float fHow);			// from a wound, 0..1
void  P5Blood_Cut(const LTVector& vAt, const LTVector& vDir, float fHow);	// M-P8-25: a blade, near her eyes: 0..1
void  P5Blood_Drip(const LTVector& vFrom);	// one drop falls
void  P5Blood_Smear(const LTVector& vOver);	// what bleeds is dragged over the floor
void  P5Blood_Hand(const LTVector& vAt, const LTVector& vOut);	// M-P5-41: a wet hand on a wall, or along it
void  P5Blood_Splat(const IntersectInfo& info, const char* pFile, float fFrom, float fTo, bool bMultiply, float fLife);	// M-P5-52: one of the game's own
void  P5Blood_Pool(const LTVector& vOver);	// under one that lies still
void  P5Blood_Patch(int nPatch, const LTVector& vAt, float fSize);	// wet cloth: anew each frame
int   P5Blood_NewPatch();
#endif

#endif // __P5_BLOOD_H__
