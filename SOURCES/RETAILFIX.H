#ifndef RETAILFIX_H
#define RETAILFIX_H

#include <SYSTEM/ADELINE_TYPES.H>

struct T_SETTING; /* SETTINGS.H; a pointer to a table needs no more */

/* Fixes to bugs the original game has: the 1997 CD releases, not a later port.
 *
 * Each fix is a setting of its own (fix_<name>, on by default), and one master
 * row decides which apply: "Fix retail bugs" in the options menu, fix_retail in
 * the console, RetailFixes in lba2.cfg.
 *
 *   No      every fix off: the original's rules, including fixes added later
 *   Yes     every fix on
 *   Custom  each fix's own setting decides
 *
 * Yes and No never write the per-fix settings, so going back to Custom brings
 * the player's choices back. Changing a fix's setting at runtime (console,
 * socket) switches the master to Custom, because under Yes or No the change
 * would otherwise be ignored without a word. A replay's borrow does not.
 *
 * A fix site asks one thing, RetailFix_On. Adding a fix is an enum entry, a row
 * in RETAILFIX.CPP and an `if` at the site. Which issues get a fix here rather
 * than an option of their own: docs/knowledge/decisions/a-retail-fix-is-a-switch-under-one-row.md.
 * A fix to a bug speedruns use goes under EXPLOITFIX.H instead. */

typedef enum {
    RETAIL_FIX_FOUND_OBJ_WALK,  /* a direction held through the found-item popup sticks */
    RETAIL_FIX_TERRAIN_SEAMS,   /* hairline seams between the outdoor ground's cubes */
    RETAIL_FIX_PENGUIN_PICKUPS, /* three Meca-Penguin pickups set the count to 1 (RETAILSCRIPT.H) */
    RETAIL_FIX_WANNIES_CLOVER,  /* the Wannie mine's clover box never sets its flag (RETAILSCRIPT.H) */
    RETAIL_FIX_SHARED_CLOVER,   /* two clover boxes share one flag (RETAILSCRIPT.H) */
    RETAIL_FIX_JETPACK_TURN,    /* the Super Jetpack can't turn coming down to its float height */
    RETAIL_FIX_BAZAAR_HOLOMAP,  /* the holomap bought at the Desert bazaar never works (RETAILSCRIPT.H) */
    RETAIL_FIX_NEAR_SCENERY,    /* scenery and ground close to the camera go missing (NEARSCENERY.H) */
    RETAIL_FIX_FLIGHT_HEIGHT,   /* a clover leaf or a load moves the height bats fly at */
    RETAIL_FIX_RUNNING_JUMP,    /* a run carried over a scene change or a load jumps as from a stand */
    RETAIL_FIX_STAIR_WALL,      /* between a stairway and the wall, Twinsen doesn't slide along the wall */
    RETAIL_FIX_OUTDOOR_CORNER,  /* outdoors, Twinsen catches on the corners of decor and along cliffs */
    RETAIL_FIX_CAVE_LINE,       /* Twinsen's line in the Desert's sea cave is a text no language has (RETAILSCRIPT.H) */
    RETAIL_FIX_COUNT
} T_RETAIL_FIX;

#define RETAIL_FIXES_NO 0
#define RETAIL_FIXES_YES 1
#define RETAIL_FIXES_CUSTOM 2

/* The master row, for the options menu's label. */
extern S32 RetailFixes;

/* Whether a fix applies now. */
extern S32 RetailFix_On(T_RETAIL_FIX fix);

/* More options' Fix retail bugs row: the value Right (dir > 0) or Left moves it to,
 * which the menu writes through the setting so it is coerced and persisted like any
 * other. */
extern S32 RetailFix_MenuNext(S32 dir);

/* The cfg keys, the console cvars and the table, for the surfaces that serve
 * every setting (CONFIG_FILE.CPP, CONSOLE_CMD.CPP), as FOLLOWCAM.H's are. */
extern void RetailFix_ReadConfig(void);
extern void RetailFix_WriteConfig(void);
extern void RetailFix_RegisterCvars(void);
extern const T_SETTING *RetailFix_Settings(S32 *count);

/* The arithmetic, over plain values and free of engine state, so the host test
 * in tests/settings covers it without booting anything. */

/* What a fix site gets, from the master row and the fix's own row. */
static inline S32 RetailFix_Effective(S32 master, S32 fixOn) {
    if (master == RETAIL_FIXES_CUSTOM)
        return fixOn ? 1 : 0;
    return master == RETAIL_FIXES_NO ? 0 : 1;
}

/* The menu row's cycle: Yes, No, then Custom only when some fix's own setting
 * is off its default, so Custom means something; back to Yes. */
static inline S32 RetailFix_NextMenuValue(S32 master, S32 anyFixOffDefault) {
    switch (master) {
    case RETAIL_FIXES_YES:
        return RETAIL_FIXES_NO;
    case RETAIL_FIXES_NO:
        return anyFixOffDefault ? RETAIL_FIXES_CUSTOM : RETAIL_FIXES_YES;
    default:
        return RETAIL_FIXES_YES;
    }
}

/* The same cycle walked back. */
static inline S32 RetailFix_PrevMenuValue(S32 master, S32 anyFixOffDefault) {
    switch (master) {
    case RETAIL_FIXES_YES:
        return anyFixOffDefault ? RETAIL_FIXES_CUSTOM : RETAIL_FIXES_NO;
    case RETAIL_FIXES_NO:
        return RETAIL_FIXES_YES;
    default:
        return RETAIL_FIXES_NO;
    }
}

#endif /* RETAILFIX_H */
