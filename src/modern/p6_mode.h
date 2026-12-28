// p6_mode.h -- M-P6-18 (MODERN.md): the kinds of multiplayer game a host may
// choose (NetGameType): the original's two, and the tactical ones, which are
// played in third person, with prone, slide, dive, leaning and the kick.
// Shared by the client and the server.  Native port only.

#ifndef __P6_MODE_H__
#define __P6_MODE_H__

#include "NetDefs.h"

enum P6Mode
{
	P6MODE_NONE,				// single player
	P6MODE_HVU,					// COOPERATIVE_ASSAULT
	P6MODE_DM,					// DEATHMATCH
	P6MODE_TAC_HVU,
	P6MODE_TAC_DM,
	P6MODE_TAC_LAST,			// rounds, one life each: the last one standing
	P6MODE_TAC_TEAMS,			// ..the last team
	P6MODE_TAC_ALL,				// one after the other: only as a choice, never of a level
	// M-P6-21: the same for headsets.  Only choices as well: a level is played as
	// what P6Mode_Plays says, and each sees it as he has it
	P6MODE_VR_HVU,
	P6MODE_VR_DM,
	P6MODE_VR_LAST,
	P6MODE_VR_TEAMS,
	P6MODE_VR_ALL,
	P6MODE_COUNT
};

inline bool P6Mode_VR(int n) { return n >= P6MODE_VR_HVU && n < P6MODE_COUNT; }
inline int  P6Mode_Plays(int n) { return P6Mode_VR(n) ? n - P6MODE_VR_HVU + P6MODE_TAC_HVU : n; }

inline bool P6Mode_Tactical(int n) { return n >= P6MODE_TAC_HVU && n < P6MODE_COUNT; }
inline bool P6Mode_Rounds(int n) { n = P6Mode_Plays(n); return n == P6MODE_TAC_LAST || n == P6MODE_TAC_TEAMS; }

// what it is to the original's code
inline GameType P6Mode_Type(int n)
{
	n = P6Mode_Plays(n);
	return n <= P6MODE_NONE || n >= P6MODE_COUNT ? DEATHMATCH :
		n == P6MODE_HVU || n == P6MODE_TAC_HVU || n == P6MODE_TAC_TEAMS ? COOPERATIVE_ASSAULT : DEATHMATCH;
}

// CP_BODY's first byte, and MID_P6_BODIES'
#define P6BODY_STANCE(n)	((n) & 3)			// P5Stance (p5_stance.h)
#define P6BODY_WAY(n)		(((n) >> 2) & 3)	// plat_ThirdLegs
#define P6BODY_RUN			16
#define P6BODY_KICK			32					// (the server's word: just now)
#define P6BODY_HANDS		64					// (the same: P6HANDS_BYTES follow)

// M-P6-21, CP_VRHANDS: where a player's hands are, from the middle of his
// object, turned as he is: right, up, forward for the right and the left hand,
// in units of 1 / c_fP6Hand; and which way what the right one has points, from
// where he is turned to: across (a 127th of half a circle), up (of a quarter)
#define P6HANDS_BYTES		8
const float c_fP6Hand = 1.4f;
const float c_fP6LowDims = 14.0f;				// half the height of one who lies

#endif // __P6_MODE_H__
