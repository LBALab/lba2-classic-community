/* Host test for the dither on the Gouraud shade row (gfx_dither), in the four
 * fillers that have it (LIB386/pol_work/POLYGTEX.CPP).
 *
 * The CLUT here answers its own row, so the picture is the row each pixel took.
 * The light is a row times 256. The dither owes three things:
 *
 *   - a light on a row draws that row alone, as with the dither off. All evenly
 *     lit ground is there, and a pattern shows most where the shading is flat;
 *   - between two rows, a 4x4 block's mean row is the light's: a slope of light
 *     climbs by parts of a row, and the picture is no lighter or darker for it;
 *   - no row outside the CLUT's 16 is ever read, whatever the light.
 */

#include "test_harness.h"
#include "../pol_work/poly_test_fixture.h"
#include <POLYGON/POLYGTEX.H>

#define SPAN_X 8
#define SPAN_Y 8
#define SPAN_W 64
#define SPAN_H 16
#define OUTSIDE 0xEE /* a row past the 16, or a pixel not drawn */

extern S32 GfxDitherShading; /* defined in POLYGTEX.CPP; no header declares it */

typedef S32 (*T_FILLER)(U32 nbLines, U32 fillCurXMin, U32 fillCurXMax);

static const struct {
    const char *name;
    T_FILLER draw;
} FILLERS[] = {
    {"TextureGouraudZBuf", Filler_TextureGouraudZBuf},
    {"TextureGouraudChromaKeyZBuf", Filler_TextureGouraudChromaKeyZBuf},
    {"TextureGouraudNZW", Filler_TextureGouraudNZW},
    {"TextureGouraudChromaKeyNZW", Filler_TextureGouraudChromaKeyNZW},
};
#define NB_FILLERS ((int)(sizeof(FILLERS) / sizeof(FILLERS[0])))

static U8 g_off[TEST_POLY_SIZE];

/* A block whose light climbs by `slope` 65536ths of a row a pixel to the right. */
static void draw(int filler, S32 dither, S32 light, S32 slope) {
    const U32 xMin = SPAN_X << 16, xMax = (SPAN_X + SPAN_W) << 16;
    setup_filler_common(SPAN_Y, SPAN_H - 1, xMin, xMax, 0);
    memset(g_poly_framebuf, OUTSIDE, sizeof(g_poly_framebuf));
    init_test_zbuffer(0xFFFF);

    PtrZBuffer = g_test_zbuffer;
    PtrMap = g_test_texture;
    PtrCLUTGouraud = g_test_clut;
    RepMask = 0xFFFF;
    Fill_Patch = 1;
    Fill_CurMapUMin = Fill_CurMapVMin = 0;
    Fill_MapU_XSlope = Fill_MapV_XSlope = 0;
    Fill_MapU_LeftSlope = Fill_MapV_LeftSlope = 0;
    /* As Calc_TextureGouraudLeftSlopeFPU has it, the rounding half included. */
    Fill_CurGouraudMin = (light + 0x80) * 256;
    Fill_Gouraud_XSlope = slope;
    Fill_Gouraud_LeftSlope = 0;
    Fill_CurZBufMin = 0x1000;
    Fill_ZBuf_XSlope = Fill_ZBuf_LeftSlope = 0;

    GfxDitherShading = dither;
    FILLERS[filler].draw(SPAN_H - 1, xMin, xMax);
    GfxDitherShading = 0;
}

static int pixel(int x, int y) { return g_poly_framebuf[(SPAN_Y + y) * TEST_POLY_W + SPAN_X + x]; }

/* The mean row of the 4x4 block at x, in 256ths, or -1 if a pixel of it is not
   one of the 16 rows. */
static S32 block_mean(int x) {
    S32 sum = 0;
    for (int y = 0; y < 4; y++)
        for (int i = 0; i < 4; i++) {
            if (pixel(x + i, y) > 15)
                return -1;
            sum += pixel(x + i, y);
        }
    return sum * 256 / 16;
}

static void test_even_light_has_no_pattern(void) {
    for (int f = 0; f < NB_FILLERS; f++) {
        int patterned = 0;
        for (int row = 0; row < 16; row++)
            /* The ground's lights are a row and 1/256 (TERRAIN.CPP); a few more of
               play for what the steps across a polygon round off. */
            for (int off = row ? -4 : 0; off <= 4; off++) {
                draw(f, 0, row * 256 + off, 0);
                memcpy(g_off, g_poly_framebuf, sizeof(g_off));
                draw(f, 1, row * 256 + off, 0);
                if (pixel(0, 0) != row || memcmp(g_off, g_poly_framebuf, sizeof(g_off)) != 0)
                    patterned++;
            }
        ASSERT_EQ_INT_MSG(0, patterned, FILLERS[f].name);
    }
}

/* One light at a time, so each block's mean has one right answer. */
static void test_mean_is_the_light(void) {
    for (int f = 0; f < NB_FILLERS; f++) {
        S32 before = 0, largest = 0;
        int wrong = 0;
        for (S32 light = 0; light <= 15 * 256; light++) {
            draw(f, 1, light, 0);
            const S32 mean = block_mean(0);
            /* The matrix has 16 levels to a row: half of one, and its rounding. */
            if (mean < before || mean - light > 9 || light - mean > 9)
                wrong++;
            if (mean - before > largest)
                largest = mean - before;
            before = mean;
        }
        ASSERT_EQ_INT_MSG(0, wrong, FILLERS[f].name);
        ASSERT_EQ_INT_MSG(16, largest, FILLERS[f].name);
    }
}

/* The same along a slope the fillers step themselves, three rows over the span.
   They start a wide span one step in, so a pixel's light is that of x + 1. */
static void test_slope_climbs_by_parts_of_a_row(void) {
    const S32 slope = 3 * 65536 / SPAN_W;
    for (int f = 0; f < NB_FILLERS; f++) {
        int wrong = 0, steps = 0;
        draw(f, 1, 4 * 256, slope);
        for (int x = 0; x < SPAN_W; x += 4) {
            const S32 mean = block_mean(x);
            const S32 light = 4 * 256 + slope * (2 * x + 5) / 512;
            if (mean < 0 || mean - light > 32 || light - mean > 32)
                wrong++;
        }
        ASSERT_EQ_INT_MSG(0, wrong, FILLERS[f].name);
        /* With the dither off the same slope is three whole rows. */
        draw(f, 0, 4 * 256, slope);
        for (int x = 1; x < SPAN_W; x++)
            steps += pixel(x, 0) - pixel(x - 1, 0) == 1;
        ASSERT_EQ_INT_MSG(3, steps, FILLERS[f].name);
    }
}

static void test_rows_stay_in_the_clut(void) {
    for (int f = 0; f < NB_FILLERS; f++) {
        int under = 0, over = 0;
        for (S32 light = -256; light < 0; light += 5) {
            draw(f, 1, light, 0);
            if (block_mean(0) != 0)
                under++;
        }
        for (S32 light = 15 * 256; light <= 17 * 256; light += 5) {
            draw(f, 1, light, 0);
            if (block_mean(0) != 15 * 256)
                over++;
        }
        ASSERT_EQ_INT_MSG(0, under, FILLERS[f].name);
        ASSERT_EQ_INT_MSG(0, over, FILLERS[f].name);
    }
}

int main(void) {
    init_test_texture();
    for (int row = 0; row < 256; row++)
        memset(g_test_clut + row * 256, row < 16 ? row : OUTSIDE, 256);

    RUN_TEST(test_even_light_has_no_pattern);
    RUN_TEST(test_mean_is_the_light);
    RUN_TEST(test_slope_climbs_by_parts_of_a_row);
    RUN_TEST(test_rows_stay_in_the_clut);
    TEST_SUMMARY();
    return test_failures != 0;
}
