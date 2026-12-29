#ifndef RETAILSCRIPT_H
#define RETAILSCRIPT_H

#include <stddef.h> /* NULL */
#include <SYSTEM/ADELINE_TYPES.H>

#include "RETAILFIX.H"

/* Slips in the 1997 data's life scripts, overridden at their instructions under
 * retail fixes (RETAILFIX.H). The bug is in the game data, not the engine: a
 * pickup that sets a count where it should add to it, a clover box that never
 * sets the flag it tests, two clover boxes that share one flag, a holomap sold
 * without the flag that makes it work, a choice of films whose cases are read as
 * two bytes where the data has one.
 *
 * Each override names the scene, the object whose life script it is, the
 * instruction's offset in that script and the instruction's bytes as the data
 * has them. All four must match, so data from a release that differs is left
 * alone. GERELIFE.CPP asks at the instruction as it runs, so a fix switched on
 * or off applies from the next instruction it reaches. What a fix wrote stays
 * in the save: switching it off later does not take it back. A variable a fix
 * moved (RETAIL_SCRIPT_VAR) stays moved once it holds something: with the fix
 * off, the script still reads it there, so what the fix gave is not given again.
 * Variables nothing in the game uses are chosen, so a save that never had the
 * fix is not affected. */

typedef enum {
    RETAIL_SCRIPT_ADD,      /* SET_VAR_GAME adds its value instead of setting it */
    RETAIL_SCRIPT_VAR,      /* the game variable read or written is Var instead */
    RETAIL_SCRIPT_SET_TOO,  /* INC_CLOVER_BOX or FOUND_OBJECT also sets game variable Var to 1 */
    RETAIL_SCRIPT_BYTE_CASE /* the CASE's value is one byte, whatever its SWITCH tests */
} T_RETAIL_SCRIPT_ACTION;

#define RETAIL_SCRIPT_BYTES 5

typedef struct {
    S16 Scene;
    S16 Obj;
    S16 Offset; /* the instruction's offset in the object's life script */
    T_RETAIL_FIX Fix;
    T_RETAIL_SCRIPT_ACTION Action;
    S16 Var;
    U8 Len; /* how many of Bytes the instruction must start with */
    U8 Bytes[RETAIL_SCRIPT_BYTES];
} T_RETAIL_SCRIPT;

/* The override for the instruction at `offset` in object `obj`'s life script in
 * scene `scene`, whose bytes start at `code`; NULL when there is none or the
 * bytes differ. Free of engine state: a host test covers the table. */
extern const T_RETAIL_SCRIPT *RetailScript_Find(S32 scene, S32 obj, S32 offset, const U8 *code);

/* The table itself, for the host test. */
extern const T_RETAIL_SCRIPT *RetailScript_Table(S32 *count);

#endif /* RETAILSCRIPT_H */
