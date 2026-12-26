// ----------------------------------------------------------------------- //
//
// MODULE  : p6_botwits.cpp
//
// PURPOSE : Package P6 (MODERN.md), M-P6-19: what bots know of what is
//           around them.
//
//           Hearing: shots, as far as the game's own guards hear them, and
//           steps of those who run.  Half as far through a wall, and not to
//           the very spot.  Who walks, crouches or crawls is not heard.
//
//           Cover: a place near by that his enemy does not see.  Best is one
//           he can fight from: a corner to lean out from, or something low
//           to get up behind.
//
//           The native port only (NOLF_NATIVE).
//
// ----------------------------------------------------------------------- //

#include "stdafx.h"

#ifdef NOLF_NATIVE

#include "PlayerObj.h"
#include "GameServerShell.h"
#include "Weapon.h"
#include "CVarTrack.h"
#include "object/p6_tactical.h"
#include "object/p6_botmove.h"
#include "object/p6_bots.h"
#include "object/p6_botstance.h"
#include "object/p6_botwits.h"

extern CGameServerShell* g_pGameServerShell;

namespace
{
	const float c_fRuns    = 700.0f;		// steps are heard so far
	const float c_fSilent  = 350.0f;		// ..and a silenced gun
	const float c_fHalf    = 53.0f;

	enum { c_nPeople = 32, c_nNoises = 32 };

	struct Noise
	{
		HOBJECT  hBy;
		LTVector vAt;
		float    fFar, fWhen;
	};

	BotPerson s_aPeople[c_nPeople];
	int       s_nPeople;
	Noise     s_aNoises[c_nNoises];
	int       s_nNoises;
	CVarTrack s_Hearing;

	float Flat(const LTVector& v) { return (float)sqrt(v.x * v.x + v.z * v.z); }
}

void P6BotWits_Level()
{
	s_nPeople = s_nNoises = 0;
	memset((void*)s_aNoises, 0, sizeof(s_aNoises));
}

void P6BotWits_Update()
{
	BotPerson aWas[c_nPeople];
	int       nWas = s_nPeople;
	float     fTime = g_pLTServer->GetFrameTime();

	memcpy((void*)aWas, (void*)s_aPeople, sizeof(BotPerson) * nWas);
	s_nPeople = 0;
	for (CPlayerObj* p = g_pGameServerShell->GetFirstNetPlayer(); p && s_nPeople < c_nPeople; p = g_pGameServerShell->GetNextNetPlayer())
	{
		BotPerson& a = s_aPeople[s_nPeople++];
		LTVector   vDims, vU, vR, vF;
		LTRotation rRot;
		a.pPlayer = p;
		a.hObj = p->m_hObject;
		a.bLives = p->GetState() == PS_ALIVE && !p->IsDead();
		g_pLTServer->GetObjectPos(a.hObj, &a.vPos);
		g_pLTServer->GetObjectDims(a.hObj, &vDims);
		a.fHalf = vDims.y;
		a.vPos.y += c_fHalf - vDims.y;
		g_pLTServer->GetObjectRotation(a.hObj, &rRot);
		g_pLTServer->GetRotationVectors(&rRot, &vU, &vR, &vF);
		a.fYaw = (float)atan2(vF.x, vF.z);
		a.fSteps = 0.0f;
		for (int i = 0; i < nWas; i++)
			if (aWas[i].hObj == a.hObj && fTime > 0.0001f)
			{
				// (what comes over the net comes by jerks)
				float f = Flat(a.vPos - aWas[i].vPos) / fTime;
				float fNow = f > 220.0f && f < 900.0f && vDims.y > 45.0f ? c_fRuns : 0.0f;
				a.fSteps = aWas[i].fSteps + (fNow - aWas[i].fSteps) * (fTime * 8.0f < 1.0f ? fTime * 8.0f : 1.0f);
			}
	}
}

int P6BotWits_People(const BotPerson** ppAll)
{
	*ppAll = s_aPeople;
	return s_nPeople;
}

const BotPerson* P6BotWits_Of(HOBJECT hObj)
{
	for (int i = 0; hObj && i < s_nPeople; i++)
		if (s_aPeople[i].hObj == hObj)
			return &s_aPeople[i];
	return LTNULL;
}

bool P6BotWits_Friends(CPlayerObj* a, CPlayerObj* b)
{
	return g_pGameServerShell->GetGameType() == COOPERATIVE_ASSAULT && a->GetTeamID() == b->GetTeamID();
}

void P6BotWits_Shot(HOBJECT hBy, CWeapon* pWeapon)
{
	if (g_pGameServerShell->GetGameType() == SINGLE || !P6Bots_Any() || !hBy || !IsPlayer(hBy) || !pWeapon->GetWeaponData())
		return;
	Noise& n = s_aNoises[s_nNoises++ % c_nNoises];
	n.hBy = hBy;
	g_pLTServer->GetObjectPos(hBy, &n.vAt);
	n.fFar = pWeapon->GetSilencer() ? c_fSilent : (float)pWeapon->GetWeaponData()->nAIFireSoundRadius;
	n.fWhen = g_pLTServer->GetTime();
}

bool P6BotWits_Hears(CPlayerObj* pPlayer, const LTVector& vEars, float fSince, LTVector* pAt)
{
	if (!s_Hearing.IsInitted())
		s_Hearing.Init(g_pLTServer, "NetBotHearing", LTNULL, 1.0f);
	float fEars = s_Hearing.GetFloat(), fBest = 0.0f, fNow = g_pLTServer->GetTime();
	if (fEars <= 0.0f)
		return false;

	for (int i = 0; i < c_nNoises + s_nPeople; i++)
	{
		bool     bSteps = i >= c_nNoises;
		HOBJECT  hBy = bSteps ? s_aPeople[i - c_nNoises].hObj : s_aNoises[i].hBy;
		LTVector vAt = bSteps ? s_aPeople[i - c_nNoises].vPos : s_aNoises[i].vAt;
		float    fFar = (bSteps ? s_aPeople[i - c_nNoises].fSteps : s_aNoises[i].fFar) * fEars;

		if (hBy == pPlayer->m_hObject || fFar < 1.0f || (!bSteps && (s_aNoises[i].fWhen <= fSince || s_aNoises[i].fWhen > fNow)))
			continue;
		const BotPerson* p = P6BotWits_Of(hBy);
		if (!p || !p->bLives || P6BotWits_Friends(p->pPlayer, pPlayer))
			continue;
		float f = 1.0f - (vAt - vEars).Mag() / fFar;
		if (f <= fBest)
			continue;
		if (f < 0.5f && P6BotMove_Hits(vEars, vAt + LTVector(0.0f, 30.0f, 0.0f)))	// (half as far through a wall)
			continue;
		fBest = f;
		*pAt = vAt;
	}
	if (fBest <= 0.0f)
		return false;
	float fOff = (*pAt - vEars).Mag() * 0.1f;
	pAt->x += GetRandom(-fOff, fOff);
	pAt->z += GetRandom(-fOff, fOff);
	return true;
}

bool P6BotWits_Cover(const LTVector& vPos, const LTVector& vFoe, float fMost, BotCover* pCover)
{
	enum { c_nWays = 16 };
	static const float aFar[] = { 70.0f, 130.0f, 210.0f, 320.0f, 460.0f, 620.0f };
	const LTVector vHead(0.0f, 40.0f, 0.0f), vChest(0.0f, 8.0f, 0.0f), vLow(0.0f, -6.0f, 0.0f);
	struct Try { LTVector vDir; float fFar, fSeen, fScore; bool bLow; } a[c_nWays];
	int      n = 0;
	float    fOff = GetRandom(0.0f, MATH_CIRCLE);
	LTVector vToFoe = vFoe - vPos;
	vToFoe.y = 0.0f;
	vToFoe.Norm();

	pCover->nKind = BOTCOVER_NONE;
	for (int i = 0; i < c_nWays; i++)
	{
		float fWay = fOff + i * (MATH_CIRCLE / c_nWays), fSeen = 0.0f;
		Try   t;
		t.vDir = LTVector((float)sin(fWay), 0.0f, (float)cos(fWay));
		float fTo = t.vDir.Dot(vToFoe);
		if (fTo > 0.6f)							// (not into his arms)
			continue;
		for (int k = 0; k < 6 && aFar[k] <= fMost; k++)
		{
			LTVector v = vPos + t.vDir * aFar[k];
			if (!P6BotMove_Hits(vFoe, v + vLow))
			{
				fSeen = aFar[k];
				continue;
			}
			t.bLow = !P6BotMove_Hits(vFoe, v + vHead);
			if (!t.bLow && !P6BotMove_Hits(vFoe, v + vChest))
				continue;
			t.fFar = aFar[k];
			t.fSeen = fSeen;
			// near, and low or round a corner that lies across
			t.fScore = t.fFar * (1.0f + 0.4f * fTo) * (t.bLow ? 0.6f : fabs(fTo) < 0.75f ? 0.8f : 1.2f) * GetRandom(0.8f, 1.2f);
			a[n++] = t;
			break;
		}
	}

	for (int nTry = 0; nTry < 4 && n > 0; nTry++)
	{
		int      b = 0;
		LTVector vEnd;
		for (int i = 1; i < n; i++)
			if (a[i].fScore < a[b].fScore)
				b = i;
		Try t = a[b];
		a[b] = a[--n];
		if (P6BotMove_Walk(vPos, t.vDir, t.fFar, &vEnd) < t.fFar - 1.0f || !P6BotMove_Hits(vFoe, vEnd + vLow))
			continue;

		pCover->nKind = BOTCOVER_PLAIN;
		pCover->vAt = vEnd;
		pCover->nSide = 0;
		if (!P6BotMove_Hits(vFoe, vEnd + vHead))
		{
			pCover->nKind = BOTCOVER_LOW;
			return true;
		}

		// Where on the way there is he last seen?  A little behind that he
		// can lean out, if it lies to one side of the way he looks.
		LTVector vWay = vFoe - vEnd;
		vWay.y = 0.0f;
		vWay.Norm();
		LTVector vRight(vWay.z, 0.0f, -vWay.x);
		float    fSide = -t.vDir.Dot(vRight);
		if (P6BotStance_May() && fabs(fSide) > 0.55f)
		{
			float fA = t.fSeen, fB = t.fFar, fUp = (vEnd.y - vPos.y) / t.fFar;
			for (int i = 0; i < 6; i++)
			{
				float    f = (fA + fB) * 0.5f;
				LTVector v = vPos + t.vDir * f + LTVector(0.0f, fUp * f, 0.0f) + vHead;
				if (P6BotMove_Hits(vFoe, v)) fB = f; else fA = f;
			}
			fB += 17.0f;
			if (fB > t.fFar)
				fB = t.fFar;
			LTVector v = vPos + t.vDir * fB + LTVector(0.0f, fUp * fB, 0.0f), vOut = v + vHead + vRight * (fSide > 0.0f ? 30.0f : -30.0f);
			if (P6BotMove_Hits(vFoe, v + vHead) && !P6BotMove_Hits(vFoe, vOut) && !P6BotMove_Hits(v + vHead, vOut))
			{
				pCover->nKind = BOTCOVER_LEAN;
				pCover->vAt = v;
				pCover->nSide = fSide > 0.0f ? 1 : -1;
			}
		}
		return true;
	}
	return false;
}

#endif // NOLF_NATIVE
