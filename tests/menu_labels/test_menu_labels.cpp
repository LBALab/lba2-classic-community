/* Host contract test for the localized menu-string table
 * (LocalizedMenuLabels, made from SOURCES/MENU_LABELS.TSV by cmake/gen_menu_text.cmake).
 *
 * The table is one row per label, each row holding its own enum id plus the six
 * translations. This links the real shipped table (not a copy) and pins the
 * three ways it can silently go wrong:
 *
 *   1. Misalignment. A row inserted at the wrong position shifts every later
 *      label's text (Resolution renders "Vsync ON", ...). Counts still match and
 *      nothing is NULL, so only the per-row id catches it: id must equal index.
 *
 *   2. Missing translation. C++ brace elision quietly fills a short row with
 *      NULL; GetLocalizedMenuLabel() then hands that NULL to CopyUtf8ToCp850().
 *      The compiler only errors on too MANY initializers, never too few.
 *
 *   3. Format-specifier drift. Several labels are printf formats fed to
 *      FormatUtf8ToCp850(dst, 256, label, args...). A translation that changes,
 *      drops or reorders a specifier -- "%s" where the caller passes an unsigned
 *      -- is undefined behaviour, not a typo. Every language in a row must carry
 *      the same specifier sequence as English.
 *
 *   4. One English, two meanings. The new menu finds a label by its English
 *      (Lang_Label, SOURCES/OPTIONS/OPTIONS_UI.CPP) and takes the first row that
 *      has it, so two rows with the same English must read the same in every
 *      language. A row that means something else keeps a prefix before its English
 *      ("legend|Back", "fix_retail|No").
 */

#include "MENU_LABELS.H"

#include <cstdio>
#include <cstring>

/* Mirrors the language order documented in MENU_LABELS.H (lang[] index). Used
 * only to name the offending column in failure output. */
static const char *kLangName[MENU_LANGUAGE_COUNT] = {
    "EN", "FR", "DE", "ES", "IT", "PT"};

static int failures = 0;

/* Reduce a printf format to its conversion sequence: "Now running at %ux%u." ->
 * "uu", "Revert (%d)" -> "d", "Vsync ON" -> "". A literal "%%" contributes
 * nothing. Flags/width/precision/length are skipped; the conversion char is what
 * determines how the vararg is read, so that is what must match. */
static void specifierSeq(const char *s, char *out, size_t outSize) {
    size_t n = 0;
    for (const char *p = s; *p != '\0'; p++) {
        if (*p != '%') {
            continue;
        }
        p++;
        if (*p == '\0') {
            break;
        }
        if (*p == '%') { /* literal percent, consumes no argument */
            continue;
        }
        while (*p != '\0' && std::strchr("-+ #0123456789.*hlLjzt", *p) != NULL) {
            p++;
        }
        if (*p == '\0') {
            break;
        }
        if (n + 1 < outSize) {
            out[n++] = *p;
        }
    }
    out[n] = '\0';
}

int main() {
    for (int i = 0; i < MENU_LABEL_COUNT; i++) {
        const struct MenuLabelRow *row = &LocalizedMenuLabels[i];

        /* 1. Misalignment guard. */
        if ((int)row->id != i) {
            std::printf("FAIL row %d: id is %d, expected %d "
                        "(rows out of enum order -- every later label renders the wrong string)\n",
                        i, (int)row->id, i);
            failures++;
            continue; /* the row's contents belong to a different label; don't cascade */
        }

        /* 2. Every translation present. */
        int rowComplete = 1;
        for (int lang = 0; lang < MENU_LANGUAGE_COUNT; lang++) {
            const char *s = row->lang[lang];
            if (s == NULL) {
                std::printf("FAIL row %d lang %d (%s): NULL (missing translation)\n",
                            i, lang, kLangName[lang]);
                failures++;
                rowComplete = 0;
            } else if (s[0] == '\0') {
                std::printf("FAIL row %d lang %d (%s): empty string\n",
                            i, lang, kLangName[lang]);
                failures++;
                rowComplete = 0;
            }
        }
        if (!rowComplete) {
            continue;
        }

        /* 3. printf specifiers identical across the row (English is the anchor). */
        char want[16];
        specifierSeq(row->lang[0], want, sizeof want);
        for (int lang = 1; lang < MENU_LANGUAGE_COUNT; lang++) {
            char got[16];
            specifierSeq(row->lang[lang], got, sizeof got);
            if (std::strcmp(want, got) != 0) {
                std::printf("FAIL row %d lang %d (%s): specifiers \"%s\" != EN \"%s\"\n"
                            "     EN: %s\n     %s: %s\n",
                            i, lang, kLangName[lang], got, want,
                            row->lang[0], kLangName[lang], row->lang[lang]);
                failures++;
            }
        }
    }

    /* 4. Rows sharing an English share every translation. */
    for (int i = 0; i < MENU_LABEL_COUNT; i++) {
        for (int j = i + 1; j < MENU_LABEL_COUNT; j++) {
            const struct MenuLabelRow *a = &LocalizedMenuLabels[i];
            const struct MenuLabelRow *b = &LocalizedMenuLabels[j];
            if (a->lang[0] == NULL || b->lang[0] == NULL || std::strcmp(a->lang[0], b->lang[0]) != 0) {
                continue;
            }
            for (int lang = 1; lang < MENU_LANGUAGE_COUNT; lang++) {
                if (a->lang[lang] != NULL && b->lang[lang] != NULL &&
                    std::strcmp(a->lang[lang], b->lang[lang]) != 0) {
                    std::printf("FAIL rows %d and %d share the English \"%s\" but read \"%s\" and \"%s\" in %s "
                                "(found by its English, the first row wins)\n",
                                i, j, a->lang[0], a->lang[lang], b->lang[lang], kLangName[lang]);
                    failures++;
                }
            }
        }
    }

    /* The table's width against the engine's language count (NB_LANGUAGES) is a
     * compile-time check in GAMEMENU.CPP, not here: this test deliberately links
     * MENU_LABELS.CPP alone, so it cannot see the engine's constant. All it can
     * pin is that kLangName above still describes every column. */
    if ((int)(sizeof kLangName / sizeof kLangName[0]) != MENU_LANGUAGE_COUNT) {
        std::printf("FAIL: kLangName has %d entries, MENU_LANGUAGE_COUNT is %d\n",
                    (int)(sizeof kLangName / sizeof kLangName[0]), MENU_LANGUAGE_COUNT);
        failures++;
    }

    if (failures != 0) {
        std::printf("test_menu_labels: %d check(s) FAILED\n", failures);
        return 1;
    }
    std::printf("test_menu_labels: ok (%d labels x %d languages, ids aligned, "
                "specifiers consistent, one meaning per English)\n",
                (int)MENU_LABEL_COUNT, MENU_LANGUAGE_COUNT);
    return 0;
}
