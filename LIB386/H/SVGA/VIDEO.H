#pragma once

#include <SYSTEM/ADELINE_TYPES.H>
#include <SYSTEM/LIMITS.H>
#include <PLATFORM/PLATFORM.H>

// -----------------------------------------------------------------------------
#ifdef __cplusplus
extern "C" {
#endif

// --- Public state ------------------------------------------------------------
extern void *Phys;
extern U32 ModeResX;                          ///< X resolution for Phys
extern U32 ModeResY;                          ///< Y resolution for Phys
extern U32 TabOffPhysLine[ADELINE_MAX_Y_RES]; ///< Line offsets for Phys

// --- Initialization ----------------------------------------------------------
bool InitVideo();
void EndVideo();

// --- Interface ---------------------------------------------------------------
bool CreateVideoSurface(U32 resX, U32 resY);

/** Free the Phys buffer and palette without taking the platform video
 *  subsystem down — paired with CreateVideoSurface for the runtime resolution
 *  switcher (docs/RUNTIME_RESOLUTION.md). EndVideo() is still the lifetime
 *  teardown called from EndAdeline. */
void DestroyVideoSurface();

/** Resize the Phys buffer in place (free + re-malloc at newW * newH) and
 *  recompute TabOffPhysLine. Palette stays. Used by the runtime resolution
 *  switcher; pairs with WINDOW.H ResizeWindowSurface. Returns true on
 *  success. */
bool ResizeVideoSurface(U32 newW, U32 newH);
U32 VideoSurfacePitch();
void LockVideoSurface();
void UnlockVideoSurface();
void WaitVideoSync();
void SetVideoPalette(const U8 src[], S32 startIdx, S32 count);
void SetVideoPaletteCol(S32 colorIdx, U8 r, U8 g, U8 b);
void SetVideoPaletteSync(const U8 src[]);
void CopyVideoArea(void *dst, const void *src, const U32 tabOffDst[],
                   const T_BOX *area);

void HandleEventsVideo(const PlatformEvent *event);

/** Optional work for every present that needs no pixels (a control socket's
 *  poll, the mouse's capture). Called first, before the frame is read, on the
 *  software and GPU paths alike; it may switch the renderer or remake the
 *  window, and the frame then goes the new way. If it remakes the video
 *  surface (ResizeVideoSurface), that frame is not presented: the next one
 *  draws the new surface first. */
typedef void (*PresentServiceFn)(void);
void SetPresentServiceCallback(PresentServiceFn fn);

/** Optional overlay: called after Log→ARGB conversion, before present. pitch = row stride in bytes; palette_rgb = 256*3 bytes (R,G,B per entry). */
typedef void (*PrePresentFn)(U32 *frameBuffer, U32 pitch, U32 width, U32 height, const U8 *palette_rgb);
void SetPrePresentCallback(PrePresentFn fn);

/** Optional overlay rendered after the main pre-present callback. Used by the
 *  touch virtual gamepad overlay on Android so it draws on top of the console
 *  overlay. Same signature as PrePresentFn. */
void SetOverlayPrePresentCallback(PrePresentFn fn);

/** TRUE when this pre-present callback will read or write the ARGB frame
 *  buffer this frame (console open, PPM screenshot pending, touch overlay
 *  up). When every registered query returns FALSE and a GPU backend owns the
 *  present, PresentFrame skips the CPU Log→ARGB conversion, and the overlay
 *  callbacks with it, and hands the frame's palette indices straight to the
 *  renderer (R8 present). Unregistered queries count as FALSE there. On the
 *  software path the callbacks are skipped the same way, except that one
 *  registered without a query is called on every frame. */
typedef S32 (*PrePresentNeedsArgbFn)(void);
void SetPrePresentNeedsArgb(PrePresentNeedsArgbFn fn);
void SetOverlayPrePresentNeedsArgb(PrePresentNeedsArgbFn fn);

/** Optional timing taps around the present path (palette LUT scan + texture upload + GL submit + vsync wait).
    Both callbacks must be set together (or both NULL); called at most once per UnlockVideoSurface. */
typedef void (*PresentTimingFn)(void);
void SetPresentTimingCallbacks(PresentTimingFn begin, PresentTimingFn end);

// -----------------------------------------------------------------------------
#define Palette(Pal) SetVideoPalette(Pal, 0, 256)
#define PalOne(col, r, g, b) SetVideoPaletteCol(col, r, g, b)

// =============================================================================
#ifdef __cplusplus
}
#endif
