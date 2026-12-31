#ifndef SETTINGS_H
#define SETTINGS_H

/* Self-contained: the host test includes this on its own, so it cannot rely on
   NULL or S32 having arrived from whatever included it first. */
#include <SYSTEM/ADELINE_TYPES.H>

#include <stddef.h>
#include <stdio.h>

/* One declaration per setting, read by every surface that exposes it.
 *
 * A tunable reaches the player through three generic files: the cfg reader, the
 * cfg writer, and the console's cvar table. Naming the setting in each of them
 * costs three edits per setting and puts its bounds on only one of the three
 * paths, so a value arriving by another route is unchecked. That is not a
 * hypothetical: the console assigns straight through a bare pointer, which is
 * why several call sites carry a hand-written "clamp where it is used" comment.
 *
 * A module declares its settings once, as a table, and hands that table to each
 * surface. The bounds travel with the setting, so every writer is bounded and no
 * surface needs to know a setting's name.
 *
 * Plain data on purpose: the table is a static array a reader can take in at a
 * glance, and it is read at a known point in boot rather than assembled by
 * anything that runs before main. */

/* What to do with a cfg value outside the declared range. The engine does not do
 * one thing here, it does four, and flattening them silently changes what a
 * hand-edited or older cfg boots into. Each row says which it means.
 *
 * A future pass may well decide the engine should only do one of these. That is
 * a deliberate change to make on its own, not a side effect of tabulating. */
typedef enum {
    SETTING_CLAMP,      /* bring it to the nearer bound (DetailLevel) */
    SETTING_OR_DEFAULT, /* out of range is treated as unset (FullScreen, TextureFilter) */
    SETTING_TRUTHY,     /* any non-zero is on (the Auto camera's toggles) */
    SETTING_RAW         /* no range at all; whatever the cfg said stands (no row today) */
} T_SETTING_TYPE;

/* For a setting the engine deliberately leaves unbounded. Clamping against these
 * is a no-op, so a row says what it means rather than omitting a field. */
#define SETTING_MIN_NONE (-2147483647 - 1)
#define SETTING_MAX_NONE 2147483647

/* What a per-run flag forced this setting to, or -1 for a run that did not use
 * it. Wraps whichever Control_HasX / Control_GetX pair belongs to the flag. */
typedef S32 (*T_SETTING_FORCED_FN)(void);

/* Told what the setting now holds, after it has been stored and coerced.
 *
 * A setting whose value has to reach something else (a driver, a surface that
 * caches it) cannot be served by a bare pointer: whoever writes the pointer has
 * to remember the second half, and every writer has to remember it separately.
 * That is how the console's reverse-stereo verb came to swap the sample driver
 * without recording the setting, so the choice was never saved and the next
 * reapply undid it.
 *
 * NULL for a setting that is only ever read by whoever needs it, which is most
 * of them. */
typedef void (*T_SETTING_APPLY_FN)(S32 value);

/* Where a setting's live value came from.
 *
 * The value alone does not say, and three of these are written back differently.
 * A value the player's own file gave is theirs and is persisted. One the game
 * data's config gave is real for this run and is not a preference: writing it
 * back would make the install's choice outlive the install. One a per-run flag
 * forced is not a preference either, which the stored column already handles.
 *
 * Ordered so a later source beats an earlier one, which is the order they are
 * applied in during boot. */
typedef enum {
    SETTING_FROM_DEFAULT = 0, /* nothing named it; the row's compiled default */
    SETTING_FROM_DATA,        /* the config shipped with the game data */
    SETTING_FROM_PROFILE,     /* the file this run owns: the player's own choice */
    SETTING_FROM_FLAG,        /* a per-run command-line override */
    SETTING_FROM_RUNTIME      /* set during the run: console, socket or menu */
} T_SETTING_SOURCE;

/* Whether a recording carries the setting, as a `settings.<key>=` header line
 * that a replay compares against its own value.
 *
 * Zero is "recorded", so a row whose author never thought about recordings is
 * carried rather than missing. The two mistakes cost very differently: a
 * setting carried that the simulation never reads costs a header line, and one
 * left out that it does read costs a replay that diverges with nothing to say
 * why. That is how the Auto camera's later settings came to be missing from
 * the header when it was a list kept by hand. */
typedef enum {
    SETTING_RECORDED = 0, /* the simulation may read it: carried and compared */
    SETTING_NOT_RECORDED  /* how the run is shown or heard, not what it does; already a `mode.`
                             line; or overwritten from another setting that is recorded */
} T_SETTING_RECORD;

/* The value that gives back what the game did before the setting existed: off,
 * for a setting that switches a later behaviour on.
 *
 * Fixtures measure from there. A test about one of the Auto camera's later
 * behaviours switches the others to this value, so it says what it measures and
 * does not move when one of them ships on by default; `settings_before cam_`
 * does that from the rows rather than from a list each new setting has to be
 * added to by hand. With no prefix, `settings_before` sets every row and the
 * game is the original's.
 *
 * Left out of a row, it is zero: the row has none. That is right for a setting
 * the 1997 game already had, for one that only tunes another, and for one with
 * nothing to switch off (the window, vsync). There is no value that would be
 * safe to assume instead.
 *
 * Leaving it out and deciding there is none read the same here, so every row
 * says which it is: SETTING_BEFORE(v) or SETTING_BEFORE_NONE. A new setting that
 * switched a behaviour on and forgot would stay on in every fixture and in the
 * original's settings, and nothing would fail. scripts/ci/check-settings-before.py
 * holds every row to it. */
typedef struct {
    S32 has; /* 0: no value from before the setting */
    S32 value;
} T_SETTING_BEFORE;

/* What a replay does with a row its recording does not carry.
 *
 * Left out of a row, it keeps the player's value: a recording made before the
 * header carried every row may have run on either value, so there is none it
 * would be safe to put in its place (CONTROL.CPP, Control_InstallSettings).
 *
 * SETTING_ABSENT_BEFORE is for a row added after the header carried every row:
 * a recording without it was made before it existed, so it ran as the row's
 * value from before, and the replay borrows that. The row must say its value
 * from before. */
typedef enum {
    SETTING_ABSENT_KEEP = 0, /* keep the player's value */
    SETTING_ABSENT_BEFORE    /* replay at the row's value from before */
} T_SETTING_ABSENT;

/* Unformatted: clang-format 18.1.3 (CI) and 18.1.8 disagree on a braced macro body. */
// clang-format off
#define SETTING_BEFORE(v) {1, (v)}
#define SETTING_BEFORE_NONE {0, 0}
// clang-format on

/* Tagged so a header that only hands out a pointer to a table can say
 * `struct T_SETTING;` instead of including this file. */
typedef struct T_SETTING {
    const char *key;    /* lba2.cfg key; NULL if this surface does not persist it */
    const char *legacy; /* older key to fall back to when `key` is absent; NULL if none */
    const char *cvar;   /* console name; NULL if it is not exposed there */
    S32 *value;         /* the live global the module owns */
    T_SETTING_TYPE type;
    S32 def; /* default when the cfg has no entry */
    S32 min;
    S32 max;
    /* Per-run overrides. A flag that says "this run only" must not leave its
     * value behind for the next one, so `stored` keeps what the cfg held and the
     * writer persists that instead whenever the live value is still the one the
     * flag forced. Both NULL for a setting no flag can override.
     *
     * A row that also tracks its source answers this exactly: the run set it or
     * it did not, whatever the values happen to be. Without one the comparison
     * falls back to the value, which cannot tell setting a value by hand from
     * never touching it when the two agree. */
    S32 *stored;
    T_SETTING_FORCED_FN forced;
    T_SETTING_APPLY_FN on_change; /* told the new value after a runtime write; NULL if nothing to do */
    T_SETTING_SOURCE *source;     /* where the live value came from; NULL to not track it */
    const char *help;             /* console help text */
    T_SETTING_RECORD record;      /* left out of a row, it is recorded; see above */
    T_SETTING_BEFORE before;      /* left out of a row, it has none; a cam_ row must say; see above */
    T_SETTING_ABSENT absent;      /* left out of a row, a replay keeps the player's value; see above */
} T_SETTING;

/* Store a value into a setting and tell its owner, which is what "setting" a
 * setting means at runtime. One place, so every writer coerces and notifies
 * alike rather than each remembering both halves.
 *
 * The hook is handed the stored value, not the one that arrived, so it sees what
 * the setting actually holds after coercion. A hook that was told the raw value
 * would apply something the setting does not hold.
 *
 * Deliberately not used by Settings_ReadConfig. At boot the table is read before
 * the subsystems a hook would talk to are up, and the boot path already applies
 * what it needs once the whole table is in. Firing there would call into a
 * driver that does not exist yet, to no purpose. */
static inline void Settings_Apply(const T_SETTING *s, S32 value);

/* What the cfg said, turned into what the setting may hold. The one place a
 * range is enforced, and the only part of this file free of engine state, so the
 * host test in tests/settings covers it without booting anything.
 *
 * Worth having covered: reducing these four rules to two silently moved six
 * settings to a different value on an out-of-range cfg, and no oracle that reads
 * back a cfg the engine itself wrote can see that, because those values are all
 * in range by construction. */
static inline S32 Settings_Coerce(const T_SETTING *s, S32 value) {
    switch (s->type) {
    case SETTING_TRUTHY:
        return value ? 1 : 0;

    case SETTING_RAW:
        return value;

    case SETTING_OR_DEFAULT:
        if (value >= s->min && value <= s->max)
            return value;
        /* Falling back to a default the row itself puts out of range would hand
         * back exactly the kind of value this rule exists to refuse, so the
         * default is held to the same bounds. A row declared that way is a
         * mistake; this contains it rather than propagating it. */
        if (s->def < s->min)
            return s->min;
        if (s->def > s->max)
            return s->max;
        return s->def;

    case SETTING_CLAMP:
    default:
        if (value < s->min)
            value = s->min;
        if (value > s->max)
            value = s->max;
        return value;
    }
}

static inline void Settings_Apply(const T_SETTING *s, S32 value) {
    *s->value = Settings_Coerce(s, value);
    /* Recorded before the hook runs, so a hook that reads the source sees the
       write it is being told about rather than the one before it. */
    if (s->source != NULL)
        *s->source = SETTING_FROM_RUNTIME;
    if (s->on_change != NULL)
        s->on_change(*s->value);
}

/* Step a row from `from` to its next value (dir > 0) or the one before (dir < 0),
 * wrapping at its range, as a menu row does. `in_use`, for an owner that may refuse
 * a value it was told (NULL otherwise), says what it took: a refused value is
 * stepped past, so the row ends on one the owner uses, and neither shows nor keeps
 * one it does not. */
static inline void Settings_Step(const T_SETTING *s, S32 from, S32 dir, S32 (*in_use)(void)) {
    S32 value = from;
    S32 tries;

    for (tries = s->min; tries <= s->max; tries++) {
        if (dir < 0)
            value = value <= s->min ? s->max : value - 1;
        else
            value = value >= s->max ? s->min : value + 1;
        Settings_Apply(s, value);
        if (in_use == NULL || in_use() == value)
            return;
    }
}

/* Settings_Step forward: Enter on today's menu rows. */
static inline void Settings_Cycle(const T_SETTING *s, S32 from, S32 (*in_use)(void)) {
    Settings_Step(s, from, 1, in_use);
}

/* Set a row to its value from before it existed, as the console would set it.
 * Returns 0, touching nothing, for a row that has none. */
static inline S32 Settings_ApplyBefore(const T_SETTING *s) {
    if (!s->before.has)
        return 0;
    Settings_Apply(s, s->before.value);
    return 1;
}

/* Which value to persist for a setting a flag may be forcing this run: the
 * stored preference while the live value is still the one the flag forced,
 * otherwise the live value, because then something changed it on purpose.
 * `forced` is -1 for a run that did not use the flag.
 *
 * Header-side and free of engine state for the same reason as the coercion
 * above: this is the rule that decides whether `--fixed-timestep 100` or
 * `LBA2_TEXFILTER=2` leaks permanently into a player's lba2.cfg, and getting it
 * backwards is invisible to any check that reads back a cfg the engine wrote. */
static inline S32 Settings_ValueToPersist(S32 live, S32 stored, S32 forced) {
    return (forced >= 0 && live == forced) ? stored : live;
}

/* Record that this run set a setting, for a writer that does not go through
 * Settings_Apply. The console exposes some settings as commands rather than as
 * cvars, because they take words rather than numbers, and those assign the live
 * value themselves. Without this they would look untouched to the rule below and
 * a forced run would put the player's old value back over the player's own
 * choice. */
static inline void Settings_MarkSetThisRun(T_SETTING_SOURCE *source) {
    if (source != NULL)
        *source = SETTING_FROM_RUNTIME;
}

/* What a row persists, given where its live value came from.
 *
 * The rule the value comparison was reaching for: a run that set the value keeps
 * it, a run that merely inherited one does not. Only the flag case needs the
 * source to decide, which is why a row without one still gets the old answer
 * rather than a worse one.
 *
 * A value from the game data's config is returned as it stands: whether to write
 * it at all is Settings_WriteConfig's question, not this one's. */
static inline S32 Settings_ValueToPersistFrom(S32 live, S32 stored, S32 forced, T_SETTING_SOURCE source) {
    if (forced < 0)
        return live; /* no flag touched it */
    if (live != forced)
        return live; /* moved off what the flag forced, so the run changed it */
    /* Sitting on the forced value, which is the case the value cannot answer:
       either the run set it there or nothing touched it. Only here does the
       source decide, which keeps this a refinement of the comparison rather than
       a replacement for it. A writer that assigns the global without marking the
       run therefore behaves exactly as it did before, rather than losing its
       change. */
    return (source == SETTING_FROM_RUNTIME) ? live : stored;
}

/* Append a `settings.<key>=<value>` line to `out` for every recorded row that
 * names a cfg key, starting at `*at` and moving it past what was written. The
 * key is the lba2.cfg spelling, so a replay that disagrees names the line the
 * player would edit. A row with no key is a console-only alias of a setting
 * some other row persists, and is carried there.
 *
 * Returns 0 if `out` was too small. What fitted stays written, and `*at` is
 * left where it was before the line that did not fit. */
static inline S32 Settings_DescribeRecorded(const T_SETTING *table, S32 count, char *out, size_t n, size_t *at) {
    S32 i;

    for (i = 0; i < count; i++) {
        const T_SETTING *s = &table[i];
        int wrote;

        if (s->key == NULL || s->record != SETTING_RECORDED)
            continue;
        if (*at >= n)
            return 0;
        wrote = snprintf(out + *at, n - *at, "settings.%s=%d\n", s->key, (int)*s->value);
        if (wrote <= 0 || (size_t)wrote >= n - *at) {
            out[*at] = 0;
            return 0;
        }
        *at += (size_t)wrote;
    }
    return 1;
}

/* Apply the cfg to every row that names a key, clamped, and note the rows the
 * game data's config gave. */
extern void Settings_ReadConfig(const T_SETTING *table, S32 count);

/* Persist every row that names a key, in table order, into the player's own file,
 * open on its own. A row a replay has borrowed persists the value it is to be given
 * back, not the borrowed one.
 *
 * A row the game data's config gave is left out while it still holds that value and
 * the player's file does not name it: an install's setting is real for the run and
 * is not the player's, and written it would outlive the install. */
extern void Settings_WriteConfig(const T_SETTING *table, S32 count);

/* A default that changed after a release had written the old one into players'
 * lba2.cfg. The writer persists every row, so the old default sits in the file
 * as if the player had chosen it, and a new default would only ever reach a
 * fresh install. `key` names the row; `was` is the default the release wrote;
 * `since` is the version of the module's marker that brought the change. */
typedef struct {
    const char *key;
    S32 was;
    S32 since;
} T_SETTING_DEFAULT_MOVE;

/* Once per cfg: when the owned file's `marker` is older than `version` (or
 * absent), every move newer than it whose row the owned file still holds at
 * `was` takes the row's current default. A value the player changed is kept,
 * and so is one an install's data layer supplied; the file cannot tell a value
 * chosen on purpose from one left alone, so an old default chosen on purpose
 * moves too, once. Call after Settings_ReadConfig; the caller writes `marker`
 * as `version` with the rows, so the next boot moves nothing.
 *
 * Returns how many rows moved. */
extern S32 Settings_MoveDefaults(const T_SETTING *table, S32 count, const char *marker, S32 version,
                                 const T_SETTING_DEFAULT_MOVE *moves, S32 moveCount);

/* Register every row that names a cvar, carrying its range to the console. */
extern void Settings_RegisterCvars(const T_SETTING *table, S32 count);

/* A replay borrows the settings its recording was made under, and gives the
 * player's own back when it ends, the way it already borrows the key tables.
 *
 * Settings_Borrow stores `value`, coerced, and tells the row's owner; the first
 * borrow of a row keeps what it held, and a second keeps the first's. Returns 0
 * if no more rows can be borrowed. Settings_ReturnBorrowed puts every borrowed
 * row back and tells the owners.
 *
 * The cfg writer persists the kept value of a borrowed row, so a run that writes
 * lba2.cfg mid-replay (the options menu, the resolution switch) leaves the
 * player's settings in it. On the way out the recorder's exit handler returns
 * the borrow first: TheEndInfo, which writes the cfg, is registered with atexit
 * at boot and the recorder's handler after it, and atexit runs them in reverse.
 * The writer's check covers that order changing. A crash writes nothing. */
extern S32 Settings_Borrow(const T_SETTING *s, S32 value);
extern void Settings_ReturnBorrowed(void);

/* For a row the recording does not carry and that says SETTING_ABSENT_BEFORE:
 * borrow its value from before, marked as borrowed because the recording
 * predates the row. Returns 0 if the row has no value from before or no more
 * rows can be borrowed. Settings_BorrowedAbsent says whether a row is borrowed
 * that way now, for an owner whose rows are overridden by another row the
 * recording may well carry: the retail fixes and their master row. */
extern S32 Settings_BorrowAbsent(const T_SETTING *s);
extern S32 Settings_BorrowedAbsent(const T_SETTING *s);

/* Non-zero while Settings_Borrow or Settings_ReturnBorrowed is calling a row's
 * on_change. A hook that writes another setting checks it: the borrow installs
 * and gives back only the rows it borrowed, so a second row the hook wrote would
 * keep the recording's effect after the replay and be persisted to lba2.cfg as
 * the player's choice. The retail-fix rows are the case (RETAILFIX.CPP): a fix's
 * row switches the master row to Custom, which a replay must not do. */
extern S32 Settings_Borrowing(void);

#endif /* SETTINGS_H */
