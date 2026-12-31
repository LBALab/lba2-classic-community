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
    bool unseen;            // sum is still to be taken, from the first frame shown with it (play's)
    bool mask;              // Canvas_Mask's: the box is the screen's, inside the clip, and the pixels
    U8 colour;              // are shares of this colour
};
enum { MAX_ITEMS = 4096 };
struct Layer {
    Item items[MAX_ITEMS];
    int count;
    int mark;   // the items before it are not a page's
    U32 sw, sh; // the screen they are for
    U16 *ink;
    size_t inkUsed, inkRoom;
};
Layer s_layers[2]; // the UI's, and what play shows over the scene (PlayInk), which is under it
Layer *s_on = s_layers;
bool OnPlay() { return s_on != s_layers; }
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

// Room in s_on->ink for a box of w x h pixels, each a palette index or NO_INK, with a border of NO_INK a
// pixel wide so that what reads a pixel's neighbours need not look for the edge. NULL, and nothing
// is drawn, without the memory.
size_t RoomOf(S32 w, S32 h) { return (size_t)(w + 2) * (size_t)(h + 2); }
// What is gone leaves holes, and a row drawn again each frame would take more for ever: the pixels
// still in use close up, in the order they lie. The parts of one item share theirs.
void Pack() {
    size_t used = 0;
    bool any = true;
    for (size_t from = 0; any;) {
        size_t at = (size_t)-1, n = 0;
        for (int i = 0; i < s_on->count; i++) {
            const Item &it = s_on->items[i];
            if (it.at >= from && it.at < at)
                at = it.at, n = RoomOf(it.x1 - it.x0 + 1, it.y1 - it.y0 + 1);
        }
        any = n != 0;
        if (!any)
            break;
        // Never forward, so what is not moved yet is not written over, nor found again.
        memmove(s_on->ink + used, s_on->ink + at, n * sizeof *s_on->ink);
        for (int i = 0; i < s_on->count; i++)
            if (s_on->items[i].at == at)
                s_on->items[i].at = used;
        from = at + 1, used += n;
    }
    s_on->inkUsed = used;
}
U16 *RoomFor(S32 w, S32 h) {
    const size_t n = RoomOf(w, h);
    if (s_on->inkUsed + n > s_on->inkRoom) {
        Pack();
        const size_t room = (s_on->inkUsed + n) * 2;
        if (room > s_on->inkRoom) { // over half of it in use, or it would soon close up again
            U16 *more = (U16 *)realloc(s_on->ink, room * sizeof *more);
            if (!more)
                return NULL;
            s_on->ink = more, s_on->inkRoom = room;
        }
    }
    memset(s_on->ink + s_on->inkUsed, 0xFF, n * sizeof *s_on->ink); // NO_INK
    return s_on->ink + s_on->inkUsed;
}

// The item for a box, its clip the one now. False when all of it is clipped away.
bool Place(Item &it, S32 x0, S32 y0, S32 x1, S32 y1) {
    it.mask = false, it.colour = 0, it.unseen = false;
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
    it.unseen = OnPlay();
    s_on->sw = Now().sw, s_on->sh = Now().sh;
    for (int i = s_on->mark; again && i < s_on->count; i++) {
        const Item old = s_on->items[i];
        if (old.mask || old.x0 != it.x0 || old.y0 != it.y0 || old.x1 != it.x1 || old.y1 != it.y1)
            continue;
        memcpy(s_on->ink + old.at, s_on->ink + s_on->inkUsed, n * sizeof *s_on->ink);
        memmove(s_on->items + i, s_on->items + i + 1, (size_t)(s_on->count - i - 1) * sizeof *s_on->items);
        it.at = old.at;
        it.sum = SumUnder((const U8 *)Log, TabOffLine[1], x0, y0, x1, y1);
        s_on->items[s_on->count - 1] = it;
        return;
    }
    if (s_on->count == MAX_ITEMS)
        return;
    it.at = s_on->inkUsed;
    it.sum = SumUnder((const U8 *)Log, TabOffLine[1], x0, y0, x1, y1);
    s_on->items[s_on->count++] = it;
    s_on->inkUsed += n;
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

// Ink over a pixel of the frame: r, g and b the ink's colours each times its share, rest the share
// left of full. A pixel a GPU renderer shows its scene through has no alpha: it takes the ink's
// share for it, and the renderer mixes the two.
U32 Over(U32 d, U32 r, U32 g, U32 b, U32 rest, U32 full) {
    const U32 half = full / 2, alpha = d >> 24;
    if (alpha == 0xFF)
        return 0xFF000000u | (r + rest * (d >> 16 & 0xFF) + half) / full << 16 |
               (g + rest * (d >> 8 & 0xFF) + half) / full << 8 | (b + rest * (d & 0xFF) + half) / full;
    const U64 under = (U64)rest * alpha, all = (U64)(full - rest) * 255 + under;
    if (!all)
        return d;
    return (U32)((all + half) / full) << 24 |
           (U32)(((U64)r * 255 + under * (d >> 16 & 0xFF) + all / 2) / all) << 16 |
           (U32)(((U64)g * 255 + under * (d >> 8 & 0xFF) + all / 2) / all) << 8 |
           (U32)(((U64)b * 255 + under * (d & 0xFF) + all / 2) / all);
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
        const U16 *upper = s_on->ink + it.at + (size_t)((j + 1) * stride + 1), *lower = upper + stride;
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
            U32 r = 0, g = 0, b = 0, rest = 0;
            for (int k = 0; k < 4; k++) {
                if (v[k] == NO_INK) {
                    rest += part[k];
                } else {
                    const U8 *c = palette + v[k] * 3;
                    r += part[k] * c[0], g += part[k] * c[1], b += part[k] * c[2];
                }
            }
            row[X] = Over(row[X], r, g, b, rest, FULL * FULL);
        }
    }
}

void BlendMask(const Item &it, U32 *argb, U32 pitch, const U8 *palette) {
    const S32 w = it.x1 - it.x0 + 1;
    const U8 *c = palette + it.colour * 3;
    const U16 *shares = s_on->ink + it.at + (size_t)(w + 2) + 1;
    for (S32 y = it.y0; y <= it.y1; y++, shares += w + 2) {
        U32 *row = (U32 *)((U8 *)argb + (size_t)y * pitch) + it.x0;
        for (S32 x = 0; x < w; x++) {
            const U32 a = shares[x];
            if (a)
                row[x] = Over(row[x], c[0] * a, c[1] * a, c[2] * a, 255 - a, 255);
        }
    }
}

void Forget() {
    s_on->count = s_on->mark = 0;
    s_on->inkUsed = 0;
}

// The screen changed under what was captured: it has no place there.
void ForgetOtherScreens() {
    for (int l = 0; l < 2; l++)
        if (s_layers[l].sw != Now().sw || s_layers[l].sh != Now().sh)
            s_layers[l].count = s_layers[l].mark = 0, s_layers[l].inkUsed = 0;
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
    if (Now().whole && !OnPlay())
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
    if (*x0 >= *x1 || *y0 >= *y1 || s_on->count == MAX_ITEMS)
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

PlayInk::PlayInk() : before(s_on) { s_on = &s_layers[1]; }
PlayInk::~PlayInk() { s_on = (Layer *)before; }
void Canvas_BeginPlay(void) {
    const PlayInk play;
    Forget();
}
void Canvas_BeginWindow(void) {
    Forget();
    s_closed = false;
}
void Canvas_BeginFrame(void) {
    Canvas_BeginPlay();
    Canvas_BeginWindow();
}
void Canvas_Mark(void) { s_on->mark = s_on->count; }
void Canvas_ForgetSinceMark(void) {
    for (int i = s_on->mark; i < s_on->count; i++) // their pixels lie after the others'
        s_on->inkUsed = s_on->items[i].at < s_on->inkUsed ? s_on->items[i].at : s_on->inkUsed;
    s_on->count = s_on->mark;
}
// Whether a part of an item, what its clip leaves of it, has any ink.
static bool HasInk(const Item &it) {
    const U16 *ink = s_on->ink + it.at;
    const S32 stride = it.x1 - it.x0 + 1 + 2;
    const Fit &f = Now();
    for (S32 y = it.y0; y <= it.y1; y++) {
        if (f.by + (float)(y + 1) * f.s <= (float)it.cy0 || f.by + (float)y * f.s >= (float)it.cy1)
            continue;
        for (S32 x = it.x0; x <= it.x1; x++)
            if (ink[(size_t)(y - it.y0 + 1) * stride + (x - it.x0 + 1)] != NO_INK &&
                f.bx + (float)(x + 1) * f.s > (float)it.cx0 && f.bx + (float)x * f.s < (float)it.cx1)
                return true;
    }
    return false;
}
static void Sink(S32 x0, S32 y0, S32 x1, S32 y1) {
    static bool under[MAX_ITEMS];
    const S32 X0 = Canvas_X(x0), Y0 = Canvas_Y(y0), X1 = Canvas_X(x1 + 1), Y1 = Canvas_Y(y1 + 1);
    const U8 *log = (const U8 *)Log;
    const U32 pitch = TabOffLine[1];
    S32 a, b, c, d;
    // What was drawn over since goes, as it would when painted: found before any of it is written.
    int kept = 0, mark = 0;
    for (int i = 0; i < s_on->count; i++) {
        const Item it = s_on->items[i];
        const bool shows = Covered(it, &a, &b, &c, &d);
        const bool in = shows && !it.mask && a < X1 && c > X0 && b < Y1 && d > Y0;
        if (in && !it.unseen && SumUnder(log, pitch, a, b, c, d) != it.sum)
            continue;
        mark += i < s_on->mark;
        under[kept] = in;
        s_on->items[kept++] = it;
    }
    s_on->count = kept, s_on->mark = mark;
    for (int i = 0; i < s_on->count; i++) {
        if (!under[i])
            continue;
        Item in = s_on->items[i];
        in.cx0 = in.cx0 < X0 ? X0 : in.cx0, in.cy0 = in.cy0 < Y0 ? Y0 : in.cy0;
        in.cx1 = in.cx1 > X1 ? X1 : in.cx1, in.cy1 = in.cy1 > Y1 ? Y1 : in.cy1;
        Squares(in, s_on->ink + in.at);
    }
    // The rest of each, in up to four parts round the box: the same pixels under another clip.
    for (int i = s_on->count - 1; i >= 0; i--) {
        if (!under[i])
            continue;
        const Item whole = s_on->items[i];
        Item part[4] = {whole, whole, whole, whole};
        part[0].cy1 = whole.cy1 > Y0 ? Y0 : whole.cy1;
        part[1].cy0 = whole.cy0 < Y1 ? Y1 : whole.cy0;
        for (int k = 2; k < 4; k++) {
            part[k].cy0 = whole.cy0 < Y0 ? Y0 : whole.cy0;
            part[k].cy1 = whole.cy1 > Y1 ? Y1 : whole.cy1;
        }
        part[2].cx1 = whole.cx1 > X0 ? X0 : whole.cx1;
        part[3].cx0 = whole.cx0 < X1 ? X1 : whole.cx0;
        // One wholly in the box leaves nothing, not even the soft edge past the last whole pixel. Nor
        // does a part with nothing in it: a row drawn again each frame would leave one each time.
        const bool all = whole.x0 >= x0 && whole.y0 >= y0 && whole.x1 <= x1 && whole.y1 <= y1;
        int n = 0;
        for (int k = 0; k < 4 && !all; k++) {
            if (!Covered(part[k], &a, &b, &c, &d) || !HasInk(part[k]) || s_on->count - 1 + n == MAX_ITEMS)
                continue;
            part[k].sum = SumUnder(log, pitch, a, b, c, d);
            part[n++] = part[k];
        }
        memmove(s_on->items + i + n, s_on->items + i + 1, (size_t)(s_on->count - i - 1) * sizeof *s_on->items);
        memcpy(s_on->items + i, part, (size_t)n * sizeof *part);
        s_on->count += n - 1;
        s_on->mark += i < s_on->mark ? n - 1 : 0;
    }
}
void Canvas_Sink(S32 x0, S32 y0, S32 x1, S32 y1) {
    ForgetOtherScreens();
    {
        const PlayInk play;
        Sink(x0, y0, x1, y1);
    }
    if (!Now().whole) // else it is in Log already
        Sink(x0, y0, x1, y1);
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
bool Canvas_PaintsOver(void) { return s_layers[0].count > 0 || s_layers[1].count > 0; }

void Canvas_PutInto(void *screen) {
    void *const log = Log;
    ForgetOtherScreens();
    for (int l = 1; l >= 0; l--)
        for (int i = 0; i < s_layers[l].count; i++) {
            const Item it = s_layers[l].items[i];
            const U16 *ink = s_layers[l].ink + it.at;
            S32 x0, y0, x1, y1;
            Covered(it, &x0, &y0, &x1, &y1);
            if (!it.unseen && SumUnder((const U8 *)log, TabOffLine[1], x0, y0, x1, y1) != it.sum)
                continue;
            Log = screen;
            if (!it.mask) {
                Squares(it, ink);
            } else {
                const S32 stride = x1 - x0 + 2;
                for (S32 y = y0; y < y1; y++)
                    for (S32 x = x0; x < x1; x++)
                        if (ink[(size_t)(y - y0 + 1) * stride + (x - x0) + 1] >= 128)
                            ((U8 *)screen)[TabOffLine[y] + x] = it.colour;
            }
            Log = log;
        }
}

static void PaintLayer(U32 *argb, U32 pitch, U32 w, const U8 *canvas, const U8 *palette) {
    int kept = 0, mark = 0;
    for (int i = 0; i < s_on->count; i++) {
        Item it = s_on->items[i];
        S32 x0, y0, x1, y1;
        Covered(it, &x0, &y0, &x1, &y1);
        const U32 sum = SumUnder(canvas, w, x0, y0, x1, y1);
        if (!it.unseen && sum != it.sum)
            continue; // drawn over since: gone for good
        it.sum = sum, it.unseen = false;
        if (it.mask)
            BlendMask(it, argb, pitch, palette);
        else
            Blend(it, argb, pitch, palette);
        mark += i < s_on->mark;
        s_on->items[kept++] = it;
    }
    s_on->count = kept, s_on->mark = mark;
}

void Canvas_Paint(U32 *argb, U32 pitch, U32 w, U32 h, const U8 *canvas, const U8 *palette, S32 light) {
    if (!Canvas_PaintsOver())
        return;
    const Fit &f = Now();
    ForgetOtherScreens();
    if (w != f.sw || h != f.sh) {
        Canvas_BeginPlay();
        Forget();
        return;
    }
    {
        const PlayInk play;
        if (light) {
            PaintLayer(argb, pitch, w, canvas, palette);
        } else { // the scene has gone to black, and what was shown over it; what the next one has stays
            int kept = 0;
            for (int i = 0; i < s_on->count; i++)
                if (s_on->items[i].unseen)
                    s_on->items[kept++] = s_on->items[i];
            s_on->count = kept, s_on->mark = 0;
        }
    }
    if (!s_on->count)
        return;
    if (s_closed && (light == 0 || light > s_closedLight)) {
        Forget();
        return;
    }
    s_closedLight = light;
    PaintLayer(argb, pitch, w, canvas, palette);
}
