#ifndef SCENE_EDGE_H
#define SCENE_EDGE_H

#include <SYSTEM/ADELINE_TYPES.H>

/* The edge of an outdoor scene, along one axis, for Twinsen under
 * fix_outdoor_crossing (#707): plain arithmetic, free of engine state, so the
 * host test in tests/zone covers it without booting anything. DoAnimExt
 * (EXTFUNC.CPP) says which edges are open and applies the result.
 *
 * Two outdoor scenes side by side share their edge: SCENE_EDGE_SPAN here is 0
 * there. The original holds him SCENE_EDGE_MARGIN inside both, so the brick
 * between has no position in either, and a crossing covers it in one step. Here
 * an edge that leads to a scene is open: he walks up to it, and the step that
 * goes past it ends in the next scene, where it would have ended in the world.
 *
 * SCENE_EDGE_LAST is the last coordinate he stands on. Many of the game's
 * change-of-scene boxes end at 32767, and a box does not hold its far side
 * (ZONE_GEOM.H). */
#define SCENE_EDGE_SPAN (64 * 512)
#define SCENE_EDGE_LAST (SCENE_EDGE_SPAN - 2)
#define SCENE_EDGE_MARGIN 256

/* A coordinate brought inside the scene. */
static inline S32 SceneEdge_Inside(S32 n) {
    if (n < 0)
        return 0;
    return n > SCENE_EDGE_LAST ? SCENE_EDGE_LAST : n;
}

/* The edge a position is up against: -1 the one at 0, 1 the one at
 * SCENE_EDGE_SPAN, 0 neither. `margin` is the original's, more for a hit
 * animation. */
static inline S32 SceneEdge_Side(S32 n, S32 margin) {
    if (n < margin)
        return -1;
    return n > SCENE_EDGE_SPAN - margin ? 1 : 0;
}

#define SCENE_EDGE_FREE 0 /* the step ends where it was going */
#define SCENE_EDGE_HELD 1 /* a closed edge stopped it */
#define SCENE_EDGE_OUT 2  /* it went past an open edge */

/* What the edge does to a step. `step` is where it was going, `old` where it
 * starts, and `*n` where it ends once walls and objects have had their say,
 * inside the scene; SceneEdge_Side(*n, margin) is not 0.
 *
 * A step past an open edge that a wall holds back stays in this scene. A closed
 * edge holds him at the margin, as the original does. If he is past the margin
 * already, having come in over the edge or walked along it to where nothing
 * leads out, he may come in and not go further out: putting him at the margin
 * would be a skip too. */
static inline S32 SceneEdge_Step(S32 *n, S32 step, S32 old, S32 margin, S32 open) {
    S32 side = SceneEdge_Side(*n, margin);
    S32 limit;

    if (open)
        return step != SceneEdge_Inside(step) && *n == SceneEdge_Inside(step) ? SCENE_EDGE_OUT : SCENE_EDGE_FREE;

    if (SceneEdge_Side(old, SCENE_EDGE_MARGIN) == side)
        limit = SceneEdge_Inside(old);
    else
        limit = side < 0 ? margin : SCENE_EDGE_SPAN - margin;

    if (side < 0 ? *n >= limit : *n <= limit)
        return SCENE_EDGE_FREE;
    *n = limit;
    return SCENE_EDGE_HELD;
}

/* Where a step that ends at `step`, past an edge, ends in the scene beyond it.
 * Never past that scene's own last coordinate: he would be sent straight back. */
static inline S32 SceneEdge_Arrival(S32 step) {
    return SceneEdge_Inside(step < 0 ? step + SCENE_EDGE_SPAN : step - SCENE_EDGE_SPAN);
}

#endif /* SCENE_EDGE_H */
