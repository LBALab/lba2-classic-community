/*══════════════════════════════════════════════════════════════════════════*

	    ██████┐ ██████┐ ██████┐ █████┐  ██████┐ ██████┐ ██████┐
	    ██┌───┘ ██┌─██│ ██┌───┘ ██┌─██┐ └─██┌─┘ └─██┌─┘ ██┌───┘
	    ██│     ██████│ █████┐  ██│ ██│   ██│     ██│   ██████┐
	    ██│     ██┌██┌┘ ██┌──┘  ██│ ██│   ██│     ██│   └───██│
	    ██████┐ ██│└██┐ ██████┐ █████┌┘ ██████┐   ██│   ██████│
	    └─────┘ └─┘ └─┘ └─────┘ └────┘  └─────┘   └─┘   └─────┘

 *══════════════════════════════════════════════════════════════════════════*/
/*──────────────────────────────────────────────────────────────────────────*/

#include "C_EXTERN.H"

#include <SVGA/SCREEN.H>
#include <SVGA/VIDEO.H>
#include <SYSTEM/KEYBOARD.H>
#include <SYSTEM/LE.H>

#include <stddef.h>
#include "AMBIANCE.H"
#include "CREDITS_SPACING.H" /* credits_spacing (#422) */
#include "INPUT.H"           /* MyKey */
#include "UI_CANVAS.H"

/* The on-disk record layout (S_CRED_OBJ_2_DISK), the size assertions, and
 * the parser itself all live in CREDITS_PARSE.{H,CPP} so tests/credits/ can
 * exercise them without linking the rest of the game. See issue #65 and
 * docs/ABI.md. */

#define GridSizeX 40000
#define GridSizeZ 40000

#define SPEED_ROT 1100

U8 *PalCredits;

/*══════════════════════════════════════════════════════════════════════════*/

U8 *NextLine(U8 *ptr) {
    while (*ptr >= 32)
        ptr++;
    while (*ptr < 32)
        ptr++;

    return ptr;
}

/*──────────────────────────────────────────────────────────────────────────*/
void InitXplPalette(U8 *ptrxpl) {
    XPL_HEADER *xplh;

    xplh = (XPL_HEADER *)ptrxpl;

    PalCredits = ptrxpl + xplh->OffsetPalette;
    PtrCLUTFog = ptrxpl + xplh->OffsetFog;
    PtrCLUTGouraud = PtrCLUTFog;
    PtrTransPal = ptrxpl + xplh->OffsetTransp;
    PalLevel = xplh->ShadeNormalLevel;
    FogCoul = xplh->FogCoul;
}

//----------------------------------------------------------------------------

int sub_qsort(const void *a, const void *b) {
    T_SORT *pta = (T_SORT *)a;
    T_SORT *ptb = (T_SORT *)b;

    return (ptb->Z - pta->Z);
}

//----------------------------------------------------------------------------

#define InitTri()     \
    {                 \
        NbTriObj = 0; \
    }

//----------------------------------------------------------------------------

void AddTri(S32 type, S32 num) {
    // mettre une protection depassement list
    T_SORT *ptrtri = &ListTri[NbTriObj];

    ptrtri->NumObj = type;
    ptrtri->Z = Z0;
    ptrtri->Num = num;
    NbTriObj++;
}

//----------------------------------------------------------------------------

#define DoTri() qsort(ListTri, NbTriObj, sizeof(T_SORT), sub_qsort);

/*──────────────────────────────────────────────────────────────────────────*/

#define PtrCredits ((U8 *)ScreenAux)

// where the walkers head for
#define HELLO_X 24000
#define HELLO_Z 20320

// a walker stops to wave this far before its DestX, DestZ
#define HELLO_DISTANCE 550

/*──────────────────────────────────────────────────────────────────────────*/
// credits_spacing: the angle for a walker about to come in, clear of the others
static S32 SpacedAngle(S32 angle, S32 ring, const S_CRED_OBJ_2 *objects, S32 nb) {
    T_CREDITS_OTHER others[CRED_MAX_OBJECTS];
    S32 count = 0;
    S32 n;

    // Twinsen and Zoe, the first two, stand in the middle. Whoever stood in a place
    // that is used again is not seen: a whole round ago, well inside any ring to come.
    for (n = 2; n < nb; n++) {
        const S_CRED_OBJ_2 *obj = &objects[n];

        // not in yet: about to be (this one), or never so far
        if (obj->Flag == 1 OR obj->DestX == 0)
            continue;

        others[count].Angle = GetAngle2D(HELLO_X, HELLO_Z, obj->Obj.X, obj->Obj.Z);
        others[count].Distance = (S32)Distance2D(HELLO_X, HELLO_Z, obj->Obj.X, obj->Obj.Z);
        others[count].Active = obj->Flag != 0;
        count++;
    }

    return CreditsSpacing_Angle(angle, ring + HELLO_DISTANCE, others, count);
}

/*──────────────────────────────────────────────────────────────────────────*/

S32 GamePlayCredits(const char *file_name, S32 mode) {
    S32 flagexit = FALSE;
    S32 flag = 1;
    S32 n;
    S32 x0, y0, x1, y1;
    S32 xc;
    U8 *ptrlist;
    U8 *ptrl;
    U8 *ptr;
    S32 nbl;
    S32 dx, xf, yf;
    S32 y;
    S32 timer;
    S32 i;
    S32 flagframe;
    S32 finished;
    S32 angle;
    S32 player_stop;

    S32 type;
    S32 NbMovingObj;
    S32 nextobj;
    S32 a;
    S32 scrolltimer;

    S32 NbObjects;

    //	U8      *LbaFont ;
    S32 FontBoxY0;
    S32 FontBoxY1;
    //	S32     FontTab ;
    S32 FontHeight;
    S32 distance;
    T_SORT *ptrtri;

    S_CRED_OBJ_2 *ptrcrdobj;
    S_CRED_OBJ_2 *ptrobj;

    if (!ScreenAux) {
        fprintf(stderr, "[credits] aborting: ScreenAux is NULL\n");
        return TRUE;
    }

    // chargement de la ressource
    if ((HQF_ResSize(file_name, 0) + RECOVER_AREA) > (ModeDesiredX * ModeDesiredY + RECOVER_AREA) * 2) {
#if defined(DEBUG_TOOLS) || defined(TEST_TOOLS)
        PalOne(255, 255, 255, 255);
        PalOne(0, 0, 0, 0);
        CoulText(255, 0);
        Message("Erreur: lba2.hqr trop grand !", TRUE);
#endif
        return TRUE;
    }

    // chargement de la ressource
    if (!Load_HQR(file_name, PtrCredits, 0)) {
        return FALSE;
    }

    ptr = PtrCredits;

    /* Hand the loaded blob to the pure parser. Nothing on the parse path
     * touches game globals, so it is host-testable in isolation —
     * see tests/credits/test_credits_parse.cpp. (issue #65) */
    static S_CRED_OBJ_2 s_cred_objects[CRED_MAX_OBJECTS];
    {
        S_CRED_PARSED_OFFSETS parsed[CRED_MAX_OBJECTS];
        const S32 blob_size = HQF_ResSize(file_name, 0);
        const S32 rc = ParseCreditsBlob(PtrCredits, blob_size, parsed, CRED_MAX_OBJECTS);
        if (rc < 0) {
            fprintf(stderr, "[credits] aborting: ParseCreditsBlob rc=%d\n", (int)rc);
            return TRUE;
        }
        NbObjects = rc;
        memset(s_cred_objects, 0, sizeof(S_CRED_OBJ_2) * NbObjects);
        for (S32 i = 0; i < NbObjects; i++) {
            s_cred_objects[i].OffBody = parsed[i].OffBody;
            s_cred_objects[i].OffAnim[0] = parsed[i].OffAnim[0];
            s_cred_objects[i].OffAnim[1] = parsed[i].OffAnim[1];
        }
        ptrcrdobj = s_cred_objects;

        /* The blob is little-endian. Convert what the renderer and the
           animation code read through typed pointers once, here: the palette
           header and each distinct embedded body and animation. Nothing to do
           on a little-endian CPU. */
        if (LBA_BIG_ENDIAN) {
            const S32 offXpl = ReadLE_S32(PtrCredits + offsetof(S_CRED_INFOS_2, OffXpl));
            if (offXpl > 0 && offXpl + (S32)sizeof(XPL_HEADER) <= blob_size)
                FromLE32InPlace(PtrCredits + offXpl, sizeof(XPL_HEADER) / 4);
            S32 done[CRED_MAX_OBJECTS * 3];
            S32 nbdone = 0;
            for (S32 i = 0; i < NbObjects; i++) {
                const S32 offs[3] = {parsed[i].OffBody, parsed[i].OffAnim[0], parsed[i].OffAnim[1]};
                for (S32 k = 0; k < 3; k++) {
                    const S32 off = offs[k];
                    S32 seen = 0;
                    for (S32 d = 0; d < nbdone; d++)
                        seen |= (done[d] == off);
                    if (seen || off <= 0 || off + 8 > blob_size)
                        continue;
                    done[nbdone++] = off;
                    if (k == 0) {
                        ObjectBodyFromLE(PtrCredits + off, blob_size - off);
                    } else {
                        // 8-byte header (frames, groups), then frames of (groups + 1) * 8 bytes
                        const S32 frames = ReadLE_U16(PtrCredits + off);
                        const S32 groups = ReadLE_U16(PtrCredits + off + 2);
                        const S32 size = 8 + frames * (groups + 1) * 8;
                        if (size <= blob_size - off)
                            AnimFromLE(PtrCredits + off, size);
                    }
                }
            }
        }
    }

    InitObjects(BufferAnim, SIZE_BUFFER_ANIM, NULL, NULL);

    /*	char tmpFilePath[ADELINE_MAX_PATH];
	GetResPath(tmpFilePath, ADELINE_MAX_PATH, RESS_HQR_NAME);
	if( !Load_HQR( tmpFilePath, PtrXplPalette, RESS_XPL0 ) )
		TheEnd( ERROR_NOT_FOUND_FILE, tmpFilePath ) ;
	LastIdxPalette = RESS_XPL0 ;
*/
    LastIdxPalette = -1;

    InitXplPalette(PtrCredits + ReadLE_S32(PtrCredits + offsetof(S_CRED_INFOS_2, OffXpl)));
    //	Palette( PalCredits ) ;
    if (PtrPal)
        FadeToBlackAndSamples(PtrPal);
    HQ_StopSample();

    x0 = 0;
    y0 = 0;
    x1 = ModeDesiredX - 1;
    y1 = ModeDesiredY - 1;

    /* With UiScale the text is in the canvas's pixels, painted over the frame, and the
       people fill as much of its height as they do of the original's 480 rows. */
    const UiScaleHold hold;
    const S32 scaled = Canvas_ScalesUi();
    const S32 focal = scaled ? 600 * (S32)ModeDesiredY / 480 : 600;
    Canvas_BeginFrame();

    xc = UiRoom_W() / 2;

    SetProjection((x0 + x1) / 2, (y0 + y1) / 2, 1000, focal, focal);
    //	SetPosCamera( 26790, 2122, 16583 ) ;
    //	SetTargetCamera( 23552, 1536, 20480, 0 ) ;
    SetFollowCamera(23552, 1536, 20480, 75, 2500, 0, 5000);
    SetLightVector(600, 1500, 0);

    ClipZFar = 14000;
    StartZFog = 5000;
    SetFog(StartZFog, ClipZFar);

    /*	LbaFont = PtrCredits + ptrinfos->OffBigFont ;
	FontTab = 20 ;
	SetFont( LbaFont, 2, 8 ) ;
*/
    //	FontBoxY0 = 6 ;
    FontBoxY0 = 0;
    FontBoxY1 = 35;
    FontHeight = 40;

    //	ColorFont( LBAWHITE ) ;

    BoxReset();
    SetClearColor((U8)FogCoul);
    Cls();
    CopyScreen(Log, Screen);

    // test fade game screen (mettre new shadebox en lib
    //	LoadPCX( "f:\\projet\\lba2\\tools\\credits\\lba2_end.pcx", Log, NULL, NULL, Screen /* paldummy */ ) ;
    //	CopyScreen( Log, Screen ) ;
    //	FullFlip() ;

    memset(PtrZBuffer, 255, ModeDesiredX * ModeDesiredY * 2); // Clear ZBuffer

    if (mode) // happy end
    {
        // Twinsen
        ptrobj = ptrcrdobj;
        ObjectClear(&ptrobj->Obj);
        ptrobj->Obj.X = 24248;
        ptrobj->Obj.Y = 331;
        ptrobj->Obj.Z = 20336;
        ptrobj->Obj.Beta = 2990;
        ObjectInitBody(&ptrobj->Obj, PtrCredits + ptrobj->OffBody);
        ObjectInitAnim(&ptrobj->Obj, PtrCredits + ptrobj->OffAnim[0]);
        ObjectInitTexture(&ptrobj->Obj, BufferTexture);
        ptrobj->Flag = 99;

        // set further frame

        // Zoe + babycar
        ptrobj++;
        ObjectClear(&ptrobj->Obj);
        ptrobj->Obj.X = 23802;
        ptrobj->Obj.Y = 500;
        ptrobj->Obj.Z = 20320;
        ptrobj->Obj.Beta = 1024;
        ObjectInitBody(&ptrobj->Obj, PtrCredits + ptrobj->OffBody);
        ObjectInitAnim(&ptrobj->Obj, PtrCredits + ptrobj->OffAnim[0]);
        ObjectSetFrame(&ptrobj->Obj, 6);
        ObjectInitTexture(&ptrobj->Obj, BufferTexture);
        ptrobj->Flag = 99;

        // fade background
        /*		scrolltimer = TimerRefHR ;
		while( TimerRefHR-scrolltimer < 1000 * 2 + 200 )
		{
			CopyScreen( Screen, Log ) ;
			ShadeBoxBlk( 0,0, ModeDesiredX-1, ModeDesiredY-1,
				BoundRegleTrois( 0, PalLevel, 1000*2, TimerRefHR-scrolltimer ) ) ;
			BoxStaticAdd( 0,0, ModeDesiredX-1, ModeDesiredY-1 ) ;
*/
        Switch_Fillers(FILL_POLY_FOG_NZW);
        SetCLUT(PalLevel);

        // display Zoe + babycar
        ptrobj = ptrcrdobj + 1;
        ObjectSetInterAnim(&ptrobj->Obj);
        if (ObjectDisplay(&ptrobj->Obj)) {
            BoxMovingAdd(ScreenXMin, ScreenYMin, ScreenXMax, ScreenYMax);
        }

        // display twinsen
        ptrobj = ptrcrdobj;
        ObjectSetInterAnim(&ptrobj->Obj);
        if (ObjectDisplay(&ptrobj->Obj)) {
            BoxMovingAdd(ScreenXMin, ScreenYMin, ScreenXMax, ScreenYMax);
        }

        //		}
    }
    /*	else		// rolling demo credits
	{
		FadeToBlack( PtrPal ) ;
	}
*/

    BoxUpdate();

    FadeToPal(PalCredits);

    /*	SetClearColor( (U8)FogCoul ) ;
	Cls() ;
	CopyScreen( Log, Screen ) ;
	BoxStaticFullflip() ;
	Palette( PalCredits ) ;
*/
    //	BoxReset();

    ptr = ptrl = ptrlist = PtrCredits + ReadLE_S32(PtrCredits + offsetof(S_CRED_INFOS_2, OffTxt));

    nbl = UiRoom_H() / FontHeight;

    /*        // test si vsync valide
	timer = 0 ;
//        VSync() ;
	ManageSystem()  ;
	for( n=0; n<10; n++ )
	{
		i = TimerRefHR          ;
//                VSync()                 ;
		ManageSystem()          ;
		timer += TimerRefHR - i ;
	}
	timer /= 10 ;
	vsync = FALSE ;
	if( (timer >= (1000/101)) AND (timer <= (1000/55)) )    vsync = TRUE ;
	//
*/

    y = y1;

    flagexit = FALSE;

    player_stop = FALSE;

    NbMovingObj = 0;
    nextobj = 2;

    timer = TimerRefHR;
    scrolltimer = TimerRefHR;

    // #403: the credits run their own loop outside MainLoop's fixed-timestep
    // simulation, so NPC locomotion (ObjectSetInterDep, driven by TimerRefHR) is
    // otherwise coupled to the render frame rate -- too slow on high-refresh
    // displays, exactly the coupling #358 removed everywhere else. We keep the
    // real clock for input/music/scroll but drive the object loop off a game
    // clock quantized to whole FixedTimestep steps, so ObjectSetInterDep never
    // sees a sub-step delta (its <=/== guards make a held clock a no-op). Off
    // (FixedTimestep == 0) leaves the historical per-frame path untouched.
    U32 creditSimClock = TimerRefHR; // quantized game clock the objects advance on
    U32 creditSimAcc = 0;            // banked real ms not yet applied as whole steps
    U32 creditLastReal = TimerRefHR; // real clock at the previous iteration

    ManageSystem();

    Switch_Fillers(FILL_POLY_FOG_NZW);

    while (!flagexit) {
        ManageSystem();

        MyKey = Key;
        GetInput(0);
        UpdateJoystick();

        // Skip the credits on any keyboard key (Key is set for any key) or any
        // deliberate gamepad button. JoystickButtonPressed() excludes the analog
        // sticks and triggers, which drift/rest past the deadzone and would end
        // the credits by accident. We don't test the Input bitfield here: for the
        // keyboard it's redundant with Key, and it would fold in the pad's
        // stick/trigger movement bits.
        if (MyKey OR JoystickButtonPressed()) {
            player_stop = TRUE;
            goto end_credits;
        }

        // check music
        if (Sample_Driver_Enabled
                AND(TimerRefHR > NextMusicTimer)) {
            PlayMusic(CD_TRACK_CREDITS, FALSE);
        }

        // animated characters

        InitTri();

        // #403: advance the credits object clock only in whole FixedTimestep
        // quanta this frame. At high refresh most frames add 0 steps (the held
        // clock no-ops ObjectSetInterDep, so walkers do not lose distance to
        // per-frame rounding); ~60 fps adds one step (the historical path); a
        // slow frame folds its backlog into a single clamped catch-up jump
        // (FIXED_TIMESTEP_MAX_STEPS mirrors MainLoop's 8). The real clock is
        // restored after the object loop so the scroll and music stay real-time.
        U32 creditRealRef = TimerRefHR;
        S32 creditSteps = 1; // throttle off: one step per frame, the historical path
        if (FixedTimestep > 0) {
            creditSteps = Timer_FixedStepCount(&creditSimAcc, creditRealRef - creditLastReal,
                                               (U32)FixedTimestep, 8);
            creditLastReal = creditRealRef;
            creditSimClock += (U32)creditSteps * (U32)FixedTimestep;
            TimerRefHR = creditSimClock;
        }

        // Spawn walkers at the sim cadence, not the render cadence. Every walker
        // heads to the same "hello" spot, so spacing comes only from the stagger
        // between spawns; spawning per render frame while travel advances per step
        // (above) collapses that stagger at high fps and the walkers bunch up and
        // clip through each other. One spawn per step (bounded by the four-slot
        // cap) keeps the spawn-to-travel ratio frame-rate independent both ways:
        // high refresh skips spawns on held-clock frames, and a slow frame that
        // advances several steps spawns several so the crowd still fills up.
        for (S32 s = 0; s < creditSteps AND NbMovingObj < 4; s++) {
            ptrobj = ptrcrdobj + nextobj;
            ptrobj->Flag = 1;
            NbMovingObj++;

            nextobj++;
            if (nextobj >= NbObjects) {
                nextobj = 2;
            }
        }

        finished = TRUE;

        ptrobj = ptrcrdobj;

        for (n = 0; n < NbObjects; n++, ptrobj++) {
            type = -1;

            switch (ptrobj->Flag) {
            case 0: // attends
                break;

            case 1: // init
                ObjectClear(&ptrobj->Obj);

                a = (Rnd(2048) + 2600) & 4095;

                // mettre rayon dest avec temps
                distance = 800 + (TimerRefHR - timer) / 20 + Rnd(1100);

                if (CreditsSpacing)
                    a = SpacedAngle(a, distance, ptrcrdobj, NbObjects);

                Rotate(0, distance, a);
                ptrobj->DestX = HELLO_X + X0;
                ptrobj->DestZ = HELLO_Z + Z0;

                Rotate(0, 7000, a);

                ptrobj->Obj.X = HELLO_X + X0;
                ptrobj->Obj.Z = HELLO_Z + Z0;

                ptrobj->Obj.Y = 300;

                ptrobj->Obj.Beta = a;

                ptrobj->Flag++;

                ObjectInitBody(&ptrobj->Obj, PtrCredits + ptrobj->OffBody);
                ObjectInitAnim(&ptrobj->Obj, PtrCredits + ptrobj->OffAnim[0]);
                ObjectInitTexture(&ptrobj->Obj, BufferTexture);
                InitBoundAngleMove(&ptrobj->RealAngle, 0, 0, 0);
                ObjectSetInterDep(&ptrobj->Obj);
                // pas de break ;

            case 2: // marche ->Hello pos
                angle = GetAngle2D(ptrobj->Obj.X,
                                   ptrobj->Obj.Z,
                                   ptrobj->DestX,
                                   ptrobj->DestZ);

                // mettre test si beta se retourne target missed
                ChangeSpeedBoundAngleMove(&ptrobj->RealAngle, SPEED_ROT, angle);
                ptrobj->Obj.Beta = GetBoundAngleMove(&ptrobj->RealAngle);

                distance = Distance2D(ptrobj->Obj.X,
                                      ptrobj->Obj.Z,
                                      ptrobj->DestX,
                                      ptrobj->DestZ);
                if (distance <= HELLO_DISTANCE) {
                    ptrobj->Flag++;
                    ObjectInitAnim(&ptrobj->Obj, PtrCredits + ptrobj->OffAnim[1]);
                }
                ObjectSetInterDep(&ptrobj->Obj);
                finished = FALSE;
                type = 0;
                break;

            case 3: // attends bouclage anim hello
                flagframe = ObjectSetInterDep(&ptrobj->Obj);
                if (flagframe & FLAG_LAST_FRAME) {
                    type = 1;
                    ptrobj->Flag = 0;
                    NbMovingObj--;
                } else {
                    type = 0;
                }
                finished = FALSE;
                break;

            case 98: // init premiere anim
                ObjectInitBody(&ptrobj->Obj, PtrCredits + ptrobj->OffBody);
                ObjectInitAnim(&ptrobj->Obj, PtrCredits + ptrobj->OffAnim[0]);
                ObjectInitTexture(&ptrobj->Obj, BufferTexture);
                InitBoundAngleMove(&ptrobj->RealAngle, 0, 0, 0);
                ptrobj->Flag = 99;

            case 99: // boucle forever
                ObjectSetInterDep(&ptrobj->Obj);
                type = 0;
                break;
            }

            if (type != -1) {
                LongWorldRotatePoint(ptrobj->Obj.X, ptrobj->Obj.Y, ptrobj->Obj.Z);

                // un test de pre clip serait bienvenu
                if (LongProjectPoint(X0, Y0, Z0)) {
                    Z0 = CameraZr - Z0; // repere ecran standard
                    if (Z0 < ClipZFar - 2000) {
                        // set body animation only if seen
                        ObjectSetInterFrame(&ptrobj->Obj);

                        // addtri
                        if (type != 1) // 0
                        {
                            AddTri(type, n);
                        } else {
                            // incruste dans fond
                            SetCLUT(PalLevel +
                                    16 * BoundRegleTrois(0, 15,
                                                         ClipZFar - StartZFog,
                                                         Z0 - StartZFog));

                            Switch_Fillers(FILL_POLY_FOG_ZBUFFER);
                            if (ObjectDisplay(&ptrobj->Obj)) {
                                SetClip(ScreenXMin, ScreenYMin, ScreenXMax, ScreenYMax);
                                if ((ClipXMin <= ClipXMax) AND(ClipYMin <= ClipYMax)) {
                                    BoxStaticAdd(ClipXMin, ClipYMin, ClipXMax, ClipYMax);
                                    CopyBlock(ClipXMin, ClipYMin, ClipXMax, ClipYMax, Log, ClipXMin, ClipYMin, Screen);
                                }
                                UnsetClip();
                            }
                            Switch_Fillers(FILL_POLY_FOG_NZW);
                        }
                    }
                }
            }
        }

        // #403: back to the real clock for the scroll, music, and ManageTime's
        // wall-time accumulation on the next iteration.
        if (FixedTimestep > 0)
            TimerRefHR = creditRealRef;

        DoTri();

        // display sorted objs

        ptrtri = ListTri;
        for (n = 0; n < NbTriObj; n++, ptrtri++) {
            switch (ptrtri->NumObj) {
            case 0: // obj
                i = ptrtri->Num;
                ptrobj = ptrcrdobj + i;
                //			ObjPtrMap = PtrCredits + ptrobj->OffTexture ;

                SetCLUT(PalLevel +
                        16 * BoundRegleTrois(0, 15,
                                             ClipZFar - StartZFog,
                                             ptrtri->Z - StartZFog));

                if (ObjectDisplay(&ptrobj->Obj)) {
                    BoxMovingAdd(ScreenXMin, ScreenYMin, ScreenXMax, ScreenYMax);
                }
                break;

#ifdef PLUS_BESOIN
            case 1: // obj incrust
                i = ptrtri->Num;
                ptrobj = ptrcrdobj + i;

                SetCLUT(PalLevel +
                        16 * BoundRegleTrois(0, 15,
                                             ClipZFar - StartZFog,
                                             ptrtri->Z - StartZFog));

                Switch_Fillers(FILL_POLY_FOG_ZBUFFER);
                if (ObjectDisplay(&ptrobj->Obj)) {
                    SetClip(ScreenXMin, ScreenYMin, ScreenXMax, ScreenYMax);
                    if ((ClipXMin <= ClipXMax) AND(ClipYMin <= ClipYMax)) {
                        BoxStaticAdd(ClipXMin, ClipYMin, ClipXMax, ClipYMax);
                        CopyBlock(ClipXMin, ClipYMin, ClipXMax, ClipYMax, Log, ClipXMin, ClipYMin, Screen);
                    }
                    UnsetClip();
                }
                break;
#endif
            }
        }

        // scrolling credits

        // scroll speed regulation by fixed_timer/frame_rate
        /*		y-- ;
		if( y <= -FontHeight )
		{
			y = 0 ;
			ptrl = NextLine( ptrl ) ;
		}
*/
        // scroll y regulated by timer
        y = UiRoom_H() - (TimerRefHR - scrolltimer) / 20;
        if (y <= -FontHeight) {
            y = y + FontHeight;
            ptrl = NextLine(ptrl);
            scrolltimer = TimerRefHR - (UiRoom_H() - y) * 20;
        }

        Canvas_BeginPlay();
        ptr = ptrl;
        for (n = 0; n <= nbl; n++) {
            yf = y + FontHeight * n;

            switch (ptr[0]) {
                //                      case '*':       // line feed
                //                              break ;

            case '.':
                flagexit = TRUE;
                break;

            case '+':
                ColorFont(LBAWHITE);
                break;

            case '-':
                ColorFont(LBAWHITE);
                break;

            case '>':
                ColorFont(189);
                break;
            }

            if (*((char *)ptr + 2)) {
                dx = SizeFont((char *)ptr + 2);
                xf = xc - dx / 2;
                if (scaled) {
                    const PlayInk over;
                    const CanvasClip clip;
                    for (Ink ink(xf, yf, xf + dx, yf + FontBoxY1); ink.Pass();)
                        Font(xf, yf, (char *)ptr + 2);
                } else {
                    Font(xf, yf, (char *)ptr + 2);
                }

                // Magouille pour optimiser mais pour voir les lettres
                // entièrement
                if (strpbrk((char *)ptr, "'$/\""))
                    FontBoxY0 = 0;
                else
                    FontBoxY0 = 6;

                S32 bx0 = xf, by0 = yf + FontBoxY0, bx1 = xf + dx, by1 = yf + FontBoxY1;
                UiRoom_ToScreen(&bx0, &by0, &bx1, &by1);
                BoxMovingAdd(bx0, by0, bx1, by1);
            }

            ptr = NextLine(ptr);
        }

        ManageSystem();

#if defined(DEBUG_TOOLS) || defined(TEST_TOOLS)
        CoulText(LBAWHITE, 0);
        GraphPrintf(0, 610, 470, "%d", NbFramePerSecond);
#endif
        BoxUpdate();
        CmptFrame++;
    }

end_credits:

    InitObjects(BufferAnim, SIZE_BUFFER_ANIM, GivePtrBody, GivePtrAnim);

    SetClearColor(0);
    FlagBlackPal = FALSE;
    FadeToBlack(PalCredits);
    ChoicePalette();
    SetFog(StartZFog, ClipZFar);
    SetCLUT(PalLevel);
    Switch_Fillers(FILL_POLY_TEXTURES);

    return (!player_stop);
}
