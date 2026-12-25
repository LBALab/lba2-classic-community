/* The new menu's prompts (the legend: "[Enter] Open  [Esc] Back").
 *
 *   1. what they name: only the keys the row under the cursor and its page take now;
 *   2. what a pad's buttons are called, by the pad's kind and by the Button names row;
 *   3. which device they name as the menu opens. */
#include "OPTIONS.H"
#include "OPTIONS_INTERNAL.H"
#include "OPTIONS_PADNAMES.H"
#include "OPTIONS_PARTS.H"

#include <SYSTEM/KEYBOARD_KEYS.H>

#include <cstdio>
#include <cstring>
#include <string>

Page g_menuPages[P_COUNT];
void Menu_Trace(const char *, ...) {}
extern bool g_stubInProgress; // menu_guards_stubs.cpp
extern Setting g_stubSetting;

static int failures;
static void Want(const char *what, const std::string &got, const std::string &want) {
    if (got != want) {
        printf("FAIL %s: '%s', want '%s'\n", what, got.c_str(), want.c_str());
        failures++;
    }
}

/* The prompts of a row, as the menu says them: each key, then its word in English. The arrows are
 * the 8x8 font's signs. */
static std::string Prompts(const Row *row) {
    const char *keys[8];
    MenuText words[8];
    int n = 0;
    Menu_LegendFor(row, keys, words, &n);
    std::string out;
    for (int i = 0; i < n; i++) {
        std::string key;
        for (const char *k = keys[i]; *k; k++)
            key += *k == '\x11' ? "<" : *k == '\x10' ? ">"
                                    : *k == '\x18'   ? "^"
                                    : *k == '\x19'   ? "v"
                                    : *k == '\x1f'   ? "/"
                                                     : std::string(1, *k);
        const char *word = LocalizedMenuLabels[words[i].id].lang[0];
        if (!strncmp(word, "legend|", 7))
            word += 7;
        out += (i ? ", " : "") + key + " " + word;
    }
    return out;
}
static void Menu(int page) {
    Menu_OpenAlone(page);
    g_menuDepth = 1;
    g_menuStack[0].page = page;
}
static std::string Of(int page, RowType type, int arg = 0) {
    Menu(page);
    Row r = {};
    r.type = type;
    r.arg = arg;
    return Prompts(&r);
}
static std::string OfSetting(int kind, RowCheck active = NULL) {
    Menu(P_SOUND);
    g_stubSetting.kind = (decltype(g_stubSetting.kind))kind;
    Row r = {};
    r.type = R_SETTING;
    r.active = active;
    return Prompts(&r);
}
static bool Never() { return false; }

static void Rows() {
    g_stubInProgress = false;
    Want("New game at the title, with nothing to go back to", Of(P_MAIN, R_GAME, M_NEW), "Enter Choose");
    Want("Options at the title", Of(P_MAIN, R_GAME, M_OPTIONS), "Enter Open");
    g_stubInProgress = true;
    Want("Resume in play", Of(P_MAIN, R_GAME, M_RESUME), "Enter Choose, Esc Resume");
    Want("Load game in play", Of(P_MAIN, R_GAME, M_LOAD), "Enter Open, Esc Resume");
    Want("a save on Load game", Of(P_LOAD, R_SAVE), "Enter Load, Del Delete, Esc Back");
    Want("the autosave, which is never deleted", Of(P_LOAD, R_AUTOSAVE), "Enter Load, Esc Back");
    Want("a save on Save game", Of(P_SAVE, R_SAVE), "Enter Save, Del Delete, Esc Back");
    Want("New save", Of(P_SAVE, R_NEW_SAVE), "Enter Save, Esc Back");
    Want("a page of Options", Of(P_HUB, R_CATEGORY, P_SOUND), "Enter Open, Esc Back");
    Want("Keys and buttons", Of(P_CONTROLS, R_ACTION, A_KEYS), "Enter Open, Esc Back");
    Want("a choice", OfSetting(K_CHOICE), "<>/Enter Change, Esc Back");
    Want("a switch", OfSetting(K_TOGGLE), "<>/Enter Change, Esc Back");
    Want("a volume, which Enter does nothing to", OfSetting(K_SLIDER), "<> Adjust, Esc Back");
    Want("a dimmed row, which takes no key", OfSetting(K_CHOICE, Never), "Esc Back");
    Menu(P_LOAD);
    Want("a page with no row", Prompts(NULL), "Esc Back");
}

/* A, B, X, Y and Back of a pad, as the names say them. */
static std::string Names(S32 chosen, PlatformGamepadKind kind, bool byLabel = false) {
    std::string out;
    for (U32 b = K_GAMEPAD_A; b <= K_GAMEPAD_BACK; b++) {
        const char *name = PadNames_Button(PadNames_Family(chosen, kind), byLabel, b);
        out += std::string(b > K_GAMEPAD_A ? " " : "") + (name ? name : "?");
    }
    return out;
}
static void Pads() {
    const char *const xbox = "A B X Y View", *const ps = "Cross Circle Square Triangle Create",
                      *const nintendo = "B A Y X -";
    Want("an Xbox pad", Names(0, PLATFORM_GAMEPAD_KIND_XBOX), xbox);
    Want("a PlayStation pad", Names(0, PLATFORM_GAMEPAD_KIND_PLAYSTATION), ps);
    Want("a Nintendo pad, by place", Names(0, PLATFORM_GAMEPAD_KIND_NINTENDO), nintendo);
    Want("a Nintendo pad, by label", Names(0, PLATFORM_GAMEPAD_KIND_NINTENDO, true), "A B X Y -");
    Want("a pad of no known kind", Names(0, PLATFORM_GAMEPAD_KIND_OTHER), xbox);
    Want("no pad", Names(0, PLATFORM_GAMEPAD_KIND_NONE), xbox);
    Want("PlayStation chosen for a pad that says Xbox", Names(PADS_PLAYSTATION, PLATFORM_GAMEPAD_KIND_XBOX), ps);
    Want("Nintendo chosen for one that says nothing", Names(PADS_NINTENDO, PLATFORM_GAMEPAD_KIND_OTHER), nintendo);
    Want("Xbox chosen for a PlayStation pad", Names(PADS_XBOX, PLATFORM_GAMEPAD_KIND_PLAYSTATION), xbox);
    Want("a value the row does not have", Names(9, PLATFORM_GAMEPAD_KIND_PLAYSTATION), ps);
    Want("a stick", PadNames_Button(PADS_XBOX, false, K_GAMEPAD_LSTICK_UP) ? "named" : "none", "none");
    Want("a key", PadNames_Button(PADS_XBOX, false, K_ENTER) ? "named" : "none", "none");
}

static void Opening() {
    struct {
        const char *what;
        MenuDevices now;
        bool was, want;
    } const cases[] = {
        {"opened by a key", {true, false, true, true}, true, false},
        {"opened by a pad's button", {false, true, true, true}, false, true},
        {"a key pressed after the button", {true, true, true, true}, true, false},
        {"nothing pressed, on a desktop", {false, false, true, true}, false, false},
        {"the mouse since a pad was used", {false, false, true, true}, true, true},
        {"a console with a pad and no keyboard", {false, false, false, true}, false, true},
        {"a phone with neither", {false, false, false, false}, false, false},
    };
    for (const auto &c : cases)
        Want(c.what, PadNames_AtOpening(c.now, c.was) ? "pad" : "keyboard", c.want ? "pad" : "keyboard");
}

int main() {
    Rows();
    Pads();
    Opening();
    if (failures)
        return 1;
    printf("PASS: the prompts name what the row takes, by the pad's own names, for the device in use\n");
    return 0;
}
