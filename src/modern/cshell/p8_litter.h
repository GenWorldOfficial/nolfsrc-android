// p8_litter.h -- package P8 (MODERN.md), M-P8-16: magazines stay where they
// fell, in a headset.  See p8_litter.cpp.  Native port only (NOLF_NATIVE).

#ifndef __P8_LITTER_H__
#define __P8_LITTER_H__

#ifdef NOLF_NATIVE

struct WEAPON;
struct VRGun;

// What falls does so in the world, and stays there
struct P8Thing
{
	bool		bOn, bLies;
	LTVector	vAt, a[3];			// where what is held of it is; its axes
	LTVector	vVel, vTurn, vFloor;
	float		fThick, fAge;
	int			nBounced;
};
void P8Thing_Falls(P8Thing& t, float fTime);

// A cartridge on it: its middle, from what is held, in the thing's axes; its
// bullet points along the third of them (vrgun.h has the rest)
// (M-P8-42: or as its magazine has them, vAlong, with the plate under them: VRGUN_FOLLOWER)
enum { P8LITTER_ROUNDS = 5 };
struct P8LitterRound { LTVector vAt; float fLong, fBullet, fWide; int nTip; bool bNeck; LTVector vAlong, vUp; };

void P8Litter_Init();
// A magazine: the joint of that weapon's model, with what hangs on it; where on
// it (held, the model's units) it is held, and units of the world to one of those
void P8Litter_Magazine(const P8Thing& t, WEAPON* pWeapon, int nNode, const LTVector& vHeld, float fWorld, const P8LitterRound* pRounds, int nRounds);
void P8Litter_Loader(const P8Thing& t, const LTVector& vMiddle);	// a speed loader; its middle from what is held, units of the world
void P8Litter_Update(float fTime, VRGun* pGun);		// pGun: what is drawn there goes into it, or LTNULL
void P8Litter_End();

// (p8_vr.cpp) how a model that stands at the world's origin, as it was made, is
// to be turned and moved to be held straight, its handle there: rows
bool P8VR_HeldBy(HOBJECT hObj, const char* pModel, LTVector* pRows, LTVector& vTo);
float P8VR_Scale();								// M-P8-39: how large a weapon in the hand is
void P8VR_Wrists(HOBJECT hObj, int* pTwo);

#endif

#endif // __P8_LITTER_H__
