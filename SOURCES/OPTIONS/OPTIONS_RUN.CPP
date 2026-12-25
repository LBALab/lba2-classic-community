// The new menu inside lba2cc: its loop, run from today's menu (OPTIONS_RUN.H). Each frame takes
// the input, lets the menu update and draw itself into Log, and presents, as the prototype's
// own main loop does; the menu neither waits for a key nor presents a frame itself.
#include "OPTIONS_RUN.H"

#include "OPTIONS_ANSWER.H"
#include "OPTIONS_CANVAS.H"

#include "OPTIONS.H"
#include "OPTIONS_INTERNAL.H"
#include "OPTIONS_LOGO.H"
#include "OPTIONS_PIECES.H"
#include "OPTIONS_TRACE.H"

#include "../CONSOLE/CONSOLE.H" /* Console_IsOpen */
#include "../INPUT.H"

#include <SVGA/DIRTYBOX.H>
#include <SVGA/SCREEN.H>
#include <SYSTEM/FASTCPY.H> /* FastCopy, behind CopyScreen */

#include <stdio.h>
#include <string.h>

static void Present() {
    BoxStaticAdd(0, 0, (S32)ModeDesiredX - 1, (S32)ModeDesiredY - 1);
    BoxUpdate();
}

// The voice's text, traced when it changes ("menu: say ..."), so a fixture can read what the
// help says on each row. Each opening of the page traces its first text again.
static char s_traced[sizeof g_menuVoice.text];
static void TraceVoice() {
    char *last = s_traced;
    if (strcmp(last, g_menuVoice.text) == 0)
        return;
    snprintf(last, sizeof s_traced, "%s", g_menuVoice.text);
    Menu_Trace("say %s", last);
}

// The window over a list longer than the screen, traced when a page opens with one and when the
// frame's scroll bar changes ("menu: view first=F visible=V total=T", first counted from 0;
// "menu: view all" when the bar goes on the same page), so a fixture can follow the window as
// the cursor and the wheel move it. A list that fits says nothing.
static ScrollBarInfo s_view;
static int s_viewPage = -1;
static void TraceView() {
    const ScrollBarInfo &b = Menu_ScrollBar();
    if (Menu_TopPage() != s_viewPage) { // a page opened: its window is news, however like the last
        s_viewPage = Menu_TopPage();
        s_view.shown = false;
    }
    if (b.shown == s_view.shown &&
        (!b.shown || (b.first == s_view.first && b.visible == s_view.visible && b.total == s_view.total)))
        return;
    s_view = b;
    if (b.shown)
        Menu_Trace("view first=%d visible=%d total=%d", b.first, b.visible, b.total);
    else
        Menu_Trace("view all");
}

// Today's Sound page's sounds while the Sound page is up: the paused game samples play, and the
// volume row under the cursor plays at its level ("menu: preview <setting>" when one starts).
struct SoundPage {
    bool up;
    S32 wasPaused;
};
static void SoundFrame(SoundPage &sp) {
    const bool up = !Menu_Closed() && Menu_TopPage() == P_SOUND;
    if (up != sp.up) {
        if (up)
            sp.wasPaused = Options_GameSoundPageOpen();
        else
            Options_GameSoundPageClose(sp.wasPaused);
        sp.up = up;
    }
    const Row *r = up ? Menu_CursorRow() : NULL;
    if (r && r->type == R_SETTING && Options_GameSoundPreview(r->arg))
        Menu_Trace("preview %s", MenuSettings_Def(r->arg).id);
}

// Keys and buttons has no page of its own yet (the plan's M6): opening it runs today's Controller
// page, drawn and run as today's Options menu runs it, and leaving that comes back to the row.
// While it runs, a script's `waitfor` sees today's page, not the new menu under it.
static int s_gamePage = 0;
static void KeysFrame() {
    if (Menu_Closed() || Menu_TopPage() != P_KEYS)
        return;
    Menu_Trace("controller page");
    s_gamePage = 1;
    Canvas_BeginFrame(); // today's page is drawn next: nothing of this one over it
    Options_GameControllerPage();
    s_gamePage = 0;
    Menu_Back();
    Options_HostReset(); // what closed it is held, not pressed again
}

// The console opened from the Console row is lba2cc's own (Host_OpenConsole): it takes the input
// while it is up, and the menu traces when it goes ("menu: close console"). What closed it is held,
// not pressed again on the menu. One F12 opened is not traced.
static void ConsoleFrame(bool &up) {
    if (Options_ConsoleFromRow()) {
        up = true;
        return;
    }
    if (!up)
        return;
    up = false;
    Options_ConsoleClosed();
    Menu_Trace("close console");
    Options_HostReset();
}

// The game menu's part of a frame. True when the menu closes for something that is no row's:
// the reel, or menu_system turned back to Original.
static const U32 REEL_AFTER_MS = 60000; // as DoGameMenu, but counted from the last key or motion
static bool s_optionsUp;                // Options, or a page of theirs, is over the game menu
static S32 s_instead;                   // what closed it, for Options_RunGameMenu; 0 for a row

// The Menu system row turned back to Original goes to today's Options at once, as today's row comes
// here at once: one press either way, on the same row, so neither menu can strand a player.
static bool BackToOriginal() {
    if (Menu_Closed() || Menu_TopPage() != P_LANG || Options_GameNewMenu())
        return false;
    s_instead = GAME_CHOICE_OPTIONS;
    Menu_Trace("close menu, back to the original");
    return true;
}
static void OpenOnMenuSystem() {
    Menu_Push(P_LANG);
    const Page &p = g_menuPages[P_LANG];
    for (int i = 0; i < p.count; i++)
        if (p.rows[i].type == R_SETTING && p.rows[i].arg == S_MENU_SYSTEM)
            Menu_TopRowTo(i);
}

static void LeaveOptions() {
    if (s_optionsUp)
        Options_GameOptionsLeft();
    s_optionsUp = false;
}

static bool GameMenuFrame() {
    if (Menu_Closed())
        return false;
    const int page = Menu_TopPage();
    if (page == P_LOAD || page == P_SAVE)
        return false;
    if (page != P_MAIN) {
        s_optionsUp = true;
        return false;
    }
    LeaveOptions();
    if (!Options_GameNewMenu()) {
        s_instead = GAME_CHOICE_NONE;
        Menu_Trace("close menu, back to the original");
        return true;
    }
    if (Console_IsOpen()) {
        Options_HostNotIdle();
        return false;
    }
    if (Menu_Asking())
        return false;
    if (Options_HostIdleMs() > REEL_AFTER_MS || Options_HostReelKey()) {
        s_instead = GAME_CHOICE_REEL;
        Menu_Trace("reel");
        return true;
    }
    if (const char *said = Options_GameCheatTyped()) {
        snprintf(g_menuToast, sizeof g_menuToast, "%s", said);
        g_menuToastUntil = Host_TimeMs() + 2000;
        Menu_Trace("cheat %s", said);
    }
    return false;
}

static int s_running = 0; // RunOn's loop has the frame

int Options_ScriptState(char *page, size_t pageCap, char *cursor, size_t cursorCap) {
    if (!s_running || !g_menuDepth || s_gamePage)
        return 0;
    if (page && pageCap) {
        snprintf(page, pageCap, "%s", MenuText_En(g_menuPages[Menu_TopPage()].name));
    }
    if (cursor && cursorCap) {
        const Row *r = Menu_CursorRow();
        snprintf(cursor, cursorCap, "%s", r ? (r->type == R_PRESET_ROW ? "preset row" : Menu_RowLabel(*r, 0)) : "-");
    }
    return 1;
}

// The legend as it is drawn, in English: its keys or buttons, and what they do on this row.
static char s_legend[128];
static void TraceLegend() {
    if (!strcmp(s_legend, Menu_Legend()))
        return;
    snprintf(s_legend, sizeof s_legend, "%s", Menu_Legend());
    Menu_Trace("legend %s", s_legend[0] ? s_legend : "-");
}

// Until the player leaves the page (Esc at the bottom of the stack plays: Game_Play), or an
// armed `ui` capture has taken its frame.
static void RunOn(int page, bool onMenuSystem = false) {
    Menu_OpenAlone(page);
    if (onMenuSystem)
        OpenOnMenuSystem();
    s_traced[0] = 0;
    s_legend[0] = 0;
    s_viewPage = -1;
    GamePieces_InitPlasma();
    Options_HostReset();
    SoundPage sound = {false, 0};
    bool console = false;
    s_running = 1;
    for (;;) {
        Options_HostFrame();
        ConsoleFrame(console);
        if (!Console_IsOpen()) // a console up takes the input: the pointer moves nothing beneath it
            Menu_Update();
        ConsoleFrame(console);
        KeysFrame();
        TraceVoice();
        SoundFrame(sound);
        if (BackToOriginal() || (page == P_MAIN && GameMenuFrame()))
            break;
        if (Menu_Closed())
            break;
        Menu_Draw();
        TraceView();
        TraceLegend();
        Present();
        if (page == P_MAIN)
            Options_GameFadeIn();
        if (Options_TakeCapture())
            break;
    }
    s_running = 0;
    if (sound.up)
        Options_GameSoundPageClose(sound.wasPaused);
}

S32 Options_Run(S32 switched) {
    s_instead = 0;
    RunOn(P_HUB, switched != FALSE);
    Canvas_MenuClosed(false);
    return s_instead != 0;
}

S32 Options_RunGameMenu(S32 inGame) {
    Options_GameMenuBegin(inGame != FALSE);
    s_optionsUp = false;
    s_instead = 0;
    if (!inGame)
        Logo_Restart(); // the title builds in each time it opens
    RunOn(P_MAIN);
    LeaveOptions(); // closed from under them: a capture
    const S32 chosen = Options_GameMenuEnd(), choice = s_instead ? s_instead : chosen;
    // A new game, a load and Quit fade this menu's last frame out, as Resume Game does from the
    // title. Over a game, play is back at once.
    const bool backToPlay = inGame && (choice == GAME_CHOICE_RESUME || choice == GAME_CHOICE_BACK);
    Logo_MenuClosed(!s_instead && !backToPlay);
    Canvas_MenuClosed(!s_instead && !backToPlay);
    return choice;
}

void Options_NothingLeft(void) { Canvas_MenuClosed(false); }

S32 Options_RunLoadGame(void) {
    Options_GameReadSaves();
    if (!Game_HaveSaves())
        return FALSE;
    s_instead = 0;
    RunOn(P_LOAD);
    const bool taken = Options_GameMenuEnd() == GAME_CHOICE_LOAD_TAKEN;
    Canvas_MenuClosed(taken); // the load fades the page out
    return taken;
}

S32 Options_RunSaveGame(void) {
    s_instead = 0;
    RunOn(P_SAVE);
    Canvas_MenuClosed(false);
    Options_GameMenuEnd();
    return Options_GameSavedFromPlay();
}

void Options_RunMore(void) {
    RunOn(P_MORE);
    Canvas_MenuClosed(false);
    CopyScreen(Screen, Log);
    BoxStaticAdd(0, 0, (S32)ModeDesiredX - 1, (S32)ModeDesiredY - 1);
    WaitNoInput();
}
