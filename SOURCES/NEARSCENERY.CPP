#include "NEARSCENERY.H"

#include "3DEXT/EXTERN.H"
#include "CONSOLE/CONSOLE.H"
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

static S32 NearSceneryCover = NEAR_COVER_SEE_THROUGH;
static S32 CamSeePast = 0;

/* On trial, to compare the three in play: a console variable alone, not in lba2.cfg
 * and not in a recording. One of them stays, or it becomes a setting. */
void NearScenery_RegisterCvars(void) {
    Console_RegisterCvar("near_scenery_cover", &NearSceneryCover, CONSOLE_CVAR_INT,
                         "On trial: scenery close to the camera that hides Twinsen is 0 drawn solid, 1 left out, 2 see-through");
    Console_RegisterCvar("cam_see_past", &CamSeePast, CONSOLE_CVAR_BOOL,
                         "On trial: the Auto camera looks through scenery that hides Twinsen instead of tilting over it");
}

S32 NearScenery_SeePast(void) {
    return CamSeePast && NearScenery_Distance() != 0 && NearSceneryCover != NEAR_COVER_SOLID;
}

S32 NearScenery_Distance(void) {
    if (!RetailFix_On(RETAIL_FIX_NEAR_SCENERY))
        return 0;
    return NearClip < NEAR_SCENERY_CUT ? NearClip : NEAR_SCENERY_CUT;
}

/* The points a body can have (MAX_NB_POINTS, AFF_OBJ.CPP) */
#define POINTS_MAX 550

/* The pieces that hide him, by what names one within a scene: its cube and number. */
#define KEPT_MAX 64
typedef struct {
    U32 Name[KEPT_MAX];
    S32 Count;
} T_KEPT;

static T_KEPT Drawn;  /* in the picture on screen, or being drawn */
static T_KEPT Before; /* in the one before it */
static T_NEAR_HERO Hero;
static S32 AnyDistance = FALSE; /* scenery counts however far from the eye (cam_see_past) */

static S32 Kept(const T_KEPT *k, U32 name) {
    S32 i;

    for (i = 0; i < k->Count; i++) {
        if (k->Name[i] == name)
            return TRUE;
    }
    return FALSE;
}

static U32 NameOf(S32 cubeX, S32 cubeY, S32 num) {
    return ((U32)(cubeY & 15) << 20) | ((U32)(cubeX & 15) << 16) | (U32)(num & 0xFFFF);
}

/* A world place measured from the eye, on the integer camera. */
static void FromEye(T_NEAR_PLACE *p, S32 x, S32 y, S32 z) {
    CameraPathInteger.WorldRotate(x, y, z);
    p->X = X0 - *CameraPathInteger.Xr;
    p->Y = Y0 - *CameraPathInteger.Yr;
    p->Z = *CameraPathInteger.Zr - Z0;
}

static void TakeHero(const T_NEAR_FOLLOWED *o) {
    T_NEAR_PLACE feet, head;

    FromEye(&feet, o->X, o->Y, o->Z);
    FromEye(&head, o->X, o->Y + o->Height, o->Z);
    NearCover_Hero(&Hero, &feet, &head, o->Width / 2, NearScenery_Distance());
    AnyDistance = o->SeePast;
    if (!o->Shown)
        Hero.Usable = FALSE;
}

void NearScenery_Begin(const T_NEAR_FOLLOWED *hero) {
    Before = Drawn;
    Drawn.Count = 0;
    TakeHero(hero);
}

void NearScenery_Reset(void) {
    Before.Count = 0;
    Drawn.Count = 0;
}

/* How many of his spots a piece covers, by the polygons it is drawn with. */
static S32 SpotsCovered(const T_DECORS *dec) {
    static T_NEAR_PLACE place[POINTS_MAX];
    const U8 *body = (const U8 *)HQR_Get(HQR_Isle_Obj, dec->Body & 0xFFFF);
    const T_BODY_HEADER *header = (const T_BODY_HEADER *)body;
    const T_OBJ_POINT *points = (const T_OBJ_POINT *)(body + header->OffPoints);
    const U8 *poly = body + header->OffPolys;
    const U8 *end = body + header->OffLines;
    U8 covered[NEAR_COVER_SPOTS];
    TYPE_MAT turn;
    S32 i;

    InitMatrixStdI(&turn, 0, dec->Beta & 0xFFFF, 0);
    for (i = 0; i < header->NbPoints && i < POINTS_MAX; i++) {
        LongRotatePointI(&turn, points[i].X, points[i].Y, points[i].Z);
        FromEye(&place[i], dec->Xworld + X0, dec->Yworld + Y0, dec->Zworld + Z0);
    }

    memset(covered, 0, sizeof(covered));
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
    return NearCover_Count(covered);
}

/* Whether a piece hides him: one that reaches nearer than the 1997 clip, or any
 * when the camera looks past them all. */
static S32 Hides(const T_DECORS *dec, S32 was) {
    T_NEAR_PLACE box[8];
    S32 k, near_ = AnyDistance;

    if (!Hero.Usable || (dec->Body & DEC_INVISIBLE))
        return FALSE;
    for (k = 0; k < 8; k++) {
        FromEye(&box[k], (k & 1) ? dec->XMax : dec->XMin, (k & 2) ? dec->YMax : dec->YMin, (k & 4) ? dec->ZMax : dec->ZMin);
        near_ |= box[k].Z < NearClip;
    }
    if (!near_ || NearCover_Misses(&Hero, box, 8))
        return FALSE;
    return NearCover_Hides(SpotsCovered(dec), was);
}

S32 NearScenery_Cover(S32 cubeX, S32 cubeY, S32 num) {
    U32 name;

    if (NearCut == 0 || NearSceneryCover == NEAR_COVER_SOLID)
        return NEAR_COVER_SOLID;
    name = NameOf(cubeX, cubeY, num);
    if (!Hides(&ListDecors[num], Kept(&Before, name)))
        return NEAR_COVER_SOLID;
    if (Drawn.Count < KEPT_MAX)
        Drawn.Name[Drawn.Count++] = name;
    return NearSceneryCover == NEAR_COVER_LEFT_OUT ? NEAR_COVER_LEFT_OUT : NEAR_COVER_SEE_THROUGH;
}

S32 NearScenery_Changed(const T_NEAR_FOLLOWED *hero) {
    S32 i;

    if (NearScenery_Distance() == 0 || NearSceneryCover == NEAR_COVER_SOLID)
        return FALSE;
    TakeHero(hero);
    for (i = 0; i < NbObjDecors; i++) {
        const S32 was = Kept(&Drawn, NameOf(CurrentCubeX, CurrentCubeY, i));

        if (Hides(&ListDecors[i], was) != was)
            return TRUE;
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
