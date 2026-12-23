// The game menu's title, the LBA 2 logo with the cc (OPTIONS_LOGO.H says more).
#include "OPTIONS_LOGO.H"

#include "LOGO_PATHS.H" // generated from assets/logo by cmake/gen_logo.cmake

#include <math.h>
#include <stdlib.h>
#include <string.h>

namespace { // the types here have plain names, which other files use for their own

// ───────────────────────────── What was measured ─────────────────────────────
//
// Everything below is in the logo's units: one unit is one pixel of the 320x200 video, the
// origin the top left of the settled logo's ink, which sits at (ORIGIN_X, ORIGIN_Y) of the
// video frame. Times are in video frames (15 a second) counted from frame 144, the first
// frame of the build-in.

static const float ORIGIN_X = 33.67f, ORIGIN_Y = 23.08f;
static const float FPS = 15.0f;

// The fill, from the interior of the settled frames (median of 204 to 214, more than 3.5
// pixels inside the edge). The video's palette gives it in flat bands; these are the bands'
// centres along x (the ramp has no vertical term: under 0.04 a pixel in every channel).
struct Stop {
    float x, r, g, b;
};
static const Stop kRamp[] = {
    {-3.67f, 251, 251, 170},
    {8.33f, 251, 251, 166},
    {24.33f, 251, 247, 138},
    {66.33f, 251, 251, 117},
    {101.33f, 251, 251, 117},
    {125.33f, 251, 219, 105},
    {144.33f, 251, 195, 101},
    {163.33f, 251, 174, 101},
    {183.33f, 251, 158, 105},
    {209.33f, 243, 125, 97},
    {238.33f, 235, 89, 65},
    {256.33f, 232, 80, 58},
};

// The bevel: near the edge the fill is lit from the upper left, pale on edges facing left
// and up, red on edges facing down and right. Fitted to the settled frames between 1 and
// 4.5 pixels inside the edge. With a the direction the edge faces (0 right, 90 degrees up)
// and w(a) = k0 + k1 cos a + k2 sin a + k3 cos 2a + k4 sin 2a, times a weight that is 1 up
// to BEVEL_FULL inside the edge and nothing from BEVEL_END: blue goes w of the way to
// BEVEL_PALE, green is scaled by 1 + w (never over the ramp's 251), red stays.
static const float BEVEL_FULL = 1.2f, BEVEL_END = 3.3f, BEVEL_PALE = 225.0f, GREEN_TOP = 251.0f;
static const float kBevelBlue[5] = {0.397f, -0.367f, 0.250f, 0.257f, 0.097f};
static const float kBevelGreen[5] = {0.096f, -0.123f, 0.169f, 0.040f, 0.177f};

// The fade (frames 144 to 172, the fill's median over the settled colour in three bands
// across the logo): red, the fill's brightest channel, climbs evenly from nothing at frame
// 144 to full at 160.5, which is the opacity. Green and blue stay at 0.66 of their share
// until frame 160 (a darker orange), then climb to full by frame 170.
static const float FADE_FRAMES = 16.5f;
static const float TINT_DARK = 0.66f, TINT_FROM = 16.0f, TINT_TO = 26.0f;

// A ripple: a ring of water spreading from a centre, bending what it crosses along the
// ring's radius. At radius r the picture is moved by
//   amp * exp(-((r - R) / width)^2 / 2) * sin(2 pi (r - R) / length + phase + drift * (f - from))
// with R = speed * (f - born) the ring's radius at video frame f. Each was fitted by warping
// the settled shape and comparing it with the frames' shapes.
struct Wave {
    float cx, cy;      // the centre
    float speed, born; // units a frame; the frame the ring leaves the centre
    float amp, width, length, phase, drift;
    float from, to; // the frames it is drawn between, faded in and out over WAVE_EDGE
};
static const float WAVE_EDGE = 2.0f;
enum { WAVES = 2 };
static const Wave kWave[WAVES] = {
    // from above the 2's right, frames 153 to 171
    {299.39f - ORIGIN_X, -38.03f - ORIGIN_Y, 11.575f, 141.5f - 144.0f, 19.0f, 16.0f, 44.5f, 1.265f, -0.106f, 5.0f, 30.0f},
    // from where the 2 lands, frames 171 to 185
    {263.49f - ORIGIN_X, 33.87f - ORIGIN_Y, 7.58f, 164.0f - 144.0f, 14.6f, 9.7f, 38.7f, 0.776f, -0.089f, 21.0f, 42.0f},
};

// The blue rings ride the first ripple: two bands behind its crest, broken into dashes
// along their length (frames 155 to 171; the bands' place, width and colour read from the
// frames, the dashes drawn to look like them, not fitted). They show from straight left of the
// centre down to RING_SECTOR below that, as the video's do, and are gone RING_SECTOR_FADE
// further round.
static const float RING_FROM = 10.0f, RING_TO = 28.5f;
static const float kRingOffset[2] = {2.0f, -36.0f};
static const float kRingWidth[2] = {3.6f, 4.6f};
static const float RING_SECTOR = 0.96f, RING_SECTOR_FADE = 0.45f;
static const float kRingBlue[3] = {92, 92, 232}, kRingPale[3] = {120, 170, 200};
static const float RING_REACH = 0.3f; // how far past the ink they are drawn, of its size

// The 2: nothing until frame 165, whole at 166.5 and wound into a thin swirl larger than
// itself; it unwinds, turning back and forth past its place and squashing wide and tall by
// turns, fills out and is still by frame 178 (read from frames 165 to 178, drawn to look
// like them, not fitted).
static const float TWO_X = 263.9f - ORIGIN_X, TWO_Y = 40.5f - ORIGIN_Y, TWO_REACH = 36.0f;
static const float TWO_FROM = 21.0f, TWO_FADE = 1.5f, TWO_TO = 34.0f;
static const float TWO_TWIST = 2.2f, TWO_GROW = 0.35f, TWO_THIN = 1.2f, TWO_SQUASH = 0.3f;

// The cc of LBA2 Classic Community: ours, not the video's, so nothing here is measured. It comes
// last, when the second ripple has left (the maintainer, 2026-11-17: the intro's build-in stays as
// it is and the cc arrives as its own short beat): each c fades in over CC_FADE frames while it
// settles from CC_GROW larger over CC_SETTLE, the second c CC_GAP frames after the first.
static const float CC_FROM = 40.0f, CC_GAP = 2.5f, CC_FADE = 2.5f, CC_SETTLE = 4.5f, CC_GROW = 0.35f;
static const float BUILD_END = 47.0f; // CC_FROM + CC_GAP + CC_SETTLE

// The idle ripple replays the intro's ripples from RIPPLE_FROM to RIPPLE_END, the logo whole and
// bright, at half their height and without the blue rings.
static const float RIPPLE_FROM = 5.0f, RIPPLE_END = 42.0f, RIPPLE_GENTLE = 0.5f;
static const U32 RIPPLE_EVERY_MS = 30000;

// ───────────────────────────── The fields ─────────────────────────────
//
// A shape is kept as its distance to the edge and its colour over a grid of texels, so it can be
// drawn at any size, bent and turned, with a clean edge.

static const int TEX = 3;        // texels a unit
static const float PAD = 8.0f;   // units of field round the ink
static const float RANGE = 6.0f; // distances are exact up to this far from the edge

struct Texel {
    float d; // units inside the edge (negative outside)
    U8 r, g, b, pad;
};
struct Field {
    Texel *t;
    int gw, gh;
    float ox, oy; // the grid's top left corner, in units
    float ex, ey; // and its bottom right
    float cx, cy; // the middle of the shape's box
};
static Field s_logo;
static Field s_cc[2]; // a field for each c, since each moves by itself
static bool s_tried, s_ready;
static const float INK_W = LOGO_LBA2_W, INK_H = LOGO_LBA2_H;

struct Seg {
    float x0, y0, x1, y1;
};
static const int CURVE_STEPS = 10;

// A path's outline as line segments; returns how many, and writes them when `out` is not NULL.
static int PathSegments(const float *p, int count, Seg *out) {
    float cx = 0, cy = 0, sx = 0, sy = 0; // where the pen is, and where the outline began
    int n = 0;
    for (int at = 0; at < count;) {
        const int op = (int)p[at++];
        if (op == LOGO_M) {
            cx = sx = p[at], cy = sy = p[at + 1];
            at += 2;
        } else if (op == LOGO_C) {
            const float *v = p + at;
            float px = cx, py = cy;
            for (int i = 1; i <= CURVE_STEPS; i++) {
                const float t = (float)i / CURVE_STEPS, u = 1 - t;
                const float x = u * u * u * cx + 3 * u * u * t * v[0] + 3 * u * t * t * v[2] + t * t * t * v[4];
                const float y = u * u * u * cy + 3 * u * u * t * v[1] + 3 * u * t * t * v[3] + t * t * t * v[5];
                if (out) {
                    out[n].x0 = px, out[n].y0 = py;
                    out[n].x1 = x, out[n].y1 = y;
                }
                n++;
                px = x, py = y;
            }
            cx = v[4], cy = v[5];
            at += 6;
        } else {
            if (out) {
                out[n].x0 = cx, out[n].y0 = cy;
                out[n].x1 = sx, out[n].y1 = sy;
            }
            n++;
            cx = sx, cy = sy;
        }
    }
    return n;
}

static float MinF(float a, float b) { return a < b ? a : b; }
static float MaxF(float a, float b) { return a > b ? a : b; }
static S32 MinS(S32 a, S32 b) { return a < b ? a : b; }
static S32 MaxS(S32 a, S32 b) { return a > b ? a : b; }
static inline float Clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1
                                                                : v; }
static inline float Smooth(float v) {
    v = Clamp01(v);
    return v * v * (3 - 2 * v);
}
static inline U8 Byte(float v) { return (U8)(v < 0 ? 0 : v > 255 ? 255
                                                                 : v + 0.5f); }

static void RampAt(float x, float rgb[3]) {
    const int n = (int)(sizeof kRamp / sizeof kRamp[0]);
    int i = 0;
    while (i < n - 2 && x > kRamp[i + 1].x)
        i++;
    const Stop &a = kRamp[i], &b = kRamp[i + 1];
    const float t = Clamp01((x - a.x) / (b.x - a.x));
    rgb[0] = a.r + (b.r - a.r) * t;
    rgb[1] = a.g + (b.g - a.g) * t;
    rgb[2] = a.b + (b.b - a.b) * t;
}

// Marks a row's texels inside the outline: between its crossings of the row's centre line, taken
// in pairs.
enum { MAX_CROSSINGS = 64 };
static void InsideRow(const Seg *segs, int count, const Field &F, int j, U8 *inside) {
    const float y = ((float)j + 0.5f) / TEX + F.oy;
    float xs[MAX_CROSSINGS];
    int n = 0;
    for (int k = 0; k < count && n < MAX_CROSSINGS; k++) {
        const Seg &s = segs[k];
        if ((s.y0 <= y) == (s.y1 <= y))
            continue;
        const float x = s.x0 + (s.x1 - s.x0) * (y - s.y0) / (s.y1 - s.y0);
        int at = n++;
        for (; at > 0 && xs[at - 1] > x; at--)
            xs[at] = xs[at - 1];
        xs[at] = x;
    }
    memset(inside, 0, (size_t)F.gw);
    for (int k = 0; k + 1 < n; k += 2) {
        const int i0 = MaxS(0, (S32)ceilf((xs[k] - F.ox) * TEX - 0.5f));
        const int i1 = MinS(F.gw - 1, (S32)floorf((xs[k + 1] - F.ox) * TEX - 0.5f));
        for (int i = i0; i <= i1; i++)
            inside[i] = 1;
    }
}

// The way from the nearest place on the outline to a texel, and its length squared.
struct Near {
    float dx, dy, d2;
};

// Each segment measured to the texels within RANGE of it, each texel keeping the nearest.
static void Nearest(const Seg *segs, int count, const Field &F, Near *grid) {
    for (int k = 0; k < F.gw * F.gh; k++) {
        grid[k].dx = grid[k].dy = 0;
        grid[k].d2 = RANGE * RANGE;
    }
    for (int k = 0; k < count; k++) {
        const Seg &s = segs[k];
        const float ex = s.x1 - s.x0, ey = s.y1 - s.y0, len2 = ex * ex + ey * ey;
        const int i0 = MaxS(0, (S32)floorf((MinF(s.x0, s.x1) - RANGE - F.ox) * TEX));
        const int i1 = MinS(F.gw - 1, (S32)ceilf((MaxF(s.x0, s.x1) + RANGE - F.ox) * TEX));
        const int j0 = MaxS(0, (S32)floorf((MinF(s.y0, s.y1) - RANGE - F.oy) * TEX));
        const int j1 = MinS(F.gh - 1, (S32)ceilf((MaxF(s.y0, s.y1) + RANGE - F.oy) * TEX));
        for (int j = j0; j <= j1; j++) {
            const float y = ((float)j + 0.5f) / TEX + F.oy;
            for (int i = i0; i <= i1; i++) {
                const float x = ((float)i + 0.5f) / TEX + F.ox;
                const float t = len2 > 0 ? Clamp01(((x - s.x0) * ex + (y - s.y0) * ey) / len2) : 0;
                const float dx = x - (s.x0 + ex * t), dy = y - (s.y0 + ey * t), d2 = dx * dx + dy * dy;
                Near &g = grid[j * F.gw + i];
                if (d2 < g.d2) {
                    g.dx = dx, g.dy = dy;
                    g.d2 = d2;
                }
            }
        }
    }
}

// The colour at a texel: the ramp, and near the edge the bevel by the way the edge faces.
static void Colour(float x, const Near &g, float dist, bool in, float rgb[3]) {
    RampAt(x, rgb);
    if (dist >= RANGE || dist <= 1e-4f)
        return;
    const float out = in ? -1.0f : 1.0f;
    const float c = out * g.dx / dist, s = -out * g.dy / dist; // y grows downwards
    const float weight = in ? Clamp01((BEVEL_END - dist) / (BEVEL_END - BEVEL_FULL)) : 1.0f;
    const float turn[5] = {1, c, s, c * c - s * s, 2 * c * s};
    float blue = 0, green = 0;
    for (int k = 0; k < 5; k++) {
        blue += kBevelBlue[k] * turn[k];
        green += kBevelGreen[k] * turn[k];
    }
    rgb[2] += weight * blue * (BEVEL_PALE - rgb[2]);
    rgb[1] = MinF(rgb[1] * (1 + weight * green), GREEN_TOP);
}

static bool BuildField(Field &F, const Seg *segs, int count) {
    float x0 = segs[0].x0, y0 = segs[0].y0, x1 = x0, y1 = y0;
    for (int k = 0; k < count; k++) {
        x0 = MinF(x0, segs[k].x1), y0 = MinF(y0, segs[k].y1);
        x1 = MaxF(x1, segs[k].x1), y1 = MaxF(y1, segs[k].y1);
    }
    F.ox = x0 - PAD, F.oy = y0 - PAD;
    F.cx = (x0 + x1) * 0.5f, F.cy = (y0 + y1) * 0.5f;
    F.gw = (int)ceilf((x1 - x0 + 2 * PAD) * TEX);
    F.gh = (int)ceilf((y1 - y0 + 2 * PAD) * TEX);
    F.ex = F.ox + (float)F.gw / TEX, F.ey = F.oy + (float)F.gh / TEX;
    const size_t texels = (size_t)F.gw * (size_t)F.gh;
    F.t = (Texel *)malloc(texels * sizeof(Texel));
    Near *grid = (Near *)malloc(texels * sizeof(Near));
    U8 *inside = (U8 *)malloc((size_t)F.gw);
    const bool ok = F.t && grid && inside;
    if (ok) {
        Nearest(segs, count, F, grid);
        for (int j = 0; j < F.gh; j++) {
            InsideRow(segs, count, F, j, inside);
            for (int i = 0; i < F.gw; i++) {
                const Near &g = grid[j * F.gw + i];
                Texel &t = F.t[j * F.gw + i];
                const float dist = sqrtf(g.d2);
                float rgb[3];
                Colour(((float)i + 0.5f) / TEX + F.ox, g, dist, inside[i] != 0, rgb);
                t.d = inside[i] ? dist : -dist;
                t.r = Byte(rgb[0]), t.g = Byte(rgb[1]), t.b = Byte(rgb[2]);
                t.pad = 0;
            }
        }
    }
    free(grid);
    free(inside);
    return ok;
}

struct Path {
    const float *p;
    int count;
};
#define LOGO_PATH(a) a, (int)(sizeof a / sizeof a[0])

// One field out of `n` paths.
static bool BuildPaths(Field &F, const Path *paths, int n) {
    int count = 0;
    for (int k = 0; k < n; k++)
        count += PathSegments(paths[k].p, paths[k].count, NULL);
    Seg *segs = (Seg *)malloc((size_t)count * sizeof(Seg));
    if (!segs)
        return false;
    count = 0;
    for (int k = 0; k < n; k++)
        count += PathSegments(paths[k].p, paths[k].count, segs + count);
    const bool ok = BuildField(F, segs, count);
    free(segs);
    return ok;
}

} // namespace

bool Logo_Ready(void) {
    static const Path kLogo[2] = {{LOGO_PATH(LOGO_LBA2_PATH0)}, {LOGO_PATH(LOGO_LBA2_PATH1)}};
    static const Path kCc[2] = {{LOGO_PATH(LOGO_CC_PATH0)}, {LOGO_PATH(LOGO_CC_PATH1)}};
    if (!s_tried) {
        s_tried = true;
        s_ready = BuildPaths(s_logo, kLogo, 2) && BuildPaths(s_cc[0], &kCc[0], 1) && BuildPaths(s_cc[1], &kCc[1], 1);
    }
    return s_ready;
}

float Logo_Aspect(void) { return INK_W / INK_H; }

namespace {

// Where a field is read: the texel, and how far to the next one each way.
struct Spot {
    int i, j;
    float a, b;
};

// The distance at (x, y) units, between texels.
static inline float FieldD(const Field &F, float x, float y, Spot *at) {
    float u = (x - F.ox) * TEX - 0.5f, v = (y - F.oy) * TEX - 0.5f;
    const float uTop = (float)F.gw - 1.001f, vTop = (float)F.gh - 1.001f;
    u = u < 0 ? 0 : u > uTop ? uTop
                             : u;
    v = v < 0 ? 0 : v > vTop ? vTop
                             : v;
    at->i = (int)u, at->j = (int)v;
    const float a = at->a = u - (float)at->i, b = at->b = v - (float)at->j;
    const Texel *t = &F.t[at->j * F.gw + at->i];
    return (t[0].d * (1 - a) + t[1].d * a) * (1 - b) + (t[F.gw].d * (1 - a) + t[F.gw + 1].d * a) * b;
}

static inline void FieldRgb(const Field &F, const Spot &at, float rgb[3]) {
    const Texel *t = &F.t[at.j * F.gw + at.i], *u = t + F.gw;
    const float w00 = (1 - at.a) * (1 - at.b), w10 = at.a * (1 - at.b), w01 = (1 - at.a) * at.b, w11 = at.a * at.b;
    rgb[0] = t[0].r * w00 + t[1].r * w10 + u[0].r * w01 + u[1].r * w11;
    rgb[1] = t[0].g * w00 + t[1].g * w10 + u[0].g * w01 + u[1].g * w11;
    rgb[2] = t[0].b * w00 + t[1].b * w10 + u[0].b * w01 + u[1].b * w11;
}

// ───────────────────────────── A moment ─────────────────────────────

// What a moment of the build-in or a ripple needs, worked out once a frame.
struct Moment {
    float opacity, tint;
    bool wave[WAVES];
    float waveR[WAVES], waveAmp[WAVES], wavePhase[WAVES];
    bool ring;
    float ringGain;
    float twoAlpha, twoTwist, twoScale, twoThin, twoWide;
    float ccAlpha[2], ccScale[2];
    bool still; // nothing moves: the settled logo
};

static void WavesAt(Moment &m, float f, float gain) {
    for (int k = 0; k < WAVES; k++) {
        const Wave &w = kWave[k];
        m.wave[k] = f > w.from && f < w.to;
        m.waveR[k] = w.speed * (f - w.born);
        m.waveAmp[k] = gain * w.amp * Smooth((f - w.from) / WAVE_EDGE) * Smooth((w.to - f) / WAVE_EDGE);
        m.wavePhase[k] = w.phase + w.drift * (f - w.from);
    }
}

// The whole logo with the ripples of frame f over it, at `gain` of their height.
static Moment MomentWhole(float f, float gain) {
    Moment m;
    memset(&m, 0, sizeof m);
    m.opacity = m.tint = m.twoAlpha = m.twoScale = 1;
    m.ccAlpha[0] = m.ccAlpha[1] = m.ccScale[0] = m.ccScale[1] = 1;
    WavesAt(m, f, gain);
    m.still = !m.wave[0] && !m.wave[1];
    return m;
}

// The build-in at frame f.
static Moment MomentBuilding(float f) {
    Moment m;
    memset(&m, 0, sizeof m);
    m.opacity = Clamp01(f / FADE_FRAMES);
    m.tint = TINT_DARK + (1 - TINT_DARK) * Clamp01((f - TINT_FROM) / (TINT_TO - TINT_FROM));
    WavesAt(m, f, 1);
    m.ring = f > RING_FROM && f < RING_TO;
    m.ringGain = Smooth((f - RING_FROM) / 2) * Smooth((RING_TO - f) / 3);
    const float t = Clamp01((f - TWO_FROM) / (TWO_TO - TWO_FROM)), left = (1 - t) * (1 - t);
    m.twoAlpha = Clamp01((f - TWO_FROM) / TWO_FADE);
    m.twoTwist = TWO_TWIST * (1 - t) * sqrtf(1 - t) * cosf(t * 7.853982f);
    m.twoWide = TWO_SQUASH * (1 - t) * sinf(t * 12.566371f);
    m.twoScale = 1 + TWO_GROW * left;
    m.twoThin = TWO_THIN * left;
    for (int k = 0; k < 2; k++) {
        const float since = f - CC_FROM - (float)k * CC_GAP, toGo = 1 - Clamp01(since / CC_SETTLE);
        m.ccAlpha[k] = Clamp01(since / CC_FADE);
        m.ccScale[k] = 1 + CC_GROW * toGo * toGo;
    }
    return m;
}

// How far the ripples move the picture at (x, y) units: it is looked up at (x - ux, y - uy).
static inline void RippleAt(const Moment &m, float x, float y, float *ux, float *uy) {
    *ux = *uy = 0;
    for (int k = 0; k < WAVES; k++) {
        if (!m.wave[k])
            continue;
        const Wave &w = kWave[k];
        const float rx = x - w.cx, ry = y - w.cy, r = sqrtf(rx * rx + ry * ry) + 1e-3f;
        const float q = (r - m.waveR[k]) / w.width;
        if (q > 3.5f || q < -3.5f)
            continue;
        const float u = m.waveAmp[k] * expf(-0.5f * q * q) * sinf(6.2831853f * (r - m.waveR[k]) / w.length + m.wavePhase[k]);
        *ux += u * rx / r, *uy += u * ry / r;
    }
}

// The distance to c number k at (x, y) units, drawn as large as the moment has it.
static inline float CcD(const Moment &m, int k, float x, float y, Spot *at) {
    const Field &F = s_cc[k];
    return FieldD(F, F.cx + (x - F.cx) / m.ccScale[k], F.cy + (y - F.cy) / m.ccScale[k], at) * m.ccScale[k];
}

// The cc laid over what the logo gave at (x, y): rgb and coverage a in, both out.
static inline float CcOver(const Moment &m, float x, float y, float soft, float rgb[3], float a) {
    for (int k = 0; k < 2; k++) {
        const Field &F = s_cc[k];
        if (m.ccAlpha[k] <= 0 || x < F.ox || y < F.oy || x > F.ex || y > F.ey)
            continue;
        Spot at;
        const float c = Clamp01(CcD(m, k, x, y, &at) / soft + 0.5f) * m.ccAlpha[k];
        if (c <= 0)
            continue;
        float ink[3];
        FieldRgb(F, at, ink);
        const float under = a * (1 - c), out = c + under;
        for (int n = 0; n < 3; n++)
            rgb[n] = (ink[n] * c + rgb[n] * under) / out;
        a = out;
    }
    return a;
}

static inline bool Swirling(const Moment &m) { return m.twoTwist != 0 || m.twoScale != 1 || m.twoWide != 0; }

// The logo looked up at (lx, ly) units at a moment: colour and coverage, `soft` units of
// edge softness (half a screen pixel either side).
static inline float LogoAt(const Moment &m, float lx, float ly, float soft, float rgb[3]) {
    const float ccX = lx, ccY = ly; // the 2's swirl does not turn the cc
    float alpha = m.opacity, thin = 0, a = 0;
    rgb[0] = rgb[1] = rgb[2] = 0;
    // The 2 in its swirl: looked up turned and shrunk about its centre.
    const float tx = lx - TWO_X, ty = ly - TWO_Y, tr2 = tx * tx + ty * ty;
    if (tr2 < TWO_REACH * TWO_REACH) {
        alpha *= m.twoAlpha;
        if (alpha > 0 && Swirling(m)) {
            // All of it eases to nothing at the reach, so the swirl has no rim.
            const float fall = Smooth(1 - tr2 / (TWO_REACH * TWO_REACH));
            const float turn = m.twoTwist * fall, c = cosf(turn), s = sinf(turn);
            const float kx = 1 / (1 + (m.twoScale - 1 + m.twoWide) * fall), ky = 1 / (1 + (m.twoScale - 1 - m.twoWide) * fall);
            lx = TWO_X + (tx * c - ty * s) * kx, ly = TWO_Y + (tx * s + ty * c) * ky;
            thin = m.twoThin * fall;
        }
    }
    if (alpha > 0) {
        Spot at;
        const float cover = Clamp01((FieldD(s_logo, lx, ly, &at) - thin) / soft + 0.5f);
        if (cover > 0) {
            FieldRgb(s_logo, at, rgb);
            rgb[1] *= m.tint, rgb[2] *= m.tint;
            a = cover * alpha;
        }
    }
    return CcOver(m, ccX, ccY, soft, rgb, a);
}

// The blue rings' light at (x, y) units: 0 to 1, and how pale (0 blue, 1 pale).
static inline float RingAt(const Moment &m, float x, float y, float *pale) {
    const float rx = x - kWave[0].cx, ry = y - kWave[0].cy, r = sqrtf(rx * rx + ry * ry);
    float light = 0;
    *pale = 0;
    for (int k = 0; k < 2; k++) {
        const float q = (r - (m.waveR[0] + kRingOffset[k])) / kRingWidth[k];
        if (q > 3 || q < -3)
            continue;
        const float turn = atan2f(ry, -rx); // 0 straight left of the centre, growing downwards
        const float sector = Smooth((RING_SECTOR + RING_SECTOR_FADE - turn) / RING_SECTOR_FADE) * Smooth((turn + 0.5f) / 0.3f);
        if (sector <= 0)
            continue;
        // Beads along the ring: the arc length cut into unequal pieces, the same across the band.
        const float along = turn * (m.waveR[0] + kRingOffset[k]);
        const float bead = 0.5f + 0.5f * sinf(along * (k ? 0.19f : 0.23f) + (k ? 1.3f : 0.2f) + sinf(along * 0.067f) * 1.9f);
        const float band = Clamp01(1.5f * expf(-0.5f * q * q) * Smooth(bead * 2.4f - 0.2f) * sector);
        if (band > light) {
            light = band;
            *pale = Smooth(bead * 2.6f - 1.3f) * expf(-1.5f * q * q);
        }
    }
    return light * m.ringGain;
}

// ───────────────────────────── Painting ─────────────────────────────

struct Placed {
    float x0, y0, s; // the ink's top left on the frame, and frame pixels a unit
};
struct Rect {
    S32 x0, y0, x1, y1; // x1, y1 past the end
};

static inline U32 *RowOf(U32 *argb, U32 pitch, S32 y) { return (U32 *)((U8 *)argb + (size_t)y * pitch); }

// What moves, at one point of the lattice PaintMoving works the ripples and rings out on.
struct Moved {
    float lx, ly, d;   // where the logo is read for this point, and the distance there
    float light, pale; // the rings
};

static void MovedRow(const Moment &m, const Placed &at, const Rect &clip, int step, int cols, S32 py, Moved *row) {
    const float inv = 1 / at.s, y = ((float)py + 0.5f - at.y0) * inv;
    // Past this far from the ink the rings fade to nothing, so they never end at the clip.
    const float mx = INK_W * 0.5f, my = INK_H * 0.5f, reachX = mx + INK_W * RING_REACH, reachY = my + INK_H * RING_REACH;
    for (int c = 0; c < cols; c++) {
        const float x = ((float)(clip.x0 + c * step) + 0.5f - at.x0) * inv;
        Moved &v = row[c];
        float ux, uy;
        Spot spot;
        RippleAt(m, x, y, &ux, &uy);
        v.lx = x - ux, v.ly = y - uy;
        v.d = FieldD(s_logo, v.lx, v.ly, &spot);
        for (int k = 0; k < 2; k++)
            if (m.ccAlpha[k] > 0)
                v.d = MaxF(v.d, CcD(m, k, v.lx, v.ly, &spot));
        v.light = v.pale = 0;
        if (m.ring && (v.light = RingAt(m, x, y, &v.pale)) > 0)
            v.light *= Smooth((1 - MaxF(fabsf(x - mx) / reachX, fabsf(y - my) / reachY)) * 4);
    }
}

// No ink inside a lattice cell: every place read in it lies between the four corners' places, no
// further from one of them than they spread, and a distance cannot change faster than the place it
// is read at. Not where the 2's swirl turns the places.
static bool CellEmpty(const Moment &m, const Moved &a, const Moved &b, const Moved &c, const Moved &d, float soft) {
    const float spread = MaxF(MaxF(a.lx, b.lx), MaxF(c.lx, d.lx)) - MinF(MinF(a.lx, b.lx), MinF(c.lx, d.lx)) +
                         MaxF(MaxF(a.ly, b.ly), MaxF(c.ly, d.ly)) - MinF(MinF(a.ly, b.ly), MinF(c.ly, d.ly)) + soft + 0.5f;
    if (MaxF(MaxF(a.d, b.d), MaxF(c.d, d.d)) >= -spread)
        return false;
    if (!Swirling(m))
        return true;
    const float tx = a.lx - TWO_X, ty = a.ly - TWO_Y, reach = TWO_REACH + spread;
    return tx * tx + ty * ty >= reach * reach;
}

// A moment over `argb`. The ripples' push and the rings' light change slowly across the screen, so
// they are worked out on a lattice `step` pixels apart and blended between; the logo is read at
// every pixel.
static void PaintMoving(U32 *argb, U32 pitch, const Rect &clip, const Placed &at, const Moment &m, float dim) {
    if (clip.x1 <= clip.x0 || clip.y1 <= clip.y0)
        return;
    const float soft = 1 / at.s;
    const int step = at.s >= 3.1f ? 4 : at.s >= 2.3f ? 3
                                                     : 2;
    const int cols = (clip.x1 - clip.x0 + step - 1) / step + 1;
    Moved *rows = (Moved *)malloc((size_t)cols * 2 * sizeof(Moved));
    if (!rows)
        return;
    Moved *above = rows, *below = rows + cols;
    MovedRow(m, at, clip, step, cols, clip.y0, above);
    for (S32 top = clip.y0; top < clip.y1; top += step) {
        MovedRow(m, at, clip, step, cols, top + step, below);
        const S32 bottom = MinS(top + step, clip.y1);
        for (int c = 0; c + 1 < cols; c++) {
            const Moved &a0 = above[c], &a1 = above[c + 1], &b0 = below[c], &b1 = below[c + 1];
            const bool lit = a0.light > 0 || a1.light > 0 || b0.light > 0 || b1.light > 0;
            if (!lit && CellEmpty(m, a0, a1, b0, b1, soft))
                continue;
            const S32 left = clip.x0 + c * step, right = MinS(left + step, clip.x1);
            for (S32 py = top; py < bottom; py++) {
                const float fy = (float)(py - top) / (float)step;
                U32 *row = RowOf(argb, pitch, py);
                for (S32 px = left; px < right; px++) {
                    const float fx = (float)(px - left) / (float)step;
                    const float w00 = (1 - fx) * (1 - fy), w10 = fx * (1 - fy), w01 = (1 - fx) * fy, w11 = fx * fy;
                    float ink[3];
                    const float a = LogoAt(m, a0.lx * w00 + a1.lx * w10 + b0.lx * w01 + b1.lx * w11,
                                           a0.ly * w00 + a1.ly * w10 + b0.ly * w01 + b1.ly * w11, soft, ink);
                    const float light = lit ? a0.light * w00 + a1.light * w10 + b0.light * w01 + b1.light * w11 : 0;
                    if (a <= 0 && light <= 0)
                        continue;
                    const float pale = a0.pale * w00 + a1.pale * w10 + b0.pale * w01 + b1.pale * w11;
                    U32 out = 0xff000000u;
                    for (int n = 0; n < 3; n++) {
                        const int shift = 16 - 8 * n;
                        float v = (float)((row[px] >> shift) & 0xff);
                        v += (ink[n] * dim - v) * a;
                        // Light added as a screen: over the fill it goes to white, as the video has it.
                        v += (255 - v) * (kRingBlue[n] + (kRingPale[n] - kRingBlue[n]) * pale) * light * dim / 255;
                        out |= (U32)Byte(v) << shift;
                    }
                    row[px] = out;
                }
            }
        }
        Moved *const swap = above;
        above = below, below = swap;
    }
    free(rows);
}

// The settled logo, kept at the size last painted: coverage in the top byte, colour not multiplied.
static U32 *s_still;
static S32 s_stillW, s_stillH;
static Placed s_stillAt; // s, and where in its first pixel the ink begins

static bool KeepStill(S32 w, S32 h, const Placed &in) {
    if (s_still && w == s_stillW && h == s_stillH && in.s == s_stillAt.s && in.x0 == s_stillAt.x0 && in.y0 == s_stillAt.y0)
        return true;
    free(s_still);
    s_still = (U32 *)malloc((size_t)w * (size_t)h * sizeof(U32));
    if (!s_still)
        return false;
    s_stillW = w, s_stillH = h;
    s_stillAt = in;
    const Moment m = MomentWhole(RIPPLE_END, 1);
    const float inv = 1 / in.s;
    for (S32 j = 0; j < h; j++) {
        for (S32 i = 0; i < w; i++) {
            float rgb[3];
            const float a = LogoAt(m, ((float)i + 0.5f - in.x0) * inv, ((float)j + 0.5f - in.y0) * inv, inv, rgb);
            s_still[j * w + i] = (U32)Byte(a * 255) << 24 | (U32)Byte(rgb[0]) << 16 | (U32)Byte(rgb[1]) << 8 | Byte(rgb[2]);
        }
    }
    return true;
}

// `argb` holds the frame's `clip`, its first pixel the clip's top left.
static void PaintStill(U32 *argb, U32 pitch, const Rect &clip, const Placed &at, S32 light) {
    // Kept from the whole pixel left of the ink, one pixel of margin round it.
    const S32 ox = (S32)floorf(at.x0) - 1, oy = (S32)floorf(at.y0) - 1;
    const S32 w = (S32)ceilf(INK_W * at.s) + 3, h = (S32)ceilf(INK_H * at.s) + 3;
    const Placed in = {at.x0 - (float)ox, at.y0 - (float)oy, at.s};
    if (!KeepStill(w, h, in))
        return;
    for (S32 y = MaxS(clip.y0, oy); y < MinS(clip.y1, oy + h); y++) {
        U32 *row = RowOf(argb, pitch, y - clip.y0);
        const U32 *src = s_still + (y - oy) * w;
        for (S32 x = MaxS(clip.x0, ox); x < MinS(clip.x1, ox + w); x++) {
            const U32 c = src[x - ox], a = c >> 24;
            if (!a)
                continue;
            const U32 under = row[x - clip.x0];
            U32 out = 0xff000000u;
            for (int shift = 0; shift <= 16; shift += 8) {
                const U32 ink = ((c >> shift) & 0xff) * (U32)light >> 8;
                out |= ((ink * a + ((under >> shift) & 0xff) * (255 - a) + 127) / 255) << shift;
            }
            row[x - clip.x0] = out;
        }
    }
}

// ───────────────────────────── Where it is, and the clock ─────────────────────────────

struct Box {
    S32 x0, y0, x1, y1; // both ends included
};

static bool s_placed;
static Box s_box;
static Moment s_moment;
static U32 s_sum; // the canvas under the logo when it was first painted
static bool s_sumTaken;
static bool s_closed; // the menu is closed, and its last frame fades
static S32 s_closedLight;

static bool s_started; // the build-in began, at s_startMs
static U32 s_startMs;

enum IntoPicture { INTO_NONE,
                   INTO_KEEP,
                   INTO_FADE };
static IntoPicture s_into;
static Box s_picture;
static float s_fadeT;
// The frame under the logo and the picture, as the last one before the fade had it.
static U32 *s_under;
static Rect s_underAt;

} // namespace

void Logo_BeginFrame(void) {
    s_placed = s_closed = false;
    s_into = INTO_NONE;
}

void Logo_Restart(void) { s_started = false; }

static const float MS_PER_FRAME = 1000.0f / FPS;

void Logo_Place(S32 x0, S32 y0, S32 x1, S32 y1, U32 nowMs, bool still) {
    if (!Logo_Ready())
        return;
    s_placed = true;
    s_sumTaken = false;
    s_box.x0 = x0, s_box.y0 = y0;
    s_box.x1 = x1, s_box.y1 = y1;
    if (still) {
        s_moment = MomentWhole(RIPPLE_END, 1);
        return;
    }
    if (!s_started) {
        s_started = true;
        s_startMs = nowMs;
    }
    const S32 since = Logo_SinceBuiltMs(nowMs);
    if (since < 0) {
        s_moment = MomentBuilding(BUILD_END + (float)since / MS_PER_FRAME);
        return;
    }
    const float f = RIPPLE_FROM + (float)((U32)since % RIPPLE_EVERY_MS) / MS_PER_FRAME;
    s_moment = MomentWhole((U32)since >= RIPPLE_EVERY_MS && f < RIPPLE_END ? f : RIPPLE_END, RIPPLE_GENTLE);
}

S32 Logo_SinceBuiltMs(U32 nowMs) {
    const S32 build = (S32)(BUILD_END * MS_PER_FRAME);
    return s_started ? (S32)(nowMs - s_startMs) - build : -build;
}

void Logo_IntoPicture(S32 x0, S32 y0, S32 x1, S32 y1, float t) {
    if (!s_placed)
        return;
    s_into = t < 0 ? INTO_KEEP : INTO_FADE;
    s_picture.x0 = x0, s_picture.y0 = y0;
    s_picture.x1 = x1, s_picture.y1 = y1;
    s_fadeT = Smooth(t);
}

void Logo_MenuClosed(bool fading) {
    if (!fading)
        s_placed = false;
    s_closed = true;
    s_closedLight = 256;
}

bool Logo_Shown(void) { return s_placed; }

static U32 CanvasSum(const U8 *canvas, U32 w, U32 h) {
    U32 sum = 2166136261u;
    const S32 x1 = MinS(s_box.x1, (S32)w - 1), y1 = MinS(s_box.y1, (S32)h - 1);
    for (S32 y = MaxS(s_box.y0, 0); y <= y1; y++) {
        const U8 *row = canvas + (size_t)y * w;
        for (S32 x = MaxS(s_box.x0, 0); x <= x1; x++)
            sum = (sum ^ row[x]) * 16777619u;
    }
    return sum;
}

// The last frame before the fade: what is under the logo and the picture is kept.
static void KeepUnder(const U32 *argb, U32 pitch, const Rect &at) {
    const size_t w = (size_t)(at.x1 - at.x0), h = (size_t)(at.y1 - at.y0);
    if (!s_under || s_underAt.x1 - s_underAt.x0 != at.x1 - at.x0 || s_underAt.y1 - s_underAt.y0 != at.y1 - at.y0) {
        free(s_under);
        s_under = (U32 *)malloc(w * h * sizeof(U32));
        if (!s_under)
            return;
    }
    s_underAt = at;
    for (size_t y = 0; y < h; y++)
        memcpy(s_under + y * w, (const U8 *)argb + ((size_t)at.y0 + y) * pitch + (size_t)at.x0 * sizeof(U32), w * sizeof(U32));
}

// The settled logo over what was kept, giving way to the frame, which has the picture. With nothing
// kept for this place (no memory, or the screen was resized) the picture is there already.
static void FadeIntoPicture(U32 *argb, U32 pitch, const Rect &at, const Placed &logo, S32 light) {
    if (!s_under || memcmp(&at, &s_underAt, sizeof at) != 0)
        return;
    const size_t w = (size_t)(at.x1 - at.x0), h = (size_t)(at.y1 - at.y0);
    U32 *before = (U32 *)malloc(w * h * sizeof(U32));
    if (!before)
        return;
    memcpy(before, s_under, w * h * sizeof(U32));
    PaintStill(before, (U32)(w * sizeof(U32)), at, logo, 256);
    const U32 to = (U32)(s_fadeT * 256 + 0.5f), from = (256 - to) * (U32)light >> 8;
    for (size_t y = 0; y < h; y++) {
        U32 *row = RowOf(argb, pitch, at.y0 + (S32)y) + at.x0;
        const U32 *src = before + y * w;
        for (size_t x = 0; x < w; x++) {
            const U32 rb = ((src[x] & 0xff00ffu) * from + (row[x] & 0xff00ffu) * to) >> 8 & 0xff00ffu;
            const U32 g = ((src[x] & 0xff00u) * from + (row[x] & 0xff00u) * to) >> 8 & 0xff00u;
            row[x] = 0xff000000u | rb | g;
        }
    }
    free(before);
}

void Logo_Paint(U32 *argb, U32 pitch, U32 w, U32 h, const U8 *canvas, S32 light) {
    if (!s_placed)
        return;
    const U32 sum = CanvasSum(canvas, w, h);
    if (!s_sumTaken) {
        s_sumTaken = true;
        s_sum = sum;
    }
    light = light < 0 ? 0 : light > 256 ? 256
                                        : light;
    // Drawn over; or, once the menu is closed, the fade is done and what comes next begins.
    if (sum != s_sum || (s_closed && (light == 0 || light > s_closedLight))) {
        s_placed = false;
        return;
    }
    s_closedLight = light;

    const float boxW = (float)(s_box.x1 - s_box.x0 + 1), boxH = (float)(s_box.y1 - s_box.y0 + 1);
    Placed at;
    at.s = MinF(boxW / INK_W, boxH / INK_H);
    at.x0 = (float)s_box.x0 + (boxW - INK_W * at.s) * 0.5f;
    at.y0 = (float)s_box.y0 + (boxH - INK_H * at.s) * 0.5f;

    if (s_into != INTO_NONE) {
        const Rect both = {MaxS(0, MinS(s_box.x0, s_picture.x0)), MaxS(0, MinS(s_box.y0, s_picture.y0)),
                           MinS((S32)w, MaxS(s_box.x1, s_picture.x1) + 1), MinS((S32)h, MaxS(s_box.y1, s_picture.y1) + 1)};
        if (both.x1 <= both.x0 || both.y1 <= both.y0)
            return;
        if (s_into == INTO_FADE) {
            FadeIntoPicture(argb, pitch, both, at, light);
            return;
        }
        if (light == 256)
            KeepUnder(argb, pitch, both);
    }
    if (s_moment.still) {
        const Rect all = {0, 0, (S32)w, (S32)h};
        PaintStill(argb, pitch, all, at, light);
        return;
    }
    const float rx = INK_W * RING_REACH * at.s, ry = INK_H * RING_REACH * at.s;
    const Rect clip = {MaxS(0, (S32)floorf(at.x0 - rx)), MaxS(0, (S32)floorf(at.y0 - ry)),
                       MinS((S32)w, (S32)ceilf(at.x0 + INK_W * at.s + rx)), MinS((S32)h, (S32)ceilf(at.y0 + INK_H * at.s + ry))};
    PaintMoving(argb, pitch, clip, at, s_moment, (float)light / 256);
}
