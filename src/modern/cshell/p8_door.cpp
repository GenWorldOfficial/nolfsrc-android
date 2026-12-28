// ----------------------------------------------------------------------- //
//
// MODULE  : p8_door.cpp
//
// PURPOSE : Package P8 (MODERN.md), M-P5-42: in a headset the grip of a free
//           hand takes hold of a door, by its handle or anywhere on it, and
//           pulls or pushes it to where the hand goes.  Let go of while it
//           moves it swings on.  What slides opens when it is taken hold of.
//
//           The door is the server's (object/p5_doors.cpp): it is told where
//           the hand is, twenty times a second.
//
//           Native port only (NOLF_NATIVE).
//
// ----------------------------------------------------------------------- //

#include "stdafx.h"
#include "cshell/p8_door.h"

#ifdef NOLF_NATIVE

#include "GameClientShell.h"
#include "CommonUtilities.h"
#include "MsgIDs.h"
#include "cshell/p7_rumble.h"

namespace
{
	const float	c_fReach = 9.0f;		// 15 cm

	struct Hold
	{
		HLOCALOBJ hObj;
		LTVector  vOn;					// where the hand had it, as the door is turned
		float     fTick, fOff;
	};
	Hold	s_aHolds[2];

	LTBOOL FilterFn(HOBJECT hObj, void* pUserData)
	{
		uint32 dwUser = 0;
		return g_pLTClient->GetObjectType(hObj) == OT_WORLDMODEL && g_pLTClient->GetObjectUserFlags(hObj, &dwUser) == LT_OK &&
			(dwUser & USRFLG_CAN_ACTIVATE) && (dwUser & USRFLG_MOVEABLE);
	}

	HLOCALOBJ At(const LTVector& vAt)
	{
		static const float s_aWays[][3] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 0, 1 }, { 0, 0, -1 }, { 0.7f, 0, 0.7f }, { -0.7f, 0, 0.7f }, { 0.7f, 0, -0.7f }, { -0.7f, 0, -0.7f } };
		HLOCALOBJ hBest = LTNULL;
		float     fBest = c_fReach + 0.1f;
		for (int i = 0; i < 8; i++)
		{
			IntersectQuery q;
			IntersectInfo  info;
			LTVector       v(s_aWays[i][0], s_aWays[i][1], s_aWays[i][2]);
			// (from behind the hand on: it may be in it)
			q.m_From = vAt - v * 5.0f;
			q.m_To = vAt + v * c_fReach;
			q.m_Flags = INTERSECT_OBJECTS | IGNORE_NONSOLID;
			q.m_FilterFn = FilterFn;
			q.m_pUserData = LTNULL;
			if (!g_pLTClient->IntersectSegment(&q, &info) || !info.m_hObject || IsMainWorld(info.m_hObject))
				continue;
			float f = (info.m_Point - vAt).Mag();
			if (f < fBest)
			{
				fBest = f;
				hBest = info.m_hObject;
			}
		}
		return hBest;
	}

	void Axes(HLOCALOBJ hObj, LTVector& vPos, LTVector* a)
	{
		LTRotation rRot;
		g_pLTClient->GetObjectPos(hObj, &vPos);
		g_pLTClient->GetObjectRotation(hObj, &rRot);
		g_pLTClient->GetRotationVectors(&rRot, &a[1], &a[0], &a[2]);
	}

	void Tell(uint8 nDo, HLOCALOBJ hObj, const LTVector& vAt)
	{
		LTVector v = vAt;
		HMESSAGEWRITE hMessage = g_pLTClient->StartMessage(MID_PLAYER_CLIENTMSG);
		g_pLTClient->WriteToMessageByte(hMessage, CP_DOOR);
		g_pLTClient->WriteToMessageByte(hMessage, nDo);
		g_pLTClient->WriteToMessageObject(hMessage, hObj);
		g_pLTClient->WriteToMessageVector(hMessage, &v);
		g_pLTClient->EndMessage(hMessage);
	}
}

bool P8Door_Near(const LTVector& vAt) { return At(vAt) != LTNULL; }

bool P8Door_Take(int nHand, const LTVector& vAt)
{
	Hold&     h = s_aHolds[nHand & 1];
	HLOCALOBJ hObj = At(vAt);
	LTVector  vPos, a[3];
	h.hObj = LTNULL;
	if (!hObj || s_aHolds[!(nHand & 1)].hObj == hObj)
		return false;
	Axes(hObj, vPos, a);
	LTVector d = vAt - vPos;
	h.hObj = hObj;
	h.vOn.Init(d.Dot(a[0]), d.Dot(a[1]), d.Dot(a[2]));
	h.fTick = h.fOff = 0.0f;
	Tell(CPD_TAKE, hObj, vAt);
	return true;
}

bool P8Door_Pull(int nHand, const LTVector& vAt, float fScale, float fTime)
{
	Hold&    h = s_aHolds[nHand & 1];
	LTVector vPos, a[3];
	if (!h.hObj)
		return false;
	Axes(h.hObj, vPos, a);
	LTVector vOn = vPos + a[0] * h.vOn.x + a[1] * h.vOn.y + a[2] * h.vOn.z;
	// (it does not come along: it is locked, or stands against somebody; or it slides away)
	float fFar = (vOn - vAt).Mag() / fScale;
	h.fOff = fFar > 0.45f ? h.fOff + fTime : 0.0f;
	if (fFar > 0.9f || h.fOff > 0.25f)
	{
		P8Door_Let(nHand);
		return false;
	}
	h.fTick -= fTime;
	if (h.fTick <= 0.0f)
	{
		h.fTick = 0.05f;
		Tell(CPD_MOVE, h.hObj, vAt);
		if (fFar > 0.06f)
			P7Rumble_Hand(nHand, 0.06f + 0.5f * (fFar > 0.4f ? 0.4f : fFar), 30);
	}
	return true;
}

void P8Door_Let(int nHand)
{
	Hold& h = s_aHolds[nHand & 1];
	if (h.hObj)
		Tell(CPD_LET, h.hObj, LTVector(0.0f, 0.0f, 0.0f));
	h.hObj = LTNULL;
}

// The server does not know that somebody walks into a door, but only that he
// stands there: one that is ajar has to be told.  Not only in a headset.
void P8Door_Walk(HLOCALOBJ hBody, const LTVector& vWay)
{
	static float s_fNext = 0.0f;
	float        fNow = g_pLTClient->GetTime();
	LTVector     vDir(vWay.x, 0.0f, vWay.z), vPos, vDims;

	if ((fNow < s_fNext && s_fNext - fNow < 1.0f) || !hBody || vDir.Mag() < 1.0f)
		return;
	vDir.Norm();
	g_pLTClient->GetObjectPos(hBody, &vPos);
	g_pLTClient->Physics()->GetObjectDims(hBody, &vDims);
	LTVector vSide(vDir.z, 0.0f, -vDir.x);
	for (int i = -1; i <= 1; i++)
	{
		IntersectQuery q;
		IntersectInfo  info;
		q.m_From = vPos + vSide * (vDims.x * 0.9f * i);
		q.m_To = q.m_From + vDir * (vDims.x * 1.42f + 6.0f);
		q.m_Flags = INTERSECT_OBJECTS | IGNORE_NONSOLID;
		q.m_FilterFn = FilterFn;
		q.m_pUserData = LTNULL;
		if (g_pLTClient->IntersectSegment(&q, &info) && info.m_hObject && !IsMainWorld(info.m_hObject))
		{
			s_fNext = fNow + 0.1f;
			Tell(CPD_WALK, info.m_hObject, info.m_Point);
			return;
		}
	}
}

#endif // NOLF_NATIVE
