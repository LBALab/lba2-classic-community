#include "C_EXTERN.H"
#include "COMMUNITY_SPLASH.H" /* PCR_COMMUNITY, for ShowLogo */
#include "CONFIG.H"
#include "CONTROL.H" /* Control_KeyHold (AskChoice_RequestDrive) */
#include "DIRECTORIES.H"
#include "DISTRIB.H"
#include "FOLLOWCAM.H"     /* FollowCamera, FollowCamInterior (Camera page) */
#include "FOLLOWCAM_CFG.H" /* FOLLOW_CAM_LOOK_* (the same page) */
#include "INPUT.H"
#include "ISOVIEW.H"   /* the interior view's scale, set by Init3DView */
#include <3D/CAMERA.H> /* SetIsoScale, ISO_PX */
#include "JOYSTICK.H"

#include <SYSTEM/LE.H>
#include "PERSO.H" /* WriteConfigFile (persist on resolution change) */
#include "RES_MENU.H"
#include "RES_SWITCH.H" /* Res_Switch (apply on cycle) */
#include "MENU_KEYNAV.H"
#include "MENU_INPUT.H"
#include "SAVENAME_VALIDATION.H"
#include "CONSOLE/CONSOLE.H"
#include "MESSAGE.H"
#include "IMAGE_LOAD.H"
#include "MENU_LABELS.H"

#include <FILEIO/SAVEPNG.H>
#include <SVGA/SCREEN.H>
#include <SVGA/VIDEO.H>
#include <SYSTEM/ANDROID.H>
#include <SYSTEM/KEYBOARD.H>
#include <SYSTEM/KEYBOARD_KEYS.H>
#include <SYSTEM/LOG.H> /* Log_Warn (askchoice drive hook) */
#include <SYSTEM/STRING.H>
#include <SYSTEM/WINDOW.H>
#include <SYSTEM/MOUSE.H>
#include <PLATFORM/PLATFORM.H> /* PLATFORM_FILTER_* (Scaling row) */
#include <POLYGON/POLYFILT.H>  /* POLY_TEX_FILTER_* (Texture filter row) */
#include <GPU/GPURENDERER.H>   /* GpuRenderer_ActiveBackend (the menu capture), FlattenScene */

#include "GAMEMENU_MOUSE.H"
#include "CONFIG_FILE.H"         /* ConfigFile_MarkVSyncSetThisRun, ConfigFile_Setting (Display's rendering rows) */
#include "RENDER_SWITCH.H"       /* Renderer_OweRedraw: the scene drawn whole after a full-screen picture */
#include "UI_CANVAS.H"           /* Canvas_BeginFrame */
#include "UI_LAYOUT.H"           /* UI_CENTER_X, UI_VCENTER_OFS */
#include "VIDEO_FIT.H"           /* Video_ComputePictureRect: where EffectPcx's picture goes */
#include "OPTIONS/OPTIONS_UI.H"  /* Ui_RowBackground */
#include "OPTIONS/OPTIONS_RUN.H" /* the new menu: Options_Run, Options_RunMore */
#include "SAVELIST.H"

#include <dirent.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include "AMBIANCE.H"
#include "BOOT_EXIT.H"

/*══════════════════════════════════════════════════════════════════════════*
 *══════════════════════════════════════════════════════════════════════════*/

#define HAUTEUR_STANDARD 50
#define MENU_SPACE 6

#define COUL_TEXT_MENU LBAWHITE // trouver blanc palette jeu
#define COUL_LETTER_INPUT LBAWHITE

#ifdef DEMO
#define COUL_TEXT_MENU_DISABLE (3 * 16 + 11) // trouver blanc palette jeu
#endif

#define SCREEN_SAVE_WIDTH 160
#define SCREEN_SAVE_HEIGHT 120
/* Top-left X of the SCREEN_SAVE_WIDTH-wide save thumbnail when it should be
   horizontally centred on the framebuffer. At 640 this resolves to 240 (the
   historical literal); at wider widths it tracks ModeDesiredX/2. */
#define SAVE_THUMB_X (UI_CENTER_X - SCREEN_SAVE_WIDTH / 2)
/* Top of the save thumbnail on the save/load list screen (ChoosePlayerName).
   The historical literal is 50, on the 480-tall canvas; UI_VCENTER_OFS floats
   it with the rest of that screen on a taller framebuffer (0 at 480). The
   in-game save (y=10) and load-confirm (y=130) thumbnails are other screens
   and keep their own literals. */
#define SAVE_THUMB_Y (50 + UI_VCENTER_OFS)

U8 CoulTextMenu = COUL_TEXT_MENU;
S32 LargeurMenu = 550;
S32 MenuSystemChoice = MENU_SYSTEM_LBA2CC;
S32 MenuAskOverwrite = 1;
S32 MenuBackground = MENU_BACKGROUND_TWINSUN;
S32 MenuFont = MENU_FONT_ZILLA;

/* What is behind the menus: the title's picture, or a scene. Not FlagShadeMenu, which a game sets for
   good: the reel, and the end of the game, put the picture back after one. */
static S32 s_titleBehind = FALSE;
S32 GameMenu_TitleBehind(void) { return s_titleBehind; }

/* The picture, in Log, comes up before the menu does; when the new menu has another background, the
   menu fades in with that instead (FadeMenu), and the picture is never seen. */
static S32 TitlePictureHidden(void) {
    return MenuSystemChoice == MENU_SYSTEM_LBA2CC && MenuBackground != MENU_BACKGROUND_PICTURE;
}
static void FadeInTitlePicture(void) {
    if (!TitlePictureHidden()) {
        FadeToPal(PtrPalNormal);
        return;
    }
    if (!FlagBlackPal)
        FadeToBlack(PtrPal);
    FadeMenu = TRUE;
}

#ifdef DEMO
S32 FlagShowEndDemo = FALSE;
#endif

#define MAX_MAIN_MENUS 6

// Menu IDs are placed outside the DEBUG_TOOLS return code range (2000/2001)
#define MENU_ID_SOUND_VOLUME 2100
#define MENU_ID_CHOOSE_LANGUAGE 2101
#define MENU_ID_ADVANCED_OPTIONS 2102
#define MENU_ID_TEXT_LANGUAGE 2103
#define MENU_ID_VOICE_LANGUAGE 2104
#define MENU_ID_STEREO_CHANNELS 2105
#define MENU_ID_MOVIE_CAMERA 2106
#define MENU_ID_VIDEO_SIZE 2107
#define MENU_ID_DISPLAY_FULLSCREEN 2108
#define MENU_ID_DISPLAY_TEXT 2109
#define MENU_ID_GENERAL_VOLUME 2110
#define MENU_ID_FOLLOW_CAMERA 2111
#define MENU_ID_CONTROLLER 2112
#define MENU_ID_GAMEPAD_CONFIG 2113
#define MENU_ID_DISPLAY 2114
#define MENU_ID_RESOLUTION 2115
#define MENU_ID_DISPLAY_VSYNC 2116
#define MENU_ID_MORE_OPTIONS 2117
#define MENU_ID_CAMERA 2118
#define MENU_ID_CAMERA_INTERIOR 2119
#define MENU_ID_TEXTURE_FILTER 2120
#define MENU_ID_DITHER_SHADING 2121
#define MENU_ID_PRESENT_FILTER 2122
#define MENU_ID_MENU_SYSTEM 2123
#define MENU_ID_CAMERA_PLACE 2124

// Resolution sub-page rows occupy a reserved id range: row i carries id
// MENU_ID_RESOLUTION_BASE + i, which BuildCustomMenuText and GereResolutionMenu
// map back to s_resMenuEntries[i]. DISPLAY_MENU_MAX_ENTRIES ids reserved.
#define MENU_ID_RESOLUTION_BASE 2200

#define MENU_TYPE_TEXT_LANGUAGE 8
#define MENU_TYPE_VOICE_LANGUAGE 9

char NewGameTxt[MULTI_TEXT_MAX];

U16 GameMainMenu[4 + MAX_MAIN_MENUS * 2];

// Menu Principal Complet permettant de construire GameMainMenu
U16 RealGameMainMenu[] = {
    0,   // selected
    6,   // nb entries
    335, // y center
    0,   // .dia num
    0,
    70, // reprendre partie
    0,
    71, // nouvelle partie
    0,
    72, // charger partie
    0,
    73, // sauver partie
    0,
    74, // Options
    0,
    75, // Quitter
};

U16 GameOptionMenu[] = {
    0,   // selected
    7,   // nb entries
    260, // y center
    0,   // .dia num

    0,
    26, // menu precedent
    0,
    MENU_ID_DISPLAY,
    0,
    MENU_ID_SOUND_VOLUME,
    0,
    MENU_ID_CHOOSE_LANGUAGE,
    0,
    MENU_ID_ADVANCED_OPTIONS,
    0,
    MENU_ID_CONTROLLER,
    0,
    MENU_ID_MENU_SYSTEM,
};
// Its Menu system row, where the player is put on coming back from the new menu.
#define OPTIONS_ROW_MENU_SYSTEM 6

// Display submenu: a "Resolution: <current>" row that opens the resolution
// sub-page (GereResolutionMenu), plus a "Vsync" toggle and the "Fullscreen"
// toggle (moved here from Advanced options because it belongs with the other
// display settings), and one cycling row per rendering option BootSettings
// (CONFIG_FILE.CPP) own (RenderRowCycle). Plain "Back" returns to Options.
// Fullscreen stays the last entry so the always-fullscreen-device path in
// GereDisplayMenu can drop it by count. See GereDisplayMenu + GereResolutionMenu.
U16 DisplayMenu[] = {
    0,   // selected
    7,   // nb entries
    260, // y center
    0,   // .dia num

    0,
    26, // menu precedent
    0,
    MENU_ID_RESOLUTION,
    0,
    MENU_ID_DISPLAY_VSYNC,
    0,
    MENU_ID_TEXTURE_FILTER,
    0,
    MENU_ID_DITHER_SHADING,
    0,
    MENU_ID_PRESENT_FILTER,
    0,
    MENU_ID_DISPLAY_FULLSCREEN,
};

// Resolution sub-page, opened from the Display submenu's Resolution row.
// Built at runtime from the shared catalog (like GameAskChoice builds
// GameChoiceMenu): a "Back" row plus one plain-button row per resolution.
// s_resMenuEntries / s_resMenuCount back the range-id rows; the U16 buffer
// holds 4 header words + (Back + up to DISPLAY_MENU_MAX_ENTRIES) (type, id)
// pairs. See GereResolutionMenu + BuildCustomMenuText.
static DisplayEntry s_resMenuEntries[DISPLAY_MENU_MAX_ENTRIES];
static S32 s_resMenuCount;
static U16 ResolutionMenu[4 + (1 + DISPLAY_MENU_MAX_ENTRIES) * 2];

// Menu row index DrawGameMenu paints with the green "active value" plasma
// marker (distinct from the blue cursor). -1 = no marker.
//
// A file-static rather than a per-row flag in the menu array: the U16 (type,id)
// menu format has no spare per-row slot, and growing it for a single marker
// isn't worth touching every menu. The contract instead: only the resolution
// sub-page sets this (BuildResolutionMenu), and it is cleared back to -1 on
// every exit path (GereResolutionMenu, Resolution_MainCapture), paired with
// s_resMenuCount = 0, so no other menu can render a marker. See DrawOneChoice's
// select bitmask.
static S32 s_menuMarkRow = -1;

// Controller submenu: split keyboard remap and gamepad remap under one parent
// so adding the pad doesn't clutter the top-level Options screen.
U16 ControllerMenu[] = {
    0,   // selected
    3,   // nb entries
    260, // y center
    0,   // .dia num

    0,
    26, // menu precedent
    0,
    14, // Configuration Clavier (existing keyboard remap screen)
    0,
    MENU_ID_GAMEPAD_CONFIG,
};

U16 LanguageMenu[] = {
    0, // selected
#ifdef CDROM
    3, // nb entries
#else
    2, // nb entries
#endif
    260, // y center
    0,   // .dia num

    0,
    26, // menu precedent
    MENU_TYPE_TEXT_LANGUAGE,
    MENU_ID_TEXT_LANGUAGE,
#ifdef CDROM
    MENU_TYPE_VOICE_LANGUAGE,
    MENU_ID_VOICE_LANGUAGE,
#endif
};

U16 AdvancedOptionMenu[] = {
    0,   // selected
    8,   // nb entries
    260, // y center
    0,   // .dia num

    0,
    26, // menu precedent
    0,
    MENU_ID_STEREO_CHANNELS,
    7,
    45, // Niveau des détails
    0,
    MENU_ID_MOVIE_CAMERA,
    0,
    MENU_ID_CAMERA,
    0,
    MENU_ID_VIDEO_SIZE,
    0,
    MENU_ID_DISPLAY_TEXT,
    0,
    MENU_ID_MORE_OPTIONS,
};

// Camera submenu: the outdoor camera and the indoor one, each
// Auto or Original. Two separate switches, one page. See GereCameraMenu.
// Twinsen's place is the indoor camera's Auto's, and CameraMenuRows leaves it out without it.
U16 CameraMenu[] = {
    0,   // selected
    3,   // nb entries
    260, // y center
    0,   // .dia num

    0,
    26, // menu precedent
    0,
    MENU_ID_FOLLOW_CAMERA,
    0,
    MENU_ID_CAMERA_INTERIOR,
    0,
    MENU_ID_CAMERA_PLACE,
};

static void CameraMenuRows(void) {
    CameraMenu[1] = FollowCamInterior ? 4 : 3;
    if (CameraMenu[0] >= CameraMenu[1])
        CameraMenu[0] = 0;
}

U16 SavedConfirmMenu[] = {
    0,   // selected
    2,   // nb entries
    350, // y center.
    0,   // .dia num

    0, 24, // annuler
    0, 48  // détruire une sauvegarde

};

U16 GameChoiceMenu[] = {
    0, // selected
    7, // nb entries
    0, // y from top. byte 8(
    0, // .dia num

    0, 0,
    0, 1,
    0, 2,
    0, 3,
    0, 4,
    0, 5,
    0, 6};

#ifdef DEMO
U16 VolumeMenu[] = {
    0,   // selected
    4,   // nb entries
    240, // y center
    0,   // .dia num

    0,
    26, // menu precedent
    2,
    19, // reglage volume samples
    4,
    21, // reglage volume musiques (Jingles)
    6,
    MENU_ID_GENERAL_VOLUME,
};
#else
U16 *VolumeMenu;

U16 VolumeMenuVoice[] = {
    // integere volume des voix
    0,   // selected
    5,   // nb entries
    240, // y center
    0,   // .dia num

    0,
    26, // menu precedent
    2,
    19, // reglage volume samples
    3,
    20, // reglage volume voix
    4,
    21, // reglage volume musiques (Jingles)
    6,
    MENU_ID_GENERAL_VOLUME,
};

U16 VolumeMenuNoVoice[] = {
    // integere volume des voix
    0,   // selected
    4,   // nb entries
    240, // y center
    0,   // .dia num

    0,
    26, // menu precedent
    2,
    19, // reglage volume samples
    4,
    21, // reglage volume musiques (Jingles)
    6,
    MENU_ID_GENERAL_VOLUME,
};
#endif

U32 TimerSample;
S32 CursorActif = FALSE;
S32 CursorX, CursorY;
// TRUE while InputPlayerName is open (CursorActif blinks, so it cannot say).
static S32 NameFieldEditing = FALSE;

extern S32 EscTimer;

// save players games

#define NB_CAR_H 14
#define NB_CAR_V 5

char GamePathname[ADELINE_MAX_PATH];
char OldGamePathname[ADELINE_MAX_PATH];
char PlayerName[MAX_SIZE_PLAYER_NAME + 1];

const char *MenuIncrustText = NULL;
S32 MenuIncrustTimer = 0;
S32 MenuIncrustSprite = -1;

/*──────────────────────────────────────────────────────────────────────────*/

S32 SelectPlayer = 0;

/* enum MenuLocalizedLabel and LocalizedMenuLabels are made from SOURCES/MENU_LABELS.TSV
   into the build folder (cmake/gen_menu_text.cmake), so the host completeness test
   (tests/menu_labels) links the real table.

   MENU_LABELS.H is deliberately free of engine headers (the host test links it
   with nothing else), so it declares its own width. Bind the two together here,
   where both headers are in scope: add a language to MESSAGE.H without adding a
   translation column and this fails to compile, rather than silently rendering
   the new language's menus in English. */
typedef char MenuLabelTableCoversEveryLanguage[(MENU_LANGUAGE_COUNT == NB_LANGUAGES) ? 1 : -1];

/*──────────────────────────────────────────────────────────────────────────*/

#define SIZE_FOUND_OBJ 130

static S32 GetMenuLanguageIndex(void) {
    S32 language = Language;

    if (language < 0 OR language >= GetLanguageCount()) {
        language = 1;
    }

    return language;
}

const char *GetLocalizedMenuLabel(enum MenuLocalizedLabel label) {
    /* In range by construction: GetMenuLanguageIndex() bounds against
       GetLanguageCount() == NB_LANGUAGES, which the typedef above pins equal to
       the table's own width. */
    return LocalizedMenuLabels[label].lang[GetMenuLanguageIndex()];
}

const char *GetLocalizedResDialogLabel(int which) {
    static const enum MenuLocalizedLabel kMap[RES_DIALOG_LABEL_COUNT] = {
        MENU_LABEL_RES_TITLE,
        MENU_LABEL_RES_NOW_AT,
        MENU_LABEL_RES_KEEP_Q,
        MENU_LABEL_RES_BTN_KEEP,
        MENU_LABEL_RES_BTN_REVERT_FMT,
    };
    if (which < 0 || which >= (int)RES_DIALOG_LABEL_COUNT)
        return "";
    return GetLocalizedMenuLabel(kMap[which]);
}

/* The setting behind a rendering row of the Display page, by its menu id, the
   three looked up once, here alone: the rows step and read it through the table,
   so the range, the owner's hook and the "set this run" mark that keeps a menu
   choice from being overwritten by a per-run override stay there. A key the table
   lacks says so in the log, and its row shows its first value and does not step. */
static const T_SETTING *RenderRowSetting(S32 id) {
    static const char *const keys[] = {"TextureFilter", "DitherShading", "PresentFilter"};
    static const T_SETTING *rows[3];
    static S32 resolved = FALSE;
    if (!resolved) {
        S32 i;
        for (i = 0; i < 3; i++) {
            rows[i] = ConfigFile_Setting(keys[i]);
            if (rows[i] == NULL)
                Log_Error("Display menu: no setting named %s", keys[i]);
        }
        resolved = TRUE;
    }
    return rows[id - MENU_ID_TEXTURE_FILTER];
}

/* What a rendering row shows: the value in use, which for Scaling is the backend's
   answer rather than the preference, kept for a build that can do it. */
static S32 RenderRowValue(S32 id) {
    const T_SETTING *decl = RenderRowSetting(id);
    if (decl == NULL)
        return 0;
    return id == MENU_ID_PRESENT_FILTER ? ConfigFile_PresentFilterInUse() : *decl->value;
}

/* Step a rendering row to its next value. Scaling goes on past a filter the
   backend refuses, so the row never shows or keeps one the window does not use. */
static void RenderRowStep(S32 id, S32 dir) {
    const T_SETTING *decl = RenderRowSetting(id);
    if (decl != NULL)
        Settings_Step(decl, RenderRowValue(id), dir, id == MENU_ID_PRESENT_FILTER ? ConfigFile_PresentFilterInUse : NULL);
}

/* The new menu's Display and graphics page steps its rendering rows through these, as this
   page's rows step them: 0 Texture filter, 1 Dithered shading, 2 Scaling. */
S32 GameMenu_RenderValue(S32 row) {
    return row >= 0 && row < 3 ? RenderRowValue(MENU_ID_TEXTURE_FILTER + row) : 0;
}
void GameMenu_RenderStep(S32 row, S32 dir) {
    if (row >= 0 && row < 3)
        RenderRowStep(MENU_ID_TEXTURE_FILTER + row, dir);
}

static void BuildCustomMenuText(S32 num, char *string) {
    // Resolution sub-page rows: id in the reserved range maps to a catalog
    // entry's label (e.g. "1280x720 (16:9)"). s_resMenuCount is set by
    // GereResolutionMenu before the page is drawn.
    if (num >= MENU_ID_RESOLUTION_BASE &&
        num < MENU_ID_RESOLUTION_BASE + s_resMenuCount) {
        CopyUtf8ToCp850(string, 256, s_resMenuEntries[num - MENU_ID_RESOLUTION_BASE].label);
        return;
    }

    switch (num) {
    case MENU_ID_SOUND_VOLUME:
        GetMultiText(11, string);
        break;

    case MENU_ID_CHOOSE_LANGUAGE:
        CopyUtf8ToCp850(string, 256, GetLocalizedMenuLabel(MENU_LABEL_CHOOSE_LANGUAGE));
        break;

    case MENU_ID_ADVANCED_OPTIONS:
        CopyUtf8ToCp850(string, 256, GetLocalizedMenuLabel(MENU_LABEL_ADVANCED_OPTIONS));
        break;

    case MENU_ID_CONTROLLER:
        CopyUtf8ToCp850(string, 256, GetLocalizedMenuLabel(MENU_LABEL_CONTROLLER));
        break;

    case MENU_ID_DISPLAY:
        CopyUtf8ToCp850(string, 256, GetLocalizedMenuLabel(MENU_LABEL_DISPLAY));
        break;

    case MENU_ID_RESOLUTION: {
        char value[64];
        Display_FormatCurrentLabel(value, sizeof value);
        FormatUtf8ToCp850(string, 256,
                          GetLocalizedMenuLabel(MENU_LABEL_RESOLUTION), value);
        break;
    }

    case MENU_ID_GAMEPAD_CONFIG:
        CopyUtf8ToCp850(string, 256, GetLocalizedMenuLabel(MENU_LABEL_GAME_CONTROLLER));
        break;

    case MENU_ID_TEXT_LANGUAGE:
        FormatUtf8ToCp850(string, 256, GetLocalizedMenuLabel(MENU_LABEL_TEXT_LANGUAGE), GetLanguageName(Language));
        break;

    case MENU_ID_VOICE_LANGUAGE:
#ifdef CDROM
        FormatUtf8ToCp850(string, 256, GetLocalizedMenuLabel(MENU_LABEL_VOICE_LANGUAGE),
                          VoicesChosenNone() ? GetLocalizedMenuLabel(MENU_LABEL_NONE) : GetLanguageName(LanguageCD));
#else
        string[0] = 0;
#endif
        break;

    case MENU_ID_STEREO_CHANNELS:
        GetMultiText(12 + ReverseStereo, string);
        break;

    case MENU_ID_MOVIE_CAMERA:
        GetMultiText(46 + AllCameras, string);
        break;

    case MENU_ID_VIDEO_SIZE:
        CopyUtf8ToCp850(string, 256,
                        GetLocalizedMenuLabel(VideoFullScreen ? MENU_LABEL_MOVIE_FIT
                                                              : MENU_LABEL_MOVIE_ORIGINAL));
        break;

    case MENU_ID_DISPLAY_FULLSCREEN:
        CopyUtf8ToCp850(string, 256, GetLocalizedMenuLabel(DisplayFullScreen ? MENU_LABEL_DISPLAY_FULLSCREEN : MENU_LABEL_DISPLAY_WINDOWED));
        break;

    case MENU_ID_DISPLAY_VSYNC:
        CopyUtf8ToCp850(string, 256, GetLocalizedMenuLabel(DisplayVSync ? MENU_LABEL_VSYNC_ON : MENU_LABEL_VSYNC_OFF));
        break;

    case MENU_ID_TEXTURE_FILTER: {
        const S32 v = RenderRowValue(num);
        CopyUtf8ToCp850(string, 256,
                        GetLocalizedMenuLabel(v == POLY_TEX_FILTER_BILINEAR     ? MENU_LABEL_TEXFILTER_BILINEAR
                                              : v == POLY_TEX_FILTER_HORIZONTAL ? MENU_LABEL_TEXFILTER_HORIZONTAL
                                                                                : MENU_LABEL_TEXFILTER_OFF));
        break;
    }

    case MENU_ID_DITHER_SHADING:
        CopyUtf8ToCp850(string, 256,
                        GetLocalizedMenuLabel(RenderRowValue(num) ? MENU_LABEL_DITHER_ON : MENU_LABEL_DITHER_OFF));
        break;

    case MENU_ID_PRESENT_FILTER: {
        const S32 v = RenderRowValue(num);
        CopyUtf8ToCp850(string, 256,
                        GetLocalizedMenuLabel(v == PLATFORM_FILTER_PIXELART ? MENU_LABEL_PRESENT_PIXELART
                                              : v == PLATFORM_FILTER_LINEAR ? MENU_LABEL_PRESENT_LINEAR
                                                                            : MENU_LABEL_PRESENT_NEAREST));
        break;
    }

    case MENU_ID_FOLLOW_CAMERA:
        CopyUtf8ToCp850(string, 256, GetLocalizedMenuLabel(FollowCamera ? MENU_LABEL_OUTDOORS_AUTO : MENU_LABEL_OUTDOORS_ORIGINAL));
        break;

    case MENU_ID_CAMERA_INTERIOR:
        CopyUtf8ToCp850(string, 256, GetLocalizedMenuLabel(FollowCamInterior ? MENU_LABEL_INDOORS_AUTO : MENU_LABEL_INDOORS_ORIGINAL));
        break;

    case MENU_ID_CAMERA_PLACE: {
        static const enum MenuLocalizedLabel places[] = {MENU_LABEL_PLACE_MIDDLE, MENU_LABEL_PLACE_TOP_LEFT, MENU_LABEL_PLACE_TOP_RIGHT,
                                                         MENU_LABEL_PLACE_BOTTOM_LEFT, MENU_LABEL_PLACE_BOTTOM_RIGHT};
        FormatUtf8ToCp850(string, 256, GetLocalizedMenuLabel(MENU_LABEL_INDOORS_VIEW_AT),
                          GetLocalizedMenuLabel(places[FollowCamInteriorLook]));
        break;
    }

    case MENU_ID_CAMERA:
        CopyUtf8ToCp850(string, 256, GetLocalizedMenuLabel(MENU_LABEL_CAMERA));
        break;

    case MENU_ID_DISPLAY_TEXT:
        GetMultiText(16 + FlagDisplayText, string);
        break;

    case MENU_ID_MENU_SYSTEM:
        FormatUtf8ToCp850(string, 256, GetLocalizedMenuLabel(MENU_LABEL_MENU_SYSTEM_ROW),
                          MenuSystemChoice == MENU_SYSTEM_LBA2CC ? "lba2cc" : GetLocalizedMenuLabel(MENU_LABEL_ORIGINAL));
        break;

    case MENU_ID_MORE_OPTIONS:
        CopyUtf8ToCp850(string, 256, GetLocalizedMenuLabel(MENU_LABEL_MORE_OPTIONS));
        break;

    case MENU_ID_GENERAL_VOLUME:
        GetMultiText(23, string);
        break;

    default:
        GetMultiText(num, string);
        break;
    }
}

static void CycleTextLanguage(S32 step) {
    StepTextLanguage(step);
}

// Switch to a resolution chosen in a menu: live via Res_Switch, persisted to
// lba2.cfg, and what the switch cleared put back. No keep/revert dialog: the
// catalog only offers modes that fit the current display, "resolution" here is
// the internal render-framebuffer size (always scaled to the existing window,
// never an OS display-mode change that could black out the screen), and the
// open list is itself the escape hatch: the player can immediately pick another
// mode or 640x480. The revert dialog also needs a live scene to repaint over,
// which the boot main menu doesn't have. See GereResolutionMenu.
//
// TRUE when the screen changed. Log and Screen then hold the menu's backdrop,
// not yet shaded, and the plasma bar is rebuilt; the menu that asked draws the
// rest (ApplyResolutionChoice for today's, the new menu's next frame for its).
static S32 SwitchResolution(U32 w, U32 h) {
    if (w == ModeDesiredX && h == ModeDesiredY)
        return FALSE;

    if (!Res_Switch(w, h))
        return FALSE;

    // Persist immediately so the next launch boots at the chosen
    // resolution. Mirrors the Phase 0 keep/revert "Keep" path.
    WriteConfigFile();

    // Res_Switch tears down Log/Screen and the cube reload inside
    // it may have clobbered SkySeaTexture (where the plasma fire
    // bar lives), so the next menu redraw would show the row on
    // bare black with a stale plasma highlight.
    //
    // Two backdrops depending on context:
    //   FlagShadeMenu TRUE  → in-game (player opened Options via
    //     ESC). Repaint the live 3D scene the same way the
    //     keep/revert dialog does (RES_SWITCH.CPP:472-482). It
    //     presents that frame too, unshaded, as the dialog's does.
    //   FlagShadeMenu FALSE → boot main menu (player is at the
    //     Resume / New / Load screen). The right background is
    //     the PCR_MENU stretched PCX image, not the default cube
    //     AffScene would paint (which would be Twinsen's house —
    //     wrong context for the boot menu). Reload the BG using
    //     the same Image_LoadStretched MainGameMenu uses.
    BoxReset();
    BoxStaticAdd(0, 0, (S32)ModeDesiredX - 1, (S32)ModeDesiredY - 1);
    /* After the title reel FlagShadeMenu is still TRUE, with the picture up. */
    const S32 overScene = FlagShadeMenu && !s_titleBehind;
    if (overScene) {
        AffScene(AFF_ALL_FLIP);
    } else {
        char tmpFilePathScreen[ADELINE_MAX_PATH];
        GetResPath(tmpFilePathScreen, ADELINE_MAX_PATH, SCREEN_HQR_NAME);
        Image_LoadStretched(tmpFilePathScreen, Screen, PCR_MENU);
        CopyScreen(Screen, Log);
    }
    BackupScreen(TRUE);
    /* The repaint started a new view of the scene: the menu goes over a copy
       of it, as on opening (OptionsMenu). It replaces the menu's copy of the
       old view: the menu ends one copy on leaving, not two. */
    if (overScene) {
        GpuRenderer_FlattenEnd(Log, Screen, (U32)ModeDesiredX, (U32)ModeDesiredY);
        GpuRenderer_FlattenScene(Log, Screen, (U32)ModeDesiredX, (U32)ModeDesiredY);
    }
    InitPlasmaMenu();
    return TRUE;
}

// A resolution chosen from today's sub-page: switched, then the backdrop shaded
// so the menu items pop over the dimmed scene (the boot menu doesn't darken its
// own), and presented whole.
static void ApplyResolutionChoice(U32 w, U32 h) {
    if (!SwitchResolution(w, h))
        return;
    if (FlagShadeMenu) {
        ShadeBoxBlk(0, 0, (S32)ModeDesiredX - 1,
                    (S32)ModeDesiredY - 1, SCREEN_SHADE_LVL);
    }
    BoxStaticFullflip();
}

/* The new menu's Resolution row: the next size in the list (dir > 0) or the one before, round
   the ends, switched to at once as a choice on the sub-page is. The new menu draws its page
   over the backdrop itself, so nothing is shaded or presented here. A size off the list, set
   from the console or the command line, sits between the sizes nearest it by area: Right goes
   to the smallest one larger, Left to the largest one smaller, and past the ends round to the
   list's other end. TRUE when the screen changed. */
S32 GameMenu_StepResolution(S32 dir) {
    DisplayEntry entries[DISPLAY_MENU_MAX_ENTRIES];
    const S32 count = Display_BuildEntries(entries);
    S32 next = -1;

    if (count <= 0 || dir == 0)
        return FALSE;
    const S32 at = Display_FindCurrentEntry(entries, count);
    if (at >= 0) {
        next = ((at + dir) % count + count) % count;
    } else {
        // Nearest by area, not by place: the list runs by height, and on a tall display its
        // rungs can be narrower than the 640x480 anchor before them.
        const U32 base = ModeDesiredX * ModeDesiredY;
        for (S32 i = 0; i < count; i++) {
            const U32 area = entries[i].w * entries[i].h;
            const U32 best = next >= 0 ? entries[next].w * entries[next].h : 0;
            if (dir > 0 ? (area > base && (next < 0 || area < best))
                        : (area < base && (next < 0 || area > best)))
                next = i;
        }
        if (next < 0)
            next = dir > 0 ? 0 : count - 1;
    }
    return SwitchResolution(entries[next].w, entries[next].h);
}

/* The Fullscreen and Vsync rows, this menu's and the new one's. */
void GameMenu_ToggleFullscreen(void) {
    DisplayFullScreen ^= 1;
    SetWindowFullscreen(DisplayFullScreen != FALSE);
}

S32 GameMenu_VSync(void) {
    return DisplayVSync;
}

void GameMenu_ToggleVSync(void) {
    DisplayVSync ^= 1;
    ConfigFile_MarkVSyncSetThisRun();
    Window_SetVSync(DisplayVSync);
}

#ifdef CDROM
// The languages this copy has voices for, then None (MESSAGE.CPP StepVoiceLanguage).
static void CycleVoiceLanguage(S32 step) {
    StepVoiceLanguage(step);
}
#endif

/*══════════════════════════════════════════════════════════════════════════*
 *══════════════════════════════════════════════════════════════════════════*/
/*──────────────────────────────────────────────────────────────────────────*/

void Init3DView(void) {
    // Iso projection centre = framebuffer centre - 9px horizontal shim. The -9 is
    // an iso-grid offset that pairs with Map2Screen's -32 origin shim (see
    // GRILLE.CPP::Map2Screen) — the two iso sites must move together to keep
    // interior scene composition coherent. Routing through ModeDesiredX/Y so
    // iso scenes stay centred at any render-space size; at 640x480 this is the
    // original (311, 240). See docs/WIDESCREEN.md Phase 2.
    // Plus the interior follow's whole-pixel pan (zero with it off), so a menu
    // that restores the view through here does not drop it.
    //
    // THE INTERIOR VIEW'S SCALE (ISOVIEW.H). Bricks and objects are placed by two
    // projectors that pivot at different points: the brick lattice at Map2Screen's
    // (-32, -14), the objects at this centre, (-9, 0) plus LongProjectPointIso's +1,
    // 23 pixels right of and 15 below the brick pivot. A scale grows every offset
    // from a pivot, so that gap has to grow with it, or the hero stands off his
    // tile by 23 pixels per step of scale. At ISO_SCALE_ONE this is (-9, 0).
    SetIsoScale(IsoView_ScaleNow());
    FollowCamIsoCentre((S32)ModeDesiredX / 2 - 32 + ISO_PX(23), (S32)ModeDesiredY / 2 - 15 + ISO_PX(15));
    SetPosCamera(0, 0, 0);
    SetAngleCamera(0, 0, 0);
    SetLightVector(AlphaLight, BetaLight, 0);
}

/*──────────────────────────────────────────────────────────────────────────*/
/* ISOVIEW.H. A gfx_iso_view change sets the interior view again here, from
   MainLoop, and redraws the room on it; so does anything else that changes the
   scale the view should have, such as GpuScene or the renderer switched on or
   off, which IsoView_ScaleNow answers. An exterior reads it on the next
   interior. */
void IsoView_ApplyPending(void) {
    S32 pending = IsoView_TakePending();

    if (CubeMode != CUBE_INTERIEUR OR PtrInit3DView == NULL)
        return;
    if (!pending AND IsoView_ScaleNow() == IsoScale)
        return;
    PtrInit3DView();
    /* Init3DView puts the iso camera at the origin: put it back on the
       hero, as RES_SWITCH.CPP does after the same call. */
    CameraCenter(0);
    FirstTime = AFF_ALL_FLIP;
}

/*──────────────────────────────────────────────────────────────────────────*/
void Init3DGame() {
    Init3DView();

    // Initialise les pointeurs de fonctions
    PtrReajustPos = ReajustPos;
    PtrGetShadow = GetShadow;
    PtrDoAnim = DoAnim;
    PtrInitGrille = InitGrille;
    PtrWorldColBrick = WorldColBrick;
    PtrFullWorldColBrick = FullWorldColBrick;
    PtrWorldColBrickVisible = WorldColBrickVisible;
    PtrProjectShadow = ProjectShadow;
    PtrReajustPosExtra = ReajustPosExtra;
    PtrInit3DView = Init3DView;
}

/*──────────────────────────────────────────────────────────────────────────*/
void SetDetailLevel(void) {
    S32 oldmaxpolysea = MaxPolySea;
    U8 olddrawhorizon = FlagDrawHorizon;

    switch (DetailLevel) {
    case 0:                      // machine bof !!!!!!!!
        MaxPolySea = 0;          // Pas d'eau animée
        Shadow = 1;              // Pas d'ombres sur extras
        RainEnable = FALSE;      // Pas d'affichage de pluie
        FlagDrawHorizon = FALSE; // Pas D'affichage des cubes autour
        break;

    case 1:                     // 486 ?
        MaxPolySea = 0;         // Pas d'eau animée
        Shadow = 2;             // pas d'ombres sur impacts
        RainEnable = FALSE;     // Pas d'affichage de pluie
        FlagDrawHorizon = TRUE; // Affichage des cubes autour
        break;

    case 2:                     // Pentium de base ?
        MaxPolySea = 0;         // Pas d'eau animée
        Shadow = 3;             // full shadows
        RainEnable = TRUE;      // Affichage de la pluie
        FlagDrawHorizon = TRUE; // Affichage des cubes autour
        break;

    default: // machine de folie !!!!!
        if (PtrPolySea)
            MaxPolySea = MAX_POLY_SEA;
        Shadow = 3;             // full shadows
        RainEnable = TRUE;      // Affichage de la pluie
        FlagDrawHorizon = TRUE; // Affichage des cubes autour
        break;
    }

    if (FlagDrawHorizon != olddrawhorizon OR MaxPolySea != oldmaxpolysea) {
        FirstTime = AFF_ALL_FLIP;
    }
}

//──────────────────────────────────────────────────────────────────────────
void InitMenuIncrustText(const char *text, S32 sprite, S32 time) {
    ManageTime();
    MenuIncrustText = text;
    MenuIncrustTimer = TimerRefHR + time * 1000; // end message timer in s
    MenuIncrustSprite = sprite;
}

// Plasma colour banks: SelectPlasmaBank(n) ramps the fire bar through palette
// indices n*16+0..10. 12 is the blue/cyan cursor highlight, 4 the red volume
// slider, 8 a green band used to mark the active value distinct from the cursor
// (see GereResolutionMenu). Palette rows verified against the menu palette.
#define PLASMA_BANK_CURSOR 12
#define PLASMA_BANK_SLIDER 4
#define PLASMA_BANK_GREEN 8

//──────────────────────────────────────────────────────────────────────────
void DrawFireBar(S32 xmin, S32 ymin, S32 xmax, S32 ymax, S32 coul) {
    Struc_Point TabPoint[4];

    TabPoint[0].Pt_XE = (S16)xmin;
    TabPoint[0].Pt_YE = (S16)ymin;
    TabPoint[0].Pt_MapU = (U16)0;
    TabPoint[0].Pt_MapV = (U16)0;

    TabPoint[1].Pt_XE = (S16)xmin;
    TabPoint[1].Pt_YE = (S16)ymax;
    TabPoint[1].Pt_MapU = (U16)0; //(16<<8);
    TabPoint[1].Pt_MapV = (U16)((63 << 8) + 250);

    TabPoint[2].Pt_XE = (S16)xmax;
    TabPoint[2].Pt_YE = (S16)ymax;
    TabPoint[2].Pt_MapU = (U16)(2 * ((63 << 8) + 250)); //(16<<8);
    TabPoint[2].Pt_MapV = (U16)((63 << 8) + 250);

    TabPoint[3].Pt_XE = (S16)xmax;
    TabPoint[3].Pt_YE = (S16)ymin;
    TabPoint[3].Pt_MapU = (U16)(2 * ((63 << 8) + 250));
    TabPoint[3].Pt_MapV = (U16)0;

    RepMask = 0x3f3f; // repmask x=32 y=32

    switch (coul) {
    case FIRE_SELECT_MENU:
    case FIRE_INPUT_NAME:
        SelectPlasmaBank(PLASMA_BANK_CURSOR);
        break;

    case FIRE_SLIDER_MENU:
        SelectPlasmaBank(PLASMA_BANK_SLIDER);
        break;

    case FIRE_CURRENT_MENU:
        SelectPlasmaBank(PLASMA_BANK_GREEN);
        break;
    }

    DoTextureAnimation();

    FixePlasmaPtrMap();

    Fill_Poly(POLY_TEXTURE, 0, 4, TabPoint);
}

/*══════════════════════════════════════════════════════════════════════════*/
/*══════════════════════════════════════════════════════════════════════════*
             ██▀▀▀ █▀▀▀█ █   █ █▀▀▀▀       █     █▀▀▀█ █▀▀▀█ █▀▀▀▄
             ▀▀▀▀█ ██▀▀█ ██ ▄▀ ██▀▀        ██    ██  █ ██▀▀█ ██  █
             ▀▀▀▀▀ ▀▀  ▀ ▀▀▀   ▀▀▀▀▀ ▀▀▀▀▀ ▀▀▀▀▀ ▀▀▀▀▀ ▀▀  ▀ ▀▀▀▀
 *══════════════════════════════════════════════════════════════════════════*/
/*──────────────────────────────────────────────────────────────────────────*/

int my_sort_function(const void *a, const void *b) {
    return (strcasecmp(*(char **)a, *(char **)b));
}

/*──────────────────────────────────────────────────────────────────────────*/

S32 PlayerGameList(char **ptrlistname, char *listname, S32 flagnew) {
    struct dirent *file;
    DIR *dir;
    char pathname[ADELINE_MAX_PATH];
    S32 nb = 0;
    char **startptrlist = ptrlistname;

    GetSavePath(pathname, ADELINE_MAX_PATH, NULL);
    dir = opendir(pathname);
    if (dir != NULL) {
        while ((file = readdir(dir)) != NULL) {
            if (ade_strcasestr(file->d_name, ".LBA") != NULL) {
                GetSavePath(pathname, ADELINE_MAX_PATH, file->d_name);

                struct stat st;
                stat(pathname, &st);
                if (S_ISREG(st.st_mode)) {
                    // On ne liste pas l'autosave ni la currentsave
                    // D'ailleurs ces sauvegardes pourraient avoir une autre
                    // extension que .LBA ce qui éviterait ce test !
                    if ((ade_strcasestr(pathname, AUTOSAVE_FILENAME) == NULL)
                            AND ade_strcasestr(pathname, CURRENTSAVE_FILENAME) == NULL) {
                        // BUG WORKAROUND!
                        // Take the path again because, for some reason, on Wine the call to
                        //   stat() changes the disk letter on the path
                        //   passed (even parameter being a constant). Possibly a Bug on
                        //   WINE or/and MinGW libraries used.
                        GetSavePath(pathname, ADELINE_MAX_PATH, file->d_name);
                        // A file that is no save (empty, cut short) is not listed.
                        if (nb < (S32)MAX_PLAYER AND ReadSaveName(pathname, listname)) {
                            *ptrlistname++ = listname;
                            listname += strlen(listname) + 1;
                            nb++;
                        }
                    }
                }
            }
        }
        closedir(dir);
    }

    qsort((void *)startptrlist, nb, sizeof(char *), my_sort_function);

    GetSavePath(pathname, ADELINE_MAX_PATH, AUTOSAVE_FILENAME);
    if (!flagnew AND nb < MAX_PLAYER AND ExistsFileOrDir(pathname)) {
        strcpy(GamePathname, pathname);
        if (LoadGamePlayerName()) {
            *ptrlistname = listname;
            strcpy(listname, PlayerName);
            nb++;
        }
    }

    return nb;
}

/*──────────────────────────────────────────────────────────────────────────*/
#ifdef DEBUG_TOOLS
S32 BugGameList(char **ptrlistname, char *listname) {
    struct dirent *file;
    DIR *dir;
    char pathname[ADELINE_MAX_PATH];
    S32 nb = 0;
    char **startptrlist = ptrlistname;

    GetBugPath(pathname, ADELINE_MAX_PATH, NULL);
    dir = opendir(pathname);
    if (dir != NULL) {
        while ((file = readdir(dir)) != NULL) {
            if (ade_strcasestr(file->d_name, ".LBA") != NULL) {
                GetBugPath(pathname, ADELINE_MAX_PATH, file->d_name);

                struct stat st;
                stat(pathname, &st);
                if (S_ISREG(st.st_mode)) {
                    GetBugPath(pathname, ADELINE_MAX_PATH, file->d_name);
                    // A file that is no save (empty, cut short) is not listed.
                    if (nb < (S32)MAX_PLAYER AND ReadSaveName(pathname, listname)) {
                        *ptrlistname++ = listname;
                        listname += strlen(listname) + 1;
                        nb++;
                    }
                }
            }
        }
        closedir(dir);
    }

    qsort((void *)startptrlist, nb, sizeof(char *), my_sort_function);

    return nb;
}

S32 FindBugFile(const char *bugname) {
    struct dirent *file;
    DIR *dir;
    char pathname[ADELINE_MAX_PATH];
    char playername[MAX_SIZE_PLAYER_NAME + 1];

    GetBugPath(pathname, ADELINE_MAX_PATH, NULL);
    dir = opendir(pathname);
    if (dir != NULL) {
        while ((file = readdir(dir)) != NULL) {
            if (ade_strcasestr(file->d_name, ".LBA") != NULL) {
                GetBugPath(pathname, ADELINE_MAX_PATH, file->d_name);

                struct stat st;
                stat(pathname, &st);
                if (S_ISREG(st.st_mode)) {
                    if (ReadSaveName(pathname, playername) AND !strcasecmp(playername, bugname)) {
                        strcpy(GamePathname, pathname);
                        return TRUE;
                    }
                }
            }
        }
        closedir(dir);
    }

    return FALSE;
}
#endif

/*──────────────────────────────────────────────────────────────────────────*/

S32 FindPlayerFile() {
    struct dirent *file;
    DIR *dir;
    char pathname[ADELINE_MAX_PATH];
    char playername[MAX_SIZE_PLAYER_NAME + 1];

    GetSavePath(pathname, ADELINE_MAX_PATH, NULL);
    dir = opendir(pathname);
    if (dir != NULL) {
        while ((file = readdir(dir)) != NULL) {
            if (ade_strcasestr(file->d_name, ".LBA") != NULL) {
                GetSavePath(pathname, ADELINE_MAX_PATH, file->d_name);

                struct stat st;
                stat(pathname, &st);
                if (S_ISREG(st.st_mode)) {
                    if (ReadSaveName(pathname, playername) AND !strcasecmp(PlayerName, playername)) {
                        strcpy(GamePathname, pathname);
                        closedir(dir);
                        return TRUE;
                    }
                }
            }
        }
        closedir(dir);
    }

    GetSavePath(pathname, ADELINE_MAX_PATH, AUTOSAVE_FILENAME);
    if (ExistsFileOrDir(pathname)) {
        strcpy(playername, PlayerName);

        strcpy(GamePathname, pathname);

        if (LoadGamePlayerName() AND !strcasecmp(PlayerName, playername)) {
            strcpy(PlayerName, playername);
            return TRUE;
        }

        strcpy(PlayerName, playername);
    }

    return FALSE;
}

/*══════════════════════════════════════════════════════════════════════════*
           █    ██▄ █ █▀▀▀█ █   █ ▀▀█▀▀       ██▄ █ █▀▀▀█ █▄ ▄█ █▀▀▀▀
           ██   ██▀██ ██▀▀▀ ██  █   ██        ██▀██ ██▀▀█ ██▀ █ ██▀▀
           ▀▀   ▀▀  ▀ ▀▀    ▀▀▀▀▀   ▀▀  ▀▀▀▀▀ ▀▀  ▀ ▀▀  ▀ ▀▀  ▀ ▀▀▀▀▀
 *══════════════════════════════════════════════════════════════════════════*/
/*──────────────────────────────────────────────────────────────────────────*/

/*──────────────────────────────────────────────────────────────────────────*/

#define DrawCursor(cx) AffGraph(0, (cx) + 4, CursorY, HQR_Get(HQRPtrSprite, 9));

// Forward refs to marquee state defined below (DrawOneChoice's neighbourhood,
// ~line 1925). Reused here so the save-slot list can scroll overflowing names.
extern S32 WayChoice;
extern S32 DeltaChoice;
extern MOVE MoveChoice;
extern void InitShakeChoice(void);

void DrawOneString(S32 x, S32 y, char *playername, S32 draw) {
    S32 x0, y0, x1, y1;
    S32 dx;
    S32 cursorx = CursorX;
    S32 cursordx = 0, cursordy;

    x0 = x - LargeurMenu / 2;
    x1 = x + LargeurMenu / 2;

    y0 = y - HAUTEUR_STANDARD / 2;
    y1 = y + HAUTEUR_STANDARD / 2;

    draw &= 0x0F;

    // fond

    BackupAngles(x0, y0, x1, y1);

    if (draw == 0) {
        CopyBlock(x0, y0, x1, y1, Screen, x0, y0, Log);
        ShadeBoxBlk(x0, y0, x1, y1, MENU_SHADE_LVL);
    }
    if (draw == 1) {
        DrawFire(y0, FIRE_INPUT_NAME);
    }
    if (draw == 2) {
        Box(x0, y0, x1, y1, 91);
    }

    // cadre
    DrawCadre(x0, y0, x1, y1, ALL_ANGLES);

    RestoreAngles(x0, y0, x1, y1);

    // text — clipped to the box so long names (e.g. scene-aware gamepad
    // saves "Désert de la Feuille Blanche - 2026-05-17 14-30-00") cannot
    // bleed past the frame. If the text overflows the box: selected slot
    // (draw == 1) ping-pong-scrolls via WayChoice/DeltaChoice/MoveChoice,
    // mirroring DrawOneChoice (line ~2090); unselected slot is left-aligned
    // and visually truncated. Caller is responsible for InitShakeChoice()
    // on selection change so the scroll restarts from the left edge.
    ColorFont(CoulTextMenu);
    MemoClip();
    SetClip(x0 + 1, y0, x1 - 1, y1);
    dx = SizeFont(playername);
    if (draw == 1 AND NameFieldEditing)
        GetDxDyGraph(0, &cursordx, &cursordy, HQR_Get(HQRPtrSprite, 9));
    if (draw == 1 AND NameFieldEditing AND dx / 2 + cursordx > LargeurMenu / 2 - 4) {
        // Being edited, and the cursor after the centred name would reach the
        // frame: show the name's end, where typing and Backspace act, with the
        // cursor right after it, like any text field.
        Font(x1 - 4 - cursordx - dx, y - 18, playername);
        cursorx = x1 - 4 - cursordx - 4; // DrawCursor adds 4
    } else if (dx > LargeurMenu) {
        if (draw != 1) {
            Font(x0 + 8, y - 18, playername);
        } else {
            if (WayChoice == -1)
                DeltaChoice -= GetDeltaMove(&MoveChoice);
            else
                DeltaChoice += GetDeltaMove(&MoveChoice);
            if (DeltaChoice < LargeurMenu - dx - 8) {
                DeltaChoice = LargeurMenu - dx - 8;
                WayChoice = 1;
            }
            if (DeltaChoice > 8) {
                DeltaChoice = 8;
                WayChoice = -1;
            }
            Font(x0 + DeltaChoice, y - 18, playername);
        }
    } else {
        Font(x - dx / 2, y - 18, playername);
    }
    RestoreClip();

    if (CursorActif)
        DrawCursor(cursorx);

    // flip

    BoxStaticAdd(x0, y0, x1, y1);
}

/*──────────────────────────────────────────────────────────────────────────*/

void ClearOneString(S32 x, S32 y) {
    S32 x0, y0, x1, y1;

    x0 = x - LargeurMenu / 2;
    x1 = x + LargeurMenu / 2;

    y0 = y - HAUTEUR_STANDARD / 2;
    y1 = y + HAUTEUR_STANDARD / 2;

    // fond
    CopyBlock(x0, y0, x1, y1, Screen, x0, y0, Log);
    if (FlagShadeMenu)
        ShadeBoxBlk(x0, y0, x1, y1, SCREEN_SHADE_LVL);
    BoxStaticAdd(x0, y0, x1, y1);
    BoxUpdate();
}

/*──────────────────────────────────────────────────────────────────────────*/

void DrawSingleString(S32 x, S32 y, char *string) {
    S32 x0, y0, x1, y1;
    S32 sf;

    sf = SizeFont(string);

    x0 = x - sf / 2;
    x1 = x + sf / 2;

    y0 = y - HAUTEUR_STANDARD / 2;
    y1 = y + HAUTEUR_STANDARD / 2;

    // text
    ColorFont(BLACK);
    Font(x0 + 4, y - 18 + 4, string);
    ColorFont(CoulTextMenu);
    Font(x0, y - 18, string);

    // No flip, like DrawOneString: a page header goes up with the rows under
    // it, and flipping here showed the header alone over a bare backdrop for a
    // frame. Both callers flip once the page is composed.
    BoxStaticAdd(x0, y0, x1, y1);
}

/*──────────────────────────────────────────────────────────────────────────*/

void DrawCadreNewGame(void) {
    S32 num = 16; // Logo Americain
    S32 dx, dy;
    S32 x, y;
    U8 *ptr;

    switch (DistribVersion) {
    case UNKNOWN_VERSION:
    case EA_VERSION:
        num = 11;
        break;
    }

    ptr = (U8 *)HQR_Get(HQRPtrSprite, num);

    GetDxDyGraph(0, &dx, &dy, ptr);

    DrawCadreSave(SAVE_THUMB_X, SAVE_THUMB_Y);

    x = UI_CENTER_X - dx / 2;
    y = SAVE_THUMB_Y + (SCREEN_SAVE_HEIGHT) / 2 - dy / 2;

    AffGraph(0, x, y, ptr);
}

/*──────────────────────────────────────────────────────────────────────────*/
#define NB_GAME_CHOICE 5
// Save/load + name-entry slot list origin (also feeds the hit-test and the
// name-entry cursor). Authored on the 480-tall canvas; UI_VCENTER_OFS floats
// the list to the vertical middle on a taller framebuffer (no-op at 480).
#define Y_START_CHOICE (205 + UI_VCENTER_OFS)
#define GM_MENU_HALF_WIDTH_SAVE 275

static S32 GameMenuSaveListHitTest(U32 mx, U32 my, S32 nb, S32 start, S32 *outSel) {
    S32 n;
    S32 x0 = UI_CENTER_X - GM_MENU_HALF_WIDTH_SAVE;
    S32 x1 = UI_CENTER_X + GM_MENU_HALF_WIDTH_SAVE;

    for (n = 0; n < NB_GAME_CHOICE; n++) {
        S32 y;
        S32 y0;
        S32 y1;

        if (n + start >= nb)
            break;

        y = Y_START_CHOICE + 60 * n;
        y0 = y - HAUTEUR_STANDARD / 2;
        y1 = y + HAUTEUR_STANDARD / 2;
        if ((S32)mx >= x0 && (S32)mx <= x1 && (S32)my >= y0 && (S32)my <= y1) {
            *outSel = n + start;
            return 1;
        }
    }
    return 0;
}

// TODO(input): a pad or a touch overlay still cannot type a name. GetAscii reads
// the polled sample, so anything that writes Key reaches this screen, and a
// replayed recording and the control harness both do. Neither device does: the
// touch overlay writes TabKeys and leaves Key alone (ApplyVirtualKeys,
// TOUCH_INPUT.CPP), and a pad button lands in the joystick tail above
// TabKeys[256] rather than becoming a scancode at all. Two injectors writing the
// same array are not two injectors writing the same field. Until one of them
// does, both are routed past this function inside ChoosePlayerName: new-game slot
// gets a datetime stem, existing slot keeps its current name (overwrite). See the
// !LastInputWasKeyboard branch there.
S32 InputPlayerName(S32 choice, char *name) {
    char memoplayername[255];
    S32 flag = 1;
    S32 retval = FALSE;
    S32 akey;
    S32 memoasciimode = AsciiMode;
    S32 x = 0, y = 0;
    S32 len;
    S32 timeraff, timernoaff;

    AsciiMode = TRUE;
    while (GetAscii())
        ;

    strcpy(memoplayername, name);
    strcpy(PlayerName, name);

    FindPlayerFile();

    // pour pouvoir effacer une sauvegarde sous Windows si le joueur
    // change le nom de la sauvegarde
    if (strcasecmp(PlayerName, AUTOSAVE_NAME)        // on n'efface pas l'autosave !
        AND strcasecmp(PlayerName, CURRENTSAVE_NAME) // ni le currentsave !
        AND strcasecmp(PlayerName, "")
            AND(ade_strcasestr(GamePathname, AUTOSAVE_FILENAME) == NULL) // on n'efface pas l'autosave !
        AND(ade_strcasestr(GamePathname, CURRENTSAVE_FILENAME) == NULL)) // ni le currentsave !
    {
        strcpy(OldGamePathname, GamePathname);
    }

    len = strlen(PlayerName);

    // A slot's automatic name is wider than the field, so nothing could be
    // typed after it. Like a selected field, the first character typed
    // replaces it; Enter keeps it and Backspace edits it.
    S32 replaceOnType = IsDatetimeReservedShape(PlayerName);

    x = UI_CENTER_X;
    y = Y_START_CHOICE + choice * 60;

    ManageTime();
    timeraff = TimerRefHR + 20 * 20;
    CursorActif = TRUE;
    NameFieldEditing = TRUE;

    while (flag != -1) {
        /* The one screen that reads characters and never reaches MyGetInput, so the
           sample it reads has to be taken here. */
        ManageKeyboard();

        ManageTime();
        if (TimerRefHR < timeraff) {
            CursorX = x - 4;
            CursorY = y + 2;

            if (!len)
                CursorX -= 16;

            CursorActif = TRUE;
            timernoaff = TimerRefHR + 10 * 20;
        } else {
            if (TimerRefHR >= timernoaff) {
                timeraff = TimerRefHR + 20 * 20;
                CursorActif = TRUE;
                CursorX = x - 4;
                CursorY = y + 2;

                if (!len)
                    CursorX -= 16;
            } else
                CursorActif = FALSE;
        }

        DrawOneString(UI_CENTER_X, y, PlayerName, 1);
        BoxUpdate();

        if (flag == 1) {
            x = UI_CENTER_X + SizeFont(PlayerName) / 2;
            flag = 0;
        }

        do {
            akey = GetAscii();

            /* The illegal-filename set is a set of characters, so only ask it
               about keycodes that are one. A keycode carrying the scancode mask
               would be tested on the unrelated letter in its low byte. */
            if (A_IS_CHARACTER(akey) AND !IsValidChar(akey))
                akey = 0;

            switch (akey) {
            case A_ESC:
                strcpy(PlayerName, memoplayername);
                retval = FALSE;
                flag = -1;
                break;

            /* Retail treats keypad Enter as a universal confirm here: it commits
               the name whether or not the player has it bound to anything. */
            case A_RETURN:
            case A_NUMPAD_ENTER:
                if (IsDatetimeReservedShape(PlayerName) AND strcmp(PlayerName, memoplayername)) {
                    // Reserved shape: refuse and bounce back to the prior name.
                    // The slot's own automatic name, untouched, is taken: the
                    // caller names that save afresh.
                    PlayErrorSample();
                    strcpy(PlayerName, memoplayername);
                    len = strlen(PlayerName);
                    replaceOnType = IsDatetimeReservedShape(PlayerName);
                    flag = 1;
                } else if (strcmp(PlayerName, "")
                               AND((FindPlayerFile() == FALSE)
                                       OR(!strcmp(PlayerName, memoplayername)))) {
                    retval = TRUE;
                    flag = -1;
                } else {
                    PlayErrorSample();
                    strcpy(PlayerName, memoplayername);
                    len = strlen(PlayerName);
                    replaceOnType = IsDatetimeReservedShape(PlayerName);
                    flag = 1;
                }
                break;

            case A_LEFT:
            case A_BACKSPACE:
                replaceOnType = FALSE;
                if (len > 0) {
                    PlayerName[--len] = '\0';
                    flag = 1;
                }
                break;

            default:
                /* Only a character belongs in the name. A keycode standing for
                   any other key carries the scancode mask, and the low byte
                   under it is an unrelated letter (keypad Enter's is 'X', Up's
                   is 'R'), so such a key is dropped rather than truncated into
                   the field. */
                if (!A_IS_CHARACTER(akey))
                    break;

                if (replaceOnType AND akey >= 32 AND akey <= 122) {
                    replaceOnType = FALSE;
                    len = 0;
                    PlayerName[0] = '\0';
                    x = UI_CENTER_X;
                    flag = 1;
                }

                /* Max input cursor X = original 550 = centre(320) + 230 px. Keep the
                   same 230 px half-width at any resolution so the name-entry field
                   visible area stays at its authored 460 px width. */
                if (x < UI_CENTER_X + 230 AND akey >= 32 AND akey <= 122) {
                    PlayerName[len++] = (char)akey;
                    PlayerName[len] = '\0';
                    x = UI_CENTER_X + SizeFont(PlayerName) / 2;
                }
                break;
            }
            // end_switch
        } while (akey); // Tant que Buffer Clavier non vide
    }

    AsciiMode = memoasciimode;

    WaitNoInput();

    CursorActif = FALSE;
    NameFieldEditing = FALSE;

    return retval;
}

/*──────────────────────────────────────────────────────────────────────────*/
// The file for a save called `name`. The name is CP850 and lives inside the
// file; the file name is its portable ASCII stem (SaveFileStemFromName), since
// macOS refuses a name that is not UTF-8. With `unique`, a stem another save
// already uses gets " (2)", " (3)"... so two names that fold alike ("Ete",
// "\x90t\x82") never share a file; `own`, the file being renamed, may be kept.
static void BuildSavePath(char *path, const char *name, S32 unique, const char *own, S32 bug) {
    char stem[MAX_SIZE_PLAYER_NAME + 1];
    char file[ADELINE_MAX_PATH];
    S32 n;

    (void)bug; /* only read with DEBUG_TOOLS */
    SaveFileStemFromName(name, stem, sizeof stem);
    for (n = 1; n < 100; n++) {
        if (n == 1)
            snprintf(file, sizeof file, "%s.LBA", stem);
        else
            snprintf(file, sizeof file, "%s (%d).LBA", stem, (int)n);
#ifdef DEBUG_TOOLS
        if (bug)
            GetBugPath(path, ADELINE_MAX_PATH, file);
        else
#endif
            GetSavePath(path, ADELINE_MAX_PATH, file);
        if (!unique OR !ExistsFileOrDir(path) OR(own != NULL AND !ade_strcasecmp(path, own)))
            return;
    }
    // 99 saves on one stem: the last candidate is overwritten.
}

// The automatic name for a save made now: "<island> - <local datetime>", or the
// bare datetime when the island has no name. FALSE if the clock cannot be read.
static S32 MakeAutoSaveName(char *out) {
    char datetime[32];
    time_t now = time(NULL);
    struct tm *lt = localtime(&now);
    if (lt == NULL || strftime(datetime, sizeof datetime, "%Y-%m-%d %H-%M-%S", lt) != 19)
        return FALSE;

    // Island names live in text file 2 (gam); the menu has file 0 (sys)
    // loaded (MainGameMenu's InitDial(0) before DoGameMenu), so bracket the
    // lookup and restore sys after: the menu redraws assume sys is still
    // loaded. TabArrow is loaded from HOLO.HQR at startup (InitHoloMap); the
    // Mess > 0 guard skips an entry with no name, so message 0 (a real but
    // unrelated entry in some banks) is never queried.
    char islandName[256];
    islandName[0] = '\0';
    if (Island >= 0 && Island < MAX_ISLAND && TabArrow[Island].Mess > 0) {
        InitDial(2);
        if (GetMultiText(TabArrow[Island].Mess, islandName) != NULL) {
            // Holomap data ships with a trailing '.' ("Citadel Island.").
            size_t ilen = strlen(islandName);
            if (ilen > 0 && islandName[ilen - 1] == '.')
                islandName[ilen - 1] = '\0';
        }
        InitDial(0);
    }
    if (islandName[0]) {
        // %.60s bounds the result (60 + 3 + 19 = 82 chars, under
        // MAX_SIZE_PLAYER_NAME = 100); the longest retail island name is 29.
        snprintf(out, MAX_SIZE_PLAYER_NAME + 1, "%.60s - %.19s", islandName, datetime);
    } else {
        strncpy(out, datetime, MAX_SIZE_PLAYER_NAME);
        out[MAX_SIZE_PLAYER_NAME] = '\0';
    }
    return TRUE;
}

// Overwriting a save with an automatic name: the name says where and when the
// save was made, so it is made afresh, and the old file goes once the new one
// is written (FinishSaveRename). A typed name is the player's and stays. If
// the fresh name already belongs to another save (one made in the same
// second), the slot keeps its old name rather than take that save's file.
// Sets PlayerName and GamePathname for SaveGame; `oldpath` is the slot's file.
static void RefreshAutoSaveName(const char *oldpath) {
    char oldname[MAX_SIZE_PLAYER_NAME + 1];
    char fresh[MAX_SIZE_PLAYER_NAME + 1];

    strcpy(oldname, PlayerName);
    if (MakeAutoSaveName(fresh) AND strcasecmp(fresh, oldname)) {
        strcpy(PlayerName, fresh);
        if (!FindPlayerFile()) {
            BuildSavePath(GamePathname, PlayerName, TRUE, oldpath, FALSE);
            strcpy(OldGamePathname, oldpath);
            return;
        }
        strcpy(PlayerName, oldname);
    }
    strcpy(GamePathname, oldpath);
    OldGamePathname[0] = '\0';
}

/*──────────────────────────────────────────────────────────────────────────*/
#define TEMPO_SCREEN_SAVE 110
#define TEMPO_REPEAT_KEY 150

S32 ChoosePlayerName(S32 mess, S32 flagflip, S32 flagnew) {
    S32 flag = 3;
    char *listplayername;
    char **ptrlist;
    S32 n, nb;
    S32 start = 0;
    S32 select = 0;
    S32 ys = Y_START_CHOICE;
    S32 retval = 0;
    char string[256];
    U8 *ptr;
    S32 timerzoom;
    S32 timeranotherkey;
    S32 timerdraw = 1;
    U32 draw = 1;
    U32 newcube = NewCube;
    S32 save_press = -1;
    S32 save_prev_click = 0;
    S32 mouse_fire = 0;
    char memoplayername[MAX_SIZE_PLAYER_NAME + 1];
#ifdef DEBUG_TOOLS
    S32 isBugMode = FALSE;
#endif

    strcpy(OldGamePathname, "");

    strcpy(memoplayername, PlayerName);

    CopyScreen(Screen, Log);

    if (FlagShadeMenu)
        ShadeBoxBlk(0, 0, (S32)ModeDesiredX - 1, (S32)ModeDesiredY - 1, SCREEN_SHADE_LVL);

#ifdef DEBUG_TOOLS
    if (mess & 0x80000000) // chargement d'un bug
    {
        CoulText(LBAWHITE, 0);
        GraphPrintf(FALSE, 0, 460, "Chargement d'un bug...");
        isBugMode = TRUE;
    }

    if (mess & 0x40000000) // sauvegarde d'un bug
    {
        CoulText(LBAWHITE, 0);
        GraphPrintf(FALSE, 0, 460, "Sauvegarde d'un bug...");
        isBugMode = TRUE;
    }

    mess &= 0x3FFFFFFF;
#endif

    // Backdrop only: the list draws over it below and flips then. Flipping here
    // would put the bare plate on screen for a frame, which on the waves
    // background is a white flash of open sea. Same shape as GereVolumeMenu and
    // the other sub-pages.
    BoxStaticAdd(0, 0, (S32)ModeDesiredX - 1, (S32)ModeDesiredY - 1);
    if (FlagShadeMenu)
        PaletteSync(PtrPalNormal);

    //      listplayername = (char *)Malloc( MAX_PLAYER * (MAX_SIZE_PLAYER_NAME+1) ) ;
    //      ptrlist = (char**)Malloc( MAX_PLAYER * sizeof(char*) ) ;

    listplayername = (char *)BufSpeak;
    ptrlist = (char **)(BufSpeak + MAX_PLAYER * (MAX_SIZE_PLAYER_NAME + 1));

    /*      if( !listplayername OR !ptrlist )
        {
                TheEnd( NOT_ENOUGH_MEM, "Choose Player Name" ) ;
	}
*/

#ifdef DEBUG_TOOLS
    if (isBugMode)
        nb = BugGameList(ptrlist, listplayername);
    else
#endif
        nb = PlayerGameList(ptrlist, listplayername, flagnew);

    strcpy(PlayerName, memoplayername);

    if (!nb AND !flagnew)
        return FALSE;

    if (flagnew AND nb < MAX_PLAYER - 1) {
        ptrlist[nb] = NewGameTxt;
        nb++;
    } else
        flagnew = 0;

    if (strcmp(PlayerName, "")) {
        for (select = 0; select < nb - 1; select++) {
            if (!strcasecmp(PlayerName, ptrlist[select]))
                break;
        }

        while (select >= (start + NB_GAME_CHOICE)) {
            if (start < (nb - 1)) {
                start++;
            }
        }
    }

    if (flagnew AND select == nb - 1)
        timerzoom = TimerRefHR;
    else
        timerzoom = 0;

    InitDial(0);

    InitWaitNoKey();
    MenuInput_Suppress(MENU_INPUT_ALL);

    MenuMouseAcquire();
    save_press = -1;
    save_prev_click = 0;
    mouse_fire = 0;

    // Marquee state: starts left-aligned each time we enter the menu; reset
    // again on every selection change via the flag==1 redraw below.
    InitShakeChoice();

    while (MyKey != K_ESC AND !(Input & I_MENUS)) {
        ManageTime();

        if (flag == 3) {
            DrawSingleString(UI_CENTER_X, 25 + UI_VCENTER_OFS, (char *)GetMultiText(mess, string));
            flag = 1;
        }

        if (flag == 1) {
            // Reset marquee so the newly-selected slot starts scrolling
            // from the left edge — matches DrawGameMenu's pattern.
            InitShakeChoice();
            for (n = 0; n < NB_GAME_CHOICE; n++) {
                if (n + start >= nb)
                    break;

                draw = ((n + start) == select);

                if ((n + start) == select) {
                    ys = Y_START_CHOICE + 60 * n;
                }

                if (start > 0 AND n == 0)
                    draw |= ARROW_SG;
                else if ((start + NB_GAME_CHOICE < nb) AND(n == NB_GAME_CHOICE - 1))
                    draw |= ARROW_ID;

                DrawOneString(UI_CENTER_X, Y_START_CHOICE + 60 * n, ptrlist[n + start], draw);
            }

            draw = 1;

            if (start > 0 AND select == start)
                draw |= ARROW_SG;
            else if ((start + NB_GAME_CHOICE < nb) AND(select == start + NB_GAME_CHOICE - 1))
                draw |= ARROW_ID;

            /*                      while( Key )
                        {
                                DrawOneString( 320, ys, ptrlist[select], draw ) ;
                        }
*/
            timeranotherkey = TimerRefHR + TEMPO_REPEAT_KEY;
            Input = MyKey = 0;
            flag = 0;
        }

        // Per-frame: redraw the selected slot so the marquee scroll advances
        // on long names that don't fit the box (DrawOneString does the
        // overflow detection internally). The flag==1 path above only fires
        // on selection change; this keeps the animation alive in between.
        {
            S32 sn = select - start;
            if (sn >= 0 && sn < NB_GAME_CHOICE && (start + sn) < nb) {
                S32 sdraw = 1;
                if (start > 0 AND sn == 0)
                    sdraw |= ARROW_SG;
                else if ((start + NB_GAME_CHOICE < nb) AND(sn == NB_GAME_CHOICE - 1))
                    sdraw |= ARROW_ID;
                DrawOneString(UI_CENTER_X, Y_START_CHOICE + 60 * sn, ptrlist[select], sdraw);
            }
        }

        if (timerdraw /*AND TimerRefHR>=timerdraw*/) {
            strcpy(PlayerName, ptrlist[select]);

            if (!flagnew OR select < nb - 1) {
#ifdef DEBUG_TOOLS
                if (isBugMode)
                    FindBugFile(PlayerName);
                else
#endif
                    FindPlayerFile();
                ptr = LoadGameScreen();
                if (ptr)
                    DrawScreenSave(ptr, SAVE_THUMB_X, SAVE_THUMB_Y);
            } else // Nouvelle partie
            {
                //                                DrawCadreSave( 240, 50 ) ;
                //				DrawSingleString( 320, 105, "New" ) ;

                DrawCadreNewGame();
            }

            timerdraw = 0;
        }

        if (FlagMenuMouse && MenuMouse_GetRefCount() > 0) {
            MyGetMenuInput();
        } else if (TimerRefHR > timeranotherkey) {
            MyGetMenuInput();
        }

        /* This loop compares MyKey against the navigation cluster directly, so
           the keypad legend has to be resolved before any of those tests. Page
           Up/Down, Home, End and Delete have no Input action to arrive through,
           which would otherwise leave the list unreachable from a keyboard
           without a dedicated navigation block. */
        MyKey = MenuKey_NumpadToNav(MyKey);

        U32 navigation = TimerRefHR > timeranotherkey ? MenuInput_Get() : 0;

        if (FlagMenuMouse && MenuMouse_GetRefCount() > 0) {
            S32 hitSel = -1;
            S32 cur, leftDown, prevLeft, leftDownEdge, leftUpEdge, relSel;
            S32 wy;
            bool saveMoved;

            GameMenuMousePollFocus();
            saveMoved = MouseConsumeMotionFlag();
            cur = Click;
            leftDown = (cur & 1) != 0;
            prevLeft = (save_prev_click & 1) != 0;
            leftDownEdge = leftDown && !prevLeft;
            leftUpEdge = !leftDown && prevLeft;
            save_prev_click = cur;

            if (saveMoved && GameMenuSaveListHitTest(MouseX, MouseY, nb, start, &hitSel)) {
                if (!leftDown && save_press < 0 && hitSel != select) {
                    select = hitSel;
                    flag = 1;
                    if (flagnew AND select == nb - 1)
                        timerzoom = TimerRefHR;
                    else
                        timerzoom = 0;
                    timerdraw = TimerRefHR + TEMPO_SCREEN_SAVE;
                }
            }

            if (leftDownEdge && GameMenuSaveListHitTest(MouseX, MouseY, nb, start, &hitSel)) {
                save_press = hitSel;
                if (select != hitSel) {
                    select = hitSel;
                    flag = 1;
                    if (flagnew AND select == nb - 1)
                        timerzoom = TimerRefHR;
                    else
                        timerzoom = 0;
                    timerdraw = TimerRefHR + TEMPO_SCREEN_SAVE;
                }
            }

            if (leftDown && save_press >= 0) {
                if (select != save_press) {
                    select = save_press;
                    flag = 1;
                }
            }

            if (leftUpEdge && save_press >= 0) {
                relSel = -1;
                if (GameMenuSaveListHitTest(MouseX, MouseY, nb, start, &relSel) && relSel == save_press)
                    mouse_fire = 1;
                save_press = -1;
            }

            wy = ConsumeMouseWheelY();
            while (wy > 0) {
                if (select < (nb - 1)) {
                    select++;
                    if (select >= (start + NB_GAME_CHOICE)) {
                        if (start < (nb - 1)) {
                            start++;
                        }
                    } else {
                        DrawOneString(UI_CENTER_X, ys, ptrlist[select - 1], (draw & 0xFFFFFFFE));
                    }
                    flag = 1;

                    if (flagnew AND select == nb - 1)
                        timerzoom = TimerRefHR;
                    else
                        timerzoom = 0;
                    timerdraw = TimerRefHR + TEMPO_SCREEN_SAVE;
                }
                wy--;
            }
            while (wy < 0) {
                if (select > 0) {
                    select--;

                    if (select < start) {
                        start--;
                    } else {
                        DrawOneString(UI_CENTER_X, ys, ptrlist[select + 1], (draw & 0xFFFFFFFE));
                    }
                    flag = 1;
                    if (flagnew AND select == nb - 1)
                        timerzoom = TimerRefHR;
                    else
                        timerzoom = 0;
                    timerdraw = TimerRefHR + TEMPO_SCREEN_SAVE;
                }
                wy++;
            }
        }

        DrawOneString(UI_CENTER_X, ys, ptrlist[select], draw);
        BoxUpdate();

        if (navigation & MENU_INPUT_DOWN) {
            if (select < (nb - 1)) {
                select++;
                if (select >= (start + NB_GAME_CHOICE)) {
                    if (start < (nb - 1)) {
                        start++;
                    }
                } else {
                    DrawOneString(UI_CENTER_X, ys, ptrlist[select - 1], (draw & 0xFFFFFFFE));
                }
                flag = 1;

                if (flagnew AND select == nb - 1)
                    timerzoom = TimerRefHR;
                else
                    timerzoom = 0;
                timerdraw = TimerRefHR + TEMPO_SCREEN_SAVE;
            }
        }

        if (navigation & MENU_INPUT_UP) {
            if (select > 0) {
                select--;

                if (select < start) {
                    start--;
                } else {
                    DrawOneString(UI_CENTER_X, ys, ptrlist[select + 1], (draw & 0xFFFFFFFE));
                }
                flag = 1;
                if (flagnew AND select == nb - 1)
                    timerzoom = TimerRefHR;
                else
                    timerzoom = 0;
                timerdraw = TimerRefHR + TEMPO_SCREEN_SAVE;
            }
        }

        //              if( !Input )    // on s'assure qu'aucune des touches testées
        // ci-dessous ne fait partie des Inputs
        {
            if (MyKey == K_GRAY_PAGE_DOWN) {
                if (select < (nb - 1)) {
                    S32 oldselect = select;

                    select += NB_GAME_CHOICE;
                    if (select >= nb)
                        select = nb - 1;

                    if (select >= (start + NB_GAME_CHOICE)) {
                        start += NB_GAME_CHOICE;
                        if (start >= (nb - (NB_GAME_CHOICE - 1)))
                            start = nb - NB_GAME_CHOICE;
                    } else {
                        DrawOneString(UI_CENTER_X, ys, ptrlist[oldselect], (draw & 0xFFFFFFFE));
                    }
                    flag = 1;

                    if (flagnew AND select == nb - 1)
                        timerzoom = TimerRefHR;
                    else
                        timerzoom = 0;
                    timerdraw = TimerRefHR + TEMPO_SCREEN_SAVE;
                }
            }

            if (MyKey == K_GRAY_PAGE_UP) {
                if (select > 0) {
                    S32 oldselect = select;

                    select -= NB_GAME_CHOICE;
                    if (select < 0)
                        select = 0;

                    if (select < start) {
                        start = select;
                    } else {
                        DrawOneString(UI_CENTER_X, ys, ptrlist[oldselect], (draw & 0xFFFFFFFE));
                    }
                    flag = 1;
                    if (flagnew AND select == nb - 1)
                        timerzoom = TimerRefHR;
                    else
                        timerzoom = 0;
                    timerdraw = TimerRefHR + TEMPO_SCREEN_SAVE;
                }
            }

            if (MyKey == K_GRAY_HOME) {
                if (select > 0) {
                    S32 oldselect = select;

                    select = 0;

                    if (start == 0) {
                        DrawOneString(UI_CENTER_X, ys, ptrlist[oldselect], (draw & 0xFFFFFFFE));
                    } else
                        start = 0;

                    flag = 1;
                    if (flagnew AND select == nb - 1)
                        timerzoom = TimerRefHR;
                    else
                        timerzoom = 0;
                    timerdraw = TimerRefHR + TEMPO_SCREEN_SAVE;
                }
            }
        }

        if (MyKey == K_GRAY_END) {
            if (select < (nb - 1)) {
                S32 oldselect = select;

                select = nb - 1;

                if (start == (nb - NB_GAME_CHOICE)) {
                    DrawOneString(UI_CENTER_X, ys, ptrlist[oldselect], (draw & 0xFFFFFFFE));
                } else {
                    start = nb - NB_GAME_CHOICE;
                    if (start < 0)
                        start = 0;
                }

                flag = 1;
                if (flagnew AND select == nb - 1)
                    timerzoom = TimerRefHR;
                else
                    timerzoom = 0;
                timerdraw = TimerRefHR + TEMPO_SCREEN_SAVE;
            }
        }

        // Effacement d'une sauvegarde
        if (MyKey == K_D OR MyKey == K_BACKSPACE OR MyKey == K_GRAY_SUPPR) {
            CopyScreen(Screen, Log);
            if (FlagShadeMenu)
                ShadeBoxBlk(0, 0, (S32)ModeDesiredX - 1, (S32)ModeDesiredY - 1, SCREEN_SHADE_LVL);
            BoxStaticAdd(0, 0, (S32)ModeDesiredX - 1, (S32)ModeDesiredY - 1);

            if (DeleteSavedGame()) {
                if (nb > 1 AND select < nb - 1) {
                    memcpy(&ptrlist[select], &ptrlist[select + 1], ((nb - 1) - select) * sizeof(char *));
                }

                // recharge list player
                nb--;

                if (select >= nb) {
                    select = nb - 1;
                    if (select < 0)
                        select = 0;

                    if (select < start) {
                        start = select;
                        if (start < 0)
                            start = 0;
                    }
                }

                if (!nb)
                    break; // plus de sauvegarde
            }

            CopyScreen(Screen, Log);
            if (FlagShadeMenu)
                ShadeBoxBlk(0, 0, (S32)ModeDesiredX - 1, (S32)ModeDesiredY - 1, SCREEN_SHADE_LVL);
            BoxStaticAdd(0, 0, (S32)ModeDesiredX - 1, (S32)ModeDesiredY - 1);

            flag = 1; // redraw menu
            timerdraw = TimerRefHR + TEMPO_SCREEN_SAVE;
        }

        if (Input & I_FIRE OR MyKey == K_ENTER OR MyKey == K_NUMPAD_ENTER OR mouse_fire) {
            if (mouse_fire)
                mouse_fire = 0;
            if (timerdraw) {
                strcpy(PlayerName, ptrlist[select]);

                if (!flagnew OR select < nb - 1) {
#ifdef DEBUG_TOOLS
                    if (isBugMode)
                        FindBugFile(PlayerName);
                    else
#endif
                        FindPlayerFile();
                    ptr = LoadGameScreen();
                    if (ptr)
                        DrawScreenSave(ptr, SAVE_THUMB_X, SAVE_THUMB_Y);
                } else // Nouvelle partie
                {
                    //					DrawCadreSave( 240, 50 ) ;
                    //					DrawSingleString( 320, 105, "New" ) ;
                    DrawCadreNewGame();
                }

                timerdraw = 0;
            }

            if (flagnew) // Nouvelle partie
            {
                // The file the chosen slot was read from, or empty for the
                // New entry or a slot whose file was not found.
                char memoname[ADELINE_MAX_PATH];
#ifdef DEBUG_TOOLS
                const S32 bugPaths = isBugMode;
#else
                const S32 bugPaths = FALSE;
#endif

                memoname[0] = '\0';
                if (select == nb - 1)
                    strcpy(PlayerName, "");
                else {
                    S32 found;
#ifdef DEBUG_TOOLS
                    if (isBugMode)
                        found = FindBugFile(PlayerName);
                    else
#endif
                        found = FindPlayerFile();
                    if (found)
                        strcpy(memoname, GamePathname);
                }

                while (Input & I_FIRE OR MenuKey_NumpadToNav(MyKey) == K_ENTER)
                    MyGetMenuInput();

                // Non-keyboard routing: unless the last input was a physical
                // keyboard, the player has no practical way to type a name
                // (InputPlayerName is keyboard-only) — this covers gamepad,
                // touch, and mouse. Android TV is forced down this path too:
                // there is no text keyboard on a remote, and SDL's routing of
                // remote D-pad keys is device-dependent, so IsAndroidTVDevice()
                // makes the choice deterministic (it is a no-op stub off
                // Android, so desktop and phone are unaffected). The New entry
                // gets an automatic name; an existing slot with an automatic
                // name gets a fresh one (RefreshAutoSaveName); any other slot
                // keeps its name and is overwritten in place. Same-second
                // collision on the New entry overwrites silently — matches the
                // quick-save reflex chosen during design. The menu UI (slot
                // list + New Game entry) is identical to the keyboard flow;
                // only the text-entry step is bypassed.
                if (!LastInputWasKeyboard || IsAndroidTVDevice()) {
                    if (select == nb - 1) {
                        if (MakeAutoSaveName(PlayerName)) {
                            BuildSavePath(GamePathname, PlayerName, FALSE, NULL, bugPaths);
                            retval = 2;
                            break;
                        }
                        // strftime is effectively infallible on real time_t; if
                        // it does fail, fall through to the keyboard flow rather
                        // than write a garbage filename.
                    } else {
                        // Overwritten in the file it was read from, so a file
                        // named before names were made portable is not left
                        // beside a second copy.
                        if (memoname[0] AND !bugPaths AND IsDatetimeReservedShape(PlayerName))
                            RefreshAutoSaveName(memoname);
                        else if (memoname[0])
                            strcpy(GamePathname, memoname);
                        else
                            BuildSavePath(GamePathname, PlayerName, FALSE, NULL, bugPaths);
                        retval = 2;
                        break;
                    }
                }

                if (InputPlayerName(select - start, PlayerName)) {
                    // Enter on a slot's automatic name, untouched (the only way
                    // a name of that shape gets past InputPlayerName): renamed
                    // afresh, as without a keyboard.
                    if (memoname[0] AND !bugPaths AND IsDatetimeReservedShape(PlayerName))
                        RefreshAutoSaveName(memoname);
                    else
                        // A typed name is new to the list (InputPlayerName
                        // refuses one already there), but two names can share
                        // a file name stem, so take a free file. A rename may
                        // keep its own.
                        BuildSavePath(GamePathname, PlayerName, TRUE,
                                      memoname[0] ? memoname : NULL, bugPaths);
                    retval = 2;
                    break;
                } else {
                    while (Input & I_FIRE OR MenuKey_NumpadToNav(MyKey) == K_ENTER)
                        MyGetMenuInput();
                    if (select == nb - 1)
                        strcpy(PlayerName, NewGameTxt);
                    timerdraw = 1;
                    flag = 3; // Rafraichissement ecran
                }
            } else {
                // Refused here, while the game being played is still whole
                if (LoadGameCheck()) {
                    retval = 1;
                    break;
                }
                PlayErrorSample();
                while (Input & I_FIRE OR MenuKey_NumpadToNav(MyKey) == K_ENTER)
                    MyGetMenuInput();
            }
        }
    }

    MenuMouseRelease();

    if (Key == K_ESC OR Input & I_MENUS) {
        NewCube = newcube;
        strcpy(PlayerName, memoplayername);
    } else if (retval == 1) {
        strcpy(PlayerName, ptrlist[select]);
#ifdef DEBUG_TOOLS
        if (isBugMode)
            FindBugFile(PlayerName);
        else
#endif
            FindPlayerFile();

        for (n = 0; n < NB_GAME_CHOICE; n++) {
            if ((n + start) != select) {
                ClearOneString(UI_CENTER_X, Y_START_CHOICE + 60 * n);
            }
        }
    }

    //      Free( ptrlist ) ;
    //      Free( listplayername ) ;

    if (flagflip) {
        CopyScreen(Screen, Log);
        if (FlagShadeMenu)
            ShadeBoxBlk(0, 0, (S32)ModeDesiredX - 1, (S32)ModeDesiredY - 1, SCREEN_SHADE_LVL);
        BoxStaticFullflip();
    }

    SelectPlayer = select - start;

    return retval;
}

////////************* TEMPO, devrait etre en LIB ?

S32 HQR_GiveOffset(T_HQR_HEADER *header, S32 index) {
    S32 handle;
    S32 nbbloc;
    U8 raw[4];

    handle = OpenRead(header->Name);
    if (!handle)
        return 0;

    index *= 4;
    Read(handle, raw, 4);
    nbbloc = ReadLE_S32(raw);

    if (index >= nbbloc) {
        Close(handle);
        return 0;
    }

    Seek(handle, index, SEEK_FROM_START);
    Read(handle, raw, 4);
    index = ReadLE_S32(raw);

    Close(handle);
    return index;
}

////////*************

/*══════════════════════════════════════════════════════════════════════════*
                            █▄ ▄█ █▀▀▀▀ ██▄ █ █   █
                            ██▀ █ ██▀▀  ██▀██ ██  █
                            ▀▀  ▀ ▀▀▀▀▀ ▀▀  ▀ ▀▀▀▀▀
 *══════════════════════════════════════════════════════════════════════════*/
/*──────────────────────────────────────────────────────────────────────────*/

S32 LastSampleVolume;
S32 SampleMenu;
S32 LastVoiceVolume;
S32 VoiceMenu;
U32 PanMenu;

S32 WayChoice;
S32 DeltaChoice;
MOVE MoveChoice;

/*──────────────────────────────────────────────────────────────────────────*/
void InitShakeChoice() {
    WayChoice = -1; //     To the Left First
    DeltaChoice = 0;

    InitMove(&MoveChoice, 48);
}
/*──────────────────────────────────────────────────────────────────────────*/

// What a volume row plays while the cursor is on it, so the player hears the
// level they set: a sound effect for 2 (samples) and 6 (master), the menu's
// voice for 3, the menu's music for 4 (jingle) and 5 (CD). Today's Sound page
// calls it from DrawOneChoice each frame, the new menu from its loop
// (Options_GameSoundPreview). TRUE when it started a sound.
S32 GameMenu_PreviewVolume(S32 type) {
    U8 *samplePtr;
    S32 sampleSizeBytes;
    S32 started = FALSE;

    if (SamplesEnable) {
        switch (type) {
        case 2: // sample volume
        case 6: // Master volume
            // bruitons un peu la situation (violement)

            if ((TimerRefHR - TimerSample) > 35 * 20 AND !IsSamplePlaying(SampleMenu)) {
                TimerSample = TimerRefHR;

                do {
                    SampleMenu = 0 + MyRnd(28);
                } while (!HQR_GiveOffset(HQR_Samples, SampleMenu));

                PanMenu = 20 + MyRnd(88);

                HQ_MixSample(SampleMenu, 0x1000, 600, 1, PanMenu, 127);
                started = TRUE;
            } else if (SampleVolume != LastSampleVolume) {
                HQ_ChangePanSample(SampleMenu, 127, PanMenu);
                LastSampleVolume = SampleVolume;
            }
            break;

#ifndef DEMO
        case 3: // voice volume
            // bruitons un peu la situation (violement)

            if ((TimerRefHR - TimerSample) > 5000 AND !IsSamplePlaying(VoiceMenu)) {
                TimerSample = TimerRefHR;

                VoiceMenu = SAMPLE_VOICE_MENU + LanguageCD;

                PanMenu = 20 + MyRnd(88);

                samplePtr = (U8 *)GivePtrSample(VoiceMenu, &sampleSizeBytes);
                PlaySample(samplePtr, sampleSizeBytes, VoiceMenu, 0x1000, 1, VoiceVolume, PanMenu);
                started = TRUE;
            } else if (VoiceVolume != LastVoiceVolume) {
                ChangeVolumePanSample(VoiceMenu, VoiceVolume, PanMenu);
                LastVoiceVolume = VoiceVolume;
            }
            break;
#endif

        case 4: // Music Volume
            if ((TimerRefHR - TimerSample) > 1000) {
                TimerSample = TimerRefHR;
#ifdef CDROM
                if (IsCDPlaying())
                    StopMusic();
#endif
                PlayMusic(JINGLE_TRACK_MENU, TRUE);
                started = TRUE;
            }
            break;

        case 5: // CD Volume
            if ((TimerRefHR - TimerSample) > 1000) {
                TimerSample = TimerRefHR;
#ifdef CDROM
                if (IsStreamPlaying())
                    StopMusic();
                PlayMusic(CD_TRACK_MENU, TRUE);
                started = TRUE;
#endif
            }
            break;
        }
    }
    return started;
}

/*──────────────────────────────────────────────────────────────────────────*/

/* The text of a row wider than it swings while it is under the cursor: how far
   it is, a step on. */
static S32 SwingChoice(S32 dx) {
    if (WayChoice == -1)
        DeltaChoice -= GetDeltaMove(&MoveChoice);
    else
        DeltaChoice += GetDeltaMove(&MoveChoice);

    if (DeltaChoice < LargeurMenu - dx - 8) {
        DeltaChoice = LargeurMenu - dx - 8;
        WayChoice = 1; // Right
    }
    if (DeltaChoice > 8) {
        DeltaChoice = 8;
        WayChoice = -1; // Left
    }
    return DeltaChoice;
}

/* A question's choices grow with the screen (UiScale), as the question does; the
   1997 menu's own pages do not. */
S32 GameMenu_Scaled(const U16 *ptrmenu) {
    return ptrmenu == GameChoiceMenu AND Canvas_ScalesUi();
}

/* DrawOneChoice's row, plain, x and y in the canvas. */
static void DrawScaledChoice(S32 x, S32 y, S32 num, S32 select) {
    const S32 x0 = x - LargeurMenu / 2, y0 = y - HAUTEUR_STANDARD / 2;
    const S32 x1 = x + LargeurMenu / 2, y1 = y + HAUTEUR_STANDARD / 2;
    S32 sx0 = x0, sy0 = y0, sx1 = x1, sy1 = y1;
    const CanvasClip clip;
    char string[256];
    S32 dx, left;

    UiRoom_ToScreen(&sx0, &sy0, &sx1, &sy1);
    Canvas_Sink(x0, y0, x1, y1); // what it was, and what of the speech bubble it covers
    {
        const ScreenClip onScreen;
        CopyBlock(sx0, sy0, sx1, sy1, Screen, sx0, sy0, Log);
    }

    if (select)
        DoTextureAnimation();
    Ui_RowBackground(x0, y0, x1, y1, select ? FILL_CURSOR : FILL_SHADE);

    ColorFont(CoulTextMenu);
    BuildCustomMenuText(num, string);
    dx = SizeFont(string);
    if (dx <= LargeurMenu)
        left = x - dx / 2;
    else
        left = x0 + (select ? SwingChoice(dx) : 8);
    for (Ink ink(x0 + 1, y0, x1 - 1, y1); ink.Pass();) {
        const CanvasClip inside;
        ClipXMin = x0 + 1, ClipYMin = y0, ClipXMax = x1 - 1, ClipYMax = y1;
        Font(left, y - 18, string);
    }
    BoxStaticAdd(sx0, sy0, sx1, sy1);
}

void DrawOneChoice(S32 x, S32 y, S32 type, S32 num, S32 select) {
    S32 x2, x0, y0, x1, y1;
    S32 dx;
    char string[256];
    S32 value;
    S32 drawslider = FALSE;

    x0 = x - LargeurMenu / 2;
    x1 = x + LargeurMenu / 2;

    y0 = y - HAUTEUR_STANDARD / 2;
    y1 = y + HAUTEUR_STANDARD / 2;

    // fond

    BackupAngles(x0, y0, x1, y1);

    // select is a bitmask: bit 0 = cursor row (blue plasma, the usual
    // highlight), bit 1 = active-value marker (green plasma, e.g. the current
    // resolution in GereResolutionMenu). Cursor wins when a row is both.
    if (select & 1) {
        switch (type) {
        case 2: // sample volume
            value = SampleVolume;
            drawslider = TRUE;
            break;

        case 3: // voice volume
            value = VoiceVolume;
            drawslider = TRUE;
            break;

        case 4: // Jingle volume
            value = JingleVolume;
            drawslider = TRUE;
            break;

        case 5: // CD volume
#ifdef CDROM
            value = CDVolume;
#else
            value = 127;
#endif
            drawslider = TRUE;
            break;

        case 6: // master volume
            value = MasterVolume;
            drawslider = TRUE;
            break;

        case 7: // Niveau de détails
            x2 = RegleTrois(x0, x1, MAX_DETAIL_LEVEL, DetailLevel);
            DrawFire(y0, FIRE_SLIDER_MENU);
            Box(x2, y0, x1, y1, COUL_SELECT_MENU);
            break;

        default:
            DrawFire(y0, FIRE_SELECT_MENU);
        }

        if (drawslider) {
            x2 = RegleTrois(x0, x1, 127, value);
            DrawFire(y0, FIRE_SLIDER_MENU);
            Box(x2, y0, x1, y1, COUL_SELECT_MENU);

            GameMenu_PreviewVolume(type);
        }

    } else if (select & 2) {
        // Active-value marker (not the cursor): green plasma bar.
        DrawFire(y0, FIRE_CURRENT_MENU);
    } else {
        CopyBlock(x0, y0, x1, y1, Screen, x0, y0, Log);
        ShadeBoxBlk(x0, y0, x1, y1, MENU_SHADE_LVL);
    }

    // cadre
    DrawCadre(x0, y0, x1, y1, ALL_ANGLES);
    RestoreAngles(x0, y0, x1, y1);

    // text

    ColorFont(CoulTextMenu);
    BuildCustomMenuText(num, string);

    //----------------------------------------------------------------------------
    MemoClip();
    SetClip(x0 + 1, y0, x1 - 1, y1);

    dx = SizeFont(string);

    if (dx > LargeurMenu) //       Biggest than window
    {
        if (!select)
            Font(x0 + 8, y - 18, string); // To the Left
        else {                            //     Shake Baby, shake...
            Font(x0 + SwingChoice(dx), y - 18, string);
        }
    } else
        Font(x - SizeFont(string) / 2, y - 18, string);

    RestoreClip();
    //----------------------------------------------------------------------------

    // flip

    BoxStaticAdd(x0, y0, x1, y1);
}

/*──────────────────────────────────────────────────────────────────────────*/

void DrawGameMenu(U16 *ptrmenu, S32 justone) {
    const S32 scaled = GameMenu_Scaled(ptrmenu);
    S32 n, y;
    S32 nb;
    S32 selected, type, num;
#ifdef DEMO
    U8 mainmenu = FALSE;

    if (ptrmenu == GameMainMenu)
        mainmenu = TRUE;
#endif

    selected = *ptrmenu++;

    nb = *ptrmenu++;

    y = *ptrmenu++;

    ptrmenu++; // dial num

    if (y == 0) // depuis le haut
    {
        // Top-anchored list (the ask-choice menu, GameChoiceMenu, the only
        // y==0 user). Float with the canvas so the choices track the rest of
        // the UI on a taller framebuffer instead of staying stranded at the top
        // edge while the question bubble (MyDial) bottom-anchors. No-op at 480.
        y = HAUTEUR_STANDARD / 2 + 10 + (scaled ? UiCanvasOriginY(UiRoom_H()) : UI_VCENTER_OFS);
    } else // centre sur y
    {
        // The table y-centre is authored on the 480-tall canvas; float it to
        // the vertical middle of a taller framebuffer (no-op at 480).
        y += UI_VCENTER_OFS;
        y -= (HAUTEUR_STANDARD * nb + (nb - 1) * MENU_SPACE) / 2;
    }

    for (n = 0; n < nb; n++) {
        type = *ptrmenu++;
        num = *ptrmenu++;

#ifdef DEMO
        if (mainmenu AND num == 72 OR num == 73) // save or load
        {
            CoulTextMenu = COUL_TEXT_MENU_DISABLE;
        } else {
            CoulTextMenu = COUL_TEXT_MENU;
        }
#endif

        // Bit 0: cursor row. Bit 1: the green active-value marker row (only the
        // resolution sub-page sets s_menuMarkRow; -1 elsewhere so this is a no-op).
        S32 sel = (n == selected) ? 1 : 0;
        if (n == s_menuMarkRow)
            sel |= 2;

        if (scaled) {
            if (sel OR !justone)
                DrawScaledChoice(UiRoom_W() / 2, y, num, sel);
        } else if (justone) {
            // Per-frame redraw animates the plasma. Refresh the cursor row and,
            // when set, the green marker row, so the marker persists and animates
            // between full redraws instead of being drawn once and cleared.
            if (n == selected || n == s_menuMarkRow) {
                DrawOneChoice(UI_CENTER_X, y, type, num, sel);
            }
        } else {
            DrawOneChoice(UI_CENTER_X, y, type, num, sel);
        }

        y += HAUTEUR_STANDARD + MENU_SPACE;
    }

#ifdef DEMO
    if (mainmenu)
        CoulTextMenu = COUL_TEXT_MENU;
#endif

    BoxUpdate();
}

/*──────────────────────────────────────────────────────────────────────────*/

#define VOLUME_TIMER_KEY 5

static void GameMenuApplyMouseWheelDoGameMenu(U16 *ptrmenu, S16 selected, S32 wy, S32 *timerkey, S32 *flag) {
    S32 t;
    S32 n;
    S32 dir;
    S32 i;
    S32 applied;

    if (wy == 0 || !FlagMenuMouse || MenuMouse_GetRefCount() <= 0)
        return;

    t = ptrmenu[4 + 0 + selected * 2];
    dir = (wy > 0) ? 1 : -1;
    n = (wy > 0) ? wy : -wy;
    if (n > 16)
        n = 16;

    for (i = 0; i < n; i++) {
        if (TimerRefHR <= *timerkey)
            break;
        *timerkey = TimerRefHR + VOLUME_TIMER_KEY;
        applied = 0;

        switch (t) {
        case 2:
            if (dir < 0 AND SampleVolume > 0) {
                SampleVolume -= 1;
                applied = 1;
            } else if (dir > 0 AND SampleVolume < 127) {
                SampleVolume += 1;
                applied = 1;
            }
            break;

        case 3:
            if (dir < 0 AND VoiceVolume > 0) {
                VoiceVolume -= 1;
                applied = 1;
            } else if (dir > 0 AND VoiceVolume < 127) {
                VoiceVolume += 1;
                applied = 1;
            }
            break;

        case 4:
            if (dir < 0 AND JingleVolume > 0) {
                JingleVolume -= 1;
                SetVolumeJingle(JingleVolume);
                applied = 1;
            } else if (dir > 0 AND JingleVolume < 127) {
                JingleVolume += 1;
                SetVolumeJingle(JingleVolume);
                applied = 1;
            }
            break;

        case 5:
#ifdef CDROM
            if (dir < 0 AND CDVolume > 0) {
                CDVolume -= 1;
                SetVolumeCD(CDVolume);
                SetVolumeJingle(CDVolume);
                applied = 1;
            } else if (dir > 0 AND CDVolume < 127) {
                CDVolume += 1;
                SetVolumeCD(CDVolume);
                SetVolumeJingle(CDVolume);
                applied = 1;
            }
#endif
            break;

        case 6:
            if (dir < 0 AND MasterVolume > 0) {
                MasterVolume -= 1;
                SetMasterVolumeSample(MasterVolume);
                SetVolumeJingle(JingleVolume);
#ifdef CDROM
                SetVolumeCD(CDVolume);
#endif
                applied = 1;
            } else if (dir > 0 AND MasterVolume < 127) {
                MasterVolume += 1;
                SetMasterVolumeSample(MasterVolume);
                SetVolumeJingle(JingleVolume);
#ifdef CDROM
                SetVolumeCD(CDVolume);
#endif
                applied = 1;
            }
            break;

        case 7:
            if (dir < 0 AND DetailLevel > 0) {
                DetailLevel--;
                InitWaitNoInput(I_LEFT);
                InitWaitNoKey();
                applied = 1;
            } else if (dir > 0 AND DetailLevel < MAX_DETAIL_LEVEL) {
                DetailLevel++;
                InitWaitNoInput(I_RIGHT);
                InitWaitNoKey();
                applied = 1;
            }
            break;

        case MENU_TYPE_TEXT_LANGUAGE:
            if (dir < 0)
                CycleTextLanguage(-1);
            else
                CycleTextLanguage(1);
            *flag = 1;
            InitWaitNoInput(dir < 0 ? I_LEFT : I_RIGHT);
            InitWaitNoKey();
            applied = 1;
            break;

#ifdef CDROM
        case MENU_TYPE_VOICE_LANGUAGE:
            if (dir < 0)
                CycleVoiceLanguage(-1);
            else
                CycleVoiceLanguage(1);
            *flag = 1;
            InitWaitNoInput(dir < 0 ? I_LEFT : I_RIGHT);
            InitWaitNoKey();
            applied = 1;
            break;
#endif

        default:
            break;
        }

        if (!applied)
            break;
    }
}

/* Forward decls -- defined further down in this file. */
void BuildGameMainMenu(S32 firstloop);
static S32 ChooseInGameMenu(S32 inGame);
static void DrawScreenSaveNoFlip(U8 *ptr, S32 x, S32 y);

/* Out of the game into the menu: the scene, as MainLoop left it in Log, becomes the
   menu's dimmed backdrop. */
static void ShadeSceneUnderMenu(S32 overScene) {
    CopyScreen(Log, Screen);
    BoxReset();

    /* Under a GPU renderer: the scene's own pixels into Log and Screen for the shade
       and the plasma bars, as on software (OptionsMenu does the same). Before the
       menu's palette goes in. */
    if (overScene)
        GpuRenderer_FlattenScene(Log, Screen, (U32)ModeDesiredX, (U32)ModeDesiredY);

    MemoClipWindow();
    UnsetClipWindow();

    ShadeBoxBlk(0, 0, (S32)ModeDesiredX - 1, (S32)ModeDesiredY - 1, SCREEN_SHADE_LVL);
    // Kept as a flip, unlike the page transitions below: the menu the
    // player just asked for is assembled behind a save-directory scan, a
    // text-bank load and a CD track start, and dimming the scene now is
    // the only sign the key registered while that runs.
    BoxStaticFullflip();
}

/* Harness hook: the main game menu as Esc opens it in play (GAMEMENU.H). */
void GameMenu_PauseCapture(const char *path) {
    /* MainGameMenu after MainLoop returns on Esc, minus the save and the music. */
    StopSpeak();
    SaveTimer();
    AffScene(AFF_ALL_NO_FLIP);
    BackupScreen(FALSE);
    ShadeSceneUnderMenu(TRUE);
    if (!FadeMenu)
        PaletteSync(PtrPalNormal);
    /* What the window shows: a software capture converts through PtrPal, which the
       menu leaves on the scene's palette (ChoicePalette below puts it back). */
    PtrPal = PtrPalNormal;
    FlagShadeMenu = TRUE;
    InitPlasmaMenu();
    BuildGameMainMenu(FALSE);
    InitDial(0);

    GameMenu_RequestCapture(path);
    ChooseInGameMenu(TRUE);
    GameMenu_RequestCapture(NULL);

    /* Back to the game as Resume does. */
    ClearPlasmaMenu();
    ChoicePalette();
    FlagPal = TRUE;
    InitDial(START_FILE_ISLAND + Island);
    RestoreClipWindow();
    GpuRenderer_FlattenEnd(Log, Screen, (U32)ModeDesiredX, (U32)ModeDesiredY);
    FirstTime = AFF_ALL_FLIP;
    RestoreTimer();
}

/* Harness one-shot capture of the boot-time main game menu -- the screen a
   player sees at launch with Resume / New Game / Load / Options / Quit.
   The normal entry point MainGameMenu() runs a while-loop with case-driven
   side effects (Credits, PlayAcf, save-game zoom animations) that we don't
   want under the harness; instead, replicate just the minimal setup
   MainGameMenu does before its DoGameMenu(GameMainMenu) call, arm the
   capture, and call DoGameMenu directly.  The capture site inside
   DoGameMenu (added for ui menu-options) fires and returns 1000, so this
   function returns cleanly without entering MainGameMenu's outer loop. */
void GameMenu_MainCapture(const char *path) {
    char tmpFilePathScreen[ADELINE_MAX_PATH];

    /* Setup mirrors MainGameMenu() lines 3373-3416 minus the audio start
       (CD music) and minus the goto-load_game / firstloop logic.  All the
       visual setup (background bitmap, plasma, palette, menu data, dial bank)
       runs so the captured frame matches what a player sees at launch. */
    HQ_StopSample();
    StopMusic();
    InitPlasmaMenu();
    FlagShadeMenu = FALSE;

    GetResPath(tmpFilePathScreen, ADELINE_MAX_PATH, SCREEN_HQR_NAME);
    Image_LoadStretched(tmpFilePathScreen, Screen, PCR_MENU);
    CopyScreen(Screen, Log);
    BoxStaticFullflip();
    PtrPal = PtrPalNormal;
    PaletteSync(PtrPalNormal);

    BuildGameMainMenu(TRUE);
    InitDial(0);

    const S32 titleWasBehind = s_titleBehind;
    s_titleBehind = TRUE;
    GameMenu_RequestCapture(path);
    ChooseInGameMenu(FALSE);
    s_titleBehind = titleWasBehind;
    GameMenu_RequestCapture(NULL); /* disarm if DoGameMenu somehow exited without firing it */
}

/* Harness capture state — see GameMenu_RequestCapture() in GAMEMENU.H.  When the
   path is non-empty, DoGameMenu's modal loop counts down per iteration;
   on reaching zero it writes the settled frame (Control_ScreenshotTo) and
   returns 1000 (the "ESC" sentinel) so the wrapping menu loop
   (OptionsMenu, MainGameMenu, ...) sees a clean exit.
   The countdown gives the menu's fade-in and any per-frame text/sprite
   animations time to settle into a steady visual state. */
static char s_menu_capture_path[ADELINE_MAX_PATH] = "";
static int s_menu_capture_countdown = 0;
static S32 s_menu_capture_matches_presented = FALSE;

void GameMenu_RequestCapture(const char *path) {
    if (!path || !path[0]) {
        s_menu_capture_path[0] = '\0';
        s_menu_capture_countdown = 0;
        return;
    }
    strncpy(s_menu_capture_path, path, ADELINE_MAX_PATH - 1);
    s_menu_capture_path[ADELINE_MAX_PATH - 1] = '\0';
    s_menu_capture_matches_presented = FALSE;
    s_menu_capture_countdown = 60; /* iterations -- ~1 s at fixed-dt 16, past any
                                      menu fade-in and dynamic-item initial draws */
}

S32 GameMenu_CaptureMatchesPresented(void) {
    return s_menu_capture_matches_presented;
}

S32 GameMenu_TakeArmedCapture(void) {
    /* Capture the visible frame, not the prepared offscreen page: dirty
       rectangles must propagate every restored backdrop pixel to Phys. */
    if (!s_menu_capture_path[0] || --s_menu_capture_countdown > 0)
        return FALSE;
    /* The menu pointer is drawn into Phys only. Hide it and present
       once more so its box is cleaned from Log, or a host pointer
       crossing the window during a run ends up in the capture. */
    ShowMouse(false);
    BoxUpdate();
    /* Phys has its own geometry (ModeResX x ModeResY). The compare
       needs Log's to be the same; save Phys as it is either way. */
    s_menu_capture_matches_presented =
        ModeResX == ModeDesiredX && ModeResY == ModeDesiredY &&
        memcmp(Phys, Log, (size_t)ModeDesiredX * (size_t)ModeDesiredY) == 0;
    /* Under a GPU backend the scene behind the menu is in the
       offscreen target: take the frame the window showed (the BoxUpdate
       above presented it). Failing that, compose Phys over the target:
       Phys, as on software, since BoxClean may already have reset Log. */
    if (GpuRenderer_ActiveBackend() != GPU_RENDERER_BACKEND_NONE) {
        if (!Control_ScreenshotWindow(s_menu_capture_path)) {
            Log_Warn("[control] %s: no window capture, composing Log over the target instead",
                     s_menu_capture_path);
            Control_ScreenshotFrom(s_menu_capture_path, (const U8 *)Phys, (U32)ModeResX, (U32)ModeResY);
        }
    } else /* with the new menu's letters and logo, painted over Phys as it is presented */
        Control_ScreenshotFrom(s_menu_capture_path, (const U8 *)Phys, (U32)ModeResX, (U32)ModeResY);
    s_menu_capture_path[0] = '\0';
    return TRUE;
}

S32 GameMenu_MainOptionsCapture(const char *path) {
    GameMenu_MainCapture(path);
    CopyScreen(Screen, Log);
    BoxStaticAdd(0, 0, (S32)ModeDesiredX - 1, (S32)ModeDesiredY - 1);
    GameMenu_RequestCapture(path);
    OptionsMenu(TRUE);
    GameMenu_RequestCapture(NULL);
    return s_menu_capture_matches_presented;
}

/* The 1997 menu that has the frame, for a script's `waitfor` (GameMenu_ScriptState).
   DoGameMenu publishes its menu and its cursor for as long as it runs, and a menu it
   opens (Options from the title) publishes its own until it returns. */
struct T_GAMEMENU_SHOWN {
    U16 *menu;
    const S16 *selected;
    S32 ready; /* past the menu's first input poll */
    T_GAMEMENU_SHOWN *under;
};
static T_GAMEMENU_SHOWN *s_menuShown = NULL;

struct GameMenuShownScope {
    T_GAMEMENU_SHOWN shown;
    GameMenuShownScope(U16 *menu, const S16 *selected) {
        shown.menu = menu;
        shown.selected = selected;
        shown.ready = FALSE;
        shown.under = s_menuShown;
        s_menuShown = &shown;
    }
    ~GameMenuShownScope() { s_menuShown = shown.under; }
};

S32 GameMenu_ScriptState(S32 *isMain, char *choice, U32 cap) {
    /* The title's attract reel runs inside the title menu's loop, but the menu is not
       on screen while it plays. */
    if (s_menuShown == NULL || !s_menuShown->ready || DemoSlide)
        return 0;
    if (isMain)
        *isMain = s_menuShown->menu == GameMainMenu;
    if (choice && cap) {
        char text[256];
        const S16 sel = *s_menuShown->selected;
        text[0] = 0;
        if (sel >= 0 && sel < (S16)s_menuShown->menu[1])
            BuildCustomMenuText(s_menuShown->menu[4 + 1 + sel * 2], text);
        snprintf(choice, cap, "%s", text);
    }
    return 1;
}

/* What the main game menu plays when it is left alone (DoGameMenu; the new menu's game menu
   too, ChooseInGameMenu): the attract reel, or the demo's slides, and the menu's plate again. */
static void PlayTitleReel(void) {
#ifdef DEMO
    //                                if( SlideShow() )
    //					DemoBumper() ;
    SlideShow();

    char tmpFilePathScreen[ADELINE_MAX_PATH];
    GetResPath(tmpFilePathScreen, ADELINE_MAX_PATH, SCREEN_HQR_NAME);
    Image_LoadStretched(tmpFilePathScreen, Log, PCR_MENU);
    CopyScreen(Log, Screen);
    BoxStaticAdd(0, 0, ModeDesiredX - 1, ModeDesiredY - 1);

    FlagShowEndDemo = TRUE;
#else
    BeginDemoSlide();

    /* From the menu over a game's scene: its copy goes, as before any InitGame. */
    GpuRenderer_FlattenEnd(Log, Screen, (U32)ModeDesiredX, (U32)ModeDesiredY);
    InitGame(1);
    NewCube = 193;

    FlagFade = TRUE;

    if (MainLoop())
        if (SlideShow())
            Credits(FALSE);

    UnsetClipWindow();

    /* The reel's own last frame fades out, or the fade below would show the picture. */
    if (TitlePictureHidden())
        FadeToBlack(PtrPal);

    // MainLoop's render path overwrote Log with gameplay frames
    // during the attract reel; restore the menu plate before
    // CopyScreen / BoxReset / FadeToBlack below so the menu UI
    // loop has the right background. Same image as the menu's
    // own boot a few hundred lines down (BuildGameMainMenu /
    // Image_LoadStretched into Screen + CopyScreen to Log).
    // Affects every exit from MainLoop on the cold-start attract
    // path: stuck-cube watchdog timeout (#176), mid-reel ESC,
    // LM_THE_END natural reel end.
    {
        char tmpFilePathScreen[ADELINE_MAX_PATH];
        GetResPath(tmpFilePathScreen, ADELINE_MAX_PATH, SCREEN_HQR_NAME);
        Image_LoadStretched(tmpFilePathScreen, Log, PCR_MENU);
    }
    /* (under a GPU renderer the present shows the target through Log's index 0, and the
       plate's black, the plasma bar's dark spots, would show the reel's last 3D frame:
       the target is cleared black under it, as under the slideshow's stills) */
    GpuRenderer_SetSceneClearIndex(0);
    GpuRenderer_ClearFBO();

    CopyScreen(Log, Screen);
    BoxReset();
#endif
    PtrPal = PtrPalNormal;
    if (!FlagBlackPal)
        FadeToBlack(PtrPal);

    FadeMenu = TRUE;
    s_titleBehind = TRUE;
}

S32 DoGameMenu(U16 *ptrmenu) {
    S32 flag = 1;
    U32 chrono;
    S32 timerkey;
    S16 nb, selected;

    selected = ptrmenu[0];
    nb = ptrmenu[1];

    ManageTime();
    chrono = TimerRefHR;

    InitWaitNoKey();
    InitWaitNoInput(I_JOY | I_FIRE | I_MENUS | I_ACTION);
    MenuInput_Suppress(MENU_INPUT_ALL);
    /* Shown to a script only once the latches above have passed (see `ready`). */
    GameMenuShownScope shownScope(ptrmenu, &selected);

    MenuIncrustText = NULL;
    MenuIncrustSprite = -1;

    timerkey = TimerRefHR + VOLUME_TIMER_KEY;

    InitShakeChoice(); //     NEW

    AsciiMode = TRUE;

    while (TRUE) {
        ManageTime();
        MyGetMenuInput();
        /* The suppress above lifts a direction only on a poll where it is not held, so a
           press that lands on this first poll is ignored until released. From here a
           press counts, which is what `waitfor title` promises a script. */
        shownScope.shown.ready = TRUE;

        if (FlagMenuMouse && MenuMouse_GetRefCount() > 0) {
            S32 mret = GameMenuMouseProcessDoGameMenu(ptrmenu, &selected, &flag);

            if (mret >= 0) {
                WaitNoInput();
                AsciiMode = FALSE;
                return mret;
            }
        }

#ifdef DEBUG_TOOLS
        CheckSaveLogPcx(PtrPalNormal);
#endif

        // rustine Démo non jouable ...
        if (ptrmenu == GameMainMenu) {
            if ((TimerRefHR - chrono > 50 * 20 * 60)
                    OR(CheckKey(K_D) AND(CheckKey(K_SHIFT) OR CheckKey(K_SHIFT_LEFT) OR CheckKey(K_SHIFT_RIGHT)))) {
                PlayTitleReel();
                AsciiMode = FALSE;
                return 9999;
            }
        }

        if (MenuInput_Get() & MENU_INPUT_DOWN) {
#ifdef DEMO
            if (ptrmenu == GameMainMenu) {
                do {
                    selected++;
                } while (selected < nb
                                        AND(ptrmenu[4 + 1 + selected * 2] == 72 OR ptrmenu[4 + 1 + selected * 2] == 73));
            } else
#endif
            {
                selected++;
            }

            if (selected >= nb)
                selected = 0;
            flag = 1;
        }

        if (MenuInput_Get() & MENU_INPUT_UP) {
#ifdef DEMO
            if (ptrmenu == GameMainMenu) {
                do {
                    selected--;
                } while (selected >= 0 AND(ptrmenu[4 + 1 + selected * 2] == 72 OR ptrmenu[4 + 1 + selected * 2] == 73));
            } else
#endif
            {
                selected--;
            }

            if (selected < 0)
                selected = (U16)(nb - 1);
            flag = 1;
        }

        switch (ptrmenu[4 + 0 + selected * 2]) // type
        {
        case 0: // text normal
            break;

        case 2: // volume sample

            if ((MenuInput_Get() & MENU_INPUT_LEFT)
                    AND TimerRefHR > timerkey AND SampleVolume > 0) {
                timerkey = TimerRefHR + VOLUME_TIMER_KEY;
                SampleVolume -= 1;
            }
            if ((MenuInput_Get() & MENU_INPUT_RIGHT)
                    AND TimerRefHR > timerkey AND SampleVolume < 127) {
                timerkey = TimerRefHR + VOLUME_TIMER_KEY;
                SampleVolume += 1;
            }
            break;

        case 3: // volume voix (jouer 1 voix ?)

            if ((MenuInput_Get() & MENU_INPUT_LEFT)
                    AND TimerRefHR > timerkey AND VoiceVolume > 0) {
                timerkey = TimerRefHR + VOLUME_TIMER_KEY;
                VoiceVolume -= 1;
            }
            if ((MenuInput_Get() & MENU_INPUT_RIGHT)
                    AND TimerRefHR > timerkey AND VoiceVolume < 127) {
                timerkey = TimerRefHR + VOLUME_TIMER_KEY;
                VoiceVolume += 1;
            }
            break;

        case 4: // volume musiques

            if ((MenuInput_Get() & MENU_INPUT_LEFT)
                    AND TimerRefHR > timerkey AND JingleVolume > 0) {
                timerkey = TimerRefHR + VOLUME_TIMER_KEY;
                JingleVolume -= 1;
                SetVolumeJingle(JingleVolume);
            }
            if ((MenuInput_Get() & MENU_INPUT_RIGHT)
                    AND TimerRefHR > timerkey AND JingleVolume < 127) {
                timerkey = TimerRefHR + VOLUME_TIMER_KEY;
                JingleVolume += 1;
                SetVolumeJingle(JingleVolume);
            }
            break;

        case 5: // volume cd
#ifdef CDROM
            if ((MenuInput_Get() & MENU_INPUT_LEFT)
                    AND TimerRefHR > timerkey AND CDVolume > 0) {
                timerkey = TimerRefHR + VOLUME_TIMER_KEY;
                CDVolume -= 1;
                SetVolumeCD(CDVolume);
                SetVolumeJingle(CDVolume);
            }
            if ((MenuInput_Get() & MENU_INPUT_RIGHT)
                    AND TimerRefHR > timerkey AND CDVolume < 127) {
                timerkey = TimerRefHR + VOLUME_TIMER_KEY;
                CDVolume += 1;
                SetVolumeCD(CDVolume);
                SetVolumeJingle(CDVolume);
            }
#endif
            break;

        case 6: // volume master

            if ((MenuInput_Get() & MENU_INPUT_LEFT)
                    AND TimerRefHR > timerkey AND MasterVolume > 0) {
                timerkey = TimerRefHR + VOLUME_TIMER_KEY;
                MasterVolume -= 1;
                SetMasterVolumeSample(MasterVolume);
                SetVolumeJingle(JingleVolume);
#ifdef CDROM
                SetVolumeCD(CDVolume);
#endif
            }
            if ((MenuInput_Get() & MENU_INPUT_RIGHT)
                    AND TimerRefHR > timerkey AND MasterVolume < 127) {
                timerkey = TimerRefHR + VOLUME_TIMER_KEY;
                MasterVolume += 1;
                SetMasterVolumeSample(MasterVolume);
                SetVolumeJingle(JingleVolume);
#ifdef CDROM
                SetVolumeCD(CDVolume);
#endif
            }
            break;

        case 7: // Niveau détails

            if ((MenuInput_Get() & MENU_INPUT_LEFT)
                    AND(DetailLevel > 0)) {
                DetailLevel--;
                InitWaitNoInput(I_LEFT);
                MenuInput_Suppress(MENU_INPUT_LEFT);
                InitWaitNoKey();
            }

            if ((MenuInput_Get() & MENU_INPUT_RIGHT)
                    AND(DetailLevel < MAX_DETAIL_LEVEL)) {
                DetailLevel++;
                InitWaitNoInput(I_RIGHT);
                MenuInput_Suppress(MENU_INPUT_RIGHT);
                InitWaitNoKey();
            }
            break;

        case MENU_TYPE_TEXT_LANGUAGE:
            if ((MenuInput_Get() & MENU_INPUT_LEFT)) {
                CycleTextLanguage(-1);
                flag = 1;
                InitWaitNoInput(I_LEFT);
                MenuInput_Suppress(MENU_INPUT_LEFT);
                InitWaitNoKey();
            }

            if ((MenuInput_Get() & MENU_INPUT_RIGHT)) {
                CycleTextLanguage(1);
                flag = 1;
                InitWaitNoInput(I_RIGHT);
                MenuInput_Suppress(MENU_INPUT_RIGHT);
                InitWaitNoKey();
            }
            break;

#ifdef CDROM
        case MENU_TYPE_VOICE_LANGUAGE:
            if ((MenuInput_Get() & MENU_INPUT_LEFT)) {
                CycleVoiceLanguage(-1);
                flag = 1;
                InitWaitNoInput(I_LEFT);
                MenuInput_Suppress(MENU_INPUT_LEFT);
                InitWaitNoKey();
            }

            if ((MenuInput_Get() & MENU_INPUT_RIGHT)) {
                CycleVoiceLanguage(1);
                flag = 1;
                InitWaitNoInput(I_RIGHT);
                MenuInput_Suppress(MENU_INPUT_RIGHT);
                InitWaitNoKey();
            }
            break;
#endif
        }

        if (FlagMenuMouse && MenuMouse_GetRefCount() > 0) {
            S32 wy = ConsumeMouseWheelY();

            if (wy != 0)
                GameMenuApplyMouseWheelDoGameMenu(ptrmenu, selected, wy, &timerkey, &flag);
        }

        if (flag == 1) {
            InitShakeChoice(); //     NEW
            TimerSample = 0;
            ptrmenu[0] = selected;

            // Preview box first, without flipping: DrawGameMenu below flips
            // once the rows are down, so the page arrives whole. Drawn after
            // the rows it landed a frame later, and the menu showed up without
            // its preview for that frame.
            if (ptrmenu == GameMainMenu) {
                U8 memonumversion = NumVersion;
                char memoplayername[256];
                char memogamepathname[ADELINE_MAX_PATH];
                U8 *ptr;

                strcpy(memoplayername, PlayerName);
                strcpy(memogamepathname, GamePathname);

                GetSavePath(GamePathname, ADELINE_MAX_PATH, CURRENTSAVE_FILENAME);

                ptr = LoadGameScreen();
                if (ptr)
                    // Main-menu current-save preview box. Float it with the menu
                    // list (both use UI_VCENTER_OFS) so the box-to-menu gap stays
                    // as authored on a taller framebuffer. No-op at 480.
                    DrawScreenSaveNoFlip(ptr, SAVE_THUMB_X, 10 + UI_VCENTER_OFS);

                strcpy(GamePathname, memogamepathname);
                strcpy(PlayerName, memoplayername);
                NumVersion = memonumversion;
                NewCube = -1;
            }

            DrawGameMenu(ptrmenu, FALSE);

            if (FadeMenu) {
                FadeToPal(PtrPalNormal);
                FadeMenu = FALSE;
            }

            do {
                DrawGameMenu(ptrmenu, TRUE);
                MyGetMenuInput();
            } while (MyKey OR Input OR MenuInput_Held());

            flag = 0;
        } else {
            DrawGameMenu(ptrmenu, TRUE);
            flag = 0;
        }

        if (MenuIncrustText) {
            if (TimerRefHR > MenuIncrustTimer) {
                CopyBlock(0, 0, 150, 19, Screen, 0, 0, Log);
                BoxStaticAdd(0, 0, 150, 19);
                if (FlagShadeMenu)
                    ShadeBoxBlk(0, 0, 150, 19, SCREEN_SHADE_LVL);
                MenuIncrustText = NULL;
                MenuIncrustSprite = -1;
            } else {
                S32 x;

                if ((TimerRefHR & 0xFF) >= 85) // aff 2/3 eff 1/3
                {
                    if (MenuIncrustSprite != -1) {
                        if (MenuIncrustSprite >= 100) {
                            SpriteX = 10 + PtrZvExtra[MenuIncrustSprite * 8 + 0];
                            SpriteY = 10 + PtrZvExtra[MenuIncrustSprite * 8 + 1];
                        } else {
                            SpriteX = 10 + PtrZvExtraRaw[MenuIncrustSprite * 8 + 0];
                            SpriteY = 10 + PtrZvExtraRaw[MenuIncrustSprite * 8 + 1];
                        }

                        ScaleFactorSprite = DEF_SCALE_FACTOR;
                        PtrAffGraph(SpriteX, SpriteY, MenuIncrustSprite);
                        BoxStaticAdd(ScreenXMin, ScreenYMin, ScreenXMax, ScreenYMax);
                        x = ScreenXMax + 5;
                    } else
                        x = 5;

                    CoulText(LBAWHITE, -1);
                    GraphPrintf(FALSE, x, 0, MenuIncrustText);
                    BoxStaticAdd(TextXMin, TextYMin, TextXMax, TextYMax);
                } else {
                    CopyBlock(0, 0, 150, 19, Screen, 0, 0, Log);
                    BoxStaticAdd(0, 0, 150, 19);
                    if (FlagShadeMenu)
                        ShadeBoxBlk(0, 0, 150, 19, SCREEN_SHADE_LVL);
                }
            }
        }

        if (Input & I_RETURN OR Input & I_ACTION_M OR MyKey == K_ENTER OR MyKey == K_NUMPAD_ENTER) {
            WaitNoInput();
            AsciiMode = FALSE;
            return ptrmenu[4 + 1 + selected * 2]; // num mess
        }

        if (MyKey == K_ESC
                         OR Input &
            I_MENUS) {
            AsciiMode = FALSE;
            return 1000;
        }

        if (GameMenu_TakeArmedCapture()) {
            AsciiMode = FALSE;
            return 1000;
        }

#ifdef DEBUG_TOOLS
        if (ptrmenu == GameMainMenu) {
            // chargement d'un bug
            if (MyKey == K_L) {
                AsciiMode = FALSE;
                return 2000;
            }

            // sauvegarde d'un bug
            if (MyKey == K_G) {
                AsciiMode = FALSE;
                return 2001;
            }
        }
#endif

        if (!DemoSlide AND MyKey)
            GereCheatCode();
    }
}

/*══════════════════════════════════════════════════════════════════════════*/
/*══════════════════════════════════════════════════════════════════════════*/
/*──────────────────────────────────────────────────────────────────────────*/

// A Sound page lets the game's paused samples play while it is up, so its rows
// can be heard, and pauses them again as it closes. Open says whether they were
// paused, for Close.
S32 GameMenu_SoundPageOpen(void) {
    S32 wasPaused = (GetSamplesPausedCount() > 0);
    if (wasPaused)
        ResumeSamples();
    return wasPaused;
}

void GameMenu_SoundPageClose(S32 wasPaused) {
    if (wasPaused)
        PauseSamples();
}

S32 GereVolumeMenu(void) {
    S32 select;
    S32 flag = 0;

    S32 wasPaused = GameMenu_SoundPageOpen();

    CopyScreen(Screen, Log);
    BoxStaticAdd(0, 0, ModeDesiredX - 1, ModeDesiredY - 1);

    if (FlagShadeMenu) {
        ShadeBoxBlk(0, 0, (S32)ModeDesiredX - 1, (S32)ModeDesiredY - 1, SCREEN_SHADE_LVL);
    }

#ifdef CDROM
    PlayMusic(CD_TRACK_MENU, TRUE);
#endif

#ifndef DEMO
    if (FlagSpeak) {
        VolumeMenu = VolumeMenuVoice; // integre volume des voix
    } else {
        VolumeMenu = VolumeMenuNoVoice; // pas de volume des voix
    }
#endif

    while (!flag) {
        select = DoGameMenu(VolumeMenu);

        switch (select) // num mess
        {
        case 26:   // menu precedent
        case 1000: // <ESC>
            flag = 1;
            break;
        }
    }

    SetVolumeJingle(JingleVolume);

    GameMenu_SoundPageClose(wasPaused);

    CopyScreen(Screen, Log);
    BoxStaticAdd(0, 0, ModeDesiredX - 1, ModeDesiredY - 1);

    WaitNoInput();

    return FALSE;
}

/*══════════════════════════════════════════════════════════════════════════*/
/*══════════════════════════════════════════════════════════════════════════*/
/*──────────────────────────────────────────────────────────────────────────*/

S32 GereLanguageMenu(void) {
    S32 select;
    S32 flag = 0;

    CopyScreen(Screen, Log);
    BoxStaticAdd(0, 0, ModeDesiredX - 1, ModeDesiredY - 1);

    if (FlagShadeMenu) {
        ShadeBoxBlk(0, 0, (S32)ModeDesiredX - 1, (S32)ModeDesiredY - 1, SCREEN_SHADE_LVL);
    }

    while (!flag) {
        select = DoGameMenu(LanguageMenu);

        switch (select) {
        case 26:
        case 1000:
            flag = 1;
            break;

        case MENU_ID_TEXT_LANGUAGE:
            CycleTextLanguage(1);
            break;

#ifdef CDROM
        case MENU_ID_VOICE_LANGUAGE:
            CycleVoiceLanguage(1);
            break;
#endif
        }
    }

    CopyScreen(Screen, Log);
    BoxStaticAdd(0, 0, ModeDesiredX - 1, ModeDesiredY - 1);

    WaitNoInput();

    return FALSE;
}

/*══════════════════════════════════════════════════════════════════════════*/
/*══════════════════════════════════════════════════════════════════════════*/
/*──────────────────────────────────────────────────────────────────────────*/

static void BuildResolutionMenu(void); /* defined below, near GereResolutionMenu */

// Harness one-shot capture of the Display submenu. Mirrors
// GameMenu_MainCapture's pattern: do the minimal setup the regular
// OptionsMenu → GereDisplayMenu path does (plasma init, palette, dial
// bank), arm the shared GameMenu_RequestCapture countdown, drive DoGameMenu
// directly on DisplayMenu so the capture site inside DoGameMenu fires
// and returns 1000. Background pixels come from whatever the caller
// (cmd_ui) put in Log/Screen — for `ui --black-bg display` that's a
// solid clear; otherwise the live scene.
void Display_MainCapture(const char *path) {
    HQ_StopSample();
    InitPlasmaMenu();

    CopyScreen(Screen, Log);
    BoxStaticFullflip();
    PtrPal = PtrPalNormal;
    PaletteSync(PtrPalNormal);
    InitDial(0);

    GameMenu_RequestCapture(path);
    DoGameMenu(DisplayMenu);
    GameMenu_RequestCapture(NULL); /* disarm if DoGameMenu somehow exited otherwise */
}

// Harness one-shot capture of the Advanced options page, the same way.
void Advanced_MainCapture(const char *path) {
    HQ_StopSample();
    InitPlasmaMenu();

    CopyScreen(Screen, Log);
    BoxStaticFullflip();
    PtrPal = PtrPalNormal;
    PaletteSync(PtrPalNormal);
    InitDial(0);

    GameMenu_RequestCapture(path);
    DoGameMenu(AdvancedOptionMenu);
    GameMenu_RequestCapture(NULL);
}

// Harness one-shot capture of the Camera page, the same way.
void Camera_MainCapture(const char *path) {
    HQ_StopSample();
    InitPlasmaMenu();

    CopyScreen(Screen, Log);
    BoxStaticFullflip();
    PtrPal = PtrPalNormal;
    PaletteSync(PtrPalNormal);
    InitDial(0);

    CameraMenuRows();
    GameMenu_RequestCapture(path);
    DoGameMenu(CameraMenu);
    GameMenu_RequestCapture(NULL);
}

// Harness one-shot capture of the resolution sub-page. Same shape as
// Display_MainCapture but builds the runtime ResolutionMenu first (the page is
// generated, not a static array), then drives DoGameMenu(ResolutionMenu) with
// the capture armed. BuildResolutionMenu also sets s_resMenuCount so the
// range-id rows resolve in BuildCustomMenuText during the capture draw.
void Resolution_MainCapture(const char *path) {
    HQ_StopSample();
    InitPlasmaMenu();

    CopyScreen(Screen, Log);
    BoxStaticFullflip();
    PtrPal = PtrPalNormal;
    PaletteSync(PtrPalNormal);
    InitDial(0);

    BuildResolutionMenu();
    /* Park the cursor on Back so the green "current" marker on the active
       resolution row is visible in the capture (the live menu opens with the
       cursor on the current row, where the blue cursor bar takes precedence). */
    ResolutionMenu[0] = 0;

    GameMenu_RequestCapture(path);
    DoGameMenu(ResolutionMenu);
    GameMenu_RequestCapture(NULL); /* disarm if DoGameMenu somehow exited otherwise */
    /* Clear the sub-page-local statics so neither the green marker nor the
       BuildCustomMenuText range guard can affect any other menu. */
    s_menuMarkRow = -1;
    s_resMenuCount = 0;
}

// Write entry `row` (0-based) of a runtime-built menu array: the (type, id)
// pair after the 4-word header. Centralises the `4 + row*2` index math the
// menu format uses, shared by the dynamic builders (BuildResolutionMenu,
// GameAskChoice).
static void MenuSetEntry(U16 *menu, S32 row, U16 type, U16 id) {
    menu[4 + row * 2 + 0] = type;
    menu[4 + row * 2 + 1] = id;
}

// Rebuild the runtime ResolutionMenu array from the shared catalog: a "Back"
// row plus one plain-button row per resolution (id = MENU_ID_RESOLUTION_BASE +
// index), cursor landing on the current resolution if present. Refreshes
// s_resMenuEntries / s_resMenuCount, which back the range-id rows in
// BuildCustomMenuText. Shared by GereResolutionMenu and Resolution_MainCapture.
static void BuildResolutionMenu(void) {
    s_resMenuCount = Display_BuildEntries(s_resMenuEntries);

    // Header: selected (set below), entry count (Back + rows), y center, dia.
    ResolutionMenu[1] = (U16)(1 + s_resMenuCount);
    ResolutionMenu[2] = 260;
    ResolutionMenu[3] = 0;
    // Back row, then one plain-button row per catalog entry (id = base + i).
    MenuSetEntry(ResolutionMenu, 0, 0, 26);
    for (S32 i = 0; i < s_resMenuCount; i++)
        MenuSetEntry(ResolutionMenu, 1 + i, 0, (U16)(MENU_ID_RESOLUTION_BASE + i));
    // Land the cursor on the current resolution if it's in the list, else Back;
    // mark that same row green so it stays flagged as active once the cursor
    // moves off it (cursor blue wins while they coincide). -1 = none.
    S32 cur = Display_FindCurrentEntry(s_resMenuEntries, s_resMenuCount);
    ResolutionMenu[0] = (cur >= 0) ? (U16)(1 + cur) : 0;
    s_menuMarkRow = (cur >= 0) ? (1 + cur) : -1;
}

// Resolution sub-page, opened from the Display submenu's Resolution row.
// Builds a select-and-confirm list at runtime from the shared catalog (the
// GameAskChoice pattern): a "Back" row plus one row per resolution, HD
// included. The recommended tier fits the on-screen budget without scrolling.
// Picking a row applies it immediately (ApplyResolutionChoice). Mirrors
// GereDisplayMenu's backdrop setup so the list draws over the shaded scene
// (in-game) or the boot-menu image.
static S32 GereResolutionMenu(void) {
    S32 select;
    S32 flag = 0;

    BuildResolutionMenu();

    CopyScreen(Screen, Log);
    BoxStaticAdd(0, 0, ModeDesiredX - 1, ModeDesiredY - 1);

    if (FlagShadeMenu) {
        ShadeBoxBlk(0, 0, (S32)ModeDesiredX - 1, (S32)ModeDesiredY - 1, SCREEN_SHADE_LVL);
    }

    while (!flag) {
        select = DoGameMenu(ResolutionMenu);

        if (select == 26 || select == 1000) {
            flag = 1;
        } else if (select >= MENU_ID_RESOLUTION_BASE &&
                   select < MENU_ID_RESOLUTION_BASE + s_resMenuCount) {
            const DisplayEntry *e = &s_resMenuEntries[select - MENU_ID_RESOLUTION_BASE];
            ApplyResolutionChoice(e->w, e->h);
            // Keep the page open so the player can pick another mode (or back
            // out). The display-derived list is stable across the switch; move
            // the green marker to whatever row is current now.
            S32 c = Display_FindCurrentEntry(s_resMenuEntries, s_resMenuCount);
            s_menuMarkRow = (c >= 0) ? (1 + c) : -1;
        }
    }

    // Clear the sub-page-local statics: the green marker row, and the count the
    // BuildCustomMenuText range guard keys on. With s_resMenuCount back to 0 the
    // guard (num >= BASE && num < BASE + count) can't match any other menu's id.
    s_menuMarkRow = -1;
    s_resMenuCount = 0;

    CopyScreen(Screen, Log);
    BoxStaticAdd(0, 0, ModeDesiredX - 1, ModeDesiredY - 1);

    WaitNoInput();

    return FALSE;
}

// Display submenu: a self-contained submenu of OptionsMenu. The "Resolution:
// <current>" row opens GereResolutionMenu; Vsync and Fullscreen are toggles.
S32 GereDisplayMenu(void) {
    S32 select;
    S32 flag = 0;

    /* The Fullscreen toggle is the last entry; drop it on always-fullscreen
       devices (Android phones/TVs) where windowed mode does not exist, leaving
       the rows above it. nb_entries 7 = full menu, 6 = hide Fullscreen. */
    DisplayMenu[1] = Window_SupportsWindowedMode() ? 7 : 6;

    CopyScreen(Screen, Log);
    BoxStaticAdd(0, 0, ModeDesiredX - 1, ModeDesiredY - 1);

    if (FlagShadeMenu) {
        ShadeBoxBlk(0, 0, (S32)ModeDesiredX - 1, (S32)ModeDesiredY - 1, SCREEN_SHADE_LVL);
    }

    while (!flag) {
        select = DoGameMenu(DisplayMenu);

        switch (select) {
        case 26:
        case 1000:
            flag = 1;
            break;

        case MENU_ID_RESOLUTION:
            // Open the resolution list sub-page.
            GereResolutionMenu();
            break;

        case MENU_ID_DISPLAY_FULLSCREEN:
            GameMenu_ToggleFullscreen();
            break;

        case MENU_ID_DISPLAY_VSYNC:
            GameMenu_ToggleVSync();
            break;

        /* Scaling shows at once, on the frame being shown. The rasterizer rows
           show after leaving the menu: its backdrop is a copy of the scene. */
        case MENU_ID_TEXTURE_FILTER:
        case MENU_ID_DITHER_SHADING:
        case MENU_ID_PRESENT_FILTER:
            RenderRowStep(select, 1);
            break;
        }
    }

    CopyScreen(Screen, Log);
    BoxStaticAdd(0, 0, ModeDesiredX - 1, ModeDesiredY - 1);

    WaitNoInput();

    return FALSE;
}

/*══════════════════════════════════════════════════════════════════════════*/
/*══════════════════════════════════════════════════════════════════════════*/
/*──────────────────────────────────────────────────────────────────────────*/

static void CameraMenuBackdrop(void) {
    CopyScreen(Screen, Log);
    BoxStaticAdd(0, 0, ModeDesiredX - 1, ModeDesiredY - 1);

    if (FlagShadeMenu) {
        ShadeBoxBlk(0, 0, (S32)ModeDesiredX - 1, (S32)ModeDesiredY - 1, SCREEN_SHADE_LVL);
    }
}

S32 GereCameraMenu(void) {
    S32 select;
    S32 flag = 0;

    CameraMenuBackdrop();

    while (!flag) {
        CameraMenuRows();
        select = DoGameMenu(CameraMenu);

        switch (select) {
        case 26:
        case 1000:
            flag = 1;
            break;

        case MENU_ID_FOLLOW_CAMERA:
            FollowCamera ^= 1;
            break;

        case MENU_ID_CAMERA_INTERIOR:
            FollowCamInterior ^= 1;
            CameraMenuBackdrop(); /* a row more or less, and the page is centred: every row moves */
            break;

        case MENU_ID_CAMERA_PLACE:
            FollowCamInteriorLook = (FollowCamInteriorLook + 1) % (FOLLOW_CAM_LOOK_BOTTOM_RIGHT + 1);
            break;
        }
    }

    CopyScreen(Screen, Log);
    BoxStaticAdd(0, 0, ModeDesiredX - 1, ModeDesiredY - 1);

    WaitNoInput();

    return FALSE;
}

/*──────────────────────────────────────────────────────────────────────────*/

S32 GereAdvancedOptionsMenu(void) {
    S32 select;
    S32 flag = 0;

    CopyScreen(Screen, Log);
    BoxStaticAdd(0, 0, ModeDesiredX - 1, ModeDesiredY - 1);

    if (FlagShadeMenu) {
        ShadeBoxBlk(0, 0, (S32)ModeDesiredX - 1, (S32)ModeDesiredY - 1, SCREEN_SHADE_LVL);
    }

    while (!flag) {
        select = DoGameMenu(AdvancedOptionMenu);

        switch (select) {
        case 26:
        case 1000:
            flag = 1;
            break;

        case MENU_ID_STEREO_CHANNELS:
            Audio_SetReverseStereo(ReverseStereo ^ 1);
            break;

        case MENU_ID_MOVIE_CAMERA:
            AllCameras ^= 1;
            break;

        case MENU_ID_CAMERA:
            GereCameraMenu();
            break;

        case MENU_ID_VIDEO_SIZE:
            VideoFullScreen ^= 1;
            break;

        case MENU_ID_MORE_OPTIONS: // the new menu's page (SOURCES/OPTIONS): Fix retail bugs and the rest
            Options_RunMore();
            break;

        case MENU_ID_DISPLAY_TEXT:
            if (FlagSpeak) {
                FlagDisplayText ^= 1;
            } else {
                FlagDisplayText = TRUE;
            }
            break;
        }
    }

    CopyScreen(Screen, Log);
    BoxStaticAdd(0, 0, ModeDesiredX - 1, ModeDesiredY - 1);

    WaitNoInput();

    return FALSE;
}

/*══════════════════════════════════════════════════════════════════════════*/
/*──────────────────────────────────────────────────────────────────────────*/

S32 GereControllerMenu(void) {
    S32 select;
    S32 flag = 0;

    CopyScreen(Screen, Log);
    BoxStaticAdd(0, 0, ModeDesiredX - 1, ModeDesiredY - 1);

    if (FlagShadeMenu) {
        ShadeBoxBlk(0, 0, (S32)ModeDesiredX - 1, (S32)ModeDesiredY - 1, SCREEN_SHADE_LVL);
    }

    while (!flag) {
        select = DoGameMenu(ControllerMenu);

        switch (select) {
        case 26:
        case 1000:
            flag = 1;
            break;

        case 14: // Configuration Clavier (keyboard remap screen, source-guarded)
            MenuConfig();
            break;

        case MENU_ID_GAMEPAD_CONFIG:
            MenuGamepadConfig();
            break;
        }
    }

    CopyScreen(Screen, Log);
    BoxStaticAdd(0, 0, ModeDesiredX - 1, ModeDesiredY - 1);

    WaitNoInput();

    return FALSE;
}

/*══════════════════════════════════════════════════════════════════════════*/
/*══════════════════════════════════════════════════════════════════════════*/
/*──────────────────────────────────────────────────────────────────────────*/

/* One menu system's last frame goes before the other's first: the backdrop, shaded as OptionsMenu
   shades it. */
static void RestoreMenuBackdrop(void) {
    CopyScreen(Screen, Log);
    if (FlagShadeMenu)
        ShadeBoxBlk(0, 0, (S32)ModeDesiredX - 1, (S32)ModeDesiredY - 1, SCREEN_SHADE_LVL);
    BoxStaticAdd(0, 0, (S32)ModeDesiredX - 1, (S32)ModeDesiredY - 1);
}

S32 OptionsMenu(S32 flagflip) {
    S32 select;
    S32 flag = 0;
    S32 newMenu = MenuSystemChoice == MENU_SYSTEM_LBA2CC;
    S32 switched = FALSE;

    /* Harness capture pre-pass.  The normal in-game ESC -> OptionsMenu path
       (PERSO.CPP:846) does explicit setup before OptionsMenu that the
       harness skips when --exec calls OptionsMenu directly:

           StopSpeak()       -- terminate any active dialogue speech so its
                                portrait / strip does not bleed through the
                                menu (visible on saves with an active dialog).
           InitDial(0)       -- switch the dialogue text bank to SYS (the menu
                                strings live there).  Without this the menu's
                                first item -- "Volume du son" -- reads junk or
                                empty from whatever bank the save had loaded.
           InitPlasmaMenu()  -- initialise the plasma/fire-bar texture in
                                SkySeaTexture; otherwise the bar at the top of
                                the menu renders whatever junk was in that
                                texture region.
           AffScene(NO_FLIP) -- render the live scene to Screen so the menu's
                                ShadeBoxBlk has the player-visible background
                                to darken.  Mirrors the inventory pre-pass.

       All gated on capture-armed; non-harness callers see no behaviour
       change. */
    if (s_menu_capture_path[0] && !flagflip) {
        StopSpeak();
        InitDial(0);
        InitPlasmaMenu();
        if (Console_GetCaptureBlackBg()) {
            /* Cleanroom golden — menu panel composites over solid black. */
            memset(Log, 0, (size_t)ModeDesiredX * (size_t)ModeDesiredY);
            memset(Screen, 0, (size_t)ModeDesiredX * (size_t)ModeDesiredY);
            Control_ClearCaptureTarget();
        } else {
            AffScene(AFF_ALL_NO_FLIP);
        }
    }

    BackupScreen(TRUE);
    /* From the game, under a GPU renderer: the scene's own pixels into Log and
       Screen for the shade and the plasma bars, as on software. */
    if (!flagflip)
        GpuRenderer_FlattenScene(Log, Screen, (U32)ModeDesiredX, (U32)ModeDesiredY);

    /*        CopyScreen( Log, Screen ) ;

	BoxReset() ;
*/
    if (FlagShadeMenu) {
        ShadeBoxBlk(0, 0, (S32)ModeDesiredX - 1, (S32)ModeDesiredY - 1, SCREEN_SHADE_LVL);
        PaletteSync(PtrPalNormal);
    }
    // BackupScreen resets dirty boxes; the restored backdrop must replace the previous page.
    BoxStaticAdd(0, 0, (S32)ModeDesiredX - 1, (S32)ModeDesiredY - 1);

    HQ_StopSample();
    RestartRainSample = TRUE;

#ifdef CDROM
    PlayMusic(CD_TRACK_MENU, TRUE);
#endif

    GameOptionMenu[1] = 7;

    MenuMouseAcquire();

    while (!flag) {
        // The door to the new menu (docs/plan/MENU_PLAN.md): set up and left as this menu is.
        // The Menu system row, which both menus have, goes from one to the other at once.
        if (newMenu) {
            const S32 typing = AsciiMode;
            AsciiMode = TRUE; // for the cheat codes
            const S32 instead = Options_Run(switched);
            AsciiMode = typing;
            if (!instead)
                break;
            newMenu = FALSE;
            GameOptionMenu[0] = OPTIONS_ROW_MENU_SYSTEM;
            RestoreMenuBackdrop();
            WaitNoInput();
        }

        select = DoGameMenu(GameOptionMenu);

        switch (select) // num mess
        {
        case 15:   // retour au jeu
        case 26:   // menu precedent
        case 1000: // <ESC>
            flag = 1;
            break;

        case MENU_ID_SOUND_VOLUME:
            GereVolumeMenu();
            break;

        case MENU_ID_CHOOSE_LANGUAGE:
            GereLanguageMenu();
            break;

        case MENU_ID_CONTROLLER:
            GereControllerMenu();
            break;

        case MENU_ID_ADVANCED_OPTIONS:
            GereAdvancedOptionsMenu();
            break;

        case MENU_ID_DISPLAY:
            GereDisplayMenu();
            break;

        case MENU_ID_MENU_SYSTEM: {
            const T_SETTING *decl = ConfigFile_Setting("MenuSystem");
            if (decl != NULL) {
                Settings_Apply(decl, MENU_SYSTEM_LBA2CC);
                RestoreMenuBackdrop();
                newMenu = switched = TRUE;
            }
            break;
        }
        }
    }

    HQ_StopSample();
    SetDetailLevel(); // prise en compte des différentes options

    if (flagflip) {
        // Backdrop only. The caller's menu loop draws over it and flips on its
        // next pass; flipping here shows the bare plate, and WaitNoInput below
        // holds it there for as long as the key is down.
        CopyScreen(Screen, Log);
        BoxStaticAdd(0, 0, (S32)ModeDesiredX - 1, (S32)ModeDesiredY - 1);
    } else {
        // on vient du jeu
        RestoreClipWindow();
        GpuRenderer_FlattenEnd(Log, Screen, (U32)ModeDesiredX, (U32)ModeDesiredY);
        RestoreScreen();
    }

    WaitNoInput();

    MenuMouseRelease();
    return FALSE;
}

/*══════════════════════════════════════════════════════════════════════════*/
/*──────────────────────────────────────────────────────────────────────────*/
S32 DeleteSavedGame(void) {
    U8 *ptr;
    S32 ret = -1;
    S32 select;

    // Delete-save confirmation: float the name + preview with SavedConfirmMenu
    // (which floats via DrawGameMenu) so the whole screen stays coherent. No-op at 480.
    DrawOneString(UI_CENTER_X, 80 + UI_VCENTER_OFS, PlayerName, 2);
    ptr = LoadGameScreen();
    if (ptr)
        DrawScreenSave(ptr, SAVE_THUMB_X, 130 + UI_VCENTER_OFS);
    BoxUpdate();

    SavedConfirmMenu[0] = 0;

    MenuMouseAcquire();

    while (ret == -1) {
        select = DoGameMenu(SavedConfirmMenu);

        switch (select) // num mess
        {
        case 24:   // annuler
        case 1000: // <ESC>
            ret = 0;
            break;

        case 48: // detruire
            // retourne 0 si Pb -> pas effacé
            //          1 si Ok
            ret = Delete(GamePathname);
            break;
        }
    }

    InitWaitNoKey();
    InitWaitNoInput(I_FIRE | I_ACTION | I_JOY | I_MENUS);

    MenuMouseRelease();
    return ret;
}

/*══════════════════════════════════════════════════════════════════════════*/

#define TIME_ZOOM_SAVE (30 * 20)

/*──────────────────────────────────────────────────────────────────────────*/
static void SwapScreens(U8 *a, U8 *b) {
    const U32 size = ModeDesiredX * ModeDesiredY;
    for (U32 i = 0; i < size; i++) {
        const U8 was = a[i];
        a[i] = b[i];
        b[i] = was;
    }
}

static void ZoomPicture(S32 x, S32 y, S32 w, S32 h);
void ZoomSavedGame(S32 x, S32 y) { ZoomPicture(x, y, SCREEN_SAVE_WIDTH, SCREEN_SAVE_HEIGHT); }

/* From a picture w x h on screen at x, y: the new menu's is drawn larger on a large screen. */
static void ZoomPicture(S32 x, S32 y, S32 w, S32 h) {
    S32 x0 = x, y0 = y, x1 = x + w - 1, y1 = y + h - 1;
    S32 time, savetimer;
    S32 flag = FALSE;
    S32 overTarget;

    ManageTime();
    savetimer = TimerRefHR;

    /* Under a GPU renderer the scene is in the target, and Screen holds index 0 there, the window
       onto it: scaled, it is a growing hole onto the scene at full size. So Screen takes the
       scene's own pixels to scale, and index 0 shows black, as the menu around it drew it. */
    overTarget = GpuRenderer_FlattenScene(Log, Screen, (U32)ModeDesiredX, (U32)ModeDesiredY);
    if (overTarget) {
        GpuRenderer_FlattenEnd(Log, NULL, (U32)ModeDesiredX, (U32)ModeDesiredY);
        SwapScreens((U8 *)Log, (U8 *)ScreenAux); // Log's window waits there for the end
        GpuRenderer_SetOverlayOpaqueRect(0, 0, (S32)ModeDesiredX, (S32)ModeDesiredY);
    } else
        CopyScreen(ScreenAux, Log); // pour cleaner le Log

    while (!flag) {
        ManageTime();
        time = TimerRefHR - savetimer;

        x0 = RegleTrois(x, 0, TIME_ZOOM_SAVE, time);
        x1 = RegleTrois(x + w - 1, (S32)ModeDesiredX - 1, TIME_ZOOM_SAVE, time);
        y0 = RegleTrois(y, 0, TIME_ZOOM_SAVE, time);
        y1 = RegleTrois(y + h - 1, (S32)ModeDesiredY - 1, TIME_ZOOM_SAVE, time);

        if (x0 <= 0 OR y0 <= 0 OR x1 >= (S32)ModeDesiredX - 1 OR y1 >= (S32)ModeDesiredY - 1) {
            flag = TRUE;
        } else {
            ScaleBox(0, 0, (S32)ModeDesiredX - 1, (S32)ModeDesiredY - 1, Screen, x0, y0, x1, y1, Log);
            BoxStaticAdd(x0, y0, x1, y1);
            BoxUpdate();
        }
    }

    CopyScreen(Screen, Log);
    Options_NothingLeft();
    PaletteSync(PtrPal);
    BoxStaticFullflip();

    if (overTarget) {
        GpuRenderer_SetOverlayOpaqueRect(0, 0, 0, 0);
        CopyScreen(ScreenAux, Log);
        CopyScreen(ScreenAux, Screen);
        BoxStaticAdd(0, 0, (S32)ModeDesiredX - 1, (S32)ModeDesiredY - 1);
    }
}

/*──────────────────────────────────────────────────────────────────────────*/
// Preview box without the flip, for callers that draw it as part of a page.
static void DrawScreenSaveNoFlip(U8 *ptr, S32 x, S32 y) {
    S32 x1, y1;

    x1 = x + SCREEN_SAVE_WIDTH - 1;
    y1 = y + SCREEN_SAVE_HEIGHT - 1;

    BackupAngles(x - 1, y - 1, x1 + 1, y1 + 1);
    Box(x, y, x1, y1, 0);
    RestoreBlock(Log, ptr, x, y, x1, y1);
    DrawCadre(x - 1, y - 1, x1 + 1, y1 + 1, ALL_ANGLES);
    RestoreAngles(x - 1, y - 1, x1 + 1, y1 + 1);
    BoxStaticAdd(x - 1, y - 1, x1 + 1, y1 + 1);
}

/*──────────────────────────────────────────────────────────────────────────*/
void DrawScreenSave(U8 *ptr, S32 x, S32 y) {
    DrawScreenSaveNoFlip(ptr, x, y);
    BoxUpdate();
}

/*──────────────────────────────────────────────────────────────────────────*/
void DrawCadreSave(S32 x, S32 y) {
    S32 x1, y1;

    x1 = x + SCREEN_SAVE_WIDTH - 1;
    y1 = y + SCREEN_SAVE_HEIGHT - 1;

    BackupAngles(x - 1, y - 1, x1 + 1, y1 + 1);
    Box(x, y, x1, y1, 0);
    DrawCadre(x - 1, y - 1, x1 + 1, y1 + 1, ALL_ANGLES);
    RestoreAngles(x - 1, y - 1, x1 + 1, y1 + 1);
    BoxStaticAdd(x - 1, y - 1, x1 + 1, y1 + 1);
    //        BoxUpdate() ;
}

/*──────────────────────────────────────────────────────────────────────────*/
S32 IsExistSavedGame(void) {
    // a optimiser
    return PlayerGameList((char **)BufSpeak, (char *)BufSpeak + 100000L, FALSE);
}

/*──────────────────────────────────────────────────────────────────────────*/
/*
   GameMainMenu:

        0, 70,  // reprendre partie
        0, 71,  // nouvelle partie
        0, 72,  // charger partie
        0, 73,  // sauver partie
        0, 74,  // Options
        0, 75,  // Quitter
*/
// Post-save success cue: positive chime + brief centred message overlay.
// Shared by the regular save (case 73) and debug bug-save (case 2001) paths
// in MainGameMenu. Up to ~1 second on screen — skippable by any fire / action
// / menu input. After the wait, drains those inputs (via InitWaitNoInput) so
// the skip-press doesn't immediately re-trigger menu navigation when control
// returns to the surrounding menu loop.
static void ShowSaveConfirmation(enum MenuLocalizedLabel label) {
    if (label == MENU_LABEL_SAVE_FAILED) {
        PlayErrorSample();
    } else {
        HQ_MixSample(SAMPLE_FOUND_OBJ, 0x1000, 0, 1, 64, 127);
    }
    CopyScreen(Screen, Log);
    ShadeBoxBlk(0, 0, (S32)ModeDesiredX - 1, (S32)ModeDesiredY - 1, SCREEN_SHADE_LVL);
    {
        char savedMsg[256];
        CopyUtf8ToCp850(savedMsg, sizeof savedMsg, GetLocalizedMenuLabel(label));
        DrawSingleString((S32)ModeDesiredX / 2, (S32)ModeDesiredY / 2, savedMsg);
    }
    BoxStaticFullflip();
    {
        S32 timer;
        ManageTime();
        timer = TimerRefHR + 1000;
        while (TimerRefHR <= timer AND !MyKey
                                 AND !(Input & (I_FIRE | I_ACTION | I_MENUS))) {
            /* A wait on the game clock that draws nothing has no clock of its own under
               --fixed-dt, where time comes from the tick advance in Control_TickHook and
               a modal loop never reaches it: ManageTime() reads the same virtual time
               forever and the wait cannot end. The polled form because this loop calls
               MyGetInput() every iteration, which is what keeps it moving under a
               recorder-held clock; the unpolled Timer_FixedDtPump() would mint a second
               step there and sleep for it. Inert in ordinary play. See docs/TIMING.md. */
            Timer_FixedDtPumpPolled();
            ManageTime();
            MyGetInput();
        }
    }
    InitWaitNoInput(I_FIRE | I_ACTION | I_MENUS);
}

// Non-static entry so the in-game quick-save (PERSO.CPP) can show the same
// overlay as the main-menu Save path: "Game Saved" with a chime, or "Save
// failed" with the error sound. Keeps the localized label enum internal to
// this module.
void ShowGameSaveResult(S32 saved) {
    ShowSaveConfirmation(saved ? MENU_LABEL_GAME_SAVED : MENU_LABEL_SAVE_FAILED);
}

// After a save into `GamePathname` that renamed a slot, removes the slot's old
// file (OldGamePathname), but only once the new file is written, so a failed
// save never costs the old one. Same path in another case is the same file on
// macOS and Windows, so it is kept.
void FinishSaveRename(S32 saved) {
    if (saved AND OldGamePathname[0] AND ade_strcasecmp(OldGamePathname, GamePathname)
            AND FileSize(OldGamePathname))
        Delete(OldGamePathname);
    OldGamePathname[0] = '\0';
}

void BuildGameMainMenu(S32 firstloop) {
    char memoplayername[MAX_SIZE_PLAYER_NAME + 1];
    char memogamepathname[ADELINE_MAX_PATH];
    char tmpSavePath[ADELINE_MAX_PATH];
    U16 *ptrreal = RealGameMainMenu;
    U16 *ptrmain = GameMainMenu;
    U16 nb = 0;
    U16 ycenter = 275;

    strcpy(memoplayername, PlayerName);
    strcpy(memogamepathname, GamePathname);

    *ptrmain++ = *ptrreal++; // selected
    *ptrmain++ = *ptrreal++; // nb entries
    *ptrmain++ = *ptrreal++; // y center
    *ptrmain++ = *ptrreal++; // .dia num

    // reprendre partie

    GetSavePath(tmpSavePath, ADELINE_MAX_PATH, CURRENTSAVE_FILENAME);
    if (ExistsFileOrDir(tmpSavePath)) {
        *ptrmain++ = *ptrreal;
        *ptrmain++ = *(ptrreal + 1);
        nb++;
        ycenter = 335;
    }

    ptrreal += 2; // nouvelle partie
    *ptrmain++ = *ptrreal++;
    *ptrmain++ = *ptrreal++;
    nb++;

    //#ifndef       DEMO
    // charger partie

    if (IsExistSavedGame()) {
        *ptrmain++ = *ptrreal;
        *ptrmain++ = *(ptrreal + 1);
        nb++;
    }

    ptrreal += 2; // sauver partie

    if (!firstloop
            AND SavingEnable) {
        *ptrmain++ = *ptrreal;
        *ptrmain++ = *(ptrreal + 1);
        nb++;
    }
    /*#else
        ptrreal += 2 ;  // sauver partie
#endif
*/
    ptrreal += 2; // Options

    *ptrmain++ = *ptrreal++;
    *ptrmain++ = *ptrreal++;
    nb++;

    // Quitter
    *ptrmain++ = *ptrreal++;
    *ptrmain++ = *ptrreal++;
    nb++;

    if (firstloop == 2)
        GameMainMenu[0] = (S16)(nb - 1); // selected
    GameMainMenu[1] = nb;                // nb entries
    GameMainMenu[2] = ycenter;           // y center

    strcpy(PlayerName, memoplayername);
    strcpy(GamePathname, memogamepathname);
}

/*──────────────────────────────────────────────────────────────────────────*/
/* What the new menu's game menu (SOURCES/OPTIONS) asks of the game. Its rows are the ones
   BuildGameMainMenu put in GameMainMenu, so the two menus offer the same things. The playable
   demo lists Load and Save greyed out (DrawGameMenu); here they are not offered. */
S32 GameMenu_Offers(S32 id) {
#ifdef DEMO
    if (id == 72 OR id == 73)
        return FALSE;
#endif
    for (S32 n = 0; n < GameMainMenu[1]; n++)
        if (GameMainMenu[4 + 1 + n * 2] == id)
            return TRUE;
    return FALSE;
}

/* A save's picture, 160x120 in the menu's palette. LoadGameScreen reads the save's
   header into the game's own globals, so they are put back. */
S32 GameMenu_SavePicture(const char *path, U8 *out) {
    U8 memonumversion = NumVersion;
    S32 memonewcube = NewCube;
    char memoplayername[MAX_SIZE_PLAYER_NAME + 1];
    char memogamepathname[ADELINE_MAX_PATH];
    U8 *ptr;

    strcpy(memoplayername, PlayerName);
    strcpy(memogamepathname, GamePathname);

    snprintf(GamePathname, ADELINE_MAX_PATH, "%s", path);
    ptr = ExistsFileOrDir(GamePathname) ? LoadGameScreen() : NULL;
    if (ptr)
        memcpy(out, ptr, SCREEN_SAVE_WIDTH * SCREEN_SAVE_HEIGHT);

    strcpy(GamePathname, memogamepathname);
    strcpy(PlayerName, memoplayername);
    NumVersion = memonumversion;
    NewCube = memonewcube;
    return ptr != NULL;
}

S32 GameMenu_CurrentPicture(U8 *out) {
    char path[ADELINE_MAX_PATH];
    GetSavePath(path, ADELINE_MAX_PATH, CURRENTSAVE_FILENAME);
    return GameMenu_SavePicture(path, out);
}

/* The save chosen on Load game, for InitGame to load. One that cannot be loaded is refused here,
   with the error sound, while the game being played is still whole. */
S32 GameMenu_TakeSave(const char *path, const char *name) {
    char memogamepathname[ADELINE_MAX_PATH];

    strcpy(memogamepathname, GamePathname);
    snprintf(GamePathname, ADELINE_MAX_PATH, "%s", path);
    if (!LoadGameCheck()) {
        strcpy(GamePathname, memogamepathname);
        GameMenu_ErrorSound();
        return FALSE;
    }
    snprintf(PlayerName, MAX_SIZE_PLAYER_NAME + 1, "%s", name);
    return TRUE;
}

/* The save the game came from or was last saved as, in SAVELIST.H's list; -1 for none. */
S32 GameMenu_PlayingSave(void) { return SaveList_Find(PlayerName, GamePathname); }

/* Play's Save and Load keys pause the game's samples; paused, the sound would only be heard once
   the player is back in the game. They are resumed for it, and stay so. */
void GameMenu_ErrorSound(void) {
    if (GetSamplesPausedCount() > 0)
        HQ_ResumeSamples();
    PlayErrorSample();
}

/* Save game on the new menu's page. The page draws in Log, and the game as it was is in Screen. */

/* The picture a save made now would have. */
void GameMenu_ScreenPicture(U8 *out) { SavePictureOf((U8 *)Screen, out); }

/* A name typed for a new save: not another save's, not the shape of an automatic one, and not one
   whose file the lists leave out as the autosave or the current save ("my current"). */
S32 GameMenu_NameFree(const char *name) {
    char memoplayername[MAX_SIZE_PLAYER_NAME + 1];
    char memogamepathname[ADELINE_MAX_PATH];
    char file[MAX_SIZE_PLAYER_NAME + 8];
    S32 taken;

    SaveFileStemFromName(name, file, MAX_SIZE_PLAYER_NAME + 1);
    strcat(file, ".LBA");
    if (strspn(name, " ") == strlen(name) OR IsDatetimeReservedShape(name) OR ade_strcasestr(file, AUTOSAVE_FILENAME) != NULL OR ade_strcasestr(file, CURRENTSAVE_FILENAME) != NULL)
        return FALSE;

    strcpy(memoplayername, PlayerName);
    strcpy(memogamepathname, GamePathname);
    snprintf(PlayerName, MAX_SIZE_PLAYER_NAME + 1, "%s", name);
    taken = FindPlayerFile();
    strcpy(PlayerName, memoplayername);
    strcpy(GamePathname, memogamepathname);
    return !taken;
}

/* Saves over the save called `name` at `path`, or as a new one with `path` NULL: called `name`, or
   named automatically with `name` NULL. Saved over, a typed name stays and an automatic one is made
   afresh. FALSE when the save failed: every save is as it was, and the game is still the one saved
   last. */
S32 GameMenu_Save(const char *path, const char *name) {
    U8 memonumversion = NumVersion;
    S32 memonewcube = NewCube;
    U32 menutimer;
    char memoplayername[MAX_SIZE_PLAYER_NAME + 1];
    char memogamepathname[ADELINE_MAX_PATH];
    S32 saved = FALSE;
    S32 named = TRUE;

    strcpy(memoplayername, PlayerName);
    strcpy(memogamepathname, GamePathname);
    OldGamePathname[0] = '\0';

    if (name)
        snprintf(PlayerName, MAX_SIZE_PLAYER_NAME + 1, "%s", name);
    else
        named = MakeAutoSaveName(PlayerName);
    if (path AND IsDatetimeReservedShape(PlayerName))
        RefreshAutoSaveName(path);
    else if (path)
        snprintf(GamePathname, ADELINE_MAX_PATH, "%s", path);
    else if (named)
        BuildSavePath(GamePathname, PlayerName, TRUE, NULL, FALSE);

    if (named) {
        NumVersion = NUM_VERSION | SAVE_COMPRESS;
        CopyScreen(Screen, Log); // the save's picture is taken from Log
        /* SaveGame turns the clock back to where the game stopped it; the menu's goes on. */
        ManageTime();
        menutimer = TimerRefHR;
        saved = SaveGame(TRUE);
        SetTimerHR(menutimer);
        FinishSaveRename(saved);
        UnsetClipWindow();
    }

    NumVersion = memonumversion;
    NewCube = memonewcube;
    if (!saved) {
        strcpy(PlayerName, memoplayername);
        strcpy(GamePathname, memogamepathname);
    }
    return saved;
}

/* How a save from the game menu went: ShowGameSaveResult's sounds, without its overlay. The
   game's own samples were stopped as the menu opened, so none come back with them. */
void GameMenu_SaveResultSound(S32 saved) {
    HQ_ResumeSamples();
    if (saved)
        HQ_MixSample(SAMPLE_FOUND_OBJ, 0x1000, 0, 1, 64, 127);
    else
        PlayErrorSample();
}

/* New game would lose play no save of the player's own holds. Over a game that cannot be saved
   just now (SavingEnable), always: Esc wrote no current save. Else when the current save, written
   as Esc leaves play, or the autosave, written at each scene (so it is what a game over leaves),
   is newer than every named one. By the files' times, so it holds after a restart too. A save that
   failed leaves the file it was for as it was (SaveReplace); an empty file holds nothing. */
S32 GameMenu_PlayUnsaved(S32 inGame) {
    char pathname[ADELINE_MAX_PATH];
    struct stat st;
    struct dirent *file;
    DIR *dir;
    time_t played = 0;
    S32 unsaved = TRUE;

    if (inGame AND !SavingEnable)
        return TRUE;

    GetSavePath(pathname, ADELINE_MAX_PATH, CURRENTSAVE_FILENAME);
    if (stat(pathname, &st) == 0)
        played = st.st_mtime;
    GetSavePath(pathname, ADELINE_MAX_PATH, AUTOSAVE_FILENAME);
    if (stat(pathname, &st) == 0 AND st.st_mtime > played)
        played = st.st_mtime;
    if (!played)
        return FALSE;

    GetSavePath(pathname, ADELINE_MAX_PATH, NULL);
    dir = opendir(pathname);
    if (dir == NULL)
        return TRUE;
    while (unsaved AND(file = readdir(dir)) != NULL) {
        if (ade_strcasestr(file->d_name, ".LBA") == NULL OR ade_strcasestr(file->d_name, AUTOSAVE_FILENAME) != NULL OR ade_strcasestr(file->d_name, CURRENTSAVE_FILENAME) != NULL)
            continue;
        GetSavePath(pathname, ADELINE_MAX_PATH, file->d_name);
        if (stat(pathname, &st) == 0 AND S_ISREG(st.st_mode) AND st.st_size > 0 AND st.st_mtime >= played)
            unsaved = FALSE;
    }
    closedir(dir);
    return unsaved;
}

U8 *GameMenu_Palette(void) { return PtrPalNormal; }
S32 GameMenu_CaptureArmed(void) { return s_menu_capture_path[0] != '\0'; }

/* The menu's page is up for the first time since the screen was faded out: fade it in, as
   DoGameMenu does once its rows are drawn. */
void GameMenu_FadeIn(void) {
    if (!FadeMenu)
        return;
    FadeToPal(PtrPalNormal);
    FadeMenu = FALSE;
}

/* What OptionsMenu does as it closes, for Options opened as a page of the new game menu. */
void GameMenu_OptionsLeft(void) {
    HQ_StopSample();
    RestartRainSample = TRUE;
    SetDetailLevel(); // prise en compte des différentes options
}

/* The cheat codes typed on a menu, as DoGameMenu takes them: not after the reel, whose game is
   the one still loaded. What one says, or NULL. */
const char *GameMenu_CheatTyped(void) {
    const char *said;
    if (DemoSlide OR !MyKey)
        return NULL;
    MenuIncrustText = NULL;
    GereCheatCode();
    said = MenuIncrustText;
    MenuIncrustText = NULL;
    MenuIncrustSprite = -1;
    return said;
}

/* The door to the new menu's game menu (docs/plan/MENU_PLAN.md): it answers as DoGameMenu
   does, by the row's text number, 1000 for Esc and 9999 for nothing to do, and MainGameMenu
   carries the choice out whichever menu took it. */
static S32 ChooseInGameMenu(S32 inGame) {
    S32 choice;

    if (MenuSystemChoice != MENU_SYSTEM_LBA2CC)
        return DoGameMenu(GameMainMenu);

    AsciiMode = TRUE; // for the cheat codes
    choice = Options_RunGameMenu(inGame);
    AsciiMode = FALSE;

    if (choice == GAME_CHOICE_REEL) {
        PlayTitleReel();
        return GAME_CHOICE_NONE;
    }
    if (choice == GAME_CHOICE_NONE) // today's menu is next, and draws no backdrop of its own
        RestoreMenuBackdrop();
    if (choice == GAME_CHOICE_OPTIONS) // the Menu system row: today's Options is next, on the same row
        GameOptionMenu[0] = OPTIONS_ROW_MENU_SYSTEM;
    WaitNoInput();
    return choice;
}

/* The save to load was chosen on the new menu's Load game page, not in today's list. */
static S32 s_loadFromPage = FALSE;

S32 GameMenu_ChooseSaveToLoad(void) {
    if (MenuSystemChoice != MENU_SYSTEM_LBA2CC)
        return ChoosePlayerName(41, FALSE, FALSE);

    if (FlagShadeMenu)
        PaletteSync(PtrPalNormal);
    MenuMouseAcquire();
    s_loadFromPage = Options_RunLoadGame();
    MenuMouseRelease();
    WaitNoInput();
    return s_loadFromPage;
}

/* Play's Save key: the new menu's Save game page, or today's list. */
void GameMenu_SaveFromPlay(void) {
    S32 saved = FALSE;

    if (MenuSystemChoice != MENU_SYSTEM_LBA2CC) {
        if (!ChoosePlayerName(42, FALSE, TRUE))
            return;
        NumVersion = NUM_VERSION | SAVE_COMPRESS;
        CopyScreen(Screen, Log);
        saved = SaveGame(TRUE);
        FinishSaveRename(saved);
    } else {
        if (FlagShadeMenu)
            PaletteSync(PtrPalNormal);
        MenuMouseAcquire();
        saved = Options_RunSaveGame();
        MenuMouseRelease();
        WaitNoInput();
        if (!saved) // the page said so itself if one failed
            return;
    }
    // Match the main-menu Save path: resume samples for the
    // chime, then show "Game Saved" or "Save failed".
    // Without it the quick-save writes silently, so a
    // successful save looks identical to a failure.
    HQ_ResumeSamples();
    ShowGameSaveResult(saved);
}

/* ZoomSavedGame from where the save's picture was: on the new menu's page, or in today's list, whose
   row is y. Asked once the game is loaded, since loading can change the screen's size. */
void GameMenu_ZoomLoaded(S32 y) {
    S32 x = SAVE_THUMB_X, w = SCREEN_SAVE_WIDTH, h = SCREEN_SAVE_HEIGHT;
    if (s_loadFromPage)
        Options_PicturePlace(&x, &y, &w, &h);
    s_loadFromPage = FALSE;
    ZoomPicture(x, y, w, h);
}

/*──────────────────────────────────────────────────────────────────────────*/

S32 GameInProgress = FALSE;

/* `resumeInGame` enters with a session the caller has already loaded and started, and
   goes straight to gameplay: the loop below is what makes a menu a pause rather than the
   end of the run, because MainLoop returns when the player opens one and this re-enters
   it. The CLI harness is the only caller that wants that; it has done its own load and
   must not have the menu's boot presentation done to it. Kept as its own argument rather
   than a sentinel in `load`, because `load` is passed on to SetDemoSaveGame. */
S32 MainGameMenu(S32 load, S32 resumeInGame) {
    S32 select;
    S32 flag = 0;
    S32 firstloop = TRUE;
    S32 savenewcube;
    S32 gogame = FALSE;
    S32 ret;
    /* Cleared by the first pass through the gameplay branch, so it guards the entry and
       nothing after it. */
    S32 resumeFirstPass = resumeInGame;
    char tmpFilePathSave[ADELINE_MAX_PATH];
    char tmpFilePathScreen[ADELINE_MAX_PATH];

    /* Boot housekeeping: silences the logo. A resume arrives with a loaded scene whose
       ambience is already running, and stopping it here would be heard as the session
       going quiet the moment it starts. */
    if (!resumeInGame) {
        HQ_StopSample();
        StopMusic(); // Pour Stopper la music du Logo
    }

    /* The menu's own animated background, and the flag that tells the menu painters they
       are drawing over a live scene. Both are menu presentation, and a resume goes
       straight to gameplay without drawing one. */
    if (!resumeInGame) {
        InitPlasmaMenu();
        FlagShadeMenu = FALSE;
    }

#ifdef DEMO
    GetSavePath(tmpFilePathSave, ADELINE_MAX_PATH, CURRENTSAVE_FILENAME);
    if (!ExistsFileOrDir(tmpFilePathSave)
#ifdef DEBUG_TOOLS
            OR load
#endif
    ) {
#ifndef DEBUG_TOOLS
        load = 0;
#endif
        FlagBlackPal = FALSE;
        SetDemoSaveGame(load);
        goto load_game;
    }
#else
    /* 1997 went straight into the intro here when there was no save; a fresh install
       opens on the menu, so its options come before its first game. */
    if (load)
        goto load_game;
#endif

    /* Outside the guard below, and that is the point: the loop reads tmpFilePathScreen on
       its redraw paths, so this is the only write to a buffer used well after the setup
       that fills it. Skipping the setup and keeping the reads would hand an uninitialised
       stack buffer to Image_LoadStretched. Its sibling tmpFilePathSave is safe by accident
       rather than design, because the loop re-derives that one where it uses it. */
    GetResPath(tmpFilePathScreen, ADELINE_MAX_PATH, SCREEN_HQR_NAME);

    if (resumeInGame) {
        /* Enter the loop already in gameplay. Nothing below is done: it paints the menu
           background over the caller's scene and points PtrPal at the menu palette, and
           the harness load path has just installed the scene's own by hand precisely
           because it wants neither the fade nor the menu's screen. */
        gogame = TRUE;
        firstloop = FALSE;
    } else {
        Image_LoadStretched(tmpFilePathScreen, Screen, PCR_MENU);
        s_titleBehind = TRUE;
        CopyScreen(Screen, Log);
        if (!TitlePictureHidden())
            BoxStaticFullflip();
        FadeInTitlePicture();

        PtrPal = PtrPalNormal;

        BackupScreen(FALSE);
        CopyScreen(Log, Screen);
    }

    /* Menu-only, and paired with the MenuMouseRelease the loop makes before MainLoop. A
       resume goes straight to gameplay and takes neither half on its first pass. */
    if (!resumeInGame)
        MenuMouseAcquire();

    while (!flag) {
        if (gogame) {
            /* Session-start state, and a resume must not have it done on the way in: the
               caller has already started the session and owns these. DemoSlide is the one
               that bites -- the harness sets it through BeginDemoSlide before calling here,
               and clearing it turns an attract-mode run into an ordinary one. Only the
               first pass is skipped; a genuine menu visit later in the run leaves through
               the same code as any other and should reset them the normal way. */
            /* A resume reaches MainLoop with the engine exactly as its caller left it.
               Everything here is the menu handing a session over to gameplay: state it
               owns because it set it up on the way in. The harness set its own up and did
               not come through that path, so on the first pass none of it applies, and
               doing it anyway perturbs the run this exists to replay. Cleared straight
               away, so a real menu visit later leaves through this code as the game does. */
            if (!resumeFirstPass) {
                DemoSlide = FALSE;
                GameInProgress = FALSE;

                ClearPlasmaMenu(); // vire plasma menu

                FlagShadeMenu = TRUE;
                s_titleBehind = FALSE;
                Options_NothingLeft();

                /* Menu mouse is for menu UI only; do not composite it during MainLoop (gameplay). */
                MenuMouseRelease();
            }
            resumeFirstPass = FALSE;

            ret = MainLoop();

            /* A resume hands control back the moment MainLoop returns for a reason that is
               not the menu. The switch below is the game's end-of-session handling -- it
               saves, rolls credits, plays the win cinematic -- and a harness run reaching
               its tick budget or the end of a recording must reach its own reporting
               instead. Only the menu is a pause worth re-entering for. */
            if (resumeInGame AND !Control_LeftForMenu()) {
                flag = TRUE;
                continue;
            }

            BackupScreen(FALSE);

            switch (ret) {
            case 0: // <ESC>
                if (SavingEnable)
                    CurrentSaveGame(); // sauve dans current.lba
                break;

            case 1: // Gagné !!!!
#ifdef DEMO
                SlideShow();
                //                                        DemoBumper() ;
                GetSavePath(tmpFilePathSave, ADELINE_MAX_PATH, CURRENTSAVE_FILENAME);
                Delete(tmpFilePathSave);
                FlagShowEndDemo = TRUE;

                Image_LoadStretched(tmpFilePathScreen, Log, PCR_MENU);
                CopyScreen(Log, Screen);
                BoxStaticAdd(0, 0, ModeDesiredX - 1, ModeDesiredY - 1);

                PtrPal = PtrPalNormal;
                if (!FlagBlackPal)
                    FadeToBlack(PtrPal);

                FadeMenu = TRUE;
#else
                Credits(TRUE);
                PlayAcf("BABY");
                Image_LoadStretched(tmpFilePathScreen, Screen, PCR_MENU);
                CopyScreen(Screen, Log);
                // PlayAcf now leaves the screen black (original contract). Reveal the
                // win screen with its palette, the same PtrPalNormal the menu is drawn
                // with above; without this the composited image would present black.
                PtrPal = PtrPalNormal;
                FadeInTitlePicture();
                EscTimer = 0;
#endif
                break;

            case 2: // GameOver :(
                // Pour ne pouvoir ni reprendre la partie
                // ni la sauver
                firstloop = TRUE;
                EscTimer = 0;
                break;
            }

            if (ret == 1) // the picture is up again, in both builds
                s_titleBehind = TRUE;

            /* Not over the win screen: no scene under it. */
            ShadeSceneUnderMenu(ret != 1);

            if (!FadeMenu)
                PaletteSync(PtrPalNormal);

            HQ_PauseSamples();
            FlagShadeMenu = TRUE;
            gogame = FALSE;
            InitPlasmaMenu();

            MenuMouseAcquire();
        }

        BuildGameMainMenu(firstloop);

        InitDial(0); //     SYS

#ifdef CDROM
        PlayMusic(CD_TRACK_MENU, TRUE);
#endif

        HQ_StopSample();

        //              GetMultiText( 49, PleaseWait ) ;

        select = ChooseInGameMenu(!firstloop);
        switch (select) // num mess
        {
        case 1000: // <ESC>, on reprend la partie en cours
            if (firstloop) {
                firstloop = 2;
                break;
            }

        case 70: // reprendre partie
            if (!firstloop AND !GameInProgress AND !DemoSlide) {
                ChoicePalette();
                FlagPal = TRUE;
                InitDial(START_FILE_ISLAND + Island);
                HQ_ResumeSamples();

#ifdef CDROM
                StopMusic();
#endif

                RestoreClipWindow();
                GpuRenderer_FlattenEnd(Log, Screen, (U32)ModeDesiredX, (U32)ModeDesiredY);
                FlagFade = FALSE;
                gogame = TRUE;
                RestoreTimer();
            } else {
                GetSavePath(tmpFilePathSave, ADELINE_MAX_PATH, CURRENTSAVE_FILENAME);
                char memogamepathname[ADELINE_MAX_PATH];

                strcpy(memogamepathname, GamePathname);
                strcpy(GamePathname, tmpFilePathSave);
                if (!ExistsFileOrDir(tmpFilePathSave))
                    strcpy(GamePathname, memogamepathname);
                else if (!LoadGameCheck()) {
                    strcpy(GamePathname, memogamepathname);
                    PlayErrorSample();
                } else {
                    char memoplayername[256];

                    DemoSlide = FALSE;

                    strcpy(memoplayername, PlayerName);

                    StopMusic();

                    firstloop = FALSE;
                    strcpy(PlayerName, CURRENTSAVE_NAME);
                    GpuRenderer_FlattenEnd(NULL, NULL, (U32)ModeDesiredX, (U32)ModeDesiredY);
                    InitGame(-1);
                    ChangeCube();

#ifdef DEMO
                    // Grosse rustine pour savoir dans quelle
                    // sauvegarde on se trouve
                    switch (NumCube) {
                    case 183:
                    case 184:
                        CurrentDemoSave = 1;
                        break;

                    case 125:
                        CurrentDemoSave = 2;
                        break;

                    default:
                        CurrentDemoSave = 0;
                    }

                    NewDemoSave = CurrentDemoSave;
                    FlagShowEndDemo = FALSE;
#endif

                    CopyScreen(Log, ScreenAux);

                    RestoreTimer();
                    SaveTimer();
                    AffScene(AFF_ALL_NO_FLIP);
                    FixeCinemaMode(FALSE);
                    CopyScreen(Log, Screen);

                    // au cas ou le mec meurre avant de faire <ESC>
                    CurrentSaveGame();

                    BoxReset(); // pas de flip

                    // Zoom starts from the floated preview box (must match the
                    // SAVE_THUMB_X, 10 + UI_VCENTER_OFS draw site above), or
                    // the new menu's.
                    s_loadFromPage = MenuSystemChoice == MENU_SYSTEM_LBA2CC;
                    GameMenu_ZoomLoaded(10 + UI_VCENTER_OFS);

                    HQ_ResumeSamples();
                    RestoreTimer();

                    FlagFade = FALSE;
                    RestartRainSample = TRUE;

                    strcpy(PlayerName, memoplayername);
                    strcpy(GamePathname, memogamepathname);

                    gogame = TRUE;
                    EscTimer = 0;
                }
            }
            break;

        case 71: // newgame
#ifdef DEMO
            FlagShowEndDemo = FALSE;
            SetDemoSaveGame(0);
            goto load_game;
#else
            firstloop = FALSE;
            strcpy(PlayerName, "");
            PtrPal = PtrPalNormal;
            StopMusic();
            GpuRenderer_FlattenEnd(Log, Screen, (U32)ModeDesiredX, (U32)ModeDesiredY);
            InitGame(1);
            Introduction();
            HQ_StopSample();
            HQ_ResumeSamples();
            FlagFade = TRUE;
            gogame = TRUE;
            EscTimer = 0;
            break;
#endif

        case GAME_CHOICE_LOAD_TAKEN: // chosen on the new menu's Load game page
            s_loadFromPage = TRUE;
            goto load_game;

        case 72: // load
            switch (ChoosePlayerName(41, FALSE, FALSE)) {
            case 0:
                CopyScreen(Screen, Log);
                if (FlagShadeMenu)
                    ShadeBoxBlk(0, 0, (S32)ModeDesiredX - 1, (S32)ModeDesiredY - 1, SCREEN_SHADE_LVL);
                BoxStaticAdd(0, 0, (S32)ModeDesiredX - 1, (S32)ModeDesiredY - 1);
                break;

            default: // load game
            load_game:
                firstloop = FALSE;
                DemoSlide = FALSE;
                StopMusic();
                GpuRenderer_FlattenEnd(NULL, NULL, (U32)ModeDesiredX, (U32)ModeDesiredY);
                InitGame(-1);
                ChangeCube();

#ifdef DEMO
                TakeAllDarts();
#endif

                CopyScreen(Log, ScreenAux);

                RestoreTimer();
                SaveTimer();
                AffScene(AFF_ALL_NO_FLIP);
                FixeCinemaMode(FALSE);
                CopyScreen(Log, Screen);

                // au cas ou le mec meurre avant de faire <ESC>
                CurrentSaveGame();

                BoxReset(); // pas de flip

                GameMenu_ZoomLoaded(SAVE_THUMB_Y);

                HQ_ResumeSamples();
                RestoreTimer();

                FlagFade = FALSE;

                gogame = TRUE;
                EscTimer = 0;
                break;
            }
            break;

        case 73: // Save Game
            if (!firstloop) {
                savenewcube = NewCube;

                if (ChoosePlayerName(42, FALSE, TRUE)) {
                    S32 saved;
                    NumVersion = NUM_VERSION | SAVE_COMPRESS;
                    CopyScreen(Screen, Log);
                    saved = SaveGame(TRUE);
                    FinishSaveRename(saved);
                    HQ_ResumeSamples();
                    UnsetClipWindow();

                    // Feedback: chime + brief overlay, skippable, or the error
                    // sound and "Save failed". See ShowSaveConfirmation.
                    ShowGameSaveResult(saved);
                }

                CopyScreen(Screen, Log);

                ShadeBoxBlk(0, 0, (S32)ModeDesiredX - 1, (S32)ModeDesiredY - 1, SCREEN_SHADE_LVL);
                NewCube = savenewcube;
                BoxStaticAdd(0, 0, (S32)ModeDesiredX - 1, (S32)ModeDesiredY - 1);
                RestoreTimer();
            }
            break;

        case 74: // Options
            CopyScreen(Screen, Log);
            BoxStaticAdd(0, 0, (S32)ModeDesiredX - 1, (S32)ModeDesiredY - 1);
            OptionsMenu(TRUE);
            break;

        case 75: // quitter
            FadeToBlack(PtrPalNormal);
            Cls();
            BoxUpdate();
            flag = 1;
            break;

#ifdef DEBUG_TOOLS
        // Gestion des sauvegardes de bugs
        case 2000: // chargement d'un bug
            switch (ChoosePlayerName(41 | 0x80000000, FALSE, FALSE)) {
            case 0:
                CopyScreen(Screen, Log);
                if (FlagShadeMenu)
                    ShadeBoxBlk(0, 0, (S32)ModeDesiredX - 1, (S32)ModeDesiredY - 1, SCREEN_SHADE_LVL);
                BoxStaticFullflip();
                break;

            default: // load game
                firstloop = FALSE;
                DemoSlide = FALSE;
                StopMusic();
                GpuRenderer_FlattenEnd(NULL, NULL, (U32)ModeDesiredX, (U32)ModeDesiredY);
                InitGame(-1);
                ChangeCube();

                CopyScreen(Log, ScreenAux);

                RestoreTimer();
                SaveTimer();
                AffScene(AFF_ALL_NO_FLIP);
                FixeCinemaMode(FALSE);
                CopyScreen(Log, Screen);

                // au cas ou le mec meurre avant de faire <ESC>
                CurrentSaveGame();

                BoxReset(); // pas de flip

                ZoomSavedGame(SAVE_THUMB_X, SAVE_THUMB_Y);

                HQ_ResumeSamples();
                RestoreTimer();

                FlagFade = FALSE;

                gogame = TRUE;
                EscTimer = 0;
                break;
            }
            break;

        case 2001: // sauvegarde d'un bug
            if (!firstloop) {
                savenewcube = NewCube;

                if (ChoosePlayerName(42 | 0x40000000, FALSE, TRUE)) {
                    NumVersion = NUM_VERSION | SAVE_COMPRESS;
                    CopyScreen(Screen, Log);
                    S32 saved = SaveGame(TRUE);
                    NewCube = savenewcube;
                    HQ_ResumeSamples();
                    ShowSaveConfirmation(saved ? MENU_LABEL_BUG_SAVED : MENU_LABEL_SAVE_FAILED);
                }

                CopyScreen(Screen, Log);

                ShadeBoxBlk(0, 0, (S32)ModeDesiredX - 1, (S32)ModeDesiredY - 1, SCREEN_SHADE_LVL);
                NewCube = savenewcube;
                BoxStaticFullflip();
                RestoreTimer();
            }
            break;
#endif
        }
    }
    MenuMouseRelease();
    return FALSE;
}

/*══════════════════════════════════════════════════════════════════════════*
       █▀▀▀▀ █▀▀▀█ █▄ ▄█ █▀▀▀▀       █▀▀▀▀ █   █ █▀▀▀█  █    █▀▀▀▀ █▀▀▀▀
       ██ ▀█ ██▀▀█ ██▀ █ ██▀▀        ██    ██▀▀█ ██  █  ██   ██    ██▀▀
       ▀▀▀▀▀ ▀▀  ▀ ▀▀  ▀ ▀▀▀▀▀ ▀▀▀▀▀ ▀▀▀▀▀ ▀▀  ▀ ▀▀▀▀▀  ▀▀   ▀▀▀▀▀ ▀▀▀▀▀
 *══════════════════════════════════════════════════════════════════════════*/
/*──────────────────────────────────────────────────────────────────────────*/
/*──────────────────────────────────────────────────────────────────────────*/

/* Long enough to outlast any chosen line, so the press is still down when the main loop
   next polls; Control_KeyClear below ends it rather than letting it run out. */
#define ASKCHOICE_PRESS_POLLS 100000

/* Harness drive state -- see AskChoice_RequestDrive() in GAMEMENU.H. Both zero in
   normal play, which is every path that does not go through `ui askchoice`. */
static U32 s_askchoice_pick_key = 0;
static U32 s_askchoice_press_key = 0;
static U32 s_askchoice_line_polls = 0;

U32 AskChoice_LastLinePolls(void) {
    return s_askchoice_line_polls;
}

void AskChoice_RequestDrive(U32 pickScancode, U32 pressScancode) {
    s_askchoice_pick_key = pickScancode;
    s_askchoice_press_key = pressScancode;
}

void GameAskChoice(S32 nummess) {
    const UiScaleHold sameScale;
    S32 n;

    GameChoiceMenu[0] = 0;
    GameChoiceMenu[1] = GameNbChoices;
    GameChoiceMenu[2] = 0;
    GameChoiceMenu[3] = (U16)(START_FILE_ISLAND + Island);
    for (n = 0; n < GameNbChoices; n++)
        MenuSetEntry(GameChoiceMenu, n, 0 /* plain button */, GameListChoice[n]);

    MyDial(nummess);

    InitPlasmaMenu();

    MenuMouseAcquire();

    /* Land the pick a few polls in: DoGameMenu latches whatever is held when it
       opens, so a key already down when we get here would be masked, not seen.
       A refused arm would leave DoGameMenu waiting for a selection that never comes,
       which surfaces as a hung run rather than a diagnosis, so say so here. */
    if (s_askchoice_pick_key && !Control_KeyHold(s_askchoice_pick_key, 8, 6))
        Log_Warn("askchoice: could not arm the pick key (scancode %u)",
                 (unsigned)s_askchoice_pick_key);

    if (DoGameMenu(GameChoiceMenu) != 1000)
        GameChoice = GameListChoice[GameChoiceMenu[0]]; // ret num mess
    else {
        GameChoice = GameListChoice[0]; // ESC

        // redessine curseur
        GameChoiceMenu[0] = 0;
        DrawGameMenu(GameChoiceMenu, FALSE);
    }

    ClearPlasmaMenu();

    MenuMouseRelease();

    InitWaitNoKey();
    InitWaitNoInput(I_FIRE | I_ACTION | I_MENUS);

#ifdef CDROM
    NumObjSpeak = NUM_PERSO;
    Speak(GameChoice);
    MyGetInput();
    /* A fresh press, mid-line: held from just after playback starts, past the arm
       above, and long enough to still be down when the main loop next polls. Released
       below rather than left to expire, so it does not stay down for the rest of the
       session on a run that keeps going. */
    if (s_askchoice_press_key && !Control_KeyHold(s_askchoice_press_key, 4, ASKCHOICE_PRESS_POLLS))
        Log_Warn("askchoice: could not arm the press key (scancode %u)",
                 (unsigned)s_askchoice_press_key);
    U32 linepolls = Control_KeyPollCount();
    while (TestSpeak() AND(MyKey != K_ESC AND !(Input & I_MENUS)))
        MyGetInput(); // Wait until silence
    StopSpeak();      // Security
    /* Below StopSpeak so the two aligned trailing comments above stay adjacent; it costs
       nothing, since StopSpeak does not poll input. */
    s_askchoice_line_polls = Control_KeyPollCount() - linepolls;

    // Swallow the press that ended the line. Without this the same held Menus/Esc is
    // read a second time by the main loop once the life script unwinds, so skipping the
    // line also opens the main menu. Dial() and MyDial() consume after their identical
    // skip loops; this path only armed before Speak(), and that arm cannot cover a key
    // pressed later -- NoRepeatInput masks a bit only while it stays held.
    InitWaitNoKey();
    InitWaitNoInput(I_FIRE | I_ACTION | I_MENUS);
#endif

    /* One scenario per arming, like the capture hooks. Control_KeyClear lifts the press
       as well as forgetting it: the hold is deliberately longer than the line, so without
       this the key stays down after the verb returns. */
    if (s_askchoice_pick_key || s_askchoice_press_key)
        Control_KeyClear();
    Canvas_BeginFrame(); // the question, which stayed up over its choices (MyDial)
    AskChoice_RequestDrive(0, 0);
}

/*══════════════════════════════════════════════════════════════════════════*
             █▀▀▀▀ █▀▀▀█ █▄ ▄█ █▀▀▀▀       █▀▀▀█ █   █ █▀▀▀▀ █▀▀▀█
             ██ ▀█ ██▀▀█ ██▀ █ ██▀▀        ██  █ ██ ▄▀ ██▀▀  ██▀█▀
             ▀▀▀▀▀ ▀▀  ▀ ▀▀  ▀ ▀▀▀▀▀ ▀▀▀▀▀ ▀▀▀▀▀ ▀▀▀   ▀▀▀▀▀ ▀▀  ▀
 *══════════════════════════════════════════════════════════════════════════*/
/*──────────────────────────────────────────────────────────────────────────*/

#define GAMEOVER_ZOOM_TEMPO 1000
#define GAMEOVER_TEMPO 3 * 1000

#define GAMEOVER_MINZOOM 5000
#define GAMEOVER_MAXZOOM 200

void GameOver() {
    S16 *ptr3do;
    S32 zoom;
    U32 chrono;
    char tmpFilePath[ADELINE_MAX_PATH];

    HQ_StopSample();

    if (ListVarGame[160] > 0) {
        SaveTimer();

        if (!FlagBlackPal)
            FadeToBlack(PtrPal);

        PlayAcf("DELUGE");

        if (CubeMode == CUBE_INTERIEUR) {
            InitGrille(NumCube);
        }
        RazListPartFlow();
        ChoicePalette();

        RestoreTimer();
        FlagFade = TRUE;
        AffScene(AFF_ALL_NO_FLIP);
        CopyScreen(Log, Screen);
        BoxBlit();
        BoxReset();
    } else {
        BackupScreen(FALSE);
        CopyScreen(Log, Screen);
        BoxReset();
    }

    PaletteSync(PtrPal);

    GetResPath(tmpFilePath, ADELINE_MAX_PATH, RESS_HQR_NAME);
    ptr3do = (S16 *)LoadMalloc_HQR(tmpFilePath, RESS_GAME_OVER);
    if (!ptr3do)
        return;
    if (LBA_BIG_ENDIAN)
        ObjectBodyFromLE(ptr3do, (S32)HQF_ResSize(tmpFilePath, RESS_GAME_OVER));

    // lance un sample ou music de game over ??

    zoom = GAMEOVER_MINZOOM;

    SetProjection((S32)ModeDesiredX / 2, (S32)ModeDesiredY / 2, 128, 200, 200);
    SetFollowCamera(0, 0, 0, 0, 0, 0, zoom);
    SetLightVector(0, 0, 0);

    ManageTime();
    chrono = TimerRefHR;

    // Magouille pour precharger le sample
    if (SamplesEnable) {
        HQRGetDelFunc = DelBlocHQRSample;
        GivePtrSample(SAMPLE_GAME_OVER, NULL);
        HQRGetDelFunc = NULL;
    }

    MyGetInput();

    while ((MyKey != K_ESC AND !(Input & I_MENUS)) AND(TimerRefHR - chrono <= GAMEOVER_ZOOM_TEMPO)) {
        /* The BoxUpdate below sits inside two conditionals, so it is not a clock source
           this loop can rely on: with the body fully clipped nothing presents and the
           deadline never arrives. Mint the step here instead (docs/TIMING.md). */
        Timer_FixedDtPumpPolled();
        ManageTime();
        MyGetInput();

        zoom = BoundRegleTrois(GAMEOVER_MINZOOM, GAMEOVER_MAXZOOM,
                               GAMEOVER_ZOOM_TEMPO, TimerRefHR - chrono);

        SetFollowCamera(0, 0, 0, 0, 0, 0, zoom);

        UnsetClip();

        if (BodyDisplay(0, 0, 0, 0, 0, 0, ptr3do)) {
            // Objet pas tout clippé
            SetClip(ScreenXMin, ScreenYMin, ScreenXMax, ScreenYMax);
            if (ClipXMin <= ClipXMax
                                AND ClipYMin <= ClipYMax) {
                BoxMovingAdd(ClipXMin, ClipYMin, ClipXMax, ClipYMax);
                BoxUpdate();
            }
        }
    }

    HQ_MixSample(SAMPLE_GAME_OVER, 0x1000, 2000, 1, 64, 127);

    SetFollowCamera(0, 0, 0, 0, 0, 0, zoom);

    UnsetClip();

    if (BodyDisplay(0, 0, 0, 0, 0, 0, ptr3do)) {
        // Objet pas tout clippé
        SetClip(ScreenXMin, ScreenYMin, ScreenXMax, ScreenYMax);
        if (ClipXMin <= ClipXMax
                            AND ClipYMin <= ClipYMax) {
            BoxStaticAdd(ClipXMin, ClipYMin, ClipXMax, ClipYMax);
            BoxUpdate();
        }
    }

    chrono = TimerRefHR + GAMEOVER_TEMPO;
    while ((TimerRefHR < chrono) AND(MyKey != K_ESC AND !(Input & I_MENUS))) {
        /* Non-presenting wait that polls: mint its own time (docs/TIMING.md). */
        Timer_FixedDtPumpPolled();
        ManageTime();
        MyGetInput();
    }

    UnsetClip();
    Free(ptr3do);

    PtrInit3DView();

    FadeToBlack(PtrPal);

    PtrPal = PtrPalNormal;
    FadeMenu = TRUE;

    UnsetClip();
}

/*══════════════════════════════════════════════════════════════════════════*
                            █   █ █▀▀▀▀ █     █▀▀▀█
                            ██▀▀█ ██▀▀  ██    ██▀▀▀
                            ▀▀  ▀ ▀▀▀▀▀ ▀▀▀▀▀ ▀▀
 *══════════════════════════════════════════════════════════════════════════*/
/*──────────────────────────────────────────────────────────────────────────*/
/*
void    Help( U8 flaggame )
{
        if( !flaggame ) // appelé depuis les menus
        {
                SaveTimer() ;

                FlagFade = FALSE ;

                EffectPcx( PCR_HELP/2, (U8*)Log, 0, flaggame ) ;

                WaitNoInput()   ;
                WaitInput()     ;
                FadeToBlack( PalettePcx ) ;
                CopyScreen( Screen, Log ) ;
                if( FlagShadeMenu )     ShadeBoxBlk( 0, 0, (S32)ModeDesiredX - 1, (S32)ModeDesiredY - 1, SCREEN_SHADE_LVL ) ;
                BoxStaticFullflip() ;
                FadeMenu = TRUE ;
                RestoreTimer()  ;
        }
        else    EffectPcx( PCR_HELP/2, (U8*)Screen, 0, flaggame ) ;
}
*/

/*══════════════════════════════════════════════════════════════════════════*
                   █▀▀▀▀ █▀▀▀█ █▀▀▀▀ █▀▀▀▄  █    ▀▀█▀▀ ██▀▀▀
                   ██    ██▀█▀ ██▀▀  ██  █  ██     ██  ▀▀▀▀█
                   ▀▀▀▀▀ ▀▀  ▀ ▀▀▀▀▀ ▀▀▀▀   ▀▀     ▀▀  ▀▀▀▀▀
 *══════════════════════════════════════════════════════════════════════════*/
/*──────────────────────────────────────────────────────────────────────────*/

void Credits(S32 mode) {
    char tmpFilePath[ADELINE_MAX_PATH];

    SaveTimer();

    //      FadeToBlack( PtrPalNormal ) ;

    WaitNoInput();

    SaveCamera();

    /* Endgame transition can leave audio playing and PtrPal unset (issue #65).
       Mirror the safety prologue PlayAcf uses so GamePlayCredits has valid
       prerequisites regardless of caller (endgame win path or console). */
    StopMusic();
    HQ_PauseSamples();
    if (!PtrPal)
        PtrPal = PtrPalNormal;

    /* GamePlayCredits stomps several gameplay-relevant buffers because the
       original game never returned to play after credits. To make console
       invocation safe mid-game, save/restore them around the call. (issue #65)

         * PtrZBuffer's backing buffer aliases BufCube + BufferBrick (the cube
           grid and brick library — see MEM.CPP:187). Credits memsets it and
           renders Z into it, destroying the cube state.
         * BufferAnim holds animation frame state for ALL game objects.
           InitObjects() resets it; credits writes its own animation state
           into the buffer, so any in-game T_OBJ_3D with LastOfsIsPtr=1 holds
           pointers into now-stale data.

       GameInProgress is FALSE during MainLoop (set TRUE only after this
       function), so it is not a usable gate. Always save; cost is one malloc
       + memcpy round trip per buffer, ~1 ms total. */
    U8 *zbufSave = NULL;
    U32 zbufSize = (U32)ListMem[MEM_PTR_ZBUFFER].Size;
    if (zbufSize && PtrZBuffer) {
        zbufSave = (U8 *)malloc(zbufSize);
        if (zbufSave)
            memcpy(zbufSave, PtrZBuffer, zbufSize);
    }
    extern U8 *PtrLib3DBufferAnim; /* LIB386/ANIM/LIBINIT — local extern to avoid header churn */
    U8 *animSave = NULL;
    U8 *animCursorSave = NULL;
    if (BufferAnim) {
        animSave = (U8 *)malloc(SIZE_BUFFER_ANIM);
        if (animSave)
            memcpy(animSave, BufferAnim, SIZE_BUFFER_ANIM);
        animCursorSave = PtrLib3DBufferAnim;
    }

    /* Suppress console toggle for the duration of the credits sequence:
       opening the console mid-credits side-effects palette and screen state
       Credits doesn't expect, and there's no useful interaction during a
       cinematic. Mirrors the gating already in place around SlideShow(). */
    Console_SetSlideShowActive(1);

    GetResPath(tmpFilePath, ADELINE_MAX_PATH, CREDITS_HQR_NAME);
    /* The credits draw their models with the Z-buffered fillers in a loop of
       their own. Under a GPU renderer those go to the software fillers too,
       into Log with the rest of the credits, over a black target. */
    GpuRenderer_SetSoftwarePolys(1);
    GpuRenderer_SetSceneClearIndex(0);
    GpuRenderer_ClearFBO();
    GamePlayCredits(tmpFilePath, mode);
    GpuRenderer_SetSoftwarePolys(0);

    Console_SetSlideShowActive(0);

    if (zbufSave) {
        memcpy(PtrZBuffer, zbufSave, zbufSize);
        free(zbufSave);
    }
    if (animSave) {
        memcpy(BufferAnim, animSave, SIZE_BUFFER_ANIM);
        free(animSave);
        /* end_credits already re-installed the game's body/anim callbacks via
           InitObjects(BufferAnim, …) but reset the bump cursor to the start.
           Restore the cursor too, so subsequent ObjectInitAnim allocations
           don't alias frame slots already referenced by in-game T_OBJ_3D's
           with LastOfsIsPtr=1. */
        PtrLib3DBufferAnim = animCursorSave;
    }

    /* Mirror HoloMap's gameplay-restore tail (HOLOGLOB.CPP:1186-1199): re-bind
       the per-cube 3D function-pointer table (PtrWorldColBrick, PtrDoAnim, …)
       and force a full screen flip on the next frame. Without this, returning
       to MainLoop renders against credits' projection/fog/filler globals and
       the player character does not appear. */
    PtrInit3DGame();
    FlagFade = TRUE;
    FirstTime = AFF_ALL_FLIP;

    RestoreCamera();

    GameInProgress = TRUE;

    if (!mode) {
        GetResPath(tmpFilePath, ADELINE_MAX_PATH, SCREEN_HQR_NAME);
        Image_LoadStretched(tmpFilePath, Screen, PCR_MENU);
        CopyScreen(Screen, Log);
        BoxStaticFullflip();
    }

    FadeMenu = TRUE;

    WaitNoInput();

    RestoreTimer();
}

/*──────────────────────────────────────────────────────────────────────────*/

/* Harness capture state — see SlideShow_RequestCapture() in GAMEMENU.H. When
   armed, SlideShow's main loop breaks out after the first frame's Dial returns
   (Dial itself does the frame write via Dial_RequestCapture, which we arm
   alongside this flag). Same compose pattern as Menu_*Capture / Inv_*Capture. */
static int s_slideshow_capture_active = 0;

void SlideShow_RequestCapture(const char *path) {
    if (!path || !path[0]) {
        s_slideshow_capture_active = 0;
        Dial_RequestCapture(NULL);
        return;
    }
    s_slideshow_capture_active = 1;
    /* The actual frame write happens inside Dial's typewriter loop — same hook
       used by `ui dialog`. We just need to break out of the slideshow loop
       after that fires so the harness doesn't iterate the remaining shots. */
    Dial_RequestCapture(path);
}

// SlideShow de screenshots
S32 SlideShow(void) {
    U8 pal[768 + RECOVER_AREA];
    S32 n;
    S32 endtimer;
    U32 nbshots;
    U32 handle;
    S32 ret = TRUE;
    S32 memofirsttime = FirstTime;
    U8 fadepal = FALSE;
    U8 memobulle = Bulle;
    U8 memocoul;
    char tmpScrshotFilePath[ADELINE_MAX_PATH];

    // recupere nombre de screen shot dans le .HQR directement
    GetResPath(tmpScrshotFilePath, ADELINE_MAX_PATH, SCRSHOT_HQR_NAME);
    handle = OpenRead(tmpScrshotFilePath);
    if (handle) {
        U8 raw[4];
        Read(handle, raw, 4);
        nbshots = ReadLE_S32(raw);
        nbshots = ((nbshots / 4) - 1) / 2; // /2 car il y a aussi les palettes
        Close(handle);
    } else
        return TRUE;

    InitDial(2); // pour les textes sur les screen shots

    /* Prevent opening console during slideshow frames (no stable gameplay buffers/callback flow there). */
    Console_SetSlideShowActive(1);
    Bulle = FALSE;
    /* (under a GPU renderer the present shows the target through Log's index 0, and the stills' black would show the last 3D frame: the
       target is cleared black under them, as the credits clear it; the game draws the next frame whole after) */
    GpuRenderer_SetSceneClearIndex(0);
    GpuRenderer_ClearFBO();

    /* The slideshow renders centred 4:3 PCX stills with story text on top.
       Setting Dial_Letterbox keeps the dialog box inside the picture's 4:3
       region instead of stretching into the black sidebars at wider widths. */
    S32 memoDialLetterbox = Dial_Letterbox;
    Dial_Letterbox = 1;

#ifdef DEMO
    FlagSlideShow = TRUE; // pour les tempos des messages
#endif

    FirstTime = AFF_OBJETS_NO_FLIP;

    memocoul = ListObjet[NUM_PERSO].CoulObj;
    ListObjet[NUM_PERSO].CoulObj = 0;

    NumObjDial = NUM_PERSO;

    Init3DView();

    for (n = 0; n < nbshots; n++) {
        InitWaitNoKey();

        FadeToBlack(PtrPal);

        // charge image — clear to black first so widescreen sidebars don't keep
        // stale pixels (FadeToBlack only fades the palette). No-op at 640x480.
        // Fitted to the frame or at its own size (PictureSize, #429).
        memset(Log, 0, (size_t)ModeDesiredX * (size_t)ModeDesiredY);
        Image_LoadFitted(tmpScrshotFilePath, Log, (n * 2), PictureSize);

        // on peut pas afficher le logo LBA2 car il est dans la palette
        // du jeu
        //		AffGraph( 0, 639-105, 3, HQR_Get(HQRPtrSprite,11) ) ;

        Dial(START_SLIDESHOW_TEXT + n, FALSE);

        /* Harness: SlideShow_RequestCapture arms a one-shot frame write in
           Dial above. After it fires, exit cleanly without iterating remaining
           shots so the harness's --exit can finish promptly. */
        if (s_slideshow_capture_active) {
            s_slideshow_capture_active = 0;
            ret = FALSE;
            break;
        }

        // charge palette
        Load_HQR(tmpScrshotFilePath, pal, (n * 2) + 1);

        // reforce en blanc la couleur 12
        pal[12 * 3] = 255;
        pal[12 * 3 + 1] = 255;
        pal[12 * 3 + 2] = 255;

        BoxStaticFullflip();
        FadeToPal(pal);

        fadepal = TRUE;
        PtrPal = pal;

        ManageTime();
        endtimer = TimerRefHR + 4 * 1000;

        while ((TimerRefHR < endtimer) AND !MyKey) {
            /* Non-presenting wait that polls: mint its own time (docs/TIMING.md). */
            Timer_FixedDtPumpPolled();
            ManageTime();
            MyGetInput();
        }

        if (MyKey == K_ESC OR(Input & I_MENUS)) {
            ret = FALSE;
            break;
        }

        if (MyKey == K_D)
            break;
    }

    FirstTime = memofirsttime;
    Bulle = memobulle;
    ListObjet[NUM_PERSO].CoulObj = memocoul;

#ifdef DEMO
    FlagSlideShow = FALSE;
#endif

    InitDial(0);

    if (fadepal) {
        FadeToBlack(pal);
        PtrPal = PtrPalNormal;
    }

    GameInProgress = TRUE; // pour recharger la partie en cours

    /* Restore normal console availability once slideshow exits. */
    Console_SetSlideShowActive(0);
    Dial_Letterbox = memoDialLetterbox;
    Renderer_OweRedraw();
    return ret;
}

// Enter "canned demo" mode (SHIFT+D from the main menu, the idle attract trigger, the
// SlideDemo debug entry, and the harness --demo flag all funnel through here). The
// actual RNG-seed pinning happens in ChangeCube via Demo_RngSeed(DemoSlide, ..., NewCube)
// -- while DemoSlide is set, the cube number is the seed instead of TimerRefHR,
// so the reel reproduces on every host regardless of wall-clock pace. The earlier
// "zero TimerRefHR here" approach (PR #249) only worked under --fixed-dt because
// ManageTime() runs between this call and the first ChangeCube on the SHIFT+D /
// idle-attract path and banks (SDL_GetTicks() - LastTime) right back into TimerRefHR.
// The TimerRefHR = 0 line remains as cheap defense-in-depth for any other clock-derived
// state read during the reel (currently none we know of; cheap to keep). See issue #176.
void BeginDemoSlide(void) {
    TimerRefHR = 0;
    DemoSlide = TRUE;
}

void SlideDemo(int argc, char *argv[]) {
    S32 aff = TRUE;
    U32 cubedeb = 5;

#ifdef DEBUG_TOOLS
    if (argc > 1)
        cubedeb = atoi(argv[1]);
#else
    argc = argc; // pour virer warning
    argv = argv;
#endif

    BeginDemoSlide();

    FOREVER {
        if (!BumperLogo()) {
            aff = FALSE;
            break;
        }

        InitGame(1);
        NewCube = cubedeb;

        FlagFade = TRUE;

        if (!MainLoop())
            break;

        if (!SlideShow())
            break;

        //#ifdef        CDROM
        //              StopMusicCD() ;
        //#endif

        FadeToBlack(PtrPal);
        Cls();
        BoxUpdate();

        //              Credits(?) ;

        if (!AdelineLogo())
            break;
    }

    FadeToBlack(PtrPal);
    //#ifdef        CDROM
    //      StopMusicCD() ;
    //#endif

    if (aff)
        BumperLogo();
}

/*──────────────────────────────────────────────────────────────────────────*/

S32 AdelineLogo(void) {
    char tmpFilePath[ADELINE_MAX_PATH];
    U32 endtimer;
    S32 ret = TRUE;
    //      S32     volume ;

    GetResPath(tmpFilePath, ADELINE_MAX_PATH, SCREEN_HQR_NAME);
    // FillFromEdge: the Adeline logo PCX has a white background that
    // should extend across the framebuffer at widescreen, not be
    // black-cropped to the centred 640. Sampling the PCX's top-left
    // pixel picks up its white-index regardless of which palette
    // entry holds white. No-op at 640x480.
    if (!Image_LoadFittedFillFromEdge(tmpFilePath, Log, PCR_LOGO, PictureSize))
        TheEndCheckFile(tmpFilePath);

    if (!Load_HQR(tmpFilePath, PalettePcx, PCR_LOGO + 1))
        TheEndCheckFile(tmpFilePath);

    PtrPal = PalettePcx;

    Palette(PalettePcx);

    //      volume = RegleTrois( 0, SampleVolume, 127, 127 ) ;
    // ATTENTION: déborde sur ScreenAux (voir MEM.CPP) !!!!!!!
    //      GetResPath(tmpFilePath, ADELINE_MAX_PATH, SAMPLES_HQR_NAME);
    //      if( Load_HQR( tmpFilePath, PtrZBuffer, SAMPLE_LOGO ) )
    {
        S32 timer;

        // pause permettant d'attendre (a peu près) la synchro ecran !
        ManageTime();
        timer = TimerSystemHR + 1000; /* the wall clock: no event is read here to start a stopped game clock */

        while (TimerSystemHR <= timer) {
            ManageTime();
        }

        //              PlaySample( PtrZBuffer, SAMPLE_LOGO, 0x1000, 1, volume, 64 ) ;
    }

    InitWaitNoKey();

    PlayMusic(MUSIC_LOGO, TRUE);

    BoxStaticFullflip();

    ManageTime();
    endtimer = TimerRefHR + 3 * 1000; // 3s
    while ((TimerRefHR <= endtimer OR IsStreamPlaying()) AND !MyKey) {
        ManageTime();
        MyGetInput();
        if (FlagMenuMouse && (Click & 1))
            break;
    }
    if (MyKey == K_ESC OR(Input & I_MENUS))
        ret = FALSE;

    FlagBlackPal = FALSE;
    FadeToBlack(PalettePcx);

    ManageTime();
    endtimer = TimerRefHR + 1 * 1000;
    while (TimerRefHR <= endtimer AND !MyKey) {
        ManageTime();
        MyGetInput();
        if (FlagMenuMouse && (Click & 1))
            break;
    }
    if (MyKey == K_ESC OR(Input & I_MENUS))
        ret = FALSE;

    FadeOutVolumeMusic();
    StopMusic();

#ifdef CDROM
    SetVolumeCD(CDVolume);
#endif
    SetVolumeJingle(JingleVolume);

    //      HQ_StopSample() ;
    //      StopMusic() ;

    // ATTENTION: La music du logo est stoppée plus tard (Dans MainGameMenu())

    return ret;
}

/*──────────────────────────────────────────────────────────────────────────*/

S32 ShowLogo(S32 numscr, S32 nsec) {
    U32 endtimer;
    S32 ret = TRUE;
    char tmpFilePath[ADELINE_MAX_PATH];

    GetResPath(tmpFilePath, ADELINE_MAX_PATH, SCREEN_HQR_NAME);
    // Wider than the picture, the sides take its edge's colour, as the Adeline logo's do: each
    // distributor's logo is on one colour. A demo's own picture (3 * 2, DistribLogo) is not, and
    // keeps black sides. At 640x480 the picture covers all of either.
    U32 loaded;
    if (numscr == PCR_COMMUNITY) {
        loaded = CommunitySplash_Draw(PalettePcx);
    } else if (numscr == PCR_BUMPER OR numscr == PCR_ACTIVISION OR numscr == PCR_EA OR numscr == PCR_VIRGIN) {
        loaded = Image_LoadFittedFillFromEdge(tmpFilePath, Log, numscr, PictureSize);
    } else {
        memset(Log, 0, (size_t)ModeDesiredX * (size_t)ModeDesiredY);
        loaded = Image_LoadFitted(tmpFilePath, Log, numscr, PictureSize);
    }
    if (loaded
            AND(numscr == PCR_COMMUNITY OR Load_HQR(tmpFilePath, PalettePcx, numscr + 1))) {
        WaitNoInput();

        PtrPal = PalettePcx;

        BoxStaticFullflip();
        FadeToPal(PalettePcx);

        ManageTime();
        endtimer = TimerRefHR + nsec * 1000; // wait nsec

        while (TimerRefHR <= endtimer AND !MyKey) {
            /* Non-presenting wait that polls: mint its own time (docs/TIMING.md). */
            Timer_FixedDtPumpPolled();
            ManageTime();
            MyGetInput();
            if (FlagMenuMouse && (Click & 1))
                break;
        }

        if (MyKey == K_ESC OR(Input & I_MENUS))
            ret = FALSE;

        FadeToBlack(PalettePcx);
    }

    return ret;
}

/*──────────────────────────────────────────────────────────────────────────*/

void DistribLogo(void) {
#ifdef DEMO
    /* Bumper 3 Distributeurs. Not gated on Distrib_ShowSplash: the demo's
       bumper is part of its own presentation and owes nothing to
       DistribVersion, and the splash default is off for anything that declares
       no release, which is every demo tree. */
    ShowLogo(3 * 2, 5);
#else
    /* Which publisher a release was licensed to show is not a fact about its
       assets, so a value the data supplied does not get to put a logo in front
       of anyone. Distrib_Resolve decides; see DISTRIB.H. */
    if (!Distrib_ShowSplash()) {
        return;
    }

    // depend de la version
    switch (DistribVersion) {
    case ACTIVISION_VERSION:
    case ACTIVISION_SUD_VERSION:
        ShowLogo(PCR_ACTIVISION, 2);
        break;

    case EA_VERSION:
        ShowLogo(PCR_EA, 2);
        break;

    case VIRGIN_VERSION:
    case VIRGIN_ASIA_VERSION:
        ShowLogo(PCR_VIRGIN, 2);
        break;
    }
#endif
}

/*──────────────────────────────────────────────────────────────────────────*/

S32 BumperLogo(void) {
    /*	U32     endtimer ;
	S32     ret = TRUE ;
	chat    tmpFilePath[ADELINE_MAX_PATH];

	GetResPath(tmpFilePath, ADELINE_MAX_PATH, SCREEN_HQR_NAME);
	if( !Load_HQR( tmpFilePath, Log, PCR_BUMPER ) )
		TheEndCheckFile( tmpFilePath ) ;

	if( !Load_HQR( tmpFilePath, PalettePcx, PCR_BUMPER+1) )
		TheEndCheckFile( tmpFilePath ) ;

	WaitNoInput() ;

	PtrPal = PalettePcx ;

	BoxStaticFullflip() ;
	FadeToPal( PalettePcx ) ;

	ManageTime() ;
	endtimer = TimerRefHR + 3*1000 ;

	while( TimerRefHR<=endtimer AND !MyKey )
	{
		ManageTime() ;
		MyGetInput() ;
	}

	if( MyKey==K_ESC OR (Input&I_MENUS) )   ret = FALSE ;

	FadeToBlack( PalettePcx ) ;

	return ret ;
*/
    return (ShowLogo(PCR_BUMPER, 5));
}

/*──────────────────────────────────────────────────────────────────────────*/

#ifdef DEMO
void DemoLogo(void) {
    char string[MULTI_TEXT_MAX];
    S32 x0, y0, x1, y1;
    S32 endtimer;

    FlagBlackPal = FALSE;

    FadeToBlackAndSamples(PtrPal);
    BoxReset();
    Cls();

    strcpy(string, "      Demo  Version      ");
    ColorFont(LBAWHITE);

    // cadre
    x0 = UI_CENTER_X - SizeFont(string) / 2 - 50;
    x1 = UI_CENTER_X + SizeFont(string) / 2 + 50;
    y0 = (S32)ModeDesiredY / 2 - 25;
    y1 = (S32)ModeDesiredY / 2 + 25;
    //      ShadeBoxBlk( 0, 0, 639, 479, SCREEN_SHADE_LVL ) ;
    BackupAngles(x0, y0, x1, y1);
    ShadeBoxBlk(x0, y0, x1, y1, MENU_SHADE_LVL);
    DrawCadre(x0, y0, x1, y1, ALL_ANGLES);
    RestoreAngles(x0, y0, x1, y1);
    Font(x0 + 50, y0 + 7, string);
    BoxStaticFullflip();

    FadeToPal(PtrPal);

    InitWaitNoKey();

    ManageTime();
    endtimer = TimerRefHR + 2 * 1000;

    // wait a key or tempo
    while (TimerRefHR <= endtimer AND !MyKey) {
        /* Non-presenting wait that polls: mint its own time (docs/TIMING.md). */
        Timer_FixedDtPumpPolled();
        ManageTime();
        MyGetInput();
    }

    FadeToBlack(PtrPal);
    Cls();
    BoxUpdate();
    FlagBlackPal = FALSE;
}

/*──────────────────────────────────────────────────────────────────────────*/

void DemoBumper(void) {
    /*
	U8      pal[768+RECOVER_AREA] ;
	char    tmpFilePath[ADELINE_MAX_PATH];

	GetResPath(tmpFilePath, ADELINE_MAX_PATH, SCREEN_HQR_NAME);
	if( Load_HQR( tmpFilePath, Log, PCR_BUMPER )
	AND Load_HQR( tmpFilePath, pal, PCR_BUMPER+1 ) )
	{
		S32     endtimer ;

		WaitNoInput() ;

		FadeToBlack( PtrPal ) ;
		BoxStaticFullflip() ;
		FadeToPal( pal ) ;

		PtrPal = PtrPalNormal ;

		ManageTime() ;
		endtimer = TimerRefHR + 2*1000 ;

		while( (TimerRefHR<endtimer) AND !MyKey )
		{
			ManageTime() ;
			MyGetInput() ;
		}

		FadeToBlack( pal ) ;

		Load_HQR( tmpFilePath, Log, PCR_MENU ) ;
	}
*/
    /* ShowLogo leaves the bumper on screen, so the menu backdrop has to come
       back from screen.hqr before the caller flips. */
    char tmpFilePath[ADELINE_MAX_PATH];
    GetResPath(tmpFilePath, ADELINE_MAX_PATH, SCREEN_HQR_NAME);

    ShowLogo(PCR_BUMPER, 5);
    Load_HQR(tmpFilePath, Log, PCR_MENU);
}
#endif // DEMO

/*══════════════════════════════════════════════════════════════════════════*
                               █▀▀▀█ █▀▀▀▀ ▀▄ ▄▀
                               ██▀▀▀ ██     ▄▀▄
                               ▀▀    ▀▀▀▀▀ ▀   ▀
 *══════════════════════════════════════════════════════════════════════════*/
/*──────────────────────────────────────────────────────────────────────────*/
void EffectPcx(U8 numpcx, U8 *screen, U8 effect, U8 flagbcl) {
    char tmpFilePath[ADELINE_MAX_PATH];

    /* PCX cinematic: any dialog drawn over the centred PCX should letterbox to
       stay inside the picture's 4:3 region. The flag is scoped to this call —
       AffScene at the end (in the flagbcl branch) re-renders the gameplay
       scene, and subsequent Dial calls during normal play will see the
       restored original value. */
    S32 memoDialLetterbox = Dial_Letterbox;
    Dial_Letterbox = 1;

    SaveTimer();

    numpcx *= 2; // car il y a les palettes intercalées

    if (!FlagFade)
        FadeToBlackAndSamples(PtrPal);

    /* (under a GPU renderer the present shows the target through Log's index 0, and the picture's black would show the last 3D frame: the
       target is cleared black under it, as the credits clear it; the game draws the next frame whole after) */
    GpuRenderer_SetSceneClearIndex(0);
    GpuRenderer_ClearFBO();

    BoxReset(); // pour virer les boites de la scene
    Canvas_BeginPlay();

    // charge palette qui se trouve derriere dans le .HQR
    GetResPath(tmpFilePath, ADELINE_MAX_PATH, SCREEN_HQR_NAME);
    if (!Load_HQR(tmpFilePath, PalettePcx, numpcx + 1))
        TheEndCheckFile(tmpFilePath);

    switch (effect) {
    case PCX_FADE:
        /* Clear the whole framebuffer to black first: Image_LoadFitted only
           writes the picture's rectangle, so at widescreen the bars keep
           stale pixels that FadeToPal then re-indexes under the PCX palette
           (garbage margins). No-op at 640x480 — the image fills it. The
           picture is fitted to the frame, or left at its own size
           (PictureSize, #429). */
        memset(Log, 0, (size_t)ModeDesiredX * (size_t)ModeDesiredY);
        if (!Image_LoadFitted(tmpFilePath, Log, numpcx, PictureSize))
            TheEndCheckFile(tmpFilePath);

        BoxStaticFullflip();
        FadeToPal(PalettePcx);
        break;

    case PCX_V_SHADE: {
        /* Venetian-blind reveal: load the PCX into <screen> where the picture
           goes (Image_LoadFitted: fitted to the frame or at its own size, as
           in PCX_FADE), then copy bands of rows from <screen> to Log row by
           row to animate the reveal. CopyBlock src/dst coords are the
           picture's rectangle, so the reveal lines up with it; the bars stay
           whatever was already in Log. */
        S32 sy, r, top, next;
        int picW, picH, xOff, yOff;

        Video_ComputePictureRect((int)ModeDesiredX, (int)ModeDesiredY, (int)PictureSize, &picW, &picH, &xOff, &yOff);
        if (!Image_LoadFitted(tmpFilePath, screen, numpcx, PictureSize))
            TheEndCheckFile(tmpFilePath);

        PaletteSync(PalettePcx);

        /* The reveal below only copies the picture's region from <screen>
           into Log, so clear Log to black first or the widescreen bars show
           stale pixels under the new palette. At 640x480 the final frame
           is unchanged (the reveal fills the whole frame); the un-revealed
           bands now wipe in from black instead of the previous frame. */
        memset(Log, 0, (size_t)ModeDesiredX * (size_t)ModeDesiredY);

        /* Each step below marks from its band down to the bottom of the
           frame, so on frames taller than the picture the rows above it
           would never reach the screen and keep the previous scene. Mark
           them once; the first BoxUpdate presents them black. */
        if (yOff > 0)
            BoxStaticAdd(0, 0, (S32)ModeDesiredX - 1, yOff - 1);

        /* The original's 80 steps, one per 6 rows of the 640x480 picture,
           whatever its size on screen, so the reveal takes as long: each
           step copies its band's rows [top, next) and smears the band's last
           row down the rest of the picture. At the picture's own size that is
           the original's copy of rows y..y+4 and smear of row y+5 from itself
           down, frame for frame. */
        for (sy = 0; sy < IMAGE_AUTHORED_HEIGHT; sy += 6) {
            top = sy * picH / IMAGE_AUTHORED_HEIGHT;
            next = (sy + 6) * picH / IMAGE_AUTHORED_HEIGHT;
            if (next > picH)
                next = picH;

            if (next > top) {
                CopyBlock(xOff, yOff + top, xOff + picW - 1, yOff + next - 1, screen, xOff, yOff + top, Log);
                for (r = next; r < picH; r++)
                    CopyBlock(xOff, yOff + next - 1, xOff + picW - 1, yOff + next - 1, screen, xOff, yOff + r, Log);
            }

            BoxStaticAdd(0, yOff + top, (S32)ModeDesiredX - 1, (S32)ModeDesiredY - 1);
            WaitVideoSync();
            BoxUpdate();
        }
    }; break;
    }

    if (flagbcl) {
        WaitNoInput();
        WaitInput();
        FadeToBlack(PalettePcx);
        RestoreTimer();
        AffScene(AFF_ALL_FLIP);
        FlagFade = TRUE;
    } else
        RestoreTimer();

    Renderer_OweRedraw();
    Dial_Letterbox = memoDialLetterbox;
}

/*──────────────────────────────────────────────────────────────────────────*/
void EffectPcxMess(U8 numpcx, U8 *screen, U8 effect, S32 mess) {
#ifdef CDROM
    S32 memoflagdisplaytext;
#endif

    /* PCX cinematic with a dialog message overlay (scripted scene-message
       opcodes, end-of-island stills, etc.). Letterbox the dialog so it stays
       inside the centred PCX picture instead of bleeding into the black
       sidebars at wider framebuffers. Encompasses EffectPcx + Dial; AffScene
       at the end clears the cinematic and the restore returns to gameplay
       dialog framing. */
    S32 memoDialLetterbox = Dial_Letterbox;
    Dial_Letterbox = 1;

    SaveTimer();

    EffectPcx(numpcx, screen, effect, FALSE);

    FirstTime = AFF_OBJETS_FLIP;
    FlagFade = FALSE;

#ifdef CDROM
    memoflagdisplaytext = FlagDisplayText;
    FlagDisplayText = TRUE;
#endif

    HQ_StopSample();

    Dial(mess, FALSE);

    RestartRainSample = TRUE;

#ifdef CDROM
    FlagDisplayText = memoflagdisplaytext;
#endif

    FadeToBlack(PalettePcx);
    RestoreTimer();
    FlagFade = FALSE;
    AffScene(AFF_ALL_FLIP);
    FlagFade = TRUE;

    Dial_Letterbox = memoDialLetterbox;
}

/*══════════════════════════════════════════════════════════════════════════*
     █    ██▄ █ ▀▀█▀▀ █▀▀▀█ █▀▀▀█ █▀▀▀▄ █   █ █▀▀▀▀ ▀▀█▀▀  █    █▀▀▀█ ██▄ █
     ██   ██▀██   ██  ██▀█▀ ██  █ ██  █ ██  █ ██      ██   ██   ██  █ ██▀██
     ▀▀   ▀▀  ▀   ▀▀  ▀▀  ▀ ▀▀▀▀▀ ▀▀▀▀  ▀▀▀▀▀ ▀▀▀▀▀   ▀▀   ▀▀   ▀▀▀▀▀ ▀▀  ▀
 *══════════════════════════════════════════════════════════════════════════*/
/*──────────────────────────────────────────────────────────────────────────*/

void Introduction(void) {
    FlagPlayAcf = TRUE; // no give or savebug under it (CONSOLE_CMD.CPP)
    PlayAcf("INTRO");
    FlagPlayAcf = FALSE;
}
