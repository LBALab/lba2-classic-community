// lba2cc's answer to the settings door (OPTIONS_SETTINGS.H). The menu prototype answers the
// same header with values in memory (its src/menu_settings.cpp and menu_tuning.cpp).
//
// More options' rows are lba2cc's settings tables themselves: every row with a console name
// and no row on today's Options pages, read from its live value and written through
// Settings_Apply, so a change does what the console's `set` does and lba2.cfg is written as
// it is today, when the game leaves. What the tables do not say (the group a table's rows
// form, a row's kind, a number's step, a choice's names, the experimental mark) is in the
// menu's own table below, keyed by console name: the start of the menu plan's step S2.
//
// The Options pages' settings (S_*) and the presets have no page of the new menu yet (the plan's
// M2 and M4): until then they answer with the game's Text language and nothing else.
#include "OPTIONS_SETTINGS.H"

#include "OPTIONS_LANG.H"
#include "OPTIONS_TRACE.H"

#include "../CONFIG_FILE.H"
#include "../MESSAGE.H"
#include "../RETAILFIX.H"
#include "../SETTINGS.H"

#include <assert.h>
#include <stdio.h>
#include <string.h>

// ───────────────────────────── More options' rows ─────────────────────────────

// A group is a table where rows are declared (ConfigFile_SettingTable's order), in the order
// the page lists them. Its rows are the player's settings, or tuning values a preset will put
// back to their defaults (the plan's "What a preset leaves alone").
struct GroupDef {
    S32 table;
    TuningGroup group;
};
static const GroupDef kGroups[] = {
    {3, {"Auto camera", "The Auto camera's timings, zones and HD framing.", false}},
    {1, {"Mouse", "How the mouse turns the camera, and where the cursor may go.", true}},
    {2, {"Gamepad", "The right stick's camera and the stick deadzone.", true}},
    {0, {"Graphics", "The GPU renderers' scale, texture filter and scene.", true}},
    {4, {"Sound", "The CD music's volume.", true}},
    {5,
     {"Fix retail bugs",
      "Bugs of the 1997 game. Yes fixes them all, No plays by the original's rules, Custom lets "
      "each switch decide.",
      true}},
};
enum { GROUP_COUNT = sizeof kGroups / sizeof kGroups[0] };

// Rows with a console name that today's Options pages already show, or that come to More
// options at a later step: they are not listed.
static const char *const kNotListed[] = {
    "gfx_dither", "gfx_texfilter", "gfx_presentfilter",                       // Display
    "snd_wave", "snd_voice", "snd_music", "snd_master", "snd_reverse_stereo", // Volume, Advanced
    "cam_follow", "cam_interior",                                             // Camera
    "menu_system",                                                            // M3, with the tags
};

// What the settings tables do not say. A row not named here is a switch when its values are
// 0 and 1, else a number that steps by one.
// A choice that steps by a rule of its own (RetailFix_MenuNext); NULL: in order, round.
typedef S32 NextRule(S32 dir);
struct RowDef {
    const char *cvar;
    TuningKind kind;
    int step;
    const char *names[4];
    bool experimental; // lba2cc's docs call it experimental (docs/CAMERA.md)
    bool first;        // its group's first row: the master switch before its parts
    NextRule *next;
};
static const RowDef kRowDefs[] = {
    {"cam_recenter_delay", TUNING_NUMBER, 5, {NULL}, false, false, NULL},
    {"cam_hd_cap", TUNING_NUMBER, 5, {NULL}, false, false, NULL},
    {"cam_hd_pitch", TUNING_NUMBER, 5, {NULL}, false, false, NULL},
    {"cam_ground_clear", TUNING_NUMBER, 50, {NULL}, false, false, NULL},
    {"cam_manual_hold", TUNING_NUMBER, 5, {NULL}, false, false, NULL},
    {"cam_zone_anchor", TUNING_TOGGLE, 1, {NULL}, true, false, NULL},
    {"cam_world_return", TUNING_NUMBER, 50, {NULL}, false, false, NULL},
    {"cam_ease_ms", TUNING_NUMBER, 50, {NULL}, false, false, NULL},
    {"cam_target_ms", TUNING_NUMBER, 50, {NULL}, false, false, NULL},
    {"cam_shot_blend_ms", TUNING_NUMBER, 50, {NULL}, false, false, NULL},
    {"mouse_confine", TUNING_CHOICE, 1, {"Never", "Fullscreen", "Always"}, false, false, NULL},
    {"cam_mouse_drag", TUNING_CHOICE, 1, {"Free orbit", "Right-drag"}, false, false, NULL},
    {"cam_glide", TUNING_NUMBER, 5, {NULL}, false, false, NULL},
    {"pad_deadzone", TUNING_NUMBER, 500, {NULL}, false, false, NULL},
    {"quality", TUNING_NUMBER, 1, {NULL}, false, false, NULL},
    {"snd_cd", TUNING_NUMBER, 8, {NULL}, false, false, NULL},
    {"fix_retail", TUNING_CHOICE, 1, {"No", "Yes", "Custom"}, false, true, RetailFix_MenuNext},
};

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
    assert(s_count < TUNING_MAX && "More options holds every listed row (TUNING_MAX)");
    if (s_count >= TUNING_MAX)
        return;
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
    t.experimental = d && d->experimental;
    s_defs[s_count] = d;
    s_settings[s_count++] = s;
}

static void Build() {
    if (s_count)
        return;
    for (int g = 0; g < GROUP_COUNT; g++) {
        S32 n = 0;
        const T_SETTING *table = ConfigFile_SettingTable(kGroups[g].table, &n);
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

const char *Tuning_ValueText(int i, int v, char *buf, size_t n) {
    const TuningRow &t = Tuning_Row(i);
    if (t.kind == TUNING_TOGGLE)
        snprintf(buf, n, "%s", v ? "On" : "Off");
    else if (t.kind == TUNING_CHOICE && v >= t.min && v - t.min < 4 && t.names[v - t.min])
        snprintf(buf, n, "%s", t.names[v - t.min]);
    else
        snprintf(buf, n, "%d", v);
    return buf;
}

static void Put(int i, int v, const char *how) {
    Settings_Apply(s_settings[i], (S32)v);
    char buf[24];
    Menu_Trace("%s %s=%s", how, s_rows[i].name, Tuning_ValueText(i, Tuning_Value(i), buf, sizeof buf));
}

void Tuning_Step(int i, int dir) {
    const TuningRow &t = Tuning_Row(i);
    int v = Tuning_Value(i);
    if (s_defs[i] && s_defs[i]->next) {
        v = (int)s_defs[i]->next(dir); // Fix retail bugs: Custom once a fix is changed
    } else if (t.kind == TUNING_NUMBER) {
        const long w = (long)v + (long)dir * t.step;
        v = w < t.min ? t.min : w > t.max ? t.max
                                          : (int)w;
    } else {
        const int count = t.max - t.min + 1;
        v = t.min + ((v - t.min + dir) % count + count) % count;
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
void Tuning_Put(const int *in) {
    for (int i = 0; i < Tuning_Count(); i++)
        if (in[i] != Tuning_Value(i))
            Settings_Apply(s_settings[i], (S32)in[i]);
}
void Tuning_Defaults() {
    for (int i = 0; i < Tuning_Count(); i++)
        Tuning_Default(i);
}
void Tuning_PresetDefaults() {
    for (int i = 0; i < Tuning_Count(); i++)
        if (Tuning_PresetsSet(i))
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

const Setting &MenuSettings_Def(int s) {
    (void)s;
    static Setting none;
    return none;
}

int MenuSettings_Value(int s) { return s == S_TEXT_LANG ? TextLanguage() : 0; }
bool MenuSettings_Put(int s, int value) {
    (void)s, (void)value;
    return false;
}
void MenuSettings_Step(int s, int dir) { (void)s, (void)dir; }
const char *MenuSettings_ValueText(int s, char *buf, size_t n, int lang) {
    (void)s, (void)lang;
    if (n)
        buf[0] = 0;
    return buf;
}
bool MenuSettings_Changed(int s) {
    (void)s;
    return false;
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
