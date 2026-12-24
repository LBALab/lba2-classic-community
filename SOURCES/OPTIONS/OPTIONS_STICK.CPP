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
    if (!stick->strayed || stick->seen != shows) {
        stick->strayed = true;
        stick->seen = shows;
        stick->since = nowMs;
    }
    if (nowMs - stick->since < (U32)(shows ? STICK_TURN_MS : STICK_REST_MS))
        return 0;
    stick->way = OneOf(shows);
    stick->strayed = false;
    return stick->way;
}

void MenuStick_Reset(MenuStick *stick, U32 shows) {
    stick->way = OneOf(shows);
    stick->seen = 0;
    stick->since = 0;
    stick->strayed = false;
}
