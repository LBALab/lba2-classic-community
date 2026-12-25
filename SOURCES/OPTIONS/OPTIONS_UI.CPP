// lba2cc's answer to the drawing and text doors (OPTIONS_UI.H, OPTIONS_PIECES.H, OPTIONS_LANG.H,
// OPTIONS_TEXT.H): the game font, the 8x8 font, today's menu's frames, shade and plasma, and
// the menu's texts from MENU_LABELS.TSV and MENU_HELP.TSV. The menu prototype answers the same
// headers on its bench (its src/ui.cpp, game_pieces.cpp, lang.cpp, menu_text.cpp), with a
// proportional scale and pad button icons of its own that lba2cc does not take:
// here a chip names its key in the 8x8 font, and the legend is drawn at whole steps.
#include "OPTIONS_LANG.H"
#include "OPTIONS_HOST.H"
#include "OPTIONS_PIECES.H"
#include "OPTIONS_SETTINGS.H" /* S_MASTER ..., the Sound page's settings */
#include "OPTIONS_TEXT.H"
#include "OPTIONS_TRACE.H"
#include "OPTIONS_CANVAS.H"
#include "OPTIONS_FONT.H"
#include "OPTIONS_PADNAMES.H"
#include "OPTIONS_TWINSUN.H"
#include "OPTIONS_UI.H"
#include "OPTIONS_ANSWER.H"

#include "../ANIMTEX.H"
#include "../COMMON.H"      /* ALL_ANGLES, CADRE_RED */
#include "../DIRECTORIES.H" /* GetResPath */
#include "../FLOW.H"
#include "../GAMEMENU.H"
#include "../HQR_NAMES.H"
#include "../INPUT.H" /* MyKey */
#include "../INVENT.H"
#include "../JOYSTICK.H" /* JoystickIsPresent */
#include "../MESSAGE.H"
#include "../RES_MENU.H"   /* Display_BuildEntries */
#include "../RES_SWITCH.H" /* DisplayFullScreen */

#include <GPU/GPURENDERER.H> /* GpuRenderer_IsActive */
#include <POLYGON/POLY.H>
#include <SVGA/CLIP.H>
#include <SVGA/FIL_LINE.H>
#include <SVGA/FONT.H>
#include <SVGA/PLOT.H>
#include <SVGA/SCREEN.H>
#include <SYSTEM/FASTCPY.H>
#include <SYSTEM/MOUSE.H> /* Mouse_IsPresent */
#include <SYSTEM/STRING.H>
#include <SYSTEM/WINDOW.H> /* Window_SupportsWindowedMode */

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

extern U8 Font8x8[]; // LIB386/SVGA/AFFSTR.CPP

// ───────────────────────────── The menu's texts ─────────────────────────────

typedef char LangTablesHoldTheTextRow[(MENU_LANGUAGE_COUNT == LANG_COUNT) ? 1 : -1];

// The tables are UTF-8; the game font draws CP850. Each text is made once, on first use, into
// one pool.
enum { TEXT_POOL = 96 * 1024 };
static char s_pool[TEXT_POOL];
static size_t s_poolUsed;
static const char *s_labels[MENU_LABEL_COUNT][LANG_COUNT];
static const char *s_help[MENU_HELP_COUNT][LANG_COUNT];

// A text that does not fit is cut short, or empty once the pool is full, and traced as a
// problem in every build: the assert alone is gone from a release build.
static const char *ToCp850(const char *utf8) {
    const size_t room = TEXT_POOL - s_poolUsed;
    assert(room > 1 && "the menu's texts fit the pool");
    if (room < 2) {
        Menu_Trace("problem the menu's texts do not fit the pool (TEXT_POOL %d)", (int)TEXT_POOL);
        return "";
    }
    char *out = s_pool + s_poolUsed;
    CopyUtf8ToCp850(out, room, utf8);
    const size_t used = strlen(out) + 1;
    if (used == room)
        Menu_Trace("problem the menu's texts do not fit the pool (TEXT_POOL %d)", (int)TEXT_POOL);
    s_poolUsed += used;
    return out;
}

static void MakeTexts() {
    static bool made;
    if (made)
        return;
    for (int i = 0; i < MENU_LABEL_COUNT; i++)
        for (int l = 0; l < LANG_COUNT; l++)
            s_labels[i][l] = ToCp850(LocalizedMenuLabels[i].lang[l]);
    for (int i = 0; i < MENU_HELP_COUNT; i++)
        for (int l = 0; l < LANG_COUNT; l++)
            s_help[i][l] = ToCp850(LocalizedMenuHelp[i].lang[l]);
    made = true;
}

const char *Lang_Find(const char *english, int lang) {
    if (lang < 0 || lang >= LANG_COUNT || !english)
        return NULL;
    MakeTexts();
    for (int i = 0; i < MENU_HELP_COUNT; i++)
        if (!strcmp(s_help[i][0], english))
            return s_help[i][lang];
    return NULL;
}

const char *Lang_Tr(const char *english, int lang) {
    if (lang <= 0)
        return english;
    const char *t = Lang_Find(english, lang);
    return t ? t : english;
}

const char *Lang_Label(const char *english, int lang) {
    if (lang < 0 || lang >= LANG_COUNT || !english)
        return NULL;
    MakeTexts();
    for (int i = 0; i < MENU_LABEL_COUNT; i++)
        if (!strcmp(s_labels[i][0], english))
            return s_labels[i][lang];
    return NULL;
}

int Lang_Count() { return MENU_HELP_COUNT; }
const char *Lang_Text(int i, int lang) {
    MakeTexts();
    return s_help[i][lang];
}
int Lang_LabelCount() { return MENU_LABEL_COUNT; }
const char *Lang_LabelText(int i, int lang) {
    MakeTexts();
    return s_labels[i][lang];
}

static const char *TrIn(const char *s, int lang);

// A 1997 row's text comes from TEXT.HQR's system bank, as GAMEMENU.CPP takes it: in the
// language the game has loaded, which is the Text language.
static const char *SysText(int num) {
    static char ring[4][256];
    static int at;
    char *out = ring[at++ & 3];
    GetMultiText(num, out);
    return out;
}

const char *MenuText_In(MenuText t, int lang) {
    assert(lang >= 0 && lang < LANG_COUNT && "a Text language");
    switch (t.from) {
    case TEXT_LABEL: {
        assert(t.id < MENU_LABEL_COUNT && "a MENU_LABEL_* id");
        // A row that means something else than another of the same English keeps a prefix
        // before its English ("legend|Back", "camera|Original"); English reads what follows it.
        const char *s = Lang_LabelText(t.id, lang);
        if (lang == 0) {
            size_t word = strcspn(s, "| ");
            if (word > 0 && s[word] == '|')
                return s + word + 1;
        }
        return s;
    }
    case TEXT_HELP:
        assert(t.id < MENU_HELP_COUNT && "a MENU_HELP_* id");
        return Lang_Text(t.id, lang);
    case TEXT_HQR:
        return SysText(t.id);
    case TEXT_RAW:
        return t.s ? t.s : "";
    case TEXT_EN_LABEL:
        return t.s ? TrIn(t.s, lang) : "";
    case TEXT_EN_HELP:
        return t.s ? Lang_Tr(t.s, lang) : "";
    default:
        return "";
    }
}

// ───────────────────────────── The game's pieces ─────────────────────────────

void GamePieces_InitPlasma() { InitPlasmaMenu(); }
void GamePieces_AnimatePlasma() { DoTextureAnimation(); }

// GAMEMENU.CPP DrawFireBar with the bank passed in, at a 1997 row's grain: every box takes the
// pattern as a 550 x 50 row has it and shows the part that fits, so a chip is not a whole
// row's plasma squeezed in, nor a wide row one stretched.
void GamePieces_FireBar(S32 xmin, S32 ymin, S32 xmax, S32 ymax, S32 bank) {
    const S32 u1 = 2 * ((63 << 8) + 250) * (xmax - xmin) / (2 * COLUMN_HALF_W);
    const S32 v1 = ((63 << 8) + 250) * (ymax - ymin) / ROW_H;
    const ScreenClip clip;
    // The filler draws the last row and not the last column.
    xmin = Canvas_X(xmin), ymin = Canvas_Y(ymin), xmax = Canvas_X(xmax), ymax = Canvas_Y(ymax + 1) - 1;
    Struc_Point p[4];
    p[0].Pt_XE = (S16)xmin;
    p[0].Pt_YE = (S16)ymin;
    p[0].Pt_MapU = 0;
    p[0].Pt_MapV = 0;
    p[1].Pt_XE = (S16)xmin;
    p[1].Pt_YE = (S16)ymax;
    p[1].Pt_MapU = 0;
    p[1].Pt_MapV = (U16)v1;
    p[2].Pt_XE = (S16)xmax;
    p[2].Pt_YE = (S16)ymax;
    p[2].Pt_MapU = (U16)u1;
    p[2].Pt_MapV = (U16)v1;
    p[3].Pt_XE = (S16)xmax;
    p[3].Pt_YE = (S16)ymin;
    p[3].Pt_MapU = (U16)u1;
    p[3].Pt_MapV = 0;
    RepMask = 0x3f3f;
    SelectPlasmaBank((U8)bank);
    FixePlasmaPtrMap();
    Fill_Poly(POLY_TEXTURE, 0, 4, p);
}

// INVENT.CPP BackupAngles and RestoreAngles read and write the corners' pixels unchecked: a
// box partly off the canvas (a row scrolled under an edge) keeps its corners as they are.
static bool s_anglesKept;

static bool AnglesFit(S32 x0, S32 y0, S32 x1, S32 y1) {
    return x0 >= 0 && y0 >= 0 && x1 < (S32)Canvas_W() && y1 < (S32)Canvas_H() && x1 - x0 >= 10 && y1 - y0 >= 10;
}

// The same at another scale, where the frame is not a pixel wide: the squares of the corner pixels
// outside its curve, five on the first row, then 3, 2, 1 and 1.
enum { CORNER = 5,
       CORNER_ROOM = 64 }; // on the screen, a scale of 12
static U8 s_corners[4][CORNER_ROOM * CORNER_ROOM];

static void Corners(S32 x0, S32 y0, S32 x1, S32 y1, bool putBack) {
    static const S32 kOutside[CORNER] = {5, 3, 2, 1, 1};
    for (int c = 0; c < 4; c++) {
        const bool right = (c & 1) != 0, low = (c & 2) != 0;
        const S32 left = Canvas_X(right ? x1 - CORNER + 1 : x0), top = Canvas_Y(low ? y1 - CORNER + 1 : y0);
        for (S32 j = 0; j < CORNER; j++) {
            const S32 y = low ? y1 - j : y0 + j, n = kOutside[j];
            const S32 from = Canvas_X(right ? x1 - n + 1 : x0), to = Canvas_X(right ? x1 + 1 : x0 + n);
            for (S32 py = Canvas_Y(y); py < Canvas_Y(y + 1); py++) {
                if (py - top >= CORNER_ROOM || to - left > CORNER_ROOM)
                    continue;
                U8 *kept = s_corners[c] + (py - top) * CORNER_ROOM + (from - left), *log = (U8 *)Log + TabOffLine[py] + from;
                memcpy(putBack ? log : kept, putBack ? kept : log, (size_t)(to - from));
            }
        }
    }
}

void GamePieces_BackupCorners(S32 x0, S32 y0, S32 x1, S32 y1) {
    s_anglesKept = AnglesFit(x0, y0, x1, y1);
    if (!s_anglesKept)
        return;
    if (Canvas_Plain())
        BackupAngles(x0, y0, x1, y1);
    else
        Corners(x0, y0, x1, y1, false);
}

// As today's menu frames a row (DrawOneChoice): the corners kept before the fill, the frame,
// then the corners put back.
void GamePieces_Frame(S32 x0, S32 y0, S32 x1, S32 y1, bool red) {
    const U32 type = ALL_ANGLES | (red ? CADRE_RED : 0);
    const bool kept = s_anglesKept && AnglesFit(x0, y0, x1, y1);
    s_anglesKept = false;
    if (Canvas_Plain()) {
        DrawCadre(x0, y0, x1, y1, type);
        if (kept)
            RestoreAngles(x0, y0, x1, y1);
        return;
    }
    if (kept)
        Corners(x0, y0, x1, y1, true);
    for (int c = 0; c < 4; c++) {
        const S32 x = c & 1 ? x1 - CORNER + 1 : x0, y = c & 2 ? y1 - CORNER + 1 : y0;
        for (Ink ink(x, y, x + CORNER - 1, y + CORNER - 1); ink.Pass();)
            DrawCadre(x0, y0, x1, y1, type);
    }
    const S32 up = red ? COUL_UP_RED : COUL_UP_BLUE, down = red ? COUL_DOWN_RED : COUL_DOWN_BLUE;
    Canvas_Line(x0 + CORNER, y0, x1 - CORNER, y0, up);
    Canvas_Line(x0, y0 + CORNER, x0, y1 - CORNER, up);
    Canvas_Line(x1, y0 + CORNER, x1, y1 - CORNER, down);
    Canvas_Line(x0 + CORNER, y1, x1 - CORNER, y1, down);
}

void GamePieces_Shade(S32 x0, S32 y0, S32 x1, S32 y1, S32 level) {
    if (x0 > ClipXMax || x1 < ClipXMin || y0 > ClipYMax || y1 < ClipYMin)
        return;
    const ScreenClip clip;
    x0 = Canvas_X(x0), y0 = Canvas_Y(y0), x1 = Canvas_X(x1 + 1) - 1, y1 = Canvas_Y(y1 + 1) - 1;
    ShadeBoxBlk(x0 < ClipXMin ? ClipXMin : x0, y0 < ClipYMin ? ClipYMin : y0, x1 > ClipXMax ? ClipXMax : x1,
                y1 > ClipYMax ? ClipYMax : y1, level);
}

// ───────────────────────────── Rows, panels and text ─────────────────────────────

void Ui_RowBackground(S32 x0, S32 y0, S32 x1, S32 y1, RowFill fill) {
    GamePieces_BackupCorners(x0, y0, x1, y1);
    switch (fill) {
    case FILL_CURSOR:
        GamePieces_FireBar(x0, y0, x1, y1, PLASMA_CURSOR);
        break;
    case FILL_CURRENT:
        GamePieces_FireBar(x0, y0, x1, y1, PLASMA_CURRENT);
        break;
    default:
        GamePieces_Shade(x0, y0, x1, y1, MENU_SHADE_LVL);
        break;
    }
    GamePieces_Frame(x0, y0, x1, y1);
}

void Ui_Panel(S32 x0, S32 y0, S32 x1, S32 y1, S32 level) {
    GamePieces_BackupCorners(x0, y0, x1, y1);
    GamePieces_Shade(x0, y0, x1, y1, level);
    GamePieces_Frame(x0, y0, x1, y1);
}

// The game-font texts are drawn and measured in the Text language. A text with letters that
// has no translation is drawn as it is and noted.
static int s_lang;

enum { MISSED_MAX = 64,
       MISSED_LEN = 256 };
static char s_missed[MISSED_MAX][MISSED_LEN];
static int s_missedCount;

static void NoteMissed(const char *s) {
    int at = 0;
    while (at < s_missedCount && strcmp(s_missed[at], s) < 0)
        at++;
    if ((at < s_missedCount && !strcmp(s_missed[at], s)) || s_missedCount == MISSED_MAX)
        return;
    memmove(s_missed[at + 1], s_missed[at], (size_t)(s_missedCount - at) * MISSED_LEN);
    snprintf(s_missed[at], MISSED_LEN, "%s", s);
    s_missedCount++;
}

int Ui_MissedCount() { return s_missedCount; }
const char *Ui_MissedAt(int i) { return s_missed[i]; }
void Ui_ClearMissed() { s_missedCount = 0; }

void Ui_SetLang(int lang) { s_lang = lang; }
int Ui_Lang() { return s_lang; }

// What a translation has nothing to do with: no letters, or a number first.
static bool HasLetters(const char *s) {
    if (*s >= '0' && *s <= '9')
        return false;
    for (; *s; s++)
        if ((*s >= 'A' && *s <= 'Z') || (*s >= 'a' && *s <= 'z'))
            return true;
    return false;
}

static const char *TrWhole(const char *s, int lang) {
    const char *t = Lang_Label(s, lang);
    if (t)
        return t;
    if (HasLetters(s))
        NoteMissed(s);
    return s;
}

// A text named by its English, in a language: the Text language for what is drawn, another
// for a caller that names one (MenuText_In).
static const char *TrIn(const char *s, int lang) {
    if (lang <= 0 || !s)
        return s;
    const char *t = Lang_Label(s, lang);
    if (t)
        return t;
    // A marked text, "Name (current)": the text and the mark each on its own.
    static const char *const kMarks[] = {"(current)", "(changed)", "(native)"};
    const size_t n = strlen(s);
    for (size_t k = 0; k < sizeof kMarks / sizeof kMarks[0]; k++) {
        const size_t m = strlen(kMarks[k]);
        if (n > m + 1 && s[n - m - 1] == ' ' && !strcmp(s + n - m, kMarks[k])) {
            static char marked[4][256];
            static int at;
            char *out = marked[at++ & 3];
            char name[256];
            snprintf(name, sizeof name, "%.*s", (int)(n - m - 1), s);
            snprintf(out, sizeof marked[0], "%s %s", TrIn(name, lang), TrWhole(kMarks[k], lang));
            return out;
        }
    }
    // A one-column row, "Label: Value": each side on its own.
    const char *colon = strstr(s, ": ");
    if (!colon)
        return TrWhole(s, lang);
    static char ring[8][256];
    static int next;
    char *out = ring[next++ & 7];
    char label[256];
    snprintf(label, sizeof label, "%.*s", (int)(colon - s), s);
    snprintf(out, sizeof ring[0], "%s: %s", TrWhole(label, lang), TrWhole(colon + 2, lang));
    return out;
}

const char *Ui_Tr(const char *s) { return TrIn(s, s_lang); }

// The Font row's choice, for text and small words; chips, More options' table and the console keep
// the 8x8 font (decided 2026-11-12).
static bool InZilla() { return MenuFont == MENU_FONT_ZILLA; }

S32 Ui_GameFontWidth(const char *s) { return SizeFont((char *)s); }
S32 Ui_TextWidthAsIs(const char *s) { return InZilla() ? Zilla_Width(s, ZILLA_CAP) : Ui_GameFontWidth(s); }
S32 Ui_TextInkWidthAsIs(const char *s) {
    if (InZilla())
        return Zilla_InkWidth(s, ZILLA_CAP);
    return s[0] ? SizeFont((char *)s) - InterLeave : 0;
}

void Ui_TextAsIs(S32 x, S32 y, const char *s, U8 colour) {
    if (InZilla()) {
        Zilla_Draw(x, y + ZILLA_BASELINE, s, 0, (S32)strlen(s), ZILLA_CAP, colour);
        return;
    }
    for (Ink ink(x, y, x + SizeFont((char *)s), y + TEXT_LINE_H); ink.Pass();) {
        ColorFont(colour);
        Font(x, y, (char *)s);
    }
}

// The 1997 swing (GAMEMENU.CPP DrawOneChoice): text wider than its room is clipped to it, and
// under the cursor it slides left until its end shows, then back, at 48 px a second.
enum { SWING_PX_PER_S = 48 };
static char s_swingText[256];
static U32 s_swingStart;

S32 Ui_TextInRoom(S32 x, S32 right, S32 y, const char *s, U8 colour, bool swing) {
    const S32 w = Ui_TextWidthAsIs(s), room = right - x + 1;
    if (w <= room) {
        Ui_TextAsIs(x, y, s, colour);
        return w;
    }
    S32 off = 0;
    if (swing) {
        if (strcmp(s, s_swingText) != 0) {
            snprintf(s_swingText, sizeof s_swingText, "%s", s);
            s_swingStart = Host_TimeMs();
        }
        const S32 travel = w - room;
        const S32 d = (S32)((Host_TimeMs() - s_swingStart) * SWING_PX_PER_S / 1000) % (2 * travel);
        off = d <= travel ? -d : -(2 * travel - d);
    }
    const ClipSave clip;
    SetClip(x > ClipXMin ? x : ClipXMin, ClipYMin, right < ClipXMax ? right : ClipXMax, ClipYMax);
    Ui_TextAsIs(x + off, y, s, colour);
    clip.Restore();
    return w;
}

S32 Ui_TextWidth(const char *s) { return Ui_TextWidthAsIs(Ui_Tr(s)); }
S32 Ui_TextInkWidth(const char *s) { return Ui_TextInkWidthAsIs(Ui_Tr(s)); }
void Ui_Text(S32 x, S32 y, const char *s, U8 colour) { Ui_TextAsIs(x, y, Ui_Tr(s), colour); }

void Ui_TextShadow(S32 x, S32 y, const char *s, U8 colour) {
    Ui_Text(x + 2, y + 4, s, INK_BLACK);
    Ui_Text(x, y, s, colour);
}

static S32 s_backRight;
static bool s_titled;
static S32 s_titleX0, s_titleY;

void Ui_SetBackRight(S32 x1) { s_backRight = x1; }

bool Ui_FirstTitle(S32 *x0, S32 *y) {
    *x0 = s_titleX0, *y = s_titleY;
    return s_titled;
}

static char s_titleSwingText[256];
static U32 s_titleSwingStart;

// Centred on its span, clear of the corner Back; too wide for its room, it swings in it.
S32 Ui_Title(S32 x0, S32 x1, S32 y, const char *s, bool asIs) {
    if (!asIs)
        s = Ui_Tr(s);
    if (!s_titled) {
        s_titled = true;
        s_titleX0 = x0, s_titleY = y;
    }
    const S32 w = Ui_TextWidthAsIs(s);
    const S32 from = s_backRight > 0 && s_backRight + 16 > x0 ? s_backRight + 16 : x0;
    S32 x = (x0 + x1 + 1) / 2 - w / 2;
    if (x < from)
        x = (from + x1 + 1) / 2 - w / 2;
    if (x >= from) {
        Ui_TextAsIs(x + 4, y + 4, s, INK_BLACK);
        Ui_TextAsIs(x, y, s, INK_WHITE);
        return y + ROW_PITCH;
    }
    if (strcmp(s, s_titleSwingText) != 0) {
        snprintf(s_titleSwingText, sizeof s_titleSwingText, "%s", s);
        s_titleSwingStart = Host_TimeMs();
    }
    const S32 travel = w - (x1 - from + 1);
    const S32 d = (S32)((Host_TimeMs() - s_titleSwingStart) * SWING_PX_PER_S / 1000) % (2 * travel);
    const S32 off = d <= travel ? -d : -(2 * travel - d);
    const ClipSave clip;
    SetClip(from > ClipXMin ? from : ClipXMin, ClipYMin, x1 + 4 < ClipXMax ? x1 + 4 : ClipXMax, ClipYMax);
    Ui_TextAsIs(from + off + 4, y + 4, s, INK_BLACK);
    Ui_TextAsIs(from + off, y, s, INK_WHITE);
    clip.Restore();
    return y + ROW_PITCH;
}

static void Triangle(S32 tipX, S32 yc, S32 dir, U8 colour) {
    const S32 far = tipX - dir * 9;
    for (Ink ink(tipX < far ? tipX : far, yc - 9, tipX > far ? tipX : far, yc + 9); ink.Pass();)
        for (S32 i = 0; i < 10; i++) {
            const S32 x = tipX - dir * i;
            Line(x, yc - i, x, yc + i, colour);
        }
}

void Ui_Arrow(S32 tipX, S32 yc, S32 dir) {
    Triangle(tipX + 1, yc + 2, dir, INK_BLACK);
    Triangle(tipX, yc, dir, INK_WHITE);
}

void Ui_ChangeMarks(S32 leftX, S32 rightX, S32 yc) {
    Triangle(leftX + 1, yc + 2, -1, INK_BLACK);
    Triangle(rightX + 1, yc + 2, +1, INK_BLACK);
    Triangle(leftX, yc, -1, INK_WHITE);
    Triangle(rightX, yc, +1, INK_WHITE);
}

void Ui_Steps(S32 xRight, S32 yc, S32 count, S32 lit, S32 *outLeft) {
    const S32 w = 22, h = 20, gap = 6;
    const S32 x = xRight + 1 - count * w - (count - 1) * gap;
    if (outLeft)
        *outLeft = x;
    for (S32 i = 0; i < count; i++) {
        const S32 x0 = x + i * (w + gap), y0 = yc - h / 2;
        const S32 x1 = x0 + w - 1, y1 = y0 + h - 1;
        if (i < lit)
            GamePieces_FireBar(x0 + 1, y0 + 1, x1, y1 - 1, PLASMA_SLIDER);
        else
            GamePieces_Shade(x0 + 1, y0 + 1, x1 - 1, y1 - 1, 4);
        Canvas_Line(x0, y0, x1, y0, COUL_UP_BLUE);
        Canvas_Line(x0, y0, x0, y1, COUL_UP_BLUE);
        Canvas_Line(x1, y0 + 1, x1, y1, COUL_DOWN_BLUE);
        Canvas_Line(x0 + 1, y1, x1, y1, COUL_DOWN_BLUE);
    }
}

// ───────────────────────────── The 8x8 font, words and chips ─────────────────────────────

S32 Ui_SmallWidth(const char *s, S32 scale) { return (S32)strlen(s) * 8 * scale; }

static void SmallInLog(S32 x, S32 y, const char *s, U8 colour, S32 scale) {
    U8 *log = (U8 *)Log;
    for (; *s; s++, x += 8 * scale) {
        const U8 *glyph = &Font8x8[(U8)*s * 8];
        for (S32 row = 0; row < 8; row++) {
            const U8 bits = glyph[row];
            for (S32 col = 0; col < 8; col++) {
                if (!(bits & (0x80 >> col)))
                    continue;
                for (S32 dy = 0; dy < scale; dy++) {
                    const S32 py = y + row * scale + dy;
                    if (py < ClipYMin || py > ClipYMax)
                        continue;
                    for (S32 dx = 0; dx < scale; dx++) {
                        const S32 px = x + col * scale + dx;
                        if (px >= ClipXMin && px <= ClipXMax)
                            log[TabOffLine[py] + px] = colour;
                    }
                }
            }
        }
    }
}

void Ui_Small(S32 x, S32 y, const char *s, U8 colour, S32 scale) {
    for (Ink ink(x, y, x + Ui_SmallWidth(s, scale) - 1, y + 8 * scale - 1); ink.Pass();)
        SmallInLog(x, y, s, colour, scale);
}

S32 Ui_WordWidth(const char *s, S32 scale) {
    return InZilla() ? Zilla_Width(s, ZILLA_SMALL_CAP * scale) : Ui_SmallWidth(s, scale);
}
void Ui_Word(S32 x, S32 y, const char *s, U8 colour, S32 scale) {
    if (InZilla()) // the 8x8 font's capitals stand on its cell's seventh row
        Zilla_Draw(x, y + ZILLA_SMALL_CAP * scale, s, 0, (S32)strlen(s), ZILLA_SMALL_CAP * scale, colour);
    else
        Ui_Small(x, y, s, colour, scale);
}

// The columns of s's ink in the 8x8 font, at 1x; false when it has none.
static bool InkColumns(const char *s, S32 *left, S32 *right) {
    S32 l = -1, r = -1;
    for (S32 i = 0; s[i]; i++)
        for (S32 row = 0; row < 8; row++) {
            const U8 bits = Font8x8[(U8)s[i] * 8 + row];
            for (S32 col = 0; col < 8; col++)
                if (bits & (0x80 >> col)) {
                    if (l < 0 || i * 8 + col < l)
                        l = i * 8 + col;
                    if (i * 8 + col > r)
                        r = i * 8 + col;
                }
        }
    *left = l, *right = r;
    return l >= 0;
}

// The rows a capital takes ('H'): a chip centres these, so every chip keeps one baseline.
static void CapRows(S32 *top, S32 *bottom) {
    S32 t = -1, b = -1;
    for (S32 row = 0; row < 8; row++)
        if (Font8x8['H' * 8 + row]) {
            if (t < 0)
                t = row;
            b = row;
        }
    *top = t < 0 ? 0 : t, *bottom = b < 0 ? 7 : b;
}

static void CentreInk(S32 x, S32 y, S32 w, S32 h, const char *s, S32 scale, S32 *tx, S32 *ty) {
    S32 l, r, t, b;
    if (!InkColumns(s, &l, &r))
        l = 0, r = Ui_SmallWidth(s, 1) - 1;
    CapRows(&t, &b);
    *tx = x + (w - (r - l + 1) * scale) / 2 - l * scale;
    *ty = y + (h - (b - t + 1) * scale) / 2 - t * scale;
}

static ChipBox s_chips[64];
static int s_chipCount;

void Ui_BeginFrame() {
    s_chipCount = 0;
    s_titled = false;
}

int Ui_ChipBoxes(const ChipBox **out) {
    *out = s_chips;
    return s_chipCount;
}

static void NoteChip(S32 x0, S32 y0, S32 x1, S32 y1, const char *key, S32 scale, bool plain, bool legend, int pad) {
    if (s_chipCount >= (int)(sizeof s_chips / sizeof s_chips[0]))
        return;
    ChipBox &c = s_chips[s_chipCount++];
    c.x0 = x0, c.y0 = y0, c.x1 = x1, c.y1 = y1, c.scale = scale, c.plain = plain, c.legend = legend, c.pad = pad;
    snprintf(c.key, sizeof c.key, "%s", key);
}

S32 Ui_KeyChipHeight(S32 scale) { return 8 * scale + 4 * scale; }

S32 Ui_ChipWidth(const char *key, S32 scale, int pad) {
    const char *and_ = strchr(key, CHIP_AND[0]);
    if (and_) {
        char first[32];
        snprintf(first, sizeof first, "%.*s", (int)(and_ - key), key);
        return Ui_ChipWidth(first, scale, pad) + CHIP_AND_GAP * scale + Ui_ChipWidth(and_ + 1, scale, pad);
    }
    if (strlen(key) == 1) // a one-letter key is square, as a keycap
        return Ui_KeyChipHeight(scale);
    return Ui_SmallWidth(key, scale) + 8 * scale;
}

int g_menuRoleInk = 1;

// The Xbox pad's A green and B red, so Enter and Esc read as the pad's A and B do.
enum { INK_ROLE_CONFIRM = 140,
       INK_ROLE_BACK = 74 };

bool Ui_IsRoleInk(U8 c) { return c == INK_ROLE_CONFIRM || c == INK_ROLE_BACK; }

static U8 ChipInk(bool lit, int roles) {
    if (!lit && g_menuRoleInk && roles == CHIP_ROLE_CONFIRM)
        return INK_ROLE_CONFIRM;
    if (!lit && g_menuRoleInk && roles == CHIP_ROLE_BACK)
        return INK_ROLE_BACK;
    return lit ? INK_WHITE : INK_CONFIG_MENU;
}

static void ChipBody(S32 x, S32 y, S32 x1, S32 y1, bool cadre, bool lit) {
    if (cadre)
        GamePieces_BackupCorners(x, y, x1, y1);
    if (lit)
        GamePieces_FireBar(x + 1, y + 1, x1, y1 - 1, PLASMA_CURRENT);
    else
        GamePieces_Shade(x + 1, y + 1, x1 - 1, y1 - 1, MENU_SHADE_LVL);
    if (cadre) {
        GamePieces_Frame(x, y, x1, y1);
    } else {
        Canvas_Line(x + 2, y, x1 - 2, y, COUL_UP_BLUE);
        Canvas_Line(x, y + 2, x, y1 - 2, COUL_UP_BLUE);
        Canvas_Line(x1, y + 2, x1, y1 - 2, COUL_DOWN_BLUE);
        Canvas_Line(x + 2, y1, x1 - 2, y1, COUL_DOWN_BLUE);
        Canvas_Line(x + 1, y + 1, x + 1, y + 1, COUL_UP_BLUE);
        Canvas_Line(x + 1, y1 - 1, x + 1, y1 - 1, COUL_UP_BLUE);
        Canvas_Line(x1 - 1, y + 1, x1 - 1, y + 1, COUL_DOWN_BLUE);
        Canvas_Line(x1 - 1, y1 - 1, x1 - 1, y1 - 1, COUL_DOWN_BLUE);
    }
}

S32 Ui_Chip(S32 x, S32 y, const char *key, S32 scale, bool lit, int pad, int roles) {
    const char *and_ = strchr(key, CHIP_AND[0]);
    if (and_) {
        char first[32];
        snprintf(first, sizeof first, "%.*s", (int)(and_ - key), key);
        const S32 w = Ui_Chip(x, y, first, scale, lit, pad, roles & 3) + CHIP_AND_GAP * scale;
        return w + Ui_Chip(x + w, y, and_ + 1, scale, lit, pad, roles >> 2 & 3);
    }
    const S32 w = Ui_ChipWidth(key, scale, pad), h = Ui_KeyChipHeight(scale);
    const S32 x1 = x + w - 1, y1 = y + h - 1;
    ChipBody(x, y, x1, y1, scale > 1, lit);
    S32 tx, ty;
    CentreInk(x, y, w, h, key, scale, &tx, &ty);
    Ui_Small(tx, ty, key, ChipInk(lit, roles), scale);
    NoteChip(x, y, x1, y1, key, scale, !lit, true, pad);
    return w;
}

// The prototype's legend at a fitted size needs its proportional scale; here a fitted chip or
// word is drawn at the nearer whole step. The legend asks only when Look_LegendCanFit says so.
static S32 WholeStep(float f) { return f >= 1.5f ? 2 : 1; }

void Ui_ChipFit(float x, float y, const char *key, float f, bool lit, int pad, int roles) {
    Ui_Chip((S32)lrintf(x), (S32)lrintf(y), key, WholeStep(f), lit, pad, roles);
}

void Ui_WordFit(S32 x, S32 y, const char *s, U8 colour, float f) { Ui_Word(x, y, s, colour, WholeStep(f)); }

bool Ui_KeyChip(S32 x, S32 y, S32 w, const char *name, S32 scale, ChipFill fill, bool red, int pad) {
    const S32 h = Ui_KeyChipHeight(scale);
    const S32 x1 = x + w - 1, y1 = y + h - 1;
    if (fill == CHIP_CURSOR)
        GamePieces_FireBar(x + 1, y + 1, x1, y1 - 1, PLASMA_CURSOR);
    else if (fill == CHIP_WAITING)
        GamePieces_FireBar(x + 1, y + 1, x1, y1 - 1, PLASMA_CURRENT);
    else
        GamePieces_Shade(x + 1, y + 1, x1 - 1, y1 - 1, MENU_SHADE_LVL);
    const U8 up = red ? COUL_UP_RED : COUL_UP_BLUE, down = red ? COUL_DOWN_RED : COUL_DOWN_BLUE;
    Canvas_Line(x, y, x1, y, up);
    Canvas_Line(x, y, x, y1, up);
    Canvas_Line(x1, y + 1, x1, y1, down);
    Canvas_Line(x + 1, y1, x1, y1, down);

    const bool empty = !name || !name[0];
    const char *text = empty ? "......" : name;
    const S32 inner = w - 8 * scale;
    const S32 tw = Ui_SmallWidth(text, scale);
    S32 tx, ty;
    CentreInk(x, y, w, h, text, scale, &tx, &ty);
    if (tw > inner)
        tx = x + 4 * scale;
    const U8 ink = fill != CHIP_SHADE ? INK_WHITE : empty ? INK_DISABLED
                                                          : INK_CONFIG_MENU;
    const ClipSave clip;
    SetClip(x + 2, y + 1, x1 - 2, y1 - 1);
    Ui_Small(tx, ty, text, ink, scale);
    clip.Restore();
    if (tw <= inner && !empty)
        NoteChip(x, y, x1, y1, text, scale, fill == CHIP_SHADE, false, pad);
    return tw <= inner;
}

// ───────────────────────────── The voice ─────────────────────────────

void MenuVoice_Say(MenuVoice &v, const char *text, bool typed) {
    if (strcmp(v.text, text) == 0 && v.typed == typed)
        return;
    strncpy(v.text, text, sizeof v.text - 1);
    v.text[sizeof v.text - 1] = 0;
    v.start = Host_TimeMs();
    v.typed = typed;
    v.page = 0;
}

// Word wrap into lines of the game font, as the dialogue does. "@P" (a word of its own, as in
// TEXT.HQR) ends the line and starts a new window: newPage[l] is set on the line after it.
static bool PageBreakAt(const char *p, const char *text) {
    return p[0] == '@' && p[1] == 'P' && (p[2] == ' ' || p[2] == 0) && (p == text || p[-1] == ' ');
}

static S32 Wrap(const char *text, S32 width, const char **starts, S32 *lens, S32 maxLines, bool *newPage) {
    S32 lines = 0;
    const char *p = text;
    bool pending = false;
    while (*p && lines < maxLines) {
        for (;;) {
            if (*p == ' ') {
                p++;
            } else if (PageBreakAt(p, text)) {
                pending = true;
                p += 2;
            } else {
                break;
            }
        }
        if (!*p)
            break;
        const char *lineStart = p, *lastBreak = NULL;
        char buf[512];
        S32 n = 0;
        bool over = false;
        while (p[n] && !PageBreakAt(p + n, text) && n + 2 < (S32)sizeof buf) {
            memcpy(buf, lineStart, (size_t)n + 1);
            buf[n + 1] = 0;
            if (Ui_TextWidthAsIs(buf) > width) {
                over = true;
                break;
            }
            if (p[n] == ' ')
                lastBreak = p + n;
            n++;
        }
        S32 len = n;
        if (over && lastBreak)
            len = (S32)(lastBreak - lineStart);
        while (len > 0 && lineStart[len - 1] == ' ')
            len--;
        starts[lines] = lineStart;
        lens[lines] = len;
        if (newPage)
            newPage[lines] = lines > 0 && pending;
        pending = false;
        lines++;
        p = lineStart + (len > 0 ? len : n > 0 ? n
                                               : 1);
    }
    return lines;
}

S32 MenuVoice_Lines(const char *text, S32 width) {
    const char *starts[VOICE_MAX_LINES];
    S32 lens[VOICE_MAX_LINES];
    return Wrap(text, width, starts, lens, VOICE_MAX_LINES, NULL);
}

static S32 Windows(const bool *newPage, S32 all, S32 maxLines, S32 *first) {
    S32 pages = 0;
    for (S32 l = 0; l < all; l++)
        if (l == 0 || newPage[l] || l - first[pages - 1] >= maxLines)
            first[pages++] = l;
    first[pages] = all;
    return pages > 0 ? pages : 1;
}

static const char kEllipsis[] = "...";

static S32 Layout(const char *text, S32 width, S32 maxLines, const char **starts, S32 *lens, bool *newPage,
                  S32 *first, S32 *all) {
    *all = Wrap(text, width, starts, lens, VOICE_MAX_LINES, newPage);
    S32 pages = Windows(newPage, *all, maxLines, first);
    if (pages > 1) {
        *all = Wrap(text, width - Ui_TextWidthAsIs(kEllipsis), starts, lens, VOICE_MAX_LINES, newPage);
        pages = Windows(newPage, *all, maxLines, first);
    }
    return pages;
}

S32 MenuVoice_Pages(const char *text, S32 width, S32 maxLines) {
    const char *starts[VOICE_MAX_LINES];
    S32 lens[VOICE_MAX_LINES], first[VOICE_MAX_LINES + 1], all;
    bool newPage[VOICE_MAX_LINES];
    return Layout(text, width, maxLines < 1 ? 1 : maxLines, starts, lens, newPage, first, &all);
}

static S32 s_lastPage, s_lastPages;

void MenuVoice_LastPage(S32 *page, S32 *pages) {
    *page = s_lastPage;
    *pages = s_lastPages;
}

// Letters are typed one per 20 ms; a letter takes 13 steps of the colour ramp to settle.
enum { MS_PER_LETTER = 20,
       RAMP_STEPS = 13 };

bool MenuVoice_Turn(MenuVoice &v) {
    if (s_lastPages < 2)
        return false;
    v.page = (s_lastPage + 1) % s_lastPages;
    v.start = Host_TimeMs();
    return true;
}

S32 MenuVoice_Draw(const MenuVoice &v, S32 x0, S32 y0, S32 width, S32 maxLines, S32 *needed) {
    const char *starts[VOICE_MAX_LINES];
    S32 lens[VOICE_MAX_LINES], firsts[VOICE_MAX_LINES + 1];
    bool newPage[VOICE_MAX_LINES];
    if (maxLines > VOICE_MAX_LINES)
        maxLines = VOICE_MAX_LINES;
    if (maxLines < 1)
        maxLines = 1;
    S32 all;
    const S32 pages = Layout(v.text, width, maxLines, starts, lens, newPage, firsts, &all);
    if (needed)
        *needed = all;
    if (all == 0)
        firsts[1] = 0;

    const S32 elapsed = (S32)(Host_TimeMs() - v.start);
    const S32 page = v.page < pages ? v.page : pages - 1;
    s_lastPage = page;
    s_lastPages = pages;

    const S32 first = firsts[page];
    S32 lines = firsts[page + 1] - first;
    if (lines < 0)
        lines = 0;

    // "..." before a window after the first, and after one with more to come.
    static char marked[VOICE_MAX_LINES][300];
    if (pages > 1 && lines > 0) {
        for (S32 l = 0; l < lines; l++) {
            const char *src = starts[first + l];
            S32 n = lens[first + l] < 280 ? lens[first + l] : 280;
            char *out = marked[l];
            S32 o = 0;
            if (l == 0 && page > 0) {
                memcpy(out, kEllipsis, 3);
                o = 3;
            }
            if (l == lines - 1 && page + 1 < pages && n > 0 && src[n - 1] == '.')
                n--;
            memcpy(out + o, src, (size_t)n);
            o += n;
            if (l == lines - 1 && page + 1 < pages) {
                memcpy(out + o, kEllipsis, 3);
                o += 3;
            }
            out[o] = 0;
            starts[first + l] = out;
            lens[first + l] = o;
        }
    }

    S32 total = 0;
    for (S32 i = first; i < first + lines; i++)
        total += lens[i];
    const S32 shown = v.typed ? elapsed / MS_PER_LETTER : total + RAMP_STEPS;

    S32 index = 0;
    for (S32 l = 0; l < lines; l++) {
        S32 x = x0;
        const S32 y = y0 + l * TEXT_LINE_H;
        const char *line = starts[first + l];
        char alone[300]; // the line without what follows it, whose kerning is none of its own
        snprintf(alone, sizeof alone, "%.*s", (int)lens[first + l], line);
        for (S32 i = 0; i < lens[first + l]; i++, index++) {
            if (index >= shown)
                return lines;
            const char c = line[i];
            S32 age = shown - 1 - index;
            if (age > RAMP_STEPS - 1)
                age = RAMP_STEPS - 1;
            if (InZilla()) {
                if (c != ' ') {
                    Zilla_Draw(x0 + 2, y + 4 + ZILLA_BASELINE, alone, i, 1, ZILLA_CAP, INK_BLACK);
                    Zilla_Draw(x0, y + ZILLA_BASELINE, alone, i, 1, ZILLA_CAP, (U8)(DIALOGUE_HERO * 16 + age));
                }
                continue;
            }
            char one[2] = {c, 0};
            const S32 wide = SizeFont(one);
            S32 step = 0;
            for (Ink ink(x, y, x + 2 + wide, y + 4 + TEXT_LINE_H); ink.Pass();) {
                if (c != ' ') {
                    ColorFont(INK_BLACK);
                    CarFont(x + 2, y + 4, (U8)c);
                    ColorFont(DIALOGUE_HERO * 16 + age);
                }
                step = CarFont(x, y, (U8)c);
            }
            x += step ? step : wide;
        }
    }
    return lines;
}

// ───────────────────────────── The game's own state ─────────────────────────────
// What the host and the loop read of the game (OPTIONS_ANSWER.H): here, so this is the menu's one
// file that reads it, through the module headers declaring it (INPUT.H, RES_SWITCH.H, GAMEMENU.H,
// MESSAGE.H).
// OPTIONS_HOST.CPP and OPTIONS_RUN.CPP include INPUT.H too, for the input calls; they ask for MyKey
// through Options_GameKey all the same.

S32 Options_GameKey(void) { return MyKey; }
S32 Options_TakeCapture(void) { return GameMenu_TakeArmedCapture(); }
// As today's Sound page asks it (GereVolumeMenu): with no speech in the data, no Voices row;
// the demo's Sound page never has one.
bool Options_GameSpeaks(void) {
#ifdef DEMO
    return false;
#else
    return FlagSpeak != 0;
#endif
}

// The copy has voices in at least one language (InitLanguage looked): the demo and a copy
// installed without voices have none, and nothing to choose.
bool Options_GameHasVoices(void) {
#if defined(DEMO) || !defined(CDROM)
    return false;
#else
    return VoiceLanguagesPresentCount() > 0;
#endif
}

// Today's Sound page's sounds (GereVolumeMenu, DrawOneChoice): the volume rows by its types.
bool Options_GameSoundPreview(int s) {
    static const struct {
        int s;
        S32 type;
    } kTypes[] = {{S_MASTER, 6}, {S_SFX, 2}, {S_VOICES, 3}, {S_MUSIC, 4}};
    for (size_t i = 0; i < sizeof kTypes / sizeof kTypes[0]; i++)
        if (kTypes[i].s == s)
            return GameMenu_PreviewVolume(kTypes[i].type) != FALSE;
    return false;
}
S32 Options_GameSoundPageOpen(void) { return GameMenu_SoundPageOpen(); }
void Options_GameControllerPage(void) { GereControllerMenu(); }
void Options_GameSoundPageClose(S32 wasPaused) { GameMenu_SoundPageClose(wasPaused); }

bool Options_GameOffers(S32 id) { return GameMenu_Offers(id) != FALSE; }
bool Options_GamePicture(U8 *out) { return GameMenu_CurrentPicture(out) != FALSE; }
bool Options_GameSavePicture(const char *path, U8 *out) { return GameMenu_SavePicture(path, out) != FALSE; }
bool Options_GameTakeSave(const char *path, const char *name) { return GameMenu_TakeSave(path, name) != FALSE; }
int Options_GamePlayingSave(void) { return (int)GameMenu_PlayingSave(); }
void Options_GameErrorSound(void) { GameMenu_ErrorSound(); }
void Options_GameScreenPicture(U8 *out) { GameMenu_ScreenPicture(out); }
bool Options_GameNameFree(const char *name) { return GameMenu_NameFree(name) != FALSE; }
bool Options_GameSave(const char *path, const char *name) { return GameMenu_Save(path, name) != FALSE; }
void Options_GameSaveResultSound(bool saved) { GameMenu_SaveResultSound(saved ? TRUE : FALSE); }
bool Options_GamePlayUnsaved(bool inGame) { return GameMenu_PlayUnsaved(inGame ? TRUE : FALSE) != FALSE; }
void Options_GameFadeIn(void) { GameMenu_FadeIn(); }
bool Options_GameCaptureArmed(void) { return GameMenu_CaptureArmed() != FALSE; }
const U8 *Options_GameMenuPalette(void) { return GameMenu_Palette(); }
void Options_GameOptionsLeft(void) { GameMenu_OptionsLeft(); }
const char *Options_GameCheatTyped(void) { return GameMenu_CheatTyped(); }
bool Options_GameNewMenu(void) { return MenuSystemChoice == MENU_SYSTEM_LBA2CC; }

bool Host_Fullscreen() { return DisplayFullScreen != 0; }

// The Display and graphics page, through today's Display rows' calls.
bool Host_StepScreen(int dir) { return GameMenu_StepResolution(dir) != FALSE; }
bool Host_SetFullscreen(bool on) {
    if (Host_Fullscreen() != on)
        GameMenu_ToggleFullscreen();
    return Host_Fullscreen() == on;
}
void Options_GameScreen(GameScreen *out) {
    DisplayEntry entries[DISPLAY_MENU_MAX_ENTRIES];
    out->count = (int)Display_BuildEntries(entries);
    out->at = (int)Display_FindCurrentEntry(entries, out->count);
    out->w = (unsigned)ModeDesiredX;
    out->h = (unsigned)ModeDesiredY;
    out->classic = out->at >= 0 && entries[out->at].classic;
    // Native HD is not finished: above 480 rows today's menus and the rest of the interface stay a
    // 640x480 block and interiors draw at 640 (WIDESCREEN.md Phase 7). A size set off the list counts too.
    out->unfinished = ModeDesiredY > 480;
}
bool Options_GameCanWindow(void) { return Window_SupportsWindowedMode(); }
extern S32 FlagMouseCamera; // GLOBAL.CPP, as DebugFps
bool Options_GameMouseTurns(void) { return FlagMouseCamera != 0 && Mouse_IsPresent(); }
extern S32 GamepadCameraAnalog; // GLOBAL.CPP, as DebugFps
bool Options_GameStickTurns(void) { return GamepadCameraAnalog != 0; }
bool Options_GameHasPad(void) { return JoystickIsPresent() != 0; }
int Options_GamePadFamily(void) { return PadNames_Family(MenuButtonNames, JoystickGetKind()); }
const char *Options_GamePadButtonName(U32 button) {
    // A pad the console's `devices` pretends gives places, whatever SDL does with a real one.
    const bool byLabel = g_platform.input.gamepad_buttons_by_label && !Joystick_IsPretending() &&
                         JoystickGetKind() == PLATFORM_GAMEPAD_KIND_NINTENDO;
    return PadNames_Button(PadNames_Family(MenuButtonNames, JoystickGetKind()), byLabel, button);
}
bool Options_GameVSync(void) { return GameMenu_VSync() != 0; }
void Options_GameToggleVSync(void) { GameMenu_ToggleVSync(); }
extern S32 FlagMenuMouse; // GLOBAL.CPP, as DebugFps
bool Options_GameMenuMouse(void) { return FlagMenuMouse != 0; }
extern S32 DebugFps; // GLOBAL.CPP; C_EXTERN.H stays out of the menu (OPTIONS_ANSWER.H)
bool Options_GameFps(void) { return DebugFps != 0; }
void Options_GameToggleFps(void) { DebugFps = !DebugFps; }
int Options_GameRenderValue(int row) { return GameMenu_RenderValue(row); }
bool Options_GameSoftwareRenderer(void) { return !GpuRenderer_IsActive(); }
bool Options_GameHasGpuRenderer(void) {
#ifdef USE_GPURENDERER
    return true;
#else
    return false;
#endif
}
void Options_GameRenderStep(int row, int dir) { GameMenu_RenderStep(row, dir); }

// Behind the menu with no game under it: the Background row's choice. Today's menus and what comes
// after this one still find the picture in Screen.
static bool DrawChosenBackground() {
    if (!GameMenu_TitleBehind() || MenuBackground == MENU_BACKGROUND_PICTURE)
        return false;
    if (MenuBackground == MENU_BACKGROUND_TWINSUN) {
        char hqr[ADELINE_MAX_PATH];
        GetResPath(hqr, ADELINE_MAX_PATH, HOLO_HQR_NAME);
        Twinsun_Draw(hqr, Host_TimeMs());
        return true;
    }
    enum { BLUE = 181 }; // from the 1997 picture
    for (U32 y = 0; y < ModeDesiredY; y++)
        memset((U8 *)Log + TabOffLine[y], MenuBackground == MENU_BACKGROUND_BLUE ? BLUE : 0, ModeDesiredX);
    return true;
}

// The game as the menu opened over it, darkened as today's menu darkens it (OptionsMenu and
// its pages: CopyScreen, then ShadeBoxBlk).
void Host_DrawBackground() {
    if (DrawChosenBackground())
        return;
    CopyScreen(Screen, Log);
    if (FlagShadeMenu)
        ShadeBoxBlk(0, 0, (S32)ModeDesiredX - 1, (S32)ModeDesiredY - 1, SCREEN_SHADE_LVL);
}
