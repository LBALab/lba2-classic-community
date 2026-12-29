/* Host test for the operand bytes behind a move in SET_DIR and SET_DIR_OBJ
 * (SOURCES/LIFEOPERANDS.H), which fix_script_orders steps over when the ordered object is
 * dead: one for the moves that name an object to follow or a point to circle, none for the
 * others. AdjustDirObject (GERELIFE.CPP) reads the same ones. */
#include "LIFEOPERANDS.H"
#include "test_harness.h"

static void test_moves_that_name_something(void) {
    ASSERT_EQ_INT(1, LifeOperands_AfterMove(MOVE_FOLLOW));
    ASSERT_EQ_INT(1, LifeOperands_AfterMove(MOVE_SAME_XZ));
    ASSERT_EQ_INT(1, LifeOperands_AfterMove(MOVE_SAME_XZ_BETA));
    ASSERT_EQ_INT(1, LifeOperands_AfterMove(MOVE_CIRCLE));
    ASSERT_EQ_INT(1, LifeOperands_AfterMove(MOVE_CIRCLE2));
}

static void test_the_other_moves(void) {
    ASSERT_EQ_INT(0, LifeOperands_AfterMove(NO_MOVE));
    ASSERT_EQ_INT(0, LifeOperands_AfterMove(MOVE_MANUAL));
    ASSERT_EQ_INT(0, LifeOperands_AfterMove(MOVE_TRACK));
    ASSERT_EQ_INT(0, LifeOperands_AfterMove(MOVE_FOLLOW_2));
    ASSERT_EQ_INT(0, LifeOperands_AfterMove(MOVE_TRACK_ATTACK));
    ASSERT_EQ_INT(0, LifeOperands_AfterMove(MOVE_PINGOUIN));
    ASSERT_EQ_INT(0, LifeOperands_AfterMove(MOVE_WAGON));
    ASSERT_EQ_INT(0, LifeOperands_AfterMove(MOVE_BUGGY));
    ASSERT_EQ_INT(0, LifeOperands_AfterMove(MOVE_BUGGY_MANUAL));
}

int main(void) {
    RUN_TEST(test_moves_that_name_something);
    RUN_TEST(test_the_other_moves);
    TEST_SUMMARY();
    return test_failures != 0;
}
