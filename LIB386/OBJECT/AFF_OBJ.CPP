#include <OBJECT/AFF_OBJ.H>

#include <SVGA/SCREENXY.H>
#include <3D/CAMERA.H>
#include <3D/PROJ.H>
#include <3D/ROT3D.H>
#include <3D/LROT3D.H>
#include <3D/ROTMAT.H>
#include <3D/IMATTRA.H>
#include <3D/ROTRALIS.H>
#include <3D/LITLISTF.H>
#include <3D/COPYMAT.H>
#include <3D/LPROJ.H>
#include <SVGA/CLIP.H>
#include <POLYGON/NEARCUT.H>
#include <POLYGON/POLY.H>

#include <stdio.h>
#include <string.h>
#include <math.h>
#include <SYSTEM/DEBUG_TRACES.H>

#define MAX_NB_POINTS 550
#define MAX_NB_POLYS 550
#define MAX_NB_GROUPES 30
#define SIZE_MATRICE (sizeof(S16) * 15)
#define W_NORM (1 << 30)

typedef S32 (*Poly_Jump_Fn)(U32 typePoly, void *poly);

extern Poly_Jump_Fn Poly_Jump[];

typedef struct
{
    U16 OrgGroupe;
    U16 OrgPoint;
    U16 NbPts;
    U16 NbNorm;
} T_OBJ_GROUPE;

T_OBJ_POINT Obj_ListRotatedPoints[MAX_NB_POINTS];
TYPE_PT Obj_ListProjectedPoints[MAX_NB_POINTS];

U8 *ObjPtrMap = 0;    // Ptr of the texture page for the current object
U32 *PtrTextures = 0; // Ptr of texture handles

S32 ObjPerspectiveTextures = FALSE; // See AFF_OBJ.H

// Ptr of the object
T_BODY_HEADER *lBody = NULL;

S32 *Off_Sort = NULL; // Current offset in sort list
U32 Nb_Sort = 0;      // Nb entries in sort list

T_GROUP_INFO *ListGroupAnim = NULL;    // Current frame anim info
TYPE_VT16 *PtrPoints = NULL;           // Current point pointer
TYPE_VT16 *PtrNormales = NULL;         // Current normals pointer
TYPE_VT16 *PtrNormFaces = NULL;        // Current norm-faces pointer
TYPE_VT16 *PtrRotPoints = NULL;        // Current rotated points pointer
PTR_U16 PtrListLights = NULL;          // Current lights pointer
PTR_U16 PtrListLightsFaces = NULL;     // Current light-faces pointer
U32 NbGroupes = 0;                     // Nb of groups in object
T_OBJ_GROUPE *PtrGroupes = 0;          // Pointer on groups definition
TYPE_MAT *Current_Matrix = NULL;       // Pointer on current matrix
Func_TransNumPtr *TransFctBody = NULL; // Pointer to a conversion fct that converts a body number into its address

// Light list
U16 ListLights[MAX_NB_POINTS + MAX_NB_POLYS];

// Sort list:
// * First half of list contain Z:Number
// * Second half: one pointer for each number
S32 ListSort[MAX_NB_POLYS * 2];

// List of vertex for Fill_Poly
Struc_Point ListFillPoly[4];

// Object position in world space
S32 PosXWr = 0;
S32 PosYWr = 0;
S32 PosZWr = 0;

// Temporary translation components
S32 TransX = 0;
S32 TransY = 0;
S32 TransZ = 0;

// Matrix list
TYPE_MAT TabMat[MAX_NB_GROUPES];

// *** Types des polygones ***
#define POLY_SOLID 0
#define POLY_FLAT 1
#define POLY_TRANSPARENT 2
#define POLY_TRAME 3
#define POLY_GOURAUD 4
#define POLY_DITHER 5
#define POLY_GOURAUD_TABLE 6
#define POLY_DITHER_TABLE 7

#define POLY_TEXTURE_SOLID 8
#define POLY_TEXTURE_FLAT 9
#define POLY_TEXTURE_GOURAUD 10
#define POLY_TEXTURE_DITHER 11
#define POLY_TEXTURE_SOLID_INC 12
#define POLY_TEXTURE_FLAT_INC 13
#define POLY_TEXTURE_GOURAUD_INC 14
#define POLY_TEXTURE_DITHER_INC 15

#define POLY_TEXTUREZ_SOLID 16
#define POLY_TEXTUREZ_FLAT 17
#define POLY_TEXTUREZ_GOURAUD 18
#define POLY_TEXTUREZ_DITHER 19
#define POLY_TEXTUREZ_SOLID_INC 20
#define POLY_TEXTUREZ_FLAT_INC 21
#define POLY_TEXTUREZ_GOURAUD_INC 22
#define POLY_TEXTUREZ_DITHER_INC 23

#define MAX_POLYS_TYPE 24
#define MAX_LINES_TYPE 1

// *** Bits de flag ***
#define MASK_QUADRILATERE (1 << 15) // Au niveau des faces
#define MASK_ENVIRONMENT (1 << 14)

typedef struct
{
    U16 TypePoly;
    U16 NbPoly;
    U32 OffNextType;
} T_POLY_HEADER;

typedef struct
{
    U16 Type;
    U16 Coul;
    U16 P1;
    U16 P2;
} T_OBJ_LINE;

typedef struct
{
    U16 Type;
    U16 Coul;
    U16 P1;
    U16 Rayon;
} T_OBJ_SPHERE;

typedef struct
{
    U16 P1;
    U16 P2;
    U16 P3;
    U16 __padding;
    U16 Couleur;
    U16 Normale;
} STRUC_POLY3_LIGHT;

typedef struct
{
    U16 P1;
    U16 P2;
    U16 P3;
    U16 HandleText;
    U16 Couleur;
    U16 Normale;
    U16 U1;
    U16 V1;
    U16 U2;
    U16 V2;
    U16 U3;
    U16 V3;
} STRUC_POLY3_TEXTURE;

typedef struct
{
    U16 P1;
    U16 P2;
    U16 P3;
    U16 HandleEnv;
    U16 Couleur;
    U16 Normale;
    U16 Scale;
    U16 __padding;
} STRUC_POLY3_ENV;

typedef struct
{
    U16 P1;
    U16 P2;
    U16 P3;
    U16 P4;
    U16 Couleur;
    U16 Normale;
} STRUC_POLY4_LIGHT;

typedef struct
{
    U16 P1;
    U16 P2;
    U16 P3;
    U16 P4;
    U16 Couleur;
    U16 Normale;
    U16 U1;
    U16 V1;
    U16 U2;
    U16 V2;
    U16 U3;
    U16 V3;
    U16 U4;
    U16 V4;
    U16 HandleText;
    U16 __padding;
} STRUC_POLY4_TEXTURE;

typedef struct
{
    U16 P1;
    U16 P2;
    U16 P3;
    U16 P4;
    U16 Couleur;
    U16 Normale;
    U16 Scale;
    U16 HandleEnv;
} STRUC_POLY4_ENV;

static TYPE_VT32 RotateEnvNormal(const TYPE_VT16 *normal) {
    TYPE_VT32 rotated;

    RotatePointNoMMX(&TabMat[normal->Grp], normal->X, normal->Y, normal->Z);
    rotated.X = X0;
    rotated.Y = Y0;
    rotated.Z = Z0;

    return rotated;
}

static U32 BuildEnvMappedUv(const TYPE_VT32 *rotated, U16 scale) {
    const S32 scaleX = (S32)(scale & 0xFFu);
    const S32 scaleY = (S32)((U32)scale >> 8);
    const S32 mapU = ((S32)(U16)(rotated->X + 0x4000) * scaleX) >> 4;
    const U32 packedMapV = (((U32)((S32)(U16)(rotated->Y + 0x4000) * scaleY)) << 12) & 0xFFFF0000u;

    return (U32)mapU | packedMapV;
}

// U in the low half, V in the high half, written field by field so the halves
// land in the right fields on any byte order
static inline void SetMapUv(Struc_Point *point, U32 uv) {
    point->Pt_MapU = (U16)uv;
    point->Pt_MapV = (U16)(uv >> 16);
}

static void SetEnvMappedTriangleUvs(Struc_Point *points, const STRUC_POLY3_ENV *poly) {
    const TYPE_VT16 *normals = (TYPE_VT16 *)((U8 *)lBody + lBody->OffNormales);
    TYPE_VT32 rotated;

    rotated = RotateEnvNormal(&normals[poly->P1]);
    SetMapUv(&points[0], BuildEnvMappedUv(&rotated, poly->Scale));
    rotated = RotateEnvNormal(&normals[poly->P2]);
    SetMapUv(&points[1], BuildEnvMappedUv(&rotated, poly->Scale));
    rotated = RotateEnvNormal(&normals[poly->P3]);
    SetMapUv(&points[2], BuildEnvMappedUv(&rotated, poly->Scale));
    X0 = rotated.X;
    Y0 = rotated.Y;
    Z0 = rotated.Z;
}

static void SetEnvMappedQuadUvs(Struc_Point *points, const STRUC_POLY4_ENV *poly) {
    const TYPE_VT16 *normals = (TYPE_VT16 *)((U8 *)lBody + lBody->OffNormales);
    TYPE_VT32 rotated;

    rotated = RotateEnvNormal(&normals[poly->P1]);
    SetMapUv(&points[0], BuildEnvMappedUv(&rotated, poly->Scale));
    rotated = RotateEnvNormal(&normals[poly->P2]);
    SetMapUv(&points[1], BuildEnvMappedUv(&rotated, poly->Scale));
    rotated = RotateEnvNormal(&normals[poly->P3]);
    SetMapUv(&points[2], BuildEnvMappedUv(&rotated, poly->Scale));
    rotated = RotateEnvNormal(&normals[poly->P4]);
    SetMapUv(&points[3], BuildEnvMappedUv(&rotated, poly->Scale));
    X0 = rotated.X;
    Y0 = rotated.Y;
    Z0 = rotated.Z;
}

/* ZO feeds the GPU depth test as well as the SW Z-buffer fillers: the 3D
   pass opens it for body polys drawn into the offscreen target. */
void GetZO3(Struc_Point *dst, U16 index1, U16 index2, U16 index3) {
    if ((!Fill_Flag_ZBuffer && !Fill_Flag_3DPass) || TypeProj != TYPE_3D) {
        return;
    }

    U16 indices[3] = {index1, index2, index3};

    for (int i = 0; i < 3; i++) {
        U16 idx = indices[i];
        S32 Z = -Obj_ListRotatedPoints[idx].Z - PosZWr;
        dst[i].Pt_ZO = (Z * Fill_ZBuffer_Factor) >> 16;
    }
}

void GetZO4(Struc_Point *dst, U16 index1, U16 index2, U16 index3, U16 index4) {
    if ((!Fill_Flag_ZBuffer && !Fill_Flag_3DPass) || TypeProj != TYPE_3D) {
        return;
    }

    U16 indices[4] = {index1, index2, index3, index4};

    for (int i = 0; i < 4; i++) {
        U16 idx = indices[i];
        S32 Z = -Obj_ListRotatedPoints[idx].Z - PosZWr;
        dst[i].Pt_ZO = (Z * Fill_ZBuffer_Factor) >> 16;
    }
}

/* A decor's polygon with a corner nearer than the near clip (POLYGON/NEARCUT.H).
 * ProjectList marks such a corner -0x8000, -0x8000. */
S32 Obj_NearCut = FALSE;
static const U16 *CutPoly = NULL; // the corners of the one being drawn, or NULL

static inline S32 CornerGone(U16 p) {
    return Obj_ListProjectedPoints[p].X == -0x8000 && Obj_ListProjectedPoints[p].Y == -0x8000;
}

/* A sphere is not cut: it goes when its centre is nearer than the cut, where its
 * radius has no bound. */
static S32 SphereIsCut(U16 centre) {
    return Obj_NearCut && (CornerGone(centre) || -Obj_ListRotatedPoints[centre].Z - PosZWr < NearCut);
}

static S32 PolyIsCut(const U16 *corners, S32 n) {
    if (!Obj_NearCut)
        return FALSE;
    for (S32 i = 0; i < n; i++) {
        if (CornerGone(corners[i]))
            return TRUE;
    }
    return FALSE;
}

static void CutCorner(T_CUT_CORNER *c, U16 p) {
    memset(c, 0, sizeof(*c));
    c->X = PosXWr + Obj_ListRotatedPoints[p].X;
    c->Y = PosYWr + Obj_ListRotatedPoints[p].Y;
    c->Z = -PosZWr - Obj_ListRotatedPoints[p].Z;
    c->Placed = !CornerGone(p);
    c->XE = Obj_ListProjectedPoints[p].X;
    c->YE = Obj_ListProjectedPoints[p].Y;
}

static S32 CutPolyFaces(const U16 *corners) {
    T_CUT_CORNER c[3];
    for (S32 i = 0; i < 3; i++)
        CutCorner(&c[i], corners[i]);
    return NearCut_Faces(&c[0], &c[1], &c[2]);
}

/* Fill_Poly for the polygon routines below: a polygon that is cut takes the
 * texture, light and state they set, and its places from the corners. */
static S32 Body_Fill(S32 type, S32 colour, S32 n, Struc_Point *points) {
    if (CutPoly == NULL)
        return Fill_Poly(type, colour, n, points);

    T_CUT_CORNER c[4];
    for (S32 i = 0; i < n; i++) {
        CutCorner(&c[i], CutPoly[i]);
        c[i].U = points[i].Pt_MapU;
        c[i].V = points[i].Pt_MapV;
        c[i].Light = points[i].Pt_Light;
    }
    // Pt_W counts away from the eye here and towards it in the routines below
    return NearCut_Fill(type, colour, n, c, type >= POLY_TEXTURE_Z ? -W_NORM : 0, Fill_Poly);
}

/* A corner level with the eye has no W; only a polygon that is cut has one, and
 * Body_Fill works its own out. */
static inline S32 Body_W(S32 z) {
    return z != 0 ? W_NORM / z : 0;
}

// *************
// *** SOLID ***
// *************
S32 Triangle_Solid(U32 typePoly, void *poly) {
    STRUC_POLY3_LIGHT *poly3 = (STRUC_POLY3_LIGHT *)poly;
    GetZO3(ListFillPoly, poly3->P1, poly3->P2, poly3->P3);

    ListFillPoly[0].Pt_XE = Obj_ListProjectedPoints[poly3->P1].X;
    ListFillPoly[0].Pt_YE = Obj_ListProjectedPoints[poly3->P1].Y;
    ListFillPoly[1].Pt_XE = Obj_ListProjectedPoints[poly3->P2].X;
    ListFillPoly[1].Pt_YE = Obj_ListProjectedPoints[poly3->P2].Y;
    ListFillPoly[2].Pt_XE = Obj_ListProjectedPoints[poly3->P3].X;
    ListFillPoly[2].Pt_YE = Obj_ListProjectedPoints[poly3->P3].Y;

    return Body_Fill(typePoly >> 2, poly3->Couleur & 0xFF, 3, ListFillPoly);
}

S32 Quad_Solid(U32 typePoly, void *poly) {
    STRUC_POLY4_LIGHT *poly4 = (STRUC_POLY4_LIGHT *)poly;
    GetZO4(ListFillPoly, poly4->P1, poly4->P2, poly4->P3, poly4->P4);

    ListFillPoly[0].Pt_XE = Obj_ListProjectedPoints[poly4->P1].X;
    ListFillPoly[0].Pt_YE = Obj_ListProjectedPoints[poly4->P1].Y;
    ListFillPoly[1].Pt_XE = Obj_ListProjectedPoints[poly4->P2].X;
    ListFillPoly[1].Pt_YE = Obj_ListProjectedPoints[poly4->P2].Y;
    ListFillPoly[2].Pt_XE = Obj_ListProjectedPoints[poly4->P3].X;
    ListFillPoly[2].Pt_YE = Obj_ListProjectedPoints[poly4->P3].Y;
    ListFillPoly[3].Pt_XE = Obj_ListProjectedPoints[poly4->P4].X;
    ListFillPoly[3].Pt_YE = Obj_ListProjectedPoints[poly4->P4].Y;

    return Body_Fill(typePoly >> 2, poly4->Couleur & 0xFF, 4, ListFillPoly);
}

// ************
// *** FLAT ***
// ************
S32 Triangle_Flat(U32 typePoly, void *poly) {
    STRUC_POLY3_LIGHT *poly3 = (STRUC_POLY3_LIGHT *)poly;

    GetZO3(ListFillPoly, poly3->P1, poly3->P2, poly3->P3);

    ListFillPoly[0].Pt_XE = Obj_ListProjectedPoints[poly3->P1].X;
    ListFillPoly[0].Pt_YE = Obj_ListProjectedPoints[poly3->P1].Y;
    ListFillPoly[1].Pt_XE = Obj_ListProjectedPoints[poly3->P2].X;
    ListFillPoly[1].Pt_YE = Obj_ListProjectedPoints[poly3->P2].Y;
    ListFillPoly[2].Pt_XE = Obj_ListProjectedPoints[poly3->P3].X;
    ListFillPoly[2].Pt_YE = Obj_ListProjectedPoints[poly3->P3].Y;

    U16 normal = ListLights[poly3->Normale] >> 8;
    U8 color = (poly3->Couleur + normal) & 0xFF;

    return Body_Fill(1, color, 3, ListFillPoly);
}

S32 Quad_Flat(U32 typePoly, void *poly) {
    STRUC_POLY4_LIGHT *poly4 = (STRUC_POLY4_LIGHT *)poly;

    GetZO4(ListFillPoly, poly4->P1, poly4->P2, poly4->P3, poly4->P4);

    ListFillPoly[0].Pt_XE = Obj_ListProjectedPoints[poly4->P1].X;
    ListFillPoly[0].Pt_YE = Obj_ListProjectedPoints[poly4->P1].Y;
    ListFillPoly[1].Pt_XE = Obj_ListProjectedPoints[poly4->P2].X;
    ListFillPoly[1].Pt_YE = Obj_ListProjectedPoints[poly4->P2].Y;
    ListFillPoly[2].Pt_XE = Obj_ListProjectedPoints[poly4->P3].X;
    ListFillPoly[2].Pt_YE = Obj_ListProjectedPoints[poly4->P3].Y;
    ListFillPoly[3].Pt_XE = Obj_ListProjectedPoints[poly4->P4].X;
    ListFillPoly[3].Pt_YE = Obj_ListProjectedPoints[poly4->P4].Y;

    U16 normal = ListLights[poly4->Normale] >> 8;
    U8 color = (poly4->Couleur + normal) & 0xFF;

    return Body_Fill(1, color, 4, ListFillPoly);
}

// ***************
// *** GOURAUD ***
// ***************
S32 Triangle_Gouraud(U32 typePoly, void *poly) {
    STRUC_POLY3_LIGHT *poly3 = (STRUC_POLY3_LIGHT *)poly;

    GetZO3(ListFillPoly, poly3->P1, poly3->P2, poly3->P3);

    ListFillPoly[0].Pt_XE = Obj_ListProjectedPoints[poly3->P1].X;
    ListFillPoly[0].Pt_YE = Obj_ListProjectedPoints[poly3->P1].Y;
    ListFillPoly[0].Pt_Light = ListLights[poly3->P1];
    ListFillPoly[1].Pt_XE = Obj_ListProjectedPoints[poly3->P2].X;
    ListFillPoly[1].Pt_YE = Obj_ListProjectedPoints[poly3->P2].Y;
    ListFillPoly[1].Pt_Light = ListLights[poly3->P2];
    ListFillPoly[2].Pt_XE = Obj_ListProjectedPoints[poly3->P3].X;
    ListFillPoly[2].Pt_YE = Obj_ListProjectedPoints[poly3->P3].Y;
    ListFillPoly[2].Pt_Light = ListLights[poly3->P3];

    return Body_Fill(typePoly >> 2, poly3->Couleur, 3, ListFillPoly);
}

S32 Quad_Gouraud(U32 typePoly, void *poly) {
    STRUC_POLY4_LIGHT *poly4 = (STRUC_POLY4_LIGHT *)poly;
    GetZO4(ListFillPoly, poly4->P1, poly4->P2, poly4->P3, poly4->P4);

    ListFillPoly[0].Pt_XE = Obj_ListProjectedPoints[poly4->P1].X;
    ListFillPoly[0].Pt_YE = Obj_ListProjectedPoints[poly4->P1].Y;
    ListFillPoly[0].Pt_Light = ListLights[poly4->P1];
    ListFillPoly[1].Pt_XE = Obj_ListProjectedPoints[poly4->P2].X;
    ListFillPoly[1].Pt_YE = Obj_ListProjectedPoints[poly4->P2].Y;
    ListFillPoly[1].Pt_Light = ListLights[poly4->P2];
    ListFillPoly[2].Pt_XE = Obj_ListProjectedPoints[poly4->P3].X;
    ListFillPoly[2].Pt_YE = Obj_ListProjectedPoints[poly4->P3].Y;
    ListFillPoly[2].Pt_Light = ListLights[poly4->P3];
    ListFillPoly[3].Pt_XE = Obj_ListProjectedPoints[poly4->P4].X;
    ListFillPoly[3].Pt_YE = Obj_ListProjectedPoints[poly4->P4].Y;
    ListFillPoly[3].Pt_Light = ListLights[poly4->P4];

    return Body_Fill(typePoly >> 2, poly4->Couleur & 0xFF, 4, ListFillPoly);
}

// *********************
// *** TEXTURE SOLID ***
// *********************
S32 Triangle_Texture_Solid(U32 typePoly, void *poly) {
    STRUC_POLY3_TEXTURE *poly3 = (STRUC_POLY3_TEXTURE *)poly;
    GetZO3(ListFillPoly, poly3->P1, poly3->P2, poly3->P3);

    ListFillPoly[0].Pt_XE = Obj_ListProjectedPoints[poly3->P1].X;
    ListFillPoly[0].Pt_YE = Obj_ListProjectedPoints[poly3->P1].Y;
    ListFillPoly[0].Pt_MapU = poly3->U1;
    ListFillPoly[0].Pt_MapV = poly3->V1;
    ListFillPoly[1].Pt_XE = Obj_ListProjectedPoints[poly3->P2].X;
    ListFillPoly[1].Pt_YE = Obj_ListProjectedPoints[poly3->P2].Y;
    ListFillPoly[1].Pt_MapU = poly3->U2;
    ListFillPoly[1].Pt_MapV = poly3->V2;
    ListFillPoly[2].Pt_XE = Obj_ListProjectedPoints[poly3->P3].X;
    ListFillPoly[2].Pt_YE = Obj_ListProjectedPoints[poly3->P3].Y;
    ListFillPoly[2].Pt_MapU = poly3->U3;
    ListFillPoly[2].Pt_MapV = poly3->V3;

    U32 textureInfo = PtrTextures[poly3->HandleText];
    RepMask = textureInfo >> 16;
    PtrMap = ObjPtrMap + (textureInfo & 0xFFFF);

    return Body_Fill(typePoly >> 2, 0, 3, ListFillPoly);
}

S32 Quad_Texture_Solid(U32 typePoly, void *poly) {
    STRUC_POLY4_TEXTURE *poly4 = (STRUC_POLY4_TEXTURE *)poly;
    GetZO4(ListFillPoly, poly4->P1, poly4->P2, poly4->P3, poly4->P4);

    ListFillPoly[0].Pt_XE = Obj_ListProjectedPoints[poly4->P1].X;
    ListFillPoly[0].Pt_YE = Obj_ListProjectedPoints[poly4->P1].Y;
    ListFillPoly[0].Pt_MapU = poly4->U1;
    ListFillPoly[0].Pt_MapV = poly4->V1;
    ListFillPoly[1].Pt_XE = Obj_ListProjectedPoints[poly4->P2].X;
    ListFillPoly[1].Pt_YE = Obj_ListProjectedPoints[poly4->P2].Y;
    ListFillPoly[1].Pt_MapU = poly4->U2;
    ListFillPoly[1].Pt_MapV = poly4->V2;
    ListFillPoly[2].Pt_XE = Obj_ListProjectedPoints[poly4->P3].X;
    ListFillPoly[2].Pt_YE = Obj_ListProjectedPoints[poly4->P3].Y;
    ListFillPoly[2].Pt_MapU = poly4->U3;
    ListFillPoly[2].Pt_MapV = poly4->V3;
    ListFillPoly[3].Pt_XE = Obj_ListProjectedPoints[poly4->P4].X;
    ListFillPoly[3].Pt_YE = Obj_ListProjectedPoints[poly4->P4].Y;
    ListFillPoly[3].Pt_MapU = poly4->U4;
    ListFillPoly[3].Pt_MapV = poly4->V4;

    U32 textureInfo = PtrTextures[poly4->HandleText];
    RepMask = textureInfo >> 16;
    PtrMap = ObjPtrMap + (textureInfo & 0xFFFF);

    return Body_Fill(typePoly >> 2, 0, 4, ListFillPoly);
}

// ********************
// *** TEXTURE FLAT ***
// ********************
S32 Triangle_Texture_Flat(U32 typePoly, void *poly) {
    STRUC_POLY3_TEXTURE *poly3 = (STRUC_POLY3_TEXTURE *)poly;
    GetZO3(ListFillPoly, poly3->P1, poly3->P2, poly3->P3);

    ListFillPoly[0].Pt_XE = Obj_ListProjectedPoints[poly3->P1].X;
    ListFillPoly[0].Pt_YE = Obj_ListProjectedPoints[poly3->P1].Y;
    ListFillPoly[0].Pt_MapU = poly3->U1;
    ListFillPoly[0].Pt_MapV = poly3->V1;
    ListFillPoly[1].Pt_XE = Obj_ListProjectedPoints[poly3->P2].X;
    ListFillPoly[1].Pt_YE = Obj_ListProjectedPoints[poly3->P2].Y;
    ListFillPoly[1].Pt_MapU = poly3->U2;
    ListFillPoly[1].Pt_MapV = poly3->V2;
    ListFillPoly[2].Pt_XE = Obj_ListProjectedPoints[poly3->P3].X;
    ListFillPoly[2].Pt_YE = Obj_ListProjectedPoints[poly3->P3].Y;
    ListFillPoly[2].Pt_MapU = poly3->U3;
    ListFillPoly[2].Pt_MapV = poly3->V3;

    U32 textureInfo = PtrTextures[poly3->HandleText];
    RepMask = textureInfo >> 16;
    PtrMap = ObjPtrMap + (textureInfo & 0xFFFF);

    U16 normal = ListLights[poly3->Normale] >> 8;

    return Body_Fill(typePoly >> 2, normal, 3, ListFillPoly);
}

S32 Quad_Texture_Flat(U32 typePoly, void *poly) {
    STRUC_POLY4_TEXTURE *poly4 = (STRUC_POLY4_TEXTURE *)poly;
    GetZO4(ListFillPoly, poly4->P1, poly4->P2, poly4->P3, poly4->P4);

    ListFillPoly[0].Pt_XE = Obj_ListProjectedPoints[poly4->P1].X;
    ListFillPoly[0].Pt_YE = Obj_ListProjectedPoints[poly4->P1].Y;
    ListFillPoly[0].Pt_MapU = poly4->U1;
    ListFillPoly[0].Pt_MapV = poly4->V1;
    ListFillPoly[1].Pt_XE = Obj_ListProjectedPoints[poly4->P2].X;
    ListFillPoly[1].Pt_YE = Obj_ListProjectedPoints[poly4->P2].Y;
    ListFillPoly[1].Pt_MapU = poly4->U2;
    ListFillPoly[1].Pt_MapV = poly4->V2;
    ListFillPoly[2].Pt_XE = Obj_ListProjectedPoints[poly4->P3].X;
    ListFillPoly[2].Pt_YE = Obj_ListProjectedPoints[poly4->P3].Y;
    ListFillPoly[2].Pt_MapU = poly4->U3;
    ListFillPoly[2].Pt_MapV = poly4->V3;
    ListFillPoly[3].Pt_XE = Obj_ListProjectedPoints[poly4->P4].X;
    ListFillPoly[3].Pt_YE = Obj_ListProjectedPoints[poly4->P4].Y;
    ListFillPoly[3].Pt_MapU = poly4->U4;
    ListFillPoly[3].Pt_MapV = poly4->V4;

    U32 textureInfo = PtrTextures[poly4->HandleText];
    RepMask = textureInfo >> 16;
    PtrMap = ObjPtrMap + (textureInfo & 0xFFFF);

    U16 normal = ListLights[poly4->Normale] >> 8;

    return Body_Fill(typePoly >> 2, normal, 4, ListFillPoly);
}

// ***********************
// *** TEXTURE GOURAUD ***
// ***********************
S32 Triangle_Texture_Gouraud(U32 typePoly, void *poly) {
    STRUC_POLY3_TEXTURE *poly3 = (STRUC_POLY3_TEXTURE *)poly;
    GetZO3(ListFillPoly, poly3->P1, poly3->P2, poly3->P3);

    ListFillPoly[0].Pt_XE = Obj_ListProjectedPoints[poly3->P1].X;
    ListFillPoly[0].Pt_YE = Obj_ListProjectedPoints[poly3->P1].Y;
    ListFillPoly[0].Pt_MapU = poly3->U1;
    ListFillPoly[0].Pt_MapV = poly3->V1;
    ListFillPoly[0].Pt_Light = ListLights[poly3->P1];
    ListFillPoly[1].Pt_XE = Obj_ListProjectedPoints[poly3->P2].X;
    ListFillPoly[1].Pt_YE = Obj_ListProjectedPoints[poly3->P2].Y;
    ListFillPoly[1].Pt_MapU = poly3->U2;
    ListFillPoly[1].Pt_MapV = poly3->V2;
    ListFillPoly[1].Pt_Light = ListLights[poly3->P2];
    ListFillPoly[2].Pt_XE = Obj_ListProjectedPoints[poly3->P3].X;
    ListFillPoly[2].Pt_YE = Obj_ListProjectedPoints[poly3->P3].Y;
    ListFillPoly[2].Pt_MapU = poly3->U3;
    ListFillPoly[2].Pt_MapV = poly3->V3;
    ListFillPoly[2].Pt_Light = ListLights[poly3->P3];

    U32 textureInfo = PtrTextures[poly3->HandleText];
    RepMask = textureInfo >> 16;
    PtrMap = ObjPtrMap + (textureInfo & 0xFFFF);

    return Body_Fill(typePoly >> 2, ListLights[poly3->P3], 3, ListFillPoly);
}

// Verified
S32 Quad_Texture_Gouraud(U32 typePoly, void *poly) {
    STRUC_POLY4_TEXTURE *poly4 = (STRUC_POLY4_TEXTURE *)poly;
    GetZO4(ListFillPoly, poly4->P1, poly4->P2, poly4->P3, poly4->P4);

    ListFillPoly[0].Pt_XE = Obj_ListProjectedPoints[poly4->P1].X;
    ListFillPoly[0].Pt_YE = Obj_ListProjectedPoints[poly4->P1].Y;
    ListFillPoly[0].Pt_MapU = poly4->U1;
    ListFillPoly[0].Pt_MapV = poly4->V1;
    ListFillPoly[0].Pt_Light = ListLights[poly4->P1];
    ListFillPoly[1].Pt_XE = Obj_ListProjectedPoints[poly4->P2].X;
    ListFillPoly[1].Pt_YE = Obj_ListProjectedPoints[poly4->P2].Y;
    ListFillPoly[1].Pt_MapU = poly4->U2;
    ListFillPoly[1].Pt_MapV = poly4->V2;
    ListFillPoly[1].Pt_Light = ListLights[poly4->P2];
    ListFillPoly[2].Pt_XE = Obj_ListProjectedPoints[poly4->P3].X;
    ListFillPoly[2].Pt_YE = Obj_ListProjectedPoints[poly4->P3].Y;
    ListFillPoly[2].Pt_MapU = poly4->U3;
    ListFillPoly[2].Pt_MapV = poly4->V3;
    ListFillPoly[2].Pt_Light = ListLights[poly4->P3];
    ListFillPoly[3].Pt_XE = Obj_ListProjectedPoints[poly4->P4].X;
    ListFillPoly[3].Pt_YE = Obj_ListProjectedPoints[poly4->P4].Y;
    ListFillPoly[3].Pt_MapU = poly4->U4;
    ListFillPoly[3].Pt_MapV = poly4->V4;
    ListFillPoly[3].Pt_Light = ListLights[poly4->P4];

    U32 textureInfo = PtrTextures[poly4->HandleText];
    RepMask = textureInfo >> 16;
    PtrMap = ObjPtrMap + (textureInfo & 0xFFFF);

    return Body_Fill(typePoly >> 2, RepMask, 4, ListFillPoly);
}

// ***********************
// *** TEXTURE Z SOLID ***
// ***********************
S32 Triangle_TextureZ_Solid(U32 typePoly, void *poly) {
    STRUC_POLY3_TEXTURE *poly3 = (STRUC_POLY3_TEXTURE *)poly;

    // Extract polygon type and vertex indices
    typePoly >>= 2;
    U16 p1 = poly3->P1;
    U16 p2 = poly3->P2;
    U16 p3 = poly3->P3;

    // Setup Z-buffer information for the 3 vertices
    GetZO3(ListFillPoly, p1, p2, p3);

    // Set screen coordinates for all 3 vertices
    ListFillPoly[0].Pt_XE = Obj_ListProjectedPoints[p1].X;
    ListFillPoly[0].Pt_YE = Obj_ListProjectedPoints[p1].Y;
    ListFillPoly[1].Pt_XE = Obj_ListProjectedPoints[p2].X;
    ListFillPoly[1].Pt_YE = Obj_ListProjectedPoints[p2].Y;
    ListFillPoly[2].Pt_XE = Obj_ListProjectedPoints[p3].X;
    ListFillPoly[2].Pt_YE = Obj_ListProjectedPoints[p3].Y;

    // Setup texture info
    U32 textureInfo = PtrTextures[poly3->HandleText];
    RepMask = textureInfo >> 16;
    PtrMap = ObjPtrMap + (textureInfo & 0xFFFF);

    // Set texture coordinates (U,V) for all 3 vertices
    ListFillPoly[0].Pt_MapU = poly3->U1;
    ListFillPoly[0].Pt_MapV = poly3->V1;
    ListFillPoly[1].Pt_MapU = poly3->U2;
    ListFillPoly[1].Pt_MapV = poly3->V2;
    ListFillPoly[2].Pt_MapU = poly3->U3;
    ListFillPoly[2].Pt_MapV = poly3->V3;

    // Calculate perspective correction values (W) for each vertex
    // W = W_NORM / (Z + PosZWr) where Z is the rotated Z coordinate
    S32 z1 = Obj_ListRotatedPoints[p1].Z;
    S32 z2 = Obj_ListRotatedPoints[p2].Z;
    S32 z3 = Obj_ListRotatedPoints[p3].Z;

    // Sign extend Z values from 16-bit to 32-bit
    z1 = (S16)z1;
    z2 = (S16)z2;
    z3 = (S16)z3;

    // Add world Z position offset
    z1 += PosZWr;
    z2 += PosZWr;
    z3 += PosZWr;

    // Calculate perspective correction factors
    ListFillPoly[0].Pt_W = Body_W(z1);
    ListFillPoly[1].Pt_W = Body_W(z2);
    ListFillPoly[2].Pt_W = Body_W(z3);

    // Call polygon fill function with perspective-corrected texture mapping
    return Body_Fill(typePoly, 0, 3, ListFillPoly);
}

S32 Quad_TextureZ_Solid(U32 typePoly, void *poly) {
    STRUC_POLY4_TEXTURE *poly4 = (STRUC_POLY4_TEXTURE *)poly;
    GetZO4(ListFillPoly, poly4->P1, poly4->P2, poly4->P3, poly4->P4);

    ListFillPoly[0].Pt_XE = Obj_ListProjectedPoints[poly4->P1].X;
    ListFillPoly[0].Pt_YE = Obj_ListProjectedPoints[poly4->P1].Y;
    ListFillPoly[0].Pt_MapU = poly4->U1;
    ListFillPoly[0].Pt_MapV = poly4->V1;
    ListFillPoly[1].Pt_XE = Obj_ListProjectedPoints[poly4->P2].X;
    ListFillPoly[1].Pt_YE = Obj_ListProjectedPoints[poly4->P2].Y;
    ListFillPoly[1].Pt_MapU = poly4->U2;
    ListFillPoly[1].Pt_MapV = poly4->V2;
    ListFillPoly[2].Pt_XE = Obj_ListProjectedPoints[poly4->P3].X;
    ListFillPoly[2].Pt_YE = Obj_ListProjectedPoints[poly4->P3].Y;
    ListFillPoly[2].Pt_MapU = poly4->U3;
    ListFillPoly[2].Pt_MapV = poly4->V3;
    ListFillPoly[3].Pt_XE = Obj_ListProjectedPoints[poly4->P4].X;
    ListFillPoly[3].Pt_YE = Obj_ListProjectedPoints[poly4->P4].Y;
    ListFillPoly[3].Pt_MapU = poly4->U4;
    ListFillPoly[3].Pt_MapV = poly4->V4;

    U32 textureInfo = PtrTextures[poly4->HandleText];
    RepMask = textureInfo >> 16;
    PtrMap = ObjPtrMap + (textureInfo & 0xFFFF);

    ListFillPoly[0].Pt_W = Body_W(Obj_ListRotatedPoints[poly4->P1].Z + PosZWr);
    ListFillPoly[1].Pt_W = Body_W(Obj_ListRotatedPoints[poly4->P2].Z + PosZWr);
    ListFillPoly[2].Pt_W = Body_W(Obj_ListRotatedPoints[poly4->P3].Z + PosZWr);
    ListFillPoly[3].Pt_W = Body_W(Obj_ListRotatedPoints[poly4->P4].Z + PosZWr);

    return Body_Fill(typePoly >> 2, 0, 4, ListFillPoly);
}

// **********************
// *** TEXTURE Z FLAT ***
// **********************
// Verified against original, but not tested
S32 Triangle_TextureZ_Flat(U32 typePoly, void *poly) {
    STRUC_POLY3_TEXTURE *poly3 = (STRUC_POLY3_TEXTURE *)poly;
    GetZO3(ListFillPoly, poly3->P1, poly3->P2, poly3->P3);

    U16 intensity = ListLights[poly3->Normale] >> 8;

    ListFillPoly[0].Pt_XE = Obj_ListProjectedPoints[poly3->P1].X;
    ListFillPoly[0].Pt_YE = Obj_ListProjectedPoints[poly3->P1].Y;
    ListFillPoly[0].Pt_MapU = poly3->U1;
    ListFillPoly[0].Pt_MapV = poly3->V1;
    ListFillPoly[1].Pt_XE = Obj_ListProjectedPoints[poly3->P2].X;
    ListFillPoly[1].Pt_YE = Obj_ListProjectedPoints[poly3->P2].Y;
    ListFillPoly[1].Pt_MapU = poly3->U2;
    ListFillPoly[1].Pt_MapV = poly3->V2;
    ListFillPoly[2].Pt_XE = Obj_ListProjectedPoints[poly3->P3].X;
    ListFillPoly[2].Pt_YE = Obj_ListProjectedPoints[poly3->P3].Y;
    ListFillPoly[2].Pt_MapU = poly3->U3;
    ListFillPoly[2].Pt_MapV = poly3->V3;

    U32 textureInfo = PtrTextures[poly3->HandleText];
    RepMask = textureInfo >> 16;
    PtrMap = ObjPtrMap + (textureInfo & 0xFFFF);

    ListFillPoly[0].Pt_W = Body_W(Obj_ListRotatedPoints[poly3->P1].Z + PosZWr);
    ListFillPoly[1].Pt_W = Body_W(Obj_ListRotatedPoints[poly3->P2].Z + PosZWr);
    ListFillPoly[2].Pt_W = Body_W(Obj_ListRotatedPoints[poly3->P3].Z + PosZWr);

    return Body_Fill(typePoly >> 2, intensity, 3, ListFillPoly);
}

S32 Quad_TextureZ_Flat(U32 typePoly, void *poly) {
    STRUC_POLY4_TEXTURE *poly4 = (STRUC_POLY4_TEXTURE *)poly;
    GetZO4(ListFillPoly, poly4->P1, poly4->P2, poly4->P3, poly4->P4);

    U16 intensity = ListLights[poly4->Normale] >> 8;

    ListFillPoly[0].Pt_XE = Obj_ListProjectedPoints[poly4->P1].X;
    ListFillPoly[0].Pt_YE = Obj_ListProjectedPoints[poly4->P1].Y;
    ListFillPoly[0].Pt_MapU = poly4->U1;
    ListFillPoly[0].Pt_MapV = poly4->V1;
    ListFillPoly[1].Pt_XE = Obj_ListProjectedPoints[poly4->P2].X;
    ListFillPoly[1].Pt_YE = Obj_ListProjectedPoints[poly4->P2].Y;
    ListFillPoly[1].Pt_MapU = poly4->U2;
    ListFillPoly[1].Pt_MapV = poly4->V2;
    ListFillPoly[2].Pt_XE = Obj_ListProjectedPoints[poly4->P3].X;
    ListFillPoly[2].Pt_YE = Obj_ListProjectedPoints[poly4->P3].Y;
    ListFillPoly[2].Pt_MapU = poly4->U3;
    ListFillPoly[2].Pt_MapV = poly4->V3;
    ListFillPoly[3].Pt_XE = Obj_ListProjectedPoints[poly4->P4].X;
    ListFillPoly[3].Pt_YE = Obj_ListProjectedPoints[poly4->P4].Y;
    ListFillPoly[3].Pt_MapU = poly4->U4;
    ListFillPoly[3].Pt_MapV = poly4->V4;

    U32 textureInfo = PtrTextures[poly4->HandleText];
    RepMask = textureInfo >> 16;
    PtrMap = ObjPtrMap + (textureInfo & 0xFFFF);

    ListFillPoly[0].Pt_W = Body_W(Obj_ListRotatedPoints[poly4->P1].Z + PosZWr);
    ListFillPoly[1].Pt_W = Body_W(Obj_ListRotatedPoints[poly4->P2].Z + PosZWr);
    ListFillPoly[2].Pt_W = Body_W(Obj_ListRotatedPoints[poly4->P3].Z + PosZWr);
    ListFillPoly[3].Pt_W = Body_W(Obj_ListRotatedPoints[poly4->P4].Z + PosZWr);

    return Body_Fill(typePoly >> 2, intensity, 4, ListFillPoly);
}

// *************************
// *** TEXTURE Z GOURAUD ***
// *************************
// Converted from ASM - Textured triangle rendering with Z-buffer and Gouraud shading
S32 Triangle_TextureZ_Gouraud(U32 typePoly, void *poly) {
    STRUC_POLY3_TEXTURE *poly3 = (STRUC_POLY3_TEXTURE *)poly;

    // Extract point indices from the polygon structure
    U16 p1 = poly3->P1;
    U16 p2 = poly3->P2;
    U16 p3 = poly3->P3;

    // Setup Z-buffer for the triangle
    GetZO3(ListFillPoly, p1, p2, p3);

    // Set per-vertex lighting values from ListLights array (Gouraud shading)
    // This creates smooth lighting interpolation across the triangle surface
    ListFillPoly[0].Pt_Light = ListLights[p1];
    ListFillPoly[0].Pt_XE = Obj_ListProjectedPoints[p1].X;
    ListFillPoly[0].Pt_YE = Obj_ListProjectedPoints[p1].Y;

    ListFillPoly[1].Pt_Light = ListLights[p2];
    ListFillPoly[1].Pt_XE = Obj_ListProjectedPoints[p2].X;
    ListFillPoly[1].Pt_YE = Obj_ListProjectedPoints[p2].Y;

    ListFillPoly[2].Pt_Light = ListLights[p3];
    ListFillPoly[2].Pt_XE = Obj_ListProjectedPoints[p3].X;
    ListFillPoly[2].Pt_YE = Obj_ListProjectedPoints[p3].Y;

    // Setup texture mapping data
    U32 textureIndex = poly3->HandleText & 0xFFFF;
    U32 textureInfo = PtrTextures[textureIndex];
    RepMask = textureInfo >> 16;                 // Texture repeat mask
    PtrMap = ObjPtrMap + (textureInfo & 0xFFFF); // Texture data pointer

    // Set texture coordinates for each vertex
    ListFillPoly[0].Pt_MapU = poly3->U1;
    ListFillPoly[0].Pt_MapV = poly3->V1;
    ListFillPoly[1].Pt_MapU = poly3->U2;
    ListFillPoly[1].Pt_MapV = poly3->V2;
    ListFillPoly[2].Pt_MapU = poly3->U3;
    ListFillPoly[2].Pt_MapV = poly3->V3;

    // Calculate perspective correct W values (1/Z) for each vertex
    // This ensures proper perspective correction during texture mapping
    S32 z1 = Obj_ListRotatedPoints[p1].Z + PosZWr;
    S32 z2 = Obj_ListRotatedPoints[p2].Z + PosZWr;
    S32 z3 = Obj_ListRotatedPoints[p3].Z + PosZWr;

    ListFillPoly[0].Pt_W = Body_W(z1);
    ListFillPoly[1].Pt_W = Body_W(z2);
    ListFillPoly[2].Pt_W = Body_W(z3);

    return Body_Fill(typePoly >> 2, 0, 3, ListFillPoly);
}

S32 Quad_TextureZ_Gouraud(U32 typePoly, void *poly) {
    STRUC_POLY4_TEXTURE *poly4 = (STRUC_POLY4_TEXTURE *)poly;

    // Extract point indices from the polygon structure
    U16 p1 = poly4->P1;
    U16 p2 = poly4->P2;
    U16 p3 = poly4->P3;
    U16 p4 = poly4->P4;

    // Setup Z-buffer for the quad
    GetZO4(ListFillPoly, p1, p2, p3, p4);

    // Set per-vertex lighting values from ListLights array (Gouraud shading)
    ListFillPoly[0].Pt_Light = ListLights[p1];
    ListFillPoly[1].Pt_Light = ListLights[p2];
    ListFillPoly[2].Pt_Light = ListLights[p3];
    ListFillPoly[3].Pt_Light = ListLights[p4];

    // Set screen coordinates
    ListFillPoly[0].Pt_XE = Obj_ListProjectedPoints[p1].X;
    ListFillPoly[0].Pt_YE = Obj_ListProjectedPoints[p1].Y;
    ListFillPoly[1].Pt_XE = Obj_ListProjectedPoints[p2].X;
    ListFillPoly[1].Pt_YE = Obj_ListProjectedPoints[p2].Y;
    ListFillPoly[2].Pt_XE = Obj_ListProjectedPoints[p3].X;
    ListFillPoly[2].Pt_YE = Obj_ListProjectedPoints[p3].Y;
    ListFillPoly[3].Pt_XE = Obj_ListProjectedPoints[p4].X;
    ListFillPoly[3].Pt_YE = Obj_ListProjectedPoints[p4].Y;

    // Setup texture mapping data
    U32 textureInfo = PtrTextures[poly4->HandleText];
    RepMask = textureInfo >> 16;
    PtrMap = ObjPtrMap + (textureInfo & 0xFFFF);

    // Set texture coordinates for each vertex
    ListFillPoly[0].Pt_MapU = poly4->U1;
    ListFillPoly[0].Pt_MapV = poly4->V1;
    ListFillPoly[1].Pt_MapU = poly4->U2;
    ListFillPoly[1].Pt_MapV = poly4->V2;
    ListFillPoly[2].Pt_MapU = poly4->U3;
    ListFillPoly[2].Pt_MapV = poly4->V3;
    ListFillPoly[3].Pt_MapU = poly4->U4;
    ListFillPoly[3].Pt_MapV = poly4->V4;

    // Calculate perspective correct W values (1/Z) for each vertex
    ListFillPoly[0].Pt_W = Body_W(Obj_ListRotatedPoints[p1].Z + PosZWr);
    ListFillPoly[1].Pt_W = Body_W(Obj_ListRotatedPoints[p2].Z + PosZWr);
    ListFillPoly[2].Pt_W = Body_W(Obj_ListRotatedPoints[p3].Z + PosZWr);
    ListFillPoly[3].Pt_W = Body_W(Obj_ListRotatedPoints[p4].Z + PosZWr);

    return Body_Fill(typePoly >> 2, 0, 4, ListFillPoly);
}

// *************************
// *** TEXTURE ENV SOLID ***
// *************************
S32 Triangle_EnvTexture_Solid(U32 typePoly, void *poly) {
    STRUC_POLY3_ENV *poly3 = (STRUC_POLY3_ENV *)poly;
    GetZO3(ListFillPoly, poly3->P1, poly3->P2, poly3->P3);

    ListFillPoly[0].Pt_XE = Obj_ListProjectedPoints[poly3->P1].X;
    ListFillPoly[0].Pt_YE = Obj_ListProjectedPoints[poly3->P1].Y;
    ListFillPoly[1].Pt_XE = Obj_ListProjectedPoints[poly3->P2].X;
    ListFillPoly[1].Pt_YE = Obj_ListProjectedPoints[poly3->P2].Y;
    ListFillPoly[2].Pt_XE = Obj_ListProjectedPoints[poly3->P3].X;
    ListFillPoly[2].Pt_YE = Obj_ListProjectedPoints[poly3->P3].Y;

    // Environment mapping uses surface normals for texture coordinates
    U32 envInfo = PtrTextures[poly3->HandleEnv];
    RepMask = envInfo >> 16;
    PtrMap = ObjPtrMap + (envInfo & 0xFFFF);

    SetEnvMappedTriangleUvs(ListFillPoly, poly3);

    return Body_Fill(typePoly >> 2, poly3->Couleur & 0xFF, 3, ListFillPoly);
}

S32 Quad_EnvTexture_Solid(U32 typePoly, void *poly) {
    STRUC_POLY4_ENV *poly4 = (STRUC_POLY4_ENV *)poly;
    GetZO4(ListFillPoly, poly4->P1, poly4->P2, poly4->P3, poly4->P4);

    ListFillPoly[0].Pt_XE = Obj_ListProjectedPoints[poly4->P1].X;
    ListFillPoly[0].Pt_YE = Obj_ListProjectedPoints[poly4->P1].Y;
    ListFillPoly[1].Pt_XE = Obj_ListProjectedPoints[poly4->P2].X;
    ListFillPoly[1].Pt_YE = Obj_ListProjectedPoints[poly4->P2].Y;
    ListFillPoly[2].Pt_XE = Obj_ListProjectedPoints[poly4->P3].X;
    ListFillPoly[2].Pt_YE = Obj_ListProjectedPoints[poly4->P3].Y;
    ListFillPoly[3].Pt_XE = Obj_ListProjectedPoints[poly4->P4].X;
    ListFillPoly[3].Pt_YE = Obj_ListProjectedPoints[poly4->P4].Y;

    U32 envInfo = PtrTextures[poly4->HandleEnv];
    RepMask = envInfo >> 16;
    PtrMap = ObjPtrMap + (envInfo & 0xFFFF);

    SetEnvMappedQuadUvs(ListFillPoly, poly4);

    return Body_Fill(typePoly >> 2, poly4->Couleur & 0xFF, 4, ListFillPoly);
}

// ************************
// *** TEXTURE ENV FLAT ***
// ************************
S32 Triangle_EnvTexture_Flat(U32 typePoly, void *poly) {
    STRUC_POLY3_ENV *poly3 = (STRUC_POLY3_ENV *)poly;
    GetZO3(ListFillPoly, poly3->P1, poly3->P2, poly3->P3);

    U16 intensity = ListLights[poly3->Normale] >> 8;

    ListFillPoly[0].Pt_XE = Obj_ListProjectedPoints[poly3->P1].X;
    ListFillPoly[0].Pt_YE = Obj_ListProjectedPoints[poly3->P1].Y;
    ListFillPoly[1].Pt_XE = Obj_ListProjectedPoints[poly3->P2].X;
    ListFillPoly[1].Pt_YE = Obj_ListProjectedPoints[poly3->P2].Y;
    ListFillPoly[2].Pt_XE = Obj_ListProjectedPoints[poly3->P3].X;
    ListFillPoly[2].Pt_YE = Obj_ListProjectedPoints[poly3->P3].Y;

    U32 envInfo = PtrTextures[poly3->HandleEnv];
    RepMask = envInfo >> 16;
    PtrMap = ObjPtrMap + (envInfo & 0xFFFF);

    SetEnvMappedTriangleUvs(ListFillPoly, poly3);

    return Body_Fill(typePoly >> 2, intensity, 3, ListFillPoly);
}

S32 Quad_EnvTexture_Flat(U32 typePoly, void *poly) {
    STRUC_POLY4_ENV *poly4 = (STRUC_POLY4_ENV *)poly;
    GetZO4(ListFillPoly, poly4->P1, poly4->P2, poly4->P3, poly4->P4);

    U16 intensity = ListLights[poly4->Normale] >> 8;

    ListFillPoly[0].Pt_XE = Obj_ListProjectedPoints[poly4->P1].X;
    ListFillPoly[0].Pt_YE = Obj_ListProjectedPoints[poly4->P1].Y;
    ListFillPoly[1].Pt_XE = Obj_ListProjectedPoints[poly4->P2].X;
    ListFillPoly[1].Pt_YE = Obj_ListProjectedPoints[poly4->P2].Y;
    ListFillPoly[2].Pt_XE = Obj_ListProjectedPoints[poly4->P3].X;
    ListFillPoly[2].Pt_YE = Obj_ListProjectedPoints[poly4->P3].Y;
    ListFillPoly[3].Pt_XE = Obj_ListProjectedPoints[poly4->P4].X;
    ListFillPoly[3].Pt_YE = Obj_ListProjectedPoints[poly4->P4].Y;

    U32 envInfo = PtrTextures[poly4->HandleEnv];
    RepMask = envInfo >> 16;
    PtrMap = ObjPtrMap + (envInfo & 0xFFFF);

    SetEnvMappedQuadUvs(ListFillPoly, poly4);

    return Body_Fill(typePoly >> 2, intensity, 4, ListFillPoly);
}

// ***************************
// *** TEXTURE ENV GOURAUD ***
// ***************************
S32 Triangle_EnvTexture_Gouraud(U32 typePoly, void *poly) {
    STRUC_POLY3_ENV *poly3 = (STRUC_POLY3_ENV *)poly;
    GetZO3(ListFillPoly, poly3->P1, poly3->P2, poly3->P3);

    // Set per-vertex lighting values (Gouraud shading)
    ListFillPoly[0].Pt_Light = ListLights[poly3->P1];
    ListFillPoly[1].Pt_Light = ListLights[poly3->P2];
    ListFillPoly[2].Pt_Light = ListLights[poly3->P3];

    ListFillPoly[0].Pt_XE = Obj_ListProjectedPoints[poly3->P1].X;
    ListFillPoly[0].Pt_YE = Obj_ListProjectedPoints[poly3->P1].Y;
    ListFillPoly[1].Pt_XE = Obj_ListProjectedPoints[poly3->P2].X;
    ListFillPoly[1].Pt_YE = Obj_ListProjectedPoints[poly3->P2].Y;
    ListFillPoly[2].Pt_XE = Obj_ListProjectedPoints[poly3->P3].X;
    ListFillPoly[2].Pt_YE = Obj_ListProjectedPoints[poly3->P3].Y;

    U32 envInfo = PtrTextures[poly3->HandleEnv];
    RepMask = envInfo >> 16;
    PtrMap = ObjPtrMap + (envInfo & 0xFFFF);

    SetEnvMappedTriangleUvs(ListFillPoly, poly3);

    return Body_Fill(typePoly >> 2, 0, 3, ListFillPoly);
}

S32 Quad_EnvTexture_Gouraud(U32 typePoly, void *poly) {
    STRUC_POLY4_ENV *poly4 = (STRUC_POLY4_ENV *)poly;
    GetZO4(ListFillPoly, poly4->P1, poly4->P2, poly4->P3, poly4->P4);

    // Set per-vertex lighting values (Gouraud shading)
    ListFillPoly[0].Pt_Light = ListLights[poly4->P1];
    ListFillPoly[1].Pt_Light = ListLights[poly4->P2];
    ListFillPoly[2].Pt_Light = ListLights[poly4->P3];
    ListFillPoly[3].Pt_Light = ListLights[poly4->P4];

    ListFillPoly[0].Pt_XE = Obj_ListProjectedPoints[poly4->P1].X;
    ListFillPoly[0].Pt_YE = Obj_ListProjectedPoints[poly4->P1].Y;
    ListFillPoly[1].Pt_XE = Obj_ListProjectedPoints[poly4->P2].X;
    ListFillPoly[1].Pt_YE = Obj_ListProjectedPoints[poly4->P2].Y;
    ListFillPoly[2].Pt_XE = Obj_ListProjectedPoints[poly4->P3].X;
    ListFillPoly[2].Pt_YE = Obj_ListProjectedPoints[poly4->P3].Y;
    ListFillPoly[3].Pt_XE = Obj_ListProjectedPoints[poly4->P4].X;
    ListFillPoly[3].Pt_YE = Obj_ListProjectedPoints[poly4->P4].Y;

    U32 envInfo = PtrTextures[poly4->HandleEnv];
    RepMask = envInfo >> 16;
    PtrMap = ObjPtrMap + (envInfo & 0xFFFF);

    SetEnvMappedQuadUvs(ListFillPoly, poly4);

    return Body_Fill(typePoly >> 2, 0, 4, ListFillPoly);
}

// ************
// *** LINE ***
// ************
// ***********************************
// *** SPHERES AND LINES ON THE GPU ***
// ***********************************
// A GPU renderer draws a body's polygons into its own picture. Drawn in
// software, the body's spheres and lines would land in the Log, which is laid
// over the whole GPU picture, so nothing in front of them could hide them: a
// planter's soil over its flowers, a necklace through the body in front. Each
// goes to the GPU as a flat polygon in its own place in the body's sorted list
// (Fill_Poly_GpuOnly). Without a GPU, or one that declines it, the software
// draws it as it always did.

// The depth a sphere's or line's polygon carries: the Z-buffered decors' and
// the 3D pass's bodies' have one (GetZO3/GetZO4 give their polygons theirs).
static inline S32 GpuPartHasDepth(void) {
    return (Fill_Flag_ZBuffer || Fill_Flag_3DPass) && TypeProj == TYPE_3D;
}

// A body of the 3D pass is hidden behind a decor by its box in software,
// never part by part: a part reaching into a wall behind the body stays
// drawn while the body stands before the wall. On the GPU its spheres and
// lines are tested at the nearest its body reaches. EntityCreation sets it
// for the body being drawn.
static S32 BodyNearZ = 0x7FFFFFFF;

static U16 GpuPartDepth(S32 z) {
    if (!Fill_Flag_ZBuffer && z > BodyNearZ)
        z = BodyNearZ;
    const S64 depth = ((S64)z * Fill_ZBuffer_Factor) >> 16;
    return (U16)(depth < 0 ? 0 : depth > 0xFFFF ? 0xFFFF
                                                : depth);
}

// The disc Fill_Sphere fills, spans [cx - r, cx + r) on rows cy - r to
// cy + r, as a polygon of 8 to 32 corners by its size.
static S32 SphereOnGpu(S32 type, S32 colour, S32 cx, S32 cy, S32 radius, U16 zo) {
    if (!Fill_Poly_HasHook()) /* software: build nothing, Fill_Sphere draws it */
        return FALSE;
    if (radius <= 0 || radius > 8192 || cx < -16384 || cx > 16384 || cy < -16384 || cy > 16384)
        return FALSE;
    Struc_Point pts[32];
    const S32 n = radius < 4 ? 8 : radius < 16 ? 16
                               : radius < 64   ? 24
                                               : 32;
    memset(pts, 0, sizeof(pts));
    for (S32 i = 0; i < n; i++) {
        const double a = 6.283185307179586 * (double)i / (double)n;
        pts[i].Pt_XE = (S16)(cx + (S32)floor((double)radius * cos(a) + 0.5));
        pts[i].Pt_YE = (S16)(cy + (S32)floor((double)radius * sin(a) + 0.5));
        pts[i].Pt_ZO = zo;
    }
    // Type 2 is the transparent sphere, a transparent polygon's blend; any
    // other is a flat colour.
    return Fill_Poly_GpuOnly(type == 2 ? 2 : 1, colour, n, pts);
}

// One pixel thick, as Line_A draws it: a quad along the line, a pixel across
// its minor axis, its last pixel included.
static S32 LineOnGpu(S32 x0, S32 y0, S32 x1, S32 y1, S32 colour, U16 z0, U16 z1) {
    if (!Fill_Poly_HasHook())
        return FALSE;
    if (x0 < -16384 || x0 > 16384 || y0 < -16384 || y0 > 16384 || x1 < -16384 || x1 > 16384 || y1 < -16384 ||
        y1 > 16384)
        return FALSE;
    Struc_Point pts[4];
    memset(pts, 0, sizeof(pts));
    const S32 dx = x1 > x0 ? x1 - x0 : x0 - x1;
    const S32 dy = y1 > y0 ? y1 - y0 : y0 - y1;
    if ((dx >= dy && x1 < x0) || (dx < dy && y1 < y0)) {
        S32 t = x0;
        x0 = x1;
        x1 = t;
        t = y0;
        y0 = y1;
        y1 = t;
        const U16 tz = z0;
        z0 = z1;
        z1 = tz;
    }
    const S32 acrossX = dx >= dy ? 0 : 1;
    const S32 acrossY = dx >= dy ? 1 : 0;
    if (dx >= dy)
        x1 += 1;
    else
        y1 += 1;
    pts[0].Pt_XE = (S16)x0;
    pts[0].Pt_YE = (S16)y0;
    pts[0].Pt_ZO = z0;
    pts[1].Pt_XE = (S16)x1;
    pts[1].Pt_YE = (S16)y1;
    pts[1].Pt_ZO = z1;
    pts[2].Pt_XE = (S16)(x1 + acrossX);
    pts[2].Pt_YE = (S16)(y1 + acrossY);
    pts[2].Pt_ZO = z1;
    pts[3].Pt_XE = (S16)(x0 + acrossX);
    pts[3].Pt_YE = (S16)(y0 + acrossY);
    pts[3].Pt_ZO = z0;
    return Fill_Poly_GpuOnly(1, colour, 4, pts);
}

S32 Line(U32 typePoly, void *poly) {
    T_OBJ_LINE *line = (T_OBJ_LINE *)poly;

    TYPE_PT p1 = Obj_ListProjectedPoints[line->P1];
    TYPE_PT p2 = Obj_ListProjectedPoints[line->P2];

    S32 z1 = 0;
    S32 z2 = 0;

    if (Fill_Flag_ZBuffer && TypeProj == TYPE_3D) {
        T_OBJ_POINT rotatedP1 = Obj_ListRotatedPoints[line->P1];
        T_OBJ_POINT rotatedP2 = Obj_ListRotatedPoints[line->P2];

        // z1/z2 are the z-buffer depths of P1/P2 (matches AFF_OBJ.ASM: esi<-P1,
        // edi<-P2). `~z - (PosZWr-1)` is the ASM's obfuscated `-z - PosZWr`.
        z1 = Fill_ZBuffer_Factor * (~rotatedP1.Z - (PosZWr - 1)) >> 16;
        z2 = Fill_ZBuffer_Factor * (~rotatedP2.Z - (PosZWr - 1)) >> 16;
    }

    if ((p1.X == -0x8000 && p1.Y == -0x8000) || (p2.X == -0x8000 && p2.Y == -0x8000)) {
        return 0;
    }

    {
        U16 g1 = (U16)z1;
        U16 g2 = (U16)z2;
        if (GpuPartHasDepth()) {
            g1 = GpuPartDepth(-Obj_ListRotatedPoints[line->P1].Z - PosZWr);
            g2 = GpuPartDepth(-Obj_ListRotatedPoints[line->P2].Z - PosZWr);
        }
        if (LineOnGpu(p1.X, p1.Y, p2.X, p2.Y, line->Coul, g1, g2))
            return 0;
    }

    Line_A(p1.X, p1.Y, p2.X, p2.Y, line->Coul, z1, z2);
    return 0;
}

// **************
// *** SPHERE ***
// **************
S32 Sphere(U32 typePoly, void *poly) {
    T_OBJ_SPHERE *sphere = (T_OBJ_SPHERE *)poly;

    if (SphereIsCut(sphere->P1))
        return 0;

    S32 radius = sphere->Rayon;

    if (TypeProj != TYPE_3D) {
        radius += radius + (radius << 5);
        // Times the iso view's scale (CAMERA.H) before the shift, so the
        // radius rounds once, as the body's polygons do: the original
        // `radius >>= 9` at ISO_SCALE_ONE.
        radius = (S32)(((S64)radius * IsoScale) >> (9 + ISO_SCALE_SHIFT));
        radius = -radius; // ASM `neg eax`: two's-complement, not bitwise ~ (#357)
    } else {
        // @@Radius_Proj:
        S16 z = Obj_ListRotatedPoints[sphere->P1].Z;
        if (z + PosZWr == 0) // ASM @@SkipSphere: point on the camera Z plane
            return 0;
        // ASM: one-operand `imul [LFactorX]` puts the product in EDX:EAX and
        // `idiv ebp` consumes all 64 bits. Shipping focal lengths (600..1024)
        // keep this inside 32 bits for any real radius, so this is the same
        // arithmetic in practice, but match the original's width rather than
        // rely on that. Same class as the clip products in POLYLINE.CPP.
        radius = (S32)((S64)radius * LFactorX / (z + PosZWr));
    }

    // @@Return_Radius:
    TYPE_PT p1 = Obj_ListProjectedPoints[sphere->P1];

    radius = ((radius ^ -1) + 1);
    S32 topY = p1.Y - radius;
    if (topY < ScreenYMin) {
        ScreenYMin = topY;
    }

    S32 bottomY = topY + 2 * radius;
    if (bottomY > ScreenYMax) {
        ScreenYMax = bottomY;
    }

    S32 leftX = p1.X - radius;
    if (leftX < ScreenXMin) {
        ScreenXMin = leftX;
    }

    S32 rightX = leftX + 2 * radius;
    if (rightX > ScreenXMax) {
        ScreenXMax = rightX;
    }

    S32 z = 0;

    if (Fill_Flag_ZBuffer && TypeProj == TYPE_3D) {
        T_OBJ_POINT rotatedP1 = Obj_ListRotatedPoints[sphere->P1];
        z = (Fill_ZBuffer_Factor * (-rotatedP1.Z - PosZWr)) >> 16;
    }
    // A decor's at its centre's depth, as Fill_Sphere writes it; a body's at
    // its front, held to the nearest its body reaches.
    if (SphereOnGpu(sphere->Type, sphere->Coul, p1.X, p1.Y, radius,
                    GpuPartHasDepth() ? GpuPartDepth(-Obj_ListRotatedPoints[sphere->P1].Z - PosZWr -
                                                     (Fill_Flag_ZBuffer ? 0 : sphere->Rayon))
                                      : (U16)z))
        return 0;

    // @@NoZBufSphere:
    Fill_Sphere(sphere->Type, sphere->Coul, p1.X, p1.Y, radius, z);

    return 0;
}

// *********************
// *** SPHERE TRANSP ***
// *********************
S32 Sphere_Transp(U32 typePoly, void *poly) {
    T_OBJ_SPHERE *sphere = (T_OBJ_SPHERE *)poly;

    if (SphereIsCut(sphere->P1))
        return 0;

    S32 radius = sphere->Rayon;

    if (TypeProj != TYPE_3D) {
        radius += radius + (radius << 5);
        // Times the iso view's scale (CAMERA.H) before the shift, so the
        // radius rounds once, as the body's polygons do: the original
        // `radius >>= 9` at ISO_SCALE_ONE.
        radius = (S32)(((S64)radius * IsoScale) >> (9 + ISO_SCALE_SHIFT));
        radius = -radius; // ASM `neg eax`: two's-complement, not bitwise ~ (#357)
    } else {
        S16 z = Obj_ListRotatedPoints[sphere->P1].Z;
        if (z + PosZWr == 0) // ASM @@SkipSphere: point on the camera Z plane
            return 0;
        // ASM: one-operand `imul [LFactorX]` puts the product in EDX:EAX and
        // `idiv ebp` consumes all 64 bits. Shipping focal lengths (600..1024)
        // keep this inside 32 bits for any real radius, so this is the same
        // arithmetic in practice, but match the original's width rather than
        // rely on that. Same class as the clip products in POLYLINE.CPP.
        radius = (S32)((S64)radius * LFactorX / (z + PosZWr));
    }

    TYPE_PT p1 = Obj_ListProjectedPoints[sphere->P1];

    radius = ((radius ^ -1) + 1);
    S32 topY = p1.Y - radius;
    if (topY < ScreenYMin) {
        ScreenYMin = topY;
    }

    S32 bottomY = topY + 2 * radius;
    if (bottomY > ScreenYMax) {
        ScreenYMax = bottomY;
    }

    S32 leftX = p1.X - radius;
    if (leftX < ScreenXMin) {
        ScreenXMin = leftX;
    }

    S32 rightX = leftX + 2 * radius;
    if (rightX > ScreenXMax) {
        ScreenXMax = rightX;
    }

    S32 z = 0;
    if (Fill_Flag_ZBuffer && TypeProj == TYPE_3D) {
        T_OBJ_POINT rotatedP1 = Obj_ListRotatedPoints[sphere->P1];
        z = (Fill_ZBuffer_Factor * (-rotatedP1.Z - PosZWr)) >> 16;
    }

    if (SphereOnGpu(2, sphere->Coul, p1.X, p1.Y, radius,
                    GpuPartHasDepth() ? GpuPartDepth(-Obj_ListRotatedPoints[sphere->P1].Z - PosZWr -
                                                     (Fill_Flag_ZBuffer ? 0 : sphere->Rayon))
                                      : (U16)z))
        return 0;

    Fill_Sphere(2, sphere->Coul, p1.X, p1.Y, radius, z);
    return 0;
}

bool TestVisible(STRUC_POLY3_ENV *poly) {
    TYPE_PT projectedP1 = Obj_ListProjectedPoints[poly->P1];
    TYPE_PT projectedP2 = Obj_ListProjectedPoints[poly->P2];
    TYPE_PT projectedP3 = Obj_ListProjectedPoints[poly->P3];

    if ((projectedP1.X == -0x8000 && projectedP1.Y == -0x8000) || (projectedP2.X == -0x8000 && projectedP2.Y == -0x8000) || (projectedP3.X == -0x8000 && projectedP3.Y == -0x8000)) {
        return false;
    }

    U32 value = (projectedP2.X - projectedP1.X) * (projectedP1.Y - projectedP3.Y) - (projectedP2.Y - projectedP1.Y) * (projectedP1.X - projectedP3.X);
    return (value & 0x80000000) == 0;
}

void QuickSort(S32 *beginning, S32 *end) {
    if (end <= beginning) {
        return;
    }

    S32 *left = beginning;
    S32 *next = left + 1;
    S32 pivot = *beginning;

    do {
        // @Next:
        S32 nextValue = *next;
        next++;

        if (pivot >= nextValue) {
            *left = nextValue;
            *(next - 1) = *(left + 1);
            *(left + 1) = pivot;
            left++;
        }

        // @Ordre:
    } while (next <= end);

    QuickSort(beginning, left - 1);
    QuickSort(left + 1, end);
}

void QuickSortInv(S32 *beginning, S32 *end) {
    if (end <= beginning) {
        return;
    }

    S32 *left = beginning;
    S32 *next = left + 1;
    S32 pivot = *beginning;

    do {
        // @Next:
        S32 nextValue = *next;
        next++;

        if (pivot <= nextValue) {
            *left = nextValue;
            *(next - 1) = *(left + 1);
            *(left + 1) = pivot;
            left += 1;
        }

        // @Ordre:
    } while (next <= end);

    QuickSortInv(beginning, left - 1);
    QuickSortInv(left + 1, end);
}

S16 TestZFar4(STRUC_POLY3_ENV *poly) {
    S16 zFar = Obj_ListRotatedPoints[poly->P1].Z;

    if (zFar > Obj_ListRotatedPoints[poly->P2].Z) {
        zFar = Obj_ListRotatedPoints[poly->P2].Z;
    }

    if (zFar > Obj_ListRotatedPoints[poly->P3].Z) {
        zFar = Obj_ListRotatedPoints[poly->P3].Z;
    }

    U16 poly4P4 = ((STRUC_POLY4_LIGHT *)poly)->P4;

    if (zFar > Obj_ListRotatedPoints[poly4P4].Z) {
        zFar = Obj_ListRotatedPoints[poly4P4].Z;
    }

    return zFar;
}

S16 TestZFar3(STRUC_POLY3_ENV *poly) {
    S16 zFar = Obj_ListRotatedPoints[poly->P1].Z;

    if (zFar > Obj_ListRotatedPoints[poly->P2].Z) {
        zFar = Obj_ListRotatedPoints[poly->P2].Z;
    }

    if (zFar > Obj_ListRotatedPoints[poly->P3].Z) {
        zFar = Obj_ListRotatedPoints[poly->P3].Z;
    }

    return zFar;
}

void InsertTriangle(U8 type, T_POLY_HEADER *header, void **poly, U32 *polyOffset) {
    for (int i = 0; i < header->NbPoly; i++) {
        // @@Do_Triangle:
        STRUC_POLY3_ENV *poly3 = (STRUC_POLY3_ENV *)*poly;

        const S32 cut = PolyIsCut(&poly3->P1, 3);
        if (cut ? CutPolyFaces(&poly3->P1) : TestVisible(poly3)) {
            U32 zFar = TestZFar3(poly3);

            // | ZFar | Poly Number |
            Off_Sort[0] = (zFar << 16) | (Nb_Sort & 0xFFFF);

            U32 polyType = (U32)header->TypePoly << 26;
            if (type == 2) {
                polyType |= 0b10 << 24; // Bit environment
            }
            // | PolyType (8 bit) | Poly Offset (24 bit) |
            Off_Sort[MAX_NB_POLYS] = polyType | (*polyOffset & 0xFFFFFF);

            Nb_Sort++;
            Off_Sort++;
        }

        // @@Next_Triangle:
        U32 size = 0;
        if (type == 0) {
            size = sizeof(STRUC_POLY3_LIGHT);
        } else if (type == 1) {
            size = sizeof(STRUC_POLY3_TEXTURE);
        } else {
            size = sizeof(STRUC_POLY3_ENV);
        }

        *poly = ((U8 *)*poly) + size;
        *polyOffset += size;
    }
}

void InsertQuad(U8 type, T_POLY_HEADER *header, void **poly, U32 *polyOffset) {
    for (int i = 0; i < header->NbPoly; i++) {
        // @@Do_Quad:
        STRUC_POLY3_ENV *poly3 = (STRUC_POLY3_ENV *)*poly;

        const S32 cut = PolyIsCut(&poly3->P1, 4);
        if (cut ? CutPolyFaces(&poly3->P1) : TestVisible(poly3)) {
            STRUC_POLY4_LIGHT *poly4 = (STRUC_POLY4_LIGHT *)*poly;

            U32 zFar = TestZFar4(poly3);

            TYPE_PT p4 = Obj_ListProjectedPoints[poly4->P4];
            if (cut || p4.X != -0x8000 || p4.Y != -0x8000) {
                U32 polyType = ((U32)header->TypePoly << 26);
                if (type == 2) {
                    polyType |= (0b11 << 24); // Bit quad+environment
                } else {
                    polyType |= (0b01 << 24); // Bit quad
                }

                // | ZFar | Poly Number |
                Off_Sort[0] = (zFar << 16) | (Nb_Sort & 0xFFFF);

                // | PolyType (8 bit) | Poly Offset (24 bit) |
                Off_Sort[MAX_NB_POLYS] = polyType | (*polyOffset & 0xFFFFFF);

                Nb_Sort++;
                Off_Sort++;
            }
        }
        // @@Next_Quad:
        U32 size = 0;
        if (type == 0) {
            size = sizeof(STRUC_POLY4_LIGHT);
        } else if (type == 1) {
            size = sizeof(STRUC_POLY4_TEXTURE);
        } else {
            size = sizeof(STRUC_POLY4_ENV);
        }

        *poly = ((U8 *)*poly) + size;
        *polyOffset += size;
    }
}

// The entry of Poly_Jump that draws a polygon of this one with its texture
// corrected for perspective. A textured polygon has the same record in either
// family, so only the type changes. Every other entry is its own answer: the
// lines and spheres, the polygons without a texture, and the environment-mapped
// ones, whose texture coordinates come from the normals.
static U8 PerspectiveEntry(U8 type) {
    const U8 polyType = type >> 2;
    if (!(type & 0b10) && polyType >= POLY_TEXTURE_SOLID && polyType <= POLY_TEXTURE_DITHER_INC) {
        type += (POLY_TEXTUREZ_SOLID - POLY_TEXTURE_SOLID) << 2;
    }
    return type;
}

S32 EntityCreation(T_BODY_HEADER *body) {
    // The nearest this body reaches, for its spheres' and lines' depth on the
    // GPU (GpuPartDepth): only a body of the 3D pass that has any.
    BodyNearZ = 0x7FFFFFFF;
    if (Fill_Flag_3DPass && !Fill_Flag_ZBuffer && TypeProj == TYPE_3D && (body->NbLines != 0 || body->NbSpheres != 0)) {
        for (S32 i = 0; i < body->NbPoints; i++) {
            const S32 z = -(S32)Obj_ListRotatedPoints[i].Z - PosZWr;
            if (z < BodyNearZ)
                BodyNearZ = z;
        }
    }

    // *****************
    // *** POLYGONES ***
    // *****************

    Off_Sort = ListSort;
    Nb_Sort = 0;

    void *lines = (void *)((U8 *)body + body->OffLines);
    void *currentPoly = (void *)((U8 *)body + body->OffPolys);
    U32 bodyOffset = body->OffPolys;

    // @@Loop_Polys:
    while (currentPoly != lines) {
        T_POLY_HEADER *header = (T_POLY_HEADER *)currentPoly;
        // The quad and environment bits are bits 15 and 14 of TypePoly
        U32 mask = header->TypePoly;
        U8 typePoly = header->TypePoly & 0xFF;
        currentPoly = (void *)((U8 *)currentPoly + sizeof(T_POLY_HEADER));
        bodyOffset += sizeof(T_POLY_HEADER);

        // *** Type dispatch ***
        if (mask & MASK_QUADRILATERE) {
            // Dispatch a quad
            if (mask & MASK_ENVIRONMENT) {
                InsertQuad(2, header, &currentPoly, &bodyOffset);
            } else if (typePoly <= POLY_DITHER_TABLE) {
                InsertQuad(0, header, &currentPoly, &bodyOffset);
            } else {
                InsertQuad(1, header, &currentPoly, &bodyOffset);
            }
        }
        // Dispatch a triangle
        else if (mask & MASK_ENVIRONMENT) {
            InsertTriangle(2, header, &currentPoly, &bodyOffset);
        } else if (typePoly <= POLY_DITHER_TABLE) {
            InsertTriangle(0, header, &currentPoly, &bodyOffset);
        } else {
            InsertTriangle(1, header, &currentPoly, &bodyOffset);
        }
    }

    // *************
    // *** LINES ***
    // *************
    // @@Do_Lines:
    if (lBody->NbLines != 0) {
        T_OBJ_LINE *line = (T_OBJ_LINE *)lines;

        for (int i = 0; i < body->NbLines; ++i) {
            // @@Loop_Lines:
            T_OBJ_POINT p1 = Obj_ListRotatedPoints[line->P1];
            T_OBJ_POINT p2 = Obj_ListRotatedPoints[line->P2];
            S16 minZ = p1.Z;

            if (p1.Z > p2.Z) {
                minZ = p2.Z;
            }

            // @@Line_Sup:
            // | ZFar | Poly Number |
            Off_Sort[0] = (minZ << 16) | Nb_Sort;
            U8 polyType = line->Type;
            polyType += MAX_POLYS_TYPE * 4; // Get correct pos for a line
            // | PolyType (8 bit) | Poly Offset (24 bit) |
            Off_Sort[MAX_NB_POLYS] = (polyType << 24) | (bodyOffset & 0xFFFFFF);

            Off_Sort++;
            Nb_Sort++;
            line++;
            bodyOffset += sizeof(T_OBJ_LINE);
        }
    }

    // ***************
    // *** SPHERES ***
    // ***************
    // @@Do_Spheres:
    if (lBody->NbSpheres != 0) {
        T_OBJ_SPHERE *sphere = (T_OBJ_SPHERE *)((U8 *)lBody + lBody->OffSpheres);

        for (int i = 0; i < body->NbSpheres; ++i) {
            // @@Loop_Spheres:
            S16 zFar = Obj_ListRotatedPoints[sphere->P1].Z;
            // | ZFar | Poly Number |
            Off_Sort[0] = (zFar << 16) | Nb_Sort;

            U8 polyType = sphere->Type + MAX_POLYS_TYPE * 4 + MAX_LINES_TYPE;
            // | PolyType (8 bit) | Poly Offset (24 bit) |
            Off_Sort[MAX_NB_POLYS] = (polyType << 24) | (bodyOffset & 0xFFFFFF);

            Off_Sort++;
            Nb_Sort++;
            sphere++;
            bodyOffset += sizeof(T_OBJ_SPHERE);
        }
    }

    // ┌─────────────────────────────────────────────────────────────────┐
    // │                                                                 │
    // │                      ENTITIES SORTING                           │
    // │                                                                 │
    // └─────────────────────────────────────────────────────────────────┘

    // @@Do_Sort:
    // Anything to do ?
    if (Off_Sort == ListSort) {
        return 0;
    }

    if (!(lBody->Info & MASK_OBJECT_NO_SORT)) {
        if (!Fill_Flag_ZBuffer || (lBody->Info & MASK_OBJECT_TRANSPARENT) || Fill_Flag_NZW) {
            // @@SortNormal:
            QuickSort(ListSort, Off_Sort - 1);
        } else {
            // @@SortZBuffer:
            QuickSortInv(ListSort, Off_Sort - 1);
        }
    }
    // @@NoSort:

    // ┌─────────────────────────────────────────────────────────────────┐
    // │                                                                 │
    // │                             DISPLAY                             │
    // │                                                                 │
    // └─────────────────────────────────────────────────────────────────┘

    PtrTextures = (U32 *)((U8 *)lBody + lBody->OffTextures);
    S32 *list = ListSort;
    S32 *polyInfo = ListSort + MAX_NB_POLYS;
    // An isometric view has no perspective to correct
    const S32 perspective = ObjPerspectiveTextures && TypeProj == TYPE_3D;
    for (int i = 0; i < Nb_Sort; i++) {
        // @@ Do_Display:
        U16 number = *list & 0xFFFF;
        S32 info = polyInfo[number];
        list++;

        U8 type = info >> 24;
        S32 offset = info & 0xFFFFFF;

        void *poly = (void *)((U8 *)lBody + offset);
        if (type < MAX_POLYS_TYPE * 4 && PolyIsCut((const U16 *)poly, (type & 1) ? 4 : 3))
            CutPoly = (const U16 *)poly;
        if (perspective) {
            type = PerspectiveEntry(type);
        }
        Poly_Jump[type](type, poly);
        CutPoly = NULL;
        // @@Return_Display:
    }

    return 1;
}

S32 ObjectDisplay(T_OBJ_3D *obj) {
    LIB386_TRACE_CPP("ObjectDisplay", "1", "obj=%p", (void *)obj);
    // Must we change the texture pointer ?
    if (obj->Texture != NULL && obj->Texture != (void *)-1) {
        ObjPtrMap = (U8 *)obj->Texture;
    }

    // Init 2D box
    ScreenXMin = 0x7FFFFFFF;
    ScreenYMin = 0x7FFFFFFF;

    ScreenXMax = 0x80000000;
    ScreenYMax = 0x80000000;

    S32 x = obj->X;
    S32 y = obj->Y;
    S32 z = obj->Z;

    if (TypeProj == TYPE_3D) {
        LongRotatePoint(&MatriceWorld, x, y, z);

        x = X0;
        y = Y0;
        z = Z0;
    }

    x -= CameraXr;
    y -= CameraYr;
    z -= CameraZr;

    // Object world position
    PosXWr = x;
    PosYWr = y;
    PosZWr = z;

    // Get either body's number or body's ptr
    void *body = obj->Body.Ptr;

    // Convert it to a ptr
    if (TransFctBody != NULL) {
        body = TransFctBody(obj->Body.Num);
    }

    // ┌─────────────────────────────────────────────────────────────────┐
    // │                                                                 │
    // │                          GEOMETRY                               │
    // │                                                                 │
    // └─────────────────────────────────────────────────────────────────┘

    lBody = (T_BODY_HEADER *)body;
    ListGroupAnim = obj->CurrentFrame - 1;
    PtrPoints = (TYPE_VT16 *)((U8 *)lBody + lBody->OffPoints);
    PtrNormales = (TYPE_VT16 *)((U8 *)lBody + lBody->OffNormales);
    PtrNormFaces = (TYPE_VT16 *)((U8 *)lBody + lBody->OffNormFaces);
    PtrRotPoints = (TYPE_VT16 *)Obj_ListRotatedPoints;
    PtrListLights = ListLights;

    // Skip vertex light
    // to calculate the offset of face-lights
    PtrListLightsFaces = ListLights + lBody->NbPoints;
    NbGroupes = lBody->NbGroupes;

    PtrGroupes = (T_OBJ_GROUPE *)((U8 *)lBody + lBody->OffGroupes);
    Current_Matrix = TabMat;

    TransX = 0;
    TransY = 0;
    TransZ = 0;

    RotateMatrix(Current_Matrix, &MatriceWorld,
                 obj->Alpha, obj->Beta, obj->Gamma);

    InitMatrixTrans(Current_Matrix, TransX, TransY, TransZ);

    // *****************
    // *** TRANSFORM ***
    // *****************

    U32 groupeNbPts = PtrGroupes->NbPts;
    U32 groupeNbNorm = PtrGroupes->NbNorm;

    RotTransList(Current_Matrix, PtrRotPoints, PtrPoints,
                 groupeNbPts);

    PtrRotPoints = (TYPE_VT16 *)((U8 *)PtrRotPoints + (groupeNbPts << 3));
    PtrPoints = (TYPE_VT16 *)((U8 *)PtrPoints + (groupeNbPts << 3));

    // *****************
    // *** LIGHTING  ***
    // *****************

    // *** Calculate the intensities ***

    LightList(Current_Matrix, PtrListLights,
              PtrNormales, groupeNbPts);

    PtrNormales = (TYPE_VT16 *)((U8 *)PtrNormales + groupeNbPts * 8);
    PtrListLights = (PTR_U16)((U8 *)PtrListLights + groupeNbPts * 2);

    if (groupeNbNorm != 0) {
        LightList(Current_Matrix, PtrListLightsFaces,
                  PtrNormFaces, groupeNbNorm);

        PtrNormFaces = (TYPE_VT16 *)((U8 *)PtrNormFaces + groupeNbNorm * 8);
        PtrListLightsFaces = (PTR_U16)((U8 *)PtrListLightsFaces + groupeNbNorm * 2);
    }

    while (--NbGroupes > 0) {
        PtrGroupes = PtrGroupes + 1;
        ListGroupAnim = ListGroupAnim + 1;

        Current_Matrix = Current_Matrix + 1;

        U16 orgGroupe = PtrGroupes->OrgGroupe;
        U16 orgPoint = PtrGroupes->OrgPoint;

        T_OBJ_POINT *point = &Obj_ListRotatedPoints[orgPoint];
        TransX = point->X;
        TransY = point->Y;
        TransZ = point->Z;

        TYPE_MAT *mat = &TabMat[orgGroupe];

        if (ListGroupAnim->Type & TYPE_TRANSLATE) {
            RotatePoint(mat, ListGroupAnim->Alpha,
                        ListGroupAnim->Beta, ListGroupAnim->Gamma);

            CopyMatrix(Current_Matrix, mat);

            InitMatrixTrans(Current_Matrix, X0 + TransX,
                            Y0 + TransY, Z0 + TransZ);
        } else {
            RotateMatrix(Current_Matrix, mat, ListGroupAnim->Alpha,
                         ListGroupAnim->Beta, ListGroupAnim->Gamma);

            InitMatrixTrans(Current_Matrix, TransX, TransY, TransZ);
        }

        // *****************
        // *** TRANSFORM ***
        // *****************

        U32 groupeNbPts = PtrGroupes->NbPts;
        U32 groupeNbNorm = PtrGroupes->NbNorm;

        RotTransList(Current_Matrix, PtrRotPoints, PtrPoints,
                     groupeNbPts);

        PtrRotPoints = (TYPE_VT16 *)((U8 *)PtrRotPoints + (groupeNbPts << 3));
        PtrPoints = (TYPE_VT16 *)((U8 *)PtrPoints + (groupeNbPts << 3));

        // *****************
        // *** LIGHTING  ***
        // *****************

        // *** Calculate the intensities ***

        LightList(Current_Matrix, PtrListLights,
                  PtrNormales, groupeNbPts);

        PtrNormales = (TYPE_VT16 *)((U8 *)PtrNormales + groupeNbPts * 8);
        PtrListLights = (PTR_U16)((U8 *)PtrListLights + groupeNbPts * 2);

        if (groupeNbNorm != 0) {
            LightList(Current_Matrix, PtrListLightsFaces,
                      PtrNormFaces, groupeNbNorm);

            PtrNormFaces = (TYPE_VT16 *)((U8 *)PtrNormFaces + groupeNbNorm * 8);
            PtrListLightsFaces = (PTR_U16)((U8 *)PtrListLightsFaces + groupeNbNorm * 2);
        }
    }

    // ******************
    // *** PROJECTION ***
    // ******************

    ProjectList(Obj_ListProjectedPoints, (TYPE_VT16 *)Obj_ListRotatedPoints,
                lBody->NbPoints, -PosXWr, -PosYWr, -PosZWr);

    // Is the object visible?
    if (ScreenXMin > ClipXMax || ScreenYMin > ClipYMax ||
        ScreenXMax < ClipXMin || ScreenYMax < ClipYMin) {
        return 0;
    }

    return EntityCreation(lBody);
}

S32 Return_BodyDisplay(TYPE_MAT *srcMatrix, TYPE_MAT *dstMatrix, S32 alpha, S32 beta, S32 gamma, void *obj) {
    LIB386_TRACE_CPP("BodyDisplay", "1", "entry");
    RotateMatrix(dstMatrix, srcMatrix, alpha, beta, gamma);

    // **************
    // *** POINTS ***
    // **************
    T_BODY_HEADER *body = (T_BODY_HEADER *)obj;
    TYPE_VT16 *bodyPoints = (TYPE_VT16 *)((U8 *)body + body->OffPoints);
    RotTransList(TabMat, (TYPE_VT16 *)Obj_ListRotatedPoints, bodyPoints, body->NbPoints);

    ProjectList(Obj_ListProjectedPoints, (TYPE_VT16 *)Obj_ListRotatedPoints,
                lBody->NbPoints, -PosXWr, -PosYWr, -PosZWr);

    // A corner that has no place is not in the 2D box: with one, the box says
    // nothing about what is in the picture. It is left as it is for the caller.
    S32 cut = FALSE;
    for (S32 i = 0; Obj_NearCut && !cut && i < lBody->NbPoints; i++)
        cut = CornerGone((U16)i);

    // Is the object visible?
    if (!cut && (ScreenXMin > ClipXMax || ScreenYMin > ClipYMax ||
                 ScreenXMax < ClipXMin || ScreenYMax < ClipYMin)) {
        return 0;
    }

    // *****************
    // *** LIGHTING  ***
    // *****************

    // *** Calculate the intensities ***

    TYPE_VT16 *srcLights = (TYPE_VT16 *)((U8 *)body + body->OffNormales);
    LightList(TabMat, ListLights, srcLights, body->NbNormales);

    srcLights = (TYPE_VT16 *)((U8 *)body + body->OffNormFaces);
    LightList(TabMat, ListLights + body->NbNormales,
              srcLights, body->NbNormFaces);

    return EntityCreation(lBody);
}

// ╔════════════════════════════════════════════════════════════════════════════╗
// ║ BodyDisplay: Affiche un objet non animé                                    ║
// ╟────────────────────────────────────────────────────────────────────────────╢
// ║ Appel : (EAX, EBX, ECX) = (X, Y, Z)                                        ║
// ║         (EDX, ESI, EDI) = (Alpha, Beta, Gamma)                             ║
// ║         Stack           = Off_Body                                         ║
// ║                                                                            ║
// ║                                                                            ║
// ╚════════════════════════════════════════════════════════════════════════════╝
S32 BodyDisplay(S32 x, S32 y, S32 z, S32 alpha, S32 beta, S32 gamma,
                void *obj) {
    lBody = (T_BODY_HEADER *)obj;
    // Init 2D box
    ScreenXMin = 0x7FFFFFFF;
    ScreenYMin = 0x7FFFFFFF;
    ScreenXMax = 0x80000000;
    ScreenYMax = 0x80000000;

    if (TypeProj == TYPE_3D) {
        LongRotatePoint(&MatriceWorld, x, y, z);

        PosXWr = X0 - CameraXr;
        PosYWr = Y0 - CameraYr;
        PosZWr = Z0 - CameraZr;
    } else {
        // Object world position
        PosXWr = x - CameraXr;
        PosYWr = y - CameraYr;
        PosZWr = z - CameraZr;
    }

    // ┌─────────────────────────────────────────────────────────────────┐
    // │                                                                 │
    // │                          GEOMETRY                               │
    // │                                                                 │
    // └─────────────────────────────────────────────────────────────────┘

    // **************
    // *** MATRIX ***
    // **************

    return Return_BodyDisplay(&MatriceWorld, TabMat, alpha, beta, gamma, obj);
}

// ╔════════════════════════════════════════════════════════════════════════════╗
// ║ BodyDisplay_AlphaBeta: Display a non-animated object (rotation Alp*Bet*Gam)║
// ╟────────────────────────────────────────────────────────────────────────────╢
// ║ Appel : (EAX, EBX, ECX) = (X, Y, Z)                                        ║
// ║         (EDX, ESI, EDI) = (Alpha, Beta, Gamma)                             ║
// ║         Stack           = Off_Body                                         ║
// ║                                                                            ║
// ║                                                                            ║
// ╚════════════════════════════════════════════════════════════════════════════╝
S32 BodyDisplay_AlphaBeta(S32 x, S32 y, S32 z, S32 alpha, S32 beta,
                          S32 gamma, void *obj) {
    lBody = (T_BODY_HEADER *)obj;
    ScreenXMin = 0x7FFFFFFF; // Init 2D box
    ScreenYMin = 0x7FFFFFFF;
    ScreenXMax = 0x80000000;
    ScreenYMax = 0x80000000;

    // Object position
    if (TypeProj == TYPE_3D) {
        LongRotatePoint(&MatriceWorld, x, y, z); // If perspective
        PosXWr = X0 - CameraXr;
        PosYWr = Y0 - CameraYr;
        PosZWr = Z0 - CameraZr;
    } else {
        PosXWr = x - CameraXr;
        PosYWr = y - CameraYr;
        PosZWr = z - CameraZr;
    }

    // ; ┌─────────────────────────────────────────────────────────────────┐
    // ; │                                                                 │
    // ; │                          GEOMETRY                               │
    // ; │                                                                 │
    // ; └─────────────────────────────────────────────────────────────────┘

    // ; **************
    // ; *** MATRIX ***
    // ; **************

    TYPE_MAT *mat = &TabMat[1];
    RotateMatrix(mat, &MatriceWorld, 0, beta, gamma);

    return Return_BodyDisplay(&TabMat[1], TabMat, alpha, 0, 0, obj);
}

Poly_Jump_Fn Poly_Jump[] = {
    Triangle_Solid, //  0
    Quad_Solid,     //  0
    Triangle_Solid, //  0
    Quad_Solid,     //  0

    Triangle_Flat, //  1
    Quad_Flat,     //  1
    Triangle_Flat, //  1
    Quad_Flat,     //  1

    Triangle_Solid, //  2
    Quad_Solid,     //  2
    Triangle_Solid, //  2
    Quad_Solid,     //  2

    Triangle_Solid, //  3
    Quad_Solid,     //  3
    Triangle_Solid, //  3
    Quad_Solid,     //  3

    Triangle_Gouraud, //  4
    Quad_Gouraud,     //  4
    Triangle_Gouraud, //  4
    Quad_Gouraud,     //  4

    Triangle_Gouraud, //  5
    Quad_Gouraud,     //  5
    Triangle_Gouraud, //  5
    Quad_Gouraud,     //  5

    Triangle_Gouraud, //  6
    Quad_Gouraud,     //  6
    Triangle_Gouraud, //  6
    Quad_Gouraud,     //  6

    Triangle_Gouraud, //  7
    Quad_Gouraud,     //  7
    Triangle_Gouraud, //  7
    Quad_Gouraud,     //  7

    Triangle_Texture_Solid,    //  8
    Quad_Texture_Solid,        //  8
    Triangle_EnvTexture_Solid, //  8
    Quad_EnvTexture_Solid,     //  8

    Triangle_Texture_Flat,    //  9
    Quad_Texture_Flat,        //  9
    Triangle_EnvTexture_Flat, //  9
    Quad_EnvTexture_Flat,     //  9

    Triangle_Texture_Gouraud,    // 10
    Quad_Texture_Gouraud,        // 10
    Triangle_EnvTexture_Gouraud, // 10
    Quad_EnvTexture_Gouraud,     // 10

    Triangle_Texture_Gouraud,    // 11
    Quad_Texture_Gouraud,        // 11
    Triangle_EnvTexture_Gouraud, // 11
    Quad_EnvTexture_Gouraud,     // 11

    Triangle_Texture_Solid,    // 12
    Quad_Texture_Solid,        // 12
    Triangle_EnvTexture_Solid, // 12
    Quad_EnvTexture_Solid,     // 12

    Triangle_Texture_Flat,    // 13
    Quad_Texture_Flat,        // 13
    Triangle_EnvTexture_Flat, // 13
    Quad_EnvTexture_Flat,     // 13

    Triangle_Texture_Gouraud,    // 14
    Quad_Texture_Gouraud,        // 14
    Triangle_EnvTexture_Gouraud, // 14
    Quad_EnvTexture_Gouraud,     // 14

    Triangle_Texture_Gouraud,    // 15
    Quad_Texture_Gouraud,        // 15
    Triangle_EnvTexture_Gouraud, // 15
    Quad_EnvTexture_Gouraud,     // 15

    Triangle_TextureZ_Solid,   // 16
    Quad_TextureZ_Solid,       // 16
    Triangle_EnvTexture_Solid, // 16
    Quad_EnvTexture_Solid,     // 16

    Triangle_TextureZ_Flat,   // 17
    Quad_TextureZ_Flat,       // 17
    Triangle_EnvTexture_Flat, // 17
    Quad_EnvTexture_Flat,     // 17

    Triangle_TextureZ_Gouraud,   // 18
    Quad_TextureZ_Gouraud,       // 18
    Triangle_EnvTexture_Gouraud, // 18
    Quad_EnvTexture_Gouraud,     // 18

    Triangle_TextureZ_Gouraud,   // 19
    Quad_TextureZ_Gouraud,       // 19
    Triangle_EnvTexture_Gouraud, // 19
    Quad_EnvTexture_Gouraud,     // 19

    Triangle_TextureZ_Solid,   // 20
    Quad_TextureZ_Solid,       // 20
    Triangle_EnvTexture_Solid, // 20
    Quad_EnvTexture_Solid,     // 20

    Triangle_TextureZ_Flat,   // 21
    Quad_TextureZ_Flat,       // 21
    Triangle_EnvTexture_Flat, // 21
    Quad_EnvTexture_Flat,     // 21

    Triangle_TextureZ_Gouraud,   // 22
    Quad_TextureZ_Gouraud,       // 22
    Triangle_EnvTexture_Gouraud, // 22
    Quad_EnvTexture_Gouraud,     // 22

    Triangle_TextureZ_Gouraud,   // 23
    Quad_TextureZ_Gouraud,       // 23
    Triangle_EnvTexture_Gouraud, // 23
    Quad_EnvTexture_Gouraud,     // 23

    Line,          // Line
    Sphere,        // Sphere
    Sphere_Transp, // Sphere transparent
};
