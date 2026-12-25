/* Host test: lock-on's own rules (SOURCES/LOCKON.CPP).
 *
 * What this pins:
 *
 *   - Which object a press takes: the nearest; right after a lock was let go, the next one in
 *     the scene's order, so that several presses take all of them in turn.
 *   - A press is the key going down. It waits for a target as long as the key is held, and takes
 *     one. A key that is down at a new scene or a load is no press until it has come up, nor is
 *     one still down when its target is lost.
 *
 * The object tests and the turn need the game: tests/automation/test_lock_on.sh.
 */
#include "LOCKON.H"
#include "SETTINGS.H"

#include "test_harness.h"

#include <stddef.h>

/* The surfaces the settings go to; none of them is under test here. */
void Settings_ReadConfig(const T_SETTING *, S32) {}
void Settings_WriteConfig(const T_SETTING *, S32) {}
void Settings_RegisterCvars(const T_SETTING *, S32) {}
U32 ReadConfigKey(const char *, U32 def, U32) { return def; }

static T_LOCKON s_lock;

static S32 press(const S32 *nums, const S32 *dists, S32 count, U32 now) {
    if (LockOn_Press(&s_lock, TRUE, now))
        LockOn_Take(&s_lock, nums, dists, count, now);
    return s_lock.target;
}

static void release(U32 now) {
    LockOn_Press(&s_lock, FALSE, now);
}

static void fresh(void) {
    LockOn_Reset(&s_lock);
    release(0);
}

static void test_the_nearest(void) {
    static const S32 nums[] = {4, 7, 9};
    static const S32 dists[] = {3000, 1200, 5000};

    fresh();
    ASSERT_EQ_INT(7, press(nums, dists, 3, 1000));
    release(1100);
    ASSERT_EQ_INT(LOCKON_NONE, s_lock.target);
    /* long enough after, the nearest again */
    ASSERT_EQ_INT(7, press(nums, dists, 3, 1100 + LOCKON_AGAIN_MS));
}

static void test_the_next_one(void) {
    static const S32 nums[] = {4, 7, 9};
    static const S32 dists[] = {3000, 1200, 5000};
    static const S32 moved[] = {1100, 1200, 1300};

    fresh();
    ASSERT_EQ_INT(7, press(nums, dists, 3, 1000));
    release(2000);
    ASSERT_EQ_INT(9, press(nums, dists, 3, 2100));
    release(3000);
    ASSERT_EQ_INT(4, press(nums, moved, 3, 3100));
    release(4000);
    ASSERT_EQ_INT(7, press(nums, dists, 3, 4100));
    release(5000);
    /* wherever they have gone in between, all of them have their turn */
    ASSERT_EQ_INT(9, press(nums, moved, 3, 5100));
}

static void test_the_last_one_gone(void) {
    static const S32 nums[] = {4, 7};
    static const S32 dists[] = {3000, 1200};
    static const S32 left[] = {4};
    static const S32 leftDist[] = {3000};

    fresh();
    ASSERT_EQ_INT(7, press(nums, dists, 2, 1000));
    release(2000);
    ASSERT_EQ_INT(4, press(left, leftDist, 1, 2100));
    release(3000);
    /* alone, it is the next one too */
    ASSERT_EQ_INT(4, press(left, leftDist, 1, 3100));
    release(4000);
    ASSERT_EQ_INT(LOCKON_NONE, press(NULL, NULL, 0, 4100));
}

static void test_the_last_one_back(void) {
    static const S32 nums[] = {1, 4};
    static const S32 dists[] = {800, 3000};

    fresh();
    ASSERT_EQ_INT(1, press(nums, dists, 2, 1000));
    LockOn_Lose(&s_lock); /* the penguin explodes, and he has another out at once */
    release(1100);
    ASSERT_EQ_INT(1, press(nums, dists, 2, 1200));
}

static void test_a_press_waits(void) {
    static const S32 nums[] = {4};
    static const S32 dists[] = {900};

    fresh();
    ASSERT_EQ_INT(LOCKON_NONE, press(NULL, NULL, 0, 10));
    ASSERT_EQ_INT(LOCKON_NONE, press(NULL, NULL, 0, 20));
    ASSERT_EQ_INT(4, press(nums, dists, 1, 30));
    release(40);
    ASSERT_EQ_INT(LOCKON_NONE, press(NULL, NULL, 0, 50));
    release(60); /* and no longer than that */
    ASSERT_EQ_INT(FALSE, LockOn_Press(&s_lock, FALSE, 70));
    ASSERT_EQ_INT(LOCKON_NONE, s_lock.target);
}

static void test_a_press_is_an_edge(void) {
    static const S32 nums[] = {4};
    static const S32 dists[] = {900};

    LockOn_Reset(&s_lock); /* a load with the key held down */
    ASSERT_EQ_INT(LOCKON_NONE, press(nums, dists, 1, 10));
    ASSERT_EQ_INT(LOCKON_NONE, press(nums, dists, 1, 20));
    release(30);
    ASSERT_EQ_INT(4, press(nums, dists, 1, 40));

    /* Dropped by the game with the key still down: no new target from that key. */
    LockOn_Lose(&s_lock);
    ASSERT_EQ_INT(LOCKON_NONE, press(nums, dists, 1, 60));
    release(70);
    ASSERT_EQ_INT(4, press(nums, dists, 1, 80));
}

int main(void) {
    RUN_TEST(test_the_nearest);
    RUN_TEST(test_the_next_one);
    RUN_TEST(test_the_last_one_gone);
    RUN_TEST(test_the_last_one_back);
    RUN_TEST(test_a_press_waits);
    RUN_TEST(test_a_press_is_an_edge);
    TEST_SUMMARY();
    return test_failures != 0;
}
