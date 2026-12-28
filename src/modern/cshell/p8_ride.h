// p8_ride.h -- M-P8-19 (MODERN.md): hands on the handlebars, in a headset.  See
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
bool P8Ride_Busy();						// a hand has the bars, or is about to: the left grip is no button
void P8Ride_End();
void P8Ride_KeepOff(HOBJECT hBody);		// its front does not go into walls
// Whether the hands steer; how far, -1 (left) to 1
bool P8Ride_Steers(float* pHow);
void P8Ride_Shown(float fHow);			// ..and else how far the stick does: the bars show it

#endif

#endif // __P8_RIDE_H__
