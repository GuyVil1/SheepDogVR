#include "vr_options_menu.h"
#include "../objects/battery.h"
#include "../objects/doorlevel.h"

#ifdef SDW_ENABLE_VR
#include "../objects/animation.h"
#include "../objects/vr_neck.h"
void Game_RenderStaticWorld();
#include "sdw_types.h"
#include "sdw_enums.h"
#include "scenaric_props.h"
#include "sdw_classes.h"
#include "../platform/vr_music.h"
#include "../platform/options.h"
#include "../platform/platform.h"
#include "../vr/vr.h"
#include "../vr/vr_resume_state.h"

#include "draw2d.h"
#include "fade.h"
#include "fixed_math.h"
#include "game_state.h"
#include "interface.h"
void Ui_DrawTextBox(TextBox *, u16);
#include "input.h"
#include "langpack.h"
#include "maths.h"
#include "map.h"
#include "progress_inventory.h"
#include "object_lookup.h"
#include "pause_menu.h"
#include "progress.h"
#include "scenaric.h"
#include "stream_player.h"
#include "scenaric_loop.h"
#include "screen.h"
#include "screen_inlines.h"
#include "text.h"
#include "time.h"
#include "tex_scroll.h"
#include "vr_title_menu.h"
#include "../objects/mcard.h"
#include "../objects/camera.h"

#include "../sdk/crt.h"

extern "C" char *getenv(const char *name);
extern "C" double atof(const char *value);
extern u32 *g_screenLayerBase;
extern const char *g_levelLabels[18];

namespace {

enum Label {
    Options, Audio, Comfort, Controls, Display, Cheats, Back, TextLanguage, Voices,
    Music, Effects, Subtitles, FollowText, WalkMotion, Intensity, Turn, Angle,
    Smooth, Snap, On, Off, Recenter, Resolution, Textures, Original, Hd, Sam,
    NextScene, NextLaunch, Now, HdMissing, HdPartial, SaveFailed, NoVoices,
    EnglishHelp, EnglishMenu, VoiceVolume, MenuKeys, EditKeys,
    RestartQuestion, RestartWarning, RestartFailed, Yes, No, AntiAliasing, Disabled
};

// Original fonts use the game's single-byte encoding. Keep these labels
// readable with either the original font or a language pack's replacement.
// Columns: English, French, German, Dutch, Spanish, Italian, Brazilian Portuguese.
constexpr const char *labels[][7] = {
    {"VR Options", "Options VR", "VR-Optionen", "VR-opties", "Opciones VR", "Opzioni VR", "Opcoes VR"},
    {"Language and audio", "Langues et audio", "Sprache und Audio", "Taal en audio", "Idioma y audio", "Lingua e audio", "Idioma e audio"},
    {"VR comfort", "Confort VR", "VR-Komfort", "VR-comfort", "Comodidad VR", "Comfort VR", "Conforto VR"},
    {"Touch Plus controls", "Commandes Touch Plus", "Touch Plus-Steuerung", "Touch Plus-bediening", "Controles Touch Plus", "Comandi Touch Plus", "Controles Touch Plus"},
    {"VR display", "Affichage VR", "VR-Anzeige", "VR-weergave", "Pantalla VR", "Schermo VR", "Tela VR"},
    {"Cheats", "Cheats", "Cheats", "Cheats", "Trucos", "Trucchi", "Truques"},
    {"Back", "Retour", "Zurueck", "Terug", "Volver", "Indietro", "Voltar"},
    {"Text language", "Langue des textes", "Textsprache", "Teksttaal", "Idioma del texto", "Lingua del testo", "Idioma do texto"},
    {"Voices", "Voix", "Sprachausgabe", "Stemmen", "Voces", "Voci", "Vozes"},
    {"Music", "Musique", "Musik", "Muziek", "Musica", "Musica", "Musica"},
    {"Effects", "Effets", "Effekte", "Effecten", "Efectos", "Effetti", "Efeitos"},
    {"Subtitles", "Sous-titres", "Untertitel", "Ondertiteling", "Subtitulos", "Sottotitoli", "Legendas"},
    {"Follow text language", "Suivre la langue des textes", "Wie Textsprache", "Zelfde als teksttaal", "Seguir idioma del texto", "Come il testo", "Seguir idioma do texto"},
    {"Walk motion", "Mouvement de marche", "Gehbewegung", "Loopbeweging", "Balanceo al caminar", "Oscillazione in marcia", "Balanco ao caminhar"},
    {"Intensity", "Intensit\xe9", "Staerke", "Sterkte", "Intensidad", "Intensita", "Intensidade"},
    {"Rotation", "Rotation", "Drehung", "Draaien", "Giro", "Rotazione", "Rotacao"},
    {"Snap angle", "Angle par cran", "Drehwinkel", "Draaihoek", "Angulo de giro", "Angolo di rotazione", "Angulo de giro"},
    {"Smooth", "Fluide", "Fliessend", "Vloeiend", "Suave", "Fluida", "Suave"},
    {"Snap", "Par crans", "Schrittweise", "In stappen", "Por pasos", "A scatti", "Em etapas"},
    {"On", "Activ\xe9", "An", "Aan", "Activado", "Attivo", "Ativado"},
    {"Off", "D\xe9sactiv\xe9", "Aus", "Uit", "Desactivado", "Disattivo", "Desativado"},
    {"Recenter view", "Recentrer la vue", "Ansicht zentrieren", "Beeld centreren", "Centrar vista", "Centra vista", "Centralizar visao"},
    {"VR resolution", "R\xe9solution VR", "VR-Aufloesung", "VR-resolutie", "Resolucion VR", "Risoluzione VR", "Resolucao VR"},
    {"Texture quality", "Qualit\xe9 des textures", "Texturqualitaet", "Textuurkwaliteit", "Calidad de texturas", "Qualita texture", "Qualidade das texturas"},
    {"Original", "Originale", "Original", "Origineel", "Original", "Originale", "Original"},
    {"HD", "HD", "HD", "HD", "HD", "HD", "HD"},
    {"Neutralize Sam", "Neutraliser Sam", "Sam neutralisieren", "Sam uitschakelen", "Neutralizar a Sam", "Neutralizza Sam", "Neutralizar Sam"},
    {"Next scene", "Prochaine scene", "Naechste Szene", "Volgende scene", "Siguiente escena", "Prossima scena", "Proxima cena"},
    {"Next launch", "Prochain lancement", "Naechster Start", "Volgende start", "Proximo inicio", "Prossimo avvio", "Proxima inicializacao"},
    {"Immediate", "Immediat", "Sofort", "Direct", "Inmediato", "Immediato", "Imediato"},
    {"HD pack missing. Original textures in use.", "Pack HD absent. Textures originales utilisees.", "HD-Paket fehlt. Originaltexturen aktiv.", "HD-pakket ontbreekt. Originele texturen actief.", "Falta el pack HD. Texturas originales.", "Pacchetto HD assente. Texture originali.", "Pacote HD ausente. Texturas originais."},
    {"Some HD pages were replaced by originals.", "Certaines pages HD sont remplacees par les originales.", "Einige HD-Seiten wurden durch Originale ersetzt.", "Enkele HD-pagina's zijn vervangen door originelen.", "Algunas paginas HD usan los originales.", "Alcune pagine HD usano le originali.", "Algumas paginas HD usam as originais."},
    {"Could not save this setting.", "Impossible d'enregistrer ce reglage.", "Speichern fehlgeschlagen.", "Opslaan mislukt.", "No se pudo guardar.", "Salvataggio non riuscito.", "Nao foi possivel salvar."},
    {"No voices for the selected text language.", "Pas de voix pour la langue des textes choisie.", "Keine Stimmen fuer diese Textsprache.", "Geen stemmen voor deze teksttaal.", "No hay voces en el idioma del texto.", "Nessuna voce per la lingua del testo.", "Sem vozes para o idioma do texto."},
    {"Control reference in English", "Aide des commandes en francais", "Steuerungshilfe auf Englisch", "Bedieningshulp in het Engels", "Ayuda de controles en ingles", "Guida comandi in inglese", "Guia de controles em ingles"},
    {"VR menu translation unavailable for this pack", "Traduction VR indisponible pour ce pack", "Keine VR-Uebersetzung fuer dieses Paket", "Geen VR-vertaling voor dit pakket", "Traduccion VR no disponible", "Traduzione VR non disponibile", "Traducao VR indisponivel"},
    {"Voice volume", "Volume des voix", "Stimmenlautstaerke", "Stemvolume", "Volumen de voces", "Volume voci", "Volume das vozes"},
    {"A Select   B Back", "A Valider   B Retour", "A Auswaehlen   B Zurueck", "A Kiezen   B Terug", "A Elegir   B Volver", "A Seleziona   B Indietro", "A Selecionar   B Voltar"},
    {"< > Adjust   A Save   B Cancel", "< > Regler   A Valider   B Annuler", "< > Aendern   A Speichern   B Abbrechen", "< > Aanpassen   A Opslaan   B Annuleren", "< > Ajustar   A Guardar   B Cancelar", "< > Regola   A Salva   B Annulla", "< > Ajustar   A Salvar   B Cancelar"},
    {"Restart now to apply this change?", "Red\xe9marrer maintenant pour appliquer ce changement ?", "Jetzt neu starten und Einstellung anwenden?", "Nu herstarten om de wijziging toe te passen?", "Reiniciar ahora para aplicar el cambio?", "Riavviare ora per applicare la modifica?", "Reiniciar agora para aplicar a alteracao?"},
    {"Unsaved progress will be lost.", "La progression non sauvegard\xe9" "e sera perdue.", "Ungespeicherter Fortschritt geht verloren.", "Niet-opgeslagen voortgang gaat verloren.", "Se perdera el progreso sin guardar.", "I progressi non salvati andranno persi.", "O progresso nao salvo sera perdido."},
    {"Restart failed. Change saved for next launch.", "Red\xe9marrage impossible. Choix enregistr\xe9.", "Neustart fehlgeschlagen. Auswahl gespeichert.", "Herstart mislukt. Keuze opgeslagen.", "No se pudo reiniciar. Cambio guardado.", "Riavvio non riuscito. Scelta salvata.", "Falha ao reiniciar. Escolha salva."},
    {"Yes", "Oui", "Ja", "Ja", "Si", "Si", "Sim"},
    {"No", "Non", "Nein", "Nee", "No", "No", "Nao"},
    {"Anti-aliasing", "Anticr\xe9nelage", "Kantengl\xe4ttung", "Anti-aliasing", "Antialiasing", "Antialiasing", "Antialiasing"},
    {"Disabled", "D\xe9sactiv\xe9", "Aus", "Uit", "Desactivado", "Disattivato", "Desativado"},
};

int LanguageColumn()
{
    switch (LangPack_GameLanguage()) {
        case (u8)GAME_LANG_FRENCH: return 1;
        case (u8)GAME_LANG_GERMAN: return 2;
        case (u8)GAME_LANG_DUTCH: return 3;
        case GAME_LANG_SPANISH: return 4;
        case GAME_LANG_ITALIAN: return 5;
        case GAME_LANG_BRAZILIAN: return 6;
        default: return 0;
    }
}

#include "vr_words.inl"
const char *Tr(Label label)
{
    if (Options_Polish() && label==Options) return Local("Settings");
    if (Options_Polish() && label==Cheats) return Local("Extras and cheats");
    return labels[label][LanguageColumn()];
}

enum Page { Root, AudioPage, ComfortPage, ControlsPage, DisplayPage, CheatsPage, TextList, VoiceList,
            RestartConfirm, LevelList, LevelSlot, LevelConfirm, LevelSaved, HubPause, LevelPause,
            LevelRestartConfirm, HubExitConfirm, CinemaPage, LanguagesPage, GuidePage, ResetConfirm };
constexpr int kVisibleRows = 6;
constexpr Label categories[] = {Audio, Comfort, Controls, Display, Cheats};
constexpr Label audioRows[] = {TextLanguage, Voices, Music, VoiceVolume, Effects, Subtitles, Back};
constexpr Label comfortRows[] = {WalkMotion, Intensity, Turn, Angle, Back};
constexpr Label displayRows[] = {Resolution, Textures,
#ifdef SDW_QUEST_GAMEPLAY
    AntiAliasing,
#endif
    Back};
constexpr const char *help[][2] = {
    {"Left stick: move / menu", "Stick gauche : deplacement / menu"},
    {"Right stick: turn / select gadget", "Stick droit : tourner / choisir le gadget"},
    {"A: action / confirm / dive", "A : action / valider / plonger"},
    {"B: jump / back / surface", "B : saut / retour / remonter"},
    {"X: map | Left stick click: pause", "X : carte | Clic gauche : pause"},
    {"Hold left trigger: gadgets; release: equip", "Trigger gauche maintenu : choix ; relacher : equiper"},
    {"Hold grips: left sprint / right sneak", "Grips maintenus : gauche sprint / droit furtif"},
    {"Mine game: B top, A right, X bottom, Y left", "Mine : B haut, A droite, X bas, Y gauche"},
};

struct MenuState {
    bool active;
    bool fromPause;
    bool waitRelease;
    bool editing;
    bool saveFailed;
    bool restartFailed;
    int restartRow;
    bool hubPause;
    bool levelPause;
    bool hubSavePending;
    bool replaceSlot;
    bool occupied[3];
    Page page, returnPage;
    int returnRow;
    int row;
    int draft;
    int beforeEdit;
    int level;
    int slot;
};

MenuState menu{};

const char *CampaignText(const char *english, const char *french)
{
    if (Options_Polish() || Options_FullUI()) return Local(!strcmp(english,"level") ? "Level" : english);
    return LanguageColumn() == 1 ? french : english;
}

int Clamp(int value, int lo, int hi)
{
    return value < lo ? lo : value > hi ? hi : value;
}

int VoiceCount()
{
    int count = 1;
    for (int i = 0; i < LangPack_Count(); ++i)
        if (LangPack_HasVoices(i))
            ++count;
    return count;
}

int VoiceAt(int row)
{
    if (row > 0) {
        for (int i = 0; i < LangPack_Count(); ++i)
            if (LangPack_HasVoices(i) && --row == 0)
                return i;
    }
    return -1;
}

static const char *DisplayName(int lang)
{
    if (Options_Polish()) switch (LangPack_GameLanguageOf(lang)) {
        case (u8)GAME_LANG_FRENCH: return "Fran\347ais";
        case (u8)GAME_LANG_GERMAN: return "Deutsch";
        case (u8)GAME_LANG_DUTCH: return "Nederlands";
        case GAME_LANG_SPANISH: return "Espa\361ol";
        case GAME_LANG_ITALIAN: return "Italiano";
        case GAME_LANG_BRAZILIAN: return "Portugu\352s (Brasil)";
        case GAME_LANG_ENGLISH: return "English";
    }
    return LangPack_Name(lang);
}

int FullCount(Page page);
int RowCount()
{
    if (Options_Polish()) {
        if (menu.page==ResetConfirm) return 2;
        const int rows=FullCount(menu.page);
        if (rows) return rows;
    }
    switch (menu.page) {
        case CinemaPage: case LanguagesPage: case GuidePage: case ResetConfirm: return 0; // handled by FullCount
        case Root: return 6;
        case AudioPage: return 7;
        case ComfortPage: return 5;
        case ControlsPage: return (menu.fromPause ? 2 : 1) + (int)(sizeof(help) / sizeof(*help));
        case DisplayPage: return sizeof(displayRows) / sizeof(displayRows[0]);
        case CheatsPage: return 3;
        case TextList: return LangPack_Count() + 1;
        case VoiceList: return VoiceCount() + 1;
        case RestartConfirm: return 2;
        case LevelList: return SCENE_LVL_16;
        case LevelSlot: return 4;
        case LevelConfirm: case LevelRestartConfirm: case HubExitConfirm: return 2;
        case LevelSaved: return 1;
        case HubPause: return Options_Polish() || Options_FullUI() ? 4 : 5;
        case LevelPause: return 4;
    }
    return 0;
}

Label Heading()
{
    switch (menu.page) {
        case CinemaPage: case LanguagesPage: case GuidePage: case ResetConfirm: return Options;
        case Root: return Options;
        case AudioPage: return Audio;
        case ComfortPage: return Comfort;
        case ControlsPage: return Controls;
        case DisplayPage: return Display;
        case CheatsPage: return Cheats;
        case TextList: return TextLanguage;
        case VoiceList: return Voices;
        case RestartConfirm: return menu.restartRow == 2 ? AntiAliasing : Textures;
        case LevelRestartConfirm: return Textures;
        case LevelList: case LevelSlot: case LevelConfirm: case LevelSaved: return Cheats;
        case HubPause: case LevelPause: case HubExitConfirm: return Options;
    }
    return Options;
}

void SetPage(Page page, int row)
{
    menu.page = page;
    menu.row = Clamp(row, 0, RowCount() - 1);
    menu.waitRelease = true;
    menu.saveFailed = false;
    menu.restartFailed = false;
}

int Value(int row)
{
    const VrPlayerOptions &prefs = *Options_VrPreferences();
    switch (menu.page) {
        case AudioPage:
            if (row == 2) return g_pProgress->streamVolumeA;
            if (row == 3) return g_pProgress->streamVolumeB;
            if (row == 4) return g_pProgress->sfxVolume;
            return g_pProgress->optionBits.gate;
        case ComfortPage:
            if (row == 0) return prefs.walkBob;
            if (row == 1) return prefs.walkBobMm;
            if (row == 2) return prefs.snapTurn;
            return prefs.snapDegrees;
        case DisplayPage:
#ifdef SDW_QUEST_GAMEPLAY
            if (row == 2) return Options_VrMsaa();
#endif
            return row == 0 ? prefs.resolutionPercent : prefs.hdTextures;
        case CheatsPage:
            return Options_VrSamNeutralized();
        default:
            return 0;
    }
}

void ApplyAudio(int value)
{
    switch (menu.row) {
        case 2: g_pProgress->streamVolumeA = (u8)value; break;
        case 3: g_pProgress->streamVolumeB = (u8)value; break;
        case 4: g_pProgress->sfxVolume = (u8)value; break;
        case 5: g_pProgress->optionBits.gate = value != 0; break;
    }
    Progress_ApplyVrAudio();
}

bool Commit()
{
    const int value = menu.draft;
    if (menu.page == AudioPage) {
        if (!Progress_SaveVrAudio())
            return false;
        if (menu.fromPause)
            PauseMenu_KeepVrAudio();
        return true;
    }
    if (menu.page == CheatsPage) {
        Options_VrSetSamNeutralized(value);
        return true;
    }
    VrPlayerOptions prefs = *Options_VrPreferences();
    if (menu.page == ComfortPage) {
        switch (menu.row) {
            case 0: prefs.walkBob = value; break;
            case 1: prefs.walkBobMm = value; break;
            case 2: prefs.snapTurn = value; break;
            case 3: prefs.snapDegrees = value; break;
        }
    } else if (menu.page == DisplayPage) {
#ifdef SDW_QUEST_GAMEPLAY
        if (menu.row == 2)
            return Options_VrSaveMsaa(value) != 0;
#endif
        if (menu.row == 0)
            prefs.resolutionPercent = value;
        else
            prefs.hdTextures = value;
    }
    return Options_VrSavePreferences(&prefs) != 0;
}

void Adjust(int step)
{
    if (menu.page == AudioPage && menu.row < 5)
        menu.draft = Clamp(menu.draft + 8 * step, 0, 255);
    else if (menu.page == ComfortPage && menu.row == 1)
        menu.draft = Clamp(menu.draft + step, 0, 25);
    else if (menu.page == ComfortPage && menu.row == 3)
        menu.draft = Clamp(menu.draft + 15 * step, 15, 60);
    else if (menu.page == DisplayPage && menu.row == 0)
        menu.draft = Clamp(menu.draft + 5 * step, 50, 100);
    else if (menu.page == DisplayPage && menu.row == 2)
        menu.draft = Clamp(menu.draft + 2 * step, 0, 4);
    else
        menu.draft = step > 0;
    if (menu.page == AudioPage)
        ApplyAudio(menu.draft);
}

void BackOnePage()
{
    switch (menu.page) {
        case Root:
            if (menu.hubPause) SetPage(HubPause, 1);
            else if (menu.levelPause) SetPage(LevelPause, 1);
            else VR_OptionsMenu_Close();
            break;
        case TextList: SetPage(Options_Polish()?LanguagesPage:AudioPage, 0); break;
        case VoiceList: SetPage(Options_Polish()?LanguagesPage:AudioPage, 1); break;
        case LevelList: case LevelSaved: SetPage(CheatsPage, 1); break;
        case LevelSlot: SetPage(LevelList, menu.level - 1); break;
        case LevelConfirm: SetPage(LevelSlot, menu.slot); break;
        case LevelRestartConfirm: SetPage(LevelPause, 2); break;
        case HubExitConfirm: SetPage(menu.levelPause ? LevelPause : HubPause, 3); break;
        default: SetPage(Root, menu.page - AudioPage); break;
    }
}

bool Confirm()
{
    if (menu.page == HubPause) {
        switch (menu.row) {
            case 0: PauseMenu_Exit(); break;
            case 1: SetPage(Root, 0); break;
            case 2: menu.hubSavePending = PauseMenu_CanSaveAtHub(); break;
            case 3: SetPage(HubExitConfirm, 1); break;
            case 4: VR_OptionsMenu_Close(); break; // Continue with the historical pause root.
        }
    } else if (menu.page == LevelPause) {
        switch (menu.row) {
            case 0: PauseMenu_Exit(); break;
            case 1: SetPage(Root, 0); break;
            case 2: SetPage(LevelRestartConfirm, 1); break;
            case 3: SetPage(HubExitConfirm, 1); break;
        }
    } else if (menu.page == LevelRestartConfirm) {
        if (menu.row == 0) PauseMenu_VrRestartLevel();
        else BackOnePage();
    } else if (menu.page == HubExitConfirm) {
        if (menu.row == 0) PauseMenu_VrLeaveHub();
        else BackOnePage();
    } else if (menu.page == LevelConfirm) {
        if (menu.row == 1) {
            BackOnePage();
            return false;
        }
        Progress prepared = *g_pProgress;
        if (menu.fromPause)
            prepared.controls.actuatorEnable = PauseMenu_ActuatorSetting();
        Progress_VrPrepareLevel(prepared, menu.level, menu.slot);
        if (!MCard_WritePreparedSlot(menu.slot, menu.replaceSlot, &prepared)) {
            menu.saveFailed = true;
            menu.waitRelease = true;
        } else if (!VR_ResumePrepareSelectedLevel(&prepared, menu.level)) {
            // A still-running old game must never autosave over the new slot.
            if (menu.fromPause && g_pProgress->saveSlot == menu.slot) {
                g_pProgress->runtimeBits.saveSlotValid = 0;
                g_pProgress->runtimeBits.autoSaveOn = 0;
            }
            SetPage(LevelSaved, 0);
        }
    } else if (menu.row == RowCount() - 1) {
        BackOnePage();
    } else if (menu.page == CheatsPage && menu.row == 1) {
        SetPage(LevelList, 0);
    } else if (menu.page == LevelList) {
        menu.level = menu.row + 1;
        for (int slot = 0; slot < 3; ++slot)
            menu.occupied[slot] = MCard_TitleSlotState(slot) != 0;
        SetPage(LevelSlot, 0);
    } else if (menu.page == LevelSlot) {
        menu.slot = menu.row;
        menu.replaceSlot = menu.occupied[menu.slot];
        SetPage(LevelConfirm, 1);
    } else if (menu.page == Root) {
        SetPage((Page)(AudioPage + menu.row), 0);
    } else if (menu.page == AudioPage && menu.row == 0) {
        SetPage(TextList, LangPack_ChosenText());
    } else if (menu.page == AudioPage && menu.row == 1) {
        int row = 0;
        for (int i = 1; i < VoiceCount(); ++i)
            if (VoiceAt(i) == LangPack_ChosenVoices())
                row = i;
        SetPage(VoiceList, row);
    } else if (menu.page == TextList) {
        LangPack_ChooseText(menu.row);
        BackOnePage();
    } else if (menu.page == VoiceList) {
        LangPack_ChooseVoices(VoiceAt(menu.row));
        BackOnePage();
    } else if (menu.page == ControlsPage) {
        if (menu.fromPause && menu.row == 0) {
            VR_OptionsMenu_Close();
            return true;
        }
    } else {
        menu.beforeEdit = menu.draft = Value(menu.row);
        menu.editing = true;
        menu.waitRelease = true;
        menu.saveFailed = false;
    }
    return false;
}

void Print(int y, const char *text, bool selected = false)
{
    VR_MenuLine(y, text, selected);
    Text_SetColor(Color_RgbToBgr(selected ? 0xffe080 : 0xffffff));
    Text_SetWindow(g_screenLayerBase + 8, 24, y, 464, 19, 1);
    Text_Printf(TEXTALIGN_CENTER, "%s%s", selected ? "> " : "", text);
}

const char *RowText(int row, char *line, unsigned size)
{
    if (menu.page == HubPause) {
        switch (row) {
            case 0: return CampaignText("Resume", "Reprendre");
            case 1: return Tr(Options);
            case 2: return PauseMenu_CanSaveAtHub() ? CampaignText("Save", "Sauvegarder") :
                          CampaignText("Save unavailable", "Sauvegarde indisponible");
            case 3: return CampaignText("Return to title", "Retour au titre");
            default: return CampaignText("Classic pause menu", "Menu Pause classique");
        }
    }
    if (menu.page == LevelPause) {
        switch (row) {
            case 0: return CampaignText("Resume", "Reprendre");
            case 1: return Tr(Options);
            case 2: return CampaignText("Restart level", "Recommencer le niveau");
            default: return CampaignText("Return to hub", "Retour au hub");
        }
    }
    if (row == RowCount() - 1)
        return Tr(Back);
    if (menu.page == LevelList) {
        snprintf(line, size, "%s %s", CampaignText("Level", "Niveau"), g_levelLabels[row + 1]);
        return line;
    }
    if (menu.page == LevelSlot) {
        snprintf(line, size, Local("Slot %d - %s"), row + 1, menu.occupied[row] ?
                 CampaignText("occupied", "occup\xe9") : CampaignText("empty", "vide"));
        return line;
    }
    if (menu.page == CheatsPage && row == 1)
        return CampaignText("Choose a level", "Choisir un niveau");
    if (menu.page == Root)
        return Tr(categories[row]);
    if (menu.page == TextList)
        return DisplayName(row);
    if (menu.page == VoiceList)
        return row == 0 ? Tr(FollowText) : DisplayName(VoiceAt(row));
    if (menu.page == ControlsPage) {
        if (menu.fromPause && row == 0)
            return Tr(Recenter);
        return help[row - (menu.fromPause ? 1 : 0)][LanguageColumn() == 1 ? 1 : 0];
    }
    const int value = menu.editing && row == menu.row ? menu.draft : Value(row);
    const char *state = Tr(value ? On : Off);
    if (menu.page == AudioPage) {
        if (row == 0)
            snprintf(line, size, "%s: %s", Tr(TextLanguage), LangPack_Name(LangPack_ChosenText()));
        else if (row == 1)
            snprintf(line, size, "%s: %s", Tr(Voices), LangPack_ChosenVoices() < 0 ?
                     Tr(FollowText) : LangPack_Name(LangPack_ChosenVoices()));
        else if (row < 5)
            snprintf(line, size, "%s: %d / 100", Tr(audioRows[row]), (value * 100 + 127) / 255);
        else
            snprintf(line, size, "%s: %s", Tr(Subtitles), state);
    } else if (menu.page == ComfortPage) {
        if (row == 1)
            snprintf(line, size, "%s: %d mm", Tr(Intensity), value);
        else if (row == 3)
            snprintf(line, size, "%s: %d deg", Tr(Angle), value);
        else
            snprintf(line, size, "%s: %s", Tr(comfortRows[row]), row == 2 ? Tr(value ? Snap : Smooth) : state);
    } else if (menu.page == DisplayPage) {
        if (row == 0)
            snprintf(line, size, "%s: %d / 100", Tr(displayRows[row]), value);
        else if (row == 2)
            snprintf(line, size, "%s: %s", Tr(AntiAliasing), value == 4 ? "MSAA 4x" : value == 2 ? "MSAA 2x" : Tr(Disabled));
        else
            snprintf(line, size, "%s: %s", Tr(displayRows[row]), Tr(value ? Hd : Original));
    } else {
        snprintf(line, size, "%s: %s", Tr(Sam), state);
    }
    return line;
}

#include "vr_settings.inl"
int FullCount(Page page) { return Layout(page).count; }

} // namespace

const char *VR_NavigationHint() { return Tr(MenuKeys); }
const char *VR_Words(const char *key) { return Local(key); }
const char *VR_OptionsMenu_Label() { return Tr(Options); }
bool VR_OptionsMenu_Active() { return menu.active; }

void VR_OptionsMenu_Open(bool fromPause)
{
    menu = {};
    menu.active = true;
    menu.fromPause = fromPause;
    SetPage(Root, 0);
    VR_SetHistoricalUiHint(VR_UI_OPTIONS, 0, true);
}

void VR_OptionsMenu_OpenHubPause()
{
    VR_OptionsMenu_Open(true);
    menu.hubPause = true;
    SetPage(HubPause, 0);
}

void VR_OptionsMenu_OpenLevelPause()
{
    VR_OptionsMenu_Open(true);
    menu.levelPause = true;
    SetPage(LevelPause, 0);
}

void VR_OptionsMenu_Close()
{
    if (menu.active && menu.editing && Options_Polish())
        Preview(Layout(menu.page).data[menu.row].id,menu.beforeEdit);
    else if (menu.active && menu.editing && menu.page == AudioPage)
        ApplyAudio(menu.beforeEdit);
    menu.active = false;
    menu.editing = false;
    VR_SetHistoricalUiHint(VR_UI_OPTIONS, 0, false);
}

static bool UpdateInput(bool up, bool down, bool left, bool right, bool accept, bool back, bool held)
{
    if (menu.hubSavePending) {
        if (!held) {
            menu.hubSavePending = false;
            PauseMenu_VrSaveAtHub();
        }
        return false;
    }
    if (menu.waitRelease) {
        if (!held)
            menu.waitRelease = false;
        return false;
    }
    if (Options_Polish()) {
        if (menu.page==ResetConfirm) {
            if (accept || back) {
                const Page page=menu.returnPage;
                const bool apply=!back && menu.row==0;
                const bool samplesChanged=ReadField(WorldSamples)!=4;
                const bool ok=!apply || RestoreSettings(page);
                SetPage(page,apply?0:menu.returnRow);
                menu.saveFailed=!ok;
                if (ok && apply && (page==Root || page==DisplayPage) &&
                    (samplesChanged || Options_VrActiveHd()!=ReadField(Quality) || Options_VrActiveResolution()!=ReadField(Scale)))
                    RequestRestart();
            } else if (up!=down || left!=right) menu.row=up || left ? 0 : 1;
            return false;
        }
        const Rows rows=Layout(menu.page);
        if (rows.count) return FullInput(rows,up,down,left,right,accept,back);
    }
    if (menu.editing) {
        if (back || accept) {
            const bool changedQuality = accept && !back && menu.page == DisplayPage && (menu.row == 1 || menu.row == 2) &&
                                        menu.beforeEdit != menu.draft;
            menu.saveFailed = !back && !Commit();
            if ((back || menu.saveFailed) && menu.page == AudioPage)
                ApplyAudio(menu.beforeEdit);
            menu.editing = false;
            menu.waitRelease = true;
            if (changedQuality && !menu.saveFailed && VR_ResumeCanRestartFromOptions()) {
                menu.restartRow = menu.row;
                SetPage(RestartConfirm, 1);
            }
        } else if (left != right) {
            Adjust(right ? 1 : -1);
        }
        return false;
    }
    if (menu.page == RestartConfirm) {
        if (back || accept) {
            const bool restart = !back && menu.row == 0;
            const bool requested = restart && VR_ResumePrepareOptionsRestart(
                g_pProgress, menu.fromPause, VR_TitleMenu_PreferredLoadSlot());
            if (Options_Polish()) SetPage(menu.returnPage,menu.returnRow);
            else SetPage(DisplayPage, menu.restartRow);
            menu.restartFailed = restart && !requested;
        } else if (up != down || left != right) {
            menu.row = up || left ? 0 : 1;
        }
        return false;
    }
    if (back && (menu.page == HubPause || menu.page == LevelPause))
        PauseMenu_Exit();
    else if (back)
        BackOnePage();
    else if (accept)
        return Confirm();
    else if (up != down)
        menu.row = Clamp(menu.row + (down ? 1 : -1), 0, RowCount() - 1);
    return false;
}

bool VR_OptionsMenu_Update()
{
    bool up, down, left, right;
    VR_ReadMenuNavigation(&up, &down, &left, &right);
    const u16 accept = (u16)~PAD_CROSS;
    const u16 back = (u16)~PAD_TRIANGLE;
    return UpdateInput(up, down, left, right, Pad_MenuPressed(accept), Pad_MenuPressed(back),
                       Pad_MenuHeld(accept) || Pad_MenuHeld(back));
}

void VR_OptionsMenu_Draw()
{
    const float z = g_screen.Draw2D_LayerToZ(g_screenLayerBase + 7);
    Draw2D_FlatRect(z, g_screen.ScaleX(8), g_screen.ScaleY(8), g_screen.ScaleX(504), g_screen.ScaleY(233),
                    Color_RgbToBgr(0x101827) | 0xff000000u, 0);
    if (Options_Polish()) {
        const Rows rows=Layout(menu.page);
        if (rows.count) { FullDraw(rows); return; }
        if (menu.page==ResetConfirm) {
            Print(20,Local("Settings"));
            Print(68,Local(menu.returnPage==Root?"Reset all settings?":"Reset these settings?"));
            Print(95,Local("Saved games will be kept."));
            Print(127,Tr(Yes),menu.row==0);
            Print(153,Tr(No),menu.row==1);
            Print(198,Tr(MenuKeys));
            return;
        }
    }
    Print(20, menu.page == HubPause || menu.page == LevelPause || menu.page == HubExitConfirm || menu.page==LevelRestartConfirm ?
          Local("Pause") : Options_Polish() && menu.page==RestartConfirm ? Local("Graphics") : Tr(Heading()));
    if (menu.page == LevelConfirm || menu.page == HubExitConfirm || menu.page == LevelRestartConfirm) {
        if (menu.page == LevelConfirm) {
            char subject[96];
            snprintf(subject, sizeof(subject), "%s %d - %s %s", menu.replaceSlot ?
                     CampaignText("Replace slot", "Remplacer slot") : CampaignText("Create slot", "Cr\xe9" "er slot"),
                     menu.slot + 1, CampaignText("level", "niveau"), g_levelLabels[menu.level]);
            Print(48, subject);
            Print(73, CampaignText("Tutorial and earlier story levels cleared.", "Tutoriel et niveaux pr\xe9\x63\xe9\x64\x65nts valid\xe9s."));
            Print(93, CampaignText("Earlier story clocks are counted.", "Leurs pointeuses sont compt\xe9" "es."));
            Print(113, CampaignText("B1/B2 and purchases remain unearned.", "B1/B2 et achats restent \xe0 obtenir."));
            Print(133, menu.fromPause ? Tr(RestartWarning) :
                  CampaignText("The selected level stays unfinished.", "Le niveau choisi reste \xe0 terminer."));
        } else if (menu.page == LevelRestartConfirm) {
            Print(64, CampaignText("Restart this level?", "Recommencer ce niveau ?"));
            Print(97, Tr(RestartWarning));
        } else {
            Print(64, menu.levelPause ? CampaignText("Return to hub?", "Retourner au hub ?") :
                  CampaignText("Return to title?", "Revenir au titre ?"));
            Print(97, Tr(RestartWarning));
        }
        Print(156, Tr(Yes), menu.row == 0);
        Print(179, Tr(No), menu.row == 1);
        Print(202, Tr(MenuKeys));
        if (menu.saveFailed)
            Print(221, Tr(SaveFailed));
        return;
    }
    if (menu.page == LevelSaved) {
        Print(70, CampaignText("Slot saved. Load it from the title.", "Slot enregistr\xe9. Chargez-le depuis le titre."));
        Print(105, CampaignText("Enter the chosen level from the hub.", "Entrez dans le niveau choisi depuis le hub."));
        Print(154, Tr(Back), true);
        Print(198, Tr(MenuKeys));
        return;
    }
    if (menu.page == RestartConfirm) {
        Print(58, Tr(RestartQuestion));
        if (menu.fromPause)
            Print(92, Tr(RestartWarning));
        Print(127, Tr(Yes), menu.row == 0);
        Print(153, Tr(No), menu.row == 1);
        if (Options_VrPreferences()->hdTextures && !Options_VrHdAvailable())
            Print(178, Tr(HdMissing));
        Print(198, Tr(MenuKeys));
        return;
    }
    const int count = RowCount();
    const int start = Clamp(menu.row - 3, 0, (count > kVisibleRows ? count - kVisibleRows : 0));
    char line[256];
    for (int i = start; i < (start + kVisibleRows < count ? start + kVisibleRows : count); ++i)
        Print(50 + (i - start) * 22, RowText(i, line, sizeof(line)), i == menu.row);
    if (count > kVisibleRows) {
        snprintf(line, sizeof(line), "%d / %d", menu.row + 1, count);
        Print(180, line);
    }
    const char *notice = nullptr;
    if (menu.saveFailed)
        notice = Tr(SaveFailed);
    else if (menu.restartFailed)
        notice = Tr(RestartFailed);
    else if (menu.page == DisplayPage) {
        const VrPlayerOptions &prefs = *Options_VrPreferences();
        if (prefs.hdTextures && !Options_VrHdAvailable())
            notice = Tr(HdMissing);
        else if (VR_OptionsHdFallbackPages())
            notice = Tr(HdPartial);
        Print(180, Tr(NextLaunch));
    } else if (menu.page == TextList || (menu.page == AudioPage && menu.row == 0))
        notice = Tr(NextScene);
    else if (menu.page == VoiceList && LangPack_ChosenVoices() < 0 && !LangPack_OwnVoices(LangPack_ChosenText()))
        notice = Tr(NoVoices);
    else if (menu.page == VoiceList || (menu.page == AudioPage && menu.row >= 1 && menu.row < 6) ||
             menu.page == ComfortPage || menu.page == CheatsPage)
        notice = Tr(Now);
    else if (menu.page == ControlsPage && LanguageColumn() != 1 && LangPack_GameLanguage() != GAME_LANG_ENGLISH)
        notice = Tr(EnglishHelp);
    else if (menu.page == Root && LangPack_GameLanguage() < 0)
        notice = Tr(EnglishMenu);
    if (notice)
        Print(219, notice);
    Print(198, Tr(menu.editing ? EditKeys : MenuKeys));
}

void VR_OptionsMenu_RenderPanel()
{
    if (!VR_OptionsMenu_Active() || VR_GetHistoricalUiType() != VR_UI_OPTIONS)
        return;
    if (!g_pCurFont)
        return;
    Font *previousFont = g_pCurFont;
    VR_SetHistoricalPanelCapture(VR_UI_OPTIONS);
    Text_SetFont(FONT_GAME_SMALL);
    const char *polish = getenv("SDW_VR_MENU_POLISH");
    VR_MenuBegin(Options_FullUI() || Options_Polish() ||
                 (!menu.fromPause && VR_TitleMenu_UsesWheelPresentation() && polish && *polish == '1')
                 ? 100 + (int)menu.page : -1);
    VR_OptionsMenu_Draw();
    g_pPolyBin->Flush();
    g_pCurFont = previousFont;
    VR_SetHistoricalPanelCapture(VR_UI_NONE);
}

static int TestSamCapture()
{
    extern u32 g_gameFlags;
    extern s32 g_dtMs;
    extern Wolf *g_pWolf;
    ScnObject *actor = nullptr;
    if (!g_pWolf || !Scenaric_FindByClass(CLASSID_SAM, &actor, 1))
        return 0;
    auto *sam = static_cast<class Sam *>(actor);
    const char *setting = getenv("SDW_VR_SAM_CAPTURE_TV");
    const bool enabled = setting && !strcmp(setting, "1");
    u8 before[0x2c], after[0x2c];
    g_pProgress->CopyRecord(before);
    const auto start = [&](s16 height, int state) {
        Vec3s nearSam = sam->pos;
        nearSam.x += 20;
        nearSam.y += height;
        g_pWolf->SetPosition(&nearSam);
        Rand_Reset(); // The first sample selects the grab when height permits it.
        return sam->TryCatchWolf() && g_pWolf->state == state &&
               (g_pWolf->flags & WOLF_FB_DEAD) && VR_IsSamCaptureTvActive() == enabled;
    };
    const auto respawn = [&] {
        if (!(g_gameFlags & GF_FADE_RESTART) || VR_IsSamCaptureTvActive() != enabled || g_fadeTimer <= 0)
            return false;
        g_dt = g_fadeTimer;
        Fade_Update();
        return g_pWolf->state == WOLF_ST_IDLE && !(g_pWolf->flags & WOLF_FB_DEAD) &&
               !VR_IsSamCaptureTvActive() && (g_gameFlags & GF_FADE_IN) &&
               g_pWolf->pos.x == g_pWolf->savedRespawnPos.x && g_pWolf->pos.z == g_pWolf->savedRespawnPos.z;
    };
    sam->HandleMessage(g_pWolf, MSG_SAM_IS_RED, nullptr);
    if (VR_IsSamCaptureTvActive())
        return 0;
    if (!start(0, WOLF_ST_CAUGHT_BY_SAM) || (g_gameFlags & GF_FADE_RESTART) || VR_IsCinematicRenderActive())
        return 0;
    g_dt = 0;
    g_pPolyBin->Render_BeginFrame();
    Game_Frame_2();
    g_pPolyBin->Render_EndFrame(1);
    g_pPolyBin->Render_Present();
    if (g_camMode != CAM_DIRECTED)
        return 0;
    g_dt = TIME_REFERENCE_STEP;
    g_animDt = (g_dt * 1000) >> 2;
    g_dtMs = 33;
    for (int step = 0; step < 180 && !(g_gameFlags & GF_FADE_RESTART); ++step)
        sam->Update(); // Finish the actual grab animation and deliver CAUGHT_END.
    if (g_pWolf->state != WOLF_ST_DIE_SAM_PUNCH || !respawn())
        return 0;
    Platform_Log("SheepDogVR Sam test: grab, historical camera, animation end and respawn passed");
    if (!start(60, WOLF_ST_DIE_SAM_PUNCH_WINDUP) || !respawn())
        return 0;
    Platform_Log("SheepDogVR Sam test: direct punch and respawn passed");
    if (!start(0, WOLF_ST_CAUGHT_BY_SAM))
        return 0;
    sam->HandleMessage(g_pWolf, MSG_KILL, (void *)KILL_CRUSH);
    if (VR_IsSamCaptureTvActive() || g_pWolf->state != WOLF_ST_IDLE || (g_pWolf->flags & WOLF_FB_DEAD))
        return 0;
    Platform_Log("SheepDogVR Sam test: release before death passed");
    if (!start(60, WOLF_ST_DIE_SAM_PUNCH_WINDUP))
        return 0;
    sam->HandleMessage(g_pWolf, MSG_KILL, (void *)KILL_CRUSH);
    if (!respawn())
        return 0;
    Platform_Log("SheepDogVR Sam test: release during restart retained the respawn path");
    Options_VrSetSamNeutralized(1);
    sam->ScnObject::flags &= ~SCN_OF_NO_BOX_COLLIDE;
    sam->Update();
    if (!(sam->ScnObject::flags & SCN_OF_NO_BOX_COLLIDE) || VR_IsSamCaptureTvActive() || g_pWolf->state != WOLF_ST_IDLE)
        return 0;
    Options_VrSetSamNeutralized(0);
    g_pProgress->CopyRecord(after);
    if (memcmp(before, after, sizeof(before)) || !start(0, WOLF_ST_CAUGHT_BY_SAM) ||
        !g_pProgress->GotoScene(SCENE_HUB) || VR_IsSamCaptureTvActive())
        return 0;
    Platform_Log("SheepDogVR Sam test: neutralized Sam, unchanged progress and scene exit passed");
    return 1;
}

static int TestPerfumeSmoke()
{
    extern Camera g_camera;
    const auto fail = [](const char *step) {
        Platform_Log("SheepDogVR perfume test failed: %s", step);
        return 0;
    };
    ScnObject *perfumeObject = nullptr, *fan = nullptr;
    if (g_pProgress->currentLevel != SCENE_LVL_02 ||
        !Scenaric_FindByClass(CLASSID_PERFUME, &perfumeObject, 1) || !Scenaric_FindByClass(CLASSID_FAN, &fan, 1))
        return fail("level resources");
    auto *perfume = static_cast<Perfume *>(perfumeObject);
    const char *setting = getenv("SDW_VR_LEVEL2_PERFUME_SMOKE_FIX");
    const bool enabled = setting && !strcmp(setting, "1");
    DropMsgArg drop = {};
    drop.pos = perfume->pos;
    drop.pos.y -= 2000; // Keep the off-headset readback clear of scenery.
    drop.placed = 1;
    perfume->AddToWorld(&drop.pos);
    if (!perfume->HandleMessage(fan, MSG_DROP, &drop) || perfume->state != PERFUME_ST_EMITTING)
        return fail("placed drop");

    g_dt = TIME_REFERENCE_STEP;
    const auto &emitter = perfume->scentFx.base;
    for (unsigned step = 0; step < 60 && !emitter.particles[0].alive; ++step)
        perfume->Update();
    if (!emitter.particles[0].alive || emitter.sheetIndex != 3 || !(VR_GetTexturePageStateFlags(9) & RSF_BLEND_ALPHA))
        return fail("particle spawn or historical alpha page");
    // At spawn the first particle is below the fan's drift band. Let it rise into it.
    for (int step = 0; step < 30; ++step)
        perfume->Update();
    const Vec3f initial = emitter.slotPool[0];
    const s32 initialSize = emitter.particles[0].size;
    for (int step = 0; step < 4; ++step) {
        perfume->HandleMessage(fan, MSG_FAN_BLOW, nullptr); // Heading 0: negative Z.
        perfume->Update();
    }
    const Vec3f north = emitter.slotPool[0];
    if (north.x != initial.x || north.z >= initial.z || perfume->blowTime != 4 * g_dt)
        return fail("first fan heading");
    for (int step = 0; step < 4; ++step) {
        perfume->HandleMessage(fan, MSG_FAN_BLOW, (void *)0x400); // Quarter-turn: negative X.
        perfume->Update();
    }
    const Vec3f turned = emitter.slotPool[0];
    if (turned.x >= north.x || turned.z != north.z || turned.y >= initial.y ||
        emitter.particles[0].size <= initialSize || perfume->blowTime != 8 * g_dt)
        return fail("quarter turn, rise or growth");
    perfume->Update();
    if (emitter.slotPool[0].x != turned.x || emitter.slotPool[0].z != turned.z || perfume->blowTime != 7 * g_dt)
        return fail("fan switched off");

    unsigned live = 0;
    for (unsigned i = 0; i < emitter.count; ++i)
        live += emitter.particles[i].alive != 0;
    g_pPolyBin->Render_BeginFrame();
    VR_BeginDynamicCollection();
    perfume->Render(&g_camera);
    g_pPolyBin->Render_EndFrame(1);
    if (VR_GetPerfumeBillboardCount() != (enabled ? live : 0))
        return fail("billboard collection");
    // Both eyes sample the same world-space particle snapshot through the native sorted alpha pass.
    const Vec3f &particle = emitter.slotPool[0];
    const float center[] = {particle.x, particle.y, particle.z};
    if (enabled && !VR_TestPerfumeGpu(center))
        return fail("native GPU draw");
    perfume->Reset();
    VR_BeginDynamicCollection();
    perfume->Render(&g_camera);
    Platform_Log("SheepDogVR perfume test: placed emitter, fan headings, drift, rise and reset passed");
    return VR_GetPerfumeBillboardCount() == 0;
}

static int TestMapMenu()
{
    extern Map g_map;
    extern u32 g_gameFlags;
    extern Wolf *g_pWolf;
    extern s32 g_dtRawMs;
    const auto fail = [](const char *why) {
        Platform_Log("Map test failed %s state=%d mode=%d action=%d item=%d rows=%d", why,
                     g_map.state, g_map.mode, g_map.actionIndex, g_map.selectedClassId, g_map.itemCount);
        return 0;
    };
    if (!g_pWolf || !g_map.visibleCount || VR_IsMapMenuActive())
        return fail("initial state");
    const bool rodTest = g_pProgress->currentLevel == SCENE_LVL_13;
    if (rodTest) {
        ScnObject *rod = nullptr, *magnet = nullptr;
        if (!Scenaric_FindByClass(CLASSID_FISHINGROD, &rod, 1) ||
            !Scenaric_FindByClass(CLASSID_MAGNET, &magnet, 1))
            return fail("objects");
        g_map.AcquireItem(rod);
        g_map.AcquireItem(magnet);
    }
    g_gameFlags &= ~(GF_FADE_IN | GF_FADE_EXIT | GF_FADE_RESTART);
    g_pWolf->SetState(WOLF_ST_IDLE);
    g_dtRawMs = 40;
    g_pad.menuCur = PAD_ALL_RELEASED;
    auto frame = [](u16 button, unsigned *hashes = nullptr) {
        g_pad.menuPrev = g_pad.menuCur;
        g_pad.menuCur = g_pad.menuRepeat.output = (u16)~button;
        g_pPolyBin->Render_BeginFrame();
        if (Map_IsOpen())
            Map_Update();
        else
            SelectMenu_UpdateWipe();
        g_pPolyBin->Render_EndFrame(hashes ? 1 : 0);
        return !hashes || VR_TestMapGpu(hashes);
    };
    auto press = [&](u16 button) {
        frame(button);
        for (int i = 0; i < 5; ++i)
            frame(0);
    };
    SelectMenu_SetState(SEL_OPEN_WIPE);
    for (int i = 0; i < 100 && g_map.state != SEL_INTERACTIVE; ++i)
        frame(0);
    if (g_map.state != SEL_INTERACTIVE || (g_gameFlags & (GF_UPDATE_OBJECTS | GF_RENDER_WORLD)))
        return fail("open");
    const char *enabled = getenv("SDW_VR_MAP_MENU_FIX");
    if (!enabled || *enabled != '1')
        return !VR_IsMapMenuActive();
    unsigned list[2], help[2];
    if (!frame(0, list))
        return fail("list GPU");
    press(PAD_CROSS);
    press(PAD_CROSS);
    if (g_map.mode != MAP_MODE_HELP_SCROLL || !frame(0, help) || list[0] == help[0] || list[1] == help[1])
        return fail("help GPU");
    press(PAD_DOWN);
    press(PAD_TRIANGLE);
    if (rodTest) {
        press(PAD_RIGHT);
        press(PAD_RIGHT);
        if (g_map.actionIndex != MAP_ACT_COMBINE)
            return fail("combine action");
        press(PAD_CROSS);
        press(PAD_DOWN);
        if (!g_map.swapPending || !frame(0, help))
            return fail("partner");
        press(PAD_CROSS);
        if (!Inventory_CountClass(CLASSID_MAGNETROD) || Inventory_CountClass(CLASSID_MAGNET) ||
            Inventory_CountClass(CLASSID_FISHINGROD))
            return fail("recipe");
        press(PAD_LEFT);
        if (g_map.actionIndex != MAP_ACT_USE)
            return fail("use");
        press(PAD_CROSS);
        if (!g_pWolf->heldObject || g_pWolf->heldObject->classId != CLASSID_MAGNETROD)
            return fail("equip");
        const int rod = g_pWolf->heldObject->classId;
        const char *fix = getenv("SDW_VR_MAGNET_ROD_HORIZONTAL_FIX");
        const int sign = fix && !strcmp(fix, "1") ? -1 : 1;
        const int inputs[] = {-256, -90, 0, 90, 256};
        for (int x : inputs) {
            for (int state = WOLF_ST_FISHING_IDLE; state <= WOLF_ST_FISHING_STEP_B; ++state) {
                if (VR_MagnetRodAxisX(x, state, rod, 1) != sign * x ||
                    VR_MagnetRodAxisX(x, state, CLASSID_FISHINGROD, 1) != x ||
                    VR_MagnetRodAxisX(x, state, rod, 0) != x)
                    return fail("magnet steering");
            }
            if (VR_MagnetRodAxisX(x, WOLF_ST_IDLE, rod, 1) != x ||
                VR_MagnetRodAxisX(x, WOLF_ST_FISHING_REEL, rod, 1) != x)
                return fail("outside magnet steering");
        }
        Platform_Log("Magnet rod horizontal sign=%d", sign);
    } else {
        press(PAD_TRIANGLE);
        press(PAD_TRIANGLE);
    }
    for (int i = 0; i < 100 && g_map.state != SEL_CLOSED; ++i)
        frame(0);
    const unsigned restored = GF_UPDATE_OBJECTS | GF_RENDER_WORLD;
    if (g_map.state != SEL_CLOSED || VR_IsMapMenuActive() || (g_gameFlags & restored) != restored)
        return fail("close");
    Platform_Log("Map test scene=%d equipped=%d HD=%d", g_pProgress->currentLevel,
                 g_pWolf->heldObject ? g_pWolf->heldObject->classId : -1, Options_VrActiveHd());
    return 1;
}

int VR_OptionsMenu_SelfTest(const char *mode)
{
    if (!strcmp(mode, "map-menu"))
        return TestMapMenu();
    if (!strcmp(mode, "cannon-sight")) {
        extern Camera g_camera;
        ScnObject *object = nullptr;
        VRCannonSight sight = {};
        if (g_pProgress->currentLevel != SCENE_LVL_13 || VR_GetCannonSight(&sight) ||
            !Scenaric_FindByClass(CLASSID_CANONSIMPLE, &object, 1))
            return 0;
        auto *gun = static_cast<CanonSimple *>(object);
        gun->SetState(CS_ST_AIM);
        gun->csFlags |= CSF_AIM_CAM_STARTED;
        auto *dir = g_camera.viewMatS.rot + 6;
        dir[0] = 0;
        dir[1] = 0;
        dir[2] = -4096;
        const char *enabled = getenv("SDW_VR_CANNON_RETICLE_FIX");
        if (!enabled || *enabled != '1')
            return !VR_GetCannonSight(&sight);
        if (!VR_GetCannonSight(&sight) || sight.position[2] >= gun->muzzlePos.z ||
            sight.position[1] <= gun->muzzlePos.y || !VR_TestCannonSightGpu())
            return 0;
        ScnObject *target = nullptr;
        if (!Scenaric_FindByClass(CLASSID_CROCODILELEVEL11, &target, 1))
            return 0;
        auto *shot = static_cast<CannonBall *>(gun->ball);
        Platform_Log("Cannon launch=%d,%d,%d target=%d,%d,%d gravity=%d lifetime=%d",
                     shot->pos.x, shot->pos.y, shot->pos.z, target->pos.x, target->pos.y, target->pos.z,
                     shot->gravityWeight, shot->lifetimeMs);
        const char *feedback = getenv("SDW_VR_CANNON_TARGET_FEEDBACK");
        bool found = false;
        for (int pitch = 0; pitch < gun->vertLimit && !found; pitch += 4) {
            double radians = pitch * 6.283185307 / 4096;
            dir[1] = (s16)(-4096 * sin(radians));
            dir[2] = (s16)(-4096 * cos(radians));
            if (!VR_GetCannonSight(&sight))
                return 0;
            found = sight.color == 0xff00ff00u;
        }
        if (found != (feedback && *feedback == '1'))
            return 0;
        if (found) {
            if (!VR_TestCannonSightGpu())
                return 0;
            Vec3s direction = {dir[0], dir[1], dir[2]};
            // In the isolated test scene, interpose a real solid actor on the same arc.
            extern Wolf *g_pWolf;
            Vec3s savedPos = g_pWolf->pos;
            Vec3s obstacle = {shot->pos.x, (s16)(shot->pos.y + dir[1] / 16 + 96),
                              (s16)(shot->pos.z + dir[2] / 16)};
            g_pWolf->SetPosition(&obstacle);
            const bool blocked = VR_GetCannonSight(&sight) && sight.color == 0xffffffffu;
            g_pWolf->SetPosition(&savedPos);
            Platform_Log("Cannon obstacle blocked=%d", (int)blocked);
            if (!blocked || !VR_GetCannonSight(&sight) || sight.color != 0xff00ff00u)
                return 0;
            dir[0] = 2896;
            dir[1] = 0;
            dir[2] = -2896;
            if (!VR_GetCannonSight(&sight) || sight.color != 0xffffffffu)
                return 0;
            extern s32 g_dtMs, g_dtDither;
            shot->HandleMessage(gun, MSG_CB_LAUNCH, &direction);
            for (int n = 1; n <= 360 && shot->state == CB_ST_FLY; ++n) {
                g_dt = n * 4096 / 72 - (n - 1) * 4096 / 72;
                g_dtMs = n * 1000 / 72 - (n - 1) * 1000 / 72;
                g_dtDither = (n * 2531) & 4095;
                shot->Update();
            }
            Platform_Log("Cannon live shot hit=%d", shot->hitClassId);
            if (static_cast<CrocodileLevel11 *>(target)->state != CROC11_ST_DEAD)
                return 0;
        }
        gun->SetState(CS_ST_IDLE);
        return !VR_GetCannonSight(&sight);
    }
    if (!strcmp(mode, "lvl14-opacity")) {
        extern Wolf *g_pWolf;
        ScnObject *object = nullptr;
        if (!g_pWolf || g_pProgress->currentLevel != SCENE_LVL_14 ||
            !Scenaric_FindByClass(CLASSID_INFLATABLESHEEP, &object, 1))
            return 0;
        auto *balloon = static_cast<InflatableSheep *>(object);
        auto check = [](ScnMobile *actor, const char *label, unsigned alpha, bool applied) {
            extern Camera g_camera;
            g_pPolyBin->Render_BeginFrame();
            VR_BeginDynamicCollection();
            Instance_DrawAnimParts(actor->Inst(), &actor->anim, &g_camera, nullptr);
            unsigned count = 0;
            VR_CopyDynamicWorldTriangles(nullptr, 0, &count);
            auto *faces = (VRWorldTriangle *)malloc(count * sizeof(VRWorldTriangle));
            if (!count || !faces || !VR_CopyDynamicWorldTriangles(faces, count, &count)) {
                free(faces);
                return false;
            }
            unsigned matched = 0;
            for (unsigned i = 0; i < count; ++i)
                if (faces[i].flags & VR_TRIANGLE_WORLD_SORTED_ALPHA)
                    for (auto color : faces[i].colors)
                        if ((color >> 24) == alpha)
                            ++matched;
            free(faces);
            Platform_Log("Lvl14 %s faces=%u alpha=%u matched=%u", label, count, alpha, matched);
            return matched == (applied ? count * 3 : 0);
        };
        auto enabled = [](const char *name) { return getenv(name) && !strcmp(getenv(name), "1"); };
        const bool ghost = enabled("SDW_VR_GHOST_COSTUME_OPACITY_FIX");
        const char *setting = getenv("SDW_VR_CARRIED_SHEEP_OPACITY");
        if (!setting || !*setting)
            return 0;
        const unsigned sheepAlpha = (unsigned)(atof(setting) * 255 + 0.5);
        const bool carried = enabled("SDW_VR_BALLOON_SHEEP_OPACITY_FIX");
        g_pWolf->SetState(WOLF_ST_GHOSTCOSTUME_IDLE);
        bool ok = check(g_pWolf, "ghost", 191, ghost);
        g_pWolf->SetState(WOLF_ST_IDLE);
        ok &= check(g_pWolf, "normal", 191, false);
        g_pWolf->heldObject = balloon;
        balloon->SetState(INFSHEEP_ST_CARRIED_FLAT, 0);
        ok &= check(balloon, "flat", sheepAlpha, false);
        balloon->SetInflated();
        balloon->SetState(INFSHEEP_ST_CARRIED_INFLATED, 0);
        ok &= check(balloon, "carried", sheepAlpha, carried);
        g_pWolf->heldObject = nullptr;
        balloon->SetState(INFSHEEP_ST_STANDING, 0);
        return check(balloon, "standing", sheepAlpha, false) && ok;
    }
    if (!strcmp(mode, "battery-hud")) {
        extern Wolf *g_pWolf;
        if (g_pProgress->currentLevel != SCENE_LVL_14 || !g_pWolf)
            return 0;
        ScnObject *objects[64];
        const auto count = Scenaric_FindByClass(CLASSID_BATTERY, objects, 64);
        Battery *master = nullptr;
        for (int i = 0; i < count; ++i) {
            auto *battery = static_cast<Battery *>(objects[i]);
            if (battery->isMaster) {
                master = battery;
                break;
            }
        }
        if (!master)
            return 0;
        Battery *group[5] = {};
        int groupSize = 0;
        for (int i = 0; i < count && groupSize < 5; ++i) {
            auto *battery = static_cast<Battery *>(objects[i]);
            if (battery->master == master)
                group[groupSize++] = battery;
        }
        if (groupSize != 5)
            return 0;
        const auto update = [&]() {
            g_pPolyBin->Render_BeginFrame();
            master->Update();
            g_pPolyBin->Render_EndFrame(1);
        };
        const auto &box = *master->triggerBox;
        g_pWolf->pos.x = box.min[0];
        g_pWolf->pos.z = box.min[2];
        master->wolfInBox = 0;
        for (int frame = 0; frame < 9; ++frame)
            update();
        if (master->hudOffsetY != 0)
            return 0;
        if (!Battery_VrHudEnabled())
            return VR_GetHistoricalUiType() != VR_UI_BATTERY_HUD;
        unsigned previous[2] = {};
        for (int collected = 0; collected <= 5; ++collected) {
            if (collected) {
                group[collected - 1]->SetState(BATTERY_ST_COLLECTED);
                update();
            }
            if (master->collectedCount != collected || VR_GetHistoricalUiType() != VR_UI_BATTERY_HUD ||
                VR_GetHistoricalUiState() != collected)
                return 0;
            unsigned hashes[2];
            if (!VR_TestBatteryHudGpu(hashes) || hashes[0] == previous[0] || hashes[1] == previous[1])
                return 0;
            previous[0] = hashes[0];
            previous[1] = hashes[1];
        }
        g_pWolf->pos.x = box.max[0] + 1;
        update();
        if (master->hudState != BATTERY_ST_HUD_HIDE || VR_GetHistoricalUiType() != VR_UI_BATTERY_HUD)
            return 0;
        for (int frame = 0; frame < 8; ++frame)
            update();
        return master->charged && master->collectedCount == 5 && VR_GetHistoricalUiType() != VR_UI_BATTERY_HUD;
    }
    if (!strcmp(mode, "elastic-band")) {
        extern Camera g_camera;
        ScnObject *object = nullptr;
        if (!Scenaric_FindByClass(CLASSID_ELASTIC, &object, 1))
            return 0;
        auto *band = static_cast<elastic *>(object);
        const char *setting = getenv(g_pProgress->currentLevel == SCENE_LVL_03 ?
                                    "SDW_VR_ELASTIC_BAND_FIX" : "SDW_VR_LVL08_ELASTIC_FIX");
        const bool enabled = setting && !strcmp(setting, "1");
        band->inst_model = (Model *)band->bandMeshKey;
        band->anchorA = {100, 160, 300};
        band->anchorB = {300, 180, 400};
        band->flags |= ELASTIC_F_BAND_VISIBLE;
        const Vec3s handle = {200, 190, 450};
        for (int twoAnchors = 0; twoAnchors <= 1; ++twoAnchors) {
            band->state = twoAnchors ? ELASTIC_ST_STRUNG : ELASTIC_ST_TIED_ONE;
            band->UpdateBandMesh(&handle, twoAnchors);
            g_pPolyBin->Render_BeginFrame();
            VR_BeginDynamicCollection();
            band->Render(&g_camera);
            g_pPolyBin->Render_EndFrame(1);
            unsigned count = 0;
            VRWorldTriangle triangles[8] = {};
            if (!VR_CopyDynamicWorldTriangles(triangles, 8, &count) || count != (enabled ? 8u : 0u))
                return 0;
            bool foundAnchor = false, foundEnd = false;
            for (unsigned i = 0; i < count; ++i) {
                const auto &face = triangles[i];
                if (!(face.flags & VR_TRIANGLE_ELASTIC_BAND) || face.sourceId != (unsigned)band->state)
                    return 0;
                for (u32 color : face.colors)
                    if ((color >> 24) != 0xff)
                        return 0;
                for (unsigned corner = 0; corner < 3; ++corner) {
                    const float x = face.positions[corner * 3];
                    foundAnchor |= x == band->anchorA.x;
                    foundEnd |= x == (twoAnchors ? band->anchorB.x : handle.x);
                }
            }
            if (enabled && (!foundAnchor || !foundEnd))
                return 0;
            Platform_Log("SheepDogVR elastic test: scene=%d anchors=%d triangles=%u",
                         (int)g_pProgress->currentLevel, twoAnchors + 1, count);
        }
        return 1;
    }
    if (!strcmp(mode, "hub-level-info")) {
        extern Wolf *g_pWolf;
        if (g_pProgress->currentLevel != SCENE_HUB || !g_pWolf)
            return 0;
        ScnObject *doors[32];
        DoorLevel *door = nullptr;
        const auto count = Scenaric_FindByClass(CLASSID_DOORLEVEL, doors, 32);
        for (int i = 0; i < count; ++i) {
            auto *candidate = static_cast<DoorLevel *>(doors[i]);
            if (candidate->levelNumber == SCENE_LVL_01) {
                door = candidate;
                break;
            }
        }
        if (!door)
            return 0;
        g_pPolyBin->Render_BeginFrame();
        const auto action = door->HandleMessage(g_pWolf, MSG_QUERY_ACTION, nullptr);
        if (action != CTX_LEVELDOOR)
            return 0;
        g_pWolf->ctxAction.action = (s32)action;
        g_pWolf->ctxAction.target = door;
        const bool queued = DoorLevel_QueueVrInfo(g_pWolf, true);
        g_pPolyBin->Render_EndFrame(1);
        if (!DoorLevel_VrInfoEnabled())
            return !queued && VR_GetHistoricalUiType() != VR_UI_HUB_LEVEL_INFO;
        if (!queued || VR_GetHistoricalUiType() != VR_UI_HUB_LEVEL_INFO || !VR_TestHubLevelInfoGpu())
            return 0;
        g_pPolyBin->Render_BeginFrame();
        g_pPolyBin->Render_EndFrame(1);
        return VR_GetHistoricalUiType() != VR_UI_HUB_LEVEL_INFO;
    }
    if (!strcmp(mode, "perfume-smoke"))
        return TestPerfumeSmoke();
    if (!strcmp(mode, "sam-capture"))
        return TestSamCapture();
    if (!strcmp(mode, "intro-victory")) {
        const char *automatic = getenv("SDW_VR_RESTART_AUTOMATIC");
        if (automatic && automatic[0] == '1') {
            if (g_pProgress->currentLevel != SCENE_HUB || g_pProgress->saveSlot != 1 ||
                !g_pProgress->runtimeBits.saveSlotValid || !g_pProgress->runtimeBits.autoSaveOn ||
                !g_pProgress->IsLevelDone(0) || g_pProgress->sheepToCatch != 16)
                return 0;
            VR_ResumeConfirmSceneIfReady(SCENE_HUB, 1);
            return MCard_TitleLoadSlot(1) && g_pProgress->IsLevelDone(0) &&
                   !g_pProgress->IsLevelDone(1) && g_pProgress->sheepToCatch == 16;
        }
        if (!VR_TitleMenu_RestoreIntro() || MCard_TitleSlotState(1) ||
            !VR_TitleMenu_TestNewGame("create", 1) || g_pProgress->currentLevel != SCENE_LVL_00 ||
            VR_ResumeShouldRestartAfterVictory(SCENE_LVL_00, SCENE_WHEEL))
            return 0;
        g_pProgress->Level_FinishScene(1);
        const char *direct = getenv("SDW_VR_INTRO_DIRECT_HUB");
        return (!direct || direct[0] == '1') ? VR_ResumeExitRequested() :
               !VR_ResumeExitRequested() && g_pProgress->currentLevel == SCENE_HUB;
    }
    if (!strncmp(mode, "new-game-", 9) && mode[9] >= '1' && mode[9] <= '3' && mode[10] == '-')
        return VR_TitleMenu_TestNewGame(mode + 11, mode[9] - '1');
    const auto release = [] { UpdateInput(false, false, false, false, false, false, false); };
    const auto press = [](bool back = false) { UpdateInput(false, false, false, false, !back, back, true); };
    const auto move = [](bool down) { UpdateInput(!down, down, false, false, false, false, false); };
    const auto adjust = [](bool right) { UpdateInput(false, false, !right, right, false, false, false); };
    if (!strcmp(mode, "level-select-seed")) {
        for (int slot = 0; slot < 3; ++slot) {
            Progress seed = *g_pProgress;
            Progress_VrPrepareLevel(seed, 1 + slot, slot);
            seed.bonusFlags = 1u << slot; // Distinct records expose unintended slot writes.
            if (!MCard_WritePreparedSlot(slot, false, &seed))
                return 0;
        }
        Options_SaveCheckUpdates(0);
        return 1;
    }
    if (!strcmp(mode, "level-select-cancel") || !strcmp(mode, "level-select")) {
        const char *restarted = getenv("SDW_VR_RESTART_AUTOMATIC");
        const int scene = g_pProgress->currentLevel;
        if (restarted && restarted[0] == '1') {
            if (g_pProgress->saveSlot != 1 || !g_pProgress->runtimeBits.saveSlotValid ||
                !Options_VrSamNeutralized() || g_pProgress->bonusFlags || g_pProgress->bonusCount != 4 ||
                g_pProgress->bonusPoints != 4 || g_pProgress->IsLevelDone(5) || g_pProgress->IsTimeKeeperDone(5) ||
                g_pProgress->IsTimeKeeperDone(0) || g_pProgress->IsTimeKeeperDone(6))
                return 0;
            for (s8 level = 1; level <= 4; ++level)
                if (!g_pProgress->IsLevelDone(level) || !g_pProgress->IsTimeKeeperDone(level))
                    return 0;
            if (!g_pProgress->IsLevelDone(0) || (scene != 6 && scene != SCENE_HUB))
                return 0;
            VR_ResumeConfirmSceneIfReady(scene, 1);
            if (scene == 6) {
                if (g_pProgress->IsLevelDone(6) || g_pProgress->sheepToCatch != 12 || g_pProgress->slotIcon != 4)
                    return 0;
                Platform_Log("SheepDogVR VR level test: selected level 5 loaded");
                g_pProgress->Level_FinishScene(1);
                return VR_ResumeExitRequested();
            }
            if (!MCard_TitleLoadSlot(1) || !g_pProgress->IsLevelDone(6) || g_pProgress->IsLevelDone(7) ||
                g_pProgress->sheepToCatch != 11 || g_pProgress->slotIcon != 6)
                return 0;
            Platform_Log("SheepDogVR VR level test: hub after victory and slot persisted");
            return 1;
        }
        VR_OptionsMenu_Open(false);
        SetPage(CheatsPage, 1);
        release(); press(); // Choose level.
        release();
        for (int row = 0; row < 5; ++row) move(true);
        press(); // Lvl-06.
        release(); move(true); press(); // Slot 2.
        press(); // Held A must leave the default "No" and the save untouched.
        if (menu.page != LevelConfirm || menu.row != 1 || menu.level != 6 || !menu.replaceSlot)
            return 0;
        release(); press(); // Confirm "No".
        if (menu.page != LevelSlot || menu.row != 1)
            return 0;
        release(); press(); release();
        if (!strcmp(mode, "level-select-cancel")) {
            press(true); // B also leaves the slot unchanged.
            return menu.page == LevelSlot && !VR_ResumeExitRequested();
        }
        move(false); // Select "Yes".
        Options_VrSetSamNeutralized(1);
        press();
        return VR_ResumeExitRequested();
    }
    if (!strcmp(mode, "level-pause")) {
        extern u32 g_gameFlags;
        extern u32 g_levelExitFlags;
        if (Game_IsPaused())
            return 0;
        const s8 originalLevel = g_pProgress->currentLevel;
        const u32 exitFlags = g_levelExitFlags;
        /* Exercise the level gate even when the automated startup is in the
         * hub. This follows the real Touch Plus path in Game_Frame_2. */
        g_pProgress->currentLevel = SCENE_LVL_01;
        g_gameFlags |= GF_PAUSE_TOGGLE;
        PausedMenu_Open();
        release();
        if (!Game_IsPaused() || !VR_OptionsMenu_Active() || menu.page != LevelPause) {
            if (Game_IsPaused()) PauseMenu_Exit();
            g_pProgress->currentLevel = originalLevel;
            return 0;
        }
        move(true); press(); // Open Options from the shared pause panel.
        release(); press(true); // Return to the level pause page.
        release(); move(true); press(); // Open restart confirmation.
        release(); press(true); // Cancel restart.
        release(); move(true); press(); // Open return-to-hub confirmation.
        release(); press(true); // Cancel the exit.
        release(); press(true); // Back from the level page resumes through the shared panel.
        const bool ok = !Game_IsPaused() && !VR_OptionsMenu_Active() && g_levelExitFlags == exitFlags;
        g_pProgress->currentLevel = originalLevel;
        return ok;
    }
    if (!strcmp(mode, "hub-pause") || !strcmp(mode, "hub-pause-exit")) {
        extern u32 g_gameFlags;
        const auto open = []() { g_gameFlags |= GF_PAUSE_TOGGLE; PauseMenu_Open(); VR_OptionsMenu_OpenHubPause(); };
        open();
        press(); // The button used to open the pause is held.
        if (!Game_IsPaused() || menu.page != HubPause || !PauseMenu_CanSaveAtHub())
            return 0;
        release(); move(true); press(); // Options.
        release(); press(true);
        if (menu.page != HubPause)
            return 0;
        release(); move(true); move(true); press(); // Exit to title.
        release(); press(); // Default "No".
        if (menu.page != HubPause || !Game_IsPaused())
            return 0;
        if (!strcmp(mode, "hub-pause-exit")) {
            release(); press(); release(); move(false); press();
            if (Game_IsPaused() || !(g_levelExitFlags & LEVEL_EXIT_TO_MENU))
                return 0;
            g_pProgress->Level_FinishScene(0);
            return g_pProgress->currentLevel == SCENE_WHEEL;
        }
        release(); move(false); press(); // Save.
        if (!menu.hubSavePending || !Game_IsPaused())
            return 0;
        release();
        return !Game_IsPaused() && VR_GetHistoricalUiType() == VR_UI_MEMCARD;
    }
    if (!strcmp(mode, "seed-restart-slot"))
        return Card_CommitBlock(4, 0) == CARD_WRITE_OK && MCard_TitleCreateSlot(1);
    if (!strcmp(mode,"toon-hub") || !strcmp(mode,"toon-level") ||
        !strcmp(mode,"classic-hub") || !strcmp(mode,"classic-level")) {
        extern Wolf *g_pWolf;
        extern Camera g_camera;
        const char *path=getenv("SDW_SAVE_DIR");
        const char *leaf=path?strrchr(path,'/'):nullptr;
        if (!leaf && path) leaf=strrchr(path,'\\');
        if (!leaf || leaf-path<10 || strncmp(leaf-10,"q006-tests",10)) return false;
        if (!Options_Polish() || !ReadField(CameraModeField)) return false;
        if (!StoreField(CameraModeField,0) || !StoreField(Bob,1) || !StoreField(Amplitude,25)) return false;
        Options_VrInit();
        if (ReadField(CameraModeField) || ReadField(Amplitude)!=25 ||
            Layout(ComfortPage).data[2].id!=Amplitude || !StoreField(CameraModeField,1)) return false;
        Options_VrInit();
        if (!ReadField(CameraModeField) || ReadField(Amplitude)!=25 || Layout(ComfortPage).data[1].id!=TurnSnap)
            return false;
        Platform_Log("Classic Toon menu default/reload Classic 25/Toon OK");
        if (mode[0]=='c' && !StoreField(CameraModeField,0)) return false;
        const int scene=(!strcmp(mode,"toon-hub") || !strcmp(mode,"classic-hub"))?SCENE_HUB:SCENE_LVL_01;
        if (g_pProgress->currentLevel!=SCENE_WHEEL || !g_pProgress->GotoScene(scene) ||
            g_pProgress->currentLevel!=scene || !g_pWolf) return false;
        g_pPolyBin->Render_BeginFrame();
        VR_BeginDynamicCollection();
        if (scene==SCENE_LVL_01) {
            extern u32 Anim_Start(Instance*,Animator*,u16,u32);
            extern void Anim_RestorePose(Animator*);
            auto &a=g_pWolf->anim;
            if (!Anim_Start(g_pWolf,&a,21,0) || a.animId!=21 || !a.cur || a.cur->keyCount<=3) return false;
            a.frame=3;
            a.timeAcc=a.frameDuration<<10;
            Anim_RestorePose(&a);
        }
        if(scene==SCENE_HUB){
            ScnObject *obj=nullptr;
            if(!Scenaric_FindByClass(CLASSID_MIRRORMANAGER,&obj,1))return false;
            auto *mirror=static_cast<MirrorManager*>(obj);
            auto beginDt=g_dt;
            g_dt=TIME_REFERENCE_STEP;
            Game_Frame_2();
            g_dt=beginDt;
            if(!mirror->wolfLinked || !VrNeck().valid)return false;
            Platform_Log("Hub floor actual frame y=%.2f",VrNeck().xyz[1]);
            g_pPolyBin->Render_EndFrame(1);
            g_pPolyBin->Render_BeginFrame();
            VR_BeginDynamicCollection();
            Game_RenderStaticWorld();
            Platform_Log("Hub floor K=%d objects=%d feet=%d,%d,%d",mirror->mirrorPlaneVert2x,mirror->objectCount,
                g_pWolf->pos.x,g_pWolf->pos.y,g_pWolf->pos.z);
            // Capture the real actor and then the manager's mirror pass, in
            // the order that originally put the eyes below the studio deck.
            const char *limit=getenv("SDW_TEST_HUB_FLOOR");
            const int steps=limit ? int(atof(limit)) : 0;
            if(steps<0 || steps>20)return false;
            if(steps){
                auto dt=g_dt;
                g_dt=TIME_REFERENCE_STEP;
                g_pWolf->SetState(WOLF_ST_WALK);
                for(int n=0;n<steps;++n)g_pWolf->MoveStepDirected(2048,2048,500);
                g_dt=dt;
                Platform_Log("Hub floor steps=%d feet=%d,%d,%d",steps,g_pWolf->pos.x,g_pWolf->pos.y,g_pWolf->pos.z);
            }
            ScnObject *host=nullptr;
            if(!Scenaric_FindByClass(CLASSID_DAFFYSCENE,&host,1))return false;
            auto *daffy=static_cast<DaffyScene*>(host);
            Instance_DrawAnimParts(g_pWolf->Inst(),&g_pWolf->anim,&g_camera,nullptr);
            Instance_DrawAnimParts(daffy->Inst(),&daffy->anim,&g_camera,nullptr);
            unsigned direct=0,all=0;
            VR_CopyDynamicWorldTriangles(nullptr,0,&direct);
            const auto real=VrNeck();
            Platform_Log("Hub floor direct y=%.2f",VrNeck().xyz[1]);
            mirror->Render(&g_camera);
            VR_CopyDynamicWorldTriangles(nullptr,0,&all);
            Platform_Log("Hub floor after render valid=%d y=%.2f direct=%u reflected=%u",
                VrNeck().valid,VrNeck().xyz[1],direct,all-direct);
            if(!real.valid || !VrNeck().valid || !direct || all<=direct ||
               real.xyz[1]-real.lift >= mirror->mirrorPlaneVert2x*.5f)return false;
            for(int axis=0;axis<3;++axis)if(real.xyz[axis]!=VrNeck().xyz[axis])return false;
            if(!steps){
                g_pPolyBin->Render_EndFrame(1);
                g_pPolyBin->Render_BeginFrame();
                VR_BeginDynamicCollection();
                g_dt=TIME_REFERENCE_STEP;
                Game_Frame_2();
                g_dt=beginDt;
                VR_CopyDynamicWorldTriangles(nullptr,0,&all);
                Platform_Log("Hub floor live frame y=%.2f triangles=%u",VrNeck().xyz[1],all);

                if(!VrNeck().valid || VrNeck().xyz[1]-VrNeck().lift>=mirror->mirrorPlaneVert2x*.5f)return false;
            }
        } else Instance_DrawAnimParts(g_pWolf->Inst(),&g_pWolf->anim,&g_camera,nullptr);
        g_pPolyBin->Render_EndFrame(1);
        Platform_Log("Classic Toon test scene=%d joints=%d",scene,g_pWolf->anim.nbJoints);
        return VR_TestGameplayGpu();
    }
    if (!strcmp(mode, "gameplay-gpu")) {
        if (getenv("SDW_VR_TITLE_CAPTURE") && getenv("SDW_VR_TITLE_CAPTURE")[0] == '1') {
            VR_TitleMenu_SetEnabled(1);
            VR_TitleMenu_Update();
            const char *page=getenv("SDW_VR_MENU_CAPTURE");
            if (!page) page="title";
            auto is=[&](const char *key){return !strcmp(page,key);};
            const char *names[]={"graphics","audio","comfort","controls","cinema","languages","bonus"};
            int target=-1;
            for (int i=0;i<7;++i) if (is(names[i])) target=i;
            const bool extra=target>=0 || is("guide") || is("reset") || is("seed") || is("persist") || is("verify");
            const bool panel=is("dialogue") || is("reading") || is("question") || is("save") || is("replace");
            if (const char *id=getenv("SDW_VR_CAPTURE_LANGUAGE")) {
                int lang=0;
                while (lang<LangPack_Count() && LangPack_TextBlock(lang)!=id[0]-'0') ++lang;
                if (lang==LangPack_Count()) return false;
                LangPack_ChooseText(lang);
                LangPack_ApplyChosen();
            }
            if (!VR_TitleMenu_TestPage(extra?"options":panel || is("hub") || is("level")?"main":page))
                return false;
            if (is("hub") || is("level")) {
                if (is("hub")) VR_OptionsMenu_OpenHubPause();
                else VR_OptionsMenu_OpenLevelPause();
                Page parent=menu.page;
                if (RowCount()!=4) return false;
                release(); move(true); press(); release();
                if (menu.page!=Root) return false;
                press(true); press(true);
                if (menu.page!=parent || menu.row!=1) return false;
                release(); move(true);
                if (is("hub")) move(true);
                press();
                if (menu.row!=1 || menu.page!=(is("hub")?HubExitConfirm:LevelRestartConfirm)) return false;
                release(); press(true); release();
                if (menu.page!=parent) return false;
                SetPage(parent,0);
            } else if (VR_OptionsMenu_Active() && Options_Polish()) {
                for (int i=0;i<7;++i) {
                    release(); press();
                    if (menu.page!=sections[i]) return false;
                    release(); press(true); press(true);
                    if (menu.page!=Root || !menu.active || menu.row!=i) return false;
                    release(); move(true);
                }
                press();
                if (menu.page!=ResetConfirm || menu.row!=1) return false;
                if (!is("reset")) {
                    release(); press(); release();
                    if (menu.page!=Root) return false;
                    SetPage(Root,0); release();
                }
                if (is("cinema")) {
                    if (!VR_TestTvAnchor()) return false;
                    Platform_Log("POLISH-005 TV pose PASS spatial=%d forced=%d",
                                 Options_TvSpatial(),Options_TvForced());
                }
                if (is("guide")) target=3;
                if (target>=0) {
                    for (int i=0;i<target;i++) move(true);
                    press(); release();
                    if (menu.page!=sections[target]) return false;
                    if (is("guide")) { move(true); move(true); press(); if (menu.page!=GuidePage) return false; }
                }
                if (is("seed") || is("persist") || is("verify")) {
                    const char *path=getenv("SDW_SAVE_DIR");
                    if (!path) return false;
                    const char *name=strrchr(path,'\\');
                    if (!name || strncmp(name+1,"qa-",3)) return false;
                    if (is("seed")) {
                        if (!VR_OptionsMenu_SelfTest("level-select-seed") || !StoreField(Amplitude,13)) return false;
                    } else if (is("persist")) {
                        if (ReadField(Amplitude)!=13 || ReadField(VX_UI_SCALE)!=100) return false;
                        if (ReadField(TvSpatial)!=1 || Options_TvForced()) return false;
                        if (Music_Available() && Music_Forced()<0) {
                            if (ReadField(VX_MUSIC)!=0) return false;
                            SetPage(AudioPage,3); release(); press(); release(); adjust(true);
                            if (!menu.editing || menu.draft!=1) return false;
                            press(); release();
                            if (menu.saveFailed || ReadField(VX_MUSIC)!=1) return false;
                        }
                        SetPage(CinemaPage,3); release(); press(); release(); adjust(false);
                        if (!menu.editing || menu.draft!=0) return false;
                        press(true); release();
                        if (ReadField(TvSpatial)!=1) return false;
                        press(); release(); adjust(false); press(); release();
                        if (menu.saveFailed || ReadField(TvSpatial)!=0) return false;
                        SetPage(CinemaPage,0); release(); press(); release(); adjust(true);
                        if (!menu.editing || menu.draft!=105) return false;
                        press(); release();
                        if (menu.saveFailed || ReadField(VX_UI_SCALE)!=105) return false;
                        SetPage(AudioPage,0); release();
                        int before=ReadField(SoundMusic);
                        press(); release(); adjust(before<128);
                        if (ReadField(SoundMusic)==before) return false;
                        press(true); release();
                        if (ReadField(SoundMusic)!=before) return false;
                        SetPage(Root,0);
                    } else {
                        if (Music_Available() && Music_Forced()<0 && ReadField(VX_MUSIC)!=1) return false;
                        if (ReadField(TvSpatial)!=0) return false;
                        if (ReadField(Amplitude)!=13 || ReadField(VX_UI_SCALE)!=105) return false;
                        for (Page p : sections) {
                            SetPage(p,Layout(p).count-2); release(); press(); release();
                            if (menu.page!=ResetConfirm || menu.row!=1) return false;
                            press(true); release();
                            if (menu.page!=p) return false;
                            press(); release(); move(false); press(); release();
                            if (p==AudioPage && Options_Extra(VX_MUSIC)) return false;
                            if (menu.saveFailed || menu.page!=p) return false;
                        }
                        if (ReadField(Amplitude)!=8 || ReadField(VX_UI_SCALE)!=100) return false;
                        if (ReadField(TvSpatial)!=1 || !StoreField(TvSpatial,0)) return false;
                        if (!StoreField(VX_SHEEP,65)) return false;
                        SetPage(Root,7); release(); press(); release(); move(false); press(); release();
                        if (menu.saveFailed || ReadField(TvSpatial)!=1 || ReadField(VX_SHEEP)!=50) return false;
                    }
                }
            } else if (extra) return false;
            else if (VR_OptionsMenu_Active()) {
                release(); press(); release();
                if (menu.page!=AudioPage) return false;
                press(true); press(true); release();
                if (menu.page!=Root || !menu.active) return false;
            }
            g_pPolyBin->Render_BeginFrame();
            if (panel) {
                VR_SetHistoricalUiHint(VR_UI_TITLE,0,0);
                // Exercise the real formatters on a localized warning, without scripting an NPC or a voice.
                if (is("save") || is("replace")) {
                    extern void VR_TestSavePanel(bool);
                    VR_NativeFpsResetForScene(SCENE_HUB);
                    VR_TestSavePanel(is("replace"));
                    if (VR_MenuPage()<200 || VR_MenuPage()>=300) return false;
                } else if (is("question")) {
                    g_pProgress->optionBits.gate=0;
                    Menu_BuildConfirmMenu();
                    TextBox box={};
                    static char question[128];
                    snprintf(question,sizeof(question),"%s",Local("Return to hub?"));
                    box.text=question;
                    box.rect[0]=32; box.rect[1]=30; box.rect[2]=448; box.rect[3]=180;
                    Ui_DrawTextBox(&box,0xffff);
                    if (!box.fits || !VR_HasSpeech()) return false;
                } else if (is("dialogue")) {
                    static char sample[256];
                    snprintf(sample,sizeof(sample),"$50$%s",Tr(RestartWarning));
                    g_letterboxState=LETTERBOX_OPEN;
                    g_pProgress->optionBits.gate=0;
                    Dialogue_Show(sample,0);
                    if (VR_HasSpeech()) return false;
                    g_pProgress->optionBits.gate=1;
                    Dialogue_Show(sample,0);
                    if (!VR_HasSpeech()) return false;
                } else {
                    VR_NativeFpsResetForScene(SCENE_HUB);
                    Ui_ReadVrSign(Tr(RestartWarning),nullptr);
                    if (VR_MenuPage()!=VR_CARD_SIGN) return false;
                }
            }
            g_pPolyBin->Render_EndFrame(1);
        }
        return VR_TestGameplayGpu();
    }
#ifdef SDW_QUEST_GAMEPLAY
    if (!strcmp(mode,"polish-original") || !strcmp(mode,"polish-pack") || !strcmp(mode,"polish-restore")) {
        const bool pack=strcmp(mode,"polish-original")!=0;
        const bool restore=!strcmp(mode,"polish-restore");
        if (!getenv("SDW_SAVE_DIR") || !Options_Polish() || !Options_FullUI() || !Options_Dialogue() ||
            !VR_TestTvAnchor() || Music_Available()!=pack || Music_Forced()!=-1) return false;
        Platform_Log("Q009 TV pose OK pack=%d resolution=%d msaa=%d",pack,ReadField(Scale),ReadField(WorldSamples));
        if (ReadField(Scale)!=100 || ReadField(WorldSamples)!=4 || ReadField(TvSpatial)==restore ||
            ReadField(VX_MUSIC)!=restore) return false;
        VR_TitleMenu_SetEnabled(1);
        if (!VR_TitleMenu_TestPage("main")) return false;
        static unsigned int pixels[VR_CARD_W*VR_CARD_H];
        VR_MenuBegin(0);
        VR_MenuLine(0,"Options VR",true);
        if (!VR_MenuRaster(pixels) || pixels[0]!=0x00f7de4fu || pixels[12*VR_CARD_W+12]!=0x262d1407u)
            return false;
        VR_QueueSpeech("Cin\351ma et t\351l\351vision");
        VR_MenuBegin(VR_CARD_DIALOGUE);
        if (!VR_MenuRaster(pixels) || VR_SpeechHeight()<=72 || VR_SpeechHeight()>=VR_CARD_H) return false;
        VR_ClearSpeech();
        Platform_Log("Q009 Canvas and title navigation OK");
        for (int entry=0;entry<3;entry++) {
            if (entry==0) VR_OptionsMenu_Open(false);
            else {
                if (entry==1) VR_OptionsMenu_OpenHubPause(); else VR_OptionsMenu_OpenLevelPause();
                release(); move(true); press(); release();
            }
            if (menu.page!=Root) return false;
            release(); move(true); press(); release();
            if (menu.page!=AudioPage) return false;
            for (int i=0;i<3;i++) move(true);
            press(); release();
            if (menu.editing!=pack) return false;
            if (pack) {
                bool old=ReadField(VX_MUSIC)!=0;
                adjust(!old); press(); release();
                if (menu.saveFailed || ReadField(VX_MUSIC)==old) return false;
            }
            SetPage(CinemaPage,3); release(); press(); release();
            adjust(!ReadField(TvSpatial)); press(); release();
            if (menu.saveFailed) return false;
            VR_OptionsMenu_Close();
        }
        Platform_Log("Q009 title hub level selectors OK tv=%d music=%d",ReadField(TvSpatial),ReadField(VX_MUSIC));
        if (!pack || restore)
            return RestoreSettings(CinemaPage) && RestoreSettings(AudioPage) && ReadField(TvSpatial) && !ReadField(VX_MUSIC);
        return ReadField(VX_MUSIC)==1 && !ReadField(TvSpatial);
    }
#endif
    if (!strcmp(mode,"music-bus")) {
        extern s32 g_levelMusicClip[18];
        const int expected[]={108,115,106,112,107,115,111,111,116,109,114,114,116,107,104,113,110,105};
        for (int i=0;i<18;i++) if (g_levelMusicClip[i]!=expected[i]) return false;
        return Music_Test();
    }
    if (!strcmp(mode,"music-live")) {
        VR_TitleMenu_SetEnabled(1);
        VR_TitleMenu_Update();
        if (!VR_TitleMenu_LogoPrompt() || !g_pStreamPlayer) return false;
        g_pStreamPlayer->Update();
        return Music_LiveTest();
    }
    if (!strcmp(mode, "transition-chain")) {
        extern u32 g_gameFlags;
        if (g_pProgress->currentLevel != SCENE_WHEEL || !MCard_TitleLoadSlot(1))
            return 0;
        const int quality = Options_VrActiveHd();
        const s8 scenes[] = {SCENE_HUB, SCENE_LVL_01, SCENE_HUB, SCENE_LVL_02, SCENE_HUB, SCENE_WHEEL};
        for (const s8 scene : scenes) {
            if (!g_pProgress->GotoScene(scene) || g_pProgress->currentLevel != scene ||
                !(g_gameFlags & GF_LEVEL_LOADED_A) || !(g_gameFlags & GF_LEVEL_LOADED_B) ||
                Options_VrActiveHd() != quality)
                return 0;
            g_pPolyBin->Render_BeginFrame();
            g_pPolyBin->Render_EndFrame(1);
            g_pPolyBin->Render_Present();
            Platform_Log("SheepDogVR VR options: transition test scene=%d HD=%d", (int)scene, quality);
        }
        return 1;
    }
    if (!strcmp(mode, "quality-restart")) {
        if (!VR_ResumeCanRestartFromOptions() || !MCard_TitleLoadSlot(1))
            return 0;
        const int active = Options_VrActiveHd();
        const auto choose = [&](int quality) {
            release();
            press();
            release();
            adjust(quality != 0);
        };
        VR_OptionsMenu_Open(true);
        SetPage(DisplayPage, Options_Polish()?0:1);
        choose(!active);
        press(true);
        if (menu.page != DisplayPage || Options_VrPreferences()->hdTextures != active)
            return 0;
        choose(!active);
        press();
        if (menu.page != RestartConfirm || menu.row != 1)
            return 0;
        release();
        press(); // Default "No": the preference is saved, the process is unchanged.
        if (menu.page != DisplayPage || Options_VrPreferences()->hdTextures == active ||
            Options_VrActiveHd() != active || VR_ResumeExitRequested())
            return 0;
        choose(active);
        press();
        release();
        press(true); // Back also defers a previously validated change.
        choose(!active);
        press();
        release();
        move(false);
        Options_VrSetSamNeutralized(1);
        press();
        return VR_ResumeExitRequested();
    }
    if (!strcmp(mode, "exercise")) {
        if (LangPack_Count() < 7 || LanguageColumn() != 1 || Options_VrActiveHd())
            return 0;
        VR_OptionsMenu_Open(false);
        press(); // The button that opened the options must not open the first category.
        if (menu.page != Root || VR_GetHistoricalUiType() != VR_UI_OPTIONS)
            return 0;
        release();
        press();
        release();
        press();
        release();
        const int steps = LangPack_Count() - 1 - menu.row;
        for (int i = 0; i < steps; ++i)
            move(true);
        if (menu.page != TextList || menu.row < 5)
            return 0;
        g_pPolyBin->Render_BeginFrame();
        VR_OptionsMenu_RenderPanel();
        g_pPolyBin->Render_EndFrame(0);
        press();
        release();
        move(true);
        press();
        release();
        for (int i = 1; i < VoiceCount(); ++i)
            move(true);
        press();
        release();
        if (LangPack_ChosenText() != LangPack_Count() - 1 || LangPack_ChosenVoices() != VoiceAt(VoiceCount() - 1))
            return 0;
        Platform_Log("SheepDogVR VR options self-test: title input release and last language row PASS");
        move(true);
        const int before = Value(menu.row);
        press();
        release();
        adjust(false);
        press(true);
        release();
        if (Value(menu.row) != before)
            return 0;
        press();
        release();
        adjust(false);
        press();
        release();
        if (Value(menu.row) != before - 8)
            return 0;
        Platform_Log("SheepDogVR VR options self-test: audio cancel and commit PASS");
        press(true);
        release();
        press(true);
        if (VR_OptionsMenu_Active())
            return 0;
        // Use the pause entry's options state and exercise immediate and deferred choices.
        VR_OptionsMenu_Open(true);
        release();
        move(true);
        press();
        release();
        move(true);
        move(true);
        press();
        release();
        adjust(true);
        press();
        release();
        move(true);
        press();
        release();
        adjust(true);
        press();
        release();
        press(true);
        release();
        move(true);
        move(true);
        press();
        release();
        press();
        release();
        adjust(true);
        press();
        release();
        move(true);
        press();
        release();
        adjust(true);
        press();
        release();
        if (menu.page != DisplayPage || Options_VrActiveHd() || !Options_VrPreferences()->hdTextures ||
            Options_VrPreferences()->resolutionPercent != 80 || Options_VrActiveResolution() != 75)
            return 0;
        VR_OptionsMenu_Close();
        VR_OptionsMenu_Open(true);
        release();
        move(true);
        move(true);
        press();
        release();
        if (!UpdateInput(false, false, false, false, true, false, true) || VR_OptionsMenu_Active())
            return 0;
        Platform_Log("SheepDogVR VR options self-test: pause recenter and restart-only settings PASS");
        Options_VrSetSamNeutralized(1);
        Options_SaveCheckUpdates(0); // Keep the isolated launcher's handoff test offline.
        return Options_VrSamNeutralized() && Options_VrPreferences()->snapTurn && Options_VrPreferences()->snapDegrees == 45;
    }
    if (!strcmp(mode, "verify") || !strcmp(mode, "fallback")) {
        const VrPlayerOptions &prefs = *Options_VrPreferences();
        const bool packReady = strcmp(mode, "fallback") != 0;
        if (!prefs.hdTextures || Options_VrActiveHd() != packReady || !prefs.snapTurn || prefs.snapDegrees != 45 ||
            Options_VrActiveResolution() != 80 || LangPack_ChosenText() != LangPack_Count() - 1 ||
            LangPack_ChosenVoices() != VoiceAt(VoiceCount() - 1) || g_pProgress->streamVolumeA != 184 ||
            Options_VrSamNeutralized())
            return 0;
        g_pPolyBin->Render_BeginFrame();
        g_pPolyBin->Render_EndFrame(1);
        g_pPolyBin->Render_Present();
        g_pPolyBin->Render_BeginFrame();
        for (u16 i = 0; i < g_texScrollCount; ++i)
            TexScroll_Update(i);
        g_pPolyBin->Render_EndFrame(1);
        g_pPolyBin->Render_Present();
        Platform_Log("SheepDogVR VR options: HD=%d fallbackPages=%u scrolls=%u",
                     Options_VrActiveHd(), VR_OptionsHdFallbackPages(), (unsigned)g_texScrollCount);
        return 1;
    }
    return 0;
}
#endif
