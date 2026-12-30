// p5_hook.cpp -- M-P5-50 (MODERN.md): the zip cord holds on to more than the
// hooks that the levels have for it: to wood, and to ladders, of whatever they
// are.  And it is three times as long.
//
// Retail: the crosshair looks for an object with the hook's flag within the
// weapon's range (10000), the shot looks again, and CMoveMgr draws the player
// to the hook and lets go there.  A hook hangs where one drops on to
// something; a wall does not.  So, at wood:
//   - if it ends a little higher up, and there is room, she goes over the edge
//     and stands there;
//   - else she hangs there, until Fire or Jump, or until the zip cord is put away;
//   - a wooden floor she lands on.
// On a ladder she is let go, and climbs it.
//
// A hook is a hand's breadth wide and may be fifty metres off, and a beam not
// much wider: what lies a little beside the aim counts too, the more so from a
// hand in a headset.  The hooks first, then wood and ladders, the nearest to
// the aim.  What was found as Fire was pressed is where the cord goes when the
// weapon goes off, a little later.
//
// Native port only (NOLF_NATIVE).

#ifdef NOLF_NATIVE

#include "stdafx.h"
#include "GameClientShell.h"
#include "WeaponMgr.h"
#include "SurfaceFunctions.h"
#include "ContainerCodes.h"
#include "CommandIDs.h"
#include "VarTrack.h"
#include "cshell/p5_hook.h"
#include "cshell/p8_vr.h"

extern CGameClientShell* g_pGameClientShell;

namespace
{
	const float c_fRetail = 10000.0f;		// Weapons.txt
	const float c_fNear   = 90.0f;			// nearer it is no use
	const float c_fHigher = 110.0f;			// an edge so far over the point is reached

	enum { M_NONE, M_GO, M_OVER, M_HANG, M_LADDER };

	VarTrack	s_vtRange, s_vtWood;
	int			s_eMode = M_NONE;
	bool		s_bHangs;					// (when there)
	bool		s_bEdge;
	LTVector	s_vTo, s_vOver;
	float		s_fLeft, s_fStuck;			// how far it was, and since when no nearer
	bool		s_bJump;					// Jump was up since
	P5HookSpot	s_Kept;						// as Fire was pressed
	float		s_fKept = -100.0f;
	LTVector	s_vGood;					// how far beside the aim there was something: right, up
	bool		s_bGood;
	float		s_fFan = -100.0f;			// when it last looked all around the aim

	LTBOOL OnlyLadders(HOBJECT hObj, void*)
	{
		uint16 nCode = 0;
		return g_pLTClient->GetContainerCode(hObj, &nCode) && nCode == CC_LADDER;
	}

	LTBOOL NotHer(HOBJECT hObj, void*)
	{
		return hObj != g_pLTClient->GetClientObject() && hObj != g_pGameClientShell->GetMoveMgr()->GetObject();
	}

	LTBOOL Seen(HPOLY hPoly, void*)
	{
		return GetSurfaceType(hPoly) != ST_INVISIBLE;
	}

	// (Surface.txt: Wood, Wood that shots go through, Wood Door)
	bool IsWood(int nSurface) { return nSurface == 30 || nSurface == 32 || nSurface == 100; }

	bool Ray(const LTVector& vFrom, const LTVector& vTo, IntersectInfo* pInfo)
	{
		IntersectQuery q;
		q.m_From = vFrom;
		q.m_To = vTo;
		q.m_Flags = INTERSECT_OBJECTS | IGNORE_NONSOLID | INTERSECT_HPOLY;
		q.m_FilterFn = NotHer;
		q.m_PolyFilterFn = Seen;
		return g_pLTClient->IntersectSegment(&q, pInfo) != LTFALSE;
	}

	bool HasCord()
	{
		AMMO* pAmmo = g_pWeaponMgr->GetAmmo(g_pGameClientShell->GetWeaponModel()->GetAmmoId());
		return pAmmo && pAmmo->eInstDamageType == DT_GADGET_ZIPCORD;
	}

	// Does the wall end not far over this point, with room for her on it?
	bool Edge(const LTVector& vPoint, const LTVector& vIn, const LTVector& vDims, LTVector* pStand)
	{
		const LTVector vUp(0.0f, 1.0f, 0.0f), vBefore = vPoint - vIn * 4.0f;
		IntersectInfo info;
		for (float f = 0.0f; f <= c_fHigher; f += 12.0f)
		{
			LTVector v = vBefore + vUp * f;
			if (f > 0.0f && Ray(v - vUp * 12.0f, v, &info))
				return false;				// a ceiling
			if (Ray(v, v + vIn * 26.0f, &info))
				continue;					// still wall
			for (int i = 0; i < 2; i++)
			{
				LTVector vTop = v + vIn * (i ? 24.0f : 10.0f);
				if (!Ray(vTop, vTop - vUp * 16.0f, &info) || info.m_Plane.m_Normal.y < 0.7f)
					continue;
				LTVector vFloor = info.m_Point + vUp * 2.0f;
				if (Ray(vFloor, vFloor + vUp * (vDims.y * 2.0f + 6.0f), &info))
					continue;				// no room
				*pStand = vPoint + vIn * (vDims.x * 0.9f);
				pStand->y = vFloor.y + vDims.y + 2.0f;
				return true;
			}
			return false;
		}
		return false;
	}
}

void P5Hook_Init()
{
	s_vtRange.Init(g_pLTClient, "ZipCordRange", LTNULL, 3.0f);
	s_vtWood.Init(g_pLTClient, "ZipCordWood", LTNULL, 1.0f);
}

static float Range()
{
	float f = s_vtRange.GetFloat(3.0f);
	return c_fRetail * (!(f > 0.1f) ? 0.1f : f > 10.0f ? 10.0f : f);
}

// What is there, straight ahead?
static bool Straight(const LTVector& vFrom, const LTVector& vDir, P5HookSpot* pSpot)
{
	float fRange = Range();
	IntersectInfo info;
	LTVector      vTo = vFrom + vDir * fRange;
	float         fFar = fRange;

	pSpot->eIs = P5H_NONE;
	pSpot->hObj = LTNULL;
	bool bMet = Ray(vFrom, vTo, &info);
	if (bMet)
	{
		uint32 dwUser = 0;
		fFar = (info.m_Point - vFrom).Mag();
		pSpot->vPoint = info.m_Point;
		pSpot->vNormal = info.m_Plane.m_Normal;
		g_pLTClient->GetObjectUserFlags(info.m_hObject, &dwUser);
		if (!IsMainWorld(info.m_hObject) && !(dwUser & USRFLG_CHARACTER) && (dwUser & USRFLG_GADGET_ZIPCORD))
		{
			pSpot->eIs = P5H_HOOK;
			pSpot->hObj = info.m_hObject;
			return true;
		}
		if (!(s_vtWood.GetFloat(1.0f) > 0.0f))
			return false;
		if (!(dwUser & USRFLG_CHARACTER) || IsMainWorld(info.m_hObject))
		{
			SurfaceType eType = info.m_hPoly != INVALID_HPOLY ? GetSurfaceType(info.m_hPoly) : ST_UNKNOWN;
			if (eType == ST_UNKNOWN)
				eType = GetSurfaceType(info.m_hObject);
			if (eType == ST_LADDER)
				pSpot->eIs = P5H_LADDER;
			else if (IsWood((int)eType))
				pSpot->eIs = P5H_WOOD;
		}
	}
	if (!(s_vtWood.GetFloat(1.0f) > 0.0f))
		return false;

	// A ladder is a room to be in, before or around what one sees of it
	IntersectQuery q;
	q.m_From = vFrom;
	q.m_To = vFrom + vDir * (fFar + 24.0f);
	q.m_Flags = INTERSECT_OBJECTS | INTERSECT_HPOLY;
	q.m_FilterFn = OnlyLadders;
	if (g_pLTClient->IntersectSegment(&q, &info))
	{
		pSpot->eIs = P5H_LADDER;
		pSpot->vPoint = info.m_Point;
		pSpot->vNormal = info.m_Plane.m_Normal;
		fFar = (info.m_Point - vFrom).Mag();
	}
	if (fFar < c_fNear)
		pSpot->eIs = P5H_NONE;
	return pSpot->eIs != P5H_NONE;
}

// The level's hook that is nearest to the aim, within this angle (its tangent)
static bool NearHook(const LTVector& vFrom, const LTVector& vDir, float fWide, P5HookSpot* pSpot)
{
	enum { NUM_OBJECTS = 4096, NUM_HOOKS = 64 };
	static HLOCALOBJ s_ahAll[NUM_OBJECTS];
	HLOCALOBJ        ahHook[NUM_HOOKS];
	int              nHooks = 0;
	uint32           nOut = 0, nFound = 0;
	LTVector         vCentre = vFrom;

	if (g_pLTClient->FindObjectsInSphere(&vCentre, Range(), s_ahAll, NUM_OBJECTS, &nOut, &nFound) != LT_OK)
		return false;
	for (uint32 i = 0; i < nOut && i < NUM_OBJECTS && nHooks < NUM_HOOKS; i++)
	{
		uint32 dwUser = 0;
		if (g_pLTClient->GetObjectType(s_ahAll[i]) != OT_MODEL)
			continue;
		g_pLTClient->GetObjectUserFlags(s_ahAll[i], &dwUser);
		if ((dwUser & USRFLG_GADGET_ZIPCORD) && !(dwUser & USRFLG_CHARACTER))
			ahHook[nHooks++] = s_ahAll[i];
	}

	bool bAny = false;
	for (int i = 0; i < nHooks; i++)
	{
		LTVector vAt, vWay;
		g_pLTClient->GetObjectPos(ahHook[i], &vAt);
		vWay = vAt - vFrom;
		float fAlong = vWay.Dot(vDir);
		if (fAlong < 1.0f)
			continue;
		float fBeside = (vWay - vDir * fAlong).Mag() / fAlong;
		P5HookSpot spot;
		if (fBeside >= fWide)
			continue;
		vWay.Norm();
		if (!Straight(vFrom, vWay, &spot) || spot.eIs != P5H_HOOK)
			continue;						// something is before it
		fWide = fBeside;
		*pSpot = spot;
		bAny = true;
	}
	return bAny;
}

bool P5Hook_Find(const LTVector& vFrom, const LTVector& vDir, P5HookSpot* pSpot, bool bAll)
{
	const bool bVR = P8VR_View();
	const float fNow = g_pLTClient->GetTime();
	P5HookSpot  spot;

	bool bAhead = Straight(vFrom, vDir, pSpot);
	if (bAhead && pSpot->eIs == P5H_HOOK)
		return true;
	if (NearHook(vFrom, vDir, bVR ? 0.09f : 0.03f, &spot))	// (5 degrees, or 1.7)
	{
		*pSpot = spot;
		return true;
	}
	if (bAhead)
	{
		s_bGood = false;
		return true;
	}

	LTVector vR = vDir.Cross(LTVector(0.0f, 1.0f, 0.0f)), vU;
	if (vR.Mag() < 0.05f)
		vR.Init(1.0f, 0.0f, 0.0f);
	vR.Norm();
	vU = vR.Cross(vDir);
	if (s_bGood && !bAll)					// (it was there a moment ago)
	{
		LTVector v = vDir + vR * s_vGood.x + vU * s_vGood.y;
		v.Norm();
		if (Straight(vFrom, v, pSpot))
			return true;
	}
	if (!bAll && fNow >= s_fFan && fNow - s_fFan < 0.1f)
		return false;						// (all around is a lot to look at in every frame)
	s_fFan = fNow;
	s_bGood = false;
	const int nRings = bVR ? 4 : 2;
	for (int i = 1; i <= nRings; i++)
	{
		const float fOff = (bVR ? 0.0175f : 0.012f) * i;
		const int   nOn = 6 + i * 2;
		for (int k = 0; k < nOn; k++)
		{
			float a = MATH_CIRCLE * k / nOn;
			LTVector o((float)sin(a) * fOff, (float)cos(a) * fOff, 0.0f), v = vDir + vR * o.x + vU * o.y;
			v.Norm();
			if (Straight(vFrom, v, pSpot))
			{
				s_vGood = o;
				s_bGood = true;
				return true;
			}
		}
	}
	return false;
}

bool P5Hook_Press(const LTVector& vFrom, const LTVector& vDir)
{
	P5HookSpot spot;
	if (!P5Hook_Find(vFrom, vDir, &spot, true))
		return false;
	s_Kept = spot;
	s_fKept = g_pLTClient->GetTime();
	return true;
}

bool P5Hook_Shot(P5HookSpot* pSpot)
{
	float f = g_pLTClient->GetTime() - s_fKept;
	if (f < 0.0f || f > 1.0f)
		return false;
	*pSpot = s_Kept;
	return true;
}

bool P5Hook_Fly(const P5HookSpot& spot)
{
	HOBJECT  hBody = g_pGameClientShell->GetMoveMgr()->GetObject();
	LTVector vDims, vPos, n = spot.vNormal;
	if (spot.eIs != P5H_WOOD && spot.eIs != P5H_LADDER)
		return false;

	g_pLTClient->Physics()->GetObjectDims(hBody, &vDims);
	g_pLTClient->GetObjectPos(hBody, &vPos);
	if (n.Dot(spot.vPoint - vPos) > 0.0f)
		n = n * -1.0f;
	s_bHangs = s_bEdge = false;
	s_vTo = spot.vPoint;
	s_eMode = spot.eIs == P5H_LADDER ? M_LADDER : M_GO;
	if (s_eMode == M_GO)
	{
		// where her middle is when she is there
		float fOff = (float)(fabs(n.x) * vDims.x + fabs(n.y) * vDims.y + fabs(n.z) * vDims.z) + 3.0f;
		s_vTo += n * fOff;
		s_bHangs = n.y < 0.7f;
		LTVector vIn(-n.x, 0.0f, -n.z);
		if (fabs(n.y) < 0.5f)
		{
			vIn.Norm();
			s_bEdge = Edge(spot.vPoint, vIn, vDims, &s_vOver);
			if (s_bEdge)
				s_vTo.y = s_vOver.y + 4.0f;
		}
	}
	s_fLeft = 1.0e9f;
	s_fStuck = 0.0f;
	s_bJump = false;
	return true;
}

bool P5Hook_On() { return s_eMode != M_NONE; }
void P5Hook_Off() { s_eMode = M_NONE; }

bool P5Hook_Move(HOBJECT hBody, float fSpeed, LTVector& vVel)
{
	float    fTime = g_pGameClientShell->GetFrameTime();
	LTVector vPos;
	g_pLTClient->GetObjectPos(hBody, &vPos);
	vVel.Init();

	// put away, or let go with a jump
	bool bJump = g_pLTClient->IsCommandOn(COMMAND_ID_JUMP) != LTFALSE;
	if (!HasCord() || (bJump && s_bJump))
		return false;
	s_bJump = !bJump;
	if (s_eMode == M_HANG || fTime <= 0.0f)
		return true;

	LTVector vWay = (s_eMode == M_OVER ? s_vOver : s_vTo) - vPos;
	float    fLeft = vWay.Mag();
	if (s_eMode == M_LADDER && fLeft < 100.0f && g_pGameClientShell->GetMoveMgr()->IsBodyOnLadder())
		return false;						// she has it

	// no nearer for a while: something is in the way
	if (fLeft < s_fLeft - 2.0f)
	{
		s_fLeft = fLeft;
		s_fStuck = 0.0f;
	}
	else
		s_fStuck += fTime;

	if (fLeft < 5.0f || s_fStuck > 0.4f)
	{
		if (s_eMode == M_GO && s_bEdge && (fLeft < 5.0f || vPos.y > s_vOver.y - 3.0f))
		{
			s_eMode = M_OVER;
			s_fLeft = 1.0e9f;
			s_fStuck = 0.0f;
			return true;
		}
		if (s_eMode == M_GO && s_bHangs)
		{
			s_eMode = M_HANG;
			return true;
		}
		return false;
	}
	if (s_eMode == M_OVER && fSpeed > 250.0f)
		fSpeed = 250.0f;					// (she climbs over)
	if (fSpeed * fTime > fLeft)
		fSpeed = fLeft / fTime;
	vVel = vWay * (fSpeed / fLeft);
	return true;
}

#endif // NOLF_NATIVE
