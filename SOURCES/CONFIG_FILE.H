#ifndef CONFIG_FILE_H
#define CONFIG_FILE_H

#include <SYSTEM/ADELINE_TYPES.H>

#include "SETTINGS.H"

/* lba2.cfg: reading the player's settings at boot and writing them back.
 *
 * Unlike a subsystem module, this file owns almost none of what it touches: its
 * job is to serialise other people's state, so nearly every value it assigns is
 * declared in someone else's header. The three statics it does own are the
 * per-run override bookkeeping, which exists only for WriteConfigFile's benefit.
 *
 * Not to be confused with CONFIG.CPP, which is the in-game key-binding menu. */

/* Boot: parse the cfg and apply every key to its live global. */
extern void ReadConfigFile(void);

/* Persist the current settings. Also called mid-run by the options menu and by
 * a resolution switch, so it rewrites rather than appends. Values a per-run
 * override is currently forcing are written back at their stored preference, and
 * values the game data's own config gave are left out (Settings_WriteConfig). */
extern void WriteConfigFile(void);
/* Writes it now, then nothing more for the rest of the run: what changes the settings to try them
 * (console `menu_selftest`) leaves the player's file as the player had it. */
extern void ConfigFile_KeepAsItIs(void);

/* WriteConfigFile from outside the game's own flow, the app being suspended:
 * it works in a buffer of its own rather than ScreenAux, which may hold the
 * scene's background, and leaves the config reader as it found it. Returns
 * FALSE if it could not run. */
extern S32 WriteConfigFileAside(void);

/* Persist one key without rewriting the rest. */
extern S32 WriteConfigValue(const char *ident, S32 value);

/* Stack the game data's config, when it has one, under the player's file the
 * config reader has open. For the few keys boot reads on its own, before the
 * window: a value the install gives has to count there too, since it is never
 * copied into the player's file for the next boot to find. */
extern void ConfigFile_StackDataConfig(void);

/* autoexec.cfg's settings last only for the run (CONFIG_OVERLAY.H): installs the
 * write filter and the console script's line hook that feeds it. Called from
 * Console_RegisterAll, once. */
extern void ConfigFile_InstallScriptOverlay(void);

/* The language the cfg resolved to, recorded by boot after InitLanguage and
 * before --language may replace it for this run. WriteConfigFile needs it to put
 * the player's own language back rather than persisting the override. */
extern void ConfigFile_NoteBootLanguage(S32 language);

/* The console cvars these settings own, registered from Console_RegisterAll.
 * Their ranges and rules travel with them, so the console cannot set a value the
 * config file would reject. */
extern void ConfigFile_RegisterCvars(void);

/* The declaration for a boot key, by its lba2.cfg name, or NULL for a key this
 * file does not own. For anything that has to state a setting's range or default
 * outside the table: ask, rather than writing the numbers down in a second place
 * the table cannot keep in step. */
extern const T_SETTING *ConfigFile_Setting(const char *key);

/* The filter the window presents with: the PresentFilter setting's value, or
   nearest while the backend refuses it. */
extern S32 ConfigFile_PresentFilterInUse(void);

/* Every settings table the engine has, the ones other modules own included, by
 * index from 0; NULL past the last. For whatever has to walk all of them, so it
 * cannot miss a table added later. */
extern const T_SETTING *ConfigFile_SettingTable(S32 i, S32 *count);

/* Tell the settings table that this run set one of these, for the writers that
   assign the global themselves rather than going through the cvar path: the
   console's `vsync`, `fixedtimestep` and `renderer` commands, which take words
   rather than numbers, and the Display menu's Vsync row.
   
   Only matters when the run also carried the matching flag and the value landed
   back on what the flag forced; for the renderer, on the one the boot settled on.
   Without the mark that reads as untouched, and the player's stored value is
   written back over their own change. */
extern void ConfigFile_MarkVSyncSetThisRun(void);
extern void ConfigFile_MarkFixedTimestepSetThisRun(void);
extern void ConfigFile_MarkRendererSetThisRun(void);

#endif /* CONFIG_FILE_H */
