#ifndef VIDEO_FIT_H
#define VIDEO_FIT_H

/* Destination rectangle for the 320x200 Smacker cinematic upscale.

   Two policies, selected by fitToFrame (the VideoFullScreen cfg flag):

     0 - centred letterbox (legacy): fixed 2x upscale to 640x400, centred in
         the framebuffer with black bars. Byte-identical to the pre-fit player
         at every resolution (2.0x/2.0x, 40px top/bottom bands at 640x480).

     1 - fit to screen: the largest UNIFORM scale that fits the source inside
         modeX x modeY without distortion, then centred. The limiting axis is
         filled exactly and the other is pillar/letter-boxed with black. At
         640x480 min(640/320, 480/200) == 2.0, so this collapses to the exact
         legacy layout -- the golden FMV frame is unchanged whichever branch is
         active.

   Self-contained (plain int, no engine headers) so the host rect-math test can
   share this single source of truth with PLAYACF.CPP. */
static inline void Video_ComputeCineRect(int modeX, int modeY, int fitToFrame,
                                         int *dstW, int *dstH,
                                         int *dstX0, int *dstY0) {
    const double srcW = 320.0;
    const double srcH = 200.0;

    double scale;
    if (fitToFrame) {
        const double sx = (double)modeX / srcW;
        const double sy = (double)modeY / srcH;
        scale = (sx < sy) ? sx : sy;
    } else {
        scale = 2.0;
    }

    int w = (int)(srcW * scale + 0.5);
    int h = (int)(srcH * scale + 0.5);

    /* Guard the limiting axis against a float round-up spilling one row/column
       past the framebuffer (would corrupt memory in the direct-to-Log blit). */
    if (w > modeX)
        w = modeX;
    if (h > modeY)
        h = modeY;

    *dstW = w;
    *dstH = h;
    *dstX0 = (modeX - w) / 2;
    *dstY0 = (modeY - h) / 2;
}

/* Destination rectangle for a 640x480 picture shown with dialogue (#429): the
   scripts' PCX backdrops (LM_PCX, LM_PCX_MESS_OBJ: EffectPcx, EffectPcxMess)
   and the slideshow's stills. The PictureSize setting chooses (IMAGE_LOAD.H),
   apart from the movies' flag, the 1997 game's own:

     0 - original size: the picture unscaled, centred, as Image_LoadCentered
         puts it (the offsets are its own, so the two agree at every size it
         fits). A frame smaller than the picture gets it fitted instead: at its
         own size it would be written past the frame.

     1 - fit to screen: the largest uniform scale that fits 640x480 inside
         modeX x modeY, then centred; the limiting axis is filled exactly and
         the other is pillar/letter-boxed. Integer maths, so the limiting
         axis is the frame's own size, never a rounding past it. At 640x480
         this is the picture's own rectangle, so both branches are the
         original layout there. */
static inline void Video_ComputePictureRect(int modeX, int modeY, int fitToFrame,
                                            int *dstW, int *dstH,
                                            int *dstX0, int *dstY0) {
    int w = 640;
    int h = 480;

    if (fitToFrame || modeX < w || modeY < h) {
        if (modeX * 480 <= modeY * 640) { /* width limits: letterbox */
            w = modeX;
            h = modeX * 480 / 640;
        } else { /* height limits: pillarbox */
            h = modeY;
            w = modeY * 640 / 480;
        }
    }

    *dstW = w;
    *dstH = h;
    *dstX0 = (modeX - w) / 2;
    *dstY0 = (modeY - h) / 2;
}

#endif // VIDEO_FIT_H
