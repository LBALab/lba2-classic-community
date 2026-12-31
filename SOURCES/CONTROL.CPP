#include "CONTROL.H"

#include "C_EXTERN.H" /* pulls DEFINES.H (T_OBJET) + game globals */

#include <SYSTEM/INPUT_FLOW.H>
#include <SYSTEM/MOUSE.H> /* the harness mouse writes where a motion event does */
#include "JOYSTICK.H"     /* and the harness stick where the pad poll does */
#include "COMMON.H"
#include "PERSO.H"       /* InitGame, MainLoop, TheEnd */
#include "OBJECT.H"      /* ChangeCube */
#include "GAMEMENU.H"    /* BeginDemoSlide */
#include "PATCH.H"       /* NbPatches */
#include "CONFIG_FILE.H" /* ConfigFile_SettingTable, for the state description */
#include "DIRECTORIES.H"
#include "DISTRIB.H"     /* Distrib_Name, for the state description */
#include "FOLLOWCAM.H"   /* Auto-camera state in the --dump-state report */
#include "OBJ_INTERP.H"  /* rendertrace: the simulated place of a hero drawn between two steps */
#include "RES_CATALOG.H" /* RES_MIN_W / RES_MAX_W / RES_MIN_H / RES_MAX_H bounds */
#include "RES_SWITCH.H"  /* Res_Switch for --res-switch-test */
#include "SAVEGAME.H"    /* Save_SetAutoDisabled for --no-autosave */
#include "CONSOLE/CONSOLE.H"
#include "CONSOLE/CONSOLE_SCRIPT.H" /* --exec-file, autoexec.cfg, the runs --exec feeds */
#include "CONTROL_SERVER.H"         /* --listen: interactive command socket */
#include "OPTIONS/OPTIONS_RUN.H"    /* Options_ScriptState, for waitfor; Options_PaintOver */

#include <3D/PROJREC.H> /* Projrec_BeginCapture / Projrec_EndCapture */
#include <AIL/SAMPLE.H> /* Sample_DriverPlaysSound: whether audio actually came up */
#include <FILEIO/SAVEPNG.H>
#include <GPU/GPURENDERER.H> /* GpuRenderer_ReadbackWindow: capture what the window showed */
#include <SVGA/SCREEN.H>     /* Screen, ModeDesiredX/Y */
#include <SVGA/SDL.H>        /* GL_GetPaletteLUT: the palette in force, for framedump */
#include <SVGA/VIDEO.H>      /* Palette() */
#include <SYSTEM/STRING.H>   /* EqualsIgnoringCaseAndEncoding for --language */
#include <SYSTEM/TIMER.H>    /* TimerRefHR, NbFramePerSecond */
#include <SYSTEM/WINDOW.H>   /* Window_SetVSync */

#include <PLATFORM/PLATFORM.H>
#include <AIL/COMMON.H>
#include "RECORD.H"        /* --record / --replay */
#include "RECORD_FORMAT.H" /* RecFmt_ReadInt, for the `state.` header lines */
#include <SYSTEM/FILES.H>  /* ExistsFileOrDir */
#include <SYSTEM/LOG.H>    /* LogSeverity, Log_ParseLevel for --log-level */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "BOOT_EXIT.H"

#ifdef __cplusplus
extern "C" {
#endif

/* --- Config (parsed once) --------------------------------------------------- */
#define CONTROL_EXEC_MAX 1024

static int s_active = 0;
static int s_armed = 0;
static int s_have_listen = 0;
static long s_listen_port = 0;
static int s_listen_started = 0;

static const char *s_load_name = NULL; /* --load value (NULL = none) */
static int s_have_exec = 0;
static char s_exec[CONTROL_EXEC_MAX];

/* --exec-at <tick> <cmds>: console commands scheduled for a later tick, repeatable.
   --exec cannot express "after the scene has settled": it fires on the first tick, and a
   `cube` change only applies on the NEXT frame, so `--exec "cube 154; teleport actor 3"`
   teleports the hero in the OLD cube and the pending change then resets him. Silently. */
#define CONTROL_EXEC_AT_MAX 16
typedef struct {
    long tick;
    int fired;
    char cmds[CONTROL_EXEC_MAX];
} T_CONTROL_EXEC_AT;
static T_CONTROL_EXEC_AT s_exec_at[CONTROL_EXEC_AT_MAX];
static int s_exec_at_count = 0;

/* --exec-file <path>: read when the flag is parsed, so a missing or oversized file
   refuses the run before boot rather than at the first tick. */
static int s_have_exec_file = 0;
static char s_exec_file_label[CONTROL_EXEC_MAX];
static char s_exec_file[CONSOLE_SCRIPT_MAX_BYTES];

/* autoexec.cfg in the user folder runs once, at startup (Control_RunAutoexec), so
   the command line's own commands, which run at the first game tick, win.
   --no-autoexec skips it, and so does a --replay: the recording's header carries the
   settings it was made under, and its commands the lines that ran during it. */
#define CONTROL_AUTOEXEC_NAME "autoexec.cfg"
static int s_no_autoexec = 0;
static int s_autoexec_done = 0;

/* Command-line scripts the console refused (no free run, a control byte): they
   never ran, so the run must not pass. */
static int s_scripts_refused = 0;

/* Pictures asked for that are not on disk, and the first of them. */
static int s_shots_missing = 0;
static char s_shot_missing[ADELINE_MAX_PATH];

/* The attract/demo reel: the menu enters it at cube 193 (GAMEMENU.CPP) and the authored
   demo copies run to 221 (docs/SCENES.md). Used only to warn that --demo is a no-op
   elsewhere, so an off-by-one here costs a spurious warning, not behaviour. */
#define DEMO_CUBE_FIRST 193
#define DEMO_CUBE_LAST 221
static int s_have_tick = 0;
static long s_tick = 0;
static int s_have_fixed_dt = 0;
static long s_fixed_dt = 0;
static int s_have_fixed_timestep = 0;
static long s_fixed_timestep = 0;
static int s_have_vsync = 0;
static int s_vsync = 0;
static int s_have_dump = 0;
static char s_dump_path[ADELINE_MAX_PATH];
static int s_have_shot = 0;
static char s_shot_path[ADELINE_MAX_PATH];
static int s_have_polyrec = 0;
static char s_polyrec_path[ADELINE_MAX_PATH];
static int s_have_projrec = 0;
static char s_projrec_path[ADELINE_MAX_PATH];
static int s_have_projrec_hash = 0;
static char s_projrec_hash_path[ADELINE_MAX_PATH];
static int s_exit = 0;
static int s_demo = 0;
static int s_verbose = 0;
static int s_record_telemetry = 0;
static int s_replay_own_settings = 0;
static int s_have_log_level = 0;
static LogSeverity s_log_level = LOG_INFO;

/* --resolution WxH: override the engine's framebuffer dimensions at launch.
   Doesn't imply harness mode — a user can pass this alone for interactive play.
   Default (when not given) is the compile-time RESOLUTION_X/RESOLUTION_Y. */
static int s_have_resolution = 0;
static long s_res_x = 0;
static long s_res_y = 0;
/* Resolution bounds (RES_MIN_W / RES_MAX_W / RES_MIN_H / RES_MAX_H, W%8==0) are
   the shared limits in RES_CATALOG.H: same constants Res_ValidateDimensions and
   the console verb use, so the CLI can't drift from what Res_Switch accepts.
   Min = 640x480, the size the UI is authored for; max Y = ADELINE_MAX_Y_RES,
   the size of TabOffLine[]/TabOffPhysLine[]. Reachable HD modes: 1280x720, 1920x1080. */

/* --language <name>: override the engine's Language global at boot, bypassing
   the cfg's Language key. Doesn't write anything to disk; the cfg is not touched.
   Index matches MESSAGE.CPP's TabLanguage[] — 0=English, 1=Français, 2=Deutsch,
   3=Español, 4=Italiano, 5=Portugues. Applied in PERSO.CPP after InitLanguage()
   returns. */
static int s_have_language = 0;
static int s_language = 0;
#define CONTROL_LANG_COUNT 6
static const char *kControlLanguageFull[CONTROL_LANG_COUNT] = {
    "English", "Français", "Deutsch", "Español", "Italiano", "Portugues"};
static const char *kControlLanguageShort[CONTROL_LANG_COUNT] = {
    "EN", "FR", "DE", "SP", "IT", "PO"};

/* --no-audio: skip InitAIL() and InitSampleDriver() at engine boot. Pure boolean
   override; the harness uses it to bypass the SDL dummy driver's nanosleep pacing
   that dominates sys time under SDL_AUDIODRIVER=dummy. See INITADEL.C for the
   gate. */
static int s_no_audio = 0;
static int s_headless = 0;
static int s_ignore_focus = 0; /* --ignore-focus */
/* --record / --replay. The `rec` console verbs are the other lever and
   answer a different question: a verb starts where the player chooses, mid-session,
   with no boot or menu in the file. These start at the first tick, so a recording
   covers the menu, the loading path and the scene entry, which is where the fixtures
   are thinnest and where a verb can never reach. */
static const char *s_record_path = NULL;
static const char *s_replay_path = NULL;
/* --boot: 0 the harness's own straight path, else the start-up a player gets. */
#define CONTROL_BOOT_TITLE 1
#define CONTROL_BOOT_LOGOS 2
static int s_boot = 0;
/* Under --boot, until the first tick of a game the player started (not the attract
   reel): the tick count, --exec-at and the budget all start from there. */
static int s_boot_waiting = 0;

/* --res-switch-test WxH@TICK: harness validation for the runtime
   resolution-switch orchestrator (see docs/RUNTIME_RESOLUTION.md and
   SOURCES/RES_SWITCH.CPP). Fires Res_Switch(W, H) exactly once on tick TICK
   from inside Control_TickHook, so the engine has booted and a cube is
   loaded by the time we tear the framebuffers down. Throwaway flag — once
   the console verb / menu path lands, this can go. */
static int s_have_res_switch_test = 0;
static long s_res_switch_test_w = 0;
static long s_res_switch_test_h = 0;
static long s_res_switch_test_tick = 0;
static int s_res_switch_test_fired = 0;

/* --- Runtime ---------------------------------------------------------------- */
static long s_hook_calls = 0;
/* Set when the load left a timer bracket open that could not be closed where it was
   opened. See the close below. */
static int s_bracket_close_pending = 0;
/* The tick the deterministic step was armed on, or -1 for a run that never armed one.
   Not whether, which mode.fixed_dt already carries: Timer_EnableFixedDt seeds the virtual
   clock where it is called, so two runs that agree on the step and disagree on the moment
   it started are running different clocks with identical settings. */
static long s_step_armed_tick = -1;
static int s_finalized = 0;
/* Why the run is ending, for the two cases that used to end it at exit 0 while saying
   nothing. A harness run is bounded by its tick budget, and both of these leave it
   somewhere other than that bound: the menu one stops SHORT of the recording, the
   stream one would otherwise run PAST it. */
static int s_left_for_menu = 0;      /* MainLoop returned because the in-game menu opened */
static int s_replay_stream_done = 0; /* the replay consumed its last poll */
static int s_captured_at_stream_end = 0;
static long s_left_for_menu_tick = -1;

static void control_dump_state(const char *path);
static void control_console_echo(const char *line);
int Control_UnfiredExecAt(void);

/* --- Parsing ---------------------------------------------------------------- */
static void copy_arg(char *dst, size_t cap, const char *src) {
    strncpy(dst, src, cap - 1);
    dst[cap - 1] = '\0';
}

/* A command line cut short runs its first commands and drops the rest, which reads as the
   game not doing what the line says: a menu walk loses its last keys and waits forever. */
static void copy_cmds(char *dst, size_t cap, const char *flag, const char *src) {
    if (strlen(src) >= cap) {
        fprintf(stderr, "[control] %s: commands are %lu characters, at most %lu; split them over more --exec-at\n",
                flag, (unsigned long)strlen(src), (unsigned long)(cap - 1));
        exit(2);
    }
    copy_arg(dst, cap, src);
}

void Control_ParseArgs(int *argc, char *argv[]) {
    int read = 1, write = 1;
    while (read < *argc) {
        const char *a = argv[read];
        int has_val = (read + 1 < *argc);

        if (!strcmp(a, "--load") && has_val) {
            s_load_name = argv[read + 1];
            s_active = 1;
            read += 2;
            continue;
        }
        if (!strcmp(a, "--exec") && has_val) {
            copy_cmds(s_exec, sizeof(s_exec), "--exec", argv[read + 1]);
            s_have_exec = 1;
            s_active = 1;
            read += 2;
            continue;
        }
        if (!strcmp(a, "--exec-file") && has_val) {
            long len = 0;
            if (s_have_exec_file) {
                fprintf(stderr, "[control] --exec-file: given twice; put the commands in one file, "
                                "or exec one file from the other\n");
                exit(2);
            }
            if (!Console_ScriptReadFile(argv[read + 1], s_exec_file, sizeof s_exec_file, &len)) {
                if (len < 0)
                    fprintf(stderr, "[control] --exec-file: cannot read %s\n", argv[read + 1]);
                else
                    fprintf(stderr, "[control] --exec-file: %s is %ld bytes, at most %d\n", argv[read + 1],
                            len, CONSOLE_SCRIPT_MAX_BYTES - 1);
                exit(2);
            }
            copy_arg(s_exec_file_label, sizeof s_exec_file_label, argv[read + 1]);
            s_have_exec_file = 1;
            s_active = 1;
            read += 2;
            continue;
        }
        if (!strcmp(a, "--boot") && has_val) {
            const char *v = argv[read + 1];
            if (!strcmp(v, "title"))
                s_boot = CONTROL_BOOT_TITLE;
            else if (!strcmp(v, "logos"))
                s_boot = CONTROL_BOOT_LOGOS;
            else {
                fprintf(stderr, "[control] --boot: '%s'; title or logos\n", v);
                exit(2);
            }
            s_active = 1;
            read += 2;
            continue;
        }
        if (!strcmp(a, "--no-autoexec")) {
            /* Describes the run rather than asking for the automated boot path, like
               --no-autosave, so it does not set s_active. */
            s_no_autoexec = 1;
            read += 1;
            continue;
        }
        if (!strcmp(a, "--exec-at")) {
            char *end = NULL;
            long t;

            /* Cli_ValidateArgs already refuses a run whose --exec-at is missing a value or
               whose value is a flag. Re-check anyway: falling through to the argv passthrough
               below would drop the flag in silence, which is the failure this flag exists to
               avoid. */
            if (read + 2 >= *argc) {
                /* Cli_ValidateArgs rejects this before boot; if it is ever reached anyway,
                   fail rather than boot a partially-parsed command line. */
                fprintf(stderr, "[control] --exec-at: needs <tick> <cmds>\n");
                exit(2);
            }

            t = strtol(argv[read + 1], &end, 0);
            if (end == argv[read + 1] || *end != '\0' || t < 0) {
                fprintf(stderr, "[control] --exec-at: invalid tick '%s' (skipping)\n",
                        argv[read + 1]);
            } else if (s_exec_at_count >= CONTROL_EXEC_AT_MAX) {
                fprintf(stderr, "[control] --exec-at: at most %d entries (skipping '%s')\n",
                        CONTROL_EXEC_AT_MAX, argv[read + 2]);
            } else {
                s_exec_at[s_exec_at_count].tick = t;
                s_exec_at[s_exec_at_count].fired = 0;
                copy_cmds(s_exec_at[s_exec_at_count].cmds,
                          sizeof(s_exec_at[s_exec_at_count].cmds), "--exec-at", argv[read + 2]);
                s_exec_at_count++;
            }
            s_active = 1;
            read += 3;
            continue;
        }
        if (!strcmp(a, "--listen") && has_val) {
            char *end = NULL;
            long v = strtol(argv[read + 1], &end, 0);
            if (end == argv[read + 1] || *end != '\0' || v < 1 || v > 65535) {
                fprintf(stderr, "[control] --listen: invalid port '%s' (skipping)\n",
                        argv[read + 1]);
            } else {
                s_listen_port = v;
                s_have_listen = 1;
            }
            /* Deliberately not s_active. The socket is a transport: it says how the run
               is driven, not what the run is. Arming here bypassed the menu, so the one
               thing a live driver most wants to reach was the one thing it could not.
               Pass --load or --tick alongside it to get the batch boot path. */
            read += 2;
            continue;
        }
        if (!strcmp(a, "--tick") && has_val) {
            char *end = NULL;
            long v = strtol(argv[read + 1], &end, 0);
            if (end == argv[read + 1] || *end != '\0' || v < 0) {
                fprintf(stderr, "[control] --tick: invalid count '%s' (using 0)\n",
                        argv[read + 1]);
                v = 0;
            }
            s_tick = v;
            s_have_tick = 1;
            s_active = 1;
            read += 2;
            continue;
        }
        if (!strcmp(a, "--fixed-dt") && has_val) {
            char *end = NULL;
            long v = strtol(argv[read + 1], &end, 0);
            if (end == argv[read + 1] || *end != '\0' || v <= 0) {
                fprintf(stderr, "[control] --fixed-dt: invalid step '%s' (ignoring)\n",
                        argv[read + 1]);
            } else {
                s_fixed_dt = v;
                s_have_fixed_dt = 1;
            }
            s_active = 1;
            read += 2;
            continue;
        }
        if (!strcmp(a, "--fixed-timestep") && has_val) {
            /* Set the fixed-timestep throttle (FixedTimestep) for this run only, without
               persisting to lba2.cfg (unlike the `fixedtimestep` console verb). Lets a test
               force the throttle on/off + a step size regardless of the local cfg. 0 = off. */
            char *end = NULL;
            long v = strtol(argv[read + 1], &end, 0);
            if (end == argv[read + 1] || *end != '\0' || v < 0 || v > 100) {
                fprintf(stderr, "[control] --fixed-timestep: invalid value '%s' (want 0..100, ignoring)\n",
                        argv[read + 1]);
            } else {
                s_fixed_timestep = v;
                s_have_fixed_timestep = 1;
            }
            s_active = 1;
            read += 2;
            continue;
        }
        if (!strcmp(a, "--vsync") && has_val) {
            /* Pin DisplayVSync for this run only, without persisting to lba2.cfg (unlike the
               `vsync` console verb and the Display menu's own toggle). The Display submenu
               prints the setting as a row, so a UI capture inherits whatever the local cfg
               holds unless the run says which one it wants.

               The setting, not the frame pacing: Control_Begin drops the presentation cap for
               every --exit run regardless, so pinning this on doesn't put a harness run back
               behind a ~60 fps wait. */
            const char *val = argv[read + 1];
            /* Same spellings the `vsync` console verb takes, so knowing one tells you the
               other. */
            if (!strcasecmp(val, "on") || !strcmp(val, "1")) {
                s_vsync = 1;
                s_have_vsync = 1;
            } else if (!strcasecmp(val, "off") || !strcmp(val, "0")) {
                s_vsync = 0;
                s_have_vsync = 1;
            } else {
                fprintf(stderr, "[control] --vsync: invalid '%s' (use on|off)\n", val);
            }
            read += 2;
            continue;
        }
        if (!strcmp(a, "--dump-state") && has_val) {
            copy_arg(s_dump_path, sizeof(s_dump_path), argv[read + 1]);
            s_have_dump = 1;
            s_active = 1;
            read += 2;
            continue;
        }
        if (!strcmp(a, "--screenshot") && has_val) {
            if (strlen(argv[read + 1]) >= sizeof(s_shot_path)) {
                /* Cut short it names another file, most likely one with no extension. */
                fprintf(stderr, "[control] --screenshot: the path is %lu characters, at most %lu\n",
                        (unsigned long)strlen(argv[read + 1]), (unsigned long)(sizeof(s_shot_path) - 1));
                exit(2);
            }
            copy_arg(s_shot_path, sizeof(s_shot_path), argv[read + 1]);
            s_have_shot = 1;
            s_active = 1;
            read += 2;
            continue;
        }
        if (!strcmp(a, "--polyrec") && has_val) {
            copy_arg(s_polyrec_path, sizeof(s_polyrec_path), argv[read + 1]);
            s_have_polyrec = 1;
            s_active = 1;
            read += 2;
            continue;
        }
        if (!strcmp(a, "--capture-projection") && has_val) {
            copy_arg(s_projrec_path, sizeof(s_projrec_path), argv[read + 1]);
            s_have_projrec = 1;
            s_active = 1;
            read += 2;
            continue;
        }
        if (!strcmp(a, "--projection-hash") && has_val) {
            copy_arg(s_projrec_hash_path, sizeof(s_projrec_hash_path),
                     argv[read + 1]);
            s_have_projrec_hash = 1;
            s_active = 1;
            read += 2;
            continue;
        }
        if (!strcmp(a, "--exit")) {
            s_exit = 1;
            s_active = 1;
            read += 1;
            continue;
        }
        if (!strcmp(a, "--demo")) {
            s_demo = 1;
            s_active = 1;
            read += 1;
            continue;
        }
        if (!strcmp(a, "--verbose")) {
            s_verbose = 1;
            s_active = 1;
            read += 1;
            continue;
        }
        if (!strcmp(a, "--record-telemetry")) {
            s_record_telemetry = 1;
            s_active = 1;
            read += 1;
            continue;
        }
        if (!strcmp(a, "--replay-own-settings")) {
            s_replay_own_settings = 1;
            s_active = 1;
            read += 1;
            continue;
        }
        if (!strcmp(a, "--log-level") && has_val) {
            /* Master log level for every sink (file, terminal, F12 console).
               Applied in PERSO.CPP right after Log_Init. Not a harness flag, so
               it doesn't set s_active; like --resolution, it's a normal option. */
            LogSeverity lvl;
            if (Log_ParseLevel(argv[read + 1], &lvl)) {
                s_log_level = lvl;
                s_have_log_level = 1;
            } else {
                fprintf(stderr,
                        "[control] --log-level: unknown level '%s' "
                        "(use debug|info|warn|error)\n",
                        argv[read + 1]);
            }
            read += 2;
            continue;
        }
        if (!strcmp(a, "--resolution") && has_val) {
            /* Format: WxH (or WXH). Width must be a positive multiple of 8 (matches
               the engine's blitter / clip stride assumptions; same constraint as the
               compile-time check in RESOLUTION.H). Height bounded by RES_MAX_H
               (= ADELINE_MAX_Y_RES). */
            const char *val = argv[read + 1];
            const char *xp = strchr(val, 'x');
            if (xp == NULL)
                xp = strchr(val, 'X');
            int parsed = 0;
            if (xp && xp != val && xp[1] != '\0') {
                char *end_w = NULL;
                char *end_h = NULL;
                long w = strtol(val, &end_w, 10);
                long h = strtol(xp + 1, &end_h, 10);
                if (end_w == xp && end_h && *end_h == '\0' &&
                    w >= RES_MIN_W && h >= RES_MIN_H &&
                    w <= RES_MAX_W && h <= RES_MAX_H &&
                    (w & 7) == 0) {
                    s_have_resolution = 1;
                    s_res_x = w;
                    s_res_y = h;
                    parsed = 1;
                }
            }
            if (!parsed) {
                fprintf(stderr,
                        "[control] --resolution: invalid '%s' (need WxH; W%%8==0; "
                        "range %dx%d - %dx%d)\n",
                        val, RES_MIN_W, RES_MIN_H,
                        RES_MAX_W, RES_MAX_H);
            }
            read += 2;
            continue;
        }
        if (!strcmp(a, "--language") && has_val) {
            /* Accept either the full language name (English / Français / Deutsch /
               Español / Italiano / Portugues) or the 2-character code (EN / FR /
               DE / SP / IT / PO).

               Matched with EqualsIgnoringCaseAndEncoding, the same comparison
               InitLanguage() uses on the cfg, because the table above is UTF-8
               (this source file is) while argv is in whatever the console hands
               us: UTF-8 on a modern terminal, but the ANSI codepage from a
               Windows cmd.exe, where Español arrives as one byte for the tilde
               rather than two. A byte-wise strcasecmp only ever matched the
               spelling that happened to share our encoding, which is why the
               ASCII short codes always worked and the accented full names did
               not. */
            const char *val = argv[read + 1];
            int matched = -1;
            for (int n = 0; n < CONTROL_LANG_COUNT; n++) {
                if (EqualsIgnoringCaseAndEncoding(val, kControlLanguageFull[n]) ||
                    !strcasecmp(val, kControlLanguageShort[n])) {
                    matched = n;
                    break;
                }
            }
            if (matched >= 0) {
                s_have_language = 1;
                s_language = matched;
            } else {
                fprintf(stderr,
                        "[control] --language: invalid '%s' (valid: "
                        "English/Français/Deutsch/Español/Italiano/Portugues "
                        "or EN/FR/DE/SP/IT/PO)\n",
                        val);
            }
            read += 2;
            continue;
        }
        if (!strcmp(a, "--res-switch-test") && has_val) {
            /* Format: WxH@TICK (or WXH@TICK).  Width must satisfy the same
               --resolution validator (W%8==0, range RES_MIN_W..RES_MAX_W by
               RES_MIN_H..RES_MAX_H).  TICK is a positive tick count; Res_Switch
               will fire when Control_TickHook's counter passes it. */
            const char *val = argv[read + 1];
            const char *xp = strchr(val, 'x');
            if (xp == NULL)
                xp = strchr(val, 'X');
            const char *at = strchr(val, '@');
            int parsed = 0;
            if (xp && at && xp < at && xp != val && xp[1] != '\0' && at[1] != '\0') {
                char *end_w = NULL, *end_h = NULL, *end_t = NULL;
                long w = strtol(val, &end_w, 10);
                long h = strtol(xp + 1, &end_h, 10);
                long t = strtol(at + 1, &end_t, 10);
                if (end_w == xp && end_h == at && end_t && *end_t == '\0' &&
                    w >= RES_MIN_W && h >= RES_MIN_H &&
                    w <= RES_MAX_W && h <= RES_MAX_H &&
                    (w & 7) == 0 && t > 0) {
                    s_have_res_switch_test = 1;
                    s_res_switch_test_w = w;
                    s_res_switch_test_h = h;
                    s_res_switch_test_tick = t;
                    s_active = 1;
                    parsed = 1;
                }
            }
            if (!parsed) {
                fprintf(stderr,
                        "[control] --res-switch-test: invalid '%s' "
                        "(need WxH@TICK; W%%8==0; range %dx%d - %dx%d; TICK>0)\n",
                        val, RES_MIN_W, RES_MIN_H,
                        RES_MAX_W, RES_MAX_H);
            }
            read += 2;
            continue;
        }
        /* Deliberately not s_active: recording observes a run, it does not drive one.
           Arming the harness here would bypass the menu and boot straight into a scene,
           which is the opposite of what a flag that exists to capture the menu wants. */
        if (!strcmp(a, "--record") && read + 1 < *argc) {
            s_record_path = argv[read + 1];
            read += 2;
            continue;
        }
        if (!strcmp(a, "--replay") && read + 1 < *argc) {
            s_replay_path = argv[read + 1];
            read += 2;
            continue;
        }
        if (!strcmp(a, "--ignore-focus")) {
            s_ignore_focus = 1;
            read += 1;
            continue;
        }
        if (!strcmp(a, "--headless-gpu")) {
            /* --headless for the GPU renderers: no audio device and no visible window, but
               the real video driver, whose windows are created hidden. The dummy driver of
               --headless has no OpenGL or GPU device, so a GPU renderer falls back to
               software there; a hidden window keeps the device, and the frames it would
               have shown are still read back by --screenshot. */
            if (!g_platform.system.set_hidden_window()) {
                Log_Error("--headless-gpu: %s", g_platform.system.get_error());
                exit(EXIT_FAILURE);
            }
            if (!AIL_SetHeadless()) {
                Log_Error("Unable to select device-free audio for headless mode");
                exit(EXIT_FAILURE);
            }
            s_headless = 1;
            s_no_audio = 1;
            read += 1;
            continue;
        }
        if (!strcmp(a, "--headless")) {
            /* No window and no audio device: the supported way to run automation. A visible
               window pauses the game on focus loss (HandleEventsTimer) and a live audio thread
               branches the sim, so a windowed run is only reproducible for as long as nothing
               else touches the desktop.

               Host and audio device selection precedes initialisation:
               Control_ParseArgs runs first thing in the game entry point. */
            if (!g_platform.system.set_headless()) {
                Log_Error("Unable to enable headless mode: %s", g_platform.system.get_error());
                exit(EXIT_FAILURE);
            }
            if (!AIL_SetHeadless()) {
                Log_Error("Unable to select device-free audio for headless mode");
                exit(EXIT_FAILURE);
            }
            s_headless = 1;
            s_no_audio = 1;
            read += 1;
            continue;
        }
        if (!strcmp(a, "--no-autosave")) {
            /* Stop the run autosaving over the player's slots. An in-game scene transition
               calls AutoSaveGame(), so a --load + --tick run that walks the hero through a
               door rewrites autosave.lba on a real install. Explicit saves (menu Save, the
               console's `savebug`) still work: see SAVEGAME.CPP.

               Like --resolution, this describes the environment rather than requesting the
               automated boot path, so it does not set s_active. */
            Save_SetAutoDisabled(1);
            read += 1;
            continue;
        }
        if (!strcmp(a, "--no-pace")) {
            /* A recording holds the game to real time, for the player making it. A scripted
               run has no player, so the harness asks for the step without the wait: the
               recording is the same, only sooner. Describes the run, so no s_active. */
            Timer_RefusePacing(1);
            read += 1;
            continue;
        }
        if (!strcmp(a, "--no-audio")) {
            /* Boolean flag — skip InitAIL() and InitSampleDriver() at boot so
               the SDL audio subsystem never opens a stream and the dummy
               driver's nanosleep pacing (~58% of sys time on WSL2) never
               runs. The engine's audio playback paths already gate on
               Sample_Driver_Enabled / non-NULL stream — every call becomes a
               silent no-op when this is set. */
            s_no_audio = 1;
            read += 1;
            continue;
        }

        argv[write++] = argv[read++];
    }
    argv[write] = NULL;
    *argc = write;

    /* --boot starts at the title, where the player picks the game; a --load or a replay
       would pick it for them. */
    if (s_boot && (s_load_name || s_replay_path)) {
        fprintf(stderr, "[control] --boot: starts at the title menu, so it takes no %s; "
                        "load from the menu instead\n",
                s_load_name ? "--load" : "--replay");
        exit(2);
    }
    /* --demo makes every tick the attract reel's, and those never start the run. */
    if (s_boot && s_demo) {
        fprintf(stderr, "[control] --boot: starts at the title menu, so it takes no --demo\n");
        exit(2);
    }

    /* A batch run (one that advances ticks or quits on its own) has nobody watching the
       window, so never let focus loss stop its clock.

       --listen joins that set, and
       --ignore-focus states it outright. A socket-driven run has a driver, and the
       driver is in another window by definition, so a windowed --listen session
       froze the moment the operator alt-tabbed to type at it. */
    if (s_headless || s_have_tick || s_exit || s_have_listen || s_ignore_focus) {
        Timer_SetIgnoreFocus(1);
    }

    if (!s_headless && (s_have_tick || s_exit)) {
        fprintf(stderr,
                "[control] warning: batch run without --headless. The window still opens, "
                "and a live audio thread branches the simulation, so results (screenshots, "
                "--dump-state) may not reproduce. Pass --headless.\n");
    }
}

/* Called from main once the CLI is parsed. The recorder starts itself on its first
   input poll, which happens in every mode including the menus. */
void Control_ArmRecording(void) {
    if (s_record_path)
        Record_ArmRecord(s_record_path);
    else if (s_replay_path)
        Record_ArmReplay(s_replay_path);
}

int Control_IsActive(void) {
    return s_active;
}

/* Read by PERSO.CPP: a headless run must not open the modal game-data folder picker,
   which would hang forever with nobody to answer it. */
/* See Control_SetDigestVersion. Current unless a replay lowers it. */
static S32 s_digestVersion = CONTROL_DIGEST_VERSION;

int Control_IsHeadless(void) {
    return s_headless;
}

S32 Control_SetDigestVersion(S32 v) {
    /* A version this build has no fields for cannot be approximated by hashing the set
       it does have: the hashes would differ on every tick and the run would report a
       simulation that came apart at tick 0. Refused here so the caller can say which
       version it does not know. */
    if (v > CONTROL_DIGEST_VERSION)
        return 0;
    s_digestVersion = (v > 0) ? v : 1;
    return 1;
}

int Control_IsVerbose(void) {
    return s_verbose;
}

int Control_RecordTelemetry(void) {
    return s_record_telemetry;
}

int Control_ReplayOwnSettings(void) {
    return s_replay_own_settings;
}

int Control_HasLogLevel(void) {
    return s_have_log_level;
}

int Control_GetLogLevel(void) {
    return (int)s_log_level;
}

int Control_HasResolution(void) {
    return s_have_resolution;
}

long Control_GetResolutionX(void) {
    return s_res_x;
}

long Control_GetResolutionY(void) {
    return s_res_y;
}

int Control_HasLanguage(void) {
    return s_have_language;
}

int Control_GetLanguage(void) {
    return s_language;
}

int Control_HasFixedTimestep(void) {
    return s_have_fixed_timestep;
}

long Control_GetFixedTimestep(void) {
    return s_fixed_timestep;
}

int Control_HasVSync(void) {
    return s_have_vsync;
}

int Control_GetVSync(void) {
    return s_vsync;
}

int Control_NoAudio(void) {
    return s_no_audio;
}

/* The flag says what was asked for; this says what the run got, and the simulation reads
   the second one.

   Not `Sample_Driver_Enabled`, which answers a question one backend answers misleadingly:
   the null backend initialises, sets the flag, and then returns FALSE from every
   IsSamplePlaying, so reading the flag would report audio on a build with none. The
   backends answer for themselves instead. */
int Control_AudioActive(void) {
    return Sample_DriverPlaysSound() ? 1 : 0;
}

/* --- Boot ------------------------------------------------------------------- */
/* Resolve a --load name into GamePathname. Mirrors the ArgV[1] resolution in main():
   try as a direct path, then the save directory, then with a .lba suffix. */
static int control_resolve_save(const char *name) {
    char tmp[ADELINE_MAX_PATH];

    if (ExistsFileOrDir(name)) {
        copy_arg(GamePathname, ADELINE_MAX_PATH, name);
        return 1;
    }
    GetSavePath(GamePathname, ADELINE_MAX_PATH, name);
    if (ExistsFileOrDir(GamePathname))
        return 1;

    snprintf(tmp, sizeof(tmp), "%s.lba", name);
    GetSavePath(GamePathname, ADELINE_MAX_PATH, tmp);
    if (ExistsFileOrDir(GamePathname))
        return 1;

    return 0;
}

int Control_Begin(void) {
    /* Before the arming below rather than beside the rest of the hook state at the end of
       this function, which runs after it and would erase what the arming just recorded. */
    s_step_armed_tick = -1;

    /* Pin the deterministic clock before the boot/load path runs. With the virtual clock
       frozen (the hook only advances it once MainLoop starts), every ManageTime() during
       InitGame/ChangeCube banks a zero delta, so the base clock stays exactly the restored
       save value -- no boot wall-clock leaks into it. Harness-only; off by default. */
    if (s_have_fixed_dt) {
        Timer_EnableFixedDt((U32)s_fixed_dt);
        Control_NoteStepArmed();
        /* A present steps the clock only once a tick has advanced it, so boot presents
           leave it alone. Under --boot the title menu comes before any tick, and its fade
           waits on the clock: one step here lets every menu present step it, as a modal's
           do in play. */
        if (s_boot)
            Timer_FixedDtAdvance();
    }

    /* No human is watching a --exit run, so drop the ~60 fps vsync cap and let the loop
       run flat-out. Presentation only -- the rendered pixels and simulation state are
       unchanged (verified: dumps and screenshots are identical with vsync off). */
    Window_SetVSync(0);

    /* Attract/demo mode: the scene's scripts drive the hero along authored tracks (a
       "canned playthrough"), and dialogues/choices auto-advance on the game clock instead
       of waiting for input. BeginDemoSlide() sets DemoSlide = TRUE; that flag routes
       ChangeCube's seeding through Demo_RngSeed (SOURCES/OBJECT.CPP), which seeds from the
       cube number instead of TimerRefHR -- so the demo reel reproduces on every host
       (Linux/macOS/Windows) regardless of how much wall-clock elapses between
       BeginDemoSlide() and the first ChangeCube. Opt-in; default gameplay is unaffected.
       See issue #176. */
    if (s_demo)
        BeginDemoSlide();

    /* Arm projection capture before any InitGame/ChangeCube path that may call
       SetProjection. The boot path's first SetProjection (EXTFUNC.CPP at scene init)
       lands in the capture file once this is open. Hash and full-text sinks are
       independent and composable — either flag (or both) can be given.
       Harness-only; default off. */
    if (s_have_projrec) {
        if (!Projrec_BeginCapture(s_projrec_path))
            fprintf(stderr, "[control] --capture-projection: capture not armed\n");
    }
    if (s_have_projrec_hash) {
        if (!Projrec_BeginHashCapture(s_projrec_hash_path))
            fprintf(stderr, "[control] --projection-hash: hash capture not armed\n");
    }

    /* A replay carries the state it started from, so it does not need to be handed one.
       Only when the caller named no --load: an explicit one is the caller saying which
       game to boot, and a recording is not entitled to overrule that.

       This is what lets --replay stand on its own. Before it, both kinds of recording
       needed a --load and needed it for different reasons -- a `rec start` file only to
       have a live scene for its own deferred reload to land in (any save would do, the
       target was discarded), a --record file to reproduce the state it began from (the
       target mattered, and a wrong one diverged from tick 0 while still exiting 0). The
       recording answers both.

       The refusal is the other half and it is not optional. A replay whose starting state
       cannot be obtained must say so and stop, because the alternative is to boot fresh
       and replay the recording's input into a game it was never made in -- which produces
       a divergence report about a fault the run itself introduced, at exit 0. Exiting here
       and WITHOUT Control_End follows the setup-failure path directly below, and for the
       same reason it gives: artifacts written from a game that never loaded are plausible
       artifacts of the wrong scene. */
    Record_ArmedReplaySettings();
    if (!s_load_name) {
        const char *snap = NULL;
        switch (Record_ArmedReplayLoad(&snap)) {
        case 1:
            s_load_name = snap;
            fprintf(stderr, "[control] no --load; booting from the recording's own starting state\n");
            break;
        case -1:
            fprintf(stderr, "[control] replay: this recording carries no starting state, and no --load\n"
                            "[control]         was given. Pass the save the session was recorded from.\n");
            fflush(stderr);
            return 0;
        default:
            break;
        }
    }

    if (s_boot) {
        /* No game yet: the title menu starts one. */
        s_boot_waiting = 1;
    } else if (s_load_name) {
        if (!control_resolve_save(s_load_name)) {
            /* Report and bail without arming. The caller skips MainLoop and exits, so
               we don't depend on TheEnd being noreturn from inside here. */
            fprintf(stderr, "[control] load: save not found: %s\n", s_load_name);
            /* A name resolves against the user save directory, not the retail SAVE/ folder,
               so "not found" is most often a name the engine can't see rather than a typo.
               Name the way to list what it can. */
            fprintf(stderr, "[control] load: a name resolves in the save directory; pass a path,\n"
                            "[control]       or list the names with --exec \"listsaves\".\n");
            fflush(stderr);
            return 0;
        }
        if (!LoadGameCheck()) {
            fprintf(stderr, "[control] load: cut short or damaged, not loaded: %s\n", GamePathname);
            fflush(stderr);
            return 0;
        }
        /* Restore exactly as the menu's load_game path does: ChangeCube must run
           while FlagLoadGame is still set (InitGame(-1) sets it; MainLoop clears it
           at its top), otherwise the saved hero position is not restored. */
        InitGame(-1);
        ChangeCube();
        /* Close the timer bracket the load opened. LoadGame ends on an unmatched
           SaveTimer, and on a load ChangeCube takes neither half of its own bracket:
           the SaveTimer is gated on FlagChgCube, which is 0 on a fresh boot, and the
           RestoreTimer sits in the branch taken when FlagLoadGame is clear. So the
           call is net +1 and returning from here the depth is 1 with nothing left to
           close it. The menu does not have this problem, because its load_game label
           restores immediately after ChangeCube. Bypassing the menu means owning that
           step.

           Left open, the depth never falls back to 0, and every nested bracket for the
           rest of the run is inert: only the outermost RestoreTimer rewinds the clock.
           A modal cinematic in a batch run then keeps its whole duration in the game
           clock, where the same cinematic in a played game gives it back. Measured on
           a load run driven into a found-object cinematic, that was 432 ms the clock
           should not have had.

           Not about boot wall time. Under --fixed-dt the virtual clock is already
           frozen for the whole load, above, so every ManageTime in here banks a zero
           delta and the base clock is the restored save value either way. This is
           about the depth alone. */
        /* Deferred when the step is not armed yet, and that is the whole point. This
           close calls ManageTime, which samples the clock. With the step armed the sample
           is the frozen virtual one and the call banks nothing; without it the sample is
           the host clock and the call banks real elapsed time that the rewind then throws
           away. A recording started mid-session from the console is unarmed here and its
           replay is armed, so doing it now makes the two runs spend this moment in
           different clock regimes, and the run diverges hundreds of ticks later.

           Waiting until the step is armed puts both ends in the same regime. It does not
           make them do it on the same tick, and it does not need to: what has to match is
           that neither banks host time, not when the bookkeeping happens. */
        if (Timer_FixedDtActive())
            RestoreTimer();
        else
            s_bracket_close_pending = 1;
        FlagFade = FALSE;
        /* Upload the scene palette by hand, because clearing FlagFade above is
           what stops it happening on its own. Nothing in the engine sets the
           video palette as its own step: the menu's load path gets it from
           ZoomSavedGame's closing PaletteSync, and the in-game path gets it from
           the fade-in FlagFade arms. A batch run wants neither animation, so
           both palette uploads go with them and every present maps a correctly
           composed Log through an all-black table -- a black window, with audio
           and simulation running normally.

           Invisible to the harness's own eyes, which is why it could sit here:
           --shot writes SavePNG(Log, PtrPal), reading the game's palette rather
           than the video one, so screenshots came out correct while the window
           showed nothing. Only a readback of the presented frame separates the
           two. */
        Palette(PtrPal);
    } else {
        /* Fresh start; mirrors the proven debug cube-select path (InitGame(1) then
           MainLoop, whose first iteration loads NewCube == 0). */
        InitGame(1);
    }

#ifndef ENABLE_POLY_RECORDING
    if (s_have_polyrec)
        fprintf(stderr, "[control] --polyrec ignored: built without ENABLE_POLY_RECORDING\n");
#endif

    s_hook_calls = 0;
    s_finalized = 0;
    s_left_for_menu = 0;
    s_replay_stream_done = 0;
    s_captured_at_stream_end = 0;
    s_left_for_menu_tick = -1;
    s_armed = 1;
    return 1;
}

void Control_DumpStateTo(const char *path) {
    if (!path || !path[0])
        return;
    control_dump_state(path);
}

void Control_ServiceListen(void) {
    if (!s_have_listen)
        return;
    /* Opened on the first present rather than the first tick: the menu and every
       cinematic run their own loop, so a listener that waited for MainLoop would
       never open at all for a run that starts at the menu. Both calls below are
       non-blocking: with nobody connected this is one failed accept(). */
    if (!s_listen_started) {
        s_listen_started = 1;
        ControlServer_Start((int)s_listen_port);
    }
    ControlServer_Poll();
}

/* --- Tick driver ------------------------------------------------------------ */
static long control_effective_ticks(void) {
    long n = s_have_tick ? s_tick : 0;
    if ((s_have_shot || s_have_polyrec) && n < 1)
        n = 1; /* a rendered artifact needs at least one completed AffScene */
    return n;
}

/* The command line's commands run as a console script, so `wait` and `exec` work in
   them: `--exec "cube 154; wait 10; teleport actor 3"` is one flag. `flags` adds to
   COMMAND_LINE: --exec and --exec-at text keeps a `//` inside an argument. */
/* ===== waitfor ===================================================================
 *
 * The engine's half of a script's `waitfor <condition>` (CONSOLE_SCRIPT.H). Asked at
 * every poll while a menu or a dialogue has the frame, and at every tick. */

/* Keyboard polls since the last tick. Two or more means something other than MainLoop
   is polling: a menu, a dialogue, a fade. */
static U32 s_polls_since_tick = 0;
/* A game tick has run (not the attract reel's): before one there is no play to be in. */
static int s_game_ticked = 0;
static int control_key_any_pressing(void); /* with the key holds, below */

/* The game's own loop is ticking: at most the one poll MainLoop takes each tick, and not
   the attract reel, which ticks MainLoop with DemoSlide set. */
static int control_in_play(void) {
    return s_game_ticked && s_polls_since_tick <= 1 && !DemoSlide;
}

/* ASCII case folded; the game font's own bytes compare as they are. */
static int control_cond_same(const char *a, const char *b, size_t n) {
    size_t i;
    for (i = 0; i < n; i++) {
        unsigned char x = (unsigned char)a[i], y = (unsigned char)b[i];
        if (x >= 'A' && x <= 'Z')
            x = (unsigned char)(x - 'A' + 'a');
        if (y >= 'A' && y <= 'Z')
            y = (unsigned char)(y - 'A' + 'a');
        if (x != y)
            return 0;
        if (x == 0)
            return 1;
    }
    return 1;
}

static int control_cond_equal(const char *a, const char *b) {
    return strlen(a) == strlen(b) && control_cond_same(a, b, strlen(a));
}

/* The first word, and the rest after the blanks that follow it. */
static int control_cond_word(const char *cond, const char *word, const char **rest) {
    size_t n = strlen(word);
    if (!control_cond_same(cond, word, n) || (cond[n] != '\0' && cond[n] != ' '))
        return 0;
    cond += n;
    while (*cond == ' ')
        cond++;
    *rest = cond;
    return 1;
}

/* What is on screen, in the words the conditions use, for a waitfor that never held. */
static void control_cond_describe(char *why, size_t cap) {
    char page[128], cursor[256];
    S32 isMain = 0;
    S32 dial = Dial_ScriptState();
    if (dial)
        snprintf(why, cap, "%s", dial == 2 ? "dialog" : "dialog, still writing");
    else if (Options_ScriptState(page, sizeof page, cursor, sizeof cursor))
        snprintf(why, cap, "menu %s, cursor %s", page, cursor);
    else if (GameMenu_ScriptState(&isMain, cursor, sizeof cursor))
        snprintf(why, cap, "%s, cursor %s", isMain ? "title" : "gamemenu", cursor);
    else if (control_in_play())
        snprintf(why, cap, "play");
    else
        snprintf(why, cap, "none of the conditions (a cutscene, a video, a fade?)");
}

/* The conditions themselves; control_script_condition adds what is on screen. */
static int control_script_condition_1(const char *cond, char *why, size_t cap) {
    char page[128], cursor[256];
    const char *arg;
    S32 isMain = 0;
    /* A dialogue opened over a menu has the frame and takes the keys. */
    const int dialog = Dial_ScriptState() != 0;

    if (control_cond_word(cond, "menu", &arg)) {
        if (dialog)
            return 0;
        if (!Options_ScriptState(page, sizeof page, NULL, 0))
            return 0;
        return !arg[0] || control_cond_equal(page, arg);
    }
    if (control_cond_word(cond, "cursor", &arg)) {
        if (!arg[0]) {
            snprintf(why, cap, "name the row: waitfor cursor <row>");
            return -1;
        }
        if (dialog)
            return 0;
        if (Options_ScriptState(NULL, 0, cursor, sizeof cursor) ||
            GameMenu_ScriptState(&isMain, cursor, sizeof cursor))
            return control_cond_equal(cursor, arg);
        return 0;
    }
    /* The main game menu, whichever menu draws it. */
    if (control_cond_word(cond, "title", &arg) && !arg[0])
        return !dialog && ((GameMenu_ScriptState(&isMain, NULL, 0) && isMain) ||
                           (Options_ScriptState(page, sizeof page, NULL, 0) && control_cond_equal(page, "Game menu")));
    if (control_cond_word(cond, "gamemenu", &arg) && !arg[0])
        return !dialog && GameMenu_ScriptState(NULL, NULL, 0);
    if (control_cond_word(cond, "play", &arg) && !arg[0])
        return control_in_play();
    /* A dialogue box with its page written, waiting for a key; the next one turns it. */
    if (control_cond_word(cond, "dialog", &arg) && !arg[0])
        return Dial_ScriptState() == 2;
    snprintf(why, cap, "conditions are menu [page], cursor <row>, title, gamemenu, play, dialog");
    return -1;
}

static int control_script_condition(const char *cond, char *why, size_t cap) {
    const char *arg;
    int got = control_script_condition_1(cond, why, cap);
    int pressing = 0;
    /* A menu is ready for the next key once the last one is up: the 1997 menus take no
       Enter while the Down that moved the cursor is still held. A key asked for at once
       but not down yet counts too, or a condition that holds before the key lands, as a
       dialogue's page wait does, would let the script arm every press at once. Not for
       play, where a script may be holding a walk while it waits. */
    if (got > 0 && !control_cond_word(cond, "play", &arg) && control_key_any_pressing()) {
        got = 0;
        pressing = 1;
    }
    if (got == 0) {
        control_cond_describe(why, cap);
        if (pressing) {
            size_t n = strlen(why);
            snprintf(why + n, cap - n, "; a key the script pressed is not up yet");
        }
    }
    return got;
}

/* A run from the command line that stops short did not do what the command line asked:
   end the run now, failed, rather than leave it standing in a menu until the timeout. */
static void control_script_failed(int flags, const char *label, const char *why) {
    if (!s_active || !(flags & CONSOLE_SCRIPT_COMMAND_LINE))
        return;
    fprintf(stderr, "[control] %s: %s\n", label, why);
    fflush(stdout);
    TheEnd(PROGRAM_FAIL, "control: a script from the command line stopped short");
}

static unsigned long control_script_clock(void) {
    return (unsigned long)g_platform.system.ticks_ms();
}

/* onscreen: what waitfor sees now, so a script's author can read the words to wait on. */
static void cmd_onscreen(int argc, const char *argv[]) {
    char now[256];
    (void)argc;
    (void)argv;
    control_cond_describe(now, sizeof now);
    Console_Print("onscreen: %s", now);
}

static void control_script_hooks(void) {
    static int registered = 0;
    if (!registered) {
        registered = 1;
        Console_EnsureRegistered();
        Console_RegisterCommandEx("onscreen", cmd_onscreen, "Say what a script's waitfor sees now",
                                  "onscreen",
                                  "Prints the menu and the row under the cursor, the title menu, a "
                                  "dialogue, or play, in the words waitfor takes.");
    }
    Console_ScriptSetConditionHook(control_script_condition);
    Console_ScriptSetClock(control_script_clock);
    Console_ScriptSetFailHook(control_script_failed);
}

static void control_run_commands(const char *cmds, const char *label, int flags) {
    if (!cmds || !cmds[0])
        return;
    control_script_hooks();

    /* Mirror console output to stdout so --exec results are observable / testable. */
    Console_SetLineSinkForTests(control_console_echo);
    Console_EnsureRegistered();
    if (!Console_ScriptRunText(cmds, label, CONSOLE_SCRIPT_COMMAND_LINE | flags)) {
        fprintf(stderr, "[control] %s was refused, so it never ran (the reason is on stdout)\n", label);
        s_scripts_refused++;
    }
}

static void control_run_exec(void) {
    if (s_have_exec_file)
        control_run_commands(s_exec_file, s_exec_file_label, 0);
    if (s_have_exec)
        control_run_commands(s_exec, "--exec", CONSOLE_SCRIPT_NO_INLINE_COMMENTS);
}

int Control_BootTitle(void) {
    return s_boot != 0;
}

int Control_BootLogos(void) {
    return s_boot == CONTROL_BOOT_LOGOS;
}

void Control_BootScripts(void) {
    if (s_boot)
        control_run_exec();
}

/* Once, at startup, before the logos and the title menu, armed or not, as Quake
   runs its autoexec. A missing file is the usual case and says nothing. What
   follows a `wait` runs on game ticks; the title screen's attract reel ticks
   MainLoop too, with DemoSlide set, and the tick hook holds autoexec through it. */
void Control_RunAutoexec(void) {
    char path[ADELINE_MAX_PATH];
    char dir[ADELINE_MAX_PATH];
    FILE *f;

    control_script_hooks(); /* for a player's exec too, autoexec or not */
    if (s_autoexec_done || s_no_autoexec || s_replay_path)
        return;
    s_autoexec_done = 1;
    GetDefaultUserDir(dir);
    snprintf(path, sizeof path, "%s%s%s", dir,
             (dir[0] && dir[strlen(dir) - 1] != '/' && dir[strlen(dir) - 1] != '\\') ? "/" : "",
             CONTROL_AUTOEXEC_NAME);
    f = fopen(path, "rb");
    if (f == NULL)
        return;
    fclose(f);
    /* In the log as well, where a player who never opens the console can see it ran. */
    Log_Info("Autoexec   %s", path);
    /* A harness run mirrors it like its own commands, so a fixture sees what ran. At
       startup the harness is asked for (s_active) but not armed yet. */
    if (s_active)
        Console_SetLineSinkForTests(control_console_echo);
    Console_EnsureRegistered();
    Console_ScriptRunFile(path, CONTROL_AUTOEXEC_NAME, CONSOLE_SCRIPT_OVERLAY | CONSOLE_SCRIPT_AUTOEXEC);
}

/* Fire any --exec-at whose tick has come. `tick` is 0-based, matching --verbose and
   --dump-state, so --exec and --exec-at 0 are the same moment. Compares with >= rather
   than == so a batch that starts past the requested tick still runs it once. */
static void control_run_exec_at(long tick) {
    int i;
    for (i = 0; i < s_exec_at_count; i++) {
        if (!s_exec_at[i].fired && tick >= s_exec_at[i].tick) {
            char label[32];
            s_exec_at[i].fired = 1;
            snprintf(label, sizeof label, "--exec-at %ld", s_exec_at[i].tick);
            control_run_commands(s_exec_at[i].cmds, label, CONSOLE_SCRIPT_NO_INLINE_COMMENTS);
        }
    }
}

static void control_console_echo(const char *line) {
    printf("[control] %s\n", line);
}

/* --- State dump ------------------------------------------------------------- */
static void json_str(FILE *f, const char *s) {
    fputc('"', f);
    for (; s && *s; s++) {
        unsigned char c = (unsigned char)*s;
        if (c == '"' || c == '\\') {
            fputc('\\', f);
            fputc(c, f);
        } else if (c == '\n') {
            fputs("\\n", f);
        } else if (c == '\t') {
            fputs("\\t", f);
        } else if (c < 0x20) {
            fprintf(f, "\\u%04x", c);
        } else {
            fputc(c, f);
        }
    }
    fputc('"', f);
}

static void control_dump_state(const char *path) {
    FILE *f = fopen(path, "wb");
    T_OBJET *hero;
    long ticks_done;

    if (!f) {
        fprintf(stderr, "[control] dump-state: cannot open %s\n", path);
        return;
    }

    hero = &ListObjet[NUM_PERSO];
    ticks_done = s_hook_calls > 0 ? s_hook_calls - 1 : 0;

    fprintf(f, "{\n");
    fprintf(f, "  \"schema\": 1,\n");
    fprintf(f, "  \"tick\": %ld,\n", ticks_done);
    fprintf(f, "  \"timer_ref_hr\": %u,\n", (unsigned int)TimerRefHR);
    /* The wall clock beside the game clock, so a reader can ask how fast the game ran
       between two dumps rather than only how far it got. Over a whole run that question
       answers itself badly -- boot is inside the wall time and outside the game time --
       so the pair is only worth much across a window, which is exactly what it takes to
       see a modal: a fade or a dialogue box advances game time in its own loop, and
       whether it spends real time on it is invisible in any figure averaged over a
       session. Unrelated to the pinned clock: always the host's. */
    fprintf(f, "  \"wall_ms\": %u,\n", (unsigned int)g_platform.system.ticks_ms());
    /* What ManageTime would read right now: the pinned clock when one is armed, the host
       clock otherwise. Beside wall_ms this gives the rate the game is running at, which
       timer_ref_hr cannot -- that one is the accumulated play time and moves backwards
       through a scene change or a load, so a window bracketing one reads negative. This
       is monotonic while the clock is armed, and on a run with no pinned clock it is the
       wall clock, so the ratio is 1 by construction and the check still means something. */
    fprintf(f, "  \"clock_src_ms\": %u,\n", (unsigned int)Timer_ClockSource());
    fprintf(f, "  \"fps\": %d,\n", (int)NbFramePerSecond);
    fprintf(f, "  \"throws\": %d,\n", (int)DbgHeroThrows);
    fprintf(f, "  \"action_resets\": %d,\n", (int)DbgHeroActionResets);

    /* Per-boundary input flow (SYSTEM/INPUT_FLOW.H). Counts, not rates: a
       reader compares the two sides of a boundary and the gap is what that
       layer lost. Cumulative for the run, so a harness reads it once at the
       end rather than sampling. */
    fprintf(f,
            "  \"input_flow\": { \"key_down_events\": %u, \"key_up_events\": %u, "
            "\"polled_rises\": %u, \"polls\": %u, "
            "\"tabkey_rises\": %u, \"input_rises\": %u, \"input_rises_masked\": %u, "
            "\"frames_with_edge\": %u, \"frames_with_edge_skipped\": %u, "
            "\"action_edges_skipped\": %u },\n",
            (unsigned)InputFlow.KeyDownEvents, (unsigned)InputFlow.KeyUpEvents,
            (unsigned)InputFlow.PolledRises, (unsigned)InputFlow.PollsSampled,
            (unsigned)InputFlow.TabKeyRises, (unsigned)InputFlow.InputRises,
            (unsigned)InputFlow.InputRisesMasked,
            (unsigned)InputFlow.FramesWithEdge, (unsigned)InputFlow.FramesWithEdgeSkipped,
            (unsigned)InputFlow.ActionEdgesSkipped);

    fprintf(f,
            "  \"scene\": { \"island\": %d, \"cube\": %d, \"cube_mode\": \"%s\", "
            "\"num_objects\": %d, \"num_zones\": %d, \"num_tracks\": %d, \"num_patches\": %d, "
            "\"render_w\": %u, \"render_h\": %u },\n",
            (int)Island, (int)NumCube, CubeMode == CUBE_INTERIEUR ? "interior" : "exterior",
            (int)NbObjets, (int)NbZones, (int)NbBrickTrack, (int)NbPatches,
            (unsigned)ModeDesiredX, (unsigned)ModeDesiredY);

    fprintf(f,
            "  \"hero\": { \"x\": %d, \"y\": %d, \"z\": %d, "
            "\"alpha\": %d, \"beta\": %d, \"gamma\": %d, "
            "\"life\": %d, \"behaviour\": %d, \"weapon\": %d, "
            "\"body\": %d, \"anim\": %d, \"gen_anim\": %d, \"last_frame\": %d, \"nb_frames\": %d, "
            "\"move\": %d, \"zone_sce\": %d, \"flags\": %u, \"work_flags\": %u },\n",
            (int)hero->Obj.X, (int)hero->Obj.Y, (int)hero->Obj.Z,
            (int)hero->Obj.Alpha, (int)hero->Obj.Beta, (int)hero->Obj.Gamma,
            (int)hero->LifePoint, (int)Comportement, (int)Weapon,
            (int)hero->Obj.Body.Num, (int)hero->Obj.Anim.Num, (int)hero->GenAnim,
            (int)hero->Obj.LastFrame, (int)hero->Obj.NbFrames,
            (int)hero->Move, (int)hero->ZoneSce, (unsigned int)hero->Flags,
            (unsigned int)hero->WorkFlags);

    /* Where the camera is and who is deciding that. `zone`, `forced` and `cine` say
     * whether an authored shot or a cutscene holds the view rather than the player's
     * own camera, which is the difference between a fixture asserting on what it set
     * up and one asserting on a shot it never noticed taking over. */
    fprintf(f,
            "  \"camera\": { \"beta\": %d, \"alpha\": %d, \"gamma\": %d, \"add_beta\": %d, "
            "\"distance\": %d, \"offset_x\": %d, \"offset_y\": %d, \"offset_z\": %d, "
            "\"follow\": %d, \"hold_angle\": %d, \"base_dist\": %d, \"view\": %d, "
            "\"zone\": %d, \"forced\": %d, \"cine\": %d },\n",
            (int)BetaCam, (int)AlphaCam, (int)GammaCam, (int)AddBetaCam,
            (int)VueDistance, (int)VueOffsetX, (int)VueOffsetY, (int)VueOffsetZ,
            (int)FollowCamera, (int)FollowCamHoldAngle, (int)FollowCamBaseDist, (int)VueCamera,
            (int)CameraZone, (int)FlagCameraForcee, (int)CinemaMode);

    fprintf(f,
            "  \"inventory\": { \"magic_level\": %d, \"magic_point\": %d, "
            "\"gold\": %d, \"zlitos\": %d, \"keys\": %d, \"clover_boxes\": %d },\n",
            (int)MagicLevel, (int)MagicPoint, (int)NbGoldPieces, (int)NbZlitosPieces,
            (int)NbLittleKeys, (int)NbCloverBox);

    fprintf(f, "  \"actors\": [");
    {
        S32 i;
        for (i = 0; i < NbObjets; i++) {
            T_OBJET *o = &ListObjet[i];
            fprintf(f,
                    "%s\n    { \"index\": %d, \"x\": %d, \"y\": %d, \"z\": %d, \"beta\": %d, "
                    "\"life\": %d, \"body\": %d, \"anim\": %d, \"move\": %d, \"flags\": %u, "
                    "\"armure\": %d, \"nb_bonus\": %d }",
                    i ? "," : "", (int)i,
                    (int)o->Obj.X, (int)o->Obj.Y, (int)o->Obj.Z, (int)o->Obj.Beta,
                    (int)o->LifePoint, (int)o->Obj.Body.Num, (int)o->Obj.Anim.Num,
                    (int)o->Move, (unsigned int)o->Flags,
                    /* What separates a combatant from a body standing in a room.
                       Armure is damage resistance; NbBonus is what it drops when
                       killed. Neither is proof on its own, which is why the survey
                       that uses them confirms a candidate by hitting it. */
                    (int)o->Armure, (int)o->NbBonus);
        }
    }
    fprintf(f, "%s],\n", NbObjets ? "\n  " : "");

    fprintf(f, "  \"vars\": { \"count\": %d, \"nonzero\": {", (int)MAX_VARS_GAME);
    {
        int i, first = 1;
        for (i = 0; i < MAX_VARS_GAME; i++) {
            if (ListVarGame[i] != 0) {
                fprintf(f, "%s \"%d\": %d", first ? "" : ",", i, (int)ListVarGame[i]);
                first = 0;
            }
        }
    }
    fprintf(f, " } },\n");

    /* Scene (cube) Life variables. Together with the game vars above these are the quest state,
       so a corpus of saves dumped through this is a timeline of quest progression. */
    fprintf(f, "  \"vars_cube\": { \"count\": %d, \"nonzero\": {", (int)MAX_VARS_CUBE);
    {
        int i, first = 1;
        for (i = 0; i < MAX_VARS_CUBE; i++) {
            if (ListVarCube[i] != 0) {
                fprintf(f, "%s \"%d\": %d", first ? "" : ",", i, (int)ListVarCube[i]);
                first = 0;
            }
        }
    }
    fprintf(f, " } },\n");

    fprintf(f, "  \"log\": [");
    {
        const char *lines[16];
        int n = Console_GetScrollback(lines, 16);
        int i;
        for (i = 0; i < n; i++) {
            fprintf(f, "%s\n    ", i ? "," : "");
            json_str(f, lines[i]);
        }
        fprintf(f, "%s]\n", n ? "\n  " : "");
    }

    fprintf(f, "}\n");
    fclose(f);
}

int Control_ScreenshotWindow(const char *path) {
    const U32 w = (U32)ModeDesiredX;
    const U32 h = (U32)ModeDesiredY;
    if (!GpuRenderer_IsActive() || w == 0 || h == 0)
        return 0;
    U32 *shown = (U32 *)malloc(w * h * sizeof(U32));
    const int ok = shown && GpuRenderer_ReadbackWindow(shown, w, h);
    if (ok) {
        const S32 saved = SavePNGRGB((char *)path, shown, (S32)w, (S32)h);
        Control_NoteScreenshot(path, saved);
        if (saved)
            Log_Info("[control] %s: saved what the window showed", path);
    }
    free(shown);
    return ok;
}

static char s_framedump[ADELINE_MAX_PATH] = "";
static int s_framedumpCount = 0;

int Control_Framedump(const char *folder) {
    const int count = s_framedumpCount;
    snprintf(s_framedump, sizeof(s_framedump), "%s", folder ? folder : "");
    s_framedumpCount = 0;
    return count;
}

/* An 8-bit frame as software presents it, the new menu's title painted over it. */
static void FrameInColour(U32 *out, U8 *pixels, U32 w, U32 h, const U8 *palette) {
    for (U32 i = 0; i < w * h; i++) {
        const U8 *c = palette + pixels[i] * 3;
        out[i] = 0xFF000000u | (U32)c[0] << 16 | (U32)c[1] << 8 | c[2];
    }
    Options_PaintOver(out, w * (U32)sizeof(U32), w, h, pixels, palette);
}

void Control_FramedumpPresented(void) {
    if (!s_framedump[0])
        return;
    const U32 w = ModeResX;
    const U32 h = ModeResY;
    U32 *shown = (U32 *)malloc(w * h * sizeof(U32));
    if (!shown)
        return;
    /* Software: Phys in the palette in force, which a fade moves away from PtrPal. */
    if (!GpuRenderer_IsActive() || !GpuRenderer_ReadbackWindow(shown, w, h)) {
        U8 palette[256 * 3];
        const U32 *lut = GL_GetPaletteLUT();
        for (S32 i = 0; i < 256; i++) {
            palette[i * 3] = (U8)(lut[i] >> 16);
            palette[i * 3 + 1] = (U8)(lut[i] >> 8);
            palette[i * 3 + 2] = (U8)lut[i];
        }
        FrameInColour(shown, (U8 *)Phys, w, h, palette);
    }
    char path[ADELINE_MAX_PATH + 16];
    snprintf(path, sizeof(path), "%s/%05d.png", s_framedump, ++s_framedumpCount);
    SavePNGRGB(path, shown, (S32)w, (S32)h);
    free(shown);
}

void Control_NoteScreenshot(const char *path, S32 saved) {
    if (!saved && s_shots_missing++ == 0)
        snprintf(s_shot_missing, sizeof(s_shot_missing), "%s", path);
}

void Control_TakePendingScreenshot(void) {
    char path[ADELINE_MAX_PATH];
    int isPng = 0;
    if (!Console_HasPendingScreenshot(path, sizeof(path), &isPng) || !isPng)
        return;
    Console_ClearPendingScreenshot();
    Control_ScreenshotTo(path);
}

static void control_screenshot_lost(const char *path, const char *why) {
    LogPrintf("Error: Failed to save screenshot to %s (%s)\n", path, why);
    Control_NoteScreenshot(path, FALSE);
}

void Control_DropPendingScreenshot(const char *why) {
    char path[ADELINE_MAX_PATH];
    if (!Console_HasPendingScreenshot(path, sizeof(path), NULL))
        return;
    Console_ClearPendingScreenshot();
    control_screenshot_lost(path, why);
}

int Control_ScreenshotsMissing(void) {
    if (control_in_play())
        Control_TakePendingScreenshot();
    Control_DropPendingScreenshot("the run ended first");
    /* `exit` before the tick budget is spent never gets to --screenshot's. */
    if (s_have_shot && !s_finalized)
        control_screenshot_lost(s_shot_path, "the run ended first");
    if (!s_active || s_shots_missing == 0)
        return 0;
    fprintf(stderr, "[control] %d screenshot(s) asked for and not written, the first %s\n",
            s_shots_missing, s_shot_missing);
    fflush(stderr);
    return s_shots_missing;
}

void Control_ScreenshotTo(const char *path) {
    /* Capture the frame the player sees. On software that is Log (the
       presented buffer). Under a GPU backend the window shows the offscreen
       target with Log's overlay drawn over it by the present's shaders, so
       ask the backend for that frame: the same quads drawn again into a
       texture and read back, which shows what the window did, holes and
       opaque rects included. Screen is a secondary buffer that only holds
       the clean brick background, so it misses the per-frame 3D models and
       the foreground-brick re-blit. */
    if (Control_ScreenshotWindow(path))
        return;
    if (GpuRenderer_IsActive())
        Log_Warn("[control] %s: no window capture, composing Log over the target instead", path);
    Control_ScreenshotFrom(path, (const U8 *)Log, (U32)ModeDesiredX, (U32)ModeDesiredY);
}

void Control_ScreenshotFrom(const char *path, const U8 *pixels, U32 width, U32 height) {
    const U32 w = width;
    const U32 h = height;
    if (GpuRenderer_IsActive() && w > 0 && h > 0) {
        U32 *presented = (U32 *)malloc(w * h * sizeof(U32));
        if (presented && GpuRenderer_ReadbackPresented(presented, w, h)) {
            U32 *composed = (U32 *)malloc(w * h * sizeof(U32));
            if (composed) {
                const U8 *logMem = pixels;
                const U8 *pal = (const U8 *)PtrPal;
                for (U32 y = 0; y < h; y++) {
                    for (U32 x = 0; x < w; x++) {
                        const U8 idx = logMem[y * w + x];
                        if (idx == 0) {
                            /* Transparent overlay: the FBO 3D shows through,
                               matching PresentFrame's paletteLUT[0] alpha 0. */
                            composed[y * w + x] = presented[y * w + x];
                        } else {
                            composed[y * w + x] =
                                ((U32)pal[idx * 3 + 0] << 16) |
                                ((U32)pal[idx * 3 + 1] << 8) |
                                (U32)pal[idx * 3 + 2];
                        }
                    }
                }
                Control_NoteScreenshot(path, SavePNGRGB((char *)path, composed, (S32)w, (S32)h));
                free(composed);
                free(presented);
                return;
            }
            free(presented);
        } else {
            free(presented);
        }
    }
    if (Options_PaintsOver()) { /* what is painted over the palette's frame needs true colour */
        U32 *shown = (U32 *)malloc(w * h * sizeof(U32));
        if (shown) {
            FrameInColour(shown, (U8 *)pixels, w, h, (const U8 *)PtrPal);
            Control_NoteScreenshot(path, SavePNGRGB((char *)path, shown, (S32)w, (S32)h));
            free(shown);
            return;
        }
    }
    Control_NoteScreenshot(path, SavePNG((char *)path, (void *)pixels, (S32)w, (S32)h, PtrPal));
}

void Control_ClearCaptureTarget(void) {
    if (!GpuRenderer_IsActive()) {
        return;
    }
    /* Index 0, not the scene's clear colour: the cleanroom golden is black
       behind the UI, and an exterior's fog fill would show through wherever
       Log stays transparent. */
    GpuRenderer_SetSceneClearIndex(0);
    /* Deferred by the backend until the frame's first pass or present, so the
       target goes black on the next present even though a modal menu draws no
       GPU geometry of its own. */
    GpuRenderer_ClearFBO();
}

/* The capture half of finalize: dump/screenshot only, no exit. Shared by the tick-budget
   path (control_finalize) and the natural-return path (Control_End). Idempotent. */
static void control_capture(void) {
    if (s_finalized)
        return;
    s_finalized = 1;

    if (s_have_dump)
        control_dump_state(s_dump_path);
    if (s_have_shot)
        Control_ScreenshotTo(s_shot_path);
    /* Flush projection capture last so any final-frame SetProjection from the dump/
       screenshot present path is included. End is idempotent; safe even if never armed,
       and closes both sinks in one call. */
    if (s_have_projrec || s_have_projrec_hash)
        Projrec_EndCapture();
}

static void control_finalize(void) {
    /* One asked for on this very tick: the run ends before MainLoop gets to it. */
    Control_TakePendingScreenshot();
    control_capture();

    /* The tick budget is spent, so the hook that polls the socket is about to stop
       running. Close it rather than leave a listener nothing will ever answer. */
    ControlServer_Stop();

    if (s_exit) {
        /* An --exec-at whose tick the run never reached did not do what the command line
           asked for, so it must not pass for a clean run. This is where an --exit run ends,
           so the check belongs here as well as on main()'s natural-end path. */
        int unfired = Control_UnfiredExecAt();
        int missing = Control_ScreenshotsMissing();

        fflush(stdout);
        TheEnd(unfired > 0 || missing > 0 ? PROGRAM_FAIL : PROGRAM_OK,
               unfired > 0   ? "control: a command from the command line never ran"
               : missing > 0 ? "control: a screenshot was not written"
                             : "");
    }
    /* Not exiting: stop mirroring console output (the game keeps running and would
       otherwise echo every later console line), disarm, and hand control back. */
    Console_SetLineSinkForTests(NULL);
    s_armed = 0;
}

void Control_End(void) {
    /* MainLoop returned without hitting the --tick budget (e.g. LM_THE_END at cube 218
       on the attract reel). Capture the dump/screenshot the caller asked for; main()
       will then call TheEnd() as it does for any harness run. No-op if the tick-budget
       path already finalized, the harness was never active, or no capture was asked. */
    if (!s_active || s_finalized)
        return;

    /* Except for the one early return that is not benign. The in-game menu is a return
       from MainLoop (SOURCES/PERSO.CPP), and the harness path calls MainLoop once, so a
       replay whose recording opens a menu ends the run there -- with the stream unread
       and the game standing somewhere SHORT of where the recording goes. Artifacts from
       that describe a state the recording passed through on its way somewhere else,
       which is the "plausible artifacts of the wrong scene" the setup-failure path
       refuses to write, one step later in the run. Say what happened and write nothing;
       main() turns it into a non-zero status. */
    /* Reported whatever the run was doing, because the artifacts are equally unintended
       either way: the run ended at a menu rather than at the bound the caller set, so a
       --dump-state or --screenshot is of the state ESC was pressed in. Fatal only under a
       replay, where it is unambiguous -- the recording had more to give and the run
       stopped short. Outside one, an early return here is a run doing something this
       harness has no opinion about, and failing it would change the verdict of runs
       nobody has complained about. */
    /* And only when the menu is why the run stopped early. Once the menu is a pause the
       run comes back from, a recording whose player ends a session at one is replayed to
       its last poll and then reports here anyway, because the flag describes the final
       MainLoop return and that return was the menu. Said then, it names a run that
       reproduced the whole recording as one that stopped short, and withholds the
       artifacts of a state the caller is entitled to. The stream having run out is what
       separates the two, and it is already tracked. */
    if (s_left_for_menu && !s_replay_stream_done) {
        if (Record_IsReplaying())
            fprintf(stderr,
                    "[control] replay: the recording opened the in-game menu at tick %ld and the "
                    "run ends there.\n"
                    "[control]         The menu is a return from MainLoop and a harness run enters "
                    "it once, so the rest\n"
                    "[control]         of the recording is unread.\n",
                    s_left_for_menu_tick);
        else
            fprintf(stderr,
                    "[control] the in-game menu opened at tick %ld and the run ends there, short "
                    "of its tick budget.\n",
                    s_left_for_menu_tick);
        if (s_have_dump || s_have_shot)
            fprintf(stderr, "[control] no --dump-state or --screenshot written: they would "
                            "describe the state the menu opened in.\n");
        fflush(stderr);
        s_finalized = 1; /* settled, and said: Control_ScreenshotsMissing does not count it */
        return;
    }

    if (!s_have_dump && !s_have_shot)
        return;
    control_capture();
}

/* Called wherever the deterministic step is armed. First caller wins: a run can reach
   Timer_EnableFixedDt from the command line before the loop starts or from the recorder's
   reload part-way through it, and it is the first of those that decides which clock the
   session ran on. Recorded as a tick rather than a place, because both a recording and its
   replay arm through the same call and differ only in when they reach it. */
void Control_NoteStepArmed(void) {
    if (s_step_armed_tick < 0)
        s_step_armed_tick = s_hook_calls;
}

long Control_StepArmedTick(void) {
    return s_step_armed_tick;
}

/* PERSO.CPP's ESC break, so the harness can tell this return from a benign one. Recorded
   rather than acted on here: MainLoop is still unwinding, and what it means depends on
   whether a replay was mid-stream, which Control_End is the right place to ask. */
/* Called as MainLoop is entered, so the reason belongs to this entry rather than to a
   previous one. Redundant today -- the harness path enters MainLoop exactly once -- and
   deliberately written anyway: the moment MainLoop is re-entered (which is what replaying
   past a menu would take), a reason left over from the entry before is read as this
   entry's, and a stale-but-specific answer is the failure this whole change exists to
   remove. One line now, or the same shape again later. */
void Control_NoteMainLoopEntered(void) {
    s_left_for_menu = 0;
    s_left_for_menu_tick = -1;
}

void Control_NoteLeftForMenu(void) {
    if (!s_active || s_left_for_menu)
        return;
    s_left_for_menu = 1;
    s_left_for_menu_tick = s_hook_calls - 1;
}

/* The replay reached the end of its stream. See the tick hook for why this ends the run
   rather than letting the tick budget do it. */
void Control_NoteReplayStreamEnded(void) {
    if (s_active)
        s_replay_stream_done = 1;
}

/* Whether the MainLoop that just returned did so because the in-game menu opened, rather
   than for one of the reasons the harness owns: its tick budget, the end of a replay's
   stream, the end of the game. Cleared on every MainLoop entry, so it describes the last
   return and not the run as a whole. The menu path re-enters on this and hands back on
   anything else, which is what keeps a menu a pause without also making the harness
   inherit the game's end-of-session handling. */
int Control_LeftForMenu(void) {
    return s_left_for_menu ? 1 : 0;
}

/* Non-zero when the run ended before it had replayed what it was given: the status a
   harness run must not report as success. Kept apart from the reporting above so main()
   decides the exit code in one place, beside the --exec-at check it already makes. */
int Control_ReplayCutShort(void) {
    if (!Record_IsReplaying())
        return 0;
    /* The stream having run out is the run doing what it was asked, whatever the last
       MainLoop return happened to be. Before the menu was survivable the two could not
       come apart: leaving for a menu ended the run, so the stream never finished and the
       flag alone was enough. Now a recording whose player ends the session at a menu is
       replayed to its last poll and still leaves through one, and reading the flag on its
       own calls that short. Asked in the reporter as well as at the exit check, and those
       two run at different moments, so the answer has to be the same in both or a run
       prints one verdict and exits with the other. */
    if (s_replay_stream_done)
        return 0;
    return s_left_for_menu ? 1 : 0;
}

int Control_UnfiredExecAt(void) {
    int i, n = 0;

    /* An --exec-at whose tick the run never reached did not do what the command line asked
       for, so it must not pass for a clean run. Report each one and let the caller fail. */
    for (i = 0; i < s_exec_at_count; i++) {
        if (!s_exec_at[i].fired) {
            fprintf(stderr,
                    "[control] --exec-at %ld never ran: the run ended at tick %ld. "
                    "Raise --tick, or schedule it earlier.\n",
                    s_exec_at[i].tick, s_hook_calls > 0 ? s_hook_calls - 1 : 0);
            n++;
        }
    }
    /* Likewise a script from the command line still waiting when the run ended, or one
       the console refused: its commands never ran. Only the command line's: a script
       the player typed, or autoexec.cfg, is not what this run was asked to do. */
    n += s_scripts_refused;
    {
        char label[64], what[300];
        int pending = Console_ScriptPending(CONSOLE_SCRIPT_COMMAND_LINE, label, sizeof label, NULL);
        if (pending > 0) {
            Console_ScriptPendingWhat(CONSOLE_SCRIPT_COMMAND_LINE, what, sizeof what);
            fprintf(stderr,
                    "[control] %s never finished: still waiting %s when the run ended at "
                    "tick %ld. Raise --tick, or wait less.\n",
                    label, what, s_hook_calls > 0 ? s_hook_calls - 1 : 0);
            n += pending;
        }
    }
    fflush(stderr);
    return n;
}

void Control_TickHook(void) {
    s_polls_since_tick = 0;
    if (!DemoSlide)
        s_game_ticked = 1;
    /* The deferred close from the load path, taken at the first tick the step is armed.
       A run that never arms one keeps the bracket open, which is what it had before this
       existed: such a run has no replay to disagree with, so there is nothing for the
       close to protect and nothing gained by doing it on a host clock. */
    if (s_bracket_close_pending && Timer_FixedDtActive()) {
        s_bracket_close_pending = 0;
        RestoreTimer();
    }

    /* Ahead of the armed check: a player recording their own session has passed no
       harness flag at all, so the hook is otherwise dead for exactly the run that
       matters most. */
    Record_TickHook();
    /* The recorder arms the fixed-dt clock itself for a mid-session `rec start`, and
       nothing else was advancing it. s_have_fixed_dt is set by --fixed-dt and by nothing
       else, and the advance that reads it sits below the armed check, so a run that armed
       the step any other way was left with a virtual clock that was armed and frozen.
       Game time stopped: the hero stopped walking, and the recording still replayed clean
       because both ends agreed about a stopped game. The step comes from whoever armed
       it, so this cannot double-advance the harness path -- record_reload_issue only arms
       when Timer_FixedDtActive() is false. */
    if (!s_have_fixed_dt && Timer_FixedDtActive())
        Timer_FixedDtAdvance();
    if (!s_armed) {
        /* A replay's commands still have to run, and everything below is dead for a
           session played back from the console, which has passed no harness flag at
           all. The step above is minted either way, so this is the same point in the
           frame as the drain below. */
        Record_ExecHook();
        Console_ScriptTick(DemoSlide ? CONSOLE_SCRIPT_AUTOEXEC : 0);
        return;
    }
    if (s_boot_waiting) {
        /* The title's attract reel ticks MainLoop with DemoSlide set. Its ticks are not
           the run's: keep its clock moving and its scripts going, count nothing. */
        if (DemoSlide) {
            if (s_have_fixed_dt)
                Timer_FixedDtAdvance();
            Record_ExecHook();
            Console_ScriptTick(CONSOLE_SCRIPT_AUTOEXEC);
            return;
        }
        s_boot_waiting = 0;
    }
    s_hook_calls++;
    /* Apply --fixed-timestep once, on the first tick: it must land after ReadConfigFile (which
       set FixedTimestep from lba2.cfg during boot) so the flag overrides the cfg for this run
       only, without persisting. */
    if (s_have_fixed_timestep && s_hook_calls == 1)
        FixedTimestep = (S32)s_fixed_timestep;
    /* Advance the deterministic clock one fixed step per tick. The hook runs exactly once
       per loop-body iteration, before this tick's ManageTime() banks the step. */
    if (s_have_fixed_dt)
        Timer_FixedDtAdvance();
    /* --verbose: log the scene/hero state to stderr when it changes, so a headless run is
       self-explaining (which scene, what the hero is doing) and the last line before a hang
       shows where the loop got stuck. The hook runs once per tick; a modal (cinematic/dialogue)
       blocks the loop, so the modal markers below announce those before they hang. */
    if (s_verbose) {
        static S32 last_cube = -2, last_beh = -2, last_anim = -2, last_move = -2;
        T_OBJET *h = &ListObjet[NUM_PERSO];
        /* A periodic heartbeat (every 250 ticks) on top of the change-triggered line: it
           proves the main loop is still ticking through a long idle/cinematic, and
           distinguishes "loop alive but state static" from "stuck in a modal" (no hook). */
        if (NumCube != last_cube || Comportement != last_beh || h->Obj.Anim.Num != last_anim ||
            h->Move != last_move || ((s_hook_calls - 1) % 250) == 0) {
            fprintf(stderr, "[control] t=%-4ld cube=%-3d beh=%d anim=%d move=%d hero=(%d,%d)\n",
                    s_hook_calls - 1, (int)NumCube, (int)Comportement, (int)h->Obj.Anim.Num,
                    (int)h->Move, (int)h->Obj.X, (int)h->Obj.Z);
            last_cube = NumCube;
            last_beh = Comportement;
            last_anim = h->Obj.Anim.Num;
            last_move = h->Move;
        }
    }
    /* Where the recording ran its own: --exec-at fires from the line below, once this
       tick's step has been minted, so that is the point in the frame a replay has to run
       what it read. The recorder's own tick hook is above that advance, and a command run
       from there is one minted step early -- which nothing shows until a verb spends
       clock inline, because a modal's inner loop presents and every present is a step. */
    Record_ExecHook();
    /* Waiting scripts first: one started below has already run as far as it can this
       tick. autoexec.cfg ran at startup, so the command line wins over it, but for
       what autoexec left waiting past this tick. */
    Console_ScriptTick(DemoSlide ? CONSOLE_SCRIPT_AUTOEXEC : 0);
    if (s_hook_calls == 1 && !s_boot) /* --boot started them at startup */
        control_run_exec();
    control_run_exec_at(s_hook_calls - 1);

    /* --demo only drives an authored demo scene (the reel the menu enters at cube 193,
       GAMEMENU.CPP; see docs/SCENES.md). On a normal scene it silently does nothing, so a
       long run looks like evidence when it is just an idle hero. Checked a few ticks in,
       once an --exec "cube N" has actually applied (a cube change lands the NEXT frame). */
    if (s_demo && s_hook_calls == 3) {
        if (NumCube < DEMO_CUBE_FIRST || NumCube > DEMO_CUBE_LAST) {
            fprintf(stderr,
                    "[control] warning: --demo has no effect on cube %d. The demo reel is "
                    "cubes %d-%d; jump to one, e.g. --exec \"cube %d\".\n",
                    (int)NumCube, DEMO_CUBE_FIRST, DEMO_CUBE_LAST, DEMO_CUBE_FIRST);
        }
    }
    /* --res-switch-test fires once at the requested tick.  Logged so harness
       output captures success / failure; the orchestrator also logs internally
       on rebuild failure. */
    if (s_have_res_switch_test && !s_res_switch_test_fired &&
        s_hook_calls >= s_res_switch_test_tick) {
        s_res_switch_test_fired = 1;
        bool ok = Res_Switch((U32)s_res_switch_test_w, (U32)s_res_switch_test_h);
        fprintf(stderr, "[control] --res-switch-test fired at tick %ld: %s\n",
                s_hook_calls, ok ? "OK" : "FAIL");
    }
#ifdef ENABLE_POLY_RECORDING
    /* Arm the existing draw-call recorder for the final rendered tick, so the capture
       reflects the same settled frame as --dump-state / --screenshot. */
    if (s_have_polyrec && s_hook_calls == control_effective_ticks()) {
        SnapshotName = s_polyrec_path;
        SnapshotRequested = 1;
    }
#endif
    /* A --listen run with no tick budget is driven by whoever connects, so it must
       not end itself: without this the default budget of zero finalizes on the
       first tick, disarming the hook that services the socket. An explicit --tick
       still wins, because that is the caller asking for a bounded run.
       Only while there is actually a socket to be driven from. The flag parses on
       every build, and the listener is a stub without LBA2_CONTROL_SERVER and can
       fail on a taken port, so keying this on the flag alone left `--listen 4444
       --exit` waiting forever for a driver that could never arrive. Before the
       first attempt nothing is known yet, and ending the run there would be worse
       than waiting one frame. */
    if (s_have_listen && !s_have_tick && (!s_listen_started || ControlServer_IsRunning()))
        return;

    /* Same for a run that is recording or replaying with no tick budget: it is driven by
       whoever is playing, and finalizing here would disarm the hook that calls
       Timer_FixedDtAdvance. Under --fixed-dt that is what makes a tick worth exactly one
       step (it banks the step and lets the tick's own present through for free); without
       it the virtual clock is left to the present path alone, so a tick that presents
       nothing banks nothing. The recording then carries a stalled tick that a replay,
       which does keep its hook armed, never reproduces, and the two run one step apart
       from there on. Measured on a real play session: one stall at tick 2 and a state
       mismatch at tick 14.
       Not when --exit was asked for: that is the caller asking for a bounded run, and
       without the test `--record out.rec --exit` would wait for a quit that never comes. */
    if ((Record_IsRecording() || Record_IsReplaying()) && !s_have_tick && !s_exit)
        return;

    /* The recording ran out. Take the dump/screenshot HERE, at the state the replay
       actually reached, and let the run carry on to its budget.
     *
     * --tick has to exceed what the recording holds or the replay is cut short (the engine
     * prints how much it holds and tells the caller to exceed it), so over-budgeting is the
     * direction a careful caller errs in -- and every tick past the stream was the game
     * running on with nothing driving it. The artifact written at the budget therefore
     * described a state the recording never reached, and the more careful the caller, the
     * further past it went. Capturing at the stream's end is what makes the artifact mean
     * "where the recording got to" regardless of the budget.
     *
     * Capture rather than finalize, and that distinction is the whole of it. Ending the run
     * here would also end runs that legitimately continue past the stream to inspect what
     * the replay left behind -- tests/automation/test_record_input_device.sh does exactly
     * that, reading a borrowed flag back at tick 380 of a recording spent long before it,
     * and its own comment says so. Measured: finalizing here failed that suite. The two
     * intentions only both survive if the artifact is pinned to the stream and the run's
     * length is left alone. */
    if (s_replay_stream_done && !s_captured_at_stream_end) {
        s_captured_at_stream_end = 1;
        if (s_have_dump || s_have_shot)
            fprintf(stderr,
                    "[control] the recording ended at tick %ld; --dump-state/--screenshot "
                    "taken here, not at the --tick budget\n",
                    s_hook_calls - 1);
        control_capture();
    }

    if ((s_hook_calls - 1) >= control_effective_ticks())
        control_finalize();
}

/* ===== Harness input timeline (docs/plan/INPUT_SIM_PLAN.md) ====================== */

#define CONTROL_INPUT_MAX_EVENTS 16

typedef struct {
    U32 start;      /* first clock value the event is held (inclusive) */
    U32 end;        /* first clock value it is released (exclusive)    */
    U32 mask;       /* input bits held over [start, end)               */
    int frameBased; /* 0 = start/end measured in sim ticks, 1 = in rendered frames */
} T_ControlInputEvent;

static T_ControlInputEvent s_input_events[CONTROL_INPUT_MAX_EVENTS];
static int s_input_count = 0;
static U32 s_input_tick = 0;       /* sim-tick clock: advances only on stepped frames */
static U32 s_input_frame = 0;      /* rendered-frame clock: advances every rendered frame */
static U32 s_input_last = 0;       /* max end across sim-tick events */
static U32 s_input_last_frame = 0; /* max end across rendered-frame events */
static int s_input_trace = 0;

void Control_InputClear(void) {
    s_input_count = 0;
    s_input_tick = 0;
    s_input_frame = 0;
    s_input_last = 0;
    s_input_last_frame = 0;
}

static int control_input_schedule(U32 start, U32 dur, U32 mask, int frameBased) {
    if (mask == 0 || dur == 0)
        return 1; /* empty gap: nothing to hold */
    if (s_input_count >= CONTROL_INPUT_MAX_EVENTS)
        return 0;
    T_ControlInputEvent *e = &s_input_events[s_input_count++];
    e->start = start;
    e->end = start + dur;
    e->mask = mask;
    e->frameBased = frameBased;
    if (frameBased) {
        if (e->end > s_input_last_frame)
            s_input_last_frame = e->end;
    } else {
        if (e->end > s_input_last)
            s_input_last = e->end;
    }
    return 1;
}

int Control_InputSchedule(U32 startTick, U32 durTicks, U32 mask) {
    return control_input_schedule(startTick, durTicks, mask, 0);
}

int Control_InputScheduleFrame(U32 startFrame, U32 durFrames, U32 mask) {
    return control_input_schedule(startFrame, durFrames, mask, 1);
}

void Control_InputHold(U32 mask, U32 durTicks) {
    Control_InputClear();
    Control_InputSchedule(0, durTicks, mask);
}

U32 Control_InputCurrentMask(void) {
    U32 m = 0;
    int i;
    for (i = 0; i < s_input_count; i++) {
        U32 clock = s_input_events[i].frameBased ? s_input_frame : s_input_tick;
        if (clock >= s_input_events[i].start && clock < s_input_events[i].end)
            m |= s_input_events[i].mask;
    }
    return m;
}

int Control_InputPending(void) {
    if (s_input_count == 0)
        return 0;
    return s_input_tick < s_input_last || s_input_frame < s_input_last_frame;
}

/* ===== Harness key holds (docs/plan/INPUT_SIM_PLAN.md) ==========================
 *
 * The timeline above ORs its mask into Input from MainLoop, which is everything a
 * test driving the hero needs and nothing a test driving a MENU can use: a modal
 * spins in its own MyGetInput loop and never returns to MainLoop until it is done.
 * These hold a raw scancode in TabKeys instead, from the ApplyHarnessKeys hook that
 * every ManageKeyboard runs, so the press reaches whichever loop is asking.
 *
 * Metered in input polls, one per ManageKeyboard, rather than ticks: a modal advances
 * no ticks, so a tick-based delay inside one would never elapse. Note that a poll is
 * NOT the same as a MyGetInput call. InitWaitNoInput(x) is GetInput(x) (INPUT.H), and
 * every one of those runs ManageKeyboard too, so a path that arms and then latches
 * consumes more polls than it makes MyGetInput calls. In MainLoop, where nothing else
 * is polling, a poll is a rendered frame.
 */

/* Two hundred and fifty-six: a press on every row of More options and a step down after each,
   armed at once with the walk to it, about 110. A key past the limit is refused with a
   "could not schedule" line. */
#define CONTROL_KEY_MAX_HOLDS 256

typedef struct {
    U32 scancode;
    U32 start; /* first poll the key is down (inclusive) */
    U32 end;   /* first poll it is up (exclusive)        */
    U8 now;    /* asked for at once, not for a later poll */
} T_ControlKeyHold;

static T_ControlKeyHold s_key_holds[CONTROL_KEY_MAX_HOLDS];
static int s_key_hold_count = 0;
static U32 s_key_poll = 0;

/* Set or clear a scancode in TabKeys, with the index/bit split CheckKey uses: a byte
   per key below 256, packed bits above for the joystick tail. */
static void control_key_poke(U32 sc, int down) {
    if (sc < 256) {
        if (down)
            TabKeys[sc] |= 0x80;
        else
            TabKeys[sc] &= (U8)~0x80;
    } else {
        U8 bit = (U8)(1 << (sc & 7));
        U32 idx = 256 - 32 + (sc >> 3);
        if (down)
            TabKeys[idx] |= bit;
        else
            TabKeys[idx] &= (U8)~bit;
    }
}

void Control_KeyClear(void) {
    int i;
    /* Lift anything still down. The tail especially: UpdateKeyboardState only memsets
       TabKeys[0..255], so a pad bit left set outlives the clear until the next GetJoys. */
    for (i = 0; i < s_key_hold_count; i++)
        control_key_poke(s_key_holds[i].scancode, 0);
    s_key_hold_count = 0;
}

/* A key the harness holds is down on this poll, or was asked for at once and has not
   gone down and up yet (it lands on the next poll, or after a press of the same key).
   A key armed for a later poll counts only once it is down. */
static int control_key_any_pressing(void) {
    int i;
    for (i = 0; i < s_key_hold_count; i++) {
        if (s_key_poll >= s_key_holds[i].end)
            continue;
        if (s_key_holds[i].now || s_key_poll >= s_key_holds[i].start)
            return 1;
    }
    return 0;
}

U32 Control_KeyPollCount(void) {
    return s_key_poll;
}

int Control_KeyHold(U32 scancode, U32 delayPolls, U32 durPolls) {
    int r, w = 0;
    const U8 now = delayPolls == 0;

    /* Scancode 0 is SDL_SCANCODE_UNKNOWN, and it is also the filler in every unset
       DefKeys/GamepadKeys Key2 slot, so holding it would light up most of the input
       table at once. Reject rather than surprise the caller. */
    if (scancode == 0 || scancode >= CONTROL_KEY_MAX_SCANCODE || durPolls == 0)
        return 0;

    /* Drop elapsed holds so a test that arms repeatedly cannot fill the table. */
    for (r = 0; r < s_key_hold_count; r++) {
        if (s_key_holds[r].end > s_key_poll)
            s_key_holds[w++] = s_key_holds[r];
        else
            /* Lifted as the expiry in ApplyHarnessKeys lifts it: a script arms keys from
               inside a poll, ahead of that expiry, and a pad bit left set stays down. */
            control_key_poke(s_key_holds[r].scancode, 0);
    }
    s_key_hold_count = w;

    if (s_key_hold_count >= CONTROL_KEY_MAX_HOLDS)
        return 0;

    /* A press of a key already down, or armed, starts one poll after that hold lifts,
       so two presses stay two: back to back they would read as one long hold, which a
       menu takes as a single press. A script that presses again as soon as the menu
       has moved does exactly that. */
    {
        /* Until nothing moves: a press pushed past one hold may land on another the
           pass already went by. Each move is past a hold's end, so it is bounded by the
           holds there are. */
        int pass, moved = 1;
        for (pass = 0; moved && pass <= s_key_hold_count; pass++) {
            moved = 0;
            for (r = 0; r < s_key_hold_count; r++) {
                U32 from = s_key_poll + delayPolls + 1;
                if (s_key_holds[r].scancode == scancode && s_key_holds[r].end >= from &&
                    s_key_holds[r].start <= from + durPolls) {
                    delayPolls = s_key_holds[r].end + 1 - (s_key_poll + 1);
                    moved = 1;
                }
            }
        }
    }

    s_key_holds[s_key_hold_count].scancode = scancode;
    /* +1 because s_key_poll counts polls already taken: the earliest poll this hold can
       be seen on is the next one. Without it a delay of 0 loses its first poll and a
       one-poll hold never fires at all. */
    s_key_holds[s_key_hold_count].start = s_key_poll + delayPolls + 1;
    s_key_holds[s_key_hold_count].end = s_key_poll + delayPolls + 1 + durPolls;
    s_key_holds[s_key_hold_count].now = now;
    s_key_hold_count++;
    return 1;
}

/* The two analog devices, on the same poll clock as the key holds above.
 *
 * The analog camera reads MouseXDep/MouseYDep, Click and the cached stick axes. None of
 * them is a scancode, so the key holds cannot reach any of them: a headless run had no
 * way to orbit with either device, and a recording of one carried an analog block that
 * nothing ever filled.
 *
 * Both write where the device writes, one step above what reads them: the mouse into the
 * accumulator ManageMouse drains, the stick into the axes UpdateJoystick caches. The
 * drain, the recorder and every consumer then see what they see for a device, in the same
 * order. `camnudge` stands in one step further down, at the nudge the camera applies, so
 * it drives the camera without touching a device; these drive the devices. */

/* A hold measured in input polls, half-open: live from `start` up to but not including
   `end`. An `end` of 0 is "nothing armed", which no live span can be, because arming
   always lands at least one poll ahead. The key holds keep the same pair inline, one per
   entry, because several of them run at once; these two have one each. */
typedef struct {
    U32 start;
    U32 end;
} T_ControlSpan;

typedef enum {
    SPAN_IDLE = 0, /* nothing armed */
    SPAN_PENDING,  /* armed, not started */
    SPAN_LIVE,     /* running this poll */
    SPAN_ENDED     /* ran, and this is the poll after */
} T_ControlSpanPhase;

static void span_arm(T_ControlSpan *span, U32 durPolls) {
    /* +1 because s_key_poll counts polls already taken, so the earliest a hold can be
       seen on is the next one. Without it a one-poll hold never fires at all. */
    span->start = s_key_poll + 1;
    span->end = s_key_poll + 1 + durPolls;
}

static T_ControlSpanPhase span_phase(const T_ControlSpan *span) {
    if (span->end == 0)
        return SPAN_IDLE;
    if (s_key_poll >= span->end)
        return SPAN_ENDED;
    if (s_key_poll < span->start)
        return SPAN_PENDING;
    return SPAN_LIVE;
}

static S32 s_mouse_dx = 0, s_mouse_dy = 0;
static U32 s_mouse_buttons = 0;
static T_ControlSpan s_mouse_span;

void Control_MouseClear(void) {
    /* The accumulator too, not only this module's copy of what it was feeding.
       control_mouse_apply writes through SetMouseMotion, which is a store rather than
       a queue, and the only thing that empties LibMouseXDep is ManageMouse -- which a
       shipping build reaches only from GereExtKeys, past a return that fires when the
       cube is interior or when no key is held and the Auto camera is off. So a span
       that ends leaves its last value sitting there, and every later poll reads it
       back: `mouse 8 0 1` on an interior save leaves 8 in the accumulator for the rest
       of the run, which a recording captures on all 280 remaining polls. Clearing what
       this put there is this function's job whatever the engine does about the rest. */
    SetMouseMotion(0, 0);
    s_mouse_dx = s_mouse_dy = 0;
    s_mouse_span.end = 0;
    /* Lift the buttons rather than leaving them for something else to notice: Click is a
       level, not an edge, and nothing clears it but a button-up event that will never
       come for one this put down. */
    if (s_mouse_buttons)
        Click &= (S32)~s_mouse_buttons;
    s_mouse_buttons = 0;
}

int Control_MouseMove(S32 dx, S32 dy, U32 buttons, U32 durPolls) {
    if (durPolls == 0)
        return 0;
    Control_MouseClear();
    s_mouse_dx = dx;
    s_mouse_dy = dy;
    s_mouse_buttons = buttons;
    span_arm(&s_mouse_span, durPolls);
    return 1;
}

static void control_mouse_apply(void) {
    S32 dx, dy;

    switch (span_phase(&s_mouse_span)) {
    case SPAN_ENDED:
        Control_MouseClear();
        return;
    case SPAN_LIVE:
        break;
    default:
        return;
    }

    PeekMouseMotion(&dx, &dy);
    SetMouseMotion(dx + s_mouse_dx, dy + s_mouse_dy);
    Click |= (S32)s_mouse_buttons;
}

/* Wheel turns, each on one poll. A table rather than one at a time, unlike the mouse: the
   wheel is a count of notches, not a level, so two turns never fight over a value, and a
   fixture turning down then up inside one menu (where ticks stand still and --exec-at cannot
   place a second command) needs both armed at once. */
#define CONTROL_WHEEL_MAX_TURNS 8
typedef struct {
    S32 notches;
    U32 at; /* the poll it lands on */
} T_ControlWheelTurn;
static T_ControlWheelTurn s_wheel_turns[CONTROL_WHEEL_MAX_TURNS];
static int s_wheel_turn_count = 0;

void Control_WheelClear(void) {
    s_wheel_turn_count = 0;
    /* And what landed unread: where nothing reads the wheel (an interior), a turn sits in the
       accumulator for the next reader, as Control_MouseClear says of the motion. */
    ConsumeMouseWheelY();
}

int Control_WheelTurn(S32 notches, U32 delayPolls) {
    if (notches == 0 || s_wheel_turn_count >= CONTROL_WHEEL_MAX_TURNS)
        return 0;
    /* +1 as for the key holds: the earliest poll it can be seen on is the next one. */
    s_wheel_turns[s_wheel_turn_count].notches = notches;
    s_wheel_turns[s_wheel_turn_count].at = s_key_poll + delayPolls + 1;
    s_wheel_turn_count++;
    return 1;
}

static void control_wheel_apply(void) {
    int i, w = 0;

    for (i = 0; i < s_wheel_turn_count; i++) {
        if (s_wheel_turns[i].at == s_key_poll)
            TurnMouseWheelY(s_wheel_turns[i].notches);
        else if (s_wheel_turns[i].at > s_key_poll)
            s_wheel_turns[w++] = s_wheel_turns[i];
    }
    s_wheel_turn_count = w;
}

static S16 s_stick_x = 0, s_stick_y = 0;
static T_ControlSpan s_stick_span;

void Control_StickClear(void) {
    s_stick_x = s_stick_y = 0;
    s_stick_span.end = 0;
    Joystick_SetVirtualPad(0);
}

int Control_StickHold(S16 x, S16 y, U32 durPolls) {
    if (durPolls == 0)
        return 0;
    Control_StickClear();
    s_stick_x = x;
    s_stick_y = y;
    span_arm(&s_stick_span, durPolls);
    return 1;
}

static void control_stick_apply(void) {
    switch (span_phase(&s_stick_span)) {
    case SPAN_ENDED:
        Control_StickClear();
        return;
    case SPAN_LIVE:
        break;
    default:
        return;
    }

    /* UpdateJoystick clears the cached axes on every poll before this runs, so this
       re-applies on each rather than setting once, which is what a real pad's poll does.
       Presence comes with it: the analog camera asks whether a pad is there before it
       reads the axes, so without it the values would land in a run that never looks. */
    Joystick_SetVirtualPad(1);
    Joystick_SetRightStick(s_stick_x, s_stick_y);
}

/* A --boot run that quits on its own, whose scripts are done and whose keys are up while
   no game has started, would cycle the title and its attract reel until something kills
   it: the --tick budget counts game ticks only. Only time with a menu up (or the reel)
   counts, so a game loading after the last key never does; then fail, saying so. */
#define CONTROL_BOOT_IDLE_MS 2000
static void control_boot_idle_check(void) {
    static int idle = 0;
    static unsigned long since = 0;
    unsigned long now = control_script_clock();
    int i, busy = Console_ScriptPending(CONSOLE_SCRIPT_COMMAND_LINE, NULL, 0, NULL) > 0 ||
                  !(DemoSlide || GameMenu_ScriptState(NULL, NULL, 0) || Options_ScriptState(NULL, 0, NULL, 0));

    for (i = 0; i < s_key_hold_count && !busy; i++)
        busy = s_key_holds[i].end > s_key_poll;
    if (busy) {
        idle = 0;
        return;
    }
    if (!idle) {
        idle = 1;
        since = now;
        return;
    }
    if (now - since > CONTROL_BOOT_IDLE_MS) {
        fprintf(stderr, "[control] --boot: the scripts are done and no game started in %d seconds; "
                        "start one from the menu, or end the script with exit\n",
                CONTROL_BOOT_IDLE_MS / 1000);
        fflush(stderr);
        TheEnd(PROGRAM_FAIL, "control: --boot ended at the title");
    }
}

/* The console reads key events rather than the table the holds are written to, so a press
   goes to it as the keyboard's would: the key, then the character it types. Not in a replay,
   whose `key` commands run again beside the console commands those presses typed. */
static void control_key_to_console(U32 sc) {
    PlatformEvent event;
    char typed[2] = {0, 0};
    U32 character;

    if (sc >= PLATFORM_SCANCODE_COUNT || Record_IsReplaying())
        return;
    memset(&event, 0, sizeof event);
    event.type = PLATFORM_EVENT_KEY_DOWN;
    event.key.scancode = (S32)sc;
    if (!Console_FeedEvent(&event))
        return;
    character = g_platform.input.keycode((S32)sc, PLATFORM_KMOD_NONE);
    if (character < 32 || character >= 127)
        return;
    typed[0] = (char)character;
    event.type = PLATFORM_EVENT_TEXT_INPUT;
    event.text.text = typed;
    Console_FeedEvent(&event);
}

/* Strong override of the weak hook in LIB386/SYSTEM/KEYBOARD.CPP. Runs inside
   UpdateKeyboardState, after it has rebuilt TabKeys[0..255] from SDL and after
   GetJoys has written the joystick tail, and before GetInput's CheckKey scan. */
extern "C" void ApplyHarnessKeys(void) {
    int i, w = 0;

    s_key_poll++;
    s_polls_since_tick++;
    /* Scripts waiting on polls or a condition, before the holds below, so a `key` one
       of them arms now is down from the next poll. They drain here only while
       something other than MainLoop polls; in play they drain at the next tick. */
    Console_ScriptPoll(s_polls_since_tick >= 2, DemoSlide ? CONSOLE_SCRIPT_AUTOEXEC : 0);
    if (s_boot_waiting && s_exit)
        control_boot_idle_check();
    control_mouse_apply();
    control_wheel_apply();
    control_stick_apply();

    for (i = 0; i < s_key_hold_count; i++) {
        U32 sc = s_key_holds[i].scancode;

        if (s_key_poll >= s_key_holds[i].end) {
            /* Expired. Lift it explicitly rather than just stopping: below 256 the next
               UpdateKeyboardState memset would do it, but the tail is cleared only by
               ClearGamepadBits inside UpdateJoystick, which runs from GetJoys and so only
               on a MyGetInput. A bare GetInput (InitWaitNoInput) in between would still
               read the bit as held. */
            control_key_poke(sc, 0);
            continue; /* and drop it from the table */
        }

        s_key_holds[w++] = s_key_holds[i];

        if (s_key_poll < s_key_holds[i].start)
            continue;

        control_key_poke(sc, 1);
        if (s_key_poll == s_key_holds[i].start)
            control_key_to_console(sc);

        /* UpdateKeyboardState takes the first held scancode into Key, which MyGetInput
           passes to MyKey; mirror that so the MyKey == K_ESC paths see an injected Esc.
           Pad buttons deliberately do not: MyGetInput sources those through
           JoystickFirstPressedScancode, and their scancodes never land in Key. */
        if (Key == 0 && sc < 256)
            Key = (S32)sc;
    }

    s_key_hold_count = w;
}

void Control_InputTrace(int on) {
    s_input_trace = on ? 1 : 0;
}

/* Advance the rendered-frame clock. Call once per rendered frame (including throttle-skipped ones)
   so a frame-based event -- a press placed on a specific skip frame -- lands exactly there. */
void Control_InputFrameTick(void) {
    if (Control_InputPending())
        s_input_frame++;
}

void Control_InputAdvance(int simTicks) {
    if (!Control_InputPending())
        return;
    if (s_input_trace) {
        T_OBJET *hero = &ListObjet[NUM_PERSO];
        Log_Debug("[input] tick %u frame %u mask 0x%X hero gen_anim=%d pos=(%d,%d,%d)",
                  (unsigned)s_input_tick, (unsigned)s_input_frame, (unsigned)Control_InputCurrentMask(),
                  (int)hero->GenAnim, (int)hero->Obj.X, (int)hero->Obj.Y, (int)hero->Obj.Z);
    }
    if (simTicks > 0)
        s_input_tick += (U32)simTicks;
}

/* Filled by Control_StateDigest on every call, whether or not anything wants the
   values: a replay needs its own copy to compare against, and collecting costs less
   than the hashing it rides along with. */
/* Per-object fields in the digest's actor loop below. Keep the two in step: the digest
   mixes every value regardless, but the telemetry array silently stops collecting once
   it is full, and the values that fall off the end are the ones written last -- the
   script variables. Undersized, the hash still matches and the report just stops
   naming the fields it can no longer see, which reads as "nothing else differs". */
#define TELE_PER_OBJ 13
#define TELE_MAX (64 + TELE_PER_OBJ * MAX_OBJETS + MAX_VARS_GAME + MAX_VARS_CUBE)
static S32 s_tele[TELE_MAX];
static const char *s_teleName[TELE_MAX];
static S16 s_teleIdx[TELE_MAX];
/* The class each collected value was declared with, so a reader can tell a field that
   is part of the verdict from one that is only beside it. Without this the report says
   "state differs" over a field the hash never compared, which puts the false alarm back
   in the prose after the digest has stopped raising it. */
static S8 s_teleClass[TELE_MAX];
static S32 s_teleN = 0;
/* Values the array had no room for. Counted rather than ignored: a full array reports a
   shorter list and nothing about it looks wrong, so an undersized TELE_MAX would read as
   "no other field differs" instead of "I stopped looking". */
static S32 s_teleDropped = 0;
extern "C" U32 Rnd_Draws(void);

/* ---- the game state the harness reads ------------------------------------- */
/*
 * Reading the engine's state belongs here rather than in whatever wants it. This module
 * already reaches for the globals to write --dump-state, and it is the one place that
 * includes C_EXTERN.H for that purpose; a second module doing the same would double a
 * dependency the build graph deliberately holds down (scripts/ci/check-build-graph.py
 * rule 2). So the recorder asks for a digest, a keyframe and a state description, and
 * never sees a game global.
 *
 * Three views of the same walk, which is why they share one:
 *   - a 64-bit digest, for "did this tick match"
 *   - the values behind it, named, for "which field moved"
 *   - a short keyframe of the fields a person reads first
 */

#define FNV_OFFSET 14695981039346656037ULL
static unsigned long long s_h;  /* the combined digest: every compared field */
static unsigned long long s_hw; /* the world side: everything but the camera */
static unsigned long long s_hv; /* the view side: the camera's own fields */
static void fnv(unsigned long long *h, const void *p, unsigned n) {
    const unsigned char *b = (const unsigned char *)p;
    unsigned i;
    for (i = 0; i < n; i++) {
        *h ^= b[i];
        *h *= 1099511628211ULL;
    }
}
/* Which side of the split a field is on. Only the camera's own fields are view. A field
   the game reads stays world even when its name sounds like presentation: CinemaMode
   locks the hero's input, so it is world. */
#define SIDE_WORLD 0
#define SIDE_VIEW 1
static void mix(S32 side, const void *p, unsigned n) {
    fnv(&s_h, p, n);
    fnv(side == SIDE_VIEW ? &s_hv : &s_hw, p, n);
}
/* Mix a value into the digest and keep it, named, for the telemetry. The name is the
   expression itself, which is what stops the two drifting apart: a field cannot be
   hashed under one name and reported under another, and a field added to the digest is
   named without anyone remembering to name it. Scalars carry index -1; the loops below
   pass the array index they are on. */
#define M(cls, v) MI(cls, #v, -1, v)
/* The same for one of the camera's own fields, which goes to the view side. */
#define MV(cls, v) MIS(SIDE_VIEW, cls, #v, -1, v)
/* Does a field of this class take part in the verdict? Only DIGEST_SAVED and
   DIGEST_CARRIED are state a replay can be made to start from, so only those two can
   answer "did the simulation reach the same state". Nothing is DIGEST_LOOSE today, and
   moving a field there is a membership change: it removes a value from the hash, so
   every recording made before it would compare against a set that no longer exists and
   has to be given CONTROL_DIGEST_VERSION to select. Adding a field is the cheap
   direction; taking one away is not. */
static int digest_mixes(S32 cls) {
    return cls != DIGEST_LOOSE && cls != DIGEST_PROBE;
}
#define MI(cls, nm, ix, v) MIS(SIDE_WORLD, cls, nm, ix, v)
#define MIS(side, cls, nm, ix, v)             \
    do {                                      \
        S32 t_ = (S32)(v);                    \
        if (digest_mixes(cls))                \
            mix(side, &t_, sizeof t_);        \
        if (s_teleN < TELE_MAX) {             \
            s_teleName[s_teleN] = (nm);       \
            s_teleIdx[s_teleN] = (S16)(ix);   \
            s_teleClass[s_teleN] = (S8)(cls); \
            s_tele[s_teleN++] = t_;           \
        } else {                              \
            s_teleDropped++;                  \
        }                                     \
    } while (0)

/* "hero->Obj.X", "var.game[77]", or "obj[12].Anim" for the actor tables, which are the
   one indexed thing a person reads with the index in the middle. */
void Control_StateValueName(S32 k, char *out, size_t n) {
    const char *nm = s_teleName[k];

    if (s_teleIdx[k] < 0) {
        snprintf(out, n, "%s", nm);
        return;
    }
    if (!strncmp(nm, "obj.", 4)) {
        snprintf(out, n, "obj[%d].%s", (int)s_teleIdx[k], nm + 4);
        return;
    }
    snprintf(out, n, "%s[%d]", nm, (int)s_teleIdx[k]);
}

/* The keyframe's fields, named and classed once. Writer, reader and reporter all walk
   this table, so a field cannot be added to one and missed by another, the name a
   divergence reports is the name the table gives, and the class decides whether a
   difference in it is part of the verdict or context beside it -- the same question the
   digest's own macro asks, asked once here for the short list a person reads first.
   Ordered as a person would read it: where the hero is, what he is doing, where the
   camera is, and what modal is up. */
static const struct {
    const char *name;
    S8 cls;
} s_kfNames[] = {
    /* where */
    {"cube", DIGEST_SAVED},
    {"cubemode", DIGEST_SAVED},
    {"hero.x", DIGEST_SAVED},
    {"hero.y", DIGEST_SAVED},
    {"hero.z", DIGEST_SAVED},
    {"hero.beta", DIGEST_SAVED},

    /* doing what */
    {"hero.anim", DIGEST_SAVED},
    {"hero.gen_anim", DIGEST_SAVED},
    {"hero.body", DIGEST_SAVED},
    {"hero.move", DIGEST_SAVED},
    {"hero.life", DIGEST_SAVED},
    {"hero.zone", DIGEST_SAVED},
    {"comportement", DIGEST_SAVED},
    {"weapon", DIGEST_SAVED},

    /* seen how */
    {"cam.beta", DIGEST_SAVED},
    {"cam.alpha", DIGEST_SAVED},
    {"cam.addbeta", DIGEST_SAVED},
    {"cam.dist", DIGEST_SAVED},

    /* and what is up in front of it */
    {"cinema", DIGEST_SAVED},
    {"dial.obj", DIGEST_CARRIED},
    {"choice", DIGEST_CARRIED},
    {"choices", DIGEST_CARRIED},
    {"fade", DIGEST_CARRIED},
    {"blackpal", DIGEST_CARRIED},
};
#define KF_COUNT ((S32)(sizeof s_kfNames / sizeof s_kfNames[0]))

/* Live values for the table above, in its order. */
void Control_KeyframeFill(S32 *v) {
    T_OBJET *hero = &ListObjet[NUM_PERSO];
    S32 i = 0;

    v[i++] = (S32)NumCube;
    v[i++] = (S32)CubeMode;
    v[i++] = (S32)hero->Obj.X;
    v[i++] = (S32)hero->Obj.Y;
    v[i++] = (S32)hero->Obj.Z;
    v[i++] = (S32)hero->Obj.Beta;
    v[i++] = (S32)hero->Obj.Anim.Num;
    /* The general animation the object loop selected, as against the concrete one
       playing. Every input combo this repo pins is stated in these terms -- which
       blow, which take-off foot, which dodge -- so a divergence that reports only
       the concrete number makes the reader translate. The digest already mixes it;
       this is the keyframe learning to say its name. */
    v[i++] = (S32)hero->GenAnim;
    v[i++] = (S32)hero->Obj.Body.Num;
    v[i++] = (S32)hero->Move;
    v[i++] = (S32)hero->LifePoint;
    v[i++] = (S32)hero->ZoneSce;
    v[i++] = (S32)Comportement;
    v[i++] = (S32)Weapon;
    v[i++] = (S32)BetaCam;
    v[i++] = (S32)AlphaCam;
    v[i++] = (S32)AddBetaCam;
    v[i++] = (S32)VueDistance;
    v[i++] = (S32)CinemaMode;
    v[i++] = (S32)NumObjDial;
    v[i++] = (S32)GameChoice;
    v[i++] = (S32)GameNbChoices;
    v[i++] = (S32)FlagFade;
    v[i++] = (S32)FlagBlackPal;
}

unsigned long long Control_StateDigest(void) {
    T_OBJET *hero = &ListObjet[NUM_PERSO];
    S32 i;
    s_h = s_hw = s_hv = FNV_OFFSET;
    s_teleN = 0;
    /* Scene identity. The savegame carries NumCube; the load recomputes the rest from
       the cube's own data file (SOURCES/DISKFUNC.CPP, Island and CubeMode), so they are
       restored without being bytes in the save. */
    M(DIGEST_SAVED, Island);
    M(DIGEST_SAVED, NumCube);
    M(DIGEST_SAVED, CubeMode);
    M(DIGEST_SAVED, NbObjets);
    M(DIGEST_SAVED, NbZones);
    /* The hero. The save writes the whole T_OBJ_3D rather than field by field
       (SOURCES/SAVEGAME.CPP), which is why the angles and the animation are carried
       even though their names do not appear in it. */
    M(DIGEST_SAVED, hero->Obj.X);
    M(DIGEST_SAVED, hero->Obj.Y);
    M(DIGEST_SAVED, hero->Obj.Z);
    M(DIGEST_SAVED, hero->Obj.Alpha);
    M(DIGEST_SAVED, hero->Obj.Beta);
    M(DIGEST_SAVED, hero->Obj.Gamma);
    M(DIGEST_SAVED, hero->LifePoint);
    M(DIGEST_SAVED, Comportement);
    M(DIGEST_SAVED, Weapon);
    M(DIGEST_SAVED, hero->Obj.Body.Num);
    M(DIGEST_SAVED, hero->Obj.Anim.Num);
    M(DIGEST_SAVED, hero->GenAnim);
    M(DIGEST_SAVED, hero->Obj.LastFrame);
    M(DIGEST_SAVED, hero->Move);
    M(DIGEST_SAVED, hero->ZoneSce);
    M(DIGEST_SAVED, hero->Flags);
    /* Whole into the combined hash, as it always was. On the split, the two bits the
       renderer writes go to the view: a camera that frames the hero differently moves
       them with nothing else having changed. WAS_DRAWN is set for an actor on screen;
       the game does read it (LF_OBJECT_DISPLAYED, the lightning spell), and what follows
       from that read lands in the fields it changes, which are on the world side.
       DRAW_SHADOW is the draw list's note to draw a shadow, cleared when it is drawn, and
       nothing else reads it. The rings Decision,
       docs/knowledge/decisions/a-camera-setting-is-watched-not-played.md, says why. */
    {
        S32 wf_ = (S32)hero->WorkFlags;
        S32 drawn_ = wf_ & (WAS_DRAWN | DRAW_SHADOW);
        S32 rest_ = wf_ & ~(WAS_DRAWN | DRAW_SHADOW);
        fnv(&s_h, &wf_, sizeof wf_);
        fnv(&s_hw, &rest_, sizeof rest_);
        fnv(&s_hv, &drawn_, sizeof drawn_);
        if (s_teleN < TELE_MAX) {
            s_teleName[s_teleN] = "hero->WorkFlags";
            s_teleIdx[s_teleN] = -1;
            s_teleClass[s_teleN] = (S8)DIGEST_SAVED;
            s_tele[s_teleN++] = wf_;
        } else {
            s_teleDropped++;
        }
    }
    /* The camera. Written and read unconditionally in the save's camera block. These
       and the three below are the view side of the split; everything else is world. */
    MV(DIGEST_SAVED, BetaCam);
    MV(DIGEST_SAVED, AlphaCam);
    MV(DIGEST_SAVED, GammaCam);
    MV(DIGEST_SAVED, AddBetaCam);
    MV(DIGEST_SAVED, VueDistance);
    MV(DIGEST_SAVED, VueOffsetX);
    MV(DIGEST_SAVED, VueOffsetY);
    MV(DIGEST_SAVED, VueOffsetZ);
    /* A cfg setting, not game state: SOURCES/CONFIG_FILE.CPP binds it to the
       `FollowCamera` key, and no load restores it. The recording carries it as a
       `settings.` header line and the replay borrows it (Control_InstallSettings), so it
       is carried rather than saved. Both classes mix, so the hash is what it was.

       Under --replay-own-settings it is compared against the player's value, which is
       what that flag is for: finding the settings a replay turns on. */
    MV(DIGEST_CARRIED, FollowCamera);
    MV(DIGEST_SAVED, VueCamera);
    /* View: SetZoneCamera raises it when the hero walks into a camera zone, and every
       reader is camera code (the recentre, the follow, the shot handling). The zone
       itself is world -- hero->ZoneSce above. */
    MV(DIGEST_SAVED, CameraZone);
    M(DIGEST_SAVED, CinemaMode);
    M(DIGEST_SAVED, MagicLevel);
    M(DIGEST_SAVED, MagicPoint);
    M(DIGEST_SAVED, NbGoldPieces);
    M(DIGEST_SAVED, NbLittleKeys);
    /* Every other actor, out of the same per-object block of the save. */
    for (i = 0; i < NbObjets; i++) {
        T_OBJET *o = &ListObjet[i];
        MI(DIGEST_SAVED, "obj.X", i, o->Obj.X);
        MI(DIGEST_SAVED, "obj.Y", i, o->Obj.Y);
        MI(DIGEST_SAVED, "obj.Z", i, o->Obj.Z);
        MI(DIGEST_SAVED, "obj.Beta", i, o->Obj.Beta);
        MI(DIGEST_SAVED, "obj.Life", i, o->LifePoint);
        MI(DIGEST_SAVED, "obj.Body", i, o->Obj.Body.Num);
        MI(DIGEST_SAVED, "obj.Anim", i, o->Obj.Anim.Num);
        MI(DIGEST_SAVED, "obj.Move", i, o->Move);
        MI(DIGEST_SAVED, "obj.Flags", i, o->Flags);
        if (s_digestVersion >= 2) {
            MI(DIGEST_SAVED, "obj.Sample", i, (S32)o->SampleAlways);
            MI(DIGEST_SAVED, "obj.LastFrame", i, o->Obj.LastFrame);
            MI(DIGEST_SAVED, "obj.LastTimer", i, (S32)o->Obj.LastTimer);
            MI(DIGEST_SAVED, "obj.NextTimer", i, (S32)o->Obj.NextTimer);
        }
    }
    /* Modal and menu state. Without these a replay that opens a menu the recording
       never opened stays "matching" until the menu changes something else, which can
       be hundreds of ticks later and in a field that looks unrelated.

       All five reach the simulation and no savegame carries any of them, so a replay
       that only loads the snapshot starts them at their GLOBAL.CPP initialiser and they
       mismatch on tick 0 with nothing having diverged. That is why they are
       DIGEST_CARRIED rather than DIGEST_SAVED: the recording writes them as `state.`
       header lines and the replay installs them for its duration, on the borrow-and-
       return the binding tables already use.

       Dropping them from the comparison instead would remove the false alarm by
       removing the ability to see a real one. GameChoice is read as an LF_CHOICE
       conditional (SOURCES/GERELIFE.CPP), so a stale one takes a different script
       branch in silence; FlagFade and FlagBlackPal decide whether a fade runs at all
       (SOURCES/GERETRAK.CPP, SOURCES/AMBIANCE.CPP), which pumps the clock under a
       pinned step. */
    M(DIGEST_SAVED, CinemaMode);
    M(DIGEST_CARRIED, NumObjDial);
    M(DIGEST_CARRIED, GameChoice);
    M(DIGEST_CARRIED, GameNbChoices);
    M(DIGEST_CARRIED, FlagFade);
    M(DIGEST_CARRIED, FlagBlackPal);
    if (s_digestVersion >= 2) {
        /* The carry is compared: it decides where the next frame's sub-step boundaries
           fall, so two runs that disagree on it are already simulating differently, and
           the recording carries it as `clock.sim_carry` for the replay to restore. The
           draw count is not state at all -- it says how a divergence happened rather
           than being part of what diverged. */
        MI(DIGEST_CARRIED, "sim.carry", -1, (S32)LastSimRefHR);
        MI(DIGEST_PROBE, "rng.draws", -1, Rnd_Draws());
    }
    for (i = 0; i < MAX_VARS_GAME; i++)
        MI(DIGEST_SAVED, "var.game", i, ListVarGame[i]);
    for (i = 0; i < MAX_VARS_CUBE; i++)
        MI(DIGEST_SAVED, "var.cube", i, ListVarCube[i]);
    return s_h;
}

unsigned long long Control_StateDigestWorld(void) { return s_hw; }
unsigned long long Control_StateDigestView(void) { return s_hv; }

S32 Control_StateValueCount(void) {
    if (s_teleDropped) {
        static S32 said = 0;
        if (!said) {
            said = 1;
            /* No source path in the text: a player reads this one too, and a string
               naming the repository is what rule 7 of check-arch is for. The comment on
               TELE_PER_OBJ above says where to raise it. */
            fprintf(stderr,
                    "[control] telemetry array full: %d value(s) not collected, so a "
                    "divergence report will not name every field that moved\n",
                    (int)s_teleDropped);
        }
    }
    return s_teleN;
}

S32 Control_StateValue(S32 k) { return (k >= 0 && k < s_teleN) ? s_tele[k] : 0; }

S32 Control_StateValueCompared(S32 k) {
    return (k >= 0 && k < s_teleN) ? digest_mixes((S32)s_teleClass[k]) : 0;
}

S32 Control_KeyframeCount(void) { return KF_COUNT; }

const char *Control_KeyframeName(S32 k) {
    return (k >= 0 && k < KF_COUNT) ? s_kfNames[k].name : "";
}

S32 Control_KeyframeCompared(S32 k) {
    return (k >= 0 && k < KF_COUNT) ? digest_mixes((S32)s_kfNames[k].cls) : 0;
}

/* Is there a scene loaded to read? Boot and the menus have no cube and no actors, and
   a caller that snapshots or digests there gets a description of nothing. */
S32 Control_HasLiveScene(void) { return NumCube >= 0 && NbObjets > 0; }

/* ---- the state a savegame does not carry ----------------------------------- */

/* Five globals the simulation reads that no savegame restores. Every one of them is
   mixed into the digest, so a replay that is not given them compares against a value it
   had no way to reach and reports a divergence on tick 0 with nothing having diverged.
   Measured over the nine contributed recordings: seven differ on FlagBlackPal at tick
   0, three on NumObjDial and one on GameChoice.

   The repair is the one `bindings.digest` already uses for the key tables, which live
   outside the savegame for the same reason: the file carries the values, the replay
   installs them for its duration, and the run's own are put back on the way out.

   A table rather than five pairs of hand-written lines, because the writer, the
   installer and the restore all have to name the same five: a key added to one and
   missed by another is a field that is written and never installed, which looks exactly
   like the defect this exists to close. The digest's own fields are not a table for the
   opposite reason -- there the name is the expression, which is what stops those two
   drifting, and a table of pointers would give that up. */
enum { UC_U8,
       UC_U16,
       UC_S32 };
static const struct {
    const char *key; /* header key, including the '=' */
    void *slot;
    S8 type;
} s_uncarried[] = {
    {"state.dial_obj=", &NumObjDial, UC_U8},
    {"state.choice=", &GameChoice, UC_U16},
    {"state.choices=", &GameNbChoices, UC_U16},
    {"state.fade=", &FlagFade, UC_S32},
    {"state.blackpal=", &FlagBlackPal, UC_S32},
};
#define UNCARRIED_COUNT ((S32)(sizeof s_uncarried / sizeof s_uncarried[0]))

static S32 s_uncarriedSaved[UNCARRIED_COUNT];
static S32 s_uncarriedHeld = 0;

static S32 uncarried_get(S32 i) {
    switch (s_uncarried[i].type) {
    case UC_U8:
        return (S32) * (U8 *)s_uncarried[i].slot;
    case UC_U16:
        return (S32) * (U16 *)s_uncarried[i].slot;
    default:
        return *(S32 *)s_uncarried[i].slot;
    }
}

static void uncarried_set(S32 i, S32 v) {
    switch (s_uncarried[i].type) {
    case UC_U8:
        *(U8 *)s_uncarried[i].slot = (U8)v;
        break;
    case UC_U16:
        *(U16 *)s_uncarried[i].slot = (U16)v;
        break;
    default:
        *(S32 *)s_uncarried[i].slot = v;
        break;
    }
}

/* The camera has more of it, on one line known by position: whether something other than
   the player set its pitch, whether it has already been recentred for the hidden hero, and
   what the Auto camera eases from (FollowCam_UnsavedState). None of it is in the digest,
   and all of it decides the angles that are: a load gives the replay the recording's view,
   and without these the first frame drawn after it moves that view another way.

   Apart from the table above because a recording may have the five and not these. Then
   nothing is installed and the camera starts from this run's.

   CAMERA_MAX of the longest numbers have to fit the characters a header line is read back
   with (RECORD_FORMAT.H), and a value past them is not recorded. */
#define CAMERA_KEY "state.camera="
#define CAMERA_MAX RECFMT_CAMERA_MAX
static S32 s_cameraSaved[CAMERA_MAX];
static S32 s_cameraHeld = 0; /* how many of them */

static S32 *camera_slot(S32 i) {
    switch (i) {
    case 0:
        return &FlagCameraForcee;
    case 1:
        return &TestNumObjFollow;
    default:
        return i < CAMERA_MAX ? FollowCam_UnsavedState(i - 2) : NULL;
    }
}

static S32 camera_write(char *out, size_t n) {
    S32 v[CAMERA_MAX];
    S32 count;

    for (count = 0; camera_slot(count) != NULL; count++)
        v[count] = *camera_slot(count);
    return RecFmt_WriteList(out, n, v, count, CAMERA_KEY);
}

static void camera_install(const char *hdr) {
    S32 want[CAMERA_MAX];
    S32 count, i;

    if (s_cameraHeld)
        return;
    count = RecFmt_ReadList(hdr, CAMERA_KEY, want, CAMERA_MAX);
    for (i = 0; i < count && camera_slot(i) != NULL; i++) {
        s_cameraSaved[i] = *camera_slot(i);
        *camera_slot(i) = want[i];
    }
    s_cameraHeld = i;
}

static void camera_restore(void) {
    S32 i;

    for (i = 0; i < s_cameraHeld; i++)
        *camera_slot(i) = s_cameraSaved[i];
    s_cameraHeld = 0;
}

S32 Control_WriteUncarried(char *out, size_t n) {
    size_t at = 0;
    S32 i;

    for (i = 0; i < UNCARRIED_COUNT; i++) {
        int wrote = snprintf(out + at, n - at, "%s%d\n", s_uncarried[i].key,
                             (int)uncarried_get(i));
        if (wrote <= 0 || (size_t)wrote >= n - at)
            return 0;
        at += (size_t)wrote;
    }
    return camera_write(out + at, n - at);
}

S32 Control_InstallUncarried(const char *hdr) {
    S32 want[UNCARRIED_COUNT];
    S32 i;

    camera_install(hdr);
    if (s_uncarriedHeld)
        return 1;
    /* All or nothing. A file from before these lines existed carries none of them, and
       installing the ones that happen to parse would leave the rest at this run's
       values -- a state neither the recording nor the replay was ever in, and one no
       report would name. */
    for (i = 0; i < UNCARRIED_COUNT; i++) {
        if (!RecFmt_ReadInt(hdr, s_uncarried[i].key, &want[i]))
            return 0;
    }
    for (i = 0; i < UNCARRIED_COUNT; i++) {
        s_uncarriedSaved[i] = uncarried_get(i);
        uncarried_set(i, want[i]);
    }
    s_uncarriedHeld = 1;
    return 1;
}

void Control_RestoreUncarried(void) {
    S32 i;

    camera_restore();
    if (!s_uncarriedHeld)
        return;
    for (i = 0; i < UNCARRIED_COUNT; i++)
        uncarried_set(i, s_uncarriedSaved[i]);
    s_uncarriedHeld = 0;
}

/* ---- the settings a recording was made under -------------------------------- */

/* A recorded setting this build no longer has is not borrowed: no table holds its row, so
   the loop below never asks for its line. Where the build now does what the setting did
   when it was off, nothing changes; where the recording had it on, its replay can differ,
   and this says so instead of leaving the replay to diverge without a word.

   cam_hd, the Auto camera's HD recompose, pulled the boom in and shortened its lead above
   480 lines; the exterior view lock (EXTFOV.H) answers the taller view instead. */
static void Control_WarnRetiredSettings(const char *hdr) {
    S32 recompose = 0, follow = 0;
    unsigned w = 0, h = 0;
    char res[32];

    if (!RecFmt_ReadInt(hdr, "settings.FollowCamHDRecompose=", &recompose) || !recompose)
        return;
    if (!RecFmt_ReadInt(hdr, "settings.FollowCamera=", &follow) || !follow)
        return;
    if (!RecFmt_ReadStr(hdr, "mode.resolution=", res, sizeof res) || sscanf(res, "%ux%u", &w, &h) != 2 || h <= 480)
        return;
    fprintf(stderr, "[rec] this recording was made at %ux%u with the Auto camera's HD recompose (cam_hd), "
                    "which this build no longer has; its camera will not replay as recorded\n",
            w, h);
}

/* A replay reads the live config, so a setting the player has changed since the
   recording was made reads as the simulation diverging: the camera is in the digest,
   and rain draws from the shared random stream. The header carries every recorded
   setting (Control_DescribeState), and this borrows the ones that differ for the
   replay's duration, on the borrow-and-return the key tables and the `state.` lines
   use. Each borrow is said, so a reader knows the run is not on their own settings.

   A setting the recording does not carry is left at the player's value, and the mode
   report names it as one the file predates. There is no safe value to put in its
   place: a recording made before a setting existed ran as though it were off, and one
   made after it existed but before the header carried it ran on whatever the recorder
   had, which for the Auto camera's later settings was on by default. A row added after
   the header carried every row has only the first case, and says so with
   SETTING_ABSENT_BEFORE (SETTINGS.H): its value from before is borrowed instead.

   A replay asks before its load, which reads the settings, and again where it begins, for
   what a console command has changed in between. A row that already has its value is
   passed over, so the second time says nothing where nothing has changed.

   --replay-own-settings skips this, for the sweeps that find which settings a replay
   turns on, which work by changing one on the replay side. */
static S32 s_retiredWarned = 0; /* once for a replay */

S32 Control_InstallSettings(const char *hdr) {
    const T_SETTING *table;
    S32 count;
    S32 t, i;
    S32 borrowed = 0;

    for (t = 0; (table = ConfigFile_SettingTable(t, &count)) != NULL; t++) {
        for (i = 0; i < count; i++) {
            const T_SETTING *s = &table[i];
            char key[80];
            S32 theirs, mine;

            if (s->key == NULL || s->record != SETTING_RECORDED)
                continue;
            snprintf(key, sizeof key, "settings.%s=", s->key);
            if (!RecFmt_ReadInt(hdr, key, &theirs)) {
                if (s->absent != SETTING_ABSENT_BEFORE)
                    continue;
                mine = *s->value;
                if (Settings_BorrowedAbsent(s) && mine == Settings_Coerce(s, s->before.value))
                    continue;
                if (!Settings_BorrowAbsent(s)) {
                    fprintf(stderr, "[rec] this recording predates %s, but its value from before could not be "
                                    "borrowed; the replay runs on yours (%d)\n",
                            s->key, (int)mine);
                    continue;
                }
                fprintf(stderr, "[rec] this recording predates %s: replaying at its value from before, %d (yours: %d, "
                                "given back when it ends)\n",
                        s->key, (int)*s->value, (int)mine);
                borrowed++;
                continue;
            }
            mine = *s->value;
            if (Settings_Coerce(s, theirs) == mine)
                continue;
            if (!Settings_Borrow(s, theirs)) {
                fprintf(stderr, "[rec] could not borrow %s%d; the replay runs on yours (%d)\n", key,
                        (int)theirs, (int)mine);
                continue;
            }
            fprintf(stderr, "[rec] borrowed for this replay: %s%d (yours: %d, given back when it ends)\n",
                    key, (int)*s->value, (int)mine);
            borrowed++;
        }
    }
    if (!s_retiredWarned)
        Control_WarnRetiredSettings(hdr);
    s_retiredWarned = 1;
    return borrowed;
}

void Control_RestoreSettings(void) {
    s_retiredWarned = 0;
    Settings_ReturnBorrowed();
}

/* The part of a run's description that comes from the engine rather than from whoever
   is describing it: where the game is, and the settings. `key=value` lines, one per line,
   appended to whatever the caller already has.

   The settings are every row of every settings table not marked SETTING_NOT_RECORDED,
   named by their lba2.cfg keys so a mismatch names the line the player would edit. They
   used to be a list kept here by hand, of the ones a replay had been shown to turn on
   (docs/RECORDING.md has the sweeps), and the Auto camera's later settings never reached
   it. A new row is carried unless its author says it is not.

   What no table holds is not carried: the key bindings, which the header hashes as
   `bindings.digest`, and FlagDisplayText, which the cfg spells ON or OFF. */
S32 Control_DescribeState(char *out, size_t n) {
    const T_SETTING *table;
    S32 count;
    S32 i;
    size_t at;
    int wrote = snprintf(out, n,
                         "mode.fixed_timestep=%d\n"
                         "mode.vsync=%d\n"
                         "setup.island=%d\n"
                         "setup.cube=%d\n"
                         "setup.demoslide=%d\n"
                         "data.distrib=%s\n",
                         (int)FixedTimestep,
                         (int)DisplayVSync,
                         (int)Island, (int)NumCube, (int)DemoSlide,
                         Distrib_Name(DistribVersion));
    if (wrote <= 0 || (size_t)wrote >= n)
        return 0;
    at = (size_t)wrote;
    for (i = 0; (table = ConfigFile_SettingTable(i, &count)) != NULL; i++) {
        if (!Settings_DescribeRecorded(table, count, out, n, &at))
            return 0;
    }
    return 1;
}

/* ---- snapshots, and the dance the 1997 serialiser requires ------------------ */

/* SaveGame writes "the current game", so writing one anywhere else means briefly
   becoming that game: the save context is the player's name, path and version, and
   there is no parameterised form. Borrow the three, write, put them back. Kept here
   with the rest of the engine handling rather than in whoever wants a snapshot, so the
   borrowing happens once and is restored on the one path.

   Measured, a save restores everything the state digest covers except the position and
   heading of actors that were moving, which are re-derived from their scripts on load. What
   the camera's angles become on the first frame after the load is not only the save's to
   say (Control_WriteUncarried). */
/* The save context is the player's name, the path and the format version. Writing a
   save anywhere but "here" means borrowing all three, and so does driving a load, so the
   borrow lives in one place with one saved copy. Not reentrant on purpose: nothing here
   nests, and a stack of saved contexts would hide a leak rather than prevent one. */
static char s_ctxName[MAX_SIZE_PLAYER_NAME + 1];
static char s_ctxPath[ADELINE_MAX_PATH];
static S32 s_ctxVersion = 0;
static S32 s_ctxHeld = 0;

void Control_BorrowSaveContext(void) {
    if (s_ctxHeld)
        return;
    strncpy(s_ctxName, PlayerName, sizeof s_ctxName - 1);
    s_ctxName[sizeof s_ctxName - 1] = 0;
    snprintf(s_ctxPath, sizeof s_ctxPath, "%s", GamePathname);
    s_ctxVersion = NumVersion;
    s_ctxHeld = 1;
}

void Control_ReturnSaveContext(void) {
    if (!s_ctxHeld)
        return;
    strncpy(PlayerName, s_ctxName, MAX_SIZE_PLAYER_NAME);
    PlayerName[MAX_SIZE_PLAYER_NAME] = 0;
    snprintf(GamePathname, ADELINE_MAX_PATH, "%s", s_ctxPath);
    NumVersion = s_ctxVersion;
    s_ctxHeld = 0;
}

S32 Control_WriteSnapshot(const char *path) {
    if (path == NULL || path[0] == 0)
        return 0;

    Control_BorrowSaveContext();
    snprintf(GamePathname, ADELINE_MAX_PATH, "%s", path);
    strncpy(PlayerName, "rec", MAX_SIZE_PLAYER_NAME);
    PlayerName[MAX_SIZE_PLAYER_NAME] = 0;
    NumVersion = NUM_VERSION | SAVE_COMPRESS;
    S32 saved = SaveGame(TRUE);
    Control_ReturnSaveContext();
    return saved ? 1 : 0;
}

/* MainLoop clears FlagLoadGame at `restartloop`, which it passes through on entry and
   on a restart, not once per iteration. A load driven from outside never returns there,
   so the flag stays set where a fresh --load's would be clear, and several places in the
   object loop branch on it. */
void Control_ClearLoadFlag(void) { FlagLoadGame = FALSE; }

S32 Control_CheckSave(const char *path) {
    char memo[ADELINE_MAX_PATH];
    S32 whole;

    snprintf(memo, sizeof memo, "%s", GamePathname);
    snprintf(GamePathname, ADELINE_MAX_PATH, "%s", path);
    whole = LoadGameCheck();
    snprintf(GamePathname, ADELINE_MAX_PATH, "%s", memo);
    return whole;
}

/* Ask the engine to load a save. It lands on MainLoop's own `NewCube != -1` block at
   the top of the next tick, which is why the caller needs Control_LoadSettled to know
   when it has. */
void Control_RequestLoad(const char *path) {
    if (path == NULL || path[0] == 0)
        return;
    snprintf(GamePathname, ADELINE_MAX_PATH, "%s", path);
    FlagLoadGame = TRUE;
    LoadGameNumCube();
}

/* ChangeCube has consumed the pending load. */
S32 Control_LoadSettled(void) { return NewCube == -1; }

S32 Control_SaveVersion(void) { return NumVersion; }

void Control_SetSaveVersion(S32 v) { NumVersion = v; }

/* -------------------------------------------------------------------------- */
/* Render-position probe (issue #412, docs/plan/RENDER_INTERP_PLAN.md Phase 0). */
/* -------------------------------------------------------------------------- */

/* The ground point is taken anew once the hero is this far from it: near him it
   is on screen, and it stays put long enough to be measured against. */
#define RENDER_TRACE_GROUND_REACH 3000

static int s_render_trace = 0;
static U32 s_render_frame = 0;
static S32 s_render_ground[3];
static S32 s_render_ground_num = 0; /* which ground point: a new number is a new one, 0 is none yet */
static S32 s_render_ground_cube = -1;

/* Toggle the render-position trace. Resets the rendered-frame counter so a run's frames are numbered
   from the toggle. */
void Control_RenderTrace(int on) {
    s_render_trace = on ? 1 : 0;
    s_render_frame = 0;
    s_render_ground_num = 0;
}

/* The point on the screen, in pixels of the frame, through the view the frame was drawn with. */
static void render_trace_project(S32 x, S32 y, S32 z, S32 *sx, S32 *sy) {
    const S32 xp = Xp, yp = Yp, x0 = X0, y0 = Y0, z0 = Z0; /* the engine's own last results */

    *sx = *sy = -1;
    if (PtrProjectPoint(x, y, z)) {
        *sx = Xp;
        *sy = Yp;
    }
    Xp = xp;
    Yp = yp;
    X0 = x0;
    Y0 = y0;
    Z0 = z0;
}

/* One line per RENDERED frame, throttle-skipped ones included: what the picture shows, against what
   the simulation holds. --dump-state cannot show it, because it reports the simulation, which moves
   once a step whatever the picture does. Call it right after AffScene, while the frame's drawn
   positions and its view still stand. Changes nothing the game reads.

   `t` and `step` are the game clock and the end of the last simulated step, `pos` the hero as drawn,
   `beta` his facing as drawn, `sim` him as simulated, `scr` where that is on the screen, and `ground`
   the same for a point that stands still in the world (its number first; a new number is a new
   point), which is how the view itself is seen to move. */
void Control_RenderTraceFrame(void) {
    if (s_render_trace) {
        T_OBJ_3D *hero = &ListObjet[NUM_PERSO].Obj;
        S32 sim[3] = {hero->X, hero->Y, hero->Z};
        S32 hx, hy, gx, gy;

        ObjInterp_TruePos(NUM_PERSO, sim);

        S32 dx = sim[0] - s_render_ground[0], dz = sim[2] - s_render_ground[2];

        if (!s_render_ground_num OR s_render_ground_cube != NumCube OR dx > RENDER_TRACE_GROUND_REACH
                                                                                OR dx<-RENDER_TRACE_GROUND_REACH OR dz>
                                                                                    RENDER_TRACE_GROUND_REACH
                                                                                        OR dz < -RENDER_TRACE_GROUND_REACH) {
            s_render_ground[0] = sim[0];
            s_render_ground[1] = sim[1];
            s_render_ground[2] = sim[2];
            s_render_ground_num++;
            s_render_ground_cube = NumCube;
        }
        FollowCamSceneBegin(); /* through the view the frame was drawn with */
        render_trace_project(hero->X, hero->Y, hero->Z, &hx, &hy);
        render_trace_project(s_render_ground[0], s_render_ground[1], s_render_ground[2], &gx, &gy);
        FollowCamSceneEnd();
        Log_Info("[rendertrace] frame %u t=%u step=%u pos=(%d,%d,%d) beta=%d sim=(%d,%d,%d) scr=(%d,%d) "
                 "ground=(%d,%d,%d)",
                 (unsigned)s_render_frame, (unsigned)TimerRefHR, (unsigned)LastSimRefHR, (int)hero->X,
                 (int)hero->Y, (int)hero->Z, (int)hero->Beta, (int)sim[0], (int)sim[1], (int)sim[2], (int)hx,
                 (int)hy, (int)s_render_ground_num, (int)gx, (int)gy);
    }
    s_render_frame++;
}

#ifdef __cplusplus
}
#endif
