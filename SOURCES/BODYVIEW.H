#ifndef BODYVIEW_H
#define BODYVIEW_H

/* --body <n>: a picture of one body of the game in force (GAMEPROFILE.H), drawn by the engine's
   own renderer, from four sides, into the --screenshot file.

   Runs in place of the boot, before a window, a config or any of LBA2's files is looked for: it
   needs none of them, and leaves nothing behind but the picture and the log. */

/* The value of --body on the command line, or NULL. */
const char *BodyView_Asked(int argc, char *argv[]);

/* Draws it and returns the run's exit status. Reads the files of --game-dir, which it insists on:
   the folder the engine remembers, and the ones it looks in by itself, are LBA2's. \p userDir is
   where this run writes. */
int BodyView_Run(int argc, char *argv[], const char *userDir);

#endif /* BODYVIEW_H */
