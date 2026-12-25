// Everything OPTIONS_MENU.CPP calls beyond itself, as nothing: no game, no host, no settings.
// The test (test_menu_guards.cpp, ../menu_prompts/test_menu_prompts.cpp) defines the pages and
// the trace it reads, and sets the two answers below.
#include "OPTIONS.H"
#include "OPTIONS_BINDINGS.H"
#include "OPTIONS_INTERNAL.H"
#include "OPTIONS_LANG.H"
#include "OPTIONS_UI.H"
#include "OPTIONS_WHATSNEW.H"

const Page kMenuGamePages[3] = {};
const char *kMenuVersion = "test";
bool g_stubInProgress = false; // a game is under the menu
Setting g_stubSetting;         // every setting
int g_menuSwWhole = 1;
int g_menuSwLonghelp = 0;

const char *Game_AutosaveName() { return ""; }
void Game_DeleteSave(int) {}
bool Game_HaveSaves() { return false; }
bool Game_InProgress() { return g_stubInProgress; }
bool Game_Load(int) { return true; }
void Game_MenuKey() {}
void Game_New() {}
void Game_NextScene() {}
void Game_NoteSaved() {}
void Game_PageKey() {}
void Game_Play() {}
bool Game_Playing() { return false; }
int Game_PlayingSave() { return -1; }
void Game_Quit() {}
bool Game_QuitShown() { return false; }
void Game_ResumeCurrent() {}
bool Game_Save(int, const char *) { return true; }
bool Game_NameFree(const char *) { return true; }
void Game_ErrorSound() {}
int Game_SaveCount() { return 0; }
const char *Game_SaveName(int) { return ""; }
void Game_Start() {}
void Game_StartAgain() {}
void Game_Stop() {}
bool Game_Unsaved() { return false; }

bool Host_Fullscreen() { return false; }
bool Host_LastInputWasPad() { return false; }
bool Host_CanType() { return false; }
void Host_StartTyping() {}
S32 Host_Typed() { return 0; }
S32 Ui_GameFontWidth(const char *) { return 0; }
bool Host_OpenConsole(bool) { return true; }
U32 Host_LogicalH() { return 480; }
U32 Host_LogicalW() { return 640; }
U32 Host_PhysH() { return 480; }
U32 Host_PhysW() { return 640; }
void Host_Pointer(HostPointer *out) { *out = HostPointer(); }
bool Host_Pressed(UiKey) { return false; }
void Host_PressNow(UiKey) {}
S32 Host_RawPressed() { return 0; }
bool Host_RuleChoseWide() { return false; }
U32 Host_TimeMs() { return 0; }
void Host_Unpress(UiKey) {}

const char *Lang_Find(const char *, int) { return NULL; }
const char *Lang_Tr(const char *english, int) { return english; }
const char *Menu_FormatPresetRow(char *buf, size_t n, int, bool, int) {
    if (n)
        buf[0] = 0;
    return buf;
}
int Menu_LastPointer() { return 0; }
void Menu_QuestionLegend(const char **, MenuText *, int *n) { *n = 0; }
bool Menu_VoiceFits(const char *, const Row *) { return true; }
bool MenuBindings_ActionPressed(const char *) { return false; }
void MenuBindings_Pages(Page *) {}
bool MenuSettings_Changed(int) { return false; }
const Setting &MenuSettings_Def(int) { return g_stubSetting; }
void MenuSettings_Fresh() {}
bool MenuSettings_Put(int, int) { return false; }
void MenuSettings_ResetAll() {}
void MenuSettings_Step(int, int) {}
int MenuSettings_Value(int) { return 0; }
const char *MenuSettings_ValueText(int, char *buf, size_t n, int) {
    if (n)
        buf[0] = 0;
    return buf;
}
const char *MenuText_In(MenuText t, int) { return t.s ? t.s : ""; }
void MenuVoice_Say(MenuVoice &, const char *, bool) {}
bool MenuVoice_Turn(MenuVoice &) { return false; }
void MoreOptions_Pages(Page *) {}
void Presets_Apply(int) {}
bool Presets_Changed() { return false; }
int Presets_Chosen() { return 0; }
void Presets_Undo(int) {}
int Presets_UndoNames(int, const char **) { return 0; }
int Tuning_Count() { return 0; }
const TuningRow &Tuning_Row(int) {
    static TuningRow none;
    return none;
}
void WhatsNew_Frame(const Row *) {}
bool WhatsNew_LineShown() { return false; }
void WhatsNew_NextRun() {}
void WhatsNew_Pages(Page *) {}
