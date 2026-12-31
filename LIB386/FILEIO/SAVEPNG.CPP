// ──────────────────────────────────────────────────────────────────────────
// PNG Screenshot Support (using stb_image_write)
// ──────────────────────────────────────────────────────────────────────────
#include <SYSTEM.H>
#include <SYSTEM/LOGPRINT.H>
#include <SVGA/SCREEN.H>
#include <FILEIO/SAVEPNG.H>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

// ──────────────────────────────────────────────────────────────────────────
/* stbi_write_png ignores what fwrite and fclose return, so a full disk leaves a
   piece of a picture and a success. */
static S32 write_png(const char *filename, const U8 *rgb, S32 xres, S32 yres) {
    int len = 0;
    S32 whole = FALSE;
    unsigned char *png = stbi_write_png_to_mem(rgb, xres * 3, xres, yres, 3, &len);

    if (png) {
        FILE *f = fopen(filename, "wb");
        if (f) {
            whole = fwrite(png, 1, (size_t)len, f) == (size_t)len;
            if (fclose(f) != 0)
                whole = FALSE;
        }
        STBIW_FREE(png);
    }
    if (whole)
        LogPrintf("Screenshot saved: %s\n", filename);
    else
        LogPrintf("Error: Failed to save screenshot to %s\n", filename);
    return whole;
}

S32 SavePNG(char *filename, void *screen, S32 xres, S32 yres, void *ptrpalette) {
    U8 *indexed = (U8 *)screen;
    U8 *palette = (U8 *)ptrpalette;
    U8 *rgb;
    S32 x, y;
    S32 idx;
    S32 result;

    rgb = (U8 *)Malloc(xres * yres * 3);
    if (!rgb) {
        LogPrintf("Error: Failed to allocate memory for screenshot\n");
        return FALSE;
    }

    for (y = 0; y < yres; y++) {
        for (x = 0; x < xres; x++) {
            idx = indexed[y * ModeDesiredX + x];
            rgb[(y * xres + x) * 3 + 0] = palette[idx * 3 + 0];
            rgb[(y * xres + x) * 3 + 1] = palette[idx * 3 + 1];
            rgb[(y * xres + x) * 3 + 2] = palette[idx * 3 + 2];
        }
    }

    result = write_png(filename, rgb, xres, yres);

    Free(rgb);
    return result;
}

S32 SavePNGRGB(char *filename, void *rgbPixels, S32 xres, S32 yres) {
    const U32 *src = (const U32 *)rgbPixels;
    U8 *rgb;
    S32 x, y;
    S32 result;

    if (!rgbPixels) {
        return FALSE;
    }
    rgb = (U8 *)Malloc(xres * yres * 3);
    if (!rgb) {
        LogPrintf("Error: Failed to allocate memory for screenshot\n");
        return FALSE;
    }
    for (y = 0; y < yres; y++) {
        for (x = 0; x < xres; x++) {
            U32 p = src[y * xres + x];
            rgb[(y * xres + x) * 3 + 0] = (U8)((p >> 16) & 0xFF);
            rgb[(y * xres + x) * 3 + 1] = (U8)((p >> 8) & 0xFF);
            rgb[(y * xres + x) * 3 + 2] = (U8)(p & 0xFF);
        }
    }
    result = write_png(filename, rgb, xres, yres);
    Free(rgb);
    return result;
}

// ──────────────────────────────────────────────────────────────────────────
