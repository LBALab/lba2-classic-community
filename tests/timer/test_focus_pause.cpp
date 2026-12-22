/* The game clock while the window is in the background (TIMER.CPP HandleEventsTimer).
 *
 * The game pauses there, as the original did, and the pause drops the time spent away: a
 * lock alone is transparent (test_timer_lock_window) and would credit the whole absence on
 * return, ending every deadline on TimerRefHR at once and moving whatever runs at a speed
 * the whole absence in one frame. The timer releases only the lock it took itself, so a
 * focus gain never frees a lock held by someone else. A window that never had the focus
 * keeps running, and a run that ignores the focus keeps running.
 *
 * Driven in fixed-dt mode, so the wall clock is virtual and every step is 16 ms.
 * CPP-only host test; compiles the real TIMER.CPP.
 */
#include "../test_harness.h"
#include <SYSTEM/TIMER.H>

#include <string.h>

/* The window layer's focus flag, which the event pump updates after the timer has seen the
   event (ManageEvents). Kept in step here so the timer sees what it sees in the game. */
bool AppActive = true;

static void focus(bool gained) {
    PlatformEvent event;
    memset(&event, 0, sizeof(event));
    event.type = gained ? PLATFORM_EVENT_WINDOW_FOCUS_GAINED : PLATFORM_EVENT_WINDOW_FOCUS_LOST;
    HandleEventsTimer(&event);
    AppActive = gained;
}

static void ticks(int n) {
    for (int i = 0; i < n; i++) {
        Timer_FixedDtAdvance();
        ManageTime();
    }
}

static U32 start(void) {
    Timer_SetIgnoreFocus(0);
    AppActive = true;
    Timer_EnableFixedDt(16);
    ManageTime();
    return TimerRefHR;
}

static void test_a_pause_drops_the_time_away(void) {
    const U32 t0 = start();
    ticks(10);
    ASSERT_EQ_INT(160, (int)(TimerRefHR - t0));

    focus(false);
    ticks(100); /* 1.6 s in another window */
    ASSERT_EQ_INT(160, (int)(TimerRefHR - t0));

    focus(true);
    ManageTime();
    ASSERT_EQ_INT(160, (int)(TimerRefHR - t0)); /* not 1760: nothing caught up on */

    ticks(10);
    ASSERT_EQ_INT(320, (int)(TimerRefHR - t0));
}

static void test_a_pause_inside_a_lock_keeps_that_lock(void) {
    const U32 t0 = start();
    LockTimer(); /* a lock around work, held across the focus going and coming back */
    focus(false);
    ticks(10);
    focus(true);
    ticks(5);
    ASSERT_EQ_INT(0, (int)(TimerRefHR - t0));
    UnlockTimer();
    ManageTime();
    ASSERT_EQ_INT(80, (int)(TimerRefHR - t0)); /* the 5 steps after the pause, still credited */
}

static void test_a_focus_gain_keeps_a_lock_it_did_not_take(void) {
    const U32 t0 = start();
    AppActive = false; /* the window's first focus, as at start-up */
    LockTimer();       /* someone else's lock, a render say */
    focus(true);
    ticks(5);
    ASSERT_EQ_INT(0, (int)(TimerRefHR - t0));
    UnlockTimer();
    ManageTime();
    ASSERT_EQ_INT(80, (int)(TimerRefHR - t0)); /* a lock is transparent: its 5 steps credited */
}

static void test_a_window_never_focused_keeps_running(void) {
    const U32 t0 = start();
    AppActive = false; /* started behind another window */
    focus(false);
    ticks(5);
    ASSERT_EQ_INT(80, (int)(TimerRefHR - t0));
    focus(true);
}

static void test_a_batch_run_ignores_the_focus(void) {
    const U32 t0 = start();
    Timer_SetIgnoreFocus(1);
    focus(false);
    ticks(5);
    ASSERT_EQ_INT(80, (int)(TimerRefHR - t0));
    focus(true);
    Timer_SetIgnoreFocus(0);
}

static void test_ignoring_the_focus_while_away_frees_the_clock(void) {
    const U32 t0 = start();
    focus(false);
    ticks(10);
    Timer_SetIgnoreFocus(1); /* a driver attached while the window was in the background */
    focus(true);
    ticks(10);
    ASSERT_EQ_INT(160, (int)(TimerRefHR - t0));
    Timer_SetIgnoreFocus(0);
}

int main(void) {
    RUN_TEST(test_a_pause_drops_the_time_away);
    RUN_TEST(test_a_pause_inside_a_lock_keeps_that_lock);
    RUN_TEST(test_a_focus_gain_keeps_a_lock_it_did_not_take);
    RUN_TEST(test_a_window_never_focused_keeps_running);
    RUN_TEST(test_a_batch_run_ignores_the_focus);
    RUN_TEST(test_ignoring_the_focus_while_away_frees_the_clock);
    TEST_SUMMARY();
    return test_failures != 0;
}
