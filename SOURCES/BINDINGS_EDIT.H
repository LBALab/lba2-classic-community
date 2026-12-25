#ifndef BINDINGS_EDIT_H
#define BINDINGS_EDIT_H

/* Changing the binding tables (INPUT_BINDINGS.H) one key at a time, as the menu's Keys and
   buttons page does: what a cell holds, who else has a key, set, clear, swap, and one device
   back to its defaults. No drawing, no polling, no file: the tables are written with the rest
   of lba2.cfg. Each change rebuilds the input table.

   `device` is BINDEDIT_KEYBOARD or BINDEDIT_PAD, `slot` an action (INPUT.H's order, the four
   spells last), `n` its first or second key, 0 or 1. */

#include <SYSTEM/ADELINE_TYPES.H>

#define BINDEDIT_KEYBOARD 0
#define BINDEDIT_PAD 1

/* The key there, 0 for none. The pad's Start on Menus counts as bound there whenever it opens
   the menu, whether or not the table says so. */
extern U32 BindEdit_Get(S32 device, S32 slot, S32 n);
/* The pad's Start on Menus, which no player can take off it. */
extern S32 BindEdit_Fixed(S32 device, S32 slot, S32 n);
/* Whether a player can choose this key for the device: not Esc, nor the pad's Start and Guide,
   nor the other device's. */
extern S32 BindEdit_Allowed(S32 device, U32 key);
/* Another action with this key on the same device, or -1; *n gets which of its two it is. */
extern S32 BindEdit_Holder(S32 device, S32 slot, U32 key, S32 *n);
/* `key` 0 clears. The key goes off the action's other cell if it was there. */
extern void BindEdit_Set(S32 device, S32 slot, S32 n, U32 key);
/* What the holder of a key gets when the key moves to this cell: the cell's old key, or 0 where
   that says nothing new or is Start, which goes to no action but Menus. */
extern U32 BindEdit_SwapGives(S32 device, S32 slot, S32 n, S32 holder, S32 holderN);
/* The holder's key goes to this cell, and the holder gets BindEdit_SwapGives. */
extern void BindEdit_Swap(S32 device, S32 slot, S32 n, S32 holder, S32 holderN);
/* One device back to the game's defaults; the other stays as it is. */
extern void BindEdit_Reset(S32 device);

#endif // BINDINGS_EDIT_H
