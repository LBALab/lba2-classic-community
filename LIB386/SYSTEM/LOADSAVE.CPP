//──────────────────────────────────────────────────────────────────────────
#include <SYSTEM/LOADSAVE.H>

#include <SYSTEM/ADELINE.H>
#include <SYSTEM/FILES.H>
#include <SYSTEM/LIMITS.H>
#include <SYSTEM/LOGPRINT.H>

#include <stdlib.h>
#include <limits.h>
#include <string.h>

#if defined(__linux__) || defined(__APPLE__)
#define SAVE_KEEPS_LINKS
#include <sys/stat.h>
#define SAVE_PATH_MAX PATH_MAX // a link can lead to a longer path than the game's own
#else
#define SAVE_PATH_MAX ADELINE_MAX_PATH
#endif

//──────────────────────────────────────────────────────────────────────────
U32 Load(char *name, void *buffer) {
    S32 handle;
    U32 size;

    size = FileSize(name);
    if (!size)
        return 0;

    handle = OpenRead(name);
    if (handle) {
        size = Read(handle, buffer, size);
        Close(handle);
        return size;
    }
    return 0;
}
//──────────────────────────────────────────────────────────────────────────
S32 LoadSize(char *name, void *buffer, S32 size) {
    S32 handle;
    S32 maxsize, sizeread, sizetoread;

    maxsize = FileSize(name);
    if (!maxsize)
        return (0);

    handle = OpenRead(name);
    if (handle) {
        sizetoread = ade_min(maxsize, size);
        sizeread = Read(handle, buffer, sizetoread);
        Close(handle);
        if (sizeread < sizetoread) {
            if (sizeread < maxsize) {
                // error reading
                sizeread = (S32)INT_MIN; /* min 32-bit int; avoid LONG_MIN on LP64 */
            }
        } else {
            if (maxsize > size) {
                // file too large by...
                sizeread -= maxsize;
            }
        }
        return (sizeread);
    }
    return (0);
}
//──────────────────────────────────────────────────────────────────────────
U32 Save(char *name, void *buffer, U32 size) {
    S32 handle;
    U32 written = 0;

    handle = OpenWrite(name);
    if (handle) {
        written = Write(handle, buffer, size);
        Close(handle);
    } else {
        LogPrintf("Warning: Unable to save game to file '%s'\n", name);
    }

    return (written == size);
}

//──────────────────────────────────────────────────────────────────────────
S32 SaveReplace(const char *name, void *buffer, U32 size) {
    char temp[SAVE_PATH_MAX];
    size_t folder;
    S32 handle;
#ifdef SAVE_KEEPS_LINKS
    /* A save linked to a file elsewhere (a synced folder) stays a link: that file is replaced. */
    char real[SAVE_PATH_MAX];
    struct stat old;
    const int existed = realpath(name, real) != NULL && stat(real, &old) == 0;

    if (existed)
        name = real;
#endif
    folder = strlen(name);

    /* A file the player made read-only stays, though a rename could replace it. */
    if (FileSize(name)) {
        handle = OpenReadWrite(name);
        if (!handle)
            return FALSE;
        Close(handle);
    }

    while (folder && name[folder - 1] != '/' && name[folder - 1] != '\\')
        folder--;
    if (folder + sizeof SAVE_TEMP_NAME > sizeof temp)
        return FALSE;
    memcpy(temp, name, folder);
    strcpy(temp + folder, SAVE_TEMP_NAME);

    if (Save(temp, buffer, size)) {
#ifdef SAVE_KEEPS_LINKS
        if (existed)
            chmod(temp, old.st_mode & 0777);
#endif
        if (CommitFileAtomic(temp, name))
            return TRUE;
    }
    Delete(temp);
    return FALSE;
}

//──────────────────────────────────────────────────────────────────────────
