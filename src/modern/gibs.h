// gibs.h -- M-P5-33 (MODERN.md): what has come off a body, told by the game
// (cshell/p5_ragdoll.cpp) and drawn by the renderer (render/mr_gibs.h).
// native/plat/nolfplat_system.cpp keeps it.  The native port only.

#ifndef __GIBS_H__
#define __GIBS_H__

struct GibCut  { int nNode, bGone; };			// the model comes apart at this node; bGone: it is not there any more
struct GibBite { int nNode; float aAt[3], aDir[3], fRadius; };	// a piece is missing: where a line meets it, in the node's own space

struct Gibs
{
	int     nRoots, aRoots[5];					// where limbs and head begin: a bite stays on its side of these
	int     nCuts;
	GibCut  aCuts[9];
	int     nBites;
	GibBite aBites[10];
	float   fReach;								// how far from the body its pieces are
};

extern "C" void plat_GibsSet(unsigned nObject, const Gibs* pGibs);	// LTNULL: it is whole, or no more
extern "C" int  plat_GibsOf(unsigned nObject, Gibs* pGibs);			// 0: whole

#endif // __GIBS_H__
