#include "BODYVIEW.H"

#include "CLI_ARGS.H"
#include "CONTROL.H"
#include "DIRECTORIES.H"
#include "GAMEPROFILE.H"
#include "RES_DISCOVERY.H"
#include "SAVEGAME_LOAD_BOUNDS.H"

#include <3D/CAMERA.H>
#include <3D/LIGHT.H>
#include <3D/PROJ.H>
#include <FILEIO/SAVEPNG.H>
#include <OBJECT/AFF_OBJ.H>
#include <POLYGON/POLY.H>
#include <SVGA/CLIP.H>
#include <SVGA/SCREEN.H>
#include <SVGA/SCREENXY.H>
#include <SVGA/VIDEO.H>
#include <SYSTEM/DISCIMG.H>
#include <SYSTEM/HQFILE.H>
#include <SYSTEM/HQR.H>
#include <SYSTEM/LIMITS.H>
#include <SYSTEM/LOG.H>
#include <SYSTEM/LZ.H>
#include <SYSTEM/STRING.H>

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#define VIEW_WIDTH 640 /* without --resolution */
#define VIEW_HEIGHT 480
#define VIEW_MARGIN 8 /* pixels left free around each of the four */
#define NB_VIEWS 4

/* The offsets inside an LBA1 body are 16 bits wide, so none is larger. */
#define ENTRY_MAX 65536
/* What LoadEntry works in: the entry, and behind it the bytes it is unpacked from. HQF_Init lets
   those be more than the entry by RECOVER_AREA at most. */
#define ENTRY_ROOM (2 * ENTRY_MAX + RECOVER_AREA)

/* One entry of one of the game's HQR files, at the start of \p buffer. Returns its size, or 0 with
   the reason in the log. HQF_LoadClose reads entries too, but believes what it unpacks: this is
   for a file that may be damaged. */
static S32 LoadEntry(U8 *buffer, const char *hqr, S32 index) {
    U8 *packed = buffer + ENTRY_MAX;
    COMPRESSED_HEADER header;
    char path[ADELINE_MAX_PATH];
    U32 size;
    S32 whole = FALSE;

    GetResPath(path, ADELINE_MAX_PATH, hqr);
    size = HQF_Init(path, index);
    if (size == 0 || size > ENTRY_MAX) {
        HQF_Close();
        Log_Error("%s has no entry %d that can be read", path, (int)index);
        return 0;
    }

    /* HQF_Init has checked the header, and stands behind it. */
    Seek(HQF_File, -(S32)sizeof(header), SEEK_FROM_CURRENT);
    if (Read(HQF_File, &header, sizeof(header)) == (S32)sizeof(header)) {
        HQR_HeaderFromLE(&header);
        if (header.CompressMethod == 0)
            whole = Read(HQF_File, buffer, size) == (S32)size;
        else if (header.CompressMethod == 1) /* LZSS, the one way LBA1 packs */
            whole = Read(HQF_File, packed, header.CompressedSizeFile) == (S32)header.CompressedSizeFile &&
                    SaveLoadExpandLZ(buffer, size, packed, header.CompressedSizeFile);
    }
    HQF_Close();
    if (!whole) {
        Log_Error("Entry %d of %s is cut short or damaged", (int)index, path);
        return 0;
    }
    return (S32)size;
}

/* The body from one side, about the point of the screen given. FALSE when none of it shows. */
static S32 DrawSide(void *body, S32 side, S32 x, S32 y) {
    T_OBJ_3D obj;

    /* All zero, the pose is the body's own: no group turned or moved. */
    memset(&obj, 0, sizeof(obj));
    obj.Beta = side * (4096 / NB_VIEWS);
    obj.Body.Ptr = body;
    SetIsoProjection(x, y);
    return ObjectDisplay(&obj);
}

/* The body from four sides, two over two, as large as they go. */
static S32 DrawBody(void *body) {
    const S32 cellW = (S32)ModeDesiredX / 2;
    const S32 cellH = (S32)ModeDesiredY / 2;
    S32 xReach = 1, yMin = 0, yMax = 1;
    S32 shown = 0;
    S32 scale, side;

    /* Once at the game's own scale, for the box the renderer finds around each. */
    SetIsoScale(ISO_SCALE_ONE);
    for (side = 0; side < NB_VIEWS; side++) {
        if (!DrawSide(body, side, cellW, cellH))
            continue;
        shown++;
        if (cellW - ScreenXMin > xReach)
            xReach = cellW - ScreenXMin;
        if (ScreenXMax - cellW > xReach)
            xReach = ScreenXMax - cellW;
        if (ScreenYMin - cellH < yMin)
            yMin = ScreenYMin - cellH;
        if (ScreenYMax - cellH > yMax)
            yMax = ScreenYMax - cellH;
    }
    if (shown == 0)
        return FALSE;
    memset(Log, 0, ModeDesiredX * ModeDesiredY);

    scale = (cellW / 2 - VIEW_MARGIN) * ISO_SCALE_ONE / xReach;
    if ((cellH - 2 * VIEW_MARGIN) * ISO_SCALE_ONE / (yMax - yMin) < scale)
        scale = (cellH - 2 * VIEW_MARGIN) * ISO_SCALE_ONE / (yMax - yMin);
    SetIsoScale(scale);
    for (side = 0; side < NB_VIEWS; side++) {
        DrawSide(body, side, (side % 2) * cellW + cellW / 2,
                 (side / 2) * cellH + cellH / 2 - ISO_PX(yMin + yMax) / 2);
    }
    Log_Info("Drawn at %d.%02d times the game's scale", (int)(IsoScale / ISO_SCALE_ONE),
             (int)(IsoScale % ISO_SCALE_ONE * 100 / ISO_SCALE_ONE));
    return TRUE;
}

/* The renderer as a scene without a palette's shades leaves it, over a black picture. */
static S32 InitView(const T_GAME_PROFILE *profile) {
    const U32 width = Control_HasResolution() ? (U32)Control_GetResolutionX() : VIEW_WIDTH;
    const U32 height = Control_HasResolution() ? (U32)Control_GetResolutionY() : VIEW_HEIGHT;

    if (!CreateScreenMemory(width, height))
        return FALSE;
    ModeResX = width; /* no window sets them, and the clipping goes by them */
    ModeResY = height;
    SetClipWindow(0, 0, (S32)width - 1, (S32)height - 1);
    SetClip(0, 0, (S32)width - 1, (S32)height - 1);
    SetIsoProjection(0, 0); /* before the camera: an isometric one doesn't turn */
    SetPosCamera(0, 0, 0);
    SetAngleCamera(0, 0, 0);
    SetLightVector(profile->AlphaLight, profile->BetaLight, 0);
    return TRUE;
}

static S32 DrawEntry(const T_GAME_PROFILE *profile, S32 index, U8 *buffer, U8 *body, U8 *palette,
                     const char *picture) {
    const T_BODY_HEADER *header = (const T_BODY_HEADER *)body;
    const char *why = NULL;
    S32 size;

    size = LoadEntry(buffer, profile->PaletteHqr, profile->PaletteEntry);
    if (size == 0)
        return FALSE;
    if (size < 256 * 3) {
        Log_Error("The palette in %s is cut short", profile->PaletteHqr);
        return FALSE;
    }
    memcpy(palette, buffer, 256 * 3);

    size = LoadEntry(buffer, profile->BodyHqr, index);
    if (size == 0)
        return FALSE;
    if (!profile->LoadBody(buffer, size, body, profile->BodyMaxSize, &why)) {
        Log_Error("Body %d of %s is refused: %s", (int)index, profile->BodyHqr, why);
        return FALSE;
    }
    Log_Info("Body %d of %s: %d points in %d groups, %d polygons, %d lines, %d spheres", (int)index,
             profile->BodyHqr, (int)header->NbPoints, (int)header->NbGroupes, (int)header->NbPolys,
             (int)header->NbLines, (int)header->NbSpheres);

    if (!DrawBody(body)) {
        Log_Error("Body %d of %s has nothing to draw", (int)index, profile->BodyHqr);
        return FALSE;
    }
    return SavePNG((char *)picture, Log, (S32)ModeDesiredX, (S32)ModeDesiredY, palette);
}

/*--------------------------------------------------------------------------*/
const char *BodyView_Asked(int argc, char *argv[]) {
    int i = 1;

    while (i < argc) {
        const int arity = Cli_FlagArity(argv[i]);

        if (arity == 1 && i + 1 < argc && !strcmp(argv[i], "--body"))
            return argv[i + 1];
        i += arity > 0 ? 1 + arity : 1;
    }
    return NULL;
}

int BodyView_Run(int argc, char *argv[], const char *userDir) {
    const T_GAME_PROFILE *profile = GameProfile_Get();
    const char *asked = BodyView_Asked(argc, argv);
    const char *picture = Control_GetScreenshotPath();
    char resDir[ADELINE_MAX_PATH] = "";
    U8 palette[256 * 3];
    U8 *buffer;
    U8 *body;
    char *end = NULL;
    long index = asked ? strtol(asked, &end, 10) : 0;
    int status = EXIT_FAILURE;
    int i;

    if (!asked || !picture) {
        Log_Error("The engine doesn't play %s. What it can do with its files is draw one of its "
                  "bodies: --body <n> --screenshot <path>",
                  profile->Name);
        return EXIT_FAILURE;
    }
    if (end == asked || *end != '\0' || index < 0 || index > 0xFFFF) {
        Log_Error("--body takes the number of an entry, not '%s'", asked);
        return EXIT_FAILURE;
    }

    for (i = 1; i < argc; i++) {
        if (!ade_strcasecmp(argv[i], "--game-dir") || !ade_strcasecmp(argv[i], "--data-dir"))
            break;
    }
    if (i == argc) {
        Log_Error("--game %s needs --game-dir <folder>, the one with %s in it", profile->Name,
                  profile->ResMarker);
        return EXIT_FAILURE;
    }
    Directories_SetResMarker(profile->ResMarker);
    if (!ResolveGameDataDir(resDir, ADELINE_MAX_PATH, &argc, argv))
        return EXIT_FAILURE; /* it has said why */
    InitDirectories(userDir, resDir, userDir, "", 0);
    DiscImage_Mount(resDir, Directories_GetResMarker());

    buffer = (U8 *)malloc(ENTRY_ROOM);
    body = (U8 *)malloc((size_t)profile->BodyMaxSize);
    if (buffer && body && InitView(profile) &&
        DrawEntry(profile, (S32)index, buffer, body, palette, picture))
        status = EXIT_SUCCESS;
    free(body);
    free(buffer);
    return status;
}
