// p6_botwits.h -- M-P6-19 (MODERN.md): what bots know of what is around them:
// who is where, what is to be heard, where there is cover.  See
// p6_botwits.cpp.  Native port only (NOLF_NATIVE).

#ifndef __P6_BOTWITS_H__
#define __P6_BOTWITS_H__

#ifdef NOLF_NATIVE

class CPlayerObj;
class CWeapon;

struct BotPerson
{
	CPlayerObj* pPlayer;
	HOBJECT     hObj;
	LTVector    vPos;				// the middle of him, if he stood
	float       fHalf;				// half his height, as he is
	float       fYaw, fSteps;		// how far off one hears him go
	bool        bLives;
};

void P6BotWits_Level();
void P6BotWits_Update();								// once an update
int  P6BotWits_People(const BotPerson** ppAll);
const BotPerson* P6BotWits_Of(HOBJECT hObj);
bool P6BotWits_Friends(CPlayerObj* a, CPlayerObj* b);

void P6BotWits_Shot(HOBJECT hBy, CWeapon* pWeapon);	// (CWeapon::Fire)
bool P6BotWits_Hears(CPlayerObj* pPlayer, const LTVector& vEars, float fSince, LTVector* pAt);	// what matters most since then, and about where

// Where one is not seen from vFoe, his eyes
enum { BOTCOVER_NONE, BOTCOVER_PLAIN, BOTCOVER_LEAN, BOTCOVER_LOW };
struct BotCover
{
	int      nKind;
	LTVector vAt;
	int      nSide;					// to lean out: -1, 1
};
bool P6BotWits_Cover(const LTVector& vPos, const LTVector& vFoe, float fMost, BotCover* pCover);

#endif

#endif // __P6_BOTWITS_H__
