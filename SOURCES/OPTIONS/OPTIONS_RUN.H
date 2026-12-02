// The new menu as the rest of lba2cc sees it (docs/plan/MENU_PLAN.md): which menu is up, and
// the calls that open the new one. Everything else in SOURCES/OPTIONS is the menu's own.
#ifndef OPTIONS_RUN_H
#define OPTIONS_RUN_H

#include <SYSTEM/ADELINE_TYPES.H>

// Which menu Options opens: today's (Original), or the new one (lba2cc). Experimental:
// the console's menu_system and lba2.cfg's MenuSystem; no preset sets it.
enum MenuSystem { MENU_SYSTEM_ORIGINAL,
                  MENU_SYSTEM_LBA2CC };
extern S32 MenuSystemChoice;

// The new menu, from OptionsMenu's door once it has set the screen up as for its own pages,
// until the player leaves it. Until the Options pages come over it opens on More options.
void Options_Run(void);

// The More options page alone, from today's Advanced options; the screen is left as a page of
// today's menu leaves it for the page under it.
void Options_RunMore(void);

// For the host answer (OPTIONS_HOST.CPP): a frame's input, and the keys held as the menu opens.
void Options_HostFrame(void);
void Options_HostReset(void);

// What the loop and the host read of the game itself. Answered in OPTIONS_UI.CPP, the one file of
// the menu's that includes C_EXTERN.H, so the rest stay out of DEFINES.H's fan-in
// (scripts/ci/check-build-graph.py).
S32 Options_GameKey(void);     // the key the last input read saw (MyKey)
S32 Options_TakeCapture(void); // an armed `ui` capture's frame, once due (Menu_TakeArmedCapture)

#endif
