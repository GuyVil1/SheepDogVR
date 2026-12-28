#include "vr_neck.h"
#include "sdw_types.h"
#include "sdw_enums.h"
#include "scenaric_props.h"
#include "../sdk/d3d7.h"
#include "../sdk/ddraw.h"
#include "../sdk/win32.h"
class Mat44;

struct SamScreenGeometry {
    u16 width, height, x, y, aspect;
};

#define SDW_MEMBERS_D3DApp                  \
    void SetTransform(u32 state, Mat44 *m); \
    void ClearStateFlagsInline(u32);        \
    void Render_SetStateFlags(u32);         \
    void DrawPrimitiveInline(u32 type, u32 fvf, void *vertices, u32 count);
#define SDW_MEMBERS_Frustrum     \
    u8 IsFogEnabled()            \
    {                            \
        u8 enabled = fogEnabled; \
        return enabled;          \
    }
#define SDW_MEMBERS_Mat44 Mat44();
#define SDW_MEMBERS_Screen SamScreenGeometry *GetGeometry(SamScreenGeometry *);
#include "sdw_classes.h"
#include "../engine/draw2d.h"
#include "instance.h"
#include "../engine/fixed_math.h"
#include "../engine/tex_table.h"
#include "../engine/screen.h"
#include "../engine/vr_title_menu.h"
#include "animation.h"
#include "../engine/scenaric.h"
#define SDW_INLINE_FREE_SCENARIC_CLASSFLAGS_U16 1
#include "../engine/scenaric_inlines.h"
#undef SDW_INLINE_FREE_SCENARIC_CLASSFLAGS_U16
#include "../engine/game_state.h"
#include "../app/app_main.h"
#include "../platform/options.h"
#include "../vr/vr.h"
#include "../platform/platform.h"
#include <string.h>
#include <stdlib.h>
#include <math.h>
extern Wolf *g_pWolf;
#define SDW_INLINE_D3DAPP_SETTRANSFORM_U32_MAT44 1
#include "../app/d3dapp_inlines.h"
#undef SDW_INLINE_D3DAPP_SETTRANSFORM_U32_MAT44
#define SDW_INLINE_D3DAPP_DRAWPRIMITIVEINLINE_U32_U32_VOID_U32 1
#include "../app/d3dapp_inlines.h"
#undef SDW_INLINE_D3DAPP_DRAWPRIMITIVEINLINE_U32_U32_VOID_U32
struct SkyVertex {
    float x, y, z, rhw;
    u32 diffuse, specular;
    SkyVertex() {}
};
u32 g_skyVtxDrawn;          /* vertices collected into the buffer */
SkyVertex g_skyVerts[9000];
inline void SetInstanceFlags(InstanceBase *instance, u16 mask)
{
    instance->inst_flags |= mask;
}
inline void ClearInstanceFlags(InstanceBase *instance, u16 mask)
{
    instance->inst_flags &= (u16)~mask;
}
inline void ScaleDiagonal(Mat34s *out, const Vec3s *scale, s32 shift)
{
    out->rot[0] = (out->rot[0] * scale->x) >> shift;
    out->rot[4] = (out->rot[4] * scale->y) >> shift;
    out->rot[8] = (out->rot[8] * scale->z) >> shift;
}
void Mat34s_FromEulerScaled(const Vec3s *rot, Mat34s *out, const Vec3s *scale)
{
    Mat34s_FromEulerXZY(rot, out);
    if (scale) {
        ScaleDiagonal(out, scale, 0);
    }
}
s32 Stub_Return0_55cadc()
{
    return 0;
}
void Instance_UpdateVisibility(Instance *instance, const Vec3i *center, u16 radius, s32 unused)
{
    float a, b;
    if (!g_pViewFrustum->cullDisabled) {
        a = center->z * g_pViewFrustum->tanHalfFov;
        b = a * g_pViewFrustum->aspect;
        ClearInstanceFlags(instance, INST_F_DRAWN);
        if (center->x - radius < a && center->x + radius > -a && -center->y - radius < b && -center->y + radius > -b &&
            center->z + radius > g_pViewFrustum->nearZ && center->z - radius < (double)g_pViewFrustum->viewDistance)
            SetInstanceFlags(instance, INST_F_DRAWN);
    } else
        SetInstanceFlags(instance, INST_F_DRAWN);
}
#define SDW_INLINE_D3DAPP_CLEARSTATEFLAGSINLINE_U32 1
#include "../app/d3dapp_inlines.h"
#undef SDW_INLINE_D3DAPP_CLEARSTATEFLAGSINLINE_U32

void WorldObj_DrawSky(WorldObj *object, Camera *camera)
{
    Mat44 c, d;
    Camera a;
    Mesh *e;
    d.SetIdentity();
    a.viewMatCopy = camera->viewMatCopy;
    a.viewMatCopy.m[3][0] = a.viewMatCopy.m[3][1] = a.viewMatCopy.m[3][2] = 0.0f;
    g_pD3DAppMain->SetTransform(D3DTRANSFORMSTATE_VIEW, &a.viewMatCopy);
    g_pD3DAppMain->SetTransform(D3DTRANSFORMSTATE_WORLD, &d);
    if (!Cull_IsAabbVisible(&object->aabb, &a) || !object->inst_kind)
        ClearInstanceFlags(object, INST_F_DRAWN);
    else {
        e = (Mesh *)Texture_FindByResource(object->inst_model);
        SetInstanceFlags(object, INST_F_DRAWN);
        e->TransformAll();
        g_skyVtxDrawn = e->CollectVisibleVerts(g_skyVerts, 0);
        if (g_pViewFrustum->IsFogEnabled() == 1)
            g_pD3DAppMain->ClearStateFlagsInline(RSF_FOG);
        g_pD3DAppMain->Render_SetStateFlags(g_pPolyBin->GetTypeStateFlags(RPOLY_OPAQUE));
        g_pD3DAppMain->DrawPrimitiveInline(D3DPT_TRIANGLELIST, D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_SPECULAR,
                                           g_skyVerts, g_skyVtxDrawn);
        if (g_pViewFrustum->IsFogEnabled() == 1)
            g_pD3DAppMain->Render_SetStateFlags(RSF_FOG);
    }
}

extern u32 *g_screenLayerBase;
#define g_projFocalScale (g_screen.projDist) /* = g_screen + 0x88: a field, not an object of its own */
void Instance_UpdateVisibility(Instance *, const Vec3i *, u16, s32);
#define SDW_INLINE_FREE_INSTANCEHASFLAGS_INSTANCEBASE_U16 1
#define SDW_INLINE_FREE_INSTANCESETFLAGS_INSTANCEBASE_U16 1
#include "instance_inlines.h"
#undef SDW_INLINE_FREE_INSTANCEHASFLAGS_INSTANCEBASE_U16
#undef SDW_INLINE_FREE_INSTANCESETFLAGS_INSTANCEBASE_U16
#define SDW_INLINE_FREE_INSTANCECLEARFLAGS_INSTANCEBASE_U16 1
#include "instance_inlines.h"
#undef SDW_INLINE_FREE_INSTANCECLEARFLAGS_INSTANCEBASE_U16
void WorldObj_DrawHidden(WorldObj *object, Camera *camera)
{
    InstanceClearFlags(object, INST_F_DRAWN);
}
#define DRAW_STATIC_BODY                                                       \
    Mat44 a;                                                                   \
    Mesh *b;                                                                   \
    a.SetIdentity();                                                           \
    g_pD3DAppMain->SetTransform(D3DTRANSFORMSTATE_VIEW, &camera->viewMatCopy); \
    g_pD3DAppMain->SetTransform(D3DTRANSFORMSTATE_WORLD, &a);                  \
    if (!Cull_IsAabbVisible(&object->aabb, camera) || !object->inst_kind)      \
        InstanceClearFlags(object, INST_F_DRAWN);                              \
    else {                                                                     \
\
        b = (Mesh *)Texture_FindByResource(object->inst_model);                \
        InstanceSetFlags(object, INST_F_DRAWN);                                \
        b->TransformAll();                                                     \
        b->DrawImmediate(g_pPolyBin, g_pViewFrustum);                          \
    }
void WorldObj_DrawStatic(WorldObj *object, Camera *camera)
{
    DRAW_STATIC_BODY
}
void WorldObj_DrawStatic0B(WorldObj *object, Camera *camera)
{
    DRAW_STATIC_BODY
}
inline void SwapInstancePointers(void *&a, void *&b)
{
    void *saved = a;
    a = b;
    b = saved;
}
void Instance_SwapModelAndSecondary(Instance *instance)
{
    SwapInstancePointers((void *&)instance->inst_model, instance->secondaryRes);
}
void Instance_SetRigidTransforms(Instance *instance, const Camera *camera, const Vec3s *scale, const Mat44 *matrix)
{
    Mat44 world_8;
    Mat44 translation_10;
    Vec4i position_14, transformed_7, bounds_6;
    if (matrix)
        world_8 = *matrix;
    else {
        Mat44 rotation;
        if (scale)
            world_8.SetScale(Math_Fixed10ToFloat_s16(scale->x), Math_Fixed10ToFloat_s16(scale->y),
                             Math_Fixed10ToFloat_s16(scale->z));
        else
            world_8.SetIdentity();
        rotation.SetRotXYZ(Math_Angle4096ToRadians_2(instance->rot.x & 0xfff),
                           Math_Angle4096ToRadians_2(instance->rot.y & 0xfff),
                           Math_Angle4096ToRadians_2(instance->rot.z & 0xfff));
        world_8.MulInPlace(rotation);
    }
    translation_10.SetTranslation((float)instance->pos.x, (float)instance->pos.y, (float)instance->pos.z);
    world_8.MulInPlace(translation_10);
    g_pD3DAppMain->SetTransform(D3DTRANSFORMSTATE_WORLD, &world_8);
    g_pD3DAppMain->SetTransform(D3DTRANSFORMSTATE_VIEW, (Mat44 *)&camera->viewMatCopy);
    if (VR_NativeVisibilityOverrideEnabled()) {
        /* Rigid meshes already use the historical world-unit convention used
         * by the native static-world collector. The 1/8 conversion belongs to
         * animated ModelJoint matrices, whose local coordinates are stored in
         * model space. Applying it here put rocks and other rigid props in a
         * different scale/origin than the static level. */
        VR_CaptureRigidInstance(instance, (const float *)&world_8);
    }
    bounds_6.x = instance->boundCenter.x;
    bounds_6.y = instance->boundCenter.y;
    bounds_6.z = instance->boundCenter.z;
    position_14.x = instance->pos.x;
    position_14.y = instance->pos.y;
    position_14.z = instance->pos.z;
    transformed_7.x = (s16)(position_14.x * camera->viewMat.m[0][0] + position_14.y * camera->viewMat.m[1][0] +
                            position_14.z * camera->viewMat.m[2][0] + camera->viewMat.m[3][0]);
    transformed_7.y = (s16)(position_14.x * camera->viewMat.m[0][1] + position_14.y * camera->viewMat.m[1][1] +
                            position_14.z * camera->viewMat.m[2][1] + camera->viewMat.m[3][1]);
    transformed_7.z = (s16)(position_14.x * camera->viewMat.m[0][2] + position_14.y * camera->viewMat.m[1][2] +
                            position_14.z * camera->viewMat.m[2][2] + camera->viewMat.m[3][2]);
    bounds_6.x += transformed_7.x;
    bounds_6.y += transformed_7.y;
    bounds_6.z += transformed_7.z;
    Instance_UpdateVisibility(instance, (const Vec3i *)&bounds_6, instance->boundRadius, 0);
}
void Stub_Empty_55d5cb() {}
void Instance_DrawSecondary_Stub(Instance *instance, Camera *camera, const Vec3s *scale, const Mat34s *matrix) {}
void Instance_DrawAnimated(Instance *instance, Animator *animation, Camera *camera, const Vec3s *scale)
{
    Mesh *a;
    Instance_DrawAnimParts(instance, animation, camera, scale);
    if (!InstanceHasFlags(instance, INST_F_DRAWN))
        return;
    a = (Mesh *)Texture_FindByResource(instance->inst_model);
    if (InstanceHasFlags(instance, INST_F_TINT))
        a->Mesh_DrawOutlinedTinted(Color_RgbToBgr(instance->tintColor), Math_Fixed12ToFloat_s16(instance->tintAmount),
                                   g_pPolyBin, g_pViewFrustum, -1.0f);
    else
        a->Mesh_DrawOutlined(g_pPolyBin, g_pViewFrustum, -1.0f);
}
struct HudVertex {
    float x, y, z, rhw;
};
struct HudWork {
    SamScreenGeometry geoB, geoA;
    s32 focal;
    Mesh *mesh;
    u32 bytes, index;
    float depth, minimumZ, dy, dx;
    HudVertex *vertices;
};
void Instance_DrawAnimatedOnScreen(Instance *instance, Animator *animation, Camera *camera, sptr unused3, s32 unused4,
                                   s32 distance, const s16 *screenXY)
{
    HudWork w;
    w.focal = g_projFocalScale;
    g_screen.SetProjection(distance);
    w.dx = HudElement::FromCentreX(screenXY[0] - (g_screen.GetGeometry(&w.geoA)->width >> 1));
    w.dy = HudElement::FromCentreY(screenXY[1] - (g_screen.GetGeometry(&w.geoB)->height >> 1));
    Instance_DrawAnimParts(instance, animation, camera, 0);
    w.mesh = (Mesh *)Texture_FindByResource(instance->inst_model);
    w.mesh->vbTransformed->Lock(DDLOCK_WAIT, (void **)&w.vertices, &w.bytes);
    w.depth = g_screen.Draw2D_LayerToZ(g_screenLayerBase + 6);
    w.minimumZ = 1.0f;
    for (w.index = 0; w.index < w.mesh->vertexCount; w.index++)
        if (w.vertices[w.index].z < w.minimumZ)
            w.minimumZ = w.vertices[w.index].z;
    for (w.index = 0; w.index < w.mesh->vertexCount; w.index++) {
        w.vertices[w.index].x += w.dx;
        w.vertices[w.index].y += w.dy;
        w.vertices[w.index].z += w.depth - w.minimumZ;
        w.vertices[w.index].rhw = 1.0f / (g_pViewFrustum->nearZ);
    }
    w.mesh->vbTransformed->Unlock();
    w.mesh->DrawImmediate(g_pPolyBin, g_pViewFrustum);
    g_screen.SetProjection(w.focal);
}
void Instance_DrawRigid(Instance *instance, Camera *camera, const Vec3s *scale, const Mat34s *matrix)
{
    Mesh *a;
    u32 b;
    Mat44 c;
    if (matrix) {
        c.SetIdentity();
        c.m[0][0] = Math_Fixed12ToFloat_s16(matrix->rot[0]);
        c.m[0][1] = Math_Fixed12ToFloat_s16(matrix->rot[3]);
        c.m[0][2] = Math_Fixed12ToFloat_s16(matrix->rot[6]);
        c.m[1][0] = Math_Fixed12ToFloat_s16(matrix->rot[1]);
        c.m[1][1] = Math_Fixed12ToFloat_s16(matrix->rot[4]);
        c.m[1][2] = Math_Fixed12ToFloat_s16(matrix->rot[7]);
        c.m[2][0] = Math_Fixed12ToFloat_s16(matrix->rot[2]);
        c.m[2][1] = Math_Fixed12ToFloat_s16(matrix->rot[5]);
        c.m[2][2] = Math_Fixed12ToFloat_s16(matrix->rot[8]);
        c.m[3][0] = (float)matrix->trans[0];
        c.m[3][1] = (float)matrix->trans[1];
        c.m[3][2] = (float)matrix->trans[2];
        Instance_SetRigidTransforms(instance, camera, scale, &c);
    } else
        Instance_SetRigidTransforms(instance, camera, scale, 0);
    if (!InstanceHasFlags(instance, INST_F_DRAWN))
        return;
    a = (Mesh *)Texture_FindByResource(instance->inst_model);
    a->TransformAll();
    if (InstanceHasFlags(instance, INST_F_TINT))
        a->Mesh_DrawOutlinedTinted(Color_RgbToBgr(instance->tintColor), Math_Fixed12ToFloat_s16(instance->tintAmount),
                                   g_pPolyBin, g_pViewFrustum, -1.0f);
    else
        a->Mesh_DrawOutlined(g_pPolyBin, g_pViewFrustum, -1.0f);
}
void WorldObj_DrawAnimated(WorldObj *object, Camera *camera)
{
    AnimatedWorldObj *a =
        (AnimatedWorldObj *)object;
    Mesh *b;
    Anim_Advance(&a->anim);
    if (a->anim.pendingSoundId)
        Anim_FireSoundEvent(&a->anim, 0);
    Instance_DrawAnimParts(&a->inst, &a->anim, camera, 0);
    if (!InstanceHasFlags(object, INST_F_DRAWN))
        return;
    b = (Mesh *)Texture_FindByResource(object->inst_model);
    b->Mesh_DrawOutlined(g_pPolyBin, g_pViewFrustum, -1.0f);
}

/* These are authored WORLD meshes, not LightSpot scenaric objects. The hub
 * beam shares WAR resource 222 with other scenery: only vertices 33..47 form
 * the cone beside DoorLevel 2. Never remove the complete hub mesh or page.
 * Resource identity, topology and material must all match the inspected data.
 * The classic draw lists and the underlying Mesh remain untouched. */
struct VRLightBeamSelection {
    int scene;
    u32 resource, vertices, faces, firstVertex, lastVertex, page, excluded;
};

static int VR_IsSelectedLightBeamFace(const VRLightBeamSelection *selection, const RenderPoly &face)
{
    if (!selection || (face.type & ~RPOLY_F_8000) != RPOLY_TEXTURED_BASE + selection->page)
        return 0;
    for (unsigned corner = 0; corner < 3; ++corner)
        if (face.poly.idx[corner] < selection->firstVertex || face.poly.idx[corner] > selection->lastVertex)
            return 0;
    return 1;
}

static const VRLightBeamSelection *VR_MatchLightBeam(const WorldObj *object, const Mesh *mesh)
{
#ifdef SDW_ENABLE_VR
    if (!g_pDav || !g_pDav->war.header ||
        !g_pDav->war.table || !g_pDav->war.blob)
        return 0;
    static const VRLightBeamSelection selections[] = {
        {SCENE_HUB,    222, 207, 175, 33, 47, 14, 17},
        {SCENE_LVL_01, 209,  27,  50,  0, 26, 10, 50},
        {SCENE_LVL_01, 210,  27,  50,  0, 26, 10, 50}
    };
    const int scene = VR_NativeFpsGetScene();
    for (unsigned i = 0; i < sizeof(selections) / sizeof(selections[0]); ++i) {
        const VRLightBeamSelection &s = selections[i];
        if (s.scene != scene || s.resource >= g_pDav->war.header->resourceCount ||
            mesh->vertexCount != s.vertices || mesh->faceCount != s.faces)
            continue;
        const u32 resource = g_pDav->war.table[s.resource];
        const u32 kind = (resource >> 24) & WAR_RES_TYPE_MASK;
        if ((kind != WAR_RES_MESH && kind != WAR_RES_MESH_B) ||
            (void *)object->inst_model != g_pDav->war.blob + (resource & 0xffffff))
            continue;
        unsigned excluded = 0;
        for (u32 face = 0; face < mesh->faceCount; ++face)
            excluded += VR_IsSelectedLightBeamFace(&s, mesh->faces[face]);
        if (excluded == s.excluded)
            return &s;
    }
#endif
    return 0;
}

static bool VR_IsRestoredCaveBeam(const VRLightBeamSelection *selection)
{
#ifdef SDW_ENABLE_VR
    return selection && selection->scene == SCENE_LVL_01 &&
           (VR_GetTexturePageStateFlags(selection->page) & (RSF_BLEND_ADD | RSF_BLEND_ALPHA)) == RSF_BLEND_ADD;
#else
    return false;
#endif
}

static const VRLightBeamSelection *VR_SelectHiddenLightBeam(const WorldObj *object, const Mesh *mesh)
{
#ifdef SDW_ENABLE_VR
    const char *enabled = getenv("SDW_VR_HIDE_LIGHT_BEAMS");
    if (enabled && strcmp(enabled, "1") == 0)
        return VR_MatchLightBeam(object, mesh);
#endif
    return nullptr;
}

static void VR_LogHiddenLightBeam(const VRLightBeamSelection *selection, unsigned objectIndex)
{
    if (!selection)
        return;
    static int lastScene = 0x7fffffff;
    static unsigned logged = 0;
    if (lastScene != selection->scene) {
        lastScene = selection->scene;
        logged = 0;
    }
    const unsigned bit = selection->resource == 222 ? 1 : selection->resource == 209 ? 2 : 4;
    if (logged & bit)
        return;
    logged |= bit;
    Platform_Log("SheepDogVR hidden light beam: scene=%d object=%u WAR=%u page=%u material=%u excludedTriangles=%u retainedTriangles=%u path=WORLD before-upload=1",
                 selection->scene, objectIndex, selection->resource, selection->page,
                 RPOLY_TEXTURED_BASE + selection->page, selection->excluded, selection->faces - selection->excluded);
}

/* Independent VR experiment: expose raw XYZ and face indices from a loaded
 * static world mesh. This deliberately does not transform or submit anything. */
extern "C" int VR_CopyStaticWorldGeometry(unsigned ordinal, float *vertices, unsigned vertexCapacity,
                                           unsigned *vertexCount, unsigned *indices, unsigned indexCapacity,
                                           unsigned *indexCount)
{
    unsigned i;
    Mesh *mesh;
    void *raw;
    u32 bytes;
    if (!vertexCount || !indexCount || !g_worldObjs)
        return 0;
    for (i = 0; i < g_worldObjCount; i++) {
        WorldObj *object = g_worldObjs[i];
        if (!object || !object->inst_model)
            continue;
        /* World kinds 1..3 are static geometry. Kind 4 is animated and is
         * intentionally left to the later native-world integration pass. */
        if (object->inst_kind < 1 || object->inst_kind > 3)
            continue;
        mesh = (Mesh *)Texture_FindByResource(object->inst_model);
        if (!mesh || !mesh->vbPositions || !mesh->vertexCount || !mesh->faceCount)
            continue;
        if (ordinal)
            ordinal--;
        else {
            const VRLightBeamSelection *hidden = VR_SelectHiddenLightBeam(object, mesh);
            *vertexCount = mesh->vertexCount;
            *indexCount = (mesh->faceCount - (hidden ? hidden->excluded : 0)) * 3;
            VR_LogHiddenLightBeam(hidden, i);
            if (!vertices || !indices)
                return 1;
            if (vertexCapacity < *vertexCount || indexCapacity < *indexCount)
                return 0;
            mesh->vbPositions->Lock(DDLOCK_WAIT, &raw, &bytes);
            memcpy(vertices, raw, mesh->vertexCount * 3 * sizeof(float));
            mesh->vbPositions->Unlock();
            unsigned output = 0;
            for (u32 face = 0; face < mesh->faceCount; face++) {
                if (VR_IsSelectedLightBeamFace(hidden, mesh->faces[face]))
                    continue;
                indices[output++] = mesh->faces[face].poly.idx[0];
                indices[output++] = mesh->faces[face].poly.idx[1];
                indices[output++] = mesh->faces[face].poly.idx[2];
            }
            return 1;
        }
    }
    return 0;
}

/* The native-world renderer needs the per-face material data before the
 * historical XYZRHW conversion. Keep these layouts local: they are the
 * RenderPoly layouts used by render_poly.cpp, not a new engine vertex type. */
struct VRPolyVertex {
    float x, y, z, rhw;
    u32 color, specular;
};
struct VRPolyTexVertex {
    float x, y, z, rhw;
    u32 color, specular;
    float u, v;
};

#ifdef SDW_ENABLE_VR
static bool VR_IsHubDoor2Mesh(const WorldObj *object, const Mesh *mesh)
{
    const char *enabled = getenv("SDW_VR_HUB_DOOR2_TRANSPARENCY");
    if (!enabled || strcmp(enabled, "1") || VR_NativeFpsGetScene() != SCENE_HUB ||
        mesh->vertexCount != 207 || mesh->faceCount != 175 || !g_pDav)
        return false;
    const WarFile &war = g_pDav->war;
    if (!war.header || !war.table || !war.blob || war.header->resourceCount <= 222)
        return false;
    const u32 resource = war.table[222];
    return ((resource >> 24) & WAR_RES_TYPE_MASK) == WAR_RES_MESH_B &&
           (const void *)object->inst_model == war.blob + (resource & 0xffffff);
}

static u32 VR_HubDoor2Material(const RenderPoly &face, u32 page)
{
    // Scene.WAR 222, two plant quads (DAV ID 121) and two seven-triangle
    // strips (IDs 176 and 175). The same atlas pages serve other scenery.
    unsigned first, last;
    u32 flags;
    if (page == 12 && face.poly.idx[0] <= 17) {
        first = 11;
        last = 17;
        flags = VR_TRIANGLE_HUB_DOOR2_CUTOUT;
    } else if (page == 12) {
        first = 153;
        last = 161;
        flags = VR_TRIANGLE_HUB_DOOR2_ALPHA;
    } else if (page == 14) {
        first = 162;
        last = 170;
        flags = VR_TRIANGLE_WORLD_ADD;
    } else {
        return 0;
    }
    for (unsigned corner = 0; corner < 3; ++corner)
        if (face.poly.idx[corner] < first || face.poly.idx[corner] > last)
            return 0;
    return flags;
}

static unsigned VR_Level1ChimneyReverseFaces(const WorldObj *object, const Mesh *mesh)
{
    const char *enabled = getenv("SDW_VR_LEVEL1_CHIMNEY_WORLD_BLEND");
    if (!enabled || strcmp(enabled, "1") || VR_NativeFpsGetScene() != SCENE_LVL_01 ||
        mesh->vertexCount != 8 || mesh->faceCount != 12 || !g_pDav)
        return 0;
    const WarFile &war = g_pDav->war;
    if (!war.header || !war.table || !war.blob || war.header->resourceCount <= 221)
        return 0;
    const u32 resource = war.table[221];
    if (((resource >> 24) & WAR_RES_TYPE_MASK) != WAR_RES_MESH ||
        (const void *)object->inst_model != war.blob + (resource & 0xffffff) ||
        !(VR_GetTexturePageStateFlags(10) & RSF_BLEND_ADD))
        return 0;

    // Classic culls one face per pair. Native WORLD has no culling, so reuse
    // one copy only after checking that its reverse has identical UVs and colors.
    const unsigned pairs[][2] = {{0, 2}, {1, 3}, {4, 5}, {6, 7}, {8, 9}, {10, 11}};
    unsigned reverseFaces = 0;
    for (const auto &pair : pairs) {
        const RenderPoly &front = mesh->faces[pair[0]], &back = mesh->faces[pair[1]];
        const u32 material = RPOLY_F_8000 | (RPOLY_TEXTURED_BASE + 10);
        if (front.type != material || back.type != material)
            return 0;
        const auto *a = (const VRPolyTexVertex *)front.verts;
        const auto *b = (const VRPolyTexVertex *)back.verts;
        for (unsigned i = 0; i < 3; ++i) {
            const unsigned j = 2 - i;
            // Rectangle 217 at (64,132), 64x64 in the 256x256 atlas.
            if (front.poly.idx[i] >= 8 || front.poly.idx[i] != back.poly.idx[j] ||
                a[i].color != b[j].color || a[i].u != b[j].u || a[i].v != b[j].v ||
                a[i].u < 64.0f / 256 || a[i].u >= 128.0f / 256 ||
                a[i].v < 132.0f / 256 || a[i].v >= 196.0f / 256)
                return 0;
        }
        reverseFaces |= 1u << pair[1];
    }
    return reverseFaces;
}

static bool VR_IsLevel2EntranceBeam(const WorldObj *object, const Mesh *mesh)
{
    const char *enabled = getenv("SDW_VR_LEVEL2_ENTRANCE_BEAMS");
    if (!enabled || strcmp(enabled, "1") || VR_NativeFpsGetScene() != SCENE_LVL_02 ||
        mesh->vertexCount != 24 || mesh->faceCount != 36 || !g_pDav)
        return false;
    const WarFile &war = g_pDav->war;
    if (!war.header || !war.table || !war.blob || !(VR_GetTexturePageStateFlags(12) & RSF_BLEND_ADD))
        return false;
    const unsigned resources[] = {216, 218, 219};
    bool match = false;
    for (unsigned index : resources) {
        if (index >= war.header->resourceCount)
            continue;
        const u32 resource = war.table[index];
        if (((resource >> 24) & WAR_RES_TYPE_MASK) == WAR_RES_MESH &&
            (const void *)object->inst_model == war.blob + (resource & 0xffffff)) {
            match = true;
            break;
        }
    }
    if (!match)
        return false;

    // All 36 faces of each beam use DAV ID 384, a 4x4 atlas swatch at (52,31).
    // Other meshes on page 12 keep their current state.
    for (unsigned i = 0; i < mesh->faceCount; ++i) {
        const RenderPoly &face = mesh->faces[i];
        if (face.type != (RPOLY_F_8000 | (RPOLY_TEXTURED_BASE + 12)))
            return false;
        const auto *vertices = (const VRPolyTexVertex *)face.verts;
        for (unsigned corner = 0; corner < 3; ++corner)
            if (vertices[corner].u < 52.0f / 256 || vertices[corner].u >= 56.0f / 256 ||
                vertices[corner].v < 31.0f / 256 || vertices[corner].v >= 35.0f / 256)
                return false;
    }
    return true;
}

enum VRLevel2MaterialScope {
    VR_LEVEL2_WORLD_FOLIAGE = 1u,
    VR_LEVEL2_WORLD_ADDITIONAL = 2u,
    VR_LEVEL2_DYNAMIC_MATERIALS = 4u,
    VR_LEVEL2_BUTTERFLY = 8u
};

static bool VR_Level2MaterialAlphaEnabled()
{
    const char *enabled = getenv("SDW_VR_LEVEL2_MATERIAL_ALPHA");
    return enabled && strcmp(enabled, "1") == 0 && VR_NativeFpsGetScene() == SCENE_LVL_02;
}

struct VRAtlasMaterial {
    u32 page, x, y, width, height, scope, flags;
};

template <size_t N>
static u32 VR_MatchAtlasMaterial(u32 page, const VRPolyTexVertex *vertices, unsigned scope,
                                 const VRAtlasMaterial (&materials)[N])
{
    const unsigned pageState = VR_GetTexturePageStateFlags(page);
    for (const auto &rect : materials) {
        const unsigned blend = (rect.flags & VR_TRIANGLE_WORLD_ADD) ? RSF_BLEND_ADD : RSF_BLEND_ALPHA;
        if (page != rect.page || !(scope & rect.scope) || !(pageState & blend))
            continue;
        bool inside = true;
        for (unsigned corner = 0; corner < 3; ++corner) {
            const float u = vertices[corner].u * 256, v = vertices[corner].v * 256;
            inside &= u >= rect.x && u < rect.x + rect.width && v >= rect.y && v < rect.y + rect.height;
        }
        if (inside)
            return rect.flags;
    }
    return 0;
}

static u32 VR_Level2AlphaMaterial(u32 material, const VRPolyTexVertex *vertices, unsigned scope)
{
    if (material < RPOLY_TEXTURED_BASE + 8 || material > RPOLY_TEXTURED_BASE + 11)
        return 0;

    // Lvl-02.DAV. Select by atlas rectangle because each page also holds other materials.
    static const VRAtlasMaterial materials[] = {
        {9, 160, 180, 64, 63, VR_LEVEL2_WORLD_FOLIAGE, VR_TRIANGLE_LEVEL2_FOLIAGE_CUTOUT}, // 213
        {8,  32,  71, 64, 63, VR_LEVEL2_WORLD_FOLIAGE, VR_TRIANGLE_LEVEL2_FOLIAGE_CUTOUT}, // 214
        {8,  32, 134, 64, 63, VR_LEVEL2_WORLD_FOLIAGE, VR_TRIANGLE_WORLD_SORTED_ALPHA},  // 215
        {8,   0,   8, 64, 63, VR_LEVEL2_WORLD_FOLIAGE, VR_TRIANGLE_WORLD_SORTED_ALPHA},  // 216
        {11,  0,  60, 48, 48, VR_LEVEL2_WORLD_ADDITIONAL, VR_TRIANGLE_CULLED_CUTOUT}, // 178
        {9, 188,   0, 48, 48, VR_LEVEL2_WORLD_ADDITIONAL, VR_TRIANGLE_CULLED_CUTOUT}, // 226
        {9,  60, 120, 60, 60, VR_LEVEL2_DYNAMIC_MATERIALS, VR_TRIANGLE_CULLED_CUTOUT}, // 82
        {11, 48,  60, 60, 60, VR_LEVEL2_DYNAMIC_MATERIALS, VR_TRIANGLE_CULLED_CUTOUT}, // 83
        {11,  0,   0, 60, 60, VR_LEVEL2_DYNAMIC_MATERIALS, VR_TRIANGLE_CULLED_CUTOUT}, // 84
        {10, 128, 224, 32, 32, VR_LEVEL2_DYNAMIC_MATERIALS, VR_TRIANGLE_CULLED_CUTOUT}, // 94
        {9, 128, 212, 32, 44, VR_LEVEL2_DYNAMIC_MATERIALS, VR_TRIANGLE_CULLED_CUTOUT}, // 119
        {9, 128,  92, 20, 16, VR_LEVEL2_BUTTERFLY, VR_TRIANGLE_CULLED_CUTOUT}, // 138
        {8, 220, 103, 20, 16, VR_LEVEL2_BUTTERFLY, VR_TRIANGLE_CULLED_CUTOUT}  // 139
    };
    return VR_MatchAtlasMaterial(material - RPOLY_TEXTURED_BASE, vertices, scope, materials);
}

enum VRLevel3MaterialScope {
    VR_LEVEL3_WORLD_SPRITES = 1u,
    VR_LEVEL3_DYNAMIC_SPRITES = 2u,
    VR_LEVEL3_WORLD_LIGHTS = 4u
};

static unsigned VR_Level3MaterialScope(bool world)
{
    if (VR_NativeFpsGetScene() != SCENE_LVL_03)
        return 0;
    unsigned scope = 0;
    const char *sprites = getenv("SDW_VR_LEVEL3_MATERIAL_ALPHA");
    if (sprites && strcmp(sprites, "1") == 0)
        scope |= world ? VR_LEVEL3_WORLD_SPRITES : VR_LEVEL3_DYNAMIC_SPRITES;
    const char *lights = getenv("SDW_VR_LEVEL3_LIGHTS");
    if (world && lights && strcmp(lights, "1") == 0)
        scope |= VR_LEVEL3_WORLD_LIGHTS;
    return scope;
}

static u32 VR_Level3AlphaMaterial(u32 material, const VRPolyTexVertex *vertices, unsigned scope)
{
    const u32 type = material & ~RPOLY_F_8000;
    if (type < RPOLY_TEXTURED_BASE + 8 || type > RPOLY_TEXTURED_BASE + 12)
        return 0;

    // Lvl-03.DAV. Gouraud and flat faces use the same authored rectangle and page state.
    constexpr u32 world = VR_LEVEL3_WORLD_SPRITES, dynamic = VR_LEVEL3_DYNAMIC_SPRITES;
    constexpr u32 light = VR_LEVEL3_WORLD_LIGHTS, cutout = VR_TRIANGLE_CULLED_CUTOUT;
    constexpr u32 alpha = VR_TRIANGLE_WORLD_SORTED_ALPHA;
    constexpr u32 add = VR_TRIANGLE_WORLD_ADD | VR_TRIANGLE_WORLD_CULLED_ADD;
    static const VRAtlasMaterial materials[] = {
        {11,  0, 192, 64, 64, world | dynamic, cutout}, // 78, tree trunks
        { 9,192, 120, 64, 64, world, cutout},  // 217, foliage
        { 9,128, 120, 64, 64, world, cutout},  // 218
        { 9,192,  24, 64, 64, world, cutout},  // 219
        { 9,128,  24, 64, 64, world, cutout},  // 220
        { 8,128,   0, 64, 64, world, cutout},  // 233, portraits
        { 8,  0, 126, 64, 64, world, cutout},  // 234
        { 8, 64,  95, 64, 64, world, cutout},  // 236, rails
        {11, 16,  64, 64, 64, world, alpha},   // 231, graded strips
        {11, 16,   0, 64, 64, world, alpha},   // 232
        {12,  0,  63, 64, 63, world, add},     // 210, additive blue sheets
        {12,  0,   0, 64, 63, world, add},     // 211
        {12, 64,   0, 64, 63, world, add},     // 212
        {12, 48, 134,  8,  8, light, add},     // 223, colored volume (WAR 253)
        {12, 48, 126,  8,  8, light, add},     // 139, vertex-colored glow (WAR 162/163)
        {12,  0, 158, 32, 64, light, add},     // 235, flames (WAR 163)
        { 9,  0, 184, 32, 32, dynamic, cutout}, // 82, Daffy
        { 9, 96, 184, 32, 16, dynamic, cutout}, // 104, Sam
        { 9,224, 184, 32, 44, dynamic, cutout}, // 109, sleeping sheep
        { 8,224, 128, 20, 16, dynamic, cutout}, // 150, butterfly wings
        { 8,224, 112, 20, 16, dynamic, cutout}  // 151
    };
    return VR_MatchAtlasMaterial(type - RPOLY_TEXTURED_BASE, vertices, scope, materials);
}

enum VRLevel4MaterialScope {
    VR_LEVEL4_WORLD_MATERIALS = 1u,
    VR_LEVEL4_DYNAMIC_MATERIALS = 2u,
    VR_LEVEL4_WORLD_LIGHTS = 4u
};

static unsigned VR_Level4MaterialScope(bool world)
{
    if (VR_NativeFpsGetScene() != SCENE_LVL_04)
        return 0;
    unsigned scope = 0;
    const char *materials = getenv("SDW_VR_LEVEL4_MATERIAL_ALPHA");
    if (materials && strcmp(materials, "1") == 0)
        scope |= world ? VR_LEVEL4_WORLD_MATERIALS : VR_LEVEL4_DYNAMIC_MATERIALS;
    const char *lights = getenv("SDW_VR_LEVEL4_LIGHTS");
    if (world && lights && strcmp(lights, "1") == 0)
        scope |= VR_LEVEL4_WORLD_LIGHTS;
    return scope;
}

static u32 VR_Level4AlphaMaterial(u32 material, const VRPolyTexVertex *vertices, unsigned scope)
{
    const u32 type = material & ~RPOLY_F_8000;
    if (type < RPOLY_TEXTURED_BASE + 6 || type > RPOLY_TEXTURED_BASE + 10)
        return 0;

    // Lvl-04.DAV. Rectangles sharing a page can have different alpha coverage.
    constexpr u32 world = VR_LEVEL4_WORLD_MATERIALS, dynamic = VR_LEVEL4_DYNAMIC_MATERIALS;
    constexpr u32 light = VR_LEVEL4_WORLD_LIGHTS, cutout = VR_TRIANGLE_CULLED_CUTOUT;
    constexpr u32 alpha = VR_TRIANGLE_WORLD_SORTED_ALPHA;
    constexpr u32 add = VR_TRIANGLE_WORLD_ADD | VR_TRIANGLE_WORLD_CULLED_ADD;
    static const VRAtlasMaterial materials[] = {
        {10,  16,   4,  8,  8, light, add},   // 210, WAR WORLD 160
        {10,  88, 128, 64, 32, world, add},   // 199, water
        {10,  44,  20, 64, 32, world, add},   // 204, waves
        { 9,   0, 168, 64, 64, world, cutout}, // 205, foliage
        { 7, 128,  64, 64, 64, world, cutout}, // 206
        { 7,  64,  64, 64, 64, world, cutout}, // 207
        { 7,   0,  64, 64, 64, world, alpha}, // 208, graded strips
        { 6,  64,  92, 64, 64, world, alpha}, // 209
        { 6,   0, 156, 64, 64, world, alpha}, // 214
        { 6,   0,  92, 64, 64, world, alpha}, // 215
        { 7, 188, 160, 48, 64, dynamic, cutout}, // 134, tree trunks
        { 7, 124, 128, 48, 64, dynamic, cutout}, // 138
        { 7,  64, 220, 32, 32, dynamic, cutout}, // 65, fan
        { 6, 224, 236, 32, 16, dynamic, cutout}, // 75, Sam
        { 9,  64, 168, 60, 60, dynamic, cutout}, // 89, animated foliage
        { 9,  60,  44, 60, 60, dynamic, cutout}, // 90
        { 7,  64, 128, 60, 60, dynamic, cutout}, // 91
        { 9,   0,  44, 60, 60, dynamic, cutout}, // 97
        { 6,  60,  32, 32, 32, dynamic, cutout}, // 107
        { 6,   0,   0, 32, 32, dynamic, cutout}, // 108
        { 6,   0,  32, 60, 60, dynamic, cutout}, // 109
        { 9,   0,   0, 32, 44, dynamic, cutout}, // 114, sleeping sheep
        { 7,  64,  24, 32, 32, dynamic, cutout}, // 121, DaffyElf
        { 7,  96, 188, 16, 16, dynamic, cutout}, // 123
        { 7, 188, 224, 32, 32, dynamic, alpha}, // 125
        { 7,  32, 224, 32, 32, dynamic, cutout}, // 126
        { 6, 192, 236, 16, 16, dynamic, cutout}, // 147, leaf
        { 6, 176, 236, 16, 16, dynamic, cutout}, // 148
        {10, 128,  52, 64, 32, dynamic, add}, // 70, raft
        {10,   0, 136, 44, 44, dynamic, add}, // 115, sheep splash
        {10,   0,  20, 44, 52, dynamic, add}, // 116
        {10,   0,   0, 16, 20, dynamic, add}  // 117
    };
    return VR_MatchAtlasMaterial(type - RPOLY_TEXTURED_BASE, vertices, scope, materials);
}

enum VRHubMaterialScope {
    VR_HUB_WORLD_ALPHA = 1u,
    VR_HUB_DYNAMIC_ALPHA = 2u,
    VR_HUB_WORLD_LIGHTS = 4u,
    VR_HUB_DYNAMIC_LIGHTS = 8u
};

static unsigned VR_HubMaterialScope(bool world)
{
    if (VR_NativeFpsGetScene() != SCENE_HUB)
        return 0;
    const char *alpha = getenv("SDW_VR_HUB_MATERIAL_ALPHA");
    const char *lights = getenv("SDW_VR_HUB_WORLD_LIGHTS");
    return (alpha && strcmp(alpha, "1") == 0 ? (world ? VR_HUB_WORLD_ALPHA : VR_HUB_DYNAMIC_ALPHA) : 0u) |
           (lights && strcmp(lights, "1") == 0 ? (world ? VR_HUB_WORLD_LIGHTS : VR_HUB_DYNAMIC_LIGHTS) : 0u);
}

static u32 VR_HubAtlasMaterial(u32 type, const VRPolyTexVertex *vertices, unsigned flags, unsigned scope)
{
    // Keep the validated Door 2 faces and the existing Crowd route ahead of the atlas fallback.
    constexpr u32 existing = VR_TRIANGLE_SKY | VR_TRIANGLE_HUB_DOOR2_CUTOUT | VR_TRIANGLE_HUB_DOOR2_ALPHA |
                             VR_TRIANGLE_WORLD_ADD | VR_TRIANGLE_HUB_SPRITE;
    if (!scope || (flags & existing) || type < RPOLY_TEXTURED_BASE + 7 || type > RPOLY_TEXTURED_BASE + 14)
        return 0;

    constexpr u32 world = VR_HUB_WORLD_ALPHA, dynamic = VR_HUB_DYNAMIC_ALPHA;
    constexpr u32 worldLight = VR_HUB_WORLD_LIGHTS, dynamicLight = VR_HUB_DYNAMIC_LIGHTS;
    constexpr u32 cutout = VR_TRIANGLE_CULLED_CUTOUT, blend = VR_TRIANGLE_WORLD_SORTED_ALPHA;
    constexpr u32 add = VR_TRIANGLE_WORLD_ADD | VR_TRIANGLE_WORLD_CULLED_ADD | VR_TRIANGLE_CAMPAIGN_SORTED;
    // Scene.DAV. Rectangles, not entire atlas pages, carry alpha of these shapes.
    static const VRAtlasMaterial materials[] = {
        { 7, 128, 128, 48, 32, world, cutout}, // 11, crayon
        { 7, 240,  48,  8,  8, world, blend},  // 61, translucent colored surfaces
        {10, 192, 127, 64, 64, world, cutout}, // 139
        {12, 192, 174, 64, 64, world, cutout}, // 154, plants
        {13,   0,  48, 64, 64, world, blend},  // 160
        {12, 128,  63, 64, 63, world, blend},  // 165, vortex particles
        {13,  64,  64, 64, 64, world, blend},  // 175, graded foliage
        {13,   0, 112, 64, 64, world, blend},  // 176
        {12, 192,  40, 64, 64, world, cutout}, // 190, vegetation
        {10, 128,  64, 64, 64, world, blend},  // 191
        { 9,  96, 224, 64, 32, world, cutout}, // 192
        {10,   0, 192, 32, 64, world, cutout}, // 209
        {10, 128,   0, 32, 64, world, cutout}, // 210
        { 7, 240, 160, 16, 16, dynamic, cutout}, // 71, DaffyScene
        { 9, 160, 224, 32, 32, dynamic, cutout}, // 77
        {11,   0,   0, 64, 64, dynamic, blend}, // 79, DoorLevel
        { 7, 240,  56,  8,  8, dynamic, blend}, // 80
        {11, 184, 128, 64, 63, dynamic, cutout}, // 96, animated WORLD 107
        {12,  64,   0, 64, 63, dynamic, cutout}, // 101
        {12,  64,  63, 64, 63, dynamic, cutout}, // 103
        {12,   0, 189, 64, 63, dynamic, cutout}, // 105
        { 8, 128, 152, 64, 63, dynamic, cutout}, // 222
        { 8,   0, 184, 64, 63, dynamic, cutout}, // 224
        {10, 160,   0, 64, 63, dynamic, cutout}, // 225
        { 8, 192,   0, 64, 63, dynamic, cutout}, // 226
        { 8,   0, 120, 64, 64, dynamic, cutout}, // 228
        { 7, 128,   0, 64, 64, dynamic, cutout}, // 229
        { 7,  64,  96, 64, 64, dynamic, cutout}, // 230
        {13,  64,   0, 64, 64, dynamic, cutout}, // 231
        { 7,   0, 128, 64, 64, dynamic, cutout}, // 232
        { 7,  64,   0, 64, 64, dynamic, cutout}, // 233
        { 7,   0,  64, 64, 64, dynamic, cutout}, // 234
        { 7,   0,   0, 64, 64, dynamic, cutout}, // 235
        {14,  32,   4,  8,  8, worldLight, add}, // 134, vertex-colored lighting
        {14,  32,  12,  8,  8, worldLight, add}, // 149, beam volumes
        {14,   0,  32, 64, 63, worldLight, add}, // 208, additive vortex
        {14,  88,  64, 32, 16, dynamicLight, add} // 78, DoorLevel
    };
    return VR_MatchAtlasMaterial(type - RPOLY_TEXTURED_BASE, vertices, scope, materials);
}

extern "C" unsigned VR_CampaignBlendModes(void)
{
    const int scene = VR_NativeFpsGetScene();
    // Keep the validated hub and first three levels on their targeted treatments.
    // Menu, video and cutscene scenes use their existing presentation path.
    if (scene < 0 || scene >= SCENE_LEVEL_COUNT || (scene >= SCENE_LVL_01 && scene <= SCENE_LVL_03))
        return 0;
    const char *alpha = getenv("SDW_VR_CAMPAIGN_ALPHA");
    const char *lights = getenv("SDW_VR_CAMPAIGN_LIGHTS");
    return (alpha && strcmp(alpha, "1") == 0 ? RSF_BLEND_ALPHA : 0u) |
           (lights && strcmp(lights, "1") == 0 ? RSF_BLEND_ADD : 0u);
}

static u32 VR_CampaignMaterial(u32 type, unsigned existingFlags, unsigned modes)
{
    constexpr u32 authoredOverrides = VR_TRIANGLE_SKY | VR_TRIANGLE_HUB_SPRITE |
        VR_TRIANGLE_HUB_DOOR2_CUTOUT | VR_TRIANGLE_HUB_DOOR2_ALPHA | VR_TRIANGLE_CAVE_LIGHT |
        VR_TRIANGLE_CULLED_CUTOUT | VR_TRIANGLE_LEVEL2_FOLIAGE_CUTOUT |
        VR_TRIANGLE_WORLD_SORTED_ALPHA | VR_TRIANGLE_WORLD_ADD;
    if (!modes || (existingFlags & authoredOverrides))
        return 0;
    const unsigned state = type >= RPOLY_TEXTURED_BASE ? VR_GetTexturePageStateFlags(type - RPOLY_TEXTURED_BASE) :
                           type == RPOLY_ADD ? RSF_BLEND_ADD : type == RPOLY_BLEND ? RSF_BLEND_ALPHA : 0u;
    // Standard historical mesh submissions select depth-tested, sorted alpha or addition.
    if ((state & (RSF_BLEND_ADD | RSF_BLEND_ALPHA)) == RSF_BLEND_ADD && (modes & RSF_BLEND_ADD))
        return VR_TRIANGLE_WORLD_ADD | VR_TRIANGLE_WORLD_CULLED_ADD | VR_TRIANGLE_CAMPAIGN_SORTED;
    if ((state & (RSF_BLEND_ADD | RSF_BLEND_ALPHA)) == RSF_BLEND_ALPHA && (modes & RSF_BLEND_ALPHA))
        return VR_TRIANGLE_WORLD_SORTED_ALPHA;
    return 0;
}

static unsigned VR_CollectedMaterialModes()
{
    // Wheel's stage has blended panels (including the purple floor) and additive lights.
    return VR_TitleMenu_UsesWheelPresentation() ? RSF_BLEND_ALPHA | RSF_BLEND_ADD : VR_CampaignBlendModes();
}
#endif

extern "C" int VR_CopyStaticWorldTriangles(unsigned ordinal, VRWorldTriangle *triangles,
                                            unsigned capacity, unsigned *triangleCount)
{
    WorldObj *object;
    Mesh *mesh;
    void *raw;
    u32 bytes;
    if (triangleCount)
        *triangleCount = 0;
    if (!g_worldObjs)
        return 0;
    for (u32 objectIndex = 0; objectIndex < g_worldObjCount; objectIndex++) {
        object = g_worldObjs[objectIndex];
        if (!object || !object->inst_model)
            continue;
        /* Sky objects are kept in the historical object list with kind 0.
         * Other kind-0 objects remain excluded from this static-world path. */
        if (object->inst_kind > 3 ||
            (object->inst_kind < 1 && object->inst_mode != INST_MODE_WAR_SKY))
            continue;
        mesh = (Mesh *)Texture_FindByResource(object->inst_model);
        if (!mesh || !mesh->vbPositions || !mesh->vertexCount || !mesh->faceCount)
            continue;
        if (ordinal) {
            ordinal--;
            continue;
        }
        const VRLightBeamSelection *hidden = VR_SelectHiddenLightBeam(object, mesh);
        bool caveBeam = false;
#ifdef SDW_ENABLE_VR
        const char *restoreBeams = getenv("SDW_VR_LVL01_LIGHT_BEAMS");
        if (VR_NativeFpsGetScene() == SCENE_LVL_01 && restoreBeams && strcmp(restoreBeams, "1") == 0) {
            caveBeam = VR_IsRestoredCaveBeam(hidden ? hidden : VR_MatchLightBeam(object, mesh));
            if (caveBeam)
                hidden = nullptr;
        }
#endif
        unsigned chimneyReverseFaces = 0;
#ifdef SDW_ENABLE_VR
        chimneyReverseFaces = VR_Level1ChimneyReverseFaces(object, mesh);
#endif
        const unsigned retained = mesh->faceCount - (hidden ? hidden->excluded : (chimneyReverseFaces ? 6 : 0));
        if (triangleCount)
            *triangleCount = retained;
        VR_LogHiddenLightBeam(hidden, objectIndex);
        if (!triangles)
            return 1;
        if (capacity < retained)
            return 0;
        if (mesh->vbPositions->Lock(DDLOCK_WAIT, &raw, &bytes) != 0)
            return 0;
#ifdef SDW_ENABLE_VR
        const bool hubDoor2 = VR_IsHubDoor2Mesh(object, mesh);
        const bool level2Beam = VR_IsLevel2EntranceBeam(object, mesh);
        const char *foliageSetting = getenv("SDW_VR_LEVEL2_FOLIAGE");
        const bool level2Foliage = VR_NativeFpsGetScene() == SCENE_LVL_02 &&
                                   foliageSetting && strcmp(foliageSetting, "1") == 0;
        unsigned level2Scope = level2Foliage ? VR_LEVEL2_WORLD_FOLIAGE : 0u;
        if (VR_Level2MaterialAlphaEnabled())
            level2Scope |= VR_LEVEL2_WORLD_ADDITIONAL;
        const unsigned level3Scope = VR_Level3MaterialScope(true);
        const unsigned level4Scope = VR_Level4MaterialScope(true);
        const unsigned hubScope = VR_HubMaterialScope(true);
        const unsigned campaignModes = VR_CollectedMaterialModes();
#endif
        unsigned output = 0;
        for (u32 faceIndex = 0; faceIndex < mesh->faceCount; faceIndex++) {
            RenderPoly &face = mesh->faces[faceIndex];
            if (VR_IsSelectedLightBeamFace(hidden, face))
                continue;
            if (chimneyReverseFaces && (chimneyReverseFaces & (1u << faceIndex)))
                continue;
            VRWorldTriangle &out = triangles[output++];
            u32 type = face.type & ~RPOLY_F_8000;
            for (u32 corner = 0; corner < 3; corner++) {
                u32 index = face.poly.idx[corner];
                const float *position = ((const float *)raw) + index * 3;
                out.positions[corner * 3 + 0] = position[0];
                out.positions[corner * 3 + 1] = position[1];
                out.positions[corner * 3 + 2] = position[2];
                out.uv[corner * 2 + 0] = 0.0f;
                out.uv[corner * 2 + 1] = 0.0f;
                out.colors[corner] = ((const VRPolyVertex *)face.verts)[corner].color;
            }
            out.materialType = face.type;
            out.texturePage = 0xffffffffu;
            out.flags = object->inst_mode == INST_MODE_WAR_SKY ? VR_TRIANGLE_SKY : 0;
            out.sourceId = 0;
            if (type >= RPOLY_TEXTURED_BASE) {
                const VRPolyTexVertex *v = (const VRPolyTexVertex *)face.verts;
                if (!(out.flags & VR_TRIANGLE_SKY)) {
                    out.texturePage = type - RPOLY_TEXTURED_BASE;
#ifdef SDW_ENABLE_VR
                    if (hubDoor2)
                        out.flags |= VR_HubDoor2Material(face, out.texturePage);
                    if (chimneyReverseFaces)
                        out.flags |= VR_TRIANGLE_WORLD_ADD;
                    if (level2Beam || caveBeam)
                        out.flags |= VR_TRIANGLE_WORLD_ADD | VR_TRIANGLE_WORLD_CULLED_ADD;
                    if (level2Scope)
                        out.flags |= VR_Level2AlphaMaterial(face.type, v, level2Scope);
                    if (level3Scope)
                        out.flags |= VR_Level3AlphaMaterial(face.type, v, level3Scope);
                    if (level4Scope)
                        out.flags |= VR_Level4AlphaMaterial(face.type, v, level4Scope);
                    out.flags |= VR_HubAtlasMaterial(type, v, out.flags, hubScope);
#endif
                    for (u32 corner = 0; corner < 3; corner++) {
                        out.uv[corner * 2 + 0] = v[corner].u;
                        out.uv[corner * 2 + 1] = v[corner].v;
                        out.colors[corner] = v[corner].color;
                    }
                }
            }
#ifdef SDW_ENABLE_VR
            out.flags |= VR_CampaignMaterial(type, out.flags, campaignModes);
#endif
        }
        mesh->vbPositions->Unlock();
        return 1;
    }
    return 0;
}

extern "C" void *VR_GetTexturePageSurface(unsigned page)
{
    if (!g_pPolyBin || page >= g_pPolyBin->texturePageCount || !g_pPolyBin->textures[page])
        return 0;
    return (void *)g_pPolyBin->textures[page]->GetSurface();
}

extern "C" unsigned VR_GetTexturePageStateFlags(unsigned page)
{
    if (!g_pPolyBin || page >= g_pPolyBin->texturePageCount || !g_pPolyBin->texStateFlags)
        return 0;
    return g_pPolyBin->texStateFlags[page];
}

extern "C" unsigned long long VR_GetStaticWorldSignature(void)
{
    u64 hash = 1469598103934665603ull;
    if (!g_worldObjs)
        return 0;
    hash ^= (u64)g_worldObjCount;
    hash *= 1099511628211ull;
    for (u32 index = 0; index < g_worldObjCount; index++) {
        WorldObj *object = g_worldObjs[index];
        if (!object || object->inst_kind < 1 || object->inst_kind > 3 || !object->inst_model)
            continue;
        hash ^= (u64)(uptr)object;
        hash *= 1099511628211ull;
        hash ^= (u64)(uptr)object->inst_model;
        hash *= 1099511628211ull;
        hash ^= (u64)object->inst_kind;
        hash *= 1099511628211ull;
    }
    return hash;
}

static VRWorldTriangle *g_vrDynamicTriangles;
static unsigned g_vrDynamicTriangleCount;
static unsigned g_vrHeadCandidateVertices;
static unsigned g_vrHeadMarkedVertices;
static unsigned g_vrHeadTriangles;
static unsigned g_vrRalphInstances;
static unsigned g_vrDynamicPasses;
static unsigned g_vrRigidInstances;
static unsigned g_vrRigidTriangles;
static unsigned g_vrRigidRockInstances;
static unsigned g_vrRigidMailboxInstances;
static unsigned g_vrRigidTraceFrame;
static unsigned g_vrDynamicTriangleCapacity;
static int g_vrDynamicCollectionActive;
#ifdef SDW_ENABLE_VR
struct PerfumeBillboard {
    float center[3];
    float halfSize;
    float uv[8];
    unsigned color, texturePage;
};
static PerfumeBillboard *s_perfumeBillboards;
static unsigned s_perfumeBillboardCount;
static unsigned s_perfumeBillboardCapacity;
#endif
static unsigned g_vrVisibilityCandidates;
static unsigned g_vrVisibilityScriptHidden;
static unsigned g_vrVisibilityTraceFrame;
static Mesh *g_vrAnimatedMesh;
static float *g_vrAnimatedPositions;
static unsigned char *g_vrAnimatedHeadVertices;
static unsigned g_vrAnimatedVertexCount;
static int g_vrAnimatedIsRalph;
static int g_vrAnimatedUseOpacity;
static float g_vrAnimatedOpacity = 1.0f;
static unsigned g_vrAnimatedMaterialFlags;
static int g_vrAnimatedJointHidesHead;
static float g_vrWolfEyeOffset[3];
static float g_vrWolfEyeMinY;
static float g_vrWolfEyeMaxY;

/* Copy one mesh's current world-space positions into the independent native
 * geometry list. Generic rigid instances resolve their model key here; the
 * elastic band passes the exact generated Mesh used by Mesh::DrawImmediate. */
static void VR_CaptureRigidMesh(Instance *instance, Mesh *mesh, const float *worldMatrix,
                                int elasticBand, int elasticState)
{
    void *raw;
    u32 bytes;
    ScnObject *object;
    u16 classId;
    u16 modelResource;

    unsigned rigidSourceId;
    unsigned rigidTrianglesBefore;
    int traceThisFrame;
    int elasticTraceThisFrame;
    int scaleGroundGadget = 0;
    float gadgetScale = 1.0f;
    float localMin[3], localMax[3], worldMin[3], worldMax[3];

    if (!VR_NativeVisibilityOverrideEnabled() || !instance || !mesh || !worldMatrix)
        return;
    object = (ScnObject *)instance;
    classId = object->GetClassId();
#ifdef SDW_ENABLE_VR
    const char *gadgetScaleEnabled = getenv("SDW_VR_GADGET_WORLD_SCALE_FIX");
    const char *gadgetScaleSetting = getenv("SDW_VR_GADGET_WORLD_SCALE");
    if (gadgetScaleEnabled && gadgetScaleEnabled[0] == '1' && gadgetScaleSetting && gadgetScaleSetting[0]) {
        const u32 classFlags = Scenaric_ClassFlags(classId);
        gadgetScale = Options_Polish() ? Options_Extra(VX_GADGET)/100.f : (float)atof(gadgetScaleSetting);
        if (gadgetScale < 0.1f) gadgetScale = 0.1f;
        if (gadgetScale > 4.0f) gadgetScale = 4.0f;
        scaleGroundGadget = (classFlags & (SCN_CF_INTERACTABLE | SCN_CF_INVENTORY_ITEM)) ==
                            (SCN_CF_INTERACTABLE | SCN_CF_INVENTORY_ITEM) &&
                            (!g_pWolf || g_pWolf->heldObject != object);
    }
#endif
    modelResource = instance->record ? instance->record[0] : 0xffff;
    rigidSourceId = g_vrRigidInstances + 1;
    rigidTrianglesBefore = g_vrRigidTriangles;
    traceThisFrame = getenv("SDW_VR_RIGID_TRACE") && getenv("SDW_VR_RIGID_TRACE")[0] == '1' &&
                     (g_vrRigidTraceFrame % 60) == 1;
    elasticTraceThisFrame = elasticBand && getenv("SDW_VR_ELASTIC_TRACE") &&
                            getenv("SDW_VR_ELASTIC_TRACE")[0] == '1' &&
                            (g_vrRigidTraceFrame % 60) == 1;
    if (!mesh || !mesh->vbPositions || !mesh->faces || !mesh->vertexCount || !mesh->faceCount)
        return;
    if (mesh->vbPositions->Lock(DDLOCK_WAIT, &raw, &bytes) != 0)
        return;

#ifdef SDW_ENABLE_VR
    const bool level2Materials = VR_Level2MaterialAlphaEnabled();
    const unsigned level3Scope = VR_Level3MaterialScope(false);
    const unsigned level4Scope = VR_Level4MaterialScope(false);
    const unsigned hubScope = VR_HubMaterialScope(false);
    const unsigned campaignModes = VR_CollectedMaterialModes();
#endif
    localMin[0] = localMin[1] = localMin[2] = 3.402823466e+38f;
    localMax[0] = localMax[1] = localMax[2] = -3.402823466e+38f;
    worldMin[0] = worldMin[1] = worldMin[2] = 3.402823466e+38f;
    worldMax[0] = worldMax[1] = worldMax[2] = -3.402823466e+38f;
    for (u32 vertexIndex = 0; vertexIndex < mesh->vertexCount; vertexIndex++) {
        const float *position = ((const float *)raw) + vertexIndex * 3;
        float transformed[3];
        for (u32 axis = 0; axis < 3; axis++) {
            if (position[axis] < localMin[axis]) localMin[axis] = position[axis];
            if (position[axis] > localMax[axis]) localMax[axis] = position[axis];
        }
        transformed[0] = position[0] * worldMatrix[0] + position[1] * worldMatrix[4] +
                         position[2] * worldMatrix[8] + worldMatrix[12];
        transformed[1] = position[0] * worldMatrix[1] + position[1] * worldMatrix[5] +
                         position[2] * worldMatrix[9] + worldMatrix[13];
        transformed[2] = position[0] * worldMatrix[2] + position[1] * worldMatrix[6] +
                         position[2] * worldMatrix[10] + worldMatrix[14];
        for (u32 axis = 0; axis < 3; axis++) {
            if (transformed[axis] < worldMin[axis]) worldMin[axis] = transformed[axis];
            if (transformed[axis] > worldMax[axis]) worldMax[axis] = transformed[axis];
        }
    }

    for (u32 faceIndex = 0; faceIndex < mesh->faceCount; faceIndex++) {
        RenderPoly &face = mesh->faces[faceIndex];
        if (g_vrDynamicTriangleCount == g_vrDynamicTriangleCapacity) {
            unsigned next = g_vrDynamicTriangleCapacity ? g_vrDynamicTriangleCapacity * 2 : 2048;
            VRWorldTriangle *grown = (VRWorldTriangle *)realloc(g_vrDynamicTriangles, next * sizeof(*grown));
            if (!grown)
                break;
            g_vrDynamicTriangles = grown;
            g_vrDynamicTriangleCapacity = next;
        }
        VRWorldTriangle &out = g_vrDynamicTriangles[g_vrDynamicTriangleCount++];
        const u32 type = face.type & ~RPOLY_F_8000;
        const VRPolyTexVertex *textured = (const VRPolyTexVertex *)face.verts;
        const VRPolyVertex *flat = (const VRPolyVertex *)face.verts;
        out.texturePage = type >= RPOLY_TEXTURED_BASE ? type - RPOLY_TEXTURED_BASE : 0xffffffffu;
        out.materialType = face.type;
        out.flags = VR_TRIANGLE_RIGID | (classId == CLASSID_ROCK ? VR_TRIANGLE_RIGID_ROCK : 0) |
                    (elasticBand ? VR_TRIANGLE_ELASTIC_BAND : 0);
#ifdef SDW_ENABLE_VR
        if (level2Materials)
            out.flags |= VR_Level2AlphaMaterial(face.type, textured, VR_LEVEL2_DYNAMIC_MATERIALS);
        if (level3Scope)
            out.flags |= VR_Level3AlphaMaterial(face.type, textured, level3Scope);
        if (level4Scope)
            out.flags |= VR_Level4AlphaMaterial(face.type, textured, level4Scope);
        out.flags |= VR_HubAtlasMaterial(type, textured, out.flags, hubScope);
        out.flags |= VR_CampaignMaterial(type, out.flags, campaignModes);
#endif
        out.sourceId = elasticBand ? (unsigned)elasticState : rigidSourceId;
        for (u32 corner = 0; corner < 3; corner++) {
            u32 index = face.poly.idx[corner];
            if (index >= mesh->vertexCount)
                index = 0;
            const float *position = ((const float *)raw) + index * 3;
            out.positions[corner * 3 + 0] = position[0] * worldMatrix[0] + position[1] * worldMatrix[4] +
                                            position[2] * worldMatrix[8] + worldMatrix[12];
            out.positions[corner * 3 + 1] = position[0] * worldMatrix[1] + position[1] * worldMatrix[5] +
                                            position[2] * worldMatrix[9] + worldMatrix[13];
            out.positions[corner * 3 + 2] = position[0] * worldMatrix[2] + position[1] * worldMatrix[6] +
                                            position[2] * worldMatrix[10] + worldMatrix[14];
            if (scaleGroundGadget) {
                out.positions[corner * 3 + 0] = (float)instance->pos.x +
                    (out.positions[corner * 3 + 0] - (float)instance->pos.x) * gadgetScale;
                out.positions[corner * 3 + 1] = (float)instance->pos.y +
                    (out.positions[corner * 3 + 1] - (float)instance->pos.y) * gadgetScale;
                out.positions[corner * 3 + 2] = (float)instance->pos.z +
                    (out.positions[corner * 3 + 2] - (float)instance->pos.z) * gadgetScale;
            }
            out.colors[corner] = flat[corner].color;
            /* The elastic band is a generated, untextured opaque mesh. Its
             * historical RGB values are stored as 0x00RRGGBB, while the VR
             * vertex format treats the high byte as alpha. Keep the opaque
             * D3D7 material opaque in the native VR pipeline. */
            if ((elasticBand || classId == CLASSID_ELASTIC) && face.type == RPOLY_OPAQUE)
                out.colors[corner] |= 0xff000000u;
            out.uv[corner * 2 + 0] = 0.0f;
            out.uv[corner * 2 + 1] = 0.0f;
            if (type >= RPOLY_TEXTURED_BASE) {
                out.colors[corner] = textured[corner].color;
                out.uv[corner * 2 + 0] = textured[corner].u;
                out.uv[corner * 2 + 1] = textured[corner].v;
            }
        }
        g_vrRigidTriangles++;
    }
    if (elasticTraceThisFrame) {
        const float *positions = (const float *)raw;
        Platform_Log("SheepDogVR elastic band source: state=%d vertices=%u faces=%u capturedTriangles=%u first=(%.3f,%.3f,%.3f) middle=(%.3f,%.3f,%.3f) last=(%.3f,%.3f,%.3f) bounds=(%.3f,%.3f,%.3f)-(%.3f,%.3f,%.3f)",
                     elasticState, (unsigned)mesh->vertexCount, (unsigned)mesh->faceCount,
                     (unsigned)(g_vrRigidTriangles - rigidTrianglesBefore),
                     (double)positions[0], (double)positions[1], (double)positions[2],
                     (double)positions[6], (double)positions[7], (double)positions[8],
                     (double)positions[12], (double)positions[13], (double)positions[14],
                     (double)worldMin[0], (double)worldMin[1], (double)worldMin[2],
                     (double)worldMax[0], (double)worldMax[1], (double)worldMax[2]);
    }
    mesh->vbPositions->Unlock();
    if (g_vrDynamicTriangleCount == 0)
        return;
    g_vrRigidInstances++;
    if (classId == CLASSID_ROCK) {
        g_vrRigidRockInstances++;
        if (traceThisFrame) {
            Platform_Log("SheepDogVR rigid trace: source=%u class=16 Rock modelResIdx=%u vertices=%u triangles=%u pos=(%d,%d,%d) localMin=(%.3f,%.3f,%.3f) localMax=(%.3f,%.3f,%.3f) worldMin=(%.3f,%.3f,%.3f) worldMax=(%.3f,%.3f,%.3f)",
                         rigidSourceId, (unsigned)modelResource, (unsigned)mesh->vertexCount, (unsigned)(g_vrRigidTriangles - rigidTrianglesBefore),
                         (int)instance->pos.x, (int)instance->pos.y, (int)instance->pos.z,
                         (double)localMin[0], (double)localMin[1], (double)localMin[2],
                         (double)localMax[0], (double)localMax[1], (double)localMax[2],
                         (double)worldMin[0], (double)worldMin[1], (double)worldMin[2],
                         (double)worldMax[0], (double)worldMax[1], (double)worldMax[2]);
            Platform_Log("SheepDogVR rigid matrix: source=%u [%+.6f %+.6f %+.6f %+.6f | %+.6f %+.6f %+.6f %+.6f | %+.6f %+.6f %+.6f %+.6f | %+.6f %+.6f %+.6f %+.6f]",
                         rigidSourceId,
                         (double)worldMatrix[0], (double)worldMatrix[1], (double)worldMatrix[2], (double)worldMatrix[3],
                         (double)worldMatrix[4], (double)worldMatrix[5], (double)worldMatrix[6], (double)worldMatrix[7],
                         (double)worldMatrix[8], (double)worldMatrix[9], (double)worldMatrix[10], (double)worldMatrix[11],
                         (double)worldMatrix[12], (double)worldMatrix[13], (double)worldMatrix[14], (double)worldMatrix[15]);
        }
    } else if (classId == CLASSID_MAILBOX) {
        g_vrRigidMailboxInstances++;
    }
}

/* Capture a rigid scenaric instance after its original world transform has
 * been built. This is used by ordinary interactable meshes such as rocks. */
extern "C" void VR_CaptureRigidInstance(void *instancePointer, const float *worldMatrix)
{
    Instance *instance = (Instance *)instancePointer;
    if (!instance || !instance->inst_model)
        return;
    VR_CaptureRigidMesh(instance, (Mesh *)Texture_FindByResource(instance->inst_model), worldMatrix, 0, 0);
}

extern "C" void VR_CaptureElasticBand(void *instancePointer, void *meshPointer, const float *worldMatrix, int state)
{
    VR_CaptureRigidMesh((Instance *)instancePointer, (Mesh *)meshPointer, worldMatrix, 1, state);
}

struct VRFpsDiagnosticState {
    unsigned frame;
    unsigned lastLoggedFrame;
    int hasMove;
    int hasRig;
    int hasModel;
    const char *path;
    int stickX, stickY, state, bodyYawUnits;
    int requestedX, requestedY, requestedZ;
    int appliedX, appliedY, appliedZ;
    float rigYaw;
    float modelYaw;
};
static VRFpsDiagnosticState g_vrFpsDiagnostic = {};

extern "C" int VR_NativeVisibilityOverrideEnabled(void)
{
#ifdef SDW_ENABLE_VR
    const char *dynamic = getenv("SDW_VR_NATIVE_DYNAMIC");
    const char *legacy = getenv("SDW_VR_NATIVE_HISTORICAL_VISIBILITY");
    const char *override = getenv("SDW_VR_NATIVE_IGNORE_HISTORICAL_VISIBILITY");
    if (!dynamic || dynamic[0] != '1')
        return 0;
    /* Native VR uses the independent collection by default. Keep an explicit
     * legacy switch for A/B diagnostics and accept the previous option name
     * with value 0 as a compatible way to disable the override. */
    if (legacy && legacy[0] == '1')
        return 0;
    if (override && override[0] == '0')
        return 0;
    return 1;
#else
    return 0;
#endif
}

extern "C" void VR_NativeVisibilityRecordSceneVisibility(int scriptVisible)
{
    if (!VR_NativeVisibilityOverrideEnabled())
        return;
    g_vrVisibilityCandidates++;
    if (!scriptVisible)
        g_vrVisibilityScriptHidden++;
}

extern "C" void VR_FpsDiagnosticBeginFrame(void)
{
    g_vrFpsDiagnostic.frame++;
    g_vrFpsDiagnostic.hasMove = 0;
    g_vrFpsDiagnostic.hasRig = 0;
    g_vrFpsDiagnostic.hasModel = 0;
}

extern "C" void VR_FpsDiagnosticRecordRig(float yaw)
{
    g_vrFpsDiagnostic.rigYaw = yaw;
    g_vrFpsDiagnostic.hasRig = 1;
}

extern "C" void VR_FpsDiagnosticRecordMove(const char *path, int stickX, int stickY, int state, int bodyYawUnits,
                                             int requestedX, int requestedY, int requestedZ,
                                             int appliedX, int appliedY, int appliedZ)
{
    g_vrFpsDiagnostic.path = path;
    g_vrFpsDiagnostic.stickX = stickX;
    g_vrFpsDiagnostic.stickY = stickY;
    g_vrFpsDiagnostic.state = state;
    g_vrFpsDiagnostic.bodyYawUnits = bodyYawUnits;
    g_vrFpsDiagnostic.requestedX = requestedX;
    g_vrFpsDiagnostic.requestedY = requestedY;
    g_vrFpsDiagnostic.requestedZ = requestedZ;
    g_vrFpsDiagnostic.appliedX = appliedX;
    g_vrFpsDiagnostic.appliedY = appliedY;
    g_vrFpsDiagnostic.appliedZ = appliedZ;
    g_vrFpsDiagnostic.hasMove = 1;
}

extern "C" void VR_FpsDiagnosticRecordModel(const float *worldMatrix)
{
    if (!worldMatrix)
        return;
    /* Mat44 stores row-vector transforms as m[row][column]. For the root
     * matrix with the 1/8 scale applied, m[2][0]/m[0][0] still gives its yaw. */
    g_vrFpsDiagnostic.modelYaw = (float)atan2(worldMatrix[8], worldMatrix[0]);
    g_vrFpsDiagnostic.hasModel = 1;
    const char *enabled = getenv("SDW_VR_FPS_SPATIAL_TRACE");
    if (!enabled || enabled[0] != '1' || g_vrFpsDiagnostic.lastLoggedFrame == g_vrFpsDiagnostic.frame ||
        !g_vrFpsDiagnostic.hasMove || !g_vrFpsDiagnostic.hasRig)
        return;
    g_vrFpsDiagnostic.lastLoggedFrame = g_vrFpsDiagnostic.frame;
    Platform_Log("SheepDogVR FPS spatial: frame=%u path=%s state=%d stick=(%d,%d) bodyYaw=%.2fdeg modelYaw=%.2fdeg rigYaw=%.2fdeg requested=(%d,%d,%d) applied=(%d,%d,%d)",
                 g_vrFpsDiagnostic.frame,
                 g_vrFpsDiagnostic.path ? g_vrFpsDiagnostic.path : "unknown",
                 g_vrFpsDiagnostic.state,
                 g_vrFpsDiagnostic.stickX, g_vrFpsDiagnostic.stickY,
                 (double)g_vrFpsDiagnostic.bodyYawUnits * 360.0 / 4096.0,
                 (double)g_vrFpsDiagnostic.modelYaw * 180.0 / 3.14159265358979323846,
                 (double)g_vrFpsDiagnostic.rigYaw * 180.0 / 3.14159265358979323846,
                 g_vrFpsDiagnostic.requestedX, g_vrFpsDiagnostic.requestedY, g_vrFpsDiagnostic.requestedZ,
                 g_vrFpsDiagnostic.appliedX, g_vrFpsDiagnostic.appliedY, g_vrFpsDiagnostic.appliedZ);
}

extern "C" void VR_BeginDynamicCollection(void)
{
    VrNeck().valid=false;
#ifdef SDW_ENABLE_VR
    s_perfumeBillboardCount = 0;
#endif
    const char *enabled = getenv("SDW_VR_NATIVE_DYNAMIC");
    const unsigned previousDynamicTriangles = g_vrDynamicTriangleCount;
    const unsigned previousRalphInstances = g_vrRalphInstances;
    g_vrRigidTraceFrame++;
    if (enabled && enabled[0] == '1')
        g_vrDynamicTriangleCount = 0;
    g_vrHeadCandidateVertices = 0;
    g_vrHeadMarkedVertices = 0;
    g_vrHeadTriangles = 0;
    g_vrRalphInstances = 0;
    g_vrDynamicPasses = 0;
    g_vrRigidInstances = 0;
    g_vrRigidTriangles = 0;
    g_vrRigidRockInstances = 0;
    g_vrRigidMailboxInstances = 0;
    g_vrDynamicCollectionActive = 1;
    if (VR_NativeVisibilityOverrideEnabled() && (g_vrVisibilityTraceFrame++ % 60) == 0)
        Platform_Log("SheepDogVR native visibility: historicalOverride=1 sceneCandidates=%u scriptHidden=%u previousDynamicTriangles=%u previousRalphInstances=%u",
                     g_vrVisibilityCandidates, g_vrVisibilityScriptHidden,
                     previousDynamicTriangles, previousRalphInstances);
    g_vrVisibilityCandidates = 0;
    g_vrVisibilityScriptHidden = 0;
}

extern "C" void VR_CaptureLightSpotTriangle(const float *p0, const float *p1, const float *p2,
                                               float u0, float v0, float u1, float v1, float u2, float v2,
                                               unsigned color, unsigned texturePage, int additive)
{
    const char *enabled = getenv("SDW_VR_NATIVE_DYNAMIC");
    const char *fix = getenv("SDW_VR_CAVE_LIGHT_FIX");
    if (!g_vrDynamicCollectionActive || !enabled || enabled[0] != '1' || !fix || fix[0] != '1' ||
        !p0 || !p1 || !p2)
        return;
    if (g_vrDynamicTriangleCount == g_vrDynamicTriangleCapacity) {
        unsigned next = g_vrDynamicTriangleCapacity ? g_vrDynamicTriangleCapacity * 2 : 2048;
        VRWorldTriangle *grown = (VRWorldTriangle *)realloc(g_vrDynamicTriangles, next * sizeof(*grown));
        if (!grown)
            return;
        g_vrDynamicTriangles = grown;
        g_vrDynamicTriangleCapacity = next;
    }
    VRWorldTriangle &out = g_vrDynamicTriangles[g_vrDynamicTriangleCount++];
    const float *positions[3] = {p0, p1, p2};
    const float uv[6] = {u0, v0, u1, v1, u2, v2};
    out.texturePage = texturePage;
    out.materialType = RPOLY_TEXTURED_BASE + texturePage;
    out.flags = VR_TRIANGLE_CAVE_LIGHT | (additive ? VR_TRIANGLE_CAVE_LIGHT_ADD : 0);
    out.sourceId = 0;
    for (unsigned corner = 0; corner < 3; corner++) {
        out.positions[corner * 3 + 0] = positions[corner][0];
        out.positions[corner * 3 + 1] = positions[corner][1];
        out.positions[corner * 3 + 2] = positions[corner][2];
        out.uv[corner * 2 + 0] = uv[corner * 2 + 0];
        out.uv[corner * 2 + 1] = uv[corner * 2 + 1];
        out.colors[corner] = color;
    }
}

#ifdef SDW_ENABLE_VR
static void CaptureDynamicQuad(const float *corners, const float *uv, unsigned color, unsigned texturePage,
                               unsigned flags)
{
    if (g_vrDynamicTriangleCapacity - g_vrDynamicTriangleCount < 2) {
        const unsigned capacity = g_vrDynamicTriangleCapacity ? g_vrDynamicTriangleCapacity * 2 : 2048;
        auto *grown = (VRWorldTriangle *)realloc(g_vrDynamicTriangles, capacity * sizeof(VRWorldTriangle));
        if (!grown)
            return;
        g_vrDynamicTriangles = grown;
        g_vrDynamicTriangleCapacity = capacity;
    }

    static const unsigned indices[2][3] = {{0, 1, 2}, {2, 3, 0}};
    for (const auto &face : indices) {
        auto &out = g_vrDynamicTriangles[g_vrDynamicTriangleCount++];
        out.texturePage = texturePage;
        out.materialType = RPOLY_TEXTURED_BASE + texturePage;
        out.flags = flags;
        out.sourceId = 0;
        for (unsigned i = 0; i < 3; ++i) {
            memcpy(out.positions + i * 3, corners + face[i] * 3, 3 * sizeof(float));
            memcpy(out.uv + i * 2, uv + face[i] * 2, 2 * sizeof(float));
            out.colors[i] = color;
        }
    }
}

extern "C" void VR_CaptureGroundParticle(const float *corners, const float *uv, unsigned color, unsigned texturePage,
                                         unsigned effect)
{
    const bool footprint = effect == VR_TRIANGLE_SNOW_FOOTPRINT;
    if (!g_vrDynamicCollectionActive || (!footprint && effect != VR_TRIANGLE_MINE_RING) ||
        !(VR_GetTexturePageStateFlags(texturePage) & (footprint ? RSF_BLEND_ALPHA : RSF_BLEND_ADD)) ||
        !VR_GetTexturePageSurface(texturePage))
        return;
    CaptureDynamicQuad(corners, uv, color, texturePage,
                       effect | (footprint ? VR_TRIANGLE_WORLD_SORTED_ALPHA :
                                 VR_TRIANGLE_WORLD_ADD | VR_TRIANGLE_CAMPAIGN_SORTED));
}

extern "C" void VR_CapturePerfumeBillboard(const float *center, float halfSize, const float *uv, unsigned color,
                                          unsigned texturePage)
{
    if (!g_vrDynamicCollectionActive || !(VR_GetTexturePageStateFlags(texturePage) & RSF_BLEND_ALPHA) ||
        !VR_GetTexturePageSurface(texturePage))
        return;
    if (s_perfumeBillboardCount == s_perfumeBillboardCapacity) {
        const unsigned capacity = s_perfumeBillboardCapacity ? s_perfumeBillboardCapacity * 2 : 32;
        auto *grown = (PerfumeBillboard *)realloc(s_perfumeBillboards, capacity * sizeof(PerfumeBillboard));
        if (!grown)
            return;
        s_perfumeBillboards = grown;
        s_perfumeBillboardCapacity = capacity;
    }
    auto &billboard = s_perfumeBillboards[s_perfumeBillboardCount++];
    memcpy(billboard.center, center, sizeof(billboard.center));
    memcpy(billboard.uv, uv, sizeof(billboard.uv));
    billboard.halfSize = halfSize;
    billboard.color = color;
    billboard.texturePage = texturePage;
}

extern "C" unsigned VR_GetPerfumeBillboardCount(void)
{
    return s_perfumeBillboardCount;
}

extern "C" void VR_BuildPerfumeBillboards(const float *right, const float *up)
{
    static const float offsets[4][2] = {{-1, 1}, {1, 1}, {1, -1}, {-1, -1}};
    for (unsigned i = 0; i < s_perfumeBillboardCount; ++i) {
        const auto &billboard = s_perfumeBillboards[i];
        float corners[4][3];
        for (unsigned corner = 0; corner < 4; ++corner)
            for (unsigned axis = 0; axis < 3; ++axis)
                corners[corner][axis] = billboard.center[axis] + billboard.halfSize *
                    (offsets[corner][0] * right[axis] + offsets[corner][1] * up[axis]);
        CaptureDynamicQuad(corners[0], billboard.uv, billboard.color, billboard.texturePage,
                           VR_TRIANGLE_PERFUME_SMOKE | VR_TRIANGLE_WORLD_SORTED_ALPHA);
    }
    s_perfumeBillboardCount = 0;
}
#endif

extern "C" void VR_SetWolfEyeOffset(float x, float y, float z, float minY, float maxY)
{
    g_vrWolfEyeOffset[0] = x;
    g_vrWolfEyeOffset[1] = y;
    g_vrWolfEyeOffset[2] = z;
    g_vrWolfEyeMinY = minY;
    g_vrWolfEyeMaxY = maxY;
}

extern "C" int VR_GetWolfEyeOffset(float *offset, float *minY, float *maxY)
{
    if (!offset)
        return 0;
    offset[0] = g_vrWolfEyeOffset[0];
    offset[1] = g_vrWolfEyeOffset[1];
    offset[2] = g_vrWolfEyeOffset[2];
    if (minY) *minY = g_vrWolfEyeMinY;
    if (maxY) *maxY = g_vrWolfEyeMaxY;
    return g_vrWolfEyeMaxY != g_vrWolfEyeMinY;
}

extern "C" void VR_BeginAnimatedInstance(void *meshPointer, unsigned vertexCount, int isRalph,
                                           int useOpacity, float instanceOpacity,
                                           unsigned materialFlags)
{
    Mesh *mesh = (Mesh *)meshPointer;
    void *raw;
    u32 bytes;
    g_vrAnimatedMesh = 0;
    g_vrAnimatedVertexCount = 0;
    g_vrAnimatedIsRalph = 0;
    g_vrAnimatedUseOpacity = 0;
    g_vrAnimatedOpacity = 1.0f;
    g_vrAnimatedMaterialFlags = 0;
    g_vrAnimatedJointHidesHead = 0;
    if (!mesh || !mesh->vbPositions || !mesh->faces || !vertexCount ||
        !getenv("SDW_VR_NATIVE_DYNAMIC") || getenv("SDW_VR_NATIVE_DYNAMIC")[0] != '1')
        return;
    if (isRalph) {
        g_vrRalphInstances++;
        g_vrDynamicPasses++;
    }
    if (mesh->vbPositions->Lock(DDLOCK_WAIT, &raw, &bytes) != 0)
        return;
    float *grown = (float *)realloc(g_vrAnimatedPositions, vertexCount * 3 * sizeof(float));
    if (!grown) {
        mesh->vbPositions->Unlock();
        return;
    }
    g_vrAnimatedPositions = grown;
    unsigned char *grownFlags = (unsigned char *)realloc(g_vrAnimatedHeadVertices, vertexCount);
    if (!grownFlags) {
        mesh->vbPositions->Unlock();
        return;
    }
    g_vrAnimatedHeadVertices = grownFlags;
    memset(g_vrAnimatedHeadVertices, 0, vertexCount);
    memcpy(g_vrAnimatedPositions, raw, vertexCount * 3 * sizeof(float));
    mesh->vbPositions->Unlock();
    g_vrAnimatedMesh = mesh;
    g_vrAnimatedVertexCount = vertexCount;
    g_vrAnimatedIsRalph = isRalph != 0;
    g_vrAnimatedUseOpacity = useOpacity != 0;
    if (instanceOpacity < 0.0f) instanceOpacity = 0.0f;
    if (instanceOpacity > 1.0f) instanceOpacity = 1.0f;
    g_vrAnimatedOpacity = instanceOpacity;
    g_vrAnimatedMaterialFlags = materialFlags;
}

extern "C" void VR_CaptureAnimatedPartEx(void *meshPointer, unsigned firstVertex, unsigned vertexCount,
                                           const float *worldMatrix, unsigned jointIndex);

extern "C" void VR_SetAnimatedJointContext(unsigned jointIndex, int hideInFirstPerson)
{
    (void)jointIndex;
    g_vrAnimatedJointHidesHead = hideInFirstPerson != 0;
}

extern "C" void VR_CaptureAnimatedPart(void *meshPointer, unsigned firstVertex, unsigned vertexCount,
                                        const float *worldMatrix)
{
    VR_CaptureAnimatedPartEx(meshPointer, firstVertex, vertexCount, worldMatrix, 0xffffffffu);
}

extern "C" void VR_CaptureAnimatedPartEx(void *meshPointer, unsigned firstVertex, unsigned vertexCount,
                                           const float *worldMatrix, unsigned jointIndex)
{
    const char *enabled = getenv("SDW_VR_NATIVE_DYNAMIC");
    Mesh *mesh = (Mesh *)meshPointer;
    void *raw;
    u32 bytes;
    if (!enabled || enabled[0] != '1' || mesh != g_vrAnimatedMesh || !mesh->vbPositions || !worldMatrix || !vertexCount ||
        firstVertex >= g_vrAnimatedVertexCount)
        return;
    if (mesh->vbPositions->Lock(DDLOCK_WAIT, &raw, &bytes) != 0)
        return;
    unsigned end = firstVertex + vertexCount;
    if (end > g_vrAnimatedVertexCount)
        end = g_vrAnimatedVertexCount;
    for (unsigned index = firstVertex; index < end; index++) {
        const float *p = ((const float *)raw) + index * 3;
        float *out = g_vrAnimatedPositions + index * 3;
        out[0] = p[0] * worldMatrix[0] + p[1] * worldMatrix[4] + p[2] * worldMatrix[8] + worldMatrix[12];
        out[1] = p[0] * worldMatrix[1] + p[1] * worldMatrix[5] + p[2] * worldMatrix[9] + worldMatrix[13];
        out[2] = p[0] * worldMatrix[2] + p[1] * worldMatrix[6] + p[2] * worldMatrix[10] + worldMatrix[14];
        if (g_vrAnimatedIsRalph && jointIndex != 0xffffffffu && g_vrAnimatedJointHidesHead) {
            g_vrHeadCandidateVertices++;
            if (!g_vrAnimatedHeadVertices[index]) {
                g_vrAnimatedHeadVertices[index] = 1;
                g_vrHeadMarkedVertices++;
            }
        }
    }
    mesh->vbPositions->Unlock();
}

extern "C" void VR_EndAnimatedInstance(void)
{
    Mesh *mesh = g_vrAnimatedMesh;
    if (!mesh || !g_vrAnimatedPositions)
        return;
#ifdef SDW_ENABLE_VR
    unsigned level2Scope = VR_Level2MaterialAlphaEnabled() ? VR_LEVEL2_DYNAMIC_MATERIALS : 0u;
    if (g_vrAnimatedMaterialFlags & VR_TRIANGLE_LEVEL2_BUTTERFLY_WING)
        level2Scope |= VR_LEVEL2_BUTTERFLY;
    const unsigned level3Scope = VR_Level3MaterialScope(false);
    const unsigned level4Scope = VR_Level4MaterialScope(false);
    const unsigned hubScope = VR_HubMaterialScope(false);
    const unsigned campaignModes = VR_CollectedMaterialModes();
#endif
    for (u32 faceIndex = 0; faceIndex < mesh->faceCount; faceIndex++) {
        RenderPoly &face = mesh->faces[faceIndex];
        if (g_vrDynamicTriangleCount == g_vrDynamicTriangleCapacity) {
            unsigned next = g_vrDynamicTriangleCapacity ? g_vrDynamicTriangleCapacity * 2 : 2048;
            VRWorldTriangle *grown = (VRWorldTriangle *)realloc(g_vrDynamicTriangles, next * sizeof(*grown));
            if (!grown)
                break;
            g_vrDynamicTriangles = grown;
            g_vrDynamicTriangleCapacity = next;
        }
        VRWorldTriangle &out = g_vrDynamicTriangles[g_vrDynamicTriangleCount++];
        u32 type = face.type & ~RPOLY_F_8000;
        const VRPolyTexVertex *textured = (const VRPolyTexVertex *)face.verts;
        const VRPolyVertex *flat = (const VRPolyVertex *)face.verts;
        out.texturePage = type >= RPOLY_TEXTURED_BASE ? type - RPOLY_TEXTURED_BASE : 0xffffffffu;
        out.materialType = face.type;
        out.flags = g_vrAnimatedMaterialFlags & (VR_TRIANGLE_HUB_SPRITE | VR_TRIANGLE_HUB_SHEEP_COUNTER);
        if (g_vrAnimatedUseOpacity)
            out.flags |= VR_TRIANGLE_WORLD_SORTED_ALPHA;
#ifdef SDW_ENABLE_VR
        if (level2Scope)
            out.flags |= VR_Level2AlphaMaterial(face.type, textured, level2Scope);
        if (level3Scope)
            out.flags |= VR_Level3AlphaMaterial(face.type, textured, level3Scope);
        if (level4Scope)
            out.flags |= VR_Level4AlphaMaterial(face.type, textured, level4Scope);
        out.flags |= VR_HubAtlasMaterial(type, textured, out.flags, hubScope);
        out.flags |= VR_CampaignMaterial(type, out.flags, campaignModes);
#endif
        out.sourceId = 0;
        for (u32 corner = 0; corner < 3; corner++) {
            u32 index = face.poly.idx[corner];
            if (index >= g_vrAnimatedVertexCount)
                index = 0;
            if (g_vrAnimatedHeadVertices && g_vrAnimatedHeadVertices[index])
                out.flags |= VR_TRIANGLE_FIRSTPERSON_RALPH_HEAD;
            out.positions[corner * 3 + 0] = g_vrAnimatedPositions[index * 3 + 0];
            out.positions[corner * 3 + 1] = g_vrAnimatedPositions[index * 3 + 1];
            out.positions[corner * 3 + 2] = g_vrAnimatedPositions[index * 3 + 2];
            out.colors[corner] = flat[corner].color;
            out.uv[corner * 2 + 0] = 0.0f;
            out.uv[corner * 2 + 1] = 0.0f;
            if (type >= RPOLY_TEXTURED_BASE) {
                out.colors[corner] = textured[corner].color;
                out.uv[corner * 2 + 0] = textured[corner].u;
                out.uv[corner * 2 + 1] = textured[corner].v;
            }
            if (g_vrAnimatedUseOpacity)
                out.colors[corner] = (out.colors[corner] & 0x00ffffffu) |
                                     ((unsigned)(g_vrAnimatedOpacity * 255.0f + 0.5f) << 24);
        }
        if (out.flags & VR_TRIANGLE_FIRSTPERSON_RALPH_HEAD)
            g_vrHeadTriangles++;
    }
    g_vrAnimatedMesh = 0;
    g_vrAnimatedVertexCount = 0;
    g_vrAnimatedUseOpacity = 0;
    g_vrAnimatedOpacity = 1.0f;
}

extern "C" int VR_CopyDynamicWorldTriangles(VRWorldTriangle *triangles, unsigned capacity,
                                              unsigned *triangleCount)
{
    if (triangleCount)
        *triangleCount = g_vrDynamicTriangleCount;
    if (!triangles)
        return 1;
    if (capacity < g_vrDynamicTriangleCount)
        return 0;
    memcpy(triangles, g_vrDynamicTriangles, g_vrDynamicTriangleCount * sizeof(*triangles));
    return 1;
}

extern "C" void VR_GetDynamicHeadStats(unsigned *candidateVertices, unsigned *markedVertices,
                                         unsigned *headTriangles)
{
    if (candidateVertices) *candidateVertices = g_vrHeadCandidateVertices;
    if (markedVertices) *markedVertices = g_vrHeadMarkedVertices;
    if (headTriangles) *headTriangles = g_vrHeadTriangles;
}

extern "C" void VR_GetDynamicPassStats(unsigned *ralphInstances, unsigned *dynamicPasses)
{
    if (ralphInstances) *ralphInstances = g_vrRalphInstances;
    if (dynamicPasses) *dynamicPasses = g_vrDynamicPasses;
}

extern "C" void VR_GetDynamicRigidStats(unsigned *instances, unsigned *triangles, unsigned *rockInstances,
                                         unsigned *mailboxInstances)
{
    if (instances) *instances = g_vrRigidInstances;
    if (triangles) *triangles = g_vrRigidTriangles;
    if (rockInstances) *rockInstances = g_vrRigidRockInstances;
    if (mailboxInstances) *mailboxInstances = g_vrRigidMailboxInstances;
}

/* the draw function per WorldObj.inst_kind (Game_RenderStaticWorld); slot 5 is empty */
void (*g_worldObjDrawFns[6])(WorldObj *obj, Camera *cam) = {
    WorldObj_DrawHidden, WorldObj_DrawStatic, WorldObj_DrawStatic0B, WorldObj_DrawSky, WorldObj_DrawAnimated, 0};
