#include "../../objects/vr_neck.h"
/* The SDL3 GPU backend of the renderer interface (src/render/render_device.h): Vulkan, Direct3D 12, or Metal,
 * through SDL_GPU, drawing into the game's own window.
 *
 * The draws of a frame are recorded, then replayed in as few render passes as possible: a clear, a texture changed
 * after the frame drew with it, or a frame copy ends one (Flush). Everything is submitted at Present.
 *
 * The window is the game's (src/platform/platform.h, made for this renderer: decorated, resizable, with Vulkan when that
 * is the driver); the device claims it for the GPU and leaves it to the platform layer afterwards. */
#include <SDL3/SDL.h>

#include "sdw_types.h"
#include "sdw_enums.h"
#include "../render_device.h"
#include "../perf_overlay.h"
#ifndef __ANDROID__
#include "../d3d12_diagnostics.h"
#endif
#include "../../platform/platform.h"
#ifdef SDW_QUEST_XR
#include "../../platform/quest_xr.h"
#endif
#include "../../platform/options.h"
#include "sdl3_shaders.h"
#ifdef SDW_ENABLE_VR
#include <algorithm>
#include <vector>

struct Sdl3CinematicPassCapture {
    SDL_GPUTransferBuffer *readback;
    u32 size;
    Uint64 serial;
};

#include "../../objects/camera.h"
#include "../../engine/cine.h"
#include "../../engine/map.h"
#include "../../engine/vr_title_menu.h"
#include "../../platform/vr_music.h"
#include "sdw_title_logo.h"
#include "../../vr/vr.h"
#include "../../objects/doorlevel.h"
#include "../../objects/battery.h"
#include "../../objects/minedetector.h"
#include "../../vr/testgpu/cube.frag.dxil.h"
#include "../../vr/testgpu/cube.frag.spv.h"
#include "../../vr/testgpu/cube.vert.dxil.h"
#include "../../vr/testgpu/cube.vert.spv.h"
#include "sdl3_vr_shaders.h"
#ifdef _WIN32
extern "C" bool SDW_D3D12_SetXrImageSampling(SDL_GPUCommandBuffer *cmd, SDL_GPUTexture *texture, bool sampling);
#endif
static float s_nativeGameplayYawForInput;
static int s_cinematicRenderActive;
static bool s_samCaptureTvActive;
static int s_historicalPanelCapture;

extern "C" int VR_IsMapMenuActive(void)
{
    if (!g_options.vr || !Map_IsOpen() || s_cinematicRenderActive || s_samCaptureTvActive)
        return 0;
    const char *enabled = SDL_getenv("SDW_VR_MAP_MENU_FIX");
    const char *test = SDL_getenv("SDW_VR_OPTIONS_SELF_TEST");
    return enabled && !SDL_strcmp(enabled, "1") &&
           (VR_IsFirstPersonActive() || (test && !SDL_strcmp(test, "map-menu")));
}

extern "C" int VR_IsGadgetPanelIsolationEnabled(void)
{
    const char *enabled = SDL_getenv("SDW_VR_GADGET_PANEL_ISOLATION");
    const char *native = SDL_getenv("SDW_VR_NATIVE_WORLD");
    const char *panel = SDL_getenv("SDW_VR_PAUSE_PANEL");
    return g_options.vr && enabled && enabled[0] == '1' && native && native[0] == '1' &&
           (!panel || panel[0] != '0');
}

extern "C" int VR_IsDefusePanelEnabled(void)
{
    const char *enabled = SDL_getenv("SDW_VR_MINE_DEFUSE_PANEL");
    const char *panel = SDL_getenv("SDW_VR_PAUSE_PANEL");
    return g_options.vr && enabled && SDL_strcmp(enabled, "1") == 0 &&
           (!panel || panel[0] != '0') && VR_IsFirstPersonActive() && !Cine_IsActiveBridge();
}

extern "C" void VR_SetHistoricalPanelCapture(int type)
{
    s_historicalPanelCapture = type;
}

extern "C" float VR_GetGameplayRigYaw(void)
{
    return VR_IsFirstPersonActive() ? VR_NativeFpsGetYaw() : s_nativeGameplayYawForInput;
}

extern "C" void VR_ApplyGameplayBodyYaw(void)
{
    if (!VR_IsFirstPersonActive() || VR_IsSamCaptureTvActive())
        return;
    float before = 0.0f;
    VR_GetWolfYaw(&before);
    VR_SetWolfBodyYaw(VR_NativeFpsGetYaw());
    VR_FpsDiagnosticRecordRig(VR_NativeFpsGetYaw());
    if (SDL_getenv("SDW_VR_BODY_YAW_TRACE") && SDL_getenv("SDW_VR_BODY_YAW_TRACE")[0] == '1') {
        static unsigned traceFrame;
        float after = 0.0f;
        VR_GetWolfYaw(&after);
        if ((traceFrame++ % 60) == 0)
            SDL_Log("SheepDogVR body yaw sync: requested=%.2fdeg historicalBefore=%.2fdeg historicalAfter=%.2fdeg",
                    (double)(VR_NativeFpsGetYaw() * 180.0f / 3.1415926535f),
                    (double)(-before * 360.0f / 4096.0f), (double)(-after * 360.0f / 4096.0f));
    }
}

extern "C" int VR_IsFirstPersonActive(void)
{
    const char *native = SDL_getenv("SDW_VR_NATIVE_WORLD");
    const char *mode = SDL_getenv("SDW_VR_NATIVE_MODE");
    return native && native[0] == '1' && mode && SDL_strcmp(mode, "firstperson") == 0 && VR_GameIsActive();
}

extern "C" int VR_ShouldSkipHubReturnSummary(int level)
{
    const char *setting = SDL_getenv("SDW_VR_SKIP_HUB_RETURN_SUMMARY");
    /* Lvl-00 has its own tutorial completion path. Levels 16/17 leave through
     * the ending path rather than the ordinary hub return. */
    if (!VR_IsFirstPersonActive() || level <= SCENE_LVL_00 || level >= SCENE_LVL_16)
        return 0;
    return setting && setting[0] == '1';
}

extern "C" int VR_IsGameplayInputActive(void)
{
    const char *native = SDL_getenv("SDW_VR_NATIVE_WORLD");
    const char *mode = SDL_getenv("SDW_VR_NATIVE_MODE");
    return native && native[0] == '1' && (!mode || SDL_strcmp(mode, "exploration") != 0) && VR_GameIsActive();
}

extern "C" void VR_SetCinematicRenderActive(int active)
{
    s_cinematicRenderActive = active != 0;
}

extern "C" int VR_IsCinematicRenderActive(void)
{
    return s_cinematicRenderActive;
}

extern "C" void VR_BeginSamCaptureTv(void)
{
    const char *enabled = SDL_getenv("SDW_VR_SAM_CAPTURE_TV");
    const char *test = SDL_getenv("SDW_VR_OPTIONS_SELF_TEST");
    const bool offHeadsetTest = test && SDL_strcmp(test, "sam-capture") == 0;
    const char *crt = SDL_getenv("SDW_VR_CRT_RENDERER");
    const char *quad = SDL_getenv("SDW_VR_CRT_COMPOSITION_LAYER");
    if (!s_samCaptureTvActive && g_options.vr && (VR_IsFirstPersonActive() || offHeadsetTest) &&
        enabled && SDL_strcmp(enabled, "1") == 0 && !Options_VrSamNeutralized() &&
        ((!crt || crt[0] != '0') || (quad && quad[0] == '1' && VR_CompositionQuadAvailable()))) {
        s_samCaptureTvActive = true;
        Platform_Log("SheepDogVR Sam capture TV: start");
    }
}

extern "C" int VR_EndSamCaptureTv(void)
{
    if (!s_samCaptureTvActive)
        return 0;
    s_samCaptureTvActive = false;
    Platform_Log("SheepDogVR Sam capture TV: end");
    return 1;
}

extern "C" int VR_IsSamCaptureTvActive(void)
{
    return s_samCaptureTvActive;
}
#endif

/* d3dapp.cpp */
long D3DApp_StartWithoutDirectDraw(D3DApp *app, u32 width, u32 height);

#define SDL3_E_FAIL ((long)0x80004005L)
/* the window size: the options' (--width / --height, src/platform/options.h), 1920 x 1080 by default */
#define SDL3_WINDOW_WIDTH (g_options.width > 0 ? g_options.width : 1920)
#define SDL3_WINDOW_HEIGHT (g_options.height > 0 ? g_options.height : 1080)

/* Screen percent (g_options.renderScale: --scale, the launcher or the in-game row; 25..200, 100 when unset): the GPU
 * frame is this share of the window's size, and is scaled up (or down) to the window when it is presented */
static int Sdl3_RenderScale()
{
    int percent = g_options.renderScale;
    if (percent <= 0)
        return 100;
    return percent < 25 ? 25 : (percent > 200 ? 200 : percent);
}

/* the size of the GPU frame: the window's (the size the game believes it renders at) times the screen percent */
static u32 Sdl3_ScaledSize(u32 size)
{
    u32 scaled = (u32)((unsigned long long)size * (unsigned)Sdl3_RenderScale() / 100u);
    return scaled ? scaled : 1;
}

/* Anti-aliasing (--msaa): the largest sample count up to wanted that the GPU supports for both the colour and the
 * depth format the renderer uses; 1 (off) when wanted is 0 or 1 or none is supported */
/* The sample counts the GPU can use for both the colour and the depth format the renderer draws with, as bits: 1 = 2x,
 * 2 = 4x, 4 = 8x. Set when the targets are made. The pause menu reads it, so that its anti-aliasing row can show a choice
 * this graphics API cannot do (Metal has no 8x, say) greyed out as unsupported. */
u8 g_msaaSupportMask = 0;

static u8 Sdl3_SampleCountMask(SDL_GPUDevice *gpu, SDL_GPUTextureFormat depthFormat)
{
    static const SDL_GPUSampleCount counts[3] = {SDL_GPU_SAMPLECOUNT_2, SDL_GPU_SAMPLECOUNT_4, SDL_GPU_SAMPLECOUNT_8};
    u8 mask = 0;
    int i;
    for (i = 0; i < 3; i++)
        if (SDL_GPUTextureSupportsSampleCount(gpu, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, counts[i]) &&
            SDL_GPUTextureSupportsSampleCount(gpu, depthFormat, counts[i]))
            mask |= (u8)(1 << i);
    return mask;
}

/* the largest supported count up to wanted (mask as above); 1, no anti-aliasing, when wanted is below 2 or none fits */
static SDL_GPUSampleCount Sdl3_BestSampleCount(u8 mask, int wanted)
{
    static const struct {
        int n;
        u8 bit;
        SDL_GPUSampleCount count;
    } steps[] = {{8, 4, SDL_GPU_SAMPLECOUNT_8}, {4, 2, SDL_GPU_SAMPLECOUNT_4}, {2, 1, SDL_GPU_SAMPLECOUNT_2}};
    int i;
    for (i = 0; i < 3; i++)
        if (steps[i].n <= wanted && (mask & steps[i].bit))
            return steps[i].count;
    return SDL_GPU_SAMPLECOUNT_1;
}

static SDL_GPUSampleCount Sdl3_PickSampleCount(SDL_GPUDevice *gpu, int wanted,
                                              SDL_GPUTextureFormat depthFormat)
{
    SDL_GPUSampleCount count;
    g_msaaSupportMask = Sdl3_SampleCountMask(gpu, depthFormat);
    count = Sdl3_BestSampleCount(g_msaaSupportMask, wanted);
    if (wanted >= 2 && (count == SDL_GPU_SAMPLECOUNT_1 ? 0 : 1 << (int)count) != wanted)
        SDL_Log("SheepD3D: MSAA %dx is not supported here, using %s", wanted,
                count == SDL_GPU_SAMPLECOUNT_1 ? "none" : (count == SDL_GPU_SAMPLECOUNT_2 ? "2x" : (count == SDL_GPU_SAMPLECOUNT_4 ? "4x" : "8x")));
    return count;
}

#ifdef SDW_ENABLE_VR
static SDL_GPUCompareOp Sdl3_VrNativeDepthCompareOp(void)
{
    return VR_IsDepthReversed() ? SDL_GPU_COMPAREOP_GREATER_OR_EQUAL : SDL_GPU_COMPAREOP_LESS_OR_EQUAL;
}

static float Sdl3_VrNativeDepthClearValue(void)
{
    return VR_IsDepthReversed() ? 0.0f : 1.0f;
}

static int Sdl3_VrSpriteCutoutPage(unsigned texturePage)
{
    const char *enabled = SDL_getenv("SDW_VR_SPRITE_CUTOUT");
    const char *pages;
    const char *cursor;
    if (!enabled || enabled[0] != '1')
        return 0;
    pages = SDL_getenv("SDW_VR_SPRITE_CUTOUT_PAGES");
    if (!pages || !pages[0])
        return texturePage == 6 || texturePage == 7;
    cursor = pages;
    while (*cursor) {
        while (*cursor == ',' || *cursor == ' ' || *cursor == '\t')
            cursor++;
        if (SDL_atoi(cursor) == (int)texturePage)
            return 1;
        while (*cursor && *cursor != ',')
            cursor++;
    }
    return 0;
}
#endif

/* Direct3D 7 values the backend interprets (render_device.h passes the game's) */
enum {
    D3D_BLEND_ZERO = 1,
    D3D_BLEND_ONE = 2,
    D3D_BLEND_SRCCOLOR = 3,
    D3D_BLEND_INVSRCCOLOR = 4,
    D3D_BLEND_SRCALPHA = 5,
    D3D_BLEND_INVSRCALPHA = 6,
    D3D_BLEND_DESTALPHA = 7,
    D3D_BLEND_INVDESTALPHA = 8,
    D3D_BLEND_DESTCOLOR = 9,
    D3D_BLEND_INVDESTCOLOR = 10,
    D3D_BLEND_SRCALPHASAT = 11,
    D3D_CULL_NONE = 1,
    D3D_CULL_CW = 2,
    D3D_CULL_CCW = 3,
    D3D_FVF_POSITION_MASK = 0x00e,
    D3D_FVF_NORMAL = 0x010,
    D3D_FVF_PSIZE = 0x020,
    D3D_FVF_TEXCOUNT_SHIFT = 8,
    D3D_FVF_TEXCOUNT_MASK = 0xf00,
};

/* ---- vertices ---- */

/* the layout of one Direct3D 7 flexible vertex format (offsets in bytes, -1 when absent) */
struct Sdl3Fvf {
    u32 stride;
    int transformed; /* XYZRHW */
    int diffuse, specular, tex;
};

static void Sdl3_ParseFvf(u32 fvf, Sdl3Fvf *out)
{
    u32 offset;
    u32 position = fvf & D3D_FVF_POSITION_MASK;
    out->transformed = position == RD_FVF_XYZRHW;
    offset = out->transformed ? 16 : 12; /* XYZ, and the XYZB1..5 blend weights the game never uses */
    if (position > RD_FVF_XYZRHW)
        offset += 4 * ((position - RD_FVF_XYZRHW) / 2);
    if (fvf & D3D_FVF_NORMAL)
        offset += 12;
    if (fvf & D3D_FVF_PSIZE)
        offset += 4;
    out->diffuse = -1;
    out->specular = -1;
    out->tex = -1;
    if (fvf & RD_FVF_DIFFUSE) {
        out->diffuse = (int)offset;
        offset += 4;
    }
    if (fvf & RD_FVF_SPECULAR) {
        out->specular = (int)offset;
        offset += 4;
    }
    if ((fvf & D3D_FVF_TEXCOUNT_MASK) >> D3D_FVF_TEXCOUNT_SHIFT) {
        out->tex = (int)offset;
        offset += 8 * ((fvf & D3D_FVF_TEXCOUNT_MASK) >> D3D_FVF_TEXCOUNT_SHIFT);
    }
    out->stride = offset;
}

/* what the GPU gets: a pre-transformed vertex (game.hlsl's VSIn) */
struct Sdl3Vertex {
    float x, y, z, rhw;
    u32 diffuse, specular; /* D3DCOLOR */
    float u, v;
};

/* Kept beside the GPU-facing vertex. Classic rendering still uploads only
 * Sdl3Vertex; the source record is the reversible basis for a future per-eye
 * projection pass. Transformed XYZRHW vertices deliberately have valid=0. */
struct Sdl3SourceVertex {
    float x, y, z;
    float world[16];
    int valid;
};

#ifdef SDW_ENABLE_VR
struct Sdl3Vr3dVertex {
    float x, y, z;
    u32 diffuse, specular;
    float u, v;
};

static int Sdl3_Vr3dEnabled()
{
    const char *value = SDL_getenv("SDW_VR_3D_PIPELINE");
    return !value || value[0] != '0';
}

static int Sdl3_VrSkipXyzw()
{
    const char *value = SDL_getenv("SDW_VR_DISABLE_XYZRHW");
    return value && value[0] == '1';
}

static float Sdl3_VrSetting(const char *name, float fallback);
static void Sdl3_InvertRigid(const float *view, float *object);
static void Sdl3_ViewAtPosition(const float *rotationView, const float position[3], float *view);
static void Sdl3_RunVrUiSpatialSelfTest(void);
#endif

/* the viewport transform after world x view x projection: Direct3D 7's, for a viewport of width x height, z 0..1 */
static void Sdl3_Transform(const float *m, const float *in, float width, float height, float *out)
{
    float x = in[0] * m[0] + in[1] * m[4] + in[2] * m[8] + m[12];
    float y = in[0] * m[1] + in[1] * m[5] + in[2] * m[9] + m[13];
    float z = in[0] * m[2] + in[1] * m[6] + in[2] * m[10] + m[14];
    float w = in[0] * m[3] + in[1] * m[7] + in[2] * m[11] + m[15];
    float rhw = 1.0f / w;
    out[0] = (1.0f + x * rhw) * width * 0.5f;
    out[1] = (1.0f - y * rhw) * height * 0.5f;
    out[2] = z * rhw;
    out[3] = rhw;
}

static void Sdl3_MatMul(const float *a, const float *b, float *out)
{
    int r, c;
    for (r = 0; r < 4; r++)
        for (c = 0; c < 4; c++)
            out[r * 4 + c] = a[r * 4] * b[c] + a[r * 4 + 1] * b[4 + c] + a[r * 4 + 2] * b[8 + c] + a[r * 4 + 3] * b[12 + c];
}

class Sdl3RenderDevice;

/* a vertex buffer: plain memory (the game only transforms into it and reads it back) */
class Sdl3VertexBuffer : public RdVertexBuffer {
public:
    Sdl3VertexBuffer(Sdl3RenderDevice *owner, u32 fvf, u32 count) : owner(owner), fvf(fvf), count(count)
    {
        Sdl3_ParseFvf(fvf, &layout);
        data = (u8 *)SDL_calloc(count ? count : 1, layout.stride);
#ifdef SDW_ENABLE_VR
        vrSource = (Sdl3SourceVertex *)SDL_calloc(count ? count : 1, sizeof(*vrSource));
#endif
    }
    long Lock(u32 flags, void **out, u32 *size)
    {
        (void)flags;
        *out = data;
        if (size)
            *size = count * layout.stride;
        return 0;
    }
    long Unlock() { return 0; }
    long ProcessVertices(u32 op, u32 dstIndex, u32 n, RdVertexBuffer *src, u32 srcIndex, RenderDevice *device,
                         u32 flags);
    u32 Release();

    Sdl3RenderDevice *owner;

    u32 fvf, count;
    Sdl3Fvf layout;
    u8 *data;
#ifdef SDW_ENABLE_VR
    Sdl3SourceVertex *vrSource;
#endif

private:
    ~Sdl3VertexBuffer() {
        SDL_free(data);
#ifdef SDW_ENABLE_VR
        SDL_free(vrSource);
#endif
    }
};

/* ---- textures ---- */
struct Sdl3TextureRegion {
    u32 x, y, w, h;
};

struct Sdl3Texture {
    SDL_GPUTexture *gpu;
    u16 *pixels; /* the texels, rows packed: 16-bit, or 32-bit RGBA for TEXFMT_RGBA8 (Sdl3_TexelBytes); 0 for a frame
                  * capture (on the GPU only) */
    u32 width, height, format;
    int dirty;         /* the texels changed since the last upload */
    int lockedToWrite; /* locked with write access: dirty at Unlock */
    u32 drawnInBatch;  /* the batch (Flush count) that last drew with it */
    /* the sharp bilinear filter: gpu is then the texture enlarged gpuScale times, and src the texels as uploaded */
    SDL_GPUTexture *src;
    u32 gpuScale;      /* 0 or 1: gpu is the texture's own size */
    int scalable;      /* made by CreateTexture (not the font, the white texel or a frame capture) */
    int blitPending;   /* src was uploaded: gpu is made from it before the next draw */
    int smokeTextureFix; /* targeted VR pipeline classification for IGLSMOK */
    int caveLightTextureFix; /* targeted VR pipeline classification for LightSpot beams */
    int caveLightAdditive; /* the marked LightSpot page uses the historical additive state */
    bool hdAtlas;
    bool hdUploaded;
    u32 dirtyRegionCount;
    Sdl3TextureRegion dirtyRegions[8];
};

#ifdef SDW_ENABLE_VR
static bool Sdl3_VrHdUploadsEnabled()
{
    const char *enabled = SDL_getenv("SDW_VR_HD_GPU_UPLOAD_FIX");
    return Options_VrMenuEnabled() && Options_VrActiveHd() && enabled && SDL_strcmp(enabled, "1") == 0;
}

extern "C" void VR_MarkHdAtlas(void *surface)
{
    if (surface && Sdl3_VrHdUploadsEnabled())
        static_cast<Sdl3Texture *>(surface)->hdAtlas = true;
}

extern "C" int VR_UnlockHdAtlasRegion(void *surface, unsigned x, unsigned y, unsigned width, unsigned height)
{
    auto *texture = static_cast<Sdl3Texture *>(surface);
    if (!texture || !texture->hdAtlas || !texture->lockedToWrite || !width || !height ||
        x >= texture->width || y >= texture->height || width > texture->width - x || height > texture->height - y)
        return 0;
    texture->lockedToWrite = 0;
    // A full upload is already pending, for instance after loading the atlas.
    if (texture->dirty && !texture->dirtyRegionCount)
        return 1;
    texture->dirty = 1;
    for (u32 i = 0; i < texture->dirtyRegionCount; ++i) {
        const auto &area = texture->dirtyRegions[i];
        if (area.x == x && area.y == y && area.w == width && area.h == height)
            return 1;
    }
    if (texture->dirtyRegionCount < SDL_arraysize(texture->dirtyRegions))
        texture->dirtyRegions[texture->dirtyRegionCount++] = {x, y, width, height};
    else
        texture->dirtyRegionCount = 0;
    return 1;
}
#endif

/* Narrow hook used by the smoke effect to mark an already-loaded page. The
 * native VR collector uses this marker to select the historical additive
 * pipeline; the texel conversion itself remains unchanged. */
extern "C" void VR_MarkSmokeTexture(RdTexture *texture)
{
    if (texture)
        ((Sdl3Texture *)texture)->smokeTextureFix = 1;
}

/* LightSpot uses two small historical pages: one inverted-alpha page and one
 * additive page. Mark only those pages when the targeted VR fix is enabled;
 * the classic renderer and every other transformed draw keep their old path. */
extern "C" void VR_MarkCaveLightTexture(RdTexture *texture, int additive)
{
    const char *enabled = SDL_getenv("SDW_VR_CAVE_LIGHT_FIX");
    if (texture && enabled && enabled[0] == '1') {
        ((Sdl3Texture *)texture)->caveLightTextureFix = 1;
        ((Sdl3Texture *)texture)->caveLightAdditive = additive != 0;
    }
}

/* texels to RGBA8, as Direct3D reads the three formats (565 has alpha 1) */
/* bytes per texel of a texture format */
static u32 Sdl3_TexelBytes(u32 format)
{
    return format == TEXFMT_RGBA8 ? 4 : 2;
}

static void Sdl3_ConvertTexels(const Sdl3Texture *t, u8 *out)
{
    u32 i, n = t->width * t->height;
    const u16 *p = t->pixels;
    if (t->format == TEXFMT_RGBA8) {
        SDL_memcpy(out, t->pixels, (size_t)n * 4); /* already what the GPU texture holds */
        return;
    }
    for (i = 0; i < n; i++, out += 4) {
        u32 c = p[i];
        switch (t->format) {
            case TEXFMT_ARGB1555:
                out[0] = (u8)(((c >> 10) & 31) * 255 / 31);
                out[1] = (u8)(((c >> 5) & 31) * 255 / 31);
                out[2] = (u8)((c & 31) * 255 / 31);
                /* The historical PC path treats the high bit as the
                 * transparency/clear bit: 1 means transparent. The marked
                 * smoke page uses the same uploaded representation; its
                 * special handling is the native blend pipeline below. */
                out[3] = (c & 0x8000) ? 255 : 0;
                break;
            case TEXFMT_ARGB4444:
                out[0] = (u8)(((c >> 8) & 15) * 17);
                out[1] = (u8)(((c >> 4) & 15) * 17);
                out[2] = (u8)((c & 15) * 17);
                out[3] = (u8)(((c >> 12) & 15) * 17);
                break;
            default: /* TEXFMT_RGB565 */
                out[0] = (u8)(((c >> 11) & 31) * 255 / 31);
                out[1] = (u8)(((c >> 5) & 63) * 255 / 63);
                out[2] = (u8)((c & 31) * 255 / 31);
                out[3] = 255;
        }
    }
}

static u32 Sdl3_HdRowPitch(u32 width)
{
    return (width * 4 + 255) & ~255u;
}

static void Sdl3_PackTextureRegion(const Sdl3Texture *texture, Sdl3TextureRegion area, u32 pitch, u8 *mapped)
{
    if (!texture->hdAtlas) {
        Sdl3_ConvertTexels(texture, mapped);
        return;
    }
    const u8 *source = (const u8 *)texture->pixels + (area.y * texture->width + area.x) * 4;
    for (u32 row = 0; row < area.h; ++row)
        SDL_memcpy(mapped + row * pitch, source + row * texture->width * 4, area.w * 4);
}

static void Sdl3_RecordTextureUpload(SDL_GPUCopyPass *copy, SDL_GPUTransferBuffer *transfer, u32 offset, u32 pitch,
                                     Sdl3Texture *texture, Sdl3TextureRegion area)
{
    SDL_GPUTextureTransferInfo from = {};
    SDL_GPUTextureRegion to = {};
    from.transfer_buffer = transfer;
    from.offset = offset;
    from.pixels_per_row = pitch / 4;
    to.texture = texture->src ? texture->src : texture->gpu;
    to.x = area.x;
    to.y = area.y;
    to.w = area.w;
    to.h = area.h;
    to.d = 1;
    SDL_UploadToGPUTexture(copy, &from, &to, false);
    texture->blitPending = texture->src != nullptr;
}

static void Sdl3_FinishScaledTexture(SDL_GPUCommandBuffer *cmd, Sdl3Texture *texture)
{
    if (!texture->blitPending)
        return;
    texture->blitPending = 0;
    SDL_GPUBlitInfo blit = {};
    blit.source.texture = texture->src;
    blit.source.w = texture->width;
    blit.source.h = texture->height;
    blit.destination.texture = texture->gpu;
    blit.destination.w = texture->width * texture->gpuScale;
    blit.destination.h = texture->height * texture->gpuScale;
    blit.load_op = SDL_GPU_LOADOP_DONT_CARE;
    blit.filter = SDL_GPU_FILTER_NEAREST;
    SDL_BlitGPUTexture(cmd, &blit);
}

template <typename Visit>
static u32 Sdl3_VisitTextureUploads(Sdl3Texture *const *textures, u32 count, u32 offset, Visit visit)
{
    for (u32 i = 0; i < count; ++i) {
        Sdl3Texture *texture = textures[i];
        if (!texture->dirty)
            continue;
        const u32 regions = texture->dirtyRegionCount ? texture->dirtyRegionCount : 1;
        for (u32 j = 0; j < regions; ++j) {
            const Sdl3TextureRegion area = texture->dirtyRegionCount ? texture->dirtyRegions[j] :
                                          Sdl3TextureRegion{0, 0, texture->width, texture->height};
            const u32 pitch = texture->hdAtlas ? Sdl3_HdRowPitch(area.w) : area.w * 4;
            if (texture->hdAtlas)
                offset = (offset + 511) & ~511u;
            visit(texture, area, offset, pitch);
            offset += pitch * area.h;
        }
    }
    return offset;
}

#ifdef SDW_ENABLE_VR
// Fresh atlases have no readers. Upload and fence each page before it can enter
// the scene/CRT command stream. The reusable per-frame staging buffer stays small.
static bool Sdl3_UploadNewHdAtlas(SDL_GPUDevice *gpu, Sdl3Texture *texture)
{
    const Sdl3TextureRegion area{0, 0, texture->width, texture->height};
    const u32 pitch = Sdl3_HdRowPitch(area.w);
    SDL_GPUTransferBufferCreateInfo info = {};
    info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    info.size = pitch * area.h;
    SDL_GPUTransferBuffer *transfer = SDL_CreateGPUTransferBuffer(gpu, &info);
    if (!transfer)
        return false;
    auto *mapped = (u8 *)SDL_MapGPUTransferBuffer(gpu, transfer, false);
    if (!mapped) {
        SDL_ReleaseGPUTransferBuffer(gpu, transfer);
        return false;
    }
    Sdl3_PackTextureRegion(texture, area, pitch, mapped);
    SDL_UnmapGPUTransferBuffer(gpu, transfer);
    SDL_GPUCommandBuffer *cmd = SDL_AcquireGPUCommandBuffer(gpu);
    SDL_GPUCopyPass *copy = cmd ? SDL_BeginGPUCopyPass(cmd) : nullptr;
    if (!copy) {
        if (cmd)
            SDL_CancelGPUCommandBuffer(cmd);
        SDL_ReleaseGPUTransferBuffer(gpu, transfer);
        return false;
    }
    Sdl3_RecordTextureUpload(copy, transfer, 0, pitch, texture, area);
    SDL_EndGPUCopyPass(copy);
    Sdl3_FinishScaledTexture(cmd, texture);
    SDL_GPUFence *fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cmd);
    const bool ready = fence && SDL_WaitForGPUFences(gpu, true, &fence, 1);
    if (fence)
        SDL_ReleaseGPUFence(gpu, fence);
    SDL_ReleaseGPUTransferBuffer(gpu, transfer);
    if (ready) {
        texture->hdUploaded = true;
        texture->dirty = 0;
        texture->dirtyRegionCount = 0;
    }
    return ready;
}
#endif

/* Sharp bilinear (g_textureFilterMode 2): a texture is kept on the GPU enlarged a whole number of times with
 * nearest-neighbour, and sampled with the bilinear sampler. Every texel stays a sharp block, and only a band 1/scale of a
 * texel wide is blended between neighbours, wherever the texture is shown. Not past SDL3_SHARP_MAX_SIZE, where the texture
 * is large enough already. */
#define SDL3_SHARP_SCALE 4
#define SDL3_SHARP_MAX_SIZE 2048

static u32 Sdl3_WantedScale(u32 w, u32 h)
{
    u32 side = w > h ? w : h, scale;
    if (g_textureFilterMode != 2 || !side)
        return 1;
    scale = SDL3_SHARP_MAX_SIZE / side;
    return scale > SDL3_SHARP_SCALE ? SDL3_SHARP_SCALE : (scale ? scale : 1);
}

static void Sdl3_FreeGpuTextures(SDL_GPUDevice *gpu, Sdl3Texture *t)
{
    if (t->gpu)
        SDL_ReleaseGPUTexture(gpu, t->gpu); /* SDL keeps it until the submitted commands are done with it */
    if (t->src)
        SDL_ReleaseGPUTexture(gpu, t->src);
    t->gpu = t->src = 0;
}

/* the GPU texture(s) for t (width, height set): one of its own size, or at a scale above 1 the enlarged one (a blit
 * target) and the one of its own size that the texels are uploaded to */
static int Sdl3_MakeGpuTextures(SDL_GPUDevice *gpu, Sdl3Texture *t, u32 scale)
{
    SDL_GPUTextureCreateInfo info;
    SDL_zero(info);
    info.type = SDL_GPU_TEXTURETYPE_2D;
    info.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    info.usage = scale > 1 ? (SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET) : SDL_GPU_TEXTUREUSAGE_SAMPLER;
    info.width = t->width * scale;
    info.height = t->height * scale;
    info.layer_count_or_depth = 1;
    info.num_levels = 1;
    t->gpu = t->src = 0;
    if (!(t->gpu = SDL_CreateGPUTexture(gpu, &info)))
        return 0;
    if (scale > 1) {
        info.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
        info.width = t->width;
        info.height = t->height;
        if (!(t->src = SDL_CreateGPUTexture(gpu, &info))) {
            SDL_ReleaseGPUTexture(gpu, t->gpu);
            t->gpu = 0;
            return 0;
        }
    }
    t->gpuScale = scale;
    return 1;
}

/* the same for a texture that already has them, at another scale: the new ones replace the old, and are uploaded again */
static int Sdl3_RemakeGpuTextures(SDL_GPUDevice *gpu, Sdl3Texture *t, u32 scale)
{
    Sdl3Texture fresh;
    SDL_zero(fresh);
    fresh.width = t->width;
    fresh.height = t->height;
    if (!Sdl3_MakeGpuTextures(gpu, &fresh, scale))
        return 0;
    Sdl3_FreeGpuTextures(gpu, t);
    t->gpu = fresh.gpu;
    t->src = fresh.src;
    t->gpuScale = fresh.gpuScale;
    t->blitPending = 0;
    t->dirty = 1;
    t->hdUploaded = false;
    t->dirtyRegionCount = 0;
    return 1;
}

/* ---- recorded draws ---- */

/* pipeline key bits */
enum {
    PK_LINES = 1 << 0,
    PK_BLEND = 1 << 1,
    PK_SRC_SHIFT = 2, /* 4 bits: the D3DBLEND */
    PK_DST_SHIFT = 6, /* 4 bits */
    PK_ZTEST = 1 << 10,
    PK_ZWRITE = 1 << 11,
    PK_SUBTRACT = 1 << 12, /* the colour is subtracted: destination - source (RSF_BLEND_SUB) */
    PK_WIREFRAME = 1 << 13,
    PK_COUNT = 1 << 14,
};

struct Sdl3PsParams {
    float fogColor[4];
    float mode[4]; /* texture mode (0: diffuse, 1: MODULATE, 2: MODULATE2X), alpha test, fog, specular */
};

struct Sdl3Draw {
    u32 pipelineKey;
    Sdl3Texture *texture;
    int linear;
    Sdl3PsParams ps;
    u32 firstVertex, vertexCount;
    int vr3d;
#ifdef SDW_ENABLE_VR
    int historicalPanel;
#endif
};

#ifdef SDW_ENABLE_VR
struct Sdl3ReferenceCubeVertex {
    float x, y, z;
    u8 r, g, b, a;
};
struct Sdl3NativeWorldBatch {
    u32 firstVertex, vertexCount, texturePage, batchFlags;
};
#define SDW_NATIVE_RIGID_SOLID_PAGE 0xfffffffeu
#endif

/* the Direct3D 7 state the game changes */
struct Sdl3State {
    int blend;
    int subtract; /* with blend: destination - source, not source + destination */
    u32 srcBlend, dstBlend;
    int alphaTest, zEnable, zWrite, specular, fog, linear;
    u32 cull;
    int textured; /* 0: diffuse (SELECTARG1 DIFFUSE or DISABLE), 1: MODULATE, 2: MODULATE2X */
    u32 fogColor;
    Sdl3Texture *texture;
};

static SDL_GPUBlendFactor Sdl3_BlendFactor(u32 d3dBlend)
{
    switch (d3dBlend) {
        case D3D_BLEND_ZERO:
            return SDL_GPU_BLENDFACTOR_ZERO;
        case D3D_BLEND_SRCCOLOR:
            return SDL_GPU_BLENDFACTOR_SRC_COLOR;
        case D3D_BLEND_INVSRCCOLOR:
            return SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_COLOR;
        case D3D_BLEND_SRCALPHA:
            return SDL_GPU_BLENDFACTOR_SRC_ALPHA;
        case D3D_BLEND_INVSRCALPHA:
            return SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
        case D3D_BLEND_DESTALPHA:
            return SDL_GPU_BLENDFACTOR_DST_ALPHA;
        case D3D_BLEND_INVDESTALPHA:
            return SDL_GPU_BLENDFACTOR_ONE_MINUS_DST_ALPHA;
        case D3D_BLEND_DESTCOLOR:
            return SDL_GPU_BLENDFACTOR_DST_COLOR;
        case D3D_BLEND_INVDESTCOLOR:
            return SDL_GPU_BLENDFACTOR_ONE_MINUS_DST_COLOR;
        case D3D_BLEND_SRCALPHASAT:
            return SDL_GPU_BLENDFACTOR_SRC_ALPHA_SATURATE;
        default:
            return SDL_GPU_BLENDFACTOR_ONE;
    }
}

/* ---- the device ---- */
class Sdl3RenderDevice : public RenderDevice {
public:
    Sdl3RenderDevice(SDL_GPUDevice *gpu, SDL_Window *window, u32 width, u32 height, int vrMode);
    ~Sdl3RenderDevice();
    int Init(); /* 0 when a GPU object could not be made */
    const char *Name() const { return name; }

    long BeginScene() { return 0; }
    long EndScene() { return 0; }
    void BeginSceneTransition();
    long Clear(u32 rectCount, void *rects, u32 flags, u32 color, float z, u32 stencil);
    long Present();

    void SetStateFlags(u32 rsf);
    void ClearStateFlags(u32 rsf);
    void SetTextureModulation2X(bool enabled) { state.textured = enabled ? 2 : 1; }
    void EnableAlphaBlend(int on) { state.blend = on != 0; }
    void SetBlendFunc(u32 src, u32 dst)
    {
        state.srcBlend = src;
        state.dstBlend = dst;
    }
    void SetFog(u32 color, float start, float end)
    {
        (void)start; /* vertex fog: the game computes the factor into the specular alpha */
        (void)end;
        state.fogColor = color;
    }
    void SetFogColor(u32 color) { state.fogColor = color; }

    long SetTransform(u32 which, void *matrix);
    long SetTexture(u32 stage, RdTexture *texture)
    {
        if (stage == 0)
            state.texture = (Sdl3Texture *)texture;
        return 0;
    }
    long DrawPrimitive(u32 primitive, u32 fvf, void *vertices, u32 count, u32 flags);

    long CreateVertexBuffer(u32 caps, u32 fvf, u32 vertexCount, RdVertexBuffer **out)
    {
        (void)caps;
        *out = new Sdl3VertexBuffer(this, fvf, vertexCount);
#ifdef SDW_ENABLE_VR
        RegisterVertexBuffer((Sdl3VertexBuffer *)*out);
#endif
        return 0;
    }

    s32 CreateTexture(u32 width, u32 height, u32 format, RdTexture **out, u32 *outWidth, u32 *outHeight);
    long LockTexture(RdTexture *texture, u32 access, RdLockedRect *out);
    long UnlockTexture(RdTexture *texture);
    long CopyTexture(RdTexture *dst, u32 x, u32 y, RdTexture *src, RdRect *srcRect);
    void ReleaseTexture(RdTexture *texture);
    int IsTextureLost(RdTexture *texture)
    {
        (void)texture;
        return 0;
    }
    long RestoreTexture(RdTexture *texture)
    {
        (void)texture;
        return 0;
    }
    long CreateFrameCaptureTexture(u32 width, u32 height, RdTexture **out, u32 *outWidth, u32 *outHeight);
    long CopyFrameToTexture(RdTexture *dst, RdRect *dstRect, int fromShown);

    /* world x view x projection, for ProcessVertices */
    const float *Combined();
    const float *WorldMatrix() const { return matrices[0]; }
    float Width() const { return (float)width; }
    float Height() const { return (float)height; }
#ifdef SDW_ENABLE_VR
    void RegisterVertexBuffer(Sdl3VertexBuffer *buffer);
    void UnregisterVertexBuffer(Sdl3VertexBuffer *buffer);
    Sdl3SourceVertex *ProcessedSource(const void *data, u32 index);
    void NoteProcessedRange() { vrProcessedRanges++; }
    u32 VrProcessedRanges() const { return vrProcessedRanges; }
    bool TestVrGameplayGpu(const float *perfumeCenter = nullptr, int panelTest = VR_UI_NONE, u32 *eyeHashes = nullptr);
#endif

private:
    SDL_GPUCommandBuffer *Commands();
    void Flush();
#ifdef SDW_ENABLE_VR
    long PresentVR();
    void RestoreStereoBatch();
    void SnapshotStereoBatch();
    void PrepareVrRig(float *rigView);
    void PrepareNativeWorldRig(float *rigView);
    void PrepareNativeGameplayRig(float *rigView);
    void PrepareNativeFirstPersonRig(float *rigView, bool allowWalkBob, bool allowToon);
    int ResetNativeWorld();
    int MirrorVrEye(SDL_GPUCommandBuffer *cmd, SDL_GPUTexture *source, u32 sourceWidth, u32 sourceHeight);
    int DrawVrBlackEye(SDL_GPUCommandBuffer *cmd, SDL_GPUTexture *colorTexture, SDL_GPUTexture *depthTexture);
    int InitReferenceCube();
    void DrawReferenceCube(SDL_GPUCommandBuffer *cmd, SDL_GPURenderPass *pass);
    int InitNativeWorldGeometry();
    int InitNativeWorldMaterials();
    int PrepareNativeDynamicGeometry();
    struct WorldPipelines {
        SDL_GPUGraphicsPipeline *vr3dPipeline;
        SDL_GPUGraphicsPipeline *vr3dCutoutPipeline;
        SDL_GPUGraphicsPipeline *vr3dCulledCutoutPipeline;
        SDL_GPUGraphicsPipeline *vr3dAlphaPipeline;
        SDL_GPUGraphicsPipeline *vr3dAddPipeline;
        SDL_GPUGraphicsPipeline *vr3dCulledAddPipeline;
        SDL_GPUGraphicsPipeline *vr3dCulledAlphaPipeline;
        SDL_GPUGraphicsPipeline *vr3dSkyPipeline;
    };
    int CreateWorldPipelines(WorldPipelines &pipes, SDL_GPUSampleCount samples);
    void ReleaseWorldPipelines(WorldPipelines &pipes);
    bool PrepareWorldMsaa(u32 width, u32 height);
    void ReleaseWorldMsaa();
    bool DrawNativeDynamic(SDL_GPUCommandBuffer *cmd, SDL_GPURenderPass *pass, const float *view,
                           const float *projection, const WorldPipelines &pipes, bool hideHead, bool deferTranslucent = false);
    int DrawNativeWorld(SDL_GPUCommandBuffer *cmd, const float *view, const float *projection,
                        SDL_GPUTexture *colorTexture, SDL_GPUTexture *depthTexture, u32 targetWidth, u32 targetHeight,
                        bool stereoEye = false, bool firstPersonEye = false);
    int InitVr3dPipeline();
    int EnsureVrSkyGradientResources();
    void ReleaseVrSkyGradientResources();
    int PrepareVrSkyGradient(SDL_GPUCommandBuffer *cmd, const float *view, const float *projection);
    void DrawVrSkyGradient(SDL_GPUCommandBuffer *cmd, SDL_GPURenderPass *pass, const WorldPipelines &pipes);
    void DrawVr3d(SDL_GPUCommandBuffer *cmd, SDL_GPURenderPass *pass, const Sdl3Draw *draw);
    int InitVrPausePanelPipeline();
    SDL_GPUGraphicsPipeline *CreateVrCompositionPipeline(SDL_GPUTextureFormat format);
    int DrawVrCompositionQuad(SDL_GPUCommandBuffer *cmd, SDL_GPUTexture *colorTexture,
                              u32 targetWidth, u32 targetHeight, SDL_GPUTexture *sourceTexture,
                              int preserveSourceColor = 0, u32 sourceWidth = 0, u32 sourceHeight = 0);
    void UpdateVrPausePanelAnchor(const float *rigView, const VRGameView *eyes, u32 eyeCount, int uiType);
    int PrepareVrPausePanel(const float *panelPose, int staticContent = 0, const VRCannonSight *sight = nullptr);
    int UploadVrPausePanel(SDL_GPUCommandBuffer *cmd);
    int DrawVrPausePanel(SDL_GPUCommandBuffer *cmd, const float *view, const float *projection,
                         SDL_GPUTexture *colorTexture, SDL_GPUTexture *depthTexture);
    int EnsureVrCinematicTargets();
    int BuildVrCinematicView(float *view);
    void BuildVrViewFromHistoricalCamera(const float *historicalView, const float *historicalPosition, float *view);
    int PrepareVrCinematicPanel(const float *anchor, bool map = false);
    int UploadVrCinematicPanel(SDL_GPUCommandBuffer *cmd);
    int QueueVrCinematicCapture(SDL_GPUCommandBuffer *cmd);
    void FinalizeVrCinematicCapture();
    int QueueVrCinematicPassCapture(SDL_GPUCommandBuffer *cmd);
    void FinalizeVrCinematicPassCaptures();
    void DiscardVrCinematicPassCaptures();
    int DrawVrCinematicPanel(SDL_GPUCommandBuffer *cmd, const float *view, const float *projection,
                             SDL_GPUTexture *colorTexture, SDL_GPUTexture *depthTexture);
#endif
    int CreateTargets();
    void ReleaseTargets();
    void ApplyRenderSettings();
    void BeginBatch() { batch++; }
    SDL_GPUGraphicsPipeline *Pipeline(u32 key);
    void MarkUsed(Sdl3Texture *t) { t->drawnInBatch = batch; }
    int DrawnInBatch(const Sdl3Texture *t) const { return t->drawnInBatch == batch && drawCount; }
    void WaitUntilUnused(Sdl3Texture *t)
    {
        if (DrawnInBatch(t))
            Flush();
    }
    Sdl3Vertex *AllocVertices(u32 n);
    int TrackTexture(Sdl3Texture *t);
    void UntrackTexture(Sdl3Texture *t);
    void DrawPerfOverlay();

    SDL_GPUDevice *gpu;
    SDL_Window *window;
    int vrMode;
    u32 width, height;           /* the size the game believes it renders at: the window's */
    u32 gpuWidth, gpuHeight;     /* the size of the frames: that times the screen percent */
    int appliedScale, appliedMsaa; /* the screen percent and sample count the targets were made with */
    char name[64];

    SDL_GPUShader *vertexShader, *pixelShader;
    SDL_GPUGraphicsPipeline *pipelines[PK_COUNT];
    SDL_GPUSampler *pointSampler, *linearSampler;
    SDL_GPUTextureFormat depthFormat;
    SDL_GPUTexture *frames[2];
    int current;
    SDL_GPUTexture *depth;
    SDL_GPUSampleCount sampleCount; /* 1 = no anti-aliasing */
    SDL_GPUTexture *msaaFrames[2];  /* the multisampled frames, resolved into frames[] (when sampleCount > 1) */
    Sdl3Texture white; /* bound when the game has no texture set */
    Sdl3Texture font;  /* the performance overlay's glyphs, made the first time it is shown */

    SDL_GPUCommandBuffer *commands;
    SDL_GPUBuffer *vertexBuffer;
    u32 vertexBufferSize;
    SDL_GPUTransferBuffer *transfer;
    u32 transferSize;

    /* the recorded batch */
    u32 batch;
    Sdl3Vertex *vertices;
    Sdl3SourceVertex *sourceVertices;
    u32 vertexCount, vertexCapacity;
    Sdl3Draw *draws;
    u32 drawCount, drawCapacity;
    u32 frameDraws, frameVertices; /* what the frame submitted so far, for the performance overlay */
    int clearColor, clearDepth;
    SDL_FColor clearColorValue;
    float clearDepthValue;

    /* textures, for uploading the changed ones */
    Sdl3Texture **textures;
    u32 textureCount, textureCapacity;

    Sdl3State state;
    float matrices[3][16]; /* world, view, projection */
    float combined[16];
    int combinedValid;
    SDL_GPUTexture *flushColorTarget;
    SDL_GPUTexture *flushDepthTarget;
    u32 flushWidth, flushHeight;
    const float *flushView;
    const float *flushProjection;
#ifdef SDW_ENABLE_VR
    Sdl3Vertex *stereoVertices;
    Sdl3SourceVertex *stereoSourceVertices;
    Sdl3Vr3dVertex *stereoVr3dVertices;
    Sdl3Draw *stereoDraws;
    u32 stereoVertexCapacity, stereoDrawCapacity;
    u32 stereoVertexCount, stereoDrawCount;
    float vrInitialGameplayView[16];
    float vrRigYaw;
    int vrCameraInitialized;
    int vrRightStickLatched;
    SDL_GPUShader *referenceCubeVertexShader, *referenceCubePixelShader;
    SDL_GPUGraphicsPipeline *referenceCubePipeline;
    SDL_GPUBuffer *referenceCubeVertexBuffer, *referenceCubeIndexBuffer;
    float referenceCubeMvp[16];
    int referenceCubeEnabled;
    SDL_GPUBuffer *nativeWorldVertexBuffer, *nativeWorldIndexBuffer;
    u32 nativeWorldIndexCount;
    u32 nativeWorldVertexCount, nativeWorldMeshCount, nativeWorldCpuBytes;
    float nativeWorldOrigin[3];
    float nativeRigX, nativeRigZ, nativeRigYaw;
    int nativeRigRightStickLatched;
    float nativeGameplayX, nativeGameplayY, nativeGameplayZ;
    float nativeGameplayYaw, nativeGameplayPitch, nativeGameplayHeight, nativeGameplayRear;
    float nativeGameplayYawVelocity, nativeGameplayRearVelocity;
    int nativeGameplayInitialized;
    int nativeGameplayRightStickLatched;
    int nativeGameplayRecenterHeld;
    int nativeWorldReady;
    SDL_GPUBuffer *nativeWorld3dVertexBuffer;
    Sdl3Vr3dVertex *nativeWorld3dVertices;
    Sdl3NativeWorldBatch *nativeWorldBatches;
    u32 nativeWorld3dVertexCount, nativeWorld3dCapacity;
    u32 nativeWorldBatchCount, nativeWorldBatchCapacity;
    int nativeWorldMaterialsReady;
    SDL_GPUBuffer *nativeDynamicVertexBuffer;
    Sdl3Vr3dVertex *nativeDynamicVertices;
    Sdl3NativeWorldBatch *nativeDynamicBatches;
    VRWorldTriangle *nativeDynamicTriangles;
    u32 nativeDynamicVertexCount, nativeDynamicVertexCapacity;
    u32 nativeDynamicGpuCapacity;
    u32 nativeDynamicBatchCount, nativeDynamicBatchCapacity;
    u32 nativeDynamicTriangleCapacity;
    u32 nativeDynamicFrameTriangles;
    int vrSceneTransitionActive;
    Uint64 vrSceneTransitionStartNs;
    int vrGpuFaulted;
    int vrGpuFaultLogged;
    unsigned long long nativeWorldSignature;
    SDL_GPUShader *vr3dVertexShader;
    WorldPipelines singleWorld, msaaWorld;
    SDL_GPUSampleCount worldSamples;
    SDL_GPUTexture *worldColor, *worldDepth;
    u32 worldWidth, worldHeight;
    SDL_GPUBuffer *vr3dVertexBuffer;
    u32 vr3dVertexBufferSize;
    Sdl3Vr3dVertex *vr3dVertices;
    SDL_GPUBuffer *vrSkyGradientVertexBuffer;
    SDL_GPUTransferBuffer *vrSkyGradientTransfer;
    u32 vrSkyGradientBufferSize;
    SDL_GPUTexture *titleLogo = nullptr, *menuTexture = nullptr;
    int lastMirrorWidth = 0;
    int menuPage = -1;
    Uint64 menuSince = 0;
    float menuAlpha = 0;
    float titleAspect = 1.0f;
    float titlePose[16] = {};
    Uint64 titleStart = 0, titleExit = 0;
    u32 titleVertexCount = 0;
    float titleAlpha = 0, promptAlpha = 0;
    bool titlePrompt = false;
    SDL_GPUGraphicsPipeline *vrPausePanelPipeline;
    SDL_GPUGraphicsPipeline *vrGadgetPanelPipeline;
    SDL_GPUGraphicsPipeline *vrPolishPipeline = nullptr;
    SDL_GPUGraphicsPipeline *vrDefuseAddPipeline;
    SDL_GPUGraphicsPipeline *vrReadingOpaquePipeline;
    u32 vrPausePanelSourceStart;
    int vrPausePanelCaptureType;
    SDL_GPUGraphicsPipeline *vrCompositionPipeline;
    SDL_GPUGraphicsPipeline *vrDesktopMirrorPipeline;
    SDL_GPUBuffer *vrCompositionVertexBuffer;
    SDL_GPUTransferBuffer *vrCompositionTransfer;
    u32 vrCompositionVertexBufferSize, vrCompositionTransferSize;
    SDL_GPUBuffer *vrPausePanelVertexBuffer;
    SDL_GPUTransferBuffer *vrPausePanelTransfer;
    u32 vrPausePanelVertexBufferSize, vrPausePanelTransferSize;
    Sdl3Vr3dVertex *vrPausePanelVertices;
    u32 vrPausePanelVertexCount, vrPausePanelVertexCapacity;
    u32 vrPausePanelDebugVertexStart, vrPausePanelDebugVertexCount;
    float vrPausePanelCenter[3];
    float vrPausePanelWidth, vrPausePanelHeight;
    int vrPausePanelReady;
    int vrPausePanelStaticContent;
    float vrPausePanelAnchor[16];
    int vrPausePanelAnchorValid;
    int vrPausePanelAnchorType;
    SDL_GPUTexture *vrCinematicTexture;
    SDL_GPUTexture *vrCinematicDepth;
    u32 vrCinematicWidth, vrCinematicHeight;
    SDL_GPUBuffer *vrCinematicVertexBuffer;
    SDL_GPUTransferBuffer *vrCinematicTransfer;
    u32 vrCinematicVertexBufferSize, vrCinematicTransferSize;
    Sdl3Vr3dVertex vrCinematicVertices[96];
    u32 vrCinematicVertexCount;
    float vrCinematicAnchor[16];
    int vrCinematicAnchorValid;
    int vrCinematicWasActive;
    bool vrSamCaptureTvWasActive;
    int vrCinematicFrameReady;
    int vrCinematicHistoricalFrameReady;
    Uint64 vrCinematicHistoricalFrameNumber;
    u32 vrCinematicHistoricalPassCount;
    int vrCinematicPresentationFallback;
    int vrCinematicCaptureQueued;
    int vrCinematicCaptureDone;
    SDL_GPUTransferBuffer *vrCinematicReadback;
    u32 vrCinematicReadbackSize;
    Uint64 vrCinematicHistoricalFrameSerial;
    Uint64 vrCinematicPresentationSerial;
    Sdl3CinematicPassCapture vrCinematicPassCaptures[32];
    u32 vrCinematicPassCaptureCount;
    int vrNativeCinematicIsolationActive;
    u32 vrFrame3dDraws, vrFrame3dVertices;
    u32 vrFrameXyzwDraws, vrFrameXyzwVertices;
    u32 vrTraceDraws;
    Sdl3VertexBuffer **vertexBuffers;
    u32 vertexBufferCount, vertexBufferCapacity;
    u32 vrProcessedRanges;
#endif
};

Sdl3RenderDevice::Sdl3RenderDevice(SDL_GPUDevice *gpu, SDL_Window *window, u32 width, u32 height, int vrMode)
    : gpu(gpu), window(window), vrMode(vrMode), width(width), height(height)
{
    int i;
    SDL_snprintf(name, sizeof(name), "SDL3 GPU (%s)", SDL_GetGPUDeviceDriver(gpu));
    vertexShader = pixelShader = 0;
    for (i = 0; i < PK_COUNT; i++)
        pipelines[i] = 0;
    pointSampler = linearSampler = 0;
    frames[0] = frames[1] = 0;
    current = 0;
    depth = 0;
    sampleCount = SDL_GPU_SAMPLECOUNT_1;
    msaaFrames[0] = msaaFrames[1] = 0;
    gpuWidth = width;
    gpuHeight = height;
    appliedScale = 100;
    appliedMsaa = 0;
    SDL_zero(white);
    SDL_zero(font);
    commands = 0;
    vertexBuffer = 0;
    vertexBufferSize = 0;
    transfer = 0;
    transferSize = 0;
    batch = 1;
    vertices = 0;
    sourceVertices = 0;
    vertexCount = vertexCapacity = 0;
    draws = 0;
    drawCount = drawCapacity = 0;
    frameDraws = frameVertices = 0;
    clearColor = clearDepth = 0;
    clearDepthValue = 1.0f;
    SDL_zero(clearColorValue);
    textures = 0;
    textureCount = textureCapacity = 0;

    /* Direct3D 7's defaults (the game only changes what its RSF_* bundles touch) */
    SDL_zero(state);
    state.srcBlend = D3D_BLEND_ONE;
    state.dstBlend = D3D_BLEND_ZERO;
    state.zEnable = 1; /* the render target has a z buffer */
    state.zWrite = 1;
    state.cull = D3D_CULL_CCW;
    state.textured = 1;
    for (i = 0; i < 3; i++) {
        SDL_zeroa(matrices[i]);
        matrices[i][0] = matrices[i][5] = matrices[i][10] = matrices[i][15] = 1.0f;
    }
    combinedValid = 0;
    flushColorTarget = flushDepthTarget = 0;
    flushWidth = flushHeight = 0;
    flushView = flushProjection = 0;
#ifdef SDW_ENABLE_VR
    stereoVertices = 0;
    stereoSourceVertices = 0;
    stereoVr3dVertices = 0;
    stereoDraws = 0;
    stereoVertexCapacity = stereoDrawCapacity = 0;
    stereoVertexCount = stereoDrawCount = 0;
    SDL_zeroa(vrInitialGameplayView);
    vrRigYaw = 0.0f;
    vrCameraInitialized = 0;
    vrRightStickLatched = 0;
    referenceCubeVertexShader = referenceCubePixelShader = 0;
    referenceCubePipeline = 0;
    referenceCubeVertexBuffer = referenceCubeIndexBuffer = 0;
    SDL_zeroa(referenceCubeMvp);
    referenceCubeEnabled = 0;
    nativeWorldVertexBuffer = nativeWorldIndexBuffer = 0;
    nativeWorldIndexCount = 0;
    nativeWorldVertexCount = nativeWorldMeshCount = nativeWorldCpuBytes = 0;
    nativeWorldOrigin[0] = nativeWorldOrigin[1] = nativeWorldOrigin[2] = 0.0f;
    nativeRigX = nativeRigZ = nativeRigYaw = 0.0f;
    nativeRigRightStickLatched = 0;
    nativeGameplayX = nativeGameplayY = nativeGameplayZ = 0.0f;
    nativeGameplayYaw = 0.0f;
    s_nativeGameplayYawForInput = 0.0f;
    nativeGameplayPitch = nativeGameplayHeight = nativeGameplayRear = 0.0f;
    nativeGameplayYawVelocity = nativeGameplayRearVelocity = 0.0f;
    nativeGameplayInitialized = 0;
    s_nativeGameplayYawForInput = nativeGameplayYaw;
    nativeGameplayRightStickLatched = 0;
    nativeGameplayRecenterHeld = 0;
    nativeWorldSignature = 0;
    nativeWorldReady = 0;
    nativeWorld3dVertexBuffer = 0;
    nativeWorld3dVertices = 0;
    nativeWorldBatches = 0;
    nativeWorld3dVertexCount = nativeWorld3dCapacity = 0;
    nativeWorldBatchCount = nativeWorldBatchCapacity = 0;
    nativeWorldMaterialsReady = 0;
    nativeDynamicVertexBuffer = 0;
    nativeDynamicVertices = 0;
    nativeDynamicBatches = 0;
    nativeDynamicTriangles = 0;
    nativeDynamicVertexCount = nativeDynamicVertexCapacity = 0;
    nativeDynamicGpuCapacity = 0;
    nativeDynamicBatchCount = nativeDynamicBatchCapacity = 0;
    nativeDynamicTriangleCapacity = 0;
    nativeDynamicFrameTriangles = 0;
    vrSceneTransitionActive = 0;
    vrSceneTransitionStartNs = 0;
    vrGpuFaulted = 0;
    vrGpuFaultLogged = 0;
    vr3dVertexShader = 0;
    singleWorld = {};
    msaaWorld = {};
    worldSamples = SDL_GPU_SAMPLECOUNT_1;
    worldColor = worldDepth = nullptr;
    worldWidth = worldHeight = 0;
    vr3dVertexBuffer = 0;
    vr3dVertexBufferSize = 0;
    vr3dVertices = stereoVr3dVertices = 0;
    vrSkyGradientVertexBuffer = 0;
    vrSkyGradientTransfer = 0;
    vrSkyGradientBufferSize = 0;
    vrPausePanelPipeline = 0;
    vrGadgetPanelPipeline = 0;
    vrReadingOpaquePipeline = 0;
    vrDefuseAddPipeline = 0;
    vrPausePanelSourceStart = 0;
    vrPausePanelCaptureType = VR_UI_NONE;
    vrCompositionPipeline = 0;
    vrDesktopMirrorPipeline = 0;
    vrCompositionVertexBuffer = 0;
    vrCompositionTransfer = 0;
    vrCompositionVertexBufferSize = vrCompositionTransferSize = 0;
    vrPausePanelVertexBuffer = 0;
    vrPausePanelTransfer = 0;
    vrPausePanelVertexBufferSize = vrPausePanelTransferSize = 0;
    vrPausePanelVertices = 0;
    vrPausePanelVertexCount = vrPausePanelVertexCapacity = 0;
    vrPausePanelDebugVertexStart = vrPausePanelDebugVertexCount = 0;
    SDL_zeroa(vrPausePanelCenter);
    vrPausePanelWidth = vrPausePanelHeight = 0.0f;
    vrPausePanelReady = 0;
    vrPausePanelStaticContent = 0;
    SDL_zeroa(vrPausePanelAnchor);
    vrPausePanelAnchorValid = 0;
    vrPausePanelAnchorType = VR_UI_NONE;
    vrCinematicTexture = 0;
    vrCinematicDepth = 0;
    vrCinematicWidth = vrCinematicHeight = 0;
    vrCinematicVertexBuffer = 0;
    vrCinematicTransfer = 0;
    vrCinematicVertexBufferSize = vrCinematicTransferSize = 0;
    vrCinematicVertexCount = 0;
    SDL_zeroa(vrCinematicAnchor);
    vrCinematicAnchorValid = 0;
    vrCinematicWasActive = 0;
    vrSamCaptureTvWasActive = false;
    vrCinematicFrameReady = 0;
    vrCinematicHistoricalFrameReady = 0;
    vrCinematicHistoricalFrameNumber = 0;
    vrCinematicHistoricalPassCount = 0;
    vrCinematicPresentationFallback = 0;
    vrCinematicCaptureQueued = 0;
    vrCinematicCaptureDone = 0;
    vrCinematicReadback = 0;
    vrCinematicReadbackSize = 0;
    vrCinematicHistoricalFrameSerial = 0;
    vrCinematicPresentationSerial = 0;
    SDL_zeroa(vrCinematicPassCaptures);
    vrCinematicPassCaptureCount = 0;
    vrNativeCinematicIsolationActive = 0;
    vrFrame3dDraws = vrFrame3dVertices = 0;
    vrFrameXyzwDraws = vrFrameXyzwVertices = 0;
    vrTraceDraws = 0;
    vertexBuffers = 0;
    vertexBufferCount = vertexBufferCapacity = 0;
    vrProcessedRanges = 0;
#endif
}

int Sdl3RenderDevice::Init()
{
    SDL_GPUShaderFormat formats = SDL_GetGPUShaderFormats(gpu);
    SDL_GPUShaderCreateInfo vs, ps;
    SDL_GPUSamplerCreateInfo sampler;
    SDL_GPUTextureCreateInfo tex;

    SDL_zero(vs);
    SDL_zero(ps);
    vs.stage = SDL_GPU_SHADERSTAGE_VERTEX;
    vs.num_uniform_buffers = 1;
    ps.stage = SDL_GPU_SHADERSTAGE_FRAGMENT;
    ps.num_samplers = 1;
    ps.num_uniform_buffers = 1;
    vs.entrypoint = "VSMain";
    ps.entrypoint = "PSMain";
    if (formats & SDL_GPU_SHADERFORMAT_SPIRV) {
        vs.format = ps.format = SDL_GPU_SHADERFORMAT_SPIRV;
        vs.code = g_sdl3_vs_spirv;
        vs.code_size = sizeof(g_sdl3_vs_spirv);
        ps.code = g_sdl3_ps_spirv;
        ps.code_size = sizeof(g_sdl3_ps_spirv);
    } else if (formats & SDL_GPU_SHADERFORMAT_DXBC) {
        vs.format = ps.format = SDL_GPU_SHADERFORMAT_DXBC;
        vs.code = g_sdl3_vs_dxbc;
        vs.code_size = sizeof(g_sdl3_vs_dxbc);
        ps.code = g_sdl3_ps_dxbc;
        ps.code_size = sizeof(g_sdl3_ps_dxbc);
    } else if (formats & SDL_GPU_SHADERFORMAT_MSL) {
        vs.format = ps.format = SDL_GPU_SHADERFORMAT_MSL;
        vs.code = (const Uint8 *)g_sdl3_msl;
        vs.code_size = SDL_strlen(g_sdl3_msl);
        ps.code = vs.code;
        ps.code_size = vs.code_size;
    } else {
        return SDL_SetError("no shader format this renderer has");
    }
    vertexShader = SDL_CreateGPUShader(gpu, &vs);
    pixelShader = SDL_CreateGPUShader(gpu, &ps);
    if (!vertexShader || !pixelShader)
        return 0;

    SDL_zero(sampler);
    sampler.min_filter = sampler.mag_filter = SDL_GPU_FILTER_NEAREST;
    sampler.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
    sampler.address_mode_u = sampler.address_mode_v = sampler.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_REPEAT;
    pointSampler = SDL_CreateGPUSampler(gpu, &sampler);
    sampler.min_filter = sampler.mag_filter = SDL_GPU_FILTER_LINEAR;
    linearSampler = SDL_CreateGPUSampler(gpu, &sampler);
    if (!pointSampler || !linearSampler)
        return 0;

    if (!CreateTargets())
        return 0;
#ifdef SDW_ENABLE_VR
    if (!InitReferenceCube())
        SDL_Log("SheepD3D VR: reference cube diagnostic unavailable: %s", SDL_GetError());
    if (!InitVr3dPipeline())
        SDL_Log("SheepD3D VR: XYZ pipeline unavailable: %s", SDL_GetError());
    if (!InitVrPausePanelPipeline())
        SDL_Log("SheepD3D VR: pause panel unavailable: %s", SDL_GetError());
    const char *polish = SDL_getenv("SDW_VR_TITLE_POLISH");
    if (g_options.vr && polish && !SDL_strcmp(polish, "1") && vrGadgetPanelPipeline) {
        SDL_Surface *png = SDL_LoadPNG_IO(SDL_IOFromConstMem(g_sdwTitleLogo, sizeof(g_sdwTitleLogo)), true);
        SDL_Surface *rgba = png ? SDL_ConvertSurface(png, SDL_PIXELFORMAT_RGBA32) : nullptr;
        SDL_DestroySurface(png);
        if (rgba && rgba->pitch == rgba->w * 4) {
            // Use the existing RGBA upload and historical inverted-alpha blend.
            auto *pixels = static_cast<u8 *>(rgba->pixels);
            for (int i = 3; i < rgba->pitch * rgba->h; i += 4)
                pixels[i] = 255 - pixels[i];
            Sdl3Texture image = {};
            image.width = rgba->w;
            image.height = rgba->h;
            image.hdAtlas = true;
            image.pixels = reinterpret_cast<u16 *>(pixels);
            if (Sdl3_MakeGpuTextures(gpu, &image, 1) && Sdl3_UploadNewHdAtlas(gpu, &image)) {
                titleLogo = image.gpu;
                titleAspect = (float)rgba->w / rgba->h;
                SDL_Log("POLISH-001: title PNG uploaded %dx%d", rgba->w, rgba->h);
            } else {
                Sdl3_FreeGpuTextures(gpu, &image);
            }
        }
        SDL_DestroySurface(rgba);
        if (!titleLogo)
            SDL_Log("POLISH-001: using original title: %s", SDL_GetError());
    }
    VR_TitleMenu_SetLogoReady(titleLogo != nullptr);
    vrCompositionPipeline = CreateVrCompositionPipeline(SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM);
    if (!vrCompositionPipeline)
        SDL_Log("SheepD3D VR: composition quad unavailable: %s", SDL_GetError());
#endif
    SDL_zero(tex);
    tex.type = SDL_GPU_TEXTURETYPE_2D;
    tex.layer_count_or_depth = 1;
    tex.num_levels = 1;

    /* a white texel (4444: 0xffff), bound when there is no texture: MODULATE then gives the diffuse colour */
    white.width = white.height = 1;
    white.format = TEXFMT_ARGB4444;
    white.pixels = (u16 *)SDL_malloc(2);
    white.pixels[0] = 0xffff;
    tex.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    tex.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
    tex.width = tex.height = 1;
    if (!(white.gpu = SDL_CreateGPUTexture(gpu, &tex)))
        return 0;
    white.dirty = 1;
    TrackTexture(&white);

    /* both frames black, as the original's first Clear */
    clearColor = clearDepth = 1;
    clearColorValue.a = 1.0f;
    Flush();
    current ^= 1;
    clearColor = clearDepth = 1;
    Flush();
    current ^= 1;
    return 1;
}

#ifdef SDW_ENABLE_VR
int Sdl3RenderDevice::InitReferenceCube()
{
    SDL_GPUShaderFormat formats = SDL_GetGPUShaderFormats(gpu);
    SDL_GPUShaderCreateInfo vs, ps;
    SDL_GPUGraphicsPipelineCreateInfo pi;
    SDL_GPUVertexBufferDescription vb;
    SDL_GPUVertexAttribute va[2];
    SDL_GPUColorTargetDescription color;
    Sdl3ReferenceCubeVertex vertices[24];
    u16 indices[36] = {
        0,1,2, 0,2,3, 4,5,6, 4,6,7, 8,9,10, 8,10,11,
        12,13,14, 12,14,15, 16,17,18, 16,18,19, 20,21,22, 20,22,23
    };
    const u8 colors[6][4] = {{255,0,0,255},{0,255,0,255},{0,0,255,255},
                             {255,255,0,255},{255,0,255,255},{0,255,255,255}};
    const float s = 0.25f;
    const float positions[6][12] = {
        {-s,-s,-s, s,-s,-s, s,s,-s, -s,s,-s},
        {s,-s,s, -s,-s,s, -s,s,s, s,s,s},
        {-s,-s,s, -s,-s,-s, -s,s,-s, -s,s,s},
        {s,-s,-s, s,-s,s, s,s,s, s,s,-s},
        {-s,s,-s, s,s,-s, s,s,s, -s,s,s},
        {-s,-s,s, s,-s,s, s,-s,-s, -s,-s,-s}
    };
    int face, vertex;

    SDL_zero(vs);
    SDL_zero(ps);
    vs.stage = SDL_GPU_SHADERSTAGE_VERTEX;
    vs.num_uniform_buffers = 1;
    ps.stage = SDL_GPU_SHADERSTAGE_FRAGMENT;
    vs.entrypoint = ps.entrypoint = "main";
    if (formats & SDL_GPU_SHADERFORMAT_DXIL) {
        vs.format = ps.format = SDL_GPU_SHADERFORMAT_DXIL;
        vs.code = cube_vert_dxil; vs.code_size = cube_vert_dxil_len;
        ps.code = cube_frag_dxil; ps.code_size = cube_frag_dxil_len;
    } else if (formats & SDL_GPU_SHADERFORMAT_SPIRV) {
        vs.format = ps.format = SDL_GPU_SHADERFORMAT_SPIRV;
        vs.code = cube_vert_spv; vs.code_size = cube_vert_spv_len;
        ps.code = cube_frag_spv; ps.code_size = cube_frag_spv_len;
    } else {
        return SDL_SetError("reference cube requires DXIL or SPIR-V");
    }
    referenceCubeVertexShader = SDL_CreateGPUShader(gpu, &vs);
    referenceCubePixelShader = SDL_CreateGPUShader(gpu, &ps);
    if (!referenceCubeVertexShader || !referenceCubePixelShader)
        return 0;

    SDL_zero(pi);
    SDL_zero(vb);
    SDL_zeroa(va);
    SDL_zero(color);
    vb.slot = 0; vb.pitch = sizeof(Sdl3ReferenceCubeVertex); vb.input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX;
    va[0].location = 0; va[0].buffer_slot = 0; va[0].format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3; va[0].offset = 0;
    va[1].location = 1; va[1].buffer_slot = 0; va[1].format = SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM; va[1].offset = 12;
    color.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    pi.vertex_shader = referenceCubeVertexShader;
    pi.fragment_shader = referenceCubePixelShader;
    pi.vertex_input_state.vertex_buffer_descriptions = &vb;
    pi.vertex_input_state.num_vertex_buffers = 1;
    pi.vertex_input_state.vertex_attributes = va;
    pi.vertex_input_state.num_vertex_attributes = 2;
    pi.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    pi.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_BACK;
    pi.rasterizer_state.front_face = SDL_GPU_FRONTFACE_CLOCKWISE;
    pi.depth_stencil_state.enable_depth_test = true;
    pi.depth_stencil_state.enable_depth_write = true;
    pi.depth_stencil_state.compare_op = Sdl3_VrNativeDepthCompareOp();
    pi.target_info.color_target_descriptions = &color;
    pi.target_info.num_color_targets = 1;
    pi.target_info.has_depth_stencil_target = true;
    pi.target_info.depth_stencil_format = depthFormat;
    referenceCubePipeline = SDL_CreateGPUGraphicsPipeline(gpu, &pi);
    if (!referenceCubePipeline)
        return 0;

    for (face = 0; face < 6; face++)
        for (vertex = 0; vertex < 4; vertex++) {
            Sdl3ReferenceCubeVertex *v = &vertices[face * 4 + vertex];
            v->x = positions[face][vertex * 3 + 0];
            v->y = positions[face][vertex * 3 + 1];
            v->z = positions[face][vertex * 3 + 2];
            v->r = colors[face][0]; v->g = colors[face][1]; v->b = colors[face][2]; v->a = colors[face][3];
        }
    {
        SDL_GPUBufferCreateInfo bi;
        SDL_GPUTransferBufferCreateInfo ti;
        SDL_GPUTransferBuffer *transfer;
        SDL_GPUCommandBuffer *cmd;
        SDL_GPUCopyPass *copy;
        SDL_zero(bi); bi.usage = SDL_GPU_BUFFERUSAGE_VERTEX; bi.size = sizeof(vertices);
        referenceCubeVertexBuffer = SDL_CreateGPUBuffer(gpu, &bi);
        SDL_zero(bi); bi.usage = SDL_GPU_BUFFERUSAGE_INDEX; bi.size = sizeof(indices);
        referenceCubeIndexBuffer = SDL_CreateGPUBuffer(gpu, &bi);
        SDL_zero(ti); ti.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD; ti.size = sizeof(vertices) + sizeof(indices);
        transfer = SDL_CreateGPUTransferBuffer(gpu, &ti);
        if (!referenceCubeVertexBuffer || !referenceCubeIndexBuffer || !transfer)
            return 0;
        {
            u8 *mapped = (u8 *)SDL_MapGPUTransferBuffer(gpu, transfer, false);
            if (!mapped) return 0;
            SDL_memcpy(mapped, vertices, sizeof(vertices));
            SDL_memcpy(mapped + sizeof(vertices), indices, sizeof(indices));
            SDL_UnmapGPUTransferBuffer(gpu, transfer);
        }
        cmd = SDL_AcquireGPUCommandBuffer(gpu);
        if (!cmd) {
            SDL_ReleaseGPUTransferBuffer(gpu, transfer);
            return 0;
        }
        copy = SDL_BeginGPUCopyPass(cmd);
        if (!copy) {
            SDL_CancelGPUCommandBuffer(cmd);
            SDL_ReleaseGPUTransferBuffer(gpu, transfer);
            return 0;
        }
        {
            SDL_GPUTransferBufferLocation from = {transfer, 0};
            SDL_GPUBufferRegion to = {referenceCubeVertexBuffer, 0, sizeof(vertices)};
            SDL_UploadToGPUBuffer(copy, &from, &to, false);
            from.offset = sizeof(vertices);
            to.buffer = referenceCubeIndexBuffer; to.size = sizeof(indices);
            SDL_UploadToGPUBuffer(copy, &from, &to, false);
        }
        SDL_EndGPUCopyPass(copy);
        if (!SDL_SubmitGPUCommandBuffer(cmd)) {
            SDL_ReleaseGPUTransferBuffer(gpu, transfer);
            return 0;
        }
        SDL_ReleaseGPUTransferBuffer(gpu, transfer);
    }
    SDL_Log("SheepD3D VR: reference cube pipeline initialized with true XYZ + MVP path");
    return 1;
}

int Sdl3RenderDevice::InitVr3dPipeline()
{
    SDL_GPUShaderFormat formats = SDL_GetGPUShaderFormats(gpu);
    SDL_GPUShaderCreateInfo vs;

#ifdef SDW_QUEST_XR
    alignas(4) static const Uint8 code[] = {
#include "vr3d.spv.inc"
    };
    if (!(formats & SDL_GPU_SHADERFORMAT_SPIRV))
        return SDL_SetError("Quest XYZ requires SPIR-V");
    SDL_zero(vs);
    vs.stage = SDL_GPU_SHADERSTAGE_VERTEX;
    vs.format = SDL_GPU_SHADERFORMAT_SPIRV;
    vs.code = code;
    vs.code_size = sizeof(code);
    SDL_Log("Quest XYZ SPIR-V vertex shader, %u bytes", (unsigned)sizeof(code));
#else
    if (!(formats & SDL_GPU_SHADERFORMAT_DXBC))
        return SDL_SetError("experimental XYZ pipeline currently requires DXBC");
    SDL_zero(vs);
    vs.stage = SDL_GPU_SHADERSTAGE_VERTEX;
    vs.format = SDL_GPU_SHADERFORMAT_DXBC;
    vs.code = g_sdl3_vr_vs_dxbc;
    vs.code_size = sizeof(g_sdl3_vr_vs_dxbc);
#endif
    vs.entrypoint = "VSMain";
    vs.num_uniform_buffers = 1;
    vr3dVertexShader = SDL_CreateGPUShader(gpu, &vs);
    if (!vr3dVertexShader)
        return 0;
    if (!CreateWorldPipelines(singleWorld, SDL_GPU_SAMPLECOUNT_1))
        return 0;
#ifdef SDW_QUEST_GAMEPLAY
    if (vrMode) {
        const int request = Options_VrMsaa();
        worldSamples = Sdl3_BestSampleCount(g_msaaSupportMask, request);
        if (worldSamples != SDL_GPU_SAMPLECOUNT_1 && !CreateWorldPipelines(msaaWorld, worldSamples)) {
            SDL_Log("Q007 MSAA pipeline failed, using single sample: %s", SDL_GetError());
            ReleaseWorldPipelines(msaaWorld);
            worldSamples = SDL_GPU_SAMPLECOUNT_1;
        }
        SDL_Log("Q007 MSAA requested=%d support2=%d support4=%d pipeline=%d", request,
                !!(g_msaaSupportMask & 1), !!(g_msaaSupportMask & 2), 1 << (int)worldSamples);
    }
#endif
    return 1;
}

int Sdl3RenderDevice::CreateWorldPipelines(WorldPipelines &pipes, SDL_GPUSampleCount samples)
{
    SDL_GPUGraphicsPipelineCreateInfo pi;
    SDL_GPUVertexBufferDescription vb;
    SDL_GPUVertexAttribute va[4];
    SDL_GPUColorTargetDescription color;
    SDL_zero(pi);
    pi.multisample_state.sample_count = samples;
    SDL_zero(vb);
    SDL_zeroa(va);
    SDL_zero(color);
    vb.slot = 0;
    vb.pitch = sizeof(Sdl3Vr3dVertex);
    vb.input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX;
    va[0].location = 0; va[0].buffer_slot = 0; va[0].format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3; va[0].offset = 0;
    va[1].location = 1; va[1].buffer_slot = 0; va[1].format = SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM; va[1].offset = 12;
    va[2].location = 2; va[2].buffer_slot = 0; va[2].format = SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM; va[2].offset = 16;
    va[3].location = 3; va[3].buffer_slot = 0; va[3].format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2; va[3].offset = 20;
    color.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    pi.vertex_shader = vr3dVertexShader;
    pi.fragment_shader = pixelShader;
    pi.vertex_input_state.vertex_buffer_descriptions = &vb;
    pi.vertex_input_state.num_vertex_buffers = 1;
    pi.vertex_input_state.vertex_attributes = va;
    pi.vertex_input_state.num_vertex_attributes = 4;
    pi.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    pi.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
    pi.depth_stencil_state.enable_depth_test = true;
    pi.depth_stencil_state.enable_depth_write = true;
    pi.depth_stencil_state.compare_op = Sdl3_VrNativeDepthCompareOp();
    pi.target_info.color_target_descriptions = &color;
    pi.target_info.num_color_targets = 1;
    pi.target_info.has_depth_stencil_target = true;
    pi.target_info.depth_stencil_format = depthFormat;
    pipes.vr3dPipeline = SDL_CreateGPUGraphicsPipeline(gpu, &pi);
    if (!pipes.vr3dPipeline)
        return 0;
    /* Binary color-key foliage uses the same opaque depth state, but its
     * fragment shader is instructed to discard transparent texels. This is
     * opt-in and selected only for the affected sprite pages. */
    pipes.vr3dCutoutPipeline = SDL_CreateGPUGraphicsPipeline(gpu, &pi);
    if (!pipes.vr3dCutoutPipeline)
        return 0;
    const char *butterflyCutout = SDL_getenv("SDW_VR_LEVEL2_BUTTERFLY_CUTOUT");
    const char *level2MaterialAlpha = SDL_getenv("SDW_VR_LEVEL2_MATERIAL_ALPHA");
    const char *level3MaterialAlpha = SDL_getenv("SDW_VR_LEVEL3_MATERIAL_ALPHA");
    const bool level3Sprites = level3MaterialAlpha && SDL_strcmp(level3MaterialAlpha, "1") == 0;
    const char *level4MaterialAlpha = SDL_getenv("SDW_VR_LEVEL4_MATERIAL_ALPHA");
    const bool level4Materials = level4MaterialAlpha && SDL_strcmp(level4MaterialAlpha, "1") == 0;
    const char *campaignAlpha = SDL_getenv("SDW_VR_CAMPAIGN_ALPHA");
    const bool campaignMaterials = campaignAlpha && SDL_strcmp(campaignAlpha, "1") == 0;
    const char *wheelTitle = SDL_getenv("SDW_VR_TITLE_WHEEL_SCENE");
    const bool wheelTitleMaterials = wheelTitle && wheelTitle[0] && wheelTitle[0] != '0';
    const char *hubAlpha = SDL_getenv("SDW_VR_HUB_MATERIAL_ALPHA");
    const char *counter = SDL_getenv("SDW_VR_HUB_SHEEP_COUNTER_FIX");
    const bool hubMaterials = hubAlpha && SDL_strcmp(hubAlpha, "1") == 0;
    if ((butterflyCutout && SDL_strcmp(butterflyCutout, "1") == 0) ||
        (level2MaterialAlpha && SDL_strcmp(level2MaterialAlpha, "1") == 0) ||
        level3Sprites || level4Materials || hubMaterials ||
        (!counter || SDL_strcmp(counter, "1") == 0)) {
        // Preserve the classic front-face selection for cutouts with authored winding.
        SDL_GPUGraphicsPipelineCreateInfo cutout = pi;
        cutout.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_BACK;
        cutout.rasterizer_state.front_face = SDL_GPU_FRONTFACE_CLOCKWISE;
        pipes.vr3dCulledCutoutPipeline = SDL_CreateGPUGraphicsPipeline(gpu, &cutout);
        if (!pipes.vr3dCulledCutoutPipeline)
            return 0;
    }
    /* Textured historical pages can carry their alpha mode in the page state
     * rather than in RenderPoly::type.  Keep these variants opt-in and use
     * the inverted-alpha factors of the original renderer. */
    color.blend_state.enable_blend = true;
    color.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    color.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
    color.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    color.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
    color.blend_state.color_blend_op = SDL_GPU_BLENDOP_ADD;
    color.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
    pi.depth_stencil_state.enable_depth_write = false;
    pipes.vr3dAlphaPipeline = SDL_CreateGPUGraphicsPipeline(gpu, &pi);
    if (!pipes.vr3dAlphaPipeline)
        return 0;
    const char *level2Foliage = SDL_getenv("SDW_VR_LEVEL2_FOLIAGE");
    if ((level2Foliage && SDL_strcmp(level2Foliage, "1") == 0) || level3Sprites || level4Materials ||
        campaignMaterials || hubMaterials || wheelTitleMaterials) {
        // The soft foliage sheets have reverse-winding copies. Draw the
        // visible side once, as in the classic sorted alpha pass.
        SDL_GPUGraphicsPipelineCreateInfo foliage = pi;
        foliage.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_BACK;
        foliage.rasterizer_state.front_face = SDL_GPU_FRONTFACE_CLOCKWISE;
        pipes.vr3dCulledAlphaPipeline = SDL_CreateGPUGraphicsPipeline(gpu, &foliage);
        if (!pipes.vr3dCulledAlphaPipeline)
            return 0;
    }
    color.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    color.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    pipes.vr3dAddPipeline = SDL_CreateGPUGraphicsPipeline(gpu, &pi);
    if (!pipes.vr3dAddPipeline)
        return 0;
    const char *caveBeams = SDL_getenv("SDW_VR_LVL01_LIGHT_BEAMS");
    const char *level2Beams = SDL_getenv("SDW_VR_LEVEL2_ENTRANCE_BEAMS");
    const char *level3Lights = SDL_getenv("SDW_VR_LEVEL3_LIGHTS");
    const char *level4Lights = SDL_getenv("SDW_VR_LEVEL4_LIGHTS");
    const char *campaignLights = SDL_getenv("SDW_VR_CAMPAIGN_LIGHTS");
    const char *hubLights = SDL_getenv("SDW_VR_HUB_WORLD_LIGHTS");
    if ((caveBeams && SDL_strcmp(caveBeams, "1") == 0) ||
        (level2Beams && SDL_strcmp(level2Beams, "1") == 0) || level3Sprites || level4Materials ||
        (level3Lights && SDL_strcmp(level3Lights, "1") == 0) ||
        (level4Lights && SDL_strcmp(level4Lights, "1") == 0) ||
        (campaignLights && SDL_strcmp(campaignLights, "1") == 0) ||
        (hubLights && SDL_strcmp(hubLights, "1") == 0) || wheelTitleMaterials) {
        // Classic WORLD draws clockwise faces (screen Y down). These volumes
        // have distinct sides, so blending both would add light twice.
        pi.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_BACK;
        pi.rasterizer_state.front_face = SDL_GPU_FRONTFACE_CLOCKWISE;
        pipes.vr3dCulledAddPipeline = SDL_CreateGPUGraphicsPipeline(gpu, &pi);
        if (!pipes.vr3dCulledAddPipeline)
            return 0;
        pi.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
        pi.rasterizer_state.front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE;
    }
    color.blend_state.enable_blend = false;
    /* WorldObj_DrawSky is a rotation-only pass in the historical renderer. */
    pi.depth_stencil_state.enable_depth_test = false;
    pi.depth_stencil_state.enable_depth_write = false;
    pipes.vr3dSkyPipeline = SDL_CreateGPUGraphicsPipeline(gpu, &pi);
    if (!pipes.vr3dSkyPipeline)
        return 0;
    SDL_Log("SheepD3D VR: experimental XYZ pipeline initialized (shared game fragment shader)");
    return 1;
}

void Sdl3RenderDevice::ReleaseWorldPipelines(WorldPipelines &pipes)
{
    if (pipes.vr3dPipeline)
        SDL_ReleaseGPUGraphicsPipeline(gpu, pipes.vr3dPipeline);
    if (pipes.vr3dCutoutPipeline)
        SDL_ReleaseGPUGraphicsPipeline(gpu, pipes.vr3dCutoutPipeline);
    if (pipes.vr3dCulledCutoutPipeline)
        SDL_ReleaseGPUGraphicsPipeline(gpu, pipes.vr3dCulledCutoutPipeline);
    if (pipes.vr3dAlphaPipeline)
        SDL_ReleaseGPUGraphicsPipeline(gpu, pipes.vr3dAlphaPipeline);
    if (pipes.vr3dAddPipeline)
        SDL_ReleaseGPUGraphicsPipeline(gpu, pipes.vr3dAddPipeline);
    if (pipes.vr3dCulledAddPipeline)
        SDL_ReleaseGPUGraphicsPipeline(gpu, pipes.vr3dCulledAddPipeline);
    if (pipes.vr3dCulledAlphaPipeline)
        SDL_ReleaseGPUGraphicsPipeline(gpu, pipes.vr3dCulledAlphaPipeline);
    if (pipes.vr3dSkyPipeline)
        SDL_ReleaseGPUGraphicsPipeline(gpu, pipes.vr3dSkyPipeline);
    pipes = {};
}

void Sdl3RenderDevice::ReleaseWorldMsaa()
{
    if (worldColor) SDL_ReleaseGPUTexture(gpu, worldColor);
    if (worldDepth) SDL_ReleaseGPUTexture(gpu, worldDepth);
    worldColor = worldDepth = nullptr;
    worldWidth = worldHeight = 0;
}

bool Sdl3RenderDevice::PrepareWorldMsaa(u32 width, u32 height)
{
    if (worldSamples == SDL_GPU_SAMPLECOUNT_1)
        return false;
    // The eyes are submitted in order. Only the resolved XR image survives each pass.
    if (worldWidth == width && worldHeight == height && worldColor && worldDepth)
        return true;
    ReleaseWorldMsaa();
    SDL_GPUTextureCreateInfo tex = {};
    tex.type = SDL_GPU_TEXTURETYPE_2D;
    tex.width = width;
    tex.height = height;
    tex.layer_count_or_depth = tex.num_levels = 1;
    tex.sample_count = worldSamples;
    tex.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    tex.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
    worldColor = SDL_CreateGPUTexture(gpu, &tex);
    tex.format = depthFormat;
    tex.usage = SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET;
    if (worldColor) worldDepth = SDL_CreateGPUTexture(gpu, &tex);
    if (!worldColor || !worldDepth) {
        SDL_Log("Q007 MSAA allocation failed, using single sample: %s", SDL_GetError());
        ReleaseWorldMsaa();
        worldSamples = SDL_GPU_SAMPLECOUNT_1;
        return false;
    }
    worldWidth = width;
    worldHeight = height;
    SDL_Log("Q007 MSAA targets=%ux%u samples=%d resolve=XR", width, height, 1 << (int)worldSamples);
    return true;
}

static u32 Sdl3_VrSkyGradientColor(float worldUp)
{
    /* A stylized atmospheric palette: a cool lower band, a soft blue-mauve
     * haze at the horizon, and a lighter upper distance. The historical sky
     * mesh is still drawn afterward and remains visually authoritative. */
    const float lower[3] = {0.045f, 0.055f, 0.135f};
    const float haze[3] = {0.245f, 0.215f, 0.405f};
    const float upper[3] = {0.075f, 0.135f, 0.305f};
    float t, smooth;
    float r, g, b;
    if (worldUp < -0.18f) {
        t = SDL_clamp((worldUp + 1.0f) / 0.82f, 0.0f, 1.0f);
        smooth = t * t * (3.0f - 2.0f * t);
        r = lower[0] + (haze[0] - lower[0]) * smooth;
        g = lower[1] + (haze[1] - lower[1]) * smooth;
        b = lower[2] + (haze[2] - lower[2]) * smooth;
    } else {
        t = SDL_clamp((worldUp + 0.18f) / 1.18f, 0.0f, 1.0f);
        smooth = t * t * (3.0f - 2.0f * t);
        r = haze[0] + (upper[0] - haze[0]) * smooth;
        g = haze[1] + (upper[1] - haze[1]) * smooth;
        b = haze[2] + (upper[2] - haze[2]) * smooth;
    }
    return 0xff000000u |
           ((u32)(SDL_clamp(r, 0.0f, 1.0f) * 255.0f) << 16) |
           ((u32)(SDL_clamp(g, 0.0f, 1.0f) * 255.0f) << 8) |
           (u32)(SDL_clamp(b, 0.0f, 1.0f) * 255.0f);
}

static u32 Sdl3_VrLevel2SkyGradientColor(float worldUp)
{
    // Sampled from the original WAR sky's lower dome, turquoise horizon
    // and blue vault. RGB values include the engine's 1.03 color expansion.
    static const struct {
        float elevation;
        u32 rgb;
    } stops[] = {
        {-1.0f, 0x35763a},
        {-0.62f, 0x0093b8},
        {-0.44f, 0x208c8c},
        {0.0f, 0x208c8c},
        {0.14f, 0x007f78},
        {0.32f, 0x007474},
        {0.86f, 0x0067af}
    };
    for (unsigned i = 1; i < SDL_arraysize(stops); ++i) {
        if (worldUp > stops[i].elevation)
            continue;
        const auto &a = stops[i - 1], &b = stops[i];
        const float t = SDL_clamp((worldUp - a.elevation) / (b.elevation - a.elevation), 0.0f, 1.0f);
        u32 color = 0xff000000u;
        for (unsigned shift = 0; shift < 24; shift += 8) {
            const float lo = (float)((a.rgb >> shift) & 255), hi = (float)((b.rgb >> shift) & 255);
            color |= (u32)(lo + (hi - lo) * t + 0.5f) << shift;
        }
        return color;
    }
    return 0xff000000u | stops[SDL_arraysize(stops) - 1].rgb;
}

int Sdl3RenderDevice::EnsureVrSkyGradientResources()
{
    const u32 bytes = 24 * sizeof(Sdl3Vr3dVertex);
    if (vrSkyGradientVertexBuffer && vrSkyGradientTransfer)
        return 1;
    SDL_GPUBufferCreateInfo bufferInfo;
    SDL_GPUTransferBufferCreateInfo transferInfo;
    SDL_zero(bufferInfo);
    SDL_zero(transferInfo);
    bufferInfo.usage = SDL_GPU_BUFFERUSAGE_VERTEX;
    bufferInfo.size = bytes;
    transferInfo.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    transferInfo.size = bytes;
    vrSkyGradientVertexBuffer = SDL_CreateGPUBuffer(gpu, &bufferInfo);
    vrSkyGradientTransfer = SDL_CreateGPUTransferBuffer(gpu, &transferInfo);
    if (!vrSkyGradientVertexBuffer || !vrSkyGradientTransfer) {
        SDL_Log("SheepDogVR sky gradient: resource creation failed: %s", SDL_GetError());
        ReleaseVrSkyGradientResources();
        return 0;
    }
    vrSkyGradientBufferSize = bytes;
    return 1;
}

void Sdl3RenderDevice::ReleaseVrSkyGradientResources()
{
    if (vrSkyGradientVertexBuffer)
        SDL_ReleaseGPUBuffer(gpu, vrSkyGradientVertexBuffer);
    if (vrSkyGradientTransfer)
        SDL_ReleaseGPUTransferBuffer(gpu, vrSkyGradientTransfer);
    vrSkyGradientVertexBuffer = 0;
    vrSkyGradientTransfer = 0;
    vrSkyGradientBufferSize = 0;
}

int Sdl3RenderDevice::PrepareVrSkyGradient(SDL_GPUCommandBuffer *cmd, const float *view,
                                           const float *projection)
{
    static const float rows[5] = {-1.0f, -0.48f, 0.02f, 0.48f, 1.0f};
    Sdl3Vr3dVertex vertices[24];
    SDL_GPUCopyPass *copy;
    SDL_GPUTransferBufferLocation from;
    SDL_GPUBufferRegion to;
    u8 *mapped;
    const float invProjectionX = projection[0] ? 1.0f / projection[0] : 1.0f;
    const float invProjectionY = projection[5] ? 1.0f / projection[5] : 1.0f;

    if (!cmd || !view || !projection || !EnsureVrSkyGradientResources())
        return 0;
    const char *skySetting = SDL_getenv("SDW_VR_LEVEL2_SKY_GRADIENT");
    const bool level2Sky = VR_NativeFpsGetScene() == SCENE_LVL_02 && skySetting && SDL_strcmp(skySetting, "1") == 0;

    for (u32 row = 0; row < 4; row++) {
        const float y0 = rows[row];
        const float y1 = rows[row + 1];
        const float positions[6][2] = {
            {-1.0f, y0}, {1.0f, y0}, {1.0f, y1},
            {-1.0f, y0}, {1.0f, y1}, {-1.0f, y1}
        };
        for (u32 vertex = 0; vertex < 6; vertex++) {
            const float clipX = positions[vertex][0];
            const float clipY = positions[vertex][1];
            const float rayX = (clipX + projection[8]) * invProjectionX;
            const float rayY = (clipY + projection[9]) * invProjectionY;
            const float rayZ = -1.0f;
            const float worldX = rayX * view[0] + rayY * view[1] + rayZ * view[2];
            const float worldY = rayX * view[4] + rayY * view[5] + rayZ * view[6];
            const float worldZ = rayX * view[8] + rayY * view[9] + rayZ * view[10];
            const float length = SDL_sqrtf(worldX * worldX + worldY * worldY + worldZ * worldZ);
            Sdl3Vr3dVertex &dst = vertices[row * 6 + vertex];
            dst.x = clipX;
            dst.y = clipY;
            dst.z = 0.0f;
            const float elevation = length > 0.0001f ? worldY / length : 0.0f;
            dst.diffuse = level2Sky ? Sdl3_VrLevel2SkyGradientColor(elevation) : Sdl3_VrSkyGradientColor(elevation);
            dst.specular = 0xffffffffu;
            dst.u = dst.v = 0.0f;
        }
    }

    mapped = (u8 *)SDL_MapGPUTransferBuffer(gpu, vrSkyGradientTransfer, true);
    if (!mapped)
        return 0;
    SDL_memcpy(mapped, vertices, vrSkyGradientBufferSize);
    SDL_UnmapGPUTransferBuffer(gpu, vrSkyGradientTransfer);
    copy = SDL_BeginGPUCopyPass(cmd);
    if (!copy)
        return 0;
    from.transfer_buffer = vrSkyGradientTransfer;
    from.offset = 0;
    to.buffer = vrSkyGradientVertexBuffer;
    to.offset = 0;
    to.size = vrSkyGradientBufferSize;
    SDL_UploadToGPUBuffer(copy, &from, &to, true);
    SDL_EndGPUCopyPass(copy);
    return 1;
}

void Sdl3RenderDevice::DrawVrSkyGradient(SDL_GPUCommandBuffer *cmd, SDL_GPURenderPass *pass, const WorldPipelines &pipes)
{
    SDL_GPUBufferBinding binding;
    SDL_GPUTextureSamplerBinding sampler;
    Sdl3PsParams params;
    float identity[16] = {
        1.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 1.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 1.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 1.0f
    };
    if (!cmd || !pass || !vrSkyGradientVertexBuffer || !pipes.vr3dSkyPipeline || !white.gpu)
        return;
    binding.buffer = vrSkyGradientVertexBuffer;
    binding.offset = 0;
    SDL_BindGPUVertexBuffers(pass, 0, &binding, 1);
    SDL_BindGPUGraphicsPipeline(pass, pipes.vr3dSkyPipeline);
    sampler.texture = white.gpu;
    sampler.sampler = pointSampler;
    SDL_BindGPUFragmentSamplers(pass, 0, &sampler, 1);
    SDL_zero(params);
    params.mode[0] = 0.0f;
    params.mode[1] = 0.0f;
    SDL_PushGPUVertexUniformData(cmd, 0, identity, sizeof(identity));
    SDL_PushGPUFragmentUniformData(cmd, 0, &params, sizeof(params));
    SDL_DrawGPUPrimitives(pass, 24, 1, 0, 0);
}

int Sdl3RenderDevice::InitVrPausePanelPipeline()
{
    SDL_GPUGraphicsPipelineCreateInfo pi;
    SDL_GPUVertexBufferDescription vb;
    SDL_GPUVertexAttribute va[4];
    SDL_GPUColorTargetDescription color;

    if (!vr3dVertexShader || !pixelShader)
        return SDL_SetError("pause panel requires the VR 3D and game fragment shaders");
    SDL_zero(pi);
    SDL_zero(vb);
    SDL_zeroa(va);
    SDL_zero(color);
    vb.slot = 0;
    vb.pitch = sizeof(Sdl3Vr3dVertex);
    vb.input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX;
    va[0].location = 0; va[0].buffer_slot = 0; va[0].format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3; va[0].offset = 0;
    va[1].location = 1; va[1].buffer_slot = 0; va[1].format = SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM; va[1].offset = 12;
    va[2].location = 2; va[2].buffer_slot = 0; va[2].format = SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM; va[2].offset = 16;
    va[3].location = 3; va[3].buffer_slot = 0; va[3].format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2; va[3].offset = 20;
    color.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    color.blend_state.enable_blend = true;
    color.blend_state.enable_color_write_mask = true;
    color.blend_state.color_write_mask = SDL_GPU_COLORCOMPONENT_R | SDL_GPU_COLORCOMPONENT_G |
                                         SDL_GPU_COLORCOMPONENT_B | SDL_GPU_COLORCOMPONENT_A;
    color.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
    color.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    color.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    color.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    color.blend_state.color_blend_op = SDL_GPU_BLENDOP_ADD;
    color.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
    pi.vertex_shader = vr3dVertexShader;
    pi.fragment_shader = pixelShader;
    pi.vertex_input_state.vertex_buffer_descriptions = &vb;
    pi.vertex_input_state.num_vertex_buffers = 1;
    pi.vertex_input_state.vertex_attributes = va;
    pi.vertex_input_state.num_vertex_attributes = 4;
    pi.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    pi.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
    pi.rasterizer_state.enable_depth_clip = true;
    pi.depth_stencil_state.enable_depth_test = false;
    pi.depth_stencil_state.enable_depth_write = false;
    pi.target_info.color_target_descriptions = &color;
    pi.target_info.num_color_targets = 1;
    pi.target_info.has_depth_stencil_target = true;
    pi.target_info.depth_stencil_format = depthFormat;
    vrPausePanelPipeline = SDL_CreateGPUGraphicsPipeline(gpu, &pi);
    if (!vrPausePanelPipeline)
        return 0;
    const char *reading = SDL_getenv("SDW_VR_READING_PANELS");
    const bool readingEnabled = reading && reading[0] == '1';
    const bool gaugeEnabled = MineDetector_VrGaugeEnabled();
    if (readingEnabled || gaugeEnabled || DoorLevel_VrInfoEnabled() || Battery_VrHudEnabled()) {
        SDL_GPUColorTargetDescription opaque = color;
        opaque.blend_state.enable_blend = false;
        opaque.blend_state.color_write_mask &= ~SDL_GPU_COLORCOMPONENT_A;
        pi.target_info.color_target_descriptions = &opaque;
        vrReadingOpaquePipeline = SDL_CreateGPUGraphicsPipeline(gpu, &pi);
        if (!vrReadingOpaquePipeline)
            return 0;
        pi.target_info.color_target_descriptions = &color;
    }
    /* Historical texture pages encode transparency inversely: the original
     * D3D path uses inverse-source-alpha as the source factor and source-alpha
     * as the destination factor. Keep the existing conventional pipeline for
     * pause UI, and use the historical factors for the gadget wheel so atlas
     * background texels remain transparent. */
    color.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    color.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
    color.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    color.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
    vrGadgetPanelPipeline = SDL_CreateGPUGraphicsPipeline(gpu, &pi);
    if (!vrGadgetPanelPipeline)
        return 0;
#ifdef SDW_QUEST_XR
    if (g_options.vr && Options_Polish()) {
        alignas(4) static const unsigned char code[] = {
#include "vr_panel.spv.inc"
        };
        SDL_GPUShaderCreateInfo ps = {};
        ps.stage = SDL_GPU_SHADERSTAGE_FRAGMENT;
        ps.format = SDL_GPU_SHADERFORMAT_SPIRV;
        ps.entrypoint = "PSMain";
        ps.num_samplers = ps.num_uniform_buffers = 1;
        ps.code = code;
        ps.code_size = sizeof(code);
        SDL_GPUShader *shader = SDL_CreateGPUShader(gpu, &ps);
        if (!shader) return 0;
        pi.fragment_shader = shader;
        vrPolishPipeline = SDL_CreateGPUGraphicsPipeline(gpu, &pi);
        pi.fragment_shader = pixelShader;
        SDL_ReleaseGPUShader(gpu, shader);
        if (!vrPolishPipeline) return 0;
        SDL_Log("Q009 Vulkan panel opacity enabled");
    }
#endif
    const char *defuse = SDL_getenv("SDW_VR_MINE_DEFUSE_PANEL");
    if ((defuse && SDL_strcmp(defuse, "1") == 0) || readingEnabled || gaugeEnabled) {
        // The flashing defuse glyphs are authored on an additive DAV page.
        color.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        color.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        vrDefuseAddPipeline = SDL_CreateGPUGraphicsPipeline(gpu, &pi);
        if (!vrDefuseAddPipeline)
            return 0;
    }
    SDL_Log("SheepD3D VR: pause and gadget panel pipelines initialized (historical 2D source, native stereo pass)");
    return 1;
}

SDL_GPUGraphicsPipeline *Sdl3RenderDevice::CreateVrCompositionPipeline(SDL_GPUTextureFormat format)
{
    SDL_GPUGraphicsPipelineCreateInfo pi;
    SDL_GPUVertexBufferDescription vb;
    SDL_GPUVertexAttribute va[4];
    SDL_GPUColorTargetDescription color;
    if (!vr3dVertexShader || !pixelShader) {
        SDL_SetError("composition quad requires the VR 3D and game fragment shaders");
        return nullptr;
    }
    SDL_zero(pi);
    SDL_zero(vb);
    SDL_zeroa(va);
    SDL_zero(color);
    vb.slot = 0;
    vb.pitch = sizeof(Sdl3Vr3dVertex);
    vb.input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX;
    va[0].location = 0; va[0].buffer_slot = 0; va[0].format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3; va[0].offset = 0;
    va[1].location = 1; va[1].buffer_slot = 0; va[1].format = SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM; va[1].offset = 12;
    va[2].location = 2; va[2].buffer_slot = 0; va[2].format = SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM; va[2].offset = 16;
    va[3].location = 3; va[3].buffer_slot = 0; va[3].format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2; va[3].offset = 20;
    color.format = format;
    color.blend_state.enable_blend = false;
    color.blend_state.enable_color_write_mask = true;
    color.blend_state.color_write_mask = SDL_GPU_COLORCOMPONENT_R | SDL_GPU_COLORCOMPONENT_G |
                                         SDL_GPU_COLORCOMPONENT_B | SDL_GPU_COLORCOMPONENT_A;
    pi.vertex_shader = vr3dVertexShader;
    pi.fragment_shader = pixelShader;
    pi.vertex_input_state.vertex_buffer_descriptions = &vb;
    pi.vertex_input_state.num_vertex_buffers = 1;
    pi.vertex_input_state.vertex_attributes = va;
    pi.vertex_input_state.num_vertex_attributes = 4;
    pi.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    pi.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
    pi.rasterizer_state.enable_depth_clip = false;
    pi.depth_stencil_state.enable_depth_test = false;
    pi.depth_stencil_state.enable_depth_write = false;
    pi.target_info.color_target_descriptions = &color;
    pi.target_info.num_color_targets = 1;
    pi.target_info.has_depth_stencil_target = false;
    return SDL_CreateGPUGraphicsPipeline(gpu, &pi);
}

int Sdl3RenderDevice::DrawVrCompositionQuad(SDL_GPUCommandBuffer *cmd, SDL_GPUTexture *colorTexture,
                                             u32 targetWidth, u32 targetHeight, SDL_GPUTexture *sourceTexture,
                                             int preserveSourceColor, u32 sourceWidth, u32 sourceHeight)
{
    static const u32 patternColors[6] = {
        0xffff3030u, 0xff30ff30u, 0xff3030ffu,
        0xffff3030u, 0xff3030ffu, 0xffffffffu
    };
    // Subtle scan bands on the actual XR quad. Never affect the desktop mirror.
    const bool bands = !preserveSourceColor && sourceTexture && Options_Polish() && Options_Extra(VX_LINES);
    const u32 bytes = (bands ? 12 : 6) * sizeof(Sdl3Vr3dVertex);
    Sdl3Vr3dVertex vertices[12];
    SDL_GPUTransferBufferCreateInfo transferInfo;
    SDL_GPUBufferCreateInfo bufferInfo;
    SDL_GPUTransferBufferLocation from;
    SDL_GPUBufferRegion to;
    SDL_GPUCopyPass *copy;
    SDL_GPUColorTargetInfo color;
    SDL_GPURenderPass *pass;
    SDL_GPUViewport viewport;
    SDL_GPUBufferBinding binding;
    SDL_GPUTextureSamplerBinding sampler;
    Sdl3PsParams params;
    float identity[16];
    float positions[6][3];
    float left = -1.0f, right = 1.0f, bottom = -1.0f, top = 1.0f;
    SDL_GPUGraphicsPipeline *pipeline = preserveSourceColor ? vrDesktopMirrorPipeline : vrCompositionPipeline;
    if (!cmd || !colorTexture || !targetWidth || !targetHeight || !pipeline || !white.gpu)
        return 0;
    if (preserveSourceColor && sourceTexture && sourceWidth && sourceHeight) {
        const float sourceAspect = (float)sourceWidth / (float)sourceHeight;
        const float targetAspect = (float)targetWidth / (float)targetHeight;
        if (sourceAspect > targetAspect) {
            const float fittedHeight = (float)targetWidth / sourceAspect;
            top = fittedHeight / (float)targetHeight;
            bottom = -top;
        } else {
            const float fittedWidth = (float)targetHeight * sourceAspect;
            right = fittedWidth / (float)targetWidth;
            left = -right;
        }
    }
    positions[0][0] = left;  positions[0][1] = bottom; positions[0][2] = 0.0f;
    positions[1][0] = right; positions[1][1] = bottom; positions[1][2] = 0.0f;
    positions[2][0] = right; positions[2][1] = top;    positions[2][2] = 0.0f;
    positions[3][0] = left;  positions[3][1] = bottom; positions[3][2] = 0.0f;
    positions[4][0] = right; positions[4][1] = top;    positions[4][2] = 0.0f;
    positions[5][0] = left;  positions[5][1] = top;    positions[5][2] = 0.0f;
    for (u32 i = 0; i < 6; i++) {
        vertices[i].x = positions[i][0];
        vertices[i].y = positions[i][1];
        vertices[i].z = positions[i][2];
        vertices[i].diffuse = preserveSourceColor ? 0xffffffffu : patternColors[i];
        vertices[i].specular = 0xffffffffu;
        /* The geometry may be letterboxed while the source must still be
         * sampled over its complete [0,1] range. */
        vertices[i].u = (i == 0 || i == 3 || i == 5) ? 0.0f : 1.0f;
        vertices[i].v = (i == 0 || i == 1 || i == 3) ? 1.0f : 0.0f;
    }
    if (bands) {
        for (int i=0; i<6; ++i) {
            vertices[6+i] = vertices[i];
            vertices[6+i].diffuse = 0xffdddddd;
        }
    }
    if (!vrCompositionTransfer || vrCompositionTransferSize < bytes) {
        if (vrCompositionTransfer)
            SDL_ReleaseGPUTransferBuffer(gpu, vrCompositionTransfer);
        SDL_zero(transferInfo);
        transferInfo.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
        transferInfo.size = bytes;
        vrCompositionTransfer = SDL_CreateGPUTransferBuffer(gpu, &transferInfo);
        vrCompositionTransferSize = vrCompositionTransfer ? bytes : 0;
    }
    if (!vrCompositionVertexBuffer || vrCompositionVertexBufferSize < bytes) {
        if (vrCompositionVertexBuffer)
            SDL_ReleaseGPUBuffer(gpu, vrCompositionVertexBuffer);
        SDL_zero(bufferInfo);
        bufferInfo.usage = SDL_GPU_BUFFERUSAGE_VERTEX;
        bufferInfo.size = bytes;
        vrCompositionVertexBuffer = SDL_CreateGPUBuffer(gpu, &bufferInfo);
        vrCompositionVertexBufferSize = vrCompositionVertexBuffer ? bytes : 0;
    }
    if (!vrCompositionTransfer || !vrCompositionVertexBuffer)
        return 0;
    u8 *mapped = (u8 *)SDL_MapGPUTransferBuffer(gpu, vrCompositionTransfer, true);
    if (!mapped)
        return 0;
    SDL_memcpy(mapped, vertices, bytes);
    SDL_UnmapGPUTransferBuffer(gpu, vrCompositionTransfer);
    copy = SDL_BeginGPUCopyPass(cmd);
    if (!copy)
        return 0;
    from.transfer_buffer = vrCompositionTransfer;
    from.offset = 0;
    to.buffer = vrCompositionVertexBuffer;
    to.offset = 0;
    to.size = bytes;
    SDL_UploadToGPUBuffer(copy, &from, &to, true);
    SDL_EndGPUCopyPass(copy);

    SDL_zero(color);
    color.texture = colorTexture;
    color.load_op = SDL_GPU_LOADOP_CLEAR;
    color.store_op = SDL_GPU_STOREOP_STORE;
    color.clear_color.r = 0.02f;
    color.clear_color.g = 0.02f;
    color.clear_color.b = 0.02f;
    color.clear_color.a = 1.0f;
    pass = SDL_BeginGPURenderPass(cmd, &color, 1, 0);
    if (!pass)
        return 0;
    viewport.x = viewport.y = 0.0f;
    viewport.w = (float)targetWidth;
    viewport.h = (float)targetHeight;
    viewport.min_depth = 0.0f;
    viewport.max_depth = 1.0f;
    SDL_SetGPUViewport(pass, &viewport);
    SDL_BindGPUGraphicsPipeline(pass, pipeline);
    binding.buffer = vrCompositionVertexBuffer;
    binding.offset = 0;
    SDL_BindGPUVertexBuffers(pass, 0, &binding, 1);
    SDL_zeroa(identity);
    identity[0] = identity[5] = identity[10] = identity[15] = 1.0f;
    SDL_PushGPUVertexUniformData(cmd, 0, identity, sizeof(identity));
    SDL_zero(params);
    params.mode[0] = sourceTexture ? 1.0f : 0.0f;
    sampler.texture = sourceTexture ? sourceTexture : white.gpu;
    sampler.sampler = pointSampler;
    SDL_BindGPUFragmentSamplers(pass, 0, &sampler, 1);
    SDL_PushGPUFragmentUniformData(cmd, 0, &params, sizeof(params));
    SDL_DrawGPUPrimitives(pass, 6, 1, 0, 0);
    if (bands) {
        for (int j=1; j<10; j+=2) {
            SDL_Rect strip = {0, (int)targetHeight*j/10, (int)targetWidth, SDL_max(1,(int)targetHeight/125)};
            SDL_SetGPUScissor(pass, &strip);
            SDL_DrawGPUPrimitives(pass, 6, 1, 6, 0);
        }
    }
    SDL_EndGPURenderPass(pass);
    return 1;
}

static int Sdl3_BuildVrUiAnchor(const float *rigView, const VRGameView *eyes, u32 eyeCount, float *anchor)
{
    float leftView[16], rightView[16], leftPose[16], rightPose[16];
    float right[3], up[3], back[3], length;
    if (!rigView || !eyes || eyeCount < 2 || !anchor)
        return 0;
    Sdl3_MatMul(rigView, eyes[0].view, leftView);
    Sdl3_MatMul(rigView, eyes[1].view, rightView);
    Sdl3_InvertRigid(leftView, leftPose);
    Sdl3_InvertRigid(rightView, rightPose);
    SDL_memcpy(anchor, leftPose, sizeof(float) * 16);
    anchor[12] = (leftPose[12] + rightPose[12]) * 0.5f;
    anchor[13] = (leftPose[13] + rightPose[13]) * 0.5f;
    anchor[14] = (leftPose[14] + rightPose[14]) * 0.5f;
    /* The inverses above are the final eye-to-world poses actually used by
     * the GPU. Their third basis row is the camera's back axis; OpenXR's
     * viewing direction is its negation. Keep that sign explicit here so UI
     * placement cannot silently turn into a behind-the-head placement. */
    right[0] = (leftPose[0] + rightPose[0]) * 0.5f;
    right[1] = (leftPose[1] + rightPose[1]) * 0.5f;
    right[2] = (leftPose[2] + rightPose[2]) * 0.5f;
    back[0] = (leftPose[8] + rightPose[8]) * 0.5f;
    back[1] = (leftPose[9] + rightPose[9]) * 0.5f;
    back[2] = (leftPose[10] + rightPose[10]) * 0.5f;
    length = SDL_sqrtf(right[0] * right[0] + right[1] * right[1] + right[2] * right[2]);
    if (length < 0.0001f)
        return 0;
    right[0] /= length; right[1] /= length; right[2] /= length;
    length = right[0] * back[0] + right[1] * back[1] + right[2] * back[2];
    back[0] -= right[0] * length;
    back[1] -= right[1] * length;
    back[2] -= right[2] * length;
    length = SDL_sqrtf(back[0] * back[0] + back[1] * back[1] + back[2] * back[2]);
    if (length < 0.0001f)
        return 0;
    back[0] /= length; back[1] /= length; back[2] /= length;
    up[0] = back[1] * right[2] - back[2] * right[1];
    up[1] = back[2] * right[0] - back[0] * right[2];
    up[2] = back[0] * right[1] - back[1] * right[0];
    anchor[0] = right[0]; anchor[1] = right[1]; anchor[2] = right[2];
    anchor[4] = up[0]; anchor[5] = up[1]; anchor[6] = up[2];
    anchor[8] = back[0]; anchor[9] = back[1]; anchor[10] = back[2];
    anchor[3] = anchor[7] = anchor[11] = 0.0f;
    anchor[15] = 1.0f;
    return 1;
}

/* Historical UI vertices arrive in the desktop render viewport, after the
 * original 512x240 virtual coordinates have been scaled by Screen::ScaleX/Y.
 * Convert back to the virtual screen before mapping onto the VR quad. */
static int Sdl3_NormalizeHistoricalUi(float sourceX, float sourceY, float sourceWidth, float sourceHeight,
                                      float *normalizedX, float *normalizedY)
{
    float virtualX, virtualY;
    if (!normalizedX || !normalizedY || sourceWidth <= 0.0f || sourceHeight <= 0.0f)
        return 0;
    virtualX = sourceX * (512.0f / sourceWidth);
    virtualY = sourceY * (240.0f / sourceHeight);
    *normalizedX = virtualX / 512.0f - 0.5f;
    *normalizedY = 0.5f - virtualY / 240.0f;
    return 1;
}

static void Sdl3_RunVrUiSpatialSelfTest(void)
{
    static int done;
    const float pi = 3.1415926535f;
    int degrees;
    if (done || !SDL_getenv("SDW_VR_UI_SELF_TEST") || SDL_getenv("SDW_VR_UI_SELF_TEST")[0] != '1')
        return;
    done = 1;
    for (degrees = 0; degrees < 360; degrees += 45) {
        VRGameView eyes[2];
        float rigView[16], anchor[16];
        float yaw = degrees * pi / 180.0f;
        float c = SDL_cosf(yaw), s = SDL_sinf(yaw);
        float eyeOffset = 0.06f;
        float expectedX = 12.0f + c * 1.25f - s * 0.0f;
        float expectedZ = -7.0f + s * 1.25f + c * 0.0f;
        SDL_zeroa(rigView);
        rigView[0] = c; rigView[2] = -s;
        rigView[5] = 1.0f;
        rigView[8] = s; rigView[10] = c;
        rigView[15] = 1.0f;
        rigView[12] = -(12.0f * rigView[0] - 7.0f * rigView[8]);
        rigView[13] = -3.0f;
        rigView[14] = -(12.0f * rigView[2] - 7.0f * rigView[10]);
        SDL_zeroa(eyes);
        eyes[0].view[0] = eyes[0].view[5] = eyes[0].view[10] = eyes[0].view[15] = 1.0f;
        eyes[1].view[0] = eyes[1].view[5] = eyes[1].view[10] = eyes[1].view[15] = 1.0f;
        eyes[0].view[12] = eyeOffset;
        eyes[1].view[12] = -eyeOffset;
        if (!Sdl3_BuildVrUiAnchor(rigView, eyes, 2, anchor)) {
            SDL_Log("SheepDogVR VR UI self-test FAILED: anchor construction at %d degrees", degrees);
            return;
        }
        {
            float center[3] = { anchor[12] - anchor[8] * 1.8f * 256.0f,
                                anchor[13] - anchor[9] * 1.8f * 256.0f,
                                anchor[14] - anchor[10] * 1.8f * 256.0f };
            float positionError = SDL_sqrtf((anchor[12] - 12.0f) * (anchor[12] - 12.0f) +
                                            (anchor[13] - 3.0f) * (anchor[13] - 3.0f) +
                                            (anchor[14] + 7.0f) * (anchor[14] + 7.0f));
            float lookX = center[0] - anchor[12], lookY = center[1] - anchor[13], lookZ = center[2] - anchor[14];
            float expectedLookX = -anchor[8] * 1.8f * 256.0f;
            float expectedLookY = -anchor[9] * 1.8f * 256.0f;
            float expectedLookZ = -anchor[10] * 1.8f * 256.0f;
            float lookError = SDL_fabsf(lookX - expectedLookX) + SDL_fabsf(lookY - expectedLookY) +
                              SDL_fabsf(lookZ - expectedLookZ);
            float determinant = anchor[0] * (anchor[5] * anchor[10] - anchor[6] * anchor[9]) -
                                anchor[4] * (anchor[1] * anchor[10] - anchor[2] * anchor[9]) +
                                anchor[8] * (anchor[1] * anchor[6] - anchor[2] * anchor[5]);
            if (positionError > 0.001f || lookError > 0.001f || SDL_fabsf(determinant - 1.0f) > 0.001f) {
                SDL_Log("SheepDogVR VR UI self-test FAILED at %d degrees: position %.6f look %.6f det %.6f",
                        degrees, (double)positionError, (double)lookError, (double)determinant);
                return;
            }
            (void)expectedX;
            (void)expectedZ;
        }
    }
    {
        const float sourceSizes[][2] = {{512.0f, 240.0f}, {1280.0f, 720.0f}, {1920.0f, 1080.0f}};
        unsigned sizeIndex;
        for (sizeIndex = 0; sizeIndex < sizeof(sourceSizes) / sizeof(sourceSizes[0]); sizeIndex++) {
            float normalizedX, normalizedY;
            float sourceX = sourceSizes[sizeIndex][0] * 0.5f;
            float sourceY = sourceSizes[sizeIndex][1] * 0.5f;
            if (!Sdl3_NormalizeHistoricalUi(sourceX, sourceY, sourceSizes[sizeIndex][0], sourceSizes[sizeIndex][1],
                                            &normalizedX, &normalizedY) ||
                SDL_fabsf(normalizedX) > 0.0001f || SDL_fabsf(normalizedY) > 0.0001f) {
                SDL_Log("SheepDogVR VR UI self-test FAILED: historical center mapping at %.0fx%.0f",
                        (double)sourceSizes[sizeIndex][0], (double)sourceSizes[sizeIndex][1]);
                return;
            }
        }
    }
    SDL_Log("SheepDogVR VR UI self-test PASS: cyclopean anchor, 8 yaw orientations, IPD midpoint, distance and determinant");
}

void Sdl3RenderDevice::UpdateVrPausePanelAnchor(const float *rigView, const VRGameView *eyes, u32 eyeCount, int uiType)
{
    if (uiType == VR_UI_NONE || !eyes || eyeCount < 2) {
        vrPausePanelAnchorValid = 0;
        vrPausePanelAnchorType = VR_UI_NONE;
        return;
    }
    // Nonmodal HUD elements accompany locomotion.
    if (vrPausePanelAnchorValid && vrPausePanelAnchorType == uiType &&
        uiType != VR_UI_MINE_GAUGE && uiType != VR_UI_HUB_LEVEL_INFO && uiType != VR_UI_BATTERY_HUD)
        return;
    if (!Sdl3_BuildVrUiAnchor(rigView, eyes, eyeCount, vrPausePanelAnchor)) {
        vrPausePanelAnchorValid = 0;
        vrPausePanelAnchorType = VR_UI_NONE;
        return;
    }
    vrPausePanelAnchorValid = 1;
    vrPausePanelAnchorType = uiType;
}

int Sdl3RenderDevice::PrepareVrPausePanel(const float *panelPose, int staticContent, const VRCannonSight *sight)
{
    float center[3], right[3], up[3], forward[3];
    const int uiType = VR_GetHistoricalUiType();
    const bool title = !staticContent && ((uiType == VR_UI_TITLE && VR_TitleMenu_UsesWheelPresentation()) ||
                                          uiType == VR_UI_OPTIONS);
    const bool reading = !staticContent && uiType != VR_UI_NONE && uiType == VR_GetActiveReadingPanel();
    const bool gauge = !staticContent && uiType == VR_UI_MINE_GAUGE;
    const bool levelInfo = !staticContent && uiType == VR_UI_HUB_LEVEL_INFO;
    const bool battery = !staticContent && uiType == VR_UI_BATTERY_HUD;
    const bool defuse = !staticContent && uiType == VR_UI_DEFUSE;
    const bool frameContent = defuse || gauge;
    titlePrompt = title && uiType == VR_UI_TITLE && titleLogo && VR_TitleMenu_LogoPrompt();
    const Uint64 now = SDL_GetTicks();
    const double openingTime = titlePrompt ? Music_TitleSeconds() : -1.;
    const bool opening = openingTime >= 0.;
    const float flight = (float)(openingTime - 8.970);
    const bool speech = !staticContent && uiType == VR_UI_NONE && VR_HasSpeech();
    if (speech) VR_MenuBegin(VR_CARD_DIALOGUE);
    const bool stage = title && VR_TitleMenu_UsesWheelPresentation();
    const bool polished = (title && !titlePrompt && (stage || Options_FullUI() || Options_Polish())) ||
                          (reading && Options_FullUI()) || speech;
    int page = polished && vrGadgetPanelPipeline ? VR_MenuPage() : -1;
    if (page >= 0 && (!menuTexture || VR_MenuChanged())) {
        auto *pixels = static_cast<unsigned int *>(SDL_malloc(VR_CARD_W * VR_CARD_H * 4));
        Sdl3Texture card = {};
        card.width = VR_CARD_W;
        card.height = VR_CARD_H;
        card.hdAtlas = true;
        card.pixels = reinterpret_cast<u16 *>(pixels);
        if (pixels && VR_MenuRaster(pixels) && Sdl3_MakeGpuTextures(gpu, &card, 1) &&
            Sdl3_UploadNewHdAtlas(gpu, &card)) {
            if (menuTexture) SDL_ReleaseGPUTexture(gpu, menuTexture);
            menuTexture = card.gpu;
            SDL_Log("POLISH-002: menu page %d uploaded", page);
        } else {
            Sdl3_FreeGpuTextures(gpu, &card);
            if (menuTexture) SDL_ReleaseGPUTexture(gpu, menuTexture);
            menuTexture = nullptr;
            page = -1; // Draw the original batch if rasterization or upload fails.
            SDL_Log("POLISH-002: menu fallback: %s", SDL_GetError());
        }
        SDL_free(pixels);
    }
    if (menuPage != page) menuSince = now;
    menuPage = page;
    if (page >= 0) {
        if (stage) panelPose = titlePose;
        const float t = SDL_min(1.0f, (float)(now - menuSince) / 135.0f);
        menuAlpha = speech ? 1.f : t*t*(3.0f - 2.0f*t);
        titleAlpha = page == 0 && titleLogo ? 1.0f : 0.0f;
        titleStart = titleExit = 0;
    } else if (titlePrompt) {
        if (!titleStart || titleExit)
            titleStart = now;
        titleExit = 0;
        const float t = SDL_min(1.0f, (float)(now - titleStart) / 400.0f);
        titleAlpha = t * t * (3.0f - 2.0f * t);
        promptAlpha = titleAlpha * (0.87f + 0.13f * SDL_sinf((float)(now-titleStart) * 0.0028f));
        if (opening) {
            titleAlpha = flight < 0.f ? 0.f : SDL_min(1.f,.08f + flight*7.f);
            promptAlpha *= SDL_clamp((float)(openingTime-10.50)*3.f,0.f,1.f);
        }
        panelPose = titlePose;
    } else if (titleStart && title && uiType == VR_UI_TITLE) {
        if (!titleExit)
            titleExit = now;
        titleAlpha = SDL_min(titleAlpha, SDL_max(0.0f, 1.0f - (float)(now-titleExit) / 140.0f));
    } else {
        titleAlpha = 0;
        titleStart = titleExit = 0;
    }
    // A real axial dolly in stage coordinates. The final pose is POLISH-001.
    const bool flying = opening && flight>=0.f && flight<1.38f;
    const float tFly = SDL_clamp(flight/.73f,0.f,1.f);
    const float left = 1.f-tFly*tFly*(3.f-2.f*tFly);
    const float bounce = SDL_clamp((flight-.55f)/.38f,0.f,1.f);
    const float depth = flying ? 4.3f*left-.072f*SDL_sinf(bounce*3.14159265f) : 0.f;
    const u32 logoVertices = titleVertexCount = titleAlpha > 0.f ? (flying ? 43u*6 : 6u) : 0u;
    if (opening && SDL_getenv("SDW_VR_OPTIONS_SELF_TEST"))
        SDL_Log("POLISH-004 t=%.4f z=%.4f logo=%.3f prompt=%.3f",openingTime,1.75f+depth,titleAlpha,promptAlpha);
    const float worldUnits = Sdl3_VrSetting("SDW_VR_WORLD_UNITS_PER_METER", 256.0f);
    const bool adjust = Options_Polish() && (title || reading || speech) && !titlePrompt;
    const float uiScale = adjust ? Options_Extra(VX_UI_SCALE)/100.f : 1.f;
    const float uiY = adjust ? Options_Extra(VX_UI_Y)/100.f : 0.f;
    const float panelDistance = (adjust ? Options_Extra(VX_UI_DISTANCE)/100.f : speech ? 1.75f : staticContent ? Sdl3_VrSetting("SDW_VR_CRT_DISTANCE", 1.8f) :
                                 (title || reading || gauge || levelInfo || battery) ? 1.75f : Sdl3_VrSetting("SDW_VR_UI_DISTANCE_METERS",
                                                Sdl3_VrSetting("SDW_VR_PAUSE_DISTANCE_METERS", 1.8f))) *
                                worldUnits;
    float panelWidth = (staticContent ? Sdl3_VrSetting("SDW_VR_CRT_WIDTH", 1.4375f) :
                              gauge ? 0.16f : levelInfo ? 1.85f : battery ? 1.75f : reading ? 1.65f : title ? 1.55f : Sdl3_VrSetting("SDW_VR_UI_WIDTH_METERS",
                                             Sdl3_VrSetting("SDW_VR_PAUSE_WIDTH_METERS", 1.1f))) *
                       worldUnits;
    const float panelVerticalOffset = (staticContent ? Sdl3_VrSetting("SDW_VR_CRT_VERTICAL_OFFSET", 0.0f) :
                                       titlePrompt ? 0.30f : title ? 0.15f : reading ? -0.07f : gauge ? -0.24f :
                                       Sdl3_VrSetting("SDW_VR_UI_VERTICAL_OFFSET_METERS", 0.0f)) *
                                      worldUnits;
    const float panelHorizontalOffset = (gauge ? -0.42f : battery ? 0.26f : 0.0f) * worldUnits;
    /* Historical UI is authored on the fixed 512 x 240 virtual screen. The
     * headset swapchain size must not change its aspect ratio. */
    panelWidth *= uiScale;
    float panelHeight = panelWidth * (240.0f / 512.0f);
    const int uiState = VR_GetHistoricalUiState();
    const int uiTrace = SDL_getenv("SDW_VR_UI_TRACE") && SDL_getenv("SDW_VR_UI_TRACE")[0] == '1';
    const int uiDebug = SDL_getenv("SDW_VR_UI_DEBUG") && SDL_getenv("SDW_VR_UI_DEBUG")[0] == '1';
    static int previousUiType = VR_UI_NONE;
    static int previousUiState = 0;
    static u32 previousUiDrawCount = 0;
    static u32 previousUiVertexCount = 0;
    float sourceMinX = 0.0f, sourceMaxX = 0.0f, sourceMinY = 0.0f, sourceMaxY = 0.0f;
    u32 i;

    vrPausePanelReady = 0;
    vrPausePanelStaticContent = staticContent != 0;
    vrPausePanelVertexCount = 0;
    vrPausePanelSourceStart = 0;
    const bool gadgetsOnly = !staticContent && uiType == VR_UI_GADGETS && VR_IsGadgetPanelIsolationEnabled();
    vrPausePanelCaptureType = frameContent || gadgetsOnly || title || reading || levelInfo || battery ? uiType : VR_UI_NONE;
    vrPausePanelDebugVertexStart = vrPausePanelDebugVertexCount = 0;
    vrPausePanelWidth = panelWidth;
    vrPausePanelHeight = panelHeight;
    if (uiTrace && (previousUiType != uiType || previousUiState != uiState)) {
        SDL_Log("SheepDogVR VR UI: panel=%s historicalState=%d", VR_GetHistoricalUiTypeName(uiType), uiState);
        previousUiType = uiType;
        previousUiState = uiState;
        previousUiDrawCount = previousUiVertexCount = 0;
    }
    if ((!staticContent && uiType == VR_UI_NONE && (!speech || page < 0)) || !vrPausePanelPipeline ||
        (!staticContent && !speech && !stereoVertexCount && !uiDebug))
        return 1;
    if (SDL_getenv("SDW_VR_PAUSE_PANEL") && SDL_getenv("SDW_VR_PAUSE_PANEL")[0] == '0')
        return 1;
    u32 sourceVertexCount = speech ? 0u : sight ? 24u : staticContent ? 6u : stereoVertexCount;
    if (vrPausePanelCaptureType != VR_UI_NONE) {
        u32 first = stereoVertexCount, end = 0;
        for (u32 drawIndex = 0; drawIndex < stereoDrawCount; ++drawIndex) {
            const auto &draw = stereoDraws[drawIndex];
            if (draw.historicalPanel != vrPausePanelCaptureType || draw.vr3d || !draw.vertexCount ||
                draw.firstVertex > stereoVertexCount || draw.vertexCount > stereoVertexCount - draw.firstVertex)
                continue;
            first = SDL_min(first, draw.firstVertex);
            end = SDL_max(end, draw.firstVertex + draw.vertexCount);
        }
        if (first >= end)
            return 1;
        vrPausePanelSourceStart = first;
        sourceVertexCount = end - first;
        if (frameContent) {
            // Frame the captured sprites of these small historical HUDs.
            const auto &origin = stereoVertices[first];
            sourceMinX = sourceMaxX = origin.x;
            sourceMinY = sourceMaxY = origin.y;
            for (u32 drawIndex = 0; drawIndex < stereoDrawCount; ++drawIndex) {
                const auto &draw = stereoDraws[drawIndex];
                if (draw.historicalPanel != uiType || draw.vr3d || !draw.vertexCount ||
                    draw.firstVertex > end || draw.vertexCount > end - draw.firstVertex)
                    continue;
                for (u32 vertex = draw.firstVertex; vertex < draw.firstVertex + draw.vertexCount; ++vertex) {
                    const auto &source = stereoVertices[vertex];
                    sourceMinX = SDL_min(sourceMinX, source.x);
                    sourceMaxX = SDL_max(sourceMaxX, source.x);
                    sourceMinY = SDL_min(sourceMinY, source.y);
                    sourceMaxY = SDL_max(sourceMaxY, source.y);
                }
            }
            if (sourceMaxX <= sourceMinX || sourceMaxY <= sourceMinY || !width || !height)
                return 1;
            panelHeight *= ((sourceMaxY - sourceMinY) / (float)height) /
                           ((sourceMaxX - sourceMinX) / (float)width);
            if (gauge && panelHeight > 0.46f * worldUnits) {
                panelWidth *= 0.46f * worldUnits / panelHeight;
                panelHeight = 0.46f * worldUnits;
                vrPausePanelWidth = panelWidth;
            }
            vrPausePanelHeight = panelHeight;
        }
    }
    {
        const u32 debugVertexCount = (!staticContent && uiDebug) ? 36u : 0u;
        const u32 requiredVertexCount = sourceVertexCount + debugVertexCount + logoVertices + (page >= 0 ? 6u : 0u);
        if (requiredVertexCount > vrPausePanelVertexCapacity) {
            Sdl3Vr3dVertex *grown = (Sdl3Vr3dVertex *)SDL_realloc(vrPausePanelVertices,
                                                                   requiredVertexCount * sizeof(*vrPausePanelVertices));
            if (!grown)
                return 0;
            vrPausePanelVertices = grown;
            vrPausePanelVertexCapacity = requiredVertexCount;
        }
        vrPausePanelDebugVertexStart = sourceVertexCount;
        vrPausePanelDebugVertexCount = debugVertexCount;
    }
    /* panelPose is built from the inverse of the final per-eye view matrices.
     * Its third basis row is back, so the actual gaze direction is -back.
     * Place the panel center from the cyclopean HMD position and that gaze
     * vector; the vertical setting only moves the center along HMD up. */
    forward[0] = -panelPose[8];
    forward[1] = -panelPose[9];
    forward[2] = -panelPose[10];
    for (u32 axis = 0; axis < 3; ++axis)
        center[axis] = panelPose[12 + axis] + forward[axis] * panelDistance +
                       panelPose[4 + axis] * (panelVerticalOffset + uiY*worldUnits) + panelPose[axis] * panelHorizontalOffset;
    vrPausePanelCenter[0] = center[0];
    vrPausePanelCenter[1] = center[1];
    vrPausePanelCenter[2] = center[2];
    right[0] = panelPose[0]; right[1] = panelPose[1]; right[2] = panelPose[2];
    up[0] = panelPose[4]; up[1] = panelPose[5]; up[2] = panelPose[6];
    if (sight) {
        // Only the plane axes face the headset. Both eyes see one ballistic world point.
        center[0] = sight->position[0] - nativeWorldOrigin[0];
        center[1] = nativeWorldOrigin[1] - sight->position[1];
        center[2] = nativeWorldOrigin[2] - sight->position[2];
        float dist2 = 0;
        for (int axis = 0; axis < 3; ++axis) {
            const float d = center[axis] - panelPose[12 + axis];
            dist2 += d * d;
            vrPausePanelCenter[axis] = center[axis];
        }
        const float unit = SDL_sqrtf(dist2) * 0.002f;
        static const unsigned corner[] = {0, 1, 3, 0, 3, 2};
        for (unsigned n = 0; n < sourceVertexCount; ++n) {
            const int *r = sight->rects[n / 6];
            const unsigned c = corner[n % 6];
            const float x = r[(c & 1) * 2] * unit, y = -r[1 + (c & 2)] * unit;
            vrPausePanelVertices[n] = {center[0] + right[0]*x + up[0]*y,
                                       center[1] + right[1]*x + up[1]*y,
                                       center[2] + right[2]*x + up[2]*y,
                                       sight->color, 0xff000000u, 0, 0};
        }
        vrPausePanelVertexCount = sourceVertexCount;
        vrPausePanelReady = 1;
        return 1;
    }
    if (staticContent) {
        static const float local[6][2] = {
            {-0.5f, -0.5f}, {0.5f, -0.5f}, {0.5f, 0.5f},
            {-0.5f, -0.5f}, {0.5f, 0.5f}, {-0.5f, 0.5f}
        };
        static const u32 colors[6] = {
            0xffff3030u, 0xff30ff30u, 0xff3030ffu,
            0xffff3030u, 0xff3030ffu, 0xffffffffu
        };
        for (u32 n = 0; n < 6; n++) {
            Sdl3Vr3dVertex &vertex = vrPausePanelVertices[n];
            vertex.x = center[0] + right[0] * local[n][0] * panelWidth +
                       up[0] * local[n][1] * panelHeight;
            vertex.y = center[1] + right[1] * local[n][0] * panelWidth +
                       up[1] * local[n][1] * panelHeight;
            vertex.z = center[2] + right[2] * local[n][0] * panelWidth +
                       up[2] * local[n][1] * panelHeight;
            vertex.diffuse = colors[n];
            vertex.specular = 0xffffffffu;
            vertex.u = local[n][0] + 0.5f;
            vertex.v = 0.5f - local[n][1];
        }
        vrPausePanelVertexCount = 6;
        vrPausePanelReady = 1;
        return 1;
    }
    if (uiDebug) {
        static int loggedType = VR_UI_NONE;
        if (loggedType != uiType) {
            SDL_Log("SheepDogVR VR UI debug: anchor=(%.3f,%.3f,%.3f) center=(%.3f,%.3f,%.3f) "
                    "right=(%.5f,%.5f,%.5f) up=(%.5f,%.5f,%.5f) back=(%.5f,%.5f,%.5f) "
                    "distance=%.3fm width=%.3fm height=%.3fm",
                    (double)panelPose[12], (double)panelPose[13], (double)panelPose[14],
                    (double)center[0], (double)center[1], (double)center[2],
                    (double)right[0], (double)right[1], (double)right[2],
                    (double)up[0], (double)up[1], (double)up[2],
                    (double)panelPose[8], (double)panelPose[9], (double)panelPose[10],
                    (double)(panelDistance / Sdl3_VrSetting("SDW_VR_WORLD_UNITS_PER_METER", 256.0f)),
                    (double)(panelWidth / Sdl3_VrSetting("SDW_VR_WORLD_UNITS_PER_METER", 256.0f)),
                    (double)(panelHeight / Sdl3_VrSetting("SDW_VR_WORLD_UNITS_PER_METER", 256.0f)));
            SDL_Log("SheepDogVR VR UI debug: historicalSourceViewport=(%u,%u) centerSource=(%.3f,%.3f) "
                    "centerVirtual=(256,120) normalized=(0,0)",
                    (unsigned)width, (unsigned)height, (double)width * 0.5, (double)height * 0.5);
            loggedType = uiType;
        }
    }
    for (i = 0; i < sourceVertexCount; i++) {
        const Sdl3Vertex *src = &stereoVertices[vrPausePanelSourceStart + i];
        Sdl3Vr3dVertex *dst = &vrPausePanelVertices[i];
        float normalizedX, normalizedY;
        if (!frameContent && i == 0) {
            sourceMinX = sourceMaxX = src->x;
            sourceMinY = sourceMaxY = src->y;
        } else if (!frameContent && uiDebug) {
            sourceMinX = SDL_min(sourceMinX, src->x);
            sourceMaxX = SDL_max(sourceMaxX, src->x);
            sourceMinY = SDL_min(sourceMinY, src->y);
            sourceMaxY = SDL_max(sourceMaxY, src->y);
        }
        if (frameContent) {
            normalizedX = (src->x - sourceMinX) / (sourceMaxX - sourceMinX) - 0.5f;
            normalizedY = 0.5f - (src->y - sourceMinY) / (sourceMaxY - sourceMinY);
        } else if (!Sdl3_NormalizeHistoricalUi(src->x, src->y, (float)width, (float)height,
                                               &normalizedX, &normalizedY)) {
            return 0;
        }
        const float x = normalizedX * panelWidth;
        const float y = normalizedY * panelHeight;
        dst->x = center[0] + right[0] * x + up[0] * y;
        dst->y = center[1] + right[1] * x + up[1] * y;
        dst->z = center[2] + right[2] * x + up[2] * y;
        dst->diffuse = src->diffuse;
        dst->specular = src->specular;
        dst->u = src->u;
        dst->v = src->v;
    }
    if (uiDebug && stereoVertexCount)
        SDL_Log("SheepDogVR VR UI debug: historicalVertexBounds=(%.3f,%.3f)-(%.3f,%.3f) sourceViewport=(%u,%u)",
                (double)sourceMinX, (double)sourceMinY, (double)sourceMaxX, (double)sourceMaxY,
                (unsigned)width, (unsigned)height);
    if (uiDebug) {
        const float thickness = panelWidth * 0.0125f;
        const float crossHalf = panelWidth * 0.10f;
        const float crossVerticalHalf = panelHeight * 0.16f;
        const u32 debugColor = 0xff00ffffu;
        u32 debugIndex = vrPausePanelDebugVertexStart;
#define SDW_UI_DEBUG_VERTEX(px, py) do { \
            vrPausePanelVertices[debugIndex].x = center[0] + right[0] * (px) + up[0] * (py); \
            vrPausePanelVertices[debugIndex].y = center[1] + right[1] * (px) + up[1] * (py); \
            vrPausePanelVertices[debugIndex].z = center[2] + right[2] * (px) + up[2] * (py); \
            vrPausePanelVertices[debugIndex].diffuse = debugColor; \
            vrPausePanelVertices[debugIndex].specular = 0xffffffffu; \
            vrPausePanelVertices[debugIndex].u = vrPausePanelVertices[debugIndex].v = 0.0f; \
            debugIndex++; \
        } while (0)
#define SDW_UI_DEBUG_QUAD(x0, y0, x1, y1) do { \
            SDW_UI_DEBUG_VERTEX((x0), (y0)); SDW_UI_DEBUG_VERTEX((x1), (y0)); SDW_UI_DEBUG_VERTEX((x1), (y1)); \
            SDW_UI_DEBUG_VERTEX((x0), (y0)); SDW_UI_DEBUG_VERTEX((x1), (y1)); SDW_UI_DEBUG_VERTEX((x0), (y1)); \
        } while (0)
        SDW_UI_DEBUG_QUAD(-panelWidth * 0.5f, -panelHeight * 0.5f,
                          panelWidth * 0.5f, -panelHeight * 0.5f + thickness);
        SDW_UI_DEBUG_QUAD(-panelWidth * 0.5f, panelHeight * 0.5f - thickness,
                          panelWidth * 0.5f, panelHeight * 0.5f);
        SDW_UI_DEBUG_QUAD(-panelWidth * 0.5f, -panelHeight * 0.5f,
                          -panelWidth * 0.5f + thickness, panelHeight * 0.5f);
        SDW_UI_DEBUG_QUAD(panelWidth * 0.5f - thickness, -panelHeight * 0.5f,
                          panelWidth * 0.5f, panelHeight * 0.5f);
        SDW_UI_DEBUG_QUAD(-crossHalf, -thickness * 0.5f, crossHalf, thickness * 0.5f);
        SDW_UI_DEBUG_QUAD(-thickness * 0.5f, -crossVerticalHalf, thickness * 0.5f, crossVerticalHalf);
#undef SDW_UI_DEBUG_QUAD
#undef SDW_UI_DEBUG_VERTEX
    }
    vrPausePanelVertexCount = sourceVertexCount + vrPausePanelDebugVertexCount;
    // Both eyes share the stage pose. Keep the approved prompt geometry unchanged.
    auto stageQuad = [&](float width, float centerY, float aspect, float z=0.f,
                         float u0=0.f, float u1=1.f, u32 color0=0xffffffffu, u32 color1=0xffffffffu) {
        const float distance=panelDistance+z*worldUnits;
        static const int corner[] = {0, 1, 3, 0, 3, 2};
        const float w = width * worldUnits * uiScale;
        const float fraction = speech ? VR_SpeechHeight()/(float)VR_CARD_H : 1.f;
        const float *pose = stage || titlePrompt ? titlePose : panelPose;
        for (int n = 0; n < 6; ++n) {
            const float u = (corner[n]&1)?u1:u0, v = (float)(corner[n] >> 1);
            const float x = (u - 0.5f) * w;
            const float y = (centerY*uiScale + uiY) * worldUnits + (0.5f - v) * w * fraction / aspect;
            auto &dst = vrPausePanelVertices[vrPausePanelVertexCount++];
            dst = {pose[12] - pose[8]*distance + pose[0]*x + pose[4]*y,
                   pose[13] - pose[9]*distance + pose[1]*x + pose[5]*y,
                   pose[14] - pose[10]*distance + pose[2]*x + pose[6]*y,
                   (corner[n]&1)?color1:color0, 0xff000000u, u, v*fraction};
        }
    };
    if (page == VR_CARD_PROMPT) stageQuad(1.70f, -0.16f, 2.f);
    else if (page == VR_CARD_DIALOGUE) stageQuad(1.62f, -0.36f, 2.f);
    else if (page == VR_CARD_FRAME || page == VR_CARD_SIGN) stageQuad(1.65f, -0.07f/uiScale, 512.f/240.f);
    else if (page >= 0) stageQuad(page == 0 ? 1.30f : page >= 100 ? 1.96f : 1.63f, page == 0 ? 0.04f : 0.12f, 2.0f);
    if (flying) {
        // Layered silhouettes retain the PNG cutout. The moving highlight
        // uses the existing modulate stage, without changing any shader.
        const float edge=SDL_clamp((1.38f-flight)*4.f,0.f,1.f);
        for (int k=3;k>0;--k)
            stageQuad(1.16f,.59f-.004f*k*edge,titleAspect,depth+.009f*k*edge,0,1,0xff303030,0xff303030);
        auto shade=[&](float u) {
            float x=(u-((flight-.55f)*2.1f-.22f))/.085f;
            u32 v=190u+(u32)(65.f*SDL_expf(-x*x));
            return 0xff000000u|v*0x010101u;
        };
        for (int k=0;k<40;k++) {
            float a=k/40.f,b=(k+1)/40.f;
            stageQuad(1.16f,.59f,titleAspect,depth,a,b,shade(a),shade(b));
        }
    } else if (logoVertices) stageQuad(page == 0 ? 0.88f : 1.16f, page == 0 ? 0.56f : 0.59f, titleAspect);
    vrPausePanelReady = 1;
    if (uiTrace && (previousUiDrawCount != stereoDrawCount || previousUiVertexCount != sourceVertexCount)) {
        SDL_Log("SheepDogVR VR UI: panel=%s primitives=%u vertices=%u state=%d",
                VR_GetHistoricalUiTypeName(uiType), (unsigned)stereoDrawCount,
                (unsigned)sourceVertexCount, uiState);
        previousUiDrawCount = stereoDrawCount;
        previousUiVertexCount = sourceVertexCount;
    }
    return 1;
}

int Sdl3RenderDevice::UploadVrPausePanel(SDL_GPUCommandBuffer *cmd)
{
    SDL_GPUCopyPass *copy;
    SDL_GPUTransferBufferCreateInfo ti;
    SDL_GPUBufferCreateInfo bi;
    SDL_GPUTransferBufferLocation from;
    SDL_GPUBufferRegion to;
    u32 bytes;
    u8 *mapped;

    if (!vrPausePanelReady || !vrPausePanelVertexCount)
        return 1;
    bytes = vrPausePanelVertexCount * sizeof(*vrPausePanelVertices);
    if (bytes > vrPausePanelTransferSize) {
        if (vrPausePanelTransfer)
            SDL_ReleaseGPUTransferBuffer(gpu, vrPausePanelTransfer);
        vrPausePanelTransferSize = bytes + bytes / 2;
        SDL_zero(ti);
        ti.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
        ti.size = vrPausePanelTransferSize;
        vrPausePanelTransfer = SDL_CreateGPUTransferBuffer(gpu, &ti);
    }
    if (bytes > vrPausePanelVertexBufferSize) {
        if (vrPausePanelVertexBuffer)
            SDL_ReleaseGPUBuffer(gpu, vrPausePanelVertexBuffer);
        vrPausePanelVertexBufferSize = bytes + bytes / 2;
        SDL_zero(bi);
        bi.usage = SDL_GPU_BUFFERUSAGE_VERTEX;
        bi.size = vrPausePanelVertexBufferSize;
        vrPausePanelVertexBuffer = SDL_CreateGPUBuffer(gpu, &bi);
    }
    if (!vrPausePanelTransfer || !vrPausePanelVertexBuffer || !cmd)
        return 0;
    mapped = (u8 *)SDL_MapGPUTransferBuffer(gpu, vrPausePanelTransfer, true);
    if (!mapped)
        return 0;
    SDL_memcpy(mapped, vrPausePanelVertices, bytes);
    SDL_UnmapGPUTransferBuffer(gpu, vrPausePanelTransfer);
    copy = SDL_BeginGPUCopyPass(cmd);
    if (!copy)
        return 0;
    from.transfer_buffer = vrPausePanelTransfer;
    from.offset = 0;
    to.buffer = vrPausePanelVertexBuffer;
    to.offset = 0;
    to.size = bytes;
    SDL_UploadToGPUBuffer(copy, &from, &to, true);
    SDL_EndGPUCopyPass(copy);
    return 1;
}

int Sdl3RenderDevice::DrawVrPausePanel(SDL_GPUCommandBuffer *cmd, const float *view, const float *projection,
                                       SDL_GPUTexture *colorTexture, SDL_GPUTexture *depthTexture)
{
    SDL_GPUColorTargetInfo color;
    SDL_GPUDepthStencilTargetInfo depthTarget;
    SDL_GPURenderPass *pass;
    SDL_GPUBufferBinding binding;
    SDL_GPUViewport viewport;
    SDL_Rect scissor;
    float mvp[16];
    const char *gadgetColorFix = SDL_getenv("SDW_VR_GADGET_COLOR_FIX");
    const bool reading = vrPausePanelCaptureType != VR_UI_NONE &&
                         vrPausePanelCaptureType == VR_GetActiveReadingPanel();
    const bool gauge = vrPausePanelCaptureType == VR_UI_MINE_GAUGE;
    const bool levelInfo = vrPausePanelCaptureType == VR_UI_HUB_LEVEL_INFO;
    const bool battery = vrPausePanelCaptureType == VR_UI_BATTERY_HUD;
    u32 i;

    if (!vrPausePanelReady || !vrPausePanelVertexBuffer || !vrPausePanelPipeline)
        return 1;
    SDL_zero(color);
    color.texture = colorTexture;
    color.load_op = SDL_GPU_LOADOP_LOAD;
    color.store_op = SDL_GPU_STOREOP_STORE;
    SDL_zero(depthTarget);
    depthTarget.texture = depthTexture;
    depthTarget.load_op = depthTexture && vrPausePanelCaptureType != VR_UI_TITLE &&
                          vrPausePanelCaptureType != VR_UI_OPTIONS && !reading && !gauge && !levelInfo && !battery ?
                          SDL_GPU_LOADOP_LOAD : SDL_GPU_LOADOP_DONT_CARE;
    depthTarget.store_op = SDL_GPU_STOREOP_DONT_CARE;
    depthTarget.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE;
    depthTarget.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
    pass = SDL_BeginGPURenderPass(cmd, &color, 1, depthTexture ? &depthTarget : 0);
    if (!pass)
        return 0;
    viewport.x = 0.0f;
    viewport.y = 0.0f;
    viewport.w = (float)flushWidth;
    viewport.h = (float)flushHeight;
    viewport.min_depth = 0.0f;
    viewport.max_depth = 1.0f;
    SDL_SetGPUViewport(pass, &viewport);
    scissor.x = 0;
    scissor.y = 0;
    scissor.w = (int)flushWidth;
    scissor.h = (int)flushHeight;
    SDL_SetGPUScissor(pass, &scissor);
    Sdl3_MatMul(view, projection, mvp);
    SDL_BindGPUGraphicsPipeline(pass,
                                (VR_GetHistoricalUiType() == VR_UI_GADGETS &&
                                 gadgetColorFix && gadgetColorFix[0] == '1' && vrGadgetPanelPipeline) ?
                                vrGadgetPanelPipeline : vrPausePanelPipeline);
    binding.buffer = vrPausePanelVertexBuffer;
    binding.offset = 0;
    SDL_BindGPUVertexBuffers(pass, 0, &binding, 1);
    SDL_PushGPUVertexUniformData(cmd, 0, mvp, sizeof(mvp));
    auto *uiPipeline = vrPolishPipeline ? vrPolishPipeline : vrGadgetPanelPipeline;
    if (titleAlpha > 0.0f) {
        Sdl3PsParams logo = {};
        logo.mode[0] = titleVertexCount>6 ? 255.f/190.f : 1.f;
        logo.mode[3] = -1.0f - titleAlpha;
        SDL_GPUTextureSamplerBinding image = {titleLogo, linearSampler};
        SDL_BindGPUGraphicsPipeline(pass, uiPipeline);
        SDL_BindGPUFragmentSamplers(pass, 0, &image, 1);
        SDL_PushGPUFragmentUniformData(cmd, 0, &logo, sizeof(logo));
        SDL_DrawGPUPrimitives(pass, titleVertexCount, 1, vrPausePanelVertexCount - titleVertexCount, 0);
    }
    if (menuPage >= 0) {
        Sdl3PsParams params = {};
        params.mode[0] = 1.0f;
        params.mode[3] = -1.0f - menuAlpha;
        SDL_GPUTextureSamplerBinding image = {menuTexture, linearSampler};
        SDL_BindGPUGraphicsPipeline(pass, uiPipeline);
        SDL_BindGPUFragmentSamplers(pass, 0, &image, 1);
        SDL_PushGPUFragmentUniformData(cmd, 0, &params, sizeof(params));
        SDL_DrawGPUPrimitives(pass, 6, 1, vrPausePanelVertexCount - titleVertexCount - 6, 0);
    }
    if (menuPage >= 0 && menuPage != VR_CARD_FRAME) {
        // The entire page has been typeset on the quad.
    } else if (vrPausePanelStaticContent) {
        SDL_GPUTextureSamplerBinding sampler;
        Sdl3PsParams params;
        SDL_zero(params);
        sampler.texture = white.gpu;
        sampler.sampler = pointSampler;
        SDL_BindGPUFragmentSamplers(pass, 0, &sampler, 1);
        SDL_PushGPUFragmentUniformData(cmd, 0, &params, sizeof(params));
        SDL_DrawGPUPrimitives(pass, vrPausePanelVertexCount, 1, 0, 0);
    } else {
        for (i = 0; i < stereoDrawCount; i++) {
            const Sdl3Draw *draw = &stereoDraws[i];
            SDL_GPUTextureSamplerBinding sampler;
            if (draw->vr3d || !draw->vertexCount ||
                (vrPausePanelCaptureType != VR_UI_NONE && draw->historicalPanel != vrPausePanelCaptureType) ||
                draw->firstVertex < vrPausePanelSourceStart)
                continue;
            // The first flushed primitive is the reading scope's flat card.
            // Keep the original art, slot icons, choices and prompt glyphs.
            if (menuPage == VR_CARD_FRAME && draw->firstVertex == vrPausePanelSourceStart &&
                draw->vertexCount == 6) continue;
            const u32 first = draw->firstVertex - vrPausePanelSourceStart;
            const u32 count = vrPausePanelVertexCount - vrPausePanelDebugVertexCount - titleVertexCount;
            if (first > count || draw->vertexCount > count - first)
                continue;
            if (reading || gauge || levelInfo || battery) {
                SDL_GPUGraphicsPipeline *pipeline = vrReadingOpaquePipeline;
                if (draw->pipelineKey & PK_BLEND) {
                    const u32 src = (draw->pipelineKey >> PK_SRC_SHIFT) & 15u;
                    const u32 dst = (draw->pipelineKey >> PK_DST_SHIFT) & 15u;
                    pipeline = dst == D3D_BLEND_ONE ? vrDefuseAddPipeline :
                               src == D3D_BLEND_SRCALPHA ? vrPausePanelPipeline : vrGadgetPanelPipeline;
                }
                SDL_BindGPUGraphicsPipeline(pass, pipeline);
            } else if (vrPausePanelCaptureType == VR_UI_DEFUSE) {
                const bool additive = (draw->pipelineKey & PK_BLEND) &&
                                      ((draw->pipelineKey >> PK_DST_SHIFT) & 15u) == D3D_BLEND_ONE;
                SDL_BindGPUGraphicsPipeline(pass, additive ? vrDefuseAddPipeline : vrGadgetPanelPipeline);
            } else if (vrPausePanelCaptureType == VR_UI_TITLE || vrPausePanelCaptureType == VR_UI_OPTIONS) {
                // The card is opaque diffuse geometry. Its historical glyph atlas uses inverted alpha.
                SDL_BindGPUGraphicsPipeline(pass, draw->ps.mode[0] > 0.5f ? vrGadgetPanelPipeline : vrPausePanelPipeline);
            }
            sampler.texture = draw->texture->gpu;
            sampler.sampler = (draw->linear && g_textureFilterMode != 0) ? linearSampler : pointSampler;
            SDL_BindGPUFragmentSamplers(pass, 0, &sampler, 1);
            if (titlePrompt) {
                if (promptAlpha<=0.f) continue;
                SDL_BindGPUGraphicsPipeline(pass, uiPipeline);
                Sdl3PsParams glyph = draw->ps;
                glyph.mode[1] = 0.0f;
                glyph.mode[3] = -1.0f - promptAlpha;
                SDL_PushGPUFragmentUniformData(cmd, 0, &glyph, sizeof(glyph));
            } else {
                SDL_PushGPUFragmentUniformData(cmd, 0, &draw->ps, sizeof(draw->ps));
            }
            SDL_DrawGPUPrimitives(pass, draw->vertexCount, 1, first, 0);
        }
    }
    if (vrPausePanelDebugVertexCount && white.gpu) {
        SDL_GPUTextureSamplerBinding sampler;
        Sdl3PsParams debugParams;
        SDL_zero(debugParams);
        sampler.texture = white.gpu;
        sampler.sampler = pointSampler;
        SDL_BindGPUFragmentSamplers(pass, 0, &sampler, 1);
        SDL_PushGPUFragmentUniformData(cmd, 0, &debugParams, sizeof(debugParams));
        SDL_DrawGPUPrimitives(pass, vrPausePanelDebugVertexCount, 1, vrPausePanelDebugVertexStart, 0);
    }
    SDL_EndGPURenderPass(pass);
    return 1;
}

int Sdl3RenderDevice::EnsureVrCinematicTargets()
{
    int wantedWidth = (int)Sdl3_VrSetting("SDW_VR_CINEMATIC_WIDTH", 1024.0f);
    int wantedHeight = (int)Sdl3_VrSetting("SDW_VR_CINEMATIC_HEIGHT", 768.0f);
    SDL_GPUTextureCreateInfo tex;
    if (wantedWidth < 256) wantedWidth = 256;
    if (wantedWidth > 2048) wantedWidth = 2048;
    /* The historical television is deliberately 4:3.  A caller may request
     * another height for diagnostics, but the default and documented path
     * remain an exact 4:3 render target. */
    if (wantedHeight < 192) wantedHeight = 192;
    if (wantedHeight > 1536) wantedHeight = 1536;
    if (vrCinematicTexture && vrCinematicWidth == (u32)wantedWidth &&
        vrCinematicHeight == (u32)wantedHeight)
        return 1;
    if (gpu)
        SDL_WaitForGPUIdle(gpu);
    if (vrCinematicTexture) SDL_ReleaseGPUTexture(gpu, vrCinematicTexture);
    if (vrCinematicDepth) SDL_ReleaseGPUTexture(gpu, vrCinematicDepth);
    vrCinematicTexture = vrCinematicDepth = 0;
    SDL_zero(tex);
    tex.type = SDL_GPU_TEXTURETYPE_2D;
    tex.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    tex.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
    tex.width = (u32)wantedWidth;
    tex.height = (u32)wantedHeight;
    tex.layer_count_or_depth = 1;
    tex.num_levels = 1;
    vrCinematicTexture = SDL_CreateGPUTexture(gpu, &tex);
    if (!vrCinematicTexture)
        return 0;
    tex.format = depthFormat;
    tex.usage = SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET;
    vrCinematicDepth = SDL_CreateGPUTexture(gpu, &tex);
    if (!vrCinematicDepth) {
        SDL_ReleaseGPUTexture(gpu, vrCinematicTexture);
        vrCinematicTexture = 0;
        return 0;
    }
    vrCinematicWidth = (u32)wantedWidth;
    vrCinematicHeight = (u32)wantedHeight;
    SDL_Log("SheepDogVR cinematic: independent %ux%u RGBA8/depth targets ready",
            (unsigned)vrCinematicWidth, (unsigned)vrCinematicHeight);
    return 1;
}

int Sdl3RenderDevice::BuildVrCinematicView(float *view)
{
    float historicalView[16], historicalPosition[3];
    if (!view)
        return 0;
    Camera_GetCinematicPose(historicalView, historicalPosition, 0);
    BuildVrViewFromHistoricalCamera(historicalView, historicalPosition, view);
    return 1;
}

void Sdl3RenderDevice::BuildVrViewFromHistoricalCamera(const float *historicalView,
                                                      const float *historicalPosition, float *view)
{
    float rotation[16], position[3];
    const float signs[3] = {1.0f, -1.0f, -1.0f};
    const float units = Sdl3_VrSetting("SDW_VR_WORLD_UNITS_PER_METER", 256.0f);
    position[0] = historicalPosition[0] - nativeWorldOrigin[0];
    position[1] = -(historicalPosition[1] - nativeWorldOrigin[1]);
    position[2] = -(historicalPosition[2] - nativeWorldOrigin[2]);
    const float distance = Sdl3_VrSetting("SDW_VR_NATIVE_WORLD_DISTANCE", 0.0f) * units;
    position[2] -= distance;
    SDL_zeroa(rotation);
    for (int row = 0; row < 3; row++)
        for (int col = 0; col < 3; col++)
            rotation[row * 4 + col] = signs[row] * historicalView[row * 4 + col] * signs[col];
    rotation[15] = 1.0f;
    Sdl3_ViewAtPosition(rotation, position, view);
}

int Sdl3RenderDevice::PrepareVrCinematicPanel(const float *anchor, bool map)
{
    const float units = Sdl3_VrSetting("SDW_VR_WORLD_UNITS_PER_METER", 256.0f);
    const float distance = (map ? 1.75f : Options_Polish() ? Options_Extra(VX_TV_DISTANCE)/100.f : Sdl3_VrSetting("SDW_VR_CRT_DISTANCE", 1.8f)) * units;
    const float outerWidth = (map ? 2.2f : Options_Polish() ? 1.25f*Options_Extra(VX_TV_SCALE)/100.f : Sdl3_VrSetting("SDW_VR_CRT_WIDTH", 1.25f)) * units;
    const float outerHeight = outerWidth * 0.75f;
    const float screenWidth = outerWidth * 0.88f;
    const float screenHeight = screenWidth * 0.75f;
    const float offsetY = (!map && Options_Polish() ? Options_Extra(VX_TV_Y)/100.f :
                           Sdl3_VrSetting("SDW_VR_CRT_VERTICAL_OFFSET", 0.0f)) * units;
    const char *testPattern = SDL_getenv("SDW_VR_CRT_TEST_PATTERN");
    const int staticTest = SDL_getenv("SDW_VR_CRT_STATIC_TEST") && SDL_getenv("SDW_VR_CRT_STATIC_TEST")[0] == '1';
    const int testPatternEnabled = (testPattern && testPattern[0] == '1') || staticTest;
    float center[3], right[3], up[3], back[3];
    u32 count = 0;
    if (!anchor || !vrPausePanelPipeline)
        return 0;
    for (int i = 0; i < 3; i++) {
        right[i] = anchor[i];
        up[i] = anchor[4 + i];
        back[i] = anchor[8 + i];
        center[i] = anchor[12 + i] - back[i] * distance + up[i] * offsetY;
    }
    auto addQuad = [&](float x0, float y0, float x1, float y1, u32 color, float u0, float v0,
                       float u1, float v1) {
        if (count + 6 > (u32)(sizeof(vrCinematicVertices) / sizeof(vrCinematicVertices[0])))
            return;
        const float local[6][2] = {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y0}, {x1, y1}, {x0, y1}};
        const float uv[6][2] = {{u0, v0}, {u1, v0}, {u1, v1}, {u0, v0}, {u1, v1}, {u0, v1}};
        for (int n = 0; n < 6; n++) {
            Sdl3Vr3dVertex &vertex = vrCinematicVertices[count++];
            vertex.x = center[0] + right[0] * local[n][0] + up[0] * local[n][1] + back[0] * 0.01f * units;
            vertex.y = center[1] + right[1] * local[n][0] + up[1] * local[n][1] + back[1] * 0.01f * units;
            vertex.z = center[2] + right[2] * local[n][0] + up[2] * local[n][1] + back[2] * 0.01f * units;
            vertex.diffuse = color;
            vertex.specular = 0xffffffffu;
            vertex.u = uv[n][0];
            vertex.v = uv[n][1];
        }
    };
    /* Four opaque bezel bars are deliberately generated in engine space.  The
     * inner quad is the only surface sampling the secondary cinematic image. */
    const u32 bezel = 0xff303c58u;
    const u32 scanline = 0x30000000u;
    addQuad(-outerWidth * 0.5f, -outerHeight * 0.5f, outerWidth * 0.5f, -screenHeight * 0.5f, bezel, 0, 0, 0, 0);
    addQuad(-outerWidth * 0.5f, screenHeight * 0.5f, outerWidth * 0.5f, outerHeight * 0.5f, bezel, 0, 0, 0, 0);
    addQuad(-outerWidth * 0.5f, -screenHeight * 0.5f, -screenWidth * 0.5f, screenHeight * 0.5f, bezel, 0, 0, 0, 0);
    addQuad(screenWidth * 0.5f, -screenHeight * 0.5f, outerWidth * 0.5f, screenHeight * 0.5f, bezel, 0, 0, 0, 0);
    const u32 contentStart = count;
    // The map's first texture row belongs at the top (+up) of the panel.
    const char *orientation = map ? SDL_getenv("SDW_VR_MAP_MENU_ORIENTATION_FIX") : nullptr;
    const bool flipMapV = orientation && !SDL_strcmp(orientation, "1");
    addQuad(-screenWidth * 0.5f, -screenHeight * 0.5f, screenWidth * 0.5f, screenHeight * 0.5f,
            0xffffffffu, 0, flipMapV ? 1 : 0, 1, flipMapV ? 0 : 1);
    if (testPatternEnabled) {
        static const u32 patternColors[6] = {
            0xffff3030u, 0xff30ff30u, 0xff3030ffu,
            0xffff3030u, 0xff3030ffu, 0xffffffffu
        };
        for (u32 n = 0; n < 6; n++)
            vrCinematicVertices[contentStart + n].diffuse = patternColors[n];
    }
    const char *scanlines = SDL_getenv("SDW_VR_CRT_SCANLINES");
    if (!map && (Options_Polish() ? Options_Extra(VX_LINES) : !scanlines || scanlines[0] != '0')) {
        for (int line = 1; line < 10; line += 2) {
            const float y = -screenHeight * 0.5f + screenHeight * (float)line / 10.0f;
            addQuad(-screenWidth * 0.5f, y, screenWidth * 0.5f, y + screenHeight * 0.008f,
                    scanline, 0, 0, 0, 0);
        }
    }
    (void)contentStart;
    vrCinematicVertexCount = count;
    return count != 0;
}

int Sdl3RenderDevice::UploadVrCinematicPanel(SDL_GPUCommandBuffer *cmd)
{
    SDL_GPUCopyPass *copy;
    SDL_GPUTransferBufferCreateInfo ti;
    SDL_GPUBufferCreateInfo bi;
    SDL_GPUTransferBufferLocation from;
    SDL_GPUBufferRegion to;
    const u32 bytes = vrCinematicVertexCount * sizeof(*vrCinematicVertices);
    u8 *mapped;
    if (!cmd || !bytes)
        return 0;
    if (SDL_getenv("SDW_VR_CINEMATIC_TRACE") && SDL_getenv("SDW_VR_CINEMATIC_TRACE")[0] == '1')
        SDL_Log("SheepDogVR cinematic stage=panel-upload-begin vertices=%u bytes=%u",
                (unsigned)vrCinematicVertexCount, (unsigned)bytes);
    if (bytes > vrCinematicTransferSize) {
        if (vrCinematicTransfer) SDL_ReleaseGPUTransferBuffer(gpu, vrCinematicTransfer);
        SDL_zero(ti); ti.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD; ti.size = bytes + bytes / 2;
        vrCinematicTransfer = SDL_CreateGPUTransferBuffer(gpu, &ti);
        vrCinematicTransferSize = bytes + bytes / 2;
    }
    if (bytes > vrCinematicVertexBufferSize) {
        if (vrCinematicVertexBuffer) SDL_ReleaseGPUBuffer(gpu, vrCinematicVertexBuffer);
        SDL_zero(bi); bi.usage = SDL_GPU_BUFFERUSAGE_VERTEX; bi.size = bytes + bytes / 2;
        vrCinematicVertexBuffer = SDL_CreateGPUBuffer(gpu, &bi);
        vrCinematicVertexBufferSize = bytes + bytes / 2;
    }
    if (!vrCinematicTransfer || !vrCinematicVertexBuffer)
        return 0;
    mapped = (u8 *)SDL_MapGPUTransferBuffer(gpu, vrCinematicTransfer, true);
    if (!mapped)
        return 0;
    SDL_memcpy(mapped, vrCinematicVertices, bytes);
    SDL_UnmapGPUTransferBuffer(gpu, vrCinematicTransfer);
    copy = SDL_BeginGPUCopyPass(cmd);
    if (!copy)
        return 0;
    from.transfer_buffer = vrCinematicTransfer; from.offset = 0;
    to.buffer = vrCinematicVertexBuffer; to.offset = 0; to.size = bytes;
    SDL_UploadToGPUBuffer(copy, &from, &to, true);
    SDL_EndGPUCopyPass(copy);
    if (SDL_getenv("SDW_VR_CINEMATIC_TRACE") && SDL_getenv("SDW_VR_CINEMATIC_TRACE")[0] == '1')
        SDL_Log("SheepDogVR cinematic stage=panel-upload-end");
    return 1;
}

int Sdl3RenderDevice::QueueVrCinematicCapture(SDL_GPUCommandBuffer *cmd)
{
    const char *enabled = SDL_getenv("SDW_VR_CINEMATIC_CAPTURE");
    SDL_GPUTransferBufferCreateInfo info;
    SDL_GPUCopyPass *copy;
    SDL_GPUTextureRegion source;
    SDL_GPUTextureTransferInfo destination;
    u32 bytes;
    if (vrCinematicCaptureQueued || vrCinematicCaptureDone || !enabled || enabled[0] != '1' || !cmd || !vrCinematicTexture)
        return 1;
    if (SDL_getenv("SDW_VR_CINEMATIC_TRACE") && SDL_getenv("SDW_VR_CINEMATIC_TRACE")[0] == '1')
        SDL_Log("SheepDogVR cinematic stage=capture-queue-begin");
    bytes = vrCinematicWidth * vrCinematicHeight * 4;
    if (!vrCinematicReadback || vrCinematicReadbackSize < bytes) {
        if (vrCinematicReadback)
            SDL_ReleaseGPUTransferBuffer(gpu, vrCinematicReadback);
        SDL_zero(info);
        info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
        info.size = bytes;
        vrCinematicReadback = SDL_CreateGPUTransferBuffer(gpu, &info);
        vrCinematicReadbackSize = vrCinematicReadback ? bytes : 0;
    }
    if (!vrCinematicReadback)
        return 0;
    copy = SDL_BeginGPUCopyPass(cmd);
    if (!copy)
        return 0;
    SDL_zero(source);
    source.texture = vrCinematicTexture;
    source.w = vrCinematicWidth;
    source.h = vrCinematicHeight;
    source.d = 1;
    SDL_zero(destination);
    destination.transfer_buffer = vrCinematicReadback;
    destination.pixels_per_row = vrCinematicWidth;
    destination.rows_per_layer = vrCinematicHeight;
    SDL_DownloadFromGPUTexture(copy, &source, &destination);
    SDL_EndGPUCopyPass(copy);
    vrCinematicCaptureQueued = 1;
    if (SDL_getenv("SDW_VR_CINEMATIC_TRACE") && SDL_getenv("SDW_VR_CINEMATIC_TRACE")[0] == '1')
        SDL_Log("SheepDogVR cinematic stage=capture-queue-end");
    return 1;
}

int Sdl3RenderDevice::QueueVrCinematicPassCapture(SDL_GPUCommandBuffer *cmd)
{
    const char *enabled = SDL_getenv("SDW_VR_CINEMATIC_CAPTURE_PASSES");
    SDL_GPUTransferBufferCreateInfo info;
    SDL_GPUCopyPass *copy;
    SDL_GPUTextureRegion source;
    SDL_GPUTextureTransferInfo destination;
    Sdl3CinematicPassCapture *capture;
    const u32 bytes = vrCinematicWidth * vrCinematicHeight * 4;
    if (!enabled || enabled[0] != '1' || !cmd || !vrCinematicTexture)
        return 1;
    if (vrCinematicPassCaptureCount >= (u32)(sizeof(vrCinematicPassCaptures) / sizeof(vrCinematicPassCaptures[0]))) {
        SDL_Log("SheepDogVR cinematic capture: intermediate pass limit reached (%u)",
                (unsigned)vrCinematicPassCaptureCount);
        return 0;
    }
    capture = &vrCinematicPassCaptures[vrCinematicPassCaptureCount];
    SDL_zero(info);
    info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
    info.size = bytes;
    capture->readback = SDL_CreateGPUTransferBuffer(gpu, &info);
    capture->size = capture->readback ? bytes : 0;
    capture->serial = vrCinematicHistoricalFrameSerial;
    if (!capture->readback)
        return 0;
    copy = SDL_BeginGPUCopyPass(cmd);
    if (!copy) {
        SDL_ReleaseGPUTransferBuffer(gpu, capture->readback);
        capture->readback = 0;
        capture->size = 0;
        return 0;
    }
    SDL_zero(source);
    source.texture = vrCinematicTexture;
    source.w = vrCinematicWidth;
    source.h = vrCinematicHeight;
    source.d = 1;
    SDL_zero(destination);
    destination.transfer_buffer = capture->readback;
    destination.pixels_per_row = vrCinematicWidth;
    destination.rows_per_layer = vrCinematicHeight;
    SDL_DownloadFromGPUTexture(copy, &source, &destination);
    SDL_EndGPUCopyPass(copy);
    vrCinematicPassCaptureCount++;
    if (SDL_getenv("SDW_VR_CINEMATIC_TRACE") && SDL_getenv("SDW_VR_CINEMATIC_TRACE")[0] == '1')
        SDL_Log("SheepDogVR cinematic stage=pass-capture-queued serial=%" SDL_PRIu64
                " captureIndex=%u", capture->serial, (unsigned)(vrCinematicPassCaptureCount - 1));
    return 1;
}

void Sdl3RenderDevice::DiscardVrCinematicPassCaptures()
{
    for (u32 captureIndex = 0; captureIndex < vrCinematicPassCaptureCount; captureIndex++) {
        if (vrCinematicPassCaptures[captureIndex].readback)
            SDL_ReleaseGPUTransferBuffer(gpu, vrCinematicPassCaptures[captureIndex].readback);
        vrCinematicPassCaptures[captureIndex].readback = 0;
        vrCinematicPassCaptures[captureIndex].size = 0;
        vrCinematicPassCaptures[captureIndex].serial = 0;
    }
    vrCinematicPassCaptureCount = 0;
}

void Sdl3RenderDevice::FinalizeVrCinematicPassCaptures()
{
    const char *dir = SDL_getenv("SDW_DIAGNOSTIC_DIR");
    if (!vrCinematicPassCaptureCount)
        return;
    if (!dir || !dir[0])
        dir = ".";
    SDL_CreateDirectory(dir);
    if (SDL_getenv("SDW_VR_CINEMATIC_TRACE") && SDL_getenv("SDW_VR_CINEMATIC_TRACE")[0] == '1')
        SDL_Log("SheepDogVR cinematic stage=pass-capture-finalize-begin count=%u wait-gpu-idle=1",
                (unsigned)vrCinematicPassCaptureCount);
    SDL_WaitForGPUIdle(gpu);
    for (u32 captureIndex = 0; captureIndex < vrCinematicPassCaptureCount; captureIndex++) {
        Sdl3CinematicPassCapture *capture = &vrCinematicPassCaptures[captureIndex];
        char path[1024];
        SDL_IOStream *file;
        u8 *mapped;
        if (!capture->readback)
            continue;
        mapped = (u8 *)SDL_MapGPUTransferBuffer(gpu, capture->readback, false);
        if (!mapped) {
            SDL_Log("SheepDogVR cinematic capture: intermediate mapping failed for serial=%" SDL_PRIu64 ": %s",
                    capture->serial, SDL_GetError());
            SDL_ReleaseGPUTransferBuffer(gpu, capture->readback);
            capture->readback = 0;
            continue;
        }
        SDL_snprintf(path, sizeof(path), "%s/SheepDogVR-cinematic-pass-%04" SDL_PRIu64 "-%04u.ppm",
                     dir, capture->serial, (unsigned)captureIndex);
        file = SDL_IOFromFile(path, "wb");
        if (file) {
            SDL_IOprintf(file, "P6\n%u %u\n255\n", (unsigned)vrCinematicWidth, (unsigned)vrCinematicHeight);
            for (u32 y = 0; y < vrCinematicHeight; y++) {
                u8 *row = mapped + y * vrCinematicWidth * 4;
                for (u32 x = 0; x < vrCinematicWidth; x++)
                    SDL_WriteIO(file, row + x * 4, 3);
            }
            SDL_CloseIO(file);
            SDL_Log("SheepDogVR cinematic capture: %s", path);
        } else {
            SDL_Log("SheepDogVR cinematic capture: intermediate file open failed: %s", SDL_GetError());
        }
        SDL_UnmapGPUTransferBuffer(gpu, capture->readback);
        SDL_ReleaseGPUTransferBuffer(gpu, capture->readback);
        capture->readback = 0;
    }
    vrCinematicPassCaptureCount = 0;
    if (SDL_getenv("SDW_VR_CINEMATIC_TRACE") && SDL_getenv("SDW_VR_CINEMATIC_TRACE")[0] == '1')
        SDL_Log("SheepDogVR cinematic stage=pass-capture-finalize-end");
}

void Sdl3RenderDevice::FinalizeVrCinematicCapture()
{
    const char *dir;
    char path[1024];
    SDL_IOStream *file;
    u8 *mapped;
    u32 y;
    if (!vrCinematicCaptureQueued || !vrCinematicReadback)
        return;
    if (SDL_getenv("SDW_VR_CINEMATIC_TRACE") && SDL_getenv("SDW_VR_CINEMATIC_TRACE")[0] == '1')
        SDL_Log("SheepDogVR cinematic stage=capture-finalize-begin wait-gpu-idle=1");
    SDL_WaitForGPUIdle(gpu);
    mapped = (u8 *)SDL_MapGPUTransferBuffer(gpu, vrCinematicReadback, false);
    if (!mapped) {
        SDL_Log("SheepDogVR cinematic capture: readback mapping failed: %s", SDL_GetError());
        vrCinematicCaptureQueued = 0;
        return;
    }
    dir = SDL_getenv("SDW_DIAGNOSTIC_DIR");
    if (!dir || !dir[0])
        dir = ".";
    SDL_CreateDirectory(dir);
    SDL_snprintf(path, sizeof(path), "%s/SheepDogVR-cinematic-%ux%u-%llu.ppm",
                 dir, (unsigned)vrCinematicWidth, (unsigned)vrCinematicHeight,
                 (unsigned long long)SDL_GetTicks());
    file = SDL_IOFromFile(path, "wb");
    if (file) {
        SDL_IOprintf(file, "P6\n%u %u\n255\n", (unsigned)vrCinematicWidth, (unsigned)vrCinematicHeight);
        for (y = 0; y < vrCinematicHeight; y++) {
            u8 *row = mapped + y * vrCinematicWidth * 4;
            for (u32 x = 0; x < vrCinematicWidth; x++)
                SDL_WriteIO(file, row + x * 4, 3);
        }
        SDL_CloseIO(file);
        vrCinematicCaptureDone = 1;
        SDL_Log("SheepDogVR cinematic capture: %s", path);
    } else {
        SDL_Log("SheepDogVR cinematic capture: file open failed: %s", path);
    }
    SDL_UnmapGPUTransferBuffer(gpu, vrCinematicReadback);
    vrCinematicCaptureQueued = 0;
    if (SDL_getenv("SDW_VR_CINEMATIC_TRACE") && SDL_getenv("SDW_VR_CINEMATIC_TRACE")[0] == '1')
        SDL_Log("SheepDogVR cinematic stage=capture-finalize-end");
}

int Sdl3RenderDevice::DrawVrCinematicPanel(SDL_GPUCommandBuffer *cmd, const float *view, const float *projection,
                                           SDL_GPUTexture *colorTexture, SDL_GPUTexture *depthTexture)
{
    SDL_GPUColorTargetInfo color;
    SDL_GPUDepthStencilTargetInfo depthTarget;
    SDL_GPURenderPass *pass;
    SDL_GPUViewport viewport;
    SDL_GPUBufferBinding binding;
    SDL_GPUTextureSamplerBinding sampler;
    Sdl3PsParams params;
    float mvp[16];
    const char *testPattern = SDL_getenv("SDW_VR_CRT_TEST_PATTERN");
    const int staticTest = SDL_getenv("SDW_VR_CRT_STATIC_TEST") && SDL_getenv("SDW_VR_CRT_STATIC_TEST")[0] == '1';
    const int testPatternEnabled = (testPattern && testPattern[0] == '1') || staticTest;
    if (!cmd || !view || !projection || !colorTexture || !vrCinematicVertexBuffer || !vrPausePanelPipeline)
        return 0;
    if (SDL_getenv("SDW_VR_CINEMATIC_TRACE") && SDL_getenv("SDW_VR_CINEMATIC_TRACE")[0] == '1')
        SDL_Log("SheepDogVR cinematic stage=crt-panel-begin target=%ux%u",
                (unsigned)flushWidth, (unsigned)flushHeight);
    SDL_zero(color); color.texture = colorTexture; color.load_op = SDL_GPU_LOADOP_LOAD; color.store_op = SDL_GPU_STOREOP_STORE;
    SDL_zero(depthTarget); depthTarget.texture = depthTexture;
    depthTarget.load_op = depthTexture ? SDL_GPU_LOADOP_LOAD : SDL_GPU_LOADOP_DONT_CARE;
    depthTarget.store_op = SDL_GPU_STOREOP_DONT_CARE;
    depthTarget.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE;
    depthTarget.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
    pass = SDL_BeginGPURenderPass(cmd, &color, 1, depthTexture ? &depthTarget : 0);
    if (!pass) {
        SDL_Log("SheepDogVR cinematic stage=crt-panel-begin-failed error=%s", SDL_GetError());
        return 0;
    }
    viewport.x = viewport.y = 0.0f; viewport.w = (float)flushWidth; viewport.h = (float)flushHeight;
    viewport.min_depth = 0.0f; viewport.max_depth = 1.0f;
    SDL_SetGPUViewport(pass, &viewport);
    Sdl3_MatMul(view, projection, mvp);
    SDL_BindGPUGraphicsPipeline(pass, vrPausePanelPipeline);
    binding.buffer = vrCinematicVertexBuffer; binding.offset = 0;
    SDL_BindGPUVertexBuffers(pass, 0, &binding, 1);
    SDL_PushGPUVertexUniformData(cmd, 0, mvp, sizeof(mvp));
    SDL_zero(params);
    sampler.texture = white.gpu; sampler.sampler = pointSampler;
    SDL_BindGPUFragmentSamplers(pass, 0, &sampler, 1);
    SDL_PushGPUFragmentUniformData(cmd, 0, &params, sizeof(params));
    SDL_DrawGPUPrimitives(pass, 24, 1, 0, 0);
    params.mode[0] = testPatternEnabled ? 0.0f : 1.0f;
    sampler.texture = testPatternEnabled ? white.gpu : vrCinematicTexture;
    sampler.sampler = linearSampler;
    SDL_BindGPUFragmentSamplers(pass, 0, &sampler, 1);
    SDL_PushGPUFragmentUniformData(cmd, 0, &params, sizeof(params));
    SDL_DrawGPUPrimitives(pass, 6, 1, 24, 0);
    if (vrCinematicVertexCount > 30) {
        params.mode[0] = 0.0f;
        sampler.texture = white.gpu; sampler.sampler = pointSampler;
        SDL_BindGPUFragmentSamplers(pass, 0, &sampler, 1);
        SDL_PushGPUFragmentUniformData(cmd, 0, &params, sizeof(params));
        SDL_DrawGPUPrimitives(pass, vrCinematicVertexCount - 30, 1, 30, 0);
    }
    SDL_EndGPURenderPass(pass);
    if (SDL_getenv("SDW_VR_CINEMATIC_TRACE") && SDL_getenv("SDW_VR_CINEMATIC_TRACE")[0] == '1')
        SDL_Log("SheepDogVR cinematic stage=crt-panel-end test-pattern=%d static-test=%d",
                testPatternEnabled, staticTest);
    return 1;
}

void Sdl3RenderDevice::DrawVr3d(SDL_GPUCommandBuffer *cmd, SDL_GPURenderPass *pass, const Sdl3Draw *draw)
{
    SDL_GPUBufferBinding binding;
    float worldView[16], mvp[16];
    const Sdl3SourceVertex *source;
    SDL_GPUTextureSamplerBinding sampler;
    SDL_GPUGraphicsPipeline *pipeline;
    if (!singleWorld.vr3dPipeline || !vr3dVertexBuffer || !flushView || !flushProjection || draw->vr3d == 0)
        return;
    source = sourceVertices + draw->firstVertex;
    Sdl3_MatMul(source->world, flushView, worldView);
    Sdl3_MatMul(worldView, flushProjection, mvp);
    // Keep the two effect-specific overrides ahead of the historical state fallback.
    pipeline = singleWorld.vr3dPipeline;
    if (draw->texture && draw->texture->caveLightTextureFix)
        pipeline = draw->texture->caveLightAdditive ? singleWorld.vr3dAddPipeline : singleWorld.vr3dAlphaPipeline;
    else if (draw->texture && draw->texture->smokeTextureFix)
        pipeline = singleWorld.vr3dAddPipeline;
    else if ((draw->pipelineKey & (PK_BLEND | PK_ZTEST | PK_ZWRITE | PK_SUBTRACT | PK_LINES)) ==
             (PK_BLEND | PK_ZTEST) && !VR_IsCinematicRenderActive()) {
        const unsigned modes = VR_CampaignBlendModes();
        const unsigned src = (draw->pipelineKey >> PK_SRC_SHIFT) & 15u;
        const unsigned dst = (draw->pipelineKey >> PK_DST_SHIFT) & 15u;
        if (src == D3D_BLEND_INVSRCALPHA && dst == D3D_BLEND_SRCALPHA && (modes & RSF_BLEND_ALPHA))
            pipeline = singleWorld.vr3dAlphaPipeline;
        if (src == D3D_BLEND_INVSRCALPHA && dst == D3D_BLEND_ONE && (modes & RSF_BLEND_ADD))
            pipeline = singleWorld.vr3dAddPipeline;
    }
    SDL_BindGPUGraphicsPipeline(pass, pipeline ? pipeline : singleWorld.vr3dPipeline);
    binding.buffer = vr3dVertexBuffer;
    binding.offset = 0;
    SDL_BindGPUVertexBuffers(pass, 0, &binding, 1);
    SDL_PushGPUVertexUniformData(cmd, 0, mvp, sizeof(mvp));
    sampler.texture = draw->texture->gpu;
    sampler.sampler = (draw->linear && g_textureFilterMode != 0) ? linearSampler : pointSampler;
    SDL_BindGPUFragmentSamplers(pass, 0, &sampler, 1);
    SDL_PushGPUFragmentUniformData(cmd, 0, &draw->ps, sizeof(draw->ps));
    SDL_DrawGPUPrimitives(pass, draw->vertexCount, 1, draw->firstVertex, 0);
    vrFrame3dDraws++;
    vrFrame3dVertices += draw->vertexCount;
    if (SDL_getenv("SDW_VR_TRACE_PIPELINE") && SDL_getenv("SDW_VR_TRACE_PIPELINE")[0] == '1' && vrTraceDraws < 2) {
        SDL_Log("SheepD3D VR: XYZ draw first=%u vertices=%u source=(%.3f,%.3f,%.3f) MVP=[%.3f %.3f %.3f %.3f | %.3f %.3f %.3f %.3f | %.3f %.3f %.3f %.3f | %.3f %.3f %.3f %.3f]",
                (unsigned)draw->firstVertex, (unsigned)draw->vertexCount,
                (double)source->x, (double)source->y, (double)source->z,
                (double)mvp[0], (double)mvp[1], (double)mvp[2], (double)mvp[3],
                (double)mvp[4], (double)mvp[5], (double)mvp[6], (double)mvp[7],
                (double)mvp[8], (double)mvp[9], (double)mvp[10], (double)mvp[11],
                (double)mvp[12], (double)mvp[13], (double)mvp[14], (double)mvp[15]);
        vrTraceDraws++;
    }
}

void Sdl3RenderDevice::DrawReferenceCube(SDL_GPUCommandBuffer *cmd, SDL_GPURenderPass *pass)
{
    SDL_GPUBufferBinding vb = {referenceCubeVertexBuffer, 0};
    SDL_GPUBufferBinding ib = {referenceCubeIndexBuffer, 0};
    if (!referenceCubeEnabled || !referenceCubePipeline || !referenceCubeVertexBuffer || !referenceCubeIndexBuffer)
        return;
    SDL_BindGPUGraphicsPipeline(pass, referenceCubePipeline);
    SDL_BindGPUVertexBuffers(pass, 0, &vb, 1);
    SDL_BindGPUIndexBuffer(pass, &ib, SDL_GPU_INDEXELEMENTSIZE_16BIT);
    SDL_PushGPUVertexUniformData(cmd, 0, referenceCubeMvp, sizeof(referenceCubeMvp));
    SDL_DrawGPUIndexedPrimitives(pass, 36, 1, 0, 0, 0);
}

int Sdl3RenderDevice::ResetNativeWorld()
{
    if (gpu && !SDL_WaitForGPUIdle(gpu)) {
        SDL_Log("SheepDogVR VR: GPU quiescence failed before native resource destruction: %s",
                SDL_GetError());
        vrGpuFaulted = 1;
        return 0;
    }
    if (nativeWorldVertexBuffer) { SDL_ReleaseGPUBuffer(gpu, nativeWorldVertexBuffer); nativeWorldVertexBuffer = 0; }
    if (nativeWorldIndexBuffer) { SDL_ReleaseGPUBuffer(gpu, nativeWorldIndexBuffer); nativeWorldIndexBuffer = 0; }
    if (nativeWorld3dVertexBuffer) { SDL_ReleaseGPUBuffer(gpu, nativeWorld3dVertexBuffer); nativeWorld3dVertexBuffer = 0; }
    if (nativeDynamicVertexBuffer) { SDL_ReleaseGPUBuffer(gpu, nativeDynamicVertexBuffer); nativeDynamicVertexBuffer = 0; }
    SDL_free(nativeWorld3dVertices);
    SDL_free(nativeWorldBatches);
    SDL_free(nativeDynamicVertices);
    SDL_free(nativeDynamicBatches);
    SDL_free(nativeDynamicTriangles);
    nativeWorld3dVertices = 0;
    nativeWorldBatches = 0;
    nativeDynamicVertices = 0;
    nativeDynamicBatches = 0;
    nativeDynamicTriangles = 0;
    nativeWorldIndexCount = nativeWorldVertexCount = nativeWorldMeshCount = nativeWorldCpuBytes = 0;
    nativeWorld3dVertexCount = nativeWorld3dCapacity = nativeWorldBatchCount = nativeWorldBatchCapacity = 0;
    nativeDynamicVertexCount = nativeDynamicVertexCapacity = nativeDynamicGpuCapacity = 0;
    nativeDynamicBatchCount = nativeDynamicBatchCapacity = nativeDynamicTriangleCapacity = 0;
    /* Dynamic geometry is collected by the simulation and rebuilt below for
     * the new scene. Do not retain buffers or triangles owned by the old level. */
    nativeDynamicFrameTriangles = 0;
    nativeWorldMaterialsReady = 0;
    nativeWorldReady = 0;
    nativeWorldSignature = 0;
    nativeGameplayInitialized = 0;
    nativeGameplayYawVelocity = nativeGameplayRearVelocity = 0.0f;
    nativeGameplayRecenterHeld = 0;
    vrCinematicAnchorValid = 0;
    vrCinematicWasActive = 0;
    vrSamCaptureTvWasActive = false;
    vrCinematicFrameReady = 0;
    vrCinematicPresentationFallback = 0;
    return 1;
}

void Sdl3RenderDevice::BeginSceneTransition()
{
#ifdef SDW_ENABLE_VR
    if (!vrMode)
        return;
    /* A scene can free its SDL textures from inside Game_Frame_2(). Cancel
     * only an unsubmitted command buffer, then wait before that destruction. */
    if (commands) {
        SDL_CancelGPUCommandBuffer(commands);
        commands = 0;
    }
    const int resetOk = ResetNativeWorld();
    if (!resetOk)
        SDL_Log("SheepDogVR VR transition: native resource reset aborted after GPU quiescence failure");
    vrSceneTransitionActive = 1;
    vrSceneTransitionStartNs = SDL_GetTicksNS();
    SDL_Log("SheepDogVR VR transition: %s; native scene resources %s",
            resetOk ? "GPU quiesced" : "GPU quiescence failed",
            resetOk ? "invalidated" : "kept alive");
#endif
}

int Sdl3RenderDevice::InitNativeWorldGeometry()
{
    unsigned ordinal = 0, vertexCount = 0, indexCount = 0;
    u32 meshCount = 0, meshCapacity = 0;
    u32 *meshBases = 0, *meshVertexCounts = 0;
    float *rawVertices = 0;
    u32 *rawIndices = 0;
    Sdl3ReferenceCubeVertex *vertices = 0;
    u32 *indices = 0;
    float minv[3] = {0, 0, 0}, maxv[3] = {0, 0, 0}, center[3], units, distance;
    float playerHeight, observationHeight;
    u32 i, mesh;
    const char *singleEnv = SDL_getenv("SDW_VR_NATIVE_WORLD_OBJECT");
    int single = singleEnv && singleEnv[0] != '\0' ? SDL_atoi(singleEnv) : -1;
    u64 startNs = SDL_GetTicksNS();
    u32 gridVertexCount = 0, gridIndexCount = 0, axisVertexCount = 0, axisIndexCount = 0;
    u32 orbitVertexCount = 0, orbitIndexCount = 0;

    if (nativeWorldReady)
        return 1;
    if (!referenceCubePipeline)
        return 0;
    /* The default is the complete static level. The old ordinal selector is
     * retained as a diagnostic escape hatch, but never recenters a mesh. */
    for (ordinal = 0; ; ordinal++) {
        unsigned meshVertices = 0, meshIndices = 0;
        if (single >= 0 && (int)ordinal != single)
            continue;
        if (!VR_CopyStaticWorldGeometry(ordinal, 0, 0, &meshVertices, 0, 0, &meshIndices))
            break;
        if (!meshVertices || !meshIndices)
            continue;
        if (meshCount == meshCapacity) {
            u32 newCapacity = meshCapacity ? meshCapacity * 2 : 32;
            u32 *newBases = (u32 *)SDL_realloc(meshBases, newCapacity * sizeof(*meshBases));
            u32 *newCounts = (u32 *)SDL_realloc(meshVertexCounts, newCapacity * sizeof(*meshVertexCounts));
            if (!newBases || !newCounts) {
                SDL_free(newBases); SDL_free(newCounts); goto fail;
            }
            meshBases = newBases; meshVertexCounts = newCounts; meshCapacity = newCapacity;
        }
        meshBases[meshCount] = vertexCount;
        meshVertexCounts[meshCount] = meshVertices;
        rawVertices = (float *)SDL_realloc(rawVertices, (vertexCount + meshVertices) * 3 * sizeof(float));
        rawIndices = (u32 *)SDL_realloc(rawIndices, (indexCount + meshIndices) * sizeof(u32));
        if (!rawVertices || !rawIndices)
            goto fail;
        if (!VR_CopyStaticWorldGeometry(ordinal, rawVertices + vertexCount * 3, meshVertices,
                                        &meshVertices, rawIndices + indexCount, meshIndices, &meshIndices))
            goto fail;
        for (i = 0; i < meshIndices; i++)
            rawIndices[indexCount + i] += vertexCount;
        for (i = 0; i < meshVertices; i++) {
            float *p = rawVertices + (vertexCount + i) * 3;
            if (vertexCount + i == 0)
                SDL_memcpy(minv, p, sizeof(minv)), SDL_memcpy(maxv, p, sizeof(maxv));
            else {
                int axis;
                for (axis = 0; axis < 3; axis++) {
                    if (p[axis] < minv[axis]) minv[axis] = p[axis];
                    if (p[axis] > maxv[axis]) maxv[axis] = p[axis];
                }
            }
        }
        vertexCount += meshVertices;
        indexCount += meshIndices;
        meshCount++;
        if (single >= 0)
            break;
    }
    if (!vertexCount || !indexCount) {
        float wolfSpawn[3];
        const float units = Sdl3_VrSetting("SDW_VR_WORLD_UNITS_PER_METER", 256.0f);
        const float playerHeight = Sdl3_VrSetting("SDW_VR_PLAYER_HEIGHT", 1.6f);
        if (VR_GetWolfSpawn(wolfSpawn)) {
            nativeWorldOrigin[0] = wolfSpawn[0];
            nativeWorldOrigin[1] = wolfSpawn[1] - playerHeight * units;
            nativeWorldOrigin[2] = wolfSpawn[2];
        } else {
            nativeWorldOrigin[0] = nativeWorldOrigin[1] = nativeWorldOrigin[2] = 0.0f;
        }
        nativeWorldIndexCount = nativeWorldVertexCount = nativeWorldMeshCount = 0;
        nativeWorldReady = 1;
        SDL_Log("SheepDogVR native world: no static geometry; dynamic-only scene origin=(%.1f,%.1f,%.1f)",
                (double)nativeWorldOrigin[0], (double)nativeWorldOrigin[1], (double)nativeWorldOrigin[2]);
        return 1;
    }
    center[0] = (minv[0] + maxv[0]) * 0.5f;
    center[1] = (minv[1] + maxv[1]) * 0.5f;
    center[2] = (minv[2] + maxv[2]) * 0.5f;
    units = Sdl3_VrSetting("SDW_VR_WORLD_UNITS_PER_METER", 256.0f);
    playerHeight = Sdl3_VrSetting("SDW_VR_PLAYER_HEIGHT", 1.6f);
    observationHeight = Sdl3_VrSetting("SDW_VR_OBSERVATION_HEIGHT", 0.0f);
    /* Rewooled uses a Y-down, +Z-forward world. OpenXR uses Y-up, -Z-forward.
     * Two sign changes form a proper rotation, so triangle winding remains
     * unchanged. Anchor the XR origin at Ralph's initial position when it is
     * available instead of placing the level at its bounding-box centre. */
    {
        float wolfSpawn[3];
        if (VR_GetWolfSpawn(wolfSpawn)) {
            nativeWorldOrigin[0] = wolfSpawn[0];
            nativeWorldOrigin[1] = wolfSpawn[1] - playerHeight * units - observationHeight * units;
            nativeWorldOrigin[2] = wolfSpawn[2];
        } else {
            nativeWorldOrigin[0] = center[0];
            nativeWorldOrigin[1] = center[1] - playerHeight * units - observationHeight * units;
            nativeWorldOrigin[2] = center[2];
        }
    }
    /* Kept as an explicit opt-in offset for controlled experiments. The
     * default is zero because spawn anchoring is now the primary placement. */
    distance = Sdl3_VrSetting("SDW_VR_NATIVE_WORLD_DISTANCE", 0.0f) * units;
    vertices = (Sdl3ReferenceCubeVertex *)SDL_malloc(vertexCount * sizeof(*vertices));
    indices = (u32 *)SDL_malloc(indexCount * sizeof(*indices));
    if (!vertices || !indices)
        goto fail;
    for (mesh = 0; mesh < meshCount; mesh++) {
        const u8 colors[][3] = {{220,220,220},{220,150,80},{100,190,255},{160,255,140},{255,120,190},{190,150,255}};
        const u8 *color = colors[mesh % (sizeof(colors) / sizeof(colors[0]))];
        for (i = 0; i < meshVertexCounts[mesh]; i++) {
            u32 v = meshBases[mesh] + i;
            vertices[v].x = rawVertices[v * 3 + 0] - nativeWorldOrigin[0];
            vertices[v].y = -(rawVertices[v * 3 + 1] - nativeWorldOrigin[1]);
            vertices[v].z = -(rawVertices[v * 3 + 2] - nativeWorldOrigin[2]) - distance;
            vertices[v].r = color[0]; vertices[v].g = color[1]; vertices[v].b = color[2]; vertices[v].a = 255;
        }
    }
    SDL_memcpy(indices, rawIndices, indexCount * sizeof(*indices));
    /* Add an optional meter grid in the same world space as the level. */
    if (!SDL_getenv("SDW_VR_NATIVE_GRID") || SDL_getenv("SDW_VR_NATIVE_GRID")[0] != '0') {
        int grid = (int)Sdl3_VrSetting("SDW_VR_NATIVE_GRID_SIZE", 10.0f);
        if (grid < 1) grid = 1; if (grid > 50) grid = 50;
        gridVertexCount = (u32)(grid * 2 + 1) * 8;
        gridIndexCount = (u32)(grid * 2 + 1) * 12;
        if (!SDL_getenv("SDW_VR_NATIVE_AXES") || SDL_getenv("SDW_VR_NATIVE_AXES")[0] != '0') {
            axisVertexCount += 12; axisIndexCount += 18;
        }
        if (!SDL_getenv("SDW_VR_NATIVE_PLAYER_MARKER") || SDL_getenv("SDW_VR_NATIVE_PLAYER_MARKER")[0] != '0') {
            axisVertexCount += 12; axisIndexCount += 18;
        }
        if (SDL_getenv("SDW_VR_ORBIT_DIAGNOSTIC") && SDL_getenv("SDW_VR_ORBIT_DIAGNOSTIC")[0] == '1') {
            /* A thin horizontal circle and four cardinal markers share the
             * same native-world space as the level.  They are diagnostic
             * geometry only and never enter the classic renderer. */
            orbitVertexCount = 64 * 4 + 4 * 4;
            orbitIndexCount = 64 * 6 + 4 * 6;
        }
        vertices = (Sdl3ReferenceCubeVertex *)SDL_realloc(vertices, (vertexCount + gridVertexCount + axisVertexCount + orbitVertexCount) * sizeof(*vertices));
        indices = (u32 *)SDL_realloc(indices, (indexCount + gridIndexCount + axisIndexCount + orbitIndexCount) * sizeof(*indices));
        if (!vertices || !indices) goto fail;
        float y = -1.6f * units, half = (float)grid * units, width = 0.01f * units;
        u32 gv = vertexCount, gi = indexCount;
        for (int line = -grid; line <= grid; line++) {
            float p = (float)line * units;
            float lines[2][6] = {{p, y, -half, p, y, half}, {-half, y, p, half, y, p}};
            for (int axis = 0; axis < 2; axis++) {
                float x0 = lines[axis][0], z0 = lines[axis][2], x1 = lines[axis][3], z1 = lines[axis][5];
                vertices[gv+0] = {x0 - (axis ? 0 : width), y, z0 - (axis ? width : 0), 110,110,110,255};
                vertices[gv+1] = {x0 + (axis ? 0 : width), y, z0 + (axis ? width : 0), 110,110,110,255};
                vertices[gv+2] = {x1 + (axis ? 0 : width), y, z1 + (axis ? width : 0), 110,110,110,255};
                vertices[gv+3] = {x1 - (axis ? 0 : width), y, z1 - (axis ? width : 0), 110,110,110,255};
                indices[gi+0]=gv; indices[gi+1]=gv+1; indices[gi+2]=gv+2; indices[gi+3]=gv; indices[gi+4]=gv+2; indices[gi+5]=gv+3;
                gv += 4; gi += 6;
            }
        }
        gv = vertexCount + gridVertexCount; gi = indexCount + gridIndexCount;
        if (!SDL_getenv("SDW_VR_NATIVE_AXES") || SDL_getenv("SDW_VR_NATIVE_AXES")[0] != '0') {
            const u8 axisColors[3][3] = {{220, 40, 40}, {40, 220, 60}, {50, 100, 240}};
            float length = Sdl3_VrSetting("SDW_VR_NATIVE_AXES_SIZE", 1.0f) * units;
            float width = 0.01f * units;
            for (int axis = 0; axis < 3; axis++) {
                float x0 = 0, y0 = 0, z0 = 0, x1 = 0, y1 = 0, z1 = 0;
                if (axis == 0) x1 = length;
                if (axis == 1) y1 = length;
                if (axis == 2) z1 = -length;
                vertices[gv+0] = {x0 - (axis == 1 ? width : 0), y0 - (axis == 0 ? width : 0), z0 - (axis == 2 ? width : 0), axisColors[axis][0],axisColors[axis][1],axisColors[axis][2],255};
                vertices[gv+1] = {x0 + (axis == 1 ? width : 0), y0 + (axis == 0 ? width : 0), z0 + (axis == 2 ? width : 0), axisColors[axis][0],axisColors[axis][1],axisColors[axis][2],255};
                vertices[gv+2] = {x1 + (axis == 1 ? width : 0), y1 + (axis == 0 ? width : 0), z1 + (axis == 2 ? width : 0), axisColors[axis][0],axisColors[axis][1],axisColors[axis][2],255};
                vertices[gv+3] = {x1 - (axis == 1 ? width : 0), y1 - (axis == 0 ? width : 0), z1 - (axis == 2 ? width : 0), axisColors[axis][0],axisColors[axis][1],axisColors[axis][2],255};
                indices[gi+0]=gv; indices[gi+1]=gv+1; indices[gi+2]=gv+2; indices[gi+3]=gv; indices[gi+4]=gv+2; indices[gi+5]=gv+3;
                gv += 4; gi += 6;
            }
        }
        if (!SDL_getenv("SDW_VR_NATIVE_PLAYER_MARKER") || SDL_getenv("SDW_VR_NATIVE_PLAYER_MARKER")[0] != '0') {
            float length = Sdl3_VrSetting("SDW_VR_NATIVE_PLAYER_MARKER_SIZE", 0.35f) * units;
            float width = 0.015f * units;
            for (int axis = 0; axis < 3; axis++) {
                float x0 = 0, y0 = 0, z0 = 0, x1 = 0, y1 = 0, z1 = 0;
                if (axis == 0) { x0 = -length; x1 = length; }
                if (axis == 1) { y0 = -length; y1 = length; }
                if (axis == 2) { z0 = -length; z1 = length; }
                vertices[gv+0] = {x0 - (axis == 1 ? width : 0), y0 - (axis == 0 ? width : 0), z0 - (axis == 2 ? width : 0), 255,220,40,255};
                vertices[gv+1] = {x0 + (axis == 1 ? width : 0), y0 + (axis == 0 ? width : 0), z0 + (axis == 2 ? width : 0), 255,220,40,255};
                vertices[gv+2] = {x1 + (axis == 1 ? width : 0), y1 + (axis == 0 ? width : 0), z1 + (axis == 2 ? width : 0), 255,220,40,255};
                vertices[gv+3] = {x1 - (axis == 1 ? width : 0), y1 - (axis == 0 ? width : 0), z1 - (axis == 2 ? width : 0), 255,220,40,255};
                indices[gi+0]=gv; indices[gi+1]=gv+1; indices[gi+2]=gv+2; indices[gi+3]=gv; indices[gi+4]=gv+2; indices[gi+5]=gv+3;
                gv += 4; gi += 6;
            }
        }
        if (orbitVertexCount) {
            const float units = Sdl3_VrSetting("SDW_VR_WORLD_UNITS_PER_METER", 256.0f);
            const float radius = Sdl3_VrSetting("SDW_VR_GAMEPLAY_REAR", 3.0f) * units;
            const float width = 0.0125f * units;
            const u8 color[4] = {255, 220, 40, 255};
            for (int n = 0; n < 64; n++) {
                const float a0 = (float)n * 2.0f * 3.1415926535f / 64.0f;
                const float a1 = (float)(n + 1) * 2.0f * 3.1415926535f / 64.0f;
                const float x0 = SDL_sinf(a0) * radius, z0 = SDL_cosf(a0) * radius;
                const float x1 = SDL_sinf(a1) * radius, z1 = SDL_cosf(a1) * radius;
                vertices[gv+0] = {x0 - width, 0, z0 - width, color[0],color[1],color[2],color[3]};
                vertices[gv+1] = {x0 + width, 0, z0 + width, color[0],color[1],color[2],color[3]};
                vertices[gv+2] = {x1 + width, 0, z1 + width, color[0],color[1],color[2],color[3]};
                vertices[gv+3] = {x1 - width, 0, z1 - width, color[0],color[1],color[2],color[3]};
                indices[gi+0]=gv; indices[gi+1]=gv+1; indices[gi+2]=gv+2; indices[gi+3]=gv; indices[gi+4]=gv+2; indices[gi+5]=gv+3;
                gv += 4; gi += 6;
            }
            for (int n = 0; n < 4; n++) {
                const float a = (float)n * 3.1415926535f / 2.0f;
                const float x = SDL_sinf(a) * radius, z = SDL_cosf(a) * radius;
                const float size = 0.12f * units;
                vertices[gv+0] = {x-size, 0, z-size, 255,80,40,255};
                vertices[gv+1] = {x+size, 0, z-size, 255,80,40,255};
                vertices[gv+2] = {x+size, 0, z+size, 255,80,40,255};
                vertices[gv+3] = {x-size, 0, z+size, 255,80,40,255};
                indices[gi+0]=gv; indices[gi+1]=gv+1; indices[gi+2]=gv+2; indices[gi+3]=gv; indices[gi+4]=gv+2; indices[gi+5]=gv+3;
                gv += 4; gi += 6;
            }
        }
        vertexCount += gridVertexCount + axisVertexCount + orbitVertexCount; indexCount += gridIndexCount + axisIndexCount + orbitIndexCount;
    }
    {
        SDL_GPUBufferCreateInfo bi;
        SDL_GPUTransferBufferCreateInfo ti;
        SDL_GPUTransferBuffer *transfer;
        SDL_GPUCommandBuffer *cmd;
        SDL_GPUCopyPass *copy;
        SDL_zero(bi); bi.usage = SDL_GPU_BUFFERUSAGE_VERTEX; bi.size = vertexCount * sizeof(*vertices);
        nativeWorldVertexBuffer = SDL_CreateGPUBuffer(gpu, &bi);
        SDL_zero(bi); bi.usage = SDL_GPU_BUFFERUSAGE_INDEX; bi.size = indexCount * sizeof(*indices);
        nativeWorldIndexBuffer = SDL_CreateGPUBuffer(gpu, &bi);
        SDL_zero(ti); ti.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
        ti.size = vertexCount * sizeof(*vertices) + indexCount * sizeof(*indices);
        transfer = SDL_CreateGPUTransferBuffer(gpu, &ti);
        if (!nativeWorldVertexBuffer || !nativeWorldIndexBuffer || !transfer)
            goto fail;
        {
            u8 *mapped = (u8 *)SDL_MapGPUTransferBuffer(gpu, transfer, false);
            if (!mapped) {
                SDL_ReleaseGPUTransferBuffer(gpu, transfer);
                goto fail;
            }
            SDL_memcpy(mapped, vertices, vertexCount * sizeof(*vertices));
            SDL_memcpy(mapped + vertexCount * sizeof(*vertices), indices, indexCount * sizeof(*indices));
            SDL_UnmapGPUTransferBuffer(gpu, transfer);
        }
        cmd = SDL_AcquireGPUCommandBuffer(gpu);
        if (!cmd) {
            SDL_ReleaseGPUTransferBuffer(gpu, transfer);
            goto fail;
        }
        copy = SDL_BeginGPUCopyPass(cmd);
        if (!copy) {
            SDL_CancelGPUCommandBuffer(cmd);
            SDL_ReleaseGPUTransferBuffer(gpu, transfer);
            goto fail;
        }
        {
            SDL_GPUTransferBufferLocation from = {transfer, 0};
            SDL_GPUBufferRegion to = {nativeWorldVertexBuffer, 0, Uint32(vertexCount * sizeof(*vertices))};
            SDL_UploadToGPUBuffer(copy, &from, &to, false);
            from.offset = vertexCount * sizeof(*vertices);
            to.buffer = nativeWorldIndexBuffer;
            to.size = indexCount * sizeof(*indices);
            SDL_UploadToGPUBuffer(copy, &from, &to, false);
        }
        SDL_EndGPUCopyPass(copy);
        if (!SDL_SubmitGPUCommandBuffer(cmd)) {
            SDL_ReleaseGPUTransferBuffer(gpu, transfer);
            goto fail;
        }
        SDL_ReleaseGPUTransferBuffer(gpu, transfer);
        if (!SDL_WaitForGPUIdle(gpu)) {
            SDL_SetError("GPU idle wait failed after static world upload");
            goto fail;
        }
    }
    nativeWorldIndexCount = indexCount;
    nativeWorldVertexCount = vertexCount;
    nativeWorldMeshCount = meshCount;
    nativeWorldCpuBytes = vertexCount * sizeof(*vertices) + indexCount * sizeof(*indices);
    nativeWorldReady = 1;
    SDL_Log("SheepDogVR native world: loaded %u static meshes (%u vertices, %u indices, %u bytes), bounds center %.1f,%.1f,%.1f, player origin %.1f,%.1f,%.1f, offset z=%.1f, grid vertices=%u, CPU %.2f ms",
            meshCount, vertexCount, indexCount, nativeWorldCpuBytes, (double)center[0], (double)center[1], (double)center[2],
            (double)nativeWorldOrigin[0], (double)nativeWorldOrigin[1], (double)nativeWorldOrigin[2],
            (double)-distance, gridVertexCount + axisVertexCount + orbitVertexCount, (double)(SDL_GetTicksNS() - startNs) / 1000000.0);
    SDL_free(rawVertices); SDL_free(rawIndices); SDL_free(vertices); SDL_free(indices);
    SDL_free(meshBases); SDL_free(meshVertexCounts);
    return 1;
fail:
    SDL_free(rawVertices); SDL_free(rawIndices); SDL_free(vertices); SDL_free(indices);
    SDL_free(meshBases); SDL_free(meshVertexCounts);
    if (nativeWorldVertexBuffer) { SDL_ReleaseGPUBuffer(gpu, nativeWorldVertexBuffer); nativeWorldVertexBuffer = 0; }
    if (nativeWorldIndexBuffer) { SDL_ReleaseGPUBuffer(gpu, nativeWorldIndexBuffer); nativeWorldIndexBuffer = 0; }
    return 0;
}

int Sdl3RenderDevice::InitNativeWorldMaterials()
{
    unsigned ordinal;
    u32 vertexCapacity = 0, batchCapacity = 0;
    float units = Sdl3_VrSetting("SDW_VR_WORLD_UNITS_PER_METER", 256.0f);
    float distance = Sdl3_VrSetting("SDW_VR_NATIVE_WORLD_DISTANCE", 0.0f) * units;
    const char *singleEnv = SDL_getenv("SDW_VR_NATIVE_WORLD_OBJECT");
    const int nativeSky = SDL_getenv("SDW_VR_NATIVE_SKY") &&
                          SDL_getenv("SDW_VR_NATIVE_SKY")[0] == '1';
    int single = singleEnv && singleEnv[0] ? SDL_atoi(singleEnv) : -1;
    if (nativeWorldMaterialsReady)
        return 1;
    for (ordinal = 0; ; ordinal++) {
        unsigned count = 0;
        VRWorldTriangle *triangles;
        if (single >= 0 && (int)ordinal != single)
            continue;
        if (!VR_CopyStaticWorldTriangles(ordinal, 0, 0, &count))
            break;
        if (!count)
            continue;
        triangles = (VRWorldTriangle *)SDL_malloc(count * sizeof(*triangles));
        if (!triangles || !VR_CopyStaticWorldTriangles(ordinal, triangles, count, &count)) {
            SDL_free(triangles);
            goto fail;
        }
        for (u32 t = 0; t < count; t++) {
            VRWorldTriangle *src = &triangles[t];
            if ((src->flags & VR_TRIANGLE_SKY) && !nativeSky)
                continue;
            u32 page = (src->flags & VR_TRIANGLE_SKY) ? 0xffffffffu : src->texturePage;
            const u32 batchFlags = src->flags & (VR_TRIANGLE_SKY | VR_TRIANGLE_HUB_DOOR2_CUTOUT |
                                                VR_TRIANGLE_HUB_DOOR2_ALPHA | VR_TRIANGLE_WORLD_ADD |
                                                VR_TRIANGLE_WORLD_CULLED_ADD | VR_TRIANGLE_LEVEL2_FOLIAGE_CUTOUT |
                                                VR_TRIANGLE_WORLD_SORTED_ALPHA | VR_TRIANGLE_CULLED_CUTOUT |
                                                VR_TRIANGLE_CAMPAIGN_SORTED);
            if (src->materialType == RPOLY_BLEND || src->materialType == RPOLY_ADD)
                page = 0xffffffffu; /* transparent materials are restored later */
            if (nativeWorld3dVertexCount + 3 > vertexCapacity) {
                u32 next = vertexCapacity ? vertexCapacity * 2 : 4096;
                while (next < nativeWorld3dVertexCount + 3) next *= 2;
                nativeWorld3dVertices = (Sdl3Vr3dVertex *)SDL_realloc(nativeWorld3dVertices,
                                                                      next * sizeof(*nativeWorld3dVertices));
                if (!nativeWorld3dVertices) { SDL_free(triangles); goto fail; }
                vertexCapacity = next;
            }
            if (!nativeWorldBatchCount ||
                nativeWorldBatches[nativeWorldBatchCount - 1].texturePage != page ||
                nativeWorldBatches[nativeWorldBatchCount - 1].batchFlags != batchFlags) {
                if (nativeWorldBatchCount == batchCapacity) {
                    u32 next = batchCapacity ? batchCapacity * 2 : 128;
                    nativeWorldBatches = (Sdl3NativeWorldBatch *)SDL_realloc(nativeWorldBatches,
                                                                             next * sizeof(*nativeWorldBatches));
                    if (!nativeWorldBatches) { SDL_free(triangles); goto fail; }
                    batchCapacity = next;
                }
                nativeWorldBatches[nativeWorldBatchCount++] = {nativeWorld3dVertexCount, 0, page,
                                                               batchFlags};
            }
            for (u32 corner = 0; corner < 3; corner++) {
                Sdl3Vr3dVertex &dst = nativeWorld3dVertices[nativeWorld3dVertexCount++];
                if (src->flags & VR_TRIANGLE_SKY) {
                    dst.x = src->positions[corner * 3 + 0];
                    dst.y = -src->positions[corner * 3 + 1];
                    dst.z = -src->positions[corner * 3 + 2];
                } else {
                    dst.x = src->positions[corner * 3 + 0] - nativeWorldOrigin[0];
                    dst.y = -(src->positions[corner * 3 + 1] - nativeWorldOrigin[1]);
                    dst.z = -(src->positions[corner * 3 + 2] - nativeWorldOrigin[2]) - distance;
                }
                dst.diffuse = src->colors[corner];
                dst.specular = 0xff000000;
                dst.u = src->uv[corner * 2 + 0];
                dst.v = src->uv[corner * 2 + 1];
            }
            nativeWorldBatches[nativeWorldBatchCount - 1].vertexCount += 3;
        }
        SDL_free(triangles);
        if (single >= 0) break;
    }
    if (!nativeWorld3dVertexCount) {
        /* Intro and other scripted scenes may contain only scenaric objects.
         * Their triangles are collected by PrepareNativeDynamicGeometry; an
         * absent static material buffer is therefore a valid scene state. */
        nativeWorldMaterialsReady = 1;
        SDL_Log("SheepDogVR native world: no static material geometry; dynamic-only materials will be used");
        return 1;
    }
    nativeWorld3dCapacity = vertexCapacity;
    nativeWorldBatchCapacity = batchCapacity;
    {
        SDL_GPUBufferCreateInfo bi;
        SDL_GPUTransferBufferCreateInfo ti;
        SDL_GPUTransferBuffer *transfer;
        SDL_GPUCommandBuffer *cmd;
        SDL_GPUCopyPass *copy;
        SDL_zero(bi); bi.usage = SDL_GPU_BUFFERUSAGE_VERTEX; bi.size = nativeWorld3dVertexCount * sizeof(*nativeWorld3dVertices);
        nativeWorld3dVertexBuffer = SDL_CreateGPUBuffer(gpu, &bi);
        SDL_zero(ti); ti.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD; ti.size = bi.size;
        transfer = SDL_CreateGPUTransferBuffer(gpu, &ti);
        if (!nativeWorld3dVertexBuffer || !transfer) { if (transfer) SDL_ReleaseGPUTransferBuffer(gpu, transfer); goto fail; }
        u8 *mapped = (u8 *)SDL_MapGPUTransferBuffer(gpu, transfer, false);
        if (!mapped) { SDL_ReleaseGPUTransferBuffer(gpu, transfer); goto fail; }
        SDL_memcpy(mapped, nativeWorld3dVertices, bi.size);
        SDL_UnmapGPUTransferBuffer(gpu, transfer);
        cmd = SDL_AcquireGPUCommandBuffer(gpu);
        if (!cmd) { SDL_ReleaseGPUTransferBuffer(gpu, transfer); return 0; }
        copy = SDL_BeginGPUCopyPass(cmd);
        if (!copy) { SDL_CancelGPUCommandBuffer(cmd); SDL_ReleaseGPUTransferBuffer(gpu, transfer); return 0; }
        SDL_GPUTransferBufferLocation from = {transfer, 0};
        SDL_GPUBufferRegion to = {nativeWorld3dVertexBuffer, 0, bi.size};
        SDL_UploadToGPUBuffer(copy, &from, &to, false);
        SDL_EndGPUCopyPass(copy);
        if (!SDL_SubmitGPUCommandBuffer(cmd)) {
            SDL_ReleaseGPUTransferBuffer(gpu, transfer);
            return 0;
        }
        SDL_ReleaseGPUTransferBuffer(gpu, transfer);
        if (!SDL_WaitForGPUIdle(gpu)) {
            SDL_SetError("GPU idle wait failed after material geometry upload");
            goto fail;
        }
    }
    nativeWorldMaterialsReady = 1;
    SDL_Log("SheepDogVR native world: material geometry %u vertices, %u batches", (unsigned)nativeWorld3dVertexCount,
            (unsigned)nativeWorldBatchCount);
    return 1;
fail:
    if (nativeWorld3dVertexBuffer) { SDL_ReleaseGPUBuffer(gpu, nativeWorld3dVertexBuffer); nativeWorld3dVertexBuffer = 0; }
    SDL_free(nativeWorld3dVertices); nativeWorld3dVertices = 0;
    SDL_free(nativeWorldBatches); nativeWorldBatches = 0;
    nativeWorld3dVertexCount = nativeWorldBatchCount = 0;
    return 0;
}

int Sdl3RenderDevice::PrepareNativeDynamicGeometry()
{
    unsigned triangleCount = 0;
    static unsigned traceFrame;
    const Uint64 collectStartNs = SDL_GetTicksNS();
    Uint64 uploadStartNs;
    const char *enabled = SDL_getenv("SDW_VR_NATIVE_DYNAMIC");
    const int cinematicTrace = SDL_getenv("SDW_VR_CINEMATIC_TRACE") && SDL_getenv("SDW_VR_CINEMATIC_TRACE")[0] == '1' &&
                               (VR_IsCinematicRenderActive() || vrCinematicHistoricalFrameReady);
    if (!enabled || enabled[0] != '1')
        return 1;
    if (cinematicTrace)
        SDL_Log("SheepDogVR cinematic stage=dynamic-begin");
    nativeDynamicVertexCount = nativeDynamicBatchCount = 0;
    nativeDynamicFrameTriangles = 0;
    if (!VR_CopyDynamicWorldTriangles(0, 0, &triangleCount))
        return 0;
    const int rigidTrace = SDL_getenv("SDW_VR_RIGID_TRACE") && SDL_getenv("SDW_VR_RIGID_TRACE")[0] == '1';
    const int dynamicTrace = SDL_getenv("SDW_VR_DYNAMIC_TRACE") && SDL_getenv("SDW_VR_DYNAMIC_TRACE")[0] == '1';
    const unsigned traceSlot = traceFrame++;
    if (dynamicTrace && (traceSlot % 60) == 0)
        SDL_Log("SheepDogVR dynamic geometry: collected %u triangles before GPU upload", triangleCount);
    if (!triangleCount) {
        return 1;
    }
    if (triangleCount > nativeDynamicTriangleCapacity) {
        nativeDynamicTriangles = (VRWorldTriangle *)SDL_realloc(nativeDynamicTriangles,
                                                                 triangleCount * sizeof(*nativeDynamicTriangles));
        if (!nativeDynamicTriangles)
            return 0;
        nativeDynamicTriangleCapacity = triangleCount;
    }
    if (!VR_CopyDynamicWorldTriangles(nativeDynamicTriangles, nativeDynamicTriangleCapacity, &triangleCount))
        return 0;
    unsigned headCandidates = 0, headMarked = 0, headTriangles = 0;
    unsigned ralphInstances = 0, dynamicPasses = 0;
    unsigned rigidInstances = 0, rigidTriangles = 0, rockInstances = 0, mailboxInstances = 0;
    VR_GetDynamicHeadStats(&headCandidates, &headMarked, &headTriangles);
    VR_GetDynamicPassStats(&ralphInstances, &dynamicPasses);
    VR_GetDynamicRigidStats(&rigidInstances, &rigidTriangles, &rockInstances, &mailboxInstances);
    if (dynamicTrace && (traceSlot % 60) == 1)
        SDL_Log("SheepDogVR dynamic inventory: ralphInstances=%u dynamicPasses=%u rigidInstances=%u rigidTriangles=%u rocks=%u mailboxes=%u headCandidates=%u markedVertices=%u headTriangles=%u",
                ralphInstances, dynamicPasses, rigidInstances, rigidTriangles, rockInstances, mailboxInstances,
                headCandidates, headMarked, headTriangles);
    nativeDynamicFrameTriangles = triangleCount;
    u32 wantedVertices = triangleCount * 3;
    if (wantedVertices > nativeDynamicVertexCapacity) {
        u32 next = nativeDynamicVertexCapacity ? nativeDynamicVertexCapacity * 2 : 4096;
        while (next < wantedVertices) next *= 2;
        nativeDynamicVertices = (Sdl3Vr3dVertex *)SDL_realloc(nativeDynamicVertices, next * sizeof(*nativeDynamicVertices));
        if (!nativeDynamicVertices)
            return 0;
        nativeDynamicVertexCapacity = next;
    }
    nativeDynamicVertexCount = nativeDynamicBatchCount = 0;
    unsigned elasticTriangles = 0;
    unsigned elasticState = 0;
    float elasticNativeMin[3] = {3.402823466e+38f, 3.402823466e+38f, 3.402823466e+38f};
    float elasticNativeMax[3] = {-3.402823466e+38f, -3.402823466e+38f, -3.402823466e+38f};
    float rockNativeMin[64][3], rockNativeMax[64][3];
    unsigned rockNativeCounts[64] = {0};
    SDL_memset(rockNativeMin, 0x7f, sizeof(rockNativeMin));
    SDL_memset(rockNativeMax, 0x7f, sizeof(rockNativeMax));
    for (unsigned source = 0; source < 64; source++)
        for (unsigned axis = 0; axis < 3; axis++)
            rockNativeMax[source][axis] = -3.402823466e+38f;
    for (u32 t = 0; t < triangleCount; t++) {
        VRWorldTriangle *src = &nativeDynamicTriangles[t];
        if (src->flags & VR_TRIANGLE_ELASTIC_BAND) {
            elasticTriangles++;
            elasticState = src->sourceId;
            for (u32 corner = 0; corner < 3; corner++) {
                const float native[3] = {
                    src->positions[corner * 3 + 0] - nativeWorldOrigin[0],
                    -(src->positions[corner * 3 + 1] - nativeWorldOrigin[1]),
                    -(src->positions[corner * 3 + 2] - nativeWorldOrigin[2])};
                for (u32 axis = 0; axis < 3; axis++) {
                    if (native[axis] < elasticNativeMin[axis]) elasticNativeMin[axis] = native[axis];
                    if (native[axis] > elasticNativeMax[axis]) elasticNativeMax[axis] = native[axis];
                }
            }
        }
        const int rigidSolid = (src->flags & VR_TRIANGLE_RIGID) &&
                               SDL_getenv("SDW_VR_RIGID_SOLID") &&
                               SDL_getenv("SDW_VR_RIGID_SOLID")[0] == '1';
        const int hubSpriteAlphaFix = (src->flags & VR_TRIANGLE_HUB_SPRITE) &&
                                      SDL_getenv("SDW_VR_HUB_SPRITE_ALPHA_FIX") &&
                                      SDL_getenv("SDW_VR_HUB_SPRITE_ALPHA_FIX")[0] == '1';
        u32 page = rigidSolid ? SDW_NATIVE_RIGID_SOLID_PAGE : src->texturePage;
        if (src->materialType == RPOLY_BLEND || src->materialType == RPOLY_ADD)
            if (!rigidSolid && !hubSpriteAlphaFix)
                page = 0xffffffffu;
        if (rigidTrace && (src->flags & VR_TRIANGLE_RIGID_ROCK) && src->sourceId < 64) {
            unsigned source = src->sourceId;
            rockNativeCounts[source]++;
            for (unsigned corner = 0; corner < 3; corner++) {
                const float *p = &src->positions[corner * 3];
                float native[3] = {p[0] - nativeWorldOrigin[0],
                                   -(p[1] - nativeWorldOrigin[1]),
                                   -(p[2] - nativeWorldOrigin[2])};
                for (unsigned axis = 0; axis < 3; axis++) {
                    if (native[axis] < rockNativeMin[source][axis]) rockNativeMin[source][axis] = native[axis];
                    if (native[axis] > rockNativeMax[source][axis]) rockNativeMax[source][axis] = native[axis];
                }
            }
        }
        const unsigned batchFlags = src->flags &
            (VR_TRIANGLE_HUB_SPRITE | VR_TRIANGLE_CAVE_LIGHT | VR_TRIANGLE_CAVE_LIGHT_ADD |
             VR_TRIANGLE_CULLED_CUTOUT | VR_TRIANGLE_WORLD_ADD | VR_TRIANGLE_WORLD_CULLED_ADD |
             VR_TRIANGLE_WORLD_SORTED_ALPHA | VR_TRIANGLE_CAMPAIGN_SORTED | VR_TRIANGLE_MINE_RING |
             VR_TRIANGLE_SNOW_FOOTPRINT | VR_TRIANGLE_PERFUME_SMOKE | VR_TRIANGLE_ELASTIC_BAND |
             VR_TRIANGLE_HUB_SHEEP_COUNTER | VR_TRIANGLE_FIRSTPERSON_RALPH_HEAD);
        if (!nativeDynamicBatchCount || nativeDynamicBatches[nativeDynamicBatchCount - 1].texturePage != page ||
            nativeDynamicBatches[nativeDynamicBatchCount - 1].batchFlags != batchFlags) {
            if (nativeDynamicBatchCount == nativeDynamicBatchCapacity) {
                u32 next = nativeDynamicBatchCapacity ? nativeDynamicBatchCapacity * 2 : 128;
                nativeDynamicBatches = (Sdl3NativeWorldBatch *)SDL_realloc(nativeDynamicBatches,
                                                                            next * sizeof(*nativeDynamicBatches));
                if (!nativeDynamicBatches)
                    return 0;
                nativeDynamicBatchCapacity = next;
            }
            nativeDynamicBatches[nativeDynamicBatchCount++] = {nativeDynamicVertexCount, 0, page, batchFlags};
        }
        for (u32 corner = 0; corner < 3; corner++) {
            Sdl3Vr3dVertex &dst = nativeDynamicVertices[nativeDynamicVertexCount++];
            dst.x = src->positions[corner * 3 + 0] - nativeWorldOrigin[0];
            dst.y = -(src->positions[corner * 3 + 1] - nativeWorldOrigin[1]);
            dst.z = -(src->positions[corner * 3 + 2] - nativeWorldOrigin[2]);
            dst.diffuse = rigidSolid ? 0xff00ffffu : src->colors[corner];
            dst.specular = 0xff000000;
            dst.u = src->uv[corner * 2 + 0];
            dst.v = src->uv[corner * 2 + 1];
        }
        nativeDynamicBatches[nativeDynamicBatchCount - 1].vertexCount += 3;
    }
    if (dynamicTrace && (traceSlot % 60) == 2)
        SDL_Log("SheepDogVR Ralph head filter: tagged=%u otherDynamicTriangles=%u",
                headTriangles, nativeDynamicFrameTriangles - headTriangles);
    if (rigidTrace && (traceSlot % 60) == 3) {
        for (unsigned source = 1; source < 64; source++) {
            if (!rockNativeCounts[source])
                continue;
            SDL_Log("SheepDogVR rigid native bounds: source=%u triangles=%u origin=(%.3f,%.3f,%.3f) min=(%.3f,%.3f,%.3f) max=(%.3f,%.3f,%.3f) solid=%d",
                    source, rockNativeCounts[source],
                    (double)nativeWorldOrigin[0], (double)nativeWorldOrigin[1], (double)nativeWorldOrigin[2],
                    (double)rockNativeMin[source][0], (double)rockNativeMin[source][1], (double)rockNativeMin[source][2],
                    (double)rockNativeMax[source][0], (double)rockNativeMax[source][1], (double)rockNativeMax[source][2],
                    SDL_getenv("SDW_VR_RIGID_SOLID") && SDL_getenv("SDW_VR_RIGID_SOLID")[0] == '1');
        }
    }
    uploadStartNs = SDL_GetTicksNS();
    if (!nativeDynamicVertexBuffer || nativeDynamicGpuCapacity < nativeDynamicVertexCapacity) {
        SDL_GPUBufferCreateInfo bi;
        SDL_zero(bi);
        bi.usage = SDL_GPU_BUFFERUSAGE_VERTEX;
        bi.size = nativeDynamicVertexCapacity * sizeof(*nativeDynamicVertices);
        if (nativeDynamicVertexBuffer) {
            /* A scene transition or a newly visible actor can grow the
             * dynamic buffer while previous eye submissions still reference
             * the old resource. SDL GPU resource release is not a D3D12
             * command-queue barrier; releasing here without quiescing the
             * queue can leave an in-flight draw with a destroyed resource.
             * Keep the old buffer alive until every submitted eye is idle. */
            if (!SDL_WaitForGPUIdle(gpu)) {
                SDL_Log("SheepDogVR VR: dynamic buffer growth blocked by GPU quiescence failure: %s",
                        SDL_GetError());
                return 0;
            }
            if (dynamicTrace || (SDL_getenv("SDW_VR_GPU_TRACE") &&
                                SDL_getenv("SDW_VR_GPU_TRACE")[0] == '1'))
                SDL_Log("SheepDogVR VR: dynamic vertex buffer grow old=%u new=%u bytes=%u",
                        (unsigned)nativeDynamicGpuCapacity,
                        (unsigned)nativeDynamicVertexCapacity,
                        (unsigned)(nativeDynamicVertexCapacity * sizeof(*nativeDynamicVertices)));
            SDL_ReleaseGPUBuffer(gpu, nativeDynamicVertexBuffer);
        }
        nativeDynamicVertexBuffer = SDL_CreateGPUBuffer(gpu, &bi);
        if (!nativeDynamicVertexBuffer)
            return 0;
        nativeDynamicGpuCapacity = nativeDynamicVertexCapacity;
    }
    {
        SDL_GPUTransferBufferCreateInfo ti;
        SDL_GPUTransferBuffer *transfer;
        SDL_GPUCommandBuffer *cmd;
        SDL_GPUCopyPass *copy;
        SDL_zero(ti);
        ti.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
        ti.size = nativeDynamicVertexCount * sizeof(*nativeDynamicVertices);
        transfer = SDL_CreateGPUTransferBuffer(gpu, &ti);
        if (!transfer)
            return 0;
        u8 *mapped = (u8 *)SDL_MapGPUTransferBuffer(gpu, transfer, false);
        if (!mapped) { SDL_ReleaseGPUTransferBuffer(gpu, transfer); return 0; }
        SDL_memcpy(mapped, nativeDynamicVertices, ti.size);
        SDL_UnmapGPUTransferBuffer(gpu, transfer);
        cmd = SDL_AcquireGPUCommandBuffer(gpu);
        if (!cmd) {
            SDL_ReleaseGPUTransferBuffer(gpu, transfer);
            return 0;
        }
        copy = SDL_BeginGPUCopyPass(cmd);
        if (!copy) {
            SDL_CancelGPUCommandBuffer(cmd);
            SDL_ReleaseGPUTransferBuffer(gpu, transfer);
            return 0;
        }
        SDL_GPUTransferBufferLocation from = {transfer, 0};
        SDL_GPUBufferRegion to = {nativeDynamicVertexBuffer, 0, ti.size};
        SDL_UploadToGPUBuffer(copy, &from, &to, true);
        SDL_EndGPUCopyPass(copy);
        if (!SDL_SubmitGPUCommandBuffer(cmd)) {
            SDL_ReleaseGPUTransferBuffer(gpu, transfer);
            return 0;
        }
        SDL_ReleaseGPUTransferBuffer(gpu, transfer);
    }
    if (elasticTriangles && SDL_getenv("SDW_VR_ELASTIC_TRACE") &&
        SDL_getenv("SDW_VR_ELASTIC_TRACE")[0] == '1' && (traceSlot % 60) == 5)
        SDL_Log("SheepDogVR elastic band GPU upload queued: state=%u triangles=%u vertices=%u nativeBounds=(%.3f,%.3f,%.3f)-(%.3f,%.3f,%.3f) frameTriangles=%u",
                elasticState, elasticTriangles, elasticTriangles * 3,
                (double)elasticNativeMin[0], (double)elasticNativeMin[1], (double)elasticNativeMin[2],
                (double)elasticNativeMax[0], (double)elasticNativeMax[1], (double)elasticNativeMax[2],
                nativeDynamicFrameTriangles);
    if (dynamicTrace && (traceSlot % 60) == 4)
        SDL_Log("SheepDogVR rigid performance: triangles=%u vertices=%u batches=%u collectMs=%.3f uploadMs=%.3f gpuMs=unmeasured",
                nativeDynamicFrameTriangles, nativeDynamicVertexCount, nativeDynamicBatchCount,
                (double)(uploadStartNs - collectStartNs) / 1000000.0,
                (double)(SDL_GetTicksNS() - uploadStartNs) / 1000000.0);
    if (cinematicTrace)
        SDL_Log("SheepDogVR cinematic stage=dynamic-end triangles=%u vertices=%u batches=%u",
                nativeDynamicFrameTriangles, nativeDynamicVertexCount, nativeDynamicBatchCount);
    return 1;
}

bool Sdl3RenderDevice::DrawNativeDynamic(SDL_GPUCommandBuffer *cmd, SDL_GPURenderPass *pass,
                                        const float *view, const float *projection, const WorldPipelines &pipes, bool hideHead, bool deferTranslucent)
{
    if (!nativeDynamicVertexBuffer || !nativeDynamicVertexCount || !pipes.vr3dPipeline)
        return false;
    SDL_GPUBufferBinding binding = {nativeDynamicVertexBuffer, 0};
    float mvp[16];
    Sdl3_MatMul(view, projection, mvp);
    SDL_BindGPUVertexBuffers(pass, 0, &binding, 1);
    SDL_PushGPUVertexUniformData(cmd, 0, mvp, sizeof(mvp));
    bool hasTranslucent = false;
    for (u32 batch = 0; batch < nativeDynamicBatchCount; batch++) {
        if (hideHead && (nativeDynamicBatches[batch].batchFlags & VR_TRIANGLE_FIRSTPERSON_RALPH_HEAD))
            continue;
        if (deferTranslucent &&
            (nativeDynamicBatches[batch].batchFlags & (VR_TRIANGLE_WORLD_ADD | VR_TRIANGLE_WORLD_SORTED_ALPHA))) {
            hasTranslucent = true;
            continue;
        }
        const int hubSpriteAlphaFix = (nativeDynamicBatches[batch].batchFlags & VR_TRIANGLE_HUB_SPRITE) &&
                                      SDL_getenv("SDW_VR_HUB_SPRITE_ALPHA_FIX") &&
                                      SDL_getenv("SDW_VR_HUB_SPRITE_ALPHA_FIX")[0] == '1';
        const int remainingAlphaFix = hubSpriteAlphaFix && SDL_getenv("SDW_VR_HUB_REMAINING_ALPHA_FIX") &&
                                      SDL_getenv("SDW_VR_HUB_REMAINING_ALPHA_FIX")[0] == '1';
        const int caveLight = (nativeDynamicBatches[batch].batchFlags & VR_TRIANGLE_CAVE_LIGHT) != 0;
        const int caveLightAdditive = (nativeDynamicBatches[batch].batchFlags & VR_TRIANGLE_CAVE_LIGHT_ADD) != 0;
        /* LightSpot used to inherit the PolyBatcher page state directly. Keep
         * that authoritative material classification for the native path;
         * the captured add bit remains only a fallback for synthetic pages
         * with no page-state entry. */
        const unsigned pageState = ((remainingAlphaFix || caveLight) &&
                                    nativeDynamicBatches[batch].texturePage != 0xffffffffu) ?
                                   VR_GetTexturePageStateFlags(nativeDynamicBatches[batch].texturePage) : 0;
        const int rigidSolid = nativeDynamicBatches[batch].texturePage == SDW_NATIVE_RIGID_SOLID_PAGE;
        Sdl3Texture *texture = rigidSolid ? 0 :
            (Sdl3Texture *)VR_GetTexturePageSurface(nativeDynamicBatches[batch].texturePage);
        const bool footprint = (nativeDynamicBatches[batch].batchFlags & VR_TRIANGLE_SNOW_FOOTPRINT) != 0;
        if (footprint && !texture)
            continue;
        const int smokeTexture = texture && texture->smokeTextureFix;
        const bool culledCutout = pipes.vr3dCulledCutoutPipeline &&
                                  (nativeDynamicBatches[batch].batchFlags & VR_TRIANGLE_CULLED_CUTOUT);
        /* LightSpot page 6 is also in the optional foliage cutout list, but
         * its 4444 texels are a genuine semitransparent light texture. The
         * targeted LightSpot classification must take precedence over that
         * broad sprite-page fallback. */
        const bool pageCutout = Sdl3_VrSpriteCutoutPage(nativeDynamicBatches[batch].texturePage) ||
                                (hubSpriteAlphaFix && nativeDynamicBatches[batch].texturePage != 0xffffffffu &&
                                 !(pageState & (RSF_BLEND_ALPHA | RSF_BLEND_ADD)));
        const bool cutout = !footprint && (culledCutout || (!caveLight && pageCutout));
        const int cavePageHasState = caveLight && (pageState & (RSF_BLEND_ALPHA | RSF_BLEND_ADD));
        const int alphaBlend = footprint || (!cutout && (caveLight ?
                                           (cavePageHasState ? (pageState & RSF_BLEND_ALPHA) : !caveLightAdditive) :
                                           (pageState & RSF_BLEND_ALPHA)));
        /* Effect sheets are collected by the native VR path without the
         * historical PolyBatcher state flags. IGLSMOK is an additive page;
         * selecting the matching pipeline here preserves its inverted-alpha
         * convention and prevents its 0xF000 transparent texels from being
         * drawn as opaque black. This marker is limited to the smoke sheet. */
        const int additiveBlend = !cutout && (caveLight ?
                                              (cavePageHasState ? (pageState & RSF_BLEND_ADD) : caveLightAdditive) :
                                              ((pageState & RSF_BLEND_ADD) || smokeTexture));
        /* Historical LightSpot pages carry RSF_FILTER_LINEAR. The native
         * dynamic path used pointSampler unconditionally, so its atlas-edge
         * samples differed from the classic PolyBatcher path even when the
         * blend pipeline matched. Keep this A/B switch specific to LightSpot. */
        const int caveLightLinear = caveLight &&
                                    SDL_getenv("SDW_VR_CAVE_LIGHT_FILTER_FIX") &&
                                    SDL_getenv("SDW_VR_CAVE_LIGHT_FILTER_FIX")[0] == '1' &&
                                    (pageState & RSF_FILTER_LINEAR);
        SDL_GPUTextureSamplerBinding sampler;
        Sdl3PsParams ps;
        if (!texture) texture = &white;
        SDL_GPUGraphicsPipeline *pipeline = pipes.vr3dPipeline;
        // Reuse clockwise back-face culling for the panel's untextured
        // segments. Alpha testing remains controlled separately by ps.mode[1].
        const bool sheepCounter = (nativeDynamicBatches[batch].batchFlags & VR_TRIANGLE_HUB_SHEEP_COUNTER) != 0;
        if (culledCutout || (sheepCounter && pipes.vr3dCulledCutoutPipeline))
            pipeline = pipes.vr3dCulledCutoutPipeline;
        else if (cutout)
            pipeline = pipes.vr3dCutoutPipeline;
        else if (alphaBlend)
            pipeline = pipes.vr3dAlphaPipeline;
        else if (additiveBlend)
            pipeline = pipes.vr3dAddPipeline;
        SDL_BindGPUGraphicsPipeline(pass, pipeline);
        sampler.texture = texture->gpu;
        sampler.sampler = caveLightLinear || (footprint && g_textureFilterMode != 0) ? linearSampler : pointSampler;
        SDL_BindGPUFragmentSamplers(pass, 0, &sampler, 1);
        SDL_zero(ps);
        ps.mode[0] = footprint || (!rigidSolid && SDL_getenv("SDW_VR_NATIVE_WORLD_TEXTURES") &&
                     SDL_getenv("SDW_VR_NATIVE_WORLD_TEXTURES")[0] == '1' && texture != &white) ? 1.0f : 0.0f;
        ps.mode[1] = cutout ? 1.0f : 0.0f;
        /* The compromise opacity is for the two LightSpot beams in Lvl-01.
         * The hub also has a LightSpot, but its red beam must retain the
         * historical behavior even when the option is present. */
        if (caveLight && VR_NativeFpsGetScene() == SCENE_LVL_01) {
            const char *opacityEnv = SDL_getenv("SDW_VR_CAVE_LIGHT_OPACITY");
            if (opacityEnv && opacityEnv[0]) {
                float opacity = (float)SDL_atof(opacityEnv);
                if (opacity < 0.0f) opacity = 0.0f;
                if (opacity > 1.0f) opacity = 1.0f;
                /* mode.w < -0.5 is reserved for the LightSpot opacity
                 * override. The shader converts the historical inverted
                 * alpha at the final fragment stage. */
                ps.mode[3] = -1.0f - opacity;
            }
        }
        SDL_PushGPUFragmentUniformData(cmd, 0, &ps, sizeof(ps));
        SDL_DrawGPUPrimitives(pass, nativeDynamicBatches[batch].vertexCount, 1,
                              nativeDynamicBatches[batch].firstVertex, 0);
    }
    return hasTranslucent;
}

int Sdl3RenderDevice::DrawNativeWorld(SDL_GPUCommandBuffer *cmd, const float *view, const float *projection,
                                      SDL_GPUTexture *colorTexture, SDL_GPUTexture *depthTexture,
                                      u32 targetWidth, u32 targetHeight, bool stereoEye, bool firstPersonEye)
{
    const char *mask=SDL_getenv("SDW_VR_FIRSTPERSON_HIDE_HEAD");
    const bool hideHead=firstPersonEye && mask && mask[0]=='1';
    SDL_GPUColorTargetInfo color;
    SDL_GPUDepthStencilTargetInfo depthTarget;
    SDL_GPURenderPass *pass;
    SDL_GPUBufferBinding vb, ib;
    SDL_GPUViewport viewport;
    float mvp[16];
    const int nativeSky = SDL_getenv("SDW_VR_NATIVE_SKY") &&
                          SDL_getenv("SDW_VR_NATIVE_SKY")[0] == '1';
    const int skyCoverageFallback = nativeSky;
    if (!nativeWorldReady)
        return 1;
    const bool textured = nativeWorldMaterialsReady && nativeWorld3dVertexBuffer &&
                          SDL_getenv("SDW_VR_NATIVE_WORLD_TEXTURES") &&
                          SDL_getenv("SDW_VR_NATIVE_WORLD_TEXTURES")[0] == '1';
    if (textured && !singleWorld.vr3dPipeline)
        return 0;
    if ((!nativeWorldVertexBuffer || !nativeWorldIndexBuffer) && !nativeDynamicVertexCount)
        return 0;
    if (skyCoverageFallback && !PrepareVrSkyGradient(cmd, view, projection))
        return 0;
    const bool multisample = stereoEye && textured && !referenceCubeEnabled &&
                             PrepareWorldMsaa(targetWidth, targetHeight);
    const WorldPipelines &pipes = multisample ? msaaWorld : singleWorld;
    SDL_zero(color);
    color.texture = multisample ? worldColor : colorTexture;
    color.resolve_texture = multisample ? colorTexture : nullptr;
    color.load_op = SDL_GPU_LOADOP_CLEAR;
    color.store_op = multisample ? SDL_GPU_STOREOP_RESOLVE : SDL_GPU_STOREOP_STORE;
    color.clear_color.r = 0.02f; color.clear_color.g = 0.02f; color.clear_color.b = 0.04f; color.clear_color.a = 1.0f;
    SDL_zero(depthTarget);
    depthTarget.texture = multisample ? worldDepth : depthTexture;
    depthTarget.load_op = SDL_GPU_LOADOP_CLEAR;
    depthTarget.clear_depth = Sdl3_VrNativeDepthClearValue();
    depthTarget.store_op = SDL_GPU_STOREOP_DONT_CARE;
    depthTarget.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE;
    depthTarget.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
    pass = SDL_BeginGPURenderPass(cmd, &color, 1, &depthTarget);
    if (!pass)
        return 0;
    viewport.x = 0; viewport.y = 0; viewport.w = (float)targetWidth; viewport.h = (float)targetHeight;
    viewport.min_depth = 0; viewport.max_depth = 1;
    SDL_SetGPUViewport(pass, &viewport);
    if (skyCoverageFallback)
        DrawVrSkyGradient(cmd, pass, pipes);
    if (textured) {
        SDL_GPUBufferBinding materialBinding = {nativeWorld3dVertexBuffer, 0};
        SDL_BindGPUGraphicsPipeline(pass, pipes.vr3dPipeline);
        SDL_BindGPUVertexBuffers(pass, 0, &materialBinding, 1);
        Sdl3_MatMul(view, projection, mvp);
        SDL_PushGPUVertexUniformData(cmd, 0, mvp, sizeof(mvp));
        if (nativeSky) {
            float skyView[16];
            SDL_memcpy(skyView, view, sizeof(skyView));
            skyView[12] = skyView[13] = skyView[14] = 0.0f;
            Sdl3_MatMul(skyView, projection, mvp);
            SDL_PushGPUVertexUniformData(cmd, 0, mvp, sizeof(mvp));
            for (u32 batch = 0; batch < nativeWorldBatchCount; batch++) {
                SDL_GPUTextureSamplerBinding sampler;
                Sdl3PsParams ps;
                if (!(nativeWorldBatches[batch].batchFlags & VR_TRIANGLE_SKY))
                    continue;
                SDL_BindGPUGraphicsPipeline(pass, pipes.vr3dSkyPipeline);
                sampler.texture = white.gpu;
                sampler.sampler = pointSampler;
                SDL_BindGPUFragmentSamplers(pass, 0, &sampler, 1);
                SDL_zero(ps);
                SDL_PushGPUFragmentUniformData(cmd, 0, &ps, sizeof(ps));
                SDL_DrawGPUPrimitives(pass, nativeWorldBatches[batch].vertexCount, 1,
                                      nativeWorldBatches[batch].firstVertex, 0);
            }
            Sdl3_MatMul(view, projection, mvp);
            SDL_PushGPUVertexUniformData(cmd, 0, mvp, sizeof(mvp));
        }
        auto drawWorldBatch = [&](const Sdl3NativeWorldBatch &batch, bool translucent) {
            SDL_GPUTextureSamplerBinding sampler;
            Sdl3PsParams ps;
            const bool culledCutout = !translucent && pipes.vr3dCulledCutoutPipeline &&
                                      (batch.batchFlags & VR_TRIANGLE_CULLED_CUTOUT);
            const bool cutout = !translucent &&
                (culledCutout || (batch.batchFlags & (VR_TRIANGLE_HUB_DOOR2_CUTOUT | VR_TRIANGLE_LEVEL2_FOLIAGE_CUTOUT)) ||
                 Sdl3_VrSpriteCutoutPage(batch.texturePage));
            Sdl3Texture *texture = (Sdl3Texture *)VR_GetTexturePageSurface(batch.texturePage);
            if (!texture)
                texture = &white;
            SDL_GPUGraphicsPipeline *pipeline = pipes.vr3dPipeline;
            if (culledCutout)
                pipeline = pipes.vr3dCulledCutoutPipeline;
            else if (cutout)
                pipeline = pipes.vr3dCutoutPipeline;
            if (translucent)
                pipeline = (batch.batchFlags & VR_TRIANGLE_WORLD_ADD) ? pipes.vr3dAddPipeline : pipes.vr3dAlphaPipeline;
            if ((batch.batchFlags & VR_TRIANGLE_WORLD_CULLED_ADD) && pipes.vr3dCulledAddPipeline)
                pipeline = pipes.vr3dCulledAddPipeline;
            // These particles are single quads, with no duplicated reverse faces to cull.
            if ((batch.batchFlags & VR_TRIANGLE_WORLD_SORTED_ALPHA) &&
                !(batch.batchFlags & (VR_TRIANGLE_SNOW_FOOTPRINT | VR_TRIANGLE_PERFUME_SMOKE)) && pipes.vr3dCulledAlphaPipeline)
                pipeline = pipes.vr3dCulledAlphaPipeline;
            SDL_BindGPUGraphicsPipeline(pass, pipeline);
            sampler.texture = texture->gpu;
            sampler.sampler = translucent && g_textureFilterMode != 0 ? linearSampler : pointSampler;
            SDL_BindGPUFragmentSamplers(pass, 0, &sampler, 1);
            SDL_zero(ps);
            ps.mode[0] = texture == &white ? 0.0f : (batch.batchFlags & VR_TRIANGLE_MINE_RING ? 2.0f : 1.0f);
            ps.mode[1] = cutout ? 1.0f : 0.0f;
            SDL_PushGPUFragmentUniformData(cmd, 0, &ps, sizeof(ps));
            SDL_DrawGPUPrimitives(pass, batch.vertexCount, 1, batch.firstVertex, 0);
        };
        const u32 translucentFlags = VR_TRIANGLE_HUB_DOOR2_ALPHA | VR_TRIANGLE_WORLD_ADD |
                                     VR_TRIANGLE_WORLD_SORTED_ALPHA;
        u32 firstTranslucent = nativeWorldBatchCount;
        for (u32 batch = 0; batch < nativeWorldBatchCount; ++batch) {
            const auto &entry = nativeWorldBatches[batch];
            if (entry.batchFlags & VR_TRIANGLE_SKY)
                continue;
            if (entry.batchFlags & translucentFlags) {
                if (firstTranslucent == nativeWorldBatchCount)
                    firstTranslucent = batch;
                continue;
            }
            drawWorldBatch(entry, false);
        }
        if (referenceCubeEnabled)
            DrawReferenceCube(cmd, pass);
        const bool dynamicTranslucent = DrawNativeDynamic(cmd, pass, view, projection, pipes, hideHead, true);
        if (firstTranslucent < nativeWorldBatchCount || dynamicTranslucent) {
            // These strips must blend over the depth-tested scene, including
            // opaque dynamic objects, without adding their quad depth to it.
            SDL_PushGPUVertexUniformData(cmd, 0, mvp, sizeof(mvp));
            struct TranslucentFace {
                float eyeZ;
                bool dynamic;
                Sdl3NativeWorldBatch draw;
            };
            std::vector<TranslucentFace> sortedFaces;
            SDL_GPUBufferBinding dynamicBinding = {nativeDynamicVertexBuffer, 0};
            auto drawTranslucent = [&](const Sdl3NativeWorldBatch *batches, u32 start, u32 count,
                                       const Sdl3Vr3dVertex *vertices, bool dynamic) {
                SDL_BindGPUVertexBuffers(pass, 0, dynamic ? &dynamicBinding : &materialBinding, 1);
                for (u32 batch = start; batch < count; ++batch) {
                    const auto &entry = batches[batch];
                    if (dynamic && hideHead && (entry.batchFlags & VR_TRIANGLE_FIRSTPERSON_RALPH_HEAD))
                        continue;
                    if (entry.batchFlags & (VR_TRIANGLE_WORLD_SORTED_ALPHA | VR_TRIANGLE_CAMPAIGN_SORTED)) {
                        for (u32 first = entry.firstVertex; first < entry.firstVertex + entry.vertexCount; first += 3) {
                            const auto *v = vertices + first;
                            const float eyeZ = view[2] * (v[0].x + v[1].x + v[2].x) +
                                               view[6] * (v[0].y + v[1].y + v[2].y) +
                                               view[10] * (v[0].z + v[1].z + v[2].z);
                            sortedFaces.push_back({eyeZ, dynamic, {first, 3, entry.texturePage, entry.batchFlags}});
                        }
                    } else if (entry.batchFlags & translucentFlags) {
                        drawWorldBatch(entry, true);
                    }
                }
            };
            drawTranslucent(nativeWorldBatches, firstTranslucent, nativeWorldBatchCount, nativeWorld3dVertices, false);
            if (dynamicTranslucent)
                drawTranslucent(nativeDynamicBatches, 0, nativeDynamicBatchCount, nativeDynamicVertices, true);
            // View-space forward is negative Z. The common translation and
            // divisor do not affect the back-to-front order for this eye.
            std::sort(sortedFaces.begin(), sortedFaces.end(), [](const TranslucentFace &a, const TranslucentFace &b) {
                if (a.eyeZ != b.eyeZ)
                    return a.eyeZ < b.eyeZ;
                if (a.dynamic != b.dynamic)
                    return !a.dynamic;
                return a.draw.firstVertex < b.draw.firstVertex;
            });
            bool dynamicBound = dynamicTranslucent;
            for (size_t i = 0; i < sortedFaces.size();) {
                const auto &face = sortedFaces[i++];
                auto draw = face.draw;
                // Merge adjacent vertices only when their sorted order is already GPU buffer order.
                for (; i < sortedFaces.size(); ++i) {
                    const auto &next = sortedFaces[i];
                    if (next.dynamic != face.dynamic || next.draw.texturePage != draw.texturePage ||
                        next.draw.batchFlags != draw.batchFlags || next.draw.firstVertex != draw.firstVertex + draw.vertexCount)
                        break;
                    draw.vertexCount += next.draw.vertexCount;
                }
                if (face.dynamic != dynamicBound) {
                    dynamicBound = face.dynamic;
                    SDL_BindGPUVertexBuffers(pass, 0, dynamicBound ? &dynamicBinding : &materialBinding, 1);
                }
                drawWorldBatch(draw, true);
            }
        }
        SDL_EndGPURenderPass(pass);
#ifdef SDW_QUEST_GAMEPLAY
        if (stereoEye) {
            static unsigned passes;
            if (++passes == 2 || passes % 288 == 0)
                SDL_Log("Q007 world passes=%u samples=%d size=%ux%u", passes,
                        multisample ? 1 << (int)worldSamples : 1, targetWidth, targetHeight);
        }
#endif
        return 1;
    }
    if (nativeWorldVertexBuffer && nativeWorldIndexBuffer && referenceCubePipeline) {
        SDL_BindGPUGraphicsPipeline(pass, referenceCubePipeline);
        vb.buffer = nativeWorldVertexBuffer; vb.offset = 0;
        ib.buffer = nativeWorldIndexBuffer; ib.offset = 0;
        SDL_BindGPUVertexBuffers(pass, 0, &vb, 1);
        SDL_BindGPUIndexBuffer(pass, &ib, SDL_GPU_INDEXELEMENTSIZE_32BIT);
        Sdl3_MatMul(view, projection, mvp);
        SDL_PushGPUVertexUniformData(cmd, 0, mvp, sizeof(mvp));
        SDL_DrawGPUIndexedPrimitives(pass, nativeWorldIndexCount, 1, 0, 0, 0);
    }
    DrawNativeDynamic(cmd, pass, view, projection, pipes, hideHead);
    if (referenceCubeEnabled)
        DrawReferenceCube(cmd, pass);
    SDL_EndGPURenderPass(pass);
    return 1;
}
#endif

void Sdl3RenderDevice::ReleaseTargets()
{
    int i;
    for (i = 0; i < 2; i++) {
        if (frames[i])
            SDL_ReleaseGPUTexture(gpu, frames[i]);
        frames[i] = 0;
        if (msaaFrames[i])
            SDL_ReleaseGPUTexture(gpu, msaaFrames[i]);
        msaaFrames[i] = 0;
    }
    if (depth)
        SDL_ReleaseGPUTexture(gpu, depth);
    depth = 0;
}

/* The frames, the depth buffer and (with anti-aliasing) the multisampled frames, at the screen percent and sample count
 * the options name now. The game keeps drawing at the window's size (width x height): its vertices are turned into clip
 * space with that size, so a smaller GPU frame just rasterizes the same picture with fewer pixels. */
int Sdl3RenderDevice::CreateTargets()
{
    SDL_GPUTextureCreateInfo tex;
    int i;

    appliedScale = Sdl3_RenderScale();
    gpuWidth = Sdl3_ScaledSize(width);
    gpuHeight = Sdl3_ScaledSize(height);
#ifdef SDW_ENABLE_VR
    depthFormat = vrMode ? (SDL_GPUTextureFormat)VR_GetDepthFormat() : SDL_GPU_TEXTUREFORMAT_D16_UNORM;
#else
    depthFormat = SDL_GPU_TEXTUREFORMAT_D16_UNORM;
#endif
    sampleCount = Sdl3_PickSampleCount(gpu, g_options.msaa, depthFormat);
    /* g_options.msaa stays what was asked for: the menu shows a choice this GPU cannot do as unsupported, and what runs is
     * the best supported sample count up to it */
    appliedMsaa = g_options.msaa < 2 ? 0 : g_options.msaa;

    /* the frames: RGBA8 (the original's were 16-bit), a sampler source for the scaled blit into the window */
    SDL_zero(tex);
    tex.type = SDL_GPU_TEXTURETYPE_2D;
    tex.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    tex.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
    tex.width = gpuWidth;
    tex.height = gpuHeight;
    tex.layer_count_or_depth = 1;
    tex.num_levels = 1;
    for (i = 0; i < 2; i++)
        if (!(frames[i] = SDL_CreateGPUTexture(gpu, &tex))) {
            ReleaseTargets();
            return 0;
        }
    tex.format = depthFormat;
    tex.usage = SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET;
    tex.sample_count = sampleCount; /* the depth buffer must match the colour target's sample count */
    if (!(depth = SDL_CreateGPUTexture(gpu, &tex))) {
        ReleaseTargets();
        return 0;
    }
    if (sampleCount != SDL_GPU_SAMPLECOUNT_1) {
        /* the multisampled colour frames: one per frame, as frames[] are, each resolved into its frames[] texture */
        tex.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
        tex.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
        for (i = 0; i < 2; i++)
            if (!(msaaFrames[i] = SDL_CreateGPUTexture(gpu, &tex))) {
                ReleaseTargets();
                return 0;
            }
    }
    SDL_Log("SheepD3D: window %ux%u, rendering at %ux%u (%d%%), MSAA %dx", (unsigned)width, (unsigned)height,
            (unsigned)gpuWidth, (unsigned)gpuHeight, appliedScale, sampleCount == SDL_GPU_SAMPLECOUNT_1 ? 0 : 1 << (int)sampleCount);
    return 1;
}

/* Called at the end of every Present, when no frame is half drawn: if the screen percent or the anti-aliasing changed
 * (the in-game rows), makes the targets again and clears both frames black, as the first Clear of Init does. The
 * pipelines are made again too: the sample count is part of them. */
void Sdl3RenderDevice::ApplyRenderSettings()
{
    int wantedMsaa = g_options.msaa < 2 ? 0 : g_options.msaa;
    int previousScale = appliedScale, previousMsaa = appliedMsaa;
    int i;

    if (Sdl3_RenderScale() == appliedScale && wantedMsaa == appliedMsaa)
        return;
    /* a choice that runs as the sample count already running (an unsupported one, replaced by a supported one) needs no new targets */
    if (Sdl3_RenderScale() == appliedScale && Sdl3_BestSampleCount(g_msaaSupportMask, wantedMsaa) == sampleCount) {
        appliedMsaa = wantedMsaa;
        return;
    }
    SDL_WaitForGPUIdle(gpu);
    ReleaseTargets();
    for (i = 0; i < PK_COUNT; i++) {
        if (pipelines[i])
            SDL_ReleaseGPUGraphicsPipeline(gpu, pipelines[i]);
        pipelines[i] = 0;
    }
    if (!CreateTargets()) {
        /* e.g. out of video memory: go back to what worked */
        SDL_Log("SheepD3D: the new render settings failed (%s), going back", SDL_GetError());
        g_options.renderScale = previousScale;
        g_options.msaa = previousMsaa;
        if (!CreateTargets())
            SDL_Log("SheepD3D: the previous render settings failed too (%s)", SDL_GetError());
    }
    clearColor = clearDepth = 1;
    Flush();
    current ^= 1;
    clearColor = clearDepth = 1;
    Flush();
    current ^= 1;
}

Sdl3RenderDevice::~Sdl3RenderDevice()
{
    int i;
    if (commands)
        SDL_CancelGPUCommandBuffer(commands);
    SDL_WaitForGPUIdle(gpu);
    for (i = 0; i < PK_COUNT; i++)
        if (pipelines[i])
            SDL_ReleaseGPUGraphicsPipeline(gpu, pipelines[i]);
    if (vertexShader)
        SDL_ReleaseGPUShader(gpu, vertexShader);
    if (pixelShader)
        SDL_ReleaseGPUShader(gpu, pixelShader);
    if (pointSampler)
        SDL_ReleaseGPUSampler(gpu, pointSampler);
    if (linearSampler)
        SDL_ReleaseGPUSampler(gpu, linearSampler);
    for (i = 0; i < 2; i++)
        if (frames[i])
            SDL_ReleaseGPUTexture(gpu, frames[i]);
    for (i = 0; i < 2; i++)
        if (msaaFrames[i])
            SDL_ReleaseGPUTexture(gpu, msaaFrames[i]);
    if (depth)
        SDL_ReleaseGPUTexture(gpu, depth);
    if (white.gpu)
        SDL_ReleaseGPUTexture(gpu, white.gpu);
    SDL_free(white.pixels);
#ifdef SDW_ENABLE_VR
    VR_TitleMenu_SetLogoReady(false);
    if (menuTexture) SDL_ReleaseGPUTexture(gpu, menuTexture);
    if (titleLogo)
        SDL_ReleaseGPUTexture(gpu, titleLogo);
#endif
    if (font.gpu)
        SDL_ReleaseGPUTexture(gpu, font.gpu);
    SDL_free(font.pixels);
    if (vertexBuffer)
        SDL_ReleaseGPUBuffer(gpu, vertexBuffer);
    if (transfer)
        SDL_ReleaseGPUTransferBuffer(gpu, transfer);
    SDL_free(vertices);
    SDL_free(sourceVertices);
#ifdef SDW_ENABLE_VR
    for (i = 0; i < vertexBufferCount; i++)
        vertexBuffers[i]->owner = 0;
    SDL_free(vertexBuffers);
    SDL_free(vr3dVertices);
#endif
    SDL_free(draws);
#ifdef SDW_ENABLE_VR
    if (referenceCubePipeline)
        SDL_ReleaseGPUGraphicsPipeline(gpu, referenceCubePipeline);
    if (referenceCubeVertexShader)
        SDL_ReleaseGPUShader(gpu, referenceCubeVertexShader);
    if (referenceCubePixelShader)
        SDL_ReleaseGPUShader(gpu, referenceCubePixelShader);
    if (referenceCubeVertexBuffer)
        SDL_ReleaseGPUBuffer(gpu, referenceCubeVertexBuffer);
    if (referenceCubeIndexBuffer)
        SDL_ReleaseGPUBuffer(gpu, referenceCubeIndexBuffer);
    if (nativeWorldVertexBuffer)
        SDL_ReleaseGPUBuffer(gpu, nativeWorldVertexBuffer);
    if (nativeWorldIndexBuffer)
        SDL_ReleaseGPUBuffer(gpu, nativeWorldIndexBuffer);
    if (nativeWorld3dVertexBuffer)
        SDL_ReleaseGPUBuffer(gpu, nativeWorld3dVertexBuffer);
    if (nativeDynamicVertexBuffer)
        SDL_ReleaseGPUBuffer(gpu, nativeDynamicVertexBuffer);
    SDL_free(nativeWorld3dVertices);
    SDL_free(nativeWorldBatches);
    SDL_free(nativeDynamicVertices);
    SDL_free(nativeDynamicBatches);
    SDL_free(nativeDynamicTriangles);
    ReleaseWorldMsaa();
    ReleaseWorldPipelines(msaaWorld);
    ReleaseWorldPipelines(singleWorld);
    if (vr3dVertexShader)
        SDL_ReleaseGPUShader(gpu, vr3dVertexShader);
    if (vr3dVertexBuffer)
        SDL_ReleaseGPUBuffer(gpu, vr3dVertexBuffer);
    ReleaseVrSkyGradientResources();
    if (vrPausePanelPipeline)
        SDL_ReleaseGPUGraphicsPipeline(gpu, vrPausePanelPipeline);
    if (vrPolishPipeline)
        SDL_ReleaseGPUGraphicsPipeline(gpu, vrPolishPipeline);
    if (vrGadgetPanelPipeline)
        SDL_ReleaseGPUGraphicsPipeline(gpu, vrGadgetPanelPipeline);
    if (vrReadingOpaquePipeline)
        SDL_ReleaseGPUGraphicsPipeline(gpu, vrReadingOpaquePipeline);
    if (vrDefuseAddPipeline)
        SDL_ReleaseGPUGraphicsPipeline(gpu, vrDefuseAddPipeline);
    if (vrCompositionPipeline)
        SDL_ReleaseGPUGraphicsPipeline(gpu, vrCompositionPipeline);
    if (vrDesktopMirrorPipeline)
        SDL_ReleaseGPUGraphicsPipeline(gpu, vrDesktopMirrorPipeline);
    if (vrCompositionVertexBuffer)
        SDL_ReleaseGPUBuffer(gpu, vrCompositionVertexBuffer);
    if (vrCompositionTransfer)
        SDL_ReleaseGPUTransferBuffer(gpu, vrCompositionTransfer);
    if (vrPausePanelVertexBuffer)
        SDL_ReleaseGPUBuffer(gpu, vrPausePanelVertexBuffer);
    if (vrPausePanelTransfer)
        SDL_ReleaseGPUTransferBuffer(gpu, vrPausePanelTransfer);
    if (vrCinematicTexture)
        SDL_ReleaseGPUTexture(gpu, vrCinematicTexture);
    if (vrCinematicDepth)
        SDL_ReleaseGPUTexture(gpu, vrCinematicDepth);
    if (vrCinematicVertexBuffer)
        SDL_ReleaseGPUBuffer(gpu, vrCinematicVertexBuffer);
    if (vrCinematicTransfer)
        SDL_ReleaseGPUTransferBuffer(gpu, vrCinematicTransfer);
    if (vrCinematicReadback)
        SDL_ReleaseGPUTransferBuffer(gpu, vrCinematicReadback);
    for (u32 captureIndex = 0; captureIndex < vrCinematicPassCaptureCount; captureIndex++)
        if (vrCinematicPassCaptures[captureIndex].readback)
            SDL_ReleaseGPUTransferBuffer(gpu, vrCinematicPassCaptures[captureIndex].readback);
    SDL_free(stereoVertices);
    SDL_free(stereoSourceVertices);
    SDL_free(stereoVr3dVertices);
    SDL_free(vrPausePanelVertices);
    SDL_free(stereoDraws);
#endif
    /* the game's textures still alive (the menu noise is deleted after the device) are left to the device */
    SDL_free(textures);
#ifdef SDW_QUEST_XR
    if (vrMode) {
#ifdef SDW_ENABLE_VR
        VR_GameShutdown();
#endif
        SDL_DestroyGPUDevice(gpu);
        return;
    }
    if (QuestPanelEnabled()) {
        QuestShutdown();
        return;
    }
#endif
    SDL_ReleaseWindowFromGPUDevice(gpu, window); /* the window itself is the platform layer's */
    SDL_DestroyGPUDevice(gpu);
}

u32 Sdl3VertexBuffer::Release()
{
#ifdef SDW_ENABLE_VR
    if (owner)
        owner->UnregisterVertexBuffer(this);
#endif
    delete this;
    return 0;
}

#ifdef SDW_ENABLE_VR
void Sdl3RenderDevice::RegisterVertexBuffer(Sdl3VertexBuffer *buffer)
{
    if (vertexBufferCount == vertexBufferCapacity) {
        u32 capacity = vertexBufferCapacity ? vertexBufferCapacity * 2 : 64;
        Sdl3VertexBuffer **grown = (Sdl3VertexBuffer **)SDL_realloc(vertexBuffers, capacity * sizeof(*vertexBuffers));
        if (!grown)
            return;
        vertexBuffers = grown;
        vertexBufferCapacity = capacity;
    }
    vertexBuffers[vertexBufferCount++] = buffer;
}

void Sdl3RenderDevice::UnregisterVertexBuffer(Sdl3VertexBuffer *buffer)
{
    u32 i;
    for (i = 0; i < vertexBufferCount; i++)
        if (vertexBuffers[i] == buffer) {
            vertexBuffers[i] = vertexBuffers[--vertexBufferCount];
            return;
        }
}

Sdl3SourceVertex *Sdl3RenderDevice::ProcessedSource(const void *bufferData, u32 index)
{
    u32 i;
    const u8 *p = (const u8 *)bufferData;
    for (i = 0; i < vertexBufferCount; i++)
        if (vertexBuffers[i]->vrSource && p >= vertexBuffers[i]->data &&
            p < vertexBuffers[i]->data + vertexBuffers[i]->count * vertexBuffers[i]->layout.stride) {
            u32 offset = (u32)(p - vertexBuffers[i]->data);
            if (vertexBuffers[i]->layout.stride && offset % vertexBuffers[i]->layout.stride == 0) {
                u32 base = offset / vertexBuffers[i]->layout.stride;
                if (base + index < vertexBuffers[i]->count)
                    return vertexBuffers[i]->vrSource + base + index;
            }
        }
    return 0;
}
#endif

SDL_GPUCommandBuffer *Sdl3RenderDevice::Commands()
{
    if (!commands)
        commands = SDL_AcquireGPUCommandBuffer(gpu);
    return commands;
}

int Sdl3RenderDevice::TrackTexture(Sdl3Texture *t)
{
    if (textureCount == textureCapacity) {
        u32 capacity = textureCapacity ? textureCapacity * 2 : 256;
        Sdl3Texture **grown = (Sdl3Texture **)SDL_realloc(textures, capacity * sizeof(*textures));
        if (!grown)
            return 0;
        textures = grown;
        textureCapacity = capacity;
    }
    textures[textureCount++] = t;
    return 1;
}

void Sdl3RenderDevice::UntrackTexture(Sdl3Texture *t)
{
    u32 i;
    for (i = 0; i < textureCount; i++)
        if (textures[i] == t) {
            textures[i] = textures[--textureCount];
            return;
        }
}

/* ---- state: Render_SetStateFlags / ClearStateFlags, as the original sets Direct3D's (src/app/d3dapp_inlines.h) ---- */
void Sdl3RenderDevice::SetStateFlags(u32 flags)
{
    if (flags & RSF_BLEND_ALPHA) {
        state.blend = 1;
        state.srcBlend = D3D_BLEND_INVSRCALPHA;
        state.dstBlend = D3D_BLEND_SRCALPHA;
    }
    if (flags & RSF_BLEND_ADD) {
        state.blend = 1;
        state.srcBlend = D3D_BLEND_INVSRCALPHA;
        state.dstBlend = D3D_BLEND_ONE;
    }
    if (flags & RSF_BLEND_SUB) {
        state.blend = 1;
        state.srcBlend = D3D_BLEND_ONE;
        state.dstBlend = D3D_BLEND_ONE;
        state.subtract = 1;
    }
    if (flags & RSF_ALPHATEST)
        state.alphaTest = 1;
    if (flags & RSF_SPECULAR)
        state.specular = 1;
    if (flags & RSF_CULL_CW)
        state.cull = D3D_CULL_CW;
    if (flags & RSF_CULL_CCW)
        state.cull = D3D_CULL_CCW;
    if (flags & RSF_ZTEST)
        state.zEnable = 1;
    /* the original turns z testing on only when setting the z write state fails, which it does not */
    if (flags & RSF_ZWRITE_ON)
        state.zWrite = 1;
    if (flags & RSF_ZWRITE_OFF)
        state.zWrite = 0;
    state.textured = (flags & RSF_TEXTURED) ? 2 : 0; /* ColorFix: MODULATE2X; else SELECTARG1 DIFFUSE */
    if (flags & RSF_FILTER_LINEAR)
        state.linear = 1;
    if (flags & RSF_FOG)
        state.fog = 1;
    /* RSF_ANTIALIAS, CLIPPLANE (no effect on pre-transformed vertices), DITHER, LIGHTING, COLORVERTEX: nothing to do */
}

void Sdl3RenderDevice::ClearStateFlags(u32 flags)
{
    if ((flags & RSF_BLEND_ALPHA) || (flags & RSF_BLEND_ADD))
        state.blend = 0;
    if (flags & RSF_BLEND_SUB)
        state.blend = state.subtract = 0;
    if (flags & RSF_ALPHATEST)
        state.alphaTest = 0;
    if (flags & RSF_SPECULAR)
        state.specular = 0;
    if ((flags & RSF_CULL_CW) || (flags & RSF_CULL_CCW))
        state.cull = D3D_CULL_NONE;
    if (flags & RSF_ZTEST)
        state.zEnable = 0;
    if (flags & RSF_ZWRITE_ON)
        state.zWrite = 0;
    if (flags & RSF_ZWRITE_OFF)
        state.zWrite = 1;
    if (flags & RSF_TEXTURED)
        state.textured = 0; /* COLOROP DISABLE: the diffuse colour */
    if (flags & RSF_FILTER_LINEAR)
        state.linear = 0;
    if (flags & RSF_FOG)
        state.fog = 0;
}

long Sdl3RenderDevice::SetTransform(u32 which, void *matrix)
{
    if (which < RD_TRANSFORM_WORLD || which > RD_TRANSFORM_PROJECTION)
        return SDL3_E_FAIL;
    SDL_memcpy(matrices[which - RD_TRANSFORM_WORLD], matrix, sizeof(matrices[0]));
    combinedValid = 0;
    return 0;
}

const float *Sdl3RenderDevice::Combined()
{
    if (!combinedValid) {
        float worldView[16];
        Sdl3_MatMul(matrices[0], matrices[1], worldView);
        Sdl3_MatMul(worldView, matrices[2], combined);
        combinedValid = 1;
    }
    return combined;
}

long Sdl3VertexBuffer::ProcessVertices(u32 op, u32 dstIndex, u32 n, RdVertexBuffer *srcBuffer, u32 srcIndex,
                                       RenderDevice *device, u32 flags)
{
    Sdl3VertexBuffer *src = (Sdl3VertexBuffer *)srcBuffer;
    Sdl3RenderDevice *dev = (Sdl3RenderDevice *)device;
    const float *m;
    u32 i;
    (void)op; /* RD_VOP_TRANSFORM: the game never asks for lighting or clipping */
    if (!layout.transformed || src->layout.transformed || dstIndex + n > count || srcIndex + n > src->count)
        return SDL3_E_FAIL;
    m = dev->Combined();
    for (i = 0; i < n; i++) {
        const u8 *in = src->data + (srcIndex + i) * src->layout.stride;
        u8 *out = data + (dstIndex + i) * layout.stride;
        Sdl3_Transform(m, (const float *)in, dev->Width(), dev->Height(), (float *)out);
        if (!(flags & RD_PV_DONOTCOPYDATA)) {
            if (layout.diffuse >= 0 && src->layout.diffuse >= 0)
                SDL_memcpy(out + layout.diffuse, in + src->layout.diffuse, 4);
            if (layout.specular >= 0 && src->layout.specular >= 0)
                SDL_memcpy(out + layout.specular, in + src->layout.specular, 4);
            if (layout.tex >= 0 && src->layout.tex >= 0)
                SDL_memcpy(out + layout.tex, in + src->layout.tex, 8);
        }
#ifdef SDW_ENABLE_VR
        if (vrSource) {
            Sdl3SourceVertex *saved = vrSource + dstIndex + i;
            saved->x = ((const float *)in)[0];
            saved->y = ((const float *)in)[1];
            saved->z = ((const float *)in)[2];
            SDL_memcpy(saved->world, dev->WorldMatrix(), sizeof(saved->world));
            saved->valid = 1;
        }
#endif
    }
#ifdef SDW_ENABLE_VR
    if (vrSource)
        dev->NoteProcessedRange();
#endif
    return 0;
}

/* ---- draws ---- */
Sdl3Vertex *Sdl3RenderDevice::AllocVertices(u32 n)
{
    if (vertexCount + n > vertexCapacity) {
        u32 capacity = vertexCapacity ? vertexCapacity : 16384;
        Sdl3Vertex *grown;
        Sdl3SourceVertex *sourceGrown;
#ifdef SDW_ENABLE_VR
        Sdl3Vr3dVertex *vr3dGrown;
#endif
        while (capacity < vertexCount + n)
            capacity *= 2;
        grown = (Sdl3Vertex *)SDL_realloc(vertices, capacity * sizeof(Sdl3Vertex));
        if (!grown)
            return 0;
        sourceGrown = (Sdl3SourceVertex *)SDL_realloc(sourceVertices, capacity * sizeof(Sdl3SourceVertex));
        if (!sourceGrown)
            return 0;
        vertices = grown;
        sourceVertices = sourceGrown;
#ifdef SDW_ENABLE_VR
        vr3dGrown = (Sdl3Vr3dVertex *)SDL_realloc(vr3dVertices, capacity * sizeof(Sdl3Vr3dVertex));
        if (!vr3dGrown)
            return 0;
        vr3dVertices = vr3dGrown;
#endif
        vertexCapacity = capacity;
    }
    return vertices + vertexCount;
}

long Sdl3RenderDevice::DrawPrimitive(u32 primitive, u32 fvf, void *data, u32 count, u32 flags)
{
    Sdl3Fvf layout;
    Sdl3Vertex *out;
    const u8 *in = (const u8 *)data;
    u32 i, kept = 0, key;
    int lines = primitive == RD_PRIM_LINELIST;
    Sdl3Draw *last;
    Sdl3Texture *texture;
    Sdl3PsParams ps;
#ifdef SDW_ENABLE_VR
    int vrNative = g_options.vr && Sdl3_Vr3dEnabled() && !s_historicalPanelCapture;
#endif
    (void)flags;

    if (!lines && primitive != RD_PRIM_TRIANGLELIST)
        return SDL3_E_FAIL; /* the game draws nothing else */
    count -= count % (lines ? 2 : 3);
    if (!count)
        return 0;
    Sdl3_ParseFvf(fvf, &layout);
    if (!(out = AllocVertices(count)))
        return SDL3_E_FAIL;
    for (i = 0; i < count; i++, in += layout.stride) {
        Sdl3Vertex *v = out + kept + i % (lines ? 2 : 3);
        Sdl3SourceVertex *source = sourceVertices + (v - vertices);
        if (layout.transformed) {
            SDL_memcpy(&v->x, in, 16);
#ifdef SDW_ENABLE_VR
            {
                Sdl3SourceVertex *processed = vrNative ? ProcessedSource(data, i) : 0;
                if (processed && processed->valid)
                    *source = *processed;
                else {
                    source->valid = 0;
                    vrNative = 0;
                }
            }
#else
            source->valid = 0;
#endif
        } else {
            source->x = ((const float *)in)[0];
            source->y = ((const float *)in)[1];
            source->z = ((const float *)in)[2];
            SDL_memcpy(source->world, matrices[0], sizeof(source->world));
            source->valid = 1;
            Sdl3_Transform(Combined(), (const float *)in, (float)width, (float)height, &v->x);
        }
        v->diffuse = layout.diffuse >= 0 ? *(const u32 *)(in + layout.diffuse) : 0xffffffff;
        v->specular = layout.specular >= 0 ? *(const u32 *)(in + layout.specular) : 0xff000000;
        if (layout.tex >= 0) {
            v->u = ((const float *)(in + layout.tex))[0];
            v->v = ((const float *)(in + layout.tex))[1];
        } else {
            v->u = v->v = 0.0f;
        }
#ifdef SDW_ENABLE_VR
        vr3dVertices[v - vertices].x = source->x;
        vr3dVertices[v - vertices].y = source->y;
        vr3dVertices[v - vertices].z = source->z;
        vr3dVertices[v - vertices].diffuse = v->diffuse;
        vr3dVertices[v - vertices].specular = v->specular;
        vr3dVertices[v - vertices].u = v->u;
        vr3dVertices[v - vertices].v = v->v;
#endif
        if (lines) {
            if (i % 2 == 1)
                kept += 2;
        } else if (i % 3 == 2) {
            /* Direct3D's culling: the winding on the screen (y down), CW = positive area; a triangle reaching behind
             * the eye (rhw <= 0) has no meaningful screen winding and is left to the clipper */
            /* A single screen-space cull test is not valid for both XR eyes.
             * Keep every untransformed world triangle in VR and let the GPU
             * clip/depth pipeline decide visibility after per-eye projection. */
#ifdef SDW_ENABLE_VR
            if (g_options.vr && vrNative && sourceVertices[out + kept - vertices].valid &&
                sourceVertices[out + kept + 1 - vertices].valid && sourceVertices[out + kept + 2 - vertices].valid) {
                kept += 3;
            } else
#endif
            {
                Sdl3Vertex *t = out + kept;
                float area = (t[1].x - t[0].x) * (t[2].y - t[0].y) - (t[2].x - t[0].x) * (t[1].y - t[0].y);
                int behind = t[0].rhw <= 0.0f || t[1].rhw <= 0.0f || t[2].rhw <= 0.0f;
                if (behind ||
                    (!(state.cull == D3D_CULL_CW && area > 0.0f) && !(state.cull == D3D_CULL_CCW && area < 0.0f)))
                    kept += 3;
            }
        }
    }
    if (!kept)
        return 0;

    key = (lines ? PK_LINES : 0) | (state.zEnable ? PK_ZTEST : 0) | (state.zEnable && state.zWrite ? PK_ZWRITE : 0);
    if (!lines && wireframe)
        key |= PK_WIREFRAME;
    if (state.blend)
        key |= PK_BLEND | ((state.srcBlend & 15) << PK_SRC_SHIFT) | ((state.dstBlend & 15) << PK_DST_SHIFT);
    if (state.blend && state.subtract)
        key |= PK_SUBTRACT;
    texture = state.texture ? state.texture : &white;
    SDL_zero(ps);
    ps.fogColor[0] = ((state.fogColor >> 16) & 0xff) / 255.0f;
    ps.fogColor[1] = ((state.fogColor >> 8) & 0xff) / 255.0f;
    ps.fogColor[2] = (state.fogColor & 0xff) / 255.0f;
    ps.fogColor[3] = 1.0f;
    ps.mode[0] = (float)state.textured;
    ps.mode[1] = state.alphaTest ? 1.0f : 0.0f;
    ps.mode[2] = state.fog ? 1.0f : 0.0f;
    ps.mode[3] = state.specular ? 1.0f : 0.0f;
    if (!state.textured)
        texture = &white; /* not sampled, but bound */
    MarkUsed(texture);

    /* the same state as the draw before: one draw */
    last = drawCount ? &draws[drawCount - 1] : 0;
    if (last && last->pipelineKey == key && last->texture == texture && last->linear == state.linear &&
        !SDL_memcmp(&last->ps, &ps, sizeof(ps)) && last->firstVertex + last->vertexCount == vertexCount
#ifdef SDW_ENABLE_VR
        && last->vr3d == (g_options.vr && Sdl3_Vr3dEnabled() && vrNative)
        && last->historicalPanel == s_historicalPanelCapture
#endif
    ) {
        last->vertexCount += kept;
    } else {
        if (drawCount == drawCapacity) {
            u32 capacity = drawCapacity ? drawCapacity * 2 : 1024;
            Sdl3Draw *grown = (Sdl3Draw *)SDL_realloc(draws, capacity * sizeof(Sdl3Draw));
            if (!grown)
                return SDL3_E_FAIL;
            draws = grown;
            drawCapacity = capacity;
        }
        last = &draws[drawCount++];
        last->pipelineKey = key;
        last->texture = texture;
        last->linear = state.linear;
        last->ps = ps;
        last->firstVertex = vertexCount;
        last->vertexCount = kept;
#ifdef SDW_ENABLE_VR
        last->vr3d = g_options.vr && Sdl3_Vr3dEnabled() && vrNative;
        last->historicalPanel = s_historicalPanelCapture;
#else
        last->vr3d = 0;
#endif
    }
    vertexCount += kept;
    return 0;
}

long Sdl3RenderDevice::Clear(u32 rectCount, void *rects, u32 flags, u32 color, float z, u32 stencil)
{
    (void)rectCount; /* the game always clears the whole target */
    (void)rects;
    (void)stencil;
    if (drawCount)
        Flush(); /* what was drawn before goes under the clear */
    if (flags & RD_CLEAR_TARGET) {
        clearColor = 1;
        clearColorValue.r = ((color >> 16) & 0xff) / 255.0f;
        clearColorValue.g = ((color >> 8) & 0xff) / 255.0f;
        clearColorValue.b = (color & 0xff) / 255.0f;
        clearColorValue.a = 1.0f;
        {
            const char *presentTest = SDL_getenv("SDW_PRESENT_TEST");
            if (presentTest && presentTest[0] == '3' && presentTest[1] == 0) {
                clearColorValue.r = 0.0f;
                clearColorValue.g = 1.0f;
                clearColorValue.b = 0.0f;
            }
        }
    }
    if (flags & RD_CLEAR_ZBUFFER) {
        clearDepth = 1;
        clearDepthValue = z;
    }
    return 0;
}

SDL_GPUGraphicsPipeline *Sdl3RenderDevice::Pipeline(u32 key)
{
    SDL_GPUGraphicsPipelineCreateInfo info;
    SDL_GPUVertexBufferDescription buffer;
    SDL_GPUVertexAttribute attributes[4];
    SDL_GPUColorTargetDescription target;

    if (pipelines[key])
        return pipelines[key];
    SDL_zero(info);
    SDL_zero(buffer);
    SDL_zeroa(attributes);
    SDL_zero(target);
    buffer.slot = 0;
    buffer.pitch = sizeof(Sdl3Vertex);
    buffer.input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX;
    attributes[0].location = 0;
    attributes[0].format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4;
    attributes[0].offset = 0;
    attributes[1].location = 1;
    attributes[1].format = SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM;
    attributes[1].offset = 16;
    attributes[2].location = 2;
    attributes[2].format = SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM;
    attributes[2].offset = 20;
    attributes[3].location = 3;
    attributes[3].format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2;
    attributes[3].offset = 24;
    info.vertex_shader = vertexShader;
    info.fragment_shader = pixelShader;
    info.vertex_input_state.vertex_buffer_descriptions = &buffer;
    info.vertex_input_state.num_vertex_buffers = 1;
    info.vertex_input_state.vertex_attributes = attributes;
    info.vertex_input_state.num_vertex_attributes = 4;
    info.primitive_type = (key & PK_LINES) ? SDL_GPU_PRIMITIVETYPE_LINELIST : SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    info.rasterizer_state.fill_mode = (key & PK_WIREFRAME) ? SDL_GPU_FILLMODE_LINE : SDL_GPU_FILLMODE_FILL;
    info.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE; /* culled on the CPU (DrawPrimitive) */
    info.rasterizer_state.enable_depth_clip = true; /* the near plane cuts triangles reaching behind the eye */
    info.depth_stencil_state.compare_op = SDL_GPU_COMPAREOP_LESS_OR_EQUAL; /* D3DCMP_LESSEQUAL, the default */
    info.depth_stencil_state.enable_depth_test = (key & PK_ZTEST) != 0;
    info.depth_stencil_state.enable_depth_write = (key & PK_ZWRITE) != 0;
    info.multisample_state.sample_count = sampleCount;
    target.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    /* the frame's alpha stays 1, as the original's 16-bit back buffer had none (DESTALPHA is then 1) */
    target.blend_state.enable_color_write_mask = true;
    target.blend_state.color_write_mask = SDL_GPU_COLORCOMPONENT_R | SDL_GPU_COLORCOMPONENT_G | SDL_GPU_COLORCOMPONENT_B;
    if (key & PK_BLEND) {
        SDL_GPUBlendFactor src = Sdl3_BlendFactor((key >> PK_SRC_SHIFT) & 15);
        SDL_GPUBlendFactor dst = Sdl3_BlendFactor((key >> PK_DST_SHIFT) & 15);
        target.blend_state.enable_blend = true;
        target.blend_state.src_color_blendfactor = target.blend_state.src_alpha_blendfactor = src;
        target.blend_state.dst_color_blendfactor = target.blend_state.dst_alpha_blendfactor = dst;
        target.blend_state.color_blend_op = target.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
        if (key & PK_SUBTRACT) /* destination * 1 - source * 1, clamped at 0 */
            target.blend_state.color_blend_op = SDL_GPU_BLENDOP_REVERSE_SUBTRACT;
    }
    info.target_info.color_target_descriptions = &target;
    info.target_info.num_color_targets = 1;
    info.target_info.depth_stencil_format = depthFormat;
    info.target_info.has_depth_stencil_target = true;
    pipelines[key] = SDL_CreateGPUGraphicsPipeline(gpu, &info);
    if (!pipelines[key])
        SDL_Log("SheepD3D: pipeline 0x%x: %s", (unsigned)key, SDL_GetError());
    return pipelines[key];
}

/* Records the batch into the command buffer: the changed textures and the vertices are uploaded, then one render pass
 * draws the batch after its pending clears. */
void Sdl3RenderDevice::Flush()
{
    SDL_GPUCommandBuffer *cmd;
    u32 i, vertexBytes = vertexCount * sizeof(Sdl3Vertex);
    u32 vr3dBytes = 0;
    u32 uploadBytes;
    int uploads = 0;
    int cinematicCapture = 0;

#ifdef SDW_ENABLE_VR
    const char *crtRenderer = SDL_getenv("SDW_VR_CRT_RENDERER");
    const char *cinematicCaptureSetting = SDL_getenv("SDW_VR_CINEMATIC_CAPTURE");
    const char *compositionLayerSetting = SDL_getenv("SDW_VR_CRT_COMPOSITION_LAYER");
    const int cinematicLetterboxFix = SDL_getenv("SDW_VR_CINEMATIC_LETTERBOX_FIX") &&
                                      SDL_getenv("SDW_VR_CINEMATIC_LETTERBOX_FIX")[0] == '1';
    const int cinematicPresentationEnabled =
        (!crtRenderer || crtRenderer[0] != '0') ||
        (cinematicCaptureSetting && cinematicCaptureSetting[0] == '1') ||
        (compositionLayerSetting && compositionLayerSetting[0] == '1');
    /* Cine::Start is called during the single simulation/render pass, before
     * PresentVR. Route every historical Flush of that pass into the retained
     * 4:3 target immediately; waiting until PresentVR would lose earlier
     * passes such as the sky/depth clear and produce a black or incomplete TV.
     * With CRT and capture both disabled, keep the original target path and
     * do not allocate or route anything through the cinematic target. */
    const bool mapCapture = VR_IsMapMenuActive();
    if (mapCapture || ((VR_IsCinematicRenderActive() || VR_IsSamCaptureTvActive()) && cinematicPresentationEnabled)) {
        if (!EnsureVrCinematicTargets()) {
            SDL_Log("SheepDogVR cinematic: historical target unavailable: %s", SDL_GetError());
        } else {
            cinematicCapture = 1;
            flushColorTarget = vrCinematicTexture;
            flushDepthTarget = vrCinematicDepth;
            flushWidth = vrCinematicWidth;
            flushHeight = vrCinematicHeight;
            flushView = flushProjection = 0;
            if (!vrCinematicHistoricalFrameReady) {
                vrCinematicHistoricalFrameNumber++;
                vrCinematicHistoricalPassCount = 0;
                clearColor = 1;
                clearDepth = 1;
                clearColorValue.r = 0.0f;
                clearColorValue.g = 0.0f;
                clearColorValue.b = 0.0f;
                clearColorValue.a = 1.0f;
                clearDepthValue = 1.0f;
            } else {
                /* The classic renderer may request a back-buffer clear at the
                 * start of each logical pass. The secondary cinematic target
                 * is one retained frame, so only its first pass may clear it;
                 * later Flush calls must LOAD both color and depth. */
                clearColor = 0;
                clearDepth = 0;
            }
            if (SDL_getenv("SDW_VR_CINEMATIC_TRACE") && SDL_getenv("SDW_VR_CINEMATIC_TRACE")[0] == '1')
                SDL_Log("SheepDogVR cinematic stage=historical-pass-begin frame=%" SDL_PRIu64
                        " pass=%u readyBefore=%d colorOp=%s depthOp=%s target=%ux%u",
                        vrCinematicHistoricalFrameNumber, (unsigned)vrCinematicHistoricalPassCount,
                        vrCinematicHistoricalFrameReady, clearColor ? "CLEAR" : "LOAD",
                        clearDepth ? "CLEAR" : "LOAD", (unsigned)vrCinematicWidth,
                        (unsigned)vrCinematicHeight);
        }
    }
#endif

#ifdef SDW_ENABLE_VR
    if (flushView && flushProjection && singleWorld.vr3dPipeline && Sdl3_Vr3dEnabled())
        vr3dBytes = vertexCount * sizeof(Sdl3Vr3dVertex);
#endif
    uploadBytes = vertexBytes + vr3dBytes;

#ifdef SDW_ENABLE_VR
    if (cinematicCapture && vertexCount && width && height) {
        const float scaleX = (float)flushWidth / (float)width;
        const float scaleY = (float)flushHeight / (float)height;
        /* The historical 512x240 surface is wider than the 4:3 composition
         * target.  The legacy contain fit leaves 144-pixel bars above and
         * below a 1024x768 target.  In the opt-in VR presentation mode, keep
         * the source aspect ratio but use a cover fit: the excess width is
         * cropped, while the cinematic image and subtitles fill the panel. */
        const float scale = cinematicLetterboxFix && !mapCapture ? SDL_max(scaleX, scaleY) : SDL_min(scaleX, scaleY);
        const float offsetX = ((float)flushWidth - (float)width * scale) * 0.5f;
        const float offsetY = ((float)flushHeight - (float)height * scale) * 0.5f;
        for (i = 0; i < vertexCount; i++) {
            vertices[i].x = vertices[i].x * scale + offsetX;
            vertices[i].y = vertices[i].y * scale + offsetY;
        }
    }
#endif

#ifdef SDW_ENABLE_VR
    if (flushView && flushProjection) {
        for (i = 0; i < vertexCount; i++) {
            if (sourceVertices[i].valid) {
                float worldView[16], combined[16];
                Sdl3_MatMul(sourceVertices[i].world, flushView, worldView);
                Sdl3_MatMul(worldView, flushProjection, combined);
                Sdl3_Transform(combined, &sourceVertices[i].x, (float)flushWidth, (float)flushHeight,
                               &vertices[i].x);
            }
        }
    }
#endif

    /* the sharp filter keeps the textures enlarged on the GPU: choosing it in the menu, or another filter after it,
     * makes them again (the texels are on the CPU still, and are uploaded again) */
    for (i = 0; i < textureCount; i++) {
        Sdl3Texture *t = textures[i];
        u32 scale;
        if (!t->scalable)
            continue;
        scale = Sdl3_WantedScale(t->width, t->height);
        if (scale != (t->gpuScale ? t->gpuScale : 1))
            Sdl3_RemakeGpuTextures(gpu, t, scale);
    }
#ifdef SDW_ENABLE_VR
    u32 hdInitialPages = 0;
    for (i = 0; i < textureCount; i++) {
        Sdl3Texture *texture = textures[i];
        if (texture->hdAtlas && texture->dirty && !texture->hdUploaded) {
            if (!Sdl3_UploadNewHdAtlas(gpu, texture)) {
                SDL_Log("SheepDogVR VR: HD atlas upload failed before scene draw: %s", SDL_GetError());
                vrGpuFaulted = 1;
                return;
            }
            ++hdInitialPages;
        }
    }
    if (hdInitialPages)
        SDL_Log("SheepDogVR VR: HD atlas staging completed before scene draw pages=%u", hdInitialPages);
#endif
    const u32 geometryBytes = uploadBytes;
    uploadBytes = Sdl3_VisitTextureUploads(textures, textureCount, geometryBytes,
                                           [](Sdl3Texture *, Sdl3TextureRegion, u32, u32) {});
    uploads = uploadBytes != geometryBytes;
    if (!drawCount && !clearColor && !clearDepth && !uploads
#ifdef SDW_ENABLE_VR
        && !referenceCubeEnabled
#endif
    )
        return;
    if (!(cmd = Commands()))
        return;

    if (uploadBytes) {
        SDL_GPUCopyPass *copy;
        u8 *mapped;
        u32 offset = 0;
        if (uploadBytes > transferSize) {
            SDL_GPUTransferBufferCreateInfo info;
            if (transfer)
                SDL_ReleaseGPUTransferBuffer(gpu, transfer);
            transferSize = uploadBytes + uploadBytes / 2;
            SDL_zero(info);
            info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
            info.size = transferSize;
            transfer = SDL_CreateGPUTransferBuffer(gpu, &info);
        }
        if (vertexBytes > vertexBufferSize) {
            SDL_GPUBufferCreateInfo info;
            if (vertexBuffer)
                SDL_ReleaseGPUBuffer(gpu, vertexBuffer);
            vertexBufferSize = vertexBytes + vertexBytes / 2;
            SDL_zero(info);
            info.usage = SDL_GPU_BUFFERUSAGE_VERTEX;
            info.size = vertexBufferSize;
            vertexBuffer = SDL_CreateGPUBuffer(gpu, &info);
        }
#ifdef SDW_ENABLE_VR
        if (vr3dBytes > vr3dVertexBufferSize) {
            SDL_GPUBufferCreateInfo info;
            if (vr3dVertexBuffer)
                SDL_ReleaseGPUBuffer(gpu, vr3dVertexBuffer);
            vr3dVertexBufferSize = vr3dBytes + vr3dBytes / 2;
            SDL_zero(info);
            info.usage = SDL_GPU_BUFFERUSAGE_VERTEX;
            info.size = vr3dVertexBufferSize;
            vr3dVertexBuffer = SDL_CreateGPUBuffer(gpu, &info);
        }
#endif
        if (!transfer || (vertexBytes && !vertexBuffer) ||
#ifdef SDW_ENABLE_VR
            (vr3dBytes && !vr3dVertexBuffer) ||
#endif
            !(mapped = (u8 *)SDL_MapGPUTransferBuffer(gpu, transfer, true))) {
            SDL_Log("SheepD3D: upload: %s", SDL_GetError());
            vertexCount = drawCount = 0;
            return;
        }
        if (vertexBytes)
            SDL_memcpy(mapped, vertices, vertexBytes);
        offset = vertexBytes;
#ifdef SDW_ENABLE_VR
        if (vr3dBytes) {
            SDL_memcpy(mapped + offset, vr3dVertices, vr3dBytes);
            offset += vr3dBytes;
        }
#endif
        Sdl3_VisitTextureUploads(textures, textureCount, offset,
                                 [mapped](Sdl3Texture *texture, Sdl3TextureRegion area, u32 at, u32 pitch) {
                                     Sdl3_PackTextureRegion(texture, area, pitch, mapped + at);
                                 });
        SDL_UnmapGPUTransferBuffer(gpu, transfer);

        copy = SDL_BeginGPUCopyPass(cmd);
        if (!copy)
            return;
        if (vertexBytes) {
            SDL_GPUTransferBufferLocation from;
            SDL_GPUBufferRegion to;
            from.transfer_buffer = transfer;
            from.offset = 0;
            to.buffer = vertexBuffer;
            to.offset = 0;
            to.size = vertexBytes;
            SDL_UploadToGPUBuffer(copy, &from, &to, true); /* cycle: an earlier pass may still read the old vertices */
        }
#ifdef SDW_ENABLE_VR
        if (vr3dBytes) {
            SDL_GPUTransferBufferLocation from;
            SDL_GPUBufferRegion to;
            from.transfer_buffer = transfer;
            from.offset = vertexBytes;
            to.buffer = vr3dVertexBuffer;
            to.offset = 0;
            to.size = vr3dBytes;
            SDL_UploadToGPUBuffer(copy, &from, &to, true);
        }
#endif
        Sdl3_VisitTextureUploads(textures, textureCount, geometryBytes,
                                 [&](Sdl3Texture *texture, Sdl3TextureRegion area, u32 at, u32 pitch) {
                                     Sdl3_RecordTextureUpload(copy, transfer, at, pitch, texture, area);
                                     if (texture->dirtyRegionCount && SDL_getenv("SDW_VR_OPTIONS_SELF_TEST"))
                                         SDL_Log("SheepDogVR VR: HD region upload %ux%u in %ux%u, bytes=%u",
                                                 area.w, area.h, texture->width, texture->height, pitch * area.h);
                                 });
        SDL_EndGPUCopyPass(copy);

        /* the textures kept enlarged: made from the texels just uploaded, by an exact nearest-neighbour blit */
        for (i = 0; i < textureCount; i++) {
            Sdl3Texture *t = textures[i];
            t->dirty = 0;
            t->dirtyRegionCount = 0;
            Sdl3_FinishScaledTexture(cmd, t);
        }
    }

    if (drawCount || clearColor || clearDepth) {
        SDL_GPUColorTargetInfo color;
        SDL_GPUDepthStencilTargetInfo depthTarget;
        SDL_GPURenderPass *pass;
        SDL_GPUBufferBinding binding;
        float screen[4];
        u32 boundKey = PK_COUNT;
        Sdl3Texture *boundTexture = 0;
        int boundLinear = -1;
        const Sdl3PsParams *boundPs = 0;

        SDL_zero(color);
        color.load_op = clearColor ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_LOAD;
        color.clear_color = clearColorValue;
        if (sampleCount != SDL_GPU_SAMPLECOUNT_1) {
            /* draw into the multisampled frame, and resolve into the frame at the end of every pass (a frame
             * capture or the presented picture can follow any pass), keeping the samples for the next one */
            color.texture = flushColorTarget ? flushColorTarget : msaaFrames[current];
            color.resolve_texture = flushColorTarget ? 0 : frames[current];
            color.store_op = SDL_GPU_STOREOP_RESOLVE_AND_STORE;
        } else {
            color.texture = flushColorTarget ? flushColorTarget : frames[current];
            color.store_op = SDL_GPU_STOREOP_STORE;
        }
        SDL_zero(depthTarget);
        depthTarget.texture = flushDepthTarget ? flushDepthTarget : depth;
        depthTarget.load_op = clearDepth ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_LOAD;
        depthTarget.clear_depth = clearDepthValue;
        depthTarget.store_op = SDL_GPU_STOREOP_STORE;
        depthTarget.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE;
        depthTarget.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
        pass = SDL_BeginGPURenderPass(cmd, &color, 1, &depthTarget);
        if (drawCount) {
            screen[0] = 2.0f / (flushWidth ? flushWidth : width);
            screen[1] = 2.0f / (flushHeight ? flushHeight : height);
            screen[2] = screen[3] = 0.0f;
            SDL_PushGPUVertexUniformData(cmd, 0, screen, sizeof(screen));
            binding.buffer = vertexBuffer;
            binding.offset = 0;
            SDL_BindGPUVertexBuffers(pass, 0, &binding, 1);
        }
        for (i = 0; i < drawCount; i++) {
            const Sdl3Draw *d = &draws[i];
#ifdef SDW_ENABLE_VR
            if (d->vr3d && flushView && flushProjection) {
                DrawVr3d(cmd, pass, d);
                boundKey = PK_COUNT;
                boundTexture = 0;
                boundLinear = -1;
                boundPs = 0;
                continue;
            }
            if (flushView && flushProjection && Sdl3_VrSkipXyzw())
                continue;
            if (flushView && flushProjection) {
                vrFrameXyzwDraws++;
                vrFrameXyzwVertices += d->vertexCount;
            }
#endif
            if (d->pipelineKey != boundKey) {
                SDL_GPUGraphicsPipeline *pipeline = Pipeline(d->pipelineKey);
                if (!pipeline)
                    continue;
                SDL_BindGPUGraphicsPipeline(pass, pipeline);
                boundKey = d->pipelineKey;
            }
            if (d->texture != boundTexture || d->linear != boundLinear) {
                SDL_GPUTextureSamplerBinding sampler;
                sampler.texture = d->texture->gpu;
                sampler.sampler = (d->linear && g_textureFilterMode != 0) ? linearSampler : pointSampler;
                SDL_BindGPUFragmentSamplers(pass, 0, &sampler, 1);
                boundTexture = d->texture;
                boundLinear = d->linear;
            }
            if (!boundPs || SDL_memcmp(boundPs, &d->ps, sizeof(d->ps))) {
                SDL_PushGPUFragmentUniformData(cmd, 0, &d->ps, sizeof(d->ps));
                boundPs = &d->ps;
            }
            SDL_DrawGPUPrimitives(pass, d->vertexCount, 1, d->firstVertex, 0);
        }
#ifdef SDW_ENABLE_VR
        /* Diagnostic geometry belongs to the native eye render only. It must
         * never contaminate the retained historical cinematic image. */
        if (!cinematicCapture)
            DrawReferenceCube(cmd, pass);
#endif
        SDL_EndGPURenderPass(pass);
#ifdef SDW_ENABLE_VR
        if (cinematicCapture) {
            vrCinematicHistoricalFrameReady = 1;
            vrCinematicHistoricalPassCount++;
            vrCinematicHistoricalFrameSerial++;
            if (!QueueVrCinematicPassCapture(cmd))
                SDL_Log("SheepDogVR cinematic capture: intermediate pass queue failed: %s", SDL_GetError());
            if (SDL_getenv("SDW_VR_CINEMATIC_TRACE") && SDL_getenv("SDW_VR_CINEMATIC_TRACE")[0] == '1')
                SDL_Log("SheepDogVR cinematic stage=historical-texture-produced frame=%" SDL_PRIu64
                        " pass=%u serial=%" SDL_PRIu64 " draws=%u vertices=%u target=%ux%u",
                        vrCinematicHistoricalFrameNumber, (unsigned)(vrCinematicHistoricalPassCount - 1),
                        vrCinematicHistoricalFrameSerial, (unsigned)drawCount, (unsigned)vertexCount,
                        (unsigned)vrCinematicWidth, (unsigned)vrCinematicHeight);
        }
#endif
    }
    frameDraws += drawCount;
    frameVertices += vertexCount;
    vertexCount = drawCount = 0;
    clearColor = clearDepth = 0;
    BeginBatch();
#ifdef SDW_ENABLE_VR
    if (cinematicCapture) {
        flushColorTarget = flushDepthTarget = 0;
        flushWidth = flushHeight = 0;
        flushView = flushProjection = 0;
    }
#endif
}

/* V-Sync (g_options.vsync). On, a frame waits for the display's refresh (the VSYNC present mode). Off, MAILBOX where the
 * driver has it (the newest frame is shown at each refresh, with no tearing), else IMMEDIATE. Called after every frame;
 * it acts only when the setting has changed. */
static void Sdl3_UpdatePresentMode(SDL_GPUDevice *gpu, SDL_Window *window)
{
    static int applied = -1;
    int vsync = g_options.vsync != 0;
    SDL_GPUPresentMode mode = SDL_GPU_PRESENTMODE_VSYNC;

    if (vsync == applied)
        return;
    applied = vsync;
    if (!vsync) {
        /* MAILBOX is not "no V-Sync": SDL's documentation has it wait for the vblank before it presents, and only replace a
         * frame that is still waiting. On Vulkan the game can still render faster than the display; on Direct3D 12 the
         * frames in flight fill up and the swapchain wait paces the game to the monitor's refresh rate while the window has
         * focus (it ran uncapped only when another window was in front). Only IMMEDIATE presents at once there, at the cost
         * of tearing, which is what turning V-Sync off asks for. */
        const char *driver = SDL_GetGPUDeviceDriver(gpu);
        int direct3d12 = driver && SDL_strcmp(driver, "direct3d12") == 0;
        if (direct3d12 && SDL_WindowSupportsGPUPresentMode(gpu, window, SDL_GPU_PRESENTMODE_IMMEDIATE))
            mode = SDL_GPU_PRESENTMODE_IMMEDIATE;
        else if (SDL_WindowSupportsGPUPresentMode(gpu, window, SDL_GPU_PRESENTMODE_MAILBOX))
            mode = SDL_GPU_PRESENTMODE_MAILBOX;
        else if (SDL_WindowSupportsGPUPresentMode(gpu, window, SDL_GPU_PRESENTMODE_IMMEDIATE))
            mode = SDL_GPU_PRESENTMODE_IMMEDIATE;
    }
    if (SDL_SetGPUSwapchainParameters(gpu, window, SDL_GPU_SWAPCHAINCOMPOSITION_SDR, mode))
        SDL_Log("SheepD3D: V-Sync %s (present mode %s)", vsync ? "on" : "off",
                mode == SDL_GPU_PRESENTMODE_VSYNC ? "vsync" : (mode == SDL_GPU_PRESENTMODE_MAILBOX ? "mailbox" : "immediate"));
    else
        SDL_Log("SheepD3D: V-Sync %s: %s", vsync ? "on" : "off", SDL_GetError());
}

/* FPS Limit (g_options.fpsLimit, 20..300): waits out what is left of each frame's time. Called at the end of every
 * Present. A frame that ran long is not made up for by short ones after it. */
static void Sdl3_LimitFrameRate()
{
    static Uint64 last = 0; /* when the previous frame was let go */
    int fps = g_options.fpsLimit;
    Uint64 interval, now;

    if (fps <= 0 || fps > 300)
        fps = 300;
    else if (fps < 20)
        fps = 20;
    interval = 1000000000ull / (Uint64)fps;
    now = SDL_GetTicksNS();
    if (last && now < last + interval) {
        SDL_DelayPrecise(last + interval - now);
        last += interval; /* on the beat, so the rate holds even if a sleep runs a little long */
    } else {
        last = now; /* the first frame, or one that took its whole time already: no wait */
    }
}

/* the frame into the window (scaled, aspect kept), submitted; then the other frame is drawn into (a flip) */
long Sdl3RenderDevice::Present()
{
#ifdef SDW_ENABLE_VR
    if (vrMode && VR_GameIsActive())
        return PresentVR();
#endif
    SDL_GPUCommandBuffer *cmd;
    SDL_GPUTexture *swapchain = 0;
    Uint32 swapWidth = 0, swapHeight = 0;
    const char *presentTest = SDL_getenv("SDW_PRESENT_TEST");
    static int s_swapchainWarning;
    static int s_presentTestLogged;
    static unsigned s_presentedFrames;
    static int s_drawReported;
    static unsigned s_earlyDrawFrames, s_earlyVertices, s_earlyBatches;
    static int s_greenClearLogged;

    if (presentTest && presentTest[0] == '3' && presentTest[1] == 0 && !s_greenClearLogged++)
        SDL_Log("SheepD3D: green-clear test active; game draws should appear over a green background");

    s_presentedFrames++;
    if (s_presentedFrames <= 120) {
        if (drawCount)
            s_earlyDrawFrames++;
        s_earlyVertices += vertexCount;
        s_earlyBatches += drawCount;
    }
    if (drawCount && !s_drawReported) {
        SDL_Log("SheepD3D: first queued GPU draws: %u vertices in %u batches", (unsigned)vertexCount,
                (unsigned)drawCount);
        s_drawReported = 1;
    } else if (s_presentedFrames == 120 && !s_drawReported) {
        SDL_Log("SheepD3D: no GPU draw batches queued in the first 120 frames");
    }
    if (s_presentedFrames == 120)
        SDL_Log("SheepD3D: first 120 frames: %u draw frames, %u vertices, %u batches", s_earlyDrawFrames,
                s_earlyVertices, s_earlyBatches);

    PerfOverlay_PresentBegin(frameDraws + drawCount, frameVertices + vertexCount);
    frameDraws = frameVertices = 0;
    if (PerfOverlay_Enabled())
        DrawPerfOverlay();
    Flush();
    frameDraws = frameVertices = 0; /* the overlay's own draws are not counted */
    if (!(cmd = Commands())) {
        PerfOverlay_PresentEnd();
        return SDL3_E_FAIL;
    }
#ifdef SDW_QUEST_XR
#ifdef SDW_ENABLE_VR
    // Before READY the engine may flush a loading frame. No Android WSI in stereo.
    if (vrMode) {
        const bool ok = SDL_SubmitGPUCommandBuffer(cmd);
        commands = nullptr;
        current ^= 1;
        PerfOverlay_PresentEnd();
        return ok ? 0 : SDL3_E_FAIL;
    }
#endif
    if (QuestPanelEnabled()) {
        const bool ok = QuestPresent(cmd, frames[current], gpuWidth, gpuHeight);
        commands = nullptr;
        current ^= 1;
        PerfOverlay_PresentEnd();
        if (!ok) {
            Platform_RequestQuit();
            return SDL3_E_FAIL;
        }
        ApplyRenderSettings();
        return 0; // xrWaitFrame paces the single simulation/render loop.
    }
#endif
    if (!SDL_WaitAndAcquireGPUSwapchainTexture(cmd, window, &swapchain, &swapWidth, &swapHeight)) {
        if (!s_swapchainWarning++)
            SDL_Log("SheepD3D: swapchain acquisition failed (%s)", SDL_GetError());
    } else if (swapchain && swapWidth && swapHeight) {
        if (presentTest && presentTest[0] == '1' && presentTest[1] == 0) {
            SDL_GPUColorTargetInfo color;
            SDL_GPURenderPass *pass;
            SDL_zero(color);
            color.texture = swapchain;
            color.load_op = SDL_GPU_LOADOP_CLEAR;
            color.clear_color.g = 1.0f;
            color.clear_color.a = 1.0f;
            color.store_op = SDL_GPU_STOREOP_STORE;
            pass = SDL_BeginGPURenderPass(cmd, &color, 1, 0);
            if (pass) {
                SDL_EndGPURenderPass(pass);
                if (!s_presentTestLogged++)
                    SDL_Log("SheepD3D: present test active; swapchain should be bright green");
            } else if (!s_swapchainWarning++) {
                SDL_Log("SheepD3D: present test render pass failed (%s)", SDL_GetError());
            }
        } else {
            SDL_GPUBlitInfo blit;
            float scale = SDL_min((float)swapWidth / width, (float)swapHeight / height);
            Uint32 w = (Uint32)(width * scale), h = (Uint32)(height * scale);
            if (presentTest && presentTest[0] == '2' && presentTest[1] == 0) {
                SDL_GPUColorTargetInfo color;
                SDL_GPURenderPass *pass;
                SDL_zero(color);
                color.texture = frames[current];
                color.load_op = SDL_GPU_LOADOP_CLEAR;
                color.clear_color.g = 1.0f;
                color.clear_color.a = 1.0f;
                color.store_op = SDL_GPU_STOREOP_STORE;
                pass = SDL_BeginGPURenderPass(cmd, &color, 1, 0);
                if (pass) {
                    SDL_EndGPURenderPass(pass);
                    if (!s_presentTestLogged++)
                        SDL_Log("SheepD3D: offscreen blit test active; window should be bright green");
                } else if (!s_swapchainWarning++) {
                    SDL_Log("SheepD3D: offscreen test render pass failed (%s)", SDL_GetError());
                }
            }
            SDL_zero(blit);
            blit.source.texture = frames[current];
            blit.source.w = gpuWidth;
            blit.source.h = gpuHeight;
            blit.destination.texture = swapchain;
            blit.destination.x = (swapWidth - w) / 2;
            blit.destination.y = (swapHeight - h) / 2;
            blit.destination.w = w;
            blit.destination.h = h;
            blit.load_op = SDL_GPU_LOADOP_CLEAR; /* black bars */
            blit.clear_color.a = 1.0f;
            /* rendered below the window's size (screen percent < 100): nearest, so the pixels stay sharp */
            blit.filter = appliedScale < 100 ? SDL_GPU_FILTER_NEAREST : SDL_GPU_FILTER_LINEAR;
            SDL_BlitGPUTexture(cmd, &blit);
        }
    } else if (!s_swapchainWarning++) {
        SDL_Log("SheepD3D: swapchain unavailable (texture=%p, size=%ux%u)", (void *)swapchain,
                (unsigned)swapWidth, (unsigned)swapHeight);
    }
    if (!SDL_SubmitGPUCommandBuffer(cmd) && !s_swapchainWarning++)
        SDL_Log("SheepD3D: submitting frame failed (%s)", SDL_GetError());
    commands = 0;
    current ^= 1;
    PerfOverlay_PresentEnd();
    ApplyRenderSettings();
    Sdl3_UpdatePresentMode(gpu, window);
    Sdl3_LimitFrameRate();
    return 0;
}

/* The performance overlay (src/render/perf_overlay.h): its lines in the top-left corner, white on a translucent black
 * box, drawn last into the frame with ordinary pre-transformed draws (and the game's state put back after). */
void Sdl3RenderDevice::DrawPerfOverlay()
{
    struct OverlayVertex {
        float x, y, z, rhw;
        u32 diffuse;
        float u, v;
    };
    static OverlayVertex quads[PERF_OVERLAY_MAX_LINES * PERF_OVERLAY_LINE_SIZE * 6];
    char lines[PERF_OVERLAY_MAX_LINES][PERF_OVERLAY_LINE_SIZE];
    const u32 fvf = RD_FVF_XYZRHW | RD_FVF_DIFFUSE | RD_FVF_TEX1;
    const int cellW = PERF_FONT_WIDTH + 1, cellH = PERF_FONT_HEIGHT + 3; /* a glyph and its spacing, in font pixels */
    int count = PerfOverlay_Lines(lines), longest = 0, glyphs = PerfOverlay_GlyphCount(), i, n = 0;
    float scale = (float)SDL_max(1u, height / 360), margin = 4.0f * scale, pad = 3.0f * scale;
    float atlasW = (float)(glyphs * cellW);
    Sdl3State saved = state;

    if (!count)
        return;
    if (!font.gpu) {
        /* the atlas: every glyph side by side in one row, white, its alpha the glyph (4444) */
        SDL_GPUTextureCreateInfo tex;
        int g, row, col;
        font.width = (u32)(glyphs * cellW);
        font.height = PERF_FONT_HEIGHT + 1;
        font.format = TEXFMT_ARGB4444;
        font.pixels = (u16 *)SDL_calloc(font.width * font.height, 2);
        if (!font.pixels)
            return;
        for (g = 0; g < glyphs; g++)
            for (row = 0; row < PERF_FONT_HEIGHT; row++)
                for (col = 0; col < PERF_FONT_WIDTH; col++)
                    if (PerfOverlay_GlyphRows(g)[row] & (0x10 >> col))
                        font.pixels[row * font.width + g * cellW + col] = 0xffff;
        SDL_zero(tex);
        tex.type = SDL_GPU_TEXTURETYPE_2D;
        tex.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
        tex.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
        tex.width = font.width;
        tex.height = font.height;
        tex.layer_count_or_depth = 1;
        tex.num_levels = 1;
        if (!(font.gpu = SDL_CreateGPUTexture(gpu, &tex)))
            return;
        font.dirty = 1;
        TrackTexture(&font);
    }
    for (i = 0; i < count; i++)
        longest = SDL_max(longest, (int)SDL_strlen(lines[i]));

    /* the box: untextured, the diffuse alpha blends it */
    state.blend = 1;
    state.srcBlend = D3D_BLEND_SRCALPHA;
    state.dstBlend = D3D_BLEND_INVSRCALPHA;
    state.alphaTest = state.zEnable = state.zWrite = state.specular = state.fog = state.linear = 0;
    state.cull = D3D_CULL_NONE;
    state.textured = 0;
    state.texture = 0;
    {
        float x0 = margin, y0 = margin;
        float x1 = x0 + 2 * pad + (longest * cellW - 1) * scale, y1 = y0 + 2 * pad + (count * cellH - 3) * scale;
        OverlayVertex box[6] = {{x0, y0, 0, 1, 0xa0000000, 0, 0}, {x1, y0, 0, 1, 0xa0000000, 0, 0},
                                {x0, y1, 0, 1, 0xa0000000, 0, 0}, {x1, y0, 0, 1, 0xa0000000, 0, 0},
                                {x1, y1, 0, 1, 0xa0000000, 0, 0}, {x0, y1, 0, 1, 0xa0000000, 0, 0}};
        DrawPrimitive(RD_PRIM_TRIANGLELIST, fvf, box, 6, 0);
    }

    /* the text: one quad per glyph, the texture's alpha cuts it out */
    for (i = 0; i < count; i++) {
        const char *c;
        float x = margin + pad, y = margin + pad + i * cellH * scale;
        for (c = lines[i]; *c; c++, x += cellW * scale) {
            int g = PerfOverlay_GlyphIndex(*c);
            float x1 = x + PERF_FONT_WIDTH * scale, y1 = y + PERF_FONT_HEIGHT * scale;
            float u0 = g * cellW / atlasW, u1 = (g * cellW + PERF_FONT_WIDTH) / atlasW;
            float v1 = (float)PERF_FONT_HEIGHT / font.height;
            OverlayVertex *q = quads + n;
            if (g < 0)
                continue;
            q[0] = {x, y, 0, 1, 0xffffffff, u0, 0};
            q[1] = {x1, y, 0, 1, 0xffffffff, u1, 0};
            q[2] = {x, y1, 0, 1, 0xffffffff, u0, v1};
            q[3] = {x1, y, 0, 1, 0xffffffff, u1, 0};
            q[4] = {x1, y1, 0, 1, 0xffffffff, u1, v1};
            q[5] = {x, y1, 0, 1, 0xffffffff, u0, v1};
            n += 6;
        }
    }
    state.textured = 1;
    state.texture = &font;
    if (n)
        DrawPrimitive(RD_PRIM_TRIANGLELIST, fvf, quads, (u32)n, 0);
    state = saved;
}

/* ---- textures ---- */
s32 Sdl3RenderDevice::CreateTexture(u32 w, u32 h, u32 format, RdTexture **out, u32 *outWidth, u32 *outHeight)
{
    Sdl3Texture *t;
    *out = 0;
    if (format != TEXFMT_RGB565 && format != TEXFMT_ARGB1555 && format != TEXFMT_ARGB4444 && format != TEXFMT_RGBA8)
        return TEXRES_NO_PIXEL_FORMAT;
    if (!w)
        w = 1;
    if (!h)
        h = 1;
    *outWidth = w;
    *outHeight = h;
    t = (Sdl3Texture *)SDL_calloc(1, sizeof(Sdl3Texture));
    if (!t || !(t->pixels = (u16 *)SDL_calloc(w * h, Sdl3_TexelBytes(format)))) {
        SDL_free(t);
        return TEXRES_OUT_OF_MEMORY;
    }
    t->width = w;
    t->height = h;
    if (!Sdl3_MakeGpuTextures(gpu, t, Sdl3_WantedScale(w, h)) || !TrackTexture(t)) {
        Sdl3_FreeGpuTextures(gpu, t);
        SDL_free(t->pixels);
        SDL_free(t);
        return TEXRES_OUT_OF_MEMORY;
    }
    t->scalable = 1;
    t->format = format;
    t->dirty = 1;
    *out = (RdTexture *)t;
    return TEXRES_OK;
}

long Sdl3RenderDevice::LockTexture(RdTexture *texture, u32 access, RdLockedRect *out)
{
    Sdl3Texture *t = (Sdl3Texture *)texture;
    if (!t || !t->pixels)
        return SDL3_E_FAIL; /* a frame capture lives on the GPU only */
    if (access & RD_TEXLOCK_WRITE) {
        WaitUntilUnused(t); /* the batch drew with the texels as they are now */
        t->lockedToWrite = 1;
    }
    out->pixels = t->pixels;
    out->pitch = (s32)(t->width * Sdl3_TexelBytes(t->format));
    out->width = t->width;
    out->height = t->height;
    return 0;
}

long Sdl3RenderDevice::UnlockTexture(RdTexture *texture)
{
    Sdl3Texture *t = (Sdl3Texture *)texture;
    if (t && t->lockedToWrite) {
        t->lockedToWrite = 0;
        t->dirty = 1;
        t->dirtyRegionCount = 0;
    }
    return 0;
}

long Sdl3RenderDevice::CopyTexture(RdTexture *dstTexture, u32 x, u32 y, RdTexture *srcTexture, RdRect *srcRect)
{
    Sdl3Texture *dst = (Sdl3Texture *)dstTexture, *src = (Sdl3Texture *)srcTexture;
    RdRect r;
    s32 row;
    if (!dst || !src || !dst->pixels || !src->pixels || Sdl3_TexelBytes(dst->format) != Sdl3_TexelBytes(src->format))
        return SDL3_E_FAIL;
    if (srcRect)
        r = *srcRect;
    else {
        r.left = r.top = 0;
        r.right = (s32)src->width;
        r.bottom = (s32)src->height;
    }
    if (r.left < 0 || r.top < 0 || r.right > (s32)src->width || r.bottom > (s32)src->height || r.right <= r.left ||
        r.bottom <= r.top || x + (u32)(r.right - r.left) > dst->width || y + (u32)(r.bottom - r.top) > dst->height)
        return SDL3_E_FAIL; /* BltFast's DDERR_INVALIDRECT */
    WaitUntilUnused(dst);
    {
        u32 bytes = Sdl3_TexelBytes(src->format);
        u8 *to = (u8 *)dst->pixels, *from = (u8 *)src->pixels;
        for (row = r.top; row < r.bottom; row++)
            SDL_memmove(to + ((y + (u32)(row - r.top)) * dst->width + x) * bytes,
                        from + ((u32)row * src->width + (u32)r.left) * bytes, (size_t)(r.right - r.left) * bytes);
    }
    dst->dirty = 1;
    dst->dirtyRegionCount = 0;
    return 0;
}

void Sdl3RenderDevice::ReleaseTexture(RdTexture *texture)
{
    Sdl3Texture *t = (Sdl3Texture *)texture;
    if (!t)
        return;
    WaitUntilUnused(t); /* the recorded draws still use it */
    if (state.texture == t)
        state.texture = 0;
    UntrackTexture(t);
    Sdl3_FreeGpuTextures(gpu, t);
    SDL_free(t->pixels);
    SDL_free(t);
}

long Sdl3RenderDevice::CreateFrameCaptureTexture(u32 w, u32 h, RdTexture **out, u32 *outWidth, u32 *outHeight)
{
    Sdl3Texture *t;
    SDL_GPUTextureCreateInfo info;
    *out = 0;
    if (!w || !h || w > width || h > height)
        return SDL3_E_FAIL;
    if (!(t = (Sdl3Texture *)SDL_calloc(1, sizeof(Sdl3Texture))))
        return SDL3_E_FAIL;
    SDL_zero(info);
    info.type = SDL_GPU_TEXTURETYPE_2D;
    info.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM; /* the frames' format, for the copy */
    info.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET; /* colour target: the blit below */
    info.width = w;
    info.height = h;
    info.layer_count_or_depth = 1;
    info.num_levels = 1;
    if (!(t->gpu = SDL_CreateGPUTexture(gpu, &info))) {
        SDL_free(t);
        return SDL3_E_FAIL;
    }
    t->width = *outWidth = w;
    t->height = *outHeight = h;
    *out = (RdTexture *)t;
    return 0;
}

long Sdl3RenderDevice::CopyFrameToTexture(RdTexture *dstTexture, RdRect *dstRect, int fromShown)
{
    Sdl3Texture *dst = (Sdl3Texture *)dstTexture;
    SDL_GPUCommandBuffer *cmd;
    SDL_GPUCopyPass *copy;
    SDL_GPUTextureLocation from, to;
    u32 w, h;
    if (!dst || !dstRect)
        return SDL3_E_FAIL;
    WaitUntilUnused(dst);
    Flush(); /* the frame so far */
    if (!(cmd = Commands()))
        return SDL3_E_FAIL;
    /* the original stretches the whole frame into dstRect; the capture is the frame's size, so this is a copy */
    w = SDL_min((u32)(dstRect->right - dstRect->left), SDL_min(width, dst->width - (u32)dstRect->left));
    h = SDL_min((u32)(dstRect->bottom - dstRect->top), SDL_min(height, dst->height - (u32)dstRect->top));
    SDL_zero(from);
    SDL_zero(to);
    from.texture = frames[fromShown ? current ^ 1 : current];
    to.texture = dst->gpu;
    to.x = (u32)dstRect->left;
    to.y = (u32)dstRect->top;
    if (gpuWidth != width || gpuHeight != height) {
        /* the frame is smaller (or larger) than the window's size the capture is made for (screen percent): stretch it
         * into the capture's rectangle */
        SDL_GPUBlitInfo blit;
        SDL_zero(blit);
        blit.source.texture = from.texture;
        blit.source.w = gpuWidth;
        blit.source.h = gpuHeight;
        blit.destination.texture = dst->gpu;
        blit.destination.x = to.x;
        blit.destination.y = to.y;
        blit.destination.w = w;
        blit.destination.h = h;
        blit.load_op = SDL_GPU_LOADOP_LOAD;
        blit.filter = appliedScale < 100 ? SDL_GPU_FILTER_NEAREST : SDL_GPU_FILTER_LINEAR;
        SDL_BlitGPUTexture(cmd, &blit);
        return 0;
    }
    copy = SDL_BeginGPUCopyPass(cmd);
    SDL_CopyGPUTextureToTexture(copy, &from, &to, w, h, 1, false);
    SDL_EndGPUCopyPass(copy);
    return 0;
}

/* ---- the backend ---- */
static int s_sdl3VideoInit;

static int Sdl3_InitVideo()
{
    if (!s_sdl3VideoInit) {
        if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) /* started by Platform_Init already: this counts a reference */
            return 0;
        s_sdl3VideoInit = 1;
    }
    return 1;
}

#ifdef SDW_ENABLE_VR
static void Sdl3_LimitFrameRate();

static void Sdl3_InvertRigid(const float *view, float *object)
{
    int r, c;
    SDL_zeroa(object);
    for (r = 0; r < 3; r++)
        for (c = 0; c < 3; c++)
            object[r * 4 + c] = view[c * 4 + r];
    object[15] = 1.0f;
    object[12] = -(view[12] * object[0] + view[13] * object[4] + view[14] * object[8]);
    object[13] = -(view[12] * object[1] + view[13] * object[5] + view[14] * object[9]);
    object[14] = -(view[12] * object[2] + view[13] * object[6] + view[14] * object[10]);
}

static void Sdl3_ViewAtPosition(const float *rotationView, const float position[3], float *view)
{
    SDL_memcpy(view, rotationView, sizeof(float) * 16);
    view[12] = -(position[0] * view[0] + position[1] * view[4] + position[2] * view[8]);
    view[13] = -(position[0] * view[1] + position[1] * view[5] + position[2] * view[9]);
    view[14] = -(position[0] * view[2] + position[1] * view[6] + position[2] * view[10]);
}

/* Build the camera-to-world basis used by Sdl3_ViewAtPosition.  The native
 * world uses a right-handed camera convention where column 2 is the opposite
 * of the forward vector. */
static int Sdl3_BuildOrbitLookAt(const float camera[3], const float pivot[3], float *rotation, float *aimError)
{
    float forward[3], right[3], up[3];
    float length;
    forward[0] = pivot[0] - camera[0];
    forward[1] = pivot[1] - camera[1];
    forward[2] = pivot[2] - camera[2];
    length = SDL_sqrtf(forward[0] * forward[0] + forward[1] * forward[1] + forward[2] * forward[2]);
    if (length < 0.0001f)
        return 0;
    forward[0] /= length; forward[1] /= length; forward[2] /= length;
    right[0] = -forward[2];
    right[1] = 0.0f;
    right[2] = forward[0];
    length = SDL_sqrtf(right[0] * right[0] + right[2] * right[2]);
    if (length < 0.0001f) {
        right[0] = 1.0f; right[1] = 0.0f; right[2] = 0.0f;
    } else {
        right[0] /= length; right[2] /= length;
    }
    up[0] = right[1] * forward[2] - right[2] * forward[1];
    up[1] = right[2] * forward[0] - right[0] * forward[2];
    up[2] = right[0] * forward[1] - right[1] * forward[0];
    SDL_zeroa(rotation);
    rotation[0] = right[0]; rotation[1] = right[1]; rotation[2] = right[2];
    rotation[4] = up[0]; rotation[5] = up[1]; rotation[6] = up[2];
    rotation[8] = -forward[0]; rotation[9] = -forward[1]; rotation[10] = -forward[2];
    rotation[15] = 1.0f;
    if (aimError)
        *aimError = SDL_fabsf(forward[0] * (-rotation[8]) + forward[1] * (-rotation[9]) +
                              forward[2] * (-rotation[10]) - 1.0f);
    return 1;
}

static void Sdl3_RunOrbitSelfTest(void)
{
    static int done;
    const float pi = 3.1415926535f;
    if (done || !SDL_getenv("SDW_VR_ORBIT_SELF_TEST") || SDL_getenv("SDW_VR_ORBIT_SELF_TEST")[0] != '1')
        return;
    done = 1;
    for (int degrees = 0; degrees <= 360; degrees += 45) {
        float pivot[3] = {17.0f, 4.0f, -23.0f};
        float camera[3] = {pivot[0] + 3.0f * SDL_sinf(degrees * pi / 180.0f),
                           pivot[1] + 1.6f,
                           pivot[2] + 3.0f * SDL_cosf(degrees * pi / 180.0f)};
        float rotation[16], error;
        if (!Sdl3_BuildOrbitLookAt(camera, pivot, rotation, &error) || error > 0.0001f) {
            SDL_Log("SheepDogVR orbit self-test FAILED at %d degrees (aim %.7f)", degrees, (double)error);
            return;
        }
        float d01 = rotation[0]*rotation[4] + rotation[1]*rotation[5] + rotation[2]*rotation[6];
        float d02 = rotation[0]*rotation[8] + rotation[1]*rotation[9] + rotation[2]*rotation[10];
        float d12 = rotation[4]*rotation[8] + rotation[5]*rotation[9] + rotation[6]*rotation[10];
        float det = rotation[0] * (rotation[5]*rotation[10] - rotation[6]*rotation[9])
                  - rotation[4] * (rotation[1]*rotation[10] - rotation[2]*rotation[9])
                  + rotation[8] * (rotation[1]*rotation[6] - rotation[2]*rotation[5]);
        if (SDL_fabsf(det - 1.0f) > 0.0001f || SDL_fabsf(d01) > 0.0001f ||
            SDL_fabsf(d02) > 0.0001f || SDL_fabsf(d12) > 0.0001f) {
            SDL_Log("SheepDogVR orbit self-test FAILED at %d degrees (det %.7f dot %.7f %.7f %.7f)",
                    degrees, (double)det, (double)d01, (double)d02, (double)d12);
            return;
        }
        float view[16];
        Sdl3_ViewAtPosition(rotation, camera, view);
        float viewX = pivot[0]*view[0] + pivot[1]*view[4] + pivot[2]*view[8] + view[12];
        float viewY = pivot[0]*view[1] + pivot[1]*view[5] + pivot[2]*view[9] + view[13];
        if (SDL_fabsf(viewX) > 0.0001f || SDL_fabsf(viewY) > 0.0001f) {
            SDL_Log("SheepDogVR orbit self-test FAILED at %d degrees (pivot view %.7f %.7f)",
                    degrees, (double)viewX, (double)viewY);
            return;
        }
    }
    SDL_Log("SheepDogVR orbit self-test PASS: LookAt, radius, aim, orthogonality and determinant at 0..360 degrees");
}

static float Sdl3_VrSetting(const char *name, float fallback)
{
    const char *value = SDL_getenv(name);
    if (value && value[0] != '\0')
        return (float)SDL_atof(value);
    return fallback;
}

static void Sdl3_RunFirstPersonTransformSelfTest(void)
{
    static int done;
    const float pi = 3.1415926535f;
    if (done || !SDL_getenv("SDW_VR_FIRSTPERSON_SELF_TEST") ||
        SDL_getenv("SDW_VR_FIRSTPERSON_SELF_TEST")[0] != '1')
        return;
    done = 1;
    for (int degrees = 0; degrees < 360; degrees += 45) {
        float yaw = degrees * pi / 180.0f;
        float c = SDL_cosf(yaw), s = SDL_sinf(yaw);
        float rigRotation[16], eyeView[16], rigView[16], finalView[16], camera[16];
        float position[3] = {1234.0f, 256.0f, -987.0f};
        SDL_zeroa(rigRotation);
        rigRotation[0] = 1.0f; rigRotation[5] = 1.0f;
        rigRotation[10] = 1.0f; rigRotation[15] = 1.0f;
        Sdl3_ViewAtPosition(rigRotation, position, rigView);
        SDL_zeroa(eyeView);
        /* Synthetic pure head rotation with zero local head translation. */
        eyeView[0] = c; eyeView[2] = -s;
        eyeView[5] = 1.0f;
        eyeView[8] = s; eyeView[10] = c; eyeView[15] = 1.0f;
        /* Sdl3_MatMul uses the renderer's historical argument convention:
         * this call produces the mathematical EyeView * RigView product. */
        Sdl3_MatMul(rigView, eyeView, finalView);
        Sdl3_InvertRigid(finalView, camera);
        float error = SDL_sqrtf((camera[12] - position[0]) * (camera[12] - position[0]) +
                                (camera[13] - position[1]) * (camera[13] - position[1]) +
                                (camera[14] - position[2]) * (camera[14] - position[2]));
        if (error > 0.001f) {
            SDL_Log("SheepDogVR first-person transform self-test FAILED at %d degrees: position error %.6f",
                    degrees, (double)error);
            return;
        }

        /* The native world is converted with z' = -z.  A historical body
         * heading h therefore has native forward (-sin(h), cos(h)), while the
         * camera view basis uses (sin(yaw), -cos(yaw)).  The first-person rig
         * must use yaw = h + pi so the body and camera share one forward axis. */
        const float cameraYaw = yaw + pi;
        const float bodyForwardX = -SDL_sinf(yaw);
        const float bodyForwardZ = SDL_cosf(yaw);
        const float cameraForwardX = SDL_sinf(cameraYaw);
        const float cameraForwardZ = -SDL_cosf(cameraYaw);
        const float forwardDot = bodyForwardX * cameraForwardX + bodyForwardZ * cameraForwardZ;
        if (SDL_fabsf(forwardDot - 1.0f) > 0.0001f) {
            SDL_Log("SheepDogVR first-person transform self-test FAILED at %d degrees: body/camera forward dot %.7f",
                    degrees, (double)forwardDot);
            return;
        }
    }
    SDL_Log("SheepDogVR first-person transform self-test PASS: head position and body/camera forward frame at 0..315 degrees");
}

static const char *Sdl3_VrCameraMode()
{
    const char *mode = SDL_getenv("SDW_VR_CAMERA_MODE");
    return mode && mode[0] ? mode : "legacy";
}

void Sdl3RenderDevice::PrepareVrRig(float *rigView)
{
    int axes[5] = {0};
    unsigned char buttons[12] = {0};
    const char *mode = Sdl3_VrCameraMode();
    float orientation[16];
    float cameraPose[16];
    float position[3];
    float yawStep = Sdl3_VrSetting("SDW_VR_SNAP_DEGREES", 30.0f) * 3.1415926535f / 180.0f;
    float height = Sdl3_VrSetting("SDW_VR_CAMERA_HEIGHT", 64.0f);
    float rear = Sdl3_VrSetting("SDW_VR_CAMERA_REAR", 128.0f);

    if (!vrCameraInitialized) {
        SDL_memcpy(vrInitialGameplayView, matrices[1], sizeof(vrInitialGameplayView));
        vrCameraInitialized = 1;
        SDL_Log("SheepD3D VR: camera mode %s, height %.1f, rear %.1f, snap %.1f degrees",
                mode, height, rear, yawStep * 180.0f / 3.1415926535f);
    }

    if (SDL_strcmp(mode, "independent") == 0) {
        SDL_memcpy(orientation, vrInitialGameplayView, sizeof(orientation));
        Sdl3_InvertRigid(matrices[1], cameraPose);
        position[0] = cameraPose[12];
        position[1] = cameraPose[13];
        position[2] = cameraPose[14];

        /* Apply height/rear in the frozen rig's local axes. */
        position[0] += height * cameraPose[4] + rear * cameraPose[8];
        position[1] += height * cameraPose[5] + rear * cameraPose[9];
        position[2] += height * cameraPose[6] + rear * cameraPose[10];

        if (Platform_ReadJoystick(axes, buttons, 12)) {
            int right = axes[3];
            if (SDL_abs(right) > 30000) {
                if (!vrRightStickLatched)
                    vrRigYaw += right > 0 ? -yawStep : yawStep;
                vrRightStickLatched = 1;
            } else {
                vrRightStickLatched = 0;
            }
        }
        {
            float yaw[16];
            SDL_zeroa(yaw);
            yaw[0] = yaw[10] = yaw[15] = SDL_cosf(vrRigYaw);
            yaw[5] = 1.0f;
            yaw[2] = -SDL_sinf(vrRigYaw);
            yaw[8] = SDL_sinf(vrRigYaw);
            Sdl3_MatMul(yaw, orientation, orientation);
        }
        Sdl3_ViewAtPosition(orientation, position, rigView);
    } else if (SDL_strcmp(mode, "fixed") == 0) {
        SDL_memcpy(rigView, vrInitialGameplayView, sizeof(vrInitialGameplayView));
    } else {
        SDL_memcpy(rigView, matrices[1], sizeof(matrices[1]));
    }
}

void Sdl3RenderDevice::PrepareNativeWorldRig(float *rigView)
{
    int axes[5] = {0};
    unsigned char buttons[12] = {0};
    float yawStep = Sdl3_VrSetting("SDW_VR_SNAP_DEGREES", 30.0f) * 3.1415926535f / 180.0f;
    float move = Sdl3_VrSetting("SDW_VR_NATIVE_MOVE_METERS_PER_FRAME", 0.05f) *
                 Sdl3_VrSetting("SDW_VR_WORLD_UNITS_PER_METER", 256.0f);
    if (Platform_ReadJoystick(axes, buttons, 12)) {
        float forward = -(float)axes[1] / 32768.0f;
        float strafe = (float)axes[0] / 32768.0f;
        nativeRigX += (strafe * SDL_cosf(nativeRigYaw) - forward * SDL_sinf(nativeRigYaw)) * move;
        nativeRigZ += (strafe * SDL_sinf(nativeRigYaw) + forward * SDL_cosf(nativeRigYaw)) * move;
        if (SDL_abs(axes[3]) > 30000) {
            if (!nativeRigRightStickLatched)
                nativeRigYaw += axes[3] > 0 ? -yawStep : yawStep;
            nativeRigRightStickLatched = 1;
        } else {
            nativeRigRightStickLatched = 0;
        }
    }
    {
        float rotation[16], position[3] = {nativeRigX, 0.0f, nativeRigZ};
        float c = SDL_cosf(nativeRigYaw), s = SDL_sinf(nativeRigYaw);
        SDL_zeroa(rotation);
        rotation[0] = rotation[10] = rotation[5] = rotation[15] = 1.0f;
        rotation[5] = 1.0f;
        rotation[2] = -s;
        rotation[8] = s;
        Sdl3_ViewAtPosition(rotation, position, rigView);
    }
}

void Sdl3RenderDevice::PrepareNativeGameplayRig(float *rigView)
{
    int axes[5] = {0};
    unsigned char buttons[12] = {0};
    const float pi = 3.1415926535f;
    const float units = Sdl3_VrSetting("SDW_VR_WORLD_UNITS_PER_METER", 256.0f);
    const float yawStep = Sdl3_VrSetting("SDW_VR_SNAP_DEGREES", 30.0f) * 3.1415926535f / 180.0f;
    const float follow = SDL_max(0.0f, SDL_min(1.0f, Sdl3_VrSetting("SDW_VR_GAMEPLAY_FOLLOW", 0.25f)));
    const float configuredHeight = Sdl3_VrSetting("SDW_VR_GAMEPLAY_HEIGHT", 1.6f) * units;
    const float configuredRear = Sdl3_VrSetting("SDW_VR_GAMEPLAY_REAR", 3.0f) * units;
    const float configuredPitch = Sdl3_VrSetting("SDW_VR_GAMEPLAY_PITCH_DEG", 10.0f) * pi / 180.0f;
    const float spring = SDL_max(0.0f, Sdl3_VrSetting("SDW_VR_GAMEPLAY_SPRING", 12.0f));
    float wolf[3] = {0.0f, 0.0f, 0.0f};
    float targetX, targetY, targetZ;
    int wolfValid = 0;
    static Uint64 lastTicks;
    Uint64 now = SDL_GetTicksNS();
    Sdl3_RunOrbitSelfTest();
    float dt = lastTicks ? (float)(now - lastTicks) / 1000000000.0f : 1.0f / 72.0f;
    lastTicks = now;
    dt = SDL_max(0.0f, SDL_min(0.1f, dt));

    if (!nativeGameplayInitialized) {
        nativeGameplayHeight = configuredHeight;
        nativeGameplayRear = configuredRear;
        nativeGameplayYaw = Sdl3_VrSetting("SDW_VR_GAMEPLAY_INITIAL_YAW_DEG", 0.0f) * pi / 180.0f;
        nativeGameplayPitch = configuredPitch;
        nativeGameplayYawVelocity = nativeGameplayRearVelocity = 0.0f;
        nativeGameplayInitialized = 1;
    }
    if (VR_GetWolfPosition(wolf)) {
        wolfValid = 1;
        targetX = wolf[0] - nativeWorldOrigin[0];
        targetY = -(wolf[1] - nativeWorldOrigin[1]);
        targetZ = -(wolf[2] - nativeWorldOrigin[2]);
        if (nativeGameplayX == 0.0f && nativeGameplayY == 0.0f && nativeGameplayZ == 0.0f) {
            nativeGameplayX = targetX;
            nativeGameplayY = targetY;
            nativeGameplayZ = targetZ;
        } else {
            const float pivotFollow = 1.0f - SDL_expf(-follow * 72.0f * dt);
            nativeGameplayX += (targetX - nativeGameplayX) * pivotFollow;
            nativeGameplayZ += (targetZ - nativeGameplayZ) * pivotFollow;
            const float verticalDeadband = Sdl3_VrSetting("SDW_VR_GAMEPLAY_VERTICAL_DEADBAND", 0.5f) * units;
            if (SDL_fabsf(targetY - nativeGameplayY) > verticalDeadband) {
                const float verticalFollow = 1.0f - SDL_expf(-Sdl3_VrSetting("SDW_VR_GAMEPLAY_VERTICAL_FOLLOW", 3.0f) * dt);
                nativeGameplayY += (targetY - nativeGameplayY) * SDL_max(0.0f, SDL_min(1.0f, verticalFollow));
            }
        }
    }
    if (Platform_ReadJoystick(axes, buttons, 12)) {
        /* Gameplay deliberately reads only the right stick. The left stick
         * remains exclusively available to Ralph's original input path. */
        const float deadzone = SDL_max(0.0f, SDL_min(0.95f, Sdl3_VrSetting("SDW_VR_GAMEPLAY_DEADZONE", 0.15f)));
        const char *turnMode = SDL_getenv("SDW_VR_GAMEPLAY_TURN_MODE");
        float rightX = SDL_max(-1.0f, SDL_min(1.0f, (float)axes[3] / 65535.0f));
        float rightY = SDL_max(-1.0f, SDL_min(1.0f, (float)axes[4] / 65535.0f));
        static unsigned inputTraceFrame;
        if (SDL_getenv("SDW_VR_INPUT_TRACE") && SDL_getenv("SDW_VR_INPUT_TRACE")[0] == '1' &&
            (inputTraceFrame++ % 60) == 0)
            SDL_Log("SheepDogVR right stick: raw=(%d,%d) normalized=(%.4f,%.4f) deadzone=%.3f mode=%s",
                    axes[3], axes[4], (double)rightX, (double)rightY, (double)deadzone,
                    turnMode ? turnMode : "analog");
        const float turnAccel = Sdl3_VrSetting("SDW_VR_GAMEPLAY_TURN_ACCEL_DEG_PER_SEC2", 360.0f) * pi / 180.0f;
        const float turnSpeed = Sdl3_VrSetting("SDW_VR_GAMEPLAY_TURN_DEG_PER_SEC", 100.0f) * pi / 180.0f;
        float targetYawVelocity = 0.0f;
        if (SDL_fabsf(rightX) > deadzone) {
            if (turnMode && SDL_strcmp(turnMode, "snap") == 0) {
                if (!nativeGameplayRightStickLatched)
                    nativeGameplayYaw += rightX > 0.0f ? -yawStep : yawStep;
                nativeGameplayRightStickLatched = 1;
            } else {
                float sign = rightX < 0.0f ? -1.0f : 1.0f;
                float magnitude = (SDL_fabsf(rightX) - deadzone) / (1.0f - deadzone);
                targetYawVelocity = -sign * magnitude * turnSpeed;
            }
        } else {
            nativeGameplayRightStickLatched = 0;
        }
        if (!turnMode || SDL_strcmp(turnMode, "snap") != 0) {
            float delta = targetYawVelocity - nativeGameplayYawVelocity;
            float step = turnAccel * dt;
            nativeGameplayYawVelocity += SDL_max(-step, SDL_min(step, delta));
            nativeGameplayYaw += nativeGameplayYawVelocity * dt;
        }
        const char *verticalMode = SDL_getenv("SDW_VR_GAMEPLAY_VERTICAL");
        if (SDL_fabsf(rightY) > deadzone) {
            float magnitude = (SDL_fabsf(rightY) - deadzone) / (1.0f - deadzone);
            if (verticalMode && SDL_strcmp(verticalMode, "tilt") == 0) {
                float minPitch = Sdl3_VrSetting("SDW_VR_GAMEPLAY_MIN_PITCH_DEG", -25.0f) * pi / 180.0f;
                float maxPitch = Sdl3_VrSetting("SDW_VR_GAMEPLAY_MAX_PITCH_DEG", 35.0f) * pi / 180.0f;
                float targetPitch = rightY < 0.0f ? maxPitch : minPitch;
                nativeGameplayPitch += (targetPitch - nativeGameplayPitch) *
                                       SDL_max(0.0f, SDL_min(1.0f, spring * dt * magnitude));
            } else {
                nativeGameplayRearVelocity += (rightY < 0.0f ? -1.0f : 1.0f) * magnitude *
                                              Sdl3_VrSetting("SDW_VR_GAMEPLAY_DISTANCE_METERS_PER_SEC", 1.5f) * units * dt;
            }
        } else if (verticalMode && SDL_strcmp(verticalMode, "tilt") == 0) {
            nativeGameplayPitch += (configuredPitch - nativeGameplayPitch) * SDL_max(0.0f, SDL_min(1.0f, spring * dt));
        }
        if (!verticalMode || SDL_strcmp(verticalMode, "tilt") != 0) {
            const float rearMin = Sdl3_VrSetting("SDW_VR_GAMEPLAY_MIN_REAR", 1.0f) * units;
            const float rearMax = Sdl3_VrSetting("SDW_VR_GAMEPLAY_MAX_REAR", 8.0f) * units;
            const float rearAccel = Sdl3_VrSetting("SDW_VR_GAMEPLAY_DISTANCE_ACCEL_METERS_PER_SEC2", 8.0f) * units;
            nativeGameplayRearVelocity = SDL_max(-rearAccel * dt, SDL_min(rearAccel * dt, nativeGameplayRearVelocity));
            float desiredRear = nativeGameplayRear + nativeGameplayRearVelocity;
            desiredRear = SDL_max(rearMin, SDL_min(rearMax, desiredRear));
            nativeGameplayRear += (desiredRear - nativeGameplayRear) * SDL_max(0.0f, SDL_min(1.0f, spring * dt));
            if (SDL_fabsf(rightY) <= deadzone)
                nativeGameplayRearVelocity *= SDL_max(0.0f, 1.0f - spring * dt);
        }
        int recenterButton = SDL_getenv("SDW_VR_GAMEPLAY_RECENTER_BUTTON") ?
                                 SDL_atoi(SDL_getenv("SDW_VR_GAMEPLAY_RECENTER_BUTTON")) : -1;
        if (recenterButton >= 0 && recenterButton < 12) {
            if (buttons[recenterButton] && !nativeGameplayRecenterHeld) {
                float wolfYaw = 0.0f;
                if (VR_GetWolfYaw(&wolfYaw))
                    nativeGameplayYaw = -(wolfYaw * 2.0f * pi / 4096.0f);
                else
                    nativeGameplayYaw = 0.0f;
                nativeGameplayYawVelocity = 0.0f;
            }
            nativeGameplayRecenterHeld = buttons[recenterButton] != 0;
        }
        if (verticalMode && SDL_strcmp(verticalMode, "tilt") == 0) {
            float minPitch = Sdl3_VrSetting("SDW_VR_GAMEPLAY_MIN_PITCH_DEG", -25.0f) * pi / 180.0f;
            float maxPitch = Sdl3_VrSetting("SDW_VR_GAMEPLAY_MAX_PITCH_DEG", 35.0f) * pi / 180.0f;
            nativeGameplayPitch = SDL_max(minPitch, SDL_min(maxPitch, nativeGameplayPitch));
        }
    }
    s_nativeGameplayYawForInput = nativeGameplayYaw;
    {
        float rotation[16], position[3];
        float pivot[3] = {nativeGameplayX, nativeGameplayY, nativeGameplayZ};
        float aimError = 0.0f;
        /* The orbit is defined in native-world space.  Its orientation is
         * derived from the resulting camera position, so it cannot diverge
         * from the point it is supposed to frame. */
        position[0] = pivot[0] + nativeGameplayRear * SDL_sinf(nativeGameplayYaw);
        position[1] = pivot[1] + nativeGameplayHeight;
        position[2] = pivot[2] + nativeGameplayRear * SDL_cosf(nativeGameplayYaw);
        if (!Sdl3_BuildOrbitLookAt(position, pivot, rotation, &aimError))
            SDL_zeroa(rotation);
        if (SDL_getenv("SDW_VR_ORBIT_TRACE") && SDL_getenv("SDW_VR_ORBIT_TRACE")[0] == '1') {
            static unsigned orbitTraceFrame;
            if ((orbitTraceFrame++ % 60) == 0) {
                const float d01 = rotation[0]*rotation[4] + rotation[1]*rotation[5] + rotation[2]*rotation[6];
                const float d02 = rotation[0]*rotation[8] + rotation[1]*rotation[9] + rotation[2]*rotation[10];
                const float d12 = rotation[4]*rotation[8] + rotation[5]*rotation[9] + rotation[6]*rotation[10];
                const float det = rotation[0] * (rotation[5]*rotation[10] - rotation[6]*rotation[9])
                                - rotation[4] * (rotation[1]*rotation[10] - rotation[2]*rotation[9])
                                + rotation[8] * (rotation[1]*rotation[6] - rotation[2]*rotation[5]);
                float dx = pivot[0] - position[0], dy = pivot[1] - position[1], dz = pivot[2] - position[2];
                float length = SDL_sqrtf(dx*dx + dy*dy + dz*dz);
                float forwardDot = length > 0.0001f ? ((-rotation[8]) * dx + (-rotation[9]) * dy + (-rotation[10]) * dz) / length : 0.0f;
                SDL_Log("SheepDogVR orbit: yaw=%.2f deg pivot=(%.2f,%.2f,%.2f) pos=(%.2f,%.2f,%.2f) radius=%.2f aim=%.6f forwardDot=%.6f det=%.6f dot=(%.6f,%.6f,%.6f)",
                        (double)(nativeGameplayYaw * 180.0f / pi),
                        (double)pivot[0], (double)pivot[1], (double)pivot[2],
                        (double)position[0], (double)position[1], (double)position[2],
                        (double)nativeGameplayRear, (double)aimError, (double)forwardDot, (double)det,
                        (double)d01, (double)d02, (double)d12);
                if (wolfValid)
                    SDL_Log("SheepDogVR orbit Ralph raw=(%.2f,%.2f,%.2f) nativePivot=(%.2f,%.2f,%.2f)",
                            (double)wolf[0], (double)wolf[1], (double)wolf[2],
                            (double)pivot[0], (double)pivot[1], (double)pivot[2]);
            }
        }
        const char *collision = SDL_getenv("SDW_VR_GAMEPLAY_COLLISION");
        if (!collision || collision[0] != '0') {
            Vec3s pivot, angles;
            pivot.x = (s16)(nativeGameplayX + nativeWorldOrigin[0]);
            pivot.y = (s16)(nativeWorldOrigin[1] - nativeGameplayY);
            pivot.z = (s16)(nativeWorldOrigin[2] - nativeGameplayZ);
            angles.x = 0;
            angles.y = (s16)((nativeGameplayYaw + pi) * 4096.0f / (2.0f * pi));
            angles.z = 0;
            s16 clear = Camera_FindClearDistance(&pivot, &angles, (s16)SDL_min(nativeGameplayRear, 32000.0f));
            if (clear > 0 && clear < nativeGameplayRear) {
                float collisionRear = (float)clear;
                nativeGameplayRear += (collisionRear - nativeGameplayRear) * SDL_max(0.0f, SDL_min(1.0f, spring * dt));
            }
        }
        position[0] = pivot[0] + nativeGameplayRear * SDL_sinf(nativeGameplayYaw);
        position[1] = pivot[1] + nativeGameplayHeight;
        position[2] = pivot[2] + nativeGameplayRear * SDL_cosf(nativeGameplayYaw);
        Sdl3_BuildOrbitLookAt(position, pivot, rotation, &aimError);
        Sdl3_ViewAtPosition(rotation, position, rigView);
    }
}

void Sdl3RenderDevice::PrepareNativeFirstPersonRig(float *rigView, bool allowWalkBob, bool allowToon)
{
    const float pi = 3.1415926535f;
    const float units = Sdl3_VrSetting("SDW_VR_WORLD_UNITS_PER_METER", 256.0f);
    const float fallbackHeight = Sdl3_VrSetting("SDW_VR_FIRSTPERSON_HEIGHT", 1.6f) * units;
    const float heightOffset = Sdl3_VrSetting("SDW_VR_FIRSTPERSON_EYE_HEIGHT_OFFSET", 0.0f) * units;
    const float forwardOffset = Sdl3_VrSetting("SDW_VR_FIRSTPERSON_EYE_FORWARD_OFFSET", 0.0f) * units;
    const int wheelScene = VR_NativeFpsGetScene() == SCENE_WHEEL;
    const float wheelYawCorrection = wheelScene ? pi : 0.0f;
    float wolf[3] = {0.0f, 0.0f, 0.0f};
    float eyeOffset[3] = {0.0f, 0.0f, 0.0f};
    float skeletonMinY = 0.0f, skeletonMaxY = 0.0f;
    int wolfValid = 0;

    Sdl3_RunFirstPersonTransformSelfTest();

    const float nativeFpsYaw = VR_NativeFpsGetYaw();
    /* The historical body forward is converted from +Z/-Z into native world
     * by z' = -z.  The camera therefore needs the opposite half-turn to look
     * along Ralph's anatomical forward axis.  This changes only the camera
     * frame; rot.y, locomotion, interactions and attachments remain historical. */
    const float nativeCameraYaw = nativeFpsYaw + pi + wheelYawCorrection;
    if (VR_GetWolfPosition(wolf)) {
        wolfValid = 1;
        /* Use Ralph's simulated world position directly. No smoothing, orbit,
         * collision probe, or animated camera transform is applied here. */
        if (!VR_GetWolfEyeOffset(eyeOffset, &skeletonMinY, &skeletonMaxY))
            eyeOffset[1] = -fallbackHeight;
        nativeGameplayX = wolf[0] + eyeOffset[0] - nativeWorldOrigin[0];
        nativeGameplayY = -(wolf[1] + eyeOffset[1] - nativeWorldOrigin[1]);
        nativeGameplayZ = -(wolf[2] + eyeOffset[2] - nativeWorldOrigin[2]);
    }
    // Use one translation for the pair. Keep the existing per-eye OpenXR poses.
    const auto &neck=VrNeck();
    const bool toon=allowToon && wolfValid && !wheelScene && Options_ToonCamera() &&
        neck.valid && neck.scene==VR_NativeFpsGetScene() &&
        SDL_fabsf(neck.xyz[0])<1e6f && SDL_fabsf(neck.xyz[1])<1e6f && SDL_fabsf(neck.xyz[2])<1e6f;
    if (toon) {
        nativeGameplayX=neck.xyz[0]-nativeWorldOrigin[0];
        nativeGameplayY=-(neck.xyz[1]-nativeWorldOrigin[1])+neck.lift;
        nativeGameplayZ=-(neck.xyz[2]-nativeWorldOrigin[2]);
    }
    s_nativeGameplayYawForInput = nativeFpsYaw;
    float walkOffset = 0.0f;
    const char *walkBob = SDL_getenv("SDW_VR_WALK_BOB");
    const VrPlayerOptions *preferences = Options_VrMenuEnabled() ? Options_VrPreferences() : nullptr;
    const bool walkBobEnabled = preferences ? preferences->walkBob != 0 : walkBob && SDL_strcmp(walkBob, "1") == 0;
    if (!toon && allowWalkBob && wolfValid && walkBobEnabled) {
        const float meters = preferences ? preferences->walkBobMm / 1000.0f :
                             Sdl3_VrSetting("SDW_VR_WALK_BOB_METERS", 0.008f);
        if (meters > 0.0f) {
            const float amplitude = SDL_min(meters, 0.025f) * units;
            walkOffset = amplitude * SDL_sinf(2.0f * pi * VR_GetWolfWalkStepPhase());
        }
    }
    {
        float rotation[16];
        float c = SDL_cosf(nativeCameraYaw), s = SDL_sinf(nativeCameraYaw);
        // Both eyes compose their tracked poses with this same world-space offset.
        float position[3] = {nativeGameplayX, nativeGameplayY + heightOffset + walkOffset,
                             nativeGameplayZ + forwardOffset};
        SDL_zeroa(rotation);
        rotation[0] = c; rotation[2] = -s;
        rotation[5] = 1.0f;
        rotation[8] = s; rotation[10] = c; rotation[15] = 1.0f;
        Sdl3_ViewAtPosition(rotation, position, rigView);
        if (SDL_getenv("SDW_VR_BODY_YAW_TRACE") && SDL_getenv("SDW_VR_BODY_YAW_TRACE")[0] == '1') {
            static unsigned basisTraceFrame;
            if ((basisTraceFrame++ % 60) == 0)
                SDL_Log("SheepDogVR rig basis: bodyYaw=%.2f cameraYaw=%.2f offset=180.00 up=(%.3f,%.3f,%.3f) pitch=0 roll=0",
                        (double)(nativeFpsYaw * 180.0f / pi),
                        (double)(nativeCameraYaw * 180.0f / pi),
                        (double)rotation[1], (double)rotation[5], (double)rotation[9]);
        }
        if (SDL_getenv("SDW_VR_FIRSTPERSON_TRACE") && SDL_getenv("SDW_VR_FIRSTPERSON_TRACE")[0] == '1') {
            static unsigned traceFrame;
            if ((traceFrame++ % 60) == 0 && wolfValid) {
                const float bodyForwardX = -SDL_sinf(nativeFpsYaw);
                const float bodyForwardZ = SDL_cosf(nativeFpsYaw);
                const float cameraForwardX = SDL_sinf(nativeCameraYaw);
                const float cameraForwardZ = -SDL_cosf(nativeCameraYaw);
                const float forwardDot = bodyForwardX * cameraForwardX + bodyForwardZ * cameraForwardZ;
                SDL_Log("SheepDogVR firstperson rig: RalphRaw=(%.2f,%.2f,%.2f) rig=(%.2f,%.2f,%.2f) bodyYaw=%.2f cameraYaw=%.2f wheelCorrection=%.2f forwardBodyNative=(%.3f,%.3f) forwardCamera=(%.3f,%.3f) dot=%.6f height=%.3f units=%.3f",
                        wolf[0], wolf[1], wolf[2], position[0], position[1], position[2],
                        (double)(nativeFpsYaw * 180.0f / pi), (double)(nativeCameraYaw * 180.0f / pi),
                        (double)(wheelYawCorrection * 180.0f / pi),
                        (double)bodyForwardX, (double)bodyForwardZ,
                        (double)cameraForwardX, (double)cameraForwardZ, (double)forwardDot,
                        (double)(eyeOffset[1] / units), (double)units);
                if (VR_GetWolfEyeOffset(eyeOffset, &skeletonMinY, &skeletonMaxY))
                    SDL_Log("SheepDogVR Ralph eye anchor: restOffset=(%.2f,%.2f,%.2f) skeletonY=(%.2f,%.2f) configOffsets=(%.3f,%.3f)",
                            eyeOffset[0], eyeOffset[1], eyeOffset[2], skeletonMinY, skeletonMaxY,
                            (double)(heightOffset / units), (double)(forwardOffset / units));
            }
        }
        if (wheelScene && SDL_getenv("SDW_VR_FIRSTPERSON_TRACE") && SDL_getenv("SDW_VR_FIRSTPERSON_TRACE")[0] == '1') {
            static int wheelLogged;
            if (!wheelLogged) {
                const float baseForwardX = SDL_sinf(nativeFpsYaw + pi);
                const float baseForwardZ = -SDL_cosf(nativeFpsYaw + pi);
                const float correctedForwardX = SDL_sinf(nativeCameraYaw);
                const float correctedForwardZ = -SDL_cosf(nativeCameraYaw);
                const float dot = baseForwardX * correctedForwardX + baseForwardZ * correctedForwardZ;
                SDL_Log("SheepDogVR Wheel orientation self-test: correction=180.00deg baseForward=(%.5f,%.5f) correctedForward=(%.5f,%.5f) dotBase=%.5f expected=-1.00000",
                        (double)baseForwardX, (double)baseForwardZ,
                        (double)correctedForwardX, (double)correctedForwardZ,
                        (double)dot);
                wheelLogged = 1;
            }
        }
    }
}

int Sdl3RenderDevice::MirrorVrEye(SDL_GPUCommandBuffer *cmd, SDL_GPUTexture *source,
                                  u32 sourceWidth, u32 sourceHeight)
{
    static int mirrorWarned;
    const char *enabled = SDL_getenv("SDW_VR_DESKTOP_MIRROR");
    if (!enabled)
        enabled = SDL_getenv("SDW_VR_MIRROR");
    Uint32 swapWidth = 0, swapHeight = 0;
    SDL_GPUTexture *swapchain = 0;
    if (Options_Polish()) {
        if (!Options_Extra(VX_MIRROR)) return 1;
        const int wanted = Options_MirrorWidth();
        if (wanted != lastMirrorWidth) {
            if (SDL_SetWindowSize(window, wanted, wanted * 9 / 16)) lastMirrorWidth = wanted;
        }
    } else if (!enabled || SDL_strcmp(enabled, "1") != 0)
        return 1;
    const char *imageHandoff = SDL_getenv("SDW_VR_XR_IMAGE_HANDOFF_FIX");
    if (!imageHandoff || SDL_strcmp(imageHandoff, "1") != 0) {
        if (!mirrorWarned++)
            SDL_Log("SheepDogVR PC mirror disabled: source image ownership requires SDW_VR_XR_IMAGE_HANDOFF_FIX=1");
        return 0;
    }
    if (!cmd || !source || !sourceWidth || !sourceHeight) return 1;
    if (!vrDesktopMirrorPipeline) {
        const SDL_GPUTextureFormat format = SDL_GetGPUSwapchainTextureFormat(gpu, window);
        vrDesktopMirrorPipeline = CreateVrCompositionPipeline(format);
        if (!vrDesktopMirrorPipeline) {
            if (!mirrorWarned++)
                SDL_Log("SheepDogVR PC mirror: no pipeline for the window format: %s", SDL_GetError());
            return 0;
        }
    }
    if (!SDL_WaitAndAcquireGPUSwapchainTexture(cmd, window, &swapchain, &swapWidth, &swapHeight) ||
        !swapchain || !swapWidth || !swapHeight) {
        if (!mirrorWarned++)
            SDL_Log("SheepDogVR PC mirror will retry: could not acquire the SDL window swapchain: %s", SDL_GetError());
        return 0;
    }
    /* OpenXR images are created with XR_SWAPCHAIN_USAGE_SAMPLED_BIT. They are
     * valid shader inputs, but are not guaranteed to be valid transfer-blit
     * sources. Render a color-preserving quad instead of asking SDL's blit
     * path to reinterpret an XR image as a transfer resource. This keeps the
     * mirror on the same GPU image as the left eye without rendering the world
     * a second time. */
    SDL_ClearError();
#ifdef _WIN32
    const bool d3d12 = SDL_strcmp(SDL_GetGPUDeviceDriver(gpu), "direct3d12") == 0;
    if (d3d12 && !SDW_D3D12_SetXrImageSampling(cmd, source, true)) {
        if (!mirrorWarned++)
            SDL_Log("SheepDogVR PC mirror: %s", SDL_GetError());
        return 0;
    }
#endif
    const int drawn = DrawVrCompositionQuad(cmd, swapchain, swapWidth, swapHeight, source,
                                           1, sourceWidth, sourceHeight);
#ifdef _WIN32
    if (d3d12)
        SDW_D3D12_SetXrImageSampling(cmd, source, false);
#endif
    if (!drawn) {
        if (!mirrorWarned++)
            SDL_Log("SheepDogVR PC mirror will retry: eye sampling pass failed: %s", SDL_GetError());
        return 0;
    }
    return 1;
}

static constexpr int cannonPanelTest = -1;
bool Sdl3RenderDevice::TestVrGameplayGpu(const float *perfumeCenter, int panelTest, u32 *eyeHashes)
{
    const bool titleTest = SDL_getenv("SDW_VR_TITLE_CAPTURE") && !SDL_strcmp(SDL_getenv("SDW_VR_TITLE_CAPTURE"), "1");
    const char *testName=SDL_getenv("SDW_VR_OPTIONS_SELF_TEST");
    const bool cameraTest=testName && (!SDL_strcmp(testName,"toon-hub") || !SDL_strcmp(testName,"toon-level") ||
        !SDL_strcmp(testName,"classic-hub") || !SDL_strcmp(testName,"classic-level"));
    const u32 eyeWidth = cameraTest ? 720 : titleTest ? 1280 : panelTest ? 512 : 2900;
    const u32 eyeHeight = cameraTest ? 768 : titleTest ? 1280 : panelTest ? 512 : 3104;
    constexpr u32 mirrorSize = 32;
    const SDL_GPUTextureFormat desktopFormat = SDL_GetGPUSwapchainTextureFormat(gpu, window);
    const bool bgra = desktopFormat == SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM ||
                      desktopFormat == SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM_SRGB;
    if (!bgra && desktopFormat != SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM &&
        desktopFormat != SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM_SRGB)
        return SDL_SetError("Unexpected desktop format for mirror pixel test");

    SDL_GPUTextureCreateInfo info = {};
    info.width = eyeWidth; info.height = eyeHeight;
    info.layer_count_or_depth = info.num_levels = 1;
    info.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    info.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
    SDL_GPUTexture *eye = SDL_CreateGPUTexture(gpu, &info);
    info.format = depthFormat;
    info.usage = SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET;
    SDL_GPUTexture *eyeDepth = SDL_CreateGPUTexture(gpu, &info);
    info.width = info.height = mirrorSize;
    info.format = desktopFormat;
    info.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
    SDL_GPUTexture *mirror = panelTest ? nullptr : SDL_CreateGPUTexture(gpu, &info);
    const SDL_GPUTransferBufferCreateInfo readbackInfo = {
        SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, (panelTest || titleTest || cameraTest) ? eyeWidth * eyeHeight * 4 : 4096u, 0};
    SDL_GPUTransferBuffer *readback = SDL_CreateGPUTransferBuffer(gpu, &readbackInfo);
    if (!panelTest)
        vrDesktopMirrorPipeline = CreateVrCompositionPipeline(desktopFormat);

    const auto run = [&]() {
        if (panelTest) {
            if (!eye || !eyeDepth || !readback)
                return false;
            SnapshotStereoBatch();
            const float anchor[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
            const float projection[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, -1.00001f, -1, 0, 0, -0.05f, 0};
            VRCannonSight sight = {};
            const bool cannon = panelTest == cannonPanelTest;
            const bool map = panelTest == VR_UI_MAP;
            if (map) {
                if (!VR_IsMapMenuActive() || !eyeHashes)
                    return false;
                Flush();
                if (!vrCinematicHistoricalFrameReady || !PrepareVrCinematicPanel(anchor, true))
                    return false;
                const char *orientation = SDL_getenv("SDW_VR_MAP_MENU_ORIENTATION_FIX");
                const float bottomV = orientation && !SDL_strcmp(orientation, "1") ? 1.f : 0.f;
                const auto *screen = vrCinematicVertices + 4 * 6;
                if (screen[0].u != 0 || screen[1].u != 1 || screen[0].v != bottomV ||
                    screen[1].v != bottomV || screen[2].v != 1.f - bottomV || screen[5].v != 1.f - bottomV)
                    return SDL_SetError("Incorrect map screen UVs");
                vrCinematicHistoricalFrameReady = 0;
            } else if (cannon) {
                if (!VR_GetCannonSight(&sight))
                    return false;
                sight.position[0] = nativeWorldOrigin[0];
                sight.position[1] = nativeWorldOrigin[1];
                sight.position[2] = nativeWorldOrigin[2] + 2048;
                if (!PrepareVrPausePanel(anchor, 1, &sight) || !vrPausePanelReady || vrPausePanelVertexCount != 24)
                    return false;
            } else if (!PrepareVrPausePanel(anchor, 0) || !vrPausePanelReady || vrPausePanelCaptureType != panelTest)
                return SDL_SetError("Historical HUD missing from stereo draw list");
            if (!map && eyeHashes && vrPausePanelVertexCount != 5 * 6)
                return SDL_SetError("Battery HUD must contain five sprite quads");
            // Same order as PresentVR: retain the snapshot and upload pending texture pages.
            vertexCount = drawCount = 0;
            clearColor = clearDepth = 0;
            if (!map)
                Flush();
            if (commands) {
                const bool submitted = SDL_SubmitGPUCommandBuffer(commands);
                commands = nullptr;
                if (!submitted)
                    return false;
            }
            flushWidth = eyeWidth;
            flushHeight = eyeHeight;
            for (int i = 0; i < 2; ++i) {
                float view[16];
                SDL_memcpy(view, anchor, sizeof(view));
                view[12] = i ? 8.0f : -8.0f;
                auto *cmd = SDL_AcquireGPUCommandBuffer(gpu);
                if (!cmd)
                    return false;
                if (!(map ? UploadVrCinematicPanel(cmd) : UploadVrPausePanel(cmd)) ||
                    !DrawVrBlackEye(cmd, eye, eyeDepth) ||
                    !(map ? DrawVrCinematicPanel(cmd, view, projection, eye, eyeDepth) :
                            DrawVrPausePanel(cmd, view, projection, eye, eyeDepth))) {
                    SDL_CancelGPUCommandBuffer(cmd);
                    return false;
                }
                auto *copy = SDL_BeginGPUCopyPass(cmd);
                if (!copy) {
                    SDL_CancelGPUCommandBuffer(cmd);
                    return false;
                }
                SDL_GPUTextureRegion region = {};
                region.texture = eye;
                region.w = eyeWidth; region.h = eyeHeight; region.d = 1;
                const SDL_GPUTextureTransferInfo transfer = {readback, 0, eyeWidth, eyeHeight};
                SDL_DownloadFromGPUTexture(copy, &region, &transfer);
                SDL_EndGPUCopyPass(copy);
                if (!SDL_SubmitGPUCommandBuffer(cmd) || !SDL_WaitForGPUIdle(gpu))
                    return false;
                const auto *pixels = static_cast<const u8 *>(SDL_MapGPUTransferBuffer(gpu, readback, false));
                if (!pixels)
                    return false;
                unsigned upper = 0, lower = 0, green = 0;
                u32 lowerLeft = 0, hash = 2166136261u;
                for (u32 y = 0; y < eyeHeight; ++y)
                    for (u32 x = 0; x < eyeWidth; ++x) {
                        const u8 *pixel = pixels + (y * eyeWidth + x) * 4;
                        if (cannon && pixel[1] > pixel[0] && pixel[1] > pixel[2])
                            ++green;
                        if (pixel[0] || pixel[1] || pixel[2])
                            ++(y < eyeHeight / 2 ? upper : lower);
                        const bool sample = map ? (x > 132 && x < 380 && y > 200 && y < 312) :
                                                  (y >= eyeHeight / 2 && x < eyeWidth / 2);
                        if (eyeHashes && sample &&
                            (pixel[0] || pixel[1] || pixel[2])) {
                            ++lowerLeft;
                            hash = (hash ^ (y * eyeWidth + x)) * 16777619u;
                            hash = (hash ^ (pixel[0] | (pixel[1] << 8) | (pixel[2] << 16))) * 16777619u;
                        }
                    }
                SDL_UnmapGPUTransferBuffer(gpu, readback);
                if (map) {
                    SDL_Log("Map GPU eye=%d pixels=%u hash=%08x source=%ux%u", i, lowerLeft, hash, width, height);
                    if (lowerLeft < 1000)
                        return false;
                    eyeHashes[i] = hash;
                } else if (cannon) {
                    SDL_Log("Cannon GPU eye=%d upper=%u lower=%u green=%u", i, upper, lower, green);
                    if (!upper || !lower || (green != 0) != (sight.color != 0xffffffffu))
                        return false;
                } else if (eyeHashes) {
                    if (upper || !lowerLeft || lowerLeft != lower)
                        return SDL_SetError("Battery HUD missing from the lower-left eye region");
                    eyeHashes[i] = hash;
                    SDL_Log("SheepDogVR battery HUD GPU test: eye=%d lower-left=%u hash=%08x", i, lowerLeft, hash);
                } else {
                    SDL_Log("SheepDogVR hub level info GPU test: eye=%d upper=%u lower=%u", i, upper, lower);
                    if (!upper || !lower)
                        return SDL_SetError("Door prompt or level status missing from eye readback");
                }
            }
            return true;
        }
        if (!eye || !eyeDepth || !mirror || !readback || !vrDesktopMirrorPipeline ||
            !InitNativeWorldGeometry() || !InitNativeWorldMaterials())
            return false;
        float shot[16], pos[3];
        if (titleTest) {
            if (!VR_TitleMenu_GetStageCamera(shot, pos))
                return SDL_SetError("No title stage");
            SnapshotStereoBatch();
            vertexCount = drawCount = 0;
            clearColor = clearDepth = 0;
        }
        Flush();
        if (commands) {
            const bool submitted = SDL_SubmitGPUCommandBuffer(commands);
            commands = nullptr;
            if (!submitted)
                return false;
        }
        float view[16];
        PrepareNativeFirstPersonRig(view, false, cameraTest);
        const float projection[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, -1.00001f, -1, 0, 0, -0.05f, 0};
        if (cameraTest) {
            if (!VrNeck().valid || !PrepareNativeDynamicGeometry()) return SDL_SetError("Missing Ralph pose");
            const bool wantToon=testName[0]=='t';
            float wolf[3],rest[3],low,high;
            if (Options_ToonCamera()!=wantToon || !VR_GetWolfPosition(wolf) ||
                !VR_GetWolfEyeOffset(rest,&low,&high)) return SDL_SetError("Camera settings");
            const auto &neck=VrNeck();
            float actual[]={nativeGameplayX+nativeWorldOrigin[0],nativeWorldOrigin[1]-nativeGameplayY,
                            nativeWorldOrigin[2]-nativeGameplayZ};
            for (int k=0;k<3;++k) {
                float expected=wantToon ? neck.xyz[k]-(k==1?neck.lift:0.f) : wolf[k]+rest[k];
                if (!(SDL_fabsf(actual[k]-expected)<.01f)) return SDL_SetError("Camera anchor");
            }
            SDL_Log("Classic Toon anchor mode=%d xyz=%.3f %.3f %.3f",wantToon,actual[0],actual[1],actual[2]);
            unsigned head=0,body=0;
            for (u32 j=0;j<nativeDynamicBatchCount;j++) {
                const auto &b=nativeDynamicBatches[j];
                ((b.batchFlags & VR_TRIANGLE_FIRSTPERSON_RALPH_HEAD)?head:body)+=b.vertexCount/3;
            }
            if (!head || !body) return SDL_SetError("Incomplete head split");
            u32 hash[2]={};
            for (int i=0;i<2;++i) {
                float eyeView[16];
                const float c=SDL_cosf(.31f),s=SDL_sinf(.31f),side=i?8.f:-8.f;
                const float headPose[16]={c,0,-s,0,0,1,0,0,s,0,c,0,7.f+side*c,-5.f,9.f-side*s,1.f};
                float tracked[16];
                Sdl3_InvertRigid(headPose,tracked);
                Sdl3_MatMul(view,tracked,eyeView);
                auto *cmd=SDL_AcquireGPUCommandBuffer(gpu);
                if (!cmd || !DrawNativeWorld(cmd,eyeView,projection,eye,eyeDepth,eyeWidth,eyeHeight,false,true)) return false;
                auto *copy=SDL_BeginGPUCopyPass(cmd);
                if (!copy) { SDL_CancelGPUCommandBuffer(cmd); return false; }
                SDL_GPUTextureRegion region={};
                region.texture=eye; region.w=eyeWidth; region.h=eyeHeight; region.d=1;
                const SDL_GPUTextureTransferInfo transfer={readback,0,eyeWidth,eyeHeight};
                SDL_DownloadFromGPUTexture(copy,&region,&transfer);
                SDL_EndGPUCopyPass(copy);
                if (!SDL_SubmitGPUCommandBuffer(cmd) || !SDL_WaitForGPUIdle(gpu)) return false;
                const auto *pixels=(const u32 *)SDL_MapGPUTransferBuffer(gpu,readback,false);
                if (!pixels) return false;
                for (u32 k=0;k<eyeWidth*eyeHeight;k++) hash[i]=(hash[i]^pixels[k])*16777619u;
                SDL_UnmapGPUTransferBuffer(gpu,readback);
            }
            SDL_Log("Classic Toon stereo scene=%d head=%u body=%u left=%08x right=%08x",VrNeck().scene,head,body,hash[0],hash[1]);
            return hash[0]!=hash[1];
        }
        if (titleTest) {
            BuildVrViewFromHistoricalCamera(shot, pos, view);
            Sdl3_InvertRigid(view, titlePose);
            flushWidth = eyeWidth; flushHeight = eyeHeight;
            if (!PrepareNativeDynamicGeometry() || !PrepareVrPausePanel(titlePose, 0) || !vrPausePanelReady)
                return SDL_SetError("No title geometry");
            SDL_Delay(450);
            if (!PrepareVrPausePanel(titlePose, 0))
                return false;
            for (int i = 0; i < 2; ++i) {
                float eyeView[16];
                SDL_memcpy(eyeView, view, sizeof(eyeView));
                eyeView[12] += i ? -8.f : 8.f;
                auto *cmd = SDL_AcquireGPUCommandBuffer(gpu);
                if (!cmd || !UploadVrPausePanel(cmd) ||
                    !DrawNativeWorld(cmd, eyeView, projection, eye, eyeDepth, eyeWidth, eyeHeight) ||
                    !DrawVrPausePanel(cmd, eyeView, projection, eye, eyeDepth))
                    return false;
                auto *copy = SDL_BeginGPUCopyPass(cmd);
                if (!copy) {
                    SDL_CancelGPUCommandBuffer(cmd);
                    return false;
                }
                SDL_GPUTextureRegion region = {};
                region.texture = eye;
                region.w = eyeWidth; region.h = eyeHeight; region.d = 1;
                const SDL_GPUTextureTransferInfo transfer = {readback, 0, eyeWidth, eyeHeight};
                SDL_DownloadFromGPUTexture(copy, &region, &transfer);
                SDL_EndGPUCopyPass(copy);
                if (!SDL_SubmitGPUCommandBuffer(cmd) || !SDL_WaitForGPUIdle(gpu))
                    return false;
                const auto *pixels = static_cast<const u8 *>(SDL_MapGPUTransferBuffer(gpu, readback, false));
                if (!pixels)
                    return false;
                SDL_Surface *surface = SDL_CreateSurfaceFrom(eyeWidth, eyeHeight, SDL_PIXELFORMAT_RGBX32,
                                                             const_cast<u8 *>(pixels), eyeWidth * 4);
                char file[1024];
                SDL_snprintf(file, sizeof(file), "%s/title-%d.png", SDL_getenv("SDW_DIAGNOSTIC_DIR"), i);
                const bool saved = surface && SDL_SavePNG(surface, file);
                SDL_DestroySurface(surface);
                SDL_UnmapGPUTransferBuffer(gpu, readback);
                if (!saved) return false;
            }
            return true;
        }
        if (perfumeCenter) {
            // Read the same region before and after submitting real perfume triangles.
            // Both synthetic eyes share a billboard plane and keep their own view offsets.
            u8 before[2][16 * 16 * 4], after[16 * 16 * 4];
            const auto renderEye = [&](u32 index, u8 *pixels) {
                SDL_zeroa(view);
                view[0] = view[5] = view[10] = view[15] = 1.0f;
                view[12] = nativeWorldOrigin[0] - perfumeCenter[0] + (index ? 5.0f : -5.0f);
                view[13] = perfumeCenter[1] - nativeWorldOrigin[1];
                view[14] = perfumeCenter[2] - nativeWorldOrigin[2] - 96.0f;
                auto *cmd = SDL_AcquireGPUCommandBuffer(gpu);
                if (!cmd)
                    return false;
                if (!DrawNativeWorld(cmd, view, projection, eye, eyeDepth, eyeWidth, eyeHeight)) {
                    SDL_CancelGPUCommandBuffer(cmd);
                    return false;
                }
                auto *copy = SDL_BeginGPUCopyPass(cmd);
                if (!copy) {
                    SDL_CancelGPUCommandBuffer(cmd);
                    return false;
                }
                SDL_GPUTextureRegion region = {};
                region.texture = eye;
                region.x = eyeWidth / 2 - 8;
                region.y = eyeHeight / 2 - 8;
                region.w = region.h = 16;
                region.d = 1;
                const SDL_GPUTextureTransferInfo transfer = {readback, 0, 64, 16};
                SDL_DownloadFromGPUTexture(copy, &region, &transfer);
                SDL_EndGPUCopyPass(copy);
                if (!SDL_SubmitGPUCommandBuffer(cmd) || !SDL_WaitForGPUIdle(gpu))
                    return false;
                const auto *mapped = static_cast<const u8 *>(SDL_MapGPUTransferBuffer(gpu, readback, false));
                if (!mapped)
                    return false;
                for (u32 row = 0; row < 16; ++row)
                    SDL_memcpy(pixels + row * 64, mapped + row * 256, 64);
                SDL_UnmapGPUTransferBuffer(gpu, readback);
                return true;
            };
            if (!VR_GetPerfumeBillboardCount() || !PrepareNativeDynamicGeometry() ||
                !renderEye(0, before[0]) || !renderEye(1, before[1]))
                return false;
            const float right[] = {1, 0, 0}, up[] = {0, -1, 0};
            VR_BuildPerfumeBillboards(right, up);
            if (!PrepareNativeDynamicGeometry())
                return false;
            for (u32 index = 0; index < 2; ++index) {
                if (!renderEye(index, after))
                    return false;
                bool rgbChanged = false;
                for (u32 pixel = 0; pixel < sizeof(after); pixel += 4)
                    rgbChanged |= SDL_memcmp(before[index] + pixel, after + pixel, 3) != 0;
                if (!rgbChanged)
                    return false;
            }
            SDL_Log("SheepDogVR perfume GPU test: two eye readbacks differ with smoke HD=%d", Options_VrActiveHd());
            return true;
        }
        for (u32 frame = 0; frame < 8; ++frame) {
            SDL_GPUCommandBuffer *cmd = SDL_AcquireGPUCommandBuffer(gpu);
            if (!cmd)
                return false;
            if (!DrawNativeWorld(cmd, view, projection, eye, eyeDepth, eyeWidth, eyeHeight)) {
                SDL_CancelGPUCommandBuffer(cmd);
                return false;
            }
            if (!SDL_SubmitGPUCommandBuffer(cmd))
                return false;
        }

        SDL_GPUCommandBuffer *cmd = SDL_AcquireGPUCommandBuffer(gpu);
        if (!cmd)
            return false;
        SDL_GPUColorTargetInfo target = {};
        target.texture = eye;
        target.load_op = SDL_GPU_LOADOP_CLEAR;
        target.store_op = SDL_GPU_STOREOP_STORE;
        target.clear_color = {1.0f, 0.0f, 0.0f, 1.0f};
        SDL_GPURenderPass *clear = SDL_BeginGPURenderPass(cmd, &target, 1, nullptr);
        if (!clear) {
            SDL_CancelGPUCommandBuffer(cmd);
            return false;
        }
        SDL_EndGPURenderPass(clear);
        if (!DrawVrCompositionQuad(cmd, mirror, mirrorSize, mirrorSize, eye, 1, eyeWidth, eyeHeight)) {
            SDL_CancelGPUCommandBuffer(cmd);
            return false;
        }
        SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(cmd);
        if (!copy) {
            SDL_CancelGPUCommandBuffer(cmd);
            return false;
        }
        SDL_GPUTextureRegion center = {};
        center.texture = mirror; center.x = center.y = mirrorSize / 2;
        center.w = center.h = center.d = 1;
        const SDL_GPUTextureTransferInfo pixels = {readback, 0, 64, 1};
        SDL_DownloadFromGPUTexture(copy, &center, &pixels);
        SDL_EndGPUCopyPass(copy);
        if (!SDL_SubmitGPUCommandBuffer(cmd) || !SDL_WaitForGPUIdle(gpu))
            return false;
        const auto *pixel = static_cast<const u8 *>(SDL_MapGPUTransferBuffer(gpu, readback, false));
        if (!pixel)
            return false;
        const bool red = pixel[bgra ? 2 : 0] == 255 && pixel[1] == 0 && pixel[bgra ? 0 : 2] == 0;
        SDL_UnmapGPUTransferBuffer(gpu, readback);
        if (red)
            SDL_Log("SheepDogVR VR GPU test: eight native frames and desktop-format readback passed HD=%d format=%d",
                    Options_VrActiveHd(), (int)desktopFormat);
        return red;
    };
    const bool passed = run();
    if (!passed)
        SDL_Log("SheepDogVR VR GPU test failed: %s", SDL_GetError());
    if (eye) SDL_ReleaseGPUTexture(gpu, eye);
    if (eyeDepth) SDL_ReleaseGPUTexture(gpu, eyeDepth);
    if (mirror) SDL_ReleaseGPUTexture(gpu, mirror);
    if (readback) SDL_ReleaseGPUTransferBuffer(gpu, readback);
    return passed;
}

extern "C" int VR_TestGameplayGpu(void)
{
    return g_renderDevice && static_cast<Sdl3RenderDevice *>(g_renderDevice)->TestVrGameplayGpu();
}

extern "C" int VR_TestPerfumeGpu(const float *center)
{
    return center && g_renderDevice && static_cast<Sdl3RenderDevice *>(g_renderDevice)->TestVrGameplayGpu(center);
}

extern "C" int VR_TestHubLevelInfoGpu(void)
{
    return g_renderDevice && static_cast<Sdl3RenderDevice *>(g_renderDevice)->TestVrGameplayGpu(nullptr, VR_UI_HUB_LEVEL_INFO);
}

extern "C" int VR_TestCannonSightGpu(void)
{
    return g_renderDevice && static_cast<Sdl3RenderDevice *>(g_renderDevice)->TestVrGameplayGpu(nullptr, cannonPanelTest);
}

extern "C" int VR_TestMapGpu(unsigned *eyeHashes)
{
    return g_renderDevice && static_cast<Sdl3RenderDevice *>(g_renderDevice)->TestVrGameplayGpu(nullptr, VR_UI_MAP, eyeHashes);
}

extern "C" int VR_TestBatteryHudGpu(unsigned *eyeHashes)
{
    return g_renderDevice && static_cast<Sdl3RenderDevice *>(g_renderDevice)->TestVrGameplayGpu(nullptr,
                                                                                                  VR_UI_BATTERY_HUD,
                                                                                                  eyeHashes);
}
void Sdl3RenderDevice::SnapshotStereoBatch()
{
    if (stereoVertexCapacity < vertexCount) {
        stereoVertexCapacity = vertexCount;
        stereoVertices = (Sdl3Vertex *)SDL_realloc(stereoVertices, stereoVertexCapacity * sizeof(*stereoVertices));
        stereoSourceVertices = (Sdl3SourceVertex *)SDL_realloc(stereoSourceVertices,
                                                                stereoVertexCapacity * sizeof(*stereoSourceVertices));
        stereoVr3dVertices = (Sdl3Vr3dVertex *)SDL_realloc(stereoVr3dVertices,
                                                            stereoVertexCapacity * sizeof(*stereoVr3dVertices));
    }
    if (stereoDrawCapacity < drawCount) {
        stereoDrawCapacity = drawCount;
        stereoDraws = (Sdl3Draw *)SDL_realloc(stereoDraws, stereoDrawCapacity * sizeof(*stereoDraws));
    }
    stereoVertexCount = vertexCount;
    stereoDrawCount = drawCount;
    SDL_memcpy(stereoVertices, vertices, vertexCount * sizeof(*vertices));
    SDL_memcpy(stereoSourceVertices, sourceVertices, vertexCount * sizeof(*sourceVertices));
    SDL_memcpy(stereoVr3dVertices, vr3dVertices, vertexCount * sizeof(*vr3dVertices));
    SDL_memcpy(stereoDraws, draws, drawCount * sizeof(*draws));
}

void Sdl3RenderDevice::RestoreStereoBatch()
{
    SDL_memcpy(vertices, stereoVertices, stereoVertexCount * sizeof(*vertices));
    SDL_memcpy(sourceVertices, stereoSourceVertices, stereoVertexCount * sizeof(*sourceVertices));
    SDL_memcpy(vr3dVertices, stereoVr3dVertices, stereoVertexCount * sizeof(*vr3dVertices));
    SDL_memcpy(draws, stereoDraws, stereoDrawCount * sizeof(*draws));
    vertexCount = stereoVertexCount;
    drawCount = stereoDrawCount;
}

int Sdl3RenderDevice::DrawVrBlackEye(SDL_GPUCommandBuffer *cmd, SDL_GPUTexture *colorTexture,
                                     SDL_GPUTexture *depthTexture)
{
    SDL_GPUColorTargetInfo color;
    SDL_GPUDepthStencilTargetInfo depthTarget;
    SDL_GPURenderPass *pass;
    if (!cmd || !colorTexture)
        return 0;
    SDL_zero(color);
    color.texture = colorTexture;
    color.load_op = SDL_GPU_LOADOP_CLEAR;
    color.store_op = SDL_GPU_STOREOP_STORE;
    color.clear_color.r = 0.0f;
    color.clear_color.g = 0.0f;
    color.clear_color.b = 0.0f;
    color.clear_color.a = 1.0f;
    SDL_zero(depthTarget);
    depthTarget.texture = depthTexture;
    depthTarget.load_op = depthTexture ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_DONT_CARE;
        depthTarget.clear_depth = Sdl3_VrNativeDepthClearValue();
    depthTarget.store_op = SDL_GPU_STOREOP_DONT_CARE;
    depthTarget.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE;
    depthTarget.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
    pass = SDL_BeginGPURenderPass(cmd, &color, 1, depthTexture ? &depthTarget : 0);
    if (!pass)
        return 0;
    SDL_EndGPURenderPass(pass);
    return 1;
}

long Sdl3RenderDevice::PresentVR()
{
    struct ClearSpeechOnExit { ~ClearSpeechOnExit() { VR_ClearSpeech(); } } clearSpeech;
    Uint64 frameStart = SDL_GetTicksNS();
    const Uint64 nowNs = frameStart;
    const int perf = SDL_getenv("SDW_VR_PERF") && SDL_getenv("SDW_VR_PERF")[0] == '1';
    const int uiDebug = SDL_getenv("SDW_VR_UI_DEBUG") && SDL_getenv("SDW_VR_UI_DEBUG")[0] == '1';
    const int nativeWorld = SDL_getenv("SDW_VR_NATIVE_WORLD") && SDL_getenv("SDW_VR_NATIVE_WORLD")[0] == '1';
    const char *crtRenderer = SDL_getenv("SDW_VR_CRT_RENDERER");
    const int baseCrtEnabled = !crtRenderer || crtRenderer[0] != '0';
    int crtEnabled = baseCrtEnabled;
    const char *cinematicCaptureSetting = SDL_getenv("SDW_VR_CINEMATIC_CAPTURE");
    const int cinematicCaptureEnabled = cinematicCaptureSetting && cinematicCaptureSetting[0] == '1';
    const int compositionLayerRequestedByConfig = SDL_getenv("SDW_VR_CRT_COMPOSITION_LAYER") &&
                                                  SDL_getenv("SDW_VR_CRT_COMPOSITION_LAYER")[0] == '1';
    int cinematicPresentationEnabled = 0;
    const int staticCrtTest = SDL_getenv("SDW_VR_CRT_STATIC_TEST") && SDL_getenv("SDW_VR_CRT_STATIC_TEST")[0] == '1';
    const int cinematicTrace = SDL_getenv("SDW_VR_CINEMATIC_TRACE") && SDL_getenv("SDW_VR_CINEMATIC_TRACE")[0] == '1';
    const int isolateNativeDuringCinematic = SDL_getenv("SDW_VR_CINEMATIC_ISOLATE_NATIVE") &&
                                             SDL_getenv("SDW_VR_CINEMATIC_ISOLATE_NATIVE")[0] == '1';
    int transitionBlackout = vrSceneTransitionActive &&
                             nowNs - vrSceneTransitionStartNs < 350000000ull;
    static unsigned perfFrame;
    VRGameView eye[2];
    u32 eyeCount = 0;
    u32 i;
    float nativeRigView[16];
    bool firstPersonEyes=false;
    int cinematicActive = 0;
    int compositionLayerEnabled = 0;
    SDL_GPUTexture *desktopMirrorSource = 0;
    u32 desktopMirrorWidth = 0, desktopMirrorHeight = 0;
    const int cinematicWasActiveBeforeFrame = vrCinematicWasActive;
    const char *imageHandoff = SDL_getenv("SDW_VR_XR_IMAGE_HANDOFF_FIX");
    const bool fixImageHandoff = imageHandoff && SDL_strcmp(imageHandoff, "1") == 0;
    const auto submitEye = [&](u32 index, const char *failureMessage) {
        if (!fixImageHandoff)
            VR_GameReleaseView((int)index);
        const bool ok = SDL_SubmitGPUCommandBuffer(commands);
        commands = 0;
        if (!ok) {
            vrGpuFaulted = 1;
            if (!vrGpuFaultLogged++)
                SDL_Log("SheepDogVR VR: %s: %s", failureMessage, SDL_GetError());
        }
        // The XR session and SDL use the same GPU queue. EndFrame releases
        // both images after their last submission, including the mirror pass.
    };

    Sdl3_RunVrUiSpatialSelfTest();

    if (!VR_GameBeginFrame())
        return SDL3_E_FAIL;
    if (vrGpuFaulted) {
        VR_GameEndFrameNoRender();
        return SDL3_E_FAIL;
    }
    for (i = 0; i < 2; i++)
        if (VR_GameGetView((int)i, &eye[eyeCount]))
            eyeCount++;
    if (eyeCount != 2) {
        VR_GameEndFrame();
        return SDL3_E_FAIL;
    }

    if (compositionLayerRequestedByConfig && VR_CompositionQuadAvailable())
        crtEnabled = 0;
    cinematicPresentationEnabled = compositionLayerRequestedByConfig || crtEnabled || cinematicCaptureEnabled;
    const bool samCaptureTv = VR_IsSamCaptureTvActive();
    const bool historicalTv = staticCrtTest || Cine_IsActiveBridge() || samCaptureTv;
    const bool tvReset = VR_TvPresentation(!historicalTv ? 0 : samCaptureTv ? 2 : staticCrtTest ? 3 : 1);
    // Capture also ends with ordinary world and fade draws. Submit their last
    // batch to the historical target before either TV presentation samples it.
    const bool mapTv = nativeWorld && !historicalTv && VR_IsMapMenuActive();
    if ((mapTv || (samCaptureTv && cinematicPresentationEnabled)) && (vertexCount || drawCount || clearColor || clearDepth))
        Flush();
    const bool mapReady = mapTv && vrCinematicHistoricalFrameReady;

    /* Cine::Stop() can run during the simulation update, after the final
     * historical submission but before this PresentVR() call.  Rebuilding the
     * native scene in that same frame replaces resources while the previous
     * renderer path is still completing.  This opt-in handoff keeps one black
     * XR frame, waits through ResetNativeWorld(), and lets the existing scene
     * transition window rebuild the native resources on a later frame. */
    const int cinematicHandoffQuiesce = SDL_getenv("SDW_VR_CINEMATIC_HANDOFF_QUIESCE") &&
                                        SDL_getenv("SDW_VR_CINEMATIC_HANDOFF_QUIESCE")[0] == '1';
    int cinematicHandoffThisFrame = 0;
    const bool hdUploads = Sdl3_VrHdUploadsEnabled();
    if (cinematicHandoffQuiesce || hdUploads || vrSamCaptureTvWasActive) {
        const int cinematicActiveBeforeNativeRebuild =
            nativeWorld && cinematicPresentationEnabled && historicalTv;
        cinematicHandoffThisFrame = cinematicWasActiveBeforeFrame &&
                                    !cinematicActiveBeforeNativeRebuild;
        if (cinematicHandoffThisFrame) {
            vrSceneTransitionActive = 1;
            vrSceneTransitionStartNs = nowNs;
            transitionBlackout = 1;
            // GPU idle only covers submitted work. The last historical Flush may
            // still be in the retained command buffer when Cine::Stop runs.
            if ((hdUploads || vrSamCaptureTvWasActive) && commands) {
                if (!SDL_SubmitGPUCommandBuffer(commands))
                    vrGpuFaulted = 1;
                commands = 0;
            }
            if (!vrGpuFaulted && (hdUploads || nativeWorldReady || nativeWorldMaterialsReady || nativeDynamicVertexBuffer)) {
                if (!ResetNativeWorld())
                    vrGpuFaulted = 1;
            } else {
                nativeWorldSignature = 0;
            }
            if (hdUploads)
                SDL_Log("SheepDogVR VR: HD cinematic handoff GPU quiesced=%d", !vrGpuFaulted);
        }
    }

    const int isolationRequestedThisFrame = isolateNativeDuringCinematic && compositionLayerRequestedByConfig &&
                                            historicalTv;

    if (nativeWorld && !transitionBlackout && !cinematicHandoffThisFrame && !isolationRequestedThisFrame) {
        unsigned long long signature = VR_GetStaticWorldSignature();
        if (signature != nativeWorldSignature) {
            if (SDL_getenv("SDW_VR_NATIVE_WORLD_TRACE") && SDL_getenv("SDW_VR_NATIVE_WORLD_TRACE")[0] == '1')
                SDL_Log("SheepDogVR native world signature changed: previous=0x%016llx current=0x%016llx action=reset-static-resources",
                        (unsigned long long)nativeWorldSignature, (unsigned long long)signature);
            if ((nativeWorldReady || nativeWorldMaterialsReady) && !ResetNativeWorld())
                SDL_Log("SheepDogVR native world: signature reset aborted after GPU quiescence failure");
            nativeWorldSignature = signature;
        }
    }

    SnapshotStereoBatch();

    referenceCubeEnabled = referenceCubePipeline && SDL_getenv("SDW_VR_REFERENCE_CUBE") &&
                           SDL_getenv("SDW_VR_REFERENCE_CUBE")[0] == '1';
    if (nativeWorld && !transitionBlackout && !cinematicHandoffThisFrame && !isolationRequestedThisFrame &&
        !nativeWorldReady && !InitNativeWorldGeometry()) {
        SDL_Log("SheepDogVR native world: unavailable this frame: %s", SDL_GetError());
        vrGpuFaulted = 1;
    }
    if (nativeWorld && !transitionBlackout && !cinematicHandoffThisFrame && !isolationRequestedThisFrame && !vrGpuFaulted &&
        nativeWorldReady && !nativeWorldMaterialsReady &&
        SDL_getenv("SDW_VR_NATIVE_WORLD_TEXTURES") && SDL_getenv("SDW_VR_NATIVE_WORLD_TEXTURES")[0] == '1' &&
        !InitNativeWorldMaterials()) {
        SDL_Log("SheepDogVR native world: textured material geometry unavailable: %s", SDL_GetError());
        vrGpuFaulted = 1;
    }
    if (nativeWorld) {
        const char *nativeMode = SDL_getenv("SDW_VR_NATIVE_MODE");
        const int uiType = VR_GetHistoricalUiType();
        float stageView[16], stagePosition[3];
        if (VR_TitleMenu_GetStageCamera(stageView, stagePosition))
            BuildVrViewFromHistoricalCamera(stageView, stagePosition, nativeRigView);
        else if (nativeMode && SDL_strcmp(nativeMode, "exploration") == 0)
            PrepareNativeWorldRig(nativeRigView);
        else if (nativeMode && SDL_strcmp(nativeMode, "firstperson") == 0)
        {
            firstPersonEyes=true;
            PrepareNativeFirstPersonRig(nativeRigView,
                                        !transitionBlackout && !cinematicHandoffThisFrame &&
                                        !historicalTv && !mapTv &&
                                        (uiType == VR_UI_NONE || uiType == VR_UI_MINE_GAUGE ||
                                         uiType == VR_UI_HUB_LEVEL_INFO || uiType == VR_UI_BATTERY_HUD),
                                        !transitionBlackout && !cinematicHandoffThisFrame &&
                                        !historicalTv && !mapTv && !Cine_IsActiveBridge() &&
                                        !VR_IsSamCaptureTvActive());
        }
        else
            PrepareNativeGameplayRig(nativeRigView);
    }
    if (nativeWorld && !transitionBlackout && !cinematicHandoffThisFrame && !isolationRequestedThisFrame && !vrGpuFaulted &&
        nativeWorldReady && SDL_getenv("SDW_VR_NATIVE_DYNAMIC") && SDL_getenv("SDW_VR_NATIVE_DYNAMIC")[0] == '1') {
        if (!historicalTv && nativeWorldMaterialsReady && VR_GetPerfumeBillboardCount()) {
            float centerPose[16];
            if (Sdl3_BuildVrUiAnchor(nativeRigView, eye, eyeCount, centerPose)) {
                // Use both eyes' shared rotation and return to historical X/Y/Z for capture.
                const float right[] = {centerPose[0], -centerPose[1], -centerPose[2]};
                const float up[] = {centerPose[4], -centerPose[5], -centerPose[6]};
                VR_BuildPerfumeBillboards(right, up);
            }
        }
        if (!PrepareNativeDynamicGeometry()) {
            SDL_Log("SheepDogVR native world: dynamic geometry unavailable: %s", SDL_GetError());
            vrGpuFaulted = 1;
        }
    }
    if (vrGpuFaulted && !vrGpuFaultLogged) {
        vrGpuFaultLogged = 1;
        SDL_Log("SheepDogVR VR: GPU rendering suspended after a resource/command failure; restart required");
    }
    /* Cine::Stop may run during the simulation update, after the historical
     * render passes but before PresentVR. The composition layer is deliberately
     * driven by Cine's authoritative active state; a stale historical texture
     * must not keep the cinematic renderer or its native-world isolation alive. */
    cinematicActive = nativeWorld && cinematicPresentationEnabled && historicalTv;
    vrSamCaptureTvWasActive = cinematicActive && samCaptureTv;
    vrNativeCinematicIsolationActive = isolateNativeDuringCinematic && cinematicActive &&
                                       compositionLayerRequestedByConfig;
    if (vrNativeCinematicIsolationActive != isolationRequestedThisFrame && cinematicTrace)
        SDL_Log("SheepDogVR cinematic native isolation state corrected before eye rendering: requested=%d active=%d",
                isolationRequestedThisFrame, vrNativeCinematicIsolationActive);
    if (vrNativeCinematicIsolationActive && cinematicTrace && !isolationRequestedThisFrame)
        SDL_Log("SheepDogVR cinematic native isolation entered after historical frame became ready");
    if (!vrNativeCinematicIsolationActive && vrCinematicWasActive && cinematicTrace)
        SDL_Log("SheepDogVR cinematic native isolation exited; native world rebuild resumes");
    vrCinematicFrameReady = cinematicActive && crtEnabled &&
                            ((staticCrtTest && !vrCinematicHistoricalFrameReady) ||
                             (vrCinematicHistoricalFrameReady && !vrCinematicPresentationFallback));
    if (!cinematicActive) {
        vrCinematicAnchorValid = 0;
        vrCinematicWasActive = 0;
        vrCinematicHistoricalFrameReady = 0;
        vrCinematicHistoricalPassCount = 0;
        vrCinematicPresentationFallback = 0;
        vrCinematicCaptureQueued = 0;
        vrCinematicCaptureDone = 0;
    } else if (!vrCinematicWasActive) {
        /* Use the exact anchor path already validated by the pause menu.  The
         * cinematic panel is a different content source, but its activation
         * pose must be the same cyclopean HMD pose and must remain fixed until
         * Cine ends.  Force a rebuild here so a stale pause-menu anchor cannot
         * be reused after the player has moved. */
        vrPausePanelAnchorValid = 0;
        UpdateVrPausePanelAnchor(nativeRigView, eye, eyeCount, VR_UI_PAUSE);
        if (vrPausePanelAnchorValid) {
            SDL_memcpy(vrCinematicAnchor, vrPausePanelAnchor, sizeof(vrCinematicAnchor));
            vrCinematicAnchorValid = 1;
            if (cinematicTrace || (SDL_getenv("SDW_VR_CRT_COMPARE_SELF_TEST") &&
                                   SDL_getenv("SDW_VR_CRT_COMPARE_SELF_TEST")[0] == '1')) {
                const float units = Sdl3_VrSetting("SDW_VR_WORLD_UNITS_PER_METER", 256.0f);
                const float pauseDistance = Sdl3_VrSetting("SDW_VR_UI_DISTANCE_METERS",
                                                           Sdl3_VrSetting("SDW_VR_PAUSE_DISTANCE_METERS", 1.8f)) * units;
                const float distance = Sdl3_VrSetting("SDW_VR_CRT_DISTANCE", 1.8f) * units;
                float pauseCenter[3], center[3];
                int comparisonFailed = SDL_fabsf(pauseDistance - distance) > 0.001f;
                float mvp[16];
                pauseCenter[0] = vrPausePanelAnchor[12] - vrPausePanelAnchor[8] * pauseDistance;
                pauseCenter[1] = vrPausePanelAnchor[13] - vrPausePanelAnchor[9] * pauseDistance;
                pauseCenter[2] = vrPausePanelAnchor[14] - vrPausePanelAnchor[10] * pauseDistance;
                center[0] = vrCinematicAnchor[12] - vrCinematicAnchor[8] * distance;
                center[1] = vrCinematicAnchor[13] - vrCinematicAnchor[9] * distance;
                center[2] = vrCinematicAnchor[14] - vrCinematicAnchor[10] * distance;
                if (cinematicTrace)
                    SDL_Log("SheepDogVR cinematic anchor: source=pause-menu anchor=(%.3f,%.3f,%.3f) "
                            "center=(%.3f,%.3f,%.3f) distance=%.3fm width=%.3fm height=%.3fm",
                        (double)vrCinematicAnchor[12], (double)vrCinematicAnchor[13],
                        (double)vrCinematicAnchor[14], (double)center[0], (double)center[1],
                        (double)center[2], (double)(distance / units),
                        (double)Sdl3_VrSetting("SDW_VR_CRT_WIDTH", 1.4375f),
                        (double)(Sdl3_VrSetting("SDW_VR_CRT_WIDTH", 1.4375f) * (240.0f / 512.0f)));
                    if (cinematicTrace)
                        SDL_Log("SheepDogVR cinematic anchor basis: cyclopean=(%.3f,%.3f,%.3f) "
                                "forward=(%.6f,%.6f,%.6f) up=(%.6f,%.6f,%.6f) "
                                "centerFromFinalViews=(%.3f,%.3f,%.3f)",
                                (double)vrCinematicAnchor[12], (double)vrCinematicAnchor[13],
                                (double)vrCinematicAnchor[14],
                                (double)-vrCinematicAnchor[8], (double)-vrCinematicAnchor[9],
                                (double)-vrCinematicAnchor[10],
                                (double)vrCinematicAnchor[4], (double)vrCinematicAnchor[5],
                                (double)vrCinematicAnchor[6], (double)center[0],
                                (double)center[1], (double)center[2]);
                for (u32 eyeIndex = 0; eyeIndex < eyeCount; eyeIndex++) {
                    float eyeView[16], screen[4], pauseScreen[4];
                    Sdl3_MatMul(nativeRigView, eye[eyeIndex].view, eyeView);
                    Sdl3_MatMul(eyeView, eye[eyeIndex].projection, mvp);
                    Sdl3_Transform(mvp, center, (float)eye[eyeIndex].width,
                                   (float)eye[eyeIndex].height, screen);
                    Sdl3_Transform(mvp, pauseCenter, (float)eye[eyeIndex].width,
                                   (float)eye[eyeIndex].height, pauseScreen);
                    if (cinematicTrace)
                        SDL_Log("SheepDogVR cinematic anchor: eye=%u projectedCenter=(%.2f,%.2f,%.6f) "
                                "viewport=%ux%u errorFromCenter=(%.2f,%.2f)",
                            (unsigned)eyeIndex, (double)screen[0], (double)screen[1],
                            (double)screen[2], (unsigned)eye[eyeIndex].width,
                            (unsigned)eye[eyeIndex].height,
                            (double)(screen[0] - (float)eye[eyeIndex].width * 0.5f),
                            (double)(screen[1] - (float)eye[eyeIndex].height * 0.5f));
                    if (SDL_fabsf(screen[0] - pauseScreen[0]) > 0.001f ||
                        SDL_fabsf(screen[1] - pauseScreen[1]) > 0.001f ||
                        SDL_fabsf(screen[2] - pauseScreen[2]) > 0.001f)
                        comparisonFailed = 1;
                }
                if (SDL_getenv("SDW_VR_CRT_COMPARE_SELF_TEST") &&
                    SDL_getenv("SDW_VR_CRT_COMPARE_SELF_TEST")[0] == '1')
                    SDL_Log("SheepDogVR CRT/pause panel comparison self-test %s: "
                            "worldCenterDelta=(%.6f,%.6f,%.6f) distanceDelta=%.6f",
                            comparisonFailed ? "FAILED" : "PASS",
                            (double)(center[0] - pauseCenter[0]),
                            (double)(center[1] - pauseCenter[1]),
                            (double)(center[2] - pauseCenter[2]),
                            (double)((distance - pauseDistance) / units));
            }
        }
        vrCinematicWasActive = 1;
    }
    // The geometric fallback already freezes its pose on entry. Refresh only
    // that pose on explicit TV recenter, without restarting capture or masks.
    if (tvReset && cinematicActive && cinematicWasActiveBeforeFrame && crtEnabled)
        vrCinematicAnchorValid = Sdl3_BuildVrUiAnchor(nativeRigView, eye, eyeCount, vrCinematicAnchor);
    if (compositionLayerRequestedByConfig && VR_CompositionQuadAvailable() &&
        historicalTv && !vrGpuFaulted) {
        const int cinematicSkyMaskFix = SDL_getenv("SDW_VR_CINEMATIC_SKY_MASK_FIX") &&
                                        SDL_getenv("SDW_VR_CINEMATIC_SKY_MASK_FIX")[0] == '1';
        /* Letterbox_Update queues the curtain after the last historical world
         * pass. Finish that pending travelling pass before the composition
         * quad samples the retained texture, or it can expose the sky through
         * the upper mask. */
        if (cinematicSkyMaskFix && Cine_IsTravellingBridge() &&
            (vertexCount || drawCount || clearColor || clearDepth))
            Flush();
        SDL_GPUTexture *sourceTexture = staticCrtTest ? 0 : vrCinematicTexture;
        const bool sourceReady = staticCrtTest || (vrCinematicHistoricalFrameReady && sourceTexture);
        if (fixImageHandoff && sourceReady && commands) {
            // The quad samples after the historical render on the same queue.
            const bool submitted = SDL_SubmitGPUCommandBuffer(commands);
            commands = 0;
            if (!submitted) {
                vrGpuFaulted = 1;
                SDL_Log("SheepDogVR VR: cinematic source submission failed before composition: %s", SDL_GetError());
            }
        }
        if (!sourceReady) {
            SDL_Log("SheepDogVR composition quad: historical cinematic texture is not ready; using geometric CRT fallback");
            crtEnabled = baseCrtEnabled;
            cinematicPresentationEnabled = crtEnabled || cinematicCaptureEnabled;
        } else if (!vrGpuFaulted) {
            void *quadTexture = 0;
            int quadWidth = 0, quadHeight = 0;
            compositionLayerEnabled = VR_CompositionQuadAcquire(&quadTexture, &quadWidth, &quadHeight);
            if (compositionLayerEnabled) {
                SDL_GPUCommandBuffer *quadCommands = SDL_AcquireGPUCommandBuffer(gpu);
                SDL_GPUFence *quadFence = 0;
                int quadGpuComplete = 0;
                int quadCommandSubmitted = 0;
                if (quadCommands && DrawVrCompositionQuad(quadCommands, (SDL_GPUTexture *)quadTexture,
                                                          (u32)quadWidth, (u32)quadHeight, sourceTexture)) {
                    quadFence = SDL_SubmitGPUCommandBufferAndAcquireFence(quadCommands);
                    quadCommandSubmitted = 1;
                } else if (quadCommands) {
                    SDL_CancelGPUCommandBuffer(quadCommands);
                }
                if (quadFence) {
                    SDL_GPUFence *fences[1] = { quadFence };
                    quadGpuComplete = SDL_WaitForGPUFences(gpu, true, fences, 1);
                    SDL_ReleaseGPUFence(gpu, quadFence);
                }
                if (!quadGpuComplete) {
                    if (quadCommandSubmitted && !quadFence)
                        SDL_WaitForGPUIdle(gpu);
                    VR_CompositionQuadCancel();
                    compositionLayerEnabled = 0;
                    crtEnabled = baseCrtEnabled;
                    cinematicPresentationEnabled = crtEnabled || cinematicCaptureEnabled;
                    SDL_Log("SheepDogVR composition quad: GPU completion failed; reverting to geometric CRT path: %s",
                            SDL_GetError());
                } else {
                    if (!fixImageHandoff)
                        VR_CompositionQuadSubmit();
                    /* The composition layer is the headset's complete image
                     * during cinematic isolation. Reuse its already-rendered
                     * texture for the desktop mirror instead of showing the
                     * black native eye behind the layer. */
                    desktopMirrorSource = (SDL_GPUTexture *)quadTexture;
                    desktopMirrorWidth = (u32)quadWidth;
                    desktopMirrorHeight = (u32)quadHeight;
                    vrCinematicPresentationSerial++;
                    if (cinematicTrace)
                        SDL_Log("SheepDogVR cinematic stage=composition-texture-submitted serial=%" SDL_PRIu64
                                " historicalSerial=%" SDL_PRIu64 " source=%s",
                                vrCinematicPresentationSerial, vrCinematicHistoricalFrameSerial,
                                sourceTexture ? "historical" : "static");
                    SDL_Log("SheepDogVR composition quad: %s frame submitted independently of native geometry",
                            sourceTexture ? "historical" : "static test");
                }
            }
        }
    }
    if (cinematicActive && !vrGpuFaulted && !crtEnabled) {
        /* The historical target is still submitted and may still be captured,
         * but no CRT panel command is generated for the headset. This isolates
         * historical production from CRT presentation. */
        SDL_GPUCommandBuffer *historicalCommands = Commands();
        if (cinematicTrace)
            SDL_Log("SheepDogVR cinematic stage=crt-disabled historicalReady=%d capture=%d",
                    vrCinematicHistoricalFrameReady,
                    SDL_getenv("SDW_VR_CINEMATIC_CAPTURE") && SDL_getenv("SDW_VR_CINEMATIC_CAPTURE")[0] == '1');
        if (historicalCommands) {
            if (!QueueVrCinematicCapture(historicalCommands))
                SDL_Log("SheepDogVR cinematic capture: queue failed with CRT disabled: %s", SDL_GetError());
            if (!SDL_SubmitGPUCommandBuffer(historicalCommands)) {
                SDL_CancelGPUCommandBuffer(historicalCommands);
                DiscardVrCinematicPassCaptures();
                SDL_Log("SheepDogVR cinematic historical submission failed with CRT disabled: %s", SDL_GetError());
            } else {
                FinalizeVrCinematicPassCaptures();
                FinalizeVrCinematicCapture();
            }
            commands = 0;
        }
    }
    if (staticCrtTest && crtEnabled && !vrGpuFaulted && vrCinematicAnchorValid) {
        /* The static CRT test is intentionally presented through the exact
         * pause-menu pipeline.  Only the panel content differs; placement,
         * vertex upload and final per-eye draw are shared. */
        vrCinematicFrameReady = 1;
    }
    if (cinematicActive && crtEnabled && !staticCrtTest && !vrGpuFaulted && vrCinematicAnchorValid) {
        const Uint64 cinematicStart = SDL_GetTicksNS();
        if (cinematicTrace)
            SDL_Log("SheepDogVR cinematic stage=crt-presentation-begin historicalReady=%d",
                    vrCinematicHistoricalFrameReady);
        const int cinematicTargetsReady = EnsureVrCinematicTargets();
        const int cinematicPanelReady = cinematicTargetsReady && PrepareVrCinematicPanel(vrCinematicAnchor);
        if (cinematicTrace && (!cinematicTargetsReady || !cinematicPanelReady))
            SDL_Log("SheepDogVR cinematic stage=crt-prepare-failed targets=%d panel=%d error=%s",
                    cinematicTargetsReady, cinematicPanelReady, SDL_GetError());
        if (cinematicPanelReady) {
            SDL_GPUCommandBuffer *cinematicCommands = Commands();
            if (cinematicTrace)
                SDL_Log("SheepDogVR cinematic stage=crt-command-acquired valid=%d", cinematicCommands != 0);
            if (cinematicCommands && vrCinematicHistoricalFrameReady) {
                if (!QueueVrCinematicCapture(cinematicCommands))
                    SDL_Log("SheepDogVR cinematic capture: queue failed: %s", SDL_GetError());
                if (SDL_SubmitGPUCommandBuffer(cinematicCommands)) {
                    vrCinematicFrameReady = 1;
                    commands = 0;
                    if (cinematicTrace)
                        SDL_Log("SheepDogVR cinematic stage=historical-submit-end");
                    FinalizeVrCinematicPassCaptures();
                    FinalizeVrCinematicCapture();
                } else {
                    SDL_CancelGPUCommandBuffer(cinematicCommands);
                    DiscardVrCinematicPassCaptures();
                    commands = 0;
                    vrCinematicFrameReady = 0;
                }
            } else if (cinematicCommands) {
                /* Diagnostic-only fallback for a scene that produced no
                 * historical draw pass. It is intentionally opt-in: the
                 * default path must use the complete classic render. */
                const char *fallback = SDL_getenv("SDW_VR_CINEMATIC_NATIVE_FALLBACK");
                float cinematicView[16], cinematicProjection[16];
                const float aspect = (float)vrCinematicWidth / (float)vrCinematicHeight;
                const float nearZ = 0.05f, farZ = 200.0f;
                const float fovY = 55.0f * 3.1415926535f / 180.0f;
                const float yScale = 1.0f / SDL_tanf(fovY * 0.5f);
                SDL_zeroa(cinematicProjection);
                cinematicProjection[0] = yScale / aspect;
                cinematicProjection[5] = yScale;
                cinematicProjection[10] = -farZ / (farZ - nearZ);
                cinematicProjection[11] = -1.0f;
                cinematicProjection[14] = -(farZ * nearZ) / (farZ - nearZ);
                if (fallback && fallback[0] == '1' && BuildVrCinematicView(cinematicView) &&
                    DrawNativeWorld(cinematicCommands, cinematicView, cinematicProjection,
                                    vrCinematicTexture, vrCinematicDepth,
                                    vrCinematicWidth, vrCinematicHeight) &&
                    SDL_SubmitGPUCommandBuffer(cinematicCommands)) {
                    vrCinematicFrameReady = 1;
                    commands = 0;
                } else {
                    SDL_CancelGPUCommandBuffer(cinematicCommands);
                    commands = 0;
                    SDL_Log("SheepDogVR cinematic: no historical GPU frame was produced; native fallback disabled");
                }
            }
        }
        if (cinematicTrace) {
            static unsigned cinematicTraceFrame;
            if ((cinematicTraceFrame++ % 60) == 0)
                SDL_Log("SheepDogVR cinematic: active secondaryReady=%d secondaryCpuMs=%.3f target=%ux%u anchorValid=%d",
                        vrCinematicFrameReady, (double)(SDL_GetTicksNS() - cinematicStart) / 1000000.0,
                        (unsigned)vrCinematicWidth, (unsigned)vrCinematicHeight, vrCinematicAnchorValid);
        }
    }
    vrPausePanelReady = 0;
    if (mapReady && !transitionBlackout && !vrGpuFaulted) {
        // Keep the map out of cinematic isolation and its scene reset on exit.
        UpdateVrPausePanelAnchor(nativeRigView, eye, eyeCount, VR_UI_MAP);
        vrCinematicFrameReady = vrPausePanelAnchorValid && PrepareVrCinematicPanel(vrPausePanelAnchor, true);
    } else if (nativeWorld && !transitionBlackout && !vrGpuFaulted &&
               (VR_GetHistoricalUiType() != VR_UI_NONE || (VR_HasSpeech() && !historicalTv && !cinematicHandoffThisFrame))) {
        const int ui = VR_GetHistoricalUiType();
        // Presentation-only anchor. Dialogue never changes input context or consumes a button.
        UpdateVrPausePanelAnchor(nativeRigView, eye, eyeCount, ui ? ui : VR_CARD_DIALOGUE);
        if ((titleLogo && VR_TitleMenu_LogoPrompt()) || (VR_TitleMenu_UsesWheelPresentation() && VR_MenuPage() >= 0))
            Sdl3_InvertRigid(nativeRigView, titlePose);
        if (!vrPausePanelAnchorValid || !PrepareVrPausePanel(vrPausePanelAnchor, 0)) {
            SDL_Log("SheepDogVR VR: historical UI panel preparation failed: %s", SDL_GetError());
            vrGpuFaulted = 1;
        }
    } else {
        UpdateVrPausePanelAnchor(nativeRigView, 0, 0, VR_UI_NONE);
        VRCannonSight sight;
        float pose[16];
        if (nativeWorld && nativeWorldReady && !transitionBlackout && !vrGpuFaulted &&
            !historicalTv && !cinematicHandoffThisFrame && !staticCrtTest &&
            VR_GetCannonSight(&sight) && Sdl3_BuildVrUiAnchor(nativeRigView, eye, eyeCount, pose))
            PrepareVrPausePanel(pose, 1, &sight);
    }
    if (staticCrtTest && crtEnabled && !vrGpuFaulted && vrCinematicAnchorValid) {
        if (!PrepareVrPausePanel(vrCinematicAnchor, 1)) {
            vrCinematicFrameReady = 0;
            SDL_Log("SheepDogVR cinematic static CRT test: shared panel preparation failed: %s",
                    SDL_GetError());
        }
    }
    vrFrame3dDraws = vrFrame3dVertices = 0;
    vrFrameXyzwDraws = vrFrameXyzwVertices = 0;
    vrTraceDraws = 0;

    for (i = 0; i < eyeCount; i++) {
        Uint64 eyeStart = SDL_GetTicksNS();
        float eyeView[16];
        float rigView[16];
        flushColorTarget = (SDL_GPUTexture *)eye[i].color_texture;
        flushDepthTarget = (SDL_GPUTexture *)eye[i].depth_texture;
        flushWidth = (u32)eye[i].width;
        flushHeight = (u32)eye[i].height;
        /* The independent experiment uses the cube prototype's XR view
         * directly. The historical gameplay rig is deliberately excluded. */
        if (nativeWorld) {
            SDL_memcpy(rigView, nativeRigView, sizeof(nativeRigView));
            /* Sdl3_MatMul follows the renderer's historical argument
             * convention, so passing (rigView, eye.view) produces the
             * mathematical eye.view * rigView chain. Passing the operands in
             * the opposite order rotates the rig translation with the head. */
            Sdl3_MatMul(rigView, eye[i].view, eyeView);
        } else {
            PrepareVrRig(rigView);
            Sdl3_MatMul(rigView, eye[i].view, eyeView);
        }
        flushView = eyeView;
        flushProjection = eye[i].projection;
        if (uiDebug && vrPausePanelReady) {
            static unsigned uiDebugFrame;
            if ((uiDebugFrame++ % 60) == 0) {
                float uiMvp[16], uiScreen[4];
                Sdl3_MatMul(eyeView, eye[i].projection, uiMvp);
                Sdl3_Transform(uiMvp, vrPausePanelCenter, (float)flushWidth, (float)flushHeight, uiScreen);
                SDL_Log("SheepDogVR VR UI debug: eye=%u projectedCenter=(%.2f,%.2f,%.6f) "
                        "errorFromViewportCenter=(%.2f,%.2f) worldCenter=(%.3f,%.3f,%.3f)",
                        (unsigned)i, (double)uiScreen[0], (double)uiScreen[1], (double)uiScreen[2],
                        (double)(uiScreen[0] - (float)flushWidth * 0.5f),
                        (double)(uiScreen[1] - (float)flushHeight * 0.5f),
                        (double)vrPausePanelCenter[0], (double)vrPausePanelCenter[1],
                        (double)vrPausePanelCenter[2]);
            }
        }
        if (vrGpuFaulted)
            break;
        if (transitionBlackout) {
            SDL_GPUCommandBuffer *blackCommands = Commands();
            if (!blackCommands || !DrawVrBlackEye(blackCommands, (SDL_GPUTexture *)eye[i].color_texture,
                                                  (SDL_GPUTexture *)eye[i].depth_texture)) {
                if (blackCommands)
                    SDL_CancelGPUCommandBuffer(blackCommands);
                commands = 0;
                vrGpuFaulted = 1;
                break;
            }
            submitEye(i, "black transition submission failed");
            if (vrGpuFaulted)
                break;
            continue;
        }
        if (SDL_getenv("SDW_VR_TRANSFORM_TRACE") && SDL_getenv("SDW_VR_TRANSFORM_TRACE")[0] == '1') {
            static unsigned transformTraceFrame;
            if ((transformTraceFrame++ % 60) == 0)
                SDL_Log("SheepDogVR eye %u final view: [%.5f %.5f %.5f %.5f | %.5f %.5f %.5f %.5f | %.5f %.5f %.5f %.5f | %.5f %.5f %.5f %.5f] projection: [%.5f %.5f %.5f %.5f | %.5f %.5f %.5f %.5f | %.5f %.5f %.5f %.5f | %.5f %.5f %.5f %.5f]",
                        (unsigned)i,
                        (double)eyeView[0], (double)eyeView[1], (double)eyeView[2], (double)eyeView[3],
                        (double)eyeView[4], (double)eyeView[5], (double)eyeView[6], (double)eyeView[7],
                        (double)eyeView[8], (double)eyeView[9], (double)eyeView[10], (double)eyeView[11],
                        (double)eyeView[12], (double)eyeView[13], (double)eyeView[14], (double)eyeView[15],
                        (double)eye[i].projection[0], (double)eye[i].projection[1], (double)eye[i].projection[2], (double)eye[i].projection[3],
                        (double)eye[i].projection[4], (double)eye[i].projection[5], (double)eye[i].projection[6], (double)eye[i].projection[7],
                        (double)eye[i].projection[8], (double)eye[i].projection[9], (double)eye[i].projection[10], (double)eye[i].projection[11],
                        (double)eye[i].projection[12], (double)eye[i].projection[13], (double)eye[i].projection[14], (double)eye[i].projection[15]);
        }
        if (referenceCubeEnabled) {
            float cameraPose[16];
            float units = Sdl3_VrSetting("SDW_VR_WORLD_UNITS_PER_METER", 256.0f);
            float distance = Sdl3_VrSetting("SDW_VR_REFERENCE_CUBE_DISTANCE", 3.0f) * units;
            float halfSize = Sdl3_VrSetting("SDW_VR_REFERENCE_CUBE_SIZE", 0.5f) * units * 0.5f;
            float model[16], modelView[16];
            Sdl3_InvertRigid(rigView, cameraPose);
            SDL_zeroa(model);
            model[0] = model[5] = model[10] = halfSize;
            model[15] = 1.0f;
            /* The reference cube is placed three metres along the rig's forward axis.
             * Its position is shared by both eyes; only the OpenXR view differs. */
            model[12] = cameraPose[12] - cameraPose[8] * distance;
            model[13] = cameraPose[13] - cameraPose[9] * distance;
            model[14] = cameraPose[14] - cameraPose[10] * distance;
            Sdl3_MatMul(model, eyeView, modelView);
            Sdl3_MatMul(modelView, eye[i].projection, referenceCubeMvp);
        }
        if (nativeWorld) {
            if (vrNativeCinematicIsolationActive) {
                SDL_GPUCommandBuffer *blackCommands = Commands();
                if (cinematicTrace && i == 0)
                    SDL_Log("SheepDogVR cinematic stage=native-isolation-black-eye-begin");
                if (!blackCommands || !DrawVrBlackEye(blackCommands,
                                                      (SDL_GPUTexture *)eye[i].color_texture,
                                                      (SDL_GPUTexture *)eye[i].depth_texture)) {
                    if (blackCommands)
                        SDL_CancelGPUCommandBuffer(blackCommands);
                    commands = 0;
                    vrGpuFaulted = 1;
                    if (!vrGpuFaultLogged++)
                        SDL_Log("SheepDogVR VR: black cinematic isolation eye failed: %s", SDL_GetError());
                } else {
                    submitEye(i, "black cinematic isolation submission failed");
                    if (cinematicTrace && i == 0)
                        SDL_Log("SheepDogVR cinematic stage=native-isolation-black-eye-end");
                }
            } else {
            /* The independent renderer bypasses the historical render pass, so
             * flush pending texture uploads into the same command buffer before
             * opening the XR render pass. It discards the historical draw list
             * for this mode, while preserving the original classic path. */
            if (i == 0 && !mapReady) {
                vertexCount = drawCount = 0;
                clearColor = clearDepth = 0;
                Flush();
            }
            if (nativeWorldReady) {
                SDL_GPUCommandBuffer *nativeCommands = Commands();
                if (!nativeCommands) {
                    vrGpuFaulted = 1;
                    break;
                }
                if (i == 0 && vrPausePanelReady && !staticCrtTest && !UploadVrPausePanel(nativeCommands)) {
                    SDL_CancelGPUCommandBuffer(nativeCommands);
                    commands = 0;
                    vrGpuFaulted = 1;
                    if (!vrGpuFaultLogged++)
                        SDL_Log("SheepDogVR VR: pause panel upload failed: %s", SDL_GetError());
                    break;
                }
                if (i == 0 && vrCinematicFrameReady &&
                    (staticCrtTest ? !UploadVrPausePanel(nativeCommands) : !UploadVrCinematicPanel(nativeCommands))) {
                    SDL_CancelGPUCommandBuffer(nativeCommands);
                    commands = 0;
                    vrCinematicFrameReady = 0;
                    vrCinematicPresentationFallback = 1;
                    SDL_Log("SheepDogVR VR: local cinematic panel upload failed: %s; fallback=native",
                            SDL_GetError());
                    nativeCommands = Commands();
                    if (!nativeCommands) {
                        vrGpuFaulted = 1;
                        if (!vrGpuFaultLogged++)
                            SDL_Log("SheepDogVR VR: command path unavailable after local cinematic upload failure: %s",
                                    SDL_GetError());
                        break;
                    }
                }
                if (vrCinematicFrameReady) {
                    if (cinematicTrace && i == 0)
                        SDL_Log("SheepDogVR cinematic stage=eye0-crt-begin");
                    const int blackOk = DrawVrBlackEye(nativeCommands, flushColorTarget, flushDepthTarget);
                    const int panelOk = blackOk &&
                        (staticCrtTest ? DrawVrPausePanel(nativeCommands, eyeView, eye[i].projection,
                                                          flushColorTarget, flushDepthTarget) :
                                        DrawVrCinematicPanel(nativeCommands, eyeView, eye[i].projection,
                                                              flushColorTarget, flushDepthTarget));
                    if (!blackOk || !panelOk) {
                        SDL_CancelGPUCommandBuffer(nativeCommands);
                        commands = 0;
                        vrCinematicFrameReady = 0;
                        vrCinematicPresentationFallback = 1;
                        SDL_Log("SheepDogVR VR: local cinematic presentation failed: stage=%s black=%d panel=%d; fallback=native",
                                !blackOk ? "black-eye" : "crt-panel", blackOk, panelOk);
                        nativeCommands = Commands();
                        if (!nativeCommands || !DrawNativeWorld(nativeCommands, eyeView, eye[i].projection,
                                                               flushColorTarget, flushDepthTarget,
                                                               flushWidth, flushHeight, true, firstPersonEyes)) {
                            if (nativeCommands) {
                                SDL_CancelGPUCommandBuffer(nativeCommands);
                                commands = 0;
                            }
                            SDL_Log("SheepDogVR VR: native fallback after cinematic failure unavailable; fallback=black");
                            nativeCommands = Commands();
                            if (!nativeCommands || !DrawVrBlackEye(nativeCommands, flushColorTarget, flushDepthTarget)) {
                                if (nativeCommands)
                                    SDL_CancelGPUCommandBuffer(nativeCommands);
                                commands = 0;
                                vrGpuFaulted = 1;
                                if (!vrGpuFaultLogged++)
                                    SDL_Log("SheepDogVR VR: GPU command path failed after local cinematic error: %s", SDL_GetError());
                                break;
                            }
                        }
                    }
                    if (cinematicTrace && i == 0)
                        SDL_Log("SheepDogVR cinematic stage=eye0-crt-end");
                } else {
                    if (!DrawNativeWorld(nativeCommands, eyeView, eye[i].projection, flushColorTarget, flushDepthTarget,
                                         flushWidth, flushHeight, true, firstPersonEyes)) {
                        SDL_CancelGPUCommandBuffer(nativeCommands);
                        commands = 0;
                        SDL_Log("SheepDogVR VR: local native render pass failed; fallback=black");
                        nativeCommands = Commands();
                        if (!nativeCommands || !DrawVrBlackEye(nativeCommands, flushColorTarget, flushDepthTarget)) {
                            if (nativeCommands)
                                SDL_CancelGPUCommandBuffer(nativeCommands);
                            commands = 0;
                            vrGpuFaulted = 1;
                            if (!vrGpuFaultLogged++)
                                SDL_Log("SheepDogVR VR: GPU command path failed during black fallback: %s", SDL_GetError());
                            break;
                        }
                    }
                    if (vrPausePanelReady && !staticCrtTest && !DrawVrPausePanel(nativeCommands, eyeView, eye[i].projection,
                                                               flushColorTarget, flushDepthTarget)) {
                        SDL_CancelGPUCommandBuffer(nativeCommands);
                        commands = 0;
                        vrGpuFaulted = 1;
                        if (!vrGpuFaultLogged++)
                            SDL_Log("SheepDogVR VR: pause panel render pass failed: %s", SDL_GetError());
                        break;
                    }
                }
                if (vrPausePanelReady && SDL_getenv("SDW_VR_UI_TRACE") &&
                    SDL_getenv("SDW_VR_UI_TRACE")[0] == '1') {
                    static unsigned uiEyeTrace;
                    static unsigned hubInfoTrace;
                    const bool traceEye = vrPausePanelCaptureType == VR_UI_HUB_LEVEL_INFO ||
                                          vrPausePanelCaptureType == VR_UI_BATTERY_HUD ?
                                          (hubInfoTrace++ % 120) < 2 : (uiEyeTrace++ % 120) == 0;
                    if (traceEye)
                        SDL_Log("SheepDogVR VR UI: panel=%s submitted eye=%u",
                                VR_GetHistoricalUiTypeName(VR_GetHistoricalUiType()), (unsigned)i);
                }
            }
            }
            if (commands && i == 0)
                (void)MirrorVrEye(commands,
                                  desktopMirrorSource ? desktopMirrorSource : (SDL_GPUTexture *)eye[i].color_texture,
                                  desktopMirrorSource ? desktopMirrorWidth : (u32)eye[i].width,
                                  desktopMirrorSource ? desktopMirrorHeight : (u32)eye[i].height);
            if (commands)
                submitEye(i, "native eye submission failed");
            if (vrGpuFaulted)
                break;
            continue;
        }
        RestoreStereoBatch();
        clearColor = clearDepth = 1;
        Flush();
        if (i == 0)
            (void)MirrorVrEye(commands,
                              desktopMirrorSource ? desktopMirrorSource : (SDL_GPUTexture *)eye[i].color_texture,
                              desktopMirrorSource ? desktopMirrorWidth : (u32)eye[i].width,
                              desktopMirrorSource ? desktopMirrorHeight : (u32)eye[i].height);
        if (commands)
            submitEye(i, "historical eye submission failed");
        else if (!fixImageHandoff)
            VR_GameReleaseView((int)i);
        if (perf && (perfFrame % 60) == 0)
            SDL_Log("SheepD3D VR: eye %u preparation %.3f ms, vertices %u, batches %u",
                    (unsigned)i, (double)(SDL_GetTicksNS() - eyeStart) / 1000000.0,
                    (unsigned)stereoVertexCount, (unsigned)stereoDrawCount);
    }
    if (vrGpuFaulted) {
        if (commands) {
            SDL_CancelGPUCommandBuffer(commands);
            commands = 0;
        }
        VR_GameEndFrameNoRender();
        vrCinematicHistoricalFrameReady = 0;
        vrCinematicHistoricalPassCount = 0;
        return SDL3_E_FAIL;
    }
    if (vrSceneTransitionActive && !transitionBlackout) {
        vrSceneTransitionActive = 0;
        SDL_Log("SheepDogVR VR transition: native scene rendering resumed");
    }
    flushColorTarget = flushDepthTarget = 0;
    flushWidth = flushHeight = 0;
    flushView = flushProjection = 0;
    current ^= 1;
    if (fixImageHandoff && compositionLayerEnabled)
        VR_CompositionQuadSubmit();
    VR_GameEndFrame();
    if (cinematicTrace && vrCinematicHistoricalFrameNumber && vrCinematicHistoricalPassCount)
        SDL_Log("SheepDogVR cinematic stage=historical-frame-end frame=%" SDL_PRIu64
                " passes=%u ready=%d nextFrame=clear",
                vrCinematicHistoricalFrameNumber, (unsigned)vrCinematicHistoricalPassCount,
                vrCinematicHistoricalFrameReady);
    /* PresentVR is the authoritative historical-frame boundary. The next
     * simulation/render frame must start its first Flush with CLEAR/CLEAR,
     * even while Cine remains active across several OpenXR frames. */
    vrCinematicHistoricalFrameReady = 0;
    vrCinematicHistoricalPassCount = 0;
    if ((perf || (SDL_getenv("SDW_VR_TRACE_PIPELINE") && SDL_getenv("SDW_VR_TRACE_PIPELINE")[0] == '1')) &&
        (perfFrame % 60) == 0)
        SDL_Log("SheepD3D VR: pipeline counters XYZ draws=%u vertices=%u, XYZRHW draws=%u vertices=%u, ProcessVertices ranges=%u, dynamic triangles=%u, referenceCube=%s",
                (unsigned)vrFrame3dDraws, (unsigned)vrFrame3dVertices,
                (unsigned)vrFrameXyzwDraws, (unsigned)vrFrameXyzwVertices,
                (unsigned)vrProcessedRanges, (unsigned)nativeDynamicFrameTriangles,
                referenceCubeEnabled ? "on" : "off");
    if (perf && (perfFrame++ % 60) == 0)
        SDL_Log("SheepD3D VR: total frame %.3f ms (target 13.89 ms)",
                (double)(SDL_GetTicksNS() - frameStart) / 1000000.0);
#ifndef SDW_QUEST_XR
    Sdl3_LimitFrameRate();
#endif
    return 0;
}
#endif

#ifndef SDW_ENABLE_VR
void Sdl3RenderDevice::BeginSceneTransition()
{
}
#endif

static SDL_GPUShaderFormat Sdl3_ShaderFormats()
{
    return SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_DXBC | SDL_GPU_SHADERFORMAT_MSL;
}

class Sdl3RenderBackend : public RenderBackend {
public:
    Sdl3RenderBackend(const char *driver, const char *name) : driver(driver), name(name) {}
    const char *Name() const { return name; }
    int PrepareDisplay(D3DApp *app)
    {
        (void)app;
        if (!Sdl3_InitVideo() || !SDL_GPUSupportsShaderFormats(Sdl3_ShaderFormats(), driver)) {
            SDL_Log("SheepD3D: %s: %s", driver, SDL_GetError());
            return 0;
        }
        return 1;
    }
    /* a normal window at the render size, resizable (the frame is scaled into it); Vulkan and Metal need flags */
    unsigned WindowFlags() const
    {
        unsigned flags = PLATFORM_WINDOW_DECORATED;
        if (SDL_strcmp(driver, "vulkan") == 0)
            flags |= PLATFORM_WINDOW_VULKAN;
        else if (SDL_strcmp(driver, "metal") == 0)
            flags |= PLATFORM_WINDOW_METAL;
        return flags;
    }
    void WindowSize(int *width, int *height) const
    {
        if (g_options.vr) {
            int requestedWidth = SDL_getenv("SDW_VR_MIRROR_WIDTH") ? SDL_atoi(SDL_getenv("SDW_VR_MIRROR_WIDTH")) : 1280;
            int requestedHeight = SDL_getenv("SDW_VR_MIRROR_HEIGHT") ? SDL_atoi(SDL_getenv("SDW_VR_MIRROR_HEIGHT")) : 720;
            *width = SDL_max(320, SDL_min(1280, requestedWidth));
            *height = SDL_max(180, SDL_min(720, requestedHeight));
        } else {
            *width = SDL3_WINDOW_WIDTH;
            *height = SDL3_WINDOW_HEIGHT;
        }
    }

    RenderDevice *CreateDevice(D3DApp *app, long *result)
    {
        SDL_GPUDevice *gpu = 0;
        SDL_Window *window = Platform_Window();
        Sdl3RenderDevice *device;
        int vrMode = 0;
        const u32 width = (u32)SDL3_WINDOW_WIDTH, height = (u32)SDL3_WINDOW_HEIGHT;

        *result = SDL3_E_FAIL;
        if (!window || !Sdl3_InitVideo())
            return 0;
#ifndef __ANDROID__
        SDW_D3D12_PrepareDiagnostics(driver);
#endif
#ifdef SDW_ENABLE_VR
        const char *optionsSelfTest = SDL_getenv("SDW_VR_OPTIONS_SELF_TEST");
        if (g_options.vr && (!optionsSelfTest || !optionsSelfTest[0])) {
            SDL_PropertiesID props = SDL_CreateProperties();
            VR_PrepareGPUProperties((unsigned long long)props);
            SDL_SetStringProperty(props, SDL_PROP_GPU_DEVICE_CREATE_NAME_STRING, driver);
            gpu = SDL_CreateGPUDeviceWithProperties(props);
            SDL_DestroyProperties(props);
            if (gpu) {
                vrMode = VR_GameInit(gpu);
                if (!vrMode) {
                    VR_GameShutdown();
                    SDL_DestroyGPUDevice(gpu);
#ifdef SDW_QUEST_XR
                    return nullptr;
#else
                    gpu = SDL_CreateGPUDevice(Sdl3_ShaderFormats(), false, driver);
#endif
                }
            }
#ifndef SDW_QUEST_XR
            if (!gpu)
                gpu = SDL_CreateGPUDevice(Sdl3_ShaderFormats(), false, driver);
#endif
        } else
#endif
#ifdef SDW_QUEST_XR
        if (QuestPanelEnabled())
            gpu = QuestCreateDevice();
        else
#endif
            gpu = SDL_CreateGPUDevice(Sdl3_ShaderFormats(), false, driver);
        if (!gpu) {
            SDL_Log("SheepD3D: SDL_CreateGPUDevice(%s): %s", driver, SDL_GetError());
            return 0;
        }
        SDL_Log("SheepD3D: using SDL GPU driver %s", SDL_GetGPUDeviceDriver(gpu));
        if (
#ifdef SDW_QUEST_XR
            !vrMode && !QuestPanelEnabled() &&
#endif
            !SDL_ClaimWindowForGPUDevice(gpu, window)) {
            SDL_Log("SheepD3D: SDL_ClaimWindowForGPUDevice: %s", SDL_GetError());
            SDL_DestroyGPUDevice(gpu);
            return 0;
        }
        if (vrMode)
            g_options.msaa = 0;
        device = new Sdl3RenderDevice(gpu, window, width, height, vrMode);
        if (!device->Init()) {
            SDL_Log("SheepD3D: %s: %s", device->Name(), SDL_GetError());
            delete device;
            return 0;
        }
        *result = D3DApp_StartWithoutDirectDraw(app, width, height);
        if (*result < 0) {
            delete device;
            return 0;
        }
        return device;
    }

private:
    const char *driver, *name;
};

RenderBackend *Sdl3_CreateRenderBackend(const char *driver, const char *name)
{
    return new Sdl3RenderBackend(driver, name);
}

int Sdl3_DriverAvailable(const char *driver)
{
    return Sdl3_InitVideo() && SDL_GPUSupportsShaderFormats(Sdl3_ShaderFormats(), driver);
}
