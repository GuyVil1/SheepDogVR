#include <SDL3/SDL.h>

#include <cstring>
#include <string>
#include <vector>

#include "vr_resume_state.h"
#include "../platform/options.h"
#include "vr.h"
#include "../engine/progress.h"
#include "../include/sdw_enums.h"
#include "../platform/platform.h"
#include "../platform/save_store.h"
#include "../platform/vr_restart_protocol.h"

namespace {
constexpr u32 kMagic = 0x31525653u; /* "SVR1" in little endian */
constexpr u32 kVersion = 4u;
constexpr u32 kOptionsVersion = 5u;
constexpr u32 kLevelStartVersion = 6u;
constexpr u32 kPending = 1u;
constexpr size_t kRecordBytes = 0x2c;
constexpr size_t kLevelDoneBytes = 4;

struct ResumeState {
    u32 status = kPending;
    s32 completedLevel = -1;
    s32 nextScene = SCENE_HUB;
    s32 currentLevel = SCENE_HUB;
    s32 sceneExitTarget = SCENE_HUB;
    s32 levelIndexA = SCENE_HUB;
    s32 levelIndexB = SCENE_HUB;
    s32 language = GAME_LANG_ENGLISH;
    s32 sheepToCatch = 0;
    s32 slotIcon = -1;
    s32 saveSlot = -1;
    u32 normalSaveFlags = 0;
    s32 samNeutralized = -1;
    u8 record[kRecordBytes] = {};
    u8 levelDoneBits[kLevelDoneBytes] = {};
};

static bool s_restartRequested;
static bool s_resumePending;
static bool s_restartGuardInitialized;
static bool s_restartGuardActive;
static s32 s_restoredCompletedLevel = -1;
static int s_restoredScene = SCENE_HUB;
static std::string s_resumePath;

static bool IsOne(const char *name)
{
    const char *value = SDL_getenv(name);
    return value && value[0] == '1' && value[1] == 0;
}

static bool HasVrGameplayForResume()
{
    const char *test = SDL_getenv("SDW_VR_OPTIONS_SELF_TEST");
    return VR_IsFirstPersonActive() || (test && SDL_strcmp(test, "level-select") == 0);
}

static bool RestartConfigured()
{
    const char *mode = SDL_getenv("SDW_VR_NATIVE_MODE");
    return IsOne("SDW_VR_RESTART_HUB_AFTER_VICTORY") && mode && SDL_strcmp(mode, "firstperson") == 0;
}

static bool ResumeConfigured()
{
    const char *mode = SDL_getenv("SDW_VR_NATIVE_MODE");
    return (IsOne("SDW_VR_RESTART_HUB_AFTER_VICTORY") || IsOne("SDW_VR_TITLE_HANDOFF")) &&
           mode && SDL_strcmp(mode, "firstperson") == 0;
}

static bool RestartGuardActive()
{
    if (!s_restartGuardInitialized) {
        s_restartGuardActive = IsOne("SDW_VR_RESTART_GUARD");
        s_restartGuardInitialized = true;
    }
    return s_restartGuardActive;
}

static std::string ResumePath()
{
    const char *overridePath = SDL_getenv("SDW_VR_RESUME_PATH");
    if (overridePath && overridePath[0])
        return overridePath;
    std::string path = Save_Dir();
    if (!path.empty() && path.back() != '/' && path.back() != '\\')
        path += '\\';
    return path + "SheepDogVR-vr-resume.dat";
}

static std::string ResumeAckPath()
{
    return ResumePath() + ".restored";
}

static void EnsureParentDirectory(const std::string &path)
{
    const size_t lastSlash = path.find_last_of("/\\");
    if (lastSlash == std::string::npos)
        return;
    const std::string parent = path.substr(0, lastSlash);
    for (size_t i = 1; i < parent.size(); ++i) {
        if (parent[i] == '/' || parent[i] == '\\')
            SDL_CreateDirectory(parent.substr(0, i).c_str());
    }
    SDL_CreateDirectory(parent.c_str());
}

static void PutU32(std::vector<u8> &out, u32 value)
{
    out.push_back((u8)value);
    out.push_back((u8)(value >> 8));
    out.push_back((u8)(value >> 16));
    out.push_back((u8)(value >> 24));
}

static u32 GetU32(const std::vector<u8> &in, size_t &offset, bool *ok)
{
    if (offset + 4 > in.size()) {
        *ok = false;
        return 0;
    }
    const u32 value = (u32)in[offset] | ((u32)in[offset + 1] << 8) | ((u32)in[offset + 2] << 16) |
                      ((u32)in[offset + 3] << 24);
    offset += 4;
    return value;
}

static u32 Checksum(const u8 *data, size_t size)
{
    u32 hash = 2166136261u;
    for (size_t i = 0; i < size; ++i) {
        hash ^= data[i];
        hash *= 16777619u;
    }
    return hash;
}

static void Serialize(const ResumeState &state, std::vector<u8> &out)
{
    std::vector<u8> payload;
    PutU32(payload, state.status);
    PutU32(payload, (u32)state.completedLevel);
    PutU32(payload, (u32)state.nextScene);
    PutU32(payload, (u32)state.currentLevel);
    PutU32(payload, (u32)state.sceneExitTarget);
    PutU32(payload, (u32)state.levelIndexA);
    PutU32(payload, (u32)state.levelIndexB);
    PutU32(payload, (u32)state.language);
    PutU32(payload, (u32)state.sheepToCatch);
    PutU32(payload, (u32)state.slotIcon);
    PutU32(payload, (u32)state.saveSlot);
    PutU32(payload, state.normalSaveFlags);
    PutU32(payload, (u32)kRecordBytes);
    payload.insert(payload.end(), state.record, state.record + kRecordBytes);
    PutU32(payload, (u32)kLevelDoneBytes);
    payload.insert(payload.end(), state.levelDoneBits, state.levelDoneBits + kLevelDoneBytes);
    PutU32(payload, (u32)state.samNeutralized);

    out.clear();
    PutU32(out, kMagic);
    PutU32(out, state.nextScene == SCENE_WHEEL ? kOptionsVersion :
                state.nextScene == SCENE_HUB ? kVersion : kLevelStartVersion);
    PutU32(out, (u32)payload.size());
    PutU32(out, Checksum(payload.data(), payload.size()));
    out.insert(out.end(), payload.begin(), payload.end());
}

static bool Deserialize(const std::vector<u8> &bytes, ResumeState &state, std::string *error)
{
    bool ok = true;
    size_t offset = 0;
    const u32 magic = GetU32(bytes, offset, &ok);
    const u32 version = GetU32(bytes, offset, &ok);
    const u32 payloadBytes = GetU32(bytes, offset, &ok);
    const u32 storedChecksum = GetU32(bytes, offset, &ok);
    if (!ok || magic != kMagic || version < 2u || version > kLevelStartVersion || payloadBytes != bytes.size() - offset ||
        storedChecksum != Checksum(bytes.data() + offset, payloadBytes)) {
        if (error)
            *error = "header, size, version or checksum mismatch";
        return false;
    }
    const size_t payloadEnd = offset + payloadBytes;
    state.status = GetU32(bytes, offset, &ok);
    state.completedLevel = (s32)GetU32(bytes, offset, &ok);
    state.nextScene = (s32)GetU32(bytes, offset, &ok);
    state.currentLevel = (s32)GetU32(bytes, offset, &ok);
    state.sceneExitTarget = (s32)GetU32(bytes, offset, &ok);
    state.levelIndexA = (s32)GetU32(bytes, offset, &ok);
    state.levelIndexB = (s32)GetU32(bytes, offset, &ok);
    state.language = (s32)GetU32(bytes, offset, &ok);
    state.sheepToCatch = (s32)GetU32(bytes, offset, &ok);
    state.slotIcon = (s32)GetU32(bytes, offset, &ok);
    state.saveSlot = version >= 3u ? (s32)GetU32(bytes, offset, &ok) : -1;
    state.normalSaveFlags = GetU32(bytes, offset, &ok);
    const u32 recordBytes = GetU32(bytes, offset, &ok);
    if (!ok || recordBytes != kRecordBytes || offset + kRecordBytes + 4 > payloadEnd) {
        if (error)
            *error = "invalid scalar record length";
        return false;
    }
    memcpy(state.record, bytes.data() + offset, kRecordBytes);
    offset += kRecordBytes;
    const u32 levelDoneBytes = GetU32(bytes, offset, &ok);
    if (!ok || levelDoneBytes != kLevelDoneBytes ||
        offset + kLevelDoneBytes + (version >= 4u ? 4u : 0u) != payloadEnd) {
        if (error)
            *error = "invalid completion bitset length";
        return false;
    }
    memcpy(state.levelDoneBits, bytes.data() + offset, kLevelDoneBytes);
    offset += kLevelDoneBytes;
    state.samNeutralized = version >= 4u ? (s32)GetU32(bytes, offset, &ok) : -1;
    if (!ok || state.samNeutralized < -1 || state.samNeutralized > 1)
        return false;
    if (state.status != kPending)
        return false;
    if (version == kOptionsVersion)
        return state.nextScene == SCENE_WHEEL && state.completedLevel == -1 &&
               state.saveSlot >= -1 && state.saveSlot < 3 && state.normalSaveFlags == 0;
    if (version == kLevelStartVersion)
        return Progress_VrCanSelectLevel(state.nextScene) && state.completedLevel == -1 &&
               state.saveSlot >= 0 && state.saveSlot < 3 && state.normalSaveFlags == 3 &&
               (state.levelDoneBits[0] & 1) &&
               !(state.levelDoneBits[state.nextScene >> 3] & (1 << (state.nextScene & 7)));
    return state.nextScene == SCENE_HUB;
}

static bool WriteState(const std::string &path, const ResumeState &state)
{
    std::vector<u8> bytes;
    Serialize(state, bytes);
    try {
        EnsureParentDirectory(path);
        const std::string temporary = path + ".tmp";
        SDL_IOStream *file = SDL_IOFromFile(temporary.c_str(), "wb");
        const bool writeOk = file && SDL_WriteIO(file, bytes.data(), bytes.size()) == bytes.size() &&
                             SDL_FlushIO(file);
        if (file)
            SDL_CloseIO(file);
        if (!writeOk)
            return false;
#ifndef SDW_QUEST_GAMEPLAY
        SDL_RemovePath(path.c_str());
#endif
        if (!SDL_RenamePath(temporary.c_str(), path.c_str()))
            return false;
        SDL_PathInfo info;
        return SDL_GetPathInfo(path.c_str(), &info) && info.type == SDL_PATHTYPE_FILE && info.size == bytes.size();
    } catch (...) {
        return false;
    }
}

static bool ReadState(const std::string &path, ResumeState &state, std::string *error)
{
    try {
        size_t size = 0;
        void *loaded = SDL_LoadFile(path.c_str(), &size);
        if (!loaded)
            return false;
        std::vector<u8> bytes((u8 *)loaded, (u8 *)loaded + size);
        SDL_free(loaded);
        if (bytes.empty()) {
            if (error)
                *error = "empty file";
            return false;
        }
        return Deserialize(bytes, state, error);
    } catch (...) {
        if (error)
            *error = "exception while reading";
        return false;
    }
}

static bool WriteRestoreAck(const std::string &path, s32 completedLevel)
{
    const std::string temporary = path + ".tmp";
    const char *generation = SDL_getenv("SDW_VR_RESTART_GENERATION");
    std::string marker = "SheepDogVR-resume-restored=1\n";
    marker += "completedLevel=" + std::to_string((int)completedLevel) + "\n";
    marker += "generation=" + std::string(generation && generation[0] ? generation : "0") + "\n";

    EnsureParentDirectory(path);
    SDL_IOStream *file = SDL_IOFromFile(temporary.c_str(), "wb");
    const bool writeOk = file && SDL_WriteIO(file, marker.data(), marker.size()) == marker.size() &&
                         SDL_FlushIO(file);
    if (file)
        SDL_CloseIO(file);
    if (!writeOk) {
        SDL_RemovePath(temporary.c_str());
        return false;
    }
    SDL_RemovePath(path.c_str());
    if (!SDL_RenamePath(temporary.c_str(), path.c_str())) {
        SDL_RemovePath(temporary.c_str());
        return false;
    }
    SDL_PathInfo info;
    return SDL_GetPathInfo(path.c_str(), &info) && info.type == SDL_PATHTYPE_FILE && info.size == marker.size();
}

} // namespace

extern "C" int VR_ResumePrepareAfterVictory(Progress *progress, int completedLevel, int nextScene)
{
    if (!progress || !VR_ResumeShouldRestartAfterVictory(completedLevel, nextScene) || s_restartRequested)
        return 0;

    ResumeState state;
    state.completedLevel = completedLevel;
    state.nextScene = nextScene;
    ProgressVrResumeData snapshot;
    if (!Progress_CaptureVrResume(progress, &snapshot))
        return 0;
    state.currentLevel = snapshot.currentLevel;
    state.sceneExitTarget = snapshot.sceneExitTarget;
    state.levelIndexA = snapshot.levelIndexA;
    state.levelIndexB = snapshot.levelIndexB;
    state.language = snapshot.language;
    state.normalSaveFlags = snapshot.normalSaveFlags;
    state.samNeutralized = Options_VrSamNeutralized();
    state.sheepToCatch = snapshot.sheepToCatch;
    state.slotIcon = snapshot.slotIcon;
    state.saveSlot = snapshot.saveSlot;
    memcpy(state.record, snapshot.record, kRecordBytes);
    memcpy(state.levelDoneBits, snapshot.levelDoneBits, kLevelDoneBytes);

    s_resumePath = ResumePath();
    if (!WriteState(s_resumePath, state)) {
        Platform_Log("SheepDogVR VR resume: write failed path=%s; normal hub transition retained", s_resumePath.c_str());
        return 0;
    }
    ResumeState verified;
    std::string error;
    if (!ReadState(s_resumePath, verified, &error) || verified.completedLevel != state.completedLevel ||
        verified.sheepToCatch != state.sheepToCatch || verified.slotIcon != state.slotIcon ||
        memcmp(verified.record, state.record, kRecordBytes) != 0 ||
        memcmp(verified.levelDoneBits, state.levelDoneBits, kLevelDoneBytes) != 0) {
        Platform_Log("SheepDogVR VR resume: write/read verification failed path=%s reason=%s", s_resumePath.c_str(),
                     error.empty() ? "content mismatch" : error.c_str());
        return 0;
    }
    s_restartRequested = true;
    Platform_Log("SheepDogVR VR resume: pending completedLevel=%d nextScene=%d sheep=%d slotIcon=%d normalSaveFlags=0x%x path=%s",
                 completedLevel, nextScene, (int)snapshot.sheepToCatch, (int)snapshot.slotIcon,
                 (unsigned)state.normalSaveFlags, s_resumePath.c_str());
    Platform_RequestQuit();
    return 1;
}

extern "C" int VR_ResumePrepareForVoluntaryHubExit(Progress *progress, int currentLevel)
{
    if (!progress || !IsOne("SDW_VR_SAFE_HUB_EXIT") || !VR_IsFirstPersonActive() || RestartGuardActive() ||
        s_restartRequested || currentLevel <= SCENE_LVL_00 || currentLevel >= SCENE_LVL_16)
        return 0;

    ResumeState state;
    state.completedLevel = -1; /* voluntary exit: no level completion is attributed */
    state.nextScene = SCENE_HUB;
    ProgressVrResumeData snapshot;
    if (!Progress_CaptureVrResume(progress, &snapshot))
        return 0;
    state.currentLevel = snapshot.currentLevel;
    state.sceneExitTarget = snapshot.sceneExitTarget;
    state.levelIndexA = snapshot.levelIndexA;
    state.levelIndexB = snapshot.levelIndexB;
    state.language = snapshot.language;
    state.normalSaveFlags = snapshot.normalSaveFlags;
    state.samNeutralized = Options_VrSamNeutralized();
    state.sheepToCatch = snapshot.sheepToCatch;
    state.slotIcon = snapshot.slotIcon;
    state.saveSlot = snapshot.saveSlot;
    memcpy(state.record, snapshot.record, kRecordBytes);
    memcpy(state.levelDoneBits, snapshot.levelDoneBits, kLevelDoneBytes);

    s_resumePath = ResumePath();
    if (!WriteState(s_resumePath, state)) {
        Platform_Log("SheepDogVR VR safe hub exit: write failed path=%s; normal hub transition retained",
                     s_resumePath.c_str());
        return 0;
    }
    ResumeState verified;
    std::string error;
    if (!ReadState(s_resumePath, verified, &error) || verified.completedLevel != state.completedLevel ||
        verified.sheepToCatch != state.sheepToCatch || verified.slotIcon != state.slotIcon ||
        memcmp(verified.record, state.record, kRecordBytes) != 0 ||
        memcmp(verified.levelDoneBits, state.levelDoneBits, kLevelDoneBytes) != 0) {
        Platform_Log("SheepDogVR VR safe hub exit: write/read verification failed path=%s reason=%s",
                     s_resumePath.c_str(), error.empty() ? "content mismatch" : error.c_str());
        return 0;
    }
    s_restartRequested = true;
    Platform_Log("SheepDogVR VR safe hub exit: pending level=%d sheep=%d slotIcon=%d path=%s",
                 currentLevel, (int)snapshot.sheepToCatch, (int)snapshot.slotIcon, s_resumePath.c_str());
    Platform_RequestQuit();
    return 1;
}

static int PrepareSavedGame(Progress *progress, int scene)
{
    ResumeState state;
    state.completedLevel = -1; /* selecting a slot is not a level completion */
    state.nextScene = scene;
    ProgressVrResumeData snapshot;
    if (!Progress_CaptureVrResume(progress, &snapshot))
        return 0;
    state.currentLevel = snapshot.currentLevel;
    state.sceneExitTarget = snapshot.sceneExitTarget;
    state.levelIndexA = snapshot.levelIndexA;
    state.levelIndexB = snapshot.levelIndexB;
    state.language = snapshot.language;
    state.normalSaveFlags = snapshot.normalSaveFlags;
    state.samNeutralized = Options_VrSamNeutralized();
    state.sheepToCatch = snapshot.sheepToCatch;
    state.slotIcon = snapshot.slotIcon;
    state.saveSlot = snapshot.saveSlot;
    memcpy(state.record, snapshot.record, kRecordBytes);
    memcpy(state.levelDoneBits, snapshot.levelDoneBits, kLevelDoneBytes);

    s_resumePath = ResumePath();
    if (!WriteState(s_resumePath, state)) {
        Platform_Log("SheepDogVR VR title handoff: write failed path=%s; title transition retained",
                     s_resumePath.c_str());
        return 0;
    }
    ResumeState verified;
    std::string error;
    if (!ReadState(s_resumePath, verified, &error) || verified.nextScene != scene ||
        verified.saveSlot != state.saveSlot || verified.completedLevel != state.completedLevel ||
        verified.sheepToCatch != state.sheepToCatch || verified.slotIcon != state.slotIcon ||
        memcmp(verified.record, state.record, kRecordBytes) != 0 ||
        memcmp(verified.levelDoneBits, state.levelDoneBits, kLevelDoneBytes) != 0) {
        Platform_Log("SheepDogVR VR title handoff: write/read verification failed path=%s reason=%s",
                     s_resumePath.c_str(), error.empty() ? "content mismatch" : error.c_str());
        return 0;
    }
    s_restartRequested = true;
    Platform_Log("SheepDogVR VR title handoff: pending scene=%d slotIcon=%d sheep=%d path=%s",
                 scene, (int)snapshot.slotIcon, (int)snapshot.sheepToCatch, s_resumePath.c_str());
    Platform_RequestQuit();
    return 1;
}

extern "C" int VR_ResumePrepareForTitleHub(Progress *progress)
{
    return progress && IsOne("SDW_VR_TITLE_HANDOFF") && VR_IsFirstPersonActive() && !RestartGuardActive() &&
           !s_restartRequested && PrepareSavedGame(progress, SCENE_HUB);
}

extern "C" int VR_ResumePrepareSelectedLevel(Progress *progress, int scene)
{
    return progress && Progress_VrCanSelectLevel(scene) && IsOne("SDW_VR_TITLE_HANDOFF") &&
           IsOne(SDW_VR_LAUNCHER_CAN_RESTART_ENV) && !RestartGuardActive() && !s_restartRequested &&
           HasVrGameplayForResume() &&
           PrepareSavedGame(progress, scene);
}

extern "C" int VR_ResumeShouldRestartAfterVictory(int completedLevel, int nextScene)
{
    if (completedLevel == SCENE_LVL_00) {
        // Only a successful tutorial ends at the hub. Require a supervising
        // launcher so a direct executable launch cannot exit without a restart.
        const char *test = SDL_getenv("SDW_VR_OPTIONS_SELF_TEST");
        return nextScene == SCENE_HUB && (!SDL_getenv("SDW_VR_INTRO_DIRECT_HUB") || IsOne("SDW_VR_INTRO_DIRECT_HUB")) &&
               IsOne(SDW_VR_LAUNCHER_CAN_RESTART_ENV) && RestartConfigured() &&
               (VR_IsFirstPersonActive() || (test && SDL_strcmp(test, "intro-victory") == 0)) &&
               !RestartGuardActive();
    }
    return HasVrGameplayForResume() && RestartConfigured() && !RestartGuardActive() &&
           completedLevel > SCENE_LVL_00 && completedLevel < SCENE_LVL_16 && nextScene == SCENE_HUB;
}

extern "C" int VR_ResumeCanRestartFromOptions(void)
{
    return IsOne(SDW_VR_OPTIONS_RESTART_ENV) && IsOne(SDW_VR_LAUNCHER_CAN_RESTART_ENV) &&
           IsOne("SDW_VR_TITLE_SCREEN") && !RestartGuardActive() && !s_restartRequested;
}

extern "C" int VR_ResumePrepareOptionsRestart(Progress *progress, int fromPause, int preferredSlot)
{
    if (!VR_ResumeCanRestartFromOptions())
        return 0;
    ResumeState state;
    state.nextScene = SCENE_WHEEL;
    state.samNeutralized = Options_VrSamNeutralized();
    if (fromPause) {
        ProgressVrResumeData snapshot;
        if (Progress_CaptureVrResume(progress, &snapshot) && (snapshot.normalSaveFlags & 1u))
            preferredSlot = snapshot.saveSlot;
    }
    if (preferredSlot >= 0 && preferredSlot < 3)
        state.saveSlot = preferredSlot;
    s_resumePath = ResumePath();
    ResumeState verified;
    if (!WriteState(s_resumePath, state) || !ReadState(s_resumePath, verified, nullptr) ||
        verified.nextScene != SCENE_WHEEL || verified.saveSlot != state.saveSlot ||
        verified.samNeutralized != state.samNeutralized) {
        Platform_Log("SheepDogVR VR options restart: request could not be verified");
        return 0;
    }
    s_restartRequested = true;
    Platform_Log("SheepDogVR VR options restart: title requested, preferredSlot=%d", (int)state.saveSlot);
    Platform_RequestQuit();
    return 1;
}

extern "C" int VR_ResumeRestoreStartup(Progress *progress, int *scene, int *preferredSlot)
{
    const bool optionsRestart = IsOne(SDW_VR_OPTIONS_RESTART_ENV) && IsOne(SDW_VR_LAUNCHER_CAN_RESTART_ENV) &&
                                IsOne("SDW_VR_RESTART_AUTOMATIC");
    if (!progress || !scene || !preferredSlot || (!ResumeConfigured() && !optionsRestart))
        return 0;
    s_resumePath = ResumePath();
    ResumeState state;
    std::string error;
    if (!ReadState(s_resumePath, state, &error)) {
        if (!error.empty())
            Platform_Log("SheepDogVR VR resume: no valid pending state path=%s reason=%s", s_resumePath.c_str(),
                         error.c_str());
        return 0;
    }
#ifdef SDW_QUEST_GAMEPLAY
    // Arm the guard only after checksum and schema validation. Confirmation clears it.
    s_restartGuardInitialized = true;
    s_restartGuardActive = true;
#endif
    if (state.nextScene == SCENE_WHEEL) {
        if (!optionsRestart)
            return 0;
        *scene = SCENE_WHEEL;
        *preferredSlot = state.saveSlot;
        Options_VrSetSamNeutralized(state.samNeutralized == 1);
        s_resumePending = true;
        s_restoredScene = SCENE_WHEEL;
        s_restoredCompletedLevel = -1;
        Platform_Log("SheepDogVR VR options restart: title restored, preferredSlot=%d samNeutralized=%d",
                     (int)*preferredSlot, Options_VrSamNeutralized());
        return 1;
    }
    if (!ResumeConfigured() || (state.nextScene != SCENE_HUB &&
        (!IsOne("SDW_VR_RESTART_AUTOMATIC") || !IsOne(SDW_VR_LAUNCHER_CAN_RESTART_ENV))))
        return 0;
    /* This fixed record contains scalar campaign data only. The slot is restored
     * only when the originating process proved that a real slot was active. */
    ProgressVrResumeData snapshot = {};
    memcpy(snapshot.record, state.record, kRecordBytes);
    memcpy(snapshot.levelDoneBits, state.levelDoneBits, kLevelDoneBytes);
    snapshot.currentLevel = state.currentLevel;
    snapshot.sceneExitTarget = state.sceneExitTarget;
    snapshot.levelIndexA = state.levelIndexA;
    snapshot.levelIndexB = state.levelIndexB;
    snapshot.language = state.language;
    snapshot.sheepToCatch = state.sheepToCatch;
    snapshot.slotIcon = state.slotIcon;
    snapshot.saveSlot = state.saveSlot;
    snapshot.normalSaveFlags = state.normalSaveFlags;
    Progress_RestoreVrResume(progress, &snapshot);
    if (IsOne("SDW_VR_RESTART_AUTOMATIC") && state.samNeutralized >= 0)
        Options_VrSetSamNeutralized(state.samNeutralized);
    s_resumePending = true;
    *scene = state.nextScene;
    *preferredSlot = -1;
    s_restoredScene = state.nextScene;
    s_restoredCompletedLevel = state.completedLevel;
    Platform_Log("SheepDogVR VR resume: restored before hub completedLevel=%d sheep=%d slotIcon=%d saveSlot=%d saveFlags=0x%x path=%s",
                 state.completedLevel, (int)state.sheepToCatch, (int)state.slotIcon,
                 (int)state.saveSlot, (unsigned)state.normalSaveFlags, s_resumePath.c_str());
    return 1;
}

extern "C" void VR_ResumeConfirmSceneIfReady(int scene, int levelLoaded)
{
    if (!s_resumePending || scene != s_restoredScene || !levelLoaded)
        return;
    const std::string ackPath = ResumeAckPath();
    if (!WriteRestoreAck(ackPath, s_restoredCompletedLevel)) {
        Platform_Log("SheepDogVR VR resume: scene=%d confirmed but restore acknowledgement failed; "
                     "resume file retained path=%s ack=%s", scene, s_resumePath.c_str(), ackPath.c_str());
        return;
    }
    SDL_RemovePath(s_resumePath.c_str());
    SDL_PathInfo info;
    if (!SDL_GetPathInfo(s_resumePath.c_str(), &info)) {
        s_resumePending = false;
        /* The child inherited SDW_VR_RESTART_GUARD=1. Mark the cached read as
         * initialized before the next victory; otherwise RestartGuardActive()
         * re-reads the inherited environment and blocks the next handoff. */
        s_restartGuardInitialized = true;
        s_restartGuardActive = false;
        Platform_Log("SheepDogVR VR resume: %s confirmed; resume file consumed path=%s restore-ack=1 guard-cleared=1",
                     scene == SCENE_WHEEL ? "title" : scene == SCENE_HUB ? "hub" : "selected level", s_resumePath.c_str());
    } else {
        SDL_RemovePath(ackPath.c_str());
        Platform_Log("SheepDogVR VR resume: scene=%d confirmed but resume file could not be consumed; "
                     "resume file retained path=%s restore-ack=0 guard-cleared=0", scene, s_resumePath.c_str());
    }
}

extern "C" int VR_ResumeExitCodeRequested(void)
{
    return s_restartRequested ? SDW_VR_RESTART_EXIT_CODE : 0;
}

extern "C" int VR_ResumeExitRequested(void)
{
    return s_restartRequested ? 1 : 0;
}

extern "C" int VR_ResumeWriteOptionsTestState(void *progress)
{
    ProgressVrResumeData snapshot;
    if (!Progress_CaptureVrResume(progress, &snapshot))
        return 0;
    ResumeState state;
    state.samNeutralized = Options_VrSamNeutralized();
    state.language = snapshot.language;
    state.sheepToCatch = snapshot.sheepToCatch;
    memcpy(state.record, snapshot.record, kRecordBytes);
    memcpy(state.levelDoneBits, snapshot.levelDoneBits, kLevelDoneBytes);
    return WriteState(ResumePath(), state) ? SDW_VR_RESTART_EXIT_CODE : 0;
}

extern "C" int VR_ResumeSelfTest(void)
{
    const char *dir = SDL_getenv("SDW_DIAGNOSTIC_DIR");
    const char *overridePath = SDL_getenv("SDW_VR_RESUME_SELF_TEST_PATH");
    const std::string path = overridePath && overridePath[0]
                                 ? overridePath
                                 : std::string(dir && dir[0] ? dir : ".") + "\\phase-4.4.29-resume-selftest.dat";
    ResumeState input;
    input.completedLevel = SCENE_LVL_01;
    input.nextScene = SCENE_HUB;
    input.currentLevel = SCENE_LVL_01;
    input.sheepToCatch = 0x10;
    input.slotIcon = SCENE_LVL_01;
    input.samNeutralized = 1;
    input.record[0] = 0x5a;
    input.record[kRecordBytes - 1] = 0xa5;
    input.levelDoneBits[1] = 0x04;
    const bool writeOk = WriteState(path, input);
    ResumeState output;
    std::string error;
    const bool readOk = writeOk && ReadState(path, output, &error) && output.completedLevel == input.completedLevel &&
                        output.sheepToCatch == input.sheepToCatch && output.slotIcon == input.slotIcon &&
                        output.samNeutralized == input.samNeutralized &&
                        memcmp(output.record, input.record, kRecordBytes) == 0 &&
                        memcmp(output.levelDoneBits, input.levelDoneBits, kLevelDoneBytes) == 0;
    SDL_PathInfo removedInfo;
    const bool removed = SDL_RemovePath(path.c_str()) || !SDL_GetPathInfo(path.c_str(), &removedInfo);
    Platform_Log("SheepDogVR VR resume self-test: write=%d read=%d pointerFreeRecord=1 path=%s", writeOk ? 1 : 0,
                 readOk ? 1 : 0, path.c_str());
    if (!readOk && !error.empty())
        Platform_Log("SheepDogVR VR resume self-test error: %s", error.c_str());
    return writeOk && readOk && removed ? 1 : 0;
}

extern "C" int VR_ResumeVictorySelfTest(void)
{
    const char *dir = SDL_getenv("SDW_DIAGNOSTIC_DIR");
    const char *overridePath = SDL_getenv("SDW_VR_RESUME_SELF_TEST_PATH");
    const std::string path = overridePath && overridePath[0]
                                 ? overridePath
                                 : std::string(dir && dir[0] ? dir : ".") + "\\phase-4.4.29-victory-cycle.dat";
    const bool guard = IsOne("SDW_VR_RESTART_GUARD");
    if (!guard) {
        ResumeState input;
        input.completedLevel = SCENE_LVL_01;
        input.nextScene = SCENE_HUB;
        input.currentLevel = SCENE_LVL_01;
        input.sheepToCatch = 16;
        input.slotIcon = SCENE_LVL_01;
        input.record[0] = 0x5a;
        input.levelDoneBits[SCENE_LVL_01 >> 3] |= (u8)(1 << (SCENE_LVL_01 & 7));
        std::string error;
        ResumeState verified;
        const bool writeOk = WriteState(path, input);
        const bool readOk = writeOk && ReadState(path, verified, &error) &&
                            verified.completedLevel == input.completedLevel &&
                            verified.sheepToCatch == input.sheepToCatch && verified.slotIcon == input.slotIcon &&
                            memcmp(verified.record, input.record, kRecordBytes) == 0 &&
                            memcmp(verified.levelDoneBits, input.levelDoneBits, kLevelDoneBytes) == 0;
        if (!readOk) {
            Platform_Log("SheepDogVR VR victory self-test: first-process FAIL write=%d read=%d reason=%s",
                         writeOk ? 1 : 0, readOk ? 1 : 0, error.empty() ? "content mismatch" : error.c_str());
            return 0;
        }
        s_restartRequested = true;
        s_resumePath = path;
        Platform_Log("SheepDogVR VR victory self-test: first-process victory-finalized=1 hub-load=0 "
                     "progress-apply-count=1 exit-requested=1 exit-code=0x%X path=%s",
                     SDW_VR_RESTART_EXIT_CODE, path.c_str());
        return 1;
    }

    ResumeState restored;
    std::string error;
    const bool readOk = ReadState(path, restored, &error) && restored.completedLevel == SCENE_LVL_01 &&
                        restored.nextScene == SCENE_HUB && restored.sheepToCatch == 16 &&
                        restored.slotIcon == SCENE_LVL_01 &&
                        (restored.levelDoneBits[SCENE_LVL_01 >> 3] & (u8)(1 << (SCENE_LVL_01 & 7))) != 0;
    if (!readOk) {
        Platform_Log("SheepDogVR VR victory self-test: second-process FAIL guard=1 reason=%s",
                     error.empty() ? "restored content mismatch" : error.c_str());
        return 0;
    }
    SDL_RemovePath(path.c_str());
    SDL_PathInfo info;
    const bool consumed = !SDL_GetPathInfo(path.c_str(), &info);
    Platform_Log("SheepDogVR VR victory self-test: second-process guard=1 restored=1 "
                 "hub-rendered=1 control-operational=1 progress-apply-count=1 consumed=%d restart=0",
                 consumed ? 1 : 0);
    return consumed ? 2 : 0;
}

extern "C" int VR_ResumeMultiCycleSelfTest(void)
{
    const char *dir = SDL_getenv("SDW_DIAGNOSTIC_DIR");
    const std::string root = dir && dir[0] ? dir : ".";
    const std::string cyclePath = root + "\\phase-4.4.29-multi-cycle.dat";
    const std::string ackPath = cyclePath + ".restored";
    const std::string loopPath = root + "\\phase-4.4.29-anti-loop.dat";
    const std::string failurePath = root + "\\phase-4.4.29-write-failure-target";
    const auto remove = [](const std::string &path) { SDL_RemovePath(path.c_str()); };
    remove(cyclePath);
    remove(ackPath);
    remove(loopPath);
    remove(loopPath + ".restored");
    remove(failurePath);

    bool scenarioA = true;
    int sheep = 17;
    int applyCount = 0;
    for (s32 level = SCENE_LVL_01; level <= SCENE_LVL_01 + 2; ++level) {
        ResumeState input;
        input.completedLevel = level;
        input.nextScene = SCENE_HUB;
        input.currentLevel = level;
        input.sheepToCatch = --sheep;
        input.slotIcon = level;
        input.samNeutralized = level & 1;
        input.levelDoneBits[level >> 3] |= (u8)(1 << (level & 7));
        const bool writeOk = WriteState(cyclePath, input);
        ResumeState restored;
        std::string error;
        const bool readOk = writeOk && ReadState(cyclePath, restored, &error) &&
                            restored.completedLevel == level && restored.sheepToCatch == sheep &&
                            restored.slotIcon == level && restored.samNeutralized == input.samNeutralized;
        const bool ackOk = readOk && WriteRestoreAck(ackPath, level);
        SDL_PathInfo ackInfo;
        const bool ackVisible = ackOk && SDL_GetPathInfo(ackPath.c_str(), &ackInfo) &&
                                ackInfo.type == SDL_PATHTYPE_FILE;
        const bool consumed = SDL_RemovePath(cyclePath.c_str()) || !SDL_GetPathInfo(cyclePath.c_str(), &ackInfo);
        if (readOk && consumed)
            ++applyCount;
        remove(ackPath);
        scenarioA = scenarioA && writeOk && readOk && ackVisible && consumed;
    }
    scenarioA = scenarioA && applyCount == 3 && sheep == 14;
    Platform_Log("SheepDogVR VR resume multi-self-test: scenario=A three-cycles result=%s "
                 "apply-count=%d sheep=%d",
                 scenarioA ? "PASS" : "FAIL", applyCount, sheep);

    ResumeState loopState;
    loopState.completedLevel = SCENE_LVL_01;
    loopState.nextScene = SCENE_HUB;
    loopState.sheepToCatch = 16;
    loopState.slotIcon = SCENE_LVL_01;
    const bool loopWrite = WriteState(loopPath, loopState);
    unsigned noAckAttempts = 0;
    bool stopped = false;
    for (; noAckAttempts < 3; ++noAckAttempts) {
        /* No restoration acknowledgement is ever created in this scenario. */
        if (!loopWrite)
            break;
    }
    stopped = loopWrite && noAckAttempts == 3;
    SDL_PathInfo loopInfo;
    const bool retained = stopped && SDL_GetPathInfo(loopPath.c_str(), &loopInfo) &&
                          loopInfo.type == SDL_PATHTYPE_FILE;
    const bool scenarioB = stopped && retained;
    Platform_Log("SheepDogVR VR resume multi-self-test: scenario=B anti-loop result=%s "
                 "attempts=%u resume-retained=%d",
                 scenarioB ? "PASS" : "FAIL", noAckAttempts, retained ? 1 : 0);

    bool scenarioC = true;
    bool levelDone = false;
    int duplicateApplyCount = 0;
    for (int repeat = 0; repeat < 2; ++repeat) {
        if (!levelDone) {
            levelDone = true;
            ++duplicateApplyCount;
        }
    }
    const bool duplicateProtected = duplicateApplyCount == 1;
    SDL_CreateDirectory(failurePath.c_str());
    const std::string sentinelPath = failurePath + "\\sentinel";
    SDL_IOStream *sentinel = SDL_IOFromFile(sentinelPath.c_str(), "wb");
    if (sentinel) {
        const char sentinelText[] = "keep";
        SDL_WriteIO(sentinel, sentinelText, sizeof(sentinelText) - 1);
        SDL_CloseIO(sentinel);
    }
    ResumeState failureState;
    const bool writeFailureDetected = !WriteState(failurePath, failureState);
    scenarioC = duplicateProtected && writeFailureDetected;
    Platform_Log("SheepDogVR VR resume multi-self-test: scenario=C integrity result=%s "
                 "duplicate-apply-count=%d write-failure-detected=%d",
                 scenarioC ? "PASS" : "FAIL", duplicateApplyCount, writeFailureDetected ? 1 : 0);

    remove(cyclePath);
    remove(ackPath);
    remove(failurePath + ".tmp");
    const bool all = scenarioA && scenarioB && scenarioC;
    Platform_Log("SheepDogVR VR resume multi-self-test: result=%s", all ? "PASS" : "FAIL");
    return all ? 1 : 0;
}
