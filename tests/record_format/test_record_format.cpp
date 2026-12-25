/* Host test: the text header of a recording.
 *
 * The header is what makes a recording self-describing, and a reader that gets a field
 * wrong does not fail loudly: it replays against the wrong bindings, or reloads a
 * snapshot it should not, or starts from a clock one step out. Every one of those
 * surfaces hundreds of ticks later as a state mismatch with no obvious cause, which is
 * the expensive way to find a parser bug.
 *
 * What this pins, and why each one is here rather than assumed:
 *
 *   - The binding round trip, which is the property a portable recording rests on: a
 *     table written and read back is the same table. A binding line is one pair per
 *     slot and runs past 380 characters, which is longer than a header-line buffer is
 *     likely to assume, so the truncation cases are checked as carefully as the
 *     success one. A writer that silently emits a short table produces a file that
 *     parses cleanly into different bindings.
 *
 *   - That a short table is refused rather than half-read. A partial binding table is
 *     not a partial answer, it is a different set of bindings, and the slots left
 *     behind would keep whatever the caller's array happened to hold.
 *
 *   - That a field reader stops at its own line. The values are found by key rather
 *     than by position, so nothing structurally stops a short binding line from
 *     reading on into the next field, and a path value has to keep its spaces while
 *     stopping at its newline.
 *
 *   - That a reader leaves its output alone when the key is absent, which is what lets
 *     a caller pre-set a default and is the difference between an old recording
 *     replaying with sane defaults and one replaying with zeroes.
 *
 *   - That no prefix of a snapshot chunk reads as a whole one. A recording carries the
 *     savegames it starts and ends at inside itself, written by a process that can be
 *     killed at any byte, and a half-written savegame that still parses is worse than
 *     one that is missing: the replay starts from a state the session never reached.
 *
 * The field readers exist at all because the hand-written form they replaced,
 * sscanf(strstr(hdr, "setup.reloaded=") + 15, ...), carries the key's length as a
 * literal that has to be recounted whenever the key is renamed. The offset test below
 * is what makes that impossible to get wrong again.
 */
#include <cstdio>
#include <cstring>

#include <SYSTEM/ADELINE_TYPES.H>

#include "INPUT_BINDINGS.H"
#include "RECORD_FORMAT.H"

static int fails = 0;

#define CHECK(cond, ...)                                    \
    do {                                                    \
        if (!(cond)) {                                      \
            std::fprintf(stderr, "%s:%d: FAIL: ", __FILE__, \
                         __LINE__);                         \
            std::fprintf(stderr, __VA_ARGS__);              \
            std::fprintf(stderr, "\n");                     \
            fails++;                                        \
        }                                                   \
    } while (0)

namespace {

/* A table with a different value in every cell, so a round trip that shifts, drops or
   duplicates a slot cannot come back looking correct. */
void FillDistinct(T_DEF_KEY *tab, S32 slots) {
    for (S32 i = 0; i < slots; i++) {
        tab[i].Key1 = (U32)(1000 + i * 2);
        tab[i].Key2 = (U32)(1001 + i * 2);
    }
}

int Same(const T_DEF_KEY *a, const T_DEF_KEY *b, S32 slots) {
    for (S32 i = 0; i < slots; i++) {
        if (a[i].Key1 != b[i].Key1 || a[i].Key2 != b[i].Key2)
            return 0;
    }
    return 1;
}

void CheckBindingRoundTrip() {
    T_DEF_KEY src[MAX_INPUT_SLOTS], dst[MAX_INPUT_SLOTS];
    char line[1024];

    FillDistinct(src, MAX_INPUT_SLOTS);
    std::memset(dst, 0, sizeof dst);

    CHECK(RecFmt_WriteBindings(line, sizeof line, src, MAX_INPUT_SLOTS,
                               "bindings.keyboard=") == 1,
          "writing a full table must succeed");
    CHECK(RecFmt_ParseBindings(line, "bindings.keyboard=", dst, MAX_INPUT_SLOTS) == 1,
          "reading it back must succeed");
    CHECK(Same(src, dst, MAX_INPUT_SLOTS), "the table must survive the round trip");
}

/* The retail tables specifically, since those are what a real recording carries. */
void CheckRetailTablesRoundTrip() {
    T_DEF_KEY dst[MAX_INPUT_SLOTS];
    char line[1024];

    RestoreInput();

    CHECK(RecFmt_WriteBindings(line, sizeof line, DefKeys, MAX_INPUT_SLOTS,
                               "bindings.keyboard=") == 1,
          "the retail keyboard table must fit");
    std::memset(dst, 0, sizeof dst);
    CHECK(RecFmt_ParseBindings(line, "bindings.keyboard=", dst, MAX_INPUT_SLOTS) == 1,
          "and read back");
    CHECK(Same(DefKeys, dst, MAX_INPUT_SLOTS), "unchanged");

    CHECK(RecFmt_WriteBindings(line, sizeof line, GamepadKeys, MAX_INPUT_SLOTS,
                               "bindings.gamepad=") == 1,
          "the retail pad table must fit");
    std::memset(dst, 0, sizeof dst);
    CHECK(RecFmt_ParseBindings(line, "bindings.gamepad=", dst, MAX_INPUT_SLOTS) == 1,
          "and read back");
    CHECK(Same(GamepadKeys, dst, MAX_INPUT_SLOTS), "unchanged");
}

/* How long the line actually is, stated rather than assumed. A caller sizing a buffer
   from a guess is the bug this number exists to prevent. */
void CheckLineIsLongerThanAHeaderLineLooks() {
    T_DEF_KEY src[MAX_INPUT_SLOTS];
    char line[1024];

    FillDistinct(src, MAX_INPUT_SLOTS);
    CHECK(RecFmt_WriteBindings(line, sizeof line, src, MAX_INPUT_SLOTS,
                               "bindings.keyboard=") == 1,
          "must fit in 1024");
    CHECK(std::strlen(line) > 256,
          "a binding line is longer than 256 bytes (got %d); a reader sized for a "
          "short header line will cut it",
          (int)std::strlen(line));
}

/* Truncation is refused, not emitted. The failure this prevents is a file that parses
   cleanly into a table the player never had. */
void CheckTruncationIsRefused() {
    T_DEF_KEY src[MAX_INPUT_SLOTS];
    char small[64];

    FillDistinct(src, MAX_INPUT_SLOTS);
    CHECK(RecFmt_WriteBindings(small, sizeof small, src, MAX_INPUT_SLOTS,
                               "bindings.keyboard=") == 0,
          "a buffer too small for the table must be refused");

    /* Exactly too small for the trailing newline, which is the boundary a length
       comparison written after the fact tends to get wrong. */
    {
        T_DEF_KEY one[1];
        char buf[32];
        one[0].Key1 = 7;
        one[0].Key2 = 9;
        CHECK(RecFmt_WriteBindings(buf, sizeof buf, one, 1, "k=") == 1,
              "one pair fits in 32 bytes");
        CHECK(!std::strcmp(buf, "k=7:9\n"), "and reads exactly `k=7:9\\n`, got `%s`", buf);

        /* "k=7:9\n" is six characters plus the terminator. */
        CHECK(RecFmt_WriteBindings(buf, 7, one, 1, "k=") == 1, "seven bytes is enough");
        CHECK(RecFmt_WriteBindings(buf, 6, one, 1, "k=") == 0,
              "six is not, and must be refused rather than dropping the newline");
    }
}

/* A short table is a different table, so it is refused rather than half-applied. */
void CheckShortTableIsRefused() {
    T_DEF_KEY dst[MAX_INPUT_SLOTS];
    const char *hdr = "bindings.keyboard=1:2,3:4\n";

    std::memset(dst, 0xEE, sizeof dst);
    CHECK(RecFmt_ParseBindings(hdr, "bindings.keyboard=", dst, MAX_INPUT_SLOTS) == 0,
          "a table with two pairs must not satisfy a request for %d",
          (int)MAX_INPUT_SLOTS);
    CHECK(RecFmt_ParseBindings(hdr, "bindings.keyboard=", dst, 2) == 1,
          "but two pairs are exactly two slots");
    CHECK(dst[0].Key1 == 1 && dst[0].Key2 == 2 && dst[1].Key1 == 3 && dst[1].Key2 == 4,
          "and they are the two that were written");
}

/* The table stops at its own newline. Without the bound, a short line followed by
   another comma-bearing field reads on and returns a full table built partly from the
   next field's numbers, which is worse than failing. */
void CheckParseStopsAtTheLine() {
    T_DEF_KEY dst[4];
    /* Two pairs on the binding line and three on the next field, so a walk that runs
       past the newline finds exactly the four pairs it was asked for and returns
       success. Counts that do not add up to `slots` fail either way and so would not
       test the bound at all. */
    const char *hdr =
        "bindings.keyboard=1:2,3:4\n"
        "something.else=5:6,7:8,9:10\n";

    std::memset(dst, 0, sizeof dst);
    CHECK(RecFmt_ParseBindings(hdr, "bindings.keyboard=", dst, 4) == 0,
          "a two-pair line must not be completed from the field below it");
    CHECK(dst[2].Key1 == 0 && dst[3].Key1 == 0,
          "and nothing from that field may reach the table (got %u, %u)",
          (unsigned)dst[2].Key1, (unsigned)dst[3].Key1);
}

void CheckMissingBindingKey() {
    T_DEF_KEY dst[MAX_INPUT_SLOTS];
    CHECK(RecFmt_ParseBindings("other=1:2\n", "bindings.keyboard=", dst,
                               MAX_INPUT_SLOTS) == 0,
          "an absent key must not report success");
    CHECK(RecFmt_ParseBindings(NULL, "bindings.keyboard=", dst, MAX_INPUT_SLOTS) == 0,
          "and neither must a null header");
}

const char *kHeader =
    "LBA2REC 8\n"
    "engine=0.13.0-dev\n"
    "mode.headless=1\n"
    "mode.fixed_dt=16\n"
    "setup.island=2\n"
    "setup.cube=65\n"
    "setup.snapshot=/home/someone/my recordings/session.rec.lba\n"
    "setup.reloaded=0\n"
    "setup.reload_clock=0\n"
    "clock.timer_ref_hr=5347837\n";

void CheckFieldReaders() {
    U32 u = 0;
    S32 i = 0;
    char s[256];

    CHECK(RecFmt_ReadU32(kHeader, "clock.timer_ref_hr=", &u) == 1 && u == 5347837u,
          "clock baseline reads back (got %u)", (unsigned)u);
    CHECK(RecFmt_ReadInt(kHeader, "setup.reloaded=", &i) == 1 && i == 0,
          "reloaded reads back (got %d)", (int)i);
    CHECK(RecFmt_ReadInt(kHeader, "setup.cube=", &i) == 1 && i == 65,
          "cube reads back (got %d)", (int)i);
    CHECK(RecFmt_ReadStr(kHeader, "setup.snapshot=", s, sizeof s) == 1,
          "snapshot path reads back");
    CHECK(!std::strcmp(s, "/home/someone/my recordings/session.rec.lba"),
          "a path keeps its spaces and stops at the newline, got `%s`", s);
}

/* The value starts at strlen(key), which is the whole reason these readers exist.
   `mode.fixed_dt=` and `mode.fixed_timestep=` share a prefix, so a reader that
   searched for the shorter key and stepped a hand-counted distance would land inside
   the longer one's value. */
void CheckKeyLengthIsNotHandCounted() {
    const char *hdr =
        "mode.fixed_timestep=0\n"
        "mode.fixed_dt=16\n";
    S32 v = -1;

    CHECK(RecFmt_ReadInt(hdr, "mode.fixed_dt=", &v) == 1 && v == 16,
          "the step reads 16 even though a longer key shares its prefix (got %d)",
          (int)v);
    v = -1;
    CHECK(RecFmt_ReadInt(hdr, "mode.fixed_timestep=", &v) == 1 && v == 0,
          "and the longer key reads its own value (got %d)", (int)v);
}

/* An absent key leaves the caller's default in place. Zeroing it instead is how an
   older recording would start replaying from clock zero rather than from its own. */
void CheckAbsentKeyLeavesTheDefault() {
    U32 u = 4242;
    S32 i = -7;
    char s[16];

    std::strcpy(s, "keepme");
    CHECK(RecFmt_ReadU32(kHeader, "not.here=", &u) == 0 && u == 4242u,
          "an absent u32 leaves the default (got %u)", (unsigned)u);
    CHECK(RecFmt_ReadInt(kHeader, "not.here=", &i) == 0 && i == -7,
          "an absent int leaves the default (got %d)", (int)i);
    CHECK(RecFmt_ReadStr(kHeader, "not.here=", s, sizeof s) == 0 && !std::strcmp(s, "keepme"),
          "an absent string leaves the default (got `%s`)", s);
}

/* A value longer than the caller's buffer is refused. A cut path is a wrong path, and
   it would be used to reload a snapshot. */
void CheckOversizedValueIsRefused() {
    char small[8];
    std::strcpy(small, "keepme");
    CHECK(RecFmt_ReadStr(kHeader, "setup.snapshot=", small, sizeof small) == 0,
          "a path longer than the buffer must be refused");
    CHECK(!std::strcmp(small, "keepme"), "and must not have written a partial path");
}

void CheckNonNumericValue() {
    const char *hdr = "setup.cube=banana\n";
    S32 v = 5;
    CHECK(RecFmt_ReadInt(hdr, "setup.cube=", &v) == 0 && v == 5,
          "a value that is not a number must not report success (got %d)", (int)v);
}

/* The last line of a header may arrive without its newline. */
void CheckValueAtEndOfBuffer() {
    const char *hdr = "engine=0.13.0-dev\nsetup.cube=42";
    S32 v = 0;
    char s[64];
    CHECK(RecFmt_ReadInt(hdr, "setup.cube=", &v) == 1 && v == 42,
          "a trailing field with no newline still reads (got %d)", (int)v);
    CHECK(RecFmt_ReadStr(hdr, "setup.cube=", s, sizeof s) == 1 && !std::strcmp(s, "42"),
          "and so does its string form, got `%s`", s);
}

/* The chunk frame, which is what makes a one-file recording safe to write.
 *
 * A savegame in the stream is written by a process that may be killed at any byte of
 * it, and the failure that matters is not losing the snapshot: it is a snapshot that
 * survives half-written and still reads as a savegame. The engine's loader would take
 * it, and the replay would start from a state the session never had, which surfaces as
 * a divergence with no cause in it.
 *
 * So the property tested here is not the round trip. It is that no prefix of a complete
 * chunk is accepted as one. */

/* What a reader does with `n` bytes of what should be a chunk: head, payload, tail.
   Returns the payload length when the frame is whole, and 0 for every other answer. */
U32 ReadChunk(const U8 *buf, size_t n, U8 want) {
    U8 op = 0;
    U32 len = 0;

    if (!RecFmt_GetChunkHead(buf, n, &op, &len) || op != want)
        return 0;
    if (n < (size_t)REC_CHUNK_HEAD + len + REC_CHUNK_TAIL)
        return 0;
    if (!RecFmt_ChunkTailOk(buf + REC_CHUNK_HEAD + len, REC_CHUNK_TAIL, len))
        return 0;
    return len;
}

/* A frame around `len` bytes of payload, each byte different from its neighbours so a
   shifted read cannot come back looking right. */
size_t BuildChunk(U8 *out, size_t n, U8 op, U32 len) {
    size_t total = (size_t)REC_CHUNK_HEAD + len + REC_CHUNK_TAIL;
    U32 i;

    if (n < total)
        return 0;
    RecFmt_PutChunkHead(out, n, op, len);
    for (i = 0; i < len; i++)
        out[REC_CHUNK_HEAD + i] = (U8)(i * 7 + 1);
    RecFmt_PutChunkTail(out + REC_CHUNK_HEAD + len, REC_CHUNK_TAIL, len);
    return total;
}

void CheckChunkRoundTrip() {
    U8 buf[256];
    size_t total = BuildChunk(buf, sizeof buf, 0x70, 100);

    CHECK(total == (size_t)REC_CHUNK_HEAD + 100 + REC_CHUNK_TAIL,
          "a 100 byte payload frames to %u bytes", (unsigned)total);
    CHECK(ReadChunk(buf, total, 0x70) == 100, "a whole chunk reads back its length");
    CHECK(ReadChunk(buf, total, 0x71) == 0, "and only under the opcode it was written with");
}

/* The one that matters. A writer killed part way through leaves a prefix; every prefix
   has to be refused, including the ones that stop inside the tail. */
void CheckEveryTruncationIsRefused() {
    U8 buf[512];
    size_t total = BuildChunk(buf, sizeof buf, 0x70, 300);
    size_t cut;
    int accepted = 0;

    for (cut = 0; cut < total; cut++) {
        if (ReadChunk(buf, cut, 0x70) != 0) {
            CHECK(0, "a chunk cut to %u of %u bytes was accepted", (unsigned)cut,
                  (unsigned)total);
            accepted++;
        }
    }
    CHECK(accepted == 0, "%d truncations of a chunk read as whole", accepted);
    CHECK(ReadChunk(buf, total, 0x70) == 300,
          "and the whole one still reads, so the loop above was not vacuous");
}

/* A payload one byte short slides the tail forward, so the length no longer matches
   even though the magic is still somewhere in the buffer. Checking both halves is what
   catches it; checking the magic alone would not. */
void CheckShiftedTailIsRefused() {
    U8 buf[256];
    size_t total = BuildChunk(buf, sizeof buf, 0x70, 64);
    U8 shifted[256];

    /* Claim one byte fewer than was written, so the tail is read one byte early. Fewer
       rather than more on purpose: claiming more fails the size guard before the tail is
       looked at, and an assertion that never reaches the code it names is one that keeps
       passing when that code is deleted. This reaches the tail, though either half of it
       refuses the result; the case that pins the length half on its own is the damaged
       length below. */
    std::memcpy(shifted, buf, total);
    RecFmt_PutChunkHead(shifted, sizeof shifted, 0x70, 63);
    CHECK(ReadChunk(shifted, total, 0x70) == 0,
          "a length that does not match the payload is refused");

    std::memcpy(shifted, buf, total);
    shifted[total - 1] ^= 0xFF; /* the magic's top byte */
    CHECK(ReadChunk(shifted, total, 0x70) == 0, "a damaged magic is refused");

    std::memcpy(shifted, buf, total);
    shifted[REC_CHUNK_HEAD + 64] ^= 0xFF; /* the repeated length */
    CHECK(ReadChunk(shifted, total, 0x70) == 0, "a damaged length is refused");
}

/* A reader working backwards from the end of a file, which is how the end snapshot is
   told apart from the record stream in front of it. */
void CheckTailIsFoundFromTheEnd() {
    U8 buf[256];
    size_t total = BuildChunk(buf, sizeof buf, 0x71, 80);
    U32 len = 0;

    CHECK(RecFmt_ReadChunkTailLen(buf + total - REC_CHUNK_TAIL, REC_CHUNK_TAIL, &len) == 1 &&
              len == 80,
          "the trailer names its own length (got %u)", (unsigned)len);

    len = 0xABCD;
    CHECK(RecFmt_ReadChunkTailLen(buf, REC_CHUNK_TAIL, &len) == 0 && len == 0xABCD,
          "and reports nothing where there is no trailer, leaving the caller's value");
}

/* A buffer smaller than the frame is a caller bug, and the answer is a refusal rather
   than a write past the end of it. */
void CheckShortBuffersAreRefused() {
    U8 buf[16];
    U8 op = 0;
    U32 len = 0;

    CHECK(RecFmt_PutChunkHead(buf, REC_CHUNK_HEAD - 1, 0x70, 4) == 0,
          "a head does not fit in one byte less than it needs");
    CHECK(RecFmt_PutChunkTail(buf, REC_CHUNK_TAIL - 1, 4) == 0, "nor does a tail");
    CHECK(RecFmt_GetChunkHead(buf, REC_CHUNK_HEAD - 1, &op, &len) == 0,
          "and neither is read out of one");
    CHECK(RecFmt_ChunkTailOk(buf, REC_CHUNK_TAIL - 1, 4) == 0, "or checked in one");
}

/* A list known by position: what comes back is the values the line has, and how many. */
void CheckListRoundTrip() {
    const S32 src[5] = {0, -1, 2147483647, -2147483647 - 1, 42};
    S32 dst[8];
    char line[128];

    CHECK(RecFmt_WriteList(line, sizeof line, src, 5, "state.camera=") == 1, "a list that fits must be written");
    CHECK(std::strcmp(line, "state.camera=0,-1,2147483647,-2147483648,42\n") == 0, "as one line: %s", line);

    std::memset(dst, 0x55, sizeof dst);
    CHECK(RecFmt_ReadList(line, "state.camera=", dst, 8) == 5, "a reader that knows more values gets the five there are");
    CHECK(std::memcmp(src, dst, sizeof src) == 0, "unchanged");
    CHECK(dst[5] == 0x55555555, "and the sixth is left alone");

    std::memset(dst, 0x55, sizeof dst);
    CHECK(RecFmt_ReadList(line, "state.camera=", dst, 3) == 3, "a reader that knows fewer takes its own");
    CHECK(dst[2] == 2147483647 && dst[3] == 0x55555555, "and no more");

    CHECK(RecFmt_WriteList(line, 20, src, 5, "state.camera=") == 0, "a list that does not fit is refused");
    CHECK(RecFmt_WriteList(line, sizeof line, src, 0, "state.camera=") == 0, "and so is an empty one");
}

/* The camera's line, full of the longest numbers there are: it is read back whole by a reader of
   RECFMT_LINE_MAX characters, and that is all it has room for. */
void CheckCameraLineFits() {
    S32 src[RECFMT_CAMERA_MAX + 1], dst[RECFMT_CAMERA_MAX];
    char line[RECFMT_LINE_MAX];
    int i;

    for (i = 0; i <= RECFMT_CAMERA_MAX; i++)
        src[i] = -2147483647 - 1;

    CHECK(RecFmt_WriteList(line, sizeof line, src, RECFMT_CAMERA_MAX, "state.camera=") == 1,
          "%d of the longest numbers must fit a header line", RECFMT_CAMERA_MAX);
    CHECK(std::strlen(line) < sizeof line && line[std::strlen(line) - 1] == '\n', "with its newline");
    std::memset(dst, 0, sizeof dst);
    CHECK(RecFmt_ReadList(line, "state.camera=", dst, RECFMT_CAMERA_MAX) == RECFMT_CAMERA_MAX, "and read back");
    CHECK(std::memcmp(src, dst, sizeof dst) == 0, "unchanged");

    CHECK(RecFmt_WriteList(line, sizeof line, src, RECFMT_CAMERA_MAX + 1, "state.camera=") == 0,
          "one more has no room, and is refused rather than cut");
}

/* The lines behind it are numbers too, so a list that is cut or damaged must not be made
   whole out of them. */
void CheckBrokenListIsRefused() {
    S32 dst[4];

    CHECK(RecFmt_ReadList("state.fade=0\nstate.camera=1,2\n7,8\n", "state.camera=", dst, 4) == 2,
          "the list ends with its line");
    CHECK(RecFmt_ReadList("state.camera=1,\n7,8\n", "state.camera=", dst, 4) == 0, "a value missing at the end");
    CHECK(RecFmt_ReadList("state.camera=1,,3\n", "state.camera=", dst, 4) == 0, "a value missing in the middle");
    CHECK(RecFmt_ReadList("state.camera=\n7\n", "state.camera=", dst, 4) == 0, "no values at all");
    CHECK(RecFmt_ReadList("state.camera=1,x\n", "state.camera=", dst, 4) == 0, "something that is not a number");
    CHECK(RecFmt_ReadList("state.camera=1 2\n", "state.camera=", dst, 4) == 0, "or not a list");
    CHECK(RecFmt_ReadList("state.fade=0\n", "state.camera=", dst, 4) == 0, "and a file from before the line");
}

} // namespace

int main() {
    CheckBindingRoundTrip();
    CheckRetailTablesRoundTrip();
    CheckLineIsLongerThanAHeaderLineLooks();
    CheckTruncationIsRefused();
    CheckShortTableIsRefused();
    CheckParseStopsAtTheLine();
    CheckMissingBindingKey();
    CheckFieldReaders();
    CheckKeyLengthIsNotHandCounted();
    CheckAbsentKeyLeavesTheDefault();
    CheckOversizedValueIsRefused();
    CheckNonNumericValue();
    CheckValueAtEndOfBuffer();
    CheckChunkRoundTrip();
    CheckEveryTruncationIsRefused();
    CheckShiftedTailIsRefused();
    CheckTailIsFoundFromTheEnd();
    CheckShortBuffersAreRefused();
    CheckListRoundTrip();
    CheckCameraLineFits();
    CheckBrokenListIsRefused();

    if (fails == 0) {
        std::printf("test_record_format: all checks passed\n");
        return 0;
    }
    std::fprintf(stderr, "test_record_format: %d failure(s)\n", fails);
    return 1;
}
