#include "SAVELIST.H"

#include "COMMON.H"
#include "DIRECTORIES.H"
#include "SAVEGAME.H"
#include "SAVENAME_VALIDATION.H"

#include <SYSTEM/FILES.H>
#include <SYSTEM/LIMITS.H>
#include <SYSTEM/STRING.H>

#include <dirent.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

typedef struct {
    char *path;
    char name[MAX_SIZE_PLAYER_NAME + 1];
    char shown[MAX_SIZE_PLAYER_NAME + 1];
} T_SAVE_ENTRY;

static T_SAVE_ENTRY *Entries = NULL;
static S32 NbEntries = 0;
static S32 RoomEntries = 0;
static T_SAVE_ENTRY Autosave; /* path NULL: none */

/* " - 2026-05-17 14-30-00", at the end of an automatic name */
#define DASH_LEN 3
#define DATETIME_LEN 19
#define SECONDS_LEN 3

static S32 FillEntry(T_SAVE_ENTRY *e, const char *path) {
    if (!ReadSaveName(path, e->name))
        return FALSE;
    e->path = (char *)malloc(strlen(path) + 1);
    if (!e->path)
        return FALSE;
    strcpy(e->path, path);
    strcpy(e->shown, e->name);
    return TRUE;
}

static void AddEntry(const char *path) {
    if (NbEntries == RoomEntries) {
        const S32 room = RoomEntries ? RoomEntries * 2 : 32;
        T_SAVE_ENTRY *grown = (T_SAVE_ENTRY *)realloc(Entries, (size_t)room * sizeof(T_SAVE_ENTRY));
        if (!grown)
            return;
        Entries = grown;
        RoomEntries = room;
    }
    if (FillEntry(&Entries[NbEntries], path))
        NbEntries++;
}

static int CompareEntries(const void *a, const void *b) {
    const T_SAVE_ENTRY *x = (const T_SAVE_ENTRY *)a, *y = (const T_SAVE_ENTRY *)b;
    const int byname = strcasecmp(x->name, y->name);
    return byname ? byname : strcmp(x->path, y->path);
}

/* Shortened, the two would read the same. */
static S32 SameToTheMinute(const char *a, const char *b) {
    const size_t len = strlen(a);
    return len == strlen(b) && IsDatetimeReservedShape(b) && !strncasecmp(a, b, len - SECONDS_LEN);
}

static void ShowEntries(void) {
    for (S32 i = 0; i < NbEntries; i++) {
        T_SAVE_ENTRY *e = &Entries[i];
        const size_t len = strlen(e->name);

        strcpy(e->shown, e->name);
        if (len <= DASH_LEN + DATETIME_LEN || !IsDatetimeReservedShape(e->name))
            continue;
        if ((i > 0 && SameToTheMinute(e->name, Entries[i - 1].name)) ||
            (i + 1 < NbEntries && SameToTheMinute(e->name, Entries[i + 1].name)))
            continue;
        /* " - " becomes " " */
        char *dash = e->shown + len - DATETIME_LEN - DASH_LEN;
        memmove(dash + 1, dash + DASH_LEN, DATETIME_LEN - SECONDS_LEN);
        dash[1 + DATETIME_LEN - SECONDS_LEN] = '\0';
    }
}

S32 SaveList_Read(void) {
    char path[ADELINE_MAX_PATH];
    struct dirent *file;
    struct stat st;
    DIR *dir;

    for (S32 i = 0; i < NbEntries; i++)
        free(Entries[i].path);
    NbEntries = 0;
    free(Autosave.path);
    Autosave.path = NULL;

    GetSavePath(path, ADELINE_MAX_PATH, NULL);
    dir = opendir(path);
    if (dir != NULL) {
        while ((file = readdir(dir)) != NULL) {
            /* The files today's list takes (PlayerGameList) */
            if (ade_strcasestr(file->d_name, ".LBA") == NULL ||
                ade_strcasestr(file->d_name, AUTOSAVE_FILENAME) != NULL ||
                ade_strcasestr(file->d_name, CURRENTSAVE_FILENAME) != NULL)
                continue;
            GetSavePath(path, ADELINE_MAX_PATH, file->d_name);
            if (stat(path, &st) != 0 || !S_ISREG(st.st_mode))
                continue;
            GetSavePath(path, ADELINE_MAX_PATH, file->d_name); /* Wine's stat can change it (PlayerGameList) */
            AddEntry(path);
        }
        closedir(dir);
    }
    if (NbEntries > 1)
        qsort(Entries, (size_t)NbEntries, sizeof(T_SAVE_ENTRY), CompareEntries);
    ShowEntries();

    GetSavePath(path, ADELINE_MAX_PATH, AUTOSAVE_FILENAME);
    if (ExistsFileOrDir(path))
        FillEntry(&Autosave, path);
    return NbEntries;
}

S32 SaveList_Count(void) { return NbEntries; }
S32 SaveList_HasAutosave(void) { return Autosave.path != NULL; }

static const T_SAVE_ENTRY *EntryAt(S32 i) {
    if (i < 0)
        return Autosave.path ? &Autosave : NULL;
    return i < NbEntries ? &Entries[i] : NULL;
}
const char *SaveList_Path(S32 i) {
    const T_SAVE_ENTRY *e = EntryAt(i);
    return e ? e->path : "";
}
const char *SaveList_Name(S32 i) {
    const T_SAVE_ENTRY *e = EntryAt(i);
    return e ? e->name : "";
}
const char *SaveList_Shown(S32 i) {
    const T_SAVE_ENTRY *e = EntryAt(i);
    return e ? e->shown : "";
}

S32 SaveList_Find(const char *name, const char *path) {
    S32 found = -1, same = 0;
    if (!name[0])
        return -1;
    for (S32 i = 0; i < NbEntries; i++) {
        if (strcasecmp(Entries[i].name, name))
            continue;
        if (!strcmp(Entries[i].path, path))
            return i;
        found = i;
        same++;
    }
    return same == 1 ? found : -1;
}

S32 SaveList_Delete(S32 i) {
    if (i < 0 || i >= NbEntries || !Delete(Entries[i].path))
        return FALSE;
    free(Entries[i].path);
    memmove(&Entries[i], &Entries[i + 1], (size_t)(NbEntries - i - 1) * sizeof(T_SAVE_ENTRY));
    NbEntries--;
    ShowEntries();
    return TRUE;
}
