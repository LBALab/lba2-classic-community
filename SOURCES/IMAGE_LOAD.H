#ifndef IMAGE_LOAD_H
#define IMAGE_LOAD_H

/*
 * Stride-aware loaders for the 640x480 raw bitmaps that ship inside
 * screen.hqr and friends.
 *
 * Each HQR entry consumed here is exactly 640 * 480 = 307200 bytes of
 * palette-indexed pixel data — the PCX source files were decoded at
 * HQR-build time into raw byte blocks (no PCX format at runtime).
 *
 * Background: `Load_HQR(file, dest, index)` writes the resource bytes into
 * <dest> at offset 0 with no stride awareness. When the live framebuffer
 * (Log / Screen) is wider — i.e. its row stride is `ModeDesiredX` bytes,
 * not 640 — a raw `Load_HQR(..., Log, index)` shears the image: byte
 * N*640 of the bitmap lands at framebuffer column `N * 640 % ModeDesiredX`
 * instead of the top of row N. At 1024x768 the result is a sheared band of
 * content in the upper-left of the frame.
 *
 * The two helpers below load through an internal 640x480 staging buffer
 * (allocated alongside the rest of `ListMem` in MEM.CPP), then either
 * row-copy it centred or nearest-neighbour stretch it. At 640x480 both
 * helpers degenerate to the same byte layout as the historical
 * `Load_HQR(..., dest, index)` call — no behaviour change at the canonical
 * width.
 *
 * Non-bitmap `Load_HQR` calls (palettes, animation data, scene scripts) are
 * unaffected — they don't go through these helpers.
 */

#include <SYSTEM/ADELINE_TYPES.H>

#ifdef __cplusplus
extern "C" {
#endif

/* The fixed authored canvas size — every bitmap in screen.hqr is 640x480. */
#define IMAGE_AUTHORED_WIDTH 640
#define IMAGE_AUTHORED_HEIGHT 480
#define IMAGE_STAGING_BYTES ((U32)(IMAGE_AUTHORED_WIDTH * IMAGE_AUTHORED_HEIGHT))

/* Persistent 640x480 staging buffer (IMAGE_STAGING_BYTES + RECOVER_AREA).
   Owned by the main memory pool — see MEM.CPP's ListMem table. Don't free. */
extern U8 *ImageStaging;

/* How the 640x480 pictures shown with dialogue, and the logos at startup, are framed, the <fitToFrame> of
   Image_LoadFitted: 0 at their own size, centred, 1 fitted to the frame. A
   setting (lba2.cfg PictureSize, CONFIG_FILE.CPP). */
extern S32 PictureSize;

/* Load <file> resource <index> as a 640x480 raw bitmap into the staging
   buffer, then row-copy each scanline into <dest> centred horizontally and
   vertically within (ModeDesiredX, ModeDesiredY). Pixels outside the 640x480
   inscribed rectangle are left untouched — callers that need the sidebars
   black should clear <dest> first. Returns the loaded byte count (0 on
   failure). */
U32 Image_LoadCentered(const char *file, void *dest, S32 index);

/* Same as Image_LoadCentered, but the picture goes to the rectangle
   Video_ComputePictureRect gives for <fitToFrame> (VIDEO_FIT.H): unscaled and
   centred at 0, exactly as Image_LoadCentered; at 1, scaled nearest-neighbour
   by the largest uniform factor that fits the frame, then centred. Pixels
   outside that rectangle are left untouched, as Image_LoadCentered leaves
   them. At 640x480 both are byte-identical to Image_LoadCentered. */
U32 Image_LoadFitted(const char *file, void *dest, S32 index, S32 fitToFrame);

/* Same as Image_LoadCentered, but scaled nearest-neighbour to the box x0..x1,
   y0..y1 of <dest>, both ends included and within it. A box of 640x480 takes
   the picture byte for byte. */
U32 Image_LoadInBox(const char *file, void *dest, S32 index, S32 x0, S32 y0, S32 x1, S32 y1);

/* Same as Image_LoadCentered but nearest-neighbour stretches the 640x480
   content to fill the entire (ModeDesiredX, ModeDesiredY) area of <dest>. */
U32 Image_LoadStretched(const char *file, void *dest, S32 index);

/* Same as Image_LoadFitted but fills <dest> with the loaded bitmap's
   top-left pixel before the picture. At widescreens the result
   is sidebars that match the PCX's authored edge colour — for the
   Adeline bumper (PCR_LOGO / PCR_BUMPER), the white background appears
   contiguous across the framebuffer instead of black-cropped at 640.
   At 640x480 the memset is fully overwritten by the picture, so
   this is byte-identical to Image_LoadCentered. Returns the loaded byte
   count (0 on failure). */
U32 Image_LoadFittedFillFromEdge(const char *file, void *dest, S32 index, S32 fitToFrame);

/* Row-copy the staging buffer (whatever's currently in it) centred into
   <dest>, without re-loading. Used by transitions / fades that read
   repeatedly from a previously-loaded bitmap. */
void Image_RenderCenteredFromStaging(void *dest);

/* Image_LoadFittedFillFromEdge for what the staging buffer holds already. */
void Image_RenderFittedFillFromEdge(void *dest, S32 fitToFrame);

#ifdef __cplusplus
}
#endif

#endif /* IMAGE_LOAD_H */
