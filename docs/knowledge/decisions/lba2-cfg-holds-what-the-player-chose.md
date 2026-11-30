---
type: Decision
title: lba2.cfg holds what the player chose, and the game keeps a file of its own
description: The profile's settings split by who writes them, lba2.cfg for the player (the chosen preset, then only values that differ from it) and a second file for what the game keeps about the player; in a file from before, a value some release or the install put there counts as not chosen; the embedded seed stops being written and the settings tables become the one source of defaults.
status: draft
generated: { by: claude-code/claude-opus-5-5, at: 2026-12-01T12:00:00Z }
owner: /subsystems/console.md
relates_to:
  - /decisions/a-retail-fix-is-a-switch-under-one-row.md
  - /decisions/a-camera-setting-names-its-value-from-before.md
  - /decisions/a-missing-field-is-not-a-value.md
sources:
  - id: plan
    resource: ../../plan/MENU_PLAN.md
    title: MENU_PLAN.md, The config file and What an update may change
  - id: config
    resource: ../../../SOURCES/CONFIG_FILE.CPP
    title: CONFIG_FILE.CPP, WriteOwnedConfig
  - id: settings
    resource: ../../../SOURCES/SETTINGS.H
    title: SETTINGS.H, Settings_MoveDefaults
  - id: followcam
    resource: ../../../SOURCES/FOLLOWCAM.CPP
    title: FOLLOWCAM.CPP, FollowCamDefaultMoves
  - id: input
    resource: ../../../SOURCES/INPUT.CPP
    title: INPUT.CPP, ReadInputConfig and WriteInputConfig
  - id: message
    resource: ../../../SOURCES/MESSAGE.CPP
    title: MESSAGE.CPP, FlagKeepVoice and ClearVoiceFile
  - id: seed
    resource: ../../../SOURCES/LBA2.CFG
    title: The embedded seed
  - id: discovery
    resource: ../../../SOURCES/RES_DISCOVERY.CPP
    title: RES_DISCOVERY.CPP, last_game_dir.txt
  - id: pr-plan
    resource: https://github.com/LBALab/lba2-classic-community/pull/856
    title: The menu and settings plan
  - id: pr-move
    resource: https://github.com/LBALab/lba2-classic-community/pull/869
    title: The camera defaults and the one-time default move
---

# Context

The menu plan wants `lba2.cfg` to hold what the player chose, with the chosen preset as the base
their values sit on, so that a setting the player never set follows its preset as defaults
move.[^plan] Its open question 17 asked whether one file of `Key: value` lines still carries that,
since What's new adds keys about the player that are not settings. Measured on 2026-12-01 with main
at b5d17903:

- **What changes on its own.** A fresh profile on the Activision US CD data, a save loaded, 600
  ticks played, a game saved and the engine quit: the only key that changed without a setting
  being touched was `LastSave`. A setting changed from the console wrote only its own key. The
  game already keeps other things about the player outside the file: `last_game_dir.txt`, the
  saves, the recordings and the logs.[^discovery]
- **What an old file holds.** A profile played since 0.12, 251 keys, set against every release's
  defaults (from the tags v0.12.0, v0.13.0, v0.13.2 and main) and a fresh profile: 152 bindings,
  none chosen (the two that differ are the seed's); 47 settings with no menu row, all at a
  shipped default; 14 settings with a menu row at a shipped default, and `WaveVolume` at the
  seed's 127; 30 keys from another build; three the game keeps. Two values were the player's:
  the outdoor and indoor camera rows. The writer writes every row, so 0.12.0 put 12 camera
  keys into every profile and 0.13 put 24.[^config]
- **What a sparse file gives today.** A profile `lba2.cfg` of three lines (a volume, the Auto
  camera, one keyboard binding): the binding is ignored, because `ReadInputConfig` reads no
  keyboard binding unless `WinMode` is 1.[^input] Over the US CD data the install's own config fills
  every other key. Over GOG Classic data, which ships none, nothing fills them but the rows, and
  the result differs from a fresh profile wherever the seed does: `WaveVolume` 97 against 127,
  a stick binding for turning the camera where the seed has none, and `CompressSave` and
  `FlagKeepVoice` gone, since the writer never writes them and they were only ever in the file
  because the seed put them there.
- **What 1997 shipped.** The EA release's config (the GOG Classic package keeps one under
  `Speedrun/Windows`) and the demo's both have `WaveVolume: 97` and `CompressSave: 1`; the EA
  one has `FlagKeepVoice: OFF`, the demo's `ON`. The seed is the one that says 127.[^seed]

`Settings_MoveDefaults`, added with the camera defaults of #869, moves a row the profile holds at
an old default to the new one, once per marker version, and its comment says what it cannot know:
a value chosen on purpose that equals the old default moves too.[^settings][^followcam][^pr-move]

# Decision

1. **Two files in the profile, split by who writes them.** `lba2.cfg` is the player's: the chosen
   preset, the settings and the bindings. The game writes it only when the player changes
   something, and it is what a player shares, imports, keeps as a settings backup and resets. A
   second file beside it holds what the game keeps about the player: `LastSave`, `LastBuildRun`,
   `NewSeen` and markers such as `GpuAutoTuned`. The game writes it whenever it needs to; nobody
   shares it, and deleting it loses nothing a player set. Both stay `Key: value` lines read by
   `DEFFILE.CPP`. `LastSave` moves there on the first write in the new form.
2. **The player's file holds the preset and what differs from it,** as the plan's point 2 has
   it: a value only where it differs from its base, the chosen preset's value for a setting
   presets set and the default for the rest.[^plan]
3. **In a file from before, a value the release or the install put there is not the player's.**
   A value in a profile written before the new writer counts as not named, and follows its
   base, when it equals what was there without the player: a default some release shipped for
   that key, the seed's value, or the install's own config. Any other value is kept as the
   player's. The build carries, per key, the values releases shipped as its default, made from
   the release tags and the seed, and each release adds its row. This replaces
   `Settings_MoveDefaults` and its `FollowCamDefaults` marker. The cost is accepted: a value a
   player chose on purpose that equals a shipped default follows its base from then on.
4. **The seed stops being written.** The settings tables, and the reader's defaults for the few
   keys outside them, are the one source of defaults, and where the 1997 release shipped a value
   for a key the game reads, the default is that value (`WaveVolume` 97, `CompressSave` 1, which
   today reads as off when absent). The game data's own config stays a layer under the
   profile, and its keys win over the same keys in a profile.
5. **`FlagKeepVoice` stays, at ON.** `OFF` was the 1997 installer's choice to delete speech
   copied from the CD to the hard disk once it was played (`ClearVoiceFile`), and no one wants
   that today. The key is read as now, the installer's and never written by the profile's
   writer, and the guard that never deletes a file under the game data folder stays, so an EA
   config's `OFF` can clear only a copy the game made itself.[^message]
6. **`WinMode` goes with the bindings and then goes away.** It names the keycode set the `Input`
   lines use (DOS scancodes in every retail config, SDL scancodes in the port's). The reader
   stops gating on it and reads each binding on its own, falling back to the default as it does
   once the mark is set.[^input]

# Non-goals

- **SQLite or another store.** The data is a few hundred short lines that players read, edit and
  share; a database would take that away and add a dependency on every platform the port builds
  for.
- **A file for settings that belong to one machine** (resolution, fullscreen, Vsync). They stay in
  `lba2.cfg` until profiles are synced between devices, which is when that line is worth a file.
- **Bindings in files of their own.** Whether pad bindings are kept per pad is the plan's open
  question 18; this does not decide it.
- **The second file's name.** Open; `lba2.state` was the name the mocks used.
- **Older builds reading a profile written in the new form.** The port is at 0.13.2, and an older
  build that finds `LastSave` gone loses only which save its list starts on.
- **Code.** The writer and the reader change in the plan's later steps (S3 and S4).

[^plan]: [docs/plan/MENU_PLAN.md](../../plan/MENU_PLAN.md), "The config file" and "What an update may change". Pull request 856 on origin.
[^config]: [SOURCES/CONFIG_FILE.CPP](../../../SOURCES/CONFIG_FILE.CPP), `WriteOwnedConfig`, which writes every row and `LastSave`.
[^settings]: [SOURCES/SETTINGS.H](../../../SOURCES/SETTINGS.H), the comment above `Settings_MoveDefaults`.
[^followcam]: [SOURCES/FOLLOWCAM.CPP](../../../SOURCES/FOLLOWCAM.CPP), `FollowCamDefaultMoves` and `FOLLOW_CAM_DEFAULTS_VERSION`.
[^pr-move]: Pull request 869 on origin.
[^input]: [SOURCES/INPUT.CPP](../../../SOURCES/INPUT.CPP), `ReadInputConfig` and `WriteInputConfig`.
[^message]: [SOURCES/MESSAGE.CPP](../../../SOURCES/MESSAGE.CPP), `FlagKeepVoice` and `ClearVoiceFile`.
[^seed]: [SOURCES/LBA2.CFG](../../../SOURCES/LBA2.CFG), embedded by `cmake/embed_lba2_cfg.cmake` and written only when neither the profile nor the install has a config.
[^discovery]: [SOURCES/RES_DISCOVERY.CPP](../../../SOURCES/RES_DISCOVERY.CPP), `last_game_dir.txt`.
