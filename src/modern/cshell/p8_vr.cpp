// ----------------------------------------------------------------------- //
//
// MODULE  : p8_vr.cpp
//
// PURPOSE : Package P8 (MODERN.md), M-P8-01: the game in a headset.  The
//           platform layer has the headset (native/plat/nolfplat_vr.cpp) and
//           the renderer draws an eye at a time; this is what the player's
//           camera does with it.
//
//           She looks where the player's head does.  Her body is turned by
//           the right stick, in steps or smoothly, and the head's turning
//           comes on top; she walks the way the head faces, as she does the
//           way the mouse looks.  Stepping about in the room moves the
//           camera, as far as it stays inside her; past that she steps too,
//           against walls as when she walks.
//
//           Everything that is not her own eyes -- menus, movies, cut-scenes,
//           a scope, a vehicle, her death -- is a flat picture before the
//           player.
//
//           Native port only (NOLF_NATIVE).
//
// ----------------------------------------------------------------------- //

#include "stdafx.h"
#include "cshell/p8_vr.h"

#ifdef NOLF_NATIVE

#include "GameClientShell.h"
#include "InterfaceMgr.h"
#include "VehicleMgr.h"
#include "VarTrack.h"
#include "CommonUtilities.h"
#include "vrgun.h"

#include <math.h>
#include <string.h>

extern CGameClientShell* g_pGameClientShell;

extern "C" int  plat_VROn();						// native/plat/nolfplat_vr.cpp
extern "C" int  plat_VRHead(float* p, int* pRecentred);
extern "C" void plat_VRScene(const float* p);
extern "C" void plat_VRFade(float f);
extern "C" void plat_VRLock(int b);
extern "C" int  plat_VRHands(void* p);
extern "C" void plat_VRGun(const void* p, int bLeftGrip);

namespace
{
	VarTrack	s_vtScale;			// units a metre
	VarTrack	s_vtSnap;			// degrees a turn; 0: smoothly
	VarTrack	s_vtTurnSpeed;		// degrees a second, smoothly

	const float	c_fInside = 15.0f;	// how far from her middle the camera may be; she is 24 wide

	float		s_fBody;			// how she is turned, without the head
	float		s_fLastYaw;			// what the game was told
	bool		s_bBody;
	bool		s_bTurned;			// the stick is held for a step

	LTVector	s_vOff(0, 0, 0);	// the camera from her middle, across
	float		s_aLast[3];			// the head, last frame
	float		s_aHead[3];			// and with the camera's place
	float		s_fEyes;			// the head's height when she stands
	int			s_nCentred = -1;
	bool		s_bHead, s_bView;

	float Var(VarTrack& vt, float fDefault) { return vt.IsInitted() ? vt.GetFloat() : fDefault; }

	// Whether she sees with her own eyes
	bool OwnEyes()
	{
		if (!g_pGameClientShell || !g_pInterfaceMgr || !g_pGameClientShell->IsPlayerInWorld() ||
			g_pInterfaceMgr->GetGameState() != GS_PLAYING || g_pGameClientShell->IsUsingExternalCamera() ||
			g_pGameClientShell->IsPlayerDead() || !g_pGameClientShell->IsFirstPerson())
			return false;

		CMoveMgr* pMove = g_pGameClientShell->GetMoveMgr();
		return pMove && pMove->GetObject() && !(pMove->GetVehicleMgr() && pMove->GetVehicleMgr()->IsVehiclePhysics());
	}
}

// ----------------------------------------------------------------------- //
//
//	M-P8-02: the weapon in the hand
//
//	The game draws the weapon, the hands on it and all that belongs to it in a
//	space of its own before the camera, 11 times smaller than life.  That space
//	is moved as a whole: its point at the middle of the right palm goes to the
//	controller, its way ahead (every barrel lies along it) to where that points.
//
// ----------------------------------------------------------------------- //

namespace
{
	const float	c_fLife = 11.0f;	// the hands of the models are then as large as hers, and so are the weapons
	const float	c_fPalm = 0.36f;	// from the wrist's joint to the palm's middle, in the models' units

	// Where the barrels end, from the model's own place (of the weapons that
	// have one; measured on the models as they are held)
	const struct { const char* pModel; float v[3]; } c_Muzzles[] =
	{
		{ "Walther_pv", { 0.024f, 0.136f, 1.308f } },
		{ "S&W_pv", { -0.023f, 0.117f, 0.920f } },
		{ "AK47_pv", { -0.050f, -0.430f, 4.080f } },
		{ "Sterling_pv", { -0.052f, 0.135f, 1.381f } },
		{ "Contender_pv", { 0.001f, 0.184f, 0.996f } },
		{ "M79_pv", { -0.002f, 0.195f, 1.690f } },
		{ "crossbow_pv", { -0.008f, 0.147f, 2.353f } },
		{ "Dragunov_pv", { -0.021f, 0.339f, 4.333f } },
		{ "delisle_pv", { -0.024f, 0.078f, 1.898f } },
		{ "luger_pv", { 0.002f, 0.096f, 1.189f } },
		{ "speargun_pv", { 0.036f, 0.351f, 3.193f } },
		{ "WaltherSMG_pv", { 0.035f, 0.103f, 1.869f } },
		{ "lasergun_pv", { -0.031f, -0.043f, 1.264f } },
		{ "SMGsky_pv", { -1.171f, 0.272f, 3.591f } },
		{ "Spacelaser_pv", { 0.004f, -0.058f, 1.271f } },
		{ "Atomlaser_pv", { 0.014f, 0.005f, 1.435f } },
		{ "atomlaser2_pv", { 0.014f, 0.005f, 1.435f } },
	};

	VarTrack	s_vtSize, s_vtPitch, s_vtYaw, s_vtX, s_vtY, s_vtZ, s_vtDot, s_vtTwoHands, s_vtCuff, s_vtFlash;

	VRGun		s_Gun;
	bool		s_bHeld;			// this frame
	LTVector	s_vR, s_vU, s_vF;	// the weapon's axes in the world
	LTVector	s_vAt;				// where the palm is
	LTVector	s_vMuzzle;			// and the muzzle
	float		s_fScale;
	LTVector	s_vPalm;			// the palm, in the weapon's space
	bool		s_bGrip;			// both hands on it
	LTVector	s_vGripDir;			// from hand to hand then, in the weapon's axes
	char		s_szModel[64];
	bool		s_bRest;			// what follows is known: how it is held at rest
	float		s_fIdle;
	LTVector	s_vRestPalm, s_vRestLeft;	// from the model's place
	bool		s_bRestLeft;

	// Whether the hands do what the hands do
	bool HandsOn()
	{
		return P8VR_On() && s_bHead && s_bBody && OwnEyes() && !g_pGameClientShell->IsZoomed();
	}

	// From the head's room into the world, as P8VR_BeginScene has it
	void RoomDir(const float* m, int nCol, LTVector& v)
	{
		float c = (float)cos(s_fBody), s = (float)sin(s_fBody);
		float x = m[nCol], y = m[3 + nCol], z = m[6 + nCol];
		v.Init(x * c + z * s, y, -x * s + z * c);
	}
	void RoomPos(const float* p, LTVector& v)
	{
		float fScale = Var(s_vtScale, 59.0f), c = (float)cos(s_fBody), s = (float)sin(s_fBody);
		float x = (p[0] - s_aHead[0]) * fScale, y = (p[1] - s_aHead[1]) * fScale, z = (p[2] - s_aHead[2]) * fScale;
		g_pLTClient->GetObjectPos(g_pGameClientShell->GetCamera(), &v);
		v.x += x * c + z * s;
		v.y += y;
		v.z += -x * s + z * c;
	}

	// The names differ a little from model to model
	int Node(HOBJECT hObj, const char* const* pNames)
	{
		for (; *pNames; pNames++)
		{
			HMODELNODE h;
			if (g_pModelLT->GetNode(hObj, (char*)*pNames, h) == LT_OK)
				return (int)h;
		}
		return -1;
	}
	bool NodePos(HOBJECT hObj, int nNode, LTVector& v)
	{
		LTransform tr;
		if (nNode < 0 || g_pModelLT->GetNodeTransform(hObj, (HMODELNODE)nNode, tr, LTTRUE) != LT_OK)
			return false;
		g_pTransLT->GetPos(tr, v);
		return true;
	}

	const char* const c_LArm[]   = { "armL", "forearmL", "armL_1", "forearm", "jnt53_1", 0 };
	const char* const c_LWrist[] = { "wristL", "wristL_1", "wrist", "jnt53_2", 0 };
	const char* const c_LMid[]   = { "middleL1", "middleL1_1", "middle1", "middleR9", 0 };
	const char* const c_LPoint[] = { "pointerL1", "pointerL1_1", "pointer1", "pointerR7", 0 };
	const char* const c_LPinky[] = { "pinkyL1", "pinkyL1_1", "pinky1", "pinkyR9", 0 };
	const char* const c_RArm[]   = { "forearmR", "armR", "forearmR_1", "forearm_1", 0 };
	const char* const c_RWrist[] = { "wristR", "wristR_1", 0 };
	const char* const c_RMid[]   = { "middleR1", "middleR1_1", "middle5", 0 };
	int			s_nRMid;

	// From the wrist through the first knuckle to the middle of the palm
	bool PalmPos(HOBJECT hObj, int nWrist, int nMid, LTVector& v)
	{
		LTVector vMid;
		if (!NodePos(hObj, nWrist, v))
			return false;
		LTVector vDir(0.0f, 0.0f, 1.0f);
		if (NodePos(hObj, nMid, vMid) && (vMid - v).Mag() > 0.001f)
		{
			vDir = vMid - v;
			vDir.Norm();
		}
		v += vDir * c_fPalm;
		return true;
	}

	// The smallest turn from one direction to another, for three axes
	void Turn(const LTVector& a, const LTVector& b, LTVector* pAxes, int n)
	{
		LTVector k(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
		float c = a.x * b.x + a.y * b.y + a.z * b.z;
		if (c < -0.9f)
			return;
		for (int i = 0; i < n; i++)
		{
			LTVector v = pAxes[i];
			LTVector kv(k.y * v.z - k.z * v.y, k.z * v.x - k.x * v.z, k.x * v.y - k.y * v.x);
			LTVector kkv(k.y * kv.z - k.z * kv.y, k.z * kv.x - k.x * kv.z, k.x * kv.y - k.y * kv.x);
			pAxes[i] = v + kv + kkv * (1.0f / (1.0f + c));
			pAxes[i].Norm();
		}
	}
	void Spin(LTVector& a, LTVector& b, float fDegrees)		// a towards b
	{
		float c = (float)cos(DEG2RAD(fDegrees)), s = (float)sin(DEG2RAD(fDegrees));
		LTVector o = a;
		a = a * c + b * s;
		b = b * c - o * s;
	}
}

void P8VR_Mounted(HOBJECT hSilencer, HOBJECT hLaser, HOBJECT hScope)
{
	s_Gun.hOn[0] = (unsigned int)(size_t)hSilencer;
	s_Gun.hOn[1] = (unsigned int)(size_t)hLaser;
	s_Gun.hOn[2] = (unsigned int)(size_t)hScope;
}

bool P8VR_Hands() { return s_bHeld && HandsOn(); }

LTVector P8VR_ToWorld(const LTVector& v)
{
	LTVector d = (v - s_vPalm) * s_fScale;
	return s_vAt + s_vR * d.x + s_vU * d.y + s_vF * d.z;
}

bool P8VR_Hold(HOBJECT hObj, const char* pModel, bool bIdle, bool bReload, LTVector& vCam, LTRotation& rCam,
			   LTVector& vFlashOffset, LTVector& vFlash)
{
	VRHands h;
	s_bHeld = false;
	if (!hObj || !pModel || !HandsOn() || !plat_VRHands(&h) || !h.h[1].bKnown)
		return false;

	LTVector vObj;
	g_pLTClient->GetObjectPos(hObj, &vObj);

	if (_stricmp(s_szModel, pModel) != 0)
	{
		strncpy(s_szModel, pModel, sizeof(s_szModel) - 1);
		s_bRest = s_bGrip = false;
		s_fIdle = 0.0f;
		s_Gun.fLeft = 1.0f;
	}
	s_Gun.hObj = (unsigned int)(size_t)hObj;
	s_Gun.nLeft[0] = Node(hObj, c_LArm);
	s_Gun.nLeft[1] = Node(hObj, c_LWrist);
	s_Gun.nLeft[2] = Node(hObj, c_LMid);
	s_Gun.nLeft[3] = Node(hObj, c_LPoint);
	s_Gun.nLeft[4] = Node(hObj, c_LPinky);
	s_Gun.nRight[0] = Node(hObj, c_RArm);
	s_Gun.nRight[1] = Node(hObj, c_RWrist);
	s_nRMid = Node(hObj, c_RMid);

	// Where it is held.  At rest that is learnt once: what it does from there
	// on, a kick or a reload, it does in the hand
	float fTime = g_pGameClientShell->GetFrameTime();
	if (!s_bRest)
	{
		if (!PalmPos(hObj, s_Gun.nRight[1], s_nRMid, s_vRestPalm))
			s_vRestPalm = vObj + LTVector(0.05f, -0.3f, 0.2f);
		s_bRestLeft = PalmPos(hObj, s_Gun.nLeft[1], s_Gun.nLeft[2], s_vRestLeft);
		s_vRestPalm -= vObj;
		s_vRestLeft -= vObj;
		s_fIdle = bIdle ? s_fIdle + fTime : 0.0f;
		s_bRest = s_fIdle > 0.25f;
	}
	s_vPalm = vObj + s_vRestPalm;
	s_fScale = c_fLife * Var(s_vtSize, 1.0f);
	if (s_fScale < 1.0f)
		s_fScale = 1.0f;

	RoomPos(h.h[1].Pos, s_vAt);
	RoomDir(h.h[1].Aim, 0, s_vR);
	RoomDir(h.h[1].Aim, 1, s_vU);
	RoomDir(h.h[1].Aim, 2, s_vF);
	Spin(s_vF, s_vU, Var(s_vtPitch, 0.0f));
	Spin(s_vF, s_vR, Var(s_vtYaw, 0.0f));
	float fCm = Var(s_vtScale, 59.0f) * 0.01f;
	s_vAt += s_vR * (Var(s_vtX, 0.0f) * fCm) + s_vU * (Var(s_vtY, 0.0f) * fCm) + s_vF * (Var(s_vtZ, 0.0f) * fCm);

	// The other hand: on the weapon where the model has it, or free
	LTVector vLeft(0.0f, 0.0f, 0.0f);
	bool bNear = false;
	bool bCan = s_bRest && s_bRestLeft && h.h[0].bKnown && Var(s_vtTwoHands, 1.0f) != 0.0f &&
		(s_vRestLeft - s_vRestPalm).Mag() < 2.2f && s_vRestLeft.y > s_vRestPalm.y - 0.6f;
	if (h.h[0].bKnown)
		RoomPos(h.h[0].Pos, vLeft);
	if (bCan)
	{
		bNear = (P8VR_ToWorld(vObj + s_vRestLeft) - vLeft).Mag() < 9.0f;
		if (h.h[0].fGrip < 0.4f || (vLeft - s_vAt).Mag() > 90.0f)
			s_bGrip = false;
		else if (!s_bGrip && bNear && h.h[0].fGrip > 0.7f)
		{
			LTVector d = vLeft - s_vAt;
			s_bGrip = true;
			s_vGripDir.Init(d.Dot(s_vR), d.Dot(s_vU), d.Dot(s_vF));
			s_vGripDir.Norm();
		}
		// (hands that lie together do not say where to)
		if (s_bGrip && s_vRestLeft.z - s_vRestPalm.z > 0.5f)
		{
			LTVector a[3] = { s_vR, s_vU, s_vF };
			LTVector vWas = s_vR * s_vGripDir.x + s_vU * s_vGripDir.y + s_vF * s_vGripDir.z, vIs = vLeft - s_vAt;
			if (vIs.Mag() > 3.0f)
			{
				vIs.Norm();
				Turn(vWas, vIs, a, 3);
				s_vR = a[0]; s_vU = a[1]; s_vF = a[2];
			}
		}
	}
	else
		s_bGrip = false;

	float fWant = !h.h[0].bKnown || s_bGrip || bReload ? 0.0f : 1.0f;
	float fStep = fTime * 7.0f;
	s_Gun.fLeft += fWant > s_Gun.fLeft ? (float)__min(fStep, fWant - s_Gun.fLeft) : -(float)__min(fStep, s_Gun.fLeft - fWant);

	// a hand around the grip: the fingers away from its up, the little one
	// at its back, and what a left one's palm looks at to its right
	LTVector vX, vY, vZ;
	RoomDir(h.h[0].Grip, 0, vX);
	RoomDir(h.h[0].Grip, 1, vY);
	RoomDir(h.h[0].Grip, 2, vZ);
	const float aLeft[12] = { -vY.x, -vZ.x, vX.x, vLeft.x, -vY.y, -vZ.y, vX.y, vLeft.y, -vY.z, -vZ.z, vX.z, vLeft.z };
	memcpy(s_Gun.Left, aLeft, sizeof(aLeft));

	LTVector vO = P8VR_ToWorld(LTVector(0.0f, 0.0f, 0.0f));
	const float aHand[12] = { s_vR.x * s_fScale, s_vU.x * s_fScale, s_vF.x * s_fScale, vO.x,
							  s_vR.y * s_fScale, s_vU.y * s_fScale, s_vF.y * s_fScale, vO.y,
							  s_vR.z * s_fScale, s_vU.z * s_fScale, s_vF.z * s_fScale, vO.z };
	memcpy(s_Gun.Hand, aHand, sizeof(aHand));
	s_Gun.fScale = s_fScale;
	s_Gun.fPalm = c_fPalm;
	s_Gun.fCuff = Var(s_vtCuff, 0.12f);

	// The muzzle: of the model.  The game's own is where it was drawn, through
	// a wider lens, and farther away: effects there were larger as well
	LTVector vMuzzle = s_vPalm + LTVector(0.0f, 0.15f, 0.7f);
	const char* pName = strrchr(pModel, '\\');
	pName = pName ? pName + 1 : pModel;
	for (int i = 0; i < (int)(sizeof(c_Muzzles) / sizeof(c_Muzzles[0])); i++)
		if (_strnicmp(pName, c_Muzzles[i].pModel, strlen(c_Muzzles[i].pModel)) == 0 && pName[strlen(c_Muzzles[i].pModel)] == '.')
			vMuzzle = vObj + LTVector(c_Muzzles[i].v[0], c_Muzzles[i].v[1], c_Muzzles[i].v[2]);
	s_Gun.fFlash = vFlashOffset.z > 1.0f ? vMuzzle.z / vFlashOffset.z : 0.2f;
	s_Gun.fFlash *= Var(s_vtFlash, 0.35f);
	vFlashOffset = vMuzzle;
	vFlash = s_vMuzzle = P8VR_ToWorld(vMuzzle);

	g_pLTClient->AlignRotation(&rCam, &s_vF, &s_vU);
	vCam = P8VR_ToWorld(vObj) - vObj;

	s_bHeld = true;
	s_Gun.bOn = 1;
	plat_VRGun(&s_Gun, bNear || s_bGrip);
	return true;
}

// Shots leave the muzzle; but not one that was put through a wall
bool P8VR_Aim(LTVector& vFrom, LTRotation& rRot)
{
	if (!P8VR_Hands())
		return false;

	HOBJECT hFilter[] = { g_pLTClient->GetClientObject(), g_pGameClientShell->GetMoveMgr()->GetObject(), LTNULL };
	IntersectQuery q;
	IntersectInfo  i;
	g_pLTClient->GetObjectPos(g_pGameClientShell->GetCamera(), &q.m_From);
	q.m_To = s_vMuzzle;
	q.m_Flags = INTERSECT_OBJECTS | IGNORE_NONSOLID;
	q.m_FilterFn = ObjListFilterFn;
	q.m_pUserData = hFilter;
	vFrom = s_vMuzzle;
	if (g_pLTClient->IntersectSegment(&q, &i))
	{
		LTVector vDir = q.m_From - i.m_Point;
		if (vDir.Mag() > 0.1f)
			vDir.Norm();
		vFrom = i.m_Point + vDir * 2.0f;
	}
	g_pLTClient->AlignRotation(&rRot, &s_vF, &s_vU);
	return true;
}

bool P8VR_AimAngles(LTVector& v)
{
	if (!P8VR_Hands())
		return false;
	v.x = -(float)asin(s_vF.y > 1.0f ? 1.0f : s_vF.y < -1.0f ? -1.0f : s_vF.y);
	v.y = (float)atan2(s_vF.x, s_vF.z);
	return true;
}

// What goes with the scene: the dot where it points, and what stays before
// the eyes
static void SendGun()
{
	s_Gun.bDot = 0;
	if (!s_bView || !s_bHeld)
	{
		s_Gun.bOn = 0;
		plat_VRGun(&s_Gun, 0);
		return;
	}
	CWeaponModel* pWeapon = g_pGameClientShell->GetWeaponModel();
	if (Var(s_vtDot, 1.0f) > 0.0f && pWeapon && !pWeapon->IsDisabled() && !pWeapon->IsMeleeWeapon() && g_pInterfaceMgr->IsCrosshairOn())
	{
		LTRotation rRot;
		IntersectQuery q;
		IntersectInfo  i;
		HOBJECT hFilter[] = { g_pLTClient->GetClientObject(), g_pGameClientShell->GetMoveMgr()->GetObject(), LTNULL };
		P8VR_Aim(q.m_From, rRot);
		q.m_To = q.m_From + s_vF * 10000.0f;
		q.m_Flags = INTERSECT_OBJECTS | IGNORE_NONSOLID;
		q.m_FilterFn = ObjListFilterFn;
		q.m_pUserData = hFilter;
		LTVector vAt = q.m_To, vCam;
		if (g_pLTClient->IntersectSegment(&q, &i))
			vAt = i.m_Point;
		g_pLTClient->GetObjectPos(g_pGameClientShell->GetCamera(), &vCam);
		s_Gun.bDot = 1;
		s_Gun.Dot[0] = vAt.x;
		s_Gun.Dot[1] = vAt.y;
		s_Gun.Dot[2] = vAt.z;
		s_Gun.fDot = (vAt - vCam).Mag() * 0.006f * Var(s_vtDot, 1.0f);
	}
	g_pInterfaceMgr->P8VR_Overlays(s_Gun.hHead, 8);
	plat_VRGun(&s_Gun, -1);
}

void P8VR_Init()
{
	s_vtSize.Init(g_pLTClient, "VRGunSize", LTNULL, 1.0f);
	s_vtPitch.Init(g_pLTClient, "VRGunPitch", LTNULL, 0.0f);
	s_vtYaw.Init(g_pLTClient, "VRGunYaw", LTNULL, 0.0f);
	s_vtX.Init(g_pLTClient, "VRGunRight", LTNULL, 0.0f);
	s_vtY.Init(g_pLTClient, "VRGunUp", LTNULL, 0.0f);
	s_vtZ.Init(g_pLTClient, "VRGunForward", LTNULL, 0.0f);
	s_vtDot.Init(g_pLTClient, "VRAimDot", LTNULL, 1.0f);
	s_vtTwoHands.Init(g_pLTClient, "VRTwoHands", LTNULL, 1.0f);
	s_vtFlash.Init(g_pLTClient, "VRMuzzleFlash", LTNULL, 0.35f);
	s_vtCuff.Init(g_pLTClient, "VRCuff", LTNULL, 0.12f);
	s_vtScale.Init(g_pLTClient, "VRScale", LTNULL, 59.0f);
	s_vtSnap.Init(g_pLTClient, "VRSnapTurn", LTNULL, 45.0f);
	s_vtTurnSpeed.Init(g_pLTClient, "VRTurnSpeed", LTNULL, 140.0f);
}

bool P8VR_On()		{ return plat_VROn() != 0; }
bool P8VR_View()	{ return s_bView; }

void P8VR_Camera(LTVector& vPos)
{
	float p[7], fScale = Var(s_vtScale, 59.0f);
	int   nCentred = 0;

	s_bHead = false;
	if (!P8VR_On() || !OwnEyes() || !plat_VRHead(p, &nCentred))
		return;

	if (nCentred != s_nCentred)
	{
		// from here on this is where she stands
		s_nCentred = nCentred;
		s_fEyes = p[1];
		s_vOff.Init();
		memcpy(s_aLast, p, sizeof(s_aLast));
	}

	float dx = p[0] - s_aLast[0], dz = p[2] - s_aLast[2];
	memcpy(s_aLast, p, sizeof(s_aLast));

	// (farther than a head goes in a frame: the room was moved)
	if (dx * dx + dz * dz < 0.25f)
	{
		float c = (float)cos(s_fBody), s = (float)sin(s_fBody);
		s_vOff.x += (dx * c + dz * s) * fScale;
		s_vOff.z += (dz * c - dx * s) * fScale;
	}

	if (s_vOff.Mag() > c_fInside)
	{
		CMoveMgr* pMove = g_pGameClientShell->GetMoveMgr();
		HOBJECT   hObj = pMove->GetObject();
		LTVector  vFrom, vTo;

		if (g_pInterfaceMgr->AllowCameraMovement() && !pMove->IsBodyOnLadder())
		{
			g_pLTClient->GetObjectPos(hObj, &vFrom);
			vTo = vFrom + s_vOff;
			g_pLTClient->Physics()->MoveObject(hObj, &vTo, 0);
			g_pLTClient->GetObjectPos(hObj, &vTo);
			vTo -= vFrom;
			vPos += vTo;
			vTo.y = 0.0f;
			s_vOff -= vTo;
		}
		if (s_vOff.Mag() > c_fInside)
			s_vOff *= c_fInside / s_vOff.Mag();
	}

	float fUp = (p[1] - s_fEyes) * fScale;
	if (fUp > 12.0f)
		fUp = 12.0f;
	if (fUp < -70.0f)
		fUp = -70.0f;

	vPos += s_vOff;
	vPos.y += fUp;
	memcpy(s_aHead, p, sizeof(s_aHead));
	s_bHead = true;
}

bool P8VR_Look(LTFLOAT* pYaw, LTFLOAT* pPitch, float* pOffsets)
{
	float p[7];
	int   nCentred;

	if (!P8VR_On() || !OwnEyes() || !plat_VRHead(p, &nCentred))
	{
		s_bBody = false;
		return false;
	}

	// what else has turned her since: a loaded game, a key
	if (s_bBody)
		s_fBody += *pYaw - s_fLastYaw;
	else
		s_fBody = *pYaw - p[3];
	s_bBody = true;

	float fSnap = Var(s_vtSnap, 45.0f), fStick = p[5];
	if (fabs(p[6]) > fabs(fStick))
		fStick = 0.0f;					// (pushed up or down)
	if (fSnap > 0.0f)
	{
		if (!s_bTurned && fabs(fStick) > 0.7f)
		{
			s_fBody += DEG2RAD(fStick > 0.0f ? fSnap : -fSnap);
			s_bTurned = true;
		}
		else if (fabs(fStick) < 0.4f)
			s_bTurned = false;
	}
	else if (fabs(fStick) > 0.15f)
		s_fBody += fStick * DEG2RAD(Var(s_vtTurnSpeed, 140.0f)) * g_pGameClientShell->GetFrameTime();

	while (s_fBody > MATH_PI)
		s_fBody -= MATH_CIRCLE;
	while (s_fBody < -MATH_PI)
		s_fBody += MATH_CIRCLE;

	*pYaw = s_fLastYaw = s_fBody + p[3];
	*pPitch = p[4];
	return true;
}

void P8VR_BeginScene(HLOCALOBJ hCamera)
{
	bool bZoomed = g_pGameClientShell->IsZoomed() != 0;

	// a scope's picture, which the head aims, goes with the head
	plat_VRLock(bZoomed && OwnEyes());

	s_bView = P8VR_On() && s_bHead && s_bBody && !bZoomed && OwnEyes();
	SendGun();			// M-P8-02
	if (!s_bView)
		return;

	LTVector vPos;
	g_pLTClient->GetObjectPos(hCamera, &vPos);

	float p[8] = { vPos.x, vPos.y, vPos.z, s_aHead[0], s_aHead[1], s_aHead[2], s_fBody, Var(s_vtScale, 59.0f) };
	plat_VRScene(p);
}

bool P8VR_Fade(LTFLOAT fDark)
{
	if (!s_bView)
		return false;
	plat_VRFade(fDark);
	return true;
}

#endif // NOLF_NATIVE
