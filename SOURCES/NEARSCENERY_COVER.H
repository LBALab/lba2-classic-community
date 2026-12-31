#ifndef NEARSCENERY_COVER_H
#define NEARSCENERY_COVER_H

#include <SYSTEM/ADELINE_TYPES.H>

#include <string.h>

/* How much of the hero a piece of scenery stands in front of.
 *
 * He is a grid of spots, and a spot is covered when a polygon that faces the eye
 * lies across the line from the eye to it. Places are measured from the eye:
 * right, up and into the picture, in world units.
 *
 * Integers throughout: the answer decides what is drawn, and so the depths rain
 * splashes test, which draw from the shared random stream. It has to be the same
 * on every platform. Free of engine state, and tested by
 * tests/near_scenery/test_near_cover.cpp. */

#define NEAR_COVER_ROWS 6
#define NEAR_COVER_COLS 6
#define NEAR_COVER_SPOTS (NEAR_COVER_ROWS * NEAR_COVER_COLS)

typedef struct {
    S32 X, Y, Z;
} T_NEAR_PLACE;

typedef struct {
    T_NEAR_PLACE Spot[NEAR_COVER_SPOTS];
    T_NEAR_PLACE Corner[4]; /* round the edge of the grid */
    S32 From;               /* nothing nearer than this is drawn, so it covers nothing */
    S32 Usable;             /* he is in front of the eye */
} T_NEAR_HERO;

/* The hero between his feet and the top of his head, `half` wide to each side. */
static inline void NearCover_Hero(T_NEAR_HERO *h, const T_NEAR_PLACE *feet, const T_NEAR_PLACE *head, S32 half, S32 from) {
    S32 row, col, i;

    h->From = from;
    h->Usable = feet->Z > from && head->Z > from;
    for (row = 0; row < NEAR_COVER_ROWS; row++) {
        for (col = 0; col < NEAR_COVER_COLS; col++) {
            const S32 up = 2 * row + 1;
            T_NEAR_PLACE *s = &h->Spot[row * NEAR_COVER_COLS + col];

            s->X = feet->X + (head->X - feet->X) * up / (2 * NEAR_COVER_ROWS) + half * (2 * col + 1 - NEAR_COVER_COLS) / NEAR_COVER_COLS;
            s->Y = feet->Y + (head->Y - feet->Y) * up / (2 * NEAR_COVER_ROWS);
            s->Z = feet->Z + (head->Z - feet->Z) * up / (2 * NEAR_COVER_ROWS);
        }
    }
    for (i = 0; i < 4; i++) {
        h->Corner[i] = i < 2 ? *feet : *head;
        h->Corner[i].X += (i & 1) ? half : -half;
    }
}

/* Whether these places are all off one side of him, as the eye sees it, or all
 * further away. The sides are planes through the eye, so this holds for places
 * behind it. */
static inline S32 NearCover_Misses(const T_NEAR_HERO *h, const T_NEAR_PLACE *p, S32 n) {
    S32 side, i, k;

    for (side = 0; side < 4; side++) {
        S32 out = 0;

        for (i = 0; i < n; i++) {
            const S64 at = side < 2 ? p[i].X : p[i].Y;
            S32 past = 0;

            for (k = 0; k < 4; k++) {
                const S64 edge = side < 2 ? h->Corner[k].X : h->Corner[k].Y;
                const S64 d = at * h->Corner[k].Z - edge * p[i].Z;

                past += (side & 1) ? d < 0 : d > 0;
            }
            out += past == 4;
        }
        if (out == n)
            return TRUE;
    }
    for (i = 0, k = 0; i < n; i++)
        k += p[i].Z > h->Corner[0].Z && p[i].Z > h->Corner[2].Z;
    return k == n;
}

static inline S64 NearCover_Volume(const T_NEAR_PLACE *a, const T_NEAR_PLACE *b, const T_NEAR_PLACE *c) {
    return (S64)a->X * ((S64)b->Y * c->Z - (S64)b->Z * c->Y) -
           (S64)a->Y * ((S64)b->X * c->Z - (S64)b->Z * c->X) +
           (S64)a->Z * ((S64)b->X * c->Y - (S64)b->Y * c->X);
}

/* Marks the spots a triangle that faces the eye lies in front of. */
static inline void NearCover_Triangle(const T_NEAR_HERO *h, U8 *covered, const T_NEAR_PLACE *a, const T_NEAR_PLACE *b, const T_NEAR_PLACE *c) {
    const S64 volume = NearCover_Volume(a, b, c);
    S32 i;

    if (volume <= 0)
        return;
    for (i = 0; i < NEAR_COVER_SPOTS; i++) {
        const T_NEAR_PLACE *to = &h->Spot[i];
        S64 u, v, w, across;

        if (covered[i])
            continue;
        u = NearCover_Volume(to, a, b);
        v = NearCover_Volume(to, b, c);
        w = NearCover_Volume(to, c, a);
        /* The line goes through where none is on the other side, `volume` over
         * their sum of the way to the spot. */
        if (u < 0 || v < 0 || w < 0 || volume >= u + v + w)
            continue;
        across = (u + v + w) / to->Z;
        if (across > 0 && volume / across > h->From)
            covered[i] = 1;
    }
}

/* Marks the spots a polygon of 3 or 4 corners lies in front of. */
static inline void NearCover_Polygon(const T_NEAR_HERO *h, U8 *covered, const T_NEAR_PLACE *p, S32 corners) {
    if (NearCover_Misses(h, p, corners))
        return;
    NearCover_Triangle(h, covered, &p[0], &p[1], &p[2]);
    if (corners == 4)
        NearCover_Triangle(h, covered, &p[0], &p[2], &p[3]);
}

static inline S32 NearCover_Count(const U8 *covered) {
    S32 i, n = 0;

    for (i = 0; i < NEAR_COVER_SPOTS; i++)
        n += covered[i];
    return n;
}

/* Whether that many covered spots count as hiding him: half of him, and once a
 * thing hides him, until less than a sixth of him is covered. Two limits, so a
 * thing at the first one does not come and go from one frame to the next. */
static inline S32 NearCover_Hides(S32 spots, S32 was) {
    return spots * (was ? 6 : 2) >= NEAR_COVER_SPOTS;
}

/* Whether a piece that covers that many is one of those that hide him, and not one
 * that only touches his edge. Two limits for the same reason. */
static inline S32 NearCover_Shares(S32 spots, S32 was) {
    return spots >= (was ? 1 : 3);
}

#endif /* NEARSCENERY_COVER_H */
