#include "OPTIONS_STICK.H"

// Of a push between two directions, up or down: it moves the cursor and changes nothing.
static U32 OneOf(U32 shows) {
    if (shows & STICK_UP)
        return STICK_UP;
    if (shows & STICK_DOWN)
        return STICK_DOWN;
    return shows & STICK_LEFT ? (U32)STICK_LEFT : shows & (U32)STICK_RIGHT;
}

U32 MenuStick_Read(MenuStick *stick, U32 shows, U32 nowMs) {
    if (!stick->way || (shows & stick->way)) {
        if (!stick->way)
            stick->way = OneOf(shows);
        stick->strayed = false;
        return stick->way;
    }
    const bool centred = shows == 0;
    if (!stick->strayed || stick->centred != centred) {
        stick->strayed = true;
        stick->centred = centred;
        stick->since = nowMs;
    }
    if (nowMs - stick->since >= (U32)(centred ? STICK_REST_MS : STICK_TURN_MS)) {
        stick->way = OneOf(shows);
        stick->strayed = false;
    }
    return stick->way;
}

void MenuStick_Reset(MenuStick *stick, U32 shows) {
    stick->way = OneOf(shows);
    stick->strayed = false;
    stick->centred = false;
    stick->since = 0;
}
