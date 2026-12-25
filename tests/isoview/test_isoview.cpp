/* Host test for the interior view's scale (SOURCES/ISOVIEW.H): the IsoScale
 * Init3DView sets for a frame height, 256 being the 1997 scale. */
#include "ISOVIEW.H"
#include "test_harness.h"

/* Off is the 1997 scale at any height. */
static void test_off_is_the_1997_scale(void) {
    ASSERT_EQ_INT(256, IsoView_Scale(0, 480));
    ASSERT_EQ_INT(256, IsoView_Scale(0, 1080));
    ASSERT_EQ_INT(256, IsoView_Scale(0, 2160));
}

/* At 480 lines and below every value is the original. */
static void test_the_base_height_is_the_original(void) {
    ASSERT_EQ_INT(256, IsoView_Scale(1, 480));
    ASSERT_EQ_INT(256, IsoView_Scale(2, 480));
    ASSERT_EQ_INT(256, IsoView_Scale(1, 200));
    ASSERT_EQ_INT(256, IsoView_Scale(2, 200));
}

/* 1 follows the height: the frame shows the 1997 height of room. */
static void test_the_view_follows_the_height(void) {
    ASSERT_EQ_INT(384, IsoView_Scale(1, 720));
    ASSERT_EQ_INT(576, IsoView_Scale(1, 1080));
    ASSERT_EQ_INT(768, IsoView_Scale(1, 1440));
    ASSERT_EQ_INT(1152, IsoView_Scale(1, 2160));
}

/* 2 takes whole steps of 480 lines, a little more room than 1997's between them. */
static void test_whole_steps(void) {
    ASSERT_EQ_INT(256, IsoView_Scale(2, 720));
    ASSERT_EQ_INT(512, IsoView_Scale(2, 1080));
    ASSERT_EQ_INT(768, IsoView_Scale(2, 1440));
    ASSERT_EQ_INT(1024, IsoView_Scale(2, 2160));
}

int main(void) {
    RUN_TEST(test_off_is_the_1997_scale);
    RUN_TEST(test_the_base_height_is_the_original);
    RUN_TEST(test_the_view_follows_the_height);
    RUN_TEST(test_whole_steps);
    TEST_SUMMARY();
    return test_failures != 0;
}
