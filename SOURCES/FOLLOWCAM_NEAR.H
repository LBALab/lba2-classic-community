#ifndef FOLLOWCAM_NEAR_H
#define FOLLOWCAM_NEAR_H

#include <SYSTEM/ADELINE_TYPES.H>

#include <math.h>
#include <string.h>

/* Scenery close to the Auto camera's eye (cam_obstruct).
 *
 * The exterior's near clip is 3000 units in front of the eye (CLIP_NEAR), and a
 * polygon with a corner nearer than that is not drawn at all. A building beside
 * the camera that reaches past the clip is therefore drawn as the walls that do
 * not, with the rest of it open, and one whose origin is past it is missing
 * altogether. Seen from steeper up it is further from the eye, and there is a
 * pitch from which it is whole. Pulling the camera in would not do: the clip
 * comes in with it.
 *
 * The geometry is here, free of engine state, and tested by
 * tests/camera/test_followcam_near.cpp. */

/* A view of the look-at point: the eye is `Dist` from it, looking down at it. */
typedef struct {
    S32 Dist;
    S32 Clip;            /* a corner less than this in front of the eye is past the near clip */
    double CosA, SinA;   /* of the pitch */
    double EdgeX, EdgeY; /* half the picture's width and height, one unit in front of the eye */
} T_NEAR_VIEW;

/* A corner of a polygon, measured from the look-at point. */
typedef struct {
    double Back;   /* along the ground, toward the eye */
    double Up;     /* over it */
    double Across; /* to the right in the picture */
} T_NEAR_CORNER;

/* Angles are 4096 to the turn. */
#define FOLLOW_CAM_NEAR_UNITS (4096.0 / (2.0 * 3.14159265358979323846))

static inline void FollowCamNearTilt(T_NEAR_VIEW *v, S32 alpha) {
    v->CosA = cos(alpha / FOLLOW_CAM_NEAR_UNITS);
    v->SinA = sin(alpha / FOLLOW_CAM_NEAR_UNITS);
}

/* How far in front of the eye a corner is. */
static inline double FollowCamNearDepth(const T_NEAR_VIEW *v, const T_NEAR_CORNER *c) {
    return v->Dist - c->Back * v->CosA - c->Up * v->SinA;
}

/* Whether the near clip can have nothing to do with a box or a polygon: all of it
 * is on one side of the clip, or off the same side of the picture. `gone` is that
 * the origin of its body is past the clip, which takes along what is not. */
static inline S32 FollowCamNearUntouched(const T_NEAR_VIEW *v, const T_NEAR_CORNER *c, S32 n, S32 gone) {
    S32 past = 0, left = 0, right = 0, over = 0, under = 0, i;

    for (i = 0; i < n; i++) {
        const double z = FollowCamNearDepth(v, &c[i]);
        const double y = c[i].Up * v->CosA - c[i].Back * v->SinA;

        past += z < v->Clip;
        left += c[i].Across < -v->EdgeX * z;
        right += c[i].Across > v->EdgeX * z;
        over += y > v->EdgeY * z;
        under += y < -v->EdgeY * z;
    }
    return (past == 0 && !gone) || past == n || left == n || right == n || over == n || under == n;
}

/* How much of the picture, 0 to 1, is missing a polygon because of the near clip:
 * the part of the picture the polygon would cover if it faces the eye and is drawn
 * no longer, or 0. All of it past the clip is 0 too: nothing is left standing for
 * it to be missing from. */
static inline double FollowCamNearMissing(const T_NEAR_VIEW *v, const T_NEAR_CORNER *c, S32 n, S32 gone) {
    double p[2][20][3]; /* a side leaves at most half as many corners again */
    double area = 0;
    S32 from = 0, side, i;

    if (FollowCamNearUntouched(v, c, n, gone))
        return 0;

    for (i = 0; i < n; i++) {
        p[0][i][0] = c[i].Across / v->EdgeX;
        p[0][i][1] = (c[i].Up * v->CosA - c[i].Back * v->SinA) / v->EdgeY;
        p[0][i][2] = FollowCamNearDepth(v, &c[i]);
    }

    /* What is left of it inside each side of the picture in turn */
    for (side = 0; side < 4; side++) {
        const double sign = (side & 1) ? 1 : -1;
        S32 kept = 0;

        for (i = 0; i < n; i++) {
            const double *a = p[from][i], *b = p[from][(i + 1) % n];
            const double inA = a[2] + sign * a[side >> 1], inB = b[2] + sign * b[side >> 1];

            if (inA >= 0)
                memcpy(p[1 - from][kept++], a, sizeof(p[0][0]));
            if ((inA >= 0) != (inB >= 0)) {
                const double t = inA / (inA - inB);
                S32 k;

                for (k = 0; k < 3; k++)
                    p[1 - from][kept][k] = a[k] + (b[k] - a[k]) * t;
                kept++;
            }
        }
        from = 1 - from;
        n = kept;
        if (n < 3)
            return 0;
    }

    for (i = 0; i < n; i++) {
        const double *a = p[from][i], *b = p[from][(i + 1) % n];

        if (a[2] < 1 || b[2] < 1)
            return 0; /* it goes through the eye */
        area += a[0] / a[2] * (b[1] / b[2]) - b[0] / b[2] * (a[1] / a[2]);
    }

    /* The picture is 2 by 2 here, and a polygon seen from behind goes round the
     * other way. */
    return area > 0 ? area / 8 : 0;
}

/* The pitch from which a corner that is past the clip no longer is. A corner is
 * nearest the eye when the view looks down along the line to it, and clear of the
 * clip from as far above that as the clip reaches. */
static inline S32 FollowCamNearClearPitch(const T_NEAR_VIEW *v, const T_NEAR_CORNER *c) {
    double r = sqrt(c->Back * c->Back + c->Up * c->Up);

    if (v->Dist <= v->Clip || r <= v->Dist - v->Clip)
        return 0;
    return (S32)((atan2(c->Up, c->Back) + acos((v->Dist - v->Clip) / r)) * FOLLOW_CAM_NEAR_UNITS) + 1;
}

/* The pitch, no lower than `alpha`, from which the near clip cuts no scenery open
 * in the view the camera globals describe. `alpha` itself when nothing is cut, or
 * when the player's own steepest tilt would not be enough. */
extern S32 FollowCamWholePitch(S32 alpha);

#endif /* FOLLOWCAM_NEAR_H */
