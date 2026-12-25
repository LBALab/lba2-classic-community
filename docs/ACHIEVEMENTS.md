# Achievements

The 20 achievements of the game's Steam release, checked by the engine and kept on the player's own machine, with no store behind them. Off by default: `Achievements: 1` in `lba2.cfg`, or `achievements 1` in the [console](CONSOLE.md). `ach` lists them.

It only looks. With the setting on, the game, its saves and its recordings are what they are with it off: nothing is written to the game's state, and the notice is drawn apart from the scene's own overlays, which a save carries.

## Where it lives

| File | What it holds |
|------|---------------|
| [ACHIEVE_RULES.CPP](../SOURCES/ACHIEVE_RULES.CPP) | The conditions (`Achieve_Holds`), what becomes of one that holds (`Achieve_Step`), and the store file's text. Free of engine state; [tests/achieve](../tests/achieve) covers it. |
| [ACHIEVE.CPP](../SOURCES/ACHIEVE.CPP) | The setting, the names, the store file, the notice and `ach`. |
| [PERSO.CPP](../SOURCES/PERSO.CPP) | `LookForAchievements`: the state as it stands, handed over once a turn of `MainLoop`, after a scene change and before the turn's scripts. |
| [OBJECT.CPP](../SOURCES/OBJECT.CPP) | `AffAchievement`: draws the notice, 4 seconds of game time. |

One look a turn is enough, so nothing has to hook the writes to `ListVarGame`: each condition below lasts longer than a turn. The one that lasts shortest is the frog's kiss, whose scene variable stays set for about 100 turns.

## The conditions

Read from the scripts in the retail `SCENE.HQR` (`scripts/dev/scene_disasm.py`, [SCRIPTS.md](SCRIPTS.md)). A variable is a game variable (`ListVarGame`) unless it says scene variable (`ListVarCube`). The last column is the instruction that brings it about, as scene, object and offset in its Life script. The console's `ach` prints the ids.

| Achievement | Id | Holds when | Set by |
|-------------|----|------------|--------|
| Rainman | `rainman` | the chapter (253) is 2 or more | 46, object 0, 450 |
| Dino-buddy | `dino_buddy` | variable 42 is 1 | 49, object 3, 437 |
| It's magic! | `its_magic` | variable 81 is 1 or more | 27, object 8, 361 and 597 |
| Free Joe | `free_joe` | variable 161 is 2 | 61, object 24, 33 |
| Ball of Sendell | `ball_of_sendell` | variable 3 is 1 | 34, object 3, 29 |
| Moonlander | `moonlander` | the chapter is 5 or more | 114, object 0, 203 |
| OP | `op` | each of the inventory's 39 items has been held at some time | the items' own scripts |
| Super Upgrade | `super_upgrade` | variable 117 is 1 | 138, object 2, 120 and 164 |
| Protection | `protection` | variable 39 is 1 | 184, object 17, 59 |
| Ferryman Song | `ferryman_song` | variable 18 is 1 | 116, object 4, 124 |
| Gazogem secrets | `gazogem_secrets` | the scene is 145 or 146, or variable 120 is 1 | 145, object 2, 18 |
| Go..To..C..X.. | `island_cx` | the scene is 177 to 182, or the chapter is 9 or more | 182, object 0, 217 |
| Truth Seeker | `truth_seeker` | variable 157 is 1 or more | 188, object 0, 86 and 48, object 0, 1216 |
| Crane Driver | `crane_driver` | scene 100: scene variable 1 is 1 | 100, object 0, 199 |
| Prince Charming | `prince_charming` | scene 96: scene variable 2 is 1 | 96, object 0, 34 |
| Time Commando | `time_commando` | scene 158 with variable 148 above 2: object 6 has no life left. Scene 159 with it at 2 or less: object 9 | the fight |
| Who let the dogs out? | `dogs_out` | scene 90: the hero's track is at label 41, the end of the jump through the hoop | 90, object 0's track |
| On track! | `on_track` | scene 57: object 4, the race driver, has given its bonus | 57, object 4, 101 to 156 |
| I've got your back | `got_your_back` | variable 118 is 1 | 60, object 3, 57 |
| Kash Cow | `kash_cow` | 500 Kashes held at once | |

What isn't obvious in it:

- **The diploma is not the mark of "It's magic!"**: it is variable 30, which the game takes back when it is handed in (scene 80) or sold (scene 147).
- **Variable 161 at 1 is having met Joe** (scene 20), not having freed him.
- **The two gazogem rooms**: the first sets variable 120, the second (146) leaves nothing.
- **Chapter 8 starts in the passage to Island CX** (scene 110), before the island, so the chapter alone shows it only from 9.
- **Stanley Opar stands in one of two scenes**, by how often the palace has been visited (variable 148), and the other scene's is removed as the scene starts. His life there says nothing.
- **"OP" counts items over the player's games**, in the store file, since no save shows an item that has been used up. Slot 8 holds a copy of the money and is no item. A variable that isn't 0 counts, broken or used forms too.
- **"Kash Cow" is Kashes at once.** Zlitos have a purse of their own, and nothing counts what was earned and spent.
- **Scenes 193 to 221 are the attract reel's**: copies that set the same variables. No rule looks at them.

## Once, and from an older save

What is earned belongs to the player, not to a save, so a death or a load that takes the state back earns nothing twice.

The first look at a game counts what it already shows. A save from before the setting was on earns every achievement whose mark lasts, all named in one notice ("Achievements: 10"). Five leave no mark once their scene is left: Crane Driver, Prince Charming, Time Commando, Who let the dogs out? and On track! For those, and for the items used up by then, an older save has nothing to show, and `ach unlock <id>` is the player's own word for it.

## Cheats

What a cheat brings about is marked as cheated, `[-]` in `ach`, and not earned:

- the cheats by name and by key (`speed` is only the frame rate), and those of a `DEBUG_TOOLS` build's inventory;
- `god` (`godmode`) and `sendell`, the one-punch cheat, for as long as they are on;
- the console commands that change the game: `cube`, `give`, `teleport`, `vargame`, `varcube`, `behaviour`, `weapon`, `useitem`, and a start with `--cube`.

From the cheat on, whatever starts to hold in that game counts as cheated, until a game is loaded or started. The mark goes when its condition is next seen not to hold, in an earlier save or a new game, and it can then be earned. So a save made after the cheat, loaded again, doesn't earn it either.

A recording's replay and the attract reel earn nothing, nor does what they leave behind when they end.

It is a check against surprises, not against a player who means to get round it: the store file is plain text. Two cases it can't see are a cheat used while the setting is off, and one that only helps along (400 Kashes from a cheat, saved, loaded and brought to 500 by play).

## The store file

`achievements.txt` in the user folder, beside `lba2.cfg` ([CONFIG.md](CONFIG.md#path-and-discovery)): one line a mark, written when something changes, through a new file renamed over the old one.

```
achievements 1
done rainman
cheated free_joe
done item 12
```

The first line names the format. A line it can't use is left out, and a file that isn't one is taken as no achievements; either way the log says so, and the next change writes it anew. Deleting the file, or `ach reset`, starts over; what the game being played still shows is then earned again at once.

## What a store would need

There is no interface for a store, as nothing would be behind it. `Unlocked` in [ACHIEVE.CPP](../SOURCES/ACHIEVE.CPP) is the one place every achievement passes as it is earned, by play or by `ach unlock`, with its id. A store's own code would be called from there, and once at the start for what the file already holds.
