// mr_knife.h -- M-P8-25 (MODERN.md): the knife in a headset, and its sheath
// (part of mr_models.cpp, after mr_arms.h; native/arms/knife.py makes them). The
// game has no such thing: no model of its is there, only these shapes in the world.

#ifdef NOLF_NATIVE

struct KnifeVert { float p[3], n[3], uv[2]; };          // metres: side, edge, along the blade
static_assert(sizeof(KnifeVert) == 32, "KnifeVert");

static struct
{
    int        nState;                  // as Arm's
    KnifeVert* aVerts[2];               // the knife, the sheath
    uint16_t*  aTris[2];
    uint32_t   nVerts[2], nTris[2];
    MRTexture  aTex[3];
} g_Knife;

void mr_ForgetKnife(void)
{
    for (int s = 0; s < 2; s++)
    {
        free(g_Knife.aVerts[s]);
        free(g_Knife.aTris[s]);
    }
    memset(&g_Knife, 0, sizeof(g_Knife));
}

static bool knife_Load(void)
{
    g_Knife.nState = -1;
    if (g_RDCaps.nTextureUnits < 3)
        return false;
    const unsigned nAll = plat_ArmsRead(NULL, ARMS_KNIFE, 0);
    uint32_t h[4];
    unsigned at = 8;
    if (nAll < 1024)
        return false;
    plat_ArmsRead(h, ARMS_KNIFE, 8);
    if (h[0] != 0x4e4b464e || h[1] != 1)
        return false;
    for (int s = 0; s < 2; s++)
    {
        plat_ArmsRead(h, ARMS_KNIFE + at, 8);
        at += 8;
        const uint32_t nV = h[0], nT = h[1];
        if (!nV || nV > 65535 || nT > 65535 || at + nV * sizeof(KnifeVert) + nT * 6 > nAll)
            return false;
        g_Knife.aVerts[s] = (KnifeVert*)malloc(nV * sizeof(KnifeVert));
        g_Knife.aTris[s] = (uint16_t*)malloc(nT * 6);
        if (!g_Knife.aVerts[s] || !g_Knife.aTris[s])
            return false;
        plat_ArmsRead(g_Knife.aVerts[s], ARMS_KNIFE + at, nV * sizeof(KnifeVert));
        at += nV * sizeof(KnifeVert);
        plat_ArmsRead(g_Knife.aTris[s], ARMS_KNIFE + at, nT * 6);
        at = (at + nT * 6 + 3) & ~3u;
        for (uint32_t i = 0; i < nT * 3; i++)
            if (g_Knife.aTris[s][i] >= nV)
                return false;
        g_Knife.nVerts[s] = nV;
        g_Knife.nTris[s] = nT;
    }
    for (int i = 0; i < 3; i++)
    {
        plat_ArmsRead(h, ARMS_KNIFE + at, sizeof(h));
        at += sizeof(h);
        if (h[0] > 4096 || h[1] > 13 || h[2] > (16u << 20) || at + h[2] > nAll)
            return false;
        uint8_t* p = (uint8_t*)malloc(h[2]);
        if (!p)
            return false;
        plat_ArmsRead(p, ARMS_KNIFE + at, h[2]);
        at += h[2];
        mr_TextureFromDXT(&g_Knife.aTex[i], h[0], h[1], p, h[3] ? BPP_S3TC_DXT5 : BPP_S3TC_DXT1);
        mr_ForgetBindings();
        free(p);
    }
    g_Knife.nState = 1;
    return true;
}

// Q: its place, its side, its edge, its blade
static void knife_Draw(int nShape, const float* Q, float fUnits, float fBlood)
{
    const uint32_t nV = g_Knife.nVerts[nShape];
    if (!mr_ReserveVerts(nV) || (!g_pArmNormals && !(g_pArmNormals = (float*)calloc(65536, 3 * sizeof(float)))))
        return;

    ArmLight A;
    memset(&A, 0, sizeof(A));
    A.World.m[0][0] = A.World.m[1][1] = A.World.m[2][2] = A.World.m[3][3] = 1.0f;
    A.vAt.x = Q[0] + Q[9] * 0.06f * fUnits;
    A.vAt.y = Q[1] + Q[10] * 0.06f * fUnits;
    A.vAt.z = Q[2] + Q[11] * 0.06f * fUnits;
    ModelLighting& L = A.L;
    const float k = (cvi(CV_Saturate) ? cvf(CV_ModelSaturation) : 1.0f);        // (255 of 255)
    L.m_Scale.x = L.m_Scale.y = L.m_Scale.z = k;
    L.m_Add = g_Frame.m_pScene->m_ModelAdd;
    LTMatrix W2M = A.World;
    W2M.m[0][3] = -A.vAt.x; W2M.m[1][3] = -A.vAt.y; W2M.m[2][3] = -A.vAt.z;
    L.m_DirColor = g.pStruct->m_GlobalLightColor;
    if (g_Frame.m_pContext && cvi(CV_ModelApplySun) && (L.m_DirColor.x != 0.0f || L.m_DirColor.y != 0.0f || L.m_DirColor.z != 0.0f))
    {
        const LTVector& d = g.pStruct->m_GlobalLightDir;
        const float f = mr_WorldSize() * -2.0f;
        LTVector vRay = { d.x * f, d.y * f, d.z * f };
        L.m_fDirAmt = mr_SeesSky(A.vAt, vRay) ? 1.0f : 0.0f;
        L.m_DirLight.x = -d.x; L.m_DirLight.y = -d.y; L.m_DirLight.z = -d.z;
    }
    mr_GatherLights(W2M, A.vAt, 20.0f, &L);
    arm_Key(&A);

    for (uint32_t v = 0; v < nV; v++)
    {
        const KnifeVert& f = g_Knife.aVerts[nShape][v];
        float* p = &g_pSkinned[v * 3];
        float* n = &g_pArmNormals[v * 3];
        for (int j = 0; j < 3; j++)
        {
            p[j] = Q[j] + (Q[3 + j] * f.p[0] + Q[6 + j] * f.p[1] + Q[9 + j] * f.p[2]) * fUnits;
            n[j] = Q[3 + j] * f.n[0] + Q[6 + j] * f.n[1] + Q[9 + j] * f.n[2];
        }
        ModelVert m;
        memset(&m, 0, sizeof(m));
        m.m_Vec.x = p[0] - A.vAt.x; m.m_Vec.y = p[1] - A.vAt.y; m.m_Vec.z = p[2] - A.vAt.z;
        m.m_Normal.x = n[0]; m.m_Normal.y = n[1]; m.m_Normal.z = n[2];
        uint8_t* c = &g_pColors[v * 4];
        mr_LightVertex(L, m, 255, c);
        if (fBlood > 0.0f && !nShape && f.p[2] > 0.064f)
        {
            // from the point down, in runs
            const float t = (0.232f - f.p[2]) / 0.170f + 0.10f * sinf(f.p[1] * 700.0f + f.p[2] * 90.0f) + 0.06f * sinf(f.p[1] * 1900.0f);
            float b = (fBlood * 1.15f - t) * 7.0f;
            b = b < 0.0f ? 0.0f : b > 1.0f ? 1.0f : b;
            c[0] = (uint8_t)(c[0] * (1.0f - 0.38f * b));
            c[1] = (uint8_t)(c[1] * (1.0f - 0.94f * b));
            c[2] = (uint8_t)(c[2] * (1.0f - 0.94f * b));
        }
    }
    rd_Metal(&A.M);
    rd_Begin(RD_TRIANGLES);
    const uint16_t* t = g_Knife.aTris[nShape];
    for (uint32_t i = 0; i < g_Knife.nTris[nShape] * 3; i++)
    {
        const uint32_t v = t[i];
        const float* n = &g_pArmNormals[v * 3];
        const float* uv = g_Knife.aVerts[nShape][v].uv;
        rd_Color4ubv(&g_pColors[v * 4]);
        rd_TexCoord2f(uv[0], uv[1]);
        rd_MultiTexCoord2f(1, n[0], n[1]);
        rd_MultiTexCoord2f(2, n[2], 0.0f);
        rd_Vertex3fv(&g_pSkinned[v * 3]);
    }
    rd_End();
}

void mr_DrawKnife(void)
{
    const VRGun& G = g_VRGun;
    if (g_Knife.nState < 0 || (!g_Knife.nState && !knife_Load()))
        return;
    rd_PushAttrib(RD_ATTR_ALL);
    rd_MatrixMode(RD_MODELVIEW);
    rd_PushMatrix();
    mr_LoadCamera(&g_Frame.m_Cam);
    rd_Disable(RD_FOG);
    rd_Disable(RD_ALPHA_TEST);
    rd_Disable(RD_BLEND);
    rd_Enable(RD_DEPTH_TEST);
    rd_DepthMask(true);
    rd_CullBack(false);
    rd_ActiveTexture(0);
    rd_Enable(RD_TEXTURE_2D);
    mr_SetBaseTexture(&g_Knife.aTex[0]);
    for (int u = 1; u < 3; u++)
    {
        rd_ActiveTexture(u);
        rd_Enable(RD_TEXTURE_2D);
        rd_BindTexture(g_Knife.aTex[u].m_Id);
    }
    rd_ActiveTexture(0);
    if (G.nKnife & 1)
        knife_Draw(0, G.Knife, G.fKnife, G.fKnifeBlood);
    if (G.nKnife & 2)
        knife_Draw(1, G.Sheath, G.fKnife, 0.0f);
    rd_Metal(NULL);
    for (int u = 2; u > 0; u--)
    {
        rd_ActiveTexture(u);
        rd_Disable(RD_TEXTURE_2D);
    }
    rd_ActiveTexture(0);
    mr_ForgetBindings();
    rd_MatrixMode(RD_MODELVIEW);
    rd_PopMatrix();
    rd_PopAttrib();
}

#endif
