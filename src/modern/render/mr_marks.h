// mr_marks.h -- M-P8-37 (MODERN.md): what a blade left on somebody (part of
// mr_models.cpp, after mr_gibs.h). The game (gibs.h) says where. Each mark is a
// picture that is laid on the skin from outside: the triangles there are drawn
// once more with it, so it bends with him. The pictures are made here.

#ifdef NOLF_NATIVE

static MRTexture g_aMarkTex[6];         // (3 and 4: a blade, some and much; 5: a bruise)
static bool      g_bMarkTex;
static BodyMarks g_Marks;
static struct { LTVector vAt, vAlong, vAcross, vOut; float fDeep; int nTex; float fAlpha, aTint[3]; } g_aMark[32];
static int g_nMark;

void mr_ForgetMarks(void) { memset(g_aMarkTex, 0, sizeof(g_aMarkTex)); g_bMarkTex = false; }

static float mark_Hash(int x, int y, int s)
{
    uint32_t n = (uint32_t)(x * 374761393 + y * 668265263 + s * 1274126177);
    n = (n ^ (n >> 13)) * 1274126177u;
    return ((n ^ (n >> 16)) & 0xffff) / 65535.0f;
}
static float mark_Noise(float x, float y, int s)
{
    int   i = (int)floorf(x), j = (int)floorf(y);
    float u = x - i, v = y - j;
    u = u * u * (3 - 2 * u); v = v * v * (3 - 2 * v);
    return (mark_Hash(i, j, s) * (1 - u) + mark_Hash(i + 1, j, s) * u) * (1 - v) + (mark_Hash(i, j + 1, s) * (1 - u) + mark_Hash(i + 1, j + 1, s) * u) * v;
}
static inline float mark_Step(float a, float b, float x) { x = (x - a) / (b - a); x = x < 0 ? 0 : x > 1 ? 1 : x; return x * x * (3 - 2 * x); }

// u along it, v across, -1 to 1: its colour, and how much of it there is
static void mark_Point(int nKind, float u, float v, float* c)
{
    const float n1 = mark_Noise(u * 5 + 9, v * 5 + 3, nKind), n2 = mark_Noise(u * 17 + 5, v * 17 + 8, nKind + 7), n3 = mark_Noise(u * 40, v * 40, nKind + 11);
    float fBlood = 0, fRim = 0, fDeep = 0;
    if (nKind == MARK_RUNS)
    {
        // soaked at the top, and runs of all lengths from there
        const float t = (u + 1) * 0.5f;
        fBlood = 1 - mark_Step(0.10f, 0.34f, t + (n1 - 0.5f) * 0.25f + fabsf(v) * 0.16f);
        for (int i = 0; i < 7; i++)
        {
            const float x = -0.72f + i * 0.24f + (mark_Hash(i, 1, 5) - 0.5f) * 0.16f, l = 0.35f + 0.6f * mark_Hash(i, 2, 5), w = 0.030f + 0.045f * mark_Hash(i, 3, 5);
            const float d = fabsf(v - x - 0.05f * sinf(t * 9 + i * 2.0f)), k = w * (t > l - 0.09f ? 1.45f : 1.0f - 0.35f * t);
            const float e = t > l - 0.05f ? sqrtf(d * d + (t - l + 0.05f) * (t - l + 0.05f)) : d;
            const float f = 1 - mark_Step(k * 0.55f, k, e);
            if (f > fBlood) fBlood = f;
        }
        fBlood *= mark_Step(0.0f, 0.05f, t) * 0.93f;
    }
    else
    {
        const float r = nKind == MARK_STAB ? sqrtf(u * u + v * v) : 0;
        const float h = nKind == MARK_STAB ? 0.17f * sqrtf(fmaxf(0, 1 - u * u / 0.27f)) : 0.125f * powf(fmaxf(0, 1 - u * u / 0.80f), 0.7f) * (0.75f + 0.5f * n2);
        const float y = nKind == MARK_STAB ? v : v - 0.05f * sinf(u * 4) - (n1 - 0.5f) * 0.07f;
        const float d = fabsf(y);
        fDeep = h > 0.004f ? 1 - mark_Step(h * 0.45f, h * 0.85f, d) : 0;
        fRim = h > 0.004f ? 1 - mark_Step(h * 0.95f, h * 1.5f + 0.02f, d) : 0;
        // smeared about it, in the way it was drawn, and flecks
        const float e = nKind == MARK_STAB ? r * 1.15f : d * 1.25f + mark_Step(0.55f, 1.0f, fabsf(u)) * 0.6f;
        fBlood = (1 - mark_Step(0.12f, 0.78f, e + (n1 - 0.5f) * 0.55f)) * (0.62f + 0.38f * n2);
        const float g = mark_Noise(u * 11 + 31, v * 11 + 17, 23);
        fBlood = fmaxf(fBlood, mark_Step(0.80f, 0.86f, g) * 0.85f);
    }
    const float fEdge = 1 - mark_Step(0.86f, 0.97f, fmaxf(fabsf(u), fabsf(v)));
    const float s = 0.78f + 0.44f * n3 * n2;
    c[0] = 118 * s; c[1] = 7 * s; c[2] = 6 * s;
    c[0] += (136 * (0.8f + 0.4f * n3) - c[0]) * fRim; c[1] += (22 * (0.6f + 0.8f * n3) - c[1]) * fRim; c[2] += (17 * (0.6f + 0.8f * n3) - c[2]) * fRim;
    c[0] += (38 - c[0]) * fDeep; c[1] += (1 - c[1]) * fDeep; c[2] += (2 - c[2]) * fDeep;
    c[3] = 255 * fEdge * fmaxf(fBlood * 0.9f, fmaxf(fRim * 0.97f, fDeep));
}

// On the blade: u from the guard to the point, v across it. Some: streaks and
// drops, most of it at the point; much: nearly all of it, with the steel through it
static void mark_Blade(int nKind, float u, float v, float* c)
{
    const bool  bMuch = nKind == 4;
    const float t = (u + 1) * 0.5f, n3 = mark_Noise(u * 34, v * 9, 41);
    const float a = mark_Noise(u * 7 + 3, v * 2.2f + 5, 43), b = mark_Noise(u * 19 + 7, v * 5 + 2, 47);
    const float f = (bMuch ? 0.62f + 0.34f * t : 0.02f + 0.55f * t * t) + (a - 0.5f) * 0.85f + (b - 0.5f) * 0.38f;
    float       k = mark_Step(0.44f, 0.54f, f);
    if (!bMuch)
        k = fmaxf(k, mark_Step(0.76f, 0.80f, mark_Noise(u * 15 + 21, v * 4 + 13, 53)) * 0.95f);
    const float fThick = mark_Step(0.55f, 0.95f, f), s = 0.85f + 0.3f * n3;
    c[0] = (132 - 62 * fThick) * s; c[1] = (9 - 6 * fThick) * s; c[2] = (8 - 5 * fThick) * s;
    c[3] = 255 * k * (0.80f + 0.18f * fThick) * mark_Step(-1.0f, -0.80f, u);
}

// M-P8-38: a bruise: dark in the middle, blotched, reddish and then yellow at its rim
static void mark_Bruise(int, float u, float v, float* c)
{
    const float n1 = mark_Noise(u * 2.6f + 7, v * 2.6f + 4, 61), n2 = mark_Noise(u * 8 + 3, v * 8 + 9, 67), n3 = mark_Noise(u * 30, v * 30, 71);
    const float r = sqrtf(u * u + v * v) + (n1 - 0.5f) * 0.42f + (n2 - 0.5f) * 0.16f;
    const float fIn = 1 - mark_Step(0.10f, 0.52f, r), fRim = 1 - mark_Step(0.42f, 0.76f, r), fOut = 1 - mark_Step(0.62f, 0.92f, r);
    const float s = 0.88f + 0.24f * n3;
    c[0] = (118 + (112 - 118) * fRim) * s; c[1] = (92 + (34 - 92) * fRim) * s; c[2] = (46 + (52 - 46) * fRim) * s;
    c[0] += (66 * s - c[0]) * fIn; c[1] += (20 * s - c[1]) * fIn; c[2] += (62 * s - c[2]) * fIn;
    c[3] = 255 * (1 - mark_Step(0.86f, 0.97f, sqrtf(u * u + v * v))) * (0.26f * fOut + 0.34f * fRim + 0.28f * fIn) * (0.82f + 0.36f * n2);
}

static void mark_Pictures(void)
{
    const int N = 128;
    uint8_t* p = (uint8_t*)malloc(N * N * 4);
    g_bMarkTex = true;
    if (!p)
        return;
    for (int k = 0; k < 6; k++)
    {
        for (int y = 0; y < N; y++)
            for (int x = 0; x < N; x++)
            {
                float c[4];
                (k < 3 ? mark_Point : k < 5 ? mark_Blade : mark_Bruise)(k, (x + 0.5f) * 2 / N - 1, (y + 0.5f) * 2 / N - 1, c);
                for (int i = 0; i < 4; i++)
                    p[(y * N + x) * 4 + i] = (uint8_t)(c[i] < 0 ? 0 : c[i] > 255 ? 255 : c[i]);
            }
        MRTexture& T = g_aMarkTex[k];
        T.m_Id = rd_GenTexture();
        rd_BindTexture(T.m_Id);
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
        T.m_nWidth = T.m_nHeight = T.m_nBaseWidth = T.m_nBaseHeight = N;
        T.m_fUMul = T.m_fVMul = 1.0f / N;
        T.m_fDetailScale = T.m_fDetailCos = 1.0f;
        T.m_bAlpha = true;
    }
    free(p);
    mr_ForgetBindings();
}

static inline LTVector mark_Turn(const LTMatrix& M, const float* a)
{
    return gv(M.m[0][0] * a[0] + M.m[0][1] * a[1] + M.m[0][2] * a[2], M.m[1][0] * a[0] + M.m[1][1] * a[1] + M.m[1][2] * a[2],
              M.m[2][0] * a[0] + M.m[2][1] * a[1] + M.m[2][2] * a[2]);
}

static bool mark_Begin(LTObject* pInst, const LTMatrix* pNodes, uint32_t nNodes)
{
    g_nMark = 0;
    if (!plat_MarksOf((unsigned)(uintptr_t)pInst, &g_Marks))
        return false;
    // what ran first: the cuts are on top of it
    for (int nPass = 0; nPass < 3; nPass++)
        for (int i = 0; i < g_Marks.nMarks && i < 32; i++)
        {
            const BodyMark& b = g_Marks.a[i];
            if ((b.nKind == MARK_BRUISE ? 0 : b.nKind == MARK_RUNS ? 1 : 2) != nPass || (uint32_t)b.nNode >= nNodes || (unsigned)b.nKind > 3)
                continue;
            auto& m = g_aMark[g_nMark];
            const LTMatrix& M = pNodes[b.nNode];
            m.nTex = b.nKind == MARK_BRUISE ? 5 : b.nKind;
            m.fAlpha = m.aTint[0] = m.aTint[1] = m.aTint[2] = 1.0f;
            if (b.nKind == MARK_BRUISE)
            {
                // red at first, and blue by and by
                const float f = expf(-b.fAge * 0.45f);
                m.fAlpha = 0.5f + 0.5f * b.fHow;
                m.aTint[0] = 1.0f + 0.75f * f;
                m.aTint[1] = 1.0f - 0.25f * f;
                m.aTint[2] = 1.0f - 0.45f * f;
            }
            m.vAt = mat_Apply(M, gv(b.aAt[0], b.aAt[1], b.aAt[2]));
            m.vAlong = mark_Turn(M, b.aAlong);
            m.vAcross = mark_Turn(M, b.aAcross);
            m.vOut = mark_Turn(M, b.aOut);
            if (b.nKind == MARK_RUNS)
            {
                const float f = 0.12f + 0.88f * (1.0f - expf(-b.fAge * 0.55f));
                m.vAlong = gmul(m.vAlong, f * 0.5f);
                m.vAt = gadd(m.vAt, m.vAlong);
            }
            const float a = gdot(m.vAlong, m.vAlong), c = gdot(m.vAcross, m.vAcross), o = sqrtf(gdot(m.vOut, m.vOut));
            if (!(a > 0.0001f && c > 0.0001f && o > 0.01f))
                continue;
            m.vAlong = gmul(m.vAlong, 1.0f / a);
            m.vAcross = gmul(m.vAcross, 1.0f / c);
            m.vOut = gmul(m.vOut, 1.0f / o);
            m.fDeep = o;
            g_nMark++;
        }
    if (g_nMark && !g_bMarkTex)
        mark_Pictures();
    return g_nMark > 0;
}

// A piece of him has been drawn: once more, where there are marks. pGone: by
// vertex the part of him it is of, where some have come off
static void mark_Piece(const PieceLOD* pLOD, const float* pPos, const uint8_t* pCol, uint8_t nAlpha, const uint8_t* pOf)
{
    static RDVert s_a[3 * 256];
    rd_PushAttrib(RD_ATTR_COLOR | RD_ATTR_DEPTH);
    rd_Enable(RD_BLEND);
    rd_Disable(RD_ALPHA_TEST);
    rd_BlendFunc(RD_SRC_ALPHA, RD_ONE_MINUS_SRC_ALPHA);
    rd_DepthMask(false);
    rd_DepthFunc(RD_LEQUAL);
    for (int i = 0; i < g_nMark; i++)
    {
        const auto& m = g_aMark[i];
        int n = 0;
        for (uint32_t t = 0; t < pLOD->m_nTris; t++)
        {
            const uint16_t* q = pLOD->m_Tris[t].m_Indices;
            if (q[0] >= pLOD->m_nVerts || q[1] >= pLOD->m_nVerts || q[2] >= pLOD->m_nVerts)
                continue;
            LTVector p[3];
            float u[3], v[3], w = 0;
            for (int k = 0; k < 3; k++)
            {
                p[k] = gv(pPos[q[k] * 3], pPos[q[k] * 3 + 1], pPos[q[k] * 3 + 2]);
                const LTVector d = gsub(p[k], m.vAt);
                u[k] = gdot(d, m.vAlong);
                v[k] = gdot(d, m.vAcross);
                w += gdot(d, m.vOut) / 3;
            }
            if ((u[0] > 1 && u[1] > 1 && u[2] > 1) || (u[0] < -1 && u[1] < -1 && u[2] < -1) || (v[0] > 1 && v[1] > 1 && v[2] > 1) ||
                (v[0] < -1 && v[1] < -1 && v[2] < -1) || w < -m.fDeep || w > m.fDeep * 0.8f)
                continue;
            if (pOf)
            {
                const int a = pOf[q[0] * 2] & 0x3f;
                if (a != (pOf[q[1] * 2] & 0x3f) || a != (pOf[q[2] * 2] & 0x3f) || gib_Gone(a))
                    continue;
            }
            // (what is seen from the side would be streaks)
            const LTVector a = gsub(p[1], p[0]), b = gsub(p[2], p[0]);
            const LTVector x = gv(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
            const float f = gdot(x, m.vOut);
            if (f * f < 0.03f * gdot(x, x))
                continue;
            for (int k = 0; k < 3; k++)
            {
                RDVert& o = s_a[n++];
                const uint8_t* c = &pCol[q[k] * 4];
                const int l = (c[0] + c[1] + c[2]) / 2;         // (a third, and half as much again)
                o.p[0] = p[k].x + m.vOut.x * 0.05f; o.p[1] = p[k].y + m.vOut.y * 0.05f; o.p[2] = p[k].z + m.vOut.z * 0.05f;
                for (int j = 0; j < 3; j++)
                {
                    const float x = l * m.aTint[j];
                    o.c[j] = (uint8_t)(x > 255 ? 255 : x);
                }
                o.c[3] = (uint8_t)(nAlpha * m.fAlpha);
                o.uv[0] = u[k] * 0.5f + 0.5f;
                o.uv[1] = v[k] * 0.5f + 0.5f;
            }
            if (n == 3 * 256)
            {
                mr_SetBaseTexture(&g_aMarkTex[m.nTex]);
                rd_Polys(s_a, NULL, n / 3);
                n = 0;
            }
        }
        if (n)
        {
            mr_SetBaseTexture(&g_aMarkTex[m.nTex]);
            rd_Polys(s_a, NULL, n / 3);
        }
    }
    rd_PopAttrib();
}
#endif
