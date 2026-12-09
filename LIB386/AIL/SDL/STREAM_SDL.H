#pragma once

// This header contains declarations private to SDL

#include <AIL/STREAM.H>

#ifdef __cplusplus
extern "C" {
#endif

extern S32 streamVolume;
#ifdef LBA2_MUSIC_TESTS
int Stream_TestQueuedBytes(void);
/* The open video stream's gain as the SDL3 stream holds it; -1 with no stream
   open, or on SDL2 and XAudio2, whose streams keep their gain private. */
float VideoAudio_TestGain(void);
#endif

/* MusicLogEnable / MusicLogIsEnabled are part of the abstract AIL API
   (see <AIL/STREAM.H>); every backend provides them. */

#ifdef __cplusplus
}
#endif
