#include "EXTFOV.H"

#include "C_EXTERN.H"    /* CubeMode */
#include <3D/CAMERA.H>   /* IsoScale: an interior's strokes */
#include <SVGA/SCREEN.H> /* ModeDesiredY, the frame the projection is set for */

/* See EXTFOV.H. */

S32 ExteriorFov = 1;

/* The value the live exterior projection was last set from, so a write of the
   same value (a replay's borrow of 0 over the player's 0 and its return, or the
   console repeating itself) sets nothing again: the view is already that one. */
static S32 s_applied = 0;

/* A change waits for MainLoop to set the view (ExtFov_ApplyPending in
   EXTFUNC.CPP, beside Init3DExtView): the console can run inside a modal that
   owns the projection for its own 3D, the holomap or an inventory icon, and
   that modal restores the exterior's view when it exits. Kept here, and the
   engine state the apply needs kept there, so this file includes no more than
   the frame size. */
static S32 s_pending = 0;

void ExtFov_Changed(S32 value) {
    if (value != s_applied)
        s_pending = 1;
}

S32 ExtFov_TakePending(void) {
    S32 pending = s_pending;
    s_pending = 0;
    return pending;
}

S32 ExtFov_FocalNow(S32 focal) {
    s_applied = ExteriorFov;
    return ExtFov_Focal(ExteriorFov, focal, (S32)ModeDesiredY);
}

S32 ExtFov_NearClipNow(S32 clipNear) {
    return ExtFov_NearClip(ExteriorFov, clipNear, (S32)ModeDesiredY);
}

S32 ExtFov_Margin(S32 px, S32 exterior) {
    return exterior ? ExtFov_Pixels(ExteriorFov, px, (S32)ModeDesiredY) : px;
}

S32 ExtFov_StrokeNow(S32 px) {
    if (CubeMode == CUBE_EXTERIEUR)
        return ExtFov_Stroke(ExteriorFov, px, (S32)ModeDesiredY);
    if (IsoScale <= ISO_SCALE_ONE)
        return px; // never thinner than the original's
    return (S32)(((S64)px * IsoScale + ISO_SCALE_ONE / 2) >> ISO_SCALE_SHIFT);
}
