// p6_bots.h -- M-P6-19 (MODERN.md): multiplayer bots, the server's side.
// See p6_bots.cpp.  Native port only (NOLF_NATIVE).

#ifndef __P6_BOTS_SERVER_H__
#define __P6_BOTS_SERVER_H__

#ifdef NOLF_NATIVE

struct WEAPON;

void P6Bots_Update();					// multiplayer only: as many as NetBots says
void P6Bots_Gone(HCLIENT hClient);		// a client leaves, a bot or not
bool P6Bots_Is(HCLIENT hClient);
WEAPON* P6Bots_Weapon(int nBot);			// the one he is to have (NetBot<i>Weapon), or LTNULL
void P6Bots_Keys(HCLIENT hClient, unsigned nDown);		// a bot's: the commands 0 to 31
bool P6Bots_Any();						// is there a bot in this game?
void P6Bots_Place(CPlayerObj* pPlayer, LTVector* pPos);	// beside a start point that is taken
bool P6Bots_Floor(LTVector* pPos);		// where one stands who comes in there
void P6Bots_ToFloor(CPlayerObj* pPlayer);	// where there are bots: to the floor, not on people

#endif

#endif // __P6_BOTS_SERVER_H__
