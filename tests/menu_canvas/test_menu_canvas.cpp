/* The new menu's canvas: its size on every screen, where its pixels fall, and what is captured at 1x
 * and enlarged.
 *
 *   - 960x540 on a screen 3:2 or wider that holds it, 640x480 on any other, as large as it fits;
 *   - a canvas's pixels tile the screen: no gap, no overlap, and the pointer finds its own;
 *   - at a whole scale each captured pixel is a square of Log, and nothing is painted over;
 *   - between, Log is left alone, the ink painted over covers scale x scale screen pixels for each
 *     of its own, and stays inside the clip;
 *   - drawn again, an item is in the place of the first, and a page goes without what was before it;
 *   - sunk, what is under a box is in Log as squares and the rest is painted over as it was;
 *   - play's is painted over at every scale, and goes when the scene is drawn again;
 *   - drawn over, an item is gone; the menu closed, all go with the palette's return or at once. */
#include "UI_CANVAS.H"

#include <SVGA/CLIP.H>
#include <SVGA/SCREEN.H>

#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

/* What the canvas takes of LIB386. */
extern "C" {
void *Log;
U32 TabOffLine[ADELINE_MAX_Y_RES];
U32 ModeDesiredX, ModeDesiredY;
S32 ClipXMin, ClipYMin, ClipXMax, ClipYMax;
void Box(S32 x0, S32 y0, S32 x1, S32 y1, S32 col) {
    for (S32 y = y0 < ClipYMin ? ClipYMin : y0; y <= y1 && y <= ClipYMax; y++)
        for (S32 x = x0 < ClipXMin ? ClipXMin : x0; x <= x1 && x <= ClipXMax; x++)
            ((U8 *)Log)[TabOffLine[y] + x] = (U8)col;
}
void Line(S32 x0, S32 y0, S32 x1, S32 y1, S32 col) { Box(x0, y0, x1, y1, col); }
}

static int failures;
#define CHECK(ok)                                                                               \
    do {                                                                                        \
        if (!(ok)) {                                                                            \
            printf("%s:%d: %s (%ux%u)\n", __FILE__, __LINE__, #ok, ModeDesiredX, ModeDesiredY); \
            failures++;                                                                         \
        }                                                                                       \
    } while (0)

static std::vector<U8> frame;
static void Screen_(U32 w, U32 h) {
    ModeDesiredX = w, ModeDesiredY = h;
    for (U32 y = 0; y < h; y++)
        TabOffLine[y] = y * w;
    frame.assign((size_t)w * h, 0);
    Log = &frame[0];
    ClipXMin = ClipYMin = 0, ClipXMax = (S32)w - 1, ClipYMax = (S32)h - 1;
    Canvas_BeginFrame();
}

enum { INK = 200 };
static U8 palette[768];
typedef std::vector<U32> Frame;
static Frame Present(S32 light = 256) {
    Frame f(frame.size(), 0xff000000u);
    Canvas_Paint(&f[0], ModeDesiredX * 4, ModeDesiredX, ModeDesiredY, &frame[0], palette, light);
    return f;
}
/* How many whole pixels' worth of ink a frame holds. */
static double Weight(const Frame &f) {
    double sum = 0;
    for (size_t i = 0; i < f.size(); i++)
        sum += (f[i] & 0xff) / 255.0;
    return sum;
}

static void Sizes() {
    static const struct {
        U32 w, h, cw, ch;
        bool wide, plain;
    } kSizes[] = {
        {640, 480, 640, 480, false, true},
        {768, 480, 768, 480, false, true}, /* wide, but too short for the wide composition */
        {960, 540, 960, 540, true, true},
        {1280, 720, 960, 540, true, false},
        {1920, 1080, 960, 540, true, false},
        {1024, 768, 640, 480, false, false},
        {1440, 900, 960, 600, true, false},
        {1920, 800, 1296, 540, true, false}, /* 21:9: the width it has */
    };
    for (const auto &k : kSizes) {
        Screen_(k.w, k.h);
        CHECK(Canvas_W() == k.cw && Canvas_H() == k.ch);
        CHECK(Canvas_Wide() == k.wide);
        CHECK(Canvas_Plain() == k.plain);
    }
}

static void Tiles() {
    static const U32 kScreens[][2] = {{640, 480}, {800, 600}, {1024, 768}, {1280, 720}, {1280, 800}, {1366 / 8 * 8, 768}, {1440, 900}, {1600, 900}, {1664, 1080}, {1680, 1050}, {1920, 800}, {1920, 1080}};
    for (const auto &k : kScreens) {
        Screen_(k[0], k[1]);
        CHECK(Canvas_X(0) == 0 && Canvas_X((S32)Canvas_W()) == (S32)k[0]);
        CHECK(Canvas_Y(0) == 0 && Canvas_Y((S32)Canvas_H()) == (S32)k[1]);
        bool rising = true, found = true;
        for (S32 x = 0; x < (S32)Canvas_W(); x++) {
            rising = rising && Canvas_X(x + 1) > Canvas_X(x);
            S32 px = (Canvas_X(x) + Canvas_X(x + 1)) / 2, py = 0;
            Canvas_FromScreen(&px, &py);
            found = found && px == x;
        }
        for (S32 y = 0; y < (S32)Canvas_H(); y++) {
            rising = rising && Canvas_Y(y + 1) > Canvas_Y(y);
            S32 px = 0, py = (Canvas_Y(y) + Canvas_Y(y + 1)) / 2;
            Canvas_FromScreen(&px, &py);
            found = found && py == y;
        }
        CHECK(rising);
        CHECK(found);
    }
}

/* Three pixels in an L. */
static void Draw(S32 x, S32 y) {
    for (Ink ink(x - 2, y - 2, x + 4, y + 4); ink.Pass();) {
        Box(x, y, x, y + 1, INK);
        Box(x + 1, y + 1, x + 1, y + 1, INK);
    }
}

static void Whole() {
    Screen_(1920, 1080);
    Draw(100, 50);
    int n = 0;
    for (size_t i = 0; i < frame.size(); i++)
        n += frame[i] == INK;
    CHECK(n == 3 * 4);
    CHECK(frame[100 * 1920 + 200] == INK && frame[103 * 1920 + 203] == INK && frame[100 * 1920 + 202] == 0);
    CHECK(!Canvas_PaintsOver());
}

static void Between() {
    static const U32 kScreens[][2] = {{1280, 720}, {1024, 768}, {1440, 900}, {1664, 1080}};
    for (const auto &k : kScreens) {
        Screen_(k[0], k[1]);
        const std::vector<U8> before = frame;
        Draw(101, 53);
        CHECK(frame == before);
        CHECK(Canvas_PaintsOver());
        const double s = (double)k[0] / Canvas_W() < (double)k[1] / Canvas_H() ? (double)k[0] / Canvas_W() : (double)k[1] / Canvas_H();
        CHECK(std::fabs(Weight(Present()) - 3 * s * s) < 0.15);

        /* Ink up to the edges of its box keeps their soft pixels. */
        Canvas_BeginFrame();
        for (Ink ink(101, 53, 103, 54); ink.Pass();)
            Box(101, 53, 103, 54, INK);
        CHECK(std::fabs(Weight(Present()) - 6 * s * s) < 0.15);

        Canvas_BeginFrame();
        /* The clip cuts it on the screen: its left column is two of the three. */
        ClipXMax = 101;
        Draw(101, 53);
        const Frame cut = Present();
        CHECK(Weight(cut) > 0 && Weight(cut) < 2 * s * s + 0.15);
        ClipXMax = (S32)k[0] - 1;
    }
}

/* A picture whose frame puts back what lay outside its curve keeps its smooth form. */
static void Framed() {
    static const S32 kCut[3][2] = {{0, 0}, {1, 0}, {0, 1}};
    static const U32 kScreens[][2] = {{1280, 720}, {1024, 768}, {1664, 1080}};
    const std::vector<U8> pic(20 * 10, INK);
    for (const auto &k : kScreens) {
        Screen_(k[0], k[1]);
        Canvas_Picture(100, 50, 20, 10, &pic[0]);
        for (const auto &c : kCut)
            for (int side = 0; side < 4; side++) {
                const S32 x = side & 1 ? 119 - c[0] : 100 + c[0], y = side & 2 ? 59 - c[1] : 50 + c[1];
                bool bare = true;
                for (S32 py = Canvas_Y(y); py < Canvas_Y(y + 1); py++)
                    for (S32 px = Canvas_X(x); px < Canvas_X(x + 1); px++) {
                        bare = bare && frame[(size_t)(py * (S32)k[0] + px)] == 0;
                        frame[(size_t)(py * (S32)k[0] + px)] = 0;
                    }
                CHECK(bare);
            }
        const double s = (double)Canvas_X(100) / 100;
        CHECK(Canvas_PaintsOver());
        const double got = Weight(Present());
        CHECK(Canvas_PaintsOver()); /* not dropped as drawn over */
        CHECK(std::fabs(got - 188 * s * s) < 188 * s * s * 0.03);
    }
}

/* A letter drawn again as it changes shade: once on the screen, whatever its turns. */
static void Again() {
    enum { DIM = 100 };
    Screen_(1280, 720);
    for (Ink ink(10, 10, 20, 20); ink.Pass();) /* the frame, before the page */
        Box(12, 12, 13, 13, INK);
    const double kept = Weight(Present());
    Canvas_Mark();
    Draw(100, 50);
    const double one = Weight(Present()) - kept;
    Canvas_ForgetSinceMark();
    CHECK(std::fabs(Weight(Present()) - kept) < 0.01);

    for (int turn = 0; turn < 5000; turn++) /* more than there is room for, were each kept */
        for (int letter = 0; letter < 2; letter++)
            for (Ink ink(98 + letter * 40, 48, 104 + letter * 40, 54, true); ink.Pass();) {
                const S32 x = 100 + letter * 40, colour = turn == 4999 ? INK : DIM;
                Box(x, 50, x, 51, colour);
                Box(x + 1, 51, x + 1, 51, colour);
            }
    CHECK(std::fabs(Weight(Present()) - kept - 2 * one) < 0.1);
    Canvas_ForgetSinceMark();
    CHECK(std::fabs(Weight(Present()) - kept) < 0.01);

    /* The frame gone, what is after it is still the page's. */
    Draw(100, 50);
    frame[(size_t)Canvas_Y(12) * 1280 + Canvas_X(12)] = 9;
    CHECK(std::fabs(Weight(Present()) - one) < 0.1);
    Canvas_ForgetSinceMark();
    CHECK(!Canvas_PaintsOver());

    /* What is undrawn is not captured, and the rest is. */
    Screen_(1280, 720);
    Draw(100, 50);
    for (Ink ink(98, 48, 104, 54); ink.Pass();) {
        Box(98, 48, 104, 54, INK);
        for (S32 y = 40; y < 60; y++)
            ink.Undraw(0, 959, y);
    }
    CHECK(std::fabs(Weight(Present()) - one) < 0.1);

    /* A screen in another palette than the game's goes with it, however light it starts. */
    Screen_(1280, 720);
    Draw(100, 50);
    Canvas_LeaveToFade();
    CHECK(Weight(Present(400)) > 0);
    CHECK(Weight(Present(90)) > 0);
    CHECK(Weight(Present(120)) == 0);
}

/* A box is to be filled over the middle of a frame's lines: they are in Log there, painted round it. */
static void Sinks() {
    Screen_(1280, 720);
    Draw(300, 50); /* clear of the box */
    const double other = Weight(Present());
    for (Ink ink(90, 90, 210, 210); ink.Pass();)
        Box(100, 100, 199, 199, INK);
    const double before = Weight(Present()) - other;
    Canvas_Mark();
    const S32 X0 = Canvas_X(130), Y0 = Canvas_Y(140), X1 = Canvas_X(150), Y1 = Canvas_Y(160);
    Canvas_Sink(130, 140, 149, 159);
    bool in = true, out = true;
    for (S32 y = 0; y < 720; y++)
        for (S32 x = 0; x < 1280; x++) {
            const bool inside = x >= X0 && x < X1 && y >= Y0 && y < Y1;
            const U8 is = frame[(size_t)y * 1280 + x];
            in = in && (!inside || is == INK);
            out = out && (inside || is == 0);
        }
    CHECK(in);
    CHECK(out);
    const double hole = (double)(X1 - X0) * (Y1 - Y0);
    CHECK(std::fabs(Weight(Present()) - other - (before - hole)) < 1);
    /* filled over, the rest stays; and it is before the mark, as it was */
    for (S32 y = Y0; y < Y1; y++)
        memset(&frame[(size_t)y * 1280 + X0], 9, (size_t)(X1 - X0));
    CHECK(std::fabs(Weight(Present()) - other - (before - hole)) < 1);
    Canvas_ForgetSinceMark();
    CHECK(std::fabs(Weight(Present()) - other - (before - hole)) < 1);
    /* what was drawn over is not put in */
    Screen_(1280, 720);
    Draw(100, 50);
    frame[(size_t)Canvas_Y(50) * 1280 + Canvas_X(100)] = 9;
    Canvas_Sink(90, 40, 110, 60);
    CHECK(!Canvas_PaintsOver());
    CHECK(frame[(size_t)Canvas_Y(51) * 1280 + Canvas_X(101)] == 0);
}

/* What play shows: over the frame at any scale, under the UI's, until the scene is drawn again. */
static void Play() {
    static const U32 kScreens[][2] = {{1280, 720}, {1920, 1080}};
    for (const auto &k : kScreens) {
        const double s = k[0] / 960.0;
        Screen_(k[0], k[1]);
        const size_t corner = (size_t)Canvas_Y(50) * k[0] + Canvas_X(100);
        const std::vector<U8> before = frame;
        {
            const PlayInk play;
            Draw(100, 50);
        }
        CHECK(frame == before);
        CHECK(Canvas_PaintsOver());
        frame[corner] = 9; /* the scene's frame is still being made */
        CHECK(std::fabs(Weight(Present()) - 3 * s * s) < 0.15);
        Canvas_BeginWindow(); /* a dialogue opens: play's stays, and pages turned leave it */
        Canvas_Mark();
        Canvas_ForgetSinceMark();
        Canvas_MenuClosed(false);
        CHECK(std::fabs(Weight(Present()) - 3 * s * s) < 0.15);
        frame[corner] = 0; /* shown, and drawn over */
        CHECK(Weight(Present()) == 0);
        CHECK(!Canvas_PaintsOver());

        {
            const PlayInk play;
            Draw(100, 50);
        }
        Canvas_BeginPlay();
        CHECK(!Canvas_PaintsOver());

        { /* to black: what was shown goes, what the next scene has does not */
            const PlayInk play;
            Draw(100, 50);
            Present();
            Draw(300, 50);
        }
        CHECK(Weight(Present(0)) == 0);
        CHECK(std::fabs(Weight(Present()) - 3 * s * s) < 0.15);
        std::vector<U8> copy = frame; /* F9's: whole squares, Log as it was */
        Canvas_PutInto(&copy[0]);
        CHECK(frame == before);
        CHECK(copy[(size_t)Canvas_Y(50) * k[0] + Canvas_X(300)] == INK);
        CHECK(copy[corner] == 0);
        Canvas_BeginPlay();

        { /* a box over it: it is in Log there, at a whole scale too */
            const PlayInk play;
            Draw(100, 50);
        }
        Canvas_Sink(90, 40, 110, 60);
        CHECK(!Canvas_PaintsOver());
        CHECK(frame[corner] == INK);
    }
}

/* A row drawn again each frame, over the last one: what is still up keeps its pixels. */
static void Rows() {
    Screen_(1280, 720);
    Draw(300, 50);
    const double other = Weight(Present());
    for (int turn = 0; turn < 3000; turn++) {
        const S32 y = turn % 2 ? 100 : 200;
        Canvas_Sink(90, y, 400, y + 99);
        memset(&frame[(size_t)Canvas_Y(y) * 1280], turn % 7, (size_t)(Canvas_Y(y + 100) - Canvas_Y(y)) * 1280);
        for (Ink ink(90, y, 400, y + 99); ink.Pass();)
            Box(100, y + 10, 109, y + 19, INK);
    }
    const double s = 720 / 540.0;
    const Frame shown = Present();
    CHECK(std::fabs(Weight(shown) - other - 200 * s * s) < 200 * s * s * 0.03);
}

/* Over a pixel with no alpha, where a GPU renderer shows its scene, ink is not mixed with black. */
static void SeeThrough() {
    Screen_(1280, 720);
    Draw(101, 53);
    Frame out(1280 * 720, 0);
    Canvas_Paint(&out[0], 1280 * 4, 1280, 720, &frame[0], palette, 256);
    double share = 0;
    bool pure = true;
    for (size_t i = 0; i < out.size(); i++) {
        pure = pure && (!(out[i] >> 24) || (out[i] & 0xFFFFFF) == 0xFFFFFF);
        share += (out[i] >> 24) / 255.0;
    }
    CHECK(pure);
    CHECK(std::fabs(share - 3 * 16 / 9.0) < 0.15);
}

static void Goes() {
    Screen_(1280, 720);
    Draw(100, 50);
    Draw(300, 50);
    const double both = Weight(Present());
    frame[(size_t)Canvas_Y(50) * 1280 + Canvas_X(100)] = 9; /* something over the first */
    CHECK(std::fabs(Weight(Present()) - both / 2) < 0.1);
    frame[(size_t)Canvas_Y(50) * 1280 + Canvas_X(100)] = 0;
    CHECK(std::fabs(Weight(Present()) - both / 2) < 0.1); /* and it does not come back */

    Canvas_MenuClosed(true);
    CHECK(Weight(Present(200)) > 0);
    CHECK(Weight(Present(100)) > 0);
    CHECK(Weight(Present(180)) == 0); /* the palette is coming back: what is next has begun */
    CHECK(!Canvas_PaintsOver());

    Canvas_BeginFrame();
    Draw(100, 50);
    Canvas_MenuClosed(false);
    CHECK(!Canvas_PaintsOver());

    Canvas_BeginFrame();
    Draw(100, 50);
    ModeDesiredX = 640, ModeDesiredY = 480; /* the screen changed under it */
    Frame small(640 * 480, 0xff000000u);
    std::vector<U8> now(640 * 480, 0);
    Canvas_Paint(&small[0], 640 * 4, 640, 480, &now[0], palette, 256);
    CHECK(Weight(small) == 0);
}

int main() {
    memset(palette + INK * 3, 255, 3);
    Sizes();
    Tiles();
    Whole();
    Between();
    Framed();
    Again();
    Sinks();
    Play();
    Rows();
    SeeThrough();
    Goes();
    if (failures)
        return 1;
    printf("test_menu_canvas: ok\n");
    return 0;
}
