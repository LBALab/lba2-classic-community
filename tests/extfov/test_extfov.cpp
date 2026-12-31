/* Host test for the exterior view lock's arithmetic (SOURCES/EXTFOV.H): the
 * focal and near clip Init3DExtView sets for a frame height, and the classic
 * camera's off-screen margins. All inline over plain values, so nothing here
 * boots the engine. */
#include "EXTFOV.H"
#include "test_harness.h"

/* Off is the fixed focal at any height, and the near clip that moves in with
 * the height above 480 and stays put at 480 and below. */
static void test_off_is_the_fixed_focal(void) {
    ASSERT_EQ_INT(600, ExtFov_Focal(0, 600, 480));
    ASSERT_EQ_INT(600, ExtFov_Focal(0, 600, 1080));
    ASSERT_EQ_INT(600, ExtFov_Focal(0, 600, 200));
    ASSERT_EQ_INT(3000, ExtFov_NearClip(0, 3000, 480));
    ASSERT_EQ_INT(2000, ExtFov_NearClip(0, 3000, 720));
    ASSERT_EQ_INT(1333, ExtFov_NearClip(0, 3000, 1080));
    ASSERT_EQ_INT(3000, ExtFov_NearClip(0, 3000, 200));
    ASSERT_EQ_INT(80, ExtFov_Pixels(0, 80, 1080));
}

/* On at 480 lines is the original too: the setting changes nothing there. */
static void test_on_at_the_base_height_is_the_original(void) {
    ASSERT_EQ_INT(600, ExtFov_Focal(1, 600, 480));
    ASSERT_EQ_INT(3000, ExtFov_NearClip(1, 3000, 480));
    ASSERT_EQ_INT(80, ExtFov_Pixels(1, 80, 480));
}

/* The focal follows the height, so the vertical view is the original's. */
static void test_the_focal_follows_the_height(void) {
    ASSERT_EQ_INT(900, ExtFov_Focal(1, 600, 720));
    ASSERT_EQ_INT(1000, ExtFov_Focal(1, 600, 800));
    ASSERT_EQ_INT(1350, ExtFov_Focal(1, 600, 1080));
    ASSERT_EQ_INT(250, ExtFov_Focal(1, 600, 200)); /* a shorter frame shows less, as the original would */
}

/* With the lock the frustum is the original's, and so is the near plane. */
static void test_the_near_clip_stays_put_under_the_lock(void) {
    ASSERT_EQ_INT(3000, ExtFov_NearClip(1, 3000, 720));
    ASSERT_EQ_INT(3000, ExtFov_NearClip(1, 3000, 1080));
    ASSERT_EQ_INT(3000, ExtFov_NearClip(1, 3000, 200));
}

/* The classic camera's margins, 1997 pixels, in this frame's pixels. */
static void test_the_margins_follow_the_focal(void) {
    ASSERT_EQ_INT(180, ExtFov_Pixels(1, 80, 1080));
    ASSERT_EQ_INT(225, ExtFov_Pixels(1, 100, 1080));
    ASSERT_EQ_INT(112, ExtFov_Pixels(1, 50, 1080));
    ASSERT_EQ_INT(120, ExtFov_Pixels(1, 80, 720));
}

/* A stroke is never thinner than the original's, and 1997's own at 480 lines or without the lock. */
static void test_a_stroke_keeps_its_share_of_the_screen(void) {
    ASSERT_EQ_INT(1, ExtFov_Stroke(0, 1, 1080));
    ASSERT_EQ_INT(2, ExtFov_Stroke(0, 2, 1080));
    ASSERT_EQ_INT(1, ExtFov_Stroke(1, 1, 480));
    ASSERT_EQ_INT(2, ExtFov_Stroke(1, 2, 480));
    ASSERT_EQ_INT(1, ExtFov_Stroke(1, 1, 200));
    ASSERT_EQ_INT(2, ExtFov_Stroke(1, 1, 720));
    ASSERT_EQ_INT(3, ExtFov_Stroke(1, 2, 720));
    ASSERT_EQ_INT(2, ExtFov_Stroke(1, 1, 1080));
    ASSERT_EQ_INT(5, ExtFov_Stroke(1, 2, 1080));
    ASSERT_EQ_INT(5, ExtFov_Stroke(1, 1, 2160));
    ASSERT_EQ_INT(9, ExtFov_Stroke(1, 2, 2160));
}

int main(void) {
    RUN_TEST(test_off_is_the_fixed_focal);
    RUN_TEST(test_on_at_the_base_height_is_the_original);
    RUN_TEST(test_the_focal_follows_the_height);
    RUN_TEST(test_the_near_clip_stays_put_under_the_lock);
    RUN_TEST(test_the_margins_follow_the_focal);
    RUN_TEST(test_a_stroke_keeps_its_share_of_the_screen);
    TEST_SUMMARY();
    return test_failures != 0;
}
