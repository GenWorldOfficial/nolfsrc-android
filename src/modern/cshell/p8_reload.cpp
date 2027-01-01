// ----------------------------------------------------------------------- //
//
// MODULE  : p8_reload.cpp
//
// PURPOSE : Package P8 (MODERN.md), M-P8-03: reloading by hand in a headset.
//
//           The reload button lets go of the magazine.  It slides out of its
//           well and falls to the ground, or, when the left hand is on the
//           pistol or on the magazine, comes down in that hand.  A new one is
//           at the left side of the waist: the left hand takes it there with
//           its grip and pushes it into the well, along which it slides.  A
//           weapon that was empty wants its slide or bolt pulled then (or the
//           button once more).  A revolver, the grenade launcher and the
//           single-shot pistol open instead.  The latter two close by
//           themselves over what is put in; the revolver, which is loaded with
//           a speed loader, is flicked shut to the right (or by the button).
//           The crossbow and the spear gun just want what they shoot.
//
//           A bolt-action rifle wants its bolt worked after each shot: its
//           handle taken, up, back, forward and down.
//
//           What is moved are the joints of the weapon's own model.  The game
//           counts all rounds together, those in the weapon too: none is ever
//           lost with a magazine.  Changing weapons leaves a full one behind,
//           as it always did.
//
//           M-P8-14: the slide or bolt can be pulled at any time.  A round that
//           was in the barrel flies out, and the next one comes in from the
//           magazine; it is not lost, the pocket has it back.  Pulled a little
//           way it only shows whether there is one.  Rounds are seen in
//           magazines, in the barrel and on the ground.  A revolver and the
//           others that open do so when they are full as well.
//
//           VRManualReload 0: the button plays the animation, as on a monitor.
//           VRManualBolt 0: the bolt works itself, as there.
//
//           Native port only (NOLF_NATIVE).
//
// ----------------------------------------------------------------------- //

#include "stdafx.h"
#include "cshell/p8_reload.h"

#ifdef NOLF_NATIVE

#include "GameClientShell.h"
#include "ClientSoundMgr.h"
#include "CommonUtilities.h"
#include "VarTrack.h"
#include "WeaponMgr.h"
#include "cshell/p7_rumble.h"
#include "cshell/p8_litter.h"
#include "cshell/p8_second.h"
#include "cshell/p8_sounds.h"
#include "cshell/p8_vr.h"
#include "vrgun.h"
#include "arms.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

extern CGameClientShell* g_pGameClientShell;

namespace
{
	enum Kind { MAGAZINE, OPENS, LAID };

	// Measured on the models, held.  The joint of what goes in, where it is
	// taken hold of when it is in, the way it goes in, and which way its front
	// is; then the slide or bolt: its joint, where it is taken hold of, how far
	// it comes back, and whether it stays there when the last round is fired (1),
	// or is one to be turned up first and worked after each shot (3).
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
		float fRail;		// how deep it goes in
	};
	const Works c_aWorks[] =
	{
		{ "Walther_pv",    MAGAZINE, 52, { 0, -0.45f, -0.20f }, { 0, 0.94f, 0.34f }, { 0, -0.34f, 0.94f }, 56, { 0, 0.46f, 0.0f }, 0.26f, 1, 0.50f },
		{ "luger_pv",      MAGAZINE, 57, { 0, -0.47f, -0.26f }, { 0, 0.90f, 0.43f }, { 0, -0.43f, 0.90f }, 60, { 0, 0.48f, -0.1f }, 0.22f, 1, 0.50f },
		{ "AK47_pv",       MAGAZINE, 24, { 0, -0.35f, 1.10f }, { 0, 1, 0 }, { 0, 0, 1 }, 22, { 0.12f, 0.55f, 0.88f }, 0.35f, 0, 0.32f },
		{ "Sterling_pv",   MAGAZINE, 40, { -1.0f, 0.46f, 0.70f }, { 1, 0, 0 }, { 0, 0, 1 }, 38, { 0.12f, 0.52f, 0.24f }, 0.35f, 0, 0.32f },
		{ "Dragunov_pv",   MAGAZINE, 14, { 0, -0.15f, 1.05f }, { 0, 1, 0 }, { 0, 0, 1 }, 27, { 0.11f, 0.47f, 0.60f }, 0.35f, 0, 0.28f },
		{ "delisle_pv",    MAGAZINE, 37, { 0, -0.38f, 0.50f }, { 0, 1, 0 }, { 0, 0, 1 }, 32, { 0.20f, 0.28f, 0.17f }, 0.40f, 3, 0.28f },
		{ "WaltherSMG_pv", MAGAZINE, 6, { 0, -0.50f, 0.55f }, { 0, 1, 0 }, { 0, 0, 1 }, 20, { -0.05f, 0.70f, 1.13f }, 0.40f, 0, 0.34f },
		{ "SMGsky_pv",     MAGAZINE, 6, { 0, -0.50f, 0.55f }, { 0, 1, 0 }, { 0, 0, 1 }, 20, { -0.05f, 0.70f, 1.13f }, 0.40f, 0, 0.34f },
		{ "S&W_pv",        OPENS, 33, { 0.01f, 0.36f, 0.0f }, { 0, 0, 1 }, { 0, 1, 0 }, 31, { -0.02f, 0.20f, 0 }, 75, 2, 0.26f },
		{ "M79_pv",        OPENS, 37, { 0, 0.38f, 0.22f }, { 0, 0, 1 }, { 0, 1, 0 }, 28, { 0, 0.20f, 0.95f }, 32, 0, 0.34f },
		{ "Contender_pv",  OPENS, 12, { 0, 0.375f, 0.02f }, { 0, 0, 1 }, { 0, 1, 0 }, 5, { 0, 0.27f, 0.42f }, 28, 0, 0.30f },
		{ "crossbow_pv",   LAID, 31, { 0, 0.52f, 1.20f }, { 0, 0, 1 }, { 0, 1, 0 }, -1, { 0, 0, 0 }, 0, 0, 0.00f },
		{ "speargun_pv",   LAID, 4, { 0, 0.57f, 1.50f }, { 0, 0, 1 }, { 0, 1, 0 }, -1, { 0, 0, 0 }, 0, 0, 0.00f },
	};

	// M-P8-14: the cartridges.  How long, how much of it the bullet, half as
	// wide; whether there is a neck; the topmost in the magazine, its middle,
	// held; the second beside it, so far; the one in the barrel: the middle of
	// its base when the slide is home; and an opening on the right that the
	// model has not got: how far out, from where to where, how high (or 0)
	struct Rounds
	{
		const char* pModel;
		float fLong, fBullet, fWide;
		bool  bNeck;
		float vTop[3], fBeside;
		float vBarrel[3];
		float fPort, zFrom, zTo, yFrom, yTo;
		// M-P8-42: the magazine is open, and deep: where its cartridges point, and the
		// way it goes up; vTop is the middle between the two rows then
		bool  bDeep;
		float vAlong[3], vStack[3];
	};
	const Rounds c_aRounds[] =
	{
		{ "Walther_pv",    0.160f, 0.052f, 0.0265f, false, { -0.010f, 0.360f, 0.110f }, 0.010f, { -0.016f, 0.445f, 0.330f }, 0 },
		{ "luger_pv",      0.160f, 0.052f, 0.0265f, false, { 0.007f, 0.345f, 0.210f }, 0.000f, { 0.010f, 0.455f, 0.160f }, 0 },
		{ "AK47_pv",       0.290f, 0.090f, 0.0310f, true,  { 0.018f, 0.385f, 0.778f }, 0.024f, { 0.050f, 0.565f, 0.960f }, 0 },
		{ "Sterling_pv",   0.160f, 0.052f, 0.0265f, false, { -0.075f, 0.448f, 0.548f }, 0.020f, { 0.134f, 0.453f, 0.690f }, 0.1295f, 0.42f, 0.69f, 0.415f, 0.490f },
		{ "Dragunov_pv",   0.380f, 0.120f, 0.0330f, true,  { 0.006f, 0.400f, 1.048f }, 0.020f, { 0.103f, 0.515f, 1.220f }, 0.0990f, 0.82f, 1.22f, 0.475f, 0.555f },
		{ "delisle_pv",    0.158f, 0.056f, 0.0330f, false, { 0.018f, 0.240f, 0.565f }, 0.010f, { 0.018f, 0.415f, 0.965f }, 0 },
		{ "WaltherSMG_pv", 0.158f, 0.052f, 0.0265f, false, { -0.026f, 0.214f, 0.555f }, 0.014f, { 0.053f, 0.530f, 0.770f }, 0.0480f, 0.48f, 0.77f, 0.490f, 0.570f },
		{ "SMGsky_pv",     0.158f, 0.052f, 0.0265f, false, { 0.002f, 0.094f, 0.535f }, 0.014f, { 0.075f, 0.410f, 0.750f }, 0.0700f, 0.46f, 0.75f, 0.370f, 0.450f },
	};

	// M-P8-21: with the shape of this project's own (arms.h), whose magazine
	// stands steeper in the handle
	const Works  c_NewWorks = { "Walther_pv", MAGAZINE, 52, { 0, -0.45f, -0.10f }, { 0, 0.977f, 0.215f }, { 0, -0.215f, 0.977f }, 56, { 0, 0.46f, 0.0f }, 0.26f, 1, 0.50f };
	const Rounds c_NewRounds = { "Walther_pv", 0.185f, 0.060f, 0.0300f, false, { 0.001f, 0.378f, 0.136f }, 0.000f, { 0.0f, 0.452f, 0.335f }, 0 };
	// M-P8-29: the MPL's works are where they were; its rounds are seen through
	// an opening that the shape has, before a bolt that is in it
	// (M-P8-30: and the others; what they have in the barrel lies before the bolt)
	// (M-P8-42: measured on the magazines as native/arms makes them, which are open above)
	const Rounds c_aNewRounds[] =
	{
		{ "WaltherSMG_pv", 0.158f, 0.052f, 0.0245f, false, { 0.0000f, 0.2360f, 0.5548f }, 0.0108f, { 0.000f, 0.431f, 0.797f }, 0, 0, 0, 0, 0, true, { 0.0000f, 0.0000f, 1.0000f }, { 0.0000f, 1.0000f, 0.0000f } },
		{ "SMGsky_pv",     0.158f, 0.052f, 0.0245f, false, { 0.0280f, 0.1160f, 0.5348f }, 0.0108f, { 0.022f, 0.311f, 0.777f }, 0, 0, 0, 0, 0, true, { 0.0000f, 0.0000f, 1.0000f }, { 0.0000f, 1.0000f, 0.0000f } },
		{ "luger_pv",      0.160f, 0.052f, 0.0245f, false, { 0.0000f, 0.3360f, 0.1667f }, 0.0000f, { 0.000f, 0.412f, 0.388f }, 0, 0, 0, 0, 0, true, { 0.0000f, 0.0000f, 1.0000f }, { 0.0000f, 0.9023f, 0.4311f } },
		{ "AK47_pv",       0.290f, 0.090f, 0.0290f, true,  { 0.0000f, 0.4055f, 0.8060f }, 0.0200f, { 0.010f, 0.584f, 0.957f }, 0, 0, 0, 0, 0, true, { 0.0000f, 0.2425f, 0.9701f }, { 0.0000f, 0.9701f, -0.2425f } },
		{ "Sterling_pv",   0.160f, 0.052f, 0.0245f, false, { -0.1000f, 0.4615f, 0.5450f }, 0.0195f, { 0.030f, 0.455f, 0.678f }, 0, 0, 0, 0, 0, true, { 0.0000f, 0.0000f, 1.0000f }, { 1.0000f, 0.0000f, 0.0000f } },
		{ "Dragunov_pv",   0.380f, 0.120f, 0.0310f, true,  { 0.0000f, 0.3920f, 1.0375f }, 0.0205f, { 0.012f, 0.546f, 1.294f }, 0, 0, 0, 0, 0, true, { 0.0000f, 0.0000f, 1.0000f }, { 0.0000f, 1.0000f, 0.0000f } },
		{ "delisle_pv",    0.158f, 0.056f, 0.0310f, false, { 0.0020f, 0.2505f, 0.5530f }, 0.0040f, { 0.002f, 0.415f, 0.988f }, 0, 0, 0, 0, 0, true, { 0.0000f, 0.0000f, 1.0000f }, { 0.0000f, 0.9949f, 0.1005f } },
	};
	// its bolt has its handle where the other's had none
	const Works  c_NewDragunov = { "Dragunov_pv", MAGAZINE, 14, { 0, -0.15f, 1.05f }, { 0, 1, 0 }, { 0, 0, 1 }, 27, { 0.15f, 0.54f, 1.22f }, 0.35f, 0, 0.28f };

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

	VarTrack		s_vtOn, s_vtBolt, s_vtNew;
	const Works*	s_p;
	const Rounds*	s_pRounds;
	bool			s_bNew;				// M-P8-21: as the weapons are drawn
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
	// On its rails: how far it is out, and what happens to it there
	enum Rail { NONE, SLIPS, TAKEN, GOES };		// it slides out by itself; in the hand; in
	Rail			s_eRail;
	float			s_fRail, s_fSlips;	// how far; how fast
	float			s_fFrom;			// where the hand was then, along them
	float			s_fRailed;			// 0 to 1: from the hand to the rails
	bool			s_bOld;				// what is in the hand was in it before
	int				s_nOld;				// ..with as many
	int				s_nHas;				// rounds in the magazine that is out
	bool			s_bClosed;			// an empty pistol's slide was let go home
	bool			s_bWasLocked;		// ..and was not, when the hand took it
	bool			s_bLook;			// it was opened though it is loaded
	bool			s_bAgain;
	bool			s_bLoader;			// the hand still has the speed loader, empty
	float			s_fLift;			// a bolt's handle: 0 down, 1 up
	bool			s_bBack, s_bForth, s_bUp;	// M-P8-28: it was heard going back, coming home; the handle going up
	bool			s_bSpent;			// it was fired, and its bolt not worked
	float			s_fShot;			// when that was
	P8Pose			s_Pose;
	P8Loader		s_Loader;

	typedef P8Thing	Thing;				// (what falls: p8_litter.cpp)
	Thing			s_Mag, s_Empty;		// the magazine; the speed loader
	Thing			s_aFlown[6];		// M-P8-14: rounds; what holds is a middle
	int				s_nFlown, s_nTip;
	P8Hands			s_h;				// of this frame
	bool			s_bMagSeen;			// M-P8-14: the magazine, or the well with it, and where
	Place			s_aMag;
	bool			s_bSqueezed, s_bAt;	// the left grip; the hand is where there is something to do

	CWeaponModel* Weapon() { return g_pGameClientShell ? g_pGameClientShell->GetWeaponModel() : LTNULL; }
	int All()
	{
		CPlayerStats* pStats = g_pGameClientShell->GetPlayerStats();
		if (!pStats || !Weapon())
			return 0;
		int n = (int)pStats->GetAmmoCount(Weapon()->GetAmmoId()) - P8Second_Uses(Weapon()->GetAmmoId());	// M-P8-15
		return n > 0 ? n : 0;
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

	LTVector ToWorld(const LTVector& v);
	// M-P8-28: a piece of them, where the weapon is, or the hand that works;
	// or the whole one, should there be no such piece
	void Heard(P8Heard eWhat, int nElse = -1, float fLoud = 1.0f, int nWait = 0, bool bHand = false)
	{
		LTVector vAt = s_h.vGun;
		if (bHand)
			vAt += ToWorld(s_h.vLeft) * s_h.fWorld;
		if (!P8Sound_Play(s_pWeapon, eWhat, vAt, fLoud, nWait) && nElse >= 0)
			PlayIts(nElse);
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

	LTVector ToWorld(const LTVector& v) { return s_h.aGun[0] * v.x + s_h.aGun[1] * v.y + s_h.aGun[2] * v.z; }

	// It falls, from there, on
	void Let(Thing& t, const Place& p, const LTVector& vVel, float fThick)
	{
		t.bOn = true;
		t.bLies = false;
		t.nBounced = 0;
		t.fAge = 0.0f;
		t.fThick = fThick;
		t.vAt = s_h.vGun + ToWorld(p.Of(Vec(s_p->vLoad))) * s_h.fWorld;
		for (int i = 0; i < 3; i++)
			t.a[i] = ToWorld(p.Column(i));
		t.vVel = vVel;
		t.vTurn = t.a[0] * GetRandom(-2.5f, 2.5f) + t.a[1] * GetRandom(-1.5f, 1.5f) + t.a[2] * GetRandom(-1.5f, 1.5f);
	}
	// what the ammunition does shows on the bullet
	int Tip(int nAmmo)
	{
		static const char* const s_aWhat[] = { "dum", "phos", "cyan", "expl" };
		AMMO* p = g_pWeaponMgr->GetAmmo((uint8)nAmmo);
		char  szName[64];
		szName[0] = '\0';
		if (p)
			strncpy(szName, p->szName, sizeof(szName) - 1);
		szName[sizeof(szName) - 1] = '\0';
		_strlwr(szName);
		for (int i = 0; i < 4; i++)
			if (strstr(szName, s_aWhat[i]))
				return i + 1;
		return 0;
	}
	// The topmost two of a magazine's rounds: their middles, held
	// (M-P8-42: with a deep one as many as are seen, in two rows that lie in each
	// other's gaps, or in one; each as far down as the last lets it)
	enum { SEEN = 4 };
	float Pitch()
	{
		const LTVector vA = Vec(s_pRounds->vAlong), vS = Vec(s_pRounds->vStack);
		const float w = s_pRounds->fWide * 2.0f, b = s_pRounds->fBeside * 2.0f, f = (vS - vA * vA.Dot(vS)).Mag();
		return (float)sqrt(w * w - b * b) / (f > 0.3f ? f : 0.3f);
	}
	int Seen(int nRounds) { int n = s_pRounds->bDeep ? SEEN : 2; return nRounds < n ? nRounds : n; }
	LTVector AlongRound() { return s_pRounds->bDeep ? Vec(s_pRounds->vAlong) : LTVector(0.0f, 0.0f, 1.0f); }
	LTVector TopRound(int i, bool bMiddle = false)
	{
		if (s_pRounds->bDeep)
		{
			const LTVector vS = Vec(s_pRounds->vStack), vSide = Across(vS, Vec(s_pRounds->vAlong));
			return Vec(s_pRounds->vTop) - vS * (Pitch() * i) + vSide * (bMiddle ? 0.0f : i & 1 ? -s_pRounds->fBeside : s_pRounds->fBeside);
		}
		LTVector v = Vec(s_pRounds->vTop), vInto = Vec(s_p->vIn), vSide = Across(vInto, LTVector(0.0f, 0.0f, 1.0f));
		return v + vSide * (i ? -s_pRounds->fBeside : s_pRounds->fBeside * 0.5f) - vInto * (i * s_pRounds->fWide * 1.75f);
	}
	// M-P8-16: what was let go of is a thing by itself from now on, and the
	// weapon's own joint is free for the next.  (A bolt or a spear is not)
	void Leave(WEAPON* pWeapon, int nRounds, int nAmmo)
	{
		if (s_p->eKind == LAID)
			return;
		P8LitterRound a[P8LITTER_ROUNDS];
		int n = 0;
		const bool bHas = s_p->eKind == MAGAZINE && s_pRounds;
		const LTVector vAlong = bHas ? AlongRound() : LTVector(0.0f, 0.0f, 1.0f), vUp = bHas && s_pRounds->bDeep ? Vec(s_pRounds->vStack) : LTVector(0.0f, 1.0f, 0.0f);
		for (int nMost = bHas ? Seen(nRounds) : 0; n < nMost; n++)
		{
			a[n].vAlong = vAlong;
			a[n].vUp = vUp;
			a[n].vAt = (TopRound(n) - Vec(s_p->vLoad)) * s_h.fWorld;
			a[n].fLong = s_pRounds->fLong * s_h.fWorld;
			a[n].fBullet = s_pRounds->fBullet * s_h.fWorld;
			a[n].fWide = s_pRounds->fWide * s_h.fWorld;
			a[n].nTip = Tip(nAmmo);
			a[n].bNeck = s_pRounds->bNeck;
		}
		if (bHas && s_pRounds->bDeep && n < SEEN)
		{
			a[n].vAlong = vAlong;
			a[n].vUp = vUp;
			a[n].vAt = (TopRound(n, true) - Vec(s_p->vLoad)) * s_h.fWorld;
			a[n].fLong = s_pRounds->fLong * 0.95f * s_h.fWorld;
			a[n].fBullet = s_pRounds->fWide * 0.9f * s_h.fWorld;
			a[n].fWide = (s_pRounds->fWide + s_pRounds->fBeside) * 0.97f * s_h.fWorld;
			a[n].nTip = VRGUN_FOLLOWER;
			a[n].bNeck = false;
			n++;
		}
		P8Litter_Magazine(s_Mag, pWeapon, s_p->nLoad, Vec(s_p->vLoad), s_h.fWorld, a, n);
		s_Mag.bOn = false;
	}
	Place Where(const Thing& t)			// as it is held now
	{
		Place p;
		for (int i = 0; i < 3; i++)
			p.a[i].Init(t.a[0].Dot(s_h.aGun[i]), t.a[1].Dot(s_h.aGun[i]), t.a[2].Dot(s_h.aGun[i]));
		LTVector v = (t.vAt - s_h.vGun) * (1.0f / s_h.fWorld);
		p.t.Init();
		p.t = LTVector(v.Dot(s_h.aGun[0]), v.Dot(s_h.aGun[1]), v.Dot(s_h.aGun[2])) - p.Of(Vec(s_p->vLoad));
		return p;
	}
	float Thick() { return (s_p->eKind == OPENS ? 0.11f : 0.085f) * s_h.fWorld; }

	// What the left hand has, as it has it: a magazine stands in the fist, and
	// goes in along the thumb; what is pushed in from behind points forward
	LTVector AlongThumb() { return Vec(s_p->eKind == OPENS ? s_p->vFront : s_p->vIn); }
	LTVector AlongFingers() { return Vec(s_p->eKind == OPENS ? s_p->vIn : s_p->vFront); }
	Place InHand()
	{
		Place p;
		LTVector vIn = AlongThumb(), vFront = AlongFingers(), vSide = Across(vIn, vFront);
		const LTVector &t = s_h.aLeft[0], &f = s_h.aLeft[1], s = Across(t, f);
		p.a[0] = vIn * t.x + vFront * f.x + vSide * s.x;
		p.a[1] = vIn * t.y + vFront * f.y + vSide * s.y;
		p.a[2] = vIn * t.z + vFront * f.z + vSide * s.z;
		p.t.Init();
		p.t = s_h.vLeft - p.Of(Vec(s_p->vLoad));
		return p;
	}
	Place OnRails(const Place& aOpen, float f)
	{
		Place p = Still();
		p.t = Vec(s_p->vIn) * -f;
		return Then(p, aOpen);
	}

	void Loaded()
	{
		CWeaponModel* pModel = Weapon();
		bool bWasEmpty = pModel->GetAmmoInClip() <= 0;

		s_bOut = s_bInHand = s_Mag.bOn = false;
		s_fIn = 0.0f;
		s_eRail = NONE;
		s_bAgain = true;
		if (s_bOld)
		{
			// (the one that was in it: with what it had, and what is in the barrel)
			pModel->P8SetClip(s_nOld + (bWasEmpty ? 0 : pModel->GetAmmoInClip()));
			bWasEmpty = bWasEmpty && s_nOld > 0;
		}
		else
			pModel->ReloadClip(LTFALSE, -1, LTTRUE);
		s_bPull = (bWasEmpty || s_bSpent) && s_p->eKind == MAGAZINE;
		s_bLoader = s_p->nStays == 2 && !s_bOld;
		s_fClose = 0.3f;
		Heard(P8S_SEAT, s_p->eKind == LAID ? 0 : 1);
		P7Rumble_Hand(P8VR_Hand(s_h.nHand), 0.8f, 50);
		P7Rumble_Hand(P8VR_Hand(1 - s_h.nHand), 0.5f, 50);
	}

	// M-P8-28.  bHand: a hand brought it there, and it was heard coming back.
	// A bolt with a handle is turned down then
	void Forward(bool bHand)
	{
		int nWait = 0;
		if (!bHand && s_fSlide < s_p->fBack * 0.35f)
		{
			if (s_p->nStays == 3)
				Heard(P8S_LIFT);
			Heard(P8S_BACK, -1, 1.0f, s_p->nStays == 3 ? 70 : 0);
			nWait = s_p->nStays == 3 ? 200 : 150;
		}
		if (!s_bForth)
			Heard(P8S_HOME, 2, 1.0f, nWait);
		if (s_p->nStays == 3)
			Heard(P8S_LOWER, -1, 1.0f, s_bForth ? 0 : nWait + 120);
		s_bBack = s_bForth = false;
	}
	void Home(bool bHand = false)		// the slide goes forward
	{
		s_bPull = s_bPulls = s_bPulled = s_bSpent = s_bClosed = false;
		Forward(bHand);
		P7Rumble_Hand(P8VR_Hand(1 - s_h.nHand), 0.7f, 50);
	}

	// M-P8-14: whether there is a round in the barrel, to be fired
	bool Chambered() { return s_p->eKind == MAGAZINE && !s_bPull && !s_bSpent && Weapon()->GetAmmoInClip() > 0; }

	// It is pulled back all the way: that flies out
	void Eject()
	{
		if (!Chambered())
			return;
		CWeaponModel* pModel = Weapon();
		if (s_pRounds)
		{
			Thing& t = s_aFlown[s_nFlown];
			s_nFlown = (s_nFlown + 1) % (int)(sizeof(s_aFlown) / sizeof(s_aFlown[0]));
			t.bOn = true;
			t.bLies = false;
			t.nBounced = 0;
			t.fAge = 0.0f;
			t.fThick = s_pRounds->fWide * 1.2f * s_h.fWorld;
			LTVector v = Vec(s_pRounds->vBarrel);
			v.z += s_pRounds->fLong * 0.5f - s_fSlide;
			v.x += 0.04f;
			v.y += 0.03f;
			t.vAt = s_h.vGun + ToWorld(v) * s_h.fWorld;
			for (int i = 0; i < 3; i++)
				t.a[i] = s_h.aGun[i];
			t.vVel = s_h.vLeftVel * 0.4f + s_h.aGun[0] * GetRandom(75.0f, 100.0f) + s_h.aGun[1] * GetRandom(75.0f, 105.0f) - s_h.aGun[2] * GetRandom(10.0f, 30.0f);
			t.vTurn = s_h.aGun[1] * GetRandom(-16.0f, -9.0f) + s_h.aGun[0] * GetRandom(-8.0f, 8.0f);
		}
		pModel->P8SetClip(pModel->GetAmmoInClip() - 1);
		if (pModel->GetAmmoInClip() <= 0)
			s_bClosed = false;			// (the magazine is empty: a pistol's slide stays back)
	}

	// The hand let go of it, or brought it home
	void Release()
	{
		if (s_bPull && !s_bOut)
		{
			Home(true);
			return;
		}
		s_bPulls = s_bPulled = false;
		if (Weapon()->GetAmmoInClip() <= 0)
			s_bClosed = s_bOut || s_bWasLocked;
		Forward(true);
		P7Rumble_Hand(P8VR_Hand(1 - s_h.nHand), 0.6f, 45);
	}

	// Whether the hand is at what can be pulled, there.  When it need not be
	// it must be nearer, and not below, where it holds the weapon
	bool AtSlide(const P8Hands& h, const LTVector& vAt, float fNeeds)
	{
		LTVector d = h.vLeft - vAt;
		if (s_bPull && !s_bOut)
			return d.Mag() * h.fUnit < fNeeds;
		if (h.bBoth || s_bInHand || s_eRail == GOES)
			return false;
		if (s_p->nStays != 3)
		{
			d.z = d.z > 0.15f ? d.z - 0.15f : d.z < -0.15f ? d.z + 0.15f : 0.0f;
			if (d.y < -0.2f)
				return false;
		}
		return d.Mag() * h.fUnit < 0.075f;
	}

	void Shut()							// what opened
	{
		s_bOpen = s_bLook = false;
		Heard(P8S_SHUT, 2);
		P7Rumble_Hand(P8VR_Hand(1 - s_h.nHand), 0.8f, 55);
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

	// The hand is seen there, as it is turned
	LTVector		s_vPulls;			// from what it pulls to the hand
	void Has(const LTVector& vAt)
	{
		s_Pose.bOn = true;
		s_Pose.vAt = vAt;
		s_Pose.vThumb = s_h.aLeft[0];
		s_Pose.vFingers = s_h.aLeft[1];
	}

	// A bolt with a handle: it is turned up before it comes back, and down when
	// it is home.  It stays where the hand leaves it
	void Bolt(const P8Hands& h, bool bPressed, P8Move* pMoves, int& n, int nMost)
	{
		const float fAxis = 0.42f, fFirst = 0.12f, fBack = s_p->fBack;		// how high it is; the way that only turns
		LTVector vEnd = Vec(s_p->vSlide) - LTVector(0.0f, fAxis, 0.0f);
		float fDown = (float)atan2(vEnd.y, vEnd.x), fFar = (float)sqrt(vEnd.x * vEnd.x + vEnd.y * vEnd.y);
		float fIs = fDown + s_fLift * 1.5708f;
		LTVector vAt((float)cos(fIs) * fFar, fAxis + (float)sin(fIs) * fFar, vEnd.z - s_fSlide);

		if (h.bLeft && h.bGun)
		{
			if (!s_bPulls && AtSlide(h, vAt, 0.12f))
			{
				s_bAt = s_bAt || bPressed || !s_bSqueezed;
				if (bPressed)
				{
					s_bPulls = true;
					s_vPulls = h.vLeft - vAt;
					s_fPullFrom = h.vLeft.z + s_fSlide + (s_fSlide > 0.0f ? fFirst : 0.0f);
					Heard(P8S_GRIP, -1, 0.5f, 0, true);
					P7Rumble_Hand(P8VR_Hand(s_h.nHand), 0.5f, 30);
				}
			}
			if (s_bPulls)
			{
				LTVector v = h.vLeft - s_vPulls;
				float fPull = s_fPullFrom - h.vLeft.z;					// from where it is home
				float fUp = ((float)atan2(v.y - fAxis, v.x) - fDown) / 1.5708f;
				fUp = fUp < -1.0f ? 1.0f : fUp < 0.0f ? 0.0f : fUp > 1.0f ? 1.0f : fUp;
				// (who only pulls turns it with that; who pushes it home, down)
				float fBy = fPull / fFirst;
				fBy = fBy < 0.0f ? 0.0f : fBy > 1.0f ? 1.0f : fBy;
				float fWant = s_fSlide > 0.01f ? 1.0f : s_bPulled ? fBy : fUp > fBy ? fUp : fBy;
				s_fLift += (fWant - s_fLift) * (1.0f - (float)exp(-22.0f * h.fTime));
				float fTo = s_fLift > 0.75f || s_fSlide > 0.01f ? fPull - fFirst : 0.0f;
				fTo = fTo < 0.0f ? 0.0f : fTo > fBack ? fBack : fTo;
				s_fSlide += (fTo - s_fSlide) * (1.0f - (float)exp(-45.0f * h.fTime));
				if (s_fSlide < 0.004f)
					s_fSlide = 0.0f;
				// (M-P8-28: up, back, and home again; down is Release)
				if (!s_bUp && !s_bPulled && s_fLift > 0.5f)
					Heard(P8S_LIFT);
				s_bUp = s_fLift > (s_bUp ? 0.2f : 0.5f);
				if (!s_bBack && !s_bPulled && s_fSlide > fBack * 0.4f)
				{
					s_bBack = true;
					Heard(P8S_BACK, 1);
				}
				if (s_bPulled && !s_bForth && s_fSlide < fBack * 0.25f)
				{
					s_bForth = true;
					Heard(P8S_HOME);
				}
				if (!s_bPulled && s_fSlide > fBack * 0.8f)
				{
					s_bPulled = true;
					Eject();
					P7Rumble_Hand(P8VR_Hand(s_h.nHand), 0.7f, 40);
					P7Rumble_Hand(P8VR_Hand(1 - s_h.nHand), 0.3f, 30);
				}
				Has(vAt + s_vPulls);
				if (s_bPulled && s_fSlide <= 0.0f && s_fLift < 0.35f)
					Release();
				else if (!s_bSqueezed)
				{
					s_bPulls = false;
					if (s_bPulled && s_fSlide < fBack * 0.35f)
						Release();
				}
			}
		}
		else
			s_bPulls = false;
		if (!s_bPulls && !s_bPulled)
		{
			// (not far enough, or home: it goes the rest of the way)
			float f = h.fTime * 5.0f;
			s_fSlide = s_fSlide > f ? s_fSlide - f : 0.0f;
			if (s_bBack && s_fSlide <= 0.0f)
			{
				s_bBack = false;
				Heard(P8S_HOME, -1, 0.6f);
				Heard(P8S_LOWER, -1, 0.6f, 110);
			}
			if (s_fSlide <= 0.0f)
				s_fLift = s_fLift > f * 2.0f ? s_fLift - f * 2.0f : 0.0f;
			s_bUp = s_bUp && s_fLift > 0.2f;
		}
		if (s_fSlide > 0.0f || s_fLift > 0.001f)
		{
			Place p = Still();
			float c = (float)cos(s_fLift * 1.5708f), s = (float)sin(s_fLift * 1.5708f);
			p.a[0].Init(c, -s, 0.0f);
			p.a[1].Init(s, c, 0.0f);
			LTVector vOn(0.0f, fAxis, 0.0f);
			p.t = vOn - p.Of(vOn) - LTVector(0.0f, 0.0f, s_fSlide);
			Add(pMoves, n, nMost, s_p->nSlide, p);
		}
	}
}

void P8Reload_Init()
{
	s_vtOn.Init(g_pLTClient, "VRManualReload", LTNULL, 1.0f);
	s_vtBolt.Init(g_pLTClient, "VRManualBolt", LTNULL, 1.0f);
	s_vtNew.Init(g_pLTClient, ARMS_VAR, LTNULL, 1.0f);
}

static void Find(const char* pModel)
{
	const char* pName = pModel ? strrchr(pModel, '\\') : LTNULL;
	pName = pName ? pName + 1 : pModel;
	s_p = LTNULL;
	for (int i = 0; pName && i < (int)(sizeof(c_aWorks) / sizeof(c_aWorks[0])); i++)
		if (_strnicmp(pName, c_aWorks[i].pModel, strlen(c_aWorks[i].pModel)) == 0 && pName[strlen(c_aWorks[i].pModel)] == '.')
			s_p = &c_aWorks[i];
	s_pRounds = LTNULL;
	for (int j = 0; s_p && j < (int)(sizeof(c_aRounds) / sizeof(c_aRounds[0])); j++)
		if (strcmp(s_p->pModel, c_aRounds[j].pModel) == 0)
			s_pRounds = &c_aRounds[j];
	if (s_p && strcmp(s_p->pModel, c_NewWorks.pModel) == 0 && s_vtNew.GetFloat(1.0f) != 0.0f)
	{
		s_p = &c_NewWorks;
		s_pRounds = &c_NewRounds;
	}
	if (s_p && strcmp(s_p->pModel, c_NewDragunov.pModel) == 0 && s_vtNew.GetFloat(1.0f) != 0.0f)
		s_p = &c_NewDragunov;
	for (int k = 0; s_p && k < (int)(sizeof(c_aNewRounds) / sizeof(c_aNewRounds[0])); k++)
		if (strcmp(s_p->pModel, c_aNewRounds[k].pModel) == 0 && s_vtNew.GetFloat(1.0f) != 0.0f)
			s_pRounds = &c_aNewRounds[k];
	s_bNew = s_vtNew.GetFloat(1.0f) != 0.0f;
}

void P8Reload_New(const char* pModel)
{
	Find(pModel);
	for (int k = 0; k < (int)(sizeof(s_aFlown) / sizeof(s_aFlown[0])); k++)
		s_aFlown[k].bOn = false;
	s_bClosed = s_bWasLocked = s_bLook = false;
	s_nHas = 0;
	s_bOut = s_bInHand = s_bOpen = s_bPull = s_bPulls = s_bPulled = s_bGun = false;
	s_bOld = s_bAgain = s_bLoader = s_bSpent = s_Mag.bOn = s_Empty.bOn = s_Pose.bOn = s_Loader.bOn = false;
	s_bBack = s_bForth = s_bUp = false;
	s_eRail = NONE;
	s_fSlide = s_fOpen = s_fIn = s_fClose = s_fRail = s_fRailed = s_fLift = 0.0f;
}

bool P8Reload_Can()
{
	return s_p && s_bGun && (P8VR_Hands() || (P8VR_On() && g_pGameClientShell->IsZoomed())) && s_vtOn.IsInitted() && s_vtOn.GetFloat() != 0.0f;
}

bool P8Reload_Bolt() { return P8Reload_Can() && s_p->nStays == 3 && s_vtBolt.GetFloat(1.0f) != 0.0f; }

void P8Reload_Shot()
{
	if (!P8Reload_Bolt())
		return;
	s_bPull = s_bSpent = true;
	s_bPulls = s_bPulled = false;
	s_fShot = g_pLTClient->GetTime();
}

float P8Reload_Near(const LTVector& vHand)
{
	float f = 1000.0f;
	if (!s_p || !s_bGun || s_vtOn.GetFloat(1.0f) == 0.0f)		// (this frame's hand is not placed yet)
		return f;
	if (s_p->eKind == MAGAZINE && !s_bOut)
		f = (vHand - Vec(s_p->vLoad)).Mag();
	if (s_p->eKind == MAGAZINE)
	{
		float g = (vHand - Vec(s_p->vSlide) + LTVector(0.0f, 0.0f, s_fSlide)).Mag();
		f = g < f ? g : f;
	}
	return f * s_h.fUnit;
}

bool P8Reload_Open() { return s_p && s_p->eKind == OPENS && s_fOpen > 0.02f; }

void P8Reload_Shown(P8Pose* pPose, P8Loader* pLoader)
{
	*pPose = s_Pose;
	*pLoader = s_Loader;
}

namespace
{
	// (at is its middle, in the world)
	void Round(VRGun* g, const LTVector& vAt, const LTVector& vAlong)
	{
		if (g->nRounds >= (int)(sizeof(g->Round) / sizeof(g->Round[0])))
			return;
		LTVector v = vAt - vAlong * (s_pRounds->fLong * 0.5f * s_h.fWorld);
		g->Round[g->nRounds].At[0] = v.x;
		g->Round[g->nRounds].At[1] = v.y;
		g->Round[g->nRounds].At[2] = v.z;
		g->Round[g->nRounds].Along[0] = vAlong.x;
		g->Round[g->nRounds].Along[1] = vAlong.y;
		g->Round[g->nRounds].Along[2] = vAlong.z;
		g->Round[g->nRounds].fLong = s_pRounds->fLong * s_h.fWorld;
		g->Round[g->nRounds].fBullet = s_pRounds->fBullet * s_h.fWorld;
		g->Round[g->nRounds].fWide = s_pRounds->fWide * s_h.fWorld;
		g->Round[g->nRounds].nTip = s_nTip;
		g->Round[g->nRounds].bNeck = s_pRounds->bNeck;
		g->nRounds++;
	}
}

void P8Reload_Rounds(VRGun* g)
{
	g->nRounds = 0;
	g->bPort = 0;
	if (s_p && s_bNew != (s_vtNew.GetFloat(1.0f) != 0.0f))		// (the menu's switch)
	{
		char szModel[64];
		sprintf(szModel, "%s.", s_p->pModel);
		Find(szModel);
	}
	if (!s_p || !s_pRounds || !s_vtOn.IsInitted() || s_vtOn.GetFloat() == 0.0f || !Weapon())
		return;
	s_nTip = Tip(Weapon()->GetAmmoId());
	const LTVector vForward(0.0f, 0.0f, 1.0f);
	int  nClip = Weapon()->GetAmmoInClip();
	bool bIn = Chambered();

	// on top of the magazine
	int nIn = s_bOut ? s_nHas : nClip - (bIn ? 1 : 0);
	if (s_bMagSeen && (s_bOut || s_fSlide > 0.03f))
	{
		LTVector vAlong = ToWorld(s_aMag.Of(AlongRound()) - s_aMag.t);
		const int nSeen = Seen(nIn > 0 ? nIn : 0);
		for (int i = 0; i < nSeen; i++)
		{
			Round(g, s_h.vGun + ToWorld(s_aMag.Of(TopRound(i))) * s_h.fWorld, vAlong);
		}
		// M-P8-42: the plate that pushes them up, under the last of them
		if (s_pRounds->bDeep && nSeen < SEEN && g->nRounds < (int)(sizeof(g->Round) / sizeof(g->Round[0])))
		{
			auto&    o = g->Round[g->nRounds++];
			LTVector v = s_h.vGun + ToWorld(s_aMag.Of(TopRound(nSeen, true))) * s_h.fWorld, vUp = ToWorld(s_aMag.Of(Vec(s_pRounds->vStack)) - s_aMag.t);
			o.At[0] = v.x;			o.At[1] = v.y;			o.At[2] = v.z;
			o.Along[0] = vAlong.x;	o.Along[1] = vAlong.y;	o.Along[2] = vAlong.z;
			o.Up[0] = vUp.x;		o.Up[1] = vUp.y;		o.Up[2] = vUp.z;
			o.fLong = s_pRounds->fLong * 0.95f * s_h.fWorld;
			o.fBullet = s_pRounds->fWide * 0.9f * s_h.fWorld;
			o.fWide = (s_pRounds->fWide + s_pRounds->fBeside) * 0.97f * s_h.fWorld;
			o.nTip = VRGUN_FOLLOWER;
			o.bNeck = 0;
		}
	}
	// before the slide or the bolt: the one from the barrel, or on its way there
	if (s_h.bGun && s_fSlide > 0.02f)
	{
		bool bNext = s_bPulled && !s_bOut && nClip > 0 && s_fSlide < s_p->fBack * 0.72f;
		if (s_bPulled ? bNext : bIn)
		{
			LTVector v = Vec(s_pRounds->vBarrel);
			v.z += s_pRounds->fLong * 0.5f - s_fSlide;
			Round(g, s_h.vGun + ToWorld(v) * s_h.fWorld, s_h.aGun[2]);
		}
		if (s_pRounds->fPort > 0.0f)
		{
			float zFrom = s_pRounds->zTo - s_fSlide;
			zFrom = zFrom < s_pRounds->zFrom ? s_pRounds->zFrom : zFrom;
			for (int i = 0; i < 4; i++)
			{
				LTVector v = s_h.vGun + ToWorld(LTVector(s_pRounds->fPort, i == 0 || i == 3 ? s_pRounds->yFrom : s_pRounds->yTo, i < 2 ? zFrom : s_pRounds->zTo)) * s_h.fWorld;
				g->Port[i * 3] = v.x;
				g->Port[i * 3 + 1] = v.y;
				g->Port[i * 3 + 2] = v.z;
			}
			g->bPort = 1;
		}
	}
	for (int k = 0; k < (int)(sizeof(s_aFlown) / sizeof(s_aFlown[0])); k++)
		if (s_aFlown[k].bOn)
			Round(g, s_aFlown[k].vAt, s_aFlown[k].a[2]);
}

bool P8Reload_Again()
{
	bool b = s_bAgain;
	s_bAgain = false;
	return b;
}

bool P8Reload_Busy()
{
	// (asked while this frame's hand is not placed yet: P8VR_Hands does not know)
	return s_p && s_bGun && s_vtOn.GetFloat(1.0f) != 0.0f && (s_bInHand || s_bPulls || s_bAt);
}

bool P8Reload_Blocks()
{
	// (and a server takes no shot sooner after the last than that rifle's own animation let it)
	return P8Reload_Can() && ((P8Reload_Bolt() && g_pLTClient->GetTime() - s_fShot < s_pWeapon->m_nFireDelay * 0.001f + 0.02f && g_pLTClient->GetTime() >= s_fShot) ||
							  s_bOpen || s_fOpen > 0.01f || (s_p->eKind == MAGAZINE && (s_bPulls || s_p->nStays == 3) && s_fSlide > 0.02f) || s_bPull || s_fIn > 0.0f || s_eRail == GOES ||
							  (Weapon()->GetAmmoInClip() <= 0 && All() > 0));
}

void P8Reload_Click()
{
	if (s_pWeapon && s_pWeapon->szDryFireSound[0])
		g_pClientSoundMgr->PlaySoundLocal(s_pWeapon->szDryFireSound, SOUNDPRIORITY_PLAYER_HIGH);
	P7Rumble_Hand(P8VR_Hand(1 - s_h.nHand), 0.25f, 20);
}

namespace
{
	void Out(bool bAll, bool bTakes)	// what is in it, into the hand or by itself
	{
		CWeaponModel* pModel = Weapon();
		int nClip = pModel->GetAmmoInClip();
		// what is in the barrel stays there
		int nStays = !bAll && Chambered() ? 1 : 0;
		s_nOld = s_nHas = nClip - nStays;
		s_bOld = s_bLook = false;
		pModel->P8SetClip(nStays);
		s_bOut = true;
		s_bPull = s_bPulls = s_bLoader = false;
		s_bOpen = s_p->eKind == OPENS;
		s_eRail = SLIPS;
		s_fRail = s_fSlips = 0.0f;
		s_fRailed = 1.0f;
		if (bTakes)
		{
			// the left hand is there: it has it
			s_eRail = TAKEN;
			s_bInHand = s_bOld = true;
			s_fFrom = (Vec(s_p->vLoad) - s_h.vLeft).Dot(Vec(s_p->vIn));
			s_fFrom = s_fFrom > 0.0f ? 0.0f : s_fFrom;
			P7Rumble_Hand(P8VR_Hand(s_h.nHand), 0.6f, 40);
		}
		Heard(s_p->eKind == OPENS ? P8S_OPEN : P8S_OUT, 0);
		if (!bTakes)
			Heard(P8S_LEAVES, -1, 0.8f, s_p->eKind == OPENS ? 170 : 80);
		P7Rumble_Hand(P8VR_Hand(1 - s_h.nHand), 0.5f, 35);
	}
}

bool P8Reload_Button(bool bAll)
{
	CWeaponModel* pModel = Weapon();
	int nClip = pModel->GetAmmoInClip();

	if (s_eRail == GOES)
		return true;
	if (s_p->eKind == OPENS && !s_bOut && s_bOpen && !bAll)
	{
		Shut();
		return true;
	}
	if (s_bPull && !s_bOut && !bAll && (!s_bSpent || nClip >= All()))
	{
		Home();
		return true;
	}
	if (s_p->nStays == 3 && s_bPulled && !s_bPulls && !bAll)
	{
		Release();					// (its bolt was left open)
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
			Heard(s_bOpen ? P8S_OPEN : P8S_SHUT, s_bOpen ? 0 : 2);
		}
		return true;
	}
	// (one that is full stays in, unless the left hand is there to take it)
	LTVector vLoad = Vec(s_p->vLoad);
	bool bTakes = s_p->eKind == MAGAZINE && s_h.bLeft && s_bSqueezed &&
				  ((s_h.bBoth && s_h.vLeft.Mag() * s_h.fUnit < 0.17f) || (s_h.vLeft - vLoad).Mag() * s_h.fUnit < 0.13f);
	if (!bAll && !bTakes && (nClip >= s_pWeapon->nShotsPerClip || nClip >= All()))
	{
		if (s_p->eKind != OPENS || nClip <= 0)
			return false;
		// M-P8-14: to look at what is in it
		s_bOpen = s_bLook = true;
		s_fClose = 0.3f;
		Heard(P8S_OPEN, 0);
		P7Rumble_Hand(P8VR_Hand(1 - s_h.nHand), 0.5f, 35);
		return true;
	}

	Out(bAll, bTakes);
	return true;
}

bool P8Reload_Belt()
{
	// (this frame's hand is not placed yet: P8Reload_Can does not know)
	if (!s_p || !s_bGun || !s_pWeapon || s_vtOn.GetFloat(1.0f) == 0.0f)
		return false;
	CWeaponModel* pModel = Weapon();
	int nFull = All() < s_pWeapon->nShotsPerClip ? All() : s_pWeapon->nShotsPerClip;
	if (nFull <= 0 || (pModel->GetAmmoInClip() >= nFull && !s_bOut && !s_bPull && !s_bOpen))
		return false;
	if (!s_bOut && s_p->eKind == MAGAZINE)
	{
		Let(s_Mag, OnRails(Still(), s_p->fRail), ToWorld(Vec(s_p->vIn)) * -60.0f, Thick());
		Leave(s_pWeapon, pModel->GetAmmoInClip(), pModel->GetAmmoId());
	}
	// (M-P8-28: all of it, one after the other)
	bool bPulls = s_bPull || s_bSpent || pModel->GetAmmoInClip() <= 0;
	int  nWait = 0;
	if (!s_bOut)
	{
		Heard(s_p->eKind == OPENS ? P8S_OPEN : P8S_OUT);
		nWait = 160;
	}
	Heard(P8S_TOUCH, -1, 1.0f, nWait);
	Heard(P8S_SEAT, 1, 1.0f, nWait + 90);
	if (s_p->eKind == OPENS)
		Heard(P8S_SHUT, -1, 1.0f, nWait + 320);
	else if (s_p->eKind == MAGAZINE && bPulls)
		Heard(P8S_HOME, -1, 1.0f, nWait + 330);
	pModel->P8SetClip(nFull);
	s_bOut = s_bInHand = s_bOpen = s_bPull = s_bPulls = s_bSpent = s_bPulled = s_bBack = s_bForth = false;
	s_eRail = NONE;
	s_fIn = 0.0f;
	P7Rumble_Hand(P8VR_Hand(1 - s_h.nHand), 0.7f, 50);
	return true;
}

void P8Reload_Shed(WEAPON* pWeapon, const LTVector& vGun, const LTVector* pAxes, float fWorld, int nRounds, int nAmmo)
{
	const Works*  pWas = s_p;
	const Rounds* pRoundsWas = s_pRounds;
	const P8Hands hWas = s_h;

	Find(pWeapon->szPVModel);
	if (s_p && s_p->eKind == MAGAZINE)
	{
		s_h.vGun = vGun;
		for (int i = 0; i < 3; i++)
			s_h.aGun[i] = pAxes[i];
		s_h.fWorld = fWorld;
		const Thing tWas = s_Mag;
		Let(s_Mag, OnRails(Still(), s_p->fRail), ToWorld(Vec(s_p->vIn)) * -60.0f, Thick());
		Leave(pWeapon, nRounds, nAmmo);
		s_Mag = tWas;
	}
	s_p = pWas;
	s_pRounds = pRoundsWas;
	s_h = hWas;
}

// M-P8-42: the joint of this weapon's magazine, or -1: it has none that comes out
int P8Reload_Loads(WEAPON* pWeapon)
{
	const Works*  pWas = s_p;
	const Rounds* pRoundsWas = s_pRounds;
	Find(pWeapon->szPVModel);
	const int n = s_p && s_p->eKind != LAID ? s_p->nLoad : -1;
	s_p = pWas;
	s_pRounds = pRoundsWas;
	return n;
}

// ..and the joint that opens, if it is one that does, or -1: how it is moved then, in
// the world (rows); f: how far, 0 to 1; the rest as P8Reload_Shed has it
int P8Reload_Swung(WEAPON* pWeapon, float f, const LTVector& vGun, const LTVector* a, float fWorld, float* pRows)
{
	const Works*  pWas = s_p;
	const Rounds* pRoundsWas = s_pRounds;
	const float   fWas = s_fOpen;
	int n = -1;
	Find(pWeapon->szPVModel);
	if (s_p && s_p->eKind == OPENS)
	{
		n = s_p->nSlide;
		s_fOpen = f * f * (3.0f - 2.0f * f);
		const Place p = Opened();
		LTVector b[3] = { a[0], a[1], a[2] };
		LTVector vTo = vGun + (a[0] * p.t.x + a[1] * p.t.y + a[2] * p.t.z) * fWorld;
		for (int r = 0; r < 3; r++)
		{
			// (out of the world into the hand, turned there, and back)
			const LTVector v = p.a[0] * b[0][r] + p.a[1] * b[1][r] + p.a[2] * b[2][r];
			const LTVector w = a[0] * v.x + a[1] * v.y + a[2] * v.z;
			pRows[r * 4] = w.x;
			pRows[r * 4 + 1] = w.y;
			pRows[r * 4 + 2] = w.z;
			pRows[r * 4 + 3] = vTo[r] - w.Dot(vGun);
		}
	}
	s_p = pWas;
	s_pRounds = pRoundsWas;
	s_fOpen = fWas;
	return n;
}

int P8Reload_Update(const P8Hands& h, P8Move* pMoves, int nMost)
{
	int n = 0;

	s_h = h;
	s_Pose.bOn = s_Loader.bOn = false;
	s_pWeapon = h.pWeapon;
	s_bGun = h.bGun;
	static int s_nHand;
	if (h.nHand != s_nHand)			// (the other one now: what it holds already it did not just take)
		s_bSqueezed = h.fGrip > 0.3f;
	s_nHand = h.nHand;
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
	if (s_bOut && s_eRail != GOES && s_fIn <= 0.0f && nClip > (s_p->eKind == MAGAZINE ? 1 : 0))
	{
		s_bOut = s_bInHand = s_bOpen = s_bPull = s_bSpent = s_Mag.bOn = false;
		s_eRail = NONE;
	}
	// (a bolt or a spear is gone when it is shot)
	if (s_p->eKind == LAID)
		s_bOut = nClip <= 0;

	// The right hand, while the left holds the weapon, just takes the magazine out
	if (h.nHand == 1 && bPressed && h.bLeft && h.bGun && s_p->eKind == MAGAZINE && !s_bOut && s_eRail == NONE && s_fIn <= 0.0f)
	{
		float fTo = (h.vLeft - Vec(s_p->vLoad)).Mag() * h.fUnit;
		if (fTo < 0.11f && fTo <= P8Reload_Near(h.vLeft) + 0.001f)
		{
			Out(false, true);
			nClip = pModel->GetAmmoInClip();
			bPressed = false;
		}
	}

	// it opens and shuts.  A revolver by a flick; the others over what was put in
	if (s_p->eKind == OPENS && s_bOpen)
	{
		s_fClose -= h.fTime;
		bool bFlick = h.fFlick >= 1.0f && s_fOpen > 0.9f && s_eRail != GOES && !(s_bInHand && s_fRailed > 0.0f);
		if (s_p->nStays == 2 ? bFlick && (s_bOut || s_fClose <= 0.0f) : !s_bOut && !s_bLook && s_fClose <= 0.0f)
			Shut();
	}
	float fStep = h.fTime * (s_p->nStays == 2 && !s_bOpen ? 11.0f : 6.0f);
	s_fOpen += s_bOpen ? fStep : -fStep;
	s_fOpen = s_fOpen < 0.0f ? 0.0f : s_fOpen > 1.0f ? 1.0f : s_fOpen;
	Place aOpen = Opened();
	if (s_p->eKind == OPENS && s_fOpen > 0.0f)
		Add(pMoves, n, nMost, s_p->nSlide, aOpen);

	// A new one, from the waist
	LTVector vLoad = Vec(s_p->vLoad), vIn = Vec(s_p->vIn);
	bool bNeeds = s_bOut && !s_bInHand && s_eRail != GOES && s_fIn <= 0.0f && All() > nClip && h.bGun;
	if (bNeeds && h.bLeft && h.fDown > 0.42f && h.fDown < 1.15f && h.fAway < 0.42f)
	{
		s_bAt = true;
		if (bPressed)
		{
			s_bInHand = true;
			s_bOld = s_bLoader = s_Mag.bOn = false;
			s_nHas = All() - nClip < s_pWeapon->nShotsPerClip ? All() - nClip : s_pWeapon->nShotsPerClip;
			s_eRail = NONE;
			s_fRailed = 0.0f;
			Heard(P8S_POUCH, -1, 1.0f, 0, true);
			P7Rumble_Hand(P8VR_Hand(s_h.nHand), 0.6f, 40);
		}
	}

	// By itself it slides out, however the weapon is held, and falls
	if (s_eRail == SLIPS)
	{
		float fDown = h.vUp.Dot(aOpen.Of(vIn) - aOpen.t);
		s_fSlips = s_fSlips < 0.5f / h.fUnit ? 0.5f / h.fUnit : s_fSlips;
		s_fSlips += (fDown > 0.0f ? fDown : 0.0f) * 9.8f / h.fUnit * h.fTime;
		s_fRail += s_fSlips * h.fTime;
		if ((s_p->eKind != OPENS || s_fOpen > 0.6f) && s_fRail >= s_p->fRail)
		{
			LTVector vOut = aOpen.Of(vIn) - aOpen.t;
			Let(s_Mag, OnRails(aOpen, s_fRail), ToWorld(vOut) * (-s_fSlips * h.fWorld), Thick());
			Leave(s_pWeapon, s_nHas, pModel->GetAmmoId());
			s_eRail = NONE;
		}
		else if (s_p->eKind == OPENS && s_fOpen <= 0.6f)
			s_fRail = s_fSlips = 0.0f;
	}

	// In the hand: free, or on the rails of the well
	if (s_bInHand && s_p->eKind != LAID)
	{
		LTVector vHand = Back(aOpen).Of(h.vLeft);
		float fOut = (vLoad - vHand).Dot(vIn);
		float fAside = (vHand - vLoad + vIn * fOut).Mag() * h.fUnit;
		bool  bCan = h.bGun && (s_p->eKind != OPENS || s_fOpen > 0.7f);
		float fL = s_p->fRail;

		if (s_eRail == TAKEN && s_fFrom <= 0.0f && s_bOld)
		{
			// on its way out: it comes a little by itself, then as the hand does,
			// and is where the hand is when it is out
			float f = (fOut - s_fFrom) / (fL - s_fFrom), fLeast = 0.18f * fL;
			f = f < 0.0f ? 0.0f : f > 1.0f ? 1.0f : f;
			s_fSlips += h.fTime * 5.0f;
			float e = s_fSlips > 1.0f ? 1.0f : s_fSlips;
			s_fRail = e * e * (3.0f - 2.0f * e) * fLeast + f * (fL - fLeast);
			if (fOut >= fL || fAside > 0.22f || !bCan)
			{
				s_eRail = NONE;
				Heard(P8S_LEAVES, -1, 1.0f, 0, true);
				P7Rumble_Hand(P8VR_Hand(s_h.nHand), 0.35f, 25);
			}
			// pushed back up again
			else if (fOut > fL * 0.75f && -ToWorld(vIn).Dot(h.vLeftVel) < -6.0f)
				s_fFrom = 1.0f;			// (it was well out: now it can go in)
		}
		else if (s_eRail == TAKEN)
		{
			if (s_fFrom > 0.0f && s_bOld)
				s_fRail += ((fOut < 0.0f ? 0.0f : fOut) - s_fRail) * (1.0f - (float)exp(-14.0f * h.fTime));
			else
				s_fRail = fOut < 0.0f ? 0.0f : fOut;
			float fClick = 0.045f / h.fUnit;
			fClick = fClick > fL * 0.45f ? fL * 0.45f : fClick;
			float fPush = -ToWorld(vIn).Dot(h.vLeftVel) / P8VR_Metre();		// metres a second, outwards
			if (fOut > fL * 1.15f || fAside > 0.16f || !bCan)
				s_eRail = NONE;
			else if (s_fRail < fClick && (!s_bOld || fPush < 0.25f) || (fPush < -0.7f && s_fRail < fL * 0.75f))
			{
				s_eRail = GOES;
				s_bInHand = false;
			}
		}
		else if (bCan && fOut < fL * 0.95f && fOut > -0.05f / h.fUnit && fAside < 0.08f)
		{
			// (its end finds the well)
			s_eRail = TAKEN;
			s_fFrom = 1.0f;
			Heard(P8S_TOUCH);
			P7Rumble_Hand(P8VR_Hand(s_h.nHand), 0.3f, 25);
			P7Rumble_Hand(P8VR_Hand(1 - s_h.nHand), 0.2f, 20);
		}
		if (s_bInHand && !s_bSqueezed)
		{
			s_bInHand = false;
			if (s_eRail == TAKEN)
			{
				s_eRail = SLIPS;
				s_fSlips = 0.0f;
				Heard(P8S_LEAVES, -1, 0.8f);
			}
			else
			{
				Let(s_Mag, InHand(), h.vLeftVel, Thick());
				Leave(s_pWeapon, s_nHas, pModel->GetAmmoId());
			}
		}
	}
	float fTo = s_eRail != NONE ? 1.0f : 0.0f, fBy = h.fTime * 8.0f;
	s_fRailed += fTo > s_fRailed ? (float)__min(fBy, fTo - s_fRailed) : -(float)__min(fBy, s_fRailed - fTo);
	if (s_eRail == GOES)
	{
		s_fRail -= h.fTime * (1.5f + s_fRail * 14.0f);
		if (s_fRail <= 0.0f)
		{
			s_fRail = 0.0f;
			Loaded();
			nClip = pModel->GetAmmoInClip();
		}
	}
	// (a bolt or a spear is laid on)
	if (s_bInHand && s_p->eKind == LAID)
	{
		s_aHand = InHand();
		if ((h.vLeft - vLoad).Mag() * h.fUnit < 0.10f && h.bGun)
		{
			s_bInHand = false;
			s_fIn = 0.001f;
			Heard(P8S_TOUCH);
		}
		else if (!s_bSqueezed)
		{
			s_bInHand = false;
			Let(s_Mag, s_aHand, h.vLeftVel, Thick());
		}
	}
	if (s_fIn > 0.0f)
	{
		s_fIn += h.fTime * 6.0f;
		if (s_fIn >= 1.0f)
			Loaded();
	}

	// Where it is to be seen
	P8Thing_Falls(s_Mag, h.fTime);
	if (s_bOut || s_fIn > 0.0f)
	{
		Place p = Still();
		float f = s_fIn * s_fIn * (3.0f - 2.0f * s_fIn);
		if (s_fIn > 0.0f)
			p = Between(s_aHand, aOpen, f);
		else if (s_bInHand && s_p->eKind == LAID)
			p = s_aHand;
		else if (s_bInHand)
		{
			f = s_fRailed * s_fRailed * (3.0f - 2.0f * s_fRailed);
			p = f <= 0.0f ? InHand() : Between(InHand(), OnRails(aOpen, s_fRail), f);
			// the hand goes where it does
			s_Pose.bOn = f > 0.0f;
			s_Pose.vAt = p.Of(vLoad);
			s_Pose.vThumb = p.Of(AlongThumb()) - p.t;
			s_Pose.vFingers = p.Of(AlongFingers()) - p.t;
		}
		else if (s_eRail == GOES || s_eRail == SLIPS)
		{
			p = OnRails(aOpen, s_fRail);
			if (s_eRail == GOES && s_bSqueezed)
			{
				if (s_fRailed < 1.0f)
					p = Between(InHand(), p, s_fRailed);
				s_Pose.bOn = true;
				s_Pose.vAt = p.Of(vLoad);
				s_Pose.vThumb = p.Of(AlongThumb()) - p.t;
				s_Pose.vFingers = p.Of(AlongFingers()) - p.t;
			}
		}
		else if (s_Mag.bOn)
			p = Where(s_Mag);
		else
			p.a[0] = p.a[1] = p.a[2] = LTVector(0.0f, 0.0f, 0.0f);		// nowhere
		// (what opened carries it along already)
		Add(pMoves, n, nMost, s_p->nLoad, s_p->eKind == OPENS ? Then(Back(aOpen), p) : p);
	}

	// M-P8-14: where the magazine is, for the rounds in it
	s_bMagSeen = s_p->eKind == MAGAZINE && s_pRounds && (n > 0 || !s_bOut) && (!s_bOut || s_bInHand || s_eRail != NONE || s_Mag.bOn);
	s_aMag = Still();
	if (s_bOut && n > 0)
	{
		for (int i = 0; i < 3; i++)
			s_aMag.a[i] = pMoves[n - 1].aRow[i];
		s_aMag.t = pMoves[n - 1].vTo;
	}
	for (int k = 0; k < (int)(sizeof(s_aFlown) / sizeof(s_aFlown[0])); k++)
	{
		P8Thing_Falls(s_aFlown[k], h.fTime);
		if (s_aFlown[k].bOn && s_aFlown[k].bLies && s_aFlown[k].fAge > 25.0f)
			s_aFlown[k].bOn = false;
	}

	// The speed loader's body: with the rounds, and then still in the hand until that opens
	if (s_p->nStays == 2)
	{
		if (s_bLoader && !s_bSqueezed)
		{
			s_bLoader = false;
			Let(s_Empty, InHand(), h.vLeftVel, Thick());
			P8Litter_Loader(s_Empty, ToWorld(InHand().Of(LTVector(vLoad.x, vLoad.y, 0.20f)) - InHand().Of(vLoad)) * h.fWorld);
			s_Empty.bOn = false;
		}
		bool  bWith = s_bInHand || (s_eRail == GOES && s_bOut);
		Place p = Still();
		if (bWith || s_bLoader)
			p = !bWith ? InHand() : s_eRail == GOES ? OnRails(aOpen, s_fRail) :
				s_fRailed > 0.0f ? Between(InHand(), OnRails(aOpen, s_fRail), s_fRailed * s_fRailed * (3.0f - 2.0f * s_fRailed)) : InHand();
		s_Loader.bOn = bWith || s_bLoader;
		if (s_Loader.bOn)
		{
			s_Loader.vAt = h.vGun + ToWorld(p.Of(LTVector(vLoad.x, vLoad.y, 0.20f))) * h.fWorld;
			for (int i = 0; i < 3; i++)
				s_Loader.a[i] = ToWorld(p.Column(i));
		}
	}

	// The slide
	if (s_p->eKind == MAGAZINE && s_p->nStays == 3)
		Bolt(h, bPressed, pMoves, n, nMost);
	else if (s_p->eKind == MAGAZINE)
	{
		if (nClip > 0 && !s_bPull && !s_bPulls)
			s_bClosed = false;
		bool  bLocked = s_p->nStays == 1 && (s_bPull || nClip <= 0) && All() > 0 && !s_bClosed;
		float fRest = bLocked ? s_p->fBack * 0.8f : 0.0f;
		LTVector vAt = Vec(s_p->vSlide) - LTVector(0.0f, 0.0f, 1.0f) * s_fSlide;
		if (h.bLeft && h.bGun)
		{
			if (!s_bPulls && AtSlide(h, vAt, 0.11f))
			{
				s_bAt = s_bAt || bPressed || !s_bSqueezed;
				if (bPressed)
				{
					s_vPulls = h.vLeft - vAt;
					s_bPulls = true;
					s_bPulled = false;
					s_bWasLocked = bLocked;
					s_fPullFrom = h.vLeft.z + s_fSlide;
					s_bBack = s_fSlide > s_p->fBack * 0.4f;		// (M-P8-28: it is there already)
					Heard(P8S_GRIP, -1, 0.5f, 0, true);
					P7Rumble_Hand(P8VR_Hand(s_h.nHand), 0.5f, 30);
				}
			}
			if (s_bPulls)
			{
				float f = s_fPullFrom - h.vLeft.z;
				s_fSlide = f < 0.0f ? 0.0f : f > s_p->fBack ? s_p->fBack : f;
				if (!s_bBack && s_fSlide > s_p->fBack * 0.4f)
				{
					s_bBack = true;
					Heard(P8S_BACK);
				}
				if (!s_bPulled && s_fSlide > s_p->fBack * 0.75f)
				{
					s_bPulled = true;
					Eject();
					P7Rumble_Hand(P8VR_Hand(s_h.nHand), 0.5f, 30);
				}
				Has(Vec(s_p->vSlide) - LTVector(0.0f, 0.0f, s_fSlide) + s_vPulls);
				if (!s_bSqueezed || (s_bPulled && s_fSlide < s_p->fBack * 0.3f))
				{
					s_bPulls = false;
					if (s_bPulled)
						Release();
				}
			}
		}
		else
			s_bPulls = false;
		if (!s_bPulls)
		{
			float fMove = h.fTime * 6.0f;
			if (s_bBack && fRest <= 0.0f)
				Heard(P8S_HOME, -1, 0.6f);			// (let go of before it was all the way back)
			s_bBack = false;
			s_fSlide += fRest > s_fSlide ? (float)__min(fMove, fRest - s_fSlide) : -(float)__min(fMove, s_fSlide - fRest);
		}
		if (s_fSlide > 0.001f)
		{
			Place p = Still();
			p.t.z = -s_fSlide;
			Add(pMoves, n, nMost, s_p->nSlide, p);
			if (s_bNew && s_p->nSlide == 60)			// (the Luger's front link and its block)
				Add(pMoves, n, nMost, 62, p);
		}
	}

	if (s_bAt && !bWasAt)
		P7Rumble_Hand(P8VR_Hand(s_h.nHand), 0.25f, 20);
	return n;
}

#endif // NOLF_NATIVE
