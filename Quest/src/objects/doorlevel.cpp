/* ScnObject::Text_GetClassString is declared as char *(u8), as it is defined, so the decorated names agree at link. */

#include "sdw_types.h"
#include "sdw_enums.h"
#include "scenaric_props.h"
class Instance;
struct Animator;
u32 Anim_Start(Instance *instance, Animator *animator, u16 id, u32 flags);

#define SDW_MEMBERS_ScnObject            \
    static void *operator new(uptr size); \
    void SetUpdateMode(u8 mode);

#include "sdw_classes.h"
#include "../engine/progress.h"
#include "../engine/scn_tools.h"
#include "animation.h"
#include "../engine/fade.h"
#include "../engine/text.h"
#include "doorlevel.h"
#ifdef SDW_ENABLE_VR
#include "../engine/cine.h"
#include "../engine/draw2d.h"
#include "../engine/screen.h"
#include "../platform/options.h"
#include "../vr/vr.h"
extern "C" char *getenv(const char *);
#endif
#define SDW_INLINE_INSTANCE_INST 1
#include "instance_inlines.h"
#undef SDW_INLINE_INSTANCE_INST
#define SDW_INLINE_SCNOBJECT_GETCLASSID 1
#define SDW_INLINE_SCNOBJECT_GETHEADING 1
#define SDW_INLINE_SCNOBJECT_SETUPDATEMODE_U8 1
#include "../engine/scenaric_inlines.h"
#undef SDW_INLINE_SCNOBJECT_GETCLASSID
#undef SDW_INLINE_SCNOBJECT_GETHEADING
#undef SDW_INLINE_SCNOBJECT_SETUPDATEMODE_U8
#define SDW_INLINE_SCNBODY_ANIMFLAGS_U16 1
#define SDW_INLINE_SCNBODY_PLAYANIM_U16_S32_S32 1
#include "../engine/scn_body_inlines.h"
#undef SDW_INLINE_SCNBODY_ANIMFLAGS_U16
#undef SDW_INLINE_SCNBODY_PLAYANIM_U16_S32_S32
#define SDW_INLINE_PROGRESS_SETSCENEEXITTARGET_S8 1
#include "../engine/progress_inlines.h"
#undef SDW_INLINE_PROGRESS_SETSCENEEXITTARGET_S8
#define SDW_INLINE_PROGRESS_GETLEVELINDEXA 1
#include "../engine/progress_inlines.h"
#undef SDW_INLINE_PROGRESS_GETLEVELINDEXA
extern u32 *g_screenLayerBase;
const char *g_levelLabels[18] = {"0", "1",  "2", "3",  "4",  "B1", "5",  "6",  "7",
                                 "8", "B2", "9", "10", "11", "12", "13", "14", "X"};
char g_emptyLevelLabel[1];

#define SDW_INLINE_FREE_PROPERTY_VOID_U32 1
#include "../engine/scn_tools_inlines.h"
#undef SDW_INLINE_FREE_PROPERTY_VOID_U32
inline Box *PropertyBox(void *record, s32 offset)
{
    return Scn_GetPropBox(record, offset);
}
inline s32 BoxContains(Box *box, Vec3s *point)
{
    return point->x >= box->min[0] && point->x <= box->max[0] && point->y >= box->min[1] && point->y <= box->max[1] &&
           point->z >= box->min[2] && point->z <= box->max[2];
}
inline s16 AngleDifference(s32 a, s32 b)
{
    return (s16)((a - b + 0x800) & 0xfff) - 0x800;
}
#define ABS_VALUE(x) ((x) >= 0 ? (x) : -(x))
#define SDW_INLINE_FREE_SCREENWIDTHS32 1
#include "../engine/screen_inlines.h"
#undef SDW_INLINE_FREE_SCREENWIDTHS32
#define SDW_INLINE_FREE_SCREENHEIGHTS32 1
#include "../engine/screen_inlines.h"
#undef SDW_INLINE_FREE_SCREENHEIGHTS32

const char *DoorLevel::GetLevelLabel(s8 level)
{
    if (level < SCENE_LVL_00 || level > SCENE_LVL_17)
        return g_emptyLevelLabel;
    return g_levelLabels[level];
}

static void DrawLevelInfo(DoorLevel *door, s8 level)
{
    Text_SetWindow(g_screenLayerBase + 6, 32, ScreenHeightS32() - 48, ScreenWidthS32() - 64, 32, 1);
    Text_SetFont(FONT_GAME);
    const u8 status = !g_pProgress->IsLevelDone(level) ? DOORLEVELSTR_NOT_COMPLETED :
                      (level && !g_pProgress->IsTimeKeeperDone(level)) ? DOORLEVELSTR_COMPLETED :
                      DOORLEVELSTR_FULLY_COMPLETED;
    Text_PrintfStyled(TEXTALIGN_CENTER, 1, "%s %s: %s", door->Text_GetClassString(DOORLEVELSTR_LEVEL),
                     door->GetLevelLabel(level), door->Text_GetClassString(status));
    Hud_EndBox_stub();
}

#ifdef SDW_ENABLE_VR
static Wolf *s_vrInfoWolf;

bool DoorLevel_VrInfoEnabled()
{
    const char *enabled = getenv("SDW_VR_HUB_LEVEL_INFO_FIX");
    const char *world = getenv("SDW_VR_NATIVE_WORLD");
    const char *panel = getenv("SDW_VR_PAUSE_PANEL");
    return g_options.vr && enabled && enabled[0] == '1' && !enabled[1] &&
           world && world[0] == '1' && (!panel || panel[0] != '0');
}

void DoorLevel_ResetVrInfo()
{
    s_vrInfoWolf = nullptr;
    VR_SetHistoricalUiHint(VR_UI_HUB_LEVEL_INFO, 0, 0);
}

bool DoorLevel_QueueVrInfo(Wolf *wolf, bool show)
{
    if (!show || wolf->ctxAction.action != CTX_LEVELDOOR || !wolf->ctxAction.target ||
        wolf->ctxAction.target->GetClassId() != CLASSID_DOORLEVEL ||
        g_pProgress->currentLevel != SCENE_HUB || !DoorLevel_VrInfoEnabled())
        return false;
    s_vrInfoWolf = wolf;
    return true;
}

void DoorLevel_FinishVrInfo()
{
    Wolf *wolf = s_vrInfoWolf;
    s_vrInfoWolf = nullptr;
    if (!wolf || wolf->ctxAction.action != CTX_LEVELDOOR || !wolf->ctxAction.target ||
        VR_GetHistoricalUiType() != VR_UI_NONE ||
        Cine_IsActiveBridge() || VR_IsSamCaptureTvActive())
        return;
    // The historical sky clear can discard draws made during interaction queries.
    // Flush only this label into the existing stereo overlay after the scene.
    VR_SetHistoricalUiHint(VR_UI_HUB_LEVEL_INFO, 0, 1);
    VR_SetHistoricalPanelCapture(VR_UI_HUB_LEVEL_INFO);
    HudElement hud(HudElement::Stretch);
    auto *door = static_cast<DoorLevel *>(wolf->ctxAction.target);
    wolf->DrawActionPrompt(&wolf->ctxAction, 0, 0, nullptr, 1, true);
    g_pPolyBin->Flush();
    DrawLevelInfo(door, door->levelNumber + (door->enteredFromBack != 0));
    g_pPolyBin->Flush();
    VR_SetHistoricalPanelCapture(VR_UI_NONE);
}
#endif

void DoorLevel::PostLoadInit()
{
    u16 *props;
    enteredFromBack = 0;
    wolfFacingDoor = 0;
    props = record;
    levelNumber = (s8)Property(props, 4);
    backBox = PropertyBox(record, 0);
    state = DOORLEVEL_ST_INIT;
    SetUpdateMode(SCN_UPD_NORMAL);
}

void DoorLevel::Update()
{
    switch (state) {
        case DOORLEVEL_ST_INIT:
            PlayAnim(APORTE01_ANIM_CLOSE2, 0, 1);
            state = DOORLEVEL_ST_CLOSED;
            break;
        case DOORLEVEL_ST_OPEN:
            if (wolfFacingDoor)
                PlayAnim(APORTE01_ANIM_BACK, 0, 1);
            else
                PlayAnim(APORTE01_ANIM_OPEN, 0, 1);
            state = DOORLEVEL_ST_OPENED;
            if (enteredFromBack && levelNumber)
                g_pProgress->SetSceneExitTarget((s8)(levelNumber + 1));
            else
                g_pProgress->SetSceneExitTarget(levelNumber);
            Fade_StartLevelExit(((Anim_GetDurationMs(Inst(), APORTE01_ANIM_OPEN, 1) << 12) / 1000) + 0x800);
            break;
        case DOORLEVEL_ST_OPENED:
            if (AnimFlags(ANIM_F_FINISHED)) {
                if (wolfFacingDoor)
                    PlayAnim(APORTE01_ANIM_BACK1, 0, 1);
                else
                    PlayAnim(APORTE01_ANIM_OPEN1, 0, 1);
                state = DOORLEVEL_ST_CLOSED;
            }
            break;
    }
    AdvanceAnim();
}

sptr DoorLevel::HandleMessage(ScnObject *sender, u32 msgId, void *arg)
{
    struct Work {
        s8 levelIndex;
        s32 theta;
    } work;
    work.levelIndex = levelNumber;
    switch (msgId) {
        case MSG_QUERY_ACTION:
            if (sender->GetClassId() == CLASSID_WOLF) {
                enteredFromBack = 0;
                if (backBox && BoxContains(backBox, &sender->pos)) {
                    enteredFromBack = 1;
                    work.levelIndex++;
                }
#ifdef SDW_ENABLE_VR
                if (DoorLevel_VrInfoEnabled() && g_pProgress->currentLevel == SCENE_HUB)
                    return CTX_LEVELDOOR;
#endif
                DrawLevelInfo(this, work.levelIndex);
                return CTX_LEVELDOOR;
            }
            break;
        case MSG_USE:
            if (sender->GetClassId() == CLASSID_WOLF) {
                state = DOORLEVEL_ST_OPEN;
                work.theta = HeadingTo(&sender->pos);
                wolfFacingDoor = ABS_VALUE(AngleDifference(work.theta, GetHeading())) < 0x400;
            }
            return 1;
        case MSG_DOORLEVEL_QUERY:
            if (!g_pProgress->IsLevelDone(work.levelIndex))
                return DOORLEVEL_NOT_DONE;
            if (g_pProgress->GetLevelIndexA() == work.levelIndex)
                return DOORLEVEL_CURRENT;
            return DOORLEVEL_DONE;
    }
    return 0;
}

void DoorLevel::Reset()
{
    PlayAnim(APORTE01_ANIM_CLOSE2, 0, 0);
}
void DoorLevel::Render(Camera *view)
{
    if (levelNumber)
        ScnBody::Render(view);
}
ScnObject *DoorLevel_Create(void *record)
{
    ScnBody *object = new DoorLevel;
    object = object->Init(record, 0);
    return object;
}
