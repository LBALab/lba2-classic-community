#include "NEARSCENERY.H"

#include "3DEXT/EXTERN.H"
#include "NEARSCENERY_COVER.H"
#include "RETAILFIX.H"

#include <3D/CAMERA.H>
#include <3D/DATAMAT.H>
#include <3D/IMATSTD.H>
#include <3D/LROT3D.H>
#include <GPU/GPURENDERER.H>
#include <OBJECT/AFF_OBJ.H>
#include <POLYGON/NEARCUT.H>
#include <POLYGON/POLY.H>
#include <SVGA/SCREEN.H>
#include <SYSTEM/HQRRESS.H>

#include <stdlib.h>
#include <string.h>

/* See NEARSCENERY.H. */

/* As near as a wall can be cut and still look like one: closer, its texture is
 * blocks and a step of the camera moves it across the picture. */
#define NEAR_SCENERY_CUT 1000

S32 NearScenery_ShowsHero(void) {
    return NearScenery_Distance() != 0;
}

S32 NearScenery_Distance(void) {
    if (!RetailFix_On(RETAIL_FIX_NEAR_SCENERY))
        return 0;
    return NearClip < NEAR_SCENERY_CUT ? NearClip : NEAR_SCENERY_CUT;
}

/* The points a body can have (MAX_NB_POINTS, AFF_OBJ.CPP) */
#define POINTS_MAX 550

/* A piece of scenery in the picture on screen, or being drawn. Its places are in the
 * coordinates of the cube the hero is in, whichever cube it belongs to. */
typedef struct {
    T_DECORS Dec;
    U32 Name; /* its cube and number: what it is called from one picture to the next */
    S32 Hides;
} T_PIECE;

/* Those of one outdoor cube, which are judged together. */
typedef struct {
    S32 First, Count;
} T_PIECES;

#define CUBE_SIDE 32768 /* WORLD_SIZE, TERRAIN.CPP */
#define CUBES_MAX 9     /* the hero's and the ones around it */
static T_PIECE Pieces[CUBES_MAX * MAX_OBJ_DECORS];
static T_PIECES Cubes[CUBES_MAX];
static S32 CubeCount = 0;

/* The names of the pieces that hid him in the picture before. */
#define KEPT_MAX 256
static U32 Kept[KEPT_MAX];
static S32 KeptCount = 0;

static T_NEAR_HERO Hero;
static S32 AnyDistance = FALSE; /* scenery counts however far from the eye */
static S32 EyeX, EyeY, EyeZ;    /* the eye, turned as the view is */

static S32 WasHiding(U32 name) {
    S32 i;

    for (i = 0; i < KeptCount; i++) {
        if (Kept[i] == name)
            return TRUE;
    }
    return FALSE;
}

/* A world place measured from the eye, on the integer camera. */
static void FromEye(T_NEAR_PLACE *p, S32 x, S32 y, S32 z) {
    CameraPathInteger.WorldRotate(x, y, z);
    p->X = X0 - EyeX;
    p->Y = Y0 - EyeY;
    p->Z = EyeZ - Z0;
}

static void TakeHero(const T_NEAR_FOLLOWED *o) {
    T_NEAR_PLACE feet, head;

    /* Kept, since the camera is moved to draw the cubes around this one. */
    EyeX = *CameraPathInteger.Xr;
    EyeY = *CameraPathInteger.Yr;
    EyeZ = *CameraPathInteger.Zr;
    FromEye(&feet, o->X, o->Y, o->Z);
    FromEye(&head, o->X, o->Y + o->Height, o->Z);
    NearCover_Hero(&Hero, &feet, &head, o->Width / 2, NearScenery_Distance());
    AnyDistance = o->SeePast;
    if (!o->Shown)
        Hero.Usable = FALSE;
}

void NearScenery_Begin(const T_NEAR_FOLLOWED *hero) {
    S32 c, i;

    KeptCount = 0;
    for (c = 0; c < CubeCount; c++) {
        for (i = 0; i < Cubes[c].Count; i++) {
            const T_PIECE *p = &Pieces[Cubes[c].First + i];

            if (p->Hides && KeptCount < KEPT_MAX)
                Kept[KeptCount++] = p->Name;
        }
    }
    CubeCount = 0;
    TakeHero(hero);
}

void NearScenery_Reset(void) {
    KeptCount = 0;
    CubeCount = 0;
}

/* Marks the spots of him a piece covers, by the polygons it is drawn with. */
static void CoverSpots(U8 *covered, const T_DECORS *dec) {
    static T_NEAR_PLACE place[POINTS_MAX];
    const U8 *body = (const U8 *)HQR_Get(HQR_Isle_Obj, dec->Body & 0xFFFF);
    const T_BODY_HEADER *header = (const T_BODY_HEADER *)body;
    const T_OBJ_POINT *points = (const T_OBJ_POINT *)(body + header->OffPoints);
    const U8 *poly = body + header->OffPolys;
    const U8 *end = body + header->OffLines;
    TYPE_MAT turn;
    S32 i;

    InitMatrixStdI(&turn, 0, dec->Beta & 0xFFFF, 0);
    for (i = 0; i < header->NbPoints && i < POINTS_MAX; i++) {
        LongRotatePointI(&turn, points[i].X, points[i].Y, points[i].Z);
        FromEye(&place[i], dec->Xworld + X0, dec->Yworld + Y0, dec->Zworld + Z0);
    }

    /* Blocks of polygons of one type, each headed by the type, how many there
     * are and a U32. A polygon starts with its three or four corners. */
    while (poly < end) {
        const U16 type = ((const U16 *)poly)[0];
        const S32 size = ObjectPolySize(type);
        const S32 corners = (type & (1 << 15)) ? 4 : 3;
        S32 left = ((const U16 *)poly)[1];

        for (poly += 8; left > 0; left--, poly += size) {
            T_NEAR_PLACE p[4];

            for (i = 0; i < corners; i++)
                p[i] = place[((const U16 *)poly)[i]];
            NearCover_Polygon(&Hero, covered, p, corners);
        }
    }
}

/* Whether a piece can hide him: one that reaches nearer than the 1997 clip, or any
 * when the camera looks past them all, and not off to one side of him. */
static S32 InTheWay(const T_DECORS *dec) {
    T_NEAR_PLACE box[8];
    S32 k, near_ = AnyDistance;

    for (k = 0; k < 8; k++) {
        FromEye(&box[k], (k & 1) ? dec->XMax : dec->XMin, (k & 2) ? dec->YMax : dec->YMin, (k & 4) ? dec->ZMax : dec->ZMin);
        near_ |= box[k].Z < NearClip;
    }
    return near_ && !NearCover_Misses(&Hero, box, 8);
}

/* Says which pieces of a cube hide him now. They count together: two trees side by
 * side hide him as a wall does, though neither covers half of him. */
static void Judge(const T_PIECES *cube, U8 *hides) {
    static S32 spots[MAX_OBJ_DECORS];
    U8 all[NEAR_COVER_SPOTS];
    S32 i, k, was = FALSE, hidden;

    memset(hides, 0, cube->Count);
    if (!Hero.Usable)
        return;
    memset(all, 0, sizeof(all));
    for (i = 0; i < cube->Count; i++) {
        const T_PIECE *p = &Pieces[cube->First + i];
        U8 covered[NEAR_COVER_SPOTS];

        spots[i] = 0;
        if (!InTheWay(&p->Dec))
            continue;
        memset(covered, 0, sizeof(covered));
        CoverSpots(covered, &p->Dec);
        spots[i] = NearCover_Count(covered);
        for (k = 0; k < NEAR_COVER_SPOTS; k++)
            all[k] |= covered[k];
        was |= spots[i] > 0 && p->Hides;
    }
    hidden = NearCover_Hides(NearCover_Count(all), was);
    for (i = 0; i < cube->Count; i++)
        hides[i] = hidden && NearCover_Shares(spots[i], Pieces[cube->First + i].Hides);
}

void NearScenery_Cube(S32 cubeX, S32 cubeY) {
    static U8 hides[MAX_OBJ_DECORS];
    const S32 dx = (cubeX - CurrentCubeX) * CUBE_SIDE;
    const S32 dz = (cubeY - CurrentCubeY) * CUBE_SIDE;
    T_PIECES *cube;
    S32 i;

    if (NearCut == 0 || CubeCount == CUBES_MAX)
        return;
    cube = &Cubes[CubeCount];
    cube->First = CubeCount ? cube[-1].First + cube[-1].Count : 0;
    cube->Count = NbObjScreen;
    CubeCount++;
    for (i = 0; i < NbObjScreen; i++) {
        T_PIECE *p = &Pieces[cube->First + i];

        p->Dec = *ListTriExt[i].PtrDec;
        p->Dec.Xworld += dx;
        p->Dec.XMin += dx;
        p->Dec.XMax += dx;
        p->Dec.Zworld += dz;
        p->Dec.ZMin += dz;
        p->Dec.ZMax += dz;
        p->Name = ((U32)(cubeY & 15) << 20) | ((U32)(cubeX & 15) << 16) | (U32)(ListTriExt[i].Num & 0xFFFF);
        p->Hides = WasHiding(p->Name);
    }
    Judge(cube, hides);
    for (i = 0; i < cube->Count; i++)
        Pieces[cube->First + i].Hides = hides[i];
}

S32 NearScenery_Hides(S32 i) {
    if (NearCut == 0 || CubeCount == 0 || i >= Cubes[CubeCount - 1].Count)
        return FALSE;
    return Pieces[Cubes[CubeCount - 1].First + i].Hides;
}

S32 NearScenery_Changed(const T_NEAR_FOLLOWED *hero) {
    static U8 hides[MAX_OBJ_DECORS];
    S32 c, i;

    if (NearScenery_Distance() == 0)
        return FALSE;
    TakeHero(hero);
    for (c = 0; c < CubeCount; c++) {
        Judge(&Cubes[c], hides);
        for (i = 0; i < Cubes[c].Count; i++) {
            if (hides[i] != Pieces[Cubes[c].First + i].Hides)
                return TRUE;
        }
    }
    return FALSE;
}

/* A see-through piece keeps every other pixel. The software draws it whole and
 * then gives the pixels between back what was there, colour and depth, so what
 * is behind it is drawn there whichever comes first. A GPU backend leaves the
 * pixels out as it draws (Fill_SeeThrough). */
static U8 *Colours = NULL;
static U16 *Depths = NULL;
static U32 Held = 0;
static S32 Holding = FALSE;

void NearScenery_SeeThroughBegin(void) {
    const U32 pixels = ModeDesiredX * ModeDesiredY;

    if (Held != pixels) {
        free(Colours);
        free(Depths);
        Colours = (U8 *)malloc(pixels);
        Depths = (U16 *)malloc(pixels * sizeof(U16));
        Held = pixels;
    }
    Fill_SeeThrough = 1;
    Holding = Colours != NULL && Depths != NULL && (!GpuRenderer_IsActive() || GpuRenderer_GetSoftwarePolys());
    if (Holding) {
        memcpy(Colours, Log, pixels);
        memcpy(Depths, PtrZBuffer, pixels * sizeof(U16));
    }
}

void NearScenery_SeeThroughEnd(void) {
    U8 *log = (U8 *)Log;
    U32 x, y;

    Fill_SeeThrough = 0;
    if (!Holding)
        return;
    for (y = 0; y < ModeDesiredY; y++) {
        const U32 row = y * ModeDesiredX;

        for (x = y & 1; x < ModeDesiredX; x += 2) {
            log[row + x] = Colours[row + x];
            PtrZBuffer[row + x] = Depths[row + x];
        }
    }
    Holding = FALSE;
}
