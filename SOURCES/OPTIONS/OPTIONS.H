// The Options menu: pages as data, two layouts.
#pragma once

#include <stdio.h>

void Menu_Init();
// The menu started as Menu_Init starts it, but open on one page alone: Esc there leaves.
void Menu_OpenAlone(int page);
// How many fake saves Menu_Init and Menu_Reset make (20 unless --saves says).
void Menu_SetSavesAtStart(int n);
// What the pretend game plays (a save's name, AUTOSAVE, or "" for a new game), for the self test.
const char *Menu_PlayingWhat();
// Everything back as a fresh start has it: switches, settings, bindings, pages.
void Menu_Reset();
void Menu_Update(); // reads this frame's keys
void Menu_Draw();

// The prototype's switches (every review switch was pruned 2026-11-12). Names are what
// the control channel and the trace use.
//   overlay  1 = show the prototype's key list (F1)
//   padnames the Button names row: 0 Auto (the connected pad's), 1 Xbox, 2 PlayStation, 3 Nintendo (F11)
//   whole    1 = help shown whole, not typed (the self test)
//   keyboard 0 = as a console before a key is typed (no Keyboard view or Tab)
bool Menu_SetSwitch(const char *name, int value);
// A short note at the bottom right for two seconds, as switches show theirs.
void Menu_Toast(const char *text);
// Esc on Quit's screen ("The game would close here"): end the prototype.
bool Menu_WantsQuit();
// After the screen changed: the note with its size and canvas, and a trace line.
void Menu_NoteScreen();
int Menu_GetSwitch(const char *name);
// The Button names row: 0 Auto, 1 Xbox, 2 PlayStation, 3 Nintendo.
int Menu_ButtonNames();
bool Menu_Set(const char *setting, int value); // a fake setting by name
bool Menu_Open(const char *page);              // jump to a page by name (cursor on its first row)

// Everything on screen and in the model, as one JSON object on one line.
void Menu_WriteState(FILE *out);
// Widths of every label, value and help string (game font, logical pixels).
void Menu_WriteMeasure(FILE *out);
