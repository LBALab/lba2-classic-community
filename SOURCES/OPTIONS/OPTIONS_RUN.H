// The new menu as the rest of lba2cc sees it (docs/plan/MENU_PLAN.md): the calls that open it.
// Which menu Options opens is GAMEMENU.H's MenuSystemChoice. Everything else in SOURCES/OPTIONS
// is the menu's own.
#ifndef OPTIONS_RUN_H
#define OPTIONS_RUN_H

#include <stddef.h> // size_t

// The new menu, from OptionsMenu's door once it has set the screen up as for its own pages,
// until the player leaves it. It opens on the hub, which lists the Options pages that have
// come over (the plan's M2).
void Options_Run(void);

// The More options page alone, from today's Advanced options; the screen is left as a page of
// today's menu leaves it for the page under it.
void Options_RunMore(void);

// For a script's `waitfor`: non-zero while the new menu's loop has the frame (not while today's
// Controller page, which Keys and buttons runs, has it), with the top page's English name and
// the cursor row's label as the menu trace writes them (either may be NULL).
int Options_ScriptState(char *page, size_t pageCap, char *cursor, size_t cursorCap);

// The new menu's console commands (menutrace), registered from Console_RegisterAll.
void Options_RegisterCommands(void);

#endif
