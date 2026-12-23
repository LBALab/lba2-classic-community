/* Host test: the save folder as a list (SOURCES/SAVELIST.CPP), over files in a folder of its own.
 * A save here is a file whose text is its name; an empty one is no save. */
#include "COMMON.H"
#include "DIRECTORIES.H"
#include "SAVEGAME.H"
#include "SAVELIST.H"

#include <SYSTEM/FILES.H>
#include <SYSTEM/STRING.H>

#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#endif

#define DIR_NAME TEST_TMP_DIR "/saves_for_the_list/"

void GetSavePath(char *out, U16 size, const char *name) { snprintf(out, size, DIR_NAME "%s", name ? name : ""); }

S32 ReadSaveName(const char *path, char *name) {
    FILE *f = fopen(path, "rb");
    if (!f)
        return FALSE;
    const size_t n = fread(name, 1, MAX_SIZE_PLAYER_NAME, f);
    fclose(f);
    name[n] = 0;
    return n > 0;
}

/* STRING.CPP's, which needs the platform layer to link; the names here are plain ASCII. */
char *ade_strcasestr(const char *haystack, const char *needle) {
    for (; *haystack; haystack++)
        if (!strncasecmp(haystack, needle, strlen(needle)))
            return (char *)haystack;
    return NULL;
}

static int Failures;
static void Check(bool ok, const char *what) {
    if (ok)
        return;
    printf("FAIL: %s\n", what);
    Failures++;
}
static void CheckText(const char *got, const char *want) {
    if (!strcmp(got, want))
        return;
    printf("FAIL: '%s', not '%s'\n", got, want);
    Failures++;
}

static const char *PathOf(const char *file) {
    static char path[ADELINE_MAX_PATH];
    GetSavePath(path, ADELINE_MAX_PATH, file);
    return path;
}
static void Put(const char *file, const char *name) {
    FILE *f = fopen(PathOf(file), "wb");
    if (!f) {
        Check(false, "a test file cannot be written");
        return;
    }
    fputs(name, f);
    fclose(f);
}

int main(void) {
    char file[32], name[32];
#ifdef _WIN32
    _mkdir(DIR_NAME);
#else
    mkdir(DIR_NAME, 0755);
#endif
    /* what a run cut short left */
    SaveList_Read();
    while (SaveList_Count() && SaveList_Delete(0)) {
    }
    remove(PathOf(AUTOSAVE_FILENAME));

    Check(SaveList_Read() == 0 && !SaveList_HasAutosave(), "an empty folder has saves");
    CheckText(SaveList_Shown(0), "");
    CheckText(SaveList_Path(-1), "");

    Put("b.lba", "twinsen");
    Put("a.LBA", "Twinsen");
    Put("empty.lba", "");
    Put("notes.txt", "Notes");
    Put(CURRENTSAVE_FILENAME, "Current");
    Put(AUTOSAVE_FILENAME, "AUTOSAVE");
    Put("c.lba", "Citadel Island - 2026-05-17 14-30-00");
    Put("d.lba", "Desert Island - 2026-05-17 14-30-01");
    Put("e.lba", "Desert Island - 2026-05-17 14-30-44");
    Put("f.lba", "2026-05-17 14-30-00");
    Check(SaveList_Read() == 6, "the named saves are not the six there are");

    /* by name; two of one name by file, each its own */
    CheckText(SaveList_Name(0), "2026-05-17 14-30-00");
    CheckText(SaveList_Path(4), PathOf("a.LBA"));
    CheckText(SaveList_Path(5), PathOf("b.lba"));
    CheckText(SaveList_Name(-1), "AUTOSAVE");
    Check(SaveList_Find("TWINSEN", PathOf("b.lba")) == 5, "the save in that file is not the one found");
    Check(SaveList_Find("Twinsen", "elsewhere") == -1, "a name two saves have was taken for one of them");
    Check(SaveList_Find("2026-05-17 14-30-00", "elsewhere") == 0, "a name alone finds no save");
    Check(SaveList_Find("Zoe", PathOf("b.lba")) == -1 && SaveList_Find("", "") == -1, "no such name was found");

    /* an automatic name is shorter in the list, but not where two would read the same */
    CheckText(SaveList_Shown(0), "2026-05-17 14-30-00");
    CheckText(SaveList_Shown(1), "Citadel Island 2026-05-17 14-30");
    CheckText(SaveList_Name(1), "Citadel Island - 2026-05-17 14-30-00");
    CheckText(SaveList_Shown(2), "Desert Island - 2026-05-17 14-30-01");
    CheckText(SaveList_Shown(3), "Desert Island - 2026-05-17 14-30-44");

    /* deleting takes that file and no other */
    Check(!SaveList_Delete(-1) && !SaveList_Delete(6), "what is not a named save was deleted");
    Check(SaveList_Delete(3) && !FileSize(PathOf("e.lba")), "the save's file is still there");
    CheckText(SaveList_Shown(2), "Desert Island 2026-05-17 14-30");
    Check(SaveList_Delete(3) && !FileSize(PathOf("a.LBA")) && FileSize(PathOf("b.lba")), "the wrong one of two went");
    remove(PathOf("b.lba"));
    Check(!SaveList_Delete(3) && SaveList_Count() == 4, "a file that cannot be deleted left the list");

    /* no limit */
    for (int i = 0; i < 300; i++) {
        snprintf(file, sizeof file, "many%d.lba", i);
        snprintf(name, sizeof name, "Many %03d", i);
        Put(file, name);
    }
    Check(SaveList_Read() == 303, "300 more saves are not all listed");
    CheckText(SaveList_Name(302), "Many 299");

    while (SaveList_Count() && SaveList_Delete(0)) {
    }
    remove(PathOf(AUTOSAVE_FILENAME));
    remove(PathOf(CURRENTSAVE_FILENAME));
    remove(PathOf("empty.lba"));
    remove(PathOf("notes.txt"));
    if (Failures)
        return 1;
    printf("PASS: the save list\n");
    return 0;
}
