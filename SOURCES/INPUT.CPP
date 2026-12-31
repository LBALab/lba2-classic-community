#include "C_EXTERN.H"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SYSTEM/KEYBOARD.H>
#include <SYSTEM/KEYBOARD_KEYS.H> /* K_GAMEPAD_* */
#include <SYSTEM/TIMER.H>

#include "CONFIG_OVERLAY.H"
#include "CONTROL.H" /* CONTROL_KEY_MAX_SCANCODE */
#include "DPADITEMS.H"
#include "INPUT.H"
#include "KEY_NAMES.H"
#include "MENU_INPUT.H"
#include "TOUCH_INPUT.H"

#include <SYSTEM/LOG.H>
#include "JOYSTICK.H"

#include "CONSOLE/CONSOLE.H"
#include <SYSTEM/INPUT.H>
#include <SVGA/SCREEN.H>
#include <SVGA/DIRTYBOX.H>

// Input
U32 WaitNoKey = 0;

#ifdef LBA_EDITOR
U32 WaitNoClick = 0;
#endif

U32 LastInput = 0;

/* A binding table as the game data's config gave it, for the writers below. Real for
   the run, not the player's: written into their file it would outlive the install.

   A table is one layout, so it is the install's or the player's as a whole and is
   written whole or not at all. Half of one layout under half of another install's
   could put two actions on one key; and WinMode, which says whose key numbers the
   Input lines use, speaks for all of them, so a profile holding it and a few lines
   would have another install's DOS numbers read as the port's. */
typedef struct {
    const char *line[2]; /* the names of a slot's two lines */
    S32 fromInstall;     /* the game data gave lines of it, and the player's file none */
    T_DEF_KEY keys[MAX_INPUT_SLOTS];
} T_INSTALL_BINDINGS;

static T_INSTALL_BINDINGS InstallKeys = {{"Input%d_1", "Input%d_2"}, FALSE};
static T_INSTALL_BINDINGS InstallPad = {{"Gamepad%d", "Gamepad%d_2"}, FALSE};

/* Where the table's lines come from in the open config: the player's file when it
   has any, else the game data's when that does. */
static T_DEFFILE_ORIGIN BindingsOrigin(const T_INSTALL_BINDINGS *table) {
    T_DEFFILE_ORIGIN origin = DEFFILE_ORIGIN_ABSENT;
    char id[32];

    for (S32 n = 0; n < MAX_INPUT_SLOTS * 2; n++) {
        snprintf(id, sizeof(id), table->line[n & 1], (int)(n / 2));
        switch (DefFileBufferKeyOrigin(id)) {
        case DEFFILE_ORIGIN_OWNED:
            return DEFFILE_ORIGIN_OWNED;
        case DEFFILE_ORIGIN_LAYER:
            origin = DEFFILE_ORIGIN_LAYER;
            break;
        default:
            break;
        }
    }
    return origin;
}

/* `used` is FALSE when the read passed the lines over for the default layout. */
static void NoteBindingsRead(T_INSTALL_BINDINGS *table, const T_DEF_KEY *live, S32 used) {
    table->fromInstall = used AND BindingsOrigin(table) == DEFFILE_ORIGIN_LAYER;
    memcpy(table->keys, live, sizeof(table->keys));
}

/* TRUE when a write leaves the table out: every key is still the one the install
   gave, or was before a run-only command changed it, and the player's own file, the
   only one open during a write, has no line of it, from this run or an earlier one. */
static S32 BindingsStillInstalls(const T_INSTALL_BINDINGS *table, const T_DEF_KEY *live) {
    char id[32], value[48];

    if (!table->fromInstall OR BindingsOrigin(table) != DEFFILE_ORIGIN_ABSENT)
        return FALSE;
    for (S32 n = 0; n < MAX_INPUT_SLOTS * 2; n++) {
        const T_DEF_KEY *given = &table->keys[n / 2], *now = &live[n / 2];

        snprintf(id, sizeof(id), table->line[n & 1], (int)(n / 2));
        KeyNames_FormatValue(value, sizeof(value), (n & 1) ? now->Key2 : now->Key1);
        if ((U32)atoi(ConfigOverlay_Lasting(id, value)) != ((n & 1) ? given->Key2 : given->Key1))
            return FALSE;
    }
    return TRUE;
}

/* One line of a table, `installs` when the whole of it is left out. A table written
   goes in whole, so a key a run-only command changed is written as it was before. */
static void WriteTableLine(const char *id, const char *value, S32 installs) {
    if (installs)
        ConfigOverlay_LeaveOut(id, value);
    else
        DefFileBufferWriteString(id, ConfigOverlay_Lasting(id, value));
}

static void WriteBindingLine(const char *id, U32 key, S32 installs) {
    char value[48];

    KeyNames_FormatValue(value, sizeof(value), key);
    WriteTableLine(id, value, installs);
}

/*══════════════════════════════════════════════════════════════════════════*
			██████┐ ██┐ ██┐ ██████┐ ██████┐
			└─██┌─┘ ███┐██│ └─██┌─┘ └─██┌─┘
			  ██│   ██████│   ██│     ██│
			  ██│   ██┌███│   ██│     ██│
			██████┐ ██│└██│ ██████┐   ██│
			└─────┘ └─┘ └─┘ └─────┘   └─┘
 *══════════════════════════════════════════════════════════════════════════*/

//-------------------------------------------------------------------------
/* FALSE, with `key` the default, for a value ReadConfigKey has to warn about. */
static S32 KeyFromConfig(const char *ident, U32 def, U32 limit, U32 *key) {
    const char *text = DefFileBufferReadString(ident);

    *key = def;
    return text == NULL || text[0] == '\0' || KeyNames_ParseValue(text, limit, key);
}

U32 ReadConfigKey(const char *ident, U32 def, U32 limit) {
    U32 key;

    if (!KeyFromConfig(ident, def, limit, &key)) {
        const char *name = KeyNames_FromScancode(def);
        Log_Warn("%s in the config is \"%.40s\", which is no key's name and no scancode below %u; "
                 "using the default, %u (%s).",
                 ident, DefFileBufferReadString(ident), (unsigned)limit, (unsigned)def,
                 name ? name : "no name");
    }
    return key;
}

//-------------------------------------------------------------------------
void ReadInputConfig(void) {
    S32 initkeys = FALSE;
    S32 winmode;
    S32 n;
    char id[50];

    winmode = DefFileBufferReadValueDefault("WinMode", FALSE);

    if (!winmode) {
        RestoreInput();
    } else {
        const T_DEF_KEY *DEFKEYSDEFAULT;
        DEFKEYSDEFAULT = DefKeysDefault95;

        // On peut identifier chaque input avec un tableau de chaine,
        // mais bon, bof !!!

        for (n = 0; n < MAX_INPUT_SLOTS; n++) {
            snprintf(id, sizeof(id), "Input%d_1", n);
            DefKeys[n].Key1 = ReadConfigKey(id, DEFKEYSDEFAULT[n].Key1, CONTROL_KEY_MAX_SCANCODE);

            snprintf(id, sizeof(id), "Input%d_2", n);
            DefKeys[n].Key2 = ReadConfigKey(id, DEFKEYSDEFAULT[n].Key2, CONTROL_KEY_MAX_SCANCODE);

            if (DefKeys[n].Key1 OR DefKeys[n].Key2)
                initkeys = TRUE;
        }

        /* Blindage si les Inputs sont configurés à 0.
           A cfg with no input bindings at all leaves the game unplayable: the
           menu still opens, because its key is not in this table, but nothing
           moves, and the remap screen needs the very bindings that are gone.

           Clearing every keyboard binding IS reachable from the remap screen,
           so an empty keyboard table alone is not proof of corruption -- a
           gamepad-only layout looks exactly like that. The pad bindings decide
           between the two, and they have to be read from the cfg here rather
           than from GamepadKeys: ReadGamepadConfig runs after this function, so
           the live table still holds whatever preceded it. */
        if (!initkeys) {
            for (n = 0; n < MAX_INPUT_SLOTS; n++) {
                U32 key;

                /* Defaulted exactly as ReadGamepadConfig will default them, so
                   the probe asks what the pad bindings are going to BE, not
                   what the file happens to spell out. A cfg predating gamepad
                   support has no Gamepad* keys at all and still ends up with
                   the default pad layout. The warnings are left to it too. */
                snprintf(id, sizeof(id), "Gamepad%d", n);
                KeyFromConfig(id, GamepadKeysDefault[n].Key1, CONTROL_KEY_MAX_SCANCODE, &key);
                if (key) {
                    initkeys = TRUE;
                    break;
                }
                snprintf(id, sizeof(id), "Gamepad%d_2", n);
                KeyFromConfig(id, GamepadKeysDefault[n].Key2, CONTROL_KEY_MAX_SCANCODE, &key);
                if (key) {
                    initkeys = TRUE;
                    break;
                }
            }
        }

        if (!initkeys) {
            Log_Warn("No usable keyboard or gamepad bindings in the config; "
                     "restoring the default layout.");
            RestoreInput();
        }
    }
    NoteBindingsRead(&InstallKeys, DefKeys, winmode AND initkeys);

    InitInput();
}

//-------------------------------------------------------------------------
void WriteInputConfig(void) {
    S32 n;
    char id[50];

    /* No "is there a config yet" guard. There used not to be one to write into
       until the engine had installed a default at boot; nothing installs one now
       that the game data's config is layered rather than copied, so a fresh
       profile reaches its first exit with no file. Refusing here dropped every
       binding on that first exit while the settings written after it created the
       file anyway, so a rebind made in the first session vanished. The writes
       below create the file like any other. */

    const S32 installs = BindingsStillInstalls(&InstallKeys, DefKeys);

    WriteTableLine("WinMode", "1", installs);

    // On peut identifier chaque input avec un tableau de chaine,
    // mais bon, bof !!!

    for (n = 0; n < MAX_INPUT_SLOTS; n++) {
        snprintf(id, sizeof(id), "Input%d_1", n);
        WriteBindingLine(id, DefKeys[n].Key1, installs);

        snprintf(id, sizeof(id), "Input%d_2", n);
        WriteBindingLine(id, DefKeys[n].Key2, installs);
    }
}

//-------------------------------------------------------------------------
/* The pad's bindings. Its stick and camera preferences are settings rows in
   CONFIG_FILE.CPP, read just before this and written just before the writer
   below, so the cfg keeps its key order. */
void ReadGamepadConfig(void) {
    char id[32];
    for (S32 n = 0; n < MAX_INPUT_SLOTS; n++) {
        snprintf(id, sizeof(id), "Gamepad%d", n);
        GamepadKeys[n].Key1 =
            ReadConfigKey(id, GamepadKeysDefault[n].Key1, CONTROL_KEY_MAX_SCANCODE);
        snprintf(id, sizeof(id), "Gamepad%d_2", n);
        GamepadKeys[n].Key2 =
            ReadConfigKey(id, GamepadKeysDefault[n].Key2, CONTROL_KEY_MAX_SCANCODE);
    }
    NoteBindingsRead(&InstallPad, GamepadKeys, TRUE);

    // Fold the freshly-loaded gamepad bindings into the combined input table.
    // Boot order runs this after ReadInputConfig()'s InitInput(), so this is
    // the rebuild that actually captures the configured pad keys.
    InitInput();
}

//-------------------------------------------------------------------------
void WriteGamepadConfig(void) {
    /* Same as WriteInputConfig above: no file yet is the ordinary first-exit
       state of a fresh profile, not a reason to drop the pad bindings. */
    const S32 installs = BindingsStillInstalls(&InstallPad, GamepadKeys);
    char id[32];
    for (S32 n = 0; n < MAX_INPUT_SLOTS; n++) {
        snprintf(id, sizeof(id), "Gamepad%d", n);
        WriteBindingLine(id, GamepadKeys[n].Key1, installs);
        snprintf(id, sizeof(id), "Gamepad%d_2", n);
        WriteBindingLine(id, GamepadKeys[n].Key2, installs);
    }
}

//-------------------------------------------------------------------------
/* What was held the last frame the console was open, so a press that comes after it opened
   closes it (Console_Pressed) and one held from before, like the Enter or pad button that chose
   the menu's Console row, does not. Read from TabKeys, which an injected key reaches too.
   Once the console is closed, the keys in here that are still down: they stay the console's
   until they come up, so the Enter that ran a command does nothing in the game. */
static U8 s_consoleKeysBefore[TABKEYS_NUM_KEYS];
static int s_consoleKeysTaken; /* the console was open on the last poll */

static int keys_down(const U8 *keys, U32 sc) {
    return sc < 256 ? (keys[sc] & 0x80) != 0 : (keys[256 - 32 + (sc >> 3)] & (1 << (sc & 7))) != 0;
}

static void console_take_presses(void) {
    if (s_consoleKeysTaken) {
        for (U32 sc = 1; sc < 512 && Console_IsOpen(); sc++)
            if (keys_down(TabKeys, sc) && !keys_down(s_consoleKeysBefore, sc))
                Console_Pressed(0);
        for (U32 sc = K_GAMEPAD_BASE; sc < K_GAMEPAD_BASE + K_GAMEPAD_COUNT && Console_IsOpen(); sc++)
            if (Joystick_IsButtonScancode(sc) && keys_down(TabKeys, sc) && !keys_down(s_consoleKeysBefore, sc))
                Console_Pressed(1); /* a stick or trigger past its deadzone is not a press */
    }
    memcpy(s_consoleKeysBefore, TabKeys, sizeof s_consoleKeysBefore);
    s_consoleKeysTaken = Console_IsOpen();
}

/* The poll that finds the console closed takes what is down, the key that closed it included;
   the polls after it drop what has come up. */
static void console_keep_held(void) {
    for (U32 i = 0; i < TABKEYS_NUM_KEYS; i++)
        s_consoleKeysBefore[i] = s_consoleKeysTaken ? TabKeys[i] : (U8)(s_consoleKeysBefore[i] & TabKeys[i]);
    s_consoleKeysTaken = 0;
}

S32 ConsoleHoldsKey(U32 key) {
    return keys_down(s_consoleKeysBefore, key);
}

static S32 GameKeyDown(U32 key) {
    return CheckKey(key) AND !ConsoleHoldsKey(key);
}

// Both tables are read: the pad's D-pad is its own input source rather than an alias of
// the left stick (issue #360).
S32 SlotKeyDown(S32 n) {
    return GameKeyDown(DefKeys[n].Key1) OR GameKeyDown(DefKeys[n].Key2)
        OR GameKeyDown(GamepadKeys[n].Key1) OR GameKeyDown(GamepadKeys[n].Key2);
}

/* The presses of the four shortcuts, for the items the player put on them (DPADITEMS.H). */
static void PollDPadItems(S32 isolated) {
    U32 held = 0;
    S32 n;

    for (n = 0; n < DPAD_ITEMS_COUNT; n++) {
        if (SlotKeyDown(DPAD_ITEMS_FIRST_SLOT + n))
            held |= 1U << n;
    }
    DPadItems_Poll(held, isolated);
}

S32 GameKeys(U8 *keys) {
    const int isolated = Console_InputIsolated();
    for (U32 i = 0; i < TABKEYS_NUM_KEYS; i++)
        keys[i] = isolated ? (U8)0 : (U8)(TabKeys[i] & ~s_consoleKeysBefore[i]);
    return isolated || ConsoleHoldsKey((U32)Key) ? 0 : Key;
}

/* `framePresents`: the frame this poll is for presents after it whatever happens, which the
   main loop's does and a modal's need not. */
static void PollInput(S32 framePresents) {
    S32 suppressConsole;
    // GetJoys() writes the gamepad state into TabKeys; GetInput() then folds
    // both keyboard and gamepad into Input through the combined table built by
    // InitInput(), so the pad honours NoRepeatInput like the keyboard does.
    GetJoys((U32 *)&TabKeys[256]);
    Bindings_SetEastConfirms(MenuInput_EastConfirms()); // after the pads: a press can bring another one in
    // no norepeat keys, but for what is held while the console is open
    GetInput(Console_IsOpen() || s_consoleKeysTaken ? ALL_INPUTS : 0);

    MyKey = Key;
    // Gamepad "press any key" parity: if no keyboard key was pressed this
    // frame, expose the first newly-pressed gamepad scancode through MyKey so
    // intro/logo skips, WaitInput(), and menu prompts all respond to pad input
    // without needing to touch each callsite. Gamepad scancodes are >= 1024 so
    // they can't collide with existing MyKey == K_FOO keyboard branches.
    if (!MyKey) {
        MyKey = (S32)JoystickFirstPressedScancode();
    }

    if (!Console_IsOpen())
        console_keep_held(); /* ahead of the line below, so the toggle key is one of them */

    /* Reserve configured console toggle key from gameplay so toggle isn't handled twice. */
    {
        int toggle_scancode = Console_GetToggleScancode();
        if (toggle_scancode > 0 && toggle_scancode < TABKEYS_NUM_KEYS)
            TabKeys[(U32)toggle_scancode] = 0;
        if (Key == toggle_scancode)
            Key = 0;
    }
    if (Console_IsOpen())
        console_take_presses();
    suppressConsole = Console_ShouldSuppressInputThisFrame();
    MenuInput_Poll(suppressConsole || Console_IsOpen());
    PollDPadItems(suppressConsole || Console_IsOpen());
    /* When we just closed the console, suppress all game input for one frame so the toggle key doesn't trigger camera etc. */
    if (suppressConsole) {
        TouchInput_SetGameplay(0);
        Key = 0;
        Input = 0;
        MyKey = 0;
        /* Clear I_CAMERA keys (index 22 per INPUT.H) so they don't fire on the suppress frame. */
        TabKeys[DefKeys[22].Key1] = 0;
        TabKeys[DefKeys[22].Key2] = 0;
        return;
    }
    if (Console_IsOpen()) {
        TouchInput_SetGameplay(0);
        InitWaitNoKey();
        Console_Update();
        /* While the console is open, completely isolate game input:
		   no keys or joystick bits should be visible to gameplay or debug tools. */
        Key = 0;
        MyKey = 0;
        Input = 0;
        memset(TabKeys, 0, sizeof(TabKeys));
#ifdef LBA_EDITOR
        MyClick = 0;
#endif
        /* Every frame presents while the console is open, whatever moved in the scene, so a
           key typed or a new line is seen. The main loop's own present carries the console:
           a second one would make each frame cost two, and under a recording, where a tick is
           16 ms of game time however long it takes, half speed on a 60 Hz display. */
        BoxStaticAdd(0, 0, (S32)(ModeDesiredX - 1), (S32)(ModeDesiredY - 1));
        if (framePresents)
            return;
        /* A modal may draw nothing this frame, so present here. Marked as an overlay so it does
           not step the fixed-dt virtual clock: counted beside the modal's own present, it would
           run the game clock at double rate for as long as the console is open. */
        Timer_FixedDtOverlayPresent();
        BoxUpdate();
        return;
    }

    // Attente d'événement de touche dans la boucle

    if (WaitNoKey) {
        if (MyKey) {
            MyKey = 0;
        } else
            WaitNoKey = 0;
    }

#ifdef LBA_EDITOR
    MyClick = Click;

    if (WaitNoClick) {
        if (MyClick & WaitNoClick) {
            MyClick &= ~(WaitNoClick);
        } else
            WaitNoClick = 0;
    }
#endif
}

static void GetModalInput(S32 menu) {
    Bindings_SetGameplay(0);
    Bindings_SetMenu(menu);
    Joystick_SetGameplay(0);
    TouchInput_SetGameplay(0);
    PollInput(FALSE);
}

void MyGetInput(void) { GetModalInput(FALSE); }
void MyGetMenuInput(void) { GetModalInput(TRUE); }

void MyGetGameplayInput(void) {
    Bindings_SetGameplay(1);
    Bindings_SetMenu(FALSE);
    Joystick_SetGameplay(1);
    TouchInput_SetGameplay(!Console_IsOpen());
    PollInput(TRUE);
    TouchInput_EndGameplayPoll();
}

//***************************************************************************
/*──────────────────────────────────────────────────────────────────────────*/
void WaitNoInput(void) {
    MyGetInput();

    while (MyKey OR Input OR MenuInput_Held()
#ifdef LBA_EDITOR
               OR MyClick
#endif
    )
        MyGetInput();
}

void WaitNoMenuInput(void) {
    if (!MenuInput_Held())
        return;
    SaveTimer();
    while (MenuInput_Held())
        MyGetInput();
    RestoreTimer();
}

/*──────────────────────────────────────────────────────────────────────────*/
void WaitInput(void) {
    MyGetInput();

    while (!MyKey AND !Input
#ifdef LBA_EDITOR
               AND !MyClick
#endif
    )
        MyGetInput();
}
//***************************************************************************
