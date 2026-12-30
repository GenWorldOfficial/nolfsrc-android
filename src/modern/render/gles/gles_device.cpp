// gles_device.cpp -- rdev.h on OpenGL ES 3.0: the Android backend.
//
// OpenGL ES has none of the fixed-function pipeline rdev.h is shaped after,
// so this backend keeps that pipeline's state itself and draws with small
// shader programs generated for each combination of it in use (texture
// units and their environments, alpha test, fog, depth clamping). A program
// is made the first time its combination is drawn and kept for the life of
// the context.
//
// Nothing is drawn as it is given. A primitive (rd_Begin to rd_End) becomes
// indexed triangles in one array of the frame's vertices; it joins the draw
// before it when nothing a draw depends on is different, and else begins
// another, noted with its state in a list. A clear is noted there too. The
// list is played (gu_Flush) when the frame is presented, and before that only
// where the difference would show: a read of the picture, a change to a texture
// that something in the list draws with. The core draws the world a polygon at
// a time, a thousand and more a frame, and a phone's driver takes some thirty
// millionths of a second over each draw whatever its size.
//
// So the vertices go to GL once a frame, in one piece, into a buffer the GPU
// is not reading (several take turns). Mapping a piece at a time of a buffer
// already drawn from ran at 5 frames a second on an Adreno 740, as if each
// piece cost a copy of the whole buffer.
//
// Everything draws into an offscreen target at the engine's mode
// (nWidth x nHeight), multisampled when antialiasing is on. rd_Present
// resolves it into a single-sampled copy (what rd_ReadPixels reads as the
// front buffer) and scales that onto the window, keeping its proportions.
// The engine's display mode is therefore an internal resolution: a phone
// can draw at 1280x720 and show it on a 2400x1080 screen.
//
// Depth clamping (the really-close objects: the player's weapon, the menus'
// 3D parts) uses EXT_depth_clamp when the driver has it. rd_NearDepth is done
// in the vertex shader: what lies between the near-depth clip and the
// projection's near plane is given window depth fDepth0..fDepth1 by 1/w,
// which the rasteriser interpolates exactly, so unlike d3d9.ren only a
// triangle that crosses the near plane is approximate, and unlike
// opengl.ren nothing is drawn twice. Geometry nearer than the clip distance
// is clipped with EXT_clip_cull_distance where it exists.
//
// The context is EGL's, on the ANativeWindow* the engine hands over as its
// window (android_platform.cpp). Nothing here is Android-specific: on a
// desktop with EGL and GLES 3 the same file draws on an X11 or Wayland
// window, which is how it can be tried away from a phone. The native
// desktop build (NOLF_SDL) takes SDL's OpenGL ES context on the platform
// layer's window instead, so the same backend is what a PC test runs.

#include "../rdev.h"

#ifndef _WIN32
#include <EGL/egl.h>
#else
typedef void* EGLContext;               // (SDL's context, as elsewhere with NOLF_SDL)
typedef int   EGLint;
#define EGL_NO_CONTEXT NULL
#endif
#include <GLES3/gl3.h>
#ifdef _WIN32
#include "../../../../native/windows/gles_win.h"
#endif
#ifdef NOLF_SDL
#include <SDL.h>
SDL_Window* plat_SDLWindow();           // native/plat
void plat_Log(const char* pFormat, ...);
#include "../../../../native/plat/nolfplat_pad.h"
#include "../../../../native/plat/nolfplat_vr.h"
#include "../../../../native/plat/nolfplat_watch.h"
static SDL_GLContext s_SDLContext;
#endif
#include <math.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <string>
#include <unordered_map>
#include <vector>

#ifdef __ANDROID__
#include <android/log.h>
#endif

const char g_RDDll[] = "gles.ren";
const char g_RDLog[] = "gles.log";
const char g_RDCard[] = "OpenGLES";
RDCaps g_RDCaps;

// The core's console output (mr_main.cpp).
void mr_Print(const char* pFormat, ...);

#ifndef EGL_OPENGL_ES3_BIT
#define EGL_OPENGL_ES3_BIT                  0x0040
#endif
#define GLX_COMPRESSED_RGB_S3TC_DXT1        0x83F0
#define GLX_COMPRESSED_RGBA_S3TC_DXT1       0x83F1
#define GLX_COMPRESSED_RGBA_S3TC_DXT3       0x83F2
#define GLX_COMPRESSED_RGBA_S3TC_DXT5       0x83F3
#define GLX_TEXTURE_MAX_ANISOTROPY          0x84FE
#define GLX_MAX_TEXTURE_MAX_ANISOTROPY      0x84FF
#define GLX_DEPTH_CLAMP                     0x864F
#define GLX_CLIP_DISTANCE0                  0x3000

enum { GU_UNITS = 4 };

// ---- the context and its targets -----------------------------------------------

#ifndef NOLF_SDL
static EGLDisplay s_eglDisplay = EGL_NO_DISPLAY;
static EGLSurface s_eglSurface = EGL_NO_SURFACE;
#endif
static EGLContext s_eglContext = EGL_NO_CONTEXT;

static int    s_nWidth, s_nHeight;      // the target's size: the engine's mode
static int    s_nSamples = 1;
static GLuint s_nDrawFBO, s_nDrawColor, s_nDrawDepth;   // what everything draws into
static GLuint s_nFrontFBO, s_nFrontColor;               // the last presented frame
static GLuint s_nReadFBO, s_nReadColor;                 // a back-buffer read, when multisampled

static bool   s_bHwDepthClamp;          // EXT_depth_clamp
static bool   s_bClipDistance;          // EXT_clip_cull_distance

enum { GU_BUFFERS = 24 };               // more than there are frames on their way at once
static struct { GLuint nVAO, nVBO, nIBO; size_t nV, nI; } s_Buf[GU_BUFFERS];    // and their sizes
static int    s_nBuf;

static void gu_Log(const char* pFormat, ...)
{
    char buf[512];
    va_list args;
    va_start(args, pFormat);
    vsnprintf(buf, sizeof(buf), pFormat, args);
    va_end(args);
#ifdef __ANDROID__
    __android_log_print(ANDROID_LOG_INFO, "nolf", "%s", buf);
#endif
    mr_Print("%s", buf);
}

static bool gu_HasExt(const char* pName)
{
    GLint n = 0;
    glGetIntegerv(GL_NUM_EXTENSIONS, &n);
    for (GLint i = 0; i < n; i++)
    {
        const char* p = (const char*)glGetStringi(GL_EXTENSIONS, (GLuint)i);
        if (p && !strcmp(p, pName))
            return true;
    }
    return false;
}

static void gu_DestroyTargets(void)
{
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    GLuint fbos[3] = { s_nDrawFBO, s_nFrontFBO, s_nReadFBO };
    GLuint rbs[4] = { s_nDrawColor, s_nDrawDepth, s_nFrontColor, s_nReadColor };
    glDeleteFramebuffers(3, fbos);
    glDeleteRenderbuffers(4, rbs);
    s_nDrawFBO = s_nDrawColor = s_nDrawDepth = 0;
    s_nFrontFBO = s_nFrontColor = 0;
    s_nReadFBO = s_nReadColor = 0;
}

static GLuint gu_ColorTarget(GLuint* pColor, int nSamples)
{
    GLuint nFBO = 0;
    glGenRenderbuffers(1, pColor);
    glBindRenderbuffer(GL_RENDERBUFFER, *pColor);
    if (nSamples > 1)
        glRenderbufferStorageMultisample(GL_RENDERBUFFER, nSamples, GL_RGBA8, s_nWidth, s_nHeight);
    else
        glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, s_nWidth, s_nHeight);
    glGenFramebuffers(1, &nFBO);
    glBindFramebuffer(GL_FRAMEBUFFER, nFBO);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, *pColor);
    return nFBO;
}

// The draw target (multisampled when it can be) and the front copy.
static bool gu_CreateTargets(int nSamples)
{
    GLint nMax = 1;
    glGetIntegerv(GL_MAX_SAMPLES, &nMax);
    if (nSamples > nMax)
        nSamples = nMax;
    if (nSamples < 2)
        nSamples = 1;

    for (;;)
    {
        s_nDrawFBO = gu_ColorTarget(&s_nDrawColor, nSamples);
        glGenRenderbuffers(1, &s_nDrawDepth);
        glBindRenderbuffer(GL_RENDERBUFFER, s_nDrawDepth);
        if (nSamples > 1)
            glRenderbufferStorageMultisample(GL_RENDERBUFFER, nSamples, GL_DEPTH24_STENCIL8, s_nWidth, s_nHeight);
        else
            glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, s_nWidth, s_nHeight);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, s_nDrawDepth);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE)
            break;
        gu_DestroyTargets();
        if (nSamples == 1)
        {
            gu_Log("gles.ren: no %dx%d draw target", s_nWidth, s_nHeight);
            return false;
        }
        gu_Log("gles.ren: no %dx multisampled target; antialiasing off", nSamples);
        nSamples = 1;
    }
    s_nSamples = nSamples;

    s_nFrontFBO = gu_ColorTarget(&s_nFrontColor, 1);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
    {
        gu_Log("gles.ren: no front copy target");
        gu_DestroyTargets();
        return false;
    }
    glBindRenderbuffer(GL_RENDERBUFFER, 0);
    glBindFramebuffer(GL_FRAMEBUFFER, s_nDrawFBO);
    return true;
}

#ifdef NOLF_SDL
static GLuint s_nOverlayProgram;
#endif
static void gu_ForgetMeshes(void);
static void gu_DestroyContext(void)
{
    gu_ForgetMeshes();                  // they go with it
#ifdef NOLF_SDL
    s_nOverlayProgram = 0;              // goes with the context
#endif
#ifdef NOLF_SDL
    if (s_SDLContext)
    {
        SDL_GL_MakeCurrent(plat_SDLWindow(), NULL);
        SDL_GL_DeleteContext(s_SDLContext);
    }
    s_SDLContext = NULL;
    s_eglContext = EGL_NO_CONTEXT;
#else
    if (s_eglDisplay == EGL_NO_DISPLAY)
        return;
    eglMakeCurrent(s_eglDisplay, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    if (s_eglContext != EGL_NO_CONTEXT)
        eglDestroyContext(s_eglDisplay, s_eglContext);
    if (s_eglSurface != EGL_NO_SURFACE)
        eglDestroySurface(s_eglDisplay, s_eglSurface);
    eglTerminate(s_eglDisplay);
    s_eglDisplay = EGL_NO_DISPLAY;
    s_eglSurface = EGL_NO_SURFACE;
    s_eglContext = EGL_NO_CONTEXT;
#endif
}

static bool gu_CreateContext(void* hWnd)
{
#ifdef NOLF_SDL
    (void)hWnd;
    s_SDLContext = plat_SDLWindow() ? SDL_GL_CreateContext(plat_SDLWindow()) : NULL;
#ifndef __ANDROID__
    if (!s_SDLContext && plat_SDLWindow())
    {
        // no OpenGL ES here: OpenGL 4.3 has all of ES 3 in it
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
        s_SDLContext = SDL_GL_CreateContext(plat_SDLWindow());
    }
#endif
    if (!s_SDLContext)
    {
        gu_Log("gles.ren: could not make an OpenGL ES 3 context: %s", SDL_GetError());
        return false;
    }
#ifdef _WIN32
    if (const char* pNone = gles_Load([](const char* p) { return SDL_GL_GetProcAddress(p); }))
    {
        gu_Log("gles.ren: this driver has no %s", pNone);
        return false;
    }
#endif
    s_eglContext = (EGLContext)s_SDLContext;   // the "have a context" test elsewhere
    return true;
#else
    s_eglDisplay = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (s_eglDisplay == EGL_NO_DISPLAY || !eglInitialize(s_eglDisplay, NULL, NULL))
    {
        gu_Log("gles.ren: no EGL display");
        s_eglDisplay = EGL_NO_DISPLAY;
        return false;
    }
    // The window only receives the scaled frame: no depth of its own.
    const EGLint attribs[] = {
        EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT,
        EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
        EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8,
        EGL_NONE
    };
    EGLConfig config;
    EGLint nConfigs = 0;
    if (!eglChooseConfig(s_eglDisplay, attribs, &config, 1, &nConfigs) || nConfigs < 1)
    {
        gu_Log("gles.ren: no OpenGL ES 3 configuration");
        return false;
    }
    s_eglSurface = eglCreateWindowSurface(s_eglDisplay, config, (EGLNativeWindowType)hWnd, NULL);
    if (s_eglSurface == EGL_NO_SURFACE)
    {
        gu_Log("gles.ren: could not make a surface on the window (EGL error 0x%x)", eglGetError());
        return false;
    }
    const EGLint ctx[] = { EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE };
    s_eglContext = eglCreateContext(s_eglDisplay, config, EGL_NO_CONTEXT, ctx);
    if (s_eglContext == EGL_NO_CONTEXT ||
        !eglMakeCurrent(s_eglDisplay, s_eglSurface, s_eglSurface, s_eglContext))
    {
        gu_Log("gles.ren: could not make an OpenGL ES 3 context (EGL error 0x%x)", eglGetError());
        return false;
    }
    return true;
#endif
}

// ---- the fixed-function state ------------------------------------------------------

struct GUUnit {
    uint32_t  nTex;
    bool      bEnabled;
    bool      bCombine;                 // the environment is rd_TexCombine's
    RDTexEnv  eEnv;
    RDCombine Combine;
};

struct GUState {
    bool     bBlend, bAlphaTest, bDepthTest, bFog, bScissor, bDepthClamp, bCull;
    RDBlend  eBlendSrc, eBlendDst;
    float    fAlphaRef;
    RDDepthFunc eDepthFunc;
    bool     bDepthMask, bColorMask;
    float    ClearColor[4];
    float    FogColor[3], fFogStart, fFogEnd;
    int      Viewport[4];               // top-left origin, as rdev.h
    float    DepthRange[2];
    int      Scissor[4];
    int      nActive;
    int      nMetal;                    // M-P8-21: 1 + which of s_aMetal; 0: none
    GUUnit   Units[GU_UNITS];
};

static RDMetal s_aMetal[256];           // of the last so many that were drawn
static int     s_nMetal;

static GUState s_S;

// What GL itself was last given, so a draw changes only what differs.
struct GUApplied {
    bool     bValid;
    bool     bBlend, bDepthTest, bScissor, bCull, bHwClamp, bClip, bLayer;
    GLenum   nBlendSrc, nBlendDst, nDepthFunc;
    bool     bDepthMask, bColorMask;
    int      Viewport[4];
    float    DepthRange[2];
    int      Scissor[4];
    GLuint   nProg;
};
static GUApplied s_A;
static bool      s_bLayer;              // the flat picture over a headset's view: its alpha counts
static int       s_nGLActive;           // GL's active texture unit
static uint32_t  s_GLTex[GU_UNITS];     // what GL has bound on each

struct GUAttribFrame {
    uint32_t nMask;
    GUState  S;
};
static std::vector<GUAttribFrame> s_AttribStack;

static float s_NearDepth[4];            // clip, near, depth0, depth1; clip 0: off

// What each texture is, for converting uploads and for REPLACE on RGB.
enum GUKind : uint8_t { GK_NONE, GK_RGBA8, GK_RGB8, GK_RGB565, GK_DXT_ALPHA, GK_DXT_OPAQUE };
static std::vector<uint8_t> s_TexKind;  // indexed by texture name

// The parameters each texture has been given, so that they are given once.
enum { TP_MIN, TP_MAG, TP_S, TP_T, TP_LEVELS, TP_ANISO, TP_COUNT };
struct GUTexParams { GLint v[TP_COUNT]; };
static std::vector<GUTexParams> s_TexParams;    // by texture name; -1: GL's own to start with

static GUKind gu_KindOf(uint32_t nTex)
{
    return nTex < s_TexKind.size() ? (GUKind)s_TexKind[nTex] : GK_NONE;
}

static void gu_SetKind(uint32_t nTex, GUKind eKind)
{
    if (!nTex)
        return;
    if (nTex >= s_TexKind.size())
        s_TexKind.resize(nTex + 64, GK_NONE);
    s_TexKind[nTex] = eKind;
}

static void gu_GLActive(int nUnit)
{
    if (s_nGLActive != nUnit)
    {
        glActiveTexture(GL_TEXTURE0 + nUnit);
        s_nGLActive = nUnit;
    }
}

static void gu_GLBind(int nUnit, uint32_t nTex)
{
    if (s_GLTex[nUnit] != nTex)
    {
        gu_GLActive(nUnit);
        glBindTexture(GL_TEXTURE_2D, nTex);
        s_GLTex[nUnit] = nTex;
    }
}

static void gu_ResetState(void)
{
    memset(&s_S, 0, sizeof(s_S));
    s_S.bDepthTest = true;
    s_S.eDepthFunc = RD_LEQUAL;
    s_S.bDepthMask = true;
    s_S.bColorMask = true;
    s_S.eBlendSrc = RD_ONE;
    s_S.eBlendDst = RD_ZERO;
    s_S.ClearColor[3] = 1.0f;
    s_S.fFogEnd = 1.0f;
    s_S.Viewport[2] = s_nWidth;
    s_S.Viewport[3] = s_nHeight;
    s_S.DepthRange[1] = 1.0f;
    s_S.Scissor[2] = s_nWidth;
    s_S.Scissor[3] = s_nHeight;
    for (int i = 0; i < GU_UNITS; i++)
    {
        s_S.Units[i].eEnv = RD_ENV_MODULATE;
        s_S.Units[i].Combine.fScale = 1.0f;
    }
    memset(&s_A, 0, sizeof(s_A));
    s_AttribStack.clear();
    memset(s_NearDepth, 0, sizeof(s_NearDepth));
    s_nGLActive = -1;
    gu_GLActive(0);
    memset(s_GLTex, 0xFF, sizeof(s_GLTex));
}

// ---- matrices ------------------------------------------------------------------------

struct GUMat { float m[16]; };

enum { GU_MV_DEPTH = 32, GU_P_DEPTH = 8, GU_TEX_DEPTH = 8 };
static GUMat    s_MV[GU_MV_DEPTH], s_P[GU_P_DEPTH], s_Tex[GU_UNITS][GU_TEX_DEPTH];
static int      s_nMV, s_nP, s_nTex[GU_UNITS];
static RDMatrixMode s_eMatMode = RD_MODELVIEW;
// Bumped by every change, so each program uploads only what it has not seen.
static uint32_t s_nMVSerial = 1, s_nPSerial = 1, s_TexSerial[GU_UNITS] = { 1, 1, 1, 1 };

static void gu_Identity(GUMat& M)
{
    memset(M.m, 0, sizeof(M.m));
    M.m[0] = M.m[5] = M.m[10] = M.m[15] = 1.0f;
}

// a = a * b, column-major (GL's glMultMatrix).
static void gu_Mul(GUMat& a, const float* b)
{
    GUMat r;
    for (int c = 0; c < 4; c++)
        for (int row = 0; row < 4; row++)
            r.m[c * 4 + row] = a.m[0 * 4 + row] * b[c * 4 + 0] + a.m[1 * 4 + row] * b[c * 4 + 1] +
                               a.m[2 * 4 + row] * b[c * 4 + 2] + a.m[3 * 4 + row] * b[c * 4 + 3];
    a = r;
}

static GUMat& gu_Top(void)
{
    switch (s_eMatMode)
    {
    case RD_PROJECTION: return s_P[s_nP];
    case RD_TEXTURE:    return s_Tex[s_S.nActive][s_nTex[s_S.nActive]];
    default:            return s_MV[s_nMV];
    }
}

static void gu_Touched(void)
{
    switch (s_eMatMode)
    {
    case RD_PROJECTION: s_nPSerial++; break;
    case RD_TEXTURE:    s_TexSerial[s_S.nActive]++; break;
    default:            s_nMVSerial++; break;
    }
}

static void gu_ResetMatrices(void)
{
    s_nMV = s_nP = 0;
    gu_Identity(s_MV[0]);
    gu_Identity(s_P[0]);
    for (int u = 0; u < GU_UNITS; u++)
    {
        s_nTex[u] = 0;
        gu_Identity(s_Tex[u][0]);
        s_TexSerial[u]++;
    }
    s_nMVSerial++;
    s_nPSerial++;
    s_eMatMode = RD_MODELVIEW;
}

// ---- the list ------------------------------------------------------------------------

// A draw (or a clear), with everything it depends on.
struct GUDraw {
    GUState  S;
    GUMat    MV, P, Tex[GU_UNITS];
    uint32_t nMVSerial, nPSerial, TexSerial[GU_UNITS];
    float    NearDepth[4];
    GLenum   eMode;                     // 0: a clear, of nClear
    uint32_t nFirst, nIndex;            // of s_Index
    uint32_t nClear;
    int      nMesh;                     // M-P8-31: 1 + which of s_Meshes, drawn with nParts at nPart; 0: none
    int      nPart, nParts;
    bool     bTurned;
    float    Sides[24];
};
static std::vector<GUDraw> s_List;
struct GUMesh { GLuint nVAO, nVBO, nIBO; int nIndex; };
static std::vector<GUMesh> s_Meshes;    // on the card
static int s_nMeshBase;                 // what the numbers of this device's begin after
static std::vector<float> s_Parts;      // the list's matrices
static void gu_ForgetMeshes(void)
{
    s_nMeshBase += (int)s_Meshes.size();
    s_Meshes.clear();
}
static std::vector<uint32_t> s_TexUsed; // by texture name: the list that last drew with it
static uint32_t s_nList = 1;            // this one
static void gu_Flush(void);

static void gu_UseTexture(uint32_t nTex)
{
    if (nTex >= s_TexUsed.size())
        s_TexUsed.resize(nTex + 64, 0);
    s_TexUsed[nTex] = s_nList;
}

static bool gu_ListUses(uint32_t nTex)
{
    return nTex && nTex < s_TexUsed.size() && s_TexUsed[nTex] == s_nList;
}

static bool gu_SameMat(GUMat& M, uint32_t& nSerial, const GUMat& Now, uint32_t nNow)
{
    if (nSerial == nNow)
        return true;
    if (memcmp(M.m, Now.m, sizeof(M.m)))
        return false;
    nSerial = nNow;                     // changed and changed back (a push and a pop)
    return true;
}

static bool gu_SameUnit(const GUUnit& a, const GUUnit& b)
{
    bool bA = a.bEnabled && a.nTex, bB = b.bEnabled && b.nTex;
    if (bA != bB)
        return false;
    if (!bA)
        return true;
    if (a.nTex != b.nTex || a.bCombine != b.bCombine)
        return false;
    return a.bCombine ? !memcmp(&a.Combine, &b.Combine, sizeof(a.Combine)) : a.eEnv == b.eEnv;
}

// Whether a primitive drawn now can join a draw.
static bool gu_SameDraw(GUDraw& D)
{
    const GUState& a = D.S;
    const GUState& b = s_S;
    if (a.bBlend != b.bBlend || a.bAlphaTest != b.bAlphaTest || a.bDepthTest != b.bDepthTest || a.bFog != b.bFog ||
        a.bScissor != b.bScissor || a.bDepthClamp != b.bDepthClamp || a.bCull != b.bCull || a.nMetal != b.nMetal ||
        a.bDepthMask != b.bDepthMask || a.bColorMask != b.bColorMask)
        return false;
    if (a.bBlend && (a.eBlendSrc != b.eBlendSrc || a.eBlendDst != b.eBlendDst))
        return false;
    if (a.bAlphaTest && a.fAlphaRef != b.fAlphaRef)
        return false;
    if (a.bDepthTest && a.eDepthFunc != b.eDepthFunc)
        return false;
    if (a.bFog && (memcmp(a.FogColor, b.FogColor, sizeof(a.FogColor)) || a.fFogStart != b.fFogStart ||
                   a.fFogEnd != b.fFogEnd))
        return false;
    if (memcmp(a.Viewport, b.Viewport, sizeof(a.Viewport)) || memcmp(a.DepthRange, b.DepthRange, sizeof(a.DepthRange)))
        return false;
    if (a.bScissor && memcmp(a.Scissor, b.Scissor, sizeof(a.Scissor)))
        return false;
    if (a.bDepthClamp && memcmp(D.NearDepth, s_NearDepth, sizeof(s_NearDepth)))
        return false;
    if (!gu_SameMat(D.MV, D.nMVSerial, s_MV[s_nMV], s_nMVSerial) ||
        !gu_SameMat(D.P, D.nPSerial, s_P[s_nP], s_nPSerial))
        return false;
    for (int u = 0; u < GU_UNITS; u++)
    {
        if (!gu_SameUnit(a.Units[u], b.Units[u]))
            return false;
        if (a.Units[u].bEnabled && !gu_SameMat(D.Tex[u], D.TexSerial[u], s_Tex[u][s_nTex[u]], s_TexSerial[u]))
            return false;
    }
    return true;
}

static void gu_NoteDraw(GUDraw& D)
{
    D.nMesh = 0;
    D.S = s_S;
    D.MV = s_MV[s_nMV];
    D.P = s_P[s_nP];
    D.nMVSerial = s_nMVSerial;
    D.nPSerial = s_nPSerial;
    for (int u = 0; u < GU_UNITS; u++)
    {
        D.Tex[u] = s_Tex[u][s_nTex[u]];
        D.TexSerial[u] = s_TexSerial[u];
    }
    memcpy(D.NearDepth, s_NearDepth, sizeof(s_NearDepth));
}

// ---- programs ------------------------------------------------------------------------

// Everything that changes a program's source.
struct GUKey {
    uint32_t Units[GU_UNITS];           // 0: the unit is off
    uint32_t nGlobal;                   // alpha test, fog, depth mode, clip distance
    bool operator==(const GUKey& o) const { return !memcmp(this, &o, sizeof(*this)); }
};
struct GUKeyHash {
    size_t operator()(const GUKey& k) const
    {
        uint64_t h = 1469598103934665603ull;
        const uint8_t* p = (const uint8_t*)&k;
        for (size_t i = 0; i < sizeof(k); i++)
            h = (h ^ p[i]) * 1099511628211ull;
        return (size_t)h;
    }
};

enum { GU_DEPTH_NORMAL = 0, GU_DEPTH_CLAMP = 1, GU_DEPTH_NEAR = 2 };

// The unit word: bit 0 on, bits 1-2 mode (0 modulate, 1 replace, 2 combine),
// bit 3 the texture has alpha, then the combine fields 3 bits apart.
static uint32_t gu_UnitKey(const GUUnit& u)
{
    if (!u.bEnabled || !u.nTex)
        return 0;
    GUKind eKind = gu_KindOf(u.nTex);
    bool bAlpha = eKind != GK_RGB8 && eKind != GK_RGB565 && eKind != GK_DXT_OPAQUE;
    uint32_t k = 1u | (bAlpha ? 8u : 0u);
    if (u.bCombine)
    {
        const RDCombine& c = u.Combine;
        int nScale = c.fScale >= 3.0f ? 2 : c.fScale >= 1.5f ? 1 : 0;
        k |= 2u << 1;
        k |= (uint32_t)c.eColorOp << 4 | (uint32_t)c.eColor0 << 7 | (uint32_t)c.eColor1 << 10 |
             (uint32_t)nScale << 13 | (uint32_t)c.eAlphaOp << 16 | (uint32_t)c.eAlpha0 << 19 |
             (uint32_t)c.eAlpha1 << 22;
    }
    else if (u.eEnv == RD_ENV_REPLACE)
        k |= 1u << 1;
    return k;
}

struct GUProgram {
    GLuint   nProg;
    GLint    uMV, uP, uTexM[GU_UNITS];
    GLint    uNear, uDepthRange, uFogColor, uFog, uAlphaRef;
    GLint    uWorld, uKey, uKeyColor, uRound, uPart, uSide;
    uint32_t nMVSeen, nPSeen, TexSeen[GU_UNITS];
};

static std::unordered_map<GUKey, GUProgram, GUKeyHash> s_Programs;
static GUKey      s_LastKey;
static GUProgram* s_pLast;

static const char* gu_ArgName(int nArg, bool bAlpha, int nUnit)
{
    static char buf[GU_UNITS][3][24];
    char* p = buf[nUnit][nArg];
    switch (nArg)
    {
    case RD_ARG_TEXTURE: snprintf(p, 24, bAlpha ? "t.a" : "t.rgb"); break;
    case RD_ARG_PRIMARY: snprintf(p, 24, bAlpha ? "vColor.a" : "vColor.rgb"); break;
    default:             snprintf(p, 24, bAlpha ? "prev.a" : "prev.rgb"); break;
    }
    return p;
}

static void gu_AppendOp(std::string& s, int nOp, const char* a0, const char* a1)
{
    switch (nOp)
    {
    case RD_OP_REPLACE:    s += a0; break;
    case RD_OP_MODULATE:   s += a0; s += " * "; s += a1; break;
    case RD_OP_ADD:        s += a0; s += " + "; s += a1; break;
    default:               s += a0; s += " + "; s += a1; s += " - 0.5"; break;
    }
}

// M-P8-21: what a thing of steel and wood looks like at one point. The game's
// light is in the vertex colour already; here it falls on the bumps, and the
// room is mirrored in the metal: not the real one, but one with a ceiling
// lamp, brighter above than below, as bright as the light is where it is held.
static const char* const s_pMetalVS =
    "    vN = uWorld * nrm;\n"
    "    vec3 q = -transpose(mat3(uMV)) * uMV[3].xyz / dot(uMV[0].xyz, uMV[0].xyz);\n"
    "    vV = uWorld * (q - pos);\n"
    "    vUV = aTex0.xy;\n";
static const char* const s_pMetalFS =
    "vec4 metal()\n{\n"
    "    vec3 N = normalize(vN), V = normalize(vV);\n"
    "    vec3 p1 = -dFdx(vV), p2 = -dFdy(vV);\n"
    "    vec2 u1 = dFdx(vUV), u2 = dFdy(vUV);\n"
    "    vec3 q2 = cross(p2, N), q1 = cross(N, p1);\n"
    "    vec3 T = q2 * u1.x + q1 * u2.x, B = -(q2 * u1.y + q1 * u2.y);\n"
    "    float m = max(dot(T, T), dot(B, B));\n"
    "    vec4 b = texture(uTex1, vUV);\n"
    "    vec3 n = vec3(b.a, b.g, 0.0) * 2.0 - 1.0;\n"
    "    n.z = sqrt(max(0.05, 1.0 - dot(n.xy, n.xy)));\n"
    "    float way = dot(cross(p1, p2), N) < 0.0 ? -1.0 : 1.0;\n"
    "    vec3 S = m > 0.0 ? normalize((T * n.x + B * n.y) * way / sqrt(m) + N * n.z) : N;\n"
    "    vec3 a = texture(uTex2, vUV).rgb;\n"             // shade, roughness, metal
    "    vec4 t = texture(uTex0, vUV);\n"
    "    vec3 c = t.rgb * t.rgb;\n"
    "    c = mix(c * vec3(1.9, 1.7, 1.6), c, a.b);\n"          // (wood that was oiled)
    "    float r = clamp(a.g * mix(0.85, 0.72, a.b), 0.12, 1.0);\n"
    // the light that falls here, as it falls on the bumps
    "    float key = dot(uKeyColor, vec3(0.33)), all = dot(uRound, vec3(0.33)) + 0.02;\n"
    "    float f = (all * (0.8 + 0.2 * S.y) + key * max(dot(S, uKey), 0.0)) /\n"
    "              (all * (0.8 + 0.2 * N.y) + key * max(dot(N, uKey), 0.0));\n"
    "    vec3 E = vColor.rgb * vColor.rgb * clamp(f, 0.3, 2.5);\n"
    "    vec3 F0 = mix(vec3(0.04), c * vec3(0.82, 0.92, 1.08) + 0.02, a.b);\n"
    // the room in it
    "    vec3 R = reflect(-V, S);\n"
    "    float nv = max(dot(S, V), 0.001);\n"
    "    float w = 0.08 + 0.75 * r;\n"
    "    float up = smoothstep(-w, w, R.y - 0.12);\n"
    "    float lamp = smoothstep(0.80 - 0.5 * r, 0.94 + 0.06 * r, dot(R, vec3(0.45, 0.80, -0.40))) * (1.0 - 0.75 * r);\n"
    "    float side = smoothstep(0.55 - 0.4 * r, 0.95, abs(R.x * 0.8 + R.z * 0.6)) * smoothstep(-0.25, 0.1, R.y) * (1.0 - 0.8 * r);\n"
    "    float room = mix(0.10, 1.05, up) + 2.4 * lamp + 2.6 * side;\n"
    "    vec3 L = uRound * uRound * 0.5 + vColor.rgb * vColor.rgb * 0.6;\n"
    "    vec3 F = F0 + (max(vec3(1.0 - r), F0) - F0) * pow(1.0 - nv, 5.0);\n"
    "    vec3 s = L * room * F * a.r;\n"
    // the light itself in it
    "    vec3 H = normalize(V + uKey);\n"
    "    float nl = max(dot(S, uKey), 0.0), nh = max(dot(S, H), 0.0), r2 = r * r * r * r;\n"
    "    float d = nh * nh * (r2 - 1.0) + 1.0;\n"
    "    float D = r2 / (3.1416 * d * d), k = (r + 1.0) * (r + 1.0) * 0.125;\n"
    "    float G = 0.25 / ((nl * (1.0 - k) + k) * (nv * (1.0 - k) + k));\n"
    "    s += min(uKeyColor * uKeyColor * 5.0 * nl * D * G, vec3(6.0)) * F0 * a.r;\n"
    "    vec3 o = c * E * mix(1.0, 0.16, a.b) * a.r + s;\n"
    "    o = o / (1.0 + max(max(o.r, max(o.g, o.b)) - 0.7, 0.0));\n"
    "    return vec4(sqrt(o), vColor.a);\n"
    "}\n";

static void gu_MakeSource(const GUKey& k, std::string& vs, std::string& fs)
{
    const bool bMetal = (k.nGlobal & 128) != 0;
    bool bFog = (k.nGlobal & 2) != 0;
    int nDepth = (int)(k.nGlobal >> 2) & 3;
    bool bClip = (k.nGlobal & 16) != 0;
    char line[256];

    vs = "#version 300 es\n";
    if (bClip)
        vs += "#extension GL_EXT_clip_cull_distance : require\n";
    vs += "layout(location = 0) in vec3 aPos;\n"
          "layout(location = 1) in vec4 aColor;\n"
          "layout(location = 2) in vec4 aTex0;\n"
          "layout(location = 3) in vec2 aTex1;\n"
          "layout(location = 4) in vec2 aTex2;\n"
          "layout(location = 5) in vec2 aTex3;\n"
          "uniform mat4 uMV;\n"
          "uniform mat4 uP;\n"
          "uniform vec4 uNear;\n"
          "uniform vec2 uDepthRange;\n"
          "out vec4 vColor;\n"
          "out float vFogZ;\n";
    for (int u = 0; u < GU_UNITS; u++)
        if (k.Units[u] && !bMetal)
        {
            snprintf(line, sizeof(line), "uniform mat4 uTexM%d;\nout vec4 vTex%d;\n", u, u);
            vs += line;
        }
    if (bMetal)
        vs += "uniform mat3 uWorld;\nout vec3 vN;\nout vec3 vV;\nout vec2 vUV;\n";
    const bool bMesh = (k.nGlobal & 256) != 0;
    if (bMesh)
        vs += "uniform vec4 uPart[120];\nuniform vec4 uSide[6];\n";
    vs += "void main()\n{\n"
          "    vec3 pos = aPos;\n";
    if (bMetal)
        vs += "    vec3 nrm = vec3(aTex1, aTex2.x);\n";
    if (bMesh)
        vs += "    int b = int(aTex2.y + 0.5) * 3;\n"
              "    vec4 p1 = vec4(aPos, 1.0);\n"
              "    pos = vec3(dot(uPart[b], p1), dot(uPart[b + 1], p1), dot(uPart[b + 2], p1));\n"
              "    nrm = vec3(dot(uPart[b].xyz, nrm), dot(uPart[b + 1].xyz, nrm), dot(uPart[b + 2].xyz, nrm));\n"
              "    nrm /= max(length(nrm), 0.000001);\n";
    vs += "    vec4 eye = uMV * vec4(pos, 1.0);\n"
          "    vec4 clip = uP * eye;\n";
    if (nDepth == GU_DEPTH_CLAMP)
        vs += "    clip.z = clamp(clip.z, -clip.w, clip.w);\n";
    else if (nDepth == GU_DEPTH_NEAR)
    {
        // Window depth computed here and drawn with glDepthRange(0, 1): by
        // 1/w from depth0 at the clip distance to depth1 at the near
        // plane, else the projection's own depth in the depth range. Both
        // are linear in 1/w, so z = (2 * depth - 1) * w interpolates
        // exactly. Beyond the far plane z > w still clips.
        vs += "    float w = clip.w;\n"
              "    float win;\n"
              "    if (clip.z < -w)\n"
              "    {\n"
              "        float g = (1.0 / uNear.x - 1.0 / w) / (1.0 / uNear.x - 1.0 / uNear.y);\n"
              "        win = mix(uNear.z, uNear.w, clamp(g, 0.0, 1.0));\n"
              "    }\n"
              "    else\n"
              "        win = mix(uDepthRange.x, uDepthRange.y, clip.z / w * 0.5 + 0.5);\n"
              "    clip.z = (2.0 * win - 1.0) * w;\n";
        if (bClip)
            vs += "    gl_ClipDistance[0] = w - uNear.x;\n";
    }
    vs += "    gl_Position = clip;\n"
          "    vColor = aColor;\n"
          "    vFogZ = abs(eye.z);\n";
    if (bMetal)
        vs += s_pMetalVS;
    if (bMesh)
        vs += "    vec3 sq = vN * vN;\n"
              "    vColor = sq.x * uSide[vN.x > 0.0 ? 0 : 1] + sq.y * uSide[vN.y > 0.0 ? 2 : 3] + sq.z * uSide[vN.z > 0.0 ? 4 : 5];\n"
              "    vColor.a = uSide[0].a;\n";
    for (int u = 0; u < GU_UNITS; u++)
        if (k.Units[u] && !bMetal)
        {
            if (u == 0)
                snprintf(line, sizeof(line), "    vTex0 = uTexM0 * aTex0;\n");
            else
                snprintf(line, sizeof(line), "    vTex%d = uTexM%d * vec4(aTex%d, 0.0, 1.0);\n", u, u, u);
            vs += line;
        }
    vs += "}\n";

    fs = "#version 300 es\n"
         "precision highp float;\n"
         "in vec4 vColor;\n"
         "in float vFogZ;\n"
         "uniform float uAlphaRef;\n"
         "uniform vec3 uFogColor;\n"
         "uniform vec2 uFog;\n"                 // end, 1 / (end - start); 0: no fog
         "out vec4 oColor;\n";
    for (int u = 0; u < GU_UNITS; u++)
        if (k.Units[u])
        {
            snprintf(line, sizeof(line), bMetal ? "uniform sampler2D uTex%d;\n" : "uniform sampler2D uTex%d;\nin vec4 vTex%d;\n", u, u);
            fs += line;
        }
    if (bMetal)
    {
        fs += "in vec3 vN;\nin vec3 vV;\nin vec2 vUV;\nuniform vec3 uKey;\nuniform vec3 uKeyColor;\nuniform vec3 uRound;\n";
        fs += s_pMetalFS;
    }
    fs += "void main()\n{\n"
          "    vec4 prev = vColor;\n"
          "    vec4 t;\n";
    for (int u = 0; u < GU_UNITS; u++)
    {
        uint32_t w = k.Units[u];
        if (bMetal)
        {
            fs += "    prev = metal();\n";
            break;
        }
        if (!w)
            continue;                       // an off unit passes its input on
        snprintf(line, sizeof(line), "    t = texture(uTex%d, vTex%d.xy / vTex%d.w);\n", u, u, u);
        fs += line;
        int nMode = (int)(w >> 1) & 3;
        bool bAlpha = (w & 8) != 0;
        if (nMode == 0)
            fs += "    prev = t * prev;\n";
        else if (nMode == 1)
            fs += bAlpha ? "    prev = t;\n" : "    prev = vec4(t.rgb, prev.a);\n";
        else
        {
            int nCOp = (int)(w >> 4) & 7, nC0 = (int)(w >> 7) & 7, nC1 = (int)(w >> 10) & 7;
            int nScale = (int)(w >> 13) & 7;
            int nAOp = (int)(w >> 16) & 7, nA0 = (int)(w >> 19) & 7, nA1 = (int)(w >> 22) & 7;
            std::string c = "    {\n        vec3 c = (";
            gu_AppendOp(c, nCOp, gu_ArgName(nC0, false, u), gu_ArgName(nC1, false, u));
            c += nScale == 2 ? ") * 4.0;\n" : nScale == 1 ? ") * 2.0;\n" : ");\n";
            c += "        float a = ";
            gu_AppendOp(c, nAOp, gu_ArgName(nA0, true, u), gu_ArgName(nA1, true, u));
            c += ";\n        prev = clamp(vec4(c, a), 0.0, 1.0);\n    }\n";
            fs += c;
        }
    }
    if (bFog)
        fs += "    float f = uFog.y > 0.0 ? clamp((uFog.x - vFogZ) * uFog.y, 0.0, 1.0) : 1.0;\n"
              "    prev.rgb = mix(uFogColor, prev.rgb, f);\n";
    if (k.nGlobal & 1)
        fs += "    if (prev.a <= uAlphaRef)\n        discard;\n";
    if (k.nGlobal & 32)
        fs += "    prev.a = 1.0;\n";
    if (k.nGlobal & 64)
        fs += "    prev.a = max(prev.r, max(prev.g, prev.b));\n";
    fs += "    oColor = prev;\n}\n";
}

static GLuint gu_Compile(GLenum eType, const std::string& src)
{
    GLuint n = glCreateShader(eType);
    const char* p = src.c_str();
    glShaderSource(n, 1, &p, NULL);
    glCompileShader(n);
    GLint ok = 0;
    glGetShaderiv(n, GL_COMPILE_STATUS, &ok);
    if (!ok)
    {
        char log[1024] = "";
        glGetShaderInfoLog(n, sizeof(log), NULL, log);
        gu_Log("gles.ren: shader did not compile: %s", log);
        glDeleteShader(n);
        return 0;
    }
    return n;
}

static GUProgram* gu_Program(const GUKey& k)
{
    if (s_pLast && k == s_LastKey)
        return s_pLast;
    auto it = s_Programs.find(k);
    if (it == s_Programs.end())
    {
        std::string vs, fs;
        gu_MakeSource(k, vs, fs);
        GUProgram p;
        memset(&p, 0, sizeof(p));
        GLuint nVS = gu_Compile(GL_VERTEX_SHADER, vs);
        GLuint nFS = nVS ? gu_Compile(GL_FRAGMENT_SHADER, fs) : 0;
        if (nVS && nFS)
        {
            p.nProg = glCreateProgram();
            glAttachShader(p.nProg, nVS);
            glAttachShader(p.nProg, nFS);
            glLinkProgram(p.nProg);
            GLint ok = 0;
            glGetProgramiv(p.nProg, GL_LINK_STATUS, &ok);
            if (!ok)
            {
                char log[1024] = "";
                glGetProgramInfoLog(p.nProg, sizeof(log), NULL, log);
                gu_Log("gles.ren: program did not link: %s", log);
                glDeleteProgram(p.nProg);
                p.nProg = 0;
            }
        }
        if (nVS)
            glDeleteShader(nVS);
        if (nFS)
            glDeleteShader(nFS);
        if (p.nProg)
        {
            char name[16];
            glUseProgram(p.nProg);
            s_A.nProg = p.nProg;
            p.uMV = glGetUniformLocation(p.nProg, "uMV");
            p.uP = glGetUniformLocation(p.nProg, "uP");
            p.uNear = glGetUniformLocation(p.nProg, "uNear");
            p.uDepthRange = glGetUniformLocation(p.nProg, "uDepthRange");
            p.uFogColor = glGetUniformLocation(p.nProg, "uFogColor");
            p.uFog = glGetUniformLocation(p.nProg, "uFog");
            p.uAlphaRef = glGetUniformLocation(p.nProg, "uAlphaRef");
            p.uWorld = glGetUniformLocation(p.nProg, "uWorld");
            p.uKey = glGetUniformLocation(p.nProg, "uKey");
            p.uKeyColor = glGetUniformLocation(p.nProg, "uKeyColor");
            p.uRound = glGetUniformLocation(p.nProg, "uRound");
            p.uPart = glGetUniformLocation(p.nProg, "uPart");
            p.uSide = glGetUniformLocation(p.nProg, "uSide");
            for (int u = 0; u < GU_UNITS; u++)
            {
                snprintf(name, sizeof(name), "uTexM%d", u);
                p.uTexM[u] = glGetUniformLocation(p.nProg, name);
                snprintf(name, sizeof(name), "uTex%d", u);
                GLint nSampler = glGetUniformLocation(p.nProg, name);
                if (nSampler >= 0)
                    glUniform1i(nSampler, u);
            }
        }
        it = s_Programs.emplace(k, p).first;
    }
    s_LastKey = k;
    s_pLast = &it->second;
    return s_pLast;
}

static void gu_DestroyPrograms(void)
{
    for (auto& it : s_Programs)
        if (it.second.nProg)
            glDeleteProgram(it.second.nProg);
    s_Programs.clear();
    s_pLast = NULL;
}

// ---- applying the state ------------------------------------------------------------

static const GLenum s_BlendGL[] = {
    GL_ZERO, GL_ONE, GL_SRC_COLOR, GL_ONE_MINUS_SRC_COLOR, GL_DST_COLOR, GL_ONE_MINUS_DST_COLOR,
    GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_DST_ALPHA, GL_ONE_MINUS_DST_ALPHA, GL_SRC_ALPHA_SATURATE
};
static const GLenum s_DepthGL[] = { GL_LESS, GL_LEQUAL, GL_ALWAYS };

static void gu_Toggle(GLenum eCap, bool bOn, bool& bApplied)
{
    if (s_A.bValid && bApplied == bOn)
        return;
    if (bOn)
        glEnable(eCap);
    else
        glDisable(eCap);
    bApplied = bOn;
}

// The GL state a clear needs: masks and the scissor.
static void gu_ApplyClearState(const GUState& S)
{
    gu_Toggle(GL_SCISSOR_TEST, S.bScissor, s_A.bScissor);
    if (S.bScissor && (!s_A.bValid || memcmp(s_A.Scissor, S.Scissor, sizeof(s_A.Scissor))))
    {
        glScissor(S.Scissor[0], s_nHeight - S.Scissor[1] - S.Scissor[3], S.Scissor[2], S.Scissor[3]);
        memcpy(s_A.Scissor, S.Scissor, sizeof(s_A.Scissor));
    }
    if (!s_A.bValid || s_A.bColorMask != S.bColorMask)
    {
        GLboolean b = S.bColorMask ? GL_TRUE : GL_FALSE;
        glColorMask(b, b, b, b);
        s_A.bColorMask = S.bColorMask;
    }
    if (!s_A.bValid || s_A.bDepthMask != S.bDepthMask)
    {
        glDepthMask(S.bDepthMask ? GL_TRUE : GL_FALSE);
        s_A.bDepthMask = S.bDepthMask;
    }
}

static void gu_ApplyDepthRange(float fNear, float fFar)
{
    if (!s_A.bValid || s_A.DepthRange[0] != fNear || s_A.DepthRange[1] != fFar)
    {
        glDepthRangef(fNear, fFar);
        s_A.DepthRange[0] = fNear;
        s_A.DepthRange[1] = fFar;
    }
}

// Everything a draw needs; returns the program, or NULL when none could be made.
static GUProgram* gu_ApplyDrawState(const GUDraw& D)
{
    const GUState& S = D.S;
    gu_ApplyClearState(S);

    gu_Toggle(GL_BLEND, S.bBlend, s_A.bBlend);
    GLenum nSrc = s_BlendGL[S.eBlendSrc], nDst = s_BlendGL[S.eBlendDst];
    if (!s_A.bValid || s_A.nBlendSrc != nSrc || s_A.nBlendDst != nDst || s_A.bLayer != s_bLayer)
    {
        // over a headset's view the alpha is how much of the view it hides:
        // what adds light hides none
        bool bHides = nDst == GL_ONE_MINUS_SRC_ALPHA || nDst == GL_ONE_MINUS_SRC_COLOR || nDst == GL_ZERO;
        if (s_bLayer)
            glBlendFuncSeparate(nSrc, nDst, bHides ? GL_ONE : GL_ZERO, bHides ? GL_ONE_MINUS_SRC_ALPHA : GL_ONE);
        else
            glBlendFunc(nSrc, nDst);
        s_A.bLayer = s_bLayer;
        s_A.nBlendSrc = nSrc;
        s_A.nBlendDst = nDst;
    }
    gu_Toggle(GL_DEPTH_TEST, S.bDepthTest, s_A.bDepthTest);
    GLenum nFunc = s_DepthGL[S.eDepthFunc];
    if (!s_A.bValid || s_A.nDepthFunc != nFunc)
    {
        glDepthFunc(nFunc);
        s_A.nDepthFunc = nFunc;
    }
    if (!s_A.bValid || s_A.bCull != S.bCull)
    {
        // Screen-clockwise is the front; the target is drawn the right way
        // up, so GL's winding is the screen's.
        if (S.bCull)
        {
            glCullFace(GL_BACK);
            glFrontFace(GL_CW);
            glEnable(GL_CULL_FACE);
        }
        else
            glDisable(GL_CULL_FACE);
        s_A.bCull = S.bCull;
    }
    if (!s_A.bValid || memcmp(s_A.Viewport, S.Viewport, sizeof(s_A.Viewport)))
    {
        glViewport(S.Viewport[0], s_nHeight - S.Viewport[1] - S.Viewport[3], S.Viewport[2],
                   S.Viewport[3]);
        memcpy(s_A.Viewport, S.Viewport, sizeof(s_A.Viewport));
    }

    int nDepth = GU_DEPTH_NORMAL;
    bool bHwClamp = false;
    if (S.bDepthClamp)
    {
        if (D.NearDepth[0] > 0.0f && D.NearDepth[1] > D.NearDepth[0])
            nDepth = GU_DEPTH_NEAR;
        else if (s_bHwDepthClamp)
            bHwClamp = true;
        else
            nDepth = GU_DEPTH_CLAMP;
    }
    if (s_bHwDepthClamp)
        gu_Toggle(GLX_DEPTH_CLAMP, bHwClamp, s_A.bHwClamp);
    bool bClip = nDepth == GU_DEPTH_NEAR && s_bClipDistance;
    if (s_bClipDistance)
        gu_Toggle(GLX_CLIP_DISTANCE0, bClip, s_A.bClip);
    if (nDepth == GU_DEPTH_NEAR)
        gu_ApplyDepthRange(0.0f, 1.0f);
    else
        gu_ApplyDepthRange(S.DepthRange[0], S.DepthRange[1]);
    s_A.bValid = true;

    GUKey k;
    for (int u = 0; u < GU_UNITS; u++)
        k.Units[u] = u < g_RDCaps.nTextureUnits ? gu_UnitKey(S.Units[u]) : 0;
    k.nGlobal = (S.bAlphaTest ? 1u : 0u) | (S.bFog ? 2u : 0u) | (uint32_t)nDepth << 2 | (bClip ? 16u : 0u) |
                (s_bLayer && (!S.bBlend || nDst == GL_ZERO) ? 32u : 0u) |
                (s_bLayer && S.bBlend && nDst == GL_ONE_MINUS_SRC_COLOR ? 64u : 0u) | (S.nMetal ? 128u : 0u) | (D.nMesh ? 256u : 0u);
    GUProgram* p = gu_Program(k);
    if (!p->nProg)
        return NULL;
    if (s_A.nProg != p->nProg)
    {
        glUseProgram(p->nProg);
        s_A.nProg = p->nProg;
    }
    for (int u = 0; u < GU_UNITS; u++)
        if (k.Units[u])
            gu_GLBind(u, S.Units[u].nTex);

    if (p->nMVSeen != D.nMVSerial)
    {
        glUniformMatrix4fv(p->uMV, 1, GL_FALSE, D.MV.m);
        p->nMVSeen = D.nMVSerial;
    }
    if (p->nPSeen != D.nPSerial)
    {
        glUniformMatrix4fv(p->uP, 1, GL_FALSE, D.P.m);
        p->nPSeen = D.nPSerial;
    }
    for (int u = 0; u < GU_UNITS; u++)
        if (p->uTexM[u] >= 0 && p->TexSeen[u] != D.TexSerial[u])
        {
            glUniformMatrix4fv(p->uTexM[u], 1, GL_FALSE, D.Tex[u].m);
            p->TexSeen[u] = D.TexSerial[u];
        }
    if (nDepth == GU_DEPTH_NEAR)
    {
        glUniform4fv(p->uNear, 1, D.NearDepth);
        glUniform2fv(p->uDepthRange, 1, S.DepthRange);
    }
    if (S.bFog)
    {
        float fSpan = S.fFogEnd - S.fFogStart;
        glUniform3fv(p->uFogColor, 1, S.FogColor);
        glUniform2f(p->uFog, S.fFogEnd, fSpan != 0.0f ? 1.0f / fSpan : 0.0f);
    }
    if (S.bAlphaTest)
        glUniform1f(p->uAlphaRef, S.fAlphaRef);
    if (S.nMetal)
    {
        const RDMetal& m = s_aMetal[S.nMetal - 1];
        glUniformMatrix3fv(p->uWorld, 1, GL_FALSE, m.aWorld);
        glUniform3fv(p->uKey, 1, m.vKey);
        glUniform3fv(p->uKeyColor, 1, m.vKeyColor);
        glUniform3fv(p->uRound, 1, m.vRound);
    }
    if (D.nMesh)
    {
        glUniform4fv(p->uPart, D.nParts * 3, &s_Parts[D.nPart]);
        glUniform4fv(p->uSide, 6, D.Sides);
    }
    return p;
}

// ---- the device ----------------------------------------------------------------------

struct GUVertex {
    float   x, y, z;
    uint8_t c[4];
    float   t0[4];
    float   t[GU_UNITS - 1][2];
};

// Where a vertex has its things, for the buffer that is bound.
static void gu_Attribs(void)
{
    const GLsizei nStride = sizeof(GUVertex);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, nStride, (void*)offsetof(GUVertex, x));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_UNSIGNED_BYTE, GL_TRUE, nStride, (void*)offsetof(GUVertex, c));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, nStride, (void*)offsetof(GUVertex, t0));
    for (int u = 1; u < GU_UNITS; u++)
    {
        glEnableVertexAttribArray(2 + u);
        glVertexAttribPointer(2 + u, 2, GL_FLOAT, GL_FALSE, nStride,
                              (void*)(offsetof(GUVertex, t) + (u - 1) * 2 * sizeof(float)));
    }
}

static std::vector<GUVertex> s_Verts;   // the list's vertices,
static std::vector<uint32_t> s_Index;   // and its triangles and lines
static bool s_bNewFrame;                // nothing of this frame has been drawn
static struct { int nDraws, nPrims, nTris, nUploads; uint64_t nUpload, nDraw, nTexture; } s_Count;  // this frame's

static uint64_t gu_Now(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000000000u + (uint64_t)t.tv_nsec;
}

static void gu_ForgetList(void)
{
    s_List.clear();
    s_Verts.clear();
    s_Index.clear();
    s_Parts.clear();
    s_nList++;
}

#ifdef NOLF_SDL
// ---- a headset ------------------------------------------------------------------------
//
// With one (native/plat/nolfplat_vr.cpp) the player's own view is drawn once
// for each eye, into a target of the headset's size, and handed over; the
// draw target then is emptied for what is flat and lies over the view. The
// monitor shows the left eye's picture.

static GLuint s_nEyeFBO, s_nEyeColor, s_nEyeDepth;      // what an eye draws into
static GLuint s_nGiveFBO;                               // the runtime's image, to copy into
static GLuint s_nPlainFBO, s_nPlainColor;                // an eye's picture without its samples
static GLuint s_nMirrorFBO, s_nMirrorColor;
static int    s_nEyeW, s_nEyeH, s_nMirrorH;
static int    s_nEye = -1;                              // the one being drawn
static bool   s_bEyes;                                  // this frame has them
static struct { GLuint nFBO; int w, h; } s_Flat;        // the draw target, meanwhile

// On the headset itself an eye is drawn right into the runtime's image: a
// phone's GPU puts the samples together in its own memory, and nothing is
// copied. (NOLF_VR_DIRECT=1 for tests elsewhere.)
typedef void (GL_APIENTRY *GUTexSamples)(GLenum, GLenum, GLenum, GLuint, GLint, GLsizei);
typedef void (GL_APIENTRY *GURbSamples)(GLenum, GLsizei, GLenum, GLsizei, GLsizei);
static GUTexSamples s_pTexSamples;
static bool   s_bDirect;
static int    s_nEyeSamples;
static GLuint s_nSpare;                                 // when the runtime has none to give
static bool   s_bHasImage;

// M-P8-08: a scope's picture: drawn into samples, put together in a texture
static GLuint s_nScopeFBO, s_nScopeColor, s_nScopeDepth, s_nScopeOut, s_nScopeTex, s_nScopeRaw, s_nScopeRawFBO;
static GLuint s_nNightProgram, s_nNightVAO;
static int    s_nScope;                                 // how large it is
static bool   s_bScope;                                 // it is being drawn
static struct { GLuint nFBO; int w, h; } s_NotScope;    // the draw target, meanwhile

static void gu_ForgetGL(void)           // someone else has used the context
{
    s_A.bValid = false;
    s_A.nProg = 0;
    s_nGLActive = -1;
    for (uint32_t& n : s_GLTex)
        n = 0xffffffffu;
}

static GLuint s_nRoomProgram, s_nRoomVAO;               // M-P8-17
static GLuint s_nPanelRaw, s_nPanelTex, s_nPanelFBO, s_nPanelGive, s_nPanelColor, s_nPanelProgram, s_nPanelVAO;
static void gu_StopVR(void)
{
    vr_Stop();
    GLuint fbos[4] = { s_nEyeFBO, s_nGiveFBO, s_nMirrorFBO, s_nPlainFBO };
    GLuint rbs[4] = { s_nEyeColor, s_nEyeDepth, s_nMirrorColor, s_nPlainColor };
    glDeleteFramebuffers(4, fbos);
    glDeleteRenderbuffers(4, rbs);
    s_nEyeFBO = s_nGiveFBO = s_nMirrorFBO = s_nPlainFBO = s_nEyeColor = s_nEyeDepth = s_nMirrorColor = s_nPlainColor = 0;
    if (s_nSpare)
        glDeleteTextures(1, &s_nSpare);
    s_nSpare = 0;
    s_bDirect = s_bHasImage = false;
    GLuint sfbos[3] = { s_nScopeFBO, s_nScopeOut, s_nScopeRawFBO };
    GLuint srbs[2] = { s_nScopeColor, s_nScopeDepth };
    glDeleteFramebuffers(3, sfbos);
    glDeleteRenderbuffers(2, srbs);
    if (s_nScopeTex)
        rd_DeleteTexture(s_nScopeTex);
    if (s_nScopeRaw)
        rd_DeleteTexture(s_nScopeRaw);
    GLuint ptex[2] = { s_nPanelRaw, s_nPanelTex }, pfbo[2] = { s_nPanelFBO, s_nPanelGive };
    glDeleteTextures(2, ptex);
    glDeleteFramebuffers(2, pfbo);
    glDeleteRenderbuffers(1, &s_nPanelColor);
    glDeleteVertexArrays(1, &s_nPanelVAO);
    if (s_nPanelProgram)
        glDeleteProgram(s_nPanelProgram);
    if (s_nRoomProgram)
    {
        glDeleteProgram(s_nRoomProgram);
        glDeleteVertexArrays(1, &s_nRoomVAO);
    }
    s_nRoomProgram = s_nRoomVAO = 0;
    s_nPanelRaw = s_nPanelTex = s_nPanelFBO = s_nPanelGive = s_nPanelColor = s_nPanelProgram = s_nPanelVAO = 0;
    s_nScopeFBO = s_nScopeOut = s_nScopeRawFBO = s_nScopeColor = s_nScopeDepth = s_nScopeTex = s_nScopeRaw = 0;
    s_nScope = 0;
    s_bScope = false;
    s_nEye = -1;
    s_bEyes = s_bLayer = false;
}

// The runtime's images are sRGB, which is what the game's colours are already:
// they go there byte by byte.  Drawn or blitted there, OpenGL ES would take
// them for linear light and lift the darks.
#ifdef _WIN32
#define GU_STDCALL __stdcall
#else
#define GU_STDCALL
#endif
typedef void (GU_STDCALL *GUCopyImage)(GLuint, GLenum, GLint, GLint, GLint, GLint, GLuint, GLenum, GLint, GLint, GLint, GLint,
                                       GLsizei, GLsizei, GLsizei);
static GUCopyImage s_pCopyImage;
static bool        s_bCopyImage;

static void gu_Give(GLuint nTex, GLuint nFBO, GLuint nColor, int w, int h)
{
    if (s_bCopyImage)
    {
        while (glGetError() != GL_NO_ERROR)
            ;
        s_pCopyImage(nColor, GL_RENDERBUFFER, 0, 0, 0, 0, nTex, GL_TEXTURE_2D, 0, 0, 0, 0, w, h, 1);
        static bool s_bTried;
        if (s_bTried)
            return;
        s_bTried = true;
        GLenum e = glGetError();
        if (e == GL_NO_ERROR)
            return;
        gu_Log("gles.ren: VR: no copying of images (0x%x)", e);
        s_bCopyImage = false;
    }
    const GLenum GLX_FRAMEBUFFER_SRGB = 0x8DB9;
    glDisable(GL_SCISSOR_TEST);
    glDisable(GLX_FRAMEBUFFER_SRGB);        // where it can be: EXT_sRGB_write_control, OpenGL
    while (glGetError() != GL_NO_ERROR)
        ;
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, s_nGiveFBO);
    glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, nTex, 0);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, nFBO);
    glBlitFramebuffer(0, 0, w, h, 0, 0, w, h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, 0, 0);
}

// (Android has an address for every name it knows, and what is there may do
// nothing at all and say so to nobody but the log)
static bool gu_HasCopyImage(const char* pName)
{
    const char* p = (const char*)glGetString(GL_VERSION);
    GLint nMajor = 0, nMinor = 0;
    glGetIntegerv(GL_MAJOR_VERSION, &nMajor);
    glGetIntegerv(GL_MINOR_VERSION, &nMinor);
    if (strstr(pName, "EXT"))
        return gu_HasExt("GL_EXT_copy_image");
    if (strstr(pName, "OES"))
        return gu_HasExt("GL_OES_copy_image");
    return nMajor * 10 + nMinor >= (p && strstr(p, "OpenGL ES") ? 32 : 43) || gu_HasExt("GL_ARB_copy_image");
}

static bool gu_StartDirect(int nSamples)
{
#ifndef NOLF_QUEST
    if (!getenv("NOLF_VR_DIRECT"))
        return false;
#endif
    s_pTexSamples = (GUTexSamples)SDL_GL_GetProcAddress("glFramebufferTexture2DMultisampleEXT");
    GURbSamples pRb = (GURbSamples)SDL_GL_GetProcAddress("glRenderbufferStorageMultisampleEXT");
    if (!gu_HasExt("GL_EXT_multisampled_render_to_texture") || !gu_HasExt("GL_EXT_sRGB_write_control") || !s_pTexSamples || !pRb)
    {
        gu_Log("gles.ren: VR: the eyes cannot be drawn in place");
        return false;
    }
    glDisable(0x8DB9);                  // GL_FRAMEBUFFER_SRGB_EXT: the colours are sRGB already (gu_Give)
    glGenFramebuffers(1, &s_nEyeFBO);
    glBindFramebuffer(GL_FRAMEBUFFER, s_nEyeFBO);
    glGenRenderbuffers(1, &s_nEyeDepth);
    glBindRenderbuffer(GL_RENDERBUFFER, s_nEyeDepth);
    pRb(GL_RENDERBUFFER, nSamples, GL_DEPTH24_STENCIL8, s_nEyeW, s_nEyeH);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, s_nEyeDepth);
    glGenTextures(1, &s_nSpare);
    glBindTexture(GL_TEXTURE_2D, s_nSpare);
    glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, s_nEyeW, s_nEyeH);
    s_pTexSamples(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, s_nSpare, 0, nSamples);
    GLenum n = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    glBindRenderbuffer(GL_RENDERBUFFER, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
    if (n == GL_FRAMEBUFFER_COMPLETE)
        return true;
    gu_Log("gles.ren: VR: the eyes cannot be drawn in place (0x%x)", n);
    glDeleteFramebuffers(1, &s_nEyeFBO);
    glDeleteRenderbuffers(1, &s_nEyeDepth);
    glDeleteTextures(1, &s_nSpare);
    s_nEyeFBO = s_nEyeDepth = s_nSpare = 0;
    return false;
}

// What the eyes are drawn into, as large as they are
static void gu_MakeEyes(void)
{
    vr_EyeSize(&s_nEyeW, &s_nEyeH);
    s_bCopyImage = false;
    for (const char* p : { "glCopyImageSubData", "glCopyImageSubDataEXT", "glCopyImageSubDataOES" })
        if (!s_bCopyImage && gu_HasCopyImage(p) && (s_pCopyImage = (GUCopyImage)SDL_GL_GetProcAddress(p)) != NULL)
            s_bCopyImage = true;
    GLint nMax = 1;
    glGetIntegerv(GL_MAX_SAMPLES, &nMax);
    int nSamples = s_nSamples > 4 ? s_nSamples : 4;
    if (nSamples > nMax)
        nSamples = nMax;
    s_nEyeSamples = nSamples;
    s_bDirect = gu_StartDirect(nSamples);
    if (s_bDirect)
    {
        plat_Log("nolf: VR: %d samples, in place", nSamples);
        return;
    }
    glGenFramebuffers(1, &s_nEyeFBO);
    glBindFramebuffer(GL_FRAMEBUFFER, s_nEyeFBO);
    glGenRenderbuffers(1, &s_nEyeColor);
    glBindRenderbuffer(GL_RENDERBUFFER, s_nEyeColor);
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, nSamples, GL_RGBA8, s_nEyeW, s_nEyeH);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, s_nEyeColor);
    glGenRenderbuffers(1, &s_nEyeDepth);
    glBindRenderbuffer(GL_RENDERBUFFER, s_nEyeDepth);
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, nSamples, GL_DEPTH24_STENCIL8, s_nEyeW, s_nEyeH);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, s_nEyeDepth);
    GLenum nStatus = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    glGenFramebuffers(1, &s_nPlainFBO);
    glBindFramebuffer(GL_FRAMEBUFFER, s_nPlainFBO);
    glGenRenderbuffers(1, &s_nPlainColor);
    glBindRenderbuffer(GL_RENDERBUFFER, s_nPlainColor);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, s_nEyeW, s_nEyeH);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, s_nPlainColor);
    // a smaller copy of an eye's picture, for the monitor: the draw target's width
    s_nMirrorH = (int)((int64_t)s_nWidth * s_nEyeH / s_nEyeW);
    glGenFramebuffers(1, &s_nMirrorFBO);
    glBindFramebuffer(GL_FRAMEBUFFER, s_nMirrorFBO);
    glGenRenderbuffers(1, &s_nMirrorColor);
    glBindRenderbuffer(GL_RENDERBUFFER, s_nMirrorColor);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, s_nWidth, s_nMirrorH);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, s_nMirrorColor);
    glBindRenderbuffer(GL_RENDERBUFFER, 0);
    plat_Log("nolf: VR: %d samples%s", nSamples, nStatus == GL_FRAMEBUFFER_COMPLETE ? "" : "; the target is not complete");
}

// M-P1-28: ..and once more, when they have another size
static void gu_RemakeEyes(void)
{
    GLuint fbos[3] = { s_nEyeFBO, s_nMirrorFBO, s_nPlainFBO };
    GLuint rbs[4] = { s_nEyeColor, s_nEyeDepth, s_nMirrorColor, s_nPlainColor };
    glDeleteFramebuffers(3, fbos);
    glDeleteRenderbuffers(4, rbs);
    s_nEyeFBO = s_nMirrorFBO = s_nPlainFBO = s_nEyeColor = s_nEyeDepth = s_nMirrorColor = s_nPlainColor = 0;
    if (s_nSpare)
        glDeleteTextures(1, &s_nSpare);
    s_nSpare = 0;
    s_bDirect = s_bHasImage = false;
    s_nEye = -1;
    gu_MakeEyes();
}

static void gu_StartVR(void)
{
    if (!vr_Wanted())
        return;
    glFinish();
    bool ok = vr_Start(s_nWidth, s_nHeight);
    gu_ForgetGL();
    if (!ok)
        return;
    glGenFramebuffers(1, &s_nGiveFBO);
    gu_MakeEyes();
    if (!s_bDirect)
        SDL_GL_SetSwapInterval(0);      // the headset sets the pace
    vr_BeginFrame();
    gu_ForgetGL();
}

static void gu_DrawDark(float f);

// The eye drawn, given to the headset.
static void gu_FinishEye(void)
{
    gu_Flush();
    if (vr_Fade() > 0.004f)
    {
        glBindFramebuffer(GL_FRAMEBUFFER, s_nEyeFBO);
        gu_DrawDark(vr_Fade());
    }
    if (s_bDirect)
    {
        static const GLenum s_Depth[] = { GL_DEPTH_STENCIL_ATTACHMENT };
        glBindFramebuffer(GL_FRAMEBUFFER, s_nEyeFBO);
        glInvalidateFramebuffer(GL_FRAMEBUFFER, 1, s_Depth);
        glFlush();
        if (s_bHasImage)
            vr_Release(s_nEye);
        s_bHasImage = false;
        gu_ForgetGL();
        return;
    }
    if (GLuint nTex = vr_Acquire(s_nEye))
    {
        glDisable(GL_SCISSOR_TEST);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, s_nPlainFBO);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, s_nEyeFBO);
        glBlitFramebuffer(0, 0, s_nEyeW, s_nEyeH, 0, 0, s_nEyeW, s_nEyeH, GL_COLOR_BUFFER_BIT, GL_NEAREST);
        if (!s_nEye)
        {
            glBindFramebuffer(GL_READ_FRAMEBUFFER, s_nPlainFBO);
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, s_nMirrorFBO);
            glBlitFramebuffer(0, 0, s_nEyeW, s_nEyeH, 0, 0, s_Flat.w, s_nMirrorH, GL_COLOR_BUFFER_BIT, GL_LINEAR);
        }
        gu_Give(nTex, s_nPlainFBO, s_nPlainColor, s_nEyeW, s_nEyeH);
        glFlush();
        vr_Release(s_nEye);
        gu_ForgetGL();
    }
}

// M-P8-10: the panel over the watch, with where it is pointed at, as a texture;
// and the same for the headset itself where there is no scene.
static void gu_PanelPicture(void)
{
#ifndef NOLF_PHONE
    s_A.bValid = false;                 // (what is set here is not what the next draw has set)
    static std::vector<unsigned char> s_Pixels((size_t)WATCH_W * WATCH_H * 4);
    glActiveTexture(GL_TEXTURE0);
    if (!s_nPanelTex)
    {
        GLuint t[2];
        glGenTextures(2, t);
        s_nPanelRaw = t[0];
        s_nPanelTex = t[1];
        for (int i = 0; i < 2; i++)
        {
            glBindTexture(GL_TEXTURE_2D, t[i]);
            glTexStorage2D(GL_TEXTURE_2D, i ? 5 : 1, GL_RGBA8, WATCH_W, WATCH_H);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, i ? GL_LINEAR_MIPMAP_LINEAR : GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, i ? GL_LINEAR : GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        }
        if (g_RDCaps.bAniso)
            glTexParameterf(GL_TEXTURE_2D, 0x84FE, g_RDCaps.fMaxAniso < 8 ? g_RDCaps.fMaxAniso : 8);
        glBindTexture(GL_TEXTURE_2D, s_nPanelRaw);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, WATCH_W, WATCH_H, GL_RGBA, GL_UNSIGNED_BYTE, s_Pixels.data());
        glGenFramebuffers(1, &s_nPanelFBO);
        glBindFramebuffer(GL_FRAMEBUFFER, s_nPanelFBO);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, s_nPanelTex, 0);
        glGenFramebuffers(1, &s_nPanelGive);
        glBindFramebuffer(GL_FRAMEBUFFER, s_nPanelGive);
        glGenRenderbuffers(1, &s_nPanelColor);
        glBindRenderbuffer(GL_RENDERBUFFER, s_nPanelColor);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, WATCH_W, WATCH_H);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, s_nPanelColor);
        GLuint vs = gu_Compile(GL_VERTEX_SHADER, "#version 300 es\nout vec2 t;\n"
                               "void main() { t = vec2(gl_VertexID == 1 ? 2.0 : 0.0, gl_VertexID == 2 ? 2.0 : 0.0);\n"
                               "gl_Position = vec4(t * 2.0 - 1.0, 0.0, 1.0); }\n");
        GLuint fs = gu_Compile(GL_FRAGMENT_SHADER, "#version 300 es\nprecision highp float; in vec2 t; uniform sampler2D s; uniform vec4 at;\n"
                               "out vec4 c; void main() { vec2 p = vec2(t.x, 1.0 - t.y); c = texture(s, p); float d = distance(p * vec2(1240.0, 1080.0), at.xy);\n"
                               "float r = at.w > 0.5 ? 9.0 : 13.0, g = clamp(r + 7.0 - d, 0.0, 1.0) * 0.55 * at.z, w = clamp(r - d, 0.0, 1.0) * at.z;\n"
                               "c = c * (1.0 - g) + vec4(0.0, 0.05, 0.1, 1.0) * g; c = c * (1.0 - w) + vec4(1.0, 1.0, 1.0, 1.0) * w; }\n");
        s_nPanelProgram = glCreateProgram();
        glAttachShader(s_nPanelProgram, vs);
        glAttachShader(s_nPanelProgram, fs);
        glLinkProgram(s_nPanelProgram);
        glDeleteShader(vs);
        glDeleteShader(fs);
        glGenVertexArrays(1, &s_nPanelVAO);
    }
    float x, y;
    bool  bDown, bAt = vr_PanelCursor(&x, &y, &bDown);
    glBindTexture(GL_TEXTURE_2D, s_nPanelRaw);
    static float s_xWas, s_yWas;
    static int   s_nWas = -1;
    bool bNew = watch_Pixels(s_Pixels.data());
    if (bNew)
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, WATCH_W, WATCH_H, GL_RGBA, GL_UNSIGNED_BYTE, s_Pixels.data());
    int nIs = bAt ? bDown ? 2 : 1 : 0;
    if (!bNew && nIs == s_nWas && (!bAt || (fabsf(x - s_xWas) < 0.5f && fabsf(y - s_yWas) < 0.5f)))
        return;                         // as it was
    s_xWas = x, s_yWas = y, s_nWas = nIs;
    glBindFramebuffer(GL_FRAMEBUFFER, s_nPanelFBO);
    glViewport(0, 0, WATCH_W, WATCH_H);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_STENCIL_TEST);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glUseProgram(s_nPanelProgram);
    glUniform1i(glGetUniformLocation(s_nPanelProgram, "s"), 0);
    glUniform4f(glGetUniformLocation(s_nPanelProgram, "at"), x, y, bAt ? 1.0f : 0.0f, bDown ? 1.0f : 0.0f);
    glBindVertexArray(s_nPanelVAO);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindTexture(GL_TEXTURE_2D, s_nPanelTex);
    glGenerateMipmap(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, 0);
#endif
}
static bool s_bPanel;
static float s_Panel[9];
void rd_VRTip(const float* p) { vr_Tip(p); }
uint32_t rd_VRPanel(float* p)
{
    memcpy(p, s_Panel, sizeof(s_Panel));
    return s_bPanel ? s_nPanelTex : 0;
}
void rd_VRVitals(float* pHealth, float* pArmor)
{
    *pHealth = *pArmor = 0;
#ifndef NOLF_PHONE
    watch_Vitals(pHealth, pArmor);
#endif
}

int rd_VREyes(float* p, int* pW, int* pH)
{
    if (s_eglContext == EGL_NO_CONTEXT || !vr_Running() || !s_nEyeFBO || !vr_TakeScene(p))
        return 0;
    s_bPanel = vr_Panel(s_Panel);
    if (s_bPanel)
    {
        gu_Flush();
        gu_PanelPicture();
        glBindFramebuffer(GL_FRAMEBUFFER, s_nDrawFBO);
        gu_ForgetGL();
    }
    *pW = s_nEyeW;
    *pH = s_nEyeH;
    return 2;
}

int rd_VRGun(void* p) { return vr_Gun(p); }

static GLuint gu_ScopeTexture(int nSize, GLuint nFBO)
{
    uint32_t n = rd_GenTexture();
    uint32_t nWas = s_S.Units[s_S.nActive].nTex;
    rd_BindTexture(n);
    rd_TexImage(0, RD_FMT_RGBA8, nSize, nSize, RD_PIX_RGBA, NULL);
    rd_TexFilter(RD_LINEAR, RD_LINEAR);
    rd_TexWrap(false, false);
    rd_BindTexture(nWas);
    glBindFramebuffer(GL_FRAMEBUFFER, nFBO);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, n, 0);
    return n;
}

static void gu_StartScope(int nSize)
{
    GLint nMax = 1;
    glGetIntegerv(GL_MAX_SAMPLES, &nMax);
    int nSamples = nMax < 4 ? nMax : 4;
    if (!s_nScopeFBO)
    {
        glGenFramebuffers(1, &s_nScopeFBO);
        glGenFramebuffers(1, &s_nScopeOut);
        glGenFramebuffers(1, &s_nScopeRawFBO);
        glGenRenderbuffers(1, &s_nScopeColor);
        glGenRenderbuffers(1, &s_nScopeDepth);
        s_nScopeTex = gu_ScopeTexture(nSize, s_nScopeOut);
        s_nScopeRaw = gu_ScopeTexture(nSize, s_nScopeRawFBO);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, s_nScopeFBO);
    glBindRenderbuffer(GL_RENDERBUFFER, s_nScopeColor);
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, nSamples, GL_RGBA8, nSize, nSize);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, s_nScopeColor);
    glBindRenderbuffer(GL_RENDERBUFFER, s_nScopeDepth);
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, nSamples, GL_DEPTH24_STENCIL8, nSize, nSize);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, s_nScopeDepth);
    glBindRenderbuffer(GL_RENDERBUFFER, 0);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        gu_Log("gles.ren: VR: a scope's target is not complete");
    s_nScope = nSize;
}

// Green, and bright where there is any light at all
static void gu_Night(void)
{
    if (!s_nNightProgram)
    {
        GLuint vs = gu_Compile(GL_VERTEX_SHADER, "#version 300 es\nout vec2 t;\n"
                               "void main() { t = vec2(gl_VertexID == 1 ? 2.0 : 0.0, gl_VertexID == 2 ? 2.0 : 0.0);\n"
                               "gl_Position = vec4(t * 2.0 - 1.0, 0.0, 1.0); }\n");
        GLuint fs = gu_Compile(GL_FRAGMENT_SHADER, "#version 300 es\nprecision mediump float; in vec2 t; uniform sampler2D s;\n"
                               "out vec4 c; void main() { float l = dot(texture(s, t).rgb, vec3(0.30, 0.45, 0.35));\n"
                               "l = min(1.0, 0.03 + 1.25 * pow(l, 0.55)); l *= 0.8; c = vec4(l * l * 0.28, l, l * l * 0.25, 1.0); }\n");
        s_nNightProgram = glCreateProgram();
        glAttachShader(s_nNightProgram, vs);
        glAttachShader(s_nNightProgram, fs);
        glLinkProgram(s_nNightProgram);
        glDeleteShader(vs);
        glDeleteShader(fs);
        glGenVertexArrays(1, &s_nNightVAO);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, s_nScopeOut);
    glViewport(0, 0, s_nScope, s_nScope);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    glUseProgram(s_nNightProgram);
    glBindVertexArray(s_nNightVAO);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, s_nScopeRaw);
    glUniform1i(glGetUniformLocation(s_nNightProgram, "s"), 0);
    glDrawArrays(GL_TRIANGLES, 0, 3);
}

void rd_VRScope(int nSize, bool bNight)
{
    gu_Flush();
    if (nSize > 0)
    {
        s_NotScope = { s_nDrawFBO, s_nWidth, s_nHeight };
        if (s_nScope != nSize)
            gu_StartScope(nSize);
        gu_ForgetGL();
        s_bScope = true;
        s_nDrawFBO = s_nScopeFBO;
        s_nWidth = s_nHeight = nSize;
        glBindFramebuffer(GL_FRAMEBUFFER, s_nDrawFBO);
        glDisable(GL_SCISSOR_TEST);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        glDepthMask(GL_TRUE);
        glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
        s_bNewFrame = false;
        return;
    }
    if (!s_bScope)
        return;
    s_bScope = false;
    glDisable(GL_SCISSOR_TEST);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, s_nScopeFBO);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, bNight ? s_nScopeRawFBO : s_nScopeOut);
    glBlitFramebuffer(0, 0, s_nScope, s_nScope, 0, 0, s_nScope, s_nScope, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    if (bNight)
        gu_Night();
    s_nDrawFBO = s_NotScope.nFBO;
    s_nWidth = s_NotScope.w;
    s_nHeight = s_NotScope.h;
    glBindFramebuffer(GL_FRAMEBUFFER, s_nDrawFBO);
    gu_ForgetGL();
}
uint32_t rd_VRScopeTexture(void) { return s_nScopeTex; }

void rd_VRTarget(int nEye)
{
    if (s_nEye < 0)
    {
        gu_Flush();
        s_Flat = { s_nDrawFBO, s_nWidth, s_nHeight };
    }
    else
        gu_FinishEye();
    s_nEye = nEye;
    if (nEye >= 0)
    {
        s_nDrawFBO = s_nEyeFBO;
        if (s_bDirect)
        {
            GLuint nTex = vr_Acquire(nEye);
            s_bHasImage = nTex != 0;
            glBindFramebuffer(GL_FRAMEBUFFER, s_nEyeFBO);
            s_pTexSamples(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, nTex ? nTex : s_nSpare, 0, s_nEyeSamples);
        }
        s_nWidth = s_nEyeW;
        s_nHeight = s_nEyeH;
    }
    else
    {
        s_nDrawFBO = s_Flat.nFBO;
        s_nWidth = s_Flat.w;
        s_nHeight = s_Flat.h;
        s_bEyes = s_bLayer = true;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, s_nDrawFBO);
    s_A.bValid = false;
    glDisable(GL_SCISSOR_TEST);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDepthMask(GL_TRUE);
    glClearColor(0.0f, 0.0f, 0.0f, nEye >= 0 ? 1.0f : 0.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
    s_bNewFrame = false;
}

// M-P8-17: where there is no world: a round room with a floor, its walls full of
// large circles as the menus are, around the picture that hangs in it.  Each
// eye's rays are followed to what they meet, so that it is as deep as it looks.
static void gu_DrawRoom(void)
{
    float Screen[5], p[12 + 2 * 16];
    if (!s_nEyeFBO || !vr_Room(Screen) || !vr_TakeScene(p))
        return;
    if (!s_nRoomProgram)
    {
        GLuint vs = gu_Compile(GL_VERTEX_SHADER, "#version 300 es\nout vec2 t;\n"
                               "void main() { t = vec2(gl_VertexID == 1 ? 2.0 : 0.0, gl_VertexID == 2 ? 2.0 : 0.0);\n"
                               "gl_Position = vec4(t * 2.0 - 1.0, 0.0, 1.0); }\n");
        GLuint fs = gu_Compile(GL_FRAGMENT_SHADER, "#version 300 es\nprecision highp float; in vec2 t; out vec4 c;\n"
            "uniform vec3 o, r, u, f; uniform vec4 fov; const float R = 7.0, FLOOR = -1.45;\n"
            "vec3 rings(vec2 p, vec2 m, float s, vec3 base, vec3 a, vec3 b) { float d = distance(p, m) / s, w = fwidth(d) + 0.004;\n"
            " base = mix(base, a, 1.0 - smoothstep(1.0 - w, 1.0 + w, d)); base = mix(base, b, 1.0 - smoothstep(0.72 - w, 0.72 + w, d));\n"
            " return mix(base, a * 0.8, 1.0 - smoothstep(0.40 - w, 0.40 + w, d)); }\n"
            "vec3 wall(vec3 p) { float a = atan(p.x, p.z); vec2 q = vec2(a * R, p.y);\n"
            " vec3 k = mix(vec3(0.05, 0.13, 0.20), vec3(0.09, 0.24, 0.34), smoothstep(-2.0, 5.0, p.y));\n"
            " float n = 8.0, step = 6.2831853 * R / n, i = floor(q.x / step + 0.5), x = q.x - i * step, odd = mod(i, 2.0);\n"
            " k = rings(vec2(x, q.y), vec2(0.0, 1.0 + odd * 1.3), 2.3 - odd * 0.7, k, vec3(0.42, 0.20, 0.03), vec3(0.50, 0.33, 0.06));\n"
            " return k * (1.0 - 0.75 * smoothstep(3.0, 8.0, p.y)); }\n"
            "void main() { vec3 d = normalize(r * mix(-fov.x, fov.y, t.x) + u * mix(-fov.w, fov.z, t.y) + f);\n"
            " float A = max(dot(d.xz, d.xz), 1e-5), B = dot(o.xz, d.xz), C = dot(o.xz, o.xz) - R * R, s = (-B + sqrt(max(B * B - A * C, 0.0))) / A;\n"
            " vec3 h = o + d * s, k; if (h.y > FLOOR) k = wall(h); else { h = o + d * ((FLOOR - o.y) / d.y); float q = length(h.xz), w = fwidth(q) + 0.004;\n"
            "  k = mix(vec3(0.03, 0.07, 0.10), vec3(0.05, 0.12, 0.17), smoothstep(w, -w, abs(fract(q * 0.5) - 0.5) - 0.25));\n"
            "  vec3 e = vec3(d.x, -d.y, d.z); float B2 = dot(h.xz, e.xz), C2 = q * q - R * R, s2 = (-B2 + sqrt(max(B2 * B2 - A * C2, 0.0))) / A;\n"
            "  k += wall(h + e * s2) * 0.22; k *= 1.0 - 0.35 * smoothstep(3.0, R, q); }\n"
            " k += (fract(sin(dot(gl_FragCoord.xy, vec2(12.9898, 78.233))) * 43758.5453) - 0.5) / 255.0; c = vec4(k, 1.0); }\n");
        s_nRoomProgram = glCreateProgram();
        glAttachShader(s_nRoomProgram, vs);
        glAttachShader(s_nRoomProgram, fs);
        glLinkProgram(s_nRoomProgram);
        glDeleteShader(vs);
        glDeleteShader(fs);
        glGenVertexArrays(1, &s_nRoomVAO);
    }
    // the room: its middle is where the player is, its front the picture's
    float cy = cosf(Screen[3]), sy = sinf(Screen[3]);
    float m[3] = { Screen[0] - sy * Screen[4], Screen[1], Screen[2] - cy * Screen[4] };
    auto  In = [&](const float* v, bool bPlace, GLint n) {
        float a = v[0] - (bPlace ? m[0] : 0), b = v[1] - (bPlace ? m[1] : 0), e = v[2] - (bPlace ? m[2] : 0);
        const float w[3] = { a * cy - e * sy, b, a * sy + e * cy };
        glUniform3fv(n, 1, w);
    };
    for (int i = 0; i < 2; i++)
    {
        const float* q = p + 12 + i * 16;
        rd_VRTarget(i);
        glViewport(0, 0, s_nEyeW, s_nEyeH);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glDisable(GL_BLEND);
        glDisable(GL_STENCIL_TEST);
        glUseProgram(s_nRoomProgram);
        const char* const s_aNames[3] = { "r", "u", "f" };
        for (int k = 0; k < 3; k++)
        {
            float v[3] = { q[3 + k], q[6 + k], q[9 + k] };
            In(v, false, glGetUniformLocation(s_nRoomProgram, s_aNames[k]));
        }
        In(q, true, glGetUniformLocation(s_nRoomProgram, "o"));
        glUniform4f(glGetUniformLocation(s_nRoomProgram, "fov"), q[12], q[13], q[14], q[15]);
        glBindVertexArray(s_nRoomVAO);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        gu_ForgetGL();
    }
    gu_FinishEye();
    s_nEye = -1;
    s_nDrawFBO = s_Flat.nFBO;           // (the flat picture is in it: it is not emptied)
    s_nWidth = s_Flat.w;
    s_nHeight = s_Flat.h;
    s_bNewFrame = true;
    gu_ForgetGL();
}
#else
int  rd_VREyes(float*, int*, int*) { return 0; }
void rd_VRTarget(int) {}
int  rd_VRGun(void*) { return 0; }
void rd_VRScope(int, bool) {}
uint32_t rd_VRScopeTexture(void) { return 0; }
uint32_t rd_VRPanel(float*) { return 0; }
void rd_VRTip(const float*) {}
void rd_VRVitals(float* a, float* b) { *a = *b = 0; }
#endif

bool rd_CreateDevice(void* hWnd, uint32_t nWidth, uint32_t nHeight, bool bWindowed, int nSwapInterval,
                     int nSamples)
{
    (void)bWindowed;
    s_nWidth = (int)nWidth;
    s_nHeight = (int)nHeight;
    if (!gu_CreateContext(hWnd))
    {
        gu_DestroyContext();
        return false;
    }
#ifdef NOLF_SDL
#ifdef __ANDROID__
    nSwapInterval = 1;                  // more frames than the screen shows only heat it
#endif
    SDL_GL_SetSwapInterval(nSwapInterval);
#else
    eglSwapInterval(s_eglDisplay, nSwapInterval);
#endif

    memset(&g_RDCaps, 0, sizeof(g_RDCaps));
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &g_RDCaps.nMaxTextureSize);
    GLint nUnits = 1;
    glGetIntegerv(GL_MAX_TEXTURE_IMAGE_UNITS, &nUnits);
    g_RDCaps.nTextureUnits = nUnits < 1 ? 1 : nUnits > GU_UNITS ? GU_UNITS : nUnits;
    g_RDCaps.bCombine = true;
    // Adreno has no S3TC: the core decodes DXT textures to 32-bit then.
    g_RDCaps.bS3TC = gu_HasExt("GL_EXT_texture_compression_s3tc");
    g_RDCaps.bAniso = gu_HasExt("GL_EXT_texture_filter_anisotropic");
    g_RDCaps.fMaxAniso = 1.0f;
    if (g_RDCaps.bAniso)
        glGetFloatv(GLX_MAX_TEXTURE_MAX_ANISOTROPY, &g_RDCaps.fMaxAniso);
    // NOLF_GLES_NOEXT=1 draws as a driver without either would (tests).
    const char* pNoExt = getenv("NOLF_GLES_NOEXT");
    bool bExt = !pNoExt || !*pNoExt || *pNoExt == '0';
    s_bHwDepthClamp = bExt && gu_HasExt("GL_EXT_depth_clamp");
    s_bClipDistance = bExt && gu_HasExt("GL_EXT_clip_cull_distance");
    g_RDCaps.bDepthClamp = true;        // in the shader when the driver has none
    g_RDCaps.bNearDepth = true;

    if (!gu_CreateTargets(nSamples))
    {
        gu_DestroyContext();
        return false;
    }
    g_RDCaps.nSamples = s_nSamples;
#ifdef NOLF_SDL
    {
        // what draws, and where: for the reports of players
        SDL_DisplayMode dm = {};
        int nWinW = 0, nWinH = 0;
        SDL_GetCurrentDisplayMode(SDL_GetWindowDisplayIndex(plat_SDLWindow()), &dm);
        SDL_GL_GetDrawableSize(plat_SDLWindow(), &nWinW, &nWinH);
        plat_Log("nolf: drawing with %s, %dx%d on a window of %dx%d, screen %dx%d at %d Hz, swap interval %d", rd_Describe(),
                 s_nWidth, s_nHeight, nWinW, nWinH, dm.w, dm.h, dm.refresh_rate, SDL_GL_GetSwapInterval());
    }
#endif

    memset(s_Buf, 0, sizeof(s_Buf));
    for (auto& B : s_Buf)
    {
        glGenVertexArrays(1, &B.nVAO);
        glBindVertexArray(B.nVAO);
        glGenBuffers(1, &B.nVBO);
        glGenBuffers(1, &B.nIBO);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, B.nIBO);
        glBindBuffer(GL_ARRAY_BUFFER, B.nVBO);
        gu_Attribs();
    }

    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glDisable(GL_DITHER);

    gu_ResetState();
    gu_ResetMatrices();
    s_TexKind.clear();
    s_TexParams.clear();

    // The state every draw starts from: depth test LEQUAL, the rest off,
    // the whole target, cleared to black.
    glBindFramebuffer(GL_FRAMEBUFFER, s_nDrawFBO);
    gu_ForgetList();
    s_TexUsed.clear();
    {
        GUDraw D;
        gu_NoteDraw(D);
        gu_ApplyDrawState(D);
    }
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClearDepthf(1.0f);
    glClearStencil(0);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);

#ifdef NOLF_SDL
    gu_StartVR();
    glBindFramebuffer(GL_FRAMEBUFFER, s_nDrawFBO);
#endif
    gu_Log("gles.ren: %s, %dx%d, %dx antialiasing, depth clamp %s, clip distance %s", rd_Describe(), s_nWidth,
           s_nHeight, s_nSamples, s_bHwDepthClamp ? "hardware" : "shader", s_bClipDistance ? "yes" : "no");
    return true;
}

void rd_DestroyDevice(void)
{
    if (s_eglContext != EGL_NO_CONTEXT)
    {
        glFinish();
        gu_DestroyPrograms();
        for (auto& B : s_Buf)
        {
            glDeleteBuffers(1, &B.nVBO);
            glDeleteBuffers(1, &B.nIBO);
            glDeleteVertexArrays(1, &B.nVAO);
        }
        memset(s_Buf, 0, sizeof(s_Buf));
        gu_ForgetList();
#ifdef NOLF_SDL
        gu_StopVR();
#endif
        gu_DestroyTargets();
    }
    gu_DestroyContext();
    s_TexKind.clear();
    s_TexParams.clear();
}

// The front copy onto the window, scaled to fit with its proportions kept.
#ifdef NOLF_SDL
// The platform layer's touch controls and numbers, straight onto the window.
// What GL was given before is then given again at the next draw.
static void gu_DrawTriangles(int w, int h, const PlatOverlayVertex* v, int n)
{
    static GLuint s_nVAO2, s_nVBO2;
    if (!s_nOverlayProgram)
    {
        GLuint vs = gu_Compile(GL_VERTEX_SHADER, "#version 300 es\nlayout(location=0) in vec3 p; out float a;\n"
                               "void main() { gl_Position = vec4(p.xy, 0.0, 1.0); a = p.z; }\n");
        GLuint fs = gu_Compile(GL_FRAGMENT_SHADER, "#version 300 es\nprecision mediump float; in float a;\n"
                               "out vec4 c; void main() { c = a < 0.0 ? vec4(0.0, 0.0, 0.0, -a) : vec4(1.0, 1.0, 1.0, a); }\n");
        s_nOverlayProgram = glCreateProgram();
        glAttachShader(s_nOverlayProgram, vs);
        glAttachShader(s_nOverlayProgram, fs);
        glLinkProgram(s_nOverlayProgram);
        glDeleteShader(vs);
        glDeleteShader(fs);
        glGenVertexArrays(1, &s_nVAO2);
        glGenBuffers(1, &s_nVBO2);
        glBindVertexArray(s_nVAO2);
        glBindBuffer(GL_ARRAY_BUFFER, s_nVBO2);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(PlatOverlayVertex), NULL);
    }
    glUseProgram(s_nOverlayProgram);
    glBindVertexArray(s_nVAO2);
    glBindBuffer(GL_ARRAY_BUFFER, s_nVBO2);
    glBufferData(GL_ARRAY_BUFFER, n * sizeof(*v), v, GL_STREAM_DRAW);
    glViewport(0, 0, w, h);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDrawArrays(GL_TRIANGLES, 0, n);
    s_A.bValid = false;
    s_A.nProg = 0;
}
static void gu_DrawOverlay(int w, int h)
{
    const PlatOverlayVertex* v;
    if (int n = plat_TouchOverlay(w, h, &v))
        gu_DrawTriangles(w, h, v, n);
}
static void gu_DrawDark(float f)
{
    glDisable(GL_SCISSOR_TEST);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    const PlatOverlayVertex v[3] = { { -1, -1, -f }, { 3, -1, -f }, { -1, 3, -f } };
    gu_DrawTriangles(s_nEyeW, s_nEyeH, v, 3);
}
#endif

void rd_Present(void)
{
    if (s_eglContext == EGL_NO_CONTEXT)
        return;
    gu_Flush();
    uint64_t nStart = gu_Now();
    glDisable(GL_SCISSOR_TEST);
    s_A.bScissor = false;
    // The next frame starts with its depth cleared (gu_Flush): a phone's GPU,
    // which draws in tiles, need not write this one's out to memory.
    static const GLenum s_Depth[] = { GL_DEPTH_STENCIL_ATTACHMENT };
    glBindFramebuffer(GL_FRAMEBUFFER, s_nDrawFBO);
    glInvalidateFramebuffer(GL_FRAMEBUFFER, 1, s_Depth);
    s_bNewFrame = true;
    GLuint nPicture = s_nDrawFBO;
    if (s_nSamples > 1)
    {
        glBindFramebuffer(GL_READ_FRAMEBUFFER, s_nDrawFBO);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, s_nFrontFBO);
        glBlitFramebuffer(0, 0, s_nWidth, s_nHeight, 0, 0, s_nWidth, s_nHeight, GL_COLOR_BUFFER_BIT, GL_NEAREST);
        nPicture = s_nFrontFBO;
    }

    EGLint nWinW = s_nWidth, nWinH = s_nHeight;
#ifdef NOLF_SDL
    SDL_GL_GetDrawableSize(plat_SDLWindow(), &nWinW, &nWinH);
#else
    eglQuerySurface(s_eglDisplay, s_eglSurface, EGL_WIDTH, &nWinW);
    eglQuerySurface(s_eglDisplay, s_eglSurface, EGL_HEIGHT, &nWinH);
#endif
#ifdef NOLF_SDL
    if (vr_Running())
    {
        if (!s_bEyes)
            gu_DrawRoom();              // M-P8-17
        if (GLuint nTex = vr_Acquire(2))
        {
            gu_Give(nTex, nPicture, nPicture == s_nFrontFBO ? s_nFrontColor : s_nDrawColor, s_nWidth, s_nHeight);
            if (vr_Mips(2) > 1)
            {
                glBindTexture(GL_TEXTURE_2D, nTex);
                glGenerateMipmap(GL_TEXTURE_2D);
                glBindTexture(GL_TEXTURE_2D, 0);
            }
            glFlush();
            vr_Release(2);
        }
        if (vr_PanelFlat())
        {
            gu_PanelPicture();
            glBindFramebuffer(GL_READ_FRAMEBUFFER, s_nPanelFBO);
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, s_nPanelGive);
            glBlitFramebuffer(0, 0, WATCH_W, WATCH_H, 0, 0, WATCH_W, WATCH_H, GL_COLOR_BUFFER_BIT, GL_NEAREST);
            if (GLuint nTex = vr_Acquire(3))
            {
                gu_Give(nTex, s_nPanelGive, s_nPanelColor, WATCH_W, WATCH_H);
                glFlush();
                vr_Release(3);
            }
        }
        vr_EndFrame();
        gu_ForgetGL();
    }
#endif
#ifndef NOLF_QUEST                      // (nobody sees the window there)
    int nW = nWinW, nH = (int)((int64_t)nWinW * s_nHeight / s_nWidth);
    if (nH > nWinH)
    {
        nH = nWinH;
        nW = (int)((int64_t)nWinH * s_nWidth / s_nHeight);
    }
    int x = (nWinW - nW) / 2, y = (nWinH - nH) / 2;

    glBindFramebuffer(GL_READ_FRAMEBUFFER, nPicture);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    s_A.bColorMask = true;
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
#ifdef NOLF_SDL
    if (s_bEyes)
    {
        int nCut = s_nMirrorH > s_nHeight ? (s_nMirrorH - s_nHeight) / 2 : 0;
        glBindFramebuffer(GL_READ_FRAMEBUFFER, s_nMirrorFBO);
        glBlitFramebuffer(0, nCut, s_nWidth, s_nMirrorH - nCut, x, y, x + nW, y + nH, GL_COLOR_BUFFER_BIT, GL_LINEAR);
    }
    else
#endif
    glBlitFramebuffer(0, 0, s_nWidth, s_nHeight, x, y, x + nW, y + nH, GL_COLOR_BUFFER_BIT,
                      nW == s_nWidth && nH == s_nHeight ? GL_NEAREST : GL_LINEAR);
#endif
#ifdef NOLF_SDL
#ifndef NOLF_QUEST
    gu_DrawOverlay(nWinW, nWinH);
#endif
    uint64_t nSwap = gu_Now();
#ifndef NOLF_QUEST
    SDL_GL_SwapWindow(plat_SDLWindow());
#endif
    s_bEyes = s_bLayer = false;
    if (vr_Wanted())
    {
        if (vr_NewEyes())
            gu_RemakeEyes();
        vr_BeginFrame();                // (waits for the headset)
        gu_ForgetGL();
    }
    static uint64_t s_nLast;
    uint64_t nEnd = gu_Now();
    PlatFrameStats f = { s_Count.nDraws, s_Count.nPrims, s_Count.nTris, s_Count.nUploads, s_nWidth, s_nHeight, s_nSamples,
                         (nEnd - s_nLast) * 1e-6f, s_Count.nUpload * 1e-6f, s_Count.nDraw * 1e-6f, s_Count.nTexture * 1e-6f,
                         (nSwap - nStart) * 1e-6f, (nEnd - nSwap) * 1e-6f };
    if (s_nLast)
        plat_FrameStats(&f);
    s_nLast = nEnd;
    memset(&s_Count, 0, sizeof(s_Count));
#else
    eglSwapBuffers(s_eglDisplay, s_eglSurface);
#endif

    glBindFramebuffer(GL_FRAMEBUFFER, s_nDrawFBO);
}

const char* rd_Describe(void)
{
    static char buf[256];
    snprintf(buf, sizeof(buf), "%s (%s)", (const char*)glGetString(GL_RENDERER),
             (const char*)glGetString(GL_VERSION));
    return buf;
}

void rd_PrintInfo(void (*pPrint)(const char* pFormat, ...))
{
    pPrint("GL_VENDOR: %s", (const char*)glGetString(GL_VENDOR));
    pPrint("GL_RENDERER: %s", (const char*)glGetString(GL_RENDERER));
    pPrint("GL_VERSION: %s", (const char*)glGetString(GL_VERSION));
    pPrint("Target: %dx%d, %dx antialiasing", s_nWidth, s_nHeight, s_nSamples);
    pPrint("Depth clamp: %s; clip distance: %s; S3TC: %s; programs made: %d",
           s_bHwDepthClamp ? "EXT_depth_clamp" : "in the shader", s_bClipDistance ? "yes" : "no",
           g_RDCaps.bS3TC ? "yes" : "no (decoded)", (int)s_Programs.size());
}

// ---- state ------------------------------------------------------------------------------

static void gu_SetCap(RDCap eCap, bool bOn)
{
    switch (eCap)
    {
    case RD_BLEND:       s_S.bBlend = bOn; break;
    case RD_ALPHA_TEST:  s_S.bAlphaTest = bOn; break;
    case RD_DEPTH_TEST:  s_S.bDepthTest = bOn; break;
    case RD_FOG:         s_S.bFog = bOn; break;
    case RD_SCISSOR_TEST: s_S.bScissor = bOn; break;
    case RD_TEXTURE_2D:  s_S.Units[s_S.nActive].bEnabled = bOn; break;
    case RD_DEPTH_CLAMP: s_S.bDepthClamp = bOn; break;
    default: break;
    }
}

void rd_Enable(RDCap eCap)  { gu_SetCap(eCap, true); }
void rd_Disable(RDCap eCap) { gu_SetCap(eCap, false); }
void rd_CullBack(bool bOn)  { s_S.bCull = bOn; }

void rd_BlendFunc(RDBlend eSrc, RDBlend eDst)
{
    s_S.eBlendSrc = eSrc;
    s_S.eBlendDst = eDst;
}

void rd_Metal(const RDMetal* p)
{
    s_S.nMetal = 0;
    if (!p)
        return;
    s_aMetal[s_nMetal] = *p;
    s_nMetal = (s_nMetal + 1) % (int)(sizeof(s_aMetal) / sizeof(s_aMetal[0]));
    s_S.nMetal = s_nMetal ? s_nMetal : (int)(sizeof(s_aMetal) / sizeof(s_aMetal[0]));
}

void rd_AlphaGreater(float fRef)     { s_S.fAlphaRef = fRef; }
void rd_DepthFunc(RDDepthFunc eFunc) { s_S.eDepthFunc = eFunc; }
void rd_DepthMask(bool bWrite)       { s_S.bDepthMask = bWrite; }
void rd_ColorMask(bool bWrite)       { s_S.bColorMask = bWrite; }

void rd_FogColor(float r, float g, float b)
{
    s_S.FogColor[0] = r;
    s_S.FogColor[1] = g;
    s_S.FogColor[2] = b;
}

void rd_FogRange(float fStart, float fEnd)
{
    s_S.fFogStart = fStart;
    s_S.fFogEnd = fEnd;
}

void rd_Viewport(int x, int y, int w, int h)
{
    s_S.Viewport[0] = x;
    s_S.Viewport[1] = y;
    s_S.Viewport[2] = w;
    s_S.Viewport[3] = h;
}

void rd_DepthRange(float fNear, float fFar)
{
    s_S.DepthRange[0] = fNear;
    s_S.DepthRange[1] = fFar;
}

void rd_NearDepth(float fClip, float fNear, float fDepth0, float fDepth1)
{
    s_NearDepth[0] = fClip;
    s_NearDepth[1] = fNear;
    s_NearDepth[2] = fDepth0;
    s_NearDepth[3] = fDepth1;
}

void rd_Scissor(int x, int y, int w, int h)
{
    s_S.Scissor[0] = x;
    s_S.Scissor[1] = y;
    s_S.Scissor[2] = w;
    s_S.Scissor[3] = h;
}

void rd_PushAttrib(uint32_t nMask)
{
    GUAttribFrame f;
    f.nMask = nMask;
    f.S = s_S;
    s_AttribStack.push_back(f);
}

void rd_PopAttrib(void)
{
    if (s_AttribStack.empty())
        return;
    const GUAttribFrame& f = s_AttribStack.back();
    const GUState& o = f.S;
    uint32_t m = f.nMask;
    if (m & RD_ATTR_COLOR)
    {
        s_S.bBlend = o.bBlend;
        s_S.eBlendSrc = o.eBlendSrc;
        s_S.eBlendDst = o.eBlendDst;
        s_S.bAlphaTest = o.bAlphaTest;
        s_S.fAlphaRef = o.fAlphaRef;
        s_S.bColorMask = o.bColorMask;
        memcpy(s_S.ClearColor, o.ClearColor, sizeof(s_S.ClearColor));
    }
    if (m & RD_ATTR_DEPTH)
    {
        s_S.bDepthTest = o.bDepthTest;
        s_S.eDepthFunc = o.eDepthFunc;
        s_S.bDepthMask = o.bDepthMask;
    }
    if (m & RD_ATTR_FOG)
    {
        s_S.bFog = o.bFog;
        memcpy(s_S.FogColor, o.FogColor, sizeof(s_S.FogColor));
        s_S.fFogStart = o.fFogStart;
        s_S.fFogEnd = o.fFogEnd;
    }
    if (m & RD_ATTR_ENABLE)
    {
        s_S.bBlend = o.bBlend;
        s_S.bAlphaTest = o.bAlphaTest;
        s_S.bDepthTest = o.bDepthTest;
        s_S.bFog = o.bFog;
        s_S.bScissor = o.bScissor;
        s_S.bDepthClamp = o.bDepthClamp;
        s_S.bCull = o.bCull;
        for (int u = 0; u < GU_UNITS; u++)
            s_S.Units[u].bEnabled = o.Units[u].bEnabled;
    }
    if (m & RD_ATTR_TEXTURE)
    {
        s_S.nActive = o.nActive;
        memcpy(s_S.Units, o.Units, sizeof(s_S.Units));
    }
    if (m & RD_ATTR_SCISSOR)
    {
        s_S.bScissor = o.bScissor;
        memcpy(s_S.Scissor, o.Scissor, sizeof(s_S.Scissor));
    }
    if (m & RD_ATTR_VIEWPORT)
    {
        memcpy(s_S.Viewport, o.Viewport, sizeof(s_S.Viewport));
        memcpy(s_S.DepthRange, o.DepthRange, sizeof(s_S.DepthRange));
    }
    s_AttribStack.pop_back();
}

// ---- texture units ------------------------------------------------------------------------

void rd_ActiveTexture(int nUnit)
{
    if (nUnit < 0 || nUnit >= GU_UNITS)
        return;
    s_S.nActive = nUnit;
}

void rd_TexEnv(RDTexEnv eEnv)
{
    GUUnit& u = s_S.Units[s_S.nActive];
    u.bCombine = false;
    u.eEnv = eEnv;
}

void rd_TexCombine(const RDCombine& c)
{
    GUUnit& u = s_S.Units[s_S.nActive];
    u.bCombine = true;
    u.Combine = c;
}

// ---- textures --------------------------------------------------------------------------------

uint32_t rd_GenTexture(void)
{
    GLuint n = 0;
    glGenTextures(1, &n);
    return n;
}

void rd_DeleteTexture(uint32_t nTex)
{
    GLuint n = nTex;
    if (gu_ListUses(nTex))
        gu_Flush();
    glDeleteTextures(1, &n);
    gu_SetKind(nTex, GK_NONE);
    if (nTex < s_TexParams.size())
        memset(&s_TexParams[nTex], 0xFF, sizeof(s_TexParams[nTex]));
    for (int u = 0; u < GU_UNITS; u++)
    {
        if (s_S.Units[u].nTex == nTex)
            s_S.Units[u].nTex = 0;      // GL unbinds a deleted texture
        if (s_GLTex[u] == nTex)
            s_GLTex[u] = 0;
    }
}

void rd_BindTexture(uint32_t nTex)
{
    s_S.Units[s_S.nActive].nTex = nTex;
}

// The texture on the active unit, in GL, to be changed: first drawn is what
// was to be drawn with it as it is.
static uint64_t s_nEditStart;
static void gu_EditTexture(void)
{
    uint32_t nTex = s_S.Units[s_S.nActive].nTex;
    if (gu_ListUses(nTex))
        gu_Flush();
    gu_GLBind(s_S.nActive, nTex);
    s_Count.nUploads++;
    gu_GLActive(s_S.nActive);
    s_nEditStart = gu_Now();
}

static std::vector<uint8_t> s_Convert;

// rdev.h's pixels into what the texture holds: RGBA or RGB bytes, or 5:6:5
// words. Returns the data to upload, tightly packed.
static const void* gu_ConvertPixels(RDPixels eSrc, const void* pData, int w, int h, int nRowPixels,
                                    GUKind eKind, GLenum* pFormat, GLenum* pType)
{
    int nRow = nRowPixels ? nRowPixels : w;
    switch (eKind)
    {
    case GK_RGB8:   *pFormat = GL_RGB;  *pType = GL_UNSIGNED_BYTE; break;
    case GK_RGB565: *pFormat = GL_RGB;  *pType = GL_UNSIGNED_SHORT_5_6_5; break;
    default:        *pFormat = GL_RGBA; *pType = GL_UNSIGNED_BYTE; break;
    }
    if (!pData)
        return NULL;
    // Already in the right form and tightly packed.
    if (nRow == w && ((eSrc == RD_PIX_RGBA && eKind == GK_RGBA8) || (eSrc == RD_PIX_RGB && eKind == GK_RGB8) ||
                      (eSrc == RD_PIX_565 && eKind == GK_RGB565)))
        return pData;

    int nSrcBytes = eSrc == RD_PIX_RGB ? 3 : eSrc == RD_PIX_565 ? 2 : 4;
    int nDstBytes = eKind == GK_RGB8 ? 3 : eKind == GK_RGB565 ? 2 : 4;
    s_Convert.resize((size_t)w * h * nDstBytes);
    uint8_t* pOut = s_Convert.data();
    for (int y = 0; y < h; y++)
    {
        const uint8_t* pIn = (const uint8_t*)pData + (size_t)y * nRow * nSrcBytes;
        for (int x = 0; x < w; x++)
        {
            uint8_t r, g, b, a = 255;
            switch (eSrc)
            {
            case RD_PIX_BGRA:
            {
                uint32_t v;
                memcpy(&v, pIn + x * 4, 4);
                a = (uint8_t)(v >> 24);
                r = (uint8_t)(v >> 16);
                g = (uint8_t)(v >> 8);
                b = (uint8_t)v;
                break;
            }
            case RD_PIX_RGBA:
                r = pIn[x * 4];
                g = pIn[x * 4 + 1];
                b = pIn[x * 4 + 2];
                a = pIn[x * 4 + 3];
                break;
            case RD_PIX_RGB:
                r = pIn[x * 3];
                g = pIn[x * 3 + 1];
                b = pIn[x * 3 + 2];
                break;
            default:
            {
                uint16_t v;
                memcpy(&v, pIn + x * 2, 2);
                uint8_t r5 = (uint8_t)(v >> 11), g6 = (uint8_t)((v >> 5) & 63), b5 = (uint8_t)(v & 31);
                r = (uint8_t)(r5 << 3 | r5 >> 2);
                g = (uint8_t)(g6 << 2 | g6 >> 4);
                b = (uint8_t)(b5 << 3 | b5 >> 2);
                break;
            }
            }
            if (eKind == GK_RGB565)
            {
                uint16_t v = (uint16_t)((r >> 3) << 11 | (g >> 2) << 5 | (b >> 3));
                memcpy(pOut, &v, 2);
                pOut += 2;
            }
            else
            {
                *pOut++ = r;
                *pOut++ = g;
                *pOut++ = b;
                if (eKind != GK_RGB8)
                    *pOut++ = a;
            }
        }
    }
    return s_Convert.data();
}

void rd_TexImage(int nLevel, RDFormat eFormat, int w, int h, RDPixels ePixels, const void* pData, int nRowPixels)
{
    GUKind eKind = GK_RGBA8;
    GLint nInternal = GL_RGBA8;
    if (eFormat == RD_FMT_RGB8)
    {
        eKind = GK_RGB8;
        nInternal = GL_RGB8;
    }
    else if (eFormat == RD_FMT_RGB)
    {
        // The 16-bit screen copy: kept 5:6:5 when it comes that way.
        eKind = ePixels == RD_PIX_565 ? GK_RGB565 : GK_RGB8;
        nInternal = eKind == GK_RGB565 ? GL_RGB565 : GL_RGB8;
    }
    GLenum nFormat, nType;
    const void* p = gu_ConvertPixels(ePixels, pData, w, h, nRowPixels, eKind, &nFormat, &nType);
    gu_EditTexture();
    glTexImage2D(GL_TEXTURE_2D, nLevel, nInternal, w, h, 0, nFormat, nType, p);
    s_Count.nTexture += gu_Now() - s_nEditStart;
    if (nLevel == 0)
    {
        gu_SetKind(s_S.Units[s_S.nActive].nTex, eKind);
        s_pLast = NULL;                 // a unit's alpha may have changed
    }
}

void rd_TexSubImage(int nLevel, int x, int y, int w, int h, RDPixels ePixels, const void* pData)
{
    GUKind eKind = gu_KindOf(s_S.Units[s_S.nActive].nTex);
    if (eKind == GK_DXT_ALPHA || eKind == GK_DXT_OPAQUE)
        return;                         // compressed: no partial uploads
    if (eKind == GK_NONE)
        eKind = GK_RGBA8;
    GLenum nFormat, nType;
    const void* p = gu_ConvertPixels(ePixels, pData, w, h, 0, eKind, &nFormat, &nType);
    gu_EditTexture();
    glTexSubImage2D(GL_TEXTURE_2D, nLevel, x, y, w, h, nFormat, nType, p);
    s_Count.nTexture += gu_Now() - s_nEditStart;
}

void rd_CompressedTexImage(int nLevel, RDFormat eFormat, int w, int h, uint32_t nBytes, const void* pData)
{
    if (!g_RDCaps.bS3TC)
    {
        static bool s_bWarned;
        if (!s_bWarned)
            gu_Log("gles.ren: a DXT texture without S3TC support (the core should have decoded it)");
        s_bWarned = true;
        return;
    }
    GLenum nFormat = eFormat == RD_FMT_DXT1  ? GLX_COMPRESSED_RGB_S3TC_DXT1 :
                     eFormat == RD_FMT_DXT1A ? GLX_COMPRESSED_RGBA_S3TC_DXT1 :
                     eFormat == RD_FMT_DXT3  ? GLX_COMPRESSED_RGBA_S3TC_DXT3 :
                                               GLX_COMPRESSED_RGBA_S3TC_DXT5;
    gu_EditTexture();
    glCompressedTexImage2D(GL_TEXTURE_2D, nLevel, nFormat, w, h, 0, (GLsizei)nBytes, pData);
    if (nLevel == 0)
    {
        gu_SetKind(s_S.Units[s_S.nActive].nTex, eFormat == RD_FMT_DXT1 ? GK_DXT_OPAQUE : GK_DXT_ALPHA);
        s_pLast = NULL;
    }
}

// A parameter of the active unit's texture: given to GL when it is new (the
// core gives a sprite's each time it draws it).

static void gu_TexParam(int nWhich, GLenum eParam, GLint nValue)
{
    uint32_t nTex = s_S.Units[s_S.nActive].nTex;
    if (nTex >= s_TexParams.size())
    {
        GUTexParams none;
        memset(&none, 0xFF, sizeof(none));
        s_TexParams.resize(nTex + 64, none);
    }
    GLint& v = s_TexParams[nTex].v[nWhich];
    if (v == nValue)
        return;
    gu_EditTexture();
    glTexParameteri(GL_TEXTURE_2D, eParam, nValue);
    v = nValue;
}

void rd_TexFilter(RDFilter eMin, RDFilter eMag)
{
    static const GLint filter[] = {
        GL_NEAREST, GL_LINEAR, GL_NEAREST_MIPMAP_NEAREST, GL_LINEAR_MIPMAP_NEAREST,
        GL_NEAREST_MIPMAP_LINEAR, GL_LINEAR_MIPMAP_LINEAR
    };
    gu_TexParam(TP_MIN, GL_TEXTURE_MIN_FILTER, filter[eMin]);
    // Magnification has no mipmaps: GL takes only NEAREST or LINEAR.
    gu_TexParam(TP_MAG, GL_TEXTURE_MAG_FILTER, eMag == RD_NEAREST ? GL_NEAREST : GL_LINEAR);
}

void rd_TexWrap(bool bRepeatS, bool bRepeatT)
{
    gu_TexParam(TP_S, GL_TEXTURE_WRAP_S, bRepeatS ? GL_REPEAT : GL_CLAMP_TO_EDGE);
    gu_TexParam(TP_T, GL_TEXTURE_WRAP_T, bRepeatT ? GL_REPEAT : GL_CLAMP_TO_EDGE);
}

void rd_TexMaxLevel(int nLevel)
{
    gu_TexParam(TP_LEVELS, GL_TEXTURE_MAX_LEVEL, nLevel);
}

void rd_TexAniso(float fAniso)
{
    if (g_RDCaps.bAniso)
        gu_TexParam(TP_ANISO, GLX_TEXTURE_MAX_ANISOTROPY, (GLint)fAniso);
}

// ---- matrices ---------------------------------------------------------------------------------

void rd_MatrixMode(RDMatrixMode eMode) { s_eMatMode = eMode; }

void rd_LoadIdentity(void)
{
    gu_Identity(gu_Top());
    gu_Touched();
}

void rd_LoadMatrix(const float* m)
{
    memcpy(gu_Top().m, m, sizeof(float) * 16);
    gu_Touched();
}

void rd_MultMatrix(const float* m)
{
    gu_Mul(gu_Top(), m);
    gu_Touched();
}

void rd_PushMatrix(void)
{
    switch (s_eMatMode)
    {
    case RD_PROJECTION:
        if (s_nP + 1 < GU_P_DEPTH)
        {
            s_P[s_nP + 1] = s_P[s_nP];
            s_nP++;
        }
        break;
    case RD_TEXTURE:
    {
        int u = s_S.nActive;
        if (s_nTex[u] + 1 < GU_TEX_DEPTH)
        {
            s_Tex[u][s_nTex[u] + 1] = s_Tex[u][s_nTex[u]];
            s_nTex[u]++;
        }
        break;
    }
    default:
        if (s_nMV + 1 < GU_MV_DEPTH)
        {
            s_MV[s_nMV + 1] = s_MV[s_nMV];
            s_nMV++;
        }
        break;
    }
}

void rd_PopMatrix(void)
{
    switch (s_eMatMode)
    {
    case RD_PROJECTION: if (s_nP > 0) s_nP--; break;
    case RD_TEXTURE:    if (s_nTex[s_S.nActive] > 0) s_nTex[s_S.nActive]--; break;
    default:            if (s_nMV > 0) s_nMV--; break;
    }
    gu_Touched();
}

void rd_Ortho(double l, double r, double b, double t, double n, double f)
{
    float m[16];
    memset(m, 0, sizeof(m));
    m[0] = (float)(2.0 / (r - l));
    m[5] = (float)(2.0 / (t - b));
    m[10] = (float)(-2.0 / (f - n));
    m[12] = (float)(-(r + l) / (r - l));
    m[13] = (float)(-(t + b) / (t - b));
    m[14] = (float)(-(f + n) / (f - n));
    m[15] = 1.0f;
    rd_MultMatrix(m);
}

// ---- drawing ------------------------------------------------------------------------------------

// The list's vertices and triangles, into the next buffer. How is measured:
// where writing into the buffer turns out slow, giving it anew each time is
// tried, and the quicker kept.
static void gu_Upload(void)
{
    static int      s_nHow, s_nTimes;   // 0: into the buffer; 1: a new one each time
    static uint64_t s_nTook[2];
    static bool     s_bSettled;
    uint64_t nStart = gu_Now();
    s_nBuf = (s_nBuf + 1) % GU_BUFFERS;
    auto& B = s_Buf[s_nBuf];
    glBindVertexArray(B.nVAO);
    glBindBuffer(GL_ARRAY_BUFFER, B.nVBO);
    size_t nV = s_Verts.size() * sizeof(GUVertex), nI = s_Index.size() * sizeof(uint32_t);
    if (s_nHow == 1)
    {
        glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)nV, s_Verts.data(), GL_STREAM_DRAW);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)nI, s_Index.data(), GL_STREAM_DRAW);
        B.nV = B.nI = 0;
    }
    else
    {
        if (nV > B.nV)
        {
            B.nV = nV + nV / 2 + 65536;
            glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)B.nV, NULL, GL_DYNAMIC_DRAW);
        }
        if (nI > B.nI)
        {
            B.nI = nI + nI / 2 + 16384;
            glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)B.nI, NULL, GL_DYNAMIC_DRAW);
        }
        glBufferSubData(GL_ARRAY_BUFFER, 0, (GLsizeiptr)nV, s_Verts.data());
        glBufferSubData(GL_ELEMENT_ARRAY_BUFFER, 0, (GLsizeiptr)nI, s_Index.data());
    }
    uint64_t nTook = gu_Now() - nStart;
    s_Count.nUpload += nTook;
    // sixty of a real frame's size each way, the second way only if the first is slow
    if (s_bSettled || s_Verts.size() < 2000)
        return;
    s_nTook[s_nHow] += nTook;
    if (++s_nTimes < 60)
        return;
    s_nTimes = 0;
    if (s_nHow == 0 && s_nTook[0] > 60 * 2000000ull)
    {
        s_nHow = 1;
        return;
    }
    s_bSettled = true;
    if (s_nTook[1] > s_nTook[0])
        s_nHow = 0;
    gu_Log("gles.ren: vertices take %.2f ms a frame%s", s_nTook[s_nHow] / 60e6, s_nHow ? " (new buffers)" : "");
}

// Plays the list.
static void gu_Flush(void)
{
    if (s_List.empty())
        return;
    if (s_eglContext == EGL_NO_CONTEXT)
    {
        gu_ForgetList();
        return;
    }
    if (!s_Index.empty())
        gu_Upload();
    uint64_t nStart = gu_Now();
    if (s_bNewFrame)
    {
        GUState S = s_S;
        S.bScissor = false;
        S.bDepthMask = true;
        gu_ApplyClearState(S);
        glClear(GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
        s_bNewFrame = false;
    }
    for (const GUDraw& D : s_List)
        if (!D.eMode)
        {
            gu_ApplyClearState(D.S);    // (not all a draw needs: bValid is the draw's to set)
            glClearColor(D.S.ClearColor[0], D.S.ClearColor[1], D.S.ClearColor[2], D.S.ClearColor[3]);
            glClear(D.nClear);
        }
        else if (D.nMesh)
        {
            const GUMesh& M = s_Meshes[D.nMesh - 1];
            if (gu_ApplyDrawState(D))
            {
                glBindVertexArray(M.nVAO);
                glDrawElements(GL_TRIANGLES, M.nIndex, GL_UNSIGNED_SHORT, (void*)(size_t)(D.bTurned ? M.nIndex * 2 : 0));
                glBindVertexArray(s_Buf[s_nBuf].nVAO);
                s_Count.nDraws++;
                s_Count.nTris += M.nIndex / 3;
            }
        }
        else if (gu_ApplyDrawState(D))
        {
            glDrawElements(D.eMode, (GLsizei)D.nIndex, GL_UNSIGNED_INT, (void*)(D.nFirst * sizeof(uint32_t)));
            s_Count.nDraws++;
            s_Count.nTris += (int)D.nIndex / 3;
        }
    s_Count.nDraw += gu_Now() - nStart;
    gu_ForgetList();
}

static RDPrim   s_ePrim;
static size_t   s_nFirst;               // of s_Verts, where the primitive being given begins
static GUVertex s_Cur = { 0, 0, 0, { 255, 255, 255, 255 }, { 0, 0, 0, 1 }, { { 0, 0 }, { 0, 0 }, { 0, 0 } } };

// Room for so many more corners of triangles or lines, in the draw before if it is the same.
static uint32_t* gu_Indices(GLenum eMode, size_t nIndex)
{
    if (s_List.empty() || s_List.back().eMode != eMode || s_List.back().nMesh || !gu_SameDraw(s_List.back()))
    {
        s_List.emplace_back();
        GUDraw& D = s_List.back();
        gu_NoteDraw(D);
        D.eMode = eMode;
        D.nFirst = (uint32_t)s_Index.size();
        D.nIndex = 0;
        for (int u = 0; u < GU_UNITS; u++)
            if (D.S.Units[u].bEnabled)
                gu_UseTexture(D.S.Units[u].nTex);
    }
    s_List.back().nIndex += (uint32_t)nIndex;
    size_t nOld = s_Index.size();
    s_Index.resize(nOld + nIndex);
    return &s_Index[nOld];
}

void rd_Begin(RDPrim ePrim)
{
    s_ePrim = ePrim;
    s_nFirst = s_Verts.size();
}

void rd_End(void)
{
    size_t n = s_Verts.size() - s_nFirst, nIndex = 0;
    GLenum eMode = s_ePrim == RD_LINES ? GL_LINES : GL_TRIANGLES;
    switch (s_ePrim)
    {
    case RD_TRIANGLE_FAN: nIndex = n > 2 ? (n - 2) * 3 : 0; break;
    case RD_LINES:        nIndex = n & ~(size_t)1; break;
    case RD_QUADS:        nIndex = n / 4 * 6; break;
    default:              nIndex = n - n % 3; break;
    }
    if (!nIndex || s_eglContext == EGL_NO_CONTEXT)
    {
        s_Verts.resize(s_nFirst);
        return;
    }
    s_Count.nPrims++;
    uint32_t a = (uint32_t)s_nFirst;
    uint32_t* p = gu_Indices(eMode, nIndex);
    switch (s_ePrim)
    {
    case RD_TRIANGLE_FAN:
        for (uint32_t i = 2; i < n; i++, p += 3)
            p[0] = a, p[1] = a + i - 1, p[2] = a + i;
        break;
    case RD_QUADS:
        // Each quad a, b, c, d as triangles a, b, c and a, c, d.
        for (uint32_t i = 0; i + 3 < n; i += 4, p += 6)
            p[0] = a + i, p[1] = a + i + 1, p[2] = a + i + 2, p[3] = a + i, p[4] = a + i + 2, p[5] = a + i + 3;
        break;
    default:
        for (uint32_t i = 0; i < nIndex; i++)
            p[i] = a + i;
        break;
    }
    if (s_Verts.size() > 500000)        // (a screen drawn on for ever without being shown)
        gu_Flush();
}

// ---- shapes that stay on the card (M-P8-31) ------------------------------------------

int rd_MeshMake(const RDMeshVert* pVerts, int nVerts, const uint16_t* pIndex, int nIndex)
{
    if (s_eglContext == EGL_NO_CONTEXT || nVerts <= 0 || nVerts > 65535 || nIndex <= 0)
        return 0;
    std::vector<GUVertex> V((size_t)nVerts);
    std::vector<uint16_t> I((size_t)nIndex * 2);    // ..and turned over, for a mirror's image
    for (int i = 0; i < nVerts; i++)
    {
        const RDMeshVert& v = pVerts[i];
        GUVertex& o = V[(size_t)i];
        memset(&o, 0, sizeof(o));
        o.x = v.p[0]; o.y = v.p[1]; o.z = v.p[2];
        o.t0[0] = v.uv[0]; o.t0[1] = v.uv[1]; o.t0[3] = 1.0f;
        o.t[0][0] = v.n[0]; o.t[0][1] = v.n[1];
        o.t[1][0] = v.n[2]; o.t[1][1] = v.fPart;
    }
    for (int i = 0; i + 2 < nIndex; i += 3)
        for (int k = 0; k < 3; k++)
        {
            I[(size_t)(i + k)] = pIndex[i + k];
            I[(size_t)(nIndex + i + k)] = pIndex[i + 2 - k];
        }
    GUMesh M;
    glGenVertexArrays(1, &M.nVAO);
    glGenBuffers(1, &M.nVBO);
    glGenBuffers(1, &M.nIBO);
    glBindVertexArray(M.nVAO);
    glBindBuffer(GL_ARRAY_BUFFER, M.nVBO);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(V.size() * sizeof(GUVertex)), V.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, M.nIBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)(I.size() * 2), I.data(), GL_STATIC_DRAW);
    gu_Attribs();
    glBindVertexArray(s_Buf[s_nBuf].nVAO);
    glBindBuffer(GL_ARRAY_BUFFER, s_Buf[s_nBuf].nVBO);
    M.nIndex = nIndex;
    s_Meshes.push_back(M);
    return s_nMeshBase + (int)s_Meshes.size();
}

bool rd_MeshIs(int nMesh) { return nMesh > s_nMeshBase && nMesh <= s_nMeshBase + (int)s_Meshes.size(); }

void rd_MeshDraw(int nMesh, bool bTurned, const float* pParts, int nParts, const float* pSides)
{
    if (!rd_MeshIs(nMesh) || !s_S.nMetal || nParts <= 0 || nParts > RD_MESHPARTS)
        return;
    s_Count.nPrims++;
    s_List.emplace_back();
    GUDraw& D = s_List.back();
    gu_NoteDraw(D);
    D.eMode = GL_TRIANGLES;
    D.nFirst = D.nIndex = 0;
    D.nMesh = nMesh - s_nMeshBase;
    D.nPart = (int)s_Parts.size();
    D.nParts = nParts;
    D.bTurned = bTurned;
    memcpy(D.Sides, pSides, sizeof(D.Sides));
    s_Parts.insert(s_Parts.end(), pParts, pParts + nParts * 12);
    for (int u = 0; u < GU_UNITS; u++)
        if (D.S.Units[u].bEnabled)
            gu_UseTexture(D.S.Units[u].nTex);
}

#ifdef NOLF_NATIVE
void rd_Polys(const RDVert* pVerts, const uint8_t* pEach, int nPolys)
{
    size_t nV = 0, nI = 0, nFirst = s_Verts.size();
    if (s_eglContext == EGL_NO_CONTEXT)
        return;
    for (int i = 0; i < nPolys; i++)
    {
        int n = pEach ? pEach[i] : 3;
        nV += n;
        nI += n > 2 ? (n - 2) * 3 : 0;
    }
    if (!nI)
        return;
    s_Count.nPrims += nPolys;
    s_Verts.resize(nFirst + nV, s_Cur);
    GUVertex* v = &s_Verts[nFirst];
    for (size_t i = 0; i < nV; i++, v++, pVerts++)
    {
        v->x = pVerts->p[0], v->y = pVerts->p[1], v->z = pVerts->p[2];
        memcpy(v->c, pVerts->c, 4);
        v->t0[0] = pVerts->uv[0], v->t0[1] = pVerts->uv[1], v->t0[2] = 0.0f, v->t0[3] = 1.0f;
    }
    s_Cur = v[-1];
    uint32_t* p = gu_Indices(GL_TRIANGLES, nI);
    uint32_t  a = (uint32_t)nFirst;
    for (int i = 0; i < nPolys; i++)
    {
        uint32_t n = pEach ? pEach[i] : 3;
        for (uint32_t k = 2; k < n; k++, p += 3)
            p[0] = a, p[1] = a + k - 1, p[2] = a + k;
        a += n;
    }
    if (s_Verts.size() > 500000)
        gu_Flush();
}
#endif

static uint8_t gu_Byte(float f)
{
    return f <= 0.0f ? 0 : f >= 1.0f ? 255 : (uint8_t)(f * 255.0f + 0.5f);
}

void rd_Color4ub(uint8_t r, uint8_t g, uint8_t b, uint8_t a)
{
    s_Cur.c[0] = r;
    s_Cur.c[1] = g;
    s_Cur.c[2] = b;
    s_Cur.c[3] = a;
}

void rd_Color4f(float r, float g, float b, float a)
{
    rd_Color4ub(gu_Byte(r), gu_Byte(g), gu_Byte(b), gu_Byte(a));
}

void rd_TexCoord2f(float s, float t) { rd_TexCoord4f(s, t, 0.0f, 1.0f); }

void rd_TexCoord4f(float s, float t, float r, float q)
{
    s_Cur.t0[0] = s;
    s_Cur.t0[1] = t;
    s_Cur.t0[2] = r;
    s_Cur.t0[3] = q;
}

void rd_MultiTexCoord2f(int nUnit, float s, float t)
{
    if (nUnit == 0)
        rd_TexCoord2f(s, t);
    else if (nUnit > 0 && nUnit < GU_UNITS)
    {
        s_Cur.t[nUnit - 1][0] = s;
        s_Cur.t[nUnit - 1][1] = t;
    }
}

void rd_Vertex2f(float x, float y) { rd_Vertex3f(x, y, 0.0f); }

void rd_Vertex3f(float x, float y, float z)
{
    s_Cur.x = x;
    s_Cur.y = y;
    s_Cur.z = z;
    s_Verts.push_back(s_Cur);
}

// ---- the frame buffer -----------------------------------------------------------------------------

void rd_ClearColor(float r, float g, float b, float a)
{
    s_S.ClearColor[0] = r;
    s_S.ClearColor[1] = g;
    s_S.ClearColor[2] = b;
    s_S.ClearColor[3] = a;
}

void rd_Clear(uint32_t nWhat)
{
    if (s_eglContext == EGL_NO_CONTEXT || !nWhat)
        return;
    s_List.emplace_back();
    GUDraw& D = s_List.back();
    D.S = s_S;
    D.eMode = 0;
    D.nClear = (nWhat & RD_CLEAR_COLOR ? GL_COLOR_BUFFER_BIT : 0) |
               (nWhat & RD_CLEAR_DEPTH ? GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT : 0);
}

// Read as RGBA bytes (what every GLES can read), bottom-up; turned into
// rdev.h's top-down BGRA words or 5:6:5 here.
void rd_ReadPixels(int x, int y, int w, int h, RDPixels ePixels, void* pDest, bool bFront)
{
    if (s_eglContext == EGL_NO_CONTEXT || w <= 0 || h <= 0)
        return;
    // (the last frame shown is the draw target as it is until the list is
    // played, unless it was resolved into a copy)
    if (!bFront)
        gu_Flush();
    GLuint nSource = s_nDrawFBO;
    if (bFront)
        nSource = s_nSamples > 1 ? s_nFrontFBO : s_nDrawFBO;
    else if (s_nSamples > 1)
    {
        // A multisampled target cannot be read: resolve it into a scratch
        // copy (not the front one, which holds the last presented frame).
        if (!s_nReadFBO)
            s_nReadFBO = gu_ColorTarget(&s_nReadColor, 1);
        glDisable(GL_SCISSOR_TEST);
        s_A.bScissor = false;
        glBindFramebuffer(GL_READ_FRAMEBUFFER, s_nDrawFBO);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, s_nReadFBO);
        glBlitFramebuffer(0, 0, s_nWidth, s_nHeight, 0, 0, s_nWidth, s_nHeight, GL_COLOR_BUFFER_BIT, GL_NEAREST);
        nSource = s_nReadFBO;
    }
    std::vector<uint8_t> rgba((size_t)w * h * 4);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, nSource);
    glReadPixels(x, s_nHeight - y - h, w, h, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
    glBindFramebuffer(GL_FRAMEBUFFER, s_nDrawFBO);

    for (int row = 0; row < h; row++)
    {
        const uint8_t* pIn = rgba.data() + (size_t)(h - 1 - row) * w * 4;
        if (ePixels == RD_PIX_565)
        {
            uint16_t* pOut = (uint16_t*)pDest + (size_t)row * w;
            for (int i = 0; i < w; i++, pIn += 4)
                pOut[i] = (uint16_t)((pIn[0] >> 3) << 11 | (pIn[1] >> 2) << 5 | (pIn[2] >> 3));
        }
        else
        {
            uint32_t* pOut = (uint32_t*)pDest + (size_t)row * w;
            for (int i = 0; i < w; i++, pIn += 4)
                pOut[i] = (uint32_t)pIn[3] << 24 | (uint32_t)pIn[0] << 16 | (uint32_t)pIn[1] << 8 | pIn[2];
        }
    }
}
