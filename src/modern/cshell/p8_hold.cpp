// ----------------------------------------------------------------------- //
//
// MODULE  : p8_hold.cpp
//
// PURPOSE : Package P8 (MODERN.md), M-P8-07: taking hold of the living, in a
//           headset.
//
//           The grip of a free hand takes an enemy by the wrist, by the
//           weapon he holds or, if he does not know that she is there, by the
//           leg.  He stands still for as long as she can hold him; his arm or
//           leg goes along with the hand.  Pulled hard enough he goes down,
//           the way he is pulled, and gets up again a little later.  Who
//           knows about her tears himself loose after a moment.
//
//           M-P8-20: anywhere on him, and he goes limp at once: the ragdoll
//           that he is until he gets up (M-P5-43) hangs in the hand, as a body
//           does.  VRGrabLimp 0: only as above, by wrist, weapon or leg.
//
//           What a hand can get at, and how it pulls, is seen here; who may
//           be held, and what becomes of him, the server decides
//           (object/p8_hold.cpp).
//
//           VRGrabLive 0: only bodies are taken hold of.  VRPull: how hard he
//           must be pulled, 1 as made, 0.5 half as far and fast.
//
//           Single player and the native port only (NOLF_NATIVE).
//
// ----------------------------------------------------------------------- //

#include "stdafx.h"
#include "cshell/p8_hold.h"

#ifdef NOLF_NATIVE

#include "GameClientShell.h"
#include "CharacterFX.h"
#include "MsgIDs.h"
#include "SFXMgr.h"
#include "SFXMsgIds.h"
#include "VarTrack.h"
#include "cshell/p5_ragdoll.h"
#include "cshell/p7_rumble.h"

#include <math.h>

extern CGameClientShell* g_pGameClientShell;

namespace
{
	VarTrack	s_vtLive, s_vtPull, s_vtLimp;

	float Var(VarTrack& vt, float f) { return vt.IsInitted() ? vt.GetFloat() : f; }
	float Dot(const LTVector& a, const LTVector& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
	float Len(const LTVector& a) { return (float)sqrt(Dot(a, a)); }
	LTVector Unit(const LTVector& a, const LTVector& vElse) { float f = Len(a); return f > 0.001f ? a * (1.0f / f) : vElse; }
	// (the game's own is the other way round)
	LTVector Across(const LTVector& a, const LTVector& b) { return LTVector(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }

	// a turn, by its rows
	struct Turn3
	{
		LTVector r[3];
		void None() { r[0].Init(1, 0, 0); r[1].Init(0, 1, 0); r[2].Init(0, 0, 1); }
		LTVector Of(const LTVector& v) const { return LTVector(Dot(r[0], v), Dot(r[1], v), Dot(r[2], v)); }
		// the least one that takes the unit vector a to b
		void From(const LTVector& a, const LTVector& b)
		{
			LTVector v = Across(a, b);
			float    c = Dot(a, b);
			None();
			if (c < -0.999f)
				return;
			float k = 1.0f / (1.0f + c);
			r[0].Init(v.x * v.x * k + c, v.x * v.y * k - v.z, v.x * v.z * k + v.y);
			r[1].Init(v.x * v.y * k + v.z, v.y * v.y * k + c, v.y * v.z * k - v.x);
			r[2].Init(v.x * v.z * k - v.y, v.y * v.z * k + v.x, v.z * v.z * k + c);
		}
	};

	// M-P8-20: the rest of him, how thick
	const struct { const char *pFrom, *pTo; float fThick; } c_aRest[] =
	{
		{ "Neck_node", "Head_node", 6.5f }, { "Torso_node", "Neck_node", 10.0f }, { "Left_armu_node", "Right_armu_node", 7.5f },
		{ "Left_armu_node", "Left_arml_node", 4.5f }, { "Right_armu_node", "Right_arml_node", 4.5f },
		{ "Left_legu_node", "Left_legl_node", 6.0f }, { "Right_legu_node", "Right_legl_node", 6.0f },
	};

	const struct { const char* pName[3]; bool bLeg; } c_aLimbs[4] =
	{
		{ { "Left_armu_node", "Left_arml_node", "Left_arml_hand_node" }, false },
		{ { "Right_armu_node", "Right_arml_node", "Right_arml_hand_node" }, false },
		{ { "Left_legu_node", "Left_legl_node", "Left_legl_foot_node" }, true },
		{ { "Right_legu_node", "Right_legl_node", "Right_legl_foot_node" }, true },
	};

	struct Hold
	{
		HOBJECT    hObj;			// who, or nobody
		int        nLimb, nWhat;	// CPG_ARM and the others
		HMODELNODE hUpper, hLower;
		LTVector   vHand0, vObj0, vEnd0;	// where the hand, he, and his wrist or ankle were then
		LTVector   vWas, vVel;
		float      fSince, fTick, fHow;		// (how much of the limb's pose is the hand's)
		Turn3      Upper, Lower;
		bool       bLoose, bDied;
		bool       bLimp, bHas;			// M-P8-20: he is; and hangs in the hand
	};
	Hold	s_aHolds[2];
	bool	s_bAsk = false;			// the animation alone is asked for

	bool Node(HOBJECT hObj, const char* pName, LTVector& v, HMODELNODE* pNode = LTNULL)
	{
		HMODELNODE h;
		LTransform tr;
		if (g_pModelLT->GetNode(hObj, (char*)pName, h) != LT_OK)
			return false;
		s_bAsk = true;
		bool bOk = g_pModelLT->GetNodeTransform(hObj, h, tr, LTTRUE) == LT_OK;
		s_bAsk = false;
		v = tr.m_Pos;
		if (pNode)
			*pNode = h;
		return bOk;
	}

	CCharacterFX* Who(HOBJECT hObj)
	{
		CSpecialFXList* pList = g_pGameClientShell->GetSFXMgr()->GetFXList(SFX_CHARACTER_ID);
		for (int i = 0; pList && i < pList->GetSize(); i++)
			if ((*pList)[i] && ((CCharacterFX*)(*pList)[i])->GetServerObj() == hObj)
				return (CCharacterFX*)(*pList)[i];
		return LTNULL;
	}

	// how far v is from the line a-b
	float Off(const LTVector& v, const LTVector& a, const LTVector& b)
	{
		LTVector u = b - a, w = v - a;
		float uu = Dot(u, u), t = uu > 0.001f ? Dot(u, w) / uu : 0.0f;
		t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
		return Len(w - u * t);
	}

	// where the weapon in his right hand goes: from the hand on
	bool Weapon(HOBJECT hObj, LTVector& a, LTVector& b)
	{
		HLOCALOBJ aThings[20];
		uint32    nThings = 0, nAll = 0;
		HMODELSOCKET hSocket;
		LTransform   tr;
		if (g_pLTClient->GetAttachments(hObj, aThings, 20, &nThings, &nAll) != LT_OK || !nThings ||
			g_pModelLT->GetSocket(hObj, "RightHand", hSocket) != LT_OK ||
			g_pModelLT->GetSocketTransform(hObj, hSocket, tr, LTTRUE) != LT_OK)
			return false;
		LTVector vR, vU, vF;
		g_pLTClient->GetRotationVectors(&tr.m_Rot, &vU, &vR, &vF);
		a = tr.m_Pos;
		b = a + vF * 26.0f;
		return true;
	}

	bool Limp() { return Var(s_vtLimp, 1.0f) != 0.0f && P5Ragdoll_On(); }

	HOBJECT Nearest(const LTVector& vAt, int* pLimb, int* pWhat)
	{
		CSpecialFXList* pList = g_pGameClientShell->GetSFXMgr()->GetFXList(SFX_CHARACTER_ID);
		HOBJECT         hBest = LTNULL;
		float           fBest = 8.0f;			// 13 cm from his skin

		for (int i = 0; pList && i < pList->GetSize(); i++)
		{
			CCharacterFX* pFX = (CCharacterFX*)(*pList)[i];
			HOBJECT       hObj = pFX ? pFX->GetServerObj() : LTNULL;
			LTVector      v, a, b;
			if (!hObj || hObj == g_pLTClient->GetClientObject())
				continue;
			float fHangs;
			if (P5Ragdoll_Living(hObj, vAt, vAt, &fHangs, LTNULL))
			{
				if (Limp() && fHangs < fBest)
				{
					fBest = fHangs;
					hBest = hObj;
					*pLimb = 0;
					*pWhat = CPG_ARM;
				}
				continue;
			}
			g_pLTClient->GetObjectPos(hObj, &v);
			v -= vAt;
			if (fabs(v.y) > 80.0f || v.x * v.x + v.z * v.z > 80.0f * 80.0f)
				continue;
			for (int k = 0; k < 4; k++)
			{
				if (!Node(hObj, c_aLimbs[k].pName[1], a) || !Node(hObj, c_aLimbs[k].pName[2], b))
					continue;
				if (!c_aLimbs[k].bLeg)
					a = a + (b - a) * 0.4f;		// (the wrist, not the elbow)
				float f = Off(vAt, a, b) - (c_aLimbs[k].bLeg ? 5.0f : 4.0f);
				if (f < fBest)
				{
					fBest = f;
					hBest = hObj;
					*pLimb = k;
					*pWhat = c_aLimbs[k].bLeg ? CPG_LEG : CPG_ARM;
				}
			}
			if (Limp())
				for (int k = 0; k < (int)(sizeof(c_aRest) / sizeof(c_aRest[0])); k++)
				{
					if (!Node(hObj, c_aRest[k].pFrom, a) || !Node(hObj, c_aRest[k].pTo, b))
						continue;
					float f = Off(vAt, a, b) - c_aRest[k].fThick;
					if (f < fBest)
					{
						fBest = f;
						hBest = hObj;
						*pLimb = 0;
						*pWhat = CPG_ARM;
					}
				}
			if (Weapon(hObj, a, b))
			{
				float f = Off(vAt, a, b) - 3.0f;
				if (f < fBest)
				{
					fBest = f;
					hBest = hObj;
					*pLimb = 1;
					*pWhat = CPG_GUN;
				}
			}
		}
		return hBest;
	}

	void Tell(uint8 nDo, const Hold& h, const LTVector& vPull)
	{
		LTVector v = vPull;
		HMESSAGEWRITE hMessage = g_pLTClient->StartMessage(MID_PLAYER_CLIENTMSG);
		g_pLTClient->WriteToMessageByte(hMessage, CP_GRAB);
		g_pLTClient->WriteToMessageByte(hMessage, (uint8)(nDo | h.nWhat | (h.bLimp ? CPG_LIMP : 0)));
		g_pLTClient->WriteToMessageObject(hMessage, h.hObj);
		g_pLTClient->WriteToMessageVector(hMessage, &v);
		g_pLTClient->EndMessage(hMessage);
	}

	// The arm or the leg, so that its end is at vTo
	void Reach(Hold& h, const LTVector& vTo)
	{
		LTVector s, e, w;
		h.Upper.None();
		h.Lower.None();
		if (!Node(h.hObj, c_aLimbs[h.nLimb].pName[0], s, &h.hUpper) || !Node(h.hObj, c_aLimbs[h.nLimb].pName[1], e, &h.hLower) ||
			!Node(h.hObj, c_aLimbs[h.nLimb].pName[2], w))
			return;

		LTVector vEnd = w + (vTo - w) * h.fHow, vWay = vEnd - s;
		float    a = Len(e - s), b = Len(w - e), d = Len(vWay);
		if (a < 1.0f || b < 1.0f || d < 1.0f)
			return;
		vWay *= 1.0f / d;
		float fMost = (a + b) * 0.985f, fLeast = (float)fabs(a - b) + (a + b) * 0.15f;
		d = d > fMost ? fMost : d < fLeast ? fLeast : d;

		// it bends to the side it bends to already
		LTVector vPole = e - s;
		vPole -= vWay * Dot(vPole, vWay);
		if (Len(vPole) < 1.0f)
		{
			LTRotation rRot;
			LTVector   vR, vU, vF;
			g_pLTClient->GetObjectRotation(h.hObj, &rRot);
			g_pLTClient->GetRotationVectors(&rRot, &vU, &vR, &vF);
			vPole = c_aLimbs[h.nLimb].bLeg ? vF : vU * -1.0f;
			vPole -= vWay * Dot(vPole, vWay);
		}
		vPole = Unit(vPole, LTVector(0.0f, -1.0f, 0.0f));
		float x = (a * a - b * b + d * d) / (2.0f * d), y = a * a - x * x;
		LTVector vJoint = s + vWay * x + vPole * (y > 0.0f ? (float)sqrt(y) : 0.0f);
		h.Upper.From((e - s) * (1.0f / a), Unit(vJoint - s, vWay));
		h.Lower.From(h.Upper.Of((w - e) * (1.0f / b)), Unit(s + vWay * d - vJoint, vWay));
	}
}

void P8Hold_Init()
{
	s_vtLive.Init(g_pLTClient, "VRGrabLive", LTNULL, 1.0f);
	s_vtLimp.Init(g_pLTClient, "VRGrabLimp", LTNULL, 1.0f);
	s_vtPull.Init(g_pLTClient, "VRPull", LTNULL, 1.0f);
}

bool P8Hold_Near(const LTVector& vAt)
{
	int nLimb, nWhat;
	return Var(s_vtLive, 1.0f) != 0.0f && Nearest(vAt, &nLimb, &nWhat) != LTNULL;
}

bool P8Hold_Take(int nHand, const LTVector& vAt)
{
	Hold& h = s_aHolds[nHand & 1];
	const Hold& o = s_aHolds[!(nHand & 1)];
	int nLimb = 0, nWhat = 0;

	h.hObj = LTNULL;
	h.bDied = false;
	if (Var(s_vtLive, 1.0f) == 0.0f)
		return false;
	HOBJECT hObj = Nearest(vAt, &nLimb, &nWhat);
	h.bLimp = Limp();
	h.bHas = false;
	if (!hObj || (o.hObj == hObj && (h.bLimp ? !o.bLimp : o.nLimb == nLimb)))
		return false;
	h.nLimb = nLimb;
	h.nWhat = nWhat;
	if (!Node(hObj, c_aLimbs[nLimb].pName[2], h.vEnd0))
		return false;
	h.hObj = hObj;
	g_pLTClient->GetObjectPos(hObj, &h.vObj0);
	h.vHand0 = h.vWas = vAt;
	h.vVel.Init();
	h.fSince = h.fTick = h.fHow = 0.0f;
	h.bLoose = false;
	h.hUpper = h.hLower = INVALID_MODEL_NODE;
	h.Upper.None();
	h.Lower.None();
	Tell(CPG_TAKE, h, LTVector(0.0f, 0.0f, 0.0f));
	return true;
}

bool P8Hold_Pull(int nHand, const LTVector& vAt, float fScale, float fTime)
{
	Hold& h = s_aHolds[nHand & 1];

	if (!h.hObj)
		return false;
	if (h.bLoose || !Who(h.hObj))
	{
		h.bDied = !h.bLoose;
		h.hObj = LTNULL;
		return false;
	}

	if (h.bLimp)
	{
		// (he is one as soon as the server says so)
		h.fSince += fTime;
		if (!h.bHas)
		{
			h.bHas = P5Ragdoll_Seize(nHand, h.hObj, vAt);
			if (h.bHas)
				P7Rumble_Hand(nHand, 0.6f, 50);
			else if (h.fSince > 0.8f)
			{
				P8Hold_Let(nHand);
				return false;
			}
			return true;
		}
		if (P5Ragdoll_Pull(nHand, vAt))
			return true;
		P8Hold_Let(nHand);				// (slipped out of it; or he died, and his body is there in a moment)
		h.bDied = true;
		return false;
	}

	LTVector vObj, vPull, vHis;
	g_pLTClient->GetObjectPos(h.hObj, &vObj);
	LTVector vMoved = vObj - h.vObj0;
	vPull = (vAt - h.vHand0) - vMoved;
	if (fTime > 0.0f)
	{
		// (as the world sees it: walking away pulls too)
		float f = 1.0f - (float)exp(-30.0f * fTime);
		h.vVel += ((vAt - h.vWas) * (1.0f / fTime) - h.vVel) * f;
	}
	h.vWas = vAt;
	h.fSince += fTime;
	h.fHow += fTime * 9.0f;
	if (h.fHow > 1.0f)
		h.fHow = 1.0f;
	Reach(h, h.vEnd0 + vMoved + vPull);

	// Pulled: towards her, aside or down, not pushed; metres, and metres a second
	float    fPull = Len(vPull), fFar = fPull / fScale, fNeeds = Var(s_vtPull, 1.0f);
	LTVector vWay = Unit(vPull, LTVector(0.0f, 0.0f, 0.0f));
	float    fSpeed = Dot(h.vVel, vWay) / fScale;
	LTVector vHer, vFlat(vWay.x, 0.0f, vWay.z);
	g_pLTClient->GetObjectPos(g_pLTClient->GetClientObject(), &vHer);
	vHer -= vObj;
	vHer.y = 0.0f;
	bool bAway = Dot(Unit(vFlat, vWay), Unit(vHer, vWay)) > -0.35f || (h.nWhat == CPG_LEG ? vWay.y > 0.6f : vWay.y < -0.6f);
	float fFrom = h.nWhat == CPG_LEG ? 0.16f : 0.20f, fQuick = h.nWhat == CPG_LEG ? 0.5f : 0.9f;
	if (bAway && fFar > fFrom * fNeeds && fSpeed > fQuick * fNeeds)
	{
		// (how hard, 0 to 1: the server knows how firmly he stands)
		float f = (fSpeed / (fNeeds > 0.1f ? fNeeds : 0.1f) - fQuick) / 1.8f;
		f = f < 0.02f ? 0.02f : f > 1.0f ? 1.0f : f;
		if (h.fTick <= 0.0f)
		{
			Tell(CPG_PULL, h, vWay * f);
			P7Rumble_Hand(nHand, 0.5f + 0.5f * f, 60);
			h.fTick = 0.12f;
		}
	}
	else if (h.fTick <= 0.0f && fFar > 0.05f)
	{
		// he holds against it
		P7Rumble_Hand(nHand, 0.08f + 0.5f * (fFar > 0.5f ? 0.5f : fFar), 30);
		h.fTick = 0.09f;
	}
	h.fTick -= fTime;

	// no arm is that long
	if (fFar > 0.85f)
	{
		P8Hold_Let(nHand);
		return false;
	}
	return true;
}

void P8Hold_Let(int nHand, const LTVector* pVel)
{
	Hold& h = s_aHolds[nHand & 1];
	if (h.hObj && h.bHas)
		P5Ragdoll_Let(nHand, pVel ? *pVel : LTVector(0.0f, 0.0f, 0.0f));
	h.bHas = false;
	if (h.hObj && !h.bLoose && Who(h.hObj))
		Tell(CPG_LET, h, LTVector(0.0f, 0.0f, 0.0f));
	h.hObj = LTNULL;
	h.bDied = false;
}

bool P8Hold_Died(int nHand) { return s_aHolds[nHand & 1].bDied; }

int P8Hold_Limb(int nHand) { return s_aHolds[nHand & 1].bLimp ? -1 : s_aHolds[nHand & 1].nLimb; }

void P8Hold_Loose(HOBJECT hObj)
{
	for (int i = 0; i < 2; i++)
		if (hObj && s_aHolds[i].hObj == hObj)
			s_aHolds[i].bLoose = true;
}

bool P8Hold_Has(HOBJECT hObj) { return hObj && (s_aHolds[0].hObj == hObj || s_aHolds[1].hObj == hObj); }

// (it comes with what was done to its parents already)
void P8Hold_Node(HOBJECT hObj, HMODELNODE hNode, LTMatrix* pMat)
{
	if (s_bAsk || !pMat || !hObj)
		return;
	for (int i = 0; i < 2; i++)
	{
		const Hold& h = s_aHolds[i];
		if (h.hObj != hObj || (hNode != h.hUpper && hNode != h.hLower))
			continue;
		const Turn3& t = hNode == h.hUpper ? h.Upper : h.Lower;
		for (int c = 0; c < 3; c++)
		{
			LTVector v = t.Of(LTVector(pMat->m[0][c], pMat->m[1][c], pMat->m[2][c]));
			pMat->m[0][c] = v.x;
			pMat->m[1][c] = v.y;
			pMat->m[2][c] = v.z;
		}
	}
}

#endif // NOLF_NATIVE
