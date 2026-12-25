/* Console scripts: runs, `exec` and `wait`. See CONSOLE_SCRIPT.H. */

#include "CONSOLE_SCRIPT.H"
#include "CONSOLE.H"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SYSTEM/LIMITS.H> /* ADELINE_MAX_PATH */

/* What Console_Execute keeps of a line (CONSOLE.CPP's CONSOLE_LINE_MAX). A longer
   command is refused here rather than cut there, so a key walk cannot lose its
   closing Esc without a word. */
#define SCRIPT_LINE_MAX 256

/* A line by itself that ends a nested exec's text: the run's depth drops when it
   is read. A control byte, so no file can spell it; a file holding one is
   refused. */
#define SCRIPT_POP '\x01'

typedef struct {
    int used;
    unsigned long seq; /* start order, so the oldest drains first */
    int flags;
    int depth;
    long wait;
    int wait_polls; /* the wait counts keyboard polls, not ticks */
    long lines;
    unsigned long cond_since;   /* the clock when the waitfor began */
    char cond[SCRIPT_LINE_MAX]; /* the waitfor's condition; "" when none */
    size_t len;
    char label[64];
    char text[CONSOLE_SCRIPT_MAX_BYTES];
} T_SCRIPT_RUN;

static T_SCRIPT_RUN s_runs[CONSOLE_SCRIPT_MAX_RUNS];
static unsigned long s_seq = 0;
static T_SCRIPT_RUN *s_current = NULL; /* the run whose command is executing */
static char s_dir[ADELINE_MAX_PATH] = "";
static Console_ScriptLineHook s_hook = NULL;
static Console_ScriptCondition s_condition = NULL;
static Console_ScriptFailHook s_fail = NULL;
static Console_ScriptClock s_clock = NULL;
static int s_in_poll = 0;

void Console_ScriptSetDirectory(const char *dir) {
    if (dir == NULL) {
        s_dir[0] = '\0';
        return;
    }
    strncpy(s_dir, dir, sizeof s_dir - 1);
    s_dir[sizeof s_dir - 1] = '\0';
}

void Console_ScriptSetLineHook(Console_ScriptLineHook hook) {
    s_hook = hook;
}

void Console_ScriptSetConditionHook(Console_ScriptCondition hook) {
    s_condition = hook;
}

void Console_ScriptSetFailHook(Console_ScriptFailHook hook) {
    s_fail = hook;
}

void Console_ScriptSetClock(Console_ScriptClock clock) {
    s_clock = clock;
}

int Console_ScriptExecuting(int *flags) {
    if (s_current == NULL)
        return 0;
    if (flags != NULL)
        *flags = s_current->flags;
    return 1;
}

int Console_ScriptReadFile(const char *path, char *buf, size_t cap, long *len) {
    FILE *f;
    long n;
    size_t got;

    *len = -1;
    if (path == NULL || !path[0])
        return 0;
    f = fopen(path, "rb");
    if (f == NULL)
        return 0;
    /* Read, don't ask the size first: glibc opens a folder and seeks its end to a
       huge offset, which would read as too long. Up to one byte past the limit. */
    n = CONSOLE_SCRIPT_MAX_BYTES - 1;
    if ((size_t)n >= cap)
        n = (long)cap - 1;
    got = fread(buf, 1, (size_t)n + 1, f);
    if (ferror(f)) {
        fclose(f); /* opened but not read: a folder, or an I/O error, not a size */
        return 0;
    }
    if (got > (size_t)n) {
        /* Too long: its size for the message, at least what was read. */
        long size = (long)got;
        if (fseek(f, 0, SEEK_END) == 0 && ftell(f) > size)
            size = ftell(f);
        fclose(f);
        *len = size;
        return 0;
    }
    fclose(f);
    *len = (long)got;
    buf[got] = '\0';
    return 1;
}

/* A file holding a NUL or the pop byte would end a command where its author did
   not see one. */
static int text_is_clean(const char *text, size_t n) {
    size_t i;
    for (i = 0; i < n; i++) {
        if (text[i] == '\0' || text[i] == SCRIPT_POP)
            return 0;
    }
    return 1;
}

static T_SCRIPT_RUN *run_alloc(void) {
    int i;
    for (i = 0; i < CONSOLE_SCRIPT_MAX_RUNS; i++) {
        if (!s_runs[i].used)
            return &s_runs[i];
    }
    return NULL;
}

/* Take the next command off the front of `r` into `out`. Returns 0 when the run is
   empty, -1 for a command too long to run (taken off and dropped), -2 for the end
   of a nested exec, 1 for a command (possibly empty). */
static int run_take(T_SCRIPT_RUN *r, char *out) {
    size_t i = 0, end, n;
    int comment = 0;
    /* A command line's own text (depth 0 of a NO_INLINE_COMMENTS run) takes `//`
       only where a command begins; anything a nested exec put in front is file
       text and takes it after a blank too. */
    const int inline_comments = !((r->flags & CONSOLE_SCRIPT_NO_INLINE_COMMENTS) && r->depth == 0);

    if (r->len == 0)
        return 0;
    if (r->text[0] == SCRIPT_POP) {
        i = 1;
        if (i < r->len && r->text[i] == '\n')
            i++;
        memmove(r->text, r->text + i, r->len - i);
        r->len -= i;
        return -2;
    }

    /* The command ends at a newline, a ';', or a `//` that starts a comment, at the
       line's start or after a blank. A comment runs to the end of the line, ';'
       included. */
    while (i < r->len && r->text[i] != '\n' && r->text[i] != ';') {
        if (r->text[i] == '/' && i + 1 < r->len && r->text[i + 1] == '/') {
            size_t k = i;
            while (k > 0 && (r->text[k - 1] == ' ' || r->text[k - 1] == '\t' || r->text[k - 1] == '\r'))
                k--;
            if (k == 0 || (inline_comments && k < i)) {
                comment = 1;
                break;
            }
        }
        i++;
    }
    end = i;
    if (comment) {
        while (i < r->len && r->text[i] != '\n')
            i++;
    }
    if (i < r->len)
        i++; /* the separator */

    /* Trim, then copy. */
    {
        size_t a = 0, b = end;
        while (a < b && (r->text[a] == ' ' || r->text[a] == '\t' || r->text[a] == '\r'))
            a++;
        while (b > a && (r->text[b - 1] == ' ' || r->text[b - 1] == '\t' || r->text[b - 1] == '\r'))
            b--;
        n = b - a;
        if (n >= SCRIPT_LINE_MAX) {
            memmove(r->text, r->text + i, r->len - i);
            r->len -= i;
            return -1;
        }
        memcpy(out, r->text + a, n);
        out[n] = '\0';
    }
    memmove(r->text, r->text + i, r->len - i);
    r->len -= i;
    return 1;
}

static void run_free(T_SCRIPT_RUN *r) {
    r->used = 0;
    r->len = 0;
    r->wait = 0;
    r->wait_polls = 0;
    r->cond[0] = '\0';
    r->cond_since = 0;
}

/* The run stops: the rest of it is dropped, then the engine hears why. */
static void run_fail(T_SCRIPT_RUN *r, const char *why) {
    int flags = r->flags;
    char label[sizeof r->label];
    memcpy(label, r->label, sizeof label);
    Console_Print("script: %s: %s; the rest of it is not run", label, why);
    run_free(r);
    if (s_fail != NULL)
        s_fail(flags, label, why);
}

/* Ask the engine about the run's waitfor. 1 met (the waitfor is cleared), 0 not yet,
   -1 failed (the run is gone). */
static int run_check(T_SCRIPT_RUN *r) {
    char why[160];
    int got;
    if (!r->cond[0])
        return 1;
    why[0] = '\0';
    got = s_condition != NULL ? s_condition(r->cond, why, sizeof why) : -1;
    if (got > 0) {
        r->cond[0] = '\0';
        return 1;
    }
    if (got < 0) {
        char msg[sizeof why + SCRIPT_LINE_MAX + 16];
        snprintf(msg, sizeof msg, "waitfor %s: %s", r->cond, why[0] ? why : "not a condition this build knows");
        run_fail(r, msg);
        return -1;
    }
    return 0;
}

/* Execute commands from the front of `r` until it is empty or waits. */
static void run_drain(T_SCRIPT_RUN *r) {
    char line[SCRIPT_LINE_MAX];

    while (r->used && r->wait == 0 && !r->cond[0]) {
        int got = run_take(r, line);
        if (got == 0)
            break;
        if (got == -2) {
            if (r->depth > 0)
                r->depth--;
            continue;
        }
        if (got == -1) {
            Console_Print("script: %s: a command is %d characters or longer; skipped", r->label,
                          SCRIPT_LINE_MAX);
            continue;
        }
        if (!line[0])
            continue;
        if ((r->flags & CONSOLE_SCRIPT_OVERLAY) &&
            strlen(line) + sizeof CONSOLE_SCRIPT_RUNONLY_PREFIX - 1 >= SCRIPT_LINE_MAX) {
            Console_Print("script: %s: a run-only command is %lu characters or longer; skipped", r->label,
                          (unsigned long)(SCRIPT_LINE_MAX - (sizeof CONSOLE_SCRIPT_RUNONLY_PREFIX - 1)));
            continue;
        }
        if (++r->lines > CONSOLE_SCRIPT_MAX_LINES) {
            Console_Print("script: %s: stopped after %d commands", r->label, CONSOLE_SCRIPT_MAX_LINES);
            r->len = 0;
            break;
        }
        {
            T_SCRIPT_RUN *outer = s_current;
            s_current = r;
            if (s_hook != NULL)
                s_hook(r->flags, 0, r->label);
            Console_Execute(line);
            if (s_hook != NULL)
                s_hook(r->flags, 1, r->label);
            s_current = outer;
        }
    }
    /* Used up, unless its last command is a waitfor still waiting: that one has to be
       met, or time out, like any other. */
    if (r->used && r->len == 0 && !r->cond[0])
        run_free(r);
}

int Console_ScriptRunText(const char *text, const char *label, int flags) {
    T_SCRIPT_RUN *r;
    size_t n;

    if (text == NULL)
        return 0;
    if (label == NULL)
        label = "script";
    n = strlen(text);
    if (n >= CONSOLE_SCRIPT_MAX_BYTES) {
        Console_Print("script: %s is %lu bytes, at most %d", label, (unsigned long)n,
                      CONSOLE_SCRIPT_MAX_BYTES - 1);
        return 0;
    }
    if (!text_is_clean(text, n)) {
        Console_Print("script: %s holds a control byte that cannot be run", label);
        return 0;
    }
    r = run_alloc();
    if (r == NULL) {
        Console_Print("script: at most %d scripts run at once; %s not run", CONSOLE_SCRIPT_MAX_RUNS, label);
        return 0;
    }
    memset(r, 0, offsetof(T_SCRIPT_RUN, text));
    r->used = 1;
    r->seq = ++s_seq;
    r->flags = flags;
    strncpy(r->label, label, sizeof r->label - 1);
    r->label[sizeof r->label - 1] = '\0';
    memcpy(r->text, text, n);
    r->len = n;
    run_drain(r);
    return 1;
}

int Console_ScriptRunFile(const char *path, const char *label, int flags) {
    static char buf[CONSOLE_SCRIPT_MAX_BYTES];
    long len;

    if (!Console_ScriptReadFile(path, buf, sizeof buf, &len)) {
        if (len < 0)
            Console_Print("exec: cannot read %s", path ? path : "(none)");
        else
            Console_Print("exec: %s is %ld bytes, at most %d", path, len, CONSOLE_SCRIPT_MAX_BYTES - 1);
        return 0;
    }
    Console_Print("exec: %s", path);
    return Console_ScriptRunText(buf, label ? label : path, flags);
}

void Console_ScriptTick(int hold) {
    unsigned long upto = s_seq;
    unsigned long done = 0;

    /* Oldest first, and only the runs alive when the tick began: one started during
       the tick has already run as far as it can. */
    for (;;) {
        T_SCRIPT_RUN *next = NULL;
        int i;
        for (i = 0; i < CONSOLE_SCRIPT_MAX_RUNS; i++) {
            T_SCRIPT_RUN *r = &s_runs[i];
            if (r->used && r->seq > done && r->seq <= upto && (next == NULL || r->seq < next->seq))
                next = r;
        }
        if (next == NULL)
            break;
        done = next->seq;
        if (next->flags & hold)
            continue;
        if (next->cond[0]) {
            if (run_check(next) <= 0)
                continue;
        } else if (next->wait_polls) {
            if (next->wait > 0)
                continue; /* the polls count it down */
            next->wait_polls = 0;
        } else if (next->wait > 0 && --next->wait > 0) {
            continue;
        }
        run_drain(next);
    }
}

void Console_ScriptPoll(int drain, int hold) {
    unsigned long upto = s_seq;
    unsigned long done = 0;

    /* A command a run executes here may poll the keyboard itself (a `ui` capture opens
       a menu); that inner poll must not drain the run it is part of. */
    if (s_in_poll)
        return;
    s_in_poll = 1;
    for (;;) {
        T_SCRIPT_RUN *next = NULL;
        int i;
        for (i = 0; i < CONSOLE_SCRIPT_MAX_RUNS; i++) {
            T_SCRIPT_RUN *r = &s_runs[i];
            if (r->used && r->seq > done && r->seq <= upto && (next == NULL || r->seq < next->seq))
                next = r;
        }
        if (next == NULL)
            break;
        done = next->seq;
        if (next->flags & hold) {
            /* Time held (the attract reel) is not time the condition had to hold. */
            if (next->cond[0] && s_clock != NULL)
                next->cond_since = s_clock();
            continue;
        }
        if (next->cond[0]) {
            if (s_clock != NULL && s_clock() - next->cond_since > CONSOLE_SCRIPT_WAITFOR_MS) {
                char msg[SCRIPT_LINE_MAX + 256], now[160];
                now[0] = '\0';
                if (s_condition != NULL)
                    (void)s_condition(next->cond, now, sizeof now);
                snprintf(msg, sizeof msg, "waitfor %s: not met in %d seconds%s%s", next->cond,
                         CONSOLE_SCRIPT_WAITFOR_MS / 1000, now[0] ? "; on screen: " : "", now);
                run_fail(next, msg);
                continue;
            }
            if (!drain || run_check(next) <= 0)
                continue;
        } else if (next->wait_polls && next->wait > 0) {
            if (--next->wait > 0 || !drain)
                continue;
            next->wait_polls = 0;
        } else if (next->wait_polls && drain) {
            /* Ran out on MainLoop's poll, and a menu opened before the tick came: the
               menu holds the ticks back, so the run goes on here. */
            next->wait_polls = 0;
        } else {
            continue; /* waiting for ticks, or a run of a tick still under way */
        }
        run_drain(next);
    }
    s_in_poll = 0;
}

int Console_ScriptPending(int mask, char *label, size_t cap, long *wait) {
    T_SCRIPT_RUN *oldest = NULL;
    int i, n = 0;

    for (i = 0; i < CONSOLE_SCRIPT_MAX_RUNS; i++) {
        if (!s_runs[i].used || (s_runs[i].flags & mask) != mask)
            continue;
        n++;
        if (oldest == NULL || s_runs[i].seq < oldest->seq)
            oldest = &s_runs[i];
    }
    if (oldest != NULL && label != NULL && cap > 0) {
        strncpy(label, oldest->label, cap - 1);
        label[cap - 1] = '\0';
    }
    if (oldest != NULL && wait != NULL)
        *wait = oldest->wait;
    return n;
}

void Console_ScriptPendingWhat(int mask, char *what, size_t cap) {
    T_SCRIPT_RUN *oldest = NULL;
    int i;

    if (what == NULL || cap == 0)
        return;
    what[0] = '\0';
    for (i = 0; i < CONSOLE_SCRIPT_MAX_RUNS; i++) {
        if (s_runs[i].used && (s_runs[i].flags & mask) == mask && (oldest == NULL || s_runs[i].seq < oldest->seq))
            oldest = &s_runs[i];
    }
    if (oldest == NULL)
        return;
    if (oldest->cond[0])
        snprintf(what, cap, "for %s", oldest->cond);
    else if (oldest->wait_polls && oldest->wait == 0)
        snprintf(what, cap, "for the next tick, its polls done");
    else
        snprintf(what, cap, "%ld %s(s)", oldest->wait, oldest->wait_polls ? "poll" : "tick");
}

void Console_ScriptResetForTests(void) {
    int i;
    for (i = 0; i < CONSOLE_SCRIPT_MAX_RUNS; i++)
        run_free(&s_runs[i]);
    s_current = NULL;
    s_in_poll = 0;
}

/* ---- exec ------------------------------------------------------------------ */

/* The name is the rest of the line, so a file may have a space in it the way a
   save name may (`load Desert Island`). Only a plain name under the directory:
   no absolute path, no drive, no `..`. */
static int exec_resolve(int argc, const char *argv[], char *name, size_t ncap, char *path, size_t pcap) {
    size_t at = 0;
    int i;
    const char *base, *p;

    name[0] = '\0';
    for (i = 1; i < argc; i++) {
        size_t l = strlen(argv[i]);
        if (at + l + 2 > ncap)
            return 0;
        if (at)
            name[at++] = ' ';
        memcpy(name + at, argv[i], l);
        at += l;
        name[at] = '\0';
    }
    if (name[0] == '/' || name[0] == '\\' || (name[0] && name[1] == ':'))
        return 0;
    for (p = name; *p; p++) {
        if (p[0] == '.' && p[1] == '.' && (p == name || p[-1] == '/' || p[-1] == '\\') &&
            (p[2] == '\0' || p[2] == '/' || p[2] == '\\'))
            return 0;
    }
    /* Doom 3's DefaultFileExtension: `exec mine` reads mine.cfg. */
    base = name;
    for (p = name; *p; p++) {
        if (*p == '/' || *p == '\\')
            base = p + 1;
    }
    {
        size_t dl = strlen(s_dir);
        const char *sep = (dl > 0 && (s_dir[dl - 1] == '/' || s_dir[dl - 1] == '\\')) ? "" : "/";
        int w = snprintf(path, pcap, "%s%s%s%s", s_dir, sep, name, strchr(base, '.') ? "" : ".cfg");
        if (w < 0 || (size_t)w >= pcap)
            return 0;
    }
    return 1;
}

static void cmd_exec(int argc, const char *argv[]) {
    static char buf[CONSOLE_SCRIPT_MAX_BYTES];
    char name[256], path[1024];
    long len;
    size_t n;
    T_SCRIPT_RUN *r = s_current;

    if (argc < 2) {
        Console_Print("Usage: exec <file>");
        return;
    }
    if (!s_dir[0]) {
        Console_Print("exec: no user folder to read from");
        return;
    }
    if (!exec_resolve(argc, argv, name, sizeof name, path, sizeof path)) {
        Console_Print("exec: %s: a file in the user folder, without .. or a full path", argc > 1 ? argv[1] : "");
        return;
    }
    if (!Console_ScriptReadFile(path, buf, sizeof buf, &len)) {
        if (len < 0)
            Console_Print("exec: cannot read %s", path);
        else
            Console_Print("exec: %s is %ld bytes, at most %d", path, len, CONSOLE_SCRIPT_MAX_BYTES - 1);
        return;
    }
    n = (size_t)len;

    if (r == NULL) {
        /* Typed at the prompt, or from a caller outside any run: a run of its own. */
        Console_Print("exec: %s", path);
        Console_ScriptRunText(buf, name, 0);
        return;
    }
    if (r->depth >= CONSOLE_SCRIPT_MAX_DEPTH) {
        Console_Print("exec: %s: nested more than %d deep; not run", name, CONSOLE_SCRIPT_MAX_DEPTH);
        return;
    }
    if (!text_is_clean(buf, n)) {
        Console_Print("script: %s holds a control byte that cannot be run", name);
        return;
    }
    /* In front of the rest of the run: the file, a newline, then the pop line. */
    if (r->len + n + 3 > CONSOLE_SCRIPT_MAX_BYTES - 1) {
        Console_Print("exec: %s does not fit: a script holds at most %d bytes unread", name,
                      CONSOLE_SCRIPT_MAX_BYTES - 1);
        return;
    }
    memmove(r->text + n + 3, r->text, r->len);
    memcpy(r->text, buf, n);
    r->text[n] = '\n';
    r->text[n + 1] = SCRIPT_POP;
    r->text[n + 2] = '\n';
    r->len += n + 3;
    r->depth++;
    Console_Print("exec: %s", path);
}

/* ---- wait ------------------------------------------------------------------ */

static void cmd_wait(int argc, const char *argv[]) {
    long n = 1;
    int polls = 0;

    if (s_current == NULL) {
        Console_Print("wait: only inside a script (exec, --exec, --exec-at, --exec-file)");
        return;
    }
    if (argc >= 3) {
        if (!strcmp(argv[2], "polls") || !strcmp(argv[2], "poll")) {
            polls = 1;
        } else if (strcmp(argv[2], "ticks") && strcmp(argv[2], "tick")) {
            char msg[SCRIPT_LINE_MAX + 32];
            snprintf(msg, sizeof msg, "wait %s: ticks or polls", argv[2]);
            run_fail(s_current, msg); /* a wait that does not wait would run the rest early */
            return;
        }
    }
    if (argc >= 2) {
        char *end = NULL;
        n = strtol(argv[1], &end, 10);
        if (end == argv[1] || *end != '\0' || n < 1 || n > CONSOLE_SCRIPT_MAX_WAIT) {
            char msg[SCRIPT_LINE_MAX + 64];
            snprintf(msg, sizeof msg, "wait %s: a whole number of ticks or polls, 1 to %d", argv[1],
                     CONSOLE_SCRIPT_MAX_WAIT);
            run_fail(s_current, msg);
            return;
        }
    }
    s_current->wait = n;
    s_current->wait_polls = polls;
}

/* ---- waitfor --------------------------------------------------------------- */

/* The rest of the line is the condition, so a page name may have spaces in it. A
   condition that already holds lets the run go on at once. */
static void cmd_waitfor(int argc, const char *argv[]) {
    char cond[SCRIPT_LINE_MAX];
    size_t at = 0;
    int i;

    if (s_current == NULL) {
        Console_Print("waitfor: only inside a script (exec, --exec, --exec-at, --exec-file)");
        return;
    }
    if (argc < 2) {
        Console_Print("Usage: waitfor <condition>");
        return;
    }
    cond[0] = '\0';
    for (i = 1; i < argc; i++) {
        size_t l = strlen(argv[i]);
        if (at + l + 2 > sizeof cond)
            break; /* cannot happen: the line it came from fit */
        if (at)
            cond[at++] = ' ';
        memcpy(cond + at, argv[i], l);
        at += l;
        cond[at] = '\0';
    }
    memcpy(s_current->cond, cond, at + 1);
    s_current->cond_since = s_clock != NULL ? s_clock() : 0;
    /* run_check frees a run whose condition the engine does not know; the drain loop
       then stops on `used`. */
    (void)run_check(s_current);
}

/* ---- runonly --------------------------------------------------------------- */

/* The rest of the line as a run of its own whose settings last for the run, as
   autoexec.cfg's do. A recording stores autoexec's commands this way, so a replay
   keeps them out of lba2.cfg too. */
static void cmd_runonly(int argc, const char *argv[]) {
    char line[SCRIPT_LINE_MAX];
    size_t at = 0;
    int i;

    if (argc < 2) {
        Console_Print("Usage: runonly <command>");
        return;
    }
    line[0] = '\0';
    for (i = 1; i < argc; i++) {
        size_t l = strlen(argv[i]);
        if (at + l + 2 > sizeof line) {
            Console_Print("runonly: the command is %d characters or longer", SCRIPT_LINE_MAX);
            return;
        }
        if (at)
            line[at++] = ' ';
        memcpy(line + at, argv[i], l);
        at += l;
        line[at] = '\0';
    }
    Console_ScriptRunText(line, "runonly", CONSOLE_SCRIPT_OVERLAY | CONSOLE_SCRIPT_NO_INLINE_COMMENTS);
}

void Console_ScriptRegister(void) {
    Console_RegisterCommandEx("runonly", cmd_runonly, "Run a command whose settings last for this run only",
                              "runonly <command>",
                              "The command runs as autoexec.cfg's do: a setting it changes applies now, and "
                              "lba2.cfg keeps what it held. Changing the setting again later saves it as usual.");
    Console_RegisterCommandEx("exec", cmd_exec, "Run a file of console commands",
                              "exec <file>",
                              "Reads <file> from the user folder (.cfg is added when the name has no "
                              "extension): one command per line or separated by ;, // starts a "
                              "comment. Inside a script its lines run before the rest. autoexec.cfg "
                              "there runs at startup.");
    Console_RegisterCommandEx("wait", cmd_wait, "Pause a script for game ticks or keyboard polls",
                              "wait [n] [ticks|polls]",
                              "Only inside a script. The rest of the script runs n game ticks later (1 "
                              "if no number). Ticks stand still while a menu or a dialogue is open; "
                              "polls do not, so `wait 4 polls` lets a script step through a menu.");
    Console_RegisterCommandEx("waitfor", cmd_waitfor, "Pause a script until something is on screen",
                              "waitfor <condition>",
                              "Only inside a script. Conditions: menu [page], cursor <row>, title, "
                              "gamemenu, play. A script that waits too long stops, and a run from the "
                              "command line fails.");
}
