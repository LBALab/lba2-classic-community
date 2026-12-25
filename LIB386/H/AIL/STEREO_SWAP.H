//--------------------------------------------------------------------------
#ifndef LIB_AIL_STEREO_SWAP
#define LIB_AIL_STEREO_SWAP

//--------------------------------------------------------------------------
#include <SYSTEM/ADELINE_TYPES.H>

//--------------------------------------------------------------------------
//	Stereo_Swap :			exchange left and right, in place
//
//			pcm:		interleaved stereo PCM
//			bytes:		its size; a last partial frame is left alone
//			sampleBytes:	size of one sample of one channel
//
//	Whole samples move and none is changed, so the format does not matter and
//	swapping twice gives the same bytes back. Not for mono: its frames have no
//	second channel, and neighbouring ones would trade places.
//
//	Returns	:			nothing
//--------------------------------------------------------------------------
static inline void Stereo_Swap(void *pcm, U32 bytes, U32 sampleBytes) {
    U8 *left = (U8 *)pcm;
    U32 frames = bytes / (2 * sampleBytes);

    for (; frames > 0; frames--, left += 2 * sampleBytes) {
        U8 *right = left + sampleBytes;
        U32 b;

        for (b = 0; b < sampleBytes; b++) {
            U8 byte = left[b];
            left[b] = right[b];
            right[b] = byte;
        }
    }
}

//--------------------------------------------------------------------------
#endif // LIB_AIL_STEREO_SWAP

//--------------------------------------------------------------------------
