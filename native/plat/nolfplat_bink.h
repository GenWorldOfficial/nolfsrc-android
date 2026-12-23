// nolfplat_bink.h -- the movie player (nolfplat_bink.cpp).
#ifndef NOLFPLAT_BINK_H
#define NOLFPLAT_BINK_H

bool  plat_HasBink();                   // this build has one
void* plat_Bink(const char* pProc);     // Binkw32.dll's function by that name, for the game to call
void  bink_Mix(float* pMix, int nFrames, int nRate);    // adds the movie's sound, stereo

#ifdef NOLF_BINK
void* plat_BinkOpen(const char* pName, unsigned int nFlags);
void  plat_BinkClose(void* pBink);
int   plat_BinkWait(void* pBink);
int   plat_BinkDoFrame(void* pBink);
void  plat_BinkNextFrame(void* pBink);
int   plat_BinkCopyToBuffer(void* pBink, void* pDest, int nPitch, unsigned int nHeight, unsigned int x, unsigned int y,
    unsigned int nFlags);
void  plat_BinkSetSoundTrack(unsigned int n);
int   plat_BinkSetSoundSystem(void* pOpen, void* pParam);
int   plat_BinkOpenSound(void* pParam);
int   plat_BinkIsSoftwareCursor(void* pSurface, void* hCursor);
int   plat_BinkCheckCursor(void* hWnd, int x, int y, int w, int h);
void  plat_BinkRestoreCursor(int bForce);
#endif

#endif
