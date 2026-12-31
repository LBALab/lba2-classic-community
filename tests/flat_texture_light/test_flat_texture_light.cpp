/* Host test: a flat-lit textured polygon takes its colours from its own light's
 * row of the CLUT, in every bank of fillers.
 *
 * Types 9 and 13 are affine, 17 and 21 corrected for perspective, 13 and 21
 * with a transparent colour 0. Each is drawn with a texture of one colour at
 * several lights, so every pixel it covers has one right answer: the CLUT at
 * (light << 8) + texel. */

#include "test_harness.h"

#include <POLYGON/POLY.H>
#include <SVGA/CLIP.H>
#include <SVGA/SCREEN.H>

#include <stdio.h>
#include <string.h>

#define WIDTH 64
#define HEIGHT 48
#define BACKGROUND 0xEE
#define TEXEL 0x35

static U8 s_screen[WIDTH * HEIGHT];
static U16 s_zbuffer[WIDTH * HEIGHT];
static U8 s_map[65536];
static U8 s_clut[65536];

static void SetupScreen() {
    memset(s_screen, BACKGROUND, sizeof(s_screen));
    memset(s_zbuffer, 0xFF, sizeof(s_zbuffer));
    Log = s_screen;
    for (S32 y = 0; y < HEIGHT; y++)
        TabOffLine[y] = y * WIDTH;
    ClipXMin = 0;
    ClipYMin = 0;
    ClipXMax = WIDTH - 1;
    ClipYMax = HEIGHT - 1;
    PtrZBuffer = s_zbuffer;
    // A texel's colour is another one in each of the first 32 rows.
    for (U32 i = 0; i < 65536; i++)
        s_clut[i] = (U8)(i + (i >> 8) * 3);
    memset(s_map, TEXEL, sizeof(s_map));
    PtrMap = s_map;
    RepMask = 0xFFFF;
    PtrCLUTFog = s_clut;
    PtrTruePal = NULL;
    SetCLUT(0);
    SetFog(1000, 60000);
}

static void DrawSquare(S32 type, S32 light) {
    static const S16 corners[4][2] = {{8, 6}, {8, 40}, {56, 40}, {56, 6}};
    Struc_Point points[4];
    memset(points, 0, sizeof(points));
    for (S32 i = 0; i < 4; i++) {
        points[i].Pt_XE = corners[i][0];
        points[i].Pt_YE = corners[i][1];
        points[i].Pt_MapU = (U16)(corners[i][0] << 8);
        points[i].Pt_MapV = (U16)(corners[i][1] << 8);
        points[i].Pt_ZO = (U16)GET_ZO(4000);
        points[i].Pt_W = (1 << 30) / 4000;
        // Not the polygon's own light: these types don't read it.
        points[i].Pt_Light = 0x0300;
    }
    Fill_Poly(type, light, 4, points);
}

static void CheckBank(U32 bank) {
    static const S32 types[] = {POLY_TEXTURE_FLAT, POLY_TEXTURE_INCRUST_FLAT, POLY_TEXTURE_Z_FLAT,
                                POLY_TEXTURE_Z_INCRUST_FLAT};
    static const S32 lights[] = {0, 1, 7, 15};
    for (S32 type : types) {
        for (S32 light : lights) {
            SetupScreen();
            Switch_Fillers(bank);
            DrawSquare(type, light);
            const U8 want = s_clut[(light << 8) + TEXEL];
            S32 covered = 0;
            S32 wrong = 0;
            for (S32 i = 0; i < WIDTH * HEIGHT; i++) {
                if (s_screen[i] == BACKGROUND)
                    continue;
                covered++;
                if (s_screen[i] != want)
                    wrong++;
            }
            if (wrong != 0) {
                printf("  bank %u type %d light %d: %d of %d pixels are not 0x%02X\n", (unsigned)bank, (int)type,
                       (int)light, (int)wrong, (int)covered, want);
            }
            ASSERT_TRUE(covered > 1500);
            ASSERT_EQ_INT(0, wrong);
        }
    }
}

static void test_plain() { CheckBank(FILL_POLY_TEXTURES); }
static void test_fog() { CheckBank(FILL_POLY_FOG); }
static void test_zbuffer() { CheckBank(FILL_POLY_ZBUFFER); }
static void test_fog_zbuffer() { CheckBank(FILL_POLY_FOG_ZBUFFER); }
static void test_nzw() { CheckBank(FILL_POLY_NZW); }
static void test_fog_nzw() { CheckBank(FILL_POLY_FOG_NZW); }

int main() {
    RUN_TEST(test_plain);
    RUN_TEST(test_fog);
    RUN_TEST(test_zbuffer);
    RUN_TEST(test_fog_zbuffer);
    RUN_TEST(test_nzw);
    RUN_TEST(test_fog_nzw);
    TEST_SUMMARY();
    return test_failures != 0;
}
