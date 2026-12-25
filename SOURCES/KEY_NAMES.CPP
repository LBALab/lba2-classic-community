#include "KEY_NAMES.H"

#include <SYSTEM/KEYBOARD_KEYS.H>

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// clang-format off: rows by block of the keyboard, not one a line, and macros of braces.
#define KEY(name) {#name, PLATFORM_SCANCODE_##name}
#define DIGIT(digit) {"KEY_" #digit, PLATFORM_SCANCODE_##digit}
#define PAD(name) {"PAD_" #name, K_GAMEPAD_##name}

static const struct {
    const char *name;
    U32 scancode;
} s_keyNames[] = {
    {"NONE", 0},

    KEY(A), KEY(B), KEY(C), KEY(D), KEY(E), KEY(F), KEY(G), KEY(H), KEY(I),
    KEY(J), KEY(K), KEY(L), KEY(M), KEY(N), KEY(O), KEY(P), KEY(Q), KEY(R),
    KEY(S), KEY(T), KEY(U), KEY(V), KEY(W), KEY(X), KEY(Y), KEY(Z),

    DIGIT(1), DIGIT(2), DIGIT(3), DIGIT(4), DIGIT(5),
    DIGIT(6), DIGIT(7), DIGIT(8), DIGIT(9), DIGIT(0),

    KEY(RETURN), KEY(ESCAPE), KEY(BACKSPACE), KEY(TAB), KEY(SPACE),
    KEY(MINUS), KEY(EQUALS), KEY(LEFTBRACKET), KEY(RIGHTBRACKET), KEY(BACKSLASH),
    KEY(NONUSHASH), KEY(SEMICOLON), KEY(APOSTROPHE), KEY(GRAVE),
    KEY(COMMA), KEY(PERIOD), KEY(SLASH), KEY(NONUSBACKSLASH), KEY(CAPSLOCK),

    KEY(F1), KEY(F2), KEY(F3), KEY(F4), KEY(F5), KEY(F6),
    KEY(F7), KEY(F8), KEY(F9), KEY(F10), KEY(F11), KEY(F12),
    KEY(F13), KEY(F14), KEY(F15), KEY(F16), KEY(F17), KEY(F18),
    KEY(F19), KEY(F20), KEY(F21), KEY(F22), KEY(F23), KEY(F24),

    KEY(PRINTSCREEN), KEY(SCROLLLOCK), KEY(PAUSE),
    KEY(INSERT), KEY(HOME), KEY(PAGEUP), KEY(DELETE), KEY(END), KEY(PAGEDOWN),
    KEY(RIGHT), KEY(LEFT), KEY(DOWN), KEY(UP),

    KEY(NUMLOCKCLEAR), KEY(KP_DIVIDE), KEY(KP_MULTIPLY), KEY(KP_MINUS), KEY(KP_PLUS),
    KEY(KP_ENTER), KEY(KP_1), KEY(KP_2), KEY(KP_3), KEY(KP_4), KEY(KP_5),
    KEY(KP_6), KEY(KP_7), KEY(KP_8), KEY(KP_9), KEY(KP_0), KEY(KP_PERIOD),
    KEY(KP_EQUALS), KEY(KP_LESS), KEY(KP_DECIMAL),

    KEY(LCTRL), KEY(LSHIFT), KEY(LALT), KEY(LGUI),
    KEY(RCTRL), KEY(RSHIFT), KEY(RALT), KEY(RGUI), KEY(APPLICATION), KEY(POWER),

    PAD(A), PAD(B), PAD(X), PAD(Y), PAD(BACK), PAD(GUIDE), PAD(START),
    PAD(LSTICK_BTN), PAD(RSTICK_BTN), PAD(LSHOULDER), PAD(RSHOULDER),
    PAD(DPAD_UP), PAD(DPAD_DOWN), PAD(DPAD_LEFT), PAD(DPAD_RIGHT),
    PAD(LSTICK_UP), PAD(LSTICK_DOWN), PAD(LSTICK_LEFT), PAD(LSTICK_RIGHT),
    PAD(RSTICK_UP), PAD(RSTICK_DOWN), PAD(RSTICK_LEFT), PAD(RSTICK_RIGHT),
    PAD(LTRIGGER), PAD(RTRIGGER),

    /* Second names, after the first ones: a scancode is written as the first it meets. */
    {"ESC", K_ESC}, {"ENTER", K_ENTER}, {"NUMLOCK", K_NUMLOCK},
};
// clang-format on

#define NB_KEY_NAMES (sizeof(s_keyNames) / sizeof(s_keyNames[0]))

static int name_char(char c) {
    return c == '-' ? '_' : toupper((unsigned char)c);
}

static S32 same_name(const char *a, const char *b) {
    while (*a && name_char(*a) == name_char(*b)) {
        a++;
        b++;
    }
    return *a == '\0' && *b == '\0';
}

const char *KeyNames_FromScancode(U32 scancode) {
    for (size_t i = 0; i < NB_KEY_NAMES; i++)
        if (s_keyNames[i].scancode == scancode)
            return s_keyNames[i].name;
    return NULL;
}

S32 KeyNames_ToScancode(const char *name, U32 *scancode) {
    for (size_t i = 0; i < NB_KEY_NAMES; i++)
        if (same_name(name, s_keyNames[i].name)) {
            *scancode = s_keyNames[i].scancode;
            return TRUE;
        }
    return FALSE;
}

/* The whole of `text` as a number no smaller than 0, or -1. */
static long whole_number(const char *text, int base) {
    char *end = NULL;
    const long value = strtol(text, &end, base);
    return end != text && *end == '\0' && value >= 0 ? value : -1;
}

S32 KeyNames_ParseValue(const char *text, U32 limit, U32 *scancode) {
    char token[32];
    size_t len = 0;
    U32 named;
    long value;

    while ((U8)text[len] > ' ')
        len++;
    if (len >= sizeof token)
        return FALSE;
    memcpy(token, text, len);
    token[len] = '\0';

    /* Names first: H is a key, and no name reads as a number. */
    if (KeyNames_ToScancode(token, &named)) {
        value = (long)named;
    } else if (len > 1 && toupper((unsigned char)token[len - 1]) == 'H') {
        token[len - 1] = '\0';
        value = whole_number(token, 16);
    } else {
        value = whole_number(token, 10);
    }

    if (value < 0 || value >= (long)limit)
        return FALSE;
    *scancode = (U32)value;
    return TRUE;
}

void KeyNames_FormatValue(char *out, S32 size, U32 scancode) {
    const char *name = KeyNames_FromScancode(scancode);
    if (name)
        snprintf(out, (size_t)size, "%u ; %s", (unsigned)scancode, name);
    else
        snprintf(out, (size_t)size, "%u", (unsigned)scancode);
}
