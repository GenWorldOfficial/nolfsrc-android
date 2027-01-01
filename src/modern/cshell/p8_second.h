// p8_second.h -- package P8 (MODERN.md), M-P8-15: a weapon of its own in the
// left hand, in a headset.  See p8_second.cpp.  Native port only (NOLF_NATIVE).

#ifndef __P8_SECOND_H__
#define __P8_SECOND_H__

#ifdef NOLF_NATIVE

struct WEAPON;

// How a weapon lies in the left hand: its handle, forward and up, in the
// controller's axes, metres
struct P8Lies { LTVector vAt, vF, vU; };

// What it is told each frame (p8_vr.cpp): the world's places and axes
struct P8SecondHand
{
	bool     bKnown;
	LTVector vHand;				// the fist
	LTVector vAt, vR, vU, vF;	// the weapon's handle, and how it points, as the hand has it
	LTVector vMuzzle;			// from the handle: right, up, forward, units of the world
	float    fReach;			// how long that is
	int      nNode;				// the model's joint that carries it, its axes when it is held straight,
	LTVector vX, vY, vHandle;	// and from there the handle (p8_vr.cpp, c_Guns)
	float    fScale;			// units of the world to one of the model's
	float    fTrigger;
	bool     bBelt;				// the hand is at the belt
	LTVector vVel;				// how it moves, units a second
	LTVector vTurn;				// ..and turns
	float    fCm;
	float    fTime;
};

void P8Second_Init();
bool P8Second_Can();							// this game has it
bool P8Second_On();
int  P8Second_Id();								// or WMGR_INVALID_ID
bool P8Second_Busy();							// it fires, or is being loaded
bool P8Second_Long();							// a rifle: it is only carried
int  P8Second_Clip();
int  P8Second_Uses(int nAmmoId);				// how many of these rounds are in it
bool P8Second_Fires(const WEAPON* pWeapon);		// a left hand could shoot with it
P8Lies& P8Second_Lies();
void P8Second_Take(int nWeaponId, int nAmmoId, int nClip, bool bLong, const P8Lies& lies, float fFrom);	// fFrom: 1, it moves from there into the fist
float P8Second_From(float fTime);				// 1 to 0: on its way there
int  P8Second_Draw(int nWeaponId);				// from its holster, loaded; how many rounds
void P8Second_End();
void P8Second_Fall(const P8SecondHand& h);		// let go of
void P8Second_Update(const P8SecondHand& h, bool bPlay);
void P8Second_Hide();
void P8Second_Button(const P8SecondHand& h);	// M-P8-42: its magazine falls out
int  P8Second_Out();							// ..and is: the joint of it, or -1
int  P8Second_Swing(float* pRows);				// ..it has swung open: the joint that did, and how, in the world
HOBJECT P8Second_Object();						// as it is seen: her own model of it, arms and all
void P8Second_Mirror(LTVector& vAt, LTVector& vR);	// M-P8-32: the plane through its handle that parts left from right

#endif

#endif // __P8_SECOND_H__
