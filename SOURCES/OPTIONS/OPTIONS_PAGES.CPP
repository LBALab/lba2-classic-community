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
#include "../UI_CANVAS.H"
#include "OPTIONS_LOGO.H"
#include "OPTIONS_LOOK.H"
#include "OPTIONS_PIECES.H"
#include "OPTIONS_RUN.H"
#include "OPTIONS_TRACE.H"

#include "../CONSOLE/CONSOLE.H" // Console_RegisterCommandEx, for menutrace
#include "BUILD_INFO.h"         // LBA2_VERSION_STRING, LBA2_COMMIT_STRING

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SVGA/DIRTYBOX.H> /* BoxPointer */
#include <SVGA/SCREEN.H>   /* Log, TabOffLine */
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

// The prototype's rows. Menu system is the way back to
// today's menu (OPTIONS_RUN.CPP BackToOriginal). Voices is there when the copy has voices in any
// language.
static const Row kLangRows[] = {
    RETURN_ROW,
    SETTING_ROW(S_TEXT_LANG),
    SETTING_ROW_WHEN(S_VOICE_LANG, Options_GameHasVoices),
    SETTING_ROW(S_SUBTITLES),
    SETTING_ROW(S_FONT),
    SETTING_ROW(S_BACKGROUND),
    SETTING_ROW(S_MENU_SYSTEM),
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

// The mouse and the stick turn the camera only outdoors with the Auto camera. Their rows dim
// without it, and the stick's without a pad, so that neither moves the rows under the cursor. The
// mouse's go where there is no mouse, on a phone or a console that has not seen one move.
// A device whose camera is switched off on More options (Mouse camera, the analog stick) has none.
static bool AutoCamera() { return MenuSettings_Value(S_CAM_OUT) == 1; }
static bool AutoCameraAndPad() { return AutoCamera() && Options_GameHasPad(); }
// Twinsen's place on the screen is the indoors camera's Auto's to give, and has no row without it.
static bool IndoorsAuto() { return MenuSettings_Value(S_CAM_IN) == 1; }

// The prototype's rows but three. Keys and buttons opens today's Controller page, the 1997
// keyboard and gamepad screens, until the page of its own comes (M6; open question 14, decided
// 2026-12-05). Button names waits for the button prompts it names. Invert camera and Camera
// speed are a pair of rows for each device (open question 3, settled 2026-12-24): many a player
// inverts the stick and not the mouse. Each axis' own speed stays on More options.
static const Row kControlsRows[] = {
    RETURN_ROW,
    {R_ACTION, LABEL(MENU_LABEL_KEYS_BUTTONS), A_KEYS, HELP(MENU_HELP_KEYS_BUTTONS), NULL, NULL, NO_TEXT},
    SETTING_ROW(S_CAM_OUT),
    SETTING_ROW(S_CAM_IN),
    SETTING_ROW_WHEN(S_CAM_LOOK, IndoorsAuto),
    SETTING_ROW(S_MOVIE_CAM),
    {R_SETTING, NO_TEXT, S_MOUSE_INVERT, NO_TEXT, Options_GameMouseTurns, AutoCamera, HELP(MENU_HELP_NEEDS_AUTO_CAMERA)},
    {R_SETTING, NO_TEXT, S_MOUSE_SPEED, NO_TEXT, Options_GameMouseTurns, AutoCamera, HELP(MENU_HELP_NEEDS_AUTO_CAMERA)},
    {R_SETTING, NO_TEXT, S_STICK_INVERT, NO_TEXT, Options_GameStickTurns, AutoCameraAndPad, HELP(MENU_HELP_NEEDS_PAD_AUTO_CAMERA)},
    {R_SETTING, NO_TEXT, S_STICK_SPEED, NO_TEXT, Options_GameStickTurns, AutoCameraAndPad, HELP(MENU_HELP_NEEDS_PAD_AUTO_CAMERA)},
};

// Advanced and reset, with the rows that have come over: Fix retail bugs, still the first row of
// More options' group of the same name too, Ask before overwriting, More options and Console. Still to come: Reset
// settings and its undo (M4).
static const Row kAdvancedRows[] = {
    RETURN_ROW,
    SETTING_ROW(S_FIXBUGS),
    SETTING_ROW(S_ASK_OVERWRITE),
    // The page holds every console setting without a row of its own: tuning for finished
    // features and the few unfinished ones, which it marks experimental.
    {R_ACTION, LABEL(MENU_LABEL_MORE_OPTIONS), A_EXP, HELP(MENU_HELP_MORE_OPTIONS), NULL, NULL, NO_TEXT},
    // The row's value is the version, so a bug report can name the build from the menu.
    {R_ACTION, LABEL(MENU_LABEL_CONSOLE), A_CONSOLE, HELP(MENU_HELP_CONSOLE), NULL, NULL, NO_TEXT},
};

// The game menu, today's main menu (GAMEMENU.CPP RealGameMainMenu) as the prototype has it. Each
// row is there when today's menu has it; Resume game also over a game with no current save yet.
static bool OffersSave() { return Options_GameOffers(GAME_CHOICE_SAVE); }
static const Row kMainRows[] = {
    {R_GAME, HQR(GAME_CHOICE_RESUME), M_RESUME, NO_TEXT, Game_CanResume, NULL, NO_TEXT},
    {R_GAME, HQR(GAME_CHOICE_NEW), M_NEW, NO_TEXT, NULL, NULL, NO_TEXT},
    {R_GAME, HQR(GAME_CHOICE_LOAD), M_LOAD, NO_TEXT, Game_HaveSaves, NULL, NO_TEXT},
    {R_GAME, HQR(GAME_CHOICE_SAVE), M_SAVE, NO_TEXT, OffersSave, NULL, NO_TEXT},
    {R_GAME, HQR(GAME_CHOICE_OPTIONS), M_OPTIONS, NO_TEXT, NULL, NULL, NO_TEXT},
    {R_GAME, HQR(GAME_CHOICE_QUIT), M_QUIT, NO_TEXT, NULL, NULL, NO_TEXT},
};
// Load game and Save game: a row for every save in the folder, as it is when the page opens, then
// the autosave, or New save. A deleted save's place goes from the end (the kind shows as many as
// there are).
struct SaveRows {
    Row *rows;
    int room;
};
static void OpenSaveRows(SaveRows &list, int page, const Row &last) {
    int count = Options_GameReadSaves();
    if (list.room < count + 1) {
        Row *grown = (Row *)realloc(list.rows, (size_t)(count + 1) * sizeof(Row));
        if (grown) {
            list.rows = grown;
            list.room = count + 1;
        }
    }
    if (count > list.room - 1)
        count = list.room - 1;
    for (int i = 0; i < count; i++) {
        const Row save = {R_SAVE, NO_TEXT, i, NO_TEXT, NULL, NULL, NO_TEXT};
        list.rows[i] = save;
    }
    if (count >= 0)
        list.rows[count] = last;
    g_menuPages[page].rows = list.rows;
    g_menuPages[page].count = count + 1;
}
static void LoadOpened() {
    static const Row kAutosave = {R_AUTOSAVE, NO_TEXT, 0, NO_TEXT, Game_HaveAutosave, NULL, NO_TEXT};
    static SaveRows list;
    OpenSaveRows(list, P_LOAD, kAutosave);
}
static void SaveOpened() {
    static const Row kNewSave = {R_NEW_SAVE, LABEL(MENU_LABEL_NEW_SAVE), 0, NO_TEXT, NULL, NULL, NO_TEXT};
    static SaveRows list;
    OpenSaveRows(list, P_SAVE, kNewSave);
    Menu_StopNaming();
}
// Page Up and Page Down go by what the screen shows, Home and End to the ends, as today's list has them.
static void SaveListKeys() {
    int n;
    const int *shown = Menu_ShownRows(Menu_TopPage(), &n);
    const int step = Menu_ScrollBar().shown ? Menu_ScrollBar().visible : n;
    const int was = Menu_Position(Menu_TopPage(), Menu_TopRow());
    int at = was;
    if (Host_Pressed(KEY_PGUP))
        at -= step;
    if (Host_Pressed(KEY_PGDN))
        at += step;
    if (Host_Pressed(KEY_HOME))
        at = 0;
    if (Host_Pressed(KEY_END))
        at = n - 1;
    if (at > n - 1)
        at = n - 1;
    if (at < 0)
        at = 0;
    if (at == was || !n)
        return;
    Menu_TopRowTo(shown[at]);
    Menu_Trace("cursor %s", Menu_RowLabel(*Menu_CursorRow(), 0));
}
static const PageHooks kLoadHooks = {LoadOpened, NULL, NULL, NULL, NULL, SaveListKeys, NULL, NULL, NULL, NULL, NULL, NULL};
// While a name is typed, it takes every key.
static const PageHooks kSaveHooks = {SaveOpened, NULL, NULL, Menu_Naming, Menu_NameKeys, SaveListKeys, NULL, NULL, NULL, NULL, NULL, NULL};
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
const Page kMenuGamePages[3] = {
    PAGE(LABEL(MENU_LABEL_GAME_MENU), kMainRows),
    {LABEL(MENU_LABEL_LOAD_GAME), NULL, 0, &kLoadHooks, false},
    {LABEL(MENU_LABEL_SAVE_GAME), NULL, 0, &kSaveHooks, false},
};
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
    Options_RegisterSelftest();
}

// The look door (OPTIONS_LOOK.H). lba2cc's menu has the game font and today's backdrop, the
// game in it dimmed as today's is (Host_DrawBackground), and the prototype's logo.
void Look_BeginFrame() {
    Logo_BeginFrame();
    Canvas_BeginFrame();
}
void Look_GameBehind(float keep) { (void)keep; }
bool Look_LegendCanFit() { return false; }
void Look_OverlayBegin() {}
void Look_OverlayEnd() {}
const U8 *Look_SavePicture(const GameSpot &spot) { return Options_GameSpotPicture(spot); }

// The product's name, never translated.
static const char kProductName[] = "LBA2 Classic Community";
static void DrawProductName(S32 x0, S32 x1, S32 y) {
    Ui_Title(x0, x1, y, kProductName, true);
    Menu_Record("title", kProductName, "", FILL_SHADE, x0, y, x1, y + TEXT_LINE_H).textLeft =
        (x0 + x1 + 1) / 2 - Ui_TextWidthAsIs(kProductName) / 2;
}

// The logo for the name, centred on cx between top and bottom (both included), as wide as its
// height makes it. Without the memory for it, the name.
static void PlaceLogo(S32 x0, S32 y0, S32 x1, S32 y1, bool still) {
    Logo_Place(Canvas_X(x0), Canvas_Y(y0), Canvas_X(x1 + 1) - 1, Canvas_Y(y1 + 1) - 1, Host_TimeMs(), still);
}
static void LogoIntoPicture(S32 x0, S32 y0, S32 x1, S32 y1, float t) {
    Logo_IntoPicture(Canvas_X(x0), Canvas_Y(y0), Canvas_X(x1 + 1) - 1, Canvas_Y(y1 + 1) - 1, t);
}
static void DrawLogo(S32 cx, S32 top, S32 bottom, bool still) {
    if (!Logo_Ready()) {
        DrawProductName(cx - COLUMN_HALF_W, cx + COLUMN_HALF_W, (top + bottom + 1 - TEXT_LINE_H) / 2);
        return;
    }
    const S32 w = (S32)((float)(bottom - top + 1) * Logo_Aspect() + 0.5f), x0 = cx - w / 2;
    PlaceLogo(x0, top, x0 + w - 1, bottom, still);
    Menu_Record("title", kProductName, "", FILL_SHADE, x0, top, x0 + w - 1, bottom).textLeft = x0;
}

// Over a game: the logo in a title's pitch, and at rest (the maintainer, 2026-11-17).
enum { LOGO_ROW_GAP = 8 };
void Look_ProductTitle(S32 x0, S32 x1, S32 firstRow) {
    DrawLogo((x0 + x1 + 1) / 2, firstRow - ROW_PITCH, firstRow - LOGO_ROW_GAP - 1, true);
}

// The mouse pointer is in the frame already, and belongs over the logo and the letters: its pixels
// are taken out, the canvas's with them, so that a pointer moving is not something drawn over the
// logo, and are put back when the logo is painted.
enum { POINTER_ROOM = 64 * 64 };
struct PointerPixels {
    T_BOX box; // x1, y1 past the end
    U8 under[POINTER_ROOM], covers[POINTER_ROOM], canvas[POINTER_ROOM];
    U32 argb[POINTER_ROOM];
};
static bool TakePointer(PointerPixels &p, U32 *argb, U32 pitch, U32 w, U32 h, U8 *canvas, const U8 *palette) {
    if (w != ModeDesiredX || h != ModeDesiredY || !BoxPointer(&p.box, p.under, p.covers, POINTER_ROOM))
        return false;
    int k = 0;
    for (S32 y = p.box.y0; y < p.box.y1; y++) {
        U32 *row = (U32 *)((U8 *)argb + (size_t)y * pitch);
        for (S32 x = p.box.x0; x < p.box.x1; x++, k++) {
            if (!p.covers[k])
                continue;
            const U8 *c = palette + p.under[k] * 3;
            p.argb[k] = row[x];
            p.canvas[k] = canvas[(size_t)y * w + (size_t)x];
            row[x] = 0xff000000u | (U32)c[0] << 16 | (U32)c[1] << 8 | c[2];
            canvas[(size_t)y * w + (size_t)x] = p.under[k];
        }
    }
    return true;
}
static void PutPointerBack(const PointerPixels &p, U32 *argb, U32 pitch, U32 w, U8 *canvas) {
    int k = 0;
    for (S32 y = p.box.y0; y < p.box.y1; y++) {
        U32 *row = (U32 *)((U8 *)argb + (size_t)y * pitch);
        for (S32 x = p.box.x0; x < p.box.x1; x++, k++) {
            if (!p.covers[k])
                continue;
            row[x] = p.argb[k];
            canvas[(size_t)y * w + (size_t)x] = p.canvas[k];
        }
    }
}

void Options_PaintOver(U32 *argb, U32 pitch, U32 w, U32 h, U8 *canvas, const U8 *palette) {
    if (!Options_PaintsOver())
        return;
    // The menu's screen in its own palette: how much of it is left is how far a fade has gone.
    const U8 *full = Options_GameMenuPalette();
    U32 now = 0, all = 0;
    for (int i = 0; i < 3 * 256; i++)
        now += palette[i], all += full[i];
    static PointerPixels pointer;
    const bool taken = TakePointer(pointer, argb, pitch, w, h, canvas, palette);
    const S32 light = all ? (S32)(now * 256 / all) : 256;
    Canvas_Paint(argb, pitch, w, h, canvas, palette, light);
    Logo_Paint(argb, pitch, w, h, canvas, light);
    if (taken)
        PutPointerBack(pointer, argb, pitch, w, canvas);
}
bool Options_PaintsOver(void) { return Logo_Shown() || Canvas_PaintsOver(); }

// Resume Game's opening, once a run: the cursor starts on Resume Game, so a player resuming would
// never see the logo build in. It builds in where the picture goes, rests this long, then fades
// into the picture (the maintainer, 2026-11-18). Enter does not wait for it, and the cursor off
// Resume Game ends it.
enum { OPEN_REST_MS = 1500,
       OPEN_FADE_MS = 500 };
static bool s_openingDue = true;

static S32 s_pictureX, s_pictureY; // where the last one was drawn
static U32 s_pictureW, s_pictureH; // on a screen of this size
void Options_PicturePlace(S32 *x, S32 *y, S32 *w, S32 *h) {
    if (s_pictureW != ModeDesiredX || s_pictureH != ModeDesiredY)
        return;
    *x = Canvas_X(s_pictureX), *y = Canvas_Y(s_pictureY);
    *w = Canvas_X(s_pictureX + SAVE_PICTURE_W) - *x, *h = Canvas_Y(s_pictureY + SAVE_PICTURE_H) - *y;
}

// The picture in 1997's frame (GAMEMENU.CPP DrawScreenSave), centred in its place; the logo has
// the place instead with no picture, and on the game menu off Resume game, whose picture it is.
void Look_PictureBetween(const U8 *pic, S32 x, S32 above, S32 firstRow, bool beforeGame) {
    const S32 frameH = SAVE_PICTURE_H + 2;
    const S32 y = above + 1 + (firstRow - above - 1 - frameH) / 2 + 1;
    const S32 x1 = x + SAVE_PICTURE_W, y1 = y + SAVE_PICTURE_H; // the frame's last column and row
    const S32 cx = x + SAVE_PICTURE_W / 2;
    s_pictureX = x, s_pictureY = y; // the logo's place too: Resume zooms the game out of it
    s_pictureW = ModeDesiredX, s_pictureH = ModeDesiredY;
    const Row *r = Menu_CursorRow();
    const bool onResume = r && r->type == R_GAME && r->arg == M_RESUME;
    if (!pic || (Menu_TopPage() == P_MAIN && !onResume)) {
        if (pic)
            s_openingDue = false;
        DrawLogo(cx, y - 1, y1, false);
        return;
    }
    float fade = 1; // how far the opening has faded into the picture
    if (s_openingDue && beforeGame && onResume && Logo_Ready() && !Options_GameCaptureArmed()) {
        const S32 rested = Logo_SinceBuiltMs(Host_TimeMs()) - OPEN_REST_MS;
        if (rested < 0) {
            DrawLogo(cx, y - 1, y1, false);
            LogoIntoPicture(x - 1, y - 1, x1, y1, -1);
            return;
        }
        fade = (float)rested / OPEN_FADE_MS;
    }
    s_openingDue = fade < 1;
    GamePieces_BackupCorners(x - 1, y - 1, x1, y1);
    Canvas_Picture(x, y, SAVE_PICTURE_W, SAVE_PICTURE_H, pic);
    GamePieces_Frame(x - 1, y - 1, x1, y1);
    Menu_Record("picture", "", "", FILL_SHADE, x - 1, y - 1, x1, y1);
    if (fade < 1) {
        const S32 w = (S32)((float)(y1 - y + 2) * Logo_Aspect() + 0.5f), left = cx - w / 2;
        PlaceLogo(left, y - 1, left + w - 1, y1, false);
        LogoIntoPicture(x - 1, y - 1, x1, y1, fade);
    }
}
