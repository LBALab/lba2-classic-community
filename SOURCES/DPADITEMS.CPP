#include "DPADITEMS.H"

#include "COMMON.H" /* FLAG_*, MAX_INVENTORY */
#include "SETTINGS.H"

#include <stddef.h> /* NULL */

/* See DPADITEMS.H. */

S32 DPadItems = 0;

/* The original's own to begin with, so that switching the setting on moves nothing. */
S32 DPadItem[DPAD_ITEMS_COUNT] = {
    FLAG_MECA_PINGOUIN,
    FLAG_PROTOPACK,
    FLAG_PROTECTION,
    FLAG_ANNEAU_FOUDRE,
};

/* Row 0 is the switch, and row 1 + n shortcut n. */
#define ROW_OF(shortcut) (&DPadItemsSettings[1 + (shortcut)])
#define LAST_ITEM (MAX_INVENTORY - 1)

/* Added after the recording header carried every row: a recording without dpad_items was
 * made before there was one, and replays with it off, whatever the four items are. */
static const T_SETTING DPadItemsSettings[] = {
    {"DPadItems", NULL, "dpad_items", &DPadItems, SETTING_TRUTHY, 0, 0, 1, NULL, NULL, NULL, NULL,
     "The D-pad uses items you choose: in the inventory, hold the weapon button and press a direction",
     SETTING_RECORDED, SETTING_BEFORE(0), SETTING_ABSENT_BEFORE},
    {"DPadItemRight", NULL, "dpad_item_right", &DPadItem[DPAD_ITEM_RIGHT], SETTING_OR_DEFAULT, FLAG_MECA_PINGOUIN,
     DPAD_ITEM_NONE, LAST_ITEM, NULL, NULL, NULL, NULL,
     "With dpad_items on, the item D-pad right (N) uses, by its number in the inventory, or -1 for none",
     SETTING_RECORDED, SETTING_BEFORE_NONE},
    {"DPadItemDown", NULL, "dpad_item_down", &DPadItem[DPAD_ITEM_DOWN], SETTING_OR_DEFAULT, FLAG_PROTOPACK,
     DPAD_ITEM_NONE, LAST_ITEM, NULL, NULL, NULL, NULL,
     "With dpad_items on, the item D-pad down (J) uses, by its number in the inventory, or -1 for none",
     SETTING_RECORDED, SETTING_BEFORE_NONE},
    {"DPadItemUp", NULL, "dpad_item_up", &DPadItem[DPAD_ITEM_UP], SETTING_OR_DEFAULT, FLAG_PROTECTION,
     DPAD_ITEM_NONE, LAST_ITEM, NULL, NULL, NULL, NULL,
     "With dpad_items on, the item D-pad up (C) uses, by its number in the inventory, or -1 for none",
     SETTING_RECORDED, SETTING_BEFORE_NONE},
    {"DPadItemLeft", NULL, "dpad_item_left", &DPadItem[DPAD_ITEM_LEFT], SETTING_OR_DEFAULT, FLAG_ANNEAU_FOUDRE,
     DPAD_ITEM_NONE, LAST_ITEM, NULL, NULL, NULL, NULL,
     "With dpad_items on, the item D-pad left (F) uses, by its number in the inventory, or -1 for none",
     SETTING_RECORDED, SETTING_BEFORE_NONE},
};
#define DPAD_ITEMS_SETTING_COUNT ((S32)(sizeof(DPadItemsSettings) / sizeof(DPadItemsSettings[0])))

void DPadItems_ReadConfig(void) {
    Settings_ReadConfig(DPadItemsSettings, DPAD_ITEMS_SETTING_COUNT);
}

void DPadItems_WriteConfig(void) {
    Settings_WriteConfig(DPadItemsSettings, DPAD_ITEMS_SETTING_COUNT);
}

void DPadItems_RegisterCvars(void) {
    Settings_RegisterCvars(DPadItemsSettings, DPAD_ITEMS_SETTING_COUNT);
}

const T_SETTING *DPadItems_Settings(S32 *count) {
    *count = DPAD_ITEMS_SETTING_COUNT;
    return DPadItemsSettings;
}

/*──────────────────────────────────────────────────────────────────────────*/

#define ALL_HELD ((1U << DPAD_ITEMS_COUNT) - 1)

static U32 s_before = ALL_HELD; /* what was held at the last poll */
static U32 s_pressed = 0;       /* what went down at it */

void DPadItems_Poll(U32 held, S32 isolated) {
    if (!DPadItems)
        held = ALL_HELD; /* a key that is down as the setting comes on is no press */

    s_pressed = isolated ? 0 : held & ~s_before;
    s_before = held;
}

S32 DPadItems_Pressed(void) {
    S32 n;

    if (DPadItems) {
        for (n = 0; n < DPAD_ITEMS_COUNT; n++) {
            if (s_pressed & (1U << n))
                return n;
        }
    }
    return DPAD_ITEM_NONE;
}

/*──────────────────────────────────────────────────────────────────────────*/

static void SetItem(S32 shortcut, S32 item, S32 borrow) {
    if (DPadItem[shortcut] == item)
        return;
    if (borrow)
        Settings_Borrow(ROW_OF(shortcut), item);
    else
        Settings_Apply(ROW_OF(shortcut), item);
}

void DPadItems_Give(S32 shortcut, S32 item, S32 borrow) {
    S32 n;

    if (DPadItem[shortcut] == item) {
        SetItem(shortcut, DPAD_ITEM_NONE, borrow);
        return;
    }

    for (n = 0; n < DPAD_ITEMS_COUNT; n++) {
        if (n == shortcut)
            SetItem(n, item, borrow);
        else if (DPadItem[n] == item)
            SetItem(n, DPAD_ITEM_NONE, borrow);
    }
}

S32 DPadItems_ShortcutOf(S32 item) {
    S32 n;

    for (n = 0; n < DPAD_ITEMS_COUNT; n++) {
        if (DPadItem[n] == item)
            return n;
    }
    return DPAD_ITEM_NONE;
}
