// The settings the Options rows show and change, and the presets over them.
//
// This is the menu's one door to the values. Here they are examples held in memory
// (menu_settings.cpp); in lba2cc the same calls go to its settings tables, through
// Settings_Apply, and to the menu's own table of ring, presets-set and switch fields
// (docs/plan/MENU_PLAN.md). The loop, the rows and the drawing in OPTIONS_MENU.CPP read and change
// a setting only through these, so carrying them over changes this file's other side alone.
#pragma once

#include "OPTIONS_TEXT.H"

#include <stddef.h>

// ───────────────────────────── More options' rows ─────────────────────────────

// Every setting More options lists, with its value. Here they are a copy of lba2cc's settings
// tables held in memory (menu_tuning.cpp); in lba2cc the same calls read those tables, so
// OPTIONS_MORE.CPP, which draws the page and takes its keys, comes over unchanged.
enum TuningKind { TUNING_TOGGLE,
                  TUNING_CHOICE,
                  TUNING_NUMBER };
enum { TUNING_ANY = 99999 }; // no bound in the table (SETTING_MIN_NONE, SETTING_MAX_NONE)
// More options' rows at most: about twice what lba2cc lists, which traces a row past it as a
// problem its test fails on.
enum { TUNING_MAX = 96 };
// Its groups at most: a group is a head line on the page, beside the rows.
enum { TUNING_GROUP_MAX = 8 };

// A group is where a row is declared. Its rows are the player's settings, which no preset
// changes (the menu plan's "What a preset leaves alone"), or tuning values, which a preset
// puts back to their defaults.
//
// Its name and help are text ids (MENU_LABEL_MORE_GROUP_*, MENU_HELP_MORE_GROUP_*), in every
// language, while its rows are the console's English. The help says what the group is for and
// never lists its rows, so a row added or taken away leaves it true (MENU_PLAN.md).
struct TuningGroup {
    MenuText name;
    MenuText help;
    bool player;
};

struct TuningRow {
    int group;        // a group's rows are together, in the groups' order
    const char *name; // console name
    const char *key;  // lba2.cfg key
    TuningKind kind;
    int def, min, max, step;
    const char *names[4]; // a choice's value names
    const char *help;     // the console help
    bool experimental;    // its ring is Experimental
};

int Tuning_GroupCount();
const TuningGroup &Tuning_Group(int g);
int Tuning_Count();
const TuningRow &Tuning_Row(int i);
int Tuning_Value(int i);
// A value as its row shows it: On or Off, a choice's name, a number.
const char *Tuning_ValueText(int i, int value, char *buf, size_t n);
// Left (-1) or Right (+1): a number steps and stops at its ends, a choice goes round.
void Tuning_Step(int i, int dir);
void Tuning_Default(int i);                   // Del: back to its default
bool Tuning_Set(const char *name, int value); // `set cam_ease_ms 450`; false: no such row, or out of range
bool Tuning_PresetsSet(int i);                // a tuning value: presets put it back to its default

// The values, for the presets, Reset settings and their undo.
void Tuning_Get(int *out);
void Tuning_Put(const int *in);
void Tuning_Defaults();       // every row, as Reset settings does
void Tuning_PresetDefaults(); // the tuning values only, as choosing a preset does
bool Tuning_AnyChanged();     // a value differs from its default
bool Tuning_PresetChanged();  // a tuning value differs from its default

enum SettingKind { K_CHOICE,
                   K_TOGGLE,
                   K_STEPS,
                   K_SLIDER };

struct Setting {
    const char *id;
    MenuText label;
    SettingKind kind;
    int max;            // last value (choices: count - 1)
    MenuText names[10]; // value names for choices, toggles and steps
    int fresh;          // what a fresh install has (= Improved)
    int original;       // what Original sets, when presetSets
    bool presetSets;
    MenuText help; // the short line, said as the cursor comes to the row
    MenuText more; // long help's second window; NO_TEXT: none
};

enum {
    S_TEXT_LANG,
    S_VOICE_LANG,
    S_SUBTITLES,
    S_BACKGROUND,
    S_FONT,
    S_RESOLUTION,
    S_FULLSCREEN,
    S_VSYNC,
    S_FPS,
    S_IMAGE,
    S_MASTER,
    S_SFX,
    S_VOICES,
    S_MUSIC,
    S_REVERSE,
    S_PADNAMES,
    S_CAM_OUT,
    S_CAM_IN,
    S_MOVIE_CAM,
    S_INVERT,
    S_SENS,
    S_FIXBUGS,
    // lba2cc's Renderer row and its three rendering rows on Display and graphics, in place of
    // the prototype's Image (open questions 2 and 20, decided 2026-12-05).
    S_RENDERER,
    S_TEXFILTER,
    S_DITHER,
    S_SCALING,
    S_ASK_OVERWRITE,
    S_MENU_SYSTEM,
    // lba2cc's camera rows, one pair for each device, in place of the prototype's Invert camera
    // and Camera speed (open question 3, settled 2026-12-24).
    S_MOUSE_INVERT,
    S_MOUSE_SPEED,
    S_STICK_INVERT,
    S_STICK_SPEED,
    S_CAM_PLACE, // where the indoors camera's Auto holds Twinsen on the screen
    S_COUNT
};

const Setting &MenuSettings_Def(int s);
int MenuSettings_Value(int s);
// Sets a value as it is given (a slider's drag, a script's `set`); false when out of its range.
bool MenuSettings_Put(int s, int value);
// Left (-1) or Right (+1) on its row: a choice goes round, a slider stops at its ends. The
// Resolution and Fullscreen rows change the screen itself.
void MenuSettings_Step(int s, int dir);
// What its row shows, in that language (0 English, as `state` and the trace have it): the
// value's name, a slider's number, the screen in use.
const char *MenuSettings_ValueText(int s, char *buf, size_t n, int lang = 0);
// "Changed is a colour": it differs from a fresh install or, for a setting presets set, from
// the chosen preset.
bool MenuSettings_Changed(int s);
// Every value as a fresh install has it, on Improved.
void MenuSettings_Fresh();
// The value itself, for the prototype's switch that steps a row from a function key (padnames).
int *MenuSettings_Slot(int s);

// The presets: 0 Improved, 1 Original.
int Presets_Chosen();
MenuText Presets_Name(int preset);
bool Presets_Changed(); // the player's values differ from the chosen preset's
// Keeps a settings backup first (Undo preset), then sets every value presets set.
void Presets_Apply(int preset);
// Every setting but the languages as a fresh install has it, every More options row, the
// bindings and the preset, after a backup (Undo reset).
void MenuSettings_ResetAll();

// The two settings backups and their undo rows: a preset's, and Reset settings'.
enum { BACK_PRESET,
       BACK_RESET };
enum { BACKUP_DIFF_MAX = 1 + S_COUNT + 1 + TUNING_MAX };
// What the undo would change, in the order its help names it (names holds BACKUP_DIFF_MAX),
// in the Text language; 0: nothing, and its row is not offered.
int Presets_UndoNames(int which, const char **names);
bool Presets_UndoOffered(int which);
void Presets_Undo(int which);
void Presets_ForgetBackups(); // as a fresh start has it
