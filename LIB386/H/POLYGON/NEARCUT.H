#pragma once

#include <POLYGON/POLY.H>
#include <SYSTEM/ADELINE_TYPES.H>

/* Scenery nearer than the near clip, cut instead of left out.
 *
 * The 1997 game leaves a polygon out when one of its corners is nearer than
 * NearClip (3000), all of it, however far the rest reaches into the picture: a
 * wall beside the camera loses the faces that pass it. Here such a polygon is cut
 * at a nearer distance and the rest is drawn. The sea and the sky were always cut
 * this way (ClipperZ, POLYCLIP.CPP).
 *
 * NearClip itself stays where it is: whether an actor was drawn is read by the
 * life scripts, so actors keep the 1997 rule. Only the scenery's own drawing
 * (TERRAIN.CPP, DECORS.CPP) comes here, and only with a corner nearer than
 * NearClip; every other polygon takes the path it always took. */

// -----------------------------------------------------------------------------
#ifdef __cplusplus
extern "C" {
#endif

/* Where scenery is cut, from the eye. 0: not at all, the 1997 rule. */
extern S32 NearCut;

/* A corner, measured from the eye: right, up, and into the picture. */
typedef struct {
    S32 X, Y, Z;
    S32 U, V, Light;
    S32 Placed; /* the usual path has projected it, to XE, YE: that place is kept,
                   so that an edge shared with a polygon drawn whole has no crack */
    S32 XE, YE;
} T_CUT_CORNER;

/* Draws one piece, a convex polygon. Fill_Poly is one. */
typedef S32(T_CUT_DRAW)(S32 type, S32 colour, S32 n, Struc_Point *points);

/* Whether a polygon with these first three corners faces the eye: the test the
 * projected corners give, for corners that have no projection. */
extern S32 NearCut_Faces(const T_CUT_CORNER *a, const T_CUT_CORNER *b, const T_CUT_CORNER *c);

/* Cuts a convex polygon of 3 or 4 corners at NearCut and draws what is left with
 * `draw`. `wNorm` is the numerator of Pt_W for the types that divide by depth, 0
 * for the others. Returns whether any piece drew. */
extern S32 NearCut_Fill(S32 type, S32 colour, S32 n, const T_CUT_CORNER *corners, S32 wNorm, T_CUT_DRAW *draw);

// =============================================================================
#ifdef __cplusplus
}
#endif
