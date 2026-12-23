// What lba2cc's answer files (OPTIONS_RUN, OPTIONS_HOST, OPTIONS_UI) call of each other. Not
// the menu prototype's: its carried files never include this.
#ifndef OPTIONS_ANSWER_H
#define OPTIONS_ANSWER_H

#include <SYSTEM/ADELINE_TYPES.H>

// For the host answer (OPTIONS_HOST.CPP): a frame's input, and the keys held as the menu opens.
void Options_HostFrame(void);
void Options_HostReset(void);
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
// in use (-1 off the list, set from the console or the command line), that size, whether it is
// the 640x480 Original anchor, and whether it is above 480 rows, which is not finished yet.
struct GameScreen {
    int count;
    int at;
    unsigned w, h;
    bool classic;
    bool unfinished;
};
void Options_GameScreen(GameScreen *out);
bool Options_GameCanWindow(void); // a window is possible here: no Fullscreen row on a phone or TV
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
// Today's Controller page, run to its end: the Keys and buttons row opens it.
void Options_GameControllerPage(void);

#endif
