// This adapter keeps the original slot, language, resume and pause state machines.
enum Field {
    SoundMusic=VX_COUNT, SoundVoice, SoundFx, Subtitle, Bob, Amplitude, TurnSnap, Degrees,
    Scale, Quality, WorldSamples, Neutral, TvSpatial, CameraModeField, GoText, GoVoice, GoLevel, GoGuide, CenterView,
    Restore, RestoreAll, Return, Info, Category
};
static const Page sections[] = {DisplayPage, AudioPage, ComfortPage, ControlsPage, CinemaPage, LanguagesPage, CheatsPage};
static const char *const sectionNames[] = {"Graphics","Audio",nullptr,"Controls","Interface and cinema","Languages","Extras and cheats"};
static const char *CategoryName(int i) { return i==2 ? Tr(Comfort) : Local(sectionNames[i]); }
static int Section(Page page)
{
    for (int i=0; i<7; ++i) if (sections[i]==page) return i;
    return -1;
}

struct Row { int id; const char *label; };
struct Rows {
    Row data[16];
    int count;
    void add(int id, const char *label) { data[count++] = {id,label}; }
};

static Rows Layout(Page page)
{
    Rows list = {};
    auto add = [&](int id, const char *label) { list.add(id,Local(label)); };
    const auto &v = *Options_VrPreferences();
    switch (page) {
        case Root:
            for (int i=0; i<7; ++i) list.add(Category+i,CategoryName(i));
            add(RestoreAll,"Reset all");
            break;
        case DisplayPage:
            add(Quality,"Textures");
            add(Scale,"Resolution");
#ifdef SDW_QUEST_GAMEPLAY
            list.add(WorldSamples,Tr(AntiAliasing));
#endif
            break;
        case AudioPage:
            add(SoundMusic,"Music");
            add(SoundVoice,"Dialogues");
            add(SoundFx,"Sound effects");
            add(VX_MUSIC,"Soundtrack");
            break;
        case ComfortPage:
            add(CameraModeField,"Camera mode");
            if (!Options_ToonCamera()) {
                list.add(Bob,Tr(WalkMotion));
                if (v.walkBob) list.add(Amplitude,Tr(Intensity));
            }
            list.add(TurnSnap,Tr(Turn));
            if (v.snapTurn) list.add(Degrees,Tr(Angle));
            else {
                add(VX_SPEED,"Turn speed");
                add(VX_ACCEL,"Acceleration");
            }
            add(VX_HEAD,"Move relative to");
            if (menu.fromPause) list.add(CenterView,Tr(Recenter));
            break;
        case ControlsPage:
            add(VX_INVERT,"Invert turn");
            add(VX_DEAD,"Stick dead zone");
            add(GoGuide,"Touch Plus guide");
            break;
        case GuidePage:
            for (int i=0; i<8; ++i) list.add(Info,words[67+i][LanguageColumn()]);
            break;
        case CinemaPage:
            add(VX_UI_SCALE,"UI size");
            add(VX_UI_DISTANCE,"UI distance");
            add(VX_UI_Y,"UI height");
            add(TvSpatial,"TV anchoring");
            add(VX_TV_SCALE,"TV size");
            add(VX_TV_DISTANCE,"TV distance");
            add(VX_TV_Y,"TV height");
            add(VX_LINES,"CRT scanlines");
            add(VX_GADGET,"Gadget size");
            add(VX_SHEEP,"Sheep opacity");
            break;
        case LanguagesPage:
            list.add(GoText,Tr(TextLanguage));
            list.add(GoVoice,Tr(Voices));
            add(Subtitle,"Subtitles");
            break;
        case CheatsPage:
            list.add(Neutral,Tr(Sam));
            add(GoLevel,"Choose a level");
            break;
        default: return list;
    }
    if (Section(page)>=0) add(Restore,"Reset category");
    add(Return,"Back");
    return list;
}

static int ReadField(int id)
{
    const auto &p = *Options_VrPreferences();
    if (id==VX_MUSIC && Music_Forced()>=0) return Music_Forced();
    if (id < VX_COUNT) return Options_Extra(id);
    switch (id) {
        case SoundMusic: return g_pProgress->streamVolumeA;
        case SoundVoice: return g_pProgress->streamVolumeB;
        case SoundFx: return g_pProgress->sfxVolume;
        case Subtitle: return g_pProgress->optionBits.gate;
        case CameraModeField: return Options_ToonCamera();
        case Bob: return p.walkBob;
        case Amplitude: return p.walkBobMm;
        case TurnSnap: return p.snapTurn;
        case Degrees: return p.snapDegrees;
        case Scale: return p.resolutionPercent;
        case Quality: return p.hdTextures;
#ifdef SDW_QUEST_GAMEPLAY
        case WorldSamples: return Options_VrMsaa();
#endif
        case TvSpatial: return Options_TvSpatial();
        case Neutral: return Options_VrSamNeutralized();
        default: return 0;
    }
}

static void Preview(int id, int value)
{
    if (id < SoundMusic || id > Subtitle) return;
    if (id == SoundMusic) g_pProgress->streamVolumeA = (u8)value;
    if (id == SoundVoice) g_pProgress->streamVolumeB = (u8)value;
    if (id == SoundFx) g_pProgress->sfxVolume = (u8)value;
    if (id == Subtitle) g_pProgress->optionBits.gate = value != 0;
    Progress_ApplyVrAudio();
}

static bool SaveAudio()
{
    if (!Progress_SaveVrAudio()) return false;
    if (menu.fromPause) PauseMenu_KeepVrAudio();
    return true;
}

static bool StoreField(int id, int value)
{
    if (id < VX_COUNT) return Options_SaveExtra(id,id+1,value)!=0;
    if (id <= Subtitle) return SaveAudio();
    VrPlayerOptions p = *Options_VrPreferences();
    switch (id) {
        case CameraModeField: return Options_SaveToonCamera(value)!=0;
        case Bob: p.walkBob=value; break;
        case Amplitude: p.walkBobMm=value; break;
        case TurnSnap: p.snapTurn=value; break;
        case Degrees: p.snapDegrees=value; break;
        case Scale: p.resolutionPercent=value; break;
        case Quality: p.hdTextures=value; break;
#ifdef SDW_QUEST_GAMEPLAY
        case WorldSamples: return Options_VrSaveMsaa(value)!=0;
#endif
        case TvSpatial: return Options_SaveTvSpatial(value)!=0;
        case Neutral: Options_VrSetSamNeutralized(value); return true;
        default: return false;
    }
    return Options_VrSavePreferences(&p)!=0;
}

static bool RestoreSettings(Page page)
{
    const bool all = page==Root;
    VrPlayerOptions p = *Options_VrPreferences();
    if (all || page==DisplayPage) { p.resolutionPercent=100; p.hdTextures=0; }
#ifdef SDW_QUEST_GAMEPLAY
    if ((all || page==DisplayPage) && !Options_VrSaveMsaa(4)) return false;
#endif
    if (all || page==ComfortPage) {
        p.walkBob=1; p.walkBobMm=8; p.snapTurn=0; p.snapDegrees=30;
    }
    if ((all || page==ComfortPage || page==DisplayPage) && !Options_VrSavePreferences(&p)) return false;
    if (all) {
        if (!Options_SaveExtra(0,VX_COUNT,0)) return false;
    } else {
        if (page==DisplayPage && !Options_SaveExtra(VX_MIRROR,VX_MUSIC,0)) return false;
        if (page==ComfortPage && !Options_SaveExtra(VX_SPEED,VX_INVERT,0)) return false;
        if (page==ControlsPage && !Options_SaveExtra(VX_INVERT,VX_UI_SCALE,0)) return false;
        if (page==CinemaPage && !Options_SaveExtra(VX_UI_SCALE,VX_COUNT,0)) return false;
    }
    if ((all || page==ComfortPage) && !Options_SaveToonCamera(1)) return false;
    if ((all || page==CinemaPage) && !Options_SaveTvSpatial(1)) return false;
    if (all || page==AudioPage) {
        if (!all && !Options_SaveExtra(VX_MUSIC,VX_MUSIC+1,0)) return false;
        Preview(SoundMusic,192); Preview(SoundVoice,255); Preview(SoundFx,255);
    }
    if (all || page==LanguagesPage) {
        LangPack_ResetChoices();
        Preview(Subtitle,1);
    }
    if ((all || page==AudioPage || page==LanguagesPage) && !SaveAudio()) return false;
    if (all || page==CheatsPage) Options_VrSetSamNeutralized(0);
    return true;
}

static void RequestRestart()
{
    if (!VR_ResumeCanRestartFromOptions()) return;
    menu.restartRow=menu.row;
    menu.returnPage=menu.page;
    menu.returnRow=menu.row;
    SetPage(RestartConfirm,1);
}

static bool FullInput(const Rows &rows, bool up, bool down, bool left, bool right, bool accept, bool back)
{
    const int id=rows.data[menu.row].id;
    if (menu.editing) {
        if (back || accept) {
            menu.editing=false;
            menu.waitRelease=true;
            menu.saveFailed=!back && !StoreField(id,menu.draft);
            if (back || menu.saveFailed) Preview(id,menu.beforeEdit);
            else if ((id==Scale || id==Quality || id==WorldSamples) && menu.draft!=menu.beforeEdit) RequestRestart();
        } else if (left!=right) {
            const int dir=right ? 1 : -1;
            VrLimit l={0,1,1,0};
            if (id<VX_COUNT) l=vrLimits[id];
            else if (id<=SoundFx) l={0,255,8,0};
            else if (id==WorldSamples) l={0,4,2,4};
            else if (id==Scale) l={50,100,5,75};
            else if (id==Amplitude) l={0,25,1,8};
            else if (id==Degrees) l={15,60,15,30};
            menu.draft=Clamp(menu.draft+l.step*dir,l.low,l.high);
            Preview(id,menu.draft);
        }
        return false;
    }
    if (back || (accept && id==Return)) {
        if (menu.page==Root) BackOnePage();
        else if (menu.page==GuidePage) SetPage(ControlsPage,2);
        else SetPage(Root,Section(menu.page));
        return false;
    }
    if (!accept) {
        if (up!=down) menu.row=Clamp(menu.row+(down ? 1 : -1),0,rows.count-1);
        return false;
    }
    if (id>=Category) SetPage(sections[id-Category],0);
    else if (id==GoGuide) SetPage(GuidePage,0);
    else if (id==GoText && LangPack_Count()) SetPage(TextList,LangPack_ChosenText());
    else if (id==GoVoice) {
        int row=0;
        for (int i=1;i<VoiceCount();++i) if (VoiceAt(i)==LangPack_ChosenVoices()) row=i;
        SetPage(VoiceList,row);
    } else if (id==CenterView) {
        VR_OptionsMenu_Close();
        return true;
    } else if (id==GoLevel) SetPage(LevelList,0);
    else if (id==Restore || id==RestoreAll) {
        menu.returnPage=menu.page;
        menu.returnRow=menu.row;
        SetPage(ResetConfirm,1);
    } else if (id<GoText && (id!=VX_MUSIC || (Music_Available() && Music_Forced()<0)) && !(id==TvSpatial && Options_TvForced())) {
        menu.draft=menu.beforeEdit=ReadField(id);
        menu.editing=menu.waitRelease=true;
        menu.saveFailed=false;
    }
    return false;
}

static void FullDraw(const Rows &rows)
{
    const int section=Section(menu.page);
    Print(20,section>=0 ? CategoryName(section) : Local(menu.page==Root ? "Settings" : "Touch Plus guide"));
    const int first=Clamp(menu.row-3,0,rows.count>6 ? rows.count-6 : 0);
    for (int i=first;i<first+6 && i<rows.count;++i) {
        const auto row=rows.data[i];
        const int id=row.id;
        const int v=menu.editing && menu.row==i ? menu.draft : ReadField(id);
        char value[160]={}, line[320];
        const char *name=nullptr;
        if (id==VX_MUSIC) name=Local(!Music_Available()?"Remastered unavailable":v?"Remastered":"Original music");
        else if (id==WorldSamples) name=v==4?"MSAA 4x":v==2?"MSAA 2x":Tr(Disabled);
        else if (id==CameraModeField) name=v ? "Toon" : Local("Classic");
        else if (id==TvSpatial) name=Local(v?"Fixed in space":"Follows head");
        else if (id==GoText) name=DisplayName(LangPack_ChosenText());
        else if (id==GoVoice) name=LangPack_ChosenVoices()<0 ? Local("Follow text") : DisplayName(LangPack_ChosenVoices());
        else if (id==VX_HEAD) name=Local(v?"Head":"Body");
        else if (id==TurnSnap) name=Tr(v?Snap:Smooth);
        else if (id==Quality) name=v ? Tr(Hd) : Local("Original");
        else if (id==VX_SIZE) snprintf(value,sizeof(value),"%d x %d",320*(v+1),180*(v+1));
        else if (id==VX_SPEED || id==VX_ACCEL) snprintf(value,sizeof(value),"%d %s",v,id==VX_SPEED?"deg/s":"deg/s2");
        else if (id==VX_TV_DISTANCE || id==VX_UI_DISTANCE || id==VX_TV_Y || id==VX_UI_Y)
            snprintf(value,sizeof(value),"%d cm",v);
        else if (id==VX_UI_SCALE || id==VX_TV_SCALE || id==VX_GADGET || id==VX_DEAD || id==VX_SHEEP || id==Scale)
            snprintf(value,sizeof(value),"%d %%",v);
        else if (id>=SoundMusic && id<=SoundFx) snprintf(value,sizeof(value),"%d %%",(v*100+127)/255);
        else if (id==Degrees || id==Amplitude) snprintf(value,sizeof(value),"%d %s",v,id==Degrees?"deg":"mm");
        else if (id<GoText) name=Tr(v?On:Off);
        if (name) snprintf(value,sizeof(value),"%s",name);
        snprintf(line,sizeof(line),"%s%s%s",row.label,*value?"   \267   ":"",value);
        Print(50+(i-first)*22,line,i==menu.row);
    }
    if (rows.count>6) {
        char page[24]; snprintf(page,sizeof(page),"%d / %d",menu.row+1,rows.count);
        Print(178,page);
    }
    Print(198,Tr(menu.editing?EditKeys:MenuKeys));
    const int id=rows.data[menu.row].id;
    if (menu.saveFailed) Print(219,Tr(SaveFailed));
    else if (menu.restartFailed) Print(219,Tr(RestartFailed));
    else if (id==VX_MUSIC && Music_Forced()>=0) Print(219,Local("Launch override"));
    else if (id==TvSpatial && Options_TvForced()) Print(219,Local("Launch override"));
    else if (id==GoText) Print(219,Tr(NextScene));
    else if (id==Quality && !Options_VrHdAvailable()) Print(219,Tr(HdMissing));
    else if (id==Quality && VR_OptionsHdFallbackPages()) Print(219,Tr(HdPartial));
    else if (id==Scale || id==Quality || id==WorldSamples) Print(219,Tr(NextLaunch));
}
