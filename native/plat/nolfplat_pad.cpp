// nolfplat_pad.cpp -- the controller and the touch screen.
//
// The game has controller support of its own (src/modern/engine/p7_*,
// src/modern/cshell/p7_*), which reads the pad through XInput: this is an
// xinput1_4.dll with SDL's controllers behind it.
//
// The touch controls are that pad's as well: a stick under the left thumb
// and buttons under the right, laid over the picture, press what the pad's
// would, whatever the player has those bound to. Dragging elsewhere on the
// right looks around, as the mouse does. In the menus a finger is the
// mouse. They show once the screen is touched, and go when a controller is
// used. (NOLF_TOUCH=1 has them on a PC, with the mouse for a finger.)

#include "nolfplat.h"
#include "nolfplat_pad.h"
#include "nolfplat_vr.h"

#include <SDL.h>
#include <algorithm>
#include <atomic>
#include <math.h>
#include <mutex>
#include <sched.h>
#include <vector>

struct XPad {                       // XINPUT_GAMEPAD
    WORD  wButtons;
    BYTE  bLT, bRT;
    SHORT lx, ly, rx, ry;
};
struct XState { DWORD nPacket; XPad pad; };

enum {
    X_UP = 1, X_DOWN = 2, X_LEFT = 4, X_RIGHT = 8, X_START = 0x10, X_BACK = 0x20, X_LS = 0x40, X_RS = 0x80,
    X_LB = 0x100, X_RB = 0x200, X_M1 = 0x400, X_M2 = 0x800, X_A = 0x1000, X_B = 0x2000, X_X = 0x4000, X_Y = 0x8000,
    T_LT = 0x10000, T_RT = 0x20000          // the triggers, for the touch buttons
};

static std::vector<SDL_GameController*> s_Pads;    // every one there is: they press together
static bool s_bInPlay;                      // a level, not a menu (the game says)
static bool s_bTouch;                       // the touch controls show
static bool s_bPadUsed;                     // a controller was: then a touch does not bring them up
#ifdef __ANDROID__
void plat_PanelPlay(bool bOn);              // nolfplat_panel.cpp
void plat_AppRumble(int nHeavy, int nLight, int nMs);
#endif
static std::atomic<Uint32> s_nPadTime;      // when a controller was last used; 0: never
static std::atomic<Uint32> s_nStickTime;    // when the right stick was last pushed; 0: never

// What the readout says (plat_Readout): what moves the view, and from where.
static struct {
    XPad  pad;
    int   nMouseX, nMouseY, nTurnX, nTurnY;
    int   nKeys;
    bool  bIgnored;
    char  Key[96];                  // the last key, and the device it came from
} s_Seen;
static std::mutex s_SeenLock;

#ifdef __ANDROID__
// The sticks and triggers as Android gives them, from NolfActivity: SDL
// goes by the axes' order, which is wrong where a controller has more of
// them than it knows what to do with. -1..1 (down positive), 0..1.
#include <jni.h>
static std::mutex s_AxesLock;
static float s_Axes[6];             // lx, ly, rx, ry, lt, rt
extern "C" JNIEXPORT void JNICALL Java_org_nolf_game_NolfActivity_nativeSticks(JNIEnv*, jclass, jfloat lx, jfloat ly,
    jfloat rx, jfloat ry, jfloat lt, jfloat rt)
{
    std::lock_guard<std::mutex> lock(s_AxesLock);
    const float v[6] = { lx, ly, rx, ry, lt, rt };
    memcpy(s_Axes, v, sizeof(v));
    if (fabsf(rx) > .15f || fabsf(ry) > .15f)
        s_nStickTime = SDL_GetTicks() | 1;
}
// A key, as text, for the readout.
extern "C" JNIEXPORT void JNICALL Java_org_nolf_game_NolfActivity_nativeKey(JNIEnv* env, jclass, jstring s)
{
    const char* p = env->GetStringUTFChars(s, NULL);
    std::lock_guard<std::mutex> lock(s_SeenLock);
    snprintf(s_Seen.Key, sizeof(s_Seen.Key), "%s", p);
    env->ReleaseStringUTFChars(s, p);
}
static std::atomic<int> s_nBack;            // the buttons on the back that are down, X_M1 | X_M2 (M-P7-18)
extern "C" JNIEXPORT void JNICALL Java_org_nolf_game_NolfActivity_nativeBack(JNIEnv*, jclass, jint nWhich, jboolean bDown)
{
    int n = nWhich ? X_M2 : X_M1;
    if (bDown)
    {
        s_nBack |= n;
        s_nPadTime = SDL_GetTicks() | 1;
    }
    else
        s_nBack &= ~n;
}
extern "C" JNIEXPORT void JNICALL Java_org_nolf_game_NolfActivity_nativeLog(JNIEnv* env, jclass, jstring s)
{
    const char* p = env->GetStringUTFChars(s, NULL);
    plat_Log("nolf: %s", p);
    env->ReleaseStringUTFChars(s, p);
}
#endif

// ---- the gyroscope -----------------------------------------------------------------------------------
//
// How far the handheld was turned since the game last asked (Gyro.java), in
// radians, right and down positive. What came while it did not ask, in a
// menu or a scene, is forgotten. On a PC, for tests: NOLF_GYRO=<file> with
// how fast it turns, a second.

static std::mutex s_GyroLock;
static float s_fGyroRight, s_fGyroDown;
#ifdef __ANDROID__
extern "C" JNIEXPORT void JNICALL Java_org_nolf_game_NolfActivity_nativeGyro(JNIEnv*, jclass, jfloat fRight, jfloat fDown)
{
    std::lock_guard<std::mutex> lock(s_GyroLock);
    s_fGyroRight += fRight;
    s_fGyroDown += fDown;
}
#endif

extern "C" void plat_TakeGyro(float* pRight, float* pDown)
{
    static Uint32 s_nLast;
    Uint32 nNow = SDL_GetTicks(), nSince = nNow - s_nLast;
    s_nLast = nNow;
    std::lock_guard<std::mutex> lock(s_GyroLock);
#ifndef __ANDROID__
    static const char* s_pFile = getenv("NOLF_GYRO");
    if (s_pFile)
        if (FILE* f = fopen(s_pFile, "r"))
        {
            float r = 0, d = 0;
            if (fscanf(f, "%f %f", &r, &d) == 2)
                s_fGyroRight = r * nSince / 1000, s_fGyroDown = d * nSince / 1000;
            fclose(f);
        }
#endif
    bool bFresh = nSince < 250;
    *pRight = bFresh ? s_fGyroRight : 0;
    *pDown = bFresh ? s_fGyroDown : 0;
    s_fGyroRight = s_fGyroDown = 0;
}

// ---- the controller -------------------------------------------------------------------------------

static void OpenPads()
{
    for (int i = 0; i < SDL_NumJoysticks(); i++)
        if (SDL_IsGameController(i))
        {
            SDL_GameController* p = SDL_GameControllerOpen(i);  // (the same one again, if it is open)
            if (!p)
                continue;
            bool bNew = true;
            for (SDL_GameController* o : s_Pads)
                bNew &= o != p;
            if (!bNew)
            {
                SDL_GameControllerClose(p);
                continue;
            }
            s_Pads.push_back(p);
            plat_Log("nolf: controller: %s", SDL_GameControllerName(p));
        }
}

static bool ReadPad(XPad* p)
{
    static const struct { SDL_GameControllerButton b; WORD x; } s_Map[] = {
        { SDL_CONTROLLER_BUTTON_A, X_A }, { SDL_CONTROLLER_BUTTON_B, X_B }, { SDL_CONTROLLER_BUTTON_X, X_X },
        { SDL_CONTROLLER_BUTTON_Y, X_Y }, { SDL_CONTROLLER_BUTTON_BACK, X_BACK },
        { SDL_CONTROLLER_BUTTON_START, X_START }, { SDL_CONTROLLER_BUTTON_LEFTSTICK, X_LS },
        { SDL_CONTROLLER_BUTTON_RIGHTSTICK, X_RS }, { SDL_CONTROLLER_BUTTON_LEFTSHOULDER, X_LB },
        { SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, X_RB }, { SDL_CONTROLLER_BUTTON_DPAD_UP, X_UP },
        { SDL_CONTROLLER_BUTTON_DPAD_DOWN, X_DOWN }, { SDL_CONTROLLER_BUTTON_DPAD_LEFT, X_LEFT },
        { SDL_CONTROLLER_BUTTON_DPAD_RIGHT, X_RIGHT },
        // (a pad's own paddles, where SDL knows them: the left hand's, the right's)
        { SDL_CONTROLLER_BUTTON_PADDLE2, X_M1 }, { SDL_CONTROLLER_BUTTON_PADDLE4, X_M1 },
        { SDL_CONTROLLER_BUTTON_PADDLE1, X_M2 }, { SDL_CONTROLLER_BUTTON_PADDLE3, X_M2 },
    };
    memset(p, 0, sizeof(*p));
    if (s_Pads.empty())
        return false;
    for (const auto& m : s_Map)
        for (SDL_GameController* o : s_Pads)
            if (SDL_GameControllerGetButton(o, m.b))
                p->wButtons |= m.x;
    auto Axis = [](SDL_GameControllerAxis a) {      // the one pushed farthest
        int v = 0;
        for (SDL_GameController* o : s_Pads)
        {
            int n = SDL_GameControllerGetAxis(o, a);
            if (abs(n) > abs(v))
                v = n;
        }
        return v;
    };
    // XInput's up is positive, SDL's negative
    auto Flip = [](int v) { return (SHORT)(v == -32768 ? 32767 : -v); };
    p->lx = (SHORT)Axis(SDL_CONTROLLER_AXIS_LEFTX);
    p->ly = Flip(Axis(SDL_CONTROLLER_AXIS_LEFTY));
    p->rx = (SHORT)Axis(SDL_CONTROLLER_AXIS_RIGHTX);
    p->ry = Flip(Axis(SDL_CONTROLLER_AXIS_RIGHTY));
    p->bLT = (BYTE)(Axis(SDL_CONTROLLER_AXIS_TRIGGERLEFT) >> 7);
    p->bRT = (BYTE)(Axis(SDL_CONTROLLER_AXIS_TRIGGERRIGHT) >> 7);
#ifdef __ANDROID__
    p->wButtons |= (WORD)s_nBack;
    {
        std::lock_guard<std::mutex> lock(s_AxesLock);
        auto S = [](float f) { return (SHORT)((f < -1 ? -1 : f > 1 ? 1 : f) * 32767); };
        auto T = [](float f) { return (BYTE)((f < 0 ? 0 : f > 1 ? 1 : f) * 255); };
        p->lx = S(s_Axes[0]), p->ly = S(-s_Axes[1]), p->rx = S(s_Axes[2]), p->ry = S(-s_Axes[3]);
        // a pad with no trigger axes has them as buttons, which SDL reads
        bool bButtonL = false, bButtonR = false;
        for (SDL_GameController* o : s_Pads)
        {
            SDL_Joystick* j = SDL_GameControllerGetJoystick(o);
            bButtonL |= SDL_JoystickGetButton(j, 15) != 0;      // KEYCODE_BUTTON_L2, R2 (SDL_sysjoystick.c)
            bButtonR |= SDL_JoystickGetButton(j, 16) != 0;
        }
        p->bLT = bButtonL ? 255 : T(s_Axes[4]);
        p->bRT = bButtonR ? 255 : T(s_Axes[5]);
    }
#else
    if (abs(p->rx) > 5000 || abs(p->ry) > 5000)
        s_nStickTime = SDL_GetTicks() | 1;
#endif
    return true;
}

// ---- rumble ----------------------------------------------------------------------------------------------
//
// The heavy motor and the light one, 0..1000, for so long (p7_rumble.cpp). A
// light one does not cut short a heavier one that is still going. SDL has
// none for Android's controllers: there it is the app's (Rumble.java).

extern "C" void plat_Rumble(int nHeavy, int nLight, int nMs)
{
    static Uint32 s_nEnd;
    static int s_nStrong;
    Uint32 nNow = SDL_GetTicks();
    int nStrong = std::max(nHeavy, nLight), nLeft = (int)(s_nEnd - nNow);

    if (!s_bInPlay || nMs <= 0 || nStrong <= 0 || (nLeft > 0 && nLeft < 2000 && nStrong < s_nStrong && nLeft * 2 > nMs))
        return;
    s_nEnd = nNow + nMs;
    s_nStrong = nStrong;
#ifdef __ANDROID__
    plat_AppRumble(nHeavy, nLight, nMs);
#else
    if (vr_Running())
    {
        vr_Rumble(nHeavy, nLight, nMs);
        return;
    }
    // not one that lies on the desk while the keyboard plays
    if (!s_nPadTime || nNow - s_nPadTime > 30000)
        return;
    for (SDL_GameController* o : s_Pads)
        SDL_GameControllerRumble(o, (Uint16)(std::min(nHeavy, 1000) * 65535 / 1000), (Uint16)(std::min(nLight, 1000) * 65535 / 1000), nMs);
#endif
}

// ---- the touch controls -----------------------------------------------------------------------------

// Places and sizes in tenths of the screen's height, from the right edge
// (negative x: from the left) and the bottom (negative y: from the top).
struct TouchButton {
    const char* pLabel;
    float x, y, r;
    int   nPad;
    bool  bLatch;                   // stays down until pressed again
};
static const TouchButton s_Buttons[] = {
    { "FIRE", 1.7f, 3.1f, 1.05f, T_RT, false },   { "JUMP", 3.8f, 1.3f, 0.80f, X_A, false },
    { "DUCK", 1.5f, 1.1f, 0.70f, X_B, true },     { "USE", 4.0f, 3.3f, 0.75f, X_X, false },
    { "LOAD", 3.0f, 5.0f, 0.65f, X_Y, false },    { "ZOOM", 1.2f, 5.2f, 0.65f, T_LT, false },
    { "WPN+", 1.0f, 6.8f, 0.55f, X_RB, false },   { "WPN-", 2.4f, 6.8f, 0.55f, X_LB, false },
    { "MENU", 0.9f, -0.8f, 0.55f, X_START, false }, { "GOALS", 2.3f, -0.8f, 0.55f, X_BACK, false },
    { "LIGHT", 3.7f, -0.8f, 0.55f, X_LEFT, false }, { "AMMO", 5.1f, -0.8f, 0.55f, X_UP, false },
    { "<LEAN", -1.3f, 6.2f, 0.65f, X_LS, false }, { "LEAN>", -3.3f, 6.2f, 0.65f, X_RS, false },
    { "SLOW", 5.6f, 1.6f, 0.65f, X_RIGHT, false },
};
static const int NUM_BUTTONS = sizeof(s_Buttons) / sizeof(s_Buttons[0]);
static const float STICK_X = 2.3f, STICK_Y = 3.2f, STICK_R = 1.5f;

enum { F_STICK = -1, F_LOOK = -2, F_MENU = -3 };
struct Finger {
    SDL_FingerID id;
    int   nWhat;                    // a button, or the above
    float x, y, x0, y0;             // tenths of the height, from the top left
};
static std::vector<Finger> s_Fingers;
static int   s_nLatched;            // bits of s_Buttons
static DWORD s_nTapped[NUM_BUTTONS]; // until when a tap counts: it may be shorter than a frame
static float s_fStickX, s_fStickY;  // -1..1, y down
static float s_fRestX, s_fRestY;    // what is left of a pixel, looking around

static void WindowSize(int* w, int* h)
{
    *w = 1280, *h = 720;
    if (plat_SDLWindow())
        SDL_GetWindowSize(plat_SDLWindow(), w, h);
    if (*h < 1)
        *h = 1;
}

static void Place(const TouchButton& b, float fWide, float* x, float* y)
{
    *x = b.x < 0 ? -b.x : fWide - b.x;
    *y = b.y < 0 ? -b.y : 10 - b.y;
}

static void Release()
{
    s_Fingers.clear();
    s_nLatched = 0;
    memset(s_nTapped, 0, sizeof(s_nTapped));
    s_fStickX = s_fStickY = 0;
}

static void ReadTouch(XPad* p)
{
    int n = 0;
    for (const Finger& f : s_Fingers)
        if (f.nWhat >= 0 && !s_Buttons[f.nWhat].bLatch)
            n |= s_Buttons[f.nWhat].nPad;
    for (int i = 0; i < NUM_BUTTONS; i++)
        if (s_nLatched & 1 << i || (!s_Buttons[i].bLatch && (int)(s_nTapped[i] - GetTickCount()) > 0))
            n |= s_Buttons[i].nPad;
    p->wButtons |= (WORD)n;
    if (n & T_LT)
        p->bLT = 255;
    if (n & T_RT)
        p->bRT = 255;
    if (s_fStickX || s_fStickY)
    {
        p->lx = (SHORT)(s_fStickX * 32767);
        p->ly = (SHORT)(-s_fStickY * 32767);
    }
}

static void Touch(const SDL_TouchFingerEvent& t)
{
    int w, h;
    WindowSize(&w, &h);
    float fWide = 10.0f * w / h, x = t.x * fWide, y = t.y * 10;
    size_t i = 0;
    while (i < s_Fingers.size() && s_Fingers[i].id != t.fingerId)
        i++;
    if (t.type == SDL_FINGERDOWN)
    {
        Finger f = { t.fingerId, F_LOOK, x, y, x, y };
        if (!s_bInPlay)
        {
            if (!s_Fingers.empty())
                return;
            f.nWhat = F_MENU;
            plat_FingerMouse((int)(t.x * w), (int)(t.y * h), 1);
        }
        else if (!s_bTouch && s_bPadUsed && !s_Pads.empty())
            return;                 // the controller is in the hands that touched
        else if (!s_bTouch)
            s_bTouch = true;        // the first touch only brings them up
        else
        {
            float fBest = 1.25f;    // of its radius: a finger is wide
            for (int b = 0; b < NUM_BUTTONS; b++)
            {
                float bx, by;
                Place(s_Buttons[b], fWide, &bx, &by);
                float d = hypotf(x - bx, y - by) / s_Buttons[b].r;
                if (d < fBest)
                {
                    fBest = d;
                    f.nWhat = b;
                }
            }
            if (f.nWhat >= 0)
                s_nTapped[f.nWhat] = GetTickCount() + 80;
            if (f.nWhat >= 0 && s_Buttons[f.nWhat].bLatch)
                s_nLatched ^= 1 << f.nWhat;
            else if (f.nWhat == F_LOOK && x < fWide * 0.4f && y > 3)
            {
                f.nWhat = F_STICK;
                for (const Finger& o : s_Fingers)
                    if (o.nWhat == F_STICK)
                        f.nWhat = F_LOOK;
            }
        }
        if (i == s_Fingers.size())
            s_Fingers.push_back(f);
        else
            s_Fingers[i] = f;
        return;
    }
    if (i == s_Fingers.size())
        return;
    Finger& f = s_Fingers[i];
    if (f.nWhat == F_MENU)
        plat_FingerMouse((int)(t.x * w), (int)(t.y * h), t.type == SDL_FINGERUP ? -1 : 0);
    else if (f.nWhat == F_STICK)
    {
        // from where the thumb came down; the whole way is the stick's radius
        float dx = (x - f.x0) / STICK_R, dy = (y - f.y0) / STICK_R, d = hypotf(dx, dy);
        if (d > 1)
            dx /= d, dy /= d;
        s_fStickX = dx;
        s_fStickY = dy;
    }
    else                            // looking; a held button's finger can as well
    {
        s_fRestX += (x - f.x) * 95;
        s_fRestY += (y - f.y) * 95;
        int dx = (int)s_fRestX, dy = (int)s_fRestY;
        s_fRestX -= dx;
        s_fRestY -= dy;
        plat_MouseLook(dx, dy);
    }
    f.x = x;
    f.y = y;
    if (t.type == SDL_FINGERUP)
    {
        if (f.nWhat == F_STICK)
            s_fStickX = s_fStickY = 0;
        s_Fingers.erase(s_Fingers.begin() + i);
    }
}

// ---- drawing them -------------------------------------------------------------------------------------

// Letters five wide and seven high, a row a byte.
static const struct { char c; BYTE rows[7]; } s_Font[] = {
    { 'A', { 14, 17, 17, 31, 17, 17, 17 } }, { 'B', { 30, 17, 17, 30, 17, 17, 30 } },
    { 'C', { 14, 17, 16, 16, 16, 17, 14 } }, { 'D', { 30, 17, 17, 17, 17, 17, 30 } },
    { 'E', { 31, 16, 16, 30, 16, 16, 31 } }, { 'F', { 31, 16, 16, 30, 16, 16, 16 } },
    { 'G', { 14, 17, 16, 23, 17, 17, 15 } }, { 'H', { 17, 17, 17, 31, 17, 17, 17 } },
    { 'I', { 14, 4, 4, 4, 4, 4, 14 } },      { 'J', { 7, 2, 2, 2, 2, 18, 12 } },
    { 'K', { 17, 18, 20, 24, 20, 18, 17 } }, { 'L', { 16, 16, 16, 16, 16, 16, 31 } },
    { 'M', { 17, 27, 21, 21, 17, 17, 17 } }, { 'N', { 17, 25, 21, 19, 17, 17, 17 } },
    { 'O', { 14, 17, 17, 17, 17, 17, 14 } }, { 'P', { 30, 17, 17, 30, 16, 16, 16 } },
    { 'Q', { 14, 17, 17, 17, 21, 18, 13 } }, { 'R', { 30, 17, 17, 30, 20, 18, 17 } },
    { 'S', { 15, 16, 16, 14, 1, 1, 30 } },   { 'T', { 31, 4, 4, 4, 4, 4, 4 } },
    { 'U', { 17, 17, 17, 17, 17, 17, 14 } }, { 'V', { 17, 17, 17, 17, 17, 10, 4 } },
    { 'W', { 17, 17, 17, 21, 21, 27, 17 } }, { 'X', { 17, 17, 10, 4, 10, 17, 17 } },
    { 'Y', { 17, 17, 10, 4, 4, 4, 4 } },     { 'Z', { 31, 1, 2, 4, 8, 16, 31 } },
    { '0', { 14, 17, 19, 21, 25, 17, 14 } }, { '1', { 4, 12, 4, 4, 4, 4, 14 } },
    { '2', { 14, 17, 1, 6, 8, 16, 31 } },    { '3', { 30, 1, 1, 14, 1, 1, 30 } },
    { '4', { 2, 6, 10, 18, 31, 2, 2 } },     { '5', { 31, 16, 30, 1, 1, 17, 14 } },
    { '6', { 6, 8, 16, 30, 17, 17, 14 } },   { '7', { 31, 1, 2, 4, 8, 8, 8 } },
    { '8', { 14, 17, 17, 14, 17, 17, 14 } }, { '9', { 14, 17, 17, 15, 1, 2, 12 } },
    { '+', { 0, 4, 4, 31, 4, 4, 0 } },       { '-', { 0, 0, 0, 31, 0, 0, 0 } },
    { '.', { 0, 0, 0, 0, 0, 12, 12 } },      { ',', { 0, 0, 0, 0, 12, 4, 8 } },
    { ':', { 0, 12, 12, 0, 12, 12, 0 } },
    { '<', { 2, 4, 8, 16, 8, 4, 2 } },       { '>', { 8, 4, 2, 1, 2, 4, 8 } },
    { '_', { 0, 0, 0, 0, 0, 0, 31 } },       { '/', { 1, 1, 2, 4, 8, 16, 16 } },
};

static std::vector<PlatOverlayVertex> s_Verts;
static float s_fScaleX, s_fScaleY;

static void Vertex(float x, float y, float a)
{
    PlatOverlayVertex v = { x * s_fScaleX - 1, 1 - y * s_fScaleY, a };
    s_Verts.push_back(v);
}
static void Ring(float x, float y, float r0, float r1, float a)
{
    const int N = 40;
    for (int i = 0; i < N; i++)
    {
        float c0 = cosf(6.2831853f * i / N), s0 = sinf(6.2831853f * i / N);
        float c1 = cosf(6.2831853f * (i + 1) / N), s1 = sinf(6.2831853f * (i + 1) / N);
        Vertex(x + c0 * r0, y + s0 * r0, a), Vertex(x + c0 * r1, y + s0 * r1, a), Vertex(x + c1 * r1, y + s1 * r1, a);
        Vertex(x + c0 * r0, y + s0 * r0, a), Vertex(x + c1 * r1, y + s1 * r1, a), Vertex(x + c1 * r0, y + s1 * r0, a);
    }
}
static void Text(const char* p, float x, float y, float s, float a)
{
    for (; *p; p++, x += 6 * s)
        for (const auto& g : s_Font)
            if (g.c == (*p >= 'a' && *p <= 'z' ? *p - 32 : *p))
                for (int r = 0; r < 7; r++)
                    for (int c = 0; c < 5; c++)
                        if (g.rows[r] & 16 >> c)
                        {
                            int n = c;              // a run of them is one rectangle
                            while (n < 4 && g.rows[r] & 16 >> (n + 1))
                                n++;
                            float l = x + c * s, t = y + r * s, w = (n - c + 1) * s;
                            Vertex(l, t, a), Vertex(l + w, t, a), Vertex(l + w, t + s, a);
                            Vertex(l, t, a), Vertex(l + w, t + s, a), Vertex(l, t + s, a);
                            c = n;
                        }
}
static void Label(const char* p, float x, float y, float fWidth)
{
    int n = (int)strlen(p);
    float s = fWidth / (n * 6 - 1);
    if (s > 0.075f)
        s = 0.075f;
    Text(p, x - (n * 6 - 1) * s / 2, y - 3.5f * s, s, .8f);
}

// What the game reads and from where, written over the picture: a picture or
// a film of it says what is wrong with a controller nobody here has.
// NOLF_READOUT: 1 what a frame takes, 2 the controller as well.
static int ReadoutKind()
{
    static const char* p = getenv("NOLF_READOUT");
    static const int s_n = p ? atoi(p) : 0;
    return s_n;
}
static bool ReadoutOn() { return ReadoutKind() != 0; }

// The frames of the last half second, averaged; and now and then in the log.
static struct { PlatFrameStats Sum, Mean; int n; float fWorst, fWorstShown; char Core[40]; } s_Stats;

// The processor's core this runs on, and its clock now.
static void WhichCore(char* p, size_t n)
{
    int nCore = sched_getcpu();
    long nKHz = 0;
    char b[80];
    snprintf(b, sizeof(b), "/sys/devices/system/cpu/cpu%d/cpufreq/scaling_cur_freq", nCore);
    if (FILE* f = fopen(b, "r"))
    {
        if (fscanf(f, "%ld", &nKHz) != 1)
            nKHz = 0;
        fclose(f);
    }
    snprintf(p, n, "CORE %d AT %ld MHZ", nCore, nKHz / 1000);
}

void plat_FrameStats(const PlatFrameStats* p)
{
#ifdef __ANDROID__
    if (!ReadoutOn())
        return;
#endif
    PlatFrameStats& s = s_Stats.Sum;
    s.nDraws += p->nDraws, s.nPrims += p->nPrims, s.nTris += p->nTris, s.nUploads += p->nUploads;
    s.fFrame += p->fFrame, s.fUpload += p->fUpload, s.fDraw += p->fDraw, s.fTexture += p->fTexture;
    s.fShow += p->fShow, s.fSwap += p->fSwap;
    if (p->fFrame > s_Stats.fWorst)
        s_Stats.fWorst = p->fFrame;
    s_Stats.n++;
    if (s.fFrame < 500)
        return;
    PlatFrameStats& m = s_Stats.Mean;
    int n = s_Stats.n;
    m = *p;
    m.nDraws = s.nDraws / n, m.nPrims = s.nPrims / n, m.nTris = s.nTris / n, m.nUploads = s.nUploads / n;
    m.fFrame = s.fFrame / n, m.fUpload = s.fUpload / n, m.fDraw = s.fDraw / n, m.fTexture = s.fTexture / n;
    m.fShow = s.fShow / n, m.fSwap = s.fSwap / n;
    s_Stats.fWorstShown = s_Stats.fWorst;
    s_Stats.fWorst = 0;
    s_Stats.n = 0;
    memset(&s, 0, sizeof(s));
    float fSlept = plat_fSlept / n, fEvents = plat_fEvents / n;
    plat_fSlept = plat_fEvents = 0;
    WhichCore(s_Stats.Core, sizeof(s_Stats.Core));
    static int s_nTimes, s_nLogged;
    if (s_bInPlay && s_nTimes++ % 20 == 10 && s_nLogged++ < 100)
        plat_Log("nolf: frame %.1f ms (worst %.1f): game %.1f (waiting %.1f, events %.1f), vertices %.1f, draws %.1f, textures %.1f, showing %.1f, "
            "screen %.1f; %d draws of %d, %d triangles, %d texture changes, %dx%d, %d samples, %s", m.fFrame,
            s_Stats.fWorstShown, m.fFrame - m.fUpload - m.fDraw - m.fTexture - m.fShow - m.fSwap, fSlept, fEvents, m.fUpload, m.fDraw,
            m.fTexture, m.fShow, m.fSwap, m.nDraws, m.nPrims, m.nTris, m.nUploads, m.nWidth, m.nHeight, m.nSamples,
            s_Stats.Core);
}

static void Readout()
{
    char b[8][160];
    int n = 0;
    std::lock_guard<std::mutex> lock(s_SeenLock);
    const XPad& p = s_Seen.pad;
    if (ReadoutKind() > 1)
    {
        snprintf(b[n++], 160, "LEFT STICK %+.2f %+.2f   RIGHT STICK %+.2f %+.2f", p.lx / 32767.0, -p.ly / 32767.0,
            p.rx / 32767.0, -p.ry / 32767.0);
        snprintf(b[n++], 160, "MOUSE %+d %+d %s   VIEW %+d %+d", s_Seen.nMouseX, s_Seen.nMouseY,
            SDL_GetRelativeMouseMode() ? "HELD" : "FREE", s_Seen.nTurnX, s_Seen.nTurnY);
        int k = s_Seen.nKeys;
        snprintf(b[n++], 160, "TURN KEYS%s%s%s%s%s%s", k & 1 ? " LEFT" : "", k & 2 ? " RIGHT" : "", k & 4 ? " UP" : "",
            k & 8 ? " DOWN" : "", k ? "" : " NONE", k && s_Seen.bIgnored ? " : IGNORED" : "");
        snprintf(b[n++], 160, "FINGERS %d   LAST KEY %s", (int)s_Fingers.size(), s_Seen.Key[0] ? s_Seen.Key : "NONE");
    }
    const PlatFrameStats& m = s_Stats.Mean;
    snprintf(b[n++], 160, "%.0f FPS   FRAME %.1f   WORST %.1f   GAME %.1f   SCREEN %.1f", m.fFrame > 0 ? 1000 / m.fFrame : 0.0f,
        m.fFrame, s_Stats.fWorstShown, m.fFrame - m.fUpload - m.fDraw - m.fTexture - m.fShow - m.fSwap, m.fSwap);
    snprintf(b[n++], 160, "VERTICES %.1f   DRAWS %.1f   TEXTURES %.1f   SHOWING %.1f", m.fUpload, m.fDraw, m.fTexture, m.fShow);
    snprintf(b[n++], 160, "%d DRAWS OF %d   %d TRIANGLES   %dX%d X%d   %s", m.nDraws, m.nPrims, m.nTris, m.nWidth, m.nHeight,
        m.nSamples, s_Stats.Core);
    size_t nLong = 0;
    for (int i = 0; i < n; i++)
        nLong = std::max(nLong, strlen(b[i]));
    float l = 5.1f, t = 0.04f, r = 5.25f + nLong * 0.18f, u = 0.12f + n * 0.29f;
    Vertex(l, t, -.55f), Vertex(r, t, -.55f), Vertex(r, u, -.55f);
    Vertex(l, t, -.55f), Vertex(r, u, -.55f), Vertex(l, u, -.55f);
    for (int i = 0; i < n; i++)
        Text(b[i], 5.2f, 0.12f + i * 0.29f, 0.03f, .9f);     // (clear of the messages and the subtitles)
}

// What Monolith's licence for the game's source asks of anything made with it,
// on the opening screen for a while (src/MONOLITH-README.txt, section IV).
static bool Notice()
{
    static Uint32 s_nFirst;
    if (!s_nFirst)
        s_nFirst = SDL_GetTicks() | 1;
    if (s_bInPlay || SDL_GetTicks() - s_nFirst > 15000)
        return false;
    static const char* const s_Lines[] = {
        "THIS ADD-ON IS NOT MADE BY OR SUPPORTED BY MONOLITH PRODUCTIONS,",
        "OR ANY OF ITS AFFILIATES AND SUBSIDIARIES.",
    };
    const float s = 0.03f, fMiddle = 1 / s_fScaleX;
    Vertex(0, 9.1f, -.6f), Vertex(2 * fMiddle, 9.1f, -.6f), Vertex(2 * fMiddle, 10, -.6f);
    Vertex(0, 9.1f, -.6f), Vertex(2 * fMiddle, 10, -.6f), Vertex(0, 10, -.6f);
    for (int i = 0; i < 2; i++)
        Text(s_Lines[i], fMiddle - strlen(s_Lines[i]) * 3 * s, 9.2f + i * 0.35f, s, .85f);
    return true;
}

int plat_TouchOverlay(int w, int h, const PlatOverlayVertex** ppVerts)
{
    if (w > 0 && h > 0 && !s_bInPlay)
    {
        s_fScaleX = 2 * h / (10.0f * w);
        s_fScaleY = 0.2f;
        s_Verts.clear();
        if (!Notice())
            return 0;
        *ppVerts = s_Verts.data();
        return (int)s_Verts.size();
    }
    if (!(s_bTouch || ReadoutOn()) || !s_bInPlay || w <= 0 || h <= 0)
        return 0;
    float fWide = 10.0f * w / h;
    s_fScaleX = 2 / fWide;
    s_fScaleY = 0.2f;
    s_Verts.clear();
    if (ReadoutOn())
        Readout();
    if (!s_bTouch)
    {
        *ppVerts = s_Verts.data();
        return (int)s_Verts.size();
    }
    float x = STICK_X, y = 10 - STICK_Y;
    int nDown = s_nLatched;
    for (const Finger& f : s_Fingers)
        if (f.nWhat == F_STICK)
            x = f.x0, y = f.y0;
        else if (f.nWhat >= 0)
            nDown |= 1 << f.nWhat;
    Ring(x, y, STICK_R - 0.06f, STICK_R, .35f);
    Ring(x + s_fStickX * STICK_R, y + s_fStickY * STICK_R, 0, 0.6f, .3f);
    for (int i = 0; i < NUM_BUTTONS; i++)
    {
        const TouchButton& b = s_Buttons[i];
        Place(b, fWide, &x, &y);
        Ring(x, y, 0, b.r, nDown & 1 << i ? .45f : .12f);
        Ring(x, y, b.r - 0.05f, b.r, .45f);
        Label(b.pLabel, x, y, b.r * 1.5f);
    }
    *ppVerts = s_Verts.data();
    return (int)s_Verts.size();
}

// ---- the events, and what the game asks -----------------------------------------------------------------

static void OnEvent(const void* p)
{
    const SDL_Event& e = *(const SDL_Event*)p;
    switch (e.type)
    {
    case SDL_CONTROLLERDEVICEADDED:
        OpenPads();
        break;
    case SDL_CONTROLLERDEVICEREMOVED:
        for (size_t i = s_Pads.size(); i-- > 0;)
            if (!SDL_GameControllerGetAttached(s_Pads[i]))
            {
                SDL_GameControllerClose(s_Pads[i]);
                s_Pads.erase(s_Pads.begin() + i);
            }
        break;
    case SDL_CONTROLLERAXISMOTION:
        if (abs(e.caxis.value) < 12000)
            break;
        // fall through
    case SDL_CONTROLLERBUTTONDOWN:
        if (s_bTouch)
            Release();
        s_bTouch = false;
        s_bPadUsed = true;
        s_nPadTime = SDL_GetTicks() | 1;
        break;
    case SDL_FINGERDOWN:
    case SDL_FINGERMOTION:
    case SDL_FINGERUP:
        Touch(e.tfinger);
        break;
    case SDL_MOUSEBUTTONDOWN:
    case SDL_MOUSEBUTTONUP:
    case SDL_MOUSEMOTION:
        if (plat_MouseIsFinger())
        {
            int w, h;
            WindowSize(&w, &h);
            SDL_TouchFingerEvent t;
            memset(&t, 0, sizeof(t));
            bool bMove = e.type == SDL_MOUSEMOTION;
            t.type = bMove ? SDL_FINGERMOTION : e.type == SDL_MOUSEBUTTONDOWN ? SDL_FINGERDOWN : SDL_FINGERUP;
            t.x = (float)(bMove ? e.motion.x : e.button.x) / w;
            t.y = (float)(bMove ? e.motion.y : e.button.y) / h;
            Touch(t);
        }
        break;
    case SDL_WINDOWEVENT:
        if (e.window.event == SDL_WINDOWEVENT_FOCUS_LOST)
            Release();
        break;
    default:
        break;
    }
}

extern "C" void plat_SetInPlay(int bInPlay)
{
    if (s_bInPlay != (bInPlay != 0))
    {
        Release();
        // The mouse held, so that it is motion with no edge of the screen to
        // stop at, whether or not the game asks (DirectInput's way of asking
        // is for a window that has the whole screen); let go in the menus.
#ifdef __ANDROID__
        plat_HoldMouse(HOLD_PLAY, bInPlay != 0);
        plat_PanelPlay(bInPlay != 0);
#else
        if (plat_CanHoldMouse())
            plat_HoldMouse(HOLD_PLAY, bInPlay != 0);
#endif
    }
    s_bInPlay = bInPlay != 0;
}

// The commands that turn the view at one speed, as keys do: bits 1 left,
// 2 right, 4 up, 8 down. Which of them to heed: none where the stick turns
// it. Some handhelds send keys for a stick as well as the stick, and those
// go all the way whichever way it leans; so on Android, once the right stick
// has moved, the view is the stick's and the mouse's.
extern "C" int plat_KeysLook(int nKeys)
{
    Uint32 nTime = s_nStickTime;
#ifdef __ANDROID__
    bool bIgnore = nTime != 0;
#else
    bool bIgnore = nTime && SDL_GetTicks() - nTime < 300;
#endif
    std::lock_guard<std::mutex> lock(s_SeenLock);
    if (nKeys && nKeys != s_Seen.nKeys)
    {
        static int s_nLeft = 40;
        if (s_nLeft-- > 0)
            plat_Log("nolf: turn keys: %s%s%s%s%s", nKeys & 1 ? "left " : "", nKeys & 2 ? "right " : "",
                nKeys & 4 ? "up " : "", nKeys & 8 ? "down " : "", bIgnore ? "(ignored)" : "");
    }
    s_Seen.nKeys = nKeys;
    s_Seen.bIgnored = bIgnore;
    return bIgnore ? 0 : nKeys;
}

// What turned the view, twice a second while something does: a controller
// that is read wrongly shows in nolf.log. (On a PC with NOLF_LOOKLOG=1.)
extern "C" void plat_LookLog(int nRX, int nRY, int nMouseX, int nMouseY, int nYaw, int nPitch)
{
#ifdef __ANDROID__
    static const bool s_bLog = true;
#else
    static const bool s_bLog = getenv("NOLF_LOOKLOG") != NULL;
#endif
    static int   s_nLeft = 300;
    static DWORD s_nNext;
    {
        std::lock_guard<std::mutex> lock(s_SeenLock);
        s_Seen.nMouseX = nMouseX, s_Seen.nMouseY = nMouseY;
        s_Seen.nTurnX = nYaw, s_Seen.nTurnY = nPitch;
    }
    if (!nRX && !nRY && !nMouseX && !nMouseY && !nYaw && !nPitch)
        return;
    DWORD nNow = GetTickCount();
    if (!s_bLog || s_nLeft <= 0 || (int)(nNow - s_nNext) < 0)
        return;
    s_nLeft--;
    s_nNext = nNow + 500;
    plat_Log("nolf: look: right stick %d %d, mouse %d %d, turns %d %d", nRX, nRY, nMouseX, nMouseY, nYaw, nPitch);
}

extern "C" DWORD plat_XInputGetState(DWORD nUser, void* pState)
{
    static DWORD s_nPacket;
    XState* s = (XState*)pState;
    XPad pad;
    if (nUser)
        return 1167;                    // ERROR_DEVICE_NOT_CONNECTED
    if (vr_Running() && !s_bInPlay)
    {
        static DWORD s_nPointed;        // (asked twice a frame)
        if (GetTickCount() != s_nPointed)
            vr_Menu();
        s_nPointed = GetTickCount();
    }
    bool bPad = ReadPad(&pad);
    // a headset's controllers, pressing together with it
    VRPad vr;
    if (vr_ReadPad(&vr, s_bInPlay))
    {
        auto S = [](float f) { return (SHORT)((f < -1 ? -1 : f > 1 ? 1 : f) * 32767); };
        bPad = true;
        pad.wButtons |= (WORD)vr.nButtons;
        if (fabsf(vr.lx) > .1f || fabsf(vr.ly) > .1f)
            pad.lx = S(vr.lx), pad.ly = S(vr.ly);
        if (fabsf(vr.rx) > .1f || fabsf(vr.ry) > .1f)
            pad.rx = S(vr.rx), pad.ry = S(vr.ry);
        pad.bLT = std::max(pad.bLT, (BYTE)(vr.lt * 255));
        pad.bRT = std::max(pad.bRT, (BYTE)(vr.rt * 255));
    }
    if (!bPad && !s_bTouch)
        return 1167;
    if (s_bTouch && s_bInPlay)
        ReadTouch(&pad);
    s->nPacket = ++s_nPacket;
    s->pad = pad;
    if (ReadoutOn())
    {
        std::lock_guard<std::mutex> lock(s_SeenLock);
        s_Seen.pad = pad;
    }
    return 0;
}

// Some handhelds move a mouse pointer with the stick as well: then it is the
// stick that looks around, not both.
bool plat_StickLooks()
{
#ifdef __ANDROID__
    return s_nStickTime && SDL_GetTicks() - s_nStickTime < 250;
#else
    return false;
#endif
}

bool plat_InPlay() { return s_bInPlay; }

bool plat_MouseIsFinger()
{
    static const bool s_b = getenv("NOLF_TOUCH") != NULL;
    return s_b;
}

void plat_InitPad()
{
    plat_AddEventHook(OnEvent);
    s_bTouch = plat_MouseIsFinger();
    // more controllers than SDL knows, where a list is given
    if (const char* p = getenv("NOLF_PADMAP"))
        SDL_GameControllerAddMappingsFromFile(p);
    OpenPads();
#ifdef __ANDROID__
    if (s_Pads.empty())
        s_bTouch = true;
#endif
}
