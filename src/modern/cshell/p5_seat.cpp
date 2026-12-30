// ----------------------------------------------------------------------- //
//
// MODULE  : p5_seat.cpp
//
// PURPOSE : Package P5 (MODERN.md), M-P5-48: a vehicle under her, on a flat
//           screen.
//
//           In first person the game shows a pair of handlebars, made to be
//           looked at straight ahead: below them there was the road.  The
//           motorcycle or snowmobile that others see her on is there all the
//           time, and only hidden from her.  Here she sees it too, without
//           the handlebars of its own, and her legs on either side of it: her
//           own model, in what she wears in this mission, sitting as she does
//           for others, with all above her waist drawn together in it.
//
//           In a headset p8_vr.cpp has the vehicle.
//
//           VehicleBody 0: nothing but the handlebars, as in the original.
//
//           Native port only (NOLF_NATIVE).
//
// ----------------------------------------------------------------------- //

#include "stdafx.h"
#include "cshell/p5_seat.h"

#ifdef NOLF_NATIVE

#include "GameClientShell.h"
#include "VarTrack.h"
#include "VehicleMgr.h"
#include "cshell/p5_kick.h"
#include "cshell/p8_vr.h"

extern CGameClientShell*	g_pGameClientShell;
extern "C" void plat_Ride(int hObj, const int* pNodes);		// native/plat/nolfplat_system.cpp

namespace
{
	VarTrack	s_vtOn;
	HOBJECT		s_hRide;				// told anew every frame
	HOBJECT		s_hShown;
	HLOCALOBJ	s_hLegs;
	PlayerPhysicsModel s_eOn;
	int			s_nTorso;
	LTVector	s_vWaist;
	uint8		s_aLegs[256];			// nodes that are drawn
	float		s_fUp, s_fAhead;		// P5Seat_Bars

	CVehicleMgr* Ride()
	{
		CMoveMgr* pMove = g_pGameClientShell ? g_pGameClientShell->GetMoveMgr() : LTNULL;
		CVehicleMgr* p = pMove && pMove->GetObject() ? pMove->GetVehicleMgr() : LTNULL;
		return p && (p->GetPhysicsModel() == PPM_MOTORCYCLE || p->GetPhysicsModel() == PPM_SNOWMOBILE) ? p : LTNULL;
	}

	bool Wanted()
	{
		if (!s_vtOn.IsInitted())
			s_vtOn.Init(g_pLTClient, "VehicleBody", LTNULL, 1.0f);
		return s_vtOn.GetFloat() != 0.0f && !P8VR_On() && Ride() && g_pGameClientShell->IsFirstPerson() &&
			!g_pGameClientShell->IsPlayerDead() && !g_pGameClientShell->IsUsingExternalCamera();
	}

	int Node(HOBJECT hObj, const char* const* pNames)
	{
		HMODELNODE h;
		for (int i = 0; pNames[i]; i++)
			if (g_pModelLT->GetNode(hObj, (char*)pNames[i], h) == LT_OK)
				return (int)(uint32)h;
		return -1;
	}

	void Point(LTMatrix* pMat, const LTVector& v)
	{
		for (int r = 0; r < 3; r++)
			for (int c = 0; c < 3; c++)
				pMat->m[r][c] = 0.0f;
		pMat->m[0][3] = v.x;
		pMat->m[1][3] = v.y;
		pMat->m[2][3] = v.z;
	}

	void LegsFn(HOBJECT, HMODELNODE hNode, LTMatrix* pMat, void*)
	{
		int n = (int)(uint32)hNode;
		// (what comes before the trunk is what all of her hangs on)
		if (!pMat || n < s_nTorso || (n < 256 && s_aLegs[n]))
			return;
		if (n == s_nTorso)
			s_vWaist.Init(pMat->m[0][3], pMat->m[1][3], pMat->m[2][3]);
		Point(pMat, s_vWaist);
	}

	void NoLegs()
	{
		if (!s_hLegs)
			return;
		g_pLTClient->ModelNodeControl(s_hLegs, LTNULL, LTNULL);
		g_pLTClient->DeleteObject(s_hLegs);
		s_hLegs = LTNULL;
	}

	bool Legs(PlayerPhysicsModel eOn)
	{
		static const char* const s_aDrawn[] = {
			"null1_1", "_zN_Skeleton", "_zN_LowerBody",
			"Left_legu_pelvis_node", "Left_legu_node", "Left_legl_node", "Left_legl_foot_node",
			"Right_legu_pelvis_node", "Right_Legu_node", "Right_legl_node", "Right_legl_foot_node" };
		static const char* const s_aTorso[] = { "Torso_node", 0 };

		if (s_hLegs && s_eOn == eOn)
			return true;
		NoLegs();
		ObjectCreateStruct theStruct;
		INIT_OBJECTCREATESTRUCT(theStruct);
		if (!P5Leg_Wears(theStruct.m_Filename, theStruct.m_SkinNames[0], theStruct.m_SkinNames[1]))
			return false;
		theStruct.m_ObjectType = OT_MODEL;
		theStruct.m_Flags = FLAG_VISIBLE;
		theStruct.m_Flags2 = FLAG2_PORTALINVISIBLE | FLAG2_DYNAMICDIRLIGHT;
		theStruct.m_Pos.Init();
		theStruct.m_Rotation.Init();
		s_hLegs = g_pLTClient->CreateObject(&theStruct);
		if (!s_hLegs)
			return false;
		HMODELANIM hAnim = g_pLTClient->GetAnimIndex(s_hLegs, (char*)(eOn == PPM_SNOWMOBILE ? "LRdS" : "LRdM"));
		s_nTorso = Node(s_hLegs, s_aTorso);
		memset(s_aLegs, 0, sizeof(s_aLegs));
		for (int i = 0; i < (int)(sizeof(s_aDrawn) / sizeof(s_aDrawn[0])); i++)
		{
			const char* const aName[] = { s_aDrawn[i], 0 };
			int n = Node(s_hLegs, aName);
			if (n >= 0 && n < 256)
				s_aLegs[n] = 1;
		}
		if (hAnim == INVALID_MODEL_ANIM || s_nTorso < 0)
		{
			NoLegs();
			return false;
		}
		s_eOn = eOn;
		g_pLTClient->SetModelLooping(s_hLegs, LTTRUE);
		g_pLTClient->SetModelAnimation(s_hLegs, hAnim);
		g_pLTClient->ModelNodeControl(s_hLegs, LegsFn, LTNULL);
		return true;
	}
}

// Whether this is a vehicle: by what one has.  (By its size a long gun was one, and
// the one that others see in her hand hung in the air by the bars)
bool P5Seat_Is(HOBJECT hObj)
{
	static const char* const s_aBars[] = { "Handle", "cyl8", 0 };
	static const char* const s_aHold[] = { "cyl97", "cube23", 0 };
	return Node(hObj, s_aBars) >= 0 && Node(hObj, s_aHold) >= 0;
}

bool P5Seat_Vehicle(HOBJECT hObj)
{
	if (!Wanted() || !P5Seat_Is(hObj))
		return false;
	s_hRide = hObj;
	return true;
}

void P5Seat_Update()
{
	static const char* const s_aNames[3][3] = { { "Handle", "cyl8", 0 }, { "cyl97", "cube23", 0 }, { "cyl104", 0, 0 } };
	HOBJECT hRide = Wanted() ? s_hRide : LTNULL;
	HOBJECT hBody = g_pLTClient->GetClientObject();

	// In a headset the bars stay upright, as her hands have them; the vehicle below
	// leaned, and came after them
	if (P8VR_Rides() && hBody && g_pGameClientShell->IsFirstPerson() && !g_pGameClientShell->IsPlayerDead())
	{
		LTVector   v;
		LTRotation r;
		g_pLTClient->GetObjectPos(g_pGameClientShell->GetMoveMgr()->GetObject(), &v);
		g_pLTClient->SetupEuler(&r, 0.0f, g_pGameClientShell->GetPlayerYaw(), 0.0f);
		g_pLTClient->SetObjectPos(hBody, &v, LTTRUE);
		g_pLTClient->SetObjectRotation(hBody, &r);
		g_pLTClient->ProcessAttachments(hBody);
	}

	s_hRide = LTNULL;
	if (hRide != s_hShown)
	{
		// its own bars, what holds them, and the windshield are before her already
		int aBars[3] = { -1, -1, -1 };
		for (int i = 0; i < 3 && hRide; i++)
			aBars[i] = Node(hRide, s_aNames[i]);
		plat_Ride((int)(size_t)hRide, aBars);
		s_hShown = hRide;
	}
	if (!hRide || !hBody)
	{
		NoLegs();
		return;
	}

	// Her body comes from the server, a little late: behind her at speed, and what
	// hangs on it too, and it leans by itself.  So it is put where the bars before
	// her say: they and the vehicle are one thing, however they lean, turn and shake
	LTVector   vPos, vEye, vAt, vOff, aCam[3], aIs[3], aW[3];
	LTRotation rRot, rCam;
	HOBJECT    hBars = Ride()->GetVehicleModel(), hCam = g_pGameClientShell->GetCamera();
	if (!hBars)
		return;
	g_pLTClient->GetObjectPos(g_pGameClientShell->GetMoveMgr()->GetObject(), &vPos);
	g_pLTClient->GetObjectPos(hCam, &vEye);
	g_pLTClient->GetObjectRotation(hCam, &rCam);
	g_pLTClient->GetRotationVectors(&rCam, &aCam[1], &aCam[0], &aCam[2]);
	g_pLTClient->GetObjectPos(hBars, &vAt);			// (in the camera's space)
	g_pLTClient->GetObjectRotation(hBars, &rRot);
	g_pLTClient->GetRotationVectors(&rRot, &aIs[1], &aIs[0], &aIs[2]);
	for (int i = 0; i < 3; i++)
		aW[i] = aCam[0] * aIs[i].x + aCam[1] * aIs[i].y + aCam[2] * aIs[i].z;
	// from where the bars are at rest, in their own axes, eleven times as large
	vOff = Ride()->GetVehicleOffset();
	vAt = (aCam[0] * vAt.x + aCam[1] * vAt.y + aCam[2] * vAt.z -
		aW[0] * vOff.x - aW[1] * (vOff.y + s_fUp) - aW[2] * (vOff.z + s_fAhead)) * 11.0f;
	// her eyes stay, and what is below them goes about them
	vPos = vEye + vAt - aW[1] * (vEye.y - vPos.y);
	g_pLTClient->AlignRotation(&rRot, &aW[2], &aW[1]);
	g_pLTClient->SetObjectPos(hBody, &vPos, LTTRUE);
	g_pLTClient->SetObjectRotation(hBody, &rRot);
	g_pLTClient->ProcessAttachments(hBody);

	if (g_pGameClientShell->IsZoomed() || !Legs(Ride()->GetPhysicsModel()))
	{
		NoLegs();
		return;
	}
	g_pLTClient->SetObjectPos(s_hLegs, &vPos, LTTRUE);
	g_pLTClient->SetObjectRotation(s_hLegs, &rRot);
}

bool P5Seat_On() { return s_hShown != LTNULL && Wanted(); }

// The handlebars before her are a little higher than the vehicle has them, as they
// look best from there: down to it, as she looks down
void P5Seat_Bars(float fPitch, float* pUp, float* pAhead)
{
	float f = P5Seat_On() ? (fPitch - DEG2RAD(6.0f)) / DEG2RAD(24.0f) : 0.0f;
	bool  bSnow = f > 0.0f && Ride()->GetPhysicsModel() == PPM_SNOWMOBILE;

	f = f < 0.0f ? 0.0f : f > 1.0f ? 1.0f : f;
	f = f * f * (3.0f - 2.0f * f) / 11.0f;		// (p8_vr.cpp: c_aOn, c_fLife)
	*pUp = s_fUp = (bSnow ? -11.5f : -9.5f) * f;
	*pAhead = s_fAhead = (bSnow ? 3.0f : 3.5f) * f;
}

// With both hands on the bars the view was level, and what turns it steers.  Now it
// goes down, not as far as with a gun, and comes back up by itself.  A hand that only
// steers, or a gyroscope, is never quite still: slow is nothing
float P5Seat_Glance(float fPitch)
{
	static float s_fIs, s_fStill, s_fLast;
	const float  fNow = g_pLTClient->GetTime(), fTime = g_pGameClientShell->GetFrameTime();

	if (fNow < s_fLast || fNow - s_fLast > 0.5f)
		s_fIs = 0.0f;
	s_fLast = fNow;
	if (!P5Seat_On())
		return s_fIs = 0.0f;
	float fMore = fPitch - s_fIs;
	s_fStill += fTime;
	if (fabs(fMore) < DEG2RAD(s_fIs > 0.02f ? 6.0f : 25.0f) * fTime)
		fMore = 0.0f;
	else
		s_fStill = 0.0f;
	s_fIs += fMore;
	if (s_fStill > 1.2f)
		s_fIs -= s_fIs * (1.0f - (float)exp(-5.0f * fTime));
	const float fMost = DEG2RAD(48.0f);			// (the arms on the bars end below that)
	return s_fIs = s_fIs < 0.001f ? 0.0f : s_fIs > fMost ? fMost : s_fIs;
}

void P5Seat_End()
{
	NoLegs();
	s_hRide = s_hShown = LTNULL;
	plat_Ride(0, 0);
}

#endif // NOLF_NATIVE
