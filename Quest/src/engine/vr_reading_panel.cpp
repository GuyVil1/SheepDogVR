#include "vr_reading_panel.h"

#ifdef SDW_ENABLE_VR
#include "sdw_types.h"
#include "sdw_enums.h"
#include "sdw_classes.h"
#include "vr_menu_card.h"
#include "draw2d.h"
#include "fixed_math.h"
#include "input.h"
#include "screen.h"
#include "cine.h"
#include "../platform/options.h"
#include "../sdk/crt.h"

extern u32 *g_screenLayerBase;
extern "C" char *getenv(const char *);

namespace {
int s_readingType = VR_UI_NONE;
int s_readingPage = 0;
ScnObject *s_signOwner = nullptr;
bool s_waitForRelease = false;
bool s_capturing = false;
}

bool VR_ReadingPanelEnabled(int type)
{
    const char *enabled = getenv("SDW_VR_READING_PANELS");
    const char *world = getenv("SDW_VR_NATIVE_WORLD");
    const char *panel = getenv("SDW_VR_PAUSE_PANEL");
    const int scene = VR_NativeFpsGetScene();
    return g_options.vr && enabled && enabled[0] == '1' && world && world[0] == '1' &&
           (!panel || panel[0] != '0') && !Cine_IsActiveBridge() &&
           (type == VR_UI_SIGN ? scene >= SCENE_LVL_00 || scene == SCENE_HUB :
            (type == VR_UI_MEMCARD || type == VR_UI_TROPHIES) && scene == SCENE_HUB);
}

extern "C" int VR_GetActiveReadingPanel()
{
    return s_readingType != VR_UI_NONE && VR_ReadingPanelEnabled(s_readingType) ? s_readingType : VR_UI_NONE;
}

void VR_OpenReadingPanel(int type, ScnObject *owner)
{
    if (!VR_ReadingPanelEnabled(type) || s_readingType == type)
        return;
    VR_ResetReadingPanel();
    s_readingType = type;
    s_waitForRelease = true;
    s_readingPage = 0;
    if (type == VR_UI_SIGN) {
        s_signOwner = owner;
        VR_SetHistoricalUiHint(type, 0, 1);
    }
}

ScnObject *VR_GetDeferredSignOwner()
{
    const char *enabled = getenv("SDW_VR_SIGN_PANEL_FIX");
    return enabled && enabled[0] == '1' && VR_GetActiveReadingPanel() == VR_UI_SIGN ? s_signOwner : nullptr;
}

void VR_CloseReadingPanel(int type)
{
    if (s_readingType == type)
        VR_ResetReadingPanel();
}

void VR_ResetReadingPanel()
{
    VR_SetHistoricalUiHint(s_readingType, 0, 0);
    s_readingType = VR_UI_NONE;
    s_signOwner = nullptr;
    s_waitForRelease = false;
}

bool VR_ReadingPanelBlocksConfirm()
{
    if (!s_waitForRelease || VR_GetActiveReadingPanel() == VR_UI_NONE)
        return false;
    int axes[5] = {};
    unsigned char buttons[12] = {};
    const bool touchHeld = VR_GetTouchState(axes, buttons, 12) && (buttons[1] || buttons[2]);
    s_waitForRelease = touchHeld || Pad_MenuHeld((u16)~PAD_CROSS) || Pad_MenuHeld((u16)~PAD_TRIANGLE);
    return s_waitForRelease;
}

bool VR_IsCapturingReadingPanel()
{
    return s_capturing;
}

int &VR_ReadingPage()
{
    return s_readingPage;
}

VrReadingPanelScope::VrReadingPanelScope(int type)
    : capture(!s_capturing && VR_GetActiveReadingPanel() == type)
{
    if (!capture)
        return;
    g_pPolyBin->Flush();
    VR_SetHistoricalPanelCapture(type);
    VR_MenuBegin(Options_FullUI() ? VR_CARD_FRAME : -1);
    if (Options_FullUI()) VR_MenuLine(0, " ", false);
    s_capturing = true;
    HudElement hud(HudElement::Stretch);
    Draw2D_FlatRect(g_screen.Draw2D_LayerToZ(g_screenLayerBase + 1), g_screen.ScaleX(0), g_screen.ScaleY(0),
                    g_screen.ScaleX(512), g_screen.ScaleY(240), Color_RgbToBgr(0x101827) | 0xff000000u, 0);
    // Keep the opaque card ahead of both immediate art and queued glyphs.
    g_pPolyBin->Flush();
}

VrReadingPanelScope::~VrReadingPanelScope()
{
    if (!capture)
        return;
    g_pPolyBin->Flush();
    VR_SetHistoricalPanelCapture(VR_UI_NONE);
    s_capturing = false;
}
#endif
