// The new menu inside lba2cc: its loop, run from today's menu (OPTIONS_RUN.H). Each frame takes
// the input, lets the menu update and draw itself into Log, and presents, as the prototype's
// own main loop does; the menu neither waits for a key nor presents a frame itself.
#include "OPTIONS_RUN.H"

#include "OPTIONS_ANSWER.H"

#include "OPTIONS.H"
#include "OPTIONS_INTERNAL.H"
#include "OPTIONS_PIECES.H"
#include "OPTIONS_TRACE.H"

#include "../INPUT.H"

#include <SVGA/DIRTYBOX.H>
#include <SVGA/SCREEN.H>
#include <SYSTEM/FASTCPY.H> /* FastCopy, behind CopyScreen */

#include <stdio.h>
#include <string.h>

static void Present() {
    BoxStaticAdd(0, 0, (S32)ModeDesiredX - 1, (S32)ModeDesiredY - 1);
    BoxUpdate();
}

// The voice's text, traced when it changes ("menu: say ..."), so a fixture can read what the
// help says on each row. Each opening of the page traces its first text again.
static char s_traced[sizeof g_menuVoice.text];
static void TraceVoice() {
    char *last = s_traced;
    if (strcmp(last, g_menuVoice.text) == 0)
        return;
    snprintf(last, sizeof s_traced, "%s", g_menuVoice.text);
    Menu_Trace("say %s", last);
}

// Until the player leaves the page (Esc at the bottom of the stack plays: Game_Play), or an
// armed `ui` capture has taken its frame.
static void RunOn(int page) {
    Menu_OpenAlone(page);
    s_traced[0] = 0;
    GamePieces_InitPlasma();
    Options_HostReset();
    for (;;) {
        Options_HostFrame();
        Menu_Update();
        TraceVoice();
        if (Menu_Closed())
            break;
        Menu_Draw();
        Present();
        if (Options_TakeCapture())
            break;
    }
}

void Options_Run(void) { RunOn(P_MORE); }

void Options_RunMore(void) {
    RunOn(P_MORE);
    CopyScreen(Screen, Log);
    BoxStaticAdd(0, 0, (S32)ModeDesiredX - 1, (S32)ModeDesiredY - 1);
    WaitNoInput();
}
