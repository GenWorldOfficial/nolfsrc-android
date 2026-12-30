// sdl_platform.cpp -- mrplatform.h for the native desktop build: the window
// is the platform layer's SDL window (native/plat), and gles_device.cpp
// draws on it through SDL's OpenGL ES context (NOLF_SDL).
//
// As on Android, the engine's mode is the size drawn at, scaled onto the
// window keeping its proportions; full screen is the desktop's own
// resolution (SDL's "desktop" full screen), so nothing switches the
// display. "windowed 1" in autoexec.cfg gives a window the mode's size.

#include "../mrplatform.h"

#include <SDL.h>

// the platform layer's (native/plat/nolfplat_window.cpp)
SDL_Window* plat_SDLWindow();
extern "C" void plat_SetDrawSize(int w, int h);

// The sizes there are to choose from (the launcher's too)
int plat_ModeList(uint32_t (*modes)[2], int nMax)
{
    uint32_t nW = 1920, nH = 1080;
    SDL_DisplayMode dm;
    if (SDL_GetDesktopDisplayMode(0, &dm) == 0 && dm.w > 0 && dm.h > 0)
    {
        nW = (uint32_t)dm.w;
        nH = (uint32_t)dm.h;
    }
    int nModes = 0;
    static const uint32_t s_Classic[][2] = {
        { 640, 480 }, { 800, 600 }, { 1024, 768 }, { 1280, 960 }, { 1280, 720 }, { 1600, 900 }, { 1920, 1080 },
    };
    static const uint32_t s_Fractions[][2] = { { 1, 2 }, { 2, 3 }, { 3, 4 }, { 1, 1 } };
    for (const auto& m : s_Classic)
        if (m[0] <= nW && m[1] <= nH && nModes < nMax)
        {
            modes[nModes][0] = m[0];
            modes[nModes][1] = m[1];
            nModes++;
        }
    for (const auto& f : s_Fractions)
    {
        uint32_t w = (nW * f[0] / f[1]) & ~1u, h = (nH * f[0] / f[1]) & ~1u;
        if (w < 640 || h < 480)
            continue;
        bool bDup = false;
        for (int i = 0; i < nModes; i++)
            bDup |= modes[i][0] == w && modes[i][1] == h;
        if (!bDup && nModes < nMax)
        {
            modes[nModes][0] = w;
            modes[nModes][1] = h;
            nModes++;
        }
    }
    return nModes;
}

void plat_EnumModes(PlatModeFn fn, void* pUser)
{
    uint32_t modes[24][2];
    int nModes = plat_ModeList(modes, 24);
    for (int i = 0; i < nModes; i++)
    {
        NOLF_CALL(fn, modes[i][0], modes[i][1], 16, pUser);
        NOLF_CALL(fn, modes[i][0], modes[i][1], 32, pUser);
    }
}

void plat_OpenWindow(void* hWnd, uint32_t nWidth, uint32_t nHeight, bool* pbWindowed)
{
    (void)hWnd;
    plat_SetDrawSize((int)nWidth, (int)nHeight);
    SDL_Window* w = plat_SDLWindow();
    if (!w)
        return;
#if defined(__ANDROID__) && !defined(NOLF_QUEST)      // (M-P1-30: a headset has the choice)
    // M-P1-29: always the whole screen, whatever the settings (a PC's, copied
    // with the game's folder) say
    *pbWindowed = false;
#endif
    if (*pbWindowed)
    {
        SDL_SetWindowFullscreen(w, 0);
        SDL_SetWindowSize(w, (int)nWidth, (int)nHeight);
        SDL_SetWindowPosition(w, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
    }
    else
        SDL_SetWindowFullscreen(w, SDL_WINDOW_FULLSCREEN_DESKTOP);
    SDL_ShowWindow(w);
    SDL_RaiseWindow(w);
}

void plat_CloseWindow(void)
{
    // M-P1-29: not on Android, where this comes between two resolutions as well,
    // and the system's bars would come and go over the game
#ifndef __ANDROID__
    if (SDL_Window* w = plat_SDLWindow())
        SDL_SetWindowFullscreen(w, 0);
#endif
}
