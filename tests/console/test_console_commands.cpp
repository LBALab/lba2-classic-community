#include "CONSOLE/CONSOLE.H"
#include "CONSOLE/CONSOLE_STATE.H"

#include <SYSTEM/LIMITS.H>

#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

static std::vector<std::string> g_lines;

extern "C" void AffStringToBuffer(U8 *dst, U32 pitch, S32 x, S32 y, const char *str, U8 ink) {
    (void)dst;
    (void)pitch;
    (void)x;
    (void)y;
    (void)str;
    (void)ink;
}

extern "C" void WindowToSurfaceCoords(S32 windowX, S32 windowY, S32 *surfaceX, S32 *surfaceY) {
    if (surfaceX)
        *surfaceX = windowX;
    if (surfaceY)
        *surfaceY = windowY;
}

void Console_RegisterAll(void) {
}

int TryExecuteCheatByName(const char *name) {
    (void)name;
    return 0;
}

static void test_line_sink(const char *line) {
    g_lines.push_back(line ? line : "");
}

static void clear_lines() {
    g_lines.clear();
}

static bool has_line_containing(const char *needle) {
    for (size_t i = 0; i < g_lines.size(); i++) {
        if (g_lines[i].find(needle) != std::string::npos)
            return true;
    }
    return false;
}

/* A setter with the rule a settings table's toggle uses: any non-zero is on. */
static void set_truthy_for_test(void *ctx, int value) {
    *(int *)ctx = value ? 1 : 0;
}

static int g_set_calls = 0;

static void set_counting_for_test(void *ctx, int value) {
    g_set_calls++;
    *(int *)ctx = value ? 1 : 0;
}

/* A screenshot asked for by a path as long as the game builds them is taken under that
 * name: a shorter buffer on the way writes it to another one, and says it worked.
 * Returns rather than asserts, because a Release build empties assert. */
static bool screenshot_keeps_a_long_path() {
    char asked[ADELINE_MAX_PATH];
    char kept[ADELINE_MAX_PATH] = "";
    int png = 0;
    memset(asked, 'a', sizeof(asked) - 1);
    asked[sizeof(asked) - 1] = '\0';
    Console_RequestScreenshot(asked, 1);
    const bool pending = Console_HasPendingScreenshot(kept, sizeof(kept), &png) != 0;
    Console_ClearPendingScreenshot();
    if (!pending || png != 1 || strcmp(kept, asked) != 0) {
        printf("FAIL screenshot: a path of %u characters was kept as one of %u\n",
               (unsigned)strlen(asked), (unsigned)strlen(kept));
        return false;
    }
    return true;
}

static void cmd_status_for_test(int argc, const char *argv[]) {
    (void)argc;
    (void)argv;
    S16 vars[256];
    memset(vars, 0, sizeof(vars));
    vars[CONSOLE_LISTVAR_FLAG_CHAPTER] = 7;
    char line[128];
    Console_FormatStatusIslandLine_FromState(line, sizeof(line), 10, 3, vars, CONSOLE_LISTVAR_FLAG_CHAPTER);
    Console_Print("%s", line);
}

int main(void) {
    int fps = 0;

    if (!screenshot_keeps_a_long_path()) {
        return 1;
    }

    Console_SetLineSinkForTests(test_line_sink);
    Console_RegisterCommand("status", cmd_status_for_test, "Print test status line");
    Console_RegisterCvar("fps", &fps, CONSOLE_CVAR_INT, "Frame rate display");

    clear_lines();
    Console_Execute("help status");
    assert(has_line_containing("status - Print test status line"));

    clear_lines();
    Console_Execute("cmdlist");
    assert(has_line_containing("status"));

    clear_lines();
    Console_Execute("status");
    assert(has_line_containing("Island: 10  Cube: 3  Chapter: 7"));

    clear_lines();
    Console_Execute("fps 1");
    assert(fps == 1);
    assert(has_line_containing("fps = 1"));

    /* A bool whose owner decides. A word means what it means on a plain bool,
     * and a number reaches the owner as typed: `on` once arrived as 0 and
     * switched the setting off. */
    int toggle = 0;
    Console_RegisterCvarCoerced("toggle", &toggle, CONSOLE_CVAR_BOOL, set_truthy_for_test, &toggle, "Test toggle");
    Console_Execute("toggle on");
    assert(toggle == 1);
    Console_Execute("toggle off");
    assert(toggle == 0);
    Console_Execute("toggle yes");
    assert(toggle == 1);
    Console_Execute("toggle no");
    assert(toggle == 0);
    Console_Execute("toggle 2");
    assert(toggle == 1);
    Console_Execute("toggle 0");
    assert(toggle == 0);
    clear_lines();
    Console_Execute("toggle");
    assert(toggle == 1);
    assert(has_line_containing("toggle = 1"));

    /* get reads without writing: a bare name would toggle the bool, and the owner's
     * setter (which persists in the engine) must not run at all. */
    g_set_calls = 0;
    int counted = 1;
    unsigned char small = 1;
    Console_RegisterCvarCoerced("counted", &counted, CONSOLE_CVAR_BOOL, set_counting_for_test, &counted, "Test counted");
    Console_RegisterCvar("small", &small, CONSOLE_CVAR_BOOL_U8, "Test u8 bool");
    clear_lines();
    Console_Execute("get counted");
    Console_Execute("get counted");
    assert(counted == 1);
    assert(g_set_calls == 0);
    assert(g_lines.size() == 2 && g_lines[0] == "counted = 1" && g_lines[1] == "counted = 1");
    clear_lines();
    Console_Execute("get small fps toggle");
    assert(small == 1 && fps == 1 && toggle == 1);
    assert(g_lines.size() == 3);
    assert(g_lines[0] == "small = 1" && g_lines[1] == "fps = 1" && g_lines[2] == "toggle = 1");
    clear_lines();
    Console_Execute("get nosuch fps");
    assert(has_line_containing("get: no cvar named nosuch"));
    assert(has_line_containing("fps = 1"));
    clear_lines();
    Console_Execute("get");
    assert(has_line_containing("Usage: get <cvar>"));
    /* More names than the parser keeps: say so, rather than drop the tail unseen. */
    clear_lines();
    Console_Execute("get fps fps fps fps fps fps fps fps fps fps fps fps fps fps fps fps");
    assert(has_line_containing("read the first 15 names only"));
    clear_lines();
    Console_Execute("get fps fps fps fps fps fps fps fps fps fps fps fps fps fps fps   ");
    assert(!has_line_containing("read the first"));
    /* A line past the buffer is cut; here inside "fpsabc", leaving "fps". Read
       nothing rather than print a setting nobody asked for. */
    clear_lines();
    Console_Execute(("get " + std::string(248, ' ') + "fpsabc").c_str());
    assert(has_line_containing("nothing read"));
    assert(!has_line_containing("fps = "));
    clear_lines();
    Console_Execute("help get");
    assert(has_line_containing("Usage: get <cvar>"));

    clear_lines();
    Console_Execute("unknown_thing");
    assert(has_line_containing("Unknown command: unknown_thing"));

    /* Console_Print splits on '\n' so callers can pass multi-line strings
     * naturally (matches printf intuition). Empty segments — from leading,
     * trailing, or repeated '\n' — collapse so the user doesn't see
     * spurious blank lines. */
    clear_lines();
    Console_Print("first\nsecond\nthird");
    assert(g_lines.size() == 3);
    assert(g_lines[0] == "first");
    assert(g_lines[1] == "second");
    assert(g_lines[2] == "third");

    clear_lines();
    Console_Print("\nfoo\n\nbar\n");
    assert(g_lines.size() == 2);
    assert(g_lines[0] == "foo");
    assert(g_lines[1] == "bar");

    clear_lines();
    Console_Print("single line, no newline");
    assert(g_lines.size() == 1);
    assert(g_lines[0] == "single line, no newline");

    /* A wholly-empty message is an intentional blank-line spacer (Log_Raw("")
     * between boot-log groups) and is preserved as one blank line, matching the
     * terminal and file sinks. Blanks *within* a non-empty message (above) still
     * collapse. */
    clear_lines();
    Console_Print("");
    assert(g_lines.size() == 1);
    assert(g_lines[0] == "");

    Console_SetLineSinkForTests(NULL);
    return 0;
}
