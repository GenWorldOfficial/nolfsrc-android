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

// M-P8-37: cuts a blade left on somebody, alive or not. The renderer lays them on
// his skin (render/mr_marks.h). In the node's own space, as bites are
enum { MARK_SLASH, MARK_STAB, MARK_RUNS, MARK_BRUISE };
struct BodyMark
{
	int   nNode, nKind;
	float aAt[3];			// its middle, on the skin; of what runs down: the top
	float aAlong[3];		// half as long as it is (what runs: all of it)
	float aAcross[3];		// half as wide
	float aOut[3];			// out of him, as long as he is thick there
	float fAge;
	float fHow;				// M-P8-38: how much of a bruise it is
};
struct BodyMarks { int nMarks; BodyMark a[32]; };

extern "C" void plat_MarksSet(unsigned nObject, const BodyMarks* pMarks);	// LTNULL: none
extern "C" int  plat_MarksOf(unsigned nObject, BodyMarks* pMarks);

#endif // __GIBS_H__
