#include "C_EXTERN.H"

#include <GPU/RENDER_GL.H> /* GpuScene: the HUD quad gates below */
#include <GPU/GPURENDERER.H>
#include <SYSTEM/HQFILE.H> /* HQR_Get: sprite banks behind TryGpuIncrustSprite */

#include "UI_FRAME.H" /* the found box's frame, and UI_CANVAS.H */

/*══════════════════════════════════════════════════════════════════════════*
     █    ██▄ █ █▀▀▀▀ █▀▀▀█ █   █ ██▀▀▀ ▀▀█▀▀       █▀▀▀▄  █    ██▀▀▀ █▀▀▀█
     ██   ██▀██ ██    ██▀█▀ ██  █ ▀▀▀▀█   ██        ██  █  ██   ▀▀▀▀█ ██▀▀▀
     ▀▀   ▀▀  ▀ ▀▀▀▀▀ ▀▀  ▀ ▀▀▀▀▀ ▀▀▀▀▀   ▀▀  ▀▀▀▀▀ ▀▀▀▀   ▀▀   ▀▀▀▀▀ ▀▀
 *══════════════════════════════════════════════════════════════════════════*/
/*──────────────────────────────────────────────────────────────────────────*/

S32 InitIncrustDisp(S16 type,
                    S16 num,
                    S32 x, S32 y,
                    S16 info,
                    S16 move,
                    S32 timeout) {
    T_INCRUST_DISP *ptrdisp;
    S32 n;

    // Liés aux objets de l'inventaire changeant d'état
    if ((type & 0xFF) == INCRUST_INVENTORY) {
        num = TabInv[num].TabObj3D[TabInv[num].IdObj3D];
    }

    ptrdisp = ListIncrustDisp;

    for (n = 0; n < MAX_INCRUST_DISP; n++, ptrdisp++) {
        if (ptrdisp->Num == -1                                                 /* slot libre */
                            OR(ptrdisp->Num == num AND ptrdisp->Type == type)) // same object
        {
            if (ptrdisp->Num == -1 OR ptrdisp->Type != type) {
                ptrdisp->X = (S16)x;
                ptrdisp->Y = (S16)y;
            }

            if ((type & 0xff) == INCRUST_CMPT) {
                // ATTENTION: Grosse Magouille: les compteurs sont tjs affichés
                // en y=20, ceci permet d'utiliser le Y pour memoriser la
                // valeur courante du compteur (cf FlagAnimWhoSpeak)
                ptrdisp->Y = num;
            }

            ptrdisp->Type = type;
            ptrdisp->Info = info;

            ptrdisp->Move = move;

            ptrdisp->TimerEnd = TimerRefHR + 1000 * timeout;

            ptrdisp->Num = num;
            PosObjIncrust(ptrdisp, n);

            return n;
        }
    }

    return -1;
}

/*──────────────────────────────────────────────────────────────────────────*/

void PosObjIncrust(T_INCRUST_DISP *ptrdisp, S32 num) {
    // au cas ou on ait plusieurs objets 3D tournant en même temps !
    S32 x = 10;
    S32 n;
    S32 type;
    T_INCRUST_DISP *listdisp = ListIncrustDisp;

    type = (ptrdisp->Type & 0xFF);

    if (type == INCRUST_INVENTORY OR type == INCRUST_OBJ) {
        for (n = 0; n < MAX_INCRUST_DISP; n++, listdisp++) {
            if (n != num AND listdisp->Num != -1) {
                type = (listdisp->Type & 0xFF);

                if (type == INCRUST_INVENTORY OR type == INCRUST_OBJ) {
                    x += 70;
                }
            }
        }

        ptrdisp->Y = 10;
        ptrdisp->X = (S16)x;
    }
}

/*──────────────────────────────────────────────────────────────────────────*/

void ChangeIncrustPos(S32 xp0, S32 yp0, S32 xp1, S32 yp1) {
    T_INCRUST_DISP *ptrdisp;
    S32 n;
    S32 dx, dy;

    dx = xp1 - xp0;
    dy = yp1 - yp0;

    ptrdisp = ListIncrustDisp;

    for (n = 0; n < MAX_INCRUST_DISP; n++, ptrdisp++) {
        if (ptrdisp->Type == INCRUST_NUM) {
            ptrdisp->X += dx;
            ptrdisp->Y += dy;
        }
    }
}

/*──────────────────────────────────────────────────────────────────────────*/

void ClearIncrusts(S32 type) {
    T_INCRUST_DISP *ptrdisp;
    S32 n;

    ptrdisp = ListIncrustDisp;

    for (n = 0; n < MAX_INCRUST_DISP; n++, ptrdisp++) {
        if (ptrdisp->Type == type) {
            ptrdisp->Num = -1; // libère slot
        }
    }
}

/*──────────────────────────────────────────────────────────────────────────*/

// GpuScene HUD hooks (phase 3). A HUD overlay draws over the finished scene
// whatever the terrain depth says, so the quad carries ZO 0: exterior
// GEQUAL passes at the nearest depth and the sprite batch never writes
// depth; interior takes no test. Both hooks decline under a pinned modal
// overlay rect (present would surface the Log punch as black), for the flag
// being off, or with no backend — the caller then stays on Font /
// PtrAffGraph unchanged.
S32 TryGpuIncrustText(S32 x, S32 y, const char *str) {
    if (!GpuScene || !GpuRenderer_IsActive()) {
        return 0;
    }
    return GpuRenderer_DrawHudText(x, y, str);
}

S32 TryGpuIncrustSprite(S32 xp, S32 yp, S32 sprite) {
    const void *bank;
    S32 rawFormat;

    if (!GpuScene || !GpuRenderer_IsActive() ||
        GpuRenderer_IsOverlayOpaque()) {
        return 0;
    }
    if (sprite >= 100) { /* PtrAffGraph: goodies bank, AffGraph RLE */
        bank = HQR_Get(HQRPtrSprite, sprite);
        rawFormat = 0;
    } else {
        bank = HQR_Get(HQRPtrSpriteRaw, sprite);
        rawFormat = 1;
    }
    if (bank == NULL) {
        return 0;
    }
    if (rawFormat && ScaleFactorSprite != DEF_SCALE_FACTOR) {
        return GpuRenderer_DrawScaleSprite(xp, yp, ScaleFactorSprite,
                                           ScaleFactorSprite, 0, bank);
    }
    return GpuRenderer_DrawSprite(0, xp, yp, 0, bank, rawFormat);
}

/*──────────────────────────────────────────────────────────────────────────*/
/* With UiScale what play shows is laid out in the canvas's pixels and painted
   over the scene (PlayInk), but for the turning object, which is a body in Log.
   What has a place of its own (10, 20...) has it on the canvas; what is over
   somebody's head is brought there from the screen. */

extern char DefSysText[4][MULTI_TEXT_MAX]; // OBJECT.CPP

/* The scene's part of the screen as the clip while it lives, in the canvas. */
struct HudClip {
    const CanvasClip all;
    HudClip() {
        S32 x0 = ClipWindowXMin, y0 = ClipWindowYMin, x1 = ClipWindowXMax + 1, y1 = ClipWindowYMax + 1;
        Canvas_FromScreen(&x0, &y0);
        Canvas_FromScreen(&x1, &y1);
        ClipXMin = x0 < 0 ? 0 : x0;
        ClipYMin = y0 < 0 ? 0 : y0;
        ClipXMax = x1 > ClipXMax ? ClipXMax : x1 - 1;
        ClipYMax = y1 > ClipYMax ? ClipYMax : y1 - 1;
    }
};

static S32 HudRow(S32 y) {
    S32 x = 0;
    Canvas_FromScreen(&x, &y);
    return y;
}

/* shadow: under it, as a speaker's words have it; -1 none */
void DrawHudText(S32 x, S32 y, const char *str, S32 colour, S32 shadow) {
    const PlayInk play;
    const HudClip clip;

    for (Ink ink(x, y, x + SizeFont((char *)str), y + 48, true); ink.Pass();) {
        if (shadow >= 0) {
            ColorFont(shadow);
            Font(x + 2, y + 4, str);
        }
        ColorFont(colour);
        Font(x, y, str);
    }
}

/* graph: one of SPRITES.HQR whatever its number, as AffGraph takes them; else as
   PtrAffGraph has it, one below 100 is of SPRIRAW.HQR. */
static void HudSpriteInk(S32 x, S32 y, S32 sprite, bool graph = false) {
    const void *bank = graph OR sprite >= 100 ? HQR_Get(HQRPtrSprite, sprite) : HQR_Get(HQRPtrSpriteRaw, sprite);
    S32 x0, y0, x1, y1;

    if (!bank)
        return;
    GetBoxGraph(0, &x0, &y0, &x1, &y1, bank);
    ScaleFactorSprite = DEF_SCALE_FACTOR;
    for (Ink ink(x + x0, y + y0, x + x1, y + y1, true); ink.Pass();) {
        if (graph)
            AffGraph(0, x, y, bank);
        else
            PtrAffGraph(x, y, sprite);
    }
}

void DrawHudSprite(S32 x, S32 y, S32 sprite) {
    const PlayInk play;
    const HudClip clip;
    HudSpriteInk(x, y, sprite);
}

void DrawHudGraph(S32 x, S32 y, S32 sprite) {
    const PlayInk play;
    const HudClip clip;
    HudSpriteInk(x, y, sprite, true);
}

/* The box of an object that turns, x0 to y1 in the canvas: shaded or black. */
void DrawHudObject(S32 x0, S32 y0, S32 x1, S32 y1, S32 shade, S16 *ptr3do, S32 beta, S32 lfactor, S32 zoom) {
    S32 bx0 = x0, by0 = y0, bx1 = x1, by1 = y1;
    {
        const HudClip clip;
        // A dialogue's window is not the scene's while it is open.
        bx0 = x0 < ClipXMin ? ClipXMin : x0, by0 = y0 < ClipYMin ? ClipYMin : y0;
        bx1 = x1 > ClipXMax ? ClipXMax : x1, by1 = y1 > ClipYMax ? ClipYMax : y1;
        if (bx0 > bx1 OR by0 > by1)
            return;
        Canvas_Sink(bx0, by0, bx1, by1); // it covers a counter drawn before it
        UiFrame_KeepCorners(x0, y0, x1, y1);
        if (shade >= 0)
            UiFrame_Shade(x0, y0, x1, y1, shade);
        else
            Canvas_Box(x0, y0, x1, y1, 0);
        {
            const CanvasClip whole;
            float scale, left, top;

            ClipXMin = x0 > whole.x0 ? x0 : whole.x0;
            ClipYMin = y0 > whole.y0 ? y0 : whole.y0;
            ClipXMax = x1 < whole.x1 ? x1 : whole.x1;
            ClipYMax = y1 < whole.y1 ? y1 : whole.y1;
            Canvas_Fit(&scale, &left, &top);
            const ScreenClip onScreen;
            DrawObjInventory((Canvas_X(x0) + Canvas_X(x1 + 1)) >> 1, (Canvas_Y(y0) + Canvas_Y(y1 + 1)) >> 1,
                             ptr3do, beta, (S32)((float)lfactor * scale + 0.5f), zoom);
        }
        UiFrame_PutCorners(x0, y0, x1, y1);

        const PlayInk play;
        for (Ink ink(x0, y0, x1, y1, true); ink.Pass();)
            DrawCadre(x0, y0, x1, y1, ALL_ANGLES);
    }
    UiRoom_ToScreen(&bx0, &by0, &bx1, &by1);
    BoxMovingAdd(bx0, by0, bx1, by1);
}

/* What a counter (INCRUST_CMPT) shows now: Y keeps it while somebody speaks. */
S32 IncrustCount(T_INCRUST_DISP *ptrdisp) {
    // pas de gestion pendant un message
    if (!FlagAnimWhoSpeak) {
        const S32 cmpt = ptrdisp->TimerEnd - TimerRefHR;
        const S32 c = BoundRegleTrois(ptrdisp->Info, ptrdisp->Num, 1000 * 2, cmpt - 1000);
        ptrdisp->Y = (S16)c;
        return c;
    }
    return ptrdisp->Y;
}

/* One of the scene's incrusts, scaled. num: whom a text is over. */
S32 DrawIncrustScaled(T_INCRUST_DISP *ptrdisp, S32 num) {
    char string[256];
    S32 x = ptrdisp->X, y = ptrdisp->Y;
    const S32 top = ptrdisp->Type & INCRUST_YCLIP ? HudRow(ClipWindowYMin) : 0;

    if (!Canvas_ScalesUi())
        return FALSE;

    switch (ptrdisp->Type & 0xFF) {
    case INCRUST_NUM:
        Canvas_FromScreen(&x, &y);
        strcpy(string, Itoa(ptrdisp->Num));
        DrawHudText(x - SizeFont(string) / 2, y - 24 + top, string, ptrdisp->Info, -1);
        return TRUE;

    case INCRUST_TEXT:
        if (!FlagDisplayText) {
            DrawBulle(num);
            return TRUE;
        }
        Canvas_FromScreen(&x, &y);
        GetMultiText(ptrdisp->Num, string);
        y -= 24;
        if (y < HudRow(ClipWindowYMin))
            y = HudRow(ClipWindowYMin);
        DrawHudText(x - (SizeFont(string) + 1) / 2, y, string, ((ptrdisp->Info & 0xFF00) >> 8) * 16 + 14, 0);
        return TRUE;

    case INCRUST_SYS_TEXT: // placed 40 above the bottom of the scene
        DrawHudText(x, HudRow(y + 40 + 1) - 1 - 40, DefSysText[ptrdisp->Num], ptrdisp->Info, BLACK);
        return TRUE;

    case INCRUST_SPRITE: {
        const S16 *zv = ptrdisp->Num >= 100 ? PtrZvExtra : PtrZvExtraRaw;
        DrawHudSprite(x + zv[ptrdisp->Num * 8 + 0], y + zv[ptrdisp->Num * 8 + 1] + top, ptrdisp->Num);
        return TRUE;
    }

    case INCRUST_CMPT:
        strcpy(string, Itoa(IncrustCount(ptrdisp)));
        DrawHudText(x, 20 - 24 + top, string, 155, -1);
        return TRUE;

    case INCRUST_INVENTORY:
    case INCRUST_OBJ:
        // Anim les textures si elles ne le sont pas dans la boucle
        if (!AnimateTexture)
            DoTextureAnimation();
        SaveCamera();
        SetLightVector(OBJ_ALPHA_LIGHT, OBJ_BETA_LIGHT, 0);
        DrawHudObject(x, y + top, x + 59, y + top + 59, -1, (S16 *)GivePtrObjFix(ptrdisp->Num),
                      TimerRefHR * 80 / 20, 200, 16000); // environ 1 tr/s (4096/50 = 81)
        PtrInit3DView();
        if (CubeMode == CUBE_INTERIEUR)
            CameraCenter(0);
        RestoreCamera();
        SetLightVector(AlphaLight, BetaLight, 0);
        return TRUE;
    }
    return FALSE;
}

/*──────────────────────────────────────────────────────────────────────────*/

S32 LastNumBulle = -1;
S32 SpriteBulle = SPRITE_BULLE_RIGHT;

#define DX_BULLE 45 // Valeur saisie dans Volgraf

void DrawBulle(S32 numobj, S32 window) {
    PtrProjectPoint(ListObjet[numobj].Obj.X,
                    ListObjet[numobj].Obj.Y + ListObjet[numobj].YMax,
                    ListObjet[numobj].Obj.Z);

    if (LastNumBulle != numobj) {
        SpriteBulle ^= 1;
        LastNumBulle = numobj;
    }

    if (Canvas_ScalesUi()) {
        S32 x = Xp, y = Yp;
        Canvas_FromScreen(&x, &y);
        x += SpriteBulle == SPRITE_BULLE_LEFT ? 10 : -10 - DX_BULLE;
        y -= 20;
        {
            const PlayInk play;
            const HudClip clip;
            if (window >= 0 AND ClipYMax >= HudRow(window))
                ClipYMax = HudRow(window) - 1;
            HudSpriteInk(x, y, SpriteBulle);
        }
        if (window >= 0) { // the scene is not drawn there while it is open
            const HudClip clip;
            if (ClipYMin < HudRow(window))
                ClipYMin = HudRow(window);
            HudSpriteInk(x, y, SpriteBulle);
        }
        return;
    }

    if (SpriteBulle == SPRITE_BULLE_LEFT)
        SpriteX = Xp + 10;
    else
        SpriteX = Xp - 10 - DX_BULLE;

    SpriteY = Yp - 20;

    if (!TryGpuIncrustSprite(SpriteX, SpriteY, SpriteBulle)) {
        PtrAffGraph(SpriteX, SpriteY, SpriteBulle);
    }
    SetClip(ScreenXMin, ScreenYMin, ScreenXMax, ScreenYMax);

    if (ClipXMin <= ClipXMax
                        AND ClipYMin <= ClipYMax) {
        if (FlagDisplayText)
            BoxStaticAdd(ClipXMin, ClipYMin, ClipXMax, ClipYMax);
        else
            BoxMovingAdd(ClipXMin, ClipYMin, ClipXMax, ClipYMax);
    }

    UnsetClip();
}

/*──────────────────────────────────────────────────────────────────────────*/
