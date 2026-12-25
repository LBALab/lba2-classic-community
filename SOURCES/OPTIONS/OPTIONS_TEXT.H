// The menu's texts by id: what a row, a page, a question or a legend entry names, and the
// text it is in a language (lba2cc's docs/plan/MENU_PLAN.md, "What the menu asks of the
// game", "drawing and text"). The ids are lang/menu.tsv's (MENU_LABEL_*, MENU_LABELS.H) and
// lang/help.tsv's (MENU_HELP_*, MENU_HELP.H), which the build makes from the files.
//
// A text is asked for in a language. 0, English, is what `state`, the trace and the scripts
// name a thing by, so they read the same whatever language is drawn; the Text language
// (Ui_Lang) is what is drawn and measured. A text built of parts ("Improved (current)",
// "Preset: Improved") is built from the parts in the one language, never taken apart again.
#pragma once

#include "MENU_HELP.H"
#include "MENU_LABELS.H"

#include <stddef.h>

enum MenuTextFrom {
    TEXT_NONE,
    TEXT_LABEL, // a MENU_LABEL_* id
    TEXT_HELP,  // a MENU_HELP_* id
    TEXT_HQR,   // a 1997 row's: TEXT.HQR's system bank by number, as GAMEMENU.CPP has it
    TEXT_RAW,   // as it is in every language: a resolution
    // English for a page not yet moved to ids (Keys and buttons, More options, What's new),
    // looked up by its English as before. Goes when the last of them names ids.
    TEXT_EN_LABEL,
    TEXT_EN_HELP
};

struct MenuText {
    unsigned char from;
    unsigned short id;
    const char *s; // TEXT_RAW and TEXT_EN_*: the text
};

// C++98, as lba2cc's engine is: a function makes a text, so the same macro serves in a table
// and in an expression.
inline MenuText MenuText_Make(unsigned char from, unsigned short id, const char *s) {
    MenuText t;
    t.from = from;
    t.id = id;
    t.s = s;
    return t;
}
#define LABEL(i) MenuText_Make(TEXT_LABEL, (unsigned short)(i), NULL)
#define HELP(i) MenuText_Make(TEXT_HELP, (unsigned short)(i), NULL)
#define HQR(n) MenuText_Make(TEXT_HQR, (unsigned short)(n), NULL)
#define RAW(text) MenuText_Make(TEXT_RAW, 0, (text))
#define EN_LABEL(text) MenuText_Make(TEXT_EN_LABEL, 0, (text))
#define EN_HELP(text) MenuText_Make(TEXT_EN_HELP, 0, (text))
#define NO_TEXT MenuText_Make(TEXT_NONE, 0, NULL)

// The text in that language (0 English), CP850 as the game font draws it; "" for none.
const char *MenuText_In(MenuText t, int lang);
// The English: what `state`, the trace and the scripts name it by.
inline const char *MenuText_En(MenuText t) { return MenuText_In(t, 0); }
inline bool MenuText_Empty(MenuText t) { return !MenuText_In(t, 0)[0]; }
inline bool MenuText_Same(MenuText a, MenuText b) { return a.from == b.from && a.id == b.id && a.s == b.s; }
