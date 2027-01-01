// nolfplat_launcher.cpp -- the window before the game on Windows: on the
// monitor or in a headset, and how large the picture is.
//
// It looks like the game because it is drawn with the game's own things: the
// title picture and the menus' letters, read from the player's copy of the
// game's archives each time. None of them is in the program. What the archives
// do not have as pictures (panels, arrows) is drawn here.
//
// `nolf -flat` and `nolf -vr` start without it. On other systems it is there
// for a test only, with NOLF_LAUNCHER=1.

#include "nolfplat_launcher.h"

#if !defined(__ANDROID__)

#include "nolfplat.h"
#include "nolfplat_update.h"
#include <SDL.h>
#include <algorithm>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>
#ifdef _WIN32
#include "../windows/winsys.h"
#endif

int plat_ModeList(uint32_t (*pModes)[2], int nMax);     // src/modern/render/gles/sdl_platform.cpp
bool vr_Runtime(std::string* pPath);                    // nolfplat_vr.cpp

namespace {

typedef std::vector<uint8_t> Bytes;
typedef uint32_t Color;                                 // RGB
const Color BLUE = 0x3290d8, SKY = 0x40e8ff, PLATE = 0xb8cc5e, SHADE = 0x8a9c34, ORANGE = 0xef7430, INK = 0x000000, WHITE = 0xffffff,
    PALE = 0x9ccdf2, GREY = 0x7d8a55, LIGHT = 0xffe860;
const int WIDE = 910, TALL = 480, LEFT = 640;           // the page: the title picture, and a column beside it

// ---- the game's archives ---------------------------------------------------

uint32_t U32(const uint8_t* p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
uint32_t U16(const uint8_t* p) { return p[0] | p[1] << 8; }

struct Rez
{
    FILE* f;
    explicit Rez(const char* pName) { f = fopen(plat_Path(pName).c_str(), "rb"); }
    ~Rez() { if (f) fclose(f); }
    bool Read(uint32_t nPos, uint32_t nSize, Bytes& b)
    {
        if (!f || nSize > 64u << 20 || fseek(f, (long)nPos, SEEK_SET) != 0)
            return false;
        b.resize(nSize);
        return fread(b.data(), 1, nSize, f) == nSize;
    }
    // "MENU/ART/SPLASH", the kind "XCP"
    bool Get(const char* pPath, Bytes& out)
    {
        Bytes b;
        if (!Read(127, 12, b) || U32(&b[0]) != 1)
            return false;
        uint32_t nPos = U32(&b[4]), nSize = U32(&b[8]);
        for (;;)
        {
            const char* pEnd = strchr(pPath, '/');
            std::string want(pPath, pEnd ? (size_t)(pEnd - pPath) : strlen(pPath));
            if (!Read(nPos, nSize, b))
                return false;
            b.push_back(0);
            size_t i = 0, n = b.size() - 1;
            bool bFound = false;
            while (!bFound && i + 16 < n)
            {
                bool bDir = U32(&b[i]) == 1;
                uint32_t nAt = U32(&b[i + 4]), nLen = U32(&b[i + 8]);
                char kind[5] = {};
                if (!bDir && i + 28 >= n)
                    return false;
                if (!bDir)
                    memcpy(kind, &b[i + 20], 4);
                uint32_t nKeys = bDir ? 0 : U32(&b[i + 24]);
                size_t nName = i + (bDir ? 16 : 28);
                if (nName >= n)
                    return false;
                std::string name((const char*)&b[nName]);
                i = nName + name.size() + 1;
                if (!bDir)
                    i += strlen((const char*)&b[std::min(i, n)]) + 1 + nKeys * 4;
                if (SDL_strcasecmp(name.c_str(), want.c_str()) != 0 || bDir != (pEnd != NULL) || (!bDir && SDL_strcasecmp(kind, "XCP") != 0))
                    continue;
                bFound = true;
                if (!bDir)
                    return Read(nAt, nLen, out);
                nPos = nAt;
                nSize = nLen;
                pPath = pEnd + 1;
            }
            if (!bFound)
                return false;
        }
    }
};

struct Image { int w = 0, h = 0; std::vector<Color> px; };

bool Pcx(const Bytes& b, Image& m)
{
    if (b.size() < 129 || b[0] != 10 || b[3] != 8)
        return false;
    m.w = (int)U16(&b[8]) - (int)U16(&b[4]) + 1;
    m.h = (int)U16(&b[10]) - (int)U16(&b[6]) + 1;
    int nPlanes = b[65], nLine = (int)U16(&b[66]);
    if (m.w < 1 || m.h < 1 || m.w > 4096 || m.h > 4096 || nLine < m.w || (nPlanes != 1 && nPlanes != 3))
        return false;
    Bytes raw;
    size_t nAll = (size_t)nLine * nPlanes * m.h, i = 128;
    raw.reserve(nAll + 64);
    while (raw.size() < nAll && i < b.size())
    {
        uint8_t c = b[i++];
        if ((c & 0xc0) == 0xc0 && i < b.size())
            raw.insert(raw.end(), c & 0x3f, b[i++]);
        else
            raw.push_back(c);
    }
    if (raw.size() < nAll || (nPlanes == 1 && b.size() < 128 + 768))
        return false;
    const uint8_t* pal = &b[b.size() - 768];
    m.px.resize((size_t)m.w * m.h);
    for (int y = 0; y < m.h; y++)
        for (int x = 0; x < m.w; x++)
        {
            const uint8_t* p = &raw[(size_t)y * nLine * nPlanes + x];
            const uint8_t* q = nPlanes == 1 ? pal + p[0] * 3 : NULL;
            m.px[(size_t)y * m.w + x] = q ? (Color)(q[0] << 16 | q[1] << 8 | q[2]) : (Color)(p[0] << 16 | p[nLine] << 8 | p[2 * nLine]);
        }
    return true;
}

// Letters: white on black, from '!' on, with nothing in the columns between
struct Font
{
    Image m;
    int at[95] = {}, wide[95] = {};
    bool Load(const Bytes& b)
    {
        if (!Pcx(b, m))
            return false;
        int n = 0;
        bool bIn = false;
        for (int x = 0; x <= m.w; x++)
        {
            bool bInk = false;
            for (int y = 0; x < m.w && y < m.h; y++)
                bInk |= (m.px[(size_t)y * m.w + x] & 0xff) > 7;
            if (bInk && !bIn && n < 94)
                at[n] = x;
            if (!bInk && bIn && n < 94)
                wide[n] = x - at[n], n++;
            bIn = bInk;
        }
        return n == 94;
    }
    float Step(char c, float s) const { return (c <= ' ' || c > '~' ? m.h * 0.3f : wide[c - '!'] + 1.0f) * s; }
    float Width(const std::string& t, float s) const
    {
        float f = 0;
        for (char c : t)
            f += Step(c, s);
        return f;
    }
};

// ---- drawing ---------------------------------------------------------------

struct Pt { float x, y; };

struct Canvas
{
    int w = 0, h = 0;
    float s = 1;                                        // pixels to a unit of the page
    std::vector<Color> px;

    void Blend(int x, int y, Color c, float a)
    {
        if (a <= 0 || x < 0 || y < 0 || x >= w || y >= h)
            return;
        Color& d = px[(size_t)y * w + x];
        a = std::min(a, 1.0f);
        Color o = 0;
        for (int k = 0; k < 24; k += 8)
        {
            float f = (float)(d >> k & 255);
            o |= (Color)(f + ((float)(c >> k & 255) - f) * a + 0.5f) << k;
        }
        d = o;
    }
    void Poly(const std::vector<Pt>& p, Color c, float fAlpha = 1)
    {
        enum { SUB = 5 };
        float t = 1e9f, b = -1e9f;
        for (const Pt& q : p)
            t = std::min(t, q.y * s), b = std::max(b, q.y * s);
        std::vector<float> cover((size_t)w + 2);
        for (int y = std::max(0, (int)floorf(t)); y < std::min(h, (int)ceilf(b)); y++)
        {
            std::fill(cover.begin(), cover.end(), 0.0f);
            for (int k = 0; k < SUB; k++)
            {
                float fy = y + (k + 0.5f) / SUB;
                std::vector<float> xs;
                for (size_t i = 0; i < p.size(); i++)
                {
                    Pt u = p[i], v = p[(i + 1) % p.size()];
                    if ((u.y * s <= fy) != (v.y * s <= fy))
                        xs.push_back((u.x + (v.x - u.x) * (fy / s - u.y) / (v.y - u.y)) * s);
                }
                std::sort(xs.begin(), xs.end());
                for (size_t i = 0; i + 1 < xs.size(); i += 2)
                {
                    float l = std::max(xs[i], 0.0f), r = std::min(xs[i + 1], (float)w);
                    for (int x = (int)l; x < r; x++)
                        cover[(size_t)x] += (std::min(r, x + 1.0f) - std::max(l, (float)x)) / SUB;
                }
            }
            for (int x = 0; x < w; x++)
                Blend(x, y, c, cover[(size_t)x] * fAlpha);
        }
    }
    void Disc(float cx, float cy, float rx, float ry, Color c, float fAlpha = 1)
    {
        std::vector<Pt> p;
        for (int i = 0; i < 160; i++)
            p.push_back({ cx + cosf(i * 6.2831853f / 160) * rx, cy + sinf(i * 6.2831853f / 160) * ry });
        Poly(p, c, fAlpha);
    }
    void Picture(const Image& m, float x0, float y0, float fScale)
    {
        // (Catmull-Rom: it is enlarged)
        auto W = [](float t) { t = fabsf(t); return t < 1 ? (1.5f * t - 2.5f) * t * t + 1 : t < 2 ? ((-0.5f * t + 2.5f) * t - 4) * t + 2 : 0; };
        float k = fScale * s;
        int x1 = std::min(w, (int)((x0 * s) + m.w * k)), y1 = std::min(h, (int)((y0 * s) + m.h * k));
        for (int y = std::max(0, (int)(y0 * s)); y < y1; y++)
        {
            float v = (y + 0.5f - y0 * s) / k - 0.5f;
            int iv = (int)floorf(v);
            for (int x = std::max(0, (int)(x0 * s)); x < x1; x++)
            {
                float u = (x + 0.5f - x0 * s) / k - 0.5f, sum[3] = {};
                int iu = (int)floorf(u);
                for (int j = -1; j < 3; j++)
                    for (int i = -1; i < 3; i++)
                    {
                        Color c = m.px[(size_t)std::min(std::max(iv + j, 0), m.h - 1) * m.w + std::min(std::max(iu + i, 0), m.w - 1)];
                        float f = W(v - (iv + j)) * W(u - (iu + i));
                        for (int n = 0; n < 3; n++)
                            sum[n] += f * (float)(c >> (16 - n * 8) & 255);
                    }
                Color o = 0;
                for (int n = 0; n < 3; n++)
                    o = o << 8 | (Color)std::min(std::max(sum[n] + 0.5f, 0.0f), 255.0f);
                px[(size_t)y * w + x] = o;
            }
        }
    }
    float Text(const Font& f, const std::string& t, float x, float y, float fScale, Color c)
    {
        float k = fScale * s, fSharp = std::max(1.0f, k * 0.8f);
        for (char ch : t)
        {
            if (ch > ' ' && ch <= '~')
            {
                int n = ch - '!', gx = f.at[n], gw = f.wide[n];
                float px0 = x * s, py0 = y * s;
                for (int yy = (int)floorf(py0) - 1; yy < py0 + f.m.h * k + 1; yy++)
                    for (int xx = (int)floorf(px0) - 1; xx < px0 + gw * k + 1; xx++)
                    {
                        float u = (xx + 0.5f - px0) / k - 0.5f, v = (yy + 0.5f - py0) / k - 0.5f;
                        int iu = (int)floorf(u), iv = (int)floorf(v);
                        float fu = u - iu, fv = v - iv, a = 0;
                        for (int j = 0; j < 2; j++)
                            for (int i = 0; i < 2; i++)
                                if (iu + i >= 0 && iu + i < gw && iv + j >= 0 && iv + j < f.m.h)
                                    a += (i ? fu : 1 - fu) * (j ? fv : 1 - fv) * (float)(f.m.px[(size_t)(iv + j) * f.m.w + gx + iu + i] & 255) / 255.0f;
                        // (enlarged, the edges stay edges)
                        a = (a - 0.5f) * fSharp + 0.5f;
                        Blend(xx, yy, c, std::min(std::max(a, 0.0f), 1.0f));
                    }
            }
            x += f.Step(ch, fScale);
        }
        return x;
    }
};

// ---- what was chosen before ------------------------------------------------

std::string ReadFile(const char* pName)
{
    std::string s;
    if (FILE* f = fopen(plat_Path(pName).c_str(), "rb"))
    {
        char b[4096];
        for (size_t n; (n = fread(b, 1, sizeof(b), f)) > 0; )
            s.append(b, n);
        fclose(f);
    }
    return s;
}
// "ScreenWidth" "1920"
int Setting(const std::string& cfg, const char* pName, int nElse)
{
    std::string want = std::string("\"") + pName + "\"";
    for (size_t i = 0; i < cfg.size(); )
    {
        size_t e = cfg.find('\n', i);
        e = e == std::string::npos ? cfg.size() : e;
        std::string l = cfg.substr(i, e - i);
        i = e + 1;
        size_t q;
        if (SDL_strncasecmp(l.c_str(), want.c_str(), want.size()) == 0 && (q = l.find('"', want.size())) != std::string::npos)
            return atoi(l.c_str() + q + 1);
    }
    return nElse;
}

// The same line with another value; a new line if there's none.
void Set(std::string* pCfg, const char* pName, int n)
{
    std::string want = std::string("\"") + pName + "\"", line = want + " \"" + std::to_string(n) + "\"";
    bool bFound = false;
    for (size_t i = 0; i < pCfg->size(); )
    {
        size_t e = std::min(pCfg->find_first_of("\r\n", i), pCfg->size());
        if (e - i >= want.size() && SDL_strncasecmp(pCfg->c_str() + i, want.c_str(), want.size()) == 0)
        {
            pCfg->replace(i, e - i, line);
            e = i + line.size();
            bFound = true;
        }
        i = e + 1;
    }
    if (!bFound)
    {
        if (!pCfg->empty() && pCfg->back() != '\n')
            *pCfg += "\r\n";
        *pCfg += line + "\r\n";
    }
}

// (Windows' rename doesn't replace)
void Replace(const char* pFrom, const char* pTo)
{
#ifdef _WIN32
    win_Replace(pFrom, pTo);
#else
    rename(pFrom, pTo);
#endif
}

std::string Headset()
{
    std::string p;
    if (!vr_Runtime(&p))
        return "";
    for (char& c : p)
        c = (char)tolower((unsigned char)c);
    if (p.find("virtualdesktop") != std::string::npos || p.find("virtual desktop") != std::string::npos)
        return "Virtual Desktop";
    if (p.find("steam") != std::string::npos)
        return "SteamVR";
    if (p.find("oculus") != std::string::npos || p.find("meta") != std::string::npos)
        return "Meta Quest Link";
    if (p.find("mixedreality") != std::string::npos)
        return "Windows Mixed Reality";
    return "your headset";
}

// ---- the page --------------------------------------------------------------

enum { MONITOR, HEADSET, PIXELS, PICTURE, LEAVE, ITEMS };
const char* const s_Windows[] = { "Full screen", "Window", "Borderless" };

struct Page
{
    Image title;
    Font large, medium, small, heading;
    std::vector<std::pair<int, int>> modes;
    int mode = 0, window = 0, on = MONITOR;
    std::string headset, version;
    Canvas c;
    std::vector<Color> back;                            // what does not change

    std::string Size() const
    {
        char b[40];
        snprintf(b, sizeof(b), "%d x %d", modes[mode].first, modes[mode].second);
        return b;
    }
    // the panels lean, as the game's do
    static std::vector<Pt> Panel(int i, float d)
    {
        if (i == MONITOR)
            return { { 658 + d, 68 + d }, { 894 + d, 60 + d }, { 885 + d, 150 + d }, { 666 + d, 146 + d } };
        return { { 662 + d, 164 + d }, { 888 + d, 168 + d }, { 894 + d, 250 + d }, { 656 + d, 256 + d } };
    }
    int At(float x, float y) const
    {
        if (x >= 656 && x < 894)
            for (int i = 0; i < 2; i++)
                if (y >= (i ? 164 : 62) && y < (i ? 255 : 150))
                    return i;
        if (x >= 656 && x < 896 && y >= 276 && y < 316)
            return PIXELS;
        if (x >= 656 && x < 896 && y >= 320 && y < 360)
            return PICTURE;
        if (x >= 656 && x < 760 && y >= 386 && y < 430)
            return LEAVE;
        return -1;
    }
    void Behind()
    {
        c.Poly({ { 0, 0 }, { WIDE, 0 }, { WIDE, TALL }, { 0, TALL } }, BLUE);
        c.Disc(930, 470, 190, 190, 0x2a7fc4);
        c.Disc(930, 470, 120, 120, 0x3b9ce4);
        c.Picture(title, 0, 0, 1);
        c.Poly({ { 640, 0 }, { 647, 0 }, { 645, TALL }, { 640, TALL } }, SKY);
        c.Text(heading, "PLAY", 661, 21, 0.95f, INK);
        c.Text(heading, "PLAY", 659, 19, 0.95f, WHITE);
        c.Text(small, "Version " + version + ". Not made by or", 657, 444, 0.72f, PALE);
        c.Text(small, "supported by Monolith Productions.", 657, 455, 0.72f, PALE);
        back = c.px;
    }
    void Draw()
    {
        c.px = back;
        bool bVR = !headset.empty();
        for (int i = 0; i < 2; i++)
        {
            bool bOn = on == i;
            c.Poly(Panel(i, 4), 0x14406a, 0.55f);
            c.Poly(Panel(i, 0), bOn ? ORANGE : PLATE);
            float y = i ? 184.0f : 82.0f;
            Color ink = i && !bVR ? GREY : bOn ? WHITE : INK;
            c.Text(large, i ? "In VR" : "On your monitor", 680, y, 0.88f, ink);
            std::string t = i ? (bVR ? "Through " + headset + (window == 2 ? "" : ", " + Size()) : "No headset software was found") : window == 2 ? "Borderless" : Size() + ", " + (window ? "in a window" : "full screen");
            c.Text(small, t, 681, y + 31, 0.95f, i && !bVR ? GREY : INK);
        }
        Row(PIXELS, 278, "Resolution", Size(), window != 2);
        Row(PICTURE, 322, "Window mode", s_Windows[window], true);
        // the way out: the menus' arrow
        Color a = on == LEAVE ? ORANGE : 0x7cc8ff;
        c.Poly({ { 657, 408 }, { 683, 387 }, { 681, 397 }, { 741, 391 }, { 737, 424 }, { 681, 418 }, { 684, 430 } }, a);
        c.Text(medium, "Quit", 690, 400, 0.85f, INK);
    }
    void Row(int i, float y, const char* pName, const std::string& value, bool bLive)
    {
        bool bOn = on == i && bLive;
        c.Text(small, pName, 660, y, 0.95f, bOn ? WHITE : INK);
        Color a = !bLive ? 0x5f9fcd : bOn ? LIGHT : PLATE;
        float m = y + 24;
        c.Poly({ { 660, m }, { 675, m - 8 }, { 675, m + 8 } }, INK, 0.35f);
        c.Poly({ { 659, m - 1 }, { 674, m - 9 }, { 674, m + 7 } }, a);
        c.Poly({ { 892, m }, { 877, m - 8 }, { 877, m + 8 } }, INK, 0.35f);
        c.Poly({ { 891, m - 1 }, { 876, m - 9 }, { 876, m + 7 } }, a);
        c.Text(medium, value, 775 - medium.Width(value, 0.85f) / 2, m - 9, 0.85f, !bLive ? 0x2a6fa8 : bOn ? WHITE : INK);
    }
    void Change(int i, int d)
    {
        if (i == PIXELS && window != 2)
            mode = std::min(std::max(mode + d, 0), (int)modes.size() - 1);
        if (i == PICTURE)
            window = (window + d + 3) % 3;
    }
};

bool LoadArt(Page& p)
{
    Bytes b;
    Rez two("NOLF2.REZ"), goty("NOLFGOTY.REZ");
    return ((two.Get("MENU/ART/SPLASH", b) && Pcx(b, p.title)) || (goty.Get("MENU/ART/SPLASH", b) && Pcx(b, p.title))) &&
           two.Get("INTERFACE/FONTS/FONT_LARGE_0", b) && p.large.Load(b) && two.Get("INTERFACE/FONTS/FONT_MED_0", b) && p.medium.Load(b) &&
           two.Get("INTERFACE/FONTS/FONT_SMALL_0", b) && p.small.Load(b) && two.Get("INTERFACE/FONTS/FONT_TITLE", b) && p.heading.Load(b);
}

// ---- M-P1-43: a newer version ----------------------------------------------

void Show(SDL_Window* pWin, Canvas& c)
{
    SDL_Surface* pTo = SDL_GetWindowSurface(pWin);
    SDL_Surface* pFrom = SDL_CreateRGBSurfaceWithFormatFrom(c.px.data(), c.w, c.h, 32, c.w * 4, SDL_PIXELFORMAT_RGB888);
    if (pTo && pFrom)
        SDL_BlitSurface(pFrom, NULL, pTo, NULL);
    SDL_FreeSurface(pFrom);
    SDL_UpdateWindowSurface(pWin);
}

// Over the page: whether the player wants it, and then how far it is. True: this program is to end.
bool AskUpdate(SDL_Window* pWin, Page& p, std::vector<SDL_GameController*>& pads)
{
    enum { ASK, LOAD, PUT, BAD } eStep = ASK;
    const float X = 130, Y = 96, W = 650, H = 288, BY = Y + H - 66;
    const UpdateInfo u = update_Info();
    const std::vector<Color> under = p.c.px;
    int nOn = 0, nSeen = -1;
    bool bDraw = true;
    auto Left = [&](int i) { return X + (i ? 344.0f : 36.0f); };
    for (;;)
    {
        if (eStep == LOAD && update_State() == UPDATE_FAILED)
            eStep = BAD, bDraw = true;
        if (eStep == LOAD && update_State() == UPDATE_READY)
            eStep = PUT, bDraw = true;
        if (eStep == LOAD && update_Percent() != nSeen)
            nSeen = update_Percent(), bDraw = true;
        if (bDraw)
        {
            Canvas& c = p.c;
            c.px = under;
            c.Poly({ { 0, 0 }, { WIDE, 0 }, { WIDE, TALL }, { 0, TALL } }, INK, 0.55f);
            c.Poly({ { X + 5, Y + 7 }, { X + W + 5, Y + 1 }, { X + W - 3, Y + H + 5 }, { X + 11, Y + H + 7 } }, INK, 0.5f);
            c.Poly({ { X, Y + 2 }, { X + W, Y - 4 }, { X + W - 8, Y + H }, { X + 6, Y + H + 2 } }, BLUE);
            c.Poly({ { X, Y + 2 }, { X + W, Y - 4 }, { X + W - 1, Y + 2 }, { X, Y + 8 } }, SKY);
            c.Text(p.heading, "VERSION " + u.version, X + 36, Y + 24, 0.95f, WHITE);
            std::string t = eStep == BAD ? "It was not installed: " + update_Why() + ". You can go on with the version you have." :
                            eStep == PUT ? "Installing..." : eStep == LOAD ? "Downloading..." : u.note;
            float y = Y + 76;
            if (eStep == ASK)
            {
                c.Text(p.medium, u.bNeeded ? "You need it to play online." : "A newer version is there. Yours is " + p.version + ".", X + 36, y, 0.85f, u.bNeeded ? LIGHT : WHITE);
                y += 32;
            }
            for (size_t i = 0; i < t.size() && y < BY - 18; y += 22)   // as many words as fit
            {
                size_t e = i, n = i;
                while (n < t.size())
                {
                    size_t k = std::min(t.find(' ', n + 1), t.size());
                    if (p.medium.Width(t.substr(i, k - i), 0.75f) > W - 76 && e > i)
                        break;
                    e = n = k;
                }
                c.Text(p.medium, t.substr(i, e - i), X + 36, y, 0.75f, WHITE);
                i = e + 1;
            }
            if (eStep == LOAD)
            {
                const float f = update_Percent() / 100.0f, bx = X + 36, bw = W - 76;
                c.Poly({ { bx, Y + 128 }, { bx + bw, Y + 128 }, { bx + bw, Y + 150 }, { bx, Y + 150 } }, 0x14406a);
                c.Poly({ { bx, Y + 128 }, { bx + bw * f, Y + 128 }, { bx + bw * f, Y + 150 }, { bx, Y + 150 } }, PLATE);
                c.Text(p.medium, std::to_string(update_Percent()) + " %", bx, Y + 160, 0.75f, WHITE);
            }
            for (int i = 0; i < (eStep == ASK ? 2 : eStep == PUT ? 0 : 1); i++)
            {
                const float l = Left(i);
                const char* pText = eStep == ASK ? (i ? "Not now" : "Update now") : eStep == LOAD ? "Stop" : "Go on";
                c.Poly({ { l, BY + 2 }, { l + 268, BY - 2 }, { l + 264, BY + 42 }, { l + 4, BY + 40 } }, nOn == i ? ORANGE : PLATE);
                c.Text(p.large, pText, l + 22, BY + 8, 0.8f, nOn == i ? WHITE : INK);
            }
            Show(pWin, c);
            bDraw = false;
        }
        if (eStep == PUT)
        {
            if (update_Install(true))
                return true;
            eStep = BAD;
            bDraw = true;
            continue;
        }
        SDL_Event e;
        if (!SDL_WaitEventTimeout(&e, 100))
            continue;
        int nW = 1, nH = 1, nPress = -1;
        SDL_GetWindowSize(pWin, &nW, &nH);
        auto At = [&](int px, int py) {
            const float x = (float)px * WIDE / nW, y = (float)py * TALL / nH;
            for (int i = 0; i < (eStep == ASK ? 2 : 1); i++)
                if (x >= Left(i) && x < Left(i) + 268 && y >= BY - 2 && y < BY + 42)
                    return i;
            return -1;
        };
        int nGo = -1;
        switch (e.type)
        {
        case SDL_QUIT: nPress = 1; break;
        case SDL_WINDOWEVENT: bDraw = true; break;
        case SDL_MOUSEMOTION: nGo = At(e.motion.x, e.motion.y); break;
        case SDL_MOUSEBUTTONDOWN: if (e.button.button == SDL_BUTTON_LEFT) nPress = At(e.button.x, e.button.y); break;
        case SDL_KEYDOWN:
            switch (e.key.keysym.sym)
            {
            case SDLK_LEFT: nGo = 0; break;
            case SDLK_RIGHT: nGo = 1; break;
            case SDLK_TAB: nGo = !nOn; break;
            case SDLK_RETURN: case SDLK_KP_ENTER: case SDLK_SPACE: nPress = nOn; break;
            case SDLK_ESCAPE: nPress = 1; break;
            }
            break;
        case SDL_CONTROLLERDEVICEADDED:
            if (SDL_GameController* c = SDL_GameControllerOpen(e.cdevice.which))
                pads.push_back(c);
            break;
        case SDL_CONTROLLERBUTTONDOWN:
            switch (e.cbutton.button)
            {
            case SDL_CONTROLLER_BUTTON_DPAD_LEFT: nGo = 0; break;
            case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: nGo = 1; break;
            case SDL_CONTROLLER_BUTTON_A: case SDL_CONTROLLER_BUTTON_START: nPress = nOn; break;
            case SDL_CONTROLLER_BUTTON_B: nPress = 1; break;
            }
            break;
        }
        if (nGo >= 0 && nGo != nOn && eStep == ASK)
            nOn = nGo, bDraw = true;
        if (nPress < 0)
            continue;
        if (eStep == ASK && nPress == 0)
        {
            update_Load();
            eStep = LOAD, nOn = 0, nSeen = -1, bDraw = true;
            continue;
        }
        if (eStep == LOAD)                              // (it ends by itself, a moment later)
        {
            update_Stop();
            for (int i = 0; i < 100 && update_State() == UPDATE_LOADING; i++)
                SDL_Delay(50);
        }
        if (eStep != BAD)
            update_Later();
        p.c.px = under;
        return false;
    }
}


} // namespace

LauncherChoice plat_Launcher(std::string* pArgs, const char* pVersion)
{
    Page p;
    if (SDL_InitSubSystem(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER) != 0)
        return LAUNCH_FLAT;
    if (!LoadArt(p))
    {
        plat_Log("nolf: the launcher's pictures are not in these archives: it is left out");
        return LAUNCH_FLAT;
    }
    p.version = pVersion;
    p.headset = Headset();

    SDL_DisplayMode dm = {};
    SDL_GetDesktopDisplayMode(0, &dm);
    uint32_t modes[24][2];
    int nModes = plat_ModeList(modes, 24);
    for (int i = 0; i < nModes; i++)
        p.modes.push_back({ (int)modes[i][0], (int)modes[i][1] });
    if (p.modes.empty())
        p.modes.push_back({ 1280, 720 });
    std::sort(p.modes.begin(), p.modes.end());
    std::string cfg = ReadFile("autoexec.cfg");
    FILE* pOld = fopen(plat_Path("autoexec.cfg.before-native").c_str(), "rb");
    bool bNew = !pOld;    // (it has the 32-bit game's settings still)
    if (pOld)
        fclose(pOld);
    std::pair<int, int> now(bNew ? dm.w : Setting(cfg, "ScreenWidth", dm.w), bNew ? dm.h : Setting(cfg, "ScreenHeight", dm.h));
    p.mode = (int)p.modes.size() - 1;
    for (int i = 0; i < (int)p.modes.size(); i++)
        if (p.modes[i] == now)
            p.mode = i;
    if (!bNew && Setting(cfg, "Windowed", 0) == 1)
        p.window = Setting(cfg, "WindowMode", 1) == 2 ? 2 : 1;
    if (Setting(ReadFile("launcher.cfg"), "VR", 0) == 1 && !p.headset.empty())
        p.on = HEADSET;

    SDL_Rect use = { 0, 0, dm.w, dm.h };
    SDL_GetDisplayUsableBounds(0, &use);
    float s = std::max(1.0f, std::min(use.h * 0.64f / TALL, use.w * 0.72f / WIDE));
    SDL_Window* pWin = SDL_CreateWindow("No One Lives Forever (unofficial)", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, (int)(WIDE * s),
                                        (int)(TALL * s), SDL_WINDOW_ALLOW_HIGHDPI);
    if (!pWin)
    {
        plat_Log("nolf: no launcher: %s", SDL_GetError());
        return LAUNCH_FLAT;
    }
    std::vector<SDL_GameController*> pads;
    update_Look(pVersion, true);                        // M-P1-43
    bool bDraw = true, bBack = true, bEnd = false, bAsked = false;
    int nPick = -1;
    while (nPick < 0)
    {
        if (bBack)
        {
            SDL_Surface* pTo = SDL_GetWindowSurface(pWin);
            p.c.w = pTo ? pTo->w : (int)(WIDE * s);
            p.c.h = pTo ? pTo->h : (int)(TALL * s);
            p.c.s = std::min((float)p.c.w / WIDE, (float)p.c.h / TALL);
            p.c.px.assign((size_t)p.c.w * p.c.h, BLUE);
            p.Behind();
            bBack = false;
        }
        if (bDraw)
        {
            p.Draw();
            SDL_Surface* pTo = SDL_GetWindowSurface(pWin);
            SDL_Surface* pFrom = SDL_CreateRGBSurfaceWithFormatFrom(p.c.px.data(), p.c.w, p.c.h, 32, p.c.w * 4, SDL_PIXELFORMAT_RGB888);
            if (pTo && pFrom)
                SDL_BlitSurface(pFrom, NULL, pTo, NULL);
            SDL_FreeSurface(pFrom);
            SDL_UpdateWindowSurface(pWin);
            bDraw = false;
        }
        SDL_Event e;
        if (!bAsked && update_State() == UPDATE_THERE)
        {
            if ((bEnd = AskUpdate(pWin, p, pads)))
                break;
            update_Stop();
            bAsked = bBack = bDraw = true;
            continue;
        }
        if (!SDL_WaitEventTimeout(&e, 200))
            continue;
        do
        {
            int nMove = 0, nSide = 0, nWinW = 1, nWinH = 1;
            bool bGo = false;
            SDL_GetWindowSize(pWin, &nWinW, &nWinH);
            auto Where = [&](int x, int y) { return p.At((float)x * WIDE / nWinW, (float)y * TALL / nWinH); };
            switch (e.type)
            {
            case SDL_QUIT:
                nPick = LEAVE;
                break;
            case SDL_WINDOWEVENT:
                bBack = e.window.event == SDL_WINDOWEVENT_SIZE_CHANGED || bBack;
                bDraw = true;
                break;
            case SDL_MOUSEMOTION:
            {
                int i = Where(e.motion.x, e.motion.y);
                if (i >= 0 && i != p.on && (i != HEADSET || !p.headset.empty()))
                    p.on = i, bDraw = true;
                break;
            }
            case SDL_MOUSEBUTTONDOWN:
                if (e.button.button == SDL_BUTTON_LEFT)
                {
                    int i = Where(e.button.x, e.button.y);
                    if (i == PIXELS || i == PICTURE)
                    {
                        p.on = i;
                        nSide = (float)e.button.x * WIDE / nWinW < 700 ? -1 : 1;
                    }
                    else if (i == p.on)
                        bGo = true;
                }
                break;
            case SDL_KEYDOWN:
                switch (e.key.keysym.sym)
                {
                case SDLK_UP: nMove = -1; break;
                case SDLK_DOWN: case SDLK_TAB: nMove = 1; break;
                case SDLK_LEFT: nSide = -1; break;
                case SDLK_RIGHT: nSide = 1; break;
                case SDLK_RETURN: case SDLK_KP_ENTER: case SDLK_SPACE: bGo = true; break;
                case SDLK_ESCAPE: nPick = LEAVE; break;
                }
                break;
            case SDL_CONTROLLERDEVICEADDED:
                if (SDL_GameController* c = SDL_GameControllerOpen(e.cdevice.which))
                    pads.push_back(c);
                break;
            case SDL_CONTROLLERBUTTONDOWN:
                switch (e.cbutton.button)
                {
                case SDL_CONTROLLER_BUTTON_DPAD_UP: nMove = -1; break;
                case SDL_CONTROLLER_BUTTON_DPAD_DOWN: nMove = 1; break;
                case SDL_CONTROLLER_BUTTON_DPAD_LEFT: nSide = -1; break;
                case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: nSide = 1; break;
                case SDL_CONTROLLER_BUTTON_A: case SDL_CONTROLLER_BUTTON_START: bGo = true; break;
                case SDL_CONTROLLER_BUTTON_B: nPick = LEAVE; break;
                }
                break;
            }
            if (nMove)
            {
                do
                    p.on = (p.on + nMove + ITEMS) % ITEMS;
                while ((p.on == HEADSET && p.headset.empty()) || (p.on == PIXELS && p.window == 2));
                bDraw = true;
            }
            if (bGo && (p.on == PIXELS || p.on == PICTURE))
                nSide = 1;
            else if (bGo)
                nPick = p.on;
            if (nSide)
                p.Change(p.on, nSide), bDraw = true;
        } while (nPick < 0 && SDL_PollEvent(&e));
    }
    for (SDL_GameController* c : pads)
        SDL_GameControllerClose(c);
    SDL_DestroyWindow(pWin);
    SDL_QuitSubSystem(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER);
    if (bEnd)
        update_Restart(NULL);
    update_Stop();
    if (nPick == LEAVE || nPick < 0)
        return LAUNCH_QUIT;
    if (FILE* f = fopen(plat_Path("launcher.cfg").c_str(), "w"))
    {
        fprintf(f, "\"VR\" \"%d\"\n", nPick == HEADSET);
        fclose(f);
    }
    char b[200];
    std::pair<int, int> size = p.window == 2 && dm.w > 0 ? std::make_pair(dm.w, dm.h) : p.modes[p.mode];
    snprintf(b, sizeof(b), " ++windowed %d ++WindowMode %d ++screenwidth %d ++screenheight %d ++bitdepth 32", p.window != 0, p.window == 2 ? 2 : 1,
             size.first, size.second);
    *pArgs = b;
    // The game saves these when it ends as it should; a crash would lose them.
    if (!bNew && !cfg.empty())
    {
        Set(&cfg, "windowed", p.window != 0);
        Set(&cfg, "WindowMode", p.window == 2 ? 2 : 1);
        Set(&cfg, "ScreenWidth", size.first);
        Set(&cfg, "ScreenHeight", size.second);
        std::string tmp = plat_Path("autoexec.cfg") + ".new";
        FILE* f = fopen(tmp.c_str(), "wb");
        bool bGood = f && fwrite(cfg.data(), 1, cfg.size(), f) == cfg.size();
        if (f)
            bGood = fclose(f) == 0 && bGood;
        if (bGood)
            Replace(tmp.c_str(), plat_Path("autoexec.cfg").c_str());
        else
            remove(tmp.c_str());
    }
    return nPick == HEADSET ? LAUNCH_VR : LAUNCH_FLAT;
}

// M-P1-43: for a start without the launcher (Linux; nolf -vr): a moment to look,
// and a window only if there is a newer version
bool plat_UpdatePage(const char* pVersion, const char* pArg)
{
    update_Look(pVersion, true);
    for (int i = 0; i < 60 && update_State() == UPDATE_LOOKING; i++)
        SDL_Delay(50);
    if (update_State() != UPDATE_THERE)
    {
        update_Stop();
        return false;
    }
    Page p;
    if (SDL_InitSubSystem(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER) != 0)
        return false;
    bool bEnd = false;
    if (LoadArt(p))
    {
        p.version = pVersion;
        SDL_Rect use = { 0, 0, 1280, 720 };
        SDL_GetDisplayUsableBounds(0, &use);
        const float s = std::max(1.0f, std::min(use.h * 0.64f / TALL, use.w * 0.72f / WIDE));
        if (SDL_Window* pWin = SDL_CreateWindow("No One Lives Forever (unofficial)", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, (int)(WIDE * s),
                                                (int)(TALL * s), SDL_WINDOW_ALLOW_HIGHDPI))
        {
            SDL_Surface* pTo = SDL_GetWindowSurface(pWin);
            p.c.w = pTo ? pTo->w : (int)(WIDE * s);
            p.c.h = pTo ? pTo->h : (int)(TALL * s);
            p.c.s = std::min((float)p.c.w / WIDE, (float)p.c.h / TALL);
            p.c.px.assign((size_t)p.c.w * p.c.h, BLUE);
            p.c.Picture(p.title, (WIDE - 640) / 2.0f, 0, 1);
            std::vector<SDL_GameController*> pads;
            bEnd = AskUpdate(pWin, p, pads);
            for (SDL_GameController* c : pads)
                SDL_GameControllerClose(c);
            SDL_DestroyWindow(pWin);
        }
    }
    SDL_QuitSubSystem(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER);
    if (bEnd)
        update_Restart(pArg);
    return bEnd;
}

#else

LauncherChoice plat_Launcher(std::string*, const char*) { return LAUNCH_FLAT; }

#endif
