// lba2cc's answer to the host door (OPTIONS_HOST.H): keys, buttons, the pointer, the clock and
// the screen, from the engine's own input and timer. The menu prototype answers the same
// header with a host of its own (its src/host.cpp); OPTIONS_MENU.CPP and OPTIONS_DRAW.CPP do
// not know which one they run on.
//
// The menu is laid out on a canvas of its own size, drawn as large as the screen holds
// (UI_CANVAS.H): the logical screen is that canvas, the physical one ModeDesiredX x
// ModeDesiredY.
#include "OPTIONS_HOST.H"

#include "OPTIONS_ANSWER.H"
#include "../UI_CANVAS.H"
#include "OPTIONS_STICK.H"

#include "../CONSOLE/CONSOLE.H" /* Console_Open */
#include "../INPUT.H"
#include "../JOYSTICK.H" /* JoystickGetKind */

#include <SVGA/SCREEN.H>
#include <SYSTEM/ANDROID.H> /* IsAndroidTVDevice */
#include <SYSTEM/INPUT.H>   /* Input */
#include <SYSTEM/KEYBOARD.H>
#include <SYSTEM/KEYBOARD_KEYS.H>
#include <SYSTEM/MOUSE.H>
#include <SYSTEM/TIMER.H>
#include <PLATFORM/PLATFORM.H> /* g_platform */
#include <SYSTEM/WINDOW.H>     /* Window_Surface, Window_DrawableSize */

#include <string.h>

extern S32 LastInputWasKeyboard; // KEYBOARD.CPP

// The menu's keys, each with its key and the pad's buttons, as the bench maps them: A Enter,
// B Esc, X Del, Y More, Back Tab, the shoulders a window at a time, the d-pad and the left
// stick the arrows.
struct HostKey {
    U32 key, alt, pad, pad2;
};
static const HostKey kKeys[KEY_COUNT] = {
    {K_UP, K_NUMPAD_8, K_GAMEPAD_DPAD_UP, K_GAMEPAD_LSTICK_UP},
    {K_DOWN, K_NUMPAD_2, K_GAMEPAD_DPAD_DOWN, K_GAMEPAD_LSTICK_DOWN},
    {K_LEFT, K_NUMPAD_4, K_GAMEPAD_DPAD_LEFT, K_GAMEPAD_LSTICK_LEFT},
    {K_RIGHT, K_NUMPAD_6, K_GAMEPAD_DPAD_RIGHT, K_GAMEPAD_LSTICK_RIGHT},
    {K_ENTER, K_NUMPAD_ENTER, K_GAMEPAD_A, 0},
    {K_ESC, 0, K_GAMEPAD_B, 0},
    {K_TAB, 0, K_GAMEPAD_BACK, 0},
    {K_SUPPR, K_BACKSPACE, K_GAMEPAD_X, 0}, // a Mac keyboard's delete key is Backspace
    {K_F1, 0, 0, 0},
    {K_F2, 0, 0, 0},
    {K_F3, 0, 0, 0},
    {K_F4, 0, 0, 0},
    {K_F5, 0, 0, 0},
    {K_F6, 0, 0, 0},
    {K_F7, 0, 0, 0},
    {K_F8, 0, 0, 0},
    {K_F9, 0, 0, 0},
    {K_F10, 0, 0, 0},
    {K_F11, 0, 0, 0},
    {K_F12, 0, 0, 0},
    {K_1, 0, 0, 0},
    {K_2, 0, 0, 0},
    {K_3, 0, 0, 0},
    {K_4, 0, 0, 0},
    {K_5, 0, 0, 0},
    {K_6, 0, 0, 0},
    {K_7, 0, 0, 0},
    {K_8, 0, 0, 0},
    {K_9, 0, 0, 0},
    {K_0, 0, 0, 0},
    {K_PAGE_UP, 0, K_GAMEPAD_LSHOULDER, 0},
    {K_PAGE_DOWN, 0, K_GAMEPAD_RSHOULDER, 0},
    {K_SPACE, 0, K_GAMEPAD_Y, 0},
    {K_HOME, 0, 0, 0},
    {K_END, 0, 0, 0},
};

// The prototype's composition switches (F1 to F12, the digits) are the bench's own: lba2cc's
// menu takes none of them, so a key there does nothing.
static bool Taken(int k) { return k < KEY_F1 || k > KEY_9; }

enum { REPEAT_FIRST_MS = 350,
       REPEAT_NEXT_MS = 90 };

static bool s_down[KEY_COUNT], s_pressed[KEY_COUNT];
static U32 s_repeatAt[KEY_COUNT];
static bool s_lastPad;
static int s_lastPointer;
static HostPointer s_ptr;
static S32 s_raw;
static U32 s_activeAt; // when something was last pressed or pointed at

U32 Host_TimeMs() {
    ManageTime();
    return TimerRefHR;
}

static bool KeyDown(U32 code) { return code && CheckKey(code) && !ConsoleHoldsKey(code); }

// The pad's button for a key: Enter and Esc are its A and B wherever the pad in use has them.
static bool PadDown(int k) {
    if (k == KEY_ENTER)
        return Bindings_MenuButtonDown(Bindings_PadConfirm()) != 0;
    if (k == KEY_ESC)
        return Bindings_MenuButtonDown(Bindings_PadBack()) != 0;
    return KeyDown(kKeys[k].pad);
}

// The left stick's four, the arrows' pad2, are read as one push (OPTIONS_STICK.H).
static MenuStick s_stick;
static U32 s_stickWay; // the arrow it is this frame, as a bit of KEY_UP to KEY_RIGHT
typedef char StickBitsAreTheArrows[KEY_UP == 0 && KEY_DOWN == 1 && KEY_LEFT == 2 && KEY_RIGHT == 3 ? 1 : -1];
static U32 StickShows() {
    U32 shows = 0;
    for (int k = KEY_UP; k <= KEY_RIGHT; k++)
        if (KeyDown(kKeys[k].pad2))
            shows |= 1u << k;
    return shows;
}
static bool StickDown(int k) { return k <= KEY_RIGHT && (s_stickWay >> k & 1) != 0; }

// The game's Menus input (I_MENUS: Esc, a rebound menu key, the pad's menu button) goes back,
// as it leaves today's menu. Not one that is a key of the menu's own (Enter, an arrow, X): that
// does what it does here, or a page would close on the press that opened it.
static bool OwnKeyDown(U32 code) {
    if (KeyDown(code))
        for (int k = 0; k < KEY_COUNT; k++)
            if (k != KEY_ESC && Taken(k) &&
                (code == kKeys[k].key || code == kKeys[k].alt || code == kKeys[k].pad || code == kKeys[k].pad2))
                return true;
    return false;
}
static bool MenusDown(int k) {
    const int menus = 10; // I_MENUS
    return k == KEY_ESC && (Input & I_MENUS) != 0 && !OwnKeyDown(DefKeys[menus].Key1) && !OwnKeyDown(DefKeys[menus].Key2) &&
           !OwnKeyDown(GamepadKeys[menus].Key1) && !OwnKeyDown(GamepadKeys[menus].Key2);
}

static bool s_leftHeld, s_rightHeld; // the buttons themselves, with the menu mouse off too

// A window made again or resized (a renderer switched, the screen's size changed, Fullscreen
// toggled, the player resized it) sends motion of its own with the mouse where it was, which
// would put the cursor on the row under it. A motion counts when the pointer is somewhere
// else, and not for two frames after the window last changed: a fullscreen change can take
// several frames, and each of them holds the motion back again.
struct PointerWindowKey {
    U32 w, h;   // the game's screen
    U32 pw, ph; // the window's pixels
    PlatformSurfaceKind surface;
};
static PointerWindowKey s_window;
static int s_settle;

// With the menu mouse off (MenuMouse) the pointer is read and dropped, so the menu takes the
// keys and the pad alone, as today's does, and nothing done meanwhile lands once it is on.
static void ReadPointer() {
    const bool on = Options_GameMenuMouse();
    bool moved = MouseConsumeMotionFlag();
    PointerWindowKey now = {(U32)ModeDesiredX, (U32)ModeDesiredY, 0, 0, Window_Surface()};
    if (!Window_DrawableSize(&now.pw, &now.ph))
        now.pw = now.ph = 0;
    if (now.w != s_window.w || now.h != s_window.h || now.pw != s_window.pw || now.ph != s_window.ph ||
        now.surface != s_window.surface) {
        s_window = now;
        s_settle = 2;
    }
    if (s_settle > 0) {
        s_settle--;
        moved = false;
    }
    moved = moved && ((S32)MouseX != s_ptr.x || (S32)MouseY != s_ptr.y);
    const bool wasHeld = s_ptr.held;
    const bool left = (Click & 1) != 0;
    s_ptr.moved = on && moved;
    s_ptr.x = (S32)MouseX;
    s_ptr.y = (S32)MouseY;
    s_ptr.held = on && left && (wasHeld || !s_leftHeld);
    s_ptr.pressed = s_ptr.held && !wasHeld;
    s_ptr.released = on && !left && wasHeld;
    s_leftHeld = left;
    const bool right = (Click & 2) != 0;
    s_ptr.rightPressed = on && right && !s_rightHeld;
    s_rightHeld = right;
    const S32 wheel = ConsumeMouseWheelY();
    s_ptr.wheel = on ? wheel : 0;
    if (!on)
        s_lastPointer = POINTER_NONE;
    if (s_ptr.moved || s_ptr.pressed || s_ptr.rightPressed || s_ptr.wheel) {
        s_lastPad = false;
        s_lastPointer = LastInputWasTouch ? POINTER_TOUCH : POINTER_MOUSE;
    }
}

void Options_HostFrame() {
    MyGetMenuInput();
    ReadPointer();
    s_raw = Options_GameKey();
    const U32 now = Host_TimeMs();
    s_stickWay = MenuStick_Read(&s_stick, StickShows(), now);
    for (int k = 0; k < KEY_COUNT; k++) {
        const HostKey &m = kKeys[k];
        const bool key = Taken(k) && (KeyDown(m.key) || KeyDown(m.alt));
        const bool pad = Taken(k) && (PadDown(k) || StickDown(k));
        const bool down = key || pad || MenusDown(k); // a Menus input says nothing of keys or pad
        s_pressed[k] = false;
        if (down && !s_down[k]) {
            s_pressed[k] = true;
            s_repeatAt[k] = now + REPEAT_FIRST_MS;
            if (key || pad)
                s_lastPad = pad && !key;
            s_lastPointer = POINTER_NONE;
        } else if (down && k <= KEY_RIGHT && s_stick.strayed && StickDown(k)) {
            // Let go, perhaps: no repeat now, nor on the frame a spring comes back.
            if (s_repeatAt[k] < now + REPEAT_NEXT_MS)
                s_repeatAt[k] = now + REPEAT_NEXT_MS;
        } else if (down && k <= KEY_RIGHT && now >= s_repeatAt[k]) {
            s_pressed[k] = true;
            s_repeatAt[k] = now + REPEAT_NEXT_MS;
        }
        s_down[k] = down;
        if (down)
            s_activeAt = now;
    }
    if (s_raw || s_ptr.moved || s_ptr.held || s_ptr.rightPressed || s_ptr.wheel)
        s_activeAt = now;
}

U32 Options_HostIdleMs() { return Host_TimeMs() - s_activeAt; }
void Options_HostNotIdle() { s_activeAt = Host_TimeMs(); }
bool Options_HostReelKey() {
    return CheckKey(K_D) && (CheckKey(K_SHIFT) || CheckKey(K_SHIFT_LEFT) || CheckKey(K_SHIFT_RIGHT));
}

// Keys held as the menu opens (the Enter or the button that opened it) do not press.
// Nor do they repeat: as today's menu waits for them to be let go (InitWaitNoInput), a key
// held through the opening counts from its next press.
void Options_HostReset() {
    MyGetMenuInput();
    s_stickWay = StickShows();
    MenuStick_Reset(&s_stick, s_stickWay);
    for (int k = 0; k < KEY_COUNT; k++) {
        const HostKey &m = kKeys[k];
        s_down[k] = KeyDown(m.key) || KeyDown(m.alt) || PadDown(k) || StickDown(k) || MenusDown(k);
        s_pressed[k] = false;
        s_repeatAt[k] = 0xFFFFFFFFu; // a press sets it again
    }
    memset(&s_ptr, 0, sizeof s_ptr);
    s_rightHeld = (Click & 2) != 0;
    s_ptr.x = (S32)MouseX;
    s_ptr.y = (S32)MouseY;
    s_leftHeld = (Click & 1) != 0;
    s_ptr.held = s_leftHeld && Options_GameMenuMouse();
    ConsumeMouseWheelY();
    s_raw = 0;
    s_activeAt = Host_TimeMs();
}

bool Host_Pressed(UiKey k) { return s_pressed[k]; }
void Host_PressNow(UiKey k) { s_pressed[k] = true; }
void Host_Unpress(UiKey k) { s_pressed[k] = false; }
S32 Host_RawPressed() { return s_raw; }
bool Host_LastInputWasPad() { return s_lastPad; }

bool Host_CanType() { return LastInputWasKeyboard && !IsAndroidTVDevice(); }
// Each key's own edge, so a key pressed before the last one is let go still types (GetAscii, which
// the 1997 name entry reads, knows one held key at a time).
enum { TYPING_KEYS = 256 };
static bool s_typing[TYPING_KEYS];
void Host_StartTyping() {
    for (U32 k = 0; k < TYPING_KEYS; k++)
        s_typing[k] = KeyDown(k);
}
S32 Host_Typed() {
    for (U32 k = 0; k < TYPING_KEYS; k++) {
        const bool was = s_typing[k];
        s_typing[k] = KeyDown(k);
        if (was || !s_typing[k])
            continue;
        if (k == K_BACKSPACE)
            return TYPED_BACK;
        const S32 code = GetKeyAscii(k);
        return code >= ' ' && code < 127 ? code : TYPED_OTHER;
    }
    return 0;
}

// A stick or a trigger is a press once it has been held one way alone for as long as no spring lasts
// (OPTIONS_STICK.H): let go, a stick swings past its centre, and pushed it leans to a side.
static bool s_watched[K_GAMEPAD_BASE + K_GAMEPAD_COUNT]; // down already, and not let go since
static U32 s_lean, s_leanSince;
static bool Bindable(U32 k) { return k < 256 || k >= K_GAMEPAD_BASE; }
static bool Analog(U32 k) { return k >= K_GAMEPAD_BASE && k != K_GAMEPAD_GUIDE && !Joystick_IsButtonScancode(k); }
void Host_WatchPresses() {
    for (U32 k = 1; k < sizeof s_watched / sizeof s_watched[0]; k++)
        s_watched[k] = Bindable(k) && KeyDown(k);
    s_lean = 0;
}
static U32 s_nextPress;
void Options_HostNextPress(U32 code) { s_nextPress = code; }
S32 Host_NewPress() {
    if (s_nextPress) {
        const U32 code = s_nextPress;
        s_nextPress = 0;
        return (S32)code;
    }
    U32 first = 0, lean = 0, leans = 0;
    for (U32 k = 1; k < sizeof s_watched / sizeof s_watched[0]; k++) {
        const bool was = s_watched[k], down = Bindable(k) && KeyDown(k);
        if (Analog(k)) {
            s_watched[k] = was && down;
            if (down && !was)
                lean = k, leans++;
            continue;
        }
        s_watched[k] = down;
        if (down && !was && !first)
            first = k;
    }
    if (leans != 1)
        lean = 0;
    const U32 now = Host_TimeMs();
    if (lean != s_lean)
        s_lean = lean, s_leanSince = now;
    if (first)
        return (S32)first;
    return lean && now - s_leanSince >= (U32)STICK_TURN_MS ? (S32)lean : 0;
}
void Host_TakeHeld() { Options_HostReset(); }
const char *Host_ScancodeName(S32 code) {
    static char name[32];
    GetKeyScancodeName(name, sizeof name, (U32)code);
    return name;
}

S32 Host_PadFamily() {
    switch (JoystickGetKind()) {
    case PLATFORM_GAMEPAD_KIND_NONE:
        return 0;
    case PLATFORM_GAMEPAD_KIND_PLAYSTATION:
        return 2;
    case PLATFORM_GAMEPAD_KIND_NINTENDO:
        return 3;
    default:
        return 1;
    }
}
bool Host_IsMac() { return !strncasecmp(g_platform.system.platform_name(), "mac", 3); }
bool Host_PadByLabel() { return !Joystick_EastConfirms(); }

// Elsewhere than on a desktop there is a keyboard once a key of one was pressed.
bool Host_KeyboardSeen() {
    static bool seen = false;
    seen = seen || g_platform.capabilities.keyboard || (LastInputWasKeyboard && !IsAndroidTVDevice());
    return seen;
}
static bool s_consoleFromRow; // the console up is the one the Console row opened
bool Host_OpenConsole(bool readOnly) {
    Console_Open(readOnly ? 1 : 0);
    s_consoleFromRow = Console_IsOpen() != 0;
    return true;
}
bool Options_ConsoleFromRow() {
    if (!Console_IsOpen())
        return false;
    return s_consoleFromRow;
}
void Options_ConsoleClosed() { s_consoleFromRow = false; }
int Host_LastPointer() { return s_lastPointer; }
void Options_HostNoPointer() {
    s_lastPointer = POINTER_NONE;
    s_ptr.moved = s_ptr.held = s_ptr.pressed = s_ptr.released = s_ptr.rightPressed = false;
    s_ptr.wheel = 0;
}
void Options_HostPoint(S32 x, S32 y, bool held, bool finger) {
    const bool wasHeld = s_ptr.held;
    x = Canvas_X(x), y = Canvas_Y(y); // the screen's, as a device's is
    s_ptr.moved = x != s_ptr.x || y != s_ptr.y;
    s_ptr.x = x, s_ptr.y = y;
    s_ptr.held = held;
    s_ptr.pressed = held && !wasHeld;
    s_ptr.released = !held && wasHeld;
    s_ptr.rightPressed = false;
    s_ptr.wheel = 0;
    if (s_ptr.moved || s_ptr.pressed)
        s_lastPointer = finger ? POINTER_TOUCH : POINTER_MOUSE;
}
void Options_HostRightClick() {
    s_ptr.moved = s_ptr.held = s_ptr.pressed = s_ptr.released = false;
    s_ptr.rightPressed = true;
    s_lastPointer = POINTER_MOUSE;
}
void Host_Pointer(HostPointer *out) {
    *out = s_ptr;
    Canvas_FromScreen(&out->x, &out->y);
}

U32 Host_LogicalW() { return Canvas_W(); }
U32 Host_LogicalH() { return Canvas_H(); }
U32 Host_PhysW() { return (U32)ModeDesiredX; }
U32 Host_PhysH() { return (U32)ModeDesiredY; }

bool Host_RuleChoseWide() { return Canvas_Wide(); }

// Host_Fullscreen and Host_DrawBackground read the game's settings: OPTIONS_UI.CPP answers them.

// The prototype's picture modes, and its ways to scale, are the bench's: lba2cc has the one its
// maintainer settled on there (UI_CANVAS.H).
void Host_SetPropScale(int mode) { (void)mode; }
void Host_SetBackgroundRes(int mode) { (void)mode; }
int Host_BackgroundRes() { return 1; }
void Host_SetBackdrop(int backdrop) { (void)backdrop; }
