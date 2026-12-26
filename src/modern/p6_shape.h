// p6_shape.h -- M-P6-18 (MODERN.md): the shape of a player in a tactical
// game, as shots meet it.  The server has no more than the animation of one
// who lies or leans, which is another body than the one that is seen; so it,
// and the client of who shoots, take this one: a few rounded sticks, measured
// from the posed bodies.  Shared by both.  Native port only.

#ifndef __P6_SHAPE_H__
#define __P6_SHAPE_H__

#include <math.h>

enum P6Part { P6PART_HEAD, P6PART_CHEST, P6PART_HIPS, P6PART_LEGL, P6PART_LEGR, P6PART_ARMS, P6PART_COUNT };

struct P6Shape
{
	LTVector vPos;			// the middle of the object
	float    fYaw;
	float    fPitch;		// how he looks; down is more
	float    fLean;			// -1..1, to the right
	int      nStance;		// P5Stance
	bool     bDucks;
	float    fHead;			// lying: the way from his feet to his head
};

namespace P6ShapeImpl
{
	// right, up, forward, from the middle of the object
	struct Joints { float hips[3], neck[3], head[3], kneeL[3], footL[3], kneeR[3], footR[3], hand[3]; };

	inline const Joints& Of(const P6Shape& s)
	{
		static const Joints aAll[] =
		{
			{ { 0,  8,  -2 }, { 2, 30,  -6 }, { 3, 41,  0 }, { -10, -18,  6 }, { -14, -50,   3 }, {  6, -18,   2 }, {  6, -50,  -3 }, { 1, 30, 20 } },
			{ { 0, -6, -20 }, { 4, -2,   2 }, { 5,  7,  9 }, { -14, -10, -38 }, {  -9, -12, -67 }, { 14, -10, -39 }, {  8, -12, -68 }, { 3, -3, 28 } },
			{ { 0, -5,  -4 }, { 5, 16,  -8 }, { 7, 26, -1 }, {  -6,   2,  22 }, {  -6, -10,  50 }, { 22,   4,  11 }, { -2, -10,  11 }, { 6, 14, 20 } },
			{ { 0, -5, -20 }, { 3, -1,   3 }, { 4,  7, 10 }, {  -8,  -6, -38 }, {  -8,  -8, -67 }, {  8,  -6, -38 }, {  8,  -8, -67 }, { 3, -1, 28 } },
			{ {-4,-10, -17 }, {-1, 11, -11 }, { 0, 22, -4 }, { -17,  -4,   8 }, { -11, -30,  -6 }, { 15,  -9,   2 }, {  2, -30, -15 }, {-2, 10, 17 } }
		};
		return aAll[s.nStance >= 1 && s.nStance <= 3 ? s.nStance : s.bDucks ? 4 : 0];
	}

	// the nearest two points of a shot (vFrom, going vDir for fLen) and a
	// stick; how far along the shot, or -1 if they are more than fRadius apart
	inline float Meets(const LTVector& vFrom, const LTVector& vDir, float fLen, const LTVector& a, const LTVector& b, float fRadius)
	{
		LTVector u = b - a, w = vFrom - a;
		float uu = u.Dot(u), ud = u.Dot(vDir), wd = w.Dot(vDir), wu = w.Dot(u);
		float den = uu - ud * ud, t = den > 0.001f ? (wu - ud * wd) / den : 0.0f;		// along the stick
		t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
		float s = (a + u * t - vFrom).Dot(vDir);										// ..and the shot
		s = s < 0.0f ? 0.0f : s > fLen ? fLen : s;
		if (uu > 0.001f)
		{
			t = (vFrom + vDir * s - a).Dot(u) / uu;
			t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
		}
		float fOff = (vFrom + vDir * s - (a + u * t)).MagSqr();
		if (fOff > fRadius * fRadius)
			return -1.0f;
		s -= (float)sqrt(fRadius * fRadius - fOff);
		return s < 0.0f ? 0.0f : s;
	}
}

// How far a shot goes until it meets him, and where; or -1.  What it goes
// through that matters most is what it hits.  A blow is as thick as fMore.
inline float P6Shape_Meets(const P6Shape& s, const LTVector& vFrom, const LTVector& vDir, float fLen, float fMore, int* pPart)
{
	using namespace P6ShapeImpl;
	enum { HIPS, NECK, HEAD, KNEEL, FOOTL, KNEER, FOOTR, HAND, NUM };

	// (far from him: the cheap answer)
	float fTo = (s.vPos - vFrom).Dot(vDir);
	fTo = fTo < 0.0f ? 0.0f : fTo > fLen ? fLen : fTo;
	if ((vFrom + vDir * fTo - s.vPos).MagSqr() > 90.0f * 90.0f)
		return -1.0f;

	const float (*p)[3] = (const float (*)[3])&Of(s);
	// (a slide is feet first, whatever he looks at)
	float  fYaw = s.nStance == 2 ? s.fHead + 3.14159265f : s.fYaw;
	float  a[NUM][3], fSin = (float)sin(fYaw), fCos = (float)cos(fYaw);
	LTVector v[NUM];
	int    i;

	for (i = 0; i < NUM; i++)
	{
		a[i][0] = p[i][0]; a[i][1] = p[i][1]; a[i][2] = p[i][2];
	}
	// how he looks bends his back half as far, and his arms all the way
	{
		float fBack = s.nStance ? 0.0f : s.fPitch * 0.5f;
		float c = (float)cos(fBack), n = (float)sin(fBack);
		for (i = 0; i < NUM; i++)
			if (i == NECK || i == HEAD)
			{
				float y = p[i][1] - p[HIPS][1], z = p[i][2] - p[HIPS][2];
				a[i][1] = p[HIPS][1] + y * c - z * n;
				a[i][2] = p[HIPS][2] + z * c + y * n;
			}
		c = (float)cos(s.fPitch); n = (float)sin(s.fPitch);
		float y = p[HAND][1] - p[NECK][1], z = p[HAND][2] - p[NECK][2];
		a[HAND][1] = a[NECK][1] + y * c - z * n;
		a[HAND][2] = a[NECK][2] + z * c + y * n;
	}
	for (i = 0; i < NUM; i++)
	{
		float fLean = i == HIPS ? 11.0f : i == NECK || i == HAND ? 18.0f : i == HEAD ? 20.0f : i == KNEEL || i == KNEER ? 6.0f : 0.0f;
		float x = a[i][0] + (s.nStance ? 0.0f : fLean * s.fLean);
		v[i] = s.vPos + LTVector(x * fCos + a[i][2] * fSin, a[i][1], a[i][2] * fCos - x * fSin);
	}

	// who lies does so one way, and is turned over to what he looks at
	if (s.nStance == 1 || s.nStance == 3)
	{
		LTVector vHead((float)sin(s.fHead), 0, (float)cos(s.fHead)), vLooks(fSin, 0, fCos), vUp(0, 1, 0);
		float    fTo = vHead.Dot(vLooks), fBack = 0.5f - 0.5f * fTo;
		LTVector vChest = vLooks - vHead * fTo - vUp * fTo;
		LTVector vAcross(vHead.y * vChest.z - vHead.z * vChest.y, vHead.z * vChest.x - vHead.x * vChest.z, vHead.x * vChest.y - vHead.y * vChest.x);
		LTVector vHips = s.vPos - vHead * 20.0f - vUp * 5.0f;

		v[HIPS]  = vHips;
		v[NECK]  = s.vPos + vHead * 2.0f - vUp * (2.0f - 4.0f * fBack);
		v[HEAD]  = s.vPos + vHead * 8.0f + vUp * 8.0f;
		v[HAND]  = v[NECK] + (vLooks * (float)cos(s.fPitch) - vUp * (float)sin(s.fPitch)) * 26.0f;
		v[KNEEL] = vHips - vHead * 21.0f - vAcross * 7.0f + vChest * 3.0f;
		v[KNEER] = vHips - vHead * (21.0f - 5.0f * fBack) + vAcross * 7.0f + vChest * (3.0f + 9.0f * fBack);
		v[FOOTL] = vHips - vHead * 45.0f - vAcross * 6.0f;
		v[FOOTR] = vHips - vHead * (45.0f - 13.0f * fBack) + vAcross * 6.0f;
		for (i = 0; i < NUM; i++)
			if (v[i].y < s.vPos.y - 10.0f)
				v[i].y = s.vPos.y - 10.0f;
	}

	struct Stick { int a, b; float r; P6Part ePart; };
	static const Stick aSticks[] =
	{
		{ HEAD, HEAD,   8.0f, P6PART_HEAD },			// the first that is met counts
		{ HIPS, NECK,  10.5f, P6PART_CHEST },
		{ HIPS, KNEEL,  7.5f, P6PART_LEGL }, { KNEEL, FOOTL, 6.0f, P6PART_LEGL },
		{ HIPS, KNEER,  7.5f, P6PART_LEGR }, { KNEER, FOOTR, 6.0f, P6PART_LEGR },
		{ NECK, HAND,   5.0f, P6PART_ARMS }
	};
	for (i = 0; i < (int)(sizeof(aSticks) / sizeof(aSticks[0])); i++)
	{
		float f = Meets(vFrom, vDir, fLen, v[aSticks[i].a], v[aSticks[i].b], aSticks[i].r + fMore);
		if (f >= 0.0f)
		{
			if (pPart) *pPart = aSticks[i].ePart;
			return f;
		}
	}
	return -1.0f;
}

#endif // __P6_SHAPE_H__
