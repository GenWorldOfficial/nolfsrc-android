// ----------------------------------------------------------------------- //
//
// MODULE  : p5_debris.cpp
//
// PURPOSE : Package P5 (MODERN.md), M-P5-39: what bullets break off walls
//           and things.
//
//           By what is hit: stone gives chips and grey dust, plaster white,
//           wood splinters, glass shards, metal sparks, earth clods, cloth
//           fluff.  They fly off the wall, more back towards who fired, fall,
//           bounce, and lie for a while.  What is thrown up by the many shots
//           of one gun is not without end: the oldest goes first.
//
//           Everything is drawn in one canvas, the bullets that fly
//           (p5_shots.cpp) too.  DebrisAmount: how much, 0 the original's.
//
// ----------------------------------------------------------------------- //

#include "stdafx.h"
#include "cshell/p5_debris.h"

#ifdef NOLF_NATIVE

#include "GameClientShell.h"
#include "ClientSoundMgr.h"
#include "VarTrack.h"
#include "iltcustomdraw.h"
#include "cshell/p5_shots.h"

extern CGameClientShell* g_pGameClientShell;

namespace
{
	enum Shape { LUMP, SPLINTER, SHARD, FLAKE };

	struct Stuff
	{
		Shape       eShape;
		int         nChips;
		float       fSize;					// half of the largest
		float       aColor[2][3];			// of the chips, from .. to
		int         nPuffs;
		float       fPuff, fThick;			// how large a cloud, how dense
		float       aDust[3];
		int         nSparks;
		float       fBounce;
		const char* pSound;					// when they land
	};

	enum { STONE, PLASTER, WOOD, GLASS, METAL, WIRES, EARTH, SNOW, GRASS, CLOTH, FENCE, NUM_STUFF };

	const Stuff c_aStuff[NUM_STUFF] =
	{
		{ LUMP,    14, 1.7f, { { 120, 114, 104 }, { 178, 170, 156 } }, 9, 6.0f, 0.80f, { 186, 178, 164 }, 3, 0.35f, LTNULL },
		{ LUMP,    13, 1.5f, { { 196, 192, 182 }, { 236, 233, 226 } }, 11, 7.0f, 0.85f, { 230, 226, 216 }, 0, 0.25f, LTNULL },
		{ SPLINTER, 13, 3.20f, { { 128,  88,  48 }, { 206, 162, 104 } }, 5, 4.2f, 0.55f, { 172, 146, 112 }, 0, 0.35f, "SFX\\Debris\\Snd\\Woodchips\\gib_%d.wav" },
		{ SHARD,   15, 1.90f, { { 170, 200, 204 }, { 226, 244, 246 } }, 2, 2.6f, 0.20f, { 224, 234, 238 }, 0, 0.40f, "SFX\\Debris\\Snd\\SmallGlass\\gib_%d.wav" },
		{ FLAKE,    3, 0.70f, { {  96,  96, 100 }, { 164, 164, 168 } }, 2, 2.4f, 0.28f, { 150, 150, 156 }, 15, 0.50f, LTNULL },
		{ SHARD,    6, 1.10f, { {  44,  48,  50 }, { 126, 130, 124 } }, 4, 3.4f, 0.42f, {  92,  92,  96 }, 18, 0.40f, "SFX\\Debris\\Snd\\SmallMetal\\gib_%d.wav" },
		{ LUMP,   14, 1.5f, { {  76,  56,  36 }, { 134, 104,  70 } }, 8, 5.4f, 0.80f, { 140, 116,  86 }, 0, 0.10f, LTNULL },
		{ LUMP,   14, 1.3f, { { 214, 222, 232 }, { 250, 252, 255 } }, 9, 6.0f, 0.80f, { 238, 243, 250 }, 0, 0.05f, LTNULL },
		{ SPLINTER, 12, 2.2f, { {  58,  84,  30 }, { 122, 128,  62 } }, 5, 4.4f, 0.6f, { 128, 110,  80 }, 0, 0.05f, LTNULL },
		{ FLAKE,    9, 1.1f, { { 150, 144, 136 }, { 220, 214, 204 } }, 5, 3.8f, 0.55f, { 200, 194, 184 }, 0, 0.05f, LTNULL },
		{ FLAKE,    0, 0.50f, { { 110, 110, 114 }, { 160, 160, 164 } }, 0, 0.0f, 0.00f, { 150, 150, 156 }, 7, 0.50f, LTNULL }
	};

	int StuffOf(SurfaceType eType)			// (the numbers of SURFACE.txt)
	{
		switch ((int)eType)
		{
			case 0: case 10: case 11:			return STONE;
			case 31: case 90:					return PLASTER;
			case 30: case 32: case 100:			return WOOD;
			case 40: case 41:					return GLASS;
			case 20: case 21: case 101:			return METAL;
			case 9: case 23:					return FENCE;
			case 8:								return WIRES;
			case 70: case 72: case 74:			return EARTH;
			case 71:							return SNOW;
			case 73:							return GRASS;
			case 80: case 81:					return CLOTH;
			default:							return -1;
		}
	}

	struct Chip
	{
		LTVector vPos, vVel, vLong, vWide, vTurn, vColor;	// (vTurn: about what, radians a second)
		float    fHalf, fRatio, fSkew, fLeft, fLife, fBounce;
		int      nBounced;
		uint8    nStuff;
		bool     bLies;
	};
	struct Spark { LTVector vPos, vVel; float fLeft, fLife, fHalf; bool bBounced; };
	struct Puff  { LTVector vPos, vVel, vColor; float fLeft, fLife, fSize, fGrow, fAlpha, fTurn, fSpin; };
	struct Flash { LTVector vPos; float fLeft, fSize; };

	const int c_nChips = 400, c_nSparks = 220, c_nPuffs = 170, c_nFlashes = 8;
	const float c_fFlash = 0.05f;

	Chip      s_aChips[c_nChips];
	Spark     s_aSparks[c_nSparks];
	Puff      s_aPuffs[c_nPuffs];
	Flash     s_aFlashes[c_nFlashes];
	int       s_nChip, s_nSpark, s_nPuff, s_nFlash;
	float     s_fLately;					// how much was thrown up just now
	float     s_fQuiet;						// until the next is heard to land
	HLOCALOBJ s_hCanvas;
	VarTrack  s_vtAmount, s_vtLast;

	float Rnd(float a, float b) { return GetRandom(a, b); }
	LTVector RndVec(float f)
	{
		LTVector v(Rnd(-1.0f, 1.0f), Rnd(-1.0f, 1.0f), Rnd(-1.0f, 1.0f));
		float    m = v.Mag();
		return v * (m > 1.0f ? f / m * Rnd(0.6f, 1.0f) : f);
	}
	LTVector Unit(const LTVector& v, const LTVector& vElse)
	{
		float f = v.Mag();
		return f > 0.0001f ? v * (1.0f / f) : vElse;
	}
	LTVector Aside(const LTVector& v)		// square to it
	{
		LTVector a = v.y > 0.8f || v.y < -0.8f ? LTVector(1, 0, 0) : LTVector(0, 1, 0);
		return Unit(v.Cross(a), LTVector(0, 0, 1));
	}
	LTVector Turned(const LTVector& v, const LTVector& vAxis, float fSin, float fCos)
	{
		return v * fCos + vAxis.Cross(v) * fSin + vAxis * (vAxis.Dot(v) * (1.0f - fCos));
	}

	float Shade(const LTVector& vAt)
	{
		LTVector vPos = vAt, vColor(255, 255, 255);

		if (g_pLTClient->GetPointShade(&vPos, &vColor) != LT_OK)
			return 0.8f;
		// (what has just broken is paler than the wall it was part of)
		float f = (vColor.x + vColor.y + vColor.z) / (3.0f * 110.0f);
		return f < 0.0f ? 0.3f : f > 1.0f ? 1.0f : 0.3f + 0.7f * f;
	}

	bool Ray(const LTVector& vFrom, const LTVector& vTo, IntersectInfo* pInfo)
	{
		ClientIntersectQuery query;

		query.m_From  = vFrom;
		query.m_To    = vTo;
		query.m_Flags = IGNORE_NONSOLID | INTERSECT_HPOLY;
		return g_pLTClient->IntersectSegment(&query, pInfo) && IsMainWorld(pInfo->m_hObject);
	}

	void DrawAll(ILTCustomDraw* pDraw, HLOCALOBJ hObj, void* pUser);

	void Ready()
	{
		if (s_hCanvas)
			return;

		ObjectCreateStruct create;
		INIT_OBJECTCREATESTRUCT(create);
		create.m_ObjectType = OT_CANVAS;
		create.m_Flags = FLAG_VISIBLE | FLAG_FOGDISABLE;
		s_hCanvas = g_pLTClient->CreateObject(&create);
		if (s_hCanvas)
		{
			g_pLTClient->SetCanvasFn(s_hCanvas, DrawAll, LTNULL);
			g_pLTClient->SetCanvasRadius(s_hCanvas, 10000.0f);
		}
	}
}

// ----------------------------------------------------------------------- //
//
//	Drawing
//
// ----------------------------------------------------------------------- //

P5Drawing::P5Drawing(ILTCustomDraw* pDraw) : m_pDraw(pDraw)
{
	LTRotation rRot;
	HLOCALOBJ  hCamera = g_pGameClientShell->GetCamera();

	g_pLTClient->GetObjectPos(hCamera, &m_vEye);
	g_pLTClient->GetObjectRotation(hCamera, &rRot);
	g_pLTClient->GetRotationVectors(&rRot, &m_vUp, &m_vRight, &m_vForward);
	Texture(LTNULL);
}

void P5Drawing::State(int nSrc, int nDest, int nBlend, int nWrite)
{
	m_pDraw->SetState(LTRSTATE_ALPHABLENDENABLE, nBlend);
	m_pDraw->SetState(LTRSTATE_SRCBLEND, nSrc);
	m_pDraw->SetState(LTRSTATE_DESTBLEND, nDest);
	m_pDraw->SetState(LTRSTATE_ZREADENABLE, 1);
	m_pDraw->SetState(LTRSTATE_ZWRITEENABLE, nWrite);
}

void P5Drawing::Blend()	   { State(LTBLEND_SRCALPHA, LTBLEND_INVSRCALPHA, 1, 0); }
void P5Drawing::Additive() { State(LTBLEND_SRCALPHA, LTBLEND_ONE, 1, 0); }
void P5Drawing::Solid()	   { State(LTBLEND_SRCALPHA, LTBLEND_INVSRCALPHA, 1, 1); }

void P5Drawing::Texture(const char* pName)
{
	m_pDraw->SetState(LTRSTATE_COLOROP, pName ? LTOP_MODULATE : LTOP_SELECTDIFFUSE);
	m_pDraw->SetState(LTRSTATE_ALPHAOP, pName ? LTOP_MODULATE : LTOP_SELECTDIFFUSE);
	m_pDraw->SetTexture(pName);
}

namespace
{
	uint8 Byte(float f) { return (uint8)(f < 0.0f ? 0.0f : f > 255.0f ? 255.0f : f); }
	void Set(LTVertex& v, const LTVector& vAt, const LTVector& vColor, float fAlpha, float u = 0.0f, float w = 0.0f)
	{
		v.m_Vec = vAt;
		v.m_RHW = 1.0f;
		v.m_Color.Init(Byte(vColor.x), Byte(vColor.y), Byte(vColor.z), Byte(fAlpha * 255.0f));
		v.m_TU = u;
		v.m_TV = w;
	}
}

void P5Drawing::Tri(const LTVector& a, const LTVector& b, const LTVector& c, const LTVector& vColor, float fAlpha)
{
	LTVertex v[3];
	Set(v[0], a, vColor, fAlpha);
	Set(v[1], b, vColor, fAlpha);
	Set(v[2], c, vColor, fAlpha);
	m_pDraw->DrawPrimitive(v, 3, 0);
}

void P5Drawing::Streak(const LTVector& vTail, const LTVector& vHead, float fHalf, const LTVector& vColor, float fTail, float fAlpha, float fLeast)
{
	LTVector vAlong = vHead - vTail, vA = vTail - m_vEye, vB = vHead - m_vEye;
	LTVector vSide = Unit(vAlong.Cross(vB), m_vRight);
	float    fA = vA.Dot(m_vForward) * 0.0011f * fLeast, fB = vB.Dot(m_vForward) * 0.0011f * fLeast;
	LTVertex v[4];

	fA = fA > fHalf ? fA : fHalf;
	fB = fB > fHalf ? fB : fHalf;
	Set(v[0], vTail - vSide * fA, vColor, fTail);
	Set(v[1], vTail + vSide * fA, vColor, fTail);
	Set(v[2], vHead + vSide * fB, vColor, fAlpha);
	Set(v[3], vHead - vSide * fB, vColor, fAlpha);
	m_pDraw->DrawPrimitive(v, 4, 0);
}

void P5Drawing::Ring(const LTVector& vAt, const LTVector& vAxis, float fRadius, float fWide, const LTVector& vColor, float fAlpha)
{
	const int c_nSides = 14;
	LTVector  vA = Aside(vAxis), vB = vAxis.Cross(vA), vLast;

	if (fAlpha < 0.01f || (vAt - m_vEye).MagSqr() < 25.0f * 25.0f)
		return;
	for (int i = 0; i <= c_nSides; i++)
	{
		float    f = i * (MATH_CIRCLE / c_nSides);
		LTVector vOut = vA * (float)cos(f) + vB * (float)sin(f);
		if (i)
		{
			LTVertex v[4];
			Set(v[0], vAt + vLast * fRadius, vColor, fAlpha);
			Set(v[1], vAt + vLast * (fRadius + fWide), vColor, 0.0f);
			Set(v[2], vAt + vOut * (fRadius + fWide), vColor, 0.0f);
			Set(v[3], vAt + vOut * fRadius, vColor, fAlpha);
			m_pDraw->DrawPrimitive(v, 4, 0);
			Set(v[1], vAt + vLast * (fRadius - fWide), vColor, 0.0f);
			Set(v[2], vAt + vOut * (fRadius - fWide), vColor, 0.0f);
			m_pDraw->DrawPrimitive(v, 4, 0);
		}
		vLast = vOut;
	}
}

void P5Drawing::Slug(const LTVector& vTip, const LTVector& vDir, float fRadius, float fLong, const LTVector& vColor)
{
	const int c_nSides = 8;
	LTVector  vA = Aside(vDir), vB = vDir.Cross(vA), vLast;
	LTVector  vNeck = vTip - vDir * (fLong * 0.45f), vEnd = vTip - vDir * fLong;

	Solid();
	for (int i = 0; i <= c_nSides; i++)
	{
		float    f = i * (MATH_CIRCLE / c_nSides);
		LTVector vOut = vA * (float)cos(f) + vB * (float)sin(f);
		if (i)
		{
			LTVector vMid = (vOut + vLast) * 0.5f;
			float    fLit = 0.55f + 0.45f * vMid.y, fShine = vMid.Dot(m_vUp * 0.6f - m_vForward * 0.5f);
			LTVector vC = vColor * fLit + LTVector(90, 80, 60) * (fShine > 0.0f ? fShine * fShine : 0.0f);
			LTVertex v[4];

			Tri(vTip, vNeck + vLast * fRadius, vNeck + vOut * fRadius, vC * 1.1f, 1.0f);
			Set(v[0], vNeck + vLast * fRadius, vC, 1.0f);
			Set(v[1], vNeck + vOut * fRadius, vC, 1.0f);
			Set(v[2], vEnd + vOut * fRadius, vC, 1.0f);
			Set(v[3], vEnd + vLast * fRadius, vC, 1.0f);
			m_pDraw->DrawPrimitive(v, 4, 0);
			Tri(vEnd, vEnd + vOut * fRadius, vEnd + vLast * fRadius, vColor * 0.5f, 1.0f);
		}
		vLast = vOut;
	}
	Blend();
}

void P5Drawing::Puff(const LTVector& vAt, float fHalf, float fTurn, const LTVector& vColor, float fAlpha)
{
	LTVector vOff = vAt - m_vEye;
	float    fDeep = vOff.Dot(m_vForward);
	const int c_nSides = 11;
	LTVertex v[c_nSides + 2];

	// (one she stands in is not to be seen)
	fAlpha *= (fDeep - 12.0f) / 45.0f < 1.0f ? (fDeep - 12.0f) / 45.0f : 1.0f;
	if (fAlpha <= 0.004f)
		return;

	// M-P5-51: the sines of the corners are always the same, and those of this one's
	// turn are added to them
	static float s_aCos[3][c_nSides], s_aSin[3][c_nSides];
	if (s_aCos[0][0] != 1.0f)
		for (int n = 0; n < 3; n++)
			for (int i = 0; i < c_nSides; i++)
			{
				s_aCos[n][i] = (float)cos((n + 1) * i * (MATH_CIRCLE / c_nSides));
				s_aSin[n][i] = (float)sin((n + 1) * i * (MATH_CIRCLE / c_nSides));
			}
	const float fC1 = (float)cos(fTurn), fS1 = (float)sin(fTurn), fC3 = (float)cos(fTurn * 3.0f), fS3 = (float)sin(fTurn * 3.0f),
		fC5 = (float)cos(fTurn * 5.0f), fS5 = (float)sin(fTurn * 5.0f);
	LTVector aIn[c_nSides], aEdge[c_nSides];
	for (int i = 0; i < c_nSides; i++)
	{
		float    r = fHalf * (1.0f + 0.16f * (s_aSin[1][i] * fC3 + s_aCos[1][i] * fS3) + 0.12f * (s_aSin[2][i] * fC5 - s_aCos[2][i] * fS5));
		LTVector vOut = m_vRight * (s_aCos[0][i] * fC1 - s_aSin[0][i] * fS1) + m_vUp * (s_aSin[0][i] * fC1 + s_aCos[0][i] * fS1);
		aIn[i] = vAt + vOut * (r * 0.55f);
		aEdge[i] = vAt + vOut * r;
	}

	// thick in the middle, nothing at the edge, and not round; the inner part
	// thins slowly, the outer fast
	for (int nRing = 0; nRing < 2; nRing++)
	{
		LTVector vWas, vWasIn;
		if (!nRing)
			Set(v[0], vAt, vColor, fAlpha);
		for (int i = 0; i <= c_nSides; i++)
		{
			const LTVector& vIn = aIn[i % c_nSides];
			const LTVector& vEdge = aEdge[i % c_nSides];
			if (!nRing)
				Set(v[i + 1], vIn, vColor, fAlpha * 0.55f);
			else if (i)
			{
				Set(v[0], vWasIn, vColor, fAlpha * 0.55f);
				Set(v[1], vWas, vColor, 0.0f);
				Set(v[2], vEdge, vColor, 0.0f);
				Set(v[3], vIn, vColor, fAlpha * 0.55f);
				m_pDraw->DrawPrimitive(v, 4, 0);
			}
			vWas = vEdge;
			vWasIn = vIn;
		}
		if (!nRing)
			m_pDraw->DrawPrimitive(v, c_nSides + 2, 0);
	}
}

namespace
{
	void DrawChip(P5Drawing& d, const Chip& c)
	{
		Shape    eShape = c_aStuff[c.nStuff].eShape;
		float    fEnd = c.fLeft < 1.0f ? c.fLeft : 1.0f;	// (they shrink away)
		LTVector a = c.vLong * (c.fHalf * fEnd), b = c.vWide * (c.fHalf * c.fRatio * fEnd), n = c.vLong.Cross(c.vWide);
		LTVector p = c.vPos;
		float    fLit = 0.78f + 0.22f * n.y, fLow = 0.55f + 0.15f * n.y;

		if ((p - d.Eye()).MagSqr() < 14.0f * 14.0f)
			return;
		if (eShape == SPLINTER)
		{
			LTVector t = n * (c.fHalf * c.fRatio * 0.7f * fEnd);
			d.Tri(p + a, p - a * 0.8f + b, p - a - b, c.vColor * fLit, 1.0f);
			d.Tri(p + a, p - a + t, p - a * 0.7f - t, c.vColor * fLow, 1.0f);
		}
		else if (eShape == SHARD || eShape == FLAKE)
		{
			// glass has a glint now and then
			LTVector vEye = Unit(d.Eye() - p, n);
			float    fShine = n.Dot(Unit(vEye + LTVector(0.3f, 0.8f, 0.2f), n));
			bool     bGlass = c.nStuff == GLASS;
			fShine = fShine < 0.0f ? -fShine : fShine;
			LTVector vC = bGlass && fShine > 0.9f ? LTVector(255, 255, 255) : c.vColor * fLit;
			d.Tri(p + a, p - a * 0.5f + b, p - a * c.fSkew - b, vC, bGlass ? (fShine > 0.9f ? 0.95f : 0.75f) : 1.0f);
		}
		else
		{
			// four sides
			LTVector t = n * (c.fHalf * 0.7f * fEnd);
			LTVector p1 = p + a, p2 = p - a * 0.6f + b, p3 = p - a * c.fSkew - b, p4 = p + t;
			LTVector p5 = p - t * 0.5f;
			d.Tri(p1, p2, p4, c.vColor * 1.2f, 1.0f);
			d.Tri(p2, p3, p4, c.vColor * 1.0f, 1.0f);
			d.Tri(p3, p1, p4, c.vColor * 0.82f, 1.0f);
			d.Tri(p1, p2, p5, c.vColor * 0.7f, 1.0f);
			d.Tri(p2, p3, p5, c.vColor * 0.62f, 1.0f);
		}
	}

	void DrawAll(ILTCustomDraw* pDraw, HLOCALOBJ hObj, void* pUser)
	{
		P5Drawing d(pDraw);
		int       i;

		d.Blend();
		for (i = 0; i < c_nPuffs; i++)
		{
			const Puff& p = s_aPuffs[i];
			if (p.fLeft > 0.0f)
			{
				float f = p.fLeft / p.fLife, fNew = (p.fLife - p.fLeft) / 0.05f;
				d.Puff(p.vPos, p.fSize, p.fTurn, p.vColor, p.fAlpha * f * (2.0f - f) * (fNew < 1.0f ? 0.4f + 0.6f * fNew : 1.0f));
			}
		}

		// (after the dust: else it would hide them)
		d.Solid();
		for (i = 0; i < c_nChips; i++)
			if (s_aChips[i].fLeft > 0.0f)
				DrawChip(d, s_aChips[i]);

		d.Additive();
		for (i = 0; i < c_nSparks; i++)
		{
			const Spark& s = s_aSparks[i];
			if (s.fLeft > 0.0f)
			{
				float f = s.fLeft / s.fLife;
				d.Streak(s.vPos - s.vVel * 0.022f, s.vPos, s.fHalf, LTVector(255, 150 + 90 * f, 60 + 130 * f), 0.0f, f > 0.5f ? 1.0f : f * 2.0f);
			}
		}
		for (i = 0; i < c_nFlashes; i++)
			if (s_aFlashes[i].fLeft > 0.0f)
				d.Puff(s_aFlashes[i].vPos, s_aFlashes[i].fSize, 0.0f, LTVector(255, 214, 150), 0.8f * s_aFlashes[i].fLeft / c_fFlash);

		P5Shots_Draw(d);
	}
}

// ----------------------------------------------------------------------- //
//
//	What is thrown up, and how it moves
//
// ----------------------------------------------------------------------- //

void P5Debris_Init()
{
	s_vtAmount.Init(g_pLTClient, "DebrisAmount", LTNULL, 1.0f);
	s_vtLast.Init(g_pLTClient, "DebrisTime", LTNULL, 10.0f);
}

bool P5Debris_Knows(SurfaceType eSurface)
{
	return s_vtAmount.IsInitted() && s_vtAmount.GetFloat() > 0.0f && StuffOf(eSurface) >= 0;
}

bool P5Debris_Hit(SurfaceType eSurface, const LTVector& vAt, const LTVector& vNormal, const LTVector& vDir, float fDamage)
{
	int      nStuff = StuffOf(eSurface), i, n;
	float    fAmount = s_vtAmount.IsInitted() ? s_vtAmount.GetFloat() : 0.0f;
	LTVector vCam;

	if (nStuff < 0 || fAmount <= 0.0f)
		return false;

	const Stuff& t = c_aStuff[nStuff];
	fAmount = fAmount > 3.0f ? 3.0f : fAmount;
	g_pLTClient->GetObjectPos(g_pGameClientShell->GetCamera(), &vCam);
	vCam = vCam - vAt;

	// less of it far away, and of many at once
	float fFar = vCam.Mag();
	fAmount *= fFar < 600.0f ? 1.0f : fFar > 2400.0f ? 0.25f : 1.0f - 0.75f * (fFar - 600.0f) / 1800.0f;
	fAmount *= 1.0f / (1.0f + s_fLately * 0.12f);
	s_fLately += 1.0f;

	float fPower = fDamage / 40.0f;
	fPower = fPower < 0.75f ? 0.75f : fPower > 1.6f ? 1.6f : fPower;
	fAmount *= fPower;

	float    fLight = Shade(vAt + vNormal * 6.0f), fInto = vDir.Dot(vNormal);
	LTVector vBack = vDir - vNormal * (2.0f * fInto);		// as a ball would leave
	LTVector vFrom = vAt + vNormal * 1.2f;
	LTVector vOut = Unit(vNormal * 1.0f + vBack * 0.45f, vNormal);

	for (n = (int)(t.nChips * 1.5f * fAmount + Rnd(0.0f, 1.0f)), i = 0; i < n && i < 60; i++)
	{
		Chip& c = s_aChips[s_nChip];
		float f = Rnd(0.0f, 1.0f);

		s_nChip = (s_nChip + 1) % c_nChips;
		c.nStuff = (uint8)nStuff;
		c.vPos = vFrom + RndVec(1.0f);
		c.vVel = vOut * (Rnd(15.0f, 170.0f) * (0.7f + 0.3f * fPower)) + RndVec(120.0f) + LTVector(0, Rnd(10.0f, 130.0f), 0);
		if (c.vVel.Dot(vNormal) < 15.0f)
			c.vVel += vNormal * (15.0f - c.vVel.Dot(vNormal));
		c.vLong = Unit(RndVec(1.0f), LTVector(1, 0, 0));
		c.vWide = Aside(c.vLong);
		c.vTurn = RndVec(26.0f);
		// (many small ones and a few large)
		c.fHalf = t.fSize * 1.9f * (0.42f + 0.58f * f * f) * (1.0f + (fFar < 900.0f ? fFar : 900.0f) / 900.0f);	// (and larger far off, or nobody sees them)
		c.fRatio = t.eShape == SPLINTER ? Rnd(0.08f, 0.17f) : Rnd(0.45f, 0.85f);
		c.fSkew = Rnd(0.3f, 0.9f);
		f = Rnd(0.0f, 1.0f);
		c.vColor = LTVector(t.aColor[0][0] + (t.aColor[1][0] - t.aColor[0][0]) * f, t.aColor[0][1] + (t.aColor[1][1] - t.aColor[0][1]) * f,
			t.aColor[0][2] + (t.aColor[1][2] - t.aColor[0][2]) * f) * fLight;
		c.fLife = c.fLeft = (s_vtLast.GetFloat() > 0.5f ? s_vtLast.GetFloat() : 0.5f) * Rnd(0.6f, 1.2f);
		c.fBounce = t.fBounce;
		c.nBounced = 0;
		c.bLies = false;
	}

	for (n = (int)(t.nPuffs * (fAmount < 1.4f ? fAmount : 1.4f) + 0.5f), i = 0; i < n; i++)
	{
		Puff& p = s_aPuffs[s_nPuff];
		bool  bJet = i % 3 != 2;			// a jet from the hole, and what hangs there after it

		s_nPuff = (s_nPuff + 1) % c_nPuffs;
		p.vPos = vFrom + RndVec(1.0f);
		p.vVel = bJet ? vOut * Rnd(60.0f, 300.0f) + RndVec(34.0f) : vOut * Rnd(10.0f, 50.0f) + RndVec(22.0f);
		p.vColor = LTVector(t.aDust[0], t.aDust[1], t.aDust[2]) * (fLight * Rnd(1.0f, 1.25f));
		p.fLife = p.fLeft = bJet ? Rnd(0.35f, 0.8f) : Rnd(0.9f, 1.9f);
		p.fSize = t.fPuff * 1.5f * (bJet ? Rnd(0.35f, 0.6f) : Rnd(0.6f, 1.0f));
		p.fGrow = t.fPuff * 1.9f * (bJet ? Rnd(2.2f, 3.6f) : Rnd(1.0f, 1.8f));
		p.fAlpha = t.fThick * (bJet ? Rnd(0.7f, 1.0f) : Rnd(0.35f, 0.6f));
		p.fTurn = Rnd(0.0f, MATH_CIRCLE);
		p.fSpin = Rnd(-0.8f, 0.8f);
	}

	for (n = (int)(t.nSparks * fAmount * Rnd(0.6f, 1.2f) + 0.5f), i = 0; i < n && i < 40; i++)
	{
		Spark& s = s_aSparks[s_nSpark];

		// a grazing shot sends them on along the wall
		LTVector vWay = Unit(vBack * (1.3f + fInto) + vNormal * 0.6f, vNormal);
		s_nSpark = (s_nSpark + 1) % c_nSparks;
		s.vPos = vFrom;
		s.vVel = vWay * Rnd(120.0f, 620.0f) + RndVec(210.0f) + LTVector(0, 50, 0);
		if (s.vVel.Dot(vNormal) < 0.0f)
			s.vVel -= vNormal * (1.8f * s.vVel.Dot(vNormal));
		s.fLife = s.fLeft = Rnd(0.12f, 0.55f);
		s.fHalf = Rnd(0.14f, 0.3f);
		s.bBounced = false;
	}
	if (t.nSparks > 0)
	{
		s_aFlashes[s_nFlash].vPos = vFrom + vNormal * 1.5f;
		s_aFlashes[s_nFlash].fLeft = c_fFlash;
		s_aFlashes[s_nFlash].fSize = t.nSparks > 5 ? Rnd(5.0f, 8.0f) : Rnd(2.5f, 4.0f);
		s_nFlash = (s_nFlash + 1) % c_nFlashes;
	}
	return true;
}

void P5Debris_Update(float fTime)
{
	IntersectInfo info;
	LTVector      vPos, vU, vR, vF;
	LTRotation    rRot;
	int           i;

	s_fLately *= (float)exp(-3.0f * fTime);
	s_fQuiet -= fTime;

	for (i = 0; i < c_nChips; i++)
	{
		Chip& c = s_aChips[i];

		if (c.fLeft <= 0.0f)
			continue;
		c.fLeft -= fTime;
		if (c.bLies)
			continue;

		const Stuff& t = c_aStuff[c.nStuff];
		float fSpin = c.vTurn.Mag();
		if (fSpin > 0.01f)
		{
			LTVector vAxis = c.vTurn * (1.0f / fSpin);
			float    fSin = (float)sin(fSpin * fTime), fCos = (float)cos(fSpin * fTime);
			c.vLong = Unit(Turned(c.vLong, vAxis, fSin, fCos), LTVector(1, 0, 0));
			c.vWide = Turned(c.vWide, vAxis, fSin, fCos);
			c.vWide = Unit(c.vWide - c.vLong * c.vWide.Dot(c.vLong), Aside(c.vLong));
		}

		// (light ones are held up by the air)
		c.vVel.y -= 900.0f * fTime;
		if (t.eShape == FLAKE || t.eShape == SPLINTER)
			c.vVel *= (float)exp((t.fBounce < 0.2f ? -2.6f : -0.9f) * fTime);

		LTVector vTo = c.vPos + c.vVel * fTime;
		if (Ray(c.vPos, vTo, &info))
		{
			LTVector n = info.m_Plane.m_Normal;
			float    fInto = c.vVel.Dot(n);

			c.vPos = info.m_Point + n * 0.25f;
			c.vVel = (c.vVel - n * (fInto * (1.0f + t.fBounce))) * 0.55f + RndVec(12.0f);
			c.vTurn = RndVec(fInto < -90.0f ? 18.0f : 7.0f);
			if (c.nBounced++ == 0 && t.pSound && fInto < -110.0f && s_fQuiet <= 0.0f && c.fHalf > t.fSize * 1.2f)
			{
				char szName[64];
				sprintf(szName, t.pSound, GetRandom(1, 2));
				s_fQuiet = 0.22f;
				g_pClientSoundMgr->PlaySoundFromPos(c.vPos, szName, 420.0f, SOUNDPRIORITY_MISC_LOW, 0, 38);
			}
			if (n.y > 0.6f && (c.vVel.Mag() < 45.0f || c.nBounced > 3))
			{
				// flat on the ground
				c.bLies = true;
				c.vLong = Unit(c.vLong - n * c.vLong.Dot(n), Aside(n));
				c.vWide = n.Cross(c.vLong);
				if (c.vLong.Cross(c.vWide).Dot(n) < 0.0f)
					c.vWide = -c.vWide;
			}
		}
		else
			c.vPos = vTo;
		if (c.fLife - c.fLeft > 4.0f && !c.bLies)
			c.fLeft = 0.0f;		// (it never came down)
	}

	for (i = 0; i < c_nSparks; i++)
	{
		Spark& s = s_aSparks[i];

		if (s.fLeft <= 0.0f)
			continue;
		s.fLeft -= fTime;
		s.vVel.y -= 760.0f * fTime;
		LTVector vTo = s.vPos + s.vVel * fTime;
		if (!s.bBounced && Ray(s.vPos, vTo, &info))
		{
			LTVector n = info.m_Plane.m_Normal;
			s.vPos = info.m_Point + n * 0.3f;
			s.vVel = (s.vVel - n * (1.6f * s.vVel.Dot(n))) * 0.6f;
			s.bBounced = true;
		}
		else
			s.vPos = vTo;
	}

	float fKeep = (float)exp(-6.5f * fTime);
	for (i = 0; i < c_nPuffs; i++)
	{
		Puff& p = s_aPuffs[i];

		if (p.fLeft <= 0.0f)
			continue;
		p.fLeft -= fTime;
		p.vVel *= fKeep;
		p.vVel.y -= 10.0f * fTime;
		p.vPos += p.vVel * fTime;
		p.fSize += p.fGrow * fTime;
		p.fTurn += p.fSpin * fTime;
	}
	for (i = 0; i < c_nFlashes; i++)
		s_aFlashes[i].fLeft -= fTime;

	Ready();
	if (s_hCanvas)
	{
		g_pLTClient->GetObjectPos(g_pGameClientShell->GetCamera(), &vPos);
		g_pLTClient->GetObjectRotation(g_pGameClientShell->GetCamera(), &rRot);
		g_pLTClient->GetRotationVectors(&rRot, &vU, &vR, &vF);
		vPos = vPos + vF * 40.0f;		// (never out of sight, and before other glassy things)
		g_pLTClient->SetObjectPos(s_hCanvas, &vPos);
	}
}

void P5Debris_Reset()
{
	int i;

	if (s_hCanvas)
		g_pLTClient->DeleteObject(s_hCanvas);
	s_hCanvas = LTNULL;
	for (i = 0; i < c_nChips; i++)	 s_aChips[i].fLeft = 0.0f;
	for (i = 0; i < c_nSparks; i++)	 s_aSparks[i].fLeft = 0.0f;
	for (i = 0; i < c_nPuffs; i++)	 s_aPuffs[i].fLeft = 0.0f;
	for (i = 0; i < c_nFlashes; i++) s_aFlashes[i].fLeft = 0.0f;
	s_fLately = 0.0f;
}

#endif // NOLF_NATIVE
