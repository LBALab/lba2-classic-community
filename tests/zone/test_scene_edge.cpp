/*
 * Host test for SOURCES/SCENE_EDGE.H -- where Twinsen's step ends at the edge of
 * an outdoor scene under fix_outdoor_crossing (#707).
 *
 * What it holds on to: a step over an edge that leads to a scene goes on in the
 * next one where it would have ended in the world, one coordinate apart from it
 * at the most; an edge that leads nowhere holds him where the original does; and
 * nobody is moved who did not walk there.
 */
#include "SCENE_EDGE.H"
#include "ZONE_GEOM.H"
#include "test_harness.h"

#define LAST SCENE_EDGE_LAST
#define SPAN SCENE_EDGE_SPAN
#define MARGIN SCENE_EDGE_MARGIN

/* One step from `old` to `step` with nothing in the way: what the edge says,
   and in *n where the step ends in this scene. */
static S32 walk(S32 old, S32 step, S32 margin, S32 open, S32 *n) {
    *n = SceneEdge_Inside(step);
    if (!SceneEdge_Side(*n, margin))
        return SCENE_EDGE_FREE;
    return SceneEdge_Step(n, step, old, margin, open);
}

static void test_side(void) {
    ASSERT_EQ_INT(0, SceneEdge_Side(MARGIN, MARGIN));
    ASSERT_EQ_INT(-1, SceneEdge_Side(MARGIN - 1, MARGIN));
    ASSERT_EQ_INT(0, SceneEdge_Side(SPAN - MARGIN, MARGIN));
    ASSERT_EQ_INT(1, SceneEdge_Side(SPAN - MARGIN + 1, MARGIN));
}

/* Many of the game's change-of-scene boxes end at 32767. */
static void test_the_last_coordinate_is_in_the_box(void) {
    ASSERT_EQ_INT(1, ZonePointInBox(LAST, 0, 0, 32256, 0, 0, 32767, 100, 32767));
    ASSERT_EQ_INT(1, ZonePointInBox(0, 0, LAST, 0, 0, 32256, 32767, 100, 32767));
}

/* Every size of step a walk, a run, a jump or the buggy takes, from every place
   it can start: the world positions follow each other as the steps do. */
static void test_open_edge_is_continuous(void) {
    S32 pace, from, n, worst = 0;

    for (pace = 1; pace <= 600; pace++) {
        for (from = SPAN - MARGIN; from <= LAST; from++) {
            S32 out = walk(from, from + pace, MARGIN, 1, &n);
            S32 world = out == SCENE_EDGE_OUT ? SPAN + SceneEdge_Arrival(from + pace) : n;
            S32 off = world - (from + pace);

            ASSERT_TRUE(out != SCENE_EDGE_HELD);
            if (off < 0)
                off = -off;
            if (off > worst)
                worst = off;
        }
        for (from = MARGIN; from >= 0; from--) {
            S32 out = walk(from, from - pace, MARGIN, 1, &n);
            S32 world = out == SCENE_EDGE_OUT ? SceneEdge_Arrival(from - pace) - SPAN : n;
            S32 off = world - (from - pace);

            ASSERT_TRUE(out != SCENE_EDGE_HELD);
            if (off < 0)
                off = -off;
            if (off > worst)
                worst = off;
        }
    }
    ASSERT_TRUE(worst <= SPAN - LAST);
}

/* He arrives inside, never already past the edge he came over. */
static void test_arrival_is_inside(void) {
    S32 past;

    for (past = 1; past <= 2000; past++) {
        S32 east = SceneEdge_Arrival(LAST + past), west = SceneEdge_Arrival(-past);

        ASSERT_TRUE(east >= 0 && east <= LAST && east == SceneEdge_Inside(east));
        ASSERT_TRUE(west >= 0 && west <= LAST && west == SceneEdge_Inside(west));
    }
}

/* A wall in the outer half brick stops the step in this scene. */
static void test_a_wall_before_an_open_edge(void) {
    S32 n = LAST - 40;

    ASSERT_EQ_INT(SCENE_EDGE_FREE, SceneEdge_Step(&n, SPAN + 20, LAST - 40, MARGIN, 1));
    ASSERT_EQ_INT(LAST - 40, n);
}

static void test_closed_edge_holds_as_the_original(void) {
    S32 n;

    ASSERT_EQ_INT(SCENE_EDGE_HELD, walk(MARGIN + 10, MARGIN - 15, MARGIN, 0, &n));
    ASSERT_EQ_INT(MARGIN, n);
    ASSERT_EQ_INT(SCENE_EDGE_HELD, walk(SPAN - MARGIN - 10, SPAN + 15, MARGIN, 0, &n));
    ASSERT_EQ_INT(SPAN - MARGIN, n);
    /* A hit animation: held ten units further in. */
    ASSERT_EQ_INT(SCENE_EDGE_HELD, walk(MARGIN + 60, MARGIN - 5, MARGIN + 10, 0, &n));
    ASSERT_EQ_INT(MARGIN + 10, n);
}

/* Past the margin with nothing leading out: in freely, no further out, and not
   put back to the margin. */
static void test_closed_edge_behind_him(void) {
    S32 n;

    ASSERT_EQ_INT(SCENE_EDGE_HELD, walk(39, 20, MARGIN, 0, &n));
    ASSERT_EQ_INT(39, n);
    ASSERT_EQ_INT(SCENE_EDGE_FREE, walk(39, 60, MARGIN, 0, &n));
    ASSERT_EQ_INT(60, n);
    ASSERT_EQ_INT(SCENE_EDGE_FREE, walk(39, 39, MARGIN, 0, &n));
    ASSERT_EQ_INT(39, n);
    ASSERT_EQ_INT(SCENE_EDGE_HELD, walk(SPAN - 39, SPAN + 5, MARGIN, 0, &n));
    ASSERT_EQ_INT(SPAN - 39, n);
    ASSERT_EQ_INT(SCENE_EDGE_FREE, walk(SPAN - 39, SPAN - 60, MARGIN, 0, &n));
    ASSERT_EQ_INT(SPAN - 60, n);
}

int main(void) {
    RUN_TEST(test_side);
    RUN_TEST(test_the_last_coordinate_is_in_the_box);
    RUN_TEST(test_open_edge_is_continuous);
    RUN_TEST(test_arrival_is_inside);
    RUN_TEST(test_a_wall_before_an_open_edge);
    RUN_TEST(test_closed_edge_holds_as_the_original);
    RUN_TEST(test_closed_edge_behind_him);
    TEST_SUMMARY();
    return test_failures != 0;
}
