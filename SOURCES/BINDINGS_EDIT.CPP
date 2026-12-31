#include "BINDINGS_EDIT.H"

#include "INPUT_BINDINGS.H"

#include <SYSTEM/KEYBOARD_KEYS.H>

#include <string.h>

#define SLOT_MENUS 10 // I_MENUS

static S32 Free(U32 key) { return key == 0 || key == K_GAMEPAD_START; }

/* Menus' first button is Start, unless a file filled both its cells with other buttons or gave
   Start to another action. */
static S32 StartOnMenus(void) {
    const T_DEF_KEY *k = &GamepadKeys[SLOT_MENUS];
    return Bindings_StartOpensMenu() && (Free(k->Key1) || Free(k->Key2));
}

S32 BindEdit_Fixed(S32 device, S32 slot, S32 n) {
    return device == BINDEDIT_PAD && slot == SLOT_MENUS && n == 0 && StartOnMenus();
}

/* Where the cell is kept. With Start shown first, Menus' second cell is whichever of the two
   holds another button, or a place for one. */
static U32 *Cell(S32 device, S32 slot, S32 n) {
    T_DEF_KEY *k = device == BINDEDIT_PAD ? &GamepadKeys[slot] : &DefKeys[slot];
    if (n && device == BINDEDIT_PAD && slot == SLOT_MENUS && StartOnMenus())
        return !Free(k->Key1) || k->Key2 == K_GAMEPAD_START ? &k->Key1 : &k->Key2;
    return n ? &k->Key2 : &k->Key1;
}

U32 BindEdit_Get(S32 device, S32 slot, S32 n) {
    return BindEdit_Fixed(device, slot, n) ? K_GAMEPAD_START : *Cell(device, slot, n);
}

S32 BindEdit_Allowed(S32 device, U32 key) {
    if (device == BINDEDIT_PAD)
        return key >= K_GAMEPAD_BASE && key < K_GAMEPAD_BASE + K_GAMEPAD_COUNT && key != K_GAMEPAD_GUIDE &&
               key != K_GAMEPAD_START;
    return key != 0 && key < 256 && key != K_ESC;
}

S32 BindEdit_Holder(S32 device, S32 slot, U32 key, S32 *n) {
    if (key == 0)
        return -1;
    for (S32 s = 0; s < MAX_INPUT_SLOTS; s++)
        for (S32 k = 0; k < 2; k++)
            if (s != slot && BindEdit_Get(device, s, k) == key) {
                if (n)
                    *n = k;
                return s;
            }
    return -1;
}

static void Put(S32 device, S32 slot, S32 n, U32 key) {
    if (BindEdit_Fixed(device, slot, n))
        return;
    if (key && !BindEdit_Fixed(device, slot, 1 - n) && *Cell(device, slot, 1 - n) == key)
        *Cell(device, slot, 1 - n) = 0;
    *Cell(device, slot, n) = key;
}

void BindEdit_Set(S32 device, S32 slot, S32 n, U32 key) {
    Put(device, slot, n, key);
    InitInput();
}

U32 BindEdit_SwapGives(S32 device, S32 slot, S32 n, S32 holder, S32 holderN) {
    const U32 old = BindEdit_Get(device, slot, n);
    if (old == BindEdit_Get(device, holder, 1 - holderN))
        return 0;
    return old == K_GAMEPAD_START && holder != SLOT_MENUS ? 0 : old;
}

void BindEdit_Swap(S32 device, S32 slot, S32 n, S32 holder, S32 holderN) {
    const U32 key = BindEdit_Get(device, holder, holderN);
    const U32 gives = BindEdit_SwapGives(device, slot, n, holder, holderN);
    /* Both places are found first: moving a button on or off Menus can move its cells. */
    U32 *const to = Cell(device, slot, n), *const from = Cell(device, holder, holderN);
    U32 *const other = Cell(device, slot, 1 - n);
    if (BindEdit_Fixed(device, slot, n) || BindEdit_Fixed(device, holder, holderN))
        return;
    if (*other == key)
        *other = 0;
    *to = key;
    *from = gives;
    InitInput();
}

void BindEdit_Reset(S32 device) {
    if (device == BINDEDIT_PAD)
        memcpy(GamepadKeys, GamepadKeysDefault, sizeof GamepadKeys);
    else
        memcpy(DefKeys, DefKeysDefault95, sizeof(T_DEF_KEY) * MAX_INPUT_SLOTS);
    InitInput();
}
