// lba2cc's answers to the doors whose pages have not come over yet: the game and its saves
// (OPTIONS_GAME.H; the game menu, Load game and Save game), Keys and buttons
// (OPTIONS_BINDINGS.H, the menu plan's M6) and What's new (OPTIONS_WHATSNEW.H, M5). The loop
// names them, so they are answered; none of their pages is reachable here but Keys and
// buttons' stand-in, which the run loop closes before it is drawn, and each answer gives way
// to the real one in the step that brings its page.
//
// One of them does work: the menu closes on the game. Leaving the new menu's first page plays
// (OPTIONS_MENU.CPP Pop, then Play), and here playing is going back to where OptionsMenu was
// called from: Options_Run's loop ends when Game_Playing() says so.
#include "OPTIONS_BINDINGS.H"
#include "OPTIONS_GAME.H"
#include "OPTIONS_HOST.H"
#include "OPTIONS_UI.H"
#include "OPTIONS_WHATSNEW.H"

#include <stdio.h>
#include <string.h>

static bool s_closed;

void Game_Start() { s_closed = false; }
void Game_Play() { s_closed = true; }
bool Game_Playing() { return s_closed; }
void Game_Stop() { s_closed = false; }

// The menu opens over a game the player is in, or over the game menu before one; either way
// the Options are left back to where they were opened from, never to a new game.
bool Game_InProgress() { return true; }
bool Game_CanResume() { return true; }
bool Game_HaveCurrent() { return false; }
bool Game_HaveSaves() { return false; }
bool Game_HaveAutosave() { return false; }
bool Game_Unsaved() { return false; }
int Game_SaveCount() { return 0; }
const char *Game_SaveName(int i) {
    (void)i;
    return "";
}
const char *Game_AutosaveName() { return ""; }
int Game_PlayingSave() { return -1; }
const char *Game_PlayingWhat() { return ""; }
void Game_New() {}
void Game_Load(int save) { (void)save; }
void Game_ResumeCurrent() {}
int Game_Save(int over) {
    (void)over;
    return -1;
}
void Game_DeleteSave(int i) { (void)i; }
void Game_MenuKey() {}
void Game_PageKey() {}
void Game_NextScene() {}
void Game_Quit() {}
bool Game_QuitShown() { return false; }
void Game_StartAgain() {}
void Game_NoteSaved() {}
bool Game_JustSaved() { return false; }
static GameSpot NoSpot() {
    GameSpot s;
    s.island = 0, s.scene = 0, s.t = 0;
    return s;
}
GameSpot Game_Spot() { return NoSpot(); }
bool Game_Dimmed() { return false; }
GameSpot Game_CurrentSpot() { return NoSpot(); }
GameSpot Game_SaveSpot(int save) {
    (void)save;
    return NoSpot();
}
void Game_UnderMenu(bool inGame) { (void)inGame; }
void Game_UnderOptions() {}

// Keys and buttons: no page yet. Its row opens a page the run loop (OPTIONS_RUN.CPP) takes as
// today's Controller page and closes again before it is drawn; its Return row is kept so the
// cursor has a row while it is open, and it says nothing, so the row's help is still there,
// whole, when the Controller page comes back. The menu's own keys are the host's
// (OPTIONS_HOST.CPP); a game action never opens a page from inside the menu.
static const Row kKeysRows[] = {{R_RETURN, HQR(26), 0, NO_TEXT, NULL, NULL, NO_TEXT}};
static void KeysSay() {}
static const PageHooks kKeysHooks = {NULL, NULL, KeysSay, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL};
void MenuBindings_Pages(Page *pages) {
    const Page keys = {LABEL(MENU_LABEL_KEYS_BUTTONS), kKeysRows, 1, &kKeysHooks, true};
    pages[P_KEYS] = keys;
}
bool MenuBindings_ActionPressed(const char *action) {
    (void)action;
    return false;
}
int MenuBindings_LegendPadFamily() { return Host_LastInputWasPad() ? 1 : 0; }

// After a pad press, the legend names the pad's buttons for the menu's fixed keys (A Enter,
// B Esc, X Del, Back Tab, Y Space), as the host maps them.
static const char *PadName(const char *key) {
    if (!Host_LastInputWasPad())
        return key;
    static const char *const kFixed[][2] = {{"Enter", "A"}, {"Esc", "B"}, {"Del", "X"}, {"Tab", "Back"}, {"Space", "Y"}};
    for (size_t i = 0; i < sizeof kFixed / sizeof kFixed[0]; i++)
        if (!strcmp(key, kFixed[i][0]))
            return kFixed[i][1];
    return key;
}

// A key of several keys is named one at a time into one buffer, however many it joins.
const char *MenuBindings_LegendKey(const char *key) {
    if (!strchr(key, CHIP_AND[0]))
        return PadName(key);
    static char joined[48];
    joined[0] = 0;
    for (const char *part = key;;) {
        const char *and_ = strchr(part, CHIP_AND[0]);
        char one[24];
        snprintf(one, sizeof one, "%.*s", and_ ? (int)(and_ - part) : (int)strlen(part), part);
        strncat(joined, PadName(one), sizeof joined - strlen(joined) - 1);
        if (!and_)
            return joined;
        strncat(joined, CHIP_AND, sizeof joined - strlen(joined) - 1);
        part = and_ + 1;
    }
}

// What's new: nothing is new until the menu can say what moved (the plan's S5 and M5).
void WhatsNew_Pages(Page *pages) { (void)pages; }
bool WhatsNew_LineShown() { return false; }
bool WhatsNew_RowNew(const Row &r) {
    (void)r;
    return false;
}
bool WhatsNew_TuningNew(int i) {
    (void)i;
    return false;
}
void WhatsNew_Frame(const Row *cursor) { (void)cursor; }
void WhatsNew_NextRun() {}
