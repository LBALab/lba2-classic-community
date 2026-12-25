// lba2cc's answers to the game door (OPTIONS_GAME.H) and to the doors whose pages have not come
// over yet: Keys and buttons (OPTIONS_BINDINGS.H, the menu plan's M6) and What's new
// (OPTIONS_WHATSNEW.H, M5). The loop names those, so they are answered; none of their pages is
// reachable here but Keys and buttons' stand-in, which the run loop closes before it is drawn,
// and each answer gives way to the real one in the step that brings its page.
//
// The game door notes what the player chose and does nothing else: the menu closes, and
// MainGameMenu carries the choice out, as it does for today's menu (Options_RunGameMenu). So
// playing here is going back to where the menu was called from: the run loop ends when
// Game_Playing() or Game_QuitShown() says so. The saves are SAVELIST.H's, read as Load game or
// Save game opens. A save alone is made here and now, while the menu is up.
#include "OPTIONS_ANSWER.H"
#include "OPTIONS_BINDINGS.H"
#include "OPTIONS_GAME.H"
#include "OPTIONS_HOST.H"
#include "OPTIONS_INTERNAL.H"
#include "OPTIONS_TRACE.H"
#include "OPTIONS_RUN.H"
#include "OPTIONS_UI.H"
#include "OPTIONS_WHATSNEW.H"

#include "../SAVELIST.H"

#include <SYSTEM/LIMITS.H> // ADELINE_MAX_PATH

#include <stdio.h>
#include <string.h>

static bool s_closed;
static bool s_quit;
static bool s_savedFromPlay;
static S32 s_choice = GAME_CHOICE_BACK;

// The Options opened alone (Options_Run) are left back to where they were opened from, never to
// a new game, so a game is said to go on; the game menu says whether one does.
static bool s_onGameMenu;
static bool s_inGame = true;
static U8 s_picture[SAVE_PICTURE_W * SAVE_PICTURE_H];
static bool s_havePicture;
static bool s_savesRead; // the list says what saves there are; until then, today's menu's rows do

void Options_GameMenuBegin(bool inGame) {
    s_onGameMenu = true;
    s_inGame = inGame;
    s_savesRead = false;
    // In a game no picture is shown, and the save need not be read.
    s_havePicture = !inGame && Options_GameOffers(GAME_CHOICE_RESUME) && Options_GamePicture(s_picture);
}
S32 Options_GameMenuEnd() {
    s_onGameMenu = false;
    s_inGame = true;
    s_havePicture = false;
    return s_choice;
}
static char s_pictureOf[ADELINE_MAX_PATH]; // the save whose picture is kept
static bool s_haveNow;                     // the picture of the game on screen is made
int Options_GameReadSaves() {
    s_haveNow = false;
    s_pictureOf[0] = 0; // the same file may hold another save now
    s_savesRead = true;
    const int count = (int)SaveList_Read();
    // its file | the name its row shows | the small words under it
    for (int i = SaveList_HasAutosave() ? -1 : 0; i < count; i++)
        Menu_Trace("save %s | %s | %s", SaveList_Path(i), SaveList_Shown(i), Game_SaveAbout(i));
    return count;
}

// A picture for GameSpot: `island` says whose it is, `scene` which save.
enum { SPOT_CURRENT,
       SPOT_SAVE,
       SPOT_NOW }; // the game on screen, as a save made now would show it
static GameSpot MakeSpot(int whose, int save) {
    GameSpot s;
    s.island = whose, s.scene = save, s.t = 0;
    return s;
}

// The last save's picture asked for is kept: the page asks each frame. A save with none (an old or
// damaged one) shows black, so the rows stay where they are.
const U8 *Options_GameSpotPicture(const GameSpot &spot) {
    static U8 picture[SAVE_PICTURE_W * SAVE_PICTURE_H];
    if (spot.island == SPOT_CURRENT)
        return s_havePicture ? s_picture : NULL;
    if (spot.island == SPOT_NOW) {
        static U8 now[SAVE_PICTURE_W * SAVE_PICTURE_H];
        if (!s_haveNow)
            Options_GameScreenPicture(now);
        s_haveNow = true;
        return now;
    }
    const char *path = SaveList_Path(spot.scene);
    if (strcmp(s_pictureOf, path)) {
        snprintf(s_pictureOf, sizeof s_pictureOf, "%s", path);
        if (!Options_GameSavePicture(path, picture))
            memset(picture, 0, sizeof picture);
    }
    return picture;
}

void Game_Start() {
    s_closed = s_quit = s_savedFromPlay = false;
    s_choice = GAME_CHOICE_BACK;
}
void Game_Play() { s_closed = true; }
bool Game_Playing() { return s_closed; }
void Game_Stop() { s_closed = false; }

bool Game_InProgress() { return s_inGame; }
bool Game_CanResume() { return s_inGame || Options_GameOffers(GAME_CHOICE_RESUME); }
bool Game_HaveCurrent() { return s_havePicture; }
bool Game_HaveSaves() {
    if (s_savesRead)
        return SaveList_Count() > 0 || SaveList_HasAutosave();
    return s_onGameMenu && Options_GameOffers(GAME_CHOICE_LOAD);
}
bool Game_HaveAutosave() { return SaveList_HasAutosave() != FALSE; }
bool Game_Unsaved() { return Options_GamePlayUnsaved(s_inGame); }
int Game_SaveCount() { return (int)SaveList_Count(); }
const char *Game_SaveName(int i) { return SaveList_Shown(i); }
const char *Game_AutosaveName() { return SaveList_Shown(-1); }
const char *Game_SaveAbout(int i) {
    static char about[128];
    char when[32];
    const char *place = strcmp(SaveList_Place(i), SaveList_Shown(i)) ? SaveList_Place(i) : "";
    SaveList_When(i, MenuText_In(LABEL(MENU_LABEL_SAVE_DATE), MenuSettings_Value(S_TEXT_LANG)), when, sizeof when);
    snprintf(about, sizeof about, "%s%s%s", place, place[0] && when[0] ? ", " : "", when);
    return about;
}
int Game_PlayingSave() { return Options_GamePlayingSave(); }
const char *Game_PlayingWhat() { return ""; }
void Game_New() { s_choice = GAME_CHOICE_NEW; }
bool Game_Load(int save) {
    if (!Options_GameTakeSave(SaveList_Path(save), SaveList_Name(save))) {
        Menu_Trace("refuse %s", SaveList_Path(save));
        return false;
    }
    s_choice = GAME_CHOICE_LOAD_TAKEN;
    Menu_Trace("load %s", SaveList_Path(save));
    return true;
}
void Game_ResumeCurrent() { s_choice = GAME_CHOICE_RESUME; }
void Game_ErrorSound() { Options_GameErrorSound(); }
bool Game_NameFree(const char *name) { return Options_GameNameFree(name); }
bool Game_Save(int over, const char *name) {
    const bool saved = over >= 0 ? Options_GameSave(SaveList_Path(over), SaveList_Name(over)) : Options_GameSave(NULL, name);
    Menu_Trace(saved ? "saved" : "save failed");
    if (saved) // the game menu offers Load game by it
        Options_GameReadSaves();
    if (s_onGameMenu)
        Options_GameSaveResultSound(saved);
    else if (!saved) // from play's Save key, the game says how a save went once it is back
        Options_GameErrorSound();
    return saved;
}
void Game_DeleteSave(int i) {
    Menu_Trace("delete %s", SaveList_Path(i));
    if (!SaveList_Delete(i)) {
        Menu_Trace("not deleted");
        Options_GameErrorSound();
    }
}
void Game_MenuKey() {}
void Game_PageKey() {}
void Game_NextScene() {}
void Game_Quit() {
    s_choice = GAME_CHOICE_QUIT;
    s_quit = true;
}
bool Game_QuitShown() { return s_quit; }
void Game_StartAgain() {}
void Game_NoteSaved() { s_savedFromPlay = true; }
bool Options_GameSavedFromPlay() { return s_savedFromPlay; }
bool Game_JustSaved() { return false; }
GameSpot Game_Spot() { return MakeSpot(SPOT_NOW, 0); }
bool Game_Dimmed() { return false; }
GameSpot Game_CurrentSpot() { return MakeSpot(SPOT_CURRENT, 0); }
GameSpot Game_SaveSpot(int save) { return MakeSpot(SPOT_SAVE, save); }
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
