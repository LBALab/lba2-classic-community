// The game menu's title: the LBA 2 logo of the 1997 intro with lba2cc's own cc under its 2
// (assets/logo, whose README says whose the logo is and what it may be used for). It is drawn in
// code from its outline, in true colour over the frame as it is presented, so the 8-bit canvas and
// its palette never hold it. It builds in as the intro builds it (video.hqr entry 16, frames 144
// to 186), the cc last, and ripples gently every 30 seconds after.
//
// This file draws and keeps the clock, and knows nothing of the game: the menu says where the
// logo goes each frame (OPTIONS_PAGES.CPP), and the presented frame is handed in.
#ifndef OPTIONS_LOGO_H
#define OPTIONS_LOGO_H

#include <SYSTEM/ADELINE_TYPES.H>

// The logo can be drawn; the first call makes what it is drawn from. False without the memory.
bool Logo_Ready(void);
float Logo_Aspect(void); // width over height

// The menu starts drawing a frame: no logo in it until one is placed.
void Logo_BeginFrame(void);
// The logo in the canvas box x0..x1, y0..y1 (both ends included), as large as it fits. still: at
// rest, without the build-in and the ripple. nowMs is the menu's clock.
void Logo_Place(S32 x0, S32 y0, S32 x1, S32 y1, U32 nowMs, bool still);
// The next logo placed builds in from the start.
void Logo_Restart(void);
// Milliseconds since the build-in ended, negative while it plays and before it began.
S32 Logo_SinceBuiltMs(U32 nowMs);
// After Logo_Place, when a picture takes the logo's place: its box, frame included. t below 0: the
// logo is drawn as usual and what is under it is kept. 0 to 1: the canvas has the picture, and the
// logo over what was kept fades into it.
void Logo_IntoPicture(S32 x0, S32 y0, S32 x1, S32 y1, float t);
// The menu closed. fading: the last frame stays up while the palette fades out, the logo with it,
// until something is drawn over it. Otherwise the logo goes at once.
void Logo_MenuClosed(bool fading);

// There is a logo to paint, so a present must hand its frame over in true colour.
bool Logo_Shown(void);
// Paints it over a presented frame of w x h pixels, pitch in bytes. canvas is the 8-bit frame it
// was made from, w bytes a row: when that has changed under the logo, the logo is gone. light is
// how bright the palette is, 0 to 256, for a fade.
void Logo_Paint(U32 *argb, U32 pitch, U32 w, U32 h, const U8 *canvas, S32 light);

#endif
