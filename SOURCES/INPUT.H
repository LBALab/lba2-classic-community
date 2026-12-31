#ifndef INPUT_H
#define INPUT_H

// The binding tables and the fold that builds Input from them. Included here so
// that every file which already includes INPUT.H sees them where it did.
#include "INPUT_BINDINGS.H"

// Touches clavier du jeu

// Input

#define I_UP (1 << 0)            // 'UP'		Avancer
#define I_DOWN (1 << 1)          // 'DOWN'	Reculer
#define I_LEFT (1 << 2)          // 'LEFT'	Tourner à Gauche
#define I_RIGHT (1 << 3)         // 'RIGHT'	Tourner à droite
#define I_THROW (1 << 4)         // 'ALT'	Utilisation arme
#define I_COMPORTEMENT (1 << 5)  // 'CTRL'	Comportement Menu
#define I_INVENTORY (1 << 6)     // 'SHIFT', 'I' Inventaire
#define I_ACTION_M (1 << 7)      // 'SPACE' 	Action du Comportement
#define I_ACTION_ALWAYS (1 << 8) // 'W'   	Dialogue/Fouille
#define I_RETURN (1 << 9)        // 'RETURN'	Recentrage caméra
#define I_MENUS (1 << 10)        // 'ESC'	Menus
#define I_HOLOMAP (1 << 11)      // 'H' 		Holomap
#define I_PAUSE (1 << 12)        // 'P' 		Pause
#define I_ESQUIVE (1 << 13)      // 'X' 		Esquive

#define I_NORMAL (1 << 14)   // 'F5' 	Comportement Normal
#define I_SPORTIF (1 << 15)  // 'F6' 	Comportement Sportif
#define I_AGRESSIF (1 << 16) // 'F7' 	Comportement Agressif
#define I_DISCRET (1 << 17)  // 'F8' 	Comportement Discret

#define I_HELP (1 << 18)    // 'F1' 	Aide en ligne
#define I_SAVE (1 << 19)    // 'F2' et 'S' 	Sauver
#define I_LOAD (1 << 20)    // 'F3' et 'L' 	Charger
#define I_OPTIONS (1 << 21) // 'F4' et 'O' 	Options Menu

#define I_CAMERA (1 << 22)             // '²'		Tourner la camera
#define I_CAMERA_LEVEL_PLUS (1 << 23)  // '+'		Niveau Caméra suivant
#define I_CAMERA_LEVEL_MOINS (1 << 24) // '-'		Niveau Caméra Precedent

#define I_WEAPON_1 (1 << 25)  // '1'		Arme 1 (Balle Magique)
#define I_WEAPON_2 (1 << 26)  // '2'		Arme 2 (Balle Magique)
#define I_WEAPON_3 (1 << 27)  // '3'		Arme 3 (Balle Magique)
#define I_WEAPON_4 (1 << 28)  // '4'		Arme 4 (Balle Magique)
#define I_WEAPON_5 (1 << 29)  // '5'		Arme 5 (Balle Magique)
#define I_WEAPON_6 (1 << 30)  // '6'		Arme 6 (Balle Magique)
#define I_WEAPON_7 (1U << 31) // '7'		Arme 7 (Balle Magique)

// Input2

#define I_PINGOUIN (1 << 0)   // 'N'		Lancement Pingouin
#define I_JETPACK (1 << 1)    // 'J'		Jetpack On/Off
#define I_PROTECTION (1 << 2) // 'C'		Sort de Protection
#define I_FOUDRE (1 << 3)     // 'F'		Sort de Foudre

#define I_JOY (I_UP | I_DOWN | I_LEFT | I_RIGHT)
#define I_FIRE (I_ACTION_M | I_INVENTORY | I_RETURN | I_THROW | I_COMPORTEMENT)
#define I_ACTION (I_ACTION_M | I_ACTION_ALWAYS)

// Hero discrete-action input bits that the throttled object loop (OBJECT.CPP MOVE_MANUAL)
// consumes as EDGES, not held state: a melee/weapon attack starts on the press edge and weapon
// fire stops on the release edge. Unlike movement (I_JOY) -- held state the fixed-timestep sim
// throttle is correct to skip -- a dropped action/fire edge sticks: the blowgun keeps firing,
// melee never starts (#407). So the throttle must not skip a frame whose input changed here (see
// I_ACTION_EDGE use in PERSO.CPP MainLoop). I_FIRE is included because the object loop's stop/idle
// reset also keys off an I_FIRE change (LastMyFire).
#define I_ACTION_EDGE (I_ACTION | I_THROW | I_ESQUIVE | I_FIRE)

#define ALL_INPUTS (0xFFFFFFFFL)

// Input
extern U32 LastInput;
// The last key read, 0 when none. Defined in GLOBAL.CPP; InitWaitNoKey below clears it.
extern S32 MyKey;
extern U32 WaitNoKey;

#define ClearWaitNoInput() ClearNoRepeatInput()
#define InitWaitNoInput(inputs) GetInput(inputs)
#define InitWaitNoKey()   \
    {                     \
        WaitNoKey = TRUE; \
        MyKey = 0;        \
    }

#ifdef LBA_EDITOR
extern U32 WaitNoClick;

#define InitWaitNoClick(click) \
    {                          \
        WaitNoClick |= click;  \
        MyClick &= ~(click);   \
    }
#endif

/*══════════════════════════════════════════════════════════════════════════*
			██████┐ ██┐ ██┐ ██████┐ ██████┐
			└─██┌─┘ ███┐██│ └─██┌─┘ └─██┌─┘
			  ██│   ██████│   ██│     ██│
			  ██│   ██┌███│   ██│     ██│
			██████┐ ██│└██│ ██████┐   ██│
			└─────┘ └─┘ └─┘ └─────┘   └─┘
 *══════════════════════════════════════════════════════════════════════════*/

//-------------------------------------------------------------------------
extern void ReadInputConfig(void);
//-------------------------------------------------------------------------
extern void WriteInputConfig(void);
//-------------------------------------------------------------------------
extern void MyGetInput(void);
// MyGetInput for a menu's own loop: the pad's A confirms and B goes back (Bindings_SetMenu).
extern void MyGetMenuInput(void);
/* Main-loop sample; modal interfaces keep their own input context. */
extern void MyGetGameplayInput(void);
/* TRUE for a key held since the console was open: it is the console's until it comes up. For
   what reads CheckKey; Input and MyKey leave such a key out. */
extern S32 ConsoleHoldsKey(U32 key);
/* TRUE while a key of binding slot `n` is held, keyboard or pad, that is not the console's.
   For the four slots past the Input word's 32. */
extern S32 SlotKeyDown(S32 n);
/* What this poll gives the game, for the recorder: TabKeys (all of it) and Key without the
   console's. Both are empty while the console has the input. */
extern S32 GameKeys(U8 *keys);
//-------------------------------------------------------------------------
extern void WaitNoInput(void);
/* Drain only UI directions without charging their release time to gameplay. */
extern void WaitNoMenuInput(void);
//-------------------------------------------------------------------------
extern void WaitInput(void);
//-------------------------------------------------------------------------
extern void ReadGamepadConfig(void);
//-------------------------------------------------------------------------
extern void WriteGamepadConfig(void);
//-------------------------------------------------------------------------
/* One key setting of the config, by scancode or by name (KEY_NAMES.H). A value that
   is neither, or not below `limit`, is warned about and gives `def`, as an absent
   one does. Both writers put the number first and the name in a comment. */
extern U32 ReadConfigKey(const char *ident, U32 def, U32 limit);
//-------------------------------------------------------------------------

#endif // INPUT_H
