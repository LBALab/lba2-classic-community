#include "CREDITS_SPACING.H"

S32 CreditsSpacing = 0;

/* From a walker walking in or waving, about 18 degrees. An angle and not a
   distance: every walker turns to its way as it comes in, the fast ones well off
   the straight line, so two of them need more room the farther out they meet. */
#define WALKER_GAP 200

/* From someone standing, whose place is known: the width of two characters. */
#define CROWD_GAP 400

/* What one unit of angle spans at a distance of 652: 4096 / (2 * pi). */
#define ANGLE_RADIUS 652

/* How far from the drawn angle each try goes. */
#define STEP 16

static S32 IsClear(S32 angle, S32 stop, const T_CREDITS_OTHER *others, S32 count) {
    S32 i;

    for (i = 0; i < count; i++) {
        S32 gap = ((angle - others[i].Angle + 2048) & 4095) - 2048;

        if (gap < 0)
            gap = -gap;

        if (others[i].Active) {
            if (gap < WALKER_GAP)
                return 0;
        } else if (others[i].Distance > stop - CROWD_GAP) { /* the way ends short of the ones farther in */
            if (gap * others[i].Distance < CROWD_GAP * ANGLE_RADIUS)
                return 0;
        }
    }

    return 1;
}

S32 CreditsSpacing_Angle(S32 angle, S32 stop, const T_CREDITS_OTHER *others, S32 count) {
    const S32 drawn = (angle - CREDITS_ARC_START) & 4095;
    S32 off;

    for (off = 0; off < CREDITS_ARC; off += STEP) {
        const S32 up = (CREDITS_ARC_START + drawn + off) & 4095;
        const S32 down = (CREDITS_ARC_START + drawn - off) & 4095;

        if (drawn + off < CREDITS_ARC && IsClear(up, stop, others, count))
            return up;
        if (drawn - off >= 0 && IsClear(down, stop, others, count))
            return down;
    }

    return angle;
}
