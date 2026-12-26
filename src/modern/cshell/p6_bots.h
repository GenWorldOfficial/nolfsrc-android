// p6_bots.h -- M-P6-19 (MODERN.md): multiplayer bots, the client's side.
// See p6_bots.cpp.  Native port only (NOLF_NATIVE).

#ifndef __P6_BOTS_CLIENT_H__
#define __P6_BOTS_CLIENT_H__

#ifdef NOLF_NATIVE

void P6Bots_Tell(float fTime);			// each frame: the host's NetBots, to his server

#endif

#endif // __P6_BOTS_CLIENT_H__
