// p6_botfight.h -- M-P6-19 (MODERN.md): whom a bot sees, and how he shoots.
// See p6_botfight.cpp.  Native port only (NOLF_NATIVE).

#ifndef __P6_BOTFIGHT_H__
#define __P6_BOTFIGHT_H__

#ifdef NOLF_NATIVE

class CPlayerObj;
struct BotWish;

void P6BotFight_Spawned(int nBot);
void P6BotFight_Update(int nBot, CPlayerObj* pPlayer, BotWish& wish, float fTime);	// fills in the wish

#endif

#endif // __P6_BOTFIGHT_H__
