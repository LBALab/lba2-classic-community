/* The community splash: a start-up screen of the port's own, with the project's name.
 *
 * It comes last of the start-up screens. Those of 1997 go from the publisher to Adeline and
 * then the edition's own (the demo's bumper), each nearer to what the player has; the port is
 * the last hand on it. It is one more beside them, never in the place of one, and is shown as
 * they are: ShowLogo (GAMEMENU.CPP) fades it, waits and lets a key, a button or a click skip it.
 *
 * Off by default (CommunitySplash, `community_splash`). The picture is assets/splash/
 * community.pcx, held in the program; its README says what another one has to be. */
#ifndef COMMUNITY_SPLASH_H
#define COMMUNITY_SPLASH_H

#include <SYSTEM/ADELINE_TYPES.H>

extern S32 CommunitySplash;

/* For ShowLogo, among the PCR_ numbers of screen.hqr (COMMON.H) but past any it has: the
 * picture is not in the game's data. */
#define PCR_COMMUNITY 1000
#define COMMUNITY_SPLASH_SECONDS 3 /* as long as Adeline's */

/* The splash drawn into Log, with its line in the player's language, and its 256 colours
 * into palette. 0 when the picture cannot be read. */
U32 CommunitySplash_Draw(U8 *palette);

/* A 640x480 PCX of 256 colours, `size` bytes of it, into pixels and palette (768 bytes).
 * 0 for anything else, a file cut short included. */
U32 CommunitySplash_ReadPcx(const U8 *file, U32 size, U8 *pixels, U8 *palette);

#endif /* COMMUNITY_SPLASH_H */
