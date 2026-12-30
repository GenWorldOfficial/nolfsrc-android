// ----------------------------------------------------------------------- //
//
// MODULE  : p5_third.cpp
//
// PURPOSE : Package P5 (MODERN.md), M-P5-34: over the shoulder.
//
//           The game has a chase view (the mpasscam cheat) that was never
//           finished: straight behind her, without a reticle, shots leaving
//           along the gun wherever that points, and feet that slide.  In
//           single player the cheat now switches this on instead:
//
//           - The camera is behind her right shoulder, or the left one while
//             she leans that way, and comes closer where there is no room.
//             The zoom button brings it in to aim; a weapon with a scope is
//             looked through as ever.
//           - What the reticle is on is what she shoots at, from her eyes.
//             Where something nearer is in her way a mark shows it.
//           - Her body is the retail animations with this on top.  The legs
//             play forward or backward and turn the way she goes; they are
//             as fast as she is, and a foot that is on the ground stays
//             where it is (and on the ground: stairs, slopes).  The trunk
//             turns back and bends until the gun points where she aims.
//             She leans from the hips, and kicks.  On a ladder (M-P5-47)
//             her hands and feet take hold and stay there as she goes past.
//
//           The server is asked for the animations (plat_ThirdLegs), and
//           has nothing else to do with it.
//
//           The native port only (NOLF_NATIVE), and single player.
//
// ----------------------------------------------------------------------- //

#include "stdafx.h"
#include "cshell/p5_third.h"

#ifdef NOLF_NATIVE

#include "GameClientShell.h"
#include "InterfaceMgr.h"
#include "ClientUtilities.h"
#include "CommandIDs.h"
#include "VehicleMgr.h"
#include "VarTrack.h"
#include "cshell/p5_lean.h"
#include "cshell/p5_stance.h"
#include "cshell/p6_tactical.h"
#include "p6_shape.h"
#include "cshell/p2_bighead.h"
#include "cshell/p8_vr.h"

extern CGameClientShell* g_pGameClientShell;

// native/plat/nolfplat_system.cpp: which way her legs go: 0 as ever, else
// 1 standing, 2 forward, 3 backward; and whether at a run
extern "C" void plat_ThirdLegs(int nWay, int bRun);

namespace
{
	VarTrack s_vtOn, s_vtBack, s_vtSide, s_vtUp, s_vtFeet, s_vtLeft;

	bool     s_bAim;
	float    s_fAim;				// 0..1, on the way there
	float    s_fSide = 1.0f;		// 1 the right shoulder, -1 the left
	enum { N_BODY, N_TORSO, N_CHEST, N_NECK, N_HEAD, N_HIPL, N_KNEEL, N_FOOTL, N_HIPR, N_KNEER, N_FOOTR, N_ARML, N_ARMR, N_HANDR, N_HANDL, N_ELBL, N_ELBR, NUM_N };
	HOBJECT  MyBody();				// the player's, while it is posed
	int      MyNode(int i);
	float    s_fDead;				// 0..1, the camera is looking after her
	LTVector s_vDead;
	bool     s_bOther;				// the other one for want of room
	bool     s_bLeft;				// where it is, or is going
	bool     s_bChosen;				// the player's word, over a lean or a wall
	float    s_fFree = 1.0f;		// how much of the way back is free
	float    s_fEyeY;				// what stairs do to it, evened
	bool     s_bEye;
	LTVector s_vCam, s_vEye;
	LTRotation s_rCam;
	float    s_fDist = 100.0f;		// from her to the camera
	float    s_fSeen = 1000.0f;		// ..and to what the reticle is on

	// ---- vectors ---------------------------------------------------------

	struct Mat3
	{
		LTVector x, y, z;		// columns

		LTVector Mul(const LTVector& v) const { return x * v.x + y * v.y + z * v.z; }
		Mat3 Mul(const Mat3& m) const { Mat3 r; r.x = Mul(m.x); r.y = Mul(m.y); r.z = Mul(m.z); return r; }
		Mat3 Transposed() const
		{
			Mat3 r;
			r.x = LTVector(x.x, y.x, z.x); r.y = LTVector(x.y, y.y, z.y); r.z = LTVector(x.z, y.z, z.z);
			return r;
		}
	};

	float Dot(const LTVector& a, const LTVector& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
	LTVector Cross(const LTVector& a, const LTVector& b)
	{
		return LTVector(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
	}
	float Len(const LTVector& a) { return (float)sqrt(Dot(a, a)); }
	LTVector Unit(const LTVector& a, const LTVector& vElse)
	{
		float f = Len(a);
		return f > 0.0001f ? a * (1.0f / f) : vElse;
	}
	float Clamp(float f, float a, float b) { return f < a ? a : f > b ? b : f; }
	float Mix(float a, float b, float f) { return a + (b - a) * f; }
	float Smooth(float f) { return f * f * (3.0f - 2.0f * f); }
	float Angle(float a)			// -pi..pi
	{
		while (a > MATH_PI)	 a -= MATH_CIRCLE;
		while (a < -MATH_PI) a += MATH_CIRCLE;
		return a;
	}
	// towards fTo, the same whatever the frame rate
	float Near(float f, float fTo, float fRate, float fTime) { return fTo + (f - fTo) * (float)exp(-fRate * fTime); }

	Mat3 About(const LTVector& a, float f)			// a turn by f about the unit vector a
	{
		float c = (float)cos(f), s = (float)sin(f), t = 1.0f - c;
		Mat3  m;
		m.x = LTVector(t * a.x * a.x + c, t * a.x * a.y + s * a.z, t * a.x * a.z - s * a.y);
		m.y = LTVector(t * a.x * a.y - s * a.z, t * a.y * a.y + c, t * a.y * a.z + s * a.x);
		m.z = LTVector(t * a.x * a.z + s * a.y, t * a.y * a.z - s * a.x, t * a.z * a.z + c);
		return m;
	}

	// the least turn that takes the unit vector a to b
	Mat3 Align(const LTVector& a, const LTVector& b)
	{
		LTVector v = Cross(a, b);
		float    c = Dot(a, b), s = Len(v);
		if (s < 0.0001f)
			return About(Unit(Cross(a, fabs(a.x) < 0.8f ? LTVector(1, 0, 0) : LTVector(0, 1, 0)), LTVector(0, 0, 1)), c > 0 ? 0.0f : MATH_PI);
		return About(v * (1.0f / s), (float)atan2(s, c));
	}

	LTBOOL WorldOnly(HOBJECT hObj, void*)
	{
		uint32 nType = g_pLTClient->GetObjectType(hObj);
		return nType != OT_MODEL && nType != OT_CONTAINER && nType != OT_SPRITE;
	}

	bool Ray(const LTVector& vFrom, const LTVector& vTo, LTVector* pPoint, LTVector* pNormal)
	{
		ClientIntersectQuery query;
		ClientIntersectInfo  info;

		query.m_From     = vFrom;
		query.m_To       = vTo;
		query.m_Flags    = INTERSECT_OBJECTS | IGNORE_NONSOLID;
		query.m_FilterFn = WorldOnly;
		if (!g_pLTClient->IntersectSegment(&query, &info))
			return false;
		*pPoint = info.m_Point;
		if (pNormal)
			*pNormal = info.m_Plane.m_Normal;
		return true;
	}

	// How much of the way a room of fRadius about the point has, 0..1; it stops
	// fGap before what is there
	float Clear(const LTVector& vFrom, const LTVector& vWay, const LTVector& vRight, const LTVector& vUp, float fRadius, float fGap = -1.0f)
	{
		float fLen = Len(vWay), fFree = 1.0f;

		if (fGap < 0.0f)
			fGap = fRadius * 0.6f;

		if (fLen < 0.5f)
			return 1.0f;
		LTVector vMore = vWay * (1.0f + fGap / fLen);
		for (int i = 0; i < 5; i++)
		{
			LTVector v = vFrom, vPoint;
			if (i) v = v + vRight * (i & 1 ? fRadius : -fRadius) + vUp * (i & 2 ? fRadius : -fRadius);
			// (a corner may be in the wall to begin with)
			if (i && Ray(vFrom, v, &vPoint, LTNULL))
				v = vFrom + (vPoint - vFrom) * 0.8f;
			if (Ray(v, v + vMore, &vPoint, LTNULL))
			{
				float f = (Len(vPoint - v) - fGap) / fLen;
				if (f < fFree)
					fFree = f < 0.0f ? 0.0f : f;
			}
		}
		return fFree;
	}

	float Var(VarTrack& vt, float fElse, float fMin, float fMax)
	{
		return vt.IsInitted() ? Clamp(vt.GetFloat(), fMin, fMax) : fElse;
	}

	bool Scoped()				// the weapon in hand has something to look through
	{
		CPlayerStats* pStats = g_pGameClientShell->GetPlayerStats();
		uint8         nScope = pStats ? pStats->GetScope() : (uint8)WMGR_INVALID_ID;
		MOD*          pMod = nScope != WMGR_INVALID_ID ? g_pWeaponMgr->GetMod(nScope) : LTNULL;
		return pMod && pMod->nZoomLevel > 0;
	}

	bool Seen()					// whether this is a time for it at all
	{
		CMoveMgr* pMove;

		if (!P5Third_Wanted() || !g_pGameClientShell->IsPlayerInWorld() || g_pGameClientShell->IsPlayerDead() ||
			g_pGameClientShell->IsSpectatorMode() || g_pGameClientShell->IsUsingExternalCamera() ||
			g_pGameClientShell->IsZoomed() || (P8VR_On() && !P6Tac_Outside()))
			return false;
		pMove = g_pGameClientShell->GetMoveMgr();
		return pMove && pMove->GetObject() && !(pMove->GetVehicleMgr() && pMove->GetVehicleMgr()->IsVehiclePhysics());
	}
}

void P5Third_Init()
{
	s_vtOn.Init(g_pLTClient, "ThirdPerson", LTNULL, 0.0f);
	s_vtBack.Init(g_pLTClient, "ThirdPersonBack", LTNULL, 82.0f);
	s_vtSide.Init(g_pLTClient, "ThirdPersonSide", LTNULL, 21.0f);
	s_vtUp.Init(g_pLTClient, "ThirdPersonUp", LTNULL, 6.0f);
	s_vtFeet.Init(g_pLTClient, "ThirdPersonFeet", LTNULL, 1.0f);
	s_vtLeft.Init(g_pLTClient, "ThirdPersonLeft", LTNULL, 0.0f);

	static const int s_aCommands[] = { COMMAND_ID_THIRD_PERSON, COMMAND_ID_SHOULDER };
	char szCmd[128];
	for (int i = 0; i < 2; i++)
	{
		sprintf(szCmd, "AddAction %s %d", CommandName(s_aCommands[i]), s_aCommands[i]);
		g_pLTClient->RunConsoleString(szCmd);
	}
}

bool P5Third_Wanted()
{
	if (!s_vtOn.IsInitted() || !g_pGameClientShell)
		return false;
	// (M-P6-18: a tactical game is nothing else)
	// (M-P6-21: but not in a headset: there it is his own eyes)
	return g_pGameClientShell->GetGameType() == SINGLE ? s_vtOn.GetFloat() != 0.0f : P6Tac_On() && !P6Tac_Watches() && (!P8VR_On() || P6Tac_Outside());
}

void P5Third_Toggle()
{
	// (this way it is kept in the config)
	WriteConsoleInt("ThirdPerson", s_vtOn.GetFloat() != 0.0f ? 0 : 1);
}

// To the other one than the camera is at, or on its way to, whatever took it there.
void P5Third_Shoulder()
{
	if (!P5Third_On())
		return;
	WriteConsoleInt("ThirdPersonLeft", s_bLeft ? 0 : 1);
	s_bOther = false;
	s_bChosen = true;
}

bool P5Third_On()
{
	return P5Third_Wanted() && !g_pGameClientShell->IsFirstPerson() && !g_pGameClientShell->IsUsingExternalCamera() &&
		g_pGameClientShell->GetMoveMgr() && g_pGameClientShell->GetMoveMgr()->GetObject();
}

float P5Third_Fov() { return P5Third_On() ? 1.0f - 0.26f * s_fAim : 1.0f; }

bool P5Third_Zoom(int nCommand)
{
	if (nCommand == COMMAND_ID_ZOOM_OUT)
		s_bAim = false;			// (M-P5-40: whatever she has in hand by now)
	// (M-P8-36: a scope would be before her own eyes: in a headset she aims without)
	if (!P5Third_On() || (Scoped() && !P6Tac_Outside()))
		return false;
	s_bAim = nCommand == COMMAND_ID_ZOOM_IN || (nCommand != COMMAND_ID_ZOOM_OUT && !s_bAim);
	return true;
}

LTVector P5Third_Eye() { return s_vEye; }

// ----------------------------------------------------------------------- //
//
//	The camera
//
// ----------------------------------------------------------------------- //

void P5Third_Camera(LTVector& vPos, LTRotation& rRot)
{
	CMoveMgr*  pMove = g_pGameClientShell->GetMoveMgr();
	float      fTime = g_pGameClientShell->GetFrameTime(), fLean;
	LTVector   vUp, vRight, vForward, vEye, vHead = g_pGameClientShell->GetPlayerCamera()->GetFirstPersonOffset();
	LTRotation rLevel;

	g_pLTClient->SetupEuler(&rRot, g_pGameClientShell->GetPitch(), g_pGameClientShell->GetYaw(), 0.0f);
	g_pLTClient->GetRotationVectors(&rRot, &vUp, &vRight, &vForward);

	// her eyes, evened on stairs and as she crouches
	g_pLTClient->GetObjectPos(pMove->GetObject(), &vEye);
	vEye.y += vHead.y;
	if (!s_bEye || fabs(vEye.y - s_fEyeY) > 60.0f)
		s_fEyeY = vEye.y;
	s_bEye = true;
	s_fEyeY = Near(s_fEyeY, vEye.y, pMove->IsOnGround() ? 14.0f : 40.0f, fTime);
	vEye.y = s_fEyeY;
	P5Lean_AdjustCamera(vEye);
	P5Stance_AdjustCamera(vEye);	// M-P5-36
	s_vEye = vEye;
	fLean = P5Lean_Amount();

	s_fAim = Near(s_fAim, s_bAim ? 1.0f : 0.0f, 13.0f, fTime);

	// beside her, then back from there, as far as there is room
	float    fBack = Var(s_vtBack, 82.0f, 30.0f, 250.0f), fSide = Var(s_vtSide, 21.0f, 0.0f, 60.0f), fUp = Var(s_vtUp, 6.0f, -20.0f, 60.0f);

	LTVector vRise = LTVector(0, 1, 0) * Mix(fUp, fUp * 0.4f, s_fAim);
	LTVector vBack = vForward * -Mix(fBack, fBack * 0.57f, s_fAim);

	fSide = Mix(fSide, fSide * 1.05f, s_fAim);
	vRise.y += 15.0f * P5Stance_Share(P5ST_PRONE) + 9.0f * P5Stance_Share(P5ST_SLIDE) + 12.0f * P5Stance_Share(P5ST_DIVE);	// M-P5-36

	// the shoulder she leans by; or the player's, or the other one while there is
	// much more room by it
	bool bLeft = s_vtLeft.GetFloat() != 0.0f;
	if (fabs(fLean) > 0.1f)
		s_bOther = false;
	else
	{
		float aRoom[2];
		for (int i = 0; i < 2; i++)
		{
			LTVector vWay = vRight * ((i != 0) != bLeft ? -fSide : fSide) + vRise;
			float    fWay = Clear(vEye, vWay, vForward, vUp, 5.0f);
			aRoom[i] = Clear(vEye + vWay * fWay, vBack, vRight, vUp, 7.0f) * (0.5f + 0.5f * fWay);
		}
		if (aRoom[0] > 0.9f)
			s_bChosen = false;
		if (!s_bChosen && aRoom[0] < 0.6f && aRoom[1] > aRoom[0] + 0.3f)
			s_bOther = true;
		else if (aRoom[0] > 0.9f || aRoom[0] > aRoom[1])
			s_bOther = false;
	}
	s_bLeft = fabs(fLean) > 0.1f && !s_bChosen ? fLean < 0.0f : bLeft != s_bOther;
	s_fSide = Near(s_fSide, s_bLeft ? -1.0f : 1.0f, 8.0f, fTime);

	LTVector vOut = vRight * (s_fSide * fSide) + vRise;
	// (nearer to a wall beside it the picture's edge would be in there)
	vOut = vOut * Clear(vEye, vOut, vForward, vUp, 5.0f, 11.0f);
	float fFree = Clear(vEye + vOut, vBack, vRight, vUp, 9.0f, 7.0f);
	s_fFree = fFree < s_fFree ? fFree : Near(s_fFree, fFree, 7.0f, fTime);

	vPos = vEye + vOut + vBack * s_fFree;
	s_fDist = Len(vPos - vEye);
	g_pLTClient->SetupEuler(&rRot, g_pGameClientShell->GetPitch(), g_pGameClientShell->GetYaw(), P5Lean_Roll() * 0.25f);

	// dying: from where it was, a little up, it looks after her
	LTransform tf;
	HOBJECT    hBody = g_pLTClient->GetClientObject();
	if (g_pGameClientShell->IsPlayerDead())
	{
		if (s_fDead == 0.0f)
			s_vDead = vPos;
		s_fDead = Near(s_fDead, 1.0f, 2.5f, fTime);
		if (hBody && hBody == MyBody() && g_pModelLT->GetNodeTransform(hBody, (HMODELNODE)MyNode(N_TORSO), tf, LTTRUE) == LT_OK)
		{
			LTVector vLift(0, 26.0f, 0), vAt;
			g_pLTClient->SetObjectColor(hBody, 1, 1, 1, 1);
			vPos = s_vDead + vLift * (Clear(s_vDead, vLift, vRight, vForward, 7.0f) * s_fDead);
			vAt = tf.m_Pos - vPos;
			if (Len(vAt) > 10.0f)
			{
				vAt = vForward + (Unit(vAt, vForward) - vForward) * s_fDead;
				LTVector vTop(0, 1, 0);
				g_pLTClient->AlignRotation(&rRot, &vAt, &vTop);
			}
		}
	}
	else
		s_fDead = 0.0f;

	s_vCam = vPos;
	s_rCam = rRot;
}

// What the reticle is on, from her eyes
bool P5Third_Look(LTVector& vFrom, LTVector& vDir)
{
	LTVector vUp, vRight, vForward, vAt;
	HOBJECT  hFilter[] = { g_pLTClient->GetClientObject(), g_pGameClientShell->GetMoveMgr()->GetObject(), LTNULL };
	ClientIntersectQuery query;
	ClientIntersectInfo  info;

	if (!P5Third_On())
		return false;
	g_pLTClient->GetRotationVectors(&s_rCam, &vUp, &vRight, &vForward);

	// (nothing that is not before her)
	float fAhead = Dot(s_vEye - s_vCam, vForward);
	query.m_From      = s_vCam + vForward * (fAhead > 0.0f ? fAhead + 8.0f : 8.0f);
	query.m_To        = s_vCam + vForward * 20000.0f;
	query.m_Flags     = INTERSECT_OBJECTS | IGNORE_NONSOLID;
	query.m_FilterFn  = P5Others_Filter;
	query.m_pUserData = hFilter;
	vAt = g_pLTClient->IntersectSegment(&query, &info) ? info.m_Point : query.m_To;
	P5Others_Shot(query.m_From, vAt, 0.0f, &vAt, LTNULL);

	vFrom = s_vEye;
	vDir = vAt - s_vEye;
	s_fSeen = Len(vDir);
	// (so near that it would be beside her: straight on)
	vDir = Len(vDir) > 30.0f ? Unit(vDir, vForward) : vForward;
	return true;
}

bool P5Third_At(LTVector& vAt)
{
	LTVector vFrom, vDir;
	if (!P5Third_Look(vFrom, vDir))
		return false;
	vAt = vFrom + vDir * (s_fSeen > 10000.0f ? 10000.0f : s_fSeen);
	return true;
}

bool P5Third_Blocked(int nWidth, int nHeight, int* pX, int* pY)
{
	LTVector vFrom, vDir, vUp, vRight, vForward;
	HOBJECT  hFilter[] = { g_pLTClient->GetClientObject(), g_pGameClientShell->GetMoveMgr()->GetObject(), LTNULL };
	ClientIntersectQuery query;
	ClientIntersectInfo  info;
	float    fx = 1.0f, fy = 1.0f;

	if (!P5Third_Look(vFrom, vDir))
		return false;
	query.m_From      = vFrom;
	query.m_To        = vFrom + vDir * 20000.0f;
	query.m_Flags     = INTERSECT_OBJECTS | IGNORE_NONSOLID;
	query.m_FilterFn  = P5Others_Filter;
	query.m_pUserData = hFilter;
	if (!g_pLTClient->IntersectSegment(&query, &info))
		return false;
	// (the same wall, a little sooner, is no matter)
	float fHit = Len(info.m_Point - vFrom);
	if (fHit > s_fSeen * 0.75f || fHit > s_fSeen - 60.0f)
		return false;

	g_pLTClient->GetRotationVectors(&s_rCam, &vUp, &vRight, &vForward);
	LTVector v = info.m_Point - s_vCam;
	float    z = Dot(v, vForward);
	if (z < 5.0f)
		return false;
	g_pLTClient->GetCameraFOV(g_pGameClientShell->GetCamera(), &fx, &fy);
	// (the camera's angles are those of a 4:3 screen, which a wider one adds to)
	float tx = (float)tan(fx * 0.5f) * ((float)nWidth / nHeight) / (4.0f / 3.0f), ty = (float)tan(fy * 0.5f);
	float x = Dot(v, vRight) / z / tx, y = Dot(v, vUp) / z / ty;
	*pX = (int)((1.0f + x) * 0.5f * nWidth);
	*pY = (int)((1.0f - y) * 0.5f * nHeight);
	return fabs(x) < 1.0f && fabs(y) < 1.0f && (abs(*pX - nWidth / 2) > nHeight / 45 || abs(*pY - nHeight / 2) > nHeight / 45);
}

// ----------------------------------------------------------------------- //
//
//	Her body
//
// ----------------------------------------------------------------------- //

namespace
{

	const char* const s_aNames[NUM_N] =
	{
		"_zN_LowerBody", "Torso_node", "Torso_u_node", "Neck_node", "Head_node",
		"Left_legu_node", "Left_legl_node", "Left_legl_foot_node", "Right_Legu_node", "Right_legl_node", "Right_legl_foot_node",
		"Left_armu_shoulder_node", "Right_armu_shoulder_node", "right_arml_hand_node", "Left_arml_hand_node",
		"Left_arml_node", "Right_arml_node"
	};

	// The retail animations of her legs, and how much ground one second of
	// each covers.
	enum { A_STAND, A_WALKF, A_WALKB, A_RUNF, A_RUNB, A_CROUCH, A_CROUCHF, A_CROUCHB, NUM_A };
	// (hers, and those of the men in multiplayer)
	const struct { const char* pName; float afSpeed[2], fMiddle; } s_aAnims[NUM_A] =
	{
		{ "LSt", { 0, 0 }, 0 }, { "LWF", { 62, 83 }, -2.5f }, { "LWB", { 66, 79 }, 0 }, { "LRF", { 180, 250 }, -10 },
		{ "LRB", { 122, 165 }, -10 }, { "LC", { 0, 0 }, 0 }, { "LCF", { 64, 64 }, -5 }, { "LCB", { 64, 64 }, -5 }
	};

	struct Foot
	{
		LTVector vHeld;				// where in the world it was put down
		LTVector vOff;				// how far that is from where the animation has it
		float    fGround;			// what it stands on, from the level she does
		bool     bHeld;
	};

	Mat3 RotOf(const LTMatrix& m)
	{
		Mat3 r;
		r.x = LTVector(m.m[0][0], m.m[1][0], m.m[2][0]);
		r.y = LTVector(m.m[0][1], m.m[1][1], m.m[2][1]);
		r.z = LTVector(m.m[0][2], m.m[1][2], m.m[2][2]);
		return r;
	}
	void Put(LTMatrix* p, const Mat3& r, const LTVector& v)
	{
		p->m[0][0] = r.x.x; p->m[0][1] = r.y.x; p->m[0][2] = r.z.x; p->m[0][3] = v.x;
		p->m[1][0] = r.x.y; p->m[1][1] = r.y.y; p->m[1][2] = r.z.y; p->m[1][3] = v.y;
		p->m[2][0] = r.x.z; p->m[2][1] = r.y.z; p->m[2][2] = r.z.z; p->m[2][3] = v.z;
	}

	// What a body is told of the one it is.
	struct BodyIn
	{
		float    fYaw, fPitch;			// how she looks
		bool     bLegs, bGround;		// on her feet at all; and on something
		float    fLean, fProne, fSlide, fDive, fCrawl;
		float    fDims;					// half her height, lying; or 0
		float    fHead;					// ..and the way from her feet to her head, in the world
		bool     bLooks;				// what she aims at is known:
		LTVector vEye, vAt;
		float    fSeen;
		// M-P5-47: on a ladder, 0..1; how much of that the right hand has the gun;
		// the way to what is climbed and how far that is; where that ends above
		float    fClimb, fGun;
		LTVector vWall;
		float    fWall, fWallUp, fWallLow, fTop;	// (at her hands, at her feet: some lean)

		BodyIn() { fClimb = fGun = fWall = fWallUp = fWallLow = 0.0f; fTop = 1.0e6f; vWall.Init(0, 0, 1); }
	};

	void NodeFn(HOBJECT hObj, HMODELNODE hNode, LTMatrix* pMat, void* pUser);

	// One who is posed: the player, and in a tactical game everybody (M-P6-18).
	struct Body
	{
		enum { NUM_P = 16 };

		NodeControlFn m_pOther;			// what else moves them: her face
		void*      m_pOthers;
		bool       m_bPosed, m_bAsk;	// it is posed; and just now the animation is asked for instead
		HMODELANIM m_aAnim[NUM_A];
		Foot       m_aFeet[2];
		float      m_fHow;				// how much of all this there is, 0..1
		float      m_fHeading;			// which way the legs go, from where she looks
		float      m_fHips;				// how far the hips are turned that way
		float      m_fYaw;				// how she looked the last time
		float      m_fPlanted;			// how far she has turned since she put her feet down
		float      m_fTurn;				// ..and turning them after: 0..1, or -1
		float      m_fTurnFrom;
		float      m_fDrop;				// how far the hips are down
		float      m_fPoints;			// how much she holds a gun out, 0..1
		float      m_fKick;		// seconds of it, or -1
		bool       m_bBackward;
		LTVector   m_vWas, m_vVel;		// where she was, and how she goes from there

		// what the frame's pose comes to
		Mat3       m_mHips, m_mTorso, m_mChest, m_mHead;
		LTVector   m_vBody;				// added to where the hips are
		LTVector   m_aAnkle[2];
		Mat3       m_aFoot[2];
		float      m_fLegs;				// how much of the legs is from here
		float      m_fLow;				// M-P5-36: how much she lies, slides or dives, 0..1
		Mat3       m_mNeck, m_mArms;	// ..and what holds head and arms up then
		Mat3       m_mArmL;				// ..the left one goes to where the gun is
		// M-P5-37: which way she lies, and which way that is turned over
		LTVector   m_vHead, m_vFace;
		float      m_fFace;				// (the way her chest is to: where she looks, a little later)
		float      m_aLows[3];			// lying, sliding, diving
		bool       m_bWasLow;
		LTVector   m_aLeg[2], m_aLegV[2];	// her ankles, that hang from her by springs
		float      m_fUpV, m_fFloor;	// how fast she rises
		float      m_fJolt, m_fJoltV;	// ..what landing does to her
		LTVector   m_aPole[2];			// ..and where her knees go
		LTVector   m_aSnapPos[NUM_N];
		Mat3       m_aSnapRot[NUM_N];

		HOBJECT    m_hBody;				// whose nodes these are
		int        m_aNode[NUM_N];
		int        m_nWay;				// which way the legs are to go (plat_ThirdLegs)
		bool       m_bRun;
		int        m_bMan;				// (whose animations: hers or the men's)
		// M-P6-21: a headset's player: his hands, right and left, and which way
		// what he has in the right one points; in the world
		float      m_fHands;			// how much of that there is, 0..1
		LTVector   m_aHand[2], m_vGun;
		Mat3       m_mGrip;				// how that hand is turned to what it points at
		bool       m_bGrip;

		// M-P5-47
		float      m_fClimb, m_fClimbYaw;	// how much she climbs, and how far she is turned for it
		float      m_fHeadBack;				// ..and her head alone
		float      m_aClimbArm[2];			// ..and each arm: the right one, the left one
		LTVector   m_aClimbPole[2];			// the way her knees go
		float      m_fClimbY, m_fClimbGo;	// where she was, and whether she moves

		HMODELANIM m_aPoints[NUM_P];
		HOBJECT    m_hPoints;

		float Arm(int k) const { return m_fHands > 0.01f ? m_fHands : m_aClimbArm[k]; }

		void Clear() { memset((void*)this, 0, sizeof(*this)); m_fTurn = m_fKick = -1.0f; }

		// Each node comes with what was done to its parents already.
		void Node(HOBJECT hObj, HMODELNODE hNode, LTMatrix* pMat)
		{
			int i = 0;

			if (m_pOther)
				m_pOther(hObj, hNode, pMat, m_pOthers);
			while (i < NUM_N && m_aNode[i] != (int)(uint32)hNode)
				i++;
			if (!pMat || m_bAsk)
				return;
			if (i < NUM_N && m_bPosed)
			{
				Mat3     r = RotOf(*pMat);
				LTVector v(pMat->m[0][3], pMat->m[1][3], pMat->m[2][3]);
				int      nLeg = i >= N_HIPR ? 1 : 0;

				switch (i)
				{
					case N_BODY:  Put(pMat, m_mHips.Mul(r), v + m_vBody); break;
					case N_TORSO: Put(pMat, m_mTorso.Mul(r), v); break;
					case N_CHEST: Put(pMat, m_mChest.Mul(r), v); break;
					case N_NECK:  Put(pMat, m_mNeck.Mul(m_mHead.Mul(r)), v); break;
					case N_HEAD:  Put(pMat, m_fClimb > 0.0f ? m_mHead.Mul(About(LTVector(0, 1, 0), m_fHeadBack)).Mul(r) : m_mHead.Mul(r), v); break;
					case N_ARML:
					case N_ARMR:
						if (Arm(i == N_ARMR ? 0 : 1) > 0.01f)
							Upper(i == N_ARMR ? 0 : 1, r, v, pMat);
						else if (m_fLow > 0.0f)
							Put(pMat, (i == N_ARMR ? m_mArms : m_mArmL).Mul(r), v);
						break;
					case N_ELBL:
					case N_ELBR:
						if (Arm(i == N_ELBR ? 0 : 1) > 0.01f)
						{
							int      k = i == N_ELBR ? 0 : 1;
							float    fArm = Arm(k);
							LTVector vFore = m_aSnapRot[i].Transposed().Mul(m_aSnapPos[k ? N_HANDL : N_HANDR] - m_aSnapPos[i]);
							LTVector vNow = Unit(r.Mul(vFore), LTVector(0, -1, 0));
							LTVector vTo = Unit(m_aHand[k] - v, vNow);
							Put(pMat, Align(vNow, Unit(vNow * (1.0f - fArm) + vTo * fArm, vNow)).Mul(r), v);
						}
						break;
					case N_HANDR:
						if (m_fHands > 0.5f && m_bGrip)
							Put(pMat, Frame(LTVector(0, 1, 0), m_vGun).Mul(m_mGrip), v);
						break;

					case N_HIPL:
					case N_HIPR:
					{
						if (m_fLegs <= 0.0f)
							break;
						// the knee is where both bones reach, on the side it bends to
						LTVector vThigh = m_aSnapRot[i].Transposed().Mul(m_aSnapPos[i + 1] - m_aSnapPos[i]);
						float    a = Len(m_aSnapPos[i + 1] - m_aSnapPos[i]), b = Len(m_aSnapPos[i + 2] - m_aSnapPos[i + 1]);
						LTVector vWay = m_aAnkle[nLeg] - v, vDir = Unit(vWay, LTVector(0, -1, 0));
						float    d = Clamp(Len(vWay), (float)fabs(a - b) + 1.0f, (a + b) * 0.998f);
						LTVector vWas = r.Mul(vThigh);
						LTVector vPole = m_mHips.Mul(m_aSnapPos[i + 1] - (m_aSnapPos[i] + m_aSnapPos[i + 2]) * 0.5f);
						LTVector vFore = m_aFoot[nLeg].Mul(LTVector((float)sin(m_fYaw), 0, (float)cos(m_fYaw)));
						vPole = (vPole + vFore * 6.0f) * (1.0f - m_fLow) + m_aPole[nLeg] * (m_fLow * 12.0f);
						vPole = vPole * (1.0f - m_fClimb) + m_aClimbPole[nLeg] * (m_fClimb * 12.0f);
						vPole = Unit(vPole - vDir * Dot(vPole, vDir), vFore);
						float    c = (a * a + d * d - b * b) / (2.0f * a * d);
						c = Clamp(c, -1.0f, 1.0f);
						LTVector vKnee = vDir * (a * c) + vPole * (a * (float)sqrt(1.0f - c * c));
						Mat3     mTurn = Align(Unit(vWas, vDir), Unit(vKnee, vDir));
						Put(pMat, mTurn.Mul(r), v);
						break;
					}
					case N_KNEEL:
					case N_KNEER:
					{
						if (m_fLegs <= 0.0f)
							break;
						LTVector vShin = m_aSnapRot[i].Transposed().Mul(m_aSnapPos[i + 1] - m_aSnapPos[i]);
						Put(pMat, Align(Unit(r.Mul(vShin), LTVector(0, -1, 0)), Unit(m_aAnkle[nLeg] - v, LTVector(0, -1, 0))).Mul(r), v);
						break;
					}
					case N_FOOTL:
					case N_FOOTR:
						if (m_fLegs > 0.0f)
							Put(pMat, m_aFoot[nLeg].Mul(m_aSnapRot[i]), v);
						break;
				}
			}
			if (!m_pOther)
				P2BigHead_ScaleNode(hObj, hNode, pMat);
		}

		// M-P6-21: an arm from the shoulder to where the hand is: the elbow is where
		// both bones reach, down and a little out
		void Upper(int k, const Mat3& r, const LTVector& v, LTMatrix* pMat)
		{
			int      nS = k ? N_ARML : N_ARMR, nE = k ? N_ELBL : N_ELBR, nH = k ? N_HANDL : N_HANDR;
			LTVector vUpper = m_aSnapRot[nS].Transposed().Mul(m_aSnapPos[nE] - m_aSnapPos[nS]);
			float    a = Len(m_aSnapPos[nE] - m_aSnapPos[nS]), b = Len(m_aSnapPos[nH] - m_aSnapPos[nE]);
			LTVector vWay = m_aHand[k] - v, vDir = Unit(vWay, LTVector(0, -1, 0));
			float    d = Clamp(Len(vWay), (float)fabs(a - b) + 1.0f, (a + b) * 0.998f);
			float    fYaw = m_fYaw + m_fClimbYaw, fSide = 0.45f + 0.5f * m_fClimb;
			LTVector vOut = LTVector((float)cos(fYaw), 0, -(float)sin(fYaw)) * (k ? -fSide : fSide) - LTVector((float)sin(fYaw), 0, (float)cos(fYaw)) * 0.3f + LTVector(0, -1, 0);
			LTVector vPole = Unit(vOut - vDir * Dot(vOut, vDir), LTVector(0, -1, 0));
			float    c = Clamp((a * a + d * d - b * b) / (2.0f * a * d), -1.0f, 1.0f);
			LTVector vTo = vDir * c + vPole * (float)sqrt(1.0f - c * c), vNow = Unit(r.Mul(vUpper), LTVector(0, -1, 0));
			float    fArm = Arm(k);
			Put(pMat, Align(vNow, Unit(vNow * (1.0f - fArm) + vTo * fArm, vNow)).Mul(r), v);
		}

		bool Snap(HOBJECT hBody)			// where the animation has it all
		{
			m_bAsk = true;
			bool bAll = true;
			for (int i = 0; i < NUM_N && bAll; i++)
			{
				LTransform tf;
				LTVector   vRight, vUp, vForward;
				bAll = g_pModelLT->GetNodeTransform(hBody, (HMODELNODE)m_aNode[i], tf, LTTRUE) == LT_OK;
				if (!bAll)
					break;
				g_pMathLT->GetRotationVectors(tf.m_Rot, vRight, vUp, vForward);
				m_aSnapPos[i] = tf.m_Pos;
				m_aSnapRot[i].x = vRight; m_aSnapRot[i].y = vUp; m_aSnapRot[i].z = vForward;
			}
			m_bAsk = false;
			return bAll;
		}

		bool Take(HOBJECT hBody)			// a body to pose
		{
			int i;

			m_hBody = LTNULL;
			m_pOther = LTNULL;
			for (i = 0; i < NUM_N; i++)
			{
				HMODELNODE hNode;
				if (g_pModelLT->GetNode(hBody, (char*)s_aNames[i], hNode) != LT_OK)
					return false;
				m_aNode[i] = (int)(uint32)hNode;
			}
			for (i = 0; i < NUM_A; i++)
				m_aAnim[i] = g_pLTClient->GetAnimIndex(hBody, (char*)s_aAnims[i].pName);
			m_aFeet[0].bHeld = m_aFeet[1].bHeld = false;
			m_aFeet[0].fGround = m_aFeet[1].fGround = 0.0f;
			m_aFeet[0].vOff.Init(); m_aFeet[1].vOff.Init();
			m_fHow = m_fHeading = m_fHips = m_fPlanted = m_fDrop = m_fPoints = 0.0f;
			m_fTurn = m_fKick = -1.0f;
			m_bBackward = false;
			g_pLTClient->GetObjectPos(hBody, &m_vWas);
			m_vVel.Init();
			m_fYaw = 0.0f;
			// (the men's file has them in another order)
			m_bMan = g_pLTClient->GetAnimIndex(hBody, "LWB") < g_pLTClient->GetAnimIndex(hBody, "LWR");
			m_hBody = hBody;
			return true;
		}

		// the tracker her legs are on, and which of the animations that is
		LTAnimTracker* Legs(HOBJECT hBody, int* pAnim)
		{
			LTAnimTracker* pTracker = LTNULL;

			if (g_pModelLT->GetMainTracker(hBody, pTracker) != LT_OK)
				return LTNULL;
			for (pTracker = pTracker ? pTracker->GetNext() : LTNULL; pTracker; pTracker = pTracker->GetNext())
			{
				HMODELANIM hAnim;
				if (g_pModelLT->GetCurAnim(pTracker, hAnim) != LT_OK)
					continue;
				for (int i = 0; i < NUM_A; i++)
					if (m_aAnim[i] == hAnim && hAnim != INVALID_MODEL_ANIM)
					{
						*pAnim = i;
						return pTracker;
					}
			}
			return LTNULL;
		}

		// whether she holds a gun out: aiming or firing one, not reloading it
		bool Points(HOBJECT hBody)
		{
			static const char* const s_apNames[] =
			{
				"URAm", "URSAm", "URCAm", "URCSAm", "URFi", "URSFi", "URCFi", "URCSFi",
				"UPAm", "UPSAm", "UPCAm", "UPCSAm", "UPFi", "UPSFi", "UPCFi", "UPCSFi"
			};
			const int c_nNames = NUM_P;
			LTAnimTracker*    pTracker = LTNULL;

			if (m_hPoints != hBody)
			{
				for (int i = 0; i < c_nNames; i++)
					m_aPoints[i] = g_pLTClient->GetAnimIndex(hBody, (char*)s_apNames[i]);
				m_hPoints = hBody;
			}
			if (g_pModelLT->GetMainTracker(hBody, pTracker) != LT_OK)
				return false;
			for (pTracker = pTracker ? pTracker->GetNext() : LTNULL; pTracker; pTracker = pTracker->GetNext())
			{
				HMODELANIM hAnim;
				if (g_pModelLT->GetCurAnim(pTracker, hAnim) == LT_OK && hAnim != INVALID_MODEL_ANIM)
					for (int i = 0; i < c_nNames; i++)
						if (m_aPoints[i] == hAnim)
							return true;
			}
			return false;
		}

		// The turn from standing to lying: vHead is the way to her head, vFace what
		// her chest is to.  aUp: how far her head end is up (radians), for each of
		// m_aLows; or, for bTurn, how far it is bent to what her chest is to.
		Mat3 Low(const LTVector& vRight, const LTVector& vFore, float fLies, float fSlides, float fDives, bool bTurn) const
		{
			const float a[3] = { fLies, fSlides, fDives };
			LTVector    vUp(0, 1, 0), vU = vUp, vF = vFore;
			float       fSum = m_aLows[0] + m_aLows[1] + m_aLows[2], fTo = Dot(m_vFace, m_vHead);
			LTVector    vChest = m_vFace - m_vHead * fTo - vUp * fTo;	// down, aside or up

			vU = vU * (1.0f - fSum);
			vF = vF * (1.0f - fSum);
			for (int i = 0; i < 3; i++)
			{
				float c = (float)cos(a[i]), s = (float)sin(a[i]);
				vU = vU + (m_vHead * c + (bTurn ? vChest : vUp) * s) * m_aLows[i];
				vF = vF + (bTurn ? vChest * c - m_vHead * s : vChest) * m_aLows[i];
			}
			return Frame(vU, vF).Mul(Frame(vUp, vFore).Transposed());
		}

		static Mat3 Frame2(const LTVector& vU, const LTVector& vF)	// (vF as it is)
		{
			Mat3 m;
			m.z = Unit(vF, LTVector(0, 0, 1));
			m.y = Unit(vU - m.z * Dot(vU, m.z), LTVector(0, 1, 0));
			m.x = Cross(m.y, m.z);
			return m;
		}
		static Mat3 Frame(const LTVector& vU, const LTVector& vF)
		{
			Mat3 m;
			m.y = Unit(vU, LTVector(0, 1, 0));
			m.z = Unit(vF - m.y * Dot(vF, m.y), LTVector(0, 0, 1));
			m.x = Cross(m.y, m.z);
			return m;
		}

		// M-P5-47: One hand and the other foot hold on while she goes past them, then
		// go on to the next two rungs.  Where they are comes from how high she is, so
		// that it is the same downwards, and nothing slides.
		void Climb(const BodyIn& in, const LTVector& vPos, float fFloor, const Mat3& mYaw, float fTime)
		{
			const float c_fRungs = 32.0f;
			LTVector    vIn = in.vWall, vSide(vIn.z, 0, -vIn.x), vUp(0, 1, 0);
			float       f = m_fClimb, fV = fTime > 0.0001f ? (float)fabs(vPos.y - m_fClimbY) / fTime : 0.0f;

			m_fClimbY = vPos.y;
			m_fClimbGo = Near(m_fClimbGo, fV > 6.0f ? 1.0f : 0.0f, 10.0f, fTime);

			// (she is as far off as she is thick: closer than that she looks right)
			LTVector vBody = vIn * Clamp(in.fWall - 15.0f, -8.0f, 26.0f);
			vBody.x += vPos.x - m_aSnapPos[N_BODY].x;
			vBody.z += vPos.z - m_aSnapPos[N_BODY].z;
			m_vBody = m_vBody + (vBody - m_vBody) * f;

			for (int i = 0; i < 4; i++)			// left foot, right foot, right hand, left hand
			{
				bool  bHand = i >= 2, bRight = i == 1 || i == 2;
				float q = vPos.y / c_fRungs + (i & 1 ? 0.5f : 0.0f), n = (float)floor(q), g = q - n, fLift = 0.0f;
				if (g > 0.5f)
				{
					float h = (g - 0.5f) * 2.0f;
					fLift = (float)sin(h * MATH_PI) * m_fClimbGo;
					n += Smooth(h);
				}
				float    y = vPos.y + c_fRungs * (n - q) + c_fRungs * 0.25f;		// a quarter up or down
				LTVector v = vPos + vIn * (bHand ? in.fWallUp : in.fWallLow) + vSide * ((bRight ? 1.0f : -1.0f) * (bHand ? 8.5f : 6.0f));

				if (bHand)
				{
					v = v - vIn * (3.0f + 4.0f * fLift);
					v.y = y + 41.0f;
					if (v.y > in.fTop + 1.0f)		// (over the edge, up there)
					{
						v = v + vIn * 4.0f;
						v.y = in.fTop + 1.0f;
					}
					int k = i - 2;
					m_aHand[k] = v;
					m_aClimbArm[k] = f * (k ? 1.0f : 1.0f - in.fGun);
					continue;
				}
				v = v - vIn * (7.5f + 4.0f * fLift);
				v.y = y - 38.0f;
				if (v.y < fFloor + 3.0f)
					v.y = fFloor + 3.0f;
				m_aAnkle[i] = m_aAnkle[i] + (v - m_aAnkle[i]) * f;
				m_aFoot[i] = About(vUp, m_fClimbYaw);
				m_aClimbPole[i] = Unit(vSide * (bRight ? 0.6f : -0.6f) + vIn * 0.7f + vUp * 0.4f, vIn);
				m_aFeet[i].bHeld = false;
			}
			m_fLegs = 1.0f;
		}

		void Pose(HOBJECT hBody, const BodyIn& in, float fTime)
		{
			int i, nAnim = -1;

			// ---- how she goes ----------------------------------------------------

			LTVector vPos, vDims, vUp(0, 1, 0);
			float    fYaw = in.fYaw;
			LTVector vFore((float)sin(fYaw), 0, (float)cos(fYaw)), vRight((float)cos(fYaw), 0, -(float)sin(fYaw));
			bool     bLegs = in.bLegs, bGround = in.bLegs && in.bGround;

			// (by the ground she covers: a wall may be in her way)
			g_pLTClient->GetObjectPos(hBody, &vPos);
			if (fTime > 0.0001f)
			{
				LTVector vVel = (vPos - m_vWas) * (1.0f / fTime);
				vVel.y = 0.0f;
				if (Len(vVel) > 700.0f)					// (put somewhere else)
					vVel = m_vVel;
				m_vVel = m_vVel + (vVel - m_vVel) * (1.0f - (float)exp(-22.0f * fTime));
			}
			m_vWas = vPos;
			LTVector vVel = m_vVel;
			float fSpeed = Len(vVel);
			bool  bGoing = fSpeed > 12.0f;
			float fWay = bGoing ? (float)atan2(Dot(vVel, vRight), Dot(vVel, vFore)) : 0.0f;

			// sideways is forward, turned; what is more behind than beside is backward
			if (bGoing)
			{
				if ((float)fabs(fWay) > DEG2RAD(m_bBackward ? 88.0f : 105.0f))	m_bBackward = true;
				else															m_bBackward = false;
			}
			float fHeading = bGoing ? Angle(m_bBackward ? fWay + MATH_PI : fWay) : 0.0f;
			m_fHeading += Angle(fHeading - m_fHeading) * (1.0f - (float)exp(-11.0f * fTime));
			m_nWay = !bLegs ? 0 : !bGoing || in.fClimb > 0.5f ? 1 : m_bBackward ? 3 : 2;
			m_bRun = fSpeed > 185.0f;

			LTAnimTracker* pLegs = Legs(hBody, &nAnim);
			bool bKnown = pLegs != LTNULL;
			bool bSteps = bKnown && nAnim != A_STAND && nAnim != A_CROUCH && in.fClimb < 0.5f;
			m_fHow = Near(m_fHow, bKnown && bLegs ? 1.0f : 0.0f, 12.0f, fTime);
			if (m_fHow < 0.01f && !(bKnown && bLegs))
			{
				m_bPosed = false;
				return;
			}

			// as fast as she is: some of it longer steps, the rest quicker ones
			float fLong = 1.0f;
			if (bSteps)
			{
				float  fMore = Clamp(fSpeed / s_aAnims[nAnim].afSpeed[m_bMan], 0.35f, 3.2f);
				uint32 nNow = 0, nLength = 1;
				fLong = Clamp((float)pow(fMore, 0.35f), 0.7f, 1.22f);
				int    nMore = (int)((fMore / fLong - 1.0f) * fTime * 1000.0f);
				g_pModelLT->GetCurAnimTime(pLegs, nNow);
				g_pModelLT->GetCurAnimLength(pLegs, nLength);
				// (its end is the engine's to turn round at)
				if ((int)nNow + nMore > 0 && nNow + nMore < nLength)
					g_pModelLT->SetCurAnimTime(pLegs, nNow + nMore);
			}

			// (the client is not told how low she is: the animations are made for these)
			vDims = LTVector(24.0f, nAnim >= A_CROUCH ? 31.5f : 53.0f, 24.0f);
			if (in.fDims > 0.0f)
				vDims.y = in.fDims;
			if (!Snap(hBody))
			{
				m_bPosed = false;
				return;
			}

			// M-P6-21: how the hand is turned when the animation has the gun straight out
			if (m_fPoints > 0.95f)
			{
				m_mGrip = Frame(LTVector(0, 1, 0), LTVector((float)sin(fYaw), 0, (float)cos(fYaw))).Transposed().Mul(m_aSnapRot[N_HANDR]);
				m_bGrip = true;
			}

			// ---- standing, her feet stay as she turns, and follow when it is far --

			float fTurned = Angle(fYaw - m_fYaw);
			m_fYaw = fYaw;
			float fLift = 0.0f;
			if (bGoing || !bGround || (float)fabs(fTurned) > 0.5f)
			{
				m_fPlanted = Near(m_fPlanted, 0.0f, 12.0f, fTime);
				m_fTurn = -1.0f;
			}
			else
			{
				m_fPlanted = Clamp(m_fPlanted - fTurned, -1.2f, 1.2f);
				if (m_fTurn < 0.0f && (float)fabs(m_fPlanted) > DEG2RAD(42.0f))
				{
					m_fTurn = 0.0f;
					m_fTurnFrom = m_fPlanted;
				}
				if (m_fTurn >= 0.0f)
				{
					float fWas = m_fTurn;
					m_fTurn += fTime / 0.42f;
					if (m_fTurn >= 1.0f)
					{
						m_fPlanted -= m_fTurnFrom * (1.0f - fWas);
						m_fTurn = -1.0f;
					}
					else
					{
						m_fPlanted -= m_fTurnFrom * (m_fTurn - fWas);
						fLift = m_fTurn;
					}
				}
			}

			// ---- hips and trunk --------------------------------------------------

			float fLean = in.fLean, fPitch = in.fPitch, fKickOut = 0.0f, fKickUp = 0.0f;
			if (m_fKick >= 0.0f)
			{
				m_fKick += fTime;
				float t = m_fKick;
				if (t > 0.55f)
					m_fKick = -1.0f;
				else
				{
					float f = t < 0.12f ? t / 0.12f : t < 0.22f ? 1.0f : (0.55f - t) / 0.33f;
					fKickUp = f * f * (3.0f - 2.0f * f);
					f = t < 0.07f ? 0.0f : t < 0.14f ? (t - 0.07f) / 0.07f : t < 0.23f ? 1.0f : Clamp((0.40f - t) / 0.17f, 0.0f, 1.0f);
					fKickOut = f * f * (3.0f - 2.0f * f);
				}
			}

			m_fHips = Near(m_fHips, m_fHeading * 0.62f + m_fPlanted * 0.55f, 14.0f, fTime);
			float fHips = (m_fHips - 0.35f * fKickOut) * m_fHow;		// (the kicking hip comes forward)

			// A gun held out is straight before her in the animations: so she is bent
			// and turned to where, from there, what the reticle is on is.
			float    fBend = fPitch * 0.62f, fAside = 0.0f;
			m_fPoints = Near(m_fPoints, Points(hBody) ? 1.0f : 0.0f, 9.0f, fTime);
			if (in.bLooks)
			{
				LTVector vGun = in.vEye + vRight * 5.0f - LTVector(0, 9.0f, 0), vAt = in.vAt;
				LTVector vAim = Unit(vAt - vGun, vFore);
				// (what is at her nose is not looked at with both hands)
				float    fNear = Clamp((in.fSeen - 60.0f) / 120.0f, 0.0f, 1.0f) * m_fPoints;
				fBend = Mix(fBend, -(float)asin(Clamp(vAim.y, -0.98f, 0.98f)), fNear);
				fBend = Clamp(fBend, -1.15f, 1.15f);
				fAside = Clamp(Angle((float)atan2(vAim.x, vAim.z) - fYaw), -0.5f, 0.5f) * fNear;
			}
			float fRoll = -fLean * DEG2RAD(23.0f);

			// M-P5-36: what she does low on the ground, or over it.  Her trunk goes
			// down, her arms and her head stay up at what she aims at.
			float fProne = in.fProne, fSlide = in.fSlide, fDive = in.fDive;
			float fSum = fProne + fSlide + fDive;
			if (fSum > 1.0f)
			{
				fProne /= fSum; fSlide /= fSum; fDive /= fSum;
				fSum = 1.0f;
			}
			m_fLow = fSum * m_fHow;
			float fCrawl = in.fCrawl, fGoes = Clamp(fSpeed / 45.0f, 0.0f, 1.0f) * fProne;

			// M-P5-37: she lies one way and looks another; her chest is to what
			// she looks at, so that turning there rolls her over
			m_aLows[0] = fProne * m_fHow;
			m_aLows[1] = fSlide * m_fHow;
			m_aLows[2] = fDive * m_fHow;
			if (m_fLow < 0.02f)
				m_fFace = fYaw;
			m_fFace = Angle(m_fFace + Angle(fYaw - m_fFace) * (1.0f - (float)exp(-10.0f * fTime)));
			m_vHead = LTVector((float)sin(in.fHead), 0, (float)cos(in.fHead));
			m_vFace = LTVector((float)sin(m_fFace), 0, (float)cos(m_fFace));
			float fBack = 0.5f - 0.5f * Dot(m_vHead, m_vFace);		// 0 on her belly, 1 on her back

			// over the ground she goes as she is thrown; and coming down on it shakes her
			float fFloorIs = vPos.y - vDims.y, fUpV = fTime > 0.0001f ? (fFloorIs - m_fFloor) / fTime : 0.0f;
			m_fFloor = fFloorIs;
			if (fUpV > -900.0f && fUpV < 900.0f)
			{
				float fWas = m_fUpV;
				m_fUpV = Near(m_fUpV, fUpV, 30.0f, fTime);
				if (m_fLow > 0.3f && fWas < -70.0f && fUpV > fWas * 0.3f && m_fJoltV > -0.5f && m_fJolt > -0.05f)
					m_fJoltV -= Clamp(-fWas / 60.0f, 1.5f, 5.0f);
			}
			for (float fLeft = Clamp(fTime, 0.0f, 0.1f); fLeft > 0.0f; fLeft -= 0.005f)
			{
				float f = fLeft < 0.005f ? fLeft : 0.005f;
				m_fJoltV += (-230.0f * m_fJolt - 13.0f * m_fJoltV) * f;
				m_fJolt = Clamp(m_fJolt + m_fJoltV * f, -0.5f, 0.12f);
			}
			float fFly = Clamp(m_fUpV / 420.0f, -0.40f, 0.30f), fShake = m_fJolt * m_fLow;
			// (the animation is one of crouching, bent forward: on her back that is up already)
			Mat3  mLowHips = Low(vRight, vFore, Mix(0.12f, 0.02f, fBack), 0.62f, 0.14f + fFly, false);
			Mat3  mLowTorso = Low(vRight, vFore, Mix(0.27f, -0.08f, fBack) + fShake * 0.4f, 0.85f, 0.26f + fFly * 0.9f, false);
			Mat3  mLowChest = Low(vRight, vFore, Mix(0.49f, -0.27f, fBack) + fShake, 1.19f, Mix(0.44f, 0.15f, fBack) + fFly * 0.7f + fShake, false);
			// (arms that hang come forward; fists are up as they are)
			LTVector vArm = Unit(m_aSnapPos[N_HANDR] - m_aSnapPos[N_ARMR], vFore);
			float fArms = Mix(-1.35f * Clamp(-vArm.y * 1.2f, 0.0f, 1.0f), fBend, m_fPoints);
			// M-P5-47: on a ladder she is to it, and turns back only to shoot
			float fHold = in.fClimb * (1.0f - in.fGun), fTurnTo = 0.0f;
			if (in.fClimb > 0.0f)
				fTurnTo = Angle((float)atan2(in.vWall.x, in.vWall.z) - fYaw) * in.fClimb;
			m_fClimb = in.fClimb * m_fHow;
			m_fClimbYaw = fTurnTo * m_fHow;
			m_fPlanted *= 1.0f - in.fClimb;
			fBend *= 1.0f - fHold;
			fRoll *= 1.0f - in.fClimb;
			fAside *= 1.0f - fHold;
			fBend *= 1.0f - fSum;
			fHips *= 1.0f - fSum;
			fAside *= 1.0f - fSum;

			Mat3 mYaw = About(vUp, 0.10f * fGoes * (float)sin(fCrawl)).Mul(mLowHips).Mul(About(vUp, fHips));
			m_mHips = mYaw;
			// (the hips turn, the trunk turns back; about itself, each node: what is above comes along)
			m_mTorso = mLowTorso.Mul(About(vFore, fRoll * 0.45f * m_fHow).Mul(About(vRight, (fBend * 0.35f - 0.16f * fKickOut) * m_fHow)).Mul(About(vUp, -fHips * 0.55f))).Mul(mLowHips.Transposed());
			m_mChest = About(vUp, -0.22f * fGoes * (float)sin(fCrawl)).Mul(mLowChest).Mul(About(vFore, fRoll * 0.55f * m_fHow).Mul(About(vRight, fBend * 0.65f * m_fHow)).Mul(About(vUp, -fHips * 0.45f + fAside * m_fHow))).Mul(mLowTorso.Transposed());
			m_mHead = About(vFore, -fRoll * 0.33f * m_fHow).Mul(About(vRight, (fPitch - fBend) * 0.4f * (1.0f - fSum) * m_fHow));
			// (they undo what the trunk does under them: but for some of the roll)
			Mat3     mStands = Frame(vUp, vFore).Transposed(), mLooks = About(vRight, fPitch * 0.75f * m_fLow), mAims = About(vRight, fArms * m_fLow);
			LTVector vSpine = mLowChest.Mul(vUp);
			LTVector vF = mLooks.Mul(vFore), vU = mLooks.Mul(vUp) * (1.0f - 0.45f * m_fLow) + (vSpine - vF * Dot(vSpine, vF)) * (0.45f * m_fLow);
			m_mNeck = Frame2(vU, vF).Mul(mStands).Mul(mLowChest.Transposed());
			vF = mAims.Mul(vFore);
			vU = mAims.Mul(vUp) * (1.0f - 0.5f * m_fLow) + (vSpine - vF * Dot(vSpine, vF)) * (0.5f * m_fLow);
			Mat3 mArms = About(vUp, 0.12f * fGoes * (float)sin(fCrawl)).Mul(Frame2(vU, vF)).Mul(mStands);
			m_mArms = mArms.Mul(mLowChest.Transposed());
			// (her shoulders are over one another on her side, and the gun is in the right hand)
			LTVector vHand = mArms.Mul(m_aSnapPos[N_HANDL] - m_aSnapPos[N_ARML]);
			LTVector vGun = mArms.Mul(m_aSnapPos[N_HANDL] - m_aSnapPos[N_ARMR]) - mLowChest.Mul(m_aSnapPos[N_ARML] - m_aSnapPos[N_ARMR]);
			vGun = vHand + (vGun - vHand) * m_fLow;
			m_mArmL = Align(Unit(vHand, vFore), Unit(vGun, vFore)).Mul(m_mArms);

			if (m_fClimb > 0.0f)
			{
				float fAim = -Clamp(m_fClimbYaw, -1.5f, 1.5f) * in.fGun;
				float fLook = -Clamp(m_fClimbYaw, -1.3f, 1.3f) * (1.0f - in.fGun) * 0.5f;
				// (a gun held out has her trunk askew under a head that looks ahead: here
				// it is square.  What is z of these nodes is the way to her left.)
				float fSquare = m_fClimb * (1.0f - in.fGun), aSkew[3];
				const int aOf[3] = { N_TORSO, N_CHEST, N_HEAD };
				for (i = 0; i < 3; i++)
				{
					LTVector v = m_aSnapRot[aOf[i]].z * -1.0f;
					aSkew[i] = Clamp((float)atan2(Dot(v, vFore), Dot(v, vRight)), -1.2f, 1.2f) * fSquare;
				}
				m_fHeadBack = aSkew[2] - aSkew[1];
				mYaw = About(vUp, m_fClimbYaw).Mul(mYaw);
				m_mHips = mYaw;
				m_mTorso = m_mTorso.Mul(About(vUp, fAim * 0.4f + aSkew[0]));
				m_mChest = m_mChest.Mul(About(vUp, fAim * 0.6f + aSkew[1] - aSkew[0]));
				m_mHead = m_mHead.Mul(About(vUp, fLook));		// (the neck too)
			}

			// ---- feet ------------------------------------------------------------

			bool  bHold = s_vtFeet.GetFloat() != 0.0f && bGround && m_fHow > 0.5f && fSum < 0.05f;
			m_fLegs = bKnown && bLegs && m_fHow > 0.3f ? 1.0f : 0.0f;
			float fFloor = vPos.y - vDims.y, fLow = 0.0f;
			Mat3  mWay = About(vUp, m_fHeading + m_fPlanted);

			for (i = 0; i < 2; i++)
			{
				Foot&    foot = m_aFeet[i];
				LTVector v = m_aSnapPos[i ? N_FOOTR : N_FOOTL] - vPos, vPoint, vNormal;
				float    fUp = v.y + vDims.y;			// (about 3 on the ground: the ankle is what this is)
				float    x = Dot(v, vRight), z = Dot(v, vFore);

				if (bSteps)
				{
					float m = s_aAnims[nAnim].fMiddle;
					z = m + (z - m) * fLong;
				}
				// turning on the spot: one after the other
				if (fLift > 0.0f)
				{
					float f = i == (m_fTurnFrom > 0.0f ? 1 : 0) ? fLift * 2.0f : fLift * 2.0f - 1.0f;
					if (f > 0.0f && f < 1.0f)
						fUp += 4.0f * (float)sin(f * MATH_PI);
				}
				LTVector vAt = vPos + mWay.Mul(vRight * x + vFore * z);

				// she leans over one of them, the other a little apart
				vAt = vAt + vRight * (fLean * (i == (fLean > 0.0f ? 1 : 0) ? 7.0f : -3.0f));

				// one that is down stays there
				bool bDown = bHold && bSteps && fUp < (nAnim == A_RUNF || nAnim == A_RUNB || nAnim >= A_CROUCH ? 3.2f : 5.0f);
				LTVector vWas = vAt;
				if (bDown)
				{
					if (!foot.bHeld)
					{
						foot.bHeld = true;
						foot.vHeld = vAt + foot.vOff;
					}
					LTVector vOff = foot.vHeld - vAt;
					vOff.y = 0.0f;
					float f = Len(vOff);
					if (f > 21.0f)						// (it cannot reach there: it slides)
					{
						vOff = vOff * (21.0f / f);
						foot.vHeld = vAt + vOff;
					}
					foot.vOff = vOff;
				}
				else
				{
					foot.bHeld = false;
					foot.vOff = foot.vOff * (float)exp(-13.0f * fTime);
				}
				vAt = vAt + foot.vOff;

				// the ground there
				float fGround = 0.0f;
				LTVector vTop(vAt.x, fFloor + 22.0f, vAt.z);
				if (bGround && Ray(vTop, vTop - LTVector(0, 50.0f, 0), &vPoint, &vNormal) && vNormal.y > 0.6f)
					fGround = Clamp(vPoint.y - fFloor, -26.0f, 20.0f);
				foot.fGround = Near(foot.fGround, fGround, 18.0f, fTime);
				if (i == 0 || foot.fGround < fLow)
					fLow = foot.fGround;

				vAt.y = fFloor + fUp + foot.fGround;

				if (i == 0 && fKickUp > 0.0f)			// the left one, as in first person
				{
					LTVector vKnee = vPos + vFore * 14.0f - vRight * 5.0f + LTVector(0, -14.0f, 0);
					LTVector vOut = vPos + vFore * 47.0f - vRight * 2.0f + LTVector(0, 8.0f, 0);
					LTVector vTo = vKnee + (vOut - vKnee) * fKickOut;
					vAt = vAt + (vTo - vAt) * fKickUp;
					foot.bHeld = false;
				}
				m_aAnkle[i] = vAt;
				m_aFoot[i] = i == 0 && fKickUp > 0.0f ? About(vRight, -1.1f * fKickOut).Mul(mWay) : mWay;
				if (!bSteps && (float)fabs(fLean) > 0.01f)
					m_aFoot[i] = mWay;
			}

			// down as far as the lower foot, and as far as long legs need
			float fNeed = 0.0f;
			m_vBody = vRight * (fLean * 11.0f) + LTVector(0, fLow < 0.0f ? fLow : 0.0f, 0);
			for (i = 0; i < 2; i++)
			{
				int      n = i ? N_HIPR : N_HIPL;
				LTVector vHip = m_aSnapPos[N_BODY] + mYaw.Mul(m_aSnapPos[n] - m_aSnapPos[N_BODY]) + m_vBody;
				LTVector vFlat = m_aAnkle[i] - vHip;
				float    fReach = (Len(m_aSnapPos[n + 1] - m_aSnapPos[n]) + Len(m_aSnapPos[n + 2] - m_aSnapPos[n + 1])) * 0.985f;
				float    fHigh = -vFlat.y;
				vFlat.y = 0.0f;
				float    f = fReach * fReach - Dot(vFlat, vFlat);
				f = f > 100.0f ? (float)sqrt(f) : 10.0f;
				if (!(i == 0 && fKickUp > 0.05f) && fHigh - f > fNeed)
					fNeed = fHigh - f;
			}
			m_fDrop = Near(m_fDrop, Clamp(fNeed, 0.0f, 16.0f), 20.0f, fTime);
			m_vBody.y -= m_fDrop + 2.0f * fKickUp;

			// M-P5-36: her hips and feet, down there
			if (m_fLow > 0.0f)
			{
				LTVector vHips = vPos + m_vHead * ((fProne * -20.0f + fSlide * 4.0f + fDive * -14.0f) / fSum);
				LTVector vAcross = mLowHips.Mul(vRight), vChest = mLowHips.Mul(vFore);
				float    fOnSide = (float)fabs(vAcross.y);
				vHips.y = fFloor + (fProne * (8.5f + 4.0f * fOnSide) + fSlide * 9.5f + fDive * 15.0f) / fSum;
				Mat3     mLowFeet[2];
				for (i = 0; i < 2; i++)
					mLowFeet[i] = Low(vRight, vFore, fBack < 0.5f ? Mix(0.53f, 0.45f, fBack * 2.0f) : Mix(0.45f, i ? 1.05f : 0.5f, fBack * 2.0f - 1.0f),
						i ? 2.27f : 1.02f, 0.75f, true);
				m_vBody = m_vBody + (vHips - m_aSnapPos[N_BODY] - m_vBody) * m_fLow;

				for (i = 0; i < 2; i++)
				{
					int      n = i ? N_HIPR : N_HIPL;
					LTVector vSide = vAcross * (i ? 1.0f : -1.0f);
					float    fOver = Clamp(vSide.y, 0.0f, 1.0f);		// the leg on top
					LTVector vHip = m_aSnapPos[N_BODY] + m_vBody + mYaw.Mul(m_aSnapPos[n] - m_aSnapPos[N_BODY]);
					float    fLeg = Len(m_aSnapPos[n + 1] - m_aSnapPos[n]) + Len(m_aSnapPos[n + 2] - m_aSnapPos[n + 1]);
					// crawling, one knee after the other comes up beside her
					float    fUp = Clamp((float)sin(fCrawl + i * MATH_PI), 0.0f, 1.0f) * fGoes / (fProne > 0.01f ? fProne : 1.0f);

					// (on her back one knee is up, on her side both are bent a little)
					float    fFar = fBack < 0.5f ? Mix(0.96f, i ? 0.80f : 0.90f, fBack * 2.0f) : Mix(i ? 0.80f : 0.90f, i ? 0.76f : 0.95f, fBack * 2.0f - 1.0f);
					LTVector vLies = vHip - m_vHead * (fLeg * (fFar - 0.34f * fUp)) + vSide * (3.0f + 10.0f * fUp * (1.0f - fBack)) + vChest * (7.0f * fOnSide * (i ? 1.0f : 0.3f));
					vLies.y = fFloor + 4.0f + 5.0f * fOver;
					LTVector vSlides = i ? vHip - m_vHead * 13.0f - vSide * 7.0f : vHip - m_vHead * (fLeg * 0.95f);
					vSlides.y = fFloor + 4.5f;
					LTVector vFlies = vHip - mLowHips.Mul(vUp) * (fLeg * (i ? 0.86f : 0.96f)) + vSide * 3.0f +
						LTVector(0, (i ? 7.0f : 1.0f) + 9.0f * fBack, 0) + vChest * (8.0f * fOnSide * (i ? 1.0f : -0.4f));

					LTVector vTo = (vLies * fProne + vSlides * fSlide + vFlies * fDive) * (1.0f / fSum);

					// They hang from her by springs: they come after her in the air,
					// and swing on as she lands.
					if (!m_bWasLow || Len(m_aLeg[i] - vTo) > 70.0f)
					{
						m_aLeg[i] = m_aAnkle[i];
						m_aLegV[i] = m_vVel;
					}
					LTVector vGoes = m_vVel + LTVector(0, m_fUpV, 0);
					for (float fLeft = Clamp(fTime, 0.0f, 0.1f); fLeft > 0.0f; fLeft -= 0.005f)
					{
						float f = fLeft < 0.005f ? fLeft : 0.005f;
						// (vTo is where it is to be at the end of the frame)
						LTVector vNow = vTo - vGoes * (fLeft - f);
						m_aLegV[i] = m_aLegV[i] + ((vNow - m_aLeg[i]) * 260.0f + (vGoes * 0.8f - m_aLegV[i]) * 19.0f) * f;
						m_aLeg[i] = m_aLeg[i] + m_aLegV[i] * f;
						if (m_aLeg[i].y < fFloor + 3.5f)
						{
							m_aLeg[i].y = fFloor + 3.5f;
							if (m_aLegV[i].y < 0.0f)
								m_aLegV[i].y *= -0.35f;
						}
					}
					m_aAnkle[i] = m_aAnkle[i] + (m_aLeg[i] - m_aAnkle[i]) * m_fLow;
					// (the knee is not to go into the ground: what bends is beside her)
					LTVector vKnee = vSide * ((0.4f + fUp) * (1.0f - 0.8f * fBack)) + vChest * 0.6f + vUp * (0.5f * fBack * fBack);
					if (vKnee.y < 0.0f)
						vKnee.y *= Clamp((fFar - 0.94f) * 40.0f, 0.0f, 1.0f) * (1.0f - fUp) * (1.0f - fOnSide);
					vKnee.y += 0.25f * fOnSide;
					m_aPole[i] = Unit(vKnee * fProne +
						(i ? vSide - m_vHead * 0.4f + vUp * 0.5f : vUp - m_vHead * 0.2f) * fSlide + vChest * fDive, vFore);
					m_aFoot[i] = mLowFeet[i].Mul(About(vUp, (m_fHeading + m_fPlanted) * (1.0f - fSum)));
				}
			}

			if (m_fClimb > 0.0f)
				Climb(in, vPos, vPos.y - vDims.y, mYaw, fTime);
			else
			{
				m_aClimbArm[0] = m_aClimbArm[1] = m_fClimbGo = 0.0f;
				m_fClimbY = vPos.y;
			}

			m_bWasLow = m_fLow > 0.0f;
			m_bPosed = true;
		}
	};

	void NodeFn(HOBJECT hObj, HMODELNODE hNode, LTMatrix* pMat, void* pUser) { ((Body*)pUser)->Node(hObj, hNode, pMat); }

	Body s_Me;
	HOBJECT MyBody()	 { return s_Me.m_hBody; }
	int     MyNode(int i) { return s_Me.m_aNode[i]; }
}

namespace { Body* TheOther(HOBJECT hBody); }		// M-P6-18

// The game's own node control of the player's body goes through this one.
bool P5Third_Chain(HOBJECT hBody, NodeControlFn pFn, void* pUser)
{
	Body* p = s_Me.m_hBody && hBody == s_Me.m_hBody ? &s_Me : LTNULL;
	if (!p)
		p = TheOther(hBody);
	if (!p)
		return false;
	p->m_pOther = pFn;
	p->m_pOthers = pUser;
	return true;
}

void P5Third_Kick() { s_Me.m_fKick = 0.0f; }

void P5Third_Reset()
{
	s_bAim = s_bOther = s_bChosen = false;
	s_fAim = 0.0f;
	s_fFree = 1.0f;
	s_bLeft = s_vtLeft.IsInitted() && s_vtLeft.GetFloat() != 0.0f;
	s_fSide = s_bLeft ? -1.0f : 1.0f;
	s_bEye = false;
	s_Me.m_hBody = LTNULL;
	plat_ThirdLegs(0, 0);
}

void P5Third_Update(float fTime)
{
	if (!g_pGameClientShell || !g_pGameClientShell->IsPlayerInWorld() || g_pGameClientShell->IsUsingExternalCamera())
		return;

	bool bSeen = Seen();
	// (dying she stays as she is seen)
	if (P5Third_Wanted() && g_pGameClientShell->IsPlayerDead())
		return;
	if (bSeen == !g_pGameClientShell->IsFirstPerson())
	{
		if (!bSeen)
			plat_ThirdLegs(0, 0);
		return;
	}
	if (bSeen || g_pGameClientShell->GetGameType() == SINGLE || P6Tac_On())
	{
		g_pGameClientShell->P5SetChase(bSeen);
		s_bEye = false;
		s_fFree = 0.3f;
		if (!bSeen)
		{
			if (g_pGameClientShell->IsZoomed())
				g_pGameClientShell->GetWeaponModel()->SetVisible(LTFALSE);
			if (s_Me.m_hBody && s_Me.m_hBody == g_pLTClient->GetClientObject())
				g_pLTClient->ModelNodeControl(s_Me.m_hBody, LTNULL, LTNULL);
			s_Me.m_hBody = LTNULL;
			if (!P5Third_Wanted())
				s_bAim = false;
		}
	}
}

namespace
{
	// M-P5-47: what is climbed.  A ladder is a volume in the air before it, that
	// does not say which way: so it is felt for, the way she looks first.
	float    s_fClimb, s_fClimbGun, s_fShot, s_fWall = 24.0f, s_fWallUp = 24.0f, s_fWallLow = 24.0f, s_fTop = 1.0e6f;
	float    s_fFelt, s_fFar;			// seconds since; and what was found then
	LTVector s_vWall(0, 0, 1), s_vFound;
	bool     s_bFound;

	bool Feel(const LTVector& vPos, const LTVector& vWay, float* pFar, LTVector* pTo)
	{
		bool bAny = false;
		for (int i = -4; i <= 4; i++)			// (some have nothing but rungs)
		{
			LTVector v = vPos + LTVector(0, i * 9.0f, 0), vPoint, vNormal;
			if (!Ray(v, v + vWay * 55.0f, &vPoint, &vNormal) || (float)fabs(vNormal.y) > 0.6f)
				continue;
			float f = Len(vPoint - v);
			vNormal.y = 0.0f;
			vNormal = Unit(vNormal, vWay * -1.0f);
			if (Dot(vNormal, vWay) > -0.9f || (bAny && f >= *pFar))
				continue;
			bAny = true;
			*pFar = f * -Dot(vNormal, vWay);
			*pTo = vNormal * -1.0f;
		}
		return bAny;
	}

	// how far it is about fHigh over her: the nearest of its rungs
	float At(const LTVector& vPos, float fHigh, float fElse)
	{
		float fBest = 1.0e6f;
		for (int i = -3; i <= 3; i++)
		{
			LTVector v = vPos - s_vWall * 20.0f + LTVector(0, fHigh + i * 5.0f, 0), vPoint;
			if (Ray(vPos + LTVector(0, fHigh + i * 5.0f, 0), v, &vPoint, LTNULL))
				v = vPoint + s_vWall * 0.5f;
			if (Ray(v, v + s_vWall * (fElse + 60.0f), &vPoint, LTNULL) && Dot(vPoint - vPos, s_vWall) < fBest)
				fBest = Dot(vPoint - vPos, s_vWall);
		}
		return fBest < 1.0e5f ? Clamp(fBest, fElse - 25.0f, fElse + 25.0f) : fElse;
	}

	void Climbs(BodyIn& in, const LTVector& vPos, bool bOn, float fTime)
	{
		bool bNew = bOn && s_fClimb < 0.02f;
		s_fClimb = Near(s_fClimb, bOn ? 1.0f : 0.0f, 11.0f, fTime);
		if (s_fClimb < 0.01f)
			s_fClimb = 0.0f;
		s_fShot = bOn && (s_bAim || g_pLTClient->IsCommandOn(COMMAND_ID_FIRING)) ? 1.0f : s_fShot - fTime;
		s_fClimbGun = Near(s_fClimbGun, s_fShot > 0.0f ? 1.0f : 0.0f, 12.0f, fTime);
		if (bOn)
		{
			LTVector vLook((float)sin(in.fYaw), 0, (float)cos(in.fYaw));
			s_fFelt += fTime;
			if (bNew || s_fFelt > 0.1f)
			{
				float fBest = 1.0e6f;
				s_fFelt = 0.0f;
				for (int i = 0; i < 16; i++)
				{
					float    a = in.fYaw + i * MATH_CIRCLE / 16.0f, f;
					LTVector vWay((float)sin(a), 0, (float)cos(a)), vTo;
					if (!Feel(vPos, vWay, &f, &vTo))
						continue;
					// (one climbs what one looks at, and goes on with it)
					float fCost = f + 45.0f * (1.0f - Dot(vTo, vLook)) + (bNew ? 0.0f : 40.0f * (1.0f - Dot(vTo, s_vWall)));
					if (fCost < fBest)
					{
						fBest = fCost;
						s_fFar = f;
						s_vFound = vTo;
					}
				}
				s_bFound = fBest < (bNew ? 85.0f : 140.0f);
			}
			if (s_bFound)
			{
				float f = bNew ? 1.0f : 1.0f - (float)exp(-10.0f * fTime);
				s_vWall = Unit(s_vWall + (s_vFound - s_vWall) * f, s_vFound);
				s_fWall += (s_fFar - s_fWall) * f;
			}
			else if (bNew)
			{
				s_vWall = vLook;
				s_fWall = 24.0f;
			}
			float f = bNew ? 1.0f : 1.0f - (float)exp(-14.0f * fTime);
			s_fWallUp += (At(vPos, 41.0f, s_fWall) - s_fWallUp) * f;
			s_fWallLow += (At(vPos, -36.0f, s_fWall) - s_fWallLow) * f;
			// where it ends: what is under a place behind it, a little over her hands
			LTVector vOver = vPos + s_vWall * (s_fWall + 5.0f) + LTVector(0, 62.0f, 0), vPoint, vNormal, vHere(vPos.x, vOver.y, vPos.z);
			s_fTop = 1.0e6f;
			if (!Ray(vHere, vOver, &vPoint, LTNULL) && Ray(vOver, vOver - LTVector(0, 90.0f, 0), &vPoint, &vNormal) && vNormal.y > 0.6f)
				s_fTop = vPoint.y;
		}
		in.fClimb = Smooth(s_fClimb);
		in.fGun = Smooth(s_fClimbGun);
		in.vWall = s_vWall;
		in.fWall = s_fWall;
		in.fWallUp = s_fWallUp;
		in.fWallLow = s_fWallLow;
		in.fTop = s_fTop;
	}

	// what is in her right hand, of what is on her
	bool IsHeld(HOBJECT hBody, HLOCALOBJ hObj)
	{
		HMODELSOCKET hSocket;
		LTransform   tr;
		LTVector     v;
		if (g_pModelLT->GetSocket(hObj, "Flash", hSocket) == LT_OK)
			return true;
		if (g_pModelLT->GetSocket(hBody, "RightHand", hSocket) != LT_OK || g_pModelLT->GetSocketTransform(hBody, hSocket, tr, LTTRUE) != LT_OK)
			return false;
		g_pLTClient->GetObjectPos(hObj, &v);
		return Len(v - tr.m_Pos) < 3.0f;
	}
}

// Once a frame, when she is where she is drawn.
void P5Third_Pose(float fTime)
{
	HOBJECT   hBody = g_pLTClient->GetClientObject();
	CMoveMgr* pMove = g_pGameClientShell->GetMoveMgr();
	BodyIn    in;
	LTVector  vFrom, vDir;

	if (!P5Third_On() || !hBody || g_pGameClientShell->IsPlayerDead())
	{
		// M-P6-21: with his own eyes, but the others see him
		if (P8VR_On() && P6Tac_On() && pMove && pMove->GetObject() && !g_pGameClientShell->IsPlayerDead())
		{
			LTVector vVel = pMove->GetVelocity();
			float    fYaw = g_pGameClientShell->GetYaw(), fAhead = vVel.x * (float)sin(fYaw) + vVel.z * (float)cos(fYaw);
			vVel.y = 0.0f;
			float    fSpeed = Len(vVel);
			bool     bLegs = !pMove->IsFreeMovement() && !pMove->IsBodyInLiquid() && !pMove->IsBodyOnLadder() && !pMove->IsZipCordOn();
			P6Tac_Send(!bLegs ? 0 : fSpeed < 12.0f ? 1 : fAhead < -0.1f * fSpeed ? 3 : 2, fSpeed > 185.0f, P5Lean_Amount(), P5Stance_Head(), fTime);
		}
		s_Me.m_bPosed = false;
		plat_ThirdLegs(0, 0);
		return;
	}

	// the gun of first person, and what is on it, whoever shows it
	g_pGameClientShell->GetWeaponModel()->SetVisible(LTFALSE);

	// one that is in the camera's way is seen through
	float fSolid = Clamp((s_fDist - 22.0f) / 22.0f, 0.12f, 1.0f);
	HLOCALOBJ aThings[20];
	uint32    nThings = 0, nAll = 0;
	g_pLTClient->SetObjectColor(hBody, 1, 1, 1, fSolid);
	g_pLTClient->GetAttachments(hBody, aThings, 20, &nThings, &nAll);
	// (climbing with both hands, she has put it away)
	float fHeld = Clamp((0.75f - s_fClimb * (1.0f - s_fClimbGun)) * 4.0f, 0.0f, 1.0f);
	for (int i = 0; i < (int)nThings; i++)
		g_pLTClient->SetObjectColor(aThings[i], 1, 1, 1, fHeld < 1.0f && IsHeld(hBody, aThings[i]) ? fSolid * fHeld : fSolid);

	if (s_Me.m_hBody != hBody && !s_Me.Take(hBody))
		return;
	g_pLTClient->ModelNodeControl(hBody, NodeFn, &s_Me);

	in.fYaw    = g_pGameClientShell->GetYaw();
	in.fPitch  = g_pGameClientShell->GetPitch();
	in.bLegs   = !pMove->IsFreeMovement() && !pMove->IsBodyInLiquid() && !pMove->IsBodyOnLadder() && !pMove->IsZipCordOn();
	in.bGround = pMove->P5HasGround() != LTFALSE;
	{
		// M-P5-47: (the bodies of multiplayer have animations for it)
		LTVector vPos;
		bool     bLadder = pMove->IsBodyOnLadder() && !pMove->IsZipCordOn() && g_pLTClient->GetAnimIndex(hBody, "ClU") == INVALID_MODEL_ANIM;
		g_pLTClient->GetObjectPos(hBody, &vPos);
		// (the game takes a ladder for ground)
		LTVector vPoint;
		if (bLadder)
			in.bGround = Ray(vPos, vPos - LTVector(0, 60.0f, 0), &vPoint, LTNULL);
		Climbs(in, vPos, bLadder && !in.bGround, fTime);
		in.bLegs = in.bLegs || bLadder;
	}
	in.fLean   = P5Lean_Amount();
	in.fProne  = P5Stance_Share(P5ST_PRONE);
	in.fSlide  = P5Stance_Share(P5ST_SLIDE);
	in.fDive   = P5Stance_Share(P5ST_DIVE);
	in.fCrawl  = P5Stance_Crawl();
	in.fDims   = P5Stance_Dims();
	in.fHead   = P5Stance_Head();
	in.bLooks  = P5Third_Look(vFrom, vDir);
	in.vEye    = s_vEye;
	in.vAt     = vFrom + vDir * s_fSeen;
	in.fSeen   = s_fSeen;
	s_Me.Pose(hBody, in, fTime);
	plat_ThirdLegs(s_Me.m_nWay, s_Me.m_bRun);
	if (P6Tac_On())
		P6Tac_Send(s_Me.m_nWay, s_Me.m_bRun, in.fLean, in.fHead, fTime);
}

// ----------------------------------------------------------------------- //
//
//	The others (M-P6-18)
//
//	What the server says of each, ten times a second, and the way he goes
//	there, are enough to pose him as his own client does.
//
// ----------------------------------------------------------------------- //

namespace
{
	struct Other
	{
		HOBJECT hObj;
		uint8   nFlags;
		float   fLean, fPitch;		// as heard
		float   fLeans, fPitches;	// ..and on the way there
		float   aShare[P5ST_DIVE + 1];
		float   fHead, fHeads;		// (the same: which way he lies)
		float   fCrawl, fHeard;		// (seconds since)
		LTVector vWas;
		// M-P6-21: from the middle of him, as he is turned; and which way he points
		bool     bHands;
		LTVector aHand[2], aHands[2];
		float    fGun, fGunUp, fGuns, fGunUps;
		Body    body;
	};
	const int c_nOthers = 32;
	Other     s_aOthers[c_nOthers];

	Other* Find(HOBJECT hObj)
	{
		for (int i = 0; hObj && i < c_nOthers; i++)
			if (s_aOthers[i].hObj == hObj)
				return &s_aOthers[i];
		return LTNULL;
	}

	Body* TheOther(HOBJECT hBody)
	{
		Other* p = Find(hBody);
		return p && p->body.m_hBody ? &p->body : LTNULL;
	}

	void Free(Other& o)
	{
		if (o.hObj && o.body.m_hBody)
			g_pLTClient->ModelNodeControl(o.hObj, LTNULL, LTNULL);
		o.hObj = LTNULL;
		o.body.m_hBody = LTNULL;
	}
}

void P5Others_Hear(HMESSAGEREAD hMessage)
{
	int  n = g_pLTClient->ReadFromMessageByte(hMessage);
	bool bWhole = n <= c_nOthers;

	for (int k = 0; k < n && k < c_nOthers; k++)
	{
		HOBJECT hObj = g_pLTClient->ReadFromMessageObject(hMessage);
		uint8   nFlags = g_pLTClient->ReadFromMessageByte(hMessage);
		int8    nLean = (int8)g_pLTClient->ReadFromMessageByte(hMessage);
		int8    nPitch = (int8)g_pLTClient->ReadFromMessageByte(hMessage);
		uint8   nHead = g_pLTClient->ReadFromMessageByte(hMessage);
		int8    aHands[P6HANDS_BYTES] = { 0 };
		for (int i = 0; (nFlags & P6BODY_HANDS) && i < P6HANDS_BYTES; i++)
			aHands[i] = (int8)g_pLTClient->ReadFromMessageByte(hMessage);

		if (!hObj || hObj == g_pLTClient->GetClientObject() || !P6Tac_On())
			continue;
		Other* p = Find(hObj);
		for (int i = 0; !p && i < c_nOthers; i++)
			if (!s_aOthers[i].hObj)
			{
				p = &s_aOthers[i];
				memset((void*)p, 0, sizeof(*p));
				p->body.Clear();
				p->hObj = hObj;
				g_pLTClient->GetObjectPos(hObj, &p->vWas);
			}
		if (!p)
		{
			bWhole = false;
			break;
		}
		if ((nFlags & P6BODY_KICK) && !(p->nFlags & P6BODY_KICK))
			p->body.m_fKick = 0.0f;
		p->fHead = nHead * (MATH_CIRCLE / 256.0f);
		if (!P6BODY_STANCE(p->nFlags))			// (down he goes: that way at once)
			p->fHeads = p->fHead;
		p->nFlags = nFlags;
		p->fLean = Clamp(nLean * 0.01f, -1.0f, 1.0f);
		p->fPitch = Clamp(nPitch * 0.1f, -1.35f, 1.35f);
		p->fHeard = 0.0f;
		p->bHands = (nFlags & P6BODY_HANDS) != 0;
		if (p->bHands)
		{
			for (int i = 0; i < 2; i++)
				p->aHand[i].Init(aHands[i * 3] / c_fP6Hand, aHands[i * 3 + 1] / c_fP6Hand, aHands[i * 3 + 2] / c_fP6Hand);
			p->fGun = aHands[6] * MATH_PI / 127.0f;
			p->fGunUp = aHands[7] * MATH_HALFPI / 127.0f;
		}
	}
	if (bWhole)
	{
		int nTeam1 = g_pLTClient->ReadFromMessageByte(hMessage), nTeam2 = g_pLTClient->ReadFromMessageByte(hMessage);
		P6Tac_Wins(nTeam1, nTeam2);
	}
}

void P5Others_Gone(HOBJECT hObj)
{
	Other* p = Find(hObj);
	if (p)
	{
		p->hObj = LTNULL;				// (the object goes, and what moves its nodes with it)
		p->body.m_hBody = LTNULL;
	}
}

float P5Others_Dims(HOBJECT hObj)
{
	Other* p = P6Tac_On() ? Find(hObj) : LTNULL;
	return p && P6BODY_STANCE(p->nFlags) ? c_fP6LowDims : 0.0f;
}

LTBOOL P5Others_Filter(HOBJECT hObj, void* pUserData)
{
	Other* p = P6Tac_On() ? Find(hObj) : LTNULL;
	return p && p->fHeard < 0.5f ? LTFALSE : ObjListFilterFn(hObj, pUserData);
}

bool P5Others_Shot(const LTVector& vFrom, const LTVector& vTo, float fMore, LTVector* pAt, HOBJECT* phObj)
{
	LTVector vDir = vTo - vFrom;
	float    fLen = Len(vDir);
	bool     bHit = false;

	if (!P6Tac_On() || fLen < 0.01f)
		return false;
	vDir *= 1.0f / fLen;
	for (int i = 0; i < c_nOthers; i++)
	{
		Other& o = s_aOthers[i];
		if (!o.hObj || o.fHeard >= 0.5f)
			continue;

		P6Shape    s;
		LTVector   vDims, vUp, vRight, vForward;
		LTRotation rRot;
		g_pLTClient->GetObjectPos(o.hObj, &s.vPos);
		g_pLTClient->GetObjectRotation(o.hObj, &rRot);
		g_pLTClient->GetRotationVectors(&rRot, &vUp, &vRight, &vForward);
		g_pLTClient->Physics()->GetObjectDims(o.hObj, &vDims);
		s.fYaw    = (float)atan2(vForward.x, vForward.z);
		s.fPitch  = o.fPitch;
		s.fLean   = o.fLean;
		s.nStance = P6BODY_STANCE(o.nFlags);
		s.fHead   = o.fHead;
		s.bDucks  = vDims.y < 45.0f;
		float f = P6Shape_Meets(s, vFrom, vDir, fLen, fMore, LTNULL);
		if (f >= 0.0f)
		{
			bHit = true;
			fLen = f;
			if (phObj) *phObj = o.hObj;
		}
	}
	if (bHit)
		*pAt = vFrom + vDir * fLen;
	return bHit;
}

bool P5Others_Where(int& nWhich, LTVector& vPos)
{
	int i, n = 0, k = 0;

	for (i = 0; i < c_nOthers; i++)
		n += s_aOthers[i].hObj && s_aOthers[i].fHeard < 1.0f;
	if (!n)
		return false;
	if (nWhich < 0 || nWhich >= n)
		nWhich = 0;
	for (i = 0; i < c_nOthers; i++)
		if (s_aOthers[i].hObj && s_aOthers[i].fHeard < 1.0f && k++ == nWhich)
		{
			g_pLTClient->GetObjectPos(s_aOthers[i].hObj, &vPos);
			if (P6BODY_STANCE(s_aOthers[i].nFlags))
				vPos.y -= 14.0f;
			return true;
		}
	return false;
}

void P5Others_Pose(float fTime)
{
	for (int i = 0; i < c_nOthers; i++)
	{
		Other& o = s_aOthers[i];
		if (!o.hObj)
			continue;
		o.fHeard += fTime;
		if (!P6Tac_On() || o.fHeard > 2.5f)			// (dead, or gone)
		{
			Free(o);
			continue;
		}
		if (o.body.m_hBody != o.hObj && !o.body.Take(o.hObj))
			continue;
		g_pLTClient->ModelNodeControl(o.hObj, NodeFn, &o.body);

		BodyIn     in;
		LTVector   vPos, vUp, vRight, vForward, vPoint;
		LTRotation rRot;
		int        eStance = P6BODY_STANCE(o.nFlags);

		g_pLTClient->GetObjectPos(o.hObj, &vPos);
		g_pLTClient->GetObjectRotation(o.hObj, &rRot);
		g_pLTClient->GetRotationVectors(&rRot, &vUp, &vRight, &vForward);

		P5Stance_Shares(o.aShare, (P5Stance)eStance, fTime);
		o.fLeans = Near(o.fLeans, o.fLean, 14.0f, fTime);
		o.fPitches = Near(o.fPitches, o.fPitch, 16.0f, fTime);
		o.fHeads = Angle(o.fHeads + Angle(o.fHead - o.fHeads) * (1.0f - (float)exp(-14.0f * fTime)));
		LTVector vHead((float)sin(o.fHeads), 0, (float)cos(o.fHeads));

		LTVector vWent = vPos - o.vWas;
		vWent.y = 0.0f;
		o.vWas = vPos;
		if (eStance == P5ST_PRONE && Len(vWent) < 30.0f)
			o.fCrawl += (Dot(vWent, vHead) < -0.01f ? -1.0f : 1.0f) * Len(vWent) * 0.105f;

		in.fYaw    = (float)atan2(vForward.x, vForward.z);
		in.fPitch  = o.fPitches;
		in.bLegs   = P6BODY_WAY(o.nFlags) != 0;
		in.fDims   = eStance ? c_fP6LowDims : 0.0f;
		in.bGround = in.bLegs && Ray(vPos, vPos - LTVector(0, (eStance ? c_fP6LowDims : 53.0f) + 12.0f, 0), &vPoint, LTNULL);
		in.fLean   = o.fLeans;
		in.fProne  = Smooth(o.aShare[P5ST_PRONE]);
		in.fSlide  = Smooth(o.aShare[P5ST_SLIDE]);
		in.fDive   = Smooth(o.aShare[P5ST_DIVE]);
		in.fCrawl  = o.fCrawl;
		in.fHead   = o.fHeads;
		in.bLooks  = true;
		in.vEye    = vPos + LTVector(0, eStance ? 3.0f : 38.0f, 0);
		in.fSeen   = 1000.0f;
		LTVector vFlat((float)sin(in.fYaw), 0, (float)cos(in.fYaw));
		in.vAt     = in.vEye + (vFlat * (float)cos(in.fPitch) - LTVector(0, (float)sin(in.fPitch), 0)) * in.fSeen;

		// M-P6-21
		Body& b = o.body;
		b.m_fHands = Near(b.m_fHands, o.bHands && !eStance ? 1.0f : 0.0f, 8.0f, fTime);
		if (o.bHands)
		{
			LTVector vSide((float)cos(in.fYaw), 0, -(float)sin(in.fYaw));
			for (int k = 0; k < 2; k++)
			{
				o.aHands[k] = o.aHands[k] + (o.aHand[k] - o.aHands[k]) * (1.0f - (float)exp(-16.0f * fTime));
				b.m_aHand[k] = vPos + vSide * o.aHands[k].x + vFlat * o.aHands[k].z + LTVector(0, o.aHands[k].y, 0);
			}
			o.fGuns = Angle(o.fGuns + Angle(o.fGun - o.fGuns) * (1.0f - (float)exp(-16.0f * fTime)));
			o.fGunUps = Near(o.fGunUps, o.fGunUp, 16.0f, fTime);
			float fWay = in.fYaw + o.fGuns;
			b.m_vGun = LTVector((float)(sin(fWay) * cos(o.fGunUps)), (float)sin(o.fGunUps), (float)(cos(fWay) * cos(o.fGunUps)));
		}
		o.body.Pose(o.hObj, in, fTime);
	}
}

#endif // NOLF_NATIVE
