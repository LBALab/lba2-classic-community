#ifndef DPADITEMS_H
#define DPADITEMS_H

#include <SYSTEM/ADELINE_TYPES.H>

struct T_SETTING; /* SETTINGS.H; a pointer to a table needs no more */

/* Items of the player's choice on the D-pad (#370).
 *
 * The game has four shortcuts to an item: the protective spell, the Protopack, the
 * lightning spell and the Nitro-Meca-Penguin. They sit on the D-pad by default, and on the
 * keyboard on C, J, F and N: slots 32 to 35 of the binding tables. With dpad_items on, each
 * of the four uses the item the player has given it instead, any the inventory has.
 *
 * An item is given in the inventory: the weapon button held, a shortcut's own key puts the
 * item under the cursor on it. An item is on one shortcut at most, so a second one takes it
 * from the first, and the same one again takes it off (DPadItems_Give). The inventory marks
 * the items that have one (INVENT.CPP, DrawDPadMark).
 *
 * In play the key uses the item through the inventory's own code (PERSO.CPP, MainLoop), when
 * the inventory could be opened, under the same checks: an item it refuses is refused here
 * by the same sound, and one Twinsen doesn't have does nothing.
 *
 * The four items are the player's setup, not the game's state: they are in lba2.cfg, and a
 * save knows nothing of them. They are recorded settings, and so are the keys, so a
 * recording replays the same on a setup that has others.
 *
 * An enhancement: off by default, and off none of this runs. */

#define DPAD_ITEMS_FIRST_SLOT 32 /* INPUT_BINDINGS.H; the four follow each other */
#define DPAD_ITEMS_COUNT 4
#define DPAD_ITEM_NONE (-1)

/* The shortcuts, in the order of their slots, by where they are on a pad by default. */
enum {
    DPAD_ITEM_RIGHT,
    DPAD_ITEM_DOWN,
    DPAD_ITEM_UP,
    DPAD_ITEM_LEFT
};

/* dpad_items: 0 the original's four fixed items, 1 the player's. */
extern S32 DPadItems;
/* Each shortcut's item, as its number in the inventory (FLAG_*, COMMON.H), or
   DPAD_ITEM_NONE. */
extern S32 DPadItem[DPAD_ITEMS_COUNT];

/* Every input poll: `held` has a bit for each shortcut whose key is down, bit 0 for slot 32.
   `isolated` while the console has the input. */
extern void DPadItems_Poll(U32 held, S32 isolated);

/* The shortcut whose key went down at the last poll, or DPAD_ITEM_NONE. A key held since
   before a screen closed, the console closed or the setting came on is no press. */
extern S32 DPadItems_Pressed(void);

/* Put `item` on `shortcut`, off any other one that has it; take it off if it is there
   already. `borrow` during a replay, which gives the player's items back when it ends. */
extern void DPadItems_Give(S32 shortcut, S32 item, S32 borrow);

/* The shortcut `item` is on, or DPAD_ITEM_NONE. */
extern S32 DPadItems_ShortcutOf(S32 item);

/* For the surfaces that serve every setting (CONFIG_FILE.CPP, CONSOLE_CMD.CPP), as
   SCENEKEEP.H's are. */
extern void DPadItems_ReadConfig(void);
extern void DPadItems_WriteConfig(void);
extern void DPadItems_RegisterCvars(void);
extern const T_SETTING *DPadItems_Settings(S32 *count);

#endif /* DPADITEMS_H */
