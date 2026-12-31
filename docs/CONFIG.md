# Configuration file (lba2.cfg)

lba2.cfg stores user preferences and last-save info. Read at startup, written at exit. Options changed in the menu (see [MENU.md](MENU.md)) are persisted here. This doc distinguishes original keys from community additions so future changes can be tracked.

## Path and discovery

- Filename: `lba2.cfg` ([SOURCES/COMMON.H](../SOURCES/COMMON.H) line 83: `CFG_NAME`)
- User config path: `GetCfgPath(PathConfigFile, ..., CFG_NAME)` → `directoriesCfgDir` + filename ([SOURCES/DIRECTORIES.CPP](../SOURCES/DIRECTORIES.CPP))
- Default (assets): `GetDefaultCfgPath()` → `directoriesResDir` + filename (same folder as `LBA2.HQR`, i.e. the game assets directory)
- The assets config is read as a layer under the user config, not copied into it. If neither file exists, the engine writes an embedded seed into the user config path ([SOURCES/INITADEL.C](../SOURCES/INITADEL.C)), generated at build time from [SOURCES/LBA2.CFG](../SOURCES/LBA2.CFG) via [cmake/embed_lba2_cfg.cmake](../cmake/embed_lba2_cfg.cmake).
- **Default config source**: Prefer the file in the asset directory (`directoriesResDir`). The repo has `SOURCES/LBA2.CFG` and `SOURCES/CONFIG/LBA2.CFG` as reference/templates. See [GAME_DATA.md](GAME_DATA.md) for where assets live.

## File format

- DefFile format: `Key: value` or `Key= value`, `;` comments ([LIB386/SYSTEM/DEFFILE.CPP](../LIB386/SYSTEM/DEFFILE.CPP))
- API: `DefFileBufferInit(file, buffer, size)`, `DefFileBufferReadString`/`ReadValue`/`ReadValueDefault`, `DefFileBufferWriteString`/`WriteValue`

## Lifecycle

- **Read**: `ReadConfigFile()` in [SOURCES/CONFIG_FILE.CPP](../SOURCES/CONFIG_FILE.CPP), invoked from `InitProgram()`
- **Write**: `WriteConfigFile()` in the same file, called from `TheEndInfo()` (registered with `atexit`, so closing the window saves too). A backend whose app the system may end while suspended (UWP on the Xbox) also saves on suspend: it calls `Platform_NotifySuspend`, and the handler the engine registered at boot runs `WriteConfigFileAside()`, the same write in a buffer of its own rather than `ScreenAux`, which may hold the scene's background mid-run. A process that is killed writes nothing.
- Not to be confused with [SOURCES/CONFIG.CPP](../SOURCES/CONFIG.CPP), which is the in-game key-binding menu
- Options menu changes globals only; config is written at exit (and on suspend where a backend suspends). No intermediate saves when changing options.
- **A setting forced for one run is not written back.** The write serialises globals, so without this a
  flag whose own help says "this run only" would leave its value in the player's config for every later
  launch. `--fixed-timestep`, `--language`, `--vsync`, `LBA2_TEXFILTER` and `LBA2_PRESENT_FILTER` go through
  `Settings_ValueToPersist` in [SOURCES/SETTINGS.H](../SOURCES/SETTINGS.H), which puts the stored preference back
  while the live value is still the one that was forced. Host test: [`tests/settings/`](../tests/settings/).
  The renderer goes the same way: software after a boot that could not start `Renderer`, or the one
  `LBA2_GPU_RENDERER` asked for, is that run's.
  `--resolution` reaches the same end differently: `Res_ResolutionShouldPersist` is false for it, so
  `WriteConfigFile` leaves `ResolutionX/Y` as it found them. Only two things make a resolution a
  preference to keep, the config's own value and a resolution picked during the run (Display submenu,
  `resolution` console verb); an auto-detected one is left out of the file entirely so it re-derives
  from the display each launch.
- **A value the install gave is not written back.** The assets config is a layer under the player's
  for the run, and what it says is the install's: written into the player's file it would be theirs
  from the first exit on, and would shadow the config of the next install they use. So a key is left
  out of the write while all of these hold: the layer gave it at boot, its value is still the one it
  came to hold then, and the player's own file does not name it. A value the run changes is written,
  and followed from then on, a change back to the install's value included, since the file names it by
  now. Changed and changed back before anything is written, it stays the install's. The rule is by
  value, so a setting put to the value the install already gave is not recorded as a choice. The
  commands that save on the spot (`renderer`, `vsync`, `fixedtimestep`, `distrib`) do record it, and so
  do the rows with a `source` column (the vsync, the renderer and the two filters).
  - `Settings_WriteConfig` holds every row to it, `WriteHandKey` in `CONFIG_FILE.CPP` the keys written
    by hand (`Language`, `LanguageCD`, `LastSave`, `ConsoleToggleKey`, `FlagDisplayText`).
  - The key bindings go **as one layout**, the keyboard's `Input*` lines with `WinMode`, and the pad's
    `Gamepad*` lines on their own: left out while every binding is still the install's, written whole
    once one is not. `WinMode` says whose key numbers all the `Input*` lines hold, and half of one
    layout over half of another install's could put two actions on one key.
  - A key derived from another is the run's: an install with `DetailLevel: 1` and no `Shadow` leaves
    `Shadow: 2` in the player's file.
  - What `autoexec.cfg` or a `runonly` set is asked about as it was before the command: none of the
    install's values is saved for it, a whole key layout included, and a value the player had chosen
    stays theirs when the command sets the install's again.
  - A profile written before this rule holds its first install's values. Nothing in the file tells
    them from the player's, so they stay.
  - The keys read on their own before the window (`Renderer`, `RenderQuality`, `DisplayFullScreen`)
    ask the layer too (`ConfigFile_StackDataConfig`). `ResolutionX/Y` are the player's only and are
    never read from it.

  Tests: [`tests/settings/`](../tests/settings/), [`tests/input_bindings/`](../tests/input_bindings/)
  and, through real exits, [`test_config_install_layer.sh`](../tests/automation/test_config_install_layer.sh).
- Which flags may write is declared in `CLI_ARGS.CPP`'s `writes` column, printed under `--help-all` as
  "[keeps this in your settings]", and held to by
  [`tests/automation/test_cli_flag_contract.sh`](../tests/automation/test_cli_flag_contract.sh). Only
  six may: `--profile`, `--pick-game-dir` and `--bind-game-dir`, whose job is to record a choice;
  `--load`, because restoring a save makes its player the current one and the config records that in
  `LastSave` exactly as loading from the menu does; and `--exec` / `--exec-at`, which carry console
  commands and so carry whatever those commands persist. Everything else must leave the settings
  byte-identical.

## Keys: what each does

### Accepted values

| Key | Type | Accepted values | Default | Clamping / notes |
|-----|------|-----------------|---------|------------------|
| LastSave | string | Player name, max 100 chars | (empty) | Used for quick load |
| Shadow | int | 1–3 | 3 | Overwritten by DetailLevel when leaving Options. 1=none on extras, 2=no impact shadows, 3=full |
| AllCameras | int | 0, 1 | 1 | 0=OFF, 1=ON |
| FollowCamera | int | 0, 1 | 0 | Auto camera (user-facing name; Enhanced Edition–style third-person follow in exterior). Config key stays `FollowCamera` for stability. 0=classic (default), 1=auto. Also reads legacy key `AutoCameraCenter` |
| ReverseStereo | int | 0, 1 | 0 | 0=OFF, 1=ON |
| DetailLevel | int | 0–3 | 3 | 0=min (no rain, no sea, no horizon), 1=486, 2=base Pentium, 3=max. Drives Shadow, RainEnable, MaxPolySea, FlagDrawHorizon |
| FullScreen | int | 0, 1 | 1 | Movie size: 0=original size (videos 2x, centred), 1=fit to screen. Invalid values → 1. The pictures shown with dialogue have their own, `PictureSize` |
| DisplayFullScreen | int | 0, 1 | 1 | 0=windowed display, 1=fullscreen display. Invalid values → 0 |
| Renderer | int | 0–2 | 0 | Render backend: 0=software, 1=OpenGL/ES, 2=SDL3 GPU. Invalid values → 0. Honoured at boot (the window is created to match the choice); `LBA2_GPU_RENDERER=opengl\|sdl3gpu` overrides for one run without persisting. A boot that cannot start the choice draws in software for that run and keeps the choice, so the next start tries it again (a driver update may have fixed it). The menu and `gfx_renderer` show the renderer that runs, in both cases; one set during the run is saved, software after such a boot included. A runtime switch that cannot start falls back to software and stores software. A host with no surface for the choice (the null and SDL2 platforms) boots software. The `renderer` console command stores its choice at once. Cvar `gfx_renderer` (0, 1, 2), the first row of More options' Graphics group (Options → Advanced options → More options): a write switches the live renderer as the command does, and one that cannot start is stepped past on the page, so the row ends on a renderer that runs. See [RENDERER.md](RENDERER.md) |
| GpuTexFilter | int | 0, 1 | 1 | Bilinear CLUT/overlay sampling on the GPU renderers: 0=nearest, 1=bilinear (cvar `gpu_texfilter`); the software rasterizer's smoothing is the separate `TextureFilter` key |
| GpuScene | int | 0, 1 | 0 | Move scene layers onto the GPU renderers (cvar `gpuscene`): 0 keeps the hybrid, where the interior room, the sprites and the HUD draw through the software path and composite as the Log overlay; 1 draws a room whose bricks fit the brick page, and its sprites and bodies, into the target (a room that doesn't fit keeps the Log path). Changing it draws the next frame whole. See [plan/GPU_SCENE_PLAN.md](plan/GPU_SCENE_PLAN.md) |
| RenderQuality | int | 1–4 | 1 | GPU render scale (SSAA): 1=native, 2=2×, 4=4×; a 3, stored or typed, is the 4× tier wherever it is applied, and the `quality` cvar stores it as 4 (cvar `quality`). Read before `InitGraphics` by `Renderer_LoadBootQuality` and again by the settings pass; a runtime change reaches the backend immediately. See [RENDERER.md](RENDERER.md) |
| FlagDisplayText | string | ON, OFF | ON | Case-insensitive. Any other value → ON |
| WaveVolume | int | 0–127 | 97 | Sample/SFX volume, and the movies' sound (as the 1997 game set it: a movie's track mixes music, effects and speech) |
| VoiceVolume | int | 0–127 | 112 | Voice volume |
| MusicVolume | int | 0–127 | 127 | Music/jingle volume (stored as JingleVolume in code) |
| CDVolume | int | 0–127 | 66 | CD audio volume (no-op when no CD); still supported in config but no longer shown in the in-game volume submenu |
| MasterVolume | int | 0–127 | 127 | Master volume, scales samples, music and the movies' sound |
| Input0_1..Input35_2 | key | A scancode or a key's name; 0 or NONE=unbound. See [Key names](#key-names) | DefKeysDefault95 | 36 inputs × 2 keys each (`MAX_INPUT_SLOTS` in INPUT_BINDINGS.H). Only read when WinMode=1. A value that is no key → that key's default, with a warning in the log |
| WinMode | int | 0, 1 | 0 | 0=ignore Input* keys, use defaults; 1=read Input* keys. Written as 1 whenever the Input* keys are written |
| Gamepad0..Gamepad35, Gamepad0_2..Gamepad35_2 | key | A virtual scancode or its name (`PAD_A`); 0 or NONE=unbound. See [Key names](#key-names) | GamepadKeysDefault in [INPUT_BINDINGS.CPP](../SOURCES/INPUT_BINDINGS.CPP) | The embedded seed leaves forward/backward, Return and dodge bindings unset so fresh profiles inherit the compiled layout. Explicit user or game-data values still override it; existing configurations are not migrated |
| ConsoleToggleKey | key | A keyboard scancode or its name | 69 (F12) | Opens and closes the console ([CONSOLE.md](CONSOLE.md)). See [Key names](#key-names). 0, and a value that is no keyboard key → F12 |
| GamepadDeadzone | int | 0–32767 | 13107 on Vita; 8000 elsewhere | Shared by both sticks and the analog camera. It holds as it is in play; everywhere else (menus, inventory, holomap, films, the page that waits for a button to bind) and for "press any key" no less than 3277, about 10%, counts, so 0 does not make a menu scroll on a stick that rests off its centre. Vita defaults to 40% of the axis range; other builds use about 24%. Explicit profile or game-data values override the compiled default; the built-in template leaves this key unset |
| CompressSave | int | 0, 1 | 1 | 0=uncompressed saves, 1=compressed |
| Version | int | 0–5, distributor ID | 0 (UNKNOWN_VERSION) | Which publisher's edition this is (`DistribVersion`): Activision, EA, Virgin, regional variants. Installer-written; set via the `distrib` console command. See [VERSIONS.md](VERSIONS.md) |
| Version_US | int | any | -1 when absent | Read into `Version_US` and never used anywhere. Unrelated to `Version`. See [VERSIONS.md](VERSIONS.md#version_us) |
| ShowDistribLogo | int | 0, 1 | 1 when `Version` is declared, 0 when it is not | Whether the publisher splash is drawn. Set via the `distrib logo` console command. The default is derived rather than stored, because a release that declares nothing ships no publisher branding either and a value read off the data is not grounds for showing one. Read only, never written back. See [VERSIONS.md](VERSIONS.md) |
| Language | string | English, Français, Deutsch, Español, Italiano, Portugues | English | Must match `TabLanguage[]` exactly (case-insensitive) |
| LanguageCD | string | Same as Language, or None | English | Voice language; only used with CDROM build. None or empty: no voices. A language the copy has no voices for, or a name not recognised, speaks the first language it has |
| FlagKeepVoice | string | ON, OFF | ON | Keep voice files on HD |
| MenuMouse | int | 0, 1 | 1 | 1 = menu cursor, hover/left-click confirm, wheel for sliders and save list; 0 = keyboard/joystick only (classic) |
| AskBeforeOverwriting | int | 0, 1 | 1 | The new menu asks before saving over a save, and before New game over play that is in no save of yours. 0 = as in 1997, neither is asked, and Save game opens on the save being played, so Save, Enter, Load, Enter saves and reloads. Deleting a save always asks, as in 1997. Console `menu_ask_overwrite`; Ask before overwriting on the new menu's Advanced and reset page. Today's menu does not read it |
| MenuFont | int | 0, 1 | 1 | The new menu's font: 0 = the game's, 1 = Zilla Slab Bold, drawn at the screen's resolution. The original menu, dialogue and the rest of the game keep the game's, as do the new menu's key names and More options' table. The Font row on the new menu's Language and interface; console `menu_font`. No preset sets it. |
| MenuBackground | int | 0-3 | 2 | What is behind the new menu when no game is: 0 = the 1997 picture, 1 = blue, 2 = Twinsun, the holomap's planet turning on stars, 3 = black. Today's menu always has the picture. The Background row on the new menu's Language and interface; console `menu_background`. No preset sets it. |
| MenuSystem | int | 0, 1 | 1 | Which menu the game shows, for the main menu, Load game, Save game and Options: 0 = original (the 1997 menu with the port's pages), 1 = lba2cc (the new menu: Language and interface, Display and graphics, Sound, Controls and camera, and Advanced and reset with Fix retail bugs and More options). The Menu system row, on Options in today's menu and on Language and interface in the new one; console `menu_system`. No preset sets it. See [MENU_PLAN.md](plan/MENU_PLAN.md#todays-menu-and-the-new-menu) |
| SceneKeep | int | 0–4 | 0 | How many outdoor scenes left across an outdoor scene's edge are kept, to resume as they were left on the way back in the same way (cvar `scene_keep`): 0 starts every scene afresh, the original; 1 keeps the scene just left. A kept scene starts afresh after all if a game variable its scripts read, or the buggy's place, changed while it was away. Out of range is treated as 0. Not saved: after a load every scene starts afresh once. See [SCENEKEEP.H](../SOURCES/SCENEKEEP.H) (#538) |
| SceneKeepIndoors | bool | 0/1 | 0 | With `SceneKeep` above 0, scenes left or entered through a door (an interior on either side) are kept and resumed too (cvar `scene_keep_indoors`). Off, a door works as in the original: the room, or the street outside, starts afresh. See [SCENEKEEP.H](../SOURCES/SCENEKEEP.H) (#538) |
| DPadItems | bool | 0/1 | 0 | The four item shortcuts, on the D-pad and on C, J, F and N by default, use items of the player's choice (cvar `dpad_items`). Off, the original's four. See [Items on the D-pad](#items-on-the-d-pad) (#370) |
| DPadItemUp, DPadItemDown, DPadItemLeft, DPadItemRight | int | -1–39 | 39, 12, 19, 14 | With `DPadItems` on, the item on each, by its number in the inventory; -1 = none (cvars `dpad_item_up`, `dpad_item_down`, `dpad_item_left`, `dpad_item_right`). The defaults are the original's four. Out of range is treated as the default. Set in the inventory |
| TextureFilter | int | 0–2 | 0 | Filtered texture sampling in the software fillers. 0=off (unchanged output), 1=horizontal 2-tap, 2=bilinear 4-tap. `LBA2_TEXFILTER` overrides for one run without persisting. See [GFX_OPTIONS.md](GFX_OPTIONS.md) |
| PresentFilter | int | 0–2 | 0 | Filter that stretches the frame to the window. 0=nearest (unchanged output), 1=linear, 2=pixelart (SDL 3.4 or newer; otherwise nearest, with a warning). `LBA2_PRESENT_FILTER` overrides for one run without persisting. See [GFX_OPTIONS.md](GFX_OPTIONS.md) |
| FixedTimestep | int | 0–100 (ms) | 16 | Sim throttle, so movement is frame-rate independent above 60 fps; 0 restores the historical per-frame simulation. Set by the `fixedtimestep` console verb; `--fixed-timestep` overrides for one run without persisting. See [MOVEMENT_FRAMERATE.md](MOVEMENT_FRAMERATE.md) |
| VSync | int | 0, 1 | 1 | Cap the frame rate to the display refresh. Invalid values → 1. Set by the Display submenu's toggle and the `vsync` console verb; `--vsync <on\|off>` overrides for one run without persisting. The Display submenu prints it, so a UI capture has to pin it; see [CONTROL.md](CONTROL.md#environmental-hygiene) |
| DitherShading | int | 0, 1 | 0 | Ordered dither on Gouraud shade rows, softening the 16-step ramp banding. See [GFX_OPTIONS.md](GFX_OPTIONS.md) |

### Key names

`Input<n>_1`, `Input<n>_2`, `Gamepad<n>`, `Gamepad<n>_2` and `ConsoleToggleKey` take a key by its
number (an SDL scancode, or 1024 and up for the pad) or by its name:

```
Input0_1: W                  ; walk forward on W
Input25_1: KEY_1             ; the 1 key. A plain 1 is scancode 1, not that key
Input10_2: NONE              ; no second key for the menus
Gamepad7: PAD_X
ConsoleToggleKey: GRAVE      ; the key left of 1
```

Capitals or not is all one, and so are `-` and `_`. A name stands for the key's place on a US
keyboard, as the number does: `Q` is the key left of `W` there, the one an AZERTY keyboard prints
an A on.

| Keys | Names |
|------|-------|
| None (unbound) | `NONE` |
| Letters, the digit row | `A` to `Z`, `KEY_1` to `KEY_9`, `KEY_0` |
| Function keys | `F1` to `F24` |
| Arrows and the block above them | `UP` `DOWN` `LEFT` `RIGHT` `INSERT` `DELETE` `HOME` `END` `PAGEUP` `PAGEDOWN` `PRINTSCREEN` `SCROLLLOCK` `PAUSE` |
| Around the letters | `ESCAPE` (or `ESC`) `RETURN` (or `ENTER`) `TAB` `SPACE` `BACKSPACE` `CAPSLOCK` `GRAVE` `MINUS` `EQUALS` `LEFTBRACKET` `RIGHTBRACKET` `BACKSLASH` `SEMICOLON` `APOSTROPHE` `COMMA` `PERIOD` `SLASH` `NONUSHASH` `NONUSBACKSLASH` (beside the left Shift on ISO keyboards) |
| Modifiers | `LSHIFT` `RSHIFT` `LCTRL` `RCTRL` `LALT` `RALT` `LGUI` `RGUI` (the Windows or Command keys) `APPLICATION` `POWER` |
| Keypad | `KP_0` to `KP_9` `KP_ENTER` `KP_PLUS` `KP_MINUS` `KP_MULTIPLY` `KP_DIVIDE` `KP_PERIOD` `KP_DECIMAL` `KP_EQUALS` `KP_LESS` `NUMLOCKCLEAR` (or `NUMLOCK`) |
| Pad buttons, by place: `PAD_A` is the lower one, whatever is printed on it | `PAD_A` (lower) `PAD_B` (right) `PAD_X` (left) `PAD_Y` (upper) `PAD_START` `PAD_BACK` `PAD_GUIDE` `PAD_LSHOULDER` `PAD_RSHOULDER` `PAD_LTRIGGER` `PAD_RTRIGGER` `PAD_LSTICK_BTN` `PAD_RSTICK_BTN` |
| Pad directions | `PAD_DPAD_UP` `_DOWN` `_LEFT` `_RIGHT`, and the same after `PAD_LSTICK` and `PAD_RSTICK` |

**The engine writes both**, the number first and the name in a comment:

```
Input0_1: 26 ; W
Gamepad7: 1026 ; PAD_X
```

**What is before the `;` counts**, a number or a name; the comment is never read. So to change a key
by hand, replace the number: `Input0_1: Z`. The next save turns that into `29 ; Z`. The number stays
in front for the builds from before the names. They read a name as 0, which is no key, and write
that 0 back when they close.

**A value that is no key** (a name not in the list, a number below 0 or past the last key) gives that
one key its default, as a missing line does, and the log says which line it was. The next save writes
the default over it. The console's `key` command takes the same names.

### Original keys (Adeline)

| Key | Purpose | Source | Menu |
|-----|---------|--------|------|
| LastSave | Player name for quick load | ReadConfigFile / WriteConfigFile | (implicit) |
| Shadow | Shadow quality (1–3) | ReadConfigFile / WriteConfigFile | Options → Detail |
| AllCameras | Scenario cameras ON/OFF | ReadConfigFile / WriteConfigFile | Options |
| ReverseStereo | Stereo invert | ReadVolumeSettings / WriteVolumeSettings | Options, cvar `snd_reverse_stereo` |
| DetailLevel | Graphics detail (0–3) | ReadConfigFile / WriteConfigFile | Options |
| FullScreen | Video playback size | ReadConfigFile / WriteConfigFile | Options → Advanced options |
| DisplayFullScreen | Window/display fullscreen toggle | ReadConfigFile / WriteConfigFile | Options → Advanced options |
| FlagDisplayText | Show subtitles during voice | ReadConfigFile / WriteConfigFile | Options → Advanced options |
| WaveVolume, VoiceVolume, MusicVolume, MasterVolume | Volume sliders | ReadVolumeSettings / WriteVolumeSettings | Options → Sound volume, cvars `snd_wave` `snd_voice` `snd_music` `snd_master` |
| CDVolume | CD audio volume | ReadVolumeSettings / WriteVolumeSettings | config only, cvar `snd_cd` |
| Input0_1..Input35_2, WinMode | Keyboard mappings | ReadInputConfig / WriteInputConfig | Options → Keyboard |
| CompressSave | Save compression format | ReadConfigFile | (installer) |
| Version | Distributor edition (`DistribVersion`) | ReadConfigFile / `distrib` console | (installer; `distrib` console) |
| Version_US | None; read but never used | ReadConfigFile | (never written) |
| ShowDistribLogo | Publisher splash on or off | ReadConfigFile / `distrib logo` console | (`distrib logo` console) |
| LanguageInstall, Demo, PathInstall | None; installer bookkeeping, never read | (installer only) | (installer) |
| Language, LanguageCD, FlagKeepVoice | Language / voice CD | MESSAGE.CPP, ReadConfigFile / WriteConfigFile | Options → Choose language |

**Note:** `FlagKeepVoice` remains installer / CONFIG-tool managed. `Language` and `LanguageCD` are now also written by the in-game Options menu.

### Community / modernized additions

| Key | Purpose | Source | Menu |
|-----|---------|--------|------|
| MenuMouse | Optional mouse UX in game menus (`FlagMenuMouse` in code). Default 1 (on). Set 0 to match classic keyboard/joystick-only menus. See [MENU.md](MENU.md) | ReadConfigFile / WriteConfigFile | Options → Advanced options |
| FollowCamera | Auto camera for exterior scenes (0=original, 1=auto). Community addition, not in original game; menu label is "Outdoors: Auto" / "Outdoors: Original" | ReadConfigFile / WriteConfigFile | Options → Advanced options → Camera |
| TextureFilter, DitherShading | Software-rasterizer smoothing, both off by default. Console cvars `gfx_texfilter` / `gfx_dither` | ReadConfigFile / WriteConfigFile | Options → Display |
| PresentFilter | Filter that stretches the frame to the window, nearest by default. Console cvar `gfx_presentfilter` | ReadConfigFile / WriteConfigFile | Options → Display ("Scaling") |
| ExteriorFov | The exterior view at the current resolution: 0 the fixed focal, so a taller frame shows more world; 1 (default) keeps the 1997 vertical field of view, the focal following the height, so detail grows with the resolution and only the width grows with the aspect ratio. Console cvar `gfx_fov`. Recorded: the original reads what is on screen. See [GFX_OPTIONS.md](GFX_OPTIONS.md) | ReadConfigFile / WriteConfigFile | Options → Advanced options → More options (Graphics) |
| InteriorView | The interior view at the current resolution: 0 the 1997 pixel scale, so a taller frame shows more room; 1 (default) scales the room by the height over 480, so the frame shows the 1997 view; 2 the same in whole steps (2 at 1080). Not under `GpuScene`. Console cvar `gfx_iso_view`. Recorded. See [GFX_OPTIONS.md](GFX_OPTIONS.md) | ReadConfigFile / WriteConfigFile | Options → Advanced options → More options (Graphics) |
| PictureSize | Size of the pictures shown with dialogue, the slideshow's (#429) and the logos at startup: 0 original size, 640x480 and centred; 1 (default) fit to screen, scaled as large as fits without distortion. The text keeps inside the picture. The same at 640x480. Console cvar `gfx_picture_size`. Recorded: the text wraps to the picture. See [GFX_OPTIONS.md](GFX_OPTIONS.md) | ReadConfigFile / WriteConfigFile | Options → Advanced options → More options |
| UiScale | Size of the dialogue and its choices, the inventory, the behaviour menu, the holomap, the magic slate, the end credits and what play shows over the scene: 0 original size, a pixel for a pixel; 1 (default) grows with the screen, by the new menu's rule ([WIDESCREEN.md](WIDESCREEN.md#phase-7-native-hd)). The same at 640x480. Console cvar `gfx_ui_scale`. Recorded: larger letters are fewer to a page. See [GFX_OPTIONS.md](GFX_OPTIONS.md) | ReadConfigFile / WriteConfigFile | Options → Advanced options → More options |
| SceneKeep, SceneKeepIndoors | Outdoor scenes kept as they were left and resumed on the way back in across their edge (#538); doors too with `SceneKeepIndoors`. Both off by default: an enhancement, not under `RetailFixes`. Console cvars `scene_keep` and `scene_keep_indoors` | SceneKeep_ReadConfig / SceneKeep_WriteConfig | Options → Advanced options → More options; in the new menu also Advanced and reset |
| DPadItems, DPadItemUp, DPadItemDown, DPadItemLeft, DPadItemRight | Items of the player's choice on the four item shortcuts, off by default, and the four items. Console cvars `dpad_items` and `dpad_item_up` to `dpad_item_right`. See "Items on the D-pad" below | DPadItems_ReadConfig / DPadItems_WriteConfig | `DPadItems`: Options → Advanced options → More options (Item shortcuts); the four: the inventory |
| RetailFixes | Fix retail bugs: 0 no, 1 yes (default), 2 custom. Console cvar `fix_retail`. See "Retail fixes" below | RetailFix_ReadConfig / RetailFix_WriteConfig | Options → Advanced options → More options; in the new menu also Advanced and reset |
| RetailFixFoundObjWalk | A direction held through a found-item popup still moves Twinsen afterwards. 1 (default) on. Console cvar `fix_found_obj_walk`. Applies only while `RetailFixes` is 2 | RetailFix_ReadConfig / RetailFix_WriteConfig | Options → Advanced options → More options |
| RetailFixPenguinPickups | Some Meca-Penguins found lying about set your count to one instead of adding one: the Temple of Bú's, the one backstage at Otringal's bar (not on the US CD, which has no penguin there) and the one in the Emperor's room on Island CX. 1 (default) adds one. Console cvar `fix_penguin_pickups`. Applies only while `RetailFixes` is 2 | RetailFix_ReadConfig / RetailFix_WriteConfig | Options → Advanced options → More options |
| RetailFixWanniesClover | The clover box in the Wannie mine comes back each visit: its script never sets the flag it tests. 1 (default) sets it as the box is taken; a box taken so stays taken with the fix later off. Console cvar `fix_wannies_clover`. Applies only while `RetailFixes` is 2 | RetailFix_ReadConfig / RetailFix_WriteConfig | Options → Advanced options → More options |
| RetailFixSharedClover | The clover boxes in the hideout under Celebration and in Island CX's secret passage share one flag, so taking either loses the other. 1 (default) gives the passage's box a flag of its own, kept once set even if the fix is switched off. A save that took one of the two boxes before the fix can't tell which: the fix counts it as the hideout's, so if it was the passage's, the passage gives its box once more. Console cvar `fix_shared_clover`. Applies only while `RetailFixes` is 2 | RetailFix_ReadConfig / RetailFix_WriteConfig | Options → Advanced options → More options |
| RetailFixTerrainSeams | Hairline seams show between the cubes of the outdoor ground. 1 (default) draws the terrain, sea and sky on the 1997 integer path, with no seams and the same on every platform; 0 keeps the float path the rest of the game uses, as lba2cc drew it before. Console cvar `fix_terrain_seams`. Applies only while `RetailFixes` is 2 | RetailFix_ReadConfig / RetailFix_WriteConfig | Options → Advanced options → More options |
| RetailFixJetpackTurn | Coming down from a height to its float level (off a cliff or a rooftop), the Super Jetpack can't turn until it is level again. 1 (default) turns as it does flying level. Console cvar `fix_jetpack_turn`. Applies only while `RetailFixes` is 2 | RetailFix_ReadConfig / RetailFix_WriteConfig | Options → Advanced options → More options |
| RetailFixBazaarHolomap | The holomap bought at the White Leaf Desert bazaar can't be opened, and the stall has it for sale again on the next visit. 1 (default) makes the bought holomap work, as the one in Twinsen's house and the Citadel shop's do. Kept once bought, even if the fix is switched off. Console cvar `fix_bazaar_holomap`. Applies only while `RetailFixes` is 2 | RetailFix_ReadConfig / RetailFix_WriteConfig | Options → Advanced options → More options |
| RetailFixNearScenery | Outdoors, walls, roofs and ground close to the camera go missing, and black fills the foot of the picture below the ground that went. 1 (default) cuts them close to the eye and draws the rest; something that would then hide Twinsen is drawn see-through. 0 keeps the original's rule. Characters keep it either way. Console cvar `fix_near_scenery`. Applies only while `RetailFixes` is 2 | RetailFix_ReadConfig / RetailFix_WriteConfig | Options → Advanced options → More options |
| RetailFixFlightHeight | A clover leaf that puts Twinsen back where he last stood moves the height bats and other flying creatures fly at, up or down by as much as two thirds of a brick, for as long as he stays in the scene; each more in the same visit adds to it. Loading a save can too, and so does coming back to a scene `SceneKeep` kept. 1 (default) keeps their height. Console cvar `fix_flight_height`. Applies only while `RetailFixes` is 2 | RetailFix_ReadConfig / RetailFix_WriteConfig | Options → Advanced options → More options |
| RetailFixRunningJump | Running in Sporty into another scene, a jump pressed in the first moments there (up to about 0.4 s) is the short one from a stand; running on from a save made in a run and loaded from the title or standing still, every jump is, until Twinsen stops. 1 (default) gives the running jump, as anywhere else. Console cvar `fix_running_jump`. Applies only while `RetailFixes` is 2 | RetailFix_ReadConfig / RetailFix_WriteConfig | Options → Advanced options → More options |
| RetailFixStairWall | Between an indoor stairway and the wall beside it (Twinsen gets there at the stairway's top corner, or by dropping on from the floor next to it), he is stuck in place unless he faces almost flush along the wall. 1 (default) slides him along it up or down at any angle; the strip can be got into as before. Console cvar `fix_stair_wall`. Applies only while `RetailFixes` is 2 | RetailFix_ReadConfig / RetailFix_WriteConfig | Options → Advanced options → More options |
| RetailFixOutdoorCorner | Outdoors, Twinsen catches on corners: a step that meets the corner of a wall, post or other decor takes him half into it, where he can stay stuck, and he stops where two pieces of a fence join under him with something beside it, and here and there along the edge of a cliff. 1 (default) slides him past. Console cvar `fix_outdoor_corner`. Applies only while `RetailFixes` is 2 | RetailFix_ReadConfig / RetailFix_WriteConfig | Options → Advanced options → More options |
| ExploitFixes | Fix retail exploits: 0 no, 1 yes (default). Not under `RetailFixes`. Console cvar `fix_exploits`. See "Exploit fixes" below | ExploitFix_ReadConfig / ExploitFix_WriteConfig | Options → Advanced options → More options |

### Retail fixes

A retail fix changes a bug the 1997 release has, so it changes play against the original. Each
has its own key, named `RetailFix<Name>`, and `RetailFixes` decides which apply:

- **0, No:** every fix is off, including fixes added in later versions. These are the original's
  rules.
- **1, Yes:** every fix is on, whatever its own key says.
- **2, Custom:** each fix's own key decides.

Yes and No never rewrite the per-fix keys, so switching back to Custom brings the choices back.
Setting a fix from the console switches `RetailFixes` to 2 by itself. Editing this file does not:
the reader cannot tell a key changed on purpose from one kept under Yes or No. So a hand edit of a
`RetailFix<Name>` key also needs `RetailFixes: 2`.

A fix that writes game state (a quest flag, a count) leaves it in the save. Switching the fix off
later changes the rules from then on and does not undo what it wrote.

A replay runs a fix the way its recording did: every fix row and the master row are recorded. A
recording made before `RetailFixTerrainSeams` existed replays with it off, whatever `RetailFixes`
says ([RECORDING.md](RECORDING.md)). So does one made before any later fix.

Some bugs are in the game data, the life scripts, not in the engine: a pickup that sets a count
where it should add to it. Their fixes override the one instruction as it runs, matched by the
scene, the object, the instruction's place in its script and its bytes; a release whose data
differs there is left alone. Such a fix applies from the next instruction it reaches.

### Exploit fixes

Some bugs of the 1997 release are what speedruns are built on. Their fixes answer to
`ExploitFixes` alone, whatever `RetailFixes` says:

- **0, No:** the exploits work as in the original. The retail fixes stay as `RetailFixes` has them.
- **1, Yes:** they are fixed, the default.

It covers one: the **magic overflow**. The Protective spell takes 2 magic points a second and ends
at 0, but the points are a byte, so a drain larger than what is left wraps them round to near 255
and the spell goes on, with far more magic than the level holds. Fixed, the points stop at 0 and
the spell ends. How runs do it is in
[SPEEDRUN_MECHANICS.md](SPEEDRUN_MECHANICS.md#7-the-magic-points-wrap-round-when-the-protective-spell-overdraws-them).

It is recorded. A recording made before the setting existed replays with the exploits working.

### Items on the D-pad

The game has four shortcuts to an item: the protective spell, the Protopack, the lightning spell and
the Nitro-Meca-Penguin. They are on the D-pad's up, down, left and right, and on C, J, F and N. With
`DPadItems` on, each uses the item you put on it instead (#370).

- **Putting one on.** In the inventory, hold the weapon button (Left Alt, the right shoulder button)
  and press a direction, or one of the four keys: the item under the cursor goes on it. An item is on
  one shortcut at a time, so a second one takes it from the first, and the same one again takes it
  off. The item's box shows the direction, or the key when the keyboard opened the inventory.
- **Using it.** In play, the direction uses the item as choosing it in the inventory does, wherever
  the inventory can be opened: a weapon goes in Twinsen's hand, the holomap opens, and someone who
  waits for an object gets it. An item the inventory would refuse, such as a spell without the magic
  for it, is refused by the same sound. One he doesn't have, or no longer has, does nothing.
- **The keys.** The shortcuts are the last four rows of the key pages (`Input32_1` to `Input35_2`,
  `Gamepad32` to `Gamepad35_2`). The pages still name them by the original's items.
- **Saves.** The four items are your setup, not part of a game: they are in `lba2.cfg`, no save holds
  them, and two games share them. In a game where Twinsen has yet to find one, its direction does
  nothing until he does.

The five settings are recorded, so a recording replays the same on a setup with other items, and gives
those back at its end. A recording made before the setting existed replays with it off.

## How a key is declared

A key is one row in a table, in the module that owns the setting. The cfg reader, the cfg writer and
the console's cvar table all read that table rather than naming the setting, so adding a key is a
single row and its rule, not merely its range, reaches every surface that can write it: the console hands a typed value to the setting's owner rather than deciding for itself, so a key answers the console and the config file the same way. The row type is `T_SETTING` in
[SOURCES/SETTINGS.H](../SOURCES/SETTINGS.H).

Three tables exist today: `BootSettings` in [SOURCES/CONFIG_FILE.CPP](../SOURCES/CONFIG_FILE.CPP) for the boot and
display keys, `FollowCamSettings` in [SOURCES/FOLLOWCAM.CPP](../SOURCES/FOLLOWCAM.CPP) for the Auto camera's, and
`AudioSettings` in [SOURCES/AMBIANCE.CPP](../SOURCES/AMBIANCE.CPP) for the volumes and the stereo swap.
**Row order is the file's key order**, which players see: the config is rewritten in table order, so
moving a row reorders every existing `lba2.cfg` on the next save.

**A row states what happens to a value outside its range**, because the engine does not do one thing
here, it does four. This is the vocabulary behind the "Clamping / notes" column above:

| Rule | Meaning | Example key |
|------|---------|-------------|
| `SETTING_CLAMP` | move it to the nearer bound | DetailLevel |
| `SETTING_OR_DEFAULT` | out of range counts as unset, so the default stands | FullScreen, TextureFilter |
| `SETTING_TRUTHY` | any non-zero is on | FollowCamGround, AllCameras |
| `SETTING_RAW` | no range at all; whatever the file said stands | none today |

Picking the wrong one is invisible to a normal config: a file the engine wrote holds only in-range
values, so the rules can only differ on a value the engine did not write. They are covered by a host
test in [`tests/settings/`](../tests/settings/) rather than by any read-write comparison.

Two further columns, both optional:

- **`legacy`** names an older spelling to read when the current key is absent, so a renamed key keeps
  working and moves to its new name on the next write. `FollowCamera` reads `AutoCameraCenter` this way.
- **`stored` / `forced`** mark a key some flag can force for one run. The reader keeps what the file
  held, and the writer puts that back rather than the forced value, which is what stops
  `--fixed-timestep` or `--vsync` leaving a one-run choice behind. `Renderer`'s forced value is the
  renderer the boot settled on. See the lifecycle note above.

Not everything is a row. Keys that are not a single integer stay hand-written: `LastSave` and
`Language` are strings, the key bindings and volumes have their own blocks
(`ReadInputConfig` / `ReadVolumeSettings`), and `ResolutionX/Y` follow the separate rule described
above. A hand-written key needs a place in `HandKeys` as well, or an install's value for it is saved
as the player's. Side effects of a setting, applying fullscreen or swapping stereo, run after the table has
loaded the values rather than inside it.

## Code reference


| Concept            | File                      | Function/Symbol                                            |
| ------------------ | ------------------------- | ---------------------------------------------------------- |
| Config read/write  | [CONFIG_FILE.CPP](../SOURCES/CONFIG_FILE.CPP) | `ReadConfigFile`, `WriteConfigFile`, `BootSettings` |
| Setting declaration | [SETTINGS.H](../SOURCES/SETTINGS.H) | `T_SETTING`, `Settings_Coerce`, `Settings_ValueToPersist` |
| Per-module tables | [FOLLOWCAM.CPP](../SOURCES/FOLLOWCAM.CPP) | `FollowCamSettings`, `FollowCam_ReadConfig`, `FollowCam_WriteConfig` |
| Volume persistence | AMBIANCE.CPP              | ReadVolumeSettings, WriteVolumeSettings                    |
| Input persistence  | INPUT.CPP                 | ReadInputConfig, WriteInputConfig                          |
| Key names          | [KEY_NAMES.CPP](../SOURCES/KEY_NAMES.CPP) | `KeyNames_ParseValue`, `KeyNames_FormatValue`      |
| Config path        | DIRECTORIES.CPP           | GetCfgPath, GetDefaultCfgPath                              |
| DefFile API        | LIB386/SYSTEM/DEFFILE.CPP | DefFileBufferInit, DefFileBufferRead*, DefFileBufferWrite* |


## Cross-references

- [MENU.md](MENU.md) for options menu flow
- [SAVEGAME.md](SAVEGAME.md) for LastSave and CompressSave usage
- [AUDIO.md](AUDIO.md) for volume/master volume behavior
- [GFX_OPTIONS.md](GFX_OPTIONS.md) for DetailLevel / Shadow effects
- [CAMERA.md](CAMERA.md) for the Auto camera (`FollowCamera` key) and its settings; [CAMERA_INTERNALS.md](CAMERA_INTERNALS.md) for how the camera works
