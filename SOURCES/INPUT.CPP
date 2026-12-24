#include "C_EXTERN.H"

#include <stdio.h>
#include <string.h>

#include <SYSTEM/KEYBOARD.H>
#include <SYSTEM/KEYBOARD_KEYS.H> /* K_GAMEPAD_* */
#include <SYSTEM/TIMER.H>

#include "CONTROL.H" /* CONTROL_KEY_MAX_SCANCODE */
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

void WriteConfigKey(const char *ident, U32 key) {
    char value[48];

    KeyNames_FormatValue(value, sizeof(value), key);
    DefFileBufferWriteString(ident, value);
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

    DefFileBufferWriteValue("WinMode", TRUE);

    // On peut identifier chaque input avec un tableau de chaine,
    // mais bon, bof !!!

    for (n = 0; n < MAX_INPUT_SLOTS; n++) {
        snprintf(id, sizeof(id), "Input%d_1", n);
        WriteConfigKey(id, DefKeys[n].Key1);

        snprintf(id, sizeof(id), "Input%d_2", n);
        WriteConfigKey(id, DefKeys[n].Key2);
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

    // Fold the freshly-loaded gamepad bindings into the combined input table.
    // Boot order runs this after ReadInputConfig()'s InitInput(), so this is
    // the rebuild that actually captures the configured pad keys.
    InitInput();
}

//-------------------------------------------------------------------------
void WriteGamepadConfig(void) {
    /* Same as WriteInputConfig above: no file yet is the ordinary first-exit
       state of a fresh profile, not a reason to drop the pad bindings. */
    char id[32];
    for (S32 n = 0; n < MAX_INPUT_SLOTS; n++) {
        snprintf(id, sizeof(id), "Gamepad%d", n);
        WriteConfigKey(id, GamepadKeys[n].Key1);
        snprintf(id, sizeof(id), "Gamepad%d_2", n);
        WriteConfigKey(id, GamepadKeys[n].Key2);
    }
}

//-------------------------------------------------------------------------
/* What was held the last frame the console was open, so a press that comes after it opened
   closes it (Console_Pressed) and one held from before, like the Enter or pad button that chose
   the menu's Console row, does not. Read from TabKeys, which an injected key reaches too. */
static U8 s_consoleKeysBefore[TABKEYS_NUM_KEYS];
static int s_consoleKeysTaken;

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
    s_consoleKeysTaken = 1;
}

static void PollInput(void) {
    S32 suppressConsole;
    // GetJoys() writes the gamepad state into TabKeys; GetInput() then folds
    // both keyboard and gamepad into Input through the combined table built by
    // InitInput(), so the pad honours NoRepeatInput like the keyboard does.
    GetJoys((U32 *)&TabKeys[256]);
    GetInput(0); // no norepeat keys

    MyKey = Key;
    // Gamepad "press any key" parity: if no keyboard key was pressed this
    // frame, expose the first newly-pressed gamepad scancode through MyKey so
    // intro/logo skips, WaitInput(), and menu prompts all respond to pad input
    // without needing to touch each callsite. Gamepad scancodes are >= 1024 so
    // they can't collide with existing MyKey == K_FOO keyboard branches.
    if (!MyKey) {
        MyKey = (S32)JoystickFirstPressedScancode();
    }

    /* Reserve configured console toggle key from gameplay so toggle isn't handled twice. */
    {
        int toggle_scancode = Console_GetToggleScancode();
        if (toggle_scancode > 0 && toggle_scancode < TABKEYS_NUM_KEYS)
            TabKeys[(U32)toggle_scancode] = 0;
        if (Key == toggle_scancode)
            Key = 0;
    }
    if (!Console_IsOpen())
        s_consoleKeysTaken = 0; /* the next opening starts from what is held then */
    else
        console_take_presses();
    suppressConsole = Console_ShouldSuppressInputThisFrame();
    MenuInput_Poll(suppressConsole || Console_IsOpen());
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
        /* Force present so console updates (keypress, Enter/new line) are visible every frame.
           Marked as an overlay so it does not step the fixed-dt virtual clock: the main-loop
           render still presents this tick, and counting both ran the game clock at double
           rate for as long as the console was open. */
        BoxStaticAdd(0, 0, (S32)(ModeDesiredX - 1), (S32)(ModeDesiredY - 1));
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

void MyGetInput(void) {
    Bindings_SetGameplay(0);
    TouchInput_SetGameplay(0);
    PollInput();
}

void MyGetGameplayInput(void) {
    Bindings_SetGameplay(1);
    TouchInput_SetGameplay(!Console_IsOpen());
    PollInput();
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
