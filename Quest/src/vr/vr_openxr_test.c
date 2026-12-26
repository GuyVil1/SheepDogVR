/*
  Copyright (C) 1997-2026 Sam Lantinga <slouken@libsdl.org>

  This software is provided 'as-is', without any express or implied
  warranty.  In no event will the authors be held liable for any damages
  arising from the use of this software.

  Permission is granted to anyone to use this software for any purpose,
  including commercial applications, and to alter it and redistribute it
  freely.
*/

/*
 * testgpu_spinning_cube_xr.c - SDL3 GPU API OpenXR Spinning Cubes Test
 *
 * This is an XR-enabled version of testgpu_spinning_cube that renders
 * spinning colored cubes in VR using OpenXR and SDL's GPU API.
 *
 * Rendering approach: Multi-pass stereo (one render pass per eye)
 * This is the simplest and most compatible approach, working on all
 * OpenXR-capable platforms (Desktop VR runtimes, Quest, etc.)
 *
 * For more information on stereo rendering techniques, see:
 * - Multi-pass: Traditional, 2 render passes (used here)
 * - Multiview (GL_OVR_multiview): Single pass with texture arrays
 * - Single-pass instanced: GPU instancing to select eye
 */

#include <SDL3/SDL.h>

/* Include OpenXR headers BEFORE SDL_openxr.h to get full type definitions */
#ifdef HAVE_OPENXR_H
#include <openxr/openxr.h>
#else
/* SDL includes a copy for building on systems without the OpenXR SDK */
#include "../src/video/khronos/openxr/openxr.h"
#endif

#include <SDL3/SDL_openxr.h>
#include "../platform/options.h"
#include "vr.h"

/* Standard library for exit() */
#include <stdlib.h>

/* Include compiled shader bytecode for all backends */
#include "testgpu/cube.frag.dxil.h"
#include "testgpu/cube.frag.spv.h"
#include "testgpu/cube.vert.dxil.h"
#include "testgpu/cube.vert.spv.h"

#define CHECK_CREATE(var, thing) { if (!(var)) { SDL_Log("Failed to create %s: %s", thing, SDL_GetError()); return false; } }
#define XR_CHECK(result, msg) do { if (XR_FAILED(result)) { SDL_Log("OpenXR Error: %s (result=%d)", msg, (int)(result)); return false; } } while(0)
#define XR_CHECK_QUIT(result, msg) do { if (XR_FAILED(result)) { SDL_Log("OpenXR Error: %s (result=%d)", msg, (int)(result)); quit(2); return; } } while(0)

/* ========================================================================
 * Math Types and Functions
 * ======================================================================== */

typedef struct { float x, y, z; } Vec3;
typedef struct { float m[16]; } Mat4;

static VRGameView game_views[2];
static int game_view_count;
static int game_frame_active;
static int game_image_acquired[2];
static Uint64 game_frame_counter;
static Uint64 game_submit_counter;
static Mat4 xr_reference_pose;
static bool xr_reference_valid;
static bool xr_recenter_requested;
static float xr_world_units_per_meter = 256.0f;

static void mat4_to_array(const Mat4 *m, float out[16])
{
    SDL_memcpy(out, m->m, sizeof(m->m));
}

static Mat4 Mat4_InvertRigid(Mat4 view)
{
    Mat4 object = {{0}};
    int r, c;
    for (r = 0; r < 3; r++)
        for (c = 0; c < 3; c++)
            object.m[r * 4 + c] = view.m[c * 4 + r];
    object.m[15] = 1.0f;
    object.m[12] = -(view.m[12] * object.m[0] + view.m[13] * object.m[4] + view.m[14] * object.m[8]);
    object.m[13] = -(view.m[12] * object.m[1] + view.m[13] * object.m[5] + view.m[14] * object.m[9]);
    object.m[14] = -(view.m[12] * object.m[2] + view.m[13] * object.m[6] + view.m[14] * object.m[10]);
    return object;
}

static Mat4 Mat4_Multiply(Mat4 a, Mat4 b)
{
    Mat4 result = {{0}};
    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < 4; j++) {
            for (int k = 0; k < 4; k++) {
                result.m[i * 4 + j] += a.m[i * 4 + k] * b.m[k * 4 + j];
            }
        }
    }
    return result;
}

static Mat4 Mat4_Translation(float x, float y, float z)
{
    return (Mat4){{ 1,0,0,0, 0,1,0,0, 0,0,1,0, x,y,z,1 }};
}

static Mat4 Mat4_Scale(float s)
{
    return (Mat4){{ s,0,0,0, 0,s,0,0, 0,0,s,0, 0,0,0,1 }};
}

static Mat4 Mat4_RotationY(float rad)
{
    float c = SDL_cosf(rad), s = SDL_sinf(rad);
    return (Mat4){{ c,0,-s,0, 0,1,0,0, s,0,c,0, 0,0,0,1 }};
}

static Mat4 Mat4_RotationX(float rad)
{
    float c = SDL_cosf(rad), s = SDL_sinf(rad);
    return (Mat4){{ 1,0,0,0, 0,c,s,0, 0,-s,c,0, 0,0,0,1 }};
}

/* Convert XrPosef to view matrix (inverted transform) */
static Mat4 Mat4_FromXrPose(XrPosef pose)
{
    float x = pose.orientation.x, y = pose.orientation.y;
    float z = pose.orientation.z, w = pose.orientation.w;

    /* Quaternion to rotation matrix columns */
    Vec3 right = { 1-2*(y*y+z*z), 2*(x*y+w*z), 2*(x*z-w*y) };
    Vec3 up = { 2*(x*y-w*z), 1-2*(x*x+z*z), 2*(y*z+w*x) };
    Vec3 fwd = { 2*(x*z+w*y), 2*(y*z-w*x), 1-2*(x*x+y*y) };
    Vec3 pos = { pose.position.x, pose.position.y, pose.position.z };

    /* Inverted transform for view matrix */
    float dr = -(right.x*pos.x + right.y*pos.y + right.z*pos.z);
    float du = -(up.x*pos.x + up.y*pos.y + up.z*pos.z);
    float df = -(fwd.x*pos.x + fwd.y*pos.y + fwd.z*pos.z);

    return (Mat4){{ right.x,up.x,fwd.x,0, right.y,up.y,fwd.y,0, right.z,up.z,fwd.z,0, dr,du,df,1 }};
}

static int depth_reversed = 0;

/* Create asymmetric projection matrix from XR FOV */
static Mat4 Mat4_Projection(XrFovf fov, float nearZ, float farZ)
{
    float tL = SDL_tanf(fov.angleLeft), tR = SDL_tanf(fov.angleRight);
    float tU = SDL_tanf(fov.angleUp), tD = SDL_tanf(fov.angleDown);
    float w = tR - tL, h = tU - tD;

    if (depth_reversed) {
        /* D3D [0,1] reversed-Z: near maps to 1, far maps to 0. */
        return (Mat4){{
            2/w, 0, 0, 0,
            0, 2/h, 0, 0,
            (tR+tL)/w, (tU+tD)/h, nearZ/(farZ-nearZ), -1,
            0, 0, (farZ*nearZ)/(farZ-nearZ), 0
        }};
    }

    return (Mat4){{
        2/w, 0, 0, 0,
        0, 2/h, 0, 0,
        (tR+tL)/w, (tU+tD)/h, -farZ/(farZ-nearZ), -1,
        0, 0, -(farZ*nearZ)/(farZ-nearZ), 0
    }};
}

/* ========================================================================
 * Vertex Data
 * ======================================================================== */

typedef struct {
    float x, y, z;
    Uint8 r, g, b, a;
} PositionColorVertex;

/* Cube vertices - 0.25m half-size, each face a different color */
static const float CUBE_HALF_SIZE = 0.25f;

/* ========================================================================
 * OpenXR Function Pointers (loaded dynamically)
 * ======================================================================== */

static PFN_xrGetInstanceProcAddr pfn_xrGetInstanceProcAddr = NULL;
static PFN_xrGetInstanceProperties pfn_xrGetInstanceProperties = NULL;
static PFN_xrEnumerateViewConfigurationViews pfn_xrEnumerateViewConfigurationViews = NULL;
static PFN_xrEnumerateSwapchainImages pfn_xrEnumerateSwapchainImages = NULL;
static PFN_xrCreateReferenceSpace pfn_xrCreateReferenceSpace = NULL;
static PFN_xrDestroySpace pfn_xrDestroySpace = NULL;
static PFN_xrDestroySession pfn_xrDestroySession = NULL;
static PFN_xrDestroyInstance pfn_xrDestroyInstance = NULL;
static PFN_xrPollEvent pfn_xrPollEvent = NULL;
static PFN_xrBeginSession pfn_xrBeginSession = NULL;
static PFN_xrEndSession pfn_xrEndSession = NULL;
static PFN_xrWaitFrame pfn_xrWaitFrame = NULL;
static PFN_xrBeginFrame pfn_xrBeginFrame = NULL;
static PFN_xrEndFrame pfn_xrEndFrame = NULL;
static PFN_xrLocateSpace pfn_xrLocateSpace = NULL;
static PFN_xrLocateViews pfn_xrLocateViews = NULL;
static PFN_xrAcquireSwapchainImage pfn_xrAcquireSwapchainImage = NULL;
static PFN_xrWaitSwapchainImage pfn_xrWaitSwapchainImage = NULL;
static PFN_xrReleaseSwapchainImage pfn_xrReleaseSwapchainImage = NULL;
static PFN_xrStringToPath pfn_xrStringToPath = NULL;
static PFN_xrCreateActionSet pfn_xrCreateActionSet = NULL;
static PFN_xrCreateAction pfn_xrCreateAction = NULL;
static PFN_xrSuggestInteractionProfileBindings pfn_xrSuggestInteractionProfileBindings = NULL;
static PFN_xrAttachSessionActionSets pfn_xrAttachSessionActionSets = NULL;
static PFN_xrSyncActions pfn_xrSyncActions = NULL;
static PFN_xrGetActionStateVector2f pfn_xrGetActionStateVector2f = NULL;
static PFN_xrGetActionStateFloat pfn_xrGetActionStateFloat = NULL;
static PFN_xrGetActionStateBoolean pfn_xrGetActionStateBoolean = NULL;
static PFN_xrGetCurrentInteractionProfile pfn_xrGetCurrentInteractionProfile = NULL;
static PFN_xrPathToString pfn_xrPathToString = NULL;

/* ========================================================================
 * Global State
 * ======================================================================== */

/* OpenXR state */
static XrInstance xr_instance = XR_NULL_HANDLE;
static XrSystemId xr_system_id = XR_NULL_SYSTEM_ID;
static XrSession xr_session = XR_NULL_HANDLE;
static XrSpace xr_local_space = XR_NULL_HANDLE;
static XrSpace xr_view_space = XR_NULL_HANDLE;
static bool xr_session_running = false;
static bool xr_session_focused = false;
static bool xr_should_quit = false;
static XrActionSet touch_action_set = XR_NULL_HANDLE;
static XrAction touch_left_stick = XR_NULL_HANDLE;
static XrAction touch_right_stick = XR_NULL_HANDLE;
static XrAction touch_left_trigger = XR_NULL_HANDLE;
static XrAction touch_right_trigger = XR_NULL_HANDLE;
static XrAction touch_left_grip = XR_NULL_HANDLE;
static XrAction touch_right_grip = XR_NULL_HANDLE;
static XrAction touch_buttons[12] = { XR_NULL_HANDLE };
static XrPath touch_subaction_left = XR_NULL_PATH;
static XrPath touch_subaction_right = XR_NULL_PATH;
static int touch_available = 0;
static int touch_axes[5] = {0};
static unsigned char touch_button_state[12] = {0};
static float touch_left_trigger_value = 0.0f;
static float touch_right_trigger_value = 0.0f;
static float touch_left_grip_value = 0.0f;
static float touch_right_grip_value = 0.0f;
static int touch_left_trigger_held = 0;
static int touch_previous_left_trigger_held = 0;
static int touch_gadget_release_pulse = 0;
static int touch_menu_context = 0;
static int touch_gadget_context = 0;
static Uint64 touch_trace_ticks = 0;
static int touch_left_stick_active = 0;
static int touch_right_stick_active = 0;
static int touch_profile_logged_after_focus = 0;
static void sync_touch_actions(void);

static int touch_env_is_one(const char *name)
{
    const char *value = SDL_getenv(name);
    return value && value[0] == '1';
}

static int touch_controls_enabled(void)
{
    return touch_env_is_one("SDW_VR_TOUCH_CONTROLS");
}

static const char *touch_env_value(const char *name)
{
    const char *value = SDL_getenv(name);
    return value && value[0] ? value : "<unset>";
}

static int touch_trace_requested(void)
{
    return touch_controls_enabled() || touch_env_is_one("SDW_VR_TOUCH_LEFT_STICK") ||
           touch_env_is_one("SDW_VR_TOUCH_MOVE") || touch_env_is_one("SDW_VR_TOUCH_ACTIONS") ||
           touch_env_is_one("SDW_VR_TOUCH_MODIFIERS") || touch_env_is_one("SDW_VR_TOUCH_GADGETS") ||
           touch_env_is_one("SDW_VR_TOUCH_LOOK") || touch_env_is_one("SDW_VR_TOUCH_UI");
}

static void touch_log_configuration(void)
{
    SDL_Log("SheepDogVR Touch config: master=%s move=%s actions=%s modifiers=%s gadgets=%s look=%s ui=%s leftStickAlias=%s requested=%d configured=%d",
            touch_env_value("SDW_VR_TOUCH_CONTROLS"),
            touch_env_value("SDW_VR_TOUCH_MOVE"),
            touch_env_value("SDW_VR_TOUCH_ACTIONS"),
            touch_env_value("SDW_VR_TOUCH_MODIFIERS"),
            touch_env_value("SDW_VR_TOUCH_GADGETS"),
            touch_env_value("SDW_VR_TOUCH_LOOK"),
            touch_env_value("SDW_VR_TOUCH_UI"),
            touch_env_value("SDW_VR_TOUCH_LEFT_STICK"),
            touch_trace_requested() ? 1 : 0,
            (touch_controls_enabled() || touch_env_is_one("SDW_VR_TOUCH_LEFT_STICK")) ? 1 : 0);
}

static XrResult touch_log_xr_result(const char *operation, XrResult result)
{
    SDL_Log("SheepDogVR Touch OpenXR: %s result=%d", operation, result);
    return result;
}

static void touch_log_current_profiles(void)
{
    XrPath paths[2] = { touch_subaction_left, touch_subaction_right };
    const char *hands[2] = { "left", "right" };

    if (touch_profile_logged_after_focus)
        return;
    touch_profile_logged_after_focus = 1;

    for (int i = 0; i < 2; i++) {
        XrInteractionProfileState profile = { XR_TYPE_INTERACTION_PROFILE_STATE };
        XrResult result = XR_ERROR_FUNCTION_UNSUPPORTED;
        char profileName[128] = "<unknown>";
        uint32_t length = 0;
        if (pfn_xrGetCurrentInteractionProfile && xr_session && paths[i] != XR_NULL_PATH)
            result = pfn_xrGetCurrentInteractionProfile(xr_session, paths[i], &profile);
        if (XR_SUCCEEDED(result) && profile.interactionProfile != XR_NULL_PATH &&
            pfn_xrPathToString && pfn_xrPathToString(xr_instance, profile.interactionProfile,
                                                     (uint32_t)sizeof(profileName), &length, profileName) == XR_SUCCESS) {
            profileName[sizeof(profileName) - 1] = 0;
        }
        SDL_Log("SheepDogVR Touch OpenXR: current_profile hand=%s result=%d path=%s",
                hands[i], result, profileName);
    }
}

static int touch_group_enabled(const char *name, const char *legacyAlias)
{
    const char *master = SDL_getenv("SDW_VR_TOUCH_CONTROLS");
    const char *alias = legacyAlias ? SDL_getenv(legacyAlias) : NULL;
    const char *group = SDL_getenv(name);
    if (!master || master[0] != '1')
        return alias && alias[0] == '1';
    /* Once the complete Touch mode is selected, the master switch owns the
     * mapping.  A stale left-stick compatibility alias from a 5B.1 launch
     * must not silently disable movement in the full mapping. */
    return !group || group[0] == '1';
}

/* Swapchain state */
typedef struct {
    XrSwapchain swapchain;
    SDL_GPUTexture **images;
    SDL_GPUTexture *depth_texture;  /* Local depth buffer for z-ordering */
    XrExtent2Di size;
    SDL_GPUTextureFormat format;
    Uint32 image_count;
} VRSwapchain;

/* Depth buffer format, default to D24, but fall down to D16 if D24 is unsupported on this hardware. */
static SDL_GPUTextureFormat depth_format = SDL_GPU_TEXTUREFORMAT_D24_UNORM;

static VRSwapchain *vr_swapchains = NULL;
static XrView *xr_views = NULL;
static Uint32 view_count = 0;
static VRSwapchain vr_composition_quad;
static bool vr_composition_quad_ready = false;
static bool vr_composition_quad_acquired = false;
typedef struct {
    XrPosef origin;
    bool valid;
    bool spatial;
    bool click;
    bool recenter;
    int source;
    XrTime localChange;
} TvAnchor;
static TvAnchor tv_anchor;

static bool vr_composition_quad_submitted = false;
static Uint64 vr_composition_quad_acquire_counter = 0;
static Uint64 vr_composition_quad_release_counter = 0;

/* SDL GPU state */
static SDL_GPUDevice *gpu_device = NULL;
static SDL_GPUGraphicsPipeline *pipeline = NULL;
static SDL_GPUBuffer *vertex_buffer = NULL;
static SDL_GPUBuffer *index_buffer = NULL;

/* Animation time */
static float anim_time = 0.0f;
static Uint64 last_ticks = 0;

/* Cube scene configuration */
#define NUM_CUBES 5
static Vec3 cube_positions[NUM_CUBES] = {
    { 0.0f, 0.0f, -2.0f },      /* Center, in front */
    { -1.2f, 0.4f, -2.5f },     /* Upper left */
    { 1.2f, 0.3f, -2.5f },      /* Upper right */
    { -0.6f, -0.4f, -1.8f },    /* Lower left close */
    { 0.6f, -0.3f, -1.8f },     /* Lower right close */
};
static float cube_scales[NUM_CUBES] = { 1.0f, 0.6f, 0.6f, 0.5f, 0.5f };
static float cube_speeds[NUM_CUBES] = { 1.0f, 1.5f, -1.2f, 2.0f, -0.8f };
static int vr_exit_code = 1;

static bool composition_quad_requested(void)
{
    const char *enabled = SDL_getenv("SDW_VR_CRT_COMPOSITION_LAYER");
    return enabled && enabled[0] == '1';
}

static void destroy_composition_quad(void)
{
    if (vr_composition_quad.depth_texture) {
        SDL_ReleaseGPUTexture(gpu_device, vr_composition_quad.depth_texture);
        vr_composition_quad.depth_texture = NULL;
    }
    if (vr_composition_quad.swapchain) {
        SDL_DestroyGPUXRSwapchain(gpu_device, vr_composition_quad.swapchain,
                                  vr_composition_quad.images);
        vr_composition_quad.swapchain = XR_NULL_HANDLE;
    }
    vr_composition_quad.images = NULL;
    vr_composition_quad_ready = false;
    vr_composition_quad_acquired = false;
    vr_composition_quad_submitted = false;
}

/* ========================================================================
 * Cleanup and Quit
 * ======================================================================== */

static void quit(int rc)
{
    SDL_Log("Cleaning up...");

    /* CRITICAL: Wait for GPU to finish before destroying resources
     * Per PR #14837 discussion - prevents Vulkan validation errors */
    if (gpu_device) {
        SDL_WaitForGPUIdle(gpu_device);
    }

    /* Release GPU resources first */
    if (pipeline) {
        SDL_ReleaseGPUGraphicsPipeline(gpu_device, pipeline);
        pipeline = NULL;
    }
    if (vertex_buffer) {
        SDL_ReleaseGPUBuffer(gpu_device, vertex_buffer);
        vertex_buffer = NULL;
    }
    if (index_buffer) {
        SDL_ReleaseGPUBuffer(gpu_device, index_buffer);
        index_buffer = NULL;
    }

    /* Release swapchains and depth textures */
    if (vr_swapchains) {
        for (Uint32 i = 0; i < view_count; i++) {
            if (vr_swapchains[i].depth_texture) {
                SDL_ReleaseGPUTexture(gpu_device, vr_swapchains[i].depth_texture);
            }
            if (vr_swapchains[i].swapchain) {
                SDL_DestroyGPUXRSwapchain(gpu_device, vr_swapchains[i].swapchain, vr_swapchains[i].images);
            }
        }
        SDL_free(vr_swapchains);
        vr_swapchains = NULL;
    }
    destroy_composition_quad();

    if (xr_views) {
        SDL_free(xr_views);
        xr_views = NULL;
    }

    /* Destroy OpenXR resources */
    if (xr_local_space && pfn_xrDestroySpace) {
        pfn_xrDestroySpace(xr_local_space);
        xr_local_space = XR_NULL_HANDLE;
    }
    if (xr_view_space && pfn_xrDestroySpace) {
        pfn_xrDestroySpace(xr_view_space);
        xr_view_space = XR_NULL_HANDLE;
    }
    if (xr_session && pfn_xrDestroySession) {
        pfn_xrDestroySession(xr_session);
        xr_session = XR_NULL_HANDLE;
    }

    /* Destroy GPU device (this also handles XR instance cleanup) */
    if (gpu_device) {
        SDL_DestroyGPUDevice(gpu_device);
        gpu_device = NULL;
    }

    SDL_Quit();
    vr_exit_code = rc;
}

/* ========================================================================
 * Shader Loading
 * ======================================================================== */

static SDL_GPUShader *load_shader(bool is_vertex, Uint32 sampler_count, Uint32 uniform_buffer_count)
{
    SDL_GPUShaderCreateInfo createinfo;
    createinfo.num_samplers = sampler_count;
    createinfo.num_storage_buffers = 0;
    createinfo.num_storage_textures = 0;
    createinfo.num_uniform_buffers = uniform_buffer_count;

    SDL_GPUShaderFormat format = SDL_GetGPUShaderFormats(gpu_device);
    if (format & SDL_GPU_SHADERFORMAT_DXIL) {
        createinfo.format = SDL_GPU_SHADERFORMAT_DXIL;
        if (is_vertex) {
            createinfo.code = cube_vert_dxil;
            createinfo.code_size = cube_vert_dxil_len;
            createinfo.entrypoint = "main";
        } else {
            createinfo.code = cube_frag_dxil;
            createinfo.code_size = cube_frag_dxil_len;
            createinfo.entrypoint = "main";
        }
    } else if (format & SDL_GPU_SHADERFORMAT_SPIRV) {
        createinfo.format = SDL_GPU_SHADERFORMAT_SPIRV;
        if (is_vertex) {
            createinfo.code = cube_vert_spv;
            createinfo.code_size = cube_vert_spv_len;
            createinfo.entrypoint = "main";
        } else {
            createinfo.code = cube_frag_spv;
            createinfo.code_size = cube_frag_spv_len;
            createinfo.entrypoint = "main";
        }
    } else {
        SDL_Log("No supported shader format found!");
        return NULL;
    }

    createinfo.stage = is_vertex ? SDL_GPU_SHADERSTAGE_VERTEX : SDL_GPU_SHADERSTAGE_FRAGMENT;
    createinfo.props = 0;

    return SDL_CreateGPUShader(gpu_device, &createinfo);
}

/* ========================================================================
 * OpenXR Function Loading
 * ======================================================================== */

static bool load_xr_functions(void)
{
    pfn_xrGetInstanceProcAddr = (PFN_xrGetInstanceProcAddr)SDL_OpenXR_GetXrGetInstanceProcAddr();
    if (!pfn_xrGetInstanceProcAddr) {
        SDL_Log("Failed to get xrGetInstanceProcAddr");
        return false;
    }

#define XR_LOAD(fn) \
    if (XR_FAILED(pfn_xrGetInstanceProcAddr(xr_instance, #fn, (PFN_xrVoidFunction*)&pfn_##fn))) { \
        SDL_Log("Failed to load " #fn); \
        return false; \
    }

    XR_LOAD(xrEnumerateViewConfigurationViews);
    XR_LOAD(xrGetInstanceProperties);
    XR_LOAD(xrEnumerateSwapchainImages);
    XR_LOAD(xrCreateReferenceSpace);
    XR_LOAD(xrDestroySpace);
    XR_LOAD(xrDestroySession);
    XR_LOAD(xrDestroyInstance);
    XR_LOAD(xrPollEvent);
    XR_LOAD(xrBeginSession);
    XR_LOAD(xrEndSession);
    XR_LOAD(xrWaitFrame);
    XR_LOAD(xrBeginFrame);
    XR_LOAD(xrEndFrame);
    XR_LOAD(xrLocateSpace);
    XR_LOAD(xrLocateViews);
    XR_LOAD(xrAcquireSwapchainImage);
    XR_LOAD(xrWaitSwapchainImage);
    XR_LOAD(xrReleaseSwapchainImage);

    /* Touch actions are optional for runtimes that expose only a gamepad. Do
     * not make the validated keyboard/Xbox path fail when an action entry
     * point is unavailable. */
    pfn_xrGetInstanceProcAddr(xr_instance, "xrStringToPath", (PFN_xrVoidFunction*)&pfn_xrStringToPath);
    pfn_xrGetInstanceProcAddr(xr_instance, "xrCreateActionSet", (PFN_xrVoidFunction*)&pfn_xrCreateActionSet);
    pfn_xrGetInstanceProcAddr(xr_instance, "xrCreateAction", (PFN_xrVoidFunction*)&pfn_xrCreateAction);
    pfn_xrGetInstanceProcAddr(xr_instance, "xrSuggestInteractionProfileBindings", (PFN_xrVoidFunction*)&pfn_xrSuggestInteractionProfileBindings);
    pfn_xrGetInstanceProcAddr(xr_instance, "xrAttachSessionActionSets", (PFN_xrVoidFunction*)&pfn_xrAttachSessionActionSets);
    pfn_xrGetInstanceProcAddr(xr_instance, "xrSyncActions", (PFN_xrVoidFunction*)&pfn_xrSyncActions);
    pfn_xrGetInstanceProcAddr(xr_instance, "xrGetActionStateVector2f", (PFN_xrVoidFunction*)&pfn_xrGetActionStateVector2f);
    pfn_xrGetInstanceProcAddr(xr_instance, "xrGetActionStateFloat", (PFN_xrVoidFunction*)&pfn_xrGetActionStateFloat);
    pfn_xrGetInstanceProcAddr(xr_instance, "xrGetActionStateBoolean", (PFN_xrVoidFunction*)&pfn_xrGetActionStateBoolean);
    pfn_xrGetInstanceProcAddr(xr_instance, "xrGetCurrentInteractionProfile", (PFN_xrVoidFunction*)&pfn_xrGetCurrentInteractionProfile);
    pfn_xrGetInstanceProcAddr(xr_instance, "xrPathToString", (PFN_xrVoidFunction*)&pfn_xrPathToString);

#undef XR_LOAD

    SDL_Log("Loaded all XR functions successfully");
    return true;
}

/* ========================================================================
 * Pipeline and Buffer Creation
 * ======================================================================== */

static bool create_pipeline(SDL_GPUTextureFormat color_format)
{
    SDL_GPUShader *vert_shader = load_shader(true, 0, 1);
    SDL_GPUShader *frag_shader = load_shader(false, 0, 0);

    if (!vert_shader || !frag_shader) {
        if (vert_shader) SDL_ReleaseGPUShader(gpu_device, vert_shader);
        if (frag_shader) SDL_ReleaseGPUShader(gpu_device, frag_shader);
        return false;
    }

    SDL_GPUGraphicsPipelineCreateInfo pipeline_info = {
        .vertex_shader = vert_shader,
        .fragment_shader = frag_shader,
        .target_info = {
            .num_color_targets = 1,
            .color_target_descriptions = (SDL_GPUColorTargetDescription[]){{
                .format = color_format
            }},
            .has_depth_stencil_target = true,
            .depth_stencil_format = depth_format
        },
        .depth_stencil_state = {
            .enable_depth_test = true,
            .enable_depth_write = true,
            .compare_op = depth_reversed ? SDL_GPU_COMPAREOP_GREATER_OR_EQUAL : SDL_GPU_COMPAREOP_LESS_OR_EQUAL
        },
        .rasterizer_state = {
            .cull_mode = SDL_GPU_CULLMODE_BACK,
            .front_face = SDL_GPU_FRONTFACE_CLOCKWISE,  /* Cube indices wind clockwise when viewed from outside */
            .fill_mode = SDL_GPU_FILLMODE_FILL
        },
        .vertex_input_state = {
            .num_vertex_buffers = 1,
            .vertex_buffer_descriptions = (SDL_GPUVertexBufferDescription[]){{
                .slot = 0,
                .pitch = sizeof(PositionColorVertex),
                .input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX
            }},
            .num_vertex_attributes = 2,
            .vertex_attributes = (SDL_GPUVertexAttribute[]){{
                .location = 0,
                .buffer_slot = 0,
                .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3,
                .offset = 0
            }, {
                .location = 1,
                .buffer_slot = 0,
                .format = SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM,
                .offset = sizeof(float) * 3
            }}
        },
        .primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST
    };

    pipeline = SDL_CreateGPUGraphicsPipeline(gpu_device, &pipeline_info);

    SDL_ReleaseGPUShader(gpu_device, vert_shader);
    SDL_ReleaseGPUShader(gpu_device, frag_shader);

    if (!pipeline) {
        SDL_Log("Failed to create pipeline: %s", SDL_GetError());
        return false;
    }

    SDL_Log("Created graphics pipeline for format %d", color_format);
    return true;
}

static bool create_cube_buffers(void)
{
    float s = CUBE_HALF_SIZE;

    PositionColorVertex vertices[24] = {
        /* Front face (red) */
        {-s,-s,-s, 255,0,0,255}, {s,-s,-s, 255,0,0,255}, {s,s,-s, 255,0,0,255}, {-s,s,-s, 255,0,0,255},
        /* Back face (green) */
        {s,-s,s, 0,255,0,255}, {-s,-s,s, 0,255,0,255}, {-s,s,s, 0,255,0,255}, {s,s,s, 0,255,0,255},
        /* Left face (blue) */
        {-s,-s,s, 0,0,255,255}, {-s,-s,-s, 0,0,255,255}, {-s,s,-s, 0,0,255,255}, {-s,s,s, 0,0,255,255},
        /* Right face (yellow) */
        {s,-s,-s, 255,255,0,255}, {s,-s,s, 255,255,0,255}, {s,s,s, 255,255,0,255}, {s,s,-s, 255,255,0,255},
        /* Top face (magenta) */
        {-s,s,-s, 255,0,255,255}, {s,s,-s, 255,0,255,255}, {s,s,s, 255,0,255,255}, {-s,s,s, 255,0,255,255},
        /* Bottom face (cyan) */
        {-s,-s,s, 0,255,255,255}, {s,-s,s, 0,255,255,255}, {s,-s,-s, 0,255,255,255}, {-s,-s,-s, 0,255,255,255}
    };

    Uint16 indices[36] = {
        0,1,2, 0,2,3,       /* Front */
        4,5,6, 4,6,7,       /* Back */
        8,9,10, 8,10,11,    /* Left */
        12,13,14, 12,14,15, /* Right */
        16,17,18, 16,18,19, /* Top */
        20,21,22, 20,22,23  /* Bottom */
    };

    SDL_GPUBufferCreateInfo vertex_buf_info = {
        .usage = SDL_GPU_BUFFERUSAGE_VERTEX,
        .size = sizeof(vertices)
    };
    vertex_buffer = SDL_CreateGPUBuffer(gpu_device, &vertex_buf_info);
    CHECK_CREATE(vertex_buffer, "Vertex Buffer");

    SDL_GPUBufferCreateInfo index_buf_info = {
        .usage = SDL_GPU_BUFFERUSAGE_INDEX,
        .size = sizeof(indices)
    };
    index_buffer = SDL_CreateGPUBuffer(gpu_device, &index_buf_info);
    CHECK_CREATE(index_buffer, "Index Buffer");

    /* Create transfer buffer and upload data */
    SDL_GPUTransferBufferCreateInfo transfer_info = {
        .usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD,
        .size = sizeof(vertices) + sizeof(indices)
    };
    SDL_GPUTransferBuffer *transfer = SDL_CreateGPUTransferBuffer(gpu_device, &transfer_info);
    CHECK_CREATE(transfer, "Transfer Buffer");

    void *data = SDL_MapGPUTransferBuffer(gpu_device, transfer, false);
    SDL_memcpy(data, vertices, sizeof(vertices));
    SDL_memcpy((Uint8*)data + sizeof(vertices), indices, sizeof(indices));
    SDL_UnmapGPUTransferBuffer(gpu_device, transfer);

    SDL_GPUCommandBuffer *cmd = SDL_AcquireGPUCommandBuffer(gpu_device);
    SDL_GPUCopyPass *copy_pass = SDL_BeginGPUCopyPass(cmd);

    SDL_GPUTransferBufferLocation src_vertex = { .transfer_buffer = transfer, .offset = 0 };
    SDL_GPUBufferRegion dst_vertex = { .buffer = vertex_buffer, .offset = 0, .size = sizeof(vertices) };
    SDL_UploadToGPUBuffer(copy_pass, &src_vertex, &dst_vertex, false);

    SDL_GPUTransferBufferLocation src_index = { .transfer_buffer = transfer, .offset = sizeof(vertices) };
    SDL_GPUBufferRegion dst_index = { .buffer = index_buffer, .offset = 0, .size = sizeof(indices) };
    SDL_UploadToGPUBuffer(copy_pass, &src_index, &dst_index, false);

    SDL_EndGPUCopyPass(copy_pass);
    SDL_SubmitGPUCommandBuffer(cmd);
    SDL_ReleaseGPUTransferBuffer(gpu_device, transfer);

    SDL_Log("Created cube vertex (%u bytes) and index (%u bytes) buffers", (unsigned int)sizeof(vertices), (unsigned int)sizeof(indices));
    return true;
}

/* ========================================================================
 * XR Session Initialization
 * ======================================================================== */

static bool init_xr_session(void)
{
    XrResult result;

    /* Always record the effective Touch configuration, including the disabled
     * case.  This makes a missing/legacy variable distinguishable from an
     * OpenXR binding failure in the launch log. */
    touch_log_configuration();
    touch_available = 0;
    touch_profile_logged_after_focus = 0;

    /* Create session */
    XrSessionCreateInfo session_info = { XR_TYPE_SESSION_CREATE_INFO };
    session_info.systemId = xr_system_id;
    result = SDL_CreateGPUXRSession(gpu_device, &session_info, &xr_session);
    XR_CHECK(result, "Failed to create XR session");

    /* Create reference space */
    XrReferenceSpaceCreateInfo space_info = { XR_TYPE_REFERENCE_SPACE_CREATE_INFO };
    space_info.referenceSpaceType = XR_REFERENCE_SPACE_TYPE_LOCAL;
    space_info.poseInReferenceSpace.orientation.w = 1.0f; /* Identity quaternion */

    result = pfn_xrCreateReferenceSpace(xr_session, &space_info, &xr_local_space);
    XR_CHECK(result, "Failed to create reference space");

    if (composition_quad_requested()) {
        XrReferenceSpaceCreateInfo view_space_info = { XR_TYPE_REFERENCE_SPACE_CREATE_INFO };
        view_space_info.referenceSpaceType = XR_REFERENCE_SPACE_TYPE_VIEW;
        view_space_info.poseInReferenceSpace.orientation.w = 1.0f;
        result = pfn_xrCreateReferenceSpace(xr_session, &view_space_info, &xr_view_space);
        if (XR_FAILED(result)) {
            SDL_Log("SheepDogVR composition quad: XR_REFERENCE_SPACE_TYPE_VIEW unavailable; using geometric CRT fallback (%d)", result);
            xr_view_space = XR_NULL_HANDLE;
        }
    }

#if !defined(SDW_QUEST_XR) || defined(SDW_QUEST_GAMEPLAY)
    /* Build a small, remappable Touch action set. SDL owns the OpenXR
     * instance, but the game can still use the standard action API through the
     * function pointers above. */
    if (pfn_xrStringToPath && pfn_xrCreateActionSet && pfn_xrCreateAction &&
        pfn_xrSuggestInteractionProfileBindings && pfn_xrAttachSessionActionSets &&
        pfn_xrSyncActions && pfn_xrGetActionStateVector2f && pfn_xrGetActionStateFloat &&
        pfn_xrGetActionStateBoolean) {
        XrPath profiles[3], leftStickPath, rightStickPath;
        XrPath leftTriggerPath, rightTriggerPath, leftGripPath, rightGripPath;
        const char *handPaths[2] = { "/user/hand/left", "/user/hand/right" };
        XrPath hands[2];
        XrActionCreateInfo action_info = { XR_TYPE_ACTION_CREATE_INFO };
        XrActionSuggestedBinding bindings[32];
        uint32_t binding_count = 0;
        XrActionSetCreateInfo set_info = { XR_TYPE_ACTION_SET_CREATE_INFO };
        SDL_memset(&bindings, 0, sizeof(bindings));
        SDL_strlcpy(set_info.actionSetName, "sheepdog", sizeof(set_info.actionSetName));
        SDL_strlcpy(set_info.localizedActionSetName, "SheepDogVR", sizeof(set_info.localizedActionSetName));
        set_info.priority = 0;
        if (XR_SUCCEEDED(touch_log_xr_result("xrCreateActionSet", pfn_xrCreateActionSet(xr_instance, &set_info, &touch_action_set))) &&
            XR_SUCCEEDED(pfn_xrStringToPath(xr_instance, handPaths[0], &hands[0])) &&
            XR_SUCCEEDED(pfn_xrStringToPath(xr_instance, handPaths[1], &hands[1])) &&
            XR_SUCCEEDED(pfn_xrStringToPath(xr_instance, "/interaction_profiles/oculus/touch_controller", &profiles[0])) &&
            XR_SUCCEEDED(pfn_xrStringToPath(xr_instance, "/interaction_profiles/meta/touch_plus_controller", &profiles[1])) &&
            XR_SUCCEEDED(pfn_xrStringToPath(xr_instance, "/interaction_profiles/meta/touch_controller_plus", &profiles[2])) &&
            XR_SUCCEEDED(pfn_xrStringToPath(xr_instance, "/user/hand/left/input/thumbstick", &leftStickPath)) &&
            XR_SUCCEEDED(pfn_xrStringToPath(xr_instance, "/user/hand/right/input/thumbstick", &rightStickPath)) &&
            XR_SUCCEEDED(pfn_xrStringToPath(xr_instance, "/user/hand/left/input/trigger/value", &leftTriggerPath)) &&
            XR_SUCCEEDED(pfn_xrStringToPath(xr_instance, "/user/hand/right/input/trigger/value", &rightTriggerPath)) &&
            XR_SUCCEEDED(pfn_xrStringToPath(xr_instance, "/user/hand/left/input/squeeze/value", &leftGripPath)) &&
            XR_SUCCEEDED(pfn_xrStringToPath(xr_instance, "/user/hand/right/input/squeeze/value", &rightGripPath))) {
            action_info.actionType = XR_ACTION_TYPE_VECTOR2F_INPUT;
            action_info.countSubactionPaths = 2;
            action_info.subactionPaths = hands;
            SDL_strlcpy(action_info.actionName, "left_stick", sizeof(action_info.actionName));
            SDL_strlcpy(action_info.localizedActionName, "Left stick", sizeof(action_info.localizedActionName));
            if (XR_FAILED(touch_log_xr_result("xrCreateAction(left_stick)", pfn_xrCreateAction(touch_action_set, &action_info, &touch_left_stick)))) goto touch_done;
            SDL_strlcpy(action_info.actionName, "right_stick", sizeof(action_info.actionName));
            SDL_strlcpy(action_info.localizedActionName, "Right stick", sizeof(action_info.localizedActionName));
            if (XR_FAILED(touch_log_xr_result("xrCreateAction(right_stick)", pfn_xrCreateAction(touch_action_set, &action_info, &touch_right_stick)))) goto touch_done;
            bindings[binding_count++] = (XrActionSuggestedBinding){ touch_left_stick, leftStickPath };
            bindings[binding_count++] = (XrActionSuggestedBinding){ touch_right_stick, rightStickPath };

            action_info.actionType = XR_ACTION_TYPE_FLOAT_INPUT;
            SDL_strlcpy(action_info.actionName, "left_trigger", sizeof(action_info.actionName));
            SDL_strlcpy(action_info.localizedActionName, "Left trigger", sizeof(action_info.localizedActionName));
            if (XR_FAILED(touch_log_xr_result("xrCreateAction(left_trigger)", pfn_xrCreateAction(touch_action_set, &action_info, &touch_left_trigger)))) goto touch_done;
            SDL_strlcpy(action_info.actionName, "right_trigger", sizeof(action_info.actionName));
            SDL_strlcpy(action_info.localizedActionName, "Right trigger", sizeof(action_info.localizedActionName));
            if (XR_FAILED(touch_log_xr_result("xrCreateAction(right_trigger)", pfn_xrCreateAction(touch_action_set, &action_info, &touch_right_trigger)))) goto touch_done;
            SDL_strlcpy(action_info.actionName, "left_grip", sizeof(action_info.actionName));
            SDL_strlcpy(action_info.localizedActionName, "Left grip", sizeof(action_info.localizedActionName));
            if (XR_FAILED(touch_log_xr_result("xrCreateAction(left_grip)", pfn_xrCreateAction(touch_action_set, &action_info, &touch_left_grip)))) goto touch_done;
            SDL_strlcpy(action_info.actionName, "right_grip", sizeof(action_info.actionName));
            SDL_strlcpy(action_info.localizedActionName, "Right grip", sizeof(action_info.localizedActionName));
            if (XR_FAILED(touch_log_xr_result("xrCreateAction(right_grip)", pfn_xrCreateAction(touch_action_set, &action_info, &touch_right_grip)))) goto touch_done;
            bindings[binding_count++] = (XrActionSuggestedBinding){ touch_left_trigger, leftTriggerPath };
            bindings[binding_count++] = (XrActionSuggestedBinding){ touch_right_trigger, rightTriggerPath };
            bindings[binding_count++] = (XrActionSuggestedBinding){ touch_left_grip, leftGripPath };
            bindings[binding_count++] = (XrActionSuggestedBinding){ touch_right_grip, rightGripPath };

            const char *actionNames[12] = { "triangle", "circle", "cross", "square", "l1", "r1",
                                            "l2", "r2", "select", "start", "l3", "r3" };
            const char *localizedNames[12] = { "Y", "B", "A", "X", "Left shoulder", "Right shoulder",
                                               "Left trigger button", "Right trigger button", "Select menu", "Start menu", "Left stick click", "Right stick click" };
            const char *paths[12][2] = {
                { "/user/hand/left/input/y/click", NULL },
                { "/user/hand/right/input/b/click", NULL },
                { "/user/hand/right/input/a/click", NULL },
                { "/user/hand/left/input/x/click", NULL },
                { NULL, NULL },
                { NULL, NULL },
                { NULL, NULL },
                { NULL, NULL },
                { "/user/hand/left/input/menu/click", NULL },
                { NULL, NULL },
                { "/user/hand/left/input/thumbstick/click", NULL },
                { "/user/hand/right/input/thumbstick/click", NULL }
            };
            action_info.actionType = XR_ACTION_TYPE_BOOLEAN_INPUT;
            action_info.countSubactionPaths = 2;
            for (int i = 0; i < 12; i++) {
                SDL_strlcpy(action_info.actionName, actionNames[i], sizeof(action_info.actionName));
                SDL_strlcpy(action_info.localizedActionName, localizedNames[i], sizeof(action_info.localizedActionName));
                if (XR_FAILED(touch_log_xr_result(actionNames[i], pfn_xrCreateAction(touch_action_set, &action_info, &touch_buttons[i])))) goto touch_done;
                for (int hand = 0; hand < 2; hand++) {
                    if (!paths[i][hand]) continue;
                    XrPath path;
                    if (XR_SUCCEEDED(pfn_xrStringToPath(xr_instance, paths[i][hand], &path)))
                        bindings[binding_count++] = (XrActionSuggestedBinding){ touch_buttons[i], path };
                }
            }
            {
                int suggested_profile_count = 0;
                const char *profileNames[3] = {
                    "oculus/touch_controller",
                    "meta/touch_plus_controller",
                    "meta/touch_controller_plus"
                };
                for (int profile_index = 0; profile_index < 3; profile_index++) {
#ifdef SDW_QUEST_GAMEPLAY
                    if (profile_index == 1) continue; // Legacy pre-release alias.
#endif
                    XrInteractionProfileSuggestedBinding suggested = { XR_TYPE_INTERACTION_PROFILE_SUGGESTED_BINDING };
                    suggested.interactionProfile = profiles[profile_index];
                    suggested.suggestedBindings = bindings;
                    suggested.countSuggestedBindings = binding_count;
                    char operation[128];
                    SDL_snprintf(operation, sizeof(operation), "xrSuggestInteractionProfileBindings[%s]", profileNames[profile_index]);
                    if (XR_SUCCEEDED(touch_log_xr_result(operation, pfn_xrSuggestInteractionProfileBindings(xr_instance, &suggested))))
                        suggested_profile_count++;
                }
                if (suggested_profile_count != 0) {
                    XrSessionActionSetsAttachInfo attach = { XR_TYPE_SESSION_ACTION_SETS_ATTACH_INFO };
                    attach.countActionSets = 1;
                    attach.actionSets = &touch_action_set;
                    if (XR_SUCCEEDED(touch_log_xr_result("xrAttachSessionActionSets", pfn_xrAttachSessionActionSets(xr_session, &attach)))) {
                        touch_subaction_left = hands[0];
                        touch_subaction_right = hands[1];
                        touch_available = 1;
                        SDL_Log("SheepDogVR: Oculus Touch actions attached");
                    }
                }
            }
        }
    }
touch_done:

    if (!pfn_xrStringToPath || !pfn_xrCreateActionSet || !pfn_xrCreateAction ||
        !pfn_xrSuggestInteractionProfileBindings || !pfn_xrAttachSessionActionSets ||
        !pfn_xrSyncActions || !pfn_xrGetActionStateVector2f ||
        !pfn_xrGetActionStateFloat || !pfn_xrGetActionStateBoolean) {
        SDL_Log("SheepDogVR Touch OpenXR: required input entry points unavailable; active=0");
    }
    if (!touch_available) {
        SDL_Log("SheepDogVR Touch OpenXR: action set inactive; active=0");
#ifdef SDW_QUEST_GAMEPLAY
        return false;
#endif
    }
#endif

    return true;
}

static bool create_swapchains(void)
{
    XrResult result;
    float resolution_scale = 0.75f;
    const char *scale_env = SDL_getenv("SDW_VR_SCALE");
    if (Options_VrMenuEnabled()) {
        resolution_scale = Options_VrActiveResolution() / 100.0f;
    } else if (scale_env && scale_env[0] != '\0') {
        float parsed = (float)SDL_atof(scale_env);
        if (parsed >= 0.5f && parsed <= 1.0f)
            resolution_scale = parsed;
    }
    SDL_Log("VR resolution scale: %.0f%%", resolution_scale * 100.0f);

    /* Get view configuration */
    result = pfn_xrEnumerateViewConfigurationViews(
        xr_instance, xr_system_id,
        XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO,
        0, &view_count, NULL);
    XR_CHECK(result, "Failed to enumerate view config views (count)");

    SDL_Log("View count: %" SDL_PRIu32, view_count);

    XrViewConfigurationView *view_configs = SDL_calloc(view_count, sizeof(XrViewConfigurationView));
    for (Uint32 i = 0; i < view_count; i++) {
        view_configs[i].type = XR_TYPE_VIEW_CONFIGURATION_VIEW;
    }

    result = pfn_xrEnumerateViewConfigurationViews(
        xr_instance, xr_system_id,
        XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO,
        view_count, &view_count, view_configs);
    if (XR_FAILED(result)) {
        SDL_free(view_configs);
        SDL_Log("Failed to enumerate view config views");
        return false;
    }

    /* Allocate swapchains and views */
    vr_swapchains = SDL_calloc(view_count, sizeof(VRSwapchain));
    xr_views = SDL_calloc(view_count, sizeof(XrView));

    /* Query available swapchain formats
     * Per PR #14837: format arrays are terminated with SDL_GPU_TEXTUREFORMAT_INVALID */
    int num_formats = 0;
    SDL_GPUTextureFormat *formats = SDL_GetGPUXRSwapchainFormats(gpu_device, xr_session, &num_formats);
    if (!formats || num_formats == 0) {
        SDL_Log("Failed to get XR swapchain formats");
        SDL_free(view_configs);
        return false;
    }
    
    /* The engine pipeline targets linear RGBA8. Prefer that format so the
     * existing SDL GPU pipeline can be reused for the game eyes. */
    SDL_GPUTextureFormat swapchain_format = formats[0];

    for (int i = 0; i < num_formats; i++) {
        // Prefer an 8-bit sRGB format, if available, using the order the runtime wants first.
        if (formats[i] == SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM) {
            swapchain_format = formats[i];
            break;
        }
    }

#ifdef SDW_QUEST_XR
    if (swapchain_format != SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM || view_count != 2) {
        SDL_Log("Quest unsupported stereo target");
        SDL_free(formats);
        SDL_free(view_configs);
        return false;
    }
#endif
    SDL_Log("Using swapchain format: %d (of %d available)", swapchain_format, num_formats);
    
    /* Log all available formats for debugging */
    for (int f = 0; f < num_formats && formats[f] != SDL_GPU_TEXTUREFORMAT_INVALID; f++) {
        SDL_Log("  Available format [%d]: %d", f, formats[f]);
    }
    SDL_free(formats);

    if (!SDL_GPUTextureSupportsFormat(gpu_device, depth_format, SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET)) {
        // This format is *guarenteed* to be supported.
        depth_format = SDL_GPU_TEXTUREFORMAT_D16_UNORM;
    }

    for (Uint32 i = 0; i < view_count; i++) {
        xr_views[i].type = XR_TYPE_VIEW;
        xr_views[i].pose.orientation.w = 1.0f;

        SDL_Log("Eye %" SDL_PRIu32 ": recommended %ux%u", i,
                (unsigned int)view_configs[i].recommendedImageRectWidth,
                (unsigned int)view_configs[i].recommendedImageRectHeight);

        /* Create swapchain using OpenXR's XrSwapchainCreateInfo */
        XrSwapchainCreateInfo swapchain_info = { XR_TYPE_SWAPCHAIN_CREATE_INFO };
        swapchain_info.usageFlags = XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT | XR_SWAPCHAIN_USAGE_SAMPLED_BIT;
#ifdef SDW_QUEST_XR
        if (SDL_getenv("SDW_CAPTURE_EYES"))
            swapchain_info.usageFlags |= XR_SWAPCHAIN_USAGE_TRANSFER_SRC_BIT;
#endif
        swapchain_info.format = 0; /* Ignored - SDL uses the format parameter */
        swapchain_info.sampleCount = 1;
        swapchain_info.width = (Uint32)(view_configs[i].recommendedImageRectWidth * resolution_scale);
        swapchain_info.height = (Uint32)(view_configs[i].recommendedImageRectHeight * resolution_scale);
        if (swapchain_info.width < 1) swapchain_info.width = 1;
        if (swapchain_info.height < 1) swapchain_info.height = 1;
        swapchain_info.faceCount = 1;
        swapchain_info.arraySize = 1;
        swapchain_info.mipCount = 1;

        result = SDL_CreateGPUXRSwapchain(
            gpu_device,
            xr_session,
            &swapchain_info,
            swapchain_format,
            &vr_swapchains[i].swapchain,
            &vr_swapchains[i].images);

        vr_swapchains[i].format = swapchain_format;

        if (XR_FAILED(result)) {
            SDL_Log("Failed to create swapchain %" SDL_PRIu32, i);
            SDL_free(view_configs);
            return false;
        }

        /* Get image count by enumerating swapchain images */
        result = pfn_xrEnumerateSwapchainImages(vr_swapchains[i].swapchain, 0, &vr_swapchains[i].image_count, NULL);
        if (XR_FAILED(result)) {
            vr_swapchains[i].image_count = 3; /* Assume 3 if we can't query */
        }

        vr_swapchains[i].size.width = (int32_t)swapchain_info.width;
        vr_swapchains[i].size.height = (int32_t)swapchain_info.height;

        /* Create local depth texture for this eye
         * Per PR #14837: Depth buffers are "really recommended" for XR apps.
         * Using a local depth texture (not XR-managed) is the simplest approach
         * for proper z-ordering without requiring XR_KHR_composition_layer_depth. */
        SDL_GPUTextureCreateInfo depth_info = {
            .type = SDL_GPU_TEXTURETYPE_2D,
            .format = depth_format,
            .width = swapchain_info.width,
            .height = swapchain_info.height,
            .layer_count_or_depth = 1,
            .num_levels = 1,
            .sample_count = SDL_GPU_SAMPLECOUNT_1,
            .usage = SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET,
            .props = 0
        };
        vr_swapchains[i].depth_texture = SDL_CreateGPUTexture(gpu_device, &depth_info);
        if (!vr_swapchains[i].depth_texture) {
            SDL_Log("Failed to create depth texture for eye %" SDL_PRIu32 ": %s", i, SDL_GetError());
            SDL_free(view_configs);
            return false;
        }

#ifdef SDW_QUEST_GAMEPLAY
        SDL_Log("Q007 eye=%u RGBA8=%ux%u depth=%ux%u D%d samples=%u", (unsigned)i,
                swapchain_info.width, swapchain_info.height, depth_info.width, depth_info.height,
                depth_format == SDL_GPU_TEXTUREFORMAT_D16_UNORM ? 16 :
                depth_format == SDL_GPU_TEXTUREFORMAT_D32_FLOAT ? 32 : 24, swapchain_info.sampleCount);
#endif
        SDL_Log("Created swapchain %" SDL_PRIu32 ": %" SDL_PRIs32 "x%" SDL_PRIs32 ", %" SDL_PRIu32 " images, with depth buffer",
                i, vr_swapchains[i].size.width, vr_swapchains[i].size.height,
                vr_swapchains[i].image_count);
    }

    SDL_free(view_configs);

    if (composition_quad_requested() && xr_view_space) {
        XrSwapchainCreateInfo quad_info = { XR_TYPE_SWAPCHAIN_CREATE_INFO };
        quad_info.usageFlags = XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT | XR_SWAPCHAIN_USAGE_SAMPLED_BIT;
        quad_info.format = 0;
        quad_info.sampleCount = 1;
        quad_info.width = 1024;
        quad_info.height = 768;
        quad_info.faceCount = 1;
        quad_info.arraySize = 1;
        quad_info.mipCount = 1;
        result = SDL_CreateGPUXRSwapchain(gpu_device, xr_session, &quad_info,
                                          swapchain_format, &vr_composition_quad.swapchain,
                                          &vr_composition_quad.images);
        if (XR_SUCCEEDED(result)) {
            result = pfn_xrEnumerateSwapchainImages(vr_composition_quad.swapchain, 0,
                                                    &vr_composition_quad.image_count, NULL);
        }
        if (XR_SUCCEEDED(result)) {
            vr_composition_quad.format = swapchain_format;
            vr_composition_quad.size.width = (int32_t)quad_info.width;
            vr_composition_quad.size.height = (int32_t)quad_info.height;
            vr_composition_quad_ready = true;
            SDL_Log("SheepDogVR composition quad: dedicated swapchain %ux%u, VIEW space, pose=(0,0,-1.8), size=(1.4375,1.078125)",
                    (unsigned)quad_info.width, (unsigned)quad_info.height);
        } else {
            SDL_Log("SheepDogVR composition quad: dedicated swapchain creation failed; using geometric CRT fallback (%d)", result);
            destroy_composition_quad();
        }
    }

    /* Create the pipeline using the swapchain format */
    if (view_count > 0 && pipeline == NULL) {
        if (!create_pipeline(vr_swapchains[0].format)) {
            return false;
        }
        if (!create_cube_buffers()) {
            return false;
        }
    }

    return true;
}

/* ========================================================================
 * XR Event Handling
 * ======================================================================== */

static void handle_xr_events(void)
{
    XrEventDataBuffer event_buffer = { XR_TYPE_EVENT_DATA_BUFFER };

    while (pfn_xrPollEvent(xr_instance, &event_buffer) == XR_SUCCESS) {
        switch (event_buffer.type) {
            case XR_TYPE_EVENT_DATA_REFERENCE_SPACE_CHANGE_PENDING: {
                const XrEventDataReferenceSpaceChangePending *change =
                    (const XrEventDataReferenceSpaceChangePending *)&event_buffer;
                if (change->session == xr_session && change->referenceSpaceType == XR_REFERENCE_SPACE_TYPE_LOCAL)
                    tv_anchor.localChange = change->changeTime;
                break;
            }
            case XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED: {
                XrEventDataSessionStateChanged *state_event =
                    (XrEventDataSessionStateChanged*)&event_buffer;

                SDL_Log("Session state changed: %d", state_event->state);

                switch (state_event->state) {
                    case XR_SESSION_STATE_READY: {
                        XrSessionBeginInfo begin_info = { XR_TYPE_SESSION_BEGIN_INFO };
                        begin_info.primaryViewConfigurationType = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;

                        XrResult result = pfn_xrBeginSession(xr_session, &begin_info);
                        if (XR_SUCCEEDED(result)) {
                            SDL_Log("XR Session begun!");
                            SDL_zero(tv_anchor);
                            xr_session_running = true;
                            xr_session_focused = false;
                            touch_profile_logged_after_focus = 0;

                            /* Create swapchains now that session is ready */
                            if (!vr_swapchains && !create_swapchains()) {
                                SDL_Log("Failed to create swapchains");
                                xr_should_quit = true;
                            }
                        }
                        break;
                    }
                    case XR_SESSION_STATE_FOCUSED:
                        xr_session_focused = true;
#if !defined(SDW_QUEST_XR) || defined(SDW_QUEST_GAMEPLAY)
                        touch_log_current_profiles();
#endif
                        break;
                    case XR_SESSION_STATE_VISIBLE:
                    case XR_SESSION_STATE_SYNCHRONIZED:
                    case XR_SESSION_STATE_IDLE:
                        xr_session_focused = false;
                        touch_profile_logged_after_focus = 0;
                        break;
                    case XR_SESSION_STATE_STOPPING:
                        pfn_xrEndSession(xr_session);
                        xr_session_running = false;
                        xr_session_focused = false;
                        touch_profile_logged_after_focus = 0;
                        break;
                    case XR_SESSION_STATE_EXITING:
                    case XR_SESSION_STATE_LOSS_PENDING:
                        xr_should_quit = true;
                        break;
                    default:
                        break;
                }
                break;
            }
            case XR_TYPE_EVENT_DATA_INSTANCE_LOSS_PENDING:
                xr_should_quit = true;
                break;
            default:
                break;
        }

        event_buffer.type = XR_TYPE_EVENT_DATA_BUFFER;
    }
}

/* ========================================================================
 * Rendering
 * ======================================================================== */

static void render_frame(void)
{
    if (!xr_session_running) return;

    XrFrameState frame_state = { XR_TYPE_FRAME_STATE };
    XrFrameWaitInfo wait_info = { XR_TYPE_FRAME_WAIT_INFO };

    XrResult result = pfn_xrWaitFrame(xr_session, &wait_info, &frame_state);
    if (XR_FAILED(result)) return;

    XrFrameBeginInfo begin_info = { XR_TYPE_FRAME_BEGIN_INFO };
    result = pfn_xrBeginFrame(xr_session, &begin_info);
    if (XR_FAILED(result)) return;

    XrCompositionLayerProjectionView *proj_views = NULL;
    XrCompositionLayerProjection layer = { XR_TYPE_COMPOSITION_LAYER_PROJECTION };
    Uint32 layer_count = 0;
    const XrCompositionLayerBaseHeader *layers[1] = {0};

    if (frame_state.shouldRender && view_count > 0 && vr_swapchains != NULL) {
        /* Update animation time */
        Uint64 now = SDL_GetTicks();
        if (last_ticks == 0) last_ticks = now;
        float delta = (float)(now - last_ticks) / 1000.0f;
        last_ticks = now;
        anim_time += delta;

        /* Locate views */
        XrViewState view_state = { XR_TYPE_VIEW_STATE };
        XrViewLocateInfo locate_info = { XR_TYPE_VIEW_LOCATE_INFO };
        locate_info.viewConfigurationType = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
        locate_info.displayTime = frame_state.predictedDisplayTime;
        locate_info.space = xr_local_space;

        Uint32 view_count_output;
        result = pfn_xrLocateViews(xr_session, &locate_info, &view_state, view_count, &view_count_output, xr_views);
        if (XR_FAILED(result)) {
            SDL_Log("xrLocateViews failed");
            goto endFrame;
        }

        proj_views = SDL_calloc(view_count, sizeof(XrCompositionLayerProjectionView));

        SDL_GPUCommandBuffer *cmd_buf = SDL_AcquireGPUCommandBuffer(gpu_device);

        /* Multi-pass stereo: render each eye separately */
        for (Uint32 i = 0; i < view_count; i++) {
            VRSwapchain *swapchain = &vr_swapchains[i];

            /* Acquire swapchain image */
            Uint32 image_index;
            XrSwapchainImageAcquireInfo acquire_info = { XR_TYPE_SWAPCHAIN_IMAGE_ACQUIRE_INFO };
            result = pfn_xrAcquireSwapchainImage(swapchain->swapchain, &acquire_info, &image_index);
            if (XR_FAILED(result)) continue;

            XrSwapchainImageWaitInfo wait_image_info = { XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO };
            wait_image_info.timeout = XR_INFINITE_DURATION;
            result = pfn_xrWaitSwapchainImage(swapchain->swapchain, &wait_image_info);
            if (XR_FAILED(result)) {
                XrSwapchainImageReleaseInfo release_info = { XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO };
                pfn_xrReleaseSwapchainImage(swapchain->swapchain, &release_info);
                continue;
            }

            /* Render the scene to this eye */
            SDL_GPUTexture *target_texture = swapchain->images[image_index];

            /* Build view and projection matrices from XR pose/fov */
            Mat4 view_matrix = Mat4_FromXrPose(xr_views[i].pose);
            Mat4 proj_matrix = Mat4_Projection(xr_views[i].fov, 0.05f, 100.0f);

            SDL_GPUColorTargetInfo color_target = {0};
            color_target.texture = target_texture;
            color_target.load_op = SDL_GPU_LOADOP_CLEAR;
            color_target.store_op = SDL_GPU_STOREOP_STORE;
            /* Dark blue background */
            color_target.clear_color.r = 0.05f;
            color_target.clear_color.g = 0.05f;
            color_target.clear_color.b = 0.15f;
            color_target.clear_color.a = 1.0f;

            /* Set up depth target for proper z-ordering */
            SDL_GPUDepthStencilTargetInfo depth_target = {0};
            depth_target.texture = swapchain->depth_texture;
            depth_target.clear_depth = depth_reversed ? 0.0f : 1.0f;  /* Far plane */
            depth_target.load_op = SDL_GPU_LOADOP_CLEAR;
            depth_target.store_op = SDL_GPU_STOREOP_DONT_CARE;  /* We don't need to preserve depth */
            depth_target.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE;
            depth_target.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
            depth_target.cycle = true;  /* Allow GPU to cycle the texture for efficiency */

            SDL_GPURenderPass *render_pass = SDL_BeginGPURenderPass(cmd_buf, &color_target, 1, &depth_target);

            if (pipeline && vertex_buffer && index_buffer) {
                SDL_BindGPUGraphicsPipeline(render_pass, pipeline);

                SDL_GPUViewport viewport = {0, 0, (float)swapchain->size.width, (float)swapchain->size.height, 0, 1};
                SDL_SetGPUViewport(render_pass, &viewport);

                SDL_Rect scissor = {0, 0, swapchain->size.width, swapchain->size.height};
                SDL_SetGPUScissor(render_pass, &scissor);

                SDL_GPUBufferBinding vertex_binding = {vertex_buffer, 0};
                SDL_BindGPUVertexBuffers(render_pass, 0, &vertex_binding, 1);

                SDL_GPUBufferBinding index_binding = {index_buffer, 0};
                SDL_BindGPUIndexBuffer(render_pass, &index_binding, SDL_GPU_INDEXELEMENTSIZE_16BIT);

                /* Draw each cube */
                for (int cube_idx = 0; cube_idx < NUM_CUBES; cube_idx++) {
                    float rot = anim_time * cube_speeds[cube_idx];
                    Vec3 pos = cube_positions[cube_idx];

                    /* Build model matrix: scale -> rotateY -> rotateX -> translate */
                    Mat4 scale = Mat4_Scale(cube_scales[cube_idx]);
                    Mat4 rotY = Mat4_RotationY(rot);
                    Mat4 rotX = Mat4_RotationX(rot * 0.7f);
                    Mat4 trans = Mat4_Translation(pos.x, pos.y, pos.z);

                    Mat4 model = Mat4_Multiply(Mat4_Multiply(Mat4_Multiply(scale, rotY), rotX), trans);
                    Mat4 mv = Mat4_Multiply(model, view_matrix);
                    Mat4 mvp = Mat4_Multiply(mv, proj_matrix);

                    SDL_PushGPUVertexUniformData(cmd_buf, 0, &mvp, sizeof(mvp));
                    SDL_DrawGPUIndexedPrimitives(render_pass, 36, 1, 0, 0, 0);
                }
            }

            SDL_EndGPURenderPass(render_pass);

            /* Release swapchain image */
            XrSwapchainImageReleaseInfo release_info = { XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO };
            pfn_xrReleaseSwapchainImage(swapchain->swapchain, &release_info);

            /* Set up projection view */
            proj_views[i].type = XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW;
            proj_views[i].pose = xr_views[i].pose;
            proj_views[i].fov = xr_views[i].fov;
            proj_views[i].subImage.swapchain = swapchain->swapchain;
            proj_views[i].subImage.imageRect.offset.x = 0;
            proj_views[i].subImage.imageRect.offset.y = 0;
            proj_views[i].subImage.imageRect.extent = swapchain->size;
            proj_views[i].subImage.imageArrayIndex = 0;
        }

        SDL_SubmitGPUCommandBuffer(cmd_buf);

        layer.space = xr_local_space;
        layer.viewCount = view_count;
        layer.views = proj_views;
        layers[0] = (XrCompositionLayerBaseHeader*)&layer;
        layer_count = 1;
    }

endFrame:;
    XrFrameEndInfo end_info = { XR_TYPE_FRAME_END_INFO };
    end_info.displayTime = frame_state.predictedDisplayTime;
    end_info.environmentBlendMode = XR_ENVIRONMENT_BLEND_MODE_OPAQUE;
    end_info.layerCount = layer_count;
    end_info.layers = layers;

    pfn_xrEndFrame(xr_session, &end_info);

    if (proj_views) SDL_free(proj_views);
}

/* Engine bridge: the game renderer owns the command buffers, while this module
 * owns the OpenXR frame and swapchain lifecycle. */
static XrTime game_display_time;

int VR_PrepareGPUProperties(unsigned long long properties)
{
    SDL_PropertiesID props = (SDL_PropertiesID)properties;
    const char *debug = SDL_getenv("SDW_D3D12_DEBUG");
    const char *vrDebug = SDL_getenv("SDW_VR_D3D12_DEBUG");
    if (!props)
        return 0;
    SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_SHADERS_SPIRV_BOOLEAN, true);
    SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_SHADERS_DXIL_BOOLEAN, true);
    SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_DEBUGMODE_BOOLEAN,
                           (debug && debug[0] == '1') || (vrDebug && vrDebug[0] == '1'));
#ifdef SDW_QUEST_GAMEPLAY
    static const char *extensions[] = { XR_META_TOUCH_CONTROLLER_PLUS_EXTENSION_NAME };
    SDL_SetNumberProperty(props, SDL_PROP_GPU_DEVICE_CREATE_XR_EXTENSION_COUNT_NUMBER, 1);
    SDL_SetPointerProperty(props, SDL_PROP_GPU_DEVICE_CREATE_XR_EXTENSION_NAMES_POINTER, extensions);
#endif
    SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_XR_ENABLE_BOOLEAN, true);
    SDL_SetPointerProperty(props, SDL_PROP_GPU_DEVICE_CREATE_XR_INSTANCE_POINTER, &xr_instance);
    SDL_SetPointerProperty(props, SDL_PROP_GPU_DEVICE_CREATE_XR_SYSTEM_ID_POINTER, &xr_system_id);
    SDL_SetStringProperty(props, SDL_PROP_GPU_DEVICE_CREATE_XR_APPLICATION_NAME_STRING, "SheepDogVR");
    SDL_SetNumberProperty(props, SDL_PROP_GPU_DEVICE_CREATE_XR_APPLICATION_VERSION_NUMBER, 1);
    return 1;
}

int VR_GameInit(void *device)
{
    gpu_device = (SDL_GPUDevice *)device;
    if (!gpu_device)
        return 0;
    depth_reversed = 0;
    {
        const char *requestedDepth = SDL_getenv("SDW_VR_DEPTH_FORMAT");
        if (requestedDepth && SDL_strcasecmp(requestedDepth, "D16") == 0) {
            depth_format = SDL_GPU_TEXTUREFORMAT_D16_UNORM;
            SDL_Log("SheepDogVR VR: depth format override D16_UNORM enabled");
        } else if (requestedDepth &&
                   (SDL_strcasecmp(requestedDepth, "D32") == 0 ||
                    SDL_strcasecmp(requestedDepth, "D32_REVERSED") == 0)) {
            if (SDL_GPUTextureSupportsFormat(gpu_device, SDL_GPU_TEXTUREFORMAT_D32_FLOAT,
                                              SDL_GPU_TEXTURETYPE_2D,
                                              SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET)) {
                depth_format = SDL_GPU_TEXTUREFORMAT_D32_FLOAT;
                depth_reversed = SDL_strcasecmp(requestedDepth, "D32_REVERSED") == 0;
                SDL_Log("SheepDogVR VR: depth format override D32_FLOAT%s enabled",
                        depth_reversed ? " reversed-Z" : "");
            } else {
                SDL_Log("SheepDogVR VR: depth format override D32_FLOAT unsupported; using default selection");
            }
        }
        if (!SDL_GPUTextureSupportsFormat(gpu_device, depth_format, SDL_GPU_TEXTURETYPE_2D,
                                          SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET)) {
            depth_format = SDL_GPU_TEXTUREFORMAT_D16_UNORM;
            depth_reversed = 0;
            SDL_Log("SheepDogVR VR: depth format fallback D16_UNORM");
        }
    }
    game_view_count = 0;
    game_frame_active = 0;
    game_frame_counter = 0;
    game_submit_counter = 0;
    SDL_zero(tv_anchor);
    xr_reference_valid = false;
    xr_recenter_requested = false;
    {
        const char *scale = SDL_getenv("SDW_VR_WORLD_UNITS_PER_METER");
        if (scale && scale[0] != '\0') {
            float parsed = (float)SDL_atof(scale);
            if (parsed >= 1.0f && parsed <= 4096.0f)
                xr_world_units_per_meter = parsed;
        }
    }
    SDL_Log("SheepD3D VR: world units per meter %.3f (override with SDW_VR_WORLD_UNITS_PER_METER)",
            xr_world_units_per_meter);
    xr_should_quit = false;
    if (!gpu_device || !load_xr_functions() || !init_xr_session())
        return 0;
    {
        XrInstanceProperties properties = { XR_TYPE_INSTANCE_PROPERTIES };
        if (XR_SUCCEEDED(pfn_xrGetInstanceProperties(xr_instance, &properties)))
            SDL_Log("SheepDogVR OpenXR runtime: %s version %u.%u.%u",
                    properties.runtimeName,
                    XR_VERSION_MAJOR(properties.runtimeVersion),
                    XR_VERSION_MINOR(properties.runtimeVersion),
                    XR_VERSION_PATCH(properties.runtimeVersion));
        else
            SDL_Log("SheepDogVR OpenXR runtime: unavailable from xrGetInstanceProperties");
    }
    return 1;
}

void VR_GamePollEvents(void)
{
    /* Platform_PollEvents owns SDL's event queue in the game loop. Polling it
     * here first used to consume keyboard/window events before the engine saw
     * them, which made the VR build appear to have no controls. */
    handle_xr_events();
#ifdef SDW_QUEST_XR
    if (xr_should_quit) {
        SDL_Event quit = {0};
        quit.type = SDL_EVENT_QUIT;
        SDL_PushEvent(&quit);
    }
    if (!xr_session_running) SDL_Delay(10);
#endif
#if !defined(SDW_QUEST_XR) || defined(SDW_QUEST_GAMEPLAY)
    sync_touch_actions();
#endif
}

#ifdef SDW_QUEST_GAMEPLAY
int VR_TouchAttached(void) { return touch_available; }
#endif

int VR_GameIsActive(void)
{
    return xr_session_running ? 1 : 0;
}

int VR_GetDepthFormat(void)
{
    return (int)depth_format;
}

int VR_IsDepthReversed(void)
{
    return depth_reversed;
}

static void touch_clear_state(void)
{
    SDL_memset(touch_axes, 0, sizeof(touch_axes));
    SDL_memset(touch_button_state, 0, sizeof(touch_button_state));
    touch_left_trigger_value = touch_right_trigger_value = 0.0f;
    touch_left_grip_value = touch_right_grip_value = 0.0f;
    touch_left_stick_active = 0;
    touch_right_stick_active = 0;
    touch_left_trigger_held = 0;
    touch_previous_left_trigger_held = 0;
    touch_gadget_release_pulse = 0;
}

static void touch_trace_state(void)
{
    Uint64 now;
    char profileName[128] = "unknown";
    if (!touch_trace_requested())
        return;
    now = SDL_GetTicks();
    if (touch_trace_ticks != 0 && now - touch_trace_ticks < 1000)
        return;
    touch_trace_ticks = now;
    if (pfn_xrGetCurrentInteractionProfile && pfn_xrPathToString && xr_session &&
        touch_subaction_left != XR_NULL_PATH) {
        XrInteractionProfileState profile = { XR_TYPE_INTERACTION_PROFILE_STATE };
        if (XR_SUCCEEDED(pfn_xrGetCurrentInteractionProfile(xr_session, touch_subaction_left, &profile)) &&
            profile.interactionProfile != XR_NULL_PATH) {
            uint32_t length = 0;
            if (XR_SUCCEEDED(pfn_xrPathToString(xr_instance, profile.interactionProfile,
                                                (uint32_t)sizeof(profileName), &length, profileName)))
                profileName[sizeof(profileName) - 1] = 0;
        }
    }
    SDL_Log("SheepDogVR Touch: profile=%s focused=%d actionSetActive=%d leftActive=%d rightActive=%d left=(%d,%d) right=(%d,%d)",
            profileName, xr_session_focused ? 1 : 0, touch_available,
            touch_left_stick_active, touch_right_stick_active,
            touch_axes[0], touch_axes[1], touch_axes[3], touch_axes[4]);
}

static void sync_touch_actions(void)
{
    XrActiveActionSet active = { XR_NULL_HANDLE, XR_NULL_PATH };
    XrActionsSyncInfo sync = { XR_TYPE_ACTIONS_SYNC_INFO };
    XrResult result;
    if (!touch_available || !xr_session_running) {
        touch_clear_state();
        touch_trace_state();
        return;
    }
    touch_gadget_release_pulse = 0;
    if (!xr_session_focused) {
        touch_clear_state();
        touch_trace_state();
        return;
    }
    active.actionSet = touch_action_set;
    sync.countActiveActionSets = 1;
    sync.activeActionSets = &active;
    result = pfn_xrSyncActions(xr_session, &sync);
    if (result == XR_SESSION_NOT_FOCUSED || XR_FAILED(result)) {
        touch_clear_state();
        touch_trace_state();
        return;
    }
    SDL_memset(touch_axes, 0, sizeof(touch_axes));
    SDL_memset(touch_button_state, 0, sizeof(touch_button_state));
    XrActionStateGetInfo get_info = { XR_TYPE_ACTION_STATE_GET_INFO };
    XrActionStateVector2f vector = { XR_TYPE_ACTION_STATE_VECTOR2F };
    get_info.action = touch_left_stick;
    get_info.subactionPath = touch_subaction_left;
    touch_left_stick_active = 0;
    if (XR_SUCCEEDED(pfn_xrGetActionStateVector2f(xr_session, &get_info, &vector))) {
        touch_left_stick_active = vector.isActive ? 1 : 0;
    }
    if (touch_left_stick_active) {
        touch_axes[0] = (int)(vector.currentState.x * 65535.0f);
        touch_axes[1] = (int)(-vector.currentState.y * 65535.0f);
    }
    get_info.action = touch_right_stick;
    get_info.subactionPath = touch_subaction_right;
    vector = (XrActionStateVector2f){ XR_TYPE_ACTION_STATE_VECTOR2F };
    touch_right_stick_active = 0;
    if (XR_SUCCEEDED(pfn_xrGetActionStateVector2f(xr_session, &get_info, &vector))) {
        touch_right_stick_active = vector.isActive ? 1 : 0;
    }
    if (touch_right_stick_active) {
        touch_axes[3] = (int)(vector.currentState.x * 65535.0f);
        touch_axes[4] = (int)(-vector.currentState.y * 65535.0f);
    }
    {
        XrActionStateFloat state = { XR_TYPE_ACTION_STATE_FLOAT };
        get_info.action = touch_left_trigger;
        get_info.subactionPath = touch_subaction_left;
        if (XR_SUCCEEDED(pfn_xrGetActionStateFloat(xr_session, &get_info, &state)) && state.isActive)
            touch_left_trigger_value = state.currentState;
        state = (XrActionStateFloat){ XR_TYPE_ACTION_STATE_FLOAT };
        get_info.action = touch_right_trigger;
        get_info.subactionPath = touch_subaction_right;
        if (XR_SUCCEEDED(pfn_xrGetActionStateFloat(xr_session, &get_info, &state)) && state.isActive)
            touch_right_trigger_value = state.currentState;
        state = (XrActionStateFloat){ XR_TYPE_ACTION_STATE_FLOAT };
        get_info.action = touch_left_grip;
        get_info.subactionPath = touch_subaction_left;
        if (XR_SUCCEEDED(pfn_xrGetActionStateFloat(xr_session, &get_info, &state)) && state.isActive)
            touch_left_grip_value = state.currentState;
        state = (XrActionStateFloat){ XR_TYPE_ACTION_STATE_FLOAT };
        get_info.action = touch_right_grip;
        get_info.subactionPath = touch_subaction_right;
        if (XR_SUCCEEDED(pfn_xrGetActionStateFloat(xr_session, &get_info, &state)) && state.isActive)
            touch_right_grip_value = state.currentState;
    }
    touch_left_trigger_held = touch_left_trigger_value >= 0.5f;
    if (touch_previous_left_trigger_held && !touch_left_trigger_held)
        touch_gadget_release_pulse = 1;
    touch_previous_left_trigger_held = touch_left_trigger_held;
    for (int i = 0; i < 12; i++) {
        for (int hand = 0; hand < 2; hand++) {
            XrActionStateBoolean state = { XR_TYPE_ACTION_STATE_BOOLEAN };
            get_info.action = touch_buttons[i];
            get_info.subactionPath = hand ? touch_subaction_right : touch_subaction_left;
            if (XR_SUCCEEDED(pfn_xrGetActionStateBoolean(xr_session, &get_info, &state)) &&
                state.isActive && state.currentState)
                touch_button_state[i] = 1;
        }
    }
#ifdef SDW_QUEST_GAMEPLAY
    // ADB diagnostics only. Drive the RC6 virtual pad in a disposable profile.
    // Keep scene dispatch, saves and all menu edges under engine control.
    const char *test = SDL_getenv("SDW_QUEST_XR_TEST");
    if (test && SDL_getenv("SDW_SAVE_DIR") && !SDL_getenv("SDW_VR_RESTART_AUTOMATIC")) {
        static unsigned tick;
        ++tick;
        if (!SDL_strcmp(test, "xr-load") && tick >= 135 && tick < 140)
            touch_axes[1] = 54000;
        if ((tick >= 90 && tick < 95) || (tick >= 180 && tick < 185) ||
            (tick >= 270 && tick < 275)) {
            touch_button_state[2] = 1;
            if (!(tick % 90)) SDL_Log("Quest test virtual A tick=%u", tick);
        }
    }
#endif
    touch_trace_state();
}

int VR_GetTouchState(int axes[5], unsigned char *buttons, int buttonCount)
{
    if (!touch_available || !axes || !buttons || buttonCount <= 0)
        return 0;
    SDL_memcpy(axes, touch_axes, sizeof(touch_axes));
    SDL_memset(buttons, 0, (size_t)buttonCount);
    if (buttonCount > 12) buttonCount = 12;
    SDL_memcpy(buttons, touch_button_state, (size_t)buttonCount);
    return 1;
}

int VR_GetTouchLeftStick(int axes[2])
{
    if (!touch_available || !axes)
        return 0;
    axes[0] = touch_axes[0];
    axes[1] = touch_axes[1];
    return 1;
}

int VR_GetTouchControlState(int axes[5], unsigned char *buttons, int buttonCount)
{
    const int moveEnabled = touch_group_enabled("SDW_VR_TOUCH_MOVE", "SDW_VR_TOUCH_LEFT_STICK");
    const int actionEnabled = touch_group_enabled("SDW_VR_TOUCH_ACTIONS", NULL);
    const int modifierEnabled = touch_group_enabled("SDW_VR_TOUCH_MODIFIERS", NULL);
    const int gadgetEnabled = touch_group_enabled("SDW_VR_TOUCH_GADGETS", NULL);
    const int lookEnabled = touch_group_enabled("SDW_VR_TOUCH_LOOK", NULL);
    const int uiEnabled = touch_group_enabled("SDW_VR_TOUCH_UI", NULL);
    const int reading = VR_GetActiveReadingPanel() != VR_UI_NONE;
    const int gadgetHeld = !reading && gadgetEnabled && touch_left_trigger_held;
    if (!touch_controls_enabled() || !touch_available || !axes || !buttons || buttonCount <= 0)
        return 0;
    if (VR_IsSamCaptureTvActive()) {
        SDL_memset(axes, 0, sizeof(touch_axes));
        SDL_memset(buttons, 0, (size_t)buttonCount);
        return 1;
    }
    static int previousDefuse;
    static unsigned blockedDefuseFaces;
    static int previousSwimDive;
    static int previousAHeld;
    static int blockedSwimA;
    const int defuse = VR_GetHistoricalUiType() == VR_UI_DEFUSE;
    const unsigned faceA = 1u << 2;
    const unsigned faceB = 1u << 1;
    const int swimDive = actionEnabled && !defuse && !touch_menu_context && !reading &&
                         !gadgetHeld && !touch_gadget_context && touch_env_is_one("SDW_VR_TOUCH_SWIM_DIVE") &&
                         VR_IsFirstPersonActive() && VR_WolfCanDive();
    unsigned faces = 0;
    for (int i = 0; i < 4; ++i)
        if (touch_button_state[i])
            faces |= 1u << i;
    const int aHeld = (faces & faceA) != 0;
    // Keep a held A from starting a second action when crossing the water boundary.
    if (swimDive != previousSwimDive && previousAHeld && aHeld)
        blockedSwimA = 1;
    if (!aHeld)
        blockedSwimA = 0;
    previousSwimDive = swimDive;
    previousAHeld = aHeld;
    // A held face button must be released before it acquires a different meaning.
    if (defuse != previousDefuse)
        blockedDefuseFaces |= faces;
    previousDefuse = defuse;
    blockedDefuseFaces &= faces;
    faces &= ~blockedDefuseFaces;
    // Do not turn a held map confirmation/cancel into an action/jump on return.
    static int previousMap;
    static unsigned blockedMapFaces;
    const int map = VR_IsMapMenuActive();
    if (map != previousMap)
        blockedMapFaces |= faces & (faceA | faceB);
    previousMap = map;
    blockedMapFaces &= faces;
    faces &= ~blockedMapFaces;
    if (blockedSwimA)
        faces &= ~faceA;
    SDL_memset(axes, 0, sizeof(touch_axes));
    SDL_memset(buttons, 0, (size_t)buttonCount);
    if (map) {
        if (moveEnabled) {
            axes[0] = touch_axes[0];
            axes[1] = touch_axes[1];
        }
        if (actionEnabled && buttonCount > 2) {
            buttons[2] = (faces & faceA) != 0;
            buttons[0] = (faces & faceB) != 0;
        }
        if (uiEnabled && buttonCount > 8)
            buttons[8] = (faces & (1u << 3)) != 0;
        return 1;
    }
    if (uiEnabled) {
        if (touch_button_state[10] && buttonCount > 9)
            buttons[9] = 1; /* left stick click: historical Start/pause */
        if (touch_button_state[11] && buttonCount > 11)
            buttons[11] = 1; /* right stick click: recenter action */
    }
    if (defuse) {
        /* Historical Triangle/Circle/Cross/Square slots use Touch B/A/X/Y here. */
        static const unsigned char faceForPadButton[4] = {1, 2, 3, 0};
        if (actionEnabled)
            for (int i = 0; i < 4 && i < buttonCount; ++i)
                buttons[i] = (faces & (1u << faceForPadButton[i])) != 0;
        return 1;
    }
    if (moveEnabled) {
        if (gadgetHeld) {
            /* The historical selection grid consumes the analog pad axes. */
            axes[0] = touch_axes[3];
            axes[1] = touch_axes[4];
        } else {
            axes[0] = touch_axes[0];
            axes[1] = touch_axes[1];
        }
    }
    if (lookEnabled && !gadgetHeld && !reading)
        axes[3] = touch_axes[3];
    if (actionEnabled) {
        if (faces & faceA) {
            if (swimDive) {
                if (!(faces & faceB) && buttonCount > 1)
                    buttons[1] = 1; /* A in water: historical run/Circle, which dives */
            } else if (buttonCount > 2)
                buttons[2] = 1; /* A: historical action/Cross */
        }
        if (faces & faceB) {
            if ((touch_menu_context || reading) && buttonCount > 0)
                buttons[0] = 1; /* B in menus: historical cancel/Triangle */
            else if (buttonCount > 3)
                buttons[3] = 1; /* B in gameplay: historical jump/Square */
        }
    }
    if (modifierEnabled) {
        if (touch_left_grip_value >= 0.5f && buttonCount > 1)
            buttons[1] = 1; /* left grip: historical run/Circle */
        if (touch_right_grip_value >= 0.5f && buttonCount > 5)
            buttons[5] = 1; /* right grip: historical sneak/R1 */
    }
    if (uiEnabled && (faces & (1u << 3)) && buttonCount > 8)
        buttons[8] = 1; /* X: historical Select/map */
    if (gadgetEnabled && !reading) {
        if (touch_left_trigger_held && buttonCount > 4)
            buttons[4] = 1; /* hold trigger: historical L1 opens/keeps the grid */
        if (touch_gadget_release_pulse && touch_gadget_context && buttonCount > 2)
            buttons[2] = 1; /* release trigger: confirm the selected gadget */
    }
    return 1;
}

void VR_SetTouchMenuContext(int menuActive, int gadgetActive)
{
    touch_menu_context = menuActive != 0;
    touch_gadget_context = gadgetActive != 0;
}

float VR_GetHeadYaw(void)
{
    Mat4 centerView;
    Mat4 centerPose;
    if (!xr_reference_valid || game_view_count == 0)
        return 0.0f;
    /* game_views[0] is the pose after the same recentering and unit conversion
     * used by the renderer. Inverting it avoids exposing raw runtime yaw to
     * gameplay input and keeps F7/recenter coherent. */
    SDL_memcpy(centerView.m, game_views[0].view, sizeof(centerView.m));
    centerPose = Mat4_InvertRigid(centerView);
    return SDL_atan2f(centerPose.m[8], centerPose.m[10]);
}

static int VR_TransformLookDirectionHistorical(float rawX, float rawY, float rawZ, float *direction)
{
    float rightX, rightZ, forwardX, forwardZ;
    float cameraYaw, length;

    if (!direction)
        return 0;
    /* Use the complete camera basis, not a forward-only correction. The
     * native first-person rig deliberately uses cameraYaw=bodyYaw+pi, so its
     * right and forward axes must receive the same half-turn. The result is
     * expressed back in the historical basis, including its inverted Y axis. */
    cameraYaw = VR_NativeFpsGetYaw() + 3.14159265358979323846f;
    rightX = SDL_cosf(cameraYaw);
    rightZ = SDL_sinf(cameraYaw);
    forwardX = SDL_sinf(cameraYaw);
    forwardZ = -SDL_cosf(cameraYaw);
    direction[0] = rightX * rawX + forwardX * -rawZ;
    direction[1] = -rawY;
    direction[2] = rightZ * rawX + forwardZ * -rawZ;
    length = SDL_sqrtf(direction[0] * direction[0] + direction[1] * direction[1] +
                       direction[2] * direction[2]);
    if (length <= 0.0001f)
        return 0;
    direction[0] /= length;
    direction[1] /= length;
    direction[2] /= length;
    return 1;
}

int VR_GetPlayerLookDirectionHistorical(float *direction)
{
    Mat4 centerView;
    Mat4 centerPose;
    float rawX, rawY, rawZ;
    if (!direction || !xr_reference_valid || game_view_count == 0)
        return 0;
    SDL_memcpy(centerView.m, game_views[0].view, sizeof(centerView.m));
    centerPose = Mat4_InvertRigid(centerView);
    /* The third basis column is the camera local +Z axis; HMD forward is -Z.
     * The resulting vector then follows the exact final body-rig convention. */
    rawX = -centerPose.m[2];
    rawY = -centerPose.m[6];
    rawZ = -centerPose.m[10];
    return VR_TransformLookDirectionHistorical(rawX, rawY, rawZ, direction);
}

void VR_RunLookDirectionSelfTest(void)
{
    static int completed;
    static const float directions[6][3] = {
        {0.0f, 0.0f, -1.0f}, {0.0f, 0.0f, 1.0f},
        {-1.0f, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f},
        {0.0f, 1.0f, 0.0f}, {0.0f, -1.0f, 0.0f}
    };
    const char *enabled = SDL_getenv("SDW_VR_TUTORIAL_GAZE_SELF_TEST");
    int i;
    int failures = 0;
    if (completed || !enabled || enabled[0] != '1' || !xr_reference_valid || game_view_count < 2)
        return;
    completed = 1;
    for (i = 0; i < 6; i++) {
        float output[3];
        float expected[3];
        const float cameraYaw = VR_NativeFpsGetYaw() + 3.14159265358979323846f;
        const float rightX = SDL_cosf(cameraYaw);
        const float rightZ = SDL_sinf(cameraYaw);
        const float forwardX = SDL_sinf(cameraYaw);
        const float forwardZ = -SDL_cosf(cameraYaw);
        float length;
        if (!VR_TransformLookDirectionHistorical(directions[i][0], directions[i][1], directions[i][2], output)) {
            SDL_Log("SheepDogVR gaze self-test FAILED: direction=%d transform unavailable", i);
            failures++;
            continue;
        }
        /* Independent expected basis: right * local-X + up * local-Y +
         * forward * (-local-Z), using the same cameraYaw convention as the
         * production rig but not reusing the helper's output. */
        expected[0] = rightX * directions[i][0] + forwardX * -directions[i][2];
        expected[1] = -directions[i][1];
        expected[2] = rightZ * directions[i][0] + forwardZ * -directions[i][2];
        length = SDL_sqrtf(output[0] * output[0] + output[1] * output[1] + output[2] * output[2]);
        if (SDL_fabsf(length - 1.0f) > 0.0001f ||
            SDL_fabsf(output[0] - expected[0]) > 0.0001f ||
            SDL_fabsf(output[1] - expected[1]) > 0.0001f ||
            SDL_fabsf(output[2] - expected[2]) > 0.0001f) {
            SDL_Log("SheepDogVR gaze self-test FAILED: direction=%d output=(%.5f,%.5f,%.5f) expected=(%.5f,%.5f,%.5f)",
                    i, (double)output[0], (double)output[1], (double)output[2],
                    (double)expected[0], (double)expected[1], (double)expected[2]);
            failures++;
        }
    }
    if (failures)
        SDL_Log("SheepDogVR gaze self-test FAILED: %d/6 directions", failures);
    else
        SDL_Log("SheepDogVR gaze self-test PASS: final XR-derived body-rig transform forward/back/left/right/up/down");
}

int VR_GameBeginFrame(void)
{
    XrFrameState state = { XR_TYPE_FRAME_STATE };
    XrFrameWaitInfo wait = { XR_TYPE_FRAME_WAIT_INFO };
    XrFrameBeginInfo begin = { XR_TYPE_FRAME_BEGIN_INFO };
    XrViewState view_state = { XR_TYPE_VIEW_STATE };
    XrViewLocateInfo locate = { XR_TYPE_VIEW_LOCATE_INFO };
    Uint32 output_count = 0;
    Uint32 i;

    game_view_count = 0;
    vr_composition_quad_submitted = false;
    if (!xr_session_running || !vr_swapchains)
        return 0;
    if (XR_FAILED(pfn_xrWaitFrame(xr_session, &wait, &state)) ||
        XR_FAILED(pfn_xrBeginFrame(xr_session, &begin)))
        return 0;
    game_frame_counter++;
    game_display_time = state.predictedDisplayTime;
    game_frame_active = 1;
    if (!state.shouldRender)
        return 1;

    locate.viewConfigurationType = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
    locate.displayTime = state.predictedDisplayTime;
    locate.space = xr_local_space;
    if (XR_FAILED(pfn_xrLocateViews(xr_session, &locate, &view_state, view_count,
                                    &output_count, xr_views))) {
        XrFrameEndInfo empty = { XR_TYPE_FRAME_END_INFO };
        empty.displayTime = game_display_time;
        empty.environmentBlendMode = XR_ENVIRONMENT_BLEND_MODE_OPAQUE;
        pfn_xrEndFrame(xr_session, &empty);
        game_frame_active = 0;
        return 0;
    }
#ifdef SDW_QUEST_XR
    const XrViewStateFlags valid = XR_VIEW_STATE_ORIENTATION_VALID_BIT | XR_VIEW_STATE_POSITION_VALID_BIT;
    if (output_count != 2 || (view_state.viewStateFlags & valid) != valid)
        return 1;
#endif
    if (output_count >= 2 && (!xr_reference_valid || xr_recenter_requested)) {
        XrPosef center = xr_views[0].pose;
        center.position.x = (xr_views[0].pose.position.x + xr_views[1].pose.position.x) * 0.5f;
        center.position.y = (xr_views[0].pose.position.y + xr_views[1].pose.position.y) * 0.5f;
        center.position.z = (xr_views[0].pose.position.z + xr_views[1].pose.position.z) * 0.5f;
        xr_reference_pose = Mat4_InvertRigid(Mat4_FromXrPose(center));
        xr_reference_valid = true;
        tv_anchor.recenter = true;
        xr_recenter_requested = false;
        SDL_Log("SheepD3D VR: camera recentered");
    }
    for (i = 0; i < output_count && i < 2; i++) {
        XrSwapchainImageAcquireInfo acquire = { XR_TYPE_SWAPCHAIN_IMAGE_ACQUIRE_INFO };
        XrSwapchainImageWaitInfo image_wait = { XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO };
        Uint32 image_index = 0;
        Mat4 view, projection;
        image_wait.timeout = XR_INFINITE_DURATION;
        if (XR_FAILED(pfn_xrAcquireSwapchainImage(vr_swapchains[i].swapchain, &acquire, &image_index)) ||
            XR_FAILED(pfn_xrWaitSwapchainImage(vr_swapchains[i].swapchain, &image_wait)))
            continue;
        game_image_acquired[i] = 1;
        game_views[i].color_texture = vr_swapchains[i].images[image_index];
        game_views[i].depth_texture = vr_swapchains[i].depth_texture;
        game_views[i].width = vr_swapchains[i].size.width;
        game_views[i].height = vr_swapchains[i].size.height;
        view = Mat4_Multiply(Mat4_FromXrPose(xr_views[i].pose), xr_reference_pose);
        view.m[12] *= xr_world_units_per_meter;
        view.m[13] *= xr_world_units_per_meter;
        view.m[14] *= xr_world_units_per_meter;
        projection = Mat4_Projection(xr_views[i].fov, 0.05f, 20000.0f);
        mat4_to_array(&view, game_views[i].view);
        mat4_to_array(&projection, game_views[i].projection);
        game_view_count++;
    }
#ifdef SDW_QUEST_XR
    if (game_view_count != 2) {
        VR_GameReleaseView(0);
        VR_GameReleaseView(1);
        game_view_count = 0;
        return 1;
    }
    if (game_frame_counter == 120 || game_frame_counter % 720 == 0) {
        XrVector3f l = xr_views[0].pose.position, r = xr_views[1].pose.position;
        SDL_Log("Quest stereo flags=%u ipd_mm=%.2f viewX=%.3f/%.3f projX=%.4f/%.4f",
                (unsigned)view_state.viewStateFlags,
                1000.0 * SDL_sqrtf((l.x-r.x)*(l.x-r.x)+(l.y-r.y)*(l.y-r.y)+(l.z-r.z)*(l.z-r.z)),
                game_views[0].view[12], game_views[1].view[12],
                game_views[0].projection[8], game_views[1].projection[8]);
    }
#endif
    VR_RunLookDirectionSelfTest();
    if (SDL_getenv("SDW_VR_PERF") && SDL_getenv("SDW_VR_PERF")[0] == '1' &&
        (game_frame_counter == 1 || (game_frame_counter % 60) == 0)) {
        SDL_Log("SheepD3D VR: XR frame %" SDL_PRIu64 ", views=%u, acquired=%d/%d, "
                "poses L(%.4f,%.4f,%.4f) R(%.4f,%.4f,%.4f)",
                game_frame_counter, (unsigned)game_view_count,
                game_image_acquired[0], game_image_acquired[1],
                (double)xr_views[0].pose.position.x, (double)xr_views[0].pose.position.y,
                (double)xr_views[0].pose.position.z,
                (double)xr_views[1].pose.position.x, (double)xr_views[1].pose.position.y,
                (double)xr_views[1].pose.position.z);
    }
    return 1;
}

int VR_GameGetView(int index, VRGameView *out)
{
    if (!out || index < 0 || index >= game_view_count)
        return 0;
    *out = game_views[index];
    return 1;
}

void VR_GameReleaseView(int index)
{
    if (index < 0 || index >= 2 || !game_image_acquired[index])
        return;
    XrSwapchainImageReleaseInfo release = { XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO };
    pfn_xrReleaseSwapchainImage(vr_swapchains[index].swapchain, &release);
    game_image_acquired[index] = 0;
}

int VR_CompositionQuadAvailable(void)
{
    return vr_composition_quad_ready && xr_view_space != XR_NULL_HANDLE && xr_session_running;
}

int VR_CompositionQuadAcquire(void **texture, int *width, int *height)
{
    XrSwapchainImageAcquireInfo acquire = { XR_TYPE_SWAPCHAIN_IMAGE_ACQUIRE_INFO };
    XrSwapchainImageWaitInfo wait = { XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO };
    Uint32 image_index = 0;
    XrResult result;
    const bool trace = SDL_getenv("SDW_VR_CINEMATIC_TRACE") &&
                       SDL_getenv("SDW_VR_CINEMATIC_TRACE")[0] == '1';
    if (!texture || !width || !height || !VR_CompositionQuadAvailable() ||
        vr_composition_quad_acquired || vr_composition_quad_submitted)
        return 0;
    result = pfn_xrAcquireSwapchainImage(vr_composition_quad.swapchain, &acquire, &image_index);
    if (XR_FAILED(result)) {
        if (trace)
            SDL_Log("SheepDogVR cinematic stage=composition-acquire-failed result=%d", (int)result);
        return 0;
    }
    vr_composition_quad_acquire_counter++;
    if (trace)
        SDL_Log("SheepDogVR cinematic stage=composition-acquire-begin serial=%" SDL_PRIu64
                " image=%u", vr_composition_quad_acquire_counter, (unsigned)image_index);
    wait.timeout = XR_INFINITE_DURATION;
    result = pfn_xrWaitSwapchainImage(vr_composition_quad.swapchain, &wait);
    if (XR_FAILED(result)) {
        XrSwapchainImageReleaseInfo release = { XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO };
        pfn_xrReleaseSwapchainImage(vr_composition_quad.swapchain, &release);
        if (trace)
            SDL_Log("SheepDogVR cinematic stage=composition-wait-failed serial=%" SDL_PRIu64
                    " result=%d", vr_composition_quad_acquire_counter, (int)result);
        return 0;
    }
    vr_composition_quad_acquired = true;
    *texture = vr_composition_quad.images[image_index];
    *width = vr_composition_quad.size.width;
    *height = vr_composition_quad.size.height;
    if (trace)
        SDL_Log("SheepDogVR cinematic stage=composition-acquire-end serial=%" SDL_PRIu64
                " image=%u size=%dx%d", vr_composition_quad_acquire_counter,
                (unsigned)image_index, *width, *height);
    return 1;
}

void VR_CompositionQuadSubmit(void)
{
    XrSwapchainImageReleaseInfo release = { XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO };
    XrResult result;
    if (!vr_composition_quad_acquired)
        return;
    result = pfn_xrReleaseSwapchainImage(vr_composition_quad.swapchain, &release);
    vr_composition_quad_acquired = false;
    vr_composition_quad_submitted = true;
    vr_composition_quad_release_counter++;
    if (SDL_getenv("SDW_VR_CINEMATIC_TRACE") && SDL_getenv("SDW_VR_CINEMATIC_TRACE")[0] == '1')
        SDL_Log("SheepDogVR cinematic stage=composition-release serial=%" SDL_PRIu64
                " result=%d", vr_composition_quad_release_counter, (int)result);
}

void VR_CompositionQuadCancel(void)
{
    XrSwapchainImageReleaseInfo release = { XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO };
    XrResult result;
    if (vr_composition_quad_acquired) {
        result = pfn_xrReleaseSwapchainImage(vr_composition_quad.swapchain, &release);
        vr_composition_quad_acquired = false;
        if (SDL_getenv("SDW_VR_CINEMATIC_TRACE") && SDL_getenv("SDW_VR_CINEMATIC_TRACE")[0] == '1')
            SDL_Log("SheepDogVR cinematic stage=composition-cancel-release result=%d", (int)result);
    }
    vr_composition_quad_submitted = false;
}

// An opening is a source transition, not a swapchain acquisition. A skipped
// frame or an image that is not ready must never move a visible television.
static bool tv_transition(TvAnchor *a, int source, bool spatial, bool click, XrTime display)
{
    const bool changed = a->localChange && display >= a->localChange;
    if (changed) a->localChange = 0;
    const bool reset = a->recenter || changed || source != a->source || spatial != a->spatial || (click && !a->click);
    a->recenter = false;
    a->source = source;
    a->spatial = spatial;
    a->click = click;
    if (reset || !source || !spatial) a->valid = false;
    return spatial && source && reset;
}

int VR_TvPresentation(int source)
{
    return tv_transition(&tv_anchor, source, Options_TvSpatial()!=0,
                         touch_button_state[11]!=0, game_display_time);
}

// The historical pose is expressed in VIEW metres. Transform that offset
// through the captured basis, never through a live eye or the game camera.
static bool tv_place(TvAnchor *a, const XrSpaceLocation *location,
                     XrSpace local, XrCompositionLayerQuad *quad)
{
    if (!a->spatial) return true;
    if (!a->valid) {
        const XrSpaceLocationFlags required = XR_SPACE_LOCATION_POSITION_VALID_BIT |
            XR_SPACE_LOCATION_ORIENTATION_VALID_BIT | XR_SPACE_LOCATION_POSITION_TRACKED_BIT |
            XR_SPACE_LOCATION_ORIENTATION_TRACKED_BIT;
        if (!location || (location->locationFlags & required) != required) return false;
        a->origin = location->pose;
        a->valid = true;
    }
    const Mat4 basis = Mat4_FromXrPose(a->origin);
    const float height = quad->pose.position.y, z = quad->pose.position.z;
    quad->space = local;
    quad->pose = a->origin;
    quad->pose.position.x += height*basis.m[1] + z*basis.m[2];
    quad->pose.position.y += height*basis.m[5] + z*basis.m[6];
    quad->pose.position.z += height*basis.m[9] + z*basis.m[10];
    return true;
}

static bool tv_submit_pose(XrCompositionLayerQuad *quad)
{
    XrSpaceLocation location = { XR_TYPE_SPACE_LOCATION };
    if (tv_anchor.spatial && !tv_anchor.valid) {
        if (XR_FAILED(pfn_xrLocateSpace(xr_view_space,xr_local_space,game_display_time,&location)))
            return false;
    }
    return tv_place(&tv_anchor,&location,xr_local_space,quad);
}

// Offline regression: exercise the same state transitions and pose composition
// as xrEndFrame, using synthetic head poses and no live session or swapchain.
int VR_TestTvAnchor(void)
{
    TvAnchor a = {0};
    XrSpaceLocation loc = { XR_TYPE_SPACE_LOCATION };
    XrCompositionLayerQuad base = { XR_TYPE_COMPOSITION_LAYER_QUAD };
    base.space = (XrSpace)(uintptr_t)1;
    const XrSpace local = (XrSpace)(uintptr_t)2;
    base.pose.orientation.w = 1.f;
    base.pose.position.y = .2f;
    base.pose.position.z = -1.8f;
    base.size = (XrExtent2Df){1.4375f,1.078125f};
    XrCompositionLayerQuad q = base;
    if (!tv_transition(&a,1,true,false,1) || tv_place(&a,&loc,local,&q)) return 0;
    loc.locationFlags = XR_SPACE_LOCATION_POSITION_VALID_BIT | XR_SPACE_LOCATION_ORIENTATION_VALID_BIT |
                        XR_SPACE_LOCATION_POSITION_TRACKED_BIT | XR_SPACE_LOCATION_ORIENTATION_TRACKED_BIT;
    loc.pose.position = (XrVector3f){1,2,3};
    loc.pose.orientation.w = 1.f;
    if (!tv_place(&a,&loc,local,&q) || q.space!=local || q.eyeVisibility!=XR_EYE_VISIBILITY_BOTH ||
        q.pose.position.x!=1 || SDL_fabsf(q.pose.position.y-2.2f)>.00001f ||
        SDL_fabsf(q.pose.position.z-1.2f)>.00001f) return 0;
    const XrPosef fixed = q.pose;
    for (int i=0;i<1000;i++) {
        loc.pose.orientation = (XrQuaternionf){0,SDL_sinf(.01f*i),0,SDL_cosf(.01f*i)};
        loc.pose.position = (XrVector3f){i*.001f,1.5f+.1f*SDL_sinf(i),-.002f*i};
        q=base;
        if (tv_transition(&a,1,true,false,2+i) || !tv_place(&a,&loc,local,&q) ||
            SDL_memcmp(&fixed,&q.pose,sizeof(fixed))) return 0;
    }
    // Project the same centre from two eyes 64 mm apart. A physical step
    // towards the screen increases binocular disparity.
    for (int step=0;step<2;step++) {
        float ndc[2];
        for (int eye=0;eye<2;eye++) {
            const float dx=1.f+(eye?.032f:-.032f)-q.pose.position.x;
            ndc[eye]=-dx/(3.f-.5f*step-q.pose.position.z);
        }
        if (SDL_fabsf(ndc[0]+ndc[1])>.00001f ||
            SDL_fabsf(ndc[0]-ndc[1]-.064f/(1.8f-.5f*step))>.00001f) return 0;
    }
    loc.pose.orientation=(XrQuaternionf){0,.70710678f,0,.70710678f};
    loc.pose.position=(XrVector3f){1,2,3};
    q=base;
    if (!tv_transition(&a,1,true,true,1100) || !tv_place(&a,&loc,local,&q) ||
        SDL_fabsf(q.pose.position.x+.8f)>.00001f || q.pose.orientation.y!=loc.pose.orientation.y ||
        tv_transition(&a,1,true,true,1101)) return 0;
    q=base;
    q.pose.position.z=-2.5f;
    q.pose.position.y=-.3f;
    q.size.width*=1.25f; q.size.height*=1.25f;
    if (!tv_place(&a,NULL,local,&q) || SDL_fabsf(q.pose.position.x+1.5f)>.00001f ||
        SDL_fabsf(q.pose.position.y-1.7f)>.00001f || q.size.width!=1.796875f ||
        q.size.height!=q.size.width*.75f) return 0;
    a.localChange=1200;
    if (tv_transition(&a,1,true,false,1199) || !tv_transition(&a,1,true,false,1200) || a.valid) return 0;
    loc.pose.orientation=(XrQuaternionf){.70710678f,0,0,.70710678f};
    q=base;
    if (!tv_place(&a,&loc,local,&q) || SDL_fabsf(q.pose.position.y-3.8f)>.00001f ||
        SDL_fabsf(q.pose.position.z-3.2f)>.00001f) return 0;
    tv_transition(&a,0,true,false,1201);
    if (a.valid || !tv_transition(&a,1,true,false,1202)) return 0;
    q=base; loc.pose.position.x=5.f;
    if (!tv_place(&a,&loc,local,&q) || q.pose.position.x!=5.f) return 0;
    a.recenter=true;
    if (!tv_transition(&a,1,true,false,1203) || a.valid) return 0;
    tv_transition(&a,1,false,false,1204);
    q=base;
    if (!tv_place(&a,NULL,local,&q) || q.space!=base.space || SDL_memcmp(&q.pose,&base.pose,sizeof(q.pose))) return 0;
    return tv_transition(&a,1,true,false,1205) && !a.valid;
}

void VR_GameRecenter(void)
{
    tv_anchor.recenter = true;
    xr_recenter_requested = true;
}

#ifdef SDW_QUEST_XR
// One diagnostic pair, copied on the same queue before xrReleaseSwapchainImage.
static bool capture_eye(unsigned i)
{
    VRGameView *eye = &game_views[i];
    SDL_GPUTransferBufferCreateInfo info = {0};
    info.size = eye->width * eye->height * 4;
    info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
    SDL_GPUTransferBuffer *buffer = SDL_CreateGPUTransferBuffer(gpu_device, &info);
    if (!buffer) return false;
    bool ok = false;
    SDL_GPUCommandBuffer *cmd = SDL_AcquireGPUCommandBuffer(gpu_device);
    SDL_GPUCopyPass *pass = cmd ? SDL_BeginGPUCopyPass(cmd) : NULL;
    if (pass) {
        SDL_GPUTextureRegion region = {0};
        region.texture = eye->color_texture;
        region.w = eye->width;
        region.h = eye->height;
        region.d = 1;
        SDL_GPUTextureTransferInfo dest = {0};
        dest.transfer_buffer = buffer;
        SDL_DownloadFromGPUTexture(pass, &region, &dest);
        SDL_EndGPUCopyPass(pass);
        if (SDL_SubmitGPUCommandBuffer(cmd) && SDL_WaitForGPUIdle(gpu_device)) {
            void *pixels = SDL_MapGPUTransferBuffer(gpu_device, buffer, false);
            if (pixels) {
                SDL_Surface *s = SDL_CreateSurfaceFrom(eye->width, eye->height, SDL_PIXELFORMAT_RGBX32, pixels, eye->width * 4);
                char path[512];
                SDL_snprintf(path, sizeof(path), "%s/eye%u.png", SDL_GetAndroidInternalStoragePath(), i);
                ok = s && SDL_SavePNG(s, path);
                SDL_DestroySurface(s);
                SDL_UnmapGPUTransferBuffer(gpu_device, buffer);
            }
        }
    } else if (cmd) SDL_CancelGPUCommandBuffer(cmd);
    SDL_ReleaseGPUTransferBuffer(gpu_device, buffer);
    return ok;
}
#endif

void VR_GameEndFrame(void)
{
    XrCompositionLayerProjectionView views[2];
    XrCompositionLayerProjection layer = { XR_TYPE_COMPOSITION_LAYER_PROJECTION };
    XrCompositionLayerQuad quad = { XR_TYPE_COMPOSITION_LAYER_QUAD };
    XrFrameEndInfo end = { XR_TYPE_FRAME_END_INFO };
    const XrCompositionLayerBaseHeader *layers[2];
    XrResult end_result;
    Uint32 i;
    if (!game_frame_active)
        return;
#ifdef SDW_QUEST_XR
    if (game_view_count == 2 && game_frame_counter == 180 && SDL_getenv("SDW_CAPTURE_EYES")) {
        for (i = 0; i < 2; ++i) {
            bool ok = capture_eye(i);
            SDL_Log("Quest capture eye=%u frame=180 %s", i, ok ? "OK" : SDL_GetError());
        }
    }
#endif
    SDL_zeroa(views);
    for (i = 0; i < (Uint32)game_view_count; i++) {
        views[i].type = XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW;
        views[i].pose = xr_views[i].pose;
        views[i].fov = xr_views[i].fov;
        views[i].subImage.swapchain = vr_swapchains[i].swapchain;
        views[i].subImage.imageRect.extent = vr_swapchains[i].size;
        VR_GameReleaseView((int)i);
    }
    layer.space = xr_local_space;
    layer.viewCount = (Uint32)game_view_count;
    layer.views = views;
    Uint32 layer_count = 0;
    if (game_view_count) {
        layers[layer_count++] = (const XrCompositionLayerBaseHeader *)&layer;
    }
    if (vr_composition_quad_submitted) {
        const char *width_env = SDL_getenv("SDW_VR_CRT_COMPOSITION_WIDTH");
        const char *height_env = SDL_getenv("SDW_VR_CRT_COMPOSITION_HEIGHT");
        const char *distance_env = SDL_getenv("SDW_VR_CRT_COMPOSITION_DISTANCE");
        quad.space = xr_view_space;
        quad.pose.orientation.w = 1.0f;
        quad.pose.position.z = distance_env ? (float)-SDL_atof(distance_env) : -1.8f;
        quad.size.width = width_env ? (float)SDL_atof(width_env) : 1.4375f;
        quad.size.height = height_env ? (float)SDL_atof(height_env) : 1.078125f;
        if (Options_Polish()) {
            quad.pose.position.z = -Options_Extra(VX_TV_DISTANCE)/100.f;
            quad.pose.position.y = Options_Extra(VX_TV_Y)/100.f;
            quad.size.width = 1.4375f * Options_Extra(VX_TV_SCALE)/100.f;
            quad.size.height = quad.size.width * 0.75f;
        }
        quad.subImage.swapchain = vr_composition_quad.swapchain;
        quad.subImage.imageRect.offset.x = 0;
        quad.subImage.imageRect.offset.y = 0;
        quad.subImage.imageRect.extent = vr_composition_quad.size;
        quad.subImage.imageArrayIndex = 0;
        if (tv_submit_pose(&quad)) {
            layers[layer_count++] = (const XrCompositionLayerBaseHeader *)&quad;
            if (SDL_getenv("SDW_VR_CRT_COMPOSITION_TRACE") &&
                SDL_getenv("SDW_VR_CRT_COMPOSITION_TRACE")[0] == '1')
                SDL_Log("SheepDogVR composition quad: submitted %s pose=(%.4f,%.4f,%.4f) size=(%.4f,%.4f)",
                        tv_anchor.spatial ? "LOCAL" : "VIEW", (double)quad.pose.position.x,
                        (double)quad.pose.position.y, (double)quad.pose.position.z,
                        (double)quad.size.width, (double)quad.size.height);
        }
    }
    end.displayTime = game_display_time;
    end.environmentBlendMode = XR_ENVIRONMENT_BLEND_MODE_OPAQUE;
    end.layerCount = layer_count;
    end.layers = layer_count ? layers : NULL;
    end_result = pfn_xrEndFrame(xr_session, &end);
    game_submit_counter++;
#ifdef SDW_QUEST_XR
#ifdef SDW_QUEST_GAMEPLAY
    static int lastScene = 999, lastQuad = -1;
    const int scene = VR_NativeFpsGetScene();
    if (scene != lastScene || lastQuad != (int)vr_composition_quad_submitted) {
        SDL_Log("Quest scene=%d views=%u CRT=%d end=%d", scene, (unsigned)game_view_count,
                (int)vr_composition_quad_submitted, (int)end_result);
        lastScene = scene;
        lastQuad = (int)vr_composition_quad_submitted;
    }
#endif
    static Uint64 since;
    static unsigned samples;
    Uint64 now = SDL_GetTicksNS();
    if (XR_FAILED(end_result)) SDL_Log("Quest xrEndFrame failed %d", end_result);
    if (!xr_session_focused || !since) { since = now; samples = 0; }
    else {
        if (end_result == XR_SUCCESS && game_view_count == 2) samples++;
        if (now - since >= 2000000000ULL) {
            SDL_Log("Quest projection focused=1 views=%u pairs=%u fps=%.2f result=%d",
                    (unsigned)game_view_count, samples, samples * 1e9 / (now - since), end_result);
            since = now;
            samples = 0;
        }
    }
#endif
    if (SDL_getenv("SDW_VR_CINEMATIC_TRACE") && SDL_getenv("SDW_VR_CINEMATIC_TRACE")[0] == '1')
        SDL_Log("SheepDogVR cinematic stage=xr-end-frame serial=%" SDL_PRIu64
                " result=%d layers=%u projectionViews=%u quad=%d",
                game_submit_counter, (int)end_result, (unsigned)layer_count,
                (unsigned)game_view_count, vr_composition_quad_submitted ? 1 : 0);
    if (SDL_getenv("SDW_VR_PERF") && SDL_getenv("SDW_VR_PERF")[0] == '1' &&
        (game_submit_counter == 1 || (game_submit_counter % 60) == 0))
        SDL_Log("SheepD3D VR: submitted XR frame %" SDL_PRIu64 " with %u view(s)",
                game_submit_counter, (unsigned)game_view_count);
    game_frame_active = 0;
    game_view_count = 0;
    vr_composition_quad_submitted = false;
}

void VR_GameEndFrameNoRender(void)
{
    XrFrameEndInfo end = { XR_TYPE_FRAME_END_INFO };
    XrResult end_result;
    if (!game_frame_active)
        return;
    VR_CompositionQuadCancel();
    for (Uint32 i = 0; i < 2; i++)
        VR_GameReleaseView((int)i);
    end.displayTime = game_display_time;
    end.environmentBlendMode = XR_ENVIRONMENT_BLEND_MODE_OPAQUE;
    end.layerCount = 0;
    end.layers = NULL;
    end_result = pfn_xrEndFrame(xr_session, &end);
    if (SDL_getenv("SDW_VR_CINEMATIC_TRACE") && SDL_getenv("SDW_VR_CINEMATIC_TRACE")[0] == '1')
        SDL_Log("SheepDogVR cinematic stage=xr-end-frame-no-render result=%d", (int)end_result);
    game_frame_active = 0;
    game_view_count = 0;
}

void VR_GameShutdown(void)
{
    if (game_frame_active)
        VR_GameEndFrame();
    if (gpu_device)
        SDL_WaitForGPUIdle(gpu_device);
    if (pipeline) {
        SDL_ReleaseGPUGraphicsPipeline(gpu_device, pipeline);
        pipeline = NULL;
    }
    if (vertex_buffer) {
        SDL_ReleaseGPUBuffer(gpu_device, vertex_buffer);
        vertex_buffer = NULL;
    }
    if (index_buffer) {
        SDL_ReleaseGPUBuffer(gpu_device, index_buffer);
        index_buffer = NULL;
    }
    if (vr_swapchains) {
        Uint32 i;
        for (i = 0; i < view_count; i++) {
            if (vr_swapchains[i].depth_texture)
                SDL_ReleaseGPUTexture(gpu_device, vr_swapchains[i].depth_texture);
            if (vr_swapchains[i].swapchain)
                SDL_DestroyGPUXRSwapchain(gpu_device, vr_swapchains[i].swapchain, vr_swapchains[i].images);
        }
        SDL_free(vr_swapchains);
        vr_swapchains = NULL;
    }
    destroy_composition_quad();
    if (xr_views) {
        SDL_free(xr_views);
        xr_views = NULL;
    }
    if (xr_local_space && pfn_xrDestroySpace) {
        pfn_xrDestroySpace(xr_local_space);
        xr_local_space = XR_NULL_HANDLE;
    }
    if (xr_view_space && pfn_xrDestroySpace) {
        pfn_xrDestroySpace(xr_view_space);
        xr_view_space = XR_NULL_HANDLE;
    }
    if (xr_session && pfn_xrDestroySession) {
        pfn_xrDestroySession(xr_session);
        xr_session = XR_NULL_HANDLE;
    }
    xr_session_running = false;
    xr_session_focused = false;
    game_view_count = 0;
}

/* ========================================================================
 * Main
 * ======================================================================== */

int VR_RunPrototype(int argc, char *argv[])
{
    (void)argc;
    (void)argv;

    vr_exit_code = 1;
    xr_should_quit = false;
    SDL_SetHint(SDL_HINT_GPU_DRIVER, "direct3d12");

    SDL_Log("SDL GPU OpenXR Spinning Cubes Test starting...");
    SDL_Log("Stereo rendering mode: Multi-pass (one render pass per eye)");

    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS)) {
        SDL_Log("SDL_Init failed: %s", SDL_GetError());
        return 0;
    }

    SDL_Log("SDL initialized");

    /* Create GPU device with OpenXR enabled */
    SDL_Log("Creating GPU device with OpenXR enabled...");

    SDL_PropertiesID props = SDL_CreateProperties();
    SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_SHADERS_SPIRV_BOOLEAN, true);
    SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_SHADERS_DXIL_BOOLEAN, true);
    SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_DEBUGMODE_BOOLEAN, true);
    /* Enable XR - SDL will create the OpenXR instance for us */
    SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_XR_ENABLE_BOOLEAN, true);
    SDL_SetPointerProperty(props, SDL_PROP_GPU_DEVICE_CREATE_XR_INSTANCE_POINTER, &xr_instance);
    SDL_SetPointerProperty(props, SDL_PROP_GPU_DEVICE_CREATE_XR_SYSTEM_ID_POINTER, &xr_system_id);
    SDL_SetStringProperty(props, SDL_PROP_GPU_DEVICE_CREATE_XR_APPLICATION_NAME_STRING, "SDL XR Spinning Cubes Test");
    SDL_SetNumberProperty(props, SDL_PROP_GPU_DEVICE_CREATE_XR_APPLICATION_VERSION_NUMBER, 1);

    gpu_device = SDL_CreateGPUDeviceWithProperties(props);
    SDL_DestroyProperties(props);

    if (!gpu_device) {
        SDL_Log("Failed to create GPU device: %s", SDL_GetError());
        SDL_Quit();
        return 0;
    }

    /* Load OpenXR function pointers */
    if (!load_xr_functions()) {
        SDL_Log("Failed to load XR functions");
        quit(1);
        return 0;
    }

    /* Initialize XR session */
    if (!init_xr_session()) {
        SDL_Log("Failed to init XR session");
        quit(1);
        return 0;
    }

    SDL_Log("Entering main loop... Put on your VR headset!");

    /* Main loop */
    while (!xr_should_quit) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_EVENT_QUIT) {
                xr_should_quit = true;
            }
            if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_ESCAPE) {
                xr_should_quit = true;
            }
        }

        handle_xr_events();
        render_frame();
    }

    quit(0);
    return vr_exit_code == 0 ? 1 : 0;
}
