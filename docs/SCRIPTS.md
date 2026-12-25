# Life and Track scripts

Every object in a scene carries two bytecode scripts. **Track** (`TM_*`) is the
legs: it plays animations, walks to points and waits. **Life** (`LM_*`) is the
brain: it tests the game state with conditions (`LF_*`) and acts on it,
including switching the object's Track. `DoTrack` (`SOURCES/GERETRAK.CPP`) and
`DoLife` (`SOURCES/GERELIFE.CPP`) run them once per object per frame.

Adeline compiled the scripts with an external tool, `COMPILATOR`, which did not
ship. This page describes the compiled form, read off the interpreter.
[`scripts/dev/scene_disasm.py`](../scripts/dev/scene_disasm.py) turns it into
text and [`scripts/dev/scene_asm.py`](../scripts/dev/scene_asm.py) turns the text
back into a `SCENE.HQR` the game runs; see [Editing a script](#editing-a-script) and
[Adding an object](#adding-an-object).
[`scripts/dev/scene_lint.py`](../scripts/dev/scene_lint.py) looks for mistakes in the
scripts; see [Warnings](#warnings). They are Phases 0 to 4 of
[#181](https://github.com/LBALab/lba2-classic-community/issues/181), but for an `#include`
in the text and one command in place of the three.

```sh
scripts/dev/scene_disasm.py <data>/SCENE.HQR --cube 0             # one cube's objects and their scripts
scripts/dev/scene_disasm.py <data>/SCENE.HQR --check              # decode and verify all of them
scripts/dev/scene_disasm.py <data>/SCENE.HQR --find LM_PCX TM_LOOP
scripts/dev/scene_disasm.py <data>/SCENE.HQR --sweep              # what --check can catch
scripts/dev/scene_disasm.py --table                               # the tables below
scripts/dev/scene_asm.py <data>/SCENE.HQR --cube 0 cube0.txt -o NEW.HQR
scripts/dev/scene_asm.py <data>/SCENE.HQR --check                 # every scene to text and back
scripts/dev/scene_lint.py <data>/SCENE.HQR                        # what looks wrong in all of them
```

`--game lba1` reads LBA1's scenes instead; see [LBA1](#lba1).

## Where the scripts are

`SCENE.HQR` entry `N + 1` is cube `N`; entry 0 holds the size of the largest
scene. `LoadScene` (`SOURCES/DISKFUNC.CPP`) reads an entry in this order, all
little-endian:

| Bytes | Field |
|---|---|
| 6 | `Island`, `CurrentCubeX`, `CurrentCubeY`, `ShadowLevel`, `ModeLabyrinthe`, `CubeMode` (s8 each) |
| 1 | a count `LoadScene` reads and does not use |
| 4 | `AlphaLight`, `BetaLight` (s16) |
| 40 | four ambient samples, five s16 each (sample, repeat, random, frequency, volume) |
| 4 | `SecondMin`, `SecondEcart` (s16) |
| 1 | `CubeJingle` |
| 6 | hero start X, Y, Z (s16) |
| 2 + n | hero Track: u16 length, then the script |
| 2 + n | hero Life: u16 length, then the script |
| 2 | `NbObjets`, counting the hero |

Each object after the hero then has its [record](#an-objects-record), 38 bytes or 44,
then its Track and its Life, each a u16 length and the script. After the objects:

| Bytes | Field |
|---|---|
| 4 | `Checksum` (u32), another number in each shipped scene. The engine only compares it: a save whose number is another starts the scene afresh ([SAVEGAME.md](SAVEGAME.md#checksum-scenestartx-and-flaginit)) |
| 2 + 60n | zones: a u16 count, then 60 bytes each |
| 2 + 12n | track points: a u16 count, then X Y Z s32 each |
| 4 + 4n | patches: a u32 count, then a size and an offset (s16 each) of script bytes a save keeps |

The **patches** are where the interpreters write into the scripts as they run (see
"Runtime state" below), as offsets from the start of the entry. In all 222 scenes
the table is exactly these places, in the order of the scripts: in Track, the
timers of the four `WAIT_NB_SECOND` and `WAIT_NB_DIZIEME` forms, the counter of
`WAIT_NB_ANIM`, the state of `ANGLE_RND` and `FACE_TWINSEN`, and `ANGLE`'s own
angle, whose top bit marks a turn begun; in Life, the opcode byte of `SWIF` and
`ONEIF`. A script that changes length moves every patch behind it. `scene_asm.py`
writes the table by the same rule, and gives one to the counter of `LOOP`, which no
shipped script uses.

Life and Track come only from here: `LoadScene` is the one place that points an
object at its scripts. Two other compiled command streams live in `RESS.HQR`:

- **Impact scripts**, entry 47 (`RESS_IMPACT`): the effects a hit or explosion
  spawns, run by `DoImpact` (`SOURCES/IMPACT.CPP`). See
  [IMPACT_SCRIPTS.md](IMPACT_SCRIPTS.md) and `scripts/dev/impact_disasm.py`.
- **Animation actions**, in the object sheets of entry 44 (`RESS_FILE3D`): each
  sheet lists an object's bodies and animations, and each animation carries
  commands (`F_HIT`, `F_SAMPLE`, `F_THROW`, `F_IMPACT` and others) fired on given
  frames by `GereAnimAction` (`SOURCES/FICHE.CPP`). Nothing decodes these yet.

### An object's record

What an object is when the scene starts, in this order in the file. The names are the
fields in the listing. The last column is what a new object gets for a field its text
leaves out, which is what most shipped objects have.

| Field | Bytes | In the engine | What it is | Left out |
|---|---|---|---|---|
| `flags` | u32 | `Flags` | what it collides with and how it is drawn, by the names under `/* Flags */` in `COMMON.H` | needed |
| `sheet` | s16 | `IndexFile3D` | its bodies and animations: a number in `RESS_FILE3D`. A sprite has -1 | needed, but for a sprite |
| `body` | u8 | `GenBody` | the body, a number in the sheet. 255 is none | 0 |
| `anim` | u16 | `GenAnim` | the animation it starts with, a number in the sheet | 0 |
| `sprite` | s16 | `Sprite` | with `SPRITE_3D`, its picture: up to 99 in `SPRIRAW.HQR`, from 100 in `SPRITES.HQR`, with `ANIM_3DS` as well in `ANIM3DS.HQR` | needed for a sprite |
| `x` `y` `z` | s16 each | `Obj.X` to `Obj.Z` | where it starts. A brick is 512 wide and 256 high | needed |
| `force` | u8 | `HitForce` | how hard a sprite hits what it runs into | 0 |
| `options` | s16 | `OptionFlags` | what it may leave when it is beaten, by the names `EXTRA_GIVE_*` | 0 |
| `beta` | s16 | `Obj.Beta` | which way it faces: 0 is +z, 1024 +x, 4096 a full turn | 0 |
| `srot` | s16 | `SRot` | how long a quarter turn takes, in fiftieths of a second. For a sprite, its speed | 40, a sprite 0 |
| `move` | u8 | `Move` | as `SET_DIR` sets it | `NO_MOVE` |
| `info` `info1` `info2` `info3` | s16 each | `Info` to `Info3` | by the move and the flags: the clip box of a door (`SPRITE_CLIP`), or in `info3` the object `FOLLOW` and `SAME_XZ` go by and the track point `CIRCLE` goes round | -1 |
| `bonus` | s16 | `NbBonus` | how much of it `options` gives | 0 |
| `colour` | u8 | `CoulObj` | the colour it speaks in, 0 to 15 | 0 |
| `num3ds` `fps` | u32, s16 | `Coord.A3DS.Num`, `SizeSHit` | in the file with `ANIM_3DS` only: the animation in `ANIM3DS.HQR` and its speed | needed with `ANIM_3DS` |
| `armure` | u8 | `Armure` | the force it takes to hurt it. From 51 on nothing does, though it is still hit | 51 |
| `life` | u8 | `LifePoint` | its life points | 255 |

The hero has none. His `x`, `y` and `z` in the listing are where the scene starts him.

## Encoding

A script is a sequence of instructions: one opcode byte, then its operands, all
little-endian. Every shipped script ends with `END`, and `END` appears nowhere
else.

- **Jumps are absolute.** A Life jump is an s16 offset from the start of the
  object's own Life script (`PtrPrg = PtrLife + offset`); a Track jump
  (`TM_GOTO`, `TM_LOOP`) is an s16 offset into its own Track. `IF`, `AND_IF`,
  `SWIF`, `ONEIF` jump when the condition fails; `OR_IF` jumps when it holds.
- **Cross-object offsets** are byte offsets too. `SET_TRACK` takes an offset
  into the object's own Track; `SET_TRACK_OBJ` and `SET_COMPORTEMENT_OBJ` take
  an object number and an offset into that object's Track or Life. Every
  shipped `SET_TRACK` points at a `TM_LABEL` (9,035 of 9,035 in the GOG data).
- **A condition** is a function byte (`LF_*`), a u8 parameter for the functions
  that take one, then a test byte (`LT_*`: `==`, `>`, `<`, `>=`, `<=`, `!=`) and
  the value to compare with. The value is 1 byte or 2 depending on the function
  (the `TypeAnswer` `DoFuncLife` sets); see the table below.
- **`SWITCH`** evaluates a function without a test. Each `CASE` and `OR_CASE`
  carries a jump and a test whose value has the width of the switch's function.
  The switch state (`ExeSwitch`) is one slot per object, not a stack, so after a
  nested switch ends, the outer switch's remaining cases compare at the *inner*
  switch's width. The compiled bytes follow the same rule: cubes 196, 197 and
  200 have such cases, and 197 and 200 do not decode if a stack is assumed.
- **`SET_DIR` and `SET_DIR_OBJ`** take one more byte, the followed object or
  track point, when the move is `FOLLOW`, `SAME_XZ`, `SAME_XZ_BETA`, `CIRCLE` or
  `CIRCLE2` (`AdjustDirObject`).
- **Strings**: `LM_PLAY_ACF` and `TM_PLAY_ACF` take a zero-terminated name.
  Nothing else in Life or Track has a variable length.
- **Runtime state lives in the script.** `SWIF` rewrites itself to `SNIF` and back,
  and `ONEIF` to `NEVERIF`, so the shipped data holds only `SWIF` and `ONEIF`. The
  Track timers (`WAIT_NB_SECOND`, `WAIT_NB_DIZIEME` and their `_RND` forms) keep
  4 bytes of timer after their count, `WAIT_NB_ANIM` a counter, `LOOP` a live
  counter, `ANGLE_RND` and `FACE_TWINSEN` a state word. A script read back from
  memory can differ from the file there.
- `LM_COMPORTEMENT` (a behaviour's start, one operand byte the interpreter skips)
  does not occur in the shipped data, and `LM_REM`, `LM_NOP`, `LM_ENDIF`,
  `LM_SPY`, `LM_DEBUG`, `LM_DEBUG_OBJ` have no case in `DoLife` and do not occur
  either.

## Editing a script

```sh
scripts/dev/scene_disasm.py SCENE.HQR --cube 0 > cube0.txt
# edit cube0.txt
scripts/dev/scene_asm.py SCENE.HQR --cube 0 cube0.txt -o NEW.HQR
```

Then run the game with the new file as `SCENE.HQR` in a copy of the game data. The
text is the disassembler's listing:

```
GARDEN = 1

== object 0  track 44 bytes  life 366 bytes
-- record
  x=10496 y=2048 z=4352
-- track
L_0027:
     27  LABEL label=1
     29  ANIM anim=GEN_ANIM_MARCHE
     32  GOTO_POINT point=0
         GOTO_POINT point=GARDEN
```

- One instruction to a line, its operands in the order and form the listing has
  them; the [tables](#opcode-tables) list them all. The number in front is where
  the instruction was. It is ignored, so a new line needs none, and so are the
  sizes in the `==` lines. `;` starts a comment.
- A place in a script is a label on a line of its own, `L_0027:` or any other
  word. Jumps name one in their own script. `SET_TRACK`, `SET_TRACK_OBJ` and
  `SET_COMPORTEMENT_OBJ` name one in the Track or Life they hand over to.
  `LABEL label=1` is something else: the number `LF_L_TRACK` reads back, which a
  Track may use twice.
- An operand is a number or a [name](#names) for one.
- A script left out of the text stays as the scene has it and still follows the
  labels of the ones that are there, so `== object 0`, `-- track` and the
  instructions make a whole file. It is an error to leave out a label that another
  script names.
- Under `-- record` stand the fields of the object's [record](#an-objects-record), any
  number to a line and in any order. One the text leaves out stays as it is. `|` joins
  flags: `flags=CHECK_ZONE|OBJ_FALLABLE`.
- What is wrong is reported with its line, all of it at once, and no file is
  written. What only looks wrong is a [warning](#warnings), and the file is.

The assembler moves what hangs on the objects: their count, jumps, the offsets handed
between scripts, the lengths, the patches, and entry 0 when the scene is now the largest.
The scene is stored uncompressed, which the engine reads as well; the other entries
keep their bytes.

- **Saves.** A save holds offsets into the scripts of the scene it was made in. A
  scene whose objects change gets a new `Checksum`, so an older save made there
  starts it afresh, from the scene's own start position, and does not go on in the
  middle of another instruction. The same text always gives the same number.
- **Fixes to retail scripts** (`SOURCES/RETAILSCRIPT.CPP`) find their instruction
  by object, offset and bytes. An edit that moves it leaves that fix off.
- **Limits.** A script is 32,767 bytes at most, a scene has 500 patches at most, and
  they have to lie in its first 32,768 bytes. The largest shipped ones are 1,731,
  317 and 20,447 (the whole scene). A scene has 100 objects at most, the hero among
  them; the fullest shipped one has 66.
- Zones and points cannot be added or changed, and LBA1's scenes can only be read.

### Adding an object

An object with the number after the scene's last is a new one. The numbers have to go on
without a gap, since scripts name objects by them, and for the same reason none can be
taken out. Object 1 is the Meca-Penguin's place in every scene.

This one is a guest in Twinsen's house. Once Zoe has gone out he walks to and fro between
two of the scene's track points. He stops to greet Twinsen when Twinsen speaks to him, and
complains when Twinsen hits him:

```
; guest.txt
GUEST_HIT = 70  ; a cube variable no script of the scene uses

== object 6
-- record
  flags=CHECK_OBJ_COL|CHECK_BRICK_COL|CHECK_ZONE|OBJ_FALLABLE
  sheet=103 colour=13 x=9000 y=2048 z=2800 beta=1024
-- track
walk:
  LABEL label=1
  ANIM anim=GEN_ANIM_MARCHE
  GOTO_POINT point=2
  GOTO_POINT point=3
  GOTO to walk
turn:
  LABEL label=2
  ANIM anim=GEN_ANIM_RIEN
  FACE_TWINSEN state=-1
  LABEL label=3
  STOP
  END
-- life
  IF VAR_GAME(FLAG_SCAPHANDRE) >= 2 else wait  ; Zoe has gone out
  SET_TRACK track walk
  SET_COMPORTEMENT life stroll
wait:
  END_COMPORTEMENT
stroll:
  SWIF ACTION == 1 else hit
  IF DISTANCE(0) < 1200 else hit
  SET_TRACK track turn
  SET_COMPORTEMENT life greet
hit:
  IF HIT_BY == 0 else on
  ADD_VAR_CUBE var=GUEST_HIT value=1
  MESSAGE text=41
on:
  END_COMPORTEMENT
greet:
  IF L_TRACK == 3 else turning  ; he faces Twinsen
  MESSAGE_OBJ obj=0 text=100
  MESSAGE text=600
  SET_TRACK track walk
  SET_COMPORTEMENT life stroll
turning:
  END_COMPORTEMENT
  END
```

```sh
scripts/dev/scene_asm.py <data>/SCENE.HQR --cube 0 guest.txt -o NEW.HQR
```

- **The number** is one more than the last `== object` line of the listing has.
- **The flags** here are those of somebody who walks: he bumps into others and into
  walls, sets off zones and falls. `SPRITE_3D` makes an object a picture instead of a body.
- **The sheet** is what he looks like. The quickest way to one is another scene's listing:
  find an object there and take its `sheet` and `body`. A sheet has the animations its
  shipped objects need, and the assembler warns of one it does not have.
- **The place.** The listing's `; points` lines have the scene's track points, where its
  own objects walk. In the game the [console](CONSOLE.md)'s `status` shows where Twinsen
  stands.
- **The Track** does not start by itself: the Life sets it. `walk` never ends and needs no
  wait, since it goes between two points.
- **The Life** runs once a frame, from the start of its behaviour to `END_COMPORTEMENT`.
  `SET_COMPORTEMENT` says where it starts from the next frame on. `SWIF` is true only in
  the frame its condition becomes so, `IF` in each. Object 0 is Twinsen. `L_TRACK` is the
  last `LABEL` the Track has passed.
- **The texts** are the island's own, by their numbers in `TEXT.HQR`. For the first island
  `scripts/dev/text_dump.py <data>/TEXT.HQR --bank 000` lists them. He speaks in his
  record's `colour`.

### Names

The listing has the engine's name where a number has one, and the assembler takes
either. The tools read the names from `SOURCES/COMMON.H` and `SOURCES/DEFINES.H` each
time they run, so a new `#define` there is a name here.

| Names | Stand for |
|---|---|
| `FLAG_*` | game variables, of which 0 to 39 are the inventory's slots and the weapons in it: `VAR_GAME(FLAG_CHAPTER)`, `FOUND_OBJECT item=FLAG_GAZOGEM` |
| `C_*` | the hero's behaviours: `COMPORTEMENT_HERO comportement=C_NORMAL` |
| `GEN_ANIM_*` | the animations most objects have |
| `GEN_BODY_*`, `NO_BODY` | the hero's bodies. The listing leaves another object's as numbers, which mean something else in each sheet |
| `MOVE_*`, without the prefix, and `NO_MOVE` | what `SET_DIR` sets: `move=FOLLOW` |

Where the headers have two names for a number, the listing has the first one. Magic
levels, samples, points, zones, texts and most game variables have no name there.
`--numbers` gives the listing without names, which assembles to the same bytes.

A text has names of its own as well. A line `GARDEN = 1` makes one, for any operand
below it: `point=GARDEN`, `COL_OBJ(GUARD) == GUARD`, `text=HELLO`. It has to be a
new word: neither a name in the text already nor one of the engine's above.

### Warnings

`scene_asm.py` warns of what an edit adds to a scene that looks like a mistake, and
writes the file all the same:

```
cube0.txt:21: warning: GOTO_POINT: there is no track point 12, the scene has 0 to 7
```

`scene_lint.py` gives the same warnings for the scenes as they are, one or all of
them. It warns of

- a number of something that is not there: an object, track point, cube variable,
  inventory slot or Track label, a zone of the type the instruction works on, a
  sample, a film, a text of the scene's island, or an animation or body the object's
  sheet does not have, for which the engine takes number 0. In a comparison only `==`
  and `!=` count, since `<` and `>` work with any number
- a body over 127 in a comparison. Scripts compare it as a signed byte and the
  engine keeps an unsigned one, so the two are never equal
- a cube variable the scene tests and never sets
- instructions nothing gets to, behind an end or a jump, and behaviours and Track
  labels no script goes to. An object whose Life begins with `SUICIDE` or `END_LIFE`
  counts as switched off, and nothing is said of the rest of it
- a loop that hangs the game. Track goes on in the same frame until an instruction
  waits, and `GOTO_POINT` and `ANGLE` do not wait for a point or an angle the object
  has already: a loop needs two different ones, or something else to wait for. Life
  never waits, so a jump back needs a way out
- in a record, the same numbers, a sheet or sprite that is not there, a start outside the
  scene, no life points, a bit the engine has no flag for, and `SPRITE_CLIP` or `ANIM_3DS`
  without `SPRITE_3D`

What the script cannot get to is not looked at any further. The samples, films, texts
and sheets come from `SAMPLES.HQR`, `RESS.HQR` and `TEXT.HQR` beside `SCENE.HQR`; what
needs a file that is not there is left out.

## Opcode tables

Generated by `scene_disasm.py --table`. Track sizes agree between `DoTrack` and
`SearchOffsetTrack`.

### Life opcodes

| Code | Opcode | Operands |
|---|---|---|
| 0 | `LM_END` | none |
| 2 | `LM_SNIF` | `cond` condition, `else` s16 Life offset |
| 3 | `LM_OFFSET` | `to` s16 Life offset |
| 4 | `LM_NEVERIF` | `cond` condition, `to` s16 Life offset |
| 10 | `LM_PALETTE` | `palette` u8 |
| 11 | `LM_RETURN` | none |
| 12 | `LM_IF` | `cond` condition, `else` s16 Life offset |
| 13 | `LM_SWIF` | `cond` condition, `else` s16 Life offset |
| 14 | `LM_ONEIF` | `cond` condition, `else` s16 Life offset |
| 15 | `LM_ELSE` | `to` s16 Life offset |
| 17 | `LM_BODY` | `body` u8 |
| 18 | `LM_BODY_OBJ` | `obj` u8, `body` u8 |
| 19 | `LM_ANIM` | `anim` u16 |
| 20 | `LM_ANIM_OBJ` | `obj` u8, `anim` u16 |
| 21 | `LM_SET_CAMERA` | `zone` u8, `on` u8 |
| 22 | `LM_CAMERA_CENTER` | `quarter` u8 |
| 23 | `LM_SET_TRACK` | `track` s16 |
| 24 | `LM_SET_TRACK_OBJ` | `obj` u8, `track` s16 |
| 25 | `LM_MESSAGE` | `text` s16 |
| 26 | `LM_FALLABLE` | `on` u8 |
| 27 | `LM_SET_DIR` | `move` move |
| 28 | `LM_SET_DIR_OBJ` | `obj` u8, `move` move |
| 29 | `LM_CAM_FOLLOW` | `obj` u8 |
| 30 | `LM_COMPORTEMENT_HERO` | `comportement` u8 |
| 31 | `LM_SET_VAR_CUBE` | `var` u8, `value` u8 |
| 32 | `LM_COMPORTEMENT` | `num` u8 |
| 33 | `LM_SET_COMPORTEMENT` | `life` s16 Life offset |
| 34 | `LM_SET_COMPORTEMENT_OBJ` | `obj` u8, `life` s16 |
| 35 | `LM_END_COMPORTEMENT` | none |
| 36 | `LM_SET_VAR_GAME` | `var` u8, `value` s16 |
| 37 | `LM_KILL_OBJ` | `obj` u8 |
| 38 | `LM_SUICIDE` | none |
| 39 | `LM_USE_ONE_LITTLE_KEY` | none |
| 40 | `LM_GIVE_GOLD_PIECES` | `count` s16 |
| 41 | `LM_END_LIFE` | none |
| 42 | `LM_STOP_L_TRACK` | none |
| 43 | `LM_RESTORE_L_TRACK` | none |
| 44 | `LM_MESSAGE_OBJ` | `obj` u8, `text` s16 |
| 45 | `LM_INC_CHAPTER` | none |
| 46 | `LM_FOUND_OBJECT` | `item` u8 |
| 47 | `LM_SET_DOOR_LEFT` | `dist` s16 |
| 48 | `LM_SET_DOOR_RIGHT` | `dist` s16 |
| 49 | `LM_SET_DOOR_UP` | `dist` s16 |
| 50 | `LM_SET_DOOR_DOWN` | `dist` s16 |
| 51 | `LM_GIVE_BONUS` | `keep` u8 |
| 52 | `LM_CHANGE_CUBE` | `cube` u8 |
| 53 | `LM_OBJ_COL` | `on` u8 |
| 54 | `LM_BRICK_COL` | `mode` u8 |
| 55 | `LM_OR_IF` | `cond` condition, `then` s16 Life offset |
| 56 | `LM_INVISIBLE` | `on` u8 |
| 57 | `LM_SHADOW_OBJ` | `obj` u8, `on` u8 |
| 58 | `LM_POS_POINT` | `point` u8 |
| 59 | `LM_SET_MAGIC_LEVEL` | `level` u8 |
| 60 | `LM_SUB_MAGIC_POINT` | `points` u8 |
| 61 | `LM_SET_LIFE_POINT_OBJ` | `obj` u8, `points` u8 |
| 62 | `LM_SUB_LIFE_POINT_OBJ` | `obj` u8, `points` u8 |
| 63 | `LM_HIT_OBJ` | `obj` u8, `force` u8 |
| 64 | `LM_PLAY_ACF` | `name` string |
| 65 | `LM_ECLAIR` | `duration` u8 |
| 66 | `LM_INC_CLOVER_BOX` | none |
| 67 | `LM_SET_USED_INVENTORY` | `item` u8 |
| 68 | `LM_ADD_CHOICE` | `text` s16 |
| 69 | `LM_ASK_CHOICE` | `text` s16 |
| 70 | `LM_INIT_BUGGY` | `mode` u8 |
| 71 | `LM_MEMO_ARDOISE` | `num` u8 |
| 72 | `LM_SET_HOLO_POS` | `pos` u8 |
| 73 | `LM_CLR_HOLO_POS` | `pos` u8 |
| 74 | `LM_ADD_FUEL` | `fuel` u8 |
| 75 | `LM_SUB_FUEL` | `fuel` u8 |
| 76 | `LM_SET_GRM` | `zone` u8, `on` u8 |
| 77 | `LM_SET_CHANGE_CUBE` | `zone` u8, `on` u8 |
| 78 | `LM_MESSAGE_ZOE` | `text` s16 |
| 79 | `LM_FULL_POINT` | none |
| 80 | `LM_BETA` | `beta` s16 |
| 81 | `LM_FADE_TO_PAL` | `palette` u8 |
| 82 | `LM_ACTION` | none |
| 83 | `LM_SET_FRAME` | `frame` u8 |
| 84 | `LM_SET_SPRITE` | `sprite` s16 |
| 85 | `LM_SET_FRAME_3DS` | `frame` u8 |
| 86 | `LM_IMPACT_OBJ` | `obj` u8, `impact` u16, `dy` s16 |
| 87 | `LM_IMPACT_POINT` | `point` u8, `impact` u16 |
| 88 | `LM_ADD_MESSAGE` | `text` s16 |
| 89 | `LM_BULLE` | `on` u8 |
| 90 | `LM_NO_CHOC` | `on` u8 |
| 91 | `LM_ASK_CHOICE_OBJ` | `obj` u8, `text` s16 |
| 92 | `LM_CINEMA_MODE` | `on` u8 |
| 93 | `LM_SAVE_HERO` | none |
| 94 | `LM_RESTORE_HERO` | none |
| 95 | `LM_ANIM_SET` | `anim` u16 |
| 96 | `LM_PLUIE` | `duration` u8 |
| 97 | `LM_GAME_OVER` | none |
| 98 | `LM_THE_END` | none |
| 99 | `LM_ESCALATOR` | `zone` u8, `on` u8 |
| 100 | `LM_PLAY_MUSIC` | `music` u8 |
| 101 | `LM_TRACK_TO_VAR_GAME` | `var` u8 |
| 102 | `LM_VAR_GAME_TO_TRACK` | `var` u8 |
| 103 | `LM_ANIM_TEXTURE` | `on` u8 |
| 104 | `LM_ADD_MESSAGE_OBJ` | `obj` u8, `text` s16 |
| 105 | `LM_BRUTAL_EXIT` | none |
| 107 | `LM_ECHELLE` | `zone` u8, `on` u8 |
| 108 | `LM_SET_ARMURE` | `armure` s8 |
| 109 | `LM_SET_ARMURE_OBJ` | `obj` u8, `armure` s8 |
| 110 | `LM_ADD_LIFE_POINT_OBJ` | `obj` u8, `points` u8 |
| 111 | `LM_STATE_INVENTORY` | `item` u8, `body` u8 |
| 112 | `LM_AND_IF` | `cond` condition, `else` s16 Life offset |
| 113 | `LM_SWITCH` | `func` condition, no test |
| 114 | `LM_OR_CASE` | `then` s16 Life offset, `test` test |
| 115 | `LM_CASE` | `next` s16 Life offset, `test` test |
| 116 | `LM_DEFAULT` | none |
| 117 | `LM_BREAK` | `to` s16 Life offset |
| 118 | `LM_END_SWITCH` | none |
| 119 | `LM_SET_HIT_ZONE` | `zone` u8, `force` u8 |
| 120 | `LM_SAVE_COMPORTEMENT` | none |
| 121 | `LM_RESTORE_COMPORTEMENT` | none |
| 122 | `LM_SAMPLE` | `sample` s16 |
| 123 | `LM_SAMPLE_RND` | `sample` s16 |
| 124 | `LM_SAMPLE_ALWAYS` | `sample` s16 |
| 125 | `LM_SAMPLE_STOP` | `sample` s16 |
| 126 | `LM_REPEAT_SAMPLE` | `sample` s16, `repeat` u8 |
| 127 | `LM_BACKGROUND` | `on` u8 |
| 128 | `LM_ADD_VAR_GAME` | `var` u8, `value` s16 |
| 129 | `LM_SUB_VAR_GAME` | `var` u8, `value` s16 |
| 130 | `LM_ADD_VAR_CUBE` | `var` u8, `value` u8 |
| 131 | `LM_SUB_VAR_CUBE` | `var` u8, `value` u8 |
| 133 | `LM_SET_RAIL` | `zone` u8, `on` u8 |
| 134 | `LM_INVERSE_BETA` | none |
| 135 | `LM_NO_BODY` | none |
| 136 | `LM_ADD_GOLD_PIECES` | `count` s16 |
| 137 | `LM_STOP_L_TRACK_OBJ` | `obj` u8 |
| 138 | `LM_RESTORE_L_TRACK_OBJ` | `obj` u8 |
| 139 | `LM_SAVE_COMPORTEMENT_OBJ` | `obj` u8 |
| 140 | `LM_RESTORE_COMPORTEMENT_OBJ` | `obj` u8 |
| 144 | `LM_POPCORN` | none |
| 145 | `LM_FLOW_POINT` | `point` u8, `flow` u8 |
| 146 | `LM_FLOW_OBJ` | `obj` u8, `flow` u8 |
| 147 | `LM_SET_ANIM_DIAL` | `anim` u16 |
| 148 | `LM_PCX` | `pcx` u8, `effect` u8 |
| 149 | `LM_END_MESSAGE` | none |
| 150 | `LM_END_MESSAGE_OBJ` | `obj` u8 |
| 151 | `LM_PARM_SAMPLE` | `decalage` s16, `volume` u8, `frequence` s16 |
| 152 | `LM_NEW_SAMPLE` | `sample` s16, `decalage` s16, `volume` u8, `frequence` s16 |
| 153 | `LM_POS_OBJ_AROUND` | `obj` u8, `around` u8 |
| 154 | `LM_PCX_MESS_OBJ` | `pcx` u8, `effect` u8, `obj` u8, `text` s16 |

### Track opcodes

| Code | Opcode | Operands |
|---|---|---|
| 0 | `TM_END` | none |
| 1 | `TM_NOP` | none |
| 2 | `TM_BODY` | `body` u8 |
| 3 | `TM_ANIM` | `anim` u16 |
| 4 | `TM_GOTO_POINT` | `point` u8 |
| 5 | `TM_WAIT_ANIM` | none |
| 6 | `TM_LOOP` | `count` u8, `counter` u8, `to` s16 Track offset |
| 7 | `TM_ANGLE` | `beta` s16 |
| 8 | `TM_POS_POINT` | `point` u8 |
| 9 | `TM_LABEL` | `label` u8 |
| 10 | `TM_GOTO` | `to` s16 Track offset |
| 11 | `TM_STOP` | none |
| 12 | `TM_GOTO_SYM_POINT` | `point` u8 |
| 13 | `TM_WAIT_NB_ANIM` | `count` u8, `counter` u8 |
| 14 | `TM_SAMPLE` | `sample` s16 |
| 15 | `TM_GOTO_POINT_3D` | `point` u8 |
| 16 | `TM_SPEED` | `speed` s16 |
| 17 | `TM_BACKGROUND` | `on` u8 |
| 18 | `TM_WAIT_NB_SECOND` | `seconds` u8, `timer` u32 |
| 19 | `TM_NO_BODY` | none |
| 20 | `TM_BETA` | `beta` s16 |
| 21 | `TM_OPEN_LEFT` | `dist` s16 |
| 22 | `TM_OPEN_RIGHT` | `dist` s16 |
| 23 | `TM_OPEN_UP` | `dist` s16 |
| 24 | `TM_OPEN_DOWN` | `dist` s16 |
| 25 | `TM_CLOSE` | none |
| 26 | `TM_WAIT_DOOR` | none |
| 27 | `TM_SAMPLE_RND` | `sample` s16 |
| 28 | `TM_SAMPLE_ALWAYS` | `sample` s16 |
| 29 | `TM_SAMPLE_STOP` | `sample` s16 |
| 30 | `TM_PLAY_ACF` | `name` string |
| 31 | `TM_REPEAT_SAMPLE` | `repeat` s16 |
| 32 | `TM_SIMPLE_SAMPLE` | `sample` s16 |
| 33 | `TM_FACE_TWINSEN` | `state` s16 |
| 34 | `TM_ANGLE_RND` | `beta` s16, `state` s16 |
| 35 | `TM_REM` | none |
| 36 | `TM_WAIT_NB_DIZIEME` | `tenths` u8, `timer` u32 |
| 37 | `TM_DO` | none |
| 38 | `TM_SPRITE` | `sprite` s16 |
| 39 | `TM_WAIT_NB_SECOND_RND` | `seconds` u8, `timer` u32 |
| 40 | `TM_AFF_TIMER` | none |
| 41 | `TM_SET_FRAME` | `frame` u8 |
| 42 | `TM_SET_FRAME_3DS` | `frame` u8 |
| 43 | `TM_SET_START_3DS` | `frame` u8 |
| 44 | `TM_SET_END_3DS` | `frame` u8 |
| 45 | `TM_START_ANIM_3DS` | `fps` u8 |
| 46 | `TM_STOP_ANIM_3DS` | none |
| 47 | `TM_WAIT_ANIM_3DS` | none |
| 48 | `TM_WAIT_FRAME_3DS` | `frame` u8 |
| 49 | `TM_WAIT_NB_DIZIEME_RND` | `tenths` u8, `timer` u32 |
| 50 | `TM_DECALAGE` | `decalage` s16 |
| 51 | `TM_FREQUENCE` | `frequence` s16 |
| 52 | `TM_VOLUME` | `volume` u8 |

### Conditions

| Code | Condition | Parameter | Compared as |
|---|---|---|---|
| 0 | `LF_COL` | none | s8 |
| 1 | `LF_COL_OBJ` | `obj` u8 | s8 |
| 2 | `LF_DISTANCE` | `obj` u8 | s16 |
| 3 | `LF_ZONE` | none | s8 |
| 4 | `LF_ZONE_OBJ` | `obj` u8 | s8 |
| 5 | `LF_BODY` | none | s8 |
| 6 | `LF_BODY_OBJ` | `obj` u8 | s8 |
| 7 | `LF_ANIM` | none | s16 |
| 8 | `LF_ANIM_OBJ` | `obj` u8 | s16 |
| 9 | `LF_L_TRACK` | none | u8 |
| 10 | `LF_L_TRACK_OBJ` | `obj` u8 | u8 |
| 11 | `LF_VAR_CUBE` | `var` u8 | u8 |
| 12 | `LF_CONE_VIEW` | `obj` u8 | s16 |
| 13 | `LF_HIT_BY` | none | s8 |
| 14 | `LF_ACTION` | none | s8 |
| 15 | `LF_VAR_GAME` | `var` u8 | s16 |
| 16 | `LF_LIFE_POINT` | none | s16 |
| 17 | `LF_LIFE_POINT_OBJ` | `obj` u8 | s16 |
| 18 | `LF_NB_LITTLE_KEYS` | none | s8 |
| 19 | `LF_NB_GOLD_PIECES` | none | s16 |
| 20 | `LF_COMPORTEMENT_HERO` | none | s8 |
| 21 | `LF_CHAPTER` | none | s8 |
| 22 | `LF_DISTANCE_3D` | `obj` u8 | s16 |
| 23 | `LF_MAGIC_LEVEL` | none | s8 |
| 24 | `LF_MAGIC_POINT` | none | s8 |
| 25 | `LF_USE_INVENTORY` | `item` u8 | s8 |
| 26 | `LF_CHOICE` | none | s16 |
| 27 | `LF_FUEL` | none | s16 |
| 28 | `LF_CARRY_BY` | none | s8 |
| 29 | `LF_CDROM` | none | s8 |
| 30 | `LF_ECHELLE` | `zone` u8 | s8 |
| 31 | `LF_RND` | `max` u8 | u8 |
| 32 | `LF_RAIL` | `zone` u8 | s8 |
| 33 | `LF_BETA` | none | s16 |
| 34 | `LF_BETA_OBJ` | `obj` u8 | s16 |
| 35 | `LF_CARRY_OBJ_BY` | `obj` u8 | s8 |
| 36 | `LF_ANGLE` | `obj` u8 | s16 |
| 37 | `LF_DISTANCE_MESSAGE` | `obj` u8 | s16 |
| 38 | `LF_HIT_OBJ_BY` | `obj` u8 | s8 |
| 39 | `LF_REAL_ANGLE` | `obj` u8 | s16 |
| 40 | `LF_DEMO` | none | s8 |
| 41 | `LF_COL_DECORS` | none | u8 |
| 42 | `LF_COL_DECORS_OBJ` | `obj` u8 | s8 |
| 43 | `LF_PROCESSOR` | none | s8 |
| 44 | `LF_OBJECT_DISPLAYED` | `obj` u8 | s8 |
| 45 | `LF_ANGLE_OBJ` | `obj` u8 | s16 |

`move` is a u8 `MOVE_*` value, plus a u8 for the moves listed under Encoding.
A condition's parameter is an object, var, zone or item number, as named.

## How far the tables are verified

`--check` decodes every script and requires that it ends exactly at its stored
length on its only `END`, that every jump lands on an instruction start, and
that every `SET_TRACK`, `SET_TRACK_OBJ` and `SET_COMPORTEMENT_OBJ` offset lands on
an instruction start in the script it names. All shipped data passes:

| Data | Cubes | Track scripts | Life scripts | Instructions |
|---|---|---|---|---|
| GOG Classic, GOG DOS and Steam (identical `SCENE.HQR`) | 222 | 3115 | 3115 | 151,024 |
| Activision US CD (`TWINSEN.iso`) | 222 | 3115 | 3115 | 150,992 |
| Demo | 185 | 564 | 564 | 13,523 |

In the GOG data that covers 43,767 jump and behaviour offsets and 11,052
`SET_TRACK`, `SET_TRACK_OBJ` and `SET_COMPORTEMENT_OBJ` offsets.
To see what they catch, `--sweep` gives every opcode that occurs in the data a
wrong size, one change at a time (an extra byte, a byte field read as two, a
two-byte field read as one, the last field dropped), and every condition a wrong
compare width and a wrong parameter count. In the GOG data 543 of the 555
changes break the check. The other 12 shift into bytes that still decode, so
those sizes rest on the source alone: `SUB_LIFE_POINT_OBJ` and `PARM_SAMPLE` occur once each and
`PLUIE` three times, and `TM_OPEN_UP`, `TM_OPEN_DOWN`, `TM_START_ANIM_3DS` and
`TM_WAIT_FRAME_3DS` are followed by opcodes that take no operands.

Never used by any shipped script, so checked against the source only:

- Life: `ADD_FUEL`, `ADD_MESSAGE_OBJ`, `BRUTAL_EXIT`, `COMPORTEMENT`,
  `END_MESSAGE_OBJ`, `INC_CHAPTER`, `NEVERIF`, `OFFSET`,
  `RESTORE_COMPORTEMENT_OBJ`, `SAMPLE_RND`, `SNIF`, `SUB_FUEL`, `SUB_MAGIC_POINT`.
- Track: `AFF_TIMER`, `DO`, `LOOP`, `NOP`, `PLAY_ACF`, `SAMPLE_RND`, `SET_FRAME_3DS`.
- Conditions: `CDROM`, `COL_DECORS_OBJ`, `ECHELLE`, `FUEL`, `MAGIC_LEVEL`, `MAGIC_POINT`.

`scene_asm.py --check` puts every scene through text and back, with the engine's names
and with bare numbers. All 222 come back
byte for byte, records and patches included, in the GOG data and on the US CD, and again
from an archive with every scene written anew.
[`tests/automation/test_scene_asm.sh`](../tests/automation/test_scene_asm.sh) does
that and runs an edited opening scene in the engine, and then the guest of
[Adding an object](#adding-an-object), read from this page;
[`tests/scene_asm`](../tests/scene_asm/test_scene_asm.py) covers the opcodes the data
never uses and the warnings, and needs no game data.

## What the data says

- No shipped script asks for the venetian-blind picture reveal: all 32 `LM_PCX`
  and `LM_PCX_MESS_OBJ` uses pass effect 0, the fade, so `EffectPcx`'s
  `PCX_V_SHADE` branch is reachable only from a modified scene.
- `scene_lint.py` gives 83 warnings, the same ones in the GOG data and on the US CD,
  22 of them in the [demo scenes](SCENES.md#demo-scenes-193-221). None of them is a loop
  that hangs, and no script uses a variable, inventory slot or sample that does not
  exist. Most look like leftovers of what a scene once had:

  | Warning | Times | Scene (object), demo scenes behind the semicolon |
  |---|---|---|
  | an animation the object does not have, so it plays 0 and stands still | 8 | 0 (4), 20 (14), 61 (2), 125 (25), 148 (4) twice; 193 (4), 201 (2) |
  | instructions behind an end | 12 | 33 (10), 60 (16, 24), 65 (3), 78 (3), 97 (4), 178 (4), 188 (13); 199 (3), 200 (16, 24), 221 (4) |
  | a zone that is not there, in a comparison | 11 | 4 (0), 9 (2), 28 (0), 41 (0) twice, 56 (0), 84 (2) twice, 186 (14, 15, 16) |
  | a zone that is not there, to switch | 9 | 50 (0), 80 (0, 13); 195 (3) three times, 200 (16), 208 (0) twice |
  | a Track label that is not there, in a comparison | 14 | 4 (2), 6 (9) twice, 21 (7), 24 (0, 3), 42 (0), 48 (25), 60 (8, 9, 11); 200 (8, 9, 11) |
  | an object that is not there, in a comparison | 7 | 57, 58, 59, 68 (3), 69, 70 (4), 118 (5) |
  | a cube variable nothing sets | 10 | 3 (0), 21 (0), 60 (4) twice, 88 (0), 113 (0); 196 (2), 200 (4) twice, 214 (0) |
  | a body over 127, or an animation the object does not have, in a comparison | 3 | 113 (0), 124 (0, 13) |
  | track point 255 | 2 | 188 (12, 14) |
  | a text that is not there | 2 | 113 (0); 196 (6) |
  | a film that is not in the list, `CRASHZEL` | 1 | 53 (0) |
  | a body or an animation its sheet does not have, in a record, so it starts with number 0 | 4 | 12, 100 (13); 214, 220 (13) |

  In scene 188 the instruction behind an end is the `USE_ONE_LITTLE_KEY` of a door,
  which opens and leaves Twinsen the key. 368 behaviours and Track labels are ones
  nothing goes to; `--unused` lists them. In scenes 57, 59, 69 and 70 the object that is
  not there is number 6, the next free one. An object added there makes that comparison,
  of what carries Twinsen, come alive.
- Object 1 is the Meca-Penguin in all 222 scenes, switched off until Twinsen puts it down.
  No record has a flag without a name in `COMMON.H`, a sheet or a sprite that is not there,
  or a start outside its scene.

## LBA1

LBA1 scripts work the same way, and `--game lba1` decodes them with the same
checks. Its tables are read off the released LBA1 source at
[lba1-classic `7404567`](https://github.com/LBALab/lba1-classic/tree/7404567be143c36f1c885537f3d5d0273f4d4728),
the commit that matches the GOG build: `DoLife`, `DoFuncLife` and `DoTest` in
`GERELIFE.C`, `DoTrack` in `GERETRAK.C`, `LoadScene` in `DISKFUNC.C`, and the
opcode numbers in `COMMON.H`. That source is not in this repository, so the tool
carries LBA1's opcode numbers itself; `--game lba1 --table` prints its tables.

| Data | Scenes | Track scripts | Life scripts | Instructions |
|---|---|---|---|---|
| GOG and CD (identical `SCENE.HQR`) | 120 | 1238 | 1238 | 49,470 |
| Demo | 120 | 533 | 533 | 20,366 |

That covers 14,747 jump offsets and 3,249 `SET_TRACK`, `SET_TRACK_OBJ` and
`SET_COMPORTEMENT_OBJ` offsets in the GOG data. `--sweep` catches 343 of 349 changes there. The other six still
decode, so those sizes rest on the source alone: an extra byte after
`FADE_ALARM_RED`, `FADE_PAL_RED` and `PROJ_ISO` (one use each) or `TM_CLOSE`, and
`SUB_FUEL` or `TM_REPEAT_SAMPLE` without its operand. The preview release's
`SCENE.HQR` (17 scenes) has an older layout and does not load.

How LBA1 differs from LBA2:

- **Scene file.** Scene `N` is entry `N`, from 0. The header before the hero
  start is 39 bytes, not 56, with three values per ambiance sample, not five.
  An object's record is 34 bytes: `Flags` u16, `GenAnim` u8, `Move` u16,
  `NbBonus` u8, and no `ANIM_3DS` block.
- **No switch.** There is no `SWITCH`, `CASE`, `AND_IF` or `BREAK`; branching is
  `IF`, `SWIF`, `ONEIF`, `OR_IF` and `ELSE` only.
- **Narrower values.** Game flags are bytes: `SET_FLAG_GAME` writes one and
  `LF_FLAG_GAME` compares one, where LBA2's game variables are s16. Animation
  numbers (`ANIM`, `ANIM_OBJ`, `ANIM_SET`, `TM_ANIM`) are u8, not u16. Life
  points, fuel and animation conditions compare a byte.
- **Signed compares.** Every byte compare is signed; LBA2 compares Track labels
  and cube variables unsigned.
- **Changed operands.** `TM_LOOP` takes none and restarts the Track; LBA2's is a
  counted loop. `SET_GRM` takes one byte, not two. `SET_DIR` reads an extra
  byte only for `MOVE_FOLLOW`.
- **-1 as a target.** `TM_GOTO -1` and `SET_COMPORTEMENT -1` stop the script,
  and the data uses both (cube 8 objects 13 to 15, cube 15 object 2). LBA2's
  data never does, so `--check` accepts -1 only for LBA1.
- **Opcode numbers.** About 70 of LBA1's 101 Life opcodes keep their number in
  LBA2, some renamed (`FLAG` became `VAR`, `PLAY_FLA` became `PLAY_ACF`).
  `PLAY_MIDI` moved from 65 to 100 as `PLAY_MUSIC`. LBA1's `LABEL` (10),
  `SET_LIFE` (21) and `SET_LIFE_OBJ` (22) sit where LBA2 has `PALETTE`,
  `SET_CAMERA` and `CAMERA_CENTER`, and its palette fades, `MESSAGE_SENDELL`,
  `HOLOMAP_TRAJ`, `TEXT` and the projection opcodes have no LBA2 counterpart.
  LBA2 adds 72 Life opcodes, 18 Track opcodes and 16 conditions.
  `scripts/dev/lba1_script_remap.py` maps the numbers between the two.

As in LBA2, every Track change a Life script makes (2,868 in the GOG data) lands
on a Track label, and no compiled script holds a `COMPORTEMENT` or `LABEL`
marker.
