// ----------------------------------------------------------------------- //
//
// MODULE  : p8_sounds.cpp
//
// PURPOSE : Package P8 (MODERN.md), M-P8-28: what is done to a weapon by hand
//           is heard.
//
//           The game has two or three recordings of each weapon being
//           reloaded, each made for a piece of an animation: a slide goes back
//           and forward in one, a magazine meets its well and is home in
//           another.  Hands take their own time over that.  So they are cut
//           where one movement ends and the next begins, and each piece is
//           played when the hand gets there.
//
//           Nothing of the recordings is in this project: what is here is only
//           from where to where, in the files of the player's own game.  What
//           a weapon has no recording of, another's stands in for, higher or
//           lower.
//
//           VRHandlingSounds: how loud, 100 as recorded; 0 none.
//
//           Native port only (NOLF_NATIVE).
//
// ----------------------------------------------------------------------- //

#include "stdafx.h"
#include "cshell/p8_sounds.h"

#ifdef NOLF_NATIVE

#include "GameClientShell.h"
#include "CommonUtilities.h"
#include "VarTrack.h"
#include "WeaponMgr.h"
#include "sounds.h"

#include <string.h>

extern CGameClientShell* g_pGameClientShell;

namespace
{
	// In Guns\Snd\.  From where to where, milliseconds (to 0: its end), how
	// loud and how fast.  Found by where each recording is loud and where it
	// is still
	struct Cut { const char* pFile; short nFrom, nTo; float fLoud, fPitch; };
	struct Set
	{
		const char* pModel;
		Cut a[P8S_NUM];
	};
#define NONE	{ LTNULL, 0, 0, 0, 0 }
#define GRIP(p)	{ "Sterling\\Select", 20, 140, 0.8f, p }
#define POUCH(p) { "P38\\Reload1", 0, 48, 0.8f, p }
	const Set c_aSets[] =
	{
		// rattle, grip, out, leaves, pouch, touch, seat, back, home, lift, lower, open, shut
		{ "Walther_pv", {
			{ "P38\\Select", 0, 60, 0.9f, 1.0f }, GRIP(1.15f),
			{ "P38\\Reload1", 40, 150, 1.0f, 1.0f }, { "P38\\Reload1", 150, 0, 1.0f, 1.0f }, POUCH(1.0f),
			{ "P38\\Reload1", 0, 48, 1.0f, 0.95f }, { "P38\\Reload2", 48, 0, 1.0f, 1.0f },
			{ "P38\\Select", 72, 184, 1.0f, 1.0f }, { "P38\\Select", 196, 0, 1.0f, 1.0f }, NONE, NONE, NONE, NONE } },
		{ "luger_pv", {
			{ "Luger\\Select", 0, 90, 1.1f, 1.0f }, GRIP(1.15f),
			{ "Luger\\Reload1", 0, 84, 0.9f, 1.0f }, { "Luger\\Reload1", 72, 0, 1.2f, 0.95f }, POUCH(1.08f),
			{ "Luger\\Reload3", 0, 36, 1.2f, 0.95f }, { "Luger\\Reload2", 48, 0, 1.0f, 1.0f },
			{ "Luger\\Select", 96, 264, 1.2f, 1.0f }, { "Luger\\Reload3", 0, 0, 1.0f, 1.0f }, NONE, NONE, NONE, NONE } },
		{ "S&W_pv", {
			{ "S&W\\Reload2", 0, 50, 1.6f, 1.0f }, GRIP(1.1f),
			NONE, { "S&W\\Reload1", 76, 0, 1.8f, 1.1f }, POUCH(1.2f),
			{ "S&W\\Reload2", 0, 50, 1.8f, 1.1f }, { "S&W\\Reload2", 50, 0, 1.8f, 1.0f },
			NONE, NONE, NONE, NONE,
			{ "S&W\\Reload1", 0, 0, 1.8f, 1.0f }, { "S&W\\Reload3", 0, 0, 1.8f, 1.0f } } },
		{ "AK47_pv", {
			{ "AK47\\Select", 0, 90, 0.9f, 1.0f }, GRIP(0.9f),
			{ "AK47\\Reload1", 0, 0, 1.0f, 1.0f }, { "AK47\\Reload2", 48, 200, 1.2f, 1.0f }, POUCH(0.85f),
			{ "AK47\\Reload2", 0, 44, 1.2f, 1.0f }, { "AK47\\Reload2", 228, 0, 1.0f, 1.0f },
			{ "AK47\\Reload3", 0, 152, 1.0f, 1.0f }, { "AK47\\Reload3", 158, 0, 1.0f, 1.0f }, NONE, NONE, NONE, NONE } },
		{ "Dragunov_pv", {
			{ "Dragunov\\Select", 0, 90, 0.9f, 0.96f }, GRIP(0.88f),
			{ "Dragunov\\Reload1", 0, 0, 1.0f, 0.95f }, { "Dragunov\\Reload2", 48, 200, 1.2f, 0.95f }, POUCH(0.9f),
			{ "Dragunov\\Reload2", 0, 44, 1.2f, 0.95f }, { "Dragunov\\Reload2", 228, 0, 1.0f, 0.95f },
			{ "AK47\\Reload3", 0, 152, 1.0f, 0.93f }, { "AK47\\Reload3", 158, 0, 1.0f, 0.93f }, NONE, NONE, NONE, NONE } },
		{ "Sterling_pv", {
			{ "Sterling\\Select", 0, 130, 1.4f, 1.0f }, GRIP(1.0f),
			{ "Sterling\\Reload1", 0, 0, 1.0f, 1.0f }, { "Sterling\\Reload2", 52, 0, 0.6f, 0.9f }, POUCH(0.92f),
			{ "Sterling\\Reload1", 0, 30, 1.2f, 1.0f }, { "Sterling\\Reload2", 0, 0, 1.0f, 1.0f },
			{ "Sterling\\Reload3", 0, 100, 1.0f, 1.0f }, { "Sterling\\Reload3", 104, 0, 1.0f, 1.0f }, NONE, NONE, NONE, NONE } },
		{ "WaltherSMG_pv", {
			{ "WaltherSMG\\Select", 0, 130, 1.4f, 1.05f }, GRIP(1.05f),
			{ "WaltherSMG\\Reload1", 0, 0, 1.0f, 1.05f }, { "WaltherSMG\\Reload2", 52, 0, 0.6f, 0.95f }, POUCH(0.95f),
			{ "WaltherSMG\\Reload1", 0, 30, 1.2f, 1.05f }, { "WaltherSMG\\Reload2", 0, 0, 1.0f, 1.05f },
			{ "WaltherSMG\\Reload3", 0, 100, 1.0f, 1.05f }, { "WaltherSMG\\Reload3", 104, 0, 1.0f, 1.05f }, NONE, NONE, NONE, NONE } },
		{ "SMGsky_pv", {
			{ "WaltherSMG\\Select", 0, 130, 1.4f, 1.05f }, GRIP(1.05f),
			{ "WaltherSMG\\Reload1", 0, 0, 1.0f, 1.05f }, { "WaltherSMG\\Reload2", 52, 0, 0.6f, 0.95f }, POUCH(0.95f),
			{ "WaltherSMG\\Reload1", 0, 30, 1.2f, 1.05f }, { "WaltherSMG\\Reload2", 0, 0, 1.0f, 1.05f },
			{ "WaltherSMG\\Reload3", 0, 100, 1.0f, 1.05f }, { "WaltherSMG\\Reload3", 104, 0, 1.0f, 1.05f }, NONE, NONE, NONE, NONE } },
		{ "delisle_pv", {
			{ "Delisle\\Select", 0, 66, 1.1f, 1.0f }, GRIP(0.9f),
			{ "Delisle\\Select", 60, 0, 1.0f, 1.1f }, { "AK47\\Reload2", 48, 200, 1.0f, 1.08f }, POUCH(0.95f),
			{ "Delisle\\Reload1", 8, 62, 1.0f, 1.0f }, { "AK47\\Reload2", 228, 0, 1.0f, 1.08f },
			{ "Delisle\\Reload1", 60, 124, 1.0f, 1.0f }, { "Delisle\\Reload1", 126, 270, 0.8f, 1.0f },
			{ "Delisle\\Select", 12, 66, 1.0f, 1.1f }, { "Delisle\\Reload2", 40, 0, 0.8f, 1.0f }, NONE, NONE } },
		{ "M79_pv", {
			{ "M79\\Reload", 0, 84, 0.6f, 1.1f }, GRIP(0.85f),
			NONE, { "S&W\\Reload1", 76, 0, 1.6f, 0.75f }, POUCH(0.75f),
			{ "S&W\\Reload2", 0, 50, 1.6f, 0.7f }, { "S&W\\Reload2", 50, 0, 1.8f, 0.72f },
			NONE, NONE, NONE, NONE,
			{ "M79\\Reload", 48, 126, 0.6f, 1.0f }, { "M79\\Reload", 84, 0, 0.6f, 1.0f } } },
		{ "Contender_pv", {
			{ "Contender\\Reload3", 60, 104, 0.9f, 1.0f }, GRIP(1.0f),
			NONE, { "S&W\\Reload1", 76, 0, 1.6f, 0.9f }, POUCH(1.15f),
			{ "Contender\\Reload2", 0, 56, 1.0f, 1.0f }, { "Contender\\Reload2", 56, 0, 0.8f, 1.05f },
			NONE, NONE, NONE, NONE,
			{ "Contender\\Reload1", 0, 0, 1.0f, 1.0f }, { "Contender\\Reload3", 72, 200, 1.0f, 1.0f } } },
		{ "crossbow_pv", {
			{ "Crossbow\\Select", 0, 130, 0.8f, 1.0f }, GRIP(0.95f), NONE, NONE, POUCH(1.3f),
			{ "Sterling\\Reload1", 0, 30, 1.0f, 1.2f }, { "Crossbow\\Reload1", 0, 0, 1.0f, 1.0f }, NONE, NONE, NONE, NONE, NONE, NONE } },
		{ "speargun_pv", {
			{ "Sterling\\Select", 0, 130, 1.4f, 0.9f }, GRIP(0.9f), NONE, NONE, POUCH(0.8f),
			{ "Sterling\\Reload1", 0, 30, 1.0f, 0.8f }, { "Sterling\\Reload1", 0, 0, 1.0f, 1.0f }, NONE, NONE, NONE, NONE, NONE, NONE } },
	};
#undef NONE
#undef GRIP
#undef POUCH
	// the coat, or leather
	const Cut c_Draw = { "P38\\Deselect", 24, 0, 0.9f, 1.12f };
	const Cut c_Away = { "P38\\Deselect", 0, 0, 0.9f, 0.96f };
	const Cut c_Pouch = { "P38\\Deselect", 60, 0, 0.55f, 1.3f };
	const Cut c_Put = { "impacts\\hand\\gen\\impact1", 0, 0, 0.4f, 1.0f };
	// whatever else is held: the laser, the case, a gadget
	const Cut c_Other[2] = { { "Sterling\\Select", 0, 130, 1.0f, 1.0f }, { "Sterling\\Select", 20, 140, 0.7f, 1.0f } };

	VarTrack s_vtLoud;

	// The recordings, as they are in the game's data.  Read once
	struct File { char szName[100]; char* pData; int nBytes; };
	File s_aFiles[48];
	int  s_nFiles;

	const File* Read(const char* pName)
	{
		for (int i = 0; i < s_nFiles; i++)
			if (strncmp(s_aFiles[i].szName, pName, sizeof(s_aFiles[i].szName) - 1) == 0)
				return &s_aFiles[i];
		if (s_nFiles >= (int)(sizeof(s_aFiles) / sizeof(s_aFiles[0])))
			return LTNULL;
		File& f = s_aFiles[s_nFiles++];
		strncpy(f.szName, pName, sizeof(f.szName) - 1);
		f.szName[sizeof(f.szName) - 1] = '\0';
		f.pData = LTNULL;
		f.nBytes = 0;
		char szPath[128];
		sprintf(szPath, strchr(pName, '.') ? "%.100s" : "Guns\\Snd\\%.100s.wav", pName);
		ILTStream* pStream = LTNULL;
		if (g_pLTClient->OpenFile(szPath, &pStream) != LT_OK || !pStream)
			return &f;
		unsigned long nLen = 0;
		pStream->GetLen(&nLen);
		if (nLen > 44 && nLen < 1000000)
		{
			f.pData = new char[nLen];
			if (pStream->Read(f.pData, nLen) == LT_OK)
				f.nBytes = (int)nLen;
		}
		pStream->Release();
		return &f;
	}

	bool Play(const Cut& cut, const LTVector& vAt, float fLoud, int nWait)
	{
		float fAll = s_vtLoud.GetFloat(100.0f) * 0.01f;
		if (!cut.pFile || fAll <= 0.0f || !GetConsoleInt("SoundEnable", 1))
			return cut.pFile != LTNULL;
		// (one hand closing on it can be two things to the weapon)
		static const Cut* s_pLast;
		static float      s_fLast;
		float fNow = g_pLTClient->GetTime();
		if (&cut == s_pLast && nWait == 0 && fNow >= s_fLast && fNow - s_fLast < 0.05f)
			return true;
		s_pLast = &cut;
		s_fLast = fNow;
		const File* pFile = Read(cut.pFile);
		if (!pFile || !pFile->nBytes)
			return false;

		// on the side where it is
		float fSide = 0.0f;
		if (HOBJECT hCamera = g_pGameClientShell->GetCamera())
		{
			LTVector   vCamera, vR, vU, vF;
			LTRotation rRot;
			g_pLTClient->GetObjectPos(hCamera, &vCamera);
			g_pLTClient->GetObjectRotation(hCamera, &rRot);
			g_pLTClient->GetRotationVectors(&rRot, &vU, &vR, &vF);
			LTVector v = vAt - vCamera;
			float f = v.Mag();
			if (f > 1.0f)
				fSide = v.Dot(vR) / f * 0.6f;
		}
		SoundPiece p;
		p.nFrom = cut.nFrom;
		p.nTo = cut.nTo;
		p.nWait = nWait;
		p.fLoud = cut.fLoud * fLoud * fAll * GetRandom(0.88f, 1.0f);
		p.fPitch = cut.fPitch * GetRandom(0.97f, 1.03f);		// (never twice the same)
		p.fSide = fSide;
		return plat_SoundPiece(pFile->pData, pFile->nBytes, &p) != 0;
	}

	const Set* Of(const WEAPON* pWeapon)
	{
		if (!pWeapon)
			return LTNULL;
		const char* pName = strrchr(pWeapon->szPVModel, '\\');
		pName = pName ? pName + 1 : pWeapon->szPVModel;
		for (int i = 0; i < (int)(sizeof(c_aSets) / sizeof(c_aSets[0])); i++)
			if (_strnicmp(pName, c_aSets[i].pModel, strlen(c_aSets[i].pModel)) == 0 && pName[strlen(c_aSets[i].pModel)] == '.')
				return &c_aSets[i];
		return LTNULL;
	}
}

void P8Sound_Init()
{
	s_vtLoud.Init(g_pLTClient, "VRHandlingSounds", LTNULL, 100.0f);
}

bool P8Sound_Play(const WEAPON* pWeapon, P8Heard eWhat, const LTVector& vAt, float fLoud, int nWait)
{
	const Set* pSet = Of(pWeapon);
	if (!pSet)
		return eWhat <= P8S_GRIP && Play(c_Other[eWhat], vAt, fLoud, nWait);
	if (eWhat == P8S_POUCH)
	{
		Play(c_Pouch, vAt, fLoud, nWait);
		nWait += 60;
	}
	return Play(pSet->a[eWhat], vAt, fLoud, nWait);
}

void P8Sound_Draw(const WEAPON* pWeapon, const LTVector& vAt, bool bSelect)
{
	Play(c_Draw, vAt, 1.0f, 0);
	Cut whole = { pWeapon ? pWeapon->szSelectSound : LTNULL, 0, 0, 1.0f, 1.0f };
	if (!bSelect || !whole.pFile || !whole.pFile[0] || !Play(whole, vAt, 1.0f, 95))
		P8Sound_Play(pWeapon, P8S_RATTLE, vAt, 1.0f, 95);
}

void P8Sound_Away(const WEAPON* pWeapon, const LTVector& vAt)
{
	P8Sound_Play(pWeapon, P8S_RATTLE, vAt, 0.6f, 0);
	Play(c_Away, vAt, 1.0f, 30);
	Play(c_Put, vAt, 1.0f, 130);
}

#endif // NOLF_NATIVE
