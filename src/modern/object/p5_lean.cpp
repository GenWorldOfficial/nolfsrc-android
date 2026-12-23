// ----------------------------------------------------------------------- //
//
// MODULE  : p5_lean.cpp
//
// PURPOSE : Package P5 (MODERN.md), M-P5-20: see p5_lean.h.
//
// ----------------------------------------------------------------------- //

#include "stdafx.h"
#include "PlayerObj.h"
#include "CharacterHitBox.h"
#include "ServerUtilities.h"
#include "object/p5_lean.h"

#include <math.h>

// The hit box is this much larger than the body (CCharacter::SetDims).
static const LTFLOAT kfHitBoxScale = 1.2f;

static const LTVector* GetLean(HOBJECT hObj)
{
	if (!hObj || !IsPlayer(hObj)) return LTNULL;

	CPlayerObj* pPlayer = (CPlayerObj*)g_pLTServer->HandleToObject(hObj);
	if (!pPlayer || pPlayer->GetLean().MagSqr() < 1.0f) return LTNULL;

	return &pPlayer->GetLean();
}

LTBOOL P5Lean_IsLeaning(HOBJECT hObj)
{
	return GetLean(hObj) != LTNULL;
}

LTVector P5Lean_At(HOBJECT hObj, LTFLOAT fHeight)
{
	LTVector vAt(0.0f, 0.0f, 0.0f), vDims;
	const LTVector* pLean = GetLean(hObj);

	if (!pLean) return vAt;

	// nothing at the feet, all of it from the shoulders up
	g_pLTServer->GetObjectDims(hObj, &vDims);
	LTFLOAT f = (fHeight + vDims.y) / (vDims.y * 1.6f);
	if (f < 0.0f) f = 0.0f;
	if (f > 1.0f) f = 1.0f;

	return *pLean * f;
}

void P5Lean_SetHitBox(HOBJECT hObj, HOBJECT hHitBox, const LTVector& vLean)
{
	if (!hObj || !hHitBox) return;

	CCharacterHitBox* pBox = (CCharacterHitBox*)g_pLTServer->HandleToObject(hHitBox);
	if (!pBox) return;

	LTVector vDims, vOffset(vLean.x * 0.5f, 0.0f, vLean.z * 0.5f);

	g_pLTServer->GetObjectDims(hObj, &vDims);
	vDims *= kfHitBoxScale;
	vDims.x += (LTFLOAT)fabs(vOffset.x);
	vDims.z += (LTFLOAT)fabs(vOffset.z);

	g_pLTServer->SetObjectDims(hHitBox, &vDims);
	pBox->SetOffset(vOffset);
	pBox->Update();
}

LTBOOL P5Lean_IsHit(HOBJECT hObj, const LTVector& vPoint, const LTVector& vDir)
{
	LTVector vPos, vDims, vAt = vPoint;

	if (!GetLean(hObj)) return LTTRUE;

	g_pLTServer->GetObjectPos(hObj, &vPos);
	g_pLTServer->GetObjectDims(hObj, &vDims);
	vDims *= kfHitBoxScale;

	// along the shot, through the box
	for (int i = 0; i < 80; i++, vAt += vDir * 3.0f)
	{
		LTVector v = vAt - vPos;
		LTVector vBody = v - P5Lean_At(hObj, v.y);

		if (fabs(v.y) <= vDims.y && fabs(vBody.x) <= vDims.x && fabs(vBody.z) <= vDims.z)
			return LTTRUE;
	}

	return LTFALSE;
}

LTBOOL P5Lean_IsValid(const LTVector& vLean)
{
	// (a NaN fails too)
	return vLean.MagSqr() <= 60.0f * 60.0f;
}
