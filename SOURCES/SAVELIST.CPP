#include "SAVELIST.H"

#include "COMMON.H"
#include "DIRECTORIES.H"
#include "MESSAGE.H"
#include "SAVEGAME.H"
#include "SAVENAME_VALIDATION.H"

#include <POLYGON/POLY.H> /* Struc_Point, in HOLO.H */
#include "HOLO.H"

#include <SYSTEM/FILES.H>
#include <SYSTEM/LIMITS.H>
#include <SYSTEM/STRING.H>

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

#define PLACE_SIZE 64 /* the longest is 35, in Portuguese */

typedef struct {
    char *path;
    char name[MAX_SIZE_PLAYER_NAME + 1];
    char shown[MAX_SIZE_PLAYER_NAME + 1];
    S32 cube;
    char island[PLACE_SIZE];
    char place[PLACE_SIZE];
    struct tm when; /* tm_mday 0: no date */
} T_SAVE_ENTRY;

static T_SAVE_ENTRY *Entries = NULL;
static S32 NbEntries = 0;
static S32 RoomEntries = 0;
static T_SAVE_ENTRY Autosave; /* path NULL: none */

/* " - 2026-05-17 14-30-00", at the end of an automatic name */
#define DASH_LEN 3
#define DATETIME_LEN 19
#define SECONDS_LEN 3

static S32 FillEntry(T_SAVE_ENTRY *e, const char *path, time_t written) {
    const struct tm *lt = written > 0 ? localtime(&written) : NULL;

    if (!ReadSaveName(path, e->name, &e->cube))
        return FALSE;
    memset(&e->when, 0, sizeof e->when);
    if (IsDatetimeReservedShape(e->name)) {
        sscanf(e->name + strlen(e->name) - DATETIME_LEN, "%d-%d-%d %d-%d", &e->when.tm_year, &e->when.tm_mon,
               &e->when.tm_mday, &e->when.tm_hour, &e->when.tm_min);
        e->when.tm_year -= 1900;
        e->when.tm_mon--;
    } else if (lt) {
        e->when = *lt;
    }
    e->path = (char *)malloc(strlen(path) + 1);
    if (!e->path)
        return FALSE;
    strcpy(e->path, path);
    strcpy(e->shown, e->name);
    return TRUE;
}

static void AddEntry(const char *path, time_t written) {
    if (NbEntries == RoomEntries) {
        const S32 room = RoomEntries ? RoomEntries * 2 : 32;
        T_SAVE_ENTRY *grown = (T_SAVE_ENTRY *)realloc(Entries, (size_t)room * sizeof(T_SAVE_ENTRY));
        if (!grown)
            return;
        Entries = grown;
        RoomEntries = room;
    }
    if (FillEntry(&Entries[NbEntries], path, written))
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
        if (!IsDatetimeReservedShape(e->name))
            continue;
        if ((i > 0 && SameToTheMinute(e->name, Entries[i - 1].name)) ||
            (i + 1 < NbEntries && SameToTheMinute(e->name, Entries[i + 1].name)))
            continue;
        if (e->island[0]) {
            strcpy(e->shown, e->island);
            continue;
        }
        if (len <= DASH_LEN + DATETIME_LEN)
            continue;
        /* " - " becomes " " */
        char *dash = e->shown + len - DATETIME_LEN - DASH_LEN;
        memmove(dash + 1, dash + DASH_LEN, DATETIME_LEN - SECONDS_LEN);
        dash[1 + DATETIME_LEN - SECONDS_LEN] = '\0';
    }
}

/* The holomap's name for `arrow`, an island or MAX_OBJECTIF + a scene; "" for none. Without the
   period most of them end in, as an automatic name has it (GAMEMENU.CPP MakeAutoSaveName). */
static void ArrowName(S32 arrow, char *out) {
    char text[MULTI_TEXT_MAX];
    size_t len;

    out[0] = '\0';
    if (TabArrow[arrow].Mess <= 0 || !GetMultiText(TabArrow[arrow].Mess, text))
        return;
    len = strlen(text);
    if (len > 0 && text[len - 1] == '.')
        text[len - 1] = '\0';
    snprintf(out, PLACE_SIZE, "%.*s", PLACE_SIZE - 1, text);
}

static void NamePlace(T_SAVE_ENTRY *e) {
    S32 island;

    e->island[0] = e->place[0] = '\0';
    if (e->cube < 0 || e->cube >= MAX_CUBE)
        return;
    island = TabArrow[MAX_OBJECTIF + e->cube].Island; /* 255 past the last scene */
    if (island >= MAX_ISLAND)
        return;
    ArrowName(island, e->island);
    ArrowName(MAX_OBJECTIF + e->cube, e->place);
    if (!e->place[0])
        strcpy(e->place, e->island);
}

/* The holomap's texts are file 2, loaded once for the whole list. Its table is read as a game starts
   (InitGame), and then holds what the player has seen, so it is read here only before the first one. */
static void NamePlaces(void) {
    if (!NbEntries && !Autosave.path)
        return;
    if (!TabArrow[0].Mess)
        InitHoloMap();
    InitDial(2);
    for (S32 i = 0; i < NbEntries; i++)
        NamePlace(&Entries[i]);
    if (Autosave.path)
        NamePlace(&Autosave);
    InitDial(0);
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
            AddEntry(path, st.st_mtime);
        }
        closedir(dir);
    }
    if (NbEntries > 1)
        qsort(Entries, (size_t)NbEntries, sizeof(T_SAVE_ENTRY), CompareEntries);

    GetSavePath(path, ADELINE_MAX_PATH, AUTOSAVE_FILENAME);
    if (stat(path, &st) == 0) {
        GetSavePath(path, ADELINE_MAX_PATH, AUTOSAVE_FILENAME); /* as above */
        FillEntry(&Autosave, path, st.st_mtime);
    }
    NamePlaces();
    ShowEntries();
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
const char *SaveList_Place(S32 i) {
    const T_SAVE_ENTRY *e = EntryAt(i);
    return e ? e->place : "";
}
void SaveList_When(S32 i, const char *pattern, char *out, size_t size) {
    static const char *const kMarks[5] = {"YYYY", "MM", "DD", "hh", "mm"};
    const T_SAVE_ENTRY *e = EntryAt(i);
    size_t n = 0;

    out[0] = '\0';
    if (!e || !e->when.tm_mday)
        return;
    const int numbers[5] = {e->when.tm_year + 1900, e->when.tm_mon + 1, e->when.tm_mday, e->when.tm_hour, e->when.tm_min};
    while (*pattern && n + 1 < size) {
        S32 m = 0;
        while (m < 5 && strncmp(pattern, kMarks[m], strlen(kMarks[m])))
            m++;
        if (m == 5) {
            out[n] = *pattern++;
            out[n + 1] = '\0';
        } else {
            const int len = (int)strlen(kMarks[m]);
            snprintf(out + n, size - n, "%0*d", len, numbers[m]);
            pattern += len;
        }
        n += strlen(out + n);
    }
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
