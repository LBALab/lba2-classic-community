/* Host test: the weapon wheel's own rules (SOURCES/WEAPON_WHEEL.CPP).
 *
 * What this pins:
 *
 *   - Which weapon a stick points at: every angle is the nearest of the seven places, and a stick
 *     less than half way out is none. The arrows and the D-pad reach all seven too, and a
 *     diagonal let go one key at a time does not slip to the place next to it.
 *   - Next and previous take owned weapons only, round the ring, from no weapon too.
 *   - A notch of the mouse wheel is one key press in one poll, all of them come out, and one
 *     turned while the wheel was somebody else's does not.
 *   - A turn takes the weapon it stops at, once, and the ones it passes never.
 *   - With weapon_wheel off nothing is held, no notch is read and the mouse wheel is left alone.
 *
 * The switch itself needs the game: tests/automation/test_weapon_wheel.sh.
 */
#include "WEAPON_WHEEL.H"

#include "FOLLOWCAM.H"
#include "INPUT.H"
#include "JOYSTICK.H"
#include "MENU_INPUT.H"
#include "SETTINGS.H"

#include <SYSTEM/KEYBOARD.H>
#include <SYSTEM/KEYBOARD_KEYS.H>
#include <SYSTEM/MOUSE.H>

#include "test_harness.h"

#include <math.h>

/* The surfaces the settings go to; none of them is under test here. */
void Settings_ReadConfig(const T_SETTING *, S32) {}
void Settings_WriteConfig(const T_SETTING *, S32) {}
void Settings_RegisterCvars(const T_SETTING *, S32) {}
U32 ReadConfigKey(const char *, U32 def, U32) { return def; }

/* The devices. */
U8 TabKeys[TABKEYS_NUM_KEYS];
S32 JoystickDeadzone = 8000;
static S32 s_turned = 0;   /* notches nobody has read */
static S32 s_zoom = FALSE; /* the mouse wheel is the Auto camera's */
static U32 s_consoleKey = 0;
static S16 s_stickX = 0, s_stickY = 0;

S32 CheckKey(U32 key) {
    return key < 256 ? TabKeys[key] & 0x80 : TabKeys[256 - 32 + (key >> 3)] & (1 << (key & 7));
}
S32 FollowCamTakesMouseWheel(void) { return s_zoom; }
S32 ConsoleHoldsKey(U32 key) { return key == s_consoleKey; }
S32 ConsumeMouseWheelY(void) {
    const S32 v = s_turned;

    s_turned = 0;
    return v;
}
void JoystickGetRightStick(S16 *x, S16 *y) {
    *x = s_stickX;
    *y = s_stickY;
}

static S32 at_angle(double degrees, S32 reach) { /* clockwise from the top */
    const double a = degrees * 3.14159265358979 / 180;

    return WeaponWheel_PointedAt((S32)lround(sin(a) * reach), (S32)lround(-cos(a) * reach));
}

static void test_stick(void) {
    for (int d = 0; d < 360; d++) {
        const double middle = d * WEAPON_WHEEL_PLACES / 360.0;

        if (fabs(middle - floor(middle) - 0.5) < 0.02) /* half way between two */
            continue;
        ASSERT_EQ_INT((int)floor(middle + 0.5) % WEAPON_WHEEL_PLACES, at_angle(d, 32767));
        ASSERT_EQ_INT(at_angle(d, 32767), at_angle(d, 17000));
        ASSERT_EQ_INT(WEAPON_WHEEL_NONE, at_angle(d, 15000));
    }
    ASSERT_EQ_INT(WEAPON_WHEEL_NONE, WeaponWheel_PointedAt(0, 0));
    ASSERT_TRUE(WeaponWheel_PointedAt(-32768, -32768) == 6);
}

/* Where a place is drawn is where a stick points at it. */
static void test_places(void) {
    for (S32 n = 0; n < WEAPON_WHEEL_PLACES; n++) {
        S32 x, y;

        WeaponWheel_Place(n, 32767, &x, &y);
        ASSERT_EQ_INT(n, WeaponWheel_PointedAt(x, y));
    }
}

static void test_arrows(void) {
    static const struct {
        U32 dirs;
        S32 place;
    } wanted[] = {
        {MENU_INPUT_UP, 0},
        {MENU_INPUT_UP | MENU_INPUT_RIGHT, 1},
        {MENU_INPUT_RIGHT, 2},
        {MENU_INPUT_DOWN | MENU_INPUT_RIGHT, 3},
        {MENU_INPUT_DOWN | MENU_INPUT_LEFT, 4},
        {MENU_INPUT_LEFT, 5},
        {MENU_INPUT_UP | MENU_INPUT_LEFT, 6},
        {MENU_INPUT_LEFT | MENU_INPUT_RIGHT, WEAPON_WHEEL_NONE},
        {0, WEAPON_WHEEL_NONE},
    };

    for (size_t i = 0; i < sizeof wanted / sizeof wanted[0]; i++) {
        T_WEAPON_WHEEL_DIRS keys = {0, 0, FALSE};

        ASSERT_EQ_INT(wanted[i].place, WeaponWheel_PointedByKeys(&keys, wanted[i].dirs, 5000));
    }
}

static void test_a_diagonal_let_go(void) {
    T_WEAPON_WHEEL_DIRS keys = {0, 0, FALSE};

    /* pressed one key after the other: each counts at once */
    ASSERT_EQ_INT(0, WeaponWheel_PointedByKeys(&keys, MENU_INPUT_UP, 1000));
    ASSERT_EQ_INT(1, WeaponWheel_PointedByKeys(&keys, MENU_INPUT_UP | MENU_INPUT_RIGHT, 1010));
    ASSERT_EQ_INT(1, WeaponWheel_PointedByKeys(&keys, MENU_INPUT_UP | MENU_INPUT_RIGHT, 1500));
    /* let go one after the other: Right alone for 50 ms is no pointing */
    ASSERT_EQ_INT(WEAPON_WHEEL_NONE, WeaponWheel_PointedByKeys(&keys, MENU_INPUT_RIGHT, 1520));
    ASSERT_EQ_INT(WEAPON_WHEEL_NONE, WeaponWheel_PointedByKeys(&keys, MENU_INPUT_RIGHT, 1570));
    ASSERT_EQ_INT(WEAPON_WHEEL_NONE, WeaponWheel_PointedByKeys(&keys, 0, 1580));
    /* kept down, it is */
    ASSERT_EQ_INT(1, WeaponWheel_PointedByKeys(&keys, MENU_INPUT_UP | MENU_INPUT_RIGHT, 2000));
    ASSERT_EQ_INT(WEAPON_WHEEL_NONE, WeaponWheel_PointedByKeys(&keys, MENU_INPUT_RIGHT, 2100));
    ASSERT_EQ_INT(2, WeaponWheel_PointedByKeys(&keys, MENU_INPUT_RIGHT, 2100 + WEAPON_WHEEL_SLIP));
}

static void test_next(void) {
    const U32 some = 1u << 0 | 1u << 3 | 1u << 6;

    ASSERT_EQ_INT(3, WeaponWheel_Next(some, 0, 1));
    ASSERT_EQ_INT(6, WeaponWheel_Next(some, 3, 1));
    ASSERT_EQ_INT(0, WeaponWheel_Next(some, 6, 1));
    ASSERT_EQ_INT(6, WeaponWheel_Next(some, 0, -1));
    ASSERT_EQ_INT(3, WeaponWheel_Next(some, 6, -1));
    ASSERT_EQ_INT(0, WeaponWheel_Next(some, WEAPON_WHEEL_NONE, 1));
    ASSERT_EQ_INT(6, WeaponWheel_Next(some, WEAPON_WHEEL_NONE, -1));
    ASSERT_EQ_INT(4, WeaponWheel_Next(1u << 4, 4, 1));
    ASSERT_EQ_INT(4, WeaponWheel_Next(1u << 4, WEAPON_WHEEL_NONE, -1));
    ASSERT_EQ_INT(WEAPON_WHEEL_NONE, WeaponWheel_Next(0, 2, 1));
}

static S32 poll(S32 inPlay) {
    WeaponWheel_PollMouse(inPlay);
    return WeaponWheel_Notch();
}

static void test_notches(void) {
    WeaponWheel = 1;
    s_turned = 5; /* in a menu */
    ASSERT_EQ_INT(0, poll(TRUE));
    ASSERT_EQ_INT(0, poll(TRUE));

    s_turned = -3;
    ASSERT_EQ_INT(1, poll(TRUE));
    ASSERT_TRUE(CheckKey(K_MOUSE_WHEEL_DOWN) && !CheckKey(K_MOUSE_WHEEL_UP));
    ASSERT_EQ_INT(1, poll(TRUE));
    ASSERT_EQ_INT(1, poll(TRUE));
    ASSERT_EQ_INT(0, poll(TRUE));
    s_turned = 1;
    ASSERT_EQ_INT(-1, poll(TRUE));

    /* a menu's, then the camera's: left where it is */
    s_turned = 2;
    ASSERT_EQ_INT(0, poll(FALSE));
    s_zoom = TRUE;
    ASSERT_EQ_INT(0, poll(TRUE));
    ASSERT_EQ_INT(2, s_turned);
    s_zoom = FALSE;
    ASSERT_EQ_INT(0, poll(TRUE));
    ASSERT_EQ_INT(0, s_turned);

    /* the weapon wheel's own polls are nobody else's */
    s_zoom = TRUE;
    ASSERT_EQ_INT(0, poll(TRUE));
    WeaponWheel_SetUp(TRUE);
    ASSERT_EQ_INT(0, poll(FALSE));
    s_turned = 1;
    ASSERT_EQ_INT(-1, poll(FALSE));
    WeaponWheel_SetUp(FALSE);
    ASSERT_EQ_INT(0, poll(FALSE));
}

static void test_a_turn(void) {
    T_WEAPON_WHEEL_TURN turn = {WEAPON_WHEEL_NONE, 0};
    const U32 all = 0x7F;

    ASSERT_EQ_INT(WEAPON_WHEEL_NONE, WeaponWheel_TurnStops(&turn, TRUE, 900));
    /* from the third over the horn to the fifth */
    WeaponWheel_Turn(&turn, all, 2, 1, 1000);
    ASSERT_EQ_INT(WEAPON_WHEEL_NONE, WeaponWheel_TurnStops(&turn, FALSE, 1200));
    WeaponWheel_Turn(&turn, all, 2, 1, 1200);
    ASSERT_EQ_INT(WEAPON_WHEEL_NONE, WeaponWheel_TurnStops(&turn, FALSE, 1200 + WEAPON_WHEEL_REST - 1));
    ASSERT_EQ_INT(4, WeaponWheel_TurnStops(&turn, FALSE, 1200 + WEAPON_WHEEL_REST));
    ASSERT_EQ_INT(WEAPON_WHEEL_NONE, WeaponWheel_TurnStops(&turn, FALSE, 1200 + WEAPON_WHEEL_REST));
    /* a throw does not wait */
    WeaponWheel_Turn(&turn, all, 4, -1, 2000);
    ASSERT_EQ_INT(3, WeaponWheel_TurnStops(&turn, TRUE, 2010));
    /* one that could not be taken in time, or was left by another clock */
    WeaponWheel_Turn(&turn, all, 4, 1, 3000);
    ASSERT_EQ_INT(WEAPON_WHEEL_NONE, WeaponWheel_TurnStops(&turn, FALSE, 3000 + WEAPON_WHEEL_LAPSE + 1));
    WeaponWheel_Turn(&turn, all, 4, 1, 3000);
    ASSERT_EQ_INT(WEAPON_WHEEL_NONE, WeaponWheel_TurnStops(&turn, TRUE, 100));
    WeaponWheel_Turn(&turn, all, 4, 1, 5000);
    WeaponWheel_Turn(&turn, all, 1, 1, 5000 + WEAPON_WHEEL_LAPSE + 1); /* starts afresh */
    ASSERT_EQ_INT(2, WeaponWheel_TurnStops(&turn, TRUE, 6100));
    /* nothing owned */
    WeaponWheel_Turn(&turn, 0, WEAPON_WHEEL_NONE, 1, 7000);
    ASSERT_EQ_INT(WEAPON_WHEEL_NONE, WeaponWheel_TurnStops(&turn, TRUE, 7000));
}

static void test_held(void) {
    WeaponWheel = 1;
    ASSERT_TRUE(!WeaponWheel_Held());
    TabKeys[K_Q] = 0x80;
    ASSERT_TRUE(!WeaponWheel_Held()); /* no key is set */
    WeaponWheelKey = K_Q;
    ASSERT_TRUE(WeaponWheel_Held());
    s_consoleKey = K_Q;
    ASSERT_TRUE(!WeaponWheel_Held()); /* typed into the console */
    s_consoleKey = 0;
    TabKeys[K_Q] = 0;
    ASSERT_TRUE(!WeaponWheel_Held());
    WeaponWheelPad = K_GAMEPAD_RSTICK_BTN;
    TabKeys[256 - 32 + (K_GAMEPAD_RSTICK_BTN >> 3)] = 1 << (K_GAMEPAD_RSTICK_BTN & 7);
    ASSERT_TRUE(WeaponWheel_Held());
    WeaponWheel = 0;
    ASSERT_TRUE(!WeaponWheel_Held());
}

static void test_off(void) {
    U8 before[TABKEYS_NUM_KEYS];

    WeaponWheel = 0;
    s_turned = 3;
    memcpy(before, TabKeys, sizeof before);
    ASSERT_EQ_INT(0, poll(TRUE));
    ASSERT_EQ_INT(3, s_turned);
    ASSERT_EQ_INT(0, memcmp(before, TabKeys, sizeof before));
}

/* The stick that pointed turns no camera before it has been let go. */
static void test_the_stick_after(void) {
    ASSERT_TRUE(!WeaponWheel_HasStick());
    s_stickX = 30000;
    ASSERT_TRUE(!WeaponWheel_HasStick());
    WeaponWheel_SetUp(TRUE);
    WeaponWheel_SetUp(FALSE);
    ASSERT_TRUE(WeaponWheel_HasStick());
    s_stickX = 0;
    s_stickY = -9000;
    ASSERT_TRUE(WeaponWheel_HasStick());
    s_stickY = -JoystickDeadzone;
    ASSERT_TRUE(!WeaponWheel_HasStick());
    s_stickX = 30000;
    ASSERT_TRUE(!WeaponWheel_HasStick());
    s_stickX = s_stickY = 0;
}

int main(void) {
    RUN_TEST(test_stick);
    RUN_TEST(test_places);
    RUN_TEST(test_arrows);
    RUN_TEST(test_a_diagonal_let_go);
    RUN_TEST(test_next);
    RUN_TEST(test_the_stick_after);
    RUN_TEST(test_notches);
    RUN_TEST(test_a_turn);
    RUN_TEST(test_held);
    RUN_TEST(test_off);
    TEST_SUMMARY();
    return test_failures != 0;
}
