// ----------------------------------------------------------------------- //
//
// MODULE  : p6_botmove.cpp
//
// PURPOSE : Package P6 (MODERN.md), M-P6-19: how a bot moves, and where to.
//
//           A person is moved by his own client, and the server only follows.
//           A bot is moved here, by the same physics: he is given a speed
//           over the floor, and the engine does walls, steps and falling
//           (CPlayerObj::P6BotMove).
//
//           He goes from one place he knows to another: where players come
//           in, and where things lie to be picked up.  Only straight ways,
//           walked in thought first (P6BotMove_Walk): not into walls, off
//           high edges or into water.  Where no such place can be reached
//           he goes where there is most room and he has not been lately.
//           Real routes are step 2 of docs/BOTS.md.
//
//           The native port only (NOLF_NATIVE).
//
// ----------------------------------------------------------------------- //

#include "stdafx.h"

#ifdef NOLF_NATIVE

#include "PlayerObj.h"
#include "GameServerShell.h"
#include "GameStartPoint.h"
#include "PickupItem.h"
#include "ContainerCodes.h"
#include "object/p6_bots.h"
#include "object/p6_botmove.h"

extern CGameServerShell* g_pGameServerShell;

namespace
{
	const float c_fHalf  = 53.1f;			// of a person's height
	const float c_fStep  = 24.0f;			// he walks in thought by these
	const float c_fClimb = 30.0f;			// (a stair the physics take is 32)
	const float c_fHop   = 60.0f;			// ..and what he jumps on (he jumps 75 high)
	const float c_fDrop  = 250.0f;			// a fall from 300 hurts
	const float c_fRun   = 285.0f;			// how fast he comes to an edge, about
	const float c_fPull  = 2000.0f;			// gravity
	const float c_fSpeedUp = 1800.0f;		// a second, to get going and to stop
	const float c_fTurn  = 9.0f;			// radians a second, at the most

	enum { c_nBots = 15, c_nPlaces = 160, c_nWas = 8 };

	struct Mover
	{
		LTVector vGoal, vLast, vVel;		// vVel: over the floor
		LTVector vAt;						// the update before
		LTVector aWas[c_nWas];				// where he has been
		int      nWas, nStuck;
		bool     bGoal, bBack, bDodge, bAfter;
		float    fSince, fCheck, fWait, fJump;
		float    fYaw, fPitch, fNew;
	};

	Mover    s_a[c_nBots];
	LTVector s_aPlaces[c_nPlaces];
	bool     s_aThings[c_nPlaces];			// something to pick up, or a start point
	int      s_nPlaces = -1;				// -1: not looked yet

	float Flat(const LTVector& v) { return (float)sqrt(v.x * v.x + v.z * v.z); }

	float Angle(float f)
	{
		while (f > MATH_PI)  f -= MATH_CIRCLE;
		while (f < -MATH_PI) f += MATH_CIRCLE;
		return f;
	}

	LTBOOL NoPeople(HOBJECT hObj, void*)
	{
		// (nor a volume: the ray would stop on water)
		return !IsCharacter(hObj) && !IsCharacterHitBox(hObj) && g_pLTServer->GetObjectType(hObj) != OT_CONTAINER;
	}

	// Is there something ahead he can only jump on?  How high its top is over
	// his feet, or 0.
	float Ledge(const LTVector& vAt, const LTVector& vDir, float fAhead)
	{
		LTVector vUp(0.0f, c_fHop + 6.0f, 0.0f), vTo = vAt + vDir * fAhead, vFloor;

		if (P6BotMove_Hits(vAt, vAt + vUp + LTVector(0.0f, c_fHalf, 0.0f)))		// (room to jump)
			return 0.0f;
		vTo.y = vAt.y - c_fHalf + c_fHop + 6.0f;
		if (P6BotMove_Hits(LTVector(vAt.x, vTo.y, vAt.z), vTo + vDir * 20.0f) ||
			P6BotMove_Hits(vAt + LTVector(0.0f, c_fHalf + c_fHop - 10.0f, 0.0f), vTo + vDir * 20.0f + LTVector(0.0f, 2.0f * c_fHalf - 10.0f, 0.0f)) ||
			!P6BotMove_Hits(vTo, vTo - LTVector(0.0f, c_fHop + 6.0f - c_fClimb, 0.0f), &vFloor))
			return 0.0f;
		return vFloor.y - (vAt.y - c_fHalf);
	}

	void AddPlace(HOBJECT hObj, bool bThing)
	{
		LTVector v;
		if (s_nPlaces >= c_nPlaces)
			return;
		g_pLTServer->GetObjectPos(hObj, &v);
		v.y += 5.0f;
		if (P6BotMove_Hits(v, v - LTVector(0.0f, 1000.0f, 0.0f), &v))
		{
			v.y += c_fHalf;
			s_aThings[s_nPlaces] = bThing;
			s_aPlaces[s_nPlaces++] = v;
		}
	}

	void Look()
	{
		HCLASS  hStart = g_pLTServer->GetClass("GameStartPoint"), hItem = g_pLTServer->GetClass("PickupItem");
		HOBJECT hObj;

		s_nPlaces = 0;
		for (int n = 0; n < 2; n++)
		{
			for (hObj = n ? g_pLTServer->GetNextInactiveObject(LTNULL) : g_pLTServer->GetNextObject(LTNULL); hObj;
				hObj = n ? g_pLTServer->GetNextInactiveObject(hObj) : g_pLTServer->GetNextObject(hObj))
			{
				HCLASS hClass = g_pLTServer->GetObjectClass(hObj);
				if (hItem && g_pLTServer->IsKindOf(hClass, hItem))
					AddPlace(hObj, true);
				else if (hStart && g_pLTServer->IsKindOf(hClass, hStart) &&
					((GameStartPoint*)g_pLTServer->HandleToObject(hObj))->GetGameType() == g_pGameServerShell->GetGameType())
					AddPlace(hObj, false);
			}
		}
	}

	// How far from where he has been lately
	float Fresh(const Mover& m, const LTVector& v)
	{
		float fBest = 1500.0f;
		for (int i = 0; i < c_nWas && i < m.nWas; i++)
		{
			float f = Flat(v - m.aWas[i]) + 2.0f * (float)fabs(v.y - m.aWas[i].y);
			if (f < fBest)
				fBest = f;
		}
		return fBest;
	}

	void NextGoal(Mover& m, const LTVector& vPos, bool bNeeds)
	{
		LTVector vEnd, vBest;
		float    fBest = 0.0f;

		// a place he knows, by a straight way
		if (m.nStuck == 0)
		{
			for (int nTry = 0; nTry < 14 && s_nPlaces > 0; nTry++)
			{
				int nPlace = GetRandom(0, s_nPlaces - 1);
				const LTVector& v = s_aPlaces[nPlace];
				LTVector vDir = v - vPos;
				float    fLen = Flat(vDir), fFresh = Fresh(m, v);
				if (bNeeds && s_aThings[nPlace])
					fFresh *= 3.0f;
				if (fLen < 120.0f || fLen > 2500.0f || fFresh < 150.0f || fFresh * GetRandom(0.6f, 1.4f) < fBest)
					continue;
				vDir.y = 0.0f;
				if (P6BotMove_Walk(vPos, vDir, fLen, &vEnd) > fLen - 35.0f && (float)fabs(vEnd.y - v.y) < 50.0f)
				{
					vBest = vEnd;
					fBest = fFresh;
				}
			}
		}

		// or where there is room: always looked at, for places alone would
		// keep him in the room they are in
		if (fBest < 700.0f || GetRandom(0, 3) == 0)
		{
			float fOff = GetRandom(0.0f, MATH_CIRCLE);
			for (int i = 0; i < 20; i++)
			{
				float    fWay = fOff + i * (MATH_CIRCLE / 20.0f);
				LTVector vDir((float)sin(fWay), 0.0f, (float)cos(fWay));
				float    fLen = P6BotMove_Walk(vPos, vDir, m.nStuck ? 250.0f : 1200.0f, &vEnd);
				if (fLen < 50.0f)
					continue;
				float f = (Fresh(m, vEnd) * 0.8f + fLen * 0.3f) * GetRandom(0.6f, 1.2f);
				if (f > fBest)
				{
					vBest = vEnd;
					fBest = f;
				}
			}
		}

		// He stands too close to something for any of that: a few steps by a
		// narrower look, or by the floor alone.  The physics hold him if there
		// is a wall.
		for (int i = 0; i < 24 && fBest <= 0.0f; i++)
		{
			float fWay = GetRandom(0.0f, MATH_CIRCLE);
			if (P6BotMove_Walk(vPos, LTVector((float)sin(fWay), 0.0f, (float)cos(fWay)), 80.0f, &vEnd, i < 16 ? 10.0f : 0.0f) > 35.0f)
			{
				vBest = vEnd;
				fBest = 1.0f;
			}
		}
		m.bGoal = fBest > 0.0f;
		m.fSince = 0.0f;
		m.fCheck = 0.0f;
		m.vLast = vPos;
		if (m.bGoal)
			m.vGoal = vBest;
		m.nStuck = 0;
	}

	// To the left or the right of whom he looks at, a few steps
	void NextDodge(Mover& m, const LTVector& vPos, float fYaw)
	{
		float fSide = GetRandom(0, 1) ? 1.0f : -1.0f;
		m.bGoal = false;
		for (int i = 0; i < 3 && !m.bGoal; i++, fSide = -fSide)
		{
			float    fWay = fYaw + fSide * (i == 2 ? MATH_PI : MATH_HALFPI + GetRandom(-0.5f, 0.4f));
			LTVector vEnd;
			if (P6BotMove_Walk(vPos, LTVector((float)sin(fWay), 0.0f, (float)cos(fWay)), GetRandom(90.0f, 260.0f), &vEnd) > 45.0f)
			{
				m.vGoal = vEnd;
				m.bGoal = true;
			}
		}
		m.fSince = m.fCheck = 0.0f;
		m.vLast = vPos;
		m.nStuck = 0;
	}

	float Turn(float fFrom, float fTo, float fTime)
	{
		float f = Angle(fTo - fFrom) * (1.0f - (float)exp(-12.0f * fTime)), fMost = c_fTurn * fTime;
		return Angle(fFrom + (f > fMost ? fMost : f < -fMost ? -fMost : f));
	}
}

bool P6BotMove_Hits(const LTVector& vFrom, const LTVector& vTo, LTVector* pAt)
{
	IntersectQuery q;
	IntersectInfo  i;
	q.m_From     = vFrom;
	q.m_To       = vTo;
	q.m_Flags    = IGNORE_NONSOLID | INTERSECT_OBJECTS | INTERSECT_HPOLY;
	q.m_FilterFn = NoPeople;
	if (!g_pLTServer->IntersectSegment(&q, &i))
		return false;
	if (pAt)
		*pAt = i.m_Point;
	return true;
}

float P6BotMove_Walk(const LTVector& vFrom, LTVector vDir, float fLen, LTVector* pEnd, float fWide)
{
	LTVector vAt = vFrom, vFloor;
	float    fDone = 0.0f;
	LTVector vEdge;							// of the last drop
	float    fEdge = 0.0f, fNeeds = 0.0f;	// ..and how far on he comes down, running
	bool     bCut = false, bWet = IsLiquid(GetContainerCode(g_pLTServer, vFrom - LTVector(0.0f, 20.0f, 0.0f))) != LTFALSE;

	vDir.y = 0.0f;
	vDir.Norm();
	LTVector vSide(vDir.z, 0.0f, -vDir.x);
	vSide *= fWide;
	*pEnd = vAt;
	bCut = true;
	while (true)
	{
		if (fDone >= fLen)
		{
			bCut = false;
			break;
		}
		float    fStep = fLen - fDone < c_fStep ? fLen - fDone : c_fStep;
		LTVector vTo = vAt + vDir * fStep, vFront = vTo + vDir * fWide;
		LTVector vLow(0.0f, -c_fHalf + c_fClimb + 4.0f, 0.0f), vHigh(0.0f, c_fHalf - 8.0f, 0.0f);

		if (fWide > 0.0f && (P6BotMove_Hits(vAt + vLow, vFront + vLow) || P6BotMove_Hits(vAt + vHigh, vFront + vHigh) ||
			P6BotMove_Hits(vTo - vSide, vTo + vSide)))
		{
			// up a ledge, by a jump
			float fUp = Ledge(vAt, vDir, fWide + 14.0f);
			if (fUp <= 0.0f)
				break;
			vAt += vDir * (fWide + 14.0f);
			vAt.y += fUp;
			fDone += fWide + 14.0f;
			*pEnd = vAt;
			continue;
		}
		if (!P6BotMove_Hits(vTo + LTVector(0.0f, 10.0f, 0.0f), vTo - LTVector(0.0f, c_fHalf + c_fDrop, 0.0f), &vFloor))
			break;
		vTo.y = vFloor.y + c_fHalf;
		if (vTo.y - vAt.y > c_fClimb && Ledge(vAt, vDir, fStep) <= 0.0f)
			break;

		ContainerCode eIn = GetContainerCode(g_pLTServer, vTo - LTVector(0.0f, 20.0f, 0.0f));
		if ((IsLiquid(eIn) && !bWet) || eIn == CC_ENDLESS_FALL || eIn == CC_ELECTRICITY || eIn == CC_POISON_GAS)
			break;
		if (vAt.y - vTo.y > 40.0f)
		{
			if (fDone < fEdge + fNeeds)		// (over another edge before he is down)
				break;
			vEdge = vAt;
			fEdge = fDone;
			fNeeds = c_fRun * (float)sqrt(2.0f * (vAt.y - vTo.y) / c_fPull) + 30.0f;
		}
		vAt = vTo;
		fDone += fStep;
		*pEnd = vAt;
	}
	if (fNeeds > 0.0f && fDone < fEdge + fNeeds)
	{
		*pEnd = vEdge;
		fDone = fEdge;
		bCut = true;
	}
	if (bCut && fWide > 0.0f && fDone > 0.0f)		// not to the very edge, or the wall
	{
		float fBack = fDone < 60.0f ? fDone * 0.5f : 30.0f;
		*pEnd -= vDir * fBack;
		fDone -= fBack;
	}
	return fDone;
}

void P6BotMove_Level()
{
	s_nPlaces = -1;
}

void P6BotMove_Spawned(int nBot)
{
	Mover& m = s_a[nBot];
	memset((void*)&m, 0, sizeof(m));
	m.fNew = 1.0f;
}

void P6BotMove_Way(int nBot, float* pYaw, float* pPitch)
{
	*pYaw = s_a[nBot].fYaw;
	*pPitch = s_a[nBot].fPitch;
}

void P6BotMove_Update(int nBot, CPlayerObj* pPlayer, const BotWish& wish, float fTime)
{
	Mover&   m = s_a[nBot];
	LTVector vPos, vWant(0, 0, 0);

	g_pLTServer->GetObjectPos(pPlayer->m_hObject, &vPos);
	if (s_nPlaces < 0)
		Look();
	if (m.fNew <= 0.0f && Flat(vPos - m.vAt) > 200.0f)		// (a new round, or a teleport)
		P6BotMove_Spawned(nBot);
	m.vAt = vPos;
	if (m.fNew > 0.0f)			// (just come in: the way he was turned)
	{
		LTRotation rRot;
		LTVector   vU, vR, vF;
		g_pLTServer->GetObjectRotation(pPlayer->m_hObject, &rRot);
		g_pLTServer->GetRotationVectors(&rRot, &vU, &vR, &vF);
		m.fYaw = (float)atan2(vF.x, vF.z);
		m.fNew = 0.0f;
	}

	CollisionInfo info;
	info.m_hObject = LTNULL;
	g_pLTServer->GetStandingOn(pPlayer->m_hObject, &info);
	bool bGround = info.m_hObject != LTNULL;

	// He sees somebody, or has lost him
	if (wish.bDodge != m.bDodge)
		m.bGoal = false;
	if (wish.bAfter && !m.bAfter)
	{
		LTVector vWay = wish.vAfter - vPos, vEnd;
		float    fLen = P6BotMove_Walk(vPos, vWay, Flat(vWay), &vEnd);
		if (fLen > 60.0f)
		{
			m.vGoal = vEnd;
			m.bGoal = true;
			m.fSince = m.fCheck = 0.0f;
			m.vLast = vPos;
		}
	}
	m.bDodge = wish.bDodge;
	m.bAfter = wish.bAfter;

	// Is he there, or does he get nowhere?
	m.fSince += fTime;
	m.fCheck += fTime;
	if (m.bGoal && Flat(m.vGoal - vPos) < 30.0f)
	{
		if (!wish.bDodge)
			m.aWas[m.nWas++ % c_nWas] = vPos;
		if (m.nWas >= 2 * c_nWas)
			m.nWas -= c_nWas;
		m.bGoal = false;
	}
	else if (m.bGoal && m.fCheck > 0.5f)
	{
		if (Flat(vPos - m.vLast) < 25.0f)
		{
			m.bGoal = false;
			m.nStuck = 1;
		}
		m.fCheck = 0.0f;
		m.vLast = vPos;
	}
	if (m.bGoal && m.fSince > (wish.bDodge ? 1.2f : 15.0f))
		m.bGoal = false;

	// (looking for a way costs: one of them in each update, and not in the air)
	static float s_fLooked;
	float fNow = g_pLTServer->GetTime();
	if (m.fWait > 0.0f)
		m.fWait -= fTime;
	else if (!m.bGoal && bGround && (fNow != s_fLooked))
	{
		s_fLooked = fNow;
		if (wish.bDodge)
			NextDodge(m, vPos, wish.fYaw);
		else
			NextGoal(m, vPos, wish.bNeeds);
		if (!m.bGoal)
			m.fWait = 0.4f;
	}

	if (m.bGoal)
	{
		vWant = m.vGoal - vPos;
		vWant.y = 0.0f;
		vWant.Norm(pPlayer->P6RunSpeed());
	}
	if (bGround)
	{
		LTVector vMore = vWant - m.vVel;
		float    f = Flat(vMore), fMost = c_fSpeedUp * fTime;
		m.vVel += f > fMost ? vMore * (fMost / f) : vMore;
	}

	float fSpeed = Flat(m.vVel);
	bool  bJump = false;
	m.fJump -= fTime;
	if (bGround && m.bGoal && fSpeed > 25.0f && m.fJump <= 0.0f)
	{
		LTVector vWay = vWant;
		vWay.Norm();
		bJump = Ledge(vPos, vWay, 48.0f) > c_fClimb + 1.0f || Ledge(vPos, vWay, 30.0f) > c_fClimb + 1.0f;
		if (bJump)
			m.fJump = 0.6f;
	}
	float fYaw = wish.bLook ? wish.fYaw : fSpeed > 40.0f ? (float)atan2(m.vVel.x, m.vVel.z) : m.fYaw;
	m.fYaw = Turn(m.fYaw, fYaw, fTime);
	m.fPitch = Turn(m.fPitch, wish.bLook ? wish.fPitch : 0.0f, fTime);

	pPlayer->P6BotMove(m.vVel, m.fYaw, m.fPitch, bJump, bGround, wish.bFires, &m.bBack);
}

#endif // NOLF_NATIVE
