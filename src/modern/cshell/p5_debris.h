// p5_debris.h -- M-P5-39 (MODERN.md): what bullets break off walls and
// things.  See p5_debris.cpp.  Native port only (NOLF_NATIVE).

#ifndef __P5_DEBRIS_H__
#define __P5_DEBRIS_H__

#ifdef NOLF_NATIVE

#include "SurfaceFunctions.h"

class ILTCustomDraw;

void P5Debris_Init();
bool P5Debris_Knows(SurfaceType eSurface);			// a plain bullet's marks on it are made here, not the original's
void P5Debris_Reset();								// a level ends or begins
void P5Debris_Update(float fTime);					// once a frame
bool P5Debris_Hit(SurfaceType eSurface, const LTVector& vAt, const LTVector& vNormal, const LTVector& vDir, float fDamage);	// a bullet; false: not what this knows

// Simple shapes in the world, all in one canvas.
class P5Drawing
{
	public:
		P5Drawing(ILTCustomDraw* pDraw);
		void Blend();								// over what is there
		void Additive();							// light
		void Solid();								// hides what is behind it
		void Texture(const char* pName);			// (LTNULL: none)
		void Tri(const LTVector& a, const LTVector& b, const LTVector& c, const LTVector& vColor, float fAlpha);
		void Streak(const LTVector& vTail, const LTVector& vHead, float fHalf, const LTVector& vColor, float fTail, float fAlpha, float fLeast = 1.0f);	// as wide as that to her, or a pixel (or so much of one)
		void Ring(const LTVector& vAt, const LTVector& vAxis, float fRadius, float fWide, const LTVector& vColor, float fAlpha);
		void Slug(const LTVector& vTip, const LTVector& vDir, float fRadius, float fLong, const LTVector& vColor);
		void Puff(const LTVector& vAt, float fHalf, float fTurn, const LTVector& vColor, float fAlpha);
		const LTVector& Eye() const { return m_vEye; }

	private:
		void State(int nSrc, int nDest, int nBlend, int nWrite);

		ILTCustomDraw* m_pDraw;
		LTVector       m_vEye, m_vRight, m_vUp, m_vForward;
};

#endif

#endif // __P5_DEBRIS_H__
