/**
 * Host tests for AddDirIfNot, the one place every user-writable folder is made.
 *
 * The last case is why this is a host test and not only a fixture. The first
 * component of an absolute Windows path is a drive spec, and `C:` names the
 * current directory *of drive C*, so creating a folder while the process sits
 * on another drive, or on that drive's root, goes through path handling nothing
 * else here reaches. A process can move itself, so one drive is enough: from the
 * volume root, `C:` resolves to `C:\`, which cannot be created.
 *
 * The fixture beside this (tests/automation/test_user_dirs.sh) cannot stand in
 * for it. It needs retail game data and a display, so no workflow runs it, and
 * the folder it hands the engine comes from mktemp: on the build's own drive,
 * spelt with forward slashes. This runs in ctest -L host_quick, Windows PR job
 * included.
 *
 * GetSavePath is here for its answer, the name a save is written under: a path cut
 * on the way names another file, which the load menu then does not list.
 */

#include <SYSTEM/ADELINE_TYPES.H>
#include <SYSTEM/FILES.H>
#include <SYSTEM/LIMITS.H>

#include "DIRECTORIES.H"

#ifdef _WIN32
#include <direct.h>
#include <windows.h>
#include <cerrno>
#else
#include <sys/stat.h>
#include <unistd.h>
#endif

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <sys/stat.h>

static int g_failures = 0;

static void check(bool cond, const char *what) {
    if (!cond) {
        printf("FAIL: %s\n", what);
        g_failures++;
    }
}

static bool is_dir(const char *path) {
    struct stat st;
    return stat(path, &st) == 0 && (st.st_mode & S_IFMT) == S_IFDIR;
}

#ifdef _WIN32

static bool make_temp_dir(char *out, size_t out_sz) {
    char base[MAX_PATH];
    if (GetTempPathA(sizeof(base), base) == 0) {
        return false;
    }
    for (int i = 0; i < 256; ++i) {
        snprintf(out, out_sz, "%slba2dirs_%lu_%d", base, (unsigned long)GetCurrentProcessId(), i);
        if (_mkdir(out) == 0) {
            return true;
        }
        if (errno != EEXIST) {
            return false;
        }
    }
    return false;
}

static int mkdir_portable(const char *p) { return _mkdir(p); }
static int rmdir_portable(const char *p) { return _rmdir(p); }
static int chdir_portable(const char *p) { return _chdir(p); }
static char *getcwd_portable(char *buf, size_t sz) { return _getcwd(buf, (int)sz); }

/* The root of the drive `path` is on, which is a directory that always exists and
   is never the one being created. `C:` alone would mean "wherever this process is
   on drive C", which is the whole point being tested. */
static void volume_root_of(const char *path, char *out, size_t out_sz) {
    if (path[0] != '\0' && path[1] == ':') {
        snprintf(out, out_sz, "%c:\\", path[0]);
    } else {
        snprintf(out, out_sz, "\\"); /* a UNC path: its own root is the best available */
    }
}

#else

static bool make_temp_dir(char *out, size_t out_sz) {
    if (snprintf(out, out_sz, "/tmp/lba2dirs_XXXXXX") >= (int)out_sz) {
        return false;
    }
    return mkdtemp(out) != NULL;
}

static int mkdir_portable(const char *p) { return mkdir(p, 0755); }
static int rmdir_portable(const char *p) { return rmdir(p); }
static int chdir_portable(const char *p) { return chdir(p); }
static char *getcwd_portable(char *buf, size_t sz) { return getcwd(buf, sz); }

static void volume_root_of(const char *path, char *out, size_t out_sz) {
    (void)path;
    snprintf(out, out_sz, "/");
}

#endif

/* The platform's own separator, because that is what every caller passes: the
   paths come from GetSavePath and friends, which append with it. */
#ifdef _WIN32
#define SEP "\\"
#else
#define SEP "/"
#endif

/* The longest path Windows opens, MAX_PATH less its terminator, and the longest user
   folder that leaves room in it for `save` and a name. Windows makes no folder longer
   than 247. */
static const size_t LONGEST_FILE = 259;
static const size_t LONG_USER_DIR = 240; /* its trailing separator included */

/* A save in a folder as deep as Windows goes: the path GetSavePath answers is whole, and
   the file is there under that name. */
static void check_save_in_a_long_folder(const char *root) {
    const std::string game = std::string(root) + SEP "game" SEP;
    const std::string marker = game + Directories_GetResMarker();
    const std::string user = std::string(root) + SEP + std::string(LONG_USER_DIR - 2 - strlen(root), 'u') + SEP;
    const std::string save = user + "save" SEP;
    const std::string name = std::string(LONGEST_FILE - save.size() - 4, 's') + ".lba";
    const std::string want = save + name;
    check(user.size() == LONG_USER_DIR && want.size() == LONGEST_FILE, "the long save path is not the length it is meant to be");

    /* Folders by the system's own call, so what is under test is the path alone. */
    mkdir_portable(game.c_str());
    mkdir_portable(user.c_str());
    mkdir_portable(save.c_str());
    FILE *f = fopen(marker.c_str(), "wb");
    if (f != NULL) {
        fclose(f);
    }
    if (!is_dir(user.c_str()) || f == NULL) {
        check(false, "could not make the long folders to test in");
        return;
    }

    char got[ADELINE_MAX_PATH] = "";
    InitDirectories(user.c_str(), game.c_str(), user.c_str(), "", 0);
    GetSavePath(got, sizeof got, name.c_str());
    if (want != got) {
        printf("FAIL: the path of a save, %u characters, came back as %u: %s\n",
               (unsigned)want.size(), (unsigned)strlen(got), got);
        g_failures++;
    }
    f = fopen(got, "wb");
    check(f != NULL, "could not write a save at the path GetSavePath gave");
    if (f != NULL) {
        fclose(f);
    }
    check(ExistsFileOrDir(want.c_str()) != 0, "the save is not in the folder under its own name");
    EndDirectories();

    remove(got);
    remove(marker.c_str());
    rmdir_portable(save.c_str());
    rmdir_portable(user.c_str());
    rmdir_portable(game.c_str());
}

int main(void) {
    char root[ADELINE_MAX_PATH];
    if (!make_temp_dir(root, sizeof root)) {
        printf("FAIL: could not make a temp directory to test in\n");
        return 1;
    }

    /* Nested, and with a trailing separator, which is the shape every caller
       passes: the paths come from GetSavePath and friends, which end with one. */
    char nested[ADELINE_MAX_PATH];
    check(snprintf(nested, sizeof nested, "%s" SEP "save" SEP "shoot" SEP, root) < (int)sizeof nested, "the test path does not fit in nested");
    check(AddDirIfNot(nested) != 0, "AddDirIfNot reported failure creating a nested path");
    check(is_dir(nested), "the nested path was not created");

    char parent[ADELINE_MAX_PATH];
    check(snprintf(parent, sizeof parent, "%s" SEP "save", root) < (int)sizeof parent, "the test path does not fit in parent");
    check(is_dir(parent), "the missing parent was not created");

    /* Idempotent: a folder already there is success, not a failure to report. */
    check(AddDirIfNot(nested) != 0, "AddDirIfNot failed on a directory that already exists");

    /* A name taken by a file is the one failure that never reaches SDL, and the
       caller has to be able to tell it from success. */
    char taken[ADELINE_MAX_PATH];
    check(snprintf(taken, sizeof taken, "%s" SEP "afile", root) < (int)sizeof taken, "the test path does not fit in taken");
    FILE *f = fopen(taken, "wb");
    check(f != NULL, "could not write the file that takes the name");
    if (f != NULL) {
        fclose(f);
    }
    check(AddDirIfNot(taken) == 0, "AddDirIfNot claimed a file was a directory");

    check_save_in_a_long_folder(root);

    /* The case the fixture cannot reach here. From the root of the volume the
       folder is going on, the first component of its absolute path resolves to a
       directory that cannot be created, and a create has to get past that to the
       component that matters. */
    char here[ADELINE_MAX_PATH];
    char volume[ADELINE_MAX_PATH];
    char fromroot[ADELINE_MAX_PATH];
    if (getcwd_portable(here, sizeof here) == NULL) {
        printf("FAIL: could not read the current directory\n");
        return 1;
    }
    volume_root_of(root, volume, sizeof volume);
    check(snprintf(fromroot, sizeof fromroot, "%s" SEP "recordings" SEP, root) < (int)sizeof fromroot, "the test path does not fit in fromroot");
    check(chdir_portable(volume) == 0, "could not move to the volume root to test from");
    check(AddDirIfNot(fromroot) != 0, "AddDirIfNot failed when run from the volume root");
    check(is_dir(fromroot), "the folder was not created when run from the volume root");
    check(chdir_portable(here) == 0, "could not move back out of the volume root");

    if (g_failures == 0) {
        printf("OK: directory creation, from a fresh folder and from the volume root, and a save in a long folder\n");
    }
    return (g_failures == 0) ? 0 : 1;
}
