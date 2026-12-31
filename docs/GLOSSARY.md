# Engine glossary

Domain terms for the LBA2 engine. Each entry links to the source file where the
concept is defined or primarily implemented.

Truth hierarchy: code > this document > external sources.

## Project and settings

The project's own words: how its settings are sorted and what players are offered. One concept
keeps one name across the menu, the docs, `lba2.cfg` and the console; where an older name stays
for compatibility, the mapping below says so. The reasons behind the terms are in
[PRINCIPLES.md](PRINCIPLES.md) and [ARCHITECTURE.md](ARCHITECTURE.md#the-rings-and-the-core); how
they reach the menu is [plan/MENU_PLAN.md](plan/MENU_PLAN.md).

### Four questions, four sets of words

| Question | Words | Who decides |
|---|---|---|
| How far along is this setting? (**ring**) | Shell, Experimental. A setting the 1997 game already had, a retail fix, or the core's own (the window, the fixed timestep) is in no ring. | Contributors, on evidence ([moving inward](ARCHITECTURE.md#moving-inward)) |
| Which values do I want? (**preset**) | Original, Improved | The player |
| Do my values differ from my preset? | changed when they do ("Preset: Improved, changed") | Nobody: the values arrive there |

Experimental is a ring, not a set of values, so there is no Experimental preset. Its rows and
every tuning value are on More options, a page always offered with no switch to show it; an
Experimental-ring row is tagged "experimental" there, and the page's row says it is in English
and that those rows may change or go.

The chosen preset is stored in `lba2.cfg` as the base the player's own values sit on, so a
player on a preset follows that preset's values from build to build. The preset row names the
chosen preset ("Preset: Improved") and marks it changed when the player's own values differ from
it; changed is never chosen. A preset sets only the game's settings, never the player's own.

### Terms

| Term | Player sees | Definition | Not to be confused with |
|---|---|---|---|
| The original | Original | The game as the 1990s CD release played it: the reference every change is measured against ([principle 1](PRINCIPLES.md#1-the-original-is-the-reference)). | The 2022 release |
| Original (preset) | Original | Every switch at its value from before, and the original's bugs kept: the game as the 1990s CD release played it, on the player's screen. The word is also a setting's value that gives the 1997 behaviour ("Outdoors: Original"). Called Classic until 2026-12. | The 2022 release, whose stores call it Classic |
| The 2022 release | -- | The official re-release of 2022 (on Steam and GOG). A second witness at most, never the reference. | The original |
| Value from before | -- | The value of a setting the port added that gives back what the game did before it existed (`SETTING_BEFORE` in [SOURCES/SETTINGS.H](../SOURCES/SETTINGS.H)). The Original preset applies these to switches, never to the player's settings or to tuning values. The core's own settings have none. | The default |
| The default | -- | A row's compiled default: what a fresh install gets, and what the Improved preset gives. Not a preset of its own. | The value from before |
| Shell (ring) | -- | What the port stands behind: tested features, and the player's settings that belong to them. A ring says how far along a feature is, not whether it changes play or what its default is. A setting moves in with the evidence [moving inward](ARCHITECTURE.md#moving-inward) asks for; going on by default, and so into Improved, is a later step. The Auto camera is in Shell, off by default. | Improved (preset) |
| Improved (preset) | Improved | Every setting a preset sets at its default: what a fresh install gets, with retail fixes on and each Shell switch that has gone on by default. It follows the defaults as they move. A `lba2.cfg` with no `Preset` key is on Improved. Called Modern until 2026-12. | Shell (ring) |
| Experimental (ring) | experimental (a tag on a row of More options, or on its group's head) | Anything else: features being tried, and the settings that belong to them. Usually off by default, on where a feature needs it (the views HD needs); comes out without ceremony. | Experimental builds (a platform tier's pre-release) |
| Changes play | -- | A setting that changes the game's rules, not how it is shown or handled: a retail fix, scenes kept as they were left. Recorded, so a replay plays it as it was played. A property of its own, not a ring. | Shell (ring) |
| Changed (preset) | Preset: Improved, changed | On the preset row: the player's own values differ from the chosen preset in a setting presets set. Computed: the preset is stored, changed is not, and the help line names the settings that differ. | Custom |
| Custom | Custom | On the Fix retail bugs row: a stored value the player cycles to, and each fix's own setting decides. The preset row never shows it. | Changed (preset) |
| Player's setting | -- | A setting no preset changes: every setting the 1997 game had, and the port's settings for the screen, the renderer, the filters, the views HD needs, the fixed timestep, how the mouse and pad feel, and the bindings. Reset settings does change them. | Tuning value |
| Retail fix | Fix retail bugs | A fix to a bug the original itself had; each has its own switch under the one row ([Decision](knowledge/decisions/a-retail-fix-is-a-switch-under-one-row.md)). | Enhancement |
| Exploit fix | Fix retail exploits | A fix to a bug of the original that speedruns use: on by default under a switch of its own, which Fix retail bugs does not control ([what it covers](SPEEDRUN_MECHANICS.md)). | Retail fix |
| Enhancement | -- | A change to the design: its own setting, off by default when it lands. | Retail fix |
| Tuning value | -- (shown on More options) | A number that adjusts a feature rather than switching it. Stays Experimental even when its feature is in Shell. Every preset leaves it at its default. Sensitivity is not one: the player sets it for comfort, so it is a player's setting with a menu row. | Player's setting |
| Core | -- | What everything else is built on: the inner core (the game's rules and formats) and the outer core (the platform, recording, the settings tables). | |
| Tier | -- | How often a platform is tested on hardware ([Where it runs](ARCHITECTURE.md#where-it-runs)). | Ring |
| Profile | -- | The folder `--profile` names: one player's settings and saves ([plan/PORTABILITY_PLAN.md](plan/PORTABILITY_PLAN.md)). | Preset, settings backup |
| Settings backup | Settings backup | A copy of `lba2.cfg` the player saves and loads from the menu, and the one kept before a preset or Reset settings replaces values. Planned. | Profile |
| Preset | -- | In docs about settings, only a player preset. The chosen one is stored (`Preset` in `lba2.cfg`) and is the base for every setting presets set. Build presets are "CMake presets". | |

### Reserved words

- **Classic** is never a preset or a setting's value: those say Original ("Outdoors: Original",
  "640x480 (Original)", "Menu system: Original"). It is in this project's name and in the stores'
  names for the 2022 release's data (Steam Classic, GOG Classic); the release itself is "the 2022
  release". "Original" in plain English stays ("Movies at original size"). Docs about menus say
  "today's menu" and "the new menu" ([plan/MENU_PLAN.md](plan/MENU_PLAN.md#todays-menu-and-the-new-menu)),
  since which menu is up is not a preset.
- **Mode** is not a preset: recordings already have `mode.` header lines and the engine has
  `CubeMode`.
- **Profile** is not a preset or a backup.
- **Options** is a place, as the original calls its menu: the menu itself, a part of it and a
  row that opens one (Options, Advanced options). **Settings** are the values chosen there: a row
  that acts on values says settings (Reset settings), as docs and `lba2.cfg` do; a row that
  takes a change back says what it undoes (Undo preset, Undo reset).

[tests/menu_labels/test_label_words.cpp](../tests/menu_labels/test_label_words.cpp) fails a menu
label that breaks one of these rules, and a word reserved here needs a rule there.

### One concept, several names

Older names stay where changing them would break a player's file or a recording. New settings
take one name for every surface.

| Concept | Menu | `lba2.cfg` | Console | Code |
|---|---|---|---|---|
| Auto camera | Outdoors: Auto / Original | `FollowCamera` (reads the older `AutoCameraCenter`) | `cam_follow` | `FollowCamera` |
| Interior follow | Indoors: Auto / Original | `FollowCameraInterior` | `cam_interior` | `FollowCamInterior` |
| Interior follow's look | Indoors view: Middle / Top left / Top right / Bottom left / Bottom right | `FollowCamInteriorLook` | `cam_interior_look` | `FollowCamInteriorLook` |
| Fix retail bugs | Fix retail bugs: Yes / No / Custom | `RetailFixes` | `fix_retail` | `RetailFixes` |
| Fix retail exploits | Fix retail exploits: Yes / No | `ExploitFixes` | `fix_exploits` | `ExploitFixes` |
| Items on the D-pad | Item shortcuts | `DPadItems`, `DPadItemUp`, `DPadItemDown`, `DPadItemLeft`, `DPadItemRight` | `dpad_items`, `dpad_item_up`, `dpad_item_down`, `dpad_item_left`, `dpad_item_right` | `DPadItems`, `DPadItem` |
| Menu system | Menu system: Original / lba2cc | `MenuSystem` | `menu_system` | `MenuSystemChoice` (enum `MenuSystem`) |
| Window fullscreen | Fullscreen / Windowed | `DisplayFullScreen` | `gfx_fullscreen` | `DisplayFullScreen` |
| Movie camera | Movie camera: On / Off | `AllCameras` | `movie_camera` | `AllCameras` |
| Camera by mouse | Invert mouse: Off / Up/down / Left/right / Both, Mouse speed: 1 to 10 / Custom | `MouseInvertX`, `MouseInvertY`, `MouseSensitivityX`, `MouseSensitivityY` | `cam_mouse_invert_x`, `cam_mouse_invert`, `cam_mouse_x`, `cam_mouse_y` | `MouseCameraInvertX`, `MouseCameraInvertY`, `MouseCameraSensX`, `MouseCameraSensY` |
| Camera by stick | Invert stick: Off / Up/down / Left/right / Both, Stick speed: 1 to 10 / Custom | `GamepadCameraInvertX`, `GamepadCameraInvertY`, `GamepadCameraSensX`, `GamepadCameraSensY` | `cam_stick_invert_x`, `cam_stick_invert`, `cam_stick_x`, `cam_stick_y` | `GamepadCameraInvertX`, `GamepadCameraInvertY`, `GamepadCameraSensX`, `GamepadCameraSensY` |
| Video size | Movies at original size / Movies fit to screen | `FullScreen` | `gfx_movie_size` | `VideoFullScreen` |

## World

| Term | Also known as | Definition | Code location | Reference |
|------|---------------|------------|---------------|-----------|
| Cube | Scene, Room | A single game level or room. The world has 222 cubes (0-221). `NumCube` holds the current index. See [SCENES.md](SCENES.md) for the full index with location names. | `SOURCES/OBJECT.CPP` (`ChangeCube`) | -- |
| CubeMode | -- | 0 = interior (isometric grid), 1 = exterior (3D heightmap). | `SOURCES/COMMON.H` (`CUBE_INTERIEUR`, `CUBE_EXTERIEUR`) | -- |
| BufCube | Collision grid | 64x64x25 cell grid loaded per interior scene. Each cell holds a collision value. | `SOURCES/GRILLE.CPP` | -- |
| Zone | Trigger zone | Axis-aligned bounding box that triggers an action when the hero enters it. | `SOURCES/COMMON.H` (`T_ZONE`), `SOURCES/OBJECT.CPP` (`CheckZoneSce`) | -- |
| Zone type | -- | Numeric 0-9 (`MAX_TYPES_ZONE=10`). Type 0 = cube change, type 1 = camera, type 6 = ladder. No named constants in source. | `SOURCES/COMMON.H`, `SOURCES/OBJECT.CPP` | -- |
| HQR | -- | Archive file format used for all game resources. | `SOURCES/COMMON.H` (file name constants) | [LBA File Info](https://lbafileinfo.kaziq.net/index.php/LBA_2_files) (incomplete; missing VIDEO.HQR) |

## HQR resource files

Purposes sourced from [LBA File Info](https://lbafileinfo.kaziq.net/index.php/LBA_2_files),
verified against `#define` constants in `SOURCES/COMMON.H` (lines 66-80).
LBA File Info omits `VIDEO.HQR`; the list below is complete per the source code.

| File | Purpose |
|------|---------|
| `LBA2.HQR` | Ending credits data |
| `SCENE.HQR` | Scripts defining active scene content |
| `BODY.HQR` | 3D models of characters |
| `ANIM.HQR` | Animations for 3D models |
| `ANIM3DS.HQR` | 3DS-format animations |
| `OBJFIX.HQR` | 3D models of fixed objects |
| `SAMPLES.HQR` | Sound samples (excluding voices) |
| `TEXT.HQR` | In-game dialogue text |
| `SCREEN.HQR` | Full-screen images |
| `SPRITES.HQR` | Compressed sprites; see [MENU.md](MENU.md) for **`SPRITE_CURSOR`** (173) and the menu pointer |
| `SPRIRAW.HQR` | Raw-format sprites |
| `RESS.HQR` | Miscellaneous resources |
| `LBA_BKG.HQR` | Isometric background maps, bricks, objects |
| `HOLOMAP.HQR` | Holomap data and textures |
| `VIDEO.HQR` | Video/cinematic data |
| `SCRSHOT.HQR` | Demo screenshot images |

### ILE/OBL pairs (exterior island surfaces)

Each island has a `.ile` (3D surface + textures) and `.obl` (3D objects) file.
Loaded dynamically by `SOURCES/3DEXT/LOADISLE.CPP`; island base names (for index)
in `SOURCES/EXTFUNC.CPP` (lines 202-213). Table below shows asset filenames.

| Files | Island |
|-------|--------|
| `Citabau.ile/obl` | Citadel Island (good weather) |
| `Citadel.ile/obl` | Citadel Island (rain) |
| `Desert.ile/obl` | White Leaf Desert |
| `Emeraude.ile/obl` | Emerald Moon |
| `Celebrat.ile/obl` | Celebration Island (no statue) |
| `Celebra2.ile/obl` | Celebration Island (statue emerged) |
| `Otringal.ile/obl` | Otringal |
| `Platform.ile/obl` | Island of the Wannies |
| `Mosquibe.ile/obl` | Island of the Mosquibees |
| `Knartas.ile/obl` | Francos Island |
| `Ilotcx.ile/obl` | Island CX |
| `Ascence.ile/obl` | Elevator to the Undergas |
| `Souscelb.ile/obl` | Volcano Island |
| `Moon.ile/obl` | A second Emerald Moon, on the disc but never loaded: `IleLst` has only `emeraude` |

### VOX files (voice packs)

`xx_NNN.vox` where `xx` is the language code. See [LBA File Info](https://lbafileinfo.kaziq.net/index.php/LBA_2_files) for per-island mapping.

## Objects

| Term | Also known as | Definition | Code location | Reference |
|------|---------------|------------|---------------|-----------|
| T_OBJET | -- | Full game object: position, body, anim, scripts, collision, flags, stats. Up to `MAX_OBJETS` (100) per scene. Hero is always object 0. | `SOURCES/DEFINES.H` | -- |
| T_OBJ_3D | Obj | 3D sub-struct within `T_OBJET`: X/Y/Z position, Alpha/Beta/Gamma rotation, Body/Anim indices, frame state. | `LIB386/H/OBJECT/AFF_OBJ.H` | -- |
| ListObjet | -- | Array of `T_OBJET[MAX_OBJETS]`. Populated by `ChangeCube()` on scene load. | `SOURCES/OBJECT.CPP` | -- |
| GenBody | Body index | Which 3D model the object currently uses. See enum table below. | `SOURCES/DEFINES.H` (`GEN_BODY_*`) | -- |
| GenAnim | Animation ID | Which animation is currently playing. See enum table below. | `SOURCES/DEFINES.H` (`GEN_ANIM_*`) | -- |
| ZV | Zone de Vie, Bounding volume | Axis-aligned bounding box of an object: `XMin/XMax`, `YMin/YMax`, `ZMin/ZMax`. Hero ZV is ~500 units wide, nearly filling a 512-unit grid cell. | `SOURCES/DEFINES.H` (T_OBJET fields) | -- |

## Scripts

| Term | Also known as | Definition | Code location | Reference |
|------|---------------|------------|---------------|-----------|
| Life Script | Behavior script, LM_* | Bytecode controlling object behavior (AI decisions, dialogue triggers, state changes). Executed per-frame by `DoLife()`. 131 `LM_*` opcodes in `SOURCES/COMMON.H`; often cited as 155 total (parameter variants or external count). | `SOURCES/GERELIFE.CPP`, `SOURCES/COMMON.H` | -- |
| Track Script | Movement script, TM_* | Bytecode controlling object movement paths (go-to-point, wait, loop). Executed per-frame by `DoTrack()`. 53 macros total. | `SOURCES/GERETRAK.CPP`, `SOURCES/COMMON.H` | -- |
| PtrLife / OffsetLife | -- | Pointer to life script bytecode and current execution offset within it. | `SOURCES/DEFINES.H` (T_OBJET fields) | -- |
| PtrTrack / OffsetTrack | -- | Pointer to track script bytecode and current execution offset. | `SOURCES/DEFINES.H` (T_OBJET fields) | -- |

## Hero

| Term | Also known as | Definition | Code location | Reference |
|------|---------------|------------|---------------|-----------|
| Comportement | Behavior mode | Hero's current play style, affecting movement, combat, and abilities. | `SOURCES/COMMON.H`, `SOURCES/PERSO.CPP` | -- |
| ListVarGame | Game variables | Array of 256 quest/story state variables (`MAX_VARS_GAME`). Set by `LM_SET_VAR_GAME`, read by life scripts. | `SOURCES/GLOBAL.CPP` | -- |
| DemoSlide | Demo mode | Built-in non-playable mode. Player input is ignored, dialogues auto-advance. | `SOURCES/GLOBAL.CPP`, `SOURCES/C_EXTERN.H` | -- |
| Input | Input bitmask | Bitfield of currently pressed actions. See input names table below. | `SOURCES/PERSO.CPP` (`MyGetInput`) | -- |
| Beta | Facing angle | Object orientation, 0-4095 (4096 = 360 degrees). 0 = +Z (north), 1024 = +X (east), 2048 = -Z (south), 3072 = -X (west). | `SOURCES/DEFINES.H` (`MAX_ANGLE=4096`) | -- |

## Collision grid (interior scenes)

Interior scenes use an isometric grid-based collision system.

| Property | Value | Source |
|----------|-------|--------|
| Grid cells X/Z | 64 x 64 | `SIZE_CUBE_X=64`, `SIZE_CUBE_Z=64` in `SOURCES/DEFINES.H` |
| Y levels | 25 | `SIZE_CUBE_Y=25` in `SOURCES/DEFINES.H` |
| Cell size (XZ) | 512 world units | `SIZE_BRICK_XZ=512` in `SOURCES/DEFINES.H` |
| Y level height | 256 world units | `SIZE_BRICK_Y=256` in `SOURCES/DEFINES.H` |
| Full rotation | 4096 units | `MAX_ANGLE=4096` in `SOURCES/DEFINES.H` |

### Collision values

| Value | Meaning |
|-------|---------|
| 0 | Empty (passable if floor below) |
| 1 | Solid wall |
| 2-5 | Simple slopes (connect adjacent Y levels) |
| 6-13 | Composite slopes |

### Walkability rules

A cell is walkable when:
- `col=0` with solid floor below (`col=1` at Y-1, or Y=0 for implicit ground), OR
- `col=2-13` (slope provides its own floor)
- Head clearance: 5 Y-levels above must be empty

The hero ZV is ~500 units wide (+-250), leaving only ~6 units clearance per side
in a 512-unit cell. Off-center positions cause corner clipping.

## Movement (approximate at 25 FPS)

| Parameter | Value | Notes |
|-----------|-------|-------|
| Walk speed | 48 units/frame | After 8-frame startup delay |
| Turn rate (in-place) | ~61 beta/frame avg | 6-frame startup, accelerates 58 to 90 |
| Turn rate (walking) | ~41 beta/frame | UP+LEFT or UP+RIGHT composite input |
| Beta range | 0-4095 (4096 = 360 degrees) | 0=north, 1024=east, 2048=south, 3072=west |

## Enum reference tables

### GenAnim (animation IDs)

| Value | Constant | Meaning |
|-------|----------|---------|
| 0 | GEN_ANIM_RIEN | Idle |
| 1 | GEN_ANIM_MARCHE | Walk |
| 2 | GEN_ANIM_RECULE | Back up |
| 3 | GEN_ANIM_GAUCHE | Turn left |
| 4 | GEN_ANIM_DROITE | Turn right |
| 5 | GEN_ANIM_ENCAISSE | Hit (take damage) |
| 6 | GEN_ANIM_CHOC | Shock/collision |
| 7 | GEN_ANIM_TOMBE | Fall |
| 8 | GEN_ANIM_RECEPTION | Landing |
| 9 | GEN_ANIM_RECEPTION_2 | Landing (alt) |
| 10 | GEN_ANIM_MORT | Death |
| 11 | GEN_ANIM_ACTION | Action |
| 12 | GEN_ANIM_MONTE | Climb up |
| 13 | GEN_ANIM_ECHELLE | Ladder |
| 14 | GEN_ANIM_SAUTE | Jump |
| 15 | GEN_ANIM_LANCE | Throw |
| 16 | GEN_ANIM_CACHE | Hide |
| 17 | GEN_ANIM_COUP_1 | Melee hit 1 |
| 18 | GEN_ANIM_COUP_2 | Melee hit 2 |
| 19 | GEN_ANIM_COUP_3 | Melee hit 3 |
| 20 | GEN_ANIM_TROUVE | Find/discover |
| 21 | GEN_ANIM_NOYADE | Drowning |
| 22 | GEN_ANIM_CHOC2 | Shock 2 |
| 23 | GEN_ANIM_SABRE | Sword swing |
| 24 | GEN_ANIM_DEGAINE | Draw weapon |
| 25 | GEN_ANIM_SAUTE_GAUCHE | Jump left |
| 26 | GEN_ANIM_SAUTE_DROIT | Jump right |
| 27 | GEN_ANIM_POUSSE | Push |
| 28 | GEN_ANIM_PARLE | Talk |
| 29 | GEN_ANIM_DART | Dart |
| 30 | GEN_ANIM_DESCEND | Climb down |
| 31 | GEN_ANIM_ECHDESC | Ladder descend |
| 32 | GEN_ANIM_ARRIMAGE | Dock/attach |
| 33 | GEN_ANIM_SKATE | Skate |
| 34 | GEN_ANIM_SKATEG | Skate left |
| 35 | GEN_ANIM_SARBACANE | Blowgun |
| 36 | GEN_ANIM_GANT_DROIT | Right glove |
| 37 | GEN_ANIM_GANT_GAUCHE | Left glove |
| 38 | GEN_ANIM_PISTOLASER | Laser pistol |
| 39 | GEN_ANIM_FOUDRE | Lightning |
| 40 | GEN_ANIM_ESQUIVE_DROITE | Dodge right |
| 41 | GEN_ANIM_ESQUIVE_GAUCHE | Dodge left |
| 42 | GEN_ANIM_ESQUIVE_AVANT | Dodge forward |
| 43 | GEN_ANIM_ESQUIVE_ARRIERE | Dodge backward |
| 44 | GEN_ANIM_FEU | Fire |
| 45 | GEN_ANIM_SARBATRON | Sarbatron |
| 46 | GEN_ANIM_GAZ | Gas |
| 47 | GEN_ANIM_LABYRINTHE | Labyrinth |

### GenBody (body/model IDs)

| Value | Constant | Meaning |
|-------|----------|---------|
| 0 | GEN_BODY_NORMAL | Default body |
| 1 | GEN_BODY_TUNIQUE | Tunic |
| 2 | GEN_BODY_SABRE | With sword |
| 3 | GEN_BODY_SARBACANE | With blowgun |
| 4 | GEN_BODY_SARBATRON | With sarbatron |
| 5 | GEN_BODY_GANT | With glove |
| 6 | GEN_BODY_PISTOLASER | With laser pistol |
| 7 | GEN_BODY_MAGE | Wizard robe |
| 8 | GEN_BODY_MAGE_SARBACANE | Wizard + blowgun |
| 9 | GEN_BODY_FEU | Fire |
| 10 | GEN_BODY_TUNIQUE_TIR | Tunic (firing) |
| 11 | GEN_BODY_MAGE_TIR | Wizard (firing) |
| 12 | GEN_BODY_LABYRINTHE | Labyrinth |

### Move types

| Value | Constant | Meaning |
|-------|----------|---------|
| 0 | NO_MOVE | Stationary |
| 1 | MOVE_MANUAL | Player-controlled |
| 2 | MOVE_FOLLOW | Follow target |
| 3 | MOVE_TRACK | Following track script |
| 4 | MOVE_FOLLOW_2 | Follow (variant) |
| 5 | MOVE_TRACK_ATTACK | Track + attack |
| 6 | MOVE_SAME_XZ | Match target XZ |
| 7 | MOVE_PINGOUIN | Penguin slide |
| 8 | MOVE_WAGON | Wagon/rail |
| 9 | MOVE_CIRCLE | Circular |
| 10 | MOVE_CIRCLE2 | Circular (variant) |
| 11 | MOVE_SAME_XZ_BETA | Match XZ + facing |
| 12 | MOVE_BUGGY | Vehicle (buggy) |
| 13 | MOVE_BUGGY_MANUAL | Vehicle (manual) |

### Comportement (hero behavior modes)

| Value | Constant | Meaning |
|-------|----------|---------|
| 0 | C_NORMAL | Normal mode |
| 1 | C_SPORTIF | Athletic mode |
| 2 | C_AGRESSIF | Aggressive/combat mode |
| 3 | C_DISCRET | Stealth mode |
| 4 | C_PROTOPACK | Protopack (jetpack predecessor) |
| 5 | C_DOUBLE | Double |
| 6 | C_CONQUE | Conch horn |
| 7 | C_SCAPH_INT_NORM | Diving suit interior (normal) |
| 8 | C_JETPACK | Jetpack |
| 9 | C_SCAPH_INT_SPOR | Diving suit interior (athletic) |
| 10 | C_SCAPH_EXT_NORM | Diving suit exterior (normal) |
| 11 | C_SCAPH_EXT_SPOR | Diving suit exterior (athletic) |
| 12 | C_BUGGY | Buggy vehicle |
| 13 | C_SKELETON | Skeleton disguise |

### Object flags (bit positions)

| Bit | Constant | Meaning |
|-----|----------|---------|
| 0 | CHECK_OBJ_COL | Check object-to-object collision |
| 1 | CHECK_BRICK_COL | Check wall/brick collision |
| 2 | CHECK_ZONE | Check zone triggers |
| 3 | SPRITE_CLIP | Sprite clipping |
| 4 | PUSHABLE | Can be pushed |
| 5 | COL_BASSE | Low collision |
| 6 | CHECK_CODE_JEU | Check game code triggers |
| 7 | CHECK_ONLY_FLOOR | Floor collision only |
| 9 | INVISIBLE | Not rendered |
| 10 | SPRITE_3D | 3D sprite |
| 11 | OBJ_FALLABLE | Can fall |
| 12 | NO_SHADOW | Shadow disabled |
| 13 | OBJ_BACKGROUND | Background object |
| 14 | OBJ_CARRIER | Can carry other objects |
| 15 | MINI_ZV | Reduced bounding volume |
| 16 | POS_INVALIDE | Invalid position |
| 17 | NO_CHOC | No shock/impact |
| 18 | ANIM_3DS | Uses 3DS animation |
| 19 | NO_PRE_CLIP | Skip pre-clipping |
| 20 | OBJ_ZBUFFER | Z-buffer enabled |
| 21 | OBJ_IN_WATER | In water |

### WorkFlags (bit positions)

| Bit | Constant | Meaning |
|-----|----------|---------|
| 0 | WAIT_HIT_FRAME | Waiting for hit frame |
| 1 | OK_HIT | Hit registered |
| 2 | ANIM_END | Animation finished |
| 3 | NEW_FRAME | New animation frame this tick |
| 4 | WAS_DRAWN | Object was rendered this frame |
| 5 | OBJ_DEAD | Object is dead |
| 6 | AUTO_STOP_DOOR | Auto-closing door |
| 7 | ANIM_MASTER_ROT | Master rotation animation |
| 8 | FALLING | Object is falling |
| 9 | OK_SUPER_HIT | Super hit registered |
| 10 | FRAME_SHIELD | Shield frame active |
| 11 | DRAW_SHADOW | Shadow drawn |
| 12 | ANIM_MASTER_GRAVITY | Master gravity animation |
| 13 | SKATING | Skating movement |
| 14 | OK_RENVOIE | Deflection OK |
| 15 | LEFT_JUMP | Jumping left |
| 16 | RIGHT_JUMP | Jumping right |
| 17 | WAIT_SUPER_HIT | Waiting for super hit |
| 18 | TRACK_MASTER_ROT | Track master rotation |
| 19 | FLY_JETPACK | Flying with jetpack |
| 20 | DONT_PICK_CODE_JEU | Don't pick up game code items |
| 21 | MANUAL_INTER_FRAME | Manual inter-frame |
| 22 | WAIT_COORD | Waiting for coordinates |
| 23 | CHECK_FALLING | Checking fall state |

### Input names

Available in the `Input` bitmask (see `MyGetInput`):

`UP`, `DOWN`, `LEFT`, `RIGHT`, `THROW`, `COMPORTEMENT`,
`INVENTORY`, `ACTION`, `TALK`, `RETURN`, `MENUS`, `HOLOMAP`,
`PAUSE`, `DODGE`, `NORMAL`, `SPORTIF`, `AGRESSIF`, `DISCRET`, `CAMERA`
