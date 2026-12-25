/* Host test: the save folder as a list (SOURCES/SAVELIST.CPP), over files in a folder of its own.
 * A save here is a file whose text is its name, and after a '|' its scene number; an empty one is
 * no save. */
#include "COMMON.H"
#include "DIRECTORIES.H"
#include "MESSAGE.H"
#include "SAVEGAME.H"
#include "SAVELIST.H"

#include <POLYGON/POLY.H> /* Struc_Point, in HOLO.H */
#include "HOLO.H"

#include <SYSTEM/FILES.H>
#include <SYSTEM/STRING.H>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <utime.h>
#ifdef _WIN32
#include <direct.h>
#endif

#define DIR_NAME TEST_TMP_DIR "/saves_for_the_list/"

void GetSavePath(char *out, U16 size, const char *name) { snprintf(out, size, DIR_NAME "%s", name ? name : ""); }

S32 ReadSaveName(const char *path, char *name, S32 *cube) {
    FILE *f = fopen(path, "rb");
    if (!f)
        return FALSE;
    const size_t n = fread(name, 1, MAX_SIZE_PLAYER_NAME, f);
    fclose(f);
    name[n] = 0;
    char *scene = strchr(name, '|');
    *cube = scene ? atoi(scene + 1) : -1;
    if (scene)
        *scene = 0;
    return n > 0;
}

/* The holomap's table and texts: islands 0, 2, 3 and 5 with their texts 500, 520, 530 and 550. */
enum { SCHOOL = 27,   /* on island 2, with a name of its own, 525 */
       STREET = 42,   /* on island 0, with none */
       MOON = 113,    /* on island 3, with none */
       LONG = 60,     /* on island 0, with a name longer than any the game has */
       UNNAMED = 70,  /* on island 5, whose text is not in the file */
       NOWHERE = 230, /* past the last scene the table knows */
};
T_ARROW TabArrow[MAX_OBJECTIF + MAX_CUBE];
static int HoloMapReads, DialFile;
static void Arrow(int arrow, int mess, int island) {
    TabArrow[arrow].Mess = mess;
    TabArrow[arrow].Island = (U8)island;
}
void InitHoloMap() {
    HoloMapReads++;
    for (int i = 0; i < MAX_OBJECTIF + MAX_CUBE; i++)
        Arrow(i, -1, 255);
    Arrow(0, 500, 0);
    Arrow(2, 520, 2);
    Arrow(3, 530, 3);
    Arrow(5, 550, 5);
    Arrow(MAX_OBJECTIF + SCHOOL, 525, 2);
    Arrow(MAX_OBJECTIF + STREET, -1, 0);
    Arrow(MAX_OBJECTIF + MOON, -1, 3);
    Arrow(MAX_OBJECTIF + LONG, 599, 0);
    Arrow(MAX_OBJECTIF + UNNAMED, -1, 5);
}
void InitDial(S32 file) { DialFile = file; }
static bool InFrench;
char *GetMultiText(S32 text, char *dst) {
    const char *found = NULL;
    if (DialFile != 2)
        return NULL;
    switch (text) {
    case 500:
        found = InFrench ? "Ile de la Citadelle." : "Citadel Island.";
        break;
    case 520:
        found = "White Leaf Desert.";
        break;
    case 525:
        found = "School of Magic.";
        break;
    case 530:
        found = "Smaragd-Mond"; /* some have no period */
        break;
    case 599:
        memset(dst, 'x', MULTI_TEXT_MAX - 1);
        dst[MULTI_TEXT_MAX - 1] = 0;
        return dst;
    }
    if (!found)
        return NULL;
    strcpy(dst, found);
    return dst;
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
static void PutAt(const char *file, const char *name, time_t written) {
    struct utimbuf t;
    Put(file, name);
    t.actime = t.modtime = written;
    Check(utime(PathOf(file), &t) == 0, "a file's time cannot be set");
}
static const char *When(int i, const char *pattern) {
    static char when[32];
    SaveList_When(i, pattern, when, sizeof when);
    return when;
}
static void CheckSave(int i, const char *shown, const char *place, const char *when) {
    CheckText(SaveList_Shown(i), shown);
    CheckText(SaveList_Place(i), place);
    CheckText(When(i, "YYYY-MM-DD hh:mm"), when);
}

/* Where a save was made, and when, whatever its name is. */
static void TestPlaceAndTime(void) {
    const time_t written = 1784824327; /* 2026-07-23 16:32:07 UTC, 11:32 five hours west */
    char when[32], small[8];

    PutAt("01.lba", "A|27", written);
    PutAt("02.lba", "B|42", written);
    PutAt("03.lba", "C|113", written);
    PutAt("04.lba", "D|-5", written);
    PutAt("05.lba", "E|255", written);
    PutAt("06.lba", "F|2147483647", written);
    PutAt("07.lba", "G|230", written);
    PutAt("08.lba", "H|70", written);
    PutAt("09.lba", "I|60", written);
    PutAt("10.lba", "J|27", 0);
    PutAt("11.lba", "K - 2026-05-17 14-30-00|27", written);
    PutAt("12.lba", "L - 2026-05-17 14-30-00|230", written);
    PutAt("13.lba", "2026-05-17 14-30-00|113", written);
    PutAt("14.lba", "M - 2026-05-17 14-30-10|42", written);
    PutAt("15.lba", "M - 2026-05-17 14-30-20|42", written);
    PutAt(AUTOSAVE_FILENAME, "AUTOSAVE|113", written);
    Check(SaveList_Read() == 15, "the saves with a scene are not the fifteen there are");
    Check(DialFile == 0, "the menus' texts are not back");

    CheckSave(0, "Smaragd-Mond", "Smaragd-Mond", "2026-05-17 14:30");
    /* the scene's own name, else its island's */
    CheckSave(1, "A", "School of Magic", "2026-07-23 11:32");
    CheckSave(2, "B", "Citadel Island", "2026-07-23 11:32");
    CheckSave(3, "C", "Smaragd-Mond", "2026-07-23 11:32");
    CheckSave(-1, "AUTOSAVE", "Smaragd-Mond", "2026-07-23 11:32");
    /* a scene number no scene has, and one without a name */
    for (int i = 4; i <= 8; i++)
        CheckText(SaveList_Place(i), "");
    CheckSave(4, "D", "", "2026-07-23 11:32");
    Check(strlen(SaveList_Place(9)) == 63, "a long name was not cut to its room");
    /* a file with no time */
    CheckSave(10, "J", "School of Magic", "");
    /* an automatic name: the island's, and the time in the name, not the file's */
    CheckSave(11, "White Leaf Desert", "School of Magic", "2026-05-17 14:30");
    CheckText(SaveList_Name(11), "K - 2026-05-17 14-30-00");
    CheckSave(12, "L 2026-05-17 14-30", "", "2026-05-17 14:30");
    CheckSave(13, "M - 2026-05-17 14-30-10", "Citadel Island", "2026-05-17 14:30");
    CheckSave(14, "M - 2026-05-17 14-30-20", "Citadel Island", "2026-05-17 14:30");
    /* no save */
    CheckSave(15, "", "", "");

    /* every language's own order, and no more than the room there is */
    CheckText(When(1, "DD/MM/YYYY hh:mm"), "23/07/2026 11:32");
    CheckText(When(1, "DD.MM.YYYY hh:mm"), "23.07.2026 11:32");
    CheckText(When(1, "D M Y h m YYY"), "D M Y h m YYY");
    CheckText(When(1, ""), "");
    memset(small, '#', sizeof small);
    SaveList_When(1, "YYYY-MM-DD hh:mm", small, 7);
    Check(!strcmp(small, "2026-0") && small[7] == '#', "a date was not cut to its room");
    SaveList_When(1, "MM", when, 1);
    CheckText(when, "");

    /* the language of the texts at the last read, and the table read once for it all */
    InFrench = true;
    SaveList_Read();
    CheckText(SaveList_Place(2), "Ile de la Citadelle");
    InFrench = false;
    Check(HoloMapReads == 1, "the holomap's table was read again, and what the player has seen lost");
    while (SaveList_Count() && SaveList_Delete(0)) {
    }
    remove(PathOf(AUTOSAVE_FILENAME));
}

int main(void) {
    char file[32], name[32];
#ifdef _WIN32
    _mkdir(DIR_NAME);
    _putenv("TZ=EST5");
    _tzset();
#else
    mkdir(DIR_NAME, 0755);
    setenv("TZ", "EST5", 1);
    tzset();
#endif
    /* what a run cut short left */
    SaveList_Read();
    while (SaveList_Count() && SaveList_Delete(0)) {
    }
    remove(PathOf(AUTOSAVE_FILENAME));

    Check(SaveList_Read() == 0 && !SaveList_HasAutosave(), "an empty folder has saves");
    CheckText(SaveList_Shown(0), "");
    CheckText(SaveList_Path(-1), "");
    Check(HoloMapReads == 0, "the holomap's table was read for no save");
    TestPlaceAndTime();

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

    /* with no scene, an automatic name is shorter in the list, but not where two would read the same */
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
