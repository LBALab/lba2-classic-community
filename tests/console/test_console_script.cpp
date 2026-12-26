/* Console scripts (CONSOLE_SCRIPT.H): how a run splits and drains, `wait`, `exec`
   and its nesting, every named limit, and what the recorder is shown. */

#include "CONSOLE/CONSOLE.H"
#include "CONSOLE/CONSOLE_SCRIPT.H"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#ifdef _WIN32
#include <direct.h>
#define make_dir(p) _mkdir(p)
#else
#define make_dir(p) mkdir((p), 0700)
#endif
#include <vector>

/* Not assert: the presets build Release, where NDEBUG empties it, side effects and all. */
#define CHECK(cond)                                                                  \
    do {                                                                             \
        if (!(cond)) {                                                               \
            fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond); \
            exit(1);                                                                 \
        }                                                                            \
    } while (0)

static std::vector<std::string> g_lines; /* console output */
static std::vector<std::string> g_ran;   /* what the probe command was given */
static std::vector<std::string> g_rec;   /* what the recorder was shown */
static std::vector<std::string> g_hook;  /* line hook calls */
static std::string g_dir;

extern "C" void AffStringToBuffer(U8 *, U32, S32, S32, const char *, U8) {}
extern "C" void WindowToSurfaceCoords(S32 x, S32 y, S32 *sx, S32 *sy) {
    if (sx)
        *sx = x;
    if (sy)
        *sy = y;
}
void Console_RegisterAll(void) {}
int TryExecuteCheatByName(const char *) { return 0; }

/* The engine's recorder hook, which the console library declares weak. */
extern "C" void Record_CommandHook(const char *line) { g_rec.push_back(line); }

static void sink(const char *line) { g_lines.push_back(line ? line : ""); }

static void cmd_p(int argc, const char *argv[]) {
    std::string s;
    for (int i = 1; i < argc; i++) {
        if (i > 1)
            s += " ";
        s += argv[i];
    }
    g_ran.push_back(s);
}

static std::string g_hook_label; /* the label the line hook last saw */

static void hook(int flags, int phase, const char *label) {
    char b[32];
    snprintf(b, sizeof b, "%d:%d", flags, phase);
    g_hook.push_back(b);
    g_hook_label = label ? label : "";
}

static void reset() {
    Console_ScriptResetForTests();
    g_lines.clear();
    g_ran.clear();
    g_rec.clear();
    g_hook.clear();
}

static bool said(const char *needle) {
    for (size_t i = 0; i < g_lines.size(); i++)
        if (g_lines[i].find(needle) != std::string::npos)
            return true;
    return false;
}

/* The engine's side of waitfor: a condition word and whether it holds, a clock, and
   what a failed run reported. */
static std::string g_cond_true;   /* the condition that holds; "" for none */
static std::string g_failed;      /* the last failure's text */
static unsigned long g_clock = 0; /* ms */
static int g_polls_in_cmd = 0;    /* the `poll` probe: polls taken inside a command */

static int condition(const char *cond, char *why, size_t cap) {
    if (!strncmp(cond, "bogus", 5)) {
        snprintf(why, cap, "not one of mine");
        return -1;
    }
    if (g_cond_true == cond)
        return 1;
    snprintf(why, cap, "something else");
    return 0;
}

static void failed(int flags, const char *label, const char *why) {
    (void)flags;
    g_failed = std::string(label) + ": " + why;
}

static unsigned long clock_ms(void) { return g_clock; }

/* A command that polls the keyboard itself, as a `ui` capture opening a menu does. */
static void cmd_poll(int argc, const char *argv[]) {
    (void)argc;
    (void)argv;
    for (int i = 0; i < 3; i++)
        Console_ScriptPoll(1, 0);
    g_polls_in_cmd++;
}

static void write_file(const char *name, const std::string &text) {
    std::string path = g_dir + "/" + name;
    FILE *f = fopen(path.c_str(), "wb");
    CHECK(f);
    fwrite(text.data(), 1, text.size(), f);
    fclose(f);
}

static std::string ran() {
    std::string s;
    for (size_t i = 0; i < g_ran.size(); i++) {
        if (i)
            s += "|";
        s += g_ran[i];
    }
    return s;
}

static void expect_ran(const char *want) {
    if (ran() != want) {
        fprintf(stderr, "ran: '%s'\nwant: '%s'\n", ran().c_str(), want);
        exit(1);
    }
}

int main(void) {
    /* The temp folder from the environment: a native Windows build has no /tmp. */
    const char *base = getenv("TMPDIR");
    if (!base || !*base)
        base = getenv("TEMP");
    if (!base || !*base)
        base = getenv("TMP");
    if (!base || !*base)
        base = "/tmp";
    char tmpl[1024];
    snprintf(tmpl, sizeof tmpl, "%s/lba2cc_script_XXXXXX", base);
    CHECK(mkdtemp(tmpl));
    g_dir = tmpl;

    Console_SetLineSinkForTests(sink);
    Console_RegisterCommand("p", cmd_p, "probe");
    Console_ScriptRegister();
    Console_ScriptSetDirectory(g_dir.c_str());

    /* Splitting: newline and ';', trimmed, blank commands skipped, CRLF read. */
    reset();
    Console_ScriptRunText("p a;p b\n\n  p c  \r\np d", "t", 0);
    expect_ran("a|b|c|d");
    CHECK(Console_ScriptPending(0, NULL, 0, NULL) == 0);

    /* A comment runs to the end of its line, ';' included; `//` inside a word is not
       one, so a path keeps its slashes. */
    reset();
    Console_ScriptRunText("// p no; p no\np a // p no; p no\np x//y\np b", "t", 0);
    expect_ran("a|x//y|b");

    /* wait: the rest runs that many ticks later; a run started in a tick has already
       run as far as it can, so the tick it started in does not count. */
    reset();
    Console_ScriptRunText("p a; wait 2; p b; wait; p c", "t", 0);
    expect_ran("a");
    {
        char label[16];
        long w = 0;
        CHECK(Console_ScriptPending(0, label, sizeof label, &w) == 1);
        CHECK(!strcmp(label, "t") && w == 2);
    }
    Console_ScriptTick(0);
    expect_ran("a");
    Console_ScriptTick(0);
    expect_ran("a|b");
    Console_ScriptTick(0);
    expect_ran("a|b|c");
    CHECK(Console_ScriptPending(0, NULL, 0, NULL) == 0);

    /* Two runs drain oldest first, and each waits on its own. */
    reset();
    Console_ScriptRunText("wait; p 1a; wait 2; p 1b", "one", 0);
    Console_ScriptRunText("wait; p 2a; wait; p 2b", "two", 0);
    Console_ScriptTick(0);
    expect_ran("1a|2a");
    Console_ScriptTick(0);
    expect_ran("1a|2a|2b");
    Console_ScriptTick(0);
    expect_ran("1a|2a|2b|1b");

    /* wait's refusals. In a script a refused wait stops it: going on would run the
       rest early. */
    reset();
    Console_Execute("wait 3");
    CHECK(said("only inside a script"));
    Console_ScriptRunText("wait 0; p a", "t", 0);
    CHECK(said("a whole number of ticks"));
    CHECK(said("the rest of it is not run"));
    expect_ran("");
    Console_ScriptRunText("p b; wait 2x; p c", "t", 0);
    expect_ran("b");
    CHECK(Console_ScriptPending(0, NULL, 0, NULL) == 0);

    /* exec: the file's lines go in front of the rest, and a wait inside it pauses
       the run that exec'd it. .cfg is added to a bare name; a name may hold a
       space. */
    write_file("inner.cfg", "p i1\nwait\np i2\n");
    write_file("two words.cfg", "p spaced\n");
    reset();
    Console_ScriptRunText("p o1; exec inner; p o2; exec two words", "t", 0);
    expect_ran("o1|i1");
    Console_ScriptTick(0);
    expect_ran("o1|i1|i2|o2|spaced");

    /* exec typed outside any run starts one of its own. */
    reset();
    Console_Execute("exec inner");
    expect_ran("i1");
    CHECK(Console_ScriptPending(0, NULL, 0, NULL) == 1);
    Console_ScriptTick(0);
    expect_ran("i1|i2");

    /* Refused names, a missing file. */
    reset();
    Console_Execute("exec ../inner");
    Console_Execute("exec /etc/inner");
    Console_Execute("exec sub/../../inner");
    CHECK(g_ran.empty());
    CHECK(said("without .. or a full path"));
    Console_Execute("exec nothere");
    CHECK(said("cannot read"));

    /* Depth: a file that execs itself stops at the limit, and says so. */
    write_file("self.cfg", "p s\nexec self\n");
    reset();
    Console_ScriptRunText("exec self", "t", 0);
    CHECK(said("nested more than 8 deep"));
    CHECK(g_ran.size() == CONSOLE_SCRIPT_MAX_DEPTH);
    CHECK(Console_ScriptPending(0, NULL, 0, NULL) == 0);

    /* Breadth: a file that execs itself eight times would run 8^8 commands; the run
       stops at its command limit instead. */
    {
        std::string fan;
        for (int i = 0; i < 8; i++)
            fan += "exec fan\n";
        write_file("fan.cfg", fan);
        reset();
        Console_ScriptRunText("exec fan", "t", 0);
        CHECK(said("stopped after 65536 commands"));
        CHECK(Console_ScriptPending(0, NULL, 0, NULL) == 0);
    }

    /* Size: text and files at the limit are refused, not cut. */
    {
        std::string big(CONSOLE_SCRIPT_MAX_BYTES, 'p');
        reset();
        CHECK(!Console_ScriptRunText(big.c_str(), "big", 0));
        CHECK(said("at most"));
        write_file("big.cfg", big);
        Console_Execute("exec big");
        CHECK(said("at most"));
        CHECK(g_ran.empty());
        /* A nested exec that would overflow what the run holds unread: outer still has
           half the limit in comments to go when it execs filler, which is as long. */
        std::string comments;
        while (comments.size() < CONSOLE_SCRIPT_MAX_BYTES / 2 + 16)
            comments += "// " + std::string(96, 'c') + "\n";
        write_file("outer.cfg", "exec filler\n" + comments);
        write_file("filler.cfg", comments);
        reset();
        Console_ScriptRunText("exec outer; p after", "t", 0);
        CHECK(said("does not fit"));
        expect_ran("after");
    }

    /* A command too long for the console is skipped with a line, not cut short. */
    {
        std::string longcmd = "p " + std::string(300, 'x');
        reset();
        Console_ScriptRunText((longcmd + "\np next").c_str(), "t", 0);
        CHECK(said("256 characters or longer"));
        expect_ran("next");
    }

    /* A control byte in a file would end a command its author cannot see. */
    write_file("ctl.cfg", std::string("p a\n\x01\np b\n"));
    reset();
    Console_Execute("exec ctl");
    CHECK(said("control byte"));
    CHECK(g_ran.empty());

    /* Runs alive at once. */
    reset();
    for (int i = 0; i < CONSOLE_SCRIPT_MAX_RUNS; i++)
        CHECK(Console_ScriptRunText("wait 5; p w", "w", 0));
    CHECK(!Console_ScriptRunText("p late", "late", 0));
    CHECK(said("at most 8 scripts"));
    expect_ran("");

    /* The recorder sees what ran, never exec or wait. */
    reset();
    Console_ScriptRunText("p a; exec inner; wait; p b", "t", 0);
    Console_ScriptTick(0);
    Console_ScriptTick(0);
    for (size_t i = 0; i < g_rec.size(); i++)
        CHECK(g_rec[i].compare(0, 4, "exec") != 0 && g_rec[i].compare(0, 4, "wait") != 0);
    CHECK(g_rec.size() == 4); /* p a, p i1, p i2, p b */

    /* In any case of the word: a recorded `Exec` runs its file twice in the replay. */
    reset();
    Console_ScriptRunText("p a; Exec inner; WAIT; p b", "t", 0);
    Console_ScriptTick(0);
    Console_ScriptTick(0);
    expect_ran("a|i1|i2|b");
    CHECK(g_rec.size() == 4);

    /* The line hook frames each command with the run's flags, and a nested exec's
       lines carry the run's flags too. */
    reset();
    Console_ScriptSetLineHook(hook);
    write_file("one.cfg", "p n\n");
    Console_ScriptRunText("p a; exec one", "t", CONSOLE_SCRIPT_OVERLAY);
    {
        int f = 0;
        CHECK(!Console_ScriptExecuting(&f));
    }
    /* p a, exec one, p n: three commands, two hook calls each. */
    CHECK(g_hook.size() == 6);
    for (size_t i = 0; i < g_hook.size(); i++)
        CHECK(g_hook[i] == (i % 2 ? "1:1" : "1:0"));
    Console_ScriptSetLineHook(NULL);

    /* Pending counts only the runs the mask names: a command line's must finish, a
       script the player typed need not. */
    reset();
    Console_ScriptRunText("wait 3; p cl", "cl", CONSOLE_SCRIPT_COMMAND_LINE);
    Console_ScriptRunText("wait 3; p typed", "typed", 0);
    CHECK(Console_ScriptPending(0, NULL, 0, NULL) == 2);
    {
        char label[16];
        CHECK(Console_ScriptPending(CONSOLE_SCRIPT_COMMAND_LINE, label, sizeof label, NULL) == 1);
        CHECK(!strcmp(label, "cl"));
    }

    /* A command line's own text keeps a `//` inside an argument; a command that starts
       with one is still a comment; a file it execs takes comments after commands. */
    write_file("commented.cfg", "p f // gone\n");
    reset();
    Console_ScriptRunText("p //host/share; exec commented; p x //y; // p gone; p gone", "--exec",
                          CONSOLE_SCRIPT_COMMAND_LINE | CONSOLE_SCRIPT_NO_INLINE_COMMENTS);
    expect_ran("//host/share|f|x //y");

    /* A file that opens but cannot be read is not called too long. */
    CHECK(make_dir((g_dir + "/folder.cfg").c_str()) == 0);
    reset();
    Console_Execute("exec folder");
    CHECK(said("cannot read"));
    CHECK(!said("bytes, at most"));
    rmdir((g_dir + "/folder.cfg").c_str());

    /* runonly runs its command as a run-only run; the recorder stores a run-only
       run's commands as `runonly <command>`, once, and never the verb itself. */
    reset();
    Console_ScriptSetLineHook(hook);
    Console_Execute("runonly p lent");
    expect_ran("lent");
    CHECK(g_hook.size() == 2 && g_hook[0] == "5:0" && g_hook[1] == "5:1");
    CHECK(g_rec.size() == 1 && g_rec[0] == "runonly p lent");
    reset();
    Console_ScriptRunText("p a; exec one", "autoexec.cfg", CONSOLE_SCRIPT_OVERLAY);
    CHECK(g_rec.size() == 2 && g_rec[0] == "runonly p a" && g_rec[1] == "runonly p n");
    /* The hook hears the run's label, so a message names what set the value. */
    CHECK(g_hook_label == "autoexec.cfg");
    Console_ScriptSetLineHook(NULL);

    /* A run-only command too long to record whole behind its prefix is refused, and
       one character shorter runs: the console keeps 255 characters of a line. */
    {
        const size_t room = 255 - strlen(CONSOLE_SCRIPT_RUNONLY_PREFIX); /* 247 */
        std::string fits = "p " + std::string(room - 2, 'f');
        std::string over = "p " + std::string(room - 1, 'o');
        reset();
        Console_ScriptRunText(over.c_str(), "autoexec.cfg", CONSOLE_SCRIPT_OVERLAY);
        expect_ran("");
        CHECK(said("run-only command is 248 characters or longer"));
        CHECK(g_rec.empty());
        reset();
        Console_ScriptRunText(fits.c_str(), "autoexec.cfg", CONSOLE_SCRIPT_OVERLAY);
        CHECK(g_ran.size() == 1);
        CHECK(g_rec.size() == 1 && g_rec[0].size() == 255);
        /* The same long command from a run that is not run-only is not refused. */
        reset();
        Console_ScriptRunText(over.c_str(), "--exec", 0);
        CHECK(g_ran.size() == 1);
    }

    /* A held run neither counts down nor drains; once let go it resumes where it
       stood, and a run without the flag goes on meanwhile. */
    reset();
    Console_ScriptRunText("wait 2; p held", "autoexec.cfg", CONSOLE_SCRIPT_OVERLAY | CONSOLE_SCRIPT_AUTOEXEC);
    Console_ScriptRunText("wait 2; p free", "--exec", 0);
    Console_ScriptTick(CONSOLE_SCRIPT_AUTOEXEC);
    Console_ScriptTick(CONSOLE_SCRIPT_AUTOEXEC);
    Console_ScriptTick(CONSOLE_SCRIPT_AUTOEXEC);
    expect_ran("free");
    Console_ScriptTick(0);
    expect_ran("free");
    Console_ScriptTick(0);
    expect_ran("free|held");

    /* wait <n> polls: polls count it down and ticks do not. While a menu has the frame
       (drain), the run goes on at the poll that ends the wait; in play (no drain) it
       goes on at the next tick. */
    Console_ScriptSetConditionHook(condition);
    Console_ScriptSetFailHook(failed);
    Console_ScriptSetClock(clock_ms);
    Console_RegisterCommand("poll", cmd_poll, "polls inside a command");
    reset();
    Console_ScriptRunText("p a; wait 2 polls; p b; wait 2 polls; p c", "t", 0);
    expect_ran("a");
    Console_ScriptTick(0);
    expect_ran("a");
    Console_ScriptPoll(1, 0);
    expect_ran("a");
    Console_ScriptPoll(1, 0);
    expect_ran("a|b");
    Console_ScriptPoll(0, 0);
    Console_ScriptPoll(0, 0);
    expect_ran("a|b");
    Console_ScriptTick(0);
    expect_ran("a|b|c");
    CHECK(Console_ScriptPending(0, NULL, 0, NULL) == 0);

    /* A poll wait that runs out on MainLoop's poll (no drain) and then finds a menu
       polling (drain) before the tick goes on there: the menu holds the ticks back. */
    reset();
    Console_ScriptRunText("wait 1 polls; p a", "t", 0);
    Console_ScriptPoll(0, 0);
    expect_ran("");
    {
        char what[64];
        Console_ScriptPendingWhat(0, what, sizeof what);
        CHECK(std::string(what) == "for the next tick, its polls done");
    }
    Console_ScriptPoll(1, 0);
    expect_ran("a");
    CHECK(Console_ScriptPending(0, NULL, 0, NULL) == 0);

    /* `wait 2 ticks` is `wait 2`; a third word that is neither stops the run. */
    reset();
    Console_ScriptRunText("wait 2 ticks; p a; wait 2 frames; p b", "t", 0);
    Console_ScriptPoll(1, 0);
    Console_ScriptTick(0);
    expect_ran("");
    Console_ScriptTick(0);
    expect_ran("a");
    CHECK(said("wait frames: ticks or polls"));
    CHECK(Console_ScriptPending(0, NULL, 0, NULL) == 0);
    CHECK(g_failed == "t: wait frames: ticks or polls");
    g_failed.clear();

    /* waitfor: asked at each draining poll and each tick; one that holds already lets
       the run go on at once; held polls leave it alone. */
    reset();
    g_cond_true = "menu Sound";
    Console_ScriptRunText("waitfor menu Sound; p a; waitfor cursor Back; p b", "t", 0);
    expect_ran("a");
    Console_ScriptPoll(0, 0);
    g_cond_true = "cursor Back";
    Console_ScriptPoll(1, CONSOLE_SCRIPT_COMMAND_LINE); /* a hold for another kind of run */
    expect_ran("a|b");
    CHECK(Console_ScriptPending(0, NULL, 0, NULL) == 0);

    reset();
    g_cond_true = "";
    Console_ScriptRunText("waitfor play; p a", "ae", CONSOLE_SCRIPT_AUTOEXEC);
    g_cond_true = "play";
    Console_ScriptPoll(1, CONSOLE_SCRIPT_AUTOEXEC);
    Console_ScriptTick(CONSOLE_SCRIPT_AUTOEXEC);
    expect_ran("");
    Console_ScriptTick(0);
    expect_ran("a");

    /* A run whose last command is a waitfor still has to see it met: it stays pending,
       and ends when the condition holds. */
    reset();
    g_cond_true = "";
    Console_ScriptRunText("p a; waitfor title", "t", CONSOLE_SCRIPT_COMMAND_LINE);
    CHECK(Console_ScriptPending(CONSOLE_SCRIPT_COMMAND_LINE, NULL, 0, NULL) == 1);
    {
        char what[64];
        Console_ScriptPendingWhat(CONSOLE_SCRIPT_COMMAND_LINE, what, sizeof what);
        CHECK(!strcmp(what, "for title"));
    }
    g_cond_true = "title";
    Console_ScriptPoll(1, 0);
    CHECK(Console_ScriptPending(0, NULL, 0, NULL) == 0);
    CHECK(g_failed.empty());

    /* A condition the engine does not know stops the run at once and says why. */
    reset();
    g_failed.clear();
    Console_ScriptRunText("p a; waitfor bogus thing; p b", "t", CONSOLE_SCRIPT_COMMAND_LINE);
    expect_ran("a");
    CHECK(Console_ScriptPending(0, NULL, 0, NULL) == 0);
    CHECK(g_failed == "t: waitfor bogus thing: not one of mine");

    /* The limit is real time, from the engine's clock, whatever the polls did; the
       message says what was on screen instead. */
    reset();
    g_failed.clear();
    g_cond_true = "";
    g_clock = 1000;
    Console_ScriptRunText("waitfor menu Sound; p never", "t", 0);
    for (int i = 0; i < 1000; i++)
        Console_ScriptPoll(1, 0);
    CHECK(Console_ScriptPending(0, NULL, 0, NULL) == 1);
    g_clock = 1000 + CONSOLE_SCRIPT_WAITFOR_MS;
    Console_ScriptPoll(1, 0);
    CHECK(Console_ScriptPending(0, NULL, 0, NULL) == 1);
    g_clock++;
    Console_ScriptPoll(1, 0);
    CHECK(Console_ScriptPending(0, NULL, 0, NULL) == 0);
    expect_ran("");
    CHECK(g_failed.find("waitfor menu Sound: not met in 30 seconds; on screen: something else") != std::string::npos);

    /* Time a run is held (the attract reel) does not count against its waitfor. */
    reset();
    g_failed.clear();
    g_clock = 1000;
    Console_ScriptRunText("waitfor menu Sound; p late", "t", CONSOLE_SCRIPT_AUTOEXEC);
    g_clock = 1000 + 2 * CONSOLE_SCRIPT_WAITFOR_MS;
    Console_ScriptPoll(1, CONSOLE_SCRIPT_AUTOEXEC);
    g_clock++;
    Console_ScriptPoll(1, 0);
    CHECK(Console_ScriptPending(0, NULL, 0, NULL) == 1);
    CHECK(g_failed.empty());
    g_cond_true = "menu Sound";
    Console_ScriptPoll(1, 0);
    expect_ran("late");
    g_cond_true = "";

    /* A command that polls inside a poll's drain runs no script from those polls: the
       other run waiting on polls neither counts them nor drains inside the command. */
    reset();
    g_cond_true = "";
    Console_ScriptRunText("wait 1 polls; poll; p a", "one", 0);
    Console_ScriptRunText("wait 2 polls; p b", "two", 0);
    Console_ScriptPoll(1, 0);
    CHECK(g_polls_in_cmd == 1);
    expect_ran("a");
    Console_ScriptPoll(1, 0);
    expect_ran("a|b");

    /* waitfor and wait outside a run are refused. */
    reset();
    Console_Execute("waitfor title");
    CHECK(said("waitfor: only inside a script"));
    Console_ScriptSetConditionHook(NULL);
    Console_ScriptSetFailHook(NULL);
    Console_ScriptSetClock(NULL);

    unlink((g_dir + "/commented.cfg").c_str());
    unlink((g_dir + "/inner.cfg").c_str());
    unlink((g_dir + "/two words.cfg").c_str());
    unlink((g_dir + "/self.cfg").c_str());
    unlink((g_dir + "/fan.cfg").c_str());
    unlink((g_dir + "/big.cfg").c_str());
    unlink((g_dir + "/outer.cfg").c_str());
    unlink((g_dir + "/filler.cfg").c_str());
    unlink((g_dir + "/ctl.cfg").c_str());
    unlink((g_dir + "/one.cfg").c_str());
    rmdir(g_dir.c_str());
    printf("test_console_script: ok\n");
    return 0;
}
