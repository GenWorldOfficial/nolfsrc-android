// ----------------------------------------------------------------------- //
//
// MODULE  : p6_botstance.cpp
//
// PURPOSE : Package P6 (MODERN.md), M-P6-19: how a bot holds himself.
//
//           What a person's client does for him (cshell/p5_stance.cpp,
//           p5_lean.cpp), with the same speeds and times: a slide goes feet
//           first the way he runs, a dive head first, and he lies where it
//           ends; lying he is as low as he looks.  He gets up where there
//           is room.  Whether he does any of it p6_botfight.cpp says.
//
//           Tactical games only, as for people; but anybody may crouch.
//
//           The native port only (NOLF_NATIVE).
//
// ----------------------------------------------------------------------- //

#include "stdafx.h"

#ifdef NOLF_NATIVE

#include "PlayerObj.h"
#include "CVarTrack.h"
#include "object/p6_tactical.h"
#include "object/p6_botmove.h"
#include "object/p6_botnav.h"
#include "object/p6_botstance.h"

namespace
{
	// (as p5_stance.cpp and p5_lean.cpp have them)
	const float c_fSlides  = 0.85f;
	const float c_fSkids   = 0.35f;
	const float c_fAtARun  = 190.0f;
	const float c_fLean    = 32.0f;
	const float c_fLeans   = 0.2f;			// seconds, all the way
	const float c_fCrawl   = 0.42f;

	const float c_fHalf    = 53.0f;			// of a person who stands
	const float c_fCrouch  = 31.5f;

	enum { c_nBots = 15 };

	struct Holds
	{
		int      nIs;
		float    fSince, fFast, fHeld, fHead, fLean;
		LTVector vWay, vWas;
		bool     bLanded;
	};

	Holds     s_a[c_nBots];
	CVarTrack s_Moves;

	float Flat(const LTVector& v) { return (float)sqrt(v.x * v.x + v.z * v.z); }

	void Be(Holds& b, int nIs)
	{
		b.nIs = nIs;
		b.fSince = b.fHeld = 0.0f;
		b.bLanded = false;
	}

	// Is there room to crouch, where he lies?
	bool Room(const LTVector& vPos)
	{
		float fFloor = vPos.y - c_fHalf;
		for (int i = 0; i < 5; i++)
		{
			LTVector v(vPos.x + (i == 1 ? 22.0f : i == 2 ? -22.0f : 0.0f), fFloor + 12.0f, vPos.z + (i == 3 ? 22.0f : i == 4 ? -22.0f : 0.0f));
			if (P6BotMove_Hits(v, LTVector(v.x, fFloor + 2.0f * c_fCrouch + 1.0f, v.z)))
				return false;
		}
		return true;
	}
}

void P6BotStance_Spawned(int nBot)
{
	memset((void*)&s_a[nBot], 0, sizeof(s_a[nBot]));
}

bool P6BotStance_May()
{
	if (!s_Moves.IsInitted())
		s_Moves.Init(g_pLTServer, "NetBotMoves", LTNULL, 1.0f);
	return P6Tac_On() && s_Moves.GetFloat() > 0.0f;
}

int P6BotStance_Is(int nBot) { return s_a[nBot].nIs; }
bool P6BotStance_New(int nBot) { return s_a[nBot].fSince < 0.1f; }

LTVector P6BotStance_Stood(CPlayerObj* pPlayer)
{
	LTVector vPos, vDims;
	g_pLTServer->GetObjectPos(pPlayer->m_hObject, &vPos);
	g_pLTServer->GetObjectDims(pPlayer->m_hObject, &vDims);
	vPos.y += c_fHalf - vDims.y;
	return vPos;
}

LTVector P6BotStance_Eyes(int nBot, CPlayerObj* pPlayer, float fYaw)
{
	const Holds& b = s_a[nBot];
	LTVector    v = P6BotStance_Stood(pPlayer), vDims;

	g_pLTServer->GetObjectDims(pPlayer->m_hObject, &vDims);
	v.y += (b.nIs == BOTIS_PRONE ? 17.0f : b.nIs != BOTIS_UP ? 25.0f : vDims.y < 45.0f ? 55.0f : 96.0f) - c_fHalf;
	if (b.fLean != 0.0f)
	{
		float f = b.fLean * c_fLean;
		v += LTVector((float)cos(fYaw) * f, -0.2f * (float)fabs(f), -(float)sin(fYaw) * f);
	}
	return v;
}

bool P6BotStance_Update(int nBot, CPlayerObj* pPlayer, const LTVector& vPos, bool bGround, bool bBusy, const BotWish& wish, float fYaw,
	float fTime, LTVector* pVel, BotPose* pPose)
{
	Holds& b = s_a[nBot];
	bool  bMay = P6BotStance_May(), bHas = false;
	float fWent = fTime > 0.0001f ? Flat(vPos - b.vWas) / fTime : 0.0f;

	memset(pPose, 0, sizeof(*pPose));
	b.vWas = vPos;
	b.fSince += fTime;

	if (b.nIs == BOTIS_UP && bMay && bGround && !bBusy)
	{
		float    fFast = Flat(*pVel);
		LTVector vEnd;
		if (wish.nTrick != BOTIS_UP && fFast > c_fAtARun)
		{
			LTVector vWay = *pVel * (1.0f / fFast);
			float    fLen = wish.nTrick == BOTIS_SLIDE ? 270.0f : 210.0f;
			vWay.y = 0.0f;
			// (a slide is the way he looks, more or less; and nobody throws himself off a roof)
			if ((wish.nTrick != BOTIS_SLIDE || vWay.x * (float)sin(fYaw) + vWay.z * (float)cos(fYaw) > 0.35f) &&
				P6BotMove_Walk(vPos, vWay, fLen, &vEnd) >= fLen - 1.0f && fabs(vEnd.y - vPos.y) < 60.0f)
			{
				Be(b, wish.nTrick);
				b.vWay = vWay;
				if (b.nIs == BOTIS_SLIDE)
				{
					b.fHead = (float)atan2(-vWay.x, -vWay.z);
					b.fFast = (fFast < 280.0f ? 280.0f : fFast) * 1.25f;
					b.fFast = b.fFast > 370.0f ? 370.0f : b.fFast;
				}
				else
				{
					b.fHead = (float)atan2(vWay.x, vWay.z);
					b.fFast = (fFast < 300.0f ? 300.0f : fFast) * 1.12f;
					b.fFast = b.fFast > 360.0f ? 360.0f : b.fFast;
					pPose->fJump = 0.55f;
				}
			}
		}
		else if (wish.bProne)
		{
			Be(b, BOTIS_PRONE);
			b.fHead = fYaw;
		}
	}
	else if (b.nIs == BOTIS_SLIDE || b.nIs == BOTIS_DIVE)
	{
		b.fHeld = fWent < b.fFast * 0.2f && b.fSince > 0.05f ? b.fHeld + fTime : 0.0f;
		if (b.nIs == BOTIS_SLIDE)
		{
			if (b.fSince >= c_fSlides || b.fHeld > 0.09f)
				Be(b, wish.bProne || !Room(vPos) ? BOTIS_PRONE : BOTIS_UP);
		}
		else if (!b.bLanded)
		{
			if (b.fSince > 0.12f && bGround)
			{
				b.bLanded = true;
				b.fSince = 0.0f;
			}
			else if (b.fHeld > 0.09f)
				b.fFast = 0.0f;				// (down along the wall)
		}
		else if (b.fSince >= c_fSkids || b.fHeld > 0.09f)
			Be(b, BOTIS_PRONE);
	}
	else if (b.nIs == BOTIS_PRONE && (!wish.bProne || !bMay) && (b.fSince > 0.5f || !bMay) && Room(vPos))
		Be(b, BOTIS_UP);

	if (b.nIs == BOTIS_SLIDE || b.nIs == BOTIS_DIVE)
	{
		float f = b.fSince / (b.nIs == BOTIS_SLIDE ? c_fSlides : c_fSkids), fFast = b.fFast;
		if (b.nIs == BOTIS_SLIDE)
			fFast *= 1.0f - 0.68f * f * f;
		else if (b.bLanded)
			fFast *= 0.62f * (1.0f - f);
		*pVel = b.vWay * fFast;
		bHas = true;
	}
	else if (b.nIs == BOTIS_PRONE)
	{
		// He lies still; or crawls out from where he cannot get up
		int n = !wish.bProne && b.fSince > 0.5f ? P6BotNav_Near(vPos, true) : -1;
		pVel->Init();
		if (n >= 0)
		{
			LTVector v = P6BotNav_Pos(n) - vPos;
			v.y = 0.0f;
			if (Flat(v) > 6.0f)
			{
				v.Norm(pPlayer->P6WalkSpeed() * c_fCrawl);
				*pVel = v;
				b.fHead = (float)atan2(v.x, v.z);
			}
		}
	}

	// Leaning: out as far as there is room, in the time it takes
	float fWant = bMay && b.nIs == BOTIS_UP && bGround && !bBusy ? (float)wish.nLean : 0.0f, fStep = fTime / c_fLeans;
	if (fWant != 0.0f)
	{
		LTVector vHead = vPos + LTVector(0.0f, wish.bDuck ? 2.0f : 38.0f, 0.0f);
		if (P6BotMove_Hits(vHead, vHead + LTVector((float)cos(fYaw), -0.2f, -(float)sin(fYaw)) * (fWant * (c_fLean + 12.0f))))
			fWant = 0.0f;
	}
	b.fLean = b.fLean < fWant ? (b.fLean + fStep < fWant ? b.fLean + fStep : fWant) : (b.fLean - fStep > fWant ? b.fLean - fStep : fWant);

	// (nobody runs crouched, or leaning)
	pPose->bDuck = b.nIs == BOTIS_UP && wish.bDuck && !bBusy;
	if (b.nIs == BOTIS_UP && (pPose->bDuck || b.fLean != 0.0f) && Flat(*pVel) > pPlayer->P6WalkSpeed())
	{
		pVel->y = 0.0f;
		pVel->Norm(pPlayer->P6WalkSpeed());
	}
	pPose->nIs = b.nIs;
	pPose->fLean = b.fLean;
	pPose->fHead = b.fHead;
	return bHas;
}

#endif // NOLF_NATIVE
