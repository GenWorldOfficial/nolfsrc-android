// shots.h -- M-P5-38 (MODERN.md): bullets that fly, told by the server
// (object/p5_shots.cpp) and drawn by the client (cshell/p5_shots.cpp), which
// in a single player game are one process.  native/plat/nolfplat_system.cpp
// keeps it.  The native port only.

#ifndef __SHOTS_H__
#define __SHOTS_H__

enum { SHOT_NONE, SHOT_FLIES, SHOT_OVER, SHOT_IN_BODY };	// (the last: over, and in one who lies there)

enum { c_nShots = 96 };

struct ShotNote
{
	int   nId;							// another each time the place is used
	int   nState;
	int   bMine;						// the player's
	int   nWeapon, nAmmo;
	float aSeen[3];						// where the gun is seen to be
	float aFrom[3];						// where it began: her eyes, or his gun
	float aAt[3], aDir[3], fSpeed;		// now
};

// What the client asks for, anew each frame.
struct ShotRules
{
	int   bOn;
	float fMine, fTheirs, fRifles;		// units a second; and what rifles have more, times
	float fSlow;						// in bullet time, times
	float fLead;						// how well they aim ahead of who runs, 0..1
	float fThick;						// more than her body, standing
	// how the player holds herself (p6_shape.h)
	float fYaw, fPitch, fLean, fHead;
	int   nStance;
};

extern "C" void plat_ShotSet(int nPlace, const ShotNote* pNote);
extern "C" int  plat_ShotGet(int nPlace, ShotNote* pNote);			// its state
extern "C" void plat_ShotRulesSet(const ShotRules* pRules);
extern "C" void plat_ShotRulesGet(ShotRules* pRules);

#endif // __SHOTS_H__
