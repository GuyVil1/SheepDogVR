/* The game's window and events with SDL3 (platform.h). */
#include <SDL3/SDL.h>
#ifdef __ANDROID__
#include <android/log.h>
#include <cstdlib>
#ifdef SDW_QUEST_XR
#include "quest_xr.h"
#ifdef SDW_QUEST_GAMEPLAY
#include "quest_gameplay.h"
#include "options.h"
#endif
#endif
#endif
#include <SDL3/SDL_main.h> /* main() below is the entry point on every platform (SDL provides WinMain on Windows) */

#include "platform.h"
#include "save_store.h"
#include "app_icon.h"
#include "../render/perf_overlay.h"
#include "../render/render_device.h"
#ifdef SDW_ENABLE_VR
#include "../vr/vr.h"
#endif
#ifdef SDW_ENABLE_VR
#include "../vr/vr.h"
#endif

#ifdef _WIN32
#include <direct.h>
#define Platform_ChangeDir _chdir
#else
#include <unistd.h>
#define Platform_ChangeDir chdir
#endif

int Game_Main(int argc, char **argv); /* src/app/app_main.cpp */

static SDL_Window *s_window;
static unsigned s_flags;
static int s_wheel; /* the mouse wheel since the last Platform_ReadMouse */

/* Rewooled: the mouse cursor hides after it has not moved for 3 seconds (as over a playing video), and shows again as
 * soon as the mouse moves or a button is pressed. */
#define CURSOR_IDLE_MS 3000
static Uint64 s_cursorActiveMs; /* when the mouse last moved or was clicked, or the cursor was last shown */
static int s_cursorIdleHidden;  /* the cursor is hidden by this timer (not by the game) */

static void CursorActivity()
{
    s_cursorActiveMs = SDL_GetTicks();
    if (s_cursorIdleHidden) {
        s_cursorIdleHidden = 0;
        SDL_ShowCursor();
    }
}

/* called after the events of every poll: hides the cursor once it has been visible and still for CURSOR_IDLE_MS */
static void CursorIdleUpdate()
{
    static int wasVisible = 0;
    int visible = SDL_CursorVisible();
    Uint64 now = SDL_GetTicks();

    if (visible && !wasVisible)
        s_cursorActiveMs = now; /* it has just been shown (by the game, or by CursorActivity): the time starts now */
    wasVisible = visible;
    if (visible && now - s_cursorActiveMs >= CURSOR_IDLE_MS) {
        SDL_HideCursor();
        s_cursorIdleHidden = 1;
        wasVisible = 0;
    }
}
static SDL_Gamepad *s_gamepad; /* the controller the game reads (Platform_ReadJoystick) */
static SDL_Joystick *s_joystick; /* fallback for HID controllers without an SDL Gamepad mapping */

/* SDL's log, also written to SheepD3D.log in the save folder (save_store.h), started afresh every run: on Windows the
 * game has no console, so the file is the only place a player can find SDL's errors. */
static SDL_IOStream *s_logFile;
static SDL_IOStream *s_diagnosticFile;
static SDL_LogOutputFunction s_logDefault;
static void *s_logDefaultData;

static void SDLCALL Platform_LogOutput(void *userdata, int category, SDL_LogPriority priority, const char *message)
{
    (void)userdata;
    if (s_logFile) {
        SDL_IOprintf(s_logFile, "%s\n", message);
        SDL_FlushIO(s_logFile);
    }
    if (s_diagnosticFile) {
        SDL_IOprintf(s_diagnosticFile, "%s\n", message);
    }
    s_logDefault(s_logDefaultData, category, priority, message);
}

static void Platform_OpenLog()
{
    char path[1024];
    const char *dir = Save_Dir();
    SDL_CreateDirectory(dir);
    SDL_snprintf(path, sizeof(path), "%s/SheepD3D.log", dir);
    s_logFile = SDL_IOFromFile(path, "w");
    const char *diagnostic = SDL_getenv("SDW_DIAGNOSTIC_LOG");
    if (diagnostic && diagnostic[0] == '1') {
        const char *diagnosticDir = SDL_getenv("SDW_DIAGNOSTIC_DIR");
        if (!diagnosticDir || !diagnosticDir[0]) diagnosticDir = dir;
        SDL_CreateDirectory(diagnosticDir);
        SDL_snprintf(path, sizeof(path), "%s/SheepDogVR-diagnostic-%llu.log", diagnosticDir,
                     (unsigned long long)SDL_GetTicksNS());
        s_diagnosticFile = SDL_IOFromFile(path, "w");
        if (s_diagnosticFile)
            SDL_Log("SheepDogVR diagnostic log: %s", path);
        else
            SDL_Log("SheepDogVR diagnostic log unavailable: %s", path);
    }
    SDL_GetLogOutputFunction(&s_logDefault, &s_logDefaultData);
    SDL_SetLogOutputFunction(Platform_LogOutput, 0);
}

int Platform_Init(const char *className, int iconResource)
{
    char icon[16];
    Platform_OpenLog();
    /* the original's window is not DPI aware: Windows scales it */
    SDL_SetHint("SDL_WINDOWS_DPI_AWARENESS", "unaware");
#ifdef SDW_ENABLE_VR
    /* OpenXR sessions and OBS can keep the VR window unfocused. SDL must keep
     * updating the physical controller in that case. The classic build does
     * not receive this hint. */
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
#endif
#ifdef SDL_PLATFORM_WINDOWS
    SDL_snprintf(icon, sizeof(icon), "%d", iconResource);
    SDL_SetHint(SDL_HINT_WINDOWS_INTRESOURCE_ICON, icon);
    SDL_SetHint(SDL_HINT_WINDOWS_INTRESOURCE_ICON_SMALL, icon);
    SDL_RegisterApp(className, 0, 0); /* before SDL_Init, which would register "SDL_app" */
#else
    (void)className;
    (void)iconResource;
    (void)icon;
#endif
    return SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD);
}

void *Platform_CreateWindow(const char *title, int width, int height, unsigned flags)
{
    SDL_PropertiesID props = SDL_CreateProperties();
    s_flags = flags;
    SDL_SetStringProperty(props, SDL_PROP_WINDOW_CREATE_TITLE_STRING, title);
    SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_WIDTH_NUMBER, width);
    SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_HEIGHT_NUMBER, height);
    SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_X_NUMBER, SDL_WINDOWPOS_CENTERED);
    SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_Y_NUMBER, SDL_WINDOWPOS_CENTERED);
    SDL_SetBooleanProperty(props, SDL_PROP_WINDOW_CREATE_HIDDEN_BOOLEAN, true);
    SDL_SetBooleanProperty(props, SDL_PROP_WINDOW_CREATE_BORDERLESS_BOOLEAN, !(flags & PLATFORM_WINDOW_DECORATED));
    SDL_SetBooleanProperty(props, SDL_PROP_WINDOW_CREATE_RESIZABLE_BOOLEAN, (flags & PLATFORM_WINDOW_DECORATED) != 0);
    SDL_SetBooleanProperty(props, SDL_PROP_WINDOW_CREATE_VULKAN_BOOLEAN, (flags & PLATFORM_WINDOW_VULKAN) != 0);
    SDL_SetBooleanProperty(props, SDL_PROP_WINDOW_CREATE_METAL_BOOLEAN, (flags & PLATFORM_WINDOW_METAL) != 0);
    SDL_SetBooleanProperty(props, SDL_PROP_WINDOW_CREATE_FULLSCREEN_BOOLEAN, (flags & PLATFORM_WINDOW_FULLSCREEN) != 0);
    s_window = SDL_CreateWindowWithProperties(props);
    SDL_DestroyProperties(props);
    if (!s_window) {
        SDL_Log("SheepD3D: SDL_CreateWindow: %s", SDL_GetError());
        return 0;
    }
    if (SDL_strcmp(title, "SheepDogVR") == 0) {
        SDL_SetWindowMinimumSize(s_window, 320, 180);
        SDL_SetWindowMaximumSize(s_window, 1280, 720);
    }
    App_SetWindowIcon(s_window);
    /* no cursor over the game, as the original's exclusive DirectInput mouse */
    SDL_HideCursor();
#ifdef SDL_PLATFORM_WINDOWS
    return SDL_GetPointerProperty(SDL_GetWindowProperties(s_window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, 0);
#else
    return s_window;
#endif
}

SDL_Window *Platform_Window()
{
    return s_window;
}

void Platform_ShowWindow()
{
    SDL_ShowWindow(s_window);
    SDL_RaiseWindow(s_window);
}

/* what Platform_PumpEvents saw, reported by the next Platform_PollEvents */
static unsigned s_pumpedEvents;

void Platform_PumpEvents()
{
    s_pumpedEvents |= Platform_PollEvents();
}

unsigned Platform_PollEvents()
{
    SDL_Event e;
    unsigned result = s_pumpedEvents;
    s_pumpedEvents = 0;
    while (SDL_PollEvent(&e)) {
        switch (e.type) {
            case SDL_EVENT_QUIT:
            case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
                result |= PLATFORM_EVENT_QUIT;
                break;
            /* controllers plugged in and out while the game runs: with none open, the new one is; when the open one
             * goes, the first left is */
            case SDL_EVENT_GAMEPAD_ADDED:
                if (!s_gamepad && (s_gamepad = SDL_OpenGamepad(e.gdevice.which)) != 0)
                    SDL_Log("SheepD3D: controller connected: %s", SDL_GetGamepadName(s_gamepad));
                break;
            case SDL_EVENT_GAMEPAD_REMOVED:
                if (s_gamepad && SDL_GetGamepadID(s_gamepad) == e.gdevice.which) {
                    SDL_Log("SheepD3D: controller disconnected");
                    Platform_CloseJoystick();
                    if (Platform_JoystickCount() > 0)
                        Platform_OpenJoystick(0);
                }
                break;
            case SDL_EVENT_JOYSTICK_ADDED:
                if (!s_gamepad && !s_joystick && Platform_JoystickCount() > 0)
                    Platform_OpenJoystick(0);
                break;
            case SDL_EVENT_JOYSTICK_REMOVED:
                if (s_joystick && SDL_GetJoystickID(s_joystick) == e.jdevice.which) {
                    SDL_Log("SheepD3D: generic controller disconnected");
                    Platform_CloseJoystick();
                    if (Platform_JoystickCount() > 0)
                        Platform_OpenJoystick(0);
                }
                break;
            case SDL_EVENT_MOUSE_WHEEL:
                s_wheel += (int)(e.wheel.y * 120.0f); /* DirectInput's units: 120 per notch */
                CursorActivity();
                break;
            case SDL_EVENT_MOUSE_MOTION:
            case SDL_EVENT_MOUSE_BUTTON_DOWN:
            case SDL_EVENT_MOUSE_BUTTON_UP:
                CursorActivity();
                break;
            case SDL_EVENT_KEY_DOWN:
                /* full screen, for a window the renderer scales into (Direct3D 7 has its own display modes) */
                if ((s_flags & PLATFORM_WINDOW_DECORATED) && !e.key.repeat &&
                    (e.key.key == SDLK_F11 || (e.key.key == SDLK_RETURN && (e.key.mod & SDL_KMOD_ALT))))
                    SDL_SetWindowFullscreen(s_window, !(SDL_GetWindowFlags(s_window) & SDL_WINDOW_FULLSCREEN));
                /* the performance overlay (src/render/perf_overlay.h) */
                if (e.key.key == SDLK_F3 && !e.key.repeat)
                    PerfOverlay_Toggle();
                if (e.key.key == SDLK_F5 && !e.key.repeat) {
                    SDL_SetWindowRelativeMouseMode(s_window, CamDebug_Toggle() != 0);
                    s_wheel = 0;
                    float x, y;
                    SDL_GetRelativeMouseState(&x, &y); /* discard motion accumulated before the mode change */
                }
                if (e.key.key == SDLK_F6 && !e.key.repeat && g_renderDevice)
                    g_renderDevice->ToggleWireframe();
#ifdef SDW_ENABLE_VR
                if (e.key.key == SDLK_F7 && !e.key.repeat)
                    VR_GameRecenter();
#endif
                break;
        }
    }
    CursorIdleUpdate();
    return result;
}

int Platform_IsActive()
{
    return s_window && (SDL_GetWindowFlags(s_window) & SDL_WINDOW_INPUT_FOCUS) != 0;
}

void Platform_RequestQuit()
{
    SDL_Event e;
    SDL_zero(e);
    e.type = SDL_EVENT_QUIT;
    SDL_PushEvent(&e);
}

void Platform_Shutdown()
{
    Platform_CloseJoystick();
    if (s_diagnosticFile) {
        SDL_CloseIO(s_diagnosticFile);
        s_diagnosticFile = 0;
    }
    if (s_logFile) {
        SDL_CloseIO(s_logFile);
        s_logFile = 0;
    }
    if (s_window)
        SDL_DestroyWindow(s_window);
    s_window = 0;
    SDL_Quit();
}

int Platform_GetBasePath(char *out, int capacity)
{
#ifdef __ANDROID__
    // SDL_GetBasePath returns assets://, which cannot be used with chdir/fopen.
    const char *path = SDL_GetAndroidInternalStoragePath();
#else
    const char *path = SDL_GetBasePath();
#endif
    size_t len;
    if (!path || capacity <= 0) {
        if (capacity > 0)
            out[0] = 0;
        return 0;
    }
    len = SDL_strlcpy(out, path, (size_t)capacity);
    if (len >= (size_t)capacity)
        return 0;
#ifdef SDW_ANDROID_ORIGINAL
    // Keep imported data separate from options and saves in files/.
    return SDL_strlcat(out, "/original", (size_t)capacity) < (size_t)capacity;
#endif
    /* in the macOS app bundle (Rewooled.app, CMakeLists.txt) SDL answers <folder>/Rewooled.app/Contents/Resources/:
     * the game's data is next to the .app, so the base is <folder>/ */
    {
        char *bundle = SDL_strstr(out, ".app/Contents/");
        if (bundle) {
            while (bundle > out && bundle[-1] != '/')
                bundle--;
            *bundle = 0;
        }
    }
    return 1;
}

#ifndef _WIN32
extern "C" void Sdw_ResolvePath(const char *path, char *out, size_t size); /* crt_posix_compat.cpp */
#endif

int Platform_ResolvePath(const char *path, char *out, int capacity)
{
    if (!path || !out || capacity <= 0)
        return 0;
#ifdef _WIN32
    /* Windows' file systems ignore case already */
    return SDL_strlcpy(out, path, (size_t)capacity) < (size_t)capacity;
#else
    Sdw_ResolvePath(path, out, (size_t)capacity);
#ifdef SDW_ANDROID_ORIGINAL
    // SDL routes relative reads to files/ and assets:// instead of the current
    // working directory. Supply the actual absolute name after case resolution.
    if (SDL_strlen(out) + 1 >= (size_t)capacity)
        return 0;
    char *absolute = realpath(out, nullptr);
    if (!absolute)
        return 0;
    size_t length = SDL_strlcpy(out, absolute, (size_t)capacity);
    free(absolute);
    return length < (size_t)capacity;
#else
    return SDL_strlen(out) + 1 < (size_t)capacity;
#endif
#endif
}

unsigned char *Platform_LoadImageRGBA(const char *path, int *width, int *height)
{
    char resolved[4096];
    SDL_Surface *loaded, *rgba;
    unsigned char *pixels = 0;
    int row;
    if (!Platform_ResolvePath(path, resolved, sizeof(resolved)))
        return 0;
    if (!(loaded = SDL_LoadPNG(resolved)))
        return 0; /* most often: no such file, the normal case for a page without an override */
    rgba = SDL_ConvertSurface(loaded, SDL_PIXELFORMAT_RGBA32);
    SDL_DestroySurface(loaded);
    if (!rgba) {
        SDL_Log("SheepD3D: %s: %s", resolved, SDL_GetError());
        return 0;
    }
    if ((pixels = (unsigned char *)SDL_malloc((size_t)rgba->w * rgba->h * 4)) != 0) {
        for (row = 0; row < rgba->h; row++)
            SDL_memcpy(pixels + (size_t)row * rgba->w * 4, (const unsigned char *)rgba->pixels + (size_t)row * rgba->pitch,
                       (size_t)rgba->w * 4);
        *width = rgba->w;
        *height = rgba->h;
    }
    SDL_DestroySurface(rgba);
    return pixels;
}

void Platform_FreeImage(unsigned char *pixels)
{
    SDL_free(pixels);
}

int Platform_EnterBaseDir()
{
    char path[4096];
    return Platform_GetBasePath(path, sizeof(path)) && Platform_ChangeDir(path) == 0;
}

#ifdef SDW_QUEST_GAMEPLAY
unsigned long long Platform_QuestTimeNs() { return SDL_GetTicksNS(); }
#endif

void Platform_Log(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    SDL_LogMessageV(SDL_LOG_CATEGORY_APPLICATION, SDL_LOG_PRIORITY_INFO, fmt, ap);
    va_end(ap);
}

void Platform_ShowMessage(const char *title, const char *message, int isError)
{
#ifdef __ANDROID__
    // Startup errors can occur before SDL video exists. Avoid blocking on a modal dialog.
    if (!s_window || isError) {
        __android_log_print(isError ? ANDROID_LOG_ERROR : ANDROID_LOG_INFO, SDW_ANDROID_TAG,
                            "%s: %s", title ? title : "SheepDogVR", message ? message : "");
        return;
    }
#endif
    SDL_ShowSimpleMessageBox(isError ? SDL_MESSAGEBOX_ERROR : SDL_MESSAGEBOX_INFORMATION,
                             title ? title : "SheepD3D", message ? message : "", s_window);
}

unsigned Platform_LanguageId()
{
    int count = 0;
    SDL_Locale **locales = SDL_GetPreferredLocales(&count);
    unsigned result = 9;
    if (locales && count > 0 && locales[0] && locales[0]->language) {
        const char *language = locales[0]->language;
        if (SDL_strcasecmp(language, "fr") == 0)
            result = 0x0c;
        else if (SDL_strcasecmp(language, "de") == 0)
            result = 0x07;
        else if (SDL_strcasecmp(language, "nl") == 0)
            result = 0x13;
        else if (SDL_strcasecmp(language, "es") == 0)
            result = 0x0a;
        else if (SDL_strcasecmp(language, "it") == 0)
            result = 0x10;
        else if (SDL_strcasecmp(language, "pt") == 0)
            result = 0x16;
    }
    SDL_free(locales);
    return result;
}

int main(int argc, char **argv)
{
#ifdef __ANDROID__
    __android_log_print(ANDROID_LOG_INFO, SDW_ANDROID_TAG, "SDL_main entered build=%s", SDW_GIT_COMMIT);
    // Options_LoadSaved runs before the game establishes its working directory.
    const char *files = SDL_GetAndroidInternalStoragePath();
    if (!files || !*files || Platform_ChangeDir(files) != 0) {
        __android_log_write(ANDROID_LOG_ERROR, SDW_ANDROID_TAG, "Private files directory unavailable");
        return 1;
    }
    // Probe the real working directory without opening any save slot.
    char name[] = ".q003-XXXXXX";
    int fd = mkstemp(name);
    char value = 0;
    bool ok = fd >= 0 && write(fd, "Q", 1) == 1 && lseek(fd, 0, SEEK_SET) == 0 &&
              read(fd, &value, 1) == 1 && value == 'Q';
    if (fd >= 0) {
        if (close(fd) != 0) ok = false;
        if (unlink(name) != 0) ok = false;
    }
    if (!ok) {
        __android_log_write(ANDROID_LOG_ERROR, SDW_ANDROID_TAG, "Private storage probe failed");
        return 1;
    }
    __android_log_write(ANDROID_LOG_INFO, SDW_ANDROID_TAG, "Private storage read/write/delete OK");
#ifdef SDW_QUEST_XR
    if (argc > 1 && !SDL_strcmp(argv[1], "--xr-bootstrap"))
        return QuestBootstrap();
#ifdef SDW_ENABLE_VR
    if (argc > 1 && !SDL_strcmp(argv[1], "--vr")) {
#ifdef SDW_QUEST_GAMEPLAY
        SDL_SetHint(SDL_HINT_ANDROID_BLOCK_ON_PAUSE, "0");
        for (const auto &setting : questProfile)
            if (SDL_setenv_unsafe(setting[0], setting[1], 1)) return 1;
        // Absolute path outside files/original and the save directory. The RC6
        // loader appends retexture/<scene>/page_NN.png and checks availability.
        char audioRoot[1024];
        if (SDL_snprintf(audioRoot, sizeof(audioRoot), "%s/Audio", files) >= (int)sizeof(audioRoot) ||
            SDL_setenv_unsafe("SDW_VR_AUDIO_DIR", audioRoot, 1)) return 1;
        char hdRoot[1024];
        if (SDL_snprintf(hdRoot, sizeof(hdRoot), "%s/hd-v0.1", files) >= (int)sizeof(hdRoot) ||
            SDL_setenv_unsafe("SDW_VR_HD_PACK_DIR", hdRoot, 1)) return 1;
        if (argc == 5 && !SDL_strcmp(argv[2], "--test-profile")) {
            char dir[512];
            SDL_snprintf(dir, sizeof(dir), "%s/q006-tests/%s", files, argv[3]);
            if (SDL_setenv_unsafe("SDW_SAVE_DIR", dir, 1)) return 1;
            if (!SDL_strcmp(argv[4],"polish-original") &&
                SDL_setenv_unsafe("SDW_VR_AUDIO_DIR",dir,1)) return 1;
            // A/B runs use fresh private profiles and no synthetic input.
            const bool atlas = !SDL_strcmp(argv[4], "atlas-hd-1") || !SDL_strcmp(argv[4], "atlas-sd-1") ||
                               !SDL_strcmp(argv[4], "atlas-hd-2") || !SDL_strcmp(argv[4], "atlas-sd-2");
            const bool world = atlas || !SDL_strcmp(argv[4], "msaa-0") || !SDL_strcmp(argv[4], "msaa-2") ||
                               !SDL_strcmp(argv[4], "msaa-4");
            const bool measure = world || !SDL_strcmp(argv[4], "scale-75") || !SDL_strcmp(argv[4], "scale-100");
            if (SDL_setenv_unsafe("SDW_VR_SCALE", world || !SDL_strncmp(argv[4],"polish-",7) || !SDL_strcmp(argv[4], "scale-100") ? "1.00" : "0.75", 1))
                return 1;
            if (atlas && SDL_setenv_unsafe("SDW_VR_INITIAL_TEXTURE_QUALITY", argv[4][6] == 'h' ? "1" : "0", 1))
                return 1;
            if (measure && SDL_setenv_unsafe("SDW_QUEST_TEST_MSAA", atlas ? "4" : world ? argv[4] + 5 : "0", 1))
                return 1;
            if (world && SDL_setenv_unsafe("SDW_VR_START_LEVEL", atlas ? argv[4] + 9 : "1", 1))
                return 1;
            if (!measure) {
                const bool xrTest = !SDL_strcmp(argv[4], "xr-new") || !SDL_strcmp(argv[4], "xr-load");
                if (SDL_setenv_unsafe(xrTest ? "SDW_QUEST_XR_TEST" : "SDW_VR_OPTIONS_SELF_TEST", argv[4], 1))
                    return 1;
            }
            SDL_Log("RC6 isolated test %s", argv[4]);
        }
        char resume[1024];
        if (SDL_snprintf(resume, sizeof(resume), "%s/SheepDogVR-vr-resume.dat", Save_Dir()) >= (int)sizeof(resume))
            return 1;
        if (SDL_setenv_unsafe("SDW_VR_RESUME_PATH", resume, 1)) return 1;
        if (access(resume, F_OK) == 0) {
            SDL_setenv_unsafe("SDW_VR_RESTART_AUTOMATIC", "1", 1);
            SDL_Log("RC6 pending handoff found");
        }
        __android_log_write(ANDROID_LOG_INFO, SDW_ANDROID_TAG, "Stereo RC6 campaign Touch CRT");
#else
        // RC6 visual profile, with the existing standalone hub diagnostic.
        SDL_SetHint(SDL_HINT_ANDROID_BLOCK_ON_PAUSE, "0");
        const char *flags[] = {
            "START_HUB", "NATIVE_WORLD", "NATIVE_DYNAMIC", "NATIVE_WORLD_TEXTURES",
            "NATIVE_SKY", "SPRITE_CUTOUT", "SMOKE_TEXTURE_FIX", "FIRSTPERSON_HIDE_HEAD",
            "HUB_DOOR2_TRANSPARENCY", "HUB_MATERIAL_ALPHA", "HUB_WORLD_LIGHTS",
            "HUB_SPRITE_ALPHA_FIX", "HUB_SHEEP_COUNTER_FIX", "CAMPAIGN_ALPHA",
            "CAMPAIGN_LIGHTS", "XR_IMAGE_HANDOFF_FIX"
        };
        for (auto flag : flags) {
            char name[96];
            SDL_snprintf(name, sizeof(name), "SDW_VR_%s", flag);
            SDL_setenv_unsafe(name, "1", 1);
        }
        SDL_setenv_unsafe("SDW_VR_FIRSTPERSON_HEAD_JOINTS", "4-14", 1);
        SDL_setenv_unsafe("SDW_VR_FIRSTPERSON_MOVE_REFERENCE", "body", 1);
        SDL_setenv_unsafe("SDW_VR_NATIVE_MODE", "firstperson", 1);
        SDL_setenv_unsafe("SDW_VR_OPTIONS_MENU", "0", 1);
        SDL_setenv_unsafe("SDW_VR_CRT_RENDERER", "0", 1);
        SDL_setenv_unsafe("SDW_VR_SCALE", "0.75", 1);
        __android_log_write(ANDROID_LOG_INFO, SDW_ANDROID_TAG, "Stereo RC6 firstperson hub");
#endif
        if (argc > 2 && !SDL_strcmp(argv[2], "--capture-eyes"))
            SDL_setenv_unsafe("SDW_CAPTURE_EYES", "1", 1);
    } else
#endif
    if (argc > 1 && !SDL_strcmp(argv[1], "--xr-panel"))
        QuestEnablePanel();
    else
        __android_log_write(ANDROID_LOG_INFO, SDW_ANDROID_TAG, "Android 2D XR disabled");
#endif
    const int status = Game_Main(argc, argv);
    __android_log_print(ANDROID_LOG_INFO, SDW_ANDROID_TAG, "Game_Main returned %d", status);
    return status;
#else
    return Game_Main(argc, argv);
#endif
}

/* ---- the keyboard, in DirectInput scan codes ---- */

/* SDL's scan codes (USB usages) and DirectInput's (the PC's set-1 codes, 0x80 added for the E0-prefixed keys) */
static const struct {
    SDL_Scancode sdl;
    unsigned char dik;
} s_keyMap[] = {
    {SDL_SCANCODE_ESCAPE, 0x01},       {SDL_SCANCODE_1, 0x02},           {SDL_SCANCODE_2, 0x03},
    {SDL_SCANCODE_3, 0x04},            {SDL_SCANCODE_4, 0x05},           {SDL_SCANCODE_5, 0x06},
    {SDL_SCANCODE_6, 0x07},            {SDL_SCANCODE_7, 0x08},           {SDL_SCANCODE_8, 0x09},
    {SDL_SCANCODE_9, 0x0a},            {SDL_SCANCODE_0, 0x0b},           {SDL_SCANCODE_MINUS, 0x0c},
    {SDL_SCANCODE_EQUALS, 0x0d},       {SDL_SCANCODE_BACKSPACE, 0x0e},   {SDL_SCANCODE_TAB, 0x0f},
    {SDL_SCANCODE_Q, 0x10},            {SDL_SCANCODE_W, 0x11},           {SDL_SCANCODE_E, 0x12},
    {SDL_SCANCODE_R, 0x13},            {SDL_SCANCODE_T, 0x14},           {SDL_SCANCODE_Y, 0x15},
    {SDL_SCANCODE_U, 0x16},            {SDL_SCANCODE_I, 0x17},           {SDL_SCANCODE_O, 0x18},
    {SDL_SCANCODE_P, 0x19},            {SDL_SCANCODE_LEFTBRACKET, 0x1a}, {SDL_SCANCODE_RIGHTBRACKET, 0x1b},
    {SDL_SCANCODE_RETURN, 0x1c},       {SDL_SCANCODE_LCTRL, 0x1d},       {SDL_SCANCODE_A, 0x1e},
    {SDL_SCANCODE_S, 0x1f},            {SDL_SCANCODE_D, 0x20},           {SDL_SCANCODE_F, 0x21},
    {SDL_SCANCODE_G, 0x22},            {SDL_SCANCODE_H, 0x23},           {SDL_SCANCODE_J, 0x24},
    {SDL_SCANCODE_K, 0x25},            {SDL_SCANCODE_L, 0x26},           {SDL_SCANCODE_SEMICOLON, 0x27},
    {SDL_SCANCODE_APOSTROPHE, 0x28},   {SDL_SCANCODE_GRAVE, 0x29},       {SDL_SCANCODE_LSHIFT, 0x2a},
    {SDL_SCANCODE_BACKSLASH, 0x2b},    {SDL_SCANCODE_Z, 0x2c},           {SDL_SCANCODE_X, 0x2d},
    {SDL_SCANCODE_C, 0x2e},            {SDL_SCANCODE_V, 0x2f},           {SDL_SCANCODE_B, 0x30},
    {SDL_SCANCODE_N, 0x31},            {SDL_SCANCODE_M, 0x32},           {SDL_SCANCODE_COMMA, 0x33},
    {SDL_SCANCODE_PERIOD, 0x34},       {SDL_SCANCODE_SLASH, 0x35},       {SDL_SCANCODE_RSHIFT, 0x36},
    {SDL_SCANCODE_KP_MULTIPLY, 0x37},  {SDL_SCANCODE_LALT, 0x38},        {SDL_SCANCODE_SPACE, 0x39},
    {SDL_SCANCODE_CAPSLOCK, 0x3a},     {SDL_SCANCODE_F1, 0x3b},          {SDL_SCANCODE_F2, 0x3c},
    {SDL_SCANCODE_F3, 0x3d},           {SDL_SCANCODE_F4, 0x3e},          {SDL_SCANCODE_F5, 0x3f},
    {SDL_SCANCODE_F6, 0x40},           {SDL_SCANCODE_F7, 0x41},          {SDL_SCANCODE_F8, 0x42},
    {SDL_SCANCODE_F9, 0x43},           {SDL_SCANCODE_F10, 0x44},         {SDL_SCANCODE_NUMLOCKCLEAR, 0x45},
    {SDL_SCANCODE_SCROLLLOCK, 0x46},   {SDL_SCANCODE_KP_7, 0x47},        {SDL_SCANCODE_KP_8, 0x48},
    {SDL_SCANCODE_KP_9, 0x49},         {SDL_SCANCODE_KP_MINUS, 0x4a},    {SDL_SCANCODE_KP_4, 0x4b},
    {SDL_SCANCODE_KP_5, 0x4c},         {SDL_SCANCODE_KP_6, 0x4d},        {SDL_SCANCODE_KP_PLUS, 0x4e},
    {SDL_SCANCODE_KP_1, 0x4f},         {SDL_SCANCODE_KP_2, 0x50},        {SDL_SCANCODE_KP_3, 0x51},
    {SDL_SCANCODE_KP_0, 0x52},         {SDL_SCANCODE_KP_PERIOD, 0x53},   {SDL_SCANCODE_NONUSBACKSLASH, 0x56},
    {SDL_SCANCODE_F11, 0x57},          {SDL_SCANCODE_F12, 0x58},         {SDL_SCANCODE_KP_ENTER, 0x9c},
    {SDL_SCANCODE_RCTRL, 0x9d},        {SDL_SCANCODE_KP_DIVIDE, 0xb5},   {SDL_SCANCODE_PRINTSCREEN, 0xb7},
    {SDL_SCANCODE_RALT, 0xb8},         {SDL_SCANCODE_PAUSE, 0xc5},       {SDL_SCANCODE_HOME, 0xc7},
    {SDL_SCANCODE_UP, 0xc8},           {SDL_SCANCODE_PAGEUP, 0xc9},      {SDL_SCANCODE_LEFT, 0xcb},
    {SDL_SCANCODE_RIGHT, 0xcd},        {SDL_SCANCODE_END, 0xcf},         {SDL_SCANCODE_DOWN, 0xd0},
    {SDL_SCANCODE_PAGEDOWN, 0xd1},     {SDL_SCANCODE_INSERT, 0xd2},      {SDL_SCANCODE_DELETE, 0xd3},
    {SDL_SCANCODE_LGUI, 0xdb},         {SDL_SCANCODE_RGUI, 0xdc},        {SDL_SCANCODE_APPLICATION, 0xdd},
};

void Platform_ReadKeyboard(unsigned char down[256])
{
    int count = 0;
    const bool *state = SDL_GetKeyboardState(&count);
    size_t i;
    SDL_memset(down, 0, 256);
    if (!Platform_IsActive())
        return;
    for (i = 0; i < SDL_arraysize(s_keyMap); i++)
        if ((int)s_keyMap[i].sdl < count && state[s_keyMap[i].sdl])
            down[s_keyMap[i].dik] = 1;
}

int Platform_KeyName(unsigned dikCode, char *out, int outSize)
{
    size_t i;
    const unsigned char *s;
    int n = 0;
    *out = 0;
    for (i = 0; i < SDL_arraysize(s_keyMap); i++)
        if (s_keyMap[i].dik == dikCode)
            break;
    if (i == SDL_arraysize(s_keyMap))
        return 0;
    /* the key the current layout puts there ("A" is "Q" on AZERTY); its name is UTF-8, the game's text Latin-1 */
    s = (const unsigned char *)SDL_GetKeyName(SDL_GetKeyFromScancode(s_keyMap[i].sdl, SDL_KMOD_NONE, false));
    if (!*s)
        s = (const unsigned char *)SDL_GetScancodeName(s_keyMap[i].sdl);
    while (*s && n < outSize - 1) {
        unsigned c = *s++;
        if (c >= 0xc0 && c < 0xe0 && (*s & 0xc0) == 0x80) /* two bytes: U+0080..U+07FF */
            c = ((c & 0x1f) << 6) | (*s++ & 0x3f);
        else if (c >= 0x80)
            while ((*s & 0xc0) == 0x80) /* longer, or stray: skip it */
                s++, c = '?';
        out[n++] = (char)(c < 0x100 ? c : '?');
    }
    out[n] = 0;
    return n != 0;
}

/* ---- the mouse ---- */
void Platform_ReadMouse(int *dx, int *dy, int *wheel, unsigned char buttons[4])
{
    float x = 0, y = 0;
    SDL_MouseButtonFlags b = SDL_GetRelativeMouseState(&x, &y);
    int focused = Platform_IsActive();
    *dx = focused ? (int)x : 0;
    *dy = focused ? (int)y : 0;
    *wheel = focused ? s_wheel : 0;
    s_wheel = 0;
    buttons[0] = focused && (b & SDL_BUTTON_LMASK) != 0;
    buttons[1] = focused && (b & SDL_BUTTON_RMASK) != 0;
    buttons[2] = focused && (b & SDL_BUTTON_MMASK) != 0;
    buttons[3] = focused && (b & SDL_BUTTON_X1MASK) != 0;
}

/* ---- controllers: SDL's gamepads, read as a PlayStation pad ---- */

/* THE FIXED CONTROLLER MAPPING. The game reads twelve PlayStation buttons, in this order (its INPUT_BIND_* slots,
 * src/include/sdw_enums.h); each takes either a button or a trigger of SDL's standard gamepad. SDL names the face
 * buttons by POSITION (south = the bottom one: A on an Xbox pad, Cross on a PlayStation pad, B on a Switch pad), so
 * one table fits every controller SDL knows. To change the mapping, change a line here: the input manager binds the
 * game's twelve buttons to these, in this order, and nothing else overrides them (src/engine/input_mgr.cpp,
 * InputMgr::ApplyFixedPadMapping). */
#define PAD_TRIGGER_THRESHOLD 8000 /* how far a trigger (0..32767) must be pulled to count as L2 / R2 pressed */
static const struct {
    SDL_GamepadButton button; /* SDL_GAMEPAD_BUTTON_INVALID: the trigger below instead */
    SDL_GamepadAxis trigger;
} s_padMapping[12] = {
    {SDL_GAMEPAD_BUTTON_NORTH, SDL_GAMEPAD_AXIS_INVALID},            /* Triangle */
    {SDL_GAMEPAD_BUTTON_EAST, SDL_GAMEPAD_AXIS_INVALID},             /* Circle */
    {SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_AXIS_INVALID},            /* Cross */
    {SDL_GAMEPAD_BUTTON_WEST, SDL_GAMEPAD_AXIS_INVALID},             /* Square */
    {SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, SDL_GAMEPAD_AXIS_INVALID},    /* L1 */
    {SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, SDL_GAMEPAD_AXIS_INVALID},   /* R1 */
    {SDL_GAMEPAD_BUTTON_INVALID, SDL_GAMEPAD_AXIS_LEFT_TRIGGER},     /* L2 */
    {SDL_GAMEPAD_BUTTON_INVALID, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER},    /* R2 */
    {SDL_GAMEPAD_BUTTON_BACK, SDL_GAMEPAD_AXIS_INVALID},             /* Select */
    {SDL_GAMEPAD_BUTTON_START, SDL_GAMEPAD_AXIS_INVALID},            /* Start */
    {SDL_GAMEPAD_BUTTON_LEFT_STICK, SDL_GAMEPAD_AXIS_INVALID},       /* L3 */
    {SDL_GAMEPAD_BUTTON_RIGHT_STICK, SDL_GAMEPAD_AXIS_INVALID},      /* R3 */
};

int Platform_JoystickCount()
{
#ifdef SDW_QUEST_GAMEPLAY
    if (g_options.vr) return 1; // RC6 virtual pad fed by OpenXR, independent of Android HID.
#endif
    int count = 0;
    SDL_JoystickID *ids = SDL_GetGamepads(&count);
    SDL_free(ids);
    if (count == 0) {
        ids = SDL_GetJoysticks(&count);
        SDL_free(ids);
    }
    return count;
}

int Platform_WaitForJoystick(int index, int timeoutMs)
{
    Uint64 end = SDL_GetTicks() + (Uint64)timeoutMs;
    int count;
    while ((count = Platform_JoystickCount()) <= index && SDL_GetTicks() < end) {
        SDL_PumpEvents();
        SDL_UpdateGamepads();
        SDL_Delay(10);
    }
    if (count > index)
        SDL_Log("SheepD3D: controller %d: %s", index, Platform_JoystickName(index));
    else
        SDL_Log("SheepD3D: controller %d not found (%d controller%s after %d ms): using the keyboard", index, count,
                count == 1 ? "" : "s", timeoutMs);
    return count > index;
}

const char *Platform_JoystickName(int index)
{
#ifdef SDW_QUEST_GAMEPLAY
    if (g_options.vr && index == 0) return "OpenXR Touch";
#endif
    int count = 0;
    const char *name = 0;
    SDL_JoystickID *ids = SDL_GetGamepads(&count);
    if (ids && index >= 0 && index < count)
        name = SDL_GetGamepadNameForID(ids[index]);
    SDL_free(ids);
    if (!name) {
        ids = SDL_GetJoysticks(&count);
        if (ids && index >= 0 && index < count)
            name = SDL_GetJoystickNameForID(ids[index]);
        SDL_free(ids);
    }
    return name ? name : "";
}

int Platform_OpenJoystick(int index)
{
#ifdef SDW_QUEST_GAMEPLAY
    if (g_options.vr) return index == 0 && VR_TouchAttached();
#endif
    int count = 0;
    SDL_JoystickID *ids = SDL_GetGamepads(&count);
    Platform_CloseJoystick();
    if (ids && index >= 0 && index < count)
        s_gamepad = SDL_OpenGamepad(ids[index]);
    SDL_free(ids);
    if (!s_gamepad) {
        ids = SDL_GetJoysticks(&count);
        if (ids && index >= 0 && index < count)
            s_joystick = SDL_OpenJoystick(ids[index]);
        SDL_free(ids);
    }
    if (s_joystick)
        SDL_Log("SheepD3D: using generic SDL joystick: %s", SDL_GetJoystickName(s_joystick));
    if (!s_gamepad && !s_joystick)
        SDL_Log("SheepD3D: controller %d could not be opened: %s", index, SDL_GetError());
    return s_gamepad != 0 || s_joystick != 0;
}

void Platform_CloseJoystick()
{
    if (s_gamepad)
        SDL_CloseGamepad(s_gamepad);
    if (s_joystick)
        SDL_CloseJoystick(s_joystick);
    s_gamepad = 0;
    s_joystick = 0;
}

unsigned Platform_ReadJoystickDpad()
{
    if ((!s_gamepad && !s_joystick) ||
        (s_gamepad && !SDL_GamepadConnected(s_gamepad)) ||
        (s_joystick && !SDL_JoystickConnected(s_joystick)) || !Platform_IsActive())
        return 0;
    unsigned directions = 0;
    if (s_gamepad && SDL_GetGamepadButton(s_gamepad, SDL_GAMEPAD_BUTTON_DPAD_UP))
        directions |= PLATFORM_DPAD_UP;
    if (s_gamepad && SDL_GetGamepadButton(s_gamepad, SDL_GAMEPAD_BUTTON_DPAD_RIGHT))
        directions |= PLATFORM_DPAD_RIGHT;
    if (s_gamepad && SDL_GetGamepadButton(s_gamepad, SDL_GAMEPAD_BUTTON_DPAD_DOWN))
        directions |= PLATFORM_DPAD_DOWN;
    if (s_gamepad && SDL_GetGamepadButton(s_gamepad, SDL_GAMEPAD_BUTTON_DPAD_LEFT))
        directions |= PLATFORM_DPAD_LEFT;
    if (s_joystick) {
        if (SDL_GetJoystickButton(s_joystick, 11)) directions |= PLATFORM_DPAD_UP;
        if (SDL_GetJoystickButton(s_joystick, 12)) directions |= PLATFORM_DPAD_RIGHT;
        if (SDL_GetJoystickButton(s_joystick, 13)) directions |= PLATFORM_DPAD_DOWN;
        if (SDL_GetJoystickButton(s_joystick, 14)) directions |= PLATFORM_DPAD_LEFT;
    }
    return directions;
}

int Platform_ReadJoystick(int axes[5], unsigned char *buttons, int buttonCount)
{
    int i, focused = Platform_IsActive(); /* as DirectInput's foreground mode: nothing without the focus */
#ifdef SDW_ENABLE_VR
    const char *touchControls = SDL_getenv("SDW_VR_TOUCH_CONTROLS");
    const char *touchLeftStick = SDL_getenv("SDW_VR_TOUCH_LEFT_STICK");
    focused = 1;
    if (touchControls && touchControls[0] == '1') {
        /* Explicit Touch mode owns the virtual pad, even if SteamVR also
         * exposes a generic HID device. Keyboard input remains independent. */
        if (VR_GetTouchControlState(axes, buttons, buttonCount))
            return 1;
    }
    if (touchLeftStick && touchLeftStick[0] == '1') {
        /* The explicit left-stick bridge must be checked before SDL's generic
         * gamepad selection.  SteamVR/SDL can expose another HID (including
         * Xbox) at the same time; that device must not silently shadow the
         * requested Touch input.  If Touch is unavailable, fall through to
         * the historical Xbox/joystick path below. */
        int touchAxes[2] = {0, 0};
        if (VR_GetTouchLeftStick(touchAxes)) {
            axes[0] = touchAxes[0];
            axes[1] = touchAxes[1];
            axes[2] = axes[3] = axes[4] = 0;
            SDL_memset(buttons, 0, (size_t)buttonCount);
            return 1;
        }
    }
    if (!s_gamepad && !s_joystick &&
        (!touchLeftStick || touchLeftStick[0] != '0') &&
        VR_GetTouchState(axes, buttons, buttonCount)) {
        /* Preserve the pre-5B behavior when the staged left-stick option
         * is absent. */
        return 1;
    }
#endif
    if ((!s_gamepad && !s_joystick) ||
        (s_gamepad && !SDL_GamepadConnected(s_gamepad)) ||
        (s_joystick && !SDL_JoystickConnected(s_joystick)))
        return 0;
    /* the left stick, -32768..32767 to about +-65535 (DirectInput's range as the game set it); no third axis */
    axes[0] = focused ? (s_gamepad ? SDL_GetGamepadAxis(s_gamepad, SDL_GAMEPAD_AXIS_LEFTX) : SDL_GetJoystickAxis(s_joystick, 0)) * 2 : 0;
    axes[1] = focused ? (s_gamepad ? SDL_GetGamepadAxis(s_gamepad, SDL_GAMEPAD_AXIS_LEFTY) : SDL_GetJoystickAxis(s_joystick, 1)) * 2 : 0;
    axes[2] = 0;
    /* the right stick, same range */
    axes[3] = focused ? (s_gamepad ? SDL_GetGamepadAxis(s_gamepad, SDL_GAMEPAD_AXIS_RIGHTX) : SDL_GetJoystickAxis(s_joystick, 2)) * 2 : 0;
    axes[4] = focused ? (s_gamepad ? SDL_GetGamepadAxis(s_gamepad, SDL_GAMEPAD_AXIS_RIGHTY) : SDL_GetJoystickAxis(s_joystick, 3)) * 2 : 0;
    for (i = 0; i < buttonCount; i++) {
        int down = 0;
        if (focused && i < 12) {
            if (s_gamepad && s_padMapping[i].button != SDL_GAMEPAD_BUTTON_INVALID)
                down = SDL_GetGamepadButton(s_gamepad, s_padMapping[i].button);
            else if (s_gamepad)
                down = SDL_GetGamepadAxis(s_gamepad, s_padMapping[i].trigger) > PAD_TRIGGER_THRESHOLD;
            else if (s_joystick) {
                /* Fallback order used by common Xbox-compatible HID pads:
                 * A,B,X,Y,LB,RB,Back,Start,LS,RS. Triggers are unavailable
                 * as digital buttons in this conservative fallback. */
                static const int genericButtons[10] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9 };
                if (i < 10)
                    down = SDL_GetJoystickButton(s_joystick, genericButtons[i]);
            }
        }
        buttons[i] = (unsigned char)(down != 0);
    }
    return 1;
}
