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
	P6MODE_COUNT
};

inline bool P6Mode_Tactical(int n) { return n >= P6MODE_TAC_HVU && n < P6MODE_COUNT; }
inline bool P6Mode_Rounds(int n) { return n == P6MODE_TAC_LAST || n == P6MODE_TAC_TEAMS; }

// what it is to the original's code
inline GameType P6Mode_Type(int n)
{
	return n <= P6MODE_NONE || n >= P6MODE_COUNT ? DEATHMATCH :
		n == P6MODE_HVU || n == P6MODE_TAC_HVU || n == P6MODE_TAC_TEAMS ? COOPERATIVE_ASSAULT : DEATHMATCH;
}

// CP_BODY's first byte, and MID_P6_BODIES'
#define P6BODY_STANCE(n)	((n) & 3)			// P5Stance (p5_stance.h)
#define P6BODY_WAY(n)		(((n) >> 2) & 3)	// plat_ThirdLegs
#define P6BODY_RUN			16
#define P6BODY_KICK			32					// (the server's word: just now)
const float c_fP6LowDims = 14.0f;				// half the height of one who lies

#endif // __P6_MODE_H__
