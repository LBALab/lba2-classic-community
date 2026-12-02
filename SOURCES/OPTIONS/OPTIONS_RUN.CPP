// The new menu inside lba2cc: its loop, run from today's menu (OPTIONS_RUN.H). Each frame takes
// the input, lets the menu update and draw itself into Log, and presents, as the prototype's
// own main loop does; the menu neither waits for a key nor presents a frame itself.
#include "OPTIONS_RUN.H"

#include "OPTIONS.H"
#include "OPTIONS_INTERNAL.H"
#include "OPTIONS_PIECES.H"

#include "../INPUT.H"

#include <SVGA/DIRTYBOX.H>
#include <SVGA/SCREEN.H>
#include <SYSTEM/FASTCPY.H> /* FastCopy, behind CopyScreen */

S32 MenuSystemChoice = MENU_SYSTEM_ORIGINAL;

static void Present() {
    BoxStaticAdd(0, 0, (S32)ModeDesiredX - 1, (S32)ModeDesiredY - 1);
    BoxUpdate();
}

// Until the player leaves the page (Esc at the bottom of the stack plays: Game_Play), or an
// armed `ui` capture has taken its frame.
static void RunOn(int page) {
    Menu_Init();
    g_menuDepth = 0;
    Menu_Push(page);
    GamePieces_InitPlasma();
    Options_HostReset();
    for (;;) {
        Options_HostFrame();
        Menu_Update();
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
