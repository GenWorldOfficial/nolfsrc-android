// p5_ragdoll.h -- M-P5-22 (MODERN.md): bodies fall as they are pushed.
// See p5_ragdoll.cpp.  Native port only (NOLF_NATIVE).

#ifndef __P5_RAGDOLL_H__
#define __P5_RAGDOLL_H__

#ifdef NOLF_NATIVE

class CP5Ragdoll;

void        P5Ragdoll_Init();								// console variables
CP5Ragdoll* P5Ragdoll_Start(HOBJECT hBody, int nBodyState);	// LTNULL: this body keeps its death animation
CP5Ragdoll* P5Ragdoll_Rest(HOBJECT hBody, int nBodyState);	// one that lies there already: likewise
void        P5Ragdoll_Blast(const LTVector& vAt, float fRadius);	// an explosion
void        P5Ragdoll_Update(CP5Ragdoll* pDoll);			// once a frame
void        P5Ragdoll_Shot(const LTVector& vFrom, const LTVector& vDir, float fRange, float fDamage);	// the player's bullet
bool        P5Ragdoll_Kick(const LTVector& vFrom, const LTVector& vDir);		// M-P5-27: her foot; whether it met a body
void        P5Ragdoll_End(CP5Ragdoll* pDoll);				// the body goes

#endif

#endif // __P5_RAGDOLL_H__
