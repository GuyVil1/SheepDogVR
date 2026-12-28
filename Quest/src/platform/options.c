/* The game's start-up options (options.h). */
#include "options.h"
#include "save_store.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define OPT_REG_SZ 1 /* the registry's string type, which the save store keeps */

GameOptions g_options;

#ifdef SDW_ENABLE_VR
#include <SDL3/SDL.h>

static VrPlayerOptions vrPreferences;
static int vrActiveResolution;
static int vrActiveHd;
static int vrHdAvailable;
static int vrSam = -1;
static const char *vrHdRoot;
#ifdef SDW_QUEST_GAMEPLAY
#define VR_PLAYER_KEY "PlayerQ007"
static int vrMsaa = 4;

int Options_VrMsaa(void) { return vrMsaa; }

int Options_VrSaveMsaa(int samples)
{
    if (samples != 0 && samples != 2 && samples != 4)
        return 0;
    SaveKey *key = Save_OpenKey("VrOptions");
    if (!key)
        return 0;
    const int ok = Save_SetValue(key, "WorldMsaa", 4, &samples, sizeof(samples)) == SAVE_OK;
    Save_CloseKey(key);
    if (ok)
        vrMsaa = samples;
    return ok;
}
#else
#define VR_PLAYER_KEY "PlayerV1"
#endif

static int EnvIsOne(const char *name)
{
    const char *value = getenv(name);
    return value && strcmp(value, "1") == 0;
}

static int enhanced, fullUI, dialogues;
// A separate value preserves the exact PCPolishV1 array used by earlier builds.
static int tvSpatial = 1, tvOverride = -1;
int Options_TvSpatial(void) { return tvOverride >= 0 ? tvOverride : tvSpatial; }
int Options_TvForced(void) { return tvOverride >= 0; }

int Options_SaveTvSpatial(int spatial)
{
    if (spatial != 0 && spatial != 1) return 0;
    SaveKey *key = Save_OpenKey("VrOptions");
    if (!key) return 0;
    int ok = Save_SetValue(key, "TvSpatialV1", 3, &spatial, sizeof(spatial)) == SAVE_OK;
    Save_CloseKey(key);
    if (ok) tvSpatial = spatial;
    return ok;
}

// Independent preference, compatible with the original PlayerV1 record.
static int toonCamera;
int Options_ToonCamera(void) { return toonCamera; }
int Options_SaveToonCamera(int toon)
{
    if (toon != 0 && toon != 1) return 0;
    SaveKey *key = Save_OpenKey("VrOptions");
    if (!key) return 0;
    int ok = Save_SetValue(key, "ToonCameraV1", 3, &toon, sizeof(toon)) == SAVE_OK;
    Save_CloseKey(key);
    if (ok) toonCamera = toon;
    return ok;
}

static int extra[VX_COUNT];
const VrLimit vrLimits[VX_COUNT] = {
    {0,1,1,0}, {0,3,1,3}, {0,1,1,0}, // gameplay soundtrack (original by default)
    {30,240,10,100}, {60,900,30,360}, {0,1,1,0}, {0,1,1,0}, {0,40,1,15},
    {80,120,5,100}, {145,225,5,175}, {-25,25,5,0},
    {75,125,5,100}, {150,250,5,180}, {-30,30,5,0},
    {0,1,1,0}, {100,200,5,150}, {15,100,5,50}
};
int Options_Polish(void) { return enhanced; }
int Options_FullUI(void) { return fullUI; }
int Options_Dialogue(void) { return dialogues; }
int Options_Extra(int i) { return extra[i]; }
int Options_MirrorWidth(void)
{
    static const int widths[] = {320,640,960,1280};
    return widths[extra[VX_SIZE]];
}
static int checked(int i, int v)
{
    const VrLimit *l = &vrLimits[i];
    return v >= l->low && v <= l->high && (v-l->low)%l->step == 0 ? v : l->initial;
}
int Options_SaveExtra(int first, int end, int value)
{
    int next[VX_COUNT];
    if (first < 0 || first >= end || end > VX_COUNT) return 0;
    SDL_memcpy(next, extra, sizeof(next));
    for (int i=first; i<end; ++i)
        next[i] = end-first == 1 ? checked(i,value) : vrLimits[i].initial;
    SaveKey *key = Save_OpenKey("VrOptions");
    if (!key) return 0;
    int ok = Save_SetValue(key, "PCPolishV1", 3, next, sizeof(next)) == SAVE_OK;
    Save_CloseKey(key);
    if (ok) SDL_memcpy(extra, next, sizeof(extra));
    return ok;
}

int Options_VrMenuEnabled(void)
{
    const char *value = getenv("SDW_VR_OPTIONS_MENU");
    return g_options.vr && (!value || strcmp(value, "0") != 0);
}

void Options_VrInit(void)
{
    enhanced = g_options.vr && EnvIsOne("SDW_VR_OPTIONS_POLISH");
    fullUI = g_options.vr && EnvIsOne("SDW_VR_UI_POLISH_FULL");
    dialogues = g_options.vr && EnvIsOne("SDW_VR_DIALOGUE_PANEL_FIX");
    for (int i=0; i<VX_COUNT; ++i) extra[i] = vrLimits[i].initial;
    const char *walk = getenv("SDW_VR_WALK_BOB");
    const char *meters = getenv("SDW_VR_WALK_BOB_METERS");
    const char *turn = getenv("SDW_VR_FIRSTPERSON_TURN_MODE");
    const char *angle = getenv("SDW_VR_SNAP_DEGREES");
    const char *scale = getenv("SDW_VR_SCALE");
    const double walkMeters = meters ? atof(meters) : 0.008;
    const double scaleRatio = scale ? atof(scale) : 0.75;
    vrPreferences = (VrPlayerOptions){
        !walk || strcmp(walk, "1") == 0,
        walkMeters >= 0.0 && walkMeters <= 0.025 ? (int)(walkMeters * 1000.0 + 0.5) : 8,
        turn && strcmp(turn, "snap") == 0,
        angle ? atoi(angle) : 30,
        scaleRatio >= 0.5 && scaleRatio <= 1.0 ? (int)(scaleRatio * 100.0 + 0.5) : 75,
        0
    };
    SaveKey *key = Save_OpenKey("VrOptions");
    tvSpatial = 1;
    toonCamera = enhanced;
    const char *forced = getenv("SDW_VR_TV_SPATIAL_ANCHOR");
    tvOverride = forced && !strcmp(forced,"0") ? 0 : forced && !strcmp(forced,"1") ? 1 : -1;
    if (key) {
        int value;
        unsigned kind=0, len=sizeof(value);
        if (Save_QueryValue(key,"TvSpatialV1",&kind,&value,&len)==SAVE_OK &&
            kind==3 && len==sizeof(value) && (value==0 || value==1))
            tvSpatial=value;
        len=sizeof(value);
        if (enhanced && Save_QueryValue(key,"ToonCameraV1",&kind,&value,&len)==SAVE_OK &&
            kind==3 && len==sizeof(value) && (value==0 || value==1))
            toonCamera=value;
    }
    if (enhanced) {
        unsigned kind=0, len=sizeof(extra);
        int loaded[VX_COUNT];
        if (key && Save_QueryValue(key,"PCPolishV1",&kind,loaded,&len)==SAVE_OK &&
            kind==3 && len==sizeof(loaded))
            for (int i=0; i<VX_COUNT; ++i) extra[i]=checked(i,loaded[i]);
        // Explicit test-only overrides are isolated from the launch profile.
        if (getenv("SDW_SAVE_DIR") && getenv("SDW_VR_TEST_MIRROR"))
            extra[VX_MIRROR] = EnvIsOne("SDW_VR_TEST_MIRROR");
    }
    VrPlayerOptions saved;
    unsigned type = 0, size = sizeof(saved);
    if (key && Save_QueryValue(key, VR_PLAYER_KEY, &type, &saved, &size) == SAVE_OK &&
        type == 3 && size == sizeof(saved))
        vrPreferences = saved;
#ifdef SDW_QUEST_GAMEPLAY
    else if (key) {
        // Keep the original profile intact for rollback. Inherit all but its scale.
        size = sizeof(saved);
        if (Save_QueryValue(key, "PlayerV1", &type, &saved, &size) == SAVE_OK &&
            type == 3 && size == sizeof(saved)) {
            saved.resolutionPercent = vrPreferences.resolutionPercent;
            vrPreferences = saved;
        }
    }
#endif
#ifdef SDW_QUEST_GAMEPLAY
    // Independent value keeps the Q007 resolution and the old player record intact.
    int samples = 4;
    size = sizeof(samples);
    if (key && Save_QueryValue(key, "WorldMsaa", &type, &samples, &size) == SAVE_OK &&
        type == 4 && size == sizeof(samples) && (samples == 0 || samples == 2 || samples == 4))
        vrMsaa = samples;
    else
        vrMsaa = 4;
    const char *testMsaa = SDL_getenv("SDW_QUEST_TEST_MSAA");
    if (testMsaa && SDL_getenv("SDW_SAVE_DIR"))
        vrMsaa = SDL_atoi(testMsaa);
#endif
    if (key)
        Save_CloseKey(key);
    vrPreferences.walkBob = vrPreferences.walkBob != 0;
    vrPreferences.walkBobMm = SDL_clamp(vrPreferences.walkBobMm, 0, 25);
    vrPreferences.snapTurn = vrPreferences.snapTurn != 0;
    if (vrPreferences.snapDegrees != 15 && vrPreferences.snapDegrees != 30 &&
        vrPreferences.snapDegrees != 45 && vrPreferences.snapDegrees != 60)
        vrPreferences.snapDegrees = 30;
    vrPreferences.resolutionPercent = SDL_clamp(vrPreferences.resolutionPercent, 50, 100);
    vrPreferences.hdTextures = vrPreferences.hdTextures != 0;
    if (enhanced) vrPreferences.resolutionPercent -= vrPreferences.resolutionPercent % 5;
    vrActiveResolution = vrPreferences.resolutionPercent;
    vrHdAvailable = 0;
    vrHdRoot = getenv("SDW_VR_HD_PACK_DIR");
    if (vrHdRoot && *vrHdRoot) {
        SDL_PathInfo info;
        char path[1024];
        const int length = SDL_snprintf(path, sizeof(path), "%s/retexture", vrHdRoot);
        vrHdAvailable = length > 0 && length < (int)sizeof(path) &&
                        SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_DIRECTORY;
    }
    const char *textureQuality = getenv("SDW_VR_INITIAL_TEXTURE_QUALITY");
    if (textureQuality && (strcmp(textureQuality, "0") == 0 ||
                           (strcmp(textureQuality, "1") == 0 && vrHdAvailable))) {
        VrPlayerOptions requested = vrPreferences;
        requested.hdTextures = textureQuality[0] == '1';
        if (!Options_VrSavePreferences(&requested))
            SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "SheepDogVR VR: could not save the requested texture quality");
    }
    vrActiveHd = vrPreferences.hdTextures && vrHdAvailable;
#ifdef SDW_QUEST_GAMEPLAY
    SDL_Log("Q008 HD available=%d selected=%d active=%d", vrHdAvailable, vrPreferences.hdTextures, vrActiveHd);
#endif
    if (vrPreferences.hdTextures && !vrActiveHd)
        SDL_Log("SheepDogVR VR: HD pack unavailable; using original textures");
    vrSam = EnvIsOne("SDW_VR_CHEAT_SAM_NEUTRALIZED");
}

const VrPlayerOptions *Options_VrPreferences(void) { return &vrPreferences; }
int Options_VrActiveResolution(void) { return vrActiveResolution; }
int Options_VrActiveHd(void) { return vrActiveHd; }
int Options_VrHdAvailable(void) { return vrHdAvailable; }
const char *Options_VrHdRoot(void) { return vrHdRoot; }

int Options_VrSavePreferences(const VrPlayerOptions *preferences)
{
    SaveKey *key = Save_OpenKey("VrOptions");
    if (!key)
        return 0;
    const int ok = Save_SetValue(key, VR_PLAYER_KEY, 3, preferences, sizeof(*preferences)) == SAVE_OK;
    Save_CloseKey(key);
    if (ok)
        vrPreferences = *preferences;
    return ok;
}

void Options_VrSetSamNeutralized(int enabled) { vrSam = enabled != 0; }
#endif

int Options_VrSamNeutralized(void)
{
#ifdef SDW_ENABLE_VR
    return g_options.vr && (vrSam < 0 ? EnvIsOne("SDW_VR_CHEAT_SAM_NEUTRALIZED") : vrSam);
#else
    return 0;
#endif
}

void Options_SetDefaults(GameOptions *o)
{
    memset(o, 0, sizeof(*o));
    o->width = 1920;
    o->height = 1080;
    o->renderScale = 100;
    o->msaa = 0;
    o->fpsLimit = 300;
    o->vsync = 1;
    o->fullscreen = 0;
    o->controller = OPTIONS_CONTROLLER_KEYBOARD;
    o->startLevel = -1;
    o->exeDir[0] = 0;
    o->checkUpdates = 1;
}

static int Options_ReadString(SaveKey *key, const char *name, char *out, unsigned outSize)
{
    unsigned type = 0, size = outSize - 1;
    if (Save_QueryValue(key, name, &type, out, &size) != SAVE_OK || type != OPT_REG_SZ)
        return 0;
    out[size < outSize ? size : outSize - 1] = 0;
    return 1;
}

static void Options_ReadInt(SaveKey *key, const char *name, int *out)
{
    char text[32];
    if (Options_ReadString(key, name, text, sizeof(text)))
        *out = atoi(text);
}

void Options_LoadSaved(GameOptions *o)
{
    SaveKey *key;
    if (!Save_KeyExists("") || !(key = Save_OpenKey("")))
        return;
    Options_ReadString(key, "Renderer", o->renderer, sizeof(o->renderer));
    Options_ReadInt(key, "Width", &o->width);
    Options_ReadInt(key, "Height", &o->height);
    Options_ReadInt(key, "RenderScale", &o->renderScale);
    Options_ReadInt(key, "Msaa", &o->msaa);
    Options_ReadInt(key, "FpsLimit", &o->fpsLimit);
    Options_ReadInt(key, "VSync", &o->vsync);
    Options_ReadInt(key, "Fullscreen", &o->fullscreen);
    Options_ReadInt(key, "Controller", &o->controller);
    Options_ReadInt(key, "StartLevel", &o->startLevel);
    Options_ReadString(key, "GameDir", o->exeDir, sizeof(o->exeDir));
    Options_ReadInt(key, "CheckUpdates", &o->checkUpdates);
    Save_CloseKey(key);
}

static void Options_WriteString(SaveKey *key, const char *name, const char *value)
{
    Save_SetValue(key, name, OPT_REG_SZ, value, (unsigned)strlen(value) + 1);
}

static void Options_WriteInt(SaveKey *key, const char *name, int value)
{
    char text[32];
    snprintf(text, sizeof(text), "%d", value);
    Options_WriteString(key, name, text);
}

void Options_Save(const GameOptions *o)
{
    SaveKey *key = Save_OpenKey("");
    if (!key)
        return;
    Options_WriteString(key, "Renderer", o->renderer);
    Options_WriteInt(key, "Width", o->width);
    Options_WriteInt(key, "Height", o->height);
    Options_WriteInt(key, "RenderScale", o->renderScale);
    Options_WriteInt(key, "Msaa", o->msaa);
    Options_WriteInt(key, "FpsLimit", o->fpsLimit);
    Options_WriteInt(key, "VSync", o->vsync);
    Options_WriteInt(key, "Fullscreen", o->fullscreen);
    Options_WriteInt(key, "Controller", o->controller);
    Options_WriteInt(key, "StartLevel", o->startLevel);
    Options_WriteString(key, "GameDir", o->exeDir);
    Options_WriteInt(key, "CheckUpdates", o->checkUpdates);
    Save_CloseKey(key);
}

void Options_SaveFrameSettings(int fpsLimit, int vsync)
{
    SaveKey *key = Save_OpenKey("");
    if (!key)
        return;
    Options_WriteInt(key, "FpsLimit", fpsLimit);
    Options_WriteInt(key, "VSync", vsync);
    Save_CloseKey(key);
}

void Options_SaveRenderSettings(int renderScale, int msaa)
{
    SaveKey *key = Save_OpenKey("");
    if (!key)
        return;
    Options_WriteInt(key, "RenderScale", renderScale);
    Options_WriteInt(key, "Msaa", msaa);
    Save_CloseKey(key);
}

void Options_SaveCheckUpdates(int on)
{
    SaveKey *key = Save_OpenKey("");
    if (!key)
        return;
    Options_WriteInt(key, "CheckUpdates", on);
    Save_CloseKey(key);
}

/* the value of "--name=value" / "-name=value", or 0 when arg is not that option */
static const char *Options_Value(const char *arg, const char *name)
{
    size_t len = strlen(name);
    if (arg[0] != '-')
        return 0;
    arg += arg[1] == '-' ? 2 : 1;
    if (strncmp(arg, name, len) != 0 || arg[len] != '=')
        return 0;
    return arg + len + 1;
}

static int Options_Flag(const char *arg, const char *name)
{
    if (arg[0] != '-')
        return 0;
    arg += arg[1] == '-' ? 2 : 1;
    return strcmp(arg, name) == 0;
}

void Options_ParseArgs(GameOptions *o, int argc, char **argv)
{
    int i;
    const char *v;
    for (i = 1; i < argc; i++) {
        const char *a = argv[i];
        if ((v = Options_Value(a, "renderer")) != 0) {
            strncpy(o->renderer, v, sizeof(o->renderer) - 1);
            o->renderer[sizeof(o->renderer) - 1] = 0;

        } else if ((v = Options_Value(a, "game-dir")) != 0) {
            strncpy(o->exeDir, v, sizeof(o->exeDir) - 1);
            o->exeDir[sizeof(o->exeDir) - 1] = 0;
        } else if ((v = Options_Value(a, "width")) != 0 && atoi(v) > 0) {
            o->width = atoi(v);
        } else if ((v = Options_Value(a, "height")) != 0 && atoi(v) > 0) {
            o->height = atoi(v);
        } else if ((v = Options_Value(a, "scale")) != 0 && atoi(v) > 0) {
            o->renderScale = atoi(v);
        } else if ((v = Options_Value(a, "msaa")) != 0) {
            o->msaa = atoi(v);
        } else if (Options_Flag(a, "fullscreen")) {
            o->fullscreen = 1;
        } else if (Options_Flag(a, "windowed")) {
            o->fullscreen = 0;
        } else if ((v = Options_Value(a, "controller")) != 0) {
            o->controller = strcmp(v, "keyboard") == 0 ? OPTIONS_CONTROLLER_KEYBOARD : atoi(v);
        } else if ((v = Options_Value(a, "level")) != 0) {
            o->startLevel = atoi(v);
        } else if (Options_Flag(a, "vr")) {
            o->vr = 1;
        }
    }
}

int Options_ToArgs(const GameOptions *o, char buf[][OPTIONS_ARG_SIZE], int max)
{
    int n = 0;
    if (o->renderer[0] && n < max)
        snprintf(buf[n++], OPTIONS_ARG_SIZE, "--renderer=%s", o->renderer);
    if (n < max)
        snprintf(buf[n++], OPTIONS_ARG_SIZE, "--width=%d", o->width);
    if (n < max)
        snprintf(buf[n++], OPTIONS_ARG_SIZE, "--height=%d", o->height);
    if (n < max)
        snprintf(buf[n++], OPTIONS_ARG_SIZE, "--scale=%d", o->renderScale);
    if (n < max)
        snprintf(buf[n++], OPTIONS_ARG_SIZE, "--msaa=%d", o->msaa);
    if (n < max)
        snprintf(buf[n++], OPTIONS_ARG_SIZE, "%s", o->fullscreen ? "--fullscreen" : "--windowed");
    if (n < max) {
        if (o->controller == OPTIONS_CONTROLLER_KEYBOARD)
            snprintf(buf[n++], OPTIONS_ARG_SIZE, "--controller=keyboard");
        else
            snprintf(buf[n++], OPTIONS_ARG_SIZE, "--controller=%d", o->controller);
    }
    if (o->exeDir[0] && n < max)
        snprintf(buf[n++], OPTIONS_ARG_SIZE, "--game-dir=%s", o->exeDir);
    if (o->startLevel != -1 && n < max)
        snprintf(buf[n++], OPTIONS_ARG_SIZE, "--level=%d", o->startLevel);
    return n;
}
