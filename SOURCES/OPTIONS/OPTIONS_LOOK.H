// How the menu looks beyond the game's own pieces: the face its text is drawn in, the game
// menu's title and the save picture's place, and what is behind the menu in a game.
//
// The drawing (OPTIONS_DRAW.CPP) reaches these only through this door. Here they are the
// prototype's: Zilla Slab beside the game font, the intro's logo with the cc and the
// wordmark, the fire in it, the proportional scale, and a game drawn in code. lba2cc answers
// the same calls with what it has: the game font, its own game behind the menu, and the logo
// once its game menu is a page of this menu.
#pragma once

#include <SYSTEM/ADELINE_TYPES.H>

struct GameSpot; // where a game is, OPTIONS_GAME.H

// Once a frame, after the Text language is set and before anything is laid out: widths
// follow the face.
void Look_BeginFrame();
// The game behind the menu, as it was left, its light times keep (1: as it is).
void Look_GameBehind(float keep);
// The help window's legend may be drawn at a size between the 8x8 font's steps.
bool Look_LegendCanFit();
// Between the two, what is drawn stays over the logo (the top line, the overlay).
void Look_OverlayBegin();
void Look_OverlayEnd();

// A save's picture, SAVE_PICTURE_W x SAVE_PICTURE_H, from where it left the game.
const U8 *Look_SavePicture(const GameSpot &spot);
// The game menu's title, the product's name, over x0..x1, its last line above firstRow.
void Look_ProductTitle(S32 x0, S32 x1, S32 firstRow);
// The save picture's place between the last line taken above it and the first row, x its
// left: the picture, or the product's name in its place. beforeGame: the first game menu,
// before a game is going on.
void Look_PictureBetween(const U8 *pic, S32 x, S32 above, S32 firstRow, bool beforeGame);
