// Keys and buttons: the 36 actions with their keys and buttons in seven groups, and the wait for
// a new one. The tables are INPUT_BINDINGS.H's, changed through BINDINGS_EDIT.H as the player
// chooses; lba2.cfg keeps them as the 1997 screens' (WriteInputConfig, WriteGamepadConfig).
//
// The groups page is a list of rows the menu draws. A group's page has a view of its own: a row
// for each action with its two keys, or its two buttons, in chips. One device is shown at a time,
// at first the one used last, and Tab shows the other.
#include "OPTIONS_BINDINGS.H"

#include "OPTIONS_HOST.H"
#include "OPTIONS_PARTS.H"
#include "OPTIONS_TRACE.H"
#include "OPTIONS_UI.H"

#include "../BINDINGS_EDIT.H"
#include "../INPUT_BINDINGS.H"

#include <SVGA/CLIP.H>
#include <SYSTEM/KEYBOARD_KEYS.H>

#include <assert.h>
#include <ctype.h>
#include <stdio.h>
#include <string.h>

// ───────────────────────────── The actions ─────────────────────────────

struct Group {
    unsigned short name, help; // MENU_LABEL_*, MENU_HELP_*
};
#define TEXTS(id) MENU_LABEL_##id, MENU_HELP_##id
static const Group kGroups[] = {
    {TEXTS(MOVEMENT)},
    {TEXTS(ACTIONS)},
    {TEXTS(BEHAVIORS)},
    {TEXTS(WEAPONS)},
    {TEXTS(MAGIC_ITEMS)},
    {TEXTS(CAMERA)},
    {TEXTS(MENUS)},
};
typedef char KeyGroupsCountsKGroups[sizeof kGroups / sizeof kGroups[0] == KEY_GROUPS ? 1 : -1];

struct Action {
    unsigned short name, help;
    unsigned char group, slot; // slot: the action in the binding tables, INPUT.H's order
};
static const Action kActions[] = {
    {TEXTS(FORWARD), 0, 0},
    {TEXTS(BACK), 0, 1},
    {TEXTS(TURN_LEFT), 0, 2},
    {TEXTS(TURN_RIGHT), 0, 3},
    {TEXTS(DODGE), 0, 13},

    {TEXTS(BEHAVIOR_ACTION), 1, 7},
    {TEXTS(TALK_SEARCH), 1, 8},
    {TEXTS(USE_WEAPON), 1, 4},
    {TEXTS(BEHAVIOR_MENU), 1, 5},
    {TEXTS(INVENTORY), 1, 6},
    {TEXTS(HOLOMAP), 1, 11},

    {TEXTS(NORMAL), 2, 14},
    {TEXTS(ATHLETIC), 2, 15},
    {TEXTS(AGGRESSIVE), 2, 16},
    {TEXTS(DISCREET), 2, 17},

    {TEXTS(WEAPON_1), 3, 25},
    {TEXTS(WEAPON_2), 3, 26},
    {TEXTS(WEAPON_3), 3, 27},
    {TEXTS(WEAPON_4), 3, 28},
    {TEXTS(WEAPON_5), 3, 29},
    {TEXTS(WEAPON_6), 3, 30},
    {TEXTS(WEAPON_7), 3, 31},

    {TEXTS(PENGUIN), 4, 32},
    {TEXTS(JETPACK), 4, 33},
    {TEXTS(PROTECTION_SPELL), 4, 34},
    {TEXTS(LIGHTNING_SPELL), 4, 35},

    {TEXTS(RECENTER), 5, 9},
    {TEXTS(TURN_CAMERA), 5, 22},
    {TEXTS(CAMERA_UP), 5, 23},
    {TEXTS(CAMERA_DOWN), 5, 24},

    {TEXTS(GAME_MENU), 6, 10},
    {TEXTS(PAUSE), 6, 12},
    {TEXTS(HELP), 6, 18},
    {TEXTS(SAVE), 6, 19},
    {TEXTS(LOAD), 6, 20},
    {TEXTS(OPTIONS), 6, 21},
};
enum { ACTION_COUNT = sizeof kActions / sizeof kActions[0] };
typedef char EveryActionIsHere[ACTION_COUNT == MAX_INPUT_SLOTS ? 1 : -1];

static const char *NameIn(int action, int lang) { return MenuText_In(LABEL(kActions[action].name), lang); }
static int ActionOfSlot(int slot) {
    for (int a = 0; a < ACTION_COUNT; a++)
        if (kActions[a].slot == slot)
            return a;
    return 0;
}
static int GroupFirst(int g) {
    int a = 0;
    while (kActions[a].group != g)
        a++;
    return a;
}
static int GroupCount(int g) {
    int n = 0;
    for (int a = 0; a < ACTION_COUNT; a++)
        n += kActions[a].group == g;
    return n;
}

// ───────────────────────────── Names ─────────────────────────────

// A key as a chip has it, in six letters at most; SDL's name otherwise. The 1997 screen keeps
// its own names.
static void KeyName(U32 code, char *out, size_t n) {
    static const struct {
        const char *from, *to;
    } kShort[] = {
        {"Left GUI", "Win"},
        {"Right GUI", "R Win"},
        {"Left Alt", "Alt"},
        {"Right Alt", "Alt Gr"},
        {"Left Ctrl", "Ctrl"},
        {"Right Ctrl", "R Ctrl"},
        {"Left Shift", "Shift"},
        {"Right Shift", "RShift"},
        {"Return", "Enter"},
        {"Keypad Enter", "NumEnt"},
        {"Backspace", "Bksp"},
        {"Delete", "Del"},
        {"Insert", "Ins"},
        {"PageUp", "PgUp"},
        {"PageDown", "PgDn"},
        {"Escape", "Esc"},
        {"CapsLock", "Caps"},
        {"Numlock", "NumLk"},
        {"PrintScreen", "PrtSc"},
        {"ScrollLock", "ScrLk"},
        {"NonUSBackslash", "ISO \\"},
        {"Application", "Apps"},
    };
    const char *sdl = Host_ScancodeName((S32)code);
    if (Host_IsMac() && strstr(sdl, " GUI")) {
        snprintf(out, n, "%s", sdl[0] == 'L' ? "Cmd" : "R Cmd");
        return;
    }
    for (size_t i = 0; i < sizeof kShort / sizeof kShort[0]; i++)
        if (!strcmp(sdl, kShort[i].from)) {
            snprintf(out, n, "%s", kShort[i].to);
            return;
        }
    if (!sdl[0])
        snprintf(out, n, "#%u", (unsigned)code);
    else if (!strncmp(sdl, "Keypad ", 7))
        snprintf(out, n, "Num %s", sdl + 7);
    else
        snprintf(out, n, "%s", sdl);
}

static int PadFamily() {
    const int f = (int)Host_PadFamily();
    return f ? f : 1; // no pad, or one of no known kind: Xbox's names
}

// A button in its pad's own names. For a chip a way is an arrow of the 8x8 font; the game's font
// has none, so a sentence says it.
static void PadName(U32 code, bool chip, char *out, size_t n) {
    static const char *const kFaces[3][11] = {
        {"A", "B", "X", "Y", "View", "Guide", "Menu", "LS", "RS", "LB", "RB"},
        {"Cross", "Circle", "Square", "Triangle", "Create", "PS", "Options", "L3", "R3", "L1", "R1"},
        {"B", "A", "Y", "X", "-", "Home", "+", "LS", "RS", "L", "R"},
    };
    static const char *const kTriggers[3][2] = {{"LT", "RT"}, {"L2", "R2"}, {"ZL", "ZR"}};
    static const char *const kWays[4] = {"up", "down", "left", "right"};
    static const char kArrows[4] = {'\x18', '\x19', '\x1b', '\x1a'};
    const int f = PadFamily() - 1;
    U32 i = code - K_GAMEPAD_BASE;
    if (f == 2 && i < 4 && Host_PadByLabel())
        i ^= 1; // the pad's A comes as A, not as the button at A's place on an Xbox pad
    if (i < 11) {
        snprintf(out, n, "%s", kFaces[f][i]);
    } else if (i < 23) {
        const U32 way = (i - 11) % 4, what = (i - 11) / 4;
        static const char *const kChip[3] = {"Dpad", "LS ", "RS "}, *const kSaid[3] = {"D-pad ", "LS ", "RS "};
        if (chip)
            snprintf(out, n, "%s%c", kChip[what], kArrows[way]);
        else
            snprintf(out, n, "%s%s", kSaid[what], kWays[way]);
    } else {
        snprintf(out, n, "%s", i < 25 ? kTriggers[f][i - 23] : "");
    }
}

enum { NAME_MAX = 32 };
static void ChipName(int device, U32 code, char *out) {
    out[0] = 0;
    if (code && device == BINDEDIT_PAD)
        PadName(code, true, out, NAME_MAX);
    else if (code)
        KeyName(code, out, NAME_MAX);
}
// As an answer's row has it: "LS left", "Num plus".
static void RowName(int device, U32 code, char *out) {
    ChipName(device, code, out);
    if (code && device == BINDEDIT_PAD)
        PadName(code, false, out, NAME_MAX);
    const size_t len = strlen(out);
    if (len && (out[len - 1] == '+' || out[len - 1] == '-')) // too slight in the game's font
        snprintf(out + len - 1, NAME_MAX - len, "%s", out[len - 1] == '+' ? "plus" : "minus");
}
// As the voice says it, and the 1997 text did ("<ESC> exit"): "<LS LEFT>".
static void SaidName(int device, U32 code, char *out) {
    char name[NAME_MAX];
    RowName(device, code, name);
    for (char *p = name; *p; p++)
        *p = (char)toupper((unsigned char)*p);
    snprintf(out, NAME_MAX, "<%.*s>", NAME_MAX - 3, name);
}

// A legend's key as the device used last names it: after a pad's press, the pad's button for the
// menu's fixed keys, as the host has them.
int MenuBindings_LegendPadFamily() { return Host_LastInputWasPad() || !Host_KeyboardSeen() ? PadFamily() : 0; }

static const char *LegendName(const char *key) {
    static char names[5][NAME_MAX];
    static const char *const kKeys[5] = {"Enter", "Esc", "Del", "Tab", "Space"};
    if (!MenuBindings_LegendPadFamily())
        return key;
    const U32 buttons[5] = {Bindings_PadConfirm(), Bindings_PadBack(), K_GAMEPAD_X, K_GAMEPAD_BACK, K_GAMEPAD_Y};
    for (int i = 0; i < 5; i++)
        if (!strcmp(key, kKeys[i])) {
            PadName(buttons[i], true, names[i], NAME_MAX);
            return names[i];
        }
    return key;
}

// ───────────────────────────── State ─────────────────────────────

// Where the cursor is lives on the menu's stack (Menu_TopPage, Menu_TopRow). Here is what a
// binding's row has besides: the chip along it and the device shown.
static int s_device = BINDEDIT_KEYBOARD;
static int s_chip; // 0 the action's first key, 1 its second
static bool s_waiting;
static U32 s_waitFrom;
enum { WAIT_MS = 5000 };

static const char *DeviceEn(int device) {
    return MenuText_En(device == BINDEDIT_PAD ? LABEL(MENU_LABEL_GAMEPAD) : LABEL(MENU_LABEL_KEYBOARD));
}
static MenuText ChipHead(int chip) {
    if (s_device == BINDEDIT_PAD)
        return chip ? LABEL(MENU_LABEL_BUTTON_2) : LABEL(MENU_LABEL_BUTTON_1);
    return chip ? LABEL(MENU_LABEL_KEY_2) : LABEL(MENU_LABEL_KEY_1);
}
static int CurrentGroup() { return Menu_TopPage() - P_KEY_GROUP; }
static int CursorAction() { return GroupFirst(CurrentGroup()) + Menu_TopRow(); }
static bool Fixed(int action, int chip) { return BindEdit_Fixed(s_device, kActions[action].slot, chip) != 0; }

// The action another key's chip shares its key with, or -1.
static int Clash(int action, int chip) {
    const int slot = kActions[action].slot;
    const S32 other = BindEdit_Holder(s_device, slot, BindEdit_Get(s_device, slot, chip), NULL);
    return other < 0 ? -1 : ActionOfSlot((int)other);
}

// ───────────────────────────── Changing one ─────────────────────────────

// A key another action has is moved only when the player says so (decided 2026-11-11): the voice
// says who has it, and Yes says what that action is left with.
static struct {
    int action, chip, holder;
    S32 holderChip;
    U32 code;
} s_swap;

static void Bound(int action, int chip, U32 code) {
    char name[NAME_MAX];
    ChipName(s_device, code, name);
    Menu_Trace("bind %s, %s: %s", NameIn(action, 0), MenuText_En(ChipHead(chip)), code ? name : "nothing");
    Host_TakeHeld(); // still down, and it may be the menu's Esc now
}

static void SwapSay(char *buf, size_t n) {
    const int lang = Ui_Lang(), group = kActions[s_swap.holder].group;
    char key[NAME_MAX], where[64] = "";
    SaidName(s_device, s_swap.code, key);
    if (group != CurrentGroup())
        snprintf(where, sizeof where, MenuText_In(HELP(MENU_HELP_KEY_IN_GROUP), lang), MenuText_In(LABEL(kGroups[group].name), lang));
    snprintf(buf, n, MenuText_In(HELP(MENU_HELP_KEY_IS_ON), lang), key, NameIn(s_swap.holder, lang), where);
}
static void SwapAnswer(int i, char *out, size_t n, bool shown) {
    const int lang = shown ? Ui_Lang() : 0;
    const char *holder = NameIn(s_swap.holder, lang);
    if (i == 0) {
        snprintf(out, n, MenuText_In(LABEL(MENU_LABEL_NO_KEEP_IT_ON), lang), holder);
        return;
    }
    const int slot = kActions[s_swap.holder].slot;
    char gets[NAME_MAX], keeps[NAME_MAX];
    RowName(s_device, BindEdit_SwapGives(s_device, kActions[s_swap.action].slot, s_swap.chip, slot, s_swap.holderChip), gets);
    RowName(s_device, BindEdit_Get(s_device, slot, 1 - s_swap.holderChip), keeps);
    if (gets[0])
        snprintf(out, n, MenuText_In(LABEL(MENU_LABEL_YES_GETS), lang), holder, gets);
    else if (keeps[0])
        snprintf(out, n, MenuText_In(LABEL(MENU_LABEL_YES_KEEPS), lang), holder, keeps);
    else
        snprintf(out, n, MenuText_In(s_device == BINDEDIT_PAD ? LABEL(MENU_LABEL_YES_NO_BUTTON) : LABEL(MENU_LABEL_YES_NO_KEY), lang), holder);
}
static void Swap() {
    BindEdit_Swap(s_device, kActions[s_swap.action].slot, s_swap.chip, kActions[s_swap.holder].slot, s_swap.holderChip);
    Bound(s_swap.holder, s_swap.holderChip, BindEdit_Get(s_device, kActions[s_swap.holder].slot, s_swap.holderChip));
    Bound(s_swap.action, s_swap.chip, s_swap.code);
}
static const Question kAskSwapKey = {"swap key", LABEL(MENU_LABEL_CONFIRM_KEY_SWAP), NO_TEXT, {NO_TEXT, NO_TEXT}, Swap, SwapSay, SwapAnswer};
static const Question kAskSwapButton = {"swap button", LABEL(MENU_LABEL_CONFIRM_BUTTON_SWAP), NO_TEXT, {NO_TEXT, NO_TEXT}, Swap, SwapSay, SwapAnswer};

static void Bind(int action, int chip, U32 code) {
    S32 holderChip = 0;
    const S32 holder = BindEdit_Holder(s_device, kActions[action].slot, code, &holderChip);
    if (holder < 0) {
        BindEdit_Set(s_device, kActions[action].slot, chip, code);
        Bound(action, chip, code);
        return;
    }
    s_swap.action = action;
    s_swap.chip = chip;
    s_swap.holder = ActionOfSlot((int)holder);
    s_swap.holderChip = holderChip;
    s_swap.code = code;
    Menu_Ask(s_device == BINDEDIT_PAD ? &kAskSwapButton : &kAskSwapKey);
    Host_TakeHeld(); // an arrow still down would step the answer
}

// Del on the groups page puts the device in view back as the game ships it, and only that one.
static void ResetDevice() {
    BindEdit_Reset(s_device);
    Menu_Trace("defaults %s", DeviceEn(s_device));
    Host_TakeHeld();
}
static const Question kAskResetKeys = {"reset keys", LABEL(MENU_LABEL_CONFIRM_KEYBOARD_RESET), HELP(MENU_HELP_ASK_RESET_KEYS), {LABEL(MENU_LABEL_NO_KEEP_MY_KEYS), LABEL(MENU_LABEL_YES_RESET_KEYS)}, ResetDevice, NULL, NULL};
static const Question kAskResetButtons = {"reset buttons", LABEL(MENU_LABEL_CONFIRM_GAMEPAD_RESET), HELP(MENU_HELP_ASK_RESET_BUTTONS), {LABEL(MENU_LABEL_NO_KEEP_MY_BUTTONS), LABEL(MENU_LABEL_YES_RESET_BUTTONS)}, ResetDevice, NULL, NULL};
static void AskReset() { Menu_Ask(s_device == BINDEDIT_PAD ? &kAskResetButtons : &kAskResetKeys); }

// ───────────────────────────── The wait for a key ─────────────────────────────

static bool Waiting() { return s_waiting; }

// Esc keeps the old key, and on a pad Start does, the two that no action can have. So do the
// legend's Cancel and the right mouse button, which press no key; and so does time.
static void UpdateWait() {
    const U32 code = (U32)Host_NewPress();
    const bool pad = code >= K_GAMEPAD_BASE;
    if (code && BindEdit_Allowed(s_device, code)) {
        s_waiting = false;
        Bind(CursorAction(), s_chip, code);
        return;
    }
    // On the keyboard's page a pad's B is still the way back.
    const bool back = code == K_ESC || code == K_GAMEPAD_START ||
                      (s_device == BINDEDIT_KEYBOARD && pad && code == Bindings_PadBack());
    if (back || (!code && Host_Pressed(KEY_ESC)) || Host_TimeMs() - s_waitFrom > WAIT_MS) {
        s_waiting = false;
        Menu_Trace("kept");
        Host_TakeHeld();
    }
}

// ───────────────────────────── A row's keys ─────────────────────────────

static void Enter(const Row &) {
    if (Fixed(CursorAction(), s_chip)) {
        Menu_Trace("fixed");
        return;
    }
    s_waiting = true;
    s_waitFrom = Host_TimeMs();
    Host_WatchPresses();
    Menu_Trace("wait for %s", s_device == BINDEDIT_PAD ? "a button" : "a key");
}
static void Clear(const Row &) {
    const int a = CursorAction();
    if (Fixed(a, s_chip)) {
        Menu_Trace("fixed");
        return;
    }
    BindEdit_Set(s_device, kActions[a].slot, s_chip, 0);
    Bound(a, s_chip, 0);
}
static void ToChip(int chip) {
    if (chip == s_chip)
        return;
    s_chip = chip;
    Menu_Trace("chip %s", MenuText_En(ChipHead(chip)));
}
static void PointChip(int chip) { ToChip(chip); }
static void ChipKeys(const Row &) {
    if (Host_Pressed(KEY_RIGHT))
        ToChip(1);
    if (Host_Pressed(KEY_LEFT))
        ToChip(0);
}
static void PageKeys() {
    if (!Host_Pressed(KEY_TAB) || !Host_KeyboardSeen())
        return;
    s_device = 1 - s_device;
    s_chip = 0;
    Menu_Trace("device %s", DeviceEn(s_device));
}

// ───────────────────────────── What is said ─────────────────────────────

static void BindingLegend(const char **keys, MenuText *words, int *n) {
    if (Fixed(CursorAction(), s_chip))
        return;
    keys[*n] = "Enter";
    words[(*n)++] = LABEL(MENU_LABEL_CHANGE);
    keys[*n] = "Del";
    words[(*n)++] = LABEL(MENU_LABEL_CLEAR);
}
static void RowLegend(const Row &, const char **keys, MenuText *words, int *n) { BindingLegend(keys, words, n); }
static void DeviceLegend(const char **keys, MenuText *words, int *n) {
    if (!Host_KeyboardSeen())
        return;
    keys[*n] = "Tab";
    words[(*n)++] = s_device == BINDEDIT_PAD ? LABEL(MENU_LABEL_KEYBOARD) : LABEL(MENU_LABEL_GAMEPAD);
}
static void GroupsLegend(const char **keys, MenuText *words, int *n) {
    keys[*n] = "Del";
    words[(*n)++] = LABEL(MENU_LABEL_DEFAULTS);
    DeviceLegend(keys, words, n);
}

static void Say() {
    static char buf[256];
    char key[NAME_MAX];
    const int lang = Ui_Lang();
    if (s_waiting && s_device == BINDEDIT_KEYBOARD) {
        Menu_SayText(HELP(MENU_HELP_PRESS_KEY));
        return;
    }
    if (s_waiting) {
        SaidName(s_device, K_GAMEPAD_START, key);
        snprintf(buf, sizeof buf, MenuText_In(HELP(MENU_HELP_PRESS_BUTTON), lang), key);
        Menu_SayAsIs(buf);
        return;
    }
    if (!Menu_CursorLit()) { // on Back: no row to speak of
        Menu_SayAsIs("");
        return;
    }
    // One message at a time: a clash, or that the button is fixed, in place of the help.
    const int a = CursorAction(), other = Clash(a, s_chip);
    SaidName(s_device, BindEdit_Get(s_device, kActions[a].slot, s_chip), key);
    if (other >= 0) {
        snprintf(buf, sizeof buf, MenuText_In(HELP(MENU_HELP_KEY_ALSO), lang), key, NameIn(other, lang));
        Menu_SayAsIs(buf);
    } else if (Fixed(a, s_chip)) {
        snprintf(buf, sizeof buf, MenuText_In(HELP(MENU_HELP_KEY_FIXED), lang), key);
        Menu_SayAsIs(buf);
    } else {
        Menu_SayText(HELP(kActions[a].help));
    }
}

void MenuBindings_Cell(int *device, int *slot, int *chip) {
    *device = s_device;
    *slot = kActions[CursorAction()].slot;
    *chip = s_chip;
}
const char *MenuBindings_SlotName(int slot) { return NameIn(ActionOfSlot(slot), 0); }
void MenuBindings_KeyName(int device, U32 code, char *out, size_t n) {
    char name[NAME_MAX];
    RowName(device, code, name);
    snprintf(out, n, "%s", name);
}

const char *MenuBindings_LegendKey(const char *key) {
    // While it waits, the legend names the one key that cancels, on the device it waits for.
    if (s_waiting)
        return key;
    if (!strchr(key, CHIP_AND[0]))
        return LegendName(key);
    // Several keys, named one at a time into one buffer.
    static char joined[48];
    joined[0] = 0;
    for (const char *part = key;;) {
        const char *and_ = strchr(part, CHIP_AND[0]);
        char one[24];
        snprintf(one, sizeof one, "%.*s", and_ ? (int)(and_ - part) : (int)strlen(part), part);
        strncat(joined, LegendName(one), sizeof joined - strlen(joined) - 1);
        if (!and_)
            return joined;
        strncat(joined, CHIP_AND, sizeof joined - strlen(joined) - 1);
        part = and_ + 1;
    }
}

// ───────────────────────────── A group's page ─────────────────────────────

// The 8x8 font at 2x (decided 2026-11-03): six letters a chip.
enum { CHIP_SCALE = 2,
       CHIP_GAP = 8,
       CHIPS = 2,
       HEADS_H = 22 }; // one column: the heads' line above the rows

// Wide, the last chip ends where every value does; the one column has no value edge, and keeps
// its chips nearer the row's end to leave the names room.
static S32 ChipW() { return (Menu_Wide() ? 60 : 58) * CHIP_SCALE; }
static S32 ChipX(S32 rowX1, int chip) {
    const S32 right = rowX1 - (Menu_Wide() ? VALUE_INSET : 12) + 1;
    return right - (CHIPS - chip) * ChipW() - (CHIPS - 1 - chip) * CHIP_GAP;
}
// Wide, the heads are inside the first row, over its chips, which sit a pixel lower for it.
static S32 ChipY(S32 rowY0) {
    return rowY0 + ROW_H / 2 - Ui_KeyChipHeight(CHIP_SCALE) / 2 + (Menu_Wide() ? 1 : 0);
}

static KeyHead s_heads[CHIPS + 1];
static int s_headCount;
int MenuBindings_Heads(const KeyHead **out) {
    *out = s_heads;
    return s_headCount;
}

static void DrawHead(S32 x, S32 y, MenuText head, S32 scale) {
    const KeyHead h = {x, y, x + Ui_WordWidth(MenuText_In(head, Ui_Lang()), scale) - 1, y + 8 * scale - 1, MenuText_En(head)};
    s_heads[s_headCount++] = h;
    Ui_Word(x, y, MenuText_In(head, Ui_Lang()), INK_CONFIG_HEAD, scale);
}

static void DrawAction(int action, int row, S32 x0, S32 y0, S32 x1, bool cursor) {
    const S32 y1 = y0 + ROW_H, room = ChipX(x1, 0) - CHIP_GAP - 1;
    const char *name = NameIn(action, Ui_Lang());
    Ui_RowBackground(x0, y0, x1, y1, FILL_SHADE);
    const ClipSave clip;
    SetClip(x0 + 1, y0, x1 - 1, y1);
    Ui_TextInRoom(x0 + ROW_TEXT_INSET, room, y0 + ROW_H / 2 - ROW_TEXT_RISE, name, INK_WHITE, cursor);
    clip.Restore();

    DrawnRow &d = Menu_Record("keys", NameIn(action, 0), "", FILL_SHADE, x0, y0, x1, y1);
    d.textLeft = x0 + ROW_TEXT_INSET;
    d.textRight = d.textLeft + Ui_TextWidthAsIs(name);
    d.valueRight = ChipX(x1, CHIPS - 1) + ChipW() - 1;
    Menu_Point(POINT_ROW, x0, y0, x1, y1, Menu_TopPage(), row);

    for (int chip = 0; chip < CHIPS; chip++) {
        char key[NAME_MAX];
        ChipName(s_device, BindEdit_Get(s_device, kActions[action].slot, chip), key);
        const ChipFill fill = !cursor || chip != s_chip ? CHIP_SHADE : s_waiting ? CHIP_WAITING
                                                                                 : CHIP_CURSOR;
        const S32 x = ChipX(x1, chip), y = ChipY(y0);
        Ui_KeyChip(x, y, ChipW(), key, CHIP_SCALE, fill, Clash(action, chip) >= 0,
                   s_device == BINDEDIT_PAD ? PadFamily() : 0);
        Menu_Point(POINT_CHIP, x, y, x + ChipW() - 1, y + Ui_KeyChipHeight(CHIP_SCALE) - 1, row, chip);
    }
}

static int Legend(const char **keys, MenuText *words) {
    int n = 0;
    if (s_waiting) {
        static char start[NAME_MAX];
        if (s_device == BINDEDIT_PAD)
            PadName(K_GAMEPAD_START, true, start, sizeof start);
        keys[n] = s_device == BINDEDIT_PAD ? start : "Esc";
        words[n++] = LABEL(MENU_LABEL_CANCEL);
        return n;
    }
    BindingLegend(keys, words, &n);
    DeviceLegend(keys, words, &n);
    // In the one column a fourth would halve the line's size, and Back is on every page.
    if (Menu_Wide() || n < 3) {
        keys[n] = "Esc";
        words[n++] = LABEL(MENU_LABEL_LEGEND_BACK);
    }
    return n;
}

// The title and the actions as one block, centred over the help so a short group leaves no gap
// above it (EPmager, 2026-11-11). A group that does not fit scrolls.
static void Draw() {
    const bool wide = Menu_Wide();
    const WideFrame f = Menu_WideFrame();
    const S32 x0 = wide ? f.x0 + (f.w - DRILL_W) / 2 : (S32)Host_LogicalW() / 2 - COLUMN_HALF_W;
    const S32 x1 = wide ? x0 + DRILL_W - 1 : (S32)Host_LogicalW() / 2 + COLUMN_HALF_W;
    const S32 top = wide ? f.y0 + WIDE_INSET_Y : (S32)ROWS_MARGIN;
    const S32 limit = wide ? Menu_WideRowsLimit() : Menu_DialogueTop() - ROWS_MARGIN;
    const S32 headsH = wide ? 0 : (S32)HEADS_H;
    const int g = CurrentGroup(), count = GroupCount(g);
    int visible = (int)((limit - top - ROW_PITCH - headsH + ROW_GAP) / ROW_PITCH);
    if (visible > count)
        visible = count;
    const S32 spare = limit - top - (ROW_PITCH + headsH + visible * ROW_PITCH - ROW_GAP);
    const S32 titleY = top + (spare > 0 ? spare / 2 : 0);
    const char *title = MenuText_In(LABEL(kGroups[g].name), Ui_Lang());
    Ui_Title(x0, x1, titleY, title, true);
    Menu_Record("title", MenuText_En(LABEL(kGroups[g].name)), "", FILL_SHADE, x0, titleY, x1, titleY + TEXT_LINE_H).textLeft =
        (x0 + x1 + 1) / 2 - Ui_TextWidthAsIs(title) / 2;

    int &scroll = Menu_Scroll();
    const int want = Menu_WheelView(scroll, visible, count, Menu_TopRow());
    if (want != Menu_TopRow())
        Menu_CursorTo(want);
    const int cursor = Menu_TopRow();
    if (cursor < scroll)
        scroll = cursor;
    if (cursor >= scroll + visible)
        scroll = cursor - visible + 1;

    const S32 rowsY = titleY + ROW_PITCH + headsH;
    for (int i = 0; i < visible; i++)
        DrawAction(GroupFirst(g) + scroll + i, scroll + i, x0, rowsY + i * ROW_PITCH, x1,
                   scroll + i == cursor && Menu_CursorLit());
    // Wide, 3 over the first row's chips, at 1x. In the one column at 2x, or at 1x where a head is
    // wider than its chip ("Button 1"), on the same foot.
    S32 scale = wide ? 1 : (S32)CHIP_SCALE;
    for (int chip = 0; chip < CHIPS; chip++)
        if (Ui_WordWidth(MenuText_In(ChipHead(chip), Ui_Lang()), scale) > ChipW())
            scale = 1;
    s_headCount = 0;
    const S32 headY = wide ? ChipY(rowsY) - 3 - 8 : rowsY - headsH + 8 * (CHIP_SCALE - scale);
    for (int chip = 0; chip < CHIPS; chip++)
        DrawHead(ChipX(x1, chip), headY, ChipHead(chip), scale);
    if (!wide)
        DrawHead(x0 + ROW_TEXT_INSET, rowsY - headsH, s_device == BINDEDIT_PAD ? LABEL(MENU_LABEL_GAMEPAD) : LABEL(MENU_LABEL_KEYBOARD),
                 CHIP_SCALE);
    if (visible < count)
        Menu_DrawScrollBar(x1 + SCROLL_BAR_GAP, rowsY, rowsY + visible * ROW_PITCH - ROW_GAP - 1, scroll, visible, count);

    const char *keys[4];
    MenuText words[4];
    const int n = Legend(keys, words);
    if (wide)
        Menu_DrawFoot(keys, words, n);
    else
        Menu_DrawDialogue(keys, words, n);
}

// ───────────────────────────── The pages ─────────────────────────────

// From the Keys and buttons row: the device used last.
static void Opened() {
    s_device = Host_LastInputWasPad() || !Host_KeyboardSeen() ? BINDEDIT_PAD : BINDEDIT_KEYBOARD;
    s_waiting = false;
    Menu_Trace("device %s", DeviceEn(s_device));
}
static void GroupOpened() {
    s_chip = 0;
    s_waiting = false;
}
static void Left() { s_waiting = false; }

static const RowKind kBindingKind = {Enter, ChipKeys, Clear, NULL, RowLegend, NULL, NULL, NULL, NULL, NULL};
static const PageHooks kGroupsHooks = {Opened, NULL, NULL, NULL, NULL, PageKeys, AskReset, NULL, NULL, NULL, NULL, NULL, GroupsLegend};
static const PageHooks kGroupHooks = {GroupOpened, Draw, Say, Waiting, UpdateWait, PageKeys, NULL, PointChip, Left, NULL, NULL, NULL, DeviceLegend};

static Row s_groupRows[1 + KEY_GROUPS];
static Row s_actionRows[ACTION_COUNT];
static Row MakeRow(RowType type, MenuText label, int arg, MenuText help) {
    const Row r = {type, label, arg, help, NULL, NULL, NO_TEXT};
    return r;
}

void MenuBindings_Pages(Page *pages) {
    s_waiting = false;
    Menu_SetRowKind(R_BINDING, &kBindingKind);
    s_groupRows[0] = MakeRow(R_RETURN, HQR(26), 0, NO_TEXT);
    for (int a = 0; a < ACTION_COUNT; a++) {
        assert((a == 0 || kActions[a].group >= kActions[a - 1].group) && "a group's actions are together");
        s_actionRows[a] = MakeRow(R_BINDING, LABEL(kActions[a].name), a, HELP(kActions[a].help));
    }
    const Page groups = {LABEL(MENU_LABEL_KEYS_BUTTONS), s_groupRows, 1 + KEY_GROUPS, &kGroupsHooks, false};
    pages[P_KEYS] = groups;
    for (int g = 0; g < KEY_GROUPS; g++) {
        s_groupRows[1 + g] = MakeRow(R_CATEGORY, LABEL(kGroups[g].name), P_KEY_GROUP + g, HELP(kGroups[g].help));
        const Page group = {LABEL(kGroups[g].name), &s_actionRows[GroupFirst(g)], GroupCount(g), &kGroupHooks, false};
        pages[P_KEY_GROUP + g] = group;
    }
}

// The menu's own keys are the host's; an action never opens a page from inside the menu.
bool MenuBindings_ActionPressed(const char *action) {
    (void)action;
    return false;
}
