#pragma once

#include <PLATFORM/PLATFORM.H>

#include <SYSTEM/ADELINE_TYPES.H>

// -----------------------------------------------------------------------------
#ifdef __cplusplus
extern "C" {
#endif

// --- Public state ------------------------------------------------------------
extern bool FlagMouse;      ///< Display mouse if true
extern volatile S32 Click;  ///< Mouse button click flags. Left = 1; Right = 2
extern volatile U32 MouseX; ///< Mouse X position relative to window
extern volatile U32 MouseY; ///< Mouse Y position relative to window
extern S32 MouseXDep;       ///< Mouse relative motion in the X axis
extern S32 MouseYDep;       ///< Mouse relative motion in the Y axis

/// Accumulated vertical mouse wheel delta (surface coords) since last consume.
extern volatile S32 MouseWheelYAccum;

extern S32 MouseSpriteGraphicNum;      ///< Id of graphic for mouse cursor
extern const void *MouseSpriteGraphic; ///< Memory of graphic for mouse cursor

/// True when the software cursor should be composited this frame (respects idle hide).
bool MouseSpriteShouldDraw(void);

/// True when mouse has moved since last call (edge-consuming).
bool MouseConsumeMotionFlag(void);

/// True when there is a mouse to set up. A desktop always has one, a trackpad included; a
/// phone or a console has one once it has moved, clicked or scrolled. A finger is not one.
bool Mouse_IsPresent(void);

/// What the `devices` console command makes Mouse_IsPresent answer, to try a menu as a
/// machine with other hardware shows it. Presence only: a real mouse still points.
typedef enum MousePretend {
    MOUSE_PRETEND_OFF,
    MOUSE_PRETEND_PRESENT,
    MOUSE_PRETEND_ABSENT
} MousePretend;
void Mouse_SetPretend(MousePretend pretend);

/// What a recording says Mouse_IsPresent answered, over the machine's own mouse and over the
/// pretending: 1 or 0. -1 puts the live answer back.
void Mouse_SetReplayPresence(S32 present);

// --- Initialization ----------------------------------------------------------
void InitMouse();
void EndMouse();

// --- Interface ---------------------------------------------------------------
void ShowMouse(bool show);
/// Like ShowMouse(true), but the software sprite stays off until the next mouse motion (menus).
void ShowMouseAfterFirstMotion(void);
void SetMousePos(U32 x, U32 y);
void SetMouseBox(U32 x0, U32 y0, U32 x1, U32 y1); ///< Set mouse position limits
void ClearMouseBox();                             ///< Reset mouse position limits to screen size

void ManageMouse();
void HandleEventsMouse(const PlatformEvent *event);

/// Relative motion the next ManageMouse will deliver, i.e. what has arrived since the
/// last drain. Read between the event pump and the drain, which is where the input poll
/// sits: MouseXDep at that point is still the previous frame's.
void PeekMouseMotion(S32 *dx, S32 *dy);
/// Replace it. A harness mouse adds to what it read; a replay overwrites, so a device
/// moved during a replay cannot reach the game.
void SetMouseMotion(S32 dx, S32 dy);

/// Turn the wheel by `notches` (up is positive), as a wheel event does: into the
/// accumulator ConsumeMouseWheelY drains, under the same cap.
void TurnMouseWheelY(S32 notches);

/// Returns accumulated vertical wheel motion since last call and clears the accumulator.
S32 ConsumeMouseWheelY(void);

// =============================================================================
#ifdef __cplusplus
}
#endif
