#include "vr_title_menu.h"
#include "vr_options_menu.h"

#ifdef SDW_ENABLE_VR

#include "../include/sdw_types.h"
#include "../include/sdw_enums.h"
#include "../include/scenaric_props.h"
#define SDW_MEMBERS_Progress \
    void SetLanguage(u8 value) \
    { \
        language = value; \
    }
#include "../include/sdw_classes.h"
#undef SDW_MEMBERS_Progress

#include "../sdk/crt.h"

#include "draw2d.h"
#include "fade.h"
#include "fixed_math.h"
#include "input.h"
#include "langpack.h"
#include "object_lookup.h"
#include "time.h"
#include "../platform/options.h"
#include "../platform/platform.h"
#include "progress.h"
#define SDW_INLINE_PROGRESS_SETSCENEEXITTARGET_S8
#include "progress_inlines.h"
#undef SDW_INLINE_PROGRESS_SETSCENEEXITTARGET_S8
#include "screen.h"
#include "screen_inlines.h"
#include "text.h"
#include "../objects/mcard.h"
#include "../objects/camera.h"
#include "../vr/vr.h"
#include "../vr/vr_resume_state.h"

extern "C" char *getenv(const char *name);

extern u32 *g_screenLayerBase;
extern u32 g_gameFlags;
extern s32 g_dtRawMs;

namespace {

enum TitleMode {
    TITLE_MAIN = 0,
    TITLE_NEW_SLOT,
    TITLE_LOAD_SLOT,
    TITLE_OPTIONS,
    TITLE_NEW_CONFIRM,
    TITLE_QUIT_CONFIRM,
};

enum TitleEntry {
    TITLE_WAIT_FOR_NEUTRAL,
    TITLE_WAIT_FOR_BUTTON,
    TITLE_WAIT_FOR_RELEASE,
    TITLE_MENU_READY,
};

static bool s_logoReady = false;
static int s_enabled = 0;
static TitleEntry s_entry = TITLE_MENU_READY;
static int s_mode = TITLE_MAIN;
static int s_selection = 0;
static int s_pendingSlot = 0;
static int s_preferredLoadSlot = -1;
static int s_touchLatchX = 0;
static int s_touchLatchY = 0;
static s32 s_touchRepeatXMs = 0;
static s32 s_touchRepeatYMs = 0;
static int s_slotStates[3] = {0, 0, 0};
static int s_slotsDirty = 1;

bool EnvEnabled(const char *name, bool defaultValue)
{
    const char *value = getenv(name);
    if (!value || !value[0])
        return defaultValue;
    return value[0] != '0';
}

bool FixBack()
{
    return EnvEnabled("SDW_VR_MENU_BACK_NAVIGATION_FIX", false);
}

static bool quitFromPrompt, waitRelease;

void AskQuit(bool prompt)
{
    quitFromPrompt = prompt;
    s_entry = TITLE_MENU_READY;
    s_mode = TITLE_QUIT_CONFIRM;
    s_selection = 1;
    waitRelease = true;
}

bool QuitAccepted(bool up, bool down, bool accept, bool cancel)
{
    if (cancel || (accept && s_selection == 1)) {
        s_mode = TITLE_MAIN;
        s_selection = quitFromPrompt ? 0 : 3;
        s_entry = quitFromPrompt ? TITLE_WAIT_FOR_NEUTRAL : TITLE_MENU_READY;
        waitRelease = true;
    } else if (accept) {
        return s_selection == 0;
    } else if (up != down) {
        s_selection = up ? 0 : 1;
    }
    return false;
}

void AdvanceEntry(bool held, bool confirm, bool back)
{
    if (s_entry == TITLE_WAIT_FOR_NEUTRAL && !held)
        s_entry = TITLE_WAIT_FOR_BUTTON;
    else if (s_entry == TITLE_WAIT_FOR_BUTTON && back && FixBack())
        AskQuit(true);
    else if (s_entry == TITLE_WAIT_FOR_BUTTON && confirm)
        s_entry = TITLE_WAIT_FOR_RELEASE;
    else if (s_entry == TITLE_WAIT_FOR_RELEASE && !held)
        s_entry = TITLE_MENU_READY;
}

void UpdateTitleEntry()
{
    int axes[5] = {};
    unsigned char buttons[12] = {};
    const bool touch = VR_GetTouchState(axes, buttons, 12) != 0;
    const bool faceHeld = touch && (buttons[0] || buttons[1] || buttons[2] || buttons[3]);
    const bool held = faceHeld || Pad_MenuHeld((u16)~PAD_CROSS) || Pad_MenuHeld((u16)~PAD_TRIANGLE);
    AdvanceEntry(held, faceHeld || Pad_MenuPressed((u16)~PAD_CROSS),
                 (touch && buttons[1]) || Pad_MenuPressed((u16)~PAD_TRIANGLE));
}

bool MovePressed(int value, int *latch)
{
    const int threshold = 18000;
    const int release = 9000;
    if (*latch) {
        if (value > -release && value < release)
            *latch = 0;
        return false;
    }
    if (value <= -threshold || value >= threshold) {
        *latch = 1;
        return true;
    }
    return false;
}

bool TouchMenuPulse(int value, int *latch, s32 *repeatMs)
{
    const int threshold = 18000;
    const int release = 9000;
    const int direction = value < 0 ? -1 : value > 0 ? 1 : 0;
    if (direction == 0 || (value > -release && value < release)) {
        *latch = 0;
        *repeatMs = 0;
        return false;
    }
    if (!*latch) {
        if (value <= -threshold || value >= threshold) {
            *latch = direction;
            *repeatMs = 0;
            return true;
        }
        return false;
    }
    if (*latch != direction) {
        *latch = direction;
        *repeatMs = 0;
        return true;
    }
    *repeatMs += g_dtRawMs;
    const s32 firstDelay = 500;
    const s32 repeatDelay = 125;
    if (*repeatMs < firstDelay)
        return false;
    *repeatMs -= repeatDelay;
    return true;
}

void ReadNavigation(bool *up, bool *down, bool *left, bool *right)
{
    int axes[5] = {0, 0, 0, 0, 0};
    unsigned char buttons[12] = {0};
    const bool touch = VR_GetTouchControlState(axes, buttons, 12) != 0;
    const bool repeatFix = EnvEnabled("SDW_VR_MENU_NAV_REPEAT_FIX", Options_VrMenuEnabled());
    *up = *down = *left = *right = false;
    if (touch) {
        const bool movedX = repeatFix ? TouchMenuPulse(axes[0], &s_touchLatchX, &s_touchRepeatXMs)
                                      : MovePressed(axes[0], &s_touchLatchX);
        const bool movedY = repeatFix ? TouchMenuPulse(axes[1], &s_touchLatchY, &s_touchRepeatYMs)
                                      : MovePressed(axes[1], &s_touchLatchY);
        if (movedX)
            *left = axes[0] < 0, *right = axes[0] > 0;
        if (movedY)
            *up = axes[1] < 0, *down = axes[1] > 0;
    }
    const bool touchXHeld = touch && (axes[0] <= -9000 || axes[0] >= 9000);
    const bool touchYHeld = touch && (axes[1] <= -9000 || axes[1] >= 9000);
    if (!repeatFix || !touchYHeld) {
        *up = *up || Pad_MenuRepeat((u16)~PAD_UP);
        *down = *down || Pad_MenuRepeat((u16)~PAD_DOWN);
    }
    if (!repeatFix || !touchXHeld) {
        *left = *left || Pad_MenuRepeat((u16)~PAD_LEFT);
        *right = *right || Pad_MenuRepeat((u16)~PAD_RIGHT);
    }
}

void RefreshSlots()
{
    if (!s_slotsDirty)
        return;
    for (int i = 0; i < 3; ++i)
        s_slotStates[i] = MCard_TitleSlotState(i);
    s_slotsDirty = 0;
}

void PrintLine(int y, const char *text, bool selected)
{
    VR_MenuLine(y, text, selected);
    Text_SetColor(Color_RgbToBgr(selected ? 0xffe080 : 0xffffff));
    Text_SetWindow(g_screenLayerBase + 8, 48, y, 416, 22, 1);
    Text_Printf(TEXTALIGN_CENTER, "%s%s", selected ? "> " : "  ", text);
}

void DrawTitle(bool wheelPresentation)
{
    const float z = g_screen.Draw2D_LayerToZ(g_screenLayerBase + 7);
    const bool showPrompt = wheelPresentation && s_entry <= TITLE_WAIT_FOR_BUTTON;
    if (showPrompt && s_logoReady) {
        Text_SetColor(Color_RgbToBgr(0xffffff));
        Text_SetWindow(g_screenLayerBase + 8, 48, 109, 416, 22, 1);
        Text_Printf(TEXTALIGN_CENTER, VR_Words("Press a button"));
        return;
    }
    if (wheelPresentation && !showPrompt && EnvEnabled("SDW_VR_MENU_POLISH", false)) {
        VR_MenuBegin(s_mode);
        if (s_mode == TITLE_NEW_SLOT || s_mode == TITLE_LOAD_SLOT)
            VR_MenuLine(32, s_mode == TITLE_NEW_SLOT ? VR_Words("Choose a slot") : VR_Words("Load game"), false);
        if (s_mode == TITLE_OPTIONS)
            VR_MenuLine(32, VR_Words("Languages"), false);
        if (s_mode == TITLE_NEW_CONFIRM) {
            char slot[80];
            sprintf(slot, VR_Words("Slot %d is occupied."), s_pendingSlot + 1);
            VR_MenuLine(42, slot, false);
            VR_MenuLine(80, VR_Words("Overwrite this game?"), false);
        }
    }
    if (wheelPresentation) {
        Draw2D_FlatRect(z, g_screen.ScaleX(37), g_screen.ScaleY(showPrompt ? 64 : 12),
                        g_screen.ScaleX(475), g_screen.ScaleY(showPrompt ? 156 : 231),
                        Color_RgbToBgr(0x101827) | 0xff000000u, 0);
    } else
        Draw2D_FlatRect(z, 22.0f, 12.0f, 490.0f, 228.0f, Color_RgbToBgr(0x101827), 0);
    Text_SetColor(Color_RgbToBgr(0xffffff));
    Text_SetWindow(g_screenLayerBase + 8, 32, showPrompt ? 82 : 24, 448, 32, 1);
    Text_Printf(TEXTALIGN_CENTER, "SHEEP, DOG 'N' WOLF");
    if (showPrompt) {
        PrintLine(116, VR_Words("Press a button"), false);
        return;
    }
    Text_SetWindow(g_screenLayerBase + 8, 32, 50, 448, 18, 1);
    Text_Printf(TEXTALIGN_CENTER, "SheepDogVR");

    if (s_mode == TITLE_MAIN) {
        PrintLine(84, VR_Words("New game"), s_selection == 0);
        PrintLine(108, VR_Words("Load game"), s_selection == 1);
        PrintLine(132, Options_VrMenuEnabled() ? VR_OptionsMenu_Label() : VR_Words("Settings"), s_selection == 2);
        PrintLine(156, VR_Words("Quit"), s_selection == 3);
    } else if (s_mode == TITLE_NEW_SLOT || s_mode == TITLE_LOAD_SLOT) {
        const char *heading = s_mode == TITLE_NEW_SLOT ? VR_Words("Choose a slot") : VR_Words("Load game");
        Text_SetColor(Color_RgbToBgr(0xffffff));
        Text_SetWindow(g_screenLayerBase + 8, 32, 72, 448, 20, 1);
        Text_Printf(TEXTALIGN_CENTER, "%s", heading);
        RefreshSlots();
        for (int i = 0; i < 3; ++i) {
            char line[64];
            sprintf(line, VR_Words("Slot %d - %s"), i + 1, s_slotStates[i] ? VR_Words("occupied") : VR_Words("empty"));
            PrintLine(98 + i * 24, line, s_selection == i);
        }
        PrintLine(178, VR_Words("Back"), s_selection == 3);
    } else if (s_mode == TITLE_OPTIONS) {
        const int count = LangPack_Count();
        Text_SetColor(Color_RgbToBgr(0xffffff));
        Text_SetWindow(g_screenLayerBase + 8, 32, 72, 448, 20, 1);
        Text_Printf(TEXTALIGN_CENTER, VR_Words("Languages"));
        if (count > 0) {
            const int current = LangPack_ChosenText();
            for (int i = 0; i < count && i < 5; ++i) {
                const char *name = LangPack_Name(i);
                char language[96];
                sprintf(language, "%s%.88s", i == current ? "* " : "", name ? name : VR_Words("Unknown"));
                VR_MenuLine(58 + i * 27, language, i == s_selection);
                Text_SetWindow(g_screenLayerBase + 8, 64, 100 + i * 22, 384, 20, 1);
                Text_SetColor(Color_RgbToBgr(i == s_selection ? 0xffe080 : 0xffffff));
                Text_Printf(TEXTALIGN_CENTER, "%s%s", i == current ? "* " : "  ", name ? name : VR_Words("Unknown"));
            }
            PrintLine(100 + count * 22, VR_Words("Back"), s_selection == count);
        } else {
            PrintLine(112, VR_Words("No languages available"), false);
            PrintLine(152, VR_Words("Back"), s_selection == 0);
        }
    } else if (s_mode == TITLE_QUIT_CONFIRM) {
        VR_MenuLine(84, VR_Words("Really quit the game?"), false);
        // Keep the legacy font inside the narrow fallback panel as well.
        Text_SetWindow(g_screenLayerBase + 8, 48, 76, 416, 22, 1);
        Text_Printf(TEXTALIGN_CENTER, VR_Words("Quit the"));
        Text_SetWindow(g_screenLayerBase + 8, 48, 98, 416, 22, 1);
        Text_Printf(TEXTALIGN_CENTER, VR_Words("game?"));
        PrintLine(126, VR_Words("Yes"), s_selection == 0);
        PrintLine(154, VR_Words("No"), s_selection == 1);
    } else {
        Text_SetColor(Color_RgbToBgr(0xffffff));
        Text_SetWindow(g_screenLayerBase + 8, 42, 84, 428, 32, 1);
        Text_Printf(TEXTALIGN_CENTER, VR_Words("Slot %d is occupied."), s_pendingSlot + 1);
        Text_SetWindow(g_screenLayerBase + 8, 42, 112, 428, 24, 1);
        Text_Printf(TEXTALIGN_CENTER, VR_Words("Overwrite this game?"));
        PrintLine(150, VR_Words("Yes"), s_selection == 0);
        PrintLine(174, VR_Words("No"), s_selection == 1);
    }
}

void BackToMain()
{
    s_mode = TITLE_MAIN;
    s_selection = 0;
}

void BeginTitleTransition()
{
    // The restart targets the hub unconditionally. Let the original wheel
    // fade dispatch an unfinished tutorial to Intro instead.
    const bool intro = VR_TitleMenu_RestoreIntro() && !g_pProgress->IsLevelDone(SCENE_LVL_00);
    if (!intro && getenv("SDW_VR_TITLE_HANDOFF") && getenv("SDW_VR_TITLE_HANDOFF")[0] == '1' &&
        VR_ResumePrepareForTitleHub(g_pProgress))
        return;
    /* Do not tear down Scene_Wheel from inside Scene_Wheel::Update. The
     * historical fade path defers Level_FinishScene/GotoScene until the
     * update loop has returned to Level_ExitUpdate. */
    Fade_StartLevelExit(0x1000);
}

bool CreateNewGame(int slot, bool replace)
{
    if (EnvEnabled("SDW_VR_TITLE_NEW_GAME_FIX", true)) {
        // Keep the live title scene and card open until the deferred transition.
        Progress prepared = *g_pProgress;
        Progress_VrPrepareLevel(prepared, VR_TitleMenu_RestoreIntro() ? SCENE_LVL_00 : SCENE_LVL_01, slot);
        return MCard_WritePreparedSlot(slot, replace, &prepared) && MCard_TitleLoadSlot(slot);
    }
    return replace && EnvEnabled("SDW_VR_TITLE_OVERWRITE_FIX", false)
        ? MCard_TitleOverwriteSlot(slot) : MCard_TitleCreateSlot(slot);
}

void HandleMain(bool up, bool down, bool accept, bool cancel)
{
    if (up && s_selection > 0) --s_selection;
    if (down && s_selection < 3) ++s_selection;
    if (cancel) {
        if (FixBack() && VR_TitleMenu_UsesWheelPresentation()) {
            s_entry = TITLE_WAIT_FOR_NEUTRAL;
            s_selection = 0;
        } else if (FixBack()) {
            AskQuit(false);
        } else {
            Platform_RequestQuit();
        }
        return;
    }
    if (!accept)
        return;
    switch (s_selection) {
        case 0: s_mode = TITLE_NEW_SLOT; s_selection = 0; s_slotsDirty = 1; break;
        case 1:
            s_mode = TITLE_LOAD_SLOT;
            s_selection = s_preferredLoadSlot >= 0 ? s_preferredLoadSlot : 0;
            s_slotsDirty = 1;
            break;
        case 2:
            s_mode = TITLE_OPTIONS;
            s_selection = 0;
            if (Options_VrMenuEnabled())
                VR_OptionsMenu_Open(false);
            break;
        default:
            if (FixBack()) AskQuit(false);
            else Platform_RequestQuit();
            break;
    }
}

void HandleSlots(bool up, bool down, bool accept, bool cancel, bool load)
{
    if (up && s_selection > 0) --s_selection;
    if (down && s_selection < 3) ++s_selection;
    if (cancel || (accept && s_selection == 3)) {
        BackToMain();
        return;
    }
    if (!accept || s_selection >= 3)
        return;
    RefreshSlots();
    if (load) {
        if (s_slotStates[s_selection] && MCard_TitleLoadSlot(s_selection))
            BeginTitleTransition();
        return;
    }
    s_pendingSlot = s_selection;
    if (s_slotStates[s_pendingSlot]) {
        s_mode = TITLE_NEW_CONFIRM;
        s_selection = Options_Polish() || Options_FullUI() ? 1 : 0;
    } else if (CreateNewGame(s_pendingSlot, false)) {
        s_slotsDirty = 1;
        BeginTitleTransition();
    }
}

void HandleOptions(bool up, bool down, bool accept, bool cancel)
{
    const int count = LangPack_Count();
    const int maxSelection = count > 0 ? count : 0;
    if (up && s_selection > 0) --s_selection;
    if (down && s_selection < maxSelection) ++s_selection;
    if (cancel || (accept && s_selection == maxSelection)) {
        BackToMain();
        return;
    }
    if (accept && count > 0 && s_selection < count) {
        LangPack_ChooseText(s_selection);
        if (LangPack_HasVoices(s_selection))
            LangPack_ChooseVoices(s_selection);
    }
}

void HandleConfirm(bool up, bool down, bool accept, bool cancel)
{
    if (up || down) s_selection = s_selection ? 0 : 1;
    if (cancel || (accept && s_selection == 1)) {
        s_mode = TITLE_NEW_SLOT;
        s_selection = s_pendingSlot;
        return;
    }
    if (accept && s_selection == 0) {
        if (CreateNewGame(s_pendingSlot, true)) {
            s_slotsDirty = 1;
            BeginTitleTransition();
        }
    }
}

} // namespace

void VR_ReadMenuNavigation(bool *up, bool *down, bool *left, bool *right)
{
    ReadNavigation(up, down, left, right);
}

extern "C" void VR_TitleMenu_SetEnabled(int enabled)
{
    waitRelease = false;
    s_enabled = enabled && EnvEnabled("SDW_VR_TITLE_SCREEN", true);
    s_entry = VR_TitleMenu_UsesWheelPresentation() ? TITLE_WAIT_FOR_NEUTRAL : TITLE_MENU_READY;
    if (!s_enabled)
        VR_SetHistoricalUiHint(VR_UI_TITLE, 0, 0);
}

extern "C" void VR_TitleMenu_OnScene(int scene)
{
    VR_OptionsMenu_Close();
    VR_TitleMenu_SetEnabled(scene == SCENE_WHEEL);
    if (s_enabled) {
        s_mode = TITLE_MAIN;
        s_selection = 0;
        s_preferredLoadSlot = -1;
        s_slotsDirty = 1;
        s_touchLatchX = s_touchLatchY = 0;
        s_touchRepeatXMs = s_touchRepeatYMs = 0;
    }
}

extern "C" int VR_TitleMenu_IsActive(void)
{
    return s_enabled;
}

extern "C" void VR_TitleMenu_PreferLoadSlot(int slot)
{
    s_preferredLoadSlot = slot >= 0 && slot < 3 ? slot : -1;
    if (s_enabled && s_preferredLoadSlot >= 0)
        s_selection = 1; // Highlight Load, but wait for the user to confirm the slot.
}

extern "C" int VR_TitleMenu_PreferredLoadSlot(void) { return s_preferredLoadSlot; }

extern "C" int VR_TitleMenu_UsesWheelPresentation(void)
{
    return s_enabled && g_options.vr &&
           EnvEnabled("SDW_VR_TITLE_WHEEL_SCENE", false) &&
           EnvEnabled("SDW_VR_NATIVE_WORLD", false) &&
           EnvEnabled("SDW_VR_NATIVE_WORLD_TEXTURES", false) &&
           EnvEnabled("SDW_VR_PAUSE_PANEL", true);
}

extern "C" int VR_TitleMenu_GetStageCamera(float view[16], float position[3])
{
    if (!VR_TitleMenu_UsesWheelPresentation())
        return 0;
    ScnObject *actor = 0;
    if (!Scenaric_FindByClass(CLASSID_DAFFYWHEEL, &actor, 1))
        return 0;
    const CamSetup *shot = static_cast<DaffyWheel *>(actor)->camShot;
    if (!shot)
        return 0;

    // Keep the settled shot without inheriting the scripted opening travel or roll.
    Camera camera{};
    const Vec3s offset{};
    camera.pos = shot->eye;
    camera.rot.x = shot->rot[0];
    camera.rot.y = shot->rot[1];
    Camera_BuildViewMatrix(&camera, &offset);
    memcpy(view, camera.viewMat.m, sizeof(float) * 16);
    position[0] = camera.pos.x;
    position[1] = camera.pos.y;
    position[2] = camera.pos.z;
    return 1;
}

extern "C" void VR_TitleMenu_Update(void)
{
    if (!s_enabled)
        return;
    const bool wheelPresentation = VR_TitleMenu_UsesWheelPresentation() != 0;
    if (wheelPresentation && s_entry != TITLE_MENU_READY) {
        waitRelease = false; // The prompt owns its own neutral/release gate.
        UpdateTitleEntry();
        VR_SetHistoricalUiHint(VR_UI_TITLE, s_mode, 1);
        return;
    }
    if (waitRelease) {
        if (!Pad_MenuHeld((u16)~PAD_TRIANGLE) && !Pad_MenuHeld((u16)~PAD_CROSS))
            waitRelease = false;
        return;
    }
    if (VR_OptionsMenu_Active()) {
        VR_OptionsMenu_Update();
        if (!VR_OptionsMenu_Active()) {
            s_mode = TITLE_MAIN;
            s_selection = 2;
            waitRelease = FixBack();
        }
        VR_SetHistoricalUiHint(VR_UI_TITLE, s_mode, s_enabled);
        return;
    }
    bool up, down, left, right;
    ReadNavigation(&up, &down, &left, &right);
    const bool accept = Pad_MenuPressed((u16)~PAD_CROSS);
    const bool cancel = Pad_MenuPressed((u16)~PAD_TRIANGLE);
    if (FixBack() && cancel)
        waitRelease = true;
    if (s_mode == TITLE_QUIT_CONFIRM) {
        if (QuitAccepted(up || left, down || right, accept, cancel))
            Platform_RequestQuit();
    } else if (s_mode == TITLE_MAIN)
        HandleMain(up, down, accept, cancel);
    else if (s_mode == TITLE_NEW_SLOT)
        HandleSlots(up, down, accept, cancel, false);
    else if (s_mode == TITLE_LOAD_SLOT)
        HandleSlots(up, down, accept, cancel, true);
    else if (s_mode == TITLE_OPTIONS)
        HandleOptions(up, down, accept, cancel);
    else
        HandleConfirm(up, down, accept, cancel);
    VR_SetHistoricalUiHint(VR_UI_TITLE, s_mode, s_enabled);
    if (!wheelPresentation && !VR_OptionsMenu_Active())
        DrawTitle(false);
}

void VR_TitleMenu_SetLogoReady(bool ready) { s_logoReady = ready; }

bool VR_TitleMenu_LogoPrompt()
{
    return s_logoReady && VR_TitleMenu_UsesWheelPresentation() && s_entry <= TITLE_WAIT_FOR_BUTTON;
}

extern "C" void VR_TitleMenu_RenderPanel(void)
{
    if (!VR_TitleMenu_UsesWheelPresentation() || VR_GetHistoricalUiType() != VR_UI_TITLE)
        return;
    Font *previousFont = g_pCurFont;
    VR_SetHistoricalPanelCapture(VR_UI_TITLE);
    Text_SetFont(FONT_GAME);
    VR_MenuBegin(-1);
    DrawTitle(true);
    g_pPolyBin->Flush();
    g_pCurFont = previousFont;
    VR_SetHistoricalPanelCapture(VR_UI_NONE);
}

bool VR_TitleMenu_TestPage(const char *page)
{
    if (!page || !strcmp(page, "title")) return true;
    if (FixBack()) {
        s_entry = TITLE_WAIT_FOR_BUTTON;
        AdvanceEntry(true, true, true);
        if (s_mode != TITLE_QUIT_CONFIRM || s_selection != 1 || !waitRelease) return false;
        if (QuitAccepted(false, false, true, false) || s_entry != TITLE_WAIT_FOR_NEUTRAL) return false;
        AdvanceEntry(true, false, true);
        if (s_entry != TITLE_WAIT_FOR_NEUTRAL) return false;
        AdvanceEntry(false, false, false);
        AdvanceEntry(true, true, false);
        AdvanceEntry(false, false, false);
        if (s_entry != TITLE_MENU_READY) return false;
        HandleMain(false, false, false, true);
        if (s_entry != TITLE_WAIT_FOR_NEUTRAL) return false;
        s_entry = TITLE_MENU_READY;
        s_selection = 3;
        HandleMain(false, false, true, false);
        if (s_mode != TITLE_QUIT_CONFIRM || s_selection != 1) return false;
        QuitAccepted(true, false, false, false);
        if (!QuitAccepted(false, false, true, false)) return false;
        if (QuitAccepted(false, false, false, true) || s_mode != TITLE_MAIN || s_selection != 3) return false;
        HandleMain(false, false, true, false);
        if (QuitAccepted(false, false, true, false) || s_mode != TITLE_MAIN) return false;
        s_selection = 1;
        HandleMain(false, false, true, false);
        HandleSlots(false, false, false, true, true);
        if (s_mode != TITLE_MAIN) return false;
    }
    waitRelease = false;
    s_entry = TITLE_MENU_READY;
    s_selection = 0;
    if (!strcmp(page, "quit") && FixBack()) AskQuit(false);
    else if (!strcmp(page, "slots")) HandleMain(false, false, true, false);
    else if (!strcmp(page, "load")) HandleMain(false, true, true, false);
    else if (!strcmp(page, "options")) {
        s_selection = 2;
        HandleMain(false, false, true, false);
    } else if (!strcmp(page, "overwrite")) {
        s_mode = TITLE_NEW_CONFIRM;
        s_selection = Options_Polish() || Options_FullUI() ? 1 : 0;
        s_pendingSlot = 0;
    } else if (strcmp(page, "main")) return false;
    VR_SetHistoricalUiHint(VR_UI_TITLE, s_mode, 1);
    return true;
}

bool VR_TitleMenu_RestoreIntro()
{
    return EnvEnabled("SDW_VR_TITLE_NEW_GAME_FIX", true) &&
           EnvEnabled("SDW_VR_INTRO_LEVEL_RESTORATION", true);
}

int VR_TitleMenu_TestNewGame(const char *action, int slot)
{
    if (!s_enabled || s_mode != TITLE_MAIN || g_pProgress->currentLevel != SCENE_WHEEL || slot < 0 || slot >= 3)
        return 0;
    const bool load = !strcmp(action, "load");
    HandleMain(false, load, true, false);
    for (int i = 0; i < slot; ++i)
        HandleSlots(false, true, false, false, load);
    const bool occupied = MCard_TitleSlotState(slot);
    if (!strcmp(action, "cancel-empty")) {
        HandleSlots(false, false, false, true, false);
        return !occupied && s_mode == TITLE_MAIN && !(g_gameFlags & GF_FADE_EXIT);
    }
    HandleSlots(false, false, true, false, load);
    if (!strcmp(action, "legacy"))
        return !occupied && s_mode == TITLE_NEW_SLOT && !(g_gameFlags & GF_FADE_EXIT);
    if (!load && occupied) {
        if (s_mode != TITLE_NEW_CONFIRM)
            return 0;
        const bool refuse = !strcmp(action, "refuse");
        const bool cancel = !strcmp(action, "cancel-overwrite");
        HandleConfirm(false, (s_selection==1)!=refuse, !cancel, cancel);
        if (refuse || cancel)
            return s_mode == TITLE_NEW_SLOT && s_selection == slot && !(g_gameFlags & GF_FADE_EXIT);
    }
    const bool intro = VR_TitleMenu_RestoreIntro();
    if (!(g_gameFlags & GF_FADE_EXIT) || g_pProgress->currentLevel != SCENE_WHEEL ||
        !g_pProgress->runtimeBits.cardOpen || !g_pProgress->runtimeBits.saveSlotValid ||
        g_pProgress->saveSlot != slot || g_pProgress->IsLevelDone(SCENE_LVL_00) != (intro ? 0 : 1) ||
        g_pProgress->IsLevelDone(SCENE_LVL_01) || g_pProgress->sheepToCatch != (intro ? 17 : 16) ||
        g_pProgress->slotIcon != SCENE_LVL_00 || g_pProgress->bonusCount || g_pProgress->bonusPoints)
        return 0;
    g_pProgress->Level_FinishScene(1); // Same scene dispatch as the end of the fade.
    const auto loaded = [](int scene) {
        return g_pProgress->currentLevel == scene &&
               (g_gameFlags & GF_LEVEL_LOADED_A) && (g_gameFlags & GF_LEVEL_LOADED_B);
    };
    if (intro) {
        if (!loaded(SCENE_INTRO))
            return 0;
        g_pProgress->Level_FinishScene(1); // Simulate only the end of Intro.
        return loaded(SCENE_LVL_00) && !g_pProgress->IsLevelDone(SCENE_LVL_00);
    }
    if (!loaded(SCENE_HUB))
        return 0;
    g_pProgress->SetSceneExitTarget(SCENE_LVL_01); // The target selected by the first door.
    g_pProgress->Level_FinishScene(1);
    if (!loaded(SCENE_LVL_01))
        return 0;
    g_pProgress->Level_FinishScene(0);
    if (!loaded(SCENE_HUB))
        return 0;
    g_pProgress->Level_FinishScene(0);
    return loaded(SCENE_WHEEL);
}

#else

extern "C" void VR_TitleMenu_SetEnabled(int) {}
extern "C" void VR_TitleMenu_OnScene(int) {}
extern "C" int VR_TitleMenu_IsActive(void) { return 0; }
extern "C" void VR_TitleMenu_PreferLoadSlot(int) {}
extern "C" int VR_TitleMenu_PreferredLoadSlot(void) { return -1; }
extern "C" int VR_TitleMenu_UsesWheelPresentation(void) { return 0; }
extern "C" int VR_TitleMenu_GetStageCamera(float *, float *) { return 0; }
extern "C" void VR_TitleMenu_Update(void) {}
extern "C" void VR_TitleMenu_RenderPanel(void) {}

#endif
