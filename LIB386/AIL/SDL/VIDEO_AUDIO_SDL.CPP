#include <AIL/VIDEO_AUDIO.H>
#include "AUDIO_DEVICE.H"
#include "STREAM_SDL.H"
#include <stdlib.h>
#include <string.h>

static AILAudioStream *videoStream = NULL;
static S32 videoVolume = 127;

static void ApplyVideoVolume(void) {
    if (videoStream)
        AILAudio_Gain(videoStream, (float)videoVolume / 127.0f);
}

S32 StartVideoAudio(S32 freq, S32 channels, S32 is16bit) {
    StopVideoAudio();
    if (!AILAudio_Initialized())
        return 0;
    AILAudioSpec spec;
    AIL_Zero(spec);
    spec.freq = freq;
    spec.format = is16bit ? AIL_AUDIO_S16 : AIL_AUDIO_U8;
    spec.channels = (U8)(channels >= 2 ? 2 : 1);
    videoStream = AILAudio_Open(&spec, NULL, NULL);
    if (!videoStream) {
        AIL_Log("SDL AIL: Could not open video audio stream: %s", AIL_GetError());
        return 0;
    }
    ApplyVideoVolume();
    /* Leave paused until ResumeVideoAudio() after pre-fill (avoids stutter like lba2-classic-ida's SoLoud buffer) */
    return 1;
}

void ResumeVideoAudio(void) {
    if (videoStream)
        AILAudio_Resume(videoStream);
}

void PauseVideoAudio(void) {
    if (videoStream)
        AILAudio_Pause(videoStream);
}

void PushVideoAudio(const void *data, U32 sizeBytes) {
    if (!videoStream || !data || sizeBytes == 0)
        return;
    /* If stream is 16-bit we push as-is; if 8-bit we push as-is (AIL_AUDIO_U8). */
    AILAudio_Put(videoStream, data, (int)sizeBytes);
}

void ChangeVolumeVideoAudio(S32 volume) {
    if (volume < 0)
        volume = 0;
    if (volume > 127)
        volume = 127;
    videoVolume = volume;
    ApplyVideoVolume();
}

#ifdef LBA2_MUSIC_TESTS
float VideoAudio_TestGain(void) {
#if defined(LBA2_USE_SDL2) || defined(LBA2_AIL_XAUDIO2)
    return -1.0f;
#else
    return videoStream ? SDL_GetAudioStreamGain(videoStream) : -1.0f;
#endif
}
#endif

void StopVideoAudio(void) {
    if (videoStream) {
        AILAudio_Destroy(videoStream);
        videoStream = NULL;
    }
}
