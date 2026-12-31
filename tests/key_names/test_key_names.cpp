/* Host test: the names lba2.cfg and the console's `key` command know keys by.
 *
 * A name is part of the config file's format, so the pairs are pinned here as text
 * against plain numbers, not against the constants the table is made from: a constant
 * renamed or renumbered would agree with itself.
 *
 * Pinned beside them: that the table can be read both ways (a value written for any
 * scancode reads back as that scancode, no name twice), that a name can never be taken
 * for a number or the other way round, and what is refused.
 *
 * Lean link: only SOURCES/KEY_NAMES.CPP. No SDL calls, no game stack.
 */
#include <SYSTEM/ADELINE_TYPES.H>

#include "KEY_NAMES.H"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_failures = 0;

#define CHECK(cond, ...)                        \
    do {                                        \
        if (!(cond)) {                          \
            printf("FAIL line %d: ", __LINE__); \
            printf(__VA_ARGS__);                \
            printf("\n");                       \
            g_failures++;                       \
        }                                       \
    } while (0)

/* Past the last scancode TabKeys can hold (CONTROL_KEY_MAX_SCANCODE). */
#define LIMIT 1280u

static const struct {
    const char *name;
    U32 scancode;
} kPinned[] = {
    {"NONE", 0},
    {"RETURN", 40},
    {"ESCAPE", 41},
    {"BACKSPACE", 42},
    {"TAB", 43},
    {"SPACE", 44},
    {"MINUS", 45},
    {"EQUALS", 46},
    {"LEFTBRACKET", 47},
    {"RIGHTBRACKET", 48},
    {"BACKSLASH", 49},
    {"NONUSHASH", 50},
    {"SEMICOLON", 51},
    {"APOSTROPHE", 52},
    {"GRAVE", 53},
    {"COMMA", 54},
    {"PERIOD", 55},
    {"SLASH", 56},
    {"CAPSLOCK", 57},
    {"PRINTSCREEN", 70},
    {"SCROLLLOCK", 71},
    {"PAUSE", 72},
    {"INSERT", 73},
    {"HOME", 74},
    {"PAGEUP", 75},
    {"DELETE", 76},
    {"END", 77},
    {"PAGEDOWN", 78},
    {"RIGHT", 79},
    {"LEFT", 80},
    {"DOWN", 81},
    {"UP", 82},
    {"NUMLOCKCLEAR", 83},
    {"KP_DIVIDE", 84},
    {"KP_MULTIPLY", 85},
    {"KP_MINUS", 86},
    {"KP_PLUS", 87},
    {"KP_ENTER", 88},
    {"KP_0", 98},
    {"KP_PERIOD", 99},
    {"NONUSBACKSLASH", 100},
    {"APPLICATION", 101},
    {"POWER", 102},
    {"KP_EQUALS", 103},
    {"KP_LESS", 197},
    {"KP_DECIMAL", 220},
    {"LCTRL", 224},
    {"LSHIFT", 225},
    {"LALT", 226},
    {"LGUI", 227},
    {"RCTRL", 228},
    {"RSHIFT", 229},
    {"RALT", 230},
    {"RGUI", 231},
    {"KEY_0", 39},
    {"PAD_A", 1024},
    {"PAD_B", 1025},
    {"PAD_X", 1026},
    {"PAD_Y", 1027},
    {"PAD_BACK", 1028},
    {"PAD_GUIDE", 1029},
    {"PAD_START", 1030},
    {"PAD_LSTICK_BTN", 1031},
    {"PAD_RSTICK_BTN", 1032},
    {"PAD_LSHOULDER", 1033},
    {"PAD_RSHOULDER", 1034},
    {"PAD_DPAD_UP", 1035},
    {"PAD_DPAD_DOWN", 1036},
    {"PAD_DPAD_LEFT", 1037},
    {"PAD_DPAD_RIGHT", 1038},
    {"PAD_LSTICK_UP", 1039},
    {"PAD_LSTICK_DOWN", 1040},
    {"PAD_LSTICK_LEFT", 1041},
    {"PAD_LSTICK_RIGHT", 1042},
    {"PAD_RSTICK_UP", 1043},
    {"PAD_RSTICK_DOWN", 1044},
    {"PAD_RSTICK_LEFT", 1045},
    {"PAD_RSTICK_RIGHT", 1046},
    {"PAD_LTRIGGER", 1047},
    {"PAD_RTRIGGER", 1048},
};
#define NB_PINNED (sizeof(kPinned) / sizeof(kPinned[0]))

static int g_pinned = 0;

static void check_pair(const char *name, U32 scancode) {
    U32 got = 9999;
    const char *back = KeyNames_FromScancode(scancode);
    CHECK(KeyNames_ToScancode(name, &got) && got == scancode, "%s reads as %u, want %u", name,
          (unsigned)got, (unsigned)scancode);
    CHECK(back && !strcmp(back, name), "%u is called %s, want %s", (unsigned)scancode,
          back ? back : "nothing", name);
    g_pinned++;
}

static void check_table(void) {
    char name[16];
    for (size_t i = 0; i < NB_PINNED; i++)
        check_pair(kPinned[i].name, kPinned[i].scancode);
    for (int i = 0; i < 26; i++) {
        sprintf(name, "%c", 'A' + i);
        check_pair(name, (U32)(4 + i));
    }
    for (int i = 1; i <= 9; i++) {
        sprintf(name, "KEY_%d", i);
        check_pair(name, (U32)(29 + i));
        sprintf(name, "KP_%d", i);
        check_pair(name, (U32)(88 + i));
    }
    for (int i = 1; i <= 24; i++) {
        sprintf(name, "F%d", i);
        check_pair(name, (U32)(i <= 12 ? 57 + i : 91 + i));
    }

    /* Every name the table holds is pinned above, and none could be read as a number,
       end a value early or start a comment. */
    int named = 0;
    for (U32 sc = 0; sc < LIMIT; sc++) {
        const char *of = KeyNames_FromScancode(sc);
        if (!of)
            continue;
        named++;
        CHECK(strspn(of, "ABCDEFGHIJKLMNOPQRSTUVWXYZ_0123456789") == strlen(of) && !(of[0] >= '0' && of[0] <= '9'),
              "%s has a character the file gives a meaning of its own", of);
        const size_t len = strlen(of);
        CHECK(len == 1 || of[len - 1] != 'H' || strspn(of, "0123456789ABCDEF") != len - 1,
              "%s reads as a hexadecimal number", of);
    }
    CHECK(named == g_pinned, "%d scancodes have a name, %d are pinned", named, g_pinned);
}

/* What the writer puts in the file is what the reader gets out of it, for every
   scancode there is, named or not. */
static void check_round_trip(void) {
    char value[48];
    for (U32 sc = 0; sc < LIMIT; sc++) {
        U32 got = 9999;
        KeyNames_FormatValue(value, sizeof(value), sc);
        CHECK(KeyNames_ParseValue(value, LIMIT, &got) && got == sc, "%u, written \"%s\", reads back as %u",
              (unsigned)sc, value, (unsigned)got);
        /* The reader of every build before the names: the number is in front. */
        CHECK((U32)atoi(value) == sc, "%u is written \"%s\", which an older build reads as %d", (unsigned)sc, value,
              atoi(value));
    }

    KeyNames_FormatValue(value, sizeof(value), 82);
    CHECK(!strcmp(value, "82 ; UP"), "82 is written \"%s\"", value);
    KeyNames_FormatValue(value, sizeof(value), 0);
    CHECK(!strcmp(value, "0 ; NONE"), "0 is written \"%s\"", value);
    KeyNames_FormatValue(value, sizeof(value), 300);
    CHECK(!strcmp(value, "300"), "a scancode with no name is written \"%s\"", value);
    KeyNames_FormatValue(value, 6, 1039);
    CHECK(strlen(value) == 5, "a short buffer overran: \"%s\"", value);
}

static void accepts(const char *text, U32 want) {
    U32 got = 9999;
    CHECK(KeyNames_ParseValue(text, LIMIT, &got), "\"%s\" is refused, want %u", text, (unsigned)want);
    CHECK(got == want, "\"%s\" reads as %u, want %u", text, (unsigned)got, (unsigned)want);
}

static void refuses(const char *text, U32 limit) {
    U32 got = 9999;
    CHECK(!KeyNames_ParseValue(text, limit, &got), "\"%s\" is accepted below %u, as %u", text, (unsigned)limit,
          (unsigned)got);
    CHECK(got == 9999, "\"%s\" is refused and still wrote %u", text, (unsigned)got);
}

static void check_values(void) {
    /* Numbers, as they always were. */
    accepts("0", 0);
    accepts("82", 82);
    accepts("1024", 1024);
    accepts("1279", 1279);
    accepts("082", 82);
    accepts("52H", 0x52);
    accepts("400h", 0x400);
    accepts("E0H", 0xE0);
    accepts("82 anything", 82);
    /* A digit is a scancode, never the key it is printed on. */
    accepts("1", 1);
    accepts("KEY_1", 30);

    accepts("up", 82);
    accepts("Kp_Plus", 87);
    accepts("pad-start", 1030);
    accepts("H", 11);
    accepts("ESC", 41);
    accepts("ENTER", 40);
    accepts("NUMLOCK", 83);
    accepts("GRAVE\t", 53);

    refuses("", LIMIT);
    refuses("SPACEBAR", LIMIT);
    refuses("U", 20); /* a key, but past what the caller can take */
    refuses("PAD_START", 512);
    refuses("UP_", LIMIT);
    refuses("UPP", LIMIT);
    refuses("PAD_", LIMIT);
    refuses("82x", LIMIT);
    refuses("0x52", LIMIT);
    refuses("-1", LIMIT);
    refuses("1280", LIMIT);
    refuses("99999", LIMIT);
    refuses("4294967378", LIMIT); /* 82 past 32 bits */
    refuses("99999999999999999999999", LIMIT);
    refuses("A_NAME_LONGER_THAN_ANY_KEY_HAS_EVER_HAD", LIMIT);
}

int main(void) {
    check_table();
    check_round_trip();
    check_values();

    if (g_failures == 0) {
        printf("test_key_names: all checks passed (%d names)\n", g_pinned);
        return 0;
    }
    printf("test_key_names: %d failure(s)\n", g_failures);
    return 1;
}
