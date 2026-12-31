#ifndef SAVELIST_H
#define SAVELIST_H

#include <SYSTEM/ADELINE_TYPES.H>

#include <stddef.h>

/* The save folder as a list, for the new menu's Load game page: the named saves by name, and the
   autosave apart. As many as the folder holds. Each entry keeps its own file, since two files can
   hold the same name. A file that is no save (ReadSaveName) is left out. */

/* Reads the folder again. How many named saves there are. The menus' texts (file 0) are to be
   loaded, and are again when it is done. */
S32 SaveList_Read(void);
S32 SaveList_Count(void);
S32 SaveList_HasAutosave(void);

/* Save i of SaveList_Count(), or the autosave (i < 0). Good until the next read or delete. */
const char *SaveList_Path(S32 i);
const char *SaveList_Name(S32 i);
/* The name as the list shows it. An automatic one, "Citadel Island - 2026-05-17 14-30-00", is
   too long for a row and in the language it was made in, so the island's name stands for it, from
   the save's scene; without its dash and seconds when that scene has none. Whole when the save
   beside it would then read the same. */
const char *SaveList_Shown(S32 i);
/* Where save i was made, by the scene number in the file: the holomap's name of the scene ("School
   of Magic"), else its island's; "" for none. In the language the texts were in at the last read. */
const char *SaveList_Place(S32 i);
/* When, as `pattern` says: YYYY, MM, DD, hh and mm are the numbers, the rest stays as it is. The
   time an automatic name holds, which a copy of the file keeps; for any other save the file's own,
   in local time. "" for none. */
void SaveList_When(S32 i, const char *pattern, char *out, size_t size);

/* The save of that name, the one in that file if several have it; -1 for none, or when several
   have it and none is in that file. */
S32 SaveList_Find(const char *name, const char *path);

/* Deletes save i's file, and takes it off the list. FALSE, the list as it was, when the file
   could not be deleted. */
S32 SaveList_Delete(S32 i);

#endif /* SAVELIST_H */
