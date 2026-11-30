#pragma once

/* Where a GPU renderer puts the frame in its window: the largest rectangle of
   the frame's aspect that fits, centred, its free side rounded up to the
   window's parity so the bars either side match. The renderers draw there, in
   the drawable's pixels, and the window maps the pointer back through the same
   rectangle in the same pixels, so the two can never disagree about which
   pixel is under the mouse. The software surface leaves this to the host's
   own logical presentation. */

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct PlatformRect {
    int32_t x, y, w, h;
} PlatformRect;

static inline PlatformRect Platform_Letterbox(uint32_t windowW, uint32_t windowH,
                                              uint32_t contentW, uint32_t contentH) {
    PlatformRect r;
    r.x = 0;
    r.y = 0;
    r.w = (int32_t)windowW;
    r.h = (int32_t)windowH;
    if (windowW == 0 || windowH == 0 || contentW == 0 || contentH == 0)
        return r;
    const double windowAspect = (double)windowW / (double)windowH;
    const double contentAspect = (double)contentW / (double)contentH;
    if (windowAspect > contentAspect) {
        /* Wider than the frame: bars left and right. */
        r.w = (int32_t)((double)windowH * contentAspect + 0.5);
        r.w += ((int32_t)windowW - r.w) & 1;
        if (r.w > (int32_t)windowW)
            r.w = (int32_t)windowW;
        r.x = ((int32_t)windowW - r.w) / 2;
    } else {
        /* Taller than the frame: bars above and below. */
        r.h = (int32_t)((double)windowW / contentAspect + 0.5);
        r.h += ((int32_t)windowH - r.h) & 1;
        if (r.h > (int32_t)windowH)
            r.h = (int32_t)windowH;
        r.y = ((int32_t)windowH - r.h) / 2;
    }
    return r;
}

#ifdef __cplusplus
}
#endif
