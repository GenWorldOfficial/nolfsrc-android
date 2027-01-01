// mr_models.cpp -- models (OT_MODEL): animation, skinning, lighting.
//
// docs/objects.md part II. The engine has already advanced every
// animation tracker this frame; the renderer turns the trackers into one
// matrix per node with its own copy of the engine's transform maker (as
// d3d.ren does: CTransformMakerK, src/engine/lithtech/transform.cpp section
// B), skins the vertices of the chosen LOD on the CPU, lights them in model
// space (the world's light grid, the visible dynamic lights, the model
// hook) and draws each piece with its skin.
//
// Not done yet: chrome and
// specular passes, detail textures, LOD geomorphing, the distance-fade
// sprite and shadows.

#include <math.h>

#include "mrobjects.h"

// ---- the engine's model data (docs/objects.md II.1) -----------------------------

struct CModelXform { LTVector m_Pos; LTRotation m_Rot; };          // 0x1c
struct AnimNode { uint8_t pad[0x0c]; CModelXform* m_pXforms; };
struct ModelAnim { uint32_t m_nAllocedNodes; AnimNode** m_pAnimNodes; };
struct AnimInfo {                                                   // 0x20
    ModelAnim* m_pAnim;
    void*      m_pChildModel;           // +0x04: its relation xforms array is at its +0x04
    LTVector   m_vDims;
    LTVector   m_vTranslation;          // +0x14: added to node 0
};
struct ModelWeightSet { char m_Name[0x10]; uint32_t m_nAlloced; float* m_pWeights; };
struct ModelNode {
    uint8_t     pad00[4];
    LTVector    m_vOffset;              // 0x04 used when m_Flags & 2
    uint16_t    m_iNode;                // 0x10
    uint16_t    m_Flags;                // 0x12
    uint8_t     pad14[0x1c - 0x14];
    ModelNode** m_pChildren;            // 0x1c
    uint32_t    m_nChildren;            // 0x20
};
struct AnimTimeRef {                    // 0x1c
    void*    m_pModel;
    uint16_t m_PrevAnim, m_PrevFrame;
    uint32_t m_PrevTime;
    uint16_t m_CurAnim, m_CurFrame;
    uint32_t m_CurTime;
    float    m_Percent;
    uint32_t m_iWeightSet;
};
static_assert(sizeof(AnimTimeRef) == 0x1c, "AnimTimeRef");

typedef void (*NodeControlFn)(LTObject* hObj, uint32_t iNode, LTMatrix* pMat, void* pUser);

// What the instance's SetupTransformMaker (vtable +0x38) fills: the time
// refs of all its trackers and the node-control hook.
struct TMHeader {
    AnimTimeRef   m_TimeRefs[8];        // 0x000
    uint32_t      m_nTimeRefs;          // 0x0e0
    LTMatrix*     m_pBase;              // 0x0e4
    LTMatrix*     m_pTransforms;        // 0x0e8
    NodeControlFn m_NodeControlFn;      // 0x0ec
    void*         m_pNodeControlData;   // 0x0f0
    LTObject*     m_hObject;            // 0x0f4
    uint8_t       m_Rest[0x300 - 0xf8]; // the engine's scratch, whatever it writes
};
typedef void (__thiscall* SetupTMFn)(LTObject* pInst, TMHeader* pTM);

struct NewVertexWeight { float m_Vec[4]; uint32_t m_iNode; };       // 0x14
struct ModelVert {                                                  // 0x20
    NewVertexWeight* m_Weights;
    uint16_t m_nWeights, m_iReplacement;
    LTVector m_Vec, m_Normal;           // bind pose, model space
};
struct ModelTri { uint16_t m_Indices[3], pad; float m_UV[3][2]; };  // 0x20
struct PieceLOD {                                                   // 0x24
    uint32_t   m_00;
    ModelVert* m_Verts;
    uint32_t   m_nVerts;
    uint32_t   m_0c, m_10;
    ModelTri*  m_Tris;
    uint32_t   m_nTris;
    uint32_t   m_1c, m_20;
};
static_assert(sizeof(PieceLOD) == 0x24, "PieceLOD");
// A ModelPiece begins with its LOD 0.
struct ModelPiece : PieceLOD {
    uint32_t  m_iTexture;               // 0x24 skin index
    uint8_t   pad28[0x38 - 0x28];
    PieceLOD* m_pLODs;                  // 0x38 LODs 1..n
    uint32_t  m_nLODs;                  // 0x3c
};

template <typename T> static inline T rd(const void* p, uint32_t off) { T v; memcpy(&v, (const uint8_t*)p + off, sizeof(T)); return v; }

struct ModelView {                      // the Model fields read here
    void*        m_p;
    ModelNode**  Nodes() const       { return rd<ModelNode**>(m_p, 0x28); }
    uint32_t     nNodes() const      { return rd<uint32_t>(m_p, 0x2c); }
    ModelPiece** Pieces() const      { return rd<ModelPiece**>(m_p, 0x38); }
    uint32_t     nPieces() const     { return rd<uint32_t>(m_p, 0x3c); }
    ModelWeightSet** WeightSets() const { return rd<ModelWeightSet**>(m_p, 0x48); }
    uint32_t     nWeightSets() const { return rd<uint32_t>(m_p, 0x4c); }
    float*       LODDists() const    { return rd<float*>(m_p, 0x90); }
    uint32_t     nExtraLODs() const  { return rd<uint32_t>(m_p, 0x94); }
    float        LODDist0() const    { return rd<float>(m_p, 0xa0); }
    float        Radius() const      { return rd<float>(m_p, 0xa4); }
    float        VisRadius() const   { return rd<float>(m_p, 0xa8); }
    uint32_t     NormalRefNode() const { return rd<uint32_t>(m_p, 0xf4); }
    const LTMatrix& NormalRefMat() const { return *(const LTMatrix*)((const uint8_t*)m_p + 0xfc); }
    uint32_t     bNormalRef() const  { return rd<uint32_t>(m_p, 0x13c); }
    uint32_t     bFovOffset() const  { return rd<uint32_t>(m_p, 0x140); }
    float        FovXOffset() const  { return rd<float>(m_p, 0x144); }
    float        FovYOffset() const  { return rd<float>(m_p, 0x148); }
    AnimInfo*    Anims() const       { return rd<AnimInfo*>(m_p, 0x168); }
    uint32_t     nAnims() const      { return rd<uint32_t>(m_p, 0x16c); }
    ModelNode*   RootNode() const    { return rd<ModelNode*>(m_p, 0x2c0); }
};

// ---- matrices and quaternions (the SDK's) ------------------------------------------

static void mat_Mul(LTMatrix* pOut, const LTMatrix& a, const LTMatrix& b)
{
    LTMatrix r;
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++)
            r.m[i][j] = a.m[i][0] * b.m[0][j] + a.m[i][1] * b.m[1][j] + a.m[i][2] * b.m[2][j] + a.m[i][3] * b.m[3][j];
    *pOut = r;
}

static void mat_FromQuat(LTMatrix* pOut, const LTRotation& q, const LTVector& t)
{
    float R[3][3];
    mr_RotationMatrix(q, R);
    for (int i = 0; i < 3; i++)
    {
        pOut->m[i][0] = R[i][0];
        pOut->m[i][1] = R[i][1];
        pOut->m[i][2] = R[i][2];
    }
    pOut->m[0][3] = t.x;
    pOut->m[1][3] = t.y;
    pOut->m[2][3] = t.z;
    pOut->m[3][0] = pOut->m[3][1] = pOut->m[3][2] = 0.0f;
    pOut->m[3][3] = 1.0f;
}

// The inverse of a rotation-scale-translation (affine) matrix.
void mr_InverseAffine(LTMatrix* pOut, const LTMatrix& M)
{
    float a = M.m[0][0], b = M.m[0][1], c = M.m[0][2];
    float d = M.m[1][0], e = M.m[1][1], f = M.m[1][2];
    float g = M.m[2][0], h = M.m[2][1], k = M.m[2][2];
    float det = a * (e * k - f * h) - b * (d * k - f * g) + c * (d * h - e * g);
    float inv = det != 0.0f ? 1.0f / det : 0.0f;
    LTMatrix r;
    r.m[0][0] = (e * k - f * h) * inv; r.m[0][1] = (c * h - b * k) * inv; r.m[0][2] = (b * f - c * e) * inv;
    r.m[1][0] = (f * g - d * k) * inv; r.m[1][1] = (a * k - c * g) * inv; r.m[1][2] = (c * d - a * f) * inv;
    r.m[2][0] = (d * h - e * g) * inv; r.m[2][1] = (b * g - a * h) * inv; r.m[2][2] = (a * e - b * d) * inv;
    for (int i = 0; i < 3; i++)
        r.m[i][3] = -(r.m[i][0] * M.m[0][3] + r.m[i][1] * M.m[1][3] + r.m[i][2] * M.m[2][3]);
    r.m[3][0] = r.m[3][1] = r.m[3][2] = 0.0f;
    r.m[3][3] = 1.0f;
    *pOut = r;
}

static LTVector mat_Apply(const LTMatrix& M, const LTVector& v)
{
    LTVector r = { M.m[0][0] * v.x + M.m[0][1] * v.y + M.m[0][2] * v.z + M.m[0][3],
                   M.m[1][0] * v.x + M.m[1][1] * v.y + M.m[1][2] * v.z + M.m[1][3],
                   M.m[2][0] * v.x + M.m[2][1] * v.y + M.m[2][2] * v.z + M.m[2][3] };
    return r;
}

static void quat_Slerp(LTRotation* pOut, const LTRotation& q1, const LTRotation& q2, float t)
{
    float cosom = q1.x * q2.x + q1.y * q2.y + q1.z * q2.z + q1.w * q2.w;
    LTRotation b = q2;
    if (cosom < 0.0f)
    {
        cosom = -cosom;
        b.x = -b.x; b.y = -b.y; b.z = -b.z; b.w = -b.w;
    }
    float s0, s1;
    if (1.0f - cosom > 0.00001f)
    {
        float omega = acosf(cosom), sinom = sinf(omega);
        s0 = sinf((1.0f - t) * omega) / sinom;
        s1 = sinf(t * omega) / sinom;
    }
    else
    {
        s0 = 1.0f - t;
        s1 = t;
    }
    LTRotation r = { s0 * q1.x + s1 * b.x, s0 * q1.y + s1 * b.y, s0 * q1.z + s1 * b.z, s0 * q1.w + s1 * b.w };
    *pOut = r;
}

static LTRotation quat_Mul(const LTRotation& a, const LTRotation& b)
{
    LTRotation r;
    r.x = a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y;
    r.y = a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x;
    r.z = a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w;
    r.w = a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z;
    return r;
}

// ---- the transform maker (CTransformMakerK) -------------------------------------------

struct MRTransformMaker {
    TMHeader*        m_pTM;
    ModelView        m_Model;
    LTMatrix*        m_pOut;
    LTVector*        m_pPre;            // M-P5-33: where the nodes are before the game moves them, or NULL
    ModelWeightSet*  m_pWeightSets[8];
    ModelAnim*       m_pPrev[8];
    ModelAnim*       m_pCur[8];
    void*            m_pAnimOwner;
    LTRotation       m_rBlend;
    LTVector         m_vBlend;

    bool Prepare();
    void GetNodeTransform(uint32_t t, uint32_t iNode, LTRotation* pRot, LTVector* pPos, bool bRel);
    void ProcessNode(uint32_t iNode, const LTMatrix* pParent, int nDepth);
};

bool MRTransformMaker::Prepare()
{
    TMHeader* tm = m_pTM;
    if (tm->m_nTimeRefs == 0 || tm->m_nTimeRefs > 8)
        return false;
    void* pModel = tm->m_TimeRefs[0].m_pModel;
    if (!pModel)
        return false;
    m_Model.m_p = pModel;
    uint32_t nAnims = m_Model.nAnims();
    for (uint32_t i = 0; i < tm->m_nTimeRefs; i++)
    {
        const AnimTimeRef& r = tm->m_TimeRefs[i];
        if (r.m_pModel != pModel || r.m_PrevAnim >= nAnims || r.m_CurAnim >= nAnims)
            return false;
        if (i > 0)
        {
            if (r.m_iWeightSet >= m_Model.nWeightSets())
                return false;
            m_pWeightSets[i] = m_Model.WeightSets()[r.m_iWeightSet];
        }
        m_pPrev[i] = m_Model.Anims()[r.m_PrevAnim].m_pAnim;
        m_pCur[i] = m_Model.Anims()[r.m_CurAnim].m_pAnim;
        if (!m_pPrev[i] || !m_pCur[i])
            return false;
    }
    m_pAnimOwner = m_Model.Anims()[tm->m_TimeRefs[0].m_PrevAnim].m_pChildModel;
    return m_pAnimOwner != NULL;
}

// The keyframes either side, interpolated (GetNodeTransform), or relative
// to the animation's first keyframe (GetNodeTransformRel, additive tracks).
void MRTransformMaker::GetNodeTransform(uint32_t t, uint32_t iNode, LTRotation* pRot, LTVector* pPos, bool bRel)
{
    const AnimTimeRef& r = m_pTM->m_TimeRefs[t];
    CModelXform* pBase = m_pPrev[t]->m_pAnimNodes[iNode]->m_pXforms;
    const CModelXform& A = pBase[r.m_PrevFrame];
    const CModelXform& B = m_pCur[t]->m_pAnimNodes[iNode]->m_pXforms[r.m_CurFrame];
    float p = r.m_Percent;
    quat_Slerp(pRot, A.m_Rot, B.m_Rot, p);
    pPos->x = A.m_Pos.x + (B.m_Pos.x - A.m_Pos.x) * p;
    pPos->y = A.m_Pos.y + (B.m_Pos.y - A.m_Pos.y) * p;
    pPos->z = A.m_Pos.z + (B.m_Pos.z - A.m_Pos.z) * p;
    if (bRel)
    {
        LTRotation conj = { -pBase->m_Rot.x, -pBase->m_Rot.y, -pBase->m_Rot.z, pBase->m_Rot.w };
        *pRot = quat_Mul(conj, *pRot);
        pPos->x -= pBase->m_Pos.x;
        pPos->y -= pBase->m_Pos.y;
        pPos->z -= pBase->m_Pos.z;
    }
    else if (iNode == 0)
    {
        const LTVector& a = m_Model.Anims()[r.m_PrevAnim].m_vTranslation;
        const LTVector& b = m_Model.Anims()[r.m_CurAnim].m_vTranslation;
        pPos->x += a.x + (b.x - a.x) * p;
        pPos->y += a.y + (b.y - a.y) * p;
        pPos->z += a.z + (b.z - a.z) * p;
    }
}

void MRTransformMaker::ProcessNode(uint32_t iNode, const LTMatrix* pParent, int nDepth)
{
    if (nDepth > 64 || iNode >= m_Model.nNodes())
        return;
    GetNodeTransform(0, iNode, &m_rBlend, &m_vBlend, false);
    for (uint32_t t = 1; t < m_pTM->m_nTimeRefs; t++)
    {
        float w = m_pWeightSets[t]->m_pWeights[iNode];
        if (w == 0.0f)
            continue;
        LTRotation rot;
        LTVector pos;
        if (w == 2.0f)
        {
            // Additive: on top of what is there.
            GetNodeTransform(t, iNode, &rot, &pos, true);
            m_rBlend = quat_Mul(m_rBlend, rot);
            m_vBlend.x += pos.x; m_vBlend.y += pos.y; m_vBlend.z += pos.z;
        }
        else
        {
            GetNodeTransform(t, iNode, &rot, &pos, false);
            LTRotation old = m_rBlend;
            quat_Slerp(&m_rBlend, old, rot, w);
            m_vBlend.x += (pos.x - m_vBlend.x) * w;
            m_vBlend.y += (pos.y - m_vBlend.y) * w;
            m_vBlend.z += (pos.z - m_vBlend.z) * w;
        }
    }
    ModelNode* pNode = m_Model.Nodes()[iNode];
    LTMatrix local, tmp, rel;
    mat_FromQuat(&local, m_rBlend, (pNode->m_Flags & 2) ? pNode->m_vOffset : m_vBlend);
    mat_Mul(&tmp, *pParent, local);
    // The animation owner's per-node relation transform.
    CModelXform* pRel = &(*(CModelXform**)((uint8_t*)m_pAnimOwner + 4))[iNode];
    mat_FromQuat(&rel, pRel->m_Rot, pRel->m_Pos);
    LTMatrix* pOut = &m_pOut[iNode];
    mat_Mul(pOut, tmp, rel);
    if (m_pPre && iNode < 256)
    {
        m_pPre[iNode].x = pOut->m[0][3];
        m_pPre[iNode].y = pOut->m[1][3];
        m_pPre[iNode].z = pOut->m[2][3];
    }
    if (m_pTM->m_NodeControlFn)
        m_pTM->m_NodeControlFn(m_pTM->m_hObject, iNode, pOut, m_pTM->m_pNodeControlData);
    for (uint32_t c = 0; c < pNode->m_nChildren; c++)
        if (pNode->m_pChildren[c])
            ProcessNode(pNode->m_pChildren[c]->m_iNode, pOut, nDepth + 1);
}

// ---- lighting (docs/objects.md II.5) -------------------------------------------

struct ModelLight {
    LTVector m_Pos;                     // model space
    LTVector m_Dir;                     // normalised m_Pos
    float    m_R2, m_InvR2;
    LTVector m_Color;                   // 0..255
};

struct ModelHookData {                  // ltbasedefs.h
    LTObject* m_hObject;
    uint32_t  m_Flags;
    uint32_t  m_ObjectFlags;
    LTVector* m_LightAdd;
    LTVector* m_ObjectColor;
};
typedef void (*ModelHookFn)(ModelHookData* pData, void* pUser);
#define MHF_USETEXTURE 1

struct ModelLighting {
    LTVector m_Ambient;                 // 0..255
    LTVector m_DirLight;                // towards the sun, model space
    float    m_fDirAmt;                 // how much of the model sees it, 0..1
    LTVector m_DirColor;                // 0..255
    LTVector m_Scale;                   // colour scale (0..1, x2 under Saturate)
    LTVector m_Add;                     // 0..255
    ModelLight m_Lights[16];
    int      m_nLights;
    bool     m_bNoLight;
    bool     m_bTexture;
    uint32_t m_Flags;                   // the object flags after the hook
};

// The world's static lights near a model (d3d.ren's 0x10019a70, a
// FindObjectsInBox callback): within reach of the model's sphere, and for
// a spot light inside its cone, coloured from the centre's colour to the
// edge's.
struct StaticLightCtx {
    ModelLighting*  m_pL;
    const LTMatrix* m_pW2M;
    LTVector        m_Pos;
    float           m_fVis;
    int             m_nMax;
};

static void mr_StaticLightCB(void* pObj, void* pUser)
{
    const StaticLight* S = (const StaticLight*)pObj;
    StaticLightCtx* c = (StaticLightCtx*)pUser;
    ModelLighting* pL = c->m_pL;
    if (pL->m_nLights >= c->m_nMax || S->m_fRadius <= 0.0f)
        return;
    float dx = c->m_Pos.x - S->m_Pos.x, dy = c->m_Pos.y - S->m_Pos.y, dz = c->m_Pos.z - S->m_Pos.z;
    float fDist = sqrtf(dx * dx + dy * dy + dz * dz);
    if (fDist - c->m_fVis >= S->m_fRadius)
        return;
    LTVector col = S->m_Color;
    if (S->m_fCone > -1.0f && S->m_fCone < 1.0f && fDist != 0.0f)
    {
        float fDot = (S->m_Dir.x * dx + S->m_Dir.y * dy + S->m_Dir.z * dz) / fDist;
        if (fDot < S->m_fCone)
            return;
        float t = (1.0f - (0.5f * fDot + 0.5f)) / (1.0f - (0.5f * S->m_fCone + 0.5f));
        col.x = col.x * (1.0f - t) + S->m_OuterColor.x * t;
        col.y = col.y * (1.0f - t) + S->m_OuterColor.y * t;
        col.z = col.z * (1.0f - t) + S->m_OuterColor.z * t;
    }
    ModelLight& L = pL->m_Lights[pL->m_nLights++];
    L.m_Pos = mat_Apply(*c->m_pW2M, S->m_Pos);
    float len = sqrtf(L.m_Pos.x * L.m_Pos.x + L.m_Pos.y * L.m_Pos.y + L.m_Pos.z * L.m_Pos.z);
    float inv = len > 0.0f ? 1.0f / len : 0.0f;
    L.m_Dir.x = L.m_Pos.x * inv; L.m_Dir.y = L.m_Pos.y * inv; L.m_Dir.z = L.m_Pos.z * inv;
    L.m_R2 = S->m_fRadius * S->m_fRadius;
    L.m_InvR2 = 1.0f / L.m_R2;
    L.m_Color = col;
}

// d3d.ren's 0x1001bae4 (GetDirLightAmount): a ray twice the world's size
// towards the sun. With a variance, the model's two edges across the sun are
// tested, and where they disagree the boundary is bisected down to it.
static float mr_SunAmount(LTObject* pInst, const LTVector& vPos, const LTMatrix& world, float fVar)
{
    const LTVector& vDir = g.pStruct->m_GlobalLightDir;
    float k = mr_WorldSize() * -2.0f;
    LTVector vRay = { vDir.x * k, vDir.y * k, vDir.z * k };
    if (fVar == 0.0f)
        return mr_SeesSky(vPos, vRay) ? 1.0f : 0.0f;
    LTVector vRight = { world.m[0][0], world.m[1][0], world.m[2][0] };
    float r = pInst->m_Radius;
    // vDir.Cross(vRight), which in LithTech is vRight x vDir.
    LTVector vPerp = { (vRight.y * vDir.z - vRight.z * vDir.y) * r,
                       (vRight.z * vDir.x - vRight.x * vDir.z) * r,
                       (vRight.x * vDir.y - vRight.y * vDir.x) * r };
    LTVector vHi = { vPos.x + vPerp.x, vPos.y + vPerp.y, vPos.z + vPerp.z };
    LTVector vLo = { vPos.x - vPerp.x, vPos.y - vPerp.y, vPos.z - vPerp.z };
    bool bHi = mr_SeesSky(vHi, vRay), bLo = mr_SeesSky(vLo, vRay);
    if (bHi == bLo)
        return bHi ? 1.0f : 0.0f;
    float fStep = 1.0f, fHi = 1.0f, fLo = -1.0f, fResult = 1.0f;
    while (fStep > fVar && bLo != bHi)
    {
        float fMid = (fLo + fHi) * 0.5f;
        LTVector vTest = { vPos.x + vPerp.x * fMid, vPos.y + vPerp.y * fMid, vPos.z + vPerp.z * fMid };
        bool bHit = mr_SeesSky(vTest, vRay);
        fStep *= 0.5f;
        if (!bHit)
            fResult -= fStep;
        if (bHit == bHi)
        {
            fHi = fMid;
            bHi = bHit;
        }
        else
        {
            fLo = fMid;
            bLo = bHit;
        }
    }
    return fResult;
}

// What lights there are at a place: the world's, and the frame's.
static void mr_GatherLights(const LTMatrix& W2M, const LTVector& vPos, float fVis, ModelLighting* pL)
{
    float amb[3];
    mr_LightGridSample(vPos, amb);
    pL->m_Ambient.x = amb[0];
    pL->m_Ambient.y = amb[1];
    pL->m_Ambient.z = amb[2];

    // The frame's visible dynamic lights within reach, into model space.
    MRObjList* pLights = mr_ObjList(VS_LIGHTS);
    int nMax = cvi(CV_MaxModelLights);
    if (nMax > 16) nMax = 16;
    for (uint32_t i = 0; i < pLights->m_nObjects && pL->m_nLights < nMax; i++)
    {
        LTObject* pLight = pLights->m_pObjects[i];
        if ((pLight->m_Flags & 0x20 /* FLAG_ONLYLIGHTWORLD */) || !cvi(CV_DynamicLight))
            continue;
        float r = rd<float>(pLight, 0x1a8);
        LTVector d = { pLight->m_Pos.x - vPos.x, pLight->m_Pos.y - vPos.y, pLight->m_Pos.z - vPos.z };
        if (sqrtf(d.x * d.x + d.y * d.y + d.z * d.z) - fVis >= r || r <= 0.0f)
            continue;
        ModelLight& L = pL->m_Lights[pL->m_nLights++];
        L.m_Pos = mat_Apply(W2M, pLight->m_Pos);
        float len = sqrtf(L.m_Pos.x * L.m_Pos.x + L.m_Pos.y * L.m_Pos.y + L.m_Pos.z * L.m_Pos.z);
        float inv = len > 0.0f ? 1.0f / len : 0.0f;
        L.m_Dir.x = L.m_Pos.x * inv; L.m_Dir.y = L.m_Pos.y * inv; L.m_Dir.z = L.m_Pos.z * inv;
        L.m_R2 = r * r;
        L.m_InvR2 = 1.0f / L.m_R2;
        L.m_Color.x = pLight->m_ColorR;
        L.m_Color.y = pLight->m_ColorG;
        L.m_Color.z = pLight->m_ColorB;
    }

    // Then the world's static lights, from the world tree.
    MainWorld* pWorld = g_Frame.m_pContext ? g_Frame.m_pContext->m_pWorld : NULL;
    if (pL->m_nLights < nMax && pWorld)
    {
        StaticLightCtx ctx = { pL, &W2M, vPos, fVis, nMax };
        FindObjInfo info;
        memset(&info, 0, sizeof(info));
        info.m_iObjArray = 1;
        info.m_Min.x = vPos.x - fVis; info.m_Min.y = vPos.y - fVis; info.m_Min.z = vPos.z - fVis;
        info.m_Max.x = vPos.x + fVis; info.m_Max.y = vPos.y + fVis; info.m_Max.z = vPos.z + fVis;
        info.m_CB = mr_StaticLightCB;
        info.m_pUser = &ctx;
        mw_FindObjectsInBox(pWorld, &info);
    }
}

// world places the model; normWorld (world, or the NormalRef node's frame)
// is what the lights and the sun are brought into the vertices' space with.
static void mr_SetupModelLight(LTObject* pInst, const ModelView& model, const LTMatrix& world,
                                const LTMatrix& normWorld, ModelLighting* pL)
{
    SceneDesc* pScene = g_Frame.m_pScene;
    pL->m_Scale.x = pInst->m_ColorR;
    pL->m_Scale.y = pInst->m_ColorG;
    pL->m_Scale.z = pInst->m_ColorB;
    pL->m_Add = pScene->m_ModelAdd;
    pL->m_Flags = pInst->m_Flags;
    pL->m_bTexture = true;
    if (pScene->m_ModelHookFn)
    {
        ModelHookData d;
        d.m_hObject = pInst;
        d.m_Flags = MHF_USETEXTURE;
        d.m_ObjectFlags = pInst->m_Flags;
        d.m_LightAdd = &pL->m_Add;
        d.m_ObjectColor = &pL->m_Scale;
        ((ModelHookFn)pScene->m_ModelHookFn)(&d, pScene->m_ModelHookUser);
        pL->m_Flags = d.m_ObjectFlags;
        pL->m_bTexture = (d.m_Flags & MHF_USETEXTURE) != 0;
    }
    float k = 1.0f / 255.0f;
    if (cvi(CV_Saturate))
        k *= cvf(CV_ModelSaturation);
    pL->m_Scale.x *= k;
    pL->m_Scale.y *= k;
    pL->m_Scale.z *= k;
    pL->m_nLights = 0;
    pL->m_fDirAmt = 0.0f;
    pL->m_DirLight.x = pL->m_DirLight.y = pL->m_DirLight.z = 0.0f;
    pL->m_bNoLight = (pL->m_Flags & FLAG_NOLIGHT) != 0;
    if (pL->m_bNoLight)
    {
        pL->m_Ambient.x = pL->m_Ambient.y = pL->m_Ambient.z = 255.0f;
        return;
    }
    LTVector vPos = { world.m[0][3], world.m[1][3], world.m[2][3] };
    LTMatrix W2M;
    mr_InverseAffine(&W2M, normWorld);

    // The sun (RenderStruct m_GlobalLightDir, m_GlobalLightColor): how much
    // of the model sees the sky towards it, kept on the instance (+0x238
    // where it was worked out, +0x244 the amount, -1 until then) and worked
    // out again only for a FLAG2_DYNAMICDIRLIGHT model that has moved.
    const LTVector& vSunDir = g.pStruct->m_GlobalLightDir;
    pL->m_DirColor = g.pStruct->m_GlobalLightColor;
    if (g_Frame.m_pContext && cvi(CV_ModelApplySun) &&
        (pL->m_DirColor.x != 0.0f || pL->m_DirColor.y != 0.0f || pL->m_DirColor.z != 0.0f))
    {
        LTVector* pCachePos = (LTVector*)((uint8_t*)pInst + 0x238);
        float* pCacheAmt = (float*)((uint8_t*)pInst + 0x244);
        float fVar = cvf(CV_ModelSunVariance), fEps = 0.001f + fVar;
        if (*pCacheAmt < 0.0f ||
            ((pInst->m_Flags2 & FLAG2_DYNAMICDIRLIGHT) &&
             (fabsf(vPos.x - pCachePos->x) > fEps || fabsf(vPos.y - pCachePos->y) > fEps ||
              fabsf(vPos.z - pCachePos->z) > fEps)))
        {
            *pCachePos = vPos;
            *pCacheAmt = mr_SunAmount(pInst, vPos, world, fVar);
        }
        pL->m_fDirAmt = *pCacheAmt;
        pL->m_DirLight.x = -(W2M.m[0][0] * vSunDir.x + W2M.m[0][1] * vSunDir.y + W2M.m[0][2] * vSunDir.z);
        pL->m_DirLight.y = -(W2M.m[1][0] * vSunDir.x + W2M.m[1][1] * vSunDir.y + W2M.m[1][2] * vSunDir.z);
        pL->m_DirLight.z = -(W2M.m[2][0] * vSunDir.x + W2M.m[2][1] * vSunDir.y + W2M.m[2][2] * vSunDir.z);
    }
    mr_GatherLights(W2M, vPos, model.VisRadius(), pL);
}

// SetupSkeletalVerts' vertex colour: bind-pose position and normal against
// the model-space lights.
static inline void mr_LightVertex(const ModelLighting& L, const ModelVert& v, uint8_t nAlpha, uint8_t* pOut)
{
    LTVector c = L.m_Ambient;
    float d = (v.m_Normal.x * L.m_DirLight.x + v.m_Normal.y * L.m_DirLight.y +
               v.m_Normal.z * L.m_DirLight.z) * L.m_fDirAmt;
    if (d > 0.0f)
    {
        c.x += d * (L.m_DirColor.x - c.x);
        c.y += d * (L.m_DirColor.y - c.y);
        c.z += d * (L.m_DirColor.z - c.z);
    }
    for (int i = 0; i < L.m_nLights; i++)
    {
        const ModelLight& l = L.m_Lights[i];
        float ndl = v.m_Normal.x * l.m_Dir.x + v.m_Normal.y * l.m_Dir.y + v.m_Normal.z * l.m_Dir.z;
        if (ndl <= 0.0f)
            continue;
        float dx = v.m_Vec.x - l.m_Pos.x, dy = v.m_Vec.y - l.m_Pos.y, dz = v.m_Vec.z - l.m_Pos.z;
        float d2 = dx * dx + dy * dy + dz * dz;
        if (d2 >= l.m_R2)
            continue;
        float k = ndl * (1.0f - d2 * l.m_InvR2);
        c.x += l.m_Color.x * k;
        c.y += l.m_Color.y * k;
        c.z += l.m_Color.z * k;
    }
    float r = c.x * L.m_Scale.x + L.m_Add.x, gg = c.y * L.m_Scale.y + L.m_Add.y, b = c.z * L.m_Scale.z + L.m_Add.z;
    pOut[0] = (uint8_t)(r > 255.0f ? 255 : r < 0.0f ? 0 : r);
    pOut[1] = (uint8_t)(gg > 255.0f ? 255 : gg < 0.0f ? 0 : gg);
    pOut[2] = (uint8_t)(b > 255.0f ? 255 : b < 0.0f ? 0 : b);
    pOut[3] = nAlpha;
}

// ---- drawing --------------------------------------------------------------------

static PieceLOD* mr_GetLOD(ModelPiece* p, uint32_t i)
{
    if (i == 0)
        return p;
    return i - 1 < p->m_nLODs ? &p->m_pLODs[i - 1] : NULL;
}

// SelectLOD: the last level whose distance the model is beyond.
static uint32_t mr_SelectLOD(const ModelView& model, float d)
{
    uint32_t n = model.nExtraLODs();
    const float* pDists = model.LODDists();
    int nOff = cvi(CV_ModelLODOffset);
    if (nOff && pDists)
    {
        uint32_t o = (uint32_t)(nOff > 0 ? nOff : -nOff);
        if (o > n) o = n;
        float f = o == 0 ? model.LODDist0() : pDists[o - 1];
        d += nOff > 0 ? f : -f;
    }
    uint32_t lod = 0;
    for (uint32_t i = 1; i <= n && pDists; i++)
        if (d > pDists[i - 1])
            lod = i;
    return lod;
}

static float* g_pSkinned;               // xyz per vertex of one piece
static uint8_t* g_pColors;              // rgba per vertex
static uint32_t g_nSkinAlloc;

static bool mr_ReserveVerts(uint32_t n)
{
    if (n <= g_nSkinAlloc)
        return true;
    float* p = (float*)realloc(g_pSkinned, n * 3 * sizeof(float));
    if (!p)
        return false;
    g_pSkinned = p;
    uint8_t* c = (uint8_t*)realloc(g_pColors, n * 4);
    if (!c)
        return false;
    g_pColors = c;
    g_nSkinAlloc = n;
    return true;
}

static LTMatrix* g_pNodeXforms;
static uint32_t g_nNodeAlloc;

#include "mr_gibs.h"
#include "mr_marks.h"
#include "mr_figure.h"
#include "mr_arms.h"
#include "mr_knife.h"

#ifdef NOLF_NATIVE
// M-P8-02: the arms of a weapon in the player's hand. The left one, with all
// that hangs on it, goes to where the left hand is; and of the forearms no
// more than cuffs are left, for nothing joins them to a body.
static void mr_MoveNodes(const ModelView& model, uint32_t iNode, const LTMatrix& T, int nDepth)
{
    if (nDepth > 64 || iNode >= model.nNodes())
        return;
    mat_Mul(&g_pNodeXforms[iNode], T, g_pNodeXforms[iNode]);
    ModelNode* pNode = model.Nodes()[iNode];
    for (uint32_t c = 0; c < pNode->m_nChildren; c++)
        if (pNode->m_pChildren[c])
            mr_MoveNodes(model, pNode->m_pChildren[c]->m_iNode, T, nDepth + 1);
}

static bool vec_Unit(float* v)
{
    float f = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    if (f < 1e-5f)
        return false;
    v[0] /= f; v[1] /= f; v[2] /= f;
    return true;
}

// Columns along the fingers, from the pointing to the little one, out of the
// palm; and the palm's middle.
static bool mr_HandAt(const int* pNodes, float fSide, uint32_t nNodes, float m[3][4])
{
    const VRGun& g = g_VRGun;
    float a[5][3];
    for (int i = 1; i < 5; i++)
    {
        if (pNodes[i] < 0 || (uint32_t)pNodes[i] >= nNodes)
            return false;
        for (int k = 0; k < 3; k++)
            a[i][k] = g_pNodeXforms[pNodes[i]].m[k][3];
    }
    float F[3], S[3], N[3];
    for (int k = 0; k < 3; k++)
    {
        F[k] = a[2][k] - a[1][k];
        S[k] = a[4][k] - a[3][k];
    }
    if (!vec_Unit(F))
        return false;
    float d = F[0] * S[0] + F[1] * S[1] + F[2] * S[2];
    for (int k = 0; k < 3; k++)
        S[k] -= F[k] * d;
    if (!vec_Unit(S))
        return false;
    N[0] = F[1] * S[2] - F[2] * S[1];
    N[1] = F[2] * S[0] - F[0] * S[2];
    N[2] = F[0] * S[1] - F[1] * S[0];
    for (int k = 0; k < 3; k++)
    {
        m[k][0] = F[k]; m[k][1] = S[k]; m[k][2] = N[k];
        // (what the hand is around: out of the palm, and below the middle finger)
        m[k][3] = a[1][k] + F[k] * g.fPalm + (S[k] * 0.3f + N[k] * fSide * 0.35f) * g.fPalm;
    }
    return true;
}

static void mr_Cuff(int iArm, int iWrist, uint32_t nNodes)
{
    if (iArm < 0 || iWrist < 0 || (uint32_t)iArm >= nNodes || (uint32_t)iWrist >= nNodes || iArm == iWrist)
        return;
    LTMatrix& A = g_pNodeXforms[iArm];
    const LTMatrix& W = g_pNodeXforms[iWrist];
    float w[3] = { W.m[0][3], W.m[1][3], W.m[2][3] };
    float d[3] = { w[0] - A.m[0][3], w[1] - A.m[1][3], w[2] - A.m[2][3] };
    if (!vec_Unit(d))
        return;
    const float fThin = 0.72f;          // (a sleeve is wide at its end)
    LTMatrix C;
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < 4; c++)
            C.m[r][c] = r == c ? 1.0f : 0.0f;
    for (int r = 0; r < 3; r++)
    {
        for (int c = 0; c < 3; c++)
            C.m[r][c] = (r == c ? fThin : 0.0f) + (g_VRGun.fCuff - fThin) * d[r] * d[c];
        C.m[r][3] = w[r];
        for (int c = 0; c < 3; c++)
            C.m[r][3] -= C.m[r][c] * w[c];
    }
    mat_Mul(&A, C, A);
}

// Of a weapon that was let go of only the hands are left: every joint that is
// not an arm's is drawn together to a point.
static bool mr_HasNode(ModelNode* pNode, uint32_t iNode, int nDepth)
{
    if (!pNode || nDepth > 64)
        return false;
    if (pNode->m_iNode == (int32_t)iNode)
        return true;
    for (uint32_t c = 0; c < pNode->m_nChildren; c++)
        if (mr_HasNode(pNode->m_pChildren[c], iNode, nDepth + 1))
            return true;
    return false;
}
static void mr_MarkNodes(ModelNode* pNode, uint8_t* pMarks, uint32_t nNodes, int nDepth)
{
    if (!pNode || nDepth > 64 || (uint32_t)pNode->m_iNode >= nNodes)
        return;
    pMarks[pNode->m_iNode] = 1;
    for (uint32_t c = 0; c < pNode->m_nChildren; c++)
        mr_MarkNodes(pNode->m_pChildren[c], pMarks, nNodes, nDepth + 1);
}
// (or, bNone, all but them)
static void mr_OnlyHands(const ModelView& model, uint32_t nNodes, const int* pWrists, bool bNone)
{
    uint8_t Marks[256];
    ModelNode* pRoot = nNodes && nNodes <= 256 ? model.Nodes()[0] : NULL;
    if (!pRoot)
        return;
    memset(Marks, 0, sizeof(Marks));
    for (int i = 0; i < 2; i++)
        for (uint32_t c = 0; pWrists[i] >= 0 && c < pRoot->m_nChildren; c++)
            if (mr_HasNode(pRoot->m_pChildren[c], (uint32_t)pWrists[i], 0))
                mr_MarkNodes(pRoot->m_pChildren[c], Marks, nNodes, 0);
    for (uint32_t n = 0; n < nNodes; n++)
        if ((Marks[n] != 0) == bNone)
            for (int r = 0; r < 3; r++)
            {
                for (int c = 0; c < 3; c++)
                    g_pNodeXforms[n].m[r][c] = 0.0f;
                if (bNone)              // (all at one point: nothing is spanned between them)
                    g_pNodeXforms[n].m[r][3] = g_pNodeXforms[0].m[r][3];
            }
}

// One hand, with all that hangs on it, to where it is: pTo, a share of the way.
static void mr_PutHand(const ModelView& model, uint32_t nNodes, const int* pNodes, float fSide, const float* pTo, float fShare)
{
    const VRGun& g = g_VRGun;
    float h[3][4];
    if (fShare <= 0.0f || pNodes[0] < 0 || !mr_HandAt(pNodes, fSide, nNodes, h))
        return;
    // the place asked for, in the model's space
    LTMatrix Inv;
    mr_InverseAffine(&Inv, g_Frame.m_HandWorld);
    float t[3][4];
    for (int r = 0; r < 3; r++)
        for (int c = 0; c < 4; c++)
            t[r][c] = Inv.m[r][0] * pTo[c] + Inv.m[r][1] * pTo[4 + c] + Inv.m[r][2] * pTo[8 + c] +
                      (c == 3 ? Inv.m[r][3] : 0.0f);
    // on its way between the weapon and there: its axes mixed and squared again
    float F[3], S[3], N[3], P[3], f = fShare;
    for (int k = 0; k < 3; k++)
    {
        F[k] = h[k][0] * (1.0f - f) + t[k][0] * g.fScale * f;
        S[k] = h[k][1] * (1.0f - f) + t[k][1] * g.fScale * f;
        P[k] = h[k][3] * (1.0f - f) + t[k][3] * f;
    }
    if (!vec_Unit(F))
        return;
    float d = F[0] * S[0] + F[1] * S[1] + F[2] * S[2];
    for (int k = 0; k < 3; k++)
        S[k] -= F[k] * d;
    if (!vec_Unit(S))
        return;
    N[0] = F[1] * S[2] - F[2] * S[1];
    N[1] = F[2] * S[0] - F[0] * S[2];
    N[2] = F[0] * S[1] - F[1] * S[0];
    LTMatrix T;
    memset(&T, 0, sizeof(T));
    T.m[3][3] = 1.0f;
    for (int r = 0; r < 3; r++)
    {
        for (int c = 0; c < 3; c++)
            T.m[r][c] = F[r] * h[c][0] + S[r] * h[c][1] + N[r] * h[c][2];
        T.m[r][3] = P[r] - (T.m[r][0] * h[0][3] + T.m[r][1] * h[1][3] + T.m[r][2] * h[2][3]);
    }
    mr_MoveNodes(model, (uint32_t)pNodes[0], T, 0);
}

// M-P8-24: the fingers of an empty hand.  Every hand of the game's has the same
// joints: of the wrist hang a thumb with three and four fingers with four, the
// first of those in the palm.  They are turned from however the animation has
// them to where an open hand's or a fist's are.
static void mr_TurnAt(const ModelView& model, uint32_t iNode, const float* k, float fAngle)
{
    const float c = cosf(fAngle), s = sinf(fAngle), v = 1.0f - c;
    const LTMatrix& J = g_pNodeXforms[iNode];
    LTMatrix T;
    memset(&T, 0, sizeof(T));
    T.m[0][0] = c + k[0] * k[0] * v;        T.m[0][1] = k[0] * k[1] * v - k[2] * s; T.m[0][2] = k[0] * k[2] * v + k[1] * s;
    T.m[1][0] = k[1] * k[0] * v + k[2] * s; T.m[1][1] = c + k[1] * k[1] * v;        T.m[1][2] = k[1] * k[2] * v - k[0] * s;
    T.m[2][0] = k[2] * k[0] * v - k[1] * s; T.m[2][1] = k[2] * k[1] * v + k[0] * s; T.m[2][2] = c + k[2] * k[2] * v;
    T.m[3][3] = 1.0f;
    for (int r = 0; r < 3; r++)
        T.m[r][3] = J.m[r][3] - (T.m[r][0] * J.m[0][3] + T.m[r][1] * J.m[1][3] + T.m[r][2] * J.m[2][3]);
    mr_MoveNodes(model, iNode, T, 0);
}
// Which way the bone from this joint to the next goes; the last one's as it lies in the one before
static bool mr_Bone(const int* pJoints, int nJoints, int i, float* v)
{
    const bool bLast = i == nJoints - 1;
    const LTMatrix& A = g_pNodeXforms[pJoints[bLast ? i - 1 : i]];
    const LTMatrix& B = g_pNodeXforms[pJoints[bLast ? i : i + 1]];
    for (int k = 0; k < 3; k++)
        v[k] = B.m[k][3] - A.m[k][3];
    if (bLast)
    {
        float l[3];
        for (int k = 0; k < 3; k++)
            l[k] = A.m[0][k] * v[0] + A.m[1][k] * v[1] + A.m[2][k] * v[2];
        for (int k = 0; k < 3; k++)
            v[k] = B.m[k][0] * l[0] + B.m[k][1] * l[1] + B.m[k][2] * l[2];
    }
    return vec_Unit(v);
}
static void mr_Fingers(const ModelView& model, uint32_t nNodes, const int* pNodes, float fSide, float fFist, float fCounts, bool bPoints)
{
    // degrees from along the hand into the palm: the open hand's, the fist's
    static const float s_Open[3] = { 10.0f, 28.0f, 42.0f }, s_Fist[3] = { 78.0f, 172.0f, 238.0f };
    // the thumb's bones: along the hand, to the little finger, out of the palm
    static const float s_ThumbOpen[3][3] = { { 0.82f, -0.46f, 0.34f }, { 0.80f, -0.42f, 0.42f }, { 0.80f, -0.36f, 0.48f } };
    static const float s_ThumbFist[3][3] = { { 0.68f, 0.16f, 0.71f }, { 0.76f, 0.34f, 0.55f }, { 0.24f, 0.96f, 0.14f } };
    float h[3][4];
    if (fCounts <= 0.0f || pNodes[1] < 0 || (uint32_t)pNodes[1] >= nNodes || !mr_HandAt(pNodes, fSide, nNodes, h))
        return;
    ModelNode* pWrist = model.Nodes()[pNodes[1]];
    for (uint32_t c = 0; c < pWrist->m_nChildren; c++)
    {
        int a[4], n = 0;
        for (ModelNode* p = pWrist->m_pChildren[c]; p && (uint32_t)p->m_iNode < nNodes; p = p->m_nChildren ? p->m_pChildren[0] : NULL)
        {
            if (n < 4)
                a[n] = p->m_iNode;
            n++;
        }
        if (n != 3 && n != 4)
            continue;
        const float f = bPoints && a[0] == pNodes[3] ? 0.0f : fFist;
        for (int i = n - 3; i < n; i++)
        {
            const int w = i - (n - 3);
            float v[3], k[3], fTurn;
            if (!mr_Bone(a, n, i, v))
                break;
            if (n == 4)
            {
                float x = v[0] * h[0][0] + v[1] * h[1][0] + v[2] * h[2][0];
                float z = (v[0] * h[0][2] + v[1] * h[1][2] + v[2] * h[2][2]) * fSide;
                float fIs = atan2f(z, x), fTo = (s_Open[w] + (s_Fist[w] - s_Open[w]) * f) / 57.29578f;
                if (fIs < -1.0f)            // (bent past straight down)
                    fIs += 6.2831853f;
                fTurn = (fTo - fIs) * fCounts;
                // (about what goes from the pointing to the little finger: F to N is against S)
                for (int r = 0; r < 3; r++)
                    k[r] = -h[r][1] * fSide;
            }
            else
            {
                float t[3], u[3];
                for (int r = 0; r < 3; r++)
                    t[r] = s_ThumbOpen[w][r] + (s_ThumbFist[w][r] - s_ThumbOpen[w][r]) * f;
                for (int r = 0; r < 3; r++)
                    u[r] = h[r][0] * t[0] + h[r][1] * t[1] + h[r][2] * fSide * t[2];
                if (!vec_Unit(u))
                    break;
                k[0] = v[1] * u[2] - v[2] * u[1];
                k[1] = v[2] * u[0] - v[0] * u[2];
                k[2] = v[0] * u[1] - v[1] * u[0];
                float d = v[0] * u[0] + v[1] * u[1] + v[2] * u[2];
                fTurn = acosf(d > 1.0f ? 1.0f : d < -1.0f ? -1.0f : d) * fCounts;
                if (!vec_Unit(k))
                    continue;
            }
            mr_TurnAt(model, (uint32_t)a[i], k, fTurn);
        }
    }
}

// The end of the right hand: the middle of what is farthest along its fingers,
// of all that hangs on its wrist
static struct { bool bOn; uint8_t Marks[256]; float F[3], fMost; uint32_t n; float At[600][3], f[600]; } s_Tip;
static void mr_TipBegin(const ModelView& model, uint32_t nNodes)
{
    const VRGun& g = g_VRGun;
    float h[3][4];
    s_Tip.bOn = false;
    const int* pHand = g.bMirror ? g.nLeft : g.nRight;
    if (g.nTip || g_Frame.m_fScope > 0.0f || nNodes > 256 || pHand[1] < 0 || (uint32_t)pHand[1] >= nNodes ||
        !mr_HandAt(pHand, g.bMirror ? 1.0f : -1.0f, nNodes, h))
        return;
    memset(s_Tip.Marks, 0, sizeof(s_Tip.Marks));
    mr_MarkNodes(model.Nodes()[pHand[1]], s_Tip.Marks, nNodes, 0);
    for (int k = 0; k < 3; k++)
        s_Tip.F[k] = h[k][0];
    s_Tip.fMost = -1e9f;
    s_Tip.n = 0;
    s_Tip.bOn = true;
}
static void mr_TipVert(const ModelVert& v, const float* p)
{
    if (!v.m_nWeights || v.m_Weights[0].m_iNode >= 256 || !s_Tip.Marks[v.m_Weights[0].m_iNode])
        return;
    float f = p[0] * s_Tip.F[0] + p[1] * s_Tip.F[1] + p[2] * s_Tip.F[2];
    if (f < s_Tip.fMost - 0.04f || s_Tip.n >= 600)
        return;
    if (f > s_Tip.fMost)
        s_Tip.fMost = f;
    s_Tip.f[s_Tip.n] = f;
    memcpy(s_Tip.At[s_Tip.n++], p, 12);
}
static void mr_TipEnd(void)
{
    float a[3] = { 0, 0, 0 }, w[3];
    int n = 0;
    s_Tip.bOn = false;
    for (uint32_t i = 0; i < s_Tip.n; i++)
        if (s_Tip.f[i] >= s_Tip.fMost - 0.04f)
        {
            for (int k = 0; k < 3; k++)
                a[k] += s_Tip.At[i][k];
            n++;
        }
    if (!n)
        return;
    const LTMatrix& W = g_Frame.m_HandWorld;
    for (int r = 0; r < 3; r++)
        w[r] = (W.m[r][0] * a[0] + W.m[r][1] * a[1] + W.m[r][2] * a[2]) / n + W.m[r][3];
    rd_VRTip(w);
}

// M-P8-39: hands that nobody was meant to see so.  On the P38 the tip of the right thumb
// and that of a finger are one and the same point, which hangs on both: they touch there,
// round the handle, and when she lets go it was drawn out from the one to the other.  It
// is the finger's from now on, and the thumb's triangles take the next one of its own
static int mr_Finger(int i) { return i < 1 || i > 19 ? 0 : i < 4 ? 1 : i / 4 + 1; }      // of the joints from the wrist on
static void mr_PartFingers(const PieceLOD* L, int nWrist)
{
    for (uint32_t v = 0; v < L->m_nVerts; v++)
    {
        ModelVert& V = L->m_Verts[v];
        if (V.m_nWeights != 2 || V.m_Weights[0].m_Vec[3] < 0.9f || V.m_Weights[1].m_Vec[3] < 0.9f)
            continue;
        const int nOff = (int)V.m_Weights[0].m_iNode - nWrist, a = mr_Finger(nOff), k_ = mr_Finger((int)V.m_Weights[1].m_iNode - nWrist);
        if (!a || !k_ || a == k_)
            continue;
        // the nearest that is the first one's alone
        int   nNext = -1;
        float fNext = 1e9f;
        for (uint32_t w = 0; w < L->m_nVerts; w++)
        {
            const ModelVert& W = L->m_Verts[w];
            if (w == v || W.m_nWeights != 1 || (int)W.m_Weights[0].m_iNode - nWrist != nOff)
                continue;
            float d = 0.0f;
            for (int k = 0; k < 3; k++)
                d += (W.m_Weights[0].m_Vec[k] - V.m_Weights[0].m_Vec[k]) * (W.m_Weights[0].m_Vec[k] - V.m_Weights[0].m_Vec[k]);
            if (d < fNext)
                fNext = d, nNext = (int)w;
        }
        if (nNext < 0)
            continue;
        for (uint32_t t = 0; t < L->m_nTris; t++)
        {
            uint16_t* p = L->m_Tris[t].m_Indices;
            int n = 0, nAt = -1;
            for (int k = 0; k < 3; k++)
            {
                const ModelVert& W = L->m_Verts[p[k]];
                if (p[k] == v)
                    nAt = k;
                else if (W.m_nWeights)
                    n += mr_Finger((int)W.m_Weights[0].m_iNode - nWrist) == a;
            }
            if (nAt >= 0 && n)
                p[nAt] = (uint16_t)nNext;
        }
        V.m_Weights[0] = V.m_Weights[1];
        V.m_nWeights = 1;
    }
}

// ..and the coin's left hand hangs on its joints as they never were, and was in shreds.
// Both hands are the same shape, the one the other's image in a mirror, point for point:
// it is made anew out of the right one
static void mr_MendHands(const ModelView& model, uint32_t nNodes)
{
    enum { MOST = 400 };
    static const void* s_apDone[64];
    static uint32_t s_nDone;
    static ModelVert* s_ap[2][MOST];
    const VRGun& g = g_VRGun;
    for (int i = 0; i < 64; i++)
        if (s_apDone[i] == model.m_p)
            return;
    s_apDone[s_nDone++ % 64] = model.m_p;
    const int aW[2] = { g.nLeft[1], g.nRight[1] };
    if (aW[0] < 1 || aW[1] < 1 || (uint32_t)aW[0] + 21 > nNodes || (uint32_t)aW[1] + 21 > nNodes || abs(aW[0] - aW[1]) < 22)
        return;
    int   n[2] = { 0, 0 };
    float fFar = 0.0f;
    for (uint32_t q = 0; q < model.nPieces(); q++)
    {
        const PieceLOD* L = model.Pieces()[q];
        for (int h = 0; L && h < 2; h++)
            mr_PartFingers(L, aW[h]);
        for (uint32_t v = 0; L && v < L->m_nVerts; v++)
        {
            ModelVert& V = L->m_Verts[v];
            const int i = V.m_nWeights ? (int)V.m_Weights[0].m_iNode : -1;
            for (int h = 0; h < 2; h++)
                if (i >= aW[h] - 1 && i < aW[h] + 21)
                {
                    if (n[h] == MOST)
                        return;
                    s_ap[h][n[h]++] = &V;
                    const float* x = V.m_Weights[0].m_Vec;
                    if (!h && i > aW[0] && x[3] > 0.3f)
                        fFar = __max(fFar, sqrtf(x[0] * x[0] + x[1] * x[1] + x[2] * x[2]) / x[3]);
                }
        }
    }
    // (a finger's joint is a few hundredths from what hangs on it)
    if (n[0] != n[1] || n[0] < 100 || fFar < 0.8f)
        return;
    for (int k = 0; k < n[0]; k++)
    {
        const ModelVert &A = *s_ap[0][k], &B = *s_ap[1][k];
        if (A.m_nWeights != B.m_nWeights)
            return;
        for (int e = 0; e < (int)A.m_nWeights; e++)
            if ((int)A.m_Weights[e].m_iNode - aW[0] != (int)B.m_Weights[e].m_iNode - aW[1] || fabsf(A.m_Weights[e].m_Vec[3] - B.m_Weights[e].m_Vec[3]) > 0.02f)
                return;
    }
    for (int k = 0; k < n[0]; k++)
        for (int e = 0; e < (int)s_ap[0][k]->m_nWeights; e++)
        {
            float* x = s_ap[0][k]->m_Weights[e].m_Vec;
            memcpy(x, s_ap[1][k]->m_Weights[e].m_Vec, sizeof(s_ap[0][k]->m_Weights[e].m_Vec));
            x[2] *= -1.0f;
        }
}

static void mr_PoseHands(const ModelView& model, uint32_t nNodes)
{
    const VRGun& g = g_VRGun;
    mr_MendHands(model, nNodes);
    for (int i = 0; i < g.nMoves && i < 4; i++)
        if ((uint32_t)g.Move[i].nNode < nNodes)         // M-P8-03
        {
            LTMatrix T;
            memset(&T, 0, sizeof(T));
            memcpy(&T, g.Move[i].M, sizeof(g.Move[i].M));
            T.m[3][3] = 1.0f;
            mr_MoveNodes(model, (uint32_t)g.Move[i].nNode, T, 0);
        }
    if (g.bEmpty)
    {
        const int Wrists[2] = { g.nLeft[1], g.nRight[1] };
        mr_OnlyHands(model, nNodes, Wrists, false);
    }
    mr_PutHand(model, nNodes, g.nLeft, 1.0f, g.Left, g.fLeft);
    mr_PutHand(model, nNodes, g.nRight, -1.0f, g.Right, g.fRight);
    // (while the panel is there, the hand that touches it points)
    float aPanel[9];
    const bool bPanel = rd_VRPanel(aPanel) != 0;
    mr_Fingers(model, nNodes, g.nLeft, 1.0f, g.fFist[0], g.fFingers[0], bPanel && g.bMirror);
    mr_Fingers(model, nNodes, g.nRight, -1.0f, g.fFist[1], g.fFingers[1], bPanel && !g.bMirror);
    float h[3][4];
        // (M-P8-19: in the mirror her left hand is the model's right one, and what is out of
    // that one's back is out of this one's palm)
    const int* pWatch = g.bMirror ? g.nRight : g.nLeft;
    const float fOut = g.bMirror ? -1.0f : 1.0f;
    // (M-P8-32: or it is on the hand that the other weapon has: mr_HoldSecond)
    const bool bHere = !(g.hSecond && g.bHeld2 && !g.bRight2);
    if (bHere)
        g_bLeftWrist = pWatch[0] >= 0 && mr_HandAt(pWatch, fOut, nNodes, h);
    if (bHere && g_bLeftWrist)
    {
        const LTMatrix& W = g_Frame.m_HandWorld;
        const LTMatrix& J = g_pNodeXforms[pWatch[1]];
        for (int r = 0; r < 3; r++)
        {
            g_LeftWrist[r] = W.m[r][0] * J.m[0][3] + W.m[r][1] * J.m[1][3] + W.m[r][2] * J.m[2][3] + W.m[r][3];
            for (int k = 0; k < 3; k++)
                g_LeftWrist[3 + k * 3 + r] = (W.m[r][0] * h[0][k] + W.m[r][1] * h[1][k] + W.m[r][2] * h[2][k]) / g.fScale * (k == 2 ? fOut : 1.0f);
        }
    }
    for (int i = 0; i < 2; i++)
    {
        const int nArm = i ? g.nRight[0] : g.nLeft[0];
        if (!(g.nGone & (1 << i)) || nArm < 0 || (uint32_t)nArm >= nNodes || nNodes > 256)
            continue;
        uint8_t Marks[256];
        memset(Marks, 0, sizeof(Marks));
        mr_MarkNodes(model.Nodes()[nArm], Marks, nNodes, 0);
        for (uint32_t n = 0; n < nNodes; n++)
            for (int r = 0; Marks[n] && r < 3; r++)
            {
                for (int c = 0; c < 3; c++)
                    g_pNodeXforms[n].m[r][c] = 0.0f;
                g_pNodeXforms[n].m[r][3] = g_pNodeXforms[nArm].m[r][3];
            }
    }
    if (g.fCuff < 1.0f)
    {
        mr_Cuff(g.nLeft[0], g.nLeft[1], nNodes);
        mr_Cuff(g.nRight[0], g.nRight[1], nNodes);
    }
}
#endif

#ifdef NOLF_NATIVE
// M-P8-32: the weapon in the left hand is held as the right one holds it: her
// right arm is on it, and all of it is the mirror's image. (What it is lit by too.)
static void mr_HoldSecond(const ModelView& model, uint32_t nNodes, LTMatrix* pLight)
{
    const VRGun& g = g_VRGun;
    const int aLeft[2] = { g.nSecond[0], -1 };
    mr_OnlyHands(model, nNodes, aLeft, true);
    if (g.bRight2)                      // M-P8-39: a right hand is one already
    {
        if (g.fCuff < 1.0f)
            mr_Cuff(g.nHeld2[0], g.nHeld2[1], nNodes);
        return;
    }
    LTMatrix R;
    memset(&R, 0, sizeof(R));
    R.m[3][3] = 1.0f;
    const float* n = g.Mirror;
    const float d = n[0] * g.MirrorAt[0] + n[1] * g.MirrorAt[1] + n[2] * g.MirrorAt[2];
    for (int r = 0; r < 3; r++)
    {
        for (int c = 0; c < 3; c++)
            R.m[r][c] = (r == c ? 1.0f : 0.0f) - 2.0f * n[r] * n[c];
        R.m[r][3] = 2.0f * d * n[r];
    }
    for (uint32_t i = 0; i < nNodes; i++)
        mat_Mul(&g_pNodeXforms[i], R, g_pNodeXforms[i]);
    mat_Mul(pLight, R, *pLight);
    // the watch goes with that hand
    float h[3][4];
    VRGun& w = g_VRGun;
    const float fPalm = w.fPalm;
    w.fPalm *= g.fScale;                // (these joints are in the world)
    g_bLeftWrist = g.nHeld2[0] >= 0 && mr_HandAt(g.nHeld2, -1.0f, nNodes, h);
    w.fPalm = fPalm;
    if (g_bLeftWrist)
    {
        const LTMatrix& J = g_pNodeXforms[g.nHeld2[1]];
        for (int r = 0; r < 3; r++)
        {
            g_LeftWrist[r] = J.m[r][3];
            for (int k = 0; k < 3; k++)
                g_LeftWrist[3 + k * 3 + r] = h[r][k];
        }
    }
    if (g.fCuff < 1.0f)
        mr_Cuff(g.nHeld2[0], g.nHeld2[1], nNodes);
}
#endif

static void mr_DrawModelWith(LTObject* pInst, bool bReallyClose)
{
    ModelView model = { rd<void*>(pInst, 0x1dc) };
    if (!model.m_p || !cvi(CV_DrawModels))
        return;
    uint32_t nAnims = model.nAnims();
    if (rd<uint16_t>(pInst, 0x1e0) >= nAnims || rd<uint16_t>(pInst, 0x1e8) >= nAnims)
        return;
    if (bReallyClose && !cvi(CV_DrawGuns))
        return;

    // The object's matrix: T * R * S (a really-close model is placed relative
    // to the camera).
    LTRotation q = pInst->m_Rotation;
    if (fabsf(q.x) > 100000.0f || fabsf(q.y) > 100000.0f || fabsf(q.z) > 100000.0f || fabsf(q.w) > 100000.0f)
    {
        q.x = q.y = q.z = 0.0f;
        q.w = 1.0f;
    }
    LTMatrix world;
    mat_FromQuat(&world, q, pInst->m_Pos);
    for (int r = 0; r < 3; r++)
    {
        world.m[r][0] *= pInst->m_Scale.x;
        world.m[r][1] *= pInst->m_Scale.y;
        world.m[r][2] *= pInst->m_Scale.z;
    }
#ifdef NOLF_NATIVE
    // M-P8-02: a muzzle flash, which is a model too, was made for farther away
    if (bReallyClose && mr_InHand(pInst))
    {
        uint32_t h = (uint32_t)(uintptr_t)pInst;
        if (g_VRGun.bEmpty && h != g_VRGun.hObj)
            return;
        if (h != g_VRGun.hObj && h != g_VRGun.hOn[0] && h != g_VRGun.hOn[1] && h != g_VRGun.hOn[2])
            for (int r = 0; r < 3; r++)
                for (int c = 0; c < 3; c++)
                    world.m[r][c] *= g_VRGun.fFlash;
    }
#endif
    const MRCamera& cam = g_Frame.m_Head;
    // A really-close model (the view model) lives in camera space: its node
    // matrices are made there (d3d.ren's base is the camera-space object
    // matrix, so the game's node-control callback sees them so) and it is
    // drawn with the camera-space view. Only its lighting needs it in the
    // world.
    LTMatrix lightWorld = world;
    LTMatrix camToWorld;
    if (bReallyClose)
    {
        for (int r = 0; r < 3; r++)
        {
            camToWorld.m[r][0] = cam.m_R[r][0];
            camToWorld.m[r][1] = cam.m_R[r][1];
            camToWorld.m[r][2] = cam.m_R[r][2];
        }
        camToWorld.m[0][3] = cam.m_Pos.x;
        camToWorld.m[1][3] = cam.m_Pos.y;
        camToWorld.m[2][3] = cam.m_Pos.z;
        camToWorld.m[3][0] = camToWorld.m[3][1] = camToWorld.m[3][2] = 0.0f;
        camToWorld.m[3][3] = 1.0f;
#ifdef NOLF_NATIVE
        // (without its size: the lights are found at its place)
        if (mr_InHand(pInst))
            for (int r = 0; r < 3; r++)
                for (int c = 0; c < 4; c++)
                    camToWorld.m[r][c] = g_Frame.m_HandWorld.m[r][c] / (c < 3 ? g_VRGun.fScale : 1.0f);
#endif
        mat_Mul(&lightWorld, camToWorld, world);
    }
    LTVector vPos = { lightWorld.m[0][3], lightWorld.m[1][3], lightWorld.m[2][3] };
    float fScale = fabsf(pInst->m_Scale.x);
    if (fabsf(pInst->m_Scale.y) > fScale) fScale = fabsf(pInst->m_Scale.y);
    if (fabsf(pInst->m_Scale.z) > fScale) fScale = fabsf(pInst->m_Scale.z);
    float fReach = model.Radius() * fScale;
#ifdef NOLF_SDL
    // M-P5-33: one that has come apart
    static LTVector s_aPre[256];
    bool bGibs = !bReallyClose && gib_Get(pInst, model.nNodes());
    if (bGibs)
        fReach += g_Gib.g.fReach;
#endif
    if (!bReallyClose && !mr_SphereVisible(vPos, fReach))
        return;

    // Node matrices in world space: the engine fills the time refs, our
    // transform maker does the rest.
    uint32_t nNodes = model.nNodes();
    if (!nNodes)
        return;
#ifdef NOLF_NATIVE
    const uint32_t nRoom = nNodes + FIG_SOFT;       // M-P6-20
#else
    const uint32_t nRoom = nNodes;
#endif
    if (nRoom > g_nNodeAlloc)
    {
        LTMatrix* p = (LTMatrix*)realloc(g_pNodeXforms, nRoom * sizeof(LTMatrix));
        if (!p)
            return;
        g_pNodeXforms = p;
        g_nNodeAlloc = nRoom;
    }
    TMHeader tm;
    memset(&tm, 0, sizeof(tm));
    ((*(SetupTMFn**)pInst)[0x38 / 4])(pInst, &tm);
    tm.m_hObject = pInst;
#ifdef NOLF_NATIVE
    // M-P8-16: a magazine that lies about: of its weapon only that joint
    static uint8_t s_aLitter[256];
    const bool bLitter = !bReallyClose && (pInst->m_UserFlags & 0xffff0000u) == VRGUN_LITTER && nNodes <= 256 &&
                         (pInst->m_UserFlags & 0xffffu) < nNodes;
    for (uint32_t i = 0; bLitter && i < tm.m_nTimeRefs && i < 8; i++)
    {
        AnimTimeRef& r = tm.m_TimeRefs[i];
        r.m_CurAnim = r.m_PrevAnim;
        r.m_PrevFrame = r.m_CurFrame = 0;
        r.m_Percent = 0.0f;
    }
    if (bReallyClose && g_VRGun.nStill > 0 && (uint32_t)g_VRGun.nStill <= nAnims && g_VRGun.hObj == (uint32_t)(uintptr_t)pInst && mr_InHand(pInst))
        for (uint32_t i = 0; i < tm.m_nTimeRefs && i < 8; i++)
        {
            AnimTimeRef& r = tm.m_TimeRefs[i];
            r.m_CurAnim = r.m_PrevAnim = (uint16_t)(g_VRGun.nStill - 1);
            r.m_PrevFrame = r.m_CurFrame = 0;
            r.m_Percent = 0.0f;
        }
#endif
    MRTransformMaker maker;
    memset(&maker, 0, sizeof(maker));
    maker.m_pTM = &tm;
    maker.m_pOut = g_pNodeXforms;
#ifdef NOLF_SDL
    if (bGibs)
        maker.m_pPre = s_aPre;
#endif
    if (!maker.Prepare() || maker.m_Model.m_p != model.m_p || !model.RootNode())
        return;
    maker.ProcessNode(model.RootNode()->m_iNode, &world, 0);
#ifdef NOLF_NATIVE
    bool bSecond = false;
    if (bReallyClose && g_VRGun.hObj == (uint32_t)(uintptr_t)pInst && mr_InHand(pInst))
    {
        mr_PoseHands(model, nNodes);
        mr_TipBegin(model, nNodes);
    }
    else if (g_VRGun.hSecond && g_VRGun.hSecond == (uint32_t)(uintptr_t)pInst)      // M-P8-15
    {
        if (g_VRGun.nSecondSwing >= 0 && (uint32_t)g_VRGun.nSecondSwing < nNodes)
        {
            LTMatrix T;
            memset(&T, 0, sizeof(T));
            memcpy(&T, g_VRGun.SecondSwing, sizeof(g_VRGun.SecondSwing));
            T.m[3][3] = 1.0f;
            mr_MoveNodes(model, (uint32_t)g_VRGun.nSecondSwing, T, 0);
        }
        if (g_VRGun.nSecondOut >= 0 && (uint32_t)g_VRGun.nSecondOut < nNodes && nNodes <= 256)  // M-P8-42: its magazine is out
        {
            uint8_t Marks[256];
            memset(Marks, 0, sizeof(Marks));
            mr_MarkNodes(model.Nodes()[g_VRGun.nSecondOut], Marks, nNodes, 0);
            for (uint32_t n = 0; n < nNodes; n++)
                for (int r = 0; Marks[n] && r < 3; r++)
                    for (int c = 0; c < 3; c++)
                        g_pNodeXforms[n].m[r][c] = 0.0f;
        }
        bSecond = g_VRGun.bHeld2 != 0;
        if (bSecond)
            mr_HoldSecond(model, nNodes, &lightWorld);
        else
            mr_OnlyHands(model, nNodes, g_VRGun.nSecond, true);
    }
    else if (!bReallyClose)
        for (int i = 0; i < 2; i++)
            if (g_VRGun.hBare[i] && g_VRGun.hBare[i] == (uint32_t)(uintptr_t)pInst)     // M-P8-39
                mr_OnlyHands(model, nNodes, g_VRGun.nBare[i], true);
    if (bLitter)
    {
        // the object is where that joint is to be; it is lit from a little above
        const uint32_t iNode = pInst->m_UserFlags & 0xffffu;
        const float d[3] = { pInst->m_Pos.x - g_pNodeXforms[iNode].m[0][3], pInst->m_Pos.y - g_pNodeXforms[iNode].m[1][3],
                             pInst->m_Pos.z - g_pNodeXforms[iNode].m[2][3] };
        memset(s_aLitter, 0, sizeof(s_aLitter));
        mr_MarkNodes(model.Nodes()[iNode], s_aLitter, nNodes, 0);
        for (uint32_t n = 0; n < nNodes; n++)
            for (int r = 0; r < 3; r++)
                g_pNodeXforms[n].m[r][3] += d[r];
        lightWorld.m[1][3] += 4.0f;
        vPos.y += 4.0f;
    }
#define LITTER_NOT(v) (bLitter && !((v).m_nWeights && (v).m_Weights[0].m_iNode < 256 && s_aLitter[(v).m_Weights[0].m_iNode]))
    // M-P8-17: the vehicle's own handlebars, when she has others before her
    // (M-P5-48: on a flat screen too)
    int aRide[3];
    bool bRide = g_Frame.m_bHand && g_VRGun.hRide && g_VRGun.hRide == (uint32_t)(uintptr_t)pInst;
    if (bRide)
        memcpy(aRide, g_VRGun.nRide, sizeof(aRide));
    else
    {
        const int hRide = plat_RideIs(aRide);
        bRide = hRide && (uint32_t)hRide == (uint32_t)(uintptr_t)pInst;
    }
#define RIDE_NOT(v) (bRide && (v).m_nWeights && ((int)(v).m_Weights[0].m_iNode == aRide[0] || \
                     (int)(v).m_Weights[0].m_iNode == aRide[1] || (int)(v).m_Weights[0].m_iNode == aRide[2]))
#endif

    // Lighting, LOD. A model with a NormalRef node is lit (and chromed) in
    // that node's frame, so its light follows the node as it animates.
    LTMatrix normWorld = lightWorld;
    if (model.bNormalRef() && model.NormalRefNode() < nNodes)
    {
        LTMatrix nodeWorld = g_pNodeXforms[model.NormalRefNode()];
        if (bReallyClose)
            mat_Mul(&nodeWorld, camToWorld, nodeWorld);
        mat_Mul(&normWorld, nodeWorld, model.NormalRefMat());
    }
    ModelLighting L;
    mr_SetupModelLight(pInst, model, lightWorld, normWorld, &L);
    float dx = vPos.x - cam.m_Pos.x, dy = vPos.y - cam.m_Pos.y, dz = vPos.z - cam.m_Pos.z;
    float fFar = sqrtf(dx * dx + dy * dy + dz * dz);
#ifdef NOLF_NATIVE
    if (g_Frame.m_fScope > 1.0f)
        fFar /= g_Frame.m_fScope;
#endif
    uint32_t lod = mr_SelectLOD(model, fFar);
    uint8_t nAlpha = pInst->m_ColorA;
    uint32_t nHidden = rd<uint32_t>(pInst, 0x204);

    // Chrome (DoModelDrawing, docs/objects.md 5.4): the world's environment
    // map in a first pass, its coordinates from the bind-pose normals turned
    // by the view (and the NormalRef node), panned with the camera; the skin
    // then blends over it by its alpha. EnvMapAll draws the chrome alone.
    MRTexture* pEnv = NULL;
    bool bEnvAll = cvi(CV_EnvMapAll) != 0;
    float envRow[2][3], envScale = 0.0f, envPanU = 0.0f, envPanV = 0.0f;
    if ((bEnvAll || (L.m_Flags & FLAG_ENVIRONMENTMAP)) && cvi(CV_EnvMapEnable) && g.pStruct->m_pEnvMap)
    {
        mr_TextureId(g.pStruct->m_pEnvMap);
        pEnv = (MRTexture*)g.pStruct->m_pEnvMap->m_pRenderData;
    }
    if (pEnv)
    {
        // The view's right and up rows (world -> camera), times the normals'
        // frame when the model has a NormalRef node.
        for (int r = 0; r < 2; r++)
            for (int c = 0; c < 3; c++)
            {
                if (model.bNormalRef())
                    envRow[r][c] = cam.m_R[0][r] * normWorld.m[0][c] + cam.m_R[1][r] * normWorld.m[1][c] +
                                   cam.m_R[2][r] * normWorld.m[2][c];
                else
                    envRow[r][c] = cam.m_R[c][r];
            }
        float fEnvScale = cvf(CV_EnvScale);
        envScale = fEnvScale != 0.0f ? 0.5f / fEnvScale : 0.5f;
        envPanU = g_Frame.m_Cam.m_Pos.x * cvf(CV_EnvPanSpeed) + 0.5f;
        envPanV = g_Frame.m_Cam.m_Pos.z * cvf(CV_EnvPanSpeed) + 0.5f;
        rd_PushAttrib(RD_ATTR_COLOR);
    }

    mr_ObjectFog(pInst, true);
    if (nAlpha < 255)
        rd_Enable(RD_BLEND);
    if (bReallyClose)
    {
        rd_MatrixMode(RD_MODELVIEW);
        rd_PushMatrix();
        mr_LoadClose(pInst);
    }
    mr_ForgetBindings();
    // d3d.ren culls a model's back faces in software (TriFacing): without
    // it the inside of a modelled-thick glass bottle drew over its label.
    rd_CullBack(true);
#ifdef NOLF_NATIVE
    const int nTurned = (bSecond && !g_VRGun.bRight2) || (bReallyClose && g_VRGun.bMirror && mr_InHand(pInst)) ? 2 : 0;     // M-P8-19: its front is what was its back
#else
    const int nTurned = 0;
#endif
#ifdef NOLF_SDL
    if (bGibs)
        gib_Begin(model, g_pNodeXforms, s_aPre, nNodes, nAlpha, sqrtf(dx * dx + dy * dy + dz * dz));
#endif
#ifdef NOLF_NATIVE
    // M-P6-20: a figure of ours: one piece in the place of all of the model's
    const bool bFigure = !bReallyClose && fig_Is(pInst, nNodes);
    if (bFigure)
    {
        fig_Swing(pInst, g_pNodeXforms);
        for (int i = 0; bGibs && i < g_Fig.nSoft; i++)
        {
            g_Gib.m_Part[nNodes + i] = g_Gib.m_Part[g_Fig.aRoot[i]];
            g_Gib.m_Region[nNodes + i] = g_Gib.m_Region[g_Fig.aRoot[i]];
        }
        nNodes += g_Fig.nSoft;
    }
#else
    const bool bFigure = false;
#endif
#ifdef NOLF_NATIVE
    const bool bMarks = !bReallyClose && mark_Begin(pInst, g_pNodeXforms, nNodes);      // M-P8-37
    // M-P8-21: a weapon with a shape of ours: in the place of its first piece
    const int nArm = bFigure || bGibs ? -1 : arm_Of(pInst, nNodes, fFar);
    ArmLight Arm_;
    bool bArmDrawn = false;
    if (nArm >= 0)
        arm_Light(pInst, model, lightWorld, !bReallyClose ? NULL : mr_InHand(pInst) ? &g_Frame.m_HandWorld : &camToWorld, &Arm_);
#endif
    for (uint32_t i = 0; i < (bFigure ? 1 : model.nPieces()); i++)
    {
        if (!bFigure && i < 32 && (nHidden & (1u << i)))
            continue;
        ModelPiece* pPiece = model.Pieces()[i];
        const PieceLOD* pLOD = pPiece ? mr_GetLOD(pPiece, lod) : NULL;
#ifdef NOLF_NATIVE
        if (bFigure)
            pLOD = fig_LOD(fFar);
        const bool bArm = nArm >= 0 && pPiece && pPiece->m_iTexture == 0;
        if (bArm && bArmDrawn)
            continue;                   // (the game's MPL is in three pieces)
        if (bArm)
            pLOD = &g_Arm.aShape[nArm], bArmDrawn = true;
        if (bArm && pLOD->m_nTris && !s_Tip.bOn && arm_Mesh(nArm))
        {
            arm_Begin(Arm_);
            arm_DrawMesh(nArm, Arm_, g_pNodeXforms, nNodes, nAlpha, nTurned != 0, bLitter ? s_aLitter : NULL);
            arm_End();
            continue;
        }
#endif
        if (!pLOD || !pLOD->m_nTris || !mr_ReserveVerts(pLOD->m_nVerts))
            continue;

        // Skin: P = sum of node matrix x (weighted position, weight).
        for (uint32_t v = 0; v < pLOD->m_nVerts; v++)
        {
            const ModelVert& mv = pLOD->m_Verts[v];
#ifdef NOLF_NATIVE
            if (LITTER_NOT(mv))
                continue;
#endif
            float px = 0, py = 0, pz = 0, pw = 0;
            for (uint32_t w = 0; w < mv.m_nWeights; w++)
            {
                const NewVertexWeight& nw = mv.m_Weights[w];
                if (nw.m_iNode >= nNodes)
                    continue;
                const LTMatrix& M = g_pNodeXforms[nw.m_iNode];
                px += M.m[0][0] * nw.m_Vec[0] + M.m[0][1] * nw.m_Vec[1] + M.m[0][2] * nw.m_Vec[2] + M.m[0][3] * nw.m_Vec[3];
                py += M.m[1][0] * nw.m_Vec[0] + M.m[1][1] * nw.m_Vec[1] + M.m[1][2] * nw.m_Vec[2] + M.m[1][3] * nw.m_Vec[3];
                pz += M.m[2][0] * nw.m_Vec[0] + M.m[2][1] * nw.m_Vec[1] + M.m[2][2] * nw.m_Vec[2] + M.m[2][3] * nw.m_Vec[3];
                pw += M.m[3][0] * nw.m_Vec[0] + M.m[3][1] * nw.m_Vec[1] + M.m[3][2] * nw.m_Vec[2] + M.m[3][3] * nw.m_Vec[3];
            }
            float inv = pw != 0.0f ? 1.0f / pw : 1.0f;
            g_pSkinned[v * 3 + 0] = px * inv;
            g_pSkinned[v * 3 + 1] = py * inv;
            g_pSkinned[v * 3 + 2] = pz * inv;
#ifdef NOLF_NATIVE
            if (s_Tip.bOn)
                mr_TipVert(mv, &g_pSkinned[v * 3]);
            if (bArm)
            {
                arm_LightVertex(Arm_, g_Arm.aVerts[nArm][v], g_pNodeXforms, nNodes, v, nAlpha);
                continue;
            }
#endif
            mr_LightVertex(L, mv, nAlpha, &g_pColors[v * 4]);
        }
#ifdef NOLF_SDL
        if (bGibs && !gib_Reserve(pLOD->m_nVerts))
            continue;
        if (bGibs)
            gib_Skin(pLOD, g_pNodeXforms, nNodes, g_pSkinned);
#endif

        // The piece's skin: ModelInstance::m_pSkins[piece.m_iTexture].
        MRTexture* pTex = NULL;
        if (pPiece->m_iTexture < 2 && L.m_bTexture && cvi(CV_TextureModels))
        {
            SharedTexture* pSkin = rd<SharedTexture*>(pInst, 0x1b8 + 4 * pPiece->m_iTexture);
            if (pSkin)
            {
                mr_TextureId(pSkin);
                pTex = (MRTexture*)pSkin->m_pRenderData;
            }
        }
#ifdef NOLF_NATIVE
        if (bFigure)
            pTex = &g_Fig.Skin;
        if (bArm)
        {
            const bool bPart = bLitter || bRide;
            arm_Begin(Arm_);
            rd_Begin(RD_TRIANGLES);
            for (uint32_t t = 0; t < pLOD->m_nTris; t++)
            {
                const ModelTri& tri = pLOD->m_Tris[t];
                if (bPart && LITTER_NOT(pLOD->m_Verts[tri.m_Indices[0]]))
                    continue;
                for (int k = 0; k < 3; k++)
                    arm_Vertex(tri, abs(nTurned - k));
            }
            rd_End();
            arm_End();
            continue;
        }
#endif
#ifdef NOLF_SDL
        if (bGibs)
        {
            if (pEnv && nAlpha == 255)
                rd_Disable(RD_BLEND);
            mr_SetBaseTexture(pTex);
            gib_Piece(pLOD, g_pSkinned, g_pColors, nAlpha);
#ifdef NOLF_NATIVE
            if (bMarks)
                mark_Piece(pLOD, g_pSkinned, g_pColors, nAlpha, g_pGibOf);
#endif
            continue;
        }
#endif
        if (pEnv)
        {
            // The chrome pass is opaque: the skin pass of the piece before
            // left blending on, which drew every later piece's chrome by
            // the environment map's alpha and showed the scene through
            // (wine bottles, glasses).
            if (nAlpha == 255)
                rd_Disable(RD_BLEND);
            mr_SetBaseTexture(pEnv);
            rd_Begin(RD_TRIANGLES);
            for (uint32_t t = 0; t < pLOD->m_nTris; t++)
            {
                const ModelTri& tri = pLOD->m_Tris[t];
#ifdef NOLF_NATIVE
                if ((bLitter || bRide) && (tri.m_Indices[0] >= pLOD->m_nVerts || LITTER_NOT(pLOD->m_Verts[tri.m_Indices[0]]) ||
                                           RIDE_NOT(pLOD->m_Verts[tri.m_Indices[0]])))
                    continue;
#endif
                for (int k = 0; k < 3; k++)
                {
                    uint32_t idx = tri.m_Indices[abs(nTurned - k)];
                    if (idx >= pLOD->m_nVerts)
                        idx = 0;
                    const LTVector& N = pLOD->m_Verts[idx].m_Normal;
                    rd_Color4ubv(&g_pColors[idx * 4]);
                    rd_TexCoord2f((envRow[0][0] * N.x + envRow[0][1] * N.y + envRow[0][2] * N.z) * envScale + envPanU,
                                 (envRow[1][0] * N.x + envRow[1][1] * N.y + envRow[1][2] * N.z) * envScale + envPanV);
                    rd_Vertex3fv(&g_pSkinned[idx * 3]);
                }
            }
            rd_End();
            if (bEnvAll)
                continue;
            rd_Enable(RD_BLEND);
        }
        mr_SetBaseTexture(pTex);
#ifdef NOLF_NATIVE
        if (bFigure && nAlpha < 255)
            fig_Depth(pLOD, g_pSkinned);
#endif
        rd_Begin(RD_TRIANGLES);
        for (uint32_t t = 0; t < pLOD->m_nTris; t++)
        {
            const ModelTri& tri = pLOD->m_Tris[t];
#ifdef NOLF_NATIVE
            if ((bLitter || bRide) && (tri.m_Indices[0] >= pLOD->m_nVerts || LITTER_NOT(pLOD->m_Verts[tri.m_Indices[0]]) ||
                                           RIDE_NOT(pLOD->m_Verts[tri.m_Indices[0]])))
                continue;
#endif
            for (int k = 0; k < 3; k++)
            {
                const int c = abs(nTurned - k);
                uint32_t idx = tri.m_Indices[c];
                if (idx >= pLOD->m_nVerts)
                    idx = 0;
                rd_Color4ubv(&g_pColors[idx * 4]);
                rd_TexCoord2f(tri.m_UV[c][0], tri.m_UV[c][1]);
                rd_Vertex3fv(&g_pSkinned[idx * 3]);
            }
        }
        rd_End();
#ifdef NOLF_NATIVE
        if (bFigure)
            fig_Glow(pLOD, g_pSkinned, nAlpha);
        if (bMarks)
            mark_Piece(pLOD, g_pSkinned, g_pColors, nAlpha, NULL);
#endif
    }
#ifdef NOLF_SDL
    if (bGibs)
        gib_End();
#endif
#ifdef NOLF_NATIVE
    if (s_Tip.bOn)
        mr_TipEnd();
#endif
    rd_CullBack(false);
    if (bReallyClose)
        rd_PopMatrix();
    if (pEnv)
        rd_PopAttrib();
    // The shadow, after the model (DoModelDrawing, on the hook's flags).
    if (!bReallyClose && (L.m_Flags & FLAG_SHADOW))
        mr_DrawModelShadow(pInst, model.m_p);
    mr_ObjectFog(pInst, false);
}

void mr_DrawModel(LTObject* pInst)
{
    bool bClose = (pInst->m_Flags & FLAG_REALLYCLOSE) != 0;
    if (bClose)
        mr_BeginReallyClose(pInst);
    mr_DrawModelWith(pInst, bClose);
    if (bClose)
        mr_EndReallyClose();
}

// A translucent model: its own blend, no depth writes (r_DrawTransparentModel).
void mr_DrawTranslucentModel(LTObject* pInst)
{
    rd_PushAttrib(RD_ATTR_COLOR | RD_ATTR_FOG);
    rd_Enable(RD_BLEND);
    mr_ObjectBlend(pInst);
    mr_DrawModel(pInst);
    rd_PopAttrib();
}

// Really-close objects (the player's weapon, the menus' 3D parts) are in
// camera space, clipped at 0.01 rather than the scene's near plane and,
// for a model that asks (FovXOffset / FovYOffset), at their own scale --
// corrected for a widened screen like the scene's (MODERN.md M-P0-01) so
// they look as at 4:3. They come after everything else, in the scene's
// depth buffer (mr_FlushObjects).
void mr_BeginReallyClose(LTObject* pObj)
{
#ifdef NOLF_NATIVE
    if (mr_InHand(pObj))
        return;                         // (in the world, with the world's depth)
#endif
    const MRCamera& cam = g_Frame.m_Cam;
    MRCamera close = cam;
    // d3d.ren clips these at 0.01 but projects them with the scene's depth
    // mapping into the one depth buffer: the scene's near plane, with depth
    // clamping so what is nearer still draws (in front of everything). The
    // main menu needs the scene's mapping: its flat 3D parts lie behind
    // Cate Archer, a scene model, and she hides them. d3d.ren's depth for
    // what is nearer than the near plane is below 0, still in order;
    // clamped, all of it has the one depth, and the weapon's back faces
    // drawn last show through its front (an inside-out gun). So where the
    // device can, that part goes into the front of the depth buffer, which
    // the scene leaves free (mr_LoadCamera), in order.
    if (g_RDCaps.bDepthClamp)
    {
        rd_Enable(RD_DEPTH_CLAMP);
        if (g_RDCaps.bNearDepth)
            rd_NearDepth(0.01f, close.m_fNear, 0.0f, MR_CLOSE_DEPTH);
    }
    else
        close.m_fNear = 0.01f;
    ModelView model = { pObj->m_ObjectType == OT_MODEL ? rd<void*>(pObj, 0x1dc) : NULL };
    if (model.m_p && model.bFovOffset() && !g_Frame.m_bEye)     // (an eye sees it as it is)
    {
        SceneDesc* pScene = g_Frame.m_pScene;
        float fx = pScene->m_xFov + model.FovXOffset(), fy = pScene->m_yFov + model.FovYOffset();
        const float fMin = 10.0f * 3.14159265f / 180.0f, fMax = 170.0f * 3.14159265f / 180.0f;
        fx = fx < fMin ? fMin : fx > fMax ? fMax : fx;
        fy = fy < fMin ? fMin : fy > fMax ? fMax : fy;
        // d3d.ren (0x10017ff7) scales the model's camera space by
        // tan(f/2) under an unscaled projection, so a wider "field of
        // view" draws the model larger: the player's weapons are drawn
        // bigger than the scene's own projection would.
        float aspect = (float)cam.m_nViewW / (float)cam.m_nViewH;
        close.m_fTanX = aspect / (4.0f / 3.0f) / tanf(fx * 0.5f);
        close.m_fTanY = 1.0f / tanf(fy * 0.5f);
    }
    mr_LoadCamera(&close);
}

void mr_EndReallyClose(void)
{
    if (g_RDCaps.bDepthClamp)
        rd_Disable(RD_DEPTH_CLAMP);
    if (g_RDCaps.bNearDepth)
        rd_NearDepth(0.0f, 0.0f, 0.0f, 0.0f);
    mr_LoadCamera(&g_Frame.m_Cam);
}
