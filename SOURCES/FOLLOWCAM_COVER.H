#ifndef FOLLOWCAM_COVER_H
#define FOLLOWCAM_COVER_H

#include <SYSTEM/ADELINE_TYPES.H>

#include <string.h>

/* How much of the hero scenery stands in front of (cam_obstruct).
 *
 * The obstruction search tests the line from the hero to the eye against the box
 * round each piece of scenery, and a box says little about what is in it: a street
 * lamp's is 826 units square round a pole of 200. Here he is a grid of spots, on
 * him and a little to either side, and a spot is covered when a polygon of the
 * scenery lies across the line from the eye to it.
 *
 * The geometry is here, free of engine state, and tested by
 * tests/camera/test_followcam_cover.cpp. */

#define FOLLOW_CAM_COVER_ROWS 6
#define FOLLOW_CAM_COVER_ACROSS 6 /* columns on him */
#define FOLLOW_CAM_COVER_BESIDE 2 /* columns to each side of him */
#define FOLLOW_CAM_COVER_COLS (FOLLOW_CAM_COVER_ACROSS + 2 * FOLLOW_CAM_COVER_BESIDE)

/* A place, or a direction, measured from the eye. */
typedef struct {
    double X, Y, Z;
} T_COVER_VEC;

typedef struct {
    T_COVER_VEC Spot[FOLLOW_CAM_COVER_ROWS][FOLLOW_CAM_COVER_COLS];
    T_COVER_VEC Side[4]; /* the sides of the pyramid from the eye round the grid, facing in */
    T_COVER_VEC Middle;  /* of the grid */
    double Far;          /* how far along the line to it the furthest of the grid is */
    S8 Covered[FOLLOW_CAM_COVER_ROWS][FOLLOW_CAM_COVER_COLS];
} T_COVER;

static inline double FollowCamCoverDot(const T_COVER_VEC *a, const T_COVER_VEC *b) {
    return a->X * b->X + a->Y * b->Y + a->Z * b->Z;
}

static inline T_COVER_VEC FollowCamCoverCross(const T_COVER_VEC *a, const T_COVER_VEC *b) {
    T_COVER_VEC v;

    v.X = a->Y * b->Z - a->Z * b->Y;
    v.Y = a->Z * b->X - a->X * b->Z;
    v.Z = a->X * b->Y - a->Y * b->X;
    return v;
}

/* The grid over a hero whose feet are at `feet`, `half` wide to each side and
 * `tall`. (acrossX, acrossZ) is one unit to the right in the picture. */
static inline void FollowCamCoverStart(T_COVER *g, const T_COVER_VEC *feet, double acrossX, double acrossZ, double half, double tall) {
    const double wide = 2 * half / FOLLOW_CAM_COVER_ACROSS;
    const double reach = wide * FOLLOW_CAM_COVER_COLS / 2;
    T_COVER_VEC corner[4];
    S32 row, col, i;

    memset(g->Covered, 0, sizeof(g->Covered));
    for (row = 0; row < FOLLOW_CAM_COVER_ROWS; row++) {
        for (col = 0; col < FOLLOW_CAM_COVER_COLS; col++) {
            const double u = (col + 0.5) * wide - reach;

            g->Spot[row][col].X = feet->X + u * acrossX;
            g->Spot[row][col].Y = feet->Y + (row + 0.5) * tall / FOLLOW_CAM_COVER_ROWS;
            g->Spot[row][col].Z = feet->Z + u * acrossZ;
        }
    }
    for (i = 0; i < 4; i++) { /* round the grid's edge */
        const double u = (i == 1 || i == 2) ? reach : -reach;

        corner[i].X = feet->X + u * acrossX;
        corner[i].Y = feet->Y + (i >= 2 ? tall : 0);
        corner[i].Z = feet->Z + u * acrossZ;
    }
    g->Middle.X = feet->X;
    g->Middle.Y = feet->Y + tall / 2;
    g->Middle.Z = feet->Z;
    g->Far = 0;
    for (i = 0; i < 4; i++) {
        T_COVER_VEC *s = &g->Side[i];
        const double along = FollowCamCoverDot(&g->Middle, &corner[i]);

        if (along > g->Far)
            g->Far = along;
        *s = FollowCamCoverCross(&corner[i], &corner[(i + 1) & 3]);
        if (FollowCamCoverDot(s, &g->Middle) < 0) {
            s->X = -s->X;
            s->Y = -s->Y;
            s->Z = -s->Z;
        }
    }
}

/* Whether these places are all off the same side of the grid, as seen from the eye,
 * or all past it. */
static inline S32 FollowCamCoverMisses(const T_COVER *g, const T_COVER_VEC *p, S32 n) {
    S32 side, i;

    for (side = 0; side < 4; side++) {
        for (i = 0; i < n && FollowCamCoverDot(&g->Side[side], &p[i]) < 0; i++)
            ;
        if (i == n)
            return TRUE;
    }
    for (i = 0; i < n && FollowCamCoverDot(&g->Middle, &p[i]) > g->Far; i++)
        ;
    return i == n;
}

/* Marks the spots a triangle lies in front of. */
static inline void FollowCamCoverTriangle(T_COVER *g, const T_COVER_VEC *a, const T_COVER_VEC *b, const T_COVER_VEC *c) {
    const T_COVER_VEC ab = FollowCamCoverCross(a, b);
    const T_COVER_VEC bc = FollowCamCoverCross(b, c);
    const T_COVER_VEC ca = FollowCamCoverCross(c, a);
    const double volume = FollowCamCoverDot(a, &bc);
    S32 row, col;

    for (row = 0; row < FOLLOW_CAM_COVER_ROWS; row++) {
        for (col = 0; col < FOLLOW_CAM_COVER_COLS; col++) {
            const T_COVER_VEC *to = &g->Spot[row][col];
            const double u = FollowCamCoverDot(to, &ab);
            const double v = FollowCamCoverDot(to, &bc);
            const double w = FollowCamCoverDot(to, &ca);
            const double sum = u + v + w;

            /* The line goes through where the three have one sign, `volume / sum`
             * of the way to the spot. */
            if (g->Covered[row][col] || sum == 0)
                continue;
            if ((sum > 0) ? (u < 0 || v < 0 || w < 0 || volume <= 0 || volume >= sum)
                          : (u > 0 || v > 0 || w > 0 || volume >= 0 || volume <= sum))
                continue;
            g->Covered[row][col] = TRUE;
        }
    }
}

static inline void FollowCamCoverPolygon(T_COVER *g, const T_COVER_VEC *p, S32 corners) {
    if (FollowCamCoverMisses(g, p, corners))
        return;
    FollowCamCoverTriangle(g, &p[0], &p[1], &p[2]);
    if (corners == 4)
        FollowCamCoverTriangle(g, &p[0], &p[2], &p[3]);
}

/* How much of him is covered, in percent, were he `beside` columns to the right of
 * where he is. */
static inline S32 FollowCamCoverShare(const T_COVER *g, S32 beside) {
    S32 row, col, n = 0;

    for (row = 0; row < FOLLOW_CAM_COVER_ROWS; row++)
        for (col = 0; col < FOLLOW_CAM_COVER_ACROSS; col++)
            n += g->Covered[row][FOLLOW_CAM_COVER_BESIDE + beside + col];
    return n * 100 / (FOLLOW_CAM_COVER_ROWS * FOLLOW_CAM_COVER_ACROSS);
}

/* The most of that where he is or as far to either side as the grid goes. */
static inline S32 FollowCamCoverMost(const T_COVER *g) {
    S32 beside, most = 0;

    for (beside = -FOLLOW_CAM_COVER_BESIDE; beside <= FOLLOW_CAM_COVER_BESIDE; beside++) {
        const S32 share = FollowCamCoverShare(g, beside);

        if (share > most)
            most = share;
    }
    return most;
}

/* That for the scenery there is, seen from where the camera stands at the pitch
 * `alpha`. The hero's feet are at (x, y, z), and he is `half` wide to each side and
 * `tall`. */
extern S32 FollowCamSceneryCover(S32 x, S32 y, S32 z, S32 half, S32 tall, S32 alpha);

#endif /* FOLLOWCAM_COVER_H */
