#ifndef CONFIG_OVERLAY_H
#define CONFIG_OVERLAY_H

#include <SYSTEM/ADELINE_TYPES.H>
#include <SYSTEM/DEFFILE.H>

/*
 * autoexec.cfg's settings last only for the run.
 *
 * Two files, by who writes them: lba2.cfg is the game's record of what the player
 * chose, autoexec.cfg is the player's own and the game never writes it. A setting
 * autoexec.cfg changes applies to the run, and lba2.cfg keeps what it held, so
 * deleting autoexec.cfg undoes it.
 *
 * Settings reach lba2.cfg from a dozen writers (the settings tables, language,
 * volumes, keys, resolution, the console commands that save at once), so the rule
 * sits where every one of them passes: the key write (DefFileBufferSetWriteFilter).
 *
 * Around each command autoexec.cfg runs, the engine renders what a full config
 * write would hold without writing it (capture), before and after. A key whose
 * value the command changed becomes an overlay entry: the value the file keeps,
 * and the one autoexec set. Writes during the command are dropped. From then on a
 * write of that key with autoexec's value writes the kept value instead; any other
 * value is the player changing it during the run, and is written as it comes.
 *
 * What the value cannot tell: a player who sets the key back to exactly autoexec's
 * value during the run is not distinguishable from the run never touching it, and
 * the file keeps the old value. The same limit as a command-line flag's run-only
 * setting (Settings_ValueToPersist).
 *
 * A key the game data's config gave is not in the file at all, and its writer leaves
 * it out (Settings_WriteConfig). A capture has to hear of it all the same, or a
 * command moving it to or from that value would not be seen to: the writer passes it
 * by ConfigOverlay_LeaveOut. And whether it is still the game data's is asked of the
 * value from before the command (ConfigOverlay_Lasting), as the file is.
 *
 * The core here names no engine state, so tests/config_overlay drives it alone.
 */

/* Settings autoexec.cfg can hold back: both binding tables whole, 145 lines, and as
   many settings beside them as a file is likely to hold. */
#define CONFIG_OVERLAY_MAX_KEYS 256
/* Keys one full config write holds: about 240 in 2026-12 (144 bindings and the
   settings tables), so twice that. Past it, CaptureOverflowed says so. */
#define CONFIG_OVERLAY_MAX_CAPTURE 512
#define CONFIG_OVERLAY_KEY_MAX 64
#define CONFIG_OVERLAY_VALUE_MAX 128

#ifdef __cplusplus
extern "C" {
#endif

/* The DefFile write filter. Install with DefFileBufferSetWriteFilter. */
T_DEFFILE_WRITE ConfigOverlay_Filter(const char *ident, const char *string, const char **replacement);

/* Record every write until CaptureEnd instead of writing it: `which` 0 is the
   render before a command, 1 the render after. */
void ConfigOverlay_CaptureBegin(int which);
void ConfigOverlay_CaptureEnd(void);

/* Leave `ident` out of the write: it is the game data's, not the player's. A capture
   records `string` for it, marked as not in the file. */
void ConfigOverlay_LeaveOut(const char *ident, const char *string);

/* The value `ident` has without autoexec.cfg: the one from before the command while
   it stands at the one the command set, else `string`. During a capture always
   `string`, since that compares what the key holds. */
const char *ConfigOverlay_Lasting(const char *ident, const char *string);

/* Drop writes while a command from autoexec.cfg executes. */
void ConfigOverlay_Suppress(int on);

/* Fold the after-render against the before-render: every key the command changed
   becomes an overlay entry, keeping the value the file held. A key already held
   keeps its kept value, unless something moved it off autoexec's since (the player,
   during a wait): then the file holds the player's value, and that is kept. `report` (may
   be NULL) hears each new entry, with kept NULL for a key the file did not hold,
   and a key that does not fit with kept and now NULL. Returns the entries added. */
typedef void (*ConfigOverlay_ReportFn)(const char *key, const char *kept, const char *now);
int ConfigOverlay_Fold(ConfigOverlay_ReportFn report);

/* Non-zero when the last captures dropped a key: more than MAX_CAPTURE keys, or a
   key or value too long. A setting among the dropped is not held back, so the
   caller has to say so. */
int ConfigOverlay_CaptureOverflowed(void);

int ConfigOverlay_Count(void);
void ConfigOverlay_ResetForTests(void);

#ifdef __cplusplus
}
#endif

#endif /* CONFIG_OVERLAY_H */
