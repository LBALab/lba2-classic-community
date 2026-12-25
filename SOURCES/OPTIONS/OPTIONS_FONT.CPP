// The new menu's other font (OPTIONS_FONT.H says what it is).
#include "OPTIONS_FONT.H"

#include "FONT_ZILLA.H" /* generated from assets/fonts */
#include "OPTIONS_CANVAS.H"
#include "../../LIB386/SVGA/stb_truetype.h"

#include <math.h>
#include <string.h>

namespace {

// CP850 from 128 on, in Unicode.
const U16 kCp850[128] = {
    0x00C7, 0x00FC, 0x00E9, 0x00E2, 0x00E4, 0x00E0, 0x00E5, 0x00E7, 0x00EA, 0x00EB, 0x00E8, 0x00EF, 0x00EE,
    0x00EC, 0x00C4, 0x00C5, 0x00C9, 0x00E6, 0x00C6, 0x00F4, 0x00F6, 0x00F2, 0x00FB, 0x00F9, 0x00FF, 0x00D6,
    0x00DC, 0x00F8, 0x00A3, 0x00D8, 0x00D7, 0x0192, 0x00E1, 0x00ED, 0x00F3, 0x00FA, 0x00F1, 0x00D1, 0x00AA,
    0x00BA, 0x00BF, 0x00AE, 0x00AC, 0x00BD, 0x00BC, 0x00A1, 0x00AB, 0x00BB, 0x2591, 0x2592, 0x2593, 0x2502,
    0x2524, 0x00C1, 0x00C2, 0x00C0, 0x00A9, 0x2563, 0x2551, 0x2557, 0x255D, 0x00A2, 0x00A5, 0x2510, 0x2514,
    0x2534, 0x252C, 0x251C, 0x2500, 0x253C, 0x00E3, 0x00C3, 0x255A, 0x2554, 0x2569, 0x2566, 0x2560, 0x2550,
    0x256C, 0x00A4, 0x00F0, 0x00D0, 0x00CA, 0x00CB, 0x00C8, 0x0131, 0x00CD, 0x00CE, 0x00CF, 0x2518, 0x250C,
    0x2588, 0x2584, 0x00A6, 0x00CC, 0x2580, 0x00D3, 0x00DF, 0x00D4, 0x00D2, 0x00F5, 0x00D5, 0x00B5, 0x00FE,
    0x00DE, 0x00DA, 0x00DB, 0x00D9, 0x00FD, 0x00DD, 0x00AF, 0x00B4, 0x00AD, 0x00B1, 0x2017, 0x00BE, 0x00B6,
    0x00A7, 0x00F7, 0x00B8, 0x00B0, 0x00A8, 0x00B7, 0x00B9, 0x00B3, 0x00B2, 0x25A0, 0x00A0};

struct Letter {
    int glyph;   // in the font
    int advance; // font units
    int right;   // its ink's right edge
};
stbtt_fontinfo s_font;
Letter s_letters[256];
int s_capUnits; // a capital's height
// The kerning of each pair, looked up once: the font is searched for it, and widths are asked for all
// the time (Wrap measures every start of a line). UNKNOWN until then.
enum { UNKNOWN = -32768 };
S16 s_kern[256][256];

void Ready() {
    static bool ready;
    if (ready)
        return;
    ready = true;
    stbtt_InitFont(&s_font, ZILLA_SLAB_BOLD, 0);
    for (int c = 0; c < 256; c++) {
        Letter &l = s_letters[c];
        int left, x0, y0, x1 = 0, y1;
        l.glyph = stbtt_FindGlyphIndex(&s_font, c < 128 ? c : kCp850[c - 128]);
        stbtt_GetGlyphHMetrics(&s_font, l.glyph, &l.advance, &left);
        stbtt_GetGlyphBox(&s_font, l.glyph, &x0, &y0, &x1, &y1);
        l.right = x1;
        if (c == 'H')
            s_capUnits = y1;
        for (int d = 0; d < 256; d++)
            s_kern[c][d] = UNKNOWN;
    }
}

int Kern(U8 a, U8 b) {
    S16 &k = s_kern[a][b];
    if (k == UNKNOWN)
        k = (S16)stbtt_GetGlyphKernAdvance(&s_font, s_letters[a].glyph, s_letters[b].glyph);
    return k;
}

S32 Advance(U8 c, U8 next, S32 cap) {
    // Small, the font's own space is two pixels, which the letters' soft edges close at 640x480.
    enum { SPACE_MIN = 3 };
    S32 a = s_letters[c].advance;
    if (c == ' ' && a * cap < SPACE_MIN * s_capUnits)
        a = (SPACE_MIN * s_capUnits + cap - 1) / cap;
    return next ? a + Kern(c, next) : a;
}

S32 Pixels(S32 units, S32 cap) { return units <= 0 ? 0 : (units * cap + s_capUnits - 1) / s_capUnits; }

// ───────────────────────────── The letters at a size ─────────────────────────────

struct Shape {
    U8 *shares; // NULL: no ink
    int w, h, x, y;
    bool made;
};
// The two sizes a page has and the shades between two of them: small at 1x and at 2x, and the text's.
enum { SIZES = 3 };
struct Size {
    float px; // a font unit, in screen pixels
    Shape shapes[256];
};
Size s_sizes[SIZES];

Size &SizeOf(float px) {
    static int next;
    for (int i = 0; i < SIZES; i++)
        if (s_sizes[i].px == px)
            return s_sizes[i];
    Size &s = s_sizes[next];
    next = (next + 1) % SIZES;
    for (int c = 0; c < 256; c++)
        stbtt_FreeBitmap(s.shapes[c].shares, NULL);
    memset(&s, 0, sizeof s);
    s.px = px;
    return s;
}

const Shape &ShapeOf(Size &size, U8 c) {
    Shape &s = size.shapes[c];
    if (!s.made) {
        s.shares = stbtt_GetGlyphBitmap(&s_font, size.px, size.px, s_letters[c].glyph, &s.w, &s.h, &s.x, &s.y);
        s.made = true;
    }
    return s;
}

S32 Nearest(float v) { return (S32)floorf(v + 0.5f); }

} // namespace

S32 Zilla_Units(const char *s, S32 n, S32 cap) {
    Ready();
    S32 units = 0;
    for (S32 i = 0; i < n && s[i]; i++)
        units += Advance((U8)s[i], (U8)s[i + 1], cap);
    return units;
}

static S32 InkUnits(const char *s, S32 cap) {
    const S32 n = (S32)strlen(s);
    return n ? Zilla_Units(s, n - 1, cap) + s_letters[(U8)s[n - 1]].right : 0;
}

S32 Zilla_Width(const char *s, S32 cap) {
    const S32 units = Zilla_Units(s, (S32)strlen(s), cap), ink = InkUnits(s, cap);
    return Pixels(ink > units ? ink : units, cap);
}

S32 Zilla_InkWidth(const char *s, S32 cap) {
    const S32 units = InkUnits(s, cap);
    return Pixels(units, cap);
}

void Zilla_Draw(S32 x, S32 baseline, const char *s, S32 from, S32 n, S32 cap, U8 colour) {
    float scale, left, top;
    Canvas_Fit(&scale, &left, &top);
    const float before = (float)Zilla_Units(s, from, cap);
    const float px = (float)cap * scale / (float)s_capUnits;
    Size &size = SizeOf(px);
    const float start = left + (float)x * scale + before * px;
    const S32 base = Nearest(top + (float)baseline * scale);

    // Twice over: the box all their ink takes, then the ink.
    S32 bx0 = 0, by0 = 0, bx1 = 0, by1 = 0;
    U16 *mask = NULL;
    size_t stride = 0;
    for (int pass = 0; pass < 2; pass++) {
        S32 units = 0;
        for (S32 i = from; i < from + n && s[i]; i++) {
            const Shape &g = ShapeOf(size, (U8)s[i]);
            const S32 gx = Nearest(start + (float)units * px) + g.x, gy = base + g.y;
            units += Advance((U8)s[i], (U8)s[i + 1], cap);
            if (!g.shares)
                continue;
            if (pass == 0) {
                const bool first = bx0 == bx1;
                bx0 = first || gx < bx0 ? gx : bx0, by0 = first || gy < by0 ? gy : by0;
                bx1 = first || gx + g.w > bx1 ? gx + g.w : bx1, by1 = first || gy + g.h > by1 ? gy + g.h : by1;
                continue;
            }
            for (S32 y = gy < by0 ? by0 : gy; y < gy + g.h && y < by1; y++)
                for (S32 sx = gx < bx0 ? bx0 : gx; sx < gx + g.w && sx < bx1; sx++) {
                    U16 &m = mask[(size_t)(y - by0) * stride + (size_t)(sx - bx0)];
                    const U32 sum = (U32)m + g.shares[(y - gy) * g.w + (sx - gx)];
                    m = (U16)(sum > 255 ? 255 : sum);
                }
        }
        if (pass == 0) {
            if (bx0 == bx1)
                return;
            mask = Canvas_Mask(&bx0, &by0, &bx1, &by1, colour, &stride);
            if (!mask)
                return;
        }
    }
}
