#include <SYSTEM/WINDOW.H>

#include <PLATFORM/PLATFORM.H>
#include <assert.h>
#include <stdlib.h>

// -----------------------------------------------------------------------------
extern "C" {

// --- Public state ------------------------------------------------------------
bool AppActive = false;

// --- Initialization ----------------------------------------------------------
bool InitWindow(const char *title) { return g_platform.window.init(title); }
void EndWindow() { g_platform.window.shutdown(); }
bool IsWindowInitialized() { return g_platform.window.initialized(); }

// --- Interface ---------------------------------------------------------------
bool CreateWindowSurface(U32 resX, U32 resY, bool fullscreen) {
    return g_platform.window.create(resX, resY, fullscreen);
}
void DestroyWindowSurface() { g_platform.window.destroy(); }
bool ResizeWindowSurface(U32 width, U32 height, bool keepWindowSize) {
    return g_platform.window.resize(width, height, keepWindowSize);
}
bool Window_GetDisplayDimensions(U32 *width, U32 *height) {
    return g_platform.window.display_size(width, height);
}
bool Window_GetPrimaryDisplayDimensions(U32 *width, U32 *height) {
    return g_platform.window.primary_display_size(width, height);
}
void WindowToSurfaceCoords(S32 x, S32 y, S32 *sx, S32 *sy) {
    g_platform.window.surface_coords(x, y, sx, sy);
}
void SetWindowRelativeMouse(bool enabled) { g_platform.window.set_relative_mouse(enabled); }
void SetWindowMouseGrab(bool enabled) { g_platform.window.set_mouse_grab(enabled); }
void SetWindowFullscreen(bool fullscreen) { g_platform.window.set_fullscreen(fullscreen); }
bool GetWindowFullscreen() { return g_platform.window.get_fullscreen(); }
bool Window_IsFullscreen(void) { return g_platform.window.is_fullscreen(); }
bool Window_SupportsWindowedMode(void) { return g_platform.capabilities.windowed; }
bool Window_CanLoseNativeWindow(void) { return g_platform.capabilities.transient_window_loss; }
static void (*s_gpuVSync)(S32 enabled) = NULL;
static S32 s_vsyncWanted = 1;

void Window_SetGpuVSyncHook(void (*setVSync)(S32 enabled)) {
    s_gpuVSync = setVSync;
    if (s_gpuVSync != NULL)
        s_gpuVSync(s_vsyncWanted);
}

void Window_SetVSync(int enabled) {
    s_vsyncWanted = enabled ? 1 : 0;
    if (s_gpuVSync != NULL)
        s_gpuVSync(s_vsyncWanted);
    g_platform.window.set_vsync(enabled != 0);
}
bool Window_SetPresentFilter(int mode) { return g_platform.window.set_present_filter((PlatformPresentFilter)mode); }
bool Window_SetSurface(PlatformSurfaceKind kind) { return g_platform.window.set_surface(kind); }
PlatformSurfaceKind Window_Surface(void) { return g_platform.window.surface(); }
bool Window_DrawableSize(U32 *width, U32 *height) { return g_platform.window.drawable_size(width, height); }
S32 Window_CreateGLContext(void) { return g_platform.gl.create_context() ? TRUE : FALSE; }
S32 Window_GLMakeCurrent(void) { return g_platform.gl.make_current() ? TRUE : FALSE; }
void Window_GL_SwapWindow(void) { g_platform.gl.swap(); }
void Window_DestroyGLContext(void) { g_platform.gl.destroy_context(); }
void *Window_GLProcAddress(const char *name) { return g_platform.gl.proc_address(name); }
S32 Window_GLSetSwapInterval(S32 interval) { return g_platform.gl.set_swap_interval(interval) ? TRUE : FALSE; }
void ManageWindow() {}

void (*Window_BeforeQuit)(void) = NULL;

void HandleEventsWindow(const PlatformEvent *event) {
    assert(event != NULL);
    if (!IsWindowInitialized())
        return;
    switch (event->type) {
    case PLATFORM_EVENT_WINDOW_FOCUS_GAINED:
        AppActive = true;
        AppFocusAudio_OnChange(true);
        break;
    case PLATFORM_EVENT_WINDOW_FOCUS_LOST:
        AppActive = false;
        AppFocusAudio_OnChange(false);
        break;
    case PLATFORM_EVENT_QUIT:
        if (Window_BeforeQuit != NULL)
            Window_BeforeQuit();
        exit(0); // TODO: Implement graceful exit
        break;
    default:
        break;
    }
}

// =============================================================================
}
