/* Host test for what of the hero scenery covers, the question cam_obstruct asks before it looks
 * over it (SOURCES/FOLLOWCAM_COVER.H). Header-only: no engine sources to link, runs anywhere with
 * no retail data. tests/automation/test_followcam_thin.sh drives the engine past a real lamp post.
 */
#include "FOLLOWCAM_CFG.H" /* the share the engine asks for */
#include "FOLLOWCAM_COVER.H"
#include "test_harness.h"

#include <math.h>

#define DIST 13750 /* the Auto camera at rest */
#define HALF 250   /* Twinsen's box */
#define TALL 1240

/* The eye is at the origin, looking down at him from 26 degrees; the picture's right is X. */
static T_COVER_VEC feet(void) {
    T_COVER_VEC v;

    v.X = 0;
    v.Y = -6000;
    v.Z = -12350;
    return v;
}

static T_COVER grid(void) {
    const T_COVER_VEC at = feet();
    T_COVER g;

    FollowCamCoverStart(&g, &at, 1, 0, HALF, TALL);
    return g;
}

/* A place `x` beside him and `y` over his feet, `far` of the way from the eye to him. */
static T_COVER_VEC place(double x, double y, double far_) {
    const T_COVER_VEC at = feet();
    T_COVER_VEC v;

    v.X = (at.X + x) * far_;
    v.Y = (at.Y + y) * far_;
    v.Z = at.Z * far_;
    return v;
}

/* An upright board from x0 to x1 beside him, taller than him, as he sees it from there. */
static void board(T_COVER *g, double x0, double x1, double far_) {
    T_COVER_VEC p[4];

    p[0] = place(x0, -500, far_);
    p[1] = place(x1, -500, far_);
    p[2] = place(x1, TALL + 500, far_);
    p[3] = place(x0, TALL + 500, far_);
    FollowCamCoverPolygon(g, p, 4);
}

static U32 seed = 1;

static double pick(double lo, double hi) {
    seed = seed * 1103515245u + 12345u;
    return lo + (hi - lo) * ((seed >> 16) & 0x7fff) / 32767.0;
}

/* A post half as wide as he is, as the camera sees it, hides half of him at most: never enough. */
static void test_a_post_is_not_looked_over(void) {
    S32 x;

    for (x = -900; x <= 900; x += 10) {
        T_COVER g = grid();

        board(&g, x, x + HALF, 0.8);
        ASSERT_TRUE(FollowCamCoverMost(&g) <= FOLLOW_CAM_COVER_SHARE);
    }
}

/* A wall he is behind hides all of him, one he is half behind enough of him, and one he has yet
 * to reach none. */
static void test_a_wall_is(void) {
    T_COVER g = grid();

    ASSERT_EQ_INT(0, FollowCamCoverMost(&g));
    board(&g, -3000, 3000, 0.5);
    ASSERT_EQ_INT(100, FollowCamCoverMost(&g));

    g = grid();
    board(&g, 0, 3000, 0.5);
    ASSERT_EQ_INT(50, FollowCamCoverShare(&g, 0));
    ASSERT_TRUE(FollowCamCoverMost(&g) > FOLLOW_CAM_COVER_SHARE); /* a step to that side would hide more */

    g = grid();
    board(&g, HALF * 2, 3000, 0.5);
    ASSERT_EQ_INT(0, FollowCamCoverShare(&g, 0));
}

/* What is past him or behind the eye covers nothing. */
static void test_only_what_is_between(void) {
    T_COVER g = grid();

    board(&g, -3000, 3000, 1.05);
    board(&g, -3000, 3000, -0.5);
    ASSERT_EQ_INT(0, FollowCamCoverMost(&g));
    board(&g, -3000, 3000, 0.95);
    ASSERT_EQ_INT(100, FollowCamCoverMost(&g));
}

/* The spots a triangle in front of the eye covers are the ones inside its outline in the picture
 * and further off than it is, whichever way round it is given; and the test that leaves a polygon
 * out for being off to one side leaves out none that covers a spot. */
static void test_against_the_picture(void) {
    S32 n, covered = 0, wrong = 0, lost = 0;

    for (n = 0; n < 4000; n++) {
        T_COVER g = grid(), back = grid();
        T_COVER_VEC p[3];
        S32 row, col, i, any = 0;

        for (i = 0; i < 3; i++)
            p[i] = place(pick(-1500, 1500), pick(-1000, 2500), pick(0.1, 1.3));
        FollowCamCoverTriangle(&g, &p[0], &p[1], &p[2]);
        FollowCamCoverTriangle(&back, &p[2], &p[1], &p[0]);

        for (row = 0; row < FOLLOW_CAM_COVER_ROWS; row++) {
            for (col = 0; col < FOLLOW_CAM_COVER_COLS; col++) {
                const T_COVER_VEC *s = &g.Spot[row][col];
                const double x = s->X / -s->Z, y = s->Y / -s->Z;
                double side[3], whole, nearer;
                S32 in;

                for (i = 0; i < 3; i++) {
                    const T_COVER_VEC *a = &p[i], *b = &p[(i + 1) % 3];

                    side[i] = (b->X / -b->Z - a->X / -a->Z) * (y - a->Y / -a->Z) - (b->Y / -b->Z - a->Y / -a->Z) * (x - a->X / -a->Z);
                }
                whole = side[0] + side[1] + side[2];
                in = (side[0] > 0 && side[1] > 0 && side[2] > 0) || (side[0] < 0 && side[1] < 0 && side[2] < 0);
                /* one over the distance is linear across the picture */
                nearer = (side[1] / -p[0].Z + side[2] / -p[1].Z + side[0] / -p[2].Z) / whole;
                in = in && nearer > 1 / -s->Z;
                covered += in;
                any |= in;
                wrong += in != g.Covered[row][col] || in != back.Covered[row][col];
            }
        }
        lost += any && FollowCamCoverMisses(&g, p, 3);
    }
    ASSERT_TRUE(covered > 5000);
    ASSERT_TRUE(wrong <= covered / 1000); /* a spot on the outline may fall either way */
    ASSERT_EQ_INT(0, lost);
}

int main(void) {
    RUN_TEST(test_a_post_is_not_looked_over);
    RUN_TEST(test_a_wall_is);
    RUN_TEST(test_only_what_is_between);
    RUN_TEST(test_against_the_picture);
    TEST_SUMMARY();
    return test_failures != 0;
}
