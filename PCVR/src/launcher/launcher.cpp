/* The launcher: a small window (Dear ImGui over SDL3's 2D renderer) to pick the renderer, the resolution, full screen
 * and the controller. Play saves the choices (src/platform/options.h) and starts the game next to this executable with
 * the same values as flags; the game needs neither, it reads the saved ones when started on its own. */
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include "imgui.h"
#include "imgui_impl_sdl3.h"
#include "imgui_impl_sdlrenderer3.h"
#include "../platform/app_icon.h"
#include "../platform/options.h"
#ifndef SDW_STANDALONE_WINDOWS_PACKAGE
#include "sdw_banner_png.h" /* g_sdwBannerPng[]: res/banner.png (generated in the build folder) */
#include "sdw_launcher_font.h" /* g_sdwLauncherFont[]: Dear ImGui's Roboto Medium (generated in the build folder) */
#endif
#include "../platform/save_store.h"
#include "../platform/vr_restart_protocol.h"
#include "update_check.h"
#include "launcher_state.h"

#include <stdio.h>

#ifndef SDW_VERSION
#define SDW_VERSION "dev" /* set by CMakeLists.txt: the release's tag in the release builds */
#endif
#ifndef SDW_REPOSITORY
#define SDW_REPOSITORY "" /* set by CMakeLists.txt: the GitHub repository the update check asks; "" does not check */
#endif

#include <string.h>
#include <algorithm>
#include <string>
#include <vector>

#ifdef _WIN32
#define LAUNCHER_GAME_EXE "SheepD3D.exe"
#else
#define LAUNCHER_GAME_EXE "SheepD3D"
#endif

/* in the order the game prefers them (render_select.cpp: Metal first on macOS) */
static const RendererChoice s_renderers[] = {
#ifdef SDL_PLATFORM_APPLE
        {"metal", "Metal", "metal"},
#endif
        {"vulkan", "Vulkan", "vulkan"},
#ifdef SDL_PLATFORM_WINDOWS
        {"d3d12", "Direct3D 12", "direct3d12"},
#endif
};

/* the scenes the game can start in (Progress::GotoScene's ids): the title, then the levels in players' numbering
 * (docs/00-conventions.md) */
static const SceneChoice s_scenes[] = {
        {-1, "Title screen"},
        {-2, "Intro"},
        {-3, "Hub (level select)"},
        {0,  "Level 0 (Lvl-00)"},
        {1,  "Level 1 (Lvl-01)"},
        {2,  "Level 2 (Lvl-02)"},
        {3,  "Level 3 (Lvl-03)"},
        {4,  "Level 4 (Lvl-04)"},
        {5,  "Bonus 1 (Lvl-05)"},
        {6,  "Level 5 (Lvl-06)"},
        {7,  "Level 6 (Lvl-07)"},
        {8,  "Level 7 (Lvl-08)"},
        {9,  "Level 8 (Lvl-09)"},
        {10, "Bonus 2 (Lvl-10)"},
        {11, "Level 9 (Lvl-11)"},
        {12, "Level 10 (Lvl-12)"},
        {13, "Level 11 (Lvl-13)"},
        {14, "Level 12 (Lvl-14)"},
        {15, "Level 13 (Lvl-15)"},
        {16, "Level 14 (Lvl-16)"},
        {17, "Planet X (Lvl-17)"},
};

static std::vector<const RendererChoice *> Launcher_AvailableRenderers() {
    std::vector<const RendererChoice *> out;
    const SDL_GPUShaderFormat formats =
            SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_DXBC | SDL_GPU_SHADERFORMAT_MSL;
    for (const RendererChoice &r: s_renderers)
        if (SDL_GPUSupportsShaderFormats(formats, r.driver))
            out.push_back(&r);
    return out;
}

/* the primary display's full-screen sizes, largest first, and the saved one */
static std::vector<Resolution> Launcher_Resolutions(const GameOptions &o) {
    std::vector<Resolution> out;
    int count = 0;
    SDL_DisplayMode **modes = SDL_GetFullscreenDisplayModes(SDL_GetPrimaryDisplay(), &count);
    for (int i = 0; modes && i < count; i++) {
        Resolution r = {modes[i]->w, modes[i]->h};
        if (std::find(out.begin(), out.end(), r) == out.end())
            out.push_back(r);
    }
    SDL_free(modes);
    Resolution saved = {o.width, o.height};
    if (std::find(out.begin(), out.end(), saved) == out.end())
        out.push_back(saved);
    std::sort(out.begin(), out.end(), [](const Resolution &a, const Resolution &b) {
        return a.w != b.w ? a.w > b.w : a.h > b.h;
    });
    return out;
}

/* Keyboard, then every gamepad SDL sees, in SDL's order (the game opens them by that index: src/platform/platform_sdl.cpp) */
static std::vector<std::string> Launcher_Controllers() {
    std::vector<std::string> out;
    out.push_back("Keyboard");
    int count = 0;
    SDL_JoystickID *ids = SDL_GetGamepads(&count);
    for (int i = 0; ids && i < count; i++) {
        const char *name = SDL_GetGamepadNameForID(ids[i]);
        out.push_back(name ? name : "Controller");
    }
    SDL_free(ids);
    return out;
}

/* removes the saved games and the game's own settings (not the launcher's) */
void Launcher_ResetSaves() {
    Save_DeleteKey("Progress");
    Save_DeleteKey("Config");
    Save_DeleteKey("Setup");
    Save_DeleteKey("CfgGame");
}

static std::string Launcher_ResumePath()
{
    const char *overridePath = SDL_getenv("SDW_VR_RESUME_PATH");
    if (overridePath && overridePath[0])
        return overridePath;
    std::string path = Save_Dir();
    if (!path.empty() && path.back() != '/' && path.back() != '\\')
        path += '\\';
    return path + "SheepDogVR-vr-resume.dat";
}

static std::string Launcher_ResumeAckPath()
{
    return Launcher_ResumePath() + ".restored";
}

static bool Launcher_PathHasBytes(const std::string &path, size_t minimumBytes)
{
    SDL_PathInfo info;
    return SDL_GetPathInfo(path.c_str(), &info) && info.type == SDL_PATHTYPE_FILE && info.size >= minimumBytes;
}

static bool Launcher_RestoreAckValid(const std::string &path)
{
    size_t size = 0;
    void *data = SDL_LoadFile(path.c_str(), &size);
    if (!data)
        return false;
    const std::string marker((const char *)data, size);
    SDL_free(data);
    return marker.find("SheepDogVR-resume-restored=1") != std::string::npos &&
           marker.find("completedLevel=") != std::string::npos;
}

/* starts the game with o as flags; 1 when it started. In the VR resume mode
 * this function remains the supervisor for the whole session: each verified
 * 0x4D52 hand-off may create another child. The bound only applies to
 * consecutive cycles without a restoration acknowledgement, never to the
 * number of successful victories. */
static int Launcher_StartGame(const GameOptions &o) {
    char path[4096];
    char flags[OPTIONS_MAX_ARGS][OPTIONS_ARG_SIZE];
    const char *args[OPTIONS_MAX_ARGS + 2]; /* the exe, the flags, the terminating 0 */
    int n = 0, count;
    const char *base = SDL_GetBasePath();
    const char *bundle = base ? SDL_strstr(base, ".app/Contents/") : 0;
    if (bundle) /* in the macOS app bundle the game is next to the launcher, in Contents/MacOS (CMakeLists.txt) */
        snprintf(path, sizeof(path), "%.*sMacOS/%s", (int) (bundle - base + strlen(".app/Contents/")), base,
                 LAUNCHER_GAME_EXE);
    else
        snprintf(path, sizeof(path), "%s%s", base ? base : "", LAUNCHER_GAME_EXE);
    args[n++] = path;
    count = Options_ToArgs(&o, flags, OPTIONS_MAX_ARGS);
    const char *launcherVr = SDL_getenv("SDW_LAUNCHER_VR");
    const bool launchingVr = launcherVr && launcherVr[0] == '1' && count < OPTIONS_MAX_ARGS;
    if (launchingVr)
        snprintf(flags[count++], OPTIONS_ARG_SIZE, "--vr");
    for (int i = 0; i < count; i++)
        args[n++] = flags[i];
    args[n] = 0;
    const char *optionsRestart = SDL_getenv(SDW_VR_OPTIONS_RESTART_ENV);
    const bool waitForOptionsRestart = launchingVr && optionsRestart && SDL_strcmp(optionsRestart, "1") == 0;
    const bool waitForRestart = waitForOptionsRestart || (SDL_getenv("SDW_VR_RESTART_HUB_AFTER_VICTORY") &&
                                 SDL_getenv("SDW_VR_RESTART_HUB_AFTER_VICTORY")[0] == '1') ||
                                (SDL_getenv("SDW_VR_TITLE_HANDOFF") &&
                                 SDL_getenv("SDW_VR_TITLE_HANDOFF")[0] == '1');
    const std::string resumePath = Launcher_ResumePath();
    const std::string ackPath = Launcher_ResumeAckPath();
    constexpr unsigned kMaxConsecutiveUnconfirmedRestarts = 3;
    bool automaticChild = false;
    unsigned long long generation = 0;
    unsigned consecutiveUnconfirmedRestarts = 0;

    /* A new launcher session starts with no stale acknowledgement. */
    SDL_RemovePath(ackPath.c_str());

    for (;;) {
        SDL_PropertiesID props = SDL_CreateProperties();
        SDL_SetPointerProperty(props, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, (void *) args);
        SDL_SetBooleanProperty(props, SDL_PROP_PROCESS_CREATE_BACKGROUND_BOOLEAN, !waitForRestart);
        SDL_Environment *childEnvironment = NULL;
        const bool advertisesRestart = launchingVr && waitForRestart;
        if (automaticChild || advertisesRestart) {
            childEnvironment = SDL_CreateEnvironment(true);
            bool prepared = childEnvironment != nullptr;
            if (prepared && advertisesRestart)
                prepared = SDL_SetEnvironmentVariable(childEnvironment, SDW_VR_LAUNCHER_CAN_RESTART_ENV, "1", true);
            if (prepared && automaticChild) {
                SDL_RemovePath(ackPath.c_str());
                char generationText[32];
                SDL_snprintf(generationText, sizeof(generationText), "%llu", generation);
                prepared = SDL_SetEnvironmentVariable(childEnvironment, "SDW_VR_RESTART_GUARD", "1", true) &&
                           SDL_SetEnvironmentVariable(childEnvironment, "SDW_VR_RESTART_AUTOMATIC", "1", true) &&
                           SDL_SetEnvironmentVariable(childEnvironment, "SDW_VR_RESTART_GENERATION", generationText, true) &&
                           SDL_UnsetEnvironmentVariable(childEnvironment, "SDW_VR_INITIAL_TEXTURE_QUALITY");
            }
            if (!prepared) {
                SDL_Log("SheepLauncher: could not prepare restart environment: %s", SDL_GetError());
                if (childEnvironment)
                    SDL_DestroyEnvironment(childEnvironment);
                SDL_DestroyProperties(props);
                return 0;
            }
            SDL_SetPointerProperty(props, SDL_PROP_PROCESS_CREATE_ENVIRONMENT_POINTER, childEnvironment);
            if (automaticChild)
                SDL_Log("SheepLauncher: automatic restart environment prepared guard=1 generation=%llu", generation);
        }
        SDL_Process *process = SDL_CreateProcessWithProperties(props);
        if (childEnvironment)
            SDL_DestroyEnvironment(childEnvironment);
        SDL_DestroyProperties(props);
        if (!process) {
            char message[4200];
            snprintf(message, sizeof(message), "The game could not be started:\n%s\n\n%s", path, SDL_GetError());
            SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Sheep, Dog 'n' Wolf: Rewooled", message, 0);
            return 0;
        }
        if (!waitForRestart) {
            SDL_DestroyProcess(process); /* the handle only: the game keeps running */
            return 1;
        }
        int exitCode = 0;
        const bool waited = SDL_WaitProcess(process, true, &exitCode);
        SDL_DestroyProcess(process);
        if (!waited || exitCode != SDW_VR_RESTART_EXIT_CODE) {
            SDL_Log("SheepLauncher: child finished exitCode=%d waited=%d automatic=%d generation=%llu", exitCode,
                    waited ? 1 : 0, automaticChild ? 1 : 0, generation);
            return waited && exitCode == 0;
        }
        if (!Launcher_PathHasBytes(resumePath, 16)) {
            SDL_Log("SheepLauncher: restart refused; verified resume request is absent or invalid path=%s",
                    resumePath.c_str());
            return 0;
        }
        if (automaticChild && !Launcher_RestoreAckValid(ackPath)) {
            ++consecutiveUnconfirmedRestarts;
            SDL_Log("SheepLauncher: restoration acknowledgement missing after automatic child "
                    "attempt=%u/%u; resume retained path=%s",
                    consecutiveUnconfirmedRestarts, kMaxConsecutiveUnconfirmedRestarts, resumePath.c_str());
            if (consecutiveUnconfirmedRestarts >= kMaxConsecutiveUnconfirmedRestarts)
                return 0;
        } else {
            consecutiveUnconfirmedRestarts = 0;
        }
        SDL_Log("SheepLauncher: verified restart hand-off; relaunching generation=%llu with guard=1",
                generation + 1);
        automaticChild = true;
        ++generation;
    }
}

static bool Launcher_WriteProtocolTestFile(const std::string &path, const char *contents)
{
    SDL_IOStream *file = SDL_IOFromFile(path.c_str(), "wb");
    if (!file)
        return false;
    const size_t size = strlen(contents);
    const bool ok = SDL_WriteIO(file, contents, size) == size && SDL_FlushIO(file);
    SDL_CloseIO(file);
    return ok;
}

static int Launcher_ResumeProtocolSelfTest()
{
    const char *dir = SDL_getenv("SDW_DIAGNOSTIC_DIR");
    const std::string root = dir && dir[0] ? dir : ".";
    const std::string pending = root + "\\phase-4.4.29-launcher-pending.dat";
    const std::string ack = pending + ".restored";
    bool scenarioA = true;
    unsigned long long generation = 0;

    SDL_RemovePath(pending.c_str());
    SDL_RemovePath(ack.c_str());
    for (int cycle = 1; cycle <= 3; ++cycle) {
        const bool pendingWritten = Launcher_WriteProtocolTestFile(pending, "verified-resume-request");
        if (cycle > 1)
            Launcher_WriteProtocolTestFile(ack, "SheepDogVR-resume-restored=1\ncompletedLevel=1\n");
        const bool requestValid = Launcher_PathHasBytes(pending, 16);
        const bool restored = cycle == 1 || Launcher_RestoreAckValid(ack);
        scenarioA = scenarioA && pendingWritten && requestValid && restored;
        ++generation;
        SDL_RemovePath(ack.c_str());
    }
    scenarioA = scenarioA && generation == 3;
    SDL_Log("SheepLauncher self-test scenario=A three-cycles result=%s generations=%llu",
            scenarioA ? "PASS" : "FAIL", generation);

    bool scenarioB = true;
    unsigned noAckAttempts = 0;
    const unsigned maxNoAckAttempts = 3;
    Launcher_WriteProtocolTestFile(pending, "verified-resume-request");
    while (noAckAttempts < maxNoAckAttempts && Launcher_PathHasBytes(pending, 16) &&
           !Launcher_RestoreAckValid(ack)) {
        ++noAckAttempts;
    }
    scenarioB = noAckAttempts == maxNoAckAttempts && Launcher_PathHasBytes(pending, 16) &&
                !Launcher_RestoreAckValid(ack);
    SDL_Log("SheepLauncher self-test scenario=B anti-loop result=%s attempts=%u resume-retained=%d",
            scenarioB ? "PASS" : "FAIL", noAckAttempts, Launcher_PathHasBytes(pending, 16) ? 1 : 0);

    bool scenarioC = Launcher_PathHasBytes(pending, 16);
    SDL_RemovePath(pending.c_str());
    scenarioC = scenarioC && !Launcher_PathHasBytes(pending, 16);
    SDL_Log("SheepLauncher self-test scenario=C request-integrity result=%s", scenarioC ? "PASS" : "FAIL");
    SDL_RemovePath(ack.c_str());

    const bool all = scenarioA && scenarioB && scenarioC;
    SDL_Log("SheepLauncher self-test result=%s", all ? "PASS" : "FAIL");
    return all ? 0 : 1;
}

/* ---- the game's data: a folder (--game-dir) or a disc image, picked with the system's dialogs ---- */

/* the dialogs answer on any thread, at any time: the answer comes back to the main loop as this event, data1 the
 * chosen path (SDL_strdup'd) or 0 when the dialog was cancelled or failed, code the PICKED_ kind of dialog */
static Uint32 s_pathPickedEvent;
static Uint32 s_updateEvent; /* update_check.h: a newer release, data1 an UpdateCheckResult */

enum { PICKED_FOLDER, PICKED_FILE, PICKED_OUTPUT_DIR, PICKED_EXPORT_FOLDER, PICKED_EXPORT_ISO, PICKED_EXPORT_OUTPUT };

/* userdata: the PICKED_ kind, passed on as the event's code */
static void SDLCALL Launcher_OnPathPicked(void *userdata, const char *const *filelist, int filter) {
    (void) filter;
    SDL_Event e;
    SDL_zero(e);
    e.type = s_pathPickedEvent;
    e.user.code = (Sint32) (intptr_t) userdata;
    e.user.data1 = filelist && filelist[0] ? SDL_strdup(filelist[0]) : 0;
    if (!filelist)
        SDL_Log("SheepLauncher: file dialog: %s", SDL_GetError());
    SDL_PushEvent(&e);
}

/* where the game looks for its data without --game-dir: its own folder, or the folder holding the macOS app bundle
 * (as Platform_GetBasePath, src/platform/platform_sdl.cpp) */
std::string Launcher_DefaultGameDir() {
    const char *base = SDL_GetBasePath();
    std::string dir = base ? base : "";
    size_t bundle = dir.find(".app/Contents/");
    if (bundle != std::string::npos)
        dir.erase(dir.rfind('/', bundle) + 1);
    return dir;
}

/* whether dir holds the game's data: a Levels folder, in any case (a disc may have LEVELS) */
bool Launcher_HasGameData(const char *dir) {
    int count = 0;
    char **found = SDL_GlobDirectory(dir, "levels", SDL_GLOB_CASEINSENSITIVE, &count);
    SDL_free(found);
    return count > 0;
}

/* text cut from the left with "..." so that it fits width */
std::string Launcher_FitLeft(const char *text, float width) {
    std::string s = text;
    if (ImGui::CalcTextSize(s.c_str()).x <= width)
        return s;
    while (s.size() > 1 && ImGui::CalcTextSize(("..." + s).c_str()).x > width)
        s.erase(0, 1);
    return "..." + s;
}

/* opens the system's folder dialog for the game folder; its answer comes back to main as s_pathPickedEvent */
void Launcher_PickFolder(LauncherState &s) {
    s.picking = true;
    SDL_ShowOpenFolderDialog(Launcher_OnPathPicked, (void *) (intptr_t) PICKED_FOLDER, s.window,
                             s.options.exeDir[0] ? s.options.exeDir : 0, false);
}

/* opens the system's folder dialog for where a disc image is extracted to; its answer comes back as s_pathPickedEvent */
void Launcher_PickOutputDir(LauncherState &s) {
    s.picking = true;
    SDL_ShowOpenFolderDialog(Launcher_OnPathPicked, (void *) (intptr_t) PICKED_OUTPUT_DIR, s.window,
                             s.outputDir.empty() ? 0 : s.outputDir.c_str(), false);
}

/* opens the system's file dialog for a disc image; its answer comes back to main as s_pathPickedEvent */
void Launcher_PickDiscImage(LauncherState &s) {
    /* read by the dialog until it answers, so not on the stack */
    static const SDL_DialogFileFilter filters[] = {
            {"Disc image (.cue, .bin, .iso)", "cue;bin;iso"},
    };
    s.picking = true;
    SDL_ShowOpenFileDialog(Launcher_OnPathPicked, (void *) (intptr_t) PICKED_FILE, s.window, filters,
                           (int) (sizeof(filters) / sizeof(filters[0])), 0, false);
}

/* the Language Export page's dialogs (popup_langexport.cpp): the game's files to export from, a game folder or a disc
 * image, and the folder a pack is written in; their answers come back as s_pathPickedEvent */
void Launcher_PickExportFolder(LauncherState &s) {
    s.picking = true;
    SDL_ShowOpenFolderDialog(Launcher_OnPathPicked, (void *) (intptr_t) PICKED_EXPORT_FOLDER, s.window,
                             s.exportSource.empty() ? 0 : s.exportSource.c_str(), false);
}

void Launcher_PickExportIso(LauncherState &s) {
    static const SDL_DialogFileFilter filters[] = {
            {"Disc image (.iso, .bin, .cue)", "iso;bin;cue"},
    };
    s.picking = true;
    SDL_ShowOpenFileDialog(Launcher_OnPathPicked, (void *) (intptr_t) PICKED_EXPORT_ISO, s.window, filters,
                           (int) (sizeof(filters) / sizeof(filters[0])), 0, false);
}

void Launcher_PickExportOutput(LauncherState &s) {
    s.picking = true;
    SDL_ShowOpenFolderDialog(Launcher_OnPathPicked, (void *) (intptr_t) PICKED_EXPORT_OUTPUT, s.window,
                             s.exportOutput.empty() ? 0 : s.exportOutput.c_str(), false);
}

/* a disc image's kind, from its extension (the file dialog only offers .cue, .bin and .iso): a .bin is a CUE/BIN's */
static GameSourceKind Launcher_DiscImageKind(const char *path) {
    const char *dot = SDL_strrchr(path, '.');
    return dot && SDL_strcasecmp(dot, ".iso") == 0 ? GAME_SOURCE_ISO : GAME_SOURCE_CUE;
}

/* the raw image a .cue names on its first FILE line (FILE "name.bin" BINARY), beside the .cue; a .bin itself */
std::string Launcher_DiscBinPath(const std::string &path) {
    size_t dot = path.rfind('.');
    if (dot == std::string::npos || SDL_strcasecmp(path.c_str() + dot, ".cue") != 0)
        return path;
    size_t size = 0;
    char *text = (char *) SDL_LoadFile(path.c_str(), &size);
    if (!text)
        return "";
    std::string name;
    for (char *line = text; line && *line && name.empty();) {
        char *end = SDL_strchr(line, '\n');
        if (end)
            *end = 0;
        while (*line == ' ' || *line == '\t')
            line++;
        if (SDL_strncasecmp(line, "FILE ", 5) == 0) {
            const char *p = line + 5, *q;
            if (*p == '"' && (q = SDL_strchr(p + 1, '"')))
                name.assign(p + 1, q);
            else if ((q = SDL_strchr(p, ' ')))
                name.assign(p, q);
        }
        line = end ? end + 1 : 0;
    }
    SDL_free(text);
    if (name.empty())
        return "";
    size_t slash = path.find_last_of("/\\");
    return slash == std::string::npos ? name : path.substr(0, slash + 1) + name;
}

/* whether path looks usable as kind: a quick look, on the UI thread; the extraction does the real reading */
bool Launcher_CheckSource(GameSourceKind kind, const char *path) {
    if (kind == GAME_SOURCE_FOLDER)
        return Launcher_HasGameData(path);
    SDL_PathInfo info;
    if (!SDL_GetPathInfo(path, &info) || info.type != SDL_PATHTYPE_FILE)
        return false;
    switch (kind) {
        case GAME_SOURCE_CUE: { /* the raw image is there: the .bin itself, or the one the .cue names */
            std::string bin = Launcher_DiscBinPath(path);
            return !bin.empty() && SDL_GetPathInfo(bin.c_str(), &info) && info.type == SDL_PATHTYPE_FILE;
        }
        case GAME_SOURCE_ISO: { /* an ISO9660 volume: "CD001" in sector 16 of 2048 bytes */
            char id[5] = {0};
            SDL_IOStream *io = SDL_IOFromFile(path, "rb");
            bool found = io && SDL_SeekIO(io, 16 * 2048 + 1, SDL_IO_SEEK_SET) >= 0 && SDL_ReadIO(io, id, 5) == 5 &&
                         SDL_memcmp(id, "CD001", 5) == 0;
            if (io)
                SDL_CloseIO(io);
            return found;
        }
        default:
            return false;
    }
}

/* the banner's height on a window w wide: it fills the width at 16:9 */
float Launcher_BannerHeight(float w) {
    return w * 9.0f / 16.0f;
}

/* the large font, loaded with the default one in main */
static ImFont *s_bigFont;

/* text to be noticed: large, bold (drawn twice, a pixel apart: the font has no bold) and amber, wrapped to the width */
void Launcher_Warning(const char *text) {
    ImGui::PushFont(s_bigFont);
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const float wrap = ImGui::GetContentRegionAvail().x - 1;
    const ImU32 colour = ImGui::GetColorU32(ImVec4(1, 0.72f, 0.25f, 1));
    ImDrawList *draw = ImGui::GetWindowDrawList();
    draw->AddText(0, 0, pos, colour, text, 0, wrap);
    draw->AddText(0, 0, ImVec2(pos.x + 1, pos.y), colour, text, 0, wrap);
    ImGui::Dummy(ImVec2(wrap + 1, ImGui::CalcTextSize(text, 0, false, wrap).y));
    ImGui::PopFont();
}

/* the banner, edge to edge at the top of the window (the part that moves it: Launcher_HitTest) */
float Launcher_DrawBanner(const LauncherState &s) {
    const ImVec2 size = ImGui::GetIO().DisplaySize;
    const float height = Launcher_BannerHeight(size.x);
    if (s.banner) {
        ImDrawList *draw = ImGui::GetWindowDrawList();
        draw->PushClipRect(ImVec2(0, 0), size); /* past the window's padding, which clips by default */
        draw->AddImage((ImTextureID) s.banner, ImVec2(0, 0), ImVec2(size.x, height));
        draw->PopClipRect();
    }
    return height;
}

/* whether the first launch's setup is needed: the files the launcher cannot work without are missing */
static bool Launcher_NeedsSetup(const LauncherState &s) {
    /* TODO: the other files to check */
    //return true;
    return !s.hasGameData;
}

/* the popup drawn this frame, in window coordinates (Launcher_SetPopupRect): what it covers of the banner is its own */
static struct {
    bool shown;
    float x, y, w, h;
} s_popupRect, s_popupRectDrawing;

void Launcher_SetPopupRect(float x, float y, float w, float h) {
    s_popupRectDrawing = {true, x, y, w, h};
}

/* the window has no title bar, so the banner moves it: the part of it no popup is drawn over */
static SDL_HitTestResult Launcher_HitTest(SDL_Window *window, const SDL_Point *point, void *) {
    int w = 0, h = 0;
    SDL_GetWindowSize(window, &w, &h);
    if (s_popupRect.shown && point->x >= s_popupRect.x && point->x < s_popupRect.x + s_popupRect.w &&
        point->y >= s_popupRect.y && point->y < s_popupRect.y + s_popupRect.h)
        return SDL_HITTEST_NORMAL;
    return point->y < Launcher_BannerHeight((float) w) ? SDL_HITTEST_DRAGGABLE : SDL_HITTEST_NORMAL;
}

int main(int argc, char **argv) {
    if (argc == 2 && SDL_strcmp(argv[1], "--standalone-launch") == 0) {
        const char *gameDir = SDL_getenv("SDW_GAME_DIR");
        if (!gameDir || !Launcher_HasGameData(gameDir) || !SDL_Init(0)) {
            SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "SheepDogVR: game directory or SDL unavailable");
            return 1;
        }
        GameOptions options;
        Options_SetDefaults(&options);
        Options_LoadSaved(&options);
        SDL_strlcpy(options.exeDir, gameDir, sizeof(options.exeDir));
        SDL_strlcpy(options.renderer, "d3d12", sizeof(options.renderer));
        options.startLevel = -1;
        const int result = Launcher_StartGame(options) ? 0 : 1;
        SDL_Quit();
        return result;
    }
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Sheep, Dog 'n' Wolf: Rewooled", SDL_GetError(), 0);
        return 1;
    }
    if (SDL_getenv("SDW_LAUNCHER_RESUME_PROTOCOL_SELF_TEST") &&
        SDL_getenv("SDW_LAUNCHER_RESUME_PROTOCOL_SELF_TEST")[0] == '1') {
        const int result = Launcher_ResumeProtocolSelfTest();
        SDL_Quit();
        return result;
    }
    SDL_Window *window;
    SDL_Renderer *renderer;
    s_pathPickedEvent = SDL_RegisterEvents(1);
    s_updateEvent = SDL_RegisterEvents(1);
    if (!SDL_CreateWindowAndRenderer("Sheep, Dog 'n' Wolf: Rewooled " SDW_VERSION, 460, 631,
                                     SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_BORDERLESS, &window, &renderer)) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Sheep, Dog 'n' Wolf: Rewooled", SDL_GetError(), 0);
        SDL_Quit();
        return 1;
    }
    SDL_Texture *bannerTexture = nullptr;
#ifndef SDW_STANDALONE_WINDOWS_PACKAGE
    if (SDL_Surface *banner = SDL_LoadPNG_IO(SDL_IOFromConstMem(g_sdwBannerPng, sizeof(g_sdwBannerPng)), true)) {
        bannerTexture = SDL_CreateTextureFromSurface(renderer, banner);
        SDL_DestroySurface(banner);
    }
    if (bannerTexture)
        SDL_SetTextureScaleMode(bannerTexture, SDL_SCALEMODE_LINEAR);
    else
        SDL_Log("banner: %s", SDL_GetError());
#endif
    SDL_SetRenderVSync(renderer, 1);
    SDL_SetWindowHitTest(window, Launcher_HitTest, 0);
    App_SetWindowIcon(window);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO &io = ImGui::GetIO();
    io.IniFilename = 0; /* nothing to remember: the options are saved on Play */
    ImGui::StyleColorsDark();
    {
        /* the font rasterised at the screen's pixel density, drawn at its logical size */
        float density = SDL_GetWindowPixelDensity(window);
        ImFontConfig font;
#ifdef SDW_STANDALONE_WINDOWS_PACKAGE
        font.SizePixels = 16.0f * (density > 0 ? density : 1.0f);
        s_bigFont = io.Fonts->AddFontDefault(&font);
#else
        font.FontDataOwnedByAtlas = false; /* the embedded array, never freed */
        io.Fonts->AddFontFromMemoryTTF((void *) g_sdwLauncherFont, (int) sizeof(g_sdwLauncherFont),
                                       16.0f * (density > 0 ? density : 1.0f), &font);
        /* the same, larger, for warnings (Launcher_Warning) */
        s_bigFont = io.Fonts->AddFontFromMemoryTTF((void *) g_sdwLauncherFont, (int) sizeof(g_sdwLauncherFont),
                                                   20.0f * (density > 0 ? density : 1.0f), &font);
#endif
        io.FontGlobalScale = 1.0f / (density > 0 ? density : 1.0f);
        ImGuiStyle &style = ImGui::GetStyle();
        style.WindowPadding = ImVec2(16, 14);
        style.FramePadding = ImVec2(8, 5);
        style.ItemSpacing = ImVec2(8, 8);
        style.WindowRounding = 0;
        style.WindowBorderSize = 0;
        /* soft buttons: a faint fill and border that light up under the mouse */
        style.FrameBorderSize = 1;
        style.FrameRounding = 0;
        style.Colors[ImGuiCol_WindowBg] = ImVec4(0.078f, 0.078f, 0.094f, 1);
        style.Colors[ImGuiCol_Text] = ImVec4(0.92f, 0.92f, 0.94f, 1);
        style.Colors[ImGuiCol_Border] = ImVec4(1, 1, 1, 0.10f);
        style.Colors[ImGuiCol_Button] = ImVec4(0.13f, 0.13f, 0.16f, 1);
        style.Colors[ImGuiCol_ButtonHovered] = ImVec4(0.19f, 0.19f, 0.23f, 1);
        style.Colors[ImGuiCol_ButtonActive] = ImVec4(0.24f, 0.24f, 0.29f, 1);
        /* progress bars (the setup's extraction): the Play button's pink on the buttons' fill */
        style.Colors[ImGuiCol_PlotHistogram] = ImVec4(0.80f, 0.22f, 0.42f, 1);
        style.Colors[ImGuiCol_FrameBg] = ImVec4(0.13f, 0.13f, 0.16f, 1);
        /* the popups and their widgets in the same greys and pink, not Dear ImGui's blue */
        style.Colors[ImGuiCol_FrameBgHovered] = ImVec4(0.19f, 0.19f, 0.23f, 1);
        style.Colors[ImGuiCol_FrameBgActive] = ImVec4(0.24f, 0.24f, 0.29f, 1);
        style.Colors[ImGuiCol_PopupBg] = ImVec4(0.10f, 0.10f, 0.12f, 1);
        style.Colors[ImGuiCol_TitleBg] = ImVec4(0.13f, 0.13f, 0.16f, 1);
        style.Colors[ImGuiCol_TitleBgActive] = ImVec4(0.13f, 0.13f, 0.16f, 1);
        style.Colors[ImGuiCol_Header] = ImVec4(0.24f, 0.24f, 0.29f, 1);
        style.Colors[ImGuiCol_HeaderHovered] = ImVec4(0.19f, 0.19f, 0.23f, 1);
        style.Colors[ImGuiCol_HeaderActive] = ImVec4(0.24f, 0.24f, 0.29f, 1);
        style.Colors[ImGuiCol_CheckMark] = ImVec4(0.88f, 0.30f, 0.50f, 1);
        style.Colors[ImGuiCol_ModalWindowDimBg] = ImVec4(0, 0, 0, 0.6f);
    }
    ImGui_ImplSDL3_InitForSDLRenderer(window, renderer);
    ImGui_ImplSDLRenderer3_Init(renderer);

    LauncherState state = {};
    state.window = window;
    state.banner = bannerTexture;
    Options_SetDefaults(&state.options);
    Options_LoadSaved(&state.options);
    if (const char *gameDir = SDL_getenv("SDW_GAME_DIR"); gameDir && gameDir[0])
        SDL_strlcpy(state.options.exeDir, gameDir, sizeof(state.options.exeDir));
    if (const char *renderer = SDL_getenv("SDW_LAUNCHER_RENDERER"); renderer && renderer[0])
        SDL_strlcpy(state.options.renderer, renderer, sizeof(state.options.renderer));

    /* the update check runs while the launcher is open; a newer release shows under the buttons */
    if (state.options.checkUpdates)
        UpdateCheck_Start(SDW_REPOSITORY, SDW_VERSION, s_updateEvent);

    state.renderers = Launcher_AvailableRenderers();
    for (size_t i = 0; i < state.renderers.size(); i++)
        if (strcmp(state.renderers[i]->name, state.options.renderer) == 0)
            state.rendererIndex = (int) i;
    state.resolutions = Launcher_Resolutions(state.options);
    for (size_t i = 0; i < state.resolutions.size(); i++)
        if (state.resolutions[i].w == state.options.width && state.resolutions[i].h == state.options.height)
            state.resolutionIndex = (int) i;
    state.scenes = s_scenes;
    state.sceneCount = (int) (sizeof(s_scenes) / sizeof(s_scenes[0]));
    for (int i = 0; i < state.sceneCount; i++)
        if (s_scenes[i].id == state.options.startLevel)
            state.sceneIndex = i;
    state.fullscreen = state.options.fullscreen != 0;
    state.hasGameData = Launcher_HasGameData(state.options.exeDir[0] ? state.options.exeDir
                                                                      : Launcher_DefaultGameDir().c_str());
    state.sourceKind = GAME_SOURCE_FOLDER;
    state.sourcePath = state.options.exeDir[0] ? state.options.exeDir : Launcher_DefaultGameDir();
    state.sourceValid = state.sourceReady = state.hasGameData;
    state.outputDir = Save_Dir(); /* the extracted game beside the settings and saves */
    state.screen = Launcher_NeedsSetup(state) ? LAUNCHER_SCREEN_SETUP : LAUNCHER_SCREEN_MAIN;
    if (SDL_getenv("SDW_LAUNCHER_RESUME_SELF_TEST") &&
        SDL_getenv("SDW_LAUNCHER_RESUME_SELF_TEST")[0] == '1') {
        state.play = true;
        SDL_Log("SheepLauncher: resume protocol self-test autoplay enabled");
    }

    bool running = true;
    while (running) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            ImGui_ImplSDL3_ProcessEvent(&e);
            if (e.type == SDL_EVENT_QUIT || e.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED)
                running = false;
            if (e.type == s_updateEvent) {
                state.update = *(UpdateCheckResult *) e.user.data1;
                UpdateCheck_Free(e.user.data1);
                state.updateShown = true;
            }
            if (e.type == s_pathPickedEvent) {
                state.picking = false;
                if (e.user.data1) {
                    const char *path = (const char *) e.user.data1;
                    if (e.user.code == PICKED_EXPORT_FOLDER || e.user.code == PICKED_EXPORT_ISO) {
                        /* the Language Export page's source: a .cue is read through the .bin it names */
                        state.exportSource = e.user.code == PICKED_EXPORT_ISO ? Launcher_DiscBinPath(path) : path;
                        state.exportSourceChanged = true;
                    } else if (e.user.code == PICKED_EXPORT_OUTPUT) {
                        state.exportOutput = path;
                    } else if (e.user.code == PICKED_OUTPUT_DIR) { /* where a disc image goes: not the source */
                        state.outputDir = path;
                    } else if (e.user.code == PICKED_FOLDER) {
                        state.sourcePath = path; /* the game folder itself */
                        SDL_strlcpy(state.options.exeDir, path, sizeof(state.options.exeDir));
                        state.hasGameData = Launcher_HasGameData(state.options.exeDir);
                        state.sourceKind = GAME_SOURCE_FOLDER;
                        state.sourceValid = state.sourceReady = state.hasGameData;
                    } else { /* a disc image, extracted into a game folder by the setup */
                        state.sourcePath = path;
                        state.sourceKind = Launcher_DiscImageKind(path);
                        state.sourceValid = Launcher_CheckSource(state.sourceKind, path);
                        state.sourceReady = false;
                    }
                    SDL_free(e.user.data1);
                }
            }
        }
        state.controllers = Launcher_Controllers();

        ImGui_ImplSDLRenderer3_NewFrame();
        ImGui_ImplSDL3_NewFrame();
        ImGui::NewFrame();
        s_popupRectDrawing.shown = false; /* the popups drawn this frame set it (Popup_Begin) */
        ImGui::SetNextWindowPos(ImVec2(0, 0));
        ImGui::SetNextWindowSize(io.DisplaySize);
        ImGui::Begin("launcher", 0,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);
        if (state.screen == LAUNCHER_SCREEN_SETUP)
            ScreenSetup_Draw(state);
        else
            ScreenMain_Draw(state);
        if (state.play || state.quit)
            running = false;

        ImGui::End();
        ImGui::Render();
        SDL_SetRenderScale(renderer, io.DisplayFramebufferScale.x, io.DisplayFramebufferScale.y);
        SDL_SetRenderDrawColor(renderer, 20, 20, 24, 255);
        SDL_RenderClear(renderer);
        ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), renderer);
        SDL_RenderPresent(renderer);
        s_popupRect = s_popupRectDrawing; /* what the drag area leaves out until the next frame is drawn */
    }

    UpdateCheck_Stop(); /* a check still waiting for GitHub ends here, before the game starts and SDL quits */
    Extract_Shutdown();
    PopupLangExport_Shutdown();

    if (state.play && !state.renderers.empty()) {
        strncpy(state.options.renderer, state.renderers[state.rendererIndex]->name, sizeof(state.options.renderer) - 1);
        state.options.width = state.resolutions[state.resolutionIndex].w;
        state.options.height = state.resolutions[state.resolutionIndex].h;
        state.options.fullscreen = state.fullscreen;
        state.options.startLevel = s_scenes[state.sceneIndex].id;
        Options_Save(&state.options);
        Launcher_StartGame(state.options);
    }

    ImGui_ImplSDLRenderer3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
    if (bannerTexture) {

        SDL_DestroyTexture(bannerTexture);

    }

    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
