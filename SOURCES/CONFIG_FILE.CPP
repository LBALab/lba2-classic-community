#include "C_EXTERN.H"

#include "CONFIG_FILE.H"
#include "CONFIG_OVERLAY.H"         /* autoexec.cfg: settings for the run only */
#include "CONSOLE/CONSOLE_SCRIPT.H" /* the line hook that feeds it */
#include "SETTINGS.H"
#include "CONSOLE/CONSOLE.H" /* Console_SetToggleScancode */
#include "CONTROL.H"         /* Control_Has* / Control_Get*: the per-run overrides */
#include "DIRECTORIES.H"     /* the cfg's path */
#include "DISTRIB.H"         /* Distrib_* : the release the data says it is */
#include "EXPLOITFIX.H"      /* fix_exploits */
#include "FOLLOWCAM.H"       /* the Auto camera's settings */
#include "FOLLOWCAM_CFG.H"   /* and their defaults */
#include "GAMEMENU.H"        /* SetDetailLevel, MenuSystemChoice */
#include "GAMEMENU_MOUSE.H"  /* MenuMouse_Changed */
#include "KEY_NAMES.H"
#include "INPUT.H"         /* Read/WriteInputConfig, Read/WriteGamepadConfig, ReadConfigKey */
#include "UI_CANVAS.H"     /* UiScale, the dialogue's size */
#include "JOYSTICK.H"      /* JoystickDeadzone */
#include "MOUSE_CAPTURE.H" /* MouseConfine */
#include "RES_SWITCH.H"
#include "RETAILFIX.H"         /* the retail fixes' settings */
#include "SCENEKEEP.H"         /* scene_keep (#538) */
#include "EXTFOV.H"            /* ExteriorFov and ExtFov_Changed, the exterior view's row */
#include "IMAGE_LOAD.H"        /* PictureSize, the dialogue pictures' row */
#include "ISOVIEW.H"           /* InteriorView and IsoView_Changed, the interior view's row */
#include <OBJECT/AFF_OBJ.H>    /* ObjPerspectiveTextures */
#include <PLATFORM/PLATFORM.H> /* PLATFORM_FILTER_*, and why a mode was refused */
#include <POLYGON/POLYFILT.H>  /* PolyTexFilter / EnvTexFilter */
#include "RENDER_SWITCH.H"
#include <GPU/RENDER_GL.H> /* DisplayTexFilter / RenderQuality (GPU renderer flags) */
#include <SVGA/SCREEN.H>
#include <SYSTEM/KEYBOARD_KEYS.H> /* K_F12, the console toggle default */
#include <SYSTEM/LOG.H>
#include <SYSTEM/STRING.H>
#include <SYSTEM/WINDOW.H>

extern S32 GfxDitherShading; /* defined in POLYFILT's caller; no header declares it */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "AMBIANCE.H"

/*══════════════════════════════════════════════════════════════════════════*
                      █▀▀▀▀ █▀▀▀█ ██▄ █ █▀▀▀▀  █    █▀▀▀▀
                      ██    ██  █ ██▀██ ██▀▀   ██   ██ ▀█
                      ▀▀▀▀▀ ▀▀▀▀▀ ▀▀  ▀ ▀▀     ▀▀   ▀▀▀▀▀
 *══════════════════════════════════════════════════════════════════════════*/
/*──────────────────────────────────────────────────────────────────────────*/

/* What lba2.cfg held for a setting some override may be forcing for this run,
   and what the override forced (-1 when none). WriteConfigFile needs both to
   tell a per-run override apart from a genuine change.

   Every flag here says "this run only" in its own help text, and a run that
   said so must not leave the value behind for the next one: `--fixed-timestep 100`
   once would otherwise throttle every later launch, and `--language Deutsch` for
   one look at the German text would make German the setting. --resolution is
   deliberately not in this list; it is a player-facing preference that persists
   on purpose (see WriteConfigFile). */
static S32 StoredTexFilter = 0;
static S32 EnvTexFilter = -1;
/* How the frame is filtered when stretched to the window: one of
   PLATFORM_FILTER_*. Only this file reads it; the backend holds the mode in use. */
static S32 DisplayPresentFilter = PLATFORM_FILTER_NEAREST;
static S32 StoredPresentFilter = PLATFORM_FILTER_NEAREST;
static S32 EnvPresentFilter = -1;
static S32 StoredFixedTimestep = 16;
static S32 StoredLanguage = 0;
static S32 StoredVSync = TRUE;
static S32 StoredRenderer = GPU_RENDERER_BACKEND_NONE;
/* The renderer the boot settled on, which is not always the one lba2.cfg names. */
static S32 BootRenderer = GPU_RENDERER_BACKEND_NONE;

static void NoteHandKeys(void);

/* Where the live value came from, for the five rows a per-run override can force.
   Only those need it: the rule a source decides is what a forced run leaves
   behind, and a row no flag touches keeps its value either way. */
static T_SETTING_SOURCE SourceTexFilter = SETTING_FROM_DEFAULT;
static T_SETTING_SOURCE SourcePresentFilter = SETTING_FROM_DEFAULT;
static T_SETTING_SOURCE SourceFixedTimestep = SETTING_FROM_DEFAULT;
static T_SETTING_SOURCE SourceVSync = SETTING_FROM_DEFAULT;
static T_SETTING_SOURCE SourceRenderer = SETTING_FROM_DEFAULT;

/* The value to write for such a setting: the stored preference while the live
   value is still the one the override forced, otherwise the live value, because
   then something during the run changed it on purpose.

   The comparison is on the value, not on who last wrote it. Settings reached
   through cvars are registered as bare pointers with no on-change hook, so
   setting the same value from the console during an overridden run cannot be
   told from not touching it: that does not persist, while setting a different
   one does. Accepted trade for not growing the cvar API. */
void ConfigFile_NoteBootLanguage(S32 language) {
    StoredLanguage = language;
    /* Again, now that InitLanguage has read the two languages and turned the
       subtitles on for a copy with no speech. */
    NoteHandKeys();
}

/* -1 when the run was not given the flag, which is what Settings_ValueToPersist wants. */
static S32 ForcedFixedTimestep(void) {
    return Control_HasFixedTimestep() ? (S32)Control_GetFixedTimestep() : -1;
}

static S32 ForcedLanguage(void) {
    return Control_HasLanguage() ? (S32)Control_GetLanguage() : -1;
}

static S32 ForcedVSync(void) {
    return Control_HasVSync() ? (S32)Control_GetVSync() : -1;
}

/* The texture filter is forced by an environment variable rather than a flag,
   so its "was it forced" answer is a variable the read path already sets. */
static S32 ForcedTexFilter(void) {
    return EnvTexFilter;
}

static S32 ForcedPresentFilter(void) {
    return EnvPresentFilter;
}

/* What the boot settled on is this run's and nobody's choice: software where the
   one lba2.cfg names could not start, or what LBA2_GPU_RENDERER asked for. Never
   -1: where the two agree, either is the value to write. */
static S32 ForcedRenderer(void) {
    return BootRenderer;
}

/* The setting keeps what was asked for, so a preference survives a build that
   cannot do it; that build presents on nearest and the log says why. */
static S32 PresentFilterInUse = PLATFORM_FILTER_NEAREST;

static void ApplyPresentFilter(S32 mode) {
    PresentFilterInUse = mode;
    if (Window_SetPresentFilter(mode))
        return;
    Log_Warn("Present filter %d is not available: %s. Using nearest.", (int)mode, g_platform.system.get_error());
    Window_SetPresentFilter(PLATFORM_FILTER_NEAREST);
    PresentFilterInUse = PLATFORM_FILTER_NEAREST;
}

S32 ConfigFile_PresentFilterInUse(void) {
    return PresentFilterInUse;
}

/* The window follows a runtime write, as it does the menus' Fullscreen row. */
static void ApplyDisplayFullScreen(S32 on) {
    SetWindowFullscreen(on != FALSE);
}

/* MainLoop derives Shadow, RainEnable and the sea and horizon from DetailLevel on
   entry, so a value set after that, by a replay borrowing the recording's, only
   counts once they are derived again. RainEnable matters to a replay: rain draws
   from the shared random stream. */
static void ApplyDetailLevel(S32 level) {
    (void)level;
    SetDetailLevel();
}

/* LBA2_PRESENT_FILTER takes the names, or the numbers the cfg and console use. */
static S32 ParsePresentFilter(const char *text) {
    static const char *const names[] = {"nearest", "linear", "pixelart"};
    S32 i;

    for (i = PLATFORM_FILTER_NEAREST; i <= PLATFORM_FILTER_PIXELART; i++) {
        const bool isNumber = (text[0] == '0' + i AND text[1] == '\0');
        if (isNumber OR !strcasecmp(text, names[i]))
            return i;
    }
    return -1;
}

/* A runtime RenderQuality write (the `quality` cvar, or any future surface that
   goes through Settings_Apply) must reach the live backend at once, not at the
   next boot: the GPU renderer holds its own copy of the scale and rebuilds its
   target on change. The boot path applies its own value separately, since no
   backend exists when the settings table is first read, and the hook is a
   no-op then anyway (GpuRenderer_SetRenderQuality records nothing while the
   renderer is inactive). */
static void ApplyRenderQuality(S32 quality) {
    const S32 wasActive = GpuRenderer_IsActive();
    /* (a 3 is the 4x tier, as GpuRenderer_SetRenderQuality applies it: stored
       as 4, so the cfg and the cvar say what the target is) */
    if (quality == 3) {
        RenderQuality = quality = 4;
    }
    GpuRenderer_SetRenderQuality((U32)quality);
    /* The new target holds no scene: a still camera would show only the
       bodies over black until it moved, so the next frame is drawn whole. */
    if (GpuRenderer_IsActive())
        Renderer_OweRedraw();
    else if (wasActive) {
        /* No target at any quality: the renderer stopped and put a software
           window back, which is now what the display is. */
        Renderer_NoteFellBack();
    }
}

/* The GPU sampling changes how the terrain is drawn, and outdoors with the
   camera still the terrain is not drawn again until the next whole frame: draw
   it whole now, so the new sampling shows at once. */
static void ApplyGpuTexFilter(S32 on) {
    (void)on;
    if (GpuRenderer_IsActive())
        Renderer_OweRedraw();
}

/* Outdoors the buildings are drawn with the ground, on a whole frame only,
   whichever renderer draws them: draw one now, so the change shows at once. */
static void ApplyPerspectiveTextures(S32 on) {
    (void)on;
    Renderer_OweRedraw();
}

/* A runtime Renderer write (the `gfx_renderer` cvar, More options' Graphics row)
   switches the live renderer, as the `renderer` command does: Renderer_ApplyChoice
   remakes the window for it and, when it cannot start, puts software back and
   records 0, which is then what the row reads. Reading lba2.cfg does not come
   here: the boot starts the stored choice itself (Renderer_InitBootBackend). */
static void ApplyRenderer(S32 id) {
    Renderer_ApplyChoice((GpuRendererBackendId)id);
}

/* GpuScene moves the room, sprites and HUD between Log and the target, so the
   picture both hold describes the old setting: draw the next frame whole. */
static void ApplyGpuScene(S32 on) {
    (void)on;
    if (GpuRenderer_IsActive())
        Renderer_OweRedraw();
}

/* The boot and display settings, declared once. Row order is the cfg's key
 * order, which is user-visible: lba2.cfg is rewritten in this order.
 *
 * Some of these can be forced for one run, by a flag, an environment variable or
 * a renderer that could not start, and must not be left behind for the next: the
 * stored column keeps what the cfg held and the writer persists that instead.
 * Language is not here because it is written as a name rather than a number; its
 * override is still handled by hand below.
 *
 * The display rows are left out of recordings: they change how a frame is
 * shown, not what the simulation does. VSync and FixedTimestep are left out
 * because the header already carries them as `mode.vsync` and
 * `mode.fixed_timestep`, and Shadow because SetDetailLevel overwrites it at
 * MainLoop entry, so the recorded DetailLevel decides it.
 *
 * Shadow, AllCameras, DetailLevel and FullScreen are the 1997 game's own
 * settings (its LBA2.CFG), so they have no value from before. FullScreen is the
 * size movies play at, not the window. */
static const T_SETTING BootSettings[] = {
    {"Shadow", NULL, "gfx_shadow", &Shadow, SETTING_CLAMP, 3, 0, 3, NULL, NULL, NULL, NULL,
     "Shadows: 0 none, 1 characters, 2 and objects thrown or dropped, 3 all. gfx_detail sets it again when it is "
     "applied: on entering play, on leaving Options",
     SETTING_NOT_RECORDED, SETTING_BEFORE_NONE},
    /* Not a cam_ name: those are the Auto camera's, which are watched and not played, and
       this decides whether a scene's scripted shots fire. */
    {"AllCameras", NULL, "movie_camera", &AllCameras, SETTING_TRUTHY, TRUE, 0, 1, NULL, NULL, NULL, NULL,
     "Movie camera: the scripted camera shots outdoors that a scene does not force (0 off, 1 on)", SETTING_RECORDED,
     SETTING_BEFORE_NONE},
    /* User-facing name: "Auto camera" (menu/docs); the legacy spelling is read
       so an existing cfg keeps working. The camera module owns its cvar.
       The value from before is on this row, not on cam_follow's: `settings_before`
       with no prefix walks every row and turns the Auto camera off, while
       `settings_before cam_` names console names only and leaves it on, as the
       camera fixtures need. */
    {"FollowCamera", "AutoCameraCenter", NULL, &FollowCamera, SETTING_OR_DEFAULT, FALSE, 0, 1, NULL, NULL, NULL,
     NULL, NULL, SETTING_RECORDED, SETTING_BEFORE(FALSE)},
    {"DetailLevel", NULL, "gfx_detail", &DetailLevel, SETTING_CLAMP, MAX_DETAIL_LEVEL, 0, MAX_DETAIL_LEVEL, NULL, NULL,
     ApplyDetailLevel, NULL,
     "Detail level: 0 no rain, animated sea or horizon, 1 horizon, 2 and rain, 3 and animated sea. Sets gfx_shadow",
     SETTING_RECORDED, SETTING_BEFORE_NONE},
    {"FullScreen", NULL, "gfx_movie_size", &VideoFullScreen, SETTING_OR_DEFAULT, TRUE, 0, 1, NULL, NULL, NULL, NULL,
     "Size movies play at: 0 original size (centred), 1 fit to screen", SETTING_NOT_RECORDED, SETTING_BEFORE_NONE},
    /* A window or the whole screen: how the platform shows the game, with
       nothing to switch off. */
    {"DisplayFullScreen", NULL, "gfx_fullscreen", &DisplayFullScreen, SETTING_OR_DEFAULT, TRUE, 0, 1, NULL, NULL,
     ApplyDisplayFullScreen, NULL, "The window: 0 windowed, 1 fullscreen", SETTING_NOT_RECORDED, SETTING_BEFORE_NONE},
    /* The renderer, a GpuRendererBackendId value (0 = software). The live value
       is the one that runs, GpuRenderer_ActiveBackend. Boot reads the player's
       choice before InitGraphics via Renderer_LoadBootChoice. A boot that cannot
       start it draws in software for that run and keeps the choice: the stored
       column holds it and is what is written, so the next start tries it again (a
       driver update may have fixed it). LBA2_GPU_RENDERER's renderer is as
       little a choice. Setting the row during the run is one, to Software after
       a fallback too, which the source column tells from never touching it. A
       runtime switch that cannot start records software, which is then what
       the display shows. A runtime write switches the live renderer
       (ApplyRenderer). */
    {"Renderer", NULL, "gfx_renderer", &DisplayRenderer, SETTING_OR_DEFAULT, GPU_RENDERER_BACKEND_NONE,
     0, GPU_RENDERER_BACKEND_COUNT - 1, &StoredRenderer, ForcedRenderer, ApplyRenderer, &SourceRenderer,
     "The renderer (0 = software, 1 = OpenGL/ES, 2 = SDL3 GPU); one that cannot start puts software back",
     SETTING_NOT_RECORDED, SETTING_BEFORE(GPU_RENDERER_BACKEND_NONE)},
    /* The GPU CLUT/overlay sampling flag (the Display submenu's Bilinear row).
       Boot keeps the GL renderer's original default (bilinear on); the software
       rasterizer reads the separate TextureFilter key. It only tunes the GPU
       renderers, which the renderer's value from before (software) leaves unread,
       so it has none of its own. */
    {"GpuTexFilter", NULL, "gpu_texfilter", &DisplayTexFilter, SETTING_OR_DEFAULT, TRUE, 0, 1,
     NULL, NULL, ApplyGpuTexFilter, NULL,
     "Bilinear CLUT sampling on the GPU renderers (0 nearest, 1 bilinear)", SETTING_NOT_RECORDED, SETTING_BEFORE_NONE},
    /* GPU render scale, the Display submenu's Quality tier. Read before
       InitGraphics by Renderer_LoadBootQuality; the settings pass below reads
       the same key into the same global, so the boot value and a runtime menu
       change agree. The cvar write reaches the live backend via the hook. */
    {"RenderQuality", NULL, "quality", &RenderQuality, SETTING_OR_DEFAULT, 1, 1, 4,
     NULL, NULL, ApplyRenderQuality, NULL,
     "GPU render scale (1 = native, 2 = 2x, 4 = 4x)", SETTING_NOT_RECORDED, SETTING_BEFORE(1)},
    /* Phased move of scene layers onto the GPU renderers (GPU_SCENE_PLAN.md).
       Off keeps today's hybrid: the interior room, sprites and the HUD draw
       through the software path and composite as the Log overlay. The cvar is
       the runtime surface until the phases read it. */
    {"GpuScene", NULL, "gpuscene", &GpuScene, SETTING_OR_DEFAULT, FALSE, 0, 1,
     NULL, NULL, ApplyGpuScene, NULL,
     "Move scene layers to the GPU renderers (0 = software Log path, 1 = GPU)", SETTING_NOT_RECORDED, SETTING_BEFORE(FALSE)},
    /* Paces frames to the display; how the platform shows the game, with
       nothing to switch off. */
    {"VSync", NULL, NULL, &DisplayVSync, SETTING_OR_DEFAULT, TRUE, 0, 1, &StoredVSync, ForcedVSync, NULL, &SourceVSync,
     NULL, SETTING_NOT_RECORDED, SETTING_BEFORE_NONE},
    {"DitherShading", NULL, "gfx_dither", &GfxDitherShading, SETTING_OR_DEFAULT, FALSE, 0, 1, NULL, NULL, NULL, NULL,
     "Ordered dither on Gouraud shade rows (softens 16-step banding)", SETTING_NOT_RECORDED, SETTING_BEFORE(FALSE)},
    {"TextureFilter", NULL, "gfx_texfilter", &PolyTexFilter, SETTING_OR_DEFAULT, POLY_TEX_FILTER_OFF,
     POLY_TEX_FILTER_OFF, POLY_TEX_FILTER_BILINEAR, &StoredTexFilter, ForcedTexFilter, NULL, &SourceTexFilter,
     "Texture filtering: 0 off, 1 horizontal, 2 bilinear", SETTING_NOT_RECORDED, SETTING_BEFORE(POLY_TEX_FILTER_OFF)},
    {"PerspectiveTextures", NULL, "gfx_perspective", &ObjPerspectiveTextures, SETTING_OR_DEFAULT, FALSE, 0, 1, NULL, NULL,
     ApplyPerspectiveTextures, NULL,
     "Outdoor models' textures: 0 as in 1997, 1 in perspective, so they don't slide as the camera moves",
     SETTING_NOT_RECORDED, SETTING_BEFORE(FALSE)},
    {"PresentFilter", NULL, "gfx_presentfilter", &DisplayPresentFilter, SETTING_OR_DEFAULT, PLATFORM_FILTER_NEAREST,
     PLATFORM_FILTER_NEAREST, PLATFORM_FILTER_PIXELART, &StoredPresentFilter, ForcedPresentFilter, ApplyPresentFilter,
     &SourcePresentFilter, "Filter stretching the frame to the window: 0 nearest, 1 linear, 2 pixelart",
     SETTING_NOT_RECORDED, SETTING_BEFORE(PLATFORM_FILTER_NEAREST)},
    /* The exterior view (EXTFOV.H). Recorded: the original reads what is on
       screen, so the view decides game state at any height but 480. Added after
       the header carried every row, so a recording without it predates the
       setting and replays on the fixed focal. On by default: off, a frame
       taller than 480 lines shows more world than the original's view. */
    {"ExteriorFov", NULL, "gfx_fov", &ExteriorFov, SETTING_TRUTHY, 1, 0, 1, NULL, NULL, ExtFov_Changed, NULL,
     "Exterior view: 0 the fixed focal (a taller frame shows more world), 1 the 1997 vertical view",
     SETTING_RECORDED, SETTING_BEFORE(0), SETTING_ABSENT_BEFORE},
    /* The interior view (ISOVIEW.H). Recorded for the exterior view's reason:
       the classic camera recentres on where the hero is drawn. A recording
       without it predates the setting and replays at the 1997 pixel scale. At
       1 by default, as the exterior view is on. */
    {"InteriorView", NULL, "gfx_iso_view", &InteriorView, SETTING_OR_DEFAULT, 1, 0, 2, NULL, NULL, IsoView_Changed,
     NULL,
     "Interior view: 0 the 1997 pixel scale, 1 the 1997 view (the room grows with the height), 2 in whole steps",
     SETTING_RECORDED, SETTING_BEFORE(0), SETTING_ABSENT_BEFORE},
    /* The pictures shown with dialogue (IMAGE_LOAD.H, #429), apart from the movies'
       FullScreen above, which is the 1997 game's. Recorded: the text wraps to the
       picture, so its size decides how many pages a recording's keys turn. A
       recording without it predates the setting and replays at the pictures' own
       size. */
    {"PictureSize", NULL, "gfx_picture_size", &PictureSize, SETTING_OR_DEFAULT, 1, 0, 1, NULL, NULL, NULL, NULL,
     "Size of the pictures shown with dialogue: 0 original size (640x480, centred), 1 fit to screen",
     SETTING_RECORDED, SETTING_BEFORE(0), SETTING_ABSENT_BEFORE},
    /* How large the dialogue is drawn (UI_CANVAS.H). Recorded: larger letters
       are fewer to a page, so it decides how many pages a recording's keys turn.
       A recording without it predates the setting and replays unscaled. */
    {"UiScale", NULL, "gfx_ui_scale", &UiScale, SETTING_OR_DEFAULT, 1, 0, 1, NULL, NULL, NULL, NULL,
     "Size of the game's text, menus and Holomap: 0 original size, 1 grows with the screen",
     SETTING_RECORDED, SETTING_BEFORE(0), SETTING_ABSENT_BEFORE},
    /* The port's own clock, part of the core: 0, the 1997 per-frame clock,
       breaks the game at high refresh rates, so it has no value from before. */
    {"FixedTimestep", NULL, NULL, &FixedTimestep, SETTING_OR_DEFAULT, 16, 0, 100,
     &StoredFixedTimestep, ForcedFixedTimestep, NULL, &SourceFixedTimestep, NULL, SETTING_NOT_RECORDED,
     SETTING_BEFORE_NONE},
    /* Which menu the game shows (GAMEMENU.H). No preset sets it: switching menus changes no
       other value. Recorded: the same keys land on other rows, so a recording from before
       the new menu replays in the original one. */
    {"MenuSystem", NULL, "menu_system", &MenuSystemChoice, SETTING_OR_DEFAULT, MENU_SYSTEM_LBA2CC,
     MENU_SYSTEM_ORIGINAL, MENU_SYSTEM_LBA2CC, NULL, NULL, NULL, NULL,
     "Which menu the game shows, 0 original (the 1997 one), 1 lba2cc (the new one)", SETTING_RECORDED,
     SETTING_BEFORE(MENU_SYSTEM_ORIGINAL), SETTING_ABSENT_BEFORE},
    {"MenuBackground", NULL, "menu_background", &MenuBackground, SETTING_OR_DEFAULT, MENU_BACKGROUND_TWINSUN,
     MENU_BACKGROUND_PICTURE, MENU_BACKGROUND_OFF, NULL, NULL, NULL, NULL,
     "Behind the new menu when no game is: 0 the 1997 picture, 1 blue, 2 Twinsun turning, 3 black", SETTING_NOT_RECORDED, SETTING_BEFORE(MENU_BACKGROUND_PICTURE)},
    {"MenuFont", NULL, "menu_font", &MenuFont, SETTING_OR_DEFAULT, MENU_FONT_ZILLA,
     MENU_FONT_GAME, MENU_FONT_ZILLA, NULL, NULL, NULL, NULL,
     "The new menu's font: 0 the game's, 1 Zilla Slab Bold", SETTING_NOT_RECORDED, SETTING_BEFORE(MENU_FONT_GAME)},
    /* The new menu's two questions the 1997 menu did not ask (GAMEMENU.H). Recorded: with
       them, the same keys do something else. */
    {"AskBeforeOverwriting", NULL, "menu_ask_overwrite", &MenuAskOverwrite, SETTING_TRUTHY, 1, 0, 1, NULL, NULL, NULL,
     NULL, "The new menu asks before a save or an unsaved game is lost: 0 no, as in 1997, 1 yes",
     SETTING_RECORDED, SETTING_BEFORE(0)},
};
#define BOOT_SETTING_COUNT ((S32)(sizeof(BootSettings) / sizeof(BootSettings[0])))

/* The mouse's camera and menu preferences. Read by the manual camera path in
 * EXTFUNC.CPP, which has no module of its own to own them yet.
 *
 * The console clamps to the same ranges the cfg does. Two of them are
 * load-bearing: cam_mouse_div divides the pointer's motion, and at 100 or
 * above cam_glide's tail never decays. */
static const T_SETTING MouseSettings[] = {
    /* The 1997 menus took no pointer, but this only adds a way to drive them (a
       finger on a touch screen); none of the game's behaviour goes with it. */
    {"MenuMouse", NULL, "menu_mouse", &FlagMenuMouse, SETTING_TRUTHY, TRUE, 0, 1, NULL, NULL, MenuMouse_Changed, NULL,
     "The mouse and touch in the menus: 0 keyboard and pad only, 1 on", SETTING_RECORDED, SETTING_BEFORE_NONE},
    /* Not recorded: it changes where the cursor may go, not what the game does with it. Part
       of the core, as the window is: the 1997 game had no window to keep the cursor in, so it
       has no value from before. */
    {"MouseConfine", NULL, "mouse_confine", &MouseConfine, SETTING_CLAMP, MOUSE_CONFINE_DEFAULT, MOUSE_CONFINE_NEVER,
     MOUSE_CONFINE_ALWAYS, NULL, NULL, NULL, NULL, "Keep the cursor in the window: 0 never, 1 fullscreen, 2 always",
     SETTING_NOT_RECORDED, SETTING_BEFORE_NONE},
    {"MouseCamera", NULL, "cam_mouse", &FlagMouseCamera, SETTING_TRUTHY, TRUE, 0, 1, NULL, NULL, NULL, NULL,
     "Mouse camera enable", SETTING_RECORDED, SETTING_BEFORE_NONE},
    {"MouseCameraDrag", NULL, "cam_mouse_drag", &FlagMouseCameraDrag, SETTING_TRUTHY, TRUE, 0, 1,
     NULL, NULL, NULL, NULL, "Mouse camera: 1=right-drag, 0=free orbit", SETTING_RECORDED, SETTING_BEFORE_NONE},
    {"MouseSensitivityX", NULL, "cam_mouse_x", &MouseCameraSensX, SETTING_CLAMP, MOUSE_CAM_SENS_DEFAULT, 1, 10,
     NULL, NULL, NULL, NULL, "Mouse orbit sensitivity (1-10)", SETTING_RECORDED, SETTING_BEFORE_NONE},
    {"MouseSensitivityY", NULL, "cam_mouse_y", &MouseCameraSensY, SETTING_CLAMP, MOUSE_CAM_SENS_DEFAULT, 1, 10,
     NULL, NULL, NULL, NULL, "Mouse elevation sensitivity (1-10)", SETTING_RECORDED, SETTING_BEFORE_NONE},
    {"MouseInvertX", NULL, "cam_mouse_invert_x", &MouseCameraInvertX, SETTING_TRUTHY, FALSE, 0, 1,
     NULL, NULL, NULL, NULL, "Invert mouse orbit", SETTING_RECORDED, SETTING_BEFORE(0), SETTING_ABSENT_BEFORE},
    {"MouseInvertY", NULL, "cam_mouse_invert", &MouseCameraInvertY, SETTING_TRUTHY, FALSE, 0, 1,
     NULL, NULL, NULL, NULL, "Invert mouse elevation", SETTING_RECORDED, SETTING_BEFORE_NONE},
    {"MouseCameraDivisor", NULL, "cam_mouse_div", &MouseCameraDivisor, SETTING_CLAMP, MOUSE_CAM_DIVISOR_DEFAULT, 1, 16,
     NULL, NULL, NULL, NULL, "Mouse pixel-to-angle divisor (1-16, lower = faster)", SETTING_RECORDED, SETTING_BEFORE_NONE},
    {"ManualCameraSmoothing", NULL, "cam_smooth", &ManualCameraSmoothing, SETTING_CLAMP, MOUSE_CAM_SMOOTHING_DEFAULT,
     1, 16, NULL, NULL, NULL, NULL, "Manual orbit lerp divisor (1 = snap, higher = laggier)", SETTING_RECORDED, SETTING_BEFORE_NONE},
    {"FollowCamOrbitGlide", NULL, "cam_glide", &FollowCamOrbitGlide, SETTING_CLAMP, FOLLOW_CAM_ORBIT_GLIDE_DEFAULT, 0,
     FOLLOW_CAM_ORBIT_GLIDE_MAX, NULL, NULL, NULL, NULL,
     "Stick orbit follow-through: % of orbit speed kept per frame after release (0 = stop dead)", SETTING_RECORDED, SETTING_BEFORE_NONE},
};
#define MOUSE_SETTING_COUNT ((S32)(sizeof(MouseSettings) / sizeof(MouseSettings[0])))

/* The right stick's camera preferences and the stick deadzone. The pad's
 * bindings stay with INPUT.CPP, which writes them straight after these. The
 * deadzone's ceiling is load-bearing too: JOYSTICK.CPP narrows it to S16. */
static const T_SETTING GamepadSettings[] = {
    {"GamepadDeadzone", NULL, "pad_deadzone", &JoystickDeadzone, SETTING_CLAMP, LBA2_GAMEPAD_DEADZONE_DEFAULT, 0, 32767,
     NULL, NULL, NULL, NULL, "Gamepad stick deadzone (SDL units 0-32767)", SETTING_RECORDED, SETTING_BEFORE_NONE},
    {"GamepadCameraAnalog", NULL, "cam_stick_analog", &GamepadCameraAnalog, SETTING_TRUTHY, TRUE, 0, 1,
     NULL, NULL, NULL, NULL, "Analog right-stick camera in Auto cam", SETTING_RECORDED, SETTING_BEFORE_NONE},
    {"GamepadCameraSensX", NULL, "cam_stick_x", &GamepadCameraSensX, SETTING_CLAMP, GAMEPAD_CAM_SENS_DEFAULT, 1, 10,
     NULL, NULL, NULL, NULL, "Right-stick orbit sensitivity (1-10)", SETTING_RECORDED, SETTING_BEFORE_NONE},
    {"GamepadCameraSensY", NULL, "cam_stick_y", &GamepadCameraSensY, SETTING_CLAMP, GAMEPAD_CAM_SENS_DEFAULT, 1, 10,
     NULL, NULL, NULL, NULL, "Right-stick elevation sensitivity (1-10)", SETTING_RECORDED, SETTING_BEFORE_NONE},
    {"GamepadCameraInvertX", NULL, "cam_stick_invert_x", &GamepadCameraInvertX, SETTING_TRUTHY, FALSE, 0, 1,
     NULL, NULL, NULL, NULL, "Invert right-stick orbit", SETTING_RECORDED, SETTING_BEFORE(0), SETTING_ABSENT_BEFORE},
    {"GamepadCameraInvertY", NULL, "cam_stick_invert", &GamepadCameraInvertY, SETTING_TRUTHY, FALSE, 0, 1,
     NULL, NULL, NULL, NULL, "Invert right-stick elevation", SETTING_RECORDED, SETTING_BEFORE_NONE},
    {"GamepadCamMaxBeta", NULL, "cam_stick_max_x", &GamepadCamMaxBeta, SETTING_CLAMP, GAMEPAD_CAM_BETA_MAX_DEFAULT,
     1, 200, NULL, NULL, NULL, NULL, "Right-stick orbit speed ceiling (units/frame at sens 10)", SETTING_RECORDED, SETTING_BEFORE_NONE},
    {"GamepadCamMaxAlpha", NULL, "cam_stick_max_y", &GamepadCamMaxAlpha, SETTING_CLAMP, GAMEPAD_CAM_ALPHA_MAX_DEFAULT,
     1, 100, NULL, NULL, NULL, NULL, "Right-stick elevation speed ceiling (units/frame at sens 10)", SETTING_RECORDED, SETTING_BEFORE_NONE},
};
#define GAMEPAD_SETTING_COUNT ((S32)(sizeof(GamepadSettings) / sizeof(GamepadSettings[0])))

/* Every settings table, for whatever has to walk all of them: the recording
 * header today. This file already reads and writes each one, so it is the place
 * that knows the whole set. Returns NULL past the last table. */
const T_SETTING *ConfigFile_SettingTable(S32 i, S32 *count) {
    switch (i) {
    case 0:
        *count = BOOT_SETTING_COUNT;
        return BootSettings;
    case 1:
        *count = MOUSE_SETTING_COUNT;
        return MouseSettings;
    case 2:
        *count = GAMEPAD_SETTING_COUNT;
        return GamepadSettings;
    case 3:
        return FollowCam_Settings(count);
    case 4:
        return Audio_Settings(count);
    case 5:
        return RetailFix_Settings(count);
    case 6:
        return SceneKeep_Settings(count);
    case 7:
        return ExploitFix_Settings(count);
    default:
        *count = 0;
        return NULL;
    }
}

void ConfigFile_RegisterCvars(void) {
    Settings_RegisterCvars(BootSettings, BOOT_SETTING_COUNT);
    Settings_RegisterCvars(MouseSettings, MOUSE_SETTING_COUNT);
    Settings_RegisterCvars(GamepadSettings, GAMEPAD_SETTING_COUNT);
}

const T_SETTING *ConfigFile_Setting(const char *key) {
    S32 i;

    for (i = 0; i < BOOT_SETTING_COUNT; i++) {
        if (BootSettings[i].key != NULL AND !strcmp(BootSettings[i].key, key))
            return &BootSettings[i];
    }
    return NULL;
}

void ConfigFile_MarkVSyncSetThisRun(void) {
    Settings_MarkSetThisRun(&SourceVSync);
}

void ConfigFile_MarkFixedTimestepSetThisRun(void) {
    Settings_MarkSetThisRun(&SourceFixedTimestep);
}

void ConfigFile_MarkRendererSetThisRun(void) {
    Settings_MarkSetThisRun(&SourceRenderer);
}

/* The keys no table declares, one string each. A write leaves one out by the
   tables' rule (Settings_WriteConfig): the game data's config gave it, it still
   says the same, and the player's own file does not name it. */
enum {
    HAND_LANGUAGE,
#ifdef CDROM
    HAND_LANGUAGE_CD,
#endif
    HAND_LAST_SAVE,
    HAND_CONSOLE_KEY,
    HAND_DISPLAY_TEXT,
    HAND_KEY_COUNT
};

static const char *const HandKeys[HAND_KEY_COUNT] = {
    "Language",
#ifdef CDROM
    "LanguageCD",
#endif
    "LastSave",
    "ConsoleToggleKey",
    "FlagDisplayText",
};

/* What the game data's config gave each, as a write would put it. */
static S32 HandKeyInherited[HAND_KEY_COUNT];
static char HandKeyGiven[HAND_KEY_COUNT][256]; /* DEFFILE.CPP reads no longer a value */

/* What a write puts for the key now. */
static const char *HandKeyValue(S32 k) {
    switch (k) {
    case HAND_LANGUAGE:
        return GetLanguageName(Settings_ValueToPersist(Language, StoredLanguage, ForcedLanguage()));
#ifdef CDROM
    case HAND_LANGUAGE_CD:
        return VoiceLanguageConfigName();
#endif
    case HAND_LAST_SAVE:
        return PlayerName;
    case HAND_CONSOLE_KEY: {
        static char key[48];
        KeyNames_FormatValue(key, sizeof(key), (U32)Console_GetToggleScancode());
        return key;
    }
    default: /* HAND_DISPLAY_TEXT */
        return FlagDisplayText ? "ON" : "OFF";
    }
}

/* With the player's file and the game data's both open, as boot reads them. */
static void NoteHandKeys(void) {
    for (S32 k = 0; k < HAND_KEY_COUNT; k++) {
        HandKeyInherited[k] = (DefFileBufferKeyOrigin(HandKeys[k]) == DEFFILE_ORIGIN_LAYER);
        snprintf(HandKeyGiven[k], sizeof(HandKeyGiven[k]), "%s", HandKeyValue(k));
    }
}

static void WriteHandKey(S32 k) {
    const char *value = HandKeyValue(k);
    if (HandKeyInherited[k] AND !strcmp(ConfigOverlay_Lasting(HandKeys[k], value), HandKeyGiven[k])
            AND DefFileBufferKeyOrigin(HandKeys[k]) == DEFFILE_ORIGIN_ABSENT) {
        ConfigOverlay_LeaveOut(HandKeys[k], value);
        return;
    }
    DefFileBufferWriteString(HandKeys[k], value);
}

void ReadConfigFile(void) {
    const char *ptr;

    ReadInputConfig(); // Lit Config Clavier dans LBA2.CFG
    Settings_ReadConfig(GamepadSettings, GAMEPAD_SETTING_COUNT);
    ReadGamepadConfig();  // Lit Config Gamepad dans LBA2.CFG
    ReadVolumeSettings(); // Lit Volumes dans LBA2.CFG

    Version_US = DefFileBufferReadValue("Version_US");
    NumVersion = (U8)DefFileBufferReadValue("CompressSave");

    if (NumVersion)
        NumVersion = SAVE_COMPRESS;

    NumVersion |= NUM_VERSION;

    // LastSave
    ptr = DefFileBufferReadString("LastSave");
    if (ptr AND strcmp(ptr, ""))
        strcpy(PlayerName, ptr);

    Settings_ReadConfig(BootSettings, BOOT_SETTING_COUNT);

    /* The settings above are values; these are the side effects taking them. */
    SetWindowFullscreen(DisplayFullScreen != FALSE);

    /* InitAdeline started the renderer already. The row says the one that runs; what
       lba2.cfg asked for is in its stored column. */
    BootRenderer = (S32)GpuRenderer_ActiveBackend();
    DisplayRenderer = BootRenderer;

    /* An explicit request for this run beats the stored preference, the same
       precedence the resolution and the language use. */
    EnvTexFilter = -1;
    {
        const char *env = getenv("LBA2_TEXFILTER");
        if (env != NULL) {
            const S32 v = (S32)atoi(env);
            if (v >= POLY_TEX_FILTER_OFF && v <= POLY_TEX_FILTER_BILINEAR) {
                PolyTexFilter = v;
                EnvTexFilter = v;
            }
        }
    }

    EnvPresentFilter = -1;
    {
        const char *env = getenv("LBA2_PRESENT_FILTER");
        if (env != NULL) {
            const S32 mode = ParsePresentFilter(env);
            if (mode >= 0) {
                DisplayPresentFilter = mode;
                EnvPresentFilter = mode;
            } else {
                Log_Warn("LBA2_PRESENT_FILTER=%s is not a present filter; expected nearest, linear or pixelart.", env);
            }
        }
    }

    if (Control_HasVSync())
        DisplayVSync = (S32)Control_GetVSync();

    /* Renderer exists by now (SetWindowFullscreen above operates on the same
       window/renderer pair), so this applies the saved choice immediately.
       Unlike fullscreen there's no visible boot-flash to avoid, so no early
       Res_LoadBoot* pre-read is needed. */
    Window_SetVSync(DisplayVSync);
    ApplyPresentFilter(DisplayPresentFilter);

    /* Console toggle key, by scancode or by name; 0 falls back to F12 in the console module. */
    Console_SetToggleScancode((int)ReadConfigKey("ConsoleToggleKey", K_F12, PLATFORM_SCANCODE_COUNT));

    ptr = DefFileBufferReadStringDefault("FlagDisplayText", "ON");

    if (ptr AND !strcasecmp(ptr, "OFF"))
        FlagDisplayText = 0;
    else
        FlagDisplayText = 1; // default

    // version distributeur
    /* Read so that absent and an explicit 0 stay distinguishable. They mean the
       same to every consumer, and different things to a reader: a store build
       ships no key at all, which is ordinary, while a written 0 is somebody
       choosing no publisher. */
    {
        S32 declaredVersion = UNKNOWN_VERSION;
        const bool declared = (DefFileBufferReadValue2("Version", &declaredVersion) != 0);
        Distrib_SetDeclared(declared);

        /* What the assets say, independently of what anyone wrote down. One
           FileSize, and no read: it goes through OpenRead, so a bank inside a
           mounted disc image is sized from its directory record exactly as a
           loose file is sized with lseek. */
        char ressPath[ADELINE_MAX_PATH];
        GetResPath(ressPath, ADELINE_MAX_PATH, RESS_HQR_NAME);
        Distrib_SetMaster(Distrib_MasterFromRessSize(FileSize(ressPath)));

        bool showSplash = false;
        Distrib_Resolve(declared, declaredVersion, Distrib_GetMaster(), &DistribVersion,
                        &showSplash);

        /* Last say to whoever wrote a config, in either direction: an install
           can suppress the splash its own declaration implies, and a player can
           ask for one their install never declared. Read only, never written,
           so the default keeps deriving from whether a release was declared
           rather than freezing one install's answer into a profile that may be
           pointed at another tomorrow. */
        S32 splashChoice;
        if (DefFileBufferReadValue2("ShowDistribLogo", &splashChoice)) {
            showSplash = (splashChoice != 0);
        }
        Distrib_SetShowSplash(showSplash);
    }

    Settings_ReadConfig(MouseSettings, MOUSE_SETTING_COUNT);
    FollowCam_ReadConfig();
    RetailFix_ReadConfig();
    SceneKeep_ReadConfig();
    ExploitFix_ReadConfig();

    NoteHandKeys();
}

/*──────────────────────────────────────────────────────────────────────────*/
/* The config a run reads from is the file it owns with the one beside the game
   data stacked underneath. Writes refuse while that layer is attached, because
   rewriting a layered buffer would fold the install's keys into the player's
   file, where they would outlive the install they came from.

   So a write is three steps, not one: detach by re-reading the owned file
   alone, write, then stack the game data's config back. Anything persisting a
   setting goes through OpenOwnedConfig / ConfigFile_StackDataConfig or through
   WriteConfigValue below; reaching for DefFileBufferWrite* directly gets a
   refusal, and callers that do not check for one report success while storing
   nothing. */
#define OWNED_CONFIG_SIZE (640 * 480 + RECOVER_AREA)

/* NULL: ScreenAux, as the 1997 game did; set only by WriteConfigFileAside. */
static void *OwnedConfigBuffer = NULL;

static void OpenOwnedConfig(void) {
    DefFileBufferInit(PathConfigFile, OwnedConfigBuffer ? OwnedConfigBuffer : (void *)ScreenAux, OWNED_CONFIG_SIZE);
}

void ConfigFile_StackDataConfig(void) {
    char dataCfg[ADELINE_MAX_PATH];
    GetDefaultCfgPath(dataCfg, ADELINE_MAX_PATH, CFG_NAME);
    DefFileBufferAppendFile(dataCfg);
}

S32 WriteConfigValue(const char *ident, S32 value) {
    OpenOwnedConfig();
    const S32 ok = DefFileBufferWriteValue(ident, value);
    ConfigFile_StackDataConfig();
    return ok;
}

/* The owned file alone, left open on its own: the first two of the three
   steps. `batch` 0 is for a capture (CONFIG_OVERLAY.H), whose writes the filter
   drops, so there is nothing to commit and no temp file to make. */
static void WriteOwnedConfigBody(S32 batch) {
    OpenOwnedConfig();

    // Batch the whole save into one fsync + atomic rename. Without this, each of
    // the ~30 writes below would fsync + rename on its own, which is noticeably
    // slow on a settings change. If a batch can't start, the writes fall back to
    // the per-call atomic path and still persist correctly.
    S32 batched = batch ? DefFileBufferBeginBatch() : FALSE;

    WriteInputConfig(); // Sauve Config Clavier dans LBA2.CFG
    Settings_WriteConfig(GamepadSettings, GAMEPAD_SETTING_COUNT);
    WriteGamepadConfig();  // Sauve Config Gamepad dans LBA2.CFG
    WriteVolumeSettings(); // Sauve volumes dans LBA2.CFG

    WriteHandKey(HAND_LANGUAGE);
#ifdef CDROM
    WriteHandKey(HAND_LANGUAGE_CD);
#endif

    WriteHandKey(HAND_LAST_SAVE);

    Settings_WriteConfig(BootSettings, BOOT_SETTING_COUNT);
    WriteHandKey(HAND_CONSOLE_KEY);
    /* Render resolution. Read at boot by Res_LoadBootDimensions (CLI > cfg >
       auto-detect > compile-time default), but only two of those four are a
       preference to keep: the cfg's own value, and a resolution the player
       picked during the run. The other two are left out, so an auto-detected
       size re-derives from the display each launch instead of freezing into the
       cfg, and a --resolution run leaves whatever the config already held. */
    if (Res_ResolutionShouldPersist()) {
        DefFileBufferWriteValue("ResolutionX", (S32)ModeDesiredX);
        DefFileBufferWriteValue("ResolutionY", (S32)ModeDesiredY);
    }

    WriteHandKey(HAND_DISPLAY_TEXT);

    Settings_WriteConfig(MouseSettings, MOUSE_SETTING_COUNT);
    FollowCam_WriteConfig();
    RetailFix_WriteConfig();
    SceneKeep_WriteConfig();
    ExploitFix_WriteConfig();

    if (batched) {
        DefFileBufferEndBatch();
    }
}

static void WriteOwnedConfig(void) {
    WriteOwnedConfigBody(TRUE);
}

/* What a full write would put in the file, recorded and not written. In a buffer of
   its own and with the reader's state put back, as WriteConfigFileAside does:
   ScreenAux may hold the scene's background, and this runs around every command of
   autoexec.cfg. Returns FALSE when there was no memory for it. */
static S32 CaptureConfig(S32 which) {
    void *buffer = malloc(OWNED_CONFIG_SIZE);
    void *was = OwnedConfigBuffer;
    T_DEFFILE_STATE saved;

    if (!buffer)
        return FALSE;
    DefFileBufferSaveState(&saved);
    OwnedConfigBuffer = buffer;
    ConfigOverlay_CaptureBegin(which);
    WriteOwnedConfigBody(FALSE);
    ConfigOverlay_CaptureEnd();
    OwnedConfigBuffer = was;
    DefFileBufferRestoreState(&saved);
    free(buffer);
    return TRUE;
}

/* The run whose command is being folded, for the messages: autoexec.cfg, or a
   `runonly` typed or replayed. */
static char OverlayLabel[64] = "autoexec.cfg";

static void ReportOverlay(const char *key, const char *kept, const char *now) {
    if (now == NULL)
        Console_Print("%s: %s does not fit among the %d settings held back; lba2.cfg will save it", OverlayLabel,
                      key, CONFIG_OVERLAY_MAX_KEYS);
    else if (kept == NULL)
        Console_Print("%s: %s %s is for this run only; not saved to lba2.cfg", OverlayLabel, key, now);
    else
        Console_Print("%s: %s %s is for this run only; lba2.cfg keeps %s", OverlayLabel, key, now, kept);
}

/* Set between the two halves of a command from a run-only script: its writes are
   being dropped and its changes are not folded yet. */
static S32 OverlayLineOpen = FALSE;
static S32 OverlayLineCaptured = FALSE;
/* What overflows once (a key or value past the limits) overflows on every line
   after it, so it is said once a run. */
static S32 OverlayOverflowSaid = FALSE;

/* The rows that keep where their value came from, and what they said before the
   command. It sets values for the run and chooses none: a row it set to what the
   game data gives would otherwise pass for the player's choice of it. */
static T_SETTING_SOURCE *const TrackedSources[] = {&SourceTexFilter, &SourcePresentFilter, &SourceFixedTimestep,
                                                   &SourceVSync, &SourceRenderer};
#define TRACKED_SOURCE_COUNT (sizeof(TrackedSources) / sizeof(TrackedSources[0]))
static T_SETTING_SOURCE SourcesBefore[TRACKED_SOURCE_COUNT];

static void OverlayLineBegin(void) {
    for (U32 n = 0; n < TRACKED_SOURCE_COUNT; n++)
        SourcesBefore[n] = *TrackedSources[n];
    OverlayLineCaptured = CaptureConfig(0);
    ConfigOverlay_Suppress(1);
    OverlayLineOpen = TRUE;
}

static void OverlayLineEnd(void) {
    ConfigOverlay_Suppress(0);
    OverlayLineOpen = FALSE;
    for (U32 n = 0; n < TRACKED_SOURCE_COUNT; n++)
        *TrackedSources[n] = SourcesBefore[n];
    if (!OverlayLineCaptured OR !CaptureConfig(1)) {
        Console_Print("%s: no memory to hold its settings back; lba2.cfg may save them", OverlayLabel);
        return;
    }
    ConfigOverlay_Fold(ReportOverlay);
    if (ConfigOverlay_CaptureOverflowed() && !OverlayOverflowSaid) {
        OverlayOverflowSaid = TRUE;
        Console_Print("%s: lba2.cfg holds more than %d keys or one too long; a setting past them may be saved",
                      OverlayLabel, CONFIG_OVERLAY_MAX_CAPTURE);
    }
}

static void ScriptLineHook(int flags, int phase, const char *label) {
    if (!(flags & CONSOLE_SCRIPT_OVERLAY))
        return;
    if (phase == 0) {
        snprintf(OverlayLabel, sizeof OverlayLabel, "%s", label ? label : "runonly");
        OverlayLineBegin();
    } else if (OverlayLineOpen)
        OverlayLineEnd();
}

void ConfigFile_InstallScriptOverlay(void) {
    DefFileBufferSetWriteFilter(ConfigOverlay_Filter);
    Console_ScriptSetLineHook(ScriptLineHook);
}

/* A full write in the middle of such a command (`exit` ends the game from inside
   it; a menu it opened saves) would otherwise be dropped whole. Fold what the
   command changed so far, write with that held back, and open the command again. */
static void WriteOwnedConfigFolded(void) {
    const S32 open = OverlayLineOpen;
    if (open)
        OverlayLineEnd();
    WriteOwnedConfig();
    if (open)
        OverlayLineBegin();
}

/*──────────────────────────────────────────────────────────────────────────*/
static S32 KeptAsItIs = FALSE;

void ConfigFile_KeepAsItIs(void) {
    WriteConfigFileAside(); /* called with a menu up: the scene behind it is in ScreenAux */
    KeptAsItIs = TRUE;
}

void WriteConfigFile(void) {
    if (KeptAsItIs)
        return;
    WriteOwnedConfigFolded();
    /* Reads after this point see what the boot assembled, which matters because
       this is also called mid-run: the options menu and a resolution switch. */
    ConfigFile_StackDataConfig();
}

S32 WriteConfigFileAside(void) {
    if (KeptAsItIs)
        return FALSE;
    void *buffer = malloc(OWNED_CONFIG_SIZE);
    if (!buffer)
        return FALSE;
    /* Suspended in the middle of an autoexec command: as WriteOwnedConfigFolded. */
    const S32 open = OverlayLineOpen;
    if (open)
        OverlayLineEnd();
    T_DEFFILE_STATE saved;
    DefFileBufferSaveState(&saved);
    OwnedConfigBuffer = buffer;
    /* No restack: the state put back below is the one the boot assembled, so
       stacking the game data's config into this buffer would be thrown away. */
    WriteOwnedConfig();
    OwnedConfigBuffer = NULL;
    DefFileBufferRestoreState(&saved);
    free(buffer);
    if (open)
        OverlayLineBegin();
    return TRUE;
}
