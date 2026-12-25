// The planet is the holomap's globe (../HOLOGLOB.CPP: ComputeCoorGlobe, ComputeGlobeProj,
// DrawHolomap) without the arrows, Twinsen or the dialogue, in the menu's palette. Its quads are
// sorted far first, where the holomap has a z-buffer. HOLOMAP.HQR's entries 0 to 2 are the same in
// the demo, the US CD, GOG's and Steam's.
#include "OPTIONS_TWINSUN.H"

#include <3D.H>
#include <GPU/GPURENDERER.H>
#include <POLYGON/POLY.H>
#include <POLYGON/TESTVUE.H>
#include <SVGA/CLIP.H>
#include <SVGA/SCREEN.H>
#include <SYSTEM/HQRLOAD.H>
#include <SYSTEM/LE.H>

#include <stdlib.h>
#include <string.h>

namespace {

// As HOLO.H has them.
enum {
    RADIUS = 1000,
    DISTANCE = 8000,
    STEP = 32 * 4,
    COLS = 4096 / STEP + 1, // 33 longitudes, the last closing the seam
    ROWS = 2048 / STEP + 1, // 17 latitudes, pole to pole
    QUADS = (COLS - 1) * (ROWS - 1),
    HQR_MAPPING = 0,
    HQR_HEIGHTS = 1,
    HQR_TEXTURE = 2
};
// Settled in play on the menu prototype (the maintainer, 2026-11-11).
enum {
    TURN_MS = 180000,   // one turn
    VIEW_ALPHA = 3328,  // up at the south pole, the cloud belt a halo above it
    SIZE_PERCENT = 140, // of the holomap's
    PROJ_FACTOR = 1024  // the holomap's, at 480 lines
};

U16 *s_mapping; // u, v per grid point
U8 *s_heights;  // a height per grid point (255: the cloud belt)
U8 *s_texture;  // 256 x 256
S16 s_points[COLS * ROWS * 3];
U16 s_screen[COLS * ROWS * 2];
U32 s_order[QUADS]; // depth << 16 | offset into s_screen

struct Star {
    U16 x, y; // in 1/65536 of the screen
    U8 colour;
    U32 period, phase; // its twinkle, ms
};
enum { STARS = 220,
       GREY_DIM = 52, // the menu palette's greys, dim to white
       GREY_WHITE = 63,
       TWINKLE_MS = 1600 }; // there and back, once every 20 to 50 seconds
Star s_stars[STARS];

void AddPoint(S16 *&p, S32 radius, S32 alpha, S32 beta) {
    Rotate(radius, 0, alpha);
    const S32 x = X0, y = Z0;
    Rotate(x, 0, beta);
    WorldRotatePoint(X0, y, Z0);
    *p++ = (S16)X0;
    *p++ = (S16)Y0;
    *p++ = (S16)Z0;
}

void MakePoints() {
    S16 *p = s_points;
    const U8 *h = s_heights;
    SetAngleCamera(0, 0, 0);
    for (S32 alpha = -1024; alpha <= 1024; alpha += STEP) {
        const U8 first = *h;
        for (S32 beta = 0; beta < 4096; beta += STEP, h++)
            AddPoint(p, *h < 255 ? RADIUS + *h * 2 : RADIUS + 500, alpha, beta);
        AddPoint(p, RADIUS + first * 2, alpha, 0);
    }
}

U32 Next(U32 &seed) {
    seed = seed * 1103515245u + 12345u;
    return seed >> 16;
}

// The same sky every time, mostly dim.
void MakeStars() {
    U32 seed = 0x7457u;
    for (int i = 0; i < STARS; i++) {
        Star &s = s_stars[i];
        s.x = (U16)Next(seed);
        s.y = (U16)Next(seed);
        const U32 r = Next(seed) % 100;
        s.colour = (U8)(r < 60 ? 52 + r % 4 : r < 92 ? 57 + r % 4
                                                     : 63);
    }
    for (int i = 0; i < STARS; i++) {
        s_stars[i].period = 20000 + Next(seed) % 30000;
        s_stars[i].phase = Next(seed);
    }
}

bool Load(const char *hqr) {
    static bool tried;
    if (!tried) {
        tried = true;
        MakeStars();
        s_mapping = (U16 *)LoadMalloc_HQR(hqr, HQR_MAPPING);
        s_heights = (U8 *)LoadMalloc_HQR(hqr, HQR_HEIGHTS);
        s_texture = (U8 *)LoadMalloc_HQR(hqr, HQR_TEXTURE);
        if (s_mapping && s_heights && s_texture) {
            FromLE16InPlace(s_mapping, COLS * ROWS * 2);
            MakePoints();
        }
    }
    return s_mapping && s_heights && s_texture;
}

void DrawStars(U32 w, U32 h, U32 timeMs) {
    const U32 dot = h / 480 > 0 ? h / 480 : 1; // as large on every screen
    for (int i = 0; i < STARS; i++) {
        const Star &s = s_stars[i];
        S32 colour = s.colour;
        const S32 at = (S32)((timeMs + s.phase) % s.period);
        if (at < TWINKLE_MS) { // to white and back; a white one dips
            const S32 half = TWINKLE_MS / 2, up = at < half ? at : TWINKLE_MS - at;
            const S32 to = colour > 60 ? (S32)GREY_DIM + 3 : (S32)GREY_WHITE;
            colour += (to - colour) * up / half;
        }
        const U32 left = (U32)s.x * w >> 16, top = (U32)s.y * h >> 16;
        for (U32 y = top; y < top + dot && y < h; y++)
            for (U32 c = left; c < left + dot && c < w; c++)
                ((U8 *)Log)[TabOffLine[y] + c] = (U8)colour;
    }
}

// The offset settles a tie, so the order is the same on every platform.
int FarFirst(const void *a, const void *b) {
    const U32 qa = *(const U32 *)a, qb = *(const U32 *)b;
    return (qa < qb) - (qa > qb);
}

// Three of a quad's corners, each an offset into s_screen and s_mapping.
void DrawTriangle(U32 a, U32 b, U32 c) {
    const U32 at[3] = {a, b, c};
    Struc_Point p[3];
    memset(p, 0, sizeof p);
    for (int i = 0; i < 3; i++) {
        p[i].Pt_XE = (S16)s_screen[at[i]];
        p[i].Pt_YE = (S16)s_screen[at[i] + 1];
        p[i].Pt_MapU = s_mapping[at[i]];
        p[i].Pt_MapV = s_mapping[at[i] + 1];
    }
    if (TestVuePoly(p))
        Fill_Poly(POLY_TEXTURE, 0, 3, p);
}

void DrawPlanet(S32 w, S32 h, U32 timeMs) {
    const S32 factor = PROJ_FACTOR * h * SIZE_PERCENT / (480 * 100);
    SetProjection(w / 2, h / 2, 128, factor, factor);
    const S32 beta = (S32)((U64)(timeMs % TURN_MS) * 4096 / TURN_MS);
    SetFollowCamera(0, 0, 0, VIEW_ALPHA, beta, 0, DISTANCE);

    const S16 *p = s_points;
    U32 n = 0, off = 0;
    for (int row = 0; row < ROWS; row++)
        for (int col = 0; col < COLS; col++, p += 3, off += 2) {
            WorldRotatePoint(p[0], p[1], p[2]);
            if (row < ROWS - 1 && col < COLS - 1)
                s_order[n++] = (U32)(U16)(CameraZr - Z0) << 16 | off;
            LongProjectPoint(X0, Y0, Z0);
            s_screen[off] = (U16)Xp;
            s_screen[off + 1] = (U16)Yp;
        }
    qsort(s_order, QUADS, sizeof s_order[0], FarFirst);

    U8 *const map = PtrMap;
    const S32 mask = (S32)RepMask;
    PtrMap = s_texture;
    RepMask = 0xFFFF;
    Switch_Fillers(FILL_POLY_TEXTURES);
    GpuRenderer_SetSoftwarePolys(1); // into Log, with the rest of the menu
    SetClip(0, 0, w - 1, h - 1);
    enum { DOWN = COLS * 2 };
    for (int i = 0; i < QUADS; i++) {
        const U32 q = s_order[i] & 0xFFFF;
        DrawTriangle(q, q + DOWN, q + 2);
        DrawTriangle(q + DOWN, q + DOWN + 2, q + 2);
    }
    UnsetClip();
    GpuRenderer_SetSoftwarePolys(0);
    PtrMap = map;
    RepMask = mask;
}

} // namespace

void Twinsun_Draw(const char *holomapHqr, U32 timeMs) {
    const bool planet = Load(holomapHqr);
    for (U32 y = 0; y < ModeDesiredY; y++)
        memset((U8 *)Log + TabOffLine[y], 0, ModeDesiredX);
    DrawStars(ModeDesiredX, ModeDesiredY, timeMs);
    if (planet)
        DrawPlanet((S32)ModeDesiredX, (S32)ModeDesiredY, timeMs);
}
