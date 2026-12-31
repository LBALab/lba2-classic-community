# Game menu and settings: plan

How the Options menu gets sorted by category
([Discussion #782](https://github.com/LBALab/lba2-classic-community/discussions/782)), how
presets reach players (#838), how `lba2.cfg` becomes a file players can read, and how a new
menu comes in beside today's, behind a switch, without closing off a menu that uses the
room a larger screen gives. The new menu is new files beside a frozen `GAMEMENU.CPP`, which
takes the place of the split in [REFACTOR_ROADMAP.md](REFACTOR_ROADMAP.md) §3. Status: proposed.

It builds on [PRINCIPLES.md](../PRINCIPLES.md) and the rings in
[ARCHITECTURE.md](../ARCHITECTURE.md#the-rings-and-the-core). The words it uses (Original,
Improved, Custom, Shell, Experimental, ring, preset) are defined in
[GLOSSARY.md](../GLOSSARY.md#project-and-settings), which also keeps the menu's two words apart:
options are the place (Options, Advanced options, More options), settings the values chosen
there (Reset settings). The menu and the config file are shell: they show and
set settings, and never change the game's rules.

## Where it stands

- [SOURCES/GAMEMENU.CPP](../../SOURCES/GAMEMENU.CPP) is 5,597 lines, the original file that has
  grown most since the 1997 import (REFACTOR_ROADMAP, "Growth since the 1997 import"). Mouse,
  labels and fixed UI navigation are already in their own files (`GAMEMENU_MOUSE.CPP`,
  `MENU_LABELS.TSV`, `MENU_KEYNAV.CPP`, `MENU_INPUT.CPP`).
- A page is a `U16` array, `[selected, count, y centre, dial, (type, text id)...]`, the format
  both games share ([LBA1_PORT_PLAN.md](LBA1_PORT_PLAN.md) §5). Each page has its own
  `Gere*Menu` loop with a `switch` on the text id.
- Those handlers write the globals directly (`FollowCamera ^= 1` in `GereCameraMenu`), which is
  why Vsync needs a hand-written `ConfigFile_MarkVSyncSetThisRun()` to be saved. Only the new
  menu's pages write through `Settings_Apply`: More options (M1), Fix retail bugs among its
  rows and on Advanced and reset (M2), Sound (M2) and the cameras on Controls and camera (M2). Language and interface (M2)
  steps its rows through the same game calls today's Choose language and Display text rows use,
  and Display and graphics (M2) the calls today's Display rows use.
- Five rows have no settings-table row to go through. Texts, Voices and Display text set
  `Language`, `LanguageCD` and `FlagDisplayText`, which `lba2.cfg` spells as words where a row
  holds a number; Resolution and the two binding screens have writers of their own. Voices
  offers only the languages the copy has voices for, then None (`StepVoiceLanguage` in
  [SOURCES/MESSAGE.CPP](../../SOURCES/MESSAGE.CPP)), in both menus. Of the 212
  keys in a fresh `lba2.cfg`, 70 come from the seven settings tables and 144 are bindings.
- `ui menu-*` captures the Options, Advanced and Camera pages. Volume, Language, Display,
  Resolution and Controller have no capture. The new menu's hub and pages are captured through
  `ui menu-options` with keys armed before it.
- Advanced options is full at 8 rows, all a page holds at 640x480 (#738). PR #849 made room for
  the interior camera by turning the Auto camera row into a Camera page.
- Every settings-table row says its value from before, `SETTING_BEFORE(v)`, or that it has
  none, `SETTING_BEFORE_NONE` (`scripts/ci/check-settings-before.py`). The menu's `kFields`
  gives every `lba2.cfg` key its ring, role, feature, category and release
  (`scripts/ci/check-settings-fields.py`). More options tags its rows from the ring (M3);
  nothing reads the rest yet but the checks.
- `lba2.cfg` is written whole at exit and when the resolution changes; the console's `vsync`,
  `fixedtimestep` and `distrib` write their own keys. A crash, or a phone or handheld that kills
  the app, loses every other change made in that session.
- The publisher logo (Activision, EA or Virgin) is shown before the Adeline logo when the
  install's config declares a `Version`, and not when it declares none
  ([VERSIONS.md](../VERSIONS.md)). `ShowDistribLogo` overrides that either way; it is read, never
  written, and only the console's `distrib logo` sets it.
- The 1997 Options menu is one flat page of 8 rows (333929a `SOURCES/GAMEMENU.CPP`,
  `GameOptionMenu`): return, volume, reverse stereo, detail level, scenario cameras, keyboard
  config, video size, display text.

## The prototype

A playable prototype,
[lba2-menu-prototype](https://github.com/noctonca/lba2-menu-prototype),
draws the new menu this plan describes with the game's own data: the hub and the category
pages, the presets with Undo preset, Reset settings and Undo reset,
Keys and buttons, More options, in both layouts, with keys, a pad, a mouse and touch. It builds
lba2cc's `LIB386` from a submodule, copies the few game-layer drawing helpers it needs, and holds
its settings in memory: nothing writes `lba2.cfg`. The maintainer (on an Xbox too) and EPmager
have played it, and its rows, words and layout changed with what they found.

The prototype is this plan's reference for how the menu looks and behaves: which rows each page
has and in what order, their labels and help, the layouts, the legend, the scroll bar, the key
chips, the questions, the pointer. This plan does not restate them. A PR that carries prototype
code into lba2cc names the prototype commit it was checked against. Where to read it:

- its tables in `src/menu_pages.cpp` (the Options pages, and its game menu, Load game and Save
  game), `src/bindings.cpp` (Keys and buttons) and `src/more_options.cpp` (More options);
- its README's "Where the menu's code is", for which file holds what and which file here each
  goes to;
- `docs/UX.md`, the layout and wording rules and why, each one the self test checks marked with
  the check's name;
- the README, for each page as a player meets it, and for the testing tools;
- `lba2menu --selftest` and `tools/sweep.py`, which check those rules on every page at seven
  screen sizes, and `tools/baseline.py`, which records a run state by state
  and picture by picture so a change meant to move code can show it moved nothing.

Its game menu's title is the product's name: the gold LBA 2 logo from the 1997 intro, with a
lower-case cc of this project's own under the 2, so the mark reads LBA, 2, cc. It is drawn in
code at the screen's resolution from an outline traced from the intro (`video.hqr` entry 16,
the European release) and a cc drawn by rule, and builds in as the intro builds it; in play the
game menu has it smaller and still (decided 2026-11-17 and 2026-11-18). With the game font the
prototype falls back to the name in one line of text. lba2cc has the logo as its game menu title,
with 2.21's permission (open question 13).

Its code is to be carried into lba2cc, the whole menu (decided 2026-11-11);
[Order of work](#order-of-work) says which part goes where, and
[One copy, and a bench to try it on](#one-copy-and-a-bench-to-try-it-on) what the prototype is
for a part that has moved. The game menu, Load game and Save
game come as pages of this menu too (decided 2026-11-18): the page model is for the whole menu
system in time, not the Options pages alone. Order of work carries More options first, inside
today's menu, then the Options pages, and those three before the Menu system row (open question
14).

### Where lba2cc departs from it

The prototype tries things this plan has not taken, and stands in for lba2cc where it has no
engine. lba2cc does not carry these over:

- **Presets set the look.** The prototype's presets also set the background, the font, the
  Outdoors and Indoors cameras and the screen (Original 640x480, Improved the native size), and
  Undo preset, Reset settings and Undo reset put the screen back. Here a preset sets how the
  game plays and leaves the player's screen alone ([What a preset leaves
  alone](#what-a-preset-leaves-alone)), and a fresh install keeps the Auto camera off until it moves
  on by default (#839).
- **Image** on Display and graphics: lba2cc has today's three rendering rows, Texture filter,
  Dithered shading and Scaling, in its place (open question 2). The prototype's Image sets its
  own background's scale, which lba2cc does not draw.
- **Rows that stand in for work not done here.** Invert camera and Camera speed, where lba2cc has
  a pair of rows for each device (open question 3), Button names for the prompts #371 adds, the Console
  row's version for lba2cc's own.
- **Its own machinery.** Its window, input and clock (lba2cc has its own), its copies of the
  game's drawing helpers (lba2cc has the originals), its settings held in memory, its game and
  saves, which are stand-ins (`src/fake_game.cpp`; the game menu, Load game and Save game
  pages it draws over them do come here, over the game's own), its switches
  for testing (screen sizes, the pad's names, help shown whole, the key list overlay), and the
  "original" page that stands for today's lba2cc Options in its captures.

## What the principles ask

1. **A preset is values, never a menu** (principle 1). Choosing Original sets every setting a
   preset sets to its value from before. A row hidden from view is not a setting switched off:
   whatever reads the setting checks it. One menu for every preset also keeps a config
   reproducible without its menu state (EPmager on #838).
2. **Shell offers choices, More options holds the tuning** (principle 7). The Auto camera,
   in Shell, is one or two rows; its tuning values are on the More options page. The same for the
   graphics filters.
3. **Promise only what you test** (principle 7). The Improved preset is the defaults, so what it
   promises is what a fresh install plays. A setting goes on by default only with the evidence
   [moving inward](../ARCHITECTURE.md#moving-inward) asks for, and the Shell settings are also
   tested all on at once.
4. **Every row is one more to test** (principle 6). A page opens when it has rows to hold:
   Gameplay opens with its second row, and until then Fix retail bugs is listed in More options
   and, in the new menu, on Advanced and reset.
5. **The original stays reachable** (principle 1). The 1997 menu code stays as the reference, and
   today's menu stays one row away now that the new one is the default
   ([Today's menu and the new menu](#todays-menu-and-the-new-menu)).

## Today's menu and the new menu

The menu this plan builds came in beside today's menu, behind a switch (decided 2026-12-01),
so it could land a part at a time without changing what anyone plays. Since 2026-12-31 it is the
default, with Twinsun behind it and Zilla Slab Bold for its letters, and today's menu is the
choice. The switch is
`menu_system`, Original (today's menu) or lba2cc (the new one), named for what each is rather
than for which came last (decided 2026-12-01; Original and lba2cc since M1, so a menu's name is
not a preset's). In `lba2.cfg` it is `MenuSystem`, 0 or 1.

- **Today's menu** is the menu as lba2cc has it now: the 1997 pages and the port's Display,
  Advanced options and Camera pages. It is frozen: it gained one row, Menu system, the last on
  Options (below; open question 19), and no scroll bar, and its pages change only for bug fixes, so its captures
  rarely move. M1 changed one row: More options took Fix retail bugs' place as the last row of
  Advanced options, which stays at 8, and Fix retail bugs is listed in More options. Options
  uses 7 of the 8 rows a page holds at 640x480 (Return included), Display 7. The
  settings work may change what its handlers call underneath (writing through the settings
  tables, `lba2.cfg` written on leaving Options), held to main by
  [Testing](#testing-against-the-original), point 1. A setting added from now on has a
  row in the new menu only, besides the console and `lba2.cfg`; it lands off by default, so a
  player who goes back to today's menu misses nothing they did not choose.
- **The new menu** is the prototype's, carried over: pages as data, reading the settings
  tables.
- **The seam is the settings.** Both menus read and write the same settings, today's through
  its handlers and the new one through `Settings_Apply`, and neither knows the other. Which
  menu is up is one setting, and it is not a preset: switching menus changes no value, and a
  preset never switches the menu (principle 1 above).
- **The door is one test where the game opens a menu.** `OptionsMenu` asks `menu_system` first
  and, on lba2cc, hands over to the new menu, which leaves the screen, the mouse and the
  caller's state as `OptionsMenu` does; both of today's ways in (the game menu's Options row
  and the Menus key in play) and the `ui` captures go through it. When the game menu, Load
  game and Save game have pages of the new menu, `MainGameMenu` and the save screens get the
  same test. Today's menu stays whole behind it, never removed.
- **More options comes first, inside today's menu** (decided 2026-12-01). It is the part of
  the prototype useful on the day it lands: every tuning and experimental setting, reachable
  with a pad on every platform, with its help. It is the last row of today's Advanced options
  page, in Fix retail bugs' place, and opens the new menu's More options page and comes back to
  Advanced options, so the page model runs in play from its first step, on a page that is new
  rather than a second copy of one that works. Fix retail bugs and its fixes are rows of More
  options, under their own group, so the page had room without a ninth row (decided
  2026-12-02). `menu_system` on lba2cc opens the new menu's
  Options, which lists the pages that have come over (M2, a page at a time).
- **The way in moves inward as a setting does.** First Experimental: the console, `lba2.cfg`,
  and its row on More options, in the Graphics group (M3), so a tester with only a pad could reach it; until
  the whole menu was across, that was enough (decided 2026-12-01). Then an option, where it is now: a Menu system
  row in today's menu, on Options (open question 19), and the same row in the new
  menu, on Language and interface, once every page a player can reach has a page in the new menu; a new Options that
  hands back to today's game menu and save screens would read as two menus stitched together,
  not as one.
  Then the default, with today's menu one row away: once the whole menu is across, lba2cc is
  the menu system and Original stays as a choice, not the default (decided 2026-12-04). That
  step is taken (the maintainer's decision, 2026-12-31), with the Background on Twinsun and the
  Font on Zilla Slab Bold. The three settings moved to Shell with it, without the release there
  that [moving inward](../ARCHITECTURE.md#moving-inward) asks for: no release has had them, so
  no player's stored value changes meaning, and no preset or recording carries them.
- **The Menu system row says what is behind it.** Once What's new is in (M5) it carries its dot
  (open question 16),
  and it reads changed when the player has changed a setting only the new menu has a row for,
  so a value set there is never out of sight.

## Presets

Two presets set values, and the one the player chose is stored in `lba2.cfg` as the base their
own values sit on. The preset row names that base ("Preset: Improved") and marks it changed when
the player's own values differ from it ("Preset: Improved, changed"): computed, never chosen.

| Preset | Sets |
|---|---|
| **Original** | Every switch the port added at its value from before, and Fix retail bugs on No: the 1997 CD release's rules. The publisher logo as the release declares it. |
| **Improved** | Every switch at its default: what a fresh install gets. Retail fixes on, no publisher logo, and a port feature on once it has moved on by default. |

The question a player answers is the original's rules or the port's. A switch reaches Shell on the
evidence [moving inward](../ARCHITECTURE.md#moving-inward) asks for, and Improved in a later step,
by going on by default (decided 2026-12-22; until then the two were one step). There
is no third preset between the two; a Shell switch that is still off, or an Experimental setting,
is turned on by its row.

Today the two differ in Fix retail bugs alone: every switch the port added is off by default,
which is its value from before. The Auto camera is in Shell and still off (#839 tracks what is
left before it goes on). The views HD needs are on by default but are the player's screen, which no preset
sets. The publisher logo will be the second difference.

Improved is the preset a fresh install plays, and nobody is asked to choose (decided 2026-11-16).
A player who wants the original's rules sets Original in Options.

**The publisher logo** (decided 2026-11-16) becomes a setting the presets set. Activision, EA and
Virgin no longer distribute the game, so their logo before the Adeline logo is part of the
original's presentation, not the port's: off by default, so Improved shows none, and its value
from before is today's rule, the logo the install's `Version` declares, so Original shows it as
1997 did. That makes `ShowDistribLogo` a setting like the others, written when the player
changes it: its values are Off and As the release says, never the resolved yes or no, so a
profile pointed at another game folder still follows that folder's declaration. Its row is on
More options. The demo's bumper is the demo's own presentation and stays as it is.

A preset sets switches, never tuning values: every preset leaves tuning at its default (what
choosing one does to tuning a player has changed is open question 15). A
camera tuning row's value from before is the Auto camera before that behaviour, the start the
camera fixtures measure from
([Decision](../knowledge/decisions/a-camera-setting-names-its-value-from-before.md)), not
anything the 1997 game did. Seven of them differ from their default (`cam_ease_ms` is 300 by
default and 0 before, `cam_shot_blend_ms` 600 and 0, among others), so an Original that applied them
would give a player who then turns the Auto camera on its earliest version, with cuts and no easing.

The Original preset is the original's rules on the player's screen. The lightning spell and some life
scripts read which actors were drawn, so a larger screen can change who the spell strikes
([quirk](../knowledge/quirks/the-game-counts-what-is-on-screen.md)); the 1997 game as it played
is Original at 640x480.

### What a preset leaves alone

A preset sets how the game plays, not the player's screen, hands or ears. These are the player's
settings, and no preset changes them:

- every setting the 1997 game already had: volumes, reverse stereo, detail level, languages,
  display text, movie camera, video size;
- the screen: resolution, fullscreen, Vsync, the renderer, the filters (#835), the exterior and
  interior views and the UI scale;
- the fixed timestep (`FixedTimestep`), which keeps movement the same at any frame rate. It is
  part of the core and has no value from before: 0, the 1997 clock, runs the simulation once per
  frame, so on a 144 Hz screen the game would play fast;
- how the mouse and pad feel: sensitivity, invert, deadzone, mouse confine, menu mouse;
- the keyboard and gamepad bindings.

Without this, choosing Original would turn a player's texture filtering off, choosing Improved would
put it back to its default, and both would read changed a minute later.

### The chosen preset is the base

`lba2.cfg` holds the chosen preset (`Preset: Improved`) and, for a setting a preset sets, a value
only where the player's own differs from it. At read time the chosen preset's value takes the
place of the row's default: for a switch, Original gives the value from before and Improved the
default. The chain [PORTABILITY_PLAN.md](PORTABILITY_PLAN.md) reads becomes
compiled defaults, game-data config, chosen preset, the profile's own values, flags. The preset
covers only the settings presets set, so an install's config still sets the player's settings.

Storing the preset is what keeps each one true when a default moves or a setting moves inward:

- An Original player's file names no value equal to Original's. When the Auto camera one day moves
  on by default, they keep Original's value, because their base is Original, not the default.
- An Improved player follows the defaults as they move: a setting that goes on by default later
  reaches them without choosing Improved again, which is what
  [The config file](#the-config-file) wants for every setting a player's file does not name.
  A file from before keeps every value it holds, so it follows Improved only in the settings
  added after it was written ([What an update may change](#what-an-update-may-change)).

Computed from the values alone, one preset fails. A file that leaves out values equal to the
default takes Original players along when a default moves; a file that writes every value keeps
Improved players where they were.

The cost is that the same file gives different values in different builds when a preset's values
change, which EPmager asked to avoid on #838. A recording carries every value, so a run stays
reproducible, and on Original every build gives the original's rules, which is what a runner wants
checked. A player who wants a setup frozen across builds names its values. The base needs the
writer to leave out a value equal to it, so it is one Decision with point 2 of
[The config file](#the-config-file).

### Choosing, undoing and resetting

The prototype shows the pages and their words; these are the rules under them.

- Choosing a preset asks for confirmation, then keeps the preset it replaces and the player's
  values as a settings backup, which Undo preset restores: the preset, the player's values
  for the settings a preset sets, and the tuning values, not the whole file, so a volume or a
  resolution changed since stays. The backup is taken after the values in memory are written,
  since `lba2.cfg` is otherwise written only when the player leaves Options. A preset is never
  applied by cycling a row: one press past a changed preset would overwrite a player's setup
  with no way back.
- Applying a preset takes out the player's own values for every setting a preset sets and puts
  the tuning values back to their defaults (the backup keeps both; open question 15). Changing a
  setting a preset sets, tuning included, marks the preset changed; changing a player's setting
  does not.
- Changed is computed: the chosen preset is stored, changed is not, and no player chooses it. A
  file with no `Preset` key is on Improved, so a player who brings an edited `lba2.cfg` sees "Improved,
  changed" where the file sets a value Improved does not, which answers EPmager's question
  on #838. While the preset reads changed, the help names the settings that differ from
  the chosen preset, Experimental ones included, so a value set from the console or a downloaded
  file can be found.
- The Fix retail bugs row stays as it is, and works differently: its Custom is a stored value the
  player cycles to, and each fix keeps its own setting under Yes and No
  ([SOURCES/RETAILFIX.H](../../SOURCES/RETAILFIX.H), `RetailFix_NextMenuValue`), so cycling it
  loses nothing. A preset sets this row and never the fixes under it, which keeps the promise
  that Yes and No never overwrite them; comparing values with a preset leaves the fixes out too,
  since under Yes or No they change nothing.
- **A fresh install opens on the game menu** (decided 2026-11-16, done), after the logos, the
  Adeline logo included, as any other start has them: New game, Options, Quit. The 1997 game went
  straight into the intro and a new game, so a new player played before they could set anything.
  New game still plays the
  intro (`Introduction` in [SOURCES/GAMEMENU.CPP](../../SOURCES/GAMEMENU.CPP)), so nothing is
  lost. No question is asked on first launch: Improved is what a fresh install plays, and the
  preset page is in Options. A run under automation (`Control_IsActive`: `--load`, `--exec`,
  `--tick`) skips the logos ([SOURCES/PERSO.CPP](../../SOURCES/PERSO.CPP)) and goes where it is
  told, as today.
- **More options is always offered**, a row on Advanced and reset; no switch shows or hides it
  (decided 2026-11-03). Its help warns instead, and only its Experimental-ring rows carry the
  experimental tag (see [Long lists](#long-lists)).
- **Reset settings** puts every setting except the languages back to a fresh install, the preset
  to Improved and the player's settings and bindings included, after a confirmation step and with
  a settings backup kept first, which **Undo reset** restores. That is what makes it more than
  choosing Improved. The binding pages have their own reset. A fresh install's value is not always
  the compiled default: an install's own `lba2.cfg` is a layer under the profile's, and it can
  name the player's settings (the demo's names the volumes, the detail level, scenario cameras,
  video size and all 72 keyboard bindings). So Reset takes keys out of the profile's file rather
  than writing defaults over that layer, which needs the writer to leave a key out
  ([The config file](#the-config-file), point 2).

For this every setting has fields of the menu's own (S2): the **ring** (none for a 1997 setting,
a retail fix or the core's own, Shell or Experimental), from which More options tags its
experimental rows and the Shell fixture picks its settings; the **role**, which says what the
presets do with it: a **player's setting** no preset sets, a **switch** Original sets to its value
from before, a **tuning value** the presets put back to its default; the **feature** it belongs
to, which it is never further in than; whether it **changes play**, which needs it recorded; the
**category**, which the menu and the config file both group by; and **since**, the release it
came in (open question 16). A setting moves inward by changing its ring field in the PR that
brings the evidence ([ARCHITECTURE.md, Moving inward](../ARCHITECTURE.md#moving-inward)). A tuning row
needs two more for the More options page: a **step** for Left and Right (`cam_ease_ms` moves by
50, the stick deadzone by 500), and **value names** for a choice (`mouse_confine` 0, 1 and 2 read
Never, Fullscreen and Always).

These fields live in a table of the menu's own, keyed by the `lba2.cfg` key, not in `T_SETTING`.
The build is C++98, so a settings row is a positional initializer, already up to 17 fields, and a
row that gave its category would have to spell out every field before it. The menu's fields can
change with the menu; the row's are the contract the engine, the console and recordings read. A
check holds the two tables to one entry per key, and a setting with a row on a category page to
that page's category (`scripts/ci/check-settings-fields.py`): the page tables and the category field both say where a setting belongs, and the
config file follows the field. Texts, Voices and Display text get settings rows, with a list of
value names so `lba2.cfg` keeps spelling them as words; Resolution and the bindings stay kinds of
their own.

## Order of work

The new menu first, how settings are stored later (decided 2026-12-01). Changing what
`lba2.cfg` holds touches every player's setup, and the new menu needs none of it to land and be
offered: its first steps read and write today's settings through `Settings_Apply` and leave the
file as it is. Each step is a PR of its own. What a player sees changes in two places only, the
More options row in M1, on Advanced options, and the Menu system row at the end, besides the
fresh install's start below: otherwise, with the switch on Original, today's menu matches main's captures
([Testing](#testing-against-the-original), point 1). Each PR brings [Where it
stands](#where-it-stands) up to date, and an open question is closed by the PR that decides it.

**The new menu**, behind its switch (Experimental: the console, `lba2.cfg` and More options):

- **M1, the page model, with More options as its first page** (decided 2026-12-01): the
  stack, [the mode](#one-mode), the loop, the row kinds' handlers, the draw record and the
  walks ([Testing](#testing-against-the-original), points 5 and 6), drawing as the prototype
  draws. Its first table is More options, made from the settings tables and grouped by the
  table that declares each row, as the prototype groups it; a row on today's Advanced options
  page, in place of Fix retail bugs, opens it ([Today's menu and the new menu](#todays-menu-and-the-new-menu)). It is the first
  file carried ([One copy, and a bench to try it on](#one-copy-and-a-bench-to-try-it-on)), and
  so the test of the doors. Before it moves, the prototype cuts More options' door: its values,
  steps and value names leave `more_options.cpp` for the settings door
  ([What the menu asks of the game](#what-the-menu-asks-of-the-game)), shown unchanged by
  `tools/baseline.py`. It saves as today's menu does, at exit and on a resolution change, so
  `lba2.cfg` is written as it is today. The `menu_system` switch and the door in `OptionsMenu`
  come with it. Done in M1: the carried files are `OPTIONS_MENU.CPP`, `OPTIONS_DRAW.CPP` and
  `OPTIONS_MORE.CPP` with the headers they include, byte for byte as the prototype has them
  (`src/OPTIONS`) at commit 0ae957c, which formats them by lba2cc's `.clang-format`. Its key walks run in the game
  ([tests/automation/test_menu_more_options.sh](../../tests/automation/test_menu_more_options.sh));
  the layout rules ran only in the prototype's self test until they moved into the engine
  (point 5 of [Testing](#testing-against-the-original)).
- **M2, the hub and the category pages (#782)**, new labels in six languages, the windowed
  lists with a scroll bar (#738). PR #835's filter rows land here by agreement with its
  author. A check fails a label that uses a reserved word (GLOSSARY) against its rule
  ([tests/menu_labels/test_label_words.cpp](../../tests/menu_labels/test_label_words.cpp)).
  Texts, Voices and Display text answer through the settings door from the game's own globals,
  as Resolution will, until S3 gives them settings rows.
  M2 lands a page at a time, each playable with `menu_system` on lba2cc (decided 2026-12-04).
  First the hub, with Sound and with Advanced and reset holding only More options, so More
  options can still be reached; its walks run in the game
  ([tests/automation/test_menu_hub_sound.sh](../../tests/automation/test_menu_hub_sound.sh)).
  The tables are the prototype's row for row, held in lba2cc's `OPTIONS_PAGES.CPP` until every
  page is across, when the two become the one shared file the step that makes them the same
  thing asks for ([One copy, and a bench to try it on](#one-copy-and-a-bench-to-try-it-on)).
  The Voices volume is there only when the data has speech, as on today's Sound page; the
  prototype's table does not ask yet. Then Language and interface, the hub's first row, with
  Text, Voices and Subtitles answered by the settings door from the game's own globals
  ([tests/automation/test_menu_language.sh](../../tests/automation/test_menu_language.sh)).
  Voices is there when the copy has voices in any language. The loop's asserts came with it:
  each says a problem in the trace where a release build drops it, and
  [tests/menu_guards](../../tests/menu_guards/test_menu_guards.cpp) forces each.
  Then Display and graphics, below Language and interface: Resolution, Renderer (More options'
  Graphics row, in a build with GPU renderers), Fullscreen, Vsync and today's three rendering
  rows, each stepped through the call today's Display row makes
  ([tests/automation/test_menu_display.sh](../../tests/automation/test_menu_display.sh)).
  Resolution steps in place, as the prototype's does: Left and Right switch the screen with
  the page open. Fullscreen is there where a window is possible, and the rendering rows while
  the software renderer draws (open question 20). Frame rate, under Vsync, is the console's `fps`,
  off at every start.
  Then Controls and camera, below Sound: Keys and buttons (M6), and the Outdoors, Indoors and Movie cameras, today's Camera page
  and Advanced options' Movie camera row
  ([tests/automation/test_menu_controls.sh](../../tests/automation/test_menu_controls.sh)).
  Below them Invert mouse, Mouse speed, Invert stick and Stick speed (open question 3), dimmed
  without the Auto camera, and the stick's without a gamepad.
  Button names waits for the prompts it names (decided 2026-12-05).
  Then Fix retail bugs, Advanced and reset's first row: More options' `fix_retail`, with its
  label and today's words for its values, stepping as today's row did (Yes, No, and Custom while
  a fix is off its default), and still the first row of More options' group of the same name
  ([tests/automation/test_menu_advanced.sh](../../tests/automation/test_menu_advanced.sh)).
  The prototype's row had a label of its own with the same English, which the label check
  refuses; the prototype now takes the group's label and these words.
  Then Console, the page's last row (#679): Enter opens lba2cc's own console through the host
  door (`Host_OpenConsole`), the full console after a key or touch, read-only after a pad
  button, and its value is the version, the commit's first 7 after it between releases. A pad
  button closes either console, any key or button the read-only one, and the menu takes no
  press from what closed it
  ([tests/automation/test_menu_console.sh](../../tests/automation/test_menu_console.sh)).
  Reset settings with its undo (M4) is still to come.
  The windowed lists came over with M1's files: a page longer than the screen shows the rows
  that fit with a scroll bar, the window follows the cursor and the wrap, and the wheel and the
  bar move it. At 640x480 Display and graphics shows 4 of its 8 rows, and the hub 4 of its 5.
  The game checks it with `menutrace`'s view lines and a `wheel` console command
  ([tests/automation/test_menu_scroll.sh](../../tests/automation/test_menu_scroll.sh)), and a press
  or a drag on the bar with `menu_selftest pointer`. The save list gets
  its window with the game's own pages, and #738 stays open until the new menu replaces today's.
- **S2, every setting's fields**, which store nothing: they live in a table of the menu's own,
  `kFields` in [SOURCES/OPTIONS/OPTIONS_SETTINGS.CPP](../../SOURCES/OPTIONS/OPTIONS_SETTINGS.CPP),
  and the values from before on the settings rows feed only the console and the fixtures. Every
  `lba2.cfg` key has its ring, role, feature, whether it changes play, category and `since`
  (open question 16), and `scripts/ci/check-settings-fields.py` holds the table to the settings
  rows and the pages in CI. Every settings row says its value from before or that it has none
  (#846), so `settings_before` with no prefix is the original's settings: it leaves the core's
  own alone (the fixed timestep, the mouse confine), and sets the Auto camera off through its
  `FollowCamera` row, which `settings_before cam_` does not reach. Before it, on main, a `ui` capture for each page
  that has none, and a check that selects each row once and compares the `lba2.cfg` it writes
  with main's: a capture shows a page, not what its rows write. Both are in for the new menu,
  on the software renderer
  ([tests/automation/test_menu_baseline.sh](../../tests/automation/test_menu_baseline.sh)):
  the hub and its six pages have goldens, and each row stepped Right and Left once has its set
  lines and changed `lba2.cfg` keys kept. S2 does not touch today's pages.
- **M3, More options tagged** (after S2): its Experimental-ring rows carry the experimental
  tag, on the group's head when it is every row's (see [Long lists](#long-lists)). The tag is
  read from `kFields`' ring; no row is marked by hand. `menu_system` is listed with them, in the
  Graphics group its settings table makes, so a tester with only a pad can try the new menu
  as its pages land (decided 2026-12-01). It left the page when the Menu system row came. More options lists every settings row with a console name but the ones
  today's pages hold (the volumes, the filters, reverse stereo, the Auto camera and interior
  camera switches) and `menu_mouse`. A row's help that does not fit its two lines is traced as a
  problem, which fails
  [tests/automation/test_menu_more_options.sh](../../tests/automation/test_menu_more_options.sh).
- **The game menu, Load game and Save game as pages**, a PR each and in that order, Save game
  last because it writes files (decided 2026-12-22). The new menu takes the player's choice and
  hands it back as `DoGameMenu` does, by the row's text number, and `MainGameMenu` carries it out:
  starting, loading and resuming keep one path whichever menu is up, and today's menu stays whole.
  The door is in `MainGameMenu` and play's Load key, then play's Save key (`PERSO.CPP`).
  - **The game menu**: done. Its rows are the ones `BuildGameMainMenu` gives today's, with the
    current save's picture and the product's name in the game font. Options is a page of the same
    menu. New game asks when `current.lba` or the autosave is newer than every named
    save, by the files' times, so it holds after a restart, and over a game that cannot be saved
    just now. Left alone for a minute it plays the attract reel, and it
    takes the cheat codes, as today's does
    ([tests/automation/test_menu_game_menu.sh](../../tests/automation/test_menu_game_menu.sh)).
  - **Load game**: done, from the game menu and by play's Load key. The list is made from the
    folder ([SOURCES/SAVELIST.CPP](../../SOURCES/SAVELIST.CPP)), with no limit of its own (the prototype's holds
    32 saves), each row holding its file, since two files can hold the same name; pictures,
    AUTOSAVE last, delete with its question; Page Up, Page Down, Home and End as today's list has.
    It opens on the save the game in play came from, else on its last row, as the prototype's does.
    A long automatic name is shown without its dash and seconds, unless the save beside it would
    then read the same, and the save's own name is left as it is (decided 2026-12-22; #737 may do
    more). A save that cannot be loaded is refused, and the strip says so
    ([tests/automation/test_menu_load_game.sh](../../tests/automation/test_menu_load_game.sh)).
  - **Save game**: done, from the game menu and by play's Save key. The rows are Load game's, with
    New save last in place of AUTOSAVE, whose picture is the game as it would be saved. It opens
    on New save, whichever save the game came from (decided 2026-12-23). With a
    keyboard, New save takes a typed name in its own row; without one it is named automatically.
    Saving over a save asks, showing its name and picture as the delete question does, keeps a
    typed name and names an automatic one afresh, and no longer renames (decided 2026-12-22). A
    name another save has is refused, and so is one whose file the lists would leave out ("my
    current"). The menu makes the save itself and stays up. A save that fails says so, and every
    file is as it was: `SaveGame` writes beside the old file and then takes its name, whichever
    menu asked ([tests/automation/test_menu_save_game.sh](../../tests/automation/test_menu_save_game.sh)).
  - **Ask before overwriting**: done, on Advanced and reset. Off, the menu asks neither of the two
    questions the 1997 menu did not: saving over a save, and New game over play in no save of the
    player's. Save game then opens on the save being played, as today's list does, so a runner's
    save and reload is one press on each list (decided 2026-12-23). Deleting asks either way, as
    in 1997, and loading never asks. The Original preset turns it off (M4). A preset for speedrunners may come
    of settings like this one; nothing is decided.
  - **The logo** (open question 13): done, with the opening on Resume game, where it builds in,
    rests and fades into the save's picture, once a run. It is painted over the frame as it is
    presented ([SOURCES/OPTIONS/OPTIONS_LOGO.CPP](../../SOURCES/OPTIONS/OPTIONS_LOGO.CPP)), on
    the software and GPU renderers alike, so the 8-bit canvas, and a `ui` capture taken from it,
    does not hold it.

Then **the Menu system row**, done: the last row of today's Options (open question 19) and of the
new menu's Language and interface, so the new menu is an option. Choosing it goes to the other
menu at once, on the same row, so one more press goes back; leaving Options then lands on the
chosen menu's title, or in play. It has no preset row until M4, and the row carries no What's new dot, nor reads changed for a value only the new menu shows, until M5. The
camera presets (#733) are a PR of their own when they are ready. The new menu is the default since 2026-12-31, with Original kept as a choice.

**The Background row**, done, the first of the interface rows: the 1997 picture, Blue,
Twinsun (the default since 2026-12-31) or Off, behind the new menu wherever the title's picture would be, never over a game's
scene ([tests/automation/test_menu_background.sh](../../tests/automation/test_menu_background.sh)
goes in every way there is). Twinsun is the prototype's, the holomap's planet from below, one turn
in three minutes; its stars twinkle, where the prototype's were still (decided in play,
2026-12-24). With a background other than the picture, the menu fades in on it at start-up, and
the picture is not shown first. No preset sets it.

**The Font row**, done: Game default or Zilla Slab Bold (the default since 2026-12-31) for the new menu's rows, titles,
voice and small words; key names, More options' table and the console stay in the 8x8 font (decided
2026-11-12). The letters are painted over the frame at the screen's resolution at every scale
([SOURCES/OPTIONS/OPTIONS_FONT.CPP](../../SOURCES/OPTIONS/OPTIONS_FONT.CPP),
[tests/automation/test_menu_font.sh](../../tests/automation/test_menu_font.sh)), so the 8-bit canvas
does not hold them. A save's name keeps the length the 1997 menu's field has room for. No preset
sets it.

**A fresh install opening on the game menu** (decided 2026-11-16) is done, in both menus, with the
logo's PR. It is what lets a new player set Fix retail bugs before the first game.

**Later: how settings are stored.** Not scheduled; it starts as a decision of its own, when there
is time to give it. S2 moved into the menu's steps above because it stores nothing; the rest
changes what `lba2.cfg` holds or how it is written:

- **S1, a Decision on the config file**: point 2 of [The config file](#the-config-file) and
  the stored preset, with [What an update may change](#what-an-update-may-change). Open
  question 17 (one file or more, what the player owns and what the game keeps) is settled
  first, so the file's shape changes once.
- **S3, settings rows for the rest**: Texts, Voices and Display text get settings rows, with
  value names so `lba2.cfg` keeps spelling them as words; Resolution and the bindings stay
  kinds of their own. In its own commit, `lba2.cfg` is written when the player leaves Options,
  so a crash keeps the changes. The binding writers then have to write the player's own
  tables while a replay has borrowed them, as `Settings_WriteConfig` already does for a
  borrowed row: today `WriteInputConfig` writes `DefKeys`, which holds the recording's table
  for the length of a replay (`bindings_install` in
  [SOURCES/RECORD.CPP](../../SOURCES/RECORD.CPP)), so a replay that opens Options and is then
  killed would leave the recording's keys in the player's file.
- **S4, the writer**: what the player changed, grouped by category with a comment per key,
  the reference file beside it, older files kept whole, and the game data's own keys winning
  over a profile's.
- **S5, What's new tracking**: `LastBuildRun` and `NewSeen` (open question 16).
- **S6, bindings per pad**: a design first (open question 18), then the tables.
- **S7, presets as values**: an automatic settings backup (a copy of `lba2.cfg` kept before
  values are replaced), then Original and Improved, the publisher logo a setting they set, and a
  fixture with every Shell setting on at once.

Then the new menu's pages that rest on them:

- **M4, the preset page** with Undo preset, and Reset settings with Undo reset (after S4
  and S7).
- **M5, What's new in the menu**: the dots, the line, the page (after S5).
- **M6, Keys and buttons**. It no longer waits for S6 (decided 2026-12-24): the page edits
  today's one keyboard table and one gamepad table, saved as they are. Two keys and two buttons an
  action, each pad's own button names. If S6 gives each kind of pad its own table, the page says
  which one it shows.
  Done: `OPTIONS_KEYS.CPP`, over [SOURCES/BINDINGS_EDIT.H](../../SOURCES/BINDINGS_EDIT.H), which
  changes the tables with no drawing and has a host test
  ([tests/automation/test_menu_keys.sh](../../tests/automation/test_menu_keys.sh)). An
  action has two chips on the pad where the prototype had one, so a stick's or the d-pad's way is
  an arrow there, to fit in six letters. The keyboard is offered on a desktop, and elsewhere once a key of
  one is pressed.

**No setting goes on by default before the game can say so** (decided 2026-12-01): until S5,
M5 and the Menu system row are in, the run after an update has no way to name what moved
([What an update may change](#what-an-update-may-change), rule 4), so Improved does not move.
With the storage steps later, no default moves before they land. The publisher logo going off
by default in S7 is not held by this: it is presentation, not a rule or the player's setup, so
it lands with a line in the release notes. Nor is the new menu, for the same reason.

M1 is the first slice, because whether the doors hold is this plan's largest unknown. The rest
is direction, settled one PR at a time.

The code comes from the prototype. A part is first brought to this plan's model inside the
prototype, where its self test and `tools/baseline.py`, compared state by state and picture by
picture before and after, show it behaves as it did; then it moves.

- **M1** takes the page model and its drawing: the prototype's `menu_parts.h`, `menu.cpp`,
  `menu_draw.cpp` and the shape of `menu_pages.cpp`. Its loop and tables reach a value only
  through `menu_settings.h`, so that header's other side is what changes
  ([What the menu asks of the game](#what-the-menu-asks-of-the-game)): here it is the settings
  tables, through `Settings_Apply`.
- **M2 to M6** take the hub and the category pages, More options, which reads lba2cc's
  settings tables where the prototype reads a copy, the presets with Undo preset, What's new
  and Keys and buttons ([Controls](#controls)). What
  [Where lba2cc departs from it](#where-lba2cc-departs-from-it) lists stays behind.
- Today's menu keeps its 1997 drawing ([Testing](#testing-against-the-original), point 2).

### One copy, and a bench to try it on

Once a file has moved, lba2cc's is the only copy of it (decided 2026-11-18). The prototype
drops its own and builds the file from the lba2cc submodule it already builds `LIB386` from,
against its stand-ins: for that file it is no longer a second menu but the bench lba2cc's menu
runs on, with no game behind it. A fix made while a file is being carried, and any change
after, is made once, in lba2cc's file. The bench is where it is tried: it starts in the menu,
a script reaches a given screen in under a second, and it has the self test,
`tools/baseline.py` and the web build testers play. The same file is then the PR. For a part
that has moved, lba2cc's file is the reference for how it looks and behaves.

This is known before the first file moves, since it says what shape a file is carried in:

- **The doors are the same on both sides.** A carried file includes the same headers and
  calls the same names here and in the bench
  ([What the menu asks of the game](#what-the-menu-asks-of-the-game)); only what answers them
  differs. A file that needs an `#if` for the bench has a door missing.
- **What lba2cc does not take stays out of a shared file.** The bench's own rows
  ([Where lba2cc departs from it](#where-lba2cc-departs-from-it)) sit in a table of the
  bench's, and so do its switches for testing.
- **A file is shared from the step that makes it the same thing in both.** The loop, the
  page model and the drawing are from M1. The tables are from M2: until then lba2cc's hold
  today's Options pages and the bench's the pages to come. Until its step, a file is changed
  in the prototype as now.

The first file carried is the test. If the loop does not compile unchanged on both sides, the
doors are not yet right, and that is fixed before a second file moves. If it cannot be made
to, the prototype stays a sketchbook and lba2cc is the reference for each part it has taken.

### Where the code goes

The prototype holds the menu in files cut where lba2cc's are, so a part comes over a file at a
time. In lba2cc each has one job:

| File | Holds | From the prototype |
|---|---|---|
| `OPTIONS_MENU.CPP` | the stack, [the mode](#one-mode), the loop and the row kinds' handlers; the pointer | `menu.cpp` |
| `OPTIONS_PAGES.CPP` | the Options pages' row tables: the hub, the categories, the preset page, Advanced and reset | `menu_pages.cpp` |
| `OPTIONS_PRESETS.CPP` | the presets, Undo preset, Reset settings and Undo reset, the backup they keep | `menu_settings.cpp`, the presets and the backups |
| `OPTIONS_KEYS.CPP` | Keys and buttons: its pages made from the binding tables, the chips, the device, the wait for a key, its own view | `bindings.cpp` |
| `OPTIONS_MORE.CPP` | More options, its page made from the settings tables, its own view | `more_options.cpp` |
| `OPTIONS_DRAW.CPP` | drawing a page of rows from the stack and recording it (the draw record), in the one column and the wide layout | `menu_draw.cpp` |

Behind the doors ([What the menu asks of the game](#what-the-menu-asks-of-the-game)) are files
of lba2cc's own, one for each door, named for it; the prototype answers the same headers with
its bench (decided 2026-12-02, in M1). What any of them reads of the game's own state goes
through `OPTIONS_UI.CPP`, which reads it through the module headers that declare it (`INPUT.H`,
`RES_SWITCH.H`, `GAMEMENU.H`, `COMMON.H` and the like) and not `C_EXTERN.H`, so the menu adds no
translation unit to `DEFINES.H`'s fan-in (`scripts/ci/check-build-graph.py`). Other files of the
menu may include those headers for their constants and calls (`OPTIONS_HOST.CPP` and `OPTIONS_RUN.CPP`
include `INPUT.H` for the input calls), but ask for state such as `MyKey` through `OPTIONS_UI.CPP`:

| File | Answers |
|---|---|
| `OPTIONS_RUN.CPP` | the loop's caller: the door in `OptionsMenu` and the More options row, each frame's input, update, draw and present (which menu Options opens, `menu_system`, is `GAMEMENU.H`'s `MenuSystemChoice`) |
| `OPTIONS_HOST.CPP` | the host: keys and pad buttons, the pointer, the clock, the screen |
| `OPTIONS_UI.CPP` | drawing and text: the font, the frames, the plasma, the voice, the labels and help; and the game state the others read (the last key, the backdrop, fullscreen, the `ui` capture) |
| `OPTIONS_SETTINGS.CPP` | the settings: More options' rows from the settings tables, through `Settings_Apply` |
| `OPTIONS_PAGES.CPP` | the page tables, which M2 fills a page at a time (the hub and its five pages so far), and the look |
| `OPTIONS_GAME.CPP` | the game: what the game menu offers and what the player chose; a stand-in for What's new until its page comes |
| `OPTIONS_PADICONS.CPP` | the pad's button pictures, for the chips and the legend |

The rest of lba2cc includes `OPTIONS_RUN.H` alone; the answer files call each other through
`OPTIONS_ANSWER.H`, which the carried files never include. lba2cc links every file into one
namespace, so no name the menu's files share may be one the engine uses (decided 2026-12-03,
narrowed the same day). The menu's modules keep prefixes of their own: `Menu_` for the stack and
the loop, whose state is `g_menu`, and `Ui_`, `Host_`, `Game_`, `Tuning_`, `MoreOptions_` and the
rest for the doors and parts. Where the engine already has a prefix, the menu's name takes `Menu`
in front: the settings door is `MenuSettings_`, so `Settings_` stays `SETTINGS.H`'s, and the key
bindings are `MenuBindings_`, so `Bindings_` stays `INPUT_BINDINGS.H`'s. Today's menu gave up
`Menu_` for the same reason: its `ui` capture functions are `GameMenu_`. Before a new prefix
lands, `nm` over the build shows whether the engine defines any name with it. Types take the same
care (`MenuVoice` and its `MenuVoice_` functions), since a type has no symbol for a link to report:
two definitions of one name only show as GCC's `-Wodr` under LTO, as the audio mixer's `Voice`
did. A name a page's file keeps to itself is `static` there.

What stays where it is: the values in the six settings tables
([SOURCES/SETTINGS.H](../../SOURCES/SETTINGS.H)), with the fields S2 adds; the labels in
`MENU_LABELS.TSV`, by id; the binding writers; `GAMEMENU.CPP` for today's menu, frozen, and
the main menu, which opens Options, until a step brings the game menu, Load game and Save game
over as pages (open question 14); the console.

The lines between them:

- The tables and the loop hold no position. Positions are in the views: `OPTIONS_DRAW.CPP` for
  a page drawn as a list of rows, and a page's own file for a page with a view of its own (Keys
  and buttons' chips, More options' list), which the page names as its draw handler. Which
  layout is up is the loop's to know, since Left and Right act differently in each; where
  anything is drawn is not. The loop asks the view one thing: whether a line fits the voice it
  would be said in, to say a row's short help where its help would not fit.
- A page in its own file uses one header, the page model's (the prototype's `menu_parts.h`):
  the row and page tables, the handlers a kind of row and a page bring, the question, the draw
  record and the pointer's targets. What the menu's own files share beyond it is one more
  header (the prototype's `menu_internal.h`, 85 names on 2026-11-18), so the coupling between
  them is one list, read in one place and kept short.
- Only the settings tables hold values. A row names its settings row, and every change goes
  through `Settings_Apply`; no page writes a global.
- The presets read and write through the settings tables and the binding tables, never through
  a page.
- Tests and `state` read the draw record and the stack, not a getter for each thing they check.
  The prototype's self test reads a `Menu_*` getter for each of many things besides the draw
  record, and More options and Keys and buttons add their own, each added for one check.

### What the menu asks of the game

The menu's files reach the rest of the game through a few doors and nothing else. The
prototype has each as a header with a stand-in behind it; here the same calls are answered by
the engine, so carrying a file over changes what is behind a door, not the file.

| Door | The menu asks | In the prototype | Here |
|---|---|---|---|
| settings | a row's value and its text, whether it is changed, a step left or right; More options' rows, their values, steps and value names | `OPTIONS_SETTINGS.H`, values in memory | the settings tables, through `Settings_Apply` (`OPTIONS_SETTINGS.CPP`, M1) |
| presets | the chosen preset, whether it is changed; apply, undo, reset | `menu_settings.h` | `OPTIONS_PRESETS.CPP`, over the settings and binding tables |
| bindings | an action's keys and buttons; bind, clear, swap, a device back to its defaults | still inside `bindings.cpp`, with the page | the binding tables, through `BINDINGS_EDIT.H` (M6) |
| the game and its saves | whether a game is going on, the saves, what New game, Load, Save and Quit do | `game.h`, a stand-in | what `GAMEMENU.CPP` calls for them today, once those pages are this menu's (open question 14) |
| input, clock, screen | keys, buttons, the pointer, the time, the screen's size | `host.h` | the engine's own |
| drawing and text | the frames, the font, the plasma; a label in the Text language | `OPTIONS_UI.H`, `OPTIONS_PIECES.H`, `OPTIONS_LANG.H` | the originals; `MENU_LABELS.TSV` and `MENU_HELP.TSV` (`OPTIONS_UI.CPP`, M1) |
| look | the bench's composition: background, font, the screen it draws for | `OPTIONS_LOOK.H` | one look, the game's (`OPTIONS_PAGES.CPP`, M1) |

The prototype has cut every door but one: Keys and buttons holds its values in the file that
draws its page. It is cut there before its file comes over, as the settings, More options and
the look were before M1, so the page's file arrives with nothing of the prototype's stand-in
in it. In M1 the doors whose pages have not come over (the game, Keys and buttons, What's new)
were answered by stand-ins in `OPTIONS_GAME.CPP`: the loop names them. What's new's is
the one left.

## The page model

A page is a table of rows, not a loop. A row says:

| Field | What |
|---|---|
| kind | page (opens another), choice (cycles values), slider (a range), action (with a confirmation step where it cannot be undone), binding |
| label | a `TEXT.HQR` id for a 1997 row, or a `MENU_LABELS` entry |
| setting | the settings-table row it reads and writes, if any; resolution and bindings are kinds of their own |
| shown when | a check: the platform has the feature, the data has speech |
| active when | a check on another setting; while it fails the row is drawn dimmed and its help says what it needs |
| help | a short line saying what the row does, and its cost if any, then more if there is more to say |

One loop draws and runs any page, writes through `Settings_Apply`, and repaints the backdrop on
entry and exit in one place (today seven page handlers each repeat it). Nothing in the table is a
pixel position, so a second layout can read the same tables.

The loop is only a caller. Each frame it calls one update and one draw for the page on top of the
stack, then presents; neither waits for a key or presents a frame itself, as `Menu_Update` and
`Menu_Draw` in the prototype's `src/main.cpp` do not. Today `GAMEMENU.CPP` calls `Flip`,
`BoxUpdate` or `CopyScreen` 72 times (`grep -o "Flip(\|BoxUpdate(\|CopyScreen("`, less one
commented out). Kept to that shape, the last step of
[the north star](#a-north-star-for-the-new-menu) changes who calls the update and the draw, not
the pages, and a host that owns the frame can run the menu as it is: the prototype's web build
hands every frame back to the browser.

The loop keeps three things so a page can change under the player:

- **Where the player is** is one stack of pages, each with the row its cursor is on, the same
  for every layout. A layout works out its panes from the stack, so a screen that changes size
  in the menu, or crosses from the one column to the wide layout, keeps the page and the row.
- **The cursor holds a row, not a position.** "Shown when" is checked as the page is drawn, so a
  row that comes or goes (Undo preset, Undo reset) leaves the cursor on the row it was on.
- **Live rows** show the engine's state: Resolution the screen in use, Fullscreen the window as
  it is. They hold no value of their own, so a preset leaves them alone and they are never drawn
  as changed.

The loop also records what it drew each frame: each row's label, value, box and fill, and where
its text ends; the help, its window and the lines it needed; the cursor. The checks in
[Testing against the original](#testing-against-the-original) read that record, not pixels.
Which device was used last is one value, read by the Controls page, the Console row, the legend
and the wait for a key. Whether there is a keyboard is a second value: on a desktop always, on
a console only once a key has been typed. Until then the legend names the pad from the start
and Keys and buttons offers no Keyboard view (decided 2026-11-11, after playing on an Xbox).

### One mode

The menu is in one mode at a time, held as one value, not a flag for each:

- **A page**, the top of the stack: the cursor moves along its rows.
- **A question**, two answers with the safe one first and the cursor on it; Esc gives the safe
  answer. Original, Reset settings and a key already in use on Keys and buttons all ask one. A
  question is a page pushed on the stack whose rows are its answers, so Esc, the depth, the draw
  record and `state` need nothing of their own.
- **Waiting for a key** on Keys and buttons: every key and button goes to the binding until one
  is taken or the wait is left.

The Console row opens lba2cc's console (`Console_Open`), which takes the input itself,
so it is not a mode of the menu either.

The prototype is partway there. Every question, Keys and buttons' two among them, is one
`Question` (its title, what the voice asks, two answers, what Yes does) asked through one
call, and the loop, the pointer, the legend and both layouts each handle a question in one
place. It is held as one value beside the stack, not yet as a page on it, so the depth and
`state` each still have a line for it. The wait for a key is its page's own handler, which
takes every key while it waits. The console, and the game and Quit's screen that stand in
for lba2cc's, are still a flag each, tested one after another at the top of the frame.

M1 carries it as it is (decided 2026-12-02, against the carried `OPTIONS_MENU.CPP`): a question
stays one value beside the stack, `g_asking` with its cursor, asked through `Menu_Ask`. As a
page on the stack it would save the depth and `state` a line each, and cost a kind of page whose
rows are answers; one value already gives the loop, the pointer, the legend and both layouts one
place each. More options asks nothing, so M1 tests none of it; the step that brings the first
question over (the game pages or M4) looks again with a question it can play.

### A row kind brings its own handlers

A row kind (setting, binding, More options' value, an answer) gives the loop a small set of
handlers: what Left, Right, Enter and Del do on it, what the voice says on it, and how it is
drawn and recorded. The loop calls the handlers of the row under the cursor and knows nothing
else of the kind. A page made from another table (Keys and buttons from the bindings, More
options from the settings tables) builds its rows and brings its kinds' handlers; it adds no
branch to the loop.

The prototype has this for everything but the drawing of a row in a list. A kind of row is a
`RowKind` (what Enter, its own keys and Del do, its value for the pointer, its legend, label
and help, whether it is shown) and a page with keys or a view of its own brings `PageHooks`.
Keys and buttons and More options set theirs as they make their pages, and the loop, the
voice, the legend, the place string and `state` ask the kind or the page: the loop names no
kind of row for a key, and no page but its game menu's, where it opens and closes on the
stand-in game. Before, each such page was tested for by name in all of those, and moving More
options onto the stack touched six places.

The two list views were the last to test a row's kind (a slider's bar, a value, the preset
row, a save; 20 tests in `menu_draw.cpp`). Now a kind says what it shows, a label, a value, a
bar, a mark, as a `RowShow`, and the views draw that: `OPTIONS_DRAW.CPP` names no kind of row,
so a kind drawn in a new way adds no branch there. Done in the prototype (7769a09) before M1
carried the drawing.

## Categories

The hub holds the preset row and six categories: Language and interface, Display and graphics,
Sound, Controls and camera, Gameplay (once it has its second row; until then Fix retail bugs
stays on Advanced and reset), and Advanced and reset. The prototype's tables say which rows each
holds. These are the parts that rest on lba2cc rather than on the prototype:

- **From 1997, on More options** (decided 2026-11-11; the From 1997 group was removed on
  2026-12-03, when the prototype's groups became lba2cc's, and the 1997 Options page keeps
  them): Detail level (each step down takes away animated water, rain, the far scenery, then
  shadows; `SetDetailLevel` in
  [SOURCES/GAMEMENU.CPP](../../SOURCES/GAMEMENU.CPP)) and Video size, labelled Movies (at
  original size or fit to screen; original size was for slow CD drives), were for the machines
  of the day. Reverse stereo stays on Sound: speakers the wrong way round are not a machine's
  limit. Movie camera, the 1997 scenario cameras, is camera behaviour: off skips the outdoor
  shots that cut once as Twinsen enters a zone ([CAMERA_INTERNALS.md](../CAMERA_INTERNALS.md)),
  so it goes with the cameras. Today's menu keeps all of them where they are.
- **Invert and sensitivity** for the mouse and the stick go with the cameras: players look for
  them there in any game, so they are player's settings with rows, not tuning on More options.
  They only do something with Outdoors on Auto: the mouse camera runs only with the Auto camera
  outdoors, and the stick camera only with the Auto camera
  ([SOURCES/EXTFUNC.CPP](../../SOURCES/EXTFUNC.CPP)). They are the first rows that depend on
  another setting, and they are dimmed rather than hidden, so cycling Outdoors never moves the
  rows under the cursor.
- **The Resolution list** offers 640x480, a widescreen rung 480 pixels high that fills the
  display's width, and rungs 720 and 1080 high
  ([RUNTIME_RESOLUTION.md](../RUNTIME_RESOLUTION.md), `Res_BuildMenuList`). The row marked a size
  above 480 rows unfinished, and the console's list tagged it experimental, until
  [HD was built](../WIDESCREEN.md#phase-7-native-hd) (open question 9); neither does now.
  Its help says what the row is for, as every row's does.
- **Frame rate** shows the frame count in a corner while the player plays, as the console's
  `fps` and the 1997 SPEED code do (`DebugFps`, drawn by `AffNbFps` in
  [SOURCES/OBJECT.CPP](../../SOURCES/OBJECT.CPP)). It is not kept in `lba2.cfg`: off at every
  start, as it is today, and presets do not set it.
- **Console** opens the console (#679): the full console after a key or touch, read-only after
  a pad button, which any button closes. Its value is the version, read-only: the version string
  and the commit's first 7 on a build off main (`0.13.3-dev 011394f`), the number alone on a
  release. Today the version is only in the window title (hidden in fullscreen and on Android),
  the log, `--version` and the console's `buildinfo`, so a player asked "which build?" has to
  know where to look.
- **No Debug page.** The debug tools (the hit boxes `zv`, `horizon`, the traces, `godmode`) are
  console variables and commands outside the settings table, never saved, and stay in the
  console.
- A row that cannot apply here (no speech in the data, an always-fullscreen device) is hidden,
  as today.

At every size the selected row's help is shown, in the 1997 dialogue window in the one column
and in the band in the wide layout, typed in the dialogue voice on every cursor move. A help
text is a short line, then more windows where there is more to say, which Space or the pad's Y
turns; the writer ends a window with `@P`, as `TEXT.HQR` ends a 1997 dialogue page
(`GetNextLine` in [SOURCES/MESSAGE.CPP](../../SOURCES/MESSAGE.CPP)).

### Languages

- **The Text row changes the whole menu** (decided 2026-11-12): labels, values, page titles,
  answers, the column heads and the legend's words, not only the help. The 1997 rows keep their
  `TEXT.HQR` text; every new label comes in the six languages, as M2 says. Key names, numbers
  and More options' rows stay as they are, but for Fix retail bugs' values, which keep the words
  today's Advanced options gave them. A text is translated where it is drawn and
  measured, so every width the layout takes is the translated one.
- **More options' language** (decided 2026-12-03). Its group heads and the group help the voice
  says are in the six languages; its rows and their help stay the console's English, so a
  setting can come or go with no translation. A group's name and help are text ids
  (`MENU_LABEL_MORE_GROUP_<G>`, `MENU_HELP_MORE_GROUP_<G>`) in its entry in `OPTIONS_SETTINGS.CPP`,
  never found by their English or by the group's place, and `tests/menu_labels` fails on a
  `MORE_GROUP` text no group names. A group's help says what the group is for and never lists
  its rows ("How the mouse works in play.", not "Sensitivity, invert and confine."), so a row
  added to its table or pruned from it leaves the help true. The translations are stand-ins,
  not yet reviewed by native speakers.
- **Every window fits two lines in every language.** Measured on the 1997 game's own `TEXT.HQR`,
  its translations of a sentence run 1.1 times the English typically and up to 1.5 times
  (German) in their longest tenth, so English is not held to a budget; each window is measured
  in all six languages instead, at the narrowest place it is shown.
- **Text too wide swings, as 1997 did** (decided 2026-11-12). `DrawOneChoice`
  ([SOURCES/GAMEMENU.CPP](../../SOURCES/GAMEMENU.CPP), "Shake Baby, shake...") draws a row wider
  than the menu from its left, clipped, and under the cursor slides it until its end shows and
  back (`InitShakeChoice`, 48 pixels a second). lba2cc already does this for long save names.
  It is a fallback, so a translation that does not fit can still be read: text that fits stays
  the rule, and the layout check still fails text that does not.

## The config file

`lba2.cfg` should be as easy to reason about as the menu: the same groups, in the same order,
with the same names.

### What a fresh file looks like today

Measured 2026-11-03 with a macOS build of main from 2026-11-02 on GOG Classic data, by reading
the `lba2.cfg` that `lba2cc --headless --no-autosave --game-dir <data> --user-dir <empty folder>
--fixed-dt 16 --tick 30 --exit` writes:

- 212 keys. 29 comment lines, all from the 1997 seed ([SOURCES/LBA2.CFG](../../SOURCES/LBA2.CFG)),
  covering only its first keys; nothing the port added is explained.
- Keys come in the seed's order, then in the order each writer appends. The gamepad bindings are
  split in two runs (`Gamepad2` to `Gamepad35`, then the stick-camera settings, then `Gamepad0`,
  `Gamepad0_2` and the rest), and the Auto camera's 22 tuning keys sit between the mouse keys and
  the retail fixes.
- Bindings are raw scancodes (`Gamepad0: 1048`), which #61 tracks.
- Every value is written, defaults included, so a player cannot tell what they changed.
- Two keys read as each other: `FullScreen` is the video size and `DisplayFullScreen` the window.

Writing every default has a cost beyond reading: a value in the player's file is the player's.
When a setting later moves on by default, a player whose file holds the old default keeps it,
though they never chose it. Moving inward cannot reach existing players.

### Proposal

1. **The settings table is the template.** No hand-kept template file: the writer emits keys
   grouped by the category field, in menu order, each under a one-line comment generated from
   the row (help, range, default). Nineteen keys have no help text to generate it from today
   (nine rows, among them `FollowCamera`, `VSync` and `FixedTimestep`, plus the hand-written
   and seed keys), and ranges are written into the help by hand in two styles, so every key
   needs a help line and the range comes from the row's minimum and maximum. Experimental keys
   come last under their own heading; game state that is not a preference (`LastSave`) after
   that. The installer's keys (`Version` and the rest) belong to the game data, not the
   profile, so the writer never puts them there. The
   player's own lines come along: a key this build does not know is kept under a heading at the
   end, so a file shared with a newer build loses nothing, and a comment the player wrote stays
   with the key below it. Today's writer edits the file in place, so both survive now
   ([LIB386/SYSTEM/DEFFILE.CPP](../../LIB386/SYSTEM/DEFFILE.CPP), `DefFileBufferWriteString`);
   grouping moves keys, which it never does, so keeping a comment with its key is new code. The
   29 comment lines from the 1997 seed are not the player's: the first write in the new form drops
   the lines that match the seed.
2. **The file holds what the player chose.** First the chosen preset, then a value only where it
   differs from its base: the chosen preset's value for a setting presets set, the default for
   the rest. A key equal to its base is left out unless the player's own file named it (the
   provenance from #574 tells the two apart). Left out, it follows its base, including a later
   one. Two things in today's reader stand in the way. The 1997 seed
   ([SOURCES/LBA2.CFG](../../SOURCES/LBA2.CFG)) stands in for the game-data config when the
   install ships none, and three of its values differ from the rows' defaults: effects volume
   127 against 97, compressed saves on where a missing key reads off, and no stick binding for
   turning the camera. Today a new profile gets them because the seed is written into it; a file
   that holds only changes needs the seed named as that layer in the chain, or the rows to take
   its values. And `ReadInputConfig` ([SOURCES/INPUT.CPP](../../SOURCES/INPUT.CPP)) reads no
   keyboard binding unless `WinMode` is 1, the mark the binding writer sets (the seed has 0);
   once it is set, a missing binding already falls back to its default, so the reader drops the
   mark and reads each binding on its own.
3. **A reference file beside it**, every key grouped and commented at its default, regenerated
   when the build changes and never read. Players copy lines from it.
4. **Bring your own config.** A file loaded from the menu is applied key by key, as the console
   would set them, and then written: an import, so a partial file sets only its keys. It is not a
   layer in the chain [PORTABILITY_PLAN.md](PORTABILITY_PLAN.md) reads at every boot (defaults,
   game-data config, the profile's config, flags): under the profile's file it would change
   nothing while that file names every key, and over it a change made in the menu would be lost
   at the next boot. A `Preset` line in the file sets the base; without one the base stays as it
   was. Whether that line also takes out the player's own values for settings presets set, as
   choosing a preset in the menu does, is open question 10. A binding that takes a key another
   action already has is refused, as the keyboard page refuses it (`CheckKeyConfig`,
   [SOURCES/CONFIG.CPP](../../SOURCES/CONFIG.CPP)), and the import says which ones it skipped.
   Settings backups (EPmager, Discussion #782) save and load such files from the menu.
5. **Readable names** for bindings (#61), read alongside the scancodes.

Point 2 and the stored preset change how the file is written, which is a core contract
(principle 2), so together they start from one Decision. They do not change what a file
already on a player's machine gives them ([What an update may change](#what-an-update-may-change)).
An old file has no `Preset` key, so it is on Improved, and every key in it is one the player's
own file named, so the writer keeps them all. The first write in the new form keeps a copy of
the old file, and from then on the file records the build that wrote it.

The installer's keys are the one thing an old profile holds that it should not. The 0.12.0 seed
wrote `Version: 0` into every profile made over data without a config, and later writers kept
it. A written `Version` counts as declared, so it takes the place of what the data says:
harmless on the Steam and GOG Classic data those profiles were made over, where the data says 0
too, but the profile is shared by every game folder, so one begun on such a copy and later
pointed at a Twinsen's Odyssey copy runs it as the unknown release (checked 2026-11-03 on the
Activision US CD data: `unknown (0) from the config` against `activision (1)` without the
line), with the LBA2 logo on the new-game frame and the European CD volume name. The reader
fixes this, not the file: the game data's own keys win over the same keys in a profile, and
the writer stops putting them there. They are the one exception to an old file kept whole: the
first write in the new form drops them. None was the player's choice, and without the line
the release is the one the data declares or measures as, with no publisher logo for `0` either
way (`DistribLogo` in [SOURCES/GAMEMENU.CPP](../../SOURCES/GAMEMENU.CPP)).

### What an update may change

The rule is the player's time (decided 2026-12-01): an update never makes a player set up
again what they had set up. A player who updates has usually read the release notes or the
announcement; they learn what is new there and in the game, and choose it.

1. **A value the player set, and every binding, is never changed by an update.** A preset never
   changes a binding either ([What a preset leaves alone](#what-a-preset-leaves-alone)).
2. **A file from before the new writer is kept whole.** Today's writer writes every value, so a
   value the player chose cannot be told from a default it wrote; every key in such a file
   counts as the player's, after any number of updates. No migration takes keys out.
3. **A fresh install starts on Improved**: retail fixes on, every port feature at its default
   (today, all off), today's menu. Nobody is asked, and only the new menu names the preset.
4. **A setting the player's file does not name follows Improved as it moves**, and the next run
   names what moved, with the way back (open question 16). In a file the new writer began that
   is every setting the player never set; in a file from before, the settings added after it
   was written. It never reaches a value the player set, and Improved does not move before the
   game can name it ([Order of work](#order-of-work)).
5. **A new setting is told, never applied**: it lands off by default and reaches the player
   through the release notes, the announcement and What's new (open question 16). Only a
   default that moves under rule 4 changes what a player gets, and the game says so.

As players meet it:

- **A new player who wants to play** gets the logos, the game menu and New game, and plays the
  original with the retail fixes on. Their file holds only what the game keeps (`LastSave`).
- **A new player who wants the 1997 rules** sets Fix retail bugs to No (Options, Advanced
  options, More options, where it is the first row of its group). Today that is all Original would set, so their file holds that one change. Once
  Original sets more, the way there is the Preset row in the new menu.
- **A curious player** takes the Menu system row into the new menu and turns something
  on. Going back to today's menu changes no value; the Menu system row reads changed while a value
  set there has no row in today's menu.
- **A player on a file the new writer began, when Improved moves**: a setting they never touched
  takes Improved's new value, and the next run says so; one they set stays where they set it.
- **A player updating an older install** finds every value they had as they left it. A
  setting added since follows Improved as for anyone, and the next run says when one moves.
  What is new reaches them through the release notes, the announcement and, once What's new
  is in, the dot on the Menu system row; Preset: Improved in the new menu, with Undo preset, catches up in
  one step.

## A north star for the new menu

Not a promise; the direction the steps above should not close off. The prototype draws points
2, 3 and 5.

1. **Pages are data.** As in the page model above.
2. **The UI scales to the screen.** A screen 3:2 or wider takes one 960x540 composition at the
   largest scale it fits, centred both ways, as 1997 centred its 640x480 canvas: 1280x720 is
   1.33x, 1440x900 1.5x, 1920x1080 2x, 2560x1440 2.67x, 3840x2160 4x. A narrower screen (4:3,
   5:4) takes the one 640x480 column at `max(1, min(W / 640, H / 480))`. 640x480 is 1x and looks
   as today, and at a whole step the menu is drawn exactly as a whole-step-only rule would draw
   it. Between whole steps, frames, plasma and the darkening's edges are scaled linearly, and
   the game font is drawn over them at the screen's resolution: each of its pixels an exact
   square of the scale, a screen pixel it covers in part taking that share of its colour, so
   strokes keep one weight (nearest neighbour was tried and gave strokes of 1 and 2 pixels by
   turns). Zilla Slab is drawn at the scale. The prototype draws this (decided 2026-11-16, from
   EPmager's proposal).
   **Done for the new menu** ([SOURCES/UI_CANVAS.CPP](../../SOURCES/UI_CANVAS.CPP),
   [tests/automation/test_menu_size.sh](../../tests/automation/test_menu_size.sh)). There is no
   scaled canvas to blit: fills (shade, plasma, boxes, the save's picture) are drawn at their size
   into the frame, over a backdrop at the screen's own resolution, and what is drawn in lines a
   pixel wide (letters, frames, arrows) is captured at 1x and enlarged, into the frame at a whole
   step and over it as it is presented between. The rest of the UI followed
   on the same canvas ([WIDESCREEN.md, Phase 7](../WIDESCREEN.md#phase-7-native-hd), item 1).
   Today's menu stays at 640x480. Not done: a UI scale row (Auto, 1x, 2x,
   3x) lets the player choose, and Auto can use the display's content scale where the platform
   reports one (SDL3 has `SDL_GetDisplayContentScale`). A handheld shows why the row is not
   enough alone: a 7-inch 1280x800 screen gets the composition at 1.33x (1x with whole steps
   only), small at arm's length, and 2x gives a 640x400 canvas. So pages window below 480 logical
   pixels, as long lists do, or the larger scale is out of reach there; 1280x720 at 2x is 360 pixels
   tall.
3. **The same page lays out by width.** The one column is today's 640x480 menu. The wide
   composition goes one pane at a time, as the 1997 menu goes from a page to a sub-page, with a
   band under the rows holding the help and the keys the selected row takes. Two panes side by
   side were tried: at 960 wide the right pane was 416 pixels, short of the 556 six English
   labels and their values need. The prototype's `docs/UX.md` has the rest.
4. **One focus for every input.** Keyboard, pad, mouse and touch move the same cursor, as the
   fixed UI navigation already does.
5. **The original parts.** Palette colours, one frame, the game font at one size, plasma for the
   cursor, darkening instead of blending.
6. **Last: the menu as a state of the main loop**, not a loop of its own: one clock, the live
   scene behind it. This touches the clock and recording (the outer core), so it starts from a
   Decision. See [ENGINE_RENDER_SPLIT_RESEARCH.md](ENGINE_RENDER_SPLIT_RESEARCH.md) and
   [ENGINE_TICK_POLICY_SURVEY.md](ENGINE_TICK_POLICY_SURVEY.md) for why the modal loops own the
   clock today.

The new menu draws as the prototype does from its first step, behind its switch. Today's menu
keeps the existing goldens, so no new renderer has to reproduce today's layout byte for byte
first.

### Long lists

A long list of one kind (resolutions, More options) is a windowed list as the save list is, with
a scroll bar beside it; at 640x480 the help's dialogue window leaves room for few rows, so most
pages scroll there too.

More options is generated from the settings table: every tuning value and Experimental-ring
setting with no row of its own elsewhere, grouped by the table that declares it (the Auto camera,
the mouse, the gamepad, the graphics, the sound, Fix retail bugs), labelled with its console name
and help text in English, under group heads in the Text language (Languages, "More options'
language"). Grouped by category, most would fall under Controls and camera. A row in the
Experimental ring carries an "experimental" tag after its name, and its help starts
"Experimental:". A group whose rows are all in that ring carries the tag once, on its head, and
its rows go without; a mixed group tags its rows (decided 2026-12-22). The tag is the only one:
Shell rows and rows in no ring have none. Today the heads of the Auto camera (its tuning values), Graphics,
Scenes and Twinsen carry it, and no group is mixed; the ring field gives the tag, so a setting that moves
inward loses it with no change to the page. An experiment then needs no hand-made row and no translations. It
is a dense table in the 8x8 font, like the key binding screen.

### Controls

Today keyboard and gamepad are two binding screens, each one 36-row table in the 8x8 font
(`DrawScreenConfig` in [SOURCES/CONFIG.CPP](../../SOURCES/CONFIG.CPP)). Keys and buttons splits
the 36 actions into seven groups (movement, actions, behaviours, weapons, magic and items,
camera, menus), shows one device at a time, and opens on the device used last. A key another
action already has asks first, as choosing a preset does, where the 1997 screen refuses it
(decided 2026-11-11): the refusal named the action but left the player to find it, clear it and
come back. Nothing changes that the player did not choose, and the page never puts one key on
two actions, which would fire both in play; a clash that comes in from an edited `lba2.cfg` is
shown on both actions.

**No binding locks a pad-only player out** (decided 2026-11-11). Start always opens the game
menu, as Esc does on the keyboard: Game menu's pad button is fixed, its help says so, and Start
is never bound to another action, so no answer to the question above can take it. Today Start
is an ordinary binding (`I_MENUS` in
[SOURCES/INPUT_BINDINGS.CPP](../../SOURCES/INPUT_BINDINGS.CPP)), so this is a guard, not a rewrite
(decided 2026-12-01): from the build that brings it, nothing can take Start, and a file that already
moved it keeps it, as [What an update may change](#what-an-update-may-change) asks. The menu's own
pad buttons are fixed as its keys are: A confirms, B goes back, and the d-pad and left stick
move. This is done, in both menus ([MENU.md](../MENU.md#the-pads-buttons)). Before it, measured
2026-11-11 with scripted pad presses, moving both confirm actions off the pad left no button that
picked a row in the 1997 menu, and clearing Menus left no way to open it: a keyboard still got
out, an Xbox, Switch, Vita or Android TV player did not (an Android TV remote's Back does
nothing). In the 1997 menu B used to confirm, as Recentre camera, and A did nothing, the reverse
of the new menu (changed 2026-12-24). Which button confirms differs by pad: the one marked A on a
Nintendo pad, which the pad in use says, and Circle on the Vita, which the build says. Each device's bindings have
their own reset. Rebound movement keys (WASD, say) do not move the menu cursor, which uses fixed
keys ([MENU.md](../MENU.md#navigation)), and a PC player who rebinds will notice. The 1997 screen
stays.

**A player's bindings are theirs** (decided 2026-12-01). They are most of what a player has set
up (144 of the 212 keys in a fresh `lba2.cfg`), and only the player changes them: on Keys and
buttons, with a device's own reset, or with Reset settings, which asks first. No update or
preset touches them. Today there is one keyboard table and one gamepad table for every pad, with the
stick layout chosen when the game is built (`LBA2_GAMEPAD_STICK_LAYOUT`), so a player with two kinds
of pad shares one set of pad bindings between them. Whether they are kept per pad is open
question 18.

## Testing against the original

The menu does not touch the game's rules, so the world hash cannot see it. Six checks do:

1. **Today's menu changes nothing.** Every page of today's menu is captured before and after and
   must match main byte for byte, and each row is selected once and the `lba2.cfg` it writes
   compared with main's. First change one row by hand and see a golden fail. With `menu_system`
   on Original, this holds in every PR but two: M1 puts the More options row in Fix retail
   bugs' place on Advanced options, and the Menu system step added its row to Options, each to that
   one page alone. These
   fixtures need game data and do not run in CI: each PR runs them on US CD and GOG data and says
   so.
2. **The 1997 code stays 1997.** `DoGameMenu`, `DrawGameMenu`, `DrawOneChoice` and the plasma
   stay put; a diff against 333929a shows only the port's known edits, listed in a comment where
   they sit.
3. **The Original preset is the original game.** Choosing it sets every switch a preset sets to its value
   from before, and leaves the player's settings alone, some of which the original did not have
   (texture filtering, mouse confine); what it does with tuning values is open question 15. So
   [test_ring_off_is_gone.sh](../../tests/automation/test_ring_off_is_gone.sh) runs with Original
   applied over a player's setup that is not the default, texture filtering on say, which also
   shows that the player's settings cannot reach the world hash. Then a check that the preset
   touches every setting a preset sets and none of the player's. In since S2:
   `scripts/ci/check-settings-before.py` holds every row to saying its value from before or that
   it has none, and `scripts/ci/check-settings-fields.py` a switch to giving one.
4. **A 1997 page, if one comes.** Today's menu is not the 1997 one: it has the port's pages.
   A page that gives back 1997's Options is checked against 333929a's `GameOptionMenu` (8 rows,
   known text ids), with captures beside GOG DOS `LBA2.EXE` under DOSBox-X. A visual check, not
   pixel-exact.
5. **The layout keeps its rules.** The prototype's self test rules (`docs/UX.md`), read from the
   draw record (see [The page model](#the-page-model)) on every page at each size the resolution
   list offers: one cursor on the screen, a pane's rows sharing their edges, each help window
   fitting its lines, nothing in the wide layout's margins, a key name fitting its chip, and the
   rest. The walks run in all six Text languages: every label fits its room, and a drawn text
   with no translation is a problem. A capture says a page changed; a rule says which row is
   wrong and by how many pixels.
6. **The keys go where they say.** Walks that work on any page, since pages are data: every page
   can be reached by keys from the hub; Esc from whatever Enter opened puts the cursor back on the
   row it left; Left then Right on a setting gives its value back; a dimmed row takes no key. A
   pad-only walk offers Start to every pad binding and clears them all, then still reaches
   Options with pad buttons alone.

Points 5 and 6 are in the engine as the console's `menu_selftest`
([OPTIONS_SELFTEST.CPP](../../SOURCES/OPTIONS/OPTIONS_SELFTEST.CPP)), which
[test_menu_selftest.sh](../../tests/automation/test_menu_selftest.sh) runs at two sizes with the
one column and two wide. It reads the draw record and the page tables, so no count is restated. A
problem names its page, language and font. Both need game data for the font, as the captures do.
Help may take two windows, since long help pages; three is a problem.

The pointer has a walk of its own there: from the hub down by the mouse alone, then by a finger,
which is nowhere until it presses. Every row is pointed at, clicks open the pages and step the
settings, a slider takes a drag and not a click, a chip waits and Cancel lets it be, the scroll
bar takes taps and drags, and the corner's Back, the legend's and the right button all go back.

A key another action has is asked for in every place of Keys and buttons, on both devices, with four
other actions' keys each: No and Esc change nothing, Yes does what its answer said and no more, and
the same the other way round undoes it. The answers fit in the six languages, but for those with a
key's name in them, which slide in their row when they are too long, as in 1997.

The pad-only walk goes from the hub to Keys and buttons and out again by the pad's own buttons, read
as the game reads them. Every value of More options is stepped away and back, put to its default,
and, a number, held to its ends; the renderer is left alone. `layout` holds the heads of Keys and
buttons to their chips and rows.

The legend's Clear takes a finger's tap and not the mouse's click: it does not ask, and the mouse puts
the cursor on each row it crosses on the way down to it.

The page tables and the config layout are plain data, so most of this needs no game data. The
page tables and the menu's own table can be host tests if they name settings by `lba2.cfg` key
and stay free of engine headers: every label in six languages, every row naming a setting that
exists. The settings tables cannot: three of the four live in files that pull in the engine
(`CONFIG_FILE.CPP`, `FOLLOWCAM.CPP`, `AMBIANCE.CPP`), which is why
`scripts/ci/check-settings-before.py` reads them from the source. Every setting with exactly one
entry in the menu's table is a check of that kind.
Host tests for the writer and the borrow: a written file that reads back to the same values, a
preset applied and then Undo preset giving back every value a preset sets while keeping a
player's setting changed since, a key this build does not know surviving a write, and the binding
writers persisting the player's tables while a replay has borrowed them.

## Open questions

1. Category names. The wide layout's hub uses the same ones: one concept, one name, so a
   name too long for it is shortened everywhere.
2. Settled: three rows, Texture filter, Dithered shading and Scaling, on Display and graphics,
   not one Image row (decided 2026-12-05).
3. Settled: four rows, invert and speed for the mouse and for the stick (decided 2026-12-24).
   Many a player inverts the stick and not the mouse, and the two speeds have different defaults,
   so the prototype's one row of each for both devices does not do. Invert is Off, Up/down,
   Left/right or Both, since a player told only Invert expects the turn to change too. A speed row sets the turn and
   the tilt together, and shows Custom while they differ; each has its own row on More options.
   The stick's rows dim with no gamepad connected, as all four do without the Auto camera; the
   mouse's are hidden on a phone or a console until a mouse is used. A device whose camera is
   switched off on More options has no rows.
4. Whether a category page gets its own reset, as a row or as a key in the legend.
5. Whether "Fix retail bugs" reads well to players, since "retail" is a developer's word; if it
   changes, with the M2 labels.
6. Whether the menu cursor follows rebound movement keys or the page says it does not.
7. The reference file's name, and whether it is written every run or only when the build changes.
8. Who checks the translations of the new labels.
9. Settled: the 720 and 1080 rungs stay in the resolution list, marked unfinished, until Phase 7
   (decided 2026-12-05). It is built, and the mark is gone (2026-12-31).
10. Whether a `Preset` line in an imported file takes out the player's own values for settings
    presets set, as choosing the preset in the menu does, and whether an imported key equal to
    the new base stays in the file as one the player named. Left alone, an Improved player who
    turned the Auto camera on and imports an Original file keeps the Auto camera and reads
    "Original, changed".
11. Whether the main menu and the 1997 key binding screens stop stretching the menu picture too
    (`Image_LoadStretched`), as the Options pages will.
12. Whether Reset settings changes the screen. Resolution and Fullscreen are player's settings,
    which Reset puts back, but putting them back changes the screen under the menu. The
    prototype puts it back.
13. Settled: the logo with the cc is lba2cc's game menu title. The traced outline lives in the
    repo (decided 2026-11-18), not built at load from the player's `video.hqr`. The logo belongs
    to the game's rights holders and the README says game art is not redistributable, so it
    waited on 2.21, who agreed to the menu title, and only that (Ben, on Discord, November
    2026). The outline comes in a folder of its own with a notice that the logo is 2.21's, used
    with permission and not under the GPL ([assets/logo](../../assets/logo/README.md)), and the
    README's licence section and the release's README.txt say the same. Any other use, the app
    icon among them, is asked first.
14. Settled (2026-12-22): the game menu, Load game and Save game come over as pages of this menu
    after M3, a PR each ([Order of work](#order-of-work)). That they come was
    decided 2026-11-18, and before the Menu system row (2026-12-01): a player who picks the
    new menu should not be handed back to today's game menu. Settled with it (2026-12-05): the
    Controls page could open today's key binding screens until M6, which brought its own.
15. What choosing the other preset does with a player's changes. The model it sits in (the
    maintainer, 2026-11-18): settings are a way inward, and Improved is a milestone on it. Some
    settings are a preference whatever the preset. An experimental or unpolished feature is
    off by default; once it is polished and agreed, it is on in Improved and off in Original, and
    what is in Improved is the curated modern experience. A player always has full control of
    what they land with, and does not miss what Improved gains because their file is frozen.
    That is [The chosen preset is the base](#the-chosen-preset-is-the-base): the file holds
    the preset and the player's changes. It makes a tuning value part of its feature: it
    follows the default unless the player changed it, as the feature's switch does, and is not
    a preference like a volume. What is left is the flip.
    [Choosing, undoing and resetting](#choosing-undoing-and-resetting) has choosing a preset
    take the player's changes out, tuning included, with Undo preset to get them back, while
    the glossary has every preset leave a tuning value at its default; point 3 of
    [Testing](#testing-against-the-original) waits on this question.
    The leaning (2026-11-18) is to keep a player's changes per preset: Original is clean the
    first time, and going back to Improved lands on Improved as the player left it, so comparing
    the two loses nothing. The file then holds changes per preset, and Undo preset matters
    less.
16. How the game tells a player what a new build changed, and what there is to try. An Improved
    player follows Improved as it moves, so after an update they land on values they did not
    pick, which is the cost EPmager named on #838; and an experimental feature nobody hears of
    is not tried. There is no store page and no network to lean on, the text is in six
    languages, and someone who came to play is not to be stopped on the way. Tried in the
    prototype (switch `whatsnew`, `src/whats_new.cpp`) and liked in play (the maintainer,
    2026-11-18). The notes are rows, not prose, worked out per player, in three quiet layers:
    - a gold dot after a new row's name and on the way to it (Options on the game menu, the
      category), gone once the cursor has been on the row and left it. Gold over pale cyan,
      which went into the cursor's plasma, and soft green, too near Enter's; not red or orange;
    - "What's new: Options." in the game menu's voice, on the first run of a new build, on the
      menu before a game, until What's new is opened. At 640x480 the strip's one line holds
      about 380 px before a game and 204 to 248 px in play, where nothing fits in all six
      languages; a sentence with a count needed up to 833 px;
    - a What's new page, first on Options, in three groups: now on in Improved, new settings, to
      try. Its rows are the settings, so a player turns one off there. Options still opens on
      the preset row. A run that starts with something unseen keeps the row for that session;
      the next run that starts with nothing unseen leaves Options as it always was.

    A fresh install sees none of it; bug fixes stay in README.txt and the changelog. Open:
    whether on a later run the row moves to the bottom of Options or into Advanced and reset.

    How it would be tracked (proposed, 2026-11-18). What the build knows: each row of lba2cc's
    settings tables, More options' console settings included, carries `since`, the release it
    came in, and where Improved turned it on, the release that did; experimental is already
    there. The page and its groups are worked out from them, and a check fails a row added
    after this lands with no `since`, or one later than the build. What the game keeps about
    the player: `LastBuildRun`, the release news is counted from, and `NewSeen`, what was seen
    since. A fresh install is one with no `lba2.cfg` in the profile: `LastBuildRun` is set to
    this release and nothing is new. A file without `LastBuildRun` is from before the tracking
    (decided 2026-12-01): its news counts from the first release that tracks, so a player who
    updates sees every row whose `since` is that release or later. A run that starts with
    nothing unseen moves it to this release and empties `NewSeen`. Whether the row is offered
    this session and whether the line had its run are the running game's, never written. So
    news a player never looks at adds up across updates; a build compares by its release
    number, so `0.13.3-dev` counts as 0.13.3 and dev builds of one release do not tell each
    other's news; an older build ignores both keys.
17. Whether `lba2.cfg` as one file of `Key: value` lines still carries what is asked of it.
    Questions 15 and 16 would add a player's changes per preset, the build they last ran and
    what they have seen, beside the settings, the bindings and `LastSave`: the file is
    becoming a small database, and the settings table a list of feature switches with a
    history. Whether that stays one file, becomes several, or a database such as SQLite, and
    what a file written by an older or a newer build reads as, is to be thought through with
    [The config file](#the-config-file). Question 16 needs two keys of what the game keeps about
    the player (`LastBuildRun`, `NewSeen`). A way to
    think of it (2026-11-18): the pressure is less the file's size than that it holds kinds
    of data with different lifetimes, what the player owns, edits and shares, and what the
    game keeps about the player, so where that line falls comes before the choice of store.
18. Whether pad bindings are kept per kind of pad (Xbox, PlayStation, Nintendo) or per device,
    and how a pad finds its own. Which button confirms already differs by device
    ([Controls](#controls)), and SDL reports a pad's type and an id for it. Today's pad table is
    what every pad starts from, so no binding a player has moves. Keys and
    buttons and readable names (#61) no longer wait for it (decided 2026-12-24).
19. Where the Menu system row goes in today's menu. Settled 2026-12-24: on Options, as its last
    row. It is where a player looks for the menu itself, and it keeps Display's last row. In the
    new menu it is the last row of Language and interface.
20. How Display and graphics offers the GPU renderers' settings. The software renderer's Texture
    filter, Dithered shading and Scaling do nothing under a GPU renderer, which has its own:
    `gpu_texfilter`, one flag for both texture smoothing and stretching, and `quality`, the
    render scale. For now the page has the Renderer row below Resolution, the three rows are
    hidden while a GPU renderer draws, and the GPU renderers' own settings stay on More options
    while they are experimental (decided 2026-12-05). When they are offered to players, either
    each renderer's own rows show under Renderer, or the GPU renderers learn to honour the
    software rows.

## Not in this plan

The inventory, holomap, dialogue and HUD. They share the drawing parts and would follow the
same scale rule, but each is its own piece of work.
