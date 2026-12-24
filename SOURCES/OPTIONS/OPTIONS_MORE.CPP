#include "OPTIONS_MORE.H"
#include "OPTIONS_CANVAS.H"

#include "OPTIONS_PIECES.H"
#include "OPTIONS_HOST.H"
#include "OPTIONS.H"
#include "OPTIONS_PARTS.H"
#include "OPTIONS_SETTINGS.H"
#include "OPTIONS_TRACE.H"
#include "OPTIONS_UI.H"
#include "OPTIONS_WHATSNEW.H"

#include <SVGA/CLIP.H>
#include <SVGA/FIL_LINE.H>

#include <assert.h>
#include <stdio.h>
#include <string.h>

// ───────────────────────────── The rows ─────────────────────────────

// The rows, their values, steps and value names come through the settings door
// (OPTIONS_SETTINGS.H): here a copy of lba2cc's settings tables, there the tables themselves.
// This file draws the page and takes its keys.

static const char *kTag = "experimental";

// Every row of the group is experimental: its head carries the tag once and its rows go
// without (decided 2026-12-22). A mixed group tags its rows.
static bool GroupExperimental(int g) {
    bool any = false;
    for (int i = 0; i < Tuning_Count(); i++) {
        if (Tuning_Row(i).group != g)
            continue;
        if (!Tuning_Row(i).experimental)
            return false;
        any = true;
    }
    return any;
}

static const char *ValueText(int i, char *buf, size_t n) { return Tuning_ValueText(i, Tuning_Value(i), buf, n); }

// Default and range, then the cfg key when the line holds it: the 1997 binding
// screen's status line.
static void StatusText(int i, char *buf, size_t n, S32 width, S32 s) {
    const TuningRow &t = Tuning_Row(i);
    char def[24], range[40];
    Tuning_ValueText(i, t.def, def, sizeof def);
    if (t.kind != TUNING_NUMBER)
        range[0] = 0;
    else if (t.min == -TUNING_ANY && t.max == TUNING_ANY)
        snprintf(range, sizeof range, ", any value");
    else if (t.max == TUNING_ANY)
        snprintf(range, sizeof range, ", %d or more", t.min);
    else
        snprintf(range, sizeof range, ", %d to %d", t.min, t.max);
    snprintf(buf, n, "Default %s%s.  lba2.cfg %s", def, range, t.key);
    if (Ui_SmallWidth(buf, s) > width)
        snprintf(buf, n, "Default %s%s.", def, range);
}

// ───────────────────────────── The page ─────────────────────────────

// A row for each value, in the table's order: the cursor's row is the value's index.
static Row s_rows[TUNING_MAX];

// What the page brings the menu's loop (OPTIONS_PARTS.H): its view, voice, place and state,
// Page Up and Page Down, and a value row's keys.
static void TuningEnter(const Row &r) { MoreOptions_Enter(r.arg); }
static void TuningKeys(const Row &r) { MoreOptions_Keys(r.arg); } // Left, Right, and Del for the default
static bool TuningValue(const Row &r, bool *enterSteps);
static const RowKind kTuningKind = {TuningEnter, TuningKeys, NULL, TuningValue, NULL, NULL, NULL, NULL, NULL};
static void PageKeys();
static int PageWhere(char *buf, size_t n) {
    char inner[200];
    MoreOptions_Where(inner, sizeof inner);
    snprintf(buf, n, "More options | %s", inner);
    return 0;
}
static const PageHooks kHooks = {NULL, MoreOptions_Draw, MoreOptions_Say, NULL, NULL, PageKeys, NULL, NULL,
                                 NULL, PageWhere, "more_options", MoreOptions_WriteState};

void MoreOptions_Pages(Page *pages) {
    Menu_SetRowKind(R_TUNING, &kTuningKind);
    assert(Tuning_Count() <= TUNING_MAX);
    for (int i = 0; i < Tuning_Count(); i++) {
        assert((i == 0 || Tuning_Row(i).group >= Tuning_Row(i - 1).group) && "a group's rows are together");
        // Still named by their English (OPTIONS_TEXT.H TEXT_EN_*), until the page names ids.
        const Row row = {R_TUNING, EN_LABEL(Tuning_Row(i).name), i, EN_HELP(Tuning_Row(i).help), NULL, NULL, NO_TEXT};
        s_rows[i] = row;
    }
    const Page page = {LABEL(MENU_LABEL_MORE_OPTIONS), s_rows, Tuning_Count(), &kHooks, false};
    pages[P_MORE] = page;
}

bool MoreOptions_Active() { return Menu_TopPage() == P_MORE; }

static int Cursor() {
    assert(MoreOptions_Active() && "the cursor is on More options");
    return Menu_TopRow();
}

static int g_visible; // lines in the table's window at the last draw

// ───────────────────────────── Input ─────────────────────────────

void MoreOptions_Keys(int i) {
    if (Host_Pressed(KEY_LEFT))
        Tuning_Step(i, -1);
    if (Host_Pressed(KEY_RIGHT))
        Tuning_Step(i, +1);
    if (Host_Pressed(KEY_DEL))
        Tuning_Default(i);
}

void MoreOptions_Enter(int i) {
    if (Tuning_Row(i).kind != TUNING_NUMBER)
        Tuning_Step(i, +1);
}

int MoreOptions_PageStep() { return g_visible > 3 ? g_visible - 2 : 1; } // the group heads take lines too

// A long table: Page Up and Page Down, stopping at its ends.
static void PageKeys() {
    const int step = MoreOptions_PageStep(), last = Tuning_Count() - 1;
    int row = Menu_TopRow();
    if (Host_Pressed(KEY_PGUP))
        row = row > step ? row - step : 0;
    if (Host_Pressed(KEY_PGDN))
        row = row + step < last ? row + step : last;
    Menu_TopRowTo(row);
}

// Enter steps a switch or a choice and leaves a number.
static bool TuningValue(const Row &r, bool *enterSteps) {
    *enterSteps = Tuning_Row(r.arg).kind != TUNING_NUMBER;
    return true;
}

// The row's help as the table shows it: the console's words, "Experimental: " before an
// experimental row's.
static const char *RowHelp(int i, char *buf, size_t n) {
    const char *help = Tuning_Row(i).help;
    if (!Tuning_Row(i).experimental)
        return help;
    if (!strncmp(help, "Experimental: ", 14))
        return help; // the console says it too
    if (!strncmp(help, "Prototype: ", 11))
        help += 11; // the console's word for the same thing
    snprintf(buf, n, "Experimental: %s", help);
    return buf;
}

// The row's help is in the table's own status lines, in the 8x8 font (decided 2026-11-12):
// the console's English, whole, never paged. The voice says the row's group, in the Text
// language.
void MoreOptions_Say() { Menu_SayText(Tuning_Group(Tuning_Row(Cursor()).group).help); }

// ───────────────────────────── Drawing ─────────────────────────────

// What was drawn, for `state` and the self test.
// A line per row and per group head: AddRow keeps the rows to TUNING_MAX.
enum { LINES_MAX = TUNING_MAX + TUNING_GROUP_MAX };
static MoreOptionsLine g_lines[LINES_MAX];
static int g_lineCount;
static char g_status[96];
static char g_helpShown[320]; // the row's help in the status lines, for `state`
static bool g_helpCut;        // it needed more lines than it had

// Words of the 8x8 font wrapped into at most maxLines lines of width, 10 apart (at 1x).
// Returns false when the text needed more lines.
static bool DrawSmallWrapped(S32 x, S32 y, S32 width, int maxLines, const char *text, S32 s) {
    char line[160] = "";
    int lines = 0;
    const char *p = text;
    while (*p) {
        while (*p == ' ')
            p++;
        size_t w = strcspn(p, " ");
        if (!w)
            break;
        char next[160];
        snprintf(next, sizeof next, "%s%s%.*s", line, line[0] ? " " : "", (int)w, p);
        if (line[0] && Ui_SmallWidth(next, s) > width) {
            if (lines == maxLines - 1)
                return false;
            Ui_Small(x, y + lines * 10 * s, line, INK_CONFIG_MENU, s);
            lines++;
            snprintf(line, sizeof line, "%.*s", (int)w, p);
        } else {
            snprintf(line, sizeof line, "%s", next);
        }
        p += w;
    }
    if (line[0])
        Ui_Small(x, y + lines * 10 * s, line, INK_CONFIG_MENU, s);
    return true;
}
static int g_total; // the table's lines, heads included
static MoreOptionsTable g_table;
static bool g_tableShown;

// The table is drawn at 1x on every canvas, as the 1997 key binding screen (decided
// 2026-11-03).
static const S32 kScale = 1;

// The table's lines in order: a head per group, then its rows. Returns the line
// count; line[k] is -1 - group for a head, else the row.
static int TableLines(int *line) {
    int n = 0;
    for (int g = 0; g < Tuning_GroupCount(); g++) {
        line[n++] = -1 - g;
        for (int i = 0; i < Tuning_Count(); i++)
            if (Tuning_Row(i).group == g)
                line[n++] = i;
    }
    return n;
}

// The 1997 binding screen's way (CONFIG.CPP DrawOneConfig): the 8x8 font on a
// 10-pixel pitch (at 1x), the cursor a strip across the line, here the cursor
// plasma in a frame as the rows have it. Inside one panel from y0 to y1, with a
// status line at its foot and the scroll bar beside it.
static void DrawTable(S32 px0, S32 px1, S32 py0, S32 py1) {
    const S32 s = kScale, pitch = 10 * s;
    int cursorRow = Cursor();
    int &scroll = Menu_Scroll();      // in lines, the group heads counted
    Ui_Panel(px0, py0, px1, py1, 15); // as the band (decided 2026-11-03)

    S32 nameX = px0 + 16;
    S32 valueRight = px1 - 24 - 12 * s; // the marks after it end 24 in
    // The status line at the foot, and above it the row's help on two lines.
    const int helpLines = 2;
    S32 statusTop = py1 - 16 * s - helpLines * 10 * s;
    S32 bodyTop = py0 + 5 * s;
    int visible = (statusTop - 1 - 9 * s - bodyTop) / pitch + 1;

    int line[LINES_MAX];
    int total = TableLines(line);
    g_total = total;
    int cl = 0;
    for (int k = 0; k < total; k++)
        if (line[k] == cursorRow)
            cl = k;
    int wheel = Menu_WheelView(scroll, visible < total ? visible : total, total, cl);
    if (wheel != cl) {
        // On a row, not a head, and one whose head (when it is its group's first) is in view
        // too, or the rule below would turn the view back.
        const int last = scroll + (visible < total ? visible : total) - 1;
        if (wheel <= scroll)
            while (wheel < last && (line[wheel] < 0 || (wheel > 0 && line[wheel - 1] < 0 && wheel - 1 < scroll)))
                wheel++;
        else
            while (wheel > scroll && line[wheel] < 0)
                wheel--;
        if (line[wheel] >= 0 && line[wheel] != cursorRow) {
            Menu_CursorTo(line[wheel]);
            cursorRow = line[wheel];
            cl = wheel;
        }
    }
    // Keep the cursor in view, and its group's head when it is the group's first row and
    // the cursor has just come to it (each frame, it would turn back the wheel's view).
    static int s_lastCursor = -1;
    int want = cl > 0 && line[cl - 1] < 0 && cursorRow != s_lastCursor ? cl - 1 : cl;
    s_lastCursor = cursorRow;
    if (want < scroll)
        scroll = want;
    if (cl >= scroll + visible)
        scroll = cl - visible + 1;
    if (scroll > total - visible)
        scroll = total - visible;
    if (scroll < 0)
        scroll = 0;
    if (visible > total)
        visible = total;
    g_visible = visible;

    g_tableShown = true;
    g_table.x0 = px0, g_table.y0 = py0, g_table.x1 = px1, g_table.y1 = py1;
    g_table.scale = s;
    g_table.statusTop = statusTop;
    g_table.valueEdge = valueRight;
    g_table.marksRight = valueRight + 12 * s;
    g_table.total = total;
    g_table.scroll = scroll;
    // The tags line up, two letters clear of the longest name.
    S32 tagX = 0;
    for (int i = 0; i < Tuning_Count(); i++) {
        S32 w = Ui_SmallWidth(Tuning_Row(i).name, s);
        if (w > tagX)
            tagX = w;
    }
    tagX += nameX + 16 * s;
    const ClipSave clip;
    SetClip(px0 + 1, py0 + 1, px1 - 1, py1 - 1);
    for (int k = scroll; k < scroll + visible; k++) {
        S32 y = bodyTop + (k - scroll) * pitch;
        MoreOptionsLine &d = g_lines[g_lineCount < LINES_MAX - 1 ? g_lineCount++ : LINES_MAX - 1];
        memset(&d, 0, sizeof d);
        d.x0 = px0 + 8, d.x1 = px1 - 8, d.y0 = y - s, d.y1 = y + 9 * s - 1;
        d.textLeft = nameX;
        if (line[k] < 0) {
            const char *name = MenuText_In(Tuning_Group(-1 - line[k]).name, Ui_Lang());
            Ui_Small(nameX, y, name, INK_CONFIG_HEAD, s);
            snprintf(d.text, sizeof d.text, "%s", name);
            d.head = true;
            d.textRight = nameX + Ui_SmallWidth(name, s) - 1;
            if (GroupExperimental(-1 - line[k])) {
                // In the rows' tag column, or two letters clear of a longer name.
                const S32 past = d.textRight + 1 + 16 * s, tx = past > tagX ? past : tagX;
                if (tx + Ui_SmallWidth(kTag, s) - 1 <= valueRight) {
                    Ui_Small(tx, y, kTag, INK_CONFIG_HEAD, s);
                    d.textRight = tx + Ui_SmallWidth(kTag, s) - 1;
                    d.experimental = true;
                }
            }
            continue;
        }
        int i = line[k];
        bool cursor = i == cursorRow && Menu_CursorLit();
        bool changed = Tuning_Value(i) != Tuning_Row(i).def;
        if (cursor)
            Ui_RowBackground(d.x0, d.y0, d.x1, d.y1, FILL_CURSOR);
        Ui_Small(nameX, y, Tuning_Row(i).name, cursor ? INK_WHITE : INK_CONFIG_MENU, s);
        char val[24];
        ValueText(i, val, sizeof val);
        S32 vx = valueRight + 1 - Ui_SmallWidth(val, s);
        Ui_Small(vx, y, val, changed ? INK_COUNT : cursor ? INK_WHITE
                                                          : INK_CONFIG_MENU,
                 s);
        S32 left = vx, right = vx + Ui_SmallWidth(val, s) - 1; // what is drawn on the right, for the record
        Menu_Point(POINT_ROW, d.x0, d.y0, d.x1, d.y1, P_MORE, i);
        if (cursor) {
            left = vx - 12 * s;
            Ui_Small(left, y, "\x11", INK_WHITE, s);
            Ui_Small(right + 1 + 4 * s, y, "\x10", INK_WHITE, s);
            Menu_Point(POINT_STEP, left - 2 * s, d.y0, left + 9 * s, d.y1, -1, i);
            Menu_Point(POINT_STEP, right + 1 + 3 * s, d.y0, right + 14 * s, d.y1, +1, i);
            right += 12 * s;
        }
        snprintf(d.text, sizeof d.text, "%s", Tuning_Row(i).name);
        snprintf(d.value, sizeof d.value, "%s", val);
        d.cursor = cursor;
        d.changed = changed;
        d.first = line[k - 1] < 0;
        d.textRight = nameX + Ui_SmallWidth(Tuning_Row(i).name, s) - 1;
        S32 tx = tagX;
        if (WhatsNew_TuningNew(i)) { // What's new's dot after the name, in the 8x8 font's sizes
            const S32 cx = d.textRight + 1 + 4 * s + 2 * s;
            Menu_NewDot(cx, y + 4 * s - 1, 2 * s);
            d.textRight = cx + 2 * s;
        }
        if (Tuning_Row(i).experimental && !GroupExperimental(Tuning_Row(i).group) && tx + Ui_SmallWidth(kTag, s) - 1 + 8 * s < left) {
            // The tag after the name, in the heads' colour, two letters clear of it; where it
            // does not fit (the 2x font in the one column), the voice still says it.
            Ui_Small(tx, y, kTag, INK_CONFIG_HEAD, s);
            d.textRight = tx + Ui_SmallWidth(kTag, s) - 1;
            d.experimental = true;
        }
        d.valueLeft = left;
        d.valueRight = right;
    }

    // The status line under a groove, as the 1997 screen's status box.
    Canvas_Line(px0 + 8, statusTop, px1 - 8, statusTop, COUL_DOWN_BLUE);
    Canvas_Line(px0 + 8, statusTop + 1, px1 - 8, statusTop + 1, COUL_UP_BLUE);
    g_helpCut = false;
    g_helpShown[0] = 0;
    if (cursorRow >= 0 && cursorRow < Tuning_Count()) {
        char hb[320];
        const char *help = RowHelp(cursorRow, hb, sizeof hb);
        snprintf(g_helpShown, sizeof g_helpShown, "%s", help);
        g_helpCut = !DrawSmallWrapped(nameX, statusTop + 5 * s, px1 - 24 - nameX, helpLines, help, s);
    }
    static int s_cutRow = -1; // said once as the cursor comes to it, not each frame
    if (g_helpCut && cursorRow != s_cutRow)
        Menu_Trace("problem More options: %s's help needs more than its %d lines", Tuning_Row(cursorRow).name, helpLines);
    s_cutRow = g_helpCut ? cursorRow : -1;
    S32 statusY = statusTop + 5 * s + helpLines * 10 * s;
    StatusText(cursorRow, g_status, sizeof g_status, px1 - 24 - nameX, s);
    Ui_Small(nameX, statusY, g_status, INK_CONFIG_HEAD, s);
    clip.Restore();
    g_table.status = g_status;
    g_table.rowHelp = g_helpShown;
    g_table.rowHelpCut = g_helpCut;
    g_table.statusLeft = nameX;
    g_table.statusRight = nameX + Ui_SmallWidth(g_status, s) - 1;
    g_table.count = g_lineCount;
    g_table.lines = g_lines;

    if (visible < total)
        Menu_DrawScrollBar(px1 + SCROLL_BAR_GAP, py0, py1, scroll, visible, total);
}

static void Legend(const char **keys, MenuText *words, int *n) {
    *n = 0;
    // Enter steps a switch or a choice and leaves a number, so only those name it.
    keys[*n] = Tuning_Row(Cursor()).kind == TUNING_NUMBER ? "\x11\x10" : "\x11\x10" CHIP_AND "Enter", words[(*n)++] = EN_LABEL("Change");
    keys[*n] = "Del", words[(*n)++] = EN_LABEL("Default");
    keys[*n] = "Esc", words[(*n)++] = EN_LABEL("Back");
}

static void DrawWideExp() {
    WideFrame f = Menu_WideFrame();
    S32 x0 = f.x0 + (f.w - DRILL_W) / 2, x1 = x0 + DRILL_W - 1;
    S32 top = f.y0 + WIDE_INSET_Y, limit = Menu_WideRowsLimit();
    const char *title = "More options";
    S32 rtop = Ui_Title(x0, x1, top, title, false);
    Menu_Record("title", title, "", FILL_SHADE, x0, top, x1, top + TEXT_LINE_H).textLeft =
        (x0 + x1 + 1) / 2 - Ui_TextWidth(title) / 2;
    DrawTable(x0, x1, rtop, limit);
    const char *keys[4];
    MenuText words[4];
    int nk;
    Legend(keys, words, &nk);
    Menu_DrawFoot(keys, words, nk);
}

static void DrawColumnExp() {
    S32 W = (S32)Host_LogicalW();
    S32 x0 = W / 2 - COLUMN_HALF_W, x1 = W / 2 + COLUMN_HALF_W;
    // Titled as every page is, so the corner Back has the title's line, not the table's top.
    const S32 top = 16;
    const char *title = "More options";
    const S32 rtop = Ui_Title(x0, x1, top, title, false);
    Menu_Record("title", title, "", FILL_SHADE, x0, top, x1, top + TEXT_LINE_H).textLeft =
        (x0 + x1 + 1) / 2 - Ui_TextWidth(title) / 2;
    DrawTable(x0, x1, rtop, Menu_DialogueTop() - ROWS_MARGIN);
    const char *keys[4];
    MenuText words[4];
    int nk;
    Legend(keys, words, &nk);
    Menu_DrawDialogue(keys, words, nk);
}

void MoreOptions_Draw() {
    g_lineCount = 0;
    g_tableShown = false;
    g_status[0] = 0;
    g_total = 0;
    if (Menu_Wide())
        DrawWideExp();
    else
        DrawColumnExp();
}

// ───────────────────────────── State ─────────────────────────────

bool MoreOptions_Table(MoreOptionsTable *out) {
    if (!MoreOptions_Active() || !g_tableShown)
        return false;
    *out = g_table;
    return true;
}

MenuText MoreOptions_CursorGroupHelp() { return Tuning_Group(Tuning_Row(Cursor()).group).help; }

const char *MoreOptions_CursorName() { return Tuning_Row(Cursor()).name; }

bool MoreOptions_CursorIsNumber() { return Tuning_Row(Cursor()).kind == TUNING_NUMBER; }
bool MoreOptions_CursorPresetsSet() { return Tuning_PresetsSet(Cursor()); }

const char *MoreOptions_CursorValue() {
    static char buf[24];
    return ValueText(Cursor(), buf, sizeof buf);
}

void MoreOptions_Where(char *buf, size_t n) {
    const int i = Cursor();
    char val[24];
    ValueText(i, val, sizeof val);
    snprintf(buf, n, "%s | %s | %s", MenuText_En(Tuning_Group(Tuning_Row(i).group).name), Tuning_Row(i).name, val);
}

void MoreOptions_WriteState(FILE *f) {
    const int i = Cursor();
    fprintf(f, "{\"group\":");
    Menu_JsonString(f, MenuText_En(Tuning_Group(Tuning_Row(i).group).name));
    fprintf(f, ",\"row\":");
    Menu_JsonString(f, Tuning_Row(i).name);
    fprintf(f, ",\"scroll\":%d,\"visible\":%d,\"total\":%d,\"status\":", Menu_Scroll(), g_visible, g_total);
    Menu_JsonString(f, g_status);
    fprintf(f, ",\"row_help\":");
    Menu_JsonString(f, g_helpShown);
    fprintf(f, ",\"row_help_cut\":%s", g_helpCut ? "true" : "false");
    if (g_tableShown) {
        const MoreOptionsTable &t = g_table;
        fprintf(f, ",\"table\":{\"rect\":[%d,%d,%d,%d],\"scale\":%d,\"status_top\":%d,\"value_edge\":%d,"
                   "\"marks_right\":%d,\"status_left\":%d,\"status_right\":%d}",
                t.x0, t.y0, t.x1, t.y1, t.scale, t.statusTop, t.valueEdge, t.marksRight, t.statusLeft, t.statusRight);
    }
    fprintf(f, ",\"lines\":[");
    for (int k = 0; k < g_lineCount; k++) {
        const MoreOptionsLine &d = g_lines[k];
        fprintf(f, "%s{\"text\":", k ? "," : "");
        Menu_JsonString(f, d.text);
        fprintf(f, ",\"value\":");
        Menu_JsonString(f, d.value);
        fprintf(f, ",\"head\":%s,\"first\":%s,\"experimental\":%s,\"cursor\":%s,\"changed\":%s,\"rect\":[%d,%d,%d,%d],\"text_left\":%d,"
                   "\"text_right\":%d,\"value_left\":%d,\"value_right\":%d}",
                d.head ? "true" : "false", d.first ? "true" : "false", d.experimental ? "true" : "false", d.cursor ? "true" : "false", d.changed ? "true" : "false", d.x0, d.y0, d.x1,
                d.y1, d.textLeft, d.textRight, d.valueLeft, d.valueRight);
    }
    fprintf(f, "],\"values\":{");
    for (int k = 0; k < Tuning_Count(); k++)
        fprintf(f, "%s\"%s\":%d", k ? "," : "", Tuning_Row(k).name, Tuning_Value(k));
    fprintf(f, "}}");
}
