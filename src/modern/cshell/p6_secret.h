// p6_secret.h -- M-P6-23 (MODERN.md): the Cassette Runner is locked until a code
// is entered in the main menu: both triggers held, up up down down left right left
// right, and both let go.  The native port only.

#ifndef __P6_SECRET_H__
#define __P6_SECRET_H__

#ifdef NOLF_NATIVE

struct P7PadState;

bool P6Secret_Open();							// he can be chosen
bool P6Secret_Update(const P7PadState& pad);	// once a frame; true: the pad is the code's, not the menu's
bool P6Secret_Holding();						// the keys are
bool P6Secret_Found();							// it was just entered (said once)

// The fanfare: how long it has been going, and what is drawn of it over the menu
const float P6SECRET_LONG = 9.0f;
const float P6SECRET_HIT = 1.20f;				// the growl comes again: he stands, and the banner opens
void P6Secret_Play();
void P6Secret_Draw(HSURFACE hDest, float fTime);

#endif // NOLF_NATIVE

#endif // __P6_SECRET_H__
