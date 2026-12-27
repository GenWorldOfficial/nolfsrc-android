// ----------------------------------------------------------------------- //
//
// MODULE  : p7_rumble.cpp
//
// PURPOSE : Package P7 (MODERN.md), M-P7-16: what is felt in the hands.
//           The retail files say what happened, from #ifdef NOLF_NATIVE
//           blocks; how it feels is decided here, all in one place.
//
//           Two motors, as controllers have them: a heavy slow one and a
//           light quick one.  Rumble (0 to 1, Controller options) is how
//           strong; 0 turns it off.
//
//           Native port only (NOLF_NATIVE).
//
// ----------------------------------------------------------------------- //

#include "stdafx.h"
#include "cshell/p7_rumble.h"

#ifdef NOLF_NATIVE

#include "WeaponMgr.h"
#include "VarTrack.h"

extern "C" void plat_Rumble(int nHeavy, int nLight, int nMs);	// native/plat/nolfplat_pad.cpp: 0..1000
extern "C" void plat_VRBuzz(int nHand, int nHow, int nMs);		// native/plat/nolfplat_vr.cpp

namespace
{
	VarTrack	s_vtRumble;
	bool		s_bClicked;			// this reload was felt

	float Clamp(float f, float fMin, float fMax)
	{
		return f < fMin ? fMin : f > fMax ? fMax : f;
	}

	void Rumble(float fHeavy, float fLight, int nMs)
	{
		float fScale = Clamp(s_vtRumble.IsInitted() ? s_vtRumble.GetFloat() : 1.0f, 0.0f, 1.0f);

		if (fScale > 0.0f)
			plat_Rumble((int)(1000 * fScale * Clamp(fHeavy, 0.0f, 1.0f)), (int)(1000 * fScale * Clamp(fLight, 0.0f, 1.0f)), nMs);
	}
}

void P7Rumble_Init()
{
	s_vtRumble.Init(g_pLTClient, "Rumble", LTNULL, 1.0f);
}

// By what the shot does: a pistol taps, a shotgun or a rifle punches
void P7Rumble_Shot(WEAPON* pWeapon, AMMO* pAmmo, bool bSilenced)
{
	if (!pWeapon || !pAmmo || pAmmo->eType == GADGET)
		return;
	if (pAmmo->eInstDamageType == DT_MELEE)
	{
		Rumble(0.15f, 0.35f, 60);
		return;
	}

	float fDamage = (float)(pAmmo->nInstDamage * (pWeapon->nVectorsPerRound > 1 ? pWeapon->nVectorsPerRound : 1));
	if (pAmmo->nAreaDamage > fDamage)
		fDamage = (float)pAmmo->nAreaDamage;

	float f = Clamp(fDamage / 150.0f, 0.0f, 1.0f);
	float fScale = bSilenced ? 0.6f : 1.0f;
	Rumble((0.3f + 0.7f * f) * fScale, (0.5f + 0.4f * f) * fScale, 70 + (int)(110 * f));
}

void P7Rumble_Reload(P7ReloadStep eStep)
{
	if (eStep == P7RELOAD_START)
		s_bClicked = false;
	else if (eStep == P7RELOAD_CLICK || !s_bClicked)		// (a weapon without clicks: once, when it is ready)
	{
		s_bClicked = true;
		Rumble(0.12f, 0.4f, 45);
	}
}

void P7Rumble_Kick(bool bMet)
{
	if (bMet)
		Rumble(0.8f, 0.5f, 150);
	else
		Rumble(0.1f, 0.3f, 70);
}

void P7Rumble_Hurt(float fShare, bool bArmor)
{
	float f = Clamp(fShare * 2.0f, 0.0f, 1.0f);
	float fScale = bArmor ? 0.8f : 1.0f;		// (never less than a pistol's shot)
	Rumble((0.6f + 0.4f * f) * fScale, 0.4f + 0.4f * f, 180 + (int)(240 * f));
}

void P7Rumble_Hand(int nHand, float f, int nMs)
{
	float fScale = Clamp(s_vtRumble.IsInitted() ? s_vtRumble.GetFloat() : 1.0f, 0.0f, 1.0f);

	if (fScale > 0.0f)
		plat_VRBuzz(nHand, (int)(1000 * fScale * Clamp(f, 0.0f, 1.0f)), nMs);
}

void P7Rumble_Jump()
{
	Rumble(0.1f, 0.35f, 60);
}

void P7Rumble_Land(float fFell, float fHurts)
{
	float f = Clamp(fFell / (fHurts > 1.0f ? fHurts : 1.0f), 0.0f, 1.0f);
	Rumble(0.25f + 0.65f * f, 0.15f + 0.35f * f, 70 + (int)(130 * f));
}

#endif // NOLF_NATIVE
