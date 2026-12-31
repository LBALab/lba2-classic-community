// The 1997 frame (INVENT.CPP DrawCadre with ALL_ANGLES) and the darkening in it, on the UI's canvas:
// the box is in canvas pixels, both ends included, and so is the clip (UI_CANVAS.H).
#ifndef UI_FRAME_INCLUDED
#define UI_FRAME_INCLUDED

#include "UI_CANVAS.H"

#include <SYSTEM/ADELINE_TYPES.H>

// UiFrame_KeepCorners before filling the box, UiFrame_Draw after: what lies outside the frame's
// curved corners is put back. With UiFrame_PutCorners after the fill, UiFrame_Draw changes nothing
// under ink captured between them, which would count as drawn over.
void UiFrame_KeepCorners(S32 x0, S32 y0, S32 x1, S32 y1);
void UiFrame_PutCorners(S32 x0, S32 y0, S32 x1, S32 y1);
// What of an ink lies outside those corners is left out.
void UiFrame_CutCorners(Ink &ink, S32 x0, S32 y0, S32 x1, S32 y1);
void UiFrame_Draw(S32 x0, S32 y0, S32 x1, S32 y1, bool red);
void UiFrame_Shade(S32 x0, S32 y0, S32 x1, S32 y1, S32 level);

#endif
