/* Host test for the perspective texture types, 16 to 23, against their affine
 * twins, 8 to 15 (LIB386/pol_work/POLYTEXZ.CPP, POLYTZG.CPP and the slopes in
 * POLY.CPP).
 *
 * PerspectiveTextures draws an outdoor model's affine polygons with their
 * twins, so a pair may differ in one thing only: where across the polygon a
 * texel falls. Two properties hold that down.
 *
 *   - On a polygon that faces the camera, every corner at one depth, there is
 *     nothing to correct: both types draw the same texels, in the same light
 *     to within a row of the light table, in every filler bank.
 *   - On a polygon whose right edge is three times as far as its left, the
 *     texture's middle lies three quarters of the way across, where the affine
 *     type has it half way.
 */
#include "poly_test_fixture.h"

#include <stdio.h>

static int failures = 0;

static void check(bool ok, const char *what, int type, int got, int want) {
    if (ok)
        return;
    printf("FAIL type %d: %s: %d, want %d\n", type, what, got, want);
    failures++;
}

/* A light row that shows both the row and the texel: 16 rows of 256. */
static U8 s_lightRows[256 * 256];
/* Not what the solid types read: every byte of it differs from its place. */
static U8 s_otherClut[256 * 256];

static void set_up(U32 bank) {
    setup_polygon_screen();
    Switch_Fillers(bank);
    init_test_zbuffer(0xFFFF);
    PtrZBuffer = (PTR_U16)g_test_zbuffer;
    PtrMap = g_test_texture;
    RepMask = 0xFFFF;
    for (int i = 0; i < 256 * 256; i++) {
        s_lightRows[i] = (U8)(((i >> 8) & 0xF) * 16 + ((i & 0xFF) >> 4));
        s_otherClut[i] = (U8)(~i);
    }
    PtrCLUTGouraud = s_lightRows;
    for (int i = 0; i < 256; i++)
        Fill_Logical_Palette[i] = (U8)i;
    Fill_Color.Ptr = s_otherClut;
}

static Struc_Point corner(S16 x, S16 y, int u, int v, U16 light, S32 depth) {
    Struc_Point p;
    memset(&p, 0, sizeof(p));
    p.Pt_XE = x;
    p.Pt_YE = y;
    p.Pt_MapU = (U16)(u << 8);
    p.Pt_MapV = (U16)(v << 8);
    p.Pt_Light = light;
    p.Pt_ZO = (U16)depth;
    p.Pt_W = (1 << 30) / depth;
    return p;
}

/* A quad from (20,10) to (140,110), its left edge at one depth and its right at another. */
static void draw(int type, int color, S32 nearDepth, S32 farDepth, const U16 light[4]) {
    Struc_Point quad[4];
    quad[0] = corner(20, 10, 0, 0, light[0], nearDepth);
    quad[1] = corner(20, 110, 0, 255, light[1], nearDepth);
    quad[2] = corner(140, 110, 255, 255, light[2], farDepth);
    quad[3] = corner(140, 10, 255, 0, light[3], farDepth);
    Fill_Poly(type, color, 4, quad);
}

static void test_flat_on_pairs_match(void) {
    static const U32 banks[] = {FILL_POLY_TEXTURES, FILL_POLY_FOG, FILL_POLY_ZBUFFER, FILL_POLY_FOG_ZBUFFER,
                                FILL_POLY_NZW, FILL_POLY_FOG_NZW};
    static const U16 light[4] = {0x0200, 0x0C00, 0x0A00, 0x0600};
    static U8 affine[TEST_POLY_SIZE];

    /* Texels of 16 by 16: a texel's rounding moves few pixels. Never 0, the
       colour key. */
    for (int v = 0; v < 256; v++)
        for (int u = 0; u < 256; u++)
            g_test_texture[v * 256 + u] = (U8)(((v >> 4) * 16 + (u >> 4)) | 1);

    for (unsigned b = 0; b < sizeof(banks) / sizeof(banks[0]); b++) {
        for (int type = POLY_TEXTURE; type < POLY_TEXTURE_Z; type++) {
            /* Outside the Z-buffer the flat affine types draw in the table's
               first light row whatever the polygon's colour: compare there. */
            const int color = b < 2 ? 0 : 5;
            set_up(banks[b]);
            draw(type, color, 3000, 3000, light);
            memcpy(affine, g_poly_framebuf, sizeof(affine));

            set_up(banks[b]);
            draw(type + 8, color, 3000, 3000, light);

            int drawn = 0, apart = 0;
            for (int i = 0; i < TEST_POLY_SIZE; i++) {
                drawn += affine[i] != 0 || g_poly_framebuf[i] != 0;
                /* A light row is 16 in the byte. The perspective Gouraud
                   fillers don't move the light to the span's first pixel as
                   the affine ones do, and never dither it: where two rows
                   meet, a pixel may be in either. */
                const int step = (type & 3) >= 2 ? 16 : 0;
                const int d = affine[i] - g_poly_framebuf[i];
                apart += d != 0 && d != step && d != -step;
            }
            char what[64];
            snprintf(what, sizeof(what), "bank %d draws nothing", (int)banks[b]);
            check(drawn > 10000, what, type + 8, drawn, 12000);
            snprintf(what, sizeof(what), "bank %d, pixels unlike type %d", (int)banks[b], type);
            check(apart * 100 <= drawn * 5, what, type + 8, apart, 0);
        }
    }
}

/* The column where the row in the middle passes from the texture's left half to its right. */
static int middle_column(int type) {
    static const U16 light[4] = {0x0800, 0x0800, 0x0800, 0x0800};
    set_up(FILL_POLY_ZBUFFER);
    draw(type, 5, 3000, 9000, light);
    const U8 *row = g_poly_framebuf + 60 * TEST_POLY_W;
    int x = 20;
    while (x < 140 && row[x] == row[20])
        x++;
    return x - 20;
}

static void test_middle_of_the_texture(void) {
    for (int v = 0; v < 256; v++)
        for (int u = 0; u < 256; u++)
            g_test_texture[v * 256 + u] = u < 128 ? 0x11 : 0xEE;
    for (int type = POLY_TEXTURE; type < POLY_TEXTURE_Z; type++) {
        const int affine = middle_column(type);
        const int corrected = middle_column(type + 8);
        check(affine >= 58 && affine <= 62, "the texture's middle, affine", type, affine, 60);
        /* 1/z runs evenly over the screen: the middle is seen where
           t/9000 = (1-t)/3000, t = 3/4. */
        check(corrected >= 87 && corrected <= 93, "the texture's middle, in perspective", type + 8, corrected, 90);
    }
}

int main(void) {
    test_flat_on_pairs_match();
    test_middle_of_the_texture();
    if (failures) {
        printf("FAILED (%d)\n", failures);
        return 1;
    }
    printf("PASS test_perspective_fill\n");
    return 0;
}
