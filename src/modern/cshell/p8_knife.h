// p8_knife.h -- package P8 (MODERN.md), M-P8-25: a knife, in a headset.  See
// p8_knife.cpp.  Native port only (NOLF_NATIVE).

#ifndef __P8_KNIFE_H__
#define __P8_KNIFE_H__

#ifdef NOLF_NATIVE

struct VRGun;

// A real hand, each frame (p8_vr.cpp): in the world, its axes a unit long
struct P8KnifeHand
{
	bool     bKnown;
	bool     bFree;				// nothing else is in it, nor has it anything to do
	LTVector vAt;				// the middle of the fist
	LTVector vUp, vFront, vSide;	// out of the fist by the thumb; along the fingers' first bones; the rest
	LTVector vRoom;				// where the player's own arm has it, without her walking and turning
	float    fGrip, fTrigger;
};

void P8Knife_Init();
bool P8Knife_On();
// Where the sheath is on her: the handle's middle, the blade's way, the edge's; units a
// metre of the room, how she moves; bToggle: the grip is pressed again to let go
void P8Knife_Update(const P8KnifeHand* pHands, const LTVector& vSheath, const LTVector& vBlade, const LTVector& vEdge,
					const LTVector& vBody, float fUnits, bool bToggle, float fTime);
bool P8Knife_In(int nHand);						// it is in that hand
bool P8Knife_Has(int nHand);					// ..or that hand's grip is still for it alone
void P8Knife_Show(VRGun* pGun);
bool P8Knife_Hand(int nHand, float* pColumns);	// M-P8-26: it is stuck, and that hand with it
void P8Knife_Reset();
bool P8Knife_Pulls(HOBJECT hObj);				// M-P8-38: he is pulled at by it (NodeController.cpp)
void P8Knife_Node(HOBJECT hObj, HMODELNODE hNode, LTMatrix* pMat);
LTVector P8Knife_Place();						// from her head, metres: the sheath

#endif

#endif // __P8_KNIFE_H__
