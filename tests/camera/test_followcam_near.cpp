/* Host test for the part of cam_obstruct that keeps scenery beside the camera whole
 * (SOURCES/FOLLOWCAM_NEAR.H). Header-only: no engine sources to link, runs anywhere with no
 * retail data. tests/automation/test_followcam_near.sh drives the engine past a real building.
 */
#include "FOLLOWCAM_CFG.H" /* the margin and the limits the engine runs with */
#include "FOLLOWCAM_NEAR.H"
#include "test_harness.h"

#define DIST 13750 /* the Auto camera at rest */
#define CLIP 3000

static T_NEAR_VIEW view_at(S32 alpha) {
    T_NEAR_VIEW v;

    v.Dist = DIST;
    v.Clip = CLIP;
    v.EdgeX = 320.0 / 600.0; /* 640x480 */
    v.EdgeY = 240.0 / 600.0;
    FollowCamNearTilt(&v, alpha);
    return v;
}

static T_NEAR_CORNER corner(double back, double up, double across) {
    T_NEAR_CORNER c;

    c.Back = back;
    c.Up = up;
    c.Across = across;
    return c;
}

/* A corner from where it is seen: `x` and `y` across and up the picture (-1 to 1 inside it),
 * `depth` in front of the eye. */
static T_NEAR_CORNER seen_at(const T_NEAR_VIEW *v, double x, double y, double depth) {
    const double rise = y * v->EdgeY * depth, along = v->Dist - depth;

    return corner(along * v->CosA - rise * v->SinA, along * v->SinA + rise * v->CosA, x * v->EdgeX * depth);
}

static U32 seed = 1;

static double pick(double lo, double hi) {
    seed = seed * 1103515245u + 12345u;
    return lo + (hi - lo) * ((seed >> 16) & 0x7fff) / 32767.0;
}

/* A corner past the clip is clear of it from the pitch asked for, and not from a little less. */
static void test_the_pitch_asked_for_is_just_enough(void) {
    S32 bad = 0, tried = 0;
    S32 back, up, alpha;

    for (back = 0; back <= 16000; back += 500) {
        for (up = 0; up <= 6000; up += 250) {
            const T_NEAR_CORNER c = corner(back, up, 0);

            for (alpha = 0; alpha <= FOLLOW_CAM_ALPHA_MAX; alpha += 20) {
                T_NEAR_VIEW v = view_at(alpha);
                S32 clear;

                if (FollowCamNearDepth(&v, &c) >= CLIP)
                    continue;
                clear = FollowCamNearClearPitch(&v, &c);
                FollowCamNearTilt(&v, clear);
                bad += clear <= alpha || FollowCamNearDepth(&v, &c) < CLIP;
                FollowCamNearTilt(&v, clear - 2);
                bad += FollowCamNearDepth(&v, &c) >= CLIP;
                tried++;
            }
        }
    }
    ASSERT_TRUE(tried > 1000);
    ASSERT_EQ_INT(0, bad);
}

/* What no pitch brings past the clip asks for none. */
static void test_a_corner_near_the_hero_asks_for_nothing(void) {
    const T_NEAR_VIEW v = view_at(300);
    const T_NEAR_CORNER c = corner(6000, 6000, 0);

    ASSERT_EQ_INT(0, FollowCamNearClearPitch(&v, &c));
}

/* A wall across the middle of the picture, the left half of which leans past the clip. */
static void test_only_a_polygon_across_the_clip_is_missing(void) {
    const T_NEAR_VIEW v = view_at(300);
    T_NEAR_CORNER wall[4];

    wall[0] = seen_at(&v, -0.5, -0.5, 5000);
    wall[1] = seen_at(&v, 0.5, -0.5, 5000);
    wall[2] = seen_at(&v, 0.5, 0.5, 5000);
    wall[3] = seen_at(&v, -0.5, 0.5, 5000);
    ASSERT_TRUE(FollowCamNearMissing(&v, wall, 4, 0) == 0);

    /* The same with its body's origin past the clip: the whole body is left out. */
    ASSERT_TRUE(fabs(FollowCamNearMissing(&v, wall, 4, 1) - 0.25) < 1e-9);

    wall[0] = seen_at(&v, -0.5, -0.5, 2000);
    wall[3] = seen_at(&v, -0.5, 0.5, 2000);
    ASSERT_TRUE(fabs(FollowCamNearMissing(&v, wall, 4, 0) - 0.25) < 1e-9);

    /* All of it nearer than the clip: nothing of it is left standing to look open. */
    wall[1] = seen_at(&v, 0.5, -0.5, 2000);
    wall[2] = seen_at(&v, 0.5, 0.5, 2000);
    ASSERT_TRUE(FollowCamNearMissing(&v, wall, 4, 0) == 0);
}

static void test_the_back_of_a_wall_is_not_missing(void) {
    const T_NEAR_VIEW v = view_at(300);
    T_NEAR_CORNER wall[3];

    wall[0] = seen_at(&v, -0.5, 0.5, 2000);
    wall[1] = seen_at(&v, 0.5, 0.5, 5000);
    wall[2] = seen_at(&v, 0.5, -0.5, 5000);
    ASSERT_TRUE(FollowCamNearMissing(&v, wall, 3, 0) == 0);
}

/* A polygon that is off the picture, though no one side of the picture has all of it. */
static void test_a_wall_beside_the_picture_is_not_missing(void) {
    const T_NEAR_VIEW v = view_at(300);
    T_NEAR_CORNER wall[3];

    wall[0] = corner(v.Dist * v.CosA + 500, v.Dist * v.SinA, 1500); /* behind the eye */
    wall[1] = seen_at(&v, 1.2, -0.5, 5000);
    wall[2] = seen_at(&v, 1.2, 0.5, 5000);
    ASSERT_TRUE(FollowCamNearMissing(&v, wall, 3, 0) == 0);
    wall[1] = seen_at(&v, 1.2, 0.5, 5000);
    wall[2] = seen_at(&v, 1.2, -0.5, 5000);
    ASSERT_TRUE(FollowCamNearMissing(&v, wall, 3, 0) == 0);
}

/* The share of the picture against a count of the lines of sight that meet the polygon, for
 * triangles of all kinds: across the sides of the picture, and reaching behind the eye. */
static void test_the_share_is_what_a_count_of_the_picture_gives(void) {
    enum { SIDE = 60,
           TRIES = 400 };
    const T_NEAR_VIEW v = view_at(300);
    S32 n, i, j, k, bad = 0, some = 0;

    for (n = 0; n < TRIES; n++) {
        T_NEAR_CORNER c[3];
        double p[3][3], share, front;
        S32 met = 0, past = 0;

        for (k = 0; k < 3; k++) {
            c[k] = corner(pick(0, 16000), pick(0, 6000), pick(-5000, 5000));
            p[k][0] = c[k].Across;
            p[k][1] = c[k].Up * v.CosA - c[k].Back * v.SinA;
            p[k][2] = FollowCamNearDepth(&v, &c[k]);
            past += p[k][2] < CLIP;
        }
        share = FollowCamNearMissing(&v, c, 3, 0);
        /* positive when its corners go round the way of one that faces the eye */
        front = p[0][0] * (p[1][1] * p[2][2] - p[1][2] * p[2][1]) - p[0][1] * (p[1][0] * p[2][2] - p[1][2] * p[2][0]) + p[0][2] * (p[1][0] * p[2][1] - p[1][1] * p[2][0]);
        if (past == 0 || past == 3 || front <= 0) {
            bad += share != 0;
            continue;
        }
        for (i = 0; i < SIDE; i++) {
            for (j = 0; j < SIDE; j++) {
                const double x = ((i + 0.5) * 2 / SIDE - 1) * v.EdgeX, y = ((j + 0.5) * 2 / SIDE - 1) * v.EdgeY;
                S32 in = 0;

                /* The line of sight (x, y, 1) is inside the three planes through the eye and a
                 * side of the triangle. */
                for (k = 0; k < 3; k++) {
                    const double *a = p[k], *b = p[(k + 1) % 3];

                    in += x * (a[1] * b[2] - a[2] * b[1]) + y * (a[2] * b[0] - a[0] * b[2]) + (a[0] * b[1] - a[1] * b[0]) >= 0;
                }
                met += in == 3;
            }
        }
        bad += fabs(share - (double)met / (SIDE * SIDE)) > 0.02;
        some += met > 0;
    }
    ASSERT_TRUE(some > 20);
    ASSERT_EQ_INT(0, bad);
}

int main(void) {
    RUN_TEST(test_the_pitch_asked_for_is_just_enough);
    RUN_TEST(test_a_corner_near_the_hero_asks_for_nothing);
    RUN_TEST(test_only_a_polygon_across_the_clip_is_missing);
    RUN_TEST(test_the_back_of_a_wall_is_not_missing);
    RUN_TEST(test_a_wall_beside_the_picture_is_not_missing);
    RUN_TEST(test_the_share_is_what_a_count_of_the_picture_gives);
    TEST_SUMMARY();
    return test_failures != 0;
}
