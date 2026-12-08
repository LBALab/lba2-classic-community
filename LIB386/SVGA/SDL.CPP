#include <SVGA/VIDEO.H>

#include <SVGA/DIRTYBOX.H>
#include <SVGA/SCREEN.H>
#include <SYSTEM/LOG.H>
#include <SYSTEM/WINDOW.H>

#include <PLATFORM/PLATFORM.H>
#include <SVGA/SDL.H>
#include <assert.h>
#include <stdlib.h>
#include <string.h>

// -----------------------------------------------------------------------------
extern "C" {

#define PAL_MAX_COLORS 256

// --- Public state ------------------------------------------------------------
void *Phys;
U32 ModeResX;
U32 ModeResY;
U32 TabOffPhysLine[ADELINE_MAX_Y_RES];

// --- Private state -----------------------------------------------------------
static bool paletteInitialized = false;
static U8 paletteRgb[PAL_MAX_COLORS * 3];
S32 screenLockCount = 0;
bool frameDirty = false;
static PresentServiceFn s_presentService = NULL;
static PrePresentFn s_prePresent = NULL;
static PrePresentFn s_overlayPrePresent = NULL;
static PresentTimingFn s_presentBegin = NULL;
static PresentTimingFn s_presentEnd = NULL;
static PrePresentNeedsArgbFn s_prePresentNeedsArgb = NULL;
static PrePresentNeedsArgbFn s_overlayPrePresentNeedsArgb = NULL;

/* The GPU renderer's present seam, registered while a backend is live and NULL
   on the software path. Reached through pointers rather than called, so this
   library has no GPU dependency: the ASM equivalence tests link it without one. */
static GpuPresentFn s_gpuPresent = NULL;
static GpuIsActiveFn s_gpuIsActive = NULL;
static GpuFlattenFn s_gpuFlatten = NULL;
/* SetPresentLetterbox: rows outside [top, bottom) take index 0 opaque. */
static S32 s_barsTop = 0;
static S32 s_barsBottom = 0x7FFFFFFF;
/* The frame in ARGB, for a GPU present that an overlay has to draw on; kept
   between frames and remade when the frame's size changes. */
static U32 *s_gpuArgb = NULL;
static size_t s_gpuArgbPixels = 0;
static bool s_gpuArgbFailLogged = false;
/* Counts the surfaces ResizeVideoSurface has made, so a present can tell that
   the one it was handed has been replaced. */
static U32 s_surfaceGeneration = 0;
static U32 s_paletteArgb[PAL_MAX_COLORS];

static void PresentFrame();

// --- Initialization ----------------------------------------------------------
bool InitVideo() {
    if (!IsWindowInitialized()) {
        Log_Error("Unable to initialize Video subsystem.\n"
                  "\tWindow subsystem was not initialized beforehand.");
        return false;
    }
    return true;
}

void EndVideo() { DestroyVideoSurface(); }

void DestroyVideoSurface() {
    free(s_gpuArgb);
    s_gpuArgb = NULL;
    s_gpuArgbPixels = 0;
    if (Phys) {
        free(Phys);
        Phys = NULL;
    }
    paletteInitialized = false;
}

bool ResizeVideoSurface(U32 newW, U32 newH) {
    s_surfaceGeneration++;
    if (Phys)
        free(Phys);
    Phys = calloc((size_t)newW, (size_t)newH);
    if (Phys == NULL) {
        Log_Error("Unable to allocate video surface at %ux%u", newW, newH);
        return false;
    }
    ModeResX = newW;
    ModeResY = newH;
    S32 off = 0;
    for (S32 i = 0; i < ADELINE_MAX_Y_RES; i++) {
        TabOffPhysLine[i] = off;
        off += (S32)newW;
    }
    return true;
}

// --- Interface ---------------------------------------------------------------
bool CreateVideoSurface(U32 resX, U32 resY) {
    assert(!paletteInitialized);
    Phys = calloc((size_t)resX, (size_t)resY);
    if (Phys == NULL) {
        Log_Error("Unable to allocate video surface at %ux%u", resX, resY);
        return false;
    }
    memset(paletteRgb, 255, sizeof(paletteRgb));
    paletteInitialized = true;
    ModeResX = resX;
    ModeResY = resY;
    S32 off = 0;
    for (S32 i = 0; i < ADELINE_MAX_Y_RES; i++) {
        TabOffPhysLine[i] = off;
        off += VideoSurfacePitch();
    }
    return true;
}

U32 VideoSurfacePitch() { return ModeResX; }
void LockVideoSurface() { ++screenLockCount; }

void UnlockVideoSurface() {
    if (screenLockCount > 0)
        --screenLockCount;
    if (screenLockCount == 0 && frameDirty) {
        if (s_presentBegin)
            s_presentBegin();
        PresentFrame();
        if (s_presentEnd)
            s_presentEnd();
        frameDirty = false;
    }
}

void WaitVideoSync() {}

void SetVideoPalette(const U8 src[], S32 startIdx, S32 count) {
    assert(paletteInitialized);
    static U8 tmpColors[PAL_MAX_COLORS * 3];
    if (startIdx < 0)
        startIdx = 0;
    if (src == NULL || count < 0 || count > PAL_MAX_COLORS || startIdx > PAL_MAX_COLORS) {
        Log_Warn("Invalid palette update: start=%d count=%d", startIdx, count);
        return;
    }
    /* Keep the palette API's source ordering: count bounds the temporary
       table's fill, and the upload starts at its first entry. */
    for (S32 i = startIdx; i < count; ++i) {
        tmpColors[i * 3] = src[0];
        tmpColors[i * 3 + 1] = src[1];
        tmpColors[i * 3 + 2] = src[2];
        src += 3;
    }
    if (count > PAL_MAX_COLORS - startIdx) {
        Log_Warn("Invalid palette update: start=%d count=%d", startIdx, count);
        return;
    }
    memcpy(paletteRgb + startIdx * 3, tmpColors, (size_t)count * 3);
}

void SetVideoPaletteCol(S32 colorIdx, U8 r, U8 g, U8 b) {
    assert(paletteInitialized);
    if (colorIdx < 0 || colorIdx >= PAL_MAX_COLORS)
        return;
    paletteRgb[colorIdx * 3] = r;
    paletteRgb[colorIdx * 3 + 1] = g;
    paletteRgb[colorIdx * 3 + 2] = b;
}

void SetVideoPaletteSync(const U8 src[]) { SetVideoPalette(src, 0, PAL_MAX_COLORS); }

void CopyVideoArea(void *dst, const void *src, const U32 tabOffDst[], const T_BOX *area) {
    assert((src != Phys) && "Presentation surface as 'src' is not supported");
    assert((src != dst) && "Copy to same video memory is not supported");
    if (dst == Phys)
        frameDirty = true;
    U8 *dstMem = (U8 *)dst;
    const U8 *srcMem = (const U8 *)src;
    U32 srcPitch = dst == Phys ? ModeDesiredX : tabOffDst[1];
    for (int y = area->y0; y < area->y1; ++y) {
        U8 *dstRow = dstMem + tabOffDst[y] + area->x0;
        const U8 *srcRow = srcMem + (y * srcPitch) + area->x0;
        memcpy(dstRow, srcRow, area->x1 - area->x0);
    }
}

void SetPrePresentCallback(PrePresentFn fn) { s_prePresent = fn; }
void SetPresentServiceCallback(PresentServiceFn fn) { s_presentService = fn; }
void SetOverlayPrePresentCallback(PrePresentFn fn) { s_overlayPrePresent = fn; }
void SetPrePresentNeedsArgb(PrePresentNeedsArgbFn fn) { s_prePresentNeedsArgb = fn; }
void SetOverlayPrePresentNeedsArgb(PrePresentNeedsArgbFn fn) { s_overlayPrePresentNeedsArgb = fn; }

void SetGpuFlattenHook(GpuFlattenFn fn) { s_gpuFlatten = fn; }

void SetPresentLetterbox(S32 top, S32 bottom) {
    s_barsTop = top;
    s_barsBottom = bottom;
}

void SetGpuPresentHooks(GpuPresentFn present, GpuIsActiveFn isActive) {
    s_gpuPresent = present;
    s_gpuIsActive = isActive;
}

S32 GpuPresentIsActive(void) { return (s_gpuIsActive != NULL) ? s_gpuIsActive() : 0; }

/* The palette as 0xAARRGGBB, the table the GPU renderer resolves palette
   indices through, so GPU-drawn content shows the colours the frame does.
   Entry 0 is opaque here; the renderer makes it see-through where it composes
   the frame over its own picture. */
const U32 *GL_GetPaletteLUT(void) {
    for (S32 i = 0; i < PAL_MAX_COLORS; ++i) {
        s_paletteArgb[i] = 0xFF000000u | ((U32)paletteRgb[i * 3] << 16) | ((U32)paletteRgb[i * 3 + 1] << 8) |
                           (U32)paletteRgb[i * 3 + 2];
    }
    return s_paletteArgb;
}
void SetPresentTimingCallbacks(PresentTimingFn begin, PresentTimingFn end) {
    s_presentBegin = begin;
    s_presentEnd = end;
}

static void ApplyOverlays(U32 *pixels, U32 pitch, U32, U32, const U8 *palette) {
    if (s_prePresent)
        s_prePresent(pixels, pitch, ModeResX, ModeResY, palette);
    if (s_overlayPrePresent)
        s_overlayPrePresent(pixels, pitch, ModeResX, ModeResY, palette);
}

static bool GpuOwnsPresent(void) { return s_gpuPresent != NULL && s_gpuIsActive != NULL && s_gpuIsActive(); }

/* A GPU backend composes the frame over its own picture, palette index 0 the
   see-through one. Without an overlay that needs pixels to draw on, the indices
   go as they are and the renderer resolves the palette. With one, the frame is
   converted here with entry 0 transparent, drawn on, and handed over in ARGB;
   without memory for that, the overlays are left out of the frame instead. */
static void PresentFrameGpu(const U8 *palette) {
    S32 logOnly = FALSE;
    const U8 *match = NULL;
    const U8 *flat = s_gpuFlatten != NULL ? s_gpuFlatten(palette, ModeResX, ModeResY, &logOnly, &match) : NULL;
    const bool bars = s_barsTop > 0 || s_barsBottom < (S32)ModeResY;
    const bool needsArgb = flat != NULL || bars || (s_prePresentNeedsArgb != NULL && s_prePresentNeedsArgb()) ||
                           (s_overlayPrePresentNeedsArgb != NULL && s_overlayPrePresentNeedsArgb());
    const size_t pixels = (size_t)ModeResX * (size_t)ModeResY;
    if (needsArgb && s_gpuArgbPixels != pixels) {
        free(s_gpuArgb);
        s_gpuArgb = (U32 *)malloc(pixels * sizeof(U32));
        s_gpuArgbPixels = s_gpuArgb != NULL ? pixels : 0;
        if (s_gpuArgb == NULL && !s_gpuArgbFailLogged) {
            Log_Error("Unable to allocate the GPU present's ARGB frame at %ux%u", ModeResX, ModeResY);
            s_gpuArgbFailLogged = true;
        }
    }
    if (!needsArgb || s_gpuArgb == NULL) {
        s_gpuPresent(Phys, VideoSurfacePitch(), ModeResX, ModeResY, FALSE, TRUE);
        return;
    }
    U32 *argb = s_gpuArgb;
    U32 lut[PAL_MAX_COLORS];
    for (S32 i = 0; i < PAL_MAX_COLORS; ++i) {
        lut[i] = 0xFF000000u | ((U32)palette[i * 3] << 16) | ((U32)palette[i * 3 + 1] << 8) | (U32)palette[i * 3 + 2];
    }
    const U8 *src = (const U8 *)Phys;
    if (flat != NULL) {
        /* UI over a copy of the scene: the target shows where the copy is
           untouched and the scene has its colour, Log's colour elsewhere, its
           black opaque. */
        for (U32 y = 0; y < ModeResY; ++y) {
            const U8 *row = src + y * VideoSurfacePitch();
            const U8 *copy = flat + y * ModeResX;
            const U8 *see = match + y * ModeResX;
            U32 *dst = argb + y * ModeResX;
            for (U32 x = 0; x < ModeResX; ++x)
                dst[x] = (!logOnly && see[x] && row[x] == copy[x]) ? (lut[row[x]] & 0x00FFFFFFu) : lut[row[x]];
        }
    } else {
        const U32 black = lut[0];
        lut[0] &= 0x00FFFFFFu;
        for (U32 y = 0; y < ModeResY; ++y) {
            const U8 *row = src + y * VideoSurfacePitch();
            U32 *dst = argb + y * ModeResX;
            lut[0] = ((S32)y < s_barsTop || (S32)y >= s_barsBottom) ? black : (black & 0x00FFFFFFu);
            for (U32 x = 0; x < ModeResX; ++x)
                dst[x] = lut[row[x]];
        }
    }
    const U32 pitch = ModeResX * (U32)sizeof(U32);
    ApplyOverlays(argb, pitch, ModeResX, ModeResY, palette);
    /* Overlays only draw, but a renderer that went away meanwhile gets no frame. */
    if (GpuOwnsPresent())
        s_gpuPresent(argb, pitch, ModeResX, ModeResY, FALSE, FALSE);
}

static void PresentFrame() {
    assert(paletteInitialized);
    assert(Phys != NULL);
    /* First, before anything reads the frame or the present path: the service
       can run a command that switches the renderer or remakes the window, and
       this frame then goes the new way. */
    if (s_presentService) {
        const U32 surface = s_surfaceGeneration;
        s_presentService();
        /* The service can also remake the surface (a `resolution` command).
           The new one is blank until the next frame draws it, or missing if it
           could not be allocated: this frame has nothing left to show. */
        if (Phys == NULL || !paletteInitialized || s_surfaceGeneration != surface)
            return;
    }
    /* An overlay can change the palette. Its colour table must still describe
       the pixels already converted for this frame. */
    static U8 framePalette[PAL_MAX_COLORS * 3];
    memcpy(framePalette, paletteRgb, sizeof(framePalette));
    if (GpuOwnsPresent()) {
        PresentFrameGpu(framePalette);
        return;
    }
    /* Log can hold an offscreen destination while only a growing zoom
       rectangle is copied to Phys. Pixels outside that rectangle stay visible. */
    PlatformFrame frame = {
        (const U8 *)Phys, ModeResX, ModeResY, VideoSurfacePitch(), framePalette,
        (s_prePresent || s_overlayPrePresent) ? ApplyOverlays : NULL};
    g_platform.window.present(&frame);
}

void HandleEventsVideo(const PlatformEvent *event) {
    assert(event != NULL);
    if (event->type == PLATFORM_EVENT_WINDOW_FOCUS_GAINED && !AppActive) {
        BoxStaticAdd(0, 0, ModeDesiredX - 1, ModeDesiredY - 1);
        BoxCleanClip = TRUE;
    }
    /* A paused or menu screen does not present again until something moves,
       and a GPU surface keeps nothing to redraw from: the last frame goes
       again at the new size. The software surface's host does this itself.
       Not while a frame is being drawn; its own present follows. */
    if (event->type == PLATFORM_EVENT_WINDOW_RESIZED && screenLockCount == 0 && Phys != NULL &&
        paletteInitialized && GpuOwnsPresent()) {
        static U8 framePalette[PAL_MAX_COLORS * 3];
        memcpy(framePalette, paletteRgb, sizeof(framePalette));
        PresentFrameGpu(framePalette);
    }
}

// =============================================================================
}
