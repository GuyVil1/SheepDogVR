#ifndef SDW_ENGINE_VR_TITLE_MENU_H
#define SDW_ENGINE_VR_TITLE_MENU_H

#ifdef __cplusplus
extern "C" {
#endif

void VR_TitleMenu_SetEnabled(int enabled);
void VR_TitleMenu_OnScene(int scene);
int VR_TitleMenu_IsActive(void);
void VR_TitleMenu_PreferLoadSlot(int slot);
int VR_TitleMenu_PreferredLoadSlot(void);
int VR_TitleMenu_UsesWheelPresentation(void);
int VR_TitleMenu_GetStageCamera(float view[16], float position[3]);
void VR_TitleMenu_Update(void);
void VR_TitleMenu_RenderPanel(void);

#ifdef __cplusplus
}
#ifdef SDW_ENABLE_VR
void VR_TitleMenu_SetLogoReady(bool ready);
bool VR_TitleMenu_LogoPrompt();
bool VR_TitleMenu_TestPage(const char *page);
#include "vr_menu_card.h"
bool VR_TitleMenu_RestoreIntro();
int VR_TitleMenu_TestNewGame(const char *action, int slot);
#endif
#endif

#endif
