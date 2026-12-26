#include <openxr/openxr.h>
#include "quest_xr.h"
#include <SDL3/SDL_openxr.h>
#include <android/log.h>

#define LOG(...) __android_log_print(ANDROID_LOG_INFO, SDW_ANDROID_TAG, __VA_ARGS__)
#define CHECK(call) do { XrResult r_ = (call); if (XR_FAILED(r_)) { LOG("XR ERROR %s result=%d", #call, r_); return false; } } while (0)

namespace {
struct QuestSession {
    XrInstance instance{};
    XrSystemId system{};
    XrSession session{};
    XrSpace space{};
    XrSwapchain chain{};
    SDL_GPUTexture **images{};
    SDL_GPUDevice *gpu{};
    XrSessionState state{};
    bool running{}, done{};
    Uint64 start{};
    unsigned frames{}, layers{};
    static constexpr int width = 1920, height = 1080;

    bool init() {
        SDL_PropertiesID props = SDL_CreateProperties();
        SDL_SetStringProperty(props, SDL_PROP_GPU_DEVICE_CREATE_NAME_STRING, "vulkan");
        SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_SHADERS_SPIRV_BOOLEAN, true);
        SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_XR_ENABLE_BOOLEAN, true);
        SDL_SetPointerProperty(props, SDL_PROP_GPU_DEVICE_CREATE_XR_INSTANCE_POINTER, &instance);
        SDL_SetPointerProperty(props, SDL_PROP_GPU_DEVICE_CREATE_XR_SYSTEM_ID_POINTER, &system);
        SDL_SetStringProperty(props, SDL_PROP_GPU_DEVICE_CREATE_XR_APPLICATION_NAME_STRING, "SheepDogVR");
        gpu = SDL_CreateGPUDeviceWithProperties(props);
        SDL_DestroyProperties(props);
        if (!gpu || !instance || !system) {
            LOG("XR ERROR Vulkan instance/system %s", SDL_GetError());
            return false;
        }
        XrInstanceProperties ip{XR_TYPE_INSTANCE_PROPERTIES};
        CHECK(xrGetInstanceProperties(instance, &ip));
        LOG("XR instance runtime=%s", ip.runtimeName);
        XrSystemProperties sp{XR_TYPE_SYSTEM_PROPERTIES};
        CHECK(xrGetSystemProperties(instance, system, &sp));
        LOG("XR system=%s driver=%s", sp.systemName, SDL_GetGPUDeviceDriver(gpu));
        XrSessionCreateInfo sessionInfo{XR_TYPE_SESSION_CREATE_INFO};
        sessionInfo.systemId = system;
        CHECK(SDL_CreateGPUXRSession(gpu, &sessionInfo, &session));
        LOG("XR session created");
        XrReferenceSpaceCreateInfo ref{XR_TYPE_REFERENCE_SPACE_CREATE_INFO};
        ref.referenceSpaceType = XR_REFERENCE_SPACE_TYPE_LOCAL;
        ref.poseInReferenceSpace.orientation.w = 1;
        CHECK(xrCreateReferenceSpace(session, &ref, &space));
        int count = 0;
        auto formats = SDL_GetGPUXRSwapchainFormats(gpu, session, &count);
        bool supported = false;
        for (int i = 0; formats && i < count; ++i)
            supported |= formats[i] == SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
        SDL_free(formats);
        if (!supported) { LOG("XR ERROR RGBA8 unsupported"); return false; }
        XrSwapchainCreateInfo sc{XR_TYPE_SWAPCHAIN_CREATE_INFO};
        sc.usageFlags = XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT | XR_SWAPCHAIN_USAGE_SAMPLED_BIT;
        sc.sampleCount = sc.faceCount = sc.arraySize = sc.mipCount = 1;
        sc.width = width;
        sc.height = height;
        CHECK(SDL_CreateGPUXRSwapchain(gpu, session, &sc, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, &chain, &images));
        uint32_t n = 0;
        CHECK(xrEnumerateSwapchainImages(chain, 0, &n, nullptr));
        LOG("XR swapchain %dx%d RGBA8 images=%u", width, height, n);
        return n > 0;
    }

    bool poll() {
        for (;;) {
            XrEventDataBuffer event{XR_TYPE_EVENT_DATA_BUFFER};
            XrResult result = xrPollEvent(instance, &event);
            if (result == XR_EVENT_UNAVAILABLE) return true;
            CHECK(result);
            if (event.type == XR_TYPE_EVENT_DATA_INSTANCE_LOSS_PENDING) { done = true; return true; }
            if (event.type != XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED) continue;
            state = reinterpret_cast<XrEventDataSessionStateChanged *>(&event)->state;
            const char *names[] = {"UNKNOWN","IDLE","READY","SYNCHRONIZED","VISIBLE","FOCUSED","STOPPING","LOSS_PENDING","EXITING"};
            LOG("XR state=%s", (unsigned)state < 9 ? names[state] : "?");
            start = frames = layers = 0;
            if (state == XR_SESSION_STATE_READY) {
                XrSessionBeginInfo begin{XR_TYPE_SESSION_BEGIN_INFO};
                begin.primaryViewConfigurationType = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
                CHECK(xrBeginSession(session, &begin));
                running = true;
                LOG("XR frame loop started");
            } else if (state == XR_SESSION_STATE_STOPPING) {
                CHECK(xrEndSession(session));
                running = false;
            } else if (state == XR_SESSION_STATE_EXITING || state == XR_SESSION_STATE_LOSS_PENDING) {
                done = true;
                return true;
            }
        }
    }

    // The engine owns the source texture. Consume its command buffer exactly once.
    SDL_GPUCommandBuffer *pending{};
    SDL_GPUTexture *source{};
    Uint32 srcW{}, srcH{};
    bool submit() {
        auto cmd = pending;
        pending = nullptr;
        return !cmd || SDL_SubmitGPUCommandBuffer(cmd);
    }

    bool draw(SDL_GPUTexture *target) {
        if (pending) {
            SDL_GPUBlitInfo blit{};
            blit.source.texture = source;
            blit.source.w = srcW;
            blit.source.h = srcH;
            float scale = SDL_min(float(width) / srcW, float(height) / srcH);
            blit.destination.texture = target;
            blit.destination.w = Uint32(srcW * scale);
            blit.destination.h = Uint32(srcH * scale);
            blit.destination.x = (width - blit.destination.w) / 2;
            blit.destination.y = (height - blit.destination.h) / 2;
            blit.load_op = SDL_GPU_LOADOP_CLEAR;
            blit.clear_color.a = 1;
            blit.filter = SDL_GPU_FILTER_LINEAR;
            SDL_BlitGPUTexture(pending, &blit);
            return submit();
        }
        auto cmd = SDL_AcquireGPUCommandBuffer(gpu);
        if (!cmd) return false;
        SDL_GPUColorTargetInfo color{};
        color.texture = target;
        color.load_op = SDL_GPU_LOADOP_CLEAR;
        color.store_op = SDL_GPU_STOREOP_STORE;
        color.clear_color = {0.02f, 0.12f, 0.20f, 1};
        auto pass = SDL_BeginGPURenderPass(cmd, &color, 1, nullptr);
        if (!pass) { SDL_CancelGPUCommandBuffer(cmd); return false; }
        SDL_EndGPURenderPass(pass);
        return SDL_SubmitGPUCommandBuffer(cmd);
    }

    bool frame() {
        XrFrameState fs{XR_TYPE_FRAME_STATE};
        XrFrameWaitInfo wait{XR_TYPE_FRAME_WAIT_INFO};
        CHECK(xrWaitFrame(session, &wait, &fs));
        XrFrameBeginInfo begin{XR_TYPE_FRAME_BEGIN_INFO};
        CHECK(xrBeginFrame(session, &begin));
        XrCompositionLayerQuad quad{XR_TYPE_COMPOSITION_LAYER_QUAD};
        quad.space = space;
        quad.eyeVisibility = XR_EYE_VISIBILITY_BOTH;
        quad.pose.orientation.w = 1;
        quad.pose.position.z = -2.0f;
        quad.size = {2.56f, 1.44f};
        quad.subImage.swapchain = chain;
        quad.subImage.imageRect.extent = {width, height};
        auto layer = reinterpret_cast<const XrCompositionLayerBaseHeader *>(&quad);
        XrFrameEndInfo end{XR_TYPE_FRAME_END_INFO};
        end.displayTime = fs.predictedDisplayTime;
        end.environmentBlendMode = XR_ENVIRONMENT_BLEND_MODE_OPAQUE;
        bool ok = true;
        if (fs.shouldRender) {
            uint32_t index = 0;
            XrSwapchainImageAcquireInfo acq{XR_TYPE_SWAPCHAIN_IMAGE_ACQUIRE_INFO};
            CHECK(xrAcquireSwapchainImage(chain, &acq, &index));
            XrSwapchainImageWaitInfo wi{XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO};
            wi.timeout = XR_INFINITE_DURATION;
            CHECK(xrWaitSwapchainImage(chain, &wi));
            ok = draw(images[index]);
            if (!ok) LOG("XR ERROR draw %s", SDL_GetError());
            XrSwapchainImageReleaseInfo release{XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO};
            CHECK(xrReleaseSwapchainImage(chain, &release));
            if (ok) { end.layerCount = 1; end.layers = &layer; }
        }
        if (pending) ok = submit();
        CHECK(xrEndFrame(session, &end));
        Uint64 now = SDL_GetTicksNS();
        if (!start) start = now;
        else {
            ++frames;
            layers += end.layerCount;
            double seconds = (now - start) * 1e-9;
            if (seconds >= 2.0) {
                LOG("XR loop focused=%d frames=%u quads=%u elapsed=%.3f fps=%.2f", state == XR_SESSION_STATE_FOCUSED, frames, layers, seconds, layers / seconds);
                start = now;
                frames = layers = 0;
            }
        }
        return ok;
    }

    void close() {
        if (!gpu) return;
        SDL_WaitForGPUIdle(gpu);
        if (images) SDL_DestroyGPUXRSwapchain(gpu, chain, images);
        if (space) xrDestroySpace(space);
        if (session) xrDestroySession(session);
        SDL_DestroyGPUDevice(gpu);
        if (instance) xrDestroyInstance(instance);
        LOG("XR shutdown");
    }
};
}

static QuestSession panel;
static bool enabled;

void QuestEnablePanel() {
    enabled = true;
    SDL_SetHint(SDL_HINT_ANDROID_BLOCK_ON_PAUSE, "0");
    LOG("XR panel enabled");
}

bool QuestPanelEnabled() { return enabled; }

SDL_GPUDevice *QuestCreateDevice() {
    panel = QuestSession{};
    if (panel.init()) return panel.gpu;
    panel.close();
    return nullptr;
}

void QuestShutdown() {
    panel.close();
    enabled = false;
}

bool QuestPresent(SDL_GPUCommandBuffer *cmd, SDL_GPUTexture *frame, Uint32 w, Uint32 h) {
    if (!panel.source) LOG("XR engine source %ux%u", w, h);
    panel.pending = cmd;
    panel.source = frame;
    panel.srcW = w;
    panel.srcH = h;
    bool ok = panel.poll() && !panel.done;
    if (ok && panel.running) ok = panel.frame();
    else SDL_Delay(10);
    if (panel.pending && !panel.submit()) ok = false;
    return ok;
}

int QuestBootstrap() {
    LOG("XR bootstrap only");
    SDL_SetHint(SDL_HINT_ANDROID_BLOCK_ON_PAUSE, "0");
    if (!SDL_Init(SDL_INIT_VIDEO)) { LOG("XR ERROR SDL %s", SDL_GetError()); return 4; }
    QuestSession xr;
    bool ok = xr.init();
    while (ok && !xr.done) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) if (e.type == SDL_EVENT_QUIT) xr.done = true;
        if (xr.done) break;
        ok = xr.poll();
        if (ok && !xr.done && xr.running) ok = xr.frame();
        else SDL_Delay(10);
    }
    xr.close();
    SDL_Quit();
    return ok ? 0 : 4;
}
