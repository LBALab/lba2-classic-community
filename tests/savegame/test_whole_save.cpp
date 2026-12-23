/* A whole save, made up, written and read back by the engine's own code
 * (SOURCES/SAVEGAME.CPP), and refused when it is cut short or damaged (#947).
 * No game data: save_world.cpp has the globals the code works on. */

#include "C_EXTERN.H"
#include "INPUT.H"
#include "SAVEGAME.H"
#include "SAVEGAME_WIRE.H"

#include <SYSTEM/LOG.H>

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <string>
#include <vector>

#include "save_world.h"

extern S32 InvSelect, LastMyJoy, LastMyFire, LastJoyFlag;

typedef std::vector<U8> Bytes;

static int Failures = 0;
#define CHECK(cond, ...)                             \
    do {                                             \
        if (!(cond)) {                               \
            if (++Failures <= 20) {                  \
                printf("line %d: " #cond, __LINE__); \
                printf("  " __VA_ARGS__);            \
                printf("\n");                        \
            }                                        \
        }                                            \
    } while (0)

/* ---- the made-up game ---- */

static U32 Seed;
static U8 NextByte() {
    Seed = Seed * 1103515245u + 12345u;
    return (U8)(Seed >> 16);
}
static void Fill(void *p, size_t n) {
    for (size_t i = 0; i < n; i++)
        ((U8 *)p)[i] = NextByte();
}

/* What a save holds of the game, but for what LoadContexte works out anew. */
#define EACH_GLOBAL(X)                                                                                                            \
    X(Comportement)                                                                                                               \
    X(MagicLevel)                                                                                                                 \
    X(MagicPoint) X(NbLittleKeys) X(NbCloverBox) X(SceneStartX) X(SceneStartY)                                                    \
        X(SceneStartZ) X(StartXCube) X(StartYCube) X(StartZCube) X(Weapon) X(NumObjFollow)                                        \
            X(SaveComportementHero) X(SaveBodyHero) X(LastMyFire) X(LastMyJoy) X(LastInput) X(LastJoyFlag) X(Bulle)               \
                X(ActionNormal) X(InventoryAction) X(MagicBall) X(MagicBallType) X(MagicBallCount) X(MagicBallFlags)              \
                    X(FlagClimbing) X(StartYFalling) X(CameraZone) X(InvSelect) X(ExtraConque) X(PingouinActif)                   \
                        X(VueDistance) X(AlphaCam) X(BetaCam) X(GammaCam) X(AddBetaCam) X(VueOffsetX) X(VueOffsetY) X(VueOffsetZ) \
                            X(CinemaMode) X(TimerCinema) X(LastYCinema) X(DebCycleCinema) X(DureeCycleCinema) X(AnimateTexture)   \
                                X(ParmSampleDecalage) X(ParmSampleFrequence) X(ParmSampleVolume) X(NumBuggy) X(CurrentArdoise)    \
                                    X(NbArdoise) X(VueCamera) X(ListVarGame) X(ListVarCube) X(ListBuggy) X(ListArdoise)

#define EACH_OBJET_FIELD(X)                                                                                            \
    X(GenBody)                                                                                                         \
    X(Col)                                                                                                             \
    X(GenAnim) X(NextGenAnim) X(OldPosX) X(OldPosY) X(OldPosZ) X(Info) X(Info1) X(Info2)                               \
        X(Info3) X(Coord) X(SizeSHit) X(HitBy) X(HitForce) X(LifePoint) X(OptionFlags) X(Sprite)                       \
            X(OffsetLabelTrack) X(IndexFile3D) X(Armure) X(XMin) X(XMax) X(YMin) X(YMax) X(ZMin) X(ZMax)               \
                X(OldBeta) X(BoundAngle) X(OffsetTrack) X(SRot) X(OffsetLife) X(AnimDial) X(CarryBy) X(Move) X(ObjCol) \
                    X(ZoneSce) X(LabelTrack) X(MemoLabelTrack) X(MemoComportement) X(Flags) X(WorkFlags) X(DoorWidth)  \
                        X(FlagAnim) X(CodeJeu) X(ExeSwitch) X(SampleAlways) X(SampleVolume)

static S_ONE_DOT Dots[MAX_FLOWS][MAX_FLOW_DOTS];

/* Every byte of the state differs from what `seed` gives another call. The
 * scene's lists get nothing in them unless `full`. */
static void MakeGame(U32 seed, S32 nbobjets, S32 full) {
    S32 n, i, offset;

    Seed = seed;
#define X(name) Fill(&name, sizeof(name));
    EACH_GLOBAL(X)
#undef X
    NbGoldPieces = NextByte();
    NbZlitosPieces = NextByte();
    Checksum = 0x1234; /* the scenario's, not the game's */
    PtrZoneClimb = (T_ZONE *)(uintptr_t)(full ? seed & 0xffff : 0);

    for (n = 0; n < MAX_OBJECTIF + MAX_CUBE; n++)
        TabArrow[n].FlagHolo = NextByte() & 3;
    Fill(TabInv, sizeof(T_INV_OBJ) * MAX_INVENTORY);
    Fill(ListDart, sizeof(T_DART) * MAX_DARTS);

    NbObjets = nbobjets;
    Fill(ListObjet, sizeof(T_OBJET) * MAX_OBJETS);
    for (n = 0; n < MAX_OBJETS; n++)
        ListObjet[n].IndexFile3D = NextByte();

    Fill(PtrScene, SCENE_BYTES);
    NbPatches = full ? 12 : 0;
    for (n = 0, offset = 7; n < NbPatches; n++) {
        static const S16 sizes[4] = {1, 2, 4, 9};
        ListPatches[n].Size = sizes[n & 3];
        ListPatches[n].Offset = (S16)offset;
        offset += ListPatches[n].Size + 3;
    }

    Fill(ListExtra, sizeof(T_EXTRA) * MAX_EXTRAS);
    for (n = 0; n < MAX_EXTRAS; n++)
        ListExtra[n].Sprite = full && n < 5 ? n : -1;

    NbZones = full ? 6 : 0;
    Fill(ListZone, sizeof(T_ZONE) * MAX_ZONES);
    for (n = 0; n < MAX_ZONES; n++)
        ListZone[n].Type = 0;

    Fill(ListIncrustDisp, sizeof(T_INCRUST_DISP) * MAX_INCRUST_DISP);
    for (n = 0; n < MAX_INCRUST_DISP; n++)
        ListIncrustDisp[n].Num = full && n < 3 ? n : -1;

    Fill(ListPartFlow, sizeof(S_PART_FLOW) * MAX_FLOWS);
    Fill(Dots, sizeof(Dots));
    for (n = 0; n < MAX_FLOWS; n++) {
        ListPartFlow[n].NbDot = full && n < 2 ? 4 + n : 0;
        ListPartFlow[n].PtrListDot = Dots[n];
        for (i = 0; i < MAX_FLOW_DOTS; i++)
            Dots[n][i].Mode = 1 + i;
    }
}

/* What a load finds in place: the scene's own lists, and nothing of the save. */
static void OtherGame() {
    T_PATCH patches[MAX_PATCHES];

    memcpy(patches, ListPatches, sizeof(patches));
    MakeGame(0xdeadbeef, 1, FALSE);
    memcpy(ListPatches, patches, sizeof(patches));
    for (S32 n = 0; n < MAX_OBJECTIF + MAX_CUBE; n++)
        TabArrow[n].FlagHolo = 0; /* a load only adds to it */
}

static U8 Context[SIZE_BUFFER_VALIDE_POS];

static Bytes WriteContext(S32 timer) {
    PtrSave = Context;
    SaveContexte(timer);
    return Bytes(Context, PtrSave);
}

static Bytes WriteScene() {
    PtrSave = Context;
    SaveContexteScene();
    return Bytes(Context, PtrSave);
}

/* The first `n` bytes, in a block of just that size, so that a memory checker
 * sees a read past it too. */
static S32 ReadContext(const Bytes &save, size_t n, S32 abi, S32 *timer, S32 scene) {
    U8 *block = (U8 *)malloc(n ? n : 1);
    S32 r;

    memcpy(block, &save[0], n);
    PtrSave = block;
    SaveLoadSetReadLimit(block + n);
    SaveLoadSetAbi(abi);
    r = scene ? LoadContexteScene() : LoadContexte(timer);
    if (r != SAVELOAD_CTX_ERR)
        CHECK(PtrSave == block + n, "%d bytes left", (int)(block + n - PtrSave));
    SaveLoadSetAbi(SAVELOAD_ABI_AUTO);
    SaveLoadClearReadLimit();
    free(block);
    return r;
}

/* ---- the tests ---- */

static void TestContext(U32 seed, S32 nbobjets, S32 full, S32 abi) {
    S32 timer = 0, n;
    Bytes first, again;
    std::vector<T_OBJET> objets;
    Bytes scene;
    S32 gold, zlitos;

    MakeGame(seed, nbobjets, full);
    first = WriteContext(123456789);

#define X(name)       \
    Bytes was_##name( \
        (U8 *)&(name), (U8 *)&(name) + sizeof(name));
    EACH_GLOBAL(X)
#undef X
    objets.assign(ListObjet, ListObjet + nbobjets);
    scene.assign(PtrScene, PtrScene + SCENE_BYTES);
    gold = NbGoldPieces;
    zlitos = NbZlitosPieces;

    OtherGame();
    CHECK(ReadContext(first, first.size(), abi, &timer, FALSE) == 0, "seed %u", (unsigned)seed);

    CHECK(timer == 123456789);
#define X(name) CHECK(!memcmp(&(name), &was_##name[0], sizeof(name)), "seed %u", (unsigned)seed);
    EACH_GLOBAL(X)
#undef X
    CHECK(NbGoldPieces == gold && NbZlitosPieces == zlitos);
    CHECK(NbObjets == nbobjets);
    for (n = 0; n < nbobjets; n++) {
#define X(name) CHECK(!memcmp(&ListObjet[n].name, &objets[n].name, sizeof(objets[n].name)), "object %d", (int)n);
        EACH_OBJET_FIELD(X)
#undef X
    }
    for (n = 0; n < NbPatches; n++)
        CHECK(!memcmp(PtrScene + ListPatches[n].Offset, &scene[ListPatches[n].Offset], ListPatches[n].Size),
              "patch %d", (int)n);

    /* The rest (extras, zones, flows, darts...) by what they give when saved. */
    again = WriteContext(timer);
    CHECK(again == first, "seed %u: %d and %d bytes", (unsigned)seed, (int)first.size(), (int)again.size());
}

/* A kept scene (scene_keep): the scene alone, in a buffer of just its size. */
static void TestScene(U32 seed, S32 nbobjets, S32 full) {
    Bytes first;

    MakeGame(seed, nbobjets, full);
    first = WriteScene();
    OtherGame();
    CHECK(ReadContext(first, first.size(), SAVELOAD_ABI_WIRE32, NULL, TRUE) == 0, "%d objects", (int)nbobjets);
    CHECK(WriteScene() == first, "%d objects", (int)nbobjets);

    for (size_t n = 0; n < first.size(); n++)
        CHECK(ReadContext(first, n, SAVELOAD_ABI_WIRE32, NULL, TRUE) == SAVELOAD_CTX_ERR, "cut at %d", (int)n);
}

static void TestContextCut(U32 seed) {
    Bytes first;
    S32 timer;

    MakeGame(seed, 5, TRUE);
    first = WriteContext(1);
    for (size_t n = 0; n < first.size(); n++)
        CHECK(ReadContext(first, n, SAVELOAD_ABI_AUTO, &timer, FALSE) == SAVELOAD_CTX_ERR, "cut at %d", (int)n);
}

static std::string Path;

static void WriteFile(const Bytes &b) {
    FILE *f = fopen(Path.c_str(), "wb");
    if (!f || (b.size() && fwrite(&b[0], 1, b.size(), f) != b.size())) {
        printf("cannot write %s\n", Path.c_str());
        exit(2);
    }
    fclose(f);
}

static Bytes ReadFile() {
    Bytes b;
    int c;
    FILE *f = fopen(Path.c_str(), "rb");
    if (!f) {
        printf("cannot read %s\n", Path.c_str());
        exit(2);
    }
    while ((c = fgetc(f)) != EOF)
        b.push_back((U8)c);
    fclose(f);
    return b;
}

static Bytes SaveFile(U32 seed, S32 nbobjets, S32 full, S32 pack, S32 snapshot) {
    MakeGame(seed, nbobjets, full);
    NumCube = 42;
    NumVersion = (U8)(NUM_VERSION | (pack ? SAVE_COMPRESS : 0));
    TimerRefHR = 5000;
    strcpy(PlayerName, "A made-up game");
    ValidePos = !snapshot;
    LastValidePos = TRUE;
    ValideCube = 41;
    SizeOfBufferValidePos = 700;
    Fill(BufferValidePos, SizeOfBufferValidePos);
    CHECK(SaveGame(FALSE));
    return ReadFile();
}

/* Refused, by the check and by the load, and the game is as it was. */
static void Refused(const Bytes &file, const char *what, S32 at) {
    WriteFile(file);
    NewCube = -1;
    NumVersion = 77;
    NbObjets = 3;
    ListVarGame[0] = 1234;
    strcpy(PlayerName, "Playing");
    CHECK(!LoadGameCheck(), "%s %d", what, (int)at);
    CHECK(NumVersion == 77 && !strcmp(PlayerName, "Playing"), "%s %d", what, (int)at);
    LoadGameNumCube();
    CHECK(NewCube == -1 && ListVarGame[0] == 1234, "%s %d", what, (int)at);
    CHECK(LoadGame() == LOADGAME_ERR_CONTEXT, "%s %d", what, (int)at);
    CHECK(NbObjets == 3 && ListVarGame[0] == 1234, "%s %d", what, (int)at);
}

static void TestFile(U32 seed, S32 nbobjets, S32 full, S32 pack, S32 snapshot) {
    Bytes file, context, valid;

    file = SaveFile(seed, nbobjets, full, pack, snapshot);
    context = WriteContext(5000);
    valid.assign(BufferValidePos, BufferValidePos + SizeOfBufferValidePos);

    OtherGame();
    Fill(BufferValidePos, SizeOfBufferValidePos);
    SizeOfBufferValidePos = 0;
    ValideCube = 0;
    NewCube = -1;
    CHECK(LoadGameCheck(), "%d objects", (int)nbobjets);
    LoadGameNumCube();
    CHECK(NewCube == 42);
    CHECK(LoadGame() == 0, "%d objects", (int)nbobjets);
    CHECK(!strcmp(PlayerName, "A made-up game"));
    CHECK(ValidePos == !snapshot);
    if (snapshot) {
        CHECK(ValideCube == 41);
        CHECK(Bytes(BufferValidePos, BufferValidePos + SizeOfBufferValidePos) == valid);
    }
    /* LoadGame puts the hero's animation on the save's clock. */
    ListObjet[NUM_PERSO].Obj.LastTimer = ListObjet[NUM_PERSO].Obj.NextTimer = ListObjet[NUM_PERSO].Obj.Time = 0;
    Bytes again = WriteContext(5000);
    CHECK(again.size() == context.size());

    /* In the header every cut, in the rest one in 13, and the last byte. */
    for (size_t n = 0; n < file.size(); n += n < 32 ? 1 : (!pack && n < 19000 ? 1300 : 13))
        Refused(Bytes(file.begin(), file.begin() + (long)n), pack ? "packed, cut at" : "cut at", (S32)n);
    Refused(Bytes(file.begin(), file.end() - 1), "last byte", pack);
}

static void Put32(Bytes &b, size_t at, S32 v) {
    for (int i = 0; i < 4; i++)
        b[at + i] = (U8)((U32)v >> (8 * i));
}

static void TestDamaged() {
    const size_t header = 5 + strlen("A made-up game") + 1;
    const size_t objets = header + 160 * 120 + 1478; /* docs/SAVEGAME.md */
    const size_t patches = objets + 4 + 5 * 276;
    Bytes whole = SaveFile(7, 5, TRUE, FALSE, TRUE), b;
    static const S32 bad[] = {-1, 501, 0x7fffffff, (S32)0x80000000};

    CHECK(whole[objets] == 5 && whole[patches] == 12);
    for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); i++) {
        Put32(b = whole, 1, bad[i]);
        Refused(b, "cube", bad[i]);
        Put32(b = whole, objets, bad[i]);
        Refused(b, "objects", bad[i]);
        Put32(b = whole, patches, bad[i]);
        Refused(b, "patches", bad[i]);
        Put32(b = whole, patches + 4, bad[i]);
        Refused(b, "patches' size", bad[i]);
    }

    /* A body (IndexFile3D) that cannot be: only the load itself can tell. */
    Put32(b = whole, objets + 4 + 58, 0x7000000);
    WriteFile(b);
    CHECK(LoadGame() == LOADGAME_ERR_CONTEXT);

    /* Packed data that points before its own start, and a size it cannot have. */
    whole = SaveFile(7, 5, TRUE, TRUE, TRUE);
    b = whole;
    b[header + 4] = 0;
    Refused(b, "packed, first block", 0);
    for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); i++) {
        Put32(b = whole, header, bad[i]);
        Refused(b, "packed size", bad[i]);
    }
}

static void TestName() {
    char name[MAX_SIZE_PLAYER_NAME + 1] = "untouched";
    Bytes b;

    for (int n = 0; n <= 5; n++) {
        b.assign(n, 0);
        WriteFile(b);
        CHECK(!ReadSaveName(Path.c_str(), name), "%d bytes", n);
    }
    b.assign(4000, 'x'); /* a name with no end */
    WriteFile(b);
    CHECK(!ReadSaveName(Path.c_str(), name));
    CHECK(!strcmp(name, "untouched"));

    b[5 + MAX_SIZE_PLAYER_NAME] = 0; /* the longest there is */
    WriteFile(b);
    CHECK(ReadSaveName(Path.c_str(), name) && strlen(name) == MAX_SIZE_PLAYER_NAME);

    remove(Path.c_str());
    CHECK(!ReadSaveName(Path.c_str(), name));
}

int main() {
    Path = std::string(TEST_TMP_DIR) + "/whole_save.lba";
    strcpy(GamePathname, Path.c_str());
    Log_SetLevel(LOG_ERROR); /* a refused save is warned of, and most here are */

    for (U32 seed = 1; seed <= 20; seed++) {
        TestContext(seed, 2 + (S32)seed * 4, seed & 1, SAVELOAD_ABI_AUTO);
        TestContext(seed, 1, seed & 1, SAVELOAD_ABI_WIRE32);
    }
    TestContextCut(3);

    TestScene(4, 1, FALSE);
    TestScene(5, 31, FALSE); /* the scene that ends with its objects (#927) */
    TestScene(6, 5, TRUE);

    TestFile(8, 5, TRUE, FALSE, TRUE);
    TestFile(9, 5, TRUE, TRUE, TRUE);
    TestFile(10, 40, FALSE, FALSE, FALSE); /* a file with little after its objects */
    TestFile(11, 40, FALSE, TRUE, FALSE);
    TestDamaged();
    TestName();

    remove(Path.c_str());
    if (Failures)
        printf("%d checks failed\n", Failures);
    return Failures ? 1 : 0;
}
