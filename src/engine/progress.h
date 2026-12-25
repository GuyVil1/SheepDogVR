#ifndef SDW_ENGINE_PROGRESS_H
#define SDW_ENGINE_PROGRESS_H

/* The functions and globals progress.cpp defines, declared once for every file that uses them. */
#include "sdw_types.h"

class Progress;
#ifdef SDW_ENABLE_VR
bool Progress_VrCanSelectLevel(int scene);
void Progress_VrPrepareLevel(Progress &progress, int scene, int slot);
#endif

extern Progress *g_pProgress;
extern Progress g_progress;
void Progress_BuildScenePath(char *dest, s8 scene);
void Progress_ResetGlobal();

/* Fixed-width, pointer-free transfer record used only by the VR restart
 * protocol. It is intentionally separate from the Progress object layout. */
typedef struct ProgressVrResumeData {
    u8 record[0x2c];
    u8 levelDoneBits[4];
    s32 currentLevel;
    s32 sceneExitTarget;
    s32 levelIndexA;
    s32 levelIndexB;
    s32 language;
    s32 sheepToCatch;
    s32 slotIcon;
    s32 saveSlot;
    u32 normalSaveFlags;
} ProgressVrResumeData;
int Progress_CaptureVrResume(void *progress, ProgressVrResumeData *out);
void Progress_RestoreVrResume(void *progress, const ProgressVrResumeData *snapshot);

#ifdef SDW_ENABLE_VR
void Progress_ApplyVrAudio();
bool Progress_SaveVrAudio();
void Progress_LoadVrAudio();
#endif

#endif
