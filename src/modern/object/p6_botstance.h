// p6_botstance.h -- M-P6-19 (MODERN.md): how a bot holds himself: lying,
// sliding, diving, leaning, crouching.  See p6_botstance.cpp.  Native port
// only (NOLF_NATIVE).

#ifndef __P6_BOTSTANCE_H__
#define __P6_BOTSTANCE_H__

#ifdef NOLF_NATIVE

class CPlayerObj;
struct BotWish;

enum { BOTIS_UP, BOTIS_PRONE, BOTIS_SLIDE, BOTIS_DIVE };	// P5Stance (cshell/p5_stance.h)

// ..and as the others are told of it (CPlayerObj::P6BotMove)
struct BotPose
{
	int   nIs;
	bool  bDuck;
	float fLean;				// -1..1, to the right
	float fHead;				// the way from his feet to his head
	float fJump;				// share of a jump, now; or 0
};

void P6BotStance_Spawned(int nBot);
bool P6BotStance_May();								// this is a game where people do these things, and NetBotMoves is on
int  P6BotStance_Is(int nBot);
bool P6BotStance_New(int nBot);						// ..since a moment ago
bool P6BotStance_Update(int nBot, CPlayerObj* pPlayer, const LTVector& vPos, bool bGround, bool bBusy, const BotWish& wish, float fYaw,
	float fTime, LTVector* pVel, BotPose* pPose);	// true: a slide or a dive has him, and the speed is its own
LTVector P6BotStance_Eyes(int nBot, CPlayerObj* pPlayer, float fYaw);
LTVector P6BotStance_Stood(CPlayerObj* pPlayer);	// the middle of him, if he stood there

#endif

#endif // __P6_BOTSTANCE_H__
