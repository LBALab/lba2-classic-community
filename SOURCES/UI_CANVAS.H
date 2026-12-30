// The UI's canvas: the size it is laid out at, and how that is drawn on the screen. The new menu is
// what draws on it so far; the rest of the UI is still laid out by UI_LAYOUT.H.
//
// A screen 3:2 or wider takes a 960x540 composition, any other the 640x480 column, as large as the
// screen holds, never under 1 (docs/plan/MENU_PLAN.md, north star 2). What draws on it works in the
// canvas's pixels throughout, the clip included. What fills (shade, plasma, boxes, pictures) is drawn
// at its size straight into Log, over a backdrop that stays at the screen's own resolution. What is
// drawn in lines a pixel wide (letters, frames, arrows) is captured at 1x and enlarged, each of its
// pixels an exact square: into Log at a whole scale; at one between, over the presented frame in true
// colour, where a screen pixel a square covers in part takes that share of its colour.
// At a scale of 1 every call is the plain one.
#ifndef UI_CANVAS_INCLUDED // UI_CANVAS_H is the authored height, in UI_LAYOUT.H
#define UI_CANVAS_INCLUDED

#include <SYSTEM/ADELINE_TYPES.H>

#include <stddef.h>

U32 Canvas_W(void); // for the screen as it is now
U32 Canvas_H(void);
bool Canvas_Wide(void);  // the 960x540 composition
bool Canvas_Plain(void); // at a scale of 1

// The screen's column and row where a canvas one starts: a box x0..x1 takes X(x0) to X(x1 + 1) - 1.
S32 Canvas_X(S32 x);
S32 Canvas_Y(S32 y);
void Canvas_FromScreen(S32 *x, S32 *y);

// The clip in the screen's pixels while it lives, for a fill drawn there.
struct ScreenClip {
    S32 x0, y0, x1, y1;
    ScreenClip();
    ~ScreenClip();
};

// Draws within the box x0..x1, y0..y1, at 1x: for (Ink ink(...); ink.Pass();) draw. The drawing runs
// more than once at another scale, so it must draw the same each time and change nothing else.
class Ink {
  public:
    Ink(S32 x0, S32 y0, S32 x1, S32 y1);
    bool Pass();

  private:
    S32 m_x0, m_y0, m_x1, m_y1;
    int m_pass;
    void *m_log;
};
void Canvas_Box(S32 x0, S32 y0, S32 x1, S32 y1, S32 colour);
void Canvas_Line(S32 x0, S32 y0, S32 x1, S32 y1, S32 colour); // level or upright
// One with the game's frame round it, a pixel outside, drawn after it.
void Canvas_Picture(S32 x, S32 y, S32 w, S32 h, const U8 *pixels);

// Drawn at the screen's own resolution whatever the scale, over the presented frame: a box in screen
// pixels, its ends past it, whose pixels take a share of colour each. Cuts the box to the clip and
// gives its shares to fill in, 0 (none) to 255, a row every *stride; good until the next thing is
// drawn. NULL: nothing of it shows.
U16 *Canvas_Mask(S32 *x0, S32 *y0, S32 *x1, S32 *y1, U8 colour, size_t *stride);
// The scale, and where the canvas's corner is on the screen.
void Canvas_Fit(float *scale, float *x, float *y);

void Canvas_BeginFrame(void); // forgets what the last frame painted over
// The menu closed. fading: its last frame stays up, and what is painted over it with it, each part
// until something is drawn there or the palette comes up again. Otherwise it goes at once.
void Canvas_MenuClosed(bool fading);
bool Canvas_PaintsOver(void);
// canvas is the 8-bit frame argb was made from, w bytes a row; light as Logo_Paint's.
void Canvas_Paint(U32 *argb, U32 pitch, U32 w, U32 h, const U8 *canvas, const U8 *palette, S32 light);

#endif
