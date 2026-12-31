#include "C_EXTERN.H"
#include "CONSOLE/CONSOLE.H"
#include "CONTROL.H"
#include "CONFIG.H" /* GetKeyText */
#include "DIRECTORIES.H"
#include "DPADITEMS.H" /* the items on the four shortcuts (#370) */
#include "INPUT.H"
#include "MENU_INPUT.H"
#include "RECORD.H"    /* Record_IsReplaying */
#include "RETAILFIX.H" /* RetailFix_On (DoFoundObj) */
#include "IMAGE_LOAD.H"
#include "UI_CANVAS.H"
#include "UI_FRAME.H"
#include "UI_LAYOUT.H" /* UI_VCENTER_OFS */

#include <GPU/GPURENDERER.H> /* GpuRenderer_SetOverlayOpaqueRect: modal UI region */
#include <SVGA/SCREEN.H>
#include <SVGA/VIDEO.H>
#include <SYSTEM/KEYBOARD.H>
#include <SYSTEM/KEYBOARD_KEYS.H>
#include <stdint.h>
#include <string.h>
#include "AMBIANCE.H"
#include "BOOT_EXIT.H"

#define SHADE_INVENT_LVL 8

extern S32 FlagAnimWhoSpeak; // MESSAGE.CPP

/*══════════════════════════════════════════════════════════════════════════*
	      █    ██▄ █ █   █ █▀▀▀▀ ██▄ █ ▀▀█▀▀ █▀▀▀█ █▀▀▀█ █  ▄▀
	      ██   ██▀██ ██ ▄▀ ██▀▀  ██▀██   ██  ██  █ ██▀█▀ ██▀
	      ▀▀   ▀▀  ▀ ▀▀▀   ▀▀▀▀▀ ▀▀  ▀   ▀▀  ▀▀▀▀▀ ▀▀  ▀ ▀▀
 *══════════════════════════════════════════════════════════════════════════*/
/*──────────────────────────────────────────────────────────────────────────*/
/*──────────────────────────────────────────────────────────────────────────*/
// MyMagicLevel correspond to Twinsen current level of magie
// MaxMagicLevel correspond to Twinsen current capabilities
// MAX_MAGIC_LEVEL correspond to Maximum Magie in the game
// FlagZoomed :  0:No Zoom / 1:Wait for Zoom / 2: Zoom en cours / 3 Zoom / 4 Got to left corner before explain
//		 5: Fixed in up center / 6:return to his own place / 7:fixed at his place
// TIME_BEFORE_ZOOM : Time in 50eme to wait before zoom
// TIME_ZOOM : Time before completely zoomed
/*
S32	MyMagicLevel = 50	;// "My" tempo
S32	MaxMagicLevel = 75	;
#define	MAX_MAGIC_LEVEL	100
*/
void DrawInventoryScreen(void);
void ClearNearAllBox(void);
S32 FlagZoomed = 0;
U32 MemoTimerZoom;
#define TIME_BEFORE_ZOOM (50 * 20)
#define TIME_ZOOM (25 * 20)
U32 TimerRot;
S32 OldX0 = 0, OldY0 = 0, OldX1 = 5, OldY1 = 5;
S32 InvSelect = 0;
S32 InvCoul = COUL_SELECT_MENU;

U8 PingouinActif = FALSE;

/*──────────────────────────────────────────────────────────────────────────*/
T_INV_OBJ TabInv[MAX_INVENTORY];

T_INV_OBJ InitTabInv[MAX_INVENTORY] =
    {
        {
            //	0: FLAG_HOLOMAP,
            2,           //	S32 Box
            0,           //	S32 BetaObj
            0,           //	S32 PtMagie
            0,           //	S32 FlagInv
            0,           //	S32 IdObj3D
            {0, 0, 0, 0} //	U8 TabObj3D[4]
        },
        {
            //	1: FLAG_BALLE_MAGIQUE,
            0,              //	S32 Box
            0,              //	S32 BetaObj
            4,              //	S32 PtMagie
            0,              //	S32 FlagInv
            0,              //	S32 IdObj3D
            {1, 40, 41, 42} //	U8 TabObj3D[4]
        },
        {
            //	2: FLAG_DART,
            5,              //	S32 Box
            0,              //	S32 BetaObj
            0,              //	S32 PtMagie
            FLAG_INV_FEWER, //	S32 FlagInv
            0,              //	S32 IdObj3D
            {2, 0, 0, 0}    //	U8 TabObj3D[4]
        },
        {
            //	3: FLAG_BOULE_SENDELL
            6,           //	S32 Box
            0,           //	S32 BetaObj
            0,           //	S32 PtMagie
            0,           //	S32 FlagInv
            0,           //	S32 IdObj3D
            {3, 0, 0, 0} //	U8 TabObj3D[4]
        },
        {
            //	4: FLAG_TUNIQUE
            1,            //	S32 Box
            0,            //	S32 BetaObj
            10,           //	S32 PtMagie
            0,            //	S32 FlagInv
            0,            //	S32 IdObj3D
            {4, 47, 0, 0} //	U8 TabObj3D[4]
        },
        {
            //	5: FLAG_PERLE, PUIS FLAG_DISQUE_DE_ROUTE
            23,           //	S32 Box
            0,            //	S32 BetaObj
            0,            //	S32 PtMagie
            0,            //	S32 FlagInv
            0,            //	S32 IdObj3D
            {5, 24, 0, 0} //	U8 TabObj3D[4]
        },
        {
            //	6: FLAG_CLEF_PYRAMID,
            29,          //	S32 Box
            0,           //	S32 BetaObj
            0,           //	S32 PtMagie
            0,           //	S32 FlagInv
            0,           //	S32 IdObj3D
            {6, 0, 0, 0} //	U8 TabObj3D[4]
        },
        {
            //	7: FLAG_VOLANT,
            17,          //	S32 Box
            0,           //	S32 BetaObj
            0,           //	S32 PtMagie
            0,           //	S32 FlagInv
            0,           //	S32 IdObj3D
            {7, 0, 0, 0} //	U8 TabObj3D[4]
        },
        {
            //	8: FLAG_MONEY,	(Kashes ou Zlitos)
            27,             //	S32 Box
            0,              //	S32 BetaObj
            0,              //	S32 PtMagie
            FLAG_INV_FEWER, //	S32 FlagInv
            0,              //	S32 IdObj3D
            {8, 43, 0, 0}   //	U8 TabObj3D[4]
        },
        {
            //	9: FLAG_PISTOLASER,
            25,            //	S32 Box
            0,             //	S32 BetaObj
            0,             //	S32 PtMagie
            0,             //	S32 FlagInv
            0,             //	S32 IdObj3D
            {49, 9, 50, 0} //	U8 TabObj3D[4]
        },
        {
            //	10: FLAG_SABRE,
            30,           //	S32 Box
            0,            //	S32 BetaObj
            0,            //	S32 PtMagie
            0,            //	S32 FlagInv
            0,            //	S32 IdObj3D
            {10, 0, 0, 0} //	U8 TabObj3D[4]
        },
        {
            //	11: FLAG_GANT,
            20,           //	S32 Box
            0,            //	S32 BetaObj
            0,            //	S32 PtMagie
            0,            //	S32 FlagInv
            0,            //	S32 IdObj3D
            {11, 0, 0, 0} //	U8 TabObj3D[4]
        },
        {
            //	12: FLAG_PROTOPACK,
            7,             //	S32 Box
            0,             //	S32 BetaObj
            0,             //	S32 PtMagie
            0,             //	S32 FlagInv
            0,             //	S32 IdObj3D
            {12, 48, 0, 0} //	U8 TabObj3D[4]
        },
        {
            //	13: FLAG_TICKET_FERRY,
            24,           //	S32 Box
            0,            //	S32 BetaObj
            0,            //	S32 PtMagie
            0,            //	S32 FlagInv
            0,            //	S32 IdObj3D
            {13, 0, 0, 0} //	U8 TabObj3D[4]
        },
        {
            //	14: FLAG_MECA_PINGOUIN,
            22,             //	S32 Box
            0,              //	S32 BetaObj
            0,              //	S32 PtMagie
            FLAG_INV_FEWER, //	S32 FlagInv
            0,              //	S32 IdObj3D
            {14, 0, 0, 0}   //	U8 TabObj3D[4]
        },
        {
            //	15: FLAG_GAZOGEM,
            4,            //	S32 Box
            0,            //	S32 BetaObj
            0,            //	S32 PtMagie
            0,            //	S32 FlagInv
            0,            //	S32 IdObj3D
            {15, 0, 0, 0} //	U8 TabObj3D[4]
        },
        {
            //	16: FLAG_DEMI_MEDAILLON,
            9,            //	S32 Box
            0,            //	S32 BetaObj
            0,            //	S32 PtMagie
            0,            //	S32 FlagInv
            0,            //	S32 IdObj3D
            {16, 0, 0, 0} //	U8 TabObj3D[4]
        },
        {
            //	17: FLAG_ACIDE_GALLIQUE,
            28,           //	S32 Box
            0,            //	S32 BetaObj
            0,            //	S32 PtMagie
            0,            //	S32 FlagInv
            0,            //	S32 IdObj3D
            {17, 0, 0, 0} //	U8 TabObj3D[4]
        },
        {
            //	18: FLAG_CHANSON	//
            3,            //	S32 Box
            0,            //	S32 BetaObj
            0,            //	S32 PtMagie
            0,            //	S32 FlagInv
            0,            //	S32 IdObj3D
            {18, 0, 0, 0} //	U8 TabObj3D[4]
        },
        {
            //	19: FLAG_ANNEAU_FOUDRE,
            11,              //	S32 Box
            0,               //	S32 BetaObj
            25,              //	S32 PtMagie
            0,               //	S32 FlagInv
            0,               //	S32 IdObj3D
            {19, 51, 52, 53} //	U8 TabObj3D[4]
        },
        {
            //	20: FLAG_PARAPLUIE,
            14,           //	S32 Box
            0,            //	S32 BetaObj
            0,            //	S32 PtMagie
            0,            //	S32 FlagInv
            0,            //	S32 IdObj3D
            {20, 0, 0, 0} //	U8 TabObj3D[4]
        },
        {
            //	21: FLAG_GEMME,
            18,             //	S32 Box
            0,              //	S32 BetaObj
            0,              //	S32 PtMagie
            FLAG_INV_FEWER, //	S32 FlagInv
            0,              //	S32 IdObj3D
            {21, 0, 0, 0}   //	U8 TabObj3D[4]
        },
        {
            //	22: FLAG_CONQUE,
            15,             //	S32 Box
            0,              //	S32 BetaObj
            50,             //	S32 PtMagie
            FLAG_INV_VALUE, //	S32 FlagInv
            0,              //	S32 IdObj3D
            {22, 0, 0, 0}   //	U8 TabObj3D[4]
        },
        {
            //	23: FLAG_SARBACANE,
            10,            //	S32 Box
            0,             //	S32 BetaObj
            2,             //	S32 PtMagie
            0,             //	S32 FlagInv
            0,             //	S32 IdObj3D
            {23, 46, 0, 0} //	U8 TabObj3D[4]
        },
        {
            //	24: VISIONNEUSE
            19,           //	S32 Box
            0,            //	S32 BetaObj
            0,            //	S32 PtMagie
            0,            //	S32 FlagInv
            0,            //	S32 IdObj3D
            {45, 0, 0, 0} //	U8 TabObj3D[4]
        },
        {
            //	25: FLAG_TART_LUCI,
            8,            //	S32 Box
            0,            //	S32 BetaObj
            0,            //	S32 PtMagie
            0,            //	S32 FlagInv
            0,            //	S32 IdObj3D
            {25, 0, 0, 0} //	U8 TabObj3D[4]
        },
        {
            //	26: FLAG_RADIO,
            12,           //	S32 Box
            0,            //	S32 BetaObj
            0,            //	S32 PtMagie
            0,            //	S32 FlagInv
            0,            //	S32 IdObj3D
            {26, 0, 0, 0} //	U8 TabObj3D[4]
        },
        {
            //	27: FLAG_FLEUR,
            13,           //	S32 Box
            0,            //	S32 BetaObj
            0,            //	S32 PtMagie
            0,            //	S32 FlagInv
            0,            //	S32 IdObj3D
            {27, 0, 0, 0} //	U8 TabObj3D[4]
        },
        {
            //	28: FLAG_ARDOISE,
            21,           //	S32 Box
            0,            //	S32 BetaObj
            0,            //	S32 PtMagie
            0,            //	S32 FlagInv
            0,            //	S32 IdObj3D
            {28, 0, 0, 0} //	U8 TabObj3D[4]
        },
        {
            //	29: FLAG_TRADUCTEUR,    //	(REMPLACE le VOLANT)
            17,                //	S32 Box
            0,                 //	S32 BetaObj
            0,                 //	S32 PtMagie
            FLAG_INV_AUTO_USE, //	S32 FlagInv
            0,                 //	S32 IdObj3D
            {29, 0, 0, 0}      //	U8 TabObj3D[4]
        },
        {
            //	30: FLAG_DIPLOME,
            26,           //	S32 Box
            0,            //	S32 BetaObj
            0,            //	S32 PtMagie
            0,            //	S32 FlagInv
            0,            //	S32 IdObj3D
            {30, 0, 0, 0} //	U8 TabObj3D[4]
        },
        {
            //	31: FLAG_DMKEY_KNARTA, FLAG_DMKEY
            31,            //	S32 Box
            0,             //	S32 BetaObj
            0,             //	S32 PtMagie
            0,             //	S32 FlagInv
            0,             //	S32 IdObj3D
            {31, 44, 0, 0} //	U8 TabObj3D[4]
        },
        {
            //	32: FLAG_DMKEY_SUP,
            32,           //	S32 Box
            0,            //	S32 BetaObj
            0,            //	S32 PtMagie
            0,            //	S32 FlagInv
            0,            //	S32 IdObj3D
            {32, 0, 0, 0} //	U8 TabObj3D[4]
        },
        {
            //	33: FLAG_DMKEY_MOSQUI,
            33,           //	S32 Box
            0,            //	S32 BetaObj
            0,            //	S32 PtMagie
            0,            //	S32 FlagInv
            0,            //	S32 IdObj3D
            {33, 0, 0, 0} //	U8 TabObj3D[4]
        },
        {
            //	34: FLAG_DMKEY_BLAFARD,
            34,           //	S32 Box
            0,            //	S32 BetaObj
            0,            //	S32 PtMagie
            0,            //	S32 FlagInv
            0,            //	S32 IdObj3D
            {34, 0, 0, 0} //	U8 TabObj3D[4]
        },
        {
            //	35: FLAG_CLE_REINE (REMPLACE LA FLEUR)
            13,           //	S32 Box
            0,            //	S32 BetaObj
            0,            //	S32 PtMagie
            0,            //	S32 FlagInv
            0,            //	S32 IdObj3D
            {35, 0, 0, 0} //	U8 TabObj3D[4]
        },
        {
            //	36: FLAG_PIOCHE (REMPLACE L'ACIDE GALLIQUE)
            28,           //	S32 Box
            0,            //	S32 BetaObj
            0,            //	S32 PtMagie
            0,            //	S32 FlagInv
            0,            //	S32 IdObj3D
            {36, 0, 0, 0} //	U8 TabObj3D[4]
        },
        {
            //	37: FLAG_CLEF_BOURGMESTRE (REMPLACE Clef pyramidale )
            29,           //	S32 Box
            0,            //	S32 BetaObj
            0,            //	S32 PtMagie
            0,            //	S32 FlagInv
            0,            //	S32 IdObj3D
            {37, 0, 0, 0} //	U8 TabObj3D[4]
        },
        {
            //	38: FLAG_NOTE_BOURGMESTRE (REMPLACE Clef Bourgmestre )
            29,           //	S32 Box
            0,            //	S32 BetaObj
            0,            //	S32 PtMagie
            0,            //	S32 FlagInv
            0,            //	S32 IdObj3D
            {38, 0, 0, 0} //	U8 TabObj3D[4]
        },
        {
            //	39: FLAG_PROTECTION
            16,           //	S32 Box
            0,            //	S32 BetaObj
            0,            //	S32 PtMagie
            0,            //	S32 FlagInv
            0,            //	S32 IdObj3D
            {39, 0, 0, 0} //	U8 TabObj3D[4]
        }};

U8 TabIndir[MAX_BOX_INVENTORY];

/*──────────────────────────────────────────────────────────────────────────*/
void InitInventory() {
    //		Ouais, c'est vide, mais a mon avis pas pour longtemps...

#ifdef LBA_EDITOR // dans le jeu, c'est fait par InitGameList()
    T_INV_OBJ *pt;

    //		Voila, j'avais raison...

    S32 i;

    pt = TabInv;

    for (i = 0; i < MAX_INVENTORY; i++, pt++) {
        ListVarGame[i].Value = 0; //	Security ( kill the cat... )
    }
#endif

    // init TabInv with initial values
    memcpy(TabInv, InitTabInv, sizeof(T_INV_OBJ) * MAX_INVENTORY);

    //		Je m'ecoute jamais, pourtant, je devrais ;)
}
/*──────────────────────────────────────────────────────────────────────────*/
void InitTabIndir() //	NEW
{
    T_INV_OBJ *pt;
    S32 i;
    S32 num;

    if (Planet >= 2) {
        num = NbGoldPieces;
        TabInv[FLAG_MONEY].IdObj3D = 0; // Kashes
    } else {
        num = NbZlitosPieces;
        TabInv[FLAG_MONEY].IdObj3D = 1; // Zlitos
    }

#ifdef LBA_EDITOR
    ListVarGame[FLAG_MONEY].Value = (S16)num;
#else
    ListVarGame[FLAG_MONEY] = (S16)num;
#endif

    // positionne balle de la bonne couleur dans
    // l'inventaire
    if (MagicLevel > 0) {
        TabInv[FLAG_BALLE_MAGIQUE].IdObj3D = (S16)(MagicLevel - 1);
        TabInv[FLAG_ANNEAU_FOUDRE].IdObj3D = (S16)(MagicLevel - 1);

        // Sort de foudre
        if (MagicPoint >= (MagicLevel * 20))
            TabInv[FLAG_ANNEAU_FOUDRE].FlagInv &= ~(FLAG_INV_UNUSABLE);
        else
            TabInv[FLAG_ANNEAU_FOUDRE].FlagInv |= FLAG_INV_UNUSABLE;

        // Sort de protection
        if (MagicPoint > 0)
            TabInv[FLAG_PROTECTION].FlagInv &= ~(FLAG_INV_UNUSABLE);
        else
            TabInv[FLAG_PROTECTION].FlagInv |= FLAG_INV_UNUSABLE;
    } else {
        TabInv[FLAG_BALLE_MAGIQUE].IdObj3D = 0;
        TabInv[FLAG_ANNEAU_FOUDRE].IdObj3D = 0;
        TabInv[FLAG_ANNEAU_FOUDRE].FlagInv |= FLAG_INV_UNUSABLE;
        TabInv[FLAG_PROTECTION].FlagInv |= FLAG_INV_UNUSABLE;
    }

    if (PingouinActif)
        TabInv[FLAG_MECA_PINGOUIN].FlagInv |= FLAG_INV_UNUSABLE;
    else
        TabInv[FLAG_MECA_PINGOUIN].FlagInv &= ~(FLAG_INV_UNUSABLE);

    if (TabInv[FLAG_PISTOLASER].IdObj3D != 2)
        TabInv[FLAG_PISTOLASER].FlagInv |= FLAG_INV_UNUSABLE;
    else
        TabInv[FLAG_PISTOLASER].FlagInv &= ~(FLAG_INV_UNUSABLE);

    pt = TabInv;

    for (i = 0; i < MAX_BOX_INVENTORY; i++) {
        TabIndir[i] = FLAG_DONT_USE;
    }

    for (i = 0; i < MAX_INVENTORY; i++, pt++) {
#ifdef LBA_EDITOR
        if (ListVarGame[i].Value)
#else
        if (ListVarGame[i])
#endif
        {
            TabIndir[pt->Box] = (U8)i; //	Table d'indirection
        }
    }
}
/*──────────────────────────────────────────────────────────────────────────*/
S32 Inv_ItemToUse(S32 item) {
    if (item == DPAD_ITEM_NONE)
        return DPAD_ITEM_NONE;

    InitTabIndir(); // what can be used now, as when the inventory opens

    // Twinsen doesn't have it, or its box shows another one
#ifdef LBA_EDITOR
    if (ListVarGame[item].Value <= 0)
#else
    if (ListVarGame[item] <= 0)
#endif
        return DPAD_ITEM_NONE;
    if (TabIndir[TabInv[item].Box] != item)
        return DPAD_ITEM_NONE;

    if (TabInv[item].FlagInv & FLAG_INV_UNUSABLE) {
        PlayErrorSample();
        return DPAD_ITEM_NONE;
    }
    return item;
}
/*──────────────────────────────────────────────────────────────────────────*/
#ifdef DEBUG_TOOLS
S32 TricheInventory(S32 ret) {
    U32 i;

    if (Key == K_A) //	for All objects
    {
        for (i = 0; i < MAX_BOX_INVENTORY; i++) {
#ifdef LBA_EDITOR
            ListVarGame[i].Value = 1;
#else
            ListVarGame[i] = 1;
#endif
        }

        InitTabIndir(); //	NEW

        ListArdoise[0] = 5;
        ListArdoise[1] = 7;
        ListArdoise[2] = 9;

        NbArdoise = 3;

        TakeAllDarts();
#ifdef LBA_EDITOR
        ListVarGame[FLAG_DART].Value = 3;
        ListVarGame[FLAG_MECA_PINGOUIN].Value = 9;
#else
        ListVarGame[FLAG_DART] = 3;
        ListVarGame[FLAG_MECA_PINGOUIN] = 9;
#endif
        ret = 1;
    }

    if (Key == K_F5) {
        TabInv[TabIndir[InvSelect]].IdObj3D = 0;
        ret = 1;
    }
    if (Key == K_F6) {
        TabInv[TabIndir[InvSelect]].IdObj3D = 1;
        ret = 1;
    }
    if (Key == K_F7) {
        TabInv[TabIndir[InvSelect]].IdObj3D = 2;
        ret = 1;
    }
    if (Key == K_F8) {
        TabInv[TabIndir[InvSelect]].IdObj3D = 3;
        ret = 1;
    }

    return (ret);
}
#endif
/*──────────────────────────────────────────────────────────────────────────*/

void DrawObjInventory(S32 x, S32 y, S16 *ptrobj, S32 beta, S32 lfactor, S32 zoom) {
    SetProjection(x, y, 128, lfactor, lfactor);

    SetFollowCamera(0, 0, 0, (60 * MUL_ANGLE), 0, 0, zoom);

    BodyDisplay(0, 0, 0, 0, beta, 0, ptrobj);
}
/*──────────────────────────────────────────────────────────────────────────*/
/*
void	AffMagicBar( S32 x0, S32 y0, S32 x1, S32 y1, S32 magie )
{
	S32	startx, starty	;
	S32	x, dx, dy	;

	dx = x1-x0		;
	dy = y1-y0		;

	startx = dx>>4		;	// 	1/16eme de border en X
	starty = dy>>4		;	//      1/16eme de border en y

	x = RegleTrois( x0+startx, x1-startx, MAX_MAGIC_LEVEL, MaxMagicLevel ) ;

	Rect( x0+startx, y1-starty-starty, x, y1-starty, LBAWHITE )		;

	x = RegleTrois( x0+startx, x1-startx, MAX_MAGIC_LEVEL, MyMagicLevel ) ;

	Box( x0+startx+1, y1-starty-starty+1, x, y1-starty-1, 75 )	;

	x = RegleTrois( x0+startx, x1-startx, MAX_MAGIC_LEVEL, magie );

	Line( x, y1-starty-starty-5, x, y1-starty+5, LBAWHITE )	;//Tempo
}
*/
/*──────────────────────────────────────────────────────────────────────────*/
void AffValueBar(S32 x0, S32 y0, S32 x1, S32 y1, S32 value) {
    S32 startx, starty;
    S32 x, dx, dy;

    dx = x1 - x0;
    dy = y1 - y0;

    startx = dx >> 4; // 	1/16eme de border en X
    starty = dy >> 4; //      1/16eme de border en y

    x = RegleTrois(x0 + startx, x1 - startx, INV_MAX_VALUE, value);

    Box(x0 + startx + 1, y1 - starty - starty + 1, x, y1 - starty - 1, 73); // rouge

    Rect(x0 + startx, y1 - starty - starty, x1 - startx, y1 - starty, LBAWHITE);
}
/*──────────────────────────────────────────────────────────────────────────*/
S32 S_X0, S_Y0, S_X1, S_Y1;
/*──────────────────────────────────────────────────────────────────────────*/
void SaveBackground(S32 x0, S32 y0, S32 x1, S32 y1) {
    S_X0 = x0;
    S_Y0 = y0;
    S_X1 = x1;
    S_Y1 = y1;
}
/*──────────────────────────────────────────────────────────────────────────*/
void RestoreBackground() {
    CopyBlock(S_X0, S_Y0, S_X1, S_Y1, Screen, S_X0, S_Y0, Log);
}
/*──────────────────────────────────────────────────────────────────────────*/
S32 XObj0, YObj0, XObj1, YObj1, LFactor, MemoLFactor;
/*──────────────────────────────────────────────────────────────────────────*/

/* With dpad_items on, an item on a shortcut has its mark in the top left corner of its box:
   the D-pad with that direction lit or, with the keyboard in use when the inventory opened
   or a pad button that is no direction, the key's name. */
#define DPAD_MARK_ARM 5 // a direction's length and width
#define DPAD_MARK_X 6   // from the box's corner, clear of its frame
#define DPAD_MARK_Y 6
#define DPAD_MARK_DIM (COUL_PERSO * 16 + 8) // the blue of the item's name, darker
#define DPAD_MARK_LIT LBAWHITE

static S32 s_marksForKeyboard = FALSE;

/* An arm or the middle of the cross, by its place in the 3 x 3 of them. */
static void DrawDPadPart(S32 x, S32 y, S32 col, S32 row, S32 border, S32 coul) {
    x += col * DPAD_MARK_ARM;
    y += row * DPAD_MARK_ARM;
    Box(x - border, y - border, x + DPAD_MARK_ARM - 1 + border, y + DPAD_MARK_ARM - 1 + border, coul);
}

static void DrawDPadMark(S32 x0, S32 y0, S32 x1, S32 shortcut) {
    static const U32 keys[4] = {K_GAMEPAD_DPAD_UP, K_GAMEPAD_DPAD_LEFT, K_GAMEPAD_DPAD_RIGHT, K_GAMEPAD_DPAD_DOWN};
    static const S32 parts[5][2] = {{1, 0}, {0, 1}, {2, 1}, {1, 2}, {1, 1}}; // the same four, and the middle
    const T_DEF_KEY *kbd = &DefKeys[DPAD_ITEMS_FIRST_SLOT + shortcut];
    const T_DEF_KEY *pad = &GamepadKeys[DPAD_ITEMS_FIRST_SLOT + shortcut];
    U32 kbdkey = kbd->Key1 ? kbd->Key1 : kbd->Key2;
    U32 key = pad->Key1 ? pad->Key1 : pad->Key2;
    S32 x = x0 + DPAD_MARK_X;
    S32 y = y0 + DPAD_MARK_Y;
    char name[KEY_STRING_LEN];
    S32 i, room;

    if (kbdkey AND(s_marksForKeyboard OR !key))
        key = kbdkey;
    if (!key)
        return; // the shortcut has none

    if (key >= K_GAMEPAD_DPAD_UP AND key <= K_GAMEPAD_DPAD_RIGHT) {
        for (i = 0; i < 5; i++)
            DrawDPadPart(x, y, parts[i][0], parts[i][1], 1, BLACK);
        for (i = 0; i < 5; i++)
            DrawDPadPart(x, y, parts[i][0], parts[i][1], 0,
                         i < 4 AND keys[i] == key ? DPAD_MARK_LIT : DPAD_MARK_DIM);
        return;
    }

    GetKeyText(name, key);
    room = (x1 - DPAD_MARK_X - x) / (S32)SizeChar;
    if ((S32)strlen(name) > room)
        name[room] = 0;
    CoulText(BLACK, -1);
    AffString(x + 1, y + 1, name);
    CoulText(DPAD_MARK_LIT, -1);
    AffString(x, y, name);
}
/*──────────────────────────────────────────────────────────────────────────*/

/* With UiScale the inventory is drawn whole each time, as the new menu is: the
   scene shaded under it (BufSpeak), the frames, the boxes, the name, and the
   selected box last, wherever its zoom has it. The geometry and the zoom are
   DrawOneInventory's, in the canvas's pixels. */
static S32 s_invName = -1; //	Box whose object is named, -1 none

static void Inv_BoxAt(S32 numbox, S32 *x0, S32 *y0, S32 *x1, S32 *y1) {
    *x0 = INV_START_X + INV_INTER_X + (INV_SIZEO_X + INV_INTER_X) * (numbox / INV_NBOBJ_Y);
    *y0 = INV_START_Y + INV_INTER_Y + (INV_SIZEO_Y + INV_INTER_Y) * (numbox % INV_NBOBJ_Y);
    *x1 = *x0 + INV_SIZEO_X;
    *y1 = *y0 + INV_SIZEO_Y;
}

static void Inv_DirtyAll(void) {
    S32 x0 = INV_START_X, y0 = INV_START_Y, x1 = INV_END_X, y1 = INV_NAME_Y1;
    UiRoom_ToScreen(&x0, &y0, &x1, &y1);
    BoxStaticAdd(x0, y0, x1, y1);
}

/* turned: by how much since its BetaObj; zoomed: FlagZoomed, for the box it is about */
static void Inv_DrawBox(S32 numbox, S32 x0, S32 y0, S32 x1, S32 y1, S32 coul, S32 turned, S32 lfactor, S32 zoomed) {
    const S32 numinv = TabIndir[numbox];
    const S32 number = ListVarGame[numinv];
    const S32 weapon = numinv == Weapon;
    const S32 plain = number AND zoomed < 4; //	Avec ses marques
    const S32 out = weapon AND zoomed < 2 ? 3 : 0;
    const S32 shortcut = DPadItems AND plain AND number > 0 ? DPadItems_ShortcutOf(numinv) : DPAD_ITEM_NONE;
    const CanvasClip clip;

    UiFrame_KeepCorners(x0, y0, x1, y1);
    Canvas_Box(x0, y0, x1, y1, coul);

    if (number) {
        const CanvasClip inside;
        float scale, left, top;

        ClipXMin = x0, ClipYMin = y0, ClipXMax = x1, ClipYMax = y1;
        Canvas_Fit(&scale, &left, &top);
        const ScreenClip onScreen;
        DrawObjInventory((ClipXMin + ClipXMax) >> 1, (ClipYMin + ClipYMax) >> 1,
                         (S16 *)GivePtrObjFix(TabInv[numinv].TabObj3D[TabInv[numinv].IdObj3D]),
                         TabInv[numinv].BetaObj + turned, (S32)((float)lfactor * scale + 0.5f), 15000);
    }
    UiFrame_PutCorners(x0, y0, x1, y1); //	before what is painted over the frame

    if (plain AND TabInv[numinv].FlagInv & FLAG_INV_VALUE) {
        const S32 startx = (x1 - x0) >> 4, starty = (y1 - y0) >> 4;
        const S32 x = RegleTrois(x0 + startx, x1 - startx, INV_MAX_VALUE, TabInv[numinv].PtMagie);
        if (x > x0 + startx)
            Canvas_Box(x0 + startx + 1, y1 - starty - starty + 1, x, y1 - starty - 1, 73); // rouge
    }

    for (Ink ink(x0 - out, y0 - out, x1 + out, y1 + out, zoomed == 5); ink.Pass();) {
        ClipXMin = x0, ClipYMin = y0, ClipXMax = x1, ClipYMax = y1;
        if (plain AND TabInv[numinv].FlagInv & FLAG_INV_FEWER) { // Fuel, etc.
            char string[12];
            strcpy(string, Itoa(number));
            ColorFont(LBAWHITE);
            Font(x1 - SizeFont(string), y1 - 31, string);
            ColorFont(COUL_PERSO * 16 + 12); //	64+12
        }
        if (plain AND TabInv[numinv].FlagInv & FLAG_INV_VALUE) {
            const S32 startx = (x1 - x0) >> 4, starty = (y1 - y0) >> 4;
            Rect(x0 + startx, y1 - starty - starty, x1 - startx, y1 - starty, LBAWHITE);
        }
        // Affiche 1 sprite barrant l'objet inventaire
        if (plain AND numinv != FLAG_DONT_USE AND TabInv[numinv].FlagInv & FLAG_INV_UNUSABLE)
            AffGraph(0, x0 + (x1 - x0) / 2, y0 + (y1 - y0) / 2, HQR_Get(HQRPtrSprite, SYS_SPRITE_INV));
        if (shortcut != DPAD_ITEM_NONE)
            DrawDPadMark(x0, y0, x1, shortcut);

        ClipXMin = ClipYMin = 0, ClipXMax = UiRoom_W() - 1, ClipYMax = UiRoom_H() - 1;
        if (out) {
            DrawCadre(x0 - 0, y0 - 1, x1 + 0, y1 + 1, ALL_ANGLES | CADRE_RED);
            DrawCadre(x0 - 1, y0 - 1, x1 + 1, y1 + 1, ALL_ANGLES | CADRE_RED);
            DrawCadre(x0 - 2, y0 - 1, x1 + 2, y1 + 1, ALL_ANGLES | CADRE_RED);
            DrawCadre(x0 - 2, y0 - 2, x1 + 2, y1 + 2, ALL_ANGLES | CADRE_RED);
            DrawCadre(x0 - 3, y0 - 2, x1 + 3, y1 + 2, ALL_ANGLES | CADRE_RED);
            DrawCadre(x0 - 3, y0 - 3, x1 + 3, y1 + 3, ALL_ANGLES | CADRE_RED);
        }
        DrawCadre(x0, y0, x1, y1, ALL_ANGLES | (weapon ? CADRE_RED : 0));
    }
}

static void Inv_DrawSelected(S32 x0, S32 y0, S32 x1, S32 y1) {
    Inv_DrawBox(InvSelect, x0, y0, x1, y1, InvCoul, TimerRefHR - TimerRot, LFactor, FlagZoomed);
    Inv_DirtyAll();
    BoxUpdate();
}

/* The explanation is over and its text stays while the object goes back over it:
   into the frame with it, which Screen then keeps without the object. */
static void Inv_KeepExplanation(void) {
    S32 x0 = OldX0, y0 = OldY0, x1 = OldX1, y1 = OldY1;
    UiRoom_ToScreen(&x0, &y0, &x1, &y1);
    CopyBlock(x0, y0, x1, y1, BufSpeak, x0, y0, Log);
    Canvas_Sink(INV_START_X + 1, INV_START_Y + 1, INV_END_X - 1, INV_END_Y - 1);
    Canvas_Mark();
}

/* All of it, the selected box where its zoom has it now. */
static void Inv_DrawAll(S32 x0, S32 y0, S32 x1, S32 y1) {
    S32 n, bx0, by0, bx1, by1;

    //	turns over its explanation, once drawn where it stays
    if (FlagZoomed == 5 AND x0 == OldX0 AND y0 == OldY0 AND x1 == OldX1 AND y1 == OldY1) {
        Inv_DrawSelected(x0, y0, x1, y1);
        return;
    }
    if (FlagZoomed >= 6) {
        Canvas_ForgetSinceMark();
        CopyScreen(Screen, Log);
        Inv_DrawSelected(x0, y0, x1, y1);
        return;
    }

    Canvas_BeginFrame();
    CopyScreen(BufSpeak, Log);
    {
        const CanvasClip clip;
        UiFrame_Draw(INV_START_X, INV_START_Y, INV_END_X, INV_END_Y, false);
        UiFrame_Draw(INV_NAME_X0, INV_NAME_Y0, INV_NAME_X1, INV_NAME_Y1, false);
    }

    for (n = 0; n < MAX_BOX_INVENTORY AND FlagZoomed < 4; n++) { //	alone when explained
        if (n == InvSelect)
            continue;
        Inv_BoxAt(n, &bx0, &by0, &bx1, &by1);
        Inv_DrawBox(n, bx0, by0, bx1, by1, 0, 0, 200, 0);
    }

    if (s_invName != -1) {
        const CanvasClip clip;
        const S32 i = TabIndir[s_invName]; // Indirection
        GetMultiText(100 + TabInv[i].TabObj3D[TabInv[i].IdObj3D], String);
        const S32 x = ((INV_NAME_X0 + 8 + INV_NAME_X1 - 8) / 2) - SizeFont(String) / 2;
        for (Ink ink(INV_NAME_X0 + 1, INV_NAME_Y0 + 1, INV_NAME_X1 - 1, INV_NAME_Y1 - 1); ink.Pass();) {
            ColorFont(BLACK);
            Font(x + 2, INV_NAME_Y0 + 2 + 4, String);
            ColorFont(COUL_PERSO * 16 + 12);
            Font(x, INV_NAME_Y0 + 2, String);
        }
    }

    if (FlagZoomed >= 2)
        Canvas_Sink(x0, y0, x1, y1);
    Inv_DrawSelected(x0, y0, x1, y1);
}

U32 DrawOneInventory(S32 numbox) {
    S32 x, y, x0, y0, x1, y1;
    S16 *ptrobj;
    S32 coul = 0, step;
    S32 beta;
    S32 flagshade = FALSE;
    S32 numinv;
    U32 flags = ALL_ANGLES;

    numinv = TabIndir[numbox];

    //----- Position de depart dans la grille

    x0 = INV_START_X + INV_INTER_X + (INV_SIZEO_X + INV_INTER_X) * (numbox / INV_NBOBJ_Y);
    y0 = INV_START_Y + INV_INTER_Y + (INV_SIZEO_Y + INV_INTER_Y) * (numbox % INV_NBOBJ_Y);

    x1 = x0 + INV_SIZEO_X;
    y1 = y0 + INV_SIZEO_Y;

    LFactor = 200;

    //----- Zoom en cours...
    if (FlagZoomed == 2) //	En cours
    {
        step = TimerRefHR - MemoTimerZoom;

        if (step >= TIME_ZOOM) //	Bound
        {
            FlagZoomed = 3; // Avoid size computing
        } else {
            x0 = RegleTrois(x0, INV_ZOOM_X0, TIME_ZOOM, step);
            y0 = RegleTrois(y0, INV_ZOOM_Y0, TIME_ZOOM, step);

            x1 = RegleTrois(x1, INV_ZOOM_X1, TIME_ZOOM, step);
            y1 = RegleTrois(y1, INV_ZOOM_Y1, TIME_ZOOM, step);

            LFactor = RegleTrois(200, 580, TIME_ZOOM, step);
        }
    }
    //----- Explain Zoom retour a ta place...
    if (FlagZoomed == 6) {
        step = TimerRefHR - MemoTimerZoom;

        if (step > TIME_ZOOM) //	Bound
        {
            FlagZoomed = 7;
        } else {
            x0 = RegleTrois(XObj0, x0, TIME_ZOOM, step);
            y0 = RegleTrois(YObj0, y0, TIME_ZOOM, step);
            x1 = RegleTrois(XObj1, x1, TIME_ZOOM, step);
            y1 = RegleTrois(YObj1, y1, TIME_ZOOM, step);
            LFactor = RegleTrois(MemoLFactor, 200, TIME_ZOOM, step);
        }
    }
    //----- Explain Zoom en cours...
    if (FlagZoomed == 4) //	En cours ou Stop
    {                    //	Compilo put Direct Value

        x0 = INV_START_X + INV_INTER_X + (INV_SIZEO_X + INV_INTER_X) * (15 / INV_NBOBJ_Y);
        y0 = INV_START_Y + INV_INTER_Y + (INV_SIZEO_Y + INV_INTER_Y) * (15 % INV_NBOBJ_Y);

        x1 = x0 + INV_SIZEO_X;
        y1 = y0 + INV_SIZEO_Y;

        step = TimerRefHR - MemoTimerZoom;

        if (step > TIME_ZOOM) //	Bound
        {
            XObj0 = x0;
            YObj0 = y0;
            XObj1 = x1;
            YObj1 = y1;
            MemoLFactor = LFactor;
            FlagZoomed = 5;
        } else {
            x0 = RegleTrois(XObj0, x0, TIME_ZOOM, step);
            y0 = RegleTrois(YObj0, y0, TIME_ZOOM, step);
            x1 = RegleTrois(XObj1, x1, TIME_ZOOM, step);
            y1 = RegleTrois(YObj1, y1, TIME_ZOOM, step);
            LFactor = RegleTrois(MemoLFactor, 200, TIME_ZOOM, step);
        }
    }
    if (FlagZoomed == 5) //	En cours ou Stop
    {                    //	Compilo put Direct Value

        x0 = INV_START_X + INV_INTER_X + (INV_SIZEO_X + INV_INTER_X) * (15 / INV_NBOBJ_Y);
        y0 = INV_START_Y + INV_INTER_Y + (INV_SIZEO_Y + INV_INTER_Y) * (15 % INV_NBOBJ_Y);

        x1 = x0 + INV_SIZEO_X;
        y1 = y0 + INV_SIZEO_Y;
    }

    //----- No else please...
    if (FlagZoomed == 3) //	Zoomed fix
    {
        x0 = INV_ZOOM_X0;
        y0 = INV_ZOOM_Y0;
        x1 = INV_ZOOM_X1;
        y1 = INV_ZOOM_Y1;
        LFactor = 580;
    }

    x = (x0 + x1) >> 1;
    y = (y0 + y1) >> 1;

    if (Canvas_ScalesUi()) {
        if (numbox == InvSelect) //	the others are drawn with it
            Inv_DrawAll(x0, y0, x1, y1);
        OldX0 = x0;
        OldY0 = y0;
        OldX1 = x1;
        OldY1 = y1;
        return (ListVarGame[numinv]);
    }

    if (numbox == InvSelect)
        coul = InvCoul;

    if (FlagZoomed >= 2) {
        SaveBackground(x0, y0, x1, y1);
    }

    SetClip(x0, y0, x1, y1);

    //	if( !flagshade )
    {
        DrawCadreBox(x0, y0, x1, y1, coul);
    }

#ifdef LBA_EDITOR
    if (ListVarGame[numinv].Value)
#else
    if (ListVarGame[numinv])
#endif
    {
        // Definit si la box est shadée      *
        if ((FlagZoomed < 4) AND(numinv != FLAG_DONT_USE) // protection
            AND(TabInv[numinv].FlagInv & FLAG_INV_UNUSABLE)) {
            flagshade = TRUE;
        }

        ptrobj = (S16 *)GivePtrObjFix(TabInv[numinv].TabObj3D[TabInv[numinv].IdObj3D]);

        beta = TabInv[numinv].BetaObj + (TimerRefHR - TimerRot);

        DrawObjInventory(x, y, ptrobj, beta, LFactor, 15000);

        if ((TabInv[numinv].FlagInv & FLAG_INV_FEWER) // Fuel, etc.
            AND(FlagZoomed < 4)) {
            S32 xt;
            char string[10];

            ColorFont(LBAWHITE);
#ifdef LBA_EDITOR
            strcpy(string, Itoa(ListVarGame[numinv].Value));
#else
            strcpy(string, Itoa(ListVarGame[numinv]));
#endif
            xt = x1 - SizeFont(string);

            Font(xt, y1 - 31, string);
            ColorFont(COUL_PERSO * 16 + 12); //	64+12
        }

        /*		if ( TabInv[numinv].PtMagie )//	It's Magic !
		{
			AffMagicBar( x0, y0, x1, y1, TabInv[numinv].PtMagie);
		}
*/
        if ((TabInv[numinv].FlagInv & FLAG_INV_VALUE)
                AND(FlagZoomed < 4)) {
            AffValueBar(x0, y0, x1, y1, TabInv[numinv].PtMagie);
        }
    }

    if (flagshade) // Objet Inutilisable
    {
        //		DrawCadreShade( x0, y0, x1, y1, SHADE_INVENT_LVL ) 	;

        // Affiche 1 sprite barrant l'objet inventaire
        AffGraph(0, x0 + (x1 - x0) / 2, y0 + (y1 - y0) / 2, HQR_Get(HQRPtrSprite, SYS_SPRITE_INV));
    }

#ifdef LBA_EDITOR
    if (DPadItems AND(FlagZoomed < 4) AND(ListVarGame[numinv].Value > 0)) {
#else
    if (DPadItems AND(FlagZoomed < 4) AND(ListVarGame[numinv] > 0)) {
#endif
        S32 shortcut = DPadItems_ShortcutOf(numinv);
        if (shortcut != DPAD_ITEM_NONE)
            DrawDPadMark(x0, y0, x1, shortcut);
    }

    if (numinv == Weapon)
        flags |= CADRE_RED;

    flags |= BACKUP_ANGLES;

    DrawCadre(x0, y0, x1, y1, flags);

    if ((numinv == Weapon) AND(FlagZoomed < 2)) {
        SetClip(x0 - 3, y0 - 3, x1 + 3, y1 + 3);

        DrawCadre(x0 - 0, y0 - 1, x1 + 0, y1 + 1, ALL_ANGLES | CADRE_RED);
        DrawCadre(x0 - 1, y0 - 1, x1 + 1, y1 + 1, ALL_ANGLES | CADRE_RED);
        DrawCadre(x0 - 2, y0 - 1, x1 + 2, y1 + 1, ALL_ANGLES | CADRE_RED);
        DrawCadre(x0 - 2, y0 - 2, x1 + 2, y1 + 2, ALL_ANGLES | CADRE_RED);
        DrawCadre(x0 - 3, y0 - 2, x1 + 3, y1 + 2, ALL_ANGLES | CADRE_RED);
        DrawCadre(x0 - 3, y0 - 3, x1 + 3, y1 + 3, ALL_ANGLES | CADRE_RED);

        DrawCadre(x0, y0, x1, y1, flags);

        x0 -= 3;
        y0 -= 3;
        x1 += 3;
        y1 += 3;
    } else
        DrawCadre(x0, y0, x1, y1, flags);

    if (FlagZoomed >= 2) {
        if (x0 < OldX0)
            OldX0 = x0;
        if (y0 < OldY0)
            OldY0 = y0;
        if (x1 > OldX1)
            OldX1 = x1;
        if (y1 > OldY1)
            OldY1 = y1;
    }

    BoxStaticAdd(OldX0, OldY0, OldX1, OldY1);
    BoxUpdate();

    if (FlagZoomed >= 2) {
        RestoreBackground();
    }

    OldX0 = x0;
    OldY0 = y0;
    OldX1 = x1;
    OldY1 = y1;

    UnsetClip();

#ifdef LBA_EDITOR
    return (ListVarGame[numinv].Value);
#else
    return (ListVarGame[numinv]);
#endif
}
/*──────────────────────────────────────────────────────────────────────────*/
void DrawInventoryScreen() {
    S32 n;

    if (Canvas_ScalesUi()) {
        TimerRot = TimerRefHR;
        DrawOneInventory(InvSelect);
        return;
    }

    //----- Avoid Flash ( compilator put direct value )
    OldX0 = INV_START_X + INV_INTER_X + (INV_SIZEO_X + INV_INTER_X) * (0 / INV_NBOBJ_Y);
    OldY0 = INV_START_Y + INV_INTER_Y + (INV_SIZEO_Y + INV_INTER_Y) * (0 % INV_NBOBJ_Y);

    OldX1 = OldX0 + INV_SIZEO_X;
    OldY1 = OldY0 + INV_SIZEO_Y;
    //-----

    for (n = 0; n < MAX_BOX_INVENTORY; n++) {
        TimerRot = TimerRefHR;

        DrawOneInventory(n);
    }
}
/*──────────────────────────────────────────────────────────────────────────*/
void OpenInventory() {
    S32 x0, y0, x1, y1;
    S32 savetimer, step;

    x0 = INV_START_X;
    y0 = INV_START_Y;
    x1 = INV_START_X + 16;
    y1 = INV_START_Y + 16;

    ManageTime();
    savetimer = TimerRefHR;

    while (x1 != INV_END_X) // Boucle Optimisable Si Necessaire...
    {
        ManageTime();
        step = TimerRefHR - savetimer;

        x1 = BoundRegleTrois(INV_START_X + 16, INV_END_X, 15 * 20, step);
        y1 = BoundRegleTrois(INV_START_Y + 16, INV_END_Y, 15 * 20, step);

        if (Canvas_ScalesUi()) {
            const CanvasClip clip;
            Canvas_BeginFrame();
            CopyScreen(Screen, Log);
            UiFrame_Draw(x0, y0, x1, y1, false);
            Inv_DirtyAll();
            BoxUpdate();
            continue;
        }

        DrawCadre(x0, y0, x1, y1, ALL_ANGLES | BACKUP_ANGLES);

        //------------- Display new position on Phys
        BoxMovingAdd(x0, y0, x1, y0 + 6);
        BoxMovingAdd(x0, y1 - 6, x1, y1);
        BoxMovingAdd(x0, y0 + 7, x0, y1 - 7);
        BoxMovingAdd(x1, y0 + 7, x1, y1 - 7);

        BoxUpdate();
    }

    CopyScreen(Screen, Log);

    if (Canvas_ScalesUi()) {
        const CanvasClip clip;
        UiFrame_KeepCorners(INV_START_X, INV_START_Y, INV_END_X, INV_END_Y);
        UiFrame_Shade(INV_START_X, INV_START_Y, INV_END_X, INV_END_Y, SHADE_INVENT_LVL);
        UiFrame_PutCorners(INV_START_X, INV_START_Y, INV_END_X, INV_END_Y);
        UiFrame_KeepCorners(INV_NAME_X0, INV_NAME_Y0, INV_NAME_X1, INV_NAME_Y1);
        UiFrame_Shade(INV_NAME_X0, INV_NAME_Y0, INV_NAME_X1, INV_NAME_Y1, SHADE_INVENT_LVL);
        UiFrame_PutCorners(INV_NAME_X0, INV_NAME_Y0, INV_NAME_X1, INV_NAME_Y1);
        CopyScreen(Log, BufSpeak);
        s_invName = -1;
        DrawInventoryScreen();
        return;
    }

    //	Shade All Inventory
    BackupAngles(INV_START_X, INV_START_Y, INV_END_X, INV_END_Y);
    ShadeBoxBlk(INV_START_X + 1, INV_START_Y + 1, INV_END_X - 1, INV_END_Y - 1, SHADE_INVENT_LVL);
    DrawCadre(INV_START_X, INV_START_Y, INV_END_X, INV_END_Y, ALL_ANGLES);
    RestoreAngles(INV_START_X, INV_START_Y, INV_END_X, INV_END_Y);

    //	Shade Message
    BackupAngles(INV_NAME_X0, INV_NAME_Y0, INV_NAME_X1, INV_NAME_Y1);
    ShadeBoxBlk(INV_NAME_X0, INV_NAME_Y0, INV_NAME_X1, INV_NAME_Y1, SHADE_INVENT_LVL);
    DrawCadre(INV_NAME_X0, INV_NAME_Y0, INV_NAME_X1, INV_NAME_Y1, ALL_ANGLES);
    RestoreAngles(INV_NAME_X0, INV_NAME_Y0, INV_NAME_X1, INV_NAME_Y1);

    CopyScreen(Log, Screen); // Before Draw
    CopyScreen(Log, BufSpeak);

    BoxStaticFullflip();

    DrawInventoryScreen();

    CopyScreen(Log, Screen); // After Draw
}
/*──────────────────────────────────────────────────────────────────────────*/

void EmptyBlockInventory() {
    S32 x0, y0, x1, y1;

    if (Canvas_ScalesUi())
        return; //	a zoomed box is not drawn at its place

    x0 = INV_START_X + INV_INTER_X + (INV_SIZEO_X + INV_INTER_X) * (InvSelect / INV_NBOBJ_Y);
    y0 = INV_START_Y + INV_INTER_Y + (INV_SIZEO_Y + INV_INTER_Y) * (InvSelect % INV_NBOBJ_Y);

    x1 = x0 + INV_SIZEO_X;
    y1 = y0 + INV_SIZEO_Y;

    if (TabIndir[InvSelect] == Weapon) {
        x0 -= 3;
        y0 -= 3;
        x1 += 3;
        y1 += 3;

        OldX0 = x0;
        OldY0 = y0;
        OldX1 = x1;
        OldY1 = y1;
    }

    CopyBlock(x0, y0, x1, y1, BufSpeak, x0, y0, Screen);

    CopyBlock(x0, y0, x1, y1, BufSpeak, x0, y0, Log);
}
/*──────────────────────────────────────────────────────────────────────────*/
void RestoreInventoryScreen() {
    if (Canvas_ScalesUi()) {
        DrawOneInventory(InvSelect);
        return;
    }

    CopyScreen(BufSpeak, Log);
    CopyScreen(BufSpeak, Screen);

    DrawOneInventory(InvSelect);

    BoxStaticAdd(INV_START_X, INV_START_Y, INV_END_X, INV_END_Y);
}
/*──────────────────────────────────────────────────────────────────────────*/
void AffObjName(S32 num) {
    S32 x, dx, t, i;

    if (Canvas_ScalesUi()) {
        s_invName = num; //	drawn with the rest
        return;
    }

    CopyBlock(INV_NAME_X0, INV_NAME_Y0, INV_NAME_X1, INV_NAME_Y1,
              BufSpeak, INV_NAME_X0, INV_NAME_Y0, Screen);
    CopyBlock(INV_NAME_X0, INV_NAME_Y0, INV_NAME_X1, INV_NAME_Y1,
              BufSpeak, INV_NAME_X0, INV_NAME_Y0, Log);

    if (num != -1) {
        i = TabIndir[num]; // Indirection
        t = TabInv[i].TabObj3D[TabInv[i].IdObj3D];
        GetMultiText(100 + t, String);
        dx = SizeFont(String);
        x = ((INV_NAME_X0 + 8 + INV_NAME_X1 - 8) / 2) - dx / 2;
        ColorFont(BLACK);
        Font(x + 2, INV_NAME_Y0 + 2 + 4, String);
        ColorFont(COUL_PERSO * 16 + 12);
        Font(x, INV_NAME_Y0 + 2, String);
    }

    BoxStaticAdd(INV_NAME_X0, INV_NAME_Y0, INV_NAME_X1, INV_NAME_Y1);
    BoxUpdate();
}

/*──────────────────────────────────────────────────────────────────────────*/
void CheckProtoPack(void) {
    T_MENU_COMP *ptrmcomp = &ListMenuComp[ListComportement[C_PROTOPACK].Menu];

    // Magouille ProtoPack/SuperJetPack
    if (TabInv[FLAG_PROTOPACK].IdObj3D == 1) {
        ptrmcomp->NbComps = 2; // On a le SuperJetPack
    } else {
        ptrmcomp->NbComps = 1; // On n'a pas le SuperJetPack
    }
}
/*──────────────────────────────────────────────────────────────────────────*/
U32 NextBox = 0;

/* Harness capture state — see Inv_RequestCapture() in INVENT.H.  When the path
   is non-empty, the next MenuInventory() call captures the rendered framebuffer
   to that path after the wheel settles, then disarms.  The countdown picks a
   frame past the first-iteration setup (CopyScreen Log->Screen on flagname=1)
   but well before TIME_BEFORE_ZOOM (1000 ms) kicks in any per-item animation,
   so the captured frame is the wheel in its base state on the default
   selection -- the deterministic shot regression goldens want. */
static char s_inv_capture_path[ADELINE_MAX_PATH] = "";
static int s_inv_capture_countdown = 0;

void Inv_RequestCapture(const char *path) {
    if (!path || !path[0]) {
        s_inv_capture_path[0] = '\0';
        s_inv_capture_countdown = 0;
        return;
    }
    strncpy(s_inv_capture_path, path, ADELINE_MAX_PATH - 1);
    s_inv_capture_path[ADELINE_MAX_PATH - 1] = '\0';
    s_inv_capture_countdown = 5; /* iterations to advance before the capture */
}

/* Under a GPU renderer the plate goes into Log only where the inventory draws
   over it, the wheel and the name box: elsewhere Log keeps what it held --
   index 0 where the scene lives in the target, the HUD -- so the frozen scene
   round the wheel keeps its actors, as the software path has them. Screen takes
   Log's pixels there, since OpenInventory copies the whole of Screen into Log. */
static void Inv_PlateInsideOnly(void) {
    const S32 w = (S32)ModeDesiredX, h = (S32)ModeDesiredY;
    S32 wx0 = INV_START_X, wy0 = INV_START_Y, wx1 = INV_END_X, wy1 = INV_END_Y;
    S32 nx0 = INV_NAME_X0, ny0 = INV_NAME_Y0, nx1 = INV_NAME_X1, ny1 = INV_NAME_Y1;
    UiRoom_ToScreen(&wx0, &wy0, &wx1, &wy1);
    UiRoom_ToScreen(&nx0, &ny0, &nx1, &ny1);
    U8 *scr = (U8 *)Screen;
    const U8 *log = (const U8 *)Log;
    for (S32 y = 0; y < h; y++) {
        const S32 row = y * w;
        for (S32 x = 0; x < w; x++) {
            const S32 inWheel = x >= wx0 && x <= wx1 && y >= wy0 && y <= wy1;
            const S32 inName = x >= nx0 && x <= nx1 && y >= ny0 && y <= ny1;
            if (!inWheel && !inName) {
                scr[row + x] = log[row + x];
            }
        }
    }
}

/* Put the item under the cursor on the shortcut just pressed, or take it off (DPADITEMS.H),
   and redraw its box and that of the item that had the shortcut. */
static void GiveShortcut(S32 shortcut) {
    S32 item = TabIndir[InvSelect];
    S32 had = DPadItem[shortcut];

#ifdef LBA_EDITOR
    if (ListVarGame[item].Value <= 0)
#else
    if (ListVarGame[item] <= 0)
#endif
    {
        PlayErrorSample();
        return;
    }

    DPadItems_Give(shortcut, item, Record_IsReplaying());

    // It keeps the angle it has turned to, and starts from its box again
    TabInv[item].BetaObj += (TimerRefHR - TimerRot);
    TimerRot = TimerRefHR;
    FlagZoomed = 0;

    // Its own box first, which is empty while the item is zoomed, and all of them shown at once
    Inv_DirtyAll();
    DrawOneInventory(InvSelect);
    if (had != DPAD_ITEM_NONE AND had != item)
        DrawOneInventory(TabInv[had].Box);
}

void MenuInventory(U32 tempo) {
    const UiScaleHold held;
    if (Control_IsVerbose())
        fprintf(stderr, "[control] modal: MenuInventory (tempo=%u, DemoSlide=%d) -- "
                        "blocks the loop until dismissed/auto-advanced\n",
                tempo, (int)DemoSlide);
    S32 flag = 1, t, i;
    S32 flagname = 1;
    S32 oldselect;
    S32 memoalphalight, memobetalight;
    U32 timerzoom;
    U32 timerslide; // Demo Slide Show
    U32 myinput = Input;
    S32 flagproto = FALSE;
    U8 memobulle;

    // au cas ou l'on soit appelé pendant un eclair
    Palette(PtrPal);

    if (Comportement == C_PROTOPACK OR Comportement == C_JETPACK) {
#ifdef LBA_EDITOR
        HQ_StopOneSample(NUM_SAMPLE(COMMON_NUM_DEF, SAMPLE_PROTOPACK));
#else
        HQ_StopOneSample(SAMPLE_PROTOPACK);
#endif
        ListObjet[NUM_PERSO].SampleAlways = 0;

        // pour pouvoir restaurer anim marche protopack
#ifdef LBA_EDITOR
        if (!strcasecmp(ListObjet[NUM_PERSO].StringAnim, GEN_ANIM_MARCHE))
#else
        if (ListObjet[NUM_PERSO].GenAnim == GEN_ANIM_MARCHE)
#endif
        {
            flagproto = TRUE;
        }
    }

    InitTabIndir();

    timerslide = TimerRefHR + tempo;

    MemoClipWindow();
    UnsetClipWindow();

    SetPosCamera(0, 0, 0);
    SetAngleCamera(0, 0, 0);

    FlagZoomed = 0;
    timerzoom = TimerRefHR;

    SaveCamera();

    memoalphalight = AlphaLight;
    memobetalight = BetaLight;

    // Valeurs choisies arbitrairement
    SetLightVector(OBJ_ALPHA_LIGHT, OBJ_BETA_LIGHT, 0);

    InvCoul = COUL_SELECT_MENU;

    /* Harness capture pre-arm.  Two things normally come from the prior frame's
       render but aren't there yet on the first tick after --load:

         * PtrMap/ObjPtrMap -- OpenInventory drills into BodyDisplay ->
           Filler_Texture for each owned item, which dereferences PtrMap.  The
           original code re-sets these at line 1102 below; that's late.  Hoist.

         * The Screen framebuffer behind the wheel -- normal callers see the
           live scene because the prior tick's AffScene rendered it.  Without a
           prior frame, Screen has stale or zeroed bytes, and the captured
           PNG shows un-rendered stripes around the wheel.  Run one AffScene
           pass here (NO_FLIP -- we want pixels in Screen, not a BoxBlit) so
           the wheel composites over the proper background, matching what a
           player presses-inventory-mid-game would see.

       Both are conditional on the capture being armed; normal callers see no
       behaviour change. */
    if (s_inv_capture_path[0]) {
        /* Match the normal in-game caller's pre-MenuInventory setup
           (PERSO.CPP:1045-1048): StopSpeak terminates any active speech
           so its overlay doesn't bleed.  Under null sound this is a no-op;
           added for symmetry with the menu-options sweep finding so the
           verb's frame matches what a player pressing inventory mid-game
           sees regardless of pre-load state. */
        StopSpeak();
        PtrMap = ObjPtrMap = BufferTexture;
        RepMask = 0xFFFF;
        if (Console_GetCaptureBlackBg()) {
            /* Cleanroom golden — wheel composites over solid black, not
               the live scene.  Both Log and Screen because the wheel's
               draw path touches both; whichever the capture ends up
               reading is guaranteed scene-free. */
            memset(Log, 0, (size_t)ModeDesiredX * (size_t)ModeDesiredY);
            memset(Screen, 0, (size_t)ModeDesiredX * (size_t)ModeDesiredY);
        } else {
            AffScene(AFF_ALL_NO_FLIP);
        }
    }

    /* The inventory is a full-2D modal: on a GPU backend the present
       composite would leave Log's palette index 0 transparent and the 3D
       island would show through the slot squares the original draws as
       opaque black (the software present always mapped index 0 black), and
       the wheel's shade would have no scene in Log to darken. The scene
       itself goes into Log and Screen, so the wheel shades it, actors
       included, and its blacks stay black, as on software. When no copy can
       be made, pin the wheel rectangle as an opaque-overlay region and build
       the plate below instead; outside the wheel the frozen 3D scene shows. */
    const S32 flattened = GpuRenderer_IsActive() && !(s_inv_capture_path[0] && Console_GetCaptureBlackBg()) &&
                          GpuRenderer_FlattenScene(Log, Screen, (U32)ModeDesiredX, (U32)ModeDesiredY);
    if (!flattened) {
        S32 ox0 = INV_START_X + 1, oy0 = INV_START_Y + 1, ox1 = INV_END_X - 1, oy1 = INV_END_Y - 1;
        UiRoom_ToScreen(&ox0, &oy0, &ox1, &oy1);
        GpuRenderer_SetOverlayOpaqueRect(ox0, oy0, ox1, oy1);
    }

    /* Screen plate under a GPU backend: AFF_ALL ends with CopyScreen(Log,
       Screen) while Log is cleared for the FBO composite, so Screen holds
       zeros. OpenInventory's CopyScreen(Screen, Log) would then feed
       ShadeBoxBlk empty indices and the wheel would darken to a flat shade
       instead of the scene. Rebuild the plate once here (after any capture
       pre-arm AffScene, which has the same hole): terrain for the exterior,
       room for the interior — AFF_ALL no longer builds the interior one,
       DrawOverBrick's front-wall re-blits being FBO quads now. Skipped for
       the cleanroom --black-bg golden, which must stay scene-free. Interior
       with the flag off keeps the plate AFF_ALL copied out of Log. The plate
       is lit with the island's light, not the inventory's set above, and goes
       into Log at once, so the open animation shows the scene inside its
       growing frame as software does rather than the pinned rect's black. */
    if (!flattened && GpuRenderer_IsActive() && !(s_inv_capture_path[0] && Console_GetCaptureBlackBg())) {
        if (CubeMode == CUBE_EXTERIEUR || GpuRenderer_IsSceneInterior()) {
            /* (the plate draws with the terrain's or the room's textures and
               leaves them current: the slots' bodies are drawn with the
               bodies' page, the one "Init Textures" below sets) */
            AlphaLight = memoalphalight;
            BetaLight = memobetalight;
            if (CubeMode == CUBE_EXTERIEUR)
                AffGrilleExt_BuildScreenPlate();
            else
                AffGrille_BuildScreenPlate();
            PtrMap = ObjPtrMap = BufferTexture;
            RepMask = 0xFFFF;
            SetLightVector(OBJ_ALPHA_LIGHT, OBJ_BETA_LIGHT, 0);
            Inv_PlateInsideOnly();
            CopyScreen(Screen, Log);
        }
    }

    s_marksForKeyboard = LastInputWasKeyboard;

    OpenInventory(); // draw all

    InitDial(2); // game divers txt

    ColorFont(COUL_PERSO * 16 + 12); //	64+12

    // Init Textures
    PtrMap = ObjPtrMap = BufferTexture;
    RepMask = 0xFFFF;

    DoTextureAnimation(); // pour initialiser l'affaire

    InitWaitNoInput(I_INVENTORY | I_RETURN | I_MENUS); // fait dans la boucle du jeu
    InitWaitNoKey();

    /* OpenInventory above runs the wheel's open animation, which under fixed-dt
       steps the virtual clock by ~600 ms via BoxBlit's present hook (#172) before
       the loop is reached.  For the harness capture path, that means tempo-based
       exit doesn't work -- we extend the budget here so the capture hook gets a
       few loop iterations before timerslide.  Existing callers (GERELIFE:276
       passes tempo=4000) are unaffected. */
    if (s_inv_capture_path[0] && tempo && timerslide < TimerRefHR + 1000)
        timerslide = TimerRefHR + 1000;

    while (MyKey != K_ESC AND !(Input & I_MENUS)
                        AND(!tempo OR TimerRefHR <= timerslide)) {
        U32 navigation = 0;
        ManageTime();

#ifdef DEBUG_TOOLS
        CheckSaveLogPcx(PtrPalNormal);
#endif

        DoTextureAnimation();

        oldselect = InvSelect;

        if (!flag) {
            MyGetInput();

            myinput = Input;
            navigation = MenuInput_Get();

            if ((myinput & I_FIRE) || navigation) {
                flag = 1;
            }
        } else {
            myinput = 0;
            MyGetInput();
            if (!(Input & I_FIRE) && !MenuInput_Held())
                flag = 0;
        }

        if ((MyKey == K_ESC) OR(myinput & (I_INVENTORY | I_MENUS))) {
            break;
        }

        /* The weapon button does nothing else in here, and while it is held a direction moves
           nothing: with dpad_items on, it and a shortcut's key put the item under the cursor
           on that shortcut. */
        if ((Input & I_THROW) AND(FlagZoomed < 4)) {
            S32 shortcut = DPadItems_Pressed();
            if (shortcut != DPAD_ITEM_NONE) {
                GiveShortcut(shortcut);
                navigation = 0;
                flagname = 1;
            }
        }

        if ((FlagZoomed != 4) AND(FlagZoomed != 6)) {
            if (navigation & MENU_INPUT_DOWN) {
                InvSelect++;
                if (InvSelect >= MAX_BOX_INVENTORY)
                    InvSelect = 0;
                flagname = 1;
            }

            if (navigation & MENU_INPUT_UP) {
                InvSelect--;
                if (InvSelect < 0)
                    InvSelect = MAX_BOX_INVENTORY - 1;
                flagname = 1;
            }

            if (navigation & MENU_INPUT_LEFT) {
                InvSelect -= INV_NBOBJ_Y;
                if (InvSelect < 0)
                    InvSelect = MAX_BOX_INVENTORY + InvSelect;
                flagname = 1;
            }

            if (navigation & MENU_INPUT_RIGHT) {
                InvSelect += INV_NBOBJ_Y;
                if (InvSelect >= MAX_BOX_INVENTORY)
                    InvSelect = InvSelect - MAX_BOX_INVENTORY;
                flagname = 1;
            }
        }
        //-------------
        if ((Input & I_HELP)
                AND(FlagZoomed < 4)) {
            InitWaitNoInput(I_HELP);
#ifdef LBA_EDITOR
            if (ListVarGame[TabIndir[InvSelect]].Value <= 0)
#else
            if (ListVarGame[TabIndir[InvSelect]] <= 0)
#endif
            {
                PlayErrorSample();
            } else {
                RestoreInventoryScreen();
                XObj0 = OldX0;
                YObj0 = OldY0;
                XObj1 = OldX1;
                YObj1 = OldY1;
                MemoLFactor = LFactor;

                FlagZoomed = 4; // Go to left corner
                MemoTimerZoom = TimerRefHR;
                timerzoom = TimerRefHR;
            }
        }

        if (FlagZoomed == 5) // Fix in up center
        {
            AffObjName(InvSelect);

            CopyScreen(ScreenAux, Screen); // Because Dial do a BackupScreen
            i = TabIndir[InvSelect];       // Indirection
            t = TabInv[i].TabObj3D[TabInv[i].IdObj3D];

            NumObjDial = 0; //	Twinsen
            BoxReset();
            memobulle = Bulle;
            Bulle = 0;
            Dial(200 + t, 0);
            Bulle = memobulle;
            if (Canvas_ScalesUi())
                Inv_KeepExplanation();
            CopyScreen(Log, Screen);
            MemoTimerZoom = TimerRefHR;
            timerzoom = TimerRefHR;
            FlagZoomed = 6; // Return panier
        }

        if (FlagZoomed == 7) // Fix at is own place
        {
            TabInv[TabIndir[InvSelect]].BetaObj += (TimerRefHR - TimerRot);
            TimerRot = TimerRefHR;
            FlagZoomed = 0; // for DrawInvScr()
            BoxReset();

            RestoreInventoryScreen();

            DrawInventoryScreen();

            CopyScreen(Log, Screen);
            MemoTimerZoom = TimerRefHR;
            timerzoom = TimerRefHR;
            flagname = 1;
        }
//-------------
#ifdef DEBUG_TOOLS
        flagname = TricheInventory(flagname);
#endif

        if (flagname) //	New object selected
        {
            FlagZoomed = 0; // Alt Zoom
            if (oldselect != InvSelect)
                DrawOneInventory(oldselect);

            CopyScreen(Log, Screen);

            if (oldselect != InvSelect) {
#ifdef LBA_EDITOR
                if (ListVarGame[TabIndir[oldselect]].Value > 0)
#else
                if (ListVarGame[TabIndir[oldselect]] > 0)
#endif
                {
                    TabInv[TabIndir[oldselect]].BetaObj += (TimerRefHR - TimerRot);
                }
            }
#ifdef LBA_EDITOR
            if ((ListVarGame[TabIndir[InvSelect]].Value > 0))
#else
            if ((ListVarGame[TabIndir[InvSelect]] > 0))
#endif
            {
                AffObjName(InvSelect);

                if (!(TabInv[TabIndir[InvSelect]].FlagInv & FLAG_INV_UNUSABLE)) {
                    timerzoom = TimerRefHR;
                    FlagZoomed = 1; // Wait Zoom
                }
            } else {
                AffObjName(-1);
            }

            flagname = 0;
            TimerRot = TimerRefHR;
        }

        if ((FlagZoomed == 1) //	En Attente de zoom
            AND(TimerRefHR > timerzoom + TIME_BEFORE_ZOOM)) {
            EmptyBlockInventory();
            FlagZoomed = 2; //	Ok, Zoom Now!
            MemoTimerZoom = TimerRefHR;
        }

        DrawOneInventory(InvSelect);

        if (myinput & I_RETURN) {
#ifdef LBA_EDITOR
            if ((ListVarGame[TabIndir[InvSelect]].Value > 0)
#else
            if ((ListVarGame[TabIndir[InvSelect]] > 0)
#endif
                    AND !(TabInv[TabIndir[InvSelect]].FlagInv & FLAG_INV_UNUSABLE)) {
                InventoryAction = TabIndir[InvSelect];

                /*				if( InventoryAction==FLAG_MECA_PINGOUIN )
				{
					// peut etre remplacé par un test sur son body ?
					PingouinActif = TRUE ;
				}
*/
                InvCoul = 72; // ex 91 rouge
                DrawOneInventory(InvSelect);

                break;
            } else
                PlayErrorSample();
        }

        /* Harness one-shot capture: at the configured countdown, write the
           rendered framebuffer to the requested path then disarm and exit the
           modal -- the loop's tempo-driven exit doesn't help here because the
           clock stops advancing in the loop once flagname falls to 0 (no more
           AffObjName BoxUpdate per iteration), so we break out explicitly. */
        if (s_inv_capture_path[0] && --s_inv_capture_countdown <= 0) {
            /* The frame the player sees: Log on software, the window under a
               GPU backend. Screen is only the plate under the wheel, without
               the selected item's name or its latest turn. */
            Control_ScreenshotTo(s_inv_capture_path);
            s_inv_capture_path[0] = '\0';
            break;
        }
    }

    CloseDial();

    if (Canvas_ScalesUi())
        Canvas_BeginFrame(); //	what is painted over the frame goes with it

    FlagZoomed = 0; // Keep this place clean like you find it.... ;)

    AlphaLight = memoalphalight;
    BetaLight = memobetalight;
    PtrInit3DView();
    if (CubeMode == CUBE_INTERIEUR)
        CameraCenter(0);

    RestoreClipWindow();

    RestoreCamera();

    RestoreTimer();

    InitDial(START_FILE_ISLAND + Island);

    CheckProtoPack();

    if (flagproto) {
        // restore marche proto en ANIM_ALL_THEN pour que le
        // joueur ait le temps de se reprendre
        InitAnim(GEN_ANIM_MARCHE, ANIM_REPEAT, NUM_PERSO);
        ObjectSetFrame(&(ListObjet[NUM_PERSO].Obj), 5);
        TimerProto = TimerRefHR + TEMPO_PROTO_AUTO; // 1/2 s
    }

    InitWaitNoInput(I_INVENTORY | I_RETURN | I_MENUS); // fait dans la boucle du jeu
    InitWaitNoKey();
    /* A held D-pad navigation key must not cast its gameplay spell on return. */
    WaitNoMenuInput();

    /* Back to the gameplay frame: index 0 is a transparent window onto the
       3D target again once the modal owns nothing. */
    GpuRenderer_FlattenEnd(Log, Screen, (U32)ModeDesiredX, (U32)ModeDesiredY);
    GpuRenderer_SetOverlayOpaqueRect(0, 0, 0, 0);
}

/*══════════════════════════════════════════════════════════════════════════*
    █▀▀▀▀ █▀▀▀█ █   █ ██▄ █ █▀▀▀▄       █▀▀▀█ █▀▀█      █ █▀▀▀▀ █▀▀▀▀ ▀▀█▀▀
    ██▀▀  ██  █ ██  █ ██▀██ ██  █       ██  █ ██▀▀█ ▄▄  █ ██▀▀  ██      ██
    ▀▀    ▀▀▀▀▀ ▀▀▀▀▀ ▀▀  ▀ ▀▀▀▀  ▀▀▀▀▀ ▀▀▀▀▀ ▀▀▀▀▀ ▀▀▀▀▀ ▀▀▀▀▀ ▀▀▀▀▀   ▀▀
 *══════════════════════════════════════════════════════════════════════════*/
/*──────────────────────────────────────────────────────────────────────────*/
/*──────────────────────────────────────────────────────────────────────────*/
/* Found-object animation box. Original literals were 256/48/384/178 — a
   128×130 box at screen centre (320, 113) on the 640×480 authored canvas.
   The cinematic plays "from the centre of the screen, then flies to the
   inventory icon at the top-left". At wider widths the box stuck in the
   left half (centre at 320, not ModeDesiredX/2), so the object cinema
   appeared off-centre.
   Re-anchor X and Y on the middle of the UI's room (UiRoom_W, UiRoom_H) so the appear box
   tracks the centre of a taller framebuffer too; box size 128×130 is preserved.
   The fly-to destination at lines 1677-1680 (top-left "16") stays literal;
   that is the actual position of the inventory HUD icon (corner-anchored, does
   not float), so the item flies from its centred appear box to the HUD icon.
   At 640×480 both offsets are 0 and the math collapses to the original
   (256, 320, 384 / 48, 178) so the existing ui_found_object golden still
   matches. */
#define FOUND_BOX_W 128
#define FOUND_X0 ((UiRoom_W() - FOUND_BOX_W) / 2)
#define FOUND_Y0 (48 + UiCanvasOriginY(UiRoom_H()))
#define FOUND_X1 (FOUND_X0 + FOUND_BOX_W)
#define FOUND_Y1 (178 + UiCanvasOriginY(UiRoom_H()))
#define FOUND_XO (FOUND_X0 + FOUND_BOX_W / 2)
#define FOUND_YO ((FOUND_Y0 + FOUND_Y1) / 2)

extern S32 Dial_Y0;

/*──────────────────────────────────────────────────────────────────────────*/
/* Harness capture state — see DoFoundObj_RequestCapture() in INVENT.H.  When
   the path is non-empty, DoFoundObj's modal loop counts down per iteration;
   on reaching zero it writes the settled frame and sets flag=2 so the loop
   exits cleanly without waiting for input.  Countdown gives the open-rotation
   animation
   and the typewriter text time to settle into the steady "item showcase"
   state a player sees mid-cinematic. */
static char s_found_capture_path[ADELINE_MAX_PATH] = "";
static int s_found_capture_countdown = 0;

void DoFoundObj_RequestCapture(const char *path) {
    if (!path || !path[0]) {
        s_found_capture_path[0] = '\0';
        s_found_capture_countdown = 0;
        return;
    }
    strncpy(s_found_capture_path, path, ADELINE_MAX_PATH - 1);
    s_found_capture_path[ADELINE_MAX_PATH - 1] = '\0';
    s_found_capture_countdown = 60; /* iterations -- ~1 game-second at dt 16 */
}

void DoFoundObj(S32 numvar) {
#ifndef COMPILATOR
    if (Control_IsVerbose())
        fprintf(stderr, "[control] modal: DoFoundObj(numvar=%d, DemoSlide=%d) -- found-object "
                        "cinematic; under DemoSlide it auto-advances on a timer\n",
                (int)numvar, (int)DemoSlide);

    S16 *ptr3do;
    T_OBJET *ptrobj;
    S32 x0, y0, x1, y1;
    S32 dialstat;
    S32 flag;
    S32 numanim;
    /*
#ifdef	CDROM
	S32	memoflagspeak 	;
	S32	speakfromcd  	;
#endif
*/
    S32 sb;
    U32 savetimer, organi;
    S32 end;
#ifdef LBA_EDITOR
    char genanim[50];
#else
    U8 genanim;
#endif
    U32 workflag;
    S32 xo, yo, step;
    S32 zoom;
    S32 endtimer;
    S32 keypress = FALSE;
    S32 keyreleased = FALSE;
    S32 numobj;
    S32 saveyclip;
    U8 memobulle = Bulle;
    const UiScaleHold sameScale;
    //	U8	esc = FALSE ;

#ifndef LBA_EDITOR
    ClearIncrusts(INCRUST_SYS_TEXT);
    ClearIncrusts(INCRUST_TEXT);
#endif

    BoxClean(); // Clean Log from last AffScene

    Bulle = FALSE;

    numobj = TabInv[numvar].TabObj3D[TabInv[numvar].IdObj3D];

    ptrobj = &ListObjet[NUM_PERSO];

#ifdef LBA_EDITOR
    VueDistance = DEFAULT_DISTANCE_CAM;
#else
    VueDistance = DefVueDistance[0];
#endif

    StartXCube = ((ptrobj->Obj.X) / SIZE_BRICK_XZ);
    StartYCube = ((ptrobj->Obj.Y + SIZE_BRICK_Y) / SIZE_BRICK_Y);
    StartZCube = ((ptrobj->Obj.Z) / SIZE_BRICK_XZ);

    CameraCenter(0);

    AffScene(AFF_ALL_NO_FLIP); // Centring Hero
    FixeCinemaMode(FALSE);     // Scrolle les bandes noires

    CopyScreen(Screen, ScreenAux);
    //	CopyScreen( Log, Screen ) ;

    //	BoxUpdate() ;
    BoxBlit();
    BoxReset();

    //	BackupScreen( FALSE )	;

    xo = x0 = x1 = FOUND_XO;
    yo = y0 = y1 = FOUND_YO;

#ifdef LBA_EDITOR
    HQ_MixSample(COMMON_NUM_DEF, SAMPLE_FOUND_OBJ, 0x1000, 0, 1, 64, 127);
#else
    HQ_MixSample(SAMPLE_FOUND_OBJ, 0x1000, 0, 1, 64, 127);
#endif

    FlagAnimWhoSpeak = TRUE; // magouille pour le CinemaMode

    // aff text et objet
    /*
#ifdef	CDROM
	if( IsVoiceFileOnHD( 2 ) )// FR_GAM.VOX on HD ?
	{
		// voix sur hd touche à rien

		InitDial( 2 ) ;	// game divers txt
		speakfromcd = FALSE ;

	}
	else	// coupe music cd si on
	{
		StopMusic() ;
		memoflagspeak = FlagSpeak ;
		FlagSpeak = FALSE ;

		InitDial( 2 ) ;

		FlagSpeak = memoflagspeak ;
		speakfromcd = TRUE ;
	}

#else
*/
    InitDial(2); // game divers txt
                 //#endif

    UnsetClip();

    if (GetText(numobj))
        GereFlagDial(numobj);

    if (FlagDisplayText)
        OpenDial(numobj);

    dialstat = FlagDisplayText; // 0 or 1, Still or Run

    flag = 0;

    TestCoulDial(COUL_PERSO); // coul twinsen

#ifdef CDROM
    /*	if( speakfromcd )
	{
		SpeakFromCD( 2, numobj ) ;
	}
	else
	{
*/
    Speak(numobj);
//	}
#endif

    ptr3do = (S16 *)GivePtrObjFix(numobj);

#ifdef LBA_EDITOR
    strcpy(genanim, GEN_ANIM_GAUCHE);
#else
    genanim = GEN_ANIM_GAUCHE;
#endif

    if (CubeMode == CUBE_INTERIEUR) {
        if (ptrobj->Obj.Beta > 2560)
            end = 512 + 4096;
        else {
            end = 512;
            if (ptrobj->Obj.Beta > 512)
#ifdef LBA_EDITOR
                strcpy(genanim, GEN_ANIM_DROITE);
#else
                genanim = GEN_ANIM_DROITE;
#endif
        }
    } else {
        S32 diff;

        end = GetAngle2D(ptrobj->Obj.X, ptrobj->Obj.Z,
                         CameraX, CameraZ);

        diff = (ptrobj->Obj.Beta + 4096 - (end + 4096)) & (MAX_ANGLE - 1);

        if (diff > 2048) {
            if (ptrobj->Obj.Beta > end)
                end += 4096;
        } else {
            if (ptrobj->Obj.Beta < end)
                end -= 4096;
#ifdef LBA_EDITOR
            strcpy(genanim, GEN_ANIM_DROITE);
#else
            genanim = GEN_ANIM_DROITE;
#endif
        }
    }

    organi = SearchAnim(GEN_ANIM_RIEN, NUM_PERSO); //ptrobj->Obj.Anim;
    numanim = SearchAnim(genanim, NUM_PERSO);
    ObjectInitAnim(&ptrobj->Obj, (void *)(uintptr_t)(U32)numanim);
    numanim = SearchAnim(GEN_ANIM_TROUVE, NUM_PERSO);

    if (numanim == -1)
        numanim = organi; // Anim Rien

    sb = ptrobj->Obj.Beta;

    // Init Textures
    PtrMap = ObjPtrMap = BufferTexture;
    RepMask = 0xFFFF;

    //	FlagNoFlip = 1			;// No Flip in AffScene()

    DialNbLine = 0;

    savetimer = TimerRefHR;
    endtimer = TimerRefHR + 4 * 1000;

    workflag = ptrobj->WorkFlags;
    ptrobj->WorkFlags &= ~MANUAL_INTER_FRAME;

    while (flag != 2) {
        ManageTime();
        DoTextureAnimation();

        //		ModeDesiredY = Dial_Y0	;// Nothing under Text Window
        saveyclip = ClipWindowYMax;
        //		ClipWindowYMax = ModeDesiredY-1	;

        if (FlagDisplayText)
            SetClipWindow(ClipWindowXMin, ClipWindowYMin, ClipWindowXMax, Dial_Y0 - 1);
        else
            SetClipWindow(ClipWindowXMin, ClipWindowYMin, ClipWindowXMax, ClipWindowYMax);

        UnsetClip(); // Tiens compte du ModeDesiredY

        AffScene(AFF_OBJETS_NO_FLIP); // With Boxes & no BoxUpdate

        /*		ModeDesiredY = 480 ;// To gain some time...
		ClipWindowYMax = saveyclip	;
*/
        SetClipWindow(ClipWindowXMin, ClipWindowYMin, ClipWindowXMax, saveyclip);

        step = TimerRefHR - savetimer;

        //------------- Message

        UnsetClip();

        if (dialstat == 1) {
            dialstat = NextDialCar();
            if (dialstat == 2)
                endtimer = TimerRefHR + DialNbLine * 1000;
        }

        //------------- Founding Object

        if (!flag) {
            x0 = BoundRegleTrois(xo, FOUND_X0, 20 * 20, step);
            y0 = BoundRegleTrois(yo, FOUND_Y0, 20 * 20, step);
            x1 = BoundRegleTrois(xo, FOUND_X1, 20 * 20, step);
            y1 = BoundRegleTrois(yo, FOUND_Y1, 20 * 20, step);
            zoom = BoundRegleTrois(1, 200, 20 * 20, step);
        } else {
            x0 = BoundRegleTrois(FOUND_X0, 16, 15 * 20, step);
            y0 = BoundRegleTrois(FOUND_Y0, 16, 15 * 20, step);
            x1 = BoundRegleTrois(FOUND_X1, 16, 15 * 20, step);
            y1 = BoundRegleTrois(FOUND_Y1, 16, 15 * 20, step);
            zoom = BoundRegleTrois(200, 1, 15 * 20, step);
        }

        xo = (x0 + x1) / 2;
        yo = (y0 + y1) / 2;

        // Valeurs choisies arbitrairement
        SaveCamera();
        SetLightVector(OBJ_ALPHA_LIGHT, OBJ_BETA_LIGHT, 0);

        if (Canvas_ScalesUi()) {
            DrawHudObject(x0, y0, x1, y1, SHADE_INVENT_LVL, ptr3do,
                          TimerRefHR * 40 / 20, zoom, 10000);
        } else {
            BackupAngles(x0, y0, x1, y1);
            ShadeBoxBlk(x0, y0, x1, y1, SHADE_INVENT_LVL);
            SetClip(x0, y0, x1, y1);
            DrawObjInventory(xo, yo, ptr3do,
                             TimerRefHR * 40 / 20, zoom, 10000);
            DrawCadre(x0, y0, x1, y1, ALL_ANGLES);
            RestoreAngles(x0, y0, x1, y1);
            BoxMovingAdd(x0, y0, x1, y1);
        }

        RestoreCamera();
        SetLightVector(AlphaLight, BetaLight, 0);

        PtrInit3DView();
        CameraCenter(200); // 200: parametre inutilisé

        //------------- Our Hero!

        ObjectSetInterDep(&ptrobj->Obj);

        if (!flag) {
            ptrobj->Obj.Beta = BoundRegleTrois(sb, end, 25 * 20, TimerRefHR - savetimer);
            if (ptrobj->Obj.Beta == end)
                ObjectInitAnim(&ptrobj->Obj, (void *)(uintptr_t)(U32)numanim);
        } else {
            ptrobj->Obj.Beta = BoundRegleTrois(end, sb, 20 * 20, TimerRefHR - savetimer);
            if (ptrobj->Obj.Beta == sb)
                flag = 2;
        }

        //-------------

        UnsetClip();

        BoxUpdate();

        /* Harness one-shot capture: count down per iteration; on reaching
           zero write the settled frame (read Log -- the cinematic composites
           the rotating item and dialogue strip there, same pattern as ui
           dialog and ui holomap) and set flag=2 so the modal loop exits
           cleanly. */
        if (s_found_capture_path[0] && --s_found_capture_countdown <= 0) {
            Control_ScreenshotTo(s_found_capture_path);
            s_found_capture_path[0] = '\0';
            flag = 2;
            break;
        }

        MyGetInput();

        /* Console `skipmodals`: the found-object cinematic waits on a keypress
           that a headless run never sends, so `give` hangs the whole session.
           Treat it as Esc, exactly as the dialogue modal does in MESSAGE.CPP;
           the put-away animation then drives flag to 2 on its own timer. */
        if (!DemoSlide AND(MyKey == K_ESC OR Input & I_MENUS OR DbgSkipModals) AND !flag) {
            //			esc  = TRUE 				;
            StopSpeak();
            flag = 1;
            savetimer = TimerRefHR;
            ObjectInitAnim(&ptrobj->Obj, (void *)(uintptr_t)(U32)organi);
        }

        if (DemoSlide) {
            if (TimerRefHR > endtimer AND !TestSpeak())
                keypress = TRUE;
        }

        //		else
        {
            if (Input OR MyKey) {
                if (keyreleased)
                    keypress = TRUE;
            } else
                keyreleased = TRUE;
        }

        if (keypress) {
            if ((dialstat == 0) AND(!flag)) {
                //				esc  = TRUE 				;
                StopSpeak();
                flag = 1;
                savetimer = TimerRefHR;
                ObjectInitAnim(&ptrobj->Obj, (void *)(uintptr_t)(U32)organi);
                //				InitWaitNoInput( I_ACTION | I_MENUS ) ;
                //				InitWaitNoKey() ;
            }
            if (dialstat == 2) {
                endtimer = TimerRefHR + DialNbLine * 1000;
                keypress = FALSE;
                DialNbLine = 0;
                dialstat = 1; // continue
                keyreleased = FALSE;
            }
        }
    }

    ptrobj->WorkFlags = workflag;

    /* The loop above swaps the hero's body anim with ObjectInitAnim, which leaves
       GenAnim naming the anim he had on entry (walking, say). The manual move code
       trusts GenAnim: with the same direction still held, InitAnim(GEN_ANIM_MARCHE)
       finds it "already playing" and returns, so he stands in the idle body, turns at
       the walking rate, and only recovers once every direction is released. Bring
       GenAnim back in line with the idle body he now has. The 1997 code has the
       same slip, so this is a retail fix: off gives back the original's stuck walk. */
    if (RetailFix_On(RETAIL_FIX_FOUND_OBJ_WALK) AND ptrobj->GenAnim != GEN_ANIM_RIEN AND ptrobj->FlagAnim != ANIM_FINAL) {
        ptrobj->FlagAnim = ANIM_REPEAT; // InitAnim refuses ANIM_REPEAT over ANIM_ALL_THEN
        InitAnim(GEN_ANIM_RIEN, ANIM_REPEAT, NUM_PERSO);
    }

    //	FlagNoFlip = 0			;

#ifdef CDROM
    /*	if( speakfromcd )
	{
		while( TestSpeakFromCD() AND (MyKey != K_ESC AND !(Input&I_MENUS)) ) MyGetInput() ;
	}
	else
	{
*/
    //		if( !esc )
    {
        while (TestSpeak() AND(MyKey != K_ESC AND !(Input & I_MENUS)))
            MyGetInput();
    }
    //	}
    StopSpeak();
#endif

    InitWaitNoInput(I_ACTION | I_MENUS);
    InitWaitNoKey();

    //	PtrInit3DView() ;
    //	CameraCenter( 0 ) ;

    Canvas_BeginFrame(); // the text goes with the frame it is painted over
    RestoreScreen();

    InitDial(START_FILE_ISLAND + Island);

    FlagAnimWhoSpeak = FALSE; // magouille pour le CinemaMode

    // Traitement special pour certains objets
    switch (numobj) {
    case FLAG_DART: // Flechettes
        TakeAllDarts();

    case FLAG_BALLE_MAGIQUE:
    case FLAG_SARBACANE:
    case FLAG_GANT:
#ifdef LBA_EDITOR
        if (ListVarGame[Weapon].Value == 0)
#else
        if (ListVarGame[Weapon] == 0)
#endif
        {
            Weapon = (U8)numobj;
        }
        break;

    case FLAG_PROTOPACK:
        CheckProtoPack();
        break;
    }
#endif // COMPILATOR

    Bulle = memobulle;
    BoxReset();
}

/*══════════════════════════════════════════════════════════════════════════*
	    ██████┐ ██████┐ █████┐  ██████┐ ██████┐ ██████┐ ██████┐
	    ██┌─██│ ██┌─██│ ██┌─██┐ ██┌─██│ └─██┌─┘ ██┌───┘ ██┌───┘
	    ██████│ ██████│ ██│ ██│ ██│ ██│   ██│   ██████┐ █████┐
	    ██┌─██│ ██┌██┌┘ ██│ ██│ ██│ ██│   ██│   └───██│ ██┌──┘
	    ██│ ██│ ██│└██┐ █████┌┘ ██████│ ██████┐ ██████│ ██████┐
	    └─┘ └─┘ └─┘ └─┘ └────┘  └─────┘ └─────┘ └─────┘ └─────┘
 *══════════════════════════════════════════════════════════════════════════*/
/*──────────────────────────────────────────────────────────────────────────*/

#ifndef COMPILATOR

// The slate is a 640x480 picture, and grows with the screen as the holomap's island
// maps do: Holo_X, Holo_Y and Holo_Size put a point of it on the screen.

// Coordonnees de la boite de la fleche gauche, in the picture
#define L_X 78
#define L_Y 436

// Coordonnees de la boite de la fleche droite
#define R_X 495
#define R_Y 436

#define ARROW_W 50
#define ARROW_H 29

#define L_X0 Holo_X(L_X)
#define L_Y0 Holo_Y(L_Y)
#define L_X1 (Holo_X(L_X + ARROW_W + 1) - 1)
#define L_Y1 (Holo_Y(L_Y + ARROW_H + 1) - 1)

#define R_X0 Holo_X(R_X)
#define R_Y0 Holo_Y(R_Y)
#define R_X1 (Holo_X(R_X + ARROW_W + 1) - 1)
#define R_Y1 (Holo_Y(R_Y + ARROW_H + 1) - 1)

// Coordonnees de la boite des plans se trouvant dans l'ardoise.
#define PLAN_X0 Holo_X(78)
#define PLAN_Y0 Holo_Y(61)
#define PLAN_X1 (Holo_X(78 + 479 + 1) - 1)
#define PLAN_Y1 (Holo_Y(61 + 360 + 1) - 1)

#define ROULEAU_WIDTH 48
#define ROLL_MAX (ROULEAU_WIDTH * 8)

#define ARROW_UP 0
#define ARROW_DN 2

//#define	DrawLeftArdoiseArrow(on)	AffGraph( 0, L_X0, L_Y0, HQR_Get(HQRPtrSprite,SPRITE_ARDOISE_LEFT_UP+on) )
//#define	DrawRightArdoiseArrow(on)	AffGraph( 0, R_X0, R_Y0, HQR_Get(HQRPtrSprite,SPRITE_ARDOISE_RIGHT_UP+on) )

static U32 LoadSlatePicture(const char *file, void *dest, S32 index) {
    return Image_LoadInBox(file, dest, index, Holo_X(0), Holo_Y(0), Holo_X(IMAGE_AUTHORED_WIDTH) - 1,
                           Holo_Y(IMAGE_AUTHORED_HEIGHT) - 1);
}

static void DrawSlateArrow(S32 x, S32 y, S32 sprite) {
    if (!Canvas_ScalesUi()) {
        PtrAffGraph(Holo_X(x), Holo_Y(y), sprite);
        return;
    }
    S32 x0, y0, x1, y1;
    const CanvasClip clip;
    x += UiCanvasOriginX(UiRoom_W());
    y += UiCanvasOriginY(UiRoom_H());
    GetBoxGraph(0, &x0, &y0, &x1, &y1, HQR_Get(HQRPtrSprite, sprite));
    for (Ink ink(x + x0, y + y0, x + x1, y + y1); ink.Pass();)
        PtrAffGraph(x, y, sprite);
}

/* Both arrows, each up, pressed (ARROW_DN) or not there: its place is the bare
   slate's again (BufSpeak). What was painted over the frame goes first. */
#define ARROW_NONE -1
static void DrawSlateArrows(S32 left, S32 right) {
    Canvas_BeginFrame();
    CopyBlock(L_X0, L_Y0, L_X1, L_Y1, BufSpeak, L_X0, L_Y0, Log);
    CopyBlock(R_X0, R_Y0, R_X1, R_Y1, BufSpeak, R_X0, R_Y0, Log);
    if (left != ARROW_NONE)
        DrawSlateArrow(L_X, L_Y, SPRITE_ARDOISE_LEFT_UP + left);
    if (right != ARROW_NONE)
        DrawSlateArrow(R_X, R_Y, SPRITE_ARDOISE_RIGHT_UP + right);
    BoxStaticAdd(L_X0, L_Y0, L_X1, L_Y1);
    BoxStaticAdd(R_X0, R_Y0, R_X1, R_Y1);
}

#define LEFT_ARROW (CurrentArdoise > 0 ? ARROW_UP : ARROW_NONE)
#define RIGHT_ARROW (CurrentArdoise < NbArdoise - 1 ? ARROW_UP : ARROW_NONE)

void DrawArdoiseArrows() {
    DrawSlateArrows(LEFT_ARROW, RIGHT_ARROW);
    BoxBlit();
    BoxReset();
}

/* CopyBlockShade takes 480 rows at the most. */
static void RollColumn(S32 from, S32 to, S32 level) {
    for (S32 y = PLAN_Y0; y <= PLAN_Y1; y += 256) {
        const S32 last = y + 255 < PLAN_Y1 ? y + 255 : PLAN_Y1;
        CopyBlockShade(from, y, from, last, (U8 *)Screen, to, y, (U8 *)Log, level);
    }
}

/* The roll a page comes in by: how dark each of its columns is. Its width. */
static S32 RollShades(S32 *shade) {
    const S32 width = Holo_Size(ROULEAU_WIDTH), middle = width / 4, side = (width - middle) / 2;
    for (S32 x = 0; x < width; x++)
        shade[x] = 0;
    for (S32 x = 0; x < side; x++) {
        shade[x] = 12 - (x * 12 / (side - 1));
        shade[width - side + x] = x * 12 / (side - 1);
    }
    return width;
}

//***************************************************************************
void RouleauRight() {
    S32 shade[ROLL_MAX];
    const S32 width = RollShades(shade);
    S32 x, xold, l;
    S32 min;
    S32 dep_timer;
    S32 col;
    S32 time = 2 * 1000;
    S32 larg = PLAN_X1 - PLAN_X0 + width - 1;
    S32 start = PLAN_X1 + width - 1;
    S32 key = FALSE;
    S32 cshade;

    MemoClip();
    SetClip(PLAN_X0, PLAN_Y0, PLAN_X1, PLAN_Y1);

    //	CopyScreen( Log, Screen ) ;

    x = start;
    xold = PLAN_X1;

    ManageTime();
    dep_timer = TimerRefHR;

    while (x > PLAN_X0) {
        ManageTime();
        x = start - ((TimerRefHR - dep_timer) * (larg) / time);

        if ((x > PLAN_X0)
                AND(x != xold)) {
            min = x - width + 1;
            if (min < PLAN_X0)
                min = PLAN_X0;

            if (x > PLAN_X1) {
                x = PLAN_X1;
            }

            cshade = width - (x - min) - 1;

            for (l = min; l <= x; l++) {
                MyGetInput();

                col = min - (l - min);

                if (!key AND(MyKey OR Input)) {
                    if (x > (PLAN_X0 + (PLAN_X1 - PLAN_X0) / 10))
                        time = 10;
                    else
                        time = 5;

                    start = x;
                    larg = x - PLAN_X0;
                    dep_timer = TimerRefHR;
                    key = TRUE;
                    InitWaitNoInput(Input);
                    InitWaitNoKey();
                }

                if (col >= PLAN_X0) {
                    RollColumn(col, l, shade[cshade]);

                } else
                    Line(l, PLAN_Y0, l, PLAN_Y1, 48);

                cshade++;
            }

            if (x != xold) {
                CopyBlock(x + 1, PLAN_Y0, xold, PLAN_Y1, Screen,
                          x + 1, PLAN_Y0, Log);
            }

            BoxStaticAdd(min, PLAN_Y0, xold, PLAN_Y1);
            BoxBlit();
            BoxReset();

            xold = x;
        }
    }

    // s'assure de copier la derniere portion
    if (xold > x) {
        CopyBlockIncrust(PLAN_X0, PLAN_Y0, xold, PLAN_Y1, Screen,
                         PLAN_X0, PLAN_Y0, Log);
        BoxStaticAdd(PLAN_X0, PLAN_Y0, xold, PLAN_Y1);
        BoxBlit();
        BoxReset();
    }

    RestoreClip();
}

void RouleauLeft() {
    S32 shade[ROLL_MAX];
    const S32 width = RollShades(shade);
    S32 x, xold, l;
    S32 max;
    S32 dep_timer;
    S32 col;
    S32 cshade;
    S32 time = 2 * 1000;
    S32 start = PLAN_X0 - width + 1;
    S32 larg = PLAN_X1 - PLAN_X0;
    S32 key = 0;

    MemoClip();
    SetClip(PLAN_X0, PLAN_Y0, PLAN_X1, PLAN_Y1);

    //	CopyScreen( Log, Screen ) ;

    x = start;
    xold = PLAN_X0;

    ManageTime();
    dep_timer = TimerRefHR;

    while (x < PLAN_X1) {
        ManageTime();
        x = start + ((TimerRefHR - dep_timer) * larg / time);

        if ((x < PLAN_X1)
                AND(x != xold)) {
            max = x + width - 1;
            if (max > PLAN_X1)
                max = PLAN_X1;

            if (x < PLAN_X0) {
                x = PLAN_X0;
            }

            cshade = width - (max - x) - 1;

            for (l = x; l <= max; l++) {
                MyGetInput();

                col = max + (max - l);

                if (!key AND(MyKey OR Input)) {
                    if (x < (PLAN_X1 - (PLAN_X1 - PLAN_X0) / 10))
                        time = 10;
                    else
                        time = 5;

                    start = x;
                    larg = PLAN_X1 - x;
                    dep_timer = TimerRefHR;
                    key = TRUE;
                    InitWaitNoInput(Input);
                    InitWaitNoKey();
                }

                if (col <= PLAN_X1) {
                    RollColumn(col, l, shade[cshade]);
                } else
                    Line(l, PLAN_Y0, l, PLAN_Y1, 48);

                cshade++;
            }

            if (x != xold) {
                CopyBlock(xold, PLAN_Y0, x - 1, PLAN_Y1, Screen,
                          xold, PLAN_Y0, Log);
            }

            BoxStaticAdd(xold, PLAN_Y0, max, PLAN_Y1);
            BoxBlit();
            BoxReset();

            xold = x;
        }
    }

    // s'assure de copier la derniere portion
    if (xold < x) {
        CopyBlockIncrust(xold, PLAN_Y0, PLAN_X1, PLAN_Y1, Screen,
                         xold, PLAN_Y0, Log);
        BoxStaticAdd(xold, PLAN_Y0, PLAN_X1, PLAN_Y1);
        BoxBlit();
        BoxReset();
    }

    RestoreClip();
}

void ChangeArdoise(S32 left) // 0:right, 1:left
{
    S32 savetimer;
    char tmpFilePath[ADELINE_MAX_PATH];

    // Chargement pcx
    GetResPath(tmpFilePath, ADELINE_MAX_PATH, SCREEN_HQR_NAME);
    if (!LoadSlatePicture(tmpFilePath, Screen, ListArdoise[CurrentArdoise] * 2)) // *2 pour compter les palettes
        TheEndCheckFile(tmpFilePath);

    CopyBlock(PLAN_X0, PLAN_Y0, PLAN_X1, PLAN_Y1, BufSpeak,
              PLAN_X0, PLAN_Y0, Log); //	Restore Ardoise

    CopyBlockIncrust(PLAN_X0, PLAN_Y0, PLAN_X1, PLAN_Y1, Screen,
                     PLAN_X0, PLAN_Y0, Log); //	Add New Plan

    CopyScreen(Log, Screen);

    CopyBlock(PLAN_X0, PLAN_Y0, PLAN_X1, PLAN_Y1, BufSpeak,
              PLAN_X0, PLAN_Y0, Log); //	Restore Ardoise

    savetimer = TimerRefHR;

    if (!left) {
        RouleauRight();
    } else {
        RouleauLeft();
    }
}

void DrawArdoise() {
    char tmpFilePath[ADELINE_MAX_PATH];

    GetResPath(tmpFilePath, ADELINE_MAX_PATH, SCREEN_HQR_NAME);
    if (Canvas_ScalesUi()) // else the scene shows round it, as it always has
        memset(Log, 0, (size_t)ModeDesiredX * (size_t)ModeDesiredY);
    if (!LoadSlatePicture(tmpFilePath, Log, PCR_ARDOISE))
        TheEndCheckFile(tmpFilePath);

    CopyScreen(Log, BufSpeak); //	Ardoise Vierge
                               /*
	SaveBlock( Log, BufSpeak, L_X0, L_Y0, L_X1, L_Y1 );
	SaveBlock( Log, BufSpeak+5000, R_X0, R_Y0, R_X1, R_Y1 );
	SaveBlock( Log, BufSpeak+10000, PLAN_X0, PLAN_Y0, PLAN_X1, PLAN_Y1 ) ;
*/
    if (CurrentArdoise >= 0 AND CurrentArdoise < NbArdoise) {
        // Chargement pcx
        if (!LoadSlatePicture(tmpFilePath, Screen, ListArdoise[CurrentArdoise] * 2)) // *2 pour compter les palettes
            TheEndCheckFile(tmpFilePath);

        CopyBlockIncrust(PLAN_X0, PLAN_Y0, PLAN_X1, PLAN_Y1, Screen,
                         PLAN_X0, PLAN_Y0, Log);
    }

    FadeToBlackAndSamples(PtrPal);
    // Black round it under a GPU renderer too, where colour 0 shows the scene (GereArdoise ends it).
    if (Canvas_ScalesUi())
        GpuRenderer_SetOverlayOpaqueRect(0, 0, (S32)ModeDesiredX, (S32)ModeDesiredY);

    DrawSlateArrows(LEFT_ARROW, RIGHT_ARROW);

    BoxStaticFullflip();
    FadeToPal(PtrPalNormal);
}

void ResetArdoise(void) {
    S32 n;

    for (n = 0; n < MAX_ARDOISE; n++) {
        ListArdoise[n] = -1;
    }

    CurrentArdoise = NbArdoise = 0;
}
#endif // COMPILATOR

void GereArdoise() {
#ifndef COMPILATOR
    S32 savetimer;

    const UiScaleHold hold;

    InitWaitNoInput(ALL_INPUTS); // fait dans la boucle
    MenuInput_Suppress(MENU_INPUT_ALL);
    InitWaitNoKey();

    DrawArdoise();

    BoxReset();

    while (!(Input & (I_RETURN | I_ACTION | I_MENUS)) AND Key != K_ESC) {
        ManageTime();
        MyGetInput();

        if (MenuInput_Get() & MENU_INPUT_LEFT AND CurrentArdoise > 0) {
            /* The wall clock: the wait below reads no event, so nothing in it would start a
               game clock stopped by the window losing the focus. */
            savetimer = TimerSystemHR;

            DrawSlateArrows(ARROW_DN, RIGHT_ARROW);
            BoxBlit();
            BoxReset();

            while (TimerSystemHR < savetimer + 10 * 20) {
                /* Non-presenting wait: mint its own time (docs/TIMING.md). */
                Timer_FixedDtPump();
                ManageTime();
            }

            InitWaitNoInput(Input);

            CurrentArdoise--;
            MenuInput_Suppress(MENU_INPUT_ALL);
            DrawArdoiseArrows();
            ChangeArdoise(1);
        }

        if (MenuInput_Get() & MENU_INPUT_RIGHT AND CurrentArdoise < NbArdoise - 1) {
            savetimer = TimerSystemHR;

            DrawSlateArrows(LEFT_ARROW, ARROW_DN);
            BoxBlit();
            BoxReset();

            while (TimerSystemHR < savetimer + 10 * 20) {
                /* Non-presenting wait: mint its own time (docs/TIMING.md). */
                Timer_FixedDtPump();
                ManageTime();
            }

            InitWaitNoInput(Input);

            CurrentArdoise++;
            MenuInput_Suppress(MENU_INPUT_ALL);
            DrawArdoiseArrows();
            ChangeArdoise(0);
        }

        BoxUpdate();
    }

    if (MenuInput_Held())
        WaitNoInput();
    BoxReset();
    FadeToBlack(PtrPalNormal);
    GpuRenderer_SetOverlayOpaqueRect(0, 0, 0, 0);
    FlagFade = TRUE;
#endif // COMPILATOR
}

/*══════════════════════════════════════════════════════════════════════════*
		██████┐ ██████┐ █████┐  ██████┐ ██████┐ ██████┐
		██┌───┘ ██┌─██│ ██┌─██┐ ██┌─██│ ██┌───┘ ██┌───┘
		██│     ██████│ ██│ ██│ ██████│ █████┐  ██████┐
		██│     ██┌─██│ ██│ ██│ ██┌██┌┘ ██┌──┘  └───██│
		██████┐ ██│ ██│ █████┌┘ ██│└██┐ ██████┐ ██████│
		└─────┘ └─┘ └─┘ └────┘  └─┘ └─┘ └─────┘ └─────┘
 *══════════════════════════════════════════════════════════════════════════*/
/*──────────────────────────────────────────────────────────────────────────*/

// On se place sur la RECOVER_AREA de ScreenAux car on a besoin de 48 octets (4*12).
// The offset lands past the active framebuffer pixels — routed through
// ModeDesiredX/Y so the macro stays correct at any render-space width. At the
// default 640x480 this evaluates to the historical (ScreenAux + 640*480).
#define PtrBackupAngles (ScreenAux + ModeDesiredX * ModeDesiredY)

//──────────────────────────────────────────────────────────────────────────

/*	Les 4 angles se lisent/ecrivent directement dans Log, 5 lignes par angle.
    The UI is authored on a 640x480 canvas and centred rather than scaled, so
    below that size the frame coordinates fall outside the framebuffer:
    INV_LEFT_OFFSET is (ModeDesiredX - 640) / 2, which goes negative, and the
    inner height is a fixed 413. At 320x240 the inventory frame spans x
    -152..471, y 8..421 against a 240-line buffer, and these corner copies walk
    off Log. Skip the save and the restore together when the frame does not fit,
    which is a no-op at every size the layout was authored for. */
static S32 AnglesFitInLog(S32 x0, S32 y0, S32 x1, S32 y1) {
    if (x0 < 0 OR y0 < 0)
        return FALSE;
    if (x1 >= (S32)ModeDesiredX OR y1 >= (S32)ModeDesiredY)
        return FALSE;
    if (x1 < 4 OR y1 < 4) //	les angles bas/droite partent de x1-4 et y1-4
        return FALSE;

    return TRUE;
}

void BackupAngles(S32 x0, S32 y0, S32 x1, S32 y1) {
    U8 *dest = PtrBackupAngles;
    U8 *src;

    if (!AnglesFitInLog(x0, y0, x1, y1))
        return;
    // Log row pitch — was hardcoded 640 (correct at the original 4:3 framebuffer);
    // now derive from TabOffLine so the per-row arithmetic below tracks the
    // back buffer's actual width. Phase 3 Tier-1 fix; see
    // docs/WIDESCREEN_HARDCODED_DIMS_AUDIT.md.
    const S32 stride = TabOffLine[1];

    //----- Angle Superieur Gauche
    src = (U8 *)Log + TabOffLine[y0] + x0;

    *(U32 *)dest = *(U32 *)src; // 1ere ligne
    dest[4] = src[4];

    dest[5] = src[stride]; // 2nd ligne
    *(S16 *)(dest + 6) = *(S16 *)(src + stride + 1);

    *(S16 *)(dest + 8) = *(S16 *)(src + stride * 2); // 3eme ligne

    dest[10] = src[stride * 3]; // 4eme ligne
    dest[11] = src[stride * 4]; // 5eme ligne

    dest += 12;

    //----- Angle Inferieur Gauche
    src = (U8 *)Log + TabOffLine[y1 - 4] + x0;

    dest[0] = src[0];      // 1ere ligne
    dest[1] = src[stride]; // 2eme ligne

    *(S16 *)(dest + 2) = *(S16 *)(src + stride * 2); // 3eme ligne

    *(S16 *)(dest + 4) = *(S16 *)(src + stride * 3); // 4eme ligne
    dest[6] = src[stride * 3 + 2];

    dest[7] = src[stride * 4]; // 5eme ligne
    *(U32 *)(dest + 8) = *(U32 *)(src + stride * 4 + 1);

    dest += 12;

    //----- Angle Superieur Droit
    src = (U8 *)Log + TabOffLine[y0] + x1;

    *(U32 *)dest = *(U32 *)(src - 4); // 1ere ligne
    dest[4] = src[0];

    dest[5] = src[stride - 2]; // 2nd ligne
    *(S16 *)(dest + 6) = *(S16 *)(src + stride - 1);

    *(S16 *)(dest + 8) = *(S16 *)(src + stride * 2 - 1); // 3eme ligne

    dest[10] = src[stride * 3]; // 4eme ligne
    dest[11] = src[stride * 4]; // 5eme ligne

    dest += 12;

    //----- Angle Inferieur Droit
    src = (U8 *)Log + TabOffLine[y1 - 4] + x1;

    dest[0] = src[0];      // 1ere ligne
    dest[1] = src[stride]; // 2eme ligne

    *(S16 *)(dest + 2) = *(S16 *)(src + stride * 2 - 1); // 3eme ligne

    *(S16 *)(dest + 4) = *(S16 *)(src + stride * 3 - 1); // 4eme ligne
    dest[6] = src[stride * 3 - 2];

    dest[7] = src[stride * 4 - 4]; // 5eme ligne
    *(U32 *)(dest + 8) = *(U32 *)(src + stride * 4 - 3);
}

//──────────────────────────────────────────────────────────────────────────

void RestoreAngles(S32 x0, S32 y0, S32 x1, S32 y1) {
    U8 *src = PtrBackupAngles;
    U8 *dest;
    const S32 stride = TabOffLine[1]; // Log row pitch — see BackupAngles above.

    //	Meme test que BackupAngles: sans sauvegarde, rien a restaurer
    if (!AnglesFitInLog(x0, y0, x1, y1))
        return;

    //----- Angle Superieur Gauche
    dest = (U8 *)Log + TabOffLine[y0] + x0;

    *(U32 *)dest = *(U32 *)src; // 1ere ligne
    dest[4] = src[4];

    dest[stride] = src[5]; // 2nd ligne
    *(S16 *)(dest + stride + 1) = *(S16 *)(src + 6);

    *(S16 *)(dest + stride * 2) = *(S16 *)(src + 8); // 3eme ligne

    dest[stride * 3] = src[10]; // 4eme ligne
    dest[stride * 4] = src[11]; // 5eme ligne

    src += 12;

    //----- Angle Inferieur Gauche
    dest = (U8 *)Log + TabOffLine[y1 - 4] + x0;

    dest[0] = src[0];      // 1ere ligne
    dest[stride] = src[1]; // 2eme ligne

    *(S16 *)(dest + stride * 2) = *(S16 *)(src + 2); // 3eme ligne

    *(S16 *)(dest + stride * 3) = *(S16 *)(src + 4); // 4eme ligne
    dest[stride * 3 + 2] = src[6];

    dest[stride * 4] = src[7]; // 5eme ligne
    *(U32 *)(dest + stride * 4 + 1) = *(U32 *)(src + 8);

    src += 12;

    //----- Angle Superieur Droit
    dest = (U8 *)Log + TabOffLine[y0] + x1;

    *(U32 *)(dest - 4) = *(U32 *)src; // 1ere ligne
    dest[0] = src[4];

    dest[stride - 2] = src[5]; // 2nd ligne
    *(S16 *)(dest + stride - 1) = *(S16 *)(src + 6);

    *(S16 *)(dest + stride * 2 - 1) = *(S16 *)(src + 8); // 3eme ligne

    dest[stride * 3] = src[10]; // 4eme ligne
    dest[stride * 4] = src[11]; // 5eme ligne

    src += 12;

    //----- Angle Inferieur Droit
    dest = (U8 *)Log + TabOffLine[y1 - 4] + x1;

    dest[0] = src[0];      // 1ere ligne
    dest[stride] = src[1]; // 2eme ligne

    *(S16 *)(dest + stride * 2 - 1) = *(S16 *)(src + 2); // 3eme ligne

    *(S16 *)(dest + stride * 3 - 1) = *(S16 *)(src + 4); // 4eme ligne
    dest[stride * 3 - 2] = src[6];

    dest[stride * 4 - 4] = src[7]; // 5eme ligne
    *(U32 *)(dest + stride * 4 - 3) = *(U32 *)(src + 8);
}

//──────────────────────────────────────────────────────────────────────────
// Trace les angles arrondis des cadres de menus et de messages

U8 CadreCoulDown = COUL_DOWN_BLUE;
U8 CadreCoulUp = COUL_UP_BLUE;

void DrawAngles(S32 x0, S32 y0, S32 x1, S32 y1, U32 type) {
    if (type & BACKUP_ANGLES) {
        BackupAngles(x0, y0, x1, y1);
    }

    // Angle Supérieur Gauche
    if (type & DRAW_SG) {
        Plot(x0 + 5, y0, CadreCoulUp);
        Plot(x0 + 3, y0 + 1, CadreCoulUp);
        Plot(x0 + 4, y0 + 1, CadreCoulUp);
        Plot(x0 + 2, y0 + 2, CadreCoulUp);
        Plot(x0 + 1, y0 + 3, CadreCoulUp);
        Plot(x0 + 1, y0 + 4, CadreCoulUp);
        Plot(x0, y0 + 5, CadreCoulUp);
    }

    // Angle Inférieur Gauche
    if (type & DRAW_IG) {
        Plot(x0, y1 - 5, CadreCoulUp);
        Plot(x0 + 1, y1 - 4, CadreCoulUp);
        Plot(x0 + 1, y1 - 3, CadreCoulUp);
        Plot(x0 + 2, y1 - 2, CadreCoulUp);
        Plot(x0 + 3, y1 - 1, CadreCoulDown);
        Plot(x0 + 4, y1 - 1, CadreCoulDown);
        Plot(x0 + 5, y1, CadreCoulDown);
    }

    // Angle Inférieur Droit
    if (type & DRAW_ID) {
        Plot(x1, y1 - 5, CadreCoulDown);
        Plot(x1 - 1, y1 - 4, CadreCoulDown);
        Plot(x1 - 1, y1 - 3, CadreCoulDown);
        Plot(x1 - 2, y1 - 2, CadreCoulDown);
        Plot(x1 - 3, y1 - 1, CadreCoulDown);
        Plot(x1 - 4, y1 - 1, CadreCoulDown);
        Plot(x1 - 5, y1, CadreCoulDown);
    }

    // Angle Supérieur Droit
    if (type & DRAW_SD) {
        Plot(x1 - 5, y0, CadreCoulUp);
        Plot(x1 - 4, y0 + 1, CadreCoulUp);
        Plot(x1 - 3, y0 + 1, CadreCoulUp);
        Plot(x1 - 2, y0 + 2, CadreCoulUp);
        Plot(x1 - 1, y0 + 3, CadreCoulDown);
        Plot(x1 - 1, y0 + 4, CadreCoulDown);
        Plot(x1, y0 + 5, CadreCoulDown);
    }

    if (type & BACKUP_ANGLES) {
        RestoreAngles(x0, y0, x1, y1);
    }

    // Trace les flèches si nécessaire avec la couleur param

    // Fléche supérieure gauche
    if (type & ARROW_SG) {
        AffGraph(0, x0 + 2, y0 + 2, HQR_Get(HQRPtrSprite, 4));
        BoxStaticAdd(x0 + 2, y0 + 2, x0 + 27, y0 + 27);
    }

    // Fléche inférieure gauche
    if (type & ARROW_IG) {
        AffGraph(0, x0 + 2, y1 - 27, HQR_Get(HQRPtrSprite, 5));
        BoxStaticAdd(x0 + 2, y1 - 27, x0 + 27, y1 - 2);
    }

    // Fléche inférieure droite
    if (type & ARROW_ID) {
        AffGraph(0, x1 - 27, y1 - 27, HQR_Get(HQRPtrSprite, 6));
        BoxStaticAdd(x1 - 27, y1 - 27, x1 - 2, y1 - 2);
    }

    // Fléche supérieure droite
    if (type & ARROW_SD) {
        AffGraph(0, x1 - 27, y0 + 2, HQR_Get(HQRPtrSprite, 7));
        BoxStaticAdd(x1 - 27, y0 + 2, x1 - 2, y0 + 27);
    }

    if (type & A_FLIP)
        BoxUpdate();
}

//──────────────────────────────────────────────────────────────────────────
void DrawCadre(S32 x0, S32 y0, S32 x1, S32 y1, U32 type) {
    if (type & CADRE_RED) {
        CadreCoulDown = COUL_DOWN_RED;
        CadreCoulUp = COUL_UP_RED;
    }

    if (type & ALL_ANGLES) {
        Line(x0 + 5, y0, x1 - 5, y0, CadreCoulUp);
        Line(x0, y0 + 5, x0, y1 - 5, CadreCoulUp);
        Line(x1, y0 + 5, x1, y1 - 5, CadreCoulDown);
        Line(x0 + 5, y1, x1 - 5, y1, CadreCoulDown);
    } else {
        Line(x0, y0, x1, y0, CadreCoulUp);
        Line(x0, y0, x0, y1, CadreCoulUp);
        Line(x1, y0 + 1, x1, y1, CadreCoulDown);
        Line(x0 + 1, y1, x1, y1, CadreCoulDown);
    }

    DrawAngles(x0, y0, x1, y1, type);

    // Restore couleur d'origine en sortant
    CadreCoulDown = COUL_DOWN_BLUE;
    CadreCoulUp = COUL_UP_BLUE;
}
//──────────────────────────────────────────────────────────────────────────
void DrawCadreBox(S32 x0, S32 y0, S32 x1, S32 y1, S32 color) {
    Line(x0 + 5, y0 + 1, x1 - 5, y0 + 1, color);
    Line(x0 + 3, y0 + 2, x1 - 3, y0 + 2, color);
    Box(x0 + 2, y0 + 3, x1 - 2, y0 + 4, color);

    Box(x0 + 1, y0 + 5, x1 - 1, y1 - 5, color);

    Box(x0 + 2, y1 - 4, x1 - 2, y1 - 3, color);
    Line(x0 + 3, y1 - 2, x1 - 3, y1 - 2, color);
    Line(x0 + 5, y1 - 1, x1 - 5, y1 - 1, color);
}

//──────────────────────────────────────────────────────────────────────────
void DrawCadreShade(S32 x0, S32 y0, S32 x1, S32 y1, S32 color) {
    ShadeBoxBlk(x0 + 5, y0 + 1, x1 - 5, y0 + 1, color);
    ShadeBoxBlk(x0 + 3, y0 + 2, x1 - 3, y0 + 2, color);
    ShadeBoxBlk(x0 + 2, y0 + 3, x1 - 2, y0 + 4, color);

    ShadeBoxBlk(x0 + 1, y0 + 5, x1 - 1, y1 - 5, color);

    ShadeBoxBlk(x0 + 2, y1 - 4, x1 - 2, y1 - 3, color);
    ShadeBoxBlk(x0 + 3, y1 - 2, x1 - 3, y1 - 2, color);
    ShadeBoxBlk(x0 + 5, y1 - 1, x1 - 5, y1 - 1, color);
}

/*══════════════════════════════════════════════════════════════════════════*
	    ██████┐ ██████┐ ██████┐ ██████┐ ██████┐ ██┐ ██┐ ██████┐
	    ██┌───┘ ██┌───┘ ██┌─██│ ██┌───┘ ██┌───┘ ███┐██│ ██┌───┘
	    ██████┐ ██│     ██████│ █████┐  █████┐  ██████│ ██████┐
	    └───██│ ██│     ██┌██┌┘ ██┌──┘  ██┌──┘  ██┌███│ └───██│
	    ██████│ ██████┐ ██│└██┐ ██████┐ ██████┐ ██│└██│ ██████│
	    └─────┘ └─────┘ └─┘ └─┘ └─────┘ └─────┘ └─┘ └─┘ └─────┘
 *══════════════════════════════════════════════════════════════════════════*/
/*──────────────────────────────────────────────────────────────────────────*/

//──────────────────────────────────────────────────────────────────────────
void BackupScreen(S32 flagscreen) {
    CopyScreen(Screen, ScreenAux); // decors only

    if (flagscreen) {
        //		AffScene( AFF_OBJETS_NO_FLIP )	;
        CopyScreen(Log, Screen); // decors + persos
                                 //		BoxUpdate() ;
        BoxReset();
    }
}

//──────────────────────────────────────────────────────────────────────────
void RestoreScreen(void) {
    S32 saveflagfade;

    CopyScreen(ScreenAux, Screen);
    CopyScreen(ScreenAux, Log);

    RestoreTimer();
    SaveTimer();

    saveflagfade = FlagFade;
    FlagFade = FALSE;

    BoxReset();
    BoxStaticAdd(0, 0, ModeDesiredX - 1, ModeDesiredY - 1);
    AffScene(AFF_OBJETS_NO_FLIP);
    FixeCinemaMode(FALSE);
    BoxBlit();

    FlagFade = saveflagfade;
}

/*══════════════════════════════════════════════════════════════════════════*
	    ██████┐ ██████┐ ██████┐ ██████┐ ██████┐ ██████┐ ██████┐
	    ██┌─██│ ██┌─██│ ██┌─██│ └─██┌─┘ ██┌───┘ ██┌───┘ └─██┌─┘
	    ██████│ ██████│ ██│ ██│   ██│   █████┐  ██│       ██│
	    ██┌───┘ ██┌██┌┘ ██│ ██│   ██│   ██┌──┘  ██│       ██│
	    ██│     ██│└██┐ ██████│   ██│   ██████┐ ██████┐   ██│
	    └─┘     └─┘ └─┘ └─────┘   └─┘   └─────┘ └─────┘   └─┘
 *══════════════════════════════════════════════════════════════════════════*/
/*──────────────────────────────────────────────────────────────────────────*/

S32 ProtectActif = FALSE;

//──────────────────────────────────────────────────────────────────────────

void ToggleSortProtection(void) {
    T_OBJET *ptrobj = &ListObjet[NUM_PERSO];

    ProtectActif ^= 1;

    if (ProtectActif & 1) {
        ptrobj->Flags |= NO_CHOC;
        ThrowExtraProtection(NUM_PERSO);
    } else {
        ptrobj->Flags &= ~(NO_CHOC);
        StopProtectSamples();
        AnnuleExtraProtection();
    }
}

//──────────────────────────────────────────────────────────────────────────

void PlayProtectSamples(T_EXTRA *ptrextra) {
    S32 x, y, z;

    x = ptrextra->PosX;
    y = ptrextra->PosY;
    z = ptrextra->PosZ;

    ParmSampleVolume = 50;

#ifdef LBA_EDITOR
    if (!IsSamplePlaying(NUM_SAMPLE(COMMON_NUM_DEF, SAMPLE_PROTECTION))) {
        HQ_3D_MixSample(COMMON_NUM_DEF, SAMPLE_PROTECTION,
                        0x1000, 0, 0,
                        x, y, z);
    } else {
        HQ_3D_ChangePanSample(NUM_SAMPLE(COMMON_NUM_DEF, SAMPLE_PROTECTION), x, y, z);
    }

    if (ptrextra->Flags & EXTRA_CLIGNOTE) {
        ParmSampleVolume = 50;

        if (!IsSamplePlaying(NUM_SAMPLE(COMMON_NUM_DEF, SAMPLE_PROTECTION_ALARME))) {
            HQ_3D_MixSample(COMMON_NUM_DEF, SAMPLE_PROTECTION_ALARME,
                            0x1000, 0, 0,
                            x, y, z);
        } else {
            HQ_3D_ChangePanSample(NUM_SAMPLE(COMMON_NUM_DEF, SAMPLE_PROTECTION_ALARME), x, y, z);
        }
    }
#else
    if (!IsSamplePlaying(SAMPLE_PROTECTION)) {
        HQ_3D_MixSample(SAMPLE_PROTECTION,
                        0x1000, 0, 0,
                        x, y, z);
    } else {
        HQ_3D_ChangePanSample(SAMPLE_PROTECTION, x, y, z);
    }

    if (ptrextra->Flags & EXTRA_CLIGNOTE) {
        ParmSampleVolume = 50;

        if (!IsSamplePlaying(SAMPLE_PROTECTION_ALARME)) {
            HQ_3D_MixSample(SAMPLE_PROTECTION_ALARME,
                            0x1000, 0, 0,
                            x, y, z);
        } else {
            HQ_3D_ChangePanSample(SAMPLE_PROTECTION_ALARME, x, y, z);
        }
    }
#endif
}

//──────────────────────────────────────────────────────────────────────────
void StopProtectSamples(void) {
#ifdef LBA_EDITOR
    HQ_StopOneSample(NUM_SAMPLE(COMMON_NUM_DEF, SAMPLE_PROTECTION));
    HQ_StopOneSample(NUM_SAMPLE(COMMON_NUM_DEF, SAMPLE_PROTECTION_ALARME));
#else
    HQ_StopOneSample(SAMPLE_PROTECTION);
    HQ_StopOneSample(SAMPLE_PROTECTION_ALARME);
#endif
}
