#ifndef NEARSCENERY_H
#define NEARSCENERY_H

#include <SYSTEM/ADELINE_TYPES.H>

/* Outdoor scenery close to the camera (fix_near_scenery).
 *
 * The 1997 game leaves out every polygon with a corner nearer than CLIP_NEAR, and
 * paints black where that took the ground. With the fix on the ground, the sea and
 * the scenery are cut nearer the eye instead and the rest is drawn
 * (POLYGON/NEARCUT.H). Actors keep the 1997 rule: scripts read whether one was
 * drawn.
 *
 * What the 1997 rule took away sometimes stood right in front of the hero, and
 * drawn whole it hides him. near_scenery_cover says what happens to a piece of
 * scenery that reaches nearer than CLIP_NEAR and covers half of him. */

#define NEAR_COVER_SOLID 0
#define NEAR_COVER_LEFT_OUT 1
#define NEAR_COVER_SEE_THROUGH 2

/* Where scenery is cut now, for NearCut: 0 with the fix off. */
extern S32 NearScenery_Distance(void);

/* Who the camera follows: his feet, his size and whether he has a body to hide. */
typedef struct {
    S32 X, Y, Z;
    S32 Height, Width;
    S32 Shown;
    S32 SeePast; /* the Auto camera has the view and cam_see_past is on */
} T_NEAR_FOLLOWED;

/* Whether the Auto camera leaves scenery out of what it tilts over, because what
 * hides the hero is drawn see-through (cam_see_past). */
extern S32 NearScenery_SeePast(void);

/* Takes where the hero is, for a picture about to be drawn. */
extern void NearScenery_Begin(const T_NEAR_FOLLOWED *hero);
/* What is done with a piece of scenery, number `num` in ListDecors, which holds the
 * outdoor cube (cubeX, cubeY): NEAR_COVER_SOLID when it does not hide him. */
extern S32 NearScenery_Cover(S32 cubeX, S32 cubeY, S32 num);
/* Whether the scenery on screen was drawn with other pieces hiding him than do
 * now, so that it has to be drawn again. */
extern S32 NearScenery_Changed(const T_NEAR_FOLLOWED *hero);
/* Forgets what hid him: another scene. */
extern void NearScenery_Reset(void);

/* Around the drawing of one see-through piece. */
extern void NearScenery_SeeThroughBegin(void);
extern void NearScenery_SeeThroughEnd(void);

extern void NearScenery_RegisterCvars(void);

#endif /* NEARSCENERY_H */
