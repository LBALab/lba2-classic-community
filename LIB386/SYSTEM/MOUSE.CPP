#include <SYSTEM/MOUSE.H>

#include <SVGA/SCREEN.H> // For ModeDesiredX, ModeDesiredY
#include <SYSTEM/WINDOW.H>

#include <PLATFORM/PLATFORM.H>
#include <math.h>
#include <assert.h>

/** Hide framebuffer pointer after this many ms without mouse activity (motion / buttons / wheel). */
#define MOUSE_SPRITE_IDLE_HIDE_MS 3000U

// -----------------------------------------------------------------------------
#ifdef __cplusplus
extern "C" {
#endif

// --- Public state ------------------------------------------------------------
bool FlagMouse = false;
volatile S32 Click = 0;
volatile U32 MouseX = 0;
volatile U32 MouseY = 0;
S32 MouseXDep = 0;
S32 MouseYDep = 0;

S32 MouseSpriteGraphicNum = 0;
const void *MouseSpriteGraphic = NULL;

// --- Private state -----------------------------------------------------------
S32 LibMouseXDep, LibMouseYDep;
U32 MouseBoxX0, MouseBoxX1, MouseBoxY0, MouseBoxY1;

/* Cap the unconsumed wheel bank. In scenes with no wheel consumer (interiors,
 * or exterior without the mouse camera) nothing drains MouseWheelYAccum, so an
 * idle scroll would otherwise pile up and dump one oversized step on the next
 * consumer. The wheel is recent intent, not a ledger. */
#define MOUSE_WHEEL_ACCUM_CAP 8
volatile S32 MouseWheelYAccum = 0;

static bool s_showSpriteAfterFirstMotion = false;
static U32 s_lastPointerActivityMs = 0;
static bool s_mouseMotionFlag = false;
/* The last pointer event came from a finger. A finger moves the pointer and
 * clicks like a mouse, but it is already on the spot it points at, so the
 * sprite stays hidden until a real mouse moves. */
static bool s_pointerIsFinger = false;
/* A real mouse has moved, clicked or scrolled this session. */
static bool s_mouseSeen = false;
static MousePretend s_mousePretend = MOUSE_PRETEND_OFF;
static S32 s_replayPresence = -1; /* Mouse_SetReplayPresence */

static void MousePointerMarkActivity(void) {
    s_lastPointerActivityMs = g_platform.system.ticks_ms();
}

// --- Extern state ------------------------------------------------------------
// TODO: Convert the asm to .h to hold the data (currently on MOUSEDAT.ASM)
extern U8 BinGphMouse[];

// Game-side "last input was keyboard" flag, defined in LIB386/SYSTEM/KEYBOARD.CPP
// and declared in C_EXTERN.H (which LIB386 cannot include for layering reasons).
// Cleared here on any mouse activity: a mouse is not a keyboard, so the save
// menu uses the auto-name (controller) flow when the user reaches for the mouse.
extern "C" S32 LastInputWasKeyboard;
// Touch overlay's last-device flag (SYSTEM/KEYBOARD.H). Only a real mouse
// clears it: SDL turns every finger into mouse events too, and clearing on
// those would cancel the touch that made them.
extern "C" S32 LastInputWasTouch;

/* Bookkeeping for one pointer event, finger or mouse. */
static void NotePointerSource(bool touch) {
    s_pointerIsFinger = touch;
    LastInputWasKeyboard = 0;
    if (touch)
        return;
    LastInputWasTouch = 0;
    s_mouseSeen = true;
    MousePointerMarkActivity();
}

bool Mouse_IsPresent(void) {
    if (s_replayPresence >= 0)
        return s_replayPresence != 0;
    if (s_mousePretend != MOUSE_PRETEND_OFF)
        return s_mousePretend == MOUSE_PRETEND_PRESENT;
    return g_platform.capabilities.windowed || s_mouseSeen;
}

void Mouse_SetPretend(MousePretend pretend) { s_mousePretend = pretend; }

void Mouse_SetReplayPresence(S32 present) { s_replayPresence = present; }

// --- Initialization ----------------------------------------------------------
void InitMouse() {
    ClearMouseBox();

    MouseSpriteGraphic = (const void *)BinGphMouse;
    MouseSpriteGraphicNum = 0;
}

void EndMouse() {
    // Empty
}

bool MouseSpriteShouldDraw(void) {
    if (!FlagMouse)
        return false;
    if (s_showSpriteAfterFirstMotion)
        return false;
    if (MouseSpriteGraphic == NULL)
        return false;
    if (s_pointerIsFinger)
        return false;
    {
        U32 now = g_platform.system.ticks_ms();
        U32 elapsed = now - s_lastPointerActivityMs;

        if (elapsed >= MOUSE_SPRITE_IDLE_HIDE_MS)
            return false;
    }
    return true;
}

bool MouseConsumeMotionFlag(void) {
    bool v = s_mouseMotionFlag;
    s_mouseMotionFlag = false;
    return v;
}

// --- Interface ---------------------------------------------------------------
void ShowMouse(bool show) {
    if (!show) {
        FlagMouse = false;
        s_showSpriteAfterFirstMotion = false;
        return;
    }
    s_showSpriteAfterFirstMotion = false;
    FlagMouse = true;
    MousePointerMarkActivity();
}

void ShowMouseAfterFirstMotion(void) {
    s_showSpriteAfterFirstMotion = true;
    FlagMouse = false;
}

void SetMousePos(U32 x, U32 y) {
    MouseX = x;
    MouseY = y;

    // Clamp to limits, X
    if (MouseX < MouseBoxX0) {
        MouseX = MouseBoxX0;
    } else if (MouseX > MouseBoxX1) {
        MouseX = MouseBoxX1;
    }

    // Clamp to limits, Y
    if (MouseY < MouseBoxY0) {
        MouseY = MouseBoxY0;
    } else if (MouseY > MouseBoxY1) {
        MouseY = MouseBoxY1;
    }
}

void SetMouseBox(U32 x0, U32 y0, U32 x1, U32 y1) {
    assert((x0 <= x1) && (y0 <= y1));

    // Limits can't be greater than screen
    if (x1 >= ModeDesiredX) {
        x1 = ModeDesiredX - 1;
    }
    if (y1 >= ModeDesiredY) {
        y1 = ModeDesiredY - 1;
    }

    MouseBoxX0 = x0;
    MouseBoxY0 = y0;
    MouseBoxX1 = x1;
    MouseBoxY1 = y1;

    SetMousePos(MouseX, MouseY);
}

void ClearMouseBox() { SetMouseBox(0, 0, ModeDesiredX - 1, ModeDesiredY - 1); }

void ManageMouse() {
    MouseXDep = LibMouseXDep;
    MouseYDep = LibMouseYDep;

    LibMouseXDep = 0;
    LibMouseYDep = 0;
}

void PeekMouseMotion(S32 *dx, S32 *dy) {
    if (dx != NULL)
        *dx = LibMouseXDep;
    if (dy != NULL)
        *dy = LibMouseYDep;
}

void SetMouseMotion(S32 dx, S32 dy) {
    LibMouseXDep = dx;
    LibMouseYDep = dy;
}

void HandleEventsMouse(const PlatformEvent *event) {
    assert(event != NULL);

    const PlatformEvent *platformEvent = event;

    switch (platformEvent->type) {
    case PLATFORM_EVENT_MOUSE_MOTION: {
        S32 prevX;
        S32 prevY;
        S32 curX;
        S32 curY;

        WindowToSurfaceCoords((S32)(platformEvent->motion.x - platformEvent->motion.xrel),
                              (S32)(platformEvent->motion.y - platformEvent->motion.yrel),
                              &prevX, &prevY);
        WindowToSurfaceCoords((S32)platformEvent->motion.x, (S32)platformEvent->motion.y,
                              &curX, &curY);

        LibMouseXDep += curX - prevX;
        LibMouseYDep += curY - prevY;
        SetMousePos((U32)curX, (U32)curY);

        s_mouseMotionFlag = true;
        NotePointerSource(platformEvent->motion.touch);

        if (s_showSpriteAfterFirstMotion) {
            s_showSpriteAfterFirstMotion = false;
            FlagMouse = true;
        }
    } break;

    case PLATFORM_EVENT_MOUSE_BUTTON_DOWN:
        Click |= (platformEvent->button.button == 1) ? 1 : 0;
        Click |= (platformEvent->button.button == 2) ? 4 : 0;
        Click |= (platformEvent->button.button == 3) ? 2 : 0;
        NotePointerSource(platformEvent->button.touch);
        break;

    case PLATFORM_EVENT_MOUSE_BUTTON_UP:
        if (!platformEvent->button.touch)
            MousePointerMarkActivity();
        Click &= (platformEvent->button.button == 1) ? ~1 : Click;
        Click &= (platformEvent->button.button == 2) ? ~4 : Click;
        Click &= (platformEvent->button.button == 3) ? ~2 : Click;
        break;

    case PLATFORM_EVENT_MOUSE_WHEEL:
        TurnMouseWheelY((S32)lround((double)platformEvent->wheel.y));
        break;
    default:
        break;
    }
}

void TurnMouseWheelY(S32 notches) {
    // No finger makes a wheel event: this is a mouse or a touchpad.
    NotePointerSource(false);
    MouseWheelYAccum += notches;
    if (MouseWheelYAccum > MOUSE_WHEEL_ACCUM_CAP)
        MouseWheelYAccum = MOUSE_WHEEL_ACCUM_CAP;
    if (MouseWheelYAccum < -MOUSE_WHEEL_ACCUM_CAP)
        MouseWheelYAccum = -MOUSE_WHEEL_ACCUM_CAP;
}

S32 ConsumeMouseWheelY(void) {
    S32 v;

    v = MouseWheelYAccum;
    MouseWheelYAccum = 0;
    return v;
}

// =============================================================================
#ifdef __cplusplus
}
#endif
