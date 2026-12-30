/* Host test for the Auto camera's angle arithmetic (SOURCES/FOLLOWCAM_MATH.H).
 * Header-only: no engine sources to link, runs anywhere with no retail data.
 *
 * The camera's own fixtures live in tests/automation and drive the real engine, so they need
 * retail data and a display and do not run in CI. What is here is the part that can: the two
 * relationships every camera fix so far has turned on, checked over their whole domain rather
 * than at the a few points a scripted run happens to visit.
 */
#include <math.h>
#include "FOLLOWCAM_CFG.H" /* the constants the engine actually runs with */
#include "FOLLOWCAM_MATH.H"
#include "test_harness.h"
#include <math.h>
#include <stdlib.h>

#define TURN 4096
/* Taken from the config header rather than repeated here: the interesting failures are what
 * happens when these two are retuned relative to each other, and a copy would keep testing the
 * pair the engine no longer uses. */
#define SNAP_THRESHOLD FOLLOW_CAM_ROT_THRESHOLD
#define MIN_STEP FOLLOW_CAM_ROT_MIN_STEP

/* The relationship the whole camera rests on: aiming at the angle the camera already holds must
 * leave it there. Three shipped bugs were a writer of BetaCam breaking this, so it is checked for
 * every hero facing against every camera angle rather than sampled. */
static void test_pan_round_trips_for_every_angle(void) {
    S32 hero, beta;
    S32 bad = 0;

    for (hero = 0; hero < TURN && !bad; hero++) {
        for (beta = 0; beta < TURN; beta++) {
            S32 pan = FollowCamPanForAngle(beta, hero);
            if (FollowCamTargetBetaFor(pan, hero) != beta) {
                bad = 1;
                break;
            }
        }
    }
    ASSERT_EQ_INT(0, bad);
}

/* Both directions stay inside the circle, whatever they are handed. A negative or out-of-range
 * angle reaching a renderer is a wrapped view rather than a wrong one, which is harder to spot. */
static void test_angles_stay_within_the_turn(void) {
    S32 i;
    S32 bad = 0;

    for (i = -TURN * 2; i <= TURN * 2 && !bad; i += 7) {
        S32 pan = FollowCamPanForAngle(i, i / 3);
        S32 target = FollowCamTargetBetaFor(i, i / 3);
        if (pan < 0 || pan >= TURN || target < 0 || target >= TURN)
            bad = 1;
    }
    ASSERT_EQ_INT(0, bad);
}

/* The shortest way round, and never the long one. */
static void test_angle_diff_takes_the_short_way(void) {
    ASSERT_EQ_INT(0, FollowCamAngleDiff(100, 100));
    ASSERT_EQ_INT(10, FollowCamAngleDiff(110, 100));
    ASSERT_EQ_INT(-10, FollowCamAngleDiff(100, 110));
    /* Across the wrap: 10 units apart, not 4086. */
    ASSERT_EQ_INT(20, FollowCamAngleDiff(10, 4086));
    ASSERT_EQ_INT(-20, FollowCamAngleDiff(4086, 10));
    /* At the half turn the sign of the subtraction is kept rather than resolved to one
     * direction, so the two ways round are opposites. Both callers share this, which is what
     * matters: a target exactly opposite is approached the same way by each of them. */
    ASSERT_EQ_INT(2048, FollowCamAngleDiff(2048, 0));
    ASSERT_EQ_INT(-2048, FollowCamAngleDiff(0, 2048));
}

static void test_angle_diff_is_always_within_a_half_turn(void) {
    S32 a, b;
    S32 bad = 0;

    for (a = 0; a < TURN && !bad; a += 13) {
        for (b = 0; b < TURN; b += 7) {
            S32 d = FollowCamAngleDiff(a, b);
            /* Both ends inclusive: the half turn is reachable with either sign. */
            if (d < -2048 || d > 2048 || ((b + d) & 4095) != a)
                bad = 1;
        }
    }
    ASSERT_EQ_INT(0, bad);
}

/* Every step is toward the target and never past it. Overshoot would leave the camera
 * approaching from the far side, which reads as a wobble rather than a settle. */
static void test_step_moves_toward_the_target_without_overshooting(void) {
    S32 diff, div;
    S32 bad = 0;

    for (div = 1; div <= 64 && !bad; div++) {
        for (diff = -2048; diff <= 2048; diff++) {
            S32 step = FollowCamRotStep(diff, div, MIN_STEP);
            if (diff == 0)
                continue;
            if ((diff > 0 && (step <= 0 || step > diff)) || (diff < 0 && (step >= 0 || step < diff))) {
                bad = 1;
                break;
            }
        }
    }
    ASSERT_EQ_INT(0, bad);
}

/* The property the minimum step exists for: from anywhere past the snap threshold, repeated
 * stepping closes the gap. The failure it guards against is not a wrong angle but a camera that
 * never arrives, holding the dirty check open and re-rendering the exterior every idle frame, so
 * it is asserted as termination rather than as a value.
 */
static void test_stepping_always_reaches_the_target(void) {
    S32 diff, div;
    S32 worst = 0;
    S32 stuck = 0;

    for (div = 1; div <= 64 && !stuck; div++) {
        for (diff = -2048; diff <= 2048; diff++) {
            S32 left = diff;
            S32 frames = 0;

            if (left > -SNAP_THRESHOLD && left < SNAP_THRESHOLD)
                continue; /* the caller snaps here rather than stepping */

            while (left > SNAP_THRESHOLD || left < -SNAP_THRESHOLD) {
                S32 step = FollowCamRotStep(left, div, MIN_STEP);
                if (step == 0) {
                    stuck = 1; /* would never arrive */
                    break;
                }
                left -= step;
                if (++frames > 4096) {
                    stuck = 1; /* arriving, but not in any useful time */
                    break;
                }
            }
            if (stuck)
                break;
            if (frames > worst)
                worst = frames;
        }
    }

    ASSERT_EQ_INT(0, stuck);
    /* A half turn at the laziest divisor tested is the slow case; well inside a second at 60fps
     * once the caller's snap threshold finishes it off. */
    ASSERT_TRUE(worst < 700);
}

/* THE INTERIOR FOLLOW, which is a step over tiles rather than over angles (FOLLOWCAM_MATH.H's
 * `FollowCamIsoStep`). Same family of failure as the rotation lerp above and a different rule: an
 * isometric view is the tile it is centred on, so "following" there is two integers moving.
 *
 * The one property it must have is the one the classic recentre does not: it never passes the hero.
 * The classic line (`want + (want - now) / 2`) overshoots by design, which a one-off recentre of an
 * off-screen hero can afford and a camera running on consecutive frames cannot -- it would step past
 * him and back, once per tile. */
static void test_iso_step_never_passes_the_target(void) {
    S32 now, want;
    S32 bad = 0;

    for (now = -24; now <= 24 && !bad; now++) {
        for (want = -24; want <= 24; want++) {
            S32 next = FollowCamIsoStep(now, want);

            if (want == now) {
                if (next != now)
                    bad = 1;
            } else if (want > now) {
                if (next <= now || next > want)
                    bad = 1;
            } else if (next >= now || next < want) {
                bad = 1;
            }
            if (bad)
                break;
        }
    }
    ASSERT_EQ_INT(0, bad);
}

/* And it arrives: a gap of any size closes in a handful of frames, because half of what is left is a
 * step and a single tile is never truncated to none. The truncation is the failure that matters -- a
 * camera one brick behind the hero for ever, with the view dirty every frame -- and it is the same
 * failure FollowCamRotStep's own floor exists for. */
static void test_iso_step_arrives_in_a_few_frames(void) {
    S32 gap;
    S32 worst = 0;
    S32 stuck = 0;

    for (gap = -64; gap <= 64; gap++) {
        S32 at = 0;
        S32 frames = 0;

        while (at != gap) {
            S32 next = FollowCamIsoStep(at, gap);
            if (next == at) {
                stuck = 1;
                break;
            }
            at = next;
            if (++frames > 64) {
                stuck = 1;
                break;
            }
        }
        if (stuck)
            break;
        if (frames > worst)
            worst = frames;
    }

    ASSERT_EQ_INT(0, stuck);
    /* 64 tiles is six frames of halving; anything slower than a dozen is a camera a player drives
     * away from rather than one that follows. */
    ASSERT_TRUE(worst <= 12);
}

/* The contrast, stated as a test rather than as a comment: the classic line the follow replaced
 * overshoots, so reusing it here would fail the test above. Pinned on the arithmetic itself --
 * `want + (want - now) / 2` -- because the point is that the two rules are different, not that one
 * of them is a bug in the place it is used. */
static void test_the_classic_recentre_formula_overshoots(void) {
    S32 now = 0, want = 5;

    ASSERT_EQ_INT(7, want + (want - now) / 2);
    ASSERT_TRUE((want + (want - now) / 2) > want);
    /* and the follow's answer stays behind him */
    ASSERT_EQ_INT(2, FollowCamIsoStep(now, want));
}

/* THE PAN AND THE PROJECTION ARE THE SAME ARITHMETIC, and this is the test that says so. The brick
 * lattice is blitted on whole-tile pixels (GRILLE.CPP's `Map2Screen`) while objects and sprites are
 * projected (LPROJISO.CPP), so a camera between two tiles has to move both by one amount or the hero
 * slides across a grid that stands still.
 *
 * `iso_px`/`iso_py` below are `LongProjectPointIso` written out (it subtracts the camera, folds it
 * into two linear terms and adds the projection centre), which is the reference the pan has to
 * match. Checked over a brick's worth of lag in every direction rather than at a few points: the
 * failures are a sign and a shift, and both show up immediately. */
static S32 iso_px(S32 wx, S32 wz, S32 camx, S32 camz) {
    return (3 * ((wx - camx) - (wz - camz))) >> 6;
}

static S32 iso_py(S32 wx, S32 wy, S32 wz, S32 camx, S32 camy, S32 camz) {
    return (6 * (((wx - camx) + (wz - camz))) - 15 * (wy - camy)) >> 8;
}

static void test_iso_pan_matches_the_projection_over_a_brick(void) {
    const S32 brick = 512;
    S32 dx, dy, dz, bad = 0;

    for (dx = -brick; dx <= brick; dx += 17) {
        for (dz = -brick; dz <= brick; dz += 17) {
            for (dy = -brick; dy <= brick; dy += 64) {
                S32 panx = FollowCamIsoPanX(dx, dz);
                S32 pany = FollowCamIsoPanY(dx, dy, dz);

                /* A point on the tile the camera is anchored to, projected with the eye on the tile
                 * and again with it moved by the lag: the difference is the pan, to within the unit
                 * the two integer divisions truncate by. */
                /* `dx`/`dy`/`dz` are the eye's LAG: it sits at the anchor plus them, so the reference
                 * camera is the anchor moved by +d. */
                S32 refx = iso_px(3 * brick, 2 * brick, 3 * brick + dx, 2 * brick + dz) - iso_px(3 * brick, 2 * brick, 3 * brick, 2 * brick);
                S32 refy = iso_py(3 * brick, brick, 2 * brick, 3 * brick + dx, brick + dy, 2 * brick + dz) - iso_py(3 * brick, brick, 2 * brick, 3 * brick, brick, 2 * brick);

                if (panx - refx > 1 || panx - refx < -1)
                    bad++;
                if (pany - refy > 1 || pany - refy < -1)
                    bad++;
            }
        }
    }

    ASSERT_EQ_INT(0, bad);
}

/* And the units it is in: a brick of lag is exactly a brick of picture. `Map2Screen` steps 24 pixels
 * per tile across and 12 per tile down (15 per brick up), so these are the numbers a player sees --
 * a pan of 1 would be a pixel here, not a tile there. */
static void test_iso_pan_is_measured_in_bricks(void) {
    ASSERT_EQ_INT(0, FollowCamIsoPanX(0, 0));
    ASSERT_EQ_INT(0, FollowCamIsoPanY(0, 0, 0));

    /* The eye one brick further along +x, +z, and one brick up: content moves the other way. +x is
     * right and DOWN on an iso screen, so the eye moving +x takes the picture up (the 15-per-brick
     * rise for y is the same sign for the same reason). */
    ASSERT_EQ_INT(-24, FollowCamIsoPanX(512, 0));
    ASSERT_EQ_INT(24, FollowCamIsoPanX(0, 512));
    ASSERT_EQ_INT(-12, FollowCamIsoPanY(0, 0, 512));
    ASSERT_EQ_INT(-12, FollowCamIsoPanY(512, 0, 0));
    ASSERT_EQ_INT(15, FollowCamIsoPanY(0, 256, 0));

    /* Half a brick is half of that, and never a whole one: the point of the exercise. */
    ASSERT_EQ_INT(-12, FollowCamIsoPanX(256, 0));
}

/* An interior glide's length follows its distance: 6 ms a pixel between the setting's floor and the
 * 1.5 s ceiling, and a cut stays a cut. The square root is exact on the pixels that matter. */
static void test_iso_glide_length_follows_the_distance(void) {
    /* Short: the floor (cam_shot_blend_ms). */
    ASSERT_EQ_INT(600, FollowCamIsoGlideMs(0, 0, 600, 6, 1500));
    ASSERT_EQ_INT(600, FollowCamIsoGlideMs(30, 40, 600, 6, 1500)); /* 50 px, 300 ms */
    /* Between: 6 ms a pixel, Euclidean and either sign. */
    ASSERT_EQ_INT(1200, FollowCamIsoGlideMs(120, -160, 600, 6, 1500)); /* 200 px */
    ASSERT_EQ_INT(1200, FollowCamIsoGlideMs(-160, 120, 600, 6, 1500));
    ASSERT_EQ_INT(1014, FollowCamIsoGlideMs(169, 0, 600, 6, 1500));
    ASSERT_EQ_INT(1008, FollowCamIsoGlideMs(120, 118, 600, 6, 1500)); /* sqrt 28324 = 168.3, rounded down */
    /* Long: the ceiling, unless the floor is longer still. */
    ASSERT_EQ_INT(1500, FollowCamIsoGlideMs(3000, 3000, 600, 6, 1500));
    ASSERT_EQ_INT(2000, FollowCamIsoGlideMs(3000, 3000, 2000, 6, 1500));
    /* The largest pan a cube allows does not overflow. */
    ASSERT_EQ_INT(1500, FollowCamIsoGlideMs(0x7fffffff, 0x7fffffff, 600, 6, 1500));
    /* 0 is the cut, whatever the distance. */
    ASSERT_EQ_INT(0, FollowCamIsoGlideMs(300, 0, 0, 6, 1500));
    ASSERT_EQ_INT(0, FollowCamIsoGlideMs(300, 0, -5, 6, 1500));
}

/* The interior follow's anchors (cam_interior_anchor): each corner on its own side, and in every picture
 * the whole of Twinsen inside it and clear of the dialogue box. He is 87 pixels tall above the point the
 * view is on and 6 below, and 25 to each side of it, at 480 lines; the box takes the last 138 lines
 * whatever the picture's height. */
static void test_iso_anchors_keep_him_whole_and_off_the_dialogue(void) {
    static const S32 sizes[][2] = {{640, 480}, {854, 480}, {960, 720}, {1280, 720}, {1920, 1080}, {3440, 1440}, {3840, 2160}};
    S32 i, a, bad = 0;

    ASSERT_EQ_INT(0, FollowCamAnchorShareX(FOLLOW_CAM_ANCHOR_MIDDLE));
    ASSERT_EQ_INT(0, FollowCamAnchorShareY(FOLLOW_CAM_ANCHOR_MIDDLE));

    for (i = 0; i < (S32)(sizeof(sizes) / sizeof(sizes[0])); i++) {
        S32 w = sizes[i][0], h = sizes[i][1];

        for (a = FOLLOW_CAM_ANCHOR_TOP_LEFT; a <= FOLLOW_CAM_ANCHOR_BOTTOM_RIGHT; a++) {
            S32 left = (a == FOLLOW_CAM_ANCHOR_TOP_LEFT || a == FOLLOW_CAM_ANCHOR_BOTTOM_LEFT);
            S32 top = (a == FOLLOW_CAM_ANCHOR_TOP_LEFT || a == FOLLOW_CAM_ANCHOR_TOP_RIGHT);
            S32 x = w / 2 + FollowCamAnchorPx(FollowCamAnchorShareX(a), w);
            S32 y = h / 2 + FollowCamAnchorPx(FollowCamAnchorShareY(a), h);

            /* His side of the picture, by a good way: a sixth of it off the middle at least. */
            if (left ? x > w / 2 - w / 6 : x < w / 2 + w / 6)
                bad++;
            if (top ? y > h / 2 - h / 6 : y < h / 2 + h / 6)
                bad++;
            if (x - 25 * h / 480 < 0 || x + 25 * h / 480 >= w)
                bad++;
            if (y - 87 * h / 480 < 0 || y + 6 * h / 480 >= h - 138)
                bad++;
        }
    }
    ASSERT_EQ_INT(0, bad);

    /* The two sides are as far from the middle as each other, to the pixel, in an odd width too. */
    ASSERT_EQ_INT(-FollowCamAnchorPx(FollowCamAnchorShareX(FOLLOW_CAM_ANCHOR_TOP_LEFT), 853),
                  FollowCamAnchorPx(FollowCamAnchorShareX(FOLLOW_CAM_ANCHOR_TOP_RIGHT), 853));
}

/* Which corner a push of the right stick is for. */
static void test_iso_anchor_stick_corners(void) {
    ASSERT_EQ_INT(FOLLOW_CAM_ANCHOR_TOP_LEFT, FollowCamAnchorStickCorner(-20000, -20000));
    ASSERT_EQ_INT(FOLLOW_CAM_ANCHOR_TOP_RIGHT, FollowCamAnchorStickCorner(20000, -20000));
    ASSERT_EQ_INT(FOLLOW_CAM_ANCHOR_BOTTOM_LEFT, FollowCamAnchorStickCorner(-20000, 20000));
    ASSERT_EQ_INT(FOLLOW_CAM_ANCHOR_BOTTOM_RIGHT, FollowCamAnchorStickCorner(20000, 20000));
    /* The ends of the axes, which are not the same length. */
    ASSERT_EQ_INT(FOLLOW_CAM_ANCHOR_TOP_LEFT, FollowCamAnchorStickCorner(-32768, -32768));
    ASSERT_EQ_INT(FOLLOW_CAM_ANCHOR_BOTTOM_RIGHT, FollowCamAnchorStickCorner(32767, 32767));

    /* Straight up, down or sideways is no corner, nor a thumb's width off it; well off it is one. */
    ASSERT_EQ_INT(0, FollowCamAnchorStickCorner(32767, 0));
    ASSERT_EQ_INT(0, FollowCamAnchorStickCorner(0, -32768));
    ASSERT_EQ_INT(0, FollowCamAnchorStickCorner(-32768, 8000));
    ASSERT_EQ_INT(0, FollowCamAnchorStickCorner(-8000, 32767));
    ASSERT_EQ_INT(FOLLOW_CAM_ANCHOR_BOTTOM_LEFT, FollowCamAnchorStickCorner(-32000, 9000));
    ASSERT_EQ_INT(FOLLOW_CAM_ANCHOR_TOP_RIGHT, FollowCamAnchorStickCorner(9000, -32000));

    /* Two thirds of the way out along the diagonal picks, less does not, and at under a third the
     * stick has been let go. Between the two a held push stays the one it was. */
    ASSERT_EQ_INT(FOLLOW_CAM_ANCHOR_TOP_LEFT, FollowCamAnchorStickCorner(-15500, -15500));
    ASSERT_EQ_INT(0, FollowCamAnchorStickCorner(-15400, -15400));
    ASSERT_EQ_INT(0, FollowCamAnchorStickLetGo(-15400, -15400));
    ASSERT_EQ_INT(0, FollowCamAnchorStickLetGo(7800, -7800));
    ASSERT_EQ_INT(1, FollowCamAnchorStickLetGo(7700, -7700));
    ASSERT_EQ_INT(1, FollowCamAnchorStickLetGo(0, 0));
}

/* A push goes to its corner from anywhere, but from the opposite one it goes back to the middle; two
 * pushes the same way end where one from the middle does. */
static void test_iso_anchor_a_push_back_gives_the_middle(void) {
    static const S32 opposite[] = {-1, FOLLOW_CAM_ANCHOR_BOTTOM_RIGHT, FOLLOW_CAM_ANCHOR_BOTTOM_LEFT,
                                   FOLLOW_CAM_ANCHOR_TOP_RIGHT, FOLLOW_CAM_ANCHOR_TOP_LEFT};
    S32 at, push, bad = 0;

    for (at = FOLLOW_CAM_ANCHOR_MIDDLE; at <= FOLLOW_CAM_ANCHOR_BOTTOM_RIGHT; at++) {
        for (push = FOLLOW_CAM_ANCHOR_TOP_LEFT; push <= FOLLOW_CAM_ANCHOR_BOTTOM_RIGHT; push++) {
            S32 want = (at == opposite[push]) ? FOLLOW_CAM_ANCHOR_MIDDLE : push;

            if (FollowCamAnchorPushed(at, push) != want)
                bad++;
            if (FollowCamAnchorPushed(FollowCamAnchorPushed(at, push), push) != push)
                bad++;
        }
    }
    ASSERT_EQ_INT(0, bad);
}

/* A divisor of zero would be a division fault rather than a slow camera, and the console can set
 * the cvars these come from to anything. */
/* Standing on the target is not a reason to move. Promoting a zero step to the minimum would
 * walk the camera off by that much and back, for ever: the perpetual dirty frame the minimum step
 * exists to prevent, caused by the minimum step. Reachable only if a caller lowers its snap
 * threshold to zero, which is the kind of guarantee this function is meant not to depend on. */
static void test_no_step_when_already_on_target(void) {
    S32 div;

    for (div = 1; div <= 64; div++)
        ASSERT_EQ_INT(0, FollowCamRotStep(0, div, MIN_STEP));
}

/* The same, run as the caller would: from anywhere, with no threshold to hide behind, stepping
 * must come to rest rather than oscillate around the target. */
static void test_stepping_settles_without_a_snap_threshold(void) {
    S32 diff, div;
    S32 bad = 0;

    for (div = 1; div <= 64 && !bad; div++) {
        for (diff = -600; diff <= 600; diff += 7) {
            S32 left = diff;
            S32 frames = 0;

            while (left != 0) {
                left -= FollowCamRotStep(left, div, MIN_STEP);
                if (++frames > 4096) {
                    bad = 1;
                    break;
                }
            }
        }
    }
    ASSERT_EQ_INT(0, bad);
}

static void test_a_zero_divisor_is_survivable(void) {
    ASSERT_EQ_INT(100, FollowCamRotStep(100, 0, MIN_STEP));
    ASSERT_EQ_INT(-100, FollowCamRotStep(-100, -5, MIN_STEP));
}

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* The leash (cam_world_leash). The view is kept as FollowCamWorldReturnStep keeps it, a whole
 * angle and a carry, and he is moved by whole units, as the engine moves him. */
typedef struct {
    S32 view, carry;
} T_LEASH;

static S32 leash_move(T_LEASH *l, S32 dx, S32 dz, S32 length) {
    double r = l->view * (2.0 * M_PI / TURN);
    S32 step = FollowCamLeashStep(dx, dz, (S32)lround(sin(r) * FOLLOW_CAM_LEASH_VIEW),
                                  (S32)lround(cos(r) * FOLLOW_CAM_LEASH_VIEW), length, &l->carry);

    l->view = (l->view + step) & (TURN - 1);
    return step;
}

/* The shortest leash there is, and the one of the default arm at 100. */
#define LEASH_SHORTEST (FOLLOW_CAM_DIST_MIN * 100 / FOLLOW_CAM_WORLD_LEASH_MAX)
#define LEASH_PLAIN 13750

/* He goes one unit of angle after another, all the way round, and the camera looks one way after
 * another: every step turns the view the short way toward where he goes, on either side and
 * coming at the camera as well as leaving it. */
static void test_leash_turns_toward_his_path_in_every_quadrant(void) {
    S32 view, off;
    S32 bad = 0;

    for (view = 0; view < TURN; view += 64) {
        for (off = -2016; off <= 2016; off += 32) {
            double r = (view + off) * (2.0 * M_PI / TURN);
            T_LEASH l = {view, 0};
            S32 step = leash_move(&l, (S32)lround(sin(r) * 400), (S32)lround(cos(r) * 400), LEASH_SHORTEST);

            if (off == 0 ? step != 0 : (off > 0 ? step <= 0 : step >= 0))
                bad++;
        }
    }
    ASSERT_EQ_INT(0, bad);

    /* By hand, a run across a view along +z to either side: 42 over 1400 is 19.6 units. */
    {
        S32 carry = 0;

        ASSERT_EQ_INT(19, FollowCamLeashStep(42, 0, 0, FOLLOW_CAM_LEASH_VIEW, 1400, &carry));
        ASSERT_EQ_INT(556, carry);
        ASSERT_EQ_INT(20, FollowCamLeashStep(42, 0, 0, FOLLOW_CAM_LEASH_VIEW, 1400, &carry));
        carry = 0;
        ASSERT_EQ_INT(-19, FollowCamLeashStep(-42, 0, 0, FOLLOW_CAM_LEASH_VIEW, 1400, &carry));
        ASSERT_EQ_INT(-556, carry);
    }
}

/* Straight away from the camera, straight at it, or nowhere: the view stays, and nothing is
 * earned toward a later turn. */
static void test_leash_leaves_the_view_alone_along_it(void) {
    static const S32 ways[][2] = {{0, 1}, {1, 0}, {0, -1}, {-1, 0}};
    S32 i, d;

    for (i = 0; i < 4; i++) {
        T_LEASH l = {i * 1024, 0};

        for (d = -42; d <= 42; d += 7)
            ASSERT_EQ_INT(0, leash_move(&l, ways[i][0] * d, ways[i][1] * d, LEASH_SHORTEST));
        ASSERT_EQ_INT(0, l.carry);
    }
}

/* Where the view ends for a path walked at 2640 units a second, a run, in updates of `dt`: `path`
 * gives the place on it after so many units. */
static S32 leash_walk(void (*path)(double s, double *x, double *z), S32 view, S32 length, S32 dt, S32 ms) {
    T_LEASH l = {view, 0};
    S32 px = 0, pz = 0;
    S32 t;

    for (t = dt; t <= ms; t += dt) {
        double x, z;

        path(2640.0 * t / 1000, &x, &z);
        leash_move(&l, (S32)floor(x) - px, (S32)floor(z) - pz, length);
        px = (S32)floor(x);
        pz = (S32)floor(z);
    }
    return l.view;
}

static void path_straight(double s, double *x, double *z) {
    *x = 0;
    *z = s;
}

/* A quarter turn, then straight on. */
static void path_bend(double s, double *x, double *z) {
    const double radius = 1500, bend = radius * M_PI / 2;

    if (s < bend) {
        *x = radius * (1 - cos(s / radius));
        *z = radius * sin(s / radius);
    } else {
        *x = radius + (s - bend);
        *z = radius;
    }
}

/* The same path ends on the same angle at any frame rate, and it is the angle the geometry says:
 * along a straight path, tan(angle off it / 2) falls by a factor e for every length of the leash.
 * Within a degree of that, and not closer, because the view he is measured against is a whole
 * angle: half a unit off is nine a few seconds later, for a path almost straight at the camera. */
static void test_leash_follows_the_path_and_not_the_frame_rate(void) {
    static const S32 dts[] = {4, 8, 16, 20, 33, 40};
    static const S32 lengths[] = {LEASH_PLAIN, LEASH_PLAIN / 3, LEASH_PLAIN / 5, LEASH_SHORTEST};
    static const S32 ms = 5280; /* a whole number of updates of every length */
    S32 i, n, off;
    S32 bad = 0;

    for (n = 0; n < 4; n++) {
        for (off = -2000; off <= 2000; off += 100) {
            double want = 2 * atan(tan(off * M_PI / TURN) * exp(-2.64 * ms / lengths[n])) * TURN / (2 * M_PI);
            S32 straight = leash_walk(path_straight, off & (TURN - 1), lengths[n], 16, ms);
            S32 bend = leash_walk(path_bend, off & (TURN - 1), lengths[n], 16, ms);

            if (fabs(FollowCamAngleDiff(straight, 0) - want) > 11)
                bad++;
            for (i = 0; i < (S32)(sizeof(dts) / sizeof(dts[0])); i++) {
                S32 ds = FollowCamAngleDiff(leash_walk(path_straight, off & (TURN - 1), lengths[n], dts[i], ms), straight);
                S32 db = FollowCamAngleDiff(leash_walk(path_bend, off & (TURN - 1), lengths[n], dts[i], ms), bend);

                if (ds < -4 || ds > 4 || db < -4 || db > 4)
                    bad++;
            }
        }
    }
    ASSERT_EQ_INT(0, bad);
}

/* It ends on his path and stays there, from any side: never past it, however short the leash and
 * however far one update carries him, up to what counts as a jump. */
static void test_leash_never_turns_past_his_path(void) {
    static const S32 moves[] = {1, 7, 42, 150, 400, FOLLOW_CAM_TARGET_JUMP, FOLLOW_CAM_TARGET_JUMP * 1414 / 1000};
    S32 off, m, i;
    S32 bad = 0;

    for (m = 0; m < (S32)(sizeof(moves) / sizeof(moves[0])); m++) {
        for (off = -2024; off <= 2024; off += 23) {
            T_LEASH l = {off & (TURN - 1), 0};
            S32 was = off;
            /* 20 leashes' lengths. */
            for (i = LEASH_SHORTEST * 20 / moves[m]; i >= 0; i--) {
                S32 now;

                leash_move(&l, 0, moves[m], LEASH_SHORTEST);
                now = FollowCamAngleDiff(l.view, 0);
                if (off > 0 ? (now < 0 || now > was) : (now > 0 || now < was))
                    bad++;
                was = now;
            }
            if (was < -1 || was > 1)
                bad++;
        }
    }
    ASSERT_EQ_INT(0, bad);
}

/* Giving a scripted shot's yaw back: from any offset to any other, at any laziness, the ease must
 * arrive on the offset it owes and stop there. The pan drift it sits beside stops short whenever
 * what is left is smaller than its divisor, which for a return would leave the camera a degree or
 * two off the angle it was lent at, permanently. */
static void test_easing_a_pan_back_lands_exactly_from_everywhere(void) {
    S32 from, to, div;
    S32 bad = 0;

    for (div = 1; div <= 64 && !bad; div += 3) {
        for (to = 0; to < TURN && !bad; to += 331) {
            for (from = 0; from < TURN; from += 29) {
                S32 pan = from;
                S32 frames = 0;

                while (pan != to) {
                    pan = FollowCamEasePan(pan, to, div, FOLLOW_CAM_RETURN_YAW_MIN_STEP);
                    if (pan < 0 || pan >= TURN || ++frames > TURN) {
                        bad = 1;
                        break;
                    }
                }
                if (bad)
                    break;
                /* And stays: a further frame must not walk it off again. */
                if (FollowCamEasePan(pan, to, div, FOLLOW_CAM_RETURN_YAW_MIN_STEP) != to) {
                    bad = 1;
                    break;
                }
            }
        }
    }
    ASSERT_EQ_INT(0, bad);
}

/* Round the short way, including across the wrap: 106 units to go, not 3990. */
static void test_easing_a_pan_back_takes_the_short_way(void) {
    S32 pan = 4000;
    S32 frames = 0;
    S32 travelled = 0;

    while (pan != 10 && frames < TURN) {
        S32 next = FollowCamEasePan(pan, 10, FOLLOW_CAM_DRIFT_DIVISOR_DEFAULT, FOLLOW_CAM_RETURN_YAW_MIN_STEP);
        S32 moved = FollowCamAngleDiff(next, pan);
        if (moved <= 0)
            break; /* backwards or stalled: the two checks below report it, once */
        travelled += moved;
        pan = next;
        frames++;
    }
    ASSERT_EQ_INT(10, pan);
    ASSERT_EQ_INT(106, travelled);
}

/* The ground walked until cam_world_return, at `setting`, has a pan within `left` units. */
static S32 world_return_ground(S32 pan, S32 left, S32 setting) {
    S32 carry = 0;
    S32 ground = 0;

    while (pan > left && ground < 1000000) {
        pan -= FollowCamEaseStepMs(pan, 4, setting, FOLLOW_CAM_WORLD_RETURN_BRAKE_RATE(setting), &carry);
        ground += 4;
    }
    return ground;
}

/* cam_world_return over its range: every value brings the camera back by the default's curve,
 * over as many times the ground as the value is the default's. With one slowest rate for them
 * all, a quarter turn takes the same ground at every value above about 5700. */
static void test_world_return_stretches_one_curve(void) {
    static const S32 settings[] = {100, 300, 1400, 2800, 5700, 10000, FOLLOW_CAM_WORLD_RETURN_MAX};
    static const S32 shares[] = {50, 10, 5, 0}; /* hundredths of the pan still to go */
    S32 pan, i, s;
    S32 bad = 0;

    for (pan = 1024; pan <= 2048; pan += 1024) {
        for (s = 0; s < (S32)(sizeof(shares) / sizeof(shares[0])); s++) {
            S32 left = pan * shares[s] / 100;
            S32 usual = world_return_ground(pan, left, FOLLOW_CAM_WORLD_RETURN_DEFAULT);

            for (i = 0; i < (S32)(sizeof(settings) / sizeof(settings[0])); i++) {
                S32 want = (S32)((S64)usual * settings[i] / FOLLOW_CAM_WORLD_RETURN_DEFAULT);
                S32 got = world_return_ground(pan, left, settings[i]);
                /* Two updates, or a twentieth: the rate is a whole number, 6 for 6.3 at the top. */
                S32 slack = (want / 20 > 8) ? want / 20 : 8;

                if (got < want - slack || got > want + slack)
                    bad++;
            }
        }
    }
    ASSERT_EQ_INT(0, bad);
}

/* The pitch is the same ease on a value that does not wrap. Over the whole range a shot can
 * author, it must reach the pitch it was lent at and never pass it. */
static void test_easing_a_pitch_back_lands_exactly_and_never_overshoots(void) {
    S32 from, to, div;
    S32 bad = 0;

    for (div = 1; div <= 64 && !bad; div += 3) {
        for (to = FOLLOW_CAM_ALPHA_MIN; to <= FOLLOW_CAM_ALPHA_MAX && !bad; to += 50) {
            for (from = -300; from <= 1000; from += 13) {
                S32 value = from;
                S32 frames = 0;

                while (value != to) {
                    S32 next = FollowCamEaseValue(value, to, div, FOLLOW_CAM_RETURN_PITCH_MIN_STEP);
                    /* Still on the side it started from: passing the target would tilt the
                     * camera through its resting pitch and back. */
                    if ((from < to && next > to) || (from > to && next < to) || ++frames > 4096) {
                        bad = 1;
                        break;
                    }
                    value = next;
                }
                if (bad)
                    break;
            }
        }
    }
    ASSERT_EQ_INT(0, bad);
}

/* How long the timed ease takes to come from `from` units off to `to`, in milliseconds, at one
 * frame time. */
static S32 ease_ms(S32 from, S32 to, S32 dt, S32 tau) {
    S32 left = from;
    S32 carry = 0;
    S32 ms = 0;

    while (left > to && ms < 100000) {
        left -= FollowCamEaseStepMs(left, dt, tau, FOLLOW_CAM_ROT_BRAKE_RATE, &carry);
        ms += dt;
    }
    return ms;
}

/* The same with time not cut into frames: an exponential as far as where its speed is down to the
 * braking speed, and from there an even braking that has stopped two time constants later. */
static double ease_curve_ms(double from, double to, double tau, double brake) {
    double at = brake * tau / 1000;
    double ms = 0;

    if (from > at) {
        if (to >= at)
            return tau * log(from / to);
        ms = tau * log(from / at);
        from = at;
    }
    return ms + 2 * tau * (sqrt(from / at) - sqrt(to / at));
}

/* What the timed ease is for: the same turn takes the same time whatever the frame rate, all the
 * way to its end. The per-frame lerp takes the same number of frames instead, so twice as long at
 * 30 frames a second as at 60. Checked from 250 frames a second down to 10, the longest frame the
 * engine paces by, for a small correction and for a turn, against the curve. */
static void test_timed_ease_takes_the_same_time_at_any_frame_rate(void) {
    static const S32 dts[] = {4, 7, 8, 16, 17, 33, 50, 100};
    static const S32 taus[] = {FOLLOW_CAM_EASE_MS_DEFAULT, 600, 1200};
    static const S32 turns[] = {24, 256, 1024, 2048};
    static const S32 percents[] = {10, 5, 1, 0};
    S32 i, p, t, u;
    S32 bad = 0;

    for (t = 0; t < 3; t++) {
        for (u = 0; u < 4; u++) {
            for (p = 0; p < 4; p++) {
                S32 to = turns[u] * percents[p] / 100;
                double ref = ease_curve_ms(turns[u], to, taus[t], FOLLOW_CAM_ROT_BRAKE_RATE);

                for (i = 0; i < (S32)(sizeof(dts) / sizeof(dts[0])); i++) {
                    /* Within a frame of the curve, and a hundredth of it. */
                    if (fabs(ease_ms(turns[u], to, dts[i], taus[t]) - ref) > dts[i] + ref / 100)
                        bad++;
                }
            }
        }
    }
    ASSERT_EQ_INT(0, bad);
}

/* The end of the ease slows all the way down. No update is longer than the one before it, however
 * short the frame, and the last one with a next to come moves by next to nothing: a camera held to
 * a slowest speed crawls at that speed and stops dead. On thousandths, where a step is not rounded
 * to a unit. */
static void test_timed_ease_slows_to_a_stop(void) {
    static const S32 dts[] = {2, 7, 16, 33};
    static const S32 taus[] = {FOLLOW_CAM_EASE_MS_DEFAULT, 600, 1200};
    S32 d, t;

    for (d = 0; d < 4; d++) {
        for (t = 0; t < 3; t++) {
            S32 left = 1500 * 1000, none = 0;
            S32 was = left, last = 0;
            S32 faster = 0;

            while (left) {
                S32 before = left, step;

                FollowCamEaseVectorMs(&left, &none, &none, dts[d], taus[t], FOLLOW_CAM_TARGET_BRAKE_RATE);
                step = before - left;
                if (step > was + 2) /* two thousandths of a unit: the rounding of one step */
                    faster++;
                was = step;
                if (left)
                    last = step;
            }
            ASSERT_EQ_INT(0, faster);
            /* An even braking covers three quarters of this in the update before its last. */
            ASSERT_TRUE(last <= (S64)FOLLOW_CAM_TARGET_BRAKE_RATE * dts[d] * dts[d] / taus[t] + dts[d]);
        }
    }
}

/* From any distance, at any frame time and time constant, no step is away from the target or
 * past it, and repeated stepping arrives and stays. A frame far longer than the time constant
 * included: that is where a plain dt / tau overshoots. A step may be nothing at all on a short
 * frame, since what it earned is carried, so arriving is asserted as time and not per step. */
static void test_timed_ease_lands_exactly_and_never_overshoots(void) {
    static const S32 taus[] = {1, 50, 300, 600, 5000};
    S32 t, dt, diff;
    S32 bad = 0;

    for (t = 0; t < (S32)(sizeof(taus) / sizeof(taus[0])) && !bad; t++) {
        for (dt = 1; dt <= 1000 && !bad; dt += (dt < 100) ? 3 : 150) {
            for (diff = -2048; diff <= 2048; diff += 7) {
                S32 left = diff;
                S32 carry = 0;
                S32 ms = 0;

                while (left != 0) {
                    S32 step = FollowCamEaseStepMs(left, dt, taus[t], FOLLOW_CAM_ROT_BRAKE_RATE, &carry);
                    if ((left > 0 && (step < 0 || step > left)) || (left < 0 && (step > 0 || step < left))) {
                        bad = 1;
                        break;
                    }
                    left -= step;
                    ms += dt;
                    /* It ends when the curve does, but for a frame and the rounding of short ones. */
                    if (ms > ease_curve_ms(abs(diff), 0, taus[t], FOLLOW_CAM_ROT_BRAKE_RATE) * 1.1 + dt + 2) {
                        bad = 1;
                        break;
                    }
                }
                if (bad)
                    break;
                if (FollowCamEaseStepMs(0, dt, taus[t], FOLLOW_CAM_ROT_BRAKE_RATE, &carry) != 0 || carry != 0)
                    bad = 1;
            }
        }
    }
    ASSERT_EQ_INT(0, bad);
}

/* No time gone by is no move, however far there is to go: the first update after the clock is
 * restarted must not spend a step. And the settings these come from can be set to anything from
 * the console. */
static void test_timed_ease_waits_without_time_and_survives_bad_settings(void) {
    S32 carry = 0;

    ASSERT_EQ_INT(0, FollowCamEaseStepMs(1024, 0, 300, FOLLOW_CAM_ROT_BRAKE_RATE, &carry));
    ASSERT_EQ_INT(0, FollowCamEaseStepMs(-1024, -16, 300, FOLLOW_CAM_ROT_BRAKE_RATE, &carry));
    ASSERT_EQ_INT(0, carry);
    ASSERT_EQ_INT(1024, FollowCamEaseStepMs(1024, 16, 0, FOLLOW_CAM_ROT_BRAKE_RATE, &carry));
    ASSERT_EQ_INT(-1024, FollowCamEaseStepMs(-1024, 16, -300, FOLLOW_CAM_ROT_BRAKE_RATE, &carry));
    /* A distance the look-at point can trail by, at the longest frame and time constant. */
    ASSERT_EQ_INT(1980, FollowCamEaseStepMs(100000, 100, 5000, FOLLOW_CAM_TARGET_BRAKE_RATE, &carry));
    ASSERT_EQ_INT(198, carry);
    /* What is carried is for the direction it was earned in, and is dropped on a turn back. */
    ASSERT_EQ_INT(-1980, FollowCamEaseStepMs(-100000, 100, 5000, FOLLOW_CAM_TARGET_BRAKE_RATE, &carry));
    ASSERT_EQ_INT(-198, carry);
}

/* A braking speed of nothing still arrives: one unit to go, a long time constant and a short frame
 * earn no thousandths at all, and the camera would sit a unit off for ever. */
static void test_timed_ease_arrives_with_no_braking_speed_asked_for(void) {
    S32 left = 1;
    S32 carry = 0;
    S32 ms = 0;

    while (left != 0 && ms < 5000) {
        left -= FollowCamEaseStepMs(left, 1, 5000, 0, &carry);
        ms++;
    }
    ASSERT_EQ_INT(0, left);
}

/* What the look-at point trails by has a direction, and closes along it: from any lag, at any frame
 * time and time constant, every axis arrives on the same update, no step is away from the target or
 * past it, and the way there is a straight line to within a unit. */
static void test_vector_ease_goes_straight_and_lands_every_axis_together(void) {
    static const S32 lags[][3] = {{1500, 0, -125}, {-125, 0, 1500}, {-700, 300, 700}, {3, -2000, 40}, {0, 0, -250}, {1, 1, 1}};
    static const S32 dts[] = {2, 7, 16, 33, 100};
    static const S32 taus[] = {50, 300, 600, 1200, 5000};
    S32 l, d, t;
    S32 bad = 0;

    for (l = 0; l < (S32)(sizeof(lags) / sizeof(lags[0])); l++) {
        double fx = lags[l][0], fy = lags[l][1], fz = lags[l][2];
        double from = sqrt(fx * fx + fy * fy + fz * fz);

        for (d = 0; d < (S32)(sizeof(dts) / sizeof(dts[0])); d++) {
            for (t = 0; t < (S32)(sizeof(taus) / sizeof(taus[0])); t++) {
                S32 lag[3] = {lags[l][0] * 1000, lags[l][1] * 1000, lags[l][2] * 1000};
                double was = from;
                S32 updates = 0;

                while (lag[0] || lag[1] || lag[2]) {
                    double x, y, z, along, off;
                    S32 a;

                    FollowCamEaseVectorMs(&lag[0], &lag[1], &lag[2], dts[d], taus[t], FOLLOW_CAM_TARGET_BRAKE_RATE);
                    x = lag[0] / 1000.0, y = lag[1] / 1000.0, z = lag[2] / 1000.0;
                    /* Along the line it started on, and beside it. */
                    along = (x * fx + y * fy + z * fz) / from;
                    off = sqrt(fabs(x * x + y * y + z * z - along * along));
                    if (along < 0 || along >= was || off > 1 || ++updates > 100000)
                        bad++;
                    was = along;
                    /* No axis is home while another is more than a unit away. */
                    for (a = 0; a < 3; a++) {
                        if (lags[l][a] && !lag[a] && along > from / abs(lags[l][a]))
                            bad++;
                    }
                    if (bad)
                        break;
                }
            }
        }
    }
    ASSERT_EQ_INT(0, bad);
}

/* The control for the test above, on a lag from a play test (1500 by -125 at 600 ms): with an ease
 * per axis the short one is home more than half a second before the long one. Together they take as
 * long as their length does on its own. */
static void test_vector_ease_takes_the_time_of_its_length(void) {
    static const S32 dts[] = {7, 16, 33};
    S32 i;

    for (i = 0; i < 3; i++) {
        S32 dt = dts[i];
        S32 x = 1500, z = -125, length = 1505; /* the two eased apart, and their length */
        S32 carryX = 0, carryZ = 0, carry = 0;
        S32 lagX = 1500 * 1000, lagY = 0, lagZ = -125 * 1000;
        S32 xMs = 0, zMs = 0, lengthMs = 0, vectorMs = 0;

        while (x || z) {
            xMs += x ? dt : 0;
            zMs += z ? dt : 0;
            x += FollowCamEaseStepMs(-x, dt, 600, FOLLOW_CAM_TARGET_BRAKE_RATE, &carryX);
            z += FollowCamEaseStepMs(-z, dt, 600, FOLLOW_CAM_TARGET_BRAKE_RATE, &carryZ);
        }
        while (length) {
            length -= FollowCamEaseStepMs(length, dt, 600, FOLLOW_CAM_TARGET_BRAKE_RATE, &carry);
            lengthMs += dt;
        }
        while (lagX || lagZ) {
            FollowCamEaseVectorMs(&lagX, &lagY, &lagZ, dt, 600, FOLLOW_CAM_TARGET_BRAKE_RATE);
            vectorMs += dt;
        }
        ASSERT_TRUE(xMs - zMs > 500);
        ASSERT_TRUE(abs(vectorMs - lengthMs) <= dt);
    }
}

/* No time gone by moves nothing, and a lag of nothing stays nothing. */
static void test_vector_ease_waits_without_time_and_stays_home(void) {
    S32 x = 1500000, y = 0, z = -125000;

    FollowCamEaseVectorMs(&x, &y, &z, 0, 600, FOLLOW_CAM_TARGET_BRAKE_RATE);
    ASSERT_EQ_INT(1500000, x);
    ASSERT_EQ_INT(-125000, z);
    x = z = 0;
    FollowCamEaseVectorMs(&x, &y, &z, 16, 600, FOLLOW_CAM_TARGET_BRAKE_RATE);
    ASSERT_EQ_INT(0, x);
    ASSERT_EQ_INT(0, y);
    ASSERT_EQ_INT(0, z);
}

/* A blend into or out of a scripted shot starts on the view it leaves and ends on the one it
 * goes to, exactly, and never goes outside the two on the way. Eased in and out: it starts and
 * stops slowly, and is half way at half time. */
static void test_blend_weight_starts_ends_and_rises(void) {
    S32 ms, prev = -1;
    S32 bad = 0;

    ASSERT_EQ_INT(0, FollowCamBlendWeight(0, 600));
    ASSERT_EQ_INT(500, FollowCamBlendWeight(300, 600));
    ASSERT_EQ_INT(1000, FollowCamBlendWeight(600, 600));
    ASSERT_EQ_INT(1000, FollowCamBlendWeight(601, 600));
    /* No length is a cut, and so is a time before the start. */
    ASSERT_EQ_INT(1000, FollowCamBlendWeight(0, 0));
    ASSERT_EQ_INT(0, FollowCamBlendWeight(-16, 600));
    /* Slow at both ends: the first and last 16 ms frames move less than a middle one. */
    ASSERT_TRUE(FollowCamBlendWeight(16, 600) < FollowCamBlendWeight(316, 600) - FollowCamBlendWeight(300, 600));
    ASSERT_TRUE(1000 - FollowCamBlendWeight(584, 600) < FollowCamBlendWeight(316, 600) - FollowCamBlendWeight(300, 600));

    for (ms = 0; ms <= FOLLOW_CAM_SHOT_BLEND_MS_MAX; ms++) {
        S32 w = FollowCamBlendWeight(ms, FOLLOW_CAM_SHOT_BLEND_MS_MAX);
        if (w < prev || w < 0 || w > 1000)
            bad = 1;
        prev = w;
    }
    ASSERT_EQ_INT(0, bad);
}

/* The arm's length as the engine asks for it. */
static S32 pitch_zoom_dist(S32 dist, S32 alpha) {
    return FollowCamPitchZoomDist(dist, alpha, FOLLOW_CAM_ALPHA_MIN, FOLLOW_CAM_PITCH_ZOOM_FULL,
                                  FOLLOW_CAM_PITCH_ZOOM_NEAREST, FOLLOW_CAM_PITCH_ZOOM_LOW_PERCENT);
}

/* The arm follows the pitch: the player's zoom from the resting pitch up, so nothing changes for
 * a camera nobody tilted down, and never longer. Below, every unit of pitch lower is as near or
 * nearer. And his zoom still counts at every pitch: a longer one is never the shorter arm. */
static void test_pitch_zoom_shortens_the_arm_only_below_the_resting_pitch(void) {
    S32 dist, alpha;
    S32 bad = 0;

    for (dist = FOLLOW_CAM_DIST_MIN; dist <= FOLLOW_CAM_DIST_MAX; dist += 50) {
        S32 prev = 0;
        /* From flatter than any shot to straight down, not only what the player can tilt to. */
        for (alpha = -200; alpha <= 1024; alpha++) {
            S32 arm = pitch_zoom_dist(dist, alpha);
            if (arm > dist || arm < prev || (alpha >= FOLLOW_CAM_PITCH_ZOOM_FULL && arm != dist))
                bad++;
            if (dist <= FOLLOW_CAM_PITCH_ZOOM_NEAREST ? arm != dist : arm < FOLLOW_CAM_PITCH_ZOOM_NEAREST)
                bad++;
            if (arm < pitch_zoom_dist(dist - 50, alpha))
                bad++;
            prev = arm;
        }
        if (dist > FOLLOW_CAM_PITCH_ZOOM_NEAREST + 50 && pitch_zoom_dist(dist, FOLLOW_CAM_ALPHA_MIN) >= dist)
            bad++; /* and at the lowest pitch it is nearer */
    }
    ASSERT_EQ_INT(0, bad);
}

/* No jolt on the way: a unit of pitch is never more than a hundredth of the arm, and the arm
 * starts and stops moving gently at the two ends of the range. */
static void test_pitch_zoom_has_no_jump(void) {
    S32 alpha, most = 0;
    S32 low = FOLLOW_CAM_ALPHA_MIN, full = FOLLOW_CAM_PITCH_ZOOM_FULL, mid = (low + full) / 2;

    for (alpha = low; alpha <= full; alpha++) {
        S32 step = pitch_zoom_dist(FOLLOW_CAM_DIST_MAX, alpha) - pitch_zoom_dist(FOLLOW_CAM_DIST_MAX, alpha - 1);
        if (step > most)
            most = step;
    }
    ASSERT_TRUE(most > 0 && most <= FOLLOW_CAM_DIST_MAX / 100);
    ASSERT_TRUE(pitch_zoom_dist(FOLLOW_CAM_DIST_MAX, low + 5) - pitch_zoom_dist(FOLLOW_CAM_DIST_MAX, low) < most);
    ASSERT_TRUE(pitch_zoom_dist(FOLLOW_CAM_DIST_MAX, full) - pitch_zoom_dist(FOLLOW_CAM_DIST_MAX, full - 5) < most);
    /* Half way down it is half way in. */
    ASSERT_EQ_INT((pitch_zoom_dist(FOLLOW_CAM_DIST_MAX, low) + FOLLOW_CAM_DIST_MAX) / 2, pitch_zoom_dist(FOLLOW_CAM_DIST_MAX, mid));
}

/* The blended values: the ends are the two views, an angle goes the short way round and stays
 * inside the turn, and a world position as far as a scene is wide does not overflow. */
static void test_blend_values_take_the_short_way_and_do_not_overflow(void) {
    ASSERT_EQ_INT(1000, FollowCamBlendValue(1000, 9000, 0));
    ASSERT_EQ_INT(9000, FollowCamBlendValue(1000, 9000, 1000));
    ASSERT_EQ_INT(5000, FollowCamBlendValue(1000, 9000, 500));
    ASSERT_EQ_INT(-5000, FollowCamBlendValue(-1000, -9000, 500));
    ASSERT_EQ_INT(65536, FollowCamBlendValue(0, 65536, 1000));

    ASSERT_EQ_INT(4000, FollowCamBlendAngle(4000, 100, 0));
    ASSERT_EQ_INT(100, FollowCamBlendAngle(4000, 100, 1000));
    ASSERT_EQ_INT(2, FollowCamBlendAngle(4000, 100, 500)); /* across 0, not back round through 2048 */
    ASSERT_EQ_INT(2, FollowCamBlendAngle(100, 4000, 500));
    ASSERT_EQ_INT(4049, FollowCamBlendAngle(100, 4000, 750));
    ASSERT_EQ_INT(3072, FollowCamBlendAngle(-1024, -1024, 500));
}

/* A shot from below writes its pitch as just under a whole turn. A blend to it, and the return from
 * it, dip through level, and never go up over the hero's head and down the other side. */
static void test_a_pitch_from_below_is_met_through_level(void) {
    S32 pitch = 4095;
    S32 w, i;
    S32 bad = 0;

    for (w = 0; w <= 1000; w++) {
        S32 a = FollowCamAngleDiff(FollowCamBlendAngle(315, 3919, w), 0);
        if (a > 315 || a < 3919 - 4096)
            bad++;
    }
    ASSERT_EQ_INT(0, bad);

    for (i = 0; i < 500 && pitch != 315; i++) {
        pitch = FollowCamEasePan(pitch, 315, 16, 1);
        if (FollowCamAngleDiff(pitch, 0) > 315 || FollowCamAngleDiff(pitch, 0) < -1)
            bad++;
    }
    ASSERT_EQ_INT(315, pitch);
    ASSERT_EQ_INT(0, bad);
}

/* What a blend adds to the pitch on its way: nothing at either end, so both views are met as they
 * are, all of it in the middle and never more, up once and down once. */
static void test_blend_rise_is_nothing_at_the_ends(void) {
    S32 w, rise, prev;
    S32 bad = 0;

    for (rise = 0; rise <= FOLLOW_CAM_BLEND_RISE_MAX; rise += 25) {
        ASSERT_EQ_INT(0, FollowCamBlendRiseAt(rise, 0));
        ASSERT_EQ_INT(rise, FollowCamBlendRiseAt(rise, 500));
        ASSERT_EQ_INT(0, FollowCamBlendRiseAt(rise, 1000));
        prev = 0;
        for (w = 1; w <= 1000; w++) {
            S32 at = FollowCamBlendRiseAt(rise, w);
            if (at < 0 || at > rise || (w <= 500 ? at < prev : at > prev))
                bad++;
            prev = at;
        }
    }
    ASSERT_EQ_INT(0, bad);
}

/* The way round to an end that moves: the short way at first, then the side the blend has taken,
 * past half a turn and past a whole one. */
static void test_blend_turn_keeps_to_the_side_it_took(void) {
    S32 from, i, turned;
    S32 bad = 0;

    ASSERT_EQ_INT(196, FollowCamBlendTurn(4000, 100, 0));
    ASSERT_EQ_INT(-196, FollowCamBlendTurn(100, 4000, 0));
    ASSERT_EQ_INT(0, FollowCamBlendTurn(-1024, 3072, 0));
    /* Exactly opposite, the side is the one every other turn of the camera takes. */
    ASSERT_EQ_INT(FollowCamAngleDiff(952, 3000), FollowCamBlendTurn(3000, 952, 0));
    ASSERT_EQ_INT(FollowCamAngleDiff(3000, 952), FollowCamBlendTurn(952, 3000, 0));

    /* The camera in front of the hero, who turns a little and back: the short way is the other
     * one from here on, and a view half way there would jump by half a turn. */
    ASSERT_EQ_INT(2040, FollowCamBlendTurn(0, 2040, 0));
    ASSERT_EQ_INT(2060, FollowCamBlendTurn(0, 2060, 2040));
    ASSERT_EQ_INT(2040, FollowCamBlendTurn(0, 2040, 2060));
    ASSERT_EQ_INT(-2036, FollowCamBlendTurn(0, 2060, 0));
    ASSERT_EQ_INT(-2056, FollowCamBlendTurn(0, 2040, -2036));

    /* Two whole turns either way, from every angle: it goes on by each step and by no more. */
    for (from = 0; from < 4096; from += 61) {
        for (turned = 0, i = 0; i < 128; i++) {
            S32 t = FollowCamBlendTurn(from, from + (i + 1) * 64, turned);
            if (t != turned + 64)
                bad = 1;
            turned = t;
        }
        for (turned = 0, i = 0; i < 128; i++) {
            S32 t = FollowCamBlendTurn(from, (from - (i + 1) * 64) & 4095, turned);
            if (t != turned - 64)
                bad = 1;
            turned = t;
        }
    }
    ASSERT_EQ_INT(0, bad);
}

/* The rise asked for a place on the way adds what that place needs there, and not much more. */
static void test_blend_rise_for_a_place_is_enough_there(void) {
    S32 w, need;
    S32 bad = 0;

    for (w = 1; w < 1000; w++) {
        for (need = 1; need <= 800; need += 7) {
            S32 rise = FollowCamBlendRiseFor(need, w);
            if (FollowCamBlendRiseAt(rise, w) < need || FollowCamBlendRiseAt(rise - 1, w) > need)
                bad++;
        }
    }
    ASSERT_EQ_INT(0, bad);

    ASSERT_EQ_INT(0, FollowCamBlendRiseFor(0, 500));
    ASSERT_EQ_INT(0, FollowCamBlendRiseFor(-10, 500));
    /* No rise adds anything at the ends. */
    ASSERT_EQ_INT(0, FollowCamBlendRiseFor(300, 0));
    ASSERT_EQ_INT(0, FollowCamBlendRiseFor(300, 1000));
}

int main(void) {
    RUN_TEST(test_pan_round_trips_for_every_angle);
    RUN_TEST(test_angles_stay_within_the_turn);
    RUN_TEST(test_angle_diff_takes_the_short_way);
    RUN_TEST(test_angle_diff_is_always_within_a_half_turn);
    RUN_TEST(test_step_moves_toward_the_target_without_overshooting);
    RUN_TEST(test_stepping_always_reaches_the_target);
    RUN_TEST(test_no_step_when_already_on_target);
    RUN_TEST(test_stepping_settles_without_a_snap_threshold);
    RUN_TEST(test_leash_turns_toward_his_path_in_every_quadrant);
    RUN_TEST(test_leash_leaves_the_view_alone_along_it);
    RUN_TEST(test_leash_follows_the_path_and_not_the_frame_rate);
    RUN_TEST(test_leash_never_turns_past_his_path);
    RUN_TEST(test_a_zero_divisor_is_survivable);
    RUN_TEST(test_easing_a_pan_back_lands_exactly_from_everywhere);
    RUN_TEST(test_easing_a_pan_back_takes_the_short_way);
    RUN_TEST(test_world_return_stretches_one_curve);
    RUN_TEST(test_easing_a_pitch_back_lands_exactly_and_never_overshoots);
    RUN_TEST(test_timed_ease_takes_the_same_time_at_any_frame_rate);
    RUN_TEST(test_timed_ease_slows_to_a_stop);
    RUN_TEST(test_timed_ease_lands_exactly_and_never_overshoots);
    RUN_TEST(test_timed_ease_waits_without_time_and_survives_bad_settings);
    RUN_TEST(test_timed_ease_arrives_with_no_braking_speed_asked_for);
    RUN_TEST(test_vector_ease_goes_straight_and_lands_every_axis_together);
    RUN_TEST(test_vector_ease_takes_the_time_of_its_length);
    RUN_TEST(test_vector_ease_waits_without_time_and_stays_home);
    RUN_TEST(test_blend_weight_starts_ends_and_rises);
    RUN_TEST(test_pitch_zoom_shortens_the_arm_only_below_the_resting_pitch);
    RUN_TEST(test_pitch_zoom_has_no_jump);
    RUN_TEST(test_blend_values_take_the_short_way_and_do_not_overflow);
    RUN_TEST(test_a_pitch_from_below_is_met_through_level);
    RUN_TEST(test_blend_rise_is_nothing_at_the_ends);
    RUN_TEST(test_blend_rise_for_a_place_is_enough_there);
    RUN_TEST(test_blend_turn_keeps_to_the_side_it_took);
    RUN_TEST(test_iso_step_never_passes_the_target);
    RUN_TEST(test_iso_step_arrives_in_a_few_frames);
    RUN_TEST(test_the_classic_recentre_formula_overshoots);
    RUN_TEST(test_iso_pan_matches_the_projection_over_a_brick);
    RUN_TEST(test_iso_pan_is_measured_in_bricks);
    RUN_TEST(test_iso_glide_length_follows_the_distance);
    RUN_TEST(test_iso_anchors_keep_him_whole_and_off_the_dialogue);
    RUN_TEST(test_iso_anchor_stick_corners);
    RUN_TEST(test_iso_anchor_a_push_back_gives_the_middle);
    TEST_SUMMARY();
    return test_failures != 0;
}
