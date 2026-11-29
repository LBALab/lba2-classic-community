/*══════════════════════════════════════════════════════════════════════════*

		██████┐ █┐   █┐ █████┐  ██████┐ ██████┐ ██████┐
		██┌─██│ ██┐ ██│ ██┌██│  ██┌─██│ ██┌───┘ ██┌───┘
		██│ ██│ ██████│ ██████┐ ██████│ █████┐  ██████┐
		██│ ██│ ██┌─██│ ██┌─██│ ██┌██┌┘ ██┌──┘  └───██│
		██████│ ██│ ██│ ██████│ ██│└██┐ ██████┐ ██████│
		└─────┘ └─┘ └─┘ └─────┘ └─┘ └─┘ └─────┘ └─────┘

			   (merci Time Commando !!!)

 *══════════════════════════════════════════════════════════════════════════*/

#include "C_EXTERN.H"

#include <GL/RENDER_GL.H>    // GpuScene
#include <GPU/GPURENDERER.H> // GpuRenderer_Shadow*: exterior shadow spans

// One entry per screen scanline: sizes the shadow-fill span tables below and
// bounds the fill loop. Must cover the active ModeResY, so it tracks the
// max supported height (ADELINE_MAX_Y_RES) exactly like TabOffLine[]. Pinning
// it to the native 480 culled every actor shadow below line 480 at above-native
// vertical resolutions (720p dropped 240 lines, 1080p dropped 600).
#define MAX_SCAN_LINES ADELINE_MAX_Y_RES

/*──────────────────────────────────────────────────────────────────────────*/
//▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀
S32 TabCoorPoint[MAX_SCAN_LINES][4];
S32 TabNbPoint[MAX_SCAN_LINES];
S32 MinYTabPoint, MaxYTabPoint;

S32 XS0, YS0, XS1, YS1, XS2, YS2, XS3, YS3;

// True while DrawShadow feeds its spans to the GPU. The exterior terrain
// lives in the offscreen target, not Log, so ShadeBoxBlk has nothing to
// darken there; the spans become alpha-black quads over the target instead.
// With GpuScene the interior room also lives in the FBO: the same spans
// darken it there (flat, no depth) while UseSwShade keeps ShadeBoxBlkOverlay
// for non-zero actor pixels still in the Log — each buffer receives the
// darken its pixels received when they shared one buffer.
static S32 UseGpuShadow = FALSE;
static S32 UseSwShade = TRUE;

// Nearest of the four footprint-corner clip-Zs (GET_ZO space), gathered in
// ProjectShadowExt and given to the GPU as the shadow's ground plane. A span
// passes the GEQUAL depth test when the stored surface is at-or-farther than
// the plane, so the plane must sit at-or-nearer than every ground point the
// footprint covers: the nearest corner (the minimum — smaller GET_ZO is
// nearer) guarantees the footprint's own terrain always passes and the shadow
// paints whole, while anything nearer than that corner — a ridge or wall
// between camera and object — still culls it. An average sits the plane at
// the footprint centre and lets the near half of its own ground cull it,
// cutting every shadow in half.
static S32 ShadowPlaneAZ = 0;

static void ShadeSpan(S32 x0, S32 y, S32 x1) {
    if (UseGpuShadow) {
        GpuRenderer_ShadowSpan(x0, y, x1);
    }
    if (UseSwShade) {
        /* Dual path (UseGpuShadow also set): Log is an overlay, not the
           framebuffer — 0 is transparent and must stay 0 so the FBO shows
           through. Plain ShadeBoxBlk maps 0 through clut[0] (opaque), which
           paints the shadow span as a solid hole over the room and body. */
        if (UseGpuShadow) {
            ShadeBoxBlkOverlay(x0, y, x1, y, ShadowLevel);
        } else {
            ShadeBoxBlk(x0, y, x1, y, ShadowLevel);
        }
    }
}

//▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀
void CalculeLigneOmbre(S32 x1, S32 y1, S32 x2, S32 y2) {
    S32 temp;
    S32 ix;
    S32 x, y;
    S32 hauteur;

    if (y1 > y2) {
        temp = x1;
        x1 = x2;
        x2 = temp;

        temp = y1;
        y1 = y2;
        y2 = temp;
    }

    if ((y2 >= ClipYMin) AND(y1 <= ClipYMax)) {
        hauteur = y2 - y1 + 1;

        ix = WTOF(x2 - x1) / hauteur;

        x = WTOF(x1);

        if (y1 < ClipYMin) {
            x += ix * (ClipYMin - y1 - 1);
            y1 = ClipYMin - 1;
        }

        if (y2 > ClipYMax)
            y2 = ClipYMax;
        x += ix;
        y1++;

        if (y1 < MinYTabPoint)
            MinYTabPoint = y1;
        if (y2 > MaxYTabPoint)
            MaxYTabPoint = y2;

        for (y = y1; y <= y2; y++) {
            if ((U32)y < MAX_SCAN_LINES AND(U32) TabNbPoint[y] < 4) {
                TabCoorPoint[y][TabNbPoint[y]++] = FTOW(x);
            }
            //Plot(FTOW(x),y,15);
            x += ix;
        }
    }
}

//▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀
void DrawOmbre(S32 x0, S32 y0, S32 x1, S32 y1, S32 x2, S32 y2, S32 x3, S32 y3) {
    S32 start_x, start_y;

    S32 qx[5];
    S32 qy[5];

    S32 x[4];
    S32 y[4];

    S32 ax;
    S32 ay;

    S32 b1x, b2x;
    S32 b1y, b2y;

    S32 c1x, c2x, c3x, c4x;
    S32 c1y, c2y, c3y, c4y;

    S32 firstx, inter1x, midx, inter2x, lastx;
    S32 firsty, inter1y, midy, inter2y, lasty;

    S32 n, i;

    x[0] = WTOF(x0);
    y[0] = WTOF(y0);
    x[1] = WTOF(x1);
    y[1] = WTOF(y1);
    x[2] = WTOF(x2);
    y[2] = WTOF(y2);
    x[3] = WTOF(x3);
    y[3] = WTOF(y3);

    start_x = (x0 + x1) >> 1;
    start_y = (y0 + y1) >> 1;

    firstx = (x[0] + x[1]) >> 1; // 0
    firsty = (y[0] + y[1]) >> 1;

    for (n = 0; n < 4; n++) {
        //
        //
        // Génère les valeurs initiales (Niveau 0)
        //
        //

        ax = x[(n + 1) & 3];
        lastx = (ax + x[(n + 2) & 3]) >> 1;

        ay = y[(n + 1) & 3];
        lasty = (ay + y[(n + 2) & 3]) >> 1;

        //
        //
        // Calcule les valeurs intermédiaires (Niveau 1)
        //
        //

        b1x = (firstx + ax) >> 1;
        b2x = (lastx + ax) >> 1;
        midx = (b1x + b2x) >> 1;

        b1y = (firsty + ay) >> 1;
        b2y = (lasty + ay) >> 1;
        midy = (b1y + b2y) >> 1;

        //
        //
        // Calcule les valeurs intermédiaires (Niveau 2)
        //
        //

        c1x = (b1x + firstx) >> 1;
        c2x = (b1x + midx) >> 1;
        inter1x = (c1x + c2x) >> 1;
        c3x = (b2x + midx) >> 1;
        c4x = (b2x + lastx) >> 1;
        inter2x = (c3x + c4x) >> 1;

        c1y = (b1y + firsty) >> 1;
        c2y = (b1y + midy) >> 1;
        inter1y = (c1y + c2y) >> 1;
        c3y = (b2y + midy) >> 1;
        c4y = (b2y + lasty) >> 1;
        inter2y = (c3y + c4y) >> 1;

        //
        // Stocke toutes les valeurs dans le tableau final
        // Puis lance le traçage virtuel
        //

        qx[0] = firstx;
        qx[1] = inter1x;
        qx[2] = midx;
        qx[3] = inter2x;
        qx[4] = lastx;

        qy[0] = firsty;
        qy[1] = inter1y;
        qy[2] = midy;
        qy[3] = inter2y;
        qy[4] = lasty;

        for (i = 0; i < 4; i++) {
            CalculeLigneOmbre(start_x, start_y, FTOW(qx[i + 1]), FTOW(qy[i + 1]));

            start_x = FTOW(qx[i + 1]);
            start_y = FTOW(qy[i + 1]);
        }
        firstx = lastx;
        firsty = lasty;
    }
}

//▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀
void DrawLineShade(S32 x0, S32 z0, S32 x1, S32 z1, S32 x2, S32 z2, S32 x3, S32 z3) {
    S32 y, j, k;
    S32 temp;
    S32 yStart, yEnd;

    MinYTabPoint = ClipYMax;
    MaxYTabPoint = ClipYMin;
    DrawOmbre(x0, z0, x1, z1, x2, z2, x3, z3);

    yStart = MinYTabPoint;
    yEnd = MaxYTabPoint;

    if (yStart < 0)
        yStart = 0;
    if (yEnd > MAX_SCAN_LINES - 1)
        yEnd = MAX_SCAN_LINES - 1;

    for (y = yStart; y <= yEnd; y++) {
        switch (TabNbPoint[y]) {
        case 2: //----------------------------------------------------

            if (TabCoorPoint[y][0] < TabCoorPoint[y][1])
                ShadeSpan(TabCoorPoint[y][0], y, TabCoorPoint[y][1]);
            else
                ShadeSpan(TabCoorPoint[y][1], y, TabCoorPoint[y][0]);
            break;

        case 4: //----------------------------------------------------
            for (j = 0; j <= 2; j++) {
                for (k = 1; k <= 3; k++) {
                    if (TabCoorPoint[y][k] < TabCoorPoint[y][j]) {
                        temp = TabCoorPoint[y][j];
                        TabCoorPoint[y][j] = TabCoorPoint[y][k];
                        TabCoorPoint[y][k] = temp;
                    }
                }
            }

            if (TabCoorPoint[y][0] < TabCoorPoint[y][1])
                ShadeSpan(TabCoorPoint[y][0], y, TabCoorPoint[y][1]);
            else
                ShadeSpan(TabCoorPoint[y][1], y, TabCoorPoint[y][0]);

            if (TabCoorPoint[y][2] < TabCoorPoint[y][3])
                ShadeSpan(TabCoorPoint[y][2], y, TabCoorPoint[y][3]);
            else
                ShadeSpan(TabCoorPoint[y][3], y, TabCoorPoint[y][2]);
            break;
        }

        TabNbPoint[y] = 0; // reinit for next Shadow
    }
}

//▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀
// Version ZVs absolues précalculées
S32 TestZVDecorsXZFull(S32 xw, S32 zw, S32 y0, S32 y1, T_DECORS *objet) {
    if (objet->Body & DEC_INVISIBLE)
        return FALSE;

    if (objet->XMin > xw)
        return FALSE;
    if (objet->XMax < xw)
        return FALSE;

    if (objet->ZMin > zw)
        return FALSE;
    if (objet->ZMax < zw)
        return FALSE;

    if (objet->YMin > y1)
        return FALSE;
    if (objet->YMax < y0)
        return FALSE;

    return TRUE;
}

//▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀
S32 TestZVObjectsXZFull(S32 xw, S32 zw, S32 y0, S32 y1, T_OBJET *objet) {
    S32 ymin, ymax;

    ymin = objet->Obj.Y + objet->YMin;
    ymax = objet->Obj.Y + objet->YMax;

    if (ymin<y0 OR ymin> /*=*/y1 OR ymax > y1)
        return FALSE;
    if (ymax < y0)
        return FALSE;

    if (objet->Obj.Body.Num == -1 OR objet->Flags & INVISIBLE)
        return FALSE;

    if ((objet->Obj.X + objet->XMin) > xw)
        return FALSE;
    if ((objet->Obj.X + objet->XMax) < xw)
        return FALSE;

    if ((objet->Obj.Z + objet->ZMin) > zw)
        return FALSE;
    if ((objet->Obj.Z + objet->ZMax) < zw)
        return FALSE;

    return TRUE;
}

//▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀
S32 ShadowTestDecors = 0;

S32 AdjustShadowDecors(S32 xw, S32 zw, S32 y0, S32 y1) {
    S32 i;
    T_DECORS *ptrd;
    T_LIST_TRI *ptrtri = ListTriExt;

    // decors
    for (i = 0; i < NbObjScreen; i++, ptrtri++) {
        ptrd = ptrtri->PtrDec;

        if (ptrd->Body & DEC_DRAWN OR FirstLoop) {
            if (TestZVDecorsXZFull(xw, zw, y0, y1, ptrd)) {
                y0 = ptrd->YMax;
            }
        }
    }

    return y0;
}

//▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀
S32 ShadowTestObject = 0;

S32 AdjustShadowObjects(S32 xw, S32 zw, S32 y0, S32 y1) {
    S32 i;
    T_OBJET *ptrobj = ListObjet;

    ShadowTestObject = -1;

    // decors
    for (i = 0; i < NbObjets; i++, ptrobj++) {
        if (ptrobj->WorkFlags & WAS_DRAWN OR FirstLoop) {
            if (TestZVObjectsXZFull(xw, zw, y0, y1, ptrobj)) {
                y0 = ptrobj->Obj.Y + ptrobj->YMax;
                ShadowTestObject = i;
            }
        }
    }

    return y0;
}

//▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀
S32 ProjectShadowExt(T_SORT *ptrs, S32 beta) {
    S32 xmin, zmin, xmax, zmax, xw, yw, zw;
    S32 cy;
    S32 altitude_ref;
    S32 dx2, dz2;
    S32 shadowPlaneCount = 0;
    S32 shadowCornerAZ;

    ClearScreenMinMax();

    // reset across object changes; the first corner seeds it and later
    // corners narrow it to the nearest (see the note at ShadowPlaneAZ)
    ShadowPlaneAZ = 0;

    xw = ptrs->Xw;
    yw = ptrs->Yw;
    zw = ptrs->Zw;

    xmin = ptrs->XMin - xw;
    zmin = ptrs->ZMin - zw;
    xmax = ptrs->XMax - xw;
    zmax = ptrs->ZMax - zw;

    dx2 = (xmin + xmax) / 2;
    dz2 = (zmin + zmax) / 2;

    // inclure ici la gestion des objets du decors
    altitude_ref = yw;
    //	altitude_ref = CalculAltitudeObjet( xw, zw );
    altitude_ref = AdjustShadowDecors(xw, zw, altitude_ref, ptrs->YMax /*yw*/);
    altitude_ref = AdjustShadowObjects(xw, zw, altitude_ref, ptrs->YMax /*yw*/);

    ptrs->Yw = altitude_ref; // Pour les recouvrements
    ptrs->YMax = altitude_ref + (ptrs->YMax - yw);

    Rotate(dx2, zmin, beta);

    X0 += xw;
    Z0 += zw;

    cy = CalculAltitudeObjet(X0, Z0, -1);
    cy = AdjustShadowDecors(X0, Z0, cy, altitude_ref);
    cy = AdjustShadowObjects(X0, Z0, cy, altitude_ref);

    if (cy < altitude_ref - ALTITUDE_MAX)
        cy = altitude_ref - ALTITUDE_MAX;
    else if (cy > altitude_ref + ALTITUDE_MAX)
        cy = altitude_ref + ALTITUDE_MAX;

    LongWorldRotatePoint(X0, cy, Z0);
    shadowCornerAZ = (S32)GET_ZO(CameraZr - Z0);
    if (shadowPlaneCount == 0 || shadowCornerAZ < ShadowPlaneAZ)
        ShadowPlaneAZ = shadowCornerAZ;
    shadowPlaneCount++;
    if (!LongProjectPoint(X0, Y0, Z0)) {
        return FALSE;
    }
    XS0 = Xp;
    YS0 = Yp;
    AdjustScreenMinMax();

    Rotate(xmin, dz2, beta);

    X0 += xw;
    Z0 += zw;

    cy = CalculAltitudeObjet(X0, Z0, -1);
    cy = AdjustShadowDecors(X0, Z0, cy, altitude_ref);
    cy = AdjustShadowObjects(X0, Z0, cy, altitude_ref);

    if (cy < altitude_ref - ALTITUDE_MAX)
        cy = altitude_ref - ALTITUDE_MAX;
    else if (cy > altitude_ref + ALTITUDE_MAX)
        cy = altitude_ref + ALTITUDE_MAX;

    LongWorldRotatePoint(X0, cy, Z0);
    shadowCornerAZ = (S32)GET_ZO(CameraZr - Z0);
    if (shadowPlaneCount == 0 || shadowCornerAZ < ShadowPlaneAZ)
        ShadowPlaneAZ = shadowCornerAZ;
    shadowPlaneCount++;
    if (!LongProjectPoint(X0, Y0, Z0)) {
        return FALSE;
    }
    XS1 = Xp;
    YS1 = Yp;
    AdjustScreenMinMax();

    Rotate(dx2, zmax, beta);

    X0 += xw;
    Z0 += zw;

    cy = CalculAltitudeObjet(X0, Z0, -1);
    cy = AdjustShadowDecors(X0, Z0, cy, altitude_ref);
    cy = AdjustShadowObjects(X0, Z0, cy, altitude_ref);

    if (cy < altitude_ref - ALTITUDE_MAX)
        cy = altitude_ref - ALTITUDE_MAX;
    else if (cy > altitude_ref + ALTITUDE_MAX)
        cy = altitude_ref + ALTITUDE_MAX;

    LongWorldRotatePoint(X0, cy, Z0);
    shadowCornerAZ = (S32)GET_ZO(CameraZr - Z0);
    if (shadowPlaneCount == 0 || shadowCornerAZ < ShadowPlaneAZ)
        ShadowPlaneAZ = shadowCornerAZ;
    shadowPlaneCount++;
    if (!LongProjectPoint(X0, Y0, Z0)) {
        return FALSE;
    }
    XS2 = Xp;
    YS2 = Yp;
    AdjustScreenMinMax();

    Rotate(xmax, dz2, beta);

    X0 += xw;
    Z0 += zw;

    cy = CalculAltitudeObjet(X0, Z0, -1);
    cy = AdjustShadowDecors(X0, Z0, cy, altitude_ref);
    cy = AdjustShadowObjects(X0, Z0, cy, altitude_ref);

    if (cy < altitude_ref - ALTITUDE_MAX)
        cy = altitude_ref - ALTITUDE_MAX;
    else if (cy > altitude_ref + ALTITUDE_MAX)
        cy = altitude_ref + ALTITUDE_MAX;

    LongWorldRotatePoint(X0, cy, Z0);
    shadowCornerAZ = (S32)GET_ZO(CameraZr - Z0);
    if (shadowPlaneCount == 0 || shadowCornerAZ < ShadowPlaneAZ)
        ShadowPlaneAZ = shadowCornerAZ;
    shadowPlaneCount++;
    if (!LongProjectPoint(X0, Y0, Z0)) {
        return FALSE;
    }
    XS3 = Xp;
    YS3 = Yp;
    AdjustScreenMinMax();

    //	UnsetClip() ;
    SetClip(ScreenXMin, ScreenYMin, ScreenXMax, ScreenYMax);

    return TRUE;
}

//▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀
void DrawShadow() {
    UseGpuShadow = FALSE;
    UseSwShade = TRUE;
    if (CubeMode == CUBE_EXTERIEUR AND GpuRenderer_IsActive()) {
        GpuRenderer_ShadowBegin((S32)ShadowLevel, ShadowPlaneAZ);
        UseGpuShadow = TRUE;
        UseSwShade = FALSE; /* room/terrain is in the FBO, not Log */
    } else if (CubeMode == CUBE_INTERIEUR AND GpuScene AND
                               GpuRenderer_IsActive()) {
        /* Dual path: flat GPU spans darken the FBO room; ShadeBoxBlkOverlay
           keeps darkening non-zero actor pixels still sitting in the Log
           (index 0 stays transparent so the FBO body shows through). */
        GpuRenderer_ShadowBeginFlat((S32)ShadowLevel);
        UseGpuShadow = TRUE;
        UseSwShade = TRUE;
    }

    DrawLineShade(XS0, YS0, XS1, YS1, XS2, YS2, XS3, YS3);

    if (UseGpuShadow) {
        GpuRenderer_ShadowEnd();
        UseGpuShadow = FALSE;
    }
    UseSwShade = TRUE;

    //	BoxMovingAdd( ClipXMin, ClipYMin, ClipXMax, ClipYMax ) ;

#ifdef LBA_EDITOR
    if (FlagInfos & INFO_DRAW_ZV) {
        Line(XS0, YS0, XS1, YS1, BLUE);
        Line(XS1, YS1, XS2, YS2, BLUE);
        Line(XS2, YS2, XS3, YS3, BLUE);
        Line(XS3, YS3, XS0, YS0, BLUE);
    }
#endif
}
