// The More options page: every console setting with no row of its own in
// the Options, from lba2cc's settings tables (the menu plan's step 8). Most tune
// finished features; the experimental ones carry a tag, once on the head of a group that is all so. The rows are the
// console's English, labelled with the console name; the group heads and their help are in
// the Text language.
#pragma once

#include "OPTIONS_TEXT.H"

#include <stdio.h>

// One dense table in the 8x8 font, as the 1997 key binding screen (decided 2026-11-03;
// design card ExperimentalTable).

// The page is on the menu's stack (P_MORE, a row for each value, MoreOptions_Pages): the
// menu's loop moves along it and Esc leaves it. The page keeps what its rows add: changing
// a value, its own help and status lines, and its drawing.
bool MoreOptions_Active();       // the page is on top
void MoreOptions_Keys(int row);  // Left, Right and Del on a row
void MoreOptions_Enter(int row); // Enter on a row: steps a choice or a switch
int MoreOptions_PageStep();      // rows Page Up and Page Down move
void MoreOptions_Say();          // the voice says the cursor row's group
void MoreOptions_Draw();
void MoreOptions_WriteState(FILE *f);
// The table as the last MoreOptions_Draw drew it, for the self test: its panel, its lines
// (group heads and rows) and its status line. false when no table was drawn.
struct MoreOptionsLine {
    char text[40], value[24];
    bool head, cursor, changed;
    bool first;                // the first row of its group
    bool experimental;         // drawn with the experimental tag after its name
    int x0, y0, x1, y1;        // the line's strip (the cursor's plasma when it is the cursor)
    int textLeft, textRight;   // the name
    int valueLeft, valueRight; // the value, and on the cursor line its marks with it
};
struct MoreOptionsTable {
    int x0, y0, x1, y1; // the panel
    int scale, statusTop;
    int valueEdge;  // where every value ends
    int marksRight; // where the cursor line's right mark ends
    const char *status;
    int statusLeft, statusRight;
    int count; // lines drawn
    const MoreOptionsLine *lines;
    int total, scroll;   // lines in the table, the first one drawn
    const char *rowHelp; // the row's help in the status lines
    bool rowHelpCut;     // it needed more than its two lines
};
bool MoreOptions_Table(MoreOptionsTable *out);
const char *MoreOptions_CursorName(); // the console name under the cursor
const char *MoreOptions_CursorValue();
MenuText MoreOptions_CursorGroupHelp(); // the help of the group the cursor's row is in
bool MoreOptions_CursorIsNumber();      // the cursor's row is a number (Enter leaves it)
bool MoreOptions_CursorPresetsSet();    // the cursor's row is a tuning value, which presets set

// Where the cursor is ("Auto camera | cam_ease_ms | 300").
void MoreOptions_Where(char *buf, size_t n);
