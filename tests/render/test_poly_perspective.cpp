// ─────────────────────────────────────────────────────────────────────────────
// tests/render/test_poly_perspective.cpp
//
// The perspective texture types of a body, 16 to 23, and ObjPerspectiveTextures,
// which draws its affine types, 8 to 15, with them.
//
//   EntityCreation          - each kind of polygon, in a body of its own, as
//                             Fill_Poly gets it: with the setting off, and under
//                             the iso projection, every type as the body has it;
//                             with it on under the 3D projection, a textured
//                             polygon's perspective twin and every other type as
//                             it is, the environment-mapped ones included.
//   Triangle_TextureZ_Solid - the texture is the one its handle names, the word
//                             after P3 (AFF_OBJ.ASM reads both as one dword), as
//                             in the other textured polygons.
//
// See primitive_harness.h for the harness design.
// ─────────────────────────────────────────────────────────────────────────────
#include "primitive_harness.h"

#include <cstdio>
#include <cstring>

#pragma pack(push, 1)
struct T_BODY_HEADER {
    S32 Info;
    S16 SizeHeader, Dummy;
    S32 XMin, XMax, YMin, YMax, ZMin, ZMax;
    S32 NbGroupes, OffGroupes, NbPoints, OffPoints, NbNormales, OffNormales;
    S32 NbNormFaces, OffNormFaces, NbPolys, OffPolys, NbLines, OffLines;
    S32 NbSpheres, OffSpheres, NbTextures, OffTextures;
};
// One polygon of any kind: its record is the words after the header, and only
// the environment-mapped ones and the quads place anything differently.
struct ONE_POLY_BODY {
    T_BODY_HEADER header;
    U16 TypePoly, NbPoly;
    U32 OffNextType;
    U16 record[18];
    U32 textures[4];
    U16 normals[4 * 4];
};
#pragma pack(pop)

extern S32 EntityCreation(T_BODY_HEADER *body);
extern S32 Triangle_TextureZ_Solid(U32 typePoly, void *poly);
extern T_BODY_HEADER *lBody;
extern U32 *PtrTextures;
extern "C" U8 *ObjPtrMap;
extern "C" S32 ObjPerspectiveTextures;
extern S32 RepMask;
extern U8 *PtrMap;

static const U16 kQuad = 1 << 15;
static const U16 kEnvironment = 1 << 14;
static const S32 kDepth[4] = {4000, 4000, 7000, 7000};
static U8 s_page[0x10000];

// How many bytes the record of a polygon takes (AFF_OBJ.CPP's STRUC_POLY*).
static S32 record_size(U16 typePoly) {
    const bool quad = (typePoly & kQuad) != 0;
    if (typePoly & kEnvironment)
        return 16;
    if ((typePoly & 0xFF) < 8)
        return 12;
    return quad ? 32 : 24;
}

// The type Fill_Poly gets for a body of one such polygon; -1: it got none.
static S32 emitted_type(U16 typePoly) {
    static ONE_POLY_BODY body;
    memset(&body, 0, sizeof(body));
    body.header.NbPoints = 4;
    body.header.OffPolys = (S32)((U8 *)&body.TypePoly - (U8 *)&body);
    body.header.OffLines = (S32)((U8 *)body.record - (U8 *)&body) + record_size(typePoly);
    body.header.OffTextures = (S32)((U8 *)body.textures - (U8 *)&body);
    body.header.OffNormales = (S32)((U8 *)body.normals - (U8 *)&body);
    body.TypePoly = typePoly;
    body.NbPoly = 1;
    for (int i = 0; i < 4; i++) {
        static const S16 xy[4][2] = {{0, 0}, {0, 100}, {100, 100}, {100, 0}};
        body.record[i] = (U16)i;
        Obj_ListProjectedPoints[i].X = xy[i][0];
        Obj_ListProjectedPoints[i].Y = xy[i][1];
        Obj_ListRotatedPoints[i].Z = (S16)(5000 - kDepth[i]);
        ListLights[i] = 0;
    }
    if (!(typePoly & kQuad)) {
        body.record[2] = 3; // front-facing: the corners 0, 1 and 3
        body.record[3] = 0; // the handle
    }
    PosZWr = -5000;
    lBody = &body.header;
    ObjPtrMap = s_page;
    spy_reset();
    EntityCreation(&body.header);
    return g_spy.poly_calls == 1 ? g_spy.poly_type : -1;
}

// What a type is filled as with nothing changed: the flat one without a
// texture goes out as itself, and so does every other.
static void check_every_kind(const char *label, S32 textured) {
    static const U16 forms[4] = {0, kQuad, kEnvironment, kEnvironment | kQuad};
    static const char *const names[4] = {"triangle", "quad", "env triangle", "env quad"};
    printf("\n[%s]\n", label);
    for (int form = 0; form < 4; form++) {
        for (U16 type = 0; type < 24; type++) {
            const bool affine = type >= 8 && type < 16;
            if (form >= 2 && type < 8)
                continue; // an environment map is a texture
            char what[64];
            snprintf(what, sizeof(what), "%s of type %d", names[form], (int)type);
            check(what, emitted_type((U16)(type | forms[form])),
                  form < 2 && affine ? type + textured : type);
        }
    }
}

int main() {
    printf("=== body polygons: textures in perspective ===\n");

    ObjPerspectiveTextures = 0;
    TypeProj = TYPE_3D;
    check_every_kind("off, 3D projection: as the body has them", 0);

    ObjPerspectiveTextures = 1;
    check_every_kind("on, 3D projection: the affine textures' twins", 8);
    // The last one drawn above is an env quad; a textured quad for the corners.
    emitted_type((U16)(10 | kQuad));
    for (int i = 0; i < 4; i++)
        check("  W, 2^30 over the corner's z", ListFillPoly[i].Pt_W, (1 << 30) / -kDepth[i]);

    TypeProj = TYPE_ISO;
    check_every_kind("on, iso projection: as the body has them", 0);
    ObjPerspectiveTextures = 0;

    printf("\n[Triangle_TextureZ_Solid: the texture]\n");
    {
        TypeProj = TYPE_3D;
        static U32 textures[3] = {0x3F3F0000u, 0x7F7F1000u, 0x1F1F2040u};
        PtrTextures = textures;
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
