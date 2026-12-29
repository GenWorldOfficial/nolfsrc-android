// ----------------------------------------------------------------------- //
//
// MODULE  : p8_ride.cpp
//
// PURPOSE : Package P8 (MODERN.md), M-P8-18: motorcycles and snowmobiles are
//           steered with the hands.
//
//           Each hand is where its controller is.  Near a grip it takes hold
//           of it when the controller's grip is squeezed, and then the bars go
//           with it, about their own axis, as far as they turn; with both
//           hands on them, by what both do.  Let go of, they come back to the
//           middle, and the stick steers them as before.  Throttle and brake
//           are the triggers', wherever the hands are.
//
//           What is drawn is the player's-view model, bars and hands: the
//           renderer turns the joint that both hang on (VRGun::Move), and puts
//           a hand that is off them where it is (VRGun::Left, Right).
//
//           VRSteer 0: the hands stay on the bars, only the stick steers.
//           VRSteerFull: how far they turn, in degrees.
//
//           Native port only (NOLF_NATIVE).
//
// ----------------------------------------------------------------------- //

#include "stdafx.h"
#include "cshell/p8_ride.h"

#ifdef NOLF_NATIVE

#include "VarTrack.h"
#include "vrgun.h"
#include "cshell/p7_rumble.h"
#include "GameClientShell.h"
#include "CommonUtilities.h"

#include <math.h>
#include <string.h>

extern CGameClientShell* g_pGameClientShell;
extern "C" int plat_VRHands(void* p);					// native/plat/nolfplat_vr.cpp

namespace
{
	const float	c_fPalm = 0.36f;		// from the wrist's joint to the palm's middle, in the model's units
	const float	c_fNear = 0.17f;		// metres from the grip: it can be taken
	const float	c_fFar = 0.42f;			// ..and it slips off

	struct Hand
	{
		bool	bHolds, bSqueezed, bNear;
		float	fOff;					// 1: at the controller, 0: on the grip
		float	fFrom, fBars;			// where it was about the axis when it took hold, and the bars
	};
	Hand		s_aHands[2];
	float		s_fBars;				// radians, to the right
	float		s_fShown;				// by the stick, -1 to 1
	float		s_fSeen;				// the time they were drawn last
	bool		s_aMay[2] = { true, true };		// M-P5-44
	float		s_aGrip[2][12];
	VarTrack	s_vtSteer, s_vtFull;

	float Var(VarTrack& v, float f) { return v.IsInitted() ? v.GetFloat() : f; }
	float Clamp(float f, float a, float b) { return f < a ? a : f > b ? b : f; }
	float Full() { return DEG2RAD(Clamp(Var(s_vtFull, 30.0f), 10.0f, 60.0f)); }
	LTVector Across(const LTVector& a, const LTVector& b)
	{
		return LTVector(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
	}
	int Node(HOBJECT hObj, const char* pName)
	{
		HMODELNODE h;
		return g_pModelLT->GetNode(hObj, (char*)pName, h) == LT_OK ? (int)h : -1;
	}
	bool NodeAt(HOBJECT hObj, int nNode, LTVector& v, LTVector* pUp)
	{
		LTransform tr;
		LTVector   a, b;
		if (nNode < 0 || g_pModelLT->GetNodeTransform(hObj, (HMODELNODE)nNode, tr, LTTRUE) != LT_OK)
			return false;
		v = tr.m_Pos;
		if (pUp)
			g_pMathLT->GetRotationVectors(tr.m_Rot, a, *pUp, b);
		return true;
	}
	// About an axis a unit long, the way of a right-hand screw in these axes
	LTVector About(const LTVector& v, const LTVector& k, float f)
	{
		float c = (float)cos(f), s = (float)sin(f);
		return v * c + Across(k, v) * s + k * (k.Dot(v) * (1.0f - c));
	}
}

void P8Ride_Init()
{
	s_vtSteer.Init(g_pLTClient, "VRSteer", LTNULL, 1.0f);
	s_vtFull.Init(g_pLTClient, "VRSteerFull", LTNULL, 30.0f);
}

void P8Ride_End()
{
	memset(s_aHands, 0, sizeof(s_aHands));
	s_fBars = s_fShown = 0.0f;
}

bool P8Ride_Busy()
{
	return s_aHands[0].bHolds || s_aHands[0].bNear;
}

void P8Ride_May(bool bLeft, bool bRight) { s_aMay[0] = bLeft; s_aMay[1] = bRight; }
static bool Now()
{
	float fSince = g_pLTClient->GetTime() - s_fSeen;
	return fSince >= 0.0f && fSince < 0.5f;
}
bool P8Ride_Holds(int n) { return s_aHands[n].bHolds && Now(); }
bool P8Ride_At(int n) { return (s_aHands[n].bHolds || s_aHands[n].bNear) && s_aMay[n] && Now(); }
bool P8Ride_Grip(int n, float* pTo)
{
	if (!P8Ride_Holds(n))
		return false;
	memcpy(pTo, s_aGrip[n], sizeof(s_aGrip[n]));
	return true;
}

bool P8Ride_Steers(float* pHow)
{
	float fSince = g_pLTClient->GetTime() - s_fSeen;
	if (fSince < 0.0f || fSince > 0.5f || (!s_aHands[0].bHolds && !s_aHands[1].bHolds))
		return false;
	*pHow = Clamp(s_fBars / Full(), -1.0f, 1.0f);
	return true;
}

void P8Ride_Shown(float fHow) { s_fShown = Clamp(fHow, -1.0f, 1.0f); }

void P8Ride_Hands(VRGun& g, HOBJECT hModel, const LTVector& vEye, const float* pHead, float fRoom, float fWorld)
{
	static const char* const s_aNodes[2][5] = {
		{ "armL", "wristL", "middleL1", "pointerL1", "pinkyL1" }, { "forearmR", "wristR", "middleR1", "pointerR1", "pinkyR1" } };
	float   fNow = g_pLTClient->GetTime(), fTime = g_pGameClientShell->GetFrameTime();
	VRHands h;
	int     aNodes[2][5], nBars;
	LTVector vAxis, vAt, aPalm[2];

	if (!hModel || !plat_VRHands(&h))
		return;
	if (fNow < s_fSeen || fNow - s_fSeen > 0.5f)
		P8Ride_End();
	s_fSeen = fNow;

	// what turns, and about what
	nBars = Node(hModel, "brace");
	if (nBars < 0)
		nBars = Node(hModel, "post");
	if (!NodeAt(hModel, nBars, vAt, &vAxis))
		return;
	if (vAxis.y < 0.0f)
		vAxis = vAxis * -1.0f;
	for (int i = 0; i < 2; i++)
	{
		LTVector vMid;
		for (int j = 0; j < 5; j++)
			aNodes[i][j] = Node(hModel, s_aNodes[i][j]);
		if (!NodeAt(hModel, aNodes[i][1], aPalm[i], LTNULL) || !NodeAt(hModel, aNodes[i][2], vMid, LTNULL))
			return;
		vMid -= aPalm[i];
		vMid.Norm();
		aPalm[i] += vMid * c_fPalm;
	}

	// the hands, in the world and in the model's space
	const float c = (float)cos(fRoom), s = (float)sin(fRoom);
	const float fMetre = fWorld / g.fScale;			// of its units
	LTVector aAt[2], aIn[2];
	float    fSum = 0.0f;
	int      nHold = 0;
	const bool bSteer = Var(s_vtSteer, 1.0f) != 0.0f;
	for (int i = 0; i < 2; i++)
	{
		Hand& d = s_aHands[i];
		float x = (h.h[i].Pos[0] - pHead[0]) * fWorld, y = (h.h[i].Pos[1] - pHead[1]) * fWorld, z = (h.h[i].Pos[2] - pHead[2]) * fWorld;
		aAt[i].Init(vEye.x + x * c + z * s, vEye.y + y, vEye.z - x * s + z * c);
		LTVector v(aAt[i].x - g.Hand[3], aAt[i].y - g.Hand[7], aAt[i].z - g.Hand[11]);
		float f = 1.0f / (g.fScale * g.fScale);
		aIn[i].Init((v.x * g.Hand[0] + v.y * g.Hand[4] + v.z * g.Hand[8]) * f, (v.x * g.Hand[1] + v.y * g.Hand[5] + v.z * g.Hand[9]) * f,
					(v.x * g.Hand[2] + v.y * g.Hand[6] + v.z * g.Hand[10]) * f);

		LTVector vGrip = vAt + About(aPalm[i] - vAt, vAxis, s_fBars);
		float    fFar = (aIn[i] - vGrip).Mag() / fMetre;
		bool     bWas = d.bSqueezed, bKnown = h.h[i].bKnown != 0 && bSteer && s_aMay[i];
		d.bSqueezed = bKnown && h.h[i].fGrip > (d.bSqueezed ? 0.3f : 0.55f);
		// about the axis: from straight ahead, to the right
		LTVector r = aIn[i] - vAt, vF(0.0f, 0.0f, 1.0f);
		r -= vAxis * r.Dot(vAxis);
		vF -= vAxis * vF.Dot(vAxis);
		float fAngle = (float)atan2(Across(vF, r).Dot(vAxis), vF.Dot(r));
		if (d.bHolds && (!d.bSqueezed || fFar > c_fFar))
		{
			d.bHolds = false;
			P7Rumble_Hand(i, 0.25f, 25);
		}
		else if (!d.bHolds && d.bSqueezed && !bWas && fFar < c_fNear)
		{
			d.bHolds = true;
			d.fFrom = fAngle;
			d.fBars = s_fBars;
			P7Rumble_Hand(i, 0.6f, 40);
		}
		bool bNear = bKnown && !d.bHolds && fFar < c_fNear;
		if (bNear && !d.bNear)
			P7Rumble_Hand(i, 0.15f, 15);
		d.bNear = bNear;
		if (d.bHolds)
		{
			float fMore = fAngle - d.fFrom;
			while (fMore > MATH_PI)	 fMore -= MATH_CIRCLE;
			while (fMore < -MATH_PI) fMore += MATH_CIRCLE;
			fSum += d.fBars + fMore;
			nHold++;
		}
		float fWant = !bKnown || d.bHolds ? 0.0f : 1.0f, fStep = fTime * 8.0f;
		d.fOff += Clamp(fWant - d.fOff, -fStep, fStep);
	}

	// the bars go after the hands at once, and back by themselves
	float fWant = nHold ? Clamp(fSum / nHold, -Full(), Full()) : s_fShown * Full();
	s_fBars += (fWant - s_fBars) * (1.0f - (float)exp(-(nHold ? 30.0f : 9.0f) * fTime));

	// the same for the renderer: the joint with all that hangs on it
	g.nMoves = 1;
	g.Move[0].nNode = nBars;
	LTVector aCol[4];
	for (int k = 0; k < 3; k++)
		aCol[k] = About(LTVector(k == 0 ? 1.0f : 0.0f, k == 1 ? 1.0f : 0.0f, k == 2 ? 1.0f : 0.0f), vAxis, s_fBars);
	aCol[3] = vAt - About(vAt, vAxis, s_fBars);
	for (int k = 0; k < 4; k++)
	{
		g.Move[0].M[k] = aCol[k].x;
		g.Move[0].M[4 + k] = aCol[k].y;
		g.Move[0].M[8 + k] = aCol[k].z;
	}

	// M-P5-44: the hands of the bars themselves, where those have them now
	for (int i = 0; i < 2; i++)
	{
		LTVector a[4], vPoint, vPinky;
		if (!NodeAt(hModel, aNodes[i][1], a[0], LTNULL) || !NodeAt(hModel, aNodes[i][2], a[1], LTNULL) ||
			!NodeAt(hModel, aNodes[i][3], vPoint, LTNULL) || !NodeAt(hModel, aNodes[i][4], vPinky, LTNULL))
			continue;
		a[0] = a[1] - a[0];
		a[0].Norm();
		a[1] = vPinky - vPoint;
		a[1] -= a[0] * a[0].Dot(a[1]);
		a[1].Norm();
		a[2] = Across(a[0], a[1]);
		for (int k = 0; k < 3; k++)
			a[k] = About(a[k], vAxis, s_fBars);
		a[3] = vAt + About(aPalm[i] - vAt, vAxis, s_fBars);
		for (int k = 0; k < 4; k++)
			for (int r = 0; r < 3; r++)
				s_aGrip[i][r * 4 + k] = (g.Hand[r * 4] * a[k].x + g.Hand[r * 4 + 1] * a[k].y + g.Hand[r * 4 + 2] * a[k].z) *
					(k < 3 ? 1.0f / g.fScale : 1.0f) + (k == 3 ? g.Hand[r * 4 + 3] : 0.0f);
	}

		// a hand around its grip: the fingers away from its up, the little one at
	// its back
	g.hObj = (unsigned int)(size_t)hModel;
	memcpy(g.nLeft, aNodes[0], sizeof(g.nLeft));
	memcpy(g.nRight, aNodes[1], sizeof(g.nRight));
	g.fPalm = c_fPalm;
	for (int i = 0; i < 2; i++)
	{
		const float* m = h.h[i].Grip;
		float*       p = i ? g.Right : g.Left;
		LTVector     a[3];
		for (int k = 0; k < 3; k++)
			a[k].Init(m[k] * c + m[6 + k] * s, m[3 + k], -m[k] * s + m[6 + k] * c);
		LTVector vFingers = a[1] * -1.0f, vDown = a[2] * -1.0f;
		const LTVector* aRow[4] = { &vFingers, &vDown, &a[0], &aAt[i] };
		for (int k = 0; k < 4; k++)
		{
			p[k] = aRow[k]->x;
			p[4 + k] = aRow[k]->y;
			p[8 + k] = aRow[k]->z;
		}
	}
	g.fLeft = s_aHands[0].fOff;
	g.fRight = s_aHands[1].fOff;
}

// She is as thick on a vehicle as on foot, and its front was in the walls: flat
// nobody saw it.  What is before the bars moves her back
static LTBOOL OnlyWorld(HOBJECT hObj, void*)
{
	return IsMainWorld(hObj) || g_pLTClient->GetObjectType(hObj) == OT_WORLDMODEL;
}

void P8Ride_KeepOff(HOBJECT hBody)
{
	static const float s_aRays[3][2] = { { 0.0f, 66.0f }, { -24.0f, 48.0f }, { 24.0f, 48.0f } };
	LTVector vPos, vVel, vAway(0.0f, 0.0f, 0.0f);
	float    fYaw = g_pGameClientShell->GetPlayerYaw();
	LTVector vF((float)sin(fYaw), 0.0f, (float)cos(fYaw)), vR(vF.z, 0.0f, -vF.x);

	g_pLTClient->GetObjectPos(hBody, &vPos);
	for (int i = 0; i < 3; i++)
	{
		IntersectQuery q;
		IntersectInfo  info;
		q.m_From = vPos + vR * s_aRays[i][0] + LTVector(0.0f, 12.0f, 0.0f);
		q.m_To = q.m_From + vF * s_aRays[i][1];
		q.m_Flags = INTERSECT_OBJECTS | IGNORE_NONSOLID;
		q.m_FilterFn = OnlyWorld;
		q.m_pUserData = LTNULL;
		if (!g_pLTClient->IntersectSegment(&q, &info) || fabs(info.m_Plane.m_Normal.y) > 0.7f)
			continue;
		LTVector n(info.m_Plane.m_Normal.x, 0.0f, info.m_Plane.m_Normal.z);
		n.Norm();
		float f = (q.m_To - info.m_Point).Dot(n) * -1.0f;		// how deep it is in there
		if (f > vAway.Mag())
			vAway = n * f;
	}
	float fFar = vAway.Mag();
	if (fFar < 0.5f)
		return;
	LTVector n = vAway * (1.0f / fFar);
	g_pLTClient->Physics()->GetVelocity(hBody, &vVel);
	float fIn = vVel.Dot(n);
	if (fIn < 0.0f)
	{
		vVel -= n * fIn;
		g_pLTClient->Physics()->SetVelocity(hBody, &vVel);
	}
	fIn = 260.0f * g_pGameClientShell->GetFrameTime();
	vPos += n * (fFar < fIn ? fFar : fIn);
	g_pLTClient->Physics()->MoveObject(hBody, &vPos, 0);
}

#endif // NOLF_NATIVE
