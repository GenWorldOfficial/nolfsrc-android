// mr_gibs.h -- M-P5-33 (MODERN.md): models that have come apart (part of
// mr_models.cpp).  The game (gibs.h) says at which nodes, and where pieces
// are missing.  A triangle that joined what is now two parts closes both of
// them instead, each by what it has of it and the joint; a missing piece is
// a hollow in finer triangles.  Both are bare flesh, without the skin.

#ifdef NOLF_SDL
#include "../gibs.h"

static int g_nGibVerts;
static RDVert g_aGib[12000];            // M-P5-51: handed over at once
static RDVert g_aGibSkin[1536];         // (whole triangles)
static int    g_nGibSkin;

static void gib_SkinOut(void)
{
    if (g_nGibSkin)
        rd_Polys(g_aGibSkin, NULL, g_nGibSkin / 3);
    g_nGibSkin = 0;
}
static inline void gib_SkinVert(const LTVector& p, uint8_t r, uint8_t g, uint8_t b, uint8_t a, float u, float v)
{
    if (g_nGibSkin == 1536)
        gib_SkinOut();
    RDVert& o = g_aGibSkin[g_nGibSkin++];
    o.p[0] = p.x; o.p[1] = p.y; o.p[2] = p.z;
    o.c[0] = r; o.c[1] = g; o.c[2] = b; o.c[3] = a;
    o.uv[0] = u; o.uv[1] = v;
}

struct GibModel
{
    Gibs      g;
    uint8_t   m_Part[256], m_Region[256];       // per node: which part it is of, what it may be bitten with
    int       m_aUp[10];                        // the part each came from
    int       m_aDepth[10];
    LTVector  m_aJoint[10][2];                  // where it was: the body's end, its own
    LTVector  m_aRing[10][2];                   // the middle of what is around the hole
    float     m_aRingN[10][2], m_aRingL[10][2];
    LTVector  m_aBite[10], m_aBiteDir[10];
    float     m_aBiteR[10];
    LTVector  m_aBiteAxis[10][3];               // the node's, so that a wound turns with him
    uint8_t   m_nAlpha;
    float     m_fFine;                          // how much coarser, being further away
};
static GibModel g_Gib;

static inline LTVector gv(float x, float y, float z) { LTVector v; v.x = x; v.y = y; v.z = z; return v; }
static inline LTVector gadd(const LTVector& a, const LTVector& b) { return gv(a.x + b.x, a.y + b.y, a.z + b.z); }
static inline LTVector gsub(const LTVector& a, const LTVector& b) { return gv(a.x - b.x, a.y - b.y, a.z - b.z); }
static inline LTVector gmul(const LTVector& a, float f) { return gv(a.x * f, a.y * f, a.z * f); }
static inline float gdot(const LTVector& a, const LTVector& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline LTVector gunit(const LTVector& a) { float f = sqrtf(gdot(a, a)); return f > 0.0001f ? gmul(a, 1.0f / f) : gv(0, 1, 0); }

// The same for the same place on the model every frame, 0..1.
static inline float gib_Noise(uint32_t n)
{
    n = (n ^ 61) ^ (n >> 16); n *= 9; n ^= n >> 4; n *= 0x27d4eb2d; n ^= n >> 15;
    return (n & 0xffff) / 65535.0f;
}

static void gib_Walk(const ModelNode* pNode, int nPart, int nRegion, int nDepth)
{
    if (!pNode || nDepth > 64 || pNode->m_iNode >= 256)
        return;
    int n = pNode->m_iNode;
    for (int i = 0; i < g_Gib.g.nCuts; i++)
        if (g_Gib.g.aCuts[i].nNode == n)
        {
            g_Gib.m_aUp[i + 1] = nPart;
            g_Gib.m_aDepth[i + 1] = g_Gib.m_aDepth[nPart] + 1;
            nPart = i + 1;
        }
    for (int i = 0; i < g_Gib.g.nRoots; i++)
        if (g_Gib.g.aRoots[i] == n)
            nRegion = i + 1;
    g_Gib.m_Part[n] = (uint8_t)nPart;
    g_Gib.m_Region[n] = (uint8_t)nRegion;
    for (uint32_t c = 0; c < pNode->m_nChildren; c++)
        gib_Walk(pNode->m_pChildren[c], nPart, nRegion, nDepth + 1);
}

static bool gib_Get(LTObject* pInst, uint32_t nNodes)
{
    if (nNodes > 256 || !plat_GibsOf((unsigned)(uintptr_t)pInst, &g_Gib.g))
        return false;
    if (g_Gib.g.nCuts > 9) g_Gib.g.nCuts = 9;
    if (g_Gib.g.nBites > 10) g_Gib.g.nBites = 10;
    return true;
}

// pPre: where each node would be had it not come off.
static void gib_Begin(const ModelView& model, const LTMatrix* pNodes, const LTVector* pPre, uint32_t nNodes, uint8_t nAlpha, float fFar)
{
    GibModel& G = g_Gib;
    memset(G.m_Part, 0, sizeof(G.m_Part));
    memset(G.m_Region, 0, sizeof(G.m_Region));
    memset(G.m_aRing, 0, sizeof(G.m_aRing));
    memset(G.m_aRingN, 0, sizeof(G.m_aRingN));
    memset(G.m_aRingL, 0, sizeof(G.m_aRingL));
    memset(G.m_aUp, 0, sizeof(G.m_aUp));
    memset(G.m_aDepth, 0, sizeof(G.m_aDepth));
    G.m_nAlpha = nAlpha;
    G.m_fFine = fFar < 130.0f ? 1.0f : fFar < 300.0f ? 1.7f : fFar < 700.0f ? 3.0f : 8.0f;
    g_nGibVerts = 0;
    gib_Walk(model.RootNode(), 0, 0, 0);
    for (int i = 0; i < G.g.nCuts; i++)
    {
        uint32_t n = G.g.aCuts[i].nNode;
        if (n >= nNodes)
            continue;
        G.m_aJoint[i + 1][0] = pPre[n];
        G.m_aJoint[i + 1][1] = gv(pNodes[n].m[0][3], pNodes[n].m[1][3], pNodes[n].m[2][3]);
    }
    for (int i = 0; i < G.g.nBites; i++)
    {
        const GibBite& b = G.g.aBites[i];
        if ((uint32_t)b.nNode >= nNodes)
        {
            G.m_aBiteR[i] = 0.0f;
            continue;
        }
        const LTMatrix& M = pNodes[b.nNode];
        G.m_aBite[i] = mat_Apply(M, gv(b.aAt[0], b.aAt[1], b.aAt[2]));
        LTVector d = gv(M.m[0][0] * b.aDir[0] + M.m[0][1] * b.aDir[1] + M.m[0][2] * b.aDir[2],
                        M.m[1][0] * b.aDir[0] + M.m[1][1] * b.aDir[1] + M.m[1][2] * b.aDir[2],
                        M.m[2][0] * b.aDir[0] + M.m[2][1] * b.aDir[1] + M.m[2][2] * b.aDir[2]);
        G.m_aBiteR[i] = b.fRadius * sqrtf(gdot(d, d));      // (the model's scale is in the matrix)
        G.m_aBiteDir[i] = gunit(d);
        for (int k = 0; k < 3; k++)
            G.m_aBiteAxis[i][k] = gunit(gv(M.m[0][k], M.m[1][k], M.m[2][k]));
    }
}

static inline void gib_Vert(const LTVector& v, float r, float g, float b, float fLight)
{
    uint8_t* c = g_aGib[g_nGibVerts].c;
    float*   p = g_aGib[g_nGibVerts].p;
    r *= fLight; g *= fLight; b *= fLight;
    p[0] = v.x; p[1] = v.y; p[2] = v.z;
    c[0] = (uint8_t)(r > 255 ? 255 : r); c[1] = (uint8_t)(g > 255 ? 255 : g); c[2] = (uint8_t)(b > 255 ? 255 : b);
    c[3] = g_Gib.m_nAlpha;
    g_nGibVerts++;
}
static inline bool gib_Room(int n) { return g_nGibVerts + n <= 12000; }

static inline float gib_Light(const uint8_t* c)
{
    float f = (c[0] + c[1] + c[2]) / (3.0f * 170.0f);
    return f < 0.25f ? 0.25f : f > 1.15f ? 1.15f : f;
}

static inline uint32_t gib_Seed(const ModelVert& v)
{
    return (uint32_t)(int)(v.m_Vec.x * 97.0f) * 73856093u ^ (uint32_t)(int)(v.m_Vec.y * 97.0f) * 19349663u ^ (uint32_t)(int)(v.m_Vec.z * 97.0f) * 83492791u;
}

// One side of the hole: from the edge a-b to the joint c, torn and uneven.
static void gib_Close(const LTVector& a, const LTVector& b, const LTVector& c, float la, float lb, uint32_t nA, uint32_t nB)
{
    const int N = g_Gib.m_fFine < 2.0f ? 4 : g_Gib.m_fFine < 5.0f ? 2 : 1;
    LTVector  aRow[2][5];
    float     aHue[2][5], aLit[2][5];

    if (!gib_Room(6 * N * N))
        return;
    for (int r = 0; r <= N; r++)
    {
        float k = (float)r / N;
        for (int s = 0; s <= N; s++)
        {
            float     t = (float)s / N;
            LTVector& v = aRow[r & 1][s];
            // (what lies on an edge goes by the corner it comes from: the next triangle has it too)
            float     f = s == 0 ? gib_Noise(nA * 31 + r) : s == N ? gib_Noise(nB * 31 + r) : gib_Noise((nA ^ nB * 7) * 31 + r * 7 + s * 131);
            v = gadd(gmul(gadd(a, gmul(gsub(b, a), t)), 1.0f - k), gmul(c, k));
            if (r > 0 && r < N)
                v = gadd(v, gmul(gunit(gsub(c, v)), (f - 0.6f) * 1.8f - k * (1.0f - k) * 2.0f));
            aHue[r & 1][s] = r == N ? 0.2f : f * f * 1.1f;
            aLit[r & 1][s] = la + (lb - la) * t;
        }
        if (!r)
            continue;
        for (int s = 0; s < N; s++)
        {
            static const int q[6][2] = { { 0, 0 }, { 0, 1 }, { 1, 0 }, { 0, 1 }, { 1, 1 }, { 1, 0 } };
            for (int i = 0; i < 6; i++)
            {
                int   m = (r - 1 + q[i][0]) & 1, n = s + q[i][1];
                float h = aHue[m][n];
                gib_Vert(aRow[m][n], 52 + 88 * h, 5 + 22 * h * h, 5 + 18 * h * h, aLit[m][n]);
            }
        }
    }
}

// The bone that shows there.
static void gib_Bone(const LTVector& vAt, const LTVector& vDir, float fLong, float fThick, float fLight)
{
    const int N = 5;
    if (!gib_Room(N * 9))
        return;
    LTVector x = gunit(fabsf(vDir.y) < 0.9f ? gv(vDir.z, 0, -vDir.x) : gv(1, 0, 0));
    LTVector y = gv(vDir.y * x.z - vDir.z * x.y, vDir.z * x.x - vDir.x * x.z, vDir.x * x.y - vDir.y * x.x);
    LTVector e = gadd(vAt, gmul(vDir, fLong)), b = gsub(vAt, gmul(vDir, 1.5f));
    for (int i = 0; i < N; i++)
    {
        LTVector o[2], t[2];
        for (int k = 0; k < 2; k++)
        {
            float a = (i + k) * 6.2831853f / N, f = gib_Noise((i + k) % N + 77);
            o[k] = gmul(gadd(gmul(x, cosf(a)), gmul(y, sinf(a))), fThick);
            t[k] = gadd(gadd(e, o[k]), gmul(vDir, (f - 0.7f) * fLong * 0.7f));       // (it broke)
        }
        LTVector p = gadd(b, o[0]), q = gadd(b, o[1]);
        gib_Vert(p, 150, 60, 50, fLight); gib_Vert(q, 150, 60, 50, fLight); gib_Vert(t[0], 226, 205, 178, fLight);
        gib_Vert(q, 150, 60, 50, fLight); gib_Vert(t[1], 226, 205, 178, fLight); gib_Vert(t[0], 226, 205, 178, fLight);
        gib_Vert(t[0], 205, 160, 135, fLight); gib_Vert(t[1], 205, 160, 135, fLight); gib_Vert(gsub(e, gmul(vDir, fLong * 0.5f)), 110, 20, 16, fLight);
    }
}

static inline LTVector gib_Turn(const LTVector& v, int i)
{
    return gv(gdot(v, g_Gib.m_aBiteAxis[i][0]), gdot(v, g_Gib.m_aBiteAxis[i][1]), gdot(v, g_Gib.m_aBiteAxis[i][2]));
}

// How deep it is hollowed at p, along which bite; pNear: how near an edge, for the blood around it.
static float gib_Deep(const LTVector& p, const bool* pUse, int* pBite, float* pNear)
{
    float fDeep = 0.0f, fNear = 0.0f;
    for (int i = 0; i < g_Gib.g.nBites; i++)
    {
        float R = g_Gib.m_aBiteR[i];
        if (!pUse[i] || R <= 0.0f)
            continue;
        LTVector v = gsub(p, g_Gib.m_aBite[i]);
        float    t = gdot(v, g_Gib.m_aBiteDir[i]);
        if (t > 0.5f || t < -16.0f)
            continue;
        float d2 = gdot(v, v) - t * t, d = d2 > 0.0f ? sqrtf(d2) : 0.0f;
        // (no circle)
        LTVector w = gib_Turn(gsub(v, gmul(g_Gib.m_aBiteDir[i], t)), i);
        float    r = R * (1.0f + 0.13f * sinf(w.x * 2.1f / R * 1.7f + i) + 0.13f * sinf((w.y - w.z) * 3.3f / R + i * 2.0f));
        float    n = d < r ? 1.0f : 1.0f - (d - r) / (R * 1.1f);
        if (n > fNear) fNear = n;
        if (d < r)
        {
            float f = sqrtf(1.0f - d * d / (r * r)) * R * 0.75f;
            if (f > fDeep) { fDeep = f; *pBite = i; }
        }
    }
    *pNear = fNear;
    return fDeep;
}

// How far the triangle is from the line a bite goes along.
static float gib_Beside(const LTVector p[3], const LTVector& vAt, const LTVector& vDir)
{
    LTVector q[3];
    bool     bPlus = false, bMinus = false;
    float    fBest = 1e9f;
    for (int k = 0; k < 3; k++)
    {
        LTVector v = gsub(p[k], vAt);
        q[k] = gsub(v, gmul(vDir, gdot(v, vDir)));
    }
    for (int k = 0; k < 3; k++)
    {
        const LTVector& a = q[k];
        LTVector e = gsub(q[(k + 1) % 3], a), x = gv(a.y * e.z - a.z * e.y, a.z * e.x - a.x * e.z, a.x * e.y - a.y * e.x);
        float    f = gdot(x, vDir), ee = gdot(e, e), t = ee > 0.0f ? -gdot(a, e) / ee : 0.0f;
        bPlus = bPlus || f > 0.0f;
        bMinus = bMinus || f < 0.0f;
        t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
        LTVector n = gadd(a, gmul(e, t));
        f = gdot(n, n);
        if (f < fBest) fBest = f;
    }
    return bPlus && bMinus ? sqrtf(fBest) : 0.0f;
}

struct GibCorner { LTVector p; float r, g, b, u, v; };

// A triangle that may be bitten: in finer ones, the skin where it is left.
static void gib_Bitten(const GibCorner c[3], const bool* pUse, uint8_t nAlpha, float fStep)
{
    float fLong = 0.0f;
    for (int k = 0; k < 3; k++)
    {
        LTVector e = gsub(c[k].p, c[(k + 1) % 3].p);
        float    f = gdot(e, e);
        if (f > fLong) fLong = f;
    }
    int N = (int)(sqrtf(fLong) / fStep) + 1;
    if (N > 14) N = 14;

    struct Fine { GibCorner c; LTVector p; float deep, near_; } aRow[2][16];
    for (int r = 0; r <= N; r++)
    {
        for (int s = 0; s <= r; s++)
        {
            float  a = 1.0f - (float)r / N, k2 = (float)s / N, b = 1.0f - a - k2;
            Fine&  f = aRow[r & 1][s];
            int    nBite = 0;
            f.c.p = gadd(gadd(gmul(c[0].p, a), gmul(c[1].p, b)), gmul(c[2].p, k2));
            f.c.r = c[0].r * a + c[1].r * b + c[2].r * k2;
            f.c.g = c[0].g * a + c[1].g * b + c[2].g * k2;
            f.c.b = c[0].b * a + c[1].b * b + c[2].b * k2;
            f.c.u = c[0].u * a + c[1].u * b + c[2].u * k2;
            f.c.v = c[0].v * a + c[1].v * b + c[2].v * k2;
            f.deep = gib_Deep(f.c.p, pUse, &nBite, &f.near_);
            f.p = f.c.p;
            if (f.deep > 0.0f)
            {
                // (from where it is, not from its number: the next triangle has it too)
                LTVector q = gib_Turn(gsub(f.c.p, g_Gib.m_aBite[nBite]), nBite);
                float    n = 0.5f + 0.5f * sinf(gdot(q, gv(2.9f, 3.7f, 3.1f)) + 2.0f * sinf(gdot(q, gv(-1.7f, 2.3f, 1.9f))));
                f.p = gadd(f.p, gmul(g_Gib.m_aBiteDir[nBite], f.deep * (0.8f + 0.4f * n)));
                f.c.u = n;
            }
        }
        if (!r)
            continue;
        for (int s = 0; s < r; s++)
            for (int h = 0; h < (s < r - 1 ? 2 : 1); h++)
            {
                const Fine* t[3];
                if (h == 0) { t[0] = &aRow[(r - 1) & 1][s]; t[1] = &aRow[r & 1][s]; t[2] = &aRow[r & 1][s + 1]; }
                else        { t[0] = &aRow[(r - 1) & 1][s]; t[1] = &aRow[r & 1][s + 1]; t[2] = &aRow[(r - 1) & 1][s + 1]; }
                if (t[0]->deep > 0.0f || t[1]->deep > 0.0f || t[2]->deep > 0.0f)
                {
                    if (!gib_Room(3))
                        continue;
                    for (int k = 0; k < 3; k++)
                    {
                        float l = (t[k]->c.r + t[k]->c.g + t[k]->c.b) / (3.0f * 170.0f), d = t[k]->deep, n = d > 0.0f ? t[k]->c.u : 0.3f;
                        l = l < 0.25f ? 0.25f : l > 1.15f ? 1.15f : l;
                        // bone at the rim, meat, and dark in the deep
                        if (d > 0.35f && d < 1.1f && n > 0.45f)
                            gib_Vert(t[k]->p, 196, 160, 132, l);
                        else
                            gib_Vert(t[k]->p, 58 + 84 * n - d * 8, 6 + 24 * n * n, 6 + 18 * n * n, l * (1.0f - (d > 4.0f ? 0.4f : d * 0.1f)));
                    }
                    continue;
                }
                for (int k = 0; k < 3; k++)
                {
                    float n = t[k]->near_, w = n > 0.0f ? n * 0.9f : 0.0f;
                    gib_SkinVert(t[k]->p, (uint8_t)(t[k]->c.r * (1.0f - w * 0.35f)), (uint8_t)(t[k]->c.g * (1.0f - w)), (uint8_t)(t[k]->c.b * (1.0f - w)), nAlpha,
                                 t[k]->c.u, t[k]->c.v);
                }
            }
    }
}

static uint8_t* g_pGibOf;               // per vertex: its part, 0x40 on an edge; its region
static uint32_t g_nGibOf;

static bool gib_Reserve(uint32_t n)
{
    if (n <= g_nGibOf)
        return true;
    uint8_t* p = (uint8_t*)realloc(g_pGibOf, n * 2);
    if (!p)
        return false;
    g_pGibOf = p;
    g_nGibOf = n;
    return true;
}

// The vertices: each goes with its own part alone.
static void gib_Skin(const PieceLOD* pLOD, const LTMatrix* pNodes, uint32_t nNodes, float* pOut)
{
    for (uint32_t v = 0; v < pLOD->m_nVerts; v++)
    {
        const ModelVert& mv = pLOD->m_Verts[v];
        float aSum[10] = { 0 }, fMost = -1.0f;
        int   nPart = 0, nRegion = 0;
        for (uint32_t w = 0; w < mv.m_nWeights; w++)
        {
            const NewVertexWeight& nw = mv.m_Weights[w];
            if (nw.m_iNode >= nNodes)
                continue;
            aSum[g_Gib.m_Part[nw.m_iNode]] += nw.m_Vec[3];
            if (nw.m_Vec[3] > fMost)
            {
                fMost = nw.m_Vec[3];
                nRegion = g_Gib.m_Region[nw.m_iNode];
            }
        }
        for (int i = 1; i < 10; i++)
            if (aSum[i] > aSum[nPart])
                nPart = i;
        float px = 0, py = 0, pz = 0, pw = 0;
        for (uint32_t w = 0; w < mv.m_nWeights; w++)
        {
            const NewVertexWeight& nw = mv.m_Weights[w];
            if (nw.m_iNode >= nNodes || g_Gib.m_Part[nw.m_iNode] != nPart)
                continue;
            const LTMatrix& M = pNodes[nw.m_iNode];
            px += M.m[0][0] * nw.m_Vec[0] + M.m[0][1] * nw.m_Vec[1] + M.m[0][2] * nw.m_Vec[2] + M.m[0][3] * nw.m_Vec[3];
            py += M.m[1][0] * nw.m_Vec[0] + M.m[1][1] * nw.m_Vec[1] + M.m[1][2] * nw.m_Vec[2] + M.m[1][3] * nw.m_Vec[3];
            pz += M.m[2][0] * nw.m_Vec[0] + M.m[2][1] * nw.m_Vec[1] + M.m[2][2] * nw.m_Vec[2] + M.m[2][3] * nw.m_Vec[3];
            pw += nw.m_Vec[3];
        }
        float inv = pw != 0.0f ? 1.0f / pw : 1.0f;
        pOut[v * 3 + 0] = px * inv;
        pOut[v * 3 + 1] = py * inv;
        pOut[v * 3 + 2] = pz * inv;
        g_pGibOf[v * 2] = (uint8_t)nPart;
        g_pGibOf[v * 2 + 1] = (uint8_t)nRegion;
    }
}

static inline bool gib_Gone(int nPart) { return nPart && g_Gib.g.aCuts[nPart - 1].bGone; }

// One piece of the model; its texture is set.
static void gib_Piece(const PieceLOD* pLOD, const float* pPos, uint8_t* pCol, uint8_t nAlpha)
{
    uint32_t t;
    int      k;

    for (t = 0; t < pLOD->m_nTris; t++)
    {
        const uint16_t* n = pLOD->m_Tris[t].m_Indices;
        if (n[0] >= pLOD->m_nVerts || n[1] >= pLOD->m_nVerts || n[2] >= pLOD->m_nVerts)
            continue;
        int a = g_pGibOf[n[0] * 2] & 0x3f, b = g_pGibOf[n[1] * 2] & 0x3f, c = g_pGibOf[n[2] * 2] & 0x3f;
        if (a != b || b != c)
            for (k = 0; k < 3; k++)
                g_pGibOf[n[k] * 2] |= 0x40;
    }

    // what is by the hole is soaked
    static float s_aLit[3];
    g_nGibSkin = 0;
    for (t = 0; t < pLOD->m_nTris; t++)
    {
        const ModelTri& tri = pLOD->m_Tris[t];
        const uint16_t* n = tri.m_Indices;
        if (n[0] >= pLOD->m_nVerts || n[1] >= pLOD->m_nVerts || n[2] >= pLOD->m_nVerts)
            continue;
        int      aPart[3];
        LTVector p[3];
        for (k = 0; k < 3; k++)
        {
            aPart[k] = g_pGibOf[n[k] * 2] & 0x3f;
            p[k] = gv(pPos[n[k] * 3], pPos[n[k] * 3 + 1], pPos[n[k] * 3 + 2]);
            s_aLit[k] = gib_Light(&pCol[n[k] * 4]);
        }

        if (aPart[0] != aPart[1] || aPart[1] != aPart[2])
        {
            // two of its corners on one side, one on the other: that side is closed by the two
            for (k = 0; k < 3; k++)
            {
                int a = k, b = (k + 1) % 3, c = (k + 2) % 3, nOther = aPart[c];
                if (aPart[a] != aPart[b])
                    continue;
                int nDeep = g_Gib.m_aDepth[nOther] > g_Gib.m_aDepth[aPart[a]] ? nOther : aPart[a];
                int nSide = nDeep == nOther ? 0 : 1;
                if (!nDeep || gib_Gone(aPart[a]))
                    continue;
                gib_Close(p[a], p[b], g_Gib.m_aJoint[nDeep][nSide], s_aLit[a], s_aLit[b],
                          gib_Seed(pLOD->m_Verts[n[a]]), gib_Seed(pLOD->m_Verts[n[b]]));
                LTVector& r = g_Gib.m_aRing[nDeep][nSide];
                r = gadd(r, gadd(p[a], p[b]));
                g_Gib.m_aRingN[nDeep][nSide] += 2.0f;
                g_Gib.m_aRingL[nDeep][nSide] += s_aLit[a] + s_aLit[b];
            }
            continue;
        }
        if (gib_Gone(aPart[0]))
            continue;

        GibCorner c[3];
        for (k = 0; k < 3; k++)
        {
            const uint8_t* q = &pCol[n[k] * 4];
            bool bEdge = (g_pGibOf[n[k] * 2] & 0x40) != 0;
            c[k].p = p[k];
            c[k].r = q[0] * (bEdge ? 0.60f : 1.0f);
            c[k].g = q[1] * (bEdge ? 0.09f : 1.0f);
            c[k].b = q[2] * (bEdge ? 0.08f : 1.0f);
            c[k].u = tri.m_UV[k][0];
            c[k].v = tri.m_UV[k][1];
        }

        bool aUse[10], bUse = false;
        float fStep = 100.0f;
        for (int i = 0; i < g_Gib.g.nBites; i++)
        {
            const GibBite& bite = g_Gib.g.aBites[i];
            int nRegion = (uint32_t)bite.nNode < 256 ? g_Gib.m_Region[bite.nNode] : 0;
            aUse[i] = false;
            for (k = 0; k < 3; k++)
                aUse[i] = aUse[i] || g_pGibOf[n[k] * 2 + 1] == nRegion;
            if (!aUse[i])
                continue;
            // near enough at all?  the hollow wants small triangles, the blood around it does not
            float R = g_Gib.m_aBiteR[i], x = 1e9f, y = -1e9f;
            for (k = 0; k < 3; k++)
            {
                float t2 = gdot(gsub(p[k], g_Gib.m_aBite[i]), g_Gib.m_aBiteDir[i]);
                if (t2 < x) x = t2;
                if (t2 > y) y = t2;
            }
            float d = x < 0.5f && y > -16.0f ? gib_Beside(p, g_Gib.m_aBite[i], g_Gib.m_aBiteDir[i]) : 1e9f;
            aUse[i] = d < R * 2.3f;
            bUse = bUse || aUse[i];
            float f = d < R * 1.27f ? (R * 0.3f > 0.65f ? R * 0.3f : 0.65f) : R * 0.8f;
            if (aUse[i] && f < fStep) fStep = f;
        }
        if (bUse)
        {
            gib_Bitten(c, aUse, nAlpha, fStep * g_Gib.m_fFine);
            continue;
        }
        for (k = 0; k < 3; k++)
            gib_SkinVert(c[k].p, (uint8_t)c[k].r, (uint8_t)c[k].g, (uint8_t)c[k].b, nAlpha, c[k].u, c[k].v);
    }
    gib_SkinOut();
}

// The flesh, all of it at once.
static void gib_End()
{
    for (int i = 1; i <= g_Gib.g.nCuts; i++)
        for (int s = 0; s < 2; s++)
            if (g_Gib.m_aRingN[i][s] > 2.0f)
            {
                float    f = 1.0f / g_Gib.m_aRingN[i][s];
                LTVector vDir = gunit(gsub(g_Gib.m_aJoint[i][s], gmul(g_Gib.m_aRing[i][s], f)));
                gib_Bone(g_Gib.m_aJoint[i][s], vDir, s ? 1.2f : 1.7f, 0.75f, g_Gib.m_aRingL[i][s] * f);
            }
    if (!g_nGibVerts)
        return;
    rd_CullBack(false);
    mr_SetBaseTexture(NULL);
    rd_Polys(g_aGib, NULL, g_nGibVerts / 3);
    rd_CullBack(true);
}
#endif // NOLF_SDL
