#ifndef OBJ_INTERP_H
#define OBJ_INTERP_H

#include "COMMON.H" // T_OBJET

#ifdef __cplusplus
extern "C" {
#endif

// The picture between two simulation steps (issue #412, docs/plan/RENDER_INTERP_PLAN.md). The game
// moves in steps of FixedTimestep, about 60 a second; a display faster than that draws frames with no
// step of their own, and a movement stands still on them. With RenderInterp on, each frame draws the
// actors, and a view that follows one, between where the last two steps left them. The picture is up
// to one step behind the simulation; the simulation is the same with the setting on or off, because
// everything is put back once the frame is drawn.
//
// What is not one movement is not drawn as one: see ObjInterp_Snap, ObjInterp_Reset and the tests in
// ObjInterp_Step. Bonuses, thrown things, darts and particles are drawn where the last step left them.

// cfg key RenderInterp, cvar gfx_interp. Read once a frame, so it can change at any time.
extern S32 RenderInterp;

// After each completed simulation step: where it left every actor, and the view. `nb` actors, the
// camera on `follow`; `leaving` is a step that ends the scene (FlagChgCube).
void ObjInterp_Step(const T_OBJET *objs, S32 nb, S32 follow, S32 leaving);

// Object `i` was put somewhere by this step, not moved there: draw it there at once.
void ObjInterp_Snap(S32 i);

// Nothing before this belongs to what comes after: a scene change, a load.
void ObjInterp_Reset(void);

// Right before the main loop's AffScene. Puts every actor where this frame draws him and chooses its
// view. `dt` is the length of a simulation step (FixedTimestep), 0 for none. Takes the redraw the
// frame asked for and returns the one it needs: the whole scene where the view on screen has to move.
S32 ObjInterp_Apply(T_OBJET *objs, S32 nb, S32 follow, S32 dt, S32 flagflip);

// Right after it: every actor back where the simulation has him. TRUE when the scene has to be drawn
// again, with the redraw put in *flagflip: the actor the camera follows was hidden between two steps,
// and whether to recentre the view on him is asked of the picture of where he is.
S32 ObjInterp_Restore(S32 *flagflip);

// For AffScene and AffOneObject, while they draw.

// Whether object `i` is drawn away from its simulated position, which is then in `pos`.
S32 ObjInterp_TruePos(S32 i, S32 *pos);

// Around the object's display: its pose, between the last two steps' as well.
void ObjInterp_PoseApply(S32 i);
void ObjInterp_PoseRestore(S32 i);

// The followed actor is hidden in this frame. TRUE when the frame is between two steps: ask again.
S32 ObjInterp_NoteHidden(void);

#ifdef __cplusplus
}
#endif

#endif /* OBJ_INTERP_H */
