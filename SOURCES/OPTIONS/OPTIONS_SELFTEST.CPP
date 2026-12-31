// The new menu's self test: opens every page, puts the cursor on every row and holds what was drawn
// to the layout's rules, then presses the keys and checks that they go where they say
// (docs/plan/MENU_PLAN.md, Testing, points 5 and 6). It came over from the menu prototype's
// self test; its UX notes have the rules and why.
//
// It reads the draw record (Menu_Record, Ui_ChipBoxes, MoreOptions_Table) and the page tables, so a
// row or a page added later is walked without a change here. Nothing it draws is presented.
// Console `menu_selftest` arms it (Options_RegisterSelftest). Every problem is a line in the log.
//
//   layout  every page, row and value in the six Text languages and both fonts, at the screen's size
//   keys    Enter and Esc from the hub down, every setting stepped away and back, and keys another
//           action has asked for in every place of Keys and buttons, all of that page by a pad's
//           buttons alone, and every value of More options
//   pointer the same by the mouse alone, then by a finger: every row, arrow, slider, chip, answer,
//           scroll bar and way back
//
// A value is changed through the menu, so for real, and put back. The player's lba2.cfg is written
// before the test and not again that run (ConfigFile_KeepAsItIs): a value that only a flag gave, say,
// would otherwise be saved as the player's. The rows that change the screen, the renderer or the
// voices' files are left alone.
#include "OPTIONS.H"
#include "OPTIONS_ANSWER.H"
#include "OPTIONS_BINDINGS.H"
#include "OPTIONS_INTERNAL.H"
#include "OPTIONS_HOST.H"
#include "OPTIONS_MORE.H"
#include "OPTIONS_SETTINGS.H"
#include "OPTIONS_LANG.H"
#include "OPTIONS_PADICONS.H"
#include "OPTIONS_PIECES.H"
#include "OPTIONS_TRACE.H"
#include "../BINDINGS_EDIT.H"
#include "../CONFIG_FILE.H" /* ConfigFile_KeepAsItIs */
#include "../INPUT_BINDINGS.H"
#include "../UI_CANVAS.H"

#include "../CONSOLE/CONSOLE.H"
#include "../CONTROL.H" /* Control_KeyHold */

#include <SVGA/CLIP.H>
#include <SVGA/SCREEN.H>
#include <SYSTEM/KEYBOARD_KEYS.H>
#include <SYSTEM/LOG.H>

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// ───────────────────────────── Problems ─────────────────────────────

enum { TEST_NONE,
       TEST_LAYOUT,
       TEST_KEYS,
       TEST_POINTER };
static const char *const kTests[] = {"", "layout", "keys", "pointer"};
static int s_armed = TEST_NONE;
static int s_checks, s_problems;

// The same line again (a row drawn while the cursor is on another) is said once.
enum { SAID_MAX = 256 };
static U32 s_said[SAID_MAX];
static int s_saidCount;

static bool SaidBefore(const char *line) {
    U32 h = 2166136261u;
    for (; *line; line++)
        h = (h ^ (U8)*line) * 16777619u;
    for (int i = 0; i < s_saidCount; i++)
        if (s_said[i] == h)
            return true;
    if (s_saidCount < SAID_MAX)
        s_said[s_saidCount++] = h;
    return false;
}

static void Problem(const char *fmt, ...) {
    char what[384], line[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(what, sizeof what, fmt, ap);
    va_end(ap);
    snprintf(line, sizeof line, "[%s] %s, %s: %s", g_menuDepth ? MenuText_En(g_menuPages[Menu_TopPage()].name) : "-",
             MenuText_En(MenuSettings_Def(S_TEXT_LANG).names[Ui_Lang()]), MenuSettings_Value(S_FONT) ? "Zilla" : "game font",
             what);
    if (SaidBefore(line))
        return;
    s_problems++;
    if (s_saidCount < SAID_MAX) // past it, only counted
        Log_Info("menu_selftest: problem %s", line);
}

static int Max(int a, int b) { return a > b ? a : b; }
static bool IsPane(const DrawnRow &r, const char *pane) { return !strcmp(r.pane, pane); }
static bool Centred(const DrawnRow &r) { return IsPane(r, "column") || IsPane(r, "confirm") || IsPane(r, "picture"); }

// ───────────────────────────── The rules ─────────────────────────────

// Long help pages, so its length is no problem (decided 2026-12-05), up to two windows: a third is
// a text to shorten. Past the most lines the voice wraps it is cut off.
static void CheckHelp() {
    S32 page, pages;
    MenuVoice_LastPage(&page, &pages);
    if (g_menuVoiceNeeded >= VOICE_MAX_LINES)
        Problem("help cut off (%d lines or more): '%s'", g_menuVoiceNeeded, g_menuVoice.text);
    if (g_menuVoiceNeeded && pages > 2)
        Problem("help in %d windows: '%s'", (int)pages, g_menuVoice.text);
}

static void CheckLegend(S32 W, S32 H) {
    // A value Enter also steps names Enter beside the arrows; one it leaves does not.
    bool isValue;
    const bool steps = Menu_CursorEnterSteps(&isValue);
    if (isValue && g_menuLegend[0] && (strstr(g_menuLegend, "[<>/") != NULL) != steps)
        Problem("legend %s Enter on a value Enter %s: '%s'", steps ? "leaves out" : "names", steps ? "steps" : "leaves",
                g_menuLegend);
    const LegendBox &l = g_menuLegendBox;
    const HelpBox &h = g_menuHelpBox;
    if (!l.shown)
        return;
    if (h.shown && (l.x0 < h.x0 + 2 || l.y0 < h.y0 + 2 || l.x1 > h.x1 - 2 || l.y1 > h.y1 - 2))
        Problem("legend: out of the %s by %d px: '%s'", h.kind,
                Max(Max(h.x0 + 2 - l.x0, h.y0 + 2 - l.y0), Max(l.x1 - (h.x1 - 2), l.y1 - (h.y1 - 2))), g_menuLegend);
    if (l.x0 < 0 || l.y0 < 0 || l.x1 >= W || l.y1 >= H)
        Problem("legend: off the screen: '%s'", g_menuLegend);
}

// A one-letter legend chip is square, and a name fits its chip and sits in its middle, read from
// the pixels, where the canvas is the screen's own.
static void CheckChips(S32 W, S32 H) {
    const ChipBox *boxes;
    const int n = Ui_ChipBoxes(&boxes);
    for (int i = 0; i < n; i++) {
        const ChipBox &c = boxes[i];
        if (c.cut)
            Problem("key name cut in its chip: '%s'", c.key);
        if (c.legend && PadIcons_Width(c.key, 1, c.pad) == 8 && c.x1 - c.x0 != c.y1 - c.y0)
            Problem("chip '%s' not square: %dx%d", c.key, (int)(c.x1 - c.x0 + 1), (int)(c.y1 - c.y0 + 1));
        if (!Canvas_Plain() || c.pad || !c.plain || c.cut || !c.key[0] || c.x0 < 0 || c.y0 < 0 || c.x1 >= W || c.y1 >= H)
            continue;
        S32 x0 = W, y0 = H, x1 = -1, y1 = -1;
        for (S32 y = c.y0 + 1; y < c.y1; y++)
            for (S32 x = c.x0 + 1; x < c.x1; x++) {
                const U8 p = ((const U8 *)Log)[TabOffLine[y] + x];
                if (p != INK_CONFIG_MENU && !Ui_IsRoleInk(p))
                    continue;
                x0 = x < x0 ? x : x0, x1 = x > x1 ? x : x1;
                y0 = y < y0 ? y : y0, y1 = y > y1 ? y : y1;
            }
        if (x1 < 0)
            continue; // covered: a question over the page
        const int left = x0 - c.x0, right = c.x1 - x1, top = y0 - c.y0, bottom = c.y1 - y1;
        if (abs(left - right) > 1)
            Problem("chip '%s' off centre: %d px left of its letters, %d right", c.key, left, right);
        // For names as tall as a capital: the others keep the capitals' baseline.
        if (y1 - y0 + 1 == 7 * c.scale && abs(top - bottom) > 1)
            Problem("chip '%s' off centre: %d px above its letters, %d below", c.key, top, bottom);
    }
}

// Exactly one row, chip or table line is lit, or none while the mouse is on the corner Back.
static void CheckOneCursor(const MoreOptionsTable *table) {
    int cursors = 0, things = g_menuDrawnCount + (table ? table->count : 0);
    for (int i = 0; i < g_menuDrawnCount; i++)
        cursors += !strcmp(g_menuDrawn[i].fill, "cursor");
    const ChipBox *boxes;
    const int n = Ui_ChipBoxes(&boxes);
    for (int i = 0; i < n; i++)
        cursors += !boxes[i].legend && !boxes[i].plain;
    for (int i = 0; table && i < table->count; i++)
        cursors += table->lines[i].cursor;
    if (things && cursors != (Menu_CursorLit() ? 1 : 0))
        Problem("%d cursors on the screen", cursors);
}

// Where a row's text must end: on Keys and buttons before the first chip, else the row's edge.
static int TextRoom(const DrawnRow &r) {
    int room = r.x1;
    const ChipBox *boxes;
    const int n = IsPane(r, "keys") ? Ui_ChipBoxes(&boxes) : 0;
    for (int i = 0; i < n; i++)
        if (!boxes[i].legend && boxes[i].y0 >= r.y0 && boxes[i].y1 <= r.y1 && boxes[i].x0 <= room)
            room = boxes[i].x0 - 1;
    return room;
}

// The swap question's answer with a key's name in it: "Yes, Jetpack gets Num minus".
static bool NamesKey(const DrawnRow &r) {
    return Menu_Asking() && (strstr(r.label, " gets ") || strstr(r.label, " keeps "));
}

static void CheckRow(const DrawnRow &r, S32 W, S32 H, bool wide) {
    const HelpBox &h = g_menuHelpBox;
    if (r.y1 >= H || r.x1 >= W || r.x0 < 0 || r.y0 < 0)
        Problem("row off the canvas: '%s' [%d, %d, %d, %d]", r.label, r.x0, r.y0, r.x1, r.y1);
    if (h.shown && r.y1 >= h.y0 && r.y0 <= h.y1 && r.x1 >= h.x0 && r.x0 <= h.x1)
        Problem("row overlaps the %s by %d px: '%s'", h.kind, r.y1 - h.y0 + 1, r.label);
    // The text slides when it is too wide, as 1997's did. That is for what a player typed, and for a
    // developer's build's version on the Console row, and for a key's name in the swap question's
    // answer: a text of the menu's own fits.
    if (r.textRight > TextRoom(r) && Menu_TopPage() != P_LOAD && Menu_TopPage() != P_SAVE &&
        !strstr(r.value, kMenuVersion) && !NamesKey(r))
        Problem("text spills %d px: '%s' '%s'", r.textRight - TextRoom(r), r.label, r.value);
    if (r.setting && !r.value[0])
        Problem("value: setting '%s' shows no value", r.label);
    if (!strncmp(r.label, "Return to ", 10))
        Problem("return: '%s' is shown, and Esc goes back", r.label);
    if (wide && (r.x0 < WIDE_INSET_X || r.y0 < WIDE_INSET_Y || r.x1 > W - 1 - WIDE_INSET_X || r.y1 > H - 1 - WIDE_INSET_Y))
        Problem("margin: '%s' [%d, %d, %d, %d] in the margin", r.label, r.x0, r.y0, r.x1, r.y1);
    if (wide && r.valueRight > 0 && r.valueRight != r.x1 - VALUE_INSET)
        Problem("trailing: '%s' ends at x %d, not %d", r.label, r.valueRight, r.x1 - VALUE_INSET);
}

// A pane's rows share their edges, start a pitch apart and are as tall as a row. The last is
// further from the help than rows are from each other.
static void CheckPanes(bool wide) {
    const HelpBox &h = g_menuHelpBox;
    for (int i = 0; i < g_menuDrawnCount; i++) {
        const DrawnRow &r = g_menuDrawn[i];
        if (IsPane(r, "title") || IsPane(r, "picture"))
            continue;
        if (wide && !Centred(r) && r.textLeft != r.x0 + ROW_TEXT_INSET)
            Problem("edge: '%s' starts at x %d, not %d", r.label, r.textLeft, r.x0 + ROW_TEXT_INSET);
        if (r.y1 - r.y0 != ROW_H)
            Problem("pitch: '%s' is %d tall, not %d", r.label, r.y1 - r.y0, (int)ROW_H);
        const int gap = h.y0 - r.y1 - 1;
        if (h.shown && gap >= 0 && gap <= ROW_PITCH - ROW_H - 1)
            Problem("proximity: %d px between '%s' and the %s, rows are %d apart", gap, r.label, h.kind,
                    ROW_PITCH - ROW_H - 1);
        int j = i - 1; // the pane's row above
        while (j >= 0 && !IsPane(g_menuDrawn[j], r.pane))
            j--;
        if (j < 0)
            continue;
        const DrawnRow &a = g_menuDrawn[j];
        if (r.x0 != a.x0 || r.x1 != a.x1)
            Problem("edge: '%s' at x %d..%d, the row above at %d..%d", r.label, r.x0, r.x1, a.x0, a.x1);
        if (r.y0 - a.y0 != ROW_PITCH)
            Problem("pitch: '%s' starts %d below the row above, not %d", r.label, r.y0 - a.y0, (int)ROW_PITCH);
    }
}

// More options' table: clear of the canvas's edge and the help, its lines on one strip, the names
// on one edge, the values on another and clear of the names, above the status line, which fits.
static void CheckTable(const MoreOptionsTable &t, S32 W, S32 H, bool wide) {
    const HelpBox &h = g_menuHelpBox;
    const int s = t.scale;
    if (t.y1 >= H || t.x1 >= W || t.x0 < 0)
        Problem("table off the canvas: [%d, %d, %d, %d]", t.x0, t.y0, t.x1, t.y1);
    if (wide && (t.x0 < WIDE_INSET_X || t.y0 < WIDE_INSET_Y || t.x1 > W - 1 - WIDE_INSET_X || t.y1 > H - 1 - WIDE_INSET_Y))
        Problem("margin: the table [%d, %d, %d, %d] in the margin", t.x0, t.y0, t.x1, t.y1);
    if (h.shown && h.y0 - t.y1 - 1 <= ROW_PITCH - ROW_H - 1)
        Problem("proximity: %d px between the table and the %s", h.y0 - t.y1 - 1, h.kind);
    if (t.rowHelpCut)
        Problem("table: row help cut off: '%s'", t.rowHelp);
    if (t.statusRight > t.x1 - 24)
        Problem("table: the status line ends at x %d, past %d: '%s'", t.statusRight, t.x1 - 24, t.status);
    for (int i = 0; i < t.count; i++) {
        const MoreOptionsLine &l = t.lines[i];
        if (l.x0 != t.x0 + 8 || l.x1 != t.x1 - 8 || l.textLeft != t.x0 + 16)
            Problem("edge: '%s' at x %d..%d, its text from %d", l.text, l.x0, l.x1, l.textLeft);
        if (l.y0 <= t.y0 || l.y1 >= t.statusTop)
            Problem("table: '%s' [%d..%d] outside the panel's lines", l.text, l.y0, l.y1);
        if (l.y1 - l.y0 != 10 * s - 1 || (i && l.y0 - t.lines[i - 1].y0 != 10 * s))
            Problem("pitch: '%s' at y %d..%d, lines are %d apart", l.text, l.y0, l.y1, 10 * s);
        if (l.head)
            continue;
        const int edge = l.cursor ? t.x1 - 24 : t.valueEdge;
        if (l.valueRight != edge)
            Problem("trailing: '%s' ends at x %d, not %d", l.text, l.valueRight, edge);
        if (l.textRight + 8 * s >= l.valueLeft)
            Problem("text spills %d px: '%s' '%s'", l.textRight + 8 * s - l.valueLeft + 1, l.text, l.value);
        if (l.cursor && l.first && !(i && t.lines[i - 1].head))
            Problem("table: '%s' is first in its group, and its group's head is not shown", l.text);
    }
}

// What the pointer takes is on the canvas, each key the legend names is there to click but the
// arrows and the few LegendKeyOf leaves out (OPTIONS_DRAW.CPP),
// and the corner Back is clear of the rest.
static void CheckPoints(S32 W, S32 H) {
    const MenuPoint *pts;
    const int n = Menu_Points(&pts);
    const ChipBox *boxes;
    const int chips = Ui_ChipBoxes(&boxes);
    int spared = strstr(g_menuLegend, "] Load") || strstr(g_menuLegend, "] Save") || (Menu_TopPage() == P_MORE && strstr(g_menuLegend, "] Default"));
    for (int c = 0; c < chips; c++) {
        bool taken = !boxes[c].legend || boxes[c].key[0] == '\x11' || boxes[c].key[0] == '\x18';
        for (int i = 0; !taken && i < n; i++)
            taken = pts[i].kind == POINT_KEY && pts[i].x0 <= boxes[c].x0 && pts[i].x1 >= boxes[c].x1 &&
                    pts[i].y0 <= boxes[c].y1 && pts[i].y1 >= boxes[c].y0;
        if (!taken && spared-- <= 0)
            Problem("pointer: '%s' takes no click in the legend: '%s'", boxes[c].key, g_menuLegend);
    }
    const BackBox &b = g_menuBackBox;
    for (int i = 0; i < n; i++) {
        const MenuPoint &p = pts[i];
        if (p.x0 < 0 || p.y0 < 0 || p.x1 >= W || p.y1 >= H || p.x0 > p.x1 || p.y0 > p.y1)
            Problem("pointer: a target off the canvas: [%d, %d, %d, %d]", (int)p.x0, (int)p.y0, (int)p.x1, (int)p.y1);
        if (b.shown && !(p.kind == POINT_KEY && p.b == POINT_KEY_BACK) && p.x0 <= b.x1 && p.x1 >= b.x0 && p.y0 <= b.y1 &&
            p.y1 >= b.y0)
            Problem("back: the corner Back is over a target at [%d, %d, %d, %d]", (int)p.x0, (int)p.y0, (int)p.x1, (int)p.y1);
    }
}

// The save picture is clear of the title and the rows.
static void CheckPicture() {
    for (int i = 0; i < g_menuDrawnCount; i++) {
        const DrawnRow &p = g_menuDrawn[i];
        for (int j = 0; IsPane(p, "picture") && j < g_menuDrawnCount; j++) {
            const DrawnRow &r = g_menuDrawn[j];
            if (j != i && r.x0 <= p.x1 && r.x1 >= p.x0 && r.y0 <= p.y1 && r.y1 >= p.y0)
                Problem("picture: at y %d..%d, over '%s' at y %d..%d", p.y0, p.y1, r.label, r.y0, r.y1);
        }
    }
}

// Keys and buttons' heads: each over its chips and no wider, the device's on the names' edge, in the
// first row (wide) or nearer the rows than the title (the one column), and clear of each other.
static void CheckHeads(bool wide) {
    if (Menu_Asking() || Menu_TopPage() < P_KEY_GROUP || Menu_TopPage() >= P_KEY_GROUP + KEY_GROUPS)
        return;
    const KeyHead *heads;
    const int n = MenuBindings_Heads(&heads);
    if (n != (wide ? 2 : 3)) {
        Problem("head: %d drawn", n);
        return;
    }
    const DrawnRow *title = NULL, *row = NULL; // the first row
    for (int i = 0; i < g_menuDrawnCount; i++) {
        if (IsPane(g_menuDrawn[i], "title"))
            title = &g_menuDrawn[i];
        else if (IsPane(g_menuDrawn[i], "keys") && !row)
            row = &g_menuDrawn[i];
    }
    if (!title || !row) {
        Problem("head: no title or no row under it");
        return;
    }
    const ChipBox *boxes, *chips[2] = {NULL, NULL};
    const int count = Ui_ChipBoxes(&boxes);
    for (int i = 0, k = 0; i < count && k < 2; i++) // the first row's, left to right
        if (!boxes[i].legend)
            chips[k++] = &boxes[i];
    for (int i = 0; i < n; i++) {
        const KeyHead &h = heads[i];
        for (int j = 0; j < i; j++)
            if (h.x0 <= heads[j].x1 && h.x1 >= heads[j].x0)
                Problem("head: '%s' runs into '%s'", h.text, heads[j].text);
        if (i == 2 && h.x0 != row->x0 + ROW_TEXT_INSET)
            Problem("head: '%s' starts at x %d, the names at %d", h.text, (int)h.x0, row->x0 + ROW_TEXT_INSET);
        if (i < 2 && (!chips[i] || h.x0 != chips[i]->x0 || h.x1 > chips[i]->x1 || h.y1 >= chips[i]->y0))
            Problem("head: '%s' at x %d..%d is not over its chip", h.text, (int)h.x0, (int)h.x1);
        if (wide && (h.y0 <= row->y0 || h.y1 >= row->y1 || h.x0 <= row->textRight))
            Problem("head: '%s' is out of the first row's room", h.text);
        if (!wide && (h.y1 >= row->y0 || row->y0 - h.y1 >= h.y0 - title->y1))
            Problem("head: '%s' is %d px over the rows and %d under the title", h.text, (int)(row->y0 - h.y1 - 1),
                    (int)(h.y0 - title->y1 - 1));
    }
}

static void Look() {
    Menu_UpdateVoice();
    Menu_Draw();
    s_checks++;
    const S32 W = (S32)Host_LogicalW(), H = (S32)Host_LogicalH();
    const bool wide = Menu_Wide();
    MoreOptionsTable table;
    const bool hasTable = MoreOptions_Table(&table);
    // A clip left on hides what is drawn after it.
    if (ClipXMin != 0 || ClipYMin != 0 || ClipXMax != (S32)ModeDesiredX - 1 || ClipYMax != (S32)ModeDesiredY - 1)
        Problem("clip left on after the frame: [%d, %d, %d, %d]", (int)ClipXMin, (int)ClipYMin, (int)ClipXMax, (int)ClipYMax);
    CheckHelp();
    CheckLegend(W, H);
    CheckChips(W, H);
    CheckOneCursor(hasTable ? &table : NULL);
    for (int i = 0; i < g_menuDrawnCount; i++)
        CheckRow(g_menuDrawn[i], W, H, wide);
    CheckPanes(wide);
    CheckPicture();
    CheckPoints(W, H);
    CheckHeads(wide);
    if (hasTable)
        CheckTable(table, W, H, wide);
}

// ───────────────────────────── The walks ─────────────────────────────

static void Press(UiKey k) {
    Host_PressNow(k);
    Menu_Update();
    Host_Unpress(k);
    s_checks++;
}

static const char *CursorName() {
    const Row *r = Menu_CursorRow();
    return r ? Menu_RowLabel(*r, 0) : "-";
}

// The rows the cursor can be on.
static int Selectables() {
    int n, heads = 0;
    const int *shown = Menu_ShownRows(Menu_TopPage(), &n);
    for (int i = 0; i < n; i++)
        heads += g_menuPages[Menu_TopPage()].rows[shown[i]].type == R_HEADING;
    return n - heads;
}

// Rows whose values are not stepped: the screen, the renderer and the voices are files and
// windows, and the test's own loop has the language and the font. A camera speed whose two axes
// differ (0, Custom) would not come back.
static bool LeftAlone(int s) {
    if ((s == S_MOUSE_SPEED || s == S_STICK_SPEED) && MenuSettings_Value(s) == 0)
        return true;
    return s == S_RESOLUTION || s == S_RENDERER || s == S_FULLSCREEN || s == S_VOICE_LANG;
}

static void PutBack(int s, int value) {
    if (MenuSettings_Value(s) != value && !MenuSettings_Put(s, value))
        Problem("setting %s was not put back to %d", MenuSettings_Def(s).id, value);
}

// Every value the row's setting has, drawn.
static void LookAtValues() {
    const Row *r = Menu_CursorRow();
    if (!r || r->type != R_SETTING || !Menu_RowActive(*r) || LeftAlone(r->arg) || r->arg == S_TEXT_LANG ||
        r->arg == S_FONT || r->arg == S_BACKGROUND)
        return;
    const int s = r->arg, was = MenuSettings_Value(s), max = MenuSettings_Def(s).max;
    if (MenuSettings_Def(s).kind == K_SLIDER) { // its ends
        if (MenuSettings_Put(s, 0))
            Look();
        if (MenuSettings_Put(s, max))
            Look();
    } else {
        for (int v = 0; v <= max; v++)
            if (MenuSettings_Put(s, v)) // a value may not be a player's to choose (Fix retail bugs' Custom)
                Look();
    }
    PutBack(s, was);
}

// Down from where the page opens until it comes round, a look at each row, its other help and values.
static void WalkRows(bool values) {
    const int page = Menu_TopPage(), first = Menu_TopRow(), rows = Selectables();
    int seen = 0;
    Options_HostPoint(0, 0, false, false); // with the corner Back there
    Options_HostPoint(1, 0, false, false);
    Look();
    Options_HostNoPointer();
    do {
        Look();
        S32 at, pages;
        MenuVoice_LastPage(&at, &pages);
        for (S32 w = 1; w < pages; w++) {
            Press(KEY_MORE);
            Look();
        }
        if (values)
            LookAtValues();
        Press(KEY_DOWN);
        seen++;
    } while (Menu_TopPage() == page && Menu_TopRow() != first && seen <= rows);
    if (seen != rows)
        Problem("reach: Down came to %d rows of %d", seen, rows);
}

// Del asks before it resets or deletes. Both answers are looked at, and Esc is No.
static void WalkQuestion() {
    Press(KEY_DEL);
    if (!Menu_Asking()) {
        Problem("Del on '%s' asked nothing", CursorName());
        return;
    }
    Look();
    Press(KEY_DOWN);
    Look();
    Press(KEY_ESC);
    if (Menu_Asking())
        Problem("Esc left the question up");
}

static void WalkKeyPages() {
    for (int device = 0; device < 2; device++) {
        Menu_OpenAlone(P_KEYS);
        // The page opens on the device used last, and a group keeps it: Tab shows the other.
        for (int g = 0; g < KEY_GROUPS; g++) {
            Menu_Push(P_KEY_GROUP + g);
            if (device)
                Press(KEY_TAB);
            WalkRows(false);
            Press(KEY_RIGHT);
            WalkRows(false); // the second chip
            Press(KEY_ENTER);
            Look(); // the wait for a key, or a key that is fixed
            Press(KEY_ESC);
            if (device)
                Press(KEY_TAB);
            if (Menu_TopPage() != P_KEYS)
                Press(KEY_ESC);
            if (Menu_TopPage() != P_KEYS) {
                Problem("Esc did not leave the group");
                return;
            }
        }
        if (device)
            Press(KEY_TAB);
        WalkRows(false);
        WalkQuestion();
    }
}

static void WalkLayout() {
    static const int kPages[] = {P_HUB, P_LANG, P_DISPLAY, P_SOUND, P_CONTROLS, P_ADVANCED, P_MORE, P_MAIN};
    for (size_t i = 0; i < sizeof kPages / sizeof kPages[0]; i++) {
        Menu_OpenAlone(kPages[i]);
        WalkRows(true);
    }
    // The camera rows come, go and dim with the two cameras.
    const int out = MenuSettings_Value(S_CAM_OUT), in = MenuSettings_Value(S_CAM_IN);
    for (int c = 0; c < 4; c++) {
        MenuSettings_Put(S_CAM_OUT, c & 1);
        MenuSettings_Put(S_CAM_IN, c >> 1);
        Menu_OpenAlone(P_CONTROLS);
        WalkRows(c == 3); // with both, every row that can be changed is there
    }
    PutBack(S_CAM_OUT, out);
    PutBack(S_CAM_IN, in);
    WalkKeyPages();
    Options_GameReadSaves();
    if (Game_HaveSaves()) {
        Menu_OpenAlone(P_LOAD);
        WalkRows(false);
        Press(KEY_HOME);
        if (Game_SaveCount()) // the autosave is never deleted
            WalkQuestion();
    }
    Menu_OpenAlone(P_SAVE);
    WalkRows(false);
}

// A setting's row: Right changes it, Left gives it back (or the other way round at a slider's
// end), Enter steps it when the legend says so, a choice goes round, and the row shows it.
static void WalkSetting(const Row &r) {
    const int s = r.arg, was = MenuSettings_Value(s);
    const char *id = MenuSettings_Def(s).id;
    if (!Menu_RowActive(r)) {
        Press(KEY_RIGHT);
        Press(KEY_ENTER);
        if (MenuSettings_Value(s) != was)
            Problem("dimmed %s took a key", id);
        return;
    }
    if (LeftAlone(s) || s == S_FIXBUGS) // Right from Custom does not come back to it
        return;
    if (s == S_SUBTITLES && !Options_GameSpeaks()) // the text is the dialogue then, and stays on
        return;
    char before[sizeof g_menuDrawn[0].label + sizeof g_menuDrawn[0].value] = "", after[sizeof before] = "";
    // A slider steps by 8 and stops at its ends.
    const bool atEnd = MenuSettings_Def(s).kind == K_SLIDER && was > MenuSettings_Def(s).max - 8;
    const UiKey away = atEnd ? KEY_LEFT : KEY_RIGHT, back = atEnd ? KEY_RIGHT : KEY_LEFT;
    for (int pass = 0; pass < 2; pass++) {
        Look();
        for (int i = 0; i < g_menuDrawnCount; i++)
            if (!strcmp(g_menuDrawn[i].fill, "cursor"))
                snprintf(pass ? after : before, sizeof before, "%s%s", g_menuDrawn[i].label, g_menuDrawn[i].value);
        if (!pass)
            Press(away);
    }
    if (MenuSettings_Value(s) == was)
        Problem("%s: a step did not change it from %d", id, was);
    else if (!strcmp(before, after))
        Problem("%s: changed, and its row still shows '%s'", id, after);
    Press(back);
    if (MenuSettings_Value(s) != was)
        Problem("%s: a step away and back gave %d, not %d", id, MenuSettings_Value(s), was);
    bool isValue;
    if (Menu_CursorEnterSteps(&isValue)) {
        int steps = 0;
        do {
            Press(KEY_ENTER);
            steps++;
        } while (MenuSettings_Value(s) != was && steps <= MenuSettings_Def(s).max + 1);
        if (steps < 2 || MenuSettings_Value(s) != was)
            Problem("%s: Enter %d times came to %d, from %d", id, steps, MenuSettings_Value(s), was);
    }
    PutBack(s, was);
}

// The top page's rows, and what Enter opens from them, down to the last page. *reached: a bit a page.
static void WalkDown(U32 *reached) {
    const int page = Menu_TopPage(), depth = g_menuDepth, rows = Selectables();
    *reached |= 1u << page;
    for (int i = 0; i < rows; i++) {
        const Row r = *Menu_CursorRow();
        const int at = Menu_TopRow();
        if (r.type == R_SETTING) {
            WalkSetting(r);
        } else if (r.type == R_CATEGORY || (r.type == R_ACTION && (r.arg == A_KEYS || r.arg == A_EXP))) {
            Press(KEY_ENTER);
            Look();
            if (g_menuDepth != depth + 1) {
                Problem("Enter on '%s' opened nothing", CursorName());
            } else {
                if (r.type == R_CATEGORY && Menu_TopPage() != r.arg)
                    Problem("Enter opened page %d, not its row's %d", Menu_TopPage(), r.arg);
                WalkDown(reached);
                Press(KEY_ESC);
            }
            if (g_menuDepth != depth || Menu_TopPage() != page || Menu_TopRow() != at) {
                Problem("esc: not back on the row Enter was pressed on");
                return;
            }
        }
        Press(KEY_DOWN);
    }
    // Up is Down's way back.
    const int first = Menu_TopRow();
    Press(KEY_DOWN);
    Press(KEY_UP);
    if (Menu_TopRow() != first)
        Problem("Down then Up moved the cursor");
}

static void WalkKeys() {
    U32 reached = 0;
    const int out = MenuSettings_Value(S_CAM_OUT), in = MenuSettings_Value(S_CAM_IN);
    // As it is, then with the cameras the mouse and stick rows need.
    for (int pass = 0; pass < 2; pass++) {
        if (pass)
            MenuSettings_Put(S_CAM_OUT, 1), MenuSettings_Put(S_CAM_IN, 1);
        Menu_OpenAlone(P_HUB);
        WalkDown(&reached);
    }
    PutBack(S_CAM_OUT, out);
    PutBack(S_CAM_IN, in);
    for (int p = 0; p < P_COUNT; p++) {
        if (g_menuPages[p].count && p < P_MAIN && !(reached & 1u << p))
            Problem("reach: no keys from the hub lead to '%s'", MenuText_En(g_menuPages[p].name));
    }
    Press(KEY_ESC);
    if (!Menu_Closed())
        Problem("esc: Esc on the hub did not close Options");
}

// ───────────────────────────── A key another action has ─────────────────────────────

// Both devices' keys as they were.
struct KeyTables {
    T_DEF_KEY keys[MAX_INPUT_SLOTS], pad[MAX_INPUT_SLOTS];
};
static void KeepKeys(KeyTables *t) {
    memcpy(t->keys, DefKeys, sizeof t->keys);
    memcpy(t->pad, GamepadKeys, sizeof t->pad);
}
static void GiveKeysBack(const KeyTables &t) {
    memcpy(DefKeys, t.keys, sizeof t.keys);
    memcpy(GamepadKeys, t.pad, sizeof t.pad);
    InitInput();
}
static bool SameKeys(const KeyTables &t) {
    return !memcmp(DefKeys, t.keys, sizeof t.keys) && !memcmp(GamepadKeys, t.pad, sizeof t.pad);
}

// A cell of the binding tables: one of an action's two keys, or buttons.
struct Cell {
    int device, slot, chip;
};
static U32 KeyIn(const Cell &c) { return BindEdit_Get(c.device, c.slot, c.chip); }
static const char *CellName(const Cell &c) {
    static char names[2][64];
    static int at;
    at ^= 1;
    snprintf(names[at], sizeof names[at], "%s %s %d", MenuBindings_SlotName(c.slot), c.device == BINDEDIT_PAD ? "button" : "key",
             c.chip + 1);
    return names[at];
}

// The cursor on a cell of the group's page that is up.
static Cell GoToCell(int device, int row, int chip) {
    Cell c;
    MenuBindings_Cell(&c.device, &c.slot, &c.chip);
    if (c.device != device)
        Press(KEY_TAB);
    Menu_TopRowTo(row);
    Press(chip ? KEY_RIGHT : KEY_LEFT);
    MenuBindings_Cell(&c.device, &c.slot, &c.chip);
    if (c.device != device || c.chip != chip)
        Problem("swap: the cursor is on %s, not on row %d's %d", CellName(c), row, chip + 1);
    return c;
}

// Enter on the cursor's cell, then that key. True if it asks.
static bool GiveKey(U32 code) {
    Press(KEY_ENTER);
    Options_HostNextPress(code);
    Menu_Update();
    Options_HostNextPress(0);
    s_checks++;
    return Menu_Asking();
}

static const char *DrawnAnswer(int i) {
    int n = 0;
    for (int k = 0; k < g_menuDrawnCount; k++)
        if ((IsPane(g_menuDrawn[k], "confirm") || IsPane(g_menuDrawn[k], "wide")) && n++ == i)
            return g_menuDrawn[k].label;
    return "-";
}

// The holder's key asked for in `to`, where the cursor is. No and Esc change nothing; Yes does what
// the question and its answer said and no more; the same the other way round undoes it.
static void SwapOne(const Cell &to, const Cell &holder) {
    KeyTables was;
    KeepKeys(&was);
    const U32 key = KeyIn(holder), mine = KeyIn(to);
    for (int no = 0; no < 2; no++) {
        if (!GiveKey(key)) {
            Problem("swap: %s's key on %s did not ask", CellName(holder), CellName(to));
            GiveKeysBack(was);
            return;
        }
        Press(no ? KEY_ESC : KEY_ENTER);
        if (Menu_Asking() || !SameKeys(was))
            Problem("swap: %s to %s changed something for %s", CellName(holder), CellName(to), no ? "Esc" : "No");
    }
    GiveKey(key);
    Press(KEY_DOWN);
    Look();
    char yes[sizeof g_menuDrawn[0].label], want[sizeof yes], name[32];
    snprintf(yes, sizeof yes, "%s", DrawnAnswer(1));
    if (Ui_Lang() == 0 && !strstr(g_menuVoice.text, MenuBindings_SlotName(holder.slot)))
        Problem("swap: the question does not name '%s': '%s'", MenuBindings_SlotName(holder.slot), g_menuVoice.text);
    Press(KEY_ENTER);

    const Cell other = {holder.device, holder.slot, 1 - holder.chip};
    const U32 gets = KeyIn(holder), keeps = KeyIn(other);
    MenuBindings_KeyName(holder.device, gets ? gets : keeps, name, sizeof name);
    const char *who = MenuBindings_SlotName(holder.slot);
    if (gets || keeps)
        snprintf(want, sizeof want, "Yes, %s %s %s", who, gets ? "gets" : "keeps", name);
    else
        snprintf(want, sizeof want, holder.device == BINDEDIT_PAD ? "Yes, %s: no button" : "Yes, %s has no key", who);
    if (strcmp(yes, want))
        Problem("swap: %s to %s: the answer says '%s', and it is '%s'", CellName(holder), CellName(to), yes, want);
    if (KeyIn(to) != key)
        Problem("swap: Yes did not give %s the key of %s", CellName(to), CellName(holder));
    if (gets && gets != mine)
        Problem("swap: %s got a key %s never had", CellName(holder), CellName(to));
    if (BindEdit_Holder(to.device, to.slot, key, NULL) >= 0 || BindEdit_Holder(holder.device, holder.slot, gets, NULL) >= 0)
        Problem("swap: %s to %s left a key on two actions", CellName(holder), CellName(to));
    for (int d = 0; d < 2; d++) // no other action's
        for (int s = 0; s < MAX_INPUT_SLOTS; s++) {
            const T_DEF_KEY &now = d ? GamepadKeys[s] : DefKeys[s], &then = d ? was.pad[s] : was.keys[s];
            if ((d != to.device || (s != to.slot && s != holder.slot)) && (now.Key1 != then.Key1 || now.Key2 != then.Key2))
                Problem("swap: %s to %s changed %s", CellName(holder), CellName(to), MenuBindings_SlotName(s));
        }
    if (mine && gets == mine) {
        if (GiveKey(mine)) {
            Press(KEY_DOWN);
            Press(KEY_ENTER);
        }
        if (KeyIn(to) != mine || KeyIn(holder) != key)
            Problem("swap: %s to %s, swapped back, is not as it was", CellName(holder), CellName(to));
    }
    GiveKeysBack(was);
}

// Every cell of both devices is asked for other actions' keys, SWAP_TRIES of them, so that every
// action's key is asked for too. Its own other key moves over without a question. From the defaults,
// so that the test is the same whatever the player bound.
enum { SWAP_TRIES = 4,
       CELLS = 2 * MAX_INPUT_SLOTS };
static void WalkSwaps() {
    KeyTables players;
    KeepKeys(&players);
    BindEdit_Reset(BINDEDIT_KEYBOARD);
    BindEdit_Reset(BINDEDIT_PAD);
    int swaps = 0;
    for (int device = 0; device < 2; device++) {
        if (device == BINDEDIT_KEYBOARD && !Host_KeyboardSeen()) // a console's page shows the pad alone
            continue;
        int at = 0;
        for (int g = 0; g < KEY_GROUPS; g++) {
            Menu_OpenAlone(P_KEYS);
            Menu_Push(P_KEY_GROUP + g);
            const int rows = Selectables();
            for (int cell = 0; cell < 2 * rows; cell++, at++) {
                const Cell to = GoToCell(device, cell / 2, cell % 2);
                if (BindEdit_Fixed(to.device, to.slot, to.chip)) {
                    Press(KEY_ENTER);
                    if (Menu_TopHooks()->busy())
                        Problem("swap: %s is fixed, and waits for another", CellName(to));
                    continue;
                }
                int tries = 0;
                for (int k = 1; k < CELLS && tries < SWAP_TRIES; k++) {
                    const int h = (at + k * 17) % CELLS; // 17 and CELLS share no factor: all come round
                    const Cell holder = {device, h / 2, h % 2};
                    if (holder.slot == to.slot || !BindEdit_Allowed(device, KeyIn(holder)))
                        continue;
                    SwapOne(to, holder);
                    tries++, swaps++;
                }
                const Cell own = {device, to.slot, 1 - to.chip};
                const U32 key = KeyIn(own);
                if (BindEdit_Allowed(device, key)) {
                    KeyTables was;
                    KeepKeys(&was);
                    if (GiveKey(key)) {
                        Problem("swap: %s asks for its action's own key", CellName(to));
                        Press(KEY_ESC);
                    } else if (KeyIn(to) != key || KeyIn(own) == key) {
                        Problem("swap: %s's key did not move over to %s", CellName(own), CellName(to));
                    }
                    GiveKeysBack(was);
                }
            }
        }
    }
    if (swaps < CELLS)
        Problem("swap: only %d were tried", swaps);
    GiveKeysBack(players);
}

// The question for every key there is by default, its answers and its voice looked at. The action
// asking has the key with the widest name among them, which is then what the holder would get. A key
// with a longer name (ThousandsSeparator) slides in its row, as a name a player typed does.
static void LookAtSwaps() {
    KeyTables players;
    KeepKeys(&players);
    for (int device = 0; device < 2; device++) {
        if (device == BINDEDIT_KEYBOARD && !Host_KeyboardSeen()) // a console's page shows the pad alone
            continue;
        BindEdit_Reset(device);
        U32 widest = 0;
        S32 width = 0;
        for (U32 code = 1; code < K_GAMEPAD_BASE + K_GAMEPAD_COUNT; code++) {
            char name[32];
            if (!BindEdit_Allowed(device, code) || BindEdit_Holder(device, -1, code, NULL) < 0)
                continue;
            MenuBindings_KeyName(device, code, name, sizeof name);
            if (Ui_TextWidthAsIs(name) > width)
                width = Ui_TextWidthAsIs(name), widest = code;
        }
        for (int g = 0; g < 2; g++) { // asked in one group and in another: the question names the holder's when it is elsewhere
            Menu_OpenAlone(P_KEYS);
            Menu_Push(P_KEY_GROUP + g);
            for (int h = 0; h < CELLS; h++) {
                const Cell holder = {device, h / 2, h % 2};
                const Cell to = GoToCell(device, 0, g);
                if (holder.slot == to.slot || !BindEdit_Allowed(device, KeyIn(holder)))
                    continue;
                if (widest && g == 0)
                    BindEdit_Set(device, to.slot, to.chip, widest); // it gets that
                else
                    BindEdit_Set(device, to.slot, to.chip, 0); // it keeps its other, or has none
                if (!GiveKey(KeyIn(holder)))
                    Problem("swap: %s's key on %s did not ask", CellName(holder), CellName(to));
                Look();
                Press(KEY_ESC);
            }
        }
    }
    GiveKeysBack(players);
}

// ───────────────────────────── The pad alone ─────────────────────────────

// A button down for one read of the pad and up for the next, through the reading itself.
static void PadPress(U32 button) {
    Control_KeyClear();
    Control_KeyHold(button, 0, 1);
    for (int frame = 0; frame < 2; frame++) {
        Options_HostFrame();
        Menu_Update();
        Control_KeyClear();
    }
    if (!Menu_Closed())
        Look();
}

// The d-pad down to the page's row of that kind, then the button that confirms.
static bool PadOpen(RowType type, int arg) {
    const int depth = g_menuDepth;
    for (int i = Selectables(); i > 0 && (Menu_CursorRow()->type != type || Menu_CursorRow()->arg != arg); i--)
        PadPress(K_GAMEPAD_DPAD_DOWN);
    PadPress(Bindings_PadConfirm());
    if (g_menuDepth != depth + 1)
        Problem("pad: '%s' did not open", CursorName());
    return g_menuDepth == depth + 1;
}

// A player with only a pad cannot lock themselves out: from the hub by its buttons, every place is
// offered Start, which keeps what it has, and is then cleared. Start is on Game menu still, and the
// way out and in again works.
static void PadCells() {
    for (int g = 0; g < KEY_GROUPS; g++) {
        if (!PadOpen(R_CATEGORY, P_KEY_GROUP + g))
            return;
        const PageHooks *h = Menu_TopHooks();
        const int rows = Selectables();
        for (int i = 0; i < 2 * rows; i++) {
            Cell c;
            MenuBindings_Cell(&c.device, &c.slot, &c.chip);
            if (c.device != BINDEDIT_PAD || c.chip != i % 2) {
                Problem("pad: the page is not on the pad's %s", CellName(c));
                return;
            }
            const bool fixed = BindEdit_Fixed(c.device, c.slot, c.chip) != 0;
            const U32 was = KeyIn(c);
            PadPress(Bindings_PadConfirm());
            if (h->busy() == fixed)
                Problem("pad: %s %s", CellName(c), fixed ? "is fixed, and waits for another" : "does not wait for a button");
            if (h->busy())
                PadPress(K_GAMEPAD_START);
            if (h->busy() || Menu_Asking() || KeyIn(c) != was)
                Problem("pad: Start did not leave %s as it was", CellName(c));
            PadPress(K_GAMEPAD_X);
            if (KeyIn(c) != (fixed ? (U32)K_GAMEPAD_START : 0))
                Problem("pad: X did not %s %s", fixed ? "leave" : "clear", CellName(c));
            PadPress(i % 2 ? K_GAMEPAD_DPAD_LEFT : K_GAMEPAD_DPAD_RIGHT);
            if (i % 2)
                PadPress(K_GAMEPAD_DPAD_DOWN);
        }
        PadPress(Bindings_PadBack());
        if (Menu_TopPage() != P_KEYS) {
            Problem("pad: the group did not close");
            return;
        }
    }
}
static void WalkPad() {
    KeyTables players;
    KeepKeys(&players);
    BindEdit_Reset(BINDEDIT_PAD);
    Menu_OpenAlone(P_HUB);
    if (PadOpen(R_CATEGORY, P_CONTROLS) && PadOpen(R_ACTION, A_KEYS)) {
        PadCells();
        int left = 0;
        for (int s = 0; s < MAX_INPUT_SLOTS; s++)
            for (int k = 0; k < 2; k++)
                left += BindEdit_Get(BINDEDIT_PAD, s, k) != 0;
        if (left != 1 || !Bindings_StartOpensMenu())
            Problem("pad: with all cleared %d buttons are left, and Start %s the menu", left,
                    Bindings_StartOpensMenu() ? "opens" : "does not open");
        PadPress(Bindings_PadBack());
        if (PadOpen(R_ACTION, A_KEYS))
            PadPress(Bindings_PadBack());
        PadPress(Bindings_PadBack());
        PadPress(Bindings_PadBack());
        if (!Menu_Closed())
            Problem("pad: the way out ends on '%s'", MenuText_En(g_menuPages[Menu_TopPage()].name));
    }
    GiveKeysBack(players);
    Options_HostReset();
}

// ───────────────────────────── More options' values ─────────────────────────────

static void SetTuning(int i, int value) {
    if (!Tuning_Set(Tuning_Row(i).name, value) || Tuning_Value(i) != value)
        Problem("more options: %s does not take %d", Tuning_Row(i).name, value);
}

// The cursor's row, from its default: a step each way comes back, Del does too, Enter steps all but
// a number, a number stops at its ends, and no other group's row moves.
static void WalkTuning(int i) {
    const TuningRow &t = Tuning_Row(i);
    int before[TUNING_MAX], after[TUNING_MAX];
    Tuning_Default(i);
    Tuning_Get(before);
    Look();
    if (Ui_Lang() == 0 && strcmp(g_menuVoice.text, MenuText_En(MoreOptions_CursorGroupHelp())))
        Problem("more options: on %s the voice says '%s'", t.name, g_menuVoice.text);
    Press(KEY_RIGHT);
    const bool atEnd = Tuning_Value(i) == t.def;
    if (atEnd)
        Press(KEY_LEFT);
    if (Tuning_Value(i) == t.def)
        Problem("more options: neither Left nor Right changes %s", t.name);
    Look();
    MoreOptionsTable table;
    char text[24];
    for (int k = 0; MoreOptions_Table(&table) && k < table.count; k++)
        if (table.lines[k].cursor && strcmp(table.lines[k].value, Tuning_ValueText(i, Tuning_Value(i), text, sizeof text)))
            Problem("more options: %s is %s, and its row shows '%s'", t.name, text, table.lines[k].value);
    Tuning_Get(after);
    for (int k = 0; k < Tuning_Count(); k++)
        if (after[k] != before[k] && Tuning_Row(k).group != t.group)
            Problem("more options: %s changed %s", t.name, Tuning_Row(k).name);
    Press(atEnd ? KEY_RIGHT : KEY_LEFT);
    if (Tuning_Value(i) != t.def)
        Problem("more options: a step away and back leaves %s at %d, not %d", t.name, Tuning_Value(i), t.def);
    Press(atEnd ? KEY_LEFT : KEY_RIGHT);
    Press(KEY_DEL);
    if (Tuning_Value(i) != t.def)
        Problem("more options: Del leaves %s at %d, not %d", t.name, Tuning_Value(i), t.def);
    Press(KEY_ENTER);
    if ((Tuning_Value(i) != t.def) != (t.kind != TUNING_NUMBER))
        Problem("more options: Enter %s %s", t.kind == TUNING_NUMBER ? "changes" : "leaves", t.name);
    if (t.kind == TUNING_NUMBER) {
        const int ends[2] = {t.min, t.max};
        for (int e = 0; e < 2; e++) {
            if (abs(ends[e]) == TUNING_ANY)
                continue;
            SetTuning(i, ends[e]);
            Look();
            Press(e ? KEY_RIGHT : KEY_LEFT);
            if (Tuning_Value(i) != ends[e])
                Problem("more options: %s went past its end, %d, to %d", t.name, ends[e], Tuning_Value(i));
        }
    } else {
        for (int v = t.min; v <= t.max; v++)
            if (Tuning_Set(t.name, v))
                Look();
    }
    Tuning_Put(before);
}

static void WalkMoreOptions() {
    int players[TUNING_MAX], now[TUNING_MAX];
    Tuning_Get(players);
    Menu_OpenAlone(P_MORE);
    const int rows = Tuning_Count();
    Press(KEY_PGDN);
    if (Menu_TopRow() < 2)
        Problem("more options: Page Down went to row %d", Menu_TopRow());
    for (int i = 0; i < rows; i++)
        Press(KEY_PGDN);
    if (Menu_TopRow() != rows - 1)
        Problem("more options: Page Down stops on row %d of %d", Menu_TopRow(), rows);
    for (int i = 0; i < rows; i++)
        Press(KEY_PGUP);
    if (Menu_TopRow() != 0)
        Problem("more options: Page Up stops on row %d", Menu_TopRow());
    for (int i = 0; i < rows; i++) {
        if (strcmp(Tuning_Row(i).name, "gfx_renderer")) // left alone, as its row on Display and graphics is
            WalkTuning(i);
        Tuning_Put(players);
        Press(KEY_DOWN);
    }
    Tuning_Get(now);
    for (int i = 0; i < rows; i++)
        if (now[i] != players[i])
            Problem("more options: %s was not put back to %d", Tuning_Row(i).name, players[i]);
}

// ───────────────────────────── The pointer ─────────────────────────────

static bool s_finger; // the walk is a finger's: it is nowhere until it presses

static void PointFrame() {
    Menu_Update();
    for (int k = 0; k < KEY_COUNT; k++)
        Host_Unpress((UiKey)k); // what a click stood for, that frame alone
    if (!Menu_Closed())
        Look();
}
static void PointAt(S32 x, S32 y, bool held) {
    Options_HostPoint(x, y, held, s_finger);
    PointFrame();
}

// In use, and over nothing: the corner Back shows.
static void PointAside() {
    if (s_finger)
        PointAt(0, 0, true);
    PointAt(1, 0, false);
    PointAt(0, 0, false);
}

static bool FindPoint(PointKind kind, int a, int b, MenuPoint *out) {
    const MenuPoint *pts;
    const int n = Menu_Points(&pts);
    for (int i = 0; i < n; i++)
        if (pts[i].kind == kind && pts[i].a == a && pts[i].b == b) {
            *out = pts[i];
            return true;
        }
    return false;
}

// Where to point at it: a row at its label, clear of its value's arrows and its chips.
static S32 PointX(const MenuPoint &p) {
    return p.kind == POINT_ROW || p.kind == POINT_SLIDER ? p.x0 + 24 : (p.x0 + p.x1) / 2;
}
static S32 PointY(const MenuPoint &p) { return (p.y0 + p.y1) / 2; }

// The mouse over it. A finger presses it and lets go off it, which does nothing more.
static void Hover(const MenuPoint &p) {
    PointAt(PointX(p), 0, false);
    PointAt(PointX(p), PointY(p), s_finger);
    if (s_finger) {
        PointAt(PointX(p), 0, true);
        PointAt(PointX(p), 0, false);
    }
}
static void PointTap(S32 x, S32 y) {
    if (!s_finger)
        PointAt(x, y, false);
    PointAt(x, y, true);
    PointAt(x, y, false);
}
static void Click(const MenuPoint &p) { PointTap(PointX(p), PointY(p)); }

// The cursor is on what the pointer was put on, and that is what is drawn there.
static void CheckPointed(const MenuPoint &p) {
    const int row = p.kind == POINT_CHIP ? p.a : p.b;
    if (Menu_TopRow() != row) {
        Problem("pointer: over row %d, the cursor is on '%s'", row, CursorName());
        return;
    }
    const S32 x = PointX(p), y = PointY(p);
    bool lit = false;
    for (int i = 0; i < g_menuDrawnCount; i++) {
        const DrawnRow &r = g_menuDrawn[i];
        lit = lit || (!strcmp(r.fill, "cursor") && x >= r.x0 && x <= r.x1 && y >= r.y0 && y <= r.y1);
    }
    const ChipBox *boxes;
    const int n = Ui_ChipBoxes(&boxes);
    for (int i = 0; i < n; i++) { // a binding's row lights a chip: the one pointed at, or for its name either
        const ChipBox &c = boxes[i];
        lit = lit || (!c.legend && !c.plain && y >= c.y0 && y <= c.y1 && (p.kind == POINT_ROW || (x >= c.x0 && x <= c.x1)));
    }
    MoreOptionsTable t;
    if (MoreOptions_Table(&t))
        for (int i = 0; i < t.count; i++)
            lit = lit || (t.lines[i].cursor && y >= t.lines[i].y0 && y <= t.lines[i].y1);
    if (!lit)
        Problem("pointer: over '%s', what is lit is not under it", CursorName());
}

// Back one page: the corner's Back, the legend's, or the right button.
enum { BACK_CORNER,
       BACK_LEGEND,
       BACK_RIGHT,
       BACK_WAYS };
static void PointBack(int way) {
    static const char *const kWays[BACK_WAYS] = {"the corner Back", "the legend's Back", "the right button"};
    const int depth = g_menuDepth;
    if (way == BACK_RIGHT) {
        Options_HostRightClick();
        PointFrame();
    } else {
        MenuPoint p;
        PointAside();
        if (!FindPoint(POINT_KEY, KEY_ESC, way == BACK_CORNER ? POINT_KEY_BACK : 0, &p)) {
            Problem("pointer: %s is not there", kWays[way]);
            Press(KEY_ESC);
            PointAside();
            return;
        }
        if (!s_finger) { // the mouse on it lights it; a key brings the cursor back to its row, unmoved
            Hover(p);
            bool lit = way == BACK_CORNER && !Menu_CursorLit();
            const ChipBox *boxes;
            const int n = Ui_ChipBoxes(&boxes);
            for (int i = 0; way == BACK_LEGEND && i < n; i++)
                lit = lit || (boxes[i].legend && !boxes[i].plain && boxes[i].x0 >= p.x0 && boxes[i].x1 <= p.x1 &&
                              boxes[i].y1 >= p.y0 && boxes[i].y0 <= p.y1);
            if (!lit)
                Problem("pointer: %s does not light under the mouse", kWays[way]);
            if (way == BACK_CORNER) {
                const int row = Menu_TopRow();
                Options_HostNoPointer();
                Press(KEY_DOWN);
                if (Menu_TopRow() != row || !Menu_CursorLit())
                    Problem("pointer: a key on the corner Back did not just bring the cursor back");
                PointAside();
            }
        }
        Click(p);
    }
    if (Menu_Closed() ? depth != 1 : g_menuDepth != depth - 1)
        Problem("pointer: %s left depth %d at %d", kWays[way], depth, Menu_Closed() ? 0 : g_menuDepth);
}

// Rows may come or go with the value, so the frame is drawn again before anything is pointed at.
static void PointPutBack(int s, int value) {
    PutBack(s, value);
    PointAside();
}

// A setting by its row: the arrows step it, a click is Enter, a slider takes a drag and not a click.
static void PointSetting(const Row &r, int row) {
    const int s = r.arg, was = MenuSettings_Value(s);
    const char *id = MenuSettings_Def(s).id;
    MenuPoint p;
    if (LeftAlone(s) || s == S_FIXBUGS || (s == S_SUBTITLES && !Options_GameSpeaks()) ||
        !FindPoint(POINT_ROW, Menu_TopPage(), row, &p))
        return;
    const bool active = Menu_RowActive(r);
    bool isValue;
    const bool steps = active && Menu_CursorEnterSteps(&isValue);
    Click(p);
    if ((MenuSettings_Value(s) != was) != steps)
        Problem("pointer: a click on %s %s it", id, steps ? "did not step" : "changed");
    PointPutBack(s, was);
    if (!active)
        return;
    if (MenuSettings_Def(s).kind == K_SLIDER) {
        PointAside();
        if (!FindPoint(POINT_SLIDER, s, row, &p)) {
            Problem("pointer: %s takes no drag", id);
            return;
        }
        const S32 left = p.x0 + 24, right = p.x1 - 24, y = PointY(p);
        const bool down = was > MenuSettings_Def(s).max / 2;
        PointAt(down ? right : left, y, true);
        PointAt((left + right) / 2, y, true);
        PointAt(down ? left : right, y, true);
        PointAt(down ? left : right, y, false);
        if (down ? MenuSettings_Value(s) >= was : MenuSettings_Value(s) <= was)
            Problem("pointer: a drag along %s took it from %d to %d", id, was, MenuSettings_Value(s));
        PointPutBack(s, was);
        return;
    }
    Press(KEY_RIGHT); // what the right arrow is to do
    const int next = MenuSettings_Value(s);
    PointPutBack(s, was);
    for (int way = 1; Menu_Wide() && way >= -1; way -= 2) { // the one column draws no arrows
        PointAside();
        if (!FindPoint(POINT_STEP, way, row, &p)) {
            Problem("pointer: %s has no arrow to click", id);
            break;
        }
        Click(p);
        if (MenuSettings_Value(s) != (way > 0 ? next : was))
            Problem("pointer: the %s arrow took %s to %d, from %d", way > 0 ? "right" : "left", id, MenuSettings_Value(s), was);
    }
    PointPutBack(s, was);
}

// More options' arrows, on its first row.
static void PointTuning(int i, int row) {
    const int was = Tuning_Value(i);
    Press(KEY_RIGHT);
    int next = Tuning_Value(i);
    int first = 1; // the arrow to start with: at its end a number goes no further right
    Press(KEY_LEFT);
    if (Tuning_Value(i) != was) {
        Tuning_Set(Tuning_Row(i).name, was);
        Press(KEY_LEFT);
        next = Tuning_Value(i);
        first = -1;
        Press(KEY_RIGHT);
        if (Tuning_Value(i) != was) { // near neither end's step: no way there and back
            Tuning_Set(Tuning_Row(i).name, was);
            return;
        }
    }
    PointAside();
    for (int k = 0; k < 2; k++) {
        const int way = k ? -first : first;
        MenuPoint p;
        if (!FindPoint(POINT_STEP, way, row, &p)) {
            Problem("pointer: '%s' has no arrow to click", MoreOptions_CursorName());
            break;
        }
        Click(p);
        if (Tuning_Value(i) != (k ? was : next))
            Problem("pointer: the %s arrow took '%s' to %d, from %d", way > 0 ? "right" : "left", MoreOptions_CursorName(),
                    Tuning_Value(i), was);
    }
    if (Tuning_Value(i) != was)
        Tuning_Set(Tuning_Row(i).name, was);
}

// A chip waits for its new key; the legend's Cancel lets it be. *waits: how many did (a fixed key does not).
static void PointChip(const MenuPoint &chip, int *waits) {
    const PageHooks *h = Menu_TopHooks();
    MenuPoint p;
    Click(chip);
    if (!h || !h->busy || !h->busy())
        return;
    ++*waits;
    if (!FindPoint(POINT_KEY, KEY_ESC, 0, &p))
        Problem("pointer: no Cancel to click while '%s' waits for a key", CursorName());
    else
        Click(p);
    if (h->busy()) {
        Problem("pointer: Cancel left '%s' waiting for a key", CursorName());
        Press(KEY_ESC);
    }
}

// The legend's Clear is for a finger. The mouse would cross other rows on its way to it.
static void PointClear(const MenuPoint &chip) {
    Cell c;
    KeyTables was;
    MenuPoint p;
    Hover(chip);
    MenuBindings_Cell(&c.device, &c.slot, &c.chip);
    if (BindEdit_Fixed(c.device, c.slot, c.chip))
        return;
    if (!FindPoint(POINT_KEY, KEY_DEL, POINT_KEY_TAP, &p)) {
        Problem("pointer: no Clear to tap for %s", CellName(c));
        return;
    }
    KeepKeys(&was);
    BindEdit_Set(c.device, c.slot, c.chip, c.device == BINDEDIT_PAD ? K_GAMEPAD_Y : K_Z);
    const bool finger = s_finger;
    if (!finger) {
        const U32 key = KeyIn(c);
        Click(p);
        if (KeyIn(c) != key)
            Problem("pointer: the mouse's click on Clear cleared %s", CellName(c));
        s_finger = true; // a finger's first tap after the mouse
    }
    Click(p);
    s_finger = finger;
    if (KeyIn(c))
        Problem("pointer: a tap on Clear left %s its key", CellName(c));
    GiveKeysBack(was);
    PointAside();
}

// The legend's Del asks; each answer takes the pointer, and a click on No is no.
static void PointQuestion() {
    MenuPoint p;
    if (!FindPoint(POINT_KEY, KEY_DEL, 0, &p)) {
        Problem("pointer: no Del to click on '%s'", CursorName());
        return;
    }
    Click(p);
    if (!Menu_Asking()) {
        Problem("pointer: a click on Del asked nothing");
        return;
    }
    for (int answer = 1; answer >= 0; answer--) {
        if (!FindPoint(POINT_ANSWER, answer, 0, &p)) {
            Problem("pointer: answer %d is not there to click", answer);
            Press(KEY_ESC);
            return;
        }
        Hover(p);
        bool lit = false;
        for (int i = 0; i < g_menuDrawnCount; i++)
            lit = lit || (!strcmp(g_menuDrawn[i].fill, "cursor") && PointY(p) >= g_menuDrawn[i].y0 && PointY(p) <= g_menuDrawn[i].y1);
        if (!lit)
            Problem("pointer: over answer %d, the other is lit", answer);
        if (g_menuAnswer != answer)
            Problem("pointer: over answer %d, the cursor is on %d", answer, g_menuAnswer);
    }
    Click(p);
    if (Menu_Asking()) {
        Problem("pointer: a click on No left the question up");
        Press(KEY_ESC);
    }
}

// The view is at its end after the taps below the thumb: a tap above it, then a drag each way.
static void PointBar() {
    ScrollBarInfo bar = Menu_ScrollBar();
    if (!bar.shown)
        return;
    const S32 x = (bar.x0 + bar.x1) / 2;
    const int end = bar.total - bar.visible, from = bar.first;
    PointTap(x, bar.y0 + 1);
    bar = Menu_ScrollBar();
    if (bar.first >= from)
        Problem("pointer: a tap above the thumb left the view at %d", bar.first);
    PointAt(x, (bar.ty0 + bar.ty1) / 2, true);
    PointAt(x, bar.y1, true);
    if (Menu_ScrollBar().first != end)
        Problem("pointer: the thumb dragged down put the view at %d of %d", Menu_ScrollBar().first, end);
    PointAt(x, bar.y0, true);
    PointAt(x, bar.y0, false);
    if (Menu_ScrollBar().first != 0)
        Problem("pointer: the thumb dragged up put the view at %d", Menu_ScrollBar().first);
}

static void PointPage(U32 *reached);

// Enter's page by a click, walked the first time, and each way back to the row.
static void PointOpen(const Row &r, int row, U32 *reached) {
    const int page = Menu_TopPage(), depth = g_menuDepth;
    for (int way = 0; way < BACK_WAYS; way++) {
        MenuPoint p;
        if (way == BACK_RIGHT && s_finger)
            break;
        // In the one column a group of keys has no room for Back in its legend (OPTIONS_KEYS.CPP).
        if (way == BACK_LEGEND && !Menu_Wide() && r.type == R_CATEGORY && r.arg >= P_KEY_GROUP)
            continue;
        PointAside();
        if (!FindPoint(POINT_ROW, page, row, &p)) {
            Problem("pointer: row %d is out of view after its page closed", row);
            return;
        }
        Click(p);
        if (g_menuDepth != depth + 1) {
            Problem("pointer: a click on '%s' opened nothing", CursorName());
            return;
        }
        if (r.type == R_CATEGORY && Menu_TopPage() != r.arg)
            Problem("pointer: a click opened page %d, not its row's %d", Menu_TopPage(), r.arg);
        if (!way)
            PointPage(reached);
        PointBack(way);
        if (g_menuDepth != depth || Menu_TopPage() != page || Menu_TopRow() != row) {
            Problem("pointer: not back on the row that was clicked");
            return;
        }
    }
}

// Every row of the top page by the pointer alone, its scroll bar's groove tapped for the rows below
// the view, and what a click does on each. A game menu page's rows are only pointed at.
enum { ROWS_MAX = 512 };
static void PointPage(U32 *reached) {
    const int page = Menu_TopPage(), rows = Selectables();
    const bool acts = page != P_MAIN && page != P_LOAD && page != P_SAVE;
    bool seen[ROWS_MAX], chip[2][ROWS_MAX];
    int count = 0, chips = 0, waits = 0;
    memset(seen, 0, sizeof seen);
    memset(chip, 0, sizeof chip);
    *reached |= 1u << page;
    PointAside();
    // A save list opens on the save being played: to its top first.
    for (int i = 0; i < ROWS_MAX && Menu_ScrollBar().shown && Menu_ScrollBar().first > 0; i++)
        PointTap((Menu_ScrollBar().x0 + Menu_ScrollBar().x1) / 2, Menu_ScrollBar().y0 + 1);
    for (int view = 0; view < ROWS_MAX; view++) {
        const MenuPoint *pts;
        for (int i = 0; i < Menu_Points(&pts); i++) {
            const MenuPoint p = pts[i];
            if (p.kind == POINT_CHIP && !chip[p.b][p.a]) {
                chip[p.b][p.a] = true;
                Hover(p);
                CheckPointed(p);
                PointChip(p, &waits);
                PointClear(p);
                chips++;
                i = -1; // the frame is a new one
                continue;
            }
            if (p.kind != POINT_ROW || p.b < 0 || p.b >= ROWS_MAX || seen[p.b])
                continue;
            i = -1;
            seen[p.b] = true;
            Hover(p);
            CheckPointed(p);
            if (Menu_TopRow() != p.b)
                continue;
            count++;
            const Row r = *Menu_CursorRow();
            if (!acts)
                continue;
            if (r.type == R_SETTING)
                PointSetting(r, p.b);
            else if (r.type == R_TUNING && count == 1)
                PointTuning(r.arg, p.b);
            else if (r.type == R_CATEGORY || (r.type == R_ACTION && (r.arg == A_KEYS || r.arg == A_EXP)))
                PointOpen(r, p.b, reached);
        }
        const ScrollBarInfo bar = Menu_ScrollBar();
        if (!bar.shown || bar.first + bar.visible >= bar.total)
            break;
        const S32 x = (bar.x0 + bar.x1) / 2;
        PointTap(x, bar.y1 - 1);
        if (Menu_ScrollBar().first <= bar.first) {
            Problem("pointer: a tap below the thumb left the view at %d", Menu_ScrollBar().first);
            break;
        }
    }
    if (count != rows)
        Problem("pointer: it came to %d rows of %d", count, rows);
    if (page >= P_KEY_GROUP && page < P_KEY_GROUP + KEY_GROUPS && chips != 2 * rows)
        Problem("pointer: %d chips take a click, in %d rows", chips, rows);
    if (chips && !waits)
        Problem("pointer: no chip waits for a key when clicked");
    PointBar();
    if (page == P_KEYS)
        PointQuestion();
}

static void WalkPointer() {
    const int out = MenuSettings_Value(S_CAM_OUT), in = MenuSettings_Value(S_CAM_IN);
    MenuSettings_Put(S_CAM_OUT, 1), MenuSettings_Put(S_CAM_IN, 1); // so that their rows are there
    Options_GameReadSaves();
    for (int finger = 0; finger < 2; finger++) {
        U32 reached = 0;
        s_finger = finger != 0;
        Menu_OpenAlone(P_HUB);
        PointPage(&reached);
        PointBack(BACK_CORNER);
        for (int p = 0; p < P_MAIN; p++)
            if (g_menuPages[p].count && !(reached & 1u << p))
                Problem("pointer: no clicks from the hub lead to '%s'", MenuText_En(g_menuPages[p].name));
        Menu_OpenAlone(P_MAIN);
        PointPage(&reached);
        if (Game_HaveSaves()) {
            Menu_OpenAlone(P_LOAD);
            PointPage(&reached);
            MenuPoint p;
            if (Game_SaveCount() && FindPoint(POINT_ROW, P_LOAD, 0, &p)) { // the newest: a save, not the autosave
                Hover(p);
                PointQuestion();
            }
            PointBack(BACK_LEGEND);
        }
        Menu_OpenAlone(P_SAVE);
        PointPage(&reached);
        PointBack(BACK_CORNER);
    }
    s_finger = false;
    Options_HostNoPointer();
    PutBack(S_CAM_OUT, out);
    PutBack(S_CAM_IN, in);
}

// ───────────────────────────── The command ─────────────────────────────

bool Options_SelftestTakeArmed(void) { return s_armed != TEST_NONE; }

void Options_SelftestRun(void) {
    const int test = s_armed, whole = g_menuSwWhole;
    const int lang = MenuSettings_Value(S_TEXT_LANG), font = MenuSettings_Value(S_FONT), back = MenuSettings_Value(S_BACKGROUND);
    s_armed = TEST_NONE;
    s_checks = s_problems = s_saidCount = 0;
    ConfigFile_KeepAsItIs();
    GamePieces_InitPlasma();
    Options_HostReset();
    Options_HostNoPointer();
    Menu_OpenAlone(P_HUB);
    Menu_Update(); // the pointer may have been left on the corner Back: the cursor is on its row again
    Ui_ClearMissed();
    g_menuSwWhole = 1; // help shown whole: a check does not depend on how far the typing got
    if (test == TEST_KEYS) {
        WalkKeys();
        WalkSwaps();
        WalkMoreOptions();
        WalkPad();
    } else if (test == TEST_POINTER) {
        WalkPointer();
    } else {
        MenuSettings_Put(S_BACKGROUND, 3); // off, so that a chip's letters are all that has their colour
        for (int f = 0; f <= MenuSettings_Def(S_FONT).max; f++)
            for (int l = 0; l < LANG_COUNT; l++) {
                if (!MenuSettings_Put(S_FONT, f) || !MenuSettings_Put(S_TEXT_LANG, l))
                    Problem("font %d and language %d could not be chosen", f, l);
                WalkLayout();
                LookAtSwaps();
            }
        PutBack(S_FONT, font);
        PutBack(S_TEXT_LANG, lang);
        PutBack(S_BACKGROUND, back);
    }
    for (int i = 0; i < Ui_MissedCount(); i++)
        Problem("not translated: '%s'", Ui_MissedAt(i));
    for (int i = 0; i < Menu_VoiceMissedCount(); i++)
        Problem("not translated: '%s'", Menu_VoiceMissedAt(i));
    g_menuSwWhole = whole;
    Log_Info("menu_selftest: %s at %ux%u: %d checks, %d problems", kTests[test],
             (unsigned)ModeDesiredX, (unsigned)ModeDesiredY, s_checks, s_problems);
    Console_Print("menu_selftest: %d checks, %d problems (in the log)", s_checks, s_problems);
}

static void cmd_menu_selftest(int argc, const char *argv[]) {
    if (argc >= 2 && !strcmp(argv[1], "keys"))
        s_armed = TEST_KEYS;
    else if (argc >= 2 && !strcmp(argv[1], "pointer"))
        s_armed = TEST_POINTER;
    else if (argc < 2 || !strcmp(argv[1], "layout"))
        s_armed = TEST_LAYOUT;
    else {
        Console_Print("usage: menu_selftest [layout|keys|pointer]");
        return;
    }
    Console_Print("menu_selftest: runs when Options opens from play");
}

void Options_RegisterSelftest(void) {
    Console_RegisterCommandEx("menu_selftest", cmd_menu_selftest, "Check the new menu's layout, its keys or its pointer",
                              "menu_selftest [layout|keys|pointer]",
                              "Runs the next time Options opens from play, in its place, and logs each problem and a "
                              "count. layout: every page and row in six languages and both fonts, at the screen's size. "
                              "keys: every page opened and left, every setting stepped away and back. pointer: the same by "
                              "the mouse alone, then by a finger. It changes the "
                              "settings as it goes and puts them back, and lba2.cfg is not written again that run.");
}
