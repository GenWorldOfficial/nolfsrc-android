// nolfplat.h -- the platform layer's own declarations, shared by its files.
//
// native/include/ declares the part of Windows the game uses; the files in
// native/plat/ implement it, on SDL2 and POSIX. This header is what they
// share with each other: logging, paths, and the engine window's state.

#ifndef NOLFPLAT_H
#define NOLFPLAT_H

#include <windows.h>
#include <string>

// Memory whose contents the game reads or frees.
#if defined(__LP64__) || defined(_WIN64)                     // below 4 GB (host/low.h)
#define plat_Malloc low_malloc
#define plat_Calloc low_calloc
#define plat_Free   low_free
#else
#define plat_Malloc malloc
#define plat_Calloc calloc
#define plat_Free   free
#endif

// Logging: stderr, and the Android log where there is one.
void plat_Log(const char* pFormat, ...) __attribute__((format(printf, 1, 2)));

// The report of a freeze (host/image.cpp's watch). The game moves while it
// asks for messages and reads files; the thread that mixes the sound says
// which it is; and there is nothing to watch while the app is away or a
// message box waits.
extern volatile unsigned plat_nMoves;
extern bool plat_bEnding;                  // the game was told to end
extern volatile int      plat_nSoundThread;     // gettid's, or 0
extern volatile bool     plat_bWaiting;
// For the log of what frames take: milliseconds the game has slept (the limit
// on its frames) and taken to read events, since these were last set to 0.
extern volatile float    plat_fSlept, plat_fEvents;
extern thread_local bool plat_bGameThread;      // the one that reads the events

// A Windows path ("Interface\\Menu\\x.pcx", "C:\\Games\\NOLF") as this
// system's: backslashes made slashes, a drive letter dropped, and each part
// matched to what exists without regard to case (as Windows matches it).
// The result is where the file is, or where it would be created.
std::string plat_Path(const char* pWin);

// The game's directory: the working directory at start, unless NOLF_DIR
// names another.
const char* plat_GameDir();

// A "handle" the platform hands out: a small object with a type tag, so
// CloseHandle and the Wait functions can tell an event from a thread.
struct PlatHandle {
    enum Kind { EVENT, THREAD, FILE_, FIND, MODULE } eKind;
    explicit PlatHandle(Kind k) : eKind(k) {}
    virtual ~PlatHandle() {}
};

// The engine's window (nolfplat_window.cpp).
struct SDL_Window;
SDL_Window* plat_SDLWindow();
HWND        plat_MainWindow();
// Keys as DirectInput numbers them (DIK_*, the scan codes), from SDL's.
int         plat_SDLToDIK(int nScancode);
// Virtual keys (VK_*) from SDL's.
int         plat_SDLToVK(int nScancode, int nKeycode);
// Called with every SDL event the window takes (DirectInput's devices
// keep their buffers from these).
typedef void (*PlatEventHook)(const void* pSDLEvent);
void        plat_AddEventHook(PlatEventHook fn);
// Pump SDL's events into the window's message queue (PeekMessage does).
void        plat_PumpEvents();

#endif
