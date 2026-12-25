// ──────────────────────────────────────────────────────────────────────────
// PNG Screenshot Support (using stb_image_write)
// ──────────────────────────────────────────────────────────────────────────
#ifndef SAVEPNG_H
#define SAVEPNG_H

#include <SYSTEM.H>

/* Both return TRUE when the whole picture is on disk, and log which it was. */
extern S32 SavePNG(char *filename, void *screen, S32 xres, S32 yres, void *ptrpalette);

/* Top-down 0x00RRGGBB pixels (no palette). Used for GPU-presented frames. */
extern S32 SavePNGRGB(char *filename, void *rgbPixels, S32 xres, S32 yres);

#endif // SAVEPNG_H
