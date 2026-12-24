/* The new menu's Zilla Slab, drawn through its canvas on every kind of screen.
 *
 *   - every text the menu has, in the six languages, is all letters the built-in font holds, and so is
 *     every other letter and sign a save's name can (CP850's line and block signs alone are not in it);
 *   - a text's ink stays within the room its width asks for, letter by letter as the voice types it
 *     or at once, and a capital is as tall as the game font's at the screen's scale;
 *   - the clip holds, Log is left alone, and what is drawn over later takes the text away;
 *   - a small space stays wide enough to part two words. */
#include "OPTIONS_CANVAS.H"
#include "OPTIONS_FONT.H"

#include "FONT_ZILLA.H"
#include "MENU_HELP.H"
#include "MENU_LABELS.H"
#include "stb_truetype.h"

#include <SVGA/CLIP.H>
#include <SVGA/SCREEN.H>

#include <cmath>
#include <cstdio>
#include <cstring>
#include <set>
#include <string>
#include <vector>

/* What the canvas takes of LIB386. */
extern "C" {
void *Log;
U32 TabOffLine[ADELINE_MAX_Y_RES];
U32 ModeDesiredX, ModeDesiredY;
S32 ClipXMin, ClipYMin, ClipXMax, ClipYMax;
void Box(S32, S32, S32, S32, S32) {}
void Line(S32, S32, S32, S32, S32) {}
}

static int failures;
#define CHECK(ok)                                                                               \
    do {                                                                                        \
        if (!(ok)) {                                                                            \
            printf("%s:%d: %s (%ux%u)\n", __FILE__, __LINE__, #ok, ModeDesiredX, ModeDesiredY); \
            failures++;                                                                         \
        }                                                                                       \
    } while (0)

enum { INK = 200 };
static U8 palette[768];
static std::vector<U8> frame;
static std::vector<U32> shown;
static void Screen_(U32 w, U32 h) {
    ModeDesiredX = w, ModeDesiredY = h;
    for (U32 y = 0; y < h; y++)
        TabOffLine[y] = y * w;
    frame.assign((size_t)w * h, 0);
    Log = &frame[0];
    ClipXMin = ClipYMin = 0, ClipXMax = (S32)Canvas_W() - 1, ClipYMax = (S32)Canvas_H() - 1;
    Canvas_BeginFrame();
}

struct Ink_ {
    S32 x0, y0, x1, y1; /* none: x0 > x1 */
    double weight;
};
static Ink_ Present() {
    shown.assign(frame.size(), 0xff000000u);
    Canvas_Paint(&shown[0], ModeDesiredX * 4, ModeDesiredX, ModeDesiredY, &frame[0], palette, 256);
    Ink_ i = {1 << 20, 1 << 20, -1, -1, 0};
    for (S32 y = 0; y < (S32)ModeDesiredY; y++)
        for (S32 x = 0; x < (S32)ModeDesiredX; x++)
            if (const U32 v = shown[(size_t)y * ModeDesiredX + x] & 0xff) {
                i.x0 = x < i.x0 ? x : i.x0, i.x1 = x > i.x1 ? x : i.x1;
                i.y0 = y < i.y0 ? y : i.y0, i.y1 = y > i.y1 ? y : i.y1;
                i.weight += v / 255.0;
            }
    return i;
}

/* The codepoints of a UTF-8 text. */
static std::vector<int> Points(const char *s) {
    std::vector<int> out;
    for (const U8 *p = (const U8 *)s; *p;) {
        int c = *p++, more = c >= 0xE0 ? 2 : c >= 0xC0 ? 1
                                                       : 0;
        c &= more == 2 ? 0x0F : more == 1 ? 0x1F
                                          : 0x7F;
        for (; more; more--)
            c = c << 6 | (*p++ & 0x3F);
        out.push_back(c);
    }
    return out;
}

static void Letters() {
    stbtt_fontinfo font;
    CHECK(stbtt_InitFont(&font, ZILLA_SLAB_BOLD, 0) != 0);
    std::set<int> used;
    for (int l = 0; l < MENU_LANGUAGE_COUNT; l++) {
        for (int i = 0; i < MENU_LABEL_COUNT; i++)
            for (int c : Points(LocalizedMenuLabels[i].lang[l]))
                used.insert(c);
        for (int i = 0; i < MENU_HELP_COUNT; i++)
            for (int c : Points(LocalizedMenuHelp[i].lang[l]))
                used.insert(c);
    }
    CHECK(used.size() > 80);
    for (int c : used)
        if (!stbtt_FindGlyphIndex(&font, c)) {
            printf("the font has no U+%04X, which the menu's texts use\n", c);
            failures++;
        }
    /* By CP850, through the menu's own table: no ink for a letter would be a hole in a name. */
    for (int c = 33; c < 255; c++) {
        const bool drawing = (c >= 176 && c <= 180) || (c >= 185 && c <= 188) || (c >= 191 && c <= 197) ||
                             (c >= 200 && c <= 206) || (c >= 217 && c <= 220) || c == 223 || c == 240 || c == 242 || c == 254;
        const char s[2] = {(char)c, 0};
        if (c == 127 || drawing)
            continue;
        Canvas_BeginFrame();
        Zilla_Draw(100, 100, s, 0, 1, ZILLA_CAP, INK);
        if (!(Present().weight > 5)) {
            printf("CP850 %d draws nothing\n", c);
            failures++;
        }
    }
}

static void Fits() {
    static const char *const kTexts[] = {"Language and interface", "AVAVAVA To Ty", "jfgQy|_", "leaf", "0.14.0-dev",
                                         "Vor \x9A"
                                         "berschreiben fragen"};
    static const S32 kCaps[] = {ZILLA_CAP, ZILLA_SMALL_CAP, 2 * ZILLA_SMALL_CAP};
    float s, left, top;
    Canvas_Fit(&s, &left, &top);
    for (const char *t : kTexts)
        for (S32 cap : kCaps) {
            const S32 n = (S32)strlen(t), w = Zilla_Width(t, cap);
            Canvas_BeginFrame();
            Zilla_Draw(50, 100, t, 0, n, cap, INK);
            const Ink_ whole = Present();
            /* A soft pixel, and one for the side bearing of a letter that leans out. */
            CHECK(whole.x0 >= left + (50 - 1) * s - 1.5 && whole.x1 + 1 <= left + (50 + w) * s + 1.5);
            CHECK(std::fabs(whole.x1 + 1 - (left + (50 + Zilla_InkWidth(t, cap)) * s)) <= s + 1.5);

            Canvas_BeginFrame();
            for (S32 i = 0; i < n; i++)
                Zilla_Draw(50, 100, t, i, 1, cap, INK);
            const Ink_ typed = Present();
            CHECK(typed.x0 == whole.x0 && typed.x1 == whole.x1 && typed.y0 == whole.y0 && typed.y1 == whole.y1);
            CHECK(std::fabs(typed.weight - whole.weight) < whole.weight * 0.01);
        }
    for (S32 cap : kCaps) {
        Canvas_BeginFrame();
        Zilla_Draw(50, 100, "H", 0, 1, cap, INK);
        const Ink_ h = Present();
        CHECK(std::fabs((h.y1 - h.y0 + 1) - cap * s) <= 1.01);
        CHECK(std::fabs(h.y1 + 1 - (top + 100 * s)) <= 1.01);
        CHECK(Zilla_Width("a b", cap) - Zilla_Width("ab", cap) >= 2);
    }
    CHECK(Zilla_Width("", ZILLA_CAP) == 0 && Zilla_InkWidth("", ZILLA_CAP) == 0);
}

static void HoldsAndGoes() {
    const std::vector<U8> before = frame;
    Canvas_BeginFrame();
    Zilla_Draw(50, 100, "HHHHHHHH", 0, 8, ZILLA_CAP, INK);
    CHECK(frame == before);
    CHECK(Canvas_PaintsOver());
    const Ink_ all = Present();

    const S32 right = ClipXMax;
    ClipXMax = 99;
    Canvas_BeginFrame();
    Zilla_Draw(50, 100, "HHHHHHHH", 0, 8, ZILLA_CAP, INK);
    ClipXMax = right;
    const Ink_ cut = Present();
    CHECK(cut.weight > 0 && cut.x0 == all.x0 && cut.x1 < Canvas_X(100));

    Canvas_BeginFrame();
    Zilla_Draw(-500, 100, "HH", 0, 2, ZILLA_CAP, INK);
    Zilla_Draw(50, 5000, "HH", 0, 2, ZILLA_CAP, INK);
    CHECK(!Canvas_PaintsOver());

    Zilla_Draw(50, 100, "HHHHHHHH", 0, 8, ZILLA_CAP, INK);
    frame[(size_t)Canvas_Y(95) * ModeDesiredX + (size_t)Canvas_X(60)] = 9;
    CHECK(Present().weight == 0);
    CHECK(!Canvas_PaintsOver());
}

int main() {
    memset(palette, 0, sizeof palette);
    palette[INK * 3] = palette[INK * 3 + 1] = palette[INK * 3 + 2] = 255;
    static const U32 kScreens[][2] = {{640, 480}, {960, 540}, {1280, 720}, {1440, 900}, {1920, 1080}};
    for (const auto &k : kScreens) {
        Screen_(k[0], k[1]);
        Fits();
        HoldsAndGoes();
    }
    Screen_(640, 480);
    Letters();
    if (failures)
        printf("%d failures\n", failures);
    else
        printf("the menu's Zilla Slab holds every letter, fits its room and clip, and goes when drawn over\n");
    return failures != 0;
}
