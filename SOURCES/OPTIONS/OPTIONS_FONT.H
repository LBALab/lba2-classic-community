// Zilla Slab Bold (assets/fonts, SIL Open Font License), the new menu's other font: drawn at the
// screen's own resolution over the presented frame (Canvas_Mask).
//
// Text is CP850, as the game's is. cap is how tall a capital is, in the canvas's pixels, and the text
// is as wide on every machine: it is measured in the font's whole units, so that a line breaks at the
// same word everywhere.
#ifndef OPTIONS_FONT_H
#define OPTIONS_FONT_H

#include <SYSTEM/ADELINE_TYPES.H>

enum { ZILLA_CAP = 22,        // a capital of the game font
       ZILLA_BASELINE = 29,   // and where it stands, from the top of its line
       ZILLA_SMALL_CAP = 7 }; // a capital of the 8x8 font

// The first n letters of s in the font's units, up to where the next one starts.
S32 Zilla_Units(const char *s, S32 n, S32 cap);
// In the canvas's pixels, a part of one counted whole. A last letter that leans past where the next
// would start, as f does, has room for it.
S32 Zilla_Width(const char *s, S32 cap);
S32 Zilla_InkWidth(const char *s, S32 cap); // to the last letter's own edge
// The n letters of s from the from-th on, where they fall in the text that starts at x; baseline is
// the canvas's row under the capitals.
void Zilla_Draw(S32 x, S32 baseline, const char *s, S32 from, S32 n, S32 cap, U8 colour);

#endif
