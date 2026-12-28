// ----------------------------------------------------------------------- //
//
// MODULE  : p5_shots.cpp
//
// PURPOSE : Package P5 (MODERN.md), M-P5-38: bullets that fly, as they are
//           seen and heard.  The server's side (object/p5_shots.cpp) moves
//           them and says where they are.
//
//           At full speed one is a streak; in bullet time a slug, with the
//           air it stirs behind it.  One that goes by her is heard.  Those
//           lying there are hit when it gets to them.
//
//           ProjectileBullets 0 is the original's way: there at once.
//
// ----------------------------------------------------------------------- //

#include "stdafx.h"
#include "cshell/p5_shots.h"

#ifdef NOLF_NATIVE

#include "shots.h"
#include "GameClientShell.h"
#include "WeaponMgr.h"
#include "ClientSoundMgr.h"
#include "VarTrack.h"
#include "cshell/p5_debris.h"
#include "cshell/p5_lean.h"
#include "cshell/p5_ragdoll.h"
#include "cshell/p5_stance.h"
#include "cshell/p8_vr.h"

extern CGameClientShell* g_pGameClientShell;
extern "C" int plat_TimeScale();		// native/plat/nolfplat_system.cpp

namespace
{
	struct Seen
	{
		int      nId;
		bool     bFlies, bBody, bPassed;
		ShotNote note;
		LTVector vAt, vWas, vStart;		// (vStart: of its trail)
		float    fGone, fAge;			// how far, and since it is over
	};

	Seen     s_aSeen[c_nShots];
	float    s_fSlow;					// 0 full speed .. 1 bullet time
	VarTrack s_vtOn, s_vtMine, s_vtTheirs, s_vtRifles, s_vtSlow, s_vtLead, s_vtThick, s_vtTrail, s_vtSize;

	LTVector V(const float* p) { return LTVector(p[0], p[1], p[2]); }

	// Where it is seen: it comes from the gun, and is soon on the line she aims along
	LTVector Shown(const Seen& s, const LTVector& vAt, float fGone)
	{
		float k = 1.0f - fGone / 260.0f;
		return k > 0.0f ? vAt + (V(s.note.aSeen) - V(s.note.aFrom)) * (k * k) : vAt;
	}

	LTVector ColorOf(int nAmmo)
	{
		AMMO* p = g_pWeaponMgr ? g_pWeaponMgr->GetAmmo(nAmmo) : LTNULL;
		if (p && strstr(p->szName, "phos"))		 return LTVector(255, 150, 60);
		if (p && strstr(p->szName, "cyan"))		 return LTVector(150, 255, 120);
		if (p && strstr(p->szName, "explosive")) return LTVector(255, 110, 50);
		return LTVector(255, 214, 140);
	}
}

void P5Shots_Init()
{
	s_vtOn.Init(g_pLTClient, "ProjectileBullets", LTNULL, 1.0f);
	s_vtMine.Init(g_pLTClient, "BulletSpeed", LTNULL, 12000.0f);
	s_vtTheirs.Init(g_pLTClient, "EnemyBulletSpeed", LTNULL, 5000.0f);
	s_vtRifles.Init(g_pLTClient, "RifleBulletSpeed", LTNULL, 1.4f);
	s_vtSlow.Init(g_pLTClient, "BulletTimeBullets", LTNULL, 0.4f);
	s_vtLead.Init(g_pLTClient, "EnemyBulletLead", LTNULL, 0.8f);
	s_vtThick.Init(g_pLTClient, "EnemyBulletSize", LTNULL, 5.0f);
	s_vtTrail.Init(g_pLTClient, "BulletTrails", LTNULL, 1.0f);
	s_vtSize.Init(g_pLTClient, "BulletSize", LTNULL, 0.6f);
}

bool P5Shots_Fly()
{
	return s_vtOn.IsInitted() && s_vtOn.GetFloat() != 0.0f && g_pGameClientShell && g_pGameClientShell->GetGameType() == SINGLE;
}

bool P5Shots_Light(int nWeapon)
{
	WEAPON* p = g_pWeaponMgr ? g_pWeaponMgr->GetWeapon(nWeapon) : LTNULL;
	return p && P5_IsPistol(p->szPVModel) && GetConsoleInt("PistolGore", 0) == 0;
}

bool P5Shots_InBody(const LTVector& vAt)
{
	ShotNote n;

	for (int i = 0; i < c_nShots && P5Shots_Fly(); i++)
		if (plat_ShotGet(i, &n) == SHOT_IN_BODY && n.bMine && (V(n.aAt) - vAt).MagSqr() < 8.0f * 8.0f)
			return true;
	return false;
}

void P5Shots_Update(float fTime)
{
	ShotRules rules;
	LTVector  vCam;
	float     fPace = plat_TimeScale() * 0.001f;
	int       i;

	s_fSlow = (1.0f - fPace) / 0.55f;
	s_fSlow = s_fSlow < 0.0f ? 0.0f : s_fSlow > 1.0f ? 1.0f : s_fSlow;

	memset(&rules, 0, sizeof(rules));
	rules.bOn = P5Shots_Fly();
	rules.bHand = P8VR_Hands();			// M-P8-11
	rules.fSpread = P8VR_Spread();
	if (rules.bOn)
	{
		rules.fMine = s_vtMine.GetFloat();
		rules.fTheirs = s_vtTheirs.GetFloat();
		rules.fRifles = s_vtRifles.GetFloat();
		rules.fSlow = 1.0f - (1.0f - s_vtSlow.GetFloat()) * s_fSlow;
		rules.fLead = s_vtLead.GetFloat();
		rules.fThick = s_vtThick.GetFloat();
		rules.fYaw = g_pGameClientShell->GetYaw();
		rules.fPitch = g_pGameClientShell->GetPitch();
		rules.fLean = P5Lean_Amount();
		rules.fHead = P5Stance_Head();
		rules.nStance = (int)P5Stance_Is();
	}
	plat_ShotRulesSet(&rules);

	g_pLTClient->GetObjectPos(g_pGameClientShell->GetCamera(), &vCam);
	for (i = 0; i < c_nShots; i++)
	{
		Seen&    s = s_aSeen[i];
		ShotNote n;
		int      nState = plat_ShotGet(i, &n);

		if (nState == SHOT_NONE)
		{
			s.nId = 0;
			continue;
		}
		if (s.nId != n.nId)
		{
			s.nId = n.nId;
			s.bFlies = true;
			s.bPassed = false;
			s.vAt = s.vWas = s.vStart = V(n.aFrom);
			s.fGone = s.fAge = 0.0f;
		}
		s.note = n;
		if (!s.bFlies)
		{
			s.fAge += fTime;
			continue;
		}

		// evenly, whenever the server had its turn
		LTVector vDir = V(n.aDir), vTo = V(n.aAt);
		s.vWas = s.vAt;
		if (nState == SHOT_FLIES)
		{
			LTVector vNext = s.vAt + vDir * (n.fSpeed * fTime);
			float    fOff = (vTo - vNext).Dot(vDir), fMost = 40.0f + n.fSpeed * 0.02f;
			s.vAt = fOff > fMost || fOff < -fMost ? vTo : vTo - vDir * (fOff * 0.7f);
		}
		else
		{
			s.vAt = vTo;
			s.bFlies = false;
		}
		float fStep = (s.vAt - s.vWas).Mag();
		s.fGone += fStep;

		AMMO* pAmmo = g_pWeaponMgr->GetAmmo(n.nAmmo);
		if (n.bMine && pAmmo)			// M-P5-23
			P5Ragdoll_Shot(s.vWas, vDir, fStep + (nState == SHOT_IN_BODY ? 150.0f : 0.0f), (float)pAmmo->nInstDamage, P5Shots_Light(n.nWeapon));

		// past her ear
		if (!n.bMine && !s.bPassed)
		{
			float fNow = (vCam - s.vAt).Dot(vDir);
			if (fNow <= 0.0f)
			{
				LTVector vBy = s.vAt + vDir * fNow;
				s.bPassed = true;
				if ((vBy - vCam).Mag() < 170.0f && s.fGone > 150.0f)
					g_pClientSoundMgr->PlaySoundFromPos(vBy, "Guns\\Snd\\flyby.wav", 600.0f, SOUNDPRIORITY_MISC_MEDIUM);
			}
		}
	}
}

void P5Shots_Draw(P5Drawing& d)
{
	float fTrails = s_vtTrail.IsInitted() ? s_vtTrail.GetFloat() : 0.0f;
	int   i, k;

	if (fTrails <= 0.0f)
		return;
	fTrails = fTrails > 2.0f ? 2.0f : fTrails;
	float fSize = s_vtSize.GetFloat(0.6f);
	fSize = fSize < 0.2f ? 0.2f : fSize > 3.0f ? 3.0f : fSize;
	float fLine = 0.4f + 0.6f * fSize;			// (what the air does, less so)

	for (i = 0; i < c_nShots; i++)
	{
		const Seen& s = s_aSeen[i];
		if (!s.nId || s.fAge > 0.25f || s.fGone < 1.0f)
			continue;

		LTVector vDir = V(s.note.aDir), vHead = Shown(s, s.vAt, s.fGone);
		LTVector vColor = ColorOf(s.note.nAmmo);
		float    fFast = 1.0f - s_fSlow;

		// the streak
		if (s.bFlies)
		{
			float fLong = 130.0f * fFast + 26.0f * s_fSlow;
			fLong = fLong > s.fGone ? s.fGone : fLong;
			LTVector vTail = Shown(s, s.vAt - vDir * fLong, s.fGone - fLong);
			float    fThin = (0.55f - 0.2f * s_fSlow) * fSize;
			d.Additive();
			d.Streak(vTail, vHead, fThin * 2.6f, vColor, 0.0f, 0.34f * fTrails * (0.35f + 0.65f * fFast), fSize * 1.5f);
			d.Streak(vTail + (vHead - vTail) * 0.4f, vHead, fThin, LTVector(255, 246, 220), 0.0f, 0.95f * (fTrails < 1.0f ? fTrails : 1.0f) * (0.3f + 0.7f * fFast), fSize);
		}

		if (s_fSlow <= 0.05f)
			continue;

		// the air behind it: a pale line that widens, and rings
		float fFade = (1.0f - s.fAge / 0.25f) * s_fSlow * fTrails;
		float fWake = s.fGone < 340.0f ? s.fGone : 340.0f;
		const int c_nParts = 8;
		d.Blend();
		for (k = 0; k < c_nParts; k++)
		{
			float a = fWake * k / c_nParts, b = fWake * (k + 1) / c_nParts;
			LTVector vA = Shown(s, s.vAt - vDir * a, s.fGone - a), vB = Shown(s, s.vAt - vDir * b, s.fGone - b);
			d.Streak(vB, vA, (0.5f + 1.5f * a / 340.0f) * fLine, LTVector(225, 235, 245), 0.30f * (1.0f - b / fWake) * fFade, 0.30f * (1.0f - a / fWake) * fFade, fLine);
		}
		for (float f = 26.0f - (float)fmod(s.fGone, 26.0f); f < fWake; f += 26.0f)
		{
			float fOld = f / 340.0f;
			d.Ring(Shown(s, s.vAt - vDir * f, s.fGone - f), vDir, 1.0f + 6.0f * (float)sqrt(fOld), 0.7f * fLine, LTVector(235, 242, 250), 0.24f * (1.0f - fOld) * (1.0f - f / fWake) * fFade);
		}

		// and the slug
		if (s.bFlies)
			d.Slug(vHead, vDir, 0.55f * fSize, 3.4f * fSize, LTVector(214, 140, 78));
	}
}

void P5Shots_Reset()
{
	memset(s_aSeen, 0, sizeof(s_aSeen));
}

#endif // NOLF_NATIVE
