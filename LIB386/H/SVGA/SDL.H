#pragma once

#include <SVGA/VIDEO.H>

#ifdef __cplusplus
extern "C" {
#endif

// GPU present seam. The GPU renderer (GpuRenderer_Init in LIB386/COMMON)
// registers itself here on init; the present path in SDL.CPP then hands the
// presented frame (Phys) to the renderer instead of the software streaming
// texture. indexed selects the pixel format: FALSE is 0xAARRGGBB staging,
// pitch = width * 4 (console / touch callbacks ran and may have drawn into
// it); TRUE is Phys's raw 8-bit palette indices, pitch = VideoSurfacePitch(),
// with the LUT lookup in the present shader — the CPU conversion is skipped on
// that path. The same frame can be presented again (a window resize).
// Both pointers stay NULL on the software path, which the ASM equivalence
// tests link without any GPU dependency.
typedef void (*GpuPresentFn)(const void *pixels, U32 pitch, U32 width,
                             U32 height, S32 filterLinear, S32 indexed);
typedef S32 (*GpuIsActiveFn)(void);
void SetGpuPresentHooks(GpuPresentFn present, GpuIsActiveFn isActive);

// While 2D UI is up over a copy of the scene (GpuRenderer_FlattenScene), the
// frame goes as ARGB: the hook returns that copy (width x height palette
// indices) and, in *match, where the scene has the copy's colour. A pixel
// still equal to the copy is see-through where *match is non-zero; every
// other one is opaque, index 0 as black. *logOnly set: the palette has changed
// since the copy, every pixel is opaque. NULL: no copy, the usual present.
typedef const U8 *(*GpuFlattenFn)(const U8 *palette, U32 width, U32 height, S32 *logOnly,
                                  const U8 **match);
void SetGpuFlattenHook(GpuFlattenFn fn);

// The cutscene bars: rows above top and from bottom on are bars, drawn with
// palette index 0. Under a GPU renderer index 0 is see-through, so there it is
// opaque black, as on software, instead of showing the scene behind. 0 and the
// frame's height: no bars.
void SetPresentLetterbox(S32 top, S32 bottom);

// TRUE while a GPU renderer owns the present path (either OpenGL or SDL3 GPU).
// The window layer asks this, not the GL backend's global, so both GPU
// backends get the same letterbox-aware mouse mapping and sys keeps no link
// dependency on a specific renderer.
S32 GpuPresentIsActive(void);

// The live palette as 0xAARRGGBB entries (all opaque), rebuilt on each call:
// the table GPU-drawn content resolves palette indices through, so it shows
// the colours the frame does.
const U32 *GL_GetPaletteLUT(void);

#ifdef __cplusplus
}
#endif
