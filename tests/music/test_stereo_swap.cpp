// Host unit test for the channel exchange of the music and the movies
// (LIB386/H/AIL/STEREO_SWAP.H). Pure and SDL-free: no backend, no audio device.
#include "../test_harness.h"

#include <AIL/STEREO_SWAP.H>

#include <string.h>

static void test_whole_samples_trade_places() {
    U8 u8[] = {1, 2, 3, 4};
    const U8 u8Swapped[] = {2, 1, 4, 3};
    Stereo_Swap(u8, sizeof(u8), 1);
    ASSERT_MEM_EQ(u8Swapped, u8, sizeof(u8));

    S16 s16[] = {-32768, 32767, 258, -2};
    const S16 s16Swapped[] = {32767, -32768, -2, 258};
    Stereo_Swap(s16, sizeof(s16), sizeof(S16));
    ASSERT_MEM_EQ(s16Swapped, s16, sizeof(s16));

    float f32[] = {0.25f, -1.0f, 0.0f, 1.0f};
    const float f32Swapped[] = {-1.0f, 0.25f, 1.0f, 0.0f};
    Stereo_Swap(f32, sizeof(f32), sizeof(float));
    ASSERT_MEM_EQ(f32Swapped, f32, sizeof(f32));
}

static void test_twice_is_the_original() {
    U8 pcm[256], original[256];
    for (int i = 0; i < 256; i++)
        pcm[i] = original[i] = (U8)(i * 37 + (i >> 3));
    for (U32 sampleBytes = 1; sampleBytes <= 4; sampleBytes *= 2) {
        Stereo_Swap(pcm, sizeof(pcm), sampleBytes);
        ASSERT_TRUE(memcmp(original, pcm, sizeof(pcm)) != 0);
        Stereo_Swap(pcm, sizeof(pcm), sampleBytes);
        ASSERT_MEM_EQ(original, pcm, sizeof(pcm));
    }
}

// A buffer that ends inside a frame: the whole frames change, and neither the rest nor what
// follows the buffer is touched.
static void test_partial_frame_is_left_alone() {
    for (U32 extra = 0; extra < 4; extra++) {
        U8 pcm[] = {1, 2, 3, 4, 5, 6, 7, 8};
        const U8 want[] = {3, 4, 1, 2, 5, 6, 7, 8};
        Stereo_Swap(pcm, 4 + extra, 2);
        ASSERT_MEM_EQ(want, pcm, sizeof(pcm));
    }
    U8 none[] = {1, 2, 3, 4};
    const U8 want[] = {1, 2, 3, 4};
    Stereo_Swap(none, 0, 2);
    ASSERT_MEM_EQ(want, none, sizeof(none));
}

int main() {
    RUN_TEST(test_whole_samples_trade_places);
    RUN_TEST(test_twice_is_the_original);
    RUN_TEST(test_partial_frame_is_left_alone);
    TEST_SUMMARY();
    return test_failures != 0;
}
