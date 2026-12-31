#include "C_EXTERN.H"

#include "FOLLOWCAM.H" /* FollowCamera, FollowCamIsoTakesStick: whether a camera has the right stick */
#include <SYSTEM/KEYBOARD.H>
#include <SYSTEM/KEYBOARD_KEYS.H>
#include <SYSTEM/LOG.H>

#include <PLATFORM/PLATFORM.H>

#include <math.h>

#ifdef __cplusplus
extern "C" {
#endif

// Stick-feel tunables. Cardinal-snap widens the band where the stick emits a
// pure cardinal (vs. an 8-way diagonal); hysteresis prevents frame-to-frame
// flicker when the stick angle sits on an octant boundary (which otherwise
// causes zig-zag under auto-camera).
static const float CARDINAL_SNAP_DEG = 25.0f;
static const float STICK_HYSTERESIS_DEG = 4.0f;

enum StickDir {
    DIR_NEUTRAL = 0,
    DIR_N,
    DIR_NE,
    DIR_E,
    DIR_SE,
    DIR_S,
    DIR_SW,
    DIR_W,
    DIR_NW,
};
static StickDir s_prevLeftDir = DIR_NEUTRAL;
static StickDir s_prevRightDir = DIR_NEUTRAL;

// Raw right-stick axes from the last UpdateJoystick poll, exposed via
// JoystickGetRightStick for the analog camera. 0,0 when no pad is open.
static S16 s_rstickX = 0;
static S16 s_rstickY = 0;
/* A pad the session is standing in for: a replayed one, or the `stick` command. */
static S32 s_virtualPad = 0;
static S32 s_replayPresence = -1; // Joystick_SetReplayPresence

//***************************************************************************
S32 JoystickDeadzone = LBA2_GAMEPAD_DEADZONE_DEFAULT;

// The least deadzone outside play, about 10%. JoystickDeadzone goes down to 0 for those who
// want all of the stick, and few sticks rest dead on their centre: without a least one of
// their own the menus scroll by themselves, the one that would raise the setting included.
static const S32 MENU_DEADZONE = 3277;
static S32 s_gameplay = 0; // Joystick_SetGameplay

static S32 MenuDeadzone(void) {
    return JoystickDeadzone > MENU_DEADZONE ? JoystickDeadzone : MENU_DEADZONE;
}

// Every connected pad is open, so that whichever one is picked up can take over: a pad
// that is not open sends no events. s_gamepad is the one being played with, or NULL.
#define MAX_OPEN_PADS 8
typedef struct T_OpenPad {
    PlatformGamepad *pad;
    U32 id;
} T_OpenPad;
static T_OpenPad s_pads[MAX_OPEN_PADS]; // in the order they came, packed
static S32 s_padCount = 0;
static PlatformGamepad *s_gamepad = NULL;
static U32 s_gamepadId = 0;

// How far a stick has to go before it takes over from another pad: half way, well past
// where a worn one rests.
static const S32 TAKE_OVER_AXIS = 16384;

// `devices pad`: answer as if this kind of pad, or none, were connected.
static bool s_pretend = false;
static PlatformGamepadKind s_pretendKind = PLATFORM_GAMEPAD_KIND_NONE;
static bool s_subsystemInit = false;

// Scancode of the first gamepad button/stick/trigger newly pressed this frame,
// or 0 if none. Refreshed by UpdateJoystick; consumed by MyGetInput to feed
// MyKey so "press any key" wait loops pick up gamepad input without any
// per-callsite changes.
static U32 s_firstPressedThisFrame = 0;

//***************************************************************************
// Mirror of KEYBOARD.CPP's bit-packing for virtual scancodes (>= 256).
// Writing into TabKeys here lets CheckKey() / GetInput() consume gamepad
// state with no special-casing in LIB386.
#define PAD_KEY_INDEX(x) (256 - 32 + ((x) >> 3))
#define PAD_KEY_BIT(x) (1 << ((x) & 7))

static inline void SetVirtualKeyDown(U32 scancode) {
    TabKeys[PAD_KEY_INDEX(scancode)] |= (U8)PAD_KEY_BIT(scancode);
}

// Clear the TabKeys bytes that hold gamepad bits. Called each frame before
// writing fresh state, because keyboard polling only clears TabKeys[0..255].
static inline void ClearGamepadBits(void) {
    U32 first = PAD_KEY_INDEX(K_GAMEPAD_BASE);
    U32 last = PAD_KEY_INDEX(K_GAMEPAD_BASE + K_GAMEPAD_COUNT - 1);
    for (U32 i = first; i <= last; i++) {
        TabKeys[i] = 0;
    }
}

// The pad's scancodes as one word, a bit each.
typedef char PadKeysFitAWord[K_GAMEPAD_COUNT <= 32 ? 1 : -1];
#define PAD_KEYS_BIT(x) (1u << ((x) - K_GAMEPAD_BASE))
static U32 PadKeysDown(void) {
    U32 keys = 0;
    for (U32 k = K_GAMEPAD_BASE; k < K_GAMEPAD_BASE + K_GAMEPAD_COUNT; k++) {
        if (CheckKey(k))
            keys |= PAD_KEYS_BIT(k);
    }
    return keys;
}

// The keys of the sticks and triggers that rested within MENU_DEADZONE on the last poll. In
// play one may be down all the same, as the player's own deadzone has it; it is no "any key".
static U32 s_restingKeys = 0;

//***************************************************************************
static S32 FindOpenPad(U32 id) {
    for (S32 i = 0; i < s_padCount; i++) {
        if (s_pads[i].id == id)
            return i;
    }
    return -1;
}

// Make an open pad the one being played with (index -1: none). What the last one held stays
// in TabKeys until the next poll, on purpose: some systems list one pad as two devices, and
// each press on it then changes pad without being a second press.
static void UsePad(S32 index) {
    s_gamepad = index >= 0 ? s_pads[index].pad : NULL;
    s_gamepadId = index >= 0 ? s_pads[index].id : 0;
    s_prevLeftDir = DIR_NEUTRAL;
    s_prevRightDir = DIR_NEUTRAL;
}

// Open a pad, once: the host announces at start the pads InitJoystick already listed.
// The first one open is the one in use until another is picked up.
static bool OpenPad(U32 id) {
    if (s_padCount == MAX_OPEN_PADS || FindOpenPad(id) >= 0)
        return false;
    PlatformGamepad *pad = g_platform.input.open_gamepad(id);
    if (pad == NULL)
        return false;
    s_pads[s_padCount].pad = pad;
    s_pads[s_padCount].id = id;
    s_padCount++;
    if (s_gamepad == NULL)
        UsePad(0);
    return true;
}

static void ClosePad(S32 index) {
    const bool inUse = s_pads[index].pad == s_gamepad;
    g_platform.input.close_gamepad(s_pads[index].pad);
    s_padCount--;
    for (S32 i = index; i < s_padCount; i++)
        s_pads[i] = s_pads[i + 1];
    if (inUse) {
        ClearGamepadBits();
        UsePad(s_padCount > 0 ? 0 : -1);
    }
}

// Silent: at boot the structured "Joystick" line (InitAdeline) reports the device, and the
// runtime hot-plug handlers below log connect events, so this would only duplicate them.
static void OpenAvailableGamepads(void) {
    S32 count = 0;
    U32 *ids = g_platform.input.gamepads(&count);
    if (ids != NULL) {
        for (S32 i = 0; i < count; i++)
            OpenPad(ids[i]);
        g_platform.host.free_memory(ids);
    }
}

// Nothing held on the pad in use: no button, no stick or trigger past half way. Not the
// deadzone: a worn stick may rest past that, and would keep its pad in use for good.
static bool PadInUseAtRest(void) {
    for (S32 b = 0; b < PLATFORM_GAMEPAD_BUTTON_COUNT; b++) {
        if (g_platform.input.gamepad_button(s_gamepad, (PlatformGamepadButton)b))
            return false;
    }
    for (S32 a = 0; a < PLATFORM_GAMEPAD_AXIS_COUNT; a++) {
        const S32 v = g_platform.input.gamepad_axis(s_gamepad, (PlatformGamepadAxis)a);
        if (v > TAKE_OVER_AXIS || v < -TAKE_OVER_AXIS)
            return false;
    }
    return true;
}

// A pad was touched: play with that one from here on. A button always takes over. A stick
// or a trigger does only from a pad left alone, or a worn stick would pull against the pad
// in the player's hands.
static void FollowPad(U32 id, bool button) {
    if (s_gamepad != NULL && s_gamepadId == id)
        return;
    const S32 index = FindOpenPad(id);
    if (index < 0)
        return;
    if (button || s_gamepad == NULL || PadInUseAtRest())
        UsePad(index);
}

//***************************************************************************
void InitJoystick(void) {
    if (!s_subsystemInit) {
        if (!g_platform.input.init_gamepads()) {
            Log_Warn("Gamepad subsystem init failed: %s", g_platform.system.get_error());
            return;
        }
        s_subsystemInit = true;
    }
    OpenAvailableGamepads();
}

//***************************************************************************
void EndJoystick(void) {
    while (s_padCount > 0)
        ClosePad(s_padCount - 1);
    if (s_subsystemInit) {
        g_platform.input.shutdown_gamepads();
        s_subsystemInit = false;
    }
}

//***************************************************************************
// Legacy entry point kept for existing call-sites (SCAN.CPP). Ensures the
// subsystem is up and the connected pads are open.
void DetectJoys(void) {
    InitJoystick();
}

//***************************************************************************
static bool PretendingNoPad(void) {
    return s_pretend && s_pretendKind == PLATFORM_GAMEPAD_KIND_NONE;
}

//***************************************************************************
void HandleEventsJoystick(const PlatformEvent *event) {
    const PlatformEvent *ev = event;
    switch (ev->type) {
    case PLATFORM_EVENT_GAMEPAD_ADDED:
        if (OpenPad(ev->gdevice.which)) {
            PlatformGamepad *pad = s_pads[s_padCount - 1].pad;
            Log_Info("Gamepad connected: %s (%s)", g_platform.input.gamepad_name(pad),
                     Joystick_KindName(g_platform.input.gamepad_kind(pad)));
        }
        break;
    case PLATFORM_EVENT_GAMEPAD_REMOVED: {
        // A device removal is not an input, so it leaves LastInputWasKeyboard
        // alone: it is already 0 from the pad's own activity, and the next
        // real key/mouse/pad event sets it correctly.
        const S32 index = FindOpenPad(ev->gdevice.which);
        if (index >= 0) {
            Log_Info("Gamepad disconnected: %s", g_platform.input.gamepad_name(s_pads[index].pad));
            ClosePad(index);
            // One there was no room for, or that would not open when it came.
            OpenAvailableGamepads();
        }
    } break;
    case PLATFORM_EVENT_GAMEPAD_BUTTON_DOWN:
        if (PretendingNoPad())
            break;
        FollowPad(ev->gdevice.which, true);
        LastInputWasKeyboard = 0;
        // The pad is in the player's hands: the touch overlay stands down until
        // a finger says otherwise.
        LastInputWasTouch = 0;
        break;
    case PLATFORM_EVENT_GAMEPAD_AXIS_MOTION:
        if (PretendingNoPad())
            break;
        if (ev->gaxis.value > TAKE_OVER_AXIS || ev->gaxis.value < -TAKE_OVER_AXIS)
            FollowPad(ev->gaxis.which, false);
        // A pad lying on the table is not an input, however its stick rests.
        if (s_gamepad != NULL && ev->gaxis.which != s_gamepadId)
            break;
        // Past-deadzone test: rest-state jitter on the sticks fires constant
        // axis events and would otherwise pin the flag forever. The menus' one:
        // they are who asks, to know whether a save's name can be typed.
        if (ev->gaxis.value > MenuDeadzone() || ev->gaxis.value < -MenuDeadzone()) {
            LastInputWasKeyboard = 0;
            LastInputWasTouch = 0;
        }
        break;
    default:
        break;
    }
}

//***************************************************************************
// The centre itself is within any deadzone, 0 included: it points nowhere.
static bool WithinDeadzone(S16 x, S16 y, S32 deadzone) {
    const float fx = (float)x, fy = (float)y, dz = (float)deadzone;
    return (x == 0 && y == 0) || fx * fx + fy * fy < dz * dz;
}

// Convert an analog stick position (SDL axis units, Y+ = down) into at most
// two virtual direction keys. Three-layer conversion:
//  1. Radial deadzone: magnitude < deadzone → neutral.
//  2. Cardinal snap: within CARDINAL_SNAP_DEG of a cardinal, emit only that
//     cardinal (prevents accidental diagonals from slight off-axis tilt).
//  3. Hysteresis: the previous sector's band is widened by STICK_HYSTERESIS_DEG
//     so single-frame oscillation at an octant boundary doesn't flicker the
//     emitted direction (which otherwise causes zig-zag under auto-camera).
static void ApplyStickDirection(S16 x, S16 y, S32 deadzone, U32 keyLeft, U32 keyRight,
                                U32 keyUp, U32 keyDown, StickDir *prevState) {
    float fx = (float)x;
    float fy = (float)y;
    if (WithinDeadzone(x, y, deadzone)) {
        *prevState = DIR_NEUTRAL;
        return;
    }

    // atan2(-y, x): 0° = east, 90° = north (SDL Y+ = down, so negate).
    float deg = atan2f(-fy, fx) * (180.0f / (float)M_PI);
    while (deg < 0.0f)
        deg += 360.0f;

    // Sectors: 0=E, 1=NE, 2=N, 3=NW, 4=W, 5=SW, 6=S, 7=SE. Center = i*45°.
    // Cardinals (even i) get CARDINAL_SNAP_DEG half-width; diagonals get the
    // remainder (45 - CARDINAL_SNAP_DEG). Sum = 360°.
    int sector = -1;

    // Check previous sector first with hysteresis widening.
    if (*prevState != DIR_NEUTRAL) {
        int prev = (int)(*prevState) - 1;
        bool isCard = (prev % 2) == 0;
        float halfWidth = isCard ? CARDINAL_SNAP_DEG : (45.0f - CARDINAL_SNAP_DEG);
        float diff = fabsf(deg - prev * 45.0f);
        if (diff > 180.0f)
            diff = 360.0f - diff;
        if (diff <= halfWidth + STICK_HYSTERESIS_DEG) {
            sector = prev;
        }
    }
    if (sector < 0) {
        for (int i = 0; i < 8; i++) {
            bool isCard = (i % 2) == 0;
            float halfWidth = isCard ? CARDINAL_SNAP_DEG : (45.0f - CARDINAL_SNAP_DEG);
            float diff = fabsf(deg - i * 45.0f);
            if (diff > 180.0f)
                diff = 360.0f - diff;
            if (diff <= halfWidth) {
                sector = i;
                break;
            }
        }
    }
    if (sector < 0) {
        *prevState = DIR_NEUTRAL;
        return;
    }

    switch (sector) {
    case 0:
        SetVirtualKeyDown(keyRight);
        break;
    case 1:
        SetVirtualKeyDown(keyRight);
        SetVirtualKeyDown(keyUp);
        break;
    case 2:
        SetVirtualKeyDown(keyUp);
        break;
    case 3:
        SetVirtualKeyDown(keyLeft);
        SetVirtualKeyDown(keyUp);
        break;
    case 4:
        SetVirtualKeyDown(keyLeft);
        break;
    case 5:
        SetVirtualKeyDown(keyLeft);
        SetVirtualKeyDown(keyDown);
        break;
    case 6:
        SetVirtualKeyDown(keyDown);
        break;
    case 7:
        SetVirtualKeyDown(keyRight);
        SetVirtualKeyDown(keyDown);
        break;
    }
    *prevState = (StickDir)(sector + 1);
}

//***************************************************************************
void Joystick_SetGameplay(S32 gameplay) { s_gameplay = gameplay; }

//***************************************************************************
void UpdateJoystick(void) {
    // Snapshot previous gamepad bits before clearing, so we can diff after
    // polling to detect newly-pressed scancodes.
    const U32 prevKeys = PadKeysDown() & ~s_restingKeys;

    ClearGamepadBits();
    s_restingKeys = 0;
    s_firstPressedThisFrame = 0;
    s_rstickX = 0;
    s_rstickY = 0;

    if (s_gamepad == NULL || PretendingNoPad()) {
        return;
    }

    struct ButtonMap {
        PlatformGamepadButton btn;
        U32 key;
    };
    static const ButtonMap kButtons[] = {
        {PLATFORM_GAMEPAD_BUTTON_SOUTH, K_GAMEPAD_A},
        {PLATFORM_GAMEPAD_BUTTON_EAST, K_GAMEPAD_B},
        {PLATFORM_GAMEPAD_BUTTON_WEST, K_GAMEPAD_X},
        {PLATFORM_GAMEPAD_BUTTON_NORTH, K_GAMEPAD_Y},
        {PLATFORM_GAMEPAD_BUTTON_BACK, K_GAMEPAD_BACK},
        {PLATFORM_GAMEPAD_BUTTON_GUIDE, K_GAMEPAD_GUIDE},
        {PLATFORM_GAMEPAD_BUTTON_START, K_GAMEPAD_START},
        {PLATFORM_GAMEPAD_BUTTON_LEFT_STICK, K_GAMEPAD_LSTICK_BTN},
        {PLATFORM_GAMEPAD_BUTTON_RIGHT_STICK, K_GAMEPAD_RSTICK_BTN},
        {PLATFORM_GAMEPAD_BUTTON_LEFT_SHOULDER, K_GAMEPAD_LSHOULDER},
        {PLATFORM_GAMEPAD_BUTTON_RIGHT_SHOULDER, K_GAMEPAD_RSHOULDER},
        {PLATFORM_GAMEPAD_BUTTON_DPAD_UP, K_GAMEPAD_DPAD_UP},
        {PLATFORM_GAMEPAD_BUTTON_DPAD_DOWN, K_GAMEPAD_DPAD_DOWN},
        {PLATFORM_GAMEPAD_BUTTON_DPAD_LEFT, K_GAMEPAD_DPAD_LEFT},
        {PLATFORM_GAMEPAD_BUTTON_DPAD_RIGHT, K_GAMEPAD_DPAD_RIGHT},
    };
    for (size_t i = 0; i < sizeof(kButtons) / sizeof(kButtons[0]); i++) {
        if (g_platform.input.gamepad_button(s_gamepad, kButtons[i].btn)) {
            SetVirtualKeyDown(kButtons[i].key);
        }
    }

    // The D-pad emits only its own K_GAMEPAD_DPAD_* scancodes (above), never
    // the left-stick virtual keys. That keeps the D-pad and left stick as
    // independent, separately bindable input sources (issue #360): whatever a
    // player binds to a D-pad direction in the controls menu is all it does, no
    // hidden aliasing onto the stick's cardinals.

    S16 lx = g_platform.input.gamepad_axis(s_gamepad, PLATFORM_GAMEPAD_AXIS_LEFTX);
    S16 ly = g_platform.input.gamepad_axis(s_gamepad, PLATFORM_GAMEPAD_AXIS_LEFTY);
    S16 rx = g_platform.input.gamepad_axis(s_gamepad, PLATFORM_GAMEPAD_AXIS_RIGHTX);
    S16 ry = g_platform.input.gamepad_axis(s_gamepad, PLATFORM_GAMEPAD_AXIS_RIGHTY);
    S16 lt = g_platform.input.gamepad_axis(s_gamepad, PLATFORM_GAMEPAD_AXIS_LEFT_TRIGGER);
    S16 rt = g_platform.input.gamepad_axis(s_gamepad, PLATFORM_GAMEPAD_AXIS_RIGHT_TRIGGER);

    // Cache the raw right stick for the analog camera (EXTFUNC reads it).
    s_rstickX = rx;
    s_rstickY = ry;

    // Everything but the main loop's own poll reads the sticks for a cursor, a film to skip or
    // a key to bind. What it is given goes into TabKeys, so a recording carries it as it was.
    const S16 dz = (S16)(s_gameplay ? JoystickDeadzone : MenuDeadzone());

    ApplyStickDirection(lx, ly, dz, K_GAMEPAD_LSTICK_LEFT, K_GAMEPAD_LSTICK_RIGHT,
                        K_GAMEPAD_LSTICK_UP, K_GAMEPAD_LSTICK_DOWN,
                        &s_prevLeftDir);

    // Right stick stays 8-way digital for bindings, EXCEPT while the analog
    // camera owns it (Auto camera in an exterior scene): there EXTFUNC reads the
    // raw axes, so emitting RSTICK scancodes too would double-drive elevation
    // and the classic camera turn. The interior follow takes it the same way, to
    // pick the corner it holds the hero at.
    if (GamepadCameraAnalog && ((FollowCamera && CubeMode == CUBE_EXTERIEUR) || FollowCamIsoTakesStick())) {
        s_prevRightDir = DIR_NEUTRAL;
    } else {
        ApplyStickDirection(rx, ry, dz, K_GAMEPAD_RSTICK_LEFT, K_GAMEPAD_RSTICK_RIGHT,
                            K_GAMEPAD_RSTICK_UP, K_GAMEPAD_RSTICK_DOWN,
                            &s_prevRightDir);
    }

    if (lt > dz)
        SetVirtualKeyDown(K_GAMEPAD_LTRIGGER);
    if (rt > dz)
        SetVirtualKeyDown(K_GAMEPAD_RTRIGGER);

    if (WithinDeadzone(lx, ly, MENU_DEADZONE))
        s_restingKeys |= PAD_KEYS_BIT(K_GAMEPAD_LSTICK_LEFT) | PAD_KEYS_BIT(K_GAMEPAD_LSTICK_RIGHT) |
                         PAD_KEYS_BIT(K_GAMEPAD_LSTICK_UP) | PAD_KEYS_BIT(K_GAMEPAD_LSTICK_DOWN);
    if (WithinDeadzone(rx, ry, MENU_DEADZONE))
        s_restingKeys |= PAD_KEYS_BIT(K_GAMEPAD_RSTICK_LEFT) | PAD_KEYS_BIT(K_GAMEPAD_RSTICK_RIGHT) |
                         PAD_KEYS_BIT(K_GAMEPAD_RSTICK_UP) | PAD_KEYS_BIT(K_GAMEPAD_RSTICK_DOWN);
    if (lt <= MENU_DEADZONE)
        s_restingKeys |= PAD_KEYS_BIT(K_GAMEPAD_LTRIGGER);
    if (rt <= MENU_DEADZONE)
        s_restingKeys |= PAD_KEYS_BIT(K_GAMEPAD_RTRIGGER);

    // Edge-detect: find the first key that went 0 -> 1 this frame.
    const U32 pressed = PadKeysDown() & ~s_restingKeys & ~prevKeys;
    for (U32 k = K_GAMEPAD_BASE; k < K_GAMEPAD_BASE + K_GAMEPAD_COUNT; k++) {
        if (pressed & PAD_KEYS_BIT(k)) {
            s_firstPressedThisFrame = k;
            return;
        }
    }
}

//***************************************************************************
U32 JoystickFirstPressedScancode(void) {
    return s_firstPressedThisFrame;
}

/* Session recording (docs/RECORDING.md). These three are derived in
   UpdateJoystick during GetJoys, which runs before GetInput reaches the replay
   hook, so a replayed TabKeys arrives too late to reconstruct them. */
void Joystick_SetReplayState(U32 firstPressed, S16 rsx, S16 rsy) {
    s_firstPressedThisFrame = firstPressed;
    Joystick_SetRightStick(rsx, rsy);
}

void Joystick_SetRightStick(S16 x, S16 y) {
    s_rstickX = x;
    s_rstickY = y;
}

/* Restoring the axes is not enough on its own: the analog camera asks whether a pad is
   there before it reads them, so a pad session replayed on a machine with none put the
   values back and then skipped the code that reads them. Presence is a property of the
   session, so a recording carries it and a replay reports what the recording had. */
void Joystick_SetVirtualPad(S32 present) {
    s_virtualPad = present ? 1 : 0;
}

void Joystick_SetReplayPresence(S32 present) { s_replayPresence = present; }

//***************************************************************************
// True if a gamepad *button* was newly pressed this frame -- face buttons,
// Start/Back/Guide, shoulders, D-pad, or a stick-click. Excludes the analog
// stick directions and the triggers: those rest/drift past the deadzone and
// would trip a "press any button" prompt (e.g. the credits skip) by accident.
// Reads the edge-detected first-pressed scancode, so poll the pad
// (UpdateJoystick/GetJoys) earlier in the same frame before calling this.
S32 JoystickButtonPressed(void) {
    return Joystick_IsButtonScancode(s_firstPressedThisFrame);
}

S32 Joystick_IsButtonScancode(U32 scancode) {
    if (scancode < K_GAMEPAD_BASE || scancode >= K_GAMEPAD_BASE + K_GAMEPAD_COUNT)
        return 0;
    switch (scancode) {
    case K_GAMEPAD_LSTICK_UP:
    case K_GAMEPAD_LSTICK_DOWN:
    case K_GAMEPAD_LSTICK_LEFT:
    case K_GAMEPAD_LSTICK_RIGHT:
    case K_GAMEPAD_RSTICK_UP:
    case K_GAMEPAD_RSTICK_DOWN:
    case K_GAMEPAD_RSTICK_LEFT:
    case K_GAMEPAD_RSTICK_RIGHT:
    case K_GAMEPAD_LTRIGGER:
    case K_GAMEPAD_RTRIGGER:
        return 0;
    default:
        return 1;
    }
}

//***************************************************************************
S32 JoystickIsPresent(void) {
    return JoystickGetKind() != PLATFORM_GAMEPAD_KIND_NONE ? 1 : 0;
}

//***************************************************************************
PlatformGamepadKind JoystickGetKind(void) {
    PlatformGamepadKind kind = PLATFORM_GAMEPAD_KIND_NONE;
    if (s_replayPresence == 0)
        return kind;
    if (s_pretend)
        kind = s_pretendKind;
    else if (s_gamepad != NULL)
        kind = g_platform.input.gamepad_kind(s_gamepad);
    // The session's stand-in is a pad of no kind in particular.
    if (kind == PLATFORM_GAMEPAD_KIND_NONE && (s_virtualPad || s_replayPresence == 1))
        kind = PLATFORM_GAMEPAD_KIND_OTHER;
    return kind;
}

S32 Joystick_EastConfirms(void) {
    return JoystickGetKind() == PLATFORM_GAMEPAD_KIND_NINTENDO &&
           (s_pretend || !g_platform.input.gamepad_buttons_by_label);
}

void Joystick_Pretend(PlatformGamepadKind kind) {
    s_pretend = true;
    s_pretendKind = kind;
}

void Joystick_PretendOff(void) { s_pretend = false; }

S32 Joystick_IsPretending(void) { return s_pretend ? 1 : 0; }

const char *Joystick_KindName(PlatformGamepadKind kind) {
    static const char *const names[PLATFORM_GAMEPAD_KIND_COUNT] = {
        "none", "xbox", "playstation", "nintendo", "other"};
    const int i = (int)kind;
    return i >= 0 && i < PLATFORM_GAMEPAD_KIND_COUNT ? names[i] : "none";
}

//***************************************************************************
S32 JoystickGetCount(void) { return s_padCount; }

const char *JoystickGetInfo(S32 index, PlatformGamepadKind *kind, S32 *inUse) {
    if (index < 0 || index >= s_padCount)
        return NULL;
    PlatformGamepad *pad = s_pads[index].pad;
    *kind = g_platform.input.gamepad_kind(pad);
    *inUse = pad == s_gamepad ? 1 : 0;
    const char *name = g_platform.input.gamepad_name(pad);
    return name != NULL ? name : "unknown controller";
}

//***************************************************************************
// Raw right-stick axes (SDL units, -32767..32767) from the last poll. 0,0 when
// no pad is open. The analog camera (EXTFUNC) reads these when it owns the stick.
void JoystickGetRightStick(S16 *x, S16 *y) {
    if (x != NULL)
        *x = s_rstickX;
    if (y != NULL)
        *y = s_rstickY;
}

//***************************************************************************
// Controller name for the boot log, or "not detected" when none is open.
const char *JoystickGetName(void) {
    if (s_gamepad == NULL)
        return "not detected";
    const char *name = g_platform.input.gamepad_name(s_gamepad);
    return (name != NULL) ? name : "unknown controller";
}

//***************************************************************************
// Legacy entry point: the call-site INPUT.CPP:170 passes &TabKeys[256], the
// base of the extended region. UpdateJoystick writes directly into TabKeys
// via the bit-packed virtual-scancode layout, so the bitfield parameter is
// unused — we keep the signature for source compatibility.
void GetJoys(U32 *bitfield) {
    (void)bitfield;
    UpdateJoystick();
}

#ifdef __cplusplus
}
#endif

//***************************************************************************
