#ifndef ISOVIEW_H
#define ISOVIEW_H

#include <SYSTEM/ADELINE_TYPES.H>

/* The interior view at any framebuffer height.
 *
 * An interior is drawn at one pixel scale at every resolution: a brick is 48
 * pixels wide at 480 lines and at 1080, so a taller frame shows more of the
 * room, and more black around it, rather than a larger room. InteriorView keeps
 * the original's view instead: the iso view is scaled by h / 480 (IsoScale,
 * CAMERA.H), so the frame shows the 1997 height of room. 3D models are drawn at
 * the new size with the detail it gives; bricks and sprites are the 1997 pixel
 * art, stretched.
 *
 *   0  the 1997 pixel scale (a taller frame shows more room)
 *   1  scale by h / 480, the 1997 view at any height
 *   2  scale by whole steps of 480 lines (2 at 1080), each 1997 pixel a square
 *      of whole pixels, the view a little wider than 1997's
 *
 * Software renderer only for now: under GpuScene the room is drawn by the GPU,
 * which does not take the scale yet, and the view stays at the 1997 scale.
 * At 480 lines and below every value is the original. */

#define ISOVIEW_BASE_H 480

extern S32 InteriorView;

/* The arithmetic, over plain values, for the host test. The scale for a frame
 * h lines tall, in ISO_SCALE_ONE units (256 = 1.0). */
static inline S32 IsoView_Scale(S32 mode, S32 h) {
    if (h <= ISOVIEW_BASE_H)
        return 256;
    if (mode == 1)
        return (S32)(((long)h * 256) / ISOVIEW_BASE_H);
    if (mode == 2)
        return (h / ISOVIEW_BASE_H) * 256;
    return 256;
}

/* The scale for the live frame and renderer, and the one Init3DView sets. */
extern S32 IsoView_ScaleNow(void);

/* The view set again for a change the console or the menu made, once per
 * MainLoop frame outside any modal, and the frame redrawn on it. Defined in
 * GAMEMENU.CPP beside Init3DView. */
extern void IsoView_ApplyPending(void);
extern S32 IsoView_TakePending(void);

/* The InteriorView row's hook (CONFIG_FILE.CPP). */
extern void IsoView_Changed(S32 value);

#endif /* ISOVIEW_H */
