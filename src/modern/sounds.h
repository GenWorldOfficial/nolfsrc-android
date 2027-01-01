// sounds.h -- M-P8-28 (MODERN.md): a piece of a recording.  Asked for by
// cshell/p8_sounds.cpp, played by native/plat/nolfplat_miles.cpp.  The native
// port only.

#ifndef __SOUNDS_H__
#define __SOUNDS_H__

struct SoundPiece
{
	int   nFrom, nTo;		// of the recording, milliseconds; nTo 0: to its end
	int   nWait;			// so long after now
	float fLoud;			// 1: as it was recorded
	float fPitch;			// 1: as fast
	float fSide;			// -1 on the left, 1 on the right
};

// pWave: the whole .wav as it is in the game's data; it is not kept
extern "C" int plat_SoundPiece(const void* pWave, int nBytes, const SoundPiece* pPiece);

// M-P6-23: the .wav the Cassette Runner comes with, or 0: this program has none
extern "C" const void* plat_RunnerSound(int* pBytes);

#endif
