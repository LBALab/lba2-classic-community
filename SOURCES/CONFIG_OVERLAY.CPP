/* autoexec.cfg's settings last only for the run. See CONFIG_OVERLAY.H. */

#include "CONFIG_OVERLAY.H"

#include <ctype.h>
#include <string.h>

typedef struct {
    char key[CONFIG_OVERLAY_KEY_MAX];
    char value[CONFIG_OVERLAY_VALUE_MAX];
} T_OVERLAY_PAIR;

typedef struct {
    char key[CONFIG_OVERLAY_KEY_MAX];
    int has_kept; /* the file held the key before autoexec changed it */
    char kept[CONFIG_OVERLAY_VALUE_MAX];
    char now[CONFIG_OVERLAY_VALUE_MAX]; /* what autoexec set */
} T_OVERLAY_ENTRY;

static T_OVERLAY_PAIR s_capture[2][CONFIG_OVERLAY_MAX_CAPTURE];
static int s_captured[2] = {0, 0};
static int s_capturing = -1; /* which render, or -1 */
static int s_capture_overflow[2] = {0, 0};
static int s_suppress = 0;
static T_OVERLAY_ENTRY s_entries[CONFIG_OVERLAY_MAX_KEYS];
static int s_entry_count = 0;

static void copy_str(char *dst, size_t cap, const char *src) {
    strncpy(dst, src, cap - 1);
    dst[cap - 1] = '\0';
}

/* DefFile finds a key whatever its case (DEFFILE.CPP), so the overlay matches the
   same way, or a writer spelling a key differently would get past it. */
static int key_eq(const char *a, const char *b) {
    while (*a && *b && tolower((unsigned char)*a) == tolower((unsigned char)*b)) {
        a++;
        b++;
    }
    return tolower((unsigned char)*a) == tolower((unsigned char)*b);
}

static int fits(const char *key, const char *value) {
    return strlen(key) < CONFIG_OVERLAY_KEY_MAX && strlen(value) < CONFIG_OVERLAY_VALUE_MAX;
}

static const T_OVERLAY_PAIR *capture_find(int which, const char *key) {
    int i;
    for (i = 0; i < s_captured[which]; i++) {
        if (key_eq(s_capture[which][i].key, key))
            return &s_capture[which][i];
    }
    return NULL;
}

static T_OVERLAY_ENTRY *entry_find(const char *key) {
    int i;
    for (i = 0; i < s_entry_count; i++) {
        if (key_eq(s_entries[i].key, key))
            return &s_entries[i];
    }
    return NULL;
}

T_DEFFILE_WRITE ConfigOverlay_Filter(const char *ident, const char *string, const char **replacement) {
    if (ident == NULL || string == NULL)
        return DEFFILE_WRITE_AS_IS;

    if (s_capturing >= 0) {
        int w = s_capturing;
        T_OVERLAY_PAIR *p = (T_OVERLAY_PAIR *)capture_find(w, ident);
        if (!fits(ident, string)) {
            s_capture_overflow[w] = 1;
            return DEFFILE_WRITE_SKIP;
        }
        if (p == NULL) {
            if (s_captured[w] >= CONFIG_OVERLAY_MAX_CAPTURE) {
                s_capture_overflow[w] = 1;
                return DEFFILE_WRITE_SKIP;
            }
            p = &s_capture[w][s_captured[w]++];
            copy_str(p->key, sizeof p->key, ident);
        }
        copy_str(p->value, sizeof p->value, string);
        return DEFFILE_WRITE_SKIP;
    }

    if (s_suppress)
        return DEFFILE_WRITE_SKIP;

    {
        const T_OVERLAY_ENTRY *e = entry_find(ident);
        if (e == NULL || strcmp(e->now, string) != 0)
            return DEFFILE_WRITE_AS_IS; /* not autoexec's, or the player moved it since */
        if (!e->has_kept)
            return DEFFILE_WRITE_SKIP;
        *replacement = e->kept;
        return DEFFILE_WRITE_REPLACE;
    }
}

void ConfigOverlay_CaptureBegin(int which) {
    if (which < 0 || which > 1)
        return;
    s_capturing = which;
    s_captured[which] = 0;
    s_capture_overflow[which] = 0;
}

void ConfigOverlay_CaptureEnd(void) {
    s_capturing = -1;
}

void ConfigOverlay_Suppress(int on) {
    s_suppress = on ? 1 : 0;
}

int ConfigOverlay_Fold(ConfigOverlay_ReportFn report) {
    int i, added = 0;

    for (i = 0; i < s_captured[1]; i++) {
        const T_OVERLAY_PAIR *after = &s_capture[1][i];
        const T_OVERLAY_PAIR *before = capture_find(0, after->key);
        T_OVERLAY_ENTRY *e;

        if (before != NULL && strcmp(before->value, after->value) == 0)
            continue; /* the command left it alone */
        e = entry_find(after->key);
        if (e != NULL) {
            /* Changed again by a later line. If it still stood at autoexec's value the
               file keeps what it kept; if not, the player moved it in between and the
               file holds their value, which is the one to keep now. */
            if (before == NULL || strcmp(before->value, e->now) != 0) {
                e->has_kept = before != NULL;
                copy_str(e->kept, sizeof e->kept, before != NULL ? before->value : "");
            }
            copy_str(e->now, sizeof e->now, after->value);
            continue;
        }
        if (s_entry_count >= CONFIG_OVERLAY_MAX_KEYS) {
            if (report != NULL)
                report(after->key, NULL, NULL);
            continue;
        }
        e = &s_entries[s_entry_count++];
        copy_str(e->key, sizeof e->key, after->key);
        e->has_kept = before != NULL;
        copy_str(e->kept, sizeof e->kept, before != NULL ? before->value : "");
        copy_str(e->now, sizeof e->now, after->value);
        added++;
        if (report != NULL)
            report(e->key, e->has_kept ? e->kept : NULL, e->now);
    }
    return added;
}

int ConfigOverlay_CaptureOverflowed(void) {
    return s_capture_overflow[0] || s_capture_overflow[1];
}

int ConfigOverlay_Count(void) {
    return s_entry_count;
}

void ConfigOverlay_ResetForTests(void) {
    s_entry_count = 0;
    s_captured[0] = s_captured[1] = 0;
    s_capture_overflow[0] = s_capture_overflow[1] = 0;
    s_capturing = -1;
    s_suppress = 0;
}
