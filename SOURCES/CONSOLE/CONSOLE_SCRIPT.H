#ifndef CONSOLE_SCRIPT_H
#define CONSOLE_SCRIPT_H

#include <stddef.h> /* size_t */

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Console scripts: `exec <file>`, `wait [ticks]`, and the runs that carry them.
 *
 * A script is text of console commands, one per line or separated by ';', with `//`
 * starting a comment. It runs as a run: a buffer drained from the front, one command
 * at a time, through Console_Execute. A run starts by running at once, at its
 * caller's point, until it ends or reaches a `wait`; the rest is drained by
 * Console_ScriptTick, which the engine calls once per game tick at the point where
 * --exec, --exec-at and a replay's commands already run. One clock, one point.
 *
 * `exec` from inside a run puts the file's lines in front of the rest of that run,
 * as Quake and Doom 3 do, so `exec a; cube 3` runs all of a before the cube change,
 * and a `wait` inside a pauses the run that exec'd it. `exec` typed at the prompt
 * starts a run of its own.
 *
 * Ticks stand still while a menu or a dialogue has the frame, so a waiting run waits
 * through it. Counting input polls inside menus is a later step. autoexec.cfg runs at
 * startup, before the logos and the title menu, where no tick passes: a `wait` there
 * holds the rest of it until a game is under way.
 *
 * Neither `exec` nor `wait` is recorded by a session recording; the commands a
 * script runs are, at the tick they ran. A replay therefore needs neither the file
 * nor the waits, and cannot run the file's lines a second time.
 */

/* Every limit has a name and a refusal that says which. */
#define CONSOLE_SCRIPT_MAX_RUNS 8       /* runs alive at once */
#define CONSOLE_SCRIPT_MAX_BYTES 16384  /* what one run holds unread, file text included */
#define CONSOLE_SCRIPT_MAX_DEPTH 8      /* exec inside exec */
#define CONSOLE_SCRIPT_MAX_LINES 65536  /* commands one run may execute */
#define CONSOLE_SCRIPT_MAX_WAIT 1000000 /* ticks one wait may ask for */

/* Run flags. Nested execs inherit their run's.
   OVERLAY: the run's settings only last for this run; the engine keeps them out of
   lba2.cfg (autoexec.cfg, `runonly`). Passed to the line hook, and a recording
   stores each of the run's commands as `runonly <command>` so a replay keeps them
   out too.
   COMMAND_LINE: started by --exec, --exec-at or --exec-file, whose run must finish
   for the run to pass (Console_ScriptPending's mask).
   NO_INLINE_COMMENTS: the run's own text is a command line, where `//` may start an
   argument (a UNC path); only a command that begins with `//` is a comment. A file
   it execs still takes comments after its commands.
   AUTOEXEC: the player's autoexec.cfg. Its waits count the player's game ticks, so
   the engine holds it while the title screen's attract reel plays
   (Console_ScriptTick's `hold`). */
#define CONSOLE_SCRIPT_OVERLAY 1
#define CONSOLE_SCRIPT_COMMAND_LINE 2
#define CONSOLE_SCRIPT_NO_INLINE_COMMENTS 4
#define CONSOLE_SCRIPT_AUTOEXEC 8

/* How a recording stores a command from an OVERLAY run. The console keeps 255
   characters of a line, so such a command is refused from 255 less this prefix:
   cut, its replay would run another command. */
#define CONSOLE_SCRIPT_RUNONLY_PREFIX "runonly "

/* Where `exec <name>` looks. The engine sets the user dir; NULL or "" refuses every
   exec by name. The string is copied. */
void Console_ScriptSetDirectory(const char *dir);

/* Start a run of `text`, labelled for messages ("--exec", "autoexec.cfg"). Runs at
   once until it ends or waits. Returns 0 when refused (no free run, too long), with
   a line saying why; 1 otherwise. */
int Console_ScriptRunText(const char *text, const char *label, int flags);

/* Read a file by the path given, not resolved against the directory, and start a
   run of it. Returns 0 with a line saying why when the file cannot be read or is
   too long, 1 otherwise. */
int Console_ScriptRunFile(const char *path, const char *label, int flags);

/* Read a whole script file into `buf` (NUL-terminated). Returns 1 on success; 0 when
   it cannot be opened or read (*len = -1) or is CONSOLE_SCRIPT_MAX_BYTES or longer
   (*len = its size). For a caller that has to refuse before the engine boots. */
int Console_ScriptReadFile(const char *path, char *buf, size_t cap, long *len);

/* One game tick: each waiting run counts down, and a run whose wait ends drains.
   Runs whose flags include any of `hold` neither count down nor drain this tick. */
void Console_ScriptTick(int hold);

/* Runs still holding commands whose flags include all of `mask` (0 for every run).
   When `label` is not NULL it gets the oldest one's label, and `*wait` its remaining
   ticks. */
int Console_ScriptPending(int mask, char *label, size_t cap, long *wait);

/* Called around each command a run executes: phase 0 before, 1 after, with the
   run's flags and label. NULL to remove. */
typedef void (*Console_ScriptLineHook)(int flags, int phase, const char *label);
void Console_ScriptSetLineHook(Console_ScriptLineHook hook);

/* Non-zero while a command from a run is executing; the run's flags in *flags. */
int Console_ScriptExecuting(int *flags);

/* Register `exec`, `wait` and `runonly`. Called from Console_RegisterAll. */
void Console_ScriptRegister(void);

/* For tests: drop every run. */
void Console_ScriptResetForTests(void);

#ifdef __cplusplus
}
#endif

#endif /* CONSOLE_SCRIPT_H */
