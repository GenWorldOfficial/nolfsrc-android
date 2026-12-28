// ----------------------------------------------------------------------- //
//
// MODULE  : p5_shots.cpp
//
// PURPOSE : Package P5 (MODERN.md), M-P5-38: bullets that fly.
//
//           The original's bullet is there the moment it is fired
//           (CProjectile::DoVector).  Here it goes its way a piece at a time,
//           once a frame, and meets what is there then: one who has gone
//           aside, or down, is missed.  What it does when it meets something
//           is the original's own: damage, marks, what it goes through.
//
//           The player is hit where her body is (p6_shape.h: standing, lying,
//           sliding, diving, leaning), not in the box around it.  Enemies aim
//           ahead of who runs straight on, not of who turns or dives.
//
//           Single player, bullets only (DT_BULLET), fired by characters, and
//           not while a scene plays.  Those in the air are not saved.
//
// ----------------------------------------------------------------------- //

#include "stdafx.h"
#include "object/p5_shots.h"

#ifdef NOLF_NATIVE

#include "shots.h"
#include "p6_shape.h"
#include "Projectile.h"
#include "Weapon.h"
#include "PlayerObj.h"
#include "CharacterHitBox.h"
#include "ServerUtilities.h"
#include "SurfaceFunctions.h"
#include "WeaponFXTypes.h"
#include "ClientWeaponSFX.h"
#include "GameServerShell.h"
#include "Camera.h"

extern CGameServerShell* g_pGameServerShell;
extern uint16 g_wIgnoreFX;

LTBOOL DoVectorPolyFilterFn(HPOLY hPoly, void *pUserData);
extern LTBOOL (*g_pP5VectorFilter)(HOBJECT hObj, void* pUserData);		// Projectile.cpp

namespace
{
	const float c_fFirst = 60.0f;	// it goes so far at once
	const float c_fBack  = 40.0f;	// each piece begins so far back: they may have come to it

	struct Flight
	{
		CProjectile* p;
		bool     bFlies, bAsked;
		LTVector vAt, vEnd, vLast;	// now, where it ends if nothing stops it, and since when it met nothing
		HOBJECT  hBox;				// whose it has been in
		uint16   wIgnore;
		float    fSpeed;
		ShotNote note;
	};

	Flight    s_aAll[c_nShots];
	int       s_nNext, s_nId;
	bool      s_bNotHer;
	LTVector  s_vHer, s_vHerWay;	// where she was, and how she goes
	bool      s_bHer;
	ShotRules s_Rules;

	CPlayerObj* Her()
	{
		HCLASS  hClass = g_pLTServer->GetClass("CPlayerObj");
		HCLIENT hClient = g_pLTServer->GetNextClient(LTNULL);
		CPlayerObj* p = hClient && hClass ? (CPlayerObj*)g_pLTServer->GetClientUserData(hClient) : LTNULL;
		return p && p->m_hObject && !p->IsDead() ? p : LTNULL;
	}

	float Slowly() { return s_Rules.fSlow < 0.05f ? 0.05f : s_Rules.fSlow > 1.0f ? 1.0f : s_Rules.fSlow; }

	float SpeedOf(AMMO* pAmmo, bool bHers)
	{
		float f = bHers ? s_Rules.fMine : s_Rules.fTheirs;
		if (pAmmo->nInstDamage >= 80 || strstr(pAmmo->szName, "7.62") || strstr(pAmmo->szName, "50"))
			f *= s_Rules.fRifles;
		return f < 300.0f ? 300.0f : f;
	}

	// How far along the shot she is, or -1
	float MeetsHer(CPlayerObj* pHer, const LTVector& vFrom, const LTVector& vDir, float fLen)
	{
		P6Shape  s;
		LTVector vDims;

		g_pLTServer->GetObjectPos(pHer->m_hObject, &s.vPos);
		g_pLTServer->GetObjectDims(pHer->m_hObject, &vDims);
		s.fYaw = s_Rules.fYaw;
		s.fPitch = s_Rules.fPitch;
		s.fLean = s_Rules.fLean;
		s.fHead = s_Rules.fHead;
		s.nStance = s_Rules.nStance;
		s.bDucks = vDims.y < 45.0f;
		return P6Shape_Meets(s, vFrom, vDir, fLen, s.nStance ? 0.0f : s_Rules.fThick, LTNULL);
	}
}

struct P5Flight			// (CProjectile's friend)
{
	static void Tell(Flight& f, int nState)
	{
		int nPlace = (int)(&f - s_aAll);
		f.note.nState = nState;
		VEC_COPY((*(LTVector*)f.note.aAt), f.vAt);
		VEC_COPY((*(LTVector*)f.note.aDir), f.p->m_vDir);
		f.note.fSpeed = f.fSpeed * Slowly();
		plat_ShotSet(nPlace, &f.note);
	}

	static void Over(Flight& f, bool bBody)
	{
		f.bFlies = false;
		Tell(f, bBody ? SHOT_IN_BODY : SHOT_OVER);
	}

	static void Go(Flight& f, float fFar);
	static bool Launch(Flight& f);
	static HOBJECT& By(Flight& f) { return f.p->m_hFiredFrom; }
};

// It goes on by fFar.
void P5Flight::Go(Flight& f, float fFar)
{
	CProjectile* p = f.p;
	CPlayerObj*  pHer = Her();
	uint16       wWas = g_wIgnoreFX;

	if (pHer && pHer->m_hObject == p->m_hFiredFrom)
		pHer = LTNULL;
	g_wIgnoreFX = f.wIgnore;

	for (int nTry = 0; nTry < 20 && f.bFlies && fFar > 0.0f; nTry++)
	{
		IntersectInfo  iInfo;
		IntersectQuery qInfo;
		float    fLeft = (f.vEnd - f.vAt).Dot(p->m_vDir);
		bool     bLast = fLeft <= fFar;
		LTVector vWas = f.vAt, vTo = f.vAt + p->m_vDir * (bLast ? (fLeft > 0.0f ? fLeft : 0.0f) : fFar);
		float    fBack = (f.vAt - f.vLast).Mag();
		LTVector vFrom = f.vAt - p->m_vDir * (fBack > c_fBack ? c_fBack : fBack);

		qInfo.m_Flags        = INTERSECT_OBJECTS | IGNORE_NONSOLID | INTERSECT_HPOLY;
		qInfo.m_PolyFilterFn = DoVectorPolyFilterFn;
		qInfo.m_FilterFn     = g_pP5VectorFilter;
		qInfo.m_pUserData    = p->m_hFiredFrom;
		qInfo.m_From         = vFrom;
		qInfo.m_To           = vTo;

		s_bNotHer = true;
		bool bMet = g_pLTServer->IntersectSegment(&qInfo, &iInfo) != LTFALSE;
		s_bNotHer = false;

		if (pHer)
		{
			float fHer = MeetsHer(pHer, vFrom, p->m_vDir, ((bMet ? iInfo.m_Point : vTo) - vFrom).Mag());
			CCharacterHitBox* pBox = fHer >= 0.0f && pHer->GetHitBox() ?
				(CCharacterHitBox*)g_pLTServer->HandleToObject(pHer->GetHitBox()) : LTNULL;
			if (pBox)
			{
				f.vAt = vFrom + p->m_vDir * fHer;
				iInfo.m_Point = f.vAt;
				iInfo.m_hPoly = INVALID_HPOLY;
				iInfo.m_hObject = pHer->m_hObject;
				iInfo.m_Plane.m_Normal = -p->m_vDir;
				iInfo.m_Plane.m_Dist = iInfo.m_Plane.m_Normal.Dot(f.vAt);
				pBox->P6Hit(p, iInfo, p->m_vDir, vFrom, -1);
				Over(f, false);
				p->HandleVectorImpact(iInfo, vWas, f.vEnd);
				break;
			}
		}

		if (!bMet)
		{
			f.vAt = vTo;
			if (bLast)
				Over(f, false);
			break;
		}

		if (IsCharacterHitBox(iInfo.m_hObject))
		{
			CCharacterHitBox* pBox = (CCharacterHitBox*)g_pLTServer->HandleToObject(iInfo.m_hObject);
			bool     bBody = pBox && IsBody(pBox->GetModelObject());
			LTVector vPast = iInfo.m_Point + p->m_vDir * 5.0f;

			if (iInfo.m_hObject != f.hBox)
			{
				f.hBox = iInfo.m_hObject;
				if (p->HandlePotentialHitBoxImpact(iInfo, vFrom))
				{
					f.vAt = iInfo.m_Point;
					Over(f, bBody);
					p->HandleVectorImpact(iInfo, vWas, f.vEnd);
					break;
				}
			}
			// by him, or through under his arm
			if ((vPast - f.vAt).Dot(p->m_vDir) < 0.0f)
				vPast = f.vAt;
			fFar -= (vPast - f.vAt).Mag();
			f.vAt = f.vLast = vPast;
			continue;
		}

		// (the damage it does may end the level, or him who fired it)
		LTVector vHit = iInfo.m_Point, vOn = vWas, vEnd = f.vEnd;
		bool     bDone = p->HandleVectorImpact(iInfo, vOn, vEnd) != LTFALSE;
		if (!f.bFlies)
			break;
		if (bDone)
		{
			f.vAt = vHit;
			Over(f, false);
			break;
		}
		fFar -= (vOn - vWas).Mag();
		f.vAt = f.vLast = vOn;
		f.vEnd = vEnd;
	}

	f.wIgnore = g_wIgnoreFX;
	g_wIgnoreFX = wWas;
}

bool P5Flight::Launch(Flight& f)
{
	CProjectile* p = f.p;
	bool         bHers = IsPlayer(p->m_hFiredFrom) != LTFALSE;

	f.vAt = f.vLast = p->m_vFirePos;
	f.vEnd = f.vAt + p->m_vDir * p->m_fRange;
	f.hBox = LTNULL;
	f.fSpeed = SpeedOf(p->m_pAmmoData, bHers);
	f.bFlies = true;

	// The shot itself is seen and heard now: its flash and shell, and on the
	// other end nothing yet, as if into the sky.
	uint16 wWas = g_wIgnoreFX;
	CLIENTWEAPONFX fx;
	fx.hFiredFrom     = p->m_hFiredFrom;
	fx.vSurfaceNormal = LTVector(0, 1, 0);
	fx.vFirePos       = p->m_vFlashPos;
	fx.vPos           = p->m_vFirePos + p->m_vDir * 1000.0f;
	fx.hObj           = LTNULL;
	fx.nWeaponId      = p->m_pWeaponData->nId;
	fx.nAmmoId        = p->m_pAmmoData->nId;
	fx.nSurfaceType   = ST_SKY;
	fx.wIgnoreFX      = g_wIgnoreFX | WFX_TRACER | WFX_IMPACTONSKY | WFX_EXITSURFACE;
	if (bHers)
	{
		CPlayerObj* pPlayer = (CPlayerObj*)g_pLTServer->HandleToObject(p->m_hFiredFrom);
		if (pPlayer)
			fx.nShooterId = (uint8)g_pLTServer->GetClientID(pPlayer->GetClient());
	}
	CreateClientWeaponFX(fx);

	f.wIgnore = g_wIgnoreFX | WFX_FIRESOUND | WFX_ALTFIRESND | WFX_SILENCED | WFX_SHELL | WFX_LIGHT | WFX_MUZZLE | WFX_TRACER;
	g_wIgnoreFX = wWas;

	// those who listen hear the shot, and see which way it goes
	CCharacter* pChar = (CCharacter*)g_pLTServer->HandleToObject(p->m_hFiredFrom);
	if (pChar)
	{
		CharFireInfo info;
		info.hObject    = LTNULL;
		info.vFiredPos  = p->m_vFlashPos;
		info.vImpactPos = f.vEnd;
		info.nWeaponId  = p->m_pWeaponData->nId;
		info.nAmmoId    = p->m_pAmmoData->nId;
		info.fTime      = g_pLTServer->GetTime();
		info.bSilenced  = p->m_bSilenced;
		info.eSurface   = ST_SKY;
		pChar->SetLastFireInfo(&info);
	}

	memset(&f.note, 0, sizeof(f.note));
	f.note.nId = ++s_nId;
	f.note.bMine = bHers;
	f.note.nWeapon = p->m_pWeaponData->nId;
	f.note.nAmmo = p->m_pAmmoData->nId;
	VEC_COPY((*(LTVector*)f.note.aSeen), p->m_vFlashPos);
	VEC_COPY((*(LTVector*)f.note.aFrom), p->m_vFirePos);
	p->m_bNumCallsToAddImpact = 1;		// (its next place is no muzzle)

	Go(f, c_fFirst);
	if (f.bFlies)
		Tell(f, SHOT_FLIES);
	return true;
}

CProjectile* P5Shots_New(CWeapon* pWeapon, WFireInfo& info)
{
	AMMO* pAmmo = pWeapon ? pWeapon->GetAmmoData() : LTNULL;

	if (!pAmmo || pAmmo->eInstDamageType != DT_BULLET || !g_pGameServerShell || g_pGameServerShell->GetGameType() != SINGLE ||
		!info.hFiredFrom || !IsCharacter(info.hFiredFrom) || Camera::IsActive())
		return LTNULL;
	plat_ShotRulesGet(&s_Rules);
	if (!s_Rules.bOn)
		return LTNULL;

	for (int i = 0; i < c_nShots; i++)
	{
		Flight& f = s_aAll[(s_nNext + i) % c_nShots];
		if (f.bFlies || f.bAsked)
			continue;
		if (!f.p)
			f.p = debug_new(CProjectile);
		if (!f.p)
			return LTNULL;
		s_nNext = (s_nNext + i + 1) % c_nShots;
		f.bAsked = true;

		// ahead of her, as far as he can tell
		CPlayerObj* pHer = IsPlayer(info.hFiredFrom) ? LTNULL : Her();
		if (pHer && s_bHer && info.hTestObj == pHer->m_hObject && s_Rules.fLead > 0.0f)
		{
			LTVector vWay = info.vPath;
			float    fDist = (s_vHer - info.vFirePos).Mag();
			float    fSpeed = SpeedOf(pAmmo, false) * Slowly();
			vWay.Norm();
			info.vPath = vWay * fDist + s_vHerWay * (fDist / fSpeed * s_Rules.fLead);
			info.vPath.Norm();
		}
		return f.p;
	}
	return LTNULL;
}

// M-P8-11: in a headset the hand aims, and trembles enough by itself: no
// spread but a shotgun's.  And a muzzle that is held to somebody is inside the
// box he is hit by, which a line from there never enters: the shot begins as
// far back along the barrel as that box does.
namespace
{
	struct Inside { HOBJECT hHer; LTVector vAt; };

	LTBOOL InsideFn(HOBJECT hObj, void* pUser)
	{
		Inside*  p = (Inside*)pUser;
		LTVector vPos, vDims;

		if (!hObj || hObj == p->hHer || !IsCharacterHitBox(hObj))
			return LTFALSE;
		CCharacterHitBox* pBox = (CCharacterHitBox*)g_pLTServer->HandleToObject(hObj);
		if (!pBox || pBox->GetModelObject() == p->hHer)
			return LTFALSE;
		g_pLTServer->GetObjectPos(hObj, &vPos);
		g_pLTServer->GetObjectDims(hObj, &vDims);
		vPos -= p->vAt;
		return fabs(vPos.x) < vDims.x + 1.0f && fabs(vPos.y) < vDims.y + 1.0f && fabs(vPos.z) < vDims.z + 1.0f;
	}
}

void P5Shots_Aim(WFireInfo& info, const LTVector& vStraight, int nVectors)
{
	ShotRules r;

	if (!info.hFiredFrom || !IsPlayer(info.hFiredFrom) || !g_pGameServerShell || g_pGameServerShell->GetGameType() != SINGLE)
		return;
	plat_ShotRulesGet(&r);
	if (!r.bHand)
		return;

	LTVector vWay = vStraight;
	vWay.Norm();
	if (nVectors < 2)
	{
		info.vPath = vWay + (info.vPath - vWay) * r.fSpread;
		info.vPath.Norm();
	}

	IntersectQuery q;
	IntersectInfo  i;
	Inside         in;
	in.hHer = info.hFiredFrom;
	in.vAt = info.vFirePos;
	q.m_From = info.vFirePos - vWay * 300.0f;
	q.m_To = info.vFirePos;
	q.m_Flags = INTERSECT_OBJECTS | IGNORE_NONSOLID;
	q.m_FilterFn = InsideFn;
	q.m_pUserData = &in;
	if (g_pLTServer->IntersectSegment(&q, &i) && i.m_hObject && IsCharacterHitBox(i.m_hObject))
		info.vFirePos = i.m_Point - vWay * 2.0f;
}

bool P5Shots_Launch(CProjectile* pProj)
{
	for (int i = 0; i < c_nShots; i++)
		if (s_aAll[i].p == pProj && s_aAll[i].bAsked)
		{
			s_aAll[i].bAsked = false;
			return P5Flight::Launch(s_aAll[i]);
		}
	return false;
}

bool P5Shots_NotHer(HOBJECT hObj) { return s_bNotHer && IsPlayer(hObj); }

void P5Shots_Gone(HOBJECT hWho)
{
	for (int i = 0; hWho && i < c_nShots; i++)
		if (s_aAll[i].p && P5Flight::By(s_aAll[i]) == hWho)
			P5Flight::By(s_aAll[i]) = LTNULL;
}

void P5Shots_Update()
{
	float       fTime = g_pLTServer->GetFrameTime();
	CPlayerObj* pHer = g_pGameServerShell->GetGameType() == SINGLE ? Her() : LTNULL;
	int         i;

	plat_ShotRulesGet(&s_Rules);

	// how she goes, a moment ago
	if (pHer && fTime > 0.0f)
	{
		LTVector vPos;
		g_pLTServer->GetObjectPos(pHer->m_hObject, &vPos);
		LTVector vWay = (vPos - s_vHer) * (1.0f / fTime);
		vWay.y = 0.0f;
		if (!s_bHer || vWay.Mag() > 1500.0f)
			s_vHerWay.Init();
		else
			s_vHerWay += (vWay - s_vHerWay) * (1.0f - (float)exp(-fTime / 0.2f));
		s_vHer = vPos;
	}
	s_bHer = pHer != LTNULL;

	bool bScene = Camera::IsActive() != LTFALSE;
	for (i = 0; i < c_nShots; i++)
	{
		Flight& f = s_aAll[i];

		f.bAsked = false;		// (one that hit before it flew)
		if (!f.bFlies)
			continue;
		if (bScene)
		{
			P5Flight::Over(f, false);
			continue;
		}
		P5Flight::Go(f, f.fSpeed * Slowly() * fTime);
		if (f.bFlies)
			P5Flight::Tell(f, SHOT_FLIES);
	}
}

void P5Shots_Reset()
{
	ShotNote none;

	memset(&none, 0, sizeof(none));
	for (int i = 0; i < c_nShots; i++)
	{
		s_aAll[i].bFlies = s_aAll[i].bAsked = false;
		if (s_aAll[i].p)
			P5Flight::By(s_aAll[i]) = LTNULL;
		plat_ShotSet(i, &none);
	}
	s_bHer = false;
}

#endif // NOLF_NATIVE
