/*
 * Runtime renderer switching — orchestrator.  See RENDER_SWITCH.H + the GPU
 * renderer design doc at docs/RENDERER.md.
 */

#include "RENDER_SWITCH.H"
#include "CONFIG_FILE.H" /* ConfigFile_StackDataConfig */

#include <stdlib.h>
#include <string.h>

#include <GPU/GPURENDERER.H> /* GpuRenderer Init/Shutdown (via RENDER_SWITCH.H) */
#include <SYSTEM/DEFFILE.H>  /* DefFileBufferInit / ReadValueDefault / SaveState */
#include <SYSTEM/EXIT.H>     /* PathConfigFile (extern char[ADELINE_MAX_PATH]) */
#include <SYSTEM/LOG.H>
#include <SYSTEM/WINDOW.H> /* Window_SetSurface */
#include <GPU/RENDER_GL.H> /* RenderQuality (the GPU scale to replay) */
#include <SVGA/SCREEN.H>   /* ModeDesiredX/Y — the framebuffer the engine runs at */

/* The renderer the player chose (0 = software). Values match GpuRendererBackendId
   so the cfg row and the menu agree without a mapping table. */
S32 DisplayRenderer = GPU_RENDERER_BACKEND_NONE;

/* Scratch-buffer size for the transient, heap-free boot read of lba2.cfg below,
   mirroring RES_SWITCH.CPP's RES_BOOT_CFG_BUFSZ: a fully-populated valid cfg is
   ~6 KB, and a corrupt over-long line must not tip DefFileBufferInit into its
   "buffer too small" reject, which would silently drop the renderer choice. */
#define RENDER_BOOT_CFG_BUFSZ (64 * 1024)

/* The boot choice is a preference unless the LBA2_GPU_RENDERER env override says
   otherwise; the two have the same two acceptable values so the parse is shared.
   The env (like --resolution) is for one dev-gated run and is never persisted. */
GpuRendererBackendId Renderer_LoadBootChoice(void) {
    const char *env = getenv("LBA2_GPU_RENDERER");
    if (env != NULL && env[0] != 0) {
        if (strcmp(env, "opengl") == 0)
            return GPU_RENDERER_BACKEND_OPENGL;
        if (strcmp(env, "sdl3gpu") == 0)
            return GPU_RENDERER_BACKEND_SDL3GPU;
        Log_Warn("Renderer  ignoring unknown LBA2_GPU_RENDERER '%s'", env);
        return GPU_RENDERER_BACKEND_NONE;
    }

    /* Same transient, heap-free cfg read as Res_LoadBootDimensions /
       Res_LoadBootFullscreen: this must run before InitGraphics, which is before
       the engine heap and ScreenAux exist. The later ReadConfigFile ->
       Settings_ReadConfig pass reads the same key into DisplayRenderer; agreeing
       with it here keeps the run's choice and the player's stored preference the
       same value. With no file of the player's yet, the game data's answers. */
    if (PathConfigFile[0] != '\0') {
        static char tmpCfgBuf[RENDER_BOOT_CFG_BUFSZ];
        T_DEFFILE_STATE savedDef;
        DefFileBufferSaveState(&savedDef);
        if (DefFileBufferInit(PathConfigFile, tmpCfgBuf,
                              (S32)sizeof tmpCfgBuf)) {
            ConfigFile_StackDataConfig();
            const long v =
                DefFileBufferReadValueDefault("Renderer",
                                              GPU_RENDERER_BACKEND_NONE);
            if (v == (long)GPU_RENDERER_BACKEND_OPENGL ||
                v == (long)GPU_RENDERER_BACKEND_SDL3GPU) {
                DefFileBufferRestoreState(&savedDef);
                return (GpuRendererBackendId)v;
            }
        }
        DefFileBufferRestoreState(&savedDef);
    }

    return GPU_RENDERER_BACKEND_NONE;
}

S32 Renderer_LoadBootQuality(void) {
    S32 quality = 1;
    if (PathConfigFile[0] != '\0') {
        static char tmpCfgBuf[RENDER_BOOT_CFG_BUFSZ];
        T_DEFFILE_STATE savedDef;
        DefFileBufferSaveState(&savedDef);
        if (DefFileBufferInit(PathConfigFile, tmpCfgBuf,
                              (S32)sizeof tmpCfgBuf)) {
            ConfigFile_StackDataConfig();
            const long value = DefFileBufferReadValueDefault("RenderQuality", 1);
            if (value >= 1 && value <= 4) {
                quality = value == 3 ? 4 : (S32)value;
            }
        }
        DefFileBufferRestoreState(&savedDef);
    }
    return quality;
}

/* The surface a backend draws through. The three cannot share one window (the
   software present needs the host's own renderer, the GL backend a window made
   for OpenGL, and a GPU device refuses a window with either), so a change of
   surface remakes the window. */
static PlatformSurfaceKind Renderer_SurfaceFor(GpuRendererBackendId id) {
    switch (id) {
    case GPU_RENDERER_BACKEND_OPENGL:
        return PLATFORM_SURFACE_OPENGL;
    case GPU_RENDERER_BACKEND_SDL3GPU:
        return PLATFORM_SURFACE_GPU_DEVICE;
    default:
        return PLATFORM_SURFACE_SOFTWARE;
    }
}

void Renderer_PrepareBootSurface(GpuRendererBackendId id) {
    if (!Window_SetSurface(Renderer_SurfaceFor(id))) {
        Log_Warn("Renderer  no surface for '%s' on this host: %s", GpuRenderer_BackendName(id),
                 g_platform.system.get_error());
    }
}

/* Set by a switch, taken by the game loop. */
static S32 s_redrawOwed = FALSE;

S32 Renderer_TakeRedraw(void) {
    const S32 owed = s_redrawOwed;
    s_redrawOwed = FALSE;
    return owed;
}

void Renderer_OweRedraw(void) {
    s_redrawOwed = TRUE;
}

void Renderer_NoteFellBack(void) {
    DisplayRenderer = GPU_RENDERER_BACKEND_NONE;
    s_redrawOwed = TRUE;
}

S32 Renderer_ApplyChoice(GpuRendererBackendId id) {
    if (id < 0 || id >= GPU_RENDERER_BACKEND_COUNT) {
        return FALSE;
    }

    /* Already there, on its own kind of window: nothing to tear down. A backend
       that stopped on its own (no target at a new quality or size) is NONE
       while the window may still be the one it drew through, and the software
       present cannot draw there, so that case goes on to remake the window. */
    if (GpuRenderer_ActiveBackend() == id && Window_Surface() == Renderer_SurfaceFor(id)) {
        DisplayRenderer = (S32)id;
        return TRUE;
    }

    const U32 resX = (U32)ModeDesiredX;
    const U32 resY = (U32)ModeDesiredY;

    /* Drop the backend first so no context/device holds the window while it is
       rebuilt. Shutdown also detaches the present/fill seams, so a half-built
       switch never drives a frame. */
    GpuRenderer_Shutdown();
    /* However the switch ends, the scene on screen leaves with the backend that
       drew it: a GPU backend keeps no terrain for the next one, and the
       software buffers hold none a GPU backend drew. The game loop draws the
       next frame whole (Renderer_TakeRedraw); with the camera still, the
       actors would otherwise be redrawn over black until it moves. */
    s_redrawOwed = TRUE;
    if (!Window_SetSurface(Renderer_SurfaceFor(id))) {
        /* No window for the target: the platform put a software one back. */
        Log_Warn("Renderer  switching to backend %d failed: %s; using software", (int)id,
                 g_platform.system.get_error());
        DisplayRenderer = GPU_RENDERER_BACKEND_NONE;
        return FALSE;
    }

    if (id == GPU_RENDERER_BACKEND_NONE) {
        /* Software was the target: the SW window is already the whole present
           path. */
        DisplayRenderer = GPU_RENDERER_BACKEND_NONE;
        return TRUE;
    }

    if (GpuRenderer_Init(id, resX, resY)) {
        /* A fresh init starts at native scale (GpuRenderer_Init rebuilds the
           target at 1x); replay the stored RenderQuality so the Display menu's
           Quality tier holds across a runtime backend switch. The boot path
           applies its own value in INITADEL.C after Renderer_InitBootBackend. */
        GpuRenderer_SetRenderQuality((U32)RenderQuality);
        /* No target at that quality, nor at any lower one: the renderer has
           stopped and given the window back to software. */
        if (!GpuRenderer_IsActive()) {
            Log_Warn("Renderer  backend %d has no target at quality %d; using software", (int)id, (int)RenderQuality);
            DisplayRenderer = GPU_RENDERER_BACKEND_NONE;
            return FALSE;
        }
        DisplayRenderer = (S32)id;
        return TRUE;
    }

    /* The backend accepted the window but could not come up (no GL context, no
       usable SDL3 GPU device): revert to software, the same fallback a boot-time
       init failure uses. */
    Log_Warn("Renderer  backend %d failed to start; using software", (int)id);
    Window_SetSurface(PLATFORM_SURFACE_SOFTWARE);
    DisplayRenderer = GPU_RENDERER_BACKEND_NONE;
    return FALSE;
}

S32 Renderer_InitBootBackend(GpuRendererBackendId id, U32 resX, U32 resY) {
    if (id == GPU_RENDERER_BACKEND_NONE) {
        return TRUE;
    }
    /* Renderer_PrepareBootSurface had the window made with this backend's
       surface; a host without one made it software instead. */
    if (Window_Surface() != Renderer_SurfaceFor(id)) {
        Log_Warn("Renderer  requested '%s' has no surface here; using software", GpuRenderer_BackendName(id));
        return FALSE;
    }
    if (GpuRenderer_Init(id, resX, resY)) {
        DisplayRenderer = (S32)id;
        return TRUE;
    }
    Log_Warn("Renderer  requested '%s' unavailable; using software", GpuRenderer_BackendName(id));
    Window_SetSurface(PLATFORM_SURFACE_SOFTWARE);
    DisplayRenderer = GPU_RENDERER_BACKEND_NONE;
    return FALSE;
}
