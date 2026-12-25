#ifndef OPTIONS_PADNAMES_H
#define OPTIONS_PADNAMES_H

// What a pad calls the buttons the new menu's legend names: the letters or words printed on it,
// or the signs' names on a PlayStation one.

#include <PLATFORM/INPUT.H> /* PlatformGamepadKind */
#include <SYSTEM/ADELINE_TYPES.H>

// Whose names the buttons go by, numbered as the Button names row and OPTIONS_HOST.H's
// Host_PadFamily have them.
enum PadFamily {
    PADS_XBOX = 1,
    PADS_PLAYSTATION,
    PADS_NINTENDO
};

// The family the player chose; with none (0, Auto) the pad's own. A pad that says nothing of its
// kind goes by the Xbox names, as most such pads are marked.
PadFamily PadNames_Family(S32 chosen, PlatformGamepadKind kind);

// The name of a button by its scancode (K_GAMEPAD_A and the others), NULL for one the menu has
// no name for. The codes are places (A the bottom one) but for a pad that reports by its labels
// (byLabel), whose A is the one marked A.
const char *PadNames_Button(PadFamily family, bool byLabel, U32 button);

// What is known of the devices as the menu opens, before it has read a press of its own.
struct MenuDevices {
    bool typed;        // a key was the last thing pressed (LastInputWasKeyboard)
    bool padHeld;      // a pad's button is down: the one that opened the menu
    bool keyboardSeen; // there is a keyboard (Host_KeyboardSeen)
    bool pad;          // a pad is connected
};
// Whether the legend names the pad's buttons as the menu opens; was: as it did when the menu
// closed last.
bool PadNames_AtOpening(const MenuDevices &now, bool was);

#endif
