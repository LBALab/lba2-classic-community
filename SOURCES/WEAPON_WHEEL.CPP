#include "WEAPON_WHEEL.H"

#include "CONTROL.H"   /* CONTROL_KEY_MAX_SCANCODE */
#include "FOLLOWCAM.H" /* FollowCamTakesMouseWheel */
#include "INPUT.H"     /* ReadConfigKey, ConsoleHoldsKey */
#include "JOYSTICK.H"  /* JoystickGetRightStick */
#include "MENU_INPUT.H"
#include "SETTINGS.H"

#include <SYSTEM/KEYBOARD.H>
#include <SYSTEM/KEYBOARD_KEYS.H> /* K_MOUSE_WHEEL_UP */
#include <SYSTEM/MOUSE.H>
#include <stddef.h> /* NULL */

/* See WEAPON_WHEEL.H. */

S32 WeaponWheel = 0;
S32 WeaponWheelKey = 0;
S32 WeaponWheelPad = 0;

/* Added after the recording header carried every row: a recording without weapon_wheel
 * was made before there was one, and replays with it off, whatever the keys are. */
static const T_SETTING WeaponWheelSettings[] = {
    {"WeaponWheel", NULL, "weapon_wheel", &WeaponWheel, SETTING_TRUTHY, 0, 0, 1, NULL, NULL, NULL, NULL,
     "Change weapon with the mouse wheel, or on a wheel shown while weapon_wheel_key or weapon_wheel_pad is held",
     SETTING_RECORDED, SETTING_BEFORE(0), SETTING_ABSENT_BEFORE},
    {"WeaponWheelKey", NULL, "weapon_wheel_key", &WeaponWheelKey, SETTING_OR_DEFAULT, 0, 0,
     CONTROL_KEY_MAX_SCANCODE - 1, NULL, NULL, NULL, NULL, "The weapon wheel's keyboard key, as a scancode (0 none)",
     SETTING_RECORDED, SETTING_BEFORE_NONE},
    {"WeaponWheelPad", NULL, "weapon_wheel_pad", &WeaponWheelPad, SETTING_OR_DEFAULT, 0, 0,
     CONTROL_KEY_MAX_SCANCODE - 1, NULL, NULL, NULL, NULL, "The weapon wheel's pad button, as a scancode (0 none)",
     SETTING_RECORDED, SETTING_BEFORE_NONE},
};
#define WEAPON_WHEEL_SETTING_COUNT ((S32)(sizeof(WeaponWheelSettings) / sizeof(WeaponWheelSettings[0])))

void WeaponWheel_ReadConfig(void) {
    Settings_ReadConfig(WeaponWheelSettings, WEAPON_WHEEL_SETTING_COUNT);
    /* Again as the other bindings are read, by a key's name too. */
    WeaponWheelKey = (S32)ReadConfigKey("WeaponWheelKey", 0, CONTROL_KEY_MAX_SCANCODE);
    WeaponWheelPad = (S32)ReadConfigKey("WeaponWheelPad", 0, CONTROL_KEY_MAX_SCANCODE);
}

void WeaponWheel_WriteConfig(void) {
    Settings_WriteConfig(WeaponWheelSettings, WEAPON_WHEEL_SETTING_COUNT);
}

void WeaponWheel_RegisterCvars(void) {
    Settings_RegisterCvars(WeaponWheelSettings, WEAPON_WHEEL_SETTING_COUNT);
}

const T_SETTING *WeaponWheel_Settings(S32 *count) {
    *count = WEAPON_WHEEL_SETTING_COUNT;
    return WeaponWheelSettings;
}

/*──────────────────────────────────────────────────────────────────────────*/

static S32 IsUp = FALSE;
static S32 HasStick = FALSE;

static S32 KeyHeld(S32 key) {
    return key AND CheckKey((U32)key) AND !ConsoleHoldsKey((U32)key);
}

S32 WeaponWheel_Held(void) {
    return WeaponWheel AND(KeyHeld(WeaponWheelKey) OR KeyHeld(WeaponWheelPad));
}

void WeaponWheel_SetUp(S32 up) {
    IsUp = up;
    HasStick = TRUE;
}

S32 WeaponWheel_HasStick(void) {
    if (HasStick) {
        S16 x, y;

        JoystickGetRightStick(&x, &y);
        HasStick = x > JoystickDeadzone OR x<-JoystickDeadzone OR y> JoystickDeadzone OR y < -JoystickDeadzone;
    }
    return HasStick;
}

/*──────────────────────────────────────────────────────────────────────────*/

/* A place's direction from the middle, 1024 long. */
static const S16 PlaceDir[WEAPON_WHEEL_PLACES][2] = {
    {0, -1024}, {801, -638}, {998, 228}, {444, 923}, {-444, 923}, {-998, 228}, {-801, -638}};

void WeaponWheel_Place(S32 place, S32 radius, S32 *x, S32 *y) {
    *x = PlaceDir[place][0] * radius / 1024;
    *y = PlaceDir[place][1] * radius / 1024;
}

S32 WeaponWheel_PointedAt(S32 x, S32 y) {
    const S32 half = 1024;
    S32 best = WEAPON_WHEEL_NONE;
    S32 most = 0;

    x /= 16; /* so that the squares fit */
    y /= 16;
    if (x * x + y * y < half * half)
        return WEAPON_WHEEL_NONE;
    for (S32 n = 0; n < WEAPON_WHEEL_PLACES; n++) {
        const S32 along = (x * PlaceDir[n][0] + y * PlaceDir[n][1]) / 1024;

        if (along > most) {
            most = along;
            best = n;
        }
    }
    return best;
}

S32 WeaponWheel_PointedByKeys(T_WEAPON_WHEEL_DIRS *keys, U32 dirs, U32 now) {
    S32 x = 0, y = 0;

    if (dirs != keys->dirs) {
        keys->left = (dirs & ~keys->dirs) == 0;
        keys->dirs = dirs;
        keys->since = now;
    }
    if (keys->left AND now - keys->since < WEAPON_WHEEL_SLIP)
        return WEAPON_WHEEL_NONE;

    if (dirs & MENU_INPUT_LEFT)
        x -= 32767;
    if (dirs & MENU_INPUT_RIGHT)
        x += 32767;
    if (dirs & MENU_INPUT_UP)
        y -= 32767;
    if (dirs & MENU_INPUT_DOWN)
        y += 32767;
    return WeaponWheel_PointedAt(x, y);
}

S32 WeaponWheel_Next(U32 owned, S32 from, S32 step) {
    if (from == WEAPON_WHEEL_NONE AND step < 0)
        from = 0;
    for (S32 n = 0; n < WEAPON_WHEEL_PLACES; n++) {
        from = (from + step + WEAPON_WHEEL_PLACES) % WEAPON_WHEEL_PLACES;
        if (owned & (1u << from))
            return from;
    }
    return WEAPON_WHEEL_NONE;
}

/*──────────────────────────────────────────────────────────────────────────*/

/* Beyond the keyboard, TabKeys has a bit for each scancode. */
static void PressNotch(U32 key, S32 down) {
    U8 *bits = &TabKeys[256 - 32 + (key >> 3)];
    const U8 bit = (U8)(1u << (key & 7));

    *bits = (U8)(down ? *bits | bit : *bits & ~bit);
}

void WeaponWheel_PollMouse(S32 inPlay) {
    static S32 before = FALSE;
    static S32 notches = 0; /* still to be given, up is positive */
    const S32 ours = WeaponWheel AND(IsUp OR(inPlay AND !FollowCamTakesMouseWheel()));

    if (ours AND before) {
        notches += ConsumeMouseWheelY();
    } else {
        notches = 0;
        if (ours)
            ConsumeMouseWheelY(); /* turned for something else */
    }
    before = ours;

    PressNotch(K_MOUSE_WHEEL_UP, notches > 0);
    PressNotch(K_MOUSE_WHEEL_DOWN, notches < 0);
    notches -= (notches > 0) - (notches < 0);
}

S32 WeaponWheel_Notch(void) {
    if (!WeaponWheel)
        return 0;
    return (CheckKey(K_MOUSE_WHEEL_DOWN) ? 1 : 0) - (CheckKey(K_MOUSE_WHEEL_UP) ? 1 : 0);
}

void WeaponWheel_Turn(T_WEAPON_WHEEL_TURN *turn, U32 owned, S32 inHand, S32 step, U32 now) {
    const S32 on = turn->place != WEAPON_WHEEL_NONE AND now - turn->since <= WEAPON_WHEEL_LAPSE;

    turn->place = WeaponWheel_Next(owned, on ? turn->place : inHand, step);
    turn->since = now;
}

S32 WeaponWheel_TurnStops(T_WEAPON_WHEEL_TURN *turn, S32 atOnce, U32 now) {
    const S32 place = turn->place;

    if (place == WEAPON_WHEEL_NONE OR(!atOnce AND now - turn->since < WEAPON_WHEEL_REST))
        return WEAPON_WHEEL_NONE;
    turn->place = WEAPON_WHEEL_NONE;
    return now - turn->since > WEAPON_WHEEL_LAPSE ? WEAPON_WHEEL_NONE : place;
}
