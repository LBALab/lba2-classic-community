#include "SAMPLE_SDL.H"
#include <SYSTEM/LE.H>
#include "STREAM_SDL.H"
#include "VOC_HEADER.H"

#include "AUDIO_DEVICE.H"
#include <SYSTEM/CRASH.H>

#include <math.h>
#include <stdlib.h>
#include <string.h>

/*
 * PlaySample() accepts RIFF WAV with PCM (tag=1) or IMA ADPCM (tag=17),
 * Creative Voice (.voc), or raw 8-bit unsigned PCM.
 */
#define SAMPLE_RATE 44100
#define NUM_VOICES 12
#define MIX_CHUNK_FRAMES 1024
#define PITCHBEND_NORMAL 4096

/* ── IMA ADPCM tables and decoder ────────────────────────────────────────── */

static const S16 imaStepTable[89] = {
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66,
    73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408,
    449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878,
    2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132,
    7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385,
    24623, 27086, 29794, 32767};

static const int imaIndexTable[16] = {
    -1, -1, -1, -1, 2, 4, 6, 8, -1, -1, -1, -1, 2, 4, 6, 8};

static S16 *DecodeImaAdpcm(const U8 *adpcmData, S32 adpcmSize,
                           S32 blockAlign, S32 *outSamples) {
    if (blockAlign < 8 || adpcmSize < blockAlign) {
        *outSamples = 0;
        return NULL;
    }
    S32 samplesPerBlock = (blockAlign - 4) * 2 + 1;
    S32 numBlocks = adpcmSize / blockAlign;
    S32 remainder = adpcmSize % blockAlign;
    S32 totalSamples = numBlocks * samplesPerBlock;
    if (remainder >= 8)
        totalSamples += (remainder - 4) * 2 + 1;
    S16 *pcm = (S16 *)malloc((size_t)totalSamples * sizeof(S16));
    if (!pcm) {
        *outSamples = 0;
        return NULL;
    }
    S32 outIdx = 0;
    const U8 *src = adpcmData;
    S32 bytesLeft = adpcmSize;
    while (bytesLeft >= 8) {
        S32 blockSize = (bytesLeft >= blockAlign) ? blockAlign : bytesLeft;
        S16 predictor = (S16)(src[0] | (src[1] << 8));
        int stepIndex = src[2];
        if (stepIndex < 0)
            stepIndex = 0;
        if (stepIndex > 88)
            stepIndex = 88;
        pcm[outIdx++] = predictor;
        for (S32 i = 4; i < blockSize; i++) {
            for (int nibbleIdx = 0; nibbleIdx < 2 && outIdx < totalSamples; nibbleIdx++) {
                int nibble = (nibbleIdx == 0) ? (src[i] & 0x0F) : ((src[i] >> 4) & 0x0F);
                int step = imaStepTable[stepIndex];
                int diff = step >> 3;
                if (nibble & 1)
                    diff += step >> 2;
                if (nibble & 2)
                    diff += step >> 1;
                if (nibble & 4)
                    diff += step;
                if (nibble & 8)
                    diff = -diff;
                int sample = (int)predictor + diff;
                if (sample > 32767)
                    sample = 32767;
                if (sample < -32768)
                    sample = -32768;
                predictor = (S16)sample;
                pcm[outIdx++] = predictor;
                stepIndex += imaIndexTable[nibble];
                if (stepIndex < 0)
                    stepIndex = 0;
                if (stepIndex > 88)
                    stepIndex = 88;
            }
        }
        src += blockSize;
        bytesLeft -= blockSize;
    }
    *outSamples = outIdx;
    return pcm;
}

/* ── VOC parser ──────────────────────────────────────────────────────────── */

/* The VOC header parser lives in VOC_HEADER.CPP (pure, SDL-free, host-tested in
   tests/voc_header). */

/* ── WAV parser ──────────────────────────────────────────────────────────── */

static void SkipWavHeaderIfPresent(const U8 *buffer, S32 sizeBytes,
                                   const U8 **data, S32 *payloadSize, int *hadWav,
                                   S32 *outWavHz, S32 *outWavChannels, S32 *outWavBits,
                                   S32 *outFmtTag, S32 *outBlockAlign) {
    *data = (const U8 *)buffer;
    *payloadSize = sizeBytes;
    *hadWav = 0;
    if (outWavHz)
        *outWavHz = SAMPLE_RATE;
    if (outWavChannels)
        *outWavChannels = 1;
    if (outWavBits)
        *outWavBits = 16;
    if (outFmtTag)
        *outFmtTag = 1;
    if (outBlockAlign)
        *outBlockAlign = 0;
    if (sizeBytes < 12)
        return;
    if ((memcmp(buffer, "RIFF", 4) != 0 || memcmp(buffer + 8, "WAVE", 4) != 0) &&
        (buffer[1] != 'I' || buffer[2] != 'F' || buffer[3] != 'F' || memcmp(buffer + 8, "WAVE", 4) != 0))
        return;
    S32 pos = 12;
    S32 wavHz = SAMPLE_RATE, wavChannels = 1, wavBits = 16, fmtTag = 1, blkAlign = 0;
    while (pos + 8 <= sizeBytes) {
        S32 chunkSize = (S32)(buffer[pos + 4] | (buffer[pos + 5] << 8) |
                              (buffer[pos + 6] << 16) | (buffer[pos + 7] << 24));
        if (memcmp(buffer + pos, "fmt ", 4) == 0 && chunkSize >= 16 && pos + 8 + 16 <= sizeBytes) {
            const U8 *f = buffer + pos + 8;
            fmtTag = (S32)(f[0] | (f[1] << 8));
            wavChannels = (S32)(f[2] | (f[3] << 8));
            wavHz = (S32)(f[4] | (f[5] << 8) | (f[6] << 16) | (f[7] << 24));
            blkAlign = (S32)(f[12] | (f[13] << 8));
            wavBits = (S32)(f[14] | (f[15] << 8));
            if (wavHz <= 0 || wavHz > 192000)
                wavHz = SAMPLE_RATE;
            if (wavChannels <= 0 || wavChannels > 8)
                wavChannels = 1;
            if (fmtTag == 1) {
                if (blkAlign > 0 && wavChannels > 0)
                    wavBits = (blkAlign * 8) / wavChannels;
                if (wavBits != 8 && wavBits != 16)
                    wavBits = 16;
            }
        }
        if (memcmp(buffer + pos, "data", 4) == 0 && chunkSize > 0 && pos + 8 + chunkSize <= sizeBytes) {
            *data = buffer + pos + 8;
            *payloadSize = chunkSize;
            *hadWav = 1;
            if (outWavHz)
                *outWavHz = wavHz;
            if (outWavChannels)
                *outWavChannels = wavChannels;
            if (outWavBits)
                *outWavBits = wavBits;
            if (outFmtTag)
                *outFmtTag = fmtTag;
            if (outBlockAlign)
                *outBlockAlign = blkAlign;
            return;
        }
        pos += 8 + ((chunkSize + 1) & ~1);
    }
}

/* ── Voices and mixer ────────────────────────────────────────────────────── */

// This file's own: lba2cc links every file into one namespace, and the menu has a
// type of its own for the voice that types help (OPTIONS_UI.H MenuVoice).
namespace {
struct Voice {
    const U8 *data;
    S32 sizeBytes;
    bool is8bit;
    S32 sourceRateHz;
    S32 sourceChannels;
    float posSamples;
    float stepSamples;
    S32 volume;
    S32 baseVolume;
    S32 pan;
    S32 repeat;
    S32 repeatCount;
    U32 handle;
    U32 timer;
    /* When this voice stops being audible to the *simulation*, on the game clock.
       0 = nothing playing, SAMPLE_SIM_ENDLESS = repeats forever. See VoiceHeardBySim. */
    U32 simEndMs;
    bool active;
    void *ownedBuf;
};
} // namespace

#define SAMPLE_SIM_ENDLESS 0xFFFFFFFFu

static AILAudioStream *sampleStream = NULL;
static Voice voices[NUM_VOICES];
static U32 nextHandle = 0x1000000;
static S32 samplesPaused = 0;
static S32 inverseStereo = 0;
static bool samplesFade = false;
static U64 fadeStartTime = 0;

S32 Sample_Driver_Enabled = FALSE;
S32 UseWaveMixer = FALSE;
S32 sampleVolume = 0;
static int sfxLogEnabled = 0;

extern volatile U32 TimerSystemHR;
extern "C" S32 Timer_SimAudioClock(void);

/* Is this voice still playing, as far as the simulation is concerned?
 *
 * Normally that is the mixer's own flag, which is the truth: the voice stops when the
 * audio device has consumed the sample. Under fixed-dt it cannot be, because the mixer
 * runs on the device's clock and the game runs on a virtual one, so how far a sample has
 * got by a given tick depends on the host. The simulation reads this: SOURCES/AMBIANCE.CPP
 * only draws its random pan `if (!IsSamplePlaying(...))`, and that draw comes from the one
 * random stream actor behaviour uses. One draw either way and the next actor to reach
 * TM_ANGLE_RND turns to a different angle. That is measured, not theorised: a recorded
 * session diverged from its own replay at tick 1410 on obj[11].Beta, and the same session
 * recorded with --no-audio replayed clean.
 *
 * So for any run that has to reproduce, the answer comes from the sample's own length on
 * the game clock. That is the pinned clock, and also a recording or replay on a
 * host-sampled one, which needs it more: nothing else holds its two ends together. The
 * mixer still stops the voice when the data runs out; this only changes what the
 * simulation is told. */
static bool VoiceHeardBySim(const Voice *V) {
    if (!Timer_SimAudioClock())
        return V->active;
    if (V->simEndMs == 0)
        return false;
    if (V->simEndMs == SAMPLE_SIM_ENDLESS)
        return true;
    return (S32)(TimerSystemHR - V->simEndMs) < 0;
}

static void LockVoices(void) {
    if (sampleStream)
        AILAudio_Lock(sampleStream);
}

static void UnlockVoices(void) {
    if (sampleStream)
        AILAudio_Unlock(sampleStream);
}

static void FreeVoiceBuf(Voice *V) {
    if (V->ownedBuf) {
        free(V->ownedBuf);
        V->ownedBuf = NULL;
    }
    V->data = NULL;
}

static int VoiceIndexFromHandle(U32 sample) {
    if (sample < 0x1000000) {
        for (int i = 0; i < NUM_VOICES; i++) {
            if (voices[i].active && ((voices[i].handle >> 8) & 0xFFFF) == sample)
                return i;
        }
    } else {
        int slot = sample & 0xFF;
        if (slot < NUM_VOICES && voices[slot].active && voices[slot].handle == sample)
            return slot;
    }
    return -1;
}

/* With proper voice management (12 slots, no HQR-eviction thrashing),
   typical scenes use 2-4 voices.  ClampToS16 handles rare clipping. */
#define MIX_HEADROOM 1.0f

static inline S16 ClampToS16(float sample) {
    if (sample > 32767.0f)
        return 32767;
    if (sample < -32768.0f)
        return -32768;
    return (S16)sample;
}

static void MixVoices(S16 *out, int numFrames) {
    float mixL[MIX_CHUNK_FRAMES];
    float mixR[MIX_CHUNK_FRAMES];
    memset(mixL, 0, (size_t)numFrames * sizeof(float));
    memset(mixR, 0, (size_t)numFrames * sizeof(float));
    for (int v = 0; v < NUM_VOICES; v++) {
        Voice *V = &voices[v];
        if (!V->active || !V->data)
            continue;
        float pos = V->posSamples;
        float step = V->stepSamples;
        int maxSamples = V->is8bit ? V->sizeBytes : (V->sizeBytes / 2);
        const int fadeLen = 64;
        float leftGain = (V->pan <= 64) ? 1.0f : (float)(127 - V->pan) / 63.0f;
        float rightGain = (V->pan >= 64) ? 1.0f : (float)V->pan / 64.0f;
        if (inverseStereo) {
            float tmp = leftGain;
            leftGain = rightGain;
            rightGain = tmp;
        }
        float vol = (float)(sampleVolume * V->volume) / (127.0f * 127.0f);
        if (vol > 1.0f)
            vol = 1.0f;
        leftGain *= vol;
        rightGain *= vol;
        for (int i = 0; i < numFrames; i++) {
            int idx = (int)pos;
            if (idx >= maxSamples) {
                if (V->repeat == 0) {
                    pos = 0;
                    idx = 0;
                } else {
                    V->repeatCount++;
                    if (V->repeatCount >= V->repeat) {
                        V->active = false;
                        FreeVoiceBuf(V);
                        break;
                    }
                    pos = 0;
                    idx = 0;
                }
            }
            float frac = pos - (float)idx;
            int idx1 = (idx + 1 < maxSamples) ? idx + 1 : idx;
            float s;
            if (V->is8bit) {
                float s0 = (float)((int)V->data[idx] - 128) * 256.0f;
                float s1 = (float)((int)V->data[idx1] - 128) * 256.0f;
                s = s0 + frac * (s1 - s0);
            } else {
                const S16 *src = (const S16 *)V->data;
                float s0 = (float)src[idx];
                float s1 = (float)src[idx1];
                s = s0 + frac * (s1 - s0);
            }
            int samplesLeft = maxSamples - idx;
            if (V->repeat != 0 && samplesLeft < fadeLen) {
                float fade = (float)samplesLeft / (float)fadeLen;
                s *= fade;
            }
            mixL[i] += s * leftGain;
            mixR[i] += s * rightGain;
            pos += step;
        }
        V->posSamples = pos;
    }
    for (int i = 0; i < numFrames; i++) {
        out[i * 2] = ClampToS16(mixL[i] * MIX_HEADROOM);
        out[i * 2 + 1] = ClampToS16(mixR[i] * MIX_HEADROOM);
    }
}

/* ── SDL audio callback ──────────────────────────────────────────────────── */

static S16 mixChunkBuf[MIX_CHUNK_FRAMES * 2];

static void AILCALL SampleStreamCallback(void *userdata, AILAudioStream *stream,
                                         int additional_amount, int total_amount) {
    (void)userdata;
    (void)total_amount;
    /* The transport's audio thread has no alternate signal stack of its own. */
    Crash_PrepareThread();
    if (samplesPaused || additional_amount <= 0)
        return;
    int bytesLeft = additional_amount;
    while (bytesLeft > 0) {
        int frames = bytesLeft / (2 * (int)sizeof(S16));
        if (frames > MIX_CHUNK_FRAMES)
            frames = MIX_CHUNK_FRAMES;
        if (frames <= 0)
            break;
        MixVoices(mixChunkBuf, frames);
        AILAudio_Put(stream, mixChunkBuf, frames * 2 * (int)sizeof(S16));
        bytesLeft -= frames * 2 * (int)sizeof(S16);
    }
}

/* ── Driver init / control ───────────────────────────────────────────────── */

S32 InitSampleDriver(char *driver_name) {
    (void)driver_name;
    if (Sample_Driver_Enabled)
        return TRUE;
    memset(voices, 0, sizeof(voices));
    AILAudioSpec spec;
    AIL_Zero(spec);
    spec.freq = SAMPLE_RATE;
    spec.format = AIL_AUDIO_S16;
    spec.channels = 2;
    sampleStream = AILAudio_Open(&spec, SampleStreamCallback, NULL);
    if (!sampleStream) {
        AIL_Log("SDL AIL: Could not open sample stream: %s", AIL_GetError());
        return FALSE;
    }
    AILAudio_Resume(sampleStream);
    Sample_Driver_Enabled = TRUE;
    return TRUE;
}

void SetMasterVolumeSample(S32 volume) {
    if (sfxLogEnabled)
        AIL_Log("[SFX] SetMasterVolumeSample vol=%d -> %d", volume, volume ? volume + 1 : 0);
    if (volume)
        volume++;
    LockVoices();
    sampleVolume = volume;
    UnlockVoices();
}

static void ScaleVolumeSamples(S32 ratio) {
    for (int i = 0; i < NUM_VOICES; i++) {
        if (!voices[i].active)
            continue;
        S32 base = voices[i].baseVolume;
        S32 scaled = (base * ratio + 64) >> 7;
        voices[i].volume = (scaled > 127) ? 127 : scaled;
    }
}

S32 FadeOutSamples(S32 delay) {
    if (delay <= 0)
        return 0;
    U64 now = AIL_Ticks();
    if (!samplesFade) {
        if (sfxLogEnabled)
            AIL_Log("[SFX] FadeOutSamples START delay=%d", delay);
        fadeStartTime = now;
        samplesFade = true;
    }
    S64 delta = (S64)fadeStartTime + delay - (S64)now;
    if (delta < 0)
        delta = 0;
    LockVoices();
    S32 ratio = (S32)(delta * 128 / delay);
    ScaleVolumeSamples(ratio);
    UnlockVoices();
    return (S32)delta;
}

S32 FadeInSamples(S32 delay) {
    if (delay <= 0) {
        if (samplesFade) {
            if (sfxLogEnabled)
                AIL_Log("[SFX] FadeInSamples RESET (delay=0, clearing fade flag)");
            samplesFade = false;
            LockVoices();
            ScaleVolumeSamples(128);
            UnlockVoices();
        }
        return 0;
    }
    U64 now = AIL_Ticks();
    if (samplesFade) {
        if (sfxLogEnabled)
            AIL_Log("[SFX] FadeInSamples START delay=%d", delay);
        fadeStartTime = now;
        samplesFade = false;
    }
    S64 delta = (S64)now - (S64)fadeStartTime;
    if (delta > delay)
        delta = delay;
    if (delta < 0)
        delta = 0;
    LockVoices();
    S32 ratio = (S32)(delta * 128 / delay);
    ScaleVolumeSamples(ratio);
    UnlockVoices();
    return (S32)delta;
}

void InverseStereoSample(S32 inverse) {
    inverseStereo = (inverse != 0);
}

/* ── PlaySample ──────────────────────────────────────────────────────────── */

U32 PlaySample(void *buffer, S32 sizeBytes, U32 userhandle, S32 pitchbend,
               S32 repeat, S32 volume, S32 pan) {
    if (!Sample_Driver_Enabled || !buffer || sizeBytes <= 0) {
        if (sfxLogEnabled)
            AIL_Log("[SFX] PlaySample REJECTED user=0x%04X (enabled=%d buf=%p size=%d)",
                    userhandle & 0xFFFF, Sample_Driver_Enabled, buffer, sizeBytes);
        return 0xFFFFFFFF;
    }
    const U8 *data = NULL;
    S32 payloadSize = 0;
    int hadVoc = 0;
    S32 vocHz = SAMPLE_RATE;
    int vocIs8bit = 1;
    int hadWav = 0;
    S32 wavHz = SAMPLE_RATE, wavChannels = 1, wavBits = 16, fmtTag = 1, blkAlign = 0;
    hadVoc = ParseVocHeader((const U8 *)buffer, sizeBytes, &data, &payloadSize, &vocHz, &vocIs8bit, SAMPLE_RATE);
    if (!hadVoc)
        SkipWavHeaderIfPresent((const U8 *)buffer, sizeBytes, &data, &payloadSize,
                               &hadWav, &wavHz, &wavChannels, &wavBits, &fmtTag, &blkAlign);
    if (!data || payloadSize <= 0)
        return 0xFFFFFFFF;
    if (pitchbend <= 0)
        pitchbend = PITCHBEND_NORMAL;

    LockVoices();

    int activeCount = 0;
    for (int i = 0; i < NUM_VOICES; i++) {
        if (voices[i].active)
            activeCount++;
    }

    int slot = -1;
    for (int i = 0; i < NUM_VOICES; i++) {
        if (!voices[i].active) {
            slot = i;
            break;
        }
    }
    if (slot < 0) {
        U32 bestHandle = 0xFFFFFFFF;
        int bestSlot = -1;
        for (int i = 0; i < NUM_VOICES; i++) {
            if (voices[i].repeat == 1 && voices[i].handle < bestHandle) {
                bestHandle = voices[i].handle;
                bestSlot = i;
            }
        }
        if (bestSlot < 0) {
            for (int i = 0; i < NUM_VOICES; i++) {
                if (voices[i].repeat != 0 && voices[i].handle < bestHandle) {
                    bestHandle = voices[i].handle;
                    bestSlot = i;
                }
            }
        }
        if (bestSlot < 0) {
            bestHandle = 0xFFFFFFFF;
            for (int i = 0; i < NUM_VOICES; i++) {
                if (voices[i].handle < bestHandle) {
                    bestHandle = voices[i].handle;
                    bestSlot = i;
                }
            }
        }
        slot = (bestSlot >= 0) ? bestSlot : 0;
        if (sfxLogEnabled)
            AIL_Log("[SFX] STEAL voice %d (repeat=%d user=0x%04X) for user=0x%04X repeat=%d | %d/%d active",
                    slot, voices[slot].repeat, (voices[slot].handle >> 8) & 0xFFFF,
                    userhandle & 0xFFFF, repeat, activeCount, NUM_VOICES);
    } else {
        if (sfxLogEnabled)
            AIL_Log("[SFX] ALLOC voice %d for user=0x%04X repeat=%d vol=%d pan=%d | %d/%d active",
                    slot, userhandle & 0xFFFF, repeat, volume, pan, activeCount, NUM_VOICES);
    }
    Voice *V = &voices[slot];
    FreeVoiceBuf(V);
    V->active = false;
    V->simEndMs = 0;

    if (hadWav && fmtTag == 17 && blkAlign > 0) {
        S32 decodedSamples = 0;
        S16 *pcm = DecodeImaAdpcm(data, payloadSize, blkAlign, &decodedSamples);
        if (!pcm || decodedSamples <= 0) {
            UnlockVoices();
            return 0xFFFFFFFF;
        }
        V->ownedBuf = pcm;
        V->data = (const U8 *)pcm;
        V->sizeBytes = decodedSamples * 2;
        V->is8bit = false;
        V->sourceRateHz = wavHz;
        V->sourceChannels = wavChannels;
    } else {
        void *copy = malloc((size_t)payloadSize);
        if (!copy) {
            UnlockVoices();
            return 0xFFFFFFFF;
        }
        memcpy(copy, data, (size_t)payloadSize);
        V->ownedBuf = copy;
        V->data = (const U8 *)copy;
        V->sizeBytes = payloadSize;
        V->is8bit = hadVoc ? vocIs8bit : (hadWav ? (wavBits == 8) : 1);
        if (!V->is8bit)
            FromLE16InPlace(copy, (U32)payloadSize / 2); // 16-bit PCM is little-endian in the file
        V->sourceRateHz = hadVoc ? vocHz : (hadWav ? wavHz : SAMPLE_RATE);
        V->sourceChannels = hadWav ? wavChannels : 1;
    }

    V->posSamples = 0;
    {
        float rateRatio = (float)V->sourceRateHz / (float)SAMPLE_RATE;
        int ch = (V->sourceChannels >= 2) ? 2 : 1;
        V->stepSamples = rateRatio * (float)ch * (float)pitchbend / (float)PITCHBEND_NORMAL;
    }
    V->baseVolume = (volume > 127) ? 127 : volume;
    V->volume = samplesFade ? 0 : V->baseVolume;
    V->pan = (pan > 127) ? 127 : ((pan < 0) ? 0 : pan);
    V->repeat = repeat;
    V->repeatCount = 0;
    V->handle = nextHandle | ((userhandle & 0xFFFF) << 8) | (slot & 0xFF);
    V->timer = TimerSystemHR;
    /* How long this will play, in game-clock milliseconds. The mixer walks `maxSamples`
       source samples at `stepSamples` per output frame and repeats `repeat` times, or
       forever when repeat is 0 (see the mixer above), so the length follows from the same
       three numbers it uses. */
    {
        S32 maxSamples = V->is8bit ? V->sizeBytes : (V->sizeBytes / 2);
        if (V->repeat == 0) {
            V->simEndMs = SAMPLE_SIM_ENDLESS;
        } else if (maxSamples <= 0 || V->stepSamples <= 0.0f) {
            V->simEndMs = 0;
        } else {
            double frames = ((double)maxSamples / (double)V->stepSamples) * (double)V->repeat;
            double ms = frames * 1000.0 / (double)SAMPLE_RATE;
            V->simEndMs = TimerSystemHR + (U32)(ms + 0.5);
            if (V->simEndMs == 0 || V->simEndMs == SAMPLE_SIM_ENDLESS)
                V->simEndMs = 1; /* never collide with the two reserved values */
        }
    }
    nextHandle += 0x1000000;
    if (nextHandle == 0)
        nextHandle = 0x1000000;
    V->active = true;

    UnlockVoices();
    return V->handle;
}

void ChangePitchbendSample(U32 sample, S32 pitchbend) {
    if (sfxLogEnabled)
        AIL_Log("[SFX] ChangePitchbendSample handle=0x%08X pitch=%d", sample, pitchbend);
    LockVoices();
    int i = VoiceIndexFromHandle(sample);
    if (i >= 0 && pitchbend > 0) {
        Voice *V = &voices[i];
        float rateRatio = (float)V->sourceRateHz / (float)SAMPLE_RATE;
        int ch = (V->sourceChannels >= 2) ? 2 : 1;
        V->stepSamples = rateRatio * (float)ch * (float)pitchbend / (float)PITCHBEND_NORMAL;
    }
    UnlockVoices();
}

void ChangeVolumePanSample(U32 sample, S32 volume, S32 pan) {
    if (sfxLogEnabled)
        AIL_Log("[SFX] ChangeVolumePanSample handle=0x%08X vol=%d pan=%d", sample, volume, pan);
    LockVoices();
    int i = VoiceIndexFromHandle(sample);
    if (i >= 0) {
        voices[i].baseVolume = (volume > 127) ? 127 : volume;
        voices[i].volume = voices[i].baseVolume;
        voices[i].pan = (pan > 127) ? 127 : ((pan < 0) ? 0 : pan);
    }
    UnlockVoices();
}

void StopOneSample(U32 sample) {
    if (sfxLogEnabled)
        AIL_Log("[SFX] StopOneSample handle=0x%08X", sample);
    LockVoices();
    int i = VoiceIndexFromHandle(sample);
    if (i >= 0) {
        FreeVoiceBuf(&voices[i]);
        voices[i].active = false;
    }
    /* Separately, and over every slot rather than the one the mixer still calls active:
       VoiceIndexFromHandle only finds a voice the mixer has not finished, so on a host
       where the sample had already played out this clear was skipped and the modelled
       lifetime kept reporting a stopped sample as playing. That is the wall-clock
       dependency this whole mechanism exists to remove, reintroduced by the lookup.

       Cleared on an explicit stop but deliberately not where the mixer reaches the end
       of the data: a stop is the simulation's own decision and falls the same way in a
       replay, while the mixer finishing is the event being kept out of the simulation. */
    for (int v = 0; v < NUM_VOICES; v++) {
        bool matches = (sample < 0x1000000)
                           ? (((voices[v].handle >> 8) & 0xFFFF) == sample)
                           : (voices[v].handle == sample && (sample & 0xFF) == (U32)v);
        if (matches)
            voices[v].simEndMs = 0;
    }
    UnlockVoices();
}

void StopSamples() {
    if (sfxLogEnabled)
        AIL_Log("[SFX] StopSamples (all voices)");
    LockVoices();
    for (int i = 0; i < NUM_VOICES; i++) {
        FreeVoiceBuf(&voices[i]);
        voices[i].active = false;
        voices[i].simEndMs = 0;
    }
    nextHandle = 0x1000000;
    samplesPaused = 0;
    UnlockVoices();
    if (sampleStream)
        AILAudio_Resume(sampleStream);
}

void PauseSamples() {
    samplesPaused++;
    if (sfxLogEnabled)
        AIL_Log("[SFX] PauseSamples -> samplesPaused=%d", samplesPaused);
    if (samplesPaused == 1 && sampleStream)
        AILAudio_Pause(sampleStream);
}

void ResumeSamples() {
    if (samplesPaused <= 0) {
        if (sfxLogEnabled)
            AIL_Log("[SFX] ResumeSamples IGNORED (samplesPaused=%d already 0)", samplesPaused);
        return;
    }
    samplesPaused--;
    if (sfxLogEnabled)
        AIL_Log("[SFX] ResumeSamples -> samplesPaused=%d", samplesPaused);
    if (samplesPaused == 0 && sampleStream)
        AILAudio_Resume(sampleStream);
}

S32 GetSamplesPausedCount() {
    return samplesPaused;
}

U32 IsSamplePlaying(U32 sample) {
    LockVoices();
    U32 result = (U32)FALSE;
    /* The one place the simulation asks about audio, so the one place that has to answer
       from the game clock under fixed-dt. Everything else here (stop, volume, pan) only
       reaches the mixer, and reads the mixer's own flag as before. */
    for (int i = 0; i < NUM_VOICES; i++) {
        bool matches = (sample < 0x1000000)
                           ? (((voices[i].handle >> 8) & 0xFFFF) == sample)
                           : (voices[i].handle == sample && (sample & 0xFF) == (U32)i);
        if (!matches || !VoiceHeardBySim(&voices[i]))
            continue;
        result = voices[i].timer ? voices[i].timer : 1u;
        break;
    }
    UnlockVoices();
    return result;
}

/* The SDL backend really plays: the flag and this answer agree. */
S32 Sample_DriverPlaysSound(void) { return Sample_Driver_Enabled; }

void SfxLogEnable(int enable) {
    sfxLogEnabled = (enable != 0) ? 1 : 0;
    MusicLogEnable(sfxLogEnabled);
    AIL_Log("[Audio] backend logging %s", sfxLogEnabled ? "ON" : "OFF");
}

int SfxLogIsEnabled(void) {
    return sfxLogEnabled;
}
