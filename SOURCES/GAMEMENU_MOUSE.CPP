#include "GAMEMENU_MOUSE.H"

#include "C_EXTERN.H"
#include "UI_CANVAS.H"
#include "UI_LAYOUT.H" /* UI_CENTER_X, UI_VCENTER_OFS */

#include <SYSTEM/MOUSE.H>
#include <SYSTEM/WINDOW.H>
#include <SVGA/SCREEN.H> /* ModeDesiredX/Y for the centred + floated hit-test */

extern U16 GameMainMenu[];

#define GM_HAUTEUR_STANDARD 50
#define GM_MENU_SPACE 6
// Menu centre X. Must track DrawGameMenu's draw (DrawOneChoice at the same
// anchor); was hardcoded 320, so mouse clicks missed the menu at any width
// != 640. UI_CENTER_X is that anchor named once in UI_LAYOUT.H, so the hit
// test cannot drift from the draw again.
#define GM_MENU_XMID UI_CENTER_X
#define GM_MENU_HALF_WIDTH 275

static int s_menuMouseRefCount = 0;
static S32 s_pressRow = -1;
static S32 s_prevClick = 0;
static bool s_prevAppActive = true;

void GameMenuMouseResetPress(void) {
    s_pressRow = -1;
    s_prevClick = 0;
}

void MenuMouseApplyCursorSprite(void) {
    /* No-op: menus use the default BinGphMouse arrow set by InitMouse(). */
}

/* Menus are counted whether or not the mouse is on: the console can switch it with a menu
   open, and a menu counted in but not out would leave the pointer over the game. */
void MenuMouseAcquire(void) {
    s_menuMouseRefCount++;
    if (FlagMenuMouse && s_menuMouseRefCount == 1) {
        ShowMouseAfterFirstMotion();
    }
}

static void HideMenuMouse(void) {
    GameMenuMouseResetPress();
    ShowMouse(false);
    InitMouse();
}

void MenuMouseRelease(void) {
    if (s_menuMouseRefCount > 0)
        s_menuMouseRefCount--;
    if (FlagMenuMouse && s_menuMouseRefCount == 0)
        HideMenuMouse();
}

void MenuMouse_Changed(S32 on) {
    if (s_menuMouseRefCount == 0)
        return;
    if (on) {
        /* No menu read the wheel or the motion while the mouse was off: what it did then
           must not land on the row under the cursor now. */
        ConsumeMouseWheelY();
        MouseConsumeMotionFlag();
        GameMenuMouseResetPress();
        ShowMouseAfterFirstMotion();
    } else {
        HideMenuMouse();
    }
}

S32 MenuMouse_GetRefCount(void) {
    return s_menuMouseRefCount;
}

void GameMenuMousePollFocus(void) {
    bool active = AppActive;

    if (s_prevAppActive && !active)
        GameMenuMouseResetPress();
    s_prevAppActive = active;
}

S32 GameMenuHitTestRow(const U16 *ptrmenu, U32 mx, U32 my, const U16 *gameMainMenuPtr) {
    S32 nb = ptrmenu[1];
    S32 ycenter = ptrmenu[2];
    S32 y;
    S32 n;
    // A question's choices, when they grow with the screen, are on the UI's canvas.
    const S32 scaled = GameMenu_Scaled(ptrmenu);
    const S32 xmid = scaled ? UiRoom_W() / 2 : GM_MENU_XMID;
    const S32 vofs = scaled ? UiCanvasOriginY(UiRoom_H()) : UI_VCENTER_OFS;
    S32 x0 = xmid - GM_MENU_HALF_WIDTH;
    S32 x1 = xmid + GM_MENU_HALF_WIDTH;
    S32 px = (S32)mx, py = (S32)my;

    if (scaled)
        Canvas_FromScreen(&px, &py);

    if (nb <= 0)
        return -1;

    // Y must track DrawGameMenu's UI_VCENTER_OFS float (both branches); no-op at 480.
    if (ycenter == 0)
        y = GM_HAUTEUR_STANDARD / 2 + 10 + vofs;
    else
        y = ycenter + vofs - (GM_HAUTEUR_STANDARD * nb + (nb - 1) * GM_MENU_SPACE) / 2;

    for (n = 0; n < nb; n++) {
        S32 num = ptrmenu[4 + n * 2 + 1];

#ifdef DEMO
        if (gameMainMenuPtr != NULL && ptrmenu == gameMainMenuPtr && (num == 72 || num == 73)) {
            y += GM_HAUTEUR_STANDARD + GM_MENU_SPACE;
            continue;
        }
#else
        (void)gameMainMenuPtr;
#endif

        {
            S32 y0 = y - GM_HAUTEUR_STANDARD / 2;
            S32 y1 = y + GM_HAUTEUR_STANDARD / 2;
            if (px >= x0 && px <= x1 && py >= y0 && py <= y1)
                return n;
        }
        y += GM_HAUTEUR_STANDARD + GM_MENU_SPACE;
    }
    return -1;
}

S32 GameMenuMouseProcessDoGameMenu(U16 *ptrmenu, S16 *selected, S32 *flag) {
    S32 row;
    S32 cur;
    S32 leftDown;
    S32 prevLeft;
    S32 leftDownEdge;
    S32 leftUpEdge;
    S32 rel;
    S32 mess;
    bool mouseMoved;

    if (!FlagMenuMouse || s_menuMouseRefCount <= 0)
        return -1;

    GameMenuMousePollFocus();
    mouseMoved = MouseConsumeMotionFlag();

    cur = Click;
    leftDown = (cur & 1) != 0;
    prevLeft = (s_prevClick & 1) != 0;
    leftDownEdge = leftDown && !prevLeft;
    leftUpEdge = !leftDown && prevLeft;
    s_prevClick = cur;

    row = GameMenuHitTestRow(ptrmenu, MouseX, MouseY, GameMainMenu);

    if (leftDownEdge) {
        if (row >= 0) {
            s_pressRow = row;
            if (*selected != row) {
                *selected = row;
                *flag = 1;
                ptrmenu[0] = *selected;
            }
        }
    }

    if (leftDown && s_pressRow >= 0) {
        if (*selected != s_pressRow) {
            *selected = s_pressRow;
            *flag = 1;
            ptrmenu[0] = *selected;
        }
    } else if (!leftDown && s_pressRow < 0) {
        /* Hover: only update selection when the mouse actually moved. */
        if (mouseMoved && row >= 0 && row != *selected) {
            *selected = row;
            *flag = 1;
            ptrmenu[0] = *selected;
        }
    }

    if (leftUpEdge && s_pressRow >= 0) {
        rel = GameMenuHitTestRow(ptrmenu, MouseX, MouseY, GameMainMenu);
        if (rel == s_pressRow) {
            mess = ptrmenu[4 + 1 + s_pressRow * 2];
            s_pressRow = -1;
            return mess;
        }
        s_pressRow = -1;
    }

    return -1;
}
