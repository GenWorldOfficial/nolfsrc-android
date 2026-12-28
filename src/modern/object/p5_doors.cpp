// ----------------------------------------------------------------------- //
//
// MODULE  : p5_doors.cpp
//
// PURPOSE : Package P5 (MODERN.md), M-P5-42: doors on hinges swing.
//
//           A kick bursts one open, and it flies round, against the wall and
//           back a little.  Whom it meets it stops at; who is hit hard by it
//           stumbles.  One that is ajar gives way to whoever walks into it.
//           In a headset a hand takes hold of it and pulls or pushes it to
//           where it wants it (cshell/p8_door.cpp), and gives it a swing when
//           it lets go.  It falls shut when it comes back to its frame slowly.
//
//           To the original's code it is "opening" while it swings, "open"
//           where it comes to rest, and closed when it is less than half open,
//           for those who look whether they can go through: they open it.  So
//           saved games, commands, portals and the light go on as they did.
//
//           What is locked, what only the mission opens, what crushes, and
//           what does not turn about an upright axis is as it always was.  A
//           door that opens one way only gives way only that way: kicked
//           against its frame it is just opened.
//
//           Everything is the server's, so it is the same for all in a
//           multiplayer game.  DoorPhysics 0: none of it.  DoorSwing: how
//           freely they swing, 1 as made.  Native port only (NOLF_NATIVE).
//
// ----------------------------------------------------------------------- //

#include "stdafx.h"

#ifdef NOLF_NATIVE

#include "HingedDoor.h"
#include "PlayerObj.h"
#include "AIHuman.h"
#include "ServerUtilities.h"
#include "ServerSoundMgr.h"
#include "CVarTrack.h"
#include "MsgIDs.h"
#include "object/p5_kick.h"
#include "object/p5_doors.h"
#include "GameServerShell.h"

extern CGameServerShell* g_pGameServerShell;

#include <math.h>

namespace
{
	const float	c_fKick = 7.0f;			// radians a second, by its edge
	const float	c_fPunch = 3.5f;
	const float	c_fMost = 9.0f;
	const float	c_fLatch = DEG2RAD(2.5f);	// so near its frame it falls shut
	const float	c_fHurts = 230.0f;		// units a second, where it meets somebody

	CVarTrack	s_On, s_Swing;

	void Vars()
	{
		if (!s_On.IsInitted())
		{
			s_On.Init(g_pLTServer, "DoorPhysics", LTNULL, 1.0f);
			s_Swing.Init(g_pLTServer, "DoorSwing", LTNULL, 1.0f);
		}
	}
	float Clamp(float f, float a, float b) { return f < a ? a : f > b ? b : f; }
	float Turn(float f)
	{
		while (f > MATH_PI)	 f -= MATH_CIRCLE;
		while (f < -MATH_PI) f += MATH_CIRCLE;
		return f;
	}
	void Bang(const LTVector& v, const char* pName, float fRadius, int nVolume)
	{
		LTVector vPos = v;
		g_pServerSoundMgr->PlaySoundFromPos(vPos, (char*)pName, fRadius, SOUNDPRIORITY_MISC_HIGH, 0, nVolume);
	}
	RotatingDoor* Swings(HOBJECT hObj)
	{
		return hObj && IsKindOf(hObj, "RotatingDoor") ? (RotatingDoor*)g_pLTServer->HandleToObject(hObj) : LTNULL;
	}
}

// ----------------------------------------------------------------------- //
//	What it is

LTBOOL RotatingDoor::P5Can()
{
	Vars();
	float f = (float)fabs(m_vRotationAngles.y);
	return s_On.GetFloat() != 0.0f && fabs(m_vRotationAngles.x) < 1.0f && fabs(m_vRotationAngles.z) < 1.0f && f > 25.0f && f < 175.0f &&
		(m_dwStateFlags & DF_ACTIVATETRIGGER) && !(m_dwStateFlags & (DF_FORCEMOVE | DF_STARTOPEN)) && !m_bIsKeyframed;
}

float RotatingDoor::P5Angle() { return m_fYaw - m_vClosedAngles.y; }

// The side it is open to: its angles are those of that
void RotatingDoor::P5Side(float fSide)
{
	float f = DEG2RAD(m_vRotationAngles.y);
	m_vOpenAngles.y = m_vClosedAngles.y + (float)fabs(f) * fSide;
	m_vOpenDir.y = fSide;
}
void HingedDoor::P5Side(float fSide)
{
	RotatingDoor::P5Side(fSide);
	m_bOpeningNormal = (m_vOriginalOpenAngles.y - m_vClosedAngles.y) * fSide > 0.0f;
}

LTVector RotatingDoor::P5Hinge()
{
	return m_vOriginalPos + m_vRotPtOffset;
}

// How fast it would turn, for vVel (units a second) at vAt
float RotatingDoor::P5Spin(const LTVector& vAt, const LTVector& vVel)
{
	LTVector r = vAt - P5Hinge();
	float    rr = r.x * r.x + r.z * r.z;
	return rr > 9.0f ? (r.z * vVel.x - r.x * vVel.z) / rr : 0.0f;
}

// It leaves its frame, to that side; false: it does not
LTBOOL RotatingDoor::P5Unlatch(float fSide)
{
	if (m_dwDoorState == DOORSTATE_CLOSED)
	{
		// (where it is now: it may have been moved, as on a lift)
		g_pLTServer->GetObjectPos(m_hObject, &m_vOriginalPos);
		if (!P5BothWays() && fSide * m_vRotationAngles.y < 0.0f)
			return LTFALSE;
		SetOpening();					// (its sound, its portal, its knob)
		P5Side(fSide);
	}
	else if (m_dwDoorState == DOORSTATE_CLOSING || !m_bP5Free)
	{
		float a = P5Angle();
		if (fabs(a) > 0.01f)
			P5Side(a > 0.0f ? 1.0f : -1.0f);
		m_dwDoorState = DOORSTATE_OPENING;
	}
	m_bP5Free = LTTRUE;
	m_bAjar = LTFALSE;
	SetNextUpdate(0.01f);
	return LTTRUE;
}

// ----------------------------------------------------------------------- //
//	What is done to it

LTBOOL RotatingDoor::P5Push(CPlayerObj* pBy, const LTVector& vAt, const LTVector& vDir, LTBOOL bKick)
{
	if (!P5Can())
		return LTFALSE;
	if (m_dwDoorState == DOORSTATE_CLOSED)
		g_pLTServer->GetObjectPos(m_hObject, &m_vOriginalPos);
	// (a foot at the hinge moves it as well as one at the edge: she knows how to kick)
	float w = P5Spin(vAt, vDir * 100.0f);
	if (fabs(w) < 0.12f)
		return LTFALSE;
	float fSide = w > 0.0f ? 1.0f : -1.0f;

	SetActivateObj(pBy->m_hObject);
	if (m_bLocked && m_dwDoorState == DOORSTATE_CLOSED)
	{
		TriggerHandler(LTFALSE);		// (it rattles, and says so)
		return LTTRUE;
	}
	bool bClosed = m_dwDoorState == DOORSTATE_CLOSED;
	if (bClosed && !bKick)
		return LTFALSE;					// (a fist does not open it)
	if (!P5Unlatch(fSide))
	{
		TriggerHandler();				// it opens towards her
		return LTTRUE;
	}
	m_hP5By = pBy->m_hObject;
	m_bP5Held = LTFALSE;
	float fNew = fSide * (bKick ? c_fKick : c_fPunch);
	m_fP5Spin = bClosed || m_fP5Spin * fNew < 0.0f ? fNew : m_fP5Spin + fNew;
	m_fP5Spin = Clamp(m_fP5Spin, -c_fMost, c_fMost);
	if (bKick)
		Bang(vAt, "Guns\\Snd\\impacts\\hand\\wood\\impact1.wav", 1400.0f, 100);

	// the other wing goes with it
	RotatingDoor* pLink = bClosed ? Swings(m_hDoorLink) : LTNULL;
	if (pLink && pLink != this && pLink->m_dwDoorState == DOORSTATE_CLOSED && !pLink->m_bLocked)
	{
		LTVector vMid;
		g_pLTServer->GetObjectPos(pLink->m_hObject, &vMid);
		pLink->m_vOriginalPos = vMid;
		float fOther = pLink->P5Can() ? pLink->P5Spin(vMid, vDir * 100.0f) : 0.0f;
		pLink->SetActivateObj(pBy->m_hObject);
		if (fOther != 0.0f && pLink->P5Unlatch(fOther > 0.0f ? 1.0f : -1.0f))
		{
			pLink->m_hP5By = pBy->m_hObject;
			pLink->m_bP5Held = LTFALSE;
			pLink->m_fP5Spin = (fOther > 0.0f ? 0.7f : -0.7f) * c_fKick;
		}
		else
			pLink->TriggerLink(pBy->m_hObject);
	}
	return LTTRUE;
}

// Somebody walks into one that stands open
// (told of a player by his PC: P8Door_Walk)
void RotatingDoor::TouchNotify(HOBJECT hObj)
{
	if (IsCharacter(hObj))
		P5Bump(hObj);
}

void RotatingDoor::P5Bump(HOBJECT hObj)
{
	if (!P5Can() || m_bP5Held || g_pLTServer->GetTime() < m_fP5Hit || (m_dwDoorState != DOORSTATE_OPEN && !m_bP5Free) || fabs(P5Angle()) < 0.02f)
		return;
	LTVector vMid, v, r;
	g_pLTServer->GetObjectPos(m_hObject, &vMid);
	g_pLTServer->GetObjectPos(hObj, &v);
	r = vMid - P5Hinge();
	v -= P5Hinge();
	float s = r.z * v.x - r.x * v.z;		// which side of it he is on
	float w = s > 0.0f ? -2.2f : 2.2f;
	// (it is not pushed past where it stops; nor faster than he walks)
	if (P5Angle() * w > 0.0f && fabs(m_fYaw - m_vOpenAngles.y) < 0.03f)
		return;
	if (m_bP5Free && (m_fP5Spin * w > 0.0f ? fabs(m_fP5Spin) > fabs(w) : fabs(m_fP5Spin) > 0.3f))
		return;							// (that it comes at him is seen to in P5Swing)
	P5Unlatch(P5Angle() > 0.0f ? 1.0f : -1.0f);
	m_fP5Spin = w;
}

// A hand has it: bTake at first, then where that hand is
LTBOOL RotatingDoor::P5Hand(CPlayerObj* pBy, const LTVector& vAt, LTBOOL bTake)
{
	if (!P5Can())
		return LTFALSE;
	if (m_dwDoorState == DOORSTATE_CLOSED)
		g_pLTServer->GetObjectPos(m_hObject, &m_vOriginalPos);
	LTVector r = vAt - P5Hinge();
	if (r.x * r.x + r.z * r.z < 25.0f)
		return !bTake;
	float f = (float)atan2(r.x, r.z);
	SetActivateObj(pBy->m_hObject);
	if (bTake)
	{
		if (m_bLocked && m_dwDoorState == DOORSTATE_CLOSED)
		{
			TriggerHandler(LTFALSE);
			return LTFALSE;
		}
		m_hP5By = pBy->m_hObject;
		m_fP5Off = Turn(m_fYaw - f);
	}
	else if (m_hP5By != pBy->m_hObject || (!m_bP5Held && !bTake && m_dwDoorState != DOORSTATE_CLOSED && !m_bP5Free))
		return LTFALSE;

	float a = P5Angle(), fWant = a + Turn(f + m_fP5Off - m_fYaw);
	m_fP5Till = g_pLTServer->GetTime() + 0.7f;
	if (m_dwDoorState == DOORSTATE_CLOSED)
	{
		// the handle gives after a little
		if (fabs(fWant) < DEG2RAD(3.0f) || !P5Unlatch(fWant > 0.0f ? 1.0f : -1.0f))
			return LTTRUE;
	}
	else if (!m_bP5Free || bTake)
		P5Unlatch(a >= 0.0f ? 1.0f : -1.0f);
	m_bP5Held = LTTRUE;
	m_fP5Want = fWant;
	return LTTRUE;
}

void RotatingDoor::P5Let(CPlayerObj* pBy)
{
	if (m_bP5Held && m_hP5By == pBy->m_hObject)
		m_bP5Held = LTFALSE;
}

// ----------------------------------------------------------------------- //
//	It swings

// Who is in its way at fYaw
HOBJECT RotatingDoor::P5Meets(float fYaw, float fSpin)
{
	LTVector   vPos;
	LTRotation rRot;
	float      fWas = m_fYaw;
	m_fYaw = fYaw;
	CalcPosAndRot(vPos, rRot);
	m_fYaw = fWas;

	ObjArray<HOBJECT, 100> aObjs;
	if (g_pLTServer->FindWorldModelObjectIntersections(m_hObject, vPos, rRot, aObjs) != LT_OK)
		return LTNULL;
	for (uint32 i = 0; i < aObjs.NumObjects(); i++)
	{
		HOBJECT hObj = aObjs.GetObject(i);
		if (!hObj || !IsCharacter(hObj) || ((CCharacter*)g_pLTServer->HandleToObject(hObj))->IsDead())
			continue;
		// (guards go through doors as they open; a ghost of a player always)
		if (IsPlayer(hObj) ? !(g_pLTServer->GetObjectFlags(hObj) & FLAG_SOLID) : fabs(fSpin) < 2.5f && !(g_pLTServer->GetObjectFlags(hObj) & FLAG_SOLID))
			continue;
		// (only one it moves towards: it goes away from who kicks it)
		LTVector v, r;
		g_pLTServer->GetObjectPos(hObj, &v);
		v -= P5Hinge();
		g_pLTServer->GetObjectPos(m_hObject, &r);	// (as it is now: it may be past him in one step)
		r -= P5Hinge();
		if ((r.z * v.x - r.x * v.z) * fSpin > 0.0f)
			return hObj;
	}
	return LTNULL;
}

void RotatingDoor::P5Swing()
{
	float fTime = g_pLTServer->GetFrameTime(), a = P5Angle(), fNow = g_pLTServer->GetTime();
	float fMost = (float)fabs(m_vOpenAngles.y - m_vClosedAngles.y), fSide = m_vOpenDir.y > 0.0f ? 1.0f : -1.0f;
	float fFree = s_Swing.GetFloat();

	if (fTime <= 0.0f)
		return;
	if (fTime > 0.1f)
		fTime = 0.1f;
	if (fFree < 0.1f)
		fFree = 0.1f;
	if (m_bP5Held && fNow > m_fP5Till)
		m_bP5Held = LTFALSE;			// (she is gone)

	if (m_bP5Held)
	{
		float w = Clamp((m_fP5Want - a) * 18.0f, -c_fMost, c_fMost);
		m_fP5Spin += (w - m_fP5Spin) * (1.0f - (float)exp(-30.0f * fTime));
	}
	else
	{
		m_fP5Spin *= (float)exp(-1.0f / fFree * fTime);
		float fSlow = 0.35f / fFree * fTime;
		m_fP5Spin = fabs(m_fP5Spin) <= fSlow ? 0.0f : m_fP5Spin - (m_fP5Spin > 0.0f ? fSlow : -fSlow);
	}

	float fNew = (a + m_fP5Spin * fTime) * fSide;		// (from its frame on)
	bool  bShut = false;
	if (fNew >= fMost)
	{
		// the wall behind it
		fNew = fMost;
		if (m_fP5Spin * fSide > 2.5f)
		{
			LTVector vPos;
			g_pLTServer->GetObjectPos(m_hObject, &vPos);
			Bang(vPos, "Guns\\Snd\\impacts\\hand\\wood\\impact1.wav", 1200.0f, (int)Clamp(m_fP5Spin * fSide * 14.0f, 30.0f, 100.0f));
		}
		if (m_fP5Spin * fSide > 0.0f)
			m_fP5Spin = m_bP5Held ? 0.0f : m_fP5Spin * -0.18f;
	}
	else if (fNew <= c_fLatch && m_fP5Spin * fSide < 0.0f)
	{
		// its frame
		if (m_bP5Held ? m_fP5Want * fSide < 0.02f : m_fP5Spin * fSide > -3.2f)
			bShut = true;
		else if (fNew <= 0.0f)
		{
			fNew = 0.0f;
			m_fP5Spin *= m_bP5Held ? 0.0f : -0.3f;
		}
	}
	if (fNew < 0.0f)
		fNew = 0.0f;

	float   fYaw = bShut ? m_vClosedAngles.y : m_vClosedAngles.y + fNew * fSide;
	HOBJECT hMeets = m_fP5Spin != 0.0f ? P5Meets(fYaw, m_fP5Spin) : LTNULL;
	if (hMeets)
	{
		// (how fast it is where he stands)
		LTVector v, r;
		g_pLTServer->GetObjectPos(hMeets, &v);
		r = v - P5Hinge();
		r.y = 0.0f;
		float fSpeed = (float)fabs(m_fP5Spin) * r.Mag();
		if (fSpeed > c_fHurts && fNow > m_fP5Hit && hMeets != m_hP5By)
		{
			LTVector vDir(r.z * m_fP5Spin, 0.0f, -r.x * m_fP5Spin);
			vDir.Norm();
			// (m_hActivateObj is linked: it is LTNULL when he has gone)
			CPlayerObj* pBy = m_hP5By && m_hP5By == m_hActivateObj && IsPlayer(m_hP5By) ? (CPlayerObj*)g_pLTServer->HandleToObject(m_hP5By) : LTNULL;
			m_fP5Hit = fNow + 0.8f;
			if (pBy && IsKindOf(hMeets, "CAIHuman"))
				((CAIHuman*)g_pLTServer->HandleToObject(hMeets))->Blow(pBy, vDir, c_fP5KickDamage * 1.5f, 0.8f, LTTRUE, LTTRUE);
			else if (pBy && IsPlayer(hMeets) && g_pGameServerShell->GetGameType() != SINGLE)
			{
				DamageStruct damage;
				damage.eType = DT_MELEE;
				damage.fDamage = c_fP5KickPlayers * 0.7f;
				damage.hDamager = m_hP5By;
				damage.vDir = vDir;
				damage.DoDamage(pBy, hMeets);
			}
			Bang(v, "Guns\\Snd\\impacts\\hand\\gen\\impact1.wav", 900.0f, 100);
		}
		// (it leans on him: he gives way to it if he was hurt)
		m_fP5Spin *= m_bP5Held ? 0.0f : fSpeed > c_fHurts ? 0.3f : (float)exp(-6.0f * fTime);
		if (fabs(m_fP5Spin) > 0.3f || m_bP5Held)
			return;
		m_fP5Spin = 0.0f;
		bShut = false;
	}
	else
	{
		LTVector   vPos;
		LTRotation rRot;
		m_fYaw = fYaw;
		CalcPosAndRot(vPos, rRot);
		g_pLTServer->RotateObject(m_hObject, &rRot);
		g_pLTServer->MoveObject(m_hObject, &vPos);
		ReallySetLightAnimPos(GetRotatingLightAnimPercent());
	}

	if (bShut)
	{
		bool bHeld = m_bP5Held != LTFALSE;
		m_bP5Free = m_bP5Held = LTFALSE;
		m_fP5Spin = 0.0f;
		HSTRING hSound = m_hstrCloseSound ? m_hstrCloseSound : m_hstrOpenSound;
		LTFLOAT fTill = m_fP5Till;
		SetClosed();
		StartSound(hSound, LTFALSE);
		// (who has it by the handle has it still)
		if (bHeld)
			m_fP5Till = fTill;
	}
	else if (!m_bP5Held && m_fP5Spin == 0.0f)
	{
		m_bP5Free = LTFALSE;
		m_bAjar = fabs(P5Angle()) < fMost * 0.5f;
		SetOpen();
	}
}

// ----------------------------------------------------------------------- //
//	Who does it

LTBOOL P5Door_Kick(CPlayerObj* pPlayer, HOBJECT hObj, const LTVector& vAt, const LTVector& vDir, LTBOOL bKick)
{
	RotatingDoor* pDoor = Swings(hObj);
	LTVector vFlat(vDir.x, 0.0f, vDir.z);
	if (!pPlayer || vFlat.Mag() < 0.05f)
		return LTFALSE;
	vFlat.Norm();
	if (pDoor && pDoor->P5Push(pPlayer, vAt, vFlat, bKick))
		return LTTRUE;
	// what slides opens as if it was used: most doors of the multiplayer levels do
	if (!bKick || !hObj || !IsKindOf(hObj, "Door") || !(g_pLTServer->GetObjectUserFlags(hObj) & USRFLG_CAN_ACTIVATE) ||
		((Door*)g_pLTServer->HandleToObject(hObj))->GetState() != DOORSTATE_CLOSED)
		return LTFALSE;
	SendTriggerMsgToObject(pPlayer, hObj, LTFALSE, "ACTIVATE");
	return LTTRUE;
}

// CP_DOOR: a hand of the headset's at a door
void P5Door_Hand(CPlayerObj* pPlayer, uint8 nDo, HOBJECT hObj, const LTVector& vAt)
{
	LTVector vPos;
	if (!pPlayer || !hObj || pPlayer->IsDead())
		return;
	RotatingDoor* pDoor = Swings(hObj);
	g_pLTServer->GetObjectPos(pPlayer->m_hObject, &vPos);
	// (a NaN fails too)
	if (nDo != CPD_LET && !((vAt - vPos).Mag() < 170.0f))
		nDo = CPD_LET;
	if (nDo == CPD_LET)
	{
		if (pDoor)
			pDoor->P5Let(pPlayer);
		return;
	}
	if (nDo == CPD_WALK)
	{
		if (pDoor)
			pDoor->P5Bump(pPlayer->m_hObject);
		return;
	}
	if (pDoor && pDoor->P5Hand(pPlayer, vAt, nDo == CPD_TAKE))
		return;
	// what slides, or turns some other way, opens as if it was used
	if (nDo == CPD_TAKE && IsKindOf(hObj, "Door") && !(pDoor && pDoor->IsLocked()) && (g_pLTServer->GetObjectUserFlags(hObj) & USRFLG_CAN_ACTIVATE))
		SendTriggerMsgToObject(pPlayer, hObj, LTFALSE, "ACTIVATE");
}

#endif // NOLF_NATIVE
