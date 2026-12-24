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

#include <math.h>
#include <string.h>

extern CGameClientShell* g_pGameClientShell;

extern "C" int  plat_VROn();						// native/plat/nolfplat_vr.cpp
extern "C" int  plat_VRHead(float* p, int* pRecentred);
extern "C" void plat_VRScene(const float* p);
extern "C" void plat_VRFade(float f);
extern "C" void plat_VRLock(int b);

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

void P8VR_Init()
{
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
