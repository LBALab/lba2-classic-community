---
type: Subsystem
title: Input
description: Configurable gameplay actions and fixed shared UI directions use one physical-key snapshot; raw scancodes remain for text and fixed shortcuts, the edge baseline advances per rendered frame while edge consumers run per simulated step, and hero speed is a mode rather than an axis.
status: draft
subsystem: input
generated: { by: copilot/gpt-6.1-sol, at: 2026-10-08T22:22:30Z }
relates_to:
  - /subsystems/recording.md
  - /subsystems/control.md
  - /subsystems/console.md
  - /subsystems/timing.md
  - /subsystems/save.md
  - /subsystems/movement.md
  - /formats/rec.md
  - /decisions/the-harness-meters-input-in-sim-ticks.md
  - /decisions/a-missing-field-is-not-a-value.md
sources:
  - id: research
    resource: ../../plan/INPUT_RESEARCH.md
    title: Input system research, the two funnels and the nine gaps
  - id: sim-plan
    resource: ../../plan/INPUT_SIM_PLAN.md
    title: Input simulation and the throttle-drop class
  - id: funnel
    resource: ../../../LIB386/SYSTEM/INPUT.CPP
    title: INPUT.CPP, the funnel and the latch
  - id: keyboard
    resource: ../../../LIB386/SYSTEM/KEYBOARD.CPP
    title: KEYBOARD.CPP, the poll and its three hooks
  - id: input-cpp
    resource: ../../../SOURCES/INPUT.CPP
    title: INPUT.CPP, the cfg reader and writer and MyGetInput
  - id: bindings
    resource: ../../../SOURCES/INPUT_BINDINGS.CPP
    title: INPUT_BINDINGS.CPP, the retail layout and the combined table
  - id: key-names
    resource: ../../../SOURCES/KEY_NAMES.CPP
    title: KEY_NAMES.CPP, the key names lba2.cfg and the console take
  - id: menu-input
    resource: ../../../SOURCES/MENU_INPUT.CPP
    title: MENU_INPUT.CPP, fixed shared UI directions and their release latch
  - id: joystick
    resource: ../../../SOURCES/JOYSTICK.CPP
    title: JOYSTICK.CPP, the pad's two paths
  - id: deadzone-default
    resource: ../../../SOURCES/JOYSTICK.H
    title: The compiled stick deadzone default
  - id: deadzone-config
    resource: ../../../SOURCES/CONFIG_FILE.CPP
    title: The configurable gamepad deadzone row
  - id: seed
    resource: ../../../SOURCES/LBA2.CFG
    title: The embedded fresh-profile config seed
  - id: analog-deadzone
    resource: ../../../SOURCES/EXTFUNC.CPP
    title: The right-stick analog camera deadzone
  - id: touch
    resource: ../../../SOURCES/TOUCH_INPUT.CPP
    title: TOUCH_INPUT.CPP, the overlay's virtual keys
  - id: perso
    resource: ../../../SOURCES/PERSO.CPP
    title: PERSO.CPP, the edge baseline, the injector and the throttle
  - id: weapon-wheel
    resource: ../../../SOURCES/WEAPON_WHEEL.H
    title: WEAPON_WHEEL.H, the weapon wheel, its keys and the mouse wheel's notches
  - id: input-h
    resource: ../../../SOURCES/INPUT.H
    title: INPUT.H, the action bits
  - id: input-flow
    resource: ../../../LIB386/H/SYSTEM/INPUT_FLOW.H
    title: INPUT_FLOW.H, the three boundaries a press can be lost at
  - id: control-h
    resource: ../../../SOURCES/CONTROL.H
    title: CONTROL.H, the harness's three injectors
  - id: gamemenu
    resource: ../../../SOURCES/GAMEMENU.CPP
    title: GAMEMENU.CPP, the save-name gate and the text-entry note
  - id: movement-doc
    resource: ../../MOVEMENT_FRAMERATE.md
    title: Movement is frame-rate dependent, the animation-driven locomotion
---

Distilled from [docs/plan/INPUT_RESEARCH.md](../../plan/INPUT_RESEARCH.md), which owns the historical device survey and issue clustering, and [docs/plan/INPUT_SIM_PLAN.md](../../plan/INPUT_SIM_PLAN.md), which owns simulator design and measurements. Historical counts in those surveys are not live coverage claims; the contracts below follow the maintained implementation.

# Principles

- **Gameplay is configurable; UI navigation is fixed.** `InitInput` folds `DefKeys` and `GamepadKeys` into the table that `GetInput` resolves to gameplay bits. `MenuInput_Poll` reads fixed arrows/keypad and left stick/D-pad from that same physical snapshot, independently of those tables. Raw `TabKeys`, `Key` and `MyKey` remain necessary for text entry, fixed shortcuts and binding-editor recovery controls.[^bindings][^menu-input][^research]
- **Sampling is level state, once a poll.** `UpdateKeyboardState` clears `TabKeys` and re-reads the whole keyboard, so a press and a release that both land between two polls never existed. `Key` is the lowest scancode held, which makes "the" key among simultaneous presses an artefact of scan order.[^keyboard]
- **The edge baseline is the rendered frame and the edge consumers are the simulated step.** `LastInput = Input` runs once per iteration of `MainLoop`; the hero's press and release edges are read in the object loop, which the fixed-timestep throttle runs only on stepped frames. The two were one thing in 1997 and the port made them different; see [the edge-baseline Quirk](/quirks/the-edge-baseline-is-the-rendered-frame.md) and [the whitelist Decision](/decisions/the-force-step-whitelist-stays.md).[^perso]
- **Speed is a mode, not an axis.** A direction bit selects an animation and the displacement is baked into its keyframes, so nothing downstream could consume a stick's magnitude if the funnel kept it. [Movement](/subsystems/movement.md) owns the mechanism; its consequence for input is [the eight-directions Quirk](/quirks/a-stick-is-eight-directions.md).[^movement-doc]
- **Suppression has one owner and a hundred writers.** `NoRepeatInput` is a single static in a 59-line translation unit and 109 sites arm or clear it; any of them can clear what another set, and nothing records who did. See [the latch Quirk](/quirks/a-held-bit-is-masked-until-it-is-released.md).[^funnel]

# Contracts

| Contract | Statement |
|---|---|
| The poll | `UpdateKeyboardState` pumps events, clears `TabKeys`, reads the platform's physical-key snapshot setting `Key` to the lowest scancode down, then runs three hooks in a fixed order: the touch overlay's `ApplyVirtualKeys`, the harness's `ApplyHarnessKeys`, the recorder's `Record_PollHook`. A replay therefore overwrites what the two injectors wrote, and an injected or replayed key is a real key as far as the binding table is concerned. The flow counters sample before and after the hooks so an injected key does not read as a press the event side lost.[^keyboard] |
| The funnel | `GetInput` rebuilds `Input` from the combined table and applies the latch. `MyGetInput`, the game's wrapper, first has `GetJoys` write the pad's state into the joystick tail of `TabKeys`, then sets `MyKey` to `Key` or, when no keyboard key is down, to the pad's first newly pressed scancode, so "press any key" waits and menu prompts answer a pad; it reserves the console's toggle key from gameplay and isolates all input while the console is open, and arms both latches over it, so what is down as it closes acts only when pressed again.[^input-cpp] |
| 36 slots, 32 bits | `DefKeysDefault95` is the retail layout and the only place the 1997 control scheme is written down: 36 slots of two keys. The low 32 map to `Input` bits; slots 32 to 35, the spells, never reach `Input`, see [the spell-keys Quirk](/quirks/the-spell-keys-bypass-the-bitfield.md).[^bindings] |
| Weapon wheel | Every slot and bit is taken, and the recording's header carries the 36 slots, so the weapon wheel (#369) is no slot. Its keyboard key and its pad button are two settings, `WeaponWheelKey` and `WeaponWheelPad`, scancodes read with `CheckKey`, none by default, and recorded rows. The mouse wheel is no key either, and is in no recording: `WeaponWheel_PollMouse` turns a notch into one poll's press of `K_MOUSE_WHEEL_UP` or `K_MOUSE_WHEEL_DOWN`, two scancodes above the pad's, ahead of the recorder's hook, so a replay has it. Both ways end in the weapon's own bit, set in `Input` just ahead of the main loop's weapon keys.[^weapon-wheel] |
| Handheld pad defaults | `LBA2_GAMEPAD_STICK_LAYOUT`, enabled by the Vita preset and off by default elsewhere, sets forward/backward to left-stick up/down and dodge to Circle. Gameplay bindings remain active between main-loop polls; modal polls select Circle's Return action. A physical Circle held across either context change is masked until release, independently of the action-bit suppression latch. Repeated gameplay polls preserve a held dodge. Keyboard and fixed UI directions do not change. Restoring defaults selects the compiled layout; explicit layered cfg bindings still win on load.[^bindings][^input-cpp] |
| Handheld touch recenter | The backend's `touch_recenter` capability queues front-screen presses across gameplay polling and rendering. Only the next main-loop input poll injects the recenter pulse; ending that poll restores the injected key without dropping pending taps. Modal or console polling and focus loss discard pending taps. Indirect/rear touch, motion and unfocused presses do not queue recentering. The pulse uses a configured Return key before the recording hook and never opens the Android overlay or marks touch as a typing device.[^touch][^input-cpp] |
| The pad's menu buttons | `MyGetMenuInput` is `MyGetInput` for a menu's own loop: `Bindings_SetMenu` makes the fold give the pad's A `I_RETURN` and its B `I_MENUS` in place of what they are bound to, swapped for a Nintendo pad (`MenuInput_EastConfirms`) and the handheld layout. Either held across the change is masked until release. Start raises `I_MENUS` unless a cfg gave it to another action and the pad has another way to the menu. The recorder carries the mode in the binding context and the swap in the UI sample.[^bindings][^input-cpp] |
| Shared UI directions | Menus, save lists, inventory, memo pages, the behaviour selector, holomap and resolution confirmation read `MenuInput_Get`. Fixed controls are arrows/keypad and left stick/D-pad; triggers retain gameplay forward/backward only. UI suppression lasts until release, release waits also see held UI directions, and console isolation hides both active and held UI state without leaking a held direction on close. Inventory and resolution confirmation use `WaitNoMenuInput` to drain only UI directions inside a balanced timer-save bracket, excluding release time from gameplay without waiting for unrelated controls. No UI binding editor, mutable table or config entries exist.[^menu-input][^input-cpp] |
| The pad's two paths | Digital gameplay resolves configurable virtual scancodes; UI navigation reads the fixed left-stick/D-pad scancodes. A stick is quantised to eight directions on its way in. The right-stick camera under `GamepadCameraAnalog` with Auto camera on an exterior bypasses the digital funnel; while it owns the stick, digital right-stick scancodes are unavailable to gameplay bindings.[^joystick] |
| Stick deadzone | `GamepadDeadzone` controls both sticks: digital directions use a radial deadzone and the analog camera uses it per axis. It goes down to 0, and holds as it is only on the main loop's poll: `MyGetInput` and `MyGetMenuInput` tell the pad (`Joystick_SetGameplay`) to use no less than `MENU_DEADZONE`, about 10%, so a stick that rests off its centre moves no cursor and is taken for no binding, and `JoystickFirstPressedScancode` counts no stick or trigger within it on any poll. The floor is applied before `TabKeys`, so a recording carries what the menu was given and one from before the floor replays as it was made. Vita builds default to 13107 (40% of the axis range); other builds retain 8000. The runtime initializer and config row share the compiled default, and the built-in config leaves the key unset. Explicit layered config values still win; directional snap and hysteresis do not change.[^joystick][^deadzone-default][^deadzone-config][^analog-deadzone] |
| The overlay | Fourteen on-screen buttons, each with a hardcoded default scancode; `ApplyVirtualKeys` re-applies them into `TabKeys` after the poll cleared it and leaves `Key` alone. So a button reaches any consumer that reads `Input` or `CheckKey` and no site that tests `Key` or `MyKey`, and nothing in TOUCH_INPUT.CPP reads `DefKeys`, so rebinding the keyboard silently disconnects the overlay. Visibility follows the last device through `LastInputWasTouch`, which the keyboard flag cannot supply because a pad and a finger both leave it zero.[^touch] |
| Text entry | `GetAscii` converts the poll's first held physical ID through the platform keymap and consults no binding; three call sites, the save-name field twice and the cheat codes. The original Windows module drained a character buffer filled by window messages; the port reads the poll. No device but the keyboard writes `Key`, so a pad or touch player never sees the field and is routed by `!LastInputWasKeyboard` to a datetime stem, silently.[^gamemenu] |
| Device facts | `LastInputWasKeyboard` is 1 after a real key-down event and 0 after the mouse, the pad or the overlay. It is in no digest, the save menu gates on it, and the recorder carries it by [its own decision](/decisions/a-missing-field-is-not-a-value.md).[^keyboard] |
| Bindings on disk | Gameplay uses `Input%d_1`, `Input%d_2`, `Gamepad%d` and `Gamepad%d_2` in lba2.cfg. These tables are outside `SETTINGS.H`'s and keep its rule for an install's values a whole layout at a time, the keyboard's with `WinMode` and the pad's on its own. The embedded fresh-profile seed omits layout-dependent forward/backward, Return and dodge bindings so the compiled defaults apply; explicit user or game-data bindings still win. Readers use the layered cfg. A writer persists every slot, including on first exit without an existing file, or none: none while the layer gave the layout, no binding of it has changed and the player's own file has no line of it. A value is a scancode or a key's name and is written as both, `82 ; UP`: the number is what counts and what a build from before the names reads, since such a build takes a bare name for 0 and unbinds the slot. A value that is neither gives the slot's default and a warning.[^key-names] Round trips and loading the real embedded seed are host-tested for desktop and handheld layouts. UI navigation reads and writes no config entries.[^input-cpp][^menu-input][^seed] |
| Three injectors | The harness reaches the poll three ways. `Control_KeyHold` holds a scancode for a span of polls, up to eight at once, and writes `Key` too, so it reaches the raw sites the overlay cannot. The `input` timeline holds action masks metered in simulated ticks, or in rendered frames for `fseq`, by [decision](/decisions/the-harness-meters-input-in-sim-ticks.md). `Control_MouseMove` drives the accumulator the analog camera reads, which no scancode reaches, one move at a time.[^control-h] |
| The recorder | Samples and injects at the poll's tail, carries gameplay binding tables and their digest, records the device flag at the start and on each change, and carries the analog block beside the key table. The binding context also travels with the tables: the controller remapping mode, gameplay/modal selection and physical release latch are installed even on a build with different compiled defaults, then restored on exit. Fixed UI direction samples and console isolation are carried separately because console-held directions are absent from the gameplay key stream. Replay restores the player's gameplay tables and UI release latch on exit; fixed UI directions need no binding metadata. [The .rec Format](/formats/rec.md) owns the lines.[^keyboard][^bindings] |

# Seams

- **The three hooks at the tail of `UpdateKeyboardState`**, weak symbols with an empty default, in the order overlay, harness, recorder.[^keyboard]
- **The combined table**, handed to the funnel by `DefineInputKeys` from `InitInput`; a test that wants the funnel without the real table builds its own, which is how `tests/input_funnel` works.[^bindings]
- **The flow counters** in INPUT_FLOW.H, at the three boundaries a press can be lost: event to polled state, polled state to action bits, rendered frame to simulated step. Each loss is invisible from inside the layer that dropped it, and the counters exist to see it from outside.[^input-flow]
- **The force-step gate** in `MainLoop`, where a frame the throttle would skip is promoted to a step when it carries one of the named one-frame signals.[^perso]
- **The pad parity helper**, `JoystickFirstPressedScancode`, and its stricter sibling `JoystickButtonPressed` for the credits.[^joystick]
- **The keypad legend**, `MenuKey_NumpadToNav` in MENU_KEYNAV.CPP, the one statement of the Num-Lock-off mapping for the screens that compare raw scancodes.[^research]
- **The save menu's gate** on `LastInputWasKeyboard` in `ChoosePlayerName`, and the `TODO(input)` beside it that records why no other device can type.[^gamemenu]

# What it does not tell you

- **Which device pressed, or which key.** `Input` is actions. A pad's Left and a keyboard's Right merge into one word before anything resolves them, and a contradictory pair resolves by code order, which the combo fixtures pin.
- **That a raw-key site is broken.** Before calling one so, check whether the same loop also tests an `Input` bit. `DefKeysDefault95` pairs a keypad twin for six bindings only, the four directions, the action and the return, so for those the keypad works by default and only a player who rebound is exposed.[^research]
- **That a dropped edge happened.** A press on a frame the throttle skipped, outside the whitelist, is silent; the boundary counters are the only instrument, and they are instrumentation rather than a check.
- **That a compiled default overrides an install's config.** The layered config can supply pad bindings even in a fresh user directory. A fixture about pad bindings must pin its cfg rather than assume the compiled defaults are selected.[^input-cpp][^sim-plan]
- **What the original keyboard driver did.** The port's `Key` is the lowest physical ID the platform reports down; the 1997 DOS handler was an interrupt routine writing the same table, and which key it named first is not established here.

[^research]: [docs/plan/INPUT_RESEARCH.md](../../plan/INPUT_RESEARCH.md), "The finding that organises everything else", "Per device", "Gaps this research found that no issue records" and "Reproduce".
[^sim-plan]: [docs/plan/INPUT_SIM_PLAN.md](../../plan/INPUT_SIM_PLAN.md), "Why framestep still gobbles input" and "Phase 0 findings"; the pad-defaults measurement is in [docs/plan/INPUT_PLAN.md](../../plan/INPUT_PLAN.md).
[^funnel]: [LIB386/SYSTEM/INPUT.CPP](../../../LIB386/SYSTEM/INPUT.CPP), `GetInput`, `NoRepeatInput` and `ClearNoRepeatInput`.
[^keyboard]: [LIB386/SYSTEM/KEYBOARD.CPP](../../../LIB386/SYSTEM/KEYBOARD.CPP), `UpdateKeyboardState`, the three weak hooks above it, `GetAscii` and `LastInputWasKeyboard`.
[^input-cpp]: [SOURCES/INPUT.CPP](../../../SOURCES/INPUT.CPP), `MyGetInput`, `WaitNoMenuInput`, `ReadInputConfig` and `WriteInputConfig`.
[^bindings]: [SOURCES/INPUT_BINDINGS.CPP](../../../SOURCES/INPUT_BINDINGS.CPP), `DefKeysDefault95`, `DefKeys`, `GamepadKeys`, `Bindings_SetGameplay`, `Bindings_GetContext`, `Bindings_SetContext` and `InitInput`.
[^key-names]: [SOURCES/KEY_NAMES.CPP](../../../SOURCES/KEY_NAMES.CPP), `KeyNames_ParseValue` and `KeyNames_FormatValue`; [SOURCES/INPUT.CPP](../../../SOURCES/INPUT.CPP), `ReadConfigKey`, for the default and the warning.
[^menu-input]: [SOURCES/MENU_INPUT.CPP](../../../SOURCES/MENU_INPUT.CPP), `MenuInput_Poll`, `MenuInput_Get`, `MenuInput_Held`, `MenuInput_Suppress`, `MenuInput_Suppressed` and `MenuInput_Reset`.
[^joystick]: [SOURCES/JOYSTICK.CPP](../../../SOURCES/JOYSTICK.CPP), `ApplyStickDirection`, `UpdateJoystick`, `Joystick_SetGameplay`, `MENU_DEADZONE`, `JoystickFirstPressedScancode` and `JoystickButtonPressed`.
[^deadzone-default]: [SOURCES/JOYSTICK.H](../../../SOURCES/JOYSTICK.H), `LBA2_GAMEPAD_DEADZONE_DEFAULT`; [SOURCES/CMakeLists.txt](../../../SOURCES/CMakeLists.txt) selects the Vita value.
[^deadzone-config]: [SOURCES/CONFIG_FILE.CPP](../../../SOURCES/CONFIG_FILE.CPP), `GamepadSettings`; [SOURCES/LBA2.CFG](../../../SOURCES/LBA2.CFG) leaves the key unset.
[^seed]: [SOURCES/LBA2.CFG](../../../SOURCES/LBA2.CFG), the built-in config seed.
[^analog-deadzone]: [SOURCES/EXTFUNC.CPP](../../../SOURCES/EXTFUNC.CPP), `StickAxisToCamStep`.
[^touch]: [SOURCES/TOUCH_INPUT.CPP](../../../SOURCES/TOUCH_INPUT.CPP), the button table, `TouchInput_SetGameplay`, `TouchInput_EndGameplayPoll`, `TouchOverlay_HandleEvent` and `ApplyVirtualKeys`; `LastInputWasTouch` is set there.
[^perso]: [SOURCES/PERSO.CPP](../../../SOURCES/PERSO.CPP), `MainLoop`: the `LastInput` assignment before `MyGetInput`, the `Control_InputCurrentMask` block, and the `Timer_ForceStepIfPending` call with its comment.
[^input-h]: [SOURCES/INPUT.H](../../../SOURCES/INPUT.H), the `I_` bits, `I_JOY`, `I_FIRE` and `I_ACTION_EDGE`.
[^weapon-wheel]: [SOURCES/WEAPON_WHEEL.H](../../../SOURCES/WEAPON_WHEEL.H), the file comment; [SOURCES/COMPORTE.CPP](../../../SOURCES/COMPORTE.CPP), `MenuWeaponWheel` and `TurnWeaponWheel`.
[^input-flow]: [LIB386/H/SYSTEM/INPUT_FLOW.H](../../../LIB386/H/SYSTEM/INPUT_FLOW.H), the file comment.
[^control-h]: [SOURCES/CONTROL.H](../../../SOURCES/CONTROL.H), `Control_KeyHold`, `Control_InputSchedule`, `Control_InputScheduleFrame` and `Control_MouseMove` with their comments.
[^gamemenu]: [SOURCES/GAMEMENU.CPP](../../../SOURCES/GAMEMENU.CPP), the `TODO(input)` above `InputPlayerName` and the `LastInputWasKeyboard` test in `ChoosePlayerName`.
[^movement-doc]: [docs/MOVEMENT_FRAMERATE.md](../../MOVEMENT_FRAMERATE.md), "The short version".
