#ifndef WEAPON_WHEEL_H
#define WEAPON_WHEEL_H

#include <SYSTEM/ADELINE_TYPES.H>

struct T_SETTING; /* SETTINGS.H; a pointer to a table needs no more */

/* The weapon wheel (#369): two quick ways to one of the seven weapons, beside
 * their keys 1 to 7.
 *
 *   Its button held, weapon_wheel_key or weapon_wheel_pad: the wheel comes up
 *   with the weapons he owns and the game stands still, as under the behaviour
 *   menu. A stick, the D-pad or the arrows point at one, and letting the button
 *   go takes it. With nothing pointed at he keeps the one he has.
 *
 *   The mouse wheel: the next or the previous weapon he owns, with the game's
 *   own sign for an object in use. Outdoors, while the Auto camera takes the
 *   mouse, the mouse wheel is the camera's zoom, and turns the weapon wheel only
 *   while that is up.
 *
 * Both end in the bit of the weapon's own key in Input (PERSO.CPP), so when a
 * weapon can change, and what changes with it, is the key's rule and not one of
 * theirs.
 *
 * An enhancement: off by default. Off, neither is read and Input is left alone.
 *
 * This file has the settings and what needs no game (tests/weapon_wheel); the
 * wheel's picture and its loop are beside the behaviour menu's, in COMPORTE.CPP. */

extern S32 WeaponWheel;    /* 0 off, 1 on */
extern S32 WeaponWheelKey; /* the keyboard key that brings it up, a scancode; 0 none */
extern S32 WeaponWheelPad; /* the pad button that does, a K_GAMEPAD_* scancode; 0 none */

/* The cfg keys, the console cvars and the table, for the surfaces that serve
   every setting (CONFIG_FILE.CPP, CONSOLE_CMD.CPP), as RETAILFIX.H's are. */
extern void WeaponWheel_ReadConfig(void);
extern void WeaponWheel_WriteConfig(void);
extern void WeaponWheel_RegisterCvars(void);
extern const T_SETTING *WeaponWheel_Settings(S32 *count);

/* A place of the wheel: 0 at the top, then clockwise, in the order of the keys. */
#define WEAPON_WHEEL_PLACES 7
#define WEAPON_WHEEL_NONE (-1)

/* The wheel's button is down. */
extern S32 WeaponWheel_Held(void);

/* Around the wheel's loop. While it is up the mouse wheel is its own; after it,
   the right stick is until it is let go. */
extern void WeaponWheel_SetUp(S32 up);
/* The right stick still belongs to the wheel, and turns no camera. */
extern S32 WeaponWheel_HasStick(void);

/* Where a place's middle is, `radius` from the wheel's. */
extern void WeaponWheel_Place(S32 place, S32 radius, S32 *x, S32 *y);

/* The place a stick points at, by its axes (-32767..32767, down is positive);
   NONE while it is less than half way out. */
extern S32 WeaponWheel_PointedAt(S32 x, S32 y);

/* The same for direction keys (MENU_INPUT_*). A diagonal is two of them, and of
   two let go together one comes up first: what is left of a diagonal points
   only once it has been held on its own for WEAPON_WHEEL_SLIP. */
#define WEAPON_WHEEL_SLIP 100 /* ms */
typedef struct {
    U32 dirs; /* at the last call */
    U32 since;
    S32 left; /* they are what is left of more */
} T_WEAPON_WHEEL_DIRS;
extern S32 WeaponWheel_PointedByKeys(T_WEAPON_WHEEL_DIRS *keys, U32 dirs, U32 now);

/* The next place after `from` (step 1) or before it (-1) that he owns a weapon
   for: bit n of `owned` for place n. NONE when he owns none. */
extern S32 WeaponWheel_Next(U32 owned, S32 from, S32 step);

/* The mouse wheel, once each input poll and ahead of it: one notch goes into
   TabKeys as a key press, where the recorder finds it. `inPlay`: the main loop's
   poll, not a menu's. Notches turned while the mouse wheel was a menu's or the
   camera's are not for the weapon wheel. */
extern void WeaponWheel_PollMouse(S32 inPlay);
/* This poll's notch: 1 down, the next weapon; -1 up, the previous one; 0. */
extern S32 WeaponWheel_Notch(void);

/* A turn of the mouse wheel in play. The weapon it stops at is taken, not those
   it passes: the horn would change his behaviour and the sabre have him draw
   it. It has stopped after WEAPON_WHEEL_REST without a notch; one that could
   not be taken for WEAPON_WHEEL_LAPSE is forgotten. */
#define WEAPON_WHEEL_REST 250   /* ms */
#define WEAPON_WHEEL_LAPSE 1000 /* ms */
typedef struct {
    S32 place; /* NONE when no turn is on */
    U32 since; /* its last notch */
} T_WEAPON_WHEEL_TURN;
extern void WeaponWheel_Turn(T_WEAPON_WHEEL_TURN *turn, U32 owned, S32 inHand, S32 step, U32 now);
/* The place a turn has stopped at, once; `atOnce` stops it. NONE otherwise. */
extern S32 WeaponWheel_TurnStops(T_WEAPON_WHEEL_TURN *turn, S32 atOnce, U32 now);

#endif /* WEAPON_WHEEL_H */
