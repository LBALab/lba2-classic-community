// The UI's canvas (UI_CANVAS.H says what it is).
#include "UI_CANVAS.H"

#include "RES_CATALOG.H" /* RES_MAX_W */

#include <SVGA/BOX.H>
#include <SVGA/CLIP.H>
#include <SVGA/FIL_LINE.H>
#include <SVGA/SCREEN.H>

#include <math.h>
#include <stdlib.h>
#include <string.h>

S32 UiScale = 1;

namespace {

struct Fit {
    U32 sw, sh; // the screen this is for
    U32 w, h;   // the canvas
    float s, bx, by;
    S32 whole; // the scale when it is a whole one, else 0
    bool wide;
};

const Fit &Now() {
    static Fit f;
    const U32 sw = (U32)ModeDesiredX, sh = (U32)ModeDesiredY;
    if (f.sw == sw && f.sh == sh)
        return f;
    f.sw = sw, f.sh = sh;
    f.wide = sw * 2 >= sh * 3 && sw >= 960 && sh >= 540;
    const U32 minW = f.wide ? 960 : 640, minH = f.wide ? 540 : 480;
    const float sx = (float)sw / (float)minW, sy = (float)sh / (float)minH;
    f.s = sx < sy ? sx : sy;
    if (f.s <= 1.0f) { // the canvas is the screen
        f.w = sw, f.h = sh;
        f.s = 1.0f, f.bx = f.by = 0.0f;
        f.whole = 1;
        return f;
    }
    f.w = (U32)floorf((float)sw / f.s + 0.5f);
    f.h = (U32)floorf((float)sh / f.s + 0.5f);
    f.w = f.w < minW ? minW : f.w;
    f.h = f.h < minH ? minH : f.h;
    // The canvas is in whole pixels, so the scale is fitted to it.
    const float fx = (float)sw / (float)f.w, fy = (float)sh / (float)f.h;
    f.s = fx < fy ? fx : fy;
    // 1e-2: a margin of 0 can come out just under it where products keep more digits (x87, a fused
    // multiply), and would be a pixel off the screen.
    f.bx = floorf(((float)sw - f.s * (float)f.w) / 2.0f + 1e-2f);
    f.by = floorf(((float)sh - f.s * (float)f.h) / 2.0f + 1e-2f);
    const S32 k = (S32)floorf(f.s + 0.5f);
    f.whole = fabsf(f.s - (float)k) < 1e-4f ? k : 0;
    return f;
}

// 1e-3: a product that should be whole can fall just under it.
S32 At(S32 v, float base, float s, U32 canvas, U32 screen) {
    if (v <= 0)
        return 0;
    if (v >= (S32)canvas)
        return (S32)screen;
    return (S32)floorf(base + (float)v * s + 1e-3f);
}

// ───────────────────────────── What was captured ─────────────────────────────

enum { NO_INK = 0xFFFF };
struct Item {
    S32 x0, y0, x1, y1;     // its box, canvas pixels, both ends included
    S32 cx0, cy0, cx1, cy1; // the clip on the screen, the ends past it
    size_t at;              // its pixels in s_ink, as RoomFor lays them out
    U32 sum;                // Log under it when it was drawn
    bool mask;              // Canvas_Mask's: the box is the screen's, inside the clip, and the pixels
    U8 colour;              // are shares of this colour
};
enum { MAX_ITEMS = 4096 };
Item s_items[MAX_ITEMS];
int s_count;
int s_mark; // the items before it are not a page's
U16 *s_ink;
size_t s_inkUsed, s_inkRoom;
U8 *s_scratch[2]; // a Log for each pass
size_t s_scratchRoom;
bool s_closed;
S32 s_closedLight;

U32 SumUnder(const U8 *frame, U32 pitch, S32 x0, S32 y0, S32 x1, S32 y1) {
    U64 h = 14695981039346656037ull;
    for (S32 y = y0; y < y1; y++) {
        const U8 *p = frame + (size_t)y * pitch + (size_t)x0;
        S32 n = x1 - x0;
        for (; n >= 8; n -= 8, p += 8) {
            U64 eight;
            memcpy(&eight, p, sizeof eight);
            h = (h ^ eight) * 1099511628211ull;
            h ^= h >> 32; // or the high bytes would reach nothing below them
        }
        for (; n > 0; n--, p++)
            h = (h ^ *p) * 1099511628211ull;
    }
    return (U32)(h ^ h >> 32);
}

// The part of the screen an item takes. False when it is all clipped away.
bool Covered(const Item &it, S32 *x0, S32 *y0, S32 *x1, S32 *y1) {
    if (it.mask) {
        *x0 = it.x0, *y0 = it.y0, *x1 = it.x1 + 1, *y1 = it.y1 + 1;
        return true;
    }
    const Fit &f = Now();
    *x0 = (S32)floorf(f.bx + (float)it.x0 * f.s), *y0 = (S32)floorf(f.by + (float)it.y0 * f.s);
    *x1 = (S32)ceilf(f.bx + (float)(it.x1 + 1) * f.s), *y1 = (S32)ceilf(f.by + (float)(it.y1 + 1) * f.s);
    *x0 = *x0 < it.cx0 ? it.cx0 : *x0, *y0 = *y0 < it.cy0 ? it.cy0 : *y0;
    *x1 = *x1 > it.cx1 ? it.cx1 : *x1, *y1 = *y1 > it.cy1 ? it.cy1 : *y1;
    return *x0 < *x1 && *y0 < *y1;
}

// Each pixel a square of Log. Between whole scales their sides differ by one, which is why only a
// picture's go there.
void Squares(const Item &it, const U16 *ink) {
    const S32 stride = it.x1 - it.x0 + 1 + 2;
    for (S32 j = it.y0; j <= it.y1; j++) {
        S32 y0 = Canvas_Y(j), y1 = Canvas_Y(j + 1);
        y0 = y0 < it.cy0 ? it.cy0 : y0, y1 = y1 > it.cy1 ? it.cy1 : y1;
        for (S32 i = it.x0; i <= it.x1; i++) {
            const U16 v = ink[(j - it.y0 + 1) * stride + (i - it.x0 + 1)];
            if (v == NO_INK)
                continue;
            S32 x0 = Canvas_X(i), x1 = Canvas_X(i + 1);
            x0 = x0 < it.cx0 ? it.cx0 : x0, x1 = x1 > it.cx1 ? it.cx1 : x1;
            for (S32 y = y0; x0 < x1 && y < y1; y++)
                memset((U8 *)Log + TabOffLine[y] + x0, v, (size_t)(x1 - x0));
        }
    }
}

// Room in s_ink for a box of w x h pixels, each a palette index or NO_INK, with a border of NO_INK a
// pixel wide so that what reads a pixel's neighbours need not look for the edge. NULL, and nothing
// is drawn, without the memory.
size_t RoomOf(S32 w, S32 h) { return (size_t)(w + 2) * (size_t)(h + 2); }
U16 *RoomFor(S32 w, S32 h) {
    const size_t n = RoomOf(w, h);
    if (s_inkUsed + n > s_inkRoom) {
        const size_t room = (s_inkUsed + n) * 2;
        U16 *more = (U16 *)realloc(s_ink, room * sizeof *more);
        if (!more)
            return NULL;
        s_ink = more, s_inkRoom = room;
    }
    memset(s_ink + s_inkUsed, 0xFF, n * sizeof *s_ink); // NO_INK
    return s_ink + s_inkUsed;
}

// The item for a box, its clip the one now. False when all of it is clipped away.
bool Place(Item &it, S32 x0, S32 y0, S32 x1, S32 y1) {
    it.mask = false, it.colour = 0;
    it.x0 = x0, it.y0 = y0, it.x1 = x1, it.y1 = y1;
    {
        const ScreenClip clip;
        it.cx0 = ClipXMin, it.cy0 = ClipYMin, it.cx1 = ClipXMax + 1, it.cy1 = ClipYMax + 1;
    }
    S32 a, b, c, d;
    return Covered(it, &a, &b, &c, &d);
}

// again: in the place of the same box's, and last, as it is now the last drawn.
void Keep(Item &it, size_t n, bool again = false) {
    S32 x0, y0, x1, y1;
    Covered(it, &x0, &y0, &x1, &y1);
    for (int i = s_mark; again && i < s_count; i++) {
        const Item old = s_items[i];
        if (old.mask || old.x0 != it.x0 || old.y0 != it.y0 || old.x1 != it.x1 || old.y1 != it.y1)
            continue;
        memcpy(s_ink + old.at, s_ink + s_inkUsed, n * sizeof *s_ink);
        memmove(s_items + i, s_items + i + 1, (size_t)(s_count - i - 1) * sizeof *s_items);
        it.at = old.at;
        it.sum = SumUnder((const U8 *)Log, TabOffLine[1], x0, y0, x1, y1);
        s_items[s_count - 1] = it;
        return;
    }
    if (s_count == MAX_ITEMS)
        return;
    it.at = s_inkUsed;
    it.sum = SumUnder((const U8 *)Log, TabOffLine[1], x0, y0, x1, y1);
    s_items[s_count++] = it;
    s_inkUsed += n;
}

// Where a screen pixel falls on an item's pixels along one axis: the first it covers, and how much
// of it that one takes, of FULL; the next one takes the rest. The scale is over 1, so there are two
// at most.
enum { FULL = 256 };
struct Share {
    S32 at, first;
};
Share ShareOf(S32 screen, float origin, float s) {
    const float from = ((float)screen - origin) / s;
    Share r;
    r.at = (S32)floorf(from);
    const float left = ((float)(r.at + 1) - from) * s; // screen pixels to the next one's edge
    r.first = left >= 1.0f ? (S32)FULL : (S32)(left * (float)FULL + 0.5f);
    return r;
}

// Every pixel its exact square on the screen; a screen pixel takes the share of each it covers, so
// strokes keep one weight, their edges at most a pixel soft.
void Blend(const Item &it, U32 *argb, U32 pitch, const U8 *palette) {
    const Fit &f = Now();
    S32 X0, Y0, X1, Y1;
    if (!Covered(it, &X0, &Y0, &X1, &Y1))
        return;
    static Share across[RES_MAX_W];
    if (X1 - X0 > RES_MAX_W)
        return;
    const S32 w = it.x1 - it.x0 + 1, h = it.y1 - it.y0 + 1, stride = w + 2;
    const float ox = f.bx + (float)it.x0 * f.s, oy = f.by + (float)it.y0 * f.s;
    // The border holds the pixel before the first and the one after the last.
    for (S32 X = X0; X < X1; X++) {
        Share &a = across[X - X0];
        a = ShareOf(X, ox, f.s);
        a.at = a.at < -1 ? -1 : a.at > w - 1 ? w - 1
                                             : a.at;
    }
    for (S32 Y = Y0; Y < Y1; Y++) {
        const Share down = ShareOf(Y, oy, f.s);
        const S32 j = down.at < -1 ? -1 : down.at > h - 1 ? h - 1
                                                          : down.at;
        const U16 *upper = s_ink + it.at + (size_t)((j + 1) * stride + 1), *lower = upper + stride;
        U32 *row = (U32 *)((U8 *)argb + (size_t)Y * pitch);
        for (S32 X = X0; X < X1; X++) {
            const Share &a = across[X - X0];
            const U16 v[4] = {upper[a.at], upper[a.at + 1], lower[a.at], lower[a.at + 1]};
            if ((v[0] & v[1] & v[2] & v[3]) == NO_INK)
                continue;
            if (v[0] == v[1] && v[1] == v[2] && v[2] == v[3]) { // inside a stroke
                const U8 *c = palette + v[0] * 3;
                row[X] = 0xFF000000u | (U32)c[0] << 16 | (U32)c[1] << 8 | c[2];
                continue;
            }
            const U32 part[4] = {(U32)(a.first * down.first), (U32)((FULL - a.first) * down.first),
                                 (U32)(a.first * (FULL - down.first)), (U32)((FULL - a.first) * (FULL - down.first))};
            const U32 d = row[X];
            U32 r = 0, g = 0, b = 0;
            for (int k = 0; k < 4; k++) {
                if (v[k] == NO_INK) {
                    r += part[k] * (d >> 16 & 0xFF), g += part[k] * (d >> 8 & 0xFF), b += part[k] * (d & 0xFF);
                } else {
                    const U8 *c = palette + v[k] * 3;
                    r += part[k] * c[0], g += part[k] * c[1], b += part[k] * c[2];
                }
            }
            const U32 half = FULL * FULL / 2;
            row[X] = 0xFF000000u | (r + half) / (FULL * FULL) << 16 | (g + half) / (FULL * FULL) << 8 | (b + half) / (FULL * FULL);
        }
    }
}

void BlendMask(const Item &it, U32 *argb, U32 pitch, const U8 *palette) {
    const S32 w = it.x1 - it.x0 + 1;
    const U8 *c = palette + it.colour * 3;
    const U16 *shares = s_ink + it.at + (size_t)(w + 2) + 1;
    for (S32 y = it.y0; y <= it.y1; y++, shares += w + 2) {
        U32 *row = (U32 *)((U8 *)argb + (size_t)y * pitch) + it.x0;
        for (S32 x = 0; x < w; x++) {
            const U32 a = shares[x], rest = 255 - a, d = row[x];
            if (!a)
                continue;
            row[x] = 0xFF000000u | (c[0] * a + (d >> 16 & 0xFF) * rest + 127) / 255 << 16 |
                     (c[1] * a + (d >> 8 & 0xFF) * rest + 127) / 255 << 8 | (c[2] * a + (d & 0xFF) * rest + 127) / 255;
        }
    }
}

void Forget() {
    s_count = s_mark = 0;
    s_inkUsed = 0;
}

} // namespace

U32 Canvas_W(void) { return Now().w; }
U32 Canvas_H(void) { return Now().h; }
bool Canvas_Wide(void) { return Now().wide; }
bool Canvas_Plain(void) { return Now().whole == 1; }

static S32 s_uiScaleHeld = -1; // none
UiScaleHold::UiScaleHold() : before(s_uiScaleHeld) {
    if (before < 0)
        s_uiScaleHeld = UiScale;
}
UiScaleHold::~UiScaleHold() { s_uiScaleHeld = before; }
bool Canvas_ScalesUi(void) { return (s_uiScaleHeld < 0 ? UiScale : s_uiScaleHeld) && !Canvas_Plain(); }
S32 UiRoom_W(void) { return Canvas_ScalesUi() ? (S32)Canvas_W() : (S32)ModeDesiredX; }
S32 UiRoom_H(void) { return Canvas_ScalesUi() ? (S32)Canvas_H() : (S32)ModeDesiredY; }
void UiRoom_ToScreen(S32 *x0, S32 *y0, S32 *x1, S32 *y1) {
    if (!Canvas_ScalesUi())
        return;
    *x0 = Canvas_X(*x0), *y0 = Canvas_Y(*y0);
    *x1 = Canvas_X(*x1 + 1) - 1, *y1 = Canvas_Y(*y1 + 1) - 1;
}

S32 Canvas_X(S32 x) {
    const Fit &f = Now();
    return f.whole == 1 ? x : At(x, f.bx, f.s, f.w, f.sw);
}
S32 Canvas_Y(S32 y) {
    const Fit &f = Now();
    return f.whole == 1 ? y : At(y, f.by, f.s, f.h, f.sh);
}
void Canvas_FromScreen(S32 *x, S32 *y) {
    const Fit &f = Now();
    if (f.whole == 1)
        return;
    *x = (S32)floorf(((float)*x + 0.5f - f.bx) / f.s);
    *y = (S32)floorf(((float)*y + 0.5f - f.by) / f.s);
}

ScreenClip::ScreenClip() : x0(ClipXMin), y0(ClipYMin), x1(ClipXMax), y1(ClipYMax) {
    ClipXMin = Canvas_X(x0), ClipYMin = Canvas_Y(y0);
    ClipXMax = Canvas_X(x1 + 1) - 1, ClipYMax = Canvas_Y(y1 + 1) - 1;
}
ScreenClip::~ScreenClip() { ClipXMin = x0, ClipYMin = y0, ClipXMax = x1, ClipYMax = y1; }

CanvasClip::CanvasClip() : x0(ClipXMin), y0(ClipYMin), x1(ClipXMax), y1(ClipYMax) {
    ClipXMin = ClipYMin = 0;
    ClipXMax = (S32)Canvas_W() - 1, ClipYMax = (S32)Canvas_H() - 1;
}
CanvasClip::~CanvasClip() { ClipXMin = x0, ClipYMin = y0, ClipXMax = x1, ClipYMax = y1; }

Ink::Ink(S32 x0, S32 y0, S32 x1, S32 y1, bool again) : m_x0(x0), m_y0(y0), m_x1(x1), m_y1(y1), m_pass(0), m_again(again), m_log(Log) {
    if (Canvas_Plain())
        return;
    // The clip and the canvas bound what is captured.
    const S32 w = (S32)Canvas_W(), h = (S32)Canvas_H();
    m_x0 = m_x0 < ClipXMin ? ClipXMin : m_x0, m_y0 = m_y0 < ClipYMin ? ClipYMin : m_y0;
    m_x1 = m_x1 > ClipXMax ? ClipXMax : m_x1, m_y1 = m_y1 > ClipYMax ? ClipYMax : m_y1;
    m_x0 = m_x0 < 0 ? 0 : m_x0, m_y0 = m_y0 < 0 ? 0 : m_y0;
    m_x1 = m_x1 >= w ? w - 1 : m_x1, m_y1 = m_y1 >= h ? h - 1 : m_y1;
}

// At 1x the drawing runs once, into Log. Else twice, over two colours: a pixel the same after both
// was drawn.
bool Ink::Pass() {
    if (Canvas_Plain())
        return m_pass++ == 0;
    if (m_x0 > m_x1 || m_y0 > m_y1)
        return false;
    if (m_pass == 0) {
        const size_t room = (size_t)ModeDesiredX * (size_t)ModeDesiredY; // what is drawn may pass its box
        if (room > s_scratchRoom) {
            for (int p = 0; p < 2; p++) {
                free(s_scratch[p]);
                s_scratch[p] = (U8 *)malloc(room);
            }
            s_scratchRoom = s_scratch[0] && s_scratch[1] ? room : 0;
            if (!s_scratchRoom)
                return false;
        }
    }
    if (m_pass < 2) {
        for (S32 y = m_y0; y <= m_y1; y++)
            memset(s_scratch[m_pass] + TabOffLine[y] + m_x0, m_pass ? 0xFF : 0, (size_t)(m_x1 - m_x0 + 1));
        Log = s_scratch[m_pass++];
        return true;
    }
    Log = m_log;
    const S32 w = m_x1 - m_x0 + 1, h = m_y1 - m_y0 + 1;
    U16 *out = RoomFor(w, h);
    Item it;
    if (!out || !Place(it, m_x0, m_y0, m_x1, m_y1))
        return false;
    for (S32 y = 0; y < h; y++) {
        U16 *o = out + (size_t)((y + 1) * (w + 2) + 1);
        const U8 *a = s_scratch[0] + TabOffLine[m_y0 + y] + m_x0, *b = s_scratch[1] + TabOffLine[m_y0 + y] + m_x0;
        for (S32 x = 0; x < w; x++)
            if (a[x] == b[x])
                o[x] = a[x];
    }
    if (Now().whole)
        Squares(it, out);
    else
        Keep(it, RoomOf(w, h), m_again);
    return false;
}

void Ink::Undraw(S32 x0, S32 x1, S32 y) {
    if (Canvas_Plain() || y < m_y0 || y > m_y1)
        return;
    x0 = x0 < m_x0 ? m_x0 : x0, x1 = x1 > m_x1 ? m_x1 : x1;
    if (x0 <= x1)
        memset((U8 *)Log + TabOffLine[y] + x0, m_pass == 2 ? 0xFF : 0, (size_t)(x1 - x0 + 1));
}

void Canvas_Box(S32 x0, S32 y0, S32 x1, S32 y1, S32 colour) {
    const ScreenClip clip;
    Box(Canvas_X(x0), Canvas_Y(y0), Canvas_X(x1 + 1) - 1, Canvas_Y(y1 + 1) - 1, colour);
}

void Canvas_Line(S32 x0, S32 y0, S32 x1, S32 y1, S32 colour) {
    for (Ink ink(x0, y0, x1, y1); ink.Pass();)
        Line(x0, y0, x1, y1, colour);
}

// The pixels of a picture that lie outside its frame's curve: three in each corner. The frame puts
// back what was there before them, which must not count as drawn over the picture.
static bool UnderCurve(S32 i, S32 j, S32 w, S32 h) {
    const S32 a = i < w - 1 - i ? i : w - 1 - i, b = j < h - 1 - j ? j : h - 1 - j;
    return a + b < 2 && a * b == 0;
}

void Canvas_Picture(S32 x, S32 y, S32 w, S32 h, const U8 *pixels) {
    if (Canvas_Plain()) {
        for (S32 j = 0; j < h; j++)
            memcpy((U8 *)Log + TabOffLine[y + j] + x, pixels + j * w, (size_t)w);
        return;
    }
    U16 *out = RoomFor(w, h);
    Item it;
    if (!out || !Place(it, x, y, x + w - 1, y + h - 1))
        return;
    for (S32 j = 0; j < h; j++)
        for (S32 i = 0; i < w; i++)
            out[(j + 1) * (w + 2) + 1 + i] = UnderCurve(i, j, w, h) ? (U16)NO_INK : pixels[j * w + i];
    Squares(it, out);
    if (!Now().whole)
        Keep(it, RoomOf(w, h));
}

void Canvas_Fit(float *scale, float *x, float *y) {
    const Fit &f = Now();
    *scale = f.s, *x = f.bx, *y = f.by;
}

U16 *Canvas_Mask(S32 *x0, S32 *y0, S32 *x1, S32 *y1, U8 colour, size_t *stride) {
    {
        const ScreenClip clip;
        *x0 = *x0 < ClipXMin ? ClipXMin : *x0, *y0 = *y0 < ClipYMin ? ClipYMin : *y0;
        *x1 = *x1 > ClipXMax + 1 ? ClipXMax + 1 : *x1, *y1 = *y1 > ClipYMax + 1 ? ClipYMax + 1 : *y1;
    }
    const S32 sw = (S32)ModeDesiredX, sh = (S32)ModeDesiredY;
    *x0 = *x0 < 0 ? 0 : *x0, *y0 = *y0 < 0 ? 0 : *y0;
    *x1 = *x1 > sw ? sw : *x1, *y1 = *y1 > sh ? sh : *y1;
    if (*x0 >= *x1 || *y0 >= *y1 || s_count == MAX_ITEMS)
        return NULL;
    const S32 w = *x1 - *x0, h = *y1 - *y0;
    const size_t n = RoomOf(w, h);
    U16 *out = RoomFor(w, h);
    if (!out)
        return NULL;
    memset(out, 0, n * sizeof *out);
    Item it;
    memset(&it, 0, sizeof it);
    it.x0 = *x0, it.y0 = *y0, it.x1 = *x1 - 1, it.y1 = *y1 - 1;
    it.mask = true, it.colour = colour;
    Keep(it, n);
    *stride = (size_t)(w + 2);
    return out + (size_t)(w + 2) + 1;
}

void Canvas_BeginFrame(void) {
    Forget();
    s_closed = false;
}
void Canvas_Mark(void) { s_mark = s_count; }
void Canvas_ForgetSinceMark(void) {
    for (int i = s_mark; i < s_count; i++) // their pixels lie after the others'
        s_inkUsed = s_items[i].at < s_inkUsed ? s_items[i].at : s_inkUsed;
    s_count = s_mark;
}
void Canvas_Sink(S32 x0, S32 y0, S32 x1, S32 y1) {
    static bool under[MAX_ITEMS];
    if (Now().whole)
        return; // it is in Log already
    const S32 X0 = Canvas_X(x0), Y0 = Canvas_Y(y0), X1 = Canvas_X(x1 + 1), Y1 = Canvas_Y(y1 + 1);
    const U8 *log = (const U8 *)Log;
    const U32 pitch = TabOffLine[1];
    S32 a, b, c, d;
    // What was drawn over since goes, as it would when painted: found before any of it is written.
    int kept = 0, mark = 0;
    for (int i = 0; i < s_count; i++) {
        const Item it = s_items[i];
        const bool shows = Covered(it, &a, &b, &c, &d);
        const bool in = shows && !it.mask && a < X1 && c > X0 && b < Y1 && d > Y0;
        if (in && SumUnder(log, pitch, a, b, c, d) != it.sum)
            continue;
        mark += i < s_mark;
        under[kept] = in;
        s_items[kept++] = it;
    }
    s_count = kept, s_mark = mark;
    for (int i = 0; i < s_count; i++) {
        if (!under[i])
            continue;
        Item in = s_items[i];
        in.cx0 = in.cx0 < X0 ? X0 : in.cx0, in.cy0 = in.cy0 < Y0 ? Y0 : in.cy0;
        in.cx1 = in.cx1 > X1 ? X1 : in.cx1, in.cy1 = in.cy1 > Y1 ? Y1 : in.cy1;
        Squares(in, s_ink + in.at);
    }
    // The rest of each, in up to four parts round the box: the same pixels under another clip.
    for (int i = s_count - 1; i >= 0; i--) {
        if (!under[i])
            continue;
        const Item whole = s_items[i];
        Item part[4] = {whole, whole, whole, whole};
        part[0].cy1 = whole.cy1 > Y0 ? Y0 : whole.cy1;
        part[1].cy0 = whole.cy0 < Y1 ? Y1 : whole.cy0;
        for (int k = 2; k < 4; k++) {
            part[k].cy0 = whole.cy0 < Y0 ? Y0 : whole.cy0;
            part[k].cy1 = whole.cy1 > Y1 ? Y1 : whole.cy1;
        }
        part[2].cx1 = whole.cx1 > X0 ? X0 : whole.cx1;
        part[3].cx0 = whole.cx0 < X1 ? X1 : whole.cx0;
        int n = 0;
        for (int k = 0; k < 4; k++) {
            if (!Covered(part[k], &a, &b, &c, &d) || s_count - 1 + n == MAX_ITEMS)
                continue;
            part[k].sum = SumUnder(log, pitch, a, b, c, d);
            part[n++] = part[k];
        }
        memmove(s_items + i + n, s_items + i + 1, (size_t)(s_count - i - 1) * sizeof *s_items);
        memcpy(s_items + i, part, (size_t)n * sizeof *part);
        s_count += n - 1;
        s_mark += i < s_mark ? n - 1 : 0;
    }
}
void Canvas_MenuClosed(bool fading) {
    if (!fading)
        Forget();
    s_closed = true;
    s_closedLight = 256;
}
void Canvas_LeaveToFade(void) {
    s_closed = true;
    s_closedLight = 0x7FFFFFFF; // the first frame says how light its palette is
}
bool Canvas_PaintsOver(void) { return s_count > 0; }

void Canvas_Paint(U32 *argb, U32 pitch, U32 w, U32 h, const U8 *canvas, const U8 *palette, S32 light) {
    if (!s_count)
        return;
    const Fit &f = Now();
    if (w != f.sw || h != f.sh || (s_closed && (light == 0 || light > s_closedLight))) {
        Forget();
        return;
    }
    s_closedLight = light;
    int kept = 0, mark = 0;
    for (int i = 0; i < s_count; i++) {
        const Item it = s_items[i];
        S32 x0, y0, x1, y1;
        Covered(it, &x0, &y0, &x1, &y1);
        if (SumUnder(canvas, w, x0, y0, x1, y1) != it.sum)
            continue; // drawn over since: gone for good
        if (it.mask)
            BlendMask(it, argb, pitch, palette);
        else
            Blend(it, argb, pitch, palette);
        mark += i < s_mark;
        s_items[kept++] = it;
    }
    s_count = kept, s_mark = mark;
}
