// P5Pace.h -- M-P5-27 (MODERN.md): an animation that runs faster than it was
// made to (ObjectDLL and ClientShellDLL, each for its own tracker).

#ifndef __P5_PACE_H__
#define __P5_PACE_H__

#ifdef NOLF_NATIVE

extern ILTModel* g_pModelLT;

// fPace times as fast, for this frame of fTime seconds; its end is not passed over
inline void P5Kick_Hurry(HOBJECT hObj, LTFLOAT fPace, LTFLOAT fTime)
{
	LTAnimTracker* pTracker = LTNULL;
	uint32         nLength = 0, nAt = 0;

	if (g_pModelLT->GetMainTracker(hObj, pTracker) != LT_OK || !pTracker || g_pModelLT->GetLooping(pTracker) == LT_YES ||
		g_pModelLT->GetCurAnimLength(pTracker, nLength) != LT_OK || g_pModelLT->GetCurAnimTime(pTracker, nAt) != LT_OK)
		return;

	uint32 nTo = nAt + (uint32)((fPace - 1.0f) * fTime * 1000.0f + 0.5f);
	if (nTo + 20 < nLength)
		g_pModelLT->SetCurAnimTime(pTracker, nTo);
}

#endif

#endif // __P5_PACE_H__
