#include "INITADEL.H"

#include "C_EXTERN.H"
#include "DIRECTORIES.H"
#include "PERSO.H"         /* BootFatal — fatal exit for init failures */
#include "RES_SWITCH.H"    /* Res_LoadBootDimensions — CLI > cfg > default */
#include "RENDER_SWITCH.H" /* Renderer_LoadBootChoice — the boot renderer */

#include "AIL/COMMON.H"
#include "CONSOLE/CONSOLE.H" /* console buffer sink printer adapter */
#include "CONTROL.H"
#include "JOYSTICK.H"

#include "RES_DISCOVERY.H" /* Res_GetDiscoverySource for the Assets banner line */
#include <GPU/RENDER_GL.H>
#include <GPU/GPURENDERER.H> /* GpuRenderer boot init for the chosen backend */
#include <SYSTEM/ANDROID.H>  /* Android_GetPreviousCrashNote for the banner */
#include <SYSTEM/LOG.H>
#include "SVGA/INITMODE.H"
#include "SVGA/SCREEN.H"
#include "SVGA/VIDEO.H"
#include "SYSTEM/CMDLINE.H"
#include "SYSTEM/CPU.H"
#include "SYSTEM/DEFFILE.H"
#include "SYSTEM/DISCIMG.H"
#include "SYSTEM/DISPOS.H"
#include "SYSTEM/EVENTS.H"
#include "SYSTEM/EXIT.H"
#include "SYSTEM/FILES.H"
#include "SYSTEM/KEYBOARD.H"
#include "SYSTEM/LOGPRINT.H"
#include "SYSTEM/LZ.H"
#include "SYSTEM/MOUSE.H"
#include "SYSTEM/RESOLUTION.H"
#include "SYSTEM/TIMER.H"
#include "SYSTEM/WINDOW.H"

#include <stdlib.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif
int WriteEmbeddedDefaultLba2Cfg(const char *destPath);
#ifdef __cplusplus
}
#endif
#include <unistd.h>

#include <PLATFORM/PLATFORM.H>

/* How long the boot will wait for a window, and how often it retries.
   Generous on purpose: this loop ends the moment the surface comes back, so the
   bound is only ever reached by a window that is never coming, and the cost of
   waiting is a backgrounded game polling every quarter second. The permission
   wait upstream cannot be sized this way, having no signal that ends it early. */
#define BOOT_WINDOW_WAIT_MS 120000
#define BOOT_WINDOW_POLL_MS 250

#if defined(__APPLE__)
#include <TargetConditionals.h>
#endif
#if defined(_WIN32)
#define LOG_PLATFORM_NAME "Windows"
#elif defined(__APPLE__) && TARGET_OS_IOS
#define LOG_PLATFORM_NAME "iOS"
#elif defined(__APPLE__)
#define LOG_PLATFORM_NAME "macOS"
#elif defined(__ANDROID__)
#define LOG_PLATFORM_NAME "Android"
#elif defined(__linux__)
#define LOG_PLATFORM_NAME "Linux"
#else
#define LOG_PLATFORM_NAME "Unknown"
#endif

#if defined(__x86_64__) || defined(_M_X64)
#define LOG_ARCH_NAME "x86_64"
#elif defined(__i386__) || defined(_M_IX86)
#define LOG_ARCH_NAME "x86"
#elif defined(__aarch64__) || defined(_M_ARM64)
#define LOG_ARCH_NAME "arm64"
#elif defined(__arm__)
#define LOG_ARCH_NAME "arm"
#else
#define LOG_ARCH_NAME "unknown"
#endif

// -----------------------------------------------------------------------------
#include "BUILD_INFO.h"
#include "BOOT_EXIT.H"
#ifdef DEMO
#define APPNAME LBA2_PRODUCT_NAME_DEMO " " LBA2_VERSION_STRING
#else // DEMO
#define APPNAME LBA2_PRODUCT_NAME " " LBA2_VERSION_STRING
#endif // DEMO

#define ibuffer ScreenAux
#define ibuffersize (RESOLUTION_X * RESOLUTION_Y + RECOVER_AREA)

// -----------------------------------------------------------------------------
#ifndef RESOLUTION_DEPTH
#define RESOLUTION_DEPTH 8
#endif

// ··········································································
#ifdef DEBUG_MALLOC
atexit(SafeErrorMallocMsg);
#endif

// ··········································································

/* Adapter handed to the console buffer sink so the log core (now in LIB386)
   stays free of any dependency on CONSOLE (SOURCES). Maps the line's kind and
   severity to a console colour — the in-engine console shows level/structure as
   colour, not a text tag. Banner/section lines get the cyan structural accent
   (matching the terminal sink's bookends); ordinary lines colour by severity. */
static void ConsoleLogLine(const char *line, LogSeverity sev, LogLineKind kind) {
    int colour = CONSOLE_COL_DEFAULT;
    if (kind == LOG_LINE_BANNER || kind == LOG_LINE_SECTION) {
        colour = CONSOLE_COL_BANNER;
    } else {
        switch (sev) {
        case LOG_DEBUG:
            colour = CONSOLE_COL_DEBUG;
            break;
        case LOG_WARN:
            colour = CONSOLE_COL_WARN;
            break;
        case LOG_ERROR:
            colour = CONSOLE_COL_ERROR;
            break;
        case LOG_INFO:
            colour = CONSOLE_COL_DEFAULT;
            break;
        }
    }
    Console_PrintColored(colour, "%s", line);
}

void InitAdeline(S32 argc, char *argv[]) {
    {
        char resFolderPath[ADELINE_MAX_PATH] = "";
        char saveFolderPath[ADELINE_MAX_PATH] = "";
        char recFolderPath[ADELINE_MAX_PATH] = "";
        char cfgFilePath[ADELINE_MAX_PATH] = "";
        char logFilePath[ADELINE_MAX_PATH] = "";

        GetResPath(resFolderPath, ADELINE_MAX_PATH, NULL);
        GetSavePath(saveFolderPath, ADELINE_MAX_PATH, NULL);
        GetRecordingsPath(recFolderPath, ADELINE_MAX_PATH, NULL);
        GetCfgPath(cfgFilePath, ADELINE_MAX_PATH, CFG_NAME);
        GetLogPath(logFilePath, ADELINE_MAX_PATH, LOG_NAME);

        /* The structured log + file/terminal sinks are already up: main() starts
           them before game-data discovery so the discovery/picker diagnostics are
           captured (docs/plan/BOOT_LOG_PLAN.md). Add the in-engine F12 console sink now
           — it has no surface until we're past early boot, so it joins here rather
           than at Log_Init. The file sink reuses adeline.log (CreateLog truncated
           it for this launch); both it and the legacy LogPrintf sites share it. */
        Log_AddSink(Log_MakeConsoleBufferSink(ConsoleLogLine));

        /* Boot identity + key paths up top, so a pasted log is self-describing. */
        Log_Banner("%s · %s %s · %d cores · %d GB RAM", APPNAME, LOG_PLATFORM_NAME,
                   LOG_ARCH_NAME, g_platform.system.cpu_count(),
                   (g_platform.system.ram_mb() + 512) / 1024);
        Log_Raw("Built %s %s from commit %s", __DATE__, __TIME__, LBA2_COMMIT_STRING);
        /* Which probe found the assets, in parentheses after the path. The probe
           list runs silently, so "the engine booted the wrong install" and "the
           engine ignored what I set" look identical in a bug report. Naming the
           winner makes a pasted banner enough to tell them apart. */
        {
            const char *foundVia = Res_GetDiscoverySource();
            if (foundVia != NULL && foundVia[0] != '\0') {
                Log_Raw("Assets: %s  (%s)", resFolderPath, foundVia);
            } else {
                Log_Raw("Assets: %s", resFolderPath);
            }
        }
        /* When a disc image is mounted, one aligned line beside Assets: naming
           the image (basename only; it lives in the assets dir above). Silent
           (no line) otherwise, so the banner is byte-identical to a
           filesystem-only install. */
        {
            char discPath[ADELINE_MAX_PATH] = "";
            S32 discFiles = 0;
            if (DiscImage_GetBannerInfo(discPath, ADELINE_MAX_PATH, &discFiles)) {
                const char *discName = strrchr(discPath, '/');
#ifdef _WIN32
                /* Windows paths may use '\\'; keep whichever separator is last. */
                const char *bs = strrchr(discPath, '\\');
                if (bs != NULL && (discName == NULL || bs > discName))
                    discName = bs;
#endif
                discName = discName ? discName + 1 : discPath;
                Log_Raw("Disc:   mounted %s  (ISO9660, %d files)", discName, (int)discFiles);
            }
        }
        Log_Raw("Saves:  %s", saveFolderPath);
        /* Beside the saves rather than under them, so a player looking for what they
           just recorded does not find it by opening save/. A recording named without a
           directory lands here, which is what `rec` with no argument does, so the one
           place the name has to be resolvable from is a pasted banner. */
        Log_Raw("Recs:   %s", recFolderPath);
        Log_Raw("Config: %s", cfgFilePath);
        Log_Raw("Log:    %s", logFilePath);
        /* Where the three above came from. The Assets line names the probe that
           won for the same reason: a run that wrote somewhere unexpected for a
           good reason (a forgotten LBA2_USER_DIR, a --profile in a shortcut)
           and one that is simply wrong look identical in a bug report
           otherwise. Silent on a plain run, so an install that names neither
           keeps the banner it always had. */
        {
            const char *profile = Directories_GetProfile();
            const char *source = Directories_GetUserDirSource();
            const int named = (profile[0] != '\0');
            const int overridden = (strcmp(source, "default") != 0);
            if (named && overridden) {
                Log_Raw("Writes: profile '%s' under %s", profile, source);
            } else if (named) {
                Log_Raw("Writes: profile '%s'", profile);
            } else if (overridden) {
                Log_Raw("Writes: %s", source);
            }
        }
        /* Both of these happen while the user directory is still being chosen,
           which is before this log exists -- the log file lives in the folder
           being chosen. They are recorded there and read back here, because a
           player whose saves moved, or whose saves are somewhere they cannot
           reach, has no other way to find out. */
        {
            const char *unwritable = Directories_GetUnwritableRoot();
            const char *migratedFrom = Directories_GetMigratedFrom();
            if (unwritable[0] != '\0') {
                Log_Raw("Note:   %s could not be written to, so the folders above"
                        " were used instead",
                        unwritable);
            }
            if (migratedFrom[0] != '\0') {
                if (Directories_MigrationWasPartial()) {
                    Log_Raw("Note:   saves and settings were copied up from %s,"
                            " but some files could not be copied and are still"
                            " only there",
                            migratedFrom);
                } else {
                    Log_Raw("Note:   saves and settings were copied up from %s,"
                            " which still has its own copy",
                            migratedFrom);
                }
            }
            /* A native crash in the last run, found in the system's exit records. */
            {
                const char *previousCrash = Android_GetPreviousCrashNote();
                if (previousCrash[0] != '\0')
                    Log_Raw("Note:   %s", previousCrash);
            }
            /* Two folders both holding saves. Named rather than merged: both are
               somebody's real progress and nothing here can tell which one they
               mean. A player who reinstalled and played before granting storage
               access again has exactly this, and would otherwise just find some
               of their progress missing with nothing to explain it. */
            {
                const char *rival = Directories_GetRivalUserDir();
                if (rival[0] != '\0') {
                    Log_Raw("Note:   another set of saves is in %s and is NOT"
                            " being used; copy them over by hand if they are the"
                            " ones you want",
                            rival);
                }
            }
        }
        Log_Raw("");
    }

    // ··········································································
    {
        if (!InitEvents()) {
            BootFatal("The input/event system could not be initialized.");
        }
        Log_Info("Events     ok");
    }

    // ··········································································
    {
        InitJoystick();
        if (JoystickIsPresent())
            Log_Info("Joystick   %s (%s)", JoystickGetName(), Joystick_KindName(JoystickGetKind()));
        else
            Log_Info("Joystick   %s", JoystickGetName());
    }

    // --- WINDOW ----------------------------------------------------------------
    /* Window/Render status lines are emitted after InitGraphics below, once the
       surface dimensions and mode are known. */
    {
        if (!InitWindow(APPNAME)) {
            BootFatal("The game window could not be created.");
        }
    }

    // ··········································································
    //  Config File
    //  Nothing is copied. The config beside the game data is read as a layer
    //  under this run's own (see the DefFile section below), so it keeps
    //  answering for the game data every boot instead of being snapshotted into
    //  a profile that then outlives the install it was taken from.
    //
    //  An install shipping no config has nothing to layer, so the built-in
    //  template is installed once, exactly as before. It is a seed and not a
    //  third layer on purpose: as a layer its values would also reach every
    //  install that ships a config but leaves a key out, changing settled
    //  defaults (FullScreen among them) on machines that never saw it.
    GetCfgPath(PathConfigFile, ADELINE_MAX_PATH, CFG_NAME);
    {
        char PathSeedConfigFile[ADELINE_MAX_PATH];
        GetDefaultCfgPath(PathSeedConfigFile, ADELINE_MAX_PATH, CFG_NAME);
        if (!ExistsFileOrDir(PathConfigFile) && !ExistsFileOrDir(PathSeedConfigFile)) {
            if (!WriteEmbeddedDefaultLba2Cfg(PathConfigFile)) {
                BootFatal("Could not write a default configuration file to '%s'.",
                          PathConfigFile);
            }
            Log_Warn("Config     wrote built-in template (no default in game data)");
        }
    }

    // ··········································································
    //  CMDLINE
    GetCmdLine(argc, argv);

    // OS/platform is reported in the boot header (LOG_PLATFORM_NAME).

    // ··········································································
    //  CPU
    // TODO: Remove when all ASM is ported to C
    if (!FindAndRemoveParam("/CPUNodetect")) {
        //ProcessorIdentification();
        ProcessorSignature.FPU = 1;
        ProcessorSignature.Family = 5;
        ProcessorSignature.Model = 4;
        ProcessorSignature.Manufacturer = 1;
        ProcessorFeatureFlags.MMX = 0;
    }

    // ··········································································
    //  AIL API init (for vmm_lock/timer)

    /* --no-audio (harness): skip the SDL audio subsystem entirely. Avoids the
       SDL dummy driver's nanosleep pacing — ~58% of sys time in projection_demo
       on a WSL2 setup. Player builds always init audio; this gate is only
       reached when the harness explicitly opts out. Call sites under
       LIB386/AIL/SDL/ gate samples on Sample_Driver_Enabled and new music/video
       playback on audio-subsystem readiness, so disabled audio does not decode
       tracks or try to open output devices. */
    if (!Control_NoAudio()) {
        InitAIL(); // TODO: Reorganize/reposition closer to sound subsystem
    }

    // --- VIDEO
    // -------------------------------------------------------------------

    if (!InitVideo()) {
        BootFatal("The video system could not be initialized.");
    }

    if (!InitScreen()) {
        BootFatal("The display surface could not be created.");
    }

    {
        /* Same boot-resolution resolver PERSO.CPP main uses for
           Mem_ConfigureScreenBuffers — precedence is
              --resolution CLI > lba2.cfg ResolutionX/Y > compile-time default.
           PERSO.CPP already called GetCfgPath / Res_LoadBootDimensions,
           so the file read here re-reads a known-good cfg (DefFileBufferInit
           is idempotent — module statics are fully re-anchored on re-init).
           Both call sites MUST stay in sync or MainBuffer (sized in PERSO)
           ends up at a different resolution than Log/Screen (sized here),
           which makes scene rendering clip to the smaller dimensions. */
        U32 reqResX, reqResY;
        Res_LoadBootDimensions(&reqResX, &reqResY);
        /* Read the fullscreen choice now so the window is created fullscreen up
           front; the later ReadConfigFile -> SetWindowFullscreen pass then just
           confirms it instead of flipping a windowed window. */
        const bool reqFullscreen = Res_LoadBootFullscreen();
#ifdef USE_GPURENDERER
        /* GPU renderer selection for this boot: the cfg "Renderer" key normally,
           LBA2_GPU_RENDERER=opengl|sdl3gpu as a one-run dev override.
           Absent or unrecognised keeps the software rasterizer. The window is
           made with the surface the backend draws through, so the choice is made
           before InitGraphics below. */
        const GpuRendererBackendId bootBackend = Renderer_LoadBootChoice();
        Renderer_PrepareBootSurface(bootBackend);
        /* The player's stored GPU render scale, read in the same before-
           InitGraphics window; it does not shape the window, so it is stashed
           here and applied to the backend below once it is up. */
        RenderQuality = Renderer_LoadBootQuality();
#endif
        /* A window can be refused for a reason that passes: on Android the
           surface belongs to whatever is in front, so the All Files Access
           screen this boot may have opened takes it away, and SDL reports it as
           a mode that could not be set. Waiting is the whole fix, because the
           same call succeeds the moment the player is back. Desktop does not
           have that state and does not wait. */
        U32 waitedMs = 0;
        bool graphicsUp = InitGraphics(reqResX, reqResY, reqFullscreen);
        while (!graphicsUp && Window_CanLoseNativeWindow() &&
               waitedMs < BOOT_WINDOW_WAIT_MS) {
            g_platform.system.delay_ms(BOOT_WINDOW_POLL_MS);
            waitedMs += BOOT_WINDOW_POLL_MS;
            graphicsUp = InitGraphics(reqResX, reqResY, reqFullscreen);
        }
        if (!graphicsUp) {
            /* Naming the mode alone sent a player hunting a display problem
               that was not there. Say what to do instead, where doing something
               is possible. */
            BootFatal(Window_CanLoseNativeWindow()
                          ? "The game could not open its window at %ux%u.\n\n"
                            "If a permission screen opened in front of the game, "
                            "grant access and start the game again."
                          : "The graphics mode %ux%u could not be set.",
                      reqResX, reqResY);
        }
        if (waitedMs > 0) {
            Log_Warn("Window   arrived after %ums of waiting", waitedMs);
        }
#ifdef USE_GPURENDERER
        /* Closing the window stops the renderer before exit(), see TheEnd. Set
           whatever the boot renderer: one can be switched on in game. It does
           nothing while none runs. */
        Window_BeforeQuit = GpuRenderer_Shutdown;
        if (bootBackend != GPU_RENDERER_BACKEND_NONE) {
            /* The renderer is opt-in; init failure falls back to software, so a
               window that cannot host the requested backend keeps the game
               playable. */
            if (Renderer_InitBootBackend(bootBackend, reqResX, reqResY)) {
                /* A fallback: the exits that can run from here on call it first,
                   see TheEnd in BOOT_EXIT.CPP. */
                atexit(GpuRenderer_Shutdown);
                /* The stored render scale applies to whichever backend came up;
                   a software fallback has no GPU target and ignores it. A
                   target that cannot be made at any scale stops the renderer
                   and gives the window back to software, as a failed init. */
                GpuRenderer_SetRenderQuality((U32)RenderQuality);
                if (!GpuRenderer_IsActive()) {
                    Log_Warn("Renderer  no target at quality %d; using software", (int)RenderQuality);
                }
            }
        }
#endif
        /* The "Display" status line is logged from main() after InitProgram,
           alongside the rest of the post-init summary. */
    }

    // ··········································································
    //  Midi + Sample devices

#if ((inits) & INIT_MIDI)
#ifndef LIB_AIL
#error ADELINE: you need to include AIL.H
#endif
    if (!InitMidiDriver(NULL)) {
        BootFatal("The MIDI audio device could not be initialized.");
    }
#endif

    // ··········································································
    //  Sample device
    if (Control_NoAudio()) {
        Log_Info("Audio      disabled (--no-audio)");
    } else {
#ifndef LIB_AIL
#error ADELINE: you need to include AIL.H
#endif
        if (!InitSampleDriver(NULL)) {
            /* Audio failure must not prevent game launch. Samples stay disabled
               when their driver fails; music/video skip an uninitialized audio
               subsystem and report output-device failures when it is ready. */
            Log_Warn("Audio      none - running silently");
        } else if (!Sample_DriverPlaysSound()) {
            /* The null backend initialises and reports success, then plays nothing.
               Saying "44100 Hz stereo" there sends anyone debugging silence, or a
               replay that diverges on audio, to look at the device. */
            Log_Info("Audio      none - built without a sound backend");
        } else {
            Log_Info("Audio      44100 Hz stereo");
        }
    }

    // ··········································································
    //  Smacker
    /*
  #ifndef LIB_SMACKER

  #error ADELINE: you need to include SMACKER.H

  #endif

    LogPuts("\nInitialising Smacker. Please wait...\n");

    InitSmacker()	;
  */
    // ··········································································
    //  keyboard

    InitKeyboard();

    // ··········································································
    //  mouse
    InitMouse();

    // ··········································································
    //  init Timer

    InitTimer();

    // ··········································································
    //chdir(resFolderPath);

    // ··········································································
    //  DefFile
    //
    //  Two layers, highest priority first: the config this run owns, then the
    //  one shipped beside the game data. A key is taken from the first layer
    //  that defines it; a key neither defines falls to the compiled default the
    //  read site names.
    //
    //  This replaced copying the game-data config into a fresh profile. A copy
    //  is a snapshot: whichever install a profile first booted against decided
    //  its release, language and key bindings for good, and pointing that same
    //  profile at another release left it announcing the first one's publisher
    //  while reading the second one's data. Layering keeps the game data's keys
    //  answering for the game data, every boot, while the keys the player has
    //  actually changed stay theirs -- WriteConfigFile writes only those, into
    //  the owned file alone.
    //
    //  Nothing writes through this buffer: DefFileBufferWriteString refuses
    //  while layers are attached, and WriteConfigFile re-loads the owned file
    //  first.
    {
        char PathDataConfigFile[ADELINE_MAX_PATH];
        S32 fromData;

        DefFileBufferInit(PathConfigFile, (void *)(ibuffer), ibuffersize);

        GetDefaultCfgPath(PathDataConfigFile, ADELINE_MAX_PATH, CFG_NAME);
        fromData = DefFileBufferAppendFile(PathDataConfigFile);

        Log_Info("Config     %s%s", ExistsFileOrDir(PathConfigFile) ? "own" : "own (none yet)",
                 fromData ? " + game data" : "");
    }

    // ··········································································
}

// ··········································································
