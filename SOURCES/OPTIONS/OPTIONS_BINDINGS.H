// Keys and buttons (OPTIONS_KEYS.CPP): the page itself comes to the menu through
// MenuBindings_Pages (OPTIONS_PARTS.H). Here is what else the menu asks of it.
#pragma once

#include <SYSTEM/ADELINE_TYPES.H>

#include <stddef.h>

// A key or button bound to `action` ("Save", "Load", "Options") was pressed this frame.
bool MenuBindings_ActionPressed(const char *action);
// A legend key ("Enter", "Esc", "Del", "Tab", "Space") as the pad names it after a pad press.
const char *MenuBindings_LegendKey(const char *key);
// For the self test: the cell the cursor is on (BINDINGS_EDIT.H's), an action's English name by its
// slot, and a key as the swap question's answers name it.
void MenuBindings_Cell(int *device, int *slot, int *chip);
const char *MenuBindings_SlotName(int slot);
// The heads a group's page drew last: each chip's, then in the one column the device's.
struct KeyHead {
    S32 x0, y0, x1, y1;
    const char *text; // English
};
int MenuBindings_Heads(const KeyHead **out);
void MenuBindings_KeyName(int device, U32 code, char *out, size_t n);
int MenuBindings_LegendPadFamily(); // whose buttons the legend names (OPTIONS_PADICONS.H); 0: keys
