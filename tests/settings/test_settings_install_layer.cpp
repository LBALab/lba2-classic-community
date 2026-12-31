/* Host test for a write that leaves the game data's own settings out of the player's
 * lba2.cfg (Settings_ReadConfig / Settings_WriteConfig in SOURCES/SETTINGS.CPP), issue #495.
 *
 * A run reads the player's file with the install's config stacked underneath, and writes
 * every row back into the player's file alone. A row the install gave is real for the run
 * and nobody's choice, so it must not come out as the player's, where it would outlive the
 * install; one the run changed, or the player's file names, must. Checked through real cfg
 * files, as a boot, a run and an exit, and with run-only commands in between, whose values
 * are nobody's either (CONFIG_OVERLAY.H).
 */
#include "CONFIG_OVERLAY.H"
#include "SETTINGS.H"
#include "test_harness.h"

#include "CONSOLE/CONSOLE.H"
#include <SYSTEM/DEFFILE.H>

#include <stdio.h>
#include <string.h>

/* SETTINGS.CPP registers cvars through the console, which this test does not link. */
extern "C" void Console_RegisterCvarCoerced(const char *, void *, Console_CvarType, Console_CvarSetFn, void *,
                                            const char *) {}

static const char *kCfgPath = "test_settings_install_layer.cfg";
static const char *kLayerPath = "test_settings_install_layer_data.cfg";
static char g_buffer[16 * 1024];

static S32 g_volume = 0;
static S32 g_camera = 0;
static S32 g_vsync = 0;
static S32 g_vsyncStored = 0;
static S32 g_vsyncForced = -1; /* --vsync's value; -1 for a run without it */
static T_SETTING_SOURCE g_vsyncSource = SETTING_FROM_DEFAULT;

static S32 forced_vsync(void) {
    return g_vsyncForced;
}

enum { VOLUME,
       CAMERA,
       VSYNC,
       ROW_COUNT };

static const T_SETTING kRows[ROW_COUNT] = {
    {"Volume", NULL, NULL, &g_volume, SETTING_CLAMP, 97, 0, 127, NULL, NULL, NULL, NULL, NULL},
    {"FollowCamera", "AutoCameraCenter", NULL, &g_camera, SETTING_TRUTHY, 0, 0, 1, NULL, NULL, NULL, NULL, NULL},
    {"VSync", NULL, NULL, &g_vsync, SETTING_OR_DEFAULT, 1, 0, 1, &g_vsyncStored, forced_vsync, NULL, &g_vsyncSource,
     NULL},
};

static void write_file(const char *path, const char *contents) {
    FILE *f = fopen(path, "wb");
    fputs(contents, f);
    fclose(f);
}

/* Boot: the player's file over the install's config, NULL for an install with none. The
   player's file is left as the last run wrote it when `cfg` is NULL. */
static void boot(const char *cfg, const char *layer) {
    if (cfg != NULL)
        write_file(kCfgPath, cfg);
    DefFileBufferInit((char *)kCfgPath, g_buffer, (S32)sizeof g_buffer);
    if (layer != NULL) {
        write_file(kLayerPath, layer);
        DefFileBufferAppendFile(kLayerPath);
    }
    g_vsyncForced = -1;
    ConfigOverlay_ResetForTests();
    Settings_ReadConfig(kRows, ROW_COUNT);
}

/* A run-only command setting the volume, with the renders the engine makes around one
   (CaptureConfig in CONFIG_FILE.CPP). Returns how many settings it newly held back. */
static int run_only_volume(S32 volume) {
    int which;

    for (which = 0; which < 2; which++) {
        if (which == 1)
            g_volume = volume;
        DefFileBufferInit((char *)kCfgPath, g_buffer, (S32)sizeof g_buffer);
        ConfigOverlay_CaptureBegin(which);
        Settings_WriteConfig(kRows, ROW_COUNT);
        ConfigOverlay_CaptureEnd();
    }
    return ConfigOverlay_Fold(NULL);
}

/* A write: the player's file open on its own, as WriteConfigFile has it. */
static void save(void) {
    DefFileBufferInit((char *)kCfgPath, g_buffer, (S32)sizeof g_buffer);
    Settings_WriteConfig(kRows, ROW_COUNT);
    DefFileBufferInit((char *)kCfgPath, g_buffer, (S32)sizeof g_buffer);
}

/* What the player's file says for `key` after save(), -1 when it does not name it. */
static S32 saved(const char *key) {
    return DefFileBufferReadValueDefault(key, -1);
}

static const char *kInstall = "Volume: 50\nAutoCameraCenter: 1\nVSync: 0\n";

static void test_an_installs_values_are_not_saved_as_the_players(void) {
    boot("Other: 3\n", kInstall);
    ASSERT_EQ_INT(50, g_volume);
    ASSERT_EQ_INT(1, g_camera); /* under the key's older name */
    ASSERT_EQ_INT(0, g_vsync);
    save();
    ASSERT_EQ_INT(-1, saved("Volume"));
    ASSERT_EQ_INT(-1, saved("FollowCamera"));
    ASSERT_EQ_INT(-1, saved("VSync"));
    ASSERT_EQ_INT(3, saved("Other"));
}

/* What the rule is for: another install's own value answers next, not the first one's. */
static void test_the_next_install_answers_for_itself(void) {
    boot("Other: 3\n", kInstall);
    save();
    boot(NULL, "Volume: 80\n");
    ASSERT_EQ_INT(80, g_volume);
    ASSERT_EQ_INT(0, g_camera);
}

static void test_an_install_with_no_config_saves_every_row(void) {
    boot("Other: 3\n", NULL);
    save();
    ASSERT_EQ_INT(97, saved("Volume"));
    ASSERT_EQ_INT(0, saved("FollowCamera"));
    ASSERT_EQ_INT(1, saved("VSync"));
}

/* A row the install does not name is saved beside the ones it does. */
static void test_a_row_the_install_does_not_name_is_saved(void) {
    boot("Other: 3\n", "Volume: 50\n");
    save();
    ASSERT_EQ_INT(-1, saved("Volume"));
    ASSERT_EQ_INT(0, saved("FollowCamera"));
    ASSERT_EQ_INT(1, saved("VSync"));
}

/* Whether through the row's owner or, as today's menus do, straight into the global. */
static void test_a_value_the_run_changed_is_saved(void) {
    boot("Other: 3\n", kInstall);
    g_volume = 60;
    Settings_Apply(&kRows[CAMERA], 0);
    save();
    ASSERT_EQ_INT(60, saved("Volume"));
    ASSERT_EQ_INT(0, saved("FollowCamera"));
    ASSERT_EQ_INT(-1, saved("VSync"));
}

/* The player's own line is theirs, the install's value or not. An older build's file, which
   holds the install's values as the player's, reads the same and is kept too. */
static void test_a_line_in_the_players_file_stays(void) {
    boot("Volume: 50\nFollowCamera: 0\n", kInstall);
    save();
    ASSERT_EQ_INT(50, saved("Volume"));
    ASSERT_EQ_INT(0, saved("FollowCamera"));
}

/* Under its older name too: the write moves it to the current one. */
static void test_the_players_line_under_an_older_name_is_theirs(void) {
    boot("AutoCameraCenter: 1\n", kInstall);
    save();
    ASSERT_EQ_INT(1, saved("FollowCamera"));
}

/* Back at the install's value with nothing written between: the file stays silent, and the
   next boot reads the same value from the install. */
static void test_a_change_taken_back_leaves_the_installs_value(void) {
    boot("Other: 3\n", kInstall);
    g_volume = 60;
    g_volume = 50;
    save();
    ASSERT_EQ_INT(-1, saved("Volume"));
}

/* With a write between, a resolution switch say, the file names the row by then. Left out
   now, it would keep the value the player went back on. */
static void test_a_change_taken_back_after_a_write_is_followed(void) {
    boot("Other: 3\n", kInstall);
    g_volume = 60;
    save();
    ASSERT_EQ_INT(60, saved("Volume"));
    g_volume = 50;
    save();
    ASSERT_EQ_INT(50, saved("Volume"));
}

/* A flag's value for one run is neither: not saved, and the install's is not either. */
static void test_a_flag_over_the_installs_value_saves_nothing(void) {
    boot("Other: 3\n", kInstall);
    g_vsyncForced = 1;
    g_vsync = 1;
    save();
    ASSERT_EQ_INT(-1, saved("VSync"));
}

/* A row that tracks its source knows when the run set it to what it already was. */
static void test_a_tracked_row_set_to_the_same_value_is_saved(void) {
    boot("Other: 3\n", kInstall);
    Settings_Apply(&kRows[VSYNC], 0);
    save();
    ASSERT_EQ_INT(0, saved("VSync"));
}

/* The value compared is the one the row came to hold, not the one the file spells. */
static void test_a_value_out_of_range_is_still_the_installs(void) {
    boot("Other: 3\n", "Volume: 999\n");
    ASSERT_EQ_INT(127, g_volume);
    save();
    ASSERT_EQ_INT(-1, saved("Volume"));
}

/* Written while a replay has the row: what counts is the value it gives back. */
static void test_a_borrowed_row_is_still_the_installs(void) {
    boot("Other: 3\n", kInstall);
    ASSERT_EQ_INT(1, Settings_Borrow(&kRows[VOLUME], 10));
    save();
    ASSERT_EQ_INT(-1, saved("Volume"));
    Settings_ReturnBorrowed();
}

/* Each read notes its own files: a row the last install gave is not remembered. */
static void test_a_later_read_forgets_the_last_install(void) {
    boot("Other: 3\n", "Volume: 97\nVSync: 1\n");
    boot("Other: 3\n", NULL);
    save();
    ASSERT_EQ_INT(97, saved("Volume"));
    ASSERT_EQ_INT(1, saved("VSync"));
}

static void test_a_run_only_value_over_the_installs_saves_nothing(void) {
    boot("Other: 3\n", kInstall);
    ASSERT_EQ_INT(1, run_only_volume(60));
    save();
    ASSERT_EQ_INT(-1, saved("Volume"));
    /* A second one, and one back at the install's value. */
    run_only_volume(70);
    save();
    ASSERT_EQ_INT(-1, saved("Volume"));
    run_only_volume(50);
    save();
    ASSERT_EQ_INT(-1, saved("Volume"));
}

/* The value the run-only command set is the install's, and still not the last word: the
   player had chosen another. */
static void test_a_players_change_outlives_a_run_only_return_to_the_installs(void) {
    boot("Other: 3\n", kInstall);
    g_volume = 60;
    ASSERT_EQ_INT(1, run_only_volume(50));
    save();
    ASSERT_EQ_INT(60, saved("Volume"));
    /* The same with the player's change already in the file. */
    boot("Volume: 60\n", kInstall);
    ASSERT_EQ_INT(1, run_only_volume(50));
    save();
    ASSERT_EQ_INT(60, saved("Volume"));
}

static void test_a_players_change_after_a_run_only_one_is_saved(void) {
    boot("Other: 3\n", kInstall);
    run_only_volume(60);
    g_volume = 65;
    save();
    ASSERT_EQ_INT(65, saved("Volume"));
    /* Then another run-only command: the file keeps what the player set. */
    boot("Other: 3\n", kInstall);
    run_only_volume(60);
    g_volume = 65;
    run_only_volume(50);
    save();
    ASSERT_EQ_INT(65, saved("Volume"));
}

/* A command that saves one key at once, as vsync does. The value a run-only command set is
   dropped, with none from before it to put in the file; the install's is saved once run-only
   commands have put it back, since it is what the key stands at without them. */
static void test_a_key_saved_at_once_after_run_only_commands(void) {
    boot("Other: 3\n", kInstall);
    run_only_volume(60);
    DefFileBufferInit((char *)kCfgPath, g_buffer, (S32)sizeof g_buffer);
    DefFileBufferWriteValue("Volume", 60);
    ASSERT_EQ_INT(-1, saved("Volume"));
    run_only_volume(50);
    DefFileBufferInit((char *)kCfgPath, g_buffer, (S32)sizeof g_buffer);
    DefFileBufferWriteValue("Volume", 50);
    DefFileBufferInit((char *)kCfgPath, g_buffer, (S32)sizeof g_buffer);
    ASSERT_EQ_INT(50, saved("Volume"));
}

/* A command that sets nothing holds nothing back, the install's rows included. */
static void test_a_run_only_command_that_sets_nothing_holds_nothing(void) {
    boot("Other: 3\n", kInstall);
    ASSERT_EQ_INT(0, run_only_volume(50));
    ASSERT_EQ_INT(0, ConfigOverlay_Count());
}

int main(void) {
    DefFileBufferSetWriteFilter(ConfigOverlay_Filter);
    RUN_TEST(test_an_installs_values_are_not_saved_as_the_players);
    RUN_TEST(test_the_next_install_answers_for_itself);
    RUN_TEST(test_an_install_with_no_config_saves_every_row);
    RUN_TEST(test_a_row_the_install_does_not_name_is_saved);
    RUN_TEST(test_a_value_the_run_changed_is_saved);
    RUN_TEST(test_a_line_in_the_players_file_stays);
    RUN_TEST(test_the_players_line_under_an_older_name_is_theirs);
    RUN_TEST(test_a_change_taken_back_leaves_the_installs_value);
    RUN_TEST(test_a_change_taken_back_after_a_write_is_followed);
    RUN_TEST(test_a_flag_over_the_installs_value_saves_nothing);
    RUN_TEST(test_a_tracked_row_set_to_the_same_value_is_saved);
    RUN_TEST(test_a_value_out_of_range_is_still_the_installs);
    RUN_TEST(test_a_borrowed_row_is_still_the_installs);
    RUN_TEST(test_a_later_read_forgets_the_last_install);
    RUN_TEST(test_a_run_only_value_over_the_installs_saves_nothing);
    RUN_TEST(test_a_players_change_outlives_a_run_only_return_to_the_installs);
    RUN_TEST(test_a_players_change_after_a_run_only_one_is_saved);
    RUN_TEST(test_a_key_saved_at_once_after_run_only_commands);
    RUN_TEST(test_a_run_only_command_that_sets_nothing_holds_nothing);
    remove(kCfgPath);
    remove(kLayerPath);
    TEST_SUMMARY();
    return test_failures != 0;
}
