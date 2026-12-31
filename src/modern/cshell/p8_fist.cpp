// ----------------------------------------------------------------------- //
//
// MODULE  : p8_fist.cpp
//
// PURPOSE : Package P8 (MODERN.md), M-P8-04: fists in a headset, and hands
//           that take hold of bodies.
//
//           A hand that is swung at somebody hits him where it meets him, as
//           hard as it was swung: his head or chest gives, a good one makes
//           him stumble, a hard one after that sends him down.  A weapon does
//           the same, harder, with its barrel or its butt.  What it does to
//           him is the kick's (object/p5_kick.cpp).  Windows and crates break.
//
//           The grip of a free hand takes hold of a body near it, where it is
//           (p5_ragdoll.cpp): it is dragged, lifted with some trouble, and
//           thrown.  Or of somebody who lives: p8_hold.cpp.
//
//           VRPunch: how hard, 0 for not at all.  VRPunchSpeed: metres a
//           second from which on it is a punch.  VRGrab 0: hands stay empty.
//
//           Single player and the native port only (NOLF_NATIVE).
//
// ----------------------------------------------------------------------- //

#include "stdafx.h"
#include "cshell/p8_fist.h"

#ifdef NOLF_NATIVE

#include "GameClientShell.h"
#include "CharacterFX.h"
#include "CommonUtilities.h"
#include "ModelButeMgr.h"
#include "MsgIDs.h"
#include "SFXMgr.h"
#include "SFXMsgIds.h"
#include "VarTrack.h"
#include "cshell/p5_ragdoll.h"
#include "cshell/p7_rumble.h"
#include "cshell/p8_hold.h"
#include "cshell/p8_door.h"

#include <math.h>

extern CGameClientShell* g_pGameClientShell;

namespace
{
	VarTrack	s_vtPunch, s_vtSpeed, s_vtGrab;

	struct State
	{
		float fWait;			// until it can hit again
		bool  bOut;				// it was drawn back, or slowed down, since it last did
		LTVector vWay;			// ..and which way it went then
		bool  bSqueezed, bHolds, bNear;
		bool  bLives;			// ..and he whom it holds
		bool  bDoor;			// M-P5-42: it is a door
		float fAfter;			// he died in that hand: until when his body is taken
	};
	State	s_aHands[2];
	bool	s_bQuick;

	// The parts of him that a fist meets: between two nodes, how thick, and
	// which gives
	const struct { const char *pFrom, *pTo, *pGives; float fThick; bool bHead; } c_aParts[] =
	{
		{ "Neck_node", "Head_node", "Head_node", 7.5f, true },
		{ "Torso_node", "Neck_node", "Torso_u_node", 10.5f, false },
		{ "Left_armu_node", "Right_armu_node", "Torso_u_node", 7.5f, false },
		{ "Left_armu_node", "Left_arml_node", "Left_armu_node", 5.0f, false },
		{ "Left_arml_node", "Left_arml_hand_node", "Left_arml_node", 5.0f, false },
		{ "Right_armu_node", "Right_arml_node", "Right_armu_node", 5.0f, false },
		{ "Right_arml_node", "Right_arml_hand_node", "Right_arml_node", 5.0f, false },
		{ "Left_legu_node", "Left_legl_node", "Torso_node", 6.0f, false },
		{ "Right_legu_node", "Right_legl_node", "Torso_node", 6.0f, false },
		{ "Left_legl_node", "Left_legl_foot_node", "Torso_node", 4.5f, false },
		{ "Right_legl_node", "Right_legl_foot_node", "Torso_node", 4.5f, false },
	};

	bool Node(HOBJECT hObj, const char* pName, LTVector& v)
	{
		HMODELNODE h;
		LTransform tr;
		if (g_pModelLT->GetNode(hObj, (char*)pName, h) != LT_OK || g_pModelLT->GetNodeTransform(hObj, h, tr, LTTRUE) != LT_OK)
			return false;
		v = tr.m_Pos;
		return true;
	}

	float Var(VarTrack& vt, float f) { return vt.IsInitted() ? vt.GetFloat() : f; }

	void Drop(int nHand, const LTVector& vVel)
	{
		if (s_aHands[nHand].bDoor)
			P8Door_Let(nHand);
		else if (s_aHands[nHand].bLives)
			P8Hold_Let(nHand, &vVel);
		else
			P5Ragdoll_Let(nHand, vVel);
	}

	// Whom a fist meets on its way from vFrom to vTo; and which part, and where
	CCharacterFX* Meets(const LTVector& vFrom, const LTVector& vTo, int* pPart, LTVector* pAt, float fThick = 3.5f, int* pWhere = LTNULL)
	{
		CSpecialFXList* pList = g_pGameClientShell->GetSFXMgr()->GetFXList(SFX_CHARACTER_ID);
		CCharacterFX*   pBest = LTNULL;
		float           fBest = fThick;		// (a fist is that thick)

		for (int i = 0; pList && i < pList->GetSize(); i++)
		{
			CCharacterFX* pFX = (CCharacterFX*)(*pList)[i];
			HOBJECT hObj = pFX ? pFX->GetServerObj() : LTNULL;
			LTVector v;
			if (!hObj || hObj == g_pLTClient->GetClientObject())
				continue;
			float    fHangs;
			LTVector vHangs;
			int      nHangs = P8W_NONE;
			if (P5Ragdoll_Living(hObj, vFrom, vTo, &fHangs, &vHangs, &nHangs))
			{
				if (fHangs < fBest)
				{
					fBest = fHangs;
					pBest = pFX;
					*pPart = nHangs == P8W_HEAD || nHangs == P8W_THROAT ? 0 : 1;
					*pAt = vHangs;
					if (pWhere)
						*pWhere = nHangs;
				}
				continue;
			}
			g_pLTClient->GetObjectPos(hObj, &v);
			v -= vTo;
			if (fabs(v.y) > 80.0f || v.x * v.x + v.z * v.z > 70.0f * 70.0f)
				continue;
			for (int k = 0; k < (int)(sizeof(c_aParts) / sizeof(c_aParts[0])); k++)
			{
				LTVector a, b;
				if (!Node(hObj, c_aParts[k].pFrom, a) || !Node(hObj, c_aParts[k].pTo, b))
					continue;
				b -= a;
				if (c_aParts[k].bHead)
					b *= 1.35f;				// (the head's joint is at the jaw)
				for (int s = 0; s <= 4; s++)
				{
					LTVector p = vFrom + (vTo - vFrom) * (s * 0.25f), w = p - a;
					float bb = b.Dot(b), t = bb > 0.001f ? w.Dot(b) / bb : 0.0f;
					t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
					float f = (w - b * t).Mag() - c_aParts[k].fThick;
					if (f < fBest)
					{
						fBest = f;
						pBest = pFX;
						*pPart = k;
						*pAt = a + b * t;
						if (pWhere)
							*pWhere = k == 0 ? (t < 0.55f ? P8W_THROAT : P8W_HEAD) : k == 1 ? (t > 0.95f ? P8W_THROAT : t > 0.5f ? P8W_CHEST : P8W_BELLY) :
								k == 2 ? P8W_CHEST : k < 7 ? P8W_ARM : P8W_LEG;
					}
				}
			}
		}
		return pBest;
	}

	void Tell(const LTVector& vAt, const LTVector& vDir, float fHow, bool bGun, bool bHead)
	{
		P8Fist_Tell(vAt, vDir, fHow, (bGun ? P8F_GUN : 0) | (bHead ? P8F_HEAD : 0));
	}
	void Sends(const LTVector& vAt, const LTVector& vDir, float fHow, int nFlags)
	{
		LTVector v = vAt, vHow = vDir * (fHow < 0.02f ? 0.02f : fHow);
		HMESSAGEWRITE hMessage = g_pLTClient->StartMessage(MID_PLAYER_CLIENTMSG);
		g_pLTClient->WriteToMessageByte(hMessage, CP_PUNCH);
		g_pLTClient->WriteToMessageVector(hMessage, &v);
		g_pLTClient->WriteToMessageVector(hMessage, &vHow);
		g_pLTClient->WriteToMessageByte(hMessage, (uint8)nFlags);
		g_pLTClient->EndMessage(hMessage);
	}

	// one point of what is swung; true: it hit something
	bool Strike(int nHand, const LTVector& vAt, const LTVector& vVel, bool bGun, bool bBusy, float fScale, float fTime)
	{
		float fSpeed = vVel.Mag() / fScale, fFrom = Var(s_vtSpeed, 1.6f) * (bGun ? 1.3f : 1.0f);
		if (fSpeed < fFrom || fSpeed > 25.0f)
			return false;

		float    fHow = (fSpeed - fFrom) / (bGun ? 6.0f : 3.6f) * Var(s_vtPunch, 1.0f);
		LTVector vDir = vVel * (1.0f / (fSpeed * fScale)), vFrom = vAt - vVel * (fTime < 0.05f ? fTime : 0.05f), vHit;
		int      nPart = 0;
		fHow = fHow < 0.0f ? 0.0f : fHow > 1.0f ? 1.0f : fHow;

		CCharacterFX* pFX = Meets(vFrom, vAt, &nPart, &vHit, bGun ? 3.5f : 5.0f);
		P5Pin         pin;
		LTVector      vPin;
		// (a fist that is drawn back out of him strikes nobody)
		if (pFX && (vHit - vFrom).Dot(vDir) < 0.0f)
			return false;
		if (pFX)
		{
			P5Ragdoll_PunchHim(pFX->GetServerObj(), vHit, vDir, fHow);
			P5Body_Struck(pFX->GetServerObj(), LTNULL, vAt, vDir, fHow, bGun, c_aParts[nPart].bHead, true);
			Tell(vHit, vDir, fHow, bGun, c_aParts[nPart].bHead);
			// he gives where he was hit
			ModelNode eNode = g_pModelButeMgr->GetSkeletonNode(pFX->GetModelSkeleton(), c_aParts[nPart].pGives);
			if (eNode != eModelNodeInvalid)
				pFX->P8Recoil(eNode, vDir * (5.0f + 5.0f * fHow));
		}
		else if (P5Ragdoll_Pin(vFrom, vAt, 5.0f, LTNULL, &pin, &vPin))
		{
			if ((vPin - vFrom).Dot(vDir) < 0.0f)
				return false;
			P5Ragdoll_Punch(vFrom, vAt, vDir, fHow);
			P5Body_Struck(LTNULL, &pin, vAt, vDir, fHow, bGun, pin.nPart == 0, true);
		}
		else if (bBusy)
			return false;
		else
		{
			// a window, a wall: for a fist that is meant
			ClientIntersectQuery query;
			ClientIntersectInfo  info;
			if (fSpeed < fFrom * (bGun ? 2.2f : 1.4f))		// (a barrel is quick when one only looks about)
				return false;
			query.m_From  = vFrom;
			query.m_To    = vAt + vDir * 3.0f;
			query.m_Flags = INTERSECT_OBJECTS | IGNORE_NONSOLID;
			if (!g_pLTClient->IntersectSegment(&query, &info) || g_pLTClient->GetObjectType(info.m_hObject) == OT_MODEL && info.m_hObject == g_pLTClient->GetClientObject())
				return false;
			Tell(info.m_Point, vDir, fHow, bGun, false);
		}
		P7Rumble_Hand(nHand, 0.45f + 0.55f * fHow, 45 + (int)(50 * fHow));
		return true;
	}
}

void P8Fist_Tell(const LTVector& vAt, const LTVector& vDir, float fHow, int nFlags) { Sends(vAt, vDir, fHow, nFlags); }

bool P8Fist_Meets(const LTVector& vFrom, const LTVector& vTo, float fThick, P8Met* pMet)
{
	int           nPart = 0;
	pMet->nWhere = P8W_NONE;
	CCharacterFX* pFX = Meets(vFrom, vTo, &nPart, &pMet->vAt, fThick, &pMet->nWhere);
	pMet->hObj = pFX ? pFX->GetServerObj() : LTNULL;
	pMet->nPart = nPart;
	pMet->bHead = c_aParts[nPart].bHead;
	pMet->pNode = c_aParts[nPart].pFrom;
	return pFX != LTNULL;
}

// M-P8-26: how near two ways come to each other, and where on the second
static float Between(const LTVector& p, const LTVector& q, const LTVector& a, const LTVector& b, LTVector* pAt)
{
	float fBest = 1.0e9f;
	LTVector u = b - a;
	float    uu = u.Dot(u);
	for (int i = 0; i <= 8; i++)
	{
		LTVector v = p + (q - p) * (i * 0.125f);
		float    t = uu > 0.001f ? (v - a).Dot(u) / uu : 0.0f;
		t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
		LTVector w = a + u * t;
		float    f = (v - w).Mag();
		if (f < fBest)
		{
			fBest = f;
			*pAt = w;
		}
	}
	return fBest;
}

bool P8Fist_Throat(const LTVector& vFrom, const LTVector& vTo, float fThick, P8Met* pMet)
{
	CSpecialFXList* pList = g_pGameClientShell->GetSFXMgr()->GetFXList(SFX_CHARACTER_ID);
	float           fBest = 4.4f + fThick;		// (a neck is that thick)
	pMet->hObj = LTNULL;
	for (int i = 0; pList && i < pList->GetSize(); i++)
	{
		HOBJECT  hObj = (*pList)[i] ? (*pList)[i]->GetServerObj() : LTNULL;
		LTVector a, b, v, vAt;
		if (!hObj || hObj == g_pLTClient->GetClientObject())
			continue;
		g_pLTClient->GetObjectPos(hObj, &v);
		v -= vTo;
		if (v.x * v.x + v.z * v.z > 150.0f * 150.0f)
			continue;
		if (!P5Ragdoll_Throat(hObj, &a, &b))
		{
			if (!Node(hObj, "Neck_node", a) || !Node(hObj, "Head_node", b))
				continue;
			b = a + (b - a) * 0.9f;
		}
		float f = Between(vFrom, vTo, a, b, &vAt);
		if (f < fBest)
		{
			fBest = f;
			pMet->hObj = hObj;
			pMet->vAt = vAt;
		}
	}
	pMet->nPart = 0;
	pMet->bHead = false;
	pMet->pNode = c_aParts[0].pFrom;
	pMet->nWhere = P8W_THROAT;
	return pMet->hObj != LTNULL;
}

void P8Fist_Cut(const P8Met& met, const LTVector& vDir, float fHow, int nFlags)
{
	Sends(met.vAt, vDir, fHow, nFlags | (met.bHead && met.nWhere != P8W_THROAT ? P8F_HEAD : 0) | met.nWhere * P8F_WHERE);
	CSpecialFXList* pList = g_pGameClientShell->GetSFXMgr()->GetFXList(SFX_CHARACTER_ID);
	for (int i = 0; pList && i < pList->GetSize(); i++)
	{
		CCharacterFX* pFX = (CCharacterFX*)(*pList)[i];
		if (!pFX || pFX->GetServerObj() != met.hObj)
			continue;
		ModelNode eNode = g_pModelButeMgr->GetSkeletonNode(pFX->GetModelSkeleton(), c_aParts[met.nPart].pGives);
		if (eNode != eModelNodeInvalid)
			pFX->P8Recoil(eNode, vDir * (3.0f + 4.0f * fHow));
	}
}

void P8Fist_Init()
{
	s_vtPunch.Init(g_pLTClient, "VRPunch", LTNULL, 1.0f);
	s_vtSpeed.Init(g_pLTClient, "VRPunchSpeed", LTNULL, 1.6f);
	P8Hold_Init();
	s_vtGrab.Init(g_pLTClient, "VRGrab", LTNULL, 1.0f);
}

bool P8Fist_Holds(int nHand) { return s_aHands[nHand & 1].bHolds; }

bool P8Fist_Near(const LTVector& vAt)
{
	return Var(s_vtGrab, 1.0f) != 0.0f && (P5Ragdoll_Near(vAt) || (g_pGameClientShell->GetGameType() == SINGLE && P8Hold_Near(vAt)) || P8Door_Near(vAt));
}

bool P8Fist_Take(int nHand, const LTVector& vAt)
{
	State& s = s_aHands[nHand & 1];
	if (s.bHolds || Var(s_vtGrab, 1.0f) == 0.0f)
		return false;
	s.bLives = s.bDoor = false;
	// (M-P5-46: bodies are each player's own in a multiplayer game: nobody else sees it)
	bool bAlone = g_pGameClientShell->GetGameType() == SINGLE;
	if (!P5Ragdoll_Grab(nHand & 1, vAt))
	{
		if (bAlone && !s_bQuick && P8Hold_Take(nHand & 1, vAt))
			s.bLives = true;
		else if (P8Door_Take(nHand & 1, vAt))
			s.bDoor = true;
		else
			return false;
	}
	s.bHolds = s.bSqueezed = true;
	P7Rumble_Hand(nHand, 0.7f, 45);
	return true;
}

void P8Fist_Update(const P8Fist* pHands, float fScale, float fTime)
{
	const bool bAlone = g_pGameClientShell->GetGameType() == SINGLE;
	for (int i = 0; i < 2; i++)
	{
		const P8Fist& h = pHands[i];
		State&        s = s_aHands[i];

		if (!h.bKnown)
		{
			if (s.bHolds)
				Drop(i, LTVector(0.0f, 0.0f, 0.0f));
			s.bHolds = s.bSqueezed = false;
			continue;
		}

		// taking hold, and letting go
		bool bWas = s.bSqueezed;
		s.bSqueezed = h.fGrip > (s.bSqueezed ? 0.3f : 0.55f);
		if (s.bHolds)
		{
			if (!s.bSqueezed)
			{
				Drop(i, h.vVel);
				s.bHolds = false;
				s.fWait = 0.3f;
			}
			else if (s.bDoor ? !P8Door_Pull(i, h.vAt, fScale, fTime) : s.bLives ? !P8Hold_Pull(i, h.vAt, fScale, fTime) : !P5Ragdoll_Pull(i, h.vAt))
			{
				s.bHolds = false;
				s.fWait = 0.3f;
				s.fAfter = s.bLives && P8Hold_Died(i) ? 1.0f : 0.0f;
				P7Rumble_Hand(i, 0.3f, 25);
			}
			continue;
		}
		if (s.fAfter > 0.0f)
		{
			s.fAfter = s.bSqueezed ? s.fAfter - fTime : 0.0f;
			if (s.fAfter > 0.0f && P5Ragdoll_Keep(i, h.vAt, P8Hold_Limb(i)))
			{
				s.bHolds = true;
				s.bLives = false;
				s.fAfter = 0.0f;
				continue;
			}
		}
		bool bNear = h.bTakes && !s.bSqueezed && P8Fist_Near(h.vAt);
		if (bNear && !s.bNear)
			P7Rumble_Hand(i, 0.15f, 15);
		if (s.bNear != bNear && !s.bSqueezed)
			s.bNear = bNear;
		// (M-P8-20: a fist that is closed on its way to him strikes)
		s_bQuick = h.vVel.Mag() > 1.5f * fScale;
		const bool bTook = h.bTakes && s.bSqueezed && !bWas && P8Fist_Take(i, h.vAt);
		s_bQuick = false;
		if (bTook)
			continue;

		// striking
		s.fWait -= fTime;
		float fSpeed = h.vVel.Mag() / fScale;
		if (fSpeed < Var(s_vtSpeed, 1.6f) * 0.7f && (!h.bGun || h.vTurn.Mag() < 4.0f))
			s.bOut = true;
		if (h.vVel.Dot(s.vWay) < 0.0f)		// (one after the other: it need not rest between)
			s.bOut = true;
		if (!h.bStrikes || s.fWait > 0.0f || !s.bOut || Var(s_vtPunch, 1.0f) <= 0.0f || fTime <= 0.0f)
			continue;
		bool bHit = Strike(i, h.vAt, h.vVel, h.bGun, h.bBusy, fScale, fTime);
		if (h.bGun && !bHit)
		{
			const LTVector aAt[3] = { h.vFront, (h.vFront + h.vAt) * 0.5f, h.vBack };
			for (int k = 0; k < 3 && !bHit; k++)
			{
				LTVector r = aAt[k] - h.vAt, w = h.vTurn;
				bHit = Strike(i, aAt[k], h.vVel + LTVector(w.y * r.z - w.z * r.y, w.z * r.x - w.x * r.z, w.x * r.y - w.y * r.x), true, h.bBusy, fScale, fTime);
			}
		}
		if (bHit)
		{
			s.bOut = false;
			s.vWay = h.vVel;
			s.fWait = 0.13f;
		}
	}
}

void P8Fist_Reset()
{
	for (int i = 0; i < 2; i++)
	{
		if (s_aHands[i].bHolds)
			Drop(i, LTVector(0.0f, 0.0f, 0.0f));
		s_aHands[i].fAfter = 0.0f;
		s_aHands[i].bHolds = s_aHands[i].bSqueezed = s_aHands[i].bNear = s_aHands[i].bOut = false;
		s_aHands[i].fWait = 0.3f;
	}
}

#endif // NOLF_NATIVE
