#include <SYSTEM/KEYBOARD.H>

#include <SYSTEM/EVENTS.H>
#include <SYSTEM/INPUT_FLOW.H>

#include <PLATFORM/PLATFORM.H>
#include <stdio.h>
#include <string.h>

// -----------------------------------------------------------------------------
#ifdef __cplusplus
extern "C" {
#endif

// -----------------------------------------------------------------------------
#define KeyBit(x) ((x) < 256 ? 0x80 : (1 << ((x) & 7)))
#define KeyIndex(x) ((x) < 256 ? (x) : 256 - 32 + ((x) >> 3))

// --- Public state ------------------------------------------------------------
S32 AsciiMode = FALSE;
S32 Key;
U8 TabKeys[TABKEYS_NUM_KEYS];

// Last-input-wins device flag: 1 = the most recent input was a physical
// keyboard key-down, 0 = anything else (mouse, gamepad, touch). Read by the
// save menu to offer text entry only when a real keyboard is in use. Declared
// extern in SOURCES/C_EXTERN.H. Defined here (rather than SOURCES/GLOBAL.CPP)
// so the symbol lives in libsys.a, which every test binary links; otherwise
// tests that pull libsys.a but not the SOURCES objects fail to link the
// HandleEventsXxx consumers below.
S32 LastInputWasKeyboard = 0;

// 1 = the most recent user input was a finger on the touchscreen. Lives beside
// LastInputWasKeyboard, and here for the same libsys.a linkage reason, but
// answers a different question: that flag cannot tell a pad from a finger,
// because both leave it 0. The touch overlay needs to, so that a pad clipped to
// a phone takes the on-screen pills away and a finger brings them back.
//
// Deliberately NOT cleared by the mouse: SDL synthesises mouse events from
// touch by default, so a mouse-side clear would cancel every touch the instant
// it arrived.
S32 LastInputWasTouch = 0;

// Weak hook for virtual-input sources (touch overlay, etc.) to re-apply
// their key states after UpdateKeyboardState clears TabKeys[0..255].
void ApplyVirtualKeys(void);
__attribute__((weak)) void ApplyVirtualKeys(void) {}

// Weak hook for the control harness to hold a key down, on the same terms.
// Separate from ApplyVirtualKeys so the touch overlay and the harness do not
// have to know about each other; both run before the CheckKey scan below, so
// either can put a key into this frame's state.
//
// This is the only injection point that a modal loop sees. The `input` timeline
// ORs its mask into Input from MainLoop (PERSO.CPP), which a menu or dialogue
// spinning in its own MyGetInput loop never reaches; every one of those loops
// does pass through here.
//
// Keys are what it was named for and no longer all it carries: the harness's
// mouse and right stick ride the same hook, because they want the same clock
// (one application per poll) and the same window (after the devices have been
// sampled and cleared, before anything reads them). Kept under the old name
// rather than renamed, since the name is quoted across the input plans and the
// recording research as the seam they were written against.
void ApplyHarnessKeys(void);
__attribute__((weak)) void ApplyHarnessKeys(void) {}

/* Session recording (docs/RECORDING.md). Weak so libsys.a
   still links into the host tests, which have no recorder. */
void Record_PollHook(void);
__attribute__((weak)) void Record_PollHook(void) {}

// --- Private functions -------------------------------------------------------
void UpdateKeyboardState() {
    ManageEvents();

    Key = 0;
    memset(TabKeys, 0, 256);

    g_platform.events.pump();
    const U8 *keystate = g_platform.input.keyboard_state();
    for (int keyIndex = 0; keyIndex < PLATFORM_SCANCODE_COUNT; keyIndex++) {
        if (keystate[keyIndex]) {
            TabKeys[KeyIndex(keyIndex)] |= KeyBit(keyIndex);

            if (Key == 0) {
                Key = keyIndex;
            }
        }
    }

    /* Boundary 1's state side, taken here rather than after the two hooks
       below: they put keys into TabKeys that no SDL event produced, and those
       would read as presses the event side had lost. */
    InputFlow_NotePollSampled(TabKeys);

    ApplyVirtualKeys();
    ApplyHarnessKeys();
    /* The session recorder, on the same terms as the two hooks above. */
    Record_PollHook();

    /* Boundary 2's key side, after the hooks: an injected key is a real key as
       far as the binding table is concerned. That includes a replayed one, which
       is why this comes after the recorder rather than before it: a replay puts
       the file's keys here, and the count has to be of what the game will read. */
    InputFlow_NotePollFinal(TabKeys);
}

// --- Initialization ----------------------------------------------------------
void InitKeyboard() {
    // Empty
}

void EndKeyboard() {
    // Empty
}

// --- Interface ---------------------------------------------------------------
/* The character behind the last poll's first held key, once per press.
 *
 * Reads `Key` rather than SDL's array again: it is the same first-held scancode,
 * off the same array, scanned in the same order, so a player at a keyboard is
 * answered exactly as before. What changes is everything that puts a key there
 * without a device. Whatever writes `Key` reaches the screens that read
 * characters, and a replayed recording and the control harness both do -- which
 * is what a reader of its own made unreachable. Not every injector does: the
 * touch overlay writes TabKeys and leaves `Key` alone, and a pad button never
 * becomes a scancode at all, so those two still cannot type.
 *
 * THE RULE FOR A NEW CALLER: this reads the sample and does not take it, so call
 * it only from a frame that has polled -- one that reaches MyGetInput, or one
 * that calls ManageKeyboard itself. A loop that does neither reads one sample
 * for as long as it runs, which for `while (GetAscii())` is forever. That shape
 * is not hypothetical: `InputString` (LIB386/MENU/MENUFUNC.CPP) is written that
 * way already, and is saved only by not being linked.
 *
 * Taking the poll here instead was tried and reverted. It consumes a recorded
 * poll wherever a character is read, and cheat-code entry already sits inside a
 * frame that polled; the second poll consumed the stream faster than the session
 * that wrote it, so a replayed menu closed sooner than it had live and every
 * actor came out 128 ms behind. A poll is a unit of the recording, so adding one
 * anywhere a recording already covers rewrites what that recording means. The
 * screen that has no poll of its own takes one for itself instead
 * (`InputPlayerName`, SOURCES/GAMEMENU.CPP), which is the only place one is
 * genuinely missing.
 *
 * A held key still yields one character: the edge is remembered rather than read
 * off the device, because a poll cannot tell a key held from a key struck again
 * on the next frame. */
S32 GetAscii() {
    static U32 lastReturnedAscii = 0;

    ManageEvents();

    if (Key) {
        U32 asciiValue = g_platform.input.keycode(Key, PLATFORM_KMOD_NONE);

        if (lastReturnedAscii == asciiValue) {
            return 0;
        }

        lastReturnedAscii = asciiValue;
        return asciiValue;
    }

    lastReturnedAscii = 0;

    return 0;
}

S32 GetKeyAscii(U32 key) {
    const S32 code = (S32)g_platform.input.keycode((S32)key, PLATFORM_KMOD_NONE);

    if (code >= 'a' && code <= 'z' && (CheckKey(PLATFORM_SCANCODE_LSHIFT) || CheckKey(PLATFORM_SCANCODE_RSHIFT)))
        return code - 'a' + 'A';
    return code;
}

S32 CheckKey(U32 key) {
    return ((key) < 256 ? TabKeys[(key)] & 0x80
                        : TabKeys[256 - 32 + ((key) >> 3)] & (1 << ((key) & 7)));
}

void GetKeyScancodeName(char *string, U8 strMaxLen, U32 scanCode) {
    const char *name = g_platform.input.scancode_name((S32)scanCode);
    snprintf(string, strMaxLen, "%s", name);
}

void ManageKeyboard() {
    UpdateKeyboardState();
}

void HandleEventsKeyboard(const PlatformEvent *event) {
    // Keyboard state is read through the platform snapshot in UpdateKeyboardState;
    // we don't consume key events to drive TabKeys. The one thing we do here
    // is sample PLATFORM_EVENT_KEY_DOWN to maintain the "last input was keyboard"
    // signal: a real key-down is unambiguous evidence the user is on a
    // physical keyboard, in a way that polled state isn't (polled state reads
    // "down" on every frame a held key is depressed). The touch overlay pokes
    // TabKeys directly and never reaches here, so touch never counts as
    // keyboard.
    const PlatformEvent *ev = event;
    if (ev->type == PLATFORM_EVENT_KEY_DOWN) {
        LastInputWasKeyboard = 1;
        LastInputWasTouch = 0;
    }

    /* Boundary 1's event side. Auto-repeat is excluded: a held key repeats at
       the desktop's rate and none of those repeats is a press, so counting them
       would swamp the one number this boundary exists to produce. */
    if (ev->type == PLATFORM_EVENT_KEY_DOWN && !ev->key.repeat)
        InputFlow_NoteKeyEvent(TRUE);
    else if (ev->type == PLATFORM_EVENT_KEY_UP)
        InputFlow_NoteKeyEvent(FALSE);
}

// =============================================================================
#ifdef __cplusplus
}
#endif
