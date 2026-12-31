// What a page in its own file needs of the menu (bindings.cpp, OPTIONS_MORE.CPP): the page
// model, the row kinds' and pages' handlers, the question, the draw record and the pointer's
// targets, the voice. A page added later uses this and nothing of OPTIONS_INTERNAL.H, which is
// for the menu's own files.
#pragma once

#include "OPTIONS_TEXT.H"
#include "OPTIONS_UI.H"

#include <stdio.h>

// ── The page model (docs/plan/MENU_PLAN.md, "The page model") ──

enum RowType {
    R_RETURN,
    R_CATEGORY,
    R_PRESET_ROW,
    R_SETTING,
    R_PRESET_CHOICE,
    R_BACK_TO_MINE,
    R_ACTION,
    R_BINDING,
    R_TUNING,
    R_GAME,     // a game menu row: Resume game, New game, Load game, Save game, Options, Quit (arg: which)
    R_SAVE,     // a save on the Load game or Save game page (arg: its place in the list, newest first)
    R_NEW_SAVE, // Save game's last row: a save of its own
    R_AUTOSAVE, // Load game's last row: the autosave, which loads and is never deleted
    R_HEADING,  // a group's head (What's new): drawn, never under the cursor
    R_COUNT
};

// A check on the menu's state, for the menu plan's "shown when" and "active when".
typedef bool (*RowCheck)();

// A row of a page. A page's rows never change: a row that comes and goes (Undo preset) has a
// "shown when" check, asked each time the page is walked or drawn, so the cursor stays on the
// row it was on.
struct Row {
    RowType type;
    MenuText label;  // a setting row's is its setting's (RowLabel)
    int arg;         // setting, page, preset or action
    MenuText help;   // a setting row's is its setting's (RowHelp)
    RowCheck shown;  // NULL: always there
    RowCheck active; // NULL: always active; else dimmed while false, the help saying `needs`
    MenuText needs;
};

// What a page brings besides its rows (docs/plan/MENU_PLAN.md, "A row kind brings its own
// handlers"). Any of them may be NULL, and a page with none is a list of rows the menu draws,
// speaks and records as every other. The menu's loop calls these for the page on top of the
// stack and knows nothing else of it, so a page with its own view is added in its own file.
struct PageHooks {
    void (*opened)();       // just put on the stack: what it starts with
    void (*draw)();         // its own view, in place of the list of rows
    void (*say)();          // what the voice says on it, in place of the row's help
    bool (*busy)();         // it takes every key and button, and the pointer stays out (the wait for a key)
    void (*updateBusy)();   // a frame while busy
    void (*keys)();         // its own keys, after Up and Down and before the row's
    void (*del)();          // Del on a row whose kind takes none
    void (*chip)(int chip); // the pointer on a chip of the cursor's row (POINT_CHIP)
    void (*left)();         // it comes off the stack: nothing of it waits
    // The place string, whole ("Keys and buttons | Keyboard | Movement"); returns how much
    // deeper than its place on the stack it is (1 while it waits for a key).
    int (*where)(char *buf, size_t n);
    const char *stateName; // its part of `state`, under this name
    void (*writeState)(FILE *f);
    // The legend's entries for its own keys, after the row's and before Esc.
    void (*legend)(const char **keys, MenuText *words, int *n);
};

struct Page {
    MenuText name; // its English is what `open`, `state` and the trace name it by
    const Row *rows;
    int count;
    const PageHooks *hooks; // NULL: a list of rows
    bool keepsReturn;       // it shows its Return row (the "original" fixture)
};

// What a row shows besides its label, for the views to draw: a kind says what it shows, and
// the one column and the wide list draw that without asking what kind of row it is.
enum ShowValue {
    SHOW_NONE,
    SHOW_TEXT, // text where a value goes
    SHOW_BAR,  // a slider: the cursor's row is the bar
    SHOW_STEPS // framed steps, lit up to the value
};
enum ShowInk { SHOW_INK_PLAIN,
               SHOW_INK_CHANGED,
               SHOW_INK_READS }; // white, changed, the dimmed grey
enum { SHOW_NO_SAVE = -2,
       SHOW_NEW_SAVE = -3 };
struct RowShow {
    bool heading;      // a group's head, drawn in the heads' colour
    const char *label; // in place of the row's own label, in that language; NULL: its own
    ShowValue value;
    char text[48]; // SHOW_TEXT, SHOW_STEPS: the value, in that language
    int at, max;   // SHOW_BAR, SHOW_STEPS: the value, of max
    ShowInk ink;   // the value's colour, while its row is active
    bool inColumn; // the one column shows "Label: text" in one string
    bool marks;    // under the cursor, the change marks and their arrows
    bool setting;  // a setting row, as `state` says
    bool changed;  // as `state` records it
    bool current;  // off the cursor, the current-value plasma (switch greencurrent)
    // The value as `state` records it, in English: in the wide list, and in the one column.
    char wideEn[48], columnEn[48];
    // Small words under the label, a save's place and date; NULL: none. Good until the next row's.
    const char *about;
    int save; // the save whose picture the page shows on it, -1 the autosave, SHOW_NEW_SAVE one made now; SHOW_NO_SAVE
};
// What r shows in that language (0 English): its kind's show, or its label alone.
void Menu_RowShow(const Row &r, int lang, RowShow *s);

// What a kind of row does (the same section of the plan). The loop calls the handlers of the
// row under the cursor; a kind that lacks one takes no such key. A file that brings a kind
// of its own (a binding, a More options value) sets it with Menu_SetRowKind before the menu
// opens.
struct RowKind {
    void (*enter)(const Row &r); // Enter, or a click on it
    void (*keys)(const Row &r);  // Left and Right on it, and what else it takes before Enter
    void (*del)(const Row &r);   // Del, after Enter
    // It shows a value Left and Right change; *enterSteps: Enter steps it too.
    bool (*value)(const Row &r, bool *enterSteps);
    // The legend's entries for it, before Esc. NULL: "Enter Choose".
    void (*legend)(const Row &r, const char **keys, MenuText *words, int *n);
    // In that language (0 English, for `state`; Ui_Lang() as drawn). NULL: the row's own.
    const char *(*label)(const Row &r, int lang);
    MenuText (*help)(const Row &r);                   // NULL, or NO_TEXT returned: the row's own
    bool (*shown)(const Row &r);                      // besides the row's "shown when"
    MenuText (*more)(const Row &r);                   // long help's second window; NULL or NO_TEXT: none
    void (*show)(const Row &r, int lang, RowShow *s); // what it shows (s comes cleared); NULL: its label
};
void Menu_SetRowKind(RowType type, const RowKind *kind);

// A question (docs/plan/MENU_PLAN.md, "One mode"): its title, what the voice asks, two answers
// with the safe one first, and what Yes does. One is up at a time. While it is, the loop
// gives it Up, Down, Enter and Esc and the pointer its answers, whatever page asked; Esc and
// No leave everything as it was. A question whose words depend on what it is about (a key
// another action has) builds them: `say` and `answer` in place of `voice` and `answers`.
struct Question {
    const char *name; // as the trace names it
    MenuText title;
    MenuText voice;
    MenuText answers[2]; // No, Yes
    void (*yes)();
    void (*say)(char *buf, size_t n);                       // the voice's line, in the Text language
    void (*answer)(int i, char *out, size_t n, bool shown); // shown: in the Text language, as drawn
};
void Menu_Ask(const Question *q);
const Question *Menu_Asking(); // NULL: none
int Menu_Answer();             // the answer under the cursor: 0 No, 1 Yes
// The legend while a question is up.
void Menu_QuestionLegend(const char **keys, MenuText *words, int *n);
// The two answers as rows from `top`, the cursor's lit: centred (the one column) or on the
// label edge (wide). The view that draws the page places them where its rows go.
void Menu_DrawAnswers(const char *pane, S32 x0, S32 x1, S32 top, bool centred);
// What the kinds in other files need of the loop: Esc's way back, and the cursor put on a
// row of the top page (Page Up and Page Down).
void Menu_Back();
void Menu_TopRowTo(int row);
// After the screen changed size in the middle of a frame (a preset, Reset settings, an undo):
// the view starts its scroll again if the layout crossed between the one column and wide.
void Menu_SyncView();

// The pages: the Options pages, then Keys and buttons (its groups) and a page of each group's
// actions, which OPTIONS_KEYS.CPP makes from its tables (MenuBindings_Pages), then More options, a row
// for each of its values, which OPTIONS_MORE.CPP makes from its table (MoreOptions_Pages), then
// the game menu and its two save lists, then What's new (whats_new.cpp).
enum { KEY_GROUPS = 7 }; // OPTIONS_KEYS.CPP kGroups
enum {
    P_HUB,
    P_PRESET,
    P_LANG,
    P_DISPLAY,
    P_SOUND,
    P_CONTROLS,
    P_ADVANCED,
    P_ORIGINAL,
    P_KEYS,
    P_KEY_GROUP,
    P_MORE = P_KEY_GROUP + KEY_GROUPS,
    P_MAIN,
    P_LOAD,
    P_SAVE,
    P_WHATSNEW, // a trial (OPTIONS_WHATSNEW.H)
    P_COUNT
};
void MenuBindings_Pages(Page *pages); // fills pages[P_KEYS] and pages[P_KEY_GROUP + group]
void MoreOptions_Pages(Page *pages);  // fills pages[P_MORE]

// Where the player is: the page on top of the stack (-1 before Menu_Init) and the row its
// cursor is on, checked as it is read; and the view's scroll (the first row drawn; on More
// options the first line, its group heads counted), which starts again when a page opens or
// closes or the layout changes.
int Menu_TopPage();
int Menu_TopRow();
int Menu_TopShownCount(); // the rows the top page shows in this layout
int &Menu_Scroll();
// The wheel turns the view of a page that scrolls, and only that (EPmager, 2026-11-12: the
// cursor already follows the pointer); so does the scroll bar under the pointer. A page that
// draws a scroll bar calls this before it keeps its cursor in view: it moves scroll as the
// wheel or the bar asked, within 0..total-visible, and returns the line the cursor must be
// on to stay in view (cursor itself when it is).
int Menu_WheelView(int &scroll, int visible, int total, int cursor);
// The cursor on the top page's row, as the pointer puts it there.
void Menu_CursorTo(int row);
// False while the pointer is on the corner Back: then no row, answer or group is lit.
bool Menu_CursorLit();

// One row as drawn this frame, for `state`.
struct DrawnRow {
    char label[96];
    char value[48];
    const char *pane;
    const char *fill;
    int x0, y0, x1, y1;
    bool dim, changed, marks;
    bool isNew;     // wears What's new's mark (OPTIONS_WHATSNEW.H)
    bool setting;   // a setting row: it shows a value
    int textLeft;   // where the label starts
    int textRight;  // where the label (or value) ends; > x1 means it spills
    int valueRight; // the last pixel column of what the row shows on the right (a value, a
                    // slider, steps, key chips); 0 when it shows nothing there
};
DrawnRow &Menu_Record(const char *pane, const char *label, const char *value, RowFill fill, int x0, int y0, int x1,
                      int y1);

// What the pointer can point at, as the last draw placed it, so a click can't miss what is
// drawn (lba2cc's game menu once hit-tested at 320 while drawing elsewhere). Later targets lie
// on top of earlier ones.
//   POINT_ROW     a row: a = page, b = row. Hover puts the cursor on it, a click is Enter
//   POINT_CHIP    a binding's chip: a = row, b = chip. Hover puts the cursor on it, a click is Enter
//   POINT_ANSWER  a question's answer: a = answer. Hover chooses it, a click is Enter
//   POINT_STEP    a value's arrow: a = -1 or +1, b = row. A click is Left or Right
//   POINT_SLIDER  a slider's row: a = setting, b = row. A drag moves the value by how far it goes; a press alone does not
//   POINT_KEY     a legend entry: a = the UiKey it names. A click presses it. b = POINT_KEY_BACK
//                 for the corner Back, which takes the cursor while the mouse is on it
enum { POINT_KEY_BACK = 1 };
enum PointKind { POINT_ROW,
                 POINT_CHIP,
                 POINT_ANSWER,
                 POINT_STEP,
                 POINT_SLIDER,
                 POINT_KEY,
                 POINT_SCROLL };
void Menu_Point(PointKind kind, S32 x0, S32 y0, S32 x1, S32 y1, int a, int b = 0);
struct MenuPoint {
    PointKind kind;
    S32 x0, y0, x1, y1;
    int a, b;
};
int Menu_Points(const MenuPoint **out); // the last draw's, for the self test

// Centred in the row; wider than the row, from its left (8 in) and, with cursor, swinging.
// What's new's dot (OPTIONS_WHATSNEW.H), centred on cx, yc, of radius r, in the colour on trial.
void Menu_NewDot(S32 cx, S32 yc, S32 r);
void Menu_RowLabelCentred(S32 x0, S32 x1, S32 yc, const char *s, U8 colour, bool asIs = false, bool cursor = false);
void Menu_DrawScrollBar(S32 x0, S32 y0, S32 y1, int first, int visible, int total);
// The scroll bar this frame drew, if any: where its groove and thumb are, and the view it
// shows (first line, lines in view, lines in all). The pointer drags the thumb, and a tap on
// the groove above or below it moves the view by a viewful (EPmager, 2026-11-12: without a
// wheel, a finger could not reach a row below the view).
struct ScrollBarInfo {
    bool shown;
    S32 x0, y0, x1, y1; // the groove
    S32 ty0, ty1;       // the thumb
    int first, visible, total;
};
const ScrollBarInfo &Menu_ScrollBar();
inline bool Menu_ScrollBarShown() { return Menu_ScrollBar().shown; }

// Whether pages take the wide layout, and the frame it is composed in. With the
// `sheet` switch off, the frame is the whole canvas (the wide layout from 840
// logical pixels, stretched to the margins). With it on, the wide layout is one
// 960x540 composition, centred on any larger canvas as the 1997 640x480 one is,
// and a canvas it does not fit takes the one column.
bool Menu_Wide();
struct WideFrame {
    S32 x0, y0, w, h;
};
WideFrame Menu_WideFrame();
// Wide, one page at a time (decided 2026-11-03), centred and DRILL_W wide: the hub,
// then a page, as the 1997 menu goes.
enum { DRILL_W = 640 };

// The foot of a wide page: the band (voice + legend) or the help line and the
// prompt bar, as the `band` switch says. Returns the y the rows must stay above.
S32 Menu_WideRowsLimit();
void Menu_DrawFoot(const char **keys, const MenuText *words, int n);
// The one-column dialogue window with the voice in it. Returns its top.
S32 Menu_DialogueTop();
// The 1997 dialogue window with the help, and the legend on one line along its bottom
// (EPmager, 2026-11-11: the one-column layout had none, so a pad player saw no buttons).
void Menu_DrawDialogue(const char **keys, const MenuText *words, int nk);
void Menu_DrawDialogueIn(S32 x0, S32 y0, S32 x1, S32 y1, const char **keys, const MenuText *words, int nk);

// Say a line in the voice, typed or not as the `typing` switch says, in the Text language,
// and with long help on (g_menuSwLonghelp) its second window after it.
void Menu_SayText(MenuText text, MenuText more = NO_TEXT);
// The same for a page still naming its texts by their English (MenuText TEXT_EN_*): a text
// lang/help.tsv lacks is said in English and noted (Menu_VoiceMissed).
void Menu_Say(const char *text);
// Say a line as it is: a format already filled in the Text language, or the console's
// help, English by design.
void Menu_SayAsIs(const char *text);
int Menu_VoiceMissedCount();
const char *Menu_VoiceMissedAt(int i); // in sorted order
// A voice text or format in the Text language (lang/help.tsv); English when it has none.
const char *Menu_Tr(const char *english);

void Menu_JsonString(FILE *f, const char *s);

// What the last Menu_Draw recorded, for the self test (selftest.cpp).
int Menu_DrawnRows(const DrawnRow **rows);
struct MenuHelp {
    const char *where; // band, help-line, dialogue, or none
    int x0, y0, x1, y1;
    int needed, max, width;
    int page, pages; // the window of help showing, of how many (longer help pages on)
    const char *text;
    bool legend; // a legend was drawn: its chips and words took lx0..ly1, at legendScale
    int lx0, ly0, lx1, ly1, legendScale;
};
void Menu_Help(MenuHelp *out);
const char *Menu_PageName(); // as `state` names it
const char *Menu_Layout();   // as `state` names it: wide, column, closed
// Where the player is, as one string ("page | cursor row | confirm"), and how deep:
// each screen or pane Enter opens adds one, so Esc should take it back by one.
int Menu_Where(char *buf, size_t n);
const char *Menu_CursorLabel();        // the cursor row of an Options page; "" elsewhere
bool Menu_CursorSetting(bool *active); // the cursor row is a setting; active: not dimmed
const char *Menu_CursorValue();        // the value drawn on the cursor row last frame
const char *Menu_PresetLabel();
// Whether the row under the cursor shows a value Left and Right change (*isValue), and
// whether Enter steps it too (a choice or a switch; not a slider, steps or a number).
bool Menu_CursorEnterSteps(bool *isValue);
const char *Menu_Legend();      // the footer's legend as the last draw had it: "[A] Open  [B] Back"
const char *Menu_PageMark();    // "1/2" while paged help shows, else empty
const char *Menu_ConsoleMode(); // closed, full or read-only  // the preset row as it reads ("Improved settings, changed")
