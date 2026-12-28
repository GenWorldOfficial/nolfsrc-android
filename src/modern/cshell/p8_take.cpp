// ----------------------------------------------------------------------- //
//
// MODULE  : p8_take.cpp
//
// PURPOSE : Package P8 (MODERN.md), M-P8-12: in a headset the use button (X)
//           goes by the left hand and not by the eyes.  Intelligence, weapons,
//           ammunition and what else lies about need only be pointed at
//           roughly, from up to three metres; kept down, the button takes one
//           after the other.  Doors, switches and people must be pointed at
//           squarely.  Where the hand points at nothing, what she looks at is
//           used, as ever.
//
//           Native port only (NOLF_NATIVE).
//
// ----------------------------------------------------------------------- //

#include "stdafx.h"
#include "cshell/p8_take.h"

#ifdef NOLF_NATIVE

#include "GameClientShell.h"
#include "CommandIDs.h"
#include "CommonUtilities.h"
#include "MsgIDs.h"
#include "VarTrack.h"
#include "cshell/p7_rumble.h"
#include "cshell/p8_vr.h"

#include <math.h>

namespace
{
	VarTrack	s_vtReach;					// metres; 0: X goes by the eyes alone

	const float	c_fMetre = 59.0f;
	const float	c_fNear = 12.0f;			// so far off the line a thing may be (20 cm)
	const float	c_fWide = 0.21f;			// ..or so much of its distance (12 degrees)

	bool		s_bOn;
	int			s_nHand;					// which one: 0 the left
	LTVector	s_vHand, s_vDir;
	HLOCALOBJ	s_hAt, s_hTook;				// what it points at; what was taken last
	float		s_fTook;					// when

	float Reach() { return (s_vtReach.IsInitted() ? s_vtReach.GetFloat() : 3.0f) * c_fMetre; }

	LTBOOL FilterFn(HOBJECT hObj, void* pUserData)
	{
		uint32 dwUser = 0;
		if (hObj == g_pLTClient->GetClientObject() || hObj == g_pGameClientShell->GetMoveMgr()->GetObject())
			return LTFALSE;
		// (nobody stands in the way of what lies behind him)
		if (!pUserData && g_pLTClient->GetObjectUserFlags(hObj, &dwUser) == LT_OK && (dwUser & USRFLG_CHARACTER))
			return LTFALSE;
		return LTTRUE;
	}

	bool Ray(const LTVector& vFrom, const LTVector& vTo, IntersectInfo& i, bool bPeople)
	{
		IntersectQuery q;
		q.m_From = vFrom;
		q.m_To = vTo;
		q.m_Flags = INTERSECT_HPOLY | INTERSECT_OBJECTS | IGNORE_NONSOLID;
		q.m_FilterFn = FilterFn;
		q.m_pUserData = bPeople ? (void*)1 : LTNULL;
		return g_pLTClient->IntersectSegment(&q, &i) != LTFALSE;
	}

	bool Clear(const LTVector& vFrom, const LTVector& vTo, HLOCALOBJ hObj)
	{
		IntersectInfo i;
		if (!Ray(vFrom, vTo, i, false) || i.m_hObject == hObj)
			return true;
		// (papers lie in the table a little)
		return (i.m_Point - vTo).Mag() < 8.0f;
	}

	// Something small that can be taken: not a door, not a person
	bool Takes(HLOCALOBJ hObj)
	{
		uint32 dwFlags = 0, dwUser = 0;
		if (g_pLTClient->GetObjectType(hObj) != OT_MODEL)
			return false;
		dwFlags = g_pLTClient->GetObjectFlags(hObj);
		if (!(dwFlags & FLAG_VISIBLE))
			return false;
		g_pLTClient->GetObjectUserFlags(hObj, &dwUser);
		if (dwUser & USRFLG_CHARACTER)
			return false;
		// (of what is used only intelligence glows: doorknobs do not)
		const uint32 dwIntel = USRFLG_CAN_ACTIVATE | USRFLG_GLOW;
		return (dwUser & USRFLG_PICKUP) || (dwUser & dwIntel) == dwIntel;
	}

	HLOCALOBJ Find(LTVector& vAt)
	{
		HLOCALOBJ aObjs[128], hBest = LTNULL;
		uint32    nObjs = 0, nAll = 0;
		LTVector  vCam, vMid = s_vHand;
		float     fReach = Reach(), fBest = 1.0f;
		if (g_pLTClient->FindObjectsInSphere(&vMid, fReach, aObjs, 128, &nObjs, &nAll) != LT_OK)
			return LTNULL;
		g_pLTClient->GetObjectPos(g_pGameClientShell->GetCamera(), &vCam);
		for (uint32 n = 0; n < nObjs; n++)
		{
			LTVector v;
			g_pLTClient->GetObjectPos(aObjs[n], &v);
			LTVector d = v - s_vHand;
			float    fAlong = d.Dot(s_vDir), fFar = d.Mag();
			if (fFar > fReach || fAlong < -c_fNear)
				continue;
			float fOff = (d - s_vDir * (fAlong > 0.0f ? fAlong : 0.0f)).Mag();
			float fMay = fFar * c_fWide > c_fNear ? fFar * c_fWide : c_fNear;
			// (what it points at already stays it, a little)
			float f = fOff / fMay * (aObjs[n] == s_hAt ? 0.8f : 1.0f);
			if (f >= fBest || !Takes(aObjs[n]))
				continue;
			if (!Clear(vCam, v, aObjs[n]) && !(Clear(vCam, s_vHand, LTNULL) && Clear(s_vHand, v, aObjs[n])))
				continue;
			fBest = f;
			hBest = aObjs[n];
			vAt = v;
		}
		return hBest;
	}

	void Take()
	{
		HMESSAGEWRITE hMessage = g_pLTClient->StartMessage(MID_PLAYER_CLIENTMSG);
		g_pLTClient->WriteToMessageByte(hMessage, CP_TAKE);
		g_pLTClient->WriteToMessageObject(hMessage, s_hAt);
		g_pLTClient->EndMessage(hMessage);
		P7Rumble_Hand(s_nHand, 0.5f, 60);
		s_hTook = s_hAt;
		s_fTook = g_pLTClient->GetTime();
	}
}

void P8Take_Hand(int n) { s_nHand = n; }		// M-P8-19

void P8Take_Init()
{
	s_vtReach.Init(g_pLTClient, "VRTakeReach", LTNULL, 3.0f);
}

bool P8Take_Update(bool bOn, const LTVector& vHand, const LTVector& vDir, LTVector& vAt)
{
	s_bOn = bOn && Reach() > 0.0f;
	s_vHand = vHand;
	s_vDir = vDir;
	// (what CP_TAKE asks for is there only alone, as the other hands' doings are)
	HLOCALOBJ hWas = s_hAt;
	s_hAt = s_bOn && !g_pGameClientShell->IsMultiplayerGame() ? Find(vAt) : LTNULL;
	// (the hand feels that there is something: she need not look)
	if (s_hAt && s_hAt != hWas)
		P7Rumble_Hand(s_nHand, 0.15f, 25);
	float fNow = g_pLTClient->GetTime();
	if (!g_pLTClient->IsCommandOn(COMMAND_ID_ACTIVATE))
		s_hTook = LTNULL;
	else if (s_hTook && s_hAt && s_hAt != s_hTook && fNow > s_fTook + 0.2f)
		Take();
	return s_hAt != LTNULL;
}

bool P8Take_Press(LTVector& vPos, LTVector& vDir)
{
	if (!s_bOn || !P8VR_View())
		return false;
	if (s_hAt)
	{
		Take();
		return true;
	}

	// (as far as the server looks from there, or a little less)
	IntersectInfo i;
	uint32        dwUser = 0;
	if (Ray(s_vHand, s_vHand + s_vDir * 100.0f, i, true) && i.m_hObject && !IsMainWorld(i.m_hObject) &&
		g_pLTClient->GetObjectUserFlags(i.m_hObject, &dwUser) == LT_OK && (dwUser & USRFLG_CAN_ACTIVATE))
	{
		LTVector vCam;
		g_pLTClient->GetObjectPos(g_pGameClientShell->GetCamera(), &vCam);
		if (Clear(vCam, s_vHand, i.m_hObject))
		{
			vPos = s_vHand;
			vDir = s_vDir;
		}
	}
	return false;
}

#endif // NOLF_NATIVE
