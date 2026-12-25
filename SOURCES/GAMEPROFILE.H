#ifndef GAMEPROFILE_H
#define GAMEPROFILE_H

#include <SYSTEM/ADELINE_TYPES.H>

/* Which game's files this run reads, and how.

   The engine plays LBA2. LBA1 is the same engine a generation earlier: its files hold the same
   things under other names and in other layouts. What differs between the two is asked of the
   profile in force, so no other module tests for a game.

   The command line names the game (--game) and nothing guesses it: a run without the flag is
   LBA2's, whatever folder it is given. A profile holds what is read through it and no more; it
   grows with each kind of file LBA1's are read for. */

typedef enum {
    GAME_LBA2 = 0,
    GAME_LBA1 = 1
} T_GAME_ID;

/* Builds the renderer's body from one as the game's HQR holds it: Lba1_LoadBody's contract. */
typedef S32(GAME_LOAD_BODY)(const U8 *src, S32 srcSize, U8 *dst, S32 dstMax, const char **why);

typedef struct {
    T_GAME_ID Id;
    const char *Name; /* what --game calls it */

    /* The rest is NULL or 0 for LBA2, whose files the engine reads where it always has. */

    const char *ResMarker;    /* a file only this game has: a folder with it holds its data */
    const char *BodyHqr;      /* the bodies */
    GAME_LOAD_BODY *LoadBody; /* and what makes one the renderer's */
    S32 BodyMaxSize;          /* the most it builds */
    const char *PaletteHqr;   /* the palette the bodies are coloured for: 256 times R, G, B */
    S32 PaletteEntry;
    S32 AlphaLight; /* the light on a body where no scene sets one, 4096 to a turn */
    S32 BetaLight;
} T_GAME_PROFILE;

/* The profile in force: LBA2's until GameProfile_Select. Never NULL. */
const T_GAME_PROFILE *GameProfile_Get(void);

/* Puts the game called \p name in force. FALSE, and nothing changes, for a name no game has. */
S32 GameProfile_Select(const char *name);

#endif /* GAMEPROFILE_H */
