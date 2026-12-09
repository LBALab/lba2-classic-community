#ifndef FOLLOWCAM_MATH_H
#define FOLLOWCAM_MATH_H

#include <SYSTEM/ADELINE_TYPES.H>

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

/* The same for a value that does not wrap (the pitch). */
static inline S32 FollowCamEaseValue(S32 value, S32 target, S32 divisor, S32 minStep) {
    return value + FollowCamRotStep(target - value, divisor, minStep);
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
 * `minPerSec` is the slowest the ease may go, in units a second. It does the job
 * the minimum step does above, where integer division would otherwise stop the
 * move short of its target.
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
static inline S32 FollowCamEaseStepMs(S32 diff, S32 dtMs, S32 tauMs, S32 minPerSec, S32 *carry) {
    S64 want, least;
    S32 step;

    if (diff == 0) {
        *carry = 0;
        return 0;
    }
    if (dtMs <= 0)
        return 0;
    if (tauMs < 1)
        tauMs = 1;
    if (minPerSec < 1)
        minPerSec = 1; /* with no floor at all a small enough move is no thousandths, for ever */

    /* What was carried belongs to a move in the direction it was carried in. */
    if ((diff > 0 && *carry < 0) || (diff < 0 && *carry > 0))
        *carry = 0;

    want = (S64)diff * 1000 * 2 * dtMs / ((S64)tauMs * 2 + dtMs);
    least = (S64)minPerSec * dtMs; /* units a second times milliseconds is thousandths of a unit */
    if (diff > 0 && want < least)
        want = least;
    if (diff < 0 && want > -least)
        want = -least;

    want += *carry;
    step = (S32)(want / 1000);
    *carry = (S32)(want - (S64)step * 1000);

    if ((diff > 0 && step >= diff) || (diff < 0 && step <= diff)) {
        step = diff;
        *carry = 0;
    }

    return step;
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

/* How long the interior view takes to glide `panX`, `panY` pixels: long enough that it never moves
 * faster than `msPerPx` allows at the eased curve's middle, which is half again its average speed.
 * `floorMs` is the shortest glide (cam_shot_blend_ms; 0 or less is a cut, and stays one), and
 * `ceilMs` the longest, unless the floor is longer still. A fixed length moved a 340-pixel hand-over
 * at 14 pixels a frame, against the follow's 1 to 3 while he walks. */
static inline S32 FollowCamIsoGlideMs(S32 panX, S32 panY, S32 floorMs, S32 msPerPx, S32 ceilMs) {
    U64 sq = (U64)((S64)panX * panX + (S64)panY * panY);
    U64 d = 0;
    U64 bit = (U64)1 << 62;
    S64 ms;

    if (floorMs <= 0)
        return 0;
    /* Integer square root, one bit a turn: 32 turns whatever the distance. */
    while (bit > sq)
        bit >>= 2;
    while (bit != 0) {
        if (sq >= d + bit) {
            sq -= d + bit;
            d = (d >> 1) + bit;
        } else {
            d >>= 1;
        }
        bit >>= 2;
    }

    ms = (S64)d * msPerPx;
    if (ms > ceilMs)
        ms = ceilMs;
    if (ms < floorMs)
        ms = floorMs;
    return (S32)ms;
}

/* `weight` thousandths of the way from `from` to `to`. */
static inline S32 FollowCamBlendValue(S32 from, S32 to, S32 weight) {
    return from + (S32)((S64)(to - from) * weight / 1000);
}

/* The same for an angle, the shortest way round. */
static inline S32 FollowCamBlendAngle(S32 from, S32 to, S32 weight) {
    return (from + (S32)((S64)FollowCamAngleDiff(to & 4095, from & 4095) * weight / 1000)) & 4095;
}

/* HD recompose strength: the hundredths by which the view height it is given
 * (the frame's, or 480 under the exterior view lock, which the caller in
 * FOLLOWCAM.CPP decides) exceeds the 480 the game was composed for. 0 at 480,
 * 125 at 1080.
 *
 * The apply path scales its boom pull-in, pitch steepen and forward-lean cut by
 * this, so the whole recompose is an exact no-op wherever this returns 0. Two
 * things make it 0: a render height at or below 480, and the recompose being
 * switched off.
 *
 * Those are the only two. An authored camera shot is not exempt: the frame a
 * camera zone claims the view is one the follow camera does not run on at all, so
 * the zone's own write reaches the screen as authored, and every frame the shot
 * holds after that is recomposed like any other. Exempting an authored shot for
 * real would mean keeping it out of the apply path for as long as it holds the
 * view, which is not what happens today.
 *
 * The correction grows linearly with height, which over-steepens at 1080p. `cap`
 * bounds the result so tall resolutions converge on a fixed correction instead
 * of growing without bound; 0 disables the cap and keeps it linear. */
static inline S32 FollowCamHDExcessFor(S32 recompose, S32 modeY, S32 cap) {
    S32 k100, e;

    if (!recompose)
        return 0;

    k100 = modeY * 100 / 480;
    e = (k100 > 100) ? (k100 - 100) : 0;

    if (cap > 0 && e > cap)
        e = cap;

    return e;
}

/* One recompose length, shrunk. The boom pull-in and the forward-lean cut are the same rule with
 * different tuning: reduce a length in proportion to how much taller the frame is than the 480 the
 * game was composed for, and stop reducing at `maxPercent` so a very tall frame converges instead
 * of collapsing the length to nothing. `gain` is percent of the length per 1.00 of excess;
 * `maxPercent` is the ceiling on the reduction, not on the excess.
 *
 * An exact identity at `hdExcess` 0, which is what makes the whole recompose a no-op at 480: the
 * pull is 0 and `length * 100 / 100` is `length` for every value it is given. The early return is
 * therefore inert for 0 and earns its place on negatives, which FollowCamHDExcessFor cannot
 * currently produce; without it a negative excess would lengthen the boom instead of shortening
 * it, which is the one direction this rule must never move.
 *
 * The order of operations is load-bearing and not interchangeable with subtracting the reduction.
 * Scaling first and dividing once truncates a single time; taking `length * pull / 100` away
 * truncates the part being removed instead, which rounds the other way and lands a unit out on
 * boom lengths the camera actually uses. Whichever this is, both callers have to agree, or the
 * frame a camera zone owns disagrees with the frames either side of it by that unit. */
static inline S32 FollowCamHDShrink(S32 length, S32 hdExcess, S32 gain, S32 maxPercent) {
    S32 pull;

    if (hdExcess <= 0)
        return length;

    pull = hdExcess * gain / 100;
    if (pull > maxPercent)
        pull = maxPercent;

    return length * (100 - pull) / 100;
}

#endif /* FOLLOWCAM_MATH_H */
