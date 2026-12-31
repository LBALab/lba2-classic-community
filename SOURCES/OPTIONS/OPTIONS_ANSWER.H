// What lba2cc's answer files (OPTIONS_RUN, OPTIONS_HOST, OPTIONS_UI) call of each other. Not
// the menu prototype's: its carried files never include this.
#ifndef OPTIONS_ANSWER_H
#define OPTIONS_ANSWER_H

#include <SYSTEM/ADELINE_TYPES.H>

// For the host answer (OPTIONS_HOST.CPP): a frame's input, and the keys held as the menu opens.
void Options_HostFrame(void);
void Options_HostReset(void);
void Options_HostNoPointer(void); // as after a key: no mouse or finger is in use
// A frame's pointer for the self test: at x, y of the canvas, the left button (or a finger) down or not.
void Options_HostPoint(S32 x, S32 y, bool held, bool finger);
void Options_HostRightClick(void);
// The key or button the page's wait finds pressed next, for the self test.
void Options_HostNextPress(U32 code);
// The console the Console row opened (Host_OpenConsole) is up; not one F12 opened.
bool Options_ConsoleFromRow(void);
void Options_ConsoleClosed(void);

// What the loop and the host read of the game itself. Answered in OPTIONS_UI.CPP, the one file of
// the menu's that reads it (OPTIONS_HOST.CPP and OPTIONS_RUN.CPP include INPUT.H, which declares
// MyKey, for the input calls, but ask through here); none of the menu includes C_EXTERN.H,
// so it stays out of DEFINES.H's fan-in (scripts/ci/check-build-graph.py).
S32 Options_GameKey(void);        // the key the last input read saw (MyKey)
bool Options_GameMenuMouse(void); // the menus take the mouse and touch (MenuMouse, FlagMenuMouse)
S32 Options_TakeCapture(void);    // an armed `ui` capture's frame, once due (GameMenu_TakeArmedCapture)
bool Options_GameSpeaks(void);    // the data has speech, so the Voices volume means something (FlagSpeak)
bool Options_GameHasVoices(void); // the copy has voices in some language, so a Voices language row has choices
// The Sound page's sounds, as today's plays them: what the volume row of setting s plays while
// the cursor is on it (true when it started a sound), and the paused game samples let play while
// the page is up (Open says whether they were paused, for Close).
bool Options_GameSoundPreview(int s);
S32 Options_GameSoundPageOpen(void);
void Options_GameSoundPageClose(S32 wasPaused);
// The Display and graphics page's rows, as today's Display rows do them (GAMEMENU.CPP); the
// screen's size and Fullscreen go through the host door (Host_StepScreen, Host_SetFullscreen).
// The sizes the Resolution row steps through, read in one go: how many, the place of the size
// in use (-1 off the list, set from the console or the command line), that size, and whether it
// is the 640x480 Original anchor.
struct GameScreen {
    int count;
    int at;
    unsigned w, h;
    bool classic;
};
void Options_GameScreen(GameScreen *out);
bool Options_GameCanWindow(void);  // a window is possible here: no Fullscreen row on a phone or TV
bool Options_GameMouseTurns(void); // there is a mouse, and it may turn the camera (MouseCamera)
bool Options_GameStickTurns(void); // the right stick may turn the camera (GamepadCameraAnalog)
bool Options_GameHasPad(void);     // a gamepad is connected (JoystickIsPresent)
bool Options_GameVSync(void);
void Options_GameToggleVSync(void);
// The frame count in a corner during play (DebugFps, the console's `fps`); never saved.
bool Options_GameFps(void);
void Options_GameToggleFps(void);
int Options_GameRenderValue(int row); // 0 Texture filter, 1 Dithered shading, 2 Scaling
// The software renderer draws: the three rendering rows are its settings, and a GPU renderer
// reads none of them.
bool Options_GameSoftwareRenderer(void);
bool Options_GameHasGpuRenderer(void); // the build has GPU renderers, so the Renderer row has a choice
void Options_GameRenderStep(int row, int dir);

// The game menu (GAMEMENU.H says more). The rows are the ones today's main menu would have.
bool Options_GameOffers(S32 id);
bool Options_GamePicture(U8 *out); // the current save's, SAVE_PICTURE_W x SAVE_PICTURE_H
bool Options_GamePlayUnsaved(bool inGame);
// The saves of Load game (GAMEMENU.H).
bool Options_GameSavePicture(const char *path, U8 *out);
bool Options_GameTakeSave(const char *path, const char *name);
int Options_GamePlayingSave(void);
void Options_GameErrorSound(void);
// Save game (GAMEMENU.H).
void Options_GameScreenPicture(U8 *out);
bool Options_GameNameFree(const char *name);
bool Options_GameSave(const char *path, const char *name);
void Options_GameSaveResultSound(bool saved);
bool Options_GameSavedFromPlay(void); // a save was made on the page the Save key opened
void Options_GameFadeIn(void);
bool Options_GameCaptureArmed(void);     // a `ui` capture takes this frame: nothing plays in it
const U8 *Options_GameMenuPalette(void); // the palette the menus are shown in, 256 r g b
void Options_GameOptionsLeft(void);
const char *Options_GameCheatTyped(void);
bool Options_GameNewMenu(void); // menu_system is still lba2cc: Options can turn it back

// The game door's state (OPTIONS_GAME.CPP), for the run of the menu it is about.
void Options_GameMenuBegin(bool inGame); // the game menu is about to open
S32 Options_GameMenuEnd(void);           // it closed: the player's choice (GAME_CHOICE_*)
// The current save's picture (NULL without one, or in a game) or a save's on Load game.
struct GameSpot;
const U8 *Options_GameSpotPicture(const GameSpot &spot);
int Options_GameReadSaves(void); // reads the save folder again: how many named saves
// How long nothing has been pressed or pointed at (OPTIONS_HOST.CPP), and Shift+D, which plays
// the reel at once.
U32 Options_HostIdleMs(void);
void Options_HostNotIdle(void); // the console is up, and takes the keys
bool Options_HostReelKey(void);

// The self test (OPTIONS_SELFTEST.CPP): console `menu_selftest` arms it, and the next Options from
// play runs it in the loop's place. TakeArmed says so once.
void Options_RegisterSelftest(void);
bool Options_SelftestTakeArmed(void);
void Options_SelftestRun(void);

#endif
