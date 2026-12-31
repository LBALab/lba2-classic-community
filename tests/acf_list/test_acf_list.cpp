/* Host test for the reader of the movie list (SOURCES/ACF_LIST.H), entry
 * RESS_ACFLIST of RESS.HQR: names separated by line ends, with nothing behind
 * the last one.
 *
 * LoadMalloc_HQR leaves the memory behind an entry as it was allocated, so every
 * list here stands in a block of letters: a reader that looks past the end finds
 * a name there, longer than any buffer. A guard behind the name's buffer shows a
 * name written past it.
 */

#include "ACF_LIST.H"

#include <cstdio>
#include <cstring>

static int failures = 0;

static const int NAME_SIZE = 13; /* PlayAllAcf's buffer: 8.3 and the zero */

/* Reads the whole list and checks the names against `want`, comma-separated. */
static void checkList(const char *what, const char *list, int size, const char *want) {
    char block[512];
    memset(block, 'A', sizeof(block));
    memcpy(block + 64, list, (size_t)size);
    block[sizeof(block) - 1] = 0;

    const char *pos = block + 64;
    const char *const end = pos + size;
    char got[256] = "";
    char name[NAME_SIZE + 4];

    for (int n = 0; n < 16; n++) {
        memset(name, '#', sizeof(name));
        if (!AcfList_Next(&pos, end, name, NAME_SIZE))
            break;
        if (memcmp(name + NAME_SIZE, "####", 4)) {
            std::printf("FAIL %s: a name was written past its buffer\n", what);
            failures++;
            return;
        }
        if (got[0])
            strcat(got, ",");
        strcat(got, name);
    }

    if (strcmp(got, want)) {
        std::printf("FAIL %s: got '%s', want '%s'\n", what, got, want);
        failures++;
    }
    if (pos != end) {
        std::printf("FAIL %s: stopped %d bytes from the end\n", what, (int)(end - pos));
        failures++;
    }
    /* Asked again at the end, it stays there. */
    if (AcfList_Next(&pos, end, name, NAME_SIZE) || pos != end) {
        std::printf("FAIL %s: a name after the last one\n", what);
        failures++;
    }
}

#define CHECK_LIST(what, list, want) checkList(what, list, (int)sizeof(list) - 1, want)

int main() {
    CHECK_LIST("as retail has it", "ASCENSEU.SMK\r\nBU.SMK\r\nBABY.SMK\r\n", "ASCENSEU.SMK,BU.SMK,BABY.SMK");
    CHECK_LIST("blank lines and spaces", "\r\n  BU.SMK \r\n\r\nBABY.SMK\r\n\r\n", "BU.SMK,BABY.SMK");
    CHECK_LIST("a DOS end of file", "BU.SMK\r\nBABY.SMK\r\n\x1a", "BU.SMK,BABY.SMK");
    CHECK_LIST("no line end behind the last", "BU.SMK\r\nBABY.SMK", "BU.SMK,BABY.SMK");
    CHECK_LIST("a name longer than its buffer", "ALONGMOVIENAME.SMK\r\nBU.SMK\r\n", "ALONGMOVIENA,BU.SMK");
    CHECK_LIST("nothing in it", "", "");
    CHECK_LIST("only line ends", "\r\n\r\n", "");

    if (failures) {
        std::printf("%d failure(s)\n", failures);
        return 1;
    }
    std::printf("acf_list: all checks passed\n");
    return 0;
}
