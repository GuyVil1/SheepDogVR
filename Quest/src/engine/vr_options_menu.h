#ifndef SDW_ENGINE_VR_OPTIONS_MENU_H
#define SDW_ENGINE_VR_OPTIONS_MENU_H

#ifdef SDW_ENABLE_VR
const char *VR_NavigationHint();
const char *VR_Words(const char *key);
void VR_ReadMenuNavigation(bool *up, bool *down, bool *left, bool *right);
void VR_OptionsMenu_Open(bool fromPause);
void VR_OptionsMenu_OpenHubPause();
void VR_OptionsMenu_OpenLevelPause();
bool VR_OptionsMenu_Active();
bool VR_OptionsMenu_Update(); // true requests closing the pause and recentering
void VR_OptionsMenu_Close();
void VR_OptionsMenu_Draw();
void VR_OptionsMenu_RenderPanel();
const char *VR_OptionsMenu_Label();
unsigned VR_OptionsHdFallbackPages();
int VR_OptionsMenu_SelfTest(const char *mode);
#endif

#endif
