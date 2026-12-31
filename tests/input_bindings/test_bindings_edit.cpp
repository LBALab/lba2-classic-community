/* Host test: changing the binding tables a key at a time (SOURCES/BINDINGS_EDIT.CPP), as the
 * menu's Keys and buttons page does.
 *
 * A key set, cleared, moved between an action's two cells and swapped with the action that has
 * it; what a key can be; the pad's Start, which stays on Menus and goes nowhere else, unless a
 * file already moved it; and one device put back while the other keeps its own.
 */
#include "../test_harness.h"
#include <SYSTEM/INPUT.H>
#include <SYSTEM/KEYBOARD_KEYS.H>
#include <string.h>
#include "BINDINGS_EDIT.H"
#include "INPUT.H"
#include "INPUT_BINDINGS.H"
#include "held_keys.h"

enum { KEYS = BINDEDIT_KEYBOARD,
       PAD = BINDEDIT_PAD };
enum { UP = 0,
       THROW = 4,
       INVENTORY = 6,
       ACTION = 7,
       MENUS = 10,
       DODGE = 13,
       PAUSE = 12,
       HELP = 18,
       LIGHTNING = 35 };

static void fresh() {
    HoldNone();
    ClearNoRepeatInput();
    RestoreInput();
    InitInput();
}
static U32 folded(U32 key) {
    HoldOnly(key);
    GetInput(0);
    HoldNone();
    return Input;
}

static void test_set_and_clear() {
    fresh();
    const U32 second = BindEdit_Get(KEYS, UP, 1);
    BindEdit_Set(KEYS, UP, 0, K_Z);
    ASSERT_EQ_UINT(K_Z, BindEdit_Get(KEYS, UP, 0));
    ASSERT_EQ_UINT(second, BindEdit_Get(KEYS, UP, 1));
    ASSERT_EQ_UINT(I_UP, folded(K_Z)); // the input table is rebuilt, not left for a restart
    BindEdit_Set(KEYS, UP, 1, K_Z);    // to the action's other cell: it is there once
    ASSERT_EQ_UINT(0, BindEdit_Get(KEYS, UP, 0));
    ASSERT_EQ_UINT(K_Z, BindEdit_Get(KEYS, UP, 1));
    BindEdit_Set(KEYS, UP, 1, 0);
    ASSERT_EQ_UINT(0, folded(K_Z));
}

static void test_swap() {
    fresh();
    S32 n = -1;
    const U32 y = BindEdit_Get(PAD, INVENTORY, 0), x = BindEdit_Get(PAD, ACTION, 0);
    ASSERT_EQ_INT(INVENTORY, BindEdit_Holder(PAD, ACTION, y, &n));
    ASSERT_EQ_INT(0, n);
    ASSERT_EQ_INT(-1, BindEdit_Holder(PAD, INVENTORY, y, &n)); // its own is no clash
    ASSERT_EQ_INT(-1, BindEdit_Holder(PAD, ACTION, 0, &n));    // nor are two empty cells
    ASSERT_EQ_UINT(x, BindEdit_SwapGives(PAD, ACTION, 0, INVENTORY, 0));
    BindEdit_Swap(PAD, ACTION, 0, INVENTORY, 0);
    ASSERT_EQ_UINT(y, BindEdit_Get(PAD, ACTION, 0));
    ASSERT_EQ_UINT(x, BindEdit_Get(PAD, INVENTORY, 0));
    // From an empty cell the holder is left with none.
    ASSERT_EQ_UINT(0, BindEdit_SwapGives(PAD, PAUSE, 0, INVENTORY, 0));
    BindEdit_Swap(PAD, PAUSE, 0, INVENTORY, 0);
    ASSERT_EQ_UINT(x, BindEdit_Get(PAD, PAUSE, 0));
    ASSERT_EQ_UINT(0, BindEdit_Get(PAD, INVENTORY, 0));
    // A key a file put on both: the holder would get what it has, so it gets nothing.
    fresh();
    BindEdit_Set(KEYS, HELP, 0, K_Z);
    BindEdit_Set(KEYS, PAUSE, 0, K_X);
    BindEdit_Set(KEYS, PAUSE, 1, K_Z);
    ASSERT_EQ_UINT(0, BindEdit_SwapGives(KEYS, HELP, 0, PAUSE, 0));
}

static void test_allowed() {
    ASSERT_TRUE(BindEdit_Allowed(KEYS, K_Z));
    ASSERT_TRUE(!BindEdit_Allowed(KEYS, K_ESC));
    ASSERT_TRUE(!BindEdit_Allowed(KEYS, 0));
    ASSERT_TRUE(!BindEdit_Allowed(KEYS, K_GAMEPAD_A));
    ASSERT_TRUE(BindEdit_Allowed(PAD, K_GAMEPAD_A));
    ASSERT_TRUE(BindEdit_Allowed(PAD, K_GAMEPAD_BASE + K_GAMEPAD_COUNT - 1));
    ASSERT_TRUE(!BindEdit_Allowed(PAD, K_GAMEPAD_BASE + K_GAMEPAD_COUNT));
    ASSERT_TRUE(!BindEdit_Allowed(PAD, K_GAMEPAD_START));
    ASSERT_TRUE(!BindEdit_Allowed(PAD, K_GAMEPAD_GUIDE));
    ASSERT_TRUE(!BindEdit_Allowed(PAD, K_Z));
}

static void test_start() {
    // As shipped, and with Menus cleared in the file, where Start still opens it.
    for (int cleared = 0; cleared < 2; cleared++) {
        fresh();
        if (cleared)
            GamepadKeys[MENUS].Key1 = GamepadKeys[MENUS].Key2 = 0;
        ASSERT_TRUE(BindEdit_Fixed(PAD, MENUS, 0));
        ASSERT_TRUE(!BindEdit_Fixed(PAD, MENUS, 1));
        ASSERT_TRUE(!BindEdit_Fixed(KEYS, MENUS, 0));
        BindEdit_Set(PAD, MENUS, 0, 0);
        ASSERT_EQ_UINT(K_GAMEPAD_START, BindEdit_Get(PAD, MENUS, 0));
        // A second button beside it, and off again.
        BindEdit_Swap(PAD, MENUS, 1, INVENTORY, 0);
        ASSERT_EQ_UINT(K_GAMEPAD_START, BindEdit_Get(PAD, MENUS, 0));
        ASSERT_EQ_UINT(K_GAMEPAD_Y, BindEdit_Get(PAD, MENUS, 1));
        ASSERT_EQ_UINT(0, BindEdit_Get(PAD, INVENTORY, 0));
        ASSERT_EQ_UINT(I_MENUS, folded(K_GAMEPAD_Y));
        ASSERT_EQ_UINT(I_MENUS, folded(K_GAMEPAD_START));
        BindEdit_Set(PAD, MENUS, 1, 0);
        ASSERT_EQ_UINT(0, BindEdit_Get(PAD, MENUS, 1));
        ASSERT_EQ_UINT(I_MENUS, folded(K_GAMEPAD_START));
    }
}

static void test_start_moved_by_a_file() {
    fresh();
    GamepadKeys[MENUS].Key1 = K_GAMEPAD_BACK;
    GamepadKeys[PAUSE].Key1 = K_GAMEPAD_START;
    InitInput();
    ASSERT_TRUE(!BindEdit_Fixed(PAD, MENUS, 0));
    ASSERT_EQ_UINT(K_GAMEPAD_BACK, BindEdit_Get(PAD, MENUS, 0));
    ASSERT_EQ_UINT(K_GAMEPAD_START, BindEdit_Get(PAD, PAUSE, 0));
    // Start goes to no action but Menus, so a swap gives none away.
    ASSERT_EQ_UINT(0, BindEdit_SwapGives(PAD, PAUSE, 0, INVENTORY, 0));
    // Menus' last other button cleared, or Pause's Start: it opens the menu again.
    BindEdit_Set(PAD, PAUSE, 0, 0);
    ASSERT_TRUE(BindEdit_Fixed(PAD, MENUS, 0));
    ASSERT_EQ_UINT(K_GAMEPAD_BACK, BindEdit_Get(PAD, MENUS, 1));
    ASSERT_EQ_UINT(I_MENUS, folded(K_GAMEPAD_START));
}

static void test_reset_one_device() {
    fresh();
    T_DEF_KEY keys[MAX_INPUT_SLOTS];
    memcpy(keys, DefKeys, sizeof keys);
    BindEdit_Set(KEYS, LIGHTNING, 1, K_Z);
    BindEdit_Set(PAD, LIGHTNING, 1, K_GAMEPAD_DPAD_UP);
    BindEdit_Reset(PAD);
    ASSERT_EQ_INT(0, memcmp(GamepadKeys, GamepadKeysDefault, sizeof keys));
    ASSERT_EQ_UINT(K_Z, BindEdit_Get(KEYS, LIGHTNING, 1));
    BindEdit_Set(PAD, LIGHTNING, 1, K_GAMEPAD_DPAD_UP);
    BindEdit_Reset(KEYS);
    ASSERT_EQ_INT(0, memcmp(DefKeys, keys, sizeof keys));
    ASSERT_EQ_UINT(K_GAMEPAD_DPAD_UP, BindEdit_Get(PAD, LIGHTNING, 1));
    ASSERT_EQ_UINT(0, folded(K_Z));
}

int main() {
    RUN_TEST(test_set_and_clear);
    RUN_TEST(test_swap);
    RUN_TEST(test_allowed);
    RUN_TEST(test_start);
    RUN_TEST(test_start_moved_by_a_file);
    RUN_TEST(test_reset_one_device);
    TEST_SUMMARY();
    return test_failures != 0;
}
