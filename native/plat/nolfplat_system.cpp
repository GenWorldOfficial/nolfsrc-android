// nolfplat_system.cpp -- the system's part of the Windows API (nolfwin.h):
// logging, paths, time, files and directories, the environment, and the
// registry and ini files the game keeps its settings in.

#include "nolfplat.h"
#include "nolfplat_vr.h"
#include "../../src/modern/gibs.h"
#include "../../src/modern/figure.h"
#include "../../src/modern/shots.h"

#include <SDL.h>
#include <atomic>
#include <dirent.h>
#include <fcntl.h>
#include <map>
#include <mutex>
#include <stdarg.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>
#include <vector>

#ifdef __ANDROID__
#include <android/log.h>
#endif

volatile unsigned plat_nMoves;
volatile int      plat_nSoundThread;
volatile bool     plat_bWaiting;
volatile float    plat_fSlept, plat_fEvents;
thread_local bool plat_bGameThread;
#ifdef _WIN32
#include "../windows/winsys.h"
#endif

// ---- logging ---------------------------------------------------------------------------

void plat_Log(const char* pFormat, ...)
{
    char buf[2048];
    va_list args;
    va_start(args, pFormat);
    vsnprintf(buf, sizeof(buf), pFormat, args);
    va_end(args);
#ifdef __ANDROID__
    __android_log_print(ANDROID_LOG_INFO, "nolf", "%s", buf);
#endif
    fprintf(stderr, "%s\n", buf);
    fflush(stderr);
    // and nolf.log in the directory it runs in (the game directory), new each
    // run: the last one's is kept beside it, to be read after a crash
    static FILE* s_pLog = (rename("nolf.log", "nolf-previous.log"), fopen("nolf.log", "w"));
    if (s_pLog)
    {
        fprintf(s_pLog, "%s\n", buf);
        fflush(s_pLog);
    }
}

void OutputDebugString(const char* p)
{
    if (!p)
        return;
    size_t n = strlen(p);
    while (n && (p[n - 1] == '\n' || p[n - 1] == '\r'))
        n--;
    plat_Log("%.*s", (int)n, p);
}
void OutputDebugStringA(const char* p) { OutputDebugString(p); }

// ---- the game's clock -----------------------------------------------------------------------------
//
// Bullet time (src/modern/cshell/p5_bullettime.cpp) sets its pace; the engine
// asks it what its own time is (time_GetTime), the mixer how fast sounds go.

static std::atomic<int> s_nTimeScale{1000};
static std::mutex s_ClockLock;
static double s_fClockReal, s_fClockGame;

extern "C" void plat_SetTimeScale(int nThousandths) { s_nTimeScale = nThousandths; }
extern "C" int  plat_TimeScale() { return s_nTimeScale; }
extern "C" void plat_GameClock(double* pTime)
{
    std::lock_guard<std::mutex> lock(s_ClockLock);
    if (*pTime > s_fClockReal)
    {
        s_fClockGame += (*pTime - s_fClockReal) * s_nTimeScale / 1000;
        s_fClockReal = *pTime;
    }
    *pTime = s_fClockGame;
}

// ---- bullets that fly (M-P5-38, src/modern/shots.h) -----------------------------------------------

static ShotNote s_aShots[c_nShots];
static ShotRules s_ShotRules;
static std::mutex s_ShotLock;

extern "C" void plat_ShotSet(int nPlace, const ShotNote* pNote)
{
    std::lock_guard<std::mutex> lock(s_ShotLock);
    if (nPlace >= 0 && nPlace < c_nShots)
        s_aShots[nPlace] = *pNote;
}
extern "C" int plat_ShotGet(int nPlace, ShotNote* pNote)
{
    std::lock_guard<std::mutex> lock(s_ShotLock);
    if (nPlace < 0 || nPlace >= c_nShots)
        return SHOT_NONE;
    if (pNote)
        *pNote = s_aShots[nPlace];
    return s_aShots[nPlace].nState;
}
extern "C" void plat_ShotRulesSet(const ShotRules* p) { std::lock_guard<std::mutex> lock(s_ShotLock); s_ShotRules = *p; }
extern "C" void plat_ShotRulesGet(ShotRules* p) { std::lock_guard<std::mutex> lock(s_ShotLock); *p = s_ShotRules; }

// ---- bots (M-P6-19, src/modern/bots.h) ------------------------------------------------------------

static void* s_pBotEngine;
extern "C" void  plat_BotEngineSet(void* pEngine) { s_pBotEngine = pEngine; }
extern "C" void* plat_BotEngine() { return s_pBotEngine; }

// ---- ragdolls -------------------------------------------------------------------------------------
//
// What the server's bodies (ObjectDLL/Body.cpp) and the client's ragdolls
// (src/modern/cshell/p5_ragdoll.cpp) tell each other: they are one process.

struct RagdollNote { int nDoll, nState; float aPos[3], aPush[3]; char szNode[40]; int nParts; float aParts[28][3], aLies[3]; };     // 0 made, 1 falls, 2 lies; 3 of one who lives ("@down"), told which
static RagdollNote s_aDolls[1024];          // (as many bodies as a level may hold)
static int s_nDolls;
static std::mutex s_DollLock;

extern "C" int plat_RagdollNote(const float* pPos, const float* pPush, const char* pNode)
{
    std::lock_guard<std::mutex> lock(s_DollLock);
    RagdollNote& d = s_aDolls[++s_nDolls % 1024];
    d.nDoll = s_nDolls;
    d.nState = pNode && !strcmp(pNode, "@down") ? 3 : 0;
    d.nParts = 0;
    memset(d.aLies, 0, sizeof(d.aLies));
    memcpy(d.aPos, pPos, sizeof(d.aPos));
    memcpy(d.aPush, pPush, sizeof(d.aPush));
    snprintf(d.szNode, sizeof(d.szNode), "%s", pNode ? pNode : "");
    return d.nDoll;
}

extern "C" int plat_RagdollTake(const float* pPos, float* pPush, char* pNode, int nNode, int bRest)
{
    // bRest: one that lies there already, whose note says "@rest" if the
    // server made it for that, or was never taken when he died
    std::lock_guard<std::mutex> lock(s_DollLock);
    RagdollNote* pBest = nullptr;
    float fBest = 100.0f * 100.0f;
    for (RagdollNote& d : s_aDolls)
    {
        float x = d.aPos[0] - pPos[0], y = d.aPos[1] - pPos[1], z = d.aPos[2] - pPos[2], f = x * x + y * y + z * z;
        if (d.nDoll && !d.nState && f < fBest && (bRest || strcmp(d.szNode, "@rest"))) { fBest = f; pBest = &d; }
    }
    if (!pBest)
        return 0;
    pBest->nState = 1;
    memcpy(pPush, pBest->aPush, sizeof(pBest->aPush));
    snprintf(pNode, nNode, "%s", pBest->szNode);
    return pBest->nDoll;
}

// One that no client has taken yet: he has fallen from where he died.
extern "C" void plat_RagdollHere(int nDoll, const float* pPos)
{
    std::lock_guard<std::mutex> lock(s_DollLock);
    RagdollNote& d = s_aDolls[(unsigned)nDoll % 1024];
    if (nDoll && d.nDoll == nDoll && !d.nState)
        memcpy(d.aPos, pPos, sizeof(d.aPos));
}

extern "C" void plat_RagdollMoved(int nDoll, const float* pPos, int bDone)
{
    std::lock_guard<std::mutex> lock(s_DollLock);
    RagdollNote& d = s_aDolls[(unsigned)nDoll % 1024];
    if (!nDoll || d.nDoll != nDoll)
        return;
    memcpy(d.aPos, pPos, sizeof(d.aPos));
    d.nState = bDone ? 2 : 1;
}

// M-P5-43: which way one lies who is to get up again: from his hips to his head, x and z,
// and whether his front is up. Nothing given: asked for
extern "C" int plat_RagdollLies(int nDoll, float* pLies, int bAsk)
{
    std::lock_guard<std::mutex> lock(s_DollLock);
    RagdollNote& d = s_aDolls[(unsigned)nDoll % 1024];
    if (!nDoll || d.nDoll != nDoll || (bAsk && d.nState != 1 && d.nState != 2))
        return 0;
    memcpy(bAsk ? pLies : d.aLies, bAsk ? d.aLies : pLies, sizeof(d.aLies));
    return 1;
}

// Where all of it is, points close enough together to be a body, and whether
// a line meets one: 1, 0, or -1 for no such ragdoll.
extern "C" void plat_RagdollParts(int nDoll, const float* pParts, int nParts)
{
    std::lock_guard<std::mutex> lock(s_DollLock);
    RagdollNote& d = s_aDolls[(unsigned)nDoll % 1024];
    if (!nDoll || d.nDoll != nDoll || nParts > 28)
        return;
    d.nParts = nParts;
    memcpy(d.aParts, pParts, sizeof(float) * 3 * nParts);
}

extern "C" int plat_RagdollMeets(int nDoll, const float* pFrom, const float* pDir)
{
    std::lock_guard<std::mutex> lock(s_DollLock);
    RagdollNote& d = s_aDolls[(unsigned)nDoll % 1024];
    if (!nDoll || d.nDoll != nDoll || !d.nState || !d.nParts)
        return -1;
    for (int i = 0; i < d.nParts; i++)
    {
        float v[3] = { d.aParts[i][0] - pFrom[0], d.aParts[i][1] - pFrom[1], d.aParts[i][2] - pFrom[2] };
        float t = v[0] * pDir[0] + v[1] * pDir[1] + v[2] * pDir[2];
        float f = v[0] * v[0] + v[1] * v[1] + v[2] * v[2] - t * t;
        if (f < 9.5f * 9.5f)
            return 1;
    }
    return 0;
}

extern "C" int plat_RagdollWhere(int nDoll, float* pPos)
{
    std::lock_guard<std::mutex> lock(s_DollLock);
    RagdollNote& d = s_aDolls[(unsigned)nDoll % 1024];
    if (!nDoll || d.nDoll != nDoll || !d.nState)
        return 0;
    memcpy(pPos, d.aPos, sizeof(d.aPos));
    return d.nState;
}

// M-P5-34: how the client wants the player's legs animated (cshell/p5_third.cpp).
static std::atomic<int> s_nThirdLegs;
extern "C" void plat_ThirdLegs(int nWay, int bRun) { s_nThirdLegs = nWay | (bRun ? 16 : 0); }
extern "C" int  plat_ThirdLegsAre() { return s_nThirdLegs; }

// M-P5-48: what she rides, on a flat screen, and its joints that are not drawn
// (cshell/p5_seat.cpp; render/mr_models.cpp).
static std::atomic<int> s_aRide[4];
extern "C" void plat_Ride(int hObj, const int* pNodes)
{
    s_aRide[0] = 0;
    for (int i = 0; i < 3 && hObj; i++)
        s_aRide[i + 1] = pNodes[i];
    s_aRide[0] = hObj;
}
extern "C" int plat_RideIs(int* pNodes)
{
    for (int i = 0; i < 3; i++)
        pNodes[i] = s_aRide[i + 1];
    return s_aRide[0];
}

// M-P5-36: half her height while she lies, slides or dives, in tenths; 0: as ever (cshell/p5_stance.cpp).
static std::atomic<int> s_nStance;
extern "C" void plat_Stance(float fDims) { s_nStance = (int)(fDims * 10 + .5f); }
extern "C" int  plat_StanceIs() { return s_nStance; }

// M-P5-33: what has come off which body (src/modern/gibs.h).
static std::map<unsigned, Gibs> s_Gibs;
static std::mutex s_GibLock;
static std::atomic<int> s_nGibs;

extern "C" void plat_GibsSet(unsigned nObject, const Gibs* pGibs)
{
    std::lock_guard<std::mutex> lock(s_GibLock);
    if (pGibs)
        s_Gibs[nObject] = *pGibs;
    else
        s_Gibs.erase(nObject);
    s_nGibs = (int)s_Gibs.size();
}

extern "C" int plat_GibsOf(unsigned nObject, Gibs* pGibs)
{
    if (!s_nGibs)
        return 0;
    std::lock_guard<std::mutex> lock(s_GibLock);
    auto it = s_Gibs.find(nObject);
    if (it == s_Gibs.end())
        return 0;
    *pGibs = it->second;
    return 1;
}

// M-P8-37: and what a blade left on whom
static std::map<unsigned, BodyMarks> s_Marks;
static std::atomic<int> s_nMarks;

extern "C" void plat_MarksSet(unsigned nObject, const BodyMarks* pMarks)
{
    std::lock_guard<std::mutex> lock(s_GibLock);
    if (pMarks)
        s_Marks[nObject] = *pMarks;
    else
        s_Marks.erase(nObject);
    s_nMarks = (int)s_Marks.size();
}

extern "C" int plat_MarksOf(unsigned nObject, BodyMarks* pMarks)
{
    if (!s_nMarks)
        return 0;
    std::lock_guard<std::mutex> lock(s_GibLock);
    auto it = s_Marks.find(nObject);
    if (it == s_Marks.end())
        return 0;
    *pMarks = it->second;
    return 1;
}

// ---- M-P6-20: the figure of this project's own (src/modern/figure.h) ----------

#ifdef NOLF_FIGURE
__asm__(
#ifdef _WIN32
    ".section .rdata,\"dr\"\n"
#else
    ".pushsection .rodata\n"
#endif
    ".balign 16\n"
    ".globl nolf_figure\nnolf_figure:\n.incbin \"" NOLF_FIGURE "\"\n"
    ".globl nolf_figureend\nnolf_figureend:\n.byte 0\n"
#ifdef _WIN32
    ".text\n");
#else
    ".popsection\n");
#endif
extern "C" const uint8_t nolf_figure[] __attribute__((visibility("hidden")));
extern "C" const uint8_t nolf_figureend[] __attribute__((visibility("hidden")));
#endif

extern "C" unsigned plat_FigureRead(void* pTo, unsigned nAt, unsigned nBytes)
{
#ifdef NOLF_FIGURE
    const unsigned nAll = (unsigned)(nolf_figureend - nolf_figure);
    if (!pTo)
        return nAll;
    if (nAt < nAll)
        memcpy(pTo, nolf_figure + nAt, nBytes < nAll - nAt ? nBytes : nAll - nAt);
    return nAll;
#else
    (void)pTo; (void)nAt; (void)nBytes;
    return 0;
#endif
}

// M-P6-23: and what is heard when he is found
#ifdef NOLF_GROWL
__asm__(
#ifdef _WIN32
    ".section .rdata,\"dr\"\n"
#else
    ".pushsection .rodata\n"
#endif
    ".balign 16\n"
    ".globl nolf_growl\nnolf_growl:\n.incbin \"" NOLF_GROWL "\"\n"
    ".globl nolf_growlend\nnolf_growlend:\n.byte 0\n"
#ifdef _WIN32
    ".text\n");
#else
    ".popsection\n");
#endif
extern "C" const uint8_t nolf_growl[] __attribute__((visibility("hidden")));
extern "C" const uint8_t nolf_growlend[] __attribute__((visibility("hidden")));
#endif

extern "C" const void* plat_RunnerSound(int* pBytes)
{
#ifdef NOLF_GROWL
    *pBytes = (int)(nolf_growlend - nolf_growl);
    return nolf_growl;
#else
    *pBytes = 0;
    return NULL;
#endif
}

extern "C" unsigned plat_FigureClock(void) { return (unsigned)GetTickCount(); }

// ---- M-P8-21: the weapons' own shapes (src/modern/arms.h) ---------------------

#include "../../src/modern/arms.h"

#ifdef NOLF_ARMS                    // (the directory they are in)
#define ARM_FILE(name) ".balign 16\n.globl nolf_arm_" #name "\nnolf_arm_" #name ":\n.incbin \"" NOLF_ARMS "/" #name ".gun\"\n" \
    ".globl nolf_armend_" #name "\nnolf_armend_" #name ":\n.byte 0\n"
#define ARM_ALL(X) X(p38) X(mpl) X(luger) X(revolver) X(contender) X(sterling) X(ak47) X(dragunov) X(delisle) X(m79) X(crossbow) X(speargun) \
    X(laser) X(atomlaser) X(perfume_sleep) X(perfume_stun) X(perfume_acid) X(buckle) X(coin)    /* M-P8-40 */ \
    X(lipstick_impact) X(lipstick_near) X(lipstick_timed) X(lighter) X(decay) X(barrette) \
    X(sunglasses) X(cameradis) X(codedec) X(briefcase) X(poodle)    /* M-P8-41 */
__asm__(
#ifdef _WIN32
    ".section .rdata,\"dr\"\n"
#else
    ".pushsection .rodata\n"
#endif
    ARM_ALL(ARM_FILE) ARM_FILE(knife)
#ifdef _WIN32
    ".text\n");
#else
    ".popsection\n");
#endif
#define ARM_IS(name) extern "C" const uint8_t nolf_arm_##name[] __attribute__((visibility("hidden"))), nolf_armend_##name[] __attribute__((visibility("hidden")));
ARM_ALL(ARM_IS) ARM_IS(knife)
#endif

extern "C" unsigned plat_ArmsRead(void* pTo, unsigned nAt, unsigned nBytes)
{
#ifdef NOLF_ARMS
#define ARM_AT(name) { nolf_arm_##name, nolf_armend_##name },
    static const uint8_t* const s_a[ARMS_GUNS + 1][2] = { ARM_ALL(ARM_AT) ARM_AT(knife) };
    const unsigned nGun = nAt >= ARMS_KNIFE ? ARMS_GUNS : nAt / ARMS_EACH, nFrom = nGun == ARMS_GUNS ? ARMS_KNIFE : nGun * ARMS_EACH;
    if (nGun > ARMS_GUNS)
        return 0;
    const uint8_t* const p = s_a[nGun][0];
    const unsigned nAll = (unsigned)(s_a[nGun][1] - p);
    nAt -= nFrom;
    if (!pTo)
        return nAll;
    if (nAt < nAll)
        memcpy(pTo, p + nAt, nBytes < nAll - nAt ? nBytes : nAll - nAt);
    return nAll;
#else
    (void)pTo; (void)nAt; (void)nBytes;
    return 0;
#endif
}

void DebugBreak(void)
{
    plat_Log("nolf: DebugBreak");
    __builtin_trap();
}

static bool plat_HasScreen()
{
#ifdef NOLF_QUEST
    return false;                       // (a box of Android's would be behind the headset's picture)
#elif defined(__ANDROID__) || defined(_WIN32)
    return true;
#else
    return getenv("DISPLAY") || getenv("WAYLAND_DISPLAY");
#endif
}

int MessageBox(HWND, const char* pText, const char* pCaption, UINT nType)
{
    plat_Log("[%s] %s", pCaption ? pCaption : "", pText ? pText : "");
    if (getenv("NOLF_NOMSGBOX"))            // tests: nobody to press OK
        return (nType & 0x0F) == MB_YESNO ? IDYES : IDOK;
    struct Waiting { Waiting() { plat_bWaiting = true; } ~Waiting() { plat_bWaiting = false; } } waiting;
    Uint32 flags = (nType & 0xF0) == MB_ICONSTOP ? SDL_MESSAGEBOX_ERROR :
                   (nType & 0xF0) == MB_ICONEXCLAMATION ? SDL_MESSAGEBOX_WARNING : SDL_MESSAGEBOX_INFORMATION;
    // Yes/no and the like get buttons; the answer is the first one's
    UINT nButtons = nType & 0x0F;
    if (nButtons == MB_OK || !plat_HasScreen())
    {
        if (plat_HasScreen())
            SDL_ShowSimpleMessageBox(flags, pCaption ? pCaption : "", pText ? pText : "", plat_SDLWindow());
        return IDOK;
    }
    SDL_MessageBoxButtonData buttons[3];
    int n = 0, answer = IDOK;
    switch (nButtons)
    {
    case MB_OKCANCEL:   buttons[n++] = { SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, IDOK, "OK" };
                        buttons[n++] = { SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, IDCANCEL, "Cancel" }; break;
    case MB_YESNO:      buttons[n++] = { SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, IDYES, "Yes" };
                        buttons[n++] = { SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, IDNO, "No" }; break;
    case MB_RETRYCANCEL: buttons[n++] = { SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, IDRETRY, "Retry" };
                        buttons[n++] = { SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, IDCANCEL, "Cancel" }; break;
    case MB_ABORTRETRYIGNORE:
                        buttons[n++] = { 0, IDABORT, "Abort" };
                        buttons[n++] = { SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, IDRETRY, "Retry" };
                        buttons[n++] = { SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, IDIGNORE, "Ignore" }; break;
    default:            buttons[n++] = { SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, IDOK, "OK" }; break;
    }
    SDL_MessageBoxData data = { flags, plat_SDLWindow(), pCaption ? pCaption : "", pText ? pText : "", n, buttons, NULL };
    if (SDL_ShowMessageBox(&data, &answer) < 0)
        answer = buttons[0].buttonid;
    return answer;
}
int MessageBoxA(HWND hWnd, const char* pText, const char* pCaption, UINT nType)
{
    return MessageBox(hWnd, pText, pCaption, nType);
}

// ---- errors -------------------------------------------------------------------------------

static thread_local DWORD s_nLastError;
DWORD GetLastError(void) { return s_nLastError; }
void  SetLastError(DWORD n) { s_nLastError = n; }

// The message table's inserts: %1..%99, each with an optional printf format
// between exclamation marks (%1!s!, %2!d!, %1!0.2f! as the game's CRes.dll
// has them), %n a line break, %% %! %. %0. Every argument is one 32-bit
// word, as the caller's va_list (or array, FORMAT_MESSAGE_ARGUMENT_ARRAY)
// has them; "*" widths are not used by the game.
static std::string plat_ExpandMessage(const char* p, const uint32_t* pArgs)
{
    std::string out;
    for (; *p; p++)
    {
        if (*p != '%')
        {
            out += *p;
            continue;
        }
        p++;
        if (!*p)
            break;
        if (*p == '0')
            break;                      // ends the message, no line break
        if (*p >= '1' && *p <= '9')
        {
            int n = *p - '0';
            if (p[1] >= '0' && p[1] <= '9')
                n = n * 10 + (*++p - '0');
            std::string fmt = "s";
            if (p[1] == '!')
                if (const char* e = strchr(p + 2, '!'))
                {
                    fmt.assign(p + 2, e);
                    p = e;
                }
            if (!pArgs || fmt.empty())
                continue;
            uintptr_t v = pArgs[n - 1];
            char tmp[2048];
            char c = fmt[fmt.size() - 1];
            // Windows' size prefixes mean nothing for one word
            while (fmt.size() > 1 && strchr("hlLwI", fmt[fmt.size() - 2]))
                fmt.erase(fmt.size() - 2, 1);
            fmt = "%" + fmt;
            if (c == 's' || c == 'S')
                snprintf(tmp, sizeof(tmp), fmt.c_str(), v ? (const char*)v : "(null)");
            else if (strchr("diuxXoc", c))
                snprintf(tmp, sizeof(tmp), fmt.c_str(), (int)v);
            else if (strchr("feEgG", c))
            {
                // a double's two words, from this argument on
                double d;
                memcpy(&d, &pArgs[n - 1], sizeof(d));
                snprintf(tmp, sizeof(tmp), fmt.c_str(), d);
            }
            else
                snprintf(tmp, sizeof(tmp), "%p", (void*)v);
            out += tmp;
        }
        else if (*p == 'n')
            out += "\r\n";
        else if (*p == 'r')
            out += '\r';
        else if (*p == 't')
            out += '\t';
        else if (*p == 'b')
            out += ' ';
        else
            out += *p;
    }
    return out;
}

DWORD FormatMessage(DWORD nFlags, LPCVOID pSource, DWORD nId, DWORD, char* pBuf, DWORD nSize, va_list* pArgs)
{
    std::string tmp;
    if (nFlags & FORMAT_MESSAGE_FROM_STRING)
    {
        const char* src = pSource ? (const char*)pSource : "";
        const uint32_t* args = NULL;
        if (pArgs && !(nFlags & FORMAT_MESSAGE_IGNORE_INSERTS))
        {
            if (nFlags & FORMAT_MESSAGE_ARGUMENT_ARRAY)
                args = (const uint32_t*)pArgs;
            else                                    // i386's va_list points at the words
                args = (const uint32_t*)(uintptr_t)*(const uint32_t*)pArgs;
        }
        tmp = plat_ExpandMessage(src, args);
    }
    else if (nFlags & FORMAT_MESSAGE_FROM_HMODULE)
        return 0;                       // no message tables: the caller falls back to LoadString
    else
        tmp = "error " + std::to_string((unsigned)nId);
    size_t n = tmp.size();
    if (nFlags & FORMAT_MESSAGE_ALLOCATE_BUFFER)
    {
        char* p = (char*)plat_Malloc(n + 1);
        memcpy(p, tmp.c_str(), n + 1);
        *(NOLF_PTR(char)*)pBuf = p;
        return (DWORD)n;
    }
    if (!pBuf || !nSize)
        return 0;
    snprintf(pBuf, nSize, "%s", tmp.c_str());
    return (DWORD)strlen(pBuf);
}

HLOCAL  LocalAlloc(UINT nFlags, size_t n) { return (nFlags & LMEM_ZEROINIT) ? plat_Calloc(1, n) : plat_Malloc(n); }
HLOCAL  LocalFree(HLOCAL h) { plat_Free(h); return NULL; }
HGLOBAL GlobalAlloc(UINT nFlags, size_t n) { return (nFlags & GMEM_ZEROINIT) ? plat_Calloc(1, n) : plat_Malloc(n); }
HGLOBAL GlobalFree(HGLOBAL h) { plat_Free(h); return NULL; }
LPVOID  GlobalLock(HGLOBAL h) { return h; }
BOOL    GlobalUnlock(HGLOBAL) { return TRUE; }

// ---- paths --------------------------------------------------------------------------------------

const char* plat_GameDir()
{
    static std::string s_dir;
    if (s_dir.empty())
    {
        const char* p = getenv("NOLF_DIR");
        char cwd[1024];
        s_dir = p && *p ? p : (getcwd(cwd, sizeof(cwd)) ? cwd : ".");
    }
    return s_dir.c_str();
}

// One directory's names, cached by directory: the game asks for files by
// name thousands of times while it loads.
static std::mutex s_PathLock;
static std::map<std::string, std::map<std::string, std::string> > s_DirCache;

static const std::string* plat_MatchName(const std::string& dir, const std::string& name)
{
    std::map<std::string, std::string>* pNames;
    std::map<std::string, std::map<std::string, std::string> >::iterator it = s_DirCache.find(dir);
    if (it == s_DirCache.end())
    {
        std::map<std::string, std::string>& names = s_DirCache[dir];
        if (DIR* d = opendir(dir.empty() ? "/" : dir.c_str()))
        {
            while (struct dirent* e = readdir(d))
            {
                std::string lower = e->d_name;
                for (size_t i = 0; i < lower.size(); i++)
                    lower[i] = (char)tolower((unsigned char)lower[i]);
                names[lower] = e->d_name;
            }
            closedir(d);
        }
        pNames = &names;
    }
    else
        pNames = &it->second;
    std::string lower = name;
    for (size_t i = 0; i < lower.size(); i++)
        lower[i] = (char)tolower((unsigned char)lower[i]);
    std::map<std::string, std::string>::iterator n = pNames->find(lower);
    return n == pNames->end() ? NULL : &n->second;
}

// Forget a directory's names (after something is created or removed in it).
static void plat_ForgetDir(const std::string& path)
{
    std::lock_guard<std::mutex> lock(s_PathLock);
    size_t slash = path.rfind('/');
    s_DirCache.erase(slash == std::string::npos ? "." : path.substr(0, slash));
    s_DirCache.erase(path);
}

void plat_ForgetPaths()
{
    std::lock_guard<std::mutex> lock(s_PathLock);
    s_DirCache.clear();
}

std::string plat_Path(const char* pWin)
{
    if (!pWin)
        return std::string();
    std::string s = pWin;
    for (size_t i = 0; i < s.size(); i++)
        if (s[i] == '\\')
            s[i] = '/';
    std::string root = "/";
    if (s.size() >= 2 && s[1] == ':')
    {
#ifdef _WIN32
        root = s.substr(0, 2) + "/";        // (here it means something)
#endif
        s = s.substr(2);
    }
    bool bAbs = !s.empty() && s[0] == '/';
    std::string cur = bAbs ? (root == "/" ? "" : root) : ".";
    std::string out = bAbs ? "" : "";
    std::lock_guard<std::mutex> lock(s_PathLock);
    size_t pos = bAbs ? 1 : 0;
    bool bExists = true;
    std::string result = bAbs ? root : "";
    while (pos <= s.size())
    {
        size_t next = s.find('/', pos);
        if (next == std::string::npos)
            next = s.size();
        std::string part = s.substr(pos, next - pos);
        pos = next + 1;
        if (part.empty() || part == ".")
            continue;
        if (part == "..")
        {
            if (!result.empty() && result != root)
            {
                size_t slash = result.rfind('/', result.size() - 2);
                result = slash == std::string::npos ? "" : result.substr(0, slash + 1);
            }
            else if (!bAbs)
                result += "../";
            cur = result.empty() ? "." : result.substr(0, result.size() - (result.size() > 1 ? 1 : 0));
            continue;
        }
        // a headset's game keeps settings of its own
        if (vr_Wanted() && pos > s.size() && !strcasecmp(part.c_str(), "autoexec.cfg"))
            part = "autoexec-vr.cfg";
        const std::string* pReal = bExists ? plat_MatchName(cur, part) : NULL;
        if (!pReal)
            bExists = false;
        result += pReal ? *pReal : part;
        cur = result;
        if (pos <= s.size())
            result += "/";
    }
    if (result.size() > 1 && result != root && result[result.size() - 1] == '/')
        result.erase(result.size() - 1);
    return result.empty() ? "." : result;
}

// ---- time ----------------------------------------------------------------------------------------

static uint64_t plat_Micros()
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000u + (uint64_t)ts.tv_nsec / 1000u;
}

DWORD GetTickCount(void) { return (DWORD)(plat_Micros() / 1000u); }
DWORD timeGetTime(void) { return GetTickCount(); }
DWORD timeBeginPeriod(UINT) { return 0; }
DWORD timeEndPeriod(UINT) { return 0; }

BOOL QueryPerformanceFrequency(LARGE_INTEGER* p)
{
    p->QuadPart = 1000000;
    return TRUE;
}

BOOL QueryPerformanceCounter(LARGE_INTEGER* p)
{
    p->QuadPart = (LONGLONG)plat_Micros();
    return TRUE;
}

void Sleep(DWORD n)
{
    if (n == INFINITE)
        for (;;)
            pause();
    uint64_t nStart = plat_Micros();
#ifdef _WIN32
    win_Sleep(n);
#else
    usleep(n ? (useconds_t)n * 1000u : 0);
    if (!n)
        sched_yield();
#endif
    if (plat_bGameThread)
        plat_fSlept = plat_fSlept + (plat_Micros() - nStart) * 0.001f;
}

static void plat_TimeToSystem(const struct tm& t, long nMs, SYSTEMTIME* p)
{
    p->wYear = (WORD)(t.tm_year + 1900);
    p->wMonth = (WORD)(t.tm_mon + 1);
    p->wDayOfWeek = (WORD)t.tm_wday;
    p->wDay = (WORD)t.tm_mday;
    p->wHour = (WORD)t.tm_hour;
    p->wMinute = (WORD)t.tm_min;
    p->wSecond = (WORD)t.tm_sec;
    p->wMilliseconds = (WORD)nMs;
}

void GetLocalTime(SYSTEMTIME* p)
{
    struct timeval tv;
    gettimeofday(&tv, NULL);
    struct tm t;
    time_t n = tv.tv_sec;
    localtime_r(&n, &t);
    plat_TimeToSystem(t, tv.tv_usec / 1000, p);
}

void GetSystemTime(SYSTEMTIME* p)
{
    struct timeval tv;
    gettimeofday(&tv, NULL);
    struct tm t;
    time_t n = tv.tv_sec;
    gmtime_r(&n, &t);
    plat_TimeToSystem(t, tv.tv_usec / 1000, p);
}

// ---- files and directories ---------------------------------------------------------------------------

DWORD GetCurrentDirectory(DWORD nSize, char* pBuf)
{
    char cwd[1024];
    if (!getcwd(cwd, sizeof(cwd)))
        return 0;
    size_t n = strlen(cwd);
    if (!pBuf || nSize <= n)
        return (DWORD)(n + 1);
    strcpy(pBuf, cwd);
    return (DWORD)n;
}

BOOL SetCurrentDirectory(const char* pDir) { return chdir(plat_Path(pDir).c_str()) == 0; }

BOOL CreateDirectory(const char* pDir, void*)
{
    std::string p = plat_Path(pDir);
    bool ok = mkdir(p.c_str(), 0755) == 0;
    plat_ForgetDir(p);
    return ok;
}

BOOL RemoveDirectory(const char* pDir)
{
    std::string p = plat_Path(pDir);
    bool ok = rmdir(p.c_str()) == 0;
    plat_ForgetDir(p);
    return ok;
}

BOOL DeleteFile(const char* pFile)
{
    std::string p = plat_Path(pFile);
    bool ok = unlink(p.c_str()) == 0;
    plat_ForgetDir(p);
    return ok;
}

BOOL CopyFile(const char* pFrom, const char* pTo, BOOL bFailIfExists)
{
    std::string from = plat_Path(pFrom), to = plat_Path(pTo);
    if (bFailIfExists && access(to.c_str(), F_OK) == 0)
        return FALSE;
    FILE* in = fopen(from.c_str(), "rb");
    if (!in)
        return FALSE;
    FILE* out = fopen(to.c_str(), "wb");
    if (!out)
    {
        fclose(in);
        return FALSE;
    }
    char buf[65536];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), in)) > 0)
        fwrite(buf, 1, n, out);
    fclose(in);
    fclose(out);
    plat_ForgetDir(to);
    return TRUE;
}

BOOL MoveFile(const char* pFrom, const char* pTo)
{
    std::string from = plat_Path(pFrom), to = plat_Path(pTo);
    bool ok = rename(from.c_str(), to.c_str()) == 0;
    plat_ForgetDir(from);
    plat_ForgetDir(to);
    return ok;
}

DWORD GetFileAttributes(const char* pFile)
{
    struct stat st;
    if (stat(plat_Path(pFile).c_str(), &st))
        return INVALID_FILE_ATTRIBUTES;
    DWORD a = S_ISDIR(st.st_mode) ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL;
    if (!(st.st_mode & S_IWUSR))
        a |= FILE_ATTRIBUTE_READONLY;
    return a;
}

// The engine's one CreateFileA: a sound file opened for reading
// (sndinst2.cpp: GENERIC_READ, FILE_SHARE_READ, OPEN_EXISTING), read with
// SetFilePointer and ReadFile.
struct PlatFile : PlatHandle {
    int fd;
    PlatFile(int f) : PlatHandle(FILE_), fd(f) {}
    ~PlatFile() { if (fd >= 0) close(fd); }
};

extern "C" HANDLE CreateFileA(const char* pName, DWORD nAccess, DWORD, void*, DWORD nCreation, DWORD, HANDLE)
{
    int flags = (nAccess & 0x40000000) ? ((nAccess & 0x80000000) ? O_RDWR : O_WRONLY) : O_RDONLY;
    switch (nCreation)
    {
    case 1: flags |= O_CREAT | O_EXCL; break;           // CREATE_NEW
    case 2: flags |= O_CREAT | O_TRUNC; break;          // CREATE_ALWAYS
    case 4: flags |= O_CREAT; break;                    // OPEN_ALWAYS
    case 5: flags |= O_TRUNC; break;                    // TRUNCATE_EXISTING
    default: break;                                     // OPEN_EXISTING
    }
    plat_nMoves++;
    std::string p = plat_Path(pName);
    int fd = open(p.c_str(), flags, 0644);
    if (fd < 0)
    {
        SetLastError(ERROR_FILE_NOT_FOUND);
        return INVALID_HANDLE_VALUE;
    }
    if (flags & O_CREAT)
        plat_ForgetDir(p);
    return new PlatFile(fd);
}

extern "C" DWORD SetFilePointer(HANDLE h, LONG nDist, LONG* pHigh, DWORD nMethod)
{
    PlatHandle* ph = (PlatHandle*)h;
    if (!ph || h == INVALID_HANDLE_VALUE || ph->eKind != PlatHandle::FILE_)
        return 0xFFFFFFFF;
    off_t off = (off_t)nDist;
    if (pHigh)
        off |= (off_t)((uint64_t)(uint32_t)*pHigh << 32);
    off_t r = lseek(((PlatFile*)ph)->fd, off, nMethod == 1 ? SEEK_CUR : nMethod == 2 ? SEEK_END : SEEK_SET);
    if (r < 0)
        return 0xFFFFFFFF;
    if (pHigh)
        *pHigh = (LONG)((uint64_t)r >> 32);
    return (DWORD)r;
}

extern "C" BOOL ReadFile(HANDLE h, void* pBuf, DWORD n, DWORD* pRead, void*)
{
    PlatHandle* ph = (PlatHandle*)h;
    if (!ph || h == INVALID_HANDLE_VALUE || ph->eKind != PlatHandle::FILE_)
        return FALSE;
    plat_nMoves++;
    ssize_t r = read(((PlatFile*)ph)->fd, pBuf, n);
    if (pRead)
        *pRead = r > 0 ? (DWORD)r : 0;
    return r >= 0;
}

extern "C" BOOL WriteFile(HANDLE h, const void* pBuf, DWORD n, DWORD* pWritten, void*)
{
    PlatHandle* ph = (PlatHandle*)h;
    if (!ph || h == INVALID_HANDLE_VALUE || ph->eKind != PlatHandle::FILE_)
        return FALSE;
    ssize_t r = write(((PlatFile*)ph)->fd, pBuf, n);
    if (pWritten)
        *pWritten = r > 0 ? (DWORD)r : 0;
    return r >= 0;
}

extern "C" DWORD GetFileSize(HANDLE h, DWORD* pHigh)
{
    PlatHandle* ph = (PlatHandle*)h;
    if (!ph || h == INVALID_HANDLE_VALUE || ph->eKind != PlatHandle::FILE_)
        return 0xFFFFFFFF;
    struct stat st;
    if (fstat(((PlatFile*)ph)->fd, &st))
        return 0xFFFFFFFF;
    if (pHigh)
        *pHigh = (DWORD)((uint64_t)st.st_size >> 32);
    return (DWORD)st.st_size;
}

HFILE OpenFile(const char* pName, OFSTRUCT* pOf, UINT nStyle)
{
    std::string p = plat_Path(pName);
    if (pOf)
    {
        memset(pOf, 0, sizeof(*pOf));
        strncpy(pOf->szPathName, p.c_str(), sizeof(pOf->szPathName) - 1);
    }
    if (nStyle & OF_EXIST)
        return access(p.c_str(), F_OK) == 0 ? 1 : HFILE_ERROR;
    int fd = open(p.c_str(), O_RDONLY);
    return fd < 0 ? HFILE_ERROR : fd;
}

UINT GetDriveType(const char*) { return DRIVE_FIXED; }
UINT SetErrorMode(UINT) { return 0; }

DWORD GetTempPath(DWORD nSize, char* pBuf)
{
    const char* t = getenv("TMPDIR");
    std::string s = std::string(t && *t ? t : "/tmp") + "/";
    if (!pBuf || nSize <= s.size())
        return (DWORD)(s.size() + 1);
    strcpy(pBuf, s.c_str());
    return (DWORD)s.size();
}

UINT GetTempFileName(LPCSTR pPath, LPCSTR pPrefix, UINT nUnique, char* pOut)
{
    static unsigned s_n;
    unsigned n = nUnique ? nUnique : (unsigned)(getpid() * 31u + ++s_n) & 0xFFFF;
    snprintf(pOut, MAX_PATH, "%s/%.3s%04X.tmp", pPath ? pPath : ".", pPrefix ? pPrefix : "", n);
    if (!nUnique)
    {
        int fd = open(pOut, O_CREAT | O_WRONLY, 0644);
        if (fd >= 0)
            close(fd);
    }
    return n;
}

// The game's module: the program's path. GetModuleHandle(NULL) is a
// stand-in handle (nolfplat_modules.cpp answers resources for it).
DWORD GetModuleFileName(HMODULE, char* pBuf, DWORD nSize)
{
    std::string s = std::string(plat_GameDir()) + "/lithtech.exe";
    if (!pBuf || !nSize)
        return 0;
    snprintf(pBuf, nSize, "%s", s.c_str());
    return (DWORD)strlen(pBuf);
}

// ---- the environment, the machine ---------------------------------------------------------------------

DWORD GetEnvironmentVariable(const char* pName, char* pBuf, DWORD nSize)
{
    const char* v = getenv(pName);
    if (!v)
        return 0;
    size_t n = strlen(v);
    if (!pBuf || nSize <= n)
        return (DWORD)(n + 1);
    strcpy(pBuf, v);
    return (DWORD)n;
}

BOOL SetEnvironmentVariable(const char* pName, const char* pValue)
{
    return (pValue ? setenv(pName, pValue, 1) : unsetenv(pName)) == 0;
}

UINT GetSystemDirectory(char* pBuf, UINT nSize) { snprintf(pBuf, nSize, "%s", plat_GameDir()); return (UINT)strlen(pBuf); }
UINT GetWindowsDirectory(char* pBuf, UINT nSize) { snprintf(pBuf, nSize, "%s", plat_GameDir()); return (UINT)strlen(pBuf); }

BOOL GetComputerName(char* pBuf, LPDWORD pSize)
{
    char host[256] = "nolf";
#ifdef _WIN32
    if (const char* p = getenv("COMPUTERNAME"))
        snprintf(host, sizeof(host), "%s", p);
#else
    gethostname(host, sizeof(host));
#endif
    snprintf(pBuf, *pSize, "%s", host);
    *pSize = (DWORD)strlen(pBuf);
    return TRUE;
}

BOOL GetUserName(char* pBuf, LPDWORD pSize)
{
    const char* u = getenv("USER");
    if (!u)
        u = getenv("USERNAME");             // (Windows')
    snprintf(pBuf, *pSize, "%s", u ? u : "player");
    *pSize = (DWORD)strlen(pBuf) + 1;
    return TRUE;
}

HANDLE GetCurrentProcess(void) { return (HANDLE)(intptr_t)-1; }
DWORD  GetCurrentProcessId(void) { return (DWORD)getpid(); }
BOOL   SetPriorityClass(HANDLE, DWORD) { return TRUE; }
int    MulDiv(int a, int b, int c) { return c ? (int)(((long long)a * b + (c / 2)) / c) : -1; }

// The engine asks for Windows' version (dmloader.cpp, to pick DirectMusic's
// paths): Windows XP's numbers.
struct PlatOSVersionInfo {
    DWORD dwOSVersionInfoSize, dwMajorVersion, dwMinorVersion, dwBuildNumber, dwPlatformId;
    char  szCSDVersion[128];
};
extern "C" BOOL GetVersionExA(PlatOSVersionInfo* p)
{
    p->dwMajorVersion = 5;
    p->dwMinorVersion = 1;
    p->dwBuildNumber = 2600;
    p->dwPlatformId = 2;            // VER_PLATFORM_WIN32_NT
    p->szCSDVersion[0] = 0;
    return TRUE;
}

extern "C" HANDLE GetProcessHeap(void) { return (HANDLE)(intptr_t)1; }
extern "C" UINT   HeapCompact(HANDLE, DWORD) { return 0; }
extern "C" BOOL   IsBadReadPtr(const void* p, UINT_PTR) { return p == NULL; }

// The game's text is code page 1252; DirectMusic's names are 16-bit.
extern "C" int MultiByteToWideChar(unsigned int, unsigned int, const char* pIn, int nIn, unsigned short* pOut, int nOut)
{
    if (!pIn)
        return 0;
    int n = nIn < 0 ? (int)strlen(pIn) + 1 : nIn;
    if (!pOut || !nOut)
        return n;
    int i = 0;
    for (; i < n && i < nOut; i++)
        pOut[i] = (unsigned char)pIn[i];
    return i;
}

// ---- the registry and ini files ------------------------------------------------------------------------
//
// One store of "key path\\value name" -> (type, bytes), kept in nolf.reg
// beside the game, a line per value. The game writes its settings there
// (RegMgr) as Windows kept them under HKEY_LOCAL_MACHINE\\Software\\....

struct RegValue {
    DWORD nType;
    std::vector<BYTE> data;
};
static std::mutex s_RegLock;
static std::map<std::string, RegValue> s_Reg;        // "path\\name" (lower case) -> value
static std::map<std::string, std::string> s_RegCase; // lower case -> as written
static bool s_bRegLoaded;

struct PlatRegKey {
    std::string sPath;                      // lower case, no trailing '\\'
};

static std::string plat_Lower(const std::string& s)
{
    std::string r = s;
    for (size_t i = 0; i < r.size(); i++)
        r[i] = (char)tolower((unsigned char)r[i]);
    return r;
}

static std::string plat_RegFile() { return std::string(plat_GameDir()) + "/nolf.reg"; }

static void plat_RegLoad()
{
    if (s_bRegLoaded)
        return;
    s_bRegLoaded = true;
    FILE* f = fopen(plat_RegFile().c_str(), "r");
    if (!f)
        return;
    char line[4096];
    while (fgets(line, sizeof(line), f))
    {
        // <path>\t<type>\t<hex bytes>
        char* t1 = strchr(line, '\t');
        if (!t1)
            continue;
        *t1++ = 0;
        char* t2 = strchr(t1, '\t');
        if (!t2)
            continue;
        *t2++ = 0;
        RegValue v;
        v.nType = (DWORD)strtoul(t1, NULL, 10);
        for (char* p = t2; p[0] && p[1] && p[0] != '\n'; p += 2)
        {
            unsigned b;
            if (sscanf(p, "%2x", &b) != 1)
                break;
            v.data.push_back((BYTE)b);
        }
        s_Reg[plat_Lower(line)] = v;
        s_RegCase[plat_Lower(line)] = line;
    }
    fclose(f);
}

static void plat_RegSave()
{
    std::string tmp = plat_RegFile() + ".tmp";
    FILE* f = fopen(tmp.c_str(), "w");
    if (!f)
        return;
    for (std::map<std::string, RegValue>::iterator it = s_Reg.begin(); it != s_Reg.end(); ++it)
    {
        fprintf(f, "%s\t%u\t", s_RegCase[it->first].c_str(), (unsigned)it->second.nType);
        for (size_t i = 0; i < it->second.data.size(); i++)
            fprintf(f, "%02x", it->second.data[i]);
        fprintf(f, "\n");
    }
    fclose(f);
#ifdef _WIN32
    win_Replace(tmp.c_str(), plat_RegFile().c_str());    // (its rename doesn't)
#else
    rename(tmp.c_str(), plat_RegFile().c_str());
#endif
}

static std::string plat_RegRoot(HKEY h)
{
    switch ((uintptr_t)h)
    {
    case 0x80000000: return "HKEY_CLASSES_ROOT";
    case 0x80000001: return "HKEY_CURRENT_USER";
    case 0x80000002: return "HKEY_LOCAL_MACHINE";
    case 0x80000003: return "HKEY_USERS";
    default:         return ((PlatRegKey*)h)->sPath;
    }
}

static std::string plat_RegJoin(HKEY h, const char* pSub)
{
    std::string p = plat_RegRoot(h);
    if (pSub && *pSub)
    {
        std::string sub = pSub;
        while (!sub.empty() && sub[sub.size() - 1] == '\\')
            sub.erase(sub.size() - 1);
        p += "\\" + sub;
    }
    return p;
}

static bool plat_RegKeyExists(const std::string& lower)
{
    std::string prefix = lower + "\\";
    std::map<std::string, RegValue>::iterator it = s_Reg.lower_bound(prefix);
    return it != s_Reg.end() && it->first.compare(0, prefix.size(), prefix) == 0;
}

LONG RegCreateKeyEx(HKEY hKey, const char* pSub, DWORD, char*, DWORD, REGSAM, void*, PHKEY phResult, LPDWORD pDisp)
{
    std::lock_guard<std::mutex> lock(s_RegLock);
    plat_RegLoad();
    std::string path = plat_RegJoin(hKey, pSub);
    if (pDisp)
        *pDisp = plat_RegKeyExists(plat_Lower(path)) ? REG_OPENED_EXISTING_KEY : REG_CREATED_NEW_KEY;
    PlatRegKey* k = new PlatRegKey;
    k->sPath = path;
    *phResult = (HKEY)k;
    return ERROR_SUCCESS;
}

LONG RegCreateKey(HKEY hKey, const char* pSub, PHKEY phResult)
{
    return RegCreateKeyEx(hKey, pSub, 0, NULL, 0, KEY_ALL_ACCESS, NULL, phResult, NULL);
}

// Opening an existing key: one that holds a value or has subkeys that do.
// (Keys that were created and left empty are not kept.)
LONG RegOpenKeyEx(HKEY hKey, const char* pSub, DWORD, REGSAM, PHKEY phResult)
{
    std::lock_guard<std::mutex> lock(s_RegLock);
    plat_RegLoad();
    std::string path = plat_RegJoin(hKey, pSub);
    if (!plat_RegKeyExists(plat_Lower(path)))
        return ERROR_FILE_NOT_FOUND;
    PlatRegKey* k = new PlatRegKey;
    k->sPath = path;
    *phResult = (HKEY)k;
    return ERROR_SUCCESS;
}

LONG RegOpenKey(HKEY hKey, const char* pSub, PHKEY phResult) { return RegOpenKeyEx(hKey, pSub, 0, KEY_ALL_ACCESS, phResult); }

LONG RegCloseKey(HKEY hKey)
{
    if ((uintptr_t)hKey < 0x80000000u || (uintptr_t)hKey > 0x80000003u)
        delete (PlatRegKey*)hKey;
    return ERROR_SUCCESS;
}

LONG RegQueryValueEx(HKEY hKey, const char* pName, LPDWORD, LPDWORD pType, BYTE* pData, LPDWORD pcbData)
{
    std::lock_guard<std::mutex> lock(s_RegLock);
    plat_RegLoad();
    std::string k = plat_Lower(plat_RegRoot(hKey) + "\\" + (pName ? pName : ""));
    std::map<std::string, RegValue>::iterator it = s_Reg.find(k);
    if (it == s_Reg.end())
        return ERROR_FILE_NOT_FOUND;
    if (pType)
        *pType = it->second.nType;
    DWORD n = (DWORD)it->second.data.size();
    if (pData)
    {
        if (!pcbData || *pcbData < n)
        {
            if (pcbData)
                *pcbData = n;
            return ERROR_MORE_DATA;
        }
        if (n)
            memcpy(pData, &it->second.data[0], n);
    }
    if (pcbData)
        *pcbData = n;
    return ERROR_SUCCESS;
}

LONG RegSetValueEx(HKEY hKey, const char* pName, DWORD, DWORD nType, const BYTE* pData, DWORD cbData)
{
    std::lock_guard<std::mutex> lock(s_RegLock);
    plat_RegLoad();
    std::string path = plat_RegRoot(hKey) + "\\" + (pName ? pName : "");
    RegValue v;
    v.nType = nType;
    if (pData && cbData)
        v.data.assign(pData, pData + cbData);
    s_Reg[plat_Lower(path)] = v;
    s_RegCase[plat_Lower(path)] = path;
    plat_RegSave();
    return ERROR_SUCCESS;
}

LONG RegDeleteValue(HKEY hKey, const char* pName)
{
    std::lock_guard<std::mutex> lock(s_RegLock);
    plat_RegLoad();
    std::string k = plat_Lower(plat_RegRoot(hKey) + "\\" + (pName ? pName : ""));
    if (!s_Reg.erase(k))
        return ERROR_FILE_NOT_FOUND;
    s_RegCase.erase(k);
    plat_RegSave();
    return ERROR_SUCCESS;
}

LONG RegDeleteKey(HKEY hKey, const char* pSub)
{
    std::lock_guard<std::mutex> lock(s_RegLock);
    plat_RegLoad();
    std::string prefix = plat_Lower(plat_RegJoin(hKey, pSub)) + "\\";
    std::map<std::string, RegValue>::iterator it = s_Reg.lower_bound(prefix);
    while (it != s_Reg.end() && it->first.compare(0, prefix.size(), prefix) == 0)
    {
        s_RegCase.erase(it->first);
        s_Reg.erase(it++);
    }
    plat_RegSave();
    return ERROR_SUCCESS;
}

LONG RegEnumKeyEx(HKEY hKey, DWORD nIndex, char* pName, LPDWORD pcName, LPDWORD, char*, LPDWORD, FILETIME*)
{
    std::lock_guard<std::mutex> lock(s_RegLock);
    plat_RegLoad();
    std::string prefix = plat_Lower(plat_RegRoot(hKey)) + "\\";
    std::vector<std::string> subs;
    for (std::map<std::string, RegValue>::iterator it = s_Reg.lower_bound(prefix);
         it != s_Reg.end() && it->first.compare(0, prefix.size(), prefix) == 0; ++it)
    {
        std::string rest = s_RegCase[it->first].substr(prefix.size());
        size_t slash = rest.find('\\');
        if (slash == std::string::npos)
            continue;
        std::string sub = rest.substr(0, slash);
        if (subs.empty() || plat_Lower(subs.back()) != plat_Lower(sub))
            subs.push_back(sub);
    }
    if (nIndex >= subs.size())
        return ERROR_NO_MORE_ITEMS;
    snprintf(pName, *pcName, "%s", subs[nIndex].c_str());
    *pcName = (DWORD)strlen(pName);
    return ERROR_SUCCESS;
}

LONG RegEnumValue(HKEY hKey, DWORD nIndex, char* pName, LPDWORD pcName, LPDWORD, LPDWORD pType, BYTE* pData,
                  LPDWORD pcbData)
{
    std::string name;
    {
        std::lock_guard<std::mutex> lock(s_RegLock);
        plat_RegLoad();
        std::string prefix = plat_Lower(plat_RegRoot(hKey)) + "\\";
        DWORD n = 0;
        for (std::map<std::string, RegValue>::iterator it = s_Reg.lower_bound(prefix);
             it != s_Reg.end() && it->first.compare(0, prefix.size(), prefix) == 0; ++it)
        {
            std::string rest = s_RegCase[it->first].substr(prefix.size());
            if (rest.find('\\') != std::string::npos)
                continue;
            if (n++ == nIndex)
            {
                name = rest;
                break;
            }
        }
        if (name.empty() && n <= nIndex)
            return ERROR_NO_MORE_ITEMS;
    }
    snprintf(pName, *pcName, "%s", name.c_str());
    *pcName = (DWORD)strlen(pName);
    return RegQueryValueEx(hKey, name.c_str(), NULL, pType, pData, pcbData);
}

// Ini files: [section] key=value, matched without case.
static std::string plat_IniGet(const char* pFile, const char* pApp, const char* pKey, bool* pFound)
{
    *pFound = false;
    FILE* f = fopen(plat_Path(pFile).c_str(), "r");
    if (!f)
        return std::string();
    char line[2048];
    bool bInSection = false;
    std::string result;
    while (fgets(line, sizeof(line), f))
    {
        char* p = line;
        while (*p == ' ' || *p == '\t')
            p++;
        size_t n = strlen(p);
        while (n && (p[n - 1] == '\n' || p[n - 1] == '\r'))
            p[--n] = 0;
        if (*p == '[')
        {
            char* e = strchr(p, ']');
            if (e)
                *e = 0;
            bInSection = !strcasecmp(p + 1, pApp);
            continue;
        }
        char* eq = strchr(p, '=');
        if (!bInSection || !eq)
            continue;
        *eq = 0;
        if (!strcasecmp(p, pKey))
        {
            result = eq + 1;
            *pFound = true;
            break;
        }
    }
    fclose(f);
    return result;
}

DWORD GetPrivateProfileString(const char* pApp, const char* pKey, const char* pDefault, char* pOut, DWORD nSize,
                              const char* pFile)
{
    if (!pOut || !nSize)
        return 0;
    bool bFound = false;
    std::string v = pApp && pKey ? plat_IniGet(pFile, pApp, pKey, &bFound) : std::string();
    snprintf(pOut, nSize, "%s", bFound ? v.c_str() : (pDefault ? pDefault : ""));
    return (DWORD)strlen(pOut);
}

UINT GetPrivateProfileInt(const char* pApp, const char* pKey, int nDefault, const char* pFile)
{
    bool bFound = false;
    std::string v = plat_IniGet(pFile, pApp, pKey, &bFound);
    return bFound ? (UINT)atoi(v.c_str()) : (UINT)nDefault;
}

BOOL WritePrivateProfileString(const char* pApp, const char* pKey, const char* pValue, const char* pFile)
{
    std::string path = plat_Path(pFile);
    std::vector<std::string> lines;
    if (FILE* f = fopen(path.c_str(), "r"))
    {
        char line[2048];
        while (fgets(line, sizeof(line), f))
        {
            size_t n = strlen(line);
            while (n && (line[n - 1] == '\n' || line[n - 1] == '\r'))
                line[--n] = 0;
            lines.push_back(line);
        }
        fclose(f);
    }
    int nSection = -1, nKey = -1, nEnd = (int)lines.size();
    for (int i = 0; i < (int)lines.size(); i++)
    {
        const char* p = lines[i].c_str();
        if (*p == '[')
        {
            if (nSection >= 0 && nEnd == (int)lines.size())
                nEnd = i;
            std::string name = lines[i].substr(1, lines[i].find(']') - 1);
            if (!strcasecmp(name.c_str(), pApp))
                nSection = i, nEnd = (int)lines.size();
            continue;
        }
        if (nSection >= 0 && nEnd == (int)lines.size() && pKey)
        {
            size_t eq = lines[i].find('=');
            if (eq != std::string::npos && !strcasecmp(lines[i].substr(0, eq).c_str(), pKey))
                nKey = i;
        }
    }
    if (nSection < 0)
    {
        lines.push_back(std::string("[") + pApp + "]");
        nSection = (int)lines.size() - 1;
        nEnd = (int)lines.size();
    }
    if (pKey)
    {
        std::string kv = std::string(pKey) + "=" + (pValue ? pValue : "");
        if (nKey >= 0)
        {
            if (pValue)
                lines[nKey] = kv;
            else
                lines.erase(lines.begin() + nKey);
        }
        else if (pValue)
            lines.insert(lines.begin() + nEnd, kv);
    }
    FILE* f = fopen(path.c_str(), "w");
    if (!f)
        return FALSE;
    for (size_t i = 0; i < lines.size(); i++)
        fprintf(f, "%s\n", lines[i].c_str());
    fclose(f);
    plat_ForgetDir(path);
    return TRUE;
}
