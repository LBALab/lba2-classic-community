/* Host test for the two pixel loops of Filler_TextureGouraudZBuf
 * (LIB386/pol_work/POLYGTEX.CPP).
 *
 * The filler steps a span in one loop when the dither and the texture filter
 * are off, and in another when either is on. The ASM knows neither option, so
 * the equivalence tests reach the first loop only. This test holds the second
 * one to it.
 *
 * It turns the filter on with blend tables that always answer the first
 * operand. The second loop then does all its work and changes no pixel, so
 * both loops owe the same picture and the same Z-buffer.
 */

#include "test_harness.h"
#include "../pol_work/poly_test_fixture.h"
#include <POLYGON/POLYFILT.H>
#include <POLYGON/POLYGTEX.H>

#define NB_SPANS 500

typedef struct {
    U32 y, nbLines, xMin, xMax;
    U32 u, v, gouraud, z;
    S32 uSlope, vSlope, gouraudSlope, zSlope;
    U32 zSeed;
    int zTie; /* drawn at exactly the depth already in the Z-buffer */
} T_SPAN;

static U8 g_plain_picture[TEST_POLY_SIZE];
static U16 g_plain_zbuffer[TEST_POLY_SIZE];

/* poly_rng_next gives 15 bits at a time. */
static U32 random_bits(int bits) {
    U32 value = poly_rng_next() << 30;
    value |= poly_rng_next() << 15;
    value |= poly_rng_next();
    return value >> (32 - bits);
}

static S32 random_slope(int bits) {
    return (S32)random_bits(bits) - (1 << (bits - 1));
}

static void fill_blend_tables(U8 flip) {
    for (int level = 0; level < 3; level++)
        for (int i = 0; i < 65536; i++)
            PolyBlendLUT[level][i] = (U8)((i >> 8) ^ flip);
}

static T_SPAN random_span(void) {
    T_SPAN s;
    s.nbLines = random_bits(3);
    s.y = random_bits(16) % (TEST_POLY_H - s.nbLines - 1);
    /* Widths on both sides of 16, where the filler adds its sub-pixel step. */
    const U32 width = 1 + random_bits(16) % 60;
    s.xMin = ((random_bits(16) % (TEST_POLY_W - width)) << 16) | random_bits(16);
    s.xMax = s.xMin + (width << 16);
    s.u = random_bits(24);
    s.v = random_bits(24);
    s.gouraud = random_bits(20);
    s.z = random_bits(24);
    s.uSlope = random_slope(20);
    s.vSlope = random_slope(20);
    s.gouraudSlope = random_slope(14);
    s.zSlope = random_slope(16);
    s.zSeed = random_bits(32);
    s.zTie = random_bits(2) == 0;
    if (s.zTie)
        s.zSlope = 0;
    return s;
}

static void draw_span(const T_SPAN *s, S32 filter) {
    setup_filler_common(s->y, s->nbLines, s->xMin, s->xMax, 0);
    /* A mixed Z-buffer, so the depth test both passes and fails. */
    poly_rng_seed(s->zSeed);
    for (int i = 0; i < TEST_POLY_SIZE; i++)
        g_test_zbuffer[i] = (U16)(s->zTie ? s->z >> 8 : random_bits(16));

    PtrZBuffer = g_test_zbuffer;
    PtrMap = g_test_texture;
    PtrCLUTGouraud = g_test_clut;
    RepMask = 0xFFFF;
    Fill_Patch = 1;
    Fill_CurMapUMin = s->u;
    Fill_CurMapVMin = s->v;
    Fill_CurGouraudMin = s->gouraud;
    Fill_CurZBufMin = s->z;
    Fill_MapU_XSlope = s->uSlope;
    Fill_MapV_XSlope = s->vSlope;
    Fill_Gouraud_XSlope = s->gouraudSlope;
    Fill_ZBuf_XSlope = s->zSlope;
    Fill_MapU_LeftSlope = s->vSlope;
    Fill_MapV_LeftSlope = s->uSlope;
    Fill_Gouraud_LeftSlope = 0;
    Fill_ZBuf_LeftSlope = s->zSlope;

    PolyTexFilter = filter;
    Filler_TextureGouraudZBuf(s->nbLines, s->xMin, s->xMax);
    PolyTexFilter = POLY_TEX_FILTER_OFF;
}

/* How many of the random spans the filter's loop draws differently from the
   plain one, in the picture or in the Z-buffer. */
static int count_differing_spans(S32 filter) {
    int differing = 0;
    for (int i = 0; i < NB_SPANS; i++) {
        poly_rng_seed(0x976 + i * 7919);
        const T_SPAN span = random_span();

        draw_span(&span, POLY_TEX_FILTER_OFF);
        memcpy(g_plain_picture, g_poly_framebuf, sizeof(g_plain_picture));
        memcpy(g_plain_zbuffer, g_test_zbuffer, sizeof(g_plain_zbuffer));

        draw_span(&span, filter);
        if (memcmp(g_plain_picture, g_poly_framebuf, sizeof(g_plain_picture)) != 0 ||
            memcmp(g_plain_zbuffer, g_test_zbuffer, sizeof(g_plain_zbuffer)) != 0)
            differing++;
    }
    return differing;
}

static void test_loops_agree(void) {
    fill_blend_tables(0);
    ASSERT_EQ_INT_MSG(0, count_differing_spans(POLY_TEX_FILTER_HORIZONTAL), "horizontal");
    ASSERT_EQ_INT_MSG(0, count_differing_spans(POLY_TEX_FILTER_BILINEAR), "bilinear");
}

/* The check above means nothing if the filter's loop never runs, or draws
   nothing. With tables that change every colour, most spans have to differ. */
static void test_filter_loop_is_reached(void) {
    fill_blend_tables(0xFF);
    ASSERT_TRUE(count_differing_spans(POLY_TEX_FILTER_HORIZONTAL) > NB_SPANS / 2);
    ASSERT_TRUE(count_differing_spans(POLY_TEX_FILTER_BILINEAR) > NB_SPANS / 2);
}

int main(void) {
    poly_rng_seed(1);
    for (int i = 0; i < TEST_TEX_PIXELS; i++)
        g_test_texture[i] = (U8)random_bits(8);
    for (int i = 0; i < TEST_CLUT_SIZE; i++)
        g_test_clut[i] = (U8)random_bits(8);

    RUN_TEST(test_loops_agree);
    RUN_TEST(test_filter_loop_is_reached);
    TEST_SUMMARY();
    return test_failures != 0;
}
