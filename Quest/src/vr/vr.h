#ifndef SDW_VR_H
#define SDW_VR_H

#ifdef __cplusplus
extern "C" {
#endif

/* Runs the isolated SDL GPU/OpenXR scene. Returns non-zero when the VR path
 * handled the invocation; returns zero when the caller should fall back to
 * the normal desktop game path. */
int VR_RunPrototype(int argc, char **argv);

typedef struct VRGameView {
    void *color_texture;
    void *depth_texture;
    int width;
    int height;
    float view[16];
    float projection[16];
} VRGameView;

int VR_PrepareGPUProperties(unsigned long long properties);
int VR_GameInit(void *gpu_device);
/* Explicit A/B depth selection for the native VR eye targets. The default
 * remains the historical runtime selection. */
int VR_GetDepthFormat(void);
int VR_IsDepthReversed(void);
void VR_GamePollEvents(void);
int VR_GameBeginFrame(void);
int VR_GameGetView(int index, VRGameView *out);
void VR_GameReleaseView(int index);
int VR_TvPresentation(int source);
int VR_TestTvAnchor(void);
void VR_GameRecenter(void);
void VR_GameEndFrame(void);
void VR_GameEndFrameNoRender(void);
void VR_GameShutdown(void);
int VR_GameIsActive(void);
#ifdef SDW_QUEST_GAMEPLAY
int VR_TouchAttached(void);
#endif
int VR_TestGameplayGpu(void);
int VR_TestPerfumeGpu(const float *center);
int VR_TestHubLevelInfoGpu(void);
int VR_TestBatteryHudGpu(unsigned *eyeHashes);
int VR_TestCannonSightGpu(void);
int VR_TestMapGpu(unsigned *eyeHashes);
/* Optional XrCompositionLayerQuad path. The renderer acquires and fills the
 * dedicated color target, then submits it before VR_GameEndFrame(). */
int VR_CompositionQuadAvailable(void);
int VR_CompositionQuadAcquire(void **texture, int *width, int *height);
void VR_CompositionQuadSubmit(void);
void VR_CompositionQuadCancel(void);
float VR_GetGameplayRigYaw(void);
void VR_ApplyGameplayBodyYaw(void);
float VR_GetHeadYaw(void);
int VR_IsGameplayInputActive(void);
int VR_IsFirstPersonActive(void);
/* Skip only the ordinary post-victory hub summary in VR first-person mode.
 * Tutorial and end-game scenes remain on their historical paths. */
int VR_ShouldSkipHubReturnSummary(int level);
void VR_SetCinematicRenderActive(int active);
int VR_IsCinematicRenderActive(void);
void VR_BeginSamCaptureTv(void);
int VR_EndSamCaptureTv(void);
int VR_IsSamCaptureTvActive(void);
int VR_IsMapMenuActive(void);
int VR_MagnetRodAxisX(int x, int state, int heldClass, int firstPerson);
/* True while the original pause/paused menu owns the game state. The native
 * VR renderer uses this only to present the already-recorded 2D menu on its
 * floating panel; menu navigation and persistence remain historical. */
enum VRHistoricalUiType {
    VR_UI_NONE = 0,
    VR_UI_PAUSE = 1,
    VR_UI_MEMCARD = 2,
    VR_UI_TROPHIES = 3,
    VR_UI_GADGETS = 4,
    VR_UI_TITLE = 5,
    VR_UI_DEFUSE = 6,
    VR_UI_SIGN = 7,
    VR_UI_MINE_GAUGE = 8,
    VR_UI_OPTIONS = 9,
    VR_UI_HUB_LEVEL_INFO = 10,
    VR_UI_BATTERY_HUD = 11,
    VR_UI_MAP = 12,
};
int VR_IsPauseMenuVisible(void);
int VR_GetHistoricalUiType(void);
typedef struct VRCannonSight {
    float position[3];
    unsigned color;
    const int (*rects)[4];
} VRCannonSight;
int VR_GetCannonSight(VRCannonSight *sight);
int VR_GetHistoricalUiState(void);
int VR_GetActiveReadingPanel(void);
void VR_MarkHdAtlas(void *surface);
int VR_UnlockHdAtlasRegion(void *surface, unsigned x, unsigned y, unsigned width, unsigned height);
const char *VR_GetHistoricalUiTypeName(int type);
void VR_SetHistoricalUiHint(int type, int state, int active);
int VR_IsGadgetPanelIsolationEnabled(void);
int VR_IsDefusePanelEnabled(void);
void VR_SetHistoricalPanelCapture(int type);
void VR_UiTraceEvent(int type, const char *event, int state, int result);
int VR_GetTouchState(int axes[5], unsigned char *buttons, int buttonCount);
int VR_GetTouchLeftStick(int axes[2]);
int VR_GetTouchControlState(int axes[5], unsigned char *buttons, int buttonCount);
void VR_SetTouchMenuContext(int menuActive, int gadgetActive);
void VR_NativeFpsUpdate(float dt);
void VR_NativeFpsBeginFrame(void);
void VR_NativeFpsSyncToWolf(void);
void VR_NativeFpsResumeAfterCinematic(void);
float VR_NativeFpsGetYaw(void);
int VR_NativeFpsGetScene(void);
void VR_NativeFpsResetForScene(int scene);
/* Returns the HMD forward vector, including the native FPS rig yaw, converted
 * to the historical game's X/Y/Z coordinate convention. */
int VR_GetPlayerLookDirectionHistorical(float *direction);
void VR_RunLookDirectionSelfTest(void);
void VR_FpsDiagnosticBeginFrame(void);
void VR_FpsDiagnosticRecordRig(float yaw);
void VR_FpsDiagnosticRecordMove(const char *path, int stickX, int stickY, int state, int bodyYawUnits,
                                int requestedX, int requestedY, int requestedZ,
                                int appliedX, int appliedY, int appliedZ);
void VR_FpsDiagnosticRecordModel(const float *worldMatrix);

/* Copies one already-loaded static world mesh without invoking the historical
 * ProcessVertices/DrawPrimitive path. A null output queries the required sizes. */
int VR_CopyStaticWorldGeometry(unsigned ordinal, float *vertices, unsigned vertexCapacity, unsigned *vertexCount,
                               unsigned *indices, unsigned indexCapacity, unsigned *indexCount);
typedef struct VRWorldTriangle {
    float positions[9];
    float uv[6];
    unsigned colors[3];
    unsigned texturePage;
    unsigned materialType;
    unsigned flags;
    unsigned sourceId;
} VRWorldTriangle;
#define VR_TRIANGLE_FIRSTPERSON_RALPH_HEAD 1u
#define VR_TRIANGLE_RIGID 2u
#define VR_TRIANGLE_RIGID_ROCK 4u
#define VR_TRIANGLE_SKY 8u
#define VR_TRIANGLE_HUB_SPRITE 16u
#define VR_TRIANGLE_CAVE_LIGHT 32u
#define VR_TRIANGLE_CAVE_LIGHT_ADD 64u
#define VR_TRIANGLE_HUB_DOOR2_CUTOUT 128u
#define VR_TRIANGLE_HUB_DOOR2_ALPHA 256u
#define VR_TRIANGLE_WORLD_ADD 512u
#define VR_TRIANGLE_WORLD_CULLED_ADD 1024u
#define VR_TRIANGLE_LEVEL2_FOLIAGE_CUTOUT 2048u
#define VR_TRIANGLE_WORLD_SORTED_ALPHA 4096u
#define VR_TRIANGLE_LEVEL2_BUTTERFLY_WING 8192u
#define VR_TRIANGLE_CULLED_CUTOUT 16384u
#define VR_TRIANGLE_CAMPAIGN_SORTED 32768u
#define VR_TRIANGLE_MINE_RING 65536u
#define VR_TRIANGLE_SNOW_FOOTPRINT 131072u
#define VR_TRIANGLE_PERFUME_SMOKE 262144u
#define VR_TRIANGLE_ELASTIC_BAND 524288u
#define VR_TRIANGLE_HUB_SHEEP_COUNTER 1048576u
int VR_CopyStaticWorldTriangles(unsigned ordinal, VRWorldTriangle *triangles, unsigned capacity,
                                unsigned *triangleCount);
unsigned long long VR_GetStaticWorldSignature(void);
void *VR_GetTexturePageSurface(unsigned page);
unsigned VR_GetTexturePageStateFlags(unsigned page);
unsigned VR_CampaignBlendModes(void);
void VR_BeginDynamicCollection(void);
/* Diagnostic only: bypass the historical distance/plane visibility gate for
 * native VR collection while preserving script-hidden objects. */
int VR_NativeVisibilityOverrideEnabled(void);
void VR_NativeVisibilityRecordSceneVisibility(int scriptVisible);
void VR_BeginAnimatedInstance(void *mesh, unsigned vertexCount, int isRalph, int useOpacity,
                              float instanceOpacity, unsigned materialFlags);
/* Collects a rigid scenaric instance after its original world transform has
 * been built. This keeps interactive objects such as Rock in native VR while
 * leaving their simulation and historical draw path unchanged. */
void VR_CaptureRigidInstance(void *instance, const float *worldMatrix);
/* Captures the exact generated band mesh used by elastic::RenderBand. */
void VR_CaptureElasticBand(void *instance, void *mesh, const float *worldMatrix, int state);
void VR_CaptureGroundParticle(const float *corners, const float *uv, unsigned color, unsigned texturePage,
                              unsigned effect);
void VR_CapturePerfumeBillboard(const float *center, float halfSize, const float *uv, unsigned color,
                              unsigned texturePage);
unsigned VR_GetPerfumeBillboardCount(void);
void VR_BuildPerfumeBillboards(const float *right, const float *up);
/* Collect one LightSpot cone face for the native VR world path. The historical
 * renderer submits these faces as transformed RenderPoly data, which is not
 * retained when native-world rendering replaces the historical draw list. */
void VR_CaptureLightSpotTriangle(const float *p0, const float *p1, const float *p2,
                                 float u0, float v0, float u1, float v1, float u2, float v2,
                                 unsigned color, unsigned texturePage, int additive);
void VR_SetAnimatedJointContext(unsigned jointIndex, int hideInFirstPerson);
void VR_CaptureAnimatedPart(void *mesh, unsigned firstVertex, unsigned vertexCount, const float *worldMatrix);
void VR_CaptureAnimatedPartEx(void *mesh, unsigned firstVertex, unsigned vertexCount, const float *worldMatrix,
                              unsigned jointIndex);
void VR_EndAnimatedInstance(void);
int VR_CopyDynamicWorldTriangles(VRWorldTriangle *triangles, unsigned capacity, unsigned *triangleCount);
void VR_GetDynamicHeadStats(unsigned *candidateVertices, unsigned *markedVertices, unsigned *headTriangles);
void VR_GetDynamicPassStats(unsigned *ralphInstances, unsigned *dynamicPasses);
void VR_GetDynamicRigidStats(unsigned *instances, unsigned *triangles, unsigned *rockInstances,
                             unsigned *mailboxInstances);
int VR_GetWolfSpawn(float *position);
int VR_GetWolfPosition(float *position);
int VR_WolfCanDive(void);
float VR_GetWolfWalkStepPhase(void);
int VR_GetWolfYaw(float *yaw);
void VR_SetWolfBodyYaw(float yaw);
int VR_IsWolfInstance(void *instance);
void VR_SetWolfEyeOffset(float x, float y, float z, float minY, float maxY);
int VR_GetWolfEyeOffset(float *offset, float *minY, float *maxY);

#ifdef __cplusplus
}
#endif

#endif
