// p6_botmove.h -- M-P6-19 (MODERN.md): how a bot moves, and where to.
// See p6_botmove.cpp.  Native port only (NOLF_NATIVE).

#ifndef __P6_BOTMOVE_H__
#define __P6_BOTMOVE_H__

#ifdef NOLF_NATIVE

class CPlayerObj;

// What the rest of him wants of his legs and eyes
struct BotWish
{
	bool  bLook;				// at something, whichever way he goes
	float fYaw, fPitch;			// (radians; down is +)
	bool  bDodge;				// to and fro, in place of going round the map
	bool  bAfter;				// to where he last saw one, if there is a straight way
	LTVector vAfter;
	bool  bFires;				// (he holds the key)
	bool  bNeeds;				// a weapon or ammunition: to where things lie
	bool  bGoTo;				// straight to a spot near by, and stay there
	LTVector vGoTo;
	bool  bErrand;				// there, however far it is, in place of going round the map
	LTVector vErrand;
	bool  bFights;				// he sees somebody, or is behind cover from him
	bool  bHold;				// stay where he is
	bool  bDuck, bProne;
	int   nLean;				// -1, 1: to the left, the right
	int   nTrick;				// a slide or a dive (BOTIS_...), as soon as he runs
};

void P6BotMove_Level();									// another level: look again where things are
void P6BotMove_Spawned(int nBot);
void P6BotMove_Update(int nBot, CPlayerObj* pPlayer, const BotWish& wish, float fTime);
bool P6BotMove_There(int nBot);							// at vGoTo
bool P6BotMove_Blocked(int nBot);						// he does not get there
void P6BotMove_Way(int nBot, float* pYaw, float* pPitch);	// he looks
bool P6BotMove_Hits(const LTVector& vFrom, const LTVector& vTo, LTVector* pAt = LTNULL);	// anything but people
float P6BotMove_Walk(const LTVector& vFrom, LTVector vDir, float fLen, LTVector* pEnd, float fWide = 26.0f, bool bDoors = false);	// how far one can

#endif

#endif // __P6_BOTMOVE_H__
