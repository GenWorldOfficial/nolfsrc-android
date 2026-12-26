// ----------------------------------------------------------------------- //
//
// MODULE  : p6_botfight.cpp
//
// PURPOSE : Package P6 (MODERN.md), M-P6-19: whom a bot sees, and how he
//           shoots.
//
//           He sees whom a person would: before him, with nothing between
//           (people do not hide people).  Who hurts him he turns to.  After
//           NetBotReaction seconds he shoots, in bursts, at him or
//           up to NetBotSpread degrees beside him; the weapon's own
//           spread is added as it is to a person's.  He goes to and fro
//           meanwhile, and reloads when the clip is empty, or low and
//           nobody is there.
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

extern CGameServerShell* g_pGameServerShell;

namespace
{
	const float c_fEyes   = 43.0f;			// over the middle of him
	const float c_fSees   = 4000.0f;		// how far
	const float c_fAside  = 1.31f;			// ..and how far to each side: 75 degrees
	const float c_fFeels  = 130.0f;			// so near he knows of them behind him too
	const float c_fLooks  = 0.15f;			// seconds from one look round to the next
	const float c_fKeeps  = 2.5f;			// he remembers one he has lost for this long
	const float c_fReload = 2.0f;
	const float c_fNear   = 1500.0f;		// up to here he goes to and fro; further off he goes on

	enum { c_nBots = 15 };

	struct Fighter
	{
		HOBJECT  hEnemy;					// (only compared, until it is found among the players)
		LTVector vSeen;						// where
		float    fLook, fSees, fLost;		// till the next look; how long he sees him; how long not
		float    fReact, fNext, fReload, fFires;
		int      nBurst, nWeapon;
		float    fHealth, fTurn;			// (he was hit: he turns)
		LTVector vHurt;
	};

	Fighter   s_a[c_nBots];
	CVarTrack s_Shoot, s_Reaction, s_Spread;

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

	bool Lives(CPlayerObj* p)
	{
		return p && p->GetState() == PS_ALIVE && !p->IsDead();
	}

	bool Friends(CPlayerObj* a, CPlayerObj* b)
	{
		return g_pGameServerShell->GetGameType() == COOPERATIVE_ASSAULT && a->GetTeamID() == b->GetTeamID();
	}

	// Where he can be seen: his chest, or his head, or the little that lies there
	bool Sees(const LTVector& vEyes, CPlayerObj* pWhom, LTVector* pAt)
	{
		static const float aStands[] = { 15.0f, 42.0f }, aLies[] = { -38.0f, -30.0f };
		LTVector vPos, vDims;
		g_pLTServer->GetObjectPos(pWhom->m_hObject, &vPos);
		g_pLTServer->GetObjectDims(pWhom->m_hObject, &vDims);
		bool bLies = P6Tac_On() && P6BODY_STANCE(pWhom->m_nP6Body) != 0;

		for (int i = 0; i < 2; i++)
		{
			*pAt = vPos;
			pAt->y += bLies ? aLies[i] : aStands[i] * vDims.y / 53.0f;
			if (!P6BotMove_Hits(vEyes, *pAt))
				return true;
		}
		return false;
	}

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
}

void P6BotFight_Spawned(int nBot)
{
	memset((void*)&s_a[nBot], 0, sizeof(s_a[nBot]));
	s_a[nBot].nWeapon = -1;
	s_a[nBot].fLook = c_fLooks * nBot / c_nBots;		// (not all in one update)
}

void P6BotFight_Update(int nBot, CPlayerObj* pPlayer, BotWish& wish, float fTime)
{
	Fighter& a = s_a[nBot];
	if (!s_Shoot.IsInitted())
	{
		s_Shoot.Init(g_pLTServer, "NetBotShoot", LTNULL, 1.0f);
		s_Reaction.Init(g_pLTServer, "NetBotReaction", LTNULL, 0.5f);
		s_Spread.Init(g_pLTServer, "NetBotSpread", LTNULL, 3.0f);
	}

	CPlayerAttachments* pHas = pPlayer->GetPlayerAttachments();
	if (!pHas || s_Shoot.GetFloat() <= 0.0f)
		return;

	a.fNext -= fTime;
	a.fReload -= fTime;
	a.fFires -= fTime;
	a.fLook -= fTime;
	a.fTurn -= fTime;

	// A weapon with something in it
	CWeapon* pWeapon = pHas->GetWeapon();
	if (!Shoots(pHas, pWeapon))
	{
		int nBest = -1;
		for (int i = 0; i < g_pWeaponMgr->GetNumWeapons(); i++)
		{
			int nCommand = g_pWeaponMgr->GetCommandId(i);
			if (Shoots(pHas, pHas->GetWeapon((uint8)i)) && nCommand > nBest)
				nBest = nCommand;
		}
		if (nBest >= 0)
		{
			pPlayer->ChangeWeapon((uint8)nBest);
			pWeapon = pHas->GetWeapon();
		}
		else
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

	LTVector vPos, vEyes;
	float    fYaw, fPitch;
	g_pLTServer->GetObjectPos(pPlayer->m_hObject, &vPos);
	P6BotMove_Way(nBot, &fYaw, &fPitch);
	vEyes = vPos;
	vEyes.y += c_fEyes;

	// Hit: from where?
	CDestructible* pBody = pPlayer->GetDestructible();
	float fHealth = pBody->GetHitPoints() + pBody->GetArmorPoints();
	if (fHealth < a.fHealth && pBody->GetLastDamager() && pBody->GetLastDamager() != pPlayer->m_hObject)
	{
		g_pLTServer->GetObjectPos(pBody->GetLastDamager(), &a.vHurt);
		a.fTurn = 1.0f;
	}
	a.fHealth = fHealth;

	// Whom does he see?  The nearest, but he keeps to one for a while.
	CPlayerObj* pEnemy = LTNULL;
	LTVector    vAt;
	if (a.fLook <= 0.0f)
	{
		float fBest = c_fSees;
		a.fLook = c_fLooks;
		CPlayerObj* aAll[64];
		int         nAll = 0;
		for (CPlayerObj* p = g_pGameServerShell->GetFirstNetPlayer(); p && nAll < 64; p = g_pGameServerShell->GetNextNetPlayer())
			aAll[nAll++] = p;
		for (int i = 0; i < nAll; i++)
		{
			CPlayerObj* p = aAll[i];
			LTVector    v;
			float       fY, fP;
			if (p == pPlayer || !Lives(p) || Friends(p, pPlayer))
				continue;
			g_pLTServer->GetObjectPos(p->m_hObject, &v);
			WayTo(vPos, v, &fY, &fP);
			bool  bKnown = p->m_hObject == a.hEnemy;
			float fFar = (v - vPos).Mag(), fAs = fFar * (bKnown ? 0.6f : 1.0f);
			if (fAs >= fBest || (!bKnown && fFar > c_fFeels && fabs(Angle(fY - fYaw)) > c_fAside) || !Sees(vEyes, p, &v))
				continue;
			fBest = fAs;
			pEnemy = p;
			vAt = v;
		}
		if (pEnemy)
		{
			if (a.hEnemy != pEnemy->m_hObject || a.fLost > 1.0f)
			{
				a.fSees = 0.0f;
				a.fReact = s_Reaction.GetFloat() * GetRandom(0.7f, 1.3f);
				a.nBurst = 0;
			}
			a.hEnemy = pEnemy->m_hObject;
			a.fLost = 0.0f;
		}
		else if (a.hEnemy)
			a.fLost += c_fLooks;
	}
	else if (a.hEnemy && a.fLost <= 0.0f)
	{
		// (between two looks: where is he now?)
		for (CPlayerObj* p = g_pGameServerShell->GetFirstNetPlayer(); p; p = g_pGameServerShell->GetNextNetPlayer())
		{
			if (p->m_hObject == a.hEnemy)
				pEnemy = p;
		}
		if (!Lives(pEnemy) || !Sees(vEyes, pEnemy, &vAt))
			pEnemy = LTNULL;
	}
	if (a.hEnemy && a.fLost > c_fKeeps)
		a.hEnemy = LTNULL;

	if (pEnemy)
	{
		a.vSeen = vAt;
		a.fSees += fTime;
	}

	float fFar = (a.vSeen - vEyes).Mag();
	if (a.hEnemy && pWeapon)
	{
		// (whom he has lost he goes after)
		wish.bLook = true;
		WayTo(vEyes, a.vSeen, &wish.fYaw, &wish.fPitch);
		wish.bDodge = pEnemy != LTNULL && fFar < c_fNear;
		wish.bAfter = a.fLost > 0.3f;
		wish.vAfter = a.vSeen;
	}
	else if (a.fTurn > 0.0f)
	{
		wish.bLook = true;
		WayTo(vEyes, a.vHurt, &wish.fYaw, &wish.fPitch);
	}

	// The clip
	if (!pWeapon)
		return;
	WEAPON* pData = pWeapon->GetWeaponData();
	int     nClip = pData->nShotsPerClip;
	bool    bReloads = nClip > 0 && !pData->bInfiniteAmmo;
	if (bReloads && a.fReload <= 0.0f && !a.hEnemy && a.fNext <= 0.0f && pWeapon->GetAmmoInClip() * 2 <= nClip &&
		pHas->GetAmmoCount(pWeapon->GetAmmoId()) > pWeapon->GetAmmoInClip())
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
	for (CPlayerObj* p = g_pGameServerShell->GetFirstNetPlayer(); p; p = g_pGameServerShell->GetNextNetPlayer())
	{
		if (p == pPlayer || !Lives(p) || !Friends(p, pPlayer))
			continue;
		LTVector v, vWay = (a.vSeen - vEyes) * (1.0f / (fFar + 0.01f));
		g_pLTServer->GetObjectPos(p->m_hObject, &v);
		v -= vEyes;
		float f = v.Dot(vWay);
		if (f > 0.0f && f < fFar && (v - vWay * f).Mag() < 60.0f)
			return;
	}

	// He shoots at what he sees, more or less.  (Not where he looks: his eyes
	// are always a little behind one who runs.)
	float fOff = s_Spread.GetFloat() * (MATH_PI / 180.0f) * (float)sqrt(GetRandom(0.0f, 1.0f)), fWay = GetRandom(0.0f, MATH_CIRCLE);
	float fY = wish.fYaw + fOff * (float)cos(fWay), fP = wish.fPitch + fOff * (float)sin(fWay);
	LTVector vDir((float)(sin(fY) * cos(fP)), -(float)sin(fP), (float)(cos(fY) * cos(fP)));
	bool bLast = bReloads && pWeapon->GetAmmoInClip() <= 1;
	pPlayer->P6BotFire(vEyes, vDir, wish.bDodge ? 0.5f : 0.3f);
	a.fFires = 0.25f;
	wish.bFires = true;

	// The next one: a gun with a big clip fires by itself, in bursts
	bool  bAuto = nClip >= 20;
	float fDelay = pData->m_nFireDelay * 0.001f;
	if (a.nBurst <= 0)
		a.nBurst = bAuto ? GetRandom(3, 7) : GetRandom(2, 4);
	a.fNext = bAuto ? (fDelay > 0.1f ? fDelay : 0.1f) : (fDelay > 0.35f ? fDelay : 0.35f) * GetRandom(1.0f, 1.4f);
	if (--a.nBurst <= 0)
		a.fNext += GetRandom(0.4f, 1.0f);
	if (bLast && pHas->GetAmmoCount(pWeapon->GetAmmoId()) > 0)
	{
		// (the clip itself is full again: CWeapon::Fire)
		pPlayer->P6BotReload();
		a.fReload = c_fReload;
		a.nBurst = 0;
	}
}

#endif // NOLF_NATIVE
