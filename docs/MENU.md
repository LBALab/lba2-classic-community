# Game menu

Primary UI for start/load/save and options. Entry point: `Lba2Main()` in [SOURCES/PERSO.CPP](../SOURCES/PERSO.CPP) calls `MainGameMenu()`. In-game, Options/Save/Load keys open submenus; ESC/MENUS opens pause. Option changes are persisted in lba2.cfg at exit (see [CONFIG.md](CONFIG.md)).

## Menu tree

Hierarchy as displayed in-game. Text IDs in parentheses; `[if …]` = conditional visibility.

```
Main Menu
├── Resume (70)              [if CURRENTSAVE exists]
├── New Game (71)
├── Load (72)                 [if saves exist]
│   └── ChoosePlayerName → save slots (text 0–6)
├── Save (73)                 [if in game, SavingEnable]
│   └── ChoosePlayerName → save slots (text 0–6)
│       └── SavedConfirmMenu: Cancel (24) / Delete (48)
├── Options (74)
│   ├── Back (26)
│   ├── Display [custom localized label]
│   │   ├── Back (26)
│   │   ├── Resolution: <current> [custom localized label]
│   │   │   └── Back (26) + one row per resolution in the catalog
│   │   ├── Vsync OFF/ON          [custom localized label]
│   │   ├── Texture filter: Off / Horizontal / Bilinear [custom localized label]
│   │   ├── Dithered shading: Off / On                  [custom localized label]
│   │   ├── Scaling: Nearest / Linear / Pixel art       [custom localized label]
│   │   └── Fullscreen / Windowed [custom localized label, hidden on always-fullscreen devices]
│   ├── Sound volume (11)
│   │   ├── Back (26)
│   │   ├── Samples (19)       [slider]
│   │   ├── Voice (20)         [slider, if FlagSpeak]
│   │   ├── Music (21)         [slider]
│   │   └── General volume (23) [slider]
│   ├── Choose language [custom localized label]
│   │   ├── Back (26)
│   │   ├── Texts: <language> [custom localized label]
│   │   └── Voices: <language or None> [custom localized label, CDROM builds]
│   ├── Advanced options [custom localized label]
│   │   ├── Back (26)
│   │   ├── Reverse stereo channels OFF/ON (12/13)
│   │   ├── Detail Level (45)             [slider 0–3]
│   │   ├── Movie camera OFF/ON (46/47)
│   │   ├── Camera [custom localized label, community addition]
│   │   │   ├── Back (26)
│   │   │   ├── Outdoors: Auto / Original [custom localized label]
│   │   │   ├── Indoors: Auto / Original [custom localized label]
│   │   │   └── Indoors view: Middle / a corner [custom localized label, with Indoors on Auto]
│   │   ├── Movies at original size / Movies fit to screen [custom localized label]
│   │   └── Don't display text / Display text (16/17)
│   └── Controls [custom localized label]
│       ├── Back (26)
│       ├── Keyboard Config (14)
│       └── Configure gamepad [custom localized label]
└── Quit (75)
```

`DoGameMenu` returns the selected text ID, or `1000` for ESC.

## Navigation

Fixed UI controls navigate ordinary menus and save lists, inventory and memo pages, the behaviour selector, holomap and resolution confirmation:

| Action | Keyboard | Controller |
|---|---|---|
| Navigate up | Up / keypad 8 | Left stick up / D-pad up |
| Navigate down | Down / keypad 2 | Left stick down / D-pad down |
| Navigate left | Left / keypad 4 | Left stick left / D-pad left |
| Navigate right | Right / keypad 6 | Left stick right / D-pad right |

These controls are not configurable and do not consume the 36 gameplay slots or their 32-bit action word. Rebinding gameplay movement does not change UI navigation: custom movement keys such as WASD move the hero but do not navigate menus; use the fixed arrows/keypad or left stick/D-pad instead. RT/LT retain forward/backward in gameplay but do not navigate UI. Confirm, back, item use, page shortcuts and mouse controls are unchanged. Inventory and holomap drain held UI directions before returning, so a D-pad navigation gesture cannot cast its gameplay spell on exit.

Options → Controls contains only the gameplay keyboard and gamepad binding editors. Fixed navigation remains available inside those editors as a recovery path. On a pad the editors take the menu's own buttons, below, with Start and Back beside them.

### The pad's buttons

In both menus A confirms and B goes back, whatever the player bound them to. On a Nintendo pad they are the buttons marked A and B there, the other way round; on the Vita Circle confirms and Cross goes back. A menu's loop asks for this by polling with `MyGetMenuInput`; other screens, such as the inventory and the holomap, poll with `MyGetInput` and keep the bindings. A button held while a menu opens or closes does nothing until it is let go.

Start opens the game menu. The gamepad editor binds it to nothing else, and there it cancels the wait for a button. An `lba2.cfg` that already gave Start to another action keeps it, as long as another button of the pad opens the menu.

The new menu's Keys and buttons page ([OPTIONS_KEYS.CPP](../SOURCES/OPTIONS/OPTIONS_KEYS.CPP)) shows Start on Game menu as fixed, with room for a second button beside it. It changes the same tables as the 1997 screens, a key at a time, through [BINDINGS_EDIT.H](../SOURCES/BINDINGS_EDIT.H), and `lba2.cfg` keeps them under the same names.

[MENU_INPUT.CPP](../SOURCES/MENU_INPUT.CPP) reads the fixed physical keys and owns held-until-release suppression. `MyGetInput` in [INPUT.CPP](../SOURCES/INPUT.CPP) samples UI directions from the same keyboard/gamepad snapshot as gameplay without a second poll, isolates them while the console is open, and drains held UI keys in input waits. There are no UI binding tables or config entries.

The control harness's `key <scancode> <polls> <delay>` injector drives the same fixed controls inside modal loops, so navigation can be reproduced without a physical controller.

Inventory uses `WaitNoMenuInput` to drain UI directions in its own timer-save bracket. Resolution confirmation uses the same wait before restoring its modal timer. Waiting for release does not advance gameplay time or wait for unrelated gameplay controls such as RT.

## Terms

| Term | Definition |
|------|------------|
| CURRENTSAVE | Quick-save file (current.lba); Resume is shown when it exists |
| SavingEnable | Flag allowing Save; false during intro |
| FlagSpeak | Voice support; controls Voice sample preview and whether Display Text can be turned OFF |
| MainGameMenu | Entry point for the main menu |

## Entry and flow

- `MainGameMenu(load, resumeInGame)` in [SOURCES/GAMEMENU.CPP](../SOURCES/GAMEMENU.CPP). The game runs inside its loop: `MainLoop` returns when the player presses Menus, and the loop shows the menu again. `resumeInGame` is set only by a control-harness run, whose load is already done
- `BuildGameMainMenu()` builds the visible entries. With no save, as on a fresh install, they are New Game, Options Menu and Quit; the 1997 game went straight into the intro instead
- Plasma background, `InitPlasmaMenu()`, `FlagShadeMenu`

### Logo screens

A start shows the publisher's screen (`DistribLogo`, when the release declares one, see [VERSIONS.md](VERSIONS.md)) and Adeline's (`AdelineLogo`), then the title. A build of the 1997 demo has its bumper after them. With `community_splash` on (off by default) the port's own screen comes last ([SOURCES/COMMUNITY_SPLASH.CPP](../SOURCES/COMMUNITY_SPLASH.CPP)): the project's name, and under it, in the player's language, that it is a community port. It is one screen more, never in the place of another: the 1997 ones go from the publisher to the maker to the edition, and the port is the last hand on the game. For a start with it and no publisher's screen, `distrib logo off`. `ShowLogo` shows it as it does the publisher's, so it fades in and out, and any key, a pad's button or a click ends it. What skips the logos skips it too. Its picture is in the program, from [assets/splash](../assets/splash/README.md), which says how to put in another; nothing in it is the game's.

## Main menu structure

The main menu uses a template → build → drive flow:

| Component | Role |
|-----------|------|
| **RealGameMainMenu** | Static template array with all 6 entries (70–75). Never passed to `DoGameMenu` directly. |
| **BuildGameMainMenu** | Copies from template into `GameMainMenu`, filtering by runtime state. Resume only if `CURRENTSAVE` exists; Load only if `IsExistSavedGame()`; Save only if `!firstloop` and `SavingEnable`. Always includes New Game, Options, Quit. Updates `nb`, `ycenter` (275 without Resume, 335 when Resume is present), and default selection. |
| **DoGameMenu** | Generic driver for any menu array. Runs input loop (Up/Down, Fire/Action), handles sliders (type 2–7), language cycling (types 8–9), draws via `DrawGameMenu`, returns selected text ID or `1000` (ESC). Used for main menu, Options, Volume, etc. |

Flow: `RealGameMainMenu` (template) → `BuildGameMainMenu(firstloop)` → `GameMainMenu` (filtered) → `DoGameMenu(GameMainMenu)` → returns 70–75 or 1000.

With `menu_system` on lba2cc, the default, `ChooseInGameMenu` hands `GameMainMenu` to the new menu instead (`Options_RunGameMenu`, [SOURCES/OPTIONS/](../SOURCES/OPTIONS/)). It returns the same numbers, and `MainGameMenu` carries the choice out either way. Its title, the LBA 2 logo, is painted in true colour over the presented frame ([OPTIONS_LOGO.CPP](../SOURCES/OPTIONS/OPTIONS_LOGO.CPP), called from the pre-present hook in [PERSO.CPP](../SOURCES/PERSO.CPP)), so it is in no 8-bit buffer.

Its Load game page lists the save folder through [SOURCES/SAVELIST.CPP](../SOURCES/SAVELIST.CPP), where each row keeps its own file. The save the player picks is checked and put in `GamePathname` and `PlayerName` (`GameMenu_TakeSave`), and the menu returns `GAME_CHOICE_LOAD_TAKEN`. Play's Load key asks `GameMenu_ChooseSaveToLoad`, which opens that page alone, or today's list.

Its Save game page lists the same folder. The menu makes the save itself and stays up (`GameMenu_Save`), so `MainGameMenu` never sees the choice. Play's Save key calls `GameMenu_SaveFromPlay`, which opens that page alone, or today's list, and then shows "Game saved".

## Submenus

- **Options** (`OptionsMenu`): top-level submenu for Display, Sound volume, Choose language, Advanced options, Controls, and Menu system. Menu system hands over to the new menu at once (`Options_Run`), and the same row there, on Language and interface, comes back: `OptionsMenu` runs whichever is chosen until the player leaves. Reuses original `TEXT.HQR` labels where they already exist and keeps custom localized labels for new submenu concepts. Controls groups gameplay keyboard/gamepad remapping. Calls `GereDisplayMenu()`, `GereVolumeMenu()`, `GereLanguageMenu()`, `GereAdvancedOptionsMenu()`, and `GereControllerMenu()`. Calls `SetDetailLevel()` on exit.
- **Display** (`GereDisplayMenu`, `DisplayMenu`): the resolution row opens `GereResolutionMenu`, a page built at run time from the resolution catalog; the Vsync and Fullscreen rows toggle. Fullscreen is the last row, so on always-fullscreen devices the menu drops it by count. Three rows cycle a rendering option from [GFX_OPTIONS.md](GFX_OPTIONS.md): texture filter, dithered shading, and the filter that scales the frame to the window. Each reads and steps its `T_SETTING` through `ConfigFile_Setting` and `Settings_Cycle`, so the range, the hook and the "set this run" mark stay in the table, and persists through `WriteConfigFile` with the other rows. Scaling applies on the frame being shown; the texture filter and the dither show after leaving the menu, whose backdrop is a copy of the scene. Scaling shows the filter in use (`ConfigFile_PresentFilterInUse`) and steps past one the build cannot do, so the row never shows or saves a filter the window does not use; a stored preference for one survives until the row is changed.
- **Volume** (`GereVolumeMenu`): `VolumeMenuVoice` / `VolumeMenuNoVoice` depending on `FlagSpeak`. Sliders for Sample, Voice, Music, and General volume. Persisted via [CONFIG.md](CONFIG.md).
- **Language** (`GereLanguageMenu`): cycles text language and voice language independently. Text changes reload `TEXT.HQR` immediately; voice changes update the active `LanguageCD` setting.
- **Advanced options** (`GereAdvancedOptionsMenu`): toggles stereo handling, movie cameras, video playback size and subtitle display; includes the existing Detail Level slider; the Camera row opens the Camera page. The last row, More options, opens the new menu's More options page ([SOURCES/OPTIONS/](../SOURCES/OPTIONS/), [MENU_PLAN.md](plan/MENU_PLAN.md)): every tuning and experimental setting with no row elsewhere, Fix retail bugs and its fixes among them, read from the settings tables and written through `Settings_Apply`. Fullscreen moved to Display. The page has eight rows, which fill the screen at 640x480, so a new setting goes on a sub-page.
- **Camera** (`GereCameraMenu`, `CameraMenu`): the outdoor camera (`FollowCamera`) and the indoor one (`FollowCamInterior`), two separate switches, each Auto or Original. Where the indoor one looks (`FollowCamInteriorLook`) is a row only while the indoor one is on Auto (`CameraMenuRows`); the page is centred, so switching it redraws the backdrop under all of them.
- **Save/Load** (`SavedGameManagement`, `ChoosePlayerName`): Player name selection, save slots, `GameChoiceMenu[]`, `SavedConfirmMenu[]` for delete
- **Controls** (`GereControllerMenu`, `ControllerMenu`): `MenuConfig` and `MenuGamepadConfig` edit gameplay bindings (both in [SOURCES/CONFIG.CPP](../SOURCES/CONFIG.CPP)). The standalone legacy config tool remains in [SOURCES/CONFIG/](../SOURCES/CONFIG/).

`OptionsMenu` marks the entire backdrop dirty after its screen backup. The backup resets dirty rectangles, so a mark made by the caller cannot cover the submenu's first present. Both the shaded in-game backdrop and the unshaded boot-menu backdrop must replace the preceding page in that present; otherwise the main menu's save thumbnail and rows remain visible outside the Options panel. `ui menu-main-options` reproduces this transition and compares every presented indexed pixel with the composed page; [the regression fixture](../tests/automation/test_ui_menu_main_options.sh) covers fresh and returning players, English and Spanish, and standard and widescreen resolutions.

## Menu data format

- `U16 *ptrmenu`: `[selected, nb_entries, y_center, dia_num, (type, text_id)*]`
- `DrawGameMenu()`, `DoGameMenu()` in GAMEMENU.CPP
- Text IDs from `TEXT.HQR` / dialogue system (`GetMultiText`), plus synthetic IDs (e.g. `MENU_ID_*` in the 2100 range) resolved in `BuildCustomMenuText()`
- Type in each entry: 0 = plain text/toggle, 2–6 = volume sliders, 7 = Detail Level slider, 8 = text language cycle, 9 = voice language cycle

## Menu layout

Layout uses logical coordinates in the game framebuffer. Default size is 640×480 (`RESOLUTION_X` / `RESOLUTION_Y` in [SOURCES/INITADEL.C](../SOURCES/INITADEL.C)); `ModeDesiredX` / `ModeDesiredY` ([LIB386/SVGA/SCREEN.CPP](../LIB386/SVGA/SCREEN.CPP)) follow the allocated buffer. Menu code still uses many fixed 320 / 639 / 479 values for centering and full-screen effects; `BoxStaticAdd` often uses `ModeDesiredX - 1` / `ModeDesiredY - 1` so dirty rectangles match the buffer.

| Constant | Value | Role |
|----------|-------|------|
| `LargeurMenu` | 550 | Half-width from center for selection bars and long-text clip/scroll |
| `HAUTEUR_STANDARD` | 50 | Height of one menu row |
| `MENU_SPACE` | 6 | Vertical gap between rows (`DrawGameMenu`) |
| Main menu `y` center (template) | 335 | `RealGameMainMenu[2]`; `BuildGameMainMenu` sets 275 when there is no Resume row, 335 when `CURRENTSAVE` exists |
| Options menu `y` center (template) | 260 | `GameOptionMenu[2]` |
| Horizontal center | `x = 320` | `DrawOneChoice` / `DrawGameMenu` (half of 640-wide layout) |

Save/load slot list: `NB_GAME_CHOICE` (5 visible rows), `Y_START_CHOICE` (205), 60 px between rows (`ChoosePlayerName`).

## Languages and localization

The main menu still uses only the six template actions (70–75). Top-level `GameOptionMenu` has six rows in display order: Back (26), Display, Sound volume, Choose language, Advanced options, Controls.

| Mechanism | Where | Notes |
|-----------|--------|--------|
| **`BuildCustomMenuText`** | [SOURCES/GAMEMENU.CPP](../SOURCES/GAMEMENU.CPP) (`DrawOneChoice`) | Rows use either `GetMultiText` (classic dialogue IDs) or synthetic menu IDs (e.g. `MENU_ID_CHOOSE_LANGUAGE`); new headings can use in-code UTF-8 strings converted to CP850 for the font. |
| **Language submenu** (`GereLanguageMenu` / `LanguageMenu`) | Types 8 / 9 in `DoGameMenu` | 8: cycle UI text language (`Language`, left/right); `ReloadMultiTextFile` applies immediately. 9 (CDROM): cycle voice language through the languages this copy has voices for, then None (`StepVoiceLanguage`). |
| **`Language` / `LanguageCD` in lba2.cfg** | `InitLanguage()` / `WriteConfigFile()` | Read at startup; written at process exit with other settings (see [CONFIG.md](CONFIG.md)). Not flushed when leaving Options mid-session. |
| **Long translated labels** | `DrawOneChoice` | If `SizeFont(string) > LargeurMenu`, the selected row scrolls the label horizontally inside the clip; unselected rows align left inside the bar. |
| **Voice preview (Volume menu)** | `DrawOneChoice`, type 3 | Uses `SAMPLE_VOICE_MENU + LanguageCD` so the voice test matches CD/voice language. |

### Mixed localization (new Options strings)

The reworked Options screen uses two sources of copy, by design:

- **`TEXT.HQR` via `GetMultiText`** — Original dialogue IDs for volume, stereo, movie camera, video size, subtitles, and other strings that already existed in the retail game.
- **`LocalizedMenuLabels`**, made from [SOURCES/MENU_LABELS.TSV](../SOURCES/MENU_LABELS.TSV) when CMake configures: UTF-8 strings, converted with `CopyUtf8ToCp850` / `FormatUtf8ToCp850` for the menu font. The table is **one row per label**, each row carrying its own enum id plus all six translations; the column follows `Language` (same index as the UI language). Used for new submenu titles (“Choose language”, “Advanced options”, …), the display fullscreen OFF/ON lines, and the key-config footer. Its contract (id equals index, no missing translation, matching printf specifiers across languages) is checked by [cmake/gen_menu_text.cmake](../cmake/gen_menu_text.cmake) and [tests/menu_labels](../tests/menu_labels).

When the player changes UI language, `ReloadMultiTextFile` refreshes `TEXT.HQR` strings and the `LocalizedMenuLabels` index updates together, so both layers stay aligned.

The “Texts:” / “Voices:” lines format `GetLocalizedMenuLabel` with `GetLanguageName(Language)` / `GetLanguageName(LanguageCD)` — i.e. the canonical names from `TabLanguage[]` (English, Français, …), not per-locale translations of those names.

Adding a new UI language requires both the usual `TEXT.HQR` coverage and a new translation column in every row of `LocalizedMenuLabels`. See [TEXT.md](TEXT.md) for why the `TEXT.HQR` half of that is the hard part.

For voice lines and packaged assets, see [GLOSSARY.md](GLOSSARY.md) and [CONFIG.md](CONFIG.md) (`Language`, `LanguageCD`).

For the text engine underneath all of this (the `TEXT.HQR` format, id resolution, fonts and codepages, the dialogue machine), see [TEXT.md](TEXT.md).

## Implementation notes

- **Plasma background**: A hallmark of LBA1 and LBA2 menus. `InitPlasmaMenu()` (ANIMTEX.CPP) sets up an animated plasma texture; `DrawFireBar` / `DrawFire` render textured bars (selection highlight, sliders, input fields). The effect is plasma (not the separate fire algorithm); `SelectPlasmaBank(12)` for selection, `SelectPlasmaBank(4)` for sliders.
- **Save screenshot**: Generated at save time in `SaveGame()` (SAVEGAME.CPP); shown via `LoadGameScreen()` and `DrawScreenSave()`. See [SAVEGAME.md](SAVEGAME.md) for the full flow.
- **Attract demo from the main menu**: one minute after the main menu opens (`TimerRefHR - chrono > 50 * 20 * 60`, in milliseconds; `chrono` is set when `DoGameMenu` starts and input does not reset it), or on Shift+D, `DoGameMenu` starts the attract demo (`BeginDemoSlide`, new cube 193). The DEMO build runs `SlideShow()` instead.
- **DEMO build**: Save/Load (72, 73) are disabled (greyed out, skipped by Up/Down).
- **Volume sliders**: Type 2–6 map to globals; left/right adjust with `VOLUME_TIMER_KEY` (5 ticks) debounce. Sample and General volume sliders play random SFX preview when focused.
- **DetailLevel → Shadow**: `SetDetailLevel()` (GAMEMENU.CPP) derives Shadow, RainEnable, MaxPolySea, FlagDrawHorizon from DetailLevel. Shadow in config is read at startup but overwritten when leaving Options.
- **Localized custom labels**: See "Mixed localization (new Options strings)" above — split between `TEXT.HQR` and `LocalizedMenuLabels` / CP850.
- **Options entry count**: Top-level `GameOptionMenu[1]` is 6 in `OptionsMenu()`. Nested volume/language/advanced menus set their own entry counts per `DEMO` / `FlagSpeak` / CDROM.

## Limitations

| Limit | Value | Notes |
|-------|-------|-------|
| Main menu entries | 6 | `MAX_MAIN_MENUS`, `GameMainMenu[4+6*2]` |
| Save slots visible | 5 | `NB_GAME_CHOICE`, `Y_START_CHOICE`; list scrolls |
| Player name length | 100 chars | `MAX_SIZE_PLAYER_NAME` |
| Resolution | 640×480 (default) | See "Menu layout"; window may scale; internal layout as above |
| Long text | No wrap | Wider than `LargeurMenu` (550px): see "Languages and localization" |
| Input | Keyboard/joystick always | Optional mouse when `MenuMouse: 1` in [CONFIG.md](CONFIG.md) (default); see "Mouse in menus" below |

**Note:** `IsExistSavedGame()` uses a hardcoded 100000L buffer; the save list elsewhere uses `MAX_PLAYER` derived from `BufSpeak` size.

## Mouse in menus

When `MenuMouse` is enabled (`FlagMenuMouse`, default on), the game shows the software menu pointer (`FlagMouse` in [LIB386/SYSTEM/MOUSE.CPP](../LIB386/SYSTEM/MOUSE.CPP), composited in `BoxBlit`), maps hover to the highlighted row, and confirms with left press + release on the same row (release-edge confirm). The mouse wheel adjusts focused sliders in `DoGameMenu` (volume/detail/language rows) and scrolls the save/load name list in `ChoosePlayerName`. Refcounted `MenuMouseAcquire` / `MenuMouseRelease` wrap menu entry points so nested menus keep the pointer until the outer scope exits.

**Gameplay:** `MainGameMenu` calls `MenuMouseRelease()` before `MainLoop()` and `MenuMouseAcquire()` after the player returns to the main menu, so the menu pointer is not drawn over the world (interiors or exteriors).

**OS cursor:** After the window is created, the engine calls `SDL_HideCursor()` and `SDL_SetCursor(NULL)` ([LIB386/SYSTEM/WINDOW.CPP](../LIB386/SYSTEM/WINDOW.CPP)); the same pair runs again on `SDL_EVENT_WINDOW_FOCUS_GAINED` and `SDL_EVENT_WINDOW_MOUSE_ENTER` so the compositor does not bring back the arrow over the game. Only the framebuffer sprite is intended to be visible.

**When the sprite appears:** On first `MenuMouseAcquire`, the engine calls `ShowMouseAfterFirstMotion()` — the sprite stays off until the first `SDL_EVENT_MOUSE_MOTION` (keyboard-only menu use stays pointer-free). After it is shown, `MouseSpriteShouldDraw()` in [LIB386/SYSTEM/MOUSE.CPP](../LIB386/SYSTEM/MOUSE.CPP) hides the software sprite again after 3 seconds without mouse motion, buttons, or wheel; any of those refreshes the timer and shows the sprite. Mouse events that SDL makes from a finger (`motion.touch` / `button.touch` on the platform event) still move the pointer and click, but never show the sprite, and they hide it if it was up: on a touch screen the finger is already on the spot. The internal `LIB386/MENU` file dialogs call `ShowMouse(true)` and get an immediate pointer and the same idle-hide behaviour.

**Logo screens** (`AdelineLogo`, `ShowLogo`): no menu pointer; left click still skips the wait (`Click` from SDL). **Name entry / “dialog” caret:** `CursorActif` and `DrawCursor()` in [SOURCES/GAMEMENU.CPP](../SOURCES/GAMEMENU.CPP) (`DrawOneString`) draw a blinking text caret from `HQR_Get(HQRPtrSprite, 9)` — that is not the mouse pointer; it only indicates the typing position when editing the save name. While editing, a name too wide for the box is drawn with its end at the box's right edge and the caret after it; elsewhere a selected long name scrolls back and forth.

Set `MenuMouse: 0` in `lba2.cfg`, or `menu_mouse 0` in the console, for keyboard/joystick-only menus, today's and the new one.

### Why the menu pointer matches the game (`SPRITE_CURSOR`)

Retail LBA2 almost never needed a mouse in the main menus (keyboard/joystick first), so the shipped menus used a tiny embedded bitmap (`BinGphMouse` in the engine). Separately, the data tables in [SOURCES/COMMON.H](../SOURCES/COMMON.H) already name a `SPRITE_CURSOR` index (173) next to other UI chrome (`SPRITE_DISK`, ardoise corners, etc.). That entry lives in `SPRITES.HQR` and was meant for in-game UI pointer use, not for the classic menu loop—easy to miss if you never played with the mouse in contexts that draw it.

The community menu mouse path simply loads `HQR_Get(HQRPtrSprite, SPRITE_CURSOR)` ([SOURCES/DEFINES.H](../SOURCES/DEFINES.H) → `MENU_MOUSE_SPRITE_HQR_INDEX`). So the pointer is original art already on the disc; we are not inventing new pixels. If `SPRITES.HQR` is missing or the entry fails to load, [SOURCES/GAMEMENU_MOUSE.CPP](../SOURCES/GAMEMENU_MOUSE.CPP) falls back to `BinGphMouse` like the DOS build.

**Implementation:** [SOURCES/GAMEMENU_MOUSE.CPP](../SOURCES/GAMEMENU_MOUSE.CPP), [SOURCES/GAMEMENU.CPP](../SOURCES/GAMEMENU.CPP) (`DoGameMenu`, `ChoosePlayerName`).

## Future enhancements

Ideas that stay in the spirit of the original design:

- **More visible save slots** – 5 is arbitrary; 7–8 with tighter spacing (`NB_GAME_CHOICE`, `Y_START_CHOICE`) keeps the same UX.
- **Config saved when leaving Options** – Currently written only at exit; saving on Options back would avoid loss on crash.
- **Additional Options entries** – Structure supports it; extend `GameOptionMenu` and add handlers.
- **Resolution scaling** – Scale layout for higher res while preserving the plasma/font look.

## Historical notes

The menu code preserves 1997-era developer artifacts worth noting for preservation:

- **Detail Level hardware comments** – `SetDetailLevel()` (GAMEMENU.CPP lines 462–490) labels each quality tier with informal French: *machine bof* (crap machine), *486 ?*, *Pentium de base ?*, *machine de folie* (crazy machine). These reflect the target hardware of the day. See [FRENCH_COMMENTS.md](FRENCH_COMMENTS.md).
- **Distributor logos** – `DistribLogo()` and `AdelineLogo()` show different publisher logos (Activision, EA, Virgin) based on `DistribVersion`, reflecting regional publishers in 1997. See [VERSIONS.md](VERSIONS.md) for where that value comes from and everything else it selects.
- **Isabelle** – `MAX_SIZE_PLAYER_NAME` in DEFINES.H is attributed: *Calculé avec des ',' par Isabelle* (calculated with commas by Isabelle).

For broader preservation (ASCII art, French comments, developer culture), see [FRENCH_COMMENTS.md](FRENCH_COMMENTS.md) and [ASCII_ART.md](ASCII_ART.md).

## Code reference

| Concept           | File         | Function/Symbol                                                       |
| ----------------- | ------------ | --------------------------------------------------------------------- |
| Main menu entry   | GAMEMENU.CPP | MainGameMenu, BuildGameMainMenu                                       |
| Menu render/input | GAMEMENU.CPP | DoGameMenu, DrawGameMenu                                               |
| Menu mouse        | GAMEMENU_MOUSE.CPP | MenuMouseAcquire/Release, hit-test, wheel/slider helpers        |
| Options submenu   | GAMEMENU.CPP | OptionsMenu, GereDisplayMenu, GereResolutionMenu, GereVolumeMenu, GereLanguageMenu, GereAdvancedOptionsMenu, GereControllerMenu |
| Save/Load list    | GAMEMENU.CPP, SAVEGAME.CPP | PlayerGameList, ChoosePlayerName, DeleteSavedGame, LoadGameScreen, DrawScreenSave |
| Menu label text   | GAMEMENU.CPP | `BuildCustomMenuText`, `GetMultiText`                                 |
| UI language / text | MESSAGE.CPP | InitLanguage, GetMultiText, `Language`, `LanguageCD`                  |

## Cross-references

- [CONFIG.md](CONFIG.md) for options persistence and `Language` / `LanguageCD`
- [SAVEGAME.md](SAVEGAME.md) for save/load format and lifecycle
- [DEBUG.md](DEBUG.md) for bug save/load menu integration
- [CONSOLE.md](CONSOLE.md) for console availability in menu
