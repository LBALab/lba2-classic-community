#include "COMMUNITY_SPLASH.H"

#include "COMMON.H"
#include "COMMUNITY_PCX.H" /* COMMUNITY_PCX, generated from assets/splash */
#include "GAMEMENU.H"      /* GetLocalizedMenuLabel */
#include "IMAGE_LOAD.H"
#include "UI_LAYOUT.H"

#include <SVGA/FONT.H>
#include <SVGA/SCREEN.H>
#include <SYSTEM/STRING.H>

#include <string.h>

S32 CommunitySplash = FALSE;

/* Where the line under the name goes, from the picture's top, and its colour. */
#define LINE_TOP 384
#define LINE_COLOUR 255

#define PCX_HEADER 128
#define PCX_PALETTE 769 /* at the end: a 12, then red, green and blue 256 times */

U32 CommunitySplash_ReadPcx(const U8 *file, U32 size, U8 *pixels, U8 *palette) {
    /* Version 5, runs, 8 bits a plane, from 0 0 to 639 479; then one plane, 640 bytes a line. */
    static const U8 head[] = {10, 5, 1, 8, 0, 0, 0, 0, 639 & 255, 639 >> 8, 479 & 255, 479 >> 8};
    static const U8 plane[] = {1, 640 & 255, 640 >> 8};
    const U8 *src = file + PCX_HEADER;
    const U8 *end;
    U32 done = 0;

    if (size < PCX_HEADER + PCX_PALETTE || memcmp(file, head, sizeof(head)) != 0 ||
        memcmp(file + 65, plane, sizeof(plane)) != 0 || file[size - PCX_PALETTE] != 12)
        return 0;

    end = file + size - PCX_PALETTE;
    while (done < IMAGE_STAGING_BYTES) {
        U32 run = 1;

        if (src < end && *src >= 0xC0)
            run = *src++ & 0x3F;
        if (src >= end || run > IMAGE_STAGING_BYTES - done)
            return 0;
        memset(pixels + done, *src++, run);
        done += run;
    }
    memcpy(palette, end + 1, 768);
    return done;
}

U32 CommunitySplash_Draw(U8 *palette) {
    char line[128];

    if (!CommunitySplash_ReadPcx(COMMUNITY_PCX, sizeof(COMMUNITY_PCX), ImageStaging, palette))
        return 0;

    /* The picture's first pixel is what is round it on a larger frame, as round Adeline's. */
    memset(Log, ImageStaging[0], (size_t)ModeDesiredX * (size_t)ModeDesiredY);
    Image_RenderCenteredFromStaging(Log);

    CopyUtf8ToCp850(line, sizeof(line), GetLocalizedMenuLabel(MENU_LABEL_COMMUNITY_PORT));
    ColorFont(LINE_COLOUR);
    Font(UI_CENTER_X - SizeFont(line) / 2,
         ((S32)ModeDesiredY - IMAGE_AUTHORED_HEIGHT) / 2 + LINE_TOP, line);
    return IMAGE_STAGING_BYTES;
}
