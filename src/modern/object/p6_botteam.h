// p6_botteam.h -- M-P6-19 (MODERN.md): what a bot does for his team.
// See p6_botteam.cpp.  Native port only (NOLF_NATIVE).

#ifndef __P6_BOTTEAM_H__
#define __P6_BOTTEAM_H__

#ifdef NOLF_NATIVE

class CPlayerObj;
struct BotWish;

void P6BotTeam_Level();
void P6BotTeam_Spawned(int nBot);
void P6BotTeam_Saw(CPlayerObj* pPlayer, const LTVector& vFoe);		// he sees an enemy there, and tells the others
void P6BotTeam_Update(int nBot, CPlayerObj* pPlayer, BotWish& wish, float fTime);	// after P6BotFight_Update: fighting comes first

#endif

#endif // __P6_BOTTEAM_H__
