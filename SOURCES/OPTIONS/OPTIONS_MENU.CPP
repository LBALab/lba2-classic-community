// The menu's loop: the stack of pages, the question, the kinds of row and what each does,
// the pointer. It holds no pixel: OPTIONS_DRAW.CPP draws what this says is up.
#include "OPTIONS.H"

#include "OPTIONS_INTERNAL.H"

#include "OPTIONS_BINDINGS.H"
#include "OPTIONS_TRACE.H"
#include "OPTIONS_LANG.H"
#include "OPTIONS_WHATSNEW.H"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// The kinds of row (OPTIONS_PARTS.H RowKind). The menu's own are set as it starts (SetOwnKinds);
// Keys and buttons and More options set theirs as they make their pages.
static const RowKind *g_kinds[R_COUNT];
static const RowKind kPlainKind = {};
// Each guard below keeps its assert and, in a release build where the assert is gone, says the
// problem in the trace and carries on safely: a row of no kind is a plain row. The guards read
// every frame say their problem once, not once a frame.
const RowKind &Menu_KindOf(const Row &r) {
    assert(r.type >= 0 && r.type < R_COUNT && "a row's kind is one of RowType");
    if (r.type < 0 || r.type >= R_COUNT) {
        static bool said;
        if (!said)
            Menu_Trace("problem a row of kind %d, past RowType's %d", (int)r.type, (int)R_COUNT);
        said = true;
        return kPlainKind;
    }
    return g_kinds[r.type] ? *g_kinds[r.type] : kPlainKind;
}
void Menu_SetRowKind(RowType type, const RowKind *kind) {
    assert(type >= 0 && type < R_COUNT && "a row's kind is one of RowType");
    if (type < 0 || type >= R_COUNT) {
        Menu_Trace("problem a kind set for row kind %d, past RowType's %d", (int)type, (int)R_COUNT);
        return;
    }
    g_kinds[type] = kind;
}
static void SetOwnKinds();

const char *Menu_RowLabel(const Row &r, int lang) {
    const RowKind &k = Menu_KindOf(r);
    return k.label ? k.label(r, lang) : MenuText_In(r.label, lang);
}
bool Menu_RowActive(const Row &r) { return !r.active || r.active(); }

const char *Menu_PresetRowLabel(char *buf, size_t n, int lang) {
    return Menu_FormatPresetRow(buf, n, Presets_Chosen(), Presets_Changed(), lang);
}

// ───────────────────────────── Navigation state ─────────────────────────────

// Where the player is: one stack of pages, each with the row its cursor is on, the same in
// every layout (the menu plan's page model). A row is its index in the page's table, never a
// position on the screen, so a layout change or a row that comes or goes leaves it in place.
Place g_menuStack[8];
int g_menuDepth;
int g_menuScroll; // the first shown row drawn: the view's, counted as its layout shows rows
// The question that is up, if any (OPTIONS_PARTS.H Question), and its cursor. Every question the
// menu asks goes through here, whichever page asks it.
const Question *g_menuAsking;
int g_menuAnswer;          // 0 No, the safe answer, where it starts; 1 Yes
static int g_questionSave; // the save the save-over and delete questions are about

void Menu_Ask(const Question *q) {
    g_menuAsking = q;
    g_menuAnswer = 0; // the safe answer first
    Menu_Trace("ask %s", q->name);
}
const Question *Menu_Asking() { return g_menuAsking; }
int Menu_Answer() { return g_menuAnswer; }

// A question's title is in place of the page's, so the screen says it is a question (EPmager,
// 2026-11-11). The game menu asks only where something would be lost: the game in progress,
// or a save. Quit loses nothing (current.lba keeps the game), so it does not ask. 1997 asked
// none of these; lba2cc asks before a delete (SavedConfirmMenu).
static void YesOriginal();
static void YesReset();
static void YesNewGame();
static void YesSaveOver();
static void YesDelete();
static const Question kAskOriginal = {"original", LABEL(MENU_LABEL_CONFIRM_ORIGINAL_PRESET), HELP(MENU_HELP_ASK_ORIGINAL), {LABEL(MENU_LABEL_NO_KEEP_IMPROVED), LABEL(MENU_LABEL_YES_PLAY_ORIGINAL)}, YesOriginal, NULL, NULL};
static const Question kAskReset = {"reset", LABEL(MENU_LABEL_CONFIRM_SETTINGS_RESET), HELP(MENU_HELP_ASK_RESET_SETTINGS), {LABEL(MENU_LABEL_NO_KEEP_MY_SETTINGS), LABEL(MENU_LABEL_YES_RESET_SETTINGS)}, YesReset, NULL, NULL};
static const Question kAskNewGame = {"new game", LABEL(MENU_LABEL_CONFIRM_NEW_GAME), HELP(MENU_HELP_ASK_NEW_GAME), {LABEL(MENU_LABEL_NO_KEEP_MY_GAME), LABEL(MENU_LABEL_YES_START_AGAIN)}, YesNewGame, NULL, NULL};
static const Question kAskSaveOver = {"save over", LABEL(MENU_LABEL_CONFIRM_SAVE), HELP(MENU_HELP_ASK_SAVE_OVER), {LABEL(MENU_LABEL_NO_KEEP_IT), LABEL(MENU_LABEL_YES_SAVE_OVER)}, YesSaveOver, NULL, NULL};
static const Question kAskDelete = {"delete", LABEL(MENU_LABEL_CONFIRM_DELETE), HELP(MENU_HELP_ASK_DELETE), {LABEL(MENU_LABEL_NO_KEEP_IT), LABEL(MENU_LABEL_YES_DELETE)}, YesDelete, NULL, NULL};
bool Menu_AskingAboutSave(int *save) {
    *save = g_questionSave;
    return g_menuAsking == &kAskDelete || g_menuAsking == &kAskSaveOver;
}
bool g_menuQuit; // Esc on the Quit screen: the prototype ends (a fullscreen window has no close box)
// What the voice says on the game menu until the cursor moves: "Game saved." (1997 showed a
// brief overlay after a save, ShowGameSaveResult).
static MenuText g_menuNote = NO_TEXT;
// The console (#679), opened from its row: by the device used last, the full console
// (keyboard, touch) or read-only (pad: the messages, and any button closes it).
int g_menuConsole;
MenuVoice g_menuVoice;
char g_menuToast[128];
U32 g_menuToastUntil;

bool Menu_Wide() {
    return Host_RuleChoseWide();
}

WideFrame Menu_WideFrame() {
    S32 W = (S32)Host_LogicalW(), H = (S32)Host_LogicalH();
    WideFrame f = {(W - 960) / 2, (H - 540) / 2, 960, 540};
    return f;
}

void Menu_ToastF(const char *fmt, const char *a, int v) {
    snprintf(g_menuToast, sizeof g_menuToast, fmt, a, v);
    g_menuToastUntil = Host_TimeMs() + 2000;
}

void Menu_Toast(const char *text) { Menu_ToastF("%s", text, 0); }

void Menu_NoteScreen() {
    char note[64];
    snprintf(note, sizeof note, "%ux%u (logical %ux%u)%s", (unsigned)Host_PhysW(), (unsigned)Host_PhysH(),
             (unsigned)Host_LogicalW(), (unsigned)Host_LogicalH(), Host_Fullscreen() ? ", fullscreen" : "");
    Menu_ToastF("%s", note, 0);
    Menu_Trace("screen %s", note);
}

// A row as the layout shows it. No page shows a Return row (decided 2026-11-12, EPmager:
// clutter): Esc goes back, and a mouse or a finger has the corner Back (DrawBack). The
// "original" fixture keeps it, as today's lba2cc page has it. A row with a "shown when"
// check is there only while it holds.
static bool RowShown(const Page &p, int i) {
    const Row &r = p.rows[i];
    if (r.type == R_RETURN && !p.keepsReturn)
        return false;
    const RowKind &k = Menu_KindOf(r);
    if (k.shown && !k.shown(r))
        return false;
    return !r.shown || r.shown();
}

// The rows a page shows, in order: their indices in its table. A page can be as long as it likes
// (Load game has a row for every save), so each page's list grows to its longest.
const int *Menu_ShownRows(int page, int *count) {
    static int *lists[P_COUNT];
    static int rooms[P_COUNT];
    const Page &p = g_menuPages[page];
    if (rooms[page] < p.count) {
        int *grown = (int *)realloc(lists[page], (size_t)p.count * sizeof(int));
        if (grown) {
            lists[page] = grown;
            rooms[page] = p.count;
        } else {
            Menu_Trace("problem page %s has no room for its %d rows", MenuText_En(p.name), p.count);
        }
    }
    int n = 0;
    for (int i = 0; i < p.count && n < rooms[page]; i++)
        if (RowShown(p, i))
            lists[page][n++] = i;
    *count = n;
    return lists[page];
}

// Where a row is among the rows its page shows: 0 the first; -1 when it is not shown.
int Menu_Position(int page, int row) {
    int n;
    const int *shown = Menu_ShownRows(page, &n);
    for (int i = 0; i < n; i++)
        if (shown[i] == row)
            return i;
    return -1;
}

// A row the cursor can be on: the row itself when shown, else the next one shown, else the
// one before (an undo row that went, after the undo).
// A group's head is shown but never under the cursor.
static bool Selectable(const Page &p, int i) {
    return i >= 0 && i < p.count && RowShown(p, i) && p.rows[i].type != R_HEADING;
}
static int ResolveRow(int page, int row) {
    const Page &p = g_menuPages[page];
    if (row >= 0 && row < p.count && Selectable(p, row))
        return row;
    for (int i = row + 1; i < p.count; i++)
        if (Selectable(p, i))
            return i;
    for (int i = (row < p.count ? row : p.count) - 1; i >= 0; i--)
        if (Selectable(p, i))
            return i;
    return 0;
}

// The top of the stack, its row checked as it is read: nothing has to remember to move the
// cursor off a row that went.
Place &Menu_Top() {
    Place &t = g_menuStack[g_menuDepth - 1];
    t.row = ResolveRow(t.page, t.row);
    assert(Selectable(g_menuPages[t.page], t.row) && "the cursor is on a row its page shows, never a head");
    static int said = -1; // the page it was said for, until the cursor has a row again
    if (Selectable(g_menuPages[t.page], t.row))
        said = -1;
    else if (said != t.page) {
        Menu_Trace("problem page %s has no row the cursor can be on", MenuText_En(g_menuPages[t.page].name));
        said = t.page;
    }
    return t;
}

// NULL with a question up, or on a page with no row the cursor can be on (Menu_Top says so).
const Row *Menu_CursorRow() {
    if (g_menuAsking)
        return NULL;
    const Place &t = Menu_Top();
    if (!Selectable(g_menuPages[t.page], t.row))
        return NULL;
    return &g_menuPages[t.page].rows[t.row];
}

int Menu_TopPage() { return g_menuDepth ? g_menuStack[g_menuDepth - 1].page : -1; }
int Menu_TopRow() { return Menu_Top().row; }
int Menu_TopShownCount() {
    int n;
    Menu_ShownRows(Menu_TopPage(), &n);
    return n;
}
int &Menu_Scroll() { return g_menuScroll; }

static bool EscGoesBack();

// The legend: only the keys the selected row takes.
void Menu_LegendFor(const Row *r, const char **keys, MenuText *words, int *n) {
    *n = 0;
    if (g_menuConsole) {
        keys[*n] = g_menuConsole == CON_READONLY ? "Any" : "Esc";
        words[(*n)++] = LABEL(MENU_LABEL_CLOSE);
        return;
    }
    if (g_menuAsking) {
        Menu_QuestionLegend(keys, words, n);
        return;
    }
    // A message about a save (saved, failed, damaged, a name taken) takes the strip whole until the
    // cursor moves or the name does: beside the legend it has no room at 640x480.
    if (g_menuNote.from != TEXT_NONE)
        return;
    if (r) {
        if (Menu_KindOf(*r).legend) {
            Menu_KindOf(*r).legend(*r, keys, words, n);
        } else {
            keys[*n] = "Enter";
            words[(*n)++] = LABEL(MENU_LABEL_CHOOSE);
        }
    }
    if (Menu_TopHooks() && Menu_TopHooks()->legend)
        Menu_TopHooks()->legend(keys, words, n);
    if (!EscGoesBack())
        return; // the first game menu: Esc has nothing to go back to
    keys[*n] = "Esc";
    // In play the game menu's Esc goes back to the game: the legend says so, as its first row
    // does (no corner Back there either).
    words[(*n)++] = Menu_Naming()                                  ? LABEL(MENU_LABEL_CANCEL)
                    : g_menuDepth == 1 && Menu_TopPage() == P_MAIN ? LABEL(MENU_LABEL_LEGEND_RESUME)
                                                                   : LABEL(MENU_LABEL_LEGEND_BACK);
}

static char g_helpBuf[256]; // a kind's built help (the undo rows'), already in the Text language

static MenuText HelpFor(const Row *r) {
    if (!r)
        return NO_TEXT;
    // One message at a time: a dimmed row says why it is dimmed, not what it does.
    if (!Menu_RowActive(*r))
        return r->needs;
    const RowKind &k = Menu_KindOf(*r);
    const MenuText help = k.help ? k.help(*r) : NO_TEXT;
    return help.from != TEXT_NONE ? help : r->help;
}

// The second window of long help: the kind's, for the row under the cursor while it is active.
static MenuText MoreFor(const Row *r) {
    if (!r || !Menu_RowActive(*r) || !Menu_KindOf(*r).more)
        return NO_TEXT;
    return Menu_KindOf(*r).more(*r);
}

// Keys and buttons still names its help by its English (MenuText TEXT_EN_*): its short lines
// (decided 2026-11-03) for the longer drafts it holds, and long help's second windows
// (g_menuSwLonghelp), keyed by the short line. The pages that name ids carry both in their rows.
static const char *const kShortHelp[][2] = {
    {"Talking, fighting, and the screens you open in play.", "Talking, fighting and the game's screens."},
    {"The game menu, pause, help, saving and loading.", "Game menu, pause, help, save and load."},
    {"Does what the behavior does: jump, hit or hide.", "Jumps, hits or hides, by behavior."},
};
static const char *const kMoreHelp[][2] = {
    {"Hold it to choose a behavior.", "Hold it, press left or right to choose, then let go."},
    {"Jumps, hits or hides, by behavior.", "Athletic jumps, Aggressive hits, Discreet hides."},
    {"Steps Twinsen back.", "He keeps facing the way he faced."},
};

static const char *MoreHelp(const char *shortLine) {
    for (size_t i = 0; i < sizeof kMoreHelp / sizeof kMoreHelp[0]; i++)
        if (!strcmp(shortLine, kMoreHelp[i][0]))
            return kMoreHelp[i][1];
    return NULL;
}

const char *Menu_Tr(const char *english) { return Lang_Tr(english, MenuSettings_Value(S_TEXT_LANG)); }

// The voice texts said that lang/help.tsv lacks, each once, in sorted order (a fixed list:
// C++98 and no STL, as lba2cc's engine; past its room a text is not noted).
enum { VOICE_MISSED_MAX = 64,
       VOICE_MISSED_LEN = 512 };
static char s_voiceMissed[VOICE_MISSED_MAX][VOICE_MISSED_LEN];
static int s_voiceMissedCount;
static void NoteVoiceMissed(const char *text) {
    int at = 0;
    while (at < s_voiceMissedCount && strcmp(s_voiceMissed[at], text) < 0)
        at++;
    if ((at < s_voiceMissedCount && !strcmp(s_voiceMissed[at], text)) || s_voiceMissedCount == VOICE_MISSED_MAX)
        return;
    memmove(s_voiceMissed[at + 1], s_voiceMissed[at], (size_t)(s_voiceMissedCount - at) * VOICE_MISSED_LEN);
    snprintf(s_voiceMissed[at], VOICE_MISSED_LEN, "%s", text);
    s_voiceMissedCount++;
}
int Menu_VoiceMissedCount() { return s_voiceMissedCount; }
const char *Menu_VoiceMissedAt(int i) { return s_voiceMissed[i]; }

static void Say(const char *text, bool translate) {
    if (translate) {
        for (size_t i = 0; i < sizeof kShortHelp / sizeof kShortHelp[0]; i++)
            if (!strcmp(text, kShortHelp[i][0])) // the short line comes first under long help too
                text = kShortHelp[i][1];
        const char *more = g_menuSwLonghelp ? MoreHelp(text) : NULL;
        if (MenuSettings_Value(S_TEXT_LANG) > 0 && text[0] && !Lang_Find(text, MenuSettings_Value(S_TEXT_LANG)))
            NoteVoiceMissed(text);
        if (more && MenuSettings_Value(S_TEXT_LANG) > 0 && !Lang_Find(more, MenuSettings_Value(S_TEXT_LANG)))
            NoteVoiceMissed(more);
        text = Lang_Tr(text, MenuSettings_Value(S_TEXT_LANG)); // the voice speaks the Text language
        if (more) {                                            // the short line, then the second window (@P ends a window, as in TEXT.HQR)
            static char both[512];
            snprintf(both, sizeof both, "%s @P %s", text, Lang_Tr(more, MenuSettings_Value(S_TEXT_LANG)));
            text = both;
        }
    }
    // The game font has no =, ~ or + (each draws as a stray mark); the console help has all three.
    static char said[512];
    size_t o = 0;
    for (const char *p = text; *p && o + 8 < sizeof said; p++) {
        if (!strncmp(p, " + ", 3)) {
            memcpy(said + o, " and ", 5), o += 5, p += 2;
        } else if (!strncmp(p, " ~= ", 4)) {
            memcpy(said + o, " about ", 7), o += 7, p += 3;
        } else if (!strncmp(p, " = ", 3)) {
            memcpy(said + o, ": ", 2), o += 2, p += 2;
        } else if (*p == '=') {
            memcpy(said + o, ": ", 2), o += 2;
        } else {
            said[o++] = *p;
        }
    }
    said[o] = 0;
    text = said;
    if (strcmp(g_menuVoice.text, text) != 0)
        MenuVoice_Say(g_menuVoice, text, !g_menuSwWhole);
}

void Menu_Say(const char *text) { Say(text, true); }
void Menu_SayAsIs(const char *text) { Say(text, false); }

void Menu_SayText(MenuText text, MenuText more) {
    if (text.from == TEXT_EN_HELP || text.from == TEXT_EN_LABEL) {
        Say(text.s ? text.s : "", true); // looked up by its English, as before
        return;
    }
    const int lang = MenuSettings_Value(S_TEXT_LANG); // the voice speaks the Text language
    const char *said = MenuText_In(text, lang);
    if (g_menuSwLonghelp && !MenuText_Empty(more)) { // the short line, then the second window (@P ends a window, as in TEXT.HQR)
        static char both[512];
        snprintf(both, sizeof both, "%s @P %s", said, MenuText_In(more, lang));
        said = both;
    }
    Say(said, false);
}

// The hooks of the page on top of the stack; NULL for a list of rows.
const PageHooks *Menu_TopHooks() { return g_menuDepth ? g_menuPages[Menu_TopPage()].hooks : NULL; }

static bool TopBusy() {
    const PageHooks *h = Menu_TopHooks();
    return h && h->busy && h->busy();
}

void Menu_UpdateVoice() {
    if (g_menuAsking) { // a question asks, whatever page it is on and wherever the pointer is
        if (g_menuAsking->say) {
            static char built[256];
            g_menuAsking->say(built, sizeof built);
            Menu_SayAsIs(built); // built from formats already in the Text language
        } else {
            Menu_SayText(g_menuAsking->voice);
        }
        return;
    }
    if (Menu_TopHooks() && Menu_TopHooks()->say) {
        Menu_TopHooks()->say();
        return;
    }
    if (!Menu_CursorLit()) { // on Back: no row to speak of
        Menu_SayAsIs("");
        return;
    }
    const Row *r = Menu_CursorRow();
    Menu_SayText(HelpFor(r), MoreFor(r));
}

// The row a page opens on: its first shown, past What's new's row, which is there for the eye
// and does not take the cursor from where the page has always opened.
int Menu_OpeningRow(int page) {
    const Page &p = g_menuPages[page];
    for (int i = 0; i < p.count; i++)
        if (Selectable(p, i) && !(p.rows[i].type == R_CATEGORY && p.rows[i].arg == P_WHATSNEW))
            return i;
    return ResolveRow(page, 0);
}

void Menu_Push(int page) {
    assert(g_menuDepth < (int)(sizeof g_menuStack / sizeof g_menuStack[0]) && "the stack holds the deepest way in");
    if (g_menuDepth >= (int)(sizeof g_menuStack / sizeof g_menuStack[0])) { // the page stays where it is
        Menu_Trace("problem page %s not opened, %d pages deep", MenuText_En(g_menuPages[page].name), g_menuDepth);
        return;
    }
    g_menuStack[g_menuDepth].page = page;
    g_menuStack[g_menuDepth].row = Menu_OpeningRow(page); // the first row shown: 1997's sub-menus open on their Return row
    g_menuDepth++;
    g_menuScroll = 0;
    if (g_menuPages[page].hooks && g_menuPages[page].hooks->opened)
        g_menuPages[page].hooks->opened();
    Menu_Trace("open page=%s", MenuText_En(g_menuPages[page].name));
}

// The layout the view was last made in. The place is the same in every layout; only the
// scroll, which counts rows as a layout shows them, starts again when the layout changes.
static int g_layoutWide = -1;

void Menu_SyncView() {
    const int wide = Menu_Wide() ? 1 : 0;
    if (g_layoutWide == wide)
        return;
    const int was = g_layoutWide;
    g_layoutWide = wide;
    if (was < 0)
        return;
    g_menuScroll = 0;
    const Place &t = Menu_Top();
    Menu_Trace("layout %s page=%s cursor=%d", wide ? "wide" : "column", MenuText_En(g_menuPages[t.page].name),
               Menu_Position(t.page, t.row));
}

bool Menu_Closed() { return Game_Playing() || Game_QuitShown(); }

// The menu closes on the game.
static void Play() {
    Game_Play();
    g_menuAsking = NULL;
    g_menuNote = NO_TEXT;
    Menu_Trace(Menu_TopPage() == P_HUB && g_menuDepth == 1 ? "close options" : "close menu");
}

static void NewGame() {
    Game_New();
    Play();
}

// A named save (i >= 0) or the autosave (i < 0). One that cannot be loaded is refused, and the
// strip says so until the cursor moves.
static void LoadSave(int i) {
    if (Game_Load(i))
        Play();
    else
        g_menuNote = HELP(MENU_HELP_SAVE_DAMAGED);
}

// Resume game at a start: the current save.
static void ResumeCurrent() {
    Game_ResumeCurrent();
    Play();
}

static void Pop();

// Load game opens as 1997's ChoosePlayerName does: on the save the game in play came from or was
// last saved as, otherwise on the last row, AUTOSAVE. Save game opens on its last, New save, unless
// it saves over without asking: then as 1997 too.
static bool Asks() { return MenuSettings_Value(S_ASK_OVERWRITE) != 0; }
static U32 g_listOpenedAt;
static void OpenList(int page) {
    Menu_Push(page);
    g_listOpenedAt = Host_TimeMs();
    if (!Menu_TopShownCount()) { // the saves went from the folder meanwhile
        Pop();
        return;
    }
    Place &t = g_menuStack[g_menuDepth - 1];
    const int at = page == P_SAVE && Asks() ? -1 : Game_PlayingSave();
    if (at >= 0) {
        t.row = at;
        return;
    }
    const Page &p = g_menuPages[page];
    for (int i = p.count - 1; i >= 0; i--)
        if (RowShown(p, i)) {
            t.row = i;
            return;
        }
}

// The game menu over the game, as the Menus key opens it in play: on Resume game.
void Menu_OpenGameMenu() {
    Game_Stop();
    g_menuDepth = 1;
    g_menuStack[0].page = P_MAIN;
    g_menuStack[0].row = ResolveRow(P_MAIN, 0);
    g_menuScroll = 0;
    Menu_Trace("open page=%s", MenuText_En(g_menuPages[P_MAIN].name));
}

// The Options, Save and Load keys in play: their page alone, over the game as it is, and Esc
// goes back to the game (Pop on the only page plays).
static void OpenFromPlay(int page) {
    Game_PageKey();
    g_menuAsking = NULL;
    g_menuNote = NO_TEXT;
    g_menuDepth = 0;
    if (page == P_HUB) {
        Menu_Push(P_HUB);
    } else {
        OpenList(page);
    }
}

// Saved from the Save key's page: back in the game, which says so for a moment, as lba2cc
// shows "Game saved." over the scene (ShowGameSaveResult).
static void NoteSavedFromPlay() {
    if (!Game_Playing())
        return;
    Game_NoteSaved();
    Menu_Trace("game saved, back in play");
}

// Esc goes somewhere: everywhere but the game menu before a game (1997's first menu).
static bool EscGoesBack() { return !(g_menuDepth == 1 && Menu_TopPage() == P_MAIN && !Game_InProgress()); }

static void Pop() {
    g_menuNote = NO_TEXT; // what it said was about this page
    if (Menu_TopHooks() && Menu_TopHooks()->left)
        Menu_TopHooks()->left();
    if (g_menuDepth > 1) {
        Menu_Trace("close page=%s", MenuText_En(g_menuPages[Menu_TopPage()].name));
        g_menuDepth--;
        g_menuScroll = 0;
    } else if (Menu_TopPage() == P_MAIN && !Game_InProgress()) {
        // Nothing to go back to: 1997 puts the cursor on Quit (firstloop 2), so a second Esc
        // and Enter leave.
        Menu_PutCursorOn(R_GAME, M_QUIT);
        Menu_Trace("esc: cursor on Quit");
    } else {
        Play(); // the game menu, or Options as the Options key opens them in play
    }
}

void Menu_Init() {
    MenuSettings_Fresh();
    SetOwnKinds();
    MenuBindings_Pages(g_menuPages);
    MoreOptions_Pages(g_menuPages);
    WhatsNew_Pages(g_menuPages);
    g_menuPages[P_MAIN] = kMenuGamePages[0];
    g_menuPages[P_LOAD] = kMenuGamePages[1];
    g_menuPages[P_SAVE] = kMenuGamePages[2];
    Game_Start();
    g_menuNote = NO_TEXT;
    // Nothing of a menu run before is left up: a question, the console, a toast. (lba2cc opens
    // the menu more than once a run.)
    g_menuAsking = NULL;
    g_menuConsole = CON_CLOSED;
    g_menuToast[0] = 0;
    g_menuToastUntil = 0;
    // Every start opens on the game menu, a fresh install's too, on Improved: nothing is asked and
    // nothing plays before the player could open Options (decided 2026-11-16).
    g_menuDepth = 1;
    g_menuStack[0].page = P_MAIN;
    g_menuStack[0].row = ResolveRow(P_MAIN, 0); // Resume game when there is a save, as 1997
    g_menuVoice.text[0] = 0;
    g_layoutWide = Menu_Wide() ? 1 : 0;
    Menu_Trace("init layout=%s logical=%ux%u", Menu_Wide() ? "wide" : "column", (unsigned)Host_LogicalW(),
               (unsigned)Host_LogicalH());
}

void Menu_OpenAlone(int page) {
    Menu_Init();
    g_menuDepth = 0;
    if (page == P_LOAD || page == P_SAVE)
        OpenList(page);
    else
        Menu_Push(page);
}

// What Yes does on each of the menu's questions.
static void YesOriginal() { Presets_Apply(1); }
static void YesReset() { MenuSettings_ResetAll(); }
static void YesNewGame() { NewGame(); }
// Saved: back on the game menu's Save game row, as 1997 after a save, or in play. One that failed
// leaves the page up, and the strip says so.
static void Save(int over, const char *name) {
    if (!Game_Save(over, name)) {
        g_menuNote = HELP(MENU_HELP_SAVE_FAILED);
        return;
    }
    Pop();
    g_menuNote = HELP(MENU_HELP_GAME_SAVED);
    NoteSavedFromPlay();
}
static void YesSaveOver() { Save(g_questionSave, NULL); }
static void YesDelete() {
    Game_DeleteSave(g_questionSave);
    if (Menu_TopPage() == P_LOAD && !Game_HaveSaves())
        Pop(); // nothing left to load: Load game goes from the game menu too
}

// ───────────────────────────── The kinds of row ─────────────────────────────
// What each kind of row does under the cursor (OPTIONS_PARTS.H RowKind). The loop, the legend,
// the help and the labels ask the kind; none of them names one.

static void EnterReturn(const Row &) { Pop(); }

// A row that opens a page: a category, the preset row, a group of keys.
static void EnterPage(const Row &r) { Menu_Push(r.arg); }
static void PageRowKeys(const Row &r) {
    if (Menu_Wide() && Host_Pressed(KEY_RIGHT))
        Menu_Push(r.arg); // wide, Right opens what Enter opens
}
static void LegendOpen(const Row &, const char **keys, MenuText *words, int *n) {
    keys[*n] = "Enter";
    words[(*n)++] = LABEL(MENU_LABEL_OPEN);
}

static const char *SettingLabel(const Row &r, int lang) { return MenuText_In(MenuSettings_Def(r.arg).label, lang); }
static MenuText SettingHelp(const Row &r) { return MenuSettings_Def(r.arg).help; }
static MenuText SettingMore(const Row &r) { return MenuSettings_Def(r.arg).more; }
static bool SettingSteps(const Row &r) {
    return MenuSettings_Def(r.arg).kind == K_CHOICE || MenuSettings_Def(r.arg).kind == K_TOGGLE;
}
static void EnterSetting(const Row &r) {
    if (SettingSteps(r))
        MenuSettings_Step(r.arg, +1);
}
static void SettingKeys(const Row &r) {
    if (Host_Pressed(KEY_LEFT))
        MenuSettings_Step(r.arg, -1);
    if (Host_Pressed(KEY_RIGHT))
        MenuSettings_Step(r.arg, +1);
}
static bool SettingValue(const Row &r, bool *enterSteps) {
    *enterSteps = SettingSteps(r);
    return true;
}
static void SettingLegend(const Row &r, const char **keys, MenuText *words, int *n) {
    if (!Menu_RowActive(r))
        return; // a dimmed row takes no key
    // A choice or a switch also steps on Enter, so the legend names both (EPmager,
    // 2026-11-11); a slider or steps take Left and Right only.
    const bool steps = SettingSteps(r);
    keys[*n] = steps ? "\x11\x10" CHIP_AND "Enter" : "\x11\x10";
    words[(*n)++] = steps ? LABEL(MENU_LABEL_CHANGE) : LABEL(MENU_LABEL_ADJUST);
}

static const char *PresetChoiceLabel(const Row &r, int lang) {
    const char *name = MenuText_In(r.label, lang);
    if (r.arg != Presets_Chosen())
        return name;
    static char marked[4][64]; // a row as drawn and as recorded, each of two rows, before the first is used
    static int next;
    char *out = marked[next++ & 3];
    // Changed since it was chosen, it is no longer what it says: wide, the row's value
    // says Changed; in the one column, where a choice shows no value, the mark does.
    if (Presets_Changed()) {
        if (Menu_Wide())
            return name;
        snprintf(out, sizeof marked[0], "%s %s", name, MenuText_In(LABEL(MENU_LABEL_MARK_CHANGED), lang));
        return out;
    }
    snprintf(out, sizeof marked[0], "%s %s", name, MenuText_In(LABEL(MENU_LABEL_MARK_CURRENT), lang));
    return out;
}
static void EnterPresetChoice(const Row &r) {
    if (r.arg == 1 && Presets_Chosen() != 1)
        Menu_Ask(&kAskOriginal);
    else
        Presets_Apply(r.arg);
}
// The preset in use, changed since: Enter puts its settings back, and says so.
static MenuText PresetChoiceHelp(const Row &r) {
    return r.arg == Presets_Chosen() && Presets_Changed() ? HELP(MENU_HELP_PRESET_CHANGED) : NO_TEXT;
}
static void PresetChoiceLegend(const Row &r, const char **keys, MenuText *words, int *n) {
    if (r.arg != Presets_Chosen()) {
        keys[*n] = "Enter";
        words[(*n)++] = LABEL(MENU_LABEL_CHOOSE);
    } else if (Presets_Changed()) { // the preset in use: Enter does nothing until it is changed
        keys[*n] = "Enter";
        words[(*n)++] = LABEL(MENU_LABEL_RESTORE);
    }
}

static void EnterUndo(const Row &r) {
    Presets_Undo(r.arg);
    Menu_Trace("back to my settings");
}
// What the undo puts back (Presets_UndoNames, as Presets_Undo does it); as many named as the
// voice holds, the rest counted, so the help never pages.
static MenuText UndoHelp(const Row &r) {
    char *buf = g_helpBuf;
    const size_t bufSize = sizeof g_helpBuf;
    const int lang = MenuSettings_Value(S_TEXT_LANG);
    const char *names[BACKUP_DIFF_MAX];
    const int n = Presets_UndoNames(r.arg, names);
    for (int shown = n; shown > 0; shown--) {
        char list[200] = "";
        for (int i = 0; i < shown; i++) {
            if (i)
                strncat(list, i + 1 == n ? MenuText_In(HELP(MENU_HELP_LIST_AND), lang) : ", ",
                        sizeof list - strlen(list) - 1);
            strncat(list, names[i], sizeof list - strlen(list) - 1);
        }
        if (shown < n) {
            char more[24];
            snprintf(more, sizeof more, MenuText_In(HELP(MENU_HELP_LIST_AND_MORE), lang), n - shown);
            strncat(list, more, sizeof list - strlen(list) - 1);
        }
        snprintf(buf, bufSize, MenuText_In(HELP(MENU_HELP_UNDO_PUTS_BACK), lang), list);
        if (Menu_VoiceFits(buf, &r))
            return RAW(buf); // built in the Text language
    }
    return NO_TEXT;
}

// What Enter does on an action row or a game menu row, and whether it opens something (the
// legend then says Open, not Choose).
struct RowDo {
    void (*run)();
    bool opens;
};
static void OpenKeys() { Menu_Push(P_KEYS); }
static void AskReset() { Menu_Ask(&kAskReset); }
static void OpenMore() { Menu_Push(P_MORE); }
static void OpenConsole() {
    const int mode = Host_LastInputWasPad() ? CON_READONLY : CON_FULL;
    Menu_Trace("open console mode=%s", mode == CON_READONLY ? "read-only" : "full");
    if (!Host_OpenConsole(mode == CON_READONLY))
        g_menuConsole = mode;
}
// What's new's To try row: More options, on the row it names.
static void OpenTry() {
    Menu_Push(P_MORE);
    for (int i = 0; i < Tuning_Count(); i++)
        if (!strcmp(Tuning_Row(i).name, "cam_world_anchor"))
            Menu_PutCursorOn(R_TUNING, i);
}
static const RowDo kActionDo[] = {{OpenKeys, true}, {AskReset, false}, {OpenMore, true}, {OpenConsole, true}, {OpenTry, true}};
// What Enter does for every A_ action (C++98: an array of size -1 when it does not).
typedef char kActionDoCoversEveryAction[sizeof kActionDo / sizeof kActionDo[0] == A_COUNT ? 1 : -1];

static void GameResume() {
    if (!Game_InProgress()) // at the start: the current save
        ResumeCurrent();
    else
        Play();
}
static void GameNew() {
    if (Asks() && Game_Unsaved()) // in play, or kept in current.lba from before a Quit
        Menu_Ask(&kAskNewGame);
    else
        NewGame();
}
static void GameLoad() { OpenList(P_LOAD); }
static void GameSave() { OpenList(P_SAVE); }
static void GameOptions() { Menu_Push(P_HUB); }
static void GameQuit() { Game_Quit(); }
static const RowDo kGameDo[] = {{GameResume, false}, {GameNew, false}, {GameLoad, true}, {GameSave, true}, {GameOptions, true}, {GameQuit, false}};
// What Enter does for every M_ game row.
typedef char kGameDoCoversEveryRow[sizeof kGameDo / sizeof kGameDo[0] == M_COUNT ? 1 : -1];

static void EnterAction(const Row &r) { kActionDo[r.arg].run(); }
static void ActionLegend(const Row &r, const char **keys, MenuText *words, int *n) {
    keys[*n] = "Enter";
    words[(*n)++] = kActionDo[r.arg].opens ? LABEL(MENU_LABEL_OPEN) : LABEL(MENU_LABEL_CHOOSE);
}
static void EnterGame(const Row &r) {
    g_menuNote = NO_TEXT;
    kGameDo[r.arg].run();
}
static void GameLegend(const Row &r, const char **keys, MenuText *words, int *n) {
    keys[*n] = "Enter";
    words[(*n)++] = kGameDo[r.arg].opens ? LABEL(MENU_LABEL_OPEN) : LABEL(MENU_LABEL_CHOOSE);
}
static MenuText GameHelp(const Row &) {
    if (g_menuNote.from != TEXT_NONE)
        return g_menuNote;
    // After an update, until What's new is opened (OPTIONS_WHATSNEW.H), on the first menu of the run,
    // before a game: in play the legend's Esc Resume leaves the strip 204 to 248 px at 640x480,
    // too little for it in five languages; the dots carry it there. It names the row by its own
    // name, short enough for the strip at 640x480 in every language (the sentence with a count
    // was not: 2026-11-18, measured).
    if (WhatsNew_LineShown() && !Game_InProgress())
        return HELP(MENU_HELP_WHATS_NEW_LINE);
    return NO_TEXT;
}

// A save, or the autosave: Save game asks before it writes over one, Load game loads.
// A save's name is the player's, the same in every language.
static const char *SaveLabel(const Row &r, int) { return Game_SaveName(r.arg); }
static const char *AutosaveLabel(const Row &, int) { return Game_AutosaveName(); }
static bool SaveShown(const Row &r) { return r.arg < Game_SaveCount(); }
static void EnterSave(const Row &r) {
    g_questionSave = r.type == R_AUTOSAVE ? -1 : r.arg;
    if (Menu_TopPage() == P_SAVE) {
        g_menuNote = NO_TEXT;
        if (Asks())
            Menu_Ask(&kAskSaveOver); // a save would be lost
        else
            Save(g_questionSave, NULL);
    } else
        LoadSave(g_questionSave); // no question: choosing a save on Load game is the choice,
                                  // and runners load often (AUTOSAVE keeps the last scene)
}
static MenuText SaveHelp(const Row &) { return g_menuNote; }
static void SaveDel(const Row &r) {
    g_menuNote = NO_TEXT;
    g_questionSave = r.arg;
    Menu_Ask(&kAskDelete);
}
static void SaveLegend(const Row &, const char **keys, MenuText *words, int *n) {
    keys[*n] = "Enter";
    words[(*n)++] = Menu_TopPage() == P_SAVE ? LABEL(MENU_LABEL_SAVE) : LABEL(MENU_LABEL_LOAD);
    keys[*n] = "Del";
    words[(*n)++] = LABEL(MENU_LABEL_DELETE);
}
static void AutosaveLegend(const Row &, const char **keys, MenuText *words, int *n) {
    keys[*n] = "Enter";
    words[(*n)++] = LABEL(MENU_LABEL_LOAD); // the autosave cannot be deleted
}

// New save: with a keyboard the player types its name in the row, without one the game names it.
enum { NAME_MAX_CHARS = 64,    // the file format holds 100
       NAME_MAX_WIDTH = 460 }; // as the 1997 field
static bool g_naming;
static char g_name[NAME_MAX_CHARS + 1];
bool Menu_Naming() { return g_naming; }
bool Menu_NameEmpty() { return g_naming && !g_name[0]; }
void Menu_StopNaming() { g_naming = false; }
static void EnterNewSave(const Row &) {
    g_menuNote = NO_TEXT;
    if (!Host_CanType()) {
        Save(-1, NULL);
        return;
    }
    g_naming = true;
    g_name[0] = 0;
    Host_StartTyping();
    Menu_Trace("name a save");
}
static void TypeName(S32 key) {
    const size_t n = strlen(g_name);
    if (key == TYPED_BACK) {
        if (n)
            g_name[n - 1] = 0;
    } else if (key != TYPED_OTHER && !strchr("<>:\"|\\/", (int)key) && n < NAME_MAX_CHARS) { // IsValidChar (COMMON.H)
        g_name[n] = (char)key;
        g_name[n + 1] = 0;
        if (Ui_GameFontWidth(g_name) > NAME_MAX_WIDTH)
            g_name[n] = 0;
    }
    g_menuNote = NO_TEXT;
}
void Menu_NameKeys() {
    // Enter and Esc by the menu's own keys, so the pad's and the legend's do too; a letter types,
    // though the player's Menus key may be that letter.
    bool typed = false;
    for (S32 key = Host_Typed(); key; key = Host_Typed()) {
        if (key != TYPED_OTHER)
            typed = true;
        TypeName(key);
    }
    if (typed)
        return;
    if (Host_Pressed(KEY_ESC)) {
        g_naming = false;
        g_menuNote = NO_TEXT;
        Menu_Trace("name cancelled");
    } else if (Host_Pressed(KEY_ENTER)) {
        if (!Game_NameFree(g_name)) {
            if (g_name[strspn(g_name, " ")]) // with nothing typed, the field still asks for a name
                g_menuNote = HELP(MENU_HELP_NAME_TAKEN);
            Menu_Trace("name refused");
            Game_ErrorSound();
            return;
        }
        g_naming = false;
        Save(-1, g_name);
    }
}
// The empty field asks for the name: beside the legend the strip has no room for it at 640x480.
static const char *NewSaveLabel(const Row &r, int lang) {
    if (g_naming && g_name[0])
        return g_name;
    return MenuText_In(g_naming ? LABEL(MENU_LABEL_TYPE_A_NAME) : r.label, lang);
}
static void NewSaveShow(const Row &, int, RowShow *s) { s->save = SHOW_NEW_SAVE; }
static void NewSaveLegend(const Row &, const char **keys, MenuText *words, int *n) {
    keys[*n] = "Enter";
    words[(*n)++] = LABEL(MENU_LABEL_SAVE);
}

// What each kind shows besides its label (OPTIONS_PARTS.H RowShow), for the views to draw.
void Menu_RowShow(const Row &r, int lang, RowShow *s) {
    memset(s, 0, sizeof *s);
    s->save = SHOW_NO_SAVE;
    if (Menu_KindOf(r).show)
        Menu_KindOf(r).show(r, lang, s);
}

static void HeadingShow(const Row &, int, RowShow *s) { s->heading = true; }

// A setting: a slider is its bar, steps their steps, the rest the value's name, which the
// one column joins to the label. Under the cursor all but the bar take the change marks.
static void SettingShow(const Row &r, int lang, RowShow *s) {
    const Setting &st = MenuSettings_Def(r.arg);
    s->setting = true;
    s->changed = MenuSettings_Changed(r.arg);
    s->ink = s->changed ? SHOW_INK_CHANGED : SHOW_INK_PLAIN;
    MenuSettings_ValueText(r.arg, s->columnEn, sizeof s->columnEn, 0);
    if (st.kind == K_SLIDER) {
        s->value = SHOW_BAR;
        s->at = MenuSettings_Value(r.arg), s->max = st.max;
        snprintf(s->wideEn, sizeof s->wideEn, "%d", MenuSettings_Value(r.arg)); // the bar is the value
        return;
    }
    s->value = st.kind == K_STEPS ? SHOW_STEPS : SHOW_TEXT;
    s->at = MenuSettings_Value(r.arg), s->max = st.max;
    MenuSettings_ValueText(r.arg, s->text, sizeof s->text, lang);
    if (st.kind == K_STEPS)
        snprintf(s->wideEn, sizeof s->wideEn, "%d/%d", MenuSettings_Value(r.arg), st.max);
    else
        MenuSettings_ValueText(r.arg, s->wideEn, sizeof s->wideEn, 0);
    s->inColumn = true;
    s->marks = true;
}

// The preset row: "Preset" with the preset where a value goes, "Improved, changed" once a
// setting presets set has moved.
static void PresetRowShow(const Row &, int lang, RowShow *s) {
    static const MenuText kNames[2][2] = {{LABEL(MENU_LABEL_IMPROVED), LABEL(MENU_LABEL_IMPROVED_CHANGED)},
                                          {LABEL(MENU_LABEL_ORIGINAL), LABEL(MENU_LABEL_ORIGINAL_CHANGED)}};
    const MenuText value = kNames[Presets_Chosen()][Presets_Changed() ? 1 : 0];
    s->label = MenuText_In(LABEL(MENU_LABEL_PRESET), lang);
    s->value = SHOW_TEXT;
    snprintf(s->text, sizeof s->text, "%s", MenuText_In(value, lang));
    snprintf(s->wideEn, sizeof s->wideEn, "%s", MenuText_En(value));
    s->ink = Presets_Changed() ? SHOW_INK_CHANGED : SHOW_INK_PLAIN;
    s->inColumn = true;
}

// A preset on the preset page: the chosen one wears the current-value plasma, and "Changed"
// where a value goes once a setting it sets has moved (the wide list).
static void PresetChoiceShow(const Row &r, int lang, RowShow *s) {
    s->current = r.arg == Presets_Chosen();
    if (!s->current || !Presets_Changed())
        return;
    s->value = SHOW_TEXT;
    snprintf(s->text, sizeof s->text, "%s", MenuText_In(LABEL(MENU_LABEL_CHANGED), lang));
    snprintf(s->wideEn, sizeof s->wideEn, "%s", MenuText_En(LABEL(MENU_LABEL_CHANGED)));
    s->ink = SHOW_INK_CHANGED;
}

// The Console row's value is the version, so a bug report can name the build from the menu:
// in the dimmed grey, it reads, it does not change.
static void ActionShow(const Row &r, int, RowShow *s) {
    if (r.arg != A_CONSOLE)
        return;
    s->value = SHOW_TEXT;
    snprintf(s->text, sizeof s->text, "%s", kMenuVersion);
    snprintf(s->wideEn, sizeof s->wideEn, "%s", kMenuVersion);
    snprintf(s->columnEn, sizeof s->columnEn, "%s", kMenuVersion);
    s->ink = SHOW_INK_READS;
    s->inColumn = true;
}

// The picture of the save under the cursor.
static void SaveShow(const Row &r, int, RowShow *s) { s->save = r.arg; }
static void AutosaveShow(const Row &, int, RowShow *s) { s->save = -1; }

// enter, keys, del, value, legend, label, help, shown, more, show
static const RowKind kReturnKind = {EnterReturn, NULL, NULL, NULL, NULL, NULL, NULL, NULL};
static const RowKind kPageRowKind = {EnterPage, PageRowKeys, NULL, NULL, LegendOpen, NULL, NULL, NULL};
static const RowKind kPresetRowKind = {EnterPage, PageRowKeys, NULL, NULL, LegendOpen, NULL, NULL, NULL, NULL,
                                       PresetRowShow};
static const RowKind kSettingKind = {EnterSetting, SettingKeys, NULL, SettingValue, SettingLegend, SettingLabel,
                                     SettingHelp, NULL, SettingMore, SettingShow};
static const RowKind kPresetChoiceKind = {EnterPresetChoice, NULL, NULL, NULL, PresetChoiceLegend, PresetChoiceLabel,
                                          PresetChoiceHelp, NULL, NULL, PresetChoiceShow};
static const RowKind kUndoKind = {EnterUndo, NULL, NULL, NULL, NULL, NULL, UndoHelp, NULL};
static const RowKind kActionKind = {EnterAction, NULL, NULL, NULL, ActionLegend, NULL, NULL, NULL, NULL, ActionShow};
static const RowKind kGameKind = {EnterGame, NULL, NULL, NULL, GameLegend, NULL, GameHelp, NULL};
static const RowKind kSaveKind = {EnterSave, NULL, SaveDel, NULL, SaveLegend, SaveLabel, SaveHelp, SaveShown, NULL, SaveShow};
static const RowKind kNewSaveKind = {EnterNewSave, NULL, NULL, NULL, NewSaveLegend, NewSaveLabel, SaveHelp, NULL, NULL,
                                     NewSaveShow};
static const RowKind kAutosaveKind = {EnterSave, NULL, NULL, NULL, AutosaveLegend, AutosaveLabel, SaveHelp, NULL, NULL,
                                      AutosaveShow};
static const RowKind kHeadingKind = {NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, HeadingShow};

static void SetOwnKinds() {
    Menu_SetRowKind(R_RETURN, &kReturnKind);
    Menu_SetRowKind(R_CATEGORY, &kPageRowKind);
    Menu_SetRowKind(R_PRESET_ROW, &kPresetRowKind);
    Menu_SetRowKind(R_SETTING, &kSettingKind);
    Menu_SetRowKind(R_PRESET_CHOICE, &kPresetChoiceKind);
    Menu_SetRowKind(R_BACK_TO_MINE, &kUndoKind);
    Menu_SetRowKind(R_ACTION, &kActionKind);
    Menu_SetRowKind(R_GAME, &kGameKind);
    Menu_SetRowKind(R_SAVE, &kSaveKind);
    Menu_SetRowKind(R_NEW_SAVE, &kNewSaveKind);
    Menu_SetRowKind(R_AUTOSAVE, &kAutosaveKind);
    Menu_SetRowKind(R_HEADING, &kHeadingKind);
}

// Enter (or a click) on a row: its kind's.
void Menu_Activate(const Row &r) {
    if (Menu_KindOf(r).enter)
        Menu_KindOf(r).enter(r);
}

void Menu_Back() { Pop(); }
void Menu_TopRowTo(int row) {
    Place &t = g_menuStack[g_menuDepth - 1];
    if (t.row != row)
        g_menuNote = NO_TEXT;
    t.row = row;
}

static void Move(int dir) {
    Place &t = Menu_Top();
    int n;
    const int *shown = Menu_ShownRows(t.page, &n);
    if (n <= 0)
        return;
    int at = Menu_Position(t.page, t.row);
    for (int k = 0; k < n; k++) { // past a group's head
        at = (at + dir + n) % n;
        if (Selectable(g_menuPages[t.page], shown[at]))
            break;
    }
    t.row = shown[at];
    g_menuNote = NO_TEXT;
    const Row *r = Menu_CursorRow();
    Menu_Trace("cursor %s", r ? (r->type == R_PRESET_ROW ? "preset row" : Menu_RowLabel(*r, 0)) : "-");
}

// The cursor on the top page's row of that kind, as Enter on it leaves it.
void Menu_PutCursorOn(RowType type, int arg) {
    Place &t = g_menuStack[g_menuDepth - 1];
    const Page &p = g_menuPages[t.page];
    for (int i = 0; i < p.count; i++) {
        if (p.rows[i].type == type && p.rows[i].arg == arg) {
            t.row = i;
            return;
        }
    }
}

// ── The pointer (EPmager, 2026-11-11: the prototype took no mouse) ──
// As lba2cc's game menu: hover moves the cursor when the mouse moves, a press puts it there
// and a release on the same target acts. The right button is Esc, the wheel Up and Down.

PointTarget g_menuPoints[POINT_MAX];
int g_menuPointCount;
static PointTarget g_press; // what the left button went down on
static bool g_pressOn;
int g_menuWheelView;     // notches turned this frame, for a page that scrolls (Menu_WheelView)
ScrollBarInfo g_menuBar; // the last draw's scroll bar
const ScrollBarInfo &Menu_ScrollBar() { return g_menuBar; }
int g_menuScrollTo = -1;   // the first line the scroll bar asked for this frame; -1 none
static S32 g_barGrab = -1; // dragging the thumb: where on it the pointer took it; -1 not

void Menu_Point(PointKind kind, S32 x0, S32 y0, S32 x1, S32 y1, int a, int b) {
    assert(g_menuPointCount < POINT_MAX && "a frame has more pointer targets than POINT_MAX: the pointer would miss the rest");
    if (g_menuPointCount < POINT_MAX) {
        const PointTarget p = {kind, x0, y0, x1, y1, a, b};
        g_menuPoints[g_menuPointCount++] = p;
    }
}

int Menu_Points(const MenuPoint **out) {
    *out = g_menuPoints;
    return g_menuPointCount;
}

static const PointTarget *PointAt(S32 x, S32 y) {
    for (int i = g_menuPointCount - 1; i >= 0; i--) {
        const PointTarget &p = g_menuPoints[i];
        if (x >= p.x0 && x <= p.x1 && y >= p.y0 && y <= p.y1)
            return &p;
    }
    return NULL;
}

static bool SameTarget(const PointTarget &a, const PointTarget &b) {
    return a.kind == b.kind && a.a == b.a && a.b == b.b;
}

void Menu_CursorToPage(int page, int row) {
    if (!g_menuDepth || Menu_TopPage() != page)
        return;
    Place &t = g_menuStack[g_menuDepth - 1];
    if (t.row == row || row < 0 || row >= g_menuPages[page].count || !RowShown(g_menuPages[page], row))
        return;
    t.row = row;
    g_menuNote = NO_TEXT;
    const Row *r = Menu_CursorRow();
    Menu_Trace("cursor %s (pointer)", r ? (r->type == R_PRESET_ROW ? "preset row" : Menu_RowLabel(*r, 0)) : "-");
}

void Menu_CursorTo(int row) { Menu_CursorToPage(Menu_TopPage(), row); }

int Menu_WheelView(int &scroll, int visible, int total, int cursor) {
    const int n = g_menuWheelView, to = g_menuScrollTo;
    g_menuWheelView = 0;
    g_menuScrollTo = -1;
    if ((!n && to < 0) || visible >= total)
        return cursor;
    const int from = scroll;
    if (to >= 0)
        scroll = to;
    scroll -= n; // up is positive: the view goes toward the top
    if (scroll > total - visible)
        scroll = total - visible;
    if (scroll < 0)
        scroll = 0;
    if (scroll == from)
        return cursor;
    Menu_Trace("scroll %d (%s)", scroll, to >= 0 ? "bar" : "wheel");
    return cursor < scroll ? scroll : cursor >= scroll + visible ? scroll + visible - 1
                                                                 : cursor;
}

// The corner Back is an option a mouse can stand on: while it is, no row is lit (decided
// 2026-11-13). It stays on Back over empty space, as a row keeps the cursor; a key hides Back
// and the cursor is on its row again.
static bool g_onBack;
// The corner Back is offered: a pointer is in use and Esc goes somewhere. Not on the game
// menu itself: Resume game is its first row (the maintainer, 2026-11-16).
bool Menu_BackShown() {
    return Menu_LastPointer() != POINTER_NONE && !Menu_Closed() && !g_menuConsole && EscGoesBack() &&
           !(g_menuDepth == 1 && Menu_TopPage() == P_MAIN);
}

bool Menu_CursorLit() {
    if (!g_onBack || !Menu_BackShown())
        return true;
    HostPointer in;
    Host_Pointer(&in);
    return !(Menu_LastPointer() == POINTER_MOUSE || in.held); // a finger is on Back only while pressing it
}

// The cursor where the pointer is.
static void PointTo(const PointTarget &p) {
    const bool wasBack = g_onBack;
    g_onBack = p.kind == POINT_KEY && p.b == POINT_KEY_BACK;
    if (g_onBack && !wasBack)
        Menu_Trace("cursor Back (pointer)");
    switch (p.kind) {
    case POINT_ROW:
        Menu_CursorToPage(p.a, p.b);
        break;
    case POINT_CHIP:
        Menu_CursorToPage(Menu_TopPage(), p.a);
        if (Menu_TopHooks() && Menu_TopHooks()->chip)
            Menu_TopHooks()->chip(p.b);
        break;
    case POINT_STEP:
    case POINT_SLIDER:
        Menu_CursorToPage(Menu_TopPage(), p.b);
        break;
    case POINT_ANSWER:
        if (g_menuAsking && g_menuAnswer != p.a) {
            g_menuAnswer = p.a;
            Menu_Trace("cursor %s (pointer)", g_menuAnswer ? "Yes" : "No");
        }
        break;
    case POINT_KEY:
    case POINT_SCROLL:
        break;
    }
}

// The first line of the view with the thumb's top where the pointer puts it.
static int BarFirstAt(S32 y) {
    const ScrollBarInfo &b = g_menuBar;
    const S32 h = b.y1 - b.y0 - 4;
    if (h <= 0)
        return b.first;
    const S32 top = y - g_barGrab - (b.y0 + 2);
    int first = (int)((top * b.total + h / 2) / h);
    return first < 0 ? 0 : first > b.total - b.visible ? b.total - b.visible
                                                       : first;
}

// A slider moves by a drag, never by a press: the 1997 slider is its whole row, label and
// all, so a press set Master volume from 100 to 5 when it landed on the word (2026-11-12).
// Past a few pixels sideways the value follows the pointer by how far it went, from where it
// was, across the row's width for the whole range.
enum { SLIDE_START_PX = 6 };
static S32 g_slideFromX, g_slideFromValue;
static bool g_sliding;

static void SlideTo(const PointTarget &p, S32 x) {
    const Setting &st = MenuSettings_Def(p.a);
    if (!g_sliding) {
        if (x - g_slideFromX < SLIDE_START_PX && g_slideFromX - x < SLIDE_START_PX)
            return;
        g_sliding = true;
    }
    S32 w = p.x1 - p.x0;
    int v = w > 0 ? (int)(g_slideFromValue + ((x - g_slideFromX) * st.max + (x >= g_slideFromX ? w / 2 : -w / 2)) / w)
                  : g_slideFromValue;
    v = v < 0 ? 0 : v > st.max ? st.max
                               : v;
    if (v != MenuSettings_Value(p.a)) {
        MenuSettings_Put(p.a, v);
        char buf[32];
        Menu_Trace("set %s=%s (pointer)", st.id, MenuSettings_ValueText(p.a, buf, sizeof buf));
    }
}

static void UpdatePointer() {
    HostPointer in;
    Host_Pointer(&in);
    const PointTarget *at = PointAt(in.x, in.y);
    // Refused here and not where it is drawn: that was before this press, maybe for the other pointer.
    if (at && at->kind == POINT_KEY && at->b == POINT_KEY_TAP && Menu_LastPointer() == POINTER_MOUSE)
        at = NULL;
    if (g_onBack && Menu_LastPointer() == POINTER_NONE && !Menu_Closed() && !g_menuConsole) {
        // A key while on Back only brings the cursor back to its row (decided 2026-11-13); Esc
        // still goes back, as Back would have.
        g_onBack = false;
        for (int k = 0; k < KEY_COUNT; k++)
            if (k != KEY_ESC)
                Host_Unpress((UiKey)k);
        Menu_Trace("cursor back on its row (key)");
    } else if (!Menu_BackShown()) {
        g_onBack = false;
    }
    if (TopBusy()) {
        // A click is not a key to bind: only the legend's Cancel and the right button act.
        if (in.pressed) {
            g_pressOn = at && at->kind == POINT_KEY;
            if (g_pressOn)
                g_press = *at;
        }
        if (in.released && g_pressOn) {
            g_pressOn = false;
            if (at && SameTarget(*at, g_press))
                Host_PressNow((UiKey)at->a);
        }
        if (in.rightPressed)
            Host_PressNow(KEY_ESC);
        return;
    }
    if (g_menuConsole || Menu_Closed()) {
        // A click closes the console, opens the game menu over the game, or (on Quit's
        // screen) starts the game again.
        if (in.pressed)
            Host_PressNow(Game_QuitShown() ? KEY_ENTER : KEY_ESC);
        else if (in.rightPressed && g_menuConsole)
            Host_PressNow(KEY_ESC);
        return;
    }
    // The second click of a double click on Save Game is not one on the save that came under it.
    if (in.pressed && Menu_TopPage() == P_SAVE && !Asks() && Host_TimeMs() - g_listOpenedAt < 400) {
        g_pressOn = false;
        return;
    }
    if (in.moved && at && !in.held)
        PointTo(*at);
    if (in.pressed) {
        g_pressOn = at != NULL;
        g_barGrab = -1;
        if (at) {
            g_press = *at;
            PointTo(*at);
            if (at->kind == POINT_SLIDER) {
                g_slideFromX = in.x;
                g_slideFromValue = MenuSettings_Value(at->a);
                g_sliding = false;
            }
            if (at->kind == POINT_SCROLL && g_menuBar.shown) {
                if (in.y < g_menuBar.ty0) // the groove above the thumb: a viewful up
                    g_menuScrollTo = g_menuBar.first > g_menuBar.visible ? g_menuBar.first - g_menuBar.visible : 0;
                else if (in.y > g_menuBar.ty1) // below it: a viewful down
                    g_menuScrollTo = g_menuBar.first + g_menuBar.visible;
                else
                    g_barGrab = in.y - g_menuBar.ty0; // the thumb: dragged from here
            }
        }
    } else if (in.held && in.moved && g_pressOn && g_press.kind == POINT_SLIDER) {
        SlideTo(g_press, in.x); // dragged along the bar, even off it
    } else if (in.held && in.moved && g_pressOn && g_press.kind == POINT_SCROLL && g_barGrab >= 0 && g_menuBar.shown) {
        g_menuScrollTo = BarFirstAt(in.y); // the thumb follows, even off the groove
    }
    if (in.released)
        g_barGrab = -1;
    if (in.released && g_pressOn) {
        g_pressOn = false;
        if (at && SameTarget(*at, g_press)) {
            switch (at->kind) {
            case POINT_ROW:
            case POINT_CHIP:
            case POINT_ANSWER:
                Host_PressNow(KEY_ENTER);
                break;
            case POINT_STEP:
                Host_PressNow(at->a < 0 ? KEY_LEFT : KEY_RIGHT);
                break;
            case POINT_KEY:
                Host_PressNow((UiKey)at->a);
                break;
            case POINT_SLIDER:
            case POINT_SCROLL:
                break;
            }
        }
    }
    if (in.rightPressed)
        Host_PressNow(KEY_ESC);
    g_menuWheelView = in.wheel; // taken by this frame's draw if its page scrolls, else dropped
}

void Menu_Update() {
    Menu_SyncView();
    UpdatePointer();
    if (TopBusy()) { // the wait for a key: it takes every key and button
        Menu_TopHooks()->updateBusy();
        Menu_UpdateVoice();
        return;
    }
    if (g_menuConsole) {
        // Full: Esc closes (F12 in the game; F12 is a prototype switch here). Read-only: anything does.
        bool any = Host_RawPressed() != 0;
        for (int k = 0; k < KEY_COUNT && !any; k++)
            any = Host_Pressed((UiKey)k);
        if (g_menuConsole == CON_READONLY ? any : Host_Pressed(KEY_ESC)) {
            g_menuConsole = CON_CLOSED;
            Menu_Trace("close console");
        }
        return;
    }
    if (Game_Playing()) {
        if (Host_Pressed(KEY_ESC)) { // the Menus key in play: current.lba keeps this screen
            Game_MenuKey();
            Menu_OpenGameMenu();
        } else if (MenuBindings_ActionPressed("Options")) {
            OpenFromPlay(P_HUB);
        } else if (MenuBindings_ActionPressed("Save")) {
            OpenFromPlay(P_SAVE);
        } else if (MenuBindings_ActionPressed("Load")) {
            if (Game_HaveSaves())
                OpenFromPlay(P_LOAD);
        } else if (Host_Pressed(KEY_ENTER)) { // on to the next place: a scene change writes the autosave
            Game_NextScene();
        }
        return;
    }
    if (Game_QuitShown()) {
        if (Host_Pressed(KEY_ENTER)) { // the game starts again, on its first menu
            Game_StartAgain();
            WhatsNew_NextRun();
            Menu_OpenGameMenu();
        } else if (Host_Pressed(KEY_ESC)) {
            g_menuQuit = true;
            Menu_Trace("quit");
        }
        return;
    }
    if (g_menuAsking) {
        const Question *q = g_menuAsking;
        if (Host_Pressed(KEY_UP) || Host_Pressed(KEY_DOWN)) {
            g_menuAnswer ^= 1;
            Menu_Trace("cursor %s", g_menuAnswer ? "Yes" : "No");
        }
        if (Host_Pressed(KEY_ESC)) {
            g_menuAsking = NULL;
            Menu_Trace("answer no (esc)");
        }
        if (Host_Pressed(KEY_ENTER)) {
            g_menuAsking = NULL;
            Menu_Trace("answer %s", g_menuAnswer ? "yes" : "no");
            if (g_menuAnswer)
                q->yes();
        }
        Menu_UpdateVoice();
        return;
    }

    if (Host_Pressed(KEY_MORE)) {
        if (MenuVoice_Turn(g_menuVoice))
            Menu_Trace("help window %d", (int)g_menuVoice.page + 1);
        else
            Menu_Trace("help more: one window");
    }
    if (Host_Pressed(KEY_UP))
        Move(-1);
    if (Host_Pressed(KEY_DOWN))
        Move(+1);
    if (Menu_TopHooks() && Menu_TopHooks()->keys)
        Menu_TopHooks()->keys(); // the page's own: Tab, Page Up and Page Down

    // The row under the cursor: its kind's keys, then Enter, then Del. Each may move the
    // cursor or open a page, so the row is read again before the next.
    const Row *r = Menu_CursorRow();
    if (r && Menu_KindOf(*r).keys && Menu_RowActive(*r))
        Menu_KindOf(*r).keys(*r);
    r = Menu_CursorRow();
    if (r && Host_Pressed(KEY_ENTER) && Menu_RowActive(*r))
        Menu_Activate(*r);
    r = Menu_CursorRow();
    if (Host_Pressed(KEY_DEL)) {
        if (r && Menu_KindOf(*r).del)
            Menu_KindOf(*r).del(*r);
        else if (Menu_TopHooks() && Menu_TopHooks()->del)
            Menu_TopHooks()->del();
    }

    if (Host_Pressed(KEY_ESC))
        Pop();

    WhatsNew_Frame(Menu_Closed() || !Menu_CursorLit() ? NULL : Menu_CursorRow());
    Menu_UpdateVoice();
}
