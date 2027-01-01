// mr_sprites.cpp -- sprites (OT_SPRITE), and the world's light grid that
// lights sprites and models.
//
// r_DrawSprite and r_DrawRotateableSprite (docs/objects.md part III.1): the
// engine advances a sprite's animation and the renderer draws its current
// frame, a texture, as a camera-facing quad half the texture's size times
// the object's scale on each side (rotatable sprites: in the object's own
// orientation, from either side). The colour is the object's, plus the
// light grid's at its position unless it is FLAG_NOLIGHT. Sprites are
// translucent: they are drawn far to near after everything solid.

#include <math.h>

#include "mrobjects.h"

#define FLAG_SPRITEBIAS        0x4
#define FLAG_ROTATEABLESPRITE  0x8
#define FLAG_GLOWSPRITE        0x20

// The light grid, MainWorld+0xfc (r_GetSpriteColor 0x15df70): one 4-byte
// cell (r, g, b, unused) per grid point, sampled trilinearly.
void mr_LightGridSample(const LTVector& pos, float* pOut)
{
    pOut[0] = pOut[1] = pOut[2] = 0.0f;
    MainWorld* pWorld = g_Frame.m_pContext ? g_Frame.m_pContext->m_pWorld : NULL;
    if (!pWorld)
        return;
    const uint8_t* pBase = (const uint8_t*)pWorld;
    const uint8_t* pData = *(const uint8_t* const*)(pBase + 0xfc);
    if (!pData)
        return;
    int32_t nRow = *(const int32_t*)(pBase + 0x104);
    int32_t nMax[3] = { *(const int32_t*)(pBase + 0x110), *(const int32_t*)(pBase + 0x114),
                        *(const int32_t*)(pBase + 0x118) };
    int32_t nSlice = *(const int32_t*)(pBase + 0x11c);
    const float* pInvCell = (const float*)(pBase + 0x12c);
    const float* pOrigin = (const float*)(pBase + 0x138);
    float f[3] = { (pos.x - pOrigin[0]) * pInvCell[0], (pos.y - pOrigin[1]) * pInvCell[1],
                   (pos.z - pOrigin[2]) * pInvCell[2] };
    int idx[3];
    float t[3];
    for (int i = 0; i < 3; i++)
    {
        idx[i] = (int)f[i];
        if (idx[i] < 0) idx[i] = 0;
        if (idx[i] > nMax[i]) idx[i] = nMax[i];
        t[i] = f[i] - floorf(f[i]);
        if (t[i] < 0.0f) t[i] = 0.0f;
        if (t[i] > 1.0f) t[i] = 1.0f;
    }
    const uint8_t* c = pData + ((idx[2] * nSlice + idx[1] * nRow + idx[0]) << 2);
    int dx = 4, dy = nRow * 4, dz = nSlice * 4;
    // A cell is B, G, R and a pad byte: red is at +2 (d3d.ren 0x1001ab1a).
    for (int ch = 0; ch < 3; ch++)
    {
        int b = 2 - ch;
        float c000 = c[b], c100 = c[dx + b], c010 = c[dy + b], c110 = c[dy + dx + b];
        float c001 = c[dz + b], c101 = c[dz + dx + b], c011 = c[dz + dy + b], c111 = c[dz + dy + dx + b];
        float x00 = c000 + (c100 - c000) * t[0], x10 = c010 + (c110 - c010) * t[0];
        float x01 = c001 + (c101 - c001) * t[0], x11 = c011 + (c111 - c011) * t[0];
        float y0 = x00 + (x10 - x00) * t[1], y1 = x01 + (x11 - x01) * t[1];
        pOut[ch] = y0 + (y1 - y0) * t[2];
    }
}

#define FLAG_ONLYLIGHTWORLD 0x20     // a light's: it lights the world, not objects

// r_CalcLightAdd (d3d.ren 0x1001e210): the visible lights near the object;
// a light colour below 128 takes light away.
void mr_CalcLightAdd(const LTVector& pos, float* pOut)
{
    if (!cvi(CV_DynamicLight))
        return;
    MRObjList* pLights = mr_ObjList(VS_LIGHTS);
    for (uint32_t i = 0; i < pLights->m_nObjects; i++)
    {
        LTObject* L = pLights->m_pObjects[i];
        if (L->m_Flags & FLAG_ONLYLIGHTWORLD)
            continue;
        float r;
        memcpy(&r, (const uint8_t*)L + 0x1a8, 4);
        float dx = L->m_Pos.x - pos.x, dy = L->m_Pos.y - pos.y, dz = L->m_Pos.z - pos.z;
        float d2 = dx * dx + dy * dy + dz * dz;
        if (r * r <= d2)
            continue;
        float s = (1.0f - sqrtf(d2) / r) * 0.7f;
        pOut[0] += (2.0f * L->m_ColorR - 255.0f) * s;
        pOut[1] += (2.0f * L->m_ColorG - 255.0f) * s;
        pOut[2] += (2.0f * L->m_ColorB - 255.0f) * s;
    }
}

// r_GetSpriteColor: the object's colour plus the light at it (added, not
// multiplied), its alpha.
static void mr_SpriteColor(LTObject* pObj, uint8_t* pRGBA)
{
    float add[3] = { 0, 0, 0 };
    if (!(pObj->m_Flags & FLAG_NOLIGHT))
    {
        mr_LightGridSample(pObj->m_Pos, add);
        mr_CalcLightAdd(pObj->m_Pos, add);
    }
    float c[3] = { pObj->m_ColorR + add[0], pObj->m_ColorG + add[1], pObj->m_ColorB + add[2] };
    for (int i = 0; i < 3; i++)
        pRGBA[i] = (uint8_t)(c[i] > 255.0f ? 255.0f : c[i] < 0.0f ? 0.0f : c[i]);
    pRGBA[3] = pObj->m_ColorA;
}

// The sprite's blend (docs/objects.md III.0.5): additive and multiply sprites
// fog towards black.
void mr_ObjectBlend(LTObject* pObj)
{
    if (pObj->m_Flags2 & FLAG2_ADDITIVE)
    {
        rd_BlendFunc(RD_ONE, RD_ONE);
        rd_FogColor(0, 0, 0);
    }
    else if (pObj->m_Flags2 & FLAG2_MULTIPLY)
    {
        rd_BlendFunc(RD_ZERO, RD_SRC_COLOR);
        rd_FogColor(0, 0, 0);
    }
    else
        rd_BlendFunc(RD_SRC_ALPHA, RD_ONE_MINUS_SRC_ALPHA);
}

static SharedTexture* mr_SpriteFrame(LTObject* pObj)
{
    // SpriteTracker at +0x1a8: sprite, current animation, current frame
    // (a SharedTexture** into the animation's frames).
    const uint8_t* p = (const uint8_t*)pObj;
    if (!*(void* const*)(p + 0x1ac))
        return NULL;
    SharedTexture** ppFrame = *(SharedTexture** const*)(p + 0x1b0);
    return ppFrame ? *ppFrame : NULL;
}

#ifdef NOLF_NATIVE
// M-P5-54: blood that snow has drunk (p5_blood.cpp): its picture is made here. It is
// blended so that as much of the snow's own light comes through as there is no blood:
// the colour is multiplied with its alpha, and the object's colour says how deep it is.
static uint32_t g_nSoakTex;
void mr_ForgetSoak(void) { g_nSoakTex = 0; }

static bool mr_IsSoak(const LTObject* pObj) { return pObj->m_Scale.z == VRGUN_SOAK && (pObj->m_Flags2 & FLAG2_MULTIPLY); }

static float soak_Hash(int x, int y)
{
    uint32_t n = (uint32_t)(x * 374761393 + y * 668265263 + 1274126177);
    n = (n ^ (n >> 13)) * 1274126177u;
    return ((n ^ (n >> 16)) & 0xffff) / 65535.0f;
}
static float soak_Noise(float x, float y)
{
    int   i = (int)floorf(x), j = (int)floorf(y);
    float u = x - i, v = y - j;
    u = u * u * (3 - 2 * u); v = v * v * (3 - 2 * v);
    return (soak_Hash(i, j) * (1 - u) + soak_Hash(i + 1, j) * u) * (1 - v) + (soak_Hash(i, j + 1) * (1 - u) + soak_Hash(i + 1, j + 1) * u) * v;
}
static float soak_Step(float a, float b, float x) { x = (x - a) / (b - a); x = x < 0 ? 0 : x > 1 ? 1 : x; return x * x * (3 - 2 * x); }

static uint32_t mr_SoakTexture(void)
{
    if (g_nSoakTex)
        return g_nSoakTex;
    const int N = 256;
    uint8_t* p = (uint8_t*)malloc(N * N * 4);
    if (!p)
        return 0;
    for (int y = 0; y < N; y++)
        for (int x = 0; x < N; x++)
        {
            // crimson in the middle, paler outward, and pink where it ends in the grains
            const float u = (x + 0.5f) * 2 / N - 1, v = (y + 0.5f) * 2 / N - 1, r = sqrtf(u * u + v * v);
            const float n1 = soak_Noise(u * 2.7f + 11, v * 2.7f + 5), n2 = soak_Noise(u * 8 + 23, v * 8 + 31), n3 = soak_Noise(u * 46 + 60, v * 46 + 60);
            const float e = r + (n1 - 0.5f) * 0.50f + (n2 - 0.5f) * 0.22f + (n3 - 0.5f) * 0.10f;
            const float fIn = 1 - soak_Step(0.05f, 0.62f, e);
            float a = (0.62f * (1 - soak_Step(0.30f, 0.84f, e)) + 0.36f * fIn) * (0.90f + 0.20f * n3) * (1 - soak_Step(0.84f, 0.98f, r));
            a = a < 0 ? 0 : a > 1 ? 1 : a;
            const float c[3] = { 0.94f - 0.34f * fIn, 0.26f - 0.24f * fIn, 0.27f - 0.24f * fIn };
            for (int i = 0; i < 3; i++)
                p[(y * N + x) * 4 + i] = (uint8_t)(c[i] * a * 255 + 0.5f);
            p[(y * N + x) * 4 + 3] = (uint8_t)(a * 255 + 0.5f);
        }
    g_nSoakTex = rd_GenTexture();
    rd_BindTexture(g_nSoakTex);
    rd_TexWrap(false, false);
    int n = 0;
    for (int w = N; ; w /= 2, n++)
    {
        rd_TexImage(n, RD_FMT_RGBA8, w, w, RD_PIX_RGBA, p);
        if (w <= 8)
            break;
        for (int y = 0; y < w / 2; y++)
            for (int x = 0; x < w / 2; x++)
                for (int i = 0; i < 4; i++)
                    p[(y * (w / 2) + x) * 4 + i] = (uint8_t)((p[(y * 2 * w + x * 2) * 4 + i] + p[(y * 2 * w + x * 2 + 1) * 4 + i] +
                                                              p[((y * 2 + 1) * w + x * 2) * 4 + i] + p[((y * 2 + 1) * w + x * 2 + 1) * 4 + i] + 2) / 4);
    }
    rd_TexMaxLevel(n);
    rd_TexFilter(RD_LINEAR_MIPMAP_LINEAR, RD_LINEAR);
    free(p);
    return g_nSoakTex;
}
#endif

// M-P5-51: the picture of one that only darkens what is behind it (blood on a
// wall), NULL for any other. In which order such are drawn makes no difference.
const void* mr_StainPicture(LTObject* pObj)
{
    if (pObj->m_ObjectType != OT_SPRITE || !(pObj->m_Flags & FLAG_ROTATEABLESPRITE) || (pObj->m_Flags & FLAG_REALLYCLOSE) ||
        !(pObj->m_Flags2 & FLAG2_MULTIPLY) || (pObj->m_Flags2 & FLAG2_ADDITIVE))
        return NULL;
#ifdef NOLF_NATIVE
    if (mr_IsSoak(pObj))
        return &g_nSoakTex;
#endif
    return mr_SpriteFrame(pObj);
}

// Draw one sprite with the camera currently loaded (the main camera, or the
// sky's): pCam gives its position and axes.
static void mr_DrawSpriteWith(LTObject* pObj, const MRCamera* pCam)
{
    SharedTexture* pFrame = mr_SpriteFrame(pObj);
    if (!pFrame)
        return;
    mr_TextureId(pFrame);
    MRTexture* pTex = (MRTexture*)pFrame->m_pRenderData;
    if (!pTex)
        return;

    rd_PushAttrib(RD_ATTR_COLOR | RD_ATTR_FOG | RD_ATTR_ENABLE | RD_ATTR_TEXTURE);
    rd_Enable(RD_BLEND);
    mr_ObjectBlend(pObj);
    mr_ObjectFog(pObj, true);
    rd_Enable(RD_TEXTURE_2D);
#ifdef NOLF_NATIVE
    const bool bSoak = mr_IsSoak(pObj);
    if (bSoak)
    {
        rd_BindTexture(mr_SoakTexture());
        rd_BlendFunc(RD_DST_COLOR, RD_ONE_MINUS_SRC_ALPHA);
    }
    else
#endif
    rd_BindTexture(pTex->m_Id);
    rd_TexEnv(RD_ENV_MODULATE);
    mr_ForgetBindings();

    uint8_t rgba[4];
    mr_SpriteColor(pObj, rgba);
#ifdef NOLF_NATIVE
    if (bSoak)
        rgba[3] = rgba[0];
#endif
    rd_Color4ub(rgba[0], rgba[1], rgba[2], rgba[3]);

    // Two texels in from every edge (r_DrawSprite 0x15d9c0).
    float W = (float)pTex->m_nBaseWidth, H = (float)pTex->m_nBaseHeight;
    float u0 = W > 4 ? 2.0f / W : 0.0f, u1 = W > 4 ? (W - 2.0f) / W : 1.0f;
    float v0 = H > 4 ? 2.0f / H : 0.0f, v1 = H > 4 ? (H - 2.0f) / H : 1.0f;

    if (pObj->m_Flags & FLAG_ROTATEABLESPRITE)
    {
        // In the object's orientation and scale: corners (+-W, +-H, 0).
#ifdef NOLF_NATIVE
        if (mr_InHand(pObj))
        {
            W *= g_VRGun.fFlash;
            H *= g_VRGun.fFlash;
        }
#endif
        float R[3][3];
        mr_RotationMatrix(pObj->m_Rotation, R);
        LTMatrix M;
        for (int r = 0; r < 3; r++)
        {
            M.m[r][0] = R[r][0] * pObj->m_Scale.x;
            M.m[r][1] = R[r][1] * pObj->m_Scale.y;
            M.m[r][2] = R[r][2] * pObj->m_Scale.z;
        }
        M.m[0][3] = pObj->m_Pos.x;
        M.m[1][3] = pObj->m_Pos.y;
        M.m[2][3] = pObj->m_Pos.z;
        M.m[3][0] = M.m[3][1] = M.m[3][2] = 0.0f;
        M.m[3][3] = 1.0f;
        if (!(pObj->m_Flags & FLAG_REALLYCLOSE))
        {
            // M-P5-51: the corners where they are in the world, not a matrix for each:
            // so all with the same picture are one draw
            const float aAt[4][4] = { { -W, H, u0, v0 }, { W, H, u1, v0 }, { W, -H, u1, v1 }, { -W, -H, u0, v1 } };
            rd_Begin(RD_QUADS);
            for (int k = 0; k < 4; k++)
            {
                float x = aAt[k][0], y = aAt[k][1];
                rd_TexCoord2f(aAt[k][2], aAt[k][3]);
#ifdef NOLF_NATIVE
                if (bSoak)
                {
                    // (a little nearer to the eye: snow is not flat, and it is in the bumps too)
                    float q[3], d[3], l = 0;
                    for (int i = 0; i < 3; i++)
                        q[i] = M.m[i][0] * x + M.m[i][1] * y + M.m[i][3];
                    d[0] = pCam->m_Pos.x - q[0]; d[1] = pCam->m_Pos.y - q[1]; d[2] = pCam->m_Pos.z - q[2];
                    l = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
                    const float f = l > 40.0f ? 4.0f / l : 0.1f;
                    rd_Vertex3f(q[0] + d[0] * f, q[1] + d[1] * f, q[2] + d[2] * f);
                    continue;
                }
#endif
                rd_Vertex3f(M.m[0][0] * x + M.m[0][1] * y + M.m[0][3], M.m[1][0] * x + M.m[1][1] * y + M.m[1][3],
                            M.m[2][0] * x + M.m[2][1] * y + M.m[2][3]);
            }
            rd_End();
        }
        else
        {
        rd_PushMatrix();
        mr_LoadClose(pObj);
        mr_MultMatrix(M);
        rd_Begin(RD_QUADS);
        rd_TexCoord2f(u0, v0); rd_Vertex3f(-W, H, 0);
        rd_TexCoord2f(u1, v0); rd_Vertex3f(W, H, 0);
        rd_TexCoord2f(u1, v1); rd_Vertex3f(W, -H, 0);
        rd_TexCoord2f(u0, v1); rd_Vertex3f(-W, -H, 0);
        rd_End();
        rd_PopMatrix();
        }
    }
    else
    {
        // A billboard in camera space. A really-close object's position is
        // in camera space already.
        LTVector c;
        if (pObj->m_Flags & FLAG_REALLYCLOSE)
        {
            c = pObj->m_Pos;
            if (mr_InHand(pObj))
            {
                mr_HandPoint(&c);
                W *= mr_HandSize();
                H *= mr_HandSize();
            }
        }
        else
        {
            LTVector d = { pObj->m_Pos.x - pCam->m_Pos.x, pObj->m_Pos.y - pCam->m_Pos.y,
                           pObj->m_Pos.z - pCam->m_Pos.z };
            const float (*R)[3] = pCam->m_R;
            c.x = (R[0][0] * d.x + R[1][0] * d.y + R[2][0] * d.z) * pCam->m_fScale;
            c.y = (R[0][1] * d.x + R[1][1] * d.y + R[2][1] * d.z) * pCam->m_fScale;
            c.z = (R[0][2] * d.x + R[1][2] * d.y + R[2][2] * d.z) * pCam->m_fScale;
        }
        float fMinZ = (pObj->m_Flags & FLAG_REALLYCLOSE) ? 0.01f : 7.0f;
        if (c.z > fMinZ)
        {
            float hw = W * pObj->m_Scale.x, hh = H * pObj->m_Scale.y;
            if (pObj->m_Flags & FLAG_GLOWSPRITE)
            {
                float k = (c.z - 10.0f) / 490.0f;
                k = k < 0.0f ? 0.0f : k > 1.0f ? 1.0f : k;
                float s = 0.1f + 1.9f * k;
                hw *= s;
                hh *= s;
            }
            // Sprite bias: drawn 20 units nearer (never nearer than 7), the
            // same size on screen -- the quad scaled towards the eye.
            float k = 1.0f;
            if (pObj->m_Flags & FLAG_SPRITEBIAS)
            {
                float z = c.z - 20.0f;
                if (z < 7.0f)
                    z = 7.0f < c.z ? 7.0f : c.z;
                k = z / c.z;
            }
            rd_PushMatrix();
            rd_LoadIdentity();
            rd_Begin(RD_QUADS);
            rd_TexCoord2f(u0, v0); rd_Vertex3f((c.x - hw) * k, (c.y + hh) * k, c.z * k);
            rd_TexCoord2f(u1, v0); rd_Vertex3f((c.x + hw) * k, (c.y + hh) * k, c.z * k);
            rd_TexCoord2f(u1, v1); rd_Vertex3f((c.x + hw) * k, (c.y - hh) * k, c.z * k);
            rd_TexCoord2f(u0, v1); rd_Vertex3f((c.x - hw) * k, (c.y - hh) * k, c.z * k);
            rd_End();
            rd_PopMatrix();
        }
    }
    mr_ObjectFog(pObj, false);
    rd_PopAttrib();
}

void mr_DrawSprite(LTObject* pObj)
{
    bool bClose = (pObj->m_Flags & FLAG_REALLYCLOSE) != 0;
    if (bClose)
        mr_BeginReallyClose(pObj);
#ifdef NOLF_NATIVE
    // M-P8-02: a light on the weapon is large in the hand, and what it is not
    // seen on it would cut out of the weapon, which is drawn after it
    bool bHand = bClose && mr_InHand(pObj);
    if (bHand)
    {
        rd_PushAttrib(RD_ATTR_DEPTH);
        rd_DepthMask(false);
    }
    mr_DrawSpriteWith(pObj, &g_Frame.m_Cam);
    if (bHand)
        rd_PopAttrib();
#else
    mr_DrawSpriteWith(pObj, &g_Frame.m_Cam);
#endif
    if (bClose)
        mr_EndReallyClose();
}

// r_DrawNoZSprites: over everything, depth ignored.
void mr_DrawNoZSprite(LTObject* pObj)
{
    rd_PushAttrib(RD_ATTR_DEPTH);
    rd_Disable(RD_DEPTH_TEST);
    rd_DepthMask(false);
    mr_DrawSprite(pObj);
    rd_PopAttrib();
}

void mr_DrawSkySprite(LTObject* pObj)
{
    mr_DrawSpriteWith(pObj, &g_Frame.m_SkyCam);
}
