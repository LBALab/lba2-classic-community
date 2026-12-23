//──────────────────────────────────────────────────────────────────────────
#ifndef LIB_SYSTEM_LOADSAVE
#define LIB_SYSTEM_LOADSAVE

#include <SYSTEM/ADELINE_TYPES.H>

//──────────────────────────────────────────────────────────────────────────
#ifdef __cplusplus
extern "C" {
#endif

//──────────────────────────────────────────────────────────────────────────
extern U32 Load(char *name, void *buffer);

//──────────────────────────────────────────────────────────────────────────
extern S32 LoadSize(char *name, void *buffer, S32 size);

//──────────────────────────────────────────────────────────────────────────
extern U32 Save(char *name, void *buffer, U32 size);

//──────────────────────────────────────────────────────────────────────────
/// Save, but whatever `name` held stays whole until the new file is: it is
/// written as SAVE_TEMP_NAME beside it, then takes its name in one step. On
/// failure (a full disk, a file or folder that cannot be written) FALSE, with
/// `name` as it was and nothing left over. A temp a crash leaves is not taken
/// for a save (the lists want ".LBA") and the next save writes over it.
#define SAVE_TEMP_NAME "saving.tmp"
extern S32 SaveReplace(const char *name, void *buffer, U32 size);

//──────────────────────────────────────────────────────────────────────────
#ifdef __cplusplus
}
#endif

//──────────────────────────────────────────────────────────────────────────
#endif //LIB_SYSTEM_LOADSAVE

//──────────────────────────────────────────────────────────────────────────
