// p5_hook.h -- M-P5-50 (MODERN.md): what the zip cord holds on to. See p5_hook.cpp.
// Native port only (NOLF_NATIVE).

#ifndef __P5_HOOK_H__
#define __P5_HOOK_H__

#ifdef NOLF_NATIVE

struct P5HookSpot
{
	int			eIs;		// P5Hook_Spots
	HOBJECT		hObj;		// the game's own hook
	LTVector	vPoint, vNormal;
};
enum P5Hook_Spots { P5H_NONE, P5H_HOOK, P5H_WOOD, P5H_LADDER };

void P5Hook_Init();			// console variables (P5_OnEngineInitialized)
bool P5Hook_Find(const LTVector& vFrom, const LTVector& vDir, P5HookSpot* pSpot, bool bAll = false);	// at or near the aim
bool P5Hook_Press(const LTVector& vFrom, const LTVector& vDir);	// Fire: is there something? It is kept
bool P5Hook_Shot(P5HookSpot* pSpot);				// ..and this is it
bool P5Hook_Fly(const P5HookSpot& spot);			// off to it (wood, a ladder)
bool P5Hook_On();									// ..and on the way, or hanging there
bool P5Hook_Move(HOBJECT hBody, float fSpeed, LTVector& vVel);	// a frame of it; false: let go
void P5Hook_Off();

#endif

#endif // __P5_HOOK_H__
