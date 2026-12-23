/* The game menu's title over a presented frame: when the logo is there and when it goes. How it
 * looks is judged by eye; this holds the rules around it.
 *
 *   - it builds in: nothing at first, the cc last, and at rest after BUILD_MS;
 *   - at rest it lies inside its box, gold on the left and red on the right;
 *   - it ripples 30 seconds after it was built, from rest, and is as before when that is over;
 *   - drawn over, it is gone, and does not come back with the next present;
 *   - once the menu is closed it dims with the palette, and goes for good at black, when the
 *     palette comes back, or at once when the menu does not fade out;
 *   - into a picture: the logo at first, the frame's own pixels at the end. */
#include "OPTIONS_LOGO.H"

#include <cstdio>
#include <cstring>
#include <vector>

enum { W = 640,
       H = 480,
       X0 = 200,
       Y0 = 100,
       X1 = 386,
       Y1 = 221,
       BUILD_MS = 3134 };
static const U32 BACK = 0xff204060u;
static int failures;
#define CHECK(ok)                                           \
    do {                                                    \
        if (!(ok)) {                                        \
            printf("%s:%d: %s\n", __FILE__, __LINE__, #ok); \
            failures++;                                     \
        }                                                   \
    } while (0)

static std::vector<U8> canvas(W *H, 7);
typedef std::vector<U32> Frame;
static Frame Present(S32 light = 256) {
    Frame f(W * H, BACK);
    Logo_Paint(&f[0], W * 4, W, H, &canvas[0], light);
    return f;
}
static Frame At(U32 ms, bool still = false) {
    Logo_BeginFrame();
    Logo_Place(X0, Y0, X1, Y1, ms, still);
    return Present();
}
static int Ink(const Frame &f, int x0 = 0, int y0 = 0, int x1 = W - 1, int y1 = H - 1) {
    int n = 0;
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++)
            n += f[(size_t)(y * W + x)] != BACK;
    return n;
}
static const Frame kNone(W *H, BACK);

int main() {
    const U32 T = 0xfffff000u; /* the clock wraps round while it builds in */
    CHECK(Logo_Ready());
    CHECK(!Logo_Shown());
    CHECK(Present() == kNone);

    /* the cc's corner, under the 2 */
    const int cx = X0 + 158, cy = Y0 + 36, cx1 = X0 + 186, cy1 = Y0 + 50;
    CHECK(At(T) == kNone);
    CHECK(Logo_Shown());
    CHECK(Logo_SinceBuiltMs(T) < 0);
    CHECK(Ink(At(T + 1000)) > 1000);
    CHECK(Ink(At(T + 2600), cx, cy, cx1, cy1) < 20);
    const Frame rest = At(T + BUILD_MS);
    CHECK(Logo_SinceBuiltMs(T + BUILD_MS) >= 0);
    CHECK(Ink(rest, cx, cy, cx1, cy1) > 100);
    CHECK(rest == At(0, true));

    CHECK(Ink(rest) > 4000);
    CHECK(Ink(rest) == Ink(rest, X0, Y0, X1, Y1));
    U32 left = 0, right = 0; /* green under full gold and full red, left of the L's and in the A */
    for (int y = Y0; y <= Y1; y++) {
        for (int x = X0; x < X0 + 40; x++)
            left = left > (rest[(size_t)(y * W + x)] >> 8 & 0xff) ? left : rest[(size_t)(y * W + x)] >> 8 & 0xff;
        for (int x = X1 - 15; x <= X1; x++)
            right = right > (rest[(size_t)(y * W + x)] >> 8 & 0xff) ? right : rest[(size_t)(y * W + x)] >> 8 & 0xff;
    }
    CHECK(left > 235 && right < 200);

    CHECK(At(T + BUILD_MS + 20000) == rest);
    CHECK(At(T + BUILD_MS + 30800) != rest);
    CHECK(At(T + BUILD_MS + 34000) == rest);
    /* and it begins from rest: a millisecond in, no pixel has moved to speak of */
    const Frame first = At(T + BUILD_MS + 30001);
    U32 most = 0;
    for (size_t i = 0; i < first.size(); i++) {
        const U32 x = first[i] >> 8 & 0xff, y = rest[i] >> 8 & 0xff, d = x > y ? x - y : y - x;
        most = d > most ? d : most;
    }
    CHECK(most < 10);
    Logo_Restart();
    CHECK(At(T) == kNone);

    /* drawn over: outside its box nothing happens */
    At(0, true);
    canvas[0] = 9;
    CHECK(Present() == rest);
    canvas[Y0 * W + X0] = 9;
    CHECK(Present() == kNone && !Logo_Shown());
    canvas[Y0 * W + X0] = 7;
    CHECK(Present() == kNone);

    /* the menu closed, and fading */
    At(0, true);
    Logo_MenuClosed(true);
    CHECK(Present(256) == rest);
    const Frame dim = Present(128);
    CHECK(Ink(dim) > 4000 && dim != rest);
    CHECK(Present(0) == kNone && !Logo_Shown());
    At(0, true);
    Logo_MenuClosed(true);
    CHECK(Present(100) != kNone);
    CHECK(Present(200) == kNone && !Logo_Shown());
    At(0, true);
    Logo_MenuClosed(false);
    CHECK(!Logo_Shown() && Present() == kNone);
    /* open, a dark palette is the fade in: it stays */
    At(0, true);
    Present(0);
    CHECK(Logo_Shown() && Present() == rest);

    /* into a picture, 20 px in from the logo's box each side */
    Logo_BeginFrame();
    Logo_Place(X0, Y0, X1, Y1, 0, true);
    Logo_IntoPicture(X0 + 20, Y0, X1 - 20, Y1, -1);
    CHECK(Present() == rest);
    for (int step = 0; step <= 2; step++) {
        Logo_BeginFrame();
        Logo_Place(X0, Y0, X1, Y1, 0, true);
        Logo_IntoPicture(X0 + 20, Y0, X1 - 20, Y1, (float)step / 2);
        const Frame f = Present();
        CHECK(step == 1 ? f != rest && f != kNone : f == (step ? kNone : rest));
    }

    /* off the screen's edge, and on a screen smaller than its box */
    Logo_BeginFrame();
    Logo_Place(-90, -60, 96, 61, 0, true);
    CHECK(Ink(Present()) > 500);
    Logo_BeginFrame();
    Logo_Place(-90, -60, 96, 61, T, false);
    Logo_Restart();
    for (U32 ms = 0; ms < 3200; ms += 100) {
        Logo_BeginFrame();
        Logo_Place(W - 40, H - 30, W + 146, H + 91, T + ms, false);
        Present();
    }

    if (failures)
        printf("%d checks failed\n", failures);
    else
        printf("menu logo: every check passed\n");
    return failures ? 1 : 0;
}
