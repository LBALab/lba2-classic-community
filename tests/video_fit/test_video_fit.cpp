/* Host conformance test for the cinematic fit-rect math
 * (SOURCES/VIDEO_FIT.H: Video_ComputeCineRect for the FMVs, and
 * Video_ComputePictureRect for the 640x480 dialogue pictures, #429).
 *
 * PlayAcf sizes the 320x200 Smacker upscale rectangle once per playback from
 * this function. Two policies, selected by the VideoFullScreen cfg flag:
 *
 *   0 = centred letterbox: fixed 2x -> 640x400, centred. Byte-identical to the
 *       pre-fit player at every resolution.
 *   1 = fit to screen: largest UNIFORM scale that fits modeX x modeY, centred,
 *       remainder pillar/letter-boxed.
 *
 * The pins below lock the rect for a spread of resolutions, and assert the
 * two invariants that matter: at 640x480 both policies collapse to the exact
 * legacy layout (fit factor == 2.0, so the ui_video golden is unchanged
 * whichever branch runs), and the fit branch never distorts (dstW:dstH stays
 * on the 320:200 aspect) nor spills outside the framebuffer.
 */

#include "VIDEO_FIT.H"

#include <cstdio>

static int failures = 0;

static void checkRect(const char *name, int modeX, int modeY, int fit,
                      int ew, int eh, int ex, int ey) {
    int w = -1, h = -1, x = -1, y = -1;
    Video_ComputeCineRect(modeX, modeY, fit, &w, &h, &x, &y);
    if (w != ew || h != eh || x != ex || y != ey) {
        std::printf("FAIL %s (%dx%d, fit=%d): got {w=%d h=%d x0=%d y0=%d}, "
                    "want {w=%d h=%d x0=%d y0=%d}\n",
                    name, modeX, modeY, fit, w, h, x, y, ew, eh, ex, ey);
        failures++;
    }
}

/* Aspect preserved (no distortion): dstW/dstH must stay on the 320:200 = 8:5
 * ratio to within the independent rounding of each axis (< 1 source pixel).
 * Also assert the rect is centred and fully inside the framebuffer. */
static void checkInvariants(const char *name, int modeX, int modeY, int fit) {
    int w = 0, h = 0, x = 0, y = 0;
    Video_ComputeCineRect(modeX, modeY, fit, &w, &h, &x, &y);

    if (w <= 0 || h <= 0 || w > modeX || h > modeY) {
        std::printf("FAIL %s bounds (%dx%d, fit=%d): w=%d h=%d out of range\n",
                    name, modeX, modeY, fit, w, h);
        failures++;
    }
    /* The memory-safety bound PLAYACF relies on: the rect must not spill past
       the framebuffer edge. Log is modeX*modeY and the blit writes rows
       [y0, y0+h) cols [x0, x0+w), so assert x0+w and y0+h directly rather than
       inferring safety from w<=modeX / centring alone. */
    if (x + w > modeX || y + h > modeY) {
        std::printf("FAIL %s spill (%dx%d, fit=%d): x0+w=%d y0+h=%d exceed %dx%d\n",
                    name, modeX, modeY, fit, x + w, y + h, modeX, modeY);
        failures++;
    }
    if (x != (modeX - w) / 2 || y != (modeY - h) / 2 || x < 0 || y < 0) {
        std::printf("FAIL %s centring (%dx%d, fit=%d): x0=%d y0=%d\n",
                    name, modeX, modeY, fit, x, y);
        failures++;
    }
    /* |w*200 - h*320| < max(320, 200): allows +/-0.5px rounding per axis. */
    long skew = (long)w * 200 - (long)h * 320;
    if (skew < 0)
        skew = -skew;
    if (skew >= 320) {
        std::printf("FAIL %s aspect (%dx%d, fit=%d): w=%d h=%d skew=%ld\n",
                    name, modeX, modeY, fit, w, h, skew);
        failures++;
    }
}

int main() {
    /* --- legacy centred letterbox (fit=0): fixed 2x at every resolution --- */
    checkRect("orig 640x480", 640, 480, 0, 640, 400, 0, 40);
    checkRect("orig 848x480", 848, 480, 0, 640, 400, 104, 40);
    checkRect("orig 1920x480", 1920, 480, 0, 640, 400, 640, 40);
    checkRect("orig 1280x720", 1280, 720, 0, 640, 400, 320, 160);

    /* --- fit to screen (fit=1) ------------------------------------------- */
    checkRect("fit 640x480", 640, 480, 1, 640, 400, 0, 40);    /* == 2.0x, height-limited */
    checkRect("fit 848x480", 848, 480, 1, 768, 480, 40, 0);    /* fills height, pillarbox */
    checkRect("fit 1920x480", 1920, 480, 1, 768, 480, 576, 0); /* height-limited, wide pillars */
    checkRect("fit 1280x720", 1280, 720, 1, 1152, 720, 64, 0); /* fills height */
    checkRect("fit 1024x768", 1024, 768, 1, 1024, 640, 0, 64); /* width-limited, letterbox */

    /* --- key invariant: 640x480 is identical in BOTH branches (factor 2.0),
       so the golden FMV frame does not depend on VideoFullScreen ---------- */
    {
        int w0, h0, x0, y0, w1, h1, x1, y1;
        Video_ComputeCineRect(640, 480, 0, &w0, &h0, &x0, &y0);
        Video_ComputeCineRect(640, 480, 1, &w1, &h1, &x1, &y1);
        if (w0 != w1 || h0 != h1 || x0 != x1 || y0 != y1) {
            std::printf("FAIL 640x480 branch-parity: orig {%d,%d,%d,%d} != "
                        "fit {%d,%d,%d,%d}\n",
                        w0, h0, x0, y0, w1, h1, x1, y1);
            failures++;
        }
        if (w0 != 640 || h0 != 400) {
            std::printf("FAIL 640x480 factor != 2.0: w=%d h=%d\n", w0, h0);
            failures++;
        }
    }

    /* --- no distortion / no overflow across the fit ladder --------------- */
    const int ladder[][2] = {{640, 480}, {848, 480}, {1024, 480}, {1280, 480}, {1920, 480}, {1280, 720}, {1024, 768}, {1920, 1080}};
    for (const auto &r : ladder)
        checkInvariants("fit-ladder", r[0], r[1], 1);

    /* --- the 640x480 dialogue pictures (Video_ComputePictureRect, #429) ---- */
    struct PictureCase {
        const char *name;
        int modeX, modeY, fit, w, h, x, y;
    };
    const PictureCase pictures[] = {
        /* original size: unscaled and centred, Image_LoadCentered's offsets */
        {"pic orig 640x480", 640, 480, 0, 640, 480, 0, 0},
        {"pic orig 1280x720", 1280, 720, 0, 640, 480, 320, 120},
        {"pic orig 1920x1080", 1920, 1080, 0, 640, 480, 640, 300},
        /* original size on a frame it does not fit: scaled down, as at fit */
        {"pic orig 320x200", 320, 200, 0, 266, 200, 27, 0},
        {"pic orig 512x384", 512, 384, 0, 512, 384, 0, 0},
        {"pic orig 1280x400", 1280, 400, 0, 533, 400, 373, 0},
        /* fit: the limiting axis filled, the other boxed */
        {"pic fit 640x480", 640, 480, 1, 640, 480, 0, 0},
        {"pic fit 848x480", 848, 480, 1, 640, 480, 104, 0},   /* already fills the height */
        {"pic fit 1280x720", 1280, 720, 1, 960, 720, 160, 0}, /* pillarbox */
        {"pic fit 1920x1080", 1920, 1080, 1, 1440, 1080, 240, 0},
        {"pic fit 2560x1080", 2560, 1080, 1, 1440, 1080, 560, 0},
        {"pic fit 1366x768", 1366, 768, 1, 1024, 768, 171, 0},
        {"pic fit 1024x768", 1024, 768, 1, 1024, 768, 0, 0},    /* 4:3: fills it */
        {"pic fit 1280x1024", 1280, 1024, 1, 1280, 960, 0, 32}, /* taller: letterbox */
        {"pic fit 320x240", 320, 240, 1, 320, 240, 0, 0},       /* smaller: scaled down */
    };
    for (const auto &c : pictures) {
        int w = -1, h = -1, x = -1, y = -1;
        Video_ComputePictureRect(c.modeX, c.modeY, c.fit, &w, &h, &x, &y);
        if (w != c.w || h != c.h || x != c.x || y != c.y) {
            std::printf("FAIL %s (%dx%d, fit=%d): got {w=%d h=%d x0=%d y0=%d}, "
                        "want {w=%d h=%d x0=%d y0=%d}\n",
                        c.name, c.modeX, c.modeY, c.fit, w, h, x, y, c.w, c.h, c.x, c.y);
            failures++;
        }
    }

    /* Fitted pictures never distort (w:h stays 4:3 to within the integer
       division's one pixel), stay inside the frame, are centred, and fill the
       limiting axis exactly. */
    const int pictureLadder[][2] = {{640, 480}, {800, 600}, {848, 480}, {1024, 600}, {1280, 720}, {1280, 800}, {1280, 1024}, {1366, 768}, {1920, 1080}, {2560, 1080}, {3840, 2160}, {768, 1024}};
    for (const auto &r : pictureLadder) {
        int w = 0, h = 0, x = 0, y = 0;
        Video_ComputePictureRect(r[0], r[1], 1, &w, &h, &x, &y);
        long skew = (long)w * 480 - (long)h * 640;
        if (skew < 0)
            skew = -skew;
        if (w <= 0 || h <= 0 || x < 0 || y < 0 || x + w > r[0] || y + h > r[1] || x != (r[0] - w) / 2 ||
            y != (r[1] - h) / 2 || skew >= 640 || (w != r[0] && h != r[1])) {
            std::printf("FAIL picture-ladder %dx%d: w=%d h=%d x0=%d y0=%d skew=%ld\n", r[0], r[1], w, h, x, y, skew);
            failures++;
        }
    }

    if (failures != 0) {
        std::printf("test_video_fit: %d check(s) FAILED\n", failures);
        return 1;
    }
    std::printf("test_video_fit: ok\n");
    return 0;
}
