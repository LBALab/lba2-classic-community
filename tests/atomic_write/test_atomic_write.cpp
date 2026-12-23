// Host-only test for the atomic (crash-safe) write primitives in
// LIB386/SYSTEM/FILES.CPP: OpenWriteAtomic / CommitWriteAtomic /
// AbortWriteAtomic / WriteFileAtomic.
//
// The config writer (DefFileBufferWriteString) and the embedded-default writer
// rely on these so a crash, kill, or power loss mid-write can never leave the
// live config truncated or half-written. The central invariant under test:
// while an atomic write is in flight, the destination file still holds its old
// complete content -- it only ever flips to the new content at commit time, in
// one atomic rename.

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include <dirent.h>

#include <SYSTEM/ADELINE_TYPES.H>
#include <SYSTEM/FILES.H>
#include <SYSTEM/LOADSAVE.H>

#ifndef _WIN32
#include <csignal>
#include <sys/resource.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

// CHECK survives Release/NDEBUG (unlike <cassert>'s assert): this test does real
// file I/O and must hard-abort on a failed precondition rather than press on.
#define CHECK(cond)                                                     \
    do {                                                                \
        if (!(cond)) {                                                  \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, \
                         __LINE__, #cond);                              \
            std::abort();                                               \
        }                                                               \
    } while (0)

namespace {

// CWD-relative paths: CTest runs each test in its build directory, which is
// always writable, and this behaves identically on POSIX, MSYS2, and Windows.
const char *kPath = "test_atomic_write.tmp.cfg";
const char *kPrefix = "test_atomic_write.tmp.cfg"; // temp files start with this

void WriteRaw(const char *path, const std::string &contents) {
    FILE *f = std::fopen(path, "wb");
    CHECK(f != NULL);
    if (!contents.empty())
        std::fwrite(contents.data(), 1, contents.size(), f);
    std::fclose(f);
}

bool FileExists(const char *path) {
    FILE *f = std::fopen(path, "rb");
    if (f) {
        std::fclose(f);
        return true;
    }
    return false;
}

std::string ReadRaw(const char *path) {
    FILE *f = std::fopen(path, "rb");
    CHECK(f != NULL);
    std::fseek(f, 0, SEEK_END);
    long n = std::ftell(f);
    CHECK(n >= 0);
    std::fseek(f, 0, SEEK_SET);
    std::string out((size_t)n, '\0');
    if (n > 0)
        CHECK(std::fread(&out[0], 1, (size_t)n, f) == (size_t)n);
    std::fclose(f);
    return out;
}

// Count temp scratch files the atomic writer may have left in the CWD. A clean
// commit/abort must leave none: names look like "<final>.tmp.<pid>.<n>".
int CountTempFiles() {
    int count = 0;
    DIR *d = opendir(".");
    CHECK(d != NULL);
    struct dirent *e;
    const std::string needle = std::string(kPrefix) + ".tmp.";
    while ((e = readdir(d)) != NULL) {
        if (std::strncmp(e->d_name, needle.c_str(), needle.size()) == 0)
            ++count;
    }
    closedir(d);
    return count;
}

void CleanUp() {
    std::remove(kPath);
    // Sweep any stray temp files so a failing run does not poison the next.
    DIR *d = opendir(".");
    if (!d)
        return;
    struct dirent *e;
    const std::string needle = std::string(kPrefix) + ".tmp.";
    while ((e = readdir(d)) != NULL) {
        if (std::strncmp(e->d_name, needle.c_str(), needle.size()) == 0)
            std::remove(e->d_name);
    }
    closedir(d);
}

} // namespace

int main() {
    CleanUp();

    // ── Test 1: WriteFileAtomic round-trips a whole buffer ──────────────────
    {
        const std::string data = "hello\r\nworld\r\n";
        CHECK(WriteFileAtomic(kPath, data.data(), (U32)data.size()) == 1);
        CHECK(ReadRaw(kPath) == data);
        CHECK(CountTempFiles() == 0); // no scratch left behind
    }

    // ── Test 2: WriteFileAtomic replaces existing content atomically ────────
    {
        WriteRaw(kPath, "OLD-CONTENT-THAT-MUST-VANISH");
        const std::string data = "NEW";
        CHECK(WriteFileAtomic(kPath, data.data(), (U32)data.size()) == 1);
        const std::string after = ReadRaw(kPath);
        CHECK(after == "NEW");
        CHECK(after.find("OLD") == std::string::npos);
        CHECK(CountTempFiles() == 0);
    }

    // ── Test 3: incremental Open/Write*/Commit concatenates fragments ───────
    // This is the shape DefFileBufferWriteString uses: one open, several Write
    // calls splicing around the changed key, one commit.
    {
        std::remove(kPath);
        S32 h = OpenWriteAtomic(kPath);
        CHECK(h != 0);
        CHECK(Write(h, "aaa", 3) == 3);
        CHECK(Write(h, "bbb", 3) == 3);
        CHECK(Write(h, "ccc", 3) == 3);
        CHECK(CommitWriteAtomic(h) == 1);
        CHECK(ReadRaw(kPath) == "aaabbbccc");
        CHECK(CountTempFiles() == 0);
    }

    // ── Test 4: the in-flight target keeps its OLD content until commit ─────
    // The whole point of the exercise. With plain OpenWrite the target would be
    // truncated to zero the instant it opened; here it must stay intact, byte
    // for byte, right up until the commit flips it in one step.
    {
        const std::string oldContent = "ORIGINAL-COMPLETE-CONFIG\r\n";
        WriteRaw(kPath, oldContent);

        S32 h = OpenWriteAtomic(kPath);
        CHECK(h != 0);
        CHECK(Write(h, "PARTIAL", 7) == 7);

        // Mid-write: a concurrent reader (or a crash recovery on next launch)
        // still sees the complete old file, never the partial new one.
        CHECK(ReadRaw(kPath) == oldContent);

        CHECK(Write(h, "-REST\r\n", 7) == 7);
        CHECK(CommitWriteAtomic(h) == 1);
        CHECK(ReadRaw(kPath) == "PARTIAL-REST\r\n");
        CHECK(CountTempFiles() == 0);
    }

    // ── Test 5: Abort discards the write, leaving the target untouched ──────
    {
        const std::string oldContent = "KEEP-ME\r\n";
        WriteRaw(kPath, oldContent);

        S32 h = OpenWriteAtomic(kPath);
        CHECK(h != 0);
        CHECK(Write(h, "throwaway", 9) == 9);
        AbortWriteAtomic(h);

        CHECK(ReadRaw(kPath) == oldContent); // unchanged
        CHECK(CountTempFiles() == 0);        // temp dropped
    }

    // ── Test 6: Abort on a never-existing target leaves none behind ─────────
    {
        std::remove(kPath);
        S32 h = OpenWriteAtomic(kPath);
        CHECK(h != 0);
        CHECK(Write(h, "data", 4) == 4);
        AbortWriteAtomic(h);
        CHECK(!FileExists(kPath)); // never created
        CHECK(CountTempFiles() == 0);
    }

    // ── Test 7: WriteFileAtomic handles a zero-byte buffer ──────────────────
    {
        CHECK(WriteFileAtomic(kPath, "", 0) == 1);
        CHECK(ReadRaw(kPath).empty());
        CHECK(CountTempFiles() == 0);
    }

    // ── Test 8: Commit/Abort on a bogus handle are safe no-ops ──────────────
    {
        CHECK(CommitWriteAtomic(0) == 0);
        CHECK(CommitWriteAtomic(424242) == 0); // unknown handle
        AbortWriteAtomic(0);                   // must not crash
        AbortWriteAtomic(424242);              // must not crash
    }

    // ── Test 9: more concurrent writers than slots; slots recycle ───────────
    // Four atomic writes can be in flight at once (ATOMIC_WRITE_SLOTS). A fifth
    // open while four are open must fail cleanly; after committing them, opening
    // succeeds again (no slot leak).
    {
        const char *paths[5] = {
            "test_atomic_write.tmp.cfg.a",
            "test_atomic_write.tmp.cfg.b",
            "test_atomic_write.tmp.cfg.c",
            "test_atomic_write.tmp.cfg.d",
            "test_atomic_write.tmp.cfg.e",
        };
        S32 h[5];
        for (int i = 0; i < 4; i++) {
            h[i] = OpenWriteAtomic(paths[i]);
            CHECK(h[i] != 0);
            CHECK(Write(h[i], "x", 1) == 1);
        }
        // Fifth concurrent open exceeds the slot table -> clean failure.
        h[4] = OpenWriteAtomic(paths[4]);
        CHECK(h[4] == 0);

        for (int i = 0; i < 4; i++)
            CHECK(CommitWriteAtomic(h[i]) == 1);

        // Slots freed: opening again now works.
        S32 again = OpenWriteAtomic(paths[4]);
        CHECK(again != 0);
        CHECK(Write(again, "y", 1) == 1);
        CHECK(CommitWriteAtomic(again) == 1);

        for (int i = 0; i < 5; i++) {
            CHECK(ReadRaw(paths[i]).size() == 1);
            std::remove(paths[i]);
        }
    }

    // ── SaveReplace: a save that cannot be finished leaves the old one ──────
    {
        std::string data(20000, 's');
        std::remove(SAVE_TEMP_NAME);
        std::remove(kPath);
        CHECK(SaveReplace(kPath, &data[0], (U32)data.size())); // a new one
        CHECK(ReadRaw(kPath) == data);
        data.assign(300, 't');
        CHECK(SaveReplace(kPath, &data[0], (U32)data.size())); // over it
        CHECK(ReadRaw(kPath) == data);
        CHECK(!FileExists(SAVE_TEMP_NAME));
        CHECK(!SaveReplace("no-such-folder/a.LBA", &data[0], (U32)data.size()));
        WriteRaw(SAVE_TEMP_NAME, std::string(9000, 'x')); // one a crash left: the next save writes over it
        CHECK(SaveReplace(kPath, &data[0], (U32)data.size()));
        CHECK(ReadRaw(kPath) == data);
        CHECK(!FileExists(SAVE_TEMP_NAME));
        // Where a rename will not replace a file, the old one steps aside.
        WriteRaw(SAVE_TEMP_NAME, "new");
        CHECK(RenameAside(SAVE_TEMP_NAME, kPath) == 0);
        CHECK(ReadRaw(kPath) == "new" && !FileExists(SAVE_TEMP_NAME));
        CHECK(!FileExists(ASIDE_NAME));
        CHECK(RenameAside("no-such-file", kPath) != 0); // and comes back
        CHECK(ReadRaw(kPath) == "new" && !FileExists(ASIDE_NAME));
        CHECK(SaveReplace(kPath, &data[0], (U32)data.size()));
#if defined(__linux__) || defined(__APPLE__)
        // A linked save stays a link, and the file it names keeps its permissions.
        const char *link = "test_atomic_write.tmp.cfg.link";
        struct stat st;
        std::remove(link);
        CHECK(chmod(kPath, 0640) == 0 && symlink(kPath, link) == 0);
        std::string linked(500, 'l');
        CHECK(SaveReplace(link, &linked[0], (U32)linked.size()));
        CHECK(lstat(link, &st) == 0 && S_ISLNK(st.st_mode));
        CHECK(ReadRaw(kPath) == linked);
        CHECK(stat(kPath, &st) == 0 && (st.st_mode & 0777) == 0640);
        std::remove(link);
        // ... also when its real path is longer than the game's own can be.
        std::string deep = "test_atomic_write.dir";
        std::vector<std::string> folders;
        for (int i = 0; i < 3; i++) {
            CHECK(mkdir(deep.c_str(), 0700) == 0 || errno == EEXIST);
            folders.push_back(deep);
            deep += "/" + std::string(150, (char)('a' + i));
        }
        const std::string far = folders.back() + "/a.LBA";
        WriteRaw(far.c_str(), "old");
        CHECK(symlink(far.c_str(), link) == 0);
        CHECK(SaveReplace(link, &linked[0], (U32)linked.size()));
        CHECK(ReadRaw(far.c_str()) == linked);
        std::remove(link);
        std::remove(far.c_str());
        while (!folders.empty()) {
            rmdir(folders.back().c_str());
            folders.pop_back();
        }
        CHECK(SaveReplace(kPath, &data[0], (U32)data.size()));
#endif
#ifndef _WIN32
        // The disk fills half way: a file may grow to 8000 bytes and no more.
        struct rlimit was, small;
        CHECK(getrlimit(RLIMIT_FSIZE, &was) == 0);
        small = was;
        small.rlim_cur = 8000;
        std::signal(SIGXFSZ, SIG_IGN);
        std::string big(20000, 'b');
        CHECK(setrlimit(RLIMIT_FSIZE, &small) == 0);
        const S32 replaced = SaveReplace(kPath, &big[0], (U32)big.size());
        const std::string kept = ReadRaw(kPath);
        const bool left = FileExists(SAVE_TEMP_NAME);
        const U32 plain = Save((char *)kPath, &big[0], (U32)big.size()); // the control: Save loses it
        const std::string lost = ReadRaw(kPath);
        CHECK(setrlimit(RLIMIT_FSIZE, &was) == 0);
        CHECK(!replaced && !left);
        CHECK(kept == data);
        CHECK(!plain && lost != data);
#endif
    }

    CleanUp();
    std::printf("test_atomic_write: all checks passed\n");
    return 0;
}
