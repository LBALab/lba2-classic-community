// The new menu as the rest of lba2cc sees it (docs/plan/MENU_PLAN.md): the calls that open it.
// Which menu Options opens is GAMEMENU.H's MenuSystemChoice. Everything else in SOURCES/OPTIONS
// is the menu's own.
#ifndef OPTIONS_RUN_H
#define OPTIONS_RUN_H

#include <SYSTEM/ADELINE_TYPES.H>

#include <stddef.h> // size_t

// The new menu, from OptionsMenu's door once it has set the screen up as for its own pages,
// until the player leaves it. It opens on the hub, which lists the Options pages that have
// come over (the plan's M2), or, switched, on the Menu system row, for a player who has just come
// from today's. TRUE when that row was turned back to Original: today's Options is next.
S32 Options_Run(S32 switched);

// The game menu, from MainGameMenu's door once it has built GameMainMenu and set the screen up:
// inGame says a game is behind it. It returns what the player chose, as DoGameMenu does: the
// row's text number in TEXT.HQR, or one of the two answers without a row. MainGameMenu carries
// it out. A save it makes itself, and stays up.
enum {
    GAME_CHOICE_RESUME = 70, // the current save
    GAME_CHOICE_NEW,
    GAME_CHOICE_LOAD,
    GAME_CHOICE_SAVE,
    GAME_CHOICE_OPTIONS, // the Menu system row turned back to Original: today's Options is next
    GAME_CHOICE_QUIT,
    GAME_CHOICE_BACK = 1000,       // Esc: back to the game in progress
    GAME_CHOICE_LOAD_TAKEN = 9997, // a save chosen on Load game: GamePathname and PlayerName are its
    GAME_CHOICE_REEL = 9998,       // left alone, or Shift+D: the attract reel
    GAME_CHOICE_NONE = 9999        // nothing to do: the menu opens again
};
S32 Options_RunGameMenu(S32 inGame);

// Load game alone, over the game, for play's Load key: TRUE with GamePathname and PlayerName the
// chosen save's, FALSE when the player went back or there is no save.
S32 Options_RunLoadGame(void);
// Save game alone, over the game, for play's Save key: TRUE when a save was made, FALSE when the
// player went back.
S32 Options_RunSaveGame(void);
// Play, or a picture over the whole screen, is next: nothing of the menu stays painted over it.
void Options_NothingLeft(void);
// Where on screen the save's picture was; left as given if the screen's size changed since.
void Options_PicturePlace(S32 *x, S32 *y, S32 *w, S32 *h);

// The More options page alone, from today's Advanced options; the screen is left as a page of
// today's menu leaves it for the page under it.
void Options_RunMore(void);

// What the menu paints over a frame as it is presented, in true colour: the game menu's title. The
// frame is w x h pixels, pitch in bytes, made from the 8-bit canvas (w bytes a row) in palette.
// The mouse pointer stays on top; canvas is written to for that and left as it was.
// PaintsOver: there is something to paint, so the frame must be handed over in true colour.
bool Options_PaintsOver(void);
void Options_PaintOver(U32 *argb, U32 pitch, U32 w, U32 h, U8 *canvas, const U8 *palette);

// For a script's `waitfor`: non-zero while the new menu's loop has the frame (not while today's
// Controller page, which Keys and buttons runs, has it), with the top page's English name and
// the cursor row's label as the menu trace writes them (either may be NULL).
int Options_ScriptState(char *page, size_t pageCap, char *cursor, size_t cursorCap);

// The new menu's console commands (menutrace), registered from Console_RegisterAll.
void Options_RegisterCommands(void);

#endif
