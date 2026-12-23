// What the menu's own files share: OPTIONS_MENU.CPP (the loop), menu_pages.cpp (the row tables),
// OPTIONS_DRAW.CPP (the view) and menu_state.cpp (what scripts and tests read and set); and
// whats_new.cpp, a trial that marks rows across every page.
//
// Not for a page's own file: bindings.cpp and OPTIONS_MORE.CPP use OPTIONS_PARTS.H, as a page
// added later does. Not for the settings or the game either: those are asked through
// OPTIONS_SETTINGS.H and OPTIONS_GAME.H.
//
// This list is the coupling between the four, so it is the thing to keep short: a name
// added here is one more thing a change to one file can break in another. Each is under
// the file that owns it. The others read it; where one writes it, the line says so.
#pragma once

#include "OPTIONS_GAME.H"
#include "OPTIONS_HOST.H"
#include "OPTIONS.H"
#include "OPTIONS_PARTS.H"
#include "OPTIONS_SETTINGS.H"
#include "OPTIONS_MORE.H"
#include "OPTIONS_UI.H"

#include <stddef.h>

// ───────────────────────────── menu_pages.cpp: the rows ─────────────────────────────

// What a row's `arg` names, for the kinds that have a table of things to do. R_ACTION
// (kActionDo): opens Keys and buttons, asks to reset, opens More options, opens the console,
// opens More options on What's new's To try row.
enum { A_KEYS,
       A_RESET,
       A_EXP,
       A_CONSOLE,
       A_TRY,
       A_COUNT };
// R_GAME (kGameDo).
enum { M_RESUME,
       M_NEW,
       M_LOAD,
       M_SAVE,
       M_OPTIONS,
       M_QUIT,
       M_COUNT };

extern Page g_menuPages[P_COUNT]; // bindings.cpp and OPTIONS_MORE.CPP fill theirs in as the menu starts
extern const Page kMenuGamePages[3];
// "Preset: Improved, changed", in that language (0 English, as `state` has it).
const char *Menu_FormatPresetRow(char *buf, size_t n, int preset, bool changed, int lang);
extern const char *kMenuVersion;
extern const char *kMenuVersionString;
extern const char *kMenuCommit;

// ───────────────────────────── OPTIONS_MENU.CPP: the loop ─────────────────────────────

// Where the player is: one stack of pages, each with the row its cursor is on.
struct Place {
    int page;
    int row;
};
extern Place g_menuStack[8];
extern int g_menuDepth;
Place &Menu_Top();
const PageHooks *Menu_TopHooks();
const Row *Menu_CursorRow();
void Menu_Push(int page);
int Menu_OpeningRow(int page); // the row Push puts the cursor on
void Menu_CursorToPage(int page, int row);
void Menu_PutCursorOn(RowType type, int arg);
void Menu_Activate(const Row &r);
void Menu_OpenGameMenu();
bool Menu_BackShown(); // the corner Back is offered: a pointer is in use and Esc goes somewhere
// The legend: only the keys the row under the cursor takes, as its kind and its page say.
void Menu_LegendFor(const Row *r, const char **keys, MenuText *words, int *n);
bool Menu_Closed(); // the game, or the screen after Quit, is up in the menu's place

// A row as its kind and its page have it.
const RowKind &Menu_KindOf(const Row &r);
// In that language: 0 English, as `state` and the trace name it; Ui_Lang() as drawn.
const char *Menu_RowLabel(const Row &r, int lang);
bool Menu_RowActive(const Row &r);
const char *Menu_PresetRowLabel(char *buf, size_t n, int lang);
const int *Menu_ShownRows(int page, int *count); // good until the page is asked for again
int Menu_Position(int page, int row);

// The question that is up, and its cursor (OPTIONS_PARTS.H Question).
extern const Question *g_menuAsking;
extern int g_menuAnswer;              // 0 No, the safe answer, where it starts; 1 Yes
bool Menu_AskingAboutSave(int *save); // the delete or save-over question is up, and the save it is about
bool Menu_Naming();                   // a new save's name is being typed, in New save's row
bool Menu_NameEmpty();                // nothing typed yet: the row asks for a name
void Menu_NameKeys();                 // a frame of it
void Menu_StopNaming();

// The first shown row drawn. The loop starts it again on a new page; the view moves it to
// keep the cursor in sight and for the wheel and the scroll bar (OPTIONS_DRAW.CPP writes it).
extern int g_menuScroll;
extern int g_menuWheelView; // notches turned this frame, for a page that scrolls (Menu_WheelView)
extern int g_menuScrollTo;  // the first line the scroll bar asked for this frame; -1 none

// The pointer's targets, as the view lays them out each frame (Menu_Point).
typedef MenuPoint PointTarget;
enum { POINT_MAX = 96 };
extern PointTarget g_menuPoints[POINT_MAX];
extern int g_menuPointCount;    // the view starts it again each frame (OPTIONS_DRAW.CPP writes it)
extern ScrollBarInfo g_menuBar; // the last draw's scroll bar (OPTIONS_DRAW.CPP writes it)

enum { CON_CLOSED,
       CON_FULL,
       CON_READONLY };
extern int g_menuConsole;
extern MenuVoice g_menuVoice;
void Menu_UpdateVoice();
extern char g_menuToast[128];
extern U32 g_menuToastUntil;
void Menu_ToastF(const char *fmt, const char *a, int v);
extern bool g_menuQuit; // Esc on the Quit screen: the prototype ends (a fullscreen window has no close box)

// ───────────────────────────── OPTIONS_DRAW.CPP: the view ─────────────────────────────

// What was drawn last frame, for `state` and the tests.
enum { DRAWN_MAX = 40 }; // the most rows a frame draws: a full wide screen is under 30
extern DrawnRow g_menuDrawn[DRAWN_MAX];
extern int g_menuDrawnCount;
struct HelpBox {
    bool shown;
    int x0, y0, x1, y1;
    const char *kind; // band, help-line, dialogue
};
extern HelpBox g_menuHelpBox;
// The box the legend's chips and words took, and the 8x8 font's scale.
struct LegendBox {
    bool shown;
    int x0, y0, x1, y1, scale;
};
extern LegendBox g_menuLegendBox;
struct BackBox {
    bool shown;
    S32 x0, y0, x1, y1;
};
extern BackBox g_menuBackBox;
extern char g_menuLegend[128];
extern char g_menuPageMark[8];
extern int g_menuVoiceLines, g_menuVoiceNeeded, g_menuVoiceMax, g_menuVoiceWidth;
extern S32 g_menuConsoleBottom; // the line under the console, for `state`
// The loop's one question about room: does this line fit the voice it would be said in?
// (It says a row's short help where the help would not.)
bool Menu_VoiceFits(const char *text, const Row *r);

// ───────────────────────────── menu_state.cpp: the switches ─────────────────────────────

extern int g_menuSwOverlay;
extern int g_menuSwWhole;
extern int g_menuSwPropscale;
extern int g_menuSwZsub;
extern int g_menuSwVideologo;
extern int g_menuSwOpening; // Resume game's opening: the logo first, then the picture
void Menu_ReplayOpening();
extern int g_menuSwLogosub;
extern int g_menuSwLogocc;
extern int g_menuSwLegendfit;
extern int g_menuSwGreencurrent;
extern int g_menuSwLonghelp;
extern int g_menuSwWhatsnew; // whats_new.cpp owns it
int Menu_LastPointer();      // the pointer used last, or the one a test fixed
