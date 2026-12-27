// nolfplat_watch.cpp -- M-P8-10: the panel in a headset
//
// The panel a handheld shows on its second screen is drawn by Android there
// (native/android: Panel.java). This is the same one, page for page, for the
// watch on the left hand in a headset: what it looks like, what is touched
// and what that does. The game's side is the same for both
// (src/modern/cshell/p7_panel.cpp has how the text reads).
//
// What it shows changes on the game's thread; it is drawn on one of its own,
// from a copy, for that takes longer than a frame in a headset may.

#ifndef NOLF_PHONE

#include "nolfplat_watch.h"
#include <SDL.h>
#include <algorithm>
#include <condition_variable>
#include <map>
#include <math.h>
#include <memory>
#include <mutex>
#include <string>
#include <string.h>
#include <stdlib.h>
#include <thread>
#include <vector>

#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#ifdef __GNUC__
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#endif
#include "stb_truetype.h"
#ifdef __GNUC__
#pragma GCC diagnostic pop
#endif
#include "roboto/roboto.inc"

extern SDL_Window* plat_SDLWindow();
extern "C" void plat_VRBuzz(int nHand, int nHow, int nMs);

namespace {

typedef unsigned Color;                         // ARGB
const Color CELL = 0xff1b2943, LINE = 0xff33486e, BLUE = 0xff2e8fd8, SKY = 0xff59dcf5, ORANGE = 0xfff0a000, GREEN = 0xffb8cc60,
    YELLOW = 0xffffe860, WHITE = 0xfff4f6fa, GREY = 0xff93a3bf, RED = 0xffd8432f, ARMOR = 0xff3f74d8, PAPER = 0xfff3e6c0, INK = 0xff1a1408;

struct Rect
{
    float l = 0, t = 0, r = 0, b = 0;
    float w() const { return r - l; }
    float h() const { return b - t; }
    float cx() const { return (l + r) / 2; }
    float cy() const { return (t + b) / 2; }
    bool has(float x, float y) const { return x >= l && x < r && y >= t && y < b; }
};
Color Mix(Color a, Color b, float f)
{
    Color o = 0;
    for (int i = 0; i < 32; i += 8)
        o |= (Color)lroundf((float)(a >> i & 255) + ((float)(b >> i & 255) - (float)(a >> i & 255)) * f) << i;
    return o;
}

// ---- drawing ---------------------------------------------------------------------------------------------

// A colour, or two or three of them along a line
struct Ink
{
    Color c[3];
    int n = 1;
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    Ink(Color a) { c[0] = a; }
    Ink(Color a, Color b, float ax, float ay, float bx, float by) : n(2), x0(ax), y0(ay), x1(bx), y1(by) { c[0] = a, c[1] = b; }
    Ink(Color a, Color b, Color d, const Rect& r) : n(3), x0(r.l), y0(r.t), x1(r.r), y1(r.b) { c[0] = a, c[1] = b, c[2] = d; }
    Color At(float x, float y) const
    {
        if (n == 1)
            return c[0];
        float dx = x1 - x0, dy = y1 - y0, f = ((x - x0) * dx + (y - y0) * dy) / (dx * dx + dy * dy);
        f = f < 0 ? 0 : f > 1 ? 1 : f;
        if (n == 2)
            return Mix(c[0], c[1], f);
        return f < 0.5f ? Mix(c[0], c[1], f * 2) : Mix(c[1], c[2], f * 2 - 1);
    }
};

struct Picture { int w, h; std::vector<unsigned> p; };

struct Font
{
    stbtt_fontinfo f;
    int nAscent, nDescent;
    struct Glyph { int x, y, w, h; std::vector<unsigned char> p; };
    std::map<std::pair<int, int>, Glyph> Kept;
    float Adv[256];
    static int Code(unsigned char c)
    {
        static const unsigned short s_Win[32] = { 0x20ac, 0, 0x201a, 0x192, 0x201e, 0x2026, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
                                                  0, 0x2018, 0x2019, 0x201c, 0x201d, 0x2022, 0x2013, 0x2014, 0, 0, 0, 0, 0, 0, 0, 0 };
        return c >= 0x80 && c < 0xa0 ? (s_Win[c - 0x80] ? s_Win[c - 0x80] : '?') : c;
    }
    void Load(const unsigned char* p)
    {
        int nGap;
        stbtt_InitFont(&f, p, 0);
        stbtt_GetFontVMetrics(&f, &nAscent, &nDescent, &nGap);
        for (int i = 0; i < 256; i++)
        {
            int a = 0, b;
            stbtt_GetCodepointHMetrics(&f, Code((unsigned char)i), &a, &b);
            Adv[i] = (float)a;
        }
    }
    float Scale(float fSize) const { return stbtt_ScaleForMappingEmToPixels(&f, fSize); }
    float Width(const std::string& s, float fSize, float fSpace = 0) const
    {
        float w = 0;
        for (unsigned char c : s)
            w += Adv[c] * Scale(fSize) + fSpace * fSize;
        return w;
    }
    const Glyph& Get(unsigned char c, float fSize)
    {
        std::pair<int, int> k((int)lroundf(fSize * 4), c);
        auto i = Kept.find(k);
        if (i != Kept.end())
            return i->second;
        Glyph g;
        float s = Scale(k.first / 4.0f);
        int x1, y1;
        stbtt_GetCodepointBitmapBox(&f, Code(c), s, s, &g.x, &g.y, &x1, &y1);
        g.w = x1 - g.x, g.h = y1 - g.y;
        g.p.resize((size_t)std::max(0, g.w * g.h));
        if (!g.p.empty())
            stbtt_MakeCodepointBitmap(&f, g.p.data(), g.w, g.h, g.w, s, s, Code(c));
        return Kept[k] = std::move(g);
    }
};
Font& s_Bold = *new Font;
Font& s_Plain = *new Font;

struct Canvas
{
    std::vector<unsigned char> p;               // RGBA, colours times alpha
    Rect clip, Round;                           // what is outside is left out; the latter with round corners
    float fRound = -1;

    Canvas() : p((size_t)WATCH_W * WATCH_H * 4) { NoClip(); }
    void Clear() { std::fill(p.begin(), p.end(), 0); }
    void NoClip() { clip.l = clip.t = 0, clip.r = WATCH_W, clip.b = WATCH_H; }

    static float Away(float x, float y, const Rect& r, float fR)
    {
        float hx = r.w() / 2, hy = r.h() / 2;
        fR = std::min(fR, std::min(hx, hy));
        float dx = fabsf(x - r.cx()) - hx + fR, dy = fabsf(y - r.cy()) - hy + fR;
        float ox = std::max(dx, 0.0f), oy = std::max(dy, 0.0f);
        return sqrtf(ox * ox + oy * oy) + std::min(std::max(dx, dy), 0.0f) - fR;
    }
    void Put(int x, int y, Color c, float fCover)
    {
        if (fRound >= 0)
        {
            float k = 0.5f - Away(x + 0.5f, y + 0.5f, Round, fRound);
            fCover *= k < 0 ? 0 : k > 1 ? 1 : k;
        }
        unsigned a = (unsigned)((float)(c >> 24) * fCover + 0.5f);
        if (!a)
            return;
        unsigned char* q = &p[((size_t)y * WATCH_W + x) * 4];
        unsigned r = c >> 16 & 255, g = c >> 8 & 255, b = c & 255, n = 255 - a;
        q[0] = (unsigned char)((r * a + q[0] * n + 127) / 255);
        q[1] = (unsigned char)((g * a + q[1] * n + 127) / 255);
        q[2] = (unsigned char)((b * a + q[2] * n + 127) / 255);
        q[3] = (unsigned char)((255 * a + q[3] * n + 127) / 255);
    }
    // filled, or with a line that wide
    void Box(const Rect& r, float fR, const Ink& ink, float fLine = 0)
    {
        float o = fLine / 2 + 1;
        int x0 = std::max((int)floorf(r.l - o), (int)ceilf(clip.l)), x1 = std::min((int)ceilf(r.r + o), (int)floorf(clip.r));
        int y0 = std::max((int)floorf(r.t - o), (int)ceilf(clip.t)), y1 = std::min((int)ceilf(r.b + o), (int)floorf(clip.b));
        for (int y = y0; y < y1; y++)
        {
            // (what is well inside is full, or empty)
            bool bMiddle = y > r.t + fR + o && y < r.b - fR - o;
            int  a = (int)ceilf(r.l + fR + o), b = (int)floorf(r.r - fR - o);
            bool bAcross = !bMiddle && y > r.t + o && y < r.b - o - 1;
            if (bMiddle)
                a = (int)ceilf(r.l + o), b = (int)floorf(r.r - o);
            for (int x = x0; x < x1; x++)
            {
                if ((bMiddle || bAcross) && x >= a && x < b)
                {
                    if (fLine > 0)
                    {
                        x = b - 1;
                        continue;
                    }
                    Put(x, y, ink.At(x + 0.5f, y + 0.5f), 1);
                    continue;
                }
                float d = Away(x + 0.5f, y + 0.5f, r, fR);
                float k = fLine > 0 ? 0.5f + fLine / 2 - fabsf(d) : 0.5f - d;
                if (k > 0)
                    Put(x, y, ink.At(x + 0.5f, y + 0.5f), k > 1 ? 1 : k);
            }
        }
    }
    void Circle(float x, float y, float fR, Color c, float fLine = 0)
    {
        Rect r;
        r.l = x - fR, r.t = y - fR, r.r = x + fR, r.b = y + fR;
        Box(r, fR, c, fLine);
    }
    void Line(float ax, float ay, float bx, float by, float fWide, Color c)
    {
        float o = fWide / 2 + 1, dx = bx - ax, dy = by - ay, n = dx * dx + dy * dy;
        for (int y = std::max((int)(std::min(ay, by) - o), (int)clip.t); y < std::min((int)(std::max(ay, by) + o) + 1, (int)clip.b); y++)
            for (int x = std::max((int)(std::min(ax, bx) - o), (int)clip.l); x < std::min((int)(std::max(ax, bx) + o) + 1, (int)clip.r); x++)
            {
                float f = n > 0 ? ((x + 0.5f - ax) * dx + (y + 0.5f - ay) * dy) / n : 0;
                f = f < 0 ? 0 : f > 1 ? 1 : f;
                float d = hypotf(x + 0.5f - ax - dx * f, y + 0.5f - ay - dy * f), k = 0.5f + fWide / 2 - d;
                if (k > 0)
                    Put(x, y, c, k > 1 ? 1 : k);
            }
    }
    void Image(const Picture& q, const Rect& r, float fAlpha)
    {
        for (int y = std::max((int)r.t, (int)clip.t); y < std::min((int)ceilf(r.b), (int)clip.b); y++)
            for (int x = std::max((int)r.l, (int)clip.l); x < std::min((int)ceilf(r.r), (int)clip.r); x++)
            {
                float u = (x + 0.5f - r.l) / r.w() * q.w - 0.5f, v = (y + 0.5f - r.t) / r.h() * q.h - 0.5f;
                int   iu = (int)floorf(u), iv = (int)floorf(v);
                float s[4] = { 0, 0, 0, 0 };
                for (int k = 0; k < 4; k++)
                {
                    int   a = iu + (k & 1), b = iv + (k >> 1);
                    float f = ((k & 1) ? u - iu : 1 - u + iu) * ((k >> 1) ? v - iv : 1 - v + iv);
                    a = std::min(std::max(a, 0), q.w - 1), b = std::min(std::max(b, 0), q.h - 1);
                    unsigned c = q.p[(size_t)b * q.w + a];
                    float al = (c >> 24) / 255.0f * f;
                    s[3] += al;
                    for (int i = 0; i < 3; i++)
                        s[i] += (c >> (16 - i * 8) & 255) * al;
                }
                if (s[3] > 0.003f)
                    Put(x, y, 0xff000000 | (Color)(s[0] / s[3]) << 16 | (Color)(s[1] / s[3]) << 8 | (Color)(s[2] / s[3]), s[3] * fAlpha);
            }
    }
    void Text(Font& f, const std::string& s, float x, float y, float fSize, Color c, float fSpace = 0)
    {
        for (unsigned char ch : s)
        {
            const Font::Glyph& g = f.Get(ch, fSize);
            int ox = (int)lroundf(x) + g.x, oy = (int)lroundf(y) + g.y;
            for (int j = 0; j < g.h; j++)
                for (int i = 0; i < g.w; i++)
                    if (unsigned char a = g.p[(size_t)j * g.w + i])
                    {
                        int px = ox + i, py = oy + j;
                        if (px >= clip.l && px < clip.r && py >= clip.t && py < clip.b)
                            Put(px, py, c, a / 255.0f);
                    }
            x += f.Adv[ch] * f.Scale(fSize) + fSpace * fSize;
        }
    }
};

// ---- the keyboard's keys ------------------------------------------------------------------------------------

struct Key { const char *pLow, *pHigh, *pName; int nCode, nSym; float fWide; };
#define L(a, b, s) { a, b, 0, SDL_SCANCODE_##s, a[0], 1 }
const Key s_Board0[] = { { 0, 0, "Esc", SDL_SCANCODE_ESCAPE, SDLK_ESCAPE, 1 }, L("1", "!", 1), L("2", "@", 2), L("3", "#", 3), L("4", "$", 4),
    L("5", "%", 5), L("6", "^", 6), L("7", "&", 7), L("8", "*", 8), L("9", "(", 9), L("0", ")", 0), L("-", "_", MINUS), L("=", "+", EQUALS),
    { 0, 0, "<", SDL_SCANCODE_BACKSPACE, SDLK_BACKSPACE, 1 } };
const Key s_Board1[] = { { 0, 0, "Tab", SDL_SCANCODE_TAB, SDLK_TAB, 1 }, L("q", "Q", Q), L("w", "W", W), L("e", "E", E), L("r", "R", R),
    L("t", "T", T), L("y", "Y", Y), L("u", "U", U), L("i", "I", I), L("o", "O", O), L("p", "P", P), L("[", "{", LEFTBRACKET),
    L("]", "}", RIGHTBRACKET), L("\\", "|", BACKSLASH) };
const Key s_Board2[] = { { 0, 0, "Caps", SDL_SCANCODE_CAPSLOCK, SDLK_CAPSLOCK, 1.25f }, L("a", "A", A), L("s", "S", S), L("d", "D", D),
    L("f", "F", F), L("g", "G", G), L("h", "H", H), L("j", "J", J), L("k", "K", K), L("l", "L", L), L(";", ":", SEMICOLON),
    L("'", "\"", APOSTROPHE), { 0, 0, "Enter", SDL_SCANCODE_RETURN, SDLK_RETURN, 1.75f } };
const Key s_Board3[] = { { 0, 0, "Shift", SDL_SCANCODE_LSHIFT, SDLK_LSHIFT, 1.75f }, L("z", "Z", Z), L("x", "X", X), L("c", "C", C),
    L("v", "V", V), L("b", "B", B), L("n", "N", N), L("m", "M", M), L(",", "<", COMMA), L(".", ">", PERIOD), L("/", "?", SLASH),
    { 0, 0, "u", SDL_SCANCODE_UP, SDLK_UP, 1 }, { 0, 0, "Shift", SDL_SCANCODE_RSHIFT, SDLK_RSHIFT, 1.25f } };
const Key s_Board4[] = { { 0, 0, "Ctrl", SDL_SCANCODE_LCTRL, SDLK_LCTRL, 1.25f }, { 0, 0, "Alt", SDL_SCANCODE_LALT, SDLK_LALT, 1.25f },
    L("`", "~", GRAVE), { " ", " ", "Space", SDL_SCANCODE_SPACE, SDLK_SPACE, 7.25f }, { 0, 0, "l", SDL_SCANCODE_LEFT, SDLK_LEFT, 1 },
    { 0, 0, "d", SDL_SCANCODE_DOWN, SDLK_DOWN, 1 }, { 0, 0, "r", SDL_SCANCODE_RIGHT, SDLK_RIGHT, 1.25f } };
#undef L
const struct { const Key* p; int n; } s_Rows[] = { { s_Board0, 14 }, { s_Board1, 14 }, { s_Board2, 13 }, { s_Board3, 13 }, { s_Board4, 7 } };
enum { ROWS = 5, KEYS_IN_ALL = 14 + 14 + 13 + 13 + 7 };
const Key& KeyOf(int i)
{
    int r = 0;
    while (i >= s_Rows[r].n)
        i -= s_Rows[r++].n;
    return s_Rows[r].p[i];
}
bool IsShift(const Key& k) { return k.nCode == SDL_SCANCODE_LSHIFT || k.nCode == SDL_SCANCODE_RSHIFT; }
bool IsLetter(const Key& k) { return k.pLow && k.pLow[0] >= 'a' && k.pLow[0] <= 'z'; }
bool Repeats(const Key& k)
{
    return k.pLow || k.nCode == SDL_SCANCODE_BACKSPACE || (k.nCode >= SDL_SCANCODE_RIGHT && k.nCode <= SDL_SCANCODE_UP);
}

// ---- what there is to show --------------------------------------------------------------------------------

enum { GEAR, GOALS, TALK, KEYS, PAGES };
const char* const s_Tabs[] = { "Weapons", "Objectives", "Messages", "Keyboard" };
enum { SPOKEN, NOTE };

struct Item { int id = 0, count = 0, key = 0; std::string name, icon; bool on = false, gadget = false, have = true; };
struct Goal { bool done; std::string text; };
struct Said { int kind, number; std::string text; };
struct Spot { Rect r; std::string act; };       // what can be pressed, and where

struct Face
{
    std::string mode = "menu", title, clipIcon, say;
    bool bSay = false;
    int health = 0, maxHealth = 100, armor = 0, maxArmor = 100, clip = -1, rest = 0;
    std::vector<Item> weapons, ammo, keys;
    std::vector<Goal> goals;
    std::vector<std::string> choices;
    std::vector<Said> lines;
    std::string goalsNow, goalsSeen;
    int linesSeen = -1;
    bool first = true;
    std::map<std::string, std::shared_ptr<Picture>> pictures;
    int tab = GEAR;
    bool hud = true;
    float scroll[PAGES] = {}, scrollMax[PAGES] = {};
    std::string armed, flash, down;             // waits for its second tap; just done; pressed
    int held[KEYS_IN_ALL] = {};
    bool caps = false, next = false;            // next: shift was tapped

    bool Shifted() const
    {
        for (int i = 0; i < KEYS_IN_ALL; i++)
            if (held[i] > 0 && IsShift(KeyOf(i)))
                return true;
        return next;
    }
};

// ---- drawing it ----------------------------------------------------------------------------------------------

std::string Lower(std::string s)
{
    for (char& c : s)
        if (c >= 'A' && c <= 'Z')
            c += 32;
    return s;
}

struct Painter
{
    Canvas& c;
    Face f;                                     // a copy
    std::vector<Spot> spots;
    Rect at;
    float u = 1;
    enum { LEFT, RIGHT, CENTER };

    Painter(Canvas& canvas, const Face& face) : c(canvas), f(face)
    {
        at.l = at.t = 18, at.r = WATCH_W - 18, at.b = WATCH_H - 18;     // (the frame's glow)
        u = std::min(at.w() / 1240, at.h() / 1080);
    }

    static Rect R(float l, float t, float r, float b)
    {
        Rect q;
        q.l = l, q.t = t, q.r = r, q.b = b;
        return q;
    }
    static Rect In(Rect r, float f) { return R(r.l + f, r.t + f, r.r - f, r.b - f); }
    void put(const Rect& r, const std::string& act) { spots.push_back({ r, act }); }
    bool pressed(const std::string& act) const { return f.down == act; }

    void card(const Rect& r, Color color, float round)
    {
        bool glass = color == CELL;
        c.Box(r, round * u, Ink(glass ? 0x24a9c8ff : Mix(color, 0xffffffff, .22f), glass ? 0x0fa9c8ff : Mix(color, 0xff000000, .1f), 0, r.t, 0, r.b));
        if (!glass)
            for (int i = 1; i <= 3; i++)
                c.Box(In(r, -i * 3 * u), (round + i * 3) * u, (color & 0xffffff) | (0x30u / (unsigned)i) << 24, 3 * u);
        c.Box(r, round * u, glass ? 0x2ea9c8ff : 0x70ffffff, 2 * u);
    }

    float text(std::string s, float x, float y, float size, Color color, Font& font, int align, float width, bool bStart = false, float fSpace = 0)
    {
        size *= u;
        if (width > 0 && font.Width(s, size, fSpace) > width)
        {
            while (!s.empty() && font.Width(s + "\x85", size, fSpace) > width)
                s.erase(bStart ? 0 : s.size() - 1, 1);
            s = bStart ? "\x85" + s : s + "\x85";
        }
        float w = font.Width(s, size, fSpace);
        c.Text(font, s, align == LEFT ? x : align == RIGHT ? x - w : x - w / 2, y, size, color, fSpace);
        return w;
    }

    // Text of several lines, or only its height
    float block(bool bDraw, const std::string& s, float x, float y, float width, float size, Color color, Font& font, int align, int most)
    {
        size *= u;
        std::vector<std::string> l;
        std::string now;
        size_t i = 0;
        while (i < s.size())
        {
            size_t e = s.find(' ', i);
            if (e == std::string::npos)
                e = s.size();
            std::string word = s.substr(i, e - i), with = now.empty() ? word : now + " " + word;
            if (now.empty() || font.Width(with, size) <= width)
                now = with;
            else
            {
                l.push_back(now);
                now = word;
            }
            while (now.size() > 1 && font.Width(now, size) > width)     // a word too long for a line
            {
                size_t n = now.size() - 1;
                while (n > 1 && font.Width(now.substr(0, n), size) > width)
                    n--;
                l.push_back(now.substr(0, n));
                now = now.substr(n);
            }
            i = e + 1;
        }
        if (!now.empty())
            l.push_back(now);
        if ((int)l.size() > most)
        {
            l.resize((size_t)most);
            std::string& last = l.back();
            while (!last.empty() && font.Width(last + "\x85", size) > width)
                last.pop_back();
            last += "\x85";
        }
        float k = font.Scale(size), high = (float)(font.nAscent - font.nDescent) * k;
        if (bDraw)
            for (size_t n = 0; n < l.size(); n++)
            {
                float by = y + high * n + font.nAscent * k;
                if (by + high > c.clip.t && by - high < c.clip.b)
                    c.Text(font, l[n], align == CENTER ? x + (width - font.Width(l[n], size)) / 2 : x, by, size, color);
            }
        return high * l.size();
    }

    void icon(const std::string& name, float x, float y, float side, float alpha)
    {
        auto i = f.pictures.find(name);
        if (i == f.pictures.end() || !i->second)
            return;
        Rect r = R(x - side / 2, y - side / 2, x + side / 2, y + side / 2);
        c.Round = r;
        c.fRound = side * .12f;
        c.Image(*i->second, r, alpha);
        c.fRound = -1;
    }

    void ground()
    {
        static std::vector<unsigned char>& s_Kept = *new std::vector<unsigned char>;    // (it is always the same)
        if (!s_Kept.empty())
        {
            c.p = s_Kept;
            return;
        }
        c.Clear();
        float round = 44 * u;
        Ink g(0xf016284a, 0xf00c1427, 0xf01a1230, at);
        c.Box(at, round, g);
        c.Round = at;
        c.fRound = round;
        for (int i = 1; i <= 6; i++)
            c.Circle(at.r - 130 * u, at.b - 330 * u, i * 92 * u, i % 2 == 0 ? 0x0affb52e : 0x0a59dcf5, 46 * u);
        c.fRound = -1;
        for (int i = 4; i >= 0; i--)
        {
            Color a = (Color)(i == 0 ? 255 : 52 / i) << 24;
            c.Box(In(at, -i * 3 * u), round + i * 3 * u, Ink(a | (SKY & 0xffffff), a | 0x3f74d8, a | 0xffb02e, at), (i == 0 ? 4 : 5) * u);
        }
        s_Kept = c.p;
    }

    void bar(float x, float y, float w, float h, int now, int most, Color color, const char* label)
    {
        text(label, x + 2 * u, y + h * .5f, 27, GREY, s_Bold, LEFT, 0);
        text(std::to_string(now), x + w - 2 * u, y + h * .56f, 42, WHITE, s_Bold, RIGHT, 0);
        Rect r = R(x, y + h - 16 * u, x + w, y + h);
        c.Box(r, 8 * u, 0x26a9c8ff);
        float part = std::min(1.0f, now / (float)most);
        if (part > 0)
        {
            Rect was = c.clip;
            c.clip.r = std::min(c.clip.r, x + w * part);
            c.Box(r, 8 * u, Ink(color, Mix(color, 0xffffffff, .45f), x, 0, x + w, 0));
            c.clip = was;
        }
    }

    void draw()
    {
        c.NoClip();
        ground();
        float m = 32 * u, head = at.t + 176 * u, foot = at.b - 140 * u;
        if (f.mode == "menu")
        {
            if (f.tab == KEYS)
                board(R(at.l + m * .4f, at.t + m + 60 * u, at.r - m * .4f, foot - m * .6f));
            else
                idle();
            cross();
            footer(m, foot);
            return;
        }
        header(m, head);
        if (f.tab == KEYS && f.choices.empty())
        {
            board(R(at.l + m * .4f, head + m * .5f, at.r - m * .4f, foot - m * .6f));
            footer(m, foot);
            return;
        }
        float row = f.choices.empty() ? keys(m, head + m * .5f) : 0;
        Rect body = R(at.l + m, head + m + row, at.r - m, foot - m * .6f);
        if (!f.choices.empty())
            talk(body);
        else
        {
            if (f.tab == GEAR && f.ammo.size() > 1)
                body.b -= kinds(body);
            c.clip = R(at.l, body.t, at.r, body.b);
            for (int pass = 0; pass < 2; pass++)
            {
                // (how long it is, first: it may have to be scrolled back)
                bool bDraw = pass == 1;
                float all = f.tab == GEAR ? gear(body, bDraw) : f.tab == GOALS ? goals(body, bDraw) : messages(body, bDraw);
                f.scrollMax[f.tab] = std::max(0.0f, all - body.h());
                f.scroll[f.tab] = std::min(f.scroll[f.tab], f.scrollMax[f.tab]);
            }
            c.NoClip();
            if (f.scrollMax[f.tab] > 0)
            {
                float h = body.h(), k = h * h / (h + f.scrollMax[f.tab]), y = body.t + (h - k) * f.scroll[f.tab] / f.scrollMax[f.tab];
                c.Box(R(at.r - 18 * u, y, at.r - 12 * u, y + k), 3 * u, 0x9059dcf5);
            }
        }
        footer(m, foot);
    }

    void idle()
    {
        float x = at.cx(), y = at.cy() - 120 * u;
        for (int i = 0; i < 5; i++)
        {
            float a = i * 72 * 0.0174533f, px = x + sinf(a) * 120 * u, py = y - cosf(a) * 120 * u;
            c.Line(px - sinf(a) * 30 * u, py + cosf(a) * 30 * u, px + sinf(a) * 30 * u, py - cosf(a) * 30 * u, 120 * u, i % 2 == 0 ? ORANGE : 0xffffc94a);
        }
        c.Circle(x, y, 52 * u, YELLOW);
        block(true, "Weapons, objectives and messages show up here while you play.", x - 420 * u, y + 270 * u, 840 * u, 42, GREY, s_Plain, CENTER, 3);
    }

    void cross()
    {
        float right = at.r - 32 * u;
        Rect r = R(right - 56 * u, at.t + 15 * u, right, at.t + 71 * u);
        card(r, pressed("close") ? BLUE : CELL, 28);
        float k = 11 * u;
        c.Line(r.cx() - k, r.cy() - k, r.cx() + k, r.cy() + k, 4 * u, WHITE);
        c.Line(r.cx() - k, r.cy() + k, r.cx() + k, r.cy() - k, 4 * u, WHITE);
        put(R(right - 130 * u, at.t, at.r, at.t + 84 * u), "close");
    }

    void header(float m, float bottom)
    {
        float x = at.l + m, right = at.r - m, half = at.l + at.w() * .56f;
        c.Box(R(x, at.t + 24 * u, x + 8 * u, at.t + 62 * u), 4 * u, ORANGE);
        if (f.bSay)
            text("Say: " + f.say + "_", x + 26 * u, at.t + 57 * u, 38, YELLOW, s_Bold, LEFT, right - x - 120 * u, true);
        else
        {
            std::string t = f.title;
            for (char& ch : t)
                if ((ch >= 'a' && ch <= 'z') || ((unsigned char)ch >= 0xe0 && (unsigned char)ch != 0xf7 && (unsigned char)ch != 0xff))
                    ch -= 32;
            text(t, x + 26 * u, at.t + 57 * u, 38, WHITE, s_Bold, LEFT, right - x - 200 * u, false, .08f);
        }
        c.Box(R(x, at.t + 82 * u, right, at.t + 84 * u), 0, Ink(0xc059dcf5, 0x0059dcf5, x, 0, right, 0));
        cross();
        float y = at.t + 100 * u, w = (half - x - m) / 2;
        bar(x, y, w, 62 * u, f.health, f.maxHealth, f.health * 4 <= f.maxHealth ? 0xffff5a3c : RED, "HEALTH");
        bar(x + w + m, y, w, 62 * u, f.armor, f.maxArmor, ARMOR, "ARMOR");
        y -= 6 * u;
        if (f.clip >= 0)
        {
            float e = right;
            e -= text(" / " + std::to_string(f.rest), e, bottom - 18 * u, 52, GREY, s_Bold, RIGHT, 0);
            e -= text(std::to_string(f.clip), e, bottom - 18 * u, 72, YELLOW, s_Bold, RIGHT, 0);
            icon(f.clipIcon, e - 56 * u, y + 31 * u, 72 * u, 1);
        }
    }

    float keys(float m, float top)
    {
        bool live = f.mode == "play";
        float gap = 8 * u, h = 138 * u, w = (at.w() - 2 * m - 9 * gap) / 10;
        for (int n = 1; n <= 10; n++)
        {
            float x = at.l + m + (n - 1) * (w + gap);
            Rect r = R(x, top, x + w, top + h);
            if (n == 10)
            {
                card(r, pressed("holster") && live ? ORANGE : BLUE, 20);
                text("HOLSTER", r.cx(), r.cy() + 9 * u, 24, live ? WHITE : LINE, s_Bold, CENTER, 0);
                if (live)
                    put(r, "holster");
                break;
            }
            const Item* i = NULL;
            for (const Item& k : f.keys)
                if (k.key == n)
                    i = &k;
            bool have = i && i->have, on = have && i->on, set = f.flash == "key " + std::to_string(n);
            std::string act = "slot " + std::to_string(n);
            card(r, set ? GREEN : on ? ORANGE : pressed(act) && live ? BLUE : CELL, 20);
            text(std::to_string(n), r.l + 13 * u, r.t + 36 * u, 30, set || on ? INK : have ? WHITE : GREY, s_Bold, LEFT, 0);
            if (have)
            {
                icon(i->icon, r.cx(), r.b - 50 * u, 88 * u, live || on ? 1 : .47f);
                if (i->count >= 0)
                    text(std::to_string(i->count), r.r - 12 * u, r.t + 35 * u, 26, set || on ? INK : YELLOW, s_Bold, RIGHT, 0);
            }
            if (live)
                put(r, act);
        }
        return h + gap;
    }

    void footer(float m, float top)
    {
        int n = PAGES + 3;
        float gap = 12 * u, w = (at.w() - 2 * m - (n - 1) * gap) / n, x = at.l + m, bottom = at.b - m * .8f;
        bool play = f.mode == "play", load = play || f.mode == "dead";
        for (int i = 0; i < n; i++, x += w + gap)
        {
            Rect r = R(x, top, x + w, bottom);
            bool page = i < PAGES, hud = i == PAGES, save = i == PAGES + 1;
            std::string act = page ? "tab " + std::to_string(i) : hud ? "hud" : save ? "save" : "load", label = page ? s_Tabs[i] : hud ? (f.hud ? "HUD is on" : "HUD is off") : save ? "Quick save" : "Quick load";
            bool on = page && f.tab == i && f.choices.empty(), off = page ? !f.choices.empty() : hud ? false : save ? !play : !load, sure = f.armed == act;
            Color back = on ? SKY : sure ? RED : f.flash == act ? GREEN : CELL;
            if (pressed(act) && !off)
                back = on ? SKY : BLUE;
            card(r, back, 30);
            if (sure)
                label = "Tap again to load";
            if (f.flash == act)
                label = "Saving";
            float h = block(false, label, 0, 0, w - gap, 34, WHITE, s_Bold, CENTER, 2);
            block(true, label, x + gap / 2, r.cy() - h / 2, w - gap, 34, back == GREEN || back == SKY ? INK : off ? LINE : WHITE, s_Bold, CENTER, 2);
            bool news = (i == GOALS && f.goalsNow != f.goalsSeen && !f.goals.empty()) ||
                (i == TALK && !f.lines.empty() && f.lines.back().number > f.linesSeen);
            if (news && !on)
                c.Circle(r.r - 24 * u, r.t + 24 * u, 11 * u, ORANGE);
            if (!off)
                put(r, act);
        }
    }

    void cell(const Rect& r, const Item& i, const std::string& act, bool live, bool wide)
    {
        Color back = i.on ? ORANGE : pressed(act) && live ? BLUE : CELL, ink = i.on ? INK : live ? WHITE : GREY;
        card(r, back, 24);
        std::string count = i.count < 0 ? "" : std::to_string(i.count);
        float alpha = live || i.on ? 1 : .47f;
        if (wide)
        {
            float side = r.h() * .72f;
            icon(i.icon, r.l + r.h() / 2, r.cy(), side, alpha);
            float n = text(count, r.r - 18 * u, r.cy() + 13 * u, 38, i.on ? INK : YELLOW, s_Bold, RIGHT, 0);
            float w = r.w() - r.h() - n - 34 * u, h = block(false, i.name, 0, 0, w, 32, ink, s_Bold, LEFT, 2);
            block(true, i.name, r.l + r.h(), r.cy() - h / 2, w, 32, ink, s_Bold, LEFT, 2);
        }
        else
        {
            float name = 72 * u, side = std::min(r.h() - name - 26 * u, 144 * u);
            float n = text(count, r.r - 14 * u, r.t + 38 * u, 34, i.on ? INK : YELLOW, s_Bold, RIGHT, 0);
            float x = std::min(r.cx(), count.empty() ? r.r : r.r - n - 24 * u - side / 2);
            icon(i.icon, std::max(x, r.l + 12 * u + side / 2), r.t + 12 * u + side / 2, side, alpha);
            float w = r.w() - 16 * u, h = block(false, i.name, 0, 0, w, 30, ink, s_Bold, CENTER, 2);
            block(true, i.name, r.l + 8 * u, r.b - 10 * u - name / 2 - h / 2, w, 30, ink, s_Bold, CENTER, 2);
        }
    }

    float kinds(const Rect& body)
    {
        bool live = f.mode == "play";
        float n = (float)f.ammo.size(), gap = 14 * u, h = 118 * u, x = body.l, w = std::min((body.w() - gap * (n - 1)) / n, 420 * u);
        for (const Item& i : f.ammo)
        {
            Rect r = R(x, body.b - h, x + w, body.b);
            std::string act = "ammo " + std::to_string(i.id);
            cell(r, i, act, live, true);
            if (live)
                put(r, act);
            x += w + gap;
        }
        return h + gap;
    }

    float gear(const Rect& body, bool bDraw)
    {
        bool live = f.mode == "play";
        float gap = 14 * u, y = body.t - f.scroll[GEAR];
        if (f.weapons.empty())
        {
            if (bDraw)
                block(true, "Nothing carried.", body.l, body.t + 40 * u, body.w(), 42, GREY, s_Plain, CENTER, 1);
            return 0;
        }
        int n = (int)f.weapons.size(), cols = 4, rows;
        float h;
        for (;; cols++)
        {
            rows = (n + cols - 1) / cols;
            h = (body.h() - gap * (rows - 1)) / rows;
            if (h >= 186 * u || cols == 6)
                break;
        }
        h = std::max(186 * u, std::min(h, 236 * u));
        float w = (body.w() - gap * (cols - 1)) / cols;
        for (int i = 0; bDraw && i < n; i++)
        {
            float x = body.l + (i % cols) * (w + gap), top = y + (i / cols) * (h + gap);
            Rect r = R(x, top, x + w, top + h), s = r;
            if (r.b <= body.t || r.t >= body.b)
                continue;
            std::string act = "weapon " + std::to_string(f.weapons[(size_t)i].id);
            cell(r, f.weapons[(size_t)i], act, live, false);
            s.t = std::max(s.t, body.t), s.b = std::min(s.b, body.b);
            if (live)
                put(s, act);
        }
        return rows * (h + gap) - gap;
    }

    float goals(const Rect& body, bool bDraw)
    {
        float y = body.t - f.scroll[GOALS] + 10 * u, y0 = y, side = 52 * u;
        if (f.goals.empty() && bDraw)
            block(true, "No objectives yet.", body.l, body.t + 40 * u, body.w(), 42, GREY, s_Plain, CENTER, 1);
        for (const Goal& g : f.goals)
        {
            float x = body.l + 8 * u, tx = x + side + 26 * u, w = body.r - tx - 20 * u;
            float h = block(false, g.text, 0, 0, w, 44, WHITE, s_Plain, LEFT, 9), row = std::max(h, side);
            if (bDraw)
            {
                Rect b = R(x, y + row / 2 - side / 2, x + side, y + row / 2 + side / 2);
                c.Box(b, 8 * u, g.done ? LINE : ORANGE, 5 * u);
                if (g.done)
                {
                    c.Line(b.l + side * .22f, b.t + side * .5f, b.l + side * .43f, b.t + side * .75f, 8 * u, GREEN);
                    c.Line(b.l + side * .43f, b.t + side * .75f, b.l + side * .85f, b.t + side * .15f, 8 * u, GREEN);
                }
                block(true, g.text, tx, y + row / 2 - h / 2, w, 44, g.done ? GREY : WHITE, s_Plain, LEFT, 9);
            }
            y += row + 34 * u;
        }
        return y - y0;
    }

    float messages(const Rect& body, bool bDraw)
    {
        float x = body.l + 8 * u, w = body.w() - 40 * u, pad = 22 * u, total = 0;
        if (f.lines.empty())
        {
            if (bDraw)
                block(true, "Nothing said or read yet.", body.l, body.t + 40 * u, body.w(), 42, GREY, s_Plain, CENTER, 1);
            return 0;
        }
        std::vector<float> h;
        for (const Said& l : f.lines)
        {
            bool note = l.kind == NOTE;
            h.push_back(block(false, l.text, 0, 0, note ? w - 2 * pad : w, 40, WHITE, s_Plain, LEFT, 20) + (note ? 2 * pad : 0));
            total += h.back() + 24 * u;
        }
        float y = total < body.h() ? body.b - total : body.t - f.scroll[TALK];      // the newest at the bottom
        for (size_t i = 0; bDraw && i < h.size(); i++)
        {
            const Said& l = f.lines[i];
            if (y + h[i] > body.t && y < body.b)
            {
                if (l.kind == NOTE)
                {
                    c.Box(R(x, y, x + w, y + h[i]), 6 * u, PAPER);
                    block(true, l.text, x + pad, y + pad, w - 2 * pad, 40, INK, s_Plain, LEFT, 20);
                }
                else
                    block(true, l.text, x, y, w, 40, l.kind == SPOKEN ? 0xffffff9a : SKY, s_Plain, LEFT, 20);
            }
            y += h[i] + 24 * u;
        }
        return total;
    }

    void talk(const Rect& body)
    {
        std::string said;
        for (const Said& l : f.lines)
            if (l.kind == SPOKEN)
                said = l.text;
        float y = body.t + 10 * u;
        if (!said.empty())
            y += block(true, said, body.l + 8 * u, y, body.w() - 16 * u, 42, 0xffffff9a, s_Plain, LEFT, 5) + 34 * u;
        for (size_t i = 0; i < f.choices.size(); i++)
        {
            float w = body.w() - 60 * u, h = block(false, f.choices[i], 0, 0, w, 44, WHITE, s_Bold, LEFT, 3);
            Rect r = R(body.l, y, body.r, y + h + 60 * u);
            std::string act = "choice " + std::to_string(i);
            card(r, pressed(act) ? ORANGE : BLUE, 26);
            block(true, f.choices[i], r.l + 30 * u, r.t + 30 * u, w, 44, WHITE, s_Bold, LEFT, 3);
            put(r, act);
            y = r.b + 18 * u;
        }
    }

    void board(const Rect& body)
    {
        float gap = 7 * u, h = (body.h() + gap) / ROWS, one = (body.w() + gap) / 14, y = body.t;
        bool up = f.Shifted();
        int i = 0;
        for (int row = 0; row < ROWS; row++, y += h)
        {
            float x = body.l;
            for (int n = 0; n < s_Rows[row].n; n++, i++)
            {
                const Key& k = s_Rows[row].p[n];
                Rect take = R(x, y, x + k.fWide * one, y + h), r = R(x, y, take.r - gap, take.b - gap);
                bool lit = (IsShift(k) && f.next) || (k.nCode == SDL_SCANCODE_CAPSLOCK && f.caps), now = f.held[i] > 0;
                card(r, now ? BLUE : lit ? SKY : CELL, 16);
                Color ink = lit && !now ? INK : WHITE;
                if (k.pName && k.pName[1])
                    text(k.pName, r.cx(), r.cy() + 11 * u, 30, ink, s_Bold, CENTER, 0);
                else if (k.pName)               // an arrow
                {
                    char d = k.pName[0];
                    float dx = d == 'r' ? 1.0f : d == 'l' || d == '<' ? -1.0f : 0.0f, dy = d == 'd' ? 1.0f : d == 'u' ? -1.0f : 0.0f, s = 17 * u;
                    float ex = r.cx() + dx * s, ey = r.cy() + dy * s, t = 11 * u;
                    c.Line(r.cx() - dx * s, r.cy() - dy * s, ex, ey, 5 * u, ink);
                    c.Line(ex, ey, ex - dx * t + dy * t, ey - dy * t + dx * t, 5 * u, ink);
                    c.Line(ex, ey, ex - dx * t - dy * t, ey - dy * t - dx * t, 5 * u, ink);
                }
                else if (IsLetter(k))
                    text(up != f.caps ? k.pHigh : k.pLow, r.cx(), r.cy() + 17 * u, 48, ink, s_Bold, CENTER, 0);
                else
                {
                    text(up ? k.pHigh : k.pLow, r.cx(), r.cy() + 26 * u, 46, ink, s_Bold, CENTER, 0);
                    text(up ? k.pLow : k.pHigh, r.r - 12 * u, r.t + 32 * u, 26, GREY, s_Bold, RIGHT, 0);
                }
                put(take, "kb " + std::to_string(i));
                x += k.fWide * one;
            }
        }
    }
};

// ---- the two threads ------------------------------------------------------------------------------------------

// (never taken down: the thread may still wait for them as the program ends)
std::mutex& s_Lock = *new std::mutex;           // for all of these
std::condition_variable& s_Wake = *new std::condition_variable;
Face& s_Face = *new Face;
std::vector<Spot>& s_Spots = *new std::vector<Spot>;    // of the last picture
std::vector<unsigned char>& s_Pixels = *new std::vector<unsigned char>;
bool s_bNewPixels, s_bDirty, s_bWorker;
bool s_bOpen;

void Worker()
{
    s_Bold.Load(s_RobotoBold);
    s_Plain.Load(s_RobotoPlain);
    Canvas& s_Canvas = *new Canvas;
    for (;;)
    {
        std::unique_lock<std::mutex> lock(s_Lock);
        s_Wake.wait(lock, [] { return s_bDirty && s_bOpen; });
        s_bDirty = false;
        Painter p(s_Canvas, s_Face);
        lock.unlock();
        p.draw();
        lock.lock();
        s_Spots = std::move(p.spots);
        for (int i = 0; i < PAGES; i++)
        {
            s_Face.scrollMax[i] = p.f.scrollMax[i];
            s_Face.scroll[i] = std::min(s_Face.scroll[i], p.f.scrollMax[i]);
        }
        if (p.f.choices.empty() && p.f.mode != "menu")
        {
            if (p.f.tab == GOALS)
                s_Face.goalsSeen = p.f.goalsNow;
            if (p.f.tab == TALK && !p.f.lines.empty())
                s_Face.linesSeen = p.f.lines.back().number;
        }
        s_Pixels = s_Canvas.p;
        s_bNewPixels = true;
    }
}

void Dirty()                                    // (with the lock)
{
    s_bDirty = true;
    if (!s_bWorker && s_bOpen)
    {
        s_bWorker = true;
        std::thread(Worker).detach();
    }
    s_Wake.notify_one();
}

// ---- touching ------------------------------------------------------------------------------------------------

struct Timer { Uint32 nAt; bool bOn; void In(int nMs) { nAt = SDL_GetTicks() + nMs; bOn = true; } bool Due() { return bOn && (Sint32)(SDL_GetTicks() - nAt) >= 0 && (bOn = false, true); } };
Timer s_Disarm, s_Hold, s_Again, s_Ending;
int   s_nEnding = -1;                           // a key that was let go of too soon for the game to see
Uint32 s_nSince;
int   s_nKey = -1, s_nLast = -1;                // the key under the finger; the one that repeats
bool  s_bUsed, s_bDrag;
float s_fDownY, s_fLastY;
int   s_nBefore = -1;
unsigned char s_Keys[SDL_NUM_SCANCODES];        // what is held on this keyboard, for GetAsyncKeyState

void Send(const Key& k, bool bDown, const char* pText)
{
    SDL_Event e;
    memset(&e, 0, sizeof(e));
    e.type = bDown ? SDL_KEYDOWN : SDL_KEYUP;
    e.key.state = bDown ? SDL_PRESSED : SDL_RELEASED;
    e.key.repeat = bDown && s_Keys[k.nCode] ? 1 : 0;
    s_Keys[k.nCode] = bDown;
    if (SDL_Window* w = plat_SDLWindow())
        e.key.windowID = SDL_GetWindowID(w);
    e.key.keysym.scancode = (SDL_Scancode)k.nCode;
    e.key.keysym.sym = k.nSym;
    e.key.keysym.mod = (Uint16)((s_Keys[SDL_SCANCODE_LSHIFT] ? KMOD_LSHIFT : 0) | (s_Keys[SDL_SCANCODE_RSHIFT] ? KMOD_RSHIFT : 0) |
                                (s_Keys[SDL_SCANCODE_LCTRL] ? KMOD_LCTRL : 0) | (s_Keys[SDL_SCANCODE_LALT] ? KMOD_LALT : 0));
    SDL_PushEvent(&e);
    if (bDown && pText && !(e.key.keysym.mod & (KMOD_CTRL | KMOD_ALT)))
    {
        SDL_Event t;
        memset(&t, 0, sizeof(t));
        t.type = SDL_TEXTINPUT;
        t.text.windowID = e.key.windowID;
        snprintf(t.text.text, sizeof(t.text.text), "%s", pText);
        SDL_PushEvent(&t);
    }
}
const char* Types(const Key& k)
{
    return !k.pLow ? NULL : s_Face.Shifted() != (IsLetter(k) && s_Face.caps) ? k.pHigh : k.pLow;
}
void Up(int i)
{
    if (s_Face.held[i] <= 0)
        return;
    const Key& k = KeyOf(i);
    s_Face.held[i] = 0;
    Send(k, false, NULL);
    if (IsShift(k) && !s_bUsed)
        s_Face.next = true;
    Dirty();
}
void Press(int i)
{
    const Key& k = KeyOf(i);
    if (s_nEnding >= 0)
        Up(s_nEnding), s_nEnding = -1, s_Ending.bOn = false;
    s_Face.held[i] = 1;
    s_nSince = SDL_GetTicks();
    if (k.nCode == SDL_SCANCODE_CAPSLOCK)
        s_Face.caps = !s_Face.caps;
    else if (IsShift(k))
    {
        s_bUsed = s_Face.next;                  // (tapped twice: not after all)
        s_Face.next = false;
    }
    else
        s_bUsed = true;
    const char* p = Types(k);
    // (shift that was only tapped goes with it, for what looks at keys)
    Send(k, true, p);
    if (k.pLow)
        s_Face.next = false;
    s_nLast = Repeats(k) ? i : -1;
    if (s_nLast >= 0)
        s_Again.In(450);
    Dirty();
}
void Release(int i)
{
    if (s_nLast == i)
        s_nLast = -1, s_Again.bOn = false;
    int nLeft = 60 - (int)(SDL_GetTicks() - s_nSince);      // (the game looks once a frame)
    if (nLeft <= 0)
        Up(i);
    else
        s_nEnding = i, s_Ending.In(nLeft);
}
void ReleaseAll()
{
    s_Again.bOn = s_Ending.bOn = false;
    s_nLast = s_nKey = s_nEnding = -1;
    for (int i = 0; i < KEYS_IN_ALL; i++)
        if (s_Face.held[i] > 0)
        {
            s_Face.held[i] = 0;
            Send(KeyOf(i), false, NULL);
        }
    s_Face.next = false;
}

void Close()
{
    ReleaseAll();
    s_Hold.bOn = false;
    s_Face.down.clear();
    s_bOpen = false;
}

void Act(const std::string& s)
{
    bool sure = s_Face.armed == s;
    s_Disarm.bOn = false;
    s_Face.armed.clear();
    s_Face.flash.clear();
    if (s.compare(0, 4, "tab ") == 0)
    {
        ReleaseAll();
        s_Face.tab = s[4] - '0';
        return;
    }
    if (s == "load" && !sure)                   // this loses something: twice
    {
        s_Face.armed = s;
        s_Disarm.In(3000);
        return;
    }
    if (s == "close")
    {
        Close();
        return;
    }
    if (s.compare(0, 5, "slot ") == 0)
    {
        for (const Item& i : s_Face.keys)
            if (i.have && i.key == atoi(s.c_str() + 5))
                plat_PanelTouched(("weapon " + std::to_string(i.id)).c_str());
        return;
    }
    if (s == "save")
    {
        s_Face.flash = s;
        s_Disarm.In(1200);
    }
    plat_PanelTouched(s.c_str());
}

int Num(const std::string& s) { return atoi(s.c_str()); }
std::string Plain(const std::string& s)         // (some names have these around them)
{
    std::string o;
    for (char c : s)
        if (c != '<' && c != '>')
            o += c;
    return o;
}

} // namespace

void watch_Picture(const char* pName, int nWidth, int nHeight, const unsigned int* pPixels)
{
    auto p = std::make_shared<Picture>();
    p->w = nWidth, p->h = nHeight;
    p->p.assign(pPixels, pPixels + (size_t)nWidth * nHeight);
    std::lock_guard<std::mutex> lock(s_Lock);
    s_Face.pictures[Lower(pName)] = p;
    Dirty();
}

void watch_State(const char* pState)
{
    std::lock_guard<std::mutex> lock(s_Lock);
    Face& f = s_Face;
    std::string was = f.mode, all;
    int nWas = f.lines.empty() ? -1 : f.lines.back().number;
    f.weapons.clear(), f.ammo.clear(), f.keys.clear(), f.goals.clear(), f.choices.clear(), f.lines.clear();
    f.clip = -1;
    f.bSay = false;
    for (const char* p = pState; *p;)
    {
        const char* e = strchr(p, '\n');
        std::string row(p, e ? (size_t)(e - p) : strlen(p));
        p = e ? e + 1 : p + strlen(p);
        std::vector<std::string> v;
        for (size_t i = 0;;)
        {
            size_t t = row.find('\t', i);
            v.push_back(row.substr(i, t == std::string::npos ? t : t - i));
            if (t == std::string::npos)
                break;
            i = t + 1;
        }
        const std::string& k = v[0];
        size_t n = v.size();
        if (k == "mode" && n > 1) f.mode = v[1];
        else if (k == "title" && n > 1) f.title = v[1];
        else if (k == "hud" && n > 1) f.hud = Num(v[1]) != 0;
        else if (k == "typed" && n > 1) f.say = v[1], f.bSay = true;
        else if (k == "health" && n > 2) f.health = Num(v[1]), f.maxHealth = std::max(1, Num(v[2]));
        else if (k == "armor" && n > 2) f.armor = Num(v[1]), f.maxArmor = std::max(1, Num(v[2]));
        else if (k == "clip" && n > 3) f.clip = Num(v[1]), f.rest = Num(v[2]), f.clipIcon = Lower(v[3]);
        else if ((k == "weapon" || k == "ammo") && n > 5)
        {
            Item i;
            i.id = Num(v[1]), i.name = Plain(v[2]), i.icon = Lower(v[3]), i.on = v[4] == "1", i.count = Num(v[5]);
            i.gadget = n > 6 && v[6] == "1";
            (k == "weapon" ? f.weapons : f.ammo).push_back(i);
        }
        else if (k == "key" && n > 7)
        {
            Item i;
            i.key = Num(v[1]), i.id = Num(v[2]), i.name = Plain(v[3]), i.icon = Lower(v[4]), i.on = v[5] == "1", i.count = Num(v[6]);
            i.have = v[7] == "1";
            f.keys.push_back(i);
        }
        else if (k == "goal" && n > 2)
        {
            f.goals.push_back({ v[1] == "1", v[2] });
            all += row + "\n";
        }
        else if (k == "choice" && n > 1) f.choices.push_back(v[1]);
        else if (k == "line" && n > 3) f.lines.push_back({ Num(v[1]), Num(v[2]), v[3] });
    }
    int nNow = f.lines.empty() ? -1 : f.lines.back().number;
    if (nNow != nWas && f.scroll[TALK] >= f.scrollMax[TALK] - 1)
        f.scroll[TALK] = 1e9f;                  // (as it is drawn it is brought to the end)
    f.goalsNow = all;
    if (f.first && f.mode != "menu")            // (what was there before is no news)
    {
        f.first = false;
        f.goalsSeen = all;
        f.linesSeen = nNow;
    }
    if (was != f.mode)
        f.armed.clear(), f.flash.clear();
    Dirty();
}

bool watch_IsOpen() { return s_bOpen; }

void watch_Open(bool bOpen)
{
    std::lock_guard<std::mutex> lock(s_Lock);
    if (bOpen == s_bOpen)
        return;
    if (!bOpen)
    {
        Close();
        return;
    }
    s_bOpen = true;
    s_Face.scroll[TALK] = 1e9f;
    Dirty();
}

void watch_Typing(bool bOn)
{
    static bool s_bOpened;
    if (bOn && !s_bOpen)
    {
        s_bOpened = true;
        watch_Open(true);
    }
    else if (!bOn && s_bOpened)
    {
        s_bOpened = false;
        watch_Open(false);
    }
    std::lock_guard<std::mutex> lock(s_Lock);
    if (bOn && s_Face.tab != KEYS)
    {
        s_nBefore = s_Face.tab;
        Act("tab " + std::to_string((int)KEYS));
    }
    else if (!bOn && s_nBefore >= 0)
    {
        if (s_Face.tab == KEYS)
            Act("tab " + std::to_string(s_nBefore));
        s_nBefore = -1;
    }
    Dirty();
}

void watch_Update()
{
    if (s_Disarm.Due())
    {
        std::lock_guard<std::mutex> lock(s_Lock);
        s_Face.armed.clear(), s_Face.flash.clear();
        Dirty();
    }
    if (s_Ending.Due())
    {
        std::lock_guard<std::mutex> lock(s_Lock);
        Up(s_nEnding);
        s_nEnding = -1;
    }
    if (s_Again.Due() && s_nLast >= 0)
    {
        std::lock_guard<std::mutex> lock(s_Lock);
        Send(KeyOf(s_nLast), true, Types(KeyOf(s_nLast)));
        s_Again.In(45);
    }
    if (s_Hold.Due())                           // a key held down takes the weapon in hand
    {
        std::lock_guard<std::mutex> lock(s_Lock);
        if (s_Face.down.compare(0, 5, "slot ") == 0 && !s_bDrag && s_Face.mode == "play")
        {
            std::string s = "key " + s_Face.down.substr(5);
            s_Face.down.clear();
            s_Face.armed.clear();
            s_Face.flash = s;
            s_Disarm.In(1000);
            plat_PanelTouched(s.c_str());
            plat_VRBuzz(1, 600, 60);
            Dirty();
        }
    }
}

void watch_Touch(int nWhat, float x, float y)
{
    std::lock_guard<std::mutex> lock(s_Lock);
    if (!s_bOpen)
        return;
    const Spot* s = NULL;
    for (const Spot& i : s_Spots)
        if (i.r.has(x, y))
            s = &i;
    if (nWhat > 0)
    {
        s_Face.down.clear();
        s_bDrag = false;
        s_fDownY = s_fLastY = y;
        s_Hold.bOn = false;
        if (s)
            plat_VRBuzz(1, 350, 20);
        if (s && s->act.compare(0, 3, "kb ") == 0)
            Press(s_nKey = atoi(s->act.c_str() + 3));
        else if (s)
        {
            s_Face.down = s->act;
            if (s->act.compare(0, 5, "slot ") == 0)
                s_Hold.In(600);
        }
        Dirty();
        return;
    }
    if (nWhat < 0)
    {
        s_Hold.bOn = false;
        if (s_nKey >= 0)
            Release(s_nKey);
        s_nKey = -1;
        std::string was = s_Face.down;
        s_Face.down.clear();
        if (!was.empty() && !s_bDrag && s && s->act == was)
            Act(was);
        Dirty();
        return;
    }
    if (s_nKey >= 0)
        return;
    int t = s_Face.tab;
    if (!s_bDrag && fabsf(y - s_fDownY) > 40 && s_Face.choices.empty() && t != KEYS && s_Face.scrollMax[t] > 0 && s_fDownY < WATCH_H - 160)
        s_bDrag = true;
    if (s_bDrag)
    {
        s_Face.scroll[t] = std::max(0.0f, std::min(s_Face.scrollMax[t], s_Face.scroll[t] + s_fLastY - y));
        s_Face.down.clear();
        Dirty();
    }
    s_fLastY = y;
}

void watch_Scroll(float fBy)
{
    std::lock_guard<std::mutex> lock(s_Lock);
    int t = s_Face.tab;
    if (t == KEYS || !s_Face.choices.empty())
        return;
    s_Face.scroll[t] = std::max(0.0f, std::min(s_Face.scrollMax[t], s_Face.scroll[t] + fBy));
    Dirty();
}

bool watch_KeyDown(int n) { return n >= 0 && n < SDL_NUM_SCANCODES && s_Keys[n]; }

bool watch_Pixels(unsigned char* pOut)
{
    std::lock_guard<std::mutex> lock(s_Lock);
    if (!s_bNewPixels)
        return false;
    s_bNewPixels = false;
    memcpy(pOut, s_Pixels.data(), s_Pixels.size());
    return true;
}

void watch_Vitals(float* pHealth, float* pArmor)
{
    std::lock_guard<std::mutex> lock(s_Lock);
    *pHealth = std::min(1.0f, s_Face.health / (float)s_Face.maxHealth);
    *pArmor = std::min(1.0f, s_Face.armor / (float)s_Face.maxArmor);
}

#endif // NOLF_PHONE
