#ifndef SDW_VR_RESUME_STATE_H
#define SDW_VR_RESUME_STATE_H

class Progress;

#ifdef __cplusplus
extern "C" {
#endif
int VR_ResumeShouldRestartAfterVictory(int completedLevel, int nextScene);
int VR_ResumePrepareAfterVictory(Progress *progress, int completedLevel, int nextScene);
int VR_ResumePrepareForVoluntaryHubExit(Progress *progress, int currentLevel);
int VR_ResumePrepareForTitleHub(Progress *progress);
int VR_ResumePrepareSelectedLevel(Progress *progress, int scene);
int VR_ResumeCanRestartFromOptions(void);
int VR_ResumePrepareOptionsRestart(Progress *progress, int fromPause, int preferredSlot);
int VR_ResumeRestoreStartup(Progress *progress, int *scene, int *preferredSlot);
void VR_ResumeConfirmSceneIfReady(int scene, int levelLoaded);
int VR_ResumeExitCodeRequested(void);
int VR_ResumeExitRequested(void);
int VR_ResumeSelfTest(void);
int VR_ResumeWriteOptionsTestState(void *progress);
int VR_ResumeVictorySelfTest(void);
int VR_ResumeMultiCycleSelfTest(void);
#ifdef __cplusplus
}
#endif

#endif
