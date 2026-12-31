#ifndef ACHIEVE_H
#define ACHIEVE_H

#include <SYSTEM/ADELINE_TYPES.H>

#include "ACHIEVE_RULES.H" /* T_ACH_LOOK */

struct T_SETTING; /* SETTINGS.H; a pointer to a table needs no more */

/* Achievements, the 20 of the game's Steam release, kept on the player's own
 * machine: which are earned, the file that keeps them, the notice when one is, and
 * the console's `ach`. The conditions are ACHIEVE_RULES.H's. docs/ACHIEVEMENTS.md.
 *
 * The main loop shows it the game once a turn (Achieve_Look). It only looks: with
 * the setting on, the game, its saves and its recordings are what they are with it
 * off. What is earned belongs to the player, in achievements.txt beside lba2.cfg,
 * not to a save, so a death or a load earns nothing twice, and a save made before
 * the setting was on is earned from as it stands. */

extern S32 Achievements; /* the setting */

/* The game as it stands. `cheating`: a cheat that lasts is on (god mode). */
extern void Achieve_Look(const T_ACH_LOOK *look, S32 cheating);

/* A game starts, new or loaded: a cheat in the one before is gone with it. */
extern void Achieve_GameStarts(void);

/* A cheat, or a console command that changes the game, is about to: what comes of
   it in this game isn't earned. */
extern void Achieve_NoteCheat(void);

/* The notice to draw at that game time, in the font's encoding; NULL for none. */
extern const char *Achieve_Notice(U32 clock);

/* The cfg key, the console and the table, for the surfaces that serve every
   setting (CONFIG_FILE.CPP, CONSOLE_CMD.CPP). */
extern void Achieve_ReadConfig(void);
extern void Achieve_WriteConfig(void);
extern void Achieve_RegisterCvars(void);
extern void Achieve_RegisterCommands(void);
extern const T_SETTING *Achieve_Settings(S32 *count);

#endif /* ACHIEVE_H */
