// The 1997 frame on the UI's canvas (UI_FRAME.H).
#include "UI_FRAME.H"

#include "COMMON.H" /* ALL_ANGLES, CADRE_RED */
#include "FLOW.H"   /* ShadeBoxBlk */
#include "INVENT.H" /* DrawCadre, BackupAngles */
#include "UI_CANVAS.H"

#include <SVGA/CLIP.H>
#include <SVGA/SCREEN.H>

#include <string.h>

// INVENT.CPP BackupAngles and RestoreAngles read and write the corners' pixels unchecked: a
// box partly off the canvas (a row scrolled under an edge) keeps its corners as they are.
static bool s_anglesKept;
static S32 s_keptX0, s_keptY0, s_keptX1, s_keptY1; // of which box

static bool AnglesFit(S32 x0, S32 y0, S32 x1, S32 y1) {
    return x0 >= 0 && y0 >= 0 && x1 < (S32)Canvas_W() && y1 < (S32)Canvas_H() && x1 - x0 >= 10 && y1 - y0 >= 10;
}

// The same at another scale, where the frame is not a pixel wide: the squares of the corner pixels
// outside its curve, five on the first row, then 3, 2, 1 and 1.
enum { CORNER = 5,
       CORNER_ROOM = 64 }; // on the screen, a scale of 12
static const S32 kOutside[CORNER] = {5, 3, 2, 1, 1};
static U8 s_corners[4][CORNER_ROOM * CORNER_ROOM];

static void Corners(S32 x0, S32 y0, S32 x1, S32 y1, bool putBack) {
    for (int c = 0; c < 4; c++) {
        const bool right = (c & 1) != 0, low = (c & 2) != 0;
        const S32 left = Canvas_X(right ? x1 - CORNER + 1 : x0), top = Canvas_Y(low ? y1 - CORNER + 1 : y0);
        for (S32 j = 0; j < CORNER; j++) {
            const S32 y = low ? y1 - j : y0 + j, n = kOutside[j];
            const S32 from = Canvas_X(right ? x1 - n + 1 : x0), to = Canvas_X(right ? x1 + 1 : x0 + n);
            for (S32 py = Canvas_Y(y); py < Canvas_Y(y + 1); py++) {
                if (py - top >= CORNER_ROOM || to - left > CORNER_ROOM)
                    continue;
                U8 *kept = s_corners[c] + (py - top) * CORNER_ROOM + (from - left), *log = (U8 *)Log + TabOffLine[py] + from;
                memcpy(putBack ? log : kept, putBack ? kept : log, (size_t)(to - from));
            }
        }
    }
}

void UiFrame_KeepCorners(S32 x0, S32 y0, S32 x1, S32 y1) {
    s_anglesKept = AnglesFit(x0, y0, x1, y1);
    s_keptX0 = x0, s_keptY0 = y0, s_keptX1 = x1, s_keptY1 = y1;
    if (!s_anglesKept)
        return;
    if (Canvas_Plain())
        BackupAngles(x0, y0, x1, y1);
    else
        Corners(x0, y0, x1, y1, false);
}

void UiFrame_PutCorners(S32 x0, S32 y0, S32 x1, S32 y1) {
    if (s_anglesKept && !Canvas_Plain())
        Corners(x0, y0, x1, y1, true);
}

void UiFrame_CutCorners(Ink &ink, S32 x0, S32 y0, S32 x1, S32 y1) {
    for (S32 j = 0; j < CORNER; j++) {
        const S32 n = kOutside[j];
        ink.Undraw(x0, x0 + n - 1, y0 + j), ink.Undraw(x1 - n + 1, x1, y0 + j);
        ink.Undraw(x0, x0 + n - 1, y1 - j), ink.Undraw(x1 - n + 1, x1, y1 - j);
    }
}

// As today's menu frames a row (DrawOneChoice): the corners kept before the fill, the frame,
// then the corners put back.
void UiFrame_Draw(S32 x0, S32 y0, S32 x1, S32 y1, bool red) {
    const U32 type = ALL_ANGLES | (red ? CADRE_RED : 0);
    // Another box's are not this one's: whoever kept them drew its own frame.
    const bool kept = s_anglesKept && x0 == s_keptX0 && y0 == s_keptY0 && x1 == s_keptX1 && y1 == s_keptY1;
    s_anglesKept = false;
    if (Canvas_Plain()) {
        DrawCadre(x0, y0, x1, y1, type);
        if (kept)
            RestoreAngles(x0, y0, x1, y1);
        return;
    }
    if (kept)
        Corners(x0, y0, x1, y1, true);
    for (int c = 0; c < 4; c++) {
        const S32 x = c & 1 ? x1 - CORNER + 1 : x0, y = c & 2 ? y1 - CORNER + 1 : y0;
        for (Ink ink(x, y, x + CORNER - 1, y + CORNER - 1); ink.Pass();)
            DrawCadre(x0, y0, x1, y1, type);
    }
    const S32 up = red ? COUL_UP_RED : COUL_UP_BLUE, down = red ? COUL_DOWN_RED : COUL_DOWN_BLUE;
    Canvas_Line(x0 + CORNER, y0, x1 - CORNER, y0, up);
    Canvas_Line(x0, y0 + CORNER, x0, y1 - CORNER, up);
    Canvas_Line(x1, y0 + CORNER, x1, y1 - CORNER, down);
    Canvas_Line(x0 + CORNER, y1, x1 - CORNER, y1, down);
}

void UiFrame_Shade(S32 x0, S32 y0, S32 x1, S32 y1, S32 level) {
    if (x0 > ClipXMax || x1 < ClipXMin || y0 > ClipYMax || y1 < ClipYMin)
        return;
    const ScreenClip clip;
    x0 = Canvas_X(x0), y0 = Canvas_Y(y0), x1 = Canvas_X(x1 + 1) - 1, y1 = Canvas_Y(y1 + 1) - 1;
    ShadeBoxBlk(x0 < ClipXMin ? ClipXMin : x0, y0 < ClipYMin ? ClipYMin : y0, x1 > ClipXMax ? ClipXMax : x1,
                y1 > ClipYMax ? ClipYMax : y1, level);
}
