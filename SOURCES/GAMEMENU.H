#ifndef GAMEMENU_H
#define GAMEMENU_H

#include "MENU_LABELS.H"
#include "UI_LAYOUT.H" /* UI_CENTER_X */

#ifdef DEMO
extern S32 FlagShowEndDemo;
#endif

/* Which menu Options opens: today's (Original), or the new one in SOURCES/OPTIONS (lba2cc).
   The Menu system row on both menus, menu_system in the console, lba2.cfg's MenuSystem; no
   preset sets it. */
enum MenuSystem { MENU_SYSTEM_ORIGINAL,
                  MENU_SYSTEM_LBA2CC };
extern S32 MenuSystemChoice;
/* What is behind the new menu when there is no game under it (MenuBackground in lba2.cfg). */
enum MenuBackgroundKind { MENU_BACKGROUND_PICTURE, // the 1997 menu's
                          MENU_BACKGROUND_BLUE,
                          MENU_BACKGROUND_TWINSUN, // the planet, turning
                          MENU_BACKGROUND_OFF };
extern S32 MenuBackground;
/* The new menu's letters (MenuFont in lba2.cfg). The original menu, dialogue and the rest of the game
   keep the game's. */
enum MenuFontKind { MENU_FONT_GAME,
                    MENU_FONT_ZILLA }; // Zilla Slab Bold
extern S32 MenuFont;
/* Whose names the new menu's prompts call a pad's buttons by (MenuButtonNames in lba2.cfg): the
   pad's own, or a kind's for a pad that says it is another. */
enum MenuButtonNamesKind { MENU_BUTTON_NAMES_AUTO,
                           MENU_BUTTON_NAMES_XBOX,
                           MENU_BUTTON_NAMES_PLAYSTATION,
                           MENU_BUTTON_NAMES_NINTENDO };
extern S32 MenuButtonNames;
/* The title's picture is behind the menus, not a scene: where MenuBackground is drawn instead. */
S32 GameMenu_TitleBehind(void);

/* The new menu asks before saving over a save, and before a new game over play that is in no save
   of the player's; the 1997 menu asked neither. 0: as 1997, no question, and Save game opens on the
   save being played, so a runner saves and reloads with one press each. lba2.cfg's
   AskBeforeOverwriting. */
extern S32 MenuAskOverwrite;

/* The shade behind and inside the menus. FlagShadeMenu is lba2.cfg's, defined in GLOBAL.CPP. */
#define MENU_SHADE_LVL 11  // Shade à l'interieur des menus
#define SCREEN_SHADE_LVL 8 // Shade sous les menus
extern S32 FlagShadeMenu;

/*--------------------------------------------------------------------------*/
extern void Init3DView(void); /* a Func_Init3DView (PTRFUNC.H) */
/*--------------------------------------------------------------------------*/
extern void Init3DGame(void);
/*--------------------------------------------------------------------------*/
extern void SetDetailLevel(void);
/*--------------------------------------------------------------------------*/
extern void MessageTransp(char *mess, S32 coul, S32 moving);
/*--------------------------------------------------------------------------*/
extern void InitMenuIncrustText(const char *text, S32 sprite, S32 time);
/*--------------------------------------------------------------------------*/
extern void DrawFireBar(S32 xmin, S32 ymin, S32 xmax, S32 ymax, S32 coul);
/*--------------------------------------------------------------------------*/
/* Plasma/fire highlight bar on the active menu option. Sits horizontally
   centred, LargeurMenu wide. The bar's x-range mirrors the
   DrawOneString/DrawOneChoice box (x ± LargeurMenu/2), and those callers centre
   on UI_CENTER_X, so this macro has to use the same anchor or the highlight
   slides off the menu items. */
#define DrawFire(y, coul) DrawFireBar(UI_CENTER_X - LargeurMenu / 2, \
                                      y,                             \
                                      UI_CENTER_X + LargeurMenu / 2, \
                                      y + HAUTEUR_STANDARD,          \
                                      coul)
/*--------------------------------------------------------------------------*/
extern int my_sort_function(const void *a, const void *b);
/*--------------------------------------------------------------------------*/
extern S32 PlayerGameList(char **ptrlistname, char *listname, S32 flagnew);
/*--------------------------------------------------------------------------*/
extern S32 FindPlayerFile(void);
/*--------------------------------------------------------------------------*/
extern void DrawOneString(S32 x, S32 y, char *playername, S32 draw);
/*--------------------------------------------------------------------------*/
extern void ClearOneString(S32 x, S32 y);
/*--------------------------------------------------------------------------*/
extern void DrawSingleString(S32 x, S32 y, char *string);
/*--------------------------------------------------------------------------*/
extern S32 InputPlayerName(S32 choice, char *name);
/*--------------------------------------------------------------------------*/
extern S32 ChoosePlayerName(S32 mess, S32 flagflip, S32 flagnew);
/*--------------------------------------------------------------------------*/
extern void ShowGameSaveResult(S32 saved);
extern void FinishSaveRename(S32 saved);
/*--------------------------------------------------------------------------*/
extern void DrawOneChoice(S32 x, S32 y, S32 type, S32 num, S32 select);
/* A Sound page's sounds, today's and the new menu's (SOURCES/OPTIONS/OPTIONS_UI.CPP):
   what a volume row plays while the cursor is on it (type as DrawOneChoice's: 2 samples,
   3 voices, 4 music, 5 CD, 6 master; TRUE when it started a sound), and the paused game
   samples let play while the page is up (Open returns whether they were paused). */
extern S32 GameMenu_PreviewVolume(S32 type);
extern S32 GameMenu_SoundPageOpen(void);
extern void GameMenu_SoundPageClose(S32 wasPaused);
/* Today's Display rows, which the new menu's Display and graphics page steps too: the
   resolution round the list (TRUE when it switched), Fullscreen, Vsync, and the rendering rows
   (0 Texture filter, 1 Dithered shading, 2 Scaling) as each shows and steps. */
extern S32 GameMenu_StepResolution(S32 dir);
extern void GameMenu_ToggleFullscreen(void);
extern S32 GameMenu_VSync(void);
extern void GameMenu_ToggleVSync(void);
extern S32 GameMenu_RenderValue(S32 row);
extern void GameMenu_RenderStep(S32 row, S32 dir);
/* Today's Controller page, the keyboard and gamepad binding screens, which the new menu's Keys
   and buttons row opens until it has a page of its own. */
extern S32 GereControllerMenu(void);
/*--------------------------------------------------------------------------*/
extern void DrawGameMenu(U16 *ptrmenu, S32 justone);
/*--------------------------------------------------------------------------*/
extern S32 DoGameMenu(U16 *ptrmenu);
/*--------------------------------------------------------------------------*/
extern S32 OptionsMenu(S32 flagflip);
/* Harness hook: arm a one-shot screenshot inside the next DoGameMenu call.
   After a countdown of iterations (long enough for the menu to fade in and
   settle), Control_ScreenshotTo writes the settled frame to the supplied
   path and DoGameMenu returns 1000 (the "ESC" sentinel) so the wrapping
   menu loop exits cleanly.
   Pass NULL or "" to disarm.  Used by the console "ui menu-options <path>"
   verb. */
extern void GameMenu_RequestCapture(const char *path);
/* Harness hook: capture the boot-time main game menu (Resume / New Game /
   Load / Options / Quit -- the screen the player sees at launch).  Does
   the minimal MainGameMenu setup (loads the PCR_MENU background bitmap,
   InitPlasmaMenu, BuildGameMainMenu, InitDial(0)), arms GameMenu_RequestCapture,
   then drives DoGameMenu(GameMainMenu) which captures and returns 1000.
   Skips the surrounding MainGameMenu while-loop, fade transitions, and any
   case-driven cinematic playback so the verb is non-blocking. */
extern void GameMenu_MainCapture(const char *path);
/* Harness hook: capture the main game menu as Esc opens it in play, over the
   dimmed scene, then go back to the game as Resume does. */
extern void GameMenu_PauseCapture(const char *path);
/* For a script's `waitfor`: non-zero while a 1997 menu (DoGameMenu) has the frame, with
   *isMain set for the title menu and the cursor row's text in the game's own encoding
   (either may be NULL). */
extern S32 GameMenu_ScriptState(S32 *isMain, char *choice, U32 cap);
/* What the new menu's game menu asks of the game (GAMEMENU.CPP says more at each): whether
   the main menu as last built offers a row, by its text number; the current save's picture
   (160x120, FALSE without one); whether New game would lose play no named save holds; the
   fade in after a fade out; Options closed as OptionsMenu closes; a cheat code typed, what
   it says or NULL. */
extern S32 GameMenu_Offers(S32 id);
extern S32 GameMenu_CurrentPicture(U8 *out);
extern S32 GameMenu_PlayUnsaved(S32 inGame);
extern S32 GameMenu_SavePicture(const char *path, U8 *out);
extern S32 GameMenu_TakeSave(const char *path, const char *name);
extern S32 GameMenu_PlayingSave(void);
extern void GameMenu_ErrorSound(void);
extern void GameMenu_ScreenPicture(U8 *out);
extern S32 GameMenu_NameFree(const char *name);
extern S32 GameMenu_Save(const char *path, const char *name);
extern void GameMenu_SaveResultSound(S32 saved);
/* Play's Save key: the save is chosen, written, and the player told how it went. */
extern void GameMenu_SaveFromPlay(void);
/* Play's Load key: the save to load, from whichever menu is up; FALSE for none. Once it is
   loaded, GameMenu_ZoomLoaded grows its picture to the screen; y is the picture's in today's list. */
extern S32 GameMenu_ChooseSaveToLoad(void);
extern void GameMenu_ZoomLoaded(S32 y);
extern void GameMenu_FadeIn(void);
extern U8 *GameMenu_Palette(void);      /* the menus' own, 256 r g b */
extern S32 GameMenu_CaptureArmed(void); /* the next frame is a `ui` capture's */
extern void GameMenu_OptionsLeft(void);
extern const char *GameMenu_CheatTyped(void);
/* Capture Options entered from the boot menu. Returns whether every visible
   indexed pixel matches the composed page, including the restored backdrop. */
extern S32 GameMenu_MainOptionsCapture(const char *path);
/* Whether the last menu capture's presented frame matched the composed page
   (every visible indexed pixel). FALSE until a capture has fired. */
extern S32 GameMenu_CaptureMatchesPresented(void);
/* A menu loop's frame: when a capture is armed and its countdown has run out, saves the frame
   as presented and returns TRUE, and the loop leaves as on Esc. DoGameMenu and the new menu's
   loop (SOURCES/OPTIONS/OPTIONS_RUN.CPP) each call it once a frame. */
extern S32 GameMenu_TakeArmedCapture(void);
/* Harness hook: capture the Display submenu (Phase 2 runtime-resolution
   UX). Mirrors GameMenu_MainCapture: does the minimal pre-pass the regular
   OptionsMenu -> GereDisplayMenu path does (InitPlasmaMenu, palette
   sync, dial bank), arms GameMenu_RequestCapture, drives DoGameMenu on the
   DisplayMenu array. The capture site inside DoGameMenu fires and
   returns 1000. Background pixels come from the caller's Log/Screen
   state -- `ui --black-bg display` clears them first; the plain verb
   composites over the live scene. */
extern void Display_MainCapture(const char *path);
/* Harness hook: capture the resolution sub-page (the list opened from the
   Display submenu's Resolution row). Like Display_MainCapture but builds the
   runtime ResolutionMenu first, then drives DoGameMenu on it. */
extern void Resolution_MainCapture(const char *path);
/* Harness hook: capture the Advanced options page, as Display_MainCapture. */
extern void Advanced_MainCapture(const char *path);
/* Harness hook: capture the Camera page (opened from Advanced options), the same way. */
extern void Camera_MainCapture(const char *path);
/*--------------------------------------------------------------------------*/
extern void VolumeOptions(void);
/*--------------------------------------------------------------------------*/
extern void SavedGameManagement(void);
/*--------------------------------------------------------------------------*/
extern S32 DeleteSavedGame(void);
/*--------------------------------------------------------------------------*/
extern void ZoomSavedGame(S32 x, S32 y);
/*--------------------------------------------------------------------------*/
extern void DrawScreenSave(U8 *ptr, S32 x, S32 y);
/*--------------------------------------------------------------------------*/
extern void DrawCadreSave(S32 x, S32 y);
/*--------------------------------------------------------------------------*/
extern S32 MainGameMenu(S32 load, S32 resumeInGame);
/*--------------------------------------------------------------------------*/
extern void GameAskChoice(S32 nummess);
/* Harness hook: drive GameAskChoice's two modal waits with held keys, so a
   headless run can reach the state a player reaches by hand. `pick` is pressed
   once the option list is up, past DoGameMenu's entry latch, which selects a row
   and gives the verb a deterministic exit the way the capture hooks give the
   other UI modals one. `press` is held from just after the chosen line starts
   speaking, which is the only moment a Menus/Esc press can be a FRESH one during
   playback -- the arm before Speak() masks anything already held, so an
   externally scheduled key cannot land in that window on its own.

   Scancodes, not input bits: this goes through Control_KeyHold, the only
   injection point a modal loop reads. Either may be 0 for "leave that wait
   alone". Disarmed on return. Used by the console `ui askchoice` verb. */
extern void AskChoice_RequestDrive(U32 pickScancode, U32 pressScancode);
/* Polls spent waiting on the chosen line in the last GameAskChoice, i.e. the skip loop
   alone. The whole modal is dominated by MyDial speaking the QUESTION, so a caller
   asking "did the press cut the line short" has to compare this and not the total:
   whether the answer outlasts the question is a property of the dialogue bank. */
extern U32 AskChoice_LastLinePolls(void);
/*--------------------------------------------------------------------------*/
extern void GameOver(void);
/*--------------------------------------------------------------------------*/
extern void Help(U8 flaggame);
/*--------------------------------------------------------------------------*/
extern void Credits(S32 mode);
/*--------------------------------------------------------------------------*/
extern S32 SlideShow(void);
/*--------------------------------------------------------------------------*/
/* Arm a one-shot frame write inside SlideShow's first frame and exit cleanly
   after capturing. Mirrors Inv_RequestCapture / GameMenu_RequestCapture /
   Dial_RequestCapture etc. Wire into the harness via `ui slideshow <path>`. */
extern void SlideShow_RequestCapture(const char *path);
/*--------------------------------------------------------------------------*/
extern void SlideDemo(int argc, char *argv[]);
/*--------------------------------------------------------------------------*/
/* Enter canned-demo mode: set DemoSlide = TRUE so ChangeCube's Rnd_Seed is seeded
   from the cube number via Demo_RngSeed (canonical per cube, host-independent).
   See issue #176. */
extern void BeginDemoSlide(void);
/*--------------------------------------------------------------------------*/
extern S32 AdelineLogo(void);
/*--------------------------------------------------------------------------*/
extern void DistribLogo(void);
/*--------------------------------------------------------------------------*/
extern S32 BumperLogo(void);
/*--------------------------------------------------------------------------*/
extern S32 ShowLogo(S32 numscr, S32 nsec);
/*--------------------------------------------------------------------------*/
#ifdef DEMO
extern void DemoLogo(void);
/*--------------------------------------------------------------------------*/
extern void DemoBumper(void);
#endif
/*--------------------------------------------------------------------------*/
extern void EffectPcx(U8 num, U8 *screen, U8 effect, U8 flagbcl);
/*--------------------------------------------------------------------------*/
extern void EffectPcxMess(U8 numpcx, U8 *screen, U8 effect, S32 mess);
/*--------------------------------------------------------------------------*/
extern void Introduction(void);
/*--------------------------------------------------------------------------*/

/* Localized labels for the runtime-resolution revert dialog (RES_SWITCH.CPP).
   Kept as a numeric index so RES_SWITCH doesn't need to see the menu's full
   label enum. The strings are sourced from the same 6-language table that
   GAMEMENU's other UI text uses; format-string entries have %u/%d args
   that the caller fills in via snprintf. */
enum ResDialogLabel {
    RES_DIALOG_TITLE = 0,      /* "Resolution changed" */
    RES_DIALOG_NOW_AT,         /* "Now running at %ux%u." */
    RES_DIALOG_KEEP_Q,         /* "Keep this resolution?" */
    RES_DIALOG_BTN_KEEP,       /* "Keep" — right button label (no countdown) */
    RES_DIALOG_BTN_REVERT_FMT, /* "Revert (%d)" — left button label, %d = seconds left */
    RES_DIALOG_LABEL_COUNT
};
extern const char *GetLocalizedResDialogLabel(int which);

/* The localized in-source menu string for `label`, in the current UI language.
   Returns UTF-8: run it through CopyUtf8ToCp850 / FormatUtf8ToCp850 before
   handing it to the font. See docs/TEXT.md. */
extern const char *GetLocalizedMenuLabel(enum MenuLocalizedLabel label);

#endif // GAMEMENU_H
