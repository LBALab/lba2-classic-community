#ifndef FOLLOWCAM_MATH_H
#define FOLLOWCAM_MATH_H

#include <SYSTEM/ADELINE_TYPES.H>

#include "FOLLOWCAM_CFG.H" /* the interior follow's anchors */

/* The Auto camera's angle arithmetic, in one place and free of engine state.
 *
 * Angles are 4096 units to the turn. Two of the three functions here express a
 * single relationship, which the camera code has repeated inline at every site
 * that aims the camera at the hero:
 *
 *   BetaCam = (2048 - (AddBetaCam + heroBeta)) & 4095
 *
 * `BetaCam` is a world angle and `AddBetaCam` is an offset from the hero's
 * facing, so the pair only agree while something maintains that rule. Every
 * writer of `BetaCam` that leaves `AddBetaCam` alone creates a difference the
 * follow update reads as catch-up owed and spends, which is where the camera's
 * snapping bugs have come from. Solving the rule for the current angle is what
 * hands the camera to the follow update without anything owed.
 *
 * The host test in tests/camera/test_followcam_math.cpp checks the round trip
 * over every angle pair, and that the lerp always converges.
 */

/* Shortest way round: the signed difference between two angles, in [-2048, 2048].
 * Written out at several sites before this, each doing its own pair of wraps.
 *
 * Both inputs are expected already inside the turn, which is what every caller
 * holds. The half turn keeps the sign of the subtraction rather than resolving
 * one way, so a target exactly opposite is approached in the direction the
 * arithmetic fell out at, and the two callers agree with each other. Masking the
 * subtraction first would look tidier and would flip that direction at the
 * antipode, on exactly the 2048 pairs where the two are furthest apart. */
static inline S32 FollowCamAngleDiff(S32 to, S32 from) {
    S32 d = to - from;
    if (d > 2048)
        d -= 4096;
    if (d < -2048)
        d += 4096;
    return d;
}

/* Where the follow update aims: behind a hero facing `heroBeta`, offset by `pan`. */
static inline S32 FollowCamTargetBetaFor(S32 pan, S32 heroBeta) {
    return (2048 - (pan + heroBeta)) & 4095;
}

/* The inverse: the pan that makes the above come out at `betaCam`. Used when the
 * camera has been aimed by someone other than the follow update (the player
 * orbiting, an authored shot) and the follow update has to be told about it. */
static inline S32 FollowCamPanForAngle(S32 betaCam, S32 heroBeta) {
    return (2048 - betaCam - heroBeta) & 4095;
}

/* One frame of the rotation lerp: how far to move toward a target `diff` away.
 *
 * `divisor` sets the laziness. The minimum step matters more than it looks:
 * integer division truncates to zero whenever |diff| < divisor, and `diff` here
 * is already past the snap threshold, so without a floor the camera would
 * neither step nor snap. It would sit a few units off target for ever, with the
 * dirty check firing and the exterior re-rendering every idle frame.
 *
 * Callers snap outright when |diff| is within their threshold; this handles the
 * case past it, and never overshoots.
 */
static inline S32 FollowCamRotStep(S32 diff, S32 divisor, S32 minStep) {
    S32 step;

    if (divisor < 1)
        divisor = 1;

    if (diff == 0)
        return 0; /* already there: promoting this to a minimum step would walk the
                   * camera off the target and back, for ever, which is the failure
                   * the minimum step exists to prevent rather than to cause */

    step = diff / divisor;
    if (step >= 0 && step < minStep) /* >= 0: a truncated-to-zero step is the case this is for */
        step = (diff > 0) ? minStep : -minStep;
    else if (step < 0 && step > -minStep)
        step = -minStep;

    /* Not in the code this was taken from, and inert where it is called from:
     * callers snap within a threshold of 10 while the minimum step is 3, so the
     * step can never exceed what is left. It is here so the function is correct
     * on its own terms rather than only under its callers' guarantees, since a
     * later change to either constant would otherwise make the camera step past
     * the target and approach it from the other side. */
    if (diff > 0 && step > diff)
        step = diff;
    if (diff < 0 && step < diff)
        step = diff;

    return step;
}

/* One update of the leash (cam_world_leash): how far the view turns, in angle
 * units, for the hero's move of (dx, dz) at the end of a leash `length` world
 * units long. (viewX, viewZ) is the way the camera looks, FOLLOW_CAM_LEASH_VIEW
 * long.
 *
 * What is pulled on a leash turns toward the pull by the part of it that is across
 * the leash, over the leash's length. A move straight away from the camera or
 * straight at it turns nothing, one across turns the most, and the turn slows down
 * as the view comes round: along a straight path it ends on the path and never
 * past it, for any move of up to one and a half times the leash.
 *
 * Half of the move along the view counts into the length. That makes the turn the
 * path's own rather than a sum of corners, so the same path ends on the same angle
 * in however many updates it is walked.
 *
 * A step at a run is a unit or two, so it is worked out in thousandths and what
 * does not make a whole unit is kept in `carry`. */
#define FOLLOW_CAM_LEASH_VIEW 16384
static inline S32 FollowCamLeashStep(S32 dx, S32 dz, S32 viewX, S32 viewZ, S32 length, S32 *carry) {
    S64 along = (S64)dx * viewX + (S64)dz * viewZ;
    S64 across = (S64)dx * viewZ - (S64)dz * viewX;
    S64 want;
    S32 step;

    if (length < 1)
        length = 1;

    /* 651899 is a radian in thousandths of a unit. */
    want = across * 651899 / ((S64)length * FOLLOW_CAM_LEASH_VIEW + along / 2) + *carry;
    step = (S32)(want / 1000);
    *carry = (S32)(want - (S64)step * 1000);

    return step;
}

/* One frame of the INTERIOR follow: the view's tile, stepped toward the hero's.
 *
 * An interior's camera is the tile grid, not an angle (INTEXT.CPP's CameraCenter(0) positions the eye
 * at `StartXCube * SIZE_BRICK_XZ`), so "follow the player" there means moving the view by whole tiles.
 * The classic path moves it only once the hero reaches the screen margin, and by
 * `want + (want - now) / 2` -- more than half the gap, which OVERSHOOTS the target and comes back.
 * That is harmless for a one-shot recentre of a hero who is off screen and unwatched, and it is not
 * harmless for a camera that runs on consecutive frames while the player watches it: an overshoot
 * there is a visible wobble past the hero and back.
 *
 * So this one never passes the target: half the gap, floored at one tile so a gap of one closes in
 * one frame rather than truncating to zero and standing still (the same failure FollowCamRotStep's
 * floor exists for), and never more than what is left. A gap of two tiles takes two frames, four
 * takes three, and a teleport inside one cube arrives in tens of frames rather than at once -- which
 * is the pan a player expects from a camera, not a cut.
 *
 * Negative arithmetic is C's (toward zero): -3 steps -1 and -1 steps -1, both of which close. */
static inline S32 FollowCamIsoStep(S32 now, S32 want) {
    S32 d = want - now;
    S32 step;

    if (d == 0)
        return now;

    step = d / 2;
    if (d > 0 && step < 1)
        step = 1;
    if (d < 0 && step > -1)
        step = -1;

    return now + step;
}

/* The pixel shift a distance between the isometric eye and its tile gives the picture.
 *
 * The projection (LPROJISO.CPP's `LongProjectPointIso`) subtracts the camera and then folds it into
 * two linear terms, so moving the eye by (dx, dy, dz) moves every projected point by exactly these
 * two amounts. It is also what the BRICK LATTICE has to move by: bricks are blitted on whole-tile
 * pixels (`Map2Screen`, GRILLE.CPP) rather than projected, so without this the grid would stand
 * still while the hero, the decors and the sprites slid across it. The two are the same number for
 * the same reason, which is why it lives here next to the arithmetic it mirrors and is pinned
 * against a tile's worth of pixels by tests/camera.
 *
 * One pixel of lag is 512/24 units across and 256/15 up; the shifts are integers, so a lag under
 * that simply repeats the previous pixel. */
static inline S32 FollowCamIsoPanX(S32 dx, S32 dz) {
    return (3 * (dz - dx)) >> 6;
}

static inline S32 FollowCamIsoPanY(S32 dx, S32 dy, S32 dz) {
    return (15 * dy - 6 * (dx + dz)) >> 8;
}

/* One frame of easing a yaw offset (`AddBetaCam`) toward the offset it is being
 * returned to, the shortest way round. Lands exactly on the target and stays
 * there: the lazy pan drift this sits beside divides first and tests after, so
 * it stops short whenever what is left is smaller than its divisor. A return
 * that stopped short would leave the camera a degree or two off the angle it
 * owes, for good. */
static inline S32 FollowCamEasePan(S32 pan, S32 target, S32 divisor, S32 minStep) {
    S32 diff = FollowCamAngleDiff(target & 4095, pan & 4095);

    return (pan + FollowCamRotStep(diff, divisor, minStep)) & 4095;
}

/* The same for a value that does not wrap (what the clearance adds to the pitch). */
static inline S32 FollowCamEaseValue(S32 value, S32 target, S32 divisor, S32 minStep) {
    return value + FollowCamRotStep(target - value, divisor, minStep);
}

/* Integer square root, rounded down, one bit a turn: 32 turns whatever the value. */
static inline S64 FollowCamSqrt(U64 v) {
    U64 root = 0;
    U64 bit = (U64)1 << 62;

    while (bit > v)
        bit >>= 2;
    while (bit != 0) {
        if (v >= root + bit) {
            v -= root + bit;
            root = (root >> 1) + bit;
        } else {
            root >>= 1;
        }
        bit >>= 2;
    }
    return (S64)root;
}

/* How much of a distance of `left` thousandths of a unit the eases below close in
 * `dtMs` (above 0), and never more than all of it.
 *
 * Far off, a share of what is left. An exponential slows down for ever and never
 * arrives, and one held to a slowest speed crawls at that speed and stops dead.
 * So once it has come down to `brakePerSec` units a second, which is `tauMs` of
 * that speed away, it brakes instead: it loses speed at an even rate and has none
 * left on the target, two time constants later. Its speed over the last stretch is
 * sqrt(brake * left / tau), the share's own where the one takes over from the
 * other, so there is no kink in it.
 *
 * A move at an even rate of braking has an exact length for any `dtMs`: how far
 * the speed it starts at would carry it, less brake * dt * dt / (4 * tau). Units a
 * second are thousandths of a unit a millisecond. */
static inline S64 FollowCamEaseLength(S64 left, S32 dtMs, S32 tauMs, S32 brakePerSec) {
    S64 move;

    if (tauMs < 1)
        tauMs = 1;
    if (brakePerSec < 1)
        brakePerSec = 1;

    if (left > (S64)brakePerSec * tauMs) {
        move = left * 2 * dtMs / ((S64)tauMs * 2 + dtMs);
    } else {
        S64 reach = FollowCamSqrt((U64)(left * brakePerSec * dtMs * dtMs / tauMs));

        if (reach >= left * 2)
            return left; /* it stops within this update */
        move = reach - (S64)brakePerSec * dtMs * dtMs / ((S64)tauMs * 4);
    }
    /* A unit a second at the least, so that rounding never leaves it short. */
    if (move < dtMs)
        move = dtMs;
    return (move > left) ? left : move;
}

/* One update of an ease paced by the clock: how far to move toward a target
 * `diff` away, `dtMs` after the previous update, with a time constant of
 * `tauMs`.
 *
 * The lerp above takes the same share of what is left on every frame, so a move
 * lasts a number of frames, and twice as long at 30 frames a second as at 60.
 * Here the share grows with the time that went by. The exact share is
 * 1 - exp(-dt / tau). 2dt / (2tau + dt) is that in integers, within one percent
 * while a frame is no longer than a third of the time constant, and it cannot
 * pass the whole of what is left until a frame is twice the time constant long.
 * The plain dt / tau runs a tenth fast at 20 frames a second and passes the
 * target on any frame longer than the time constant.
 *
 * `brakePerSec` is the speed, in units a second, at which it turns from a share
 * to braking to a stop (FollowCamEaseLength).
 *
 * The move is worked out in thousandths of a unit, and what does not make a
 * whole unit is kept in `carry` for the next update. Dropped instead, it is up
 * to a unit lost per update, which is more per second the shorter the frame:
 * the same turn came out a tenth slower at 120 frames a second than at 60. The
 * caller keeps one `carry` per value it eases and need not initialise it beyond
 * zero. The step never exceeds what is left, so the ease lands on its target
 * and stays there.
 *
 * No time, no move: a `dtMs` of 0 is the update running twice on one reading of
 * the clock, or the first update after the clock was restarted. */
static inline S32 FollowCamEaseStepMs(S32 diff, S32 dtMs, S32 tauMs, S32 brakePerSec, S32 *carry) {
    S64 want;
    S32 step;

    if (diff == 0) {
        *carry = 0;
        return 0;
    }
    if (dtMs <= 0)
        return 0;

    /* What was carried belongs to a move in the direction it was carried in. */
    if ((diff > 0 && *carry < 0) || (diff < 0 && *carry > 0))
        *carry = 0;

    /* What is carried has been taken off the distance already. */
    want = (S64)diff * 1000 - *carry;
    if (diff > 0)
        want = FollowCamEaseLength(want, dtMs, tauMs, brakePerSec);
    else
        want = -FollowCamEaseLength(-want, dtMs, tauMs, brakePerSec);

    want += *carry;
    step = (S32)(want / 1000);
    *carry = (S32)(want - (S64)step * 1000);

    if ((diff > 0 && step >= diff) || (diff < 0 && step <= diff)) {
        step = diff;
        *carry = 0;
    }

    return step;
}

/* The same ease for a distance with a direction: what is left along each axis, in
 * thousandths of a unit, shrinks by one share taken of the length of the three
 * together. Eased apart, an axis with less to go starts braking first and lands
 * while the others are still on their way, and the last stretch runs along a
 * world axis. As one, the way there is straight and all three arrive on the same
 * update. Thousandths need no carry, since nothing is dropped. */
static inline void FollowCamEaseVectorMs(S32 *x, S32 *y, S32 *z, S32 dtMs, S32 tauMs, S32 brakePerSec) {
    S64 length, left;

    if (dtMs <= 0)
        return;
    length = FollowCamSqrt((U64)((S64)*x * *x) + (U64)((S64)*y * *y) + (U64)((S64)*z * *z));
    if (length == 0)
        return;

    left = length - FollowCamEaseLength(length, dtMs, tauMs, brakePerSec);
    *x = (S32)(*x * left / length);
    *y = (S32)(*y * left / length);
    *z = (S32)(*z * left / length);
}

/* A blend `elapsedMs` into one `durMs` long: how far along it the view is, in
 * thousandths, eased in and out (3t^2 - 2t^3), so the camera starts and stops
 * moving gently rather than at full speed. 1000 once the time is up, and for a
 * blend with no length. */
static inline S32 FollowCamBlendWeight(S32 elapsedMs, S32 durMs) {
    S64 t;

    if (durMs <= 0 || elapsedMs >= durMs)
        return 1000;
    if (elapsedMs <= 0)
        return 0;

    t = (S64)elapsedMs * 1000 / durMs;
    return (S32)(t * t * (3000 - 2 * t) / 1000000);
}

/* The arm's length at the pitch `alpha`, for a player's zoom of `dist` (cam_pitch_zoom).
 * From `fullAlpha` up it is his zoom. Below, it comes in as the camera goes down to
 * `lowAlpha`, where `lowPercent` of what his zoom has past `nearest` is left of it.
 * Eased at both ends by the curve above, so a camera tilted through either neither
 * starts nor stops with a jolt. The pitch and the zoom alone decide it: the same tilt
 * comes to the same distance however it was reached. A zoom at `nearest` or closer is
 * left as it is. */
static inline S32 FollowCamPitchZoomDist(S32 dist, S32 alpha, S32 lowAlpha, S32 fullAlpha, S32 nearest, S32 lowPercent) {
    S32 low;

    if (dist <= nearest)
        return dist;

    low = nearest + (dist - nearest) * lowPercent / 100;
    return low + (S32)((S64)(dist - low) * FollowCamBlendWeight(alpha - lowAlpha, fullAlpha - lowAlpha) / 1000);
}

/* How long the interior view takes to glide `panX`, `panY` pixels: long enough that it never moves
 * faster than `msPerPx` allows at the eased curve's middle, which is half again its average speed.
 * `floorMs` is the shortest glide (cam_shot_blend_ms; 0 or less is a cut, and stays one), and
 * `ceilMs` the longest, unless the floor is longer still. A fixed length moved a 340-pixel hand-over
 * at 14 pixels a frame, against the follow's 1 to 3 while he walks. */
static inline S32 FollowCamIsoGlideMs(S32 panX, S32 panY, S32 floorMs, S32 msPerPx, S32 ceilMs) {
    S64 ms;

    if (floorMs <= 0)
        return 0;

    ms = FollowCamSqrt((U64)((S64)panX * panX + (S64)panY * panY)) * msPerPx;
    if (ms > ceilMs)
        ms = ceilMs;
    if (ms < floorMs)
        ms = floorMs;
    return (S32)ms;
}

/* Where an anchor of the interior follow (cam_interior_anchor, FOLLOWCAM_CFG.H) puts the hero, off the
 * middle of the picture: ten-thousandths of its width and of its height, right and down positive. */
static inline S32 FollowCamAnchorShareX(S32 anchor) {
    if (anchor == FOLLOW_CAM_ANCHOR_TOP_LEFT || anchor == FOLLOW_CAM_ANCHOR_BOTTOM_LEFT)
        return -FOLLOW_CAM_ANCHOR_SIDE;
    if (anchor == FOLLOW_CAM_ANCHOR_TOP_RIGHT || anchor == FOLLOW_CAM_ANCHOR_BOTTOM_RIGHT)
        return FOLLOW_CAM_ANCHOR_SIDE;
    return 0;
}

static inline S32 FollowCamAnchorShareY(S32 anchor) {
    if (anchor == FOLLOW_CAM_ANCHOR_TOP_LEFT || anchor == FOLLOW_CAM_ANCHOR_TOP_RIGHT)
        return -FOLLOW_CAM_ANCHOR_UP;
    if (anchor == FOLLOW_CAM_ANCHOR_BOTTOM_LEFT || anchor == FOLLOW_CAM_ANCHOR_BOTTOM_RIGHT)
        return FOLLOW_CAM_ANCHOR_DOWN;
    return 0;
}

/* The same in pixels, of a picture `size` wide or high. */
static inline S32 FollowCamAnchorPx(S32 share, S32 size) {
    return (S32)((S64)share * size / 10000);
}

/* The corner the right stick is pushed to (`x` right, `y` down), or 0 for a push that is not far enough,
 * or that is within 14 degrees of straight up, down or sideways and so nearer to no corner. */
static inline S32 FollowCamAnchorStickCorner(S32 x, S32 y) {
    S64 ax = x < 0 ? -(S64)x : x;
    S64 ay = y < 0 ? -(S64)y : y;

    if (ax * ax + ay * ay < (S64)FOLLOW_CAM_ANCHOR_STICK_PUSH * FOLLOW_CAM_ANCHOR_STICK_PUSH)
        return 0;
    if (4 * ax < ay || 4 * ay < ax)
        return 0;
    if (y < 0)
        return x < 0 ? FOLLOW_CAM_ANCHOR_TOP_LEFT : FOLLOW_CAM_ANCHOR_TOP_RIGHT;
    return x < 0 ? FOLLOW_CAM_ANCHOR_BOTTOM_LEFT : FOLLOW_CAM_ANCHOR_BOTTOM_RIGHT;
}

/* Whether the stick has been let go, so that the next push is a new one. */
static inline S32 FollowCamAnchorStickLetGo(S32 x, S32 y) {
    return (S64)x * x + (S64)y * y < (S64)FOLLOW_CAM_ANCHOR_STICK_LET_GO * FOLLOW_CAM_ANCHOR_STICK_LET_GO;
}

/* The anchor after a push toward `corner`: that corner, but the middle for a push back from the opposite
 * one. */
static inline S32 FollowCamAnchorPushed(S32 anchor, S32 corner) {
    return anchor + corner == 5 ? FOLLOW_CAM_ANCHOR_MIDDLE : corner;
}

/* `weight` thousandths of the way from `from` to `to`. */
static inline S32 FollowCamBlendValue(S32 from, S32 to, S32 weight) {
    return from + (S32)((S64)(to - from) * weight / 1000);
}

/* The same for an angle, the shortest way round. */
static inline S32 FollowCamBlendAngle(S32 from, S32 to, S32 weight) {
    return (from + (S32)((S64)FollowCamAngleDiff(to & 4095, from & 4095) * weight / 1000)) & 4095;
}

/* What a blend adds to the pitch on its way, `weight` thousandths along it, for
 * a rise of `rise`: nothing at either end, all of it in the middle. */
static inline S32 FollowCamBlendRiseAt(S32 rise, S32 weight) {
    return (S32)((S64)rise * 4 * weight * (1000 - weight) / 1000000);
}

/* The rise that adds at least `need` at `weight`. 0 at the ends, where no rise
 * adds anything. */
static inline S32 FollowCamBlendRiseFor(S32 need, S32 weight) {
    S64 share = (S64)4 * weight * (1000 - weight);

    if (need <= 0 || share <= 0)
        return 0;
    return (S32)(((S64)need * 1000000 + share - 1) / share);
}

/* How far a blend that started at `from` has to turn to reach `to`, for a `to`
 * that keeps moving. The shortest way round at first, with `turned` 0; from then
 * on the side it has taken, `turned` being what this last came to. Half a turn
 * from the start the shortest way changes sides, and a view part of the way there
 * would jump by that part of a whole turn: with the camera in front of the hero,
 * his slightest turn is enough. */
static inline S32 FollowCamBlendTurn(S32 from, S32 to, S32 turned) {
    S32 d = FollowCamAngleDiff(to & 4095, from & 4095);

    while (d - turned > 2048)
        d -= 4096;
    while (d - turned < -2048)
        d += 4096;
    return d;
}

#endif /* FOLLOWCAM_MATH_H */
