#pragma once

#include <SYSTEM/ADELINE_TYPES.H>
#include <PLATFORM/PLATFORM.H>

// -----------------------------------------------------------------------------
#ifdef __cplusplus
extern "C" {
#endif

// --- Public state ------------------------------------------------------------
extern bool AppActive; ///< Application running and in focus status
/** Called before exit() when the window is closed, if set. The game points it
 *  at GpuRenderer_Shutdown while a GPU renderer runs (see TheEnd). */
extern void (*Window_BeforeQuit)(void);

// --- Initialization ----------------------------------------------------------
bool InitWindow(const char *title);
void EndWindow();
bool IsWindowInitialized();

// --- Interface ---------------------------------------------------------------
/** Create the platform presentation surface at resX*resY. Fullscreen is
 *  requested at creation to avoid a windowed-then-flipped frame on boot. */
bool CreateWindowSurface(U32 resX, U32 resY, bool fullscreen);
void DestroyWindowSurface();

/** Resize the existing presentation surface in place, without
 *  destroying the host window itself. Used by the runtime resolution switcher
 *  (docs/RUNTIME_RESOLUTION.md / SOURCES/RES_SWITCH.CPP) so a switch keeps
 *  focus, multi-monitor placement, and (in fullscreen) the fullscreen state
 *  without a destroy/recreate round-trip. Returns true on success. */
/* Resize the framebuffer the window presents. `keepWindowSize` is for render
   sizes the player did not choose (an automatic per-scene downshift): the
   window is left exactly as it is, manual resizes included, and logical
   presentation scales the framebuffer into it either way. A player's own
   resolution choice passes false and moves the window with it. */
bool ResizeWindowSurface(U32 newW, U32 newH, bool keepWindowSize);

/** Query the current display's logical dimensions. Writes both outputs and
 *  returns true on success. Returns false if the backend hasn't initialised a
 *  window yet; *outW and *outH are untouched in that case. */
bool Window_GetDisplayDimensions(U32 *outW, U32 *outH);

/** Query the primary display's logical dimensions WITHOUT a window, for the
 *  boot path that needs the display size before CreateWindowSurface runs.
 *  Requires the platform video subsystem. Returns false (outputs untouched) when video
 *  isn't initialised, no display is reported, or the driver is the headless
 *  dummy/offscreen one, so resolution auto-detection never fires under the
 *  test harness. */
bool Window_GetPrimaryDisplayDimensions(U32 *outW, U32 *outH);
void WindowToSurfaceCoords(S32 windowX, S32 windowY, S32 *surfaceX, S32 *surfaceY);
void SetWindowFullscreen(bool fullscreen);
bool GetWindowFullscreen();
// Actual host window fullscreen state, not the
// cached request flag — for accurate reporting.
bool Window_IsFullscreen(void);

// Whether this platform has a meaningful windowed/fullscreen choice. True on
// desktop; false on always-fullscreen devices (Android phones/TVs), where a
// "Windowed" option is meaningless. Lets UI hide the fullscreen toggle without
// platform #ifdefs at the call site.
bool Window_SupportsWindowedMode(void);

// Whether this platform can refuse to create a window for a reason that passes.
// True on Android, where the window belongs to whatever is in front: with a
// permission screen up, SDL cannot fetch the native window at all, and the same
// call succeeds once the player comes back. False on desktop, where a window
// that cannot be created now will not create itself later either, so a boot
// failure there is final and immediate.
bool Window_CanLoseNativeWindow(void);

// Toggle renderer vsync at runtime. On (the default) paces presents to the display
// refresh; off lets the loop run flat-out. The control harness turns it off so a
// scripted run is not capped at ~60 fps -- presentation only, no effect on rendered
// pixels or simulation state.
void Window_SetVSync(int enabled);

// Choose how the frame is filtered when stretched to the window: one of
// PLATFORM_FILTER_*. Presentation only. False when this backend cannot do the
// mode asked for, in which case the one in use stays.
bool Window_SetPresentFilter(int mode);

// What the window carries: software frames, an OpenGL context, or a bare window
// for the host's own GPU renderer. Called before CreateWindowSurface it picks
// the surface the window is made with, so a GPU renderer chosen at boot gets its
// window at once. False, with the platform's error, when the host has no such
// surface; the window then carries a software surface.
bool Window_SetSurface(PlatformSurfaceKind kind);
PlatformSurfaceKind Window_Surface(void);
// The surface in pixels (a high-density display makes it larger than the window).
bool Window_DrawableSize(U32 *width, U32 *height);

// A GPU renderer's present pacing. Window_SetVSync hands it the choice, and a
// setter registered later gets the last one at once, so a choice made before
// the renderer existed (the config at boot) or a switch of renderer keeps it.
// NULL unregisters.
void Window_SetGpuVSyncHook(void (*setVSync)(S32 enabled));

// The GL renderer's context on an OpenGL surface (PLATFORM.H's gl group).
S32 Window_CreateGLContext(void);
S32 Window_GLMakeCurrent(void);
void Window_GL_SwapWindow(void);
void Window_DestroyGLContext(void);
void *Window_GLProcAddress(const char *name);
S32 Window_GLSetSwapInterval(S32 interval);

void SetWindowRelativeMouse(bool enable);
// Keep the cursor inside the window (lifted by the host while unfocused).
void SetWindowMouseGrab(bool enable);
void ManageWindow();
void HandleEventsWindow(const PlatformEvent *event);

// Pause audio while the window is not focused. The window layer feeds focus
// changes to AppFocusAudio_OnChange(); the audio/game layer registers what to
// pause (on focus lost) and resume (on focus gained). A once-per-cycle guard
// inside AppFocusAudio_OnChange ensures one pause and one resume per focus
// cycle, mirroring the original PauseMiles/ResumeMiles + `milespaused`. The
// policy lives in FOCUS_AUDIO.CPP (no SDL) so the guard is host-testable.
// Either hook may be NULL.
typedef void (*AppFocusAudioFn)(void);
void SetAppFocusAudioHooks(AppFocusAudioFn onFocusLost, AppFocusAudioFn onFocusGained);
void AppFocusAudio_OnChange(bool gainedFocus);

// =============================================================================
#ifdef __cplusplus
}
#endif
