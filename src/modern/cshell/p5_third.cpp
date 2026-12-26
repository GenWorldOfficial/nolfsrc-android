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
//             She leans from the hips, and kicks.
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
	enum { N_BODY, N_TORSO, N_CHEST, N_NECK, N_HEAD, N_HIPL, N_KNEEL, N_FOOTL, N_HIPR, N_KNEER, N_FOOTR, N_ARML, N_ARMR, N_HANDR, NUM_N };
	HOBJECT    s_hBody;				// whose nodes these are
	int      s_aNode[NUM_N];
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

	// How much of the way a room of fRadius about the point has, 0..1
	float Clear(const LTVector& vFrom, const LTVector& vWay, const LTVector& vRight, const LTVector& vUp, float fRadius)
	{
		float fLen = Len(vWay), fFree = 1.0f;

		if (fLen < 0.5f)
			return 1.0f;
		LTVector vMore = vWay * (1.0f + fRadius * 0.6f / fLen);
		for (int i = 0; i < 5; i++)
		{
			LTVector v = vFrom, vPoint;
			if (i) v = v + vRight * (i & 1 ? fRadius : -fRadius) + vUp * (i & 2 ? fRadius : -fRadius);
			// (a corner may be in the wall to begin with)
			if (i && Ray(vFrom, v, &vPoint, LTNULL))
				v = vFrom + (vPoint - vFrom) * 0.8f;
			if (Ray(v, v + vMore, &vPoint, LTNULL))
			{
				float f = (Len(vPoint - v) - fRadius * 0.6f) / fLen;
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
			g_pGameClientShell->IsZoomed() || P8VR_On())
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
	return s_vtOn.IsInitted() && s_vtOn.GetFloat() != 0.0f && g_pGameClientShell && g_pGameClientShell->GetGameType() == SINGLE;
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
	if (!P5Third_On() || Scoped())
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
	vOut = vOut * Clear(vEye, vOut, vForward, vUp, 5.0f);
	float fFree = Clear(vEye + vOut, vBack, vRight, vUp, 7.0f);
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
		if (hBody && hBody == s_hBody && g_pModelLT->GetNodeTransform(hBody, (HMODELNODE)s_aNode[N_TORSO], tf, LTTRUE) == LT_OK)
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
	query.m_FilterFn  = ObjListFilterFn;
	query.m_pUserData = hFilter;
	vAt = g_pLTClient->IntersectSegment(&query, &info) ? info.m_Point : query.m_To;

	vFrom = s_vEye;
	vDir = vAt - s_vEye;
	s_fSeen = Len(vDir);
	// (so near that it would be beside her: straight on)
	vDir = Len(vDir) > 30.0f ? Unit(vDir, vForward) : vForward;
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
	query.m_FilterFn  = ObjListFilterFn;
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
		"Left_armu_shoulder_node", "Right_armu_shoulder_node", "right_arml_hand_node"
	};

	// The retail animations of her legs, and how much ground one second of
	// each covers.
	enum { A_STAND, A_WALKF, A_WALKB, A_RUNF, A_RUNB, A_CROUCH, A_CROUCHF, A_CROUCHB, NUM_A };
	const struct { const char* pName; float fSpeed, fMiddle; } s_aAnims[NUM_A] =
	{
		{ "LSt", 0, 0 }, { "LWF", 62, -2.5f }, { "LWB", 66, 0 }, { "LRF", 180, -10 }, { "LRB", 122, -10 },
		{ "LC", 0, 0 }, { "LCF", 64, -5 }, { "LCB", 64, -5 }
	};

	struct Foot
	{
		LTVector vHeld;				// where in the world it was put down
		LTVector vOff;				// how far that is from where the animation has it
		float    fGround;			// what it stands on, from the level she does
		bool     bHeld;
	};

	NodeControlFn s_pOther;			// what else moves them: her face
	void*      s_pOthers;
	bool       s_bPosed, s_bAsk;	// it is posed; and just now the animation is asked for instead
	HMODELANIM s_aAnim[NUM_A];
	Foot       s_aFeet[2];
	float      s_fHow;				// how much of all this there is, 0..1
	float      s_fHeading;			// which way the legs go, from where she looks
	float      s_fHips;				// how far the hips are turned that way
	float      s_fYaw;				// how she looked the last time
	float      s_fPlanted;			// how far she has turned since she put her feet down
	float      s_fTurn;				// ..and turning them after: 0..1, or -1
	float      s_fTurnFrom;
	float      s_fDrop;				// how far the hips are down
	float      s_fPoints;			// how much she holds a gun out, 0..1
	float      s_fKick = -1.0f;		// seconds of it, or -1
	bool       s_bBackward;
	LTVector   s_vWas, s_vVel;		// where she was, and how she goes from there

	// what the frame's pose comes to
	Mat3       s_mHips, s_mTorso, s_mChest, s_mHead;
	LTVector   s_vBody;				// added to where the hips are
	LTVector   s_aAnkle[2];
	Mat3       s_aFoot[2];
	float      s_fLegs;				// how much of the legs is from here
	float      s_fLow;				// M-P5-36: how much she lies, slides or dives, 0..1
	Mat3       s_mNeck, s_mArms;	// ..and what holds head and arms up then
	LTVector   s_aPole[2];			// ..and where her knees go
	LTVector   s_aSnapPos[NUM_N];
	Mat3       s_aSnapRot[NUM_N];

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

	// Each node comes with what was done to its parents already.
	void NodeFn(HOBJECT hObj, HMODELNODE hNode, LTMatrix* pMat, void*)
	{
		static Mat3 s_aThigh[2];			// (the hip is asked for before its knee)
		int i = 0;

		if (s_pOther)
			s_pOther(hObj, hNode, pMat, s_pOthers);
		while (i < NUM_N && s_aNode[i] != (int)(uint32)hNode)
			i++;
		if (!pMat || s_bAsk)
			return;
		if (i < NUM_N && s_bPosed)
		{
			Mat3     r = RotOf(*pMat);
			LTVector v(pMat->m[0][3], pMat->m[1][3], pMat->m[2][3]);
			int      nLeg = i >= N_HIPR ? 1 : 0;

			switch (i)
			{
				case N_BODY:  Put(pMat, s_mHips.Mul(r), v + s_vBody); break;
				case N_TORSO: Put(pMat, s_mTorso.Mul(r), v); break;
				case N_CHEST: Put(pMat, s_mChest.Mul(r), v); break;
				case N_NECK:  Put(pMat, s_mNeck.Mul(s_mHead.Mul(r)), v); break;
				case N_HEAD:  Put(pMat, s_mHead.Mul(r), v); break;
				case N_ARML:
				case N_ARMR:  if (s_fLow > 0.0f) Put(pMat, s_mArms.Mul(r), v); break;

				case N_HIPL:
				case N_HIPR:
				{
					if (s_fLegs <= 0.0f)
						break;
					// the knee is where both bones reach, on the side it bends to
					LTVector vThigh = s_aSnapRot[i].Transposed().Mul(s_aSnapPos[i + 1] - s_aSnapPos[i]);
					float    a = Len(s_aSnapPos[i + 1] - s_aSnapPos[i]), b = Len(s_aSnapPos[i + 2] - s_aSnapPos[i + 1]);
					LTVector vWay = s_aAnkle[nLeg] - v, vDir = Unit(vWay, LTVector(0, -1, 0));
					float    d = Clamp(Len(vWay), (float)fabs(a - b) + 1.0f, (a + b) * 0.998f);
					LTVector vWas = r.Mul(vThigh);
					LTVector vPole = s_mHips.Mul(s_aSnapPos[i + 1] - (s_aSnapPos[i] + s_aSnapPos[i + 2]) * 0.5f);
					LTVector vFore = s_aFoot[nLeg].Mul(LTVector((float)sin(s_fYaw), 0, (float)cos(s_fYaw)));
					vPole = (vPole + vFore * 6.0f) * (1.0f - s_fLow) + s_aPole[nLeg] * (s_fLow * 12.0f);
					vPole = Unit(vPole - vDir * Dot(vPole, vDir), vFore);
					float    c = (a * a + d * d - b * b) / (2.0f * a * d);
					c = Clamp(c, -1.0f, 1.0f);
					LTVector vKnee = vDir * (a * c) + vPole * (a * (float)sqrt(1.0f - c * c));
					Mat3     mTurn = Align(Unit(vWas, vDir), Unit(vKnee, vDir));
					s_aThigh[nLeg] = mTurn;
					Put(pMat, mTurn.Mul(r), v);
					break;
				}
				case N_KNEEL:
				case N_KNEER:
				{
					if (s_fLegs <= 0.0f)
						break;
					LTVector vShin = s_aSnapRot[i].Transposed().Mul(s_aSnapPos[i + 1] - s_aSnapPos[i]);
					Put(pMat, Align(Unit(r.Mul(vShin), LTVector(0, -1, 0)), Unit(s_aAnkle[nLeg] - v, LTVector(0, -1, 0))).Mul(r), v);
					break;
				}
				case N_FOOTL:
				case N_FOOTR:
					if (s_fLegs > 0.0f)
						Put(pMat, s_aFoot[nLeg].Mul(s_aSnapRot[i]), v);
					break;
			}
		}
		if (!s_pOther)
			P2BigHead_ScaleNode(hObj, hNode, pMat);
	}

	bool Snap(HOBJECT hBody)			// where the animation has it all
	{
		s_bAsk = true;
		bool bAll = true;
		for (int i = 0; i < NUM_N && bAll; i++)
		{
			LTransform tf;
			LTVector   vRight, vUp, vForward;
			bAll = g_pModelLT->GetNodeTransform(hBody, (HMODELNODE)s_aNode[i], tf, LTTRUE) == LT_OK;
			if (!bAll)
				break;
			g_pMathLT->GetRotationVectors(tf.m_Rot, vRight, vUp, vForward);
			s_aSnapPos[i] = tf.m_Pos;
			s_aSnapRot[i].x = vRight; s_aSnapRot[i].y = vUp; s_aSnapRot[i].z = vForward;
		}
		s_bAsk = false;
		return bAll;
	}

	bool Take(HOBJECT hBody)			// a body to pose
	{
		int i;

		s_hBody = LTNULL;
		s_pOther = LTNULL;
		for (i = 0; i < NUM_N; i++)
		{
			HMODELNODE hNode;
			if (g_pModelLT->GetNode(hBody, (char*)s_aNames[i], hNode) != LT_OK)
				return false;
			s_aNode[i] = (int)(uint32)hNode;
		}
		for (i = 0; i < NUM_A; i++)
			s_aAnim[i] = g_pLTClient->GetAnimIndex(hBody, (char*)s_aAnims[i].pName);
		s_aFeet[0].bHeld = s_aFeet[1].bHeld = false;
		s_aFeet[0].fGround = s_aFeet[1].fGround = 0.0f;
		s_aFeet[0].vOff.Init(); s_aFeet[1].vOff.Init();
		s_fHow = s_fHeading = s_fHips = s_fPlanted = s_fDrop = s_fPoints = 0.0f;
		s_fTurn = s_fKick = -1.0f;
		s_bBackward = false;
		g_pLTClient->GetObjectPos(hBody, &s_vWas);
		s_vVel.Init();
		s_hBody = hBody;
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
				if (s_aAnim[i] == hAnim && hAnim != INVALID_MODEL_ANIM)
				{
					*pAnim = i;
					return pTracker;
				}
		}
		return LTNULL;
	}
}

namespace
{
	// whether she holds a gun out: aiming or firing one, not reloading it
	bool Points(HOBJECT hBody)
	{
		static const char* const s_apNames[] =
		{
			"URAm", "URSAm", "URCAm", "URCSAm", "URFi", "URSFi", "URCFi", "URCSFi",
			"UPAm", "UPSAm", "UPCAm", "UPCSAm", "UPFi", "UPSFi", "UPCFi", "UPCSFi"
		};
		const int c_nNames = sizeof(s_apNames) / sizeof(s_apNames[0]);
		static HMODELANIM s_aIndex[c_nNames];
		static HOBJECT    s_hOf;
		LTAnimTracker*    pTracker = LTNULL;

		if (s_hOf != hBody)
		{
			for (int i = 0; i < c_nNames; i++)
				s_aIndex[i] = g_pLTClient->GetAnimIndex(hBody, (char*)s_apNames[i]);
			s_hOf = hBody;
		}
		if (g_pModelLT->GetMainTracker(hBody, pTracker) != LT_OK)
			return false;
		for (pTracker = pTracker ? pTracker->GetNext() : LTNULL; pTracker; pTracker = pTracker->GetNext())
		{
			HMODELANIM hAnim;
			if (g_pModelLT->GetCurAnim(pTracker, hAnim) == LT_OK && hAnim != INVALID_MODEL_ANIM)
				for (int i = 0; i < c_nNames; i++)
					if (s_aIndex[i] == hAnim)
						return true;
		}
		return false;
	}
}

// The game's own node control of the player's body goes through this one.
bool P5Third_Chain(HOBJECT hBody, NodeControlFn pFn, void* pUser)
{
	if (!s_hBody || hBody != s_hBody)
		return false;
	s_pOther = pFn;
	s_pOthers = pUser;
	return true;
}

void P5Third_Kick() { s_fKick = 0.0f; }

void P5Third_Reset()
{
	s_bAim = s_bOther = s_bChosen = false;
	s_fAim = 0.0f;
	s_fFree = 1.0f;
	s_bLeft = s_vtLeft.IsInitted() && s_vtLeft.GetFloat() != 0.0f;
	s_fSide = s_bLeft ? -1.0f : 1.0f;
	s_bEye = false;
	s_hBody = LTNULL;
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
	if (bSeen || g_pGameClientShell->GetGameType() == SINGLE)
	{
		g_pGameClientShell->P5SetChase(bSeen);
		s_bEye = false;
		s_fFree = 0.3f;
		if (!bSeen)
		{
			if (g_pGameClientShell->IsZoomed())
				g_pGameClientShell->GetWeaponModel()->SetVisible(LTFALSE);
			if (s_hBody && s_hBody == g_pLTClient->GetClientObject())
				g_pLTClient->ModelNodeControl(s_hBody, LTNULL, LTNULL);
			s_hBody = LTNULL;
			if (!P5Third_Wanted())
				s_bAim = false;
		}
	}
}

// Once a frame, when she is where she is drawn.
void P5Third_Pose(float fTime)
{
	HOBJECT   hBody = g_pLTClient->GetClientObject();
	CMoveMgr* pMove = g_pGameClientShell->GetMoveMgr();
	int       i, nAnim = -1;

	if (!P5Third_On() || !hBody || g_pGameClientShell->IsPlayerDead())
	{
		s_bPosed = false;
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
	for (i = 0; i < (int)nThings; i++)
		g_pLTClient->SetObjectColor(aThings[i], 1, 1, 1, fSolid);

	if (s_hBody != hBody && !Take(hBody))
		return;
	g_pLTClient->ModelNodeControl(hBody, NodeFn, LTNULL);

	// ---- how she goes ----------------------------------------------------

	LTVector vPos, vDims, vUp(0, 1, 0);
	float    fYaw = g_pGameClientShell->GetYaw();
	LTVector vFore((float)sin(fYaw), 0, (float)cos(fYaw)), vRight((float)cos(fYaw), 0, -(float)sin(fYaw));
	bool     bLegs = !pMove->IsFreeMovement() && !pMove->IsBodyInLiquid() && !pMove->IsBodyOnLadder() && !pMove->IsZipCordOn();
	bool     bGround = bLegs && pMove->CanDoFootstep();

	// (by the ground she covers: a wall may be in her way)
	g_pLTClient->GetObjectPos(hBody, &vPos);
	if (fTime > 0.0001f)
	{
		LTVector vVel = (vPos - s_vWas) * (1.0f / fTime);
		vVel.y = 0.0f;
		if (Len(vVel) > 700.0f)					// (put somewhere else)
			vVel = s_vVel;
		s_vVel = s_vVel + (vVel - s_vVel) * (1.0f - (float)exp(-22.0f * fTime));
	}
	s_vWas = vPos;
	LTVector vVel = s_vVel;
	float fSpeed = Len(vVel);
	bool  bGoing = fSpeed > 12.0f;
	float fWay = bGoing ? (float)atan2(Dot(vVel, vRight), Dot(vVel, vFore)) : 0.0f;

	// sideways is forward, turned; what is more behind than beside is backward
	if (bGoing)
	{
		if ((float)fabs(fWay) > DEG2RAD(s_bBackward ? 88.0f : 105.0f))	s_bBackward = true;
		else															s_bBackward = false;
	}
	float fHeading = bGoing ? Angle(s_bBackward ? fWay + MATH_PI : fWay) : 0.0f;
	s_fHeading += Angle(fHeading - s_fHeading) * (1.0f - (float)exp(-11.0f * fTime));
	plat_ThirdLegs(!bLegs ? 0 : !bGoing ? 1 : s_bBackward ? 3 : 2, fSpeed > 185.0f);

	LTAnimTracker* pLegs = Legs(hBody, &nAnim);
	bool bKnown = pLegs != LTNULL;
	bool bSteps = bKnown && nAnim != A_STAND && nAnim != A_CROUCH;
	s_fHow = Near(s_fHow, bKnown && bLegs ? 1.0f : 0.0f, 12.0f, fTime);
	if (s_fHow < 0.01f && !(bKnown && bLegs))
	{
		s_bPosed = false;
		return;
	}

	// as fast as she is: some of it longer steps, the rest quicker ones
	float fLong = 1.0f;
	if (bSteps)
	{
		float  fMore = Clamp(fSpeed / s_aAnims[nAnim].fSpeed, 0.35f, 3.2f);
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
	if (P5Stance_Low())
		vDims.y = P5Stance_Dims();
	if (!Snap(hBody))
	{
		s_bPosed = false;
		return;
	}

	// ---- standing, her feet stay as she turns, and follow when it is far --

	float fTurned = Angle(fYaw - s_fYaw);
	s_fYaw = fYaw;
	float fLift = 0.0f;
	if (bGoing || !bGround || (float)fabs(fTurned) > 0.5f)
	{
		s_fPlanted = Near(s_fPlanted, 0.0f, 12.0f, fTime);
		s_fTurn = -1.0f;
	}
	else
	{
		s_fPlanted = Clamp(s_fPlanted - fTurned, -1.2f, 1.2f);
		if (s_fTurn < 0.0f && (float)fabs(s_fPlanted) > DEG2RAD(42.0f))
		{
			s_fTurn = 0.0f;
			s_fTurnFrom = s_fPlanted;
		}
		if (s_fTurn >= 0.0f)
		{
			float fWas = s_fTurn;
			s_fTurn += fTime / 0.42f;
			if (s_fTurn >= 1.0f)
			{
				s_fPlanted -= s_fTurnFrom * (1.0f - fWas);
				s_fTurn = -1.0f;
			}
			else
			{
				s_fPlanted -= s_fTurnFrom * (s_fTurn - fWas);
				fLift = s_fTurn;
			}
		}
	}

	// ---- hips and trunk --------------------------------------------------

	float fLean = P5Lean_Amount(), fPitch = g_pGameClientShell->GetPitch(), fKickOut = 0.0f, fKickUp = 0.0f;
	if (s_fKick >= 0.0f)
	{
		s_fKick += fTime;
		float t = s_fKick;
		if (t > 0.55f)
			s_fKick = -1.0f;
		else
		{
			float f = t < 0.12f ? t / 0.12f : t < 0.22f ? 1.0f : (0.55f - t) / 0.33f;
			fKickUp = f * f * (3.0f - 2.0f * f);
			f = t < 0.07f ? 0.0f : t < 0.14f ? (t - 0.07f) / 0.07f : t < 0.23f ? 1.0f : Clamp((0.40f - t) / 0.17f, 0.0f, 1.0f);
			fKickOut = f * f * (3.0f - 2.0f * f);
		}
	}

	s_fHips = Near(s_fHips, s_fHeading * 0.62f + s_fPlanted * 0.55f, 14.0f, fTime);
	float fHips = (s_fHips - 0.35f * fKickOut) * s_fHow;		// (the kicking hip comes forward)

	// A gun held out is straight before her in the animations: so she is bent
	// and turned to where, from there, what the reticle is on is.
	LTVector vLookFrom, vLookAt;
	float    fBend = fPitch * 0.62f, fAside = 0.0f;
	s_fPoints = Near(s_fPoints, Points(hBody) ? 1.0f : 0.0f, 9.0f, fTime);
	if (P5Third_Look(vLookFrom, vLookAt))
	{
		LTVector vGun = s_vEye + vRight * 5.0f - LTVector(0, 9.0f, 0), vAt = vLookFrom + vLookAt * s_fSeen;
		LTVector vAim = Unit(vAt - vGun, vFore);
		// (what is at her nose is not looked at with both hands)
		float    fNear = Clamp((s_fSeen - 60.0f) / 120.0f, 0.0f, 1.0f) * s_fPoints;
		fBend = Mix(fBend, -(float)asin(Clamp(vAim.y, -0.98f, 0.98f)), fNear);
		fBend = Clamp(fBend, -1.15f, 1.15f);
		fAside = Clamp(Angle((float)atan2(vAim.x, vAim.z) - fYaw), -0.5f, 0.5f) * fNear;
	}
	float fRoll = -fLean * DEG2RAD(23.0f);

	// M-P5-36: what she does low on the ground, or over it.  Her trunk goes
	// down, her arms and her head stay up at what she aims at.
	float fProne = P5Stance_Share(P5ST_PRONE), fSlide = P5Stance_Share(P5ST_SLIDE), fDive = P5Stance_Share(P5ST_DIVE);
	float fSum = fProne + fSlide + fDive;
	if (fSum > 1.0f)
	{
		fProne /= fSum; fSlide /= fSum; fDive /= fSum;
		fSum = 1.0f;
	}
	s_fLow = fSum * s_fHow;
	float fCrawl = P5Stance_Crawl(), fGoes = Clamp(fSpeed / 45.0f, 0.0f, 1.0f) * fProne;
	float fLowHips = fProne * 1.45f + fDive * 1.40f - fSlide * 0.95f;
	float fLowTorso = fProne * 1.30f + fDive * 1.28f - fSlide * 0.72f;
	float fLowChest = fProne * 1.08f + fDive * 1.12f - fSlide * 0.38f;
	// (arms that hang come forward; fists are up as they are)
	LTVector vArm = Unit(s_aSnapPos[N_HANDR] - s_aSnapPos[N_ARMR], vFore);
	float fArms = Mix(-1.35f * Clamp(-vArm.y * 1.2f, 0.0f, 1.0f), fBend, s_fPoints);
	fBend *= 1.0f - fSum;
	fHips *= 1.0f - fSum;
	fAside *= 1.0f - fSum;

	Mat3 mYaw = About(vUp, fHips + 0.10f * fGoes * (float)sin(fCrawl)).Mul(About(vRight, fLowHips * s_fHow));
	s_mHips = mYaw;
	// (the hips turn, the trunk turns back; about itself, each node: what is above comes along)
	s_mTorso = About(vRight, (fLowTorso - fLowHips) * s_fHow).Mul(About(vFore, fRoll * 0.45f * s_fHow).Mul(About(vRight, (fBend * 0.35f - 0.16f * fKickOut) * s_fHow)).Mul(About(vUp, -fHips * 0.55f)));
	s_mChest = About(vRight, (fLowChest - fLowTorso) * s_fHow).Mul(About(vUp, -0.22f * fGoes * (float)sin(fCrawl))).Mul(About(vFore, fRoll * 0.55f * s_fHow).Mul(About(vRight, fBend * 0.65f * s_fHow)).Mul(About(vUp, -fHips * 0.45f + fAside * s_fHow)));
	s_mHead = About(vFore, -fRoll * 0.33f * s_fHow).Mul(About(vRight, (fPitch - fBend) * 0.4f * (1.0f - fSum) * s_fHow));
	s_mNeck = About(vRight, (fPitch * 0.75f * fSum - fLowChest) * s_fHow);
	// (they undo what the trunk does under them)
	s_mArms = About(vRight, (fArms * fSum - fLowChest) * s_fHow).Mul(About(vUp, 0.12f * fGoes * (float)sin(fCrawl)));

	// ---- feet ------------------------------------------------------------

	bool  bHold = s_vtFeet.GetFloat() != 0.0f && bGround && s_fHow > 0.5f && fSum < 0.05f;
	s_fLegs = bKnown && bLegs && s_fHow > 0.3f ? 1.0f : 0.0f;
	float fFloor = vPos.y - vDims.y, fLow = 0.0f;
	Mat3  mWay = About(vUp, s_fHeading + s_fPlanted);

	for (i = 0; i < 2; i++)
	{
		Foot&    foot = s_aFeet[i];
		LTVector v = s_aSnapPos[i ? N_FOOTR : N_FOOTL] - vPos, vPoint, vNormal;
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
			float f = i == (s_fTurnFrom > 0.0f ? 1 : 0) ? fLift * 2.0f : fLift * 2.0f - 1.0f;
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
		s_aAnkle[i] = vAt;
		s_aFoot[i] = i == 0 && fKickUp > 0.0f ? About(vRight, -1.1f * fKickOut).Mul(mWay) : mWay;
		if (!bSteps && (float)fabs(fLean) > 0.01f)
			s_aFoot[i] = mWay;
	}

	// down as far as the lower foot, and as far as long legs need
	float fNeed = 0.0f;
	s_vBody = vRight * (fLean * 11.0f) + LTVector(0, fLow < 0.0f ? fLow : 0.0f, 0);
	for (i = 0; i < 2; i++)
	{
		int      n = i ? N_HIPR : N_HIPL;
		LTVector vHip = s_aSnapPos[N_BODY] + mYaw.Mul(s_aSnapPos[n] - s_aSnapPos[N_BODY]) + s_vBody;
		LTVector vFlat = s_aAnkle[i] - vHip;
		float    fReach = (Len(s_aSnapPos[n + 1] - s_aSnapPos[n]) + Len(s_aSnapPos[n + 2] - s_aSnapPos[n + 1])) * 0.985f;
		float    fHigh = -vFlat.y;
		vFlat.y = 0.0f;
		float    f = fReach * fReach - Dot(vFlat, vFlat);
		f = f > 100.0f ? (float)sqrt(f) : 10.0f;
		if (!(i == 0 && fKickUp > 0.05f) && fHigh - f > fNeed)
			fNeed = fHigh - f;
	}
	s_fDrop = Near(s_fDrop, Clamp(fNeed, 0.0f, 16.0f), 20.0f, fTime);
	s_vBody.y -= s_fDrop + 2.0f * fKickUp;

	// M-P5-36: her hips and feet, down there
	if (s_fLow > 0.0f)
	{
		LTVector vHips = vPos + vFore * ((fProne * -20.0f + fSlide * -4.0f + fDive * -12.0f) / fSum);
		vHips.y = fFloor + (fProne * 8.5f + fSlide * 9.5f + fDive * 15.0f) / fSum;
		s_vBody = s_vBody + (vHips - s_aSnapPos[N_BODY] - s_vBody) * s_fLow;

		for (i = 0; i < 2; i++)
		{
			int      n = i ? N_HIPR : N_HIPL;
			LTVector vSide = vRight * (i ? 1.0f : -1.0f);
			LTVector vHip = s_aSnapPos[N_BODY] + s_vBody + mYaw.Mul(s_aSnapPos[n] - s_aSnapPos[N_BODY]);
			float    fLeg = Len(s_aSnapPos[n + 1] - s_aSnapPos[n]) + Len(s_aSnapPos[n + 2] - s_aSnapPos[n + 1]);
			// crawling, one knee after the other comes up beside her
			float    fUp = Clamp((float)sin(fCrawl + i * MATH_PI), 0.0f, 1.0f) * fGoes / (fProne > 0.01f ? fProne : 1.0f);

			LTVector vLies = vHip - vFore * (fLeg * (0.96f - 0.40f * fUp)) + vSide * (3.0f + 10.0f * fUp);
			vLies.y = fFloor + 4.0f;
			LTVector vSlides = i ? vHip + vFore * 13.0f - vSide * 7.0f : vHip + vFore * (fLeg * 0.95f);
			vSlides.y = fFloor + 4.5f;
			LTVector vFlies = vHip - vFore * (fLeg * (i ? 0.88f : 0.97f)) + LTVector(0, i ? 7.0f : 1.0f, 0);

			LTVector vTo = (vLies * fProne + vSlides * fSlide + vFlies * fDive) * (1.0f / fSum);
			s_aAnkle[i] = s_aAnkle[i] + (vTo - s_aAnkle[i]) * s_fLow;
			s_aPole[i] = Unit((vSide * (0.4f + fUp) - vUp * 0.6f) * fProne +
				(i ? vSide + vFore * 0.4f + vUp * 0.5f : vUp + vFore * 0.2f) * fSlide - vUp * fDive, vFore);
			s_aFoot[i] = About(vRight, (fProne * 2.1f + fSlide * (i ? 0.7f : -0.55f) + fDive * 2.4f) * s_fHow).Mul(s_aFoot[i]);
		}
	}

	s_bPosed = true;
}

#endif // NOLF_NATIVE
