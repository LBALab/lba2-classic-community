#include "ISOVIEW.H"

#include <GPU/GPURENDERER.H> /* GpuRenderer_IsActive: the GPU room does not take the scale yet */
#include <GPU/RENDER_GL.H>   /* GpuScene */
#include <SVGA/SCREEN.H>     /* ModeDesiredY, the frame the view is set for */

/* See ISOVIEW.H. */

S32 InteriorView = 1;

static S32 s_applied = 0;
static S32 s_pending = 0;

void IsoView_Changed(S32 value) {
    if (value != s_applied)
        s_pending = 1;
}

S32 IsoView_TakePending(void) {
    S32 pending = s_pending;
    s_pending = 0;
    return pending;
}

S32 IsoView_ScaleNow(void) {
    s_applied = InteriorView;
    if (GpuScene && GpuRenderer_IsActive())
        return 256;
    return IsoView_Scale(InteriorView, (S32)ModeDesiredY);
}
