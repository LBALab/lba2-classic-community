#ifndef CREDITS_SPACING_H
#define CREDITS_SPACING_H

#include <SYSTEM/ADELINE_TYPES.H>

/* The end credits' walkers kept from walking through each other (#422).
 *
 * The credits fill up with characters: each comes in at an angle drawn on half a
 * circle, walks to the middle, stops on a ring that grows with the time, waves,
 * and stands there from then on. In 1997 nothing keeps two of them apart, so one
 * that draws nearly the angle of another walks through it, or stops inside it.
 *
 * With credits_spacing on, a walker whose way would meet someone comes in at the
 * nearest angle that is clear. Nothing else changes: the same characters come, in
 * the same order, each as another is done, to the ring drawn for them, and no
 * random number more is drawn. The crowd grows as it did.
 *
 * An enhancement, not a retail fix: off by default. */
extern S32 CreditsSpacing;

/* The half circle the walkers come in from, as CREDITS.CPP draws it: its first
   angle and its width, of the 4096 in a circle. */
#define CREDITS_ARC_START 2600
#define CREDITS_ARC 2048

/* Someone on screen, as seen from the middle. */
typedef struct {
    S32 Angle;    /* 0 to 4095 */
    S32 Distance; /* from the middle */
    S32 Active;   /* walking in or waving; 0: part of the standing crowd */
} T_CREDITS_OTHER;

/* The angle a walker comes in at: `angle`, the one drawn, when the way in from
   there down to `stop` from the middle is clear of the others, or else the nearest
   one on the half circle that is. The one drawn when none is. */
extern S32 CreditsSpacing_Angle(S32 angle, S32 stop, const T_CREDITS_OTHER *others, S32 count);

#endif /* CREDITS_SPACING_H */
