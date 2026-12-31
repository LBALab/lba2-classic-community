#ifndef EXTFOV_H
#define EXTFOV_H

#include <SYSTEM/ADELINE_TYPES.H>

/* The exterior view at any framebuffer height.
 *
 * The exterior projection has one focal, ChampX / ChampZ = 600 (3DEXT/VAR_EXT.CPP),
 * at every resolution, so a pixel covers the same piece of the world at 1080
 * lines as at 480, and a taller frame shows more world rather than more detail:
 * at 1920x1080 the view is 116 by 84 degrees against the original's 56 by 44,
 * the extra height spent on sky and distant cube edges, and the hero a smaller
 * part of the frame.
 *
 * ExteriorFov keeps the original's vertical view instead. On, the focal follows
 * the height, 600 * h / 480, so the frame shows the 1997 height of world and
 * only the width grows with the aspect ratio; detail grows with the resolution,
 * 2.25 times at 1080 lines. The near clip, moved in with the height so the
 * ground a taller frustum reached was not culled, is back at CLIP_NEAR with it,
 * and the classic camera's off-screen margins, in pixels, follow the focal so
 * the snap fires at the 1997 distance from the edge. On by default; off is
 * byte-identical to the engine without the setting; at 480 lines the setting
 * changes nothing either way.
 *
 * Recorded: the original reads what is on screen (the lightning spell strikes
 * the enemies drawn, a life script tests a drawn actor, the classic camera
 * snaps on the hero's projected position), so the view is game state at any
 * height but 480. Sprites follow the focal like the geometry around them
 * (CalculeScaleFactorSprite in EXTFUNC.CPP); so do the rain, the
 * particle dots and the outline effects, whose strokes are so many 1997 pixels
 * wide (ExtFov_StrokeNow). Text and the HUD, drawn in pixels, have a scale of
 * their own (UI_CANVAS.H). */

#define EXTFOV_BASE_H 480

/* 0: the fixed focal. 1: the focal follows the height; the vertical view is the original's. */
extern S32 ExteriorFov;

/* The arithmetic, over plain values and free of engine state, so the host test
 * in tests/extfov covers it without booting anything. */

/* The focal for a frame h lines tall. */
static inline S32 ExtFov_Focal(S32 lock, S32 focal, S32 h) {
    return lock ? focal * h / EXTFOV_BASE_H : focal;
}

/* The near clip for a frame h lines tall. Without the lock a taller frustum
 * reaches the ground nearer the camera, and the terrain culls whole cells within
 * the near plane (MaskVisible in 3DEXT/TERRAIN.CPP), so the plane moves in with
 * the height to stay where it was on screen; with the lock the frustum is the
 * original's and so is the plane. Exact at 480 and below either way. */
static inline S32 ExtFov_NearClip(S32 lock, S32 clipNear, S32 h) {
    if (lock || h <= EXTFOV_BASE_H)
        return clipNear;
    return clipNear * EXTFOV_BASE_H / h;
}

/* px, a distance in 1997 pixels, in this frame's pixels: under the lock a world
 * distance spans h / 480 times as many of them. */
static inline S32 ExtFov_Pixels(S32 lock, S32 px, S32 h) {
    return lock ? px * h / EXTFOV_BASE_H : px;
}

/* The width of a stroke or a dot px 1997 pixels wide, to the nearest pixel. */
static inline S32 ExtFov_Stroke(S32 lock, S32 px, S32 h) {
    return lock && h > EXTFOV_BASE_H ? (px * h + EXTFOV_BASE_H / 2) / EXTFOV_BASE_H : px;
}

/* The same for the live framebuffer. */
extern S32 ExtFov_FocalNow(S32 focal);
extern S32 ExtFov_NearClipNow(S32 clipNear);

/* The projection set again for a change the console or the menu made, once per
 * MainLoop frame after its input poll, outside any modal that owns the
 * projection for its own 3D, and the frame redrawn on it. In an interior the
 * change waits for the next exterior, which reads the setting on entry.
 * Defined in EXTFUNC.CPP, which has the engine state it needs. */
extern void ExtFov_ApplyPending(void);

/* Whether a change is waiting for ExtFov_ApplyPending; asking clears it. */
extern S32 ExtFov_TakePending(void);

/* A pixel margin of the classic camera's off-screen snap: px scaled for an
 * exterior frame under the lock, px as it is otherwise (an interior's camera is
 * isometric and not concerned). */
extern S32 ExtFov_Margin(S32 px, S32 exterior);

/* ExtFov_Stroke in this scene; an interior's is at its view's scale (ISOVIEW.H).
 * In EXTFUNC.CPP, as ExtFov_ApplyPending is. */
extern S32 ExtFov_StrokeNow(S32 px);

/* The ExteriorFov row's hook (the boot table in CONFIG_FILE.CPP, which also
 * gives it its cvar and its More options row): a change leaves the projection
 * and the redraw to ExtFov_ApplyPending. */
extern void ExtFov_Changed(S32 value);

#endif /* EXTFOV_H */
