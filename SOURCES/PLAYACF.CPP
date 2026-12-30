#include "C_EXTERN.H"
#include "CONTROL.H"

#include "BOOT_EXIT.H"
#include "DIRECTORIES.H"

#include "IMAGE_LOAD.H"
#include "VIDEO_FIT.H"

#include <string.h>
#include <SYSTEM/LOG.H>

/* PlayAllAcf fades between cutscenes whatever the video backend is, so the audio
   module's header belongs outside the backend guard below. */
#include "AMBIANCE.H"

/* TheEndCheckFile is called from PlayAllAcf with the MVIDEO_BACKEND=null builds
   too, so the exit-path header must not be locked behind the SMACKER guard. */
#include "BOOT_EXIT.H"

#ifdef USE_MVIDEO_SMACKER
#include "VIDEO_SOURCE.H"
#include "INPUT.H"
#include "MESSAGE.H"
#include <AIL/VIDEO_AUDIO.H>
#include <AIL/VIDEO_AUDIO_RESAMPLE.H>
#include <FILEIO/SAVEPNG.H>
#include <SYSTEM/WINDOW.H> // AppActive

static int videoLogEnabled = 0;

void VideoLogEnable(int enable) {
    videoLogEnabled = (enable != 0) ? 1 : 0;
}

int VideoLogIsEnabled(void) {
    return videoLogEnabled;
}

#include <SVGA/DIRTYBOX.H>
#include <GPU/GPURENDERER.H> /* GpuRenderer_ClearFBO: the video's black over a black target */
#include "RENDER_SWITCH.H"   /* Renderer_OweRedraw: the scene drawn whole after it */
#include <SVGA/SCREEN.H>
#include <SVGA/VIDEO.H>
#include <SYSTEM/KEYBOARD_KEYS.H>
#include <SYSTEM/LOGPRINT.H>
#include <SYSTEM/TIMER.H>
#include <PLATFORM/PLATFORM.H>
#include <stdio.h>
#include <string.h>
#include "CONSOLE/CONSOLE.H"
#endif

char PathAcf[ADELINE_MAX_PATH];

char *ListAcf;
char *EndListAcf;

/* Harness one-shot screenshot — see Video_RequestCapture() in PLAYACF.H.
   When the path is non-empty, PlayAcf's playback loop fires SavePNG on the
   first composited frame and exits cleanly via the fin_play label. Stored
   at file scope unconditionally so the Video_RequestCapture symbol is
   available even in null-video-backend builds (where it's a no-op). */
static char s_video_capture_path[ADELINE_MAX_PATH] = "";

void Video_RequestCapture(const char *path) {
    if (!path || !path[0]) {
        s_video_capture_path[0] = '\0';
        return;
    }
    strncpy(s_video_capture_path, path, ADELINE_MAX_PATH - 1);
    s_video_capture_path[ADELINE_MAX_PATH - 1] = '\0';
}

#ifdef LBA_EDITOR
#define SIZE_BUFFER_SMACK 1000000L
U8 *BufferSmack;
#else
U8 *BufferSmack; // initialisé dans MEM.CPP
#endif

//---------------------------------------------------------------------------

/***************************************************************************\
|*									   *|
|*				INITS					   *|
|*									   *|
\***************************************************************************/

//---------------------------------------------------------------------------
void InitAcf(void) {
    char tmpFilePath[ADELINE_MAX_PATH];

    GetMoviePath(PathAcf, ADELINE_MAX_PATH, VIDEO_HQR_NAME);
    if (!ExistsFileOrDir(PathAcf)) {
#ifdef DEMO
        /* The demo install ships no video/ -- retail's bank alone is bigger
           than the whole demo. Run without cutscenes rather than refusing to
           boot; PlayAcf() below no-ops while PathAcf is empty. */
        Log_Warn("no %s: the demo runs without cutscenes", VIDEO_HQR_NAME);
        PathAcf[0] = '\0';
#else
        TheEndCheckFile(PathAcf);
#endif
    }

    GetResPath(tmpFilePath, ADELINE_MAX_PATH, RESS_HQR_NAME);
    ListAcf = (char *)LoadMalloc_HQR(tmpFilePath, RESS_ACFLIST);
    if (!ListAcf) {
        TheEndCheckFile(tmpFilePath);
    }

    EndListAcf = ListAcf + LoadMallocFileSize;

#ifdef LBA_EDITOR
    // dispo Screen,ScreenAux,BufSpeak
    SmackRegisterMemory(Screen, (ModeDesiredX * ModeDesiredY + RECOVER_AREA) * 3);

    BufferSmack = (U8 *)Malloc(SIZE_BUFFER_SMACK);
    if (!BufferSmack)
        TheEnd(NOT_ENOUGH_MEM, "BufferSmack (InitAcf())");

    SmackRegisterMemory((void *)BufferSmack, SIZE_BUFFER_SMACK);
#else
    // TODO: Check if still useful when movie playback implemented
    // SmackRegisterMemory( MainBuffer, SizeOfMemAllocated ) ;
#endif
}

//---------------------------------------------------------------------------

char *PtrAcf;

char *GetAcfName(char *name) {
    char *ptr = name;
    char c;

    do /* saute cr/lf espace */
    {
        if (PtrAcf > EndListAcf) {
            PtrAcf--;
            return 0L;
        }

        c = *PtrAcf++;
    } while (c <= 32);

    do {
        *ptr++ = c;
        c = *PtrAcf++;
    } while (c > 32);

    if (PtrAcf > EndListAcf) {
        PtrAcf--;
        return 0L;
    }

    if (c == 26)
        PtrAcf--;

    *ptr++ = 0;
    return name;
}

//---------------------------------------------------------------------------
void ResetAcfList(void) {
    PtrAcf = ListAcf;
}

//---------------------------------------------------------------------------
// TODO: New implementation was not tested yet
S32 GetNumAcf(const char *name) {
    S32 n = 0;

    const char *nameDotAt = strchr(name, '.');
    const size_t nameNoDotLen = (nameDotAt)
                                    ? (nameDotAt - name)
                                    : strlen(name);

    char getname[15];
    PtrAcf = ListAcf;
    while (GetAcfName(getname)) {
        const char *getNameDotAt = strchr(getname, '.');
        const size_t getNameNoDotLen = (getNameDotAt)
                                           ? (getNameDotAt - getname)
                                           : strlen(getname);

        const bool sameLen = (nameNoDotLen == getNameNoDotLen);
        if (sameLen && !strncasecmp(name, getname, nameNoDotLen)) {
            return n;
        }

        n++;
    }

    return -1;
}

//---------------------------------------------------------------------------

void PlayAllAcf(void) {
    S32 firsttime = TRUE;
    S32 n = 0;
    S32 var = FLAG_ACF;
    char getname[13];

    if (!ListAcf || !EndListAcf || ListAcf >= EndListAcf)
        return;

    PtrAcf = ListAcf;

#if defined(LBA_EDITOR) || defined(CDROM)
    FadeOutVolumeMusic();
#endif

    while (GetAcfName(getname)) {
#ifdef LBA_EDITOR
        if ((ListVarGame[var].Value & (1 << n))
#else
        if ((ListVarGame[var] & (1 << n))
#endif
                AND(strncasecmp(getname, "INTRO", 5))) // on ne rejoue pas l'intro
        {
            if (!FlagFade) {
                if (firsttime) {
                    FadeToBlackAndSamples(PtrPal);
                    firsttime = FALSE;
                } else
                    FadeToBlack(PtrPal);
            }

            FlagFade = TRUE;

            PlayAcf(getname);
            //			if( PlayAcf( getname ) == K_ESC )	break ;
        }

        n++;

        if (n >= 16) {
            var++;
            n = 0;
        }
    }

#if defined(LBA_EDITOR) || defined(CDROM)
    FadeInVolumeMusic();
#endif

    FirstTime = AFF_ALL_FLIP;
}

//---------------------------------------------------------------------------

//extern	void	CopyFrameDoubleXY( U8 *ptrsrc ) ;

/***************************************************************************\
|*									   *|
|*				MAIN					   *|
|*									   *|
\***************************************************************************/

#ifdef USE_MVIDEO_SMACKER
/* Decode one Smacker frame (320×200 source) and nearest-neighbour upscale it
   into a dstW×dstH rectangle whose top-left is destOrigin inside the host
   buffer (Log), with row stride destStride. PlayAcf sizes and positions that
   rectangle once (Video_ComputeCineRect) and pre-clears the framebuffer, so
   this only paints the video rect: everything outside it (letterbox/pillarbox
   bands, sidebars) stays black without a per-frame re-clear.

   Vertical: one divide per destination row picks the source row. Horizontal:
   a Bresenham-style accumulator advances the source column without a divide
   per pixel; this runs every video frame, so the per-pixel divide the
   image-load stretch can afford would be wasteful here. Both axes use the
   floor mapping floor(d*src/dst); at the legacy 2x (dstW=640, dstH=400) that
   duplicates every source pixel/row exactly, byte-identical to the old fixed
   2× loop. */
static void ReadNextVideoFrame(smk smkObject, U8 *destOrigin, U32 destStride, S32 dstW, S32 dstH, U8 **pal) {
    const S32 srcW = 320;
    const S32 srcH = 200;
    U8 *frame = (U8 *)smk_get_video(smkObject);
    *pal = (U8 *)smk_get_palette(smkObject);

    for (S32 dy = 0; dy < dstH; dy++) {
        const S32 srcY = (dy * srcH) / dstH;
        const U8 *sourceRow = frame + srcY * srcW;
        U8 *targetRow = destOrigin + (U32)dy * destStride;
        S32 srcX = 0;
        S32 acc = 0;
        for (S32 dx = 0; dx < dstW; dx++) {
            targetRow[dx] = sourceRow[srcX];
            acc += srcW;
            while (acc >= dstW) {
                acc -= dstW;
                srcX++;
            }
        }
    }
}

/* Where a movie's picture goes in Log, for the render size it was worked out
   at. The size can change while the movie plays (the console's `resolution`),
   and Res_Switch makes a new Log, so none of this outlives a switch. The Log
   is kept as well as the size: a change there and back, or one that failed and
   was undone, leaves a new Log at the old size. */
typedef struct {
    U8 *log;
    U32 screenW, screenH;
    S32 dstW, dstH;
    U8 *origin;
} T_MOVIE_RECT;

/* Cinematic framing: size and place the video rectangle once for a render
   size, then paint the whole Log black so every band outside that rectangle
   (letterbox/pillarbox, sidebars at widths > 640) starts and stays black, and
   the per-frame blit only touches the video rect. The frame is written directly
   into Log at the centred origin with proper Log row-stride; no intermediate
   malloc'd buffer / CopyBlock (which assumes equal src/dst stride and would
   smear at any width > 640).

   VideoFullScreen selects the policy (see Video_ComputeCineRect): 0 = legacy
   centred letterbox (fixed 2× → 640×400), 1 = scale the 320×200 source up
   uniformly to fill the frame without distortion. Both collapse to the
   identical 640×400 layout at 640×480.

   Returns TRUE when it laid the picture out, for the first time or because the
   render size or Log is no longer the rectangle's: the frame showing is then to
   be drawn. */
static S32 LayOutMovie(T_MOVIE_RECT *rect) {
    if (rect->log == (U8 *)Log && rect->screenW == ModeDesiredX && rect->screenH == ModeDesiredY)
        return FALSE;

    S32 x0, y0;
    rect->log = (U8 *)Log;
    rect->screenW = ModeDesiredX;
    rect->screenH = ModeDesiredY;
    Video_ComputeCineRect((S32)ModeDesiredX, (S32)ModeDesiredY, VideoFullScreen,
                          &rect->dstW, &rect->dstH, &x0, &y0);
    memset(Log, 0, (size_t)ModeDesiredX * (size_t)ModeDesiredY);
    /* (under a GPU renderer the present shows the target through Log's
       index 0, and this picture's black would show the last 3D frame:
       the target is cleared black under it, as the credits clear it; the
       game draws the next frame whole after it) */
    GpuRenderer_SetSceneClearIndex(0);
    GpuRenderer_ClearFBO();
    rect->origin = (U8 *)Log + (size_t)y0 * (size_t)ModeDesiredX + (size_t)x0;
    return TRUE;
}

/* The movie's current frame into Log, and its palette. */
static void DrawMovieFrame(smk smkObject, const T_MOVIE_RECT *rect, U8 **pal) {
    ReadNextVideoFrame(smkObject, rect->origin, rect->screenW, rect->dstW, rect->dstH, pal);
    if (*pal) {
        // The video is on screen with its own palette; clear FlagBlackPal so
        // the engine state matches (SetBlackPal at entry left it TRUE). The
        // tail FadeToBlack() below early-returns when FlagBlackPal is set, so
        // without this the video would cut, not fade, at its end.
        FlagBlackPal = FALSE;
        PaletteSync(*pal);
    }
}

/* A movie's sound track mixes music, effects and speech, and plays at the
   sound-effect volume scaled by the master volume, as the 1997 code set it for
   Smacker: SmackVolumePan with BoundRegleTrois(0, MasterVolume, 127, SampleVolume). */
static void ApplyVideoVolume(void) {
    const S32 volume = BoundRegleTrois(0, MasterVolume, 127, SampleVolume);
    ChangeVolumeVideoAudio(volume);
    if (VideoLogIsEnabled())
        Log_Info("[VIDEO] volume %d (effects %d, master %d)", (int)volume, (int)SampleVolume, (int)MasterVolume);
}

/* Push current frame's audio for requested tracks; mix if numTracks > 1. Resample to stream rate with duration-correct resampling. */
static void PushCurrentFrameVideoAudio(smk smkObject, const int *tracksToPlay, int numTracks, const U8 *a_d, const unsigned long *a_r, const U8 *a_c, double usf) {
    if (numTracks <= 0)
        return;
    const unsigned long kMaxFrameBytes = 128 * 1024;
    static U8 mixBuf[128 * 1024];
    unsigned long sizeBytes[7];
    const unsigned char *chunk[7];
    int first = tracksToPlay[0];
    unsigned long targetRate = a_r[first];
    if (targetRate == 0)
        return;
    int chans = (a_c[first] >= 2) ? 2 : 1;
    int is16 = (a_d[first] == 16) ? 1 : 0;
    /* Bytes per frame at stream rate (fallback when a frame has no audio) */
    double frameSec = (usf > 0.0) ? (usf / 1e6) : (1.0 / 30.0);
    unsigned long expectedBytes = (unsigned long)((double)targetRate * frameSec * (double)chans * (is16 ? 2.0 : 1.0));
    if (expectedBytes > kMaxFrameBytes)
        expectedBytes = kMaxFrameBytes;

    unsigned long maxSize = 0;
    for (int i = 0; i < numTracks; i++) {
        int t = tracksToPlay[i];
        sizeBytes[i] = smk_get_audio_size(smkObject, (unsigned char)t);
        chunk[i] = smk_get_audio(smkObject, (unsigned char)t);
        if (chunk[i] && sizeBytes[i] > 0) {
            unsigned long srcRate = GetEffectiveTrackRate(t, a_r, a_c, targetRate);
            unsigned long effectiveBytes = (srcRate == targetRate) ? sizeBytes[i] : (unsigned long)((double)sizeBytes[i] * (double)targetRate / (double)srcRate);
            if (effectiveBytes > maxSize)
                maxSize = effectiveBytes;
        }
    }
    /* Use chunk-based size so we push actual data; fall back to expected size if frame is silent */
    if (maxSize == 0)
        maxSize = expectedBytes;
    if (maxSize == 0)
        return;
    if (maxSize > kMaxFrameBytes)
        maxSize = kMaxFrameBytes;

    unsigned long mixSamples = maxSize / (is16 ? 2u : 1u);

    memset(mixBuf, is16 ? 0 : 128, (size_t)maxSize);
    int numAdded = 0;
    for (int i = 0; i < numTracks; i++) {
        if (!chunk[i] || sizeBytes[i] == 0)
            continue;
        ResampleAndAddToMix(GetEffectiveTrackRate(tracksToPlay[i], a_r, a_c, targetRate), targetRate, chunk[i], sizeBytes[i], mixBuf, mixSamples, is16);
        numAdded++;
    }
    /* Scale mix when multiple tracks were added to avoid clipping distortion (grain). Use rounding to reduce ticking from truncation. */
    if (numAdded > 1) {
        int half = numAdded / 2;
        if (is16) {
            short *mix = (short *)mixBuf;
            for (unsigned long j = 0; j < mixSamples; j++) {
                int s = (int)mix[j];
                s = (s + (s >= 0 ? half : -half)) / numAdded;
                if (s > 32767)
                    s = 32767;
                if (s < -32768)
                    s = -32768;
                mix[j] = (short)s;
            }
        } else {
            U8 *mix = mixBuf;
            for (unsigned long j = 0; j < mixSamples; j++) {
                int s = (int)(mix[j]) - 128;
                s = (s + (s >= 0 ? half : -half)) / numAdded + 128;
                if (s < 0)
                    s = 0;
                if (s > 255)
                    s = 255;
                mix[j] = (U8)s;
            }
        }
    }
    PushVideoAudio(mixBuf, (U32)maxSize);
}
#endif

//---------------------------------------------------------------------------

static int s_playacf_playing = 0;

S32 Acf_IsPlaying(void) {
    return s_playacf_playing;
}

#ifdef USE_MVIDEO_SMACKER
/* A film that cannot be played is passed over, and the game goes on as if the
   player had skipped it. The screen is left as a played one leaves it, black,
   since every caller reveals the next scene with its own fade-in. 1997 quit
   here and asked for the CD, which was the usual reason then. */
static S32 PassOverMovie(const char *name) {
    Log_Error("Video '%s' cannot be played, going on without it", name);

    SetBlackPal();
    BoxReset();
    Cls();
    BoxStaticFullflip();

    HQ_ResumeSamples();
    InitWaitNoKey();
    InitWaitNoInput(I_MENUS);
    Renderer_OweRedraw();
    s_playacf_playing = 0;
    return 0;
}
#endif

S32 PlayAcf(const char *name) {
    if (Control_IsVerbose())
        fprintf(stderr, "[control] modal: PlayAcf '%s' -- cutscene, blocks --exit\n", name);
#ifdef USE_MVIDEO_SMACKER
    {
        if (s_playacf_playing) {
            /* Re-entry guard: avoid same video starting repeatedly (e.g. track/life script every frame). */
            return 0;
        }
        s_playacf_playing = 1;

        S32 n = GetNumAcf(name);
        if (n == -1) {
            if (VideoLogIsEnabled())
                Log_Info("[VIDEO] PlayAcf: video name '%s' not found in ACF list", name);
            s_playacf_playing = 0;
            return 0;
        }

        ListVarGame[FLAG_ACF + (n / 16)] |= (S16)(1 << (n & 15));

        if (!PathAcf[0]) {
            /* No movie bank installed (InitAcf() leaves the path empty when
               there is no video/). The flag above is already set, so scripts
               see the cutscene the way they would one the player skipped. */
            if (VideoLogIsEnabled())
                Log_Info("[VIDEO] PlayAcf: no movie bank, skipping '%s'", name);
            s_playacf_playing = 0;
            return 0;
        }

        StopMusic();
        HQ_PauseSamples();

        smk smkObject = Video_OpenSource(PathAcf, n);
        if (!smkObject) {
            if (VideoLogIsEnabled())
                Log_Info("[VIDEO] PlayAcf: video source failed for index %d", (int)n);
            return PassOverMovie(name);
        }

        SetBlackPal();
        BoxReset();
        Cls();
        BoxUpdate();
        InitWaitNoKey();
        InitWaitNoInput(I_JOY | I_FIRE | I_MENUS);

        unsigned long w = 0, h = 0;
        unsigned long f = 0;
        double usf = 0.0;
        smk_info_all(smkObject, NULL, &f, &usf);
        smk_info_video(smkObject, &w, &h, NULL);
        if (w != 320 || h != 200) {
            smk_close(smkObject);
            Log_Error("Video '%s': a picture of %lux%lu, only 320x200 is supported", name, w, h);
            return PassOverMovie(name);
        }

        U8 a_t = 0, a_c[7] = {0}, a_d[7] = {0};
        unsigned long a_r[7] = {0};
        smk_info_audio(smkObject, &a_t, a_c, a_d, a_r);

        S32 smackflags = SMK_AUDIO_TRACK_0;
        if (!strncasecmp(name, "INTRO", 5) && FlagSpeak) {
            switch (LanguageCD) {
            case 0:
                smackflags |= SMK_AUDIO_TRACK_3;
                break;
            case 1:
                smackflags |= SMK_AUDIO_TRACK_1;
                break;
            case 2:
                smackflags |= SMK_AUDIO_TRACK_2;
                break;
            default:
                smackflags |= SMK_AUDIO_TRACK_3;
                break;
            }
        }

        /* .smk uses track 0 = music, tracks 1/2/3 = FR/DE/EN voice; we mix all requested tracks into one stream so intro has both music and voice. */
        int tracksToPlay[7];
        int numTracks = 0;
        for (int i = 0; i < 7; i++) {
            if ((a_t & (1 << i)) && (smackflags & (1 << i)))
                tracksToPlay[numTracks++] = i;
        }
        if (numTracks > 0) {
            int first = tracksToPlay[0];
            S32 chans = (a_c[first] >= 2) ? 2 : 1;
            S32 is16 = (a_d[first] == 16) ? 1 : 0;
            if (!StartVideoAudio((S32)(U32)a_r[first], chans, is16)) {
                /* non-fatal: continue without video audio */
                numTracks = 0;
            } else {
                ApplyVideoVolume();
            }
        }

        if (VideoLogIsEnabled()) {
            if (!strncasecmp(name, "INTRO", 5) && numTracks > 0) {
                static const char *voiceLang[] = {"FR", "DE", "EN"};
                const char *lang = (LanguageCD >= 0 && LanguageCD <= 2) ? voiceLang[LanguageCD] : "FR";
                if (numTracks > 1) {
                    Log_Info("[VIDEO] PlayAcf: playing '%s' index %d from %s (LanguageCD=%d, voice=%s track %d)",
                             name, (int)n, PathAcf, LanguageCD, lang, tracksToPlay[1]);
                } else {
                    Log_Info("[VIDEO] PlayAcf: playing '%s' index %d from %s (LanguageCD=%d, voice=off)",
                             name, (int)n, PathAcf, LanguageCD);
                }
            } else {
                Log_Info("[VIDEO] PlayAcf: playing '%s' index %d from %s", name, (int)n, PathAcf);
            }
        }

        smk_enable_all(smkObject, SMK_VIDEO_TRACK | a_t);
        bool decodeOk = smk_first(smkObject) != SMK_ERROR;

        /* Frame interval in ms from file (usf = microseconds per frame) for accurate pacing */
        U32 frameMs = (U32)(usf / 1000.0);
        if (frameMs == 0)
            frameMs = 67; /* ~15 fps */

        /* Pre-fill audio buffer before starting playback (like lba2-classic-ida's SoLoud deque).
     * Stream is created paused; we fill it then resume so the device never underruns.
     * Formula: ~2s for long videos (60+ fps), ~1s for medium (30+), ~0.5s for short; avoids
     * underrun at start while not delaying playback too much on brief clips. */
        unsigned long prebufFrames = 0;
        if (decodeOk && numTracks > 0 && f > 8u) {
            prebufFrames = (f > 60u) ? 30u : (f > 30u) ? 25u
                                         : (f > 15u)   ? 15u
                                                       : (unsigned long)(f / 2);
            if (prebufFrames > f)
                prebufFrames = f;
            for (unsigned long p = 0; p < prebufFrames; p++) {
                PushCurrentFrameVideoAudio(smkObject, tracksToPlay, numTracks, a_d, a_r, a_c, usf);
                if (smk_next(smkObject) == SMK_ERROR) {
                    decodeOk = false;
                    break;
                }
            }
            if (decodeOk)
                decodeOk = smk_first(smkObject) != SMK_ERROR;
            if (decodeOk)
                ResumeVideoAudio();
        } else if (decodeOk && numTracks > 0) {
            ResumeVideoAudio();
        }

        T_MOVIE_RECT rect = {NULL, 0, 0, 0, 0, NULL};
        LayOutMovie(&rect);

        U8 *pal = NULL;
        U32 videoStartTicks = 0;
        int videoFrozen = 0; // console open or focus lost -> hold the frame
        int everFocused = 0; // set once the window is focused; a never-focused run
                             // (e.g. a headless capture) then never freezes
        U32 freezeStart = 0; // clock reading when the freeze began
        if (!decodeOk) {
            Log_Error("Video '%s': unable to read initial frames", name);
            goto fin_play;
        }
        for (unsigned long c = 0; c < f; c++) {
            /* Push this frame's audio (skip for c < prebufFrames, already in stream from pre-fill) */
            if (numTracks > 0 && c >= prebufFrames) {
                PushCurrentFrameVideoAudio(smkObject, tracksToPlay, numTracks, a_d, a_r, a_c, usf);
            }

            LayOutMovie(&rect);
            DrawMovieFrame(smkObject, &rect, &pal);

            BoxStaticAdd(0, 0, (S32)(ModeDesiredX - 1), (S32)(ModeDesiredY - 1));
            BoxUpdate();

            /* Harness one-shot capture — saves a frame past the cinematic's
               initial fade-in (frame 0 is uniformly black for the INTRO smk; we
               pick a later frame so the golden is meaningful regardless of
               whether audio init / pre-fill is enabled). Taken after the
               present, so under a GPU renderer it is the frame the window
               showed; software writes Log, which the present does not change.
               Either way it is written before the fade-to-black at fin_play. */
            if (s_video_capture_path[0] && c >= 25u) {
                if (!Control_ScreenshotWindow(s_video_capture_path))
                    Control_NoteScreenshot(s_video_capture_path,
                                           SavePNG(s_video_capture_path, Log, (S32)ModeDesiredX,
                                                   (S32)ModeDesiredY, pal ? pal : PtrPal));
                s_video_capture_path[0] = '\0';
                goto fin_play;
            }

            /* Pace each frame against whatever clock is timing this run
               (Timer_ClockSource): the host clock in an ordinary session, and the
               pinned virtual clock under --fixed-dt or a session recording. An
               ordinary session reads g_platform.system.ticks_ms either way and is unchanged.

               Under a pinned clock the distinction is what makes a video replay. This
               wait polls input every iteration, so how long it runs decides how much
               of a recorded input stream the video consumes, and it is also the only
               thing moving the clock across the video. Measured against the wall,
               neither is the same twice: the same session recorded twice held 888
               ticks over 35328 polls and 859 over 35264, and each replay diverged on
               the tick the video started with 1.8 and 1.3 seconds of clock drift.
               Measured against the pinned clock both are arithmetic. */
            if (c == 0)
                videoStartTicks = Timer_ClockSource();
            U32 now = Timer_ClockSource();
            U32 nextAt = videoStartTicks + (c + 1) * frameMs;
            for (;;) {
                MyGetInput();
                ManageTime();
                if (MyKey == K_ESC || (Input & I_MENUS))
                    goto fin_play;
                /* A console command that poll ran may have changed the render
                   size. Log is a new one then, so the frame showing is drawn
                   into it at its size, held or not. */
                if (LayOutMovie(&rect)) {
                    if (VideoLogIsEnabled())
                        Log_Info("[VIDEO] laid out again for %ux%u", (unsigned)rect.screenW, (unsigned)rect.screenH);
                    DrawMovieFrame(smkObject, &rect, &pal);
                    BoxStaticAdd(0, 0, (S32)(ModeDesiredX - 1), (S32)(ModeDesiredY - 1));
                    BoxUpdate();
                }
                if (AppActive)
                    everFocused = 1;
                /* Freeze the cinematic while the console is open or the window has
                   lost focus (only once it was focused: a never-focused window such
                   as a headless capture keeps playing rather than freezing at frame
                   0). Hold the current frame and pause its audio. The frame schedule
                   is a deadline on a clock that keeps running while the frame is
                   held, so re-base it on resume, otherwise playback fast-forwards to
                   catch up and the (paused, then resumed) audio lags the video. */
                if (Console_IsOpen() || (everFocused && !AppActive)) {
                    if (!videoFrozen) {
                        if (numTracks > 0)
                            PauseVideoAudio();
                        if (VideoLogIsEnabled())
                            Log_Info("[VIDEO] frozen (console open or unfocused)");
                        freezeStart = Timer_ClockSource();
                        videoFrozen = 1;
                    }
                    BoxStaticAdd(0, 0, (S32)(ModeDesiredX - 1), (S32)(ModeDesiredY - 1));
                    BoxUpdate();
                    continue;
                }
                if (videoFrozen) {
                    U32 pausedMs = Timer_ClockSource() - freezeStart;
                    videoStartTicks += pausedMs; // shift the whole schedule forward
                    nextAt += pausedMs;
                    if (numTracks > 0) {
                        /* A volume written in the console while the movie was frozen. */
                        ApplyVideoVolume();
                        ResumeVideoAudio();
                    }
                    if (VideoLogIsEnabled())
                        Log_Info("[VIDEO] resumed (rebased +%u ms)", (unsigned)pausedMs);
                    videoFrozen = 0;
                }
                now = Timer_ClockSource();
                if (now >= nextAt)
                    break;
                /* Nothing else moves a pinned clock in here: the tick advance is in
                   MainLoop, which this loop is not, and the frame was presented before
                   the wait rather than inside it. So the wait mints the step it is
                   waiting out, or the deadline above never arrives. The polled form,
                   because this loop takes a fresh reading every iteration; the other
                   one would mint a second step and sleep out the real time it stands
                   for (LIB386/H/SYSTEM/TIMER.H).

                   The sleep is the alternative rather than a companion. It is what
                   makes an unpinned wait cheap; under a pinned clock the pacing funnel
                   already decides whether a minted step costs wall time (a player's
                   recording pays for it, a batch replay does not), so sleeping here
                   would charge for the same step twice. */
                if (Timer_FixedDtActive())
                    Timer_FixedDtPumpPolled();
                else
                    g_platform.system.delay_ms(1); /* avoid busy-spin, re-check input each time */
            }

            if (smk_next(smkObject) == SMK_ERROR) {
                Log_Error("Video '%s': unable to read frame %lu", name, c + 1);
                goto fin_play;
            }
        }

    fin_play:
        StopVideoAudio();

        /* `pal` points into the smk struct (smk_get_palette returns an inline member),
           so copy it out before smk_close frees that struct -- FadeToBlack below reads
           all 768 bytes. Fall back to PtrPal if the first frame never decoded. */
        U8 lastFramePal[768];
        memcpy(lastFramePal, pal ? pal : PtrPal, sizeof(lastFramePal));

        smk_close(smkObject);

        /* Original contract: fade the video out to black and leave the screen black,
           so the scene load stays hidden and the caller's fade-in (FlagFade) reveals
           the next scene. The port used to restore the pre-video scene bright here
           ("so we don't leave a black screen"), which un-blacked the screen under
           every LM_PLAY_ACF / TM_PLAY_ACF / menu-FMV caller and flashed the scene one
           frame before the fade-in (#404). */
        FadeToBlack(lastFramePal);
        Cls();
        BoxStaticFullflip();
        SetBlackPal();

        HQ_ResumeSamples();
        InitWaitNoKey();
        InitWaitNoInput(I_MENUS);
        Renderer_OweRedraw();
        s_playacf_playing = 0;
        return MyKey;
    }
#else
    fprintf(stderr, "PlayAcf: '%s' skipped (video backend is null; build with -DMVIDEO_BACKEND=smacker for video)\n", name);
    return 0;
#endif
}

//---------------------------------------------------------------------------
