// mr_figure.h -- M-P6-20 (MODERN.md): the figure of this project's own (part of
// mr_models.cpp; ../figure.h says how he is told from the agent he is to the
// game). He is given the shape of an engine model's piece, so that all that is
// done with a body is done with his: skin, light, what comes off it. Two things
// are his alone: his lines glow, and jacket and hair swing on joints that the
// game's skeleton does not have.

#ifdef NOLF_NATIVE
#include "../figure.h"

#define FIG_NODES 25                    // the agents' skeleton
#define FIG_SOFT  16
#define FIG_LODS  4

struct FigJoint { int nUp, nKind; float aAt[3], aTip[3]; };         // nUp: the joint it hangs on (from FIG_NODES on: another of these); 1: hair
struct FigSwing { LTVector p, v, r; };
struct FigSways { LTObject* pInst; uint32_t nClock; FigSwing a[FIG_SOFT]; };

struct Figure
{
    int       nState;                   // 0: not looked for, 1: here, -1: there is none
    int       nSoft;
    FigJoint  aSoft[FIG_SOFT];
    int       aRoot[FIG_SOFT];          // of the skeleton's joints
    float     aInv[FIG_NODES][3][4];
    PieceLOD  aLOD[FIG_LODS];
    MRTexture Skin, Glow;
    FigSways  aSways[32];
};
static Figure g_Fig;

static bool fig_Texture(MRTexture* pTex, unsigned* pAt)
{
    uint32_t h[3];                      // width, levels, bytes: DXT1
    plat_FigureRead(h, *pAt, sizeof(h));
    if (h[0] > 4096 || h[1] > 13 || h[2] > (16u << 20))
        return false;
    uint8_t* p = (uint8_t*)malloc(h[2]);
    if (!p)
        return false;
    plat_FigureRead(p, *pAt + sizeof(h), h[2]);
    *pAt += sizeof(h) + h[2];
    mr_TextureFromDXT(pTex, h[0], h[1], p, BPP_S3TC_DXT1);
    free(p);
    return true;
}

static bool fig_Load(void)
{
    Figure& F = g_Fig;
    F.nState = -1;
    const unsigned nAll = plat_FigureRead(NULL, 0, 0);
    uint32_t h[4];
    if (nAll < sizeof(h))
        return false;
    plat_FigureRead(h, 0, sizeof(h));
    if (h[0] != 0x4749464e || h[1] != 1 || h[2] > FIG_SOFT || h[3] != FIG_LODS)
        return false;
    unsigned at = sizeof(h);
    F.nSoft = h[2];
    plat_FigureRead(F.aSoft, at, F.nSoft * sizeof(FigJoint));
    at += F.nSoft * sizeof(FigJoint);
    plat_FigureRead(F.aInv, at, sizeof(F.aInv));
    at += sizeof(F.aInv);
    for (int i = 0; i < F.nSoft; i++)
    {
        int n = F.aSoft[i].nUp;
        if (n < 0 || n >= FIG_NODES + i)    // (those before it are done)
            return false;
        F.aRoot[i] = n < FIG_NODES ? n : F.aRoot[n - FIG_NODES];
    }
    struct FileVert { float p[3], n[3], uv[2]; uint8_t aNode[4]; float w[4]; };
    static_assert(sizeof(FileVert) == 52, "FileVert");
    for (int l = 0; l < FIG_LODS; l++)
    {
        uint32_t c[2];
        plat_FigureRead(c, at, sizeof(c));
        at += sizeof(c);
        if (at + c[0] * sizeof(FileVert) + c[1] * 2 > nAll || c[0] > 12000)
            return false;
        FileVert* pV = (FileVert*)malloc(c[0] * sizeof(FileVert));
        uint16_t* pI = (uint16_t*)malloc(c[1] * 2);
        ModelVert* pTo = (ModelVert*)calloc(c[0], sizeof(ModelVert));
        NewVertexWeight* pW = (NewVertexWeight*)calloc(c[0] * 4, sizeof(NewVertexWeight));
        ModelTri* pT = (ModelTri*)calloc(c[1] / 3, sizeof(ModelTri));
        if (!pV || !pI || !pTo || !pW || !pT)
            return false;
        plat_FigureRead(pV, at, c[0] * sizeof(FileVert));
        at += c[0] * sizeof(FileVert);
        plat_FigureRead(pI, at, c[1] * 2);
        at = (at + c[1] * 2 + 3) & ~3u;
        for (uint32_t v = 0; v < c[0]; v++)
        {
            const FileVert& f = pV[v];
            ModelVert& m = pTo[v];
            m.m_Weights = &pW[v * 4];
            m.m_Vec.x = f.p[0]; m.m_Vec.y = f.p[1]; m.m_Vec.z = f.p[2];
            m.m_Normal.x = f.n[0]; m.m_Normal.y = f.n[1]; m.m_Normal.z = f.n[2];
            for (int k = 0; k < 4 && f.w[k] > 0.0f; k++)
            {
                int n = f.aNode[k];
                if (n >= FIG_NODES + F.nSoft)
                    return false;
                const float (*I)[4] = F.aInv[n < FIG_NODES ? n : F.aRoot[n - FIG_NODES]];
                NewVertexWeight& w = m.m_Weights[m.m_nWeights++];
                w.m_iNode = n;
                for (int r = 0; r < 3; r++)
                    w.m_Vec[r] = (I[r][0] * f.p[0] + I[r][1] * f.p[1] + I[r][2] * f.p[2] + I[r][3]) * f.w[k];
                w.m_Vec[3] = f.w[k];
            }
        }
        for (uint32_t t = 0; t < c[1] / 3; t++)
            for (int k = 0; k < 3; k++)
            {
                uint16_t n = pI[t * 3 + k];
                if (n >= c[0])
                    return false;
                pT[t].m_Indices[k] = n;
                pT[t].m_UV[k][0] = pV[n].uv[0];
                pT[t].m_UV[k][1] = pV[n].uv[1];
            }
        F.aLOD[l].m_Verts = pTo;
        F.aLOD[l].m_nVerts = c[0];
        F.aLOD[l].m_Tris = pT;
        F.aLOD[l].m_nTris = c[1] / 3;
        free(pV);
        free(pI);
    }
    if (!fig_Texture(&F.Skin, &at) || !fig_Texture(&F.Glow, &at))
        return false;
    F.nState = 1;
    return true;
}

// The device is gone, and what was on it.
void mr_ForgetFigure(void)
{
    if (g_Fig.nState != 1)
        return;
    for (int l = 0; l < FIG_LODS; l++)
    {
        free(g_Fig.aLOD[l].m_Verts[0].m_Weights);
        free(g_Fig.aLOD[l].m_Verts);
        free(g_Fig.aLOD[l].m_Tris);
    }
    memset(&g_Fig, 0, sizeof(g_Fig));
}

// Whether this body is his: by its skin's name.
static bool fig_Is(LTObject* pInst, uint32_t nNodes)
{
    if (nNodes != FIG_NODES || g_Fig.nState < 0)
        return false;
    const SharedTexture* pSkin = rd<const SharedTexture*>(pInst, 0x1b8);
    if (!pSkin || !pSkin->m_pFile)
        return false;
    const char* pName = rd<const char*>(pSkin->m_pFile, 0x1c);       // (the client's record of the file)
    if (!pName)
        return false;
    const char* pWant = FIGURE_SKIN;
    for (; *pWant; pWant++, pName++)
        if ((*pName >= 'A' && *pName <= 'Z' ? *pName + 32 : *pName) != *pWant)
            return false;
    return !*pName && (g_Fig.nState == 1 || fig_Load());
}

static inline LTVector fig_V(float x, float y, float z) { LTVector v; v.x = x; v.y = y; v.z = z; return v; }
static inline LTVector fig_Sub(const LTVector& a, const LTVector& b) { return fig_V(a.x - b.x, a.y - b.y, a.z - b.z); }

// Where jacket and hair are, after the skeleton's joints in pNodes.
static void fig_Swing(LTObject* pInst, LTMatrix* pNodes)
{
    Figure& F = g_Fig;
    const uint32_t nNow = plat_FigureClock();
    FigSways* S = NULL;
    for (int i = 0; i < 32 && !S; i++)
        if (F.aSways[i].pInst == pInst)
            S = &F.aSways[i];
    bool bNew = !S;
    if (!S)
    {
        S = &F.aSways[0];
        for (int i = 1; i < 32; i++)
            if (nNow - F.aSways[i].nClock > nNow - S->nClock)
                S = &F.aSways[i];
        S->pInst = pInst;
        S->nClock = nNow;
    }
    const uint32_t nMs = nNow - S->nClock;
    S->nClock = nNow;
    if (nMs > 500)
        bNew = true;
    LTMatrix aTurn[FIG_SOFT];           // what it has turned, in the world
    for (int i = 0; i < F.nSoft; i++)
    {
        const FigJoint& J = F.aSoft[i];
        const int nRoot = F.aRoot[i];
        const LTMatrix& M = pNodes[nRoot];
        const float (*I)[4] = F.aInv[nRoot];
        LTVector a[2];
        for (int e = 0; e < 2; e++)
        {
            const float* b = e ? J.aTip : J.aAt;
            LTVector q = fig_V(I[0][0] * b[0] + I[0][1] * b[1] + I[0][2] * b[2] + I[0][3], I[1][0] * b[0] + I[1][1] * b[1] + I[1][2] * b[2] + I[1][3],
                               I[2][0] * b[0] + I[2][1] * b[1] + I[2][2] * b[2] + I[2][3]);
            a[e] = mat_Apply(M, q);
            if (J.nUp >= FIG_NODES)
                a[e] = mat_Apply(aTurn[J.nUp - FIG_NODES], a[e]);
        }
        FigSwing& s = S->a[i];
        LTVector d = fig_Sub(a[1], s.r);
        if (bNew || d.x * d.x + d.y * d.y + d.z * d.z > 60.0f * 60.0f)
        {
            s.p = s.r = a[1];
            s.v = fig_V(0, 0, 0);
        }
        else if (nMs)
        {
            // a spring to where it would be, that is slowed against the body more than against the air
            const float k = J.nKind ? 260.0f : 130.0f, c = J.nKind ? 12.0f : 9.0f, fAir = 0.03f;
            const float fAll = nMs * 0.001f, f = 1.0f / fAll;
            const LTVector u = fig_V(d.x * f, d.y * f, d.z * f);
            const int nSteps = 1 + nMs / 9;
            const float h = fAll / nSteps;
            for (int n = 1; n <= nSteps; n++)
            {
                const float t = (float)n / nSteps;
                const LTVector to = fig_V(s.r.x + d.x * t, s.r.y + d.y * t, s.r.z + d.z * t);
                s.v.x += (k * (to.x - s.p.x) + c * (u.x * (1.0f - fAir) - s.v.x)) * h;
                s.v.y += (k * (to.y - s.p.y) + c * (u.y * (1.0f - fAir) - s.v.y)) * h;
                s.v.z += (k * (to.z - s.p.z) + c * (u.z * (1.0f - fAir) - s.v.z)) * h;
                s.p.x += s.v.x * h; s.p.y += s.v.y * h; s.p.z += s.v.z * h;
            }
            s.r = a[1];
        }
        // turned about its joint, no farther than it may
        LTVector x = fig_Sub(a[1], a[0]), y = fig_Sub(s.p, a[0]);
        float lx = sqrtf(x.x * x.x + x.y * x.y + x.z * x.z), ly = sqrtf(y.x * y.x + y.y * y.y + y.z * y.z);
        LTMatrix R;
        memset(&R, 0, sizeof(R));
        R.m[0][0] = R.m[1][1] = R.m[2][2] = R.m[3][3] = 1.0f;
        if (lx > 0.001f && ly > 0.001f)
        {
            LTVector n = fig_V((x.y * y.z - x.z * y.y) / (lx * ly), (x.z * y.x - x.x * y.z) / (lx * ly), (x.x * y.y - x.y * y.x) / (lx * ly));
            float sn = sqrtf(n.x * n.x + n.y * n.y + n.z * n.z), cs = (x.x * y.x + x.y * y.y + x.z * y.z) / (lx * ly);
            float g = atan2f(sn, cs);
            const float fMost = J.nKind ? 0.122f : 0.175f;
            if (sn > 1e-5f)
            {
                n.x /= sn; n.y /= sn; n.z /= sn;
                if (g > fMost)
                {
                    g = fMost;
                    // (it stops there, and does not pull on)
                    s.v.x = s.v.x * 0.5f + d.x * 0.5f / (nMs ? nMs * 0.001f : 1.0f);
                    s.v.y = s.v.y * 0.5f + d.y * 0.5f / (nMs ? nMs * 0.001f : 1.0f);
                    s.v.z = s.v.z * 0.5f + d.z * 0.5f / (nMs ? nMs * 0.001f : 1.0f);
                }
                const float C = cosf(g), Q = sinf(g), T = 1.0f - C;
                R.m[0][0] = C + n.x * n.x * T;       R.m[0][1] = n.x * n.y * T - n.z * Q; R.m[0][2] = n.x * n.z * T + n.y * Q;
                R.m[1][0] = n.x * n.y * T + n.z * Q; R.m[1][1] = C + n.y * n.y * T;       R.m[1][2] = n.y * n.z * T - n.x * Q;
                R.m[2][0] = n.x * n.z * T - n.y * Q; R.m[2][1] = n.y * n.z * T + n.x * Q; R.m[2][2] = C + n.z * n.z * T;
                const LTVector e = mat_Apply(R, a[0]);
                R.m[0][3] = a[0].x - e.x; R.m[1][3] = a[0].y - e.y; R.m[2][3] = a[0].z - e.z;
                if (g >= fMost)
                    s.p = mat_Apply(R, a[1]);
            }
        }
        if (J.nUp >= FIG_NODES)
            mat_Mul(&aTurn[i], R, aTurn[J.nUp - FIG_NODES]);
        else
            aTurn[i] = R;
        mat_Mul(&pNodes[FIG_NODES + i], aTurn[i], M);
    }
}

static const PieceLOD* fig_LOD(float fFar)
{
    // a crowd of him is drawn as if it were farther away
    int nMany = 0;
    const uint32_t nNow = plat_FigureClock();
    for (int i = 0; i < 32; i++)
        nMany += g_Fig.aSways[i].pInst && nNow - g_Fig.aSways[i].nClock < 100;
    if (nMany > 3)
        fFar *= nMany > 8 ? 3.0f : 1.7f;
    return &g_Fig.aLOD[fFar < 220.0f ? 0 : fFar < 550.0f ? 1 : fFar < 1300.0f ? 2 : 3];
}

static void fig_Draw(const PieceLOD* pLOD, const float* pVerts, uint8_t nColor)
{
    rd_Begin(RD_TRIANGLES);
    for (uint32_t t = 0; t < pLOD->m_nTris; t++)
        for (int k = 0; k < 3; k++)
        {
            const ModelTri& tri = pLOD->m_Tris[t];
            rd_Color4ub(nColor, nColor, nColor, nColor);
            rd_TexCoord2f(tri.m_UV[k][0], tri.m_UV[k][1]);
            rd_Vertex3fv(&pVerts[tri.m_Indices[k] * 3]);
        }
    rd_End();
}

// One that is seen through (the camera is close behind him): only the outside
// of him, not what he wears under it.
static void fig_Depth(const PieceLOD* pLOD, const float* pVerts)
{
    rd_PushAttrib(RD_ATTR_COLOR | RD_ATTR_DEPTH);
    rd_ColorMask(false);
    rd_DepthMask(true);
    fig_Draw(pLOD, pVerts, 255);
    rd_PopAttrib();
}

// His lines, on top of him, by their own light.
static void fig_Glow(const PieceLOD* pLOD, const float* pVerts, uint8_t nAlpha)
{
    rd_PushAttrib(RD_ATTR_COLOR | RD_ATTR_DEPTH | RD_ATTR_FOG);
    rd_Enable(RD_BLEND);
    rd_BlendFunc(RD_ONE, RD_ONE);
    rd_DepthMask(false);
    rd_FogColor(0.0f, 0.0f, 0.0f);      // (it fades into it, and adds none)
    mr_SetBaseTexture(&g_Fig.Glow);
    fig_Draw(pLOD, pVerts, nAlpha);
    rd_PopAttrib();
}
#endif
