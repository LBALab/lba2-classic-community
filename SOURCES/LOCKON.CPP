#include "LOCKON.H"

#include "CONTROL.H" /* CONTROL_KEY_MAX_SCANCODE */
#include "INPUT.H"   /* ReadConfigKey */
#include "SETTINGS.H"

#include <SYSTEM/KEYBOARD.H> /* TABKEYS_NUM_KEYS, in CONTROL_KEY_MAX_SCANCODE */
#include <stddef.h>          /* NULL */

/* See LOCKON.H. */

S32 LockOn = 0;
S32 LockOnKey = 0;
S32 LockOnPad = 0;
S32 LockOnToggle = 0;

/* Added after the recording header carried every row: a recording without lock_on was
 * made before there was one, and replays with it off, whatever the keys are. */
static const T_SETTING LockOnSettings[] = {
    {"LockOn", NULL, "lock_on", &LockOn, SETTING_TRUTHY, 0, 0, 1, NULL, NULL, NULL, NULL,
     "Lock-on: 0 off, 1 on (its key keeps Twinsen turned to an enemy)",
     SETTING_RECORDED, SETTING_BEFORE(0), SETTING_ABSENT_BEFORE},
    {"LockOnKey", NULL, "lock_on_key", &LockOnKey, SETTING_OR_DEFAULT, 0, 0, CONTROL_KEY_MAX_SCANCODE - 1, NULL, NULL,
     NULL, NULL, "Lock-on's keyboard key, as a scancode (0 none)", SETTING_RECORDED, SETTING_BEFORE_NONE},
    {"LockOnPad", NULL, "lock_on_pad", &LockOnPad, SETTING_OR_DEFAULT, 0, 0, CONTROL_KEY_MAX_SCANCODE - 1, NULL, NULL,
     NULL, NULL, "Lock-on's pad button, as a scancode (0 none)", SETTING_RECORDED, SETTING_BEFORE_NONE},
    {"LockOnToggle", NULL, "lock_on_toggle", &LockOnToggle, SETTING_TRUTHY, 0, 0, 1, NULL, NULL, NULL, NULL,
     "Lock-on's key: 0 held for as long as the lock is wanted, 1 pressed to lock and again to let go",
     SETTING_RECORDED, SETTING_BEFORE_NONE},
};
#define LOCKON_SETTING_COUNT ((S32)(sizeof(LockOnSettings) / sizeof(LockOnSettings[0])))

void LockOn_ReadConfig(void) {
    Settings_ReadConfig(LockOnSettings, LOCKON_SETTING_COUNT);
    /* Again as the other bindings are read, by a key's name too. */
    LockOnKey = (S32)ReadConfigKey("LockOnKey", 0, CONTROL_KEY_MAX_SCANCODE);
    LockOnPad = (S32)ReadConfigKey("LockOnPad", 0, CONTROL_KEY_MAX_SCANCODE);
}

void LockOn_WriteConfig(void) {
    Settings_WriteConfig(LockOnSettings, LOCKON_SETTING_COUNT);
}

void LockOn_RegisterCvars(void) {
    Settings_RegisterCvars(LockOnSettings, LOCKON_SETTING_COUNT);
}

const T_SETTING *LockOn_Settings(S32 *count) {
    *count = LOCKON_SETTING_COUNT;
    return LockOnSettings;
}

/*──────────────────────────────────────────────────────────────────────────*/

void LockOn_Reset(T_LOCKON *lock) {
    lock->target = LOCKON_NONE;
    lock->last = LOCKON_NONE;
    lock->lastTime = 0;
    lock->down = TRUE;
    lock->wanted = FALSE;
}

void LockOn_Lose(T_LOCKON *lock) {
    lock->target = LOCKON_NONE;
    lock->last = LOCKON_NONE;
}

S32 LockOn_Press(T_LOCKON *lock, S32 down, U32 now) {
    const S32 pressed = down AND !lock->down;

    if (!down)
        lock->wanted = FALSE;
    if (lock->target != LOCKON_NONE AND(LockOnToggle ? pressed : !down)) {
        lock->last = lock->target;
        lock->lastTime = now;
        lock->target = LOCKON_NONE;
    } else if (pressed) {
        lock->wanted = TRUE;
    }
    lock->down = down;
    return lock->wanted;
}

void LockOn_Take(T_LOCKON *lock, const S32 *nums, const S32 *dists, S32 count, U32 now) {
    S32 nearest = 0;
    S32 last = -1;
    S32 i;

    if (count <= 0)
        return;

    for (i = 0; i < count; i++) {
        if (dists[i] < dists[nearest])
            nearest = i;
        if (nums[i] == lock->last)
            last = i;
    }

    if (last >= 0 AND now - lock->lastTime < LOCKON_AGAIN_MS)
        lock->target = nums[(last + 1) % count];
    else
        lock->target = nums[nearest];
    lock->wanted = FALSE;
}
