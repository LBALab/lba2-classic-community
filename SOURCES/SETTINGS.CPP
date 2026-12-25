/* No C_EXTERN.H: nothing here touches engine state but through the rows it is handed,
   and without it tests/settings links this file on its own. */
#include "SETTINGS.H"
#include "CONFIG_OVERLAY.H"
#include "CONSOLE/CONSOLE.H"
#include <SYSTEM/DEFFILE.H>
#include <SYSTEM/ITOA.H>
#include <SYSTEM/LOG.H>

#include <stdlib.h>
#include <string.h>

/* Rows the game data's config gave, with the value each came to hold. Every row's
 * source is known here; T_SETTING's `source` is for the few a flag can force.
 * Sized well past all the tables together. A row past it is written as if the
 * player's own file had held it, and the log says so. */
#define SETTINGS_INHERITED_MAX 256

typedef struct {
    const T_SETTING *row;
    S32 value;
} T_SETTING_INHERITED;

static T_SETTING_INHERITED s_inherited[SETTINGS_INHERITED_MAX];
static S32 s_inheritedCount = 0;

static T_SETTING_INHERITED *find_inherited(const T_SETTING *s) {
    S32 i;

    for (i = 0; i < s_inheritedCount; i++) {
        if (s_inherited[i].row == s)
            return &s_inherited[i];
    }
    return NULL;
}

/* Keep or forget the row's value as the game data's, for the read just made. */
static void note_inherited(const T_SETTING *s, S32 inherited) {
    T_SETTING_INHERITED *in = find_inherited(s);

    if (!inherited) {
        if (in != NULL)
            *in = s_inherited[--s_inheritedCount];
        return;
    }
    if (in == NULL) {
        if (s_inheritedCount >= SETTINGS_INHERITED_MAX) {
            Log_Warn("%s comes from the game data's config and will be saved as the player's: "
                     "more than %d settings do",
                     s->key, SETTINGS_INHERITED_MAX);
            return;
        }
        in = &s_inherited[s_inheritedCount++];
        in->row = s;
    }
    in->value = *s->value;
}

/* TRUE while a row about to be written as `value` is still the game data's: its
 * config gave that value, nothing in the run has set the row, and the player's own
 * file, the only one open during a write, does not name it. A row with no `source`
 * has only the value to tell by, so one set to the value it already had, or changed
 * and changed back, stays the game data's. The file's own line decides over both: a
 * change an earlier write recorded is followed, not left at what it said then.
 *
 * A value a run-only command set is not the row's to go by: what counts is the one
 * from before it, as it is for the file. */
static S32 still_inherited(const T_SETTING *s, S32 value) {
    const T_SETTING_INHERITED *in = find_inherited(s);

    if (in == NULL || in->value != atoi(ConfigOverlay_Lasting(s->key, Itoa(value))))
        return 0;
    if (s->source != NULL && *s->source != SETTING_FROM_DATA)
        return 0;
    return DefFileBufferKeyOrigin(s->key) == DEFFILE_ORIGIN_ABSENT;
}

void Settings_ReadConfig(const T_SETTING *table, S32 count) {
    S32 i;

    for (i = 0; i < count; i++) {
        const T_SETTING *s = &table[i];
        T_DEFFILE_ORIGIN from;
        S32 def;

        if (s->key == NULL)
            continue;

        /* A renamed key reads its old spelling as the default, so an existing cfg
         * keeps working and the next write moves it to the current name.
         *
         * The old value is then coerced by the current row, not carried through
         * as-is: a rename means the setting kept its meaning and changed its
         * spelling, so what was out of range under the old name is out of range
         * under the new one, and lands on the default rather than on itself. */
        def = (s->legacy != NULL) ? DefFileBufferReadValueDefault(s->legacy, s->def) : s->def;
        *s->value = Settings_Coerce(s, DefFileBufferReadValueDefault(s->key, def));

        /* Which of the stacked configs answered, asked under the current key and
           then the legacy one, since a renamed key is still the player's if their
           file spells it the old way. */
        from = DefFileBufferKeyOrigin(s->key);
        if (from == DEFFILE_ORIGIN_ABSENT && s->legacy != NULL)
            from = DefFileBufferKeyOrigin(s->legacy);
        note_inherited(s, from == DEFFILE_ORIGIN_LAYER);

        if (s->source != NULL) {
            switch (from) {
            case DEFFILE_ORIGIN_OWNED:
                *s->source = SETTING_FROM_PROFILE;
                break;
            case DEFFILE_ORIGIN_LAYER:
                *s->source = SETTING_FROM_DATA;
                break;
            default:
                *s->source = SETTING_FROM_DEFAULT;
                break;
            }
        }

        /* Captured before anything applies a per-run override, so this is the
         * player's own setting rather than what a flag forced. */
        if (s->stored != NULL)
            *s->stored = *s->value;
    }
}

/* Rows a replay has borrowed, with what each held before. Sized well past the
 * recorded rows (38 today); a borrow past it is refused and reported by the
 * caller rather than dropped. */
#define SETTINGS_BORROW_MAX 128

typedef struct {
    const T_SETTING *row;
    S32 kept;
    S32 absent; /* borrowed because the recording predates the row */
} T_SETTING_BORROW;

static T_SETTING_BORROW s_borrowed[SETTINGS_BORROW_MAX];
static S32 s_borrowedCount = 0;

/* Set while a borrow or its return is telling a row's owner; see SETTINGS.H. */
static S32 s_borrowing = 0;

S32 Settings_Borrowing(void) {
    return s_borrowing;
}

static T_SETTING_BORROW *find_borrow(const T_SETTING *s) {
    S32 i;

    for (i = 0; i < s_borrowedCount; i++) {
        if (s_borrowed[i].row == s)
            return &s_borrowed[i];
    }
    return NULL;
}

static S32 borrow(const T_SETTING *s, S32 value, S32 absent) {
    T_SETTING_BORROW *b = find_borrow(s);

    if (b == NULL) {
        if (s_borrowedCount >= SETTINGS_BORROW_MAX)
            return 0;
        b = &s_borrowed[s_borrowedCount++];
        b->row = s;
        b->kept = *s->value;
    }
    /* Set before the owner hears of it, so an owner that asks sees why. */
    b->absent = absent;
    /* The source is left alone: it says where the player's value came from, and
       the player's value is the one the writer persists while this lasts. */
    *s->value = Settings_Coerce(s, value);
    if (s->on_change != NULL) {
        s_borrowing = 1;
        s->on_change(*s->value);
        s_borrowing = 0;
    }
    return 1;
}

S32 Settings_Borrow(const T_SETTING *s, S32 value) {
    return borrow(s, value, 0);
}

S32 Settings_BorrowAbsent(const T_SETTING *s) {
    if (!s->before.has)
        return 0;
    return borrow(s, s->before.value, 1);
}

S32 Settings_BorrowedAbsent(const T_SETTING *s) {
    const T_SETTING_BORROW *b = find_borrow(s);
    return b != NULL && b->absent;
}

void Settings_ReturnBorrowed(void) {
    while (s_borrowedCount > 0) {
        const T_SETTING_BORROW *b = &s_borrowed[--s_borrowedCount];
        *b->row->value = b->kept;
        if (b->row->on_change != NULL) {
            s_borrowing = 1;
            b->row->on_change(b->kept);
            s_borrowing = 0;
        }
    }
}

void Settings_WriteConfig(const T_SETTING *table, S32 count) {
    S32 i;

    for (i = 0; i < count; i++) {
        const T_SETTING *s = &table[i];
        const T_SETTING_BORROW *b;
        S32 value;

        if (s->key == NULL)
            continue;

        b = find_borrow(s);
        value = (b != NULL) ? b->kept : *s->value;
        if (s->stored != NULL AND s->forced != NULL) {
            value = (s->source != NULL)
                        ? Settings_ValueToPersistFrom(value, *s->stored, s->forced(), *s->source)
                        : Settings_ValueToPersist(value, *s->stored, s->forced());
        }
        if (still_inherited(s, value)) {
            ConfigOverlay_LeaveOut(s->key, Itoa(value));
            continue;
        }
        DefFileBufferWriteValue(s->key, value);
    }
}

S32 Settings_MoveDefaults(const T_SETTING *table, S32 count, const char *marker, S32 version,
                          const T_SETTING_DEFAULT_MOVE *moves, S32 moveCount) {
    S32 from = 0;
    S32 moved = 0;
    S32 m;

    /* Only the player's own file says which defaults it was written under. */
    if (DefFileBufferKeyOrigin(marker) == DEFFILE_ORIGIN_OWNED)
        from = DefFileBufferReadValueDefault(marker, 0);
    if (from >= version)
        return 0;

    for (m = 0; m < moveCount; m++) {
        const T_SETTING_DEFAULT_MOVE *mv = &moves[m];
        S32 i;

        if (mv->since <= from OR mv->since > version)
            continue;
        for (i = 0; i < count; i++) {
            const T_SETTING *s = &table[i];

            if (s->key == NULL OR strcmp(s->key, mv->key) != 0)
                continue;
            if (DefFileBufferKeyOrigin(s->key) != DEFFILE_ORIGIN_OWNED OR * s->value != mv->was)
                break;
            *s->value = s->def;
            if (s->stored != NULL)
                *s->stored = s->def;
            moved++;
            break;
        }
    }
    return moved;
}

/* The console's side of a setting: it parses, this decides. Registered as the
 * setter for every row that names a cvar. */
static void Settings_ApplyFromConsole(void *ctx, int value) {
    const T_SETTING *s = (const T_SETTING *)ctx;
    Settings_Apply(s, (S32)value);
}

void Settings_RegisterCvars(const T_SETTING *table, S32 count) {
    S32 i;

    for (i = 0; i < count; i++) {
        const T_SETTING *s = &table[i];
        if (s->cvar == NULL)
            continue;
        /* A setting with two states reads as a bool in the console, so a bare
         * `name` toggles it and `help` says 0|1. That is a question about how
         * many values it has, not about which rule coerces them: a row that
         * treats out of range as unset is still a toggle when its range is 0..1,
         * and typing it as an integer would silently turn its toggle into a
         * print. Everything else takes a number.
         *
         * The console hands the typed value here rather than interpreting it, so
         * a setting answers the console and the config file the same way. */
        const S32 two_valued = (s->type == SETTING_TRUTHY) OR(s->min == 0 AND s->max == 1);
        Console_RegisterCvarCoerced(s->cvar, s->value,
                                    two_valued ? CONSOLE_CVAR_BOOL : CONSOLE_CVAR_INT,
                                    Settings_ApplyFromConsole, (void *)s, s->help);
    }
}
