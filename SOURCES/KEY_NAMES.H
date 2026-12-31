#ifndef KEY_NAMES_H
#define KEY_NAMES_H

/* The names a key goes by in text: lba2.cfg's bindings and its console key, and the
 * console's `key` command. One table, read in both directions.
 *
 * A keyboard key has the name its PLATFORM_SCANCODE_ constant has (UP, GRAVE, KP_PLUS),
 * a pad's button or stick direction that of its K_GAMEPAD_ constant after PAD_ (PAD_A,
 * PAD_LSTICK_UP), and 0, no key, is NONE. The digit row is KEY_1 to KEY_0, because a
 * bare number is a scancode. ESC, ENTER and NUMLOCK also stand for ESCAPE, RETURN and
 * NUMLOCKCLEAR. Capitals or not is all one, and so are - and _.
 *
 * A name is part of the config file's format: once released it keeps its key. It names
 * the place on the keyboard, as the scancode does, not the letter a layout prints there.
 */

#include <SYSTEM/ADELINE_TYPES.H>

#ifdef __cplusplus
extern "C" {
#endif

/* The key's name, or NULL for a scancode that has none. */
extern const char *KeyNames_FromScancode(U32 scancode);

/* FALSE, with `scancode` untouched, for a name that is not in the table. */
extern S32 KeyNames_ToScancode(const char *name, U32 *scancode);

/* A value as lba2.cfg holds it: a name, or a number the way DEFFILE.CPP reads one
 * (decimal, or hexadecimal ending in H; what follows a blank is ignored). FALSE, with
 * `scancode` untouched, when it is neither or not below `limit`. */
extern S32 KeyNames_ParseValue(const char *text, U32 limit, U32 *scancode);

/* A value as lba2.cfg is written: "82 ; UP", the number first and the name in a
 * comment. The number is what a build that knows no names reads. */
extern void KeyNames_FormatValue(char *out, S32 size, U32 scancode);

#ifdef __cplusplus
}
#endif

#endif /* KEY_NAMES_H */
