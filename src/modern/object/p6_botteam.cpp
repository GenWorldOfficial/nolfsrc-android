// ----------------------------------------------------------------------- //
//
// MODULE  : p6_botteam.cpp
//
// PURPOSE : Package P6 (MODERN.md), M-P6-19: what a bot does for his team.
//
//           The first bots of a team follow its people: NetBotsFollow for
//           each.  What the others do depends on the game:
//
//           H.A.R.M. vs. UNITY: each team has a briefcase, and the other one
//           gets points for a photograph of it.  Of three bots one runs for
//           it and only shoots on the way, one goes for it and fights whom
//           he meets, and one guards their own.  One takes it as a person
//           does with the camera glasses: he stands still for a moment and
//           looks at it.
//
//           By rounds: they go about in threes, one before and two after
//           him, and come when one of them sees an enemy.  When a round has
//           gone on for long, they look for those who are left (so do bots
//           on their own, in Last One Standing).
//
//           It is only where he goes (BotWish::bErrand).  Whom he sees on
//           the way he fights as ever, but for those who run.
//
//           The native port only (NOLF_NATIVE).
//
// ----------------------------------------------------------------------- //

#include "stdafx.h"

#ifdef NOLF_NATIVE

#include "PlayerObj.h"
#include "GameServerShell.h"
#include "CVarTrack.h"
#include "Intelligence.h"
#include "ObjectMsgs.h"
#include "object/p6_bots.h"
#include "object/p6_botmove.h"
#include "object/p6_botnav.h"
#include "object/p6_botstance.h"
#include "object/p6_botteam.h"
#include "object/p6_botwits.h"
#include "object/p6_tactical.h"

namespace
{
	const float c_fPhoto   = 450.0f;		// from so near (the glasses reach 700, zoomed in once)
	const float c_fSteady  = 1.2f;			// seconds he looks at it
	const float c_fGuards  = 700.0f;		// so far from it he goes
	const float c_fClose   = 230.0f;		// he stops behind whom he follows
	const float c_fBehind  = 380.0f;		// ..and goes on when he is so far ahead
	const float c_fTells   = 3000.0f;		// so far they come when one calls
	const float c_fHunts   = 3.0f;			// seconds from one guess where they are to the next

	enum { c_nBots = 15, c_nItems = 8, c_nCalls = 8 };

	struct Item
	{
		HOBJECT  hObj;
		LTVector vPos;
		int      nTeam;						// who may take it
	};

	struct Call
	{
		LTVector vAt;
		float    fWhen;						// server time
		int      nTeam;
	};

	struct Mate
	{
		bool     bClose;					// he stands by whom he follows
		float    fAside, fGaze, fGazeYaw;	// he gets out of the way; till he looks elsewhere
		float    fPhoto;					// for so long he has looked at it
		LTVector vPost;						// there he guards
		float    fPost;						// ..for so long yet; 0: he needs another
		bool     bPost, bAtPost;
		LTVector vHunt;
		float    fHunt;
	};

	Mate      s_a[c_nBots];
	Item      s_aItems[c_nItems];
	int       s_nItems = -1;				// -1: not looked yet
	Call      s_aCalls[c_nCalls];
	int       s_nCalls;
	CVarTrack s_Follow;

	float Now() { return g_pLTServer->GetTime(); }

	void Look()
	{
		HCLASS hItem = g_pLTServer->GetClass("Intelligence");
		s_nItems = 0;
		for (int n = 0; n < 2 && hItem; n++)
		{
			for (HOBJECT hObj = n ? g_pLTServer->GetNextInactiveObject(LTNULL) : g_pLTServer->GetNextObject(LTNULL); hObj;
				hObj = n ? g_pLTServer->GetNextInactiveObject(hObj) : g_pLTServer->GetNextObject(hObj))
			{
				if (s_nItems >= c_nItems || !g_pLTServer->IsKindOf(g_pLTServer->GetObjectClass(hObj), hItem))
					continue;
				Item& i = s_aItems[s_nItems++];
				i.hObj = hObj;
				i.nTeam = ((Intelligence*)g_pLTServer->HandleToObject(hObj))->P6Team();
				g_pLTServer->GetObjectPos(hObj, &i.vPos);
			}
		}
	}

	// (taken: it comes back after a while)
	bool IsThere(const Item& i) { return (g_pLTServer->GetObjectFlags(i.hObj) & FLAG_VISIBLE) != 0; }

	LTBOOL NoPeople(HOBJECT hObj, void*)
	{
		return !IsCharacter(hObj) && !IsCharacterHitBox(hObj) && g_pLTServer->GetObjectType(hObj) != OT_CONTAINER && !IsKindOf(hObj, "Body");
	}

	// Nothing before it?
	bool SeesItem(const LTVector& vEyes, const Item& item)
	{
		IntersectQuery q;
		IntersectInfo  i;
		q.m_From     = vEyes;
		q.m_To       = item.vPos;
		q.m_Flags    = IGNORE_NONSOLID | INTERSECT_OBJECTS | INTERSECT_HPOLY;
		q.m_FilterFn = NoPeople;
		// (what it stands on, or in, is not in the way)
		return !g_pLTServer->IntersectSegment(&q, &i) || i.m_hObject == item.hObj ||
			(i.m_Point - item.vPos).Mag() < (IsMainWorld(i.m_hObject) ? 25.0f : 75.0f);
	}

	void LookAt(BotWish& wish, const LTVector& vEyes, const LTVector& vAt)
	{
		LTVector v = vAt - vEyes;
		wish.bLook = true;
		wish.fYaw = (float)atan2(v.x, v.z);
		wish.fPitch = -(float)atan2(v.y, sqrt(v.x * v.x + v.z * v.z));
	}

	// He stands somewhere: he looks about
	void Gaze(Mate& a, BotWish& wish, float fYaw, float fTime)
	{
		a.fGaze -= fTime;
		if (a.fGaze <= 0.0f)
		{
			a.fGaze = GetRandom(1.2f, 3.5f);
			a.fGazeYaw = fYaw + GetRandom(-2.0f, 2.0f);
		}
		if (!wish.bLook)					// (he has heard something, or was hit)
		{
			wish.bLook = true;
			wish.fYaw = a.fGazeYaw;
			wish.fPitch = 0.0f;
		}
	}

	void Errand(BotWish& wish, const LTVector& vTo)
	{
		wish.bErrand = true;
		wish.vErrand = vTo;
	}

	void Follow(int nBot, CPlayerObj* pPlayer, const BotPerson& whom, const LTVector& vPos, const LTVector& vEyes, BotWish& wish, float fTime)
	{
		Mate&    a = s_a[nBot];
		LTVector v = whom.vPos - vPos;
		float    fUp = (float)fabs(v.y), fFar;
		v.y = 0.0f;
		fFar = v.Mag();

		if (a.bClose ? fFar > c_fBehind || fUp > 110.0f : fFar < c_fClose && fUp < 70.0f && !P6BotMove_Hits(vEyes, whom.vPos + LTVector(0.0f, 20.0f, 0.0f)))
			a.bClose = !a.bClose;
		a.fAside -= fTime;
		if (!a.bClose)
		{
			Errand(wish, whom.vPos);
			return;
		}
		// (not in his way, nor in his arms)
		if (fFar < 85.0f && a.fAside < -0.3f)
			a.fAside = 0.5f;
		if (a.fAside > 0.0f)
		{
			wish.bDodge = true;
			LookAt(wish, vPos, whom.vPos);
			return;
		}
		wish.bHold = true;
		Gaze(a, wish, whom.fYaw, fTime);
	}

	void Guard(int nBot, CPlayerObj* pPlayer, const Item& item, const LTVector& vPos, BotWish& wish, float fTime)
	{
		Mate& a = s_a[nBot];
		if (!P6BotNav_Ready())
			return;
		if (!a.bPost)
		{
			// (he sees it from there; and some time it must do without)
			for (int i = 0; i < 4 && !a.bPost; i++)
			{
				LTVector v = item.vPos + LTVector(GetRandom(-c_fGuards, c_fGuards), 0.0f, GetRandom(-c_fGuards, c_fGuards)) * 0.7f;
				int      n = P6BotNav_Near(v, true);
				if (n < 0 || !SeesItem(P6BotNav_Pos(n) + LTVector(0.0f, 41.0f, 0.0f), item))
					continue;
				a.vPost = P6BotNav_Pos(n);
				a.bPost = true;
				a.bAtPost = false;
				a.fPost = 25.0f;			// (to get there)
			}
			if (!a.bPost)
			{
				Errand(wish, item.vPos);
				return;
			}
		}
		a.fPost -= fTime;
		LTVector v = a.vPost - vPos;
		if (!a.bAtPost && (float)sqrt(v.x * v.x + v.z * v.z) < 60.0f && fabs(v.y) < 60.0f)
		{
			a.bAtPost = true;
			a.fPost = GetRandom(5.0f, 12.0f);
			a.fGaze = 0.0f;
		}
		if (a.fPost <= 0.0f)
			a.bPost = false;
		else if (a.bAtPost)
		{
			LTVector vOut = vPos - item.vPos;		// away from it, mostly
			wish.bHold = true;
			Gaze(a, wish, (float)atan2(vOut.x, vOut.z), fTime);
		}
		else
			Errand(wish, a.vPost);
	}

	void Take(int nBot, CPlayerObj* pPlayer, const Item& item, const LTVector& vEyes, BotWish& wish, float fTime)
	{
		Mate& a = s_a[nBot];
		if ((item.vPos - vEyes).Mag() > c_fPhoto || !SeesItem(vEyes, item))
		{
			a.fPhoto = 0.0f;
			Errand(wish, item.vPos);
			return;
		}
		float fYaw, fPitch;
		P6BotMove_Way(nBot, &fYaw, &fPitch);
		LookAt(wish, vEyes, item.vPos);
		wish.bHold = true;
		float fOff = wish.fYaw - fYaw;
		if (cos(fOff) < 0.99f || fabs(wish.fPitch - fPitch) > 0.15f)
			return;
		a.fPhoto += fTime;
		if (a.fPhoto < c_fSteady)
			return;
		a.fPhoto = 0.0f;
		// (as the ammunition "Camera" does: HandleWeaponFireMessage)
		SendTriggerMsgToObject(pPlayer, item.hObj, LTFALSE, "Gadget 0");
		SendTriggerMsgToObject(pPlayer, item.hObj, LTFALSE, "Activate");		// (one that is taken by hand)
	}

	// Where somebody of the others is, about
	void Hunt(int nBot, CPlayerObj* pPlayer, const LTVector& vPos, BotWish& wish, float fTime)
	{
		Mate& a = s_a[nBot];
		a.fHunt -= fTime;
		if (a.fHunt <= 0.0f)
		{
			const BotPerson *pAll, *pBest = LTNULL;
			int   nAll = P6BotWits_People(&pAll);
			float fBest = 1e9f;
			for (int i = 0; i < nAll; i++)
			{
				float f = (pAll[i].vPos - vPos).Mag();
				if (pAll[i].pPlayer == pPlayer || !pAll[i].bLives || P6BotWits_Friends(pAll[i].pPlayer, pPlayer) || f >= fBest)
					continue;
				fBest = f;
				pBest = &pAll[i];
			}
			a.fHunt = pBest ? c_fHunts : 0.0f;
			if (!pBest)
				return;
			a.vHunt = pBest->vPos;
		}
		Errand(wish, a.vHunt);
	}

	// One of his team sees somebody, not far from here
	bool Called(CPlayerObj* pPlayer, const LTVector& vPos, LTVector* pAt)
	{
		float fBest = c_fTells;
		for (int i = 0; i < c_nCalls; i++)
		{
			const Call& c = s_aCalls[i];
			if (c.nTeam != (int)pPlayer->GetTeamID() || c.fWhen > Now() || Now() - c.fWhen > 2.0f || (c.vAt - vPos).Mag() >= fBest)
				continue;
			fBest = (c.vAt - vPos).Mag();
			*pAt = c.vAt;
		}
		return fBest < c_fTells;
	}
}

void P6BotTeam_Level()
{
	s_nItems = -1;
	s_nCalls = 0;
	memset((void*)s_aCalls, 0, sizeof(s_aCalls));
}

void P6BotTeam_Spawned(int nBot) { memset((void*)&s_a[nBot], 0, sizeof(Mate)); }

void P6BotTeam_Saw(CPlayerObj* pPlayer, const LTVector& vFoe)
{
	if (g_pGameServerShell->GetGameType() != COOPERATIVE_ASSAULT || !P6Tac_Rounds())
		return;
	Call& c = s_aCalls[s_nCalls++ % c_nCalls];
	c.vAt = vFoe;
	c.fWhen = Now();
	c.nTeam = (int)pPlayer->GetTeamID();
}

void P6BotTeam_Update(int nBot, CPlayerObj* pPlayer, BotWish& wish, float fTime)
{
	if (!s_Follow.IsInitted())
		s_Follow.Init(g_pLTServer, "NetBotsFollow", LTNULL, 1.0f);
	if (s_nItems < 0)
		Look();

	Mate& a = s_a[nBot];
	bool  bTeams = g_pGameServerShell->GetGameType() == COOPERATIVE_ASSAULT, bRounds = P6Tac_Rounds();
	bool  bRuns = bTeams && !bRounds && wish.bFights;
	if ((wish.bFights && !bRuns) || wish.bNeeds || (!bTeams && !bRounds))
	{
		a.fPhoto = 0.0f;
		return;
	}

	LTVector vPos = P6BotStance_Stood(pPlayer), vEyes = vPos + LTVector(0.0f, 41.0f, 0.0f);
	if (!bTeams)
	{
		if (P6Tac_RoundIsLong() && !wish.bAfter)
			Hunt(nBot, pPlayer, vPos, wish, fTime);
		return;
	}

	// His place in the team: always the same, whoever is dead at the moment
	const BotPerson *pAll, *apPeople[MAX_CLIENTS], *apBots[MAX_CLIENTS];
	int nAll = P6BotWits_People(&pAll), nPeople = 0, nBots = 0, nMe = -1;
	for (int i = 0; i < nAll && i < MAX_CLIENTS; i++)
	{
		if (!P6BotWits_Friends(pAll[i].pPlayer, pPlayer))
			continue;
		if (!P6Bots_Is(pAll[i].pPlayer->GetClient()))
			apPeople[nPeople++] = &pAll[i];
		else
		{
			if (pAll[i].pPlayer == pPlayer)
				nMe = nBots;
			apBots[nBots++] = &pAll[i];
		}
	}
	if (nMe < 0)
		return;

	int nFollow = nPeople * (int)s_Follow.GetFloat();
	if (nFollow < 0)
		nFollow = 0;
	if (nMe < nFollow && apPeople[nMe % nPeople]->bLives)
	{
		// (what he hears does not lead him away)
		if (!wish.bFights)
		{
			wish.bAfter = false;
			Follow(nBot, pPlayer, *apPeople[nMe % nPeople], vPos, vEyes, wish, fTime);
		}
		return;
	}
	a.bClose = a.bClose && bRounds;
	if (nFollow > nBots)
		nFollow = nBots;
	if (nMe >= nFollow)
	{
		nMe -= nFollow;
		nBots -= nFollow;
	}
	else			// (his person is dead: with those who go out)
	{
		nMe = 0;
		nBots = 1;
	}

	if (bRounds)
	{
		LTVector vAt;
		if (wish.bAfter)
			return;
		if (Called(pPlayer, vPos, &vAt))
			Errand(wish, vAt);
		else if (nBots > 1 && nMe % 3 && apBots[nFollow + nMe - nMe % 3]->bLives)
			Follow(nBot, pPlayer, *apBots[nFollow + nMe - nMe % 3], vPos, vEyes, wish, fTime);
		else if (P6Tac_RoundIsLong())
			Hunt(nBot, pPlayer, vPos, wish, fTime);
		return;
	}

	// Of three the first runs for it, shooting at whom he sees; the second
	// fights whom he meets; the third guards
	if (bRuns && (nMe % 3 || nBots < 2))
	{
		a.fPhoto = 0.0f;
		return;
	}
	bool        bGuards = nMe % 3 == 2 || (nBots == 2 && nMe == 1);
	const Item* pBest = LTNULL;
	float       fBest = 1e9f;
	for (int i = 0; i < s_nItems; i++)
	{
		const Item& t = s_aItems[i];
		bool  bOurs = t.nTeam == (int)pPlayer->GetTeamID() || t.nTeam == 0;		// (to take)
		float f = (t.vPos - vPos).Mag();
		if (bOurs == bGuards || f >= fBest || (!bGuards && !IsThere(t)))
			continue;
		fBest = f;
		pBest = &t;
	}
	if (!pBest)
		return;				// (round the map, as in a deathmatch)
	if (!bGuards)
	{
		wish.bAfter = wish.bDodge = wish.bGoTo = wish.bHold = wish.bDuck = wish.bProne = false;
		wish.nLean = 0;
		Take(nBot, pPlayer, *pBest, vEyes, wish, fTime);
	}
	else if (!wish.bAfter || (wish.vAfter - pBest->vPos).Mag() > 1.7f * c_fGuards)
	{
		wish.bAfter = false;
		Guard(nBot, pPlayer, *pBest, vPos, wish, fTime);
	}
}

#endif // NOLF_NATIVE
