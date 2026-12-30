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
 * drawn whole it hides him. A piece of scenery that reaches nearer than CLIP_NEAR
 * is drawn see-through when it hides him, alone or with others beside it. */

/* Where scenery is cut now, for NearCut: 0 with the fix off. */
extern S32 NearScenery_Distance(void);

/* Who the camera follows: his feet, his size and whether he has a body to hide. */
typedef struct {
    S32 X, Y, Z;
    S32 Height, Width;
    S32 Shown;
    S32 SeePast; /* the camera counts on seeing him past any scenery, near or far (cam_see_past) */
} T_NEAR_FOLLOWED;

/* Whether scenery that hides the hero is drawn so that he shows. */
extern S32 NearScenery_ShowsHero(void);

/* Takes where the hero is, for a picture about to be drawn. */
extern void NearScenery_Begin(const T_NEAR_FOLLOWED *hero);
/* Judges the scenery of the outdoor cube (cubeX, cubeY), which is about to be drawn
 * and is in ListTriExt. Its pieces are kept, for NearScenery_Changed. */
extern void NearScenery_Cube(S32 cubeX, S32 cubeY);
/* Whether piece `i` of that list hides him and is to be drawn see-through. */
extern S32 NearScenery_Hides(S32 i);
/* Whether the scenery on screen was drawn with other pieces hiding him than do
 * now, so that it has to be drawn again. */
extern S32 NearScenery_Changed(const T_NEAR_FOLLOWED *hero);
/* Forgets what hid him: another scene. */
extern void NearScenery_Reset(void);

/* Around the drawing of one see-through piece. */
extern void NearScenery_SeeThroughBegin(void);
extern void NearScenery_SeeThroughEnd(void);

#endif /* NEARSCENERY_H */
