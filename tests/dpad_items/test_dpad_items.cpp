/* Host test: the items on the D-pad (SOURCES/DPADITEMS.CPP).
 *
 * What this pins:
 *
 *   - Giving an item to a shortcut takes it from the one that had it and replaces the one that
 *     was there; giving it again takes it off. No item is ever on two.
 *   - During a replay the change is borrowed, so the player's own items come back; otherwise it
 *     is set for good.
 *   - A press is a key going down with the setting on. One held as the setting comes on, or
 *     while the console has the input, is no press until it has come up.
 *   - The defaults are the four items the original has there, in the order of its slots, and a
 *     recording made before the setting replays with it off.
 *
 * The inventory and the use in play need the game: tests/automation/test_dpad_items.sh.
 */
#include "DPADITEMS.H"
#include "SETTINGS.H"

#include "COMMON.H"
#include "INPUT.H" /* the slots' own names */

#include "test_harness.h"

#include <stddef.h>
#include <string.h>

/* The surfaces the settings go to; none of them is under test here. */
void Settings_ReadConfig(const T_SETTING *, S32) {}
void Settings_WriteConfig(const T_SETTING *, S32) {}
void Settings_RegisterCvars(const T_SETTING *, S32) {}

static S32 s_borrows;

S32 Settings_Borrow(const T_SETTING *s, S32 value) {
    s_borrows++;
    *s->value = Settings_Coerce(s, value);
    return 1;
}

static void set_items(S32 right, S32 down, S32 up, S32 left) {
    DPadItem[DPAD_ITEM_RIGHT] = right;
    DPadItem[DPAD_ITEM_DOWN] = down;
    DPadItem[DPAD_ITEM_UP] = up;
    DPadItem[DPAD_ITEM_LEFT] = left;
}

static void assert_items(S32 right, S32 down, S32 up, S32 left) {
    ASSERT_EQ_INT(right, DPadItem[DPAD_ITEM_RIGHT]);
    ASSERT_EQ_INT(down, DPadItem[DPAD_ITEM_DOWN]);
    ASSERT_EQ_INT(up, DPadItem[DPAD_ITEM_UP]);
    ASSERT_EQ_INT(left, DPadItem[DPAD_ITEM_LEFT]);
}

static const T_SETTING *row(const char *cvar) {
    S32 count, i;
    const T_SETTING *table = DPadItems_Settings(&count);

    for (i = 0; i < count; i++) {
        if (!strcmp(table[i].cvar, cvar))
            return &table[i];
    }
    return NULL;
}

static void test_the_originals_four_to_begin_with(void) {
    static const struct {
        const char *cvar;
        S32 shortcut, item;
        U32 bit; /* of the second word INPUT.H names: slot 32 is its bit 0 */
    } rows[] = {
        {"dpad_item_right", DPAD_ITEM_RIGHT, FLAG_MECA_PINGOUIN, I_PINGOUIN},
        {"dpad_item_down", DPAD_ITEM_DOWN, FLAG_PROTOPACK, I_JETPACK},
        {"dpad_item_up", DPAD_ITEM_UP, FLAG_PROTECTION, I_PROTECTION},
        {"dpad_item_left", DPAD_ITEM_LEFT, FLAG_ANNEAU_FOUDRE, I_FOUDRE},
    };
    const T_SETTING *on = row("dpad_items");
    size_t i;

    ASSERT_EQ_INT(0, DPadItems);
    ASSERT_TRUE(on != NULL);
    ASSERT_EQ_INT(0, on->def);
    ASSERT_EQ_INT(SETTING_RECORDED, on->record);
    ASSERT_EQ_INT(SETTING_ABSENT_BEFORE, on->absent);
    ASSERT_EQ_INT(1, on->before.has);
    ASSERT_EQ_INT(0, on->before.value);

    assert_items(FLAG_MECA_PINGOUIN, FLAG_PROTOPACK, FLAG_PROTECTION, FLAG_ANNEAU_FOUDRE);
    for (i = 0; i < sizeof(rows) / sizeof(rows[0]); i++) {
        const T_SETTING *s = row(rows[i].cvar);
        ASSERT_TRUE(s != NULL);
        ASSERT_TRUE(s->value == &DPadItem[rows[i].shortcut]);
        ASSERT_EQ_INT(rows[i].item, s->def);
        ASSERT_EQ_UINT(rows[i].bit, 1U << rows[i].shortcut);
        ASSERT_EQ_INT(SETTING_RECORDED, s->record);
        /* None and every item of the inventory, and nothing past it. */
        ASSERT_EQ_INT(DPAD_ITEM_NONE, Settings_Coerce(s, DPAD_ITEM_NONE));
        ASSERT_EQ_INT(0, Settings_Coerce(s, 0));
        ASSERT_EQ_INT(MAX_INVENTORY - 1, Settings_Coerce(s, MAX_INVENTORY - 1));
        ASSERT_EQ_INT(rows[i].item, Settings_Coerce(s, MAX_INVENTORY));
        ASSERT_EQ_INT(rows[i].item, Settings_Coerce(s, -2));
    }
}

static void test_giving(void) {
    set_items(DPAD_ITEM_NONE, DPAD_ITEM_NONE, DPAD_ITEM_NONE, DPAD_ITEM_NONE);

    DPadItems_Give(DPAD_ITEM_UP, FLAG_PISTOLASER, FALSE);
    assert_items(DPAD_ITEM_NONE, DPAD_ITEM_NONE, FLAG_PISTOLASER, DPAD_ITEM_NONE);
    ASSERT_EQ_INT(DPAD_ITEM_UP, DPadItems_ShortcutOf(FLAG_PISTOLASER));

    /* On a second one: it moves. */
    DPadItems_Give(DPAD_ITEM_LEFT, FLAG_PISTOLASER, FALSE);
    assert_items(DPAD_ITEM_NONE, DPAD_ITEM_NONE, DPAD_ITEM_NONE, FLAG_PISTOLASER);
    ASSERT_EQ_INT(DPAD_ITEM_LEFT, DPadItems_ShortcutOf(FLAG_PISTOLASER));

    /* Another in its place: the first is on none. Item 0, the holomap, is one like the others. */
    DPadItems_Give(DPAD_ITEM_LEFT, FLAG_HOLOMAP, FALSE);
    assert_items(DPAD_ITEM_NONE, DPAD_ITEM_NONE, DPAD_ITEM_NONE, FLAG_HOLOMAP);
    ASSERT_EQ_INT(DPAD_ITEM_NONE, DPadItems_ShortcutOf(FLAG_PISTOLASER));

    /* Onto one that has another: both change. */
    DPadItems_Give(DPAD_ITEM_RIGHT, FLAG_DART, FALSE);
    DPadItems_Give(DPAD_ITEM_LEFT, FLAG_DART, FALSE);
    assert_items(DPAD_ITEM_NONE, DPAD_ITEM_NONE, DPAD_ITEM_NONE, FLAG_DART);

    /* The same again: off. */
    DPadItems_Give(DPAD_ITEM_LEFT, FLAG_DART, FALSE);
    assert_items(DPAD_ITEM_NONE, DPAD_ITEM_NONE, DPAD_ITEM_NONE, DPAD_ITEM_NONE);
    ASSERT_EQ_INT(0, s_borrows);
}

/* A config written by hand can have an item on two; giving it leaves it on the one. */
static void test_a_config_with_the_same_twice(void) {
    set_items(FLAG_GANT, FLAG_GANT, FLAG_GANT, FLAG_DART);
    DPadItems_Give(DPAD_ITEM_LEFT, FLAG_GANT, FALSE);
    assert_items(DPAD_ITEM_NONE, DPAD_ITEM_NONE, DPAD_ITEM_NONE, FLAG_GANT);
}

static void test_a_replay_borrows(void) {
    set_items(FLAG_GANT, DPAD_ITEM_NONE, DPAD_ITEM_NONE, DPAD_ITEM_NONE);
    s_borrows = 0;
    DPadItems_Give(DPAD_ITEM_DOWN, FLAG_GANT, TRUE);
    assert_items(DPAD_ITEM_NONE, FLAG_GANT, DPAD_ITEM_NONE, DPAD_ITEM_NONE);
    ASSERT_EQ_INT(2, s_borrows); /* the two that changed, and no other */
    s_borrows = 0;
}

static S32 poll(U32 held) {
    DPadItems_Poll(held, FALSE);
    return DPadItems_Pressed();
}

static void test_a_press_is_the_key_going_down(void) {
    const U32 up = 1U << DPAD_ITEM_UP, right = 1U << DPAD_ITEM_RIGHT;

    DPadItems = 1;
    poll(0);
    ASSERT_EQ_INT(DPAD_ITEM_UP, poll(up));
    ASSERT_EQ_INT(DPAD_ITEM_NONE, poll(up));
    ASSERT_EQ_INT(DPAD_ITEM_RIGHT, poll(up | right)); /* a second key, with the first still down */
    ASSERT_EQ_INT(DPAD_ITEM_NONE, poll(right));
    ASSERT_EQ_INT(DPAD_ITEM_UP, poll(up | right));
    ASSERT_EQ_INT(DPAD_ITEM_NONE, poll(0));

    /* With the console open nothing is pressed, and what is down as it closes is no press. */
    DPadItems_Poll(0, TRUE);
    DPadItems_Poll(up, TRUE);
    ASSERT_EQ_INT(DPAD_ITEM_NONE, DPadItems_Pressed());
    ASSERT_EQ_INT(DPAD_ITEM_NONE, poll(up));
    poll(0);
    ASSERT_EQ_INT(DPAD_ITEM_UP, poll(up));

    /* Off, no key is a press; nor is the one that is down as it comes on. */
    DPadItems = 0;
    ASSERT_EQ_INT(DPAD_ITEM_NONE, DPadItems_Pressed());
    ASSERT_EQ_INT(DPAD_ITEM_NONE, poll(0));
    ASSERT_EQ_INT(DPAD_ITEM_NONE, poll(right));
    DPadItems = 1;
    ASSERT_EQ_INT(DPAD_ITEM_NONE, DPadItems_Pressed());
    ASSERT_EQ_INT(DPAD_ITEM_NONE, poll(right));
    poll(0);
    ASSERT_EQ_INT(DPAD_ITEM_RIGHT, poll(right));
    DPadItems = 0;
}

int main(void) {
    RUN_TEST(test_the_originals_four_to_begin_with);
    RUN_TEST(test_giving);
    RUN_TEST(test_a_config_with_the_same_twice);
    RUN_TEST(test_a_replay_borrows);
    RUN_TEST(test_a_press_is_the_key_going_down);
    TEST_SUMMARY();
    return test_failures != 0;
}
