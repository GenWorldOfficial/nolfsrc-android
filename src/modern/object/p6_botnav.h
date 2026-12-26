// p6_botnav.h -- M-P6-19 (MODERN.md): the ways through a level, for bots.
// See p6_botnav.cpp.  Native port only (NOLF_NATIVE).

#ifndef __P6_BOTNAV_H__
#define __P6_BOTNAV_H__

#ifdef NOLF_NATIVE

// How one gets from one spot to the next
enum { BOTWAY_NONE, BOTWAY_WALK, BOTWAY_DROP, BOTWAY_JUMP, BOTWAY_LADDER };

void P6BotNav_Level();											// another level: forget the last one
void P6BotNav_Update(const LTVector* pPlaces, int nPlaces);		// once an update: works out ways, or searches among them
bool P6BotNav_Ready();
int  P6BotNav_Near(const LTVector& vPos, bool bAny = false);	// the spot one stands at, or -1; or the nearest, walls or not
LTVector P6BotNav_Pos(int nSpot);
int  P6BotNav_Kind(int nFrom, int nTo);
void P6BotNav_Ask(int nBot, int nFrom, int nTo, bool bElse);	// a route, please; or else to any other place
int  P6BotNav_Answer(int nBot, uint16* pSpots, int nMost);		// -1: not yet; 0: there is none; or how many
void P6BotNav_Forget(int nBot);
void P6BotNav_Failed(int nFrom, int nTo);						// he could not get along there

bool P6BotNav_Hits(const LTVector& vFrom, const LTVector& vTo, LTVector* pAt = LTNULL, HOBJECT* phWhat = LTNULL);	// anything but people, and doors that open
bool P6BotNav_Opens(HOBJECT hObj);								// a door

#endif

#endif // __P6_BOTNAV_H__
