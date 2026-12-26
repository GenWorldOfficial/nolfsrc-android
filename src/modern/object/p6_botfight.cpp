// ----------------------------------------------------------------------- //
//
// MODULE  : p6_botfight.cpp
//
// PURPOSE : Package P6 (MODERN.md), M-P6-19: whom a bot sees or hears, and
//           how he fights.
//
//           He sees whom a person would: before him, with nothing between
//           (people do not hide people).  Who hurts him he turns to, and
//           what he hears he looks at, and often goes to see.  After
//           NetBotReaction seconds he shoots, in bursts, at him or
//           up to NetBotSpread degrees beside him; the weapon's own
//           spread is added as it is to a person's.
//
//           Meanwhile he has a plan for some seconds: to and fro; down on
//           a knee; lying, at somebody far off; or behind cover, where he
//           reloads, and comes out to shoot by leaning or getting up.  Who
//           is hit or aimed at dives aside; who runs after somebody slides;
//           who is near enough is kicked.  (p6_botstance.cpp does it.)
//           Each of them has his own liking for the one and the other, and
//           for weapons, which stays his.
//
//           The shot itself is that of a person (CPlayerObj::P6BotFire).
//
//           The native port only (NOLF_NATIVE).
//
// ----------------------------------------------------------------------- //

#include "stdafx.h"

#ifdef NOLF_NATIVE

#include "PlayerObj.h"
#include "Attachments.h"
#include "GameServerShell.h"
#include "CVarTrack.h"
#include "p6_shape.h"
#include "object/p6_tactical.h"
#include "object/p6_botmove.h"
#include "object/p6_botfight.h"
#include "object/p6_botstance.h"
#include "object/p6_botteam.h"
#include "object/p6_botwits.h"
#include "object/p6_bots.h"

namespace
{
	const float c_fSees   = 4000.0f;		// how far
	const float c_fAside  = 1.31f;			// ..and how far to each side: 75 degrees
	const float c_fFeels  = 130.0f;			// so near he knows of them behind him too
	const float c_fLooks  = 0.15f;			// seconds from one look round to the next
	const float c_fKeeps  = 2.5f;			// he remembers one he has lost for this long
	const float c_fReload = 2.0f;
	const float c_fNear   = 1500.0f;		// up to here he goes to and fro; further off he goes on
	const float c_fKicks  = 82.0f;			// (P5Kick_Do reaches 100, middle to middle)

	enum { c_nBots = 15 };
	enum { PLAN_DODGE, PLAN_KNEEL, PLAN_LIE, PLAN_COVER };
	enum { COVER_GOES, COVER_HIDES, COVER_PEEKS };

	struct Fighter
	{
		HOBJECT  hEnemy;					// (only compared, until it is found among the players)
		LTVector vSeen;						// where
		float    fLook, fSees, fLost;		// till the next look; how long he sees him; how long not
		float    fReact, fNext, fReload, fFires;
		int      nBurst, nWeapon;
		float    fHealth, fTurn;			// (he was hit: he turns)
		LTVector vHurt;

		int      nPlan, nLeans;				// (leaning on a knee: -1, 1)
		float    fPlan;						// seconds left of it
		BotCover cover;
		int      nCover, nPeeks;
		float    fCover;					// seconds left of what he does there
		float    fSeenThere;				// ..and for so long he has been seen, hiding
		float    fTryCover, fTrick, fSlide, fKick, fSwitch;	// till he may do it again
		int      nTrick;
		float    fTricks;					// ..and for so long he still wants to
		float    fHeard, fLooksAt;			// he goes there; he looks there
		LTVector vHeard;
		float    fEarsAt;					// server time of what he heard last
	};

	Fighter   s_a[c_nBots];
	CVarTrack s_Shoot, s_Reaction, s_Spread;
	// how often, 1 as it is meant to be: 0 never, 2 twice as often
	CVarTrack s_Aggression, s_Dives, s_Slides, s_Leans, s_Lies, s_Kicks;

	float Often(CVarTrack& v)
	{
		float f = v.GetFloat();
		return f < 0.0f ? 0.0f : f > 4.0f ? 4.0f : f;
	}
	// ..and how much sooner again
	float Sooner(CVarTrack& v) { float f = Often(v); return f > 1.0f ? 1.0f / f : 1.0f; }
	// How much he thinks of cover: less, the more he is after them
	float Careful() { float f = 2.0f - Often(s_Aggression); return f < 0.0f ? 0.0f : f; }

	// What he is like, 0 to 1: the same in every game
	float Likes(int nBot, int nWhat)
	{
		unsigned n = (unsigned)(nBot * 7919 + nWhat * 104729 + 12345);
		n = (n ^ (n >> 13)) * 1274126177u;
		return ((n ^ (n >> 16)) & 1023) / 1023.0f;
	}
	enum { LIKES_DIVES = 1000, LIKES_LYING, LIKES_COVER, LIKES_KICKS };

	bool Chance(float f) { return GetRandom(0.0f, 1.0f) < f; }

	float Angle(float f)
	{
		while (f > MATH_PI)  f -= MATH_CIRCLE;
		while (f < -MATH_PI) f += MATH_CIRCLE;
		return f;
	}

	void WayTo(const LTVector& vFrom, const LTVector& vTo, float* pYaw, float* pPitch)
	{
		LTVector v = vTo - vFrom;
		*pYaw = (float)atan2(v.x, v.z);
		*pPitch = -(float)atan2(v.y, sqrt(v.x * v.x + v.z * v.z));
	}

	// Where he can be seen: his chest, or his head, or the little that lies there
	bool Sees(const LTVector& vEyes, const BotPerson& a, LTVector* pAt)
	{
		bool  bLies = P6Tac_On() && P6BODY_STANCE(a.pPlayer->m_nP6Body) != 0;
		float fLean = a.pPlayer->m_nP6Lean * 0.01f;

		for (int i = 0; i < 2; i++)
		{
			// (from the middle of him as he is: P6Shape)
			float fUp = bLies ? (i ? 7.0f : -3.0f) : a.fHalf < 45.0f ? (i ? 21.0f : 5.0f) : (i ? 41.0f : 15.0f);
			*pAt = a.vPos;
			pAt->y += a.fHalf - 53.0f + fUp;
			if (!bLies && fLean != 0.0f)
			{
				float f = (i ? 20.0f : 14.0f) * fLean;
				*pAt += LTVector((float)cos(a.fYaw) * f, 0.0f, -(float)sin(a.fYaw) * f);
			}
			if (!P6BotMove_Hits(vEyes, *pAt))
				return true;
		}
		return false;
	}

	LTVector EyesOf(const BotPerson& a) { return a.vPos + LTVector(0.0f, a.fHalf > 45.0f ? 43.0f : a.fHalf > 20.0f ? 2.0f : -36.0f, 0.0f); }

	// One he can shoot with: no gadget, no grenade, no fists
	bool Shoots(CPlayerAttachments* pHas, CWeapon* pWeapon)
	{
		if (!pWeapon || !pWeapon->Have())
			return false;
		WEAPON* pData = pWeapon->GetWeaponData();
		AMMO*   pAmmo = pWeapon->GetAmmoData();
		return pData && pAmmo && !pData->bGadget && pAmmo->eType == VECTOR && pData->nRange > 1000 &&
			(pData->bInfiniteAmmo || pHas->GetAmmoCount(pWeapon->GetAmmoId()) > 0);
	}

	bool Auto(WEAPON* pData) { return pData->nShotsPerClip >= 20; }

	// How much a weapon does at that distance, a second; and he has his likings
	float Worth(int nBot, CWeapon* pWeapon, float fFar)
	{
		WEAPON* pData = pWeapon->GetWeaponData();
		AMMO*   pAmmo = pWeapon->GetAmmoData();
		if (fFar > pData->nRange)
			return 0.0f;
		float fDelay = pData->m_nFireDelay * 0.001f, fLeast = Auto(pData) ? 0.1f : 0.42f;
		if (fDelay < fLeast)
			fDelay = fLeast;
		float fOff = fFar * (0.0005f * (pData->nMinPerturb + (pData->nMaxPerturb - pData->nMinPerturb) * 0.4f) +
			0.6f * s_Spread.GetFloat() * (MATH_PI / 180.0f));
		float fHits = 16.0f / (fOff + 16.0f);
		float fDoes = (float)pAmmo->nInstDamage * (pData->nVectorsPerRound > 1 ? pData->nVectorsPerRound : 1) * fHits * fHits / fDelay;
		if (pData->nShotsPerClip > 0)
		{
			float fClip = pData->nShotsPerClip * fDelay;
			fDoes *= fClip / (fClip + c_fReload);
		}
		if (pData == P6Bots_Weapon(nBot))		// (his own: NetBot<i>Weapon)
			fDoes *= 5.0f;
		return fDoes * (0.7f + 0.6f * Likes(nBot, pWeapon->GetId()));
	}

	void Plan(Fighter& a, int nPlan, float fTime)
	{
		a.nPlan = nPlan;
		a.fPlan = fTime;
	}

	bool TakeCover(Fighter& a, const LTVector& vPos, const LTVector& vFoe, float fMost)
	{
		// (a look for it costs: one bot in each update)
		static float s_fLooked;
		float fNow = g_pLTServer->GetTime();
		if (a.fTryCover > 0.0f || fNow == s_fLooked)
			return false;
		s_fLooked = fNow;
		a.fTryCover = 1.5f;
		if (!P6BotWits_Cover(vPos, vFoe, fMost, &a.cover))
			return false;
		if (a.cover.nKind == BOTCOVER_LEAN && !Chance(Often(s_Leans)))
			a.cover.nKind = BOTCOVER_PLAIN;
		Plan(a, PLAN_COVER, 14.0f);
		a.nCover = COVER_GOES;
		a.fCover = fMost / 200.0f + 1.0f;
		a.nPeeks = GetRandom(1, 3);
		return true;
	}
}

void P6BotFight_Spawned(int nBot)
{
	Fighter& a = s_a[nBot];
	memset((void*)&a, 0, sizeof(a));
	a.nWeapon = -1;
	a.fLook = c_fLooks * nBot / c_nBots;		// (not all in one update)
	a.fTrick = GetRandom(1.0f, 4.0f);
	a.fEarsAt = g_pLTServer->GetTime();
}

void P6BotFight_Update(int nBot, CPlayerObj* pPlayer, BotWish& wish, float fTime)
{
	Fighter& a = s_a[nBot];
	if (!s_Shoot.IsInitted())
	{
		s_Shoot.Init(g_pLTServer, "NetBotShoot", LTNULL, 1.0f);
		s_Reaction.Init(g_pLTServer, "NetBotReaction", LTNULL, 0.5f);
		s_Spread.Init(g_pLTServer, "NetBotSpread", LTNULL, 3.0f);
		s_Aggression.Init(g_pLTServer, "NetBotAggression", LTNULL, 1.0f);
		s_Dives.Init(g_pLTServer, "NetBotDives", LTNULL, 1.0f);
		s_Slides.Init(g_pLTServer, "NetBotSlides", LTNULL, 1.0f);
		s_Leans.Init(g_pLTServer, "NetBotLeans", LTNULL, 1.0f);
		s_Lies.Init(g_pLTServer, "NetBotLies", LTNULL, 1.0f);
		s_Kicks.Init(g_pLTServer, "NetBotKicks", LTNULL, 1.0f);
	}

	CPlayerAttachments* pHas = pPlayer->GetPlayerAttachments();
	if (!pHas || s_Shoot.GetFloat() <= 0.0f)
		return;

	bool bMay = P6BotStance_May();			// lie, slide, dive, lean, kick
	int  nIs = P6BotStance_Is(nBot);
	a.fNext -= fTime;
	a.fReload -= fTime;
	a.fFires -= fTime;
	a.fLook -= fTime;
	a.fTurn -= fTime;
	a.fPlan -= fTime;
	a.fCover -= fTime;
	a.fTryCover -= fTime;
	a.fTrick -= fTime;
	a.fSlide -= fTime;
	a.fKick -= fTime;
	a.fSwitch -= fTime;
	a.fTricks -= fTime;
	a.fHeard -= fTime;
	a.fLooksAt -= fTime;

	LTVector vPos = P6BotStance_Stood(pPlayer), vEyes;
	float    fYaw, fPitch;
	P6BotMove_Way(nBot, &fYaw, &fPitch);
	vEyes = P6BotStance_Eyes(nBot, pPlayer, fYaw);

	// The weapon he likes best at this distance, with something in it.  Not
	// in the middle of a fight, if the one he has will do
	CWeapon* pWeapon = pHas->GetWeapon();
	bool     bEmpty = !Shoots(pHas, pWeapon);
	if (bEmpty || (a.fSwitch <= 0.0f && a.fReload <= 0.0f && (!a.hEnemy || a.fLost > 0.5f || a.fSees < 0.2f)))
	{
		float fAt = a.hEnemy ? (a.vSeen - vEyes).Mag() : 900.0f, fBest = bEmpty ? -1.0f : Worth(nBot, pWeapon, fAt) * 1.35f;
		int   nBest = -1;
		a.fSwitch = 1.0f;
		for (int i = 0; i < g_pWeaponMgr->GetNumWeapons(); i++)
		{
			CWeapon* p = pHas->GetWeapon((uint8)i);
			if (p == pWeapon || !Shoots(pHas, p))
				continue;
			float f = Worth(nBot, p, fAt);
			if (f > fBest)
			{
				fBest = f;
				nBest = g_pWeaponMgr->GetCommandId(i);
			}
		}
		if (nBest >= 0)
		{
			pPlayer->ChangeWeapon((uint8)nBest);
			pWeapon = pHas->GetWeapon();
			a.fSwitch = 4.0f;
		}
		else if (bEmpty)
			pWeapon = LTNULL;
	}
	wish.bNeeds = pWeapon == LTNULL;
	if (pWeapon && pWeapon->GetId() != a.nWeapon)		// (it takes a moment to draw it)
	{
		if (a.nWeapon >= 0)
			a.fNext = 0.7f;
		a.nWeapon = pWeapon->GetId();
		a.fReload = 0.0f;
		a.nBurst = 0;
	}

	// Hit: from where?
	CDestructible* pBody = pPlayer->GetDestructible();
	float fHealth = pBody->GetHitPoints() + pBody->GetArmorPoints();
	bool  bHit = false;
	if (fHealth < a.fHealth && pBody->GetLastDamager() && pBody->GetLastDamager() != pPlayer->m_hObject)
	{
		g_pLTServer->GetObjectPos(pBody->GetLastDamager(), &a.vHurt);
		a.fTurn = 1.0f;
		bHit = true;
	}
	a.fHealth = fHealth;

	// Whom does he see?  The nearest, but he keeps to one for a while.
	const BotPerson *pAll, *pEnemy = LTNULL;
	int         nAll = P6BotWits_People(&pAll);
	LTVector    vAt;
	bool        bLooks = a.fLook <= 0.0f;
	if (bLooks)
	{
		float fBest = c_fSees;
		a.fLook = c_fLooks;
		for (int i = 0; i < nAll; i++)
		{
			const BotPerson& p = pAll[i];
			LTVector v;
			float    fY, fP;
			if (p.pPlayer == pPlayer || !p.bLives || P6BotWits_Friends(p.pPlayer, pPlayer))
				continue;
			WayTo(vPos, p.vPos, &fY, &fP);
			bool  bKnown = p.hObj == a.hEnemy;
			float fFar = (p.vPos - vPos).Mag(), fAs = fFar * (bKnown ? 0.6f : 1.0f);
			if (fAs >= fBest || (!bKnown && fFar > c_fFeels && fabs(Angle(fY - fYaw)) > c_fAside) || !Sees(vEyes, p, &v))
				continue;
			fBest = fAs;
			pEnemy = &p;
			vAt = v;
		}
		if (pEnemy)
		{
			if (a.hEnemy != pEnemy->hObj || a.fLost > 1.0f)
			{
				a.fSees = 0.0f;
				a.fReact = s_Reaction.GetFloat() * GetRandom(0.7f, 1.3f);
				a.nBurst = 0;
			}
			a.hEnemy = pEnemy->hObj;
			a.fLost = 0.0f;
			a.fHeard = a.fLooksAt = 0.0f;
			P6BotTeam_Saw(pPlayer, pEnemy->vPos);
		}
		else if (a.hEnemy)
			a.fLost += c_fLooks;

		// Or hears?
		LTVector vHeard;
		float    fSince = a.fEarsAt;
		a.fEarsAt = g_pLTServer->GetTime();
		if (fSince > a.fEarsAt)				// (another level)
			fSince = a.fEarsAt;
		if (!a.hEnemy && a.fLooksAt < -1.0f && P6BotWits_Hears(pPlayer, vEyes, fSince, &vHeard))
		{
			a.vHeard = vHeard;
			a.fLooksAt = GetRandom(0.8f, 1.4f);
			if (a.fHeard < -4.0f && pWeapon && Chance(0.6f * Often(s_Aggression)))
				a.fHeard = 6.0f;
		}
	}
	else if (a.hEnemy && a.fLost <= 0.0f)
	{
		// (between two looks: where is he now?)
		pEnemy = P6BotWits_Of(a.hEnemy);
		if (pEnemy && (!pEnemy->bLives || !Sees(vEyes, *pEnemy, &vAt)))
			pEnemy = LTNULL;
	}
	const BotPerson* pKnown = P6BotWits_Of(a.hEnemy);
	if (a.hEnemy && (a.fLost > (a.nPlan == PLAN_COVER ? 9.0f : 0.5f + (c_fKeeps - 0.5f) * Often(s_Aggression)) || (a.fLost > 0.0f && (!pKnown || !pKnown->bLives))))
	{
		a.hEnemy = LTNULL;
		Plan(a, PLAN_DODGE, 0.0f);
	}

	if (pEnemy)
	{
		a.vSeen = vAt;
		a.fSees += fTime;
	}

	WEAPON* pData = pWeapon ? pWeapon->GetWeaponData() : LTNULL;
	int     nClip = pData ? pData->nShotsPerClip : 0;
	bool    bReloads = nClip > 0 && !pData->bInfiniteAmmo;
	float   fFar = (a.vSeen - vEyes).Mag();
	if (a.hEnemy)
	{
		wish.bLook = true;
		WayTo(vEyes, a.vSeen, &wish.fYaw, &wish.fPitch);

		// What he does about him
		LTVector vFoe = pEnemy ? EyesOf(*pEnemy) : a.vSeen + LTVector(0.0f, 25.0f, 0.0f);
		if (nIs == BOTIS_PRONE && a.nPlan != PLAN_LIE && a.fLost <= 0.7f && fFar >= 160.0f && P6BotStance_New(nBot))
			Plan(a, PLAN_LIE, GetRandom(0.5f, 1.6f));		// (after a dive)
		if (pEnemy && a.nPlan != PLAN_COVER && nIs == BOTIS_UP && fFar > 250.0f)
		{
			bool bWeak = fHealth < 45.0f;
			if ((a.fReload > 1.0f || (bHit && Chance(bWeak ? 0.6f : 0.15f))) && Chance((0.4f + 0.6f * Likes(nBot, LIKES_COVER)) * Careful()))
				TakeCover(a, vPos, vFoe, bWeak ? 620.0f : 330.0f);
		}
		if (pEnemy && a.fPlan <= 0.0f && a.nPlan != PLAN_COVER)
		{
			float f = GetRandom(0.0f, 1.0f), fLies = bMay && fFar > 700.0f ? (0.06f + 0.24f * Likes(nBot, LIKES_LYING)) * Often(s_Lies) : 0.0f;
			float fLeans = bMay ? Often(s_Leans) - 1.0f : 0.0f;		// (more than usual: in the open too)
			if (fLeans < 0.0f)
				fLeans = 0.0f;
			a.nLeans = 0;
			LTVector vLow = vPos;
			vLow.y -= 36.0f;
			if (f < fLies && !P6BotMove_Hits(vLow, a.vSeen))
				Plan(a, PLAN_LIE, GetRandom(1.5f, 3.5f));
			else if (f < fLies + 0.2f + 0.1f * fLeans && fFar > 400.0f && !P6BotMove_Hits(vPos + LTVector(0.0f, 2.0f, 0.0f), a.vSeen))
			{
				Plan(a, PLAN_KNEEL, GetRandom(0.8f, 1.6f));
				if (Chance(0.4f * fLeans))
					a.nLeans = Chance(0.5f) ? 1 : -1;
			}
			else if (f > 1.0f - (0.05f + 0.3f * Likes(nBot, LIKES_COVER)) * Careful() && fFar > 400.0f && TakeCover(a, vPos, vFoe, 460.0f))
				;
			else
				Plan(a, PLAN_DODGE, GetRandom(1.5f, 4.0f));
		}

		if (a.nPlan == PLAN_COVER)
		{
			wish.bGoTo = true;
			wish.vGoTo = a.cover.vAt;
			if (a.nCover == COVER_GOES && P6BotMove_There(nBot))
			{
				a.nCover = COVER_HIDES;
				a.fCover = GetRandom(0.5f, 1.3f);
				a.fPlan = 9.0f;
			}
			else if (a.nCover == COVER_HIDES)
			{
				wish.bDuck = a.cover.nKind != BOTCOVER_LEAN || a.fReload > 0.3f;
				if (a.fCover <= 0.0f && a.fReload <= 0.0f)
				{
					a.nCover = COVER_PEEKS;
					a.fCover = GetRandom(1.2f, 2.4f);
					a.nPeeks--;
				}
			}
			else if (a.nCover == COVER_PEEKS)
			{
				wish.nLean = a.cover.nKind == BOTCOVER_LEAN ? a.cover.nSide : 0;
				if (a.fCover <= 0.0f || a.fReload > 0.3f || (bHit && Chance(0.6f)))
				{
					a.nCover = COVER_HIDES;
					a.fCover = GetRandom(0.6f, 1.6f);
				}
			}
			// (somebody has come round it, or it is another one)
			a.fSeenThere = pEnemy && a.nCover == COVER_HIDES && P6BotMove_There(nBot) ? a.fSeenThere + fTime : 0.0f;

			// Enough of it; or it is none: he does not get there, or is seen there
			if (a.fPlan <= 0.0f || (a.nCover == COVER_GOES && (a.fCover <= 0.0f || P6BotMove_Blocked(nBot))) ||
				(a.nCover == COVER_HIDES && (a.nPeeks <= 0 || a.cover.nKind == BOTCOVER_PLAIN) && a.fCover <= 0.0f && a.fReload <= 0.0f) ||
				(a.nCover == COVER_HIDES && a.fSeenThere > 0.4f) ||
				(pEnemy && fFar < 200.0f))
			{
				Plan(a, PLAN_DODGE, GetRandom(1.0f, 3.0f));
				a.fTryCover = GetRandom(5.0f, 9.0f);
				wish.bGoTo = wish.bDuck = false;
				wish.nLean = 0;
				if (!pEnemy && a.fLost > 0.3f)
					a.fLost = 0.31f;				// (and after him)
			}
		}
		if (a.nPlan == PLAN_LIE || a.nPlan == PLAN_KNEEL)
		{
			// (not at somebody who has gone, or who stands before him)
			if (a.fLost > 0.7f || fFar < 160.0f || a.fPlan <= 0.0f)
				Plan(a, PLAN_DODGE, 0.0f);
			else
			{
				wish.bHold = true;
				wish.bProne = a.nPlan == PLAN_LIE;
				wish.bDuck = a.nPlan == PLAN_KNEEL;
				wish.nLean = wish.bDuck ? a.nLeans : 0;
			}
		}
		if (a.nPlan == PLAN_DODGE)
		{
			// (whom he has lost he goes after; without a weapon, to kick him)
			wish.bDodge = pEnemy != LTNULL && fFar < c_fNear && pWeapon;
			wish.bAfter = a.fLost > 0.3f && pWeapon;
			wish.vAfter = a.vSeen;
			if (!pWeapon && pEnemy && fFar <= 260.0f)
			{
				wish.bGoTo = true;
				wish.vGoTo = pEnemy->vPos;
				wish.bAfter = false;
			}
		}

		// Aside, when he is hit or aimed at
		if (bMay && pEnemy && nIs == BOTIS_UP && a.nPlan == PLAN_DODGE && a.fTrick <= 0.0f && a.fSees > 0.25f && fFar > 180.0f)
		{
			float fY, fP;
			WayTo(pEnemy->vPos, vPos, &fY, &fP);
			bool bAimed = fabs(Angle(fY - pEnemy->fYaw)) * fFar < 60.0f;
			if ((bHit && Chance((0.35f + 0.4f * Likes(nBot, LIKES_DIVES)) * Often(s_Dives))) ||
				(bLooks && bAimed && Chance((0.03f + 0.07f * Likes(nBot, LIKES_DIVES)) * Often(s_Dives))))
			{
				a.nTrick = BOTIS_DIVE;
				a.fTricks = 0.8f;
				a.fTrick = GetRandom(5.0f, 10.0f) * Sooner(s_Dives);
			}
		}
	}
	else
	{
		if (a.fHeard > 0.0f)
		{
			wish.bAfter = true;
			wish.vAfter = a.vHeard;
			if ((a.vHeard - vPos).Mag() < 150.0f)
				a.fHeard = 0.0f;
		}
		if (a.fTurn > 0.0f || a.fLooksAt > 0.0f)
		{
			wish.bLook = true;
			WayTo(vEyes, a.fTurn > 0.0f ? a.vHurt : a.vHeard + LTVector(0.0f, 30.0f, 0.0f), &wish.fYaw, &wish.fPitch);
		}
	}

	// (who has something to do for his team does not run after one who has gone)
	wish.bFights = a.hEnemy && (a.fLost <= 0.6f || wish.bGoTo || wish.bHold);

	// Round the corner after him, or out of the fire: on his back
	if (bMay && nIs == BOTIS_UP && a.fSlide <= 0.0f && !wish.bDodge && a.nPlan != PLAN_COVER &&
		((wish.bAfter && (wish.vAfter - vPos).Mag() < 900.0f) || (bHit && !pEnemy)))
	{
		a.fSlide = GetRandom(6.0f, 12.0f) * Sooner(s_Slides);
		if (Chance((0.35f + 0.5f * Likes(nBot, LIKES_DIVES)) * Often(s_Slides)))
		{
			a.nTrick = BOTIS_SLIDE;
			a.fTricks = 3.0f;
		}
	}
	if (a.fTricks > 0.0f)
	{
		wish.nTrick = a.nTrick;
		if (nIs != BOTIS_UP)
			a.fTricks = 0.0f;
	}

	// The kick
	if (bMay && pEnemy && nIs == BOTIS_UP && a.fKick <= 0.0f && Often(s_Kicks) > 0.0f)
	{
		LTVector v = pEnemy->vPos - vPos;
		float    fUp = (float)fabs(v.y);
		v.y = 0.0f;
		if (v.Mag() < c_fKicks && fUp < 40.0f && a.fSees > a.fReact * 0.6f && fabs(Angle(wish.fYaw - fYaw)) < 0.5f)
		{
			a.fKick = GetRandom(1.0f, 1.8f);
			if (!pWeapon || a.fReload > 0.0f || Chance((0.4f + 0.5f * Likes(nBot, LIKES_KICKS)) * Often(s_Kicks)))
			{
				pPlayer->P6BotKick(LTVector((float)sin(fYaw), 0.0f, (float)cos(fYaw)));
				if (a.fNext < 0.35f)
					a.fNext = 0.35f;
			}
		}
	}

	// The clip
	if (!pWeapon)
		return;
	if (bReloads && a.fReload <= 0.0f && (!a.hEnemy || (a.nPlan == PLAN_COVER && a.nCover == COVER_HIDES)) && a.fNext <= 0.0f &&
		pWeapon->GetAmmoInClip() * 2 <= nClip && pHas->GetAmmoCount(pWeapon->GetAmmoId()) > pWeapon->GetAmmoInClip())
	{
		pWeapon->ReloadClip(LTFALSE);
		pPlayer->P6BotReload();
		a.fReload = c_fReload;
	}

	wish.bFires = a.fFires > 0.0f;
	if (!pEnemy || a.fSees < a.fReact || a.fNext > 0.0f || a.fReload > 0.0f)
		return;
	if (fabs(Angle(wish.fYaw - fYaw)) > 0.12f || fabs(wish.fPitch - fPitch) > 0.12f || fFar > pData->nRange)
		return;

	// Not through one of his own
	for (int i = 0; i < nAll; i++)
	{
		if (pAll[i].pPlayer == pPlayer || !pAll[i].bLives || !P6BotWits_Friends(pAll[i].pPlayer, pPlayer))
			continue;
		LTVector v = pAll[i].vPos - vEyes, vWay = (a.vSeen - vEyes) * (1.0f / (fFar + 0.01f));
		float f = v.Dot(vWay);
		if (f > 0.0f && f < fFar && (v - vWay * f).Mag() < 60.0f)
			return;
	}

	// He shoots at what he sees, more or less.  (Not where he looks: his eyes
	// are always a little behind one who runs.)  Steadier on a knee, and more
	// so on the ground.
	bool  bStill = wish.bHold || (wish.bGoTo && P6BotMove_There(nBot));
	float fSteady = nIs == BOTIS_PRONE ? 0.65f : wish.bDuck || wish.nLean ? 0.8f : 1.0f;
	float fOff = s_Spread.GetFloat() * fSteady * (MATH_PI / 180.0f) * (float)sqrt(GetRandom(0.0f, 1.0f)), fWay = GetRandom(0.0f, MATH_CIRCLE);
	float fY = wish.fYaw + fOff * (float)cos(fWay), fP = wish.fPitch + fOff * (float)sin(fWay);
	LTVector vDir((float)(sin(fY) * cos(fP)), -(float)sin(fP), (float)(cos(fY) * cos(fP)));
	bool bLast = bReloads && pWeapon->GetAmmoInClip() <= 1;
	pPlayer->P6BotFire(vEyes, vDir, nIs == BOTIS_PRONE ? 0.15f : bStill ? 0.25f : wish.bDodge ? 0.5f : 0.3f);
	a.fFires = 0.25f;
	wish.bFires = true;

	// The next one: a gun with a big clip fires by itself, in bursts
	bool  bAuto = Auto(pData);
	float fDelay = pData->m_nFireDelay * 0.001f;
	if (a.nBurst <= 0)
		a.nBurst = bAuto ? GetRandom(3, 7) : GetRandom(2, 4);
	a.fNext = bAuto ? (fDelay > 0.1f ? fDelay : 0.1f) : (fDelay > 0.35f ? fDelay : 0.35f) * GetRandom(1.0f, 1.4f);
	if (--a.nBurst <= 0)
		a.fNext += GetRandom(0.4f, 1.0f) * (0.5f + 0.5f * Careful());
	if (bLast && pHas->GetAmmoCount(pWeapon->GetAmmoId()) > 0)
	{
		// (the clip itself is full again: CWeapon::Fire)
		pPlayer->P6BotReload();
		a.fReload = c_fReload;
		a.nBurst = 0;
	}
}

#endif // NOLF_NATIVE
