// ----------------------------------------------------------------------- //
//
// MODULE  : p5_blood.cpp
//
// PURPOSE : Package P5 (MODERN.md), M-P5-24: blood.
//
//           A bullet that hits someone leaves a red mist in the air, most
//           of it behind him, and drops that fly on, fall and stain the
//           floor.  The wounds of a ragdoll (p5_ragdoll.cpp) spurt, drip and
//           soak the cloth, and a pool spreads under him.
//
//           Everything in the air is two particle systems, one for mist and
//           one for drops, whose particles are moved here; they stay before
//           the camera, so that the engine never takes them for out of
//           sight.  Stains are the game's own blood sprites.  All of it is
//           in the light of the place it is in.
//
//           "Gore" off means none, BloodAmount how much (0: only the
//           retail game's), and the mpexorbitantamounts cheat doubles it.
//
// ----------------------------------------------------------------------- //

#include "stdafx.h"
#include "cshell/p5_blood.h"

#ifdef NOLF_NATIVE

#include "GameClientShell.h"
#include "InterfaceMgr.h"
#include "SurfaceFunctions.h"
#include "VarTrack.h"

extern CGameClientShell* g_pGameClientShell;

namespace
{
	const int c_nMist = 480, c_nDrops = 480, c_nPatches = 48, c_nStains = 128;

	struct Bit
	{
		LTVector vPos, vVel, vColor;
		float    fLeft, fLife, fSize, fGrow, fAlpha;
	};

	// Particles of one kind.
	struct Cloud
	{
		HLOCALOBJ    hObj;
		LTParticle** ppParts;
		Bit*         pBits;
		int          nBits, nNext, nSeen;
	};

	struct Stain
	{
		HLOCALOBJ hObj;
		float     fWait, fAge, fGrow, fFrom, fTo, fLife;
	};

	Bit         s_aMist[c_nMist + c_nPatches], s_aDrops[c_nDrops];
	LTParticle* s_apMist[c_nMist + c_nPatches];
	LTParticle* s_apDrops[c_nDrops];
	Cloud       s_Mist  = { LTNULL, s_apMist, s_aMist, c_nMist, 0, 0 };
	Cloud       s_Drops = { LTNULL, s_apDrops, s_aDrops, c_nDrops, 0, 0 };
	Stain       s_aStains[c_nStains];
	int         s_nStain, s_nPatch;
	float       s_fSinceBody = 10.0f;			// since a ragdoll was hit
	VarTrack    s_vtAmount;

	float Rnd(float a, float b) { return GetRandom(a, b); }
	LTVector RndVec(float f) { return LTVector(Rnd(-f, f), Rnd(-f, f), Rnd(-f, f)); }

	// How bright blood is there, 0..1: it has no light of its own.
	float Shade(const LTVector& vAt)
	{
		LTVector vPos = vAt, vColor(255, 255, 255);

		if (g_pLTClient->GetPointShade(&vPos, &vColor) != LT_OK)
			return 0.7f;

		float f = (vColor.x + vColor.y + vColor.z) / (3.0f * 160.0f);
		return f < 0.0f ? 0.3f : f > 1.0f ? 1.0f : 0.3f + 0.7f * f;
	}

	bool Ray(const LTVector& vFrom, const LTVector& vTo, IntersectInfo* pInfo)
	{
		ClientIntersectQuery query;

		query.m_From  = vFrom;
		query.m_To    = vTo;
		query.m_Flags = IGNORE_NONSOLID | INTERSECT_HPOLY;
		if (!g_pLTClient->IntersectSegment(&query, pInfo) || !IsMainWorld(pInfo->m_hObject))
			return false;

		SurfaceType eType = GetSurfaceType(*pInfo);
		return eType != ST_SKY && eType != ST_INVISIBLE;
	}

	Bit& Add(Cloud& c, const LTVector& vPos, const LTVector& vVel, float fLife, float fSize, float fGrow, float fAlpha,
			 const LTVector& vColor)
	{
		Bit& b = c.pBits[c.nNext];
		c.nNext = (c.nNext + 1) % c.nBits;
		b.vPos = vPos; b.vVel = vVel; b.vColor = vColor;
		b.fLeft = b.fLife = fLife; b.fSize = fSize; b.fGrow = fGrow; b.fAlpha = fAlpha;
		return b;
	}

	void Mist(const LTVector& vPos, const LTVector& vVel, float fLife, float fSize, float fAlpha, float fLight)
	{
		Add(s_Mist, vPos, vVel, fLife, fSize, fSize * 2.2f, fAlpha, LTVector(Rnd(150, 205), Rnd(6, 16), Rnd(6, 14)) * fLight);
	}

	void Drop(const LTVector& vPos, const LTVector& vVel, float fSize, float fLight)
	{
		Add(s_Drops, vPos, vVel, Rnd(0.5f, 1.1f), fSize, 0.0f, 1.0f, LTVector(Rnd(120, 170), 4, 4) * fLight);
	}

	void Leave(Stain& s)
	{
		if (s.hObj)
			g_pLTClient->DeleteObject(s.hObj);
		s.hObj = LTNULL;
	}

	void MakeStain(const IntersectInfo& info, float fFrom, float fTo, float fGrow, float fWait, float fLife)
	{
		static const char* const s_aFiles[4] = { "Sfx\\Test\\Spr\\BloodL1.spr", "Sfx\\Test\\Spr\\BloodL2.spr",
												 "Sfx\\Test\\Spr\\BloodL3.spr", "Sfx\\Test\\Spr\\BloodL4.spr" };
		LTVector           vNormal = info.m_Plane.m_Normal;
		ObjectCreateStruct create;
		Stain&             s = s_aStains[s_nStain];

		s_nStain = (s_nStain + 1) % c_nStains;
		Leave(s);

		INIT_OBJECTCREATESTRUCT(create);
		create.m_ObjectType = OT_SPRITE;
		create.m_Flags = FLAG_ROTATEABLESPRITE | FLAG_NOLIGHT | FLAG_FOGDISABLE;
		create.m_Pos = info.m_Point + vNormal * Rnd(0.5f, 1.5f);
		SAFE_STRCPY(create.m_Filename, s_aFiles[GetRandom(0, 3)]);
		g_pLTClient->AlignRotation(&create.m_Rotation, &vNormal, LTNULL);
		g_pLTClient->RotateAroundAxis(&create.m_Rotation, &vNormal, Rnd(0.0f, MATH_CIRCLE));

		s.hObj = g_pLTClient->CreateObject(&create);
		if (!s.hObj)
			return;

		uint32 dwFlags = 0;
		g_pLTClient->Common()->GetObjectFlags(s.hObj, OFT_Flags2, dwFlags);
		g_pLTClient->Common()->SetObjectFlags(s.hObj, OFT_Flags2, dwFlags | FLAG2_MULTIPLY);

		s.fFrom = fFrom; s.fTo = fTo; s.fGrow = fGrow; s.fWait = fWait; s.fLife = fLife;
		s.fAge = 0.0f;
	}

	// Where a drop that leaves vAt at vVel comes down.
	void Land(const LTVector& vAt, const LTVector& vVel, float fSize)
	{
		const float   c_fStep = 0.12f;
		LTVector      v = vAt, vNow = vVel;
		IntersectInfo info;

		for (int i = 0; i < 7; i++)
		{
			LTVector vTo = v + vNow * c_fStep;
			if (Ray(v, vTo, &info))
			{
				MakeStain(info, fSize, fSize, 0.0f, i * c_fStep, Rnd(20.0f, 40.0f));
				return;
			}
			v = vTo;
			vNow.y -= 800.0f * c_fStep;
		}
	}

	bool Ready(Cloud& c, char* pTexture, int nAll)
	{
		if (c.hObj)
			return true;

		ObjectCreateStruct create;
		INIT_OBJECTCREATESTRUCT(create);
		create.m_ObjectType = OT_PARTICLESYSTEM;
		create.m_Flags = 0;
		create.m_Rotation.Init();
		c.hObj = g_pLTClient->CreateObject(&create);
		if (!c.hObj)
			return false;

		g_pLTClient->SetupParticleSystem(c.hObj, pTexture, 0.0f, PS_NEVERDIE | PS_DUMB, 4000.0f);

		LTVector    vNone(0, 0, 0);
		LTParticle *pPart, *pTail;
		int         i = 0;

		g_pLTClient->AddParticles(c.hObj, nAll, &vNone, &vNone, &vNone, &vNone, &vNone, &vNone, 1000.0f, 1000.0f);
		if (g_pLTClient->GetParticles(c.hObj, &pPart, &pTail))
			for (; pPart && pPart != pTail && i < nAll; pPart = pPart->m_pNext)
				c.ppParts[i++] = pPart;
		c.nSeen = i;
		return i > 0;
	}

	void Move(Cloud& c, int nAll, const LTVector& vCenter, float fTime, float fFall, float fDrag)
	{
		bool  bAny = false;
		float fKeep = (float)exp(-fDrag * fTime);

		for (int i = 0; i < nAll; i++)
		{
			Bit& b = c.pBits[i];

			if (b.fLeft > 0.0f)
			{
				bAny = true;
				if (i < c.nBits)
				{
					b.vVel = b.vVel * fKeep;
					b.vVel.y -= fFall * fTime;
					b.vPos = b.vPos + b.vVel * fTime;
					b.fSize += b.fGrow * fTime;
				}
				b.fLeft -= fTime;
			}

			if (!c.hObj || i >= c.nSeen)
				continue;

			LTParticle* p = c.ppParts[i];
			if (b.fLeft > 0.0f)
			{
				LTVector vPos = b.vPos - vCenter;
				float    f = b.fLeft / b.fLife * 1.5f;

				g_pLTClient->SetParticlePos(c.hObj, p, &vPos);
				p->m_Size = b.fSize;
				p->m_Color = b.vColor;
				p->m_Alpha = b.fAlpha * (f < 1.0f ? f : 1.0f);
			}
			else if (p->m_Size != 0.0f)
			{
				LTVector vNone(0, 0, 0);

				g_pLTClient->SetParticlePos(c.hObj, p, &vNone);
				p->m_Size = p->m_Alpha = 0.0f;
			}
		}

		if (c.hObj)
		{
			LTVector vPos = vCenter;

			g_pLTClient->SetObjectPos(c.hObj, &vPos);
			g_pLTClient->SetObjectFlags(c.hObj, bAny ? FLAG_VISIBLE : 0);
		}
	}
}

void P5Blood_Init()
{
	s_vtAmount.Init(g_pLTClient, "BloodAmount", LTNULL, 1.0f);
}

float P5Blood_Amount()
{
	CGameSettings* pSettings = g_pInterfaceMgr ? g_pInterfaceMgr->GetSettings() : LTNULL;

	if (!pSettings || !pSettings->Gore() || !s_vtAmount.IsInitted())
		return 0.0f;

	float f = s_vtAmount.GetFloat();
	f = f < 0.0f ? 0.0f : f > 4.0f ? 4.0f : f;
	return GetConsoleInt("BigBlood", 0) ? f * 2.0f : f;
}

void P5Blood_Hit(const LTVector& vAt, const LTVector& vDir, bool bBody)
{
	float    fAmount = P5Blood_Amount();
	LTVector vCam;
	int      i, n;

	// (a shot into a ragdoll is seen here before the server tells of it, and
	// there where the server has the body)
	if (bBody)
		s_fSinceBody = 0.0f;
	else if (s_fSinceBody < 0.2f)
		return;
	if (fAmount <= 0.0f)
		return;

	g_pLTClient->GetObjectPos(g_pGameClientShell->GetCamera(), &vCam);
	vCam = vCam - vAt;
	if (vCam.Mag() < 45.0f)
		return;				// (the player's own: not in his eyes)

	float    fLight = Shade(vAt);
	LTVector vOut = vAt + vDir * 10.0f;

	// behind him a cloud, before him a puff
	for (n = (int)(18 * fAmount + 0.5f), i = 0; i < n; i++)
		Mist(vOut + RndVec(3.0f), vDir * Rnd(20.0f, 380.0f) + RndVec(80.0f) + LTVector(0, 20, 0), Rnd(0.4f, 1.4f), Rnd(1.6f, 4.4f),
			 Rnd(0.5f, 0.95f), fLight);
	for (n = (int)(8 * fAmount + 0.5f), i = 0; i < n; i++)
		Mist(vAt - vDir * 3.0f + RndVec(1.5f), vDir * Rnd(-190.0f, -20.0f) + RndVec(60.0f), Rnd(0.3f, 0.8f), Rnd(1.0f, 2.8f),
			 Rnd(0.6f, 1.0f), fLight);

	for (n = (int)(16 * fAmount + 0.5f), i = 0; i < n; i++)
	{
		LTVector vVel = vDir * Rnd(60.0f, 420.0f) + RndVec(85.0f) + LTVector(0, 70, 0);
		Drop(i % 4 ? vOut : vAt, i % 4 ? vVel : vVel * -0.35f, Rnd(0.25f, 0.8f), fLight);
		if (i % 6 == 0)
			Land(vOut, vVel, Rnd(0.05f, 0.13f));
	}
}

void P5Blood_Spurt(const LTVector& vAt, const LTVector& vOut, float fHow)
{
	float fLight = Shade(vAt);
	int   n = (int)(4 * fHow * P5Blood_Amount() + Rnd(0.0f, 1.0f));

	for (int i = 0; i < n; i++)
		Drop(vAt + RndVec(0.5f), vOut * (Rnd(60.0f, 130.0f) * (0.4f + 0.6f * fHow)) + RndVec(14.0f) + LTVector(0, 40, 0),
			 Rnd(0.25f, 0.65f), fLight);
	if (n)
		Mist(vAt + vOut * 2.0f, vOut * Rnd(30.0f, 70.0f) + RndVec(10.0f), Rnd(0.3f, 0.6f), Rnd(0.8f, 1.6f), 0.7f * fHow, fLight);
}

void P5Blood_Drip(const LTVector& vFrom)
{
	if (P5Blood_Amount() > 0.0f)
		Land(vFrom, RndVec(25.0f), Rnd(0.03f, 0.08f));
}

void P5Blood_Pool(const LTVector& vOver)
{
	float         fAmount = P5Blood_Amount();
	IntersectInfo info, edge;

	if (fAmount <= 0.0f || !Ray(vOver + LTVector(0, 6, 0), vOver - LTVector(0, 40, 0), &info) || info.m_Plane.m_Normal.y < 0.7f)
		return;

	float fSize = (fAmount < 1.0f ? 0.6f + 0.4f * fAmount : fAmount > 2.0f ? 1.4f : 0.6f + 0.4f * fAmount) * 0.55f;
	for (int i = 0; i < 3; i++)
	{
		// several, a little apart, are no circle; and none over an edge
		LTVector v = vOver + LTVector(Rnd(-9.0f, 9.0f), 0, Rnd(-9.0f, 9.0f)) * (i ? 1.0f : 0.0f);
		float    f = fSize * Rnd(0.6f, 1.0f);
		int      k;

		if (!Ray(v + LTVector(0, 6, 0), v - LTVector(0, 40, 0), &edge) || edge.m_Plane.m_Normal.y < 0.7f)
			continue;
		for (k = 0; k < 4; k++)
		{
			IntersectInfo side;
			LTVector      vSide = edge.m_Point + LTVector(k == 0 ? 1.0f : k == 1 ? -1.0f : 0.0f, 0, k == 2 ? 1.0f : k == 3 ? -1.0f : 0.0f) * (f * 32.0f);
			if (!Ray(vSide + LTVector(0, 6, 0), vSide - LTVector(0, 8, 0), &side))
				f *= 0.6f;
		}
		MakeStain(edge, f * 0.12f, f, Rnd(6.0f, 11.0f), i * 0.4f, 90.0f);
	}
}

int P5Blood_NewPatch()
{
	s_nPatch = (s_nPatch + 1) % c_nPatches;
	return s_nPatch;
}

void P5Blood_Patch(int nPatch, const LTVector& vAt, float fSize)
{
	Bit& b = s_aMist[c_nMist + nPatch];

	b.vPos = vAt;
	b.vColor = LTVector(95, 4, 4) * Shade(vAt);
	b.fSize = fSize;
	b.fAlpha = 0.95f;
	b.fLeft = b.fLife = 0.2f;
}

void P5Blood_Update(float fTime)
{
	int i;

	s_fSinceBody += fTime;

	bool bAir = false;
	for (i = 0; i < c_nMist + c_nPatches && !bAir; i++)  bAir = s_aMist[i].fLeft > 0.0f;
	for (i = 0; i < c_nDrops && !bAir; i++)				 bAir = s_aDrops[i].fLeft > 0.0f;

	if (bAir)
	{
		Ready(s_Mist, "SFX\\Smoke\\SprTex\\Smoke2_10.dtx", c_nMist + c_nPatches);
		Ready(s_Drops, "SFX\\Smoke\\SprTex\\Smk02.dtx", c_nDrops);
	}

	if (s_Mist.hObj || s_Drops.hObj)
	{
		LTVector   vPos, vR, vU, vF;
		LTRotation rRot;

		g_pLTClient->GetObjectPos(g_pGameClientShell->GetCamera(), &vPos);
		g_pLTClient->GetObjectRotation(g_pGameClientShell->GetCamera(), &rRot);
		g_pLTClient->GetRotationVectors(&rRot, &vU, &vR, &vF);
		vPos = vPos + vF * 40.0f;
		Move(s_Mist, c_nMist + c_nPatches, vPos, fTime, 22.0f, 5.0f);
		Move(s_Drops, c_nDrops, vPos, fTime, 800.0f, 0.4f);
	}

	for (i = 0; i < c_nStains; i++)
	{
		Stain& s = s_aStains[i];

		if (!s.hObj)
			continue;

		s.fAge += fTime;
		float fAge = s.fAge - s.fWait;
		if (fAge < 0.0f)
			continue;
		if (fAge > s.fLife)
		{
			Leave(s);
			continue;
		}

		// it spreads fast, then slowly
		float    f = s.fGrow > 0.0f && fAge < s.fGrow ? 1.0f - fAge / s.fGrow : 0.0f;
		float    fScale = s.fTo + (s.fFrom - s.fTo) * f * f;
		float    fFade = (s.fLife - fAge) / 5.0f;
		LTVector vScale(fScale, fScale, 1.0f);

		g_pLTClient->SetObjectScale(s.hObj, &vScale);
		g_pLTClient->SetObjectColor(s.hObj, 1.0f, 1.0f, 1.0f, fFade < 1.0f ? fFade : 1.0f);
		g_pLTClient->SetObjectFlags(s.hObj, FLAG_VISIBLE | FLAG_ROTATEABLESPRITE | FLAG_NOLIGHT | FLAG_FOGDISABLE);
	}
}

void P5Blood_Reset()
{
	int i;

	for (i = 0; i < c_nStains; i++)
		Leave(s_aStains[i]);
	if (s_Mist.hObj)  g_pLTClient->DeleteObject(s_Mist.hObj);
	if (s_Drops.hObj) g_pLTClient->DeleteObject(s_Drops.hObj);
	s_Mist.hObj = s_Drops.hObj = LTNULL;
	for (i = 0; i < c_nMist + c_nPatches; i++) s_aMist[i].fLeft = 0.0f;
	for (i = 0; i < c_nDrops; i++)			   s_aDrops[i].fLeft = 0.0f;
}

#endif // NOLF_NATIVE
