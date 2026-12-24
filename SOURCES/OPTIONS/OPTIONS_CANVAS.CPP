// The new menu's canvas (OPTIONS_CANVAS.H says what it is).
#include "OPTIONS_CANVAS.H"

#include <SVGA/BOX.H>
#include <SVGA/CLIP.H>
#include <SVGA/FIL_LINE.H>
#include <SVGA/SCREEN.H>

#include <math.h>
#include <stdlib.h>
#include <string.h>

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
    f.bx = floorf(((float)sw - f.s * (float)f.w) / 2.0f);
    f.by = floorf(((float)sh - f.s * (float)f.h) / 2.0f);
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
    size_t at;              // its pixels in s_ink, a palette index or NO_INK
    U32 sum;                // Log under it when it was drawn
};
enum { MAX_ITEMS = 4096 };
Item s_items[MAX_ITEMS];
int s_count;
U16 *s_ink;
size_t s_inkUsed, s_inkRoom;
U8 *s_scratch[2]; // a Log for each pass
size_t s_scratchRoom;
bool s_closed;
S32 s_closedLight;

U32 SumUnder(const U8 *frame, U32 pitch, S32 x0, S32 y0, S32 x1, S32 y1) {
    U32 h = 2166136261u;
    for (S32 y = y0; y < y1; y++)
        for (S32 x = x0; x < x1; x++)
            h = (h ^ frame[(size_t)y * pitch + (size_t)x]) * 16777619u;
    return h;
}

// The part of the screen an item takes. False when it is all clipped away.
bool Covered(const Item &it, S32 *x0, S32 *y0, S32 *x1, S32 *y1) {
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
    const S32 w = it.x1 - it.x0 + 1;
    for (S32 j = it.y0; j <= it.y1; j++) {
        S32 y0 = Canvas_Y(j), y1 = Canvas_Y(j + 1);
        y0 = y0 < it.cy0 ? it.cy0 : y0, y1 = y1 > it.cy1 ? it.cy1 : y1;
        for (S32 i = it.x0; i <= it.x1; i++) {
            const U16 v = ink[(j - it.y0) * w + (i - it.x0)];
            if (v == NO_INK)
                continue;
            S32 x0 = Canvas_X(i), x1 = Canvas_X(i + 1);
            x0 = x0 < it.cx0 ? it.cx0 : x0, x1 = x1 > it.cx1 ? it.cx1 : x1;
            for (S32 y = y0; x0 < x1 && y < y1; y++)
                memset((U8 *)Log + TabOffLine[y] + x0, v, (size_t)(x1 - x0));
        }
    }
}

// Room in s_ink for a box's pixels. NULL, and nothing is drawn, without the memory.
U16 *RoomFor(size_t n) {
    if (s_inkUsed + n > s_inkRoom) {
        const size_t room = (s_inkUsed + n) * 2;
        U16 *more = (U16 *)realloc(s_ink, room * sizeof *more);
        if (!more)
            return NULL;
        s_ink = more, s_inkRoom = room;
    }
    return s_ink + s_inkUsed;
}

// The item for a box, its clip the one now. False when all of it is clipped away.
bool Place(Item &it, S32 x0, S32 y0, S32 x1, S32 y1) {
    it.x0 = x0, it.y0 = y0, it.x1 = x1, it.y1 = y1;
    {
        const ScreenClip clip;
        it.cx0 = ClipXMin, it.cy0 = ClipYMin, it.cx1 = ClipXMax + 1, it.cy1 = ClipYMax + 1;
    }
    S32 a, b, c, d;
    return Covered(it, &a, &b, &c, &d);
}

void Keep(Item &it, size_t n) {
    if (s_count == MAX_ITEMS)
        return;
    S32 x0, y0, x1, y1;
    Covered(it, &x0, &y0, &x1, &y1);
    it.at = s_inkUsed;
    it.sum = SumUnder((const U8 *)Log, TabOffLine[1], x0, y0, x1, y1);
    s_items[s_count++] = it;
    s_inkUsed += n;
}

// Every pixel its exact square on the screen; a screen pixel takes the share of each it covers, so
// strokes keep one weight, their edges at most a pixel soft.
void Blend(const Item &it, U32 *argb, U32 pitch, const U8 *palette) {
    const Fit &f = Now();
    S32 X0, Y0, X1, Y1;
    if (!Covered(it, &X0, &Y0, &X1, &Y1))
        return;
    const U16 *ink = s_ink + it.at;
    const S32 w = it.x1 - it.x0 + 1, h = it.y1 - it.y0 + 1;
    const float ox = f.bx + (float)it.x0 * f.s, oy = f.by + (float)it.y0 * f.s, area = f.s * f.s;
    for (S32 Y = Y0; Y < Y1; Y++) {
        const float v0 = ((float)Y - oy) / f.s, v1 = ((float)Y + 1 - oy) / f.s;
        S32 j0 = (S32)floorf(v0), j1 = (S32)ceilf(v1);
        j0 = j0 < 0 ? 0 : j0, j1 = j1 > h ? h : j1;
        U32 *row = (U32 *)((U8 *)argb + (size_t)Y * pitch);
        for (S32 X = X0; X < X1; X++) {
            const float u0 = ((float)X - ox) / f.s, u1 = ((float)X + 1 - ox) / f.s;
            S32 i0 = (S32)floorf(u0), i1 = (S32)ceilf(u1);
            i0 = i0 < 0 ? 0 : i0, i1 = i1 > w ? w : i1;
            float a = 0, r = 0, g = 0, b = 0;
            for (S32 j = j0; j < j1; j++) {
                const float high = (v1 < (float)(j + 1) ? v1 : (float)(j + 1)) - (v0 > (float)j ? v0 : (float)j);
                for (S32 i = i0; i < i1; i++) {
                    const U16 v = ink[j * w + i];
                    if (v == NO_INK)
                        continue;
                    const float broad = (u1 < (float)(i + 1) ? u1 : (float)(i + 1)) - (u0 > (float)i ? u0 : (float)i);
                    if (high <= 0 || broad <= 0)
                        continue;
                    const U8 *c = palette + v * 3;
                    const float share = high * broad * area;
                    a += share, r += share * c[0], g += share * c[1], b += share * c[2];
                }
            }
            if (a <= 0)
                continue;
            if (a > 1.0f)
                r /= a, g /= a, b /= a, a = 1.0f;
            const U32 d = row[X];
            const U32 nr = (U32)(r + (float)(d >> 16 & 0xFF) * (1 - a) + 0.5f);
            const U32 ng = (U32)(g + (float)(d >> 8 & 0xFF) * (1 - a) + 0.5f);
            const U32 nb = (U32)(b + (float)(d & 0xFF) * (1 - a) + 0.5f);
            row[X] = 0xFF000000u | nr << 16 | ng << 8 | nb;
        }
    }
}

void Forget() {
    s_count = 0;
    s_inkUsed = 0;
}

} // namespace

U32 Canvas_W(void) { return Now().w; }
U32 Canvas_H(void) { return Now().h; }
bool Canvas_Wide(void) { return Now().wide; }
bool Canvas_Plain(void) { return Now().whole == 1; }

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

Ink::Ink(S32 x0, S32 y0, S32 x1, S32 y1) : m_x0(x0), m_y0(y0), m_x1(x1), m_y1(y1), m_pass(0), m_log(Log) {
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
    const size_t n = (size_t)(m_x1 - m_x0 + 1) * (size_t)(m_y1 - m_y0 + 1);
    U16 *out = RoomFor(n);
    Item it;
    if (!out || !Place(it, m_x0, m_y0, m_x1, m_y1))
        return false;
    U16 *o = out;
    for (S32 y = m_y0; y <= m_y1; y++)
        for (S32 x = m_x0; x <= m_x1; x++) {
            const U8 a = s_scratch[0][TabOffLine[y] + x], b = s_scratch[1][TabOffLine[y] + x];
            *o++ = a == b ? a : (U16)NO_INK;
        }
    if (Now().whole)
        Squares(it, out);
    else
        Keep(it, n);
    return false;
}

void Canvas_Box(S32 x0, S32 y0, S32 x1, S32 y1, S32 colour) {
    const ScreenClip clip;
    Box(Canvas_X(x0), Canvas_Y(y0), Canvas_X(x1 + 1) - 1, Canvas_Y(y1 + 1) - 1, colour);
}

void Canvas_Line(S32 x0, S32 y0, S32 x1, S32 y1, S32 colour) {
    for (Ink ink(x0, y0, x1, y1); ink.Pass();)
        Line(x0, y0, x1, y1, colour);
}

void Canvas_Picture(S32 x, S32 y, S32 w, S32 h, const U8 *pixels) {
    if (Canvas_Plain()) {
        for (S32 j = 0; j < h; j++)
            memcpy((U8 *)Log + TabOffLine[y + j] + x, pixels + j * w, (size_t)w);
        return;
    }
    const size_t n = (size_t)w * (size_t)h;
    U16 *out = RoomFor(n);
    Item it;
    if (!out || !Place(it, x, y, x + w - 1, y + h - 1))
        return;
    for (size_t i = 0; i < n; i++)
        out[i] = pixels[i];
    Squares(it, out);
    if (!Now().whole)
        Keep(it, n);
}

void Canvas_BeginFrame(void) {
    Forget();
    s_closed = false;
}
void Canvas_MenuClosed(bool fading) {
    if (!fading)
        Forget();
    s_closed = true;
    s_closedLight = 256;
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
    int kept = 0;
    for (int i = 0; i < s_count; i++) {
        const Item it = s_items[i];
        S32 x0, y0, x1, y1;
        Covered(it, &x0, &y0, &x1, &y1);
        if (SumUnder(canvas, w, x0, y0, x1, y1) != it.sum)
            continue; // drawn over since: gone for good
        Blend(it, argb, pitch, palette);
        s_items[kept++] = it;
    }
    s_count = kept;
}
