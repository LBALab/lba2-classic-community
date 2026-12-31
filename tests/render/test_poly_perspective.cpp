// ─────────────────────────────────────────────────────────────────────────────
// tests/render/test_poly_perspective.cpp
//
// The perspective texture types of a body, 16 to 23.
//
//   Triangle_TextureZ_Solid - the texture is the one its handle names, the word
//                             after P3 (AFF_OBJ.ASM reads both as one dword), as
//                             in the other textured polygons.
//
// See primitive_harness.h for the harness design.
// ─────────────────────────────────────────────────────────────────────────────
#include "primitive_harness.h"

#include <cstdio>

extern S32 Triangle_TextureZ_Solid(U32 typePoly, void *poly);
extern U32 *PtrTextures;
extern "C" U8 *ObjPtrMap;
extern S32 RepMask;
extern U8 *PtrMap;

static U8 s_page[0x10000];

int main() {
    printf("=== body polygons: textures in perspective ===\n");

    printf("\n[Triangle_TextureZ_Solid: the texture]\n");
    {
        TypeProj = TYPE_3D;
        static U32 textures[3] = {0x3F3F0000u, 0x7F7F1000u, 0x1F1F2040u};
        PtrTextures = textures;
        ObjPtrMap = s_page;
        PosZWr = -5000;
        U16 record[12] = {0, 1, 3, 2}; // P1, P2, P3, HandleText
        spy_reset();
        Triangle_TextureZ_Solid(16 << 2, record);
        check("poly type", g_spy.poly_type, 16);
        check("repeat mask", RepMask, 0x1F1F);
        check("offset in the page", (S32)(PtrMap - s_page), 0x2040);
    }

    printf("\n%s (%d failure%s)\n", g_failures ? "FAILED" : "PASSED", g_failures,
           g_failures == 1 ? "" : "s");
    return g_failures ? 1 : 0;
}
