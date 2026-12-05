// What lba2cc's answer files (OPTIONS_RUN, OPTIONS_HOST, OPTIONS_UI) call of each other. Not
// the menu prototype's: its carried files never include this.
#ifndef OPTIONS_ANSWER_H
#define OPTIONS_ANSWER_H

#include <SYSTEM/ADELINE_TYPES.H>

// For the host answer (OPTIONS_HOST.CPP): a frame's input, and the keys held as the menu opens.
void Options_HostFrame(void);
void Options_HostReset(void);

// What the loop and the host read of the game itself. Answered in OPTIONS_UI.CPP, the one file of
// the menu's that reads it (OPTIONS_HOST.CPP and OPTIONS_RUN.CPP include INPUT.H, which declares
// MyKey, for the input calls, but ask through here); none of the menu includes C_EXTERN.H,
// so it stays out of DEFINES.H's fan-in (scripts/ci/check-build-graph.py).
S32 Options_GameKey(void);        // the key the last input read saw (MyKey)
S32 Options_TakeCapture(void);    // an armed `ui` capture's frame, once due (GameMenu_TakeArmedCapture)
bool Options_GameSpeaks(void);    // the data has speech, so the Voices volume means something (FlagSpeak)
bool Options_GameHasVoices(void); // the copy has voices in some language, so a Voices language row has choices
// The Sound page's sounds, as today's plays them: what the volume row of setting s plays while
// the cursor is on it (true when it started a sound), and the paused game samples let play while
// the page is up (Open says whether they were paused, for Close).
bool Options_GameSoundPreview(int s);
S32 Options_GameSoundPageOpen(void);
void Options_GameSoundPageClose(S32 wasPaused);

#endif
