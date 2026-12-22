// lba2cc's pages of the new menu, and what the loop's files read beside them (OPTIONS_INTERNAL.H):
// the version, the look and the prototype's switches at the values lba2cc runs with.
//
// The Options pages come over a page at a time (the menu plan's M2). Their rows are the
// prototype's (its src/menu_pages.cpp), row for row, so that once every page is here the two
// tables are one file the bench and lba2cc share. Until then the hub lists the pages that have
// come, and a page still to come has no rows here. More options, which OPTIONS_MORE.CPP fills
// in from the settings tables as the menu starts, is on Advanced and reset, as on the bench.
#include "OPTIONS.H"
#include "OPTIONS_ANSWER.H"
#include "OPTIONS_INTERNAL.H"
#include "OPTIONS_LOOK.H"
#include "OPTIONS_RUN.H"
#include "OPTIONS_TRACE.H"

#include "../CONSOLE/CONSOLE.H" // Console_RegisterCommandEx, for menutrace
#include "BUILD_INFO.h"         // LBA2_VERSION_STRING, LBA2_COMMIT_STRING

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SYSTEM/LOG.H>

// The Console row's value: a release's number alone ("0.14.0"); a build between releases, whose
// VERSION carries a suffix ("0.14.0-dev"), with the commit's first 7, so a bug report names it.
static const char *MenuVersion() {
    static char s[64];
    const char *v = LBA2_VERSION_STRING, *c = LBA2_COMMIT_STRING;
    if (!strchr(v, '-') || !strcmp(c, "unknown"))
        snprintf(s, sizeof s, "%s", v);
    else
        snprintf(s, sizeof s, "%s %.7s", v, c);
    return s;
}
const char *kMenuVersion = MenuVersion();
const char *kMenuVersionString = LBA2_VERSION_STRING;
const char *kMenuCommit = LBA2_COMMIT_STRING;

// clang-format off: CI's clang-format 18.1.3 and Homebrew's 18.1.8 lay out a braced macro
// body differently, and neither layout passes the other.
#define SETTING_ROW(s) {R_SETTING, NO_TEXT, s, NO_TEXT, NULL, NULL, NO_TEXT}
// A row there only while `when` holds: today's Sound page has no Voices row without speech.
#define SETTING_ROW_WHEN(s, when) {R_SETTING, NO_TEXT, s, NO_TEXT, when, NULL, NO_TEXT}
// The 1997 rows take the game's own text from TEXT.HQR by number, as GAMEMENU.CPP does.
#define RETURN_ROW {R_RETURN, HQR(26), 0, NO_TEXT, NULL, NULL, NO_TEXT} // "Return to previous menu"
// clang-format on

// The hub, as the prototype has it, with the pages that have come over. Still to come: What's
// new (M5) and the preset row (M4).
static const Row kHubRows[] = {
    {R_RETURN, LABEL(MENU_LABEL_RETURN_GAME), 0, HELP(MENU_HELP_RETURN_GAME), NULL, NULL, NO_TEXT},
    {R_CATEGORY, LABEL(MENU_LABEL_LANGUAGE_INTERFACE), P_LANG, HELP(MENU_HELP_LANGUAGE_INTERFACE), NULL, NULL, NO_TEXT},
    {R_CATEGORY, LABEL(MENU_LABEL_DISPLAY_GRAPHICS), P_DISPLAY, HELP(MENU_HELP_DISPLAY_GRAPHICS), NULL, NULL, NO_TEXT},
    {R_CATEGORY, LABEL(MENU_LABEL_SOUND), P_SOUND, HELP(MENU_HELP_SOUND), NULL, NULL, NO_TEXT},
    {R_CATEGORY, LABEL(MENU_LABEL_CONTROLS_CAMERA), P_CONTROLS, HELP(MENU_HELP_CONTROLS_CAMERA), NULL, NULL, NO_TEXT},
    {R_CATEGORY, LABEL(MENU_LABEL_ADVANCED_RESET), P_ADVANCED, HELP(MENU_HELP_ADVANCED_RESET), NULL, NULL, NO_TEXT},
};

// The prototype's Background and Font rows are the bench's own (its Twinsun, its Zilla Slab):
// lba2cc has neither, so its page has the three language rows, and the hub's help for the page
// (MENU_HELP_LANGUAGE_INTERFACE) names the languages alone. When interface rows come over, it
// becomes the prototype's "The game's language and how the interface looks." Voices is there
// when the copy has voices in any language.
static const Row kLangRows[] = {
    RETURN_ROW,
    SETTING_ROW(S_TEXT_LANG),
    SETTING_ROW_WHEN(S_VOICE_LANG, Options_GameHasVoices),
    SETTING_ROW(S_SUBTITLES),
};

// The prototype's rows but one: Image is today's three rendering rows (open question 2, decided
// 2026-12-05). Frame rate sits under Vsync (decided 2026-11-03). Fullscreen is
// there where a window is possible, as on today's Display page. Renderer, below Resolution, is
// More options' Graphics row, here too in a build with GPU renderers. The rendering rows are the
// software renderer's, there while it draws: a GPU renderer reads none of them, and its own
// settings stay on More options while it is experimental (decided 2026-12-05, open question 20).
static const Row kDisplayRows[] = {
    RETURN_ROW,
    SETTING_ROW(S_RESOLUTION),
    SETTING_ROW_WHEN(S_RENDERER, Options_GameHasGpuRenderer),
    SETTING_ROW_WHEN(S_FULLSCREEN, Options_GameCanWindow),
    SETTING_ROW(S_VSYNC),
    SETTING_ROW(S_FPS),
    SETTING_ROW_WHEN(S_TEXFILTER, Options_GameSoftwareRenderer),
    SETTING_ROW_WHEN(S_DITHER, Options_GameSoftwareRenderer),
    SETTING_ROW_WHEN(S_SCALING, Options_GameSoftwareRenderer),
};

static const Row kSoundRows[] = {
    RETURN_ROW,
    SETTING_ROW(S_MASTER),
    SETTING_ROW(S_SFX),
    SETTING_ROW_WHEN(S_VOICES, Options_GameSpeaks),
    SETTING_ROW(S_MUSIC),
    SETTING_ROW(S_REVERSE),
};

// The prototype's rows but three. Keys and buttons opens today's Controller page, the 1997
// keyboard and gamepad screens, until the page of its own comes (M6; open question 14, decided
// 2026-12-05). Button names waits for the button prompts it names. Invert camera and Camera
// speed stay on More options, as the mouse's and the stick's own rows, until open question 3
// says how many rows they take.
static const Row kControlsRows[] = {
    RETURN_ROW,
    {R_ACTION, LABEL(MENU_LABEL_KEYS_BUTTONS), A_KEYS, HELP(MENU_HELP_KEYS_BUTTONS), NULL, NULL, NO_TEXT},
    SETTING_ROW(S_CAM_OUT),
    SETTING_ROW(S_CAM_IN),
    SETTING_ROW(S_MOVIE_CAM),
};

// Advanced and reset, with the rows that have come over: Fix retail bugs, still the first row of
// More options' group of the same name too, More options and Console. Still to come: Reset
// settings and its undo (M4).
static const Row kAdvancedRows[] = {
    RETURN_ROW,
    SETTING_ROW(S_FIXBUGS),
    // The page holds every console setting without a row of its own: tuning for finished
    // features and the few unfinished ones, which it marks experimental.
    {R_ACTION, LABEL(MENU_LABEL_MORE_OPTIONS), A_EXP, HELP(MENU_HELP_MORE_OPTIONS), NULL, NULL, NO_TEXT},
    // The row's value is the version, so a bug report can name the build from the menu.
    {R_ACTION, LABEL(MENU_LABEL_CONSOLE), A_CONSOLE, HELP(MENU_HELP_CONSOLE), NULL, NULL, NO_TEXT},
};
#undef SETTING_ROW
#undef SETTING_ROW_WHEN
#undef RETURN_ROW

// clang-format off: CI's clang-format 18.1.3 and Homebrew's 18.1.8 lay out a braced macro
// body differently, and neither layout passes the other.
#define PAGE(name, rows) {name, rows, (int)(sizeof rows / sizeof rows[0]), NULL, false}
#define NO_ROWS(name) {RAW(name), NULL, 0, NULL, false}
// clang-format on
Page g_menuPages[P_COUNT] = {
    PAGE(LABEL(MENU_LABEL_OPTIONS), kHubRows),
    NO_ROWS("preset"),
    PAGE(LABEL(MENU_LABEL_LANGUAGE_INTERFACE), kLangRows),
    PAGE(LABEL(MENU_LABEL_DISPLAY_GRAPHICS), kDisplayRows),
    PAGE(LABEL(MENU_LABEL_SOUND), kSoundRows),
    PAGE(LABEL(MENU_LABEL_CONTROLS_CAMERA), kControlsRows),
    PAGE(LABEL(MENU_LABEL_ADVANCED_RESET), kAdvancedRows),
    NO_ROWS("original"),
};
const Page kMenuGamePages[3] = {NO_ROWS("game menu"), NO_ROWS("load game"), NO_ROWS("save game")};
#undef PAGE
#undef NO_ROWS

// The preset row has no page here yet (M4); its text, should anything ask, names the preset.
const char *Menu_FormatPresetRow(char *buf, size_t n, int preset, bool changed, int lang) {
    static const MenuText kNames[2][2] = {{LABEL(MENU_LABEL_IMPROVED), LABEL(MENU_LABEL_IMPROVED_CHANGED)},
                                          {LABEL(MENU_LABEL_ORIGINAL), LABEL(MENU_LABEL_ORIGINAL_CHANGED)}};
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
