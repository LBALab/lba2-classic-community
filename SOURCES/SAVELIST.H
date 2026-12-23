#ifndef SAVELIST_H
#define SAVELIST_H

#include <SYSTEM/ADELINE_TYPES.H>

/* The save folder as a list, for the new menu's Load game page: the named saves by name, and the
   autosave apart. As many as the folder holds. Each entry keeps its own file, since two files can
   hold the same name. A file that is no save (ReadSaveName) is left out. */

/* Reads the folder again. How many named saves there are. */
S32 SaveList_Read(void);
S32 SaveList_Count(void);
S32 SaveList_HasAutosave(void);

/* Save i of SaveList_Count(), or the autosave (i < 0). Good until the next read or delete. */
const char *SaveList_Path(S32 i);
const char *SaveList_Name(S32 i);
/* The name as the list shows it: an automatic one, "Citadel Island - 2026-05-17 14-30-00", is
   too long for a row, so it goes without its dash and seconds, unless the save beside it would
   then read the same. */
const char *SaveList_Shown(S32 i);

/* The save of that name, the one in that file if several have it; -1 for none, or when several
   have it and none is in that file. */
S32 SaveList_Find(const char *name, const char *path);

/* Deletes save i's file, and takes it off the list. FALSE, the list as it was, when the file
   could not be deleted. */
S32 SaveList_Delete(S32 i);

#endif /* SAVELIST_H */
