/*══════════════════════════════════════════════════════════════════════════*

    █▀▀▀▀ █▀▀▀█ █▄ ▄█ █▀▀▀█ █▀▀▀█ █▀▀▀█ ▀▀█▀▀ █▀▀▀▀ █▄ ▄█ █▀▀▀▀ ██▄ █ ▀▀█▀▀
    ██    ██  █ ██▀ █ ██▀▀▀ ██  █ ██▀█▀   ██  ██▀▀  ██▀ █ ██▀▀  ██▀██   ██
    ▀▀▀▀▀ ▀▀▀▀▀ ▀▀  ▀ ▀▀    ▀▀▀▀▀ ▀▀  ▀   ▀▀  ▀▀▀▀▀ ▀▀  ▀ ▀▀▀▀▀ ▀▀  ▀   ▀▀

 *══════════════════════════════════════════════════════════════════════════*/

#include "C_EXTERN.H"
#include <3D/CAMERA.H> /* IsoScale: thumbnails at the 1997 scale */

#include "INPUT.H"
#include "MENU_INPUT.H"
#include "UI_CANVAS.H"
#include "UI_FRAME.H"
#include "UI_LAYOUT.H" /* UiCanvasOriginY */
#include "WEAPON_WHEEL.H"
#include "JOYSTICK.H" /* JoystickGetRightStick */

#include <SVGA/SCREEN.H>
#include <SVGA/VIDEO.H>
#include <SYSTEM/KEYBOARD_KEYS.H>

#include <GPU/GPURENDERER.H> /* SetOverlayOpaqueRect + IsActive: modal present rule */
#include "EXTFUNC.H"         /* AffGrilleExt_BuildScreenPlate */

#include <stdint.h>
#include "AMBIANCE.H"
#include "BOOT_EXIT.H"

#define ULTRA -1L
#define ALWAYS ULTRA

T_MENU_COMP ListMenuComp[MAX_MENUS_COMP] = {
    {//*********** 0--> Normal,Sportif,Agressif,Discret
     ALWAYS,
     3, // Previous = CONQUE
     1, // Next     = PROTOPACK
     4,
     {C_NORMAL, C_SPORTIF, C_AGRESSIF, C_DISCRET}},

    {//*********** 1--> Protopack
     FLAG_PROTOPACK,
     0, // Previous = NORMAL,SPORTIF,AGRESSIF,DISCRET
     3, // Next     = CONQUE
     1, // 1 seul au debut du jeu
     {C_PROTOPACK, C_JETPACK, -1, -1}},

    {//*********** 2--> Double
     ALWAYS,
     -1, // Previous = Aucun
     -1, // Next	    = Aucun
     1,
     {C_DOUBLE, -1, -1, -1}},

    {//*********** 3--> Conque
     FLAG_CONQUE,
     1, // Previous = PROTOPACK
     0, // Next     = NORMAL,SPORTIF,AGRESSIF,DISCRET
     1,
     {C_CONQUE, -1, -1, -1}},

    {//*********** 4--> Scaphandre Interieur
     ALWAYS,
     -1, // Previous = Aucun
     -1, // Next     = Aucun
     2,
     {C_SCAPH_INT_NORM, C_SCAPH_INT_SPOR, -1, -1}},

    {//*********** 5--> Scaphandre Exterieur
     ALWAYS,
     -1, // Previous = Aucun
     -1, // Next     = Aucun
     2,
     {C_SCAPH_EXT_NORM, C_SCAPH_EXT_SPOR, -1, -1}},

    {//*********** 6--> Buggy
     ALWAYS,
     3, // Previous = Conque
     0, // Next     = NORMAL,SPORTIF,AGRESSIF,DISCRET
     1,
     {C_BUGGY, -1, -1, -1}},

    {//*********** 7--> Squelette
     ALWAYS,
     -1, // Previous = Aucun
     -1, // Next     = Aucun
     1,
     {C_SKELETON, -1, -1, -1}}};

#define COUL_LIFE_POINTS 74   // couleur de la barre des points de vie
#define COUL_MAGIC_POINTS 200 // couleur de la barre des points de magie

MOVE RealRot;
T_OBJ_3D InvObjTwinsen[MAX_COMPORTEMENTS];

S32 DebComportement = 110; // Espacement entre deux comportement
S32 ComportementMenu = 0;  // menu comportement en cours
S32 IndexComportement = 0;

/* Behaviour-modal frame. Original literals were 100, 100, 550, 290 — a
   450×190 box positioned (mostly) centred on the 640×480 authored canvas.
   Re-anchor X on the frame's middle so the modal stays centred at any render
   width (768, 1024, 1280, 1920…) rather than sticking to the top-left of
   the wider framebuffer. Box width is preserved so the 4-tile layout +
   info-bar geometry inside (which all derive from CTRL_X0..CTRL_X1)
   reflows automatically. CTRL_Y0/Y1 float via UiCanvasOriginY so the box also
   centres vertically on a taller framebuffer; the 190px height and the tile /
   info-bar geometry (all derived from CTRL_Y0..CTRL_Y1) follow. No-op at 480.
   With UiScale the frame is the canvas (UI_CANVAS.H), and so are its pixels. */
#define CTRL_BOX_W 450
#define CTRL_X0 ((UiRoom_W() - CTRL_BOX_W) / 2)
#define CTRL_X1 (CTRL_X0 + CTRL_BOX_W)
#define CTRL_Y0 (100 + UiCanvasOriginY(UiRoom_H()))
#define CTRL_Y1 (290 + UiCanvasOriginY(UiRoom_H()))

/*══════════════════════════════════════════════════════════════════════════*/

//		      Gestion des menus comportements

/*══════════════════════════════════════════════════════════════════════════*/

// Recupere le menu comportement precedent disponible
S32 GetPreviousMenuComp() {
    T_MENU_COMP *ptrmcomp = &ListMenuComp[ComportementMenu];

    S32 flag = FALSE;
    S32 n = -1;

    while (!flag AND n != ComportementMenu) {
        n = ptrmcomp->Previous;

        if (n == -1)
            return (ComportementMenu);

        ptrmcomp = &ListMenuComp[n];

        if (ptrmcomp->Enable == ALWAYS OR
#ifdef LBA_EDITOR
                                    ListVarGame[ptrmcomp->Enable]
                                        .Value)
            return (n);
#else
                                    ListVarGame[ptrmcomp->Enable])
            return (n);
#endif
    }

    return (ComportementMenu);
}

// Recupere le menu comportement suivant disponible
S32 GetNextMenuComp() {
    T_MENU_COMP *ptrmcomp = &ListMenuComp[ComportementMenu];

    S32 flag = FALSE;
    S32 n = -1;

    while (!flag AND n != ComportementMenu) {
        n = ptrmcomp->Next;

        if (n == -1)
            return (ComportementMenu);

        ptrmcomp = &ListMenuComp[n];

        if (ptrmcomp->Enable == ALWAYS OR
#ifdef LBA_EDITOR
                                    ListVarGame[ptrmcomp->Enable]
                                        .Value)
            return (n);
#else
                                    ListVarGame[ptrmcomp->Enable])
            return (n);
#endif
    }

    return (ComportementMenu);
}

/*══════════════════════════════════════════════════════════════════════════*/
void DrawObjComportement(S32 x0, S32 y0, S32 x1, S32 y1,
                         S32 y3d, S32 betaflag,
                         T_OBJ_3D *ptrobj3d) {
    S32 beta;

    SetIsoProjection((x1 + x0) / 2, (y1 + y0) / 2);

    SetClip(x0, y0, x1, y1);

    if (betaflag == -1) {
        beta = ptrobj3d->Beta + GetDeltaMove(&RealRot);
        beta &= 4095;
    } else {
        beta = betaflag;
    }

    ptrobj3d->X = 0;
    ptrobj3d->Y = y3d;
    ptrobj3d->Z = 0;
    ptrobj3d->Beta = beta;

    /* A menu thumbnail, not the room: drawn at the 1997 scale whatever the
       interior view's (ISOVIEW.H), which is put back for the scene. */
    S32 isoScale = IsoScale;
    SetIsoScale(ISO_SCALE_ONE);
    ObjectDisplay(ptrobj3d); //	Animated
    SetIsoScale(isoScale);
}

/*──────────────────────────────────────────────────────────────────────────*/
/* With UiScale the menu is drawn whole each time, as the new menu is: the scene
   behind it (Screen) shaded, the behaviours, the name and the hero's state. */
static void Comp_DrawOne(S32 num, S32 comportement) {
    const S32 x0 = CTRL_X0 + DebComportement + num * 110 - 1, y0 = CTRL_Y0 + 10 - 1;
    const S32 x1 = x0 + 99 + 1, y1 = y0 + 119 + 1;
    T_OBJ_3D *ptrobj3d = &InvObjTwinsen[comportement];

    UiFrame_KeepCorners(x0, y0, x1, y1);
    Canvas_Box(x0, y0, x1, y1, comportement == Comportement ? COUL_SELECT_MENU : 0);
    {
        const CanvasClip inside;
        const S32 isoScale = IsoScale;
        float scale, left, top;

        ClipXMin = x0 + 1, ClipYMin = y0 + 1, ClipXMax = x1 - 1, ClipYMax = y1 - 1;
        const ScreenClip onScreen;
        SetIsoProjection((ClipXMin + ClipXMax) / 2, (ClipYMin + ClipYMax) / 2);
        ptrobj3d->X = 0;
        ptrobj3d->Y = -600;
        ptrobj3d->Z = 0;
        /* the 1997 scale, as DrawObjComportement's, times the canvas's */
        Canvas_Fit(&scale, &left, &top);
        SetIsoScale((S32)((float)ISO_SCALE_ONE * scale + 0.5f));
        ObjectDisplay(ptrobj3d);
        SetIsoScale(isoScale);
    }
    UiFrame_PutCorners(x0, y0, x1, y1);
    UiFrame_Draw(x0, y0, x1, y1, false);
}

static void Comp_DrawName() {
    const S32 x0 = CTRL_X0 + 10, y0 = CTRL_Y0 + 139, x1 = CTRL_X1 - 10, y1 = y0 + 40;
    U32 type = ALL_ANGLES;

    if (GetNextMenuComp() != ComportementMenu)
        type |= ARROW_ID;
    if (GetPreviousMenuComp() != ComportementMenu)
        type |= ARROW_SG;

    UiFrame_KeepCorners(x0, y0, x1, y1);
    Canvas_Box(x0, y0, x1, y1, 0);
    UiFrame_PutCorners(x0, y0, x1, y1);

    GetMultiText(Comportement + START_TEXT_COMPORTEMENT, String);
    for (Ink ink(x0, y0, x1, y1); ink.Pass();) {
        DrawCadre(x0, y0, x1, y1, type);
        ColorFont(LBAWHITE);
        Font((CTRL_X1 + CTRL_X0 - SizeFont(String)) / 2, CTRL_Y0 + 140, String);
    }
}

static void Comp_DrawInfo(S32 x0, S32 y0) {
    S32 l, n, x, magic = x0 + 25;
    S32 lifepoint = ListObjet[NUM_PERSO].LifePoint;

    // blindage
    if (lifepoint > MAX_LIFE_POINTS)
        lifepoint = MAX_LIFE_POINTS;

    UiFrame_KeepCorners(x0, y0, x0 + 450, y0 + 80);
    Canvas_Box(x0, y0, x0 + 450, y0 + 80, 0);
    UiFrame_PutCorners(x0, y0, x0 + 450, y0 + 80);

    // the bars' corners are on the box's black: put back as every corner is
    UiFrame_KeepCorners(x0 + 25, y0 + 10, x0 + 325, y0 + 10 + 15);
    x = RegleTrois(x0 + 25, x0 + 325, MAX_LIFE_POINTS, lifepoint);
    Canvas_Box(x0 + 25, y0 + 10, x, y0 + 10 + 15, COUL_LIFE_POINTS);
    UiFrame_PutCorners(x0 + 25, y0 + 10, x0 + 325, y0 + 10 + 15);
    if (MagicLevel) {
        magic = RegleTrois(x0 + 25, x0 + 325, 40, MagicLevel * 10);
        UiFrame_KeepCorners(x0 + 25, y0 + 35, magic, y0 + 35 + 15);
        x = RegleTrois(x0 + 25, x0 + 325, 80, MagicPoint);
        Canvas_Box(x0 + 25, y0 + 35, x, y0 + 35 + 15, COUL_MAGIC_POINTS);
        UiFrame_PutCorners(x0 + 25, y0 + 35, magic, y0 + 35 + 15);
    }

    n = ListVarGame[FLAG_CLOVER];
    for (Ink ink(x0, y0, x0 + 450, y0 + 80); ink.Pass();) {
        ScaleFactorSprite = DEF_SCALE_FACTOR;

        PtrAffGraph(x0 + 9, y0 + 13, SPRITE_COEUR);
        DrawCadre(x0 + 25, y0 + 10, x0 + 325, y0 + 10 + 15, ALL_ANGLES);

        PtrAffGraph(x0 + 9, y0 + 36, SPRITE_MAGIE);
        if (MagicLevel)
            DrawCadre(x0 + 25, y0 + 35, magic, y0 + 35 + 15, ALL_ANGLES);

        PtrAffGraph(x0 + 340, y0 + 15, SPRITE_PIECE);
        ColorFont(155);
        Font(x0 + 370, y0 + 5, Itoa(Planet >= 2 ? NbZlitosPieces : NbGoldPieces));

        PtrAffGraph(x0 + 340, y0 + 55, SPRITE_CLE);
        ColorFont(155);
        Font(x0 + 370, y0 + 40, Itoa(NbLittleKeys));

        // full boxes, then empty ones
        for (l = 0; l < n OR l < NbCloverBox; l++)
            PtrAffGraph(RegleTrois(x0 + 25, x0 + 325, MAX_CLOVER_BOX, l), y0 + 58,
                        l < n ? SPRITE_FULL_CLOVER_BOX : SPRITE_CLOVER_BOX);

        DrawCadre(x0, y0, x0 + 450, y0 + 80, ALL_ANGLES);
    }
}

static void Comp_DrawAll() {
    const T_MENU_COMP *ptrmcomp = &ListMenuComp[ComportementMenu];
    S32 x0 = CTRL_X0, y0 = CTRL_Y0, x1 = CTRL_X1, y1 = CTRL_Y1 + 90;
    S32 n;

    UiRoom_ToScreen(&x0, &y0, &x1, &y1);
    Canvas_BeginFrame();
    CopyBlock(x0, y0, x1, y1, Screen, x0, y0, Log);
    {
        const CanvasClip clip;

        UiFrame_KeepCorners(CTRL_X0, CTRL_Y0, CTRL_X1, CTRL_Y1);
        UiFrame_Shade(CTRL_X0 + 1, CTRL_Y0 + 1, CTRL_X1 - 1, CTRL_Y1 - 1, 8);
        UiFrame_PutCorners(CTRL_X0, CTRL_Y0, CTRL_X1, CTRL_Y1);
        UiFrame_Draw(CTRL_X0, CTRL_Y0, CTRL_X1, CTRL_Y1, false);

        for (n = 0; n < ptrmcomp->NbComps; n++)
            Comp_DrawOne(n, ptrmcomp->Comps[n]);
        Comp_DrawName();
        Comp_DrawInfo(CTRL_X0, CTRL_Y1 + 10);
    }
    BoxStaticAdd(x0, y0, x1, y1);
    BoxUpdate();
}

/*──────────────────────────────────────────────────────────────────────────*/
void DrawComportement(S32 num, S32 comportement, S32 beta, S32 copyblock) {
    S32 x0, y0, x1, y1;

    x0 = CTRL_X0 + DebComportement + num * 110 - 1;
    y0 = CTRL_Y0 + 10 - 1;
    x1 = x0 + 99 + 1;
    y1 = y0 + 119 + 1;

    ObjectSetInterAnim(&InvObjTwinsen[comportement]);

    if (Canvas_ScalesUi()) {
        T_OBJ_3D *ptrobj3d = &InvObjTwinsen[comportement];
        if (beta == -1)
            beta = (ptrobj3d->Beta + GetDeltaMove(&RealRot)) & 4095;
        ptrobj3d->Beta = beta;
        if (copyblock)
            Comp_DrawAll();
        return;
    }

    if (!copyblock) /* init */
    {
        // cadre des comportements
        DrawCadre(x0, y0, x1, y1, ALL_ANGLES | BACKUP_ANGLES);

        // cadre texte
        DrawCadre(CTRL_X0 + 10, CTRL_Y0 + 139, CTRL_X1 - 10, CTRL_Y0 + 139 + 40,
                  ALL_ANGLES | BACKUP_ANGLES);
    }

    MemoClip();
    UnsetClip();

    if (comportement != Comportement) {
        DrawCadreBox(x0, y0, x1, y1, 0);
    } else {
        U32 arrows = 0;

        // cadre des comportements
        DrawCadreBox(x0, y0, x1, y1, COUL_SELECT_MENU);

        // cadre texte
        DrawCadreBox(CTRL_X0 + 10, CTRL_Y0 + 139, CTRL_X1 - 10, CTRL_Y0 + 139 + 40, 0);

        if (GetNextMenuComp() != ComportementMenu)
            arrows |= ARROW_ID;
        if (GetPreviousMenuComp() != ComportementMenu)
            arrows |= ARROW_SG;

        if (arrows) {
            DrawAngles(CTRL_X0 + 10, CTRL_Y0 + 139, CTRL_X1 - 10, CTRL_Y0 + 139 + 40,
                       arrows);
        }

        ColorFont(LBAWHITE);

        GetMultiText(comportement + START_TEXT_COMPORTEMENT, String);

        Font((CTRL_X1 + CTRL_X0 - SizeFont(String)) / 2, CTRL_Y0 + 140, String);
    }

    DrawObjComportement(x0 + 1, y0 + 1, x1 - 1, y1 - 1,
                        -600, beta,
                        &InvObjTwinsen[comportement]);

    if (copyblock) {
        BoxStaticAdd(x0, y0, x1, y1);
        BoxStaticAdd(CTRL_X0 + 10, CTRL_Y0 + 139, CTRL_X1 - 10, CTRL_Y0 + 139 + 40);
        BoxUpdate();
    }

    RestoreClip();
}

/*══════════════════════════════════════════════════════════════════════════*/
/*══════════════════════════════════════════════════════════════════════════*/

void DrawInfoMenu(S32 x0, S32 y0) {
    S32 x, x1;
    S32 l;
    S32 lifepoint;

    UnsetClip();

    BackupAngles(x0, y0, x0 + 450, y0 + 80);
    DrawCadre(x0, y0, x0 + 450, y0 + 80, 0);
    Box(x0 + 1, y0 + 1, x0 + 450 - 1, y0 + 80 - 1, 0);
    DrawAngles(x0, y0, x0 + 450, y0 + 80, ALL_ANGLES);
    RestoreAngles(x0, y0, x0 + 450, y0 + 80);

    // Life Points	(max 255)

    ScaleFactorSprite = DEF_SCALE_FACTOR;

    PtrAffGraph(x0 + 9, y0 + 13, SPRITE_COEUR);

    lifepoint = ListObjet[NUM_PERSO].LifePoint;

    // blindage
    if (lifepoint > MAX_LIFE_POINTS)
        lifepoint = MAX_LIFE_POINTS;

    x = RegleTrois(x0 + 25, x0 + 325, MAX_LIFE_POINTS, lifepoint);

    BackupAngles(x0 + 25, y0 + 10, x0 + 325, y0 + 10 + 15);
    Box(x0 + 25, y0 + 10, x, y0 + 10 + 15, COUL_LIFE_POINTS);
    Box(x, y0 + 10, x0 + 325, y0 + 10 + 15, 0);

    DrawCadre(x0 + 25, y0 + 10, x0 + 325, y0 + 10 + 15, ALL_ANGLES);
    RestoreAngles(x0 + 25, y0 + 10, x0 + 325, y0 + 10 + 15);

    // Magic level	(max 4)	MagicPoint (max 80)

    PtrAffGraph(x0 + 9, y0 + 36, SPRITE_MAGIE);

    if (MagicLevel) {
        x1 = RegleTrois(x0 + 25, x0 + 325, 40, MagicLevel * 10);
        x = RegleTrois(x0 + 25, x0 + 325, 80, MagicPoint);

        BackupAngles(x0 + 25, y0 + 35, x1, y0 + 35 + 15);
        Box(x0 + 25, y0 + 35, x, y0 + 35 + 15, COUL_MAGIC_POINTS);
        DrawCadre(x0 + 25, y0 + 35, x1, y0 + 35 + 15, ALL_ANGLES);
        RestoreAngles(x0 + 25, y0 + 35, x1, y0 + 35 + 15);
    }

    // Nb Gold Pieces

    PtrAffGraph(x0 + 340, y0 + 15, SPRITE_PIECE);
    ColorFont(155);

    if (Planet >= 2)
        l = NbZlitosPieces;
    else
        l = NbGoldPieces;

    Font(x0 + 370, y0 + 5, Itoa(l));

    // Nb Little Keys

    PtrAffGraph(x0 + 340, y0 + 55, SPRITE_CLE);
    ColorFont(155);
    Font(x0 + 370, y0 + 40, Itoa(NbLittleKeys));

    // Nb Four-leaf Clover

#ifdef LBA_EDITOR
    for (l = 0; l < ListVarGame[FLAG_CLOVER].Value; l++)
#else
    for (l = 0; l < ListVarGame[FLAG_CLOVER]; l++)
#endif
    {
        x1 = RegleTrois(x0 + 25, x0 + 325, MAX_CLOVER_BOX, l);
        PtrAffGraph(x1, y0 + 58, SPRITE_FULL_CLOVER_BOX);
    }

    // Nb CloverBox

#ifdef LBA_EDITOR
    for (l = ListVarGame[FLAG_CLOVER].Value; l < NbCloverBox; l++)
#else
    for (l = ListVarGame[FLAG_CLOVER]; l < NbCloverBox; l++)
#endif
    {
        x1 = RegleTrois(x0 + 25, x0 + 325, MAX_CLOVER_BOX, l);
        PtrAffGraph(x1, y0 + 58, SPRITE_CLOVER_BOX);
    }

    BoxStaticAdd(x0, y0, x0 + 450, y0 + 80);
    BoxUpdate();
}

/*══════════════════════════════════════════════════════════════════════════*/

void DrawMenuComportement(S32 beta) {
    S32 n;
    T_MENU_COMP *ptrmcomp = &ListMenuComp[ComportementMenu];

    // Initial iso projection centre — overridden per-tile by DrawObjComportement
    // (line 164) for each behaviour-wheel thumbnail, so this matters only as
    // initial state. Routed through ModeDesiredX/Y to stay consistent with the
    // other Init3DView/Map2Screen iso sites and survive any future refactor that
    // removes the per-tile override. At 640x480 this is the original (311, 240).
    SetIsoProjection((S32)ModeDesiredX / 2 - 9, (S32)ModeDesiredY / 2);
    SetPosCamera(0, 0, 0);
    SetAngleCamera(0, 0, 0);
    SetLightVector(AlphaLight, BetaLight, 0);

    if (Canvas_ScalesUi()) {
        for (n = 0; n < ptrmcomp->NbComps; n++) {
            if (ptrmcomp->Comps[n] == Comportement)
                IndexComportement = n;
            DrawComportement(n, ptrmcomp->Comps[n], beta, FALSE);
        }
        Comp_DrawAll();
        return;
    }

    BackupAngles(CTRL_X0, CTRL_Y0, CTRL_X1, CTRL_Y1);
    DrawCadre(CTRL_X0, CTRL_Y0, CTRL_X1, CTRL_Y1, ALL_ANGLES);
    ShadeBoxBlk(CTRL_X0 + 1, CTRL_Y0 + 1, CTRL_X1 - 1, CTRL_Y1 - 1, 8);
    RestoreAngles(CTRL_X0, CTRL_Y0, CTRL_X1, CTRL_Y1);

    for (n = 0; n < ptrmcomp->NbComps; n++) {
        if (ptrmcomp->Comps[n] == Comportement)
            IndexComportement = n;

        DrawComportement(n, ptrmcomp->Comps[n], beta, FALSE);
    }

    DrawInfoMenu(CTRL_X0, CTRL_Y1 + 10);

    BoxStaticAdd(CTRL_X0, CTRL_Y0, CTRL_X1, CTRL_Y1);
    BoxUpdate();
}

/*══════════════════════════════════════════════════════════════════════════*/

void CalculeDebComportement(T_MENU_COMP *ptrmcomp) {
    // Calcule ordonnee du premier comportement
    DebComportement = ((ptrmcomp->NbComps * 100) + ((ptrmcomp->NbComps - 1) * 10)) / 2;
    DebComportement = 10 + ((CTRL_X1 - 10) - (CTRL_X0 + 10)) / 2 - DebComportement;
}

/*══════════════════════════════════════════════════════════════════════════*/

/* Around a panel of 2D over the frozen scene, within x0,y0..x1,y1 of what the UI
   is laid out on (UI_CANVAS.H), such as the behaviour menu's: one that shades Log through the CLUT and paints intentional
   index-0 strokes (DrawCadreBox colour 0, empty life/magic bars). Under a GPU
   backend Log holds zeros for the FBO composite outside 2D content, so
   ShadeBoxBlk would darken holes to a flat shade and index 0 would present as
   transparent instead of black. Pin the UI rect and put the software plate
   into Log the same way MenuInventory does: AFF_ALL leaves Screen zeros
   where the scene is in the target, so the exterior rebuilds the terrain
   plate and a GpuScene interior the room plate, and the plate is copied
   into Log within the panel's rect. Backed up first, so ScreenAux keeps the
   gameplay Screen and RestoreScreen does not put the plate back over the
   target's bodies; an interior without GpuScene keeps the Log it had, actors
   and all. */
static void PanelBegin(S32 x0, S32 y0, S32 x1, S32 y1) {
    BackupScreen(TRUE); // Screen => ScreenAux

    /* Better than the plate: the scene itself, actors included, into Log and
       Screen (after the backup, so RestoreScreen puts back the window onto
       the target). The pinned rect and the plate are the way when no copy
       can be made. */
    const S32 flattened = GpuRenderer_IsActive() &&
                          GpuRenderer_FlattenScene(Log, Screen, (U32)ModeDesiredX, (U32)ModeDesiredY);
    UiRoom_ToScreen(&x0, &y0, &x1, &y1);
    if (!flattened)
        GpuRenderer_SetOverlayOpaqueRect(x0, y0, x1, y1);
    if (!flattened && GpuRenderer_IsActive()) {
        /* (the plate draws with the terrain's or the room's textures and leaves
           them current: the panel's bodies are drawn with the bodies' page) */
        /* (into Log only where the panel draws over it: elsewhere Log keeps
           what it held -- index 0 where the scene lives in the target, the
           HUD -- so the frozen scene round the panel keeps its actors, as
           the software path, which shades only the panel's rect, has them) */
        if (CubeMode == CUBE_EXTERIEUR) {
            AffGrilleExt_BuildScreenPlate();
            CopyBlock(x0, y0, x1, y1, Screen, x0, y0, Log);
        } else if (GpuRenderer_IsSceneInterior()) {
            AffGrille_BuildScreenPlate();
            CopyBlock(x0, y0, x1, y1, Screen, x0, y0, Log);
        }
        PtrMap = ObjPtrMap = BufferTexture;
        RepMask = 0xFFFF;
    }
}

/* Back to the gameplay frame: index 0 is a transparent window onto the
   3D target again once the panel owns nothing. Clear before RestoreScreen
   so its AffScene present is not forced opaque over the whole frame. */
static void PanelEnd(void) {
    if (Canvas_ScalesUi())
        Canvas_BeginFrame(); // what is painted over the frame goes with it

    GpuRenderer_SetOverlayOpaqueRect(0, 0, 0, 0);
    GpuRenderer_FlattenEnd(Log, Screen, (U32)ModeDesiredX, (U32)ModeDesiredY);

    RestoreScreen();
}

/*══════════════════════════════════════════════════════════════════════════*/
// parametre release: TRUE si on désire laisser le menu comportement actif
// si on lache rapidement la touche <CTRL>

void MenuComportement(S32 affone) {
    const UiScaleHold held;
    T_OBJET *ptrobj;
    U8 *memoptrfile3d;
    S32 oldindex;
    S32 oldmenu;
    S32 memoisland;
    S32 bodyhero;
    S32 release = TRUE;
    S32 n;
    S32 flag = FALSE;
    S32 savetimer;
    S32 oldcomp;
    T_MENU_COMP *ptrmcomp;
    S32 flagproto = FALSE;

    SaveTimer();

    UnsetClip();

    SaveCamera();

    ptrobj = &ListObjet[NUM_PERSO];

    // au cas ou l'on soit appelé pendant un eclair
    Palette(PtrPal);

    // Blindage Buggy
    if (ptrobj->Move == MOVE_BUGGY OR ptrobj->Move == MOVE_BUGGY_MANUAL) {
        // modifie MenuComportement de la conque
        ListMenuComp[3].Next = 6; // branche sur comp Buggy
        // modifie MenuComportement Normal
        ListMenuComp[0].Previous = 6; // branche sur comp Buggy
    } else {
        // modifie MenuComportement de la conque
        ListMenuComp[3].Next = 0; // branche sur comp Normal
        // modifie MenuComportement Normal
        ListMenuComp[0].Previous = 3; // branche sur comp Conque
    }

    oldcomp = Comportement;

    ComportementMenu = ListComportement[Comportement].Menu;
    ptrmcomp = &ListMenuComp[ComportementMenu];

    CheckProtoPack();

    CalculeDebComportement(ptrmcomp);

    memoptrfile3d = ptrobj->PtrFile3D;

    bodyhero = ptrobj->Obj.Body.Num;

    // stop sample protopack
    if (Comportement == C_PROTOPACK OR Comportement == C_JETPACK) {
#ifdef LBA_EDITOR
        HQ_StopOneSample(NUM_SAMPLE(COMMON_NUM_DEF, SAMPLE_PROTOPACK));
#else
        HQ_StopOneSample(SAMPLE_PROTOPACK);
#endif
        ptrobj->SampleAlways = 0;

        // pour pouvoir restaurer anim marche protopack
#ifdef LBA_EDITOR
        if (!strcasecmp(ptrobj->StringAnim, GEN_ANIM_MARCHE))
#else
        if (ptrobj->GenAnim == GEN_ANIM_MARCHE)
#endif
        {
            flagproto = TRUE;
        }
    }

    // Init bodys
    for (n = 0; n < MAX_COMPORTEMENTS; n++) {
        // Pour être propre (c'est le Barbu qui m'a dit ca)
        ObjectClear(&InvObjTwinsen[n]);

        ptrobj->PtrFile3D = ListComportement[n].PtrFile3d;

#ifdef LBA_EDITOR
        bodyhero = SearchBody(ptrobj->StringBody, NUM_PERSO);
        if (bodyhero == -1) {
            bodyhero = SearchBody(GEN_BODY_NORMAL, NUM_PERSO);
            if (bodyhero == -1) {
                MessageF(TRUE, "Erreur: Body %s Comportement %d introuvable", GEN_BODY_NORMAL, n);
            }
        }
#else
        bodyhero = SearchBody(ptrobj->GenBody, NUM_PERSO);

        if (bodyhero == -1) {
            bodyhero = SearchBody(GEN_BODY_NORMAL, NUM_PERSO);
            if (bodyhero == -1) {
                TheEnd(NAME_NOT_FOUND, Itoa(GEN_BODY_NORMAL));
            }
        }
#endif

        ObjectInitBody(&InvObjTwinsen[n], (void *)(uintptr_t)(U32)bodyhero);
        ObjectInitAnim(&InvObjTwinsen[n], (void *)(uintptr_t)(U32)ListComportement[n].AnimRien);
    }

    ptrobj->PtrFile3D = memoptrfile3d;

    InitMove(&RealRot, -1024);

    PanelBegin(CTRL_X0, CTRL_Y0, CTRL_X1, CTRL_Y1 + 90);

    memoisland = Island;
    Island = 255;
    InitDial(0);

    DrawMenuComportement(ptrobj->Obj.Beta);

    oldindex = IndexComportement;
    oldmenu = ComportementMenu;

    ManageTime();
    savetimer = TimerRefHR;

    while (MenuInput_Held()) {
        ManageTime();
        MyGetInput();
        DrawComportement(IndexComportement, Comportement, -1, TRUE);
    }

    while (!flag) {
        ManageTime();
        if (affone AND(TimerRefHR > affone + savetimer))
            flag = TRUE;

#ifdef DEBUG_TOOLS
        CheckSaveLogPcx(PtrPalNormal);
#endif
        if (!affone)
            MyGetInput();

        if (release) {
            if (!(Input & I_COMPORTEMENT)) {
                if (TimerRefHR - savetimer < 2 * 20) {
                    release = FALSE;
                } else
                    flag = TRUE;
            }
        } else {
            if (Input & (I_COMPORTEMENT | I_RETURN | I_MENUS)
                                OR MyKey == K_ESC) {
                flag = TRUE;
            }
        }

        if (MenuInput_Get() & MENU_INPUT_UP) {
            ComportementMenu = GetPreviousMenuComp();
        }

        if (MenuInput_Get() & MENU_INPUT_DOWN) {
            ComportementMenu = GetNextMenuComp();
        }

        if (ComportementMenu != oldmenu) {
            oldmenu = ComportementMenu;

            ptrmcomp = &ListMenuComp[ComportementMenu];

            CalculeDebComportement(ptrmcomp);

            if (IndexComportement >= ptrmcomp->NbComps)
                IndexComportement = ptrmcomp->NbComps - 1;

            oldindex = IndexComportement;
            Comportement = (U8)ptrmcomp->Comps[IndexComportement];

            if (!Canvas_ScalesUi())
                CopyBlock(CTRL_X0, CTRL_Y0, CTRL_X1, CTRL_Y1, Screen,
                          CTRL_X0, CTRL_Y0, Log);

            DrawMenuComportement(-1);

            while (MenuInput_Held()) {
                ManageTime();
                MyGetInput();
                DrawComportement(IndexComportement, Comportement, -1, TRUE);
            }
        }

        if (MenuInput_Get() & MENU_INPUT_RIGHT) {
            IndexComportement++;
            if (IndexComportement >= ptrmcomp->NbComps)
                IndexComportement = 0;
        }

        if (MenuInput_Get() & MENU_INPUT_LEFT) {
            IndexComportement--;
            if (IndexComportement < 0)
                IndexComportement = ptrmcomp->NbComps - 1;
        }

        if (IndexComportement != oldindex) {
            Comportement = (U8)ptrmcomp->Comps[IndexComportement];

            DrawComportement(oldindex, ptrmcomp->Comps[oldindex], ptrobj->Obj.Beta, TRUE);

            oldindex = IndexComportement;

            InitMove(&RealRot, -1024);

            while (MenuInput_Held()) {
                ManageTime();
                MyGetInput();
                DrawComportement(IndexComportement, Comportement, -1, TRUE);
            }
        }
        DrawComportement(IndexComportement, Comportement, -1, TRUE);
    }

    InitWaitNoInput(I_COMPORTEMENT | I_RETURN | I_MENUS); // fait dans la boucle du jeu
    InitWaitNoKey();
    if (MenuInput_Held())
        WaitNoInput();

    if (oldcomp == C_BUGGY AND Comportement != C_BUGGY) {
        ptrobj->Move = MOVE_MANUAL;
        LeaveBuggy((U8)Comportement);
    }

    SetComportement(Comportement);

    Island = memoisland;
    InitDial(START_FILE_ISLAND + Island);

    PtrInit3DView();

    RestoreCamera();
    if (CubeMode == CUBE_INTERIEUR)
        CameraCenter(0);

    PanelEnd();

    RestoreTimer();

    if (oldcomp != Comportement) {
        // repasse en anim rien
        // peut-etre faut-il le faire même si olcomp==Comportement
        InitAnim(GEN_ANIM_RIEN, ANIM_REPEAT, NUM_PERSO);
    } else if (flagproto) {
        // restore marche proto en ANIM_ALL_THEN pour que le
        // joueur ait le temps de se reprendre
        InitAnim(GEN_ANIM_MARCHE, ANIM_REPEAT, NUM_PERSO);
        ObjectSetFrame(&(ptrobj->Obj), 5);
        TimerProto = TimerRefHR + TEMPO_PROTO_AUTO; // 1/2 s
    }
}

/*══════════════════════════════════════════════════════════════════════════*/
void IncrustComportement(U8 comportement) {
    S32 n;
    T_INCRUST_DISP *ptrdisp = ListIncrustDisp;

    // clear old SYS_TEXT
    for (n = 0; n < MAX_INCRUST_DISP; n++, ptrdisp++) {
        if (ptrdisp->Type == INCRUST_SYS_TEXT) {
            ptrdisp->Num = -1; // gicle !
        }
    }

    InitIncrustDisp(INCRUST_SYS_TEXT,
                    (S16)comportement,
                    10, ClipWindowYMax - 40,
                    LBAWHITE, 0, 1);
}

/*══════════════════════════════════════════════════════════════════════════*/

//		      Weapon wheel (WEAPON_WHEEL.H)

/*══════════════════════════════════════════════════════════════════════════*/

/* A place holds the weapon of its key, I_WEAPON_1 << place. */
static const S16 WheelWeapons[WEAPON_WHEEL_PLACES] = {
    FLAG_BALLE_MAGIQUE, FLAG_DART, FLAG_SARBACANE, FLAG_CONQUE, FLAG_GANT, FLAG_PISTOLASER, FLAG_SABRE};
#define WHEEL_HORN 3
#define WHEEL_KEY(place) ((U32)I_WEAPON_1 << (place))

/* The weapons their keys would take, bit n for place n. */
static U32 WheelOwned(void) {
    U32 owned = 0;

    for (S32 n = 0; n < WEAPON_WHEEL_PLACES; n++) {
        if (ListVarGame[WheelWeapons[n]] AND(WheelWeapons[n] != FLAG_PISTOLASER OR TabInv[FLAG_PISTOLASER].IdObj3D == 2))
            owned |= 1u << n;
    }
    return owned;
}

static S32 WheelInHand(U32 owned) {
    for (S32 n = 0; n < WEAPON_WHEEL_PLACES; n++) {
        if (WheelWeapons[n] == Weapon AND(owned & (1u << n)))
            return n;
    }
    return WEAPON_WHEEL_NONE;
}

/* Boxes of the inventory's size in a ring, and under it the inventory's box for
   a name, which has room for the longest. */
#define WHEEL_RADIUS 124
#define WHEEL_BOX_W INV_SIZEO_X
#define WHEEL_BOX_H INV_SIZEO_Y
#define WHEEL_W 342
#define WHEEL_H 330
#define WHEEL_X0 ((UiRoom_W() - WHEEL_W) / 2)
#define WHEEL_X1 (WHEEL_X0 + WHEEL_W)
#define WHEEL_Y0 (49 + UiCanvasOriginY(UiRoom_H()))
#define WHEEL_Y1 (WHEEL_Y0 + WHEEL_H)
#define WHEEL_NAME_Y0 (WHEEL_Y1 + 10)
#define WHEEL_NAME_Y1 (WHEEL_NAME_Y0 + INV_NAME_Y1 - INV_NAME_Y0)

/* A turn of the mouse wheel that has yet to stop. */
static T_WEAPON_WHEEL_TURN WheelTurn = {WEAPON_WHEEL_NONE, 0};

static S32 WheelObject(S32 place) {
    const T_INV_OBJ *inv = &TabInv[WheelWeapons[place]];

    return inv->TabObj3D[inv->IdObj3D];
}

/* The middle of a place's box. */
static void WheelBoxMiddle(S32 place, S32 *x, S32 *y) {
    WeaponWheel_Place(place, WHEEL_RADIUS, x, y);
    *x += (WHEEL_X0 + WHEEL_X1) / 2;
    *y += WHEEL_Y0 + 10 + WHEEL_BOX_H / 2 + WHEEL_RADIUS;
}

static void DrawWheelBox(S32 place, U32 owned, S32 inhand, S32 selected, S32 beta) {
    S32 x, y, x0, y0, x1, y1;
    U32 flags = ALL_ANGLES;

    WheelBoxMiddle(place, &x, &y);
    x0 = x - WHEEL_BOX_W / 2;
    y0 = y - WHEEL_BOX_H / 2;
    x1 = x0 + WHEEL_BOX_W;
    y1 = y0 + WHEEL_BOX_H;

    SetClip(x0, y0, x1, y1);
    DrawCadreBox(x0, y0, x1, y1, selected ? COUL_SELECT_MENU : 0);

    if (owned & (1u << place)) {
        DrawObjInventory(x, y, (S16 *)GivePtrObjFix(WheelObject(place)), beta, 200, 15000);

        if (TabInv[WheelWeapons[place]].FlagInv & FLAG_INV_FEWER) { // darts left
            char *count = Itoa(ListVarGame[WheelWeapons[place]]);

            ColorFont(LBAWHITE);
            Font(x1 - SizeFont(count), y1 - 31, count);
        }
        if (TabInv[WheelWeapons[place]].FlagInv & FLAG_INV_VALUE) // the horn's charge
            AffValueBar(x0, y0, x1, y1, TabInv[WheelWeapons[place]].PtMagie);
    }

    if (place == inhand) { // as the inventory marks it
        flags |= CADRE_RED;
        SetClip(x0 - 3, y0 - 3, x1 + 3, y1 + 3);
        for (S32 n = 3; n > 0; n--) {
            DrawCadre(x0 - n, y0 - n, x1 + n, y1 + n, flags);
            DrawCadre(x0 - n, y0 - n + 1, x1 + n, y1 + n - 1, flags);
        }
    }
    DrawCadre(x0, y0, x1, y1, flags | BACKUP_ANGLES);
    UnsetClip();
    BoxStaticAdd(x0 - 3, y0 - 3, x1 + 3, y1 + 3);
}

/* A shaded panel, over the scene as Screen holds it. */
static void DrawWheelPanel(S32 x0, S32 y0, S32 x1, S32 y1) {
    CopyBlock(x0, y0, x1, y1, Screen, x0, y0, Log);
    BackupAngles(x0, y0, x1, y1);
    ShadeBoxBlk(x0 + 1, y0 + 1, x1 - 1, y1 - 1, 8);
    DrawCadre(x0, y0, x1, y1, ALL_ANGLES);
    RestoreAngles(x0, y0, x1, y1);
    BoxStaticAdd(x0, y0, x1, y1);
}

static void DrawWheelName(S32 place) {
    DrawWheelPanel(INV_NAME_X0, WHEEL_NAME_Y0, INV_NAME_X1, WHEEL_NAME_Y1);
    if (place != WEAPON_WHEEL_NONE) {
        S32 x;

        GetMultiText(100 + WheelObject(place), String);
        x = (INV_NAME_X0 + INV_NAME_X1 - SizeFont(String)) / 2;
        ColorFont(BLACK);
        Font(x + 2, WHEEL_NAME_Y0 + 2 + 4, String);
        ColorFont(COUL_PERSO * 16 + 12);
        Font(x, WHEEL_NAME_Y0 + 2, String);
    }
}

/*──────────────────────────────────────────────────────────────────────────*/
/* With UiScale the wheel is drawn whole each time, as the behaviour menu is: the
   scene behind it (Screen) shaded, the boxes and the name, in the canvas's pixels. */
static void Wheel_DrawBox(S32 place, U32 owned, S32 inhand, S32 selected, S32 beta) {
    const T_INV_OBJ *inv = &TabInv[WheelWeapons[place]];
    const S32 has = (owned & (1u << place)) != 0;
    const S32 value = has AND(inv->FlagInv & FLAG_INV_VALUE); // the horn's charge
    const S32 out = place == inhand ? 3 : 0;
    const U32 flags = ALL_ANGLES | (place == inhand ? CADRE_RED : 0); // as the inventory marks it
    S32 x, y;

    WheelBoxMiddle(place, &x, &y);
    const S32 x0 = x - WHEEL_BOX_W / 2, y0 = y - WHEEL_BOX_H / 2;
    const S32 x1 = x0 + WHEEL_BOX_W, y1 = y0 + WHEEL_BOX_H;
    const S32 barx = (x1 - x0) >> 4, bary = (y1 - y0) >> 4;

    UiFrame_KeepCorners(x0, y0, x1, y1);
    Canvas_Box(x0, y0, x1, y1, selected ? COUL_SELECT_MENU : 0);
    if (has) {
        const CanvasClip inside;
        float scale, left, top;

        ClipXMin = x0, ClipYMin = y0, ClipXMax = x1, ClipYMax = y1;
        Canvas_Fit(&scale, &left, &top);
        const ScreenClip onScreen;
        DrawObjInventory((ClipXMin + ClipXMax) >> 1, (ClipYMin + ClipYMax) >> 1,
                         (S16 *)GivePtrObjFix(WheelObject(place)), beta, (S32)(200.0f * scale + 0.5f), 15000);
    }
    UiFrame_PutCorners(x0, y0, x1, y1); // before what is painted over the frame

    if (value) {
        const S32 full = RegleTrois(x0 + barx, x1 - barx, INV_MAX_VALUE, inv->PtMagie);
        if (full > x0 + barx)
            Canvas_Box(x0 + barx + 1, y1 - bary - bary + 1, full, y1 - bary - 1, 73);
    }

    for (Ink ink(x0 - out, y0 - out, x1 + out, y1 + out); ink.Pass();) {
        if (has AND(inv->FlagInv & FLAG_INV_FEWER)) { // darts left
            char *count = Itoa(ListVarGame[WheelWeapons[place]]);

            ColorFont(LBAWHITE);
            Font(x1 - SizeFont(count), y1 - 31, count);
        }
        if (value)
            Rect(x0 + barx, y1 - bary - bary, x1 - barx, y1 - bary, LBAWHITE);
        for (S32 n = out; n > 0; n--) {
            DrawCadre(x0 - n, y0 - n, x1 + n, y1 + n, flags);
            DrawCadre(x0 - n, y0 - n + 1, x1 + n, y1 + n - 1, flags);
        }
        DrawCadre(x0, y0, x1, y1, flags);
    }
}

static void Wheel_DrawPanel(S32 x0, S32 y0, S32 x1, S32 y1) {
    UiFrame_KeepCorners(x0, y0, x1, y1);
    UiFrame_Shade(x0 + 1, y0 + 1, x1 - 1, y1 - 1, 8);
    UiFrame_PutCorners(x0, y0, x1, y1);
    UiFrame_Draw(x0, y0, x1, y1, false);
}

static void Wheel_DrawAll(U32 owned, S32 inhand, S32 place, S32 beta) {
    S32 x0 = INV_NAME_X0, y0 = WHEEL_Y0, x1 = INV_NAME_X1, y1 = WHEEL_NAME_Y1;

    UiRoom_ToScreen(&x0, &y0, &x1, &y1);
    Canvas_BeginFrame();
    CopyBlock(x0, y0, x1, y1, Screen, x0, y0, Log);
    {
        const CanvasClip clip;

        Wheel_DrawPanel(WHEEL_X0, WHEEL_Y0, WHEEL_X1, WHEEL_Y1);
        for (S32 n = 0; n < WEAPON_WHEEL_PLACES; n++)
            Wheel_DrawBox(n, owned, inhand, n == place, n == place ? beta : 0);

        Wheel_DrawPanel(INV_NAME_X0, WHEEL_NAME_Y0, INV_NAME_X1, WHEEL_NAME_Y1);
        if (place != WEAPON_WHEEL_NONE) {
            GetMultiText(100 + WheelObject(place), String);
            const S32 x = (INV_NAME_X0 + INV_NAME_X1 - SizeFont(String)) / 2;
            for (Ink ink(INV_NAME_X0 + 1, WHEEL_NAME_Y0 + 1, INV_NAME_X1 - 1, WHEEL_NAME_Y1 - 1); ink.Pass();) {
                ColorFont(BLACK);
                Font(x + 2, WHEEL_NAME_Y0 + 2 + 4, String);
                ColorFont(COUL_PERSO * 16 + 12);
                Font(x, WHEEL_NAME_Y0 + 2, String);
            }
        }
    }
    BoxStaticAdd(x0, y0, x1, y1);
}

U32 MenuWeaponWheel(void) {
    const UiScaleHold held;
    const U32 owned = WheelOwned();
    const S32 inhand = WheelInHand(owned);
    const S32 memoalphalight = AlphaLight;
    const S32 memobetalight = BetaLight;
    T_WEAPON_WHEEL_DIRS dirs = {0, 0, FALSE};
    S32 place = inhand; // what letting the button go takes
    S32 chosen = FALSE; // something has been pointed at
    U32 before = Input; // held since before the wheel came up
    U32 turning;

    if (!owned)
        return 0;

    SaveTimer();
    UnsetClip();
    SaveCamera();
    Palette(PtrPal); // au cas ou l'on soit appelé pendant un eclair

    WeaponWheel_SetUp(TRUE);
    WheelTurn.place = WEAPON_WHEEL_NONE;
    MenuInput_Suppress(MenuInput_Held());
    InitTabIndir(); // the ball's colour, as in the inventory
    InitDial(2);    // the inventory's names

    PanelBegin(INV_NAME_X0, WHEEL_Y0, INV_NAME_X1, WHEEL_NAME_Y1);

    PtrMap = ObjPtrMap = BufferTexture;
    RepMask = 0xFFFF;
    SetPosCamera(0, 0, 0);
    SetAngleCamera(0, 0, 0);
    SetLightVector(OBJ_ALPHA_LIGHT, OBJ_BETA_LIGHT, 0);

    if (!Canvas_ScalesUi()) { // whole each time round, else
        DrawWheelPanel(WHEEL_X0, WHEEL_Y0, WHEEL_X1, WHEEL_Y1);
        for (S32 n = 0; n < WEAPON_WHEEL_PLACES; n++)
            DrawWheelBox(n, owned, inhand, FALSE, 0);
        DrawWheelName(place);
    }

    ManageTime();
    turning = TimerRefHR;

    while (WeaponWheel_Held()) {
        const S32 notch = WeaponWheel_Notch();
        S32 at;
        S16 x, y;

        JoystickGetRightStick(&x, &y);
        at = WeaponWheel_PointedAt(x, y);
        if (at == WEAPON_WHEEL_NONE)
            at = WeaponWheel_PointedByKeys(&dirs, MenuInput_Get(), TimerRefHR);
        if (notch)
            at = WeaponWheel_Next(owned, place == WEAPON_WHEEL_NONE ? inhand : place, notch);
        for (S32 n = 0; n < WEAPON_WHEEL_PLACES; n++) {
            if (Input & WHEEL_KEY(n))
                at = n;
        }

        if (at != WEAPON_WHEEL_NONE) {
            chosen = TRUE;
            if (!(owned & (1u << at)))
                at = WEAPON_WHEEL_NONE; // an empty place: he keeps what he has
            if (at != place) {
                if (place != WEAPON_WHEEL_NONE AND !Canvas_ScalesUi())
                    DrawWheelBox(place, owned, inhand, FALSE, 0);
                place = at;
                turning = TimerRefHR;
                if (!Canvas_ScalesUi())
                    DrawWheelName(place);
            }
        }

        if (Canvas_ScalesUi())
            Wheel_DrawAll(owned, inhand, place, (S32)(TimerRefHR - turning) & 4095);
        else if (place != WEAPON_WHEEL_NONE)
            DrawWheelBox(place, owned, inhand, TRUE, (S32)(TimerRefHR - turning) & 4095);
        BoxUpdate();

        ManageTime();
        DoTextureAnimation();
        MyGetInput();
        before &= Input;
    }

    WeaponWheel_SetUp(FALSE);
    /* What went down while the wheel was up has done its work, and does no other
       until it is let go: a direction would walk him off, a stick turn the camera. */
    InitWaitNoInput(Input & ~before);

    AlphaLight = memoalphalight;
    BetaLight = memobetalight;
    InitDial(START_FILE_ISLAND + Island);

    PtrInit3DView();
    RestoreCamera();
    if (CubeMode == CUBE_INTERIEUR)
        CameraCenter(0);

    PanelEnd();
    RestoreTimer();

    /* The horn's key puts it away when it is out. */
    if (!chosen OR place == WEAPON_WHEEL_NONE OR(place == WHEEL_HORN AND inhand == WHEEL_HORN))
        return 0;
    return WHEEL_KEY(place);
}

/*──────────────────────────────────────────────────────────────────────────*/
U32 TurnWeaponWheel(void) {
    const U32 owned = WheelOwned();
    const S32 inhand = WheelInHand(owned);
    const S32 notch = WeaponWheel_Notch();
    S32 place;

    if (notch) {
        InitTabIndir(); // the ball's colour, for its sign
        WeaponWheel_Turn(&WheelTurn, owned, inhand, notch, TimerRefHR);
        if (WheelTurn.place != WEAPON_WHEEL_NONE) {
            // clear the signs of the weapons it has passed
            for (S32 n = 0; n < WEAPON_WHEEL_PLACES; n++) {
                for (S32 i = 0; i < MAX_INCRUST_DISP; i++) {
                    if (ListIncrustDisp[i].Type == (INCRUST_INVENTORY | INCRUST_YCLIP) AND ListIncrustDisp[i].Num == WheelObject(n))
                        ListIncrustDisp[i].Num = -1;
                }
            }
            InitIncrustDisp(INCRUST_INVENTORY | INCRUST_YCLIP, WheelWeapons[WheelTurn.place], 0, 0, 0, 0, 2);
        }
    }

    place = WeaponWheel_TurnStops(&WheelTurn, Input & I_THROW, TimerRefHR);
    return place == WEAPON_WHEEL_NONE OR place == inhand ? 0 : WHEEL_KEY(place);
}
