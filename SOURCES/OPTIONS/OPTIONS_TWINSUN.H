// The Background row's Twinsun: the holomap's planet turning slowly behind the menu, on stars
// that twinkle.
#ifndef OPTIONS_TWINSUN_H
#define OPTIONS_TWINSUN_H

#include <SYSTEM/ADELINE_TYPES.H>

// Draws the stars and the planet over the whole of Log, turned for timeMs. The planet is read from
// holomap.hqr the first time; without it there are the stars alone.
void Twinsun_Draw(const char *holomapHqr, U32 timeMs);

#endif
