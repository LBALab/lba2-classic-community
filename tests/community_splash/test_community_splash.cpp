/* Host test: the community splash (SOURCES/COMMUNITY_SPLASH.CPP) with the picture the program
 * holds, assets/splash/community.pcx. What a picture has to be, that anything else is refused
 * without a byte written past its end, and where the splash puts it and its line of text. */
#include "COMMUNITY_SPLASH.H"

#include "COMMON.H"
#include "COMMUNITY_PCX.H"
#include "GAMEMENU.H"
#include "IMAGE_LOAD.H"

#include <SVGA/FONT.H>
#include <SVGA/SCREEN.H>
#include <SYSTEM/STRING.H>

#include <stdio.h>
#include <string.h>

#include <vector>

static int Failures;
static void Check(bool ok, const char *what) {
    if (ok)
        return;
    printf("FAIL: %s\n", what);
    Failures++;
}

/* The engine's side: a frame, and a font of 10 pixels a letter that notes what it is given
 * and draws one pixel of it. */
#define FRAME_MAX (1280 * 720)
static U8 Frame[FRAME_MAX];
void *Log = Frame;
U32 ModeDesiredX = 640, ModeDesiredY = 480;
U8 ColMask;
static S32 FontX, FontY, FontCalls;
static char FontText[128];
S32 SizeFont(char *str) { return (S32)strlen(str) * 10; }
S32 Font(S32 x, S32 y, const char *str) {
    FontX = x, FontY = y, FontCalls++;
    snprintf(FontText, sizeof(FontText), "%s", str);
    Frame[y * (S32)ModeDesiredX + x] = ColMask;
    return 0;
}
void CopyUtf8ToCp850(char *dst, size_t size, const char *src) { snprintf(dst, size, "%s", src); }
const char *GetLocalizedMenuLabel(MenuLocalizedLabel label) {
    return label == MENU_LABEL_COMMUNITY_PORT ? "the line" : "another";
}
extern "C" U32 Load_HQR(const char *, void *, S32) { return 0; }

#define GUARD 64
static std::vector<U8> Pixels(IMAGE_STAGING_BYTES + GUARD, 0xCD);
static std::vector<U8> Palette(768 + GUARD, 0xCD);

/* Reads <file> with a guard after both buffers. */
static U32 Read(const std::vector<U8> &file) {
    /* a copy of exactly its size, so that a read past its end is one past the block's */
    U8 *exact = new U8[file.size() ? file.size() : 1];
    if (file.size())
        memcpy(exact, &file[0], file.size());
    U32 got = CommunitySplash_ReadPcx(exact, (U32)file.size(), &Pixels[0], &Palette[0]);
    delete[] exact;
    for (int i = 0; i < GUARD; i++)
        if (Pixels[IMAGE_STAGING_BYTES + i] != 0xCD || Palette[768 + i] != 0xCD) {
            Check(false, "wrote past the end");
            break;
        }
    return got;
}

/* On a frame of w x h with PictureSize <fit>, where the picture is to be pw x ph. */
static void TestDraw(U32 w, U32 h, S32 fit, U32 pw, U32 ph) {
    static U8 staging[IMAGE_STAGING_BYTES], palette[768];
    ImageStaging = staging;
    ModeDesiredX = w, ModeDesiredY = h, FontCalls = 0, PictureSize = fit;
    memset(Frame, 0xEE, sizeof(Frame));
    Check(CommunitySplash_Draw(palette) == IMAGE_STAGING_BYTES, "drawn");
    Check(!memcmp(palette, &Palette[0], 768), "the picture's colours");
    const U32 left = (w - pw) / 2, top = (h - ph) / 2;
    const U32 lineX = 320 - 40, lineY = 384;
    bool picture = true, around = true, line = true;
    for (U32 y = 0; y < h; y++)
        for (U32 x = 0; x < w; x++) {
            const U8 got = Frame[y * w + x];
            if (x >= left && x < left + pw && y >= top && y < top + ph) {
                const U32 px = (x - left) * 640 / pw, py = (y - top) * 480 / ph;
                if (px == lineX && py == lineY)
                    line = line && got == 255;
                else
                    picture = picture && got == Pixels[py * 640 + px];
            } else
                around = around && got == Pixels[0];
        }
    Check(picture, "the picture in the middle");
    Check(around, "its first pixel's colour round it");
    Check(line, "the line enlarged with it");
    Check(FontCalls == 1 && !strcmp(FontText, "the line") && ColMask == 255, "one line of text, in colour 255");
    Check(FontX == (S32)w / 2 - 40 && FontY == ((S32)h - 480) / 2 + 384, "the line centred under the name");
}

int main() {
    const std::vector<U8> good(COMMUNITY_PCX, COMMUNITY_PCX + sizeof(COMMUNITY_PCX));

    /* The picture itself. The GPU renderers' overlay sees through entry 0, so it has to be black. */
    Check(Read(good) == IMAGE_STAGING_BYTES, "the picture reads");
    Check(!Palette[0] && !Palette[1] && !Palette[2], "entry 0 is black");
    const U8 *ink = &Palette[255 * 3], *ground = &Palette[Pixels[0] * 3];
    int apart = 0;
    for (int i = 0; i < 3; i++)
        apart += ink[i] > ground[i] ? ink[i] - ground[i] : ground[i] - ink[i];
    Check(apart > 200, "the line's colour stands out from the ground");
    bool room = true;
    for (int i = 640 * 384; i < 640 * 430; i++)
        room = room && Pixels[i] == Pixels[0];
    Check(room, "nothing drawn where the line goes");
    TestDraw(640, 480, 1, 640, 480);
    TestDraw(1280, 720, 1, 960, 720);
    TestDraw(1280, 720, 0, 640, 480);

    /* Not a picture, or not all of one. */
    const std::vector<U8> trailer(good.end() - 769, good.end());
    Check(Read(std::vector<U8>()) == 0, "an empty file");
    for (size_t size = 0; size < good.size(); size += size < 2000 ? 1 : 997)
        if (Read(std::vector<U8>(good.begin(), good.begin() + size))) {
            Check(false, "a file cut short");
            break;
        }
    for (size_t size = 128; size < good.size() - 769; size += 991) {
        std::vector<U8> shorter(good.begin(), good.begin() + size);
        shorter.insert(shorter.end(), trailer.begin(), trailer.end());
        if (Read(shorter)) {
            Check(false, "a file with its end but not all of its lines");
            break;
        }
    }
    static const int fields[] = {0, 1, 2, 3, 4, 8, 9, 10, 11, 65, 66, 67};
    for (size_t i = 0; i < sizeof(fields) / sizeof(fields[0]); i++) {
        std::vector<U8> other(good);
        other[fields[i]] ^= 1;
        Check(Read(other) == 0, "another kind of PCX");
    }
    std::vector<U8> runs(good.begin(), good.begin() + 128);
    for (U32 done = 0; done + 63 <= IMAGE_STAGING_BYTES; done += 63)
        runs.push_back(0xFF), runs.push_back(7);
    std::vector<U8> over(runs), whole(runs), dangling(runs);
    over.push_back(0xFF), over.push_back(7);
    whole.push_back(0xC0 | (IMAGE_STAGING_BYTES % 63)), whole.push_back(7);
    dangling.push_back(0xC0 | (IMAGE_STAGING_BYTES % 63));
    over.insert(over.end(), trailer.begin(), trailer.end());
    whole.insert(whole.end(), trailer.begin(), trailer.end());
    dangling.insert(dangling.end(), trailer.begin(), trailer.end());
    Check(Read(whole) == IMAGE_STAGING_BYTES, "runs that end with the picture");
    Check(Read(over) == 0, "a run past the end of the picture");
    Check(Read(dangling) == 0, "a run with no colour after it");

    if (!Failures)
        printf("community splash: ok\n");
    return Failures ? 1 : 0;
}
