/* Host test: keyboard bindings surviving a trip through the config file.
 *
 * ReadInputConfig and WriteInputConfig are the only things standing between a
 * player's remapped keys and the next launch, and both carry comments about
 * cases that cost a real bug to learn. Neither case was checked anywhere.
 *
 * What this pins:
 *
 *   - A round trip. Bindings written out come back identical, and the folded
 *     table comes back with them, because ReadInputConfig ends in InitInput.
 *
 *   - The first-exit case. A fresh profile reaches its first exit with no
 *     config file at all, and WriteInputConfig has to create one. It used to
 *     refuse, which dropped every binding made in the first session while the
 *     settings written after it created the file anyway.
 *
 *   - The all-zero-bindings guard, in all four of the shapes it has to tell
 *     apart. An empty keyboard table is not by itself proof of corruption:
 *     clearing every keyboard binding is something the remap screen can do, and
 *     a pad-only layout looks exactly like it. The pad bindings in the cfg are
 *     what separate the two, and they have to be read from the file rather than
 *     from GamepadKeys, because ReadGamepadConfig has not run yet at that point
 *     in the boot.
 *
 *   - WinMode. A cfg without it is a pre-Windows-95 config, and the layout it
 *     describes is not this one, so the whole file is skipped in favour of the
 *     defaults.
 *
 *   - The open console's present. A modal's poll presents it; the main loop's leaves
 *     it to the frame it polls for, which draws the whole screen, so that a frame with
 *     the console open costs one present and not two (#722).
 *
 *   - The pad half of both. The guard reasons about what ReadGamepadConfig is
 *     going to install, so it is only sound while that prediction holds and
 *     while a pad binding written out is the one that comes back.
 *
 *   - The install's own bindings (#495). A table the game data's config gave is
 *     left out of the player's file while nothing in it changed, and written
 *     whole, WinMode with it, once something did. A run-only command's rebind
 *     changes nothing the file is to hear of.
 * And of the polling loop beside them: UI directions, and that a key held while
 * the console was open gives the game nothing until it comes up.
 *   - Keys by name (KEY_NAMES.H). A binding may name its key; the file is
 *     written with the number first and the name in a comment, so a reader of
 *     numbers alone gets the same keys out of it. A value that is no key warns
 *     and gives the default, as a missing one does.
 */
#include <cstdio>
#include <cstdlib>
#include <cstdarg>
#include <cstring>
#include <string>

#include <SYSTEM/ADELINE_TYPES.H>
#include <SYSTEM/DEFFILE.H>
#include <SYSTEM/INPUT.H> // Input, GetInput, ClearNoRepeatInput
#include <SYSTEM/KEYBOARD.H>
#include <SYSTEM/KEYBOARD_KEYS.H> // K_*
#include <SYSTEM/LOG.H>
#include <SYSTEM/TIMER.H>

#include "CONFIG_OVERLAY.H"
#include "INPUT.H" // SOURCES/INPUT.H
#include "MENU_INPUT.H"

#include "held_keys.h"

extern int TestConsoleOpen;
extern int TestConsoleSuppress;
extern S32 TestTouchGameplay;
extern S32 TestStickGameplayRead;
extern int TestPresents;
extern int TestStaticBoxes;
extern "C" int WriteEmbeddedDefaultLba2Cfg(const char *destPath);

static int fails = 0;

#define CHECK(cond, ...)                                    \
    do {                                                    \
        if (!(cond)) {                                      \
            std::fprintf(stderr, "%s:%d: FAIL: ", __FILE__, \
                         __LINE__);                         \
            std::fprintf(stderr, __VA_ARGS__);              \
            std::fprintf(stderr, "\n");                     \
            fails++;                                        \
        }                                                   \
    } while (0)

namespace {

const char *kCfgPath = TEST_CFG_PATH;
const char *kInstallCfgPath = TEST_CFG_PATH ".install";

char g_buffer[64 * 1024];

void RemoveCfg(void) { std::remove(kCfgPath); }

void WriteCfg(const std::string &contents) {
    FILE *f = std::fopen(kCfgPath, "wb");
    if (!f) {
        std::fprintf(stderr, "cannot write %s\n", kCfgPath);
        std::abort();
    }
    std::fwrite(contents.data(), 1, contents.size(), f);
    std::fclose(f);
}

bool CfgExists(void) {
    FILE *f = std::fopen(kCfgPath, "rb");
    if (!f)
        return false;
    std::fclose(f);
    return true;
}

void OpenCfg(void) {
    if (!DefFileBufferInit((char *)kCfgPath, g_buffer, (S32)sizeof g_buffer)) {
        std::fprintf(stderr, "DefFileBufferInit failed on %s\n", kCfgPath);
        std::abort();
    }
}

std::string Line(const char *fmt, ...) {
    char buf[128];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    return std::string(buf);
}

// A layout that is nobody's default, so a value that survives the trip can only
// have come from the file. Every slot gets a distinct pair.
void SetProbeLayout(void) {
    for (int n = 0; n < MAX_INPUT_SLOTS; n++) {
        DefKeys[n].Key1 = (U32)(100 + n);
        DefKeys[n].Key2 = (U32)(200 + n);
    }
}

void ScribbleBindings(void) {
    for (int n = 0; n < MAX_INPUT_SLOTS; n++) {
        DefKeys[n].Key1 = 0xDEAD;
        DefKeys[n].Key2 = 0xBEEF;
    }
}

void ScribblePad(void) {
    for (int n = 0; n < MAX_INPUT_SLOTS; n++) {
        GamepadKeys[n].Key1 = 0xDEAD;
        GamepadKeys[n].Key2 = 0xBEEF;
    }
}

bool PadIsDefault(void) {
    for (int n = 0; n < MAX_INPUT_SLOTS; n++) {
        if (GamepadKeys[n].Key1 != GamepadKeysDefault[n].Key1 ||
            GamepadKeys[n].Key2 != GamepadKeysDefault[n].Key2)
            return false;
    }
    return true;
}

bool BindingsAreProbeLayout(void) {
    for (int n = 0; n < MAX_INPUT_SLOTS; n++) {
        if (DefKeys[n].Key1 != (U32)(100 + n) || DefKeys[n].Key2 != (U32)(200 + n))
            return false;
    }
    return true;
}

// Compares against the defaults without leaving either live table disturbed:
// RestoreInput writes both, and later checks in the same case still read them.
bool BindingsAreDefaults(void) {
    T_DEF_KEY savedKeys[MAX_INPUT_SLOTS];
    T_DEF_KEY savedPad[MAX_INPUT_SLOTS];
    std::memcpy(savedKeys, DefKeys, sizeof savedKeys);
    std::memcpy(savedPad, GamepadKeys, sizeof savedPad);

    RestoreInput();
    const bool same = std::memcmp(savedKeys, DefKeys, sizeof savedKeys) == 0;

    std::memcpy(DefKeys, savedKeys, sizeof savedKeys);
    std::memcpy(GamepadKeys, savedPad, sizeof savedPad);
    return same;
}

U32 InputFromHolding(U32 key) {
    ClearNoRepeatInput();
    HoldOnly(key);
    GetInput(0);
    return Input;
}

// Loads a hand-written cfg the way the boot does, with the live tables poisoned
// first so anything that comes back has to have come from the file.
void LoadCfg(const std::string &contents) {
    RemoveCfg();
    WriteCfg(contents);
    OpenCfg();
    ScribbleBindings();
    ReadInputConfig();
}

// --- 1. Round trip ----------------------------------------------------------
void CheckRoundTrip(void) {
    RemoveCfg();
    OpenCfg();

    SetProbeLayout();
    WriteInputConfig();

    ScribbleBindings();
    ReadInputConfig();

    CHECK(BindingsAreProbeLayout(),
          "bindings did not survive the write/read round trip");

    // ReadInputConfig ends in InitInput, so what came back is live rather than
    // just sitting in DefKeys. Slot 12 is I_PAUSE; its written Key1 was 112.
    CHECK(InputFromHolding(112) == I_PAUSE,
          "the round trip left the folded table stale");
}

// --- 2. First exit, with no file to write into ------------------------------
void CheckFirstExitCreatesFile(void) {
    RemoveCfg();
    CHECK(!CfgExists(), "precondition: no config file");

    OpenCfg(); // a fresh profile: init against a file that is not there
    SetProbeLayout();
    WriteInputConfig();

    CHECK(CfgExists(), "the first exit must create the config file");

    ScribbleBindings();
    OpenCfg();
    ReadInputConfig();
    CHECK(BindingsAreProbeLayout(),
          "bindings made in the first session must survive it");
}

// Every pad binding written out as zero, except one slot left on its default.
// Spelling the zeros out matters: an absent Gamepad key is not the same thing
// as one set to zero, since the guard defaults an absent read to the value
// ReadGamepadConfig would install.
std::string ClearedPad(int boundSlot) {
    std::string cfg;
    for (int n = 0; n < MAX_INPUT_SLOTS; n++) {
        if (n == boundSlot) {
            cfg += Line("Gamepad%d: %u\nGamepad%d_2: 0\n", n,
                        (U32)K_GAMEPAD_A, n);
        } else {
            cfg += Line("Gamepad%d: 0\nGamepad%d_2: 0\n", n, n);
        }
    }
    return cfg;
}

// --- 3. The all-zero guard --------------------------------------------------
// Four cfgs that all have an empty keyboard table and must not all be treated
// the same way.
void CheckAllZeroGuard(void) {
    std::string clearedKeyboard = "WinMode: 1\n";
    for (int n = 0; n < MAX_INPUT_SLOTS; n++)
        clearedKeyboard += Line("Input%d_1: 0\nInput%d_2: 0\n", n, n);

    // (a) Nothing bound anywhere. No key moves the hero, and the remap screen
    // needs the very bindings that are gone, so the defaults come back.
    LoadCfg(clearedKeyboard + ClearedPad(-1));
    CHECK(BindingsAreDefaults(),
          "a cfg with no usable bindings at all must restore the defaults");

    // (b) The same empty keyboard, with one pad button bound. That is a
    // pad-only layout, which is a choice: the empty keyboard stands. Slot 8 is
    // mid-table, so the guard has to walk to it rather than stop at the first
    // entry it reads.
    LoadCfg(clearedKeyboard + ClearedPad(8));
    CHECK(!BindingsAreDefaults(),
          "a pad-only layout must not be mistaken for a corrupt cfg");
    for (int n = 0; n < MAX_INPUT_SLOTS; n++) {
        CHECK(DefKeys[n].Key1 == 0 && DefKeys[n].Key2 == 0,
              "slot %d: the cleared keyboard binding must stay cleared", n);
    }

    // (c) A cfg predating gamepad support: empty keyboard, no Gamepad keys at
    // all. The guard defaults each pad read exactly as ReadGamepadConfig will,
    // so it asks what the pad bindings are going to BE, and the answer is the
    // default pad layout. Playable, so no restore.
    LoadCfg(clearedKeyboard);
    CHECK(!BindingsAreDefaults(),
          "a pre-gamepad cfg must not be mistaken for a corrupt cfg");
    for (int n = 0; n < MAX_INPUT_SLOTS; n++) {
        CHECK(DefKeys[n].Key1 == 0 && DefKeys[n].Key2 == 0,
              "slot %d: a pre-gamepad cfg's cleared keyboard must stay cleared",
              n);
    }

    // The other half of that same decision, and the reason the guard defaults
    // its probe the way it does rather than reading zero. Boot order runs
    // ReadGamepadConfig after ReadInputConfig, so the pad the guard predicted
    // has to be the pad that then arrives. If the two defaulting sites ever
    // disagree, the guard keeps a cfg that leaves nothing bound at all, which
    // is the exact state it exists to prevent.
    ScribblePad();
    ReadGamepadConfig();
    CHECK(PadIsDefault(),
          "the pad the guard predicted is not the pad ReadGamepadConfig installs");

    // (d) One keyboard binding left is enough on its own, pad or no pad.
    std::string oneKey = "WinMode: 1\n";
    for (int n = 0; n < MAX_INPUT_SLOTS; n++)
        oneKey += Line("Input%d_1: %u\nInput%d_2: 0\n", n,
                       n == 7 ? (U32)K_SPACE : 0u, n);
    LoadCfg(oneKey + ClearedPad(-1));
    CHECK(DefKeys[7].Key1 == (U32)K_SPACE && DefKeys[0].Key1 == 0,
          "one surviving keyboard binding is enough to keep the cfg");
}

// --- 4. No WinMode ----------------------------------------------------------
void CheckWinModeAbsentTakesDefaults(void) {
    std::string noWinMode;
    for (int n = 0; n < MAX_INPUT_SLOTS; n++)
        noWinMode += Line("Input%d_1: %d\nInput%d_2: 0\n", n, 100 + n, n);

    LoadCfg(noWinMode);
    CHECK(BindingsAreDefaults(),
          "a cfg with no WinMode describes another layout; the defaults win");

    // And WriteInputConfig stamps WinMode, so a file this port writes is never
    // read back that way.
    SetProbeLayout();
    WriteInputConfig();
    OpenCfg();
    ScribbleBindings();
    ReadInputConfig();
    CHECK(BindingsAreProbeLayout(), "a config this port wrote must read back");
}

// --- 5. The pad bindings make the same trip ---------------------------------
// Not for its own sake: the guard above is only sound while a pad binding
// written out is the pad binding that comes back.
void CheckGamepadRoundTrip(void) {
    RemoveCfg();
    OpenCfg();

    for (int n = 0; n < MAX_INPUT_SLOTS; n++) {
        GamepadKeys[n].Key1 = (U32)(300 + n);
        GamepadKeys[n].Key2 = (U32)(400 + n);
    }
    WriteGamepadConfig();

    ScribblePad();
    ReadGamepadConfig();

    for (int n = 0; n < MAX_INPUT_SLOTS; n++) {
        CHECK(GamepadKeys[n].Key1 == (U32)(300 + n) &&
                  GamepadKeys[n].Key2 == (U32)(400 + n),
              "slot %d: pad binding did not survive the round trip", n);
    }
}

// --- 6. The install's own bindings are not the player's ----------------------
std::string ProbeLines(int first) {
    std::string cfg;
    for (int n = 0; n < MAX_INPUT_SLOTS; n++)
        cfg += Line("Input%d_1: %d\nInput%d_2: %d\n", n, first + n, n, first + 100 + n);
    return cfg;
}

// The player's file over the install's config, as boot reads them. `own` NULL
// keeps the file the last write left.
void BootOver(const char *own, const std::string &install) {
    if (own)
        WriteCfg(own);
    OpenCfg();
    FILE *f = std::fopen(kInstallCfgPath, "wb");
    std::fwrite(install.data(), 1, install.size(), f);
    std::fclose(f);
    CHECK(DefFileBufferAppendFile(kInstallCfgPath), "the install's config must stack");
    ScribbleBindings();
    ScribblePad();
    ReadInputConfig();
    ReadGamepadConfig();
}

// Both writers, into the player's file on its own and in one batch, as
// WriteConfigFile runs them. The file stays open to ask.
void SaveBindings(void) {
    OpenCfg();
    CHECK(DefFileBufferBeginBatch(), "the write must batch");
    WriteInputConfig();
    WriteGamepadConfig();
    CHECK(DefFileBufferEndBatch(), "the batch must commit");
    OpenCfg();
}

bool Saved(const char *key) { return DefFileBufferReadString(key) != NULL; }

// A run-only command, with the renders the engine makes around one
// (CaptureConfig in CONFIG_FILE.CPP). Returns how many lines it held back.
int RunOnly(void (*command)(void)) {
    for (int which = 0; which < 2; which++) {
        if (which == 1)
            command();
        OpenCfg();
        ConfigOverlay_CaptureBegin(which);
        WriteInputConfig();
        WriteGamepadConfig();
        ConfigOverlay_CaptureEnd();
    }
    return ConfigOverlay_Fold(NULL);
}

void CheckRunOnlyBindings(void) {
    const std::string install = "WinMode: 1\n" + ProbeLines(100) + "Gamepad22: 1045\n";
    DefFileBufferSetWriteFilter(ConfigOverlay_Filter);

    // (a) A rebind of each table over the install's: the line that changed is
    // held back and not the table, and the exit saves neither layout.
    ConfigOverlay_ResetForTests();
    BootOver("Other: 3\n", install);
    CHECK(RunOnly([] { DefKeys[5].Key1 = K_Q; }) == 1, "a run-only key must hold back its own line alone");
    CHECK(RunOnly([] { GamepadKeys[22].Key1 = K_GAMEPAD_A; }) == 1,
          "a run-only button must hold back its own line alone");
    SaveBindings();
    CHECK(!Saved("WinMode") && !Saved("Input5_1") && !Saved("Input0_1") && !Saved("Input35_2"),
          "a run-only key saved the install's keyboard layout");
    CHECK(!Saved("Gamepad22") && !Saved("Gamepad0") && !Saved("Gamepad35_2"),
          "a run-only button saved the install's pad layout");

    // (b) The player then binds another key: their layout goes in whole, with
    // the run-only key as it was before the command.
    DefKeys[7].Key2 = K_SPACE;
    SaveBindings();
    CHECK(DefFileBufferReadValueDefault("Input7_2", 0) == K_SPACE, "the player's key was not saved");
    CHECK(DefFileBufferReadValueDefault("Input5_1", 0) == 105, "the run-only key was saved, or its line left out");
    CHECK(Saved("WinMode") && Saved("Input0_1") && Saved("Input35_2"), "the player's layout was not saved whole");
    CHECK(!Saved("Gamepad0"), "the pad's layout went in with the keyboard's");

    // (c) The player first, then a run-only command that puts the install's own
    // key back: the player's stays.
    ConfigOverlay_ResetForTests();
    BootOver("Other: 3\n", install);
    DefKeys[5].Key1 = K_Q;
    CHECK(RunOnly([] { DefKeys[5].Key1 = 105; }) == 1, "the run-only key was not held back");
    SaveBindings();
    CHECK(DefFileBufferReadValueDefault("Input5_1", 0) == K_Q, "the player's key was lost to a run-only one");
    CHECK(Saved("WinMode") && Saved("Input0_1"), "the player's layout was not saved whole");

    // (d) Both layouts changed whole fit among the settings held back.
    ConfigOverlay_ResetForTests();
    BootOver("Other: 3\n", install);
    RunOnly([] {
        for (int n = 0; n < MAX_INPUT_SLOTS; n++) {
            DefKeys[n].Key1 = GamepadKeys[n].Key1 = (U32)(400 + n);
            DefKeys[n].Key2 = GamepadKeys[n].Key2 = (U32)(500 + n);
        }
    });
    SaveBindings();
    CHECK(!Saved("WinMode") && !Saved("Input35_2") && !Saved("Gamepad35_2"),
          "two whole run-only layouts did not fit, and part of one was saved");

    ConfigOverlay_ResetForTests();
    DefFileBufferSetWriteFilter(NULL);
    std::remove(kInstallCfgPath);
}

void CheckInstallBindings(void) {
    const std::string install = "WinMode: 1\n" + ProbeLines(100) + "Gamepad22: 1045\n";

    // (a) Nothing changed: the layout is in force, and none of it is saved.
    BootOver("Other: 3\n", install);
    CHECK(BindingsAreProbeLayout() && GamepadKeys[22].Key1 == 1045, "the install's bindings are the run's");
    SaveBindings();
    CHECK(!Saved("WinMode") && !Saved("Input0_1") && !Saved("Input35_2"),
          "the install's keyboard layout was saved as the player's");
    CHECK(!Saved("Gamepad22") && !Saved("Gamepad0"), "the install's pad layout was saved as the player's");

    // (b) One key rebound: the keyboard is the player's, whole. Read with no
    // install under it, it is the layout they played with, their key in it.
    BootOver("Other: 3\n", install);
    DefKeys[5].Key1 = K_Q;
    SaveBindings();
    CHECK(!Saved("Gamepad22"), "a rebound key must not take the pad's layout along");
    ScribbleBindings();
    ReadInputConfig();
    CHECK(DefKeys[5].Key1 == K_Q, "the rebound key was not saved");
    DefKeys[5].Key1 = 105;
    CHECK(BindingsAreProbeLayout(), "the layout around the rebound key was not saved with it");

    // (c) Rebound back in the next run: the file names the layout by now, so it
    // follows rather than keep the key the player went back on.
    BootOver(NULL, install);
    CHECK(DefKeys[5].Key1 == K_Q, "the player's layout wins over the install's");
    DefKeys[5].Key1 = 105;
    SaveBindings();
    CHECK(DefFileBufferReadValueDefault("Input5_1", 0) == 105, "a layout the file holds must follow a change back");

    // The same within one run, across a write: an options screen, then the exit.
    BootOver("Other: 3\n", install);
    GamepadKeys[22].Key1 = K_GAMEPAD_A;
    SaveBindings();
    CHECK(DefFileBufferReadValueDefault("Gamepad22", 0) == K_GAMEPAD_A, "the rebound button was not saved");
    CHECK(Saved("Gamepad0") && !Saved("WinMode"), "the pad's layout is saved whole and on its own");
    GamepadKeys[22].Key1 = 1045;
    SaveBindings();
    CHECK(DefFileBufferReadValueDefault("Gamepad22", 0) == 1045, "a button bound back after a write was not saved");

    // (d) A 1997 config: DOS key numbers, and no WinMode to say they are the
    // port's. The default layout is played, which no install gave, so it is
    // saved, and WinMode with it; the next run must not meet the DOS numbers.
    const std::string dos = "WinMode: 0\n" + ProbeLines(100);
    BootOver("Other: 3\n", dos);
    CHECK(BindingsAreDefaults(), "a config with WinMode 0 gives no bindings");
    SaveBindings();
    CHECK(Saved("WinMode") && Saved("Input0_1") && Saved("Input35_2"), "the default layout was not saved whole");
    BootOver(NULL, dos);
    CHECK(BindingsAreDefaults(), "the next run read the install's DOS key numbers");

    // (e) An install whose config has WinMode and no key at all, as GOG's does.
    BootOver("Other: 3\n", "WinMode: 1\n");
    CHECK(BindingsAreDefaults() && PadIsDefault(), "nothing named takes the defaults");
    SaveBindings();
    CHECK(Saved("WinMode") && Saved("Input0_1") && Saved("Gamepad0"), "a layout no install gave must be saved");

    std::remove(kInstallCfgPath);
}

void CheckEmbeddedGamepadDefaults(void) {
    RemoveCfg();
    CHECK(WriteEmbeddedDefaultLba2Cfg(kCfgPath), "write the actual embedded fresh-profile seed");
    OpenCfg();
    ScribbleBindings();
    ScribblePad();
    ReadInputConfig();
    ReadGamepadConfig();
    const int slots[] = {0, 1, 9, 13};
    for (unsigned n = 0; n < sizeof(slots) / sizeof(slots[0]); ++n) {
        const int slot = slots[n];
        CHECK(GamepadKeys[slot].Key1 == GamepadKeysDefault[slot].Key1 &&
                  GamepadKeys[slot].Key2 == GamepadKeysDefault[slot].Key2,
              "embedded seed must inherit compiled gamepad defaults for slot %d", slot);
    }
    HoldNone();
    MyGetInput();
    HoldOnly(GamepadKeysDefault[0].Key1);
    MyGetGameplayInput();
    CHECK(Input == I_UP, "fresh-profile default forward binding reaches gameplay");
    HoldOnly(GamepadKeysDefault[1].Key1);
    MyGetGameplayInput();
    CHECK(Input == I_DOWN, "fresh-profile default backward binding reaches gameplay");
    HoldOnly(GamepadKeysDefault[13].Key1);
    MyGetGameplayInput();
    CHECK(Input == I_ESQUIVE, "fresh-profile default dodge binding reaches gameplay");
    HoldNone();
    MyGetInput();

    const U32 overrides[] = {K_GAMEPAD_RTRIGGER, K_GAMEPAD_LTRIGGER,
                             K_GAMEPAD_B, K_GAMEPAD_LSTICK_BTN};
    for (unsigned n = 0; n < sizeof(slots) / sizeof(slots[0]); ++n) {
        const std::string key = Line("Gamepad%d", slots[n]);
        CHECK(DefFileBufferWriteValue(key.c_str(), overrides[n]),
              "write explicit override for slot %d", slots[n]);
    }
    CHECK(DefFileBufferWriteValue("Gamepad13_2", K_GAMEPAD_RSTICK_BTN),
          "write explicit secondary dodge override");
    OpenCfg();
    ScribblePad();
    ReadGamepadConfig();
    for (unsigned n = 0; n < sizeof(slots) / sizeof(slots[0]); ++n)
        CHECK(GamepadKeys[slots[n]].Key1 == overrides[n], "explicit slot %d overrides the compiled layout", slots[n]);
    CHECK(GamepadKeys[13].Key2 == K_GAMEPAD_RSTICK_BTN, "explicit secondary dodge override survives loading");
}

// --- 6. Keys by name ---------------------------------------------------------
int g_warnings = 0;
std::string g_lastWarning;

void CountWarnings(const char *line, LogSeverity sev, LogLineKind) {
    if (sev == LOG_WARN) {
        g_warnings++;
        g_lastWarning = line;
    }
}

void LoadPad(void) {
    ScribblePad();
    ReadGamepadConfig();
}

std::string CfgContents(void) {
    std::string contents;
    FILE *f = std::fopen(kCfgPath, "rb");
    if (f) {
        char chunk[4096];
        size_t count;
        while ((count = std::fread(chunk, 1, sizeof chunk, f)) > 0)
            contents.append(chunk, count);
        std::fclose(f);
    }
    return contents;
}

void CheckKeysByName(void) {
    g_warnings = 0;
    LoadCfg("WinMode: 1\n"
            "Input0_1: W\nInput0_2: kp_8\n"
            "Input3_1: 79\nInput3_2: NONE\n"
            "Input7_1: ENTER ; a comment of the player's\n"
            "Input8_1= 26 ; UP\n"
            "Input25_1: 2\nInput26_1: KEY_2\n"
            "Gamepad7: PAD_LSTICK_UP\nGamepad8: 1025\nGamepad8_2: pad-x\nGamepad13: NONE\n");
    LoadPad();
    CHECK(DefKeys[0].Key1 == K_W && DefKeys[0].Key2 == K_NUMPAD_8, "keyboard names are read");
    CHECK(DefKeys[3].Key1 == K_RIGHT && DefKeys[3].Key2 == 0, "a number and NONE are read side by side");
    CHECK(DefKeys[7].Key1 == K_ENTER, "a comment after a name is no part of it");
    CHECK(DefKeys[8].Key1 == 26, "the value decides, not the name in the comment");
    CHECK(DefKeys[25].Key1 == 2 && DefKeys[26].Key1 == K_2, "a digit is a scancode, KEY_2 the key");
    CHECK(DefKeys[1].Key1 == DefKeysDefault95[1].Key1, "a key the file does not hold keeps its default");
    CHECK(GamepadKeys[7].Key1 == K_GAMEPAD_LSTICK_UP && GamepadKeys[8].Key1 == K_GAMEPAD_B &&
              GamepadKeys[8].Key2 == K_GAMEPAD_X && GamepadKeys[13].Key1 == 0,
          "pad names are read");
    CHECK(InputFromHolding(K_W) == (I_UP | I_ACTION_ALWAYS), "a named key reaches the folded table");
    CHECK(g_warnings == 0, "nothing here is wrong, yet: %s", g_lastWarning.c_str());

    // Out again, over the player's own spelling, and in once more.
    T_DEF_KEY keys[MAX_INPUT_SLOTS], pad[MAX_INPUT_SLOTS];
    std::memcpy(keys, DefKeys, sizeof keys);
    std::memcpy(pad, GamepadKeys, sizeof pad);
    DefFileBufferBeginBatch();
    WriteInputConfig();
    WriteGamepadConfig();
    DefFileBufferEndBatch();
    const std::string contents = CfgContents();
    CHECK(contents.find("Input0_1: 26 ; W\r\n") != std::string::npos, "the number comes first, then the name");
    CHECK(contents.find("Input3_2: 0 ; NONE\r\n") != std::string::npos, "an unbound key says so");
    CHECK(contents.find("Input25_1: 2\r\n") != std::string::npos, "a scancode with no name is a number alone");
    CHECK(contents.find("Gamepad7: 1039 ; PAD_LSTICK_UP\r\n") != std::string::npos, "the pad's are written alike");

    OpenCfg();
    ScribbleBindings();
    ReadInputConfig();
    LoadPad();
    CHECK(!std::memcmp(keys, DefKeys, sizeof keys) && !std::memcmp(pad, GamepadKeys, sizeof pad),
          "bindings by name survive the write/read round trip");

    // What a build from before the names does with the file: every key as an integer.
    for (int n = 0; n < MAX_INPUT_SLOTS; n++) {
        CHECK((U32)DefFileBufferReadValue(Line("Input%d_1", n).c_str()) == keys[n].Key1 &&
                  (U32)DefFileBufferReadValue(Line("Input%d_2", n).c_str()) == keys[n].Key2 &&
                  (U32)DefFileBufferReadValue(Line("Gamepad%d", n).c_str()) == pad[n].Key1 &&
                  (U32)DefFileBufferReadValue(Line("Gamepad%d_2", n).c_str()) == pad[n].Key2,
              "slot %d: a reader of numbers gets other keys out of the file", n);
    }
}

// --- 7. Values that are no key ------------------------------------------------
void CheckBadKeyValues(void) {
    const char *const bad[] = {"SPACEBAR", "-1", "1280", "99999", "0x52", "82x"};
    for (unsigned i = 0; i < sizeof(bad) / sizeof(bad[0]); i++) {
        g_warnings = 0;
        LoadCfg(Line("WinMode: 1\nInput7_1: %s\nInput7_2: 0\nInput0_1: W\nGamepad7_2: %s\n", bad[i], bad[i]));
        LoadPad();
        CHECK(DefKeys[7].Key1 == DefKeysDefault95[7].Key1 && DefKeys[7].Key2 == 0 && DefKeys[0].Key1 == K_W,
              "\"%s\" gives that key's default and no other", bad[i]);
        CHECK(GamepadKeys[7].Key2 == GamepadKeysDefault[7].Key2, "\"%s\" gives the pad key's default", bad[i]);
        CHECK(g_warnings == 2, "\"%s\": %d warnings for two bad values", bad[i], g_warnings);
        CHECK(g_lastWarning.find("Gamepad7_2") != std::string::npos && g_lastWarning.find(bad[i]) != std::string::npos,
              "the warning names the key and its value: %s", g_lastWarning.c_str());
    }

    // An empty value is a missing one, as it always was.
    g_warnings = 0;
    LoadCfg("WinMode: 1\nInput7_1:\nInput7_2: ; NONE\n");
    CHECK(DefKeys[7].Key1 == DefKeysDefault95[7].Key1 && DefKeys[7].Key2 == DefKeysDefault95[7].Key2 && !g_warnings,
          "an empty value is the default, without a warning");

    // A limit of the caller's own: the console's key has to be a keyboard key.
    LoadCfg("ConsoleToggleKey: PAD_START\n");
    CHECK(ReadConfigKey("ConsoleToggleKey", K_F12, PLATFORM_SCANCODE_COUNT) == K_F12 && g_warnings == 1,
          "a key past the caller's limit is refused");
    LoadCfg("ConsoleToggleKey: GRAVE\n");
    CHECK(ReadConfigKey("ConsoleToggleKey", K_F12, PLATFORM_SCANCODE_COUNT) == K_CARRE && g_warnings == 1,
          "the console's key by name");

    // The guard against a layout with no key at all counts a name as a key, on the pad
    // too, and leaves the warning about a bad one to the reader of the pad's keys.
    std::string noKeys = "WinMode: 1\n";
    for (int n = 0; n < MAX_INPUT_SLOTS; n++)
        noKeys += Line("Input%d_1: NONE\nInput%d_2: NONE\nGamepad%d: %s\nGamepad%d_2: NONE\n", n, n, n,
                       n == 8 ? "PAD_A" : n == 7 ? "PAD_ACTION"
                                                 : "NONE",
                       n);
    g_warnings = 0;
    LoadCfg(noKeys);
    CHECK(DefKeys[0].Key1 == 0 && !g_warnings, "a pad-only layout by name stands, with nothing said twice");
    LoadPad();
    CHECK(GamepadKeys[8].Key1 == K_GAMEPAD_A && GamepadKeys[7].Key1 == GamepadKeysDefault[7].Key1 && g_warnings == 1,
          "the pad's own read warns, once");
}

void ResetMenuInput(void) {
    RestoreInput();
    InitInput();
    ClearNoRepeatInput();
    MenuInput_Reset(0);
    HoldNone();
    MyGetInput();
}

void CheckMenuDirections(void) {
    ResetMenuInput();
    const U32 keyboard[4][2] = {
        {K_UP, K_NUMPAD_8},
        {K_DOWN, K_NUMPAD_2},
        {K_LEFT, K_NUMPAD_4},
        {K_RIGHT, K_NUMPAD_6},
    };
    const U32 gamepad[4][2] = {
        {K_GAMEPAD_LSTICK_UP, K_GAMEPAD_DPAD_UP},
        {K_GAMEPAD_LSTICK_DOWN, K_GAMEPAD_DPAD_DOWN},
        {K_GAMEPAD_LSTICK_LEFT, K_GAMEPAD_DPAD_LEFT},
        {K_GAMEPAD_LSTICK_RIGHT, K_GAMEPAD_DPAD_RIGHT},
    };
    for (int direction = 0; direction < MENU_INPUT_COUNT; direction++) {
        for (int alternate = 0; alternate < 2; alternate++) {
            HoldOnly(keyboard[direction][alternate]);
            MyGetInput();
            CHECK(MenuInput_Get() == (1u << direction),
                  "keyboard direction %d alternate %d", direction, alternate);
            HoldOnly(gamepad[direction][alternate]);
            MyGetInput();
            CHECK(MenuInput_Get() == (1u << direction),
                  "gamepad direction %d alternate %d", direction, alternate);
        }
    }
    GamepadKeys[0].Key1 = K_GAMEPAD_RTRIGGER;
    GamepadKeys[1].Key1 = K_GAMEPAD_LTRIGGER;
    InitInput();
    HoldOnly(K_GAMEPAD_RTRIGGER);
    MyGetInput();
    CHECK((Input & I_UP) && !MenuInput_Get(), "RT moves forward, never navigates UI");
    HoldOnly(K_GAMEPAD_LTRIGGER);
    MyGetInput();
    CHECK((Input & I_DOWN) && !MenuInput_Get(), "LT moves backward, never navigates UI");
    HoldNone();
    MyGetInput();
    CHECK(!MenuInput_Get() && !MenuInput_Held(), "release clears UI state");
    U32 random = 0xDEADBEEFu;
    for (int round = 0; round < 50; round++) {
        random = random * 1103515245u + 12345u;
        U32 directions = (random >> 16) & MENU_INPUT_ALL;
        HoldNone();
        for (int n = 0; n < MENU_INPUT_COUNT; n++) {
            if (directions & (1u << n))
                HoldAdd((round & 1) ? keyboard[n][round & 1] : gamepad[n][round & 1]);
        }
        MyGetInput();
        CHECK(MenuInput_Get() == directions, "UI simultaneous directions round %d", round);
    }
}

void CheckMenuRebindIsolation(void) {
    ResetMenuInput();
    DefKeys[0].Key1 = K_Z;
    DefKeys[0].Key2 = 0;
    InitInput();
    HoldOnly(K_Z);
    MyGetInput();
    CHECK((Input & I_UP) && !MenuInput_Get(), "gameplay rebind does not navigate UI");
    HoldOnly(K_UP);
    MyGetInput();
    CHECK(!(Input & I_UP) && MenuInput_Get() == MENU_INPUT_UP,
          "UI arrows survive gameplay rebind");

    GamepadKeys[0].Key1 = K_GAMEPAD_RSTICK_UP;
    GamepadKeys[0].Key2 = 0;
    InitInput();
    HoldOnly(K_Q);
    MyGetInput();
    CHECK(!MenuInput_Get(), "other keyboard keys do not navigate UI");
    HoldOnly(K_GAMEPAD_DPAD_UP);
    MyGetInput();
    CHECK(MenuInput_Get() == MENU_INPUT_UP, "UI D-pad survives gameplay rebind");
    HoldOnly(K_GAMEPAD_RSTICK_UP);
    MyGetInput();
    CHECK((Input & I_UP) && !MenuInput_Get(), "gameplay right-stick rebind does not navigate UI");

    for (int n = 0; n < MAX_INPUT_SLOTS; n++) {
        DefKeys[n].Key1 = DefKeys[n].Key2 = 0;
        GamepadKeys[n].Key1 = GamepadKeys[n].Key2 = 0;
    }
    InitInput();
    const U32 fixedKeys[] = {K_DOWN, K_NUMPAD_4, K_GAMEPAD_LSTICK_UP, K_GAMEPAD_DPAD_RIGHT};
    const U32 directions[] = {MENU_INPUT_DOWN, MENU_INPUT_LEFT, MENU_INPUT_UP, MENU_INPUT_RIGHT};
    const S32 navigation[] = {K_DOWN, K_LEFT, K_UP, K_RIGHT};
    for (int n = 0; n < 4; n++) {
        HoldOnly(fixedKeys[n]);
        MyGetInput();
        CHECK(!Input && MenuInput_Get() == directions[n] &&
                  MenuInput_NavigationKey() == navigation[n],
              "fixed direction %d survives clearing every gameplay binding", n);
    }
}

void CheckMenuSuppression(void) {
    ResetMenuInput();
    HoldOnly(K_GAMEPAD_DPAD_UP);
    MyGetInput();
    MenuInput_Suppress(MENU_INPUT_UP);
    MyGetInput();
    CHECK(!MenuInput_Get() && MenuInput_Held() == MENU_INPUT_UP,
          "suppressed held direction still participates in release waits");
    HoldAdd(K_GAMEPAD_DPAD_RIGHT);
    MyGetInput();
    CHECK(MenuInput_Get() == MENU_INPUT_RIGHT, "suppression is per direction");
    HoldNone();
    MyGetInput();
    HoldOnly(K_UP);
    MyGetInput();
    CHECK(MenuInput_Get() == MENU_INPUT_UP, "release rearms direction");
    TestConsoleOpen = 1;
    MyGetInput();
    CHECK(!MenuInput_Get() && !MenuInput_Held(), "console isolates UI input and waits");
    TestConsoleOpen = 0;
    TestConsoleSuppress = 1;
    MyGetInput();
    CHECK(!MenuInput_Get() && !MenuInput_Held(), "console close frame isolates UI input");
    TestConsoleSuppress = 0;
    MyGetInput();
    CHECK(!MenuInput_Get(), "held console key cannot leak into UI on close");
    HoldNone();
    MyGetInput();
    HoldOnly(K_UP);
    MyGetInput();
    CHECK(MenuInput_Get() == MENU_INPUT_UP, "UI navigation resumes after release");
    HoldOnly(K_GAMEPAD_LSTICK_UP);
    ReleaseAfterPolls(3);
    WaitNoInput();
    CHECK(!MenuInput_Held(), "release wait drains directions absent from gameplay Input");
    MenuInput_Reset(MENU_INPUT_UP);
    HoldOnly(K_UP);
    MyGetInput();
    CHECK(!MenuInput_Get() && MenuInput_Suppressed() == MENU_INPUT_UP,
          "replay restores the recorded UI latch");
    MenuInput_Reset(0);
    MyGetInput();
    CHECK(MenuInput_Get() == MENU_INPUT_UP, "unsuppressed first replay poll is not discarded");
}

void CheckTouchGameplayLifetime(void) {
    ResetMenuInput();
    MyGetGameplayInput();
    CHECK(TestTouchGameplay, "gameplay touch eligibility must survive into rendering");
    MyGetInput();
    CHECK(!TestTouchGameplay, "modal polling must end gameplay touch eligibility");
    TestConsoleOpen = 1;
    MyGetGameplayInput();
    CHECK(!TestTouchGameplay, "console presentation must not queue gameplay touches");
    TestConsoleOpen = 0;
    TestConsoleSuppress = 1;
    MyGetGameplayInput();
    CHECK(!TestTouchGameplay, "console closing frame must discard gameplay touches");
    TestConsoleSuppress = 0;
}

/* The player's own stick deadzone is play's (JOYSTICK.CPP): any other poll says so before the
   pad is read. */
void CheckStickDeadzoneLifetime(void) {
    ResetMenuInput();
    MyGetGameplayInput();
    CHECK(TestStickGameplayRead == 1, "the main loop's poll reads the sticks as play");
    MyGetMenuInput();
    CHECK(TestStickGameplayRead == 0, "a menu's poll reads the sticks as a menu");
    MyGetGameplayInput();
    MyGetInput();
    CHECK(TestStickGameplayRead == 0, "a film's or a message's poll reads the sticks as a menu");
}

#ifdef LBA2_GAMEPAD_STICK_LAYOUT
void CheckCircleContextRelease(void) {
    const U32 directions[] = {K_GAMEPAD_LSTICK_UP, K_GAMEPAD_LSTICK_DOWN,
                              K_GAMEPAD_LSTICK_LEFT, K_GAMEPAD_LSTICK_RIGHT};
    RestoreInput();
    InitInput();
    ClearNoRepeatInput();
    HoldNone();
    MyGetInput();
    for (int direction = 0; direction < 4; ++direction) {
        HoldOnly(K_GAMEPAD_B);
        MyGetInput();
        CHECK(Input == I_RETURN, "fresh Circle press confirms in modal context");
        InitWaitNoInput(I_INVENTORY | I_RETURN | I_MENUS);
        MyGetGameplayInput();
        CHECK(!Input, "held modal Circle must not become gameplay dodge");
        HoldAdd(directions[direction]);
        for (int frame = 0; frame < 3; ++frame) {
            MyGetGameplayInput();
            CHECK(Input == (1u << direction), "Circle remains blocked until physical release");
        }
        HoldAdd(K_X);
        MyGetGameplayInput();
        CHECK(Input == (I_ESQUIVE | (1u << direction)), "Circle suppression must not block keyboard dodge");
        HoldRemove(K_X);
        HoldRemove(K_GAMEPAD_B);
        MyGetGameplayInput();
        CHECK(Input == (1u << direction), "Circle release preserves held movement");
        HoldAdd(K_GAMEPAD_B);
        for (int frame = 0; frame < 3; ++frame) {
            MyGetGameplayInput();
            CHECK(Input == (I_ESQUIVE | (1u << direction)), "fresh Circle dodge remains held across gameplay frames");
        }
        MyGetInput();
        CHECK(Input == (1u << direction), "held gameplay Circle must not confirm a modal");
        HoldNone();
        MyGetInput();
        HoldOnly(K_GAMEPAD_B);
        MyGetInput();
        CHECK(Input == I_RETURN, "Circle release rearms modal confirmation");
        HoldNone();
        MyGetInput();
    }
}
#endif

void CheckMenuIgnoresConfig(void) {
    ResetMenuInput();
    WriteCfg(Line("WinMode: 1\nInput0_1: %u\nInput0_2: 0\n"
                  "MenuInput0_1: %u\nMenuInput0_2: 0\n"
                  "MenuGamepad0_1: %u\nMenuGamepad0_2: 0\n",
                  (U32)K_Q, (U32)K_Q, (U32)K_GAMEPAD_RSTICK_UP));
    OpenCfg();
    ReadInputConfig();
    HoldOnly(K_UP);
    MyGetInput();
    CHECK(MenuInput_Get() == MENU_INPUT_UP, "config cannot replace fixed UI arrows");
    HoldOnly(K_GAMEPAD_DPAD_UP);
    MyGetInput();
    CHECK(MenuInput_Get() == MENU_INPUT_UP, "config cannot replace fixed UI D-pad");
    HoldOnly(K_Q);
    MyGetInput();
    CHECK((Input & I_UP) && !MenuInput_Get(), "only gameplay uses configured movement");
    HoldOnly(K_GAMEPAD_RSTICK_UP);
    MyGetInput();
    CHECK(!MenuInput_Get(), "config cannot bind right stick to UI navigation");

    RemoveCfg();
    OpenCfg();
    WriteInputConfig();
    FILE *f = std::fopen(kCfgPath, "rb");
    CHECK(f != NULL, "gameplay config is written");
    if (f) {
        char contents[64 * 1024];
        const size_t count = std::fread(contents, 1, sizeof contents - 1, f);
        std::fclose(f);
        contents[count] = '\0';
        CHECK(!std::strstr(contents, "MenuInput") && !std::strstr(contents, "MenuGamepad"),
              "writing gameplay bindings adds no UI binding settings");
    }
}

void CheckConsoleMenuReplay(void) {
    const int held[] = {1, 1, 1, 0, 1};
    const int open[] = {1, 0, 0, 0, 0};
    const int closing[] = {0, 1, 0, 0, 0};
    U32 active[5], waiting[5], suppressed[5];
    U8 samples[5];
    ResetMenuInput();
    for (int i = 0; i < 5; ++i) {
        HoldNone();
        if (held[i])
            HoldOnly(K_UP);
        TestConsoleOpen = open[i];
        TestConsoleSuppress = closing[i];
        samples[i] = (U8)MenuInput_Capture(open[i] || closing[i], 0);
        MyGetInput();
        active[i] = MenuInput_Get();
        waiting[i] = MenuInput_Held();
        suppressed[i] = MenuInput_Suppressed();
    }

    TestConsoleOpen = TestConsoleSuppress = 0;
    ResetMenuInput();
    for (int i = 0; i < 5; ++i) {
        HoldNone();
        if (held[i] && !open[i])
            HoldOnly(K_UP);
        MenuInput_SetReplaySample(samples[i]);
        MyGetInput();
        CHECK(MenuInput_Get() == active[i], "console replay active directions at poll %d", i);
        CHECK(MenuInput_Held() == waiting[i], "console replay held directions at poll %d", i);
        CHECK(MenuInput_Suppressed() == suppressed[i], "console replay release latch at poll %d", i);
    }
    MenuInput_SetReplaySample(-1);
    HoldOnly(K_UP);
    CHECK(!(MenuInput_Capture(0, K_UP) & MENU_INPUT_UP), "console toggle is not a UI key");
    HoldAdd(K_NUMPAD_8);
    CHECK(MenuInput_Capture(0, K_UP) & MENU_INPUT_UP, "reserving toggle preserves alternate UI keys");
    HoldNone();
    MyGetInput();
    CHECK(!MenuInput_Get(), "ending replay returns UI sampling to physical keys");
}

void CheckConsolePresent(void) {
    for (int open = 0; open < 2; ++open) {
        ResetMenuInput();
        HoldNone();
        TestConsoleOpen = open;
        TestPresents = TestStaticBoxes = 0;
        MyGetInput();
        CHECK(TestPresents == open, "a modal's poll presented %d times, console open %d", TestPresents, open);
        TestPresents = TestStaticBoxes = 0;
        MyGetGameplayInput();
        CHECK(TestPresents == 0, "the main loop's poll presented %d times, console open %d", TestPresents, open);
        CHECK(TestStaticBoxes == open, "the main loop's poll marked %d boxes, console open %d", TestStaticBoxes, open);
    }
    TestConsoleOpen = 0;
    ResetMenuInput();
}

/* The key table as UpdateKeyboardState leaves it: the poll clears it while the console is
 * open, so it is filled again at every sample. */
static U32 tableKeys[2];

void FillKeyTable(void) {
    std::memset(TabKeys, 0, sizeof TabKeys);
    Key = 0;
    HoldNone();
    for (int i = 0; i < 2; ++i) {
        const U32 key = tableKeys[i];
        if (!key)
            continue;
        HoldAdd(key);
        if (key < 256)
            TabKeys[key] |= 0x80;
        else
            TabKeys[256 - 32 + (key >> 3)] |= (U8)(1 << (key & 7));
        if (!Key && key < 256)
            Key = (S32)key;
    }
}

/* One poll with these keys down, the console open, closed since the last poll, or neither. */
enum { CONSOLE_AWAY,
       CONSOLE_UP,
       CONSOLE_JUST_CLOSED };
void PollKeys(int console, U32 key, U32 other = 0) {
    tableKeys[0] = key;
    tableKeys[1] = other;
    TestConsoleOpen = console == CONSOLE_UP;
    TestConsoleSuppress = console == CONSOLE_JUST_CLOSED;
    MyGetInput();
}

int TableHas(const U8 *keys, U32 key) {
    return key < 256 ? keys[key] != 0 : (keys[256 - 32 + (key >> 3)] & (1 << (key & 7))) != 0;
}

void CheckConsoleKeepsHeldKeys(void) {
    U8 given[TABKEYS_NUM_KEYS];
    // What closed it, or was down as it closed: the Enter of a command, Escape on the empty
    // line, which the game reads as MyKey, a pad button, and spell keys, which only the key
    // table carries.
    const U32 closers[] = {K_ENTER, K_ESC, K_GAMEPAD_B, K_GAMEPAD_DPAD_DOWN, K_J};
    const U32 bits[] = {I_RETURN, 0, I_RETURN, 0, 0};

    RestoreInput();
    GamepadKeys[9].Key1 = K_GAMEPAD_B; // I_RETURN, on every layout
    InitInput();
    ResetMenuInput();
    SetPollHook(FillKeyTable);

    for (int i = 0; i < 5; ++i) {
        for (int seenOpen = 0; seenOpen < 2; ++seenOpen) {
            const U32 closer = closers[i];
            PollKeys(CONSOLE_AWAY, 0);
            PollKeys(CONSOLE_UP, 0);
            if (seenOpen) // the poll that ran the command; else the press fell between two polls
                PollKeys(CONSOLE_UP, closer);
            PollKeys(CONSOLE_JUST_CLOSED, closer);
            GameKeys(given);
            CHECK(!Input && !MyKey && !TableHas(given, closer), "key %u on the closing poll", (unsigned)closer);
            for (int poll = 0; poll < 3; ++poll) {
                PollKeys(CONSOLE_AWAY, closer);
                CHECK(!Input && !MyKey, "key %u held since the console gives Input %#x, MyKey %d",
                      (unsigned)closer, (unsigned)Input, (int)MyKey);
                CHECK(ConsoleHoldsKey(closer), "key %u is still the console's", (unsigned)closer);
                CHECK(!GameKeys(given) && !TableHas(given, closer), "key %u is not recorded", (unsigned)closer);
            }
            PollKeys(CONSOLE_AWAY, closer, K_UP);
            CHECK(Input == I_UP, "another key acts while %u is held: Input %#x", (unsigned)closer, (unsigned)Input);
            GameKeys(given);
            CHECK(TableHas(given, K_UP) && !TableHas(given, closer), "and it alone is recorded");
            PollKeys(CONSOLE_AWAY, 0);
            CHECK(!ConsoleHoldsKey(closer), "key %u let go", (unsigned)closer);
            PollKeys(CONSOLE_AWAY, closer);
            CHECK(Input == bits[i] && MyKey == (closer < 256 ? (S32)closer : 0),
                  "key %u pressed again gives Input %#x, MyKey %d", (unsigned)closer, (unsigned)Input, (int)MyKey);
            CHECK(GameKeys(given) == MyKey && TableHas(given, closer), "key %u pressed again is recorded",
                  (unsigned)closer);
        }
    }

    // The console never opened: a screenshot blanks its one frame and takes no key.
    PollKeys(CONSOLE_AWAY, 0);
    PollKeys(CONSOLE_AWAY, K_UP);
    PollKeys(CONSOLE_JUST_CLOSED, K_UP);
    CHECK(!Input, "the blanked frame gives nothing");
    PollKeys(CONSOLE_AWAY, K_UP);
    CHECK(Input == I_UP && !ConsoleHoldsKey(K_UP), "a key held through it walks on");

    PollKeys(CONSOLE_AWAY, 0);
    SetPollHook(NULL);
    HoldNone();
}

static int releasePolls = 0;
static U32 releaseDirection = K_GAMEPAD_DPAD_UP;

void AdvanceReleasePoll(void) {
    Timer_FixedDtAdvance();
    if (++releasePolls == 3)
        HoldRemove(releaseDirection);
    if (releasePolls == 7)
        HoldRemove(K_GAMEPAD_RTRIGGER);
}

void CheckPausedMenuRelease(void) {
    const U32 directions[] = {K_UP, K_GAMEPAD_LSTICK_UP, K_GAMEPAD_DPAD_UP,
                              K_GAMEPAD_DPAD_DOWN, K_GAMEPAD_DPAD_LEFT, K_GAMEPAD_DPAD_RIGHT};
    for (int nested = 0; nested < 2; ++nested) {
        for (unsigned direction = 0; direction < sizeof(directions) / sizeof(directions[0]); ++direction) {
            ResetMenuInput();
            GamepadKeys[0].Key1 = K_GAMEPAD_RTRIGGER;
            InitInput();
            Timer_EnableFixedDt(16);
            Timer_FixedDtAdvance();
            ManageTime();
            const U32 before = TimerRefHR;
            releaseDirection = directions[direction];
            HoldOnly(releaseDirection);
            HoldAdd(K_GAMEPAD_RTRIGGER);
            MyGetInput();
            if (nested)
                SaveTimer();
            releasePolls = 0;
            SetPollHook(AdvanceReleasePoll);
            WaitNoMenuInput();
            SetPollHook(NULL);
            CHECK(CmptMemoTimerRef == nested, "UI release wait balances timer depth %d", nested);
            if (nested)
                RestoreTimer();
            ManageTime();
            CHECK(TimerRefHR == before, "UI release wait must not advance gameplay time");
            CHECK(releasePolls == 3, "UI release wait must ignore held RT");
            CHECK(Input & I_UP, "RT remains held after UI release");
            CHECK(!MenuInput_Held(), "UI direction is released before returning");
            CHECK(!CheckKey(releaseDirection), "UI direction cannot reach raw gameplay spell checks");
        }
    }
    HoldNone();
    MyGetInput();
    releasePolls = 0;
    SetPollHook(AdvanceReleasePoll);
    WaitNoMenuInput();
    SetPollHook(NULL);
    CHECK(releasePolls == 0, "no UI direction means no extra input poll");
    Timer_DisableFixedDt();
}

} // namespace

int main() {
    Log_Init();
    Log_AddSink(Log_MakeCallbackSink(CountWarnings, LOG_WARN));

    CheckRoundTrip();
    CheckFirstExitCreatesFile();
    CheckAllZeroGuard();
    CheckWinModeAbsentTakesDefaults();
    CheckGamepadRoundTrip();
    CheckInstallBindings();
    CheckRunOnlyBindings();
    CheckEmbeddedGamepadDefaults();
    CheckKeysByName();
    CheckBadKeyValues();
    CheckMenuDirections();
    CheckMenuRebindIsolation();
    CheckMenuSuppression();
    CheckTouchGameplayLifetime();
    CheckStickDeadzoneLifetime();
#ifdef LBA2_GAMEPAD_STICK_LAYOUT
    CheckCircleContextRelease();
#endif
    CheckMenuIgnoresConfig();
    CheckConsoleMenuReplay();
    CheckConsolePresent();
    CheckConsoleKeepsHeldKeys();
    CheckPausedMenuRelease();

    RemoveCfg();

    if (fails == 0) {
        std::printf("test_input_config: all checks passed\n");
        return 0;
    }
    std::fprintf(stderr, "test_input_config: %d failure(s)\n", fails);
    return 1;
}
