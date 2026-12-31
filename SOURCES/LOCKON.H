#ifndef LOCKON_H
#define LOCKON_H

#include <SYSTEM/ADELINE_TYPES.H>

struct T_SETTING; /* SETTINGS.H; a pointer to a table needs no more */

/* Lock-on (#851): while he is locked on an enemy, Twinsen keeps turning to it and
 * the player moves him.
 *
 * Pressing the key takes the nearest enemy in front of him, or, with none there, the
 * first to come while it is held. Letting go drops it, or, with LockOnToggle, the next
 * press does. A press right after that takes another. He turns as an object the scripts
 * make follow another does (MOVE_FOLLOW), so Left and Right, which have nothing left to
 * turn, sidestep. Everything else is as it is without a lock.
 *
 * The data has no word for "enemy", but it says who cannot be hurt: armour 51, which no
 * blow gets through (HitObj). Friends have it, and people Twinsen only talks to. An enemy
 * here is anyone below it, whether they have noticed him yet or not; a script that
 * changes the armour changes this too. His own penguin is below it, so he can lock on
 * to it and blow it up.
 *
 * Some of those with armour 51 do something when he hits them all the same: Felix jumps
 * into the harbour, the child on the pharmacy's roof falls off it, the kindergarten's
 * children and their teacher answer back. Their scripts ask whether it was Twinsen who
 * hit them (LF_HIT_BY), and he can lock on to them for as long as they ask. Things ask
 * too, such as the arrows on the temple's rails. What they lack is the animation of a
 * blow that does no harm (GEN_ANIM_ENCAISSE), which every character has.
 *
 * This file is what needs nothing of the game: the settings, what a press does and which
 * object it takes. The object tests and the turn are in OBJECT.CPP, beside
 * MOVE_FOLLOW's (LockOnUpdate, LockOnTurn).
 *
 * A change to play, so it is off by default. Its keys are settings too, and none is
 * set by default: the thirty-two bits of Input and the thirty-six rows of the
 * key tables are all taken (docs/knowledge/subsystems/input.md). As settings they
 * are in a recording's header, and a replay holds the same key. */

extern S32 LockOn;       /* 0 off, 1 on */
extern S32 LockOnKey;    /* the scancode of a keyboard key; 0 none */
extern S32 LockOnPad;    /* that of a pad button or stick direction; 0 none */
extern S32 LockOnToggle; /* 0 the lock lasts while the key is held, 1 until its next press */

/* The cfg keys, the console cvars and the table, for the surfaces that serve every
   setting (CONFIG_FILE.CPP, CONSOLE_CMD.CPP), as RETAILFIX.H's are. */
extern void LockOn_ReadConfig(void);
extern void LockOn_WriteConfig(void);
extern void LockOn_RegisterCvars(void);
extern const struct T_SETTING *LockOn_Settings(S32 *count);

#define LOCKON_NONE (-1)

/* How far an enemy may be, in world units, to be taken, and how far it may then go
 * before the lock lets go: a few steps more, so one at the edge is not lost and found.
 * Nearly all the enemies' scripts notice Twinsen at 6000 or less. */
#define LOCKON_RANGE_TAKE 6000
#define LOCKON_RANGE_KEEP 8000

/* How far above or below him. The scripts' own distance test calls two objects apart past
 * 1500 (LF_DISTANCE), but the pharmacy's roof is 2250 over the street. */
#define LOCKON_HEIGHT 2500

/* A press this soon after the last let go, in ms, asks for another enemy. */
#define LOCKON_AGAIN_MS 1000

/* The lock. No save holds it, and a new scene or a load starts from LockOn_Reset. */
typedef struct {
    S32 target; /* the object he turns to, or LOCKON_NONE */
    S32 last;   /* the one last let go, for a press right after, or LOCKON_NONE */
    U32 lastTime;
    S32 down;   /* the key was down at the last step: a press is a change of it */
    S32 wanted; /* a press has yet to find its target */
} T_LOCKON;

/* Nothing locked, and a key already down has to come up first. */
extern void LockOn_Reset(T_LOCKON *lock);

/* The target has died or gone, or Twinsen cannot hold one: nothing locked, and nothing for
 * the next press to go on from. His next penguin has the number of the last. */
extern void LockOn_Lose(T_LOCKON *lock);

/* The key as this step finds it. TRUE from a press until it has its target or the key is
 * up: look for one. A target lost under a key still down is not looked for again. A key
 * that comes up lets go of the target, remembering it for a press right after. With
 * LockOnToggle a press does that when there is a target, and the key may come up. */
extern S32 LockOn_Press(T_LOCKON *lock, S32 down, U32 now);

/* Take one of the `count` objects of `nums`, in their order in the scene, `dists` away:
 * the nearest; or, in a press right after a lock on one of them, the next after that one.
 * That goes by the order because the distances change between two presses: by those, two
 * who move are taken in turn and a third one never. */
extern void LockOn_Take(T_LOCKON *lock, const S32 *nums, const S32 *dists, S32 count, U32 now);

#endif /* LOCKON_H */
