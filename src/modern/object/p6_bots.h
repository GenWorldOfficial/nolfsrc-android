// p6_bots.h -- M-P6-19 (MODERN.md): multiplayer bots, the server's side.
// See p6_bots.cpp.  Native port only (NOLF_NATIVE).

#ifndef __P6_BOTS_SERVER_H__
#define __P6_BOTS_SERVER_H__

#ifdef NOLF_NATIVE

void P6Bots_Update();					// multiplayer only: as many as NetBots says
void P6Bots_Gone(HCLIENT hClient);		// a client leaves, a bot or not

#endif

#endif // __P6_BOTS_SERVER_H__
