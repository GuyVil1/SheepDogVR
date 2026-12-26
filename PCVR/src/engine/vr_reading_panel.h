#ifndef SDW_ENGINE_VR_READING_PANEL_H
#define SDW_ENGINE_VR_READING_PANEL_H

#include "../vr/vr.h"

class ScnObject;

#ifdef SDW_ENABLE_VR
bool VR_ReadingPanelEnabled(int type);
void VR_OpenReadingPanel(int type, ScnObject *owner = nullptr);
ScnObject *VR_GetDeferredSignOwner();
void VR_CloseReadingPanel(int type);
void VR_ResetReadingPanel();
bool VR_ReadingPanelBlocksConfirm();
bool VR_IsCapturingReadingPanel();
int &VR_ReadingPage();

class VrReadingPanelScope {
public:
    explicit VrReadingPanelScope(int type);
    ~VrReadingPanelScope();

    VrReadingPanelScope(const VrReadingPanelScope &) = delete;
    VrReadingPanelScope &operator=(const VrReadingPanelScope &) = delete;
private:
    bool capture;
};
#else
inline bool VR_ReadingPanelEnabled(int) { return false; }
inline void VR_OpenReadingPanel(int, ScnObject * = nullptr) {}
inline void VR_CloseReadingPanel(int) {}
inline void VR_ResetReadingPanel() {}
inline bool VR_ReadingPanelBlocksConfirm() { return false; }
inline bool VR_IsCapturingReadingPanel() { return false; }
class VrReadingPanelScope {
public:
    explicit VrReadingPanelScope(int) {}
};
#endif

#endif
