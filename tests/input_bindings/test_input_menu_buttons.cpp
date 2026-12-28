/* Host test: the pad's buttons no binding moves (Bindings_SetMenu, and Start in the fold).
 *
 * In a menu's own loop A confirms and B goes back, on a Nintendo pad and with the Vita's
 * layout the other way round; neither does what it is bound to. Out of a menu both do. One
 * held through the menu opening or closing does nothing until it is let go. Start opens the
 * game menu unless a file gave it to another action and the pad has another way in.
 */
#include "../test_harness.h"
#include <SYSTEM/INPUT.H>
#include <SYSTEM/KEYBOARD_KEYS.H>
#include "INPUT.H"
#include "held_keys.h"

#ifdef LBA2_GAMEPAD_STICK_LAYOUT
static const U32 CONFIRM = K_GAMEPAD_B, BACK = K_GAMEPAD_A;
#else
static const U32 CONFIRM = K_GAMEPAD_A, BACK = K_GAMEPAD_B;
#endif

static U32 poll(S32 menu, U32 key) {
    // What is down when the context is chosen is the poll before's, as in the engine.
    Bindings_SetGameplay(0);
    Bindings_SetMenu(menu);
    if (key)
        HoldOnly(key);
    else
        HoldNone();
    GetInput(0);
    return Input;
}

static void fresh() {
    HoldNone();
    ClearNoRepeatInput();
    RestoreInput();
    Bindings_SetEastConfirms(0);
    InitInput();
    poll(0, 0);
    poll(0, 0);
}

static void test_menu_buttons() {
    fresh();
    ASSERT_EQ_UINT(I_RETURN, poll(1, CONFIRM));
    poll(1, 0);
    ASSERT_EQ_UINT(I_MENUS, poll(1, BACK));
    poll(1, 0);
    ASSERT_EQ_UINT(I_ACTION_M, poll(1, K_GAMEPAD_X)); // X is bound, and still picks a row
}

static void test_out_of_a_menu_the_bindings_hold() {
    fresh();
    ASSERT_EQ_UINT(I_ACTION_ALWAYS, poll(0, K_GAMEPAD_A));
    poll(0, 0);
    ASSERT_EQ_UINT(I_RETURN, poll(0, K_GAMEPAD_B));
}

static void test_rebound_pad_still_works_a_menu() {
    fresh();
    for (S32 i = 0; i < MAX_INPUT_SLOTS; i++)
        GamepadKeys[i].Key1 = GamepadKeys[i].Key2 = 0;
    GamepadKeys[4].Key1 = K_GAMEPAD_A;
    InitInput();
    ASSERT_EQ_UINT(I_RETURN, poll(1, CONFIRM));
    poll(1, 0);
    ASSERT_EQ_UINT(I_MENUS, poll(1, BACK));
}

static void test_nintendo_pad() {
    fresh();
    Bindings_SetEastConfirms(1);
    ASSERT_EQ_UINT(K_GAMEPAD_B, Bindings_PadConfirm());
    ASSERT_EQ_UINT(I_RETURN, poll(1, K_GAMEPAD_B));
    poll(1, 0);
    ASSERT_EQ_UINT(I_MENUS, poll(1, K_GAMEPAD_A));
}

static void test_pad_changes_under_a_press() {
    fresh();
    poll(1, 0);
    poll(1, CONFIRM);
    Bindings_SetMenu(1);
    Bindings_SetEastConfirms(1); // the same button is still down on a pad of the other kind
    GetInput(0);
    ASSERT_EQ_UINT(0, Input & (I_RETURN | I_MENUS));
    fresh();
    poll(1, 0);
    Bindings_SetMenu(1);
    HoldOnly(K_GAMEPAD_B); // the press that brought the Nintendo pad in counts
    Bindings_SetEastConfirms(1);
    GetInput(0);
    ASSERT_EQ_UINT(I_RETURN, Input);
}

static void test_held_across() {
    fresh();
    ASSERT_EQ_UINT(I_MENUS, poll(1, BACK));
    ASSERT_EQ_UINT(0, poll(0, BACK)); // the menu closed under the press
    ASSERT_EQ_UINT(0, poll(0, BACK));
    ASSERT_EQ_UINT(0, poll(1, BACK)); // and another opened
    ASSERT_TRUE(!Bindings_MenuButtonDown(BACK));
    poll(1, 0);
    ASSERT_EQ_UINT(I_MENUS, poll(1, BACK));
    ASSERT_TRUE(Bindings_MenuButtonDown(BACK));

    fresh();
    ASSERT_EQ_UINT(I_ACTION_ALWAYS, poll(0, K_GAMEPAD_A));
    ASSERT_EQ_UINT(0, poll(1, K_GAMEPAD_A)); // held into a menu
}

static void test_start() {
    fresh();
    ASSERT_EQ_UINT(I_MENUS, poll(0, K_GAMEPAD_START));
    GamepadKeys[10].Key1 = 0; // cleared
    InitInput();
    ASSERT_EQ_UINT(I_MENUS, poll(0, K_GAMEPAD_START));
    GamepadKeys[10].Key1 = K_GAMEPAD_BACK; // moved, and Start left on nothing
    GamepadKeys[11].Key1 = 0;
    InitInput();
    ASSERT_EQ_UINT(I_MENUS, poll(0, K_GAMEPAD_START));
    GamepadKeys[12].Key1 = K_GAMEPAD_START; // on Pause, and the menu on Back: the file's choice
    InitInput();
    ASSERT_EQ_UINT(I_PAUSE, poll(0, K_GAMEPAD_START));
    ASSERT_EQ_UINT(I_MENUS, poll(0, K_GAMEPAD_BACK));
    GamepadKeys[10].Key1 = 0; // on Pause, and no way in: the menu
    InitInput();
    ASSERT_EQ_UINT(I_MENUS, poll(0, K_GAMEPAD_START));
}

static void test_older_recordings() {
    fresh();
    const U32 live = Bindings_GetContext();
    ASSERT_TRUE(live & BINDINGS_CONTEXT_MENU_BUTTONS);
    Bindings_SetContext(live & ~BINDINGS_CONTEXT_MENU_BUTTONS);
    ASSERT_EQ_UINT(I_RETURN, poll(1, K_GAMEPAD_B)); // as bound, or the Vita's Circle
    poll(1, 0);
    ASSERT_EQ_UINT(I_ACTION_ALWAYS, poll(1, K_GAMEPAD_A));
    GamepadKeys[10].Key1 = 0;
    InitInput();
    ASSERT_EQ_UINT(0, poll(1, K_GAMEPAD_START));
    Bindings_SetContext(live);
}

int main() {
    RUN_TEST(test_menu_buttons);
#ifndef LBA2_GAMEPAD_STICK_LAYOUT
    RUN_TEST(test_out_of_a_menu_the_bindings_hold);
#endif
    RUN_TEST(test_rebound_pad_still_works_a_menu);
    RUN_TEST(test_nintendo_pad);
#ifndef LBA2_GAMEPAD_STICK_LAYOUT // where B confirms on every pad
    RUN_TEST(test_pad_changes_under_a_press);
#endif
    RUN_TEST(test_held_across);
    RUN_TEST(test_start);
    RUN_TEST(test_older_recordings);
    TEST_SUMMARY();
    return test_failures != 0;
}
