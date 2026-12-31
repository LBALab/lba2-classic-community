// lba2cc's answer to the settings door (OPTIONS_SETTINGS.H). The menu prototype answers the
// same header with values in memory (its src/menu_settings.cpp and menu_tuning.cpp).
//
// More options' rows are lba2cc's settings tables themselves: every row with a console name
// and no row on today's Options pages, read from its live value and written through
// Settings_Apply, so a change does what the console's `set` does and lba2.cfg is written as
// it is today, when the game leaves. What the tables do not say is in the menu's own tables
// below: how More options shows a row (the group a table's rows form, a row's kind, a number's
// step, a choice's names), keyed by console name, and every setting's
// fields (ring, role, feature, page, release; the menu plan's step S2), keyed by lba2.cfg key.
//
// The Options pages' settings (S_*) come over a page at a time (the plan's M2): Sound's and the
// Outdoors and Indoors cameras are rows of the settings tables, as More options' are; Language
// and interface's, Display and graphics' and Movie camera are stepped as today's rows step them
// (Frame rate as the console's `fps` does);
// the rest, and the presets (M4), answer as nothing until their page comes.
#include "OPTIONS_SETTINGS.H"

#include "OPTIONS.H"        /* Menu_NoteScreen */
#include "OPTIONS_ANSWER.H" /* the Display and graphics rows' game calls */
#include "OPTIONS_HOST.H"   /* Host_StepScreen, Host_SetFullscreen */

#include "OPTIONS_LANG.H"
#include "OPTIONS_TEXT.H"
#include "OPTIONS_TRACE.H"
#include "OPTIONS_UI.H"

#include "../CONFIG_FILE.H"
#include "../FOLLOWCAM_CFG.H" /* the camera speeds' defaults */
#include "../MESSAGE.H"
#include "../RETAILFIX.H"
#include "../SETTINGS.H"

#include <stdio.h>
#include <string.h>

// ───────────────────────────── More options' rows ─────────────────────────────

// A group is a settings table (one of ConfigFile_SettingTable's), in the order the page lists
// them, named by a console name its table holds so a reordered table list cannot relabel it.
// Its rows are the player's settings, or tuning values a preset will put back to their
// defaults (the plan's "What a preset leaves alone").
//
// Its name and help are text ids, in the six languages (MENU_LABELS.TSV, MENU_HELP.TSV): a
// group added or taken away moves no other group's texts. The help says what the group is
// for and never lists its rows, so a row added to the table or pruned from it leaves it true
// (MENU_PLAN.md, "More options' language"). tests/menu_labels fails on a MORE_GROUP text no
// group here names.
struct GroupDef {
    const char *cvar;
    TuningGroup group;
};
static const GroupDef kGroups[] = {
    {"cam_recenter_delay",
     {LABEL(MENU_LABEL_MORE_GROUP_AUTO_CAMERA), HELP(MENU_HELP_MORE_GROUP_AUTO_CAMERA), false}},
    {"mouse_confine", {LABEL(MENU_LABEL_MORE_GROUP_MOUSE), HELP(MENU_HELP_MORE_GROUP_MOUSE), true}},
    {"pad_deadzone", {LABEL(MENU_LABEL_MORE_GROUP_GAMEPAD), HELP(MENU_HELP_MORE_GROUP_GAMEPAD), true}},
    {"quality", {LABEL(MENU_LABEL_MORE_GROUP_GRAPHICS), HELP(MENU_HELP_MORE_GROUP_GRAPHICS), true}},
    {"snd_cd", {LABEL(MENU_LABEL_MORE_GROUP_SOUND), HELP(MENU_HELP_MORE_GROUP_SOUND), true}},
    {"scene_keep", {LABEL(MENU_LABEL_MORE_GROUP_SCENES), HELP(MENU_HELP_MORE_GROUP_SCENES), true}},
    {"dpad_items", {LABEL(MENU_LABEL_MORE_GROUP_ITEMS), HELP(MENU_HELP_MORE_GROUP_ITEMS), true}},
    {"fix_retail", {LABEL(MENU_LABEL_MORE_GROUP_FIX_RETAIL), HELP(MENU_HELP_MORE_GROUP_FIX_RETAIL), true}},
    {"fix_exploits", {LABEL(MENU_LABEL_MORE_GROUP_FIX_EXPLOITS), HELP(MENU_HELP_MORE_GROUP_FIX_EXPLOITS), true}},
};
enum { GROUP_COUNT = sizeof kGroups / sizeof kGroups[0] };
// More options sizes its lines by TUNING_GROUP_MAX. C++98 has no static_assert: a negative
// array size stands in, as in BOOT_EXIT.CPP.
typedef char MenuGroupsFitTheirLines[(int)GROUP_COUNT <= (int)TUNING_GROUP_MAX ? 1 : -1];

// The value names of Fix retail bugs, as they read on today's Advanced options
// (MENU_LABELS.TSV), and of Fix retail exploits, in the Text language. The other rows are the
// settings tables' English, as the menu plan has them. The labels keep "fix_retail|" before
// their English, as the legend's own words keep "legend|": found here by id, a plain "No"
// named by its English elsewhere never reads "non corrigés".
struct Word {
    const char *english;
    int label;
};
static const Word kWords[] = {
    {"No", MENU_LABEL_RETAIL_FIXES_NO},
    {"Yes", MENU_LABEL_RETAIL_FIXES_YES},
    {"Custom", MENU_LABEL_RETAIL_FIXES_CUSTOM},
};
static const char *InLang(const char *english, int lang) {
    for (size_t i = 0; lang > 0 && i < sizeof kWords / sizeof kWords[0]; i++)
        if (!strcmp(kWords[i].english, english))
            return MenuText_In(LABEL(kWords[i].label), lang);
    return english;
}

// Rows with a console name that today's Options pages already show, or that come to More
// options at a later step: they are not listed.
static const char *const kNotListed[] = {
    "gfx_dither", "gfx_texfilter", "gfx_presentfilter", "gfx_fullscreen",     // Display
    "gfx_detail", "gfx_shadow", "gfx_movie_size", "movie_camera",             // 1997's own
    "menu_mouse",                                                             // lba2.cfg only
    "snd_wave", "snd_voice", "snd_music", "snd_master", "snd_reverse_stereo", // Volume, Advanced
    "cam_follow", "cam_interior", "cam_interior_look",                        // Camera
    "menu_ask_overwrite",                                                     // Advanced and reset
    "menu_background", "menu_font",                                           // Language and interface
    "menu_system",                                                            // Language and interface, and today's Options
    "dpad_item_up", "dpad_item_down", "dpad_item_left", "dpad_item_right",    // set in the inventory
};

// What the settings tables do not say. A row not named here is a switch when its values are
// 0 and 1, else a number that steps by one.
// A row that steps by a rule of its own, from its value; NULL: by its step, or in order, round.
typedef S32 NextRule(S32 value, S32 dir);

// Fix retail bugs: Custom once a fix is changed (RETAILFIX.H).
static S32 RetailNext(S32 value, S32 dir) {
    (void)value;
    return RetailFix_MenuNext(dir);
}

// The GPU scale's tiers are 1, 2 and 4: a 3 is stored as 4 (CONFIG_FILE.CPP's
// ApplyRenderQuality), so stepping by one would never come down from 4.
static S32 QualityNext(S32 value, S32 dir) {
    static const S32 kTiers[] = {1, 2, 4};
    const int last = (int)(sizeof kTiers / sizeof kTiers[0]) - 1;
    int at = 0;
    while (at < last && kTiers[at] < value)
        at++;
    at += dir < 0 ? -1 : 1;
    return kTiers[at < 0 ? 0 : at > last ? last
                                         : at];
}
struct RowDef {
    const char *cvar;
    TuningKind kind;
    int step;
    const char *names[4];
    bool first; // its group's first row: the master switch before its parts
    NextRule *next;
};
static const RowDef kRowDefs[] = {
    {"cam_recenter_delay", TUNING_NUMBER, 5, {NULL}, false, NULL},
    {"cam_ground_clear", TUNING_NUMBER, 50, {NULL}, false, NULL},
    {"cam_manual_hold", TUNING_NUMBER, 5, {NULL}, false, NULL},
    {"cam_world_return", TUNING_NUMBER, 50, {NULL}, false, NULL},
    {"cam_world_leash", TUNING_NUMBER, 50, {NULL}, false, NULL},
    {"cam_ease_ms", TUNING_NUMBER, 50, {NULL}, false, NULL},
    {"cam_target_ms", TUNING_NUMBER, 50, {NULL}, false, NULL},
    {"cam_shot_blend_ms", TUNING_NUMBER, 50, {NULL}, false, NULL},
    {"cam_sign_blend_ms", TUNING_NUMBER, 50, {NULL}, false, NULL},
    {"cam_center_blend_ms", TUNING_NUMBER, 50, {NULL}, false, NULL},
    {"mouse_confine", TUNING_CHOICE, 1, {"Never", "Fullscreen", "Always"}, false, NULL},
    {"cam_mouse_drag", TUNING_CHOICE, 1, {"Free orbit", "Right-drag"}, false, NULL},
    {"cam_glide", TUNING_NUMBER, 5, {NULL}, false, NULL},
    {"pad_deadzone", TUNING_NUMBER, 500, {NULL}, false, NULL},
    {"gfx_renderer", TUNING_CHOICE, 1, {"Software", "OpenGL/ES", "SDL3 GPU"}, false, NULL},
    {"quality", TUNING_NUMBER, 1, {NULL}, false, QualityNext},
    {"gfx_picture_size", TUNING_CHOICE, 1, {"Original size", "Fit to screen"}, false, NULL},
    {"gfx_ui_scale", TUNING_CHOICE, 1, {"Original size", "Auto"}, false, NULL},
    {"snd_cd", TUNING_NUMBER, 8, {NULL}, false, NULL},
    {"fix_retail", TUNING_CHOICE, 1, {"No", "Yes", "Custom"}, true, RetailNext},
    {"fix_exploits", TUNING_CHOICE, 1, {"No", "Yes"}, true, NULL},
};

// ───────────────────────────── Every setting's fields ─────────────────────────────

// What the menu knows of each settings row that its table does not say (the menu plan's S2),
// one entry per lba2.cfg key. A row with no key (cam_follow) is another name for a keyed
// row's value (FollowCamera) and has that row's entry. scripts/ci/check-settings-fields.py
// holds this table to the settings tables in CI, and CheckNames below says a key missing
// from it at run time.
//
// The ring is how far a feature has come (docs/ARCHITECTURE.md): none for the 1997 game's own
// settings, the core the port needs to run and the retail fixes; Shell for what the port
// stands behind; Experimental for the rest. A ring says nothing of the default: a feature HD
// needs is on by default and still Experimental, and the Auto camera is in Shell and off. A
// row that belongs to a feature is no further in than that feature. More options tags the
// Experimental rows (AddRow).
enum FieldRing { RING_NONE,
                 RING_SHELL,
                 RING_EXPERIMENTAL };
// What the presets do with it. A player's own setting (a volume, the screen, how the mouse
// feels) no preset sets. A switch turns a behaviour on or off: Original sets it to its value
// from before and Improved to its default. A tuning value adjusts a feature: the presets put it
// back to its default, never to its value from before, which for an Auto camera behaviour is
// the camera before it and not anything the 1997 game did (MENU_PLAN.md, "Presets").
enum FieldRole { ROLE_SETTING,
                 ROLE_SWITCH,
                 ROLE_TUNING };
// The hub's five pages, where the row belongs.
enum FieldCategory { CAT_LANG,
                     CAT_DISPLAY,
                     CAT_SOUND,
                     CAT_CONTROLS,
                     CAT_ADVANCED };
struct Field {
    const char *key;
    FieldRing ring;
    FieldRole role;
    const char *feature; // the key of the feature it belongs to; NULL: its own
    bool plays;          // changes the game's rules, not how it looks, sounds or is driven
    FieldCategory category;
    const char *since; // the release it came in ("1997": the original's)
};
// clang-format off: one row a line, as a table to read across.
static const Field kFields[] = {
    // The 1997 game's own settings (its LBA2.CFG).
    {"WaveVolume",                    RING_NONE,         ROLE_SETTING, NULL,           false, CAT_SOUND,    "1997"},
    {"VoiceVolume",                   RING_NONE,         ROLE_SETTING, NULL,           false, CAT_SOUND,    "1997"},
    {"MusicVolume",                   RING_NONE,         ROLE_SETTING, NULL,           false, CAT_SOUND,    "1997"},
    {"CDVolume",                      RING_NONE,         ROLE_SETTING, NULL,           false, CAT_SOUND,    "1997"},
    {"MasterVolume",                  RING_NONE,         ROLE_SETTING, NULL,           false, CAT_SOUND,    "1997"},
    {"ReverseStereo",                 RING_NONE,         ROLE_SETTING, NULL,           false, CAT_SOUND,    "1997"},
    {"Shadow",                        RING_NONE,         ROLE_SETTING, NULL,           false, CAT_DISPLAY,  "1997"},
    {"DetailLevel",                   RING_NONE,         ROLE_SETTING, NULL,           false, CAT_DISPLAY,  "1997"},
    {"FullScreen",                    RING_NONE,         ROLE_SETTING, NULL,           false, CAT_DISPLAY,  "1997"},
    {"AllCameras",                    RING_NONE,         ROLE_SETTING, NULL,           false, CAT_CONTROLS, "1997"},
    // The core: what the port needs to run on today's machines.
    {"DisplayFullScreen",             RING_NONE,         ROLE_SETTING, NULL,           false, CAT_DISPLAY,  "0.9.0"},
    {"VSync",                         RING_NONE,         ROLE_SETTING, NULL,           false, CAT_DISPLAY,  "0.12.0"},
    {"FixedTimestep",                 RING_NONE,         ROLE_SETTING, NULL,           false, CAT_DISPLAY,  "0.12.0"},
    {"MenuMouse",                     RING_NONE,         ROLE_SETTING, NULL,           false, CAT_CONTROLS, "0.9.0"},
    {"MouseConfine",                  RING_NONE,         ROLE_SETTING, NULL,           false, CAT_CONTROLS, "0.13.1"},
    {"GamepadDeadzone",               RING_NONE,         ROLE_SETTING, NULL,           false, CAT_CONTROLS, "0.9.0"},
    // The retail fixes, each a part of Fix retail bugs.
    {"RetailFixes",                   RING_NONE,         ROLE_SWITCH,  NULL,           true,  CAT_ADVANCED, "0.13.1"},
    {"RetailFixFoundObjWalk",         RING_NONE,         ROLE_SWITCH,  "RetailFixes",  true,  CAT_ADVANCED, "0.13.1"},
    {"RetailFixTerrainSeams",         RING_NONE,         ROLE_SWITCH,  "RetailFixes",  false, CAT_ADVANCED, "0.13.2"},
    {"RetailFixPenguinPickups",       RING_NONE,         ROLE_SWITCH,  "RetailFixes",  true,  CAT_ADVANCED, "0.14.0"},
    {"RetailFixWanniesClover",        RING_NONE,         ROLE_SWITCH,  "RetailFixes",  true,  CAT_ADVANCED, "0.14.0"},
    {"RetailFixSharedClover",         RING_NONE,         ROLE_SWITCH,  "RetailFixes",  true,  CAT_ADVANCED, "0.14.0"},
    {"RetailFixJetpackTurn",          RING_NONE,         ROLE_SWITCH,  "RetailFixes",  true,  CAT_ADVANCED, "0.14.0"},
    {"RetailFixBazaarHolomap",        RING_NONE,         ROLE_SWITCH,  "RetailFixes",  true,  CAT_ADVANCED, "0.14.0"},
    {"RetailFixNearScenery",          RING_NONE,         ROLE_SWITCH,  "RetailFixes",  false, CAT_ADVANCED, "0.14.0"},
    {"RetailFixFlightHeight",         RING_NONE,         ROLE_SWITCH,  "RetailFixes",  true,  CAT_ADVANCED, "0.14.0"},
    {"RetailFixRunningJump",          RING_NONE,         ROLE_SWITCH,  "RetailFixes",  true,  CAT_ADVANCED, "0.14.0"},
    {"RetailFixStairWall",            RING_NONE,         ROLE_SWITCH,  "RetailFixes",  true,  CAT_ADVANCED, "0.14.0"},
    {"RetailFixOutdoorCorner",        RING_NONE,         ROLE_SWITCH,  "RetailFixes",  true,  CAT_ADVANCED, "0.14.0"},
    // The fix to the bugs speedruns use: a switch of its own, no part of Fix retail bugs.
    {"ExploitFixes",                  RING_NONE,         ROLE_SWITCH,  NULL,           true,  CAT_ADVANCED, "0.14.0"},
    // The renderers: software is the 1997 drawing, the GPU renderers are new.
    {"Renderer",                      RING_EXPERIMENTAL, ROLE_SETTING, NULL,           false, CAT_DISPLAY,  "0.14.0"},
    {"GpuTexFilter",                  RING_EXPERIMENTAL, ROLE_SETTING, "Renderer",     false, CAT_DISPLAY,  "0.14.0"},
    {"RenderQuality",                 RING_EXPERIMENTAL, ROLE_SETTING, "Renderer",     false, CAT_DISPLAY,  "0.14.0"},
    {"GpuScene",                      RING_EXPERIMENTAL, ROLE_SETTING, "Renderer",     false, CAT_DISPLAY,  "0.14.0"},
    // The software renderer's filters, off by default.
    {"TextureFilter",                 RING_EXPERIMENTAL, ROLE_SETTING, NULL,           false, CAT_DISPLAY,  "0.13.0"},
    {"DitherShading",                 RING_EXPERIMENTAL, ROLE_SETTING, NULL,           false, CAT_DISPLAY,  "0.13.0"},
    {"PresentFilter",                 RING_EXPERIMENTAL, ROLE_SETTING, NULL,           false, CAT_DISPLAY,  "0.13.0"},
    // The views HD needs: on by default for HD to work, so no preset sets them. Recorded,
    // since the original reads what is on screen, but that is the screen door every view and
    // resolution has (docs/ARCHITECTURE.md), not a change to the rules.
    {"ExteriorFov",                   RING_EXPERIMENTAL, ROLE_SETTING, NULL,           false, CAT_DISPLAY,  "0.14.0"},
    {"InteriorView",                  RING_EXPERIMENTAL, ROLE_SETTING, NULL,           false, CAT_DISPLAY,  "0.14.0"},
    {"PictureSize",                   RING_EXPERIMENTAL, ROLE_SETTING, NULL,           false, CAT_DISPLAY,  "0.14.0"},
    {"UiScale",                       RING_EXPERIMENTAL, ROLE_SETTING, NULL,           false, CAT_DISPLAY,  "0.14.0"},
    {"MenuSystem",                    RING_SHELL,        ROLE_SWITCH,  NULL,           false, CAT_LANG,     "0.14.0"},
    {"MenuBackground",                RING_SHELL,        ROLE_SETTING, "MenuSystem",   false, CAT_LANG,     "0.14.0"},
    {"MenuFont",                      RING_SHELL,        ROLE_SETTING, "MenuSystem",   false, CAT_LANG,     "0.14.0"},
    {"AskBeforeOverwriting",          RING_EXPERIMENTAL, ROLE_SWITCH,  "MenuSystem",   false, CAT_ADVANCED, "0.14.0"},
    // The cameras: the Auto camera outdoors, in Shell (#839), and the interior follow.
    {"FollowCamera",                  RING_SHELL,        ROLE_SWITCH,  NULL,           false, CAT_CONTROLS, "0.9.0"},
    {"FollowCameraInterior",          RING_EXPERIMENTAL, ROLE_SWITCH,  NULL,           false, CAT_CONTROLS, "0.14.0"},
    {"FollowCamInteriorLook",       RING_EXPERIMENTAL, ROLE_SETTING, "FollowCameraInterior", false, CAT_CONTROLS, "0.14.0"},
    // The Auto camera's behaviours and tuning values, which the presets put back. They stay
    // Experimental until each has stopped changing.
    {"FollowCamReengageFrames",       RING_EXPERIMENTAL, ROLE_TUNING,  "FollowCamera", false, CAT_CONTROLS, "0.12.0"},
    {"FollowCamDriftDivisor",         RING_EXPERIMENTAL, ROLE_TUNING,  "FollowCamera", false, CAT_CONTROLS, "0.12.0"},
    {"FollowCamSceneCarry",           RING_EXPERIMENTAL, ROLE_TUNING,  "FollowCamera", false, CAT_CONTROLS, "0.13.0"},
    {"FollowCamZoneSkip",             RING_EXPERIMENTAL, ROLE_TUNING,  "FollowCamera", false, CAT_CONTROLS, "0.13.0"},
    {"FollowCamObstruct",             RING_EXPERIMENTAL, ROLE_TUNING,  "FollowCamera", false, CAT_CONTROLS, "0.13.0"},
    {"FollowCamSeePast",              RING_EXPERIMENTAL, ROLE_TUNING,  "FollowCamera", false, CAT_CONTROLS, "0.14.0"},
    {"FollowCamObstructHurryDivisor", RING_EXPERIMENTAL, ROLE_TUNING,  "FollowCamera", false, CAT_CONTROLS, "0.13.0"},
    {"FollowCamGround",               RING_EXPERIMENTAL, ROLE_TUNING,  "FollowCamera", false, CAT_CONTROLS, "0.12.0"},
    {"FollowCamGroundClearance",      RING_EXPERIMENTAL, ROLE_TUNING,  "FollowCamera", false, CAT_CONTROLS, "0.12.0"},
    {"FollowCamManualHoldFrames",     RING_EXPERIMENTAL, ROLE_TUNING,  "FollowCamera", false, CAT_CONTROLS, "0.12.0"},
    {"FollowCamPitchZoom",            RING_EXPERIMENTAL, ROLE_TUNING,  "FollowCamera", false, CAT_CONTROLS, "0.14.0"},
    {"FollowCamHoldAngle",            RING_EXPERIMENTAL, ROLE_TUNING,  "FollowCamera", false, CAT_CONTROLS, "0.12.0"},
    {"FollowCamZoneReturn",           RING_EXPERIMENTAL, ROLE_TUNING,  "FollowCamera", false, CAT_CONTROLS, "0.13.0"},
    {"FollowCamZoneAnchor",           RING_EXPERIMENTAL, ROLE_TUNING,  "FollowCamera", false, CAT_CONTROLS, "0.13.0"},
    {"FollowCamZoneHeight",           RING_EXPERIMENTAL, ROLE_TUNING,  "FollowCamera", false, CAT_CONTROLS, "0.14.0"},
    {"FollowCamZoneRelease",          RING_EXPERIMENTAL, ROLE_TUNING,  "FollowCamera", false, CAT_CONTROLS, "0.14.0"},
    {"FollowCamWorldAnchor",          RING_EXPERIMENTAL, ROLE_TUNING,  "FollowCamera", false, CAT_CONTROLS, "0.13.0"},
    {"FollowCamWorldReturn",          RING_EXPERIMENTAL, ROLE_TUNING,  "FollowCamera", false, CAT_CONTROLS, "0.13.0"},
    {"FollowCamWorldLeash",           RING_EXPERIMENTAL, ROLE_TUNING,  "FollowCamera", false, CAT_CONTROLS, "0.14.0"},
    {"FollowCamEaseMs",               RING_EXPERIMENTAL, ROLE_TUNING,  "FollowCamera", false, CAT_CONTROLS, "0.13.0"},
    {"FollowCamTargetMs",             RING_EXPERIMENTAL, ROLE_TUNING,  "FollowCamera", false, CAT_CONTROLS, "0.13.0"},
    {"FollowCamShotBlendMs",          RING_EXPERIMENTAL, ROLE_TUNING,  "FollowCamera", false, CAT_CONTROLS, "0.13.0"},
    {"FollowCamTextGlide",            RING_EXPERIMENTAL, ROLE_SWITCH,  "FollowCamera", false, CAT_CONTROLS, "0.14.0"},
    {"FollowCamSignBlendMs",          RING_EXPERIMENTAL, ROLE_TUNING,  "FollowCamera", false, CAT_CONTROLS, "0.14.0"},
    {"FollowCamCenterBlendMs",        RING_EXPERIMENTAL, ROLE_TUNING,  "FollowCamera", false, CAT_CONTROLS, "0.14.0"},
    // How the mouse and the right stick move the Auto camera: the player's feel, which no
    // preset sets.
    {"MouseCamera",                   RING_SHELL,        ROLE_SETTING, "FollowCamera", false, CAT_CONTROLS, "0.12.0"},
    {"MouseCameraDrag",               RING_SHELL,        ROLE_SETTING, "FollowCamera", false, CAT_CONTROLS, "0.12.0"},
    {"MouseSensitivityX",             RING_SHELL,        ROLE_SETTING, "FollowCamera", false, CAT_CONTROLS, "0.12.0"},
    {"MouseSensitivityY",             RING_SHELL,        ROLE_SETTING, "FollowCamera", false, CAT_CONTROLS, "0.12.0"},
    {"MouseInvertX",                  RING_SHELL,        ROLE_SETTING, "FollowCamera", false, CAT_CONTROLS, "0.14.0"},
    {"MouseInvertY",                  RING_SHELL,        ROLE_SETTING, "FollowCamera", false, CAT_CONTROLS, "0.12.0"},
    {"MouseCameraDivisor",            RING_SHELL,        ROLE_SETTING, "FollowCamera", false, CAT_CONTROLS, "0.12.0"},
    {"ManualCameraSmoothing",         RING_SHELL,        ROLE_SETTING, "FollowCamera", false, CAT_CONTROLS, "0.12.0"},
    {"FollowCamOrbitGlide",           RING_SHELL,        ROLE_SETTING, "FollowCamera", false, CAT_CONTROLS, "0.13.0"},
    {"GamepadCameraAnalog",           RING_SHELL,        ROLE_SETTING, "FollowCamera", false, CAT_CONTROLS, "0.12.0"},
    {"GamepadCameraSensX",            RING_SHELL,        ROLE_SETTING, "FollowCamera", false, CAT_CONTROLS, "0.12.0"},
    {"GamepadCameraSensY",            RING_SHELL,        ROLE_SETTING, "FollowCamera", false, CAT_CONTROLS, "0.12.0"},
    {"GamepadCameraInvertX",          RING_SHELL,        ROLE_SETTING, "FollowCamera", false, CAT_CONTROLS, "0.14.0"},
    {"GamepadCameraInvertY",          RING_SHELL,        ROLE_SETTING, "FollowCamera", false, CAT_CONTROLS, "0.12.0"},
    {"GamepadCamMaxBeta",             RING_SHELL,        ROLE_SETTING, "FollowCamera", false, CAT_CONTROLS, "0.12.0"},
    {"GamepadCamMaxAlpha",            RING_SHELL,        ROLE_SETTING, "FollowCamera", false, CAT_CONTROLS, "0.12.0"},
    // Scenes kept as they were left: a change to the game's rules.
    {"SceneKeep",                     RING_EXPERIMENTAL, ROLE_SWITCH,  NULL,           true,  CAT_ADVANCED, "0.14.0"},
    {"SceneKeepIndoors",              RING_EXPERIMENTAL, ROLE_SWITCH,  "SceneKeep",    true,  CAT_ADVANCED, "0.14.0"},
    // The four item shortcuts with the player's own items on them, which the inventory sets.
    // What an item does is the same, so no change to the rules.
    {"DPadItems",                     RING_EXPERIMENTAL, ROLE_SWITCH,  NULL,           false, CAT_CONTROLS, "0.14.0"},
    {"DPadItemUp",                    RING_EXPERIMENTAL, ROLE_SETTING, "DPadItems",    false, CAT_CONTROLS, "0.14.0"},
    {"DPadItemDown",                  RING_EXPERIMENTAL, ROLE_SETTING, "DPadItems",    false, CAT_CONTROLS, "0.14.0"},
    {"DPadItemLeft",                  RING_EXPERIMENTAL, ROLE_SETTING, "DPadItems",    false, CAT_CONTROLS, "0.14.0"},
    {"DPadItemRight",                 RING_EXPERIMENTAL, ROLE_SETTING, "DPadItems",    false, CAT_CONTROLS, "0.14.0"},
};
// clang-format on

static const Field *FieldOf(const char *key) {
    for (size_t i = 0; key && i < sizeof kFields / sizeof kFields[0]; i++)
        if (!strcmp(kFields[i].key, key))
            return &kFields[i];
    return NULL;
}

static TuningRow s_rows[TUNING_MAX];
static const T_SETTING *s_settings[TUNING_MAX];
static const RowDef *s_defs[TUNING_MAX];
static int s_count;

static bool Listed(const T_SETTING &s) {
    if (!s.cvar || !s.key)
        return false;
    for (size_t i = 0; i < sizeof kNotListed / sizeof kNotListed[0]; i++)
        if (!strcmp(s.cvar, kNotListed[i]))
            return false;
    return true;
}

static const RowDef *DefOf(const char *cvar) {
    for (size_t i = 0; i < sizeof kRowDefs / sizeof kRowDefs[0]; i++)
        if (!strcmp(kRowDefs[i].cvar, cvar))
            return &kRowDefs[i];
    return NULL;
}

static int Bound(S32 v) {
    if (v <= -TUNING_ANY || v == SETTING_MIN_NONE)
        return -TUNING_ANY;
    if (v >= TUNING_ANY || v == SETTING_MAX_NONE)
        return TUNING_ANY;
    return (int)v;
}

static void AddRow(int group, const T_SETTING *s) {
    if (s_count >= TUNING_MAX) {
        Menu_Trace("problem More options: %s left out, the page holds %d rows (TUNING_MAX)", s->cvar, TUNING_MAX);
        return;
    }
    const RowDef *d = DefOf(s->cvar);
    TuningRow &t = s_rows[s_count];
    memset(&t, 0, sizeof t);
    t.group = group;
    t.name = s->cvar;
    t.key = s->key;
    t.def = (int)s->def;
    t.min = Bound(s->min);
    t.max = Bound(s->max);
    t.step = d ? d->step : 1;
    t.kind = d ? d->kind : (s->type == SETTING_TRUTHY || (s->min == 0 && s->max == 1)) ? TUNING_TOGGLE
                                                                                       : TUNING_NUMBER;
    if (t.kind == TUNING_TOGGLE)
        t.min = 0, t.max = 1;
    for (int n = 0; d && n < 4; n++)
        t.names[n] = d->names[n];
    t.help = s->help ? s->help : "";
    const Field *f = FieldOf(s->key);
    t.experimental = f && f->ring == RING_EXPERIMENTAL;
    s_defs[s_count] = d;
    s_settings[s_count++] = s;
}

// The settings table that holds a console name; NULL when none does.
static const T_SETTING *TableOf(const char *cvar, S32 *count) {
    S32 n = 0;
    const T_SETTING *table;
    for (S32 t = 0; (table = ConfigFile_SettingTable(t, &n)) != NULL; t++)
        for (S32 i = 0; i < n; i++)
            if (table[i].cvar && !strcmp(table[i].cvar, cvar)) {
                *count = n;
                return table;
            }
    *count = 0;
    return NULL;
}

// The row of that console name; NULL when no table holds it.
static const T_SETTING *RowNamed(const char *cvar) {
    S32 n = 0;
    const T_SETTING *table = TableOf(cvar, &n);
    for (S32 i = 0; i < n; i++)
        if (table[i].cvar && !strcmp(table[i].cvar, cvar))
            return &table[i];
    return NULL;
}

// Every console name the lists above give is a row of a settings table, so a misspelt or
// renamed one is said, not shown as a row with a default kind and step. Said in the trace, in
// every build: tests/automation/test_menu_more_options.sh fails on a "problem" line.
static void CheckNames() {
    S32 n;
    for (size_t i = 0; i < sizeof kGroups / sizeof kGroups[0]; i++)
        if (!TableOf(kGroups[i].cvar, &n))
            Menu_Trace("problem More options: no settings table holds %s (kGroups)", kGroups[i].cvar);
    for (size_t i = 0; i < sizeof kRowDefs / sizeof kRowDefs[0]; i++)
        if (!TableOf(kRowDefs[i].cvar, &n))
            Menu_Trace("problem More options: no setting is named %s (kRowDefs)", kRowDefs[i].cvar);
    for (size_t i = 0; i < sizeof kNotListed / sizeof kNotListed[0]; i++)
        if (!TableOf(kNotListed[i], &n))
            Menu_Trace("problem More options: no setting is named %s (kNotListed)", kNotListed[i]);
    const T_SETTING *table;
    for (S32 t = 0; (table = ConfigFile_SettingTable(t, &n)) != NULL; t++)
        for (S32 i = 0; i < n; i++)
            if (table[i].key && !FieldOf(table[i].key))
                Menu_Trace("problem Options: the setting %s has no fields (kFields)", table[i].key);
}

static void Build() {
    if (s_count)
        return;
    CheckNames();
    for (int g = 0; g < GROUP_COUNT; g++) {
        S32 n = 0;
        const T_SETTING *table = TableOf(kGroups[g].cvar, &n);
        for (S32 i = 0; i < n; i++) {
            const RowDef *d = table[i].cvar ? DefOf(table[i].cvar) : NULL;
            if (Listed(table[i]) && d && d->first)
                AddRow(g, &table[i]);
        }
        for (S32 i = 0; i < n; i++) {
            const RowDef *d = table[i].cvar ? DefOf(table[i].cvar) : NULL;
            if (Listed(table[i]) && !(d && d->first))
                AddRow(g, &table[i]);
        }
    }
}

int Tuning_GroupCount() { return GROUP_COUNT; }
const TuningGroup &Tuning_Group(int g) { return kGroups[g].group; }
int Tuning_Count() {
    Build();
    return s_count;
}
const TuningRow &Tuning_Row(int i) {
    Build();
    return s_rows[i];
}
int Tuning_Value(int i) {
    Build();
    return (int)*s_settings[i]->value;
}

static const char *ValueTextIn(int i, int v, char *buf, size_t n, int lang) {
    const TuningRow &t = Tuning_Row(i);
    if (t.kind == TUNING_TOGGLE)
        snprintf(buf, n, "%s", v ? "On" : "Off");
    else if (t.kind == TUNING_CHOICE && v >= t.min && v - t.min < 4 && t.names[v - t.min])
        snprintf(buf, n, "%s", InLang(t.names[v - t.min], lang));
    else
        snprintf(buf, n, "%d", v);
    return buf;
}
const char *Tuning_ValueText(int i, int v, char *buf, size_t n) { return ValueTextIn(i, v, buf, n, Ui_Lang()); }

static void Put(int i, int v, const char *how) {
    Settings_Apply(s_settings[i], (S32)v);
    char buf[24];
    Menu_Trace("%s %s=%s", how, s_rows[i].name, ValueTextIn(i, Tuning_Value(i), buf, sizeof buf, 0));
}

void Tuning_Step(int i, int dir) {
    const TuningRow &t = Tuning_Row(i);
    int v = Tuning_Value(i);
    if (s_defs[i] && s_defs[i]->next) {
        v = (int)s_defs[i]->next((S32)v, (S32)dir);
    } else if (t.kind == TUNING_NUMBER) {
        const long w = (long)v + (long)dir * t.step;
        v = w < t.min ? t.min : w > t.max ? t.max
                                          : (int)w;
    } else {
        // A switch or a choice steps in order, round. Its owner may refuse a value: a
        // renderer that cannot start puts software back (RENDER_SWITCH.CPP). A refused
        // value is stepped past, as Settings_Cycle does, so the row ends on a value its
        // owner took, and never shows one it did not.
        const int count = t.max - t.min + 1;
        for (int tries = 1; tries < count; tries++) {
            v = t.min + ((v - t.min + dir) % count + count) % count;
            Put(i, v, "set");
            if (Tuning_Value(i) == v)
                return;
            char buf[24];
            Menu_Trace("refused %s=%s", s_rows[i].name, ValueTextIn(i, v, buf, sizeof buf, 0));
        }
        return;
    }
    if (v != Tuning_Value(i))
        Put(i, v, "set");
}

void Tuning_Default(int i) {
    if (Tuning_Value(i) != Tuning_Row(i).def)
        Put(i, Tuning_Row(i).def, "default");
}

bool Tuning_Set(const char *name, int value) {
    Build();
    for (int i = 0; i < s_count; i++) {
        if (strcmp(s_rows[i].name, name) != 0)
            continue;
        if (value < s_rows[i].min || value > s_rows[i].max)
            return false;
        Put(i, value, "set");
        return true;
    }
    return false;
}

bool Tuning_PresetsSet(int i) { return !Tuning_Group(Tuning_Row(i).group).player; }

void Tuning_Get(int *out) {
    for (int i = 0; i < Tuning_Count(); i++)
        out[i] = Tuning_Value(i);
}
// Writing many rows at once, a group's master row goes after its parts: a part written after
// it would move it again (a retail fix puts Fix retail bugs on Custom, RetailFix_FixChanged),
// as RETAILFIX.CPP keeps its master last in its table for the cfg reader.
static bool LastInBulk(int i) { return s_defs[i] && s_defs[i]->first; }

void Tuning_Put(const int *in) {
    for (int pass = 0; pass < 2; pass++)
        for (int i = 0; i < Tuning_Count(); i++)
            if (LastInBulk(i) == (pass == 1) && in[i] != Tuning_Value(i))
                Settings_Apply(s_settings[i], (S32)in[i]);
}
void Tuning_Defaults() {
    for (int pass = 0; pass < 2; pass++)
        for (int i = 0; i < Tuning_Count(); i++)
            if (LastInBulk(i) == (pass == 1))
                Tuning_Default(i);
}
void Tuning_PresetDefaults() {
    for (int pass = 0; pass < 2; pass++)
        for (int i = 0; i < Tuning_Count(); i++)
            if (LastInBulk(i) == (pass == 1) && Tuning_PresetsSet(i))
                Tuning_Default(i);
}
bool Tuning_AnyChanged() {
    for (int i = 0; i < Tuning_Count(); i++)
        if (Tuning_Value(i) != Tuning_Row(i).def)
            return true;
    return false;
}
bool Tuning_PresetChanged() {
    for (int i = 0; i < Tuning_Count(); i++)
        if (Tuning_PresetsSet(i) && Tuning_Value(i) != Tuning_Row(i).def)
            return true;
    return false;
}

// ───────────────────────────── The Options pages' settings ─────────────────────────────

// The Text language, as the Text row orders it: lba2cc's Language has the same order.
static int TextLanguage() { return Language >= 0 && Language < LANG_COUNT ? (int)Language : 0; }

// The settings the pages that have come over show (the plan's M2, a page at a time): each is
// a row of lba2cc's settings tables, read from its live value and written through
// Settings_Apply, as More options' rows are, so lba2.cfg is written as today's pages write it,
// when the game leaves. The labels and help are the prototype's (its src/menu_settings.cpp);
// a fresh install's value is the table's default. A setting with no page here yet has no
// entry, and answers as nothing.
struct PageSetting {
    int s;
    const char *cvar;
    Setting def;
};
// clang-format off: CI's clang-format 18.1.3 and Homebrew's 18.1.8 lay out these braced
// initialisers differently.
static PageSetting kPageSettings[] = {
    // The four volumes are the 1997 game's own texts, TEXT.HQR 23, 19, 20, 21, as today's
    // Sound page shows them (decided 2026-12-01).
    {S_MASTER, "snd_master", {"master", HQR(23), K_SLIDER, 127, {NO_TEXT}, 0, 0, false, HELP(MENU_HELP_MASTER), NO_TEXT}},
    {S_SFX, "snd_wave", {"sfx", HQR(19), K_SLIDER, 127, {NO_TEXT}, 0, 0, false, HELP(MENU_HELP_SFX), NO_TEXT}},
    {S_VOICES, "snd_voice", {"voices", HQR(20), K_SLIDER, 127, {NO_TEXT}, 0, 0, false, HELP(MENU_HELP_VOICES), NO_TEXT}},
    {S_MUSIC, "snd_music", {"music", HQR(21), K_SLIDER, 127, {NO_TEXT}, 0, 0, false, HELP(MENU_HELP_MUSIC), NO_TEXT}},
    {S_REVERSE, "snd_reverse_stereo", {"reverse_stereo", LABEL(MENU_LABEL_REVERSE_STEREO), K_TOGGLE, 1, {LABEL(MENU_LABEL_OFF), LABEL(MENU_LABEL_ON)}, 0, 0, false, HELP(MENU_HELP_REVERSE_STEREO), NO_TEXT}},
    // Today's Camera page's two switches, the Auto camera and the interior camera. Their Original
    // is the camera's ("camera|Original"), as today's page has it: feminine where camera is.
    {S_CAM_OUT, "cam_follow", {"cam_out", LABEL(MENU_LABEL_OUTDOORS_CAMERA), K_CHOICE, 1, {LABEL(MENU_LABEL_CAMERA_ORIGINAL), LABEL(MENU_LABEL_AUTO)}, 0, 0, false, HELP(MENU_HELP_CAM_OUT), NO_TEXT}},
    {S_CAM_IN, "cam_interior", {"cam_in", LABEL(MENU_LABEL_INDOORS_CAMERA), K_CHOICE, 1, {LABEL(MENU_LABEL_CAMERA_ORIGINAL), LABEL(MENU_LABEL_AUTO)}, 0, 0, false, HELP(MENU_HELP_CAM_IN), NO_TEXT}},
    {S_CAM_LOOK, "cam_interior_look", {"cam_look", LABEL(MENU_LABEL_INDOORS_VIEW), K_CHOICE, 4, {LABEL(MENU_LABEL_PLACE_MIDDLE), LABEL(MENU_LABEL_PLACE_TOP_LEFT), LABEL(MENU_LABEL_PLACE_TOP_RIGHT), LABEL(MENU_LABEL_PLACE_BOTTOM_LEFT), LABEL(MENU_LABEL_PLACE_BOTTOM_RIGHT)}, 0, 0, false, HELP(MENU_HELP_CAM_LOOK), NO_TEXT}},
    // The Original preset sets it off (M4): the 1997 menu asked neither question.
    {S_ASK_OVERWRITE, "menu_ask_overwrite", {"ask_overwrite", LABEL(MENU_LABEL_ASK_OVERWRITE), K_TOGGLE, 1, {LABEL(MENU_LABEL_OFF), LABEL(MENU_LABEL_ON)}, 1, 0, true, HELP(MENU_HELP_ASK_OVERWRITE), NO_TEXT}},
    {S_BACKGROUND, "menu_background", {"background", LABEL(MENU_LABEL_BACKGROUND), K_CHOICE, 3, {LABEL(MENU_LABEL_PICTURE), LABEL(MENU_LABEL_BLUE), LABEL(MENU_LABEL_TWINSUN), LABEL(MENU_LABEL_OFF)}, 0, 0, false, HELP(MENU_HELP_BACKGROUND), NO_TEXT}},
    {S_FONT, "menu_font", {"font", LABEL(MENU_LABEL_FONT), K_CHOICE, 1, {LABEL(MENU_LABEL_GAME_DEFAULT), RAW("Zilla Slab Bold")}, 0, 0, false, HELP(MENU_HELP_FONT), NO_TEXT}},
    // Today's Options has the same row. No preset sets it.
    {S_MENU_SYSTEM, "menu_system", {"menu_system", LABEL(MENU_LABEL_MENU_SYSTEM), K_CHOICE, 1, {LABEL(MENU_LABEL_ORIGINAL), RAW("lba2cc")}, 0, 0, false, HELP(MENU_HELP_MENU_SYSTEM), NO_TEXT}},
};
// clang-format on
enum { PAGE_SETTING_COUNT = sizeof kPageSettings / sizeof kPageSettings[0] };

// Language and interface's rows have no settings-table row: Text, Voices and Subtitles are the
// game's own Language, LanguageCD and FlagDisplayText, which lba2.cfg spells as words, and
// today's Choose language and Display text rows write them (the plan: rows of their own until
// S3 gives them settings rows). Display and graphics' rows are today's Display rows, which
// write lba2.cfg their own way (Resolution at once, Vsync marked as set this run, Scaling as the
// backend takes it). Movie camera's settings-table row has no console name to find it by, and
// Fix retail bugs steps by a rule of its own. Each
// steps as today's row does, through the same game call, so the two menus do the same thing and
// lba2.cfg is written as today's writes it.
struct OwnSetting {
    int s;
    int (*value)();
    void (*step)(int dir);
    const char *(*traced)(); // the value as the trace names it, in UTF-8; NULL: its row's text
    // The value as its row shows it, when no name of def's says it (the screen in use); NULL:
    // its name.
    const char *(*text)(char *buf, size_t n, int lang);
    bool screen; // the player's screen, never a changed colour (the prototype's ValueChanged)
    Setting def;
};
static int TextValue() { return TextLanguage(); }
static void TextStep(int dir) { StepTextLanguage(dir); }
// The names lba2.cfg writes ("Français"): the row's own text is in the game font's CP850.
static const char *TextTraced() { return GetLanguageName(Language); }
#ifdef CDROM
static int VoiceValue() { return VoiceChoice(); }
static void VoiceStep(int dir) { StepVoiceLanguage(dir); }
static const char *VoiceTraced() { return VoiceLanguageConfigName(); }
#endif
static int SubtitlesValue() { return FlagDisplayText ? 1 : 0; }
// As today's Display text row: with no speech the text is the dialogue, and stays on.
static void SubtitlesStep(int dir) {
    (void)dir;
    FlagDisplayText = FlagSpeak ? !FlagDisplayText : TRUE;
}
// The Resolution row: the screen in use, its place in the list as the value, one past the
// last when it is off the list, so a step onto the list's first size is a change the trace
// sees. Shown as the size, the Original anchor named, and marked when the rung is not finished
// (open question 9, decided 2026-12-05: in the list, marked).
static int ScreenValue() {
    GameScreen sc;
    Options_GameScreen(&sc);
    return sc.at >= 0 ? sc.at : sc.count;
}
static void ScreenStep(int dir) {
    if (Host_StepScreen(dir))
        Menu_NoteScreen();
}
static const char *ScreenText(char *buf, size_t n, int lang) {
    GameScreen sc;
    Options_GameScreen(&sc);
    int used = snprintf(buf, n, "%ux%u", sc.w, sc.h);
    if (sc.classic && used >= 0 && (size_t)used < n)
        snprintf(buf + used, n - used, " (%s)", MenuText_In(LABEL(MENU_LABEL_ORIGINAL), lang));
    return buf;
}
static int FullscreenValue() { return Host_Fullscreen() ? 1 : 0; }
static void FullscreenStep(int dir) {
    (void)dir;
    if (Host_SetFullscreen(!Host_Fullscreen()))
        Menu_NoteScreen();
}
static int VSyncValue() { return Options_GameVSync() ? 1 : 0; }
static void VSyncStep(int dir) {
    (void)dir;
    Options_GameToggleVSync();
}
// Frame rate is the console's `fps`: not kept in lba2.cfg, off at every start, and no preset sets it.
static int FpsValue() { return Options_GameFps() ? 1 : 0; }
static void FpsStep(int dir) {
    (void)dir;
    Options_GameToggleFps();
}
// The Renderer row is lba2.cfg's Renderer, stepped as More options' Graphics row steps it: a
// renderer that cannot start puts software back, and the row steps past it to one that runs.
static const T_SETTING *RendererRow() {
    static const T_SETTING *row = ConfigFile_Setting("Renderer");
    return row;
}
static S32 RendererInUse() { return RendererRow() ? *RendererRow()->value : 0; }
static int RendererValue() { return (int)RendererInUse(); }
static void RendererStep(int dir) {
    if (RendererRow())
        Settings_Step(RendererRow(), RendererInUse(), dir, RendererInUse);
}
static int TexFilterValue() { return Options_GameRenderValue(0); }
static void TexFilterStep(int dir) { Options_GameRenderStep(0, dir); }
static int DitherValue() { return Options_GameRenderValue(1); }
static void DitherStep(int dir) { Options_GameRenderStep(1, dir); }
static int ScalingValue() { return Options_GameRenderValue(2); }
static void ScalingStep(int dir) { Options_GameRenderStep(2, dir); }
// Movie camera is lba2.cfg's AllCameras, today's Advanced options row, the 1997 scenario
// cameras (movie_camera in the console), found by its key.
static const T_SETTING *MovieCameraRow() {
    static const T_SETTING *row = ConfigFile_Setting("AllCameras");
    static bool told;
    if (!row && !told) {
        told = true;
        Menu_Trace("problem Options: no setting is keyed AllCameras");
    }
    return row;
}
static int MovieCameraValue() { return MovieCameraRow() && *MovieCameraRow()->value ? 1 : 0; }
static void MovieCameraStep(int dir) {
    (void)dir;
    if (MovieCameraRow())
        Settings_Apply(MovieCameraRow(), MovieCameraValue() ? 0 : 1);
}
// The camera rows of the mouse and of the stick each stand for two settings, one for the turn and
// one for the tilt, which are More options' rows.
struct CameraAxes {
    const char *turnName, *tiltName;
    const T_SETTING *turn, *tilt;
};
static bool FindAxes(CameraAxes &c) {
    if (!c.turn) {
        c.turn = RowNamed(c.turnName);
        c.tilt = RowNamed(c.tiltName);
        if (!c.turn || !c.tilt)
            Menu_Trace("problem Options: no setting is named %s or %s", c.turnName, c.tiltName);
    }
    return c.turn && c.tilt;
}
// Invert mouse and Invert stick: Off, Up/down, Left/right, Both, so the tilt is bit 0 and the
// turn bit 1.
static CameraAxes s_mouseInvert = {"cam_mouse_invert_x", "cam_mouse_invert", NULL, NULL};
static CameraAxes s_stickInvert = {"cam_stick_invert_x", "cam_stick_invert", NULL, NULL};
static int InvertValue(CameraAxes &c) {
    if (!FindAxes(c))
        return 0;
    return (*c.tilt->value ? 1 : 0) | (*c.turn->value ? 2 : 0);
}
static void InvertStep(CameraAxes &c, int dir) {
    if (!FindAxes(c))
        return;
    const int v = (InvertValue(c) + dir + 4) % 4;
    Settings_Apply(c.tilt, v & 1);
    Settings_Apply(c.turn, v >> 1);
}
static int MouseInvertValue() { return InvertValue(s_mouseInvert); }
static void MouseInvertStep(int dir) { InvertStep(s_mouseInvert, dir); }
static int StickInvertValue() { return InvertValue(s_stickInvert); }
static void StickInvertStep(int dir) { InvertStep(s_stickInvert, dir); }
// Mouse speed and Stick speed: one value for both. Custom (0 here) while the two differ; a step
// from there gives both the turn's.
enum { CAMERA_SPEED_CUSTOM = 0,
       CAMERA_SPEED_MAX = 10 }; // the settings' own bounds, 1 to 10
static CameraAxes s_mouseSpeed = {"cam_mouse_x", "cam_mouse_y", NULL, NULL};
static CameraAxes s_stickSpeed = {"cam_stick_x", "cam_stick_y", NULL, NULL};
static int SpeedValue(CameraAxes &c) {
    if (!FindAxes(c) || *c.turn->value != *c.tilt->value)
        return CAMERA_SPEED_CUSTOM;
    return (int)*c.turn->value;
}
static void SpeedStep(CameraAxes &c, int dir) {
    if (!FindAxes(c))
        return;
    S32 v = *c.turn->value;
    if (SpeedValue(c) != CAMERA_SPEED_CUSTOM) // round, as every choice goes, so Enter always does something
        v = (v - 1 + dir + CAMERA_SPEED_MAX) % CAMERA_SPEED_MAX + 1;
    Settings_Apply(c.turn, v);
    Settings_Apply(c.tilt, v);
}
static const char *SpeedText(CameraAxes &c, char *buf, size_t n, int lang) {
    const int v = SpeedValue(c);
    if (v == CAMERA_SPEED_CUSTOM)
        snprintf(buf, n, "%s", InLang("Custom", lang));
    else
        snprintf(buf, n, "%d", v);
    return buf;
}
static int MouseSpeedValue() { return SpeedValue(s_mouseSpeed); }
static void MouseSpeedStep(int dir) { SpeedStep(s_mouseSpeed, dir); }
static const char *MouseSpeedText(char *buf, size_t n, int lang) { return SpeedText(s_mouseSpeed, buf, n, lang); }
static int StickSpeedValue() { return SpeedValue(s_stickSpeed); }
static void StickSpeedStep(int dir) { SpeedStep(s_stickSpeed, dir); }
static const char *StickSpeedText(char *buf, size_t n, int lang) { return SpeedText(s_stickSpeed, buf, n, lang); }
// Fix retail bugs is RetailFixes, More options' fix_retail, as today's Advanced options row was
// before More options took its place. It steps by that row's rule (RetailFix_MenuNext): Yes, No,
// and Custom only while a fix is off its default.
static const T_SETTING *FindRetailRow() {
    S32 n = 0;
    const T_SETTING *table = RetailFix_Settings(&n);
    for (S32 i = 0; i < n; i++)
        if (table[i].cvar && !strcmp(table[i].cvar, "fix_retail"))
            return &table[i];
    Menu_Trace("problem Options: no setting is named fix_retail");
    return NULL;
}
static const T_SETTING *RetailRow() {
    static const T_SETTING *row = FindRetailRow();
    return row;
}
static int RetailValue() { return (int)RetailFixes; }
static void RetailStep(int dir) {
    if (RetailRow())
        Settings_Apply(RetailRow(), RetailFix_MenuNext((S32)dir));
}
// clang-format off: as kPageSettings above.
static OwnSetting kOwnSettings[] = {
    {S_TEXT_LANG, TextValue, TextStep, TextTraced, NULL, false, {"text_lang", LABEL(MENU_LABEL_TEXT), K_CHOICE, LANG_COUNT - 1, {LABEL(MENU_LABEL_ENGLISH), LABEL(MENU_LABEL_FRANCAIS), LABEL(MENU_LABEL_DEUTSCH), LABEL(MENU_LABEL_ESPANOL), LABEL(MENU_LABEL_ITALIANO), LABEL(MENU_LABEL_PORTUGUES)}, 0, 0, false, HELP(MENU_HELP_TEXT_LANG), NO_TEXT}},
#ifdef CDROM
    // Its choices are the languages this copy has voices for, then None (VoiceChoices).
    {S_VOICE_LANG, VoiceValue, VoiceStep, VoiceTraced, NULL, false, {"voice_lang", LABEL(MENU_LABEL_VOICES), K_CHOICE, 0, {NO_TEXT}, 0, 0, false, HELP(MENU_HELP_VOICE_LANG), NO_TEXT}},
#endif
    {S_SUBTITLES, SubtitlesValue, SubtitlesStep, NULL, NULL, false, {"subtitles", LABEL(MENU_LABEL_SUBTITLES), K_TOGGLE, 1, {LABEL(MENU_LABEL_OFF), LABEL(MENU_LABEL_ON)}, 1, 1, false, HELP(MENU_HELP_SUBTITLES), NO_TEXT}},
    // Its last value is the list's, found each time OwnOf reads it: the list follows the display.
    {S_RESOLUTION, ScreenValue, ScreenStep, NULL, ScreenText, true, {"resolution", LABEL(MENU_LABEL_SCREEN_RESOLUTION), K_CHOICE, 0, {NO_TEXT}, 0, 0, false, HELP(MENU_HELP_RESOLUTION), NO_TEXT}},
    {S_FULLSCREEN, FullscreenValue, FullscreenStep, NULL, NULL, true, {"fullscreen", LABEL(MENU_LABEL_DISPLAY_FULLSCREEN), K_TOGGLE, 1, {LABEL(MENU_LABEL_OFF), LABEL(MENU_LABEL_ON)}, 1, 1, false, HELP(MENU_HELP_FULLSCREEN), NO_TEXT}},
    {S_VSYNC, VSyncValue, VSyncStep, NULL, NULL, false, {"vsync", LABEL(MENU_LABEL_VSYNC), K_TOGGLE, 1, {LABEL(MENU_LABEL_OFF), LABEL(MENU_LABEL_ON)}, 1, 1, false, HELP(MENU_HELP_VSYNC), NO_TEXT}},
    {S_FPS, FpsValue, FpsStep, NULL, NULL, false, {"fps", LABEL(MENU_LABEL_FRAME_RATE), K_TOGGLE, 1, {LABEL(MENU_LABEL_OFF), LABEL(MENU_LABEL_ON)}, 0, 0, false, HELP(MENU_HELP_FPS), NO_TEXT}},
    // Software, then the GPU renderers in GpuRendererBackendId's order.
    {S_RENDERER, RendererValue, RendererStep, NULL, NULL, false, {"renderer", LABEL(MENU_LABEL_RENDERER), K_CHOICE, 2, {LABEL(MENU_LABEL_SOFTWARE), RAW("OpenGL/ES"), RAW("SDL3 GPU")}, 0, 0, false, HELP(MENU_HELP_RENDERER), NO_TEXT}},
    // Today's three rendering rows (#835; open question 2, decided 2026-12-05: three rows, not one Image row).
    {S_TEXFILTER, TexFilterValue, TexFilterStep, NULL, NULL, false, {"texture_filter", LABEL(MENU_LABEL_TEXTURE_FILTER), K_CHOICE, 2, {LABEL(MENU_LABEL_OFF), LABEL(MENU_LABEL_HORIZONTAL), LABEL(MENU_LABEL_BILINEAR)}, 0, 0, false, HELP(MENU_HELP_TEXTURE_FILTER), NO_TEXT}},
    {S_DITHER, DitherValue, DitherStep, NULL, NULL, false, {"dither", LABEL(MENU_LABEL_DITHERING), K_TOGGLE, 1, {LABEL(MENU_LABEL_OFF), LABEL(MENU_LABEL_ON)}, 0, 0, false, HELP(MENU_HELP_DITHERING), NO_TEXT}},
    {S_SCALING, ScalingValue, ScalingStep, NULL, NULL, false, {"scaling", LABEL(MENU_LABEL_SCALING), K_CHOICE, 2, {LABEL(MENU_LABEL_NEAREST), LABEL(MENU_LABEL_LINEAR), LABEL(MENU_LABEL_PIXEL_ART)}, 0, 0, false, HELP(MENU_HELP_SCALING), NO_TEXT}},
    {S_MOVIE_CAM, MovieCameraValue, MovieCameraStep, NULL, NULL, false, {"movie_cam", LABEL(MENU_LABEL_MOVIE_CAMERA), K_TOGGLE, 1, {LABEL(MENU_LABEL_OFF), LABEL(MENU_LABEL_ON)}, 1, 1, false, HELP(MENU_HELP_MOVIE_CAM), NO_TEXT}},
    {S_MOUSE_INVERT, MouseInvertValue, MouseInvertStep, NULL, NULL, false, {"mouse_invert", LABEL(MENU_LABEL_INVERT_MOUSE), K_CHOICE, 3, {LABEL(MENU_LABEL_OFF), LABEL(MENU_LABEL_UP_DOWN), LABEL(MENU_LABEL_LEFT_RIGHT), LABEL(MENU_LABEL_BOTH)}, 0, 0, false, HELP(MENU_HELP_INVERT_MOUSE), NO_TEXT}},
    {S_MOUSE_SPEED, MouseSpeedValue, MouseSpeedStep, NULL, MouseSpeedText, false, {"mouse_speed", LABEL(MENU_LABEL_MOUSE_SPEED), K_CHOICE, CAMERA_SPEED_MAX, {NO_TEXT}, MOUSE_CAM_SENS_DEFAULT, MOUSE_CAM_SENS_DEFAULT, false, HELP(MENU_HELP_MOUSE_SPEED), NO_TEXT}},
    {S_STICK_INVERT, StickInvertValue, StickInvertStep, NULL, NULL, false, {"stick_invert", LABEL(MENU_LABEL_INVERT_STICK), K_CHOICE, 3, {LABEL(MENU_LABEL_OFF), LABEL(MENU_LABEL_UP_DOWN), LABEL(MENU_LABEL_LEFT_RIGHT), LABEL(MENU_LABEL_BOTH)}, 0, 0, false, HELP(MENU_HELP_INVERT_STICK), NO_TEXT}},
    {S_STICK_SPEED, StickSpeedValue, StickSpeedStep, NULL, StickSpeedText, false, {"stick_speed", LABEL(MENU_LABEL_STICK_SPEED), K_CHOICE, CAMERA_SPEED_MAX, {NO_TEXT}, GAMEPAD_CAM_SENS_DEFAULT, GAMEPAD_CAM_SENS_DEFAULT, false, HELP(MENU_HELP_STICK_SPEED), NO_TEXT}},
    // Its label and value names are More options' and today's Advanced options' words; the Original
    // preset sets it to No (M4).
    {S_FIXBUGS, RetailValue, RetailStep, NULL, NULL, false, {"fix_bugs", LABEL(MENU_LABEL_MORE_GROUP_FIX_RETAIL), K_CHOICE, 2, {LABEL(MENU_LABEL_RETAIL_FIXES_NO), LABEL(MENU_LABEL_RETAIL_FIXES_YES), LABEL(MENU_LABEL_RETAIL_FIXES_CUSTOM)}, RETAIL_FIXES_YES, RETAIL_FIXES_NO, true, HELP(MENU_HELP_FIX_BUGS), NO_TEXT}},
};
// clang-format on
enum { OWN_SETTING_COUNT = sizeof kOwnSettings / sizeof kOwnSettings[0] };

#ifdef CDROM
// The Voices row's choices, found once: InitLanguage has looked for the copy's voices by then.
static void VoiceChoices(Setting &def) {
    static const MenuText kVoices[] = {LABEL(MENU_LABEL_ENGLISH), LABEL(MENU_LABEL_FRANCAIS),
                                       LABEL(MENU_LABEL_DEUTSCH)};
    int n = 0;
    for (int lang = 0; lang < (int)(sizeof kVoices / sizeof kVoices[0]); lang++)
        if (VoiceLanguagePresent(lang))
            def.names[n++] = kVoices[lang];
    def.names[n] = LABEL(MENU_LABEL_NONE);
    def.max = n;
}
#endif

static OwnSetting *OwnOf(int s) {
    for (int i = 0; i < OWN_SETTING_COUNT; i++) {
        if (kOwnSettings[i].s != s)
            continue;
#ifdef CDROM
        static bool voicesFound;
        if (s == S_VOICE_LANG && !voicesFound) {
            voicesFound = true;
            VoiceChoices(kOwnSettings[i].def);
        }
#endif
        if (s == S_RESOLUTION) { // the list as the display has it now
            GameScreen sc;
            Options_GameScreen(&sc);
            kOwnSettings[i].def.max = sc.count > 0 ? sc.count - 1 : 0;
        }
        return &kOwnSettings[i];
    }
    return NULL;
}

static PageSetting *PageSettingOf(int s) {
    for (int i = 0; i < PAGE_SETTING_COUNT; i++)
        if (kPageSettings[i].s == s)
            return &kPageSettings[i];
    return NULL;
}

// The settings table row of a page's setting, found once; its fresh value is the table's
// default. A console name no table holds is said, as More options' are.
static const T_SETTING *TableRowOf(PageSetting &p) {
    if (const T_SETTING *t = RowNamed(p.cvar)) {
        p.def.fresh = (int)t->def;
        if (!p.def.presetSets)
            p.def.original = p.def.fresh;
        return t;
    }
    Menu_Trace("problem Options: no setting is named %s (kPageSettings)", p.cvar);
    return NULL;
}

static const T_SETTING *LiveOf(int s) {
    static const T_SETTING *rows[S_COUNT];
    static bool found[S_COUNT];
    if (s < 0 || s >= S_COUNT)
        return NULL;
    if (!found[s]) {
        found[s] = true;
        PageSetting *p = PageSettingOf(s);
        rows[s] = p ? TableRowOf(*p) : NULL;
    }
    return rows[s];
}

const Setting &MenuSettings_Def(int s) {
    static Setting none;
    if (OwnSetting *o = OwnOf(s))
        return o->def;
    PageSetting *p = PageSettingOf(s);
    if (!p)
        return none;
    LiveOf(s); // the fresh value comes from the table
    return p->def;
}

int MenuSettings_Value(int s) {
    if (OwnSetting *o = OwnOf(s))
        return o->value();
    const T_SETTING *t = LiveOf(s);
    return t ? (int)*t->value : 0;
}

// how: the trace's verb, or NULL when the caller traces the change itself.
static void PutValue(int s, int value, const char *how) {
    const T_SETTING *t = LiveOf(s);
    if (!t || value == MenuSettings_Value(s))
        return;
    Settings_Apply(t, (S32)value);
    if (!how)
        return;
    char buf[32];
    Menu_Trace("%s %s=%s", how, MenuSettings_Def(s).id, MenuSettings_ValueText(s, buf, sizeof buf, 0));
}

// Quiet, as the prototype's: its caller, a slider dragged with the pointer, traces the change.
bool MenuSettings_Put(int s, int value) {
    if (OwnSetting *o = OwnOf(s)) { // stepped there as its row steps, toward it and never round
        if (value < 0 || value > o->def.max)
            return false;
        // Never round: Voices' None is last, and stepping through it turns the text on.
        const int dir = value > o->value() ? 1 : -1;
        for (int tries = 0; tries < o->def.max && o->value() != value; tries++)
            o->step(dir);
        return o->value() == value;
    }
    if (!LiveOf(s) || value < 0 || value > MenuSettings_Def(s).max)
        return false;
    PutValue(s, value, NULL);
    return true;
}

// As the prototype steps them: a slider by 8 of its 127 and stops at its ends, a switch or a
// choice goes round.
void MenuSettings_Step(int s, int dir) {
    const Setting &st = MenuSettings_Def(s);
    if (OwnSetting *o = OwnOf(s)) {
        const int was = o->value();
        o->step(dir);
        char buf[32];
        if (o->value() != was)
            Menu_Trace("set %s=%s", st.id, o->traced ? o->traced() : MenuSettings_ValueText(s, buf, sizeof buf, 0));
        return;
    }
    if (!LiveOf(s))
        return;
    int v = MenuSettings_Value(s);
    if (st.kind == K_SLIDER || st.kind == K_STEPS) {
        v += dir * (st.kind == K_SLIDER && st.max >= 100 ? 8 : 1);
        v = v < 0 ? 0 : v > st.max ? st.max
                                   : v;
    } else {
        v = ((v + dir) % (st.max + 1) + st.max + 1) % (st.max + 1);
    }
    PutValue(s, v, "set");
}

const char *MenuSettings_ValueText(int s, char *buf, size_t n, int lang) {
    if (!n)
        return buf;
    buf[0] = 0;
    const Setting &st = MenuSettings_Def(s);
    const OwnSetting *own = OwnOf(s);
    if (!LiveOf(s) && !own)
        return buf;
    if (own && own->text)
        return own->text(buf, n, lang);
    const int v = MenuSettings_Value(s);
    if (st.kind == K_SLIDER || st.kind == K_STEPS)
        snprintf(buf, n, "%d", v);
    else if (v >= 0 && v <= st.max && v < (int)(sizeof st.names / sizeof st.names[0]))
        snprintf(buf, n, "%s", MenuText_In(st.names[v], lang));
    return buf;
}

// "Changed is a colour": it differs from a fresh install. Of the pages' settings only Fix retail
// bugs is one a preset sets; the preset does not come into it until the presets do (M4).
bool MenuSettings_Changed(int s) {
    const OwnSetting *own = OwnOf(s);
    if (own && own->screen)
        return false;
    return (LiveOf(s) || own) && MenuSettings_Value(s) != MenuSettings_Def(s).fresh;
}
// A fresh install's values are lba2.cfg's defaults, which the game has already read; the menu
// opening over them changes none.
void MenuSettings_Fresh() {}
int *MenuSettings_Slot(int s) {
    (void)s;
    return NULL;
}
void MenuSettings_ResetAll() {}

int Presets_Chosen() { return 0; }
MenuText Presets_Name(int preset) {
    (void)preset;
    return NO_TEXT;
}
bool Presets_Changed() { return false; }
void Presets_Apply(int preset) { (void)preset; }
int Presets_UndoNames(int which, const char **names) {
    (void)which, (void)names;
    return 0;
}
bool Presets_UndoOffered(int which) {
    (void)which;
    return false;
}
void Presets_Undo(int which) { (void)which; }
void Presets_ForgetBackups() {}
