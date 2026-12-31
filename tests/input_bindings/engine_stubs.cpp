/* Engine seams for the config and UI-input regressions. The held-key fixture
 * supplies physical key state; these stubs control console isolation without
 * linking the renderer or opening a controller.
 */
#include <SYSTEM/ADELINE_TYPES.H>
#include <SYSTEM/KEYBOARD.H>
#include <SVGA/DIRTYBOX.H>
#include <SVGA/SCREEN.H>

#include "CONSOLE/CONSOLE.H"
#include "JOYSTICK.H"
#include "TOUCH_INPUT.H"
#include "WEAPON_WHEEL.H"

// --- Keyboard state MyGetInput() copies out ---------------------------------
S32 Key = 0;
S32 MyKey = 0;
U8 TabKeys[TABKEYS_NUM_KEYS];
int TestConsoleOpen = 0;
int TestConsoleSuppress = 0;
S32 TestTouchGameplay = 0;
S32 TestStickGameplay = 0;      // as last set
S32 TestStickGameplayRead = -1; // as the last read of the pad found it
int TestPresents = 0;
int TestStaticBoxes = 0;
bool AppActive = true;

// --- Screen geometry the console's forced present reads ---------------------
U32 ModeDesiredX = 640;
U32 ModeDesiredY = 480;

extern "C" {
void BoxStaticAdd(S32, S32, S32, S32) { TestStaticBoxes++; }
void BoxUpdate(void) { TestPresents++; }
int Console_IsOpen(void) { return TestConsoleOpen; }
void Console_Update(void) {}
int Console_GetToggleScancode(void) { return 0; }
void Console_Pressed(int) {}
int Console_ShouldSuppressInputThisFrame(void) { return TestConsoleSuppress; }
int Console_InputIsolated(void) { return TestConsoleOpen || TestConsoleSuppress; }

void Joystick_SetGameplay(S32 gameplay) { TestStickGameplay = gameplay; }
void GetJoys(U32 *) { TestStickGameplayRead = TestStickGameplay; }
void TouchInput_SetGameplay(S32 gameplay) { TestTouchGameplay = gameplay; }
void TouchInput_EndGameplayPoll(void) {}
U32 JoystickFirstPressedScancode(void) { return 0; }
S32 Joystick_EastConfirms(void) { return 0; }
S32 Joystick_IsButtonScancode(U32) { return 0; }
}

void WeaponWheel_PollMouse(S32) {}
