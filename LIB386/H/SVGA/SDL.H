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
