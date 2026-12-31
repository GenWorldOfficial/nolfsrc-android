// mr_arms.h -- M-P8-21 (MODERN.md): the weapons with a shape of this project's
// own (part of mr_models.cpp; ../arms.h). The shape hangs on the joints of the
// weapon it is drawn for, so that whatever moves that one moves this.

#ifdef NOLF_NATIVE
#include "../arms.h"

struct ArmVert { float p[3], n[3], lp[3], ln[3], uv[2]; uint32_t nNode; };      // in the model, and on its joint
static_assert(sizeof(ArmVert) == 60, "ArmVert");

struct Arm
{
    int       nState;                   // 0: not looked for, 1: here, -1: there is none
    PieceLOD  aShape[2];                // as held by the player, as seen in the world
    ArmVert*  aVerts[2];
    int       aMesh[2], anParts[2];     // M-P8-31: on the card, and how many parts it has
    uint8_t   aPart[2][RD_MESHPARTS];   // ..and the joint of each
    MRTexture aTex[3];                  // colours, bumps, and shade, roughness, metal
};
static Arm g_Arms[ARMS_GUNS];           // the P38, the MPL (M-P8-29), the others (M-P8-30)
static Arm* g_pArm = g_Arms;            // the one that is drawn
#define g_Arm (*g_pArm)

static bool arm_Load(void)
{
    Arm& A = g_Arm;
    A.nState = -1;
    if (g_RDCaps.nTextureUnits < 3)
        return false;
    const unsigned nFrom = (unsigned)(g_pArm - g_Arms) * ARMS_EACH, nAll = nFrom + plat_ArmsRead(NULL, nFrom, 0);
    uint32_t h[4];
    unsigned at = nFrom + 8;
    if (nAll - nFrom < 1024)
        return false;
    plat_ArmsRead(h, nFrom, 8);
    if (h[0] != 0x4e47464e || h[1] != 1)
        return false;
    for (int s = 0; s < 2; s++)
    {
        plat_ArmsRead(h, at, 8);
        at += 8;
        const uint32_t nV = h[0], nT = h[1];
        if (!nV || nV > 65535 || nT > 65535 || at + nV * sizeof(ArmVert) + nT * 6 > nAll)
            return false;
        ArmVert* pV = (ArmVert*)malloc(nV * sizeof(ArmVert));
        uint16_t* pI = (uint16_t*)malloc(nT * 6);
        ModelVert* pTo = (ModelVert*)calloc(nV, sizeof(ModelVert));
        NewVertexWeight* pW = (NewVertexWeight*)calloc(nV, sizeof(NewVertexWeight));
        ModelTri* pT = (ModelTri*)calloc(nT, sizeof(ModelTri));
        if (!pV || !pI || !pTo || !pW || !pT)
            return false;
        plat_ArmsRead(pV, at, nV * sizeof(ArmVert));
        at += nV * sizeof(ArmVert);
        plat_ArmsRead(pI, at, nT * 6);
        at = (at + nT * 6 + 3) & ~3u;
        for (uint32_t v = 0; v < nV; v++)
        {
            ModelVert& m = pTo[v];
            const ArmVert& f = pV[v];
            m.m_Vec.x = f.p[0]; m.m_Vec.y = f.p[1]; m.m_Vec.z = f.p[2];
            m.m_Normal.x = f.n[0]; m.m_Normal.y = f.n[1]; m.m_Normal.z = f.n[2];
            m.m_nWeights = 1;
            m.m_Weights = &pW[v];
            pW[v].m_iNode = f.nNode;
            pW[v].m_Vec[0] = f.lp[0]; pW[v].m_Vec[1] = f.lp[1]; pW[v].m_Vec[2] = f.lp[2]; pW[v].m_Vec[3] = 1.0f;
        }
        for (uint32_t t = 0; t < nT; t++)
            for (int k = 0; k < 3; k++)
            {
                const uint16_t n = pI[t * 3 + k];
                if (n >= nV)
                    return false;
                pT[t].m_Indices[k] = n;
                pT[t].m_UV[k][0] = pV[n].uv[0];
                pT[t].m_UV[k][1] = pV[n].uv[1];
            }
        free(pI);
        A.aVerts[s] = pV;
        A.aShape[s].m_Verts = pTo;
        A.aShape[s].m_nVerts = nV;
        A.aShape[s].m_Tris = pT;
        A.aShape[s].m_nTris = nT;
    }
    for (int i = 0; i < 3; i++)
    {
        plat_ArmsRead(h, at, sizeof(h));        // width, levels, bytes, whether DXT5
        at += sizeof(h);
        if (h[0] > 4096 || h[1] > 13 || h[2] > (16u << 20) || at + h[2] > nAll)
            return false;
        uint8_t* p = (uint8_t*)malloc(h[2]);
        if (!p)
            return false;
        plat_ArmsRead(p, at, h[2]);
        at += h[2];
        mr_TextureFromDXT(&A.aTex[i], h[0], h[1], p, h[3] ? BPP_S3TC_DXT5 : BPP_S3TC_DXT1);
        mr_ForgetBindings();
        free(p);
    }
    A.nState = 1;
    return true;
}

// The device is gone, and what was on it.
void mr_ForgetArms(void)
{
    for (int i = 0; i < ARMS_GUNS * 2; i++)
    {
        Arm& A = g_Arms[i / 2];
        if (A.nState != 1)
            continue;
        free(A.aShape[i % 2].m_Verts[0].m_Weights);
        free(A.aShape[i % 2].m_Verts);
        free(A.aShape[i % 2].m_Tris);
        free(A.aVerts[i % 2]);
    }
    memset(g_Arms, 0, sizeof(g_Arms));
}

static bool arm_Named(const char* p, const char* pWant)
{
    for (; *pWant; pWant++, p++)
        if ((*p >= 'A' && *p <= 'Z' ? *p + 32 : *p == '/' ? '\\' : *p) != *pWant)
            return false;
    return !*p;
}

// Which shape this model's weapon is drawn with (by its skin's name): 0 as
// held, 1 as seen in the world, -1 its own. Far away its own will do.
static int arm_Of(LTObject* pInst, uint32_t nNodes, float fFar)
{
    static const struct { uint32_t nNodes[2]; const char* pSkin[2]; } s_aOf[ARMS_GUNS] =
    {
        { { 59, 6 }, { "guns\\skins_pv\\walther_pv.dtx", "guns\\skins_hh\\walther_hh.dtx" } },
        { { 65, 9 }, { "guns\\skins_pv\\walthersmg_pv.dtx", "guns\\skins_hh\\walthersmg_hh.dtx" } },
        { { 63, 5 }, { "guns\\skins_pv\\luger_pv.dtx", "guns\\skins_hh\\luger_hh.dtx" } },
        { { 62, 9 }, { "guns\\skins_pv\\s&w_pv.dtx", "guns\\skins_hh\\s&w_hh.dtx" } },
        { { 57, 6 }, { "guns\\skins_pv\\contender_pv.dtx", "guns\\skins_hh\\contender_hh.dtx" } },
        { { 70, 12 }, { "guns\\skins_pv\\sterling_pv.dtx", "guns\\skins_hh\\sterling_hh.dtx" } },
        { { 69, 13 }, { "guns\\skins_pv\\ak47_pv.dtx", "guns\\skins_hh\\ak47_hh.dtx" } },
        { { 72, 15 }, { "guns\\skins_pv\\dragunov_pv.dtx", "guns\\skins_hh\\dragunov_hh.dtx" } },
        { { 61, 8 }, { "guns\\skins_pv\\delisle_pv.dtx", "guns\\skins_hh\\delisle_hh.dtx" } },
        { { 60, 8 }, { "guns\\skins_pv\\m79_pv.dtx", "guns\\skins_hh\\m79_hh.dtx" } },
        { { 68, 12 }, { "guns\\skins_pv\\crossbow_pv.dtx", "guns\\skins_hh\\crossbow_hh.dtx" } },
        { { 67, 10 }, { "guns\\skins_pv\\speargun_pv.dtx", "guns\\skins_hh\\speargun_hh.dtx" } },
        // M-P8-40 (the space suit's lasers have the same skins and joints)
        { { 49, 6 }, { "guns\\skins_pv\\lasergun_pv.dtx", "guns\\skins_hh\\lasergun_hh.dtx" } },
        { { 55, 7 }, { "guns\\skins_pv\\atomlaser_pv.dtx", "guns\\skins_hh\\atomlaser_hh.dtx" } },
        { { 53, 7 }, { "guns\\skins_pv\\perfumesl_pv.dtx", "guns\\skins_hh\\perfumesl_hh.dtx" } },
        { { 53, 7 }, { "guns\\skins_pv\\perfumest_pv.dtx", "guns\\skins_hh\\perfumest_hh.dtx" } },
        { { 53, 7 }, { "guns\\skins_pv\\perfumeac_pv.dtx", "guns\\skins_hh\\perfumeac_hh.dtx" } },
        { { 53, 7 }, { "guns\\skins_pv\\bucklezip_pv.dtx", "guns\\skins_hh\\bucklezip_hh.dtx" } },
        { { 46, 1 }, { "guns\\skins_pv\\coin_pv.dtx", "guns\\skins_hh\\coin_hh.dtx" } },
        // M-P8-41
        { { 51, 3 }, { "guns\\skins_pv\\lipsticki_pv.dtx", "guns\\skins_hh\\lipsticki_hh.dtx" } },
        { { 51, 3 }, { "guns\\skins_pv\\lipstickp_pv.dtx", "guns\\skins_hh\\lipstickp_hh.dtx" } },
        { { 51, 3 }, { "guns\\skins_pv\\lipstickt_pv.dtx", "guns\\skins_hh\\lipstickt_hh.dtx" } },
        { { 50, 3 }, { "guns\\skins_pv\\lighter_pv.dtx", "guns\\skins_hh\\lighter_hh.dtx" } },
        { { 47, 2 }, { "guns\\skins_pv\\decay_pv.dtx", "guns\\skins_hh\\decay_hh.dtx" } },
        { { 51, 3 }, { "guns\\skins_pv\\barret_pv.dtx", "guns\\skins_hh\\barret_hh.dtx" } },
        { { 50, 2 }, { "guns\\skins_pv\\sunglasses_pv.dtx", "guns\\skins_hh\\sunglasses_hh.dtx" } },
        { { 58, 6 }, { "guns\\skins_pv\\cameradis_pv.dtx", "guns\\skins_hh\\cameradis_hh.dtx" } },
        { { 71, 10 }, { "guns\\skins_pv\\codedec_pv.dtx", "guns\\skins_hh\\codedec_hh.dtx" } },
        { { 65, 5 }, { "guns\\skins_pv\\briefcase_pv.dtx", "guns\\skins_hh\\briefcase_hh.dtx" } },
        { { 49, 6 }, { "guns\\skins_pv\\poodle_pv.dtx", "chars\\skins\\poodle_action.dtx" } },
    };
    bool bAny = false;
    for (int k = 0; k < ARMS_GUNS * 2 && !bAny; k++)
        bAny = nNodes == s_aOf[k / 2].nNodes[k % 2];
    if (!bAny || !cvi(CV_NewGuns))
        return -1;
    const SharedTexture* pSkin = rd<const SharedTexture*>(pInst, 0x1b8);
    const char* pName = pSkin && pSkin->m_pFile ? rd<const char*>(pSkin->m_pFile, 0x1c) : NULL;
    if (!pName)
        return -1;
    int i = 0;
    while (i < ARMS_GUNS * 2 && (nNodes != s_aOf[i / 2].nNodes[i % 2] || !arm_Named(pName, s_aOf[i / 2].pSkin[i % 2])))
        i++;
    const int n = i % 2;
    if (i == ARMS_GUNS * 2 || g_Arms[i / 2].nState < 0 || (n && fFar > 450.0f))
        return -1;
    g_pArm = &g_Arms[i / 2];
    return g_Arm.nState == 1 || arm_Load() ? n : -1;
}

static bool arm_Mesh(int s);

// M-P8-31: one of them made ready before each picture until all are: so as a level
// begins, and not in the fight in which a gun is first seen
void mr_ReadyArms(void)
{
    static uint32_t s_nNext;
    Arm& A = g_Arms[s_nNext++ % ARMS_GUNS];
    if (A.nState || !cvi(CV_NewGuns))
        return;
    g_pArm = &A;
    if (arm_Load())
        arm_Mesh(0), arm_Mesh(1);
}

struct ArmLight { ModelLighting L; RDMetal M; LTMatrix World; LTVector vAt; };

// ..and what of it the metal needs.
static void arm_Key(ArmLight* A)
{
    const ModelLighting& L = A->L;
    RDMetal& M = A->M;
    for (int c = 0; c < 3; c++)
    {
        const float l = sqrtf(A->World.m[0][c] * A->World.m[0][c] + A->World.m[1][c] * A->World.m[1][c] + A->World.m[2][c] * A->World.m[2][c]);
        for (int r = 0; r < 3; r++)
            M.aWorld[c * 3 + r] = l > 0.0f ? A->World.m[r][c] / l : 0.0f;
    }
    // the strongest of the lights; with none, a dim one from above
    LTVector vDir = { 0.3f, 0.9f, -0.3f }, vCol = { L.m_Ambient.x * 0.4f, L.m_Ambient.y * 0.4f, L.m_Ambient.z * 0.4f };
    float fBest = (vCol.x + vCol.y + vCol.z) * 0.5f;
    if (!L.m_bNoLight)
    {
        const float s = (L.m_DirColor.x + L.m_DirColor.y + L.m_DirColor.z) * L.m_fDirAmt;
        if (s > fBest)
        {
            fBest = s;
            vDir = L.m_DirLight;
            vCol.x = L.m_DirColor.x * L.m_fDirAmt; vCol.y = L.m_DirColor.y * L.m_fDirAmt; vCol.z = L.m_DirColor.z * L.m_fDirAmt;
        }
        for (int i = 0; i < L.m_nLights; i++)
        {
            const ModelLight& l = L.m_Lights[i];
            const float k = 1.0f - (l.m_Pos.x * l.m_Pos.x + l.m_Pos.y * l.m_Pos.y + l.m_Pos.z * l.m_Pos.z) * l.m_InvR2;
            const float b = (l.m_Color.x + l.m_Color.y + l.m_Color.z) * k;
            if (k <= 0.0f || b <= fBest)
                continue;
            fBest = b;
            vDir = l.m_Dir;
            vCol.x = l.m_Color.x * k; vCol.y = l.m_Color.y * k; vCol.z = l.m_Color.z * k;
        }
    }
    const float d = sqrtf(vDir.x * vDir.x + vDir.y * vDir.y + vDir.z * vDir.z);
    const float f = d > 0.0f ? 1.0f / d : 0.0f;
    M.vKey[0] = vDir.x * f; M.vKey[1] = vDir.y * f; M.vKey[2] = vDir.z * f;
    const float aCol[3] = { vCol.x * L.m_Scale.x, vCol.y * L.m_Scale.y, vCol.z * L.m_Scale.z };
    const float aAmb[3] = { L.m_Ambient.x * L.m_Scale.x + L.m_Add.x, L.m_Ambient.y * L.m_Scale.y + L.m_Add.y, L.m_Ambient.z * L.m_Scale.z + L.m_Add.z };
    for (int i = 0; i < 3; i++)
    {
        M.vKeyColor[i] = aCol[i] < 0.0f ? 0.0f : aCol[i] > 510.0f ? 2.0f : aCol[i] / 255.0f;
        M.vRound[i] = aAmb[i] < 0.0f ? 0.0f : aAmb[i] > 255.0f ? 1.0f : aAmb[i] / 255.0f;
    }
}

// The light where it is, in the world's axes: World takes what is drawn to them.
static void arm_Light(LTObject* pInst, const ModelView& model, const LTMatrix& lightWorld, const LTMatrix* pDrawWorld, ArmLight* A)
{
    LTMatrix I;
    memset(&I, 0, sizeof(I));
    I.m[0][0] = I.m[1][1] = I.m[2][2] = I.m[3][3] = 1.0f;
    A->World = pDrawWorld ? *pDrawWorld : I;
    A->vAt.x = I.m[0][3] = lightWorld.m[0][3];
    A->vAt.y = I.m[1][3] = lightWorld.m[1][3];
    A->vAt.z = I.m[2][3] = lightWorld.m[2][3];
    mr_SetupModelLight(pInst, model, lightWorld, I, &A->L);
    arm_Key(A);
}

// M-P8-31: the shape on the card, made when it is first drawn. False: it has to be
// given a vertex at a time
static bool arm_Mesh(int s)
{
    Arm& A = g_Arm;
    if (rd_MeshIs(A.aMesh[s]))
        return true;
    if (A.aMesh[s] < 0)
        return false;
    const PieceLOD& S = A.aShape[s];
    int aOf[256], n = 0;
    memset(aOf, -1, sizeof(aOf));
    RDMeshVert* pV = (RDMeshVert*)malloc(S.m_nVerts * sizeof(RDMeshVert));
    uint16_t*   pI = (uint16_t*)malloc(S.m_nTris * 6);
    bool bGood = pV && pI;
    for (uint32_t v = 0; bGood && v < S.m_nVerts; v++)
    {
        const ArmVert& f = A.aVerts[s][v];
        if (f.nNode > 255 || (aOf[f.nNode] < 0 && n == RD_MESHPARTS))
        {
            bGood = false;
            break;
        }
        if (aOf[f.nNode] < 0)
        {
            A.aPart[s][n] = (uint8_t)f.nNode;
            aOf[f.nNode] = n++;
        }
        memcpy(pV[v].p, f.lp, 12);
        memcpy(pV[v].n, f.ln, 12);
        memcpy(pV[v].uv, f.uv, 8);
        pV[v].fPart = (float)aOf[f.nNode];
    }
    for (uint32_t t = 0; bGood && t < S.m_nTris; t++)
        for (int k = 0; k < 3; k++)
            pI[t * 3 + k] = (uint16_t)S.m_Tris[t].m_Indices[k];
    A.anParts[s] = n;
    A.aMesh[s] = bGood ? rd_MeshMake(pV, (int)S.m_nVerts, pI, (int)S.m_nTris * 3) : -1;
    free(pV);
    free(pI);
    return rd_MeshIs(A.aMesh[s]);
}

// pOnly: the joints that are drawn, or all
static void arm_DrawMesh(int s, const ArmLight& A, const LTMatrix* pNodes, uint32_t nNodes, uint8_t nAlpha, bool bTurned, const uint8_t* pOnly)
{
    const Arm& G = g_Arm;
    float aParts[RD_MESHPARTS * 12], aSides[24];
    const LTMatrix* pAt = NULL;
    for (int i = 0; i < G.anParts[s] && !pAt; i++)
        if (G.aPart[s][i] < nNodes && (!pOnly || pOnly[G.aPart[s][i]]))
            pAt = &pNodes[G.aPart[s][i]];
    if (!pAt)
        return;
    for (int i = 0; i < G.anParts[s]; i++)
    {
        const uint32_t n = G.aPart[s][i];
        const LTMatrix& M = pNodes[n < nNodes ? n : 0];
        const bool bSeen = !pOnly || pOnly[n];
        for (int r = 0; r < 3; r++)
            for (int c = 0; c < 4; c++)
                aParts[i * 12 + r * 4 + c] = bSeen ? M.m[r][c] : c == 3 ? pAt->m[r][3] : 0.0f;
    }
    LTVector p = { pAt->m[0][3], pAt->m[1][3], pAt->m[2][3] };
    p = mat_Apply(A.World, p);
    for (int i = 0; i < 6; i++)
    {
        ModelVert m;
        uint8_t   c[4];
        const float f = i & 1 ? -1.0f : 1.0f;
        memset(&m, 0, sizeof(m));
        m.m_Normal.x = i < 2 ? f : 0.0f; m.m_Normal.y = i / 2 == 1 ? f : 0.0f; m.m_Normal.z = i > 3 ? f : 0.0f;
        m.m_Vec.x = p.x - A.vAt.x; m.m_Vec.y = p.y - A.vAt.y; m.m_Vec.z = p.z - A.vAt.z;
        mr_LightVertex(A.L, m, nAlpha, c);
        for (int k = 0; k < 4; k++)
            aSides[i * 4 + k] = c[k] / 255.0f;
    }
    rd_MeshDraw(G.aMesh[s], bTurned, aParts, G.anParts[s], aSides);
}

static float* g_pArmNormals;            // of each vertex, as it is drawn

static void arm_LightVertex(const ArmLight& A, const ArmVert& f, const LTMatrix* pNodes, uint32_t nNodes, uint32_t v, uint8_t nAlpha)
{
    if (!g_pArmNormals && !(g_pArmNormals = (float*)calloc(65536, 3 * sizeof(float))))
        return;
    const LTMatrix& N = pNodes[f.nNode < nNodes ? f.nNode : 0];
    float* n = &g_pArmNormals[v * 3];
    float l = 0.0f;
    for (int r = 0; r < 3; r++)
    {
        n[r] = N.m[r][0] * f.ln[0] + N.m[r][1] * f.ln[1] + N.m[r][2] * f.ln[2];
        l += n[r] * n[r];
    }
    l = l > 0.0f ? 1.0f / sqrtf(l) : 0.0f;
    for (int r = 0; r < 3; r++)
        n[r] *= l;
    const float* w = A.M.aWorld;
    ModelVert m;
    memset(&m, 0, sizeof(m));
    m.m_Normal.x = w[0] * n[0] + w[3] * n[1] + w[6] * n[2];
    m.m_Normal.y = w[1] * n[0] + w[4] * n[1] + w[7] * n[2];
    m.m_Normal.z = w[2] * n[0] + w[5] * n[1] + w[8] * n[2];
    LTVector p = { g_pSkinned[v * 3], g_pSkinned[v * 3 + 1], g_pSkinned[v * 3 + 2] };
    p = mat_Apply(A.World, p);
    m.m_Vec.x = p.x - A.vAt.x; m.m_Vec.y = p.y - A.vAt.y; m.m_Vec.z = p.z - A.vAt.z;
    mr_LightVertex(A.L, m, nAlpha, &g_pColors[v * 4]);
}

static void arm_Begin(const ArmLight& A)
{
    mr_SetBaseTexture(&g_Arm.aTex[0]);
    for (int u = 1; u < 3; u++)
    {
        rd_ActiveTexture(u);
        rd_Enable(RD_TEXTURE_2D);
        rd_BindTexture(g_Arm.aTex[u].m_Id);
    }
    rd_ActiveTexture(0);
    rd_Metal(&A.M);
}

static void arm_Vertex(const ModelTri& tri, int c)
{
    const uint32_t i = tri.m_Indices[c];
    const float* n = &g_pArmNormals[i * 3];
    rd_Color4ubv(&g_pColors[i * 4]);
    rd_TexCoord2f(tri.m_UV[c][0], tri.m_UV[c][1]);
    rd_MultiTexCoord2f(1, n[0], n[1]);
    rd_MultiTexCoord2f(2, n[2], 0.0f);
    rd_Vertex3fv(&g_pSkinned[i * 3]);
}

static void arm_End(void)
{
    rd_Metal(NULL);
    for (int u = 2; u > 0; u--)
    {
        rd_ActiveTexture(u);
        rd_Disable(RD_TEXTURE_2D);
    }
    rd_ActiveTexture(0);
    mr_ForgetBindings();
}

#endif
