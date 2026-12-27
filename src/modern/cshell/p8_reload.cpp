// ----------------------------------------------------------------------- //
//
// MODULE  : p8_reload.cpp
//
// PURPOSE : Package P8 (MODERN.md), M-P8-03: reloading by hand in a headset.
//
//           The reload button drops the magazine.  A new one is at the left
//           side of the waist: the left hand takes it there with its grip, and
//           brings it to the weapon, where it goes in.  A weapon that was
//           empty wants its slide or bolt pulled then (or the button once
//           more).  A revolver, the grenade launcher and the single-shot
//           pistol open instead, and close by themselves over what is put in;
//           the crossbow and the spear gun just want what they shoot.
//
//           What is moved are the joints of the weapon's own model.  The game
//           counts all rounds together, those in the weapon too: none is ever
//           lost with a magazine.  Changing weapons leaves a full one behind,
//           as it always did.
//
//           VRManualReload 0: the button plays the animation, as on a monitor.
//
//           Native port only (NOLF_NATIVE).
//
// ----------------------------------------------------------------------- //

#include "stdafx.h"
#include "cshell/p8_reload.h"

#ifdef NOLF_NATIVE

#include "GameClientShell.h"
#include "ClientSoundMgr.h"
#include "VarTrack.h"
#include "WeaponMgr.h"
#include "cshell/p7_rumble.h"
#include "cshell/p8_vr.h"

#include <math.h>
#include <string.h>

extern CGameClientShell* g_pGameClientShell;

namespace
{
	enum Kind { MAGAZINE, OPENS, LAID };

	// Measured on the models, held.  The joint of what goes in, where it is
	// taken hold of when it is in, the way it goes in, and which way its front
	// is; then the slide or bolt: its joint, where it is taken hold of, how far
	// it comes back, and whether it stays there when the last round is fired.
	// Of one that opens instead: the joint, what about, the axis (0 x, 2 z), degrees
	struct Works
	{
		const char* pModel;
		Kind  eKind;
		int   nLoad;
		float vLoad[3], vIn[3], vFront[3];
		int   nSlide;
		float vSlide[3], fBack;
		int   nStays;
	};
	const Works c_aWorks[] =
	{
		{ "Walther_pv",    MAGAZINE, 52, { 0, -0.45f, -0.20f }, { 0, 0.94f, 0.34f }, { 0, -0.34f, 0.94f }, 56, { 0, 0.46f, 0.0f }, 0.26f, 1 },
		{ "luger_pv",      MAGAZINE, 57, { 0, -0.47f, -0.26f }, { 0, 0.90f, 0.43f }, { 0, -0.43f, 0.90f }, 60, { 0, 0.48f, -0.1f }, 0.22f, 1 },
		{ "AK47_pv",       MAGAZINE, 24, { 0, -0.35f, 1.10f }, { 0, 1, 0 }, { 0, 0, 1 }, 22, { 0.12f, 0.55f, 0.88f }, 0.35f, 0 },
		{ "Sterling_pv",   MAGAZINE, 40, { -1.0f, 0.46f, 0.70f }, { 1, 0, 0 }, { 0, 0, 1 }, 38, { 0.12f, 0.52f, 0.24f }, 0.35f, 0 },
		{ "Dragunov_pv",   MAGAZINE, 14, { 0, -0.15f, 1.05f }, { 0, 1, 0 }, { 0, 0, 1 }, 27, { 0.11f, 0.47f, 0.60f }, 0.35f, 0 },
		{ "delisle_pv",    MAGAZINE, 37, { 0, -0.38f, 0.50f }, { 0, 1, 0 }, { 0, 0, 1 }, 32, { 0.20f, 0.30f, 0.17f }, 0.45f, 0 },
		{ "WaltherSMG_pv", MAGAZINE, 6, { 0, -0.50f, 0.55f }, { 0, 1, 0 }, { 0, 0, 1 }, 20, { -0.05f, 0.70f, 1.13f }, 0.40f, 0 },
		{ "SMGsky_pv",     MAGAZINE, 6, { 0, -0.50f, 0.55f }, { 0, 1, 0 }, { 0, 0, 1 }, 20, { -0.05f, 0.70f, 1.13f }, 0.40f, 0 },
		{ "S&W_pv",        OPENS, 33, { 0.01f, 0.36f, 0.14f }, { 0, 0, 1 }, { 0, 1, 0 }, 31, { -0.02f, 0.20f, 0 }, 75, 2 },
		{ "M79_pv",        OPENS, 37, { 0, 0.38f, 0.42f }, { 0, 0, 1 }, { 0, 1, 0 }, 28, { 0, 0.20f, 0.95f }, 32, 0 },
		{ "Contender_pv",  OPENS, 12, { 0, 0.375f, 0.20f }, { 0, 0, 1 }, { 0, 1, 0 }, 5, { 0, 0.27f, 0.42f }, 28, 0 },
		{ "crossbow_pv",   LAID, 31, { 0, 0.52f, 1.20f }, { 0, 0, 1 }, { 0, 1, 0 }, -1, { 0, 0, 0 }, 0, 0 },
		{ "speargun_pv",   LAID, 4, { 0, 0.57f, 1.50f }, { 0, 0, 1 }, { 0, 1, 0 }, -1, { 0, 0, 0 }, 0, 0 },
	};

	struct Place
	{
		LTVector a[3], t;							// rows, and where to
		LTVector Of(const LTVector& v) const { return LTVector(a[0].Dot(v), a[1].Dot(v), a[2].Dot(v)) + t; }
		LTVector Column(int n) const { return n == 0 ? LTVector(a[0].x, a[1].x, a[2].x) : n == 1 ? LTVector(a[0].y, a[1].y, a[2].y) : LTVector(a[0].z, a[1].z, a[2].z); }
	};
	LTVector Vec(const float* p) { return LTVector(p[0], p[1], p[2]); }
	LTVector Across(const LTVector& a, const LTVector& b)
	{
		return LTVector(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
	}
	Place Still()
	{
		Place p;
		p.a[0].Init(1, 0, 0);
		p.a[1].Init(0, 1, 0);
		p.a[2].Init(0, 0, 1);
		p.t.Init();
		return p;
	}
	Place Then(const Place& p, const Place& q)		// first p
	{
		Place r;
		for (int i = 0; i < 3; i++)
			r.a[i] = p.a[0] * q.a[i].x + p.a[1] * q.a[i].y + p.a[2] * q.a[i].z;
		r.t = q.Of(p.t);
		return r;
	}
	Place Back(const Place& p)
	{
		Place r;
		for (int i = 0; i < 3; i++)
			r.a[i] = p.Column(i);
		r.t = LTVector(-r.a[0].Dot(p.t), -r.a[1].Dot(p.t), -r.a[2].Dot(p.t));
		return r;
	}
	// two of the same, mixed: axes too
	Place Between(const Place& p, const Place& q, float f)
	{
		Place r;
		for (int i = 0; i < 3; i++)
			r.a[i] = p.a[i] * (1.0f - f) + q.a[i] * f;
		r.t = p.t * (1.0f - f) + q.t * f;
		if (r.a[0].Mag() < 0.01f || r.a[1].Mag() < 0.01f)
			return q;
		r.a[0].Norm();
		r.a[1] -= r.a[0] * r.a[0].Dot(r.a[1]);
		if (r.a[1].Mag() < 0.01f)
			return q;
		r.a[1].Norm();
		r.a[2] = Across(r.a[0], r.a[1]);
		return r;
	}

	VarTrack		s_vtOn;
	const Works*	s_p;
	WEAPON*			s_pWeapon;
	bool			s_bGun;				// it was in the hand, this frame or the last
	bool			s_bOut;				// nothing is in it
	bool			s_bInHand;			// the new one is in the left hand
	bool			s_bOpen, s_bPull;	// it is open; its slide wants pulling
	bool			s_bPulls, s_bPulled;	// the hand has it; and had it far enough back
	float			s_fPullFrom, s_fSlide;	// where the hand took it; how far back it is
	float			s_fOpen;			// 0 to 1
	float			s_fClose;			// until it closes
	float			s_fIn;				// 0 to 1: on its way from the hand into its place
	Place			s_aHand;			// it, in the hand
	bool			s_bFalls;			// the old one
	LTVector		s_vFalls;			// how fast, units a second
	Place			s_aFalls;
	float			s_fFalls;
	bool			s_bSqueezed, s_bAt;	// the left grip; the hand is where there is something to do

	CWeaponModel* Weapon() { return g_pGameClientShell ? g_pGameClientShell->GetWeaponModel() : LTNULL; }
	int All()
	{
		CPlayerStats* pStats = g_pGameClientShell->GetPlayerStats();
		return pStats && Weapon() ? pStats->GetAmmoCount(Weapon()->GetAmmoId()) : 0;
	}

	// The weapon's own sounds of its animation: out, in, the slide
	void PlayIts(int n)
	{
		if (!s_pWeapon)
			return;
		while (n > 0 && !s_pWeapon->szReloadSounds[n][0])
			n--;
		if (s_pWeapon->szReloadSounds[n][0])
			g_pClientSoundMgr->PlaySoundLocal(s_pWeapon->szReloadSounds[n], SOUNDPRIORITY_PLAYER_HIGH);
	}

	Place Opened()
	{
		Place p = Still();
		if (!s_p || s_p->eKind != OPENS || s_fOpen <= 0.0f)
			return p;
		float f = s_p->fBack * 0.0174533f * s_fOpen, c = (float)cos(f), s = (float)sin(f);
		if (s_p->nStays == 2)
		{
			p.a[0].Init(c, -s, 0);
			p.a[1].Init(s, c, 0);
		}
		else
		{
			p.a[1].Init(0, c, -s);
			p.a[2].Init(0, s, c);
		}
		LTVector vHinge = Vec(s_p->vSlide);
		p.t = vHinge - p.Of(vHinge);
		return p;
	}

	void Let(const Place& p)			// it falls, from there
	{
		s_bFalls = true;
		s_fFalls = 0.0f;
		s_vFalls.Init();
		s_aFalls = p;
	}

	void Loaded()
	{
		CWeaponModel* pModel = Weapon();
		bool bWasEmpty = pModel->GetAmmoInClip() <= 0;

		s_bOut = s_bInHand = s_bFalls = false;
		s_fIn = 0.0f;
		pModel->ReloadClip(LTFALSE, -1, LTTRUE);
		s_bPull = bWasEmpty && s_p->eKind == MAGAZINE;
		s_fClose = 0.3f;
		PlayIts(s_p->eKind == LAID ? 0 : 1);
		P7Rumble_Hand(0, 0.8f, 50);
		P7Rumble_Hand(1, 0.5f, 50);
	}

	void Home()							// the slide goes forward
	{
		s_bPull = s_bPulls = s_bPulled = false;
		PlayIts(2);
		P7Rumble_Hand(1, 0.7f, 50);
	}

	void Add(P8Move* pMoves, int& n, int nMost, int nNode, const Place& p)
	{
		if (n >= nMost || nNode < 0)
			return;
		pMoves[n].nNode = nNode;
		for (int i = 0; i < 3; i++)
			pMoves[n].aRow[i] = p.a[i];
		pMoves[n++].vTo = p.t;
	}
}

void P8Reload_Init() { s_vtOn.Init(g_pLTClient, "VRManualReload", LTNULL, 1.0f); }

void P8Reload_New(const char* pModel)
{
	const char* pName = pModel ? strrchr(pModel, '\\') : LTNULL;
	pName = pName ? pName + 1 : pModel;
	s_p = LTNULL;
	for (int i = 0; pName && i < (int)(sizeof(c_aWorks) / sizeof(c_aWorks[0])); i++)
		if (_strnicmp(pName, c_aWorks[i].pModel, strlen(c_aWorks[i].pModel)) == 0 && pName[strlen(c_aWorks[i].pModel)] == '.')
			s_p = &c_aWorks[i];
	s_bOut = s_bInHand = s_bOpen = s_bPull = s_bPulls = s_bPulled = s_bFalls = s_bGun = false;
	s_fSlide = s_fOpen = s_fIn = s_fClose = 0.0f;
}

bool P8Reload_Can()
{
	return s_p && s_bGun && (P8VR_Hands() || (P8VR_On() && g_pGameClientShell->IsZoomed())) && s_vtOn.IsInitted() && s_vtOn.GetFloat() != 0.0f;
}

bool P8Reload_Busy()
{
	// (asked while this frame's hand is not placed yet: P8VR_Hands does not know)
	return s_p && s_bGun && s_vtOn.GetFloat(1.0f) != 0.0f && (s_bInHand || s_bPulls || s_bAt);
}

bool P8Reload_Blocks()
{
	return P8Reload_Can() && (s_bOpen || s_fOpen > 0.01f || s_bPull || s_fIn > 0.0f ||
							  (Weapon()->GetAmmoInClip() <= 0 && All() > 0));
}

void P8Reload_Click()
{
	if (s_pWeapon && s_pWeapon->szDryFireSound[0])
		g_pClientSoundMgr->PlaySoundLocal(s_pWeapon->szDryFireSound, SOUNDPRIORITY_PLAYER_HIGH);
	P7Rumble_Hand(1, 0.25f, 20);
}

bool P8Reload_Button(bool bAll)
{
	CWeaponModel* pModel = Weapon();
	int nClip = pModel->GetAmmoInClip();

	if (s_bPull && !s_bOut && !bAll)
	{
		Home();
		return true;
	}
	if (s_p->eKind == LAID)
	{
		if (bAll)
			pModel->P8SetClip(0);
		return bAll || nClip <= 0;
	}
	if (s_bOut)
	{
		if (s_p->eKind == OPENS && !bAll)
		{
			// shut again, or open
			s_bOpen = !s_bOpen;
			PlayIts(s_bOpen ? 0 : 2);
		}
		return true;
	}
	if (!bAll && (nClip >= s_pWeapon->nShotsPerClip || nClip >= All()))
		return false;

	// what is in the barrel stays there
	pModel->P8SetClip(s_p->eKind == MAGAZINE && !bAll && nClip > 0 ? 1 : 0);
	s_bOut = true;
	s_bPull = false;
	s_bOpen = s_p->eKind == OPENS;
	Let(Opened());
	PlayIts(0);
	P7Rumble_Hand(1, 0.5f, 35);
	return true;
}

int P8Reload_Update(const P8Hands& h, P8Move* pMoves, int nMost)
{
	int n = 0;

	s_pWeapon = h.pWeapon;
	s_bGun = h.bGun;
	bool bWas = s_bSqueezed;
	s_bSqueezed = h.bLeft && h.fGrip > (s_bSqueezed ? 0.3f : 0.55f);
	bool bPressed = s_bSqueezed && !bWas;
	if (!s_p || s_vtOn.GetFloat(1.0f) == 0.0f)
		return 0;

	CWeaponModel* pModel = Weapon();
	int  nClip = pModel->GetAmmoInClip();
	bool bWasAt = s_bAt;
	s_bAt = false;

	// filled some other way: drawn anew, a loaded game
	if ((s_bOut || s_bOpen) && s_fIn <= 0.0f && nClip > (s_p->eKind == MAGAZINE ? 1 : 0))
		s_bOut = s_bInHand = s_bOpen = s_bPull = s_bFalls = false;
	// (a bolt or a spear is gone when it is shot)
	if (s_p->eKind == LAID)
		s_bOut = nClip <= 0;

	// it opens and shuts
	if (s_p->eKind == OPENS && !s_bOut && s_bOpen && (s_fClose -= h.fTime) <= 0.0f)
	{
		s_bOpen = false;
		PlayIts(2);
		P7Rumble_Hand(1, 0.6f, 45);
	}
	float fStep = h.fTime * 6.0f;
	s_fOpen += s_bOpen ? fStep : -fStep;
	s_fOpen = s_fOpen < 0.0f ? 0.0f : s_fOpen > 1.0f ? 1.0f : s_fOpen;
	Place aOpen = Opened();
	if (s_p->eKind == OPENS && s_fOpen > 0.0f)
		Add(pMoves, n, nMost, s_p->nSlide, aOpen);

	// A new one, from the waist
	LTVector vLoad = Vec(s_p->vLoad);
	bool bNeeds = s_bOut && !s_bInHand && s_fIn <= 0.0f && All() > nClip && h.bGun;
	if (bNeeds && h.bLeft && h.fDown > 0.42f && h.fDown < 1.15f && h.fAway < 0.42f)
	{
		s_bAt = true;
		if (bPressed)
		{
			s_bInHand = true;
			s_bFalls = false;
			P7Rumble_Hand(0, 0.6f, 40);
		}
	}
	if (s_bInHand)
	{
		// along the hand as it goes in; its own axes there, by those it has in the weapon
		LTVector vIn = Vec(s_p->vIn), vFront = Vec(s_p->vFront), vSide = Across(vIn, vFront);
		const LTVector &t = h.aLeft[0], &f = h.aLeft[1], s = Across(t, f);
		s_aHand.a[0] = vIn * t.x + vFront * f.x + vSide * s.x;
		s_aHand.a[1] = vIn * t.y + vFront * f.y + vSide * s.y;
		s_aHand.a[2] = vIn * t.z + vFront * f.z + vSide * s.z;
		s_aHand.t.Init();
		s_aHand.t = h.vLeft - s_aHand.Of(vLoad);

		bool bThere = (h.vLeft - aOpen.Of(vLoad)).Mag() * h.fUnit < 0.085f && (s_p->eKind != OPENS || s_fOpen > 0.7f);
		if (bThere && h.bGun)
		{
			s_bInHand = false;
			s_fIn = 0.001f;
		}
		else if (!s_bSqueezed)
		{
			s_bInHand = false;
			Let(s_aHand);
		}
	}
	if (s_fIn > 0.0f)
	{
		s_fIn += h.fTime * 9.0f;
		if (s_fIn >= 1.0f)
			Loaded();
	}

	// Where it is to be seen
	if (s_bFalls)
	{
		s_fFalls += h.fTime;
		s_vFalls -= h.vUp * (9.8f / h.fUnit * h.fTime);
		s_aFalls.t += s_vFalls * h.fTime;
		s_bFalls = s_fFalls < 0.8f;
	}
	if (s_bOut || s_fIn > 0.0f)
	{
		Place p = Still();
		if (s_fIn > 0.0f)
			p = Between(s_aHand, aOpen, s_fIn);
		else if (s_bInHand)
			p = s_aHand;
		else if (s_bFalls)
			p = s_aFalls;
		else
			p.a[0] = p.a[1] = p.a[2] = LTVector(0.0f, 0.0f, 0.0f);		// nowhere
		// (what opened carries it along already)
		Add(pMoves, n, nMost, s_p->nLoad, s_p->eKind == OPENS ? Then(Back(aOpen), p) : p);
	}

	// The slide
	if (s_p->eKind == MAGAZINE)
	{
		bool  bLocked = s_p->nStays == 1 && (s_bPull || nClip <= 0) && All() > 0;
		float fRest = bLocked ? s_p->fBack * 0.8f : 0.0f;
		LTVector vAt = Vec(s_p->vSlide) - LTVector(0.0f, 0.0f, 1.0f) * s_fSlide;
		if (s_bPull && !s_bOut && h.bLeft && h.bGun)
		{
			if (!s_bPulls && (h.vLeft - vAt).Mag() * h.fUnit < 0.11f)
			{
				s_bAt = true;
				if (bPressed)
				{
					s_bPulls = true;
					s_bPulled = false;
					s_fPullFrom = h.vLeft.z + s_fSlide;
					P7Rumble_Hand(0, 0.5f, 30);
				}
			}
			if (s_bPulls)
			{
				float f = s_fPullFrom - h.vLeft.z;
				s_fSlide = f < 0.0f ? 0.0f : f > s_p->fBack ? s_p->fBack : f;
				if (!s_bPulled && s_fSlide > s_p->fBack * 0.75f)
				{
					s_bPulled = true;
					P7Rumble_Hand(0, 0.5f, 30);
				}
				if (!s_bSqueezed || (s_bPulled && s_fSlide < s_p->fBack * 0.3f))
				{
					s_bPulls = false;
					if (s_bPulled)
						Home();
				}
			}
		}
		else
			s_bPulls = false;
		if (!s_bPulls)
		{
			float fMove = h.fTime * 6.0f;
			s_fSlide += fRest > s_fSlide ? (float)__min(fMove, fRest - s_fSlide) : -(float)__min(fMove, s_fSlide - fRest);
		}
		if (s_fSlide > 0.001f)
		{
			Place p = Still();
			p.t.z = -s_fSlide;
			Add(pMoves, n, nMost, s_p->nSlide, p);
		}
	}

	if (s_bAt && !bWasAt)
		P7Rumble_Hand(0, 0.25f, 20);
	return n;
}

#endif // NOLF_NATIVE
