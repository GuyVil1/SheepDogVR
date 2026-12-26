#include <SDL3/SDL.h>

#include "vr.h"
#include "../include/sdw_enums.h"
#include "../platform/platform.h"
#include "../platform/options.h"
#include "../objects/camera.h"

/* The native FPS controller owns first-person yaw. The historical Wolf state
 * machine continues to own speed, gravity, collision and animation state. */
static float s_fpsYaw;
static float s_fpsYawVelocity;
static int s_fpsInitialized;
static int s_fpsRightLatched;
static int s_fpsRecenterHeld;
static int s_fpsScene;
static int s_fpsSnapMode = -1;
static bool s_fpsWaitForNeutral;

static float FpsSetting(const char *name, float fallback)
{
    const char *value = SDL_getenv(name);
    return value && value[0] ? (float)SDL_atof(value) : fallback;
}

extern "C" void VR_NativeFpsResetForScene(int scene)
{
    VR_EndSamCaptureTv();
    s_fpsScene = scene;
    /* A scene load creates a new Wolf instance with an authoritative historical
     * facing. Re-read it on the next simulation frame instead of carrying the
     * previous level's FPS yaw across the transition. */
    s_fpsInitialized = 0;
    s_fpsYawVelocity = 0.0f;
    s_fpsRightLatched = 0;
}

extern "C" void VR_NativeFpsSyncToWolf(void)
{
    float historicalYaw = 0.0f;
    if (VR_GetWolfYaw(&historicalYaw)) {
        s_fpsYaw = historicalYaw * (2.0f * 3.14159265358979323846f / 4096.0f);
        s_fpsYawVelocity = 0.0f;
        s_fpsInitialized = 1;
    } else {
        s_fpsInitialized = 0;
    }
    s_fpsRightLatched = 0;
}

extern "C" void VR_NativeFpsResumeAfterCinematic(void)
{
    float historicalYaw = 0.0f;
    const float pi = 3.14159265358979323846f;
    const int haveWolfYaw = VR_GetWolfYaw(&historicalYaw);
    const float preservedYaw = s_fpsYaw;

    /* The scripted camera may legitimately leave Wolf::rot.y at a different
     * historical heading. The FPS rig and body were already sharing
     * s_fpsYaw before Cine started; replacing it here creates a discontinuity
     * at Cine::Stop(). Keep the authoritative player yaw and only clear input
     * inertia. The next simulation boundary writes this same yaw back to the
     * historical Wolf state. */
    s_fpsYawVelocity = 0.0f;
    s_fpsRightLatched = 0;
    s_fpsInitialized = 1;

    if (SDL_getenv("SDW_VR_CINEMATIC_TRACE") && SDL_getenv("SDW_VR_CINEMATIC_TRACE")[0] == '1')
        Platform_Log("SheepDogVR cinematic resume: fpsYawPreserved=%.2fdeg wolfYawRaw=%d wolfYaw=%.2fdeg delta=%.2fdeg",
                     (double)(preservedYaw * 180.0f / pi), haveWolfYaw ? (int)historicalYaw : 0,
                     haveWolfYaw ? (double)(historicalYaw * 360.0f / 4096.0f) : 0.0,
                     haveWolfYaw ? (double)(preservedYaw * 180.0f / pi - historicalYaw * 360.0f / 4096.0f) : 0.0);
}

extern "C" void VR_NativeFpsUpdate(float dt)
{
    int axes[5] = {0};
    unsigned char buttons[12] = {0};
    const float pi = 3.14159265358979323846f;
    const float deadzone = SDL_max(0.0f, SDL_min(0.95f, (Options_Polish() ? Options_Extra(VX_DEAD)/100.f : FpsSetting("SDW_VR_FIRSTPERSON_DEADZONE", 0.15f))));
    const float turnAccel = (Options_Polish() ? (float)Options_Extra(VX_ACCEL) : FpsSetting("SDW_VR_FIRSTPERSON_TURN_ACCEL_DEG_PER_SEC2", 360.0f)) * pi / 180.0f;
    const float turnSpeed = (Options_Polish() ? (float)Options_Extra(VX_SPEED) : FpsSetting("SDW_VR_FIRSTPERSON_TURN_DEG_PER_SEC", 100.0f)) * pi / 180.0f;
    const VrPlayerOptions *preferences = Options_VrMenuEnabled() ? Options_VrPreferences() : nullptr;
    const float yawStep = (preferences ? preferences->snapDegrees : FpsSetting("SDW_VR_SNAP_DEGREES", 30.0f)) *
                          pi / 180.0f;

    dt = SDL_max(0.0f, SDL_min(0.1f, dt));
    if (!s_fpsInitialized) {
        const char *configuredYaw = SDL_getenv("SDW_VR_FIRSTPERSON_INITIAL_YAW_DEG");
        float historicalYaw = 0.0f;
        const int sceneCameraReference = s_fpsScene == SCENE_WHEEL || s_fpsScene == SCENE_INTRO;
        const char *referenceSource = "default";
        /* Wolf::PostLoadInit has already restored the scene's original facing
         * before the main loop reaches this function. That is the body-space
         * reference used by the validated native rig (cameraYaw = bodyYaw+pi). */
        if (configuredYaw && configuredYaw[0])
            s_fpsYaw = FpsSetting("SDW_VR_FIRSTPERSON_INITIAL_YAW_DEG", 0.0f) * pi / 180.0f;
        else if (sceneCameraReference && Camera_GetSceneReferenceYaw(&s_fpsYaw)) {
            referenceSource = "scene-camera";
        } else if (VR_GetWolfYaw(&historicalYaw)) {
            s_fpsYaw = historicalYaw * (2.0f * pi / 4096.0f);
            referenceSource = "wolf";
        } else if (Camera_GetSceneReferenceYaw(&s_fpsYaw)) {
            /* Wheel and the opening scene can be active before Ralph exists.
             * Use the scene camera's heading as the reference instead of
             * assuming a universal zero or 180-degree correction. */
            referenceSource = "camera";
        } else {
            s_fpsYaw = 0.0f;
        }
        s_fpsYawVelocity = 0.0f;
        s_fpsInitialized = 1;
        Platform_Log("SheepDogVR FPS scene reference: scene=%d source=%s yaw=%.2fdeg",
                     s_fpsScene, referenceSource,
                     (double)(s_fpsYaw * 180.0f / pi));
    }
    if (!Platform_ReadJoystick(axes, buttons, 12))
        return;

    const char *turnMode = SDL_getenv("SDW_VR_FIRSTPERSON_TURN_MODE");
    const bool snap = preferences ? preferences->snapTurn != 0 : turnMode && SDL_strcmp(turnMode, "snap") == 0;
    const char *invertTurn = SDL_getenv("SDW_VR_FIRSTPERSON_INVERT_TURN");
    const float turnSign = (Options_Polish() ? Options_Extra(VX_INVERT) : (invertTurn && invertTurn[0] == '1')) ? -1.0f : 1.0f;
    float rightX = SDL_max(-1.0f, SDL_min(1.0f, (float)axes[3] / 65535.0f));
    if (preferences && s_fpsSnapMode >= 0 && s_fpsSnapMode != snap) {
        s_fpsWaitForNeutral = true;
        s_fpsYawVelocity = 0.0f;
    }
    s_fpsSnapMode = snap;
    if (s_fpsWaitForNeutral) {
        s_fpsWaitForNeutral = SDL_fabsf(rightX) > deadzone;
        rightX = 0.0f;
    }
    float targetVelocity = 0.0f;
    if (SDL_fabsf(rightX) > deadzone) {
        if (snap) {
            if (!s_fpsRightLatched)
                s_fpsYaw += turnSign * (rightX > 0.0f ? yawStep : -yawStep);
            s_fpsRightLatched = 1;
        } else {
            const float magnitude = (SDL_fabsf(rightX) - deadzone) / (1.0f - deadzone);
            targetVelocity = turnSign * (rightX > 0.0f ? 1.0f : -1.0f) * magnitude * turnSpeed;
        }
    } else {
        s_fpsRightLatched = 0;
    }
    if (snap) {
        s_fpsYawVelocity = 0.0f;
    } else {
        const float step = turnAccel * dt;
        const float delta = targetVelocity - s_fpsYawVelocity;
        s_fpsYawVelocity += SDL_max(-step, SDL_min(step, delta));
        s_fpsYaw += s_fpsYawVelocity * dt;
        if (SDL_fabsf(rightX) <= deadzone)
            s_fpsYawVelocity *= SDL_max(0.0f, 1.0f - 12.0f * dt);
    }
    const char *recenter = SDL_getenv("SDW_VR_FIRSTPERSON_RECENTER_BUTTON");
    const int recenterButton = recenter ? SDL_atoi(recenter) : -1;
    if (recenterButton >= 0 && recenterButton < 12 && buttons[recenterButton] && !s_fpsRecenterHeld) {
        s_fpsYaw = FpsSetting("SDW_VR_FIRSTPERSON_INITIAL_YAW_DEG", 0.0f) * pi / 180.0f;
        s_fpsYawVelocity = 0.0f;
    }
    s_fpsRecenterHeld = recenterButton >= 0 && recenterButton < 12 ? buttons[recenterButton] != 0 : 0;

    if (SDL_getenv("SDW_VR_FPS_CONTROLLER_TRACE") && SDL_getenv("SDW_VR_FPS_CONTROLLER_TRACE")[0] == '1') {
        static unsigned traceFrame;
        if ((traceFrame++ % 60) == 0)
            Platform_Log("SheepDogVR FPS controller: rawLeft=(%d,%d) rawRightX=%d yaw=%.2f velocity=%.2f mode=%s",
                         axes[0], axes[1], axes[3], (double)(s_fpsYaw * 180.0f / pi),
                         (double)(s_fpsYawVelocity * 180.0f / pi), snap ? "snap" : "smooth");
    }
}

extern "C" float VR_NativeFpsGetYaw(void)
{
    return s_fpsYaw;
}

extern "C" int VR_NativeFpsGetScene(void)
{
    return s_fpsScene;
}

extern "C" void VR_NativeFpsBeginFrame(void)
{
    if (!VR_IsFirstPersonActive() || VR_IsSamCaptureTvActive() || VR_IsMapMenuActive())
        return;

    static Uint64 lastTicks;
    const Uint64 now = SDL_GetTicksNS();
    float dt = lastTicks ? (float)(now - lastTicks) / 1000000000.0f : 1.0f / 72.0f;
    lastTicks = now;
    VR_NativeFpsUpdate(dt);
}
