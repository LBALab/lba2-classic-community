/* Draws random triangles through Fill_Poly, in every bank and with every type
 * that draws, and prints a checksum of the picture and the Z-buffer after each
 * thousand. It is built with either branch of POLYGON/POLYREAL.H, and
 * compare_draws.cmake holds the two outputs against each other. Everything in it
 * is made of integers, so the triangles are the same whatever the branch. */

#include <POLYGON/POLY.H>
#include <SVGA/CLIP.H>
#include <SVGA/SCREEN.H>

#include <stdio.h>
#include <string.h>

static U32 rng_state = 0x735977u;
static U32 Next() {
    rng_state = rng_state * 1103515245u + 12345u;
    return rng_state >> 8;
}
static S32 Range(S32 low, S32 high) {
    return low + (S32)(Next() % (U32)(high - low + 1));
}

#define WIDTH 320
#define HEIGHT 200
#define NB_TRIANGLES 60000

static U8 s_screen[WIDTH * HEIGHT];
static U16 s_zbuffer[WIDTH * HEIGHT];
static U8 s_map[65536];
static U8 s_clut[65536];

static void SetupScreen() {
    memset(s_screen, 0, sizeof(s_screen));
    Log = s_screen;
    for (S32 y = 0; y < HEIGHT; y++)
        TabOffLine[y] = y * WIDTH;
    ClipXMin = 0;
    ClipYMin = 0;
    ClipXMax = WIDTH - 1;
    ClipYMax = HEIGHT - 1;
    SetScreenPitch(TabOffLine);
    PtrZBuffer = s_zbuffer;
    for (U32 i = 0; i < 65536; i++) {
        s_map[i] = (Next() % 5) ? (U8)Next() : 0;
        s_clut[i] = (U8)Next();
    }
    PtrMap = s_map;
    PtrCLUTFog = s_clut;
    PtrCLUTGouraud = s_clut;
    PtrTruePal = NULL;
    SetCLUT(7);
}

static U64 Checksum(U64 hash, U32 value) {
    return (hash ^ value) * 1099511628211ULL;
}

static U64 ScreenChecksum(U64 hash) {
    for (S32 i = 0; i < WIDTH * HEIGHT; i++) {
        hash = Checksum(hash, s_screen[i]);
        hash = Checksum(hash, s_zbuffer[i]);
    }
    return hash;
}

/* A triangle facing the camera, its corners up to half a screen outside the
   window. Slivers are left out: their slopes do not fit the 32 bits they are
   stored in, and what that gives is the conversion's business (the x87 and SSE2
   store 0x80000000, ARM's lrint the low half of 64 bits). */
static void MakeTriangle(Struc_Point *points) {
    for (;;) {
        const S32 size = 8 << Range(0, 4);
        const S32 middleX = Range(0, WIDTH);
        const S32 middleY = Range(0, HEIGHT);
        const S32 z = Range(1000, 40000);
        memset(points, 0, 3 * sizeof(*points));
        for (S32 i = 0; i < 3; i++) {
            const S32 cornerZ = Range(z, z + z / 2);
            points[i].Pt_XE = (S16)(middleX + Range(-size, size));
            points[i].Pt_YE = (S16)(middleY + Range(-size, size));
            points[i].Pt_MapU = (U16)Next();
            points[i].Pt_MapV = (U16)Next();
            points[i].Pt_Light = (U16)Next();
            points[i].Pt_ZO = (U16)GET_ZO(cornerZ);
            points[i].Pt_W = (1 << 30) / cornerZ;
        }
        const S32 area = (points[1].Pt_XE - points[0].Pt_XE) * (points[2].Pt_YE - points[0].Pt_YE) -
                         (points[1].Pt_YE - points[0].Pt_YE) * (points[2].Pt_XE - points[0].Pt_XE);
        if (area >= 64) {
            return;
        }
        if (area <= -64) {
            const Struc_Point swap = points[0];
            points[0] = points[1];
            points[1] = swap;
            return;
        }
    }
}

int main() {
    static const U32 banks[] = {FILL_POLY_TEXTURES, FILL_POLY_FOG, FILL_POLY_ZBUFFER,
                                FILL_POLY_FOG_ZBUFFER, FILL_POLY_NZW, FILL_POLY_FOG_NZW};
    U64 hash = 14695981039346656037ULL;
    S32 drawn = 0;
    SetupScreen();
    for (S32 i = 0; i < NB_TRIANGLES; i++) {
        if (i % 1000 == 0) {
            memset(s_zbuffer, 0xFF, sizeof(s_zbuffer));
            const S32 far_z = Range(20000, 60000);
            SetFog(Range(0, far_z / 2), far_z);
            RepMask = (Next() & 1) ? 0xFFFF : 0x3F3F;
        }
        const U32 bank = banks[Next() % 6];
        // Type 25 only asks whether a polygon would show.
        S32 type = Range(0, 24);
        // Outside the fog and Z-buffer banks, type 16 reads a colour table that
        // its type does not set.
        if (type == POLY_TEXTURE_Z && bank == FILL_POLY_TEXTURES) {
            type = POLY_TEXTURE_Z_FLAT;
        }
        Struc_Point points[3];
        MakeTriangle(points);
        Switch_Fillers(bank);
        if (Fill_Poly(type, (S32)(Next() & 255), 3, points) != 0) {
            drawn++;
        }
        if (i % 1000 == 999) {
            hash = ScreenChecksum(hash);
            printf("%d triangles, %d drawn, 0x%08X%08X\n", (int)i + 1, (int)drawn, (unsigned)(hash >> 32),
                   (unsigned)hash);
        }
    }
    return 0;
}
