/* Host test: the menu loop's four guards (SOURCES/OPTIONS/OPTIONS_MENU.CPP), each forced once.
 *
 * Each is an assert, gone from a release build, with a guard behind it that says a problem in
 * the trace and carries on safely. No page the menu has can reach them, so a test makes the bad
 * page itself:
 *
 *   1. a row of a kind past RowType: a plain kind, and a kind set past RowType is not stored;
 *   2. a page of more rows than PAGE_ROWS_MAX: the rows past it are not shown, and the caller's
 *      buffer of PAGE_ROWS_MAX is not written past;
 *   3. a page opened eight pages deep: it is not opened, and the stack stays as it was;
 *   4. a page with no row the cursor can be on, empty or all group heads: no cursor row.
 *
 * Built with NDEBUG whatever the build type (CMakeLists.txt), so the asserts are gone as in a
 * release build. The rest of the menu is stubs (menu_guards_stubs.cpp).
 */
#include "OPTIONS.H"
#include "OPTIONS_INTERNAL.H"
#include "OPTIONS_PARTS.H"

#include <cstdarg>
#include <cstdio>
#include <cstring>

#ifndef NDEBUG
#error "the guards run only where the asserts are gone: build with NDEBUG"
#endif

Page g_menuPages[P_COUNT];

static char g_lastTrace[512];
static int g_problems;
void Menu_Trace(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(g_lastTrace, sizeof g_lastTrace, fmt, ap);
    va_end(ap);
    if (!strncmp(g_lastTrace, "problem ", 8))
        g_problems++;
}

static int g_failures;
static void check(bool ok, const char *what) {
    if (!ok) {
        printf("FAIL: %s (last trace: %s)\n", what, g_lastTrace);
        g_failures++;
    }
}
// One problem said since the count was taken, naming what it was about.
static void saidProblem(int before, const char *about) {
    check(g_problems == before + 1 && strstr(g_lastTrace, about) != NULL, about);
}

static Page MakePage(const char *name, const Row *rows, int count) {
    Page p = {};
    p.name.s = name;
    p.rows = rows;
    p.count = count;
    return p;
}

static void RowOfNoKind() {
    Row r = {};
    r.type = (RowType)R_COUNT;
    int before = g_problems;
    const RowKind &k = Menu_KindOf(r);
    check(k.enter == NULL && k.keys == NULL && k.value == NULL, "a row past RowType is a plain row");
    saidProblem(before, "a row of kind");
    before = g_problems;
    Menu_KindOf(r);
    check(g_problems == before, "a row of no kind read again says nothing more");

    static const RowKind kOther = {};
    before = g_problems;
    Menu_SetRowKind((RowType)(R_COUNT + 3), &kOther);
    saidProblem(before, "a kind set for row kind");
}

static void TooManyRows() {
    enum { OVER = PAGE_ROWS_MAX + 5 };
    static Row rows[OVER];
    for (int i = 0; i < OVER; i++)
        rows[i].type = R_ACTION;
    g_menuPages[P_MORE] = MakePage("long", rows, OVER);
    struct {
        int shown[PAGE_ROWS_MAX];
        int canary;
    } out;
    out.canary = 0x5a5a5a5a;
    const int before = g_problems;
    const int n = Menu_ShownRows(P_MORE, out.shown);
    check(n == PAGE_ROWS_MAX, "a page past PAGE_ROWS_MAX shows PAGE_ROWS_MAX rows");
    check(out.canary == 0x5a5a5a5a, "the shown rows stay inside PAGE_ROWS_MAX");
    saidProblem(before, "shows more than");
    const int again = g_problems;
    Menu_ShownRows(P_MORE, out.shown);
    check(g_problems == again, "the long page read again says nothing more");
}

static void StackFull() {
    static Row rows[1];
    rows[0].type = R_ACTION;
    g_menuPages[P_SOUND] = MakePage("sound", rows, 1);
    g_menuDepth = 8;
    for (int i = 0; i < 8; i++) {
        g_menuStack[i].page = P_SOUND;
        g_menuStack[i].row = 0;
    }
    g_menuPages[P_LANG] = MakePage("ninth", rows, 1);
    const int before = g_problems;
    Menu_Push(P_LANG);
    check(g_menuDepth == 8, "a page past the stack's eight leaves the depth at eight");
    check(g_menuStack[7].page == P_SOUND, "a page past the stack's eight leaves the top as it was");
    saidProblem(before, "not opened");
    g_menuDepth = 0;
}

static void NoCursorRow() {
    g_menuPages[P_DISPLAY] = MakePage("empty", NULL, 0);
    g_menuDepth = 1;
    g_menuStack[0].page = P_DISPLAY;
    g_menuStack[0].row = 3;
    int before = g_problems;
    check(Menu_CursorRow() == NULL, "an empty page has no cursor row");
    saidProblem(before, "has no row the cursor can be on");
    before = g_problems;
    Menu_CursorRow();
    check(g_problems == before, "the empty page read again says nothing more");

    static Row heads[2];
    heads[0].type = heads[1].type = R_HEADING;
    g_menuPages[P_CONTROLS] = MakePage("heads", heads, 2);
    g_menuStack[0].page = P_CONTROLS;
    g_menuStack[0].row = 0;
    before = g_problems;
    check(Menu_CursorRow() == NULL, "a page of group heads has no cursor row");
    saidProblem(before, "has no row the cursor can be on");
    g_menuDepth = 0;
}

int main(void) {
    RowOfNoKind();
    TooManyRows();
    StackFull();
    NoCursorRow();
    if (g_failures) {
        printf("%d failure(s)\n", g_failures);
        return 1;
    }
    printf("PASS: the menu loop's four guards hold in a release build\n");
    return 0;
}
