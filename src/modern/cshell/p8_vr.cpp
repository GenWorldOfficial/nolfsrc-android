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
//           the right stick, smoothly or in steps, and the head's turning
//           comes on top; she walks the way the head faces, as she does the
//           way the mouse looks.  Stepping about in the room moves the
//           camera, as far as it stays inside her; past that she steps too,
//           against walls as when she walks.
//
//           Everything that is not her own eyes -- menus, movies, cut-scenes,
//           a scope, a vehicle, her death -- is a flat picture before the
//           player.
//
//           M-P8-02 and M-P8-06: the weapon in the right hand, held by the
//           controller's grip, steadied by the left.  M-P8-07: and hung over
//           the shoulder or at the hip (p8_holster.cpp).  M-P8-08: its scope is
//           looked through as a real one; the left trigger zooms it.  M-P8-15:
//           the left hand has a weapon of its own (p8_second.cpp).
//
//           Native port only (NOLF_NATIVE).
//
// ----------------------------------------------------------------------- //

#include "stdafx.h"
#include "cshell/p8_vr.h"
#include "cshell/p5_bullettime.h"
#include "cshell/p5_kick.h"
#include "cshell/p5_seat.h"
#include "cshell/p8_drop.h"
#include "cshell/p8_fist.h"
#include "cshell/p8_holster.h"
#include "cshell/p8_knife.h"
#include "cshell/p8_litter.h"
#include "cshell/p8_reload.h"
#include "cshell/p8_ride.h"
#include "cshell/p8_second.h"
#include "cshell/p8_sounds.h"

#ifdef NOLF_NATIVE

#include "GameClientShell.h"
#include "InterfaceMgr.h"
#include "VehicleMgr.h"
#include "VarTrack.h"
#include "WeaponMgr.h"
#include "cshell/p7_rumble.h"
#include "cshell/p8_take.h"
#include "cshell/p6_tactical.h"
#include "cshell/p5_third.h"
#include "cshell/p5_hook.h"
#include "CommonUtilities.h"
#include "vrgun.h"

#include <math.h>
#include <string.h>

#include "ClientSoundMgr.h"

extern CGameClientShell* g_pGameClientShell;

extern "C" int  plat_VROn();						// native/plat/nolfplat_vr.cpp
extern "C" int  plat_VRHead(float* p, int* pRecentred);
extern "C" int  plat_VRKick();
extern "C" void plat_VROutside(int b);
extern "C" void plat_VRScene(const float* p);
extern "C" void plat_VRFade(float f);
extern "C" void plat_VRRoom(int b);
extern "C" int  plat_VRHands(void* p);
extern "C" void plat_VRWatch(int bOn, float fSize);
extern "C" void plat_VRGun(const void* p, int bLeftGrip);

namespace
{
	VarTrack	s_vtScale;			// units a metre
	VarTrack	s_vtSnap;			// degrees a turn; 0: smoothly
	VarTrack	s_vtClose;			// M-P8-27
	VarTrack	s_vtTakeDot;		// M-P8-12: how large the dot is on what the left hand would take
	VarTrack	s_vtTurnSpeed;		// degrees a second, smoothly

	const float	c_fSits = 0.12f;	// metres she sits higher than the flat view has it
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

	bool		s_bSeat;			// M-P5-44: she sits on something
	float		s_aSeat[3];			// ..the head, in the room, when she got on
	LTVector	s_vGripEye;			// (the same for the grips of the frame before)
	float		s_fGripTurn;
	LTVector	s_vSeatEye;			// ..and where the game has her eyes there
	float		s_fRideStick;
	int			s_nSeatCentred;

	float Var(VarTrack& vt, float fDefault) { return vt.IsInitted() ? vt.GetFloat() : fDefault; }
	// M-P8-22: the game's units in a metre of the room.  With 59 people are as
	// tall as they are; with fewer all is larger, her hands and guns with it
	const float	c_fLifeSize = 59.0f;
	float Units()
	{
		float f = Var(s_vtScale, c_fLifeSize / 1.1f);
		return f < 10.0f ? 10.0f : f;
	}

	// Whether she sees with her own eyes
	// (a text to read or an answer to give, while she stands there, too)
	bool FirstPerson()
	{
		if (!g_pGameClientShell || !g_pInterfaceMgr || !g_pGameClientShell->IsPlayerInWorld() ||
			g_pGameClientShell->IsUsingExternalCamera() ||
			g_pGameClientShell->IsPlayerDead() || !g_pGameClientShell->IsFirstPerson())
			return false;
		GameState e = g_pInterfaceMgr->GetGameState();
		return e == GS_PLAYING || e == GS_POPUP || e == GS_DIALOGUE || e == GS_MENU;
	}
	bool Rides()
	{
		CMoveMgr* pMove = g_pGameClientShell ? g_pGameClientShell->GetMoveMgr() : LTNULL;
		return pMove && pMove->GetVehicleMgr() && pMove->GetVehicleMgr()->IsVehiclePhysics();
	}
	bool OwnEyes()
	{
		CMoveMgr* pMove = FirstPerson() ? g_pGameClientShell->GetMoveMgr() : LTNULL;
		return pMove && pMove->GetObject() && (!Rides() || pMove->GetVehicleMgr()->Action());	// (M-P5-44)
	}
	// M-P5-44: she rides, and her hands are her own
	bool RidesFree()
	{
		return Rides() && g_pGameClientShell->GetMoveMgr()->GetVehicleMgr()->Action();
	}
}

// ----------------------------------------------------------------------- //
//
//	M-P8-02, M-P8-06: the weapon in the hand
//
//	The game draws the weapon, the hands on it and all that belongs to it in a
//	space of its own before the camera, 11 times smaller than life.  That space
//	is moved as a whole, so that the weapon's handle lies in the player's fist,
//	where the controller's does, and the barrel is square to it as a real one's
//	is.  The animations there swing the weapon about before the camera; in the
//	hand all but what moves on it is taken out: it goes where the hand goes.
//
// ----------------------------------------------------------------------- //

namespace
{
	const float	c_fLife = 11.0f;	// the hands of the models are then as large as hers, and so are the weapons
	const float	c_fPalm = 0.36f;	// from the wrist's joint to the palm's middle, in the models' units
	const float	c_fRake = 67.0f;	// degrees from a handle to the barrel; the weapons' own are 59 to 73

	// The weapons that have a handle and a barrel, measured on their models:
	// the joint that carries the weapon, its first two axes when that is held
	// straight, and from the joint, in its axes, the handle's middle where the
	// fist is around it, and the muzzle
	struct GunModel { const char* pModel; int nNode; float vX[3], vY[3], vHandle[3], vMuzzle[3]; };
	const GunModel c_Guns[] =
	{
		{ "Walther_pv", 45, { -1.000f, 0.000f, 0.000f }, { 0.000f, -1.000f, 0.000f }, { 0.001f, 0.193f, -0.172f }, { -0.001f, -0.274f, 1.029f } },
		{ "S&W_pv", 23, { 1.000f, 0.000f, 0.000f }, { 0.000f, -1.000f, 0.000f }, { -0.006f, 0.316f, 0.520f }, { 0.003f, -0.127f, -0.244f } },
		{ "AK47_pv", 12, { -1.000f, 0.000f, 0.000f }, { 0.000f, -1.000f, 0.000f }, { -0.000f, 0.973f, 0.608f }, { 0.001f, 0.482f, 4.095f } },
		{ "Sterling_pv", 23, { 1.000f, 0.000f, 0.000f }, { 0.000f, -1.000f, 0.000f }, { 0.001f, 0.211f, 0.514f }, { -0.005f, -0.211f, -1.378f } },
		{ "Contender_pv", 1, { 0.228f, -0.973f, -0.047f }, { -0.972f, -0.224f, -0.063f }, { 0.051f, 0.115f, -0.071f }, { -0.392f, -0.075f, -1.734f } },
		{ "M79_pv", 28, { -1.000f, 0.000f, 0.000f }, { 0.000f, -1.000f, 0.000f }, { 0.000f, 0.177f, -1.040f }, { -0.001f, -0.264f, 0.969f } },
		{ "crossbow_pv", 23, { -1.000f, 0.000f, 0.000f }, { 0.000f, -1.000f, 0.000f }, { 0.001f, 0.285f, -0.258f }, { -0.000f, -0.134f, 2.349f } },
		{ "Dragunov_pv", 1, { -1.000f, 0.000f, 0.000f }, { 0.000f, -1.000f, 0.000f }, { -0.000f, 0.129f, 0.019f }, { 0.000f, -0.369f, 4.331f } },
		{ "delisle_pv", 23, { -1.000f, 0.000f, 0.000f }, { 0.000f, -1.000f, 0.000f }, { 0.003f, 0.378f, -0.927f }, { 0.000f, -0.015f, 1.901f } },
		{ "luger_pv", 45, { -1.000f, 0.000f, 0.000f }, { 0.000f, -1.000f, 0.000f }, { -0.000f, 0.086f, -0.401f }, { -0.004f, -0.321f, 0.672f } },
		{ "speargun_pv", 1, { -1.000f, 0.000f, 0.000f }, { 0.000f, -1.000f, 0.000f }, { 0.002f, 0.227f, -0.041f }, { -0.000f, -0.345f, 3.191f } },
		{ "WaltherSMG_pv", 1, { -1.000f, 0.000f, 0.000f }, { 0.000f, -1.000f, 0.000f }, { -0.000f, -0.081f, -0.146f }, { -0.000f, -0.512f, 1.864f } },
		{ "lasergun_pv", 1, { -1.000f, 0.000f, 0.000f }, { 0.000f, -1.000f, 0.000f }, { -0.000f, 0.594f, -0.357f }, { -0.003f, 0.053f, 1.269f } },
		{ "SMGsky_pv", 1, { -1.000f, 0.000f, 0.000f }, { 0.000f, -1.000f, 0.000f }, { -0.048f, -0.298f, -0.084f }, { 0.002f, -0.511f, 1.864f } },
		{ "Spacelaser_pv", 1, { -1.000f, 0.000f, 0.000f }, { 0.000f, -1.000f, 0.000f }, { 0.000f, 0.606f, -0.360f }, { 0.001f, 0.052f, 1.270f } },
		{ "atomlaser2_pv", 1, { -1.000f, 0.000f, 0.000f }, { 0.000f, -1.000f, 0.000f }, { -0.000f, 0.605f, -0.360f }, { 0.001f, 0.016f, 1.436f } },
		{ "Atomlaser_pv", 1, { -1.000f, 0.000f, 0.000f }, { 0.000f, -1.000f, 0.000f }, { -0.000f, 0.605f, -0.360f }, { 0.001f, 0.016f, 1.436f } },
	};

	// The left hand under and around the right on a pistol, as she has it on the
	// revolver (on the others she shoots with one)
	const LTVector c_vOnGun(0.097f, -0.017f, -0.123f), c_vOnGunThumb(-0.838f, 0.141f, 0.528f), c_vOnGunFingers(0.428f, -0.428f, 0.795f);

	VarTrack	s_vtSize, s_vtPitch, s_vtYaw, s_vtX, s_vtY, s_vtZ, s_vtDot, s_vtTwoHands, s_vtSpread, s_vtLeftHolds, s_vtWatch, s_vtWatchSize, s_vtCuff, s_vtFlash;
	VarTrack	s_vtSteady, s_vtRecoil, s_vtDrop, s_vtToggle;
	VarTrack	s_vtScope, s_vtScopeBase, s_vtScopeMost, s_vtScopeSize, s_vtScopeReal;

	VRGun		s_Gun;
	bool		s_bHeld;			// this frame
	LTVector	s_vR, s_vU, s_vF;	// where it points: its axes in the world
	LTVector	s_vR1, s_vU1, s_vF1;	// and as it is seen, with its kick
	LTVector	s_vAt;				// where the fist is
	LTVector	s_vMuzzle;			// and the muzzle
	float		s_fScale;
	// From the space the game has it in, to the weapon held straight with its
	// handle at the origin
	LTVector	s_aHeld[3], s_vHeld;	// (rows)
	const GunModel* s_pGun;			// what is known of it
	bool		s_bGrip;			// both hands on it
	bool		s_bNear;			// the other could be
	bool		s_bHers;			// where the model has it
	bool		s_bLeftWas;			// its grip was squeezed already
	LTVector	s_vGripDir;			// from hand to hand then, in the weapon's axes
	char		s_szModel[64];
	bool		s_bRest;			// what follows is known: how it is held at rest
	float		s_fIdle;
	LTVector	s_vRestPalm, s_vRestLeft;	// the palms: from the model's place; from the handle
	LTVector	s_aRest[3];			// the right wrist's axes
	bool		s_bRestLeft;
	float		s_fReach;			// from the handle to the muzzle
	float		s_fKick;			// of the last shots

	// Held by the grip
	bool		s_bSqueezed;		// it is
	bool		s_bDrawn;			// it came into the hand by itself, and stays until it is first held
	bool		s_bEmpty;			// it was let go of
	float		s_fLastHeld;

	// M-P8-09: the left hand holds a long weapon by itself.  How it lies in that
	// hand is kept while both have it: the handle, forward and up in its axes
	bool		s_bLeftHas;
	LTVector	s_vLiesAt, s_vLiesF, s_vLiesU;
	bool		s_bLies;			// known
	// The right hand takes it back where it is: how it lies there, from that hand,
	// is kept for as long as the left one stays, and only then goes away
	float		s_fTakes;			// 1; to 0 when the left hand is off
	bool		s_bTakes;			// just now
	LTVector	s_vTakeAt, s_vTakeF, s_vTakeU;
	float		s_aGunAt[3];		// the handle, in the room
	VRHands		s_hNow;

	// M-P8-07: the weapons on her body
	float		s_fHeadYaw, s_fTorso;	// how head and trunk are turned, in the room
	int			s_nPlace, s_nWasPlace;	// at which of them the hand is
	int			s_nWant = -1;		// the weapon to change to, when it can be done
	bool		s_bFromPlace;		// the grip that is squeezed took one from there

	// M-P8-15: the left hand's own
	int			s_nLeftPlace;		// at which of the places on her it is
	bool		s_bLeftSqueezed;
	bool		s_bLeftLoose;		// there again after a menu: it stays until it is held once
	float		s_fLeftLast;
	int			s_nBack = -1;		// the right hand takes it: the weapon that is changed to
	bool		s_bStays;			// ..or it becomes the weapon where it is (M-P8-19)
	float		s_fBackBy;
	bool		s_bRegrip;			// ..and the left stays on it
	bool		s_bBelt;			// the right hand is at the belt

	// M-P8-08: its scope
	const float	c_fField = 0.36f;	// what is seen in it, zoomed: the tangent of half of that
	float		s_fTrigger;			// how far the left one is pulled
	float		s_fPulled;			// ..as the zoom goes
	float		s_fZoom = 1.0f;		// times
	float		s_fShotFar = 2000.0f;	// how far away what it points at is
	bool		s_bZoomSound;

	// How it pointed, in the room, without the hand's trembling
	LTVector	s_vSteadyF, s_vSteadyU, s_vSteadyR, s_vSteadyWas;
	bool		s_bSteady;
	float		s_aWas[3];			// the hand, and how it moves: units a second
	LTVector	s_vHandVel, s_vHandTurn;
	LTVector	s_aRawWas[3];		// how the weapon was turned in the room, untouched
	float		s_fFlick;			// how fast it is flicked to the right
	// How the left hand is drawn when it is not just where it is: on a pistol,
	// or on what it slides in and out.  From one to the other it moves
	enum Drawn { AS_IS, ON_GUN, ON_RAILS };
	int			s_nDrawn, s_nDrawnHand;
	float		s_fDrawn;			// 1 to 0: on its way
	P8Pose		s_Drawn, s_DrawnWas;
	float		s_aLeftWas[3];		// the other hand
	LTVector	s_vLeftVel, s_vLeftTurn, s_vLeftUp;	// (and which way its up was)
	bool		s_bAtHandle;		// the other hand is on the handle too, and not on the fore-end

	// M-P8-19: which hand has the weapon.  All that is said of the right hand
	// here is meant for that one, and of the left for the other: while the left
	// has it the room is seen in a mirror, from Hands() until it goes out into
	// the world (RoomDir, RoomPos, FromBody).  Places on her body are real ones
	int			s_nMain = 1;
	float		s_fEjects;				// M-P8-42: until when a press for the left hand's gun waits
	bool		s_bLeftUpper;
	float		s_fAlone;			// how long the other hand has had the only weapon
	struct Down { bool bDown; float fSince; };
	Down		s_aDown[2];			// the real hands' grips

	float Side() { return s_nMain ? 1.0f : -1.0f; }
	void Mirror(LTVector& v) { v.x = -v.x; }
	bool Hands(VRHands* p)
	{
		if (!plat_VRHands(p))
			return false;
		for (int i = 0; i < 2; i++)
			if (P8Ride_At(i))
				p->h[i].fGrip = 0.0f;	// (M-P5-44: that is for the handlebars)
		if (!s_nMain)
		{
			VRHands h = *p;
			for (int i = 0; i < 2; i++)
			{
				p->h[i] = h.h[1 - i];
				p->h[i].Pos[0] = -p->h[i].Pos[0];
				float* const aBoth[2] = { p->h[i].Aim, p->h[i].Grip };
				for (int k = 0; k < 2; k++)
					for (int j = 1; j < 3; j++)
					{
						aBoth[k][j] = -aBoth[k][j];
						aBoth[k][j * 3] = -aBoth[k][j * 3];
					}
			}
		}
		return true;
	}
	// For what has nothing to do with it
	struct Straight
	{
		int n;
		Straight() : n(s_nMain) { s_nMain = 1; }
		~Straight() { s_nMain = n; }
	};
	// from the head, metres: real
	LTVector FromHead(const float* p) { return LTVector(p[0] * Side() - s_aHead[0], p[1] - s_aHead[1], p[2] - s_aHead[2]); }

	// Whether the hands do what the hands do
	bool HandsOn()
	{
		return P8VR_On() && s_bHead && s_bBody && OwnEyes() && !g_pGameClientShell->IsZoomed();
	}

	// From the head's room into the world, as P8VR_BeginScene has it
	void RoomDir(const float* m, int nCol, LTVector& v)
	{
		float c = (float)cos(s_fBody), s = (float)sin(s_fBody);
		float x = m[nCol] * Side(), y = m[3 + nCol], z = m[6 + nCol];
		v.Init(x * c + z * s, y, -x * s + z * c);
	}
	void RoomPos(const float* p, LTVector& v)
	{
		float fScale = Units(), c = (float)cos(s_fBody), s = (float)sin(s_fBody);
		float x = (p[0] * Side() - s_aHead[0]) * fScale, y = (p[1] - s_aHead[1]) * fScale, z = (p[2] - s_aHead[2]) * fScale;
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
	// a joint's place, and its axes
	bool NodeAxes(HOBJECT hObj, int nNode, LTVector* a, LTVector& v)
	{
		LTransform tr;
		if (nNode < 0 || g_pModelLT->GetNodeTransform(hObj, (HMODELNODE)nNode, tr, LTTRUE) != LT_OK)
			return false;
		g_pMathLT->GetRotationVectors(tr.m_Rot, a[0], a[1], a[2]);
		v = tr.m_Pos;
		return true;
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
	const char* const c_RPoint[] = { "pointerR1", "pointerR11", "pointer5", "pointerR1_1", 0 };
	const char* const c_RPinky[] = { "pinkyR1", "pinky5", "pinkyR1_1", 0 };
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

	// M-P8-39: how a right hand lies, whatever is in it: along the fingers, from the
	// pointing to the little one, and out of its back; and the middle of what it is
	// around (mr_HandAt in render/mr_models.cpp)
	bool HandFrame(HOBJECT hObj, const int* pNodes, LTVector* h, LTVector& vPalm)
	{
		LTVector w, m, p1, p5;
		if (!NodePos(hObj, pNodes[1], w) || !NodePos(hObj, pNodes[2], m) || !NodePos(hObj, pNodes[3], p1) || !NodePos(hObj, pNodes[4], p5))
			return false;
		h[0] = m - w;
		h[1] = p5 - p1;
		if (h[0].Mag() < 0.01f)
			return false;
		h[0].Norm();
		h[1] -= h[0] * h[0].Dot(h[1]);
		if (h[1].Mag() < 0.01f)
			return false;
		h[1].Norm();
		h[2].Init(h[0].y * h[1].z - h[0].z * h[1].y, h[0].z * h[1].x - h[0].x * h[1].z, h[0].x * h[1].y - h[0].y * h[1].x);
		vPalm = w + (h[0] + h[1] * 0.3f - h[2] * 0.35f) * c_fPalm;
		return true;
	}
	// ..and how it is held: as the player's is, only bent up a little, as around a
	// weapon's handle.  The gadgets' own hands are as they looked well on a flat screen,
	// up to 118 degrees from there
	float		s_fTilt = 30.0f;
	void HandHeld(float fTilt, LTVector* t)
	{
		float a = DEG2RAD(c_fRake - Var(s_vtPitch, 0.0f) + fTilt), c = (float)cos(a), n = (float)sin(a);
		t[0].Init(0.0f, -c, n);
		t[1].Init(0.0f, -n, -c);
		t[2].Init(1.0f, 0.0f, 0.0f);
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

	// (LTVector::Cross is the other way about)
	LTVector Across(const LTVector& a, const LTVector& b)
	{
		return LTVector(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
	}
	LTVector Vec(const float* p) { return LTVector(p[0], p[1], p[2]); }
	LTVector Column(const float* m, int n) { return LTVector(m[n], m[3 + n], m[6 + n]); }
	LTVector FromBody(const LTVector& v)
	{
		float c = (float)cos(s_fBody), s = (float)sin(s_fBody);
		float x = v.x * Side();
		return LTVector(x * c + v.z * s, v.y, -x * s + v.z * c);
	}
	LTVector ToBody(const LTVector& v)
	{
		float c = (float)cos(s_fBody), s = (float)sin(s_fBody);
		return LTVector((v.x * c - v.z * s) * Side(), v.y, v.x * s + v.z * c);
	}
	LTVector Held(const LTVector& v)
	{
		return LTVector(s_aHeld[0].Dot(v), s_aHeld[1].Dot(v), s_aHeld[2].Dot(v)) + s_vHeld;
	}

	// s_aHeld, s_vHeld: a joint of the model (its axes are aNow, its place vNow)
	// is to have the axes aThen, and vHandle, from it, to be the origin
	void HoldBy(const LTVector* aNow, const LTVector& vNow, const LTVector* aThen, const LTVector& vHandle)
	{
		s_aHeld[0] = aNow[0] * aThen[0].x + aNow[1] * aThen[1].x + aNow[2] * aThen[2].x;
		s_aHeld[1] = aNow[0] * aThen[0].y + aNow[1] * aThen[1].y + aNow[2] * aThen[2].y;
		s_aHeld[2] = aNow[0] * aThen[0].z + aNow[1] * aThen[1].z + aNow[2] * aThen[2].z;
		s_vHeld.Init();
		s_vHeld = LTVector(0.0f, 0.0f, 0.0f) - Held(vNow + aNow[0] * vHandle.x + aNow[1] * vHandle.y + aNow[2] * vHandle.z);
	}

	// A hand trembles, and a barrel makes much of it.  What turns slowly is
	// smoothed; what turns fast is not, or it would lag (in the room's axes:
	// her body's turning is no trembling)
	void Steady(LTVector& vF, LTVector& vU, float fTime, bool bBoth)
	{
		float fHow = Var(s_vtSteady, 1.0f) * (1.0f + 1.3f * s_fPulled);		// (zoomed, the more)
		if (!s_bSteady || fHow <= 0.0f || fTime <= 0.0f || fTime > 0.2f)
		{
			s_vSteadyF = s_vSteadyWas = vF;
			s_vSteadyU = vU;
			s_bSteady = true;
			return;
		}
		float fSpeed = (vF - s_vSteadyWas).Mag() / fTime;		// radians a second
		s_vSteadyWas = vF;
		float fOften = (bBoth ? 1.6f : 3.2f) / fHow + fSpeed * (bBoth ? 9.0f : 14.0f);
		float f = 1.0f - (float)exp(-6.2832f * fOften * fTime);
		s_vSteadyF += (vF - s_vSteadyF) * f;
		s_vSteadyU += (vU - s_vSteadyU) * f;
		s_vSteadyF.Norm();
		s_vSteadyU -= s_vSteadyF * s_vSteadyU.Dot(s_vSteadyF);
		s_vSteadyU.Norm();
		vF = s_vSteadyF;
		vU = s_vSteadyU;
	}

	void Buzz(int nHand, float f, int nMs) { P7Rumble_Hand(P8VR_Hand(nHand), f, nMs); }

	// From her trunk, in metres, into the room; and back
	LTVector FromTorso(const LTVector& v)
	{
		float c = (float)cos(s_fTorso), s = (float)sin(s_fTorso);
		return LTVector(v.x * c + v.z * s, v.y, -v.x * s + v.z * c);
	}
	LTVector ToTorso(const LTVector& v)
	{
		float c = (float)cos(s_fTorso), s = (float)sin(s_fTorso);
		return LTVector(v.x * c - v.z * s, v.y, v.x * s + v.z * c);
	}
	// The trunk comes after the head, which looks about by itself: down at
	// the hip, too
	void Torso(float fTime)
	{
		float f = s_fHeadYaw - s_fTorso;
		while (f > MATH_PI)	 f -= MATH_CIRCLE;
		while (f < -MATH_PI) f += MATH_CIRCLE;
		const float fMost = 0.7f;				// 40 degrees
		if (f > fMost)		 s_fTorso += f - fMost;
		else if (f < -fMost) s_fTorso += f + fMost;
		f = f > fMost ? fMost : f < -fMost ? -fMost : f;
		s_fTorso += f * (1.0f - (float)exp(-0.8f * fTime));
	}
	// A hand as it is held, for the renderer: columns along the fingers, from
	// the pointing to the little one, and its middle, in the world
	void Columns(const P8Pose& p, float* pOut)
	{
		const LTVector &x = s_vR1, &y = s_vU1, &z = s_vF1;
		LTVector vFing = x * p.vFingers.x + y * p.vFingers.y + z * p.vFingers.z;
		LTVector vDown = x * -p.vThumb.x - y * p.vThumb.y - z * p.vThumb.z;
		LTVector vPalm = s_vAt + (x * p.vAt.x + y * p.vAt.y + z * p.vAt.z) * s_fScale;
		const LTVector* aCol[4] = { &vFing, &vDown, LTNULL, &vPalm };
		for (int c = 0; c < 4; c++)
			if (aCol[c])
			{
				pOut[c] = aCol[c]->x;
				pOut[4 + c] = aCol[c]->y;
				pOut[8 + c] = aCol[c]->z;
			}
	}
	bool Places(WEAPON* pWeapon, bool bPressed, bool bLets);

	// M-P8-15: where the left hand's weapon has its handle, in the room, and how
	// it points: as it lies there, or in the fist as the right one's does
	void SecondAt(const VRHands& h, float fTime, float* pAt, LTVector& vF, LTVector& vU)
	{
		LTVector a[3] = { Column(h.h[0].Grip, 0), Column(h.h[0].Grip, 1), Column(h.h[0].Grip, 2) };
		const P8Lies& l = P8Second_Lies();
		LTVector vAt = a[0] * l.vAt.x + a[1] * l.vAt.y + a[2] * l.vAt.z;
		LTVector vLF = a[0] * l.vF.x + a[1] * l.vF.y + a[2] * l.vF.z, vLU = a[0] * l.vU.x + a[1] * l.vU.y + a[2] * l.vU.z;
		if (P8Second_Long())
		{
			vF = vLF;
			vU = vLU;
		}
		else
		{
			float fRake = DEG2RAD(c_fRake - Var(s_vtPitch, 0.0f)), f = P8Second_From(fTime);
			vF = a[2] * (float)cos(fRake) - a[1] * (float)sin(fRake);
			vU = a[2] * (float)sin(fRake) + a[1] * (float)cos(fRake);
			LTVector vR = Across(vU, vF);
			Spin(vF, vR, -Var(s_vtYaw, 0.0f));	// (M-P8-32: as the right one's, the other way)
			vF += (vLF - vF) * f;
			vU += (vLU - vU) * f;
			vAt *= f;
		}
		vF.Norm();
		vU -= vF * vU.Dot(vF);
		vU.Norm();
		pAt[0] = h.h[0].Pos[0] + vAt.x;
		pAt[1] = h.h[0].Pos[1] + vAt.y;
		pAt[2] = h.h[0].Pos[2] + vAt.z;
	}
	// The weapon as it is now goes to the left hand, which is on it
	void Pass(WEAPON* pWeapon, bool bLong)
	{
		CWeaponModel* pModel = g_pGameClientShell->GetWeaponModel();
		LTVector a[3] = { Column(s_hNow.h[0].Grip, 0), Column(s_hNow.h[0].Grip, 1), Column(s_hNow.h[0].Grip, 2) };
		LTVector d(s_aGunAt[0] - s_hNow.h[0].Pos[0], s_aGunAt[1] - s_hNow.h[0].Pos[1], s_aGunAt[2] - s_hNow.h[0].Pos[2]);
		P8Lies   l;
		l.vAt.Init(d.Dot(a[0]), d.Dot(a[1]), d.Dot(a[2]));
		l.vF.Init(s_vSteadyF.Dot(a[0]), s_vSteadyF.Dot(a[1]), s_vSteadyF.Dot(a[2]));
		l.vU.Init(s_vSteadyU.Dot(a[0]), s_vSteadyU.Dot(a[1]), s_vSteadyU.Dot(a[2]));
		P8Second_Take(pWeapon->nId, pModel->GetAmmoId(), pModel->GetAmmoInClip(), bLong, l, 1.0f);
		s_bLeftSqueezed = true;
		s_bEmpty = true;
		s_bGrip = s_bLeftHas = s_bLies = s_bRegrip = false;
		s_fTakes = 0.0f;
		Buzz(1, 0.25f, 25);
		Buzz(0, 0.5f, 35);
	}
	// ..and to the right one, which is at its handle
	bool Catch()
	{
		if (!P8Second_On() || s_nBack >= 0 || !s_hNow.h[0].bKnown)
			return false;
		float    p[3];
		LTVector vF, vU;
		SecondAt(s_hNow, 0.0f, p, vF, vU);
		LTVector d(p[0] - s_hNow.h[1].Pos[0], p[1] - s_hNow.h[1].Pos[1], p[2] - s_hNow.h[1].Pos[2]);
		if (d.Mag() > 0.14f)
			return false;
		s_nBack = s_nWant = P8Second_Id();
		s_bStays = false;
		s_fBackBy = g_pLTClient->GetTime() + 1.0f;
		s_bFromPlace = true;
		Buzz(1, 0.6f, 40);
		return true;
	}
	// The change is done: it has it, with the rounds that are in it
	void Caught()
	{
		g_pGameClientShell->GetWeaponModel()->P8SetClip(P8Second_Clip());
		P8Drop_End();
		s_bEmpty = false;
		s_bDrawn = !s_bSqueezed;
		s_fKick = 0.0f;
		if (s_bStays && !s_bSqueezed)
			s_bDrawn = false;		// (let go of meanwhile)
		s_bStays = false;
		if (P8Second_Long())
		{
			const P8Lies& l = P8Second_Lies();
			s_vLiesAt = l.vAt;
			s_vLiesF = l.vF;
			s_vLiesU = l.vU;
			s_bTakes = s_bRegrip = true;
			s_fTakes = 1.0f;
		}
		P8Second_End();
		s_nBack = -1;
	}

	void LetGo(WEAPON* pWeapon, const LTVector& vHand, const LTVector& vTurn)
	{
		LTVector vVel;
		s_bEmpty = true;
		s_fTakes = 0.0f;
		g_pLTClient->Physics()->GetVelocity(g_pGameClientShell->GetMoveMgr()->GetObject(), &vVel);
		P8Drop_Start(pWeapon, s_vAt, Across(s_vU, s_vF), s_vU, s_vF, vHand * 1.2f + vVel, vTurn, s_fReach);
		Buzz(1, 0.25f, 25);
	}

	// The grip holds it, and lets go of it
	void Grip(WEAPON* pWeapon, float fGrip, bool bAnew)
	{
		bool bWas = s_bSqueezed;
		s_bSqueezed = fGrip > (s_bSqueezed && (!bAnew || s_bLeftHas) ? 0.25f : 0.6f);
		// (a hitch, as when the game is saved, takes nothing out of the left hand)
		if (bAnew && !(s_bLeftHas && s_hNow.h[0].bKnown && s_hNow.h[0].fGrip > 0.3f))
		{
			// drawn, or there again after a menu: it is in the hand, held or not
			P8Drop_End();
			s_bEmpty = s_bLeftHas = s_bLies = s_bTakes = false;
			s_fTakes = 0.0f;
			s_bDrawn = !s_bSqueezed;
			// (M-P8-26: nothing comes into a hand that has the knife, such as what she has just picked up)
			if (P8Knife_In(P8VR_Hand(1)))
				s_bEmpty = s_pGun != LTNULL, s_bDrawn = false;
			return;
		}
		bool bPressed = s_bSqueezed && !bWas, bToggle = Var(s_vtToggle, 0.0f) != 0.0f;
		if (s_bLeftHas)
		{
			if (s_hNow.h[0].bKnown && s_hNow.h[0].fGrip < 0.3f)
			{
				s_bLeftHas = s_bGrip = false;
				LetGo(pWeapon, s_vLeftVel, s_vLeftTurn);
			}
			else if (bPressed)
			{
				// its handle again, if nothing else there is nearer
				const float* p = s_hNow.h[1].Pos;
				LTVector d(p[0] - s_aGunAt[0], p[1] - s_aGunAt[1], p[2] - s_aGunAt[2]);
				LTVector v(d.Dot(s_vSteadyR), d.Dot(s_vSteadyU), d.Dot(s_vSteadyF));
				if (d.Mag() < 0.14f && d.Mag() <= P8Reload_Near(v * (Units() / s_fScale)))
				{
					s_bLeftHas = s_bDrawn = false;
					s_fTakes = 1.0f;
					s_bTakes = true;
					Buzz(1, 0.6f, 40);
				}
				else if (P8Second_Can() && s_nPlace != P8H_NONE && s_nWant < 0 && !P8Reload_Busy() &&
						 P8Holster_Has(s_nPlace) != WMGR_INVALID_ID)
				{
					// M-P8-15: a pistol, while the left one keeps this
					int nHas = P8Holster_Has(s_nPlace);
					Pass(pWeapon, true);
					s_nWant = nHas;
					s_bFromPlace = true;
					Buzz(1, 0.6f, 40);
				}
			}
			return;
		}
		if (!s_bSqueezed)
			s_bFromPlace = false;
		if (bPressed && (s_bEmpty || !s_pGun) && s_nWant < 0 && !P8Fist_Holds(P8VR_Hand(1)) && Catch())
			return;				// M-P8-15
		if (Places(pWeapon, bPressed, s_pGun && !s_bEmpty && (bToggle ? bPressed : bWas && !s_bSqueezed)))
			return;				// M-P8-07
		if (!s_pGun || !pWeapon->szHHModel[0] || Var(s_vtDrop, 1.0f) == 0.0f)
		{
			s_bEmpty = false;
			return;
		}

		if (s_bEmpty && (P8Fist_Holds(P8VR_Hand(1)) || (bPressed && P8Fist_Take(P8VR_Hand(1), s_vAt))))
			return;				// M-P8-04: a body, not the weapon
		if (bPressed && s_bEmpty && P8Drop_Flies(0))
			return;				// M-P8-19: it is in the air: it is caught there, or not
		if (bPressed && s_bEmpty)
		{
			P8Drop_End();
			s_bEmpty = false;
			s_fKick = 0.0f;
			Buzz(1, 0.6f, 40);
			if (pWeapon->szSelectSound[0])
				g_pClientSoundMgr->PlaySoundFromPos(s_vAt, pWeapon->szSelectSound, 600.0f, SOUNDPRIORITY_PLAYER_MEDIUM);
			return;
		}
		if (bPressed)
			s_bDrawn = false;
		if (!s_bEmpty && (bToggle ? bPressed : !s_bSqueezed && !s_bDrawn))
		{
			if (s_bGrip && s_bLies && s_hNow.h[0].bKnown && Var(s_vtLeftHolds, 1.0f) != 0.0f)
			{
				s_bLeftHas = true;			// the other one has it
				s_fTakes = 0.0f;
				Buzz(1, 0.25f, 25);
				Buzz(0, 0.4f, 30);
				return;
			}
			s_bGrip = false;
			LetGo(pWeapon, s_vHandVel, s_vHandTurn);
		}
	}
	// How the weapon lies in the hand that has it, in the room
	void Raw(const VRHands& h, LTVector& vR, LTVector& vU, LTVector& vF)
	{
		LTVector vBack = Column(h.h[1].Grip, 1), vUp = Column(h.h[1].Grip, 2);
		float    fRake = DEG2RAD(c_fRake - Var(s_vtPitch, 0.0f));
		vR = Column(h.h[1].Grip, 0);
		vF = vUp * (float)cos(fRake) - vBack * (float)sin(fRake);
		vU = vUp * (float)sin(fRake) + vBack * (float)cos(fRake);
		Spin(vF, vR, Var(s_vtYaw, 0.0f));
	}

	// M-P8-19: the other hand is the one with the weapon from here on
	void Flip(VRHands& h)
	{
		s_nMain = 1 - s_nMain;
		LTVector* const aAll[] = { &s_vSteadyF, &s_vSteadyU, &s_vSteadyR, &s_vSteadyWas, &s_aRawWas[0], &s_aRawWas[1], &s_aRawWas[2] };
		for (int i = 0; i < (int)(sizeof(aAll) / sizeof(aAll[0])); i++)
			Mirror(*aAll[i]);
		for (int i = 0; i < 3; i++)
		{
			float f = s_aWas[i];
			s_aWas[i] = i ? s_aLeftWas[i] : -s_aLeftWas[i];
			s_aLeftWas[i] = i ? f : -f;
		}
		s_aGunAt[0] = -s_aGunAt[0];
		LTVector v = s_vHandVel;
		s_vHandVel = s_vLeftVel;
		s_vLeftVel = v;
		s_vHandTurn = s_vLeftTurn;
		s_vLeftTurn.Init();
		bool b = s_bSqueezed;
		s_bSqueezed = s_aDown[P8VR_Hand(1)].bDown;
		s_bLeftSqueezed = s_bLeftWas = b;
		s_bGrip = s_bNear = s_bLeftHas = s_bLies = s_bTakes = s_bRegrip = s_bAtHandle = s_bFromPlace = s_bLeftLoose = false;
		s_fTakes = s_fFlick = s_fKick = s_fDrawn = s_fAlone = 0.0f;
		s_nPlace = s_nWasPlace = s_nLeftPlace = P8H_NONE;
		s_nDrawn = AS_IS;
		s_nDrawnHand = 0;
		s_Gun.fLeft = 1.0f;
		s_Gun.fRight = 0.0f;
		Hands(&h);
		s_vLeftUp = Column(h.h[0].Grip, 2);
	}

	// It comes into the hand from where it is: from the fist, metres, in the
	// room as that hand has it, and which way it points
	void Comes(const VRHands& h, LTVector d, const LTVector& vF, const LTVector& vU)
	{
		LTVector a[3];
		Raw(h, a[0], a[1], a[2]);
		if (d.Mag() > 0.35f)
			d *= 0.35f / d.Mag();
		s_vTakeAt.Init(d.Dot(a[0]), d.Dot(a[1]), d.Dot(a[2]));
		s_vTakeF.Init(vF.Dot(a[0]), vF.Dot(a[1]), vF.Dot(a[2]));
		s_vTakeU.Init(vU.Dot(a[0]), vU.Dot(a[1]), vU.Dot(a[2]));
		if (s_vTakeF.z < -0.3f || s_vTakeU.y < -0.6f)	// (head over heels: it is turned already)
		{
			s_vTakeF.Init(0.0f, 0.0f, 1.0f);
			s_vTakeU.Init(0.0f, 1.0f, 0.0f);
		}
		s_fTakes = 1.0f;
		s_bTakes = s_bRegrip = false;
		s_bEmpty = s_bDrawn = false;
		s_bSqueezed = true;
		s_bSteady = false;
		s_fKick = 0.0f;
		Buzz(1, 0.6f, 40);
	}

	// Whether what lies there or flies, 0 the weapon, 1 the other one, is within
	// a hand's reach: how far, metres
	float DropFar(int nDrop, const float* pHand)
	{
		LTVector v;
		if (!P8Drop_Has(nDrop))
			return 1000.0f;
		RoomPos(pHand, v);
		return P8Drop_Far(nDrop, v) / Units();
	}
	float DropReach(int nDrop) { return P8Drop_Flies(nDrop) ? 0.32f : 0.26f; }

	// M-P8-19: a weapon belongs to the hand that has it, whichever that is.
	// Before anything else is made of this frame's hands: who has it now
	void Who(WEAPON* pWeapon, VRHands& h, bool bMelee)
	{
		const float fNow = g_pLTClient->GetTime(), fTime = g_pGameClientShell->GetFrameTime();
		const bool  bToggle = Var(s_vtToggle, 0.0f) != 0.0f;
		bool aPress[2], aLet[2];			// (real hands)
		for (int i = 0; i < 2; i++)
		{
			const auto& hand = h.h[P8VR_Hand(i)];
			Down& d = s_aDown[i];
			bool  bWas = d.bDown;
			d.bDown = hand.bKnown && hand.fGrip > (bWas ? 0.25f : 0.6f);
			aPress[i] = d.bDown && !bWas;
			aLet[i] = !d.bDown && bWas;
			if (aPress[i] || fNow < d.fSince)
				d.fSince = fNow;
		}
		if (Var(s_vtDrop, 1.0f) == 0.0f)
			return;

		// the other hand's own has become the weapon
		if (s_nBack >= 0 && s_bStays && pWeapon->nId == s_nBack && P8Second_On())
		{
			Flip(h);
			return;
		}
		if (s_nWant >= 0 || s_nBack >= 0)
			return;

		const int  m = s_nMain, o = 1 - m;
		const bool bHas = !bMelee && !s_bEmpty, bGun = s_pGun && bHas;
		const auto& other = h.h[0];
		LTVector   a[3] = { Column(other.Grip, 0), Column(other.Grip, 1), Column(other.Grip, 2) };

		// Held by its fore-end alone: that hand's trigger brings the handle into it
		if (s_bLeftHas && bGun && other.bKnown && other.fTrigger > 0.6f && !P8Reload_Busy())
		{
			LTVector d = a[0] * s_vLiesAt.x + a[1] * s_vLiesAt.y + a[2] * s_vLiesAt.z;
			LTVector vF = a[0] * s_vLiesF.x + a[1] * s_vLiesF.y + a[2] * s_vLiesF.z, vU = a[0] * s_vLiesU.x + a[1] * s_vLiesU.y + a[2] * s_vLiesU.z;
			Mirror(d);
			Mirror(vF);
			Mirror(vU);
			Flip(h);
			Comes(h, d, vF, vU);
			P8Sound_Play(pWeapon, P8S_GRIP, s_vAt);			// M-P8-28
			return;
		}
		// Both are on the handle, and the one lets go: the other has it
		if (bGun && s_bGrip && !s_bLeftHas && !s_bLies && other.bKnown && other.fGrip > 0.4f && (bToggle ? aPress[m] : aLet[m] && !s_bDrawn))
		{
			LTVector d(s_aGunAt[0] - other.Pos[0], s_aGunAt[1] - other.Pos[1], s_aGunAt[2] - other.Pos[2]), vF = s_vSteadyF, vU = s_vSteadyU;
			Mirror(d);
			Mirror(vF);
			Mirror(vU);
			Flip(h);
			Comes(h, d, vF, vU);
			P8Sound_Play(pWeapon, P8S_GRIP, s_vAt);
			return;
		}

		// A hand that is empty and closes, or has just closed, takes what is there
		const bool bOtherFull = P8Second_On() || s_bLeftHas || s_bGrip || P8Reload_Busy() || P8Fist_Holds(o);
		static bool s_aFelt[2];
		for (int k = 0; k < 2; k++)
		{
			const int   i = k ? o : m;
			const auto& hand = h.h[k ? 0 : 1];
			if (!hand.bKnown || (k ? bOtherFull : bHas || s_bLeftHas || P8Fist_Holds(m)))
			{
				s_aFelt[i] = true;
				continue;
			}
			float aFar[2] = { s_bEmpty ? DropFar(0, hand.Pos) : 1000.0f, P8Second_Can() && !P8Second_On() ? DropFar(1, hand.Pos) : 1000.0f };
			int   n = aFar[1] < aFar[0];
			bool  bNear = aFar[n] < DropReach(n);
			if (bNear && !s_aFelt[i] && !s_aDown[i].bDown)
				Buzz(k ? 0 : 1, 0.2f, 15);		// (it is there)
			s_aFelt[i] = bNear;
			if (!bNear || !(aPress[i] || (s_aDown[i].bDown && P8Drop_Flies(n) && fNow - s_aDown[i].fSince < 0.35f)))
				continue;

			LTVector vAt, vF, vU, vHand;
			P8Drop_Where(n, vAt, vF, vU);
			if (n)
			{
				// the other one: it stays that, in the hand that is not the weapon's
				int nId, nAmmo, nClip;
				P8Drop_Rounds(nId, nAmmo, nClip);
				P8Drop_Left(true);
				CPlayerStats* pStats = g_pGameClientShell->GetPlayerStats();
				if (nId == WMGR_INVALID_ID || !pStats || !pStats->HaveWeapon((uint8)nId))
					continue;
				if (!k)
					Flip(h);
				const auto& to = h.h[0];
				LTVector b[3] = { Column(to.Grip, 0), Column(to.Grip, 1), Column(to.Grip, 2) }, d;
				P8Lies   l;
				RoomPos(to.Pos, vHand);
				d = ToBody(vAt - vHand) * (1.0f / Units());
				vF = ToBody(vF);
				vU = ToBody(vU);
				l.vAt.Init(d.Dot(b[0]), d.Dot(b[1]), d.Dot(b[2]));
				l.vF.Init(vF.Dot(b[0]), vF.Dot(b[1]), vF.Dot(b[2]));
				l.vU.Init(vU.Dot(b[0]), vU.Dot(b[1]), vU.Dot(b[2]));
				P8Second_Take(nId, nAmmo, nClip, false, l, 1.0f);
				s_bLeftSqueezed = true;
				s_bLeftLoose = false;
				s_fAlone = 0.0f;
				Buzz(0, 0.6f, 40);
			}
			else
			{
				if (k)
					Flip(h);
				RoomPos(h.h[1].Pos, vHand);
				Comes(h, ToBody(vAt - vHand) * (1.0f / Units()), ToBody(vF), ToBody(vU));
				P8Drop_End();
			}
			if (pWeapon->szSelectSound[0])
				g_pClientSoundMgr->PlaySoundFromPos(vAt, pWeapon->szSelectSound, 600.0f, SOUNDPRIORITY_PLAYER_MEDIUM, 0, 70);
			return;
		}

		// The other hand at a place on her, or anywhere while the weapon lies
		// about: what the first would get there it gets
		if (!bHas && !bOtherFull && aPress[o])
		{
			LTVector vHand;
			RoomPos(other.Pos, vHand);
			int  nPlace = P8Holster_At(ToTorso(FromHead(other.Pos)), s_fEyes);
			bool bPlace = nPlace != P8H_NONE && P8Holster_Has(nPlace) != WMGR_INVALID_ID;
			if (bPlace || (s_bEmpty && s_pGun && !P8Drop_Flies(0) && !P8Fist_Near(vHand)))
			{
				Flip(h);
				s_bSqueezed = false;			// (it is only now: Grip)
				return;
			}
		}

		// The other hand's is the only one she has in hand: it becomes the
		// weapon, for the free hand to load and to steady
		if (P8Second_On() && !P8Second_Long() && !bHas && !s_bLeftHas && s_aDown[o].bDown && !P8Drop_Flies(0) && !P8Second_Busy())
		{
			s_fAlone += fTime;
			if (s_fAlone > (P8Drop_Has(0) ? 1.5f : 0.5f))
			{
				CWeaponModel* pModel = g_pGameClientShell->GetWeaponModel();
				s_fAlone = 0.0f;
				if (s_bEmpty && P8Drop_Has(0))
					P8Drop_Other(pWeapon->nId, pModel->GetAmmoId(), pModel->GetAmmoInClip());
				s_nBack = s_nWant = P8Second_Id();
				s_bStays = true;
				s_fBackBy = fNow + 1.5f;
			}
		}
		else
			s_fAlone = 0.0f;
	}
}

// M-P5-44: whether that real hand has nothing else to do than to hold on
static bool MayRide(int nHand)
{
	if (P8Ride_Holds(nHand))
		return true;
	if (P8Fist_Holds(nHand) || P8VR_HandGun(nHand) || P8Knife_Has(nHand))
		return false;
	return nHand == P8VR_Hand(1) || !(s_bGrip || P8Reload_Busy());
}

// M-P8-16
bool P8VR_HeldBy(HOBJECT hObj, const char* pModel, LTVector* pRows, LTVector& vTo)
{
	const char* pName = strrchr(pModel, '\\');
	pName = pName ? pName + 1 : pModel;
	for (int i = 0; i < (int)(sizeof(c_Guns) / sizeof(c_Guns[0])); i++)
	{
		const GunModel& g = c_Guns[i];
		LTVector a[3], v;
		if (_strnicmp(pName, g.pModel, strlen(g.pModel)) != 0 || pName[strlen(g.pModel)] != '.' || !NodeAxes(hObj, g.nNode, a, v))
			continue;
		LTVector x = Vec(g.vX), y = Vec(g.vY), z = Across(x, y), h = v + a[0] * g.vHandle[0] + a[1] * g.vHandle[1] + a[2] * g.vHandle[2];
		pRows[0] = a[0] * x.x + a[1] * y.x + a[2] * z.x;
		pRows[1] = a[0] * x.y + a[1] * y.y + a[2] * z.y;
		pRows[2] = a[0] * x.z + a[1] * y.z + a[2] * z.z;
		vTo.Init(-pRows[0].Dot(h), -pRows[1].Dot(h), -pRows[2].Dot(h));
		return true;
	}
	return false;
}

// M-P8-39
float P8VR_Scale() { float f = c_fLife * Var(s_vtSize, 1.0f); return f < 1.0f ? 1.0f : f; }
void P8VR_Wrists(HOBJECT hObj, int* pTwo)
{
	pTwo[0] = Node(hObj, c_LWrist);
	pTwo[1] = Node(hObj, c_RWrist);
}

// M-P8-07: how long it is, for where it belongs
float P8VR_Length(const WEAPON* pWeapon)
{
	const char* pName = pWeapon ? strrchr(pWeapon->szPVModel, '\\') : LTNULL;
	pName = pName ? pName + 1 : pWeapon ? pWeapon->szPVModel : "";
	if (pWeapon && pWeapon->szHHModel[0])
		for (int i = 0; i < (int)(sizeof(c_Guns) / sizeof(c_Guns[0])); i++)
			if (_strnicmp(pName, c_Guns[i].pModel, strlen(c_Guns[i].pModel)) == 0 && pName[strlen(c_Guns[i].pModel)] == '.')
				return (Vec(c_Guns[i].vMuzzle) - Vec(c_Guns[i].vHandle)).Mag();
	return 0.0f;
}

namespace
{
	// A weapon that is let go of at its place hangs there; a hand without one
	// takes what does.  The change itself waits for the next frame: this is in
	// the middle of the weapon's own
	bool Places(WEAPON* pWeapon, bool bPressed, bool bLets)
	{
		if (s_nWant >= 0)
			return true;
		int  nHas = P8Holster_Has(s_nPlace);
		bool bHand = s_bEmpty || !s_pGun, bFits = !bHand && s_nPlace && P8Holster_For(pWeapon) == (s_nPlace == P8H_LEFT ? P8H_HIP : s_nPlace);
		if (s_nPlace && s_nPlace != s_nWasPlace && !P8Fist_Holds(P8VR_Hand(1)) && (bHand ? nHas != WMGR_INVALID_ID && !s_bSqueezed : bFits))
			Buzz(1, 0.25f, 20);
		s_nWasPlace = s_nPlace;

		if (bLets && bFits)
		{
			P8Holster_Put(s_nPlace, pWeapon->nId);
			s_nWant = g_pGameClientShell->GetWeaponModel()->P8Melee();
			s_bEmpty = true;			// (from now on)
			s_bGrip = false;
			Buzz(1, 0.5f, 35);
			P8Sound_Away(pWeapon, s_vAt);			// M-P8-28
			return true;
		}
		if (!bPressed || !bHand || nHas == WMGR_INVALID_ID || P8Fist_Holds(P8VR_Hand(1)))
			return false;
		s_bFromPlace = true;
		Buzz(1, 0.6f, 40);
		P8Sound_Draw(g_pWeaponMgr->GetWeapon((uint8)nHas), s_vAt, nHas == pWeapon->nId);		// M-P8-28
		if (nHas != pWeapon->nId)
		{
			s_nWant = nHas;
			return true;
		}
		P8Drop_End();
		s_bEmpty = s_bDrawn = false;
		s_fKick = 0.0f;
		return true;
	}

	void ShowPlaces(bool bShow)
	{
		Straight straight;
		WEAPON* pNow = g_pGameClientShell->GetWeaponModel()->GetWeapon();
		for (int i = P8H_NONE + 1; i < P8H_NUM; i++)
		{
			int nId = bShow ? P8Holster_Has(i) : WMGR_INVALID_ID;
			// (not the one that is in the hand, or lies where it fell)
			if (nId == WMGR_INVALID_ID || (pNow && pNow->nId == nId && s_nWant < 0 && i != P8H_LEFT) || (P8Drop_Has(1) && P8Drop_Id() == nId && nId != P8Second_Id()))
			{
				P8Holster_Hide(i);
				continue;
			}
			LTVector vAt, vF, vU, vW;
			P8Holster_Place(i, s_fEyes, vAt, vF, vU);
			vAt = FromTorso(vAt);
			float aAt[3] = { s_aHead[0] + vAt.x, s_aHead[1] + vAt.y, s_aHead[2] + vAt.z };
			RoomPos(aAt, vW);
			vF = FromBody(FromTorso(vF));
			vU = FromBody(FromTorso(vU));
			P8Holster_Show(i, nId, vW, vF, Across(vU, vF), P8VR_Length(g_pWeaponMgr->GetWeapon(nId)) * c_fLife * Var(s_vtSize, 1.0f));
		}
	}
}

void P8VR_Mounted(HOBJECT hSilencer, HOBJECT hLaser, HOBJECT hScope)
{
	s_Gun.hOn[0] = (unsigned int)(size_t)hSilencer;
	s_Gun.hOn[1] = (unsigned int)(size_t)hLaser;
	s_Gun.hOn[2] = (unsigned int)(size_t)hScope;
}

// M-P8-02: the P38's sits crooked on it (2.7 degrees up, 1 to the side), which
// nobody sees who looks along it from behind.  Straight, and in the barrel's line
void P8VR_Silencer(LTVector& vPos, LTRotation& rRot)
{
	if (!P8VR_Hands() || !s_pGun)
		return;
	// M-P8-29: and the MPL's sits above its barrel
	const bool bSMG = strcmp(s_pGun->pModel, "WaltherSMG_pv") == 0;
	if (!bSMG && strcmp(s_pGun->pModel, "Walther_pv") != 0)
		return;
	LTVector v = (bSMG ? LTVector(0.0f, 0.431f, 2.62f) : LTVector(0.009f, 0.474f, 1.28f)) - s_vHeld;
	LTVector vU(s_aHeld[1]), vF(s_aHeld[2]);
	vPos = s_aHeld[0] * v.x + s_aHeld[1] * v.y + s_aHeld[2] * v.z;
	g_pLTClient->AlignRotation(&rRot, &vF, &vU);
}

bool P8VR_Hands() { return s_bHeld && HandsOn(); }
int  P8VR_Hand(int n) { return s_nMain ? n : 1 - n; }

// M-P8-11: none in the hand, which aims by itself
float P8VR_Spread()
{
	float f = P8VR_Hands() ? Var(s_vtSpread, 0.0f) : 1.0f;
	return f < 0.0f ? 0.0f : f > 1.0f ? 1.0f : f;
}
bool P8VR_LeftHas() { return s_bLeftHas && P8VR_Hands(); }
bool P8VR_Empty() { return s_bEmpty && P8VR_Hands(); }

LTVector P8VR_ToWorld(const LTVector& v)
{
	LTVector d = Held(v) * s_fScale;
	return s_vAt + s_vR1 * d.x + s_vU1 * d.y + s_vF1 * d.z;
}

// M-P8-25: the knife comes first: what hand has it has nothing for the rest of this
static void Knife(VRHands& h, bool bMelee)
{
	P8KnifeHand a[2];
	LTVector    vAt, vZ(-0.20f, 0.96f, -0.16f), vY(0.62f, 0.0f, 0.78f), vBody;
	const bool  bOther = !P8Second_On() && !s_bLeftHas && !s_bGrip && !s_bNear && !P8Reload_Busy();
	const bool  bMain = bMelee || s_bEmpty || s_bLeftHas || !s_pGun;

	for (int i = 0; i < 2; i++)
	{
		const auto& hand = h.h[i == P8VR_Hand(1) ? 1 : 0];
		a[i].bKnown = hand.bKnown != 0;
		a[i].bFree = (i == P8VR_Hand(1) ? bMain : bOther) && !P8Fist_Holds(i) && s_nWant < 0 && s_nBack < 0 && !P8Ride_Holds(i);
		a[i].fGrip = hand.fGrip;
		a[i].fTrigger = hand.fTrigger;
		RoomPos(hand.Pos, a[i].vAt);
		RoomDir(hand.Grip, 2, a[i].vUp);
		RoomDir(hand.Grip, 1, a[i].vFront);
		a[i].vFront *= -1.0f;
		RoomDir(hand.Grip, 0, a[i].vSide);
		a[i].vRoom = FromBody(LTVector(hand.Pos[0], hand.Pos[1], hand.Pos[2])) * Units();
	}
	{
		Straight straight;
		vAt = FromTorso(P8Knife_Place());
		float aAt[3] = { s_aHead[0] + vAt.x, s_aHead[1] + vAt.y, s_aHead[2] + vAt.z };
		RoomPos(aAt, vAt);
		vZ.Norm();
		vY -= vZ * vY.Dot(vZ);
		vY.Norm();
		vZ = FromBody(FromTorso(vZ));
		vY = FromBody(FromTorso(vY));
	}
	g_pLTClient->Physics()->GetVelocity(g_pGameClientShell->GetMoveMgr()->GetObject(), &vBody);
	P8Knife_Update(a, vAt, vZ, vY, vBody, Units(), Var(s_vtToggle, 0.0f) != 0.0f, g_pGameClientShell->GetFrameTime());
	for (int i = 0; i < 2; i++)
		if (P8Knife_Has(i))
			h.h[i == P8VR_Hand(1) ? 1 : 0].fGrip = h.h[i == P8VR_Hand(1) ? 1 : 0].fTrigger = 0.0f;
}

bool P8VR_Hold(HOBJECT hObj, WEAPON* pWeapon, bool bIdle, bool bMelee, bool bReload, LTVector& vCam, LTRotation& rCam,
			   LTVector& vFlashOffset, LTVector& vFlash)
{
	VRHands h;
	s_bHeld = false;
	if (!hObj || !pWeapon || !HandsOn() || !Hands(&h))
		return false;
	Knife(h, bMelee);				// M-P8-25
	Who(pWeapon, h, bMelee);		// M-P8-19
	if (!h.h[1].bKnown)
		return false;

	s_hNow = h;
	s_fTrigger = h.h[0].bKnown && !P8Second_On() && !RidesFree() ? h.h[0].fTrigger : 0.0f;
	const char* pModel = pWeapon->szPVModel;
	LTVector vObj;
	g_pLTClient->GetObjectPos(hObj, &vObj);

	float fNow = g_pLTClient->GetTime(), fTime = g_pGameClientShell->GetFrameTime();
	bool  bAnew = fNow < s_fLastHeld || fNow - s_fLastHeld > 0.5f;
	s_fLastHeld = fNow;
	if (_stricmp(s_szModel, pModel) != 0)
	{
		strncpy(s_szModel, pModel, sizeof(s_szModel) - 1);
		s_bRest = s_bGrip = s_bLeftHas = s_bLies = s_bTakes = false;
		s_fTakes = 0.0f;
		s_Gun.fRight = 0.0f;
		s_fIdle = s_fKick = 0.0f;
		s_Gun.fLeft = 1.0f;
		bAnew = true;
		P8Reload_New(pModel);

		const char* pName = strrchr(pModel, '\\');
		pName = pName ? pName + 1 : pModel;
		s_pGun = LTNULL;
		for (int i = 0; i < (int)(sizeof(c_Guns) / sizeof(c_Guns[0])); i++)
			if (_strnicmp(pName, c_Guns[i].pModel, strlen(c_Guns[i].pModel)) == 0 && pName[strlen(c_Guns[i].pModel)] == '.')
				s_pGun = &c_Guns[i];
	}
	if (bAnew)
	{
		s_bSteady = false;
		s_vHandVel.Init();
		s_vHandTurn.Init();
		memcpy(s_aWas, h.h[1].Pos, sizeof(s_aWas));
		memcpy(s_aLeftWas, h.h[0].Pos, sizeof(s_aLeftWas));
		s_vLeftVel.Init();
		s_vLeftTurn.Init();
		s_vLeftUp = Column(h.h[0].Grip, 2);
		P8Fist_Reset();
	}
	s_Gun.hObj = (unsigned int)(size_t)hObj;
	s_Gun.nLeft[0] = Node(hObj, c_LArm);
	s_Gun.nLeft[1] = Node(hObj, c_LWrist);
	s_Gun.nLeft[2] = Node(hObj, c_LMid);
	s_Gun.nLeft[3] = Node(hObj, c_LPoint);
	s_Gun.nLeft[4] = Node(hObj, c_LPinky);
	s_Gun.nRight[0] = Node(hObj, c_RArm);
	s_Gun.nRight[1] = Node(hObj, c_RWrist);
	s_nRMid = s_Gun.nRight[2] = Node(hObj, c_RMid);
	s_Gun.nRight[3] = Node(hObj, c_RPoint);
	s_Gun.nRight[4] = Node(hObj, c_RPinky);

	// How it is held: a weapon by its handle, whatever the animation does with
	// it.  Of the rest how the hand is at rest is learnt once; a gadget stays
	// so, a fist strikes from there
	LTVector aNow[3], vNow, vPalm;
	bool bHeld = false;
	if (s_pGun && NodeAxes(hObj, s_pGun->nNode, aNow, vNow))
	{
		LTVector aThen[3] = { Vec(s_pGun->vX), Vec(s_pGun->vY), LTVector(0.0f, 0.0f, 0.0f) };
		aThen[2] = Across(aThen[0], aThen[1]);
		HoldBy(aNow, vNow, aThen, Vec(s_pGun->vHandle));
		bHeld = true;
	}
	else
		s_pGun = LTNULL;

	if (!s_bRest)
	{
		if (!PalmPos(hObj, s_Gun.nRight[1], s_nRMid, vPalm))
			vPalm = vObj + LTVector(0.05f, -0.3f, 0.2f);
		s_vRestPalm = vPalm - vObj;
	}
	bool bWrist = !bHeld && NodeAxes(hObj, s_Gun.nRight[1], aNow, vNow);
	const bool bFist = bMelee && !pWeapon->szHHModel[0];	// (a barrette is a thing in the hand)
	LTVector aHand0[3], vHand0;
	const bool bItem = bWrist && !bFist && HandFrame(hObj, s_Gun.nRight, aHand0, vHand0);
	if (bItem)
	{
		// M-P8-39
		LTVector t[3], aThen[3], d = vHand0 - vNow;
		HandHeld(s_fTilt, t);
		for (int i = 0; i < 3; i++)
			aThen[i] = t[0] * aHand0[0].Dot(aNow[i]) + t[1] * aHand0[1].Dot(aNow[i]) + t[2] * aHand0[2].Dot(aNow[i]);
		HoldBy(aNow, vNow, aThen, LTVector(d.Dot(aNow[0]), d.Dot(aNow[1]), d.Dot(aNow[2])));
	}
	else if (bWrist && s_bRest && !bMelee)
	{
		LTVector d = vObj + s_vRestPalm;
		LTVector vHandle;
		PalmPos(hObj, s_Gun.nRight[1], s_nRMid, d);
		d -= vNow;
		vHandle.Init(d.Dot(aNow[0]), d.Dot(aNow[1]), d.Dot(aNow[2]));
		HoldBy(aNow, vNow, s_aRest, vHandle);
	}
	else if (!bHeld)
	{
		s_aHeld[0].Init(1.0f, 0.0f, 0.0f);
		s_aHeld[1].Init(0.0f, 1.0f, 0.0f);
		s_aHeld[2].Init(0.0f, 0.0f, 1.0f);
		s_vHeld = LTVector(0.0f, 0.0f, 0.0f) - (vObj + s_vRestPalm);
	}
	if (!s_bRest)
	{
		// (while it is drawn it is not at rest yet: the other hand still moves)
		s_bRestLeft = PalmPos(hObj, s_Gun.nLeft[1], s_Gun.nLeft[2], vPalm);
		if (!s_bRestLeft)
			NodePos(hObj, s_Gun.nRight[1], vPalm);
		LTVector vWas = s_vRestLeft;
		s_vRestLeft = Held(vPalm);
		if (bWrist)
			memcpy(s_aRest, aNow, sizeof(s_aRest));
		bool bStill = bIdle && !bReload && (bMelee || (s_vRestLeft - vWas).Mag() < 0.3f * fTime + 0.004f);	// (a bare hand's never is)
		s_fIdle = bStill ? s_fIdle + fTime : 0.0f;
		s_bRest = s_fIdle > 0.25f;
	}
	s_fScale = c_fLife * Var(s_vtSize, 1.0f);
	if (s_fScale < 1.0f)
		s_fScale = 1.0f;

	// The controller's own handle says how the weapon's lies: a barrel is
	// nearly square to it (in the room; as rows of columns right, up, forward:
	// up is out of the back of the hand, forward from the little finger up)
	RoomPos(h.h[1].Pos, s_vAt);
	LTVector vR, vU, vF;
	Raw(h, vR, vU, vF);

	// How the hand moves, for what it lets go of
	if (fTime > 0.0f && !bAnew)
	{
		float f = 1.0f - (float)exp(-20.0f * fTime), fPer = Units() / fTime;
		LTVector v((h.h[1].Pos[0] - s_aWas[0]) * fPer, (h.h[1].Pos[1] - s_aWas[1]) * fPer, (h.h[1].Pos[2] - s_aWas[2]) * fPer);
		LTVector t = Across(s_vSteadyWas, vF) * (1.0f / fTime);
		s_vHandVel += (FromBody(v) - s_vHandVel) * f;
		s_vHandTurn += (FromBody(t) * Side() - s_vHandTurn) * f;	// (what turns about it turns the other way in a mirror)
		LTVector w((h.h[0].Pos[0] - s_aLeftWas[0]) * fPer, (h.h[0].Pos[1] - s_aLeftWas[1]) * fPer, (h.h[0].Pos[2] - s_aLeftWas[2]) * fPer);
		if (h.h[0].bKnown)
		{
			s_vLeftVel += (FromBody(w) - s_vLeftVel) * f;
			LTVector vIs = Column(h.h[0].Grip, 2);
			s_vLeftTurn += (FromBody(Across(s_vLeftUp, vIs) * (1.0f / fTime)) * Side() - s_vLeftTurn) * f;
		}
	}
	memcpy(s_aWas, h.h[1].Pos, sizeof(s_aWas));
	memcpy(s_aLeftWas, h.h[0].Pos, sizeof(s_aLeftWas));
	s_vLeftUp = Column(h.h[0].Grip, 2);

	// ..and whether it is flicked to the right: turned that way, rolled over or thrown
	float fFlick = 0.0f;
	if (fTime > 0.0f && !bAnew)
	{
		float fYaw = (vF - s_aRawWas[2]).Dot(s_aRawWas[0]) / fTime, fRoll = (vU - s_aRawWas[1]).Dot(s_aRawWas[0]) / fTime;
		float fSide = s_vHandVel.Dot(FromBody(vR)) / Units();
		fFlick = fYaw / 6.0f;
		fFlick = fRoll / 7.0f > fFlick ? fRoll / 7.0f : fFlick;
		s_fFlick += (fFlick - s_fFlick) * (1.0f - (float)exp(-30.0f * fTime));
		fFlick = fSide / 1.4f > s_fFlick ? fSide / 1.4f : s_fFlick;
	}
	else
		s_fFlick = 0.0f;
	s_aRawWas[0] = vR;
	s_aRawWas[1] = vU;
	s_aRawWas[2] = vF;

	Torso(fTime);
	s_nPlace = P8Holster_At(ToTorso(FromHead(h.h[1].Pos)), s_fEyes);
	if (s_bLeftHas && s_nPlace != P8H_HIP && s_nPlace != P8H_LEFT)
		s_nPlace = P8H_NONE;
	Grip(pWeapon, h.h[1].fGrip, bAnew);
	if (s_nBack >= 0)				// M-P8-15
	{
		if (!P8Second_On() || fNow > s_fBackBy || fNow < s_fBackBy - 2.0f)
			s_nBack = -1;
		else if (s_pGun && pWeapon->nId == s_nBack)
			Caught();
	}

	// Where the weapon is: in the right hand, or as it lies in the left one
	LTVector vRight(0.0f, 0.0f, 0.0f);
	RoomPos(h.h[1].Pos, vRight);
	if (!s_bLeftHas)
		memcpy(s_aGunAt, h.h[1].Pos, sizeof(s_aGunAt));
	if (s_bTakes && !h.h[0].bKnown)
		s_fTakes = 0.0f;
	if ((s_bLeftHas || s_bTakes) && h.h[0].bKnown)
	{
		LTVector a[3] = { Column(h.h[0].Grip, 0), Column(h.h[0].Grip, 1), Column(h.h[0].Grip, 2) };
		LTVector vHas = a[0] * s_vLiesAt.x + a[1] * s_vLiesAt.y + a[2] * s_vLiesAt.z;
		LTVector vHasF = a[0] * s_vLiesF.x + a[1] * s_vLiesF.y + a[2] * s_vLiesF.z;
		LTVector vHasU = a[0] * s_vLiesU.x + a[1] * s_vLiesU.y + a[2] * s_vLiesU.z;
		for (int i = 0; i < 3; i++)
			s_aGunAt[i] = h.h[0].Pos[i] + (i == 0 ? vHas.x : i == 1 ? vHas.y : vHas.z);
		if (s_bTakes)
		{
			LTVector d(s_aGunAt[0] - h.h[1].Pos[0], s_aGunAt[1] - h.h[1].Pos[1], s_aGunAt[2] - h.h[1].Pos[2]);
			s_vTakeAt.Init(d.Dot(vR), d.Dot(vU), d.Dot(vF));
			s_vTakeF.Init(vHasF.Dot(vR), vHasF.Dot(vU), vHasF.Dot(vF));
			s_vTakeU.Init(vHasU.Dot(vR), vHasU.Dot(vU), vHasU.Dot(vF));
		}
		vF = vHasF;
		vU = vHasU;
		vU -= vF * vU.Dot(vF);
		vU.Norm();
		vR = Across(vU, vF);
	}
	else if (!s_bLeftHas && s_fTakes > 0.0f)
	{
		if (!h.h[0].bKnown || h.h[0].fGrip < 0.3f)
			s_bRegrip = false;
		if (!s_bGrip && !s_bRegrip)
			s_fTakes = s_fTakes > fTime * 4.0f ? s_fTakes - fTime * 4.0f : 0.0f;
		float f = s_fTakes * s_fTakes * (3.0f - 2.0f * s_fTakes);
		LTVector d = (vR * s_vTakeAt.x + vU * s_vTakeAt.y + vF * s_vTakeAt.z) * f;
		LTVector vIsF = vR * s_vTakeF.x + vU * s_vTakeF.y + vF * s_vTakeF.z;
		LTVector vIsU = vR * s_vTakeU.x + vU * s_vTakeU.y + vF * s_vTakeU.z;
		s_aGunAt[0] += d.x;
		s_aGunAt[1] += d.y;
		s_aGunAt[2] += d.z;
		vF += (vIsF - vF) * f;
		vF.Norm();
		vU += (vIsU - vU) * f;
		vU -= vF * vU.Dot(vF);
		vU.Norm();
		vR = Across(vU, vF);
	}
	RoomPos(s_aGunAt, s_vAt);

	// The other hand: anywhere along the fore-end of a long weapon, or where
	// she holds it herself; or under the first on a pistol
	LTVector vLeft(0.0f, 0.0f, 0.0f), vHands;
	bool bLeft = h.h[0].bKnown != 0, bWasNear = s_bNear, bWasGrip = s_bGrip, bAgain = P8Reload_Again();
	bool bHers = s_bRest && s_bRestLeft && s_vRestLeft.Mag() < 2.4f && s_vRestLeft.y > -0.5f && s_vRestLeft.z > -0.4f;
	LTVector vBarrel(0.0f, 0.0f, 0.0f);
	if (s_pGun)
		vBarrel = Held(vNow + aNow[0] * s_pGun->vMuzzle[0] + aNow[1] * s_pGun->vMuzzle[1] + aNow[2] * s_pGun->vMuzzle[2]);
	bool bLong = vBarrel.z > 1.8f;
	s_fReach = vBarrel.Mag() * s_fScale;
	s_bNear = false;
	if (bLeft)
	{
		RoomPos(h.h[0].Pos, vLeft);
		vHands.Init(h.h[0].Pos[0] - s_aGunAt[0], h.h[0].Pos[1] - s_aGunAt[1], h.h[0].Pos[2] - s_aGunAt[2]);
	}
	if (bLeft && s_pGun && !s_bEmpty && s_bRest && !P8Second_On() && Var(s_vtTwoHands, 1.0f) != 0.0f)
	{
		float fUnit = s_fScale / Units();			// metres
		LTVector v(vHands.Dot(vR), vHands.Dot(vU), vHands.Dot(vF));	// (from the handle, as it points)
		if (bLong)
		{
			float zFrom = 0.6f * fUnit, zTo = (vBarrel.z - 0.3f < 2.3f ? vBarrel.z - 0.3f : 2.3f) * fUnit;
			LTVector d(v.x, v.y - (vBarrel.y - 0.15f) * fUnit, v.z - (v.z < zFrom ? zFrom : v.z > zTo ? zTo : v.z));
			s_bNear = d.Mag() < 0.13f || (v.Mag() < 0.11f && v.Mag() <= P8Reload_Near(v * (1.0f / fUnit)));	// (M-P8-19: to have it whole)
		}
		else
			s_bNear = v.Mag() < 0.18f || (v - c_vOnGun * fUnit).Mag() < 0.16f;
		if (bHers)
		{
			LTVector d = v - s_vRestLeft * fUnit;
			if (d.Mag() < 0.13f)
				s_bNear = true;
			if (!s_bGrip)
				s_bHers = d.Mag() < 0.17f;		// (then the hand is seen as she has it)
		}
		else
			s_bHers = false;

		if (s_bLeftHas)
			s_bGrip = s_bNear = true;
		else if (h.h[0].fGrip < 0.3f || vHands.Mag() > (bLong && !s_bAtHandle ? 1.4f : 0.3f))
			s_bGrip = false;
		else if (P8Reload_Busy() || P8Fist_Holds(P8VR_Hand(0)))	// (it reloads, or has a body)
			s_bGrip = s_bNear = false;
		else if (!s_bGrip && s_bNear && ((!s_bLeftWas && h.h[0].fGrip > 0.55f) || (bAgain && !bLong) || s_bRegrip))
		{
			s_bGrip = true;
			s_bRegrip = false;
			s_bAtHandle = v.Mag() < 0.11f;
			s_vGripDir.Init(vHands.Dot(vR), vHands.Dot(vU), vHands.Dot(vF));
			s_vGripDir.Norm();
		}
		// (hands that lie together do not say where to)
		if (s_bTakes)
		{
			// (the right hand has only just taken it back: from now on as they are now)
			s_vGripDir.Init(vHands.Dot(vR), vHands.Dot(vU), vHands.Dot(vF));
			s_vGripDir.Norm();
		}
		else if (s_bGrip && bLong && !s_bAtHandle && !s_bLeftHas && vHands.Mag() > 0.06f)
		{
			LTVector a[3] = { vR, vU, vF };
			LTVector vWas = vR * s_vGripDir.x + vU * s_vGripDir.y + vF * s_vGripDir.z, vIs = vHands;
			vIs.Norm();
			Turn(vWas, vIs, a, 3);
			vU = a[1];
			vF = a[2];
		}
		if (s_bGrip && !bWasGrip)
		{
			Buzz(0, 0.6f, 35);
			LTVector vOn;
			RoomPos(h.h[0].Pos, vOn);
			P8Sound_Play(pWeapon, P8S_GRIP, vOn);			// M-P8-28
		}
		else if (s_bNear && !bWasNear && !s_bGrip)
			Buzz(0, 0.2f, 15);
	}
	else
		s_bGrip = s_bLeftHas;
	if (s_bGrip != bWasGrip)
		s_vSteadyWas = vF;
	s_bLeftWas = bLeft && h.h[0].fGrip > (s_bLeftWas ? 0.3f : 0.55f);

	Steady(vF, vU, fTime, s_bGrip);
	vR = Across(vU, vF);
	s_vSteadyR = vR;
	// (how it lies in the left hand, should the right one let go)
	s_bTakes = false;
	if (!s_bLeftHas)
	{
		s_bLies = s_bGrip && bLong && !s_bAtHandle && bLeft;
		if (s_bLies)
		{
			LTVector a[3] = { Column(h.h[0].Grip, 0), Column(h.h[0].Grip, 1), Column(h.h[0].Grip, 2) }, d = vHands * -1.0f;
			s_vLiesAt.Init(d.Dot(a[0]), d.Dot(a[1]), d.Dot(a[2]));
			s_vLiesF.Init(vF.Dot(a[0]), vF.Dot(a[1]), vF.Dot(a[2]));
			s_vLiesU.Init(vU.Dot(a[0]), vU.Dot(a[1]), vU.Dot(a[2]));
		}
	}
	s_vR = FromBody(vR);
	s_vU = FromBody(vU);
	s_vF = FromBody(vF);
	float fCm = Units() * 0.01f;
	s_vAt += s_vR * (Var(s_vtX, 0.0f) * fCm) + s_vU * (Var(s_vtY, 0.0f) * fCm) + s_vF * (Var(s_vtZ, 0.0f) * fCm);

	// M-P8-03: what the hands do to it, as it is held
	P8Hands r;
	P8Move  aMoves[4];
	LTVector vBody;
	g_pLTClient->Physics()->GetVelocity(g_pGameClientShell->GetMoveMgr()->GetObject(), &vBody);
	r.pWeapon = pWeapon;
	r.bGun = s_pGun && !s_bEmpty;
	const int nWorks = s_bLeftHas ? 1 : 0;		// which hand is free to do something to it
	r.nHand = nWorks;
	r.bLeft = h.h[nWorks].bKnown != 0 && !P8Second_On();	// (M-P8-15: that hand is full)
	r.fUnit = s_fScale / Units();
	// (a hand's place and axes, held)
	P8Pose aHand[2];
	for (int i = 0; i < 2; i++)
	{
		LTVector vFrom(h.h[i].Pos[0] - s_aGunAt[0], h.h[i].Pos[1] - s_aGunAt[1], h.h[i].Pos[2] - s_aGunAt[2]);
		vFrom -= (vR * Var(s_vtX, 0.0f) + vU * Var(s_vtY, 0.0f) + vF * Var(s_vtZ, 0.0f)) * 0.01f;
		LTVector vThumb = Column(h.h[i].Grip, 2), vFingers = Column(h.h[i].Grip, 1) * -1.0f;
		aHand[i].bOn = h.h[i].bKnown != 0;
		aHand[i].vAt = LTVector(vFrom.Dot(vR), vFrom.Dot(vU), vFrom.Dot(vF)) * (1.0f / r.fUnit);
		aHand[i].vThumb.Init(vThumb.Dot(vR), vThumb.Dot(vU), vThumb.Dot(vF));
		aHand[i].vFingers.Init(vFingers.Dot(vR), vFingers.Dot(vU), vFingers.Dot(vF));
	}
	r.vLeft = aHand[nWorks].vAt;
	r.aLeft[0] = aHand[nWorks].vThumb;
	r.aLeft[1] = aHand[nWorks].vFingers;
	r.aLeft[2] = Across(r.aLeft[0], r.aLeft[1]);
	const float* pWorks = h.h[nWorks].Pos;
	const LTVector vWorks = FromHead(pWorks);
	float dx = vWorks.x, dz = vWorks.z;
	r.vUp.Init(vR.y, vU.y, vF.y);
	r.fDown = s_aHead[1] - pWorks[1];
	r.fAway = (float)sqrt(dx * dx + dz * dz);
	r.fGrip = h.h[nWorks].fGrip;
	r.fTime = fTime;
	r.bBoth = !s_bLeftHas && (s_bGrip || (bWasGrip && !bLong));
	r.vGun = s_vAt;
	r.aGun[0] = s_vR;
	r.aGun[1] = s_vU;
	r.aGun[2] = s_vF;
	r.fWorld = s_fScale;
	r.vLeftVel = (nWorks ? s_vHandVel : s_vLeftVel) + vBody;
	r.fFlick = fFlick;
	s_Gun.nMoves = P8Reload_Update(r, aMoves, 4);
	for (int m = 0; m < s_Gun.nMoves; m++)
	{
		// (from the space the game has it in, held, moved, and back)
		LTVector a[4];
		for (int k = 0; k < 4; k++)
		{
			LTVector v = Held(LTVector(k == 0 ? 1.0f : 0.0f, k == 1 ? 1.0f : 0.0f, k == 2 ? 1.0f : 0.0f));
			v = LTVector(aMoves[m].aRow[0].Dot(v), aMoves[m].aRow[1].Dot(v), aMoves[m].aRow[2].Dot(v)) + aMoves[m].vTo - s_vHeld;
			a[k] = s_aHeld[0] * v.x + s_aHeld[1] * v.y + s_aHeld[2] * v.z;
		}
		s_Gun.Move[m].nNode = aMoves[m].nNode;
		for (int k = 0; k < 4; k++)
		{
			LTVector v = k < 3 ? a[k] - a[3] : a[3];
			s_Gun.Move[m].M[k] = v.x;
			s_Gun.Move[m].M[4 + k] = v.y;
			s_Gun.Move[m].M[8 + k] = v.z;
		}
	}

	// M-P8-15: with both hands full it is loaded at the belt
	bool bBelt = P8Second_On() && s_pGun && !s_bEmpty && !bAnew &&
		P8Holster_Belt(ToTorso(FromHead(h.h[1].Pos)), s_fEyes);
	if (bBelt && !s_bBelt)
		P8Reload_Belt();
	s_bBelt = bBelt;

	// M-P8-04: fists, and what the hands take hold of
	P8Fist aFists[2];
	P8Fist &o = aFists[P8VR_Hand(0)], &m = aFists[P8VR_Hand(1)];
	o.bKnown = bLeft;
	o.bStrikes = !s_bGrip;
	o.bBusy = P8Reload_Busy();
	o.bTakes = o.bStrikes && !o.bBusy;
	o.bTakes = o.bTakes && !s_bNear && !P8Second_On() && (s_nLeftPlace == P8H_NONE || P8Holster_Has(s_nLeftPlace) == WMGR_INVALID_ID);
	o.bGun = false;
	o.vAt = vLeft;
	o.vVel = s_vLeftVel;
	o.fGrip = h.h[0].fGrip;
	m.bKnown = true;
	m.bStrikes = true;
	m.bBusy = s_bLeftHas && P8Reload_Busy();
	m.bTakes = bMelee && !s_bFromPlace && s_nWant < 0;	// (one that let go of its weapon: Grip)
	m.bGun = s_pGun && !s_bEmpty && !s_bLeftHas;
	m.vAt = vRight;
	m.vVel = s_vHandVel;
	m.vTurn = s_vHandTurn;
	m.vFront = s_vAt + (s_vR * vBarrel.x + s_vU * vBarrel.y + s_vF * vBarrel.z) * s_fScale;
	m.vBack = s_vAt + (s_vF * -0.45f - s_vU * 0.25f) * s_fScale;
	m.fGrip = h.h[1].fGrip;
	o.bStrikes = o.bStrikes && !P8Knife_In(P8VR_Hand(0));	// M-P8-25
	m.bStrikes = m.bStrikes && !P8Knife_In(P8VR_Hand(1));
	P8Fist_Update(aFists, Units(), fTime);

	// a shot kicks: that is to be seen, the aim is the hand's
	s_fKick *= (float)exp(-16.0f * fTime);
	s_vR1 = s_vR;
	s_vU1 = s_vU;
	s_vF1 = s_vF;
	if (s_fKick > 0.01f)
	{
		LTVector vHand = s_vAt;
		Spin(s_vF1, s_vU1, s_fKick * (s_bGrip ? 1.5f : 3.5f));
		s_vAt = vHand - s_vF * (s_fKick * 1.2f * fCm);
	}

	float fWant = !bLeft || (s_bGrip && s_bHers) || (bReload && !s_bEmpty) ? 0.0f : 1.0f;
	float fStep = fTime * 7.0f;
	s_Gun.fLeft += fWant > s_Gun.fLeft ? (float)__min(fStep, fWant - s_Gun.fLeft) : -(float)__min(fStep, s_Gun.fLeft - fWant);

	// a hand around the grip: the fingers away from its up, the little one
	// at its back, and what a left one's palm looks at to its right
	LTVector vX, vY, vZ;
	RoomDir(h.h[0].Grip, 0, vX);
	RoomDir(h.h[0].Grip, 1, vY);
	RoomDir(h.h[0].Grip, 2, vZ);
	float aLeft[12] = { -vY.x, -vZ.x, vX.x, vLeft.x, -vY.y, -vZ.y, vX.y, vLeft.y, -vY.z, -vZ.z, vX.z, vLeft.z };

	// ..or where what it holds is
	P8Pose   aPose;
	P8Loader aLoader;
	P8Reload_Shown(&aPose, &aLoader);
	const int nWas = s_nDrawnHand;
	s_nDrawnHand = nWorks;
	int nDrawn = aPose.bOn ? ON_RAILS : AS_IS;
	if (nDrawn == AS_IS && s_bGrip && (!bLong || s_bAtHandle) && !s_bHers && !nWorks)
	{
		nDrawn = ON_GUN;
		aPose.vAt = c_vOnGun;
		aPose.vThumb = c_vOnGunThumb;
		aPose.vFingers = c_vOnGunFingers;
	}
	if (nDrawn == AS_IS)
	{
		aPose.vAt = r.vLeft;
		aPose.vThumb = r.aLeft[0];
		aPose.vFingers = r.aLeft[1];
	}
	if (nWas != nWorks)
	{
		s_nDrawn = nDrawn;
		s_fDrawn = 0.0f;
	}
	if (nDrawn != s_nDrawn)
	{
		s_DrawnWas = s_Drawn;
		s_fDrawn = bLeft && !bAnew ? 1.0f : 0.0f;
		s_nDrawn = nDrawn;
	}
	s_fDrawn = s_fDrawn > fTime * 7.0f ? s_fDrawn - fTime * 7.0f : 0.0f;
	if (s_fDrawn > 0.0f)
	{
		float f = s_fDrawn * s_fDrawn * (3.0f - 2.0f * s_fDrawn);
		aPose.vAt += (s_DrawnWas.vAt - aPose.vAt) * f;
		aPose.vThumb += (s_DrawnWas.vThumb - aPose.vThumb) * f;
		aPose.vFingers += (s_DrawnWas.vFingers - aPose.vFingers) * f;
	}
	s_Drawn = aPose;
	if (!nWorks && (nDrawn != AS_IS || s_fDrawn > 0.0f))
		Columns(aPose, aLeft);
	memcpy(s_Gun.Left, aLeft, sizeof(aLeft));
	if (h.h[1].bKnown)
		Columns(nWorks ? aPose : aHand[1], s_Gun.Right);
	// (M-P8-23: an empty one is where the controller is, not where an animation has it)
	float fOff = s_bLeftHas || s_bEmpty || (bMelee && !bItem) ? 1.0f : 0.0f;
	if (bMelee && !s_pGun && !bItem)
		s_Gun.fRight = 1.0f;
	s_Gun.fRight += fOff > s_Gun.fRight ? (float)__min(fStep, fOff - s_Gun.fRight) : -(float)__min(fStep, s_Gun.fRight - fOff);
	// M-P8-24: the fingers of a hand with nothing in it close as its grip is squeezed
	for (int i = 0; i < 2; i++)
	{
		bool  bFree = i ? (bMelee && !bItem) || s_bEmpty || s_bLeftHas : bLeft && !s_bLeftHas && !P8Second_On() && nDrawn == AS_IS && !s_bGrip;
		if (i == nWorks && (nDrawn != AS_IS || P8Reload_Busy()))
			bFree = false;						// (it has a magazine, or the slide)
		float fTo = (h.h[i].fGrip - 0.08f) / 0.72f, fFree = bFree ? 1.0f : 0.0f;
		fTo = fTo < 0.0f ? 0.0f : fTo > 1.0f ? 1.0f : fTo;
		if (P8Knife_In(P8VR_Hand(i)))
			fTo = 0.80f, fFree = 1.0f;			// (round a handle)
		float fClose = 1.0f - (float)exp(-22.0f * fTime), fMost = fTime * 8.0f;
		float &rFist = s_Gun.fFist[i], &rFree = s_Gun.fFingers[i];
		rFist = bAnew ? fTo : rFist + (fTo - rFist) * fClose;
		rFree = bAnew || fabs(fFree - rFree) <= fMost ? fFree : rFree + (fFree > rFree ? fMost : -fMost);
	}
	// M-P5-44: a hand on the handlebars is theirs to show, and the watch is on it
	s_Gun.nGone = 0;
	for (int i = 0; i < 2 && RidesFree(); i++)
		if (P8Ride_Grip(P8VR_Hand(i), i ? s_Gun.Right : s_Gun.Left))
		{
			// (they are those of the frame before: she and it went on since)
			float* p = i ? s_Gun.Right : s_Gun.Left;
			float  f = g_pGameClientShell->GetPlayerYaw() - s_fGripTurn, c = (float)cos(f), s = (float)sin(f);
			p[3] -= s_vGripEye.x;
			p[7] -= s_vGripEye.y;
			p[11] -= s_vGripEye.z;
			for (int k = 0; k < 4; k++)
			{
				float x = p[k], z = p[8 + k];
				p[k] = x * c + z * s;
				p[8 + k] = z * c - x * s;
			}
			p[3] += s_vSeatEye.x;
			p[7] += s_vSeatEye.y;
			p[11] += s_vSeatEye.z;
			s_Gun.nGone |= 1 << i;
			(i ? s_Gun.fRight : s_Gun.fLeft) = 1.0f;
		}
	for (int i = 0; i < 2; i++)			// M-P8-26
		if (P8Knife_Hand(P8VR_Hand(i), i ? s_Gun.Right : s_Gun.Left))
			(i ? s_Gun.fRight : s_Gun.fLeft) = 1.0f;
	P8Reload_Rounds(&s_Gun);
	s_Gun.bLoader = aLoader.bOn;
	if (aLoader.bOn)
	{
		const LTVector* aRow[4] = { &aLoader.vAt, &aLoader.a[0], &aLoader.a[1], &aLoader.a[2] };
		for (int i = 0; i < 4; i++)
		{
			s_Gun.Loader[i * 3] = aRow[i]->x;
			s_Gun.Loader[i * 3 + 1] = aRow[i]->y;
			s_Gun.Loader[i * 3 + 2] = aRow[i]->z;
		}
	}

	// that space's axes and origin in the world
	LTVector vO = P8VR_ToWorld(LTVector(0.0f, 0.0f, 0.0f));
	for (int i = 0; i < 3; i++)
	{
		LTVector e(i == 0 ? 1.0f : 0.0f, i == 1 ? 1.0f : 0.0f, i == 2 ? 1.0f : 0.0f);
		LTVector v = P8VR_ToWorld(e) - vO;
		s_Gun.Hand[i] = v.x;
		s_Gun.Hand[4 + i] = v.y;
		s_Gun.Hand[8 + i] = v.z;
	}
	s_Gun.Hand[3] = vO.x;
	s_Gun.Hand[7] = vO.y;
	s_Gun.Hand[11] = vO.z;
	s_Gun.fScale = s_fScale;
	s_Gun.fPalm = c_fPalm;
	s_Gun.fCuff = Var(s_vtCuff, 0.12f);
	s_Gun.bEmpty = s_bEmpty;
	// (bare hands have animations of their own, to be drawn, to punch, and one at
	// rest that turns the wrist five degrees and back 18 times a second: none is
	// played, the player's own do what they do)
	HMODELANIM hStill = bMelee ? g_pLTClient->GetAnimIndex(hObj, "Idle_0") : (HMODELANIM)-1;
	s_Gun.nStill = !bMelee ? 0 : hStill == (HMODELANIM)-1 ? 1 : (int)hStill + 1;

	// What the right hand touches the watch's panel with: its finger's end, which
	// the renderer finds; or a pistol's muzzle, from the hand, in its axes, metres
	s_Gun.nTip = !s_pGun || s_bEmpty || s_bLeftHas ? 0 : bLong ? 2 : 1;
	if (!s_nMain)						// (then the right one is the other)
		s_Gun.nTip = P8Second_On() || s_bLeftHas ? 2 : 0;
	if (P8Knife_In(1))
		s_Gun.nTip = 2;
	if (s_Gun.nTip == 1)
	{
		LTVector d = (vR * vBarrel.x + vU * vBarrel.y + vF * vBarrel.z) * r.fUnit;
		d += LTVector(s_aGunAt[0] - h.h[1].Pos[0], s_aGunAt[1] - h.h[1].Pos[1], s_aGunAt[2] - h.h[1].Pos[2]);
		for (int i = 0; i < 3; i++)
			s_Gun.Tip[i] = d.Dot(Column(h.h[1].Grip, i));
	}

	// The muzzle: of the model.  The game's own is where it was drawn, through
	// a wider lens, and farther away: effects there were larger as well
	LTVector vMuzzle = vObj + s_vRestPalm + LTVector(0.0f, 0.15f, 0.7f);
	if (s_pGun)
		vMuzzle = vNow + aNow[0] * s_pGun->vMuzzle[0] + aNow[1] * s_pGun->vMuzzle[1] + aNow[2] * s_pGun->vMuzzle[2];
	else if (bItem)
	{
		LTVector v = LTVector(0.0f, 0.15f, 0.7f) - s_vHeld;		// (before the fist, however it is turned)
		vMuzzle = s_aHeld[0] * v.x + s_aHeld[1] * v.y + s_aHeld[2] * v.z;
	}
	float fMuzzle = vMuzzle.z > 1.0f ? vMuzzle.z : 1.0f;
	s_Gun.fFlash = vFlashOffset.z > 1.0f ? fMuzzle / vFlashOffset.z : 0.2f;
	s_Gun.fFlash *= Var(s_vtFlash, 0.35f);
	vFlashOffset = vMuzzle;
	vFlash = s_vMuzzle = P8VR_ToWorld(vMuzzle);

	g_pLTClient->AlignRotation(&rCam, &s_vF, &s_vU);
	vCam = P8VR_ToWorld(vObj) - vObj;

	P6Tac_Hands(vRight, bLeft ? vLeft : vRight, s_vF);	// (the one with the weapon first)		// M-P6-21
	s_bHeld = true;
	s_Gun.bOn = 1;
	s_Gun.bMirror = !s_nMain;
	// M-P8-42: the left hand has a gun: its upper button is that gun's
	s_Gun.bLeftGun = P8Second_On() || (!s_nMain && s_pGun && !s_bEmpty) ? 1 : -1;
	if (s_fEjects > 0.0f && !s_nMain && s_pGun && !s_bEmpty && P8Reload_Can())
	{
		if (g_pLTClient->GetTime() < s_fEjects)
			P8Reload_Button(false);			// (it was pressed while the gun was on its way to being the weapon)
		s_fEjects = 0.0f;
	}
	if (RidesFree())
		P8Ride_May(MayRide(0), MayRide(1));
	plat_VRGun(&s_Gun, s_bNear || s_bGrip || P8Second_On() || P8Ride_At(0) || (!s_nMain && s_pGun && !s_bEmpty));
	return true;
}

bool P8VR_HandGun(int nHand)
{
	if (!P8VR_Hands())
		return false;
	return nHand == P8VR_Hand(1) ? s_pGun && !s_bEmpty && !s_bLeftHas : P8Second_On() || (s_bLeftHas && s_pGun);
}

// A shot was fired
void P8VR_Fired()
{
	if (P8VR_Hands() && s_pGun)			// (a fist does not)
		s_fKick = s_fKick * 0.6f + Var(s_vtRecoil, 1.0f);
}

// (M-P8-17, below)
static bool s_bAsked, s_bShot;
static int  s_nShot;
static VRGun s_LastGun;
static HOBJECT s_hRide;
// (its own bars, and what holds them; the windshield)
static const char* const s_aRideBars[3][3] = { { "Handle", "cyl8", 0 }, { "cyl97", "cube23", 0 }, { "cyl104", 0, 0 } };

void P8VR_Reset()
{
	s_bAsked = s_bShot = false;
	s_nShot = 0;
	s_LastGun.bOn = 0;
	P8Drop_End(true);
	P8Knife_Reset();
	P8Litter_End();
	P8Second_End();
	s_nBack = -1;
	s_bRegrip = s_bStays = s_bAtHandle = false;
	for (int i = P8H_NONE + 1; i < P8H_NUM; i++)
		P8Holster_Hide(i);
	s_nWant = -1;
	s_bFromPlace = false;
	s_bEmpty = s_bGrip = s_bLeftHas = s_bLies = s_bSteady = false;
	s_szModel[0] = '\0';
	P8Fist_Reset();
	s_fLastHeld = -10.0f;
}

// ----------------------------------------------------------------------- //
//
//	M-P8-08: the scope
//
//	What it shows is drawn from where its front lens is, into a picture that
//	the renderer puts behind the eyepiece's glass (mr_scene.cpp).  It is zeroed
//	on what the weapon points at, as far away as that is.
//
// ----------------------------------------------------------------------- //

namespace
{
	MOD* ScopeMod()
	{
		CPlayerStats* pStats = g_pGameClientShell->GetPlayerStats();
		uint8 nId = pStats ? pStats->GetScope() : WMGR_INVALID_ID;
		return nId == WMGR_INVALID_ID ? LTNULL : g_pWeaponMgr->GetMod(nId);
	}

	// Those that belong to the weapon's model: the joint that has the tube, and
	// from there, in its axes, the eyepiece's middle and the front
	struct GunScope { const char *pModel, *pNode; float vEye[3], vFront[3], fGlass; };
	const GunScope c_Scopes[] =
	{
		{ "Dragunov_pv", "cyl9", { 0.0f, 0.0f, -0.579f }, { 0.0f, 0.0f, 0.700f }, 0.093f },
		{ "Contender_pv", "revol2_1_1", { -0.4413f, 0.0104f, 0.1272f }, { -0.5025f, -0.0525f, -0.9623f }, 0.085f },
	};

	// Its eyepiece's middle and its front, in the space the game has the
	// weapon in, and how wide the glass is there
	bool ScopeAt(LTVector& vEye, LTVector& vFront, float& fGlass)
	{
		if (P8Reload_Open())
			return false;				// (it is on a barrel that is broken open)
		LTVector a[3], v;
		HOBJECT  hScope = (HOBJECT)(size_t)s_Gun.hOn[2];
		if (hScope && (g_pLTClient->GetObjectFlags(hScope) & FLAG_VISIBLE))
		{
			// (Guns\Models_pv\scope.abc: a tube along its z)
			static const char* const s_aMount[] = { "mount", "null1", 0 };
			if (!NodeAxes(hScope, Node(hScope, s_aMount), a, v))
				return false;
			LTVector b = v + a[2] * -0.655f, f = v + a[2] * 0.612f;
			bool bTurned = (Held(f) - Held(b)).z < 0.0f;
			vEye = bTurned ? v + a[2] * 0.616f : b;
			vFront = bTurned ? v + a[2] * -0.651f : f;
			fGlass = 0.094f;
			return true;
		}
		for (int i = 0; i < (int)(sizeof(c_Scopes) / sizeof(c_Scopes[0])); i++)
		{
			const GunScope& g = c_Scopes[i];
			const char* pName = strrchr(s_szModel, '\\');
			pName = pName ? pName + 1 : s_szModel;
			if (_strnicmp(pName, g.pModel, strlen(g.pModel)) != 0 || pName[strlen(g.pModel)] != '.')
				continue;
			const char* const aTube[] = { g.pNode, 0 };
			HOBJECT hGun = (HOBJECT)(size_t)s_Gun.hObj;
			if (!NodeAxes(hGun, Node(hGun, aTube), a, v))
				return false;
			vEye = v + a[0] * g.vEye[0] + a[1] * g.vEye[1] + a[2] * g.vEye[2];
			vFront = v + a[0] * g.vFront[0] + a[1] * g.vFront[1] + a[2] * g.vFront[2];
			fGlass = g.fGlass;
			return true;
		}
		return false;
	}

	void Scope()
	{
		LTVector vEye, vFront;
		float    fGlass, fTime = g_pGameClientShell->GetFrameTime();
		MOD*     pMod = Var(s_vtScope, 1.0f) != 0.0f && s_pGun && !s_bEmpty ? ScopeMod() : LTNULL;

		s_Gun.bScope = 0;
		if (!pMod || pMod->nZoomLevel < 1 || !ScopeAt(vEye, vFront, fGlass))
		{
			s_fPulled = 0.0f;
			s_fZoom = 1.0f;
			return;
		}

		// From here to there as the trigger is pulled
		float fBase = Var(s_vtScopeBase, 2.5f), fMost = Var(s_vtScopeMost, 0.0f);
		if (fBase < 1.0f)
			fBase = 1.0f;
		if (fMost <= 0.0f)
			fMost = pMod->nZoomLevel == 1 ? 5.0f : pMod->nZoomLevel == 2 ? 8.0f : 12.0f;
		if (fMost < fBase)
			fMost = fBase;
		float fTo = (s_fTrigger - 0.08f) / 0.84f;
		fTo = fTo < 0.0f ? 0.0f : fTo > 1.0f ? 1.0f : fTo;
		float fReal = P5Bullet_RealTime(fTime);
		s_fPulled += (fTo - s_fPulled) * (1.0f - (float)exp(-9.0f * fReal));
		s_fZoom = fBase * (float)pow(fMost / fBase, s_fPulled);
		bool bIn = s_bZoomSound ? fTo > 0.15f : fTo > 0.4f;
		if (bIn != s_bZoomSound)
		{
			const char* pSound = bIn ? pMod->szZoomInSound : pMod->szZoomOutSound;
			if (pSound[0])
				g_pClientSoundMgr->PlaySoundLocal((char*)pSound, SOUNDPRIORITY_MISC_MEDIUM, 0, 55);
			s_bZoomSound = bIn;
		}

		// where the glass is
		// (as large as its cup makes it: more than the models have, for a face
		// that nothing holds still behind it)
		float fSize = Var(s_vtScopeSize, 1.5f), fReal1 = Var(s_vtScopeReal, 0.35f);
		fSize = fSize < 1.0f ? 1.0f : fSize > 2.5f ? 2.5f : fSize;
		s_Gun.fParallax = fReal1 < 0.0f ? 0.0f : fReal1 > 1.0f ? 1.0f : fReal1;
		s_Gun.fTube = fGlass * 1.08f * s_fScale;
		s_Gun.fCup = fSize > 1.01f ? 0.07f * s_fScale : 0.0f;
		LTVector vAt = P8VR_ToWorld(vEye), vFrom = P8VR_ToWorld(vFront), vHead;
		g_pLTClient->GetObjectPos(g_pGameClientShell->GetCamera(), &vHead);
		vAt -= s_vF1 * s_Gun.fCup;
		const LTVector vR1 = Across(s_vU1, s_vF1);		// (a picture is not turned over)
		const LTVector* aAxes[3] = { &vR1, &s_vU1, &s_vF1 };
		s_Gun.Lens[0] = vAt.x;	s_Gun.Lens[1] = vAt.y;	s_Gun.Lens[2] = vAt.z;
		for (int i = 0; i < 3; i++)
		{
			s_Gun.Lens[3 + i * 3] = aAxes[i]->x;
			s_Gun.Lens[4 + i * 3] = aAxes[i]->y;
			s_Gun.Lens[5 + i * 3] = aAxes[i]->z;
		}
		s_Gun.fLens = fGlass * fSize * s_fScale;
		s_Gun.fField = c_fField;
		s_Gun.fZoom = s_fZoom;
		s_Gun.bNight = pMod->bNightVision != 0;
		s_Gun.bScope = 1;

		// Whether an eye is behind it: else nobody sees what it shows
		LTVector vBack = vHead - vAt;
		float    fFar = vBack.Mag(), fScale = Units();
		float    fBehind = -vBack.Dot(s_vF1);
		if (fFar > 0.75f * fScale || fBehind < 0.02f * fScale)
			return;
		LTVector vAside = vBack + s_vF1 * fBehind;
		if ((vAside.Mag() - 0.035f * fScale) * s_Gun.fParallax > fBehind * c_fField + s_Gun.fLens || vAside.Mag() > fBehind * 1.5f + 0.05f * fScale)
			return;
		s_Gun.bScope = 2;

		// what is hit, from the muzzle; and so that this is in the middle
		LTRotation     rRot;
		IntersectQuery q;
		IntersectInfo  i;
		HOBJECT hFilter[] = { g_pLTClient->GetClientObject(), g_pGameClientShell->GetMoveMgr()->GetObject(), LTNULL };
		P8VR_Aim(q.m_From, rRot);
		q.m_To = q.m_From + s_vF * 10000.0f;
		q.m_Flags = INTERSECT_OBJECTS | IGNORE_NONSOLID;
		q.m_FilterFn = ObjListFilterFn;
		q.m_pUserData = hFilter;
		float fHit = g_pLTClient->IntersectSegment(&q, &i) ? (i.m_Point - q.m_From).Mag() : 10000.0f;
		if (fHit < 150.0f)
			fHit = 150.0f;
		// (by its inverse: that is what turns the picture)
		float f = 1.0f / s_fShotFar;
		f += (1.0f / fHit - f) * (1.0f - (float)exp(-14.0f * fReal));
		s_fShotFar = 1.0f / f;
		LTVector vTo = q.m_From + s_vF * s_fShotFar - vFrom;
		vTo.Norm();
		LTVector vF = s_vF1 + (vTo - s_vF);
		vF.Norm();
		LTVector vR = Across(s_vU1, vF);
		vR.Norm();
		LTVector vU = Across(vF, vR);
		const LTVector* aFrom[4] = { &vFrom, &vR, &vU, &vF };
		for (int k = 0; k < 4; k++)
		{
			s_Gun.From[k * 3] = aFrom[k]->x;
			s_Gun.From[1 + k * 3] = aFrom[k]->y;
			s_Gun.From[2 + k * 3] = aFrom[k]->z;
		}
	}
}

// Whether the left trigger is its scope's
bool P8VR_Scope()
{
	if (P8Second_On() && HandsOn())
		return true;				// M-P8-15: it fires
	if (!HandsOn() || Var(s_vtScope, 1.0f) == 0.0f || !s_pGun)
		return false;
	return s_Gun.bScope != 0 || (s_bEmpty && ScopeMod());
}

// (somebody is no wall: a muzzle that is held to him is in him)
static LTBOOL WallFilterFn(HOBJECT hObj, void* pUserData)
{
	uint32 dwUser = 0;
	if (g_pLTClient->GetObjectUserFlags(hObj, &dwUser) == LT_OK && (dwUser & USRFLG_CHARACTER))
		return LTFALSE;
	return ObjListFilterFn(hObj, pUserData);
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
	q.m_FilterFn = WallFilterFn;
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

// M-P8-15: the left hand draws a weapon of its own, puts it back or lets go of it
static void Second(bool bPlay)
{
	VRHands h;
	float   fTime = g_pGameClientShell->GetFrameTime(), fNow = g_pLTClient->GetTime();
	P8SecondHand s;

	memset(&s, 0, sizeof(s));
	bool bKnown = bPlay && Hands(&h) && h.h[0].bKnown;
	s_nLeftPlace = P8H_NONE;
	if (!P8Second_Can())
	{
		if (P8Second_On())
			P8Second_End();
		return;
	}
	if (!bKnown)
	{
		P8Second_Update(s, false);
		return;
	}
	if (fNow < s_fLeftLast || fNow - s_fLeftLast > 0.5f)
		s_bLeftLoose = true;
	s_fLeftLast = fNow;

	LTVector vHand = ToTorso(FromHead(h.h[0].Pos));
	s_nLeftPlace = P8Holster_At(vHand, s_fEyes);
	bool bWas = s_bLeftSqueezed, bToggle = Var(s_vtToggle, 0.0f) != 0.0f;
	s_bLeftSqueezed = h.h[0].fGrip > (bWas ? 0.25f : 0.6f);
	bool bPressed = s_bLeftSqueezed && !bWas;
	CWeaponModel* pModel = g_pGameClientShell->GetWeaponModel();
	WEAPON* pNow = pModel->GetWeapon();

	if (!P8Second_On())
	{
		if (!bPressed || s_nLeftPlace == P8H_NONE || s_nBack >= 0 || s_nWant >= 0 || s_bGrip || s_bLeftHas || P8Reload_Busy() || P8Fist_Holds(P8VR_Hand(0)))
			return;
		int nHas = P8Holster_Has(s_nLeftPlace);
		if (nHas == WMGR_INVALID_ID || !P8Second_Fires(g_pWeaponMgr->GetWeapon((uint8)nHas)) ||
			(s_nLeftPlace != P8H_LEFT && pNow && pNow->nId == nHas))
			return;
		P8Second_Draw(nHas);
		bPressed = s_bLeftLoose = false;
	}
	WEAPON* pWeapon = g_pWeaponMgr->GetWeapon((uint8)P8Second_Id());
	if (!pWeapon || (P8Second_Long() && pNow && pNow->nId == P8Second_Id() && !s_bEmpty && s_nWant < 0 && s_nBack < 0))
	{
		P8Second_End();					// (chosen for the right hand some other way)
		return;
	}

	float    p[3];
	LTVector vF, vU;
	SecondAt(h, fTime, p, vF, vU);
	s.bKnown = true;
	RoomPos(h.h[0].Pos, s.vHand);
	RoomPos(p, s.vAt);
	s.vF = FromBody(vF);
	s.vU = FromBody(vU);
	s.vR = Across(s.vU, s.vF);
	float fScale = c_fLife * Var(s_vtSize, 1.0f);
	const char* pName = strrchr(pWeapon->szPVModel, '\\');
	pName = pName ? pName + 1 : pWeapon->szPVModel;
	for (int i = 0; i < (int)(sizeof(c_Guns) / sizeof(c_Guns[0])); i++)
		if (_strnicmp(pName, c_Guns[i].pModel, strlen(c_Guns[i].pModel)) == 0 && pName[strlen(c_Guns[i].pModel)] == '.')
		{
			LTVector d = Vec(c_Guns[i].vMuzzle) - Vec(c_Guns[i].vHandle), x = Vec(c_Guns[i].vX), y = Vec(c_Guns[i].vY), z = Across(x, y);
			s.vMuzzle.Init((x.x * d.x + y.x * d.y + z.x * d.z) * fScale, (x.y * d.x + y.y * d.y + z.y * d.z) * fScale,
						   (x.z * d.x + y.z * d.y + z.z * d.z) * fScale);
			s.nNode = c_Guns[i].nNode;
			s.vX = x;
			s.vY = y;
			s.vHandle = Vec(c_Guns[i].vHandle);
		}
	s.fScale = fScale;
	s.fReach = s.vMuzzle.Mag();
	s.fTrigger = h.h[0].fTrigger;
	s.bBelt = P8Holster_Belt(vHand, s_fEyes);
	s.vVel = s_vLeftVel;
	s.vTurn = s_vLeftTurn;
	s.fCm = Units() * 0.01f;
	s.fTime = fTime;

	// M-P8-42: its own button, as the other gun has one
	if (h.bLeftUpper && !s_bLeftUpper && s_nMain)
	{
		if (s_pGun && !s_bEmpty)
			P8Second_Button(s);
		else
			s_fEjects = fNow + 2.0f;		// (alone, it is the weapon in a moment: Who)
	}
	s_bLeftUpper = h.bLeftUpper != 0;

	if (s_bLeftSqueezed)
		s_bLeftLoose = false;
	if ((bToggle ? bPressed : !s_bLeftSqueezed && !s_bLeftLoose) && s_nBack < 0)
	{
		bool bPlace = s_nLeftPlace != P8H_NONE && P8Holster_For(pWeapon) == (s_nLeftPlace == P8H_LEFT ? P8H_HIP : s_nLeftPlace);
		if (bPlace)
		{
			P8Holster_Put(s_nLeftPlace, P8Second_Id());
			P8Second_End();
			Buzz(0, 0.5f, 35);
			P8Sound_Away(pWeapon, s.vAt);
			return;
		}
		LTVector vBody;
		g_pLTClient->Physics()->GetVelocity(g_pGameClientShell->GetMoveMgr()->GetObject(), &vBody);
		s.vVel += vBody;
		P8Second_Fall(s);
		return;
	}
	P8Second_Update(s, true);
}

// What goes with the scene: the dot where it points, and what stays before
// the eyes
static void SendGun()
{
	s_Gun.bDot = s_Gun.bScope = s_Gun.bTake = 0;
	{
		// M-P8-12: what the left hand points at
		VRHands  h;
		LTVector vHand(0.0f, 0.0f, 0.0f), vDir(0.0f, 0.0f, 1.0f), vAt, vCam;
		const int nTakes = !s_nMain && s_pGun && !s_bEmpty && s_bHeld ? 1 : 0;	// (the left one, unless it has the weapon)
		Straight straight;
		bool     bOn = s_bView && Hands(&h) && h.h[nTakes].bKnown;
		if (bOn)
		{
			RoomPos(h.h[nTakes].Pos, vHand);
			RoomDir(h.h[nTakes].Aim, 2, vDir);
		}
		P8Take_Hand(nTakes);
		if (P8Take_Update(bOn, vHand, vDir, vAt) && Var(s_vtTakeDot, 0.0f) > 0.0f)
		{
			g_pLTClient->GetObjectPos(g_pGameClientShell->GetCamera(), &vCam);
			s_Gun.bTake = 1;
			s_Gun.Take[0] = vAt.x;
			s_Gun.Take[1] = vAt.y;
			s_Gun.Take[2] = vAt.z;
			s_Gun.fTake = (vAt - vCam).Mag() * 0.006f * Var(s_vtTakeDot, 0.0f);
		}
	}
	Second(s_bView && s_bHeld);			// M-P8-15
	HOBJECT hSecond = P8Second_Object();
	s_Gun.hSecond = (unsigned int)(size_t)hSecond;
	s_Gun.nSecond[0] = hSecond ? Node(hSecond, c_LWrist) : -1;
	s_Gun.nSecond[1] = hSecond ? Node(hSecond, c_RWrist) : -1;
	s_Gun.nSecondOut = hSecond ? P8Second_Out() : -1;
	s_Gun.nSecondSwing = hSecond ? P8Second_Swing(s_Gun.SecondSwing) : -1;
	// M-P8-32: held by its handle it has a hand of its own, and not the one that
	// belongs to the other weapon
	s_Gun.bHeld2 = 0;
	s_Gun.bRight2 = !s_nMain;	// M-P8-39: (then what is not the weapon's hand is the right one)
	if (hSecond && !P8Second_Long())
	{
		const char* const* aNames[5] = { c_RArm, c_RWrist, c_RMid, c_RPoint, c_RPinky };
		LTVector vAt, vR;
		s_Gun.bHeld2 = 1;
		for (int i = 0; i < 5; i++)
		{
			s_Gun.nHeld2[i] = Node(hSecond, aNames[i]);
			if (s_Gun.nHeld2[i] < 0)
				s_Gun.bHeld2 = 0;
		}
		P8Second_Mirror(vAt, vR);
		for (int i = 0; i < 3; i++)
		{
			s_Gun.MirrorAt[i] = vAt[i];
			s_Gun.Mirror[i] = vR[i];
		}
		if (s_Gun.bHeld2)
			s_Gun.nGone |= 1;
	}
	P8Drop_Update(g_pGameClientShell->GetFrameTime());
	for (int i = 0; i < 2; i++)			// M-P8-39
	{
		HOBJECT hBare = P8Drop_Bare(i);
		s_Gun.hBare[i] = (unsigned int)(size_t)hBare;
		if (hBare)
			P8VR_Wrists(hBare, s_Gun.nBare[i]);
	}
	P8Knife_Show(&s_Gun);				// M-P8-25
	s_Gun.nLitter = 0;
	P8Litter_Update(g_pGameClientShell->GetFrameTime(), s_bView && s_bHeld ? &s_Gun : LTNULL);	// M-P8-16
	ShowPlaces(s_bView && s_bHeld);		// M-P8-07
	s_Gun.hRide = 0;
	if (s_hRide && RidesFree())			// M-P5-44: her own bars are before her
	{
		s_Gun.hRide = (unsigned int)(size_t)s_hRide;
		for (int i = 0; i < 3; i++)
			s_Gun.nRide[i] = Node(s_hRide, s_aRideBars[i]);
	}
	s_hRide = LTNULL;
	if (!s_bView || !s_bHeld)
	{
		s_Gun.bOn = s_Gun.bLeftGun = 0;
		plat_VRGun(&s_Gun, 0);
		return;
	}
	CWeaponModel* pWeapon = g_pGameClientShell->GetWeaponModel();
	// M-P5-50: the zip cord always has one, green and large where it would hold:
	// nobody hits a hook that he cannot aim at
	AMMO* pAmmo = pWeapon ? g_pWeaponMgr->GetAmmo(pWeapon->GetAmmoId()) : LTNULL;
	const bool  bCord = pAmmo && pAmmo->eInstDamageType == DT_GADGET_ZIPCORD;
	const float fDot = bCord && Var(s_vtDot, 0.0f) < 1.0f ? 1.0f : Var(s_vtDot, 0.0f);
	s_Gun.bDotHolds = 0;
	if (fDot > 0.0f && !s_bEmpty && pWeapon && !pWeapon->IsDisabled() && !pWeapon->IsMeleeWeapon() && (bCord || g_pInterfaceMgr->IsCrosshairOn()))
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
		s_Gun.fDot = (vAt - vCam).Mag() * 0.006f * fDot;
		P5HookSpot spot;
		if (bCord && !g_pGameClientShell->GetMoveMgr()->IsZipCordOn() && P5Hook_Find(q.m_From, s_vF, &spot))
		{
			s_Gun.bDotHolds = 1;
			for (int k = 0; k < 3; k++)
				s_Gun.Dot[k] = spot.vPoint[k];
			s_Gun.fDot = (spot.vPoint - vCam).Mag() * 0.018f * fDot;
		}
	}
	Scope();			// M-P8-08
	g_pInterfaceMgr->P8VR_Overlays(s_Gun.hHead, 8);
	s_Gun.bLeftGun = 0;					// (said once a picture: P8VR_Hold)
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
	s_vtDot.Init(g_pLTClient, "VRAimDot", LTNULL, 0.0f);
	s_vtClose.Init(g_pLTClient, "VRCloseUp", LTNULL, 1.0f);
	s_vtTakeDot.Init(g_pLTClient, "VRTakeDot", LTNULL, 0.0f);
	P8Take_Init();		// M-P8-12
	s_vtTwoHands.Init(g_pLTClient, "VRTwoHands", LTNULL, 1.0f);
	s_vtSpread.Init(g_pLTClient, "VRSpread", LTNULL, 0.0f);
	s_vtLeftHolds.Init(g_pLTClient, "VRLeftHolds", LTNULL, 1.0f);
	s_vtWatch.Init(g_pLTClient, "VRWatch", LTNULL, 1.0f);
	s_vtWatchSize.Init(g_pLTClient, "VRWatchSize", LTNULL, 34.0f);
	P8Reload_Init();
	P8Fist_Init();
	P8Knife_Init();
	P8Holster_Init();
	P8Second_Init();
	P8Litter_Init();
	P8Sound_Init();
	s_vtScope.Init(g_pLTClient, "VRScope", LTNULL, 1.0f);
	s_vtScopeBase.Init(g_pLTClient, "VRScopeZoom", LTNULL, 2.5f);
	s_vtScopeSize.Init(g_pLTClient, "VRScopeSize", LTNULL, 1.5f);
	s_vtScopeReal.Init(g_pLTClient, "VRScopeParallax", LTNULL, 0.35f);
	s_vtScopeMost.Init(g_pLTClient, "VRScopeZoomMost", LTNULL, 0.0f);
	s_vtSteady.Init(g_pLTClient, "VRSteady", LTNULL, 1.0f);
	s_vtRecoil.Init(g_pLTClient, "VRRecoil", LTNULL, 1.0f);
	s_vtDrop.Init(g_pLTClient, "VRDropGun", LTNULL, 1.0f);
	s_vtToggle.Init(g_pLTClient, "VRGripToggle", LTNULL, 0.0f);
	s_vtFlash.Init(g_pLTClient, "VRMuzzleFlash", LTNULL, 0.35f);
	P8Ride_Init();
	s_vtCuff.Init(g_pLTClient, "VRCuff", LTNULL, 0.12f);
	s_vtScale.Init(g_pLTClient, "VRScale", LTNULL, c_fLifeSize / 1.1f);
	s_vtSnap.Init(g_pLTClient, "VRSnapTurn", LTNULL, 0.0f);
	s_vtTurnSpeed.Init(g_pLTClient, "VRTurnSpeed", LTNULL, 120.0f);
}

bool P8VR_On()		{ return plat_VROn() != 0; }
bool P8VR_CloseUp()	{ return P8VR_On() && Var(s_vtClose, 1.0f) != 0.0f; }
bool P8VR_View()	{ return s_bView; }

// ----------------------------------------------------------------------- //
//
//	M-P8-17: what she does not see with her own eyes
//
//	Cut-scenes, vehicles, her death, the view from behind: the game has a
//	camera for each, and the player's head is where that is.  It is carried
//	and turned as the camera is, but never tilted: the horizon stays level.
//	At a cut what the new shot looks at is before the player, wherever he
//	happens to look then.  Behind menus the world stands as it was last.
//
// ----------------------------------------------------------------------- //

namespace
{
	enum { SHOT_NONE, SHOT_OWN, SHOT_RIDE, SHOT_FILM, SHOT_DEAD };
	int			s_nShotCentred;
	// s_bShot: this scene is one; s_bAsked: the world was seen at all
	bool		s_bBehind;				// the scene is behind a menu
	LTVector	s_vShot;
	float		s_fShot;				// the camera's turn
	float		s_fShotHead;			// the head's at the cut, and its place
	float		s_aShotHead[3];
	float		s_fShotRoom;			// how the room is turned in the world
	float		s_aAsk[9];
	VRGun		s_Other;
	const float	c_aOn[2][2] = { { -9.5f, 3.5f }, { -11.5f, 3.0f } };	// units up and forward: motorcycle, snowmobile

	float Turn(float f)
	{
		while (f > MATH_PI)
			f -= MATH_CIRCLE;
		while (f < -MATH_PI)
			f += MATH_CIRCLE;
		return f;
	}

	void Ask(const LTVector& vAt, const float* pHead, float fRoom)
	{
		GameState e = g_pInterfaceMgr->GetGameState();
		float a[9] = { vAt.x, vAt.y, vAt.z, pHead[0], pHead[1], pHead[2], fRoom, Units(), e == GS_PLAYING ? 0.0f : 1.0f };
		memcpy(s_aAsk, a, sizeof(a));
		s_bAsked = true;
		plat_VRScene(s_aAsk);
	}

	// The space before the camera where it is in the world, as large as life
	void Before(VRGun& g, const LTVector& vAt, LTRotation& rRot, float fScale)
	{
		LTVector vU, vR, vF;
		g_pLTClient->GetRotationVectors(&rRot, &vU, &vR, &vF);
		memset(&g, 0, sizeof(g));
		const LTVector* aAxes[3] = { &vR, &vU, &vF };
		for (int i = 0; i < 3; i++)
		{
			g.Hand[i] = aAxes[i]->x * fScale;
			g.Hand[4 + i] = aAxes[i]->y * fScale;
			g.Hand[8 + i] = aAxes[i]->z * fScale;
		}
		g.Hand[3] = vAt.x;
		g.Hand[7] = vAt.y;
		g.Hand[11] = vAt.z;
		g.bOn = 1;
		g.fScale = fScale;
		g.fFlash = 1.0f;
		for (int j = 0; j < 5; j++)
			g.nLeft[j] = g.nRight[j] = -1;
		g.nSecond[0] = g.nSecond[1] = -1;
		g.nTip = 2;
	}

	void Shot(HLOCALOBJ hCamera)
	{
		float    p[7];
		int      nCentred;
		LTVector vPos, vU, vR, vF;
		LTRotation rRot;

		plat_VRKick();					// (not afterwards)
		if (!plat_VRHead(p, &nCentred))
			return;
		g_pLTClient->GetObjectPos(hCamera, &vPos);
		g_pLTClient->GetObjectRotation(hCamera, &rRot);
		g_pLTClient->GetRotationVectors(&rRot, &vU, &vR, &vF);
		// (straight down or up, the way its upper edge is)
		LTVector v = vF.y < -0.96f ? vU : vF.y > 0.96f ? vU * -1.0f : vF;
		float fTurn = (float)atan2(v.x, v.z);

		int nShot = OwnEyes() ? SHOT_OWN : FirstPerson() ? SHOT_RIDE :
			g_pGameClientShell->IsPlayerDead() && !g_pGameClientShell->IsUsingExternalCamera() ? SHOT_DEAD : SHOT_FILM;
		if (nShot == SHOT_RIDE)
			fTurn = g_pGameClientShell->GetYaw();

		float fFar = 100.0f + 4000.0f * g_pGameClientShell->GetFrameTime();
		bool  bCut = nShot != s_nShot || nCentred != s_nShotCentred ||
			(nShot == SHOT_FILM && ((vPos - s_vShot).Mag() > fFar || fabs(Turn(fTurn - s_fShot)) > 0.6f));
		// M-P8-36: a headset says that it is centred anew a little before it is so.
		// From behind her there is no next cut to put that right: her head is where
		// it is until then
		static float s_fSettle;
		static int   s_nSettle;
		if (nCentred != s_nShotCentred)
		{
			s_fSettle = 1.0f;
			s_nSettle = 12;
		}
		else
		{
			s_fSettle -= g_pGameClientShell->GetFrameTime();
			s_nSettle -= s_nSettle > 0;
		}
		if (nShot == SHOT_FILM && P6Tac_Outside() && (s_fSettle > 0.0f || s_nSettle > 0))
			bCut = true;
		if (bCut)
		{
			memcpy(s_aShotHead, p, sizeof(s_aShotHead));
			s_fShotHead = p[3];
			// (she falls as she stood)
			if (nShot == SHOT_DEAD)
				s_fShotRoom = s_nShot == SHOT_NONE && s_bAsked ? s_aAsk[6] : fTurn - p[3];
		}
		s_nShot = nShot;
		s_nShotCentred = nCentred;
		s_vShot = vPos;
		s_fShot = fTurn;
		if (nShot != SHOT_DEAD)
			s_fShotRoom = Turn(fTurn - s_fShotHead);
		// M-P8-18: she sits a little higher than the flat view has it
		LTVector vEye = vPos;
		if (nShot == SHOT_RIDE)
			vEye.y += c_fSits * Units();
		Ask(vEye, s_aShotHead, s_fShotRoom);
		s_bShot = true;

		// M-P8-36: a dot on what she would hit
		LTVector vHit;
		if (nShot == SHOT_FILM && P6Tac_Outside() && g_pInterfaceMgr->IsCrosshairOn() && P5Third_At(vHit))
		{
			Before(s_Other, vPos, rRot, 1.0f);
			s_Other.bDot = 1;
			for (int i = 0; i < 3; i++)
				s_Other.Dot[i] = vHit[i];
			s_Other.fDot = (vHit - vPos).Mag() * 0.006f;
			plat_VRGun(&s_Other, 0);
		}

		if (nShot == SHOT_RIDE)
		{
			// the handlebars with her hands on them, upright as the rest of it is
			LTRotation rRide;
			g_pLTClient->SetupEuler(&rRide, 0.0f, fTurn, 0.0f);
			// (flat they are where they look well; here on the one below her)
			CVehicleMgr* pRide = g_pGameClientShell->GetMoveMgr()->GetVehicleMgr();
			const float* pOn = c_aOn[pRide->GetPhysicsModel() == PPM_SNOWMOBILE];
			LTVector vOn(vPos.x + (float)sin(fTurn) * pOn[1], vPos.y + pOn[0], vPos.z + (float)cos(fTurn) * pOn[1]);
			Before(s_Other, vOn, rRide, c_fLife);
			s_Other.fCuff = Var(s_vtCuff, 0.12f);
			P8Ride_Hands(s_Other, pRide->GetVehicleModel(), vEye, s_aShotHead, s_fShotRoom, Units());
			s_Other.hRide = (unsigned int)(size_t)s_hRide;
			for (int i = 0; i < 3; i++)
				s_Other.nRide[i] = s_hRide ? Node(s_hRide, s_aRideBars[i]) : -1;
			s_hRide = LTNULL;		// (told anew every frame)
			plat_VRGun(&s_Other, P8Ride_Busy());
			s_LastGun = s_Other;
		}
	}

	// What the glasses or a weapon without a scope of its own enlarge: a round
	// glass before the eyes, with the world around it
	void Glass(HLOCALOBJ hCamera, const LTVector& vPos)
	{
		LTVector   vU, vR, vF;
		LTRotation rRot;
		float      fX = 0.0f, fY = 0.0f;

		g_pLTClient->GetObjectRotation(hCamera, &rRot);
		g_pLTClient->GetRotationVectors(&rRot, &vU, &vR, &vF);
		g_pLTClient->GetCameraFOV(hCamera, &fX, &fY);
		if (s_Gun.bOn)
			s_Other = s_Gun;
		else
			Before(s_Other, vPos, rRot, 1.0f);
		VRGun& g = s_Other;
		float  fScale = Units();
		LTVector vAt = vPos + vF * (0.36f * fScale);
		const LTVector* aRows[4] = { &vAt, &vR, &vU, &vF };
		for (int i = 0; i < 4; i++)
		{
			g.Lens[i * 3] = aRows[i]->x;
			g.Lens[i * 3 + 1] = aRows[i]->y;
			g.Lens[i * 3 + 2] = aRows[i]->z;
		}
		memcpy(g.From, g.Lens, sizeof(g.From));
		g.From[0] = vPos.x;
		g.From[1] = vPos.y;
		g.From[2] = vPos.z;
		g.bScope = 2;
		g.bEmpty = 0;
		g.fLens = 0.15f * fScale;
		g.fTube = g.fLens * 1.04f;
		g.fCup = 0.015f * fScale;
		g.fParallax = 0.0f;
		g.fField = 0.47f;
		// (as much as the flat picture's: that is 90 degrees wide)
		g.fZoom = fY > 0.02f ? 0.75f / (float)tan(fY * 0.5f) : 1.0f;
		g.fZoom = g.fZoom < 1.0f ? 1.0f : g.fZoom > 20.0f ? 20.0f : g.fZoom;
		plat_VRGun(&g, 0);
	}
}

// M-P5-44: the handlebars as a thing in the world, where the vehicle below her has
// them, and turned as her hands turn them.  They are looked at in the space of
// the player's view first, as that is where they were made for
void P8VR_Bars(CVehicleMgr* pRide)
{
	HOBJECT hBars = pRide->GetVehicleModel();
	if (!hBars || !s_bSeat || !s_bBody)
		return;
	const float fTurn = g_pGameClientShell->GetPlayerYaw();
	const float* pOn = c_aOn[pRide->GetPhysicsModel() == PPM_SNOWMOBILE];
	LTVector   vOn(s_vSeatEye.x + (float)sin(fTurn) * pOn[1], s_vSeatEye.y + pOn[0], s_vSeatEye.z + (float)cos(fTurn) * pOn[1]);
	LTVector   vOne(1.0f, 1.0f, 1.0f), vOff = pRide->GetVehicleOffset(), vEye, vU, vR, vF;
	LTRotation rNone, rRide;
	static VRGun g;

	rNone.Init();
	g_pLTClient->SetupEuler(&rRide, 0.0f, fTurn, 0.0f);
	Before(g, vOn, rRide, c_fLife);
	pRide->TurnBars(LTNULL);
	pRide->ShowHands(true, true);
	g_pLTClient->SetObjectScale(hBars, &vOne);
	g_pLTClient->SetObjectRotation(hBars, &rNone);
	g_pLTClient->SetObjectPos(hBars, &vOff, LTTRUE);
	g_pLTClient->GetObjectPos(g_pGameClientShell->GetCamera(), &vEye);
	P8Ride_May(MayRide(0), MayRide(1));
	P8Ride_Hands(g, hBars, vEye, s_aHead, s_fBody, Units());
	s_vGripEye = s_vSeatEye;
	s_fGripTurn = fTurn;

	// what turns them, for the joint where it is in the world
	g_pLTClient->GetRotationVectors(&rRide, &vU, &vR, &vF);
	const LTVector aW[3] = { vR, vU, vF };			// (columns)
	const float* M = g.Move[0].M;
	LTMatrix T;
	T.Identity();
	float R[3][3];
	for (int r = 0; r < 3; r++)
		for (int c = 0; c < 3; c++)
		{
			R[r][c] = 0.0f;
			for (int i = 0; i < 3; i++)
				for (int j = 0; j < 3; j++)
					R[r][c] += (r == 0 ? aW[i].x : r == 1 ? aW[i].y : aW[i].z) * M[i * 4 + j] * (c == 0 ? aW[j].x : c == 1 ? aW[j].y : aW[j].z);
			T.m[r][c] = R[r][c];
		}
	const LTVector vMove = (vR * M[3] + vU * M[7] + vF * M[11]) * c_fLife;
	const float aOn[3] = { vOn.x, vOn.y, vOn.z }, aMove[3] = { vMove.x, vMove.y, vMove.z };
	for (int r = 0; r < 3; r++)
		T.m[r][3] = aOn[r] - (R[r][0] * aOn[0] + R[r][1] * aOn[1] + R[r][2] * aOn[2]) + aMove[r];
	if (g.nMoves > 0)
		pRide->TurnBars(&T);
	pRide->ShowHands(P8Ride_Holds(0), P8Ride_Holds(1));

	LTVector vScale(c_fLife, c_fLife, c_fLife), vAt = vOn + (vR * vOff.x + vU * vOff.y + vF * vOff.z) * c_fLife;
	g_pLTClient->SetObjectScale(hBars, &vScale);
	g_pLTClient->SetObjectRotation(hBars, &rRide);
	g_pLTClient->SetObjectPos(hBars, &vAt, LTTRUE);
}

float P8VR_Metre() { return Units(); }
int   P8VR_WorldSize() { return (int)floor(100.0f * c_fLifeSize / Units() + 0.5f); }
float P8VR_ScaleOf(int nPercent) { return 100.0f * c_fLifeSize / (float)(nPercent < 10 ? 10 : nPercent); }

void P8VR_Turned(float fHow)
{
	s_fBody += fHow;
	s_fLastYaw += fHow;
}

float P8VR_RideStick() { return RidesFree() ? s_fRideStick : 0.0f; }

bool P8VR_Scene()	{ return s_bView || s_bShot; }
bool P8VR_Rides()	{ return P8VR_On() && Rides(); }

// The handlebars before her are all that the game has for her own eyes: below
// them is the one that others see her on
bool P8VR_Vehicle(HOBJECT hObj)
{
	if (!P8VR_Rides() || !FirstPerson() || !P5Seat_Is(hObj))
		return false;
	s_hRide = hObj;
	return true;
}

void P8VR_Room(int nState)
{
	if (P8VR_On())
		plat_VRRoom(nState != GS_UNDEFINED && nState != GS_MOVIE && nState != GS_SPLASHSCREEN);
}

void P8VR_Behind(HLOCALOBJ hCamera, bool bFog)
{
	if (!P8VR_On() || !hCamera || !s_bAsked || !g_pGameClientShell->IsInWorld())
		return;
	// (menus have no fog)
	if (bFog)
		WriteConsoleInt("FogEnable", 1);
	s_aAsk[8] = 2.0f;
	plat_VRScene(s_aAsk);
	if (s_LastGun.bOn)
		plat_VRGun(&s_LastGun, 0);
	g_pLTClient->Start3D();
	g_pLTClient->RenderCamera(hCamera);
	g_pLTClient->End3D();
	if (bFog)
		WriteConsoleInt("FogEnable", 0);
	plat_VRFade(0.5f);					// (it is not what is looked at)
	s_bBehind = true;
}

void P8VR_Camera(LTVector& vPos)
{
	float p[7], fScale = Units();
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
		s_fTorso = p[3];
		memcpy(s_aLast, p, sizeof(s_aLast));
	}

	// M-P5-44: on a vehicle she sits, and her head goes about over the seat
	if (RidesFree())
	{
		if (!s_bSeat || nCentred != s_nSeatCentred)
			memcpy(s_aSeat, p, sizeof(s_aSeat));
		s_bSeat = true;
		s_nSeatCentred = nCentred;
		s_vSeatEye = vPos;
		float x = (p[0] - s_aSeat[0]) * fScale, z = (p[2] - s_aSeat[2]) * fScale, y = (p[1] - s_aSeat[1]) * fScale;
		float c = (float)cos(s_fBody), s = (float)sin(s_fBody);
		s_vOff.Init(x * c + z * s, 0.0f, z * c - x * s);
		if (s_vOff.Mag() > 40.0f)
			s_vOff *= 40.0f / s_vOff.Mag();
		vPos += s_vOff;
		vPos.y += c_fSits * fScale + (y > 25.0f ? 25.0f : y < -35.0f ? -35.0f : y);
		memcpy(s_aLast, p, sizeof(s_aLast));
		memcpy(s_aHead, p, sizeof(s_aHead));
		s_fHeadYaw = p[3];
		s_bHead = true;
		return;
	}
	if (s_bSeat)
	{
		s_bSeat = false;
		if (s_vOff.Mag() > c_fInside)
			s_vOff *= c_fInside / s_vOff.Mag();
		P8Ride_End();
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
	s_fHeadYaw = p[3];
	s_bHead = true;
}

bool P8VR_Look(LTFLOAT* pYaw, LTFLOAT* pPitch, float* pOffsets)
{
	float p[7];
	int   nCentred;

	// M-P8-36: from behind her the right stick aims, as on a screen, and the head
	// only looks about; to the sides in steps if the player has it so
	const bool bOutside = P6Tac_Outside() && P5Third_On();
	plat_VROutside(bOutside);
	if (bOutside && plat_VRHead(p, &nCentred))
	{
		const float fStep = Var(s_vtSnap, 0.0f);
		if (plat_VRKick())
			P5Kick_Command();
		if (fStep > 0.0f)
		{
			pOffsets[0] = 0.0f;
			if (!s_bTurned && fabs(p[5]) > 0.7f && fabs(p[5]) > fabs(p[6]))
			{
				*pYaw += DEG2RAD(p[5] > 0.0f ? fStep : -fStep);
				s_bTurned = true;
			}
			else if (fabs(p[5]) < 0.4f)
				s_bTurned = false;
		}
	}

	if (!P8VR_On() || !OwnEyes() || !plat_VRHead(p, &nCentred))
	{
		s_bBody = false;
		return false;
	}

	if (plat_VRKick())
		P5Kick_Command();
	if (s_nWant >= 0)				// M-P8-07
	{
		int nCommand = g_pWeaponMgr->GetCommandId(s_nWant);
		s_nWant = -1;
		g_pGameClientShell->GetWeaponModel()->ChangeWeapon((uint8)nCommand, LTFALSE);
	}

	// what else has turned her since: a loaded game, a key
	if (s_bBody)
		s_fBody += *pYaw - s_fLastYaw;
	else
		s_fBody = *pYaw - p[3];
	s_bBody = true;

	// smoothly, or in steps; not while the stick is pushed up or down
	float fSnap = Var(s_vtSnap, 0.0f), fStick = p[5];
	s_fRideStick = fabs(p[6]) > fabs(fStick) + 0.3f ? 0.0f : fStick;
	if (RidesFree())
		fStick = 0.0f;					// (M-P5-44: the vehicle turns her)
	if (fabs(p[6]) > (fSnap > 0.0f ? fabs(fStick) : fabs(fStick) + 0.45f))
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
	{
		// from nothing at the edge of the dead zone on, and by the player's own
		// time, in bullet time too
		float f = (float)(fabs(fStick) - 0.15f) / 0.85f, fSpeed = Var(s_vtTurnSpeed, 120.0f);
		s_fBody += DEG2RAD(fSpeed) * (fStick > 0.0f ? f : -f) * P5Bullet_RealTime(g_pGameClientShell->GetFrameTime());
	}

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

	plat_VRWatch(Var(s_vtWatch, 1.0f) != 0.0f, Var(s_vtWatchSize, 34.0f) * 0.01f);		// M-P8-10
	s_bView = P8VR_On() && s_bHead && s_bBody && OwnEyes();
	s_bShot = s_bBehind = false;
	SendGun();			// M-P8-02
	s_LastGun = s_Gun;
	if (!P8VR_On())
		return;
	if (!s_bView)
	{
		Shot(hCamera);	// M-P8-17
		return;
	}
	s_nShot = SHOT_NONE;

	LTVector vPos;
	g_pLTClient->GetObjectPos(hCamera, &vPos);

	if (bZoomed)
		Glass(hCamera, vPos);
	Ask(vPos, s_aHead, s_fBody);
}

bool P8VR_Fade(LTFLOAT fDark)
{
	if (!P8VR_Scene() || s_bBehind)
		return false;
	plat_VRFade(fDark);
	return true;
}

#endif // NOLF_NATIVE
