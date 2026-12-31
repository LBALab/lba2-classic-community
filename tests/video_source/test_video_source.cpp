#include "../test_harness.h"
#include "VIDEO_SOURCE.H"
#include <SYSTEM/FILES.H>
#include <SYSTEM/LE.H>
#include <algorithm>
#include <cstdarg>
#include <cstdlib>
#include <cstring>
#include <vector>

static std::vector<U8> archiveBytes, movieBytes;
static size_t filePosition, bytesRead, largestRead;
static int openHandles, errorLogs;
static size_t maxRead = (size_t)-1, failAt = (size_t)-1;
static bool missingFile;

extern "C" S32 OpenRead(const char *) {
    if (missingFile)
        return 0;
    ++openHandles;
    filePosition = 0;
    return 1;
}
extern "C" S32 Close(S32) {
    --openHandles;
    return 0;
}
extern "C" S32 Read(S32, void *out, U32 bytes) {
    if (filePosition >= failAt)
        return -1;
    size_t n = std::min((size_t)bytes, archiveBytes.size() - filePosition);
    n = std::min(n, std::min(maxRead, failAt - filePosition));
    if (n)
        memcpy(out, &archiveBytes[filePosition], n);
    filePosition += n;
    bytesRead += n;
    largestRead = std::max(largestRead, n);
    return (S32)n;
}
extern "C" S32 Seek(S32, S32 offset, ESeekOrigin origin) {
    long long base = origin == SEEK_FROM_START ? 0 : origin == SEEK_FROM_END ? (long long)archiveBytes.size()
                                                                             : (long long)filePosition;
    long long pos = base + offset;
    if (pos < 0 || pos > (long long)archiveBytes.size())
        return -1;
    filePosition = (size_t)pos;
    return (S32)pos;
}
extern "C" void Log_Error(const char *, ...) { ++errorLogs; }

static void u32(std::vector<U8> &out, U32 value) {
    for (int i = 0; i < 4; ++i)
        out.push_back((U8)(value >> (8 * i)));
}
struct Bits {
    std::vector<U8> data;
    size_t position = 0;
    void put(U32 value, int count) {
        for (int i = 0; i < count; ++i, ++position) {
            if (position / 8 == data.size())
                data.push_back(0);
            data[position / 8] |= ((value >> i) & 1) << (position % 8);
        }
    }
    void tree(U32 value) {
        put(1, 1);
        for (int shift = 0; shift <= 8; shift += 8) {
            put(1, 1);
            put(0, 1);
            put(value >> shift, 8);
            put(0, 1);
        }
        put(0xFFFF, 16);
        put(0xFFFE, 16);
        put(0xFFFD, 16);
        put(0, 1);
        put(0, 1);
    }
};

static void fixture(unsigned frames, unsigned chunkBytes = 36) {
    Bits trees;
    for (int i = 0; i < 4; ++i)
        trees.tree(i == 3 ? 0x0103 : 0);
    movieBytes.clear();
    u32(movieBytes, 0x324B4D53); // SMK2
    u32(movieBytes, 320);
    u32(movieBytes, 200);
    u32(movieBytes, frames);
    u32(movieBytes, 67);
    u32(movieBytes, 0);
    for (int i = 0; i < 7; ++i)
        u32(movieBytes, i == 0 || i == 3 ? 8 : 0);
    u32(movieBytes, (U32)trees.data.size());
    for (int i = 0; i < 4; ++i)
        u32(movieBytes, 0);
    for (int i = 0; i < 7; ++i)
        u32(movieBytes, i == 0 || i == 3 ? 0x40000000 | 22050 : 0);
    u32(movieBytes, 0);
    for (unsigned i = 0; i < frames; ++i)
        u32(movieBytes, chunkBytes | 1);
    movieBytes.insert(movieBytes.end(), frames, 0x13);
    movieBytes.insert(movieBytes.end(), trees.data.begin(), trees.data.end());
    for (unsigned i = 0; i < frames; ++i) {
        size_t start = movieBytes.size();
        const U8 palette[] = {2, 0x80, (U8)(i % 64), (U8)((i * 3) % 64), (U8)((i * 7) % 64),
                              0xFF, 0xFD, 0};
        movieBytes.insert(movieBytes.end(), palette, palette + sizeof(palette));
        for (int track = 0; track < 2; ++track) {
            u32(movieBytes, 12);
            for (int sample = 0; sample < 8; ++sample)
                movieBytes.push_back((U8)(i * 17 + sample + track));
        }
        movieBytes.resize(start + chunkBytes, 0);
    }
    archiveBytes.clear();
    u32(archiveBytes, 8);
    u32(archiveBytes, (U32)movieBytes.size() + 18);
    u32(archiveBytes, (U32)movieBytes.size());
    u32(archiveBytes, (U32)movieBytes.size());
    archiveBytes.push_back(0);
    archiveBytes.push_back(0);
    archiveBytes.insert(archiveBytes.end(), movieBytes.begin(), movieBytes.end());
    filePosition = bytesRead = largestRead = 0;
    openHandles = errorLogs = 0;
    maxRead = failAt = (size_t)-1;
    missingFile = false;
}

static void compress(unsigned method, bool matches = true) {
    std::vector<U8> packed;
    size_t position = 0;
    while (position < movieBytes.size()) {
        size_t flagsAt = packed.size();
        packed.push_back(0);
        for (unsigned bit = 0; bit < 8 && position < movieBytes.size(); ++bit) {
            size_t length = 0, distance = 0;
            const unsigned distances[] = {1, 2, 3, 4, 8, 16, 31, 257, 4096};
            if (matches) {
                for (unsigned d : distances) {
                    if (d > position)
                        continue;
                    size_t n = 0;
                    while (n < method + 16 && position + n < movieBytes.size() &&
                           movieBytes[position + n] == movieBytes[position + n - d])
                        ++n;
                    if (n > length) {
                        length = n;
                        distance = d;
                    }
                    if (n == method + 16)
                        break;
                }
            }
            if (length >= method + 1) {
                U32 token = (U32)(((distance - 1) << 4) | (length - method - 1));
                packed.push_back((U8)token);
                packed.push_back((U8)(token >> 8));
                position += length;
            } else {
                packed[flagsAt] |= 1 << bit;
                packed.push_back(movieBytes[position++]);
            }
        }
    }
    archiveBytes.resize(18);
    WriteLE_U32(&archiveBytes[4], (U32)packed.size() + 18);
    WriteLE_U32(&archiveBytes[12], (U32)packed.size());
    WriteLE_U16(&archiveBytes[16], (U16)method);
    archiveBytes.insert(archiveBytes.end(), packed.begin(), packed.end());
}

static void compare_frame(smk expected, smk actual) {
    ASSERT_MEM_EQ(smk_get_video(expected), smk_get_video(actual), 320 * 200);
    ASSERT_MEM_EQ(smk_get_palette(expected), smk_get_palette(actual), 768);
    for (int track = 0; track < 7; ++track) {
        unsigned long size = smk_get_audio_size(expected, (unsigned char)track);
        ASSERT_EQ_UINT(size, smk_get_audio_size(actual, (unsigned char)track));
        if (size)
            ASSERT_MEM_EQ(smk_get_audio(expected, (unsigned char)track),
                          smk_get_audio(actual, (unsigned char)track), size);
    }
}

static void compare_movie(unsigned frames, S32 index = 0) {
    smk expected = smk_open_memory(&movieBytes[0], (unsigned long)movieBytes.size());
    smk actual = Video_OpenSource("VIDEO.HQR", index);
    ASSERT_TRUE(expected && actual);
    if (!expected || !actual)
        return;
    unsigned long ew, eh, ef, aw, ah, af;
    double et, at;
    smk_info_video(expected, &ew, &eh, NULL);
    smk_info_video(actual, &aw, &ah, NULL);
    smk_info_all(expected, NULL, &ef, &et);
    smk_info_all(actual, NULL, &af, &at);
    ASSERT_EQ_UINT(ew, aw);
    ASSERT_EQ_UINT(eh, ah);
    ASSERT_EQ_UINT(ef, af);
    ASSERT_TRUE(et == at);
    smk_enable_all(expected, 0xFF);
    smk_enable_all(actual, 0xFF);
    ASSERT_EQ_INT(smk_first(expected), smk_first(actual));
    ASSERT_EQ_UINT(1, smk_get_video(actual)[0]);
    for (unsigned i = 0; i < frames; ++i) {
        compare_frame(expected, actual);
        ASSERT_EQ_INT(smk_next(expected), smk_next(actual));
    }
    ASSERT_EQ_INT(smk_first(expected), smk_first(actual));
    compare_frame(expected, actual);
    ASSERT_EQ_INT(smk_seek_keyframe(expected, frames / 2), smk_seek_keyframe(actual, frames / 2));
    compare_frame(expected, actual);
    smk_close(expected);
    smk_close(actual);
    ASSERT_EQ_INT(0, openHandles);
    ASSERT_EQ_INT(0, errorLogs);
}

static void test_frames_audio_palette_and_rewind() {
    fixture(40);
    compare_movie(40);
}

static void test_compressed_sources_and_short_reads() {
    for (unsigned method = 1; method <= 2; ++method) {
        for (int matches = 0; matches <= 1; ++matches) {
            fixture(40, 4096);
            compress(method, matches != 0);
            maxRead = 17;
            compare_movie(40);
        }
    }
}

static void test_nonfirst_entry_and_stored_packed_size() {
    fixture(3);
    std::vector<U8> firstMovie = movieBytes;
    std::vector<U8> bank = archiveBytes;
    fixture(5);
    compress(2);
    WriteLE_U32(&bank[4], (U32)bank.size());
    bank.insert(bank.end(), archiveBytes.begin() + 8, archiveBytes.end());
    archiveBytes = bank;
    compare_movie(5, 1);
    movieBytes = firstMovie;
    WriteLE_U32(&archiveBytes[12], 0);
    compare_movie(3, 0);
}

static void test_open_does_not_read_whole_movie() {
    fixture(40, 65536);
    smk actual = Video_OpenSource("VIDEO.HQR", 0);
    ASSERT_TRUE(actual != NULL);
    ASSERT_TRUE(bytesRead <= 65536 + 32);
    ASSERT_TRUE(largestRead <= 65536);
    if (actual) {
        smk_enable_all(actual, 0xFF);
        ASSERT_TRUE(smk_first(actual) != SMK_ERROR);
        ASSERT_TRUE(bytesRead < movieBytes.size() / 4);
        smk_close(actual);
    }
    ASSERT_EQ_INT(0, openHandles);
}

static void test_compressed_open_and_first_frame_are_bounded() {
    for (unsigned method = 1; method <= 2; ++method) {
        fixture(40, 65536);
        compress(method);
        smk actual = Video_OpenSource("VIDEO.HQR", 0);
        ASSERT_TRUE(actual != NULL);
        ASSERT_TRUE(bytesRead < archiveBytes.size() / 4);
        ASSERT_TRUE(largestRead <= 4096);
        if (actual) {
            smk_enable_all(actual, 0xFF);
            ASSERT_TRUE(smk_first(actual) != SMK_ERROR);
            ASSERT_TRUE(bytesRead < archiveBytes.size() / 4);
            smk_close(actual);
        }
        ASSERT_EQ_INT(0, openHandles);
    }
}

static void test_failures_close_archive() {
    for (int scenario = 0; scenario < 11; ++scenario) {
        fixture(3);
        S32 index = 0;
        switch (scenario) {
        case 0:
            missingFile = true;
            break;
        case 1:
            index = -1;
            break;
        case 2:
            index = 2;
            break;
        case 3:
            archiveBytes.resize(3);
            break;
        case 4:
            WriteLE_U32(&archiveBytes[0], 7);
            break;
        case 5:
            WriteLE_U32(&archiveBytes[8], 0);
            break;
        case 6:
            WriteLE_U16(&archiveBytes[16], 3);
            break;
        case 7:
            archiveBytes.pop_back();
            break;
        case 8:
            archiveBytes[18] = 0;
            break;
        case 9:
            WriteLE_U32(&archiveBytes[18 + 104], 0x7FFFFFFD);
            break;
        case 10:
            failAt = 24;
            break;
        }
        smk actual = Video_OpenSource("VIDEO.HQR", index);
        ASSERT_TRUE(actual == NULL);
        if (actual)
            smk_close(actual);
        ASSERT_EQ_INT(0, openHandles);
        ASSERT_TRUE(errorLogs > 0);
    }
}

static void test_invalid_compressed_data() {
    for (unsigned method = 1; method <= 2; ++method) {
        fixture(3);
        compress(method, false);
        archiveBytes.pop_back();
        WriteLE_U32(&archiveBytes[12], (U32)archiveBytes.size() - 18);
        smk actual = Video_OpenSource("VIDEO.HQR", 0);
        ASSERT_TRUE(actual == NULL);
        if (actual)
            smk_close(actual);
        ASSERT_EQ_INT(0, openHandles);
        ASSERT_TRUE(errorLogs > 0);

        fixture(3);
        archiveBytes.resize(21, 0);
        WriteLE_U32(&archiveBytes[12], 3);
        WriteLE_U16(&archiveBytes[16], (U16)method);
        memset(&archiveBytes[18], 0, 3);
        actual = Video_OpenSource("VIDEO.HQR", 0);
        ASSERT_TRUE(actual == NULL);
        if (actual)
            smk_close(actual);
        ASSERT_EQ_INT(0, openHandles);
        ASSERT_TRUE(errorLogs > 0);
    }
}

static void test_playback_read_failure() {
    fixture(4, 65536);
    smk actual = Video_OpenSource("VIDEO.HQR", 0);
    ASSERT_TRUE(actual != NULL);
    if (!actual)
        return;
    smk_enable_all(actual, 0xFF);
    ASSERT_TRUE(smk_first(actual) != SMK_ERROR);
    failAt = filePosition;
    ASSERT_EQ_INT(SMK_ERROR, smk_next(actual));
    smk_close(actual);
    ASSERT_EQ_INT(0, openHandles);
    ASSERT_TRUE(errorLogs > 0);
}

static void test_filepointer_api_compatibility() {
    for (int mode = 0; mode <= 1; ++mode) {
        fixture(3);
        FILE *file = tmpfile();
        ASSERT_TRUE(file != NULL);
        if (!file)
            return;
        ASSERT_EQ_UINT(movieBytes.size(), fwrite(&movieBytes[0], 1, movieBytes.size(), file));
        rewind(file);
        smk actual = smk_open_filepointer(file, mode == 0 ? SMK_MODE_DISK : SMK_MODE_MEMORY);
        smk expected = smk_open_memory(&movieBytes[0], (unsigned long)movieBytes.size());
        ASSERT_TRUE(actual && expected);
        if (!actual || !expected)
            return;
        smk_enable_all(actual, 0xFF);
        smk_enable_all(expected, 0xFF);
        ASSERT_EQ_INT(smk_first(expected), smk_first(actual));
        compare_frame(expected, actual);
        smk_close(actual);
        smk_close(expected);
    }
}

static void test_randomized_movie_sizes_and_compression() {
    U32 state = 0xDEADBEEF;
    for (int round = 0; round < 30; ++round) {
        state = state * 1103515245u + 12345u;
        unsigned frames = 1 + ((state >> 16) & 31);
        state = state * 1103515245u + 12345u;
        unsigned chunkBytes = 36 + (((state >> 16) & 1023) * 4);
        fixture(frames, chunkBytes);
        if (round % 3)
            compress(round % 3);
        if (round % 4 == 0)
            maxRead = 1;
        compare_movie(frames);
    }
}

struct CallbackSource {
    size_t position;
    int closes;
    bool failSeek;
};

static size_t callback_read(void *userdata, void *out, size_t bytes) {
    CallbackSource *source = (CallbackSource *)userdata;
    size_t n = std::min(bytes, movieBytes.size() - source->position);
    if (n)
        memcpy(out, &movieBytes[source->position], n);
    source->position += n;
    return n;
}
static int callback_seek(void *userdata, long offset, int origin) {
    CallbackSource *source = (CallbackSource *)userdata;
    if (source->failSeek)
        return -1;
    long base = origin == SEEK_SET ? 0 : origin == SEEK_CUR ? (long)source->position
                                                            : (long)movieBytes.size();
    long position = base + offset;
    if (position < 0 || (size_t)position > movieBytes.size())
        return -1;
    source->position = (size_t)position;
    return 0;
}
static long callback_tell(void *userdata) {
    return (long)((CallbackSource *)userdata)->position;
}
static void callback_close(void *userdata) {
    ++((CallbackSource *)userdata)->closes;
}

static void test_source_seek_failure_status() {
    fixture(3);
    CallbackSource source = {0, 0, false};
    const smk_io io = {&source, callback_read, callback_seek, callback_tell, callback_close};
    smk actual = smk_open_stream(&io);
    ASSERT_TRUE(actual != NULL);
    if (!actual)
        return;
    ASSERT_EQ_INT(0, source.closes);
    smk_enable_all(actual, 0xFF);
    ASSERT_TRUE(smk_first(actual) != SMK_ERROR);
    source.failSeek = true;
    ASSERT_EQ_INT(SMK_ERROR, smk_next(actual));
    ASSERT_EQ_INT(SMK_ERROR, smk_first(actual));
    ASSERT_EQ_INT(SMK_ERROR, smk_seek_keyframe(actual, 1));
    smk_close(actual);
    ASSERT_EQ_INT(1, source.closes);
}

static U32 next_random(U32 &state) {
    state = state * 1103515245u + 12345u;
    return state >> 16;
}

/* One of a film's four trees: a path of its own for every value, some of them several bytes long,
   and three escape leaves for the values looked up last. */
struct TreeModel {
    struct Leaf {
        U16 value;
        int escape;
        std::vector<U8> path;
    };
    std::vector<U16> values;
    std::vector<Leaf> leaves;
    U16 recent[3];

    void build(Bits &out, U32 &state) {
        static const U16 escapes[3] = {0xFFFF, 0xFFFE, 0xFFFD};
        for (size_t i = 0; i < values.size() + 3; ++i) {
            Leaf leaf;
            leaf.escape = i < 3 ? (int)i : -1;
            leaf.value = i < 3 ? escapes[i] : values[i - 3];
            leaves.push_back(leaf);
        }
        for (size_t i = leaves.size() - 1; i > 0; --i)
            std::swap(leaves[i], leaves[next_random(state) % (i + 1)]);
        out.put(1, 1);
        for (int half = 0; half < 2; ++half) {
            out.put(1, 1);
            byte_tree(out, 0, 256);
            out.put(0, 1);
        }
        for (int i = 0; i < 3; ++i)
            out.put(escapes[i], 16);
        std::vector<U8> path;
        branch(out, state, 0, leaves.size(), path);
        out.put(0, 1);
    }
    /* Code any one value, by its own leaf or by an escape leaf that stands for it, and return it. */
    U16 write(Bits &out, U32 &state) {
        const U16 value = values[next_random(state) % values.size()];
        std::vector<size_t> ways;
        for (size_t i = 0; i < leaves.size(); ++i)
            if ((leaves[i].escape < 0 ? leaves[i].value : recent[leaves[i].escape]) == value)
                ways.push_back(i);
        const std::vector<U8> &path = leaves[ways[next_random(state) % ways.size()]].path;
        for (size_t i = 0; i < path.size(); ++i)
            out.put(path[i], 1);
        if (recent[0] != value) {
            recent[2] = recent[1];
            recent[1] = recent[0];
            recent[0] = value;
        }
        return value;
    }

  private:
    static void byte_tree(Bits &out, int first, int count) {
        out.put(count > 1, 1);
        if (count == 1) {
            out.put(first, 8);
            return;
        }
        byte_tree(out, first, count / 2);
        byte_tree(out, first + count / 2, count / 2);
    }
    void branch(Bits &out, U32 &state, size_t first, size_t count, std::vector<U8> &path) {
        out.put(count > 1, 1);
        if (count == 1) {
            for (int bit = 7; bit >= 0; --bit)
                out.put(leaves[first].value >> bit, 1);
            for (int bit = 15; bit >= 8; --bit)
                out.put(leaves[first].value >> bit, 1);
            leaves[first].path = path;
            return;
        }
        /* A lone leaf on one side as often as a split anywhere: that makes the long paths. */
        size_t left = next_random(state) % 2 ? 1 : count - 1;
        if (next_random(state) % 2)
            left = 1 + next_random(state) % (count - 1);
        path.push_back(0);
        branch(out, state, first, left, path);
        path.back() = 1;
        branch(out, state, first + left, count - left, path);
        path.pop_back();
    }
};

/* A picture's bits, and its pixels in the order the decoder writes them, each with the bits read by then. */
struct CodedPicture {
    struct Pixel {
        size_t bits, offset;
        U8 value;
    };
    Bits bits;
    std::vector<Pixel> pixels;

    void pixel(size_t offset, unsigned value) {
        const Pixel pixel = {bits.position, offset, (U8)value};
        pixels.push_back(pixel);
    }
    void draw(std::vector<U8> &picture, size_t limit) const {
        for (size_t i = 0; i < pixels.size(); ++i)
            if (pixels[i].bits <= limit)
                picture[pixels[i].offset] = pixels[i].value;
    }
};

static const unsigned codedWidth = 48, codedHeight = 32;

/* A silent film of made-up pictures with every kind of block of its version, '2' or '4'. */
static void coded_movie(char version, unsigned seed, unsigned frames, std::vector<CodedPicture> &pictures) {
    enum { MMAP,
           MCLR,
           FULL,
           TYPE };
    U32 state = seed;
    TreeModel trees[4];
    Bits treeBits;
    for (int i = 0; i < 600; ++i)
        trees[i % 3].values.push_back((U16)next_random(state));
    for (int i = 0; i < 40; ++i) {
        const U32 run = next_random(state) % 6, colour = next_random(state) & 0xFF;
        trees[TYPE].values.push_back((U16)(i % 4 | run << 2 | colour << 8));
    }
    for (int i = 0; i < 4; ++i)
        trees[i].build(treeBits, state);

    pictures.assign(frames, CodedPicture());
    for (unsigned frame = 0; frame < frames; ++frame) {
        CodedPicture &coded = pictures[frame];
        for (int i = 0; i < 4; ++i)
            memset(trees[i].recent, 0, sizeof(trees[i].recent));
        const unsigned across = codedWidth / 4, blocks = across * codedHeight / 4;
        for (unsigned block = 0; block < blocks;) {
            const U16 word = trees[TYPE].write(coded.bits, state);
            unsigned type = word & 3;
            if (type == 1 && version == '4') {
                static const unsigned types[3] = {1, 4, 5};
                type = types[next_random(state) % 3];
                coded.bits.put(type == 4, 1);
                if (type != 4)
                    coded.bits.put(type == 5, 1);
            }
            for (unsigned run = 0; run <= (word >> 2 & 63u) && block < blocks; ++run, ++block) {
                const size_t offset = (block / across * codedWidth + block % across) * 4;
                if (type == 2)
                    continue;
                if (type == 0) {
                    const U16 pair = trees[MCLR].write(coded.bits, state);
                    const U16 map = trees[MMAP].write(coded.bits, state);
                    for (int i = 0; i < 16; ++i)
                        coded.pixel(offset + i / 4 * codedWidth + i % 4, map >> i & 1 ? pair >> 8 : pair);
                    continue;
                }
                if (type == 3) {
                    for (int i = 0; i < 16; ++i)
                        coded.pixel(offset + i / 4 * codedWidth + i % 4, word >> 8);
                    continue;
                }
                /* A value is two pixels, the right half of the row first: on one row (1) or two (5).
                   In type 4 it is a whole row, each pixel doubled, on two rows. */
                const int rows = type == 1 ? 1 : 2, width = type == 4 ? 4 : 2;
                for (int y = 0; y < 4; y += rows)
                    for (int x = 4 - width; x >= 0; x -= width) {
                        const U16 pair = trees[FULL].write(coded.bits, state);
                        for (int i = 0; i < rows * width; ++i)
                            coded.pixel(offset + (y + i / width) * codedWidth + x + i % width,
                                        i % width >= width / 2 ? pair >> 8 : pair);
                    }
            }
        }
        coded.bits.data.resize((coded.bits.data.size() + 3) / 4 * 4);
    }

    movieBytes.clear();
    u32(movieBytes, 0x4B4D53 | (U32)version << 24);
    u32(movieBytes, codedWidth);
    u32(movieBytes, codedHeight);
    u32(movieBytes, frames);
    u32(movieBytes, 67);
    for (int i = 0; i < 8; ++i)
        u32(movieBytes, 0);
    u32(movieBytes, (U32)treeBits.data.size());
    for (int i = 0; i < 12; ++i)
        u32(movieBytes, 0);
    for (unsigned i = 0; i < frames; ++i)
        u32(movieBytes, (U32)pictures[i].bits.data.size());
    movieBytes.insert(movieBytes.end(), frames, 0);
    movieBytes.insert(movieBytes.end(), treeBits.data.begin(), treeBits.data.end());
    for (unsigned i = 0; i < frames; ++i)
        movieBytes.insert(movieBytes.end(), pictures[i].bits.data.begin(), pictures[i].bits.data.end());
}

static void test_coded_pictures() {
    for (unsigned seed = 1; seed <= 8; ++seed) {
        std::vector<CodedPicture> pictures;
        coded_movie(seed % 2 ? '2' : '4', seed, 6, pictures);
        smk actual = smk_open_memory(&movieBytes[0], (unsigned long)movieBytes.size());
        ASSERT_TRUE(actual != NULL);
        if (!actual)
            return;
        smk_enable_all(actual, 0xFF);
        std::vector<U8> expected(codedWidth * codedHeight);
        for (unsigned frame = 0; frame < pictures.size(); ++frame) {
            ASSERT_TRUE((frame ? smk_next(actual) : smk_first(actual)) != SMK_ERROR);
            pictures[frame].draw(expected, (size_t)-1);
            ASSERT_MEM_EQ(&expected[0], smk_get_video(actual), expected.size());
        }
        smk_close(actual);
    }
}

/* A picture whose data ends early keeps the last picture from there on, whatever sign a plain char has. */
static void test_cut_off_picture() {
    for (unsigned seed = 1; seed <= 2; ++seed) {
        std::vector<CodedPicture> pictures;
        coded_movie(seed % 2 ? '2' : '4', seed, 2, pictures);
        const size_t whole = pictures[1].bits.data.size();
        std::vector<U8> movie = movieBytes;
        for (size_t bytes = whole; bytes >= 4; bytes -= bytes > 200 ? 100 : 4) {
            WriteLE_U32(&movie[108], (U32)bytes);
            smk actual = smk_open_memory(&movie[0], (unsigned long)(movie.size() - (whole - bytes)));
            ASSERT_TRUE(actual != NULL);
            if (!actual)
                return;
            smk_enable_all(actual, 0xFF);
            std::vector<U8> expected(codedWidth * codedHeight);
            ASSERT_TRUE(smk_first(actual) != SMK_ERROR);
            pictures[0].draw(expected, (size_t)-1);
            ASSERT_TRUE(smk_next(actual) != SMK_ERROR);
            pictures[1].draw(expected, bytes * 8);
            ASSERT_MEM_EQ(&expected[0], smk_get_video(actual), expected.size());
            smk_close(actual);
        }
    }
}

/* Where fixture() has the numbers a film gives about itself, and its first frame's records. */
enum { HEAD_WIDTH = 4,
       HEAD_HEIGHT = 8,
       HEAD_FRAMES = 12,
       HEAD_SOUND_BYTES = 24,
       HEAD_TREE_BYTES = 52,
       HEAD_SOUND_FLAGS = 72,
       HEAD_FRAME_BYTES = 104,
       FRAME_BYTES = 36,
       FRAME_SOUND = 8,
       FRAME_SOUND_2 = 20 };

static bool opens(const std::vector<U8> &movie) {
    smk film = smk_open_memory(&movie[0], (unsigned long)movie.size());
    if (!film)
        return false;
    smk_close(film);
    return true;
}

/* A header that asks for more than the film holds, or for nothing, is no film: from memory or streamed. */
static void test_damaged_header() {
    static const struct {
        size_t offset;
        U32 value;
    } damage[] = {
        {HEAD_WIDTH, 0},
        {HEAD_WIDTH, 0x10000},
        {HEAD_WIDTH, 0xFFFFFFFF},
        {HEAD_HEIGHT, 0},
        {HEAD_HEIGHT, 0x80000000},
        {HEAD_FRAMES, 0},
        {HEAD_FRAMES, 0x20000001},
        {HEAD_FRAMES, 0xFFFFFFFF},
        {HEAD_SOUND_BYTES, 0x7FFFFFFF},
        {HEAD_SOUND_BYTES, 0xFFFFFFFF},
        {HEAD_TREE_BYTES, 0},
        {HEAD_TREE_BYTES, 0xFFFFFFFF},
        {HEAD_FRAME_BYTES, 0xFFFFFFFC},
    };
    for (size_t i = 0; i < sizeof(damage) / sizeof(damage[0]); ++i) {
        fixture(4);
        ASSERT_TRUE(opens(movieBytes));
        WriteLE_U32(&movieBytes[damage[i].offset], damage[i].value);
        WriteLE_U32(&archiveBytes[18 + damage[i].offset], damage[i].value);
        ASSERT_TRUE(!opens(movieBytes));
        ASSERT_TRUE(Video_OpenSource("VIDEO.HQR", 0) == NULL);
        ASSERT_EQ_INT(0, openHandles);
    }
}

/* The picture is drawn in blocks of 4x4, also where its size is no multiple of 4. */
static void test_odd_picture_size() {
    static const U32 sizes[][2] = {{1, 1}, {318, 199}, {317, 200}};
    for (size_t i = 0; i < sizeof(sizes) / sizeof(sizes[0]); ++i) {
        fixture(2);
        WriteLE_U32(&movieBytes[HEAD_WIDTH], sizes[i][0]);
        WriteLE_U32(&movieBytes[HEAD_HEIGHT], sizes[i][1]);
        smk film = smk_open_memory(&movieBytes[0], (unsigned long)movieBytes.size());
        ASSERT_TRUE(film != NULL);
        if (!film)
            return;
        smk_enable_all(film, 0xFF);
        ASSERT_TRUE(smk_first(film) != SMK_ERROR);
        ASSERT_EQ_UINT(1, smk_get_video(film)[sizes[i][0] * sizes[i][1] - 1]);
        smk_close(film);
    }
}

/* fixture()'s film with these bytes for its four trees. */
static std::vector<U8> movie_with_trees(const std::vector<U8> &trees) {
    fixture(1);
    std::vector<U8> movie(movieBytes.begin(), movieBytes.begin() + HEAD_FRAME_BYTES + 5);
    WriteLE_U32(&movie[HEAD_TREE_BYTES], (U32)trees.size());
    movie.insert(movie.end(), trees.begin(), trees.end());
    movie.insert(movie.end(), movieBytes.end() - FRAME_BYTES, movieBytes.end());
    return movie;
}

/* Trees that end wrong, end early or never end are no trees, whatever sign a plain char has. */
static void test_damaged_trees() {
    Bits good;
    for (int i = 0; i < 4; ++i)
        good.tree(0);
    ASSERT_TRUE(opens(movie_with_trees(good.data)));

    Bits end;
    end.tree(0);
    const size_t last = end.position - 1;
    for (int i = 1; i < 4; ++i)
        end.tree(0);
    end.data[last / 8] |= 1 << (last % 8);
    ASSERT_TRUE(!opens(movie_with_trees(end.data)));

    for (size_t bytes = 1; bytes < good.data.size(); ++bytes)
        ASSERT_TRUE(!opens(movie_with_trees(std::vector<U8>(good.data.begin(), good.data.begin() + bytes))));

    /* A set bit is a branch: nothing but branches, in the first of the two byte trees and in the tree itself. */
    ASSERT_TRUE(!opens(movie_with_trees(std::vector<U8>(4, 0xFF))));
    ASSERT_TRUE(!opens(movie_with_trees(std::vector<U8>(0x100000, 0xFF))));
    Bits deep;
    deep.tree(0);
    deep.position -= 11; // back over the big tree's one leaf: its bit, then nothing for either byte; the end bit
    deep.position += 9;
    deep.data.resize(deep.position / 8);
    deep.data.resize(0x100000, 0xFF);
    ASSERT_TRUE(!opens(movie_with_trees(deep.data)));
}

/* A palette or sound record that is empty or longer than its frame ends the frame, and no other. */
static void test_damaged_record_sizes() {
    static const struct {
        size_t offset, bytes;
        U32 value;
    } damage[] = {
        {0, 1, 0},
        {0, 1, 10},
        {0, 1, 255},
        {FRAME_SOUND, 4, 0},
        {FRAME_SOUND, 4, 3},
        {FRAME_SOUND, 4, 29},
        {FRAME_SOUND, 4, 0xFFFFFFFF},
        {FRAME_SOUND_2, 4, 3},
        {FRAME_SOUND_2, 4, 17},
        {FRAME_SOUND_2, 4, 0x80000000},
    };
    for (size_t i = 0; i < sizeof(damage) / sizeof(damage[0]); ++i) {
        fixture(3);
        U8 value[4];
        WriteLE_U32(value, damage[i].value);
        memcpy(&movieBytes[movieBytes.size() - 2 * FRAME_BYTES + damage[i].offset], value, damage[i].bytes);
        smk film = smk_open_memory(&movieBytes[0], (unsigned long)movieBytes.size());
        ASSERT_TRUE(film != NULL);
        if (!film)
            return;
        smk_enable_all(film, 0xFF);
        ASSERT_EQ_INT(SMK_MORE, smk_first(film));
        ASSERT_EQ_INT(SMK_ERROR, smk_next(film));
        ASSERT_EQ_INT(SMK_LAST, smk_next(film));
        ASSERT_EQ_UINT(8, smk_get_audio_size(film, 0));
        ASSERT_EQ_UINT(8, smk_get_audio_size(film, 3));
        smk_close(film);
    }
}

/* A frame's sound that is longer than the film's longest, as it is or as it says it unpacks to, is not played. */
static void test_sound_longer_than_its_buffer() {
    for (int packed = 0; packed < 2; ++packed) {
        fixture(2);
        if (packed) {
            WriteLE_U32(&movieBytes[HEAD_SOUND_FLAGS], 0xC0000000 | 22050);
            for (size_t frame = 1; frame <= 2; ++frame)
                WriteLE_U32(&movieBytes[movieBytes.size() - frame * FRAME_BYTES + FRAME_SOUND + 4], frame == 1 ? 9 : 0x100000);
        } else {
            WriteLE_U32(&movieBytes[HEAD_SOUND_BYTES], 7);
        }
        smk film = smk_open_memory(&movieBytes[0], (unsigned long)movieBytes.size());
        ASSERT_TRUE(film != NULL);
        if (!film)
            return;
        smk_enable_all(film, 0xFF);
        for (int frame = 0; frame < 2; ++frame) {
            ASSERT_TRUE((frame ? smk_next(film) : smk_first(film)) != SMK_ERROR);
            ASSERT_EQ_UINT(0, smk_get_audio_size(film, 0));
            ASSERT_EQ_UINT(8, smk_get_audio_size(film, 3));
        }
        smk_close(film);
    }
}

int main() {
    RUN_TEST(test_source_seek_failure_status);
    if (test_failures) {
        TEST_SUMMARY();
        return 1;
    }
    RUN_TEST(test_frames_audio_palette_and_rewind);
    RUN_TEST(test_open_does_not_read_whole_movie);
    RUN_TEST(test_compressed_sources_and_short_reads);
    RUN_TEST(test_nonfirst_entry_and_stored_packed_size);
    RUN_TEST(test_compressed_open_and_first_frame_are_bounded);
    RUN_TEST(test_failures_close_archive);
    RUN_TEST(test_invalid_compressed_data);
    RUN_TEST(test_playback_read_failure);
    RUN_TEST(test_filepointer_api_compatibility);
    RUN_TEST(test_randomized_movie_sizes_and_compression);
    RUN_TEST(test_coded_pictures);
    RUN_TEST(test_cut_off_picture);
    RUN_TEST(test_damaged_header);
    RUN_TEST(test_odd_picture_size);
    RUN_TEST(test_damaged_trees);
    RUN_TEST(test_damaged_record_sizes);
    RUN_TEST(test_sound_longer_than_its_buffer);
    TEST_SUMMARY();
    return test_failures != 0;
}
