// lba2cc's pages of the new menu, and what the loop's files read beside them (OPTIONS_INTERNAL.H):
// the version, the look and the prototype's switches at the values lba2cc runs with.
//
// Until the Options pages come over (the menu plan's M2), the new menu has one page: More
// options, which OPTIONS_MORE.CPP fills in from the settings tables as the menu starts. The
// rest of the stack's pages are here with no rows, so the loop's files read the same table on
// the bench and here. The prototype's row tables (its src/menu_pages.cpp) are the bench's.
#include "OPTIONS.H"
#include "OPTIONS_INTERNAL.H"
#include "OPTIONS_LOOK.H"
#include "OPTIONS_RUN.H"
#include "OPTIONS_TRACE.H"

#include "../CONSOLE/CONSOLE.H" // Console_RegisterCommandEx, for menutrace
#include "BUILD_INFO.h"         // LBA2_VERSION_STRING, LBA2_COMMIT_STRING

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

#include <SYSTEM/LOG.H>

const char *kMenuVersion = LBA2_VERSION_STRING " " LBA2_COMMIT_STRING;
const char *kMenuVersionString = LBA2_VERSION_STRING;
const char *kMenuCommit = LBA2_COMMIT_STRING;

// clang-format off: CI's clang-format 18.1.3 and Homebrew's 18.1.8 lay out a braced macro
// body differently, and neither layout passes the other.
#define NO_ROWS(name) {RAW(name), NULL, 0, NULL, false}
// clang-format on
Page g_menuPages[P_COUNT] = {
    NO_ROWS("options"),
    NO_ROWS("preset"),
    NO_ROWS("language"),
    NO_ROWS("display"),
    NO_ROWS("sound"),
    NO_ROWS("controls"),
    NO_ROWS("advanced"),
    NO_ROWS("original"),
};
const Page kMenuGamePages[3] = {NO_ROWS("game menu"), NO_ROWS("load game"), NO_ROWS("save game")};
#undef NO_ROWS

// The preset row has no page here yet (M4); its text, should anything ask, names the preset.
const char *Menu_FormatPresetRow(char *buf, size_t n, int preset, bool changed, int lang) {
    static const MenuText kNames[2][2] = {{LABEL(MENU_LABEL_MODERN), LABEL(MENU_LABEL_MODERN_CHANGED)},
                                          {LABEL(MENU_LABEL_CLASSIC), LABEL(MENU_LABEL_CLASSIC_CHANGED)}};
    snprintf(buf, n, "%s: %s", MenuText_In(LABEL(MENU_LABEL_PRESET), lang),
             MenuText_In(kNames[preset ? 1 : 0][changed ? 1 : 0], lang));
    return buf;
}

// The prototype's switches, as its decisions left them (its src/menu_state.cpp); lba2cc has no
// keys to change them. The fitted legend needs the prototype's proportional scale, which
// lba2cc does not take (Look_LegendCanFit).
int g_menuSwOverlay = 0;
int g_menuSwWhole = 0;
int g_menuSwPropscale = 0;
int g_menuSwLegendfit = 1;
int g_menuSwGreencurrent = 0;
int g_menuSwLonghelp = 1;

int Menu_LastPointer() { return Host_LastPointer(); }

void Menu_JsonString(FILE *f, const char *s) {
    fputc('"', f);
    for (; *s; s++) {
        const unsigned char c = (unsigned char)*s;
        if (c == '"' || c == '\\')
            fprintf(f, "\\%c", c);
        else if (c < 0x20)
            fprintf(f, "\\u%04x", c);
        else
            fputc(c, f);
    }
    fputc('"', f);
}

// The loop's trace goes to lba2cc's log, as a line a test can read back, once console
// `menutrace 1` has turned it on: a player's log does not fill with one line per key.
static int s_menuTrace = 0;

void Menu_Trace(const char *fmt, ...) {
    if (!s_menuTrace)
        return;
    char msg[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg, sizeof msg, fmt, ap);
    va_end(ap);
    Log_Info("menu: %s", msg);
}

// menutrace <0|1>: the switch Menu_Trace reads.
static void cmd_menutrace(int argc, const char *argv[]) {
    if (argc >= 2)
        s_menuTrace = atoi(argv[1]) ? 1 : 0;
    Console_Print("menutrace: %s", s_menuTrace ? "ON" : "OFF");
}

void Options_RegisterCommands(void) {
    Console_RegisterCommandEx("menutrace", cmd_menutrace, "Log the new menu's input and state changes",
                              "menutrace <0|1>",
                              "Logs a \"menu:\" line for each page opened or closed, cursor move, "
                              "setting changed and line said, so a headless run can read back what "
                              "the new menu did.");
}

// The look door (OPTIONS_LOOK.H). lba2cc's menu has the game font and today's backdrop
// (Host_DrawBackground); the prototype's logo, wordmark, pictures and scene are its own.
void Look_BeginFrame() {}
void Look_GameBehind(float keep) { (void)keep; }
bool Look_LegendCanFit() { return false; }
void Look_OverlayBegin() {}
void Look_OverlayEnd() {}
const U8 *Look_SavePicture(const GameSpot &spot) {
    (void)spot;
    return NULL;
}
void Look_ProductTitle(S32 x0, S32 x1, S32 firstRow) { (void)x0, (void)x1, (void)firstRow; }
void Look_PictureBetween(const U8 *pic, S32 x, S32 above, S32 firstRow, bool beforeGame) {
    (void)pic, (void)x, (void)above, (void)firstRow, (void)beforeGame;
}
