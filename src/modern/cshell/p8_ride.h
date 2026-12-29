// p8_ride.h -- M-P8-18 (MODERN.md): hands on the handlebars, in a headset.  See
// p8_ride.cpp.  Native port only (NOLF_NATIVE).

#ifndef __P8_RIDE_H__
#define __P8_RIDE_H__

#ifdef NOLF_NATIVE

struct VRGun;

void P8Ride_Init();
// The handlebars and the hands before her this frame.  g has the space of the
// player's-view model already; the room: what of it (metres) is at vEye in the
// world, how far it is turned there, and how many units a metre is
void P8Ride_Hands(VRGun& g, HOBJECT hModel, const LTVector& vEye, const float* pHead, float fRoom, float fWorld);
// M-P5-44: with her own hands about.  Which of the real ones, 0 left and 1 right,
// may take the bars; whether one has them, or is there with nothing in it; and
// where it is then, as VRGun::Left
void P8Ride_May(bool bLeft, bool bRight);
bool P8Ride_Holds(int nHand);
bool P8Ride_At(int nHand);
bool P8Ride_Grip(int nHand, float* pTo);
bool P8Ride_Busy();						// a hand has the bars, or is about to: the left grip is no button
void P8Ride_End();
void P8Ride_KeepOff(HOBJECT hBody);		// its front does not go into walls
// Whether the hands steer; how far, -1 (left) to 1
bool P8Ride_Steers(float* pHow);
void P8Ride_Shown(float fHow);			// ..and else how far the stick does: the bars show it

#endif

#endif // __P8_RIDE_H__
