// globjects.h -- the visible set: the objects a frame draws, by kind, and
// the order they are drawn in (r_FlushObjectQueues; docs/objects.md 2.3-2.5).

#ifndef GLOBJECTS_H
#define GLOBJECTS_H

#include "mrscene.h"

enum MRObjSet {
    VS_WORLDMODELS, VS_WORLDMODELS_CHROMAKEY,
    VS_MODELS, VS_MODELS_CHROMAKEY, VS_CLOSE_MODELS, VS_CLOSE_MODELS_CHROMAKEY,
    VS_SPRITES_NOZ,
    VS_POLYGRIDS, VS_CANVASES,
    VS_LIGHTS,
    VS_COUNT
};

struct MRObjList {
    LTObject** m_pObjects;
    uint32_t   m_nObjects, m_nAlloc;
    void Add(LTObject* pObj);
    void Clear() { m_nObjects = 0; }
};
MRObjList* mr_ObjList(MRObjSet eSet);

// Translucent objects are drawn last, far to near, each by its own function.
typedef void (*MRDrawFn)(LTObject* pObj);
void mr_AddTranslucent(LTObject* pObj, MRDrawFn fnDraw);

void mr_BeginObjects(void);                    // empties the set
void mr_QueueObject(LTObject* pObj);           // the type's Process function
void mr_FlushObjects(void);                    // draws the set
void mr_DrawSkyObject(LTObject* pObj);         // a sky sprite or poly grid

// mr_sprites.cpp
void mr_LightGridSample(const LTVector& pos, float* pOut);
void mr_ObjectBlend(LTObject* pObj);
void mr_DrawSprite(LTObject* pObj);
void mr_DrawNoZSprite(LTObject* pObj);
void mr_DrawSkySprite(LTObject* pObj);

// mr_effects.cpp
void mr_DrawParticleSystem(LTObject* pObj);
void mr_DrawPolyGrid(LTObject* pObj);
void mr_DrawLineSystem(LTObject* pObj);
void mr_DrawCanvas(LTObject* pObj);
bool mr_CanvasIsSolid(LTObject* pObj);

// mr_models.cpp
void mr_DrawModel(LTObject* pObj);
void mr_DrawTranslucentModel(LTObject* pObj);
void mr_BeginReallyClose(LTObject* pObj);     // the camera-space view for it
void mr_EndReallyClose(void);

// mr_shadows.cpp: a model's shadow on the world (d3d.ren 0x10048180).
void mr_DrawModelShadow(LTObject* pInst, const void* pModel);

// M-P5-51: polygons kept until there are many, or what they are drawn with changes.
class MRFans {
public:
    enum { ROOM = 768 };
#ifndef NOLF_NATIVE
    struct RDVert { float p[3]; uint8_t c[4]; float uv[2]; };
#endif
    RDVert* Add(int n)                  // (n: 3 to 100)
    {
        if (m_nVerts + n > ROOM)
            Flush();
        RDVert* p = &m_aVerts[m_nVerts];
        m_aEach[m_nFans++] = (uint8_t)n;
        m_nVerts += n;
        return p;
    }
    void Flush()
    {
#ifdef NOLF_NATIVE
        if (m_nFans)
            rd_Polys(m_aVerts, m_aEach, m_nFans);
#else
        const RDVert* v = m_aVerts;
        for (int i = 0; i < m_nFans; i++)
        {
            rd_Begin(RD_TRIANGLE_FAN);
            for (int k = 0; k < m_aEach[i]; k++, v++)
            {
                rd_Color4ubv(v->c);
                rd_TexCoord2f(v->uv[0], v->uv[1]);
                rd_Vertex3fv(v->p);
            }
            rd_End();
        }
#endif
        m_nFans = m_nVerts = 0;
    }
private:
    RDVert  m_aVerts[ROOM];
    uint8_t m_aEach[ROOM / 3];
    int     m_nVerts, m_nFans;
};
inline void mr_Corner(float* p, float* uv, float x, float y, float z, float u, float v)
{
    p[0] = x; p[1] = y; p[2] = z; uv[0] = u; uv[1] = v;
}
const void* mr_StainPicture(LTObject* pObj);    // mr_sprites.cpp

#endif
