#include "OPTIONS_PADNAMES.H"

#include <SYSTEM/KEYBOARD_KEYS.H>

#include <stddef.h>

PadFamily PadNames_Family(S32 chosen, PlatformGamepadKind kind) {
    if (chosen >= PADS_XBOX && chosen <= PADS_NINTENDO)
        return (PadFamily)chosen;
    switch (kind) {
    case PLATFORM_GAMEPAD_KIND_PLAYSTATION:
        return PADS_PLAYSTATION;
    case PLATFORM_GAMEPAD_KIND_NINTENDO:
        return PADS_NINTENDO;
    default:
        return PADS_XBOX;
    }
}

bool PadNames_AtOpening(const MenuDevices &now, bool was) {
    if (now.typed)
        return false;
    if (now.padHeld || (now.pad && !now.keyboardSeen))
        return true;
    return was; // the mouse, a finger, or nothing pressed yet
}

const char *PadNames_Button(PadFamily family, bool byLabel, U32 button) {
    // K_GAMEPAD_A, B, X, Y and BACK, which follow one another: bottom, right, left, top, and the
    // small one left of the middle.
    enum { NAMED = 5 };
    static const char *const kNames[][NAMED] = {
        {"A", "B", "X", "Y", "View"},
        {"Cross", "Circle", "Square", "Triangle", "Create"},
        {"B", "A", "Y", "X", "-"},
    };
    static const char *const kNintendoByLabel[NAMED] = {"A", "B", "X", "Y", "-"};
    if (button < K_GAMEPAD_A || button >= K_GAMEPAD_A + NAMED)
        return NULL;
    const U32 i = button - K_GAMEPAD_A;
    return family == PADS_NINTENDO && byLabel ? kNintendoByLabel[i] : kNames[family - PADS_XBOX][i];
}
