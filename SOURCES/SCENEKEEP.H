#ifndef SCENEKEEP_H
#define SCENEKEEP_H

#include <SYSTEM/ADELINE_TYPES.H>

struct T_SETTING; /* SETTINGS.H; a pointer to a table needs no more */

/* Scenes kept as they were left (#538).
 *
 * The original starts every scene afresh: ChangeCube clears the one left and
 * LoadScene reads the next from the scene file, so a scene walked back into is
 * put back at its authored start. Across an outdoor seam a couple of steps
 * either way are enough to see its people pop back to where they began.
 *
 * With scene_keep at N, the last N scenes left through a change-of-scene zone
 * are kept, and walking back into one through a zone resumes it instead. What
 * is kept is what a save keeps of a scene (SaveContexteScene: its objects, the
 * patches its scripts made, its extras, zones, incrusts and flows), with its
 * cube variables, its little keys and its animated textures; it comes back the
 * way a load brings back a save's (LoadContexteScene, InitLoadedObjs). Twinsen
 * and everything the game carries from scene to scene are not part of it.
 *
 * A kept scene resumes only if nothing it started from has changed since it
 * was left: no game variable its scripts read, and not the buggy's place. Its
 * objects' initialisation reads those, and resuming skips it, so a scene whose
 * world moved on while it was away starts afresh as the original's does (and
 * one whose scripts check a variable only as they start still sees it). A
 * variable no script of the scene reads, such as the flag a neighbour sets on
 * a first visit, does not stop it. Leaving or
 * entering any other way (a script's change of scene, a death, a load, a new
 * game) never resumes one; a load and a new game forget them all.
 *
 * An enhancement, not a retail fix: off by default (docs/plan/RETAIL_FIX_PLAN.md,
 * "Two code paths"). Off, none of this runs. */

#define SCENE_KEEP_MAX 4 /* scene_keep's ceiling */

/* How many scenes are kept (0 = off). */
extern S32 SceneKeep;

/* ChangeCube, before ClearScene: the scene being entered (NumCube) leaves the
   kept ones, and the scene left (oldcube), when left through a zone, is kept. */
extern void SceneKeep_Leave(S32 oldcube);

/* ChangeCube, once LoadScene has read the scene being entered: TRUE when it is
   to be resumed, in place of StartInitAllObjs. */
extern S32 SceneKeep_Arrive(void);

/* ChangeCube, near its end: puts back the scene SceneKeep_Arrive said TRUE to. */
extern void SceneKeep_Resume(void);

/* The cfg key, the console cvar and the table, for the surfaces that serve every
   setting (CONFIG_FILE.CPP, CONSOLE_CMD.CPP), as RETAILFIX.H's are. */
extern void SceneKeep_ReadConfig(void);
extern void SceneKeep_WriteConfig(void);
extern void SceneKeep_RegisterCvars(void);
extern const T_SETTING *SceneKeep_Settings(S32 *count);

#endif /* SCENEKEEP_H */
