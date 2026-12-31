/*--------------------------------------------------------------------------*/
#ifndef JOYSTICK_H
#define JOYSTICK_H

#include <SYSTEM/ADELINE_TYPES.H>
#include <PLATFORM/PLATFORM.H>

#ifndef LBA2_GAMEPAD_DEADZONE_DEFAULT
#define LBA2_GAMEPAD_DEADZONE_DEFAULT 8000
#endif

#ifdef __cplusplus
extern "C" {
#endif

/*--------------------------------------------------------------------------*/
// GamepadDeadzone config, SDL axis units (0..32767). Play reads the sticks with it as it is;
// any other poll with no less than about 10% (MENU_DEADZONE in JOYSTICK.CPP).
extern S32 JoystickDeadzone;

/*--------------------------------------------------------------------------*/
void InitJoystick(void);
void EndJoystick(void);
void DetectJoys(void);
void UpdateJoystick(void);
void GetJoys(U32 *bitfield);
void HandleEventsJoystick(const PlatformEvent *event);

// Whether the next polls are the main loop's (1), where the player's deadzone holds as it is,
// or a menu's, a film's or a message's (0). Set before every poll, as the bindings' is.
void Joystick_SetGameplay(S32 gameplay);

// True iff a gamepad is connected. Use this to gate gamepad-dependent
// code paths; there is no separate enable flag — if a pad is connected, it's on.
S32 JoystickIsPresent(void);

// The kind of pad being played with: the one last touched when several are connected.
// NONE when there is none.
PlatformGamepadKind JoystickGetKind(void);

// The pad's A, which confirms in a menu, comes as K_GAMEPAD_B: a Nintendo pad's is on the right.
// Not with SDL2, which gives that pad's buttons by their labels.
S32 Joystick_EastConfirms(void);

// The word for a kind in the log and on the console: none, xbox, playstation, nintendo, other.
const char *Joystick_KindName(PlatformGamepadKind kind);

// The pads connected, in the order they came: name (NULL past the last one), kind, and
// whether it is the one in use.
S32 JoystickGetCount(void);
const char *JoystickGetInfo(S32 index, PlatformGamepadKind *kind, S32 *inUse);

// The `devices` console command: answer as if a pad of this kind were connected, or, with
// NONE, as if there were none. A real pad then plays as that kind; with NONE it plays
// nothing. PretendOff goes back to what is connected.
void Joystick_Pretend(PlatformGamepadKind kind);
void Joystick_PretendOff(void);
S32 Joystick_IsPretending(void);

// Raw right-stick axes (SDL units, -32767..32767), cached each frame by
// UpdateJoystick. Writes 0,0 when no pad is open. Used by the analog camera
// (EXTFUNC) when it owns the right stick.
void JoystickGetRightStick(S16 *x, S16 *y);

// Session recording and the `stick` console command: put the three values back that
// UpdateJoystick derives and clears on every poll. Called between that clear and the
// read, which is where the input poll's hooks sit.
void Joystick_SetReplayState(U32 firstPressed, S16 rsx, S16 rsy);

// Put the cached axes back after UpdateJoystick has cleared them, without touching the
// first-pressed scancode: a stick is not a button and must not claim to be one.
void Joystick_SetRightStick(S16 x, S16 y);

// Report a pad as present without one being plugged in. The analog camera is the only
// thing gated on presence, so this is what lets a replayed or injected right stick
// reach it. A run with a real pad open reports present whatever this says.
void Joystick_SetVirtualPad(S32 present);

// What a recording says JoystickIsPresent answered, over the machine's own pad and over the
// `devices` pretending: 1 or 0. -1 puts the live answer back.
void Joystick_SetReplayPresence(S32 present);

// Human-readable controller name for the boot log, or "not detected".
const char *JoystickGetName(void);

// Virtual scancode of the first gamepad button/stick/trigger pressed this
// frame (edge-detected), or 0 if none. Used to feed MyKey so "press any key"
// waits light up on any pad input without per-callsite changes.
U32 JoystickFirstPressedScancode(void);

// True if a gamepad *button* (face, Start/Back/Guide, shoulder, D-pad,
// stick-click) was newly pressed this frame -- excludes the analog sticks and
// triggers, which drift/rest past the deadzone. For "press any button" prompts
// (e.g. the credits skip) that must not fire on stick drift. Poll the pad first.
S32 JoystickButtonPressed(void);

// True for a pad scancode that is a button (as JoystickButtonPressed counts them), false for a
// stick direction, a trigger or anything that is not a pad scancode.
S32 Joystick_IsButtonScancode(U32 scancode);

#ifdef __cplusplus
}
#endif

/*--------------------------------------------------------------------------*/
#endif //JOYSTICK_H

/*--------------------------------------------------------------------------*/
