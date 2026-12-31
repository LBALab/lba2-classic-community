#ifndef ACHIEVE_RULES_H
#define ACHIEVE_RULES_H

#include <SYSTEM/ADELINE_TYPES.H>

#include <stddef.h> /* size_t */

/* The achievements' rules: what each one looks for in the game's state, what the
 * player has earned of them, and the text the store file keeps. Where each
 * condition comes from in the game's data is docs/ACHIEVEMENTS.md.
 *
 * Free of engine state: ACHIEVE.CPP is handed a look at the game, and
 * tests/achieve covers the rules and the file without booting anything. */

typedef enum {
    ACH_RAINMAN,
    ACH_DINO_BUDDY,
    ACH_ITS_MAGIC,
    ACH_FREE_JOE,
    ACH_BALL_OF_SENDELL,
    ACH_MOONLANDER,
    ACH_OP,
    ACH_SUPER_UPGRADE,
    ACH_PROTECTION,
    ACH_FERRYMAN_SONG,
    ACH_GAZOGEM_SECRETS,
    ACH_ISLAND_CX,
    ACH_TRUTH_SEEKER,
    ACH_CRANE_DRIVER,
    ACH_PRINCE_CHARMING,
    ACH_TIME_COMMANDO,
    ACH_DOGS_OUT,
    ACH_ON_TRACK,
    ACH_GOT_YOUR_BACK,
    ACH_KASH_COW,
    ACH_COUNT
} T_ACHIEVEMENT;

/* The inventory's slots are the first of the game variables. The money's holds a
   copy of a purse, so it is no item. */
#define ACH_ITEMS 40
#define ACH_ITEM_MONEY 8

/* What one look at the game sees. An actor's field means something in the scene
   that actor belongs to: a rule that reads one names its scene. */
typedef struct {
    const S16 *VarGame; /* ListVarGame */
    const U8 *VarCube;  /* ListVarCube */
    S32 Cube;           /* NumCube */
    S32 Kashes;         /* NbGoldPieces */
    S32 HeroTrack;      /* actor 0's LabelTrack */
    S32 Actor4Paid;     /* actor 4 has given its bonus */
    S32 Actor6Life;     /* their LifePoint */
    S32 Actor9Life;
} T_ACH_LOOK;

/* An achievement's state, and an item's, which "OP" counts. */
typedef enum {
    ACH_NOT_YET,
    ACH_DONE,
    ACH_CHEATED /* a cheat brought its condition about; until the condition is gone it can't be earned */
} T_ACH_STATE;

typedef struct {
    U8 Ach[ACH_COUNT];
    U8 Item[ACH_ITEMS];
} T_ACH_PROGRESS;

typedef struct {
    const char *id;   /* in the store file and the console */
    const char *what; /* what to do for it, for the console's list */
} T_ACH_DEF;

extern const T_ACH_DEF Achieve_Defs[ACH_COUNT];

/* The achievement of that id, or -1. */
extern S32 Achieve_Find(const char *id);

/* Whether the state shows the achievement's deed done. ACH_OP is not the state's
   to show and answers FALSE: Achieve_Step counts the items. */
extern S32 Achieve_Holds(S32 ach, const T_ACH_LOOK *look);

/* Take in one look. A condition that holds is earned, once: what is done stays
   done. One that starts to hold while `cheated` is not earned until it has been
   seen gone. Returns the achievements earned by this look, a bit each;
   `changed` is set to TRUE when the store file is out of date. */
extern U32 Achieve_Step(T_ACH_PROGRESS *progress, const T_ACH_LOOK *look, S32 cheated, S32 *changed);

/* How many of the inventory's items have been held, and how many there are. */
extern S32 Achieve_ItemsHeld(const T_ACH_PROGRESS *progress, S32 *of);

/* The store file's text, big enough for ACH_STORE_MAX. Returns its length. */
#define ACH_STORE_MAX 4096
extern S32 Achieve_WriteText(const T_ACH_PROGRESS *progress, char *out, size_t max);

/* The progress in a store file's text. Returns how many lines it could not use,
   which are left out, or -1 with no progress when the text is not a store file's. */
extern S32 Achieve_ReadText(T_ACH_PROGRESS *progress, const char *text, S32 size);

#endif /* ACHIEVE_RULES_H */
