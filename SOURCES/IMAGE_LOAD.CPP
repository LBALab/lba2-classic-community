#include "IMAGE_LOAD.H"
#include "VIDEO_FIT.H" /* Video_ComputePictureRect: where a fitted picture goes */

#include <SVGA/SCREEN.H>
#include <SYSTEM/HQRLOAD.H>

#include <string.h>

U8 *ImageStaging = NULL;
S32 PictureSize = 1;

static void Image_CopyCenteredFromStaging(void *destVoid) {
    /* Treat staging as a tightly-packed 640x480 buffer; treat dest as a
       ModeDesiredX-stride buffer. Centre the 640x480 content in the
       (ModeDesiredX × ModeDesiredY) destination. At 640x480 the offsets are
       both zero and the loop degenerates to a simple memcpy with stride=640
       on both sides — byte-identical to a raw Load_HQR. */
    U8 *dest = (U8 *)destVoid;
    const S32 destStride = (S32)ModeDesiredX;
    const S32 xOffset = (destStride - IMAGE_AUTHORED_WIDTH) / 2;
    const S32 yOffset = ((S32)ModeDesiredY - IMAGE_AUTHORED_HEIGHT) / 2;
    const U8 *src = ImageStaging;
    for (S32 y = 0; y < IMAGE_AUTHORED_HEIGHT; y++) {
        memcpy(dest + (yOffset + y) * destStride + xOffset,
               src + y * IMAGE_AUTHORED_WIDTH,
               IMAGE_AUTHORED_WIDTH);
    }
}

static void Image_StretchFromStaging(void *destVoid) {
    /* Nearest-neighbour fill of (ModeDesiredX × ModeDesiredY) from the
       640x480 staging. Pixel-art friendly (matches the rest of the engine's
       blocky look) and stride-aware on both sides. At 640x480 every srcY/srcX
       equals y/x, so the result is byte-identical to a memcpy via stride=640. */
    U8 *dest = (U8 *)destVoid;
    const S32 destW = (S32)ModeDesiredX;
    const S32 destH = (S32)ModeDesiredY;
    const U8 *src = ImageStaging;
    for (S32 y = 0; y < destH; y++) {
        const S32 srcY = (y * IMAGE_AUTHORED_HEIGHT) / destH;
        const U8 *srcRow = src + srcY * IMAGE_AUTHORED_WIDTH;
        U8 *destRow = dest + y * destW;
        for (S32 x = 0; x < destW; x++) {
            const S32 srcX = (x * IMAGE_AUTHORED_WIDTH) / destW;
            destRow[x] = srcRow[srcX];
        }
    }
}

U32 Image_LoadCentered(const char *file, void *dest, S32 index) {
    U32 size = Load_HQR(file, ImageStaging, index);
    if (size == 0)
        return 0;
    Image_CopyCenteredFromStaging(dest);
    return size;
}

static void Image_BoxFromStaging(void *destVoid, S32 x0, S32 y0, S32 w, S32 h) {
    /* Nearest-neighbour scale of the 640x480 staging into a rectangle, stride-aware
       like the two above. */
    U8 *dest = (U8 *)destVoid;
    const S32 destStride = (S32)ModeDesiredX;
    const U8 *src = ImageStaging;
    for (S32 y = 0; y < h; y++) {
        const U8 *srcRow = src + ((y * IMAGE_AUTHORED_HEIGHT) / h) * IMAGE_AUTHORED_WIDTH;
        U8 *destRow = dest + (y0 + y) * destStride + x0;
        for (S32 x = 0; x < w; x++)
            destRow[x] = srcRow[(x * IMAGE_AUTHORED_WIDTH) / w];
    }
}

static void Image_FitFromStaging(void *destVoid, S32 fitToFrame) {
    /* Into the rectangle Video_ComputePictureRect gives. When that is the
       picture's own size (original size, or fit at 640x480) it is the centred
       row-copy, byte for byte. */
    int w, h, x0, y0;

    Video_ComputePictureRect((int)ModeDesiredX, (int)ModeDesiredY, (int)fitToFrame, &w, &h, &x0, &y0);
    if (w == IMAGE_AUTHORED_WIDTH && h == IMAGE_AUTHORED_HEIGHT) {
        Image_CopyCenteredFromStaging(destVoid);
        return;
    }
    Image_BoxFromStaging(destVoid, x0, y0, w, h);
}

U32 Image_LoadInBox(const char *file, void *dest, S32 index, S32 x0, S32 y0, S32 x1, S32 y1) {
    U32 size = Load_HQR(file, ImageStaging, index);
    if (size == 0)
        return 0;
    Image_BoxFromStaging(dest, x0, y0, x1 - x0 + 1, y1 - y0 + 1);
    return size;
}

U32 Image_LoadFitted(const char *file, void *dest, S32 index, S32 fitToFrame) {
    U32 size = Load_HQR(file, ImageStaging, index);
    if (size == 0)
        return 0;
    Image_FitFromStaging(dest, fitToFrame);
    return size;
}

U32 Image_LoadStretched(const char *file, void *dest, S32 index) {
    U32 size = Load_HQR(file, ImageStaging, index);
    if (size == 0)
        return 0;
    Image_StretchFromStaging(dest);
    return size;
}

U32 Image_LoadFittedFillFromEdge(const char *file, void *dest, S32 index, S32 fitToFrame) {
    U32 size = Load_HQR(file, ImageStaging, index);
    if (size == 0)
        return 0;
    Image_RenderFittedFillFromEdge(dest, fitToFrame);
    return size;
}

void Image_RenderCenteredFromStaging(void *dest) {
    Image_CopyCenteredFromStaging(dest);
}

void Image_RenderFittedFillFromEdge(void *dest, S32 fitToFrame) {
    /* Sample the loaded bitmap's top-left pixel and use it as the
       sidebar fill. For centred-on-uniform-bg PCXs (boot bumpers, the
       Adeline logo with its white background) the edge colour is the
       natural background colour, so widescreen sidebars composite
       seamlessly with the image. At 640x480 the memset is fully
       overwritten by the picture, so this is byte-identical to
       Image_LoadCentered at the canonical width. */
    memset(dest, ImageStaging[0],
           (size_t)ModeDesiredX * (size_t)ModeDesiredY);
    Image_FitFromStaging(dest, fitToFrame);
}
