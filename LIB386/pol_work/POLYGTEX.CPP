/*
; **************************************************************************
; **************************************************************************
; **************************************************************************
; ***                                                                    ***
; ***                         POLYGON LIBRARY                            ***
; ***                                                                    ***
; **************************************************************************
; ***                                                                    ***
; ***                         (Adeline Software Intl.)                   ***
; ***                           1995-96-97                               ***
; ***                                                                    ***
; **************************************************************************
; **************************************************************************
; **************************************************************************
*/

#include <POLYGON/POLYGTEX.H>
#include <POLYGON/POLYFILT.H>

#include <POLYGON/POLY.H>
#include <SVGA/SCREEN.H>

#include <stdio.h>
#include <SYSTEM/DEBUG_TRACES.H>

/* Ordered dither on the Gouraud shade row. The baked vertex light is 4 bits,
   the CLUT holds 16 shade rows per fog band and the palette ramps are 16 steps,
   so three 16-step quantisations land on top of each other and a large lit
   surface steps visibly. Dithering trades a little spatial noise for one extra
   effective level. 0 = off and bit-exact with the original. */
S32 GfxDitherShading = 0;

/* A 4x4 Bayer matrix from half a row under to half a row over, added to the light
   before its row is taken. The light the fillers step already has the half that
   rounds it to the nearest row (Calc_TextureGouraudLeftSlopeFPU), so the matrix is
   centred on 0: each row is drawn as often as the light is near it, and the
   surface keeps its brightness. No entry reaches the half itself, so a light on a
   row, or within 7/256 of one, draws that row alone. An evenly lit piece of ground
   is always there, its light being a whole number of rows. */
static const S8 GTEX_Bayer4[16] = {119, -9, 87, -41, -73, 55, -105, 23,
                                   71, -57, 103, -25, -121, 7, -89, 39};

/* Shade row for a pixel, as it lands in bits 8..15 of the CLUT index. Takes the
   enable as an argument so the inner loop tests a register rather than reloading
   a global the compiler cannot prove is loop-invariant; callers hoist it once
   per span. Bit-exact with the plain expression when dithering is off. */
static U32 GTEX_ShadeRow(S32 dither, U32 decZ_gour, U32 px, U32 py) {
    if (!dither)
        return decZ_gour & 0xFF00;

    const U32 light = (decZ_gour + GTEX_Bayer4[((py & 3) << 2) | (px & 3)]) & 0xFFFF;
    /* Saturate rather than wrap: the row must stay inside the 16-row CLUT window
       (POLY.CPP builds it as PtrCLUTFog + ((defaultline << 8) & 0xF000)). Past
       either end is another fog band, whose near row is the opposite end of the
       ramp. A light under 0 has bit 15 set. */
    if (light > 0xFFF)
        return (light & 0x8000) ? 0 : 0xF00;
    return light & 0xF00;
}

PTR_U8 GTEX_PtrLog = (PTR_U8)0x12345678;
PTR_U8 GTEX_PtrCLUT = (PTR_U8)0x12345678;
PTR_U16 GTEX_PtrZBuffer1 = NULL;
PTR_U16 GTEX_PtrZBufferPatch = NULL;
PTR_U8 GTEX_PtrMap2 = (PTR_U8)0x12345678;
PTR_U8 GTEX_PtrMapPatch = (PTR_U8)0x12345678;
U32 GTEX_RepMask2 = 0x12345678;
U32 GTEX_RepMaskPatch = 0x12345678;
U32 GTEX_DecZBuf_Gour = 0x12345678;
U32 GTEX_DecMapU = 0x12345678;
U32 GTEX_DecMapU2 = 0x12345678;
U32 GTEX_DecMapV_Gour = 0x12345678;
U32 GTEX_DecMapV_Gour2 = 0x12345678;
U32 GTEX_DecMapV_IntZBuf = 0x12345678;
U8 GTEX_IntMapV = 0x12;
U8 GTEX_IntMapV2 = 0x12;
U8 GTEX_IntMapU = 0x12;
U8 GTEX_IntMapU2 = 0x12;

// Verified
S32 Filler_TextureGouraud(U32 nbLines, U32 fillCurXMin, U32 fillCurXMax) {
    LIB386_TRACE_CPP("Filler_TextureGouraud", "1", "nbLines=%u xmin=0x%08x xmax=0x%08x", nbLines, fillCurXMin, fillCurXMax);
    LIB386_TRACE_CPP("Filler_TextureGouraud", "1b", "LeftSlope=%d RightSlope=%d curY=%d offLine=%p",
                     Fill_LeftSlope, Fill_RightSlope, Fill_CurY, (void *)Fill_CurOffLine);
    LIB386_TRACE_CPP("Filler_TextureGouraud", "1c", "U_XS=%d V_XS=%d W_XS=%d ZBuf_XS=%d G_XS=%d",
                     Fill_MapU_XSlope, Fill_MapV_XSlope, Fill_W_XSlope, Fill_ZBuf_XSlope, Fill_Gouraud_XSlope);
    LIB386_TRACE_CPP("Filler_TextureGouraud", "1d", "U_LS=%d V_LS=%d W_LS=%d ZBuf_LS=%d G_LS=%d",
                     Fill_MapU_LeftSlope, Fill_MapV_LeftSlope, Fill_W_LeftSlope, Fill_ZBuf_LeftSlope, Fill_Gouraud_LeftSlope);
    LIB386_TRACE_CPP("Filler_TextureGouraud", "1e", "curU=%d curV=%d curW=%d curZBuf=%u curG=%d patch=%u",
                     Fill_CurMapUMin, Fill_CurMapVMin, Fill_CurWMin, Fill_CurZBufMin, Fill_CurGouraudMin, Fill_Patch);
    LIB386_TRACE_CPP("Filler_TextureGouraud", "1", "entry");
    U32 count = nbLines + 1;
    U8 *curOffLine = Fill_CurOffLine;
    U32 u = Fill_CurMapUMin;
    U32 v = Fill_CurMapVMin;
    Fill_CurY += count;
    U32 patch = Fill_Patch - 1;

    if (patch == 0) {
        Fill_Patch = patch;

        GTEX_PtrMapPatch = PtrMap;
        GTEX_PtrCLUT = PtrCLUTGouraud;
        GTEX_DecMapU = Fill_MapU_XSlope << 16;
        GTEX_IntMapU = (Fill_MapU_XSlope >> 16) & 0xFF;
        GTEX_IntMapV = (Fill_MapV_XSlope >> 16) & 0xFF;
        GTEX_DecMapV_Gour = (Fill_MapV_XSlope << 16) | ((Fill_Gouraud_XSlope >> 8) & 0xFFFF);
        GTEX_RepMaskPatch = RepMask;
    } else {
        // @@Each_Line:
        curOffLine += ScreenPitch;
        fillCurXMin += Fill_LeftSlope;
        fillCurXMax += Fill_RightSlope;
        u += Fill_MapU_LeftSlope;
        v += Fill_MapV_LeftSlope;
        Fill_CurGouraudMin += Fill_Gouraud_LeftSlope;
    }

    while (1) {
        U32 diffX = (fillCurXMax >> 16) - (fillCurXMin >> 16);
        if ((fillCurXMax >> 16) > (fillCurXMin >> 16)) {
            U8 *screen = (fillCurXMin >> 16) + curOffLine;

            U32 lineV = v;
            U32 lineU = u;
            U32 curGouraudMin = Fill_CurGouraudMin;
            // Load 1st dst cache line
            U32 factor = (fillCurXMin & 0xFFFF) ^ 0xFFFF;
            if (diffX > 16) {
                // Simple multiply for sub-pixel adjustment, matching assembly imul instruction
                S32 addGouraud = (S32)(((S64)(S32)factor * (S64)(S32)Fill_Gouraud_XSlope) >> 16);
                curGouraudMin += addGouraud;

                S32 addU = (S32)(((S64)(S32)factor * (S64)(S32)Fill_MapU_XSlope) >> 16);
                lineU += addU;

                S32 addV = (S32)(((S64)(S32)factor * (S64)(S32)Fill_MapV_XSlope) >> 16);
                lineV += addV;

                // There was some @@Preload code here, but it did nothing other
                // than reading some bytes but not doing anything with it. It
                // also had the comment "Load dst in WB cache", which means nothing
                // to me. I'm guessing it was some kind of prefetching, but I'm
                // not sure. I'm leaving it out for now.
            }

            U32 gouraudXSlope = Fill_Gouraud_XSlope;
            gouraudXSlope = (gouraudXSlope & 0xFFFF00FF) | (((lineV >> 16) & 0xFF) << 8);
            U32 decU = lineU << 16; // esi
            gouraudXSlope = (gouraudXSlope & 0xFFFFFF00) | ((lineU >> 16) & 0xFF);
            U32 decV = (lineV << 16) | (curGouraudMin >> 8) & 0xFFFF; // edx
            U32 colorIndex = (curGouraudMin >> 8) & 0xFFFF;           // ebx
            U32 mask = RepMask & gouraudXSlope;                       // eax
            do {
                colorIndex = (colorIndex & 0xFFFFFF00) | GTEX_PtrMapPatch[mask];

                U8 carry = (decU > (0xFFFFFFFF - GTEX_DecMapU));
                decU += GTEX_DecMapU;
                mask = (mask & 0xFFFFFF00) | (((GTEX_IntMapU & 0xFF) + carry + (mask & 0xFF)) & 0xFF);

                carry = (decV > (0xFFFFFFFF - GTEX_DecMapV_Gour));
                decV += GTEX_DecMapV_Gour;
                mask = (mask & 0xFFFF00FF) | (((((mask >> 8) & 0xFF) + (GTEX_IntMapV & 0xFF) + carry) & 0xFF) << 8);

                colorIndex = (colorIndex & 0xFFFFFF00) | GTEX_PtrCLUT[colorIndex];

                *screen = colorIndex & 0xFF;
                screen++;

                colorIndex = (colorIndex & 0xFFFF00FF) | (decV & 0xFF00);

                mask &= RepMask;
                --diffX;
            } while (diffX);
        }
        // @@EndScanLine:
        if (!--count)
            break;

        curOffLine += ScreenPitch;
        fillCurXMin += Fill_LeftSlope;
        fillCurXMax += Fill_RightSlope;
        u += Fill_MapU_LeftSlope;
        v += Fill_MapV_LeftSlope;
        Fill_CurGouraudMin += Fill_Gouraud_LeftSlope;
    }

    Fill_CurXMin = fillCurXMin;
    Fill_CurXMax = fillCurXMax;
    Fill_CurOffLine = curOffLine;
    Fill_CurMapUMin = u;
    Fill_CurMapVMin = v;

    return Triangle_ReadNextEdge(NULL, NULL);
}

// Verified
S32 Filler_TextureDither(U32 nbLines, U32 fillCurXMin, U32 fillCurXMax) {
    LIB386_TRACE_CPP("Filler_TextureDither", "1", "nbLines=%u xmin=0x%08x xmax=0x%08x", nbLines, fillCurXMin, fillCurXMax);
    LIB386_TRACE_CPP("Filler_TextureDither", "1b", "LeftSlope=%d RightSlope=%d curY=%d offLine=%p",
                     Fill_LeftSlope, Fill_RightSlope, Fill_CurY, (void *)Fill_CurOffLine);
    LIB386_TRACE_CPP("Filler_TextureDither", "1c", "U_XS=%d V_XS=%d W_XS=%d ZBuf_XS=%d G_XS=%d",
                     Fill_MapU_XSlope, Fill_MapV_XSlope, Fill_W_XSlope, Fill_ZBuf_XSlope, Fill_Gouraud_XSlope);
    LIB386_TRACE_CPP("Filler_TextureDither", "1d", "U_LS=%d V_LS=%d W_LS=%d ZBuf_LS=%d G_LS=%d",
                     Fill_MapU_LeftSlope, Fill_MapV_LeftSlope, Fill_W_LeftSlope, Fill_ZBuf_LeftSlope, Fill_Gouraud_LeftSlope);
    LIB386_TRACE_CPP("Filler_TextureDither", "1e", "curU=%d curV=%d curW=%d curZBuf=%u curG=%d patch=%u",
                     Fill_CurMapUMin, Fill_CurMapVMin, Fill_CurWMin, Fill_CurZBufMin, Fill_CurGouraudMin, Fill_Patch);
    LIB386_TRACE_CPP("Filler_TextureDither", "1", "entry");
    U32 count = nbLines + 1;
    U8 *curOffLine = Fill_CurOffLine;
    U32 u = Fill_CurMapUMin; // esi
    U32 v = Fill_CurMapVMin; // ebp
    Fill_CurY += count;
    U32 patch = Fill_Patch - 1;

    if (patch == 0) {
        Fill_Patch = patch;

        GTEX_PtrMapPatch = PtrMap;
        GTEX_PtrCLUT = PtrCLUTGouraud;
        GTEX_DecMapU = Fill_MapU_XSlope << 16;
        GTEX_IntMapU = (Fill_MapU_XSlope >> 16) & 0xFF;
        GTEX_IntMapV = (Fill_MapV_XSlope >> 16) & 0xFF;
        GTEX_DecMapV_Gour = (Fill_MapV_XSlope << 16) | ((Fill_Gouraud_XSlope >> 8) & 0xFFFF);
        GTEX_RepMaskPatch = RepMask;
    } else {
        // @@Each_Line:
        curOffLine += ScreenPitch;
        fillCurXMin += Fill_LeftSlope;
        fillCurXMax += Fill_RightSlope;
        u += Fill_MapU_LeftSlope;
        v += Fill_MapV_LeftSlope;
        Fill_CurGouraudMin += Fill_Gouraud_LeftSlope;
    }

    while (1) {
        U32 diffX = (fillCurXMax >> 16) - (fillCurXMin >> 16);
        if ((fillCurXMax >> 16) > (fillCurXMin >> 16)) {
            U8 *screen = (fillCurXMin >> 16) + curOffLine;

            U32 lineV = v;
            U32 lineU = u;
            U32 factor = (fillCurXMin & 0xFFFF) ^ 0xFFFF;

            if (diffX > 16) {
                U64 addU = ((S64)(S32)factor * (S64)(S32)Fill_MapU_XSlope);
                U32 addUDec = (U32)(addU >> 32);
                U32 addUInt = (U32)(addU & 0xFFFFFFFF);
                addUDec = addUDec << 16;
                addUInt = addUInt >> 16;
                addUDec |= addUInt;
                lineU += addUDec;

                U64 addV = ((S64)(S32)factor * (S64)(S32)Fill_MapV_XSlope);
                U32 addVDec = (U32)(addV >> 32);
                U32 addVInt = (U32)(addV & 0xFFFFFFFF);
                addVDec = addVDec << 16;
                addVInt = addVInt >> 16;
                addVInt |= addVDec;
                lineV += addVInt;

                // There was some @@Preload code here, but it did nothing other
                // than reading some bytes but not doing anything with it. It
                // also had the comment "Load dst in WB cache", which means nothing
                // to me. I'm guessing it was some kind of prefetching, but I'm
                // not sure. I'm leaving it out for now.
            }

            U32 gouraudXSlope = Fill_Gouraud_XSlope;
            gouraudXSlope = (gouraudXSlope & 0xFFFF00FF) | (((lineV >> 16) & 0xFF) << 8);
            U32 decU = lineU << 16; // esi
            gouraudXSlope = (gouraudXSlope & 0xFFFFFF00) | ((lineU >> 16) & 0xFF);
            U32 curGouraudMin = (Fill_CurGouraudMin >> 8) & 0xFFFF;
            U32 decV_gour = (lineV << 16) | curGouraudMin; // ebp
            U32 colorIndex = curGouraudMin;                // ebx
            U32 mask = RepMask & gouraudXSlope;            // eax
            do {
                colorIndex = (colorIndex & 0xFFFFFF00) | GTEX_PtrMapPatch[mask];

                U8 carry = (decU > (0xFFFFFFFF - GTEX_DecMapU));
                decU += GTEX_DecMapU;
                mask = (mask & 0xFFFFFF00) | (((GTEX_IntMapU & 0xFF) + carry + (mask & 0xFF)) & 0xFF);

                carry = (decV_gour > (0xFFFFFFFF - GTEX_DecMapV_Gour));
                decV_gour += GTEX_DecMapV_Gour;
                mask = (mask & 0xFFFF00FF) | (((((mask >> 8) & 0xFF) + (GTEX_IntMapV & 0xFF) + carry) & 0xFF) << 8);

                colorIndex = (colorIndex & 0xFFFFFF00) | GTEX_PtrCLUT[colorIndex];

                *screen = colorIndex & 0xFF;

                curGouraudMin &= 0xFFFF00FF;
                curGouraudMin += decV_gour;

                screen++;

                colorIndex = (colorIndex & 0xFFFF00FF) | (curGouraudMin & 0xFF00);
                mask &= GTEX_RepMaskPatch;
                --diffX;
            } while (diffX);
        }

        // @@EndScanLine:
        if (!--count) {
            break;
        }

        curOffLine += ScreenPitch;
        fillCurXMin += Fill_LeftSlope;
        fillCurXMax += Fill_RightSlope;
        u += Fill_MapU_LeftSlope;
        v += Fill_MapV_LeftSlope;
        Fill_CurGouraudMin += Fill_Gouraud_LeftSlope;
    }

    Fill_CurXMin = fillCurXMin;
    Fill_CurXMax = fillCurXMax;
    Fill_CurOffLine = curOffLine;
    Fill_CurMapUMin = u;
    Fill_CurMapVMin = v;

    return Triangle_ReadNextEdge(NULL, NULL);
}

S32 Filler_TextureGouraudChromaKey(U32 nbLines, U32 fillCurXMin, U32 fillCurXMax) {
    LIB386_TRACE_CPP("Filler_TextureGouraudChromaKey", "1", "nbLines=%u xmin=0x%08x xmax=0x%08x", nbLines, fillCurXMin, fillCurXMax);
    LIB386_TRACE_CPP("Filler_TextureGouraudChromaKey", "1b", "LeftSlope=%d RightSlope=%d curY=%d offLine=%p",
                     Fill_LeftSlope, Fill_RightSlope, Fill_CurY, (void *)Fill_CurOffLine);
    LIB386_TRACE_CPP("Filler_TextureGouraudChromaKey", "1c", "U_XS=%d V_XS=%d W_XS=%d ZBuf_XS=%d G_XS=%d",
                     Fill_MapU_XSlope, Fill_MapV_XSlope, Fill_W_XSlope, Fill_ZBuf_XSlope, Fill_Gouraud_XSlope);
    LIB386_TRACE_CPP("Filler_TextureGouraudChromaKey", "1d", "U_LS=%d V_LS=%d W_LS=%d ZBuf_LS=%d G_LS=%d",
                     Fill_MapU_LeftSlope, Fill_MapV_LeftSlope, Fill_W_LeftSlope, Fill_ZBuf_LeftSlope, Fill_Gouraud_LeftSlope);
    LIB386_TRACE_CPP("Filler_TextureGouraudChromaKey", "1e", "curU=%d curV=%d curW=%d curZBuf=%u curG=%d patch=%u",
                     Fill_CurMapUMin, Fill_CurMapVMin, Fill_CurWMin, Fill_CurZBufMin, Fill_CurGouraudMin, Fill_Patch);
    LIB386_TRACE_CPP("Filler_TextureGouraudChromaKey", "1", "entry");
    U32 count = nbLines + 1;
    U8 *curOffLine = Fill_CurOffLine;
    U32 u = Fill_CurMapUMin;
    U32 v = Fill_CurMapVMin;
    Fill_CurY += count;
    U32 patch = Fill_Patch - 1;

    if (patch == 0) {
        Fill_Patch = patch;

        GTEX_PtrMapPatch = PtrMap;
        GTEX_PtrMap2 = PtrMap;
        GTEX_PtrCLUT = PtrCLUTGouraud;
        GTEX_DecMapU = Fill_MapU_XSlope << 16;
        GTEX_DecMapU2 = Fill_MapU_XSlope << 16;
        GTEX_IntMapU = (Fill_MapU_XSlope >> 16) & 0xFF;
        GTEX_IntMapU2 = (Fill_MapU_XSlope >> 16) & 0xFF;
        GTEX_IntMapV = (Fill_MapV_XSlope >> 16) & 0xFF;
        GTEX_IntMapV2 = (Fill_MapV_XSlope >> 16) & 0xFF;
        GTEX_DecMapV_Gour = (Fill_MapV_XSlope << 16) | ((Fill_Gouraud_XSlope >> 8) & 0xFFFF);
        GTEX_DecMapV_Gour2 = (Fill_MapV_XSlope << 16) | ((Fill_Gouraud_XSlope >> 8) & 0xFFFF);
    } else {
        // @@Each_Line:
        curOffLine += ScreenPitch;
        fillCurXMin += Fill_LeftSlope;
        fillCurXMax += Fill_RightSlope;
        u += Fill_MapU_LeftSlope;
        v += Fill_MapV_LeftSlope;
        Fill_CurGouraudMin += Fill_Gouraud_LeftSlope;
    }

    while (1) {
        U32 diffX = (fillCurXMax >> 16) - (fillCurXMin >> 16);
        if ((fillCurXMax >> 16) > (fillCurXMin >> 16)) {
            U8 *screen = (fillCurXMin >> 16) + curOffLine;

            U32 lineV = v;
            U32 lineU = u;
            U32 curGouraudMin = Fill_CurGouraudMin;

            // Load 1st dst cache line
            U32 factor = (fillCurXMin & 0xFFFF) ^ 0xFFFF;
            if (diffX > 16) {
                U64 addGouraud = ((S64)(S32)factor * (S64)(S32)Fill_Gouraud_XSlope);
                U32 addGouraudDec = (U32)(addGouraud >> 32);
                U32 addGouraudInt = (U32)(addGouraud & 0xFFFFFFFF);
                addGouraudDec = addGouraudDec << 16;
                addGouraudInt = addGouraudInt >> 16;
                addGouraudDec |= addGouraudInt;
                curGouraudMin += addGouraudDec;

                U64 addU = ((S64)(S32)factor * (S64)(S32)Fill_MapU_XSlope);
                U32 addUDec = (U32)(addU >> 32);
                U32 addUInt = (U32)(addU & 0xFFFFFFFF);
                addUDec = addUDec << 16;
                addUInt = addUInt >> 16;
                addUDec |= addUInt;
                lineU += addUDec;

                U64 addV = ((S64)(S32)factor * (S64)(S32)Fill_MapV_XSlope);
                U32 addVDec = (U32)(addV >> 32);
                U32 addVInt = (U32)(addV & 0xFFFFFFFF);
                addVDec = addVDec << 16;
                addVInt = addVInt >> 16;
                addVInt |= addVDec;
                lineV += addVInt;
            }

            U32 gouraudXSlope = Fill_Gouraud_XSlope;
            gouraudXSlope = (gouraudXSlope & 0xFFFF00FF) | (((lineV >> 16) & 0xFF) << 8);
            U32 decU = lineU << 16; // esi
            gouraudXSlope = (gouraudXSlope & 0xFFFFFF00) | ((lineU >> 16) & 0xFF);
            U32 decV = lineV << 16; // ebp
            curGouraudMin = (curGouraudMin >> 8) & 0xFFFF;
            U32 decV_gour = curGouraudMin | decV; // edx
            U32 colorIndex = curGouraudMin;       // ebx
            U32 mask = RepMask & gouraudXSlope;   // eax

            // Main pixel loop with chroma key testing
            while (diffX > 0) {
                // Sample texture
                U8 texel = GTEX_PtrMapPatch[mask];

                // Update texture coordinates
                U8 carry = ((U64)decU + (U64)GTEX_DecMapU) > 0xFFFFFFFF;
                decU += GTEX_DecMapU;
                mask = (mask & 0xFFFFFF00) | (((GTEX_IntMapU & 0xFF) + carry + (mask & 0xFF)) & 0xFF);

                carry = ((U64)decV_gour + (U64)GTEX_DecMapV_Gour) > 0xFFFFFFFF;
                decV_gour += GTEX_DecMapV_Gour;
                mask = (mask & 0xFFFF00FF) | (((((mask >> 8) & 0xFF) + (GTEX_IntMapV & 0xFF) + carry) & 0xFF) << 8);

                // Chroma key test: only draw if texel is not 0 (transparent)
                if (texel != 0) {
                    // Apply CLUT for final color
                    colorIndex = (colorIndex & 0xFFFFFF00) | texel;
                    U8 finalColor = GTEX_PtrCLUT[colorIndex];
                    *screen = finalColor;
                }

                screen++;
                mask &= RepMask;
                colorIndex = (colorIndex & 0xFFFF00FF) | (decV_gour & 0xFF00);
                diffX--;
            }
        }

        // @@EndScanLine:
        if (!--count) {
            break;
        }

        curOffLine += ScreenPitch;
        fillCurXMin += Fill_LeftSlope;
        fillCurXMax += Fill_RightSlope;
        u += Fill_MapU_LeftSlope;
        v += Fill_MapV_LeftSlope;
        Fill_CurGouraudMin += Fill_Gouraud_LeftSlope;
    }

    Fill_CurXMin = fillCurXMin;
    Fill_CurXMax = fillCurXMax;
    Fill_CurOffLine = curOffLine;
    Fill_CurMapUMin = u;
    Fill_CurMapVMin = v;

    return Triangle_ReadNextEdge(NULL, NULL);
}

// Dithered texture + chroma key — same as Filler_TextureDither but skips
// transparent texels (texel == 0).  Dither update happens unconditionally.
S32 Filler_TextureDitherChromaKey(U32 nbLines, U32 fillCurXMin, U32 fillCurXMax) {
    LIB386_TRACE_CPP("Filler_TextureDitherChromaKey", "1", "nbLines=%u xmin=0x%08x xmax=0x%08x", nbLines, fillCurXMin, fillCurXMax);
    LIB386_TRACE_CPP("Filler_TextureDitherChromaKey", "1b", "LeftSlope=%d RightSlope=%d curY=%d offLine=%p",
                     Fill_LeftSlope, Fill_RightSlope, Fill_CurY, (void *)Fill_CurOffLine);
    LIB386_TRACE_CPP("Filler_TextureDitherChromaKey", "1c", "U_XS=%d V_XS=%d W_XS=%d ZBuf_XS=%d G_XS=%d",
                     Fill_MapU_XSlope, Fill_MapV_XSlope, Fill_W_XSlope, Fill_ZBuf_XSlope, Fill_Gouraud_XSlope);
    LIB386_TRACE_CPP("Filler_TextureDitherChromaKey", "1d", "U_LS=%d V_LS=%d W_LS=%d ZBuf_LS=%d G_LS=%d",
                     Fill_MapU_LeftSlope, Fill_MapV_LeftSlope, Fill_W_LeftSlope, Fill_ZBuf_LeftSlope, Fill_Gouraud_LeftSlope);
    LIB386_TRACE_CPP("Filler_TextureDitherChromaKey", "1e", "curU=%d curV=%d curW=%d curZBuf=%u curG=%d patch=%u",
                     Fill_CurMapUMin, Fill_CurMapVMin, Fill_CurWMin, Fill_CurZBufMin, Fill_CurGouraudMin, Fill_Patch);
    LIB386_TRACE_CPP("Filler_TextureDitherChromaKey", "1", "entry");
    U32 count = nbLines + 1;
    U8 *curOffLine = Fill_CurOffLine;
    U32 u = Fill_CurMapUMin;
    U32 v = Fill_CurMapVMin;
    Fill_CurY += count;
    U32 patch = Fill_Patch - 1;

    if (patch == 0) {
        Fill_Patch = patch;

        GTEX_PtrMapPatch = PtrMap;
        GTEX_PtrMap2 = PtrMap;
        GTEX_PtrCLUT = PtrCLUTGouraud;
        GTEX_DecMapU = Fill_MapU_XSlope << 16;
        GTEX_DecMapU2 = GTEX_DecMapU;
        GTEX_IntMapU = (Fill_MapU_XSlope >> 16) & 0xFF;
        GTEX_IntMapU2 = GTEX_IntMapU;
        GTEX_IntMapV = (Fill_MapV_XSlope >> 16) & 0xFF;
        GTEX_IntMapV2 = GTEX_IntMapV;
        GTEX_DecMapV_Gour = (Fill_MapV_XSlope << 16) | ((Fill_Gouraud_XSlope >> 8) & 0xFFFF);
        GTEX_DecMapV_Gour2 = GTEX_DecMapV_Gour;
        GTEX_RepMaskPatch = RepMask;
        GTEX_RepMask2 = RepMask;
    } else {
        curOffLine += ScreenPitch;
        fillCurXMin += Fill_LeftSlope;
        fillCurXMax += Fill_RightSlope;
        u += Fill_MapU_LeftSlope;
        v += Fill_MapV_LeftSlope;
        Fill_CurGouraudMin += Fill_Gouraud_LeftSlope;
    }

    while (1) {
        U32 diffX = (fillCurXMax >> 16) - (fillCurXMin >> 16);
        if ((fillCurXMax >> 16) > (fillCurXMin >> 16)) {
            U8 *screen = (fillCurXMin >> 16) + curOffLine;

            U32 lineV = v;
            U32 lineU = u;
            U32 factor = (fillCurXMin & 0xFFFF) ^ 0xFFFF;

            if (diffX > 16) {
                U64 addU = ((S64)(S32)factor * (S64)(S32)Fill_MapU_XSlope);
                U32 addUDec = (U32)(addU >> 32);
                U32 addUInt = (U32)(addU & 0xFFFFFFFF);
                addUDec = addUDec << 16;
                addUInt = addUInt >> 16;
                addUDec |= addUInt;
                lineU += addUDec;

                U64 addV = ((S64)(S32)factor * (S64)(S32)Fill_MapV_XSlope);
                U32 addVDec = (U32)(addV >> 32);
                U32 addVInt = (U32)(addV & 0xFFFFFFFF);
                addVDec = addVDec << 16;
                addVInt = addVInt >> 16;
                addVInt |= addVDec;
                lineV += addVInt;
            }

            U32 gouraudXSlope = Fill_Gouraud_XSlope;
            gouraudXSlope = (gouraudXSlope & 0xFFFF00FF) | (((lineV >> 16) & 0xFF) << 8);
            U32 decU = lineU << 16;
            gouraudXSlope = (gouraudXSlope & 0xFFFFFF00) | ((lineU >> 16) & 0xFF);
            U32 curGouraudMin = (Fill_CurGouraudMin >> 8) & 0xFFFF;
            U32 decV_gour = (lineV << 16) | curGouraudMin;
            U32 colorIndex = curGouraudMin;
            U32 mask = RepMask & gouraudXSlope;

            do {
                colorIndex = (colorIndex & 0xFFFFFF00) | GTEX_PtrMapPatch[mask];

                U8 carry = (decU > (0xFFFFFFFF - GTEX_DecMapU));
                decU += GTEX_DecMapU;
                mask = (mask & 0xFFFFFF00) | (((GTEX_IntMapU & 0xFF) + carry + (mask & 0xFF)) & 0xFF);

                carry = (decV_gour > (0xFFFFFFFF - GTEX_DecMapV_Gour));
                decV_gour += GTEX_DecMapV_Gour;
                mask = (mask & 0xFFFF00FF) | (((((mask >> 8) & 0xFF) + (GTEX_IntMapV & 0xFF) + carry) & 0xFF) << 8);

                if ((colorIndex & 0xFF) != 0) {
                    colorIndex = (colorIndex & 0xFFFFFF00) | GTEX_PtrCLUT[colorIndex];
                    *screen = colorIndex & 0xFF;
                }

                curGouraudMin &= 0xFFFF00FF;
                curGouraudMin += decV_gour;

                screen++;

                colorIndex = (colorIndex & 0xFFFF00FF) | (curGouraudMin & 0xFF00);
                mask &= GTEX_RepMaskPatch;
                --diffX;
            } while (diffX);
        }

        if (!--count)
            break;

        curOffLine += ScreenPitch;
        fillCurXMin += Fill_LeftSlope;
        fillCurXMax += Fill_RightSlope;
        u += Fill_MapU_LeftSlope;
        v += Fill_MapV_LeftSlope;
        Fill_CurGouraudMin += Fill_Gouraud_LeftSlope;
    }

    Fill_CurXMin = fillCurXMin;
    Fill_CurXMax = fillCurXMax;
    Fill_CurOffLine = curOffLine;
    Fill_CurMapUMin = u;
    Fill_CurMapVMin = v;

    return Triangle_ReadNextEdge(NULL, NULL);
}

// Verified
S32 Filler_TextureGouraudZBuf(U32 nbLines, U32 fillCurXMin, U32 fillCurXMax) {
    U32 count = nbLines + 1;
    U8 *curOffLine = Fill_CurOffLine;
    U32 u = Fill_CurMapUMin;
    U32 v = Fill_CurMapVMin;
    Fill_CurY += count;
    U32 patch = Fill_Patch - 1;

    LIB386_TRACE_CPP("FillTGZB", "entry", "nbLines=%u xMin=0x%08X xMax=0x%08X u=0x%08X v=0x%08X gour=0x%08X zbuf=0x%08X patch=%u",
                     nbLines, fillCurXMin, fillCurXMax, u, v, Fill_CurGouraudMin, Fill_CurZBufMin, patch + 1);

    // Set up GTEX globals on first call (match ASM @@PtrPatch / @@SetCachedValues):
    if (patch == 0) {
        Fill_Patch = patch;

        GTEX_PtrZBufferPatch = PtrZBuffer;
        GTEX_PtrZBuffer1 = PtrZBuffer;
        GTEX_PtrLog = (U8 *)Log;
        GTEX_PtrMapPatch = PtrMap;
        GTEX_PtrCLUT = PtrCLUTGouraud;
        GTEX_RepMaskPatch = RepMask;
        GTEX_DecMapU = Fill_MapU_XSlope << 16;
        GTEX_IntMapU = (Fill_MapU_XSlope >> 16) & 0xFF;
        GTEX_IntMapV = (Fill_MapV_XSlope >> 16) & 0xFF;
        GTEX_DecMapV_IntZBuf = (Fill_MapV_XSlope << 16) | ((U32)Fill_ZBuf_XSlope >> 8);
        GTEX_DecZBuf_Gour = (Fill_ZBuf_XSlope << 24) | ((Fill_Gouraud_XSlope >> 8) & 0xFFFF);
    } else {
        // @@Each_Line:
        curOffLine += ScreenPitch;
        fillCurXMin += Fill_LeftSlope;
        fillCurXMax += Fill_RightSlope;
        u += Fill_MapU_LeftSlope;
        v += Fill_MapV_LeftSlope;
        Fill_CurGouraudMin += Fill_Gouraud_LeftSlope;
        Fill_CurZBufMin += Fill_ZBuf_LeftSlope;
    }

    /* What a pixel needs, held in locals: a byte written to the screen can alias any global, so the compiler would load each
       of these again after every pixel. */
    U16 *const zBuf = GTEX_PtrZBufferPatch;
    U8 *const log = GTEX_PtrLog;
    const U8 *const map = GTEX_PtrMapPatch;
    const U8 *const clut = GTEX_PtrCLUT;
    const U32 repMask = GTEX_RepMaskPatch;
    const U32 stepU = GTEX_DecMapU, stepV_Z = GTEX_DecMapV_IntZBuf, stepZ_Gour = GTEX_DecZBuf_Gour;
    const U32 stepIntU = GTEX_IntMapU & 0xFF, stepIntV = GTEX_IntMapV & 0xFF;
    const S32 dither = GfxDitherShading;
    const bool plain = !dither && PolyTexFilter == POLY_TEX_FILTER_OFF;

    U32 scanline_idx_TGZB = 0;
    while (1) {
        U32 diffX = (fillCurXMax >> 16) - (fillCurXMin >> 16);
        LIB386_TRACE_CPP("FillTGZB", "SL", "scan=%u diffX=%u xMin=0x%08X xMax=0x%08X u=0x%08X v=0x%08X gour=0x%08X zbuf=0x%08X",
                         scanline_idx_TGZB, diffX, fillCurXMin, fillCurXMax, u, v, Fill_CurGouraudMin, Fill_CurZBufMin);
        scanline_idx_TGZB++;
        if ((fillCurXMax >> 16) > (fillCurXMin >> 16)) {
            U8 *screen = (fillCurXMin >> 16) + curOffLine;
            U32 factor = (fillCurXMin & 0xFFFF) ^ 0xFFFF;
            U32 decZ_gour = Fill_CurGouraudMin;
            U32 decV_intZ = v;
            U32 decU = u;

            if (diffX > 16) {
                S64 addGouraud = (S64)(S32)factor * (S64)(S32)Fill_Gouraud_XSlope;
                U32 addGouraudDec = (U32)(addGouraud >> 32);
                U32 addGouraudInt = (U32)(addGouraud & 0xFFFFFFFF);
                addGouraudDec = addGouraudDec << 16;
                addGouraudInt = addGouraudInt >> 16;
                addGouraudDec |= addGouraudInt;
                decZ_gour += addGouraudDec;

                S64 addU = (S64)(S32)factor * (S64)(S32)Fill_MapU_XSlope;
                U32 addUDec = (U32)(addU >> 32);
                U32 addUInt = (U32)(addU & 0xFFFFFFFF);
                addUDec = addUDec << 16;
                addUInt = addUInt >> 16;
                addUDec |= addUInt;
                decU += addUDec;

                S64 addV = (S64)(S32)factor * (S64)(S32)Fill_MapV_XSlope;
                U32 addVDec = (U32)(addV >> 32);
                U32 addVInt = (U32)(addV & 0xFFFFFFFF);
                addVDec = addVDec << 16;
                addVInt = addVInt >> 16;
                addVInt |= addVDec;
                decV_intZ += addVInt;

                // There was some @@Preload code here, but it did nothing other
                // than reading some bytes but not doing anything with it. It
                // also had the comment "Load dst in WB cache", which means nothing
                // to me. I'm guessing it was some kind of prefetching, but I'm
                // not sure. I'm leaving it out for now.
            }

            U32 offset = screen - (U8 *)Log; // edi
            /* Dither coordinates come from the framebuffer offset rather than
               Fill_CurY, which is advanced past the whole span before the loop
               starts and would give every scanline the same row. */
            const U32 ditherRow = offset / ScreenPitch;
            U32 ditherCol = offset - ditherRow * ScreenPitch;

            U32 mask = (decU >> 16); // eax
            mask = (mask & 0xFFFF00FF) | (((decV_intZ >> 16) & 0xFF) << 8);
            mask &= RepMask;

            decU <<= 16;      // esi
            decV_intZ <<= 16; // ebp
            decV_intZ |= Fill_CurZBufMin >> 8;

            decZ_gour = (decZ_gour >> 8) | (Fill_CurZBufMin << 24); // edx
            if (plain) {
                /* The loop below without the dither and the filter: the same sums and the same carries. */
                do {
                    const U16 z = (U16)decV_intZ;
                    if (zBuf[offset] >= z) {
                        zBuf[offset] = z;
                        log[offset] = clut[(decZ_gour & 0xFF00) | map[mask]];
                    }
                    offset++;

                    decU += stepU;
                    const U32 lowU = (mask + stepIntU + (decU < stepU)) & 0xFF;
                    decZ_gour += stepZ_Gour;
                    const U64 sumV = (U64)decV_intZ + stepV_Z + (decZ_gour < stepZ_Gour);
                    decV_intZ = (U32)sumV;
                    const U32 lowV = ((mask >> 8) + stepIntV + (U32)(sumV >> 32)) & 0xFF;
                    mask = ((lowV << 8) | lowU) & repMask;
                } while (--diffX);
            } else {
                U32 colorIndex = 0; // ebx
                colorIndex = (colorIndex & 0xFFFF00FF) |
                             GTEX_ShadeRow(dither, decZ_gour, ditherCol, ditherRow);

                do {
                    if (GTEX_PtrZBufferPatch[offset] >= (decV_intZ & 0xFFFF)) {
                        colorIndex = (colorIndex & 0xFFFFFF00) | (GTEX_PtrMapPatch[mask] & 0xFF);
                        GTEX_PtrZBuffer1[offset] = (decV_intZ & 0xFFFF);
                        colorIndex = (colorIndex & 0xFFFFFF00) | GTEX_PtrCLUT[colorIndex];
                        U8 outIdx = (U8)(colorIndex & 0xFF);
                        if (PolyTexFilter != POLY_TEX_FILTER_OFF) {
                            /* Shade each tap through the CLUT first, then blend the
                               resulting display-palette indices. gour is the light
                               row already selected in the high byte. */
                            const U32 gour = colorIndex & 0xFF00;
                            const U32 qu = ((decU >> 24) & 0xFF) >> 6;
                            const U32 iU = ((mask & 0xFF00) | ((mask + 1) & 0xFF)) &
                                           GTEX_RepMaskPatch;
                            const U8 bU = GTEX_PtrCLUT[gour | GTEX_PtrMapPatch[iU]];
                            outIdx = POLY_BLEND(outIdx, bU, qu);
                            if (PolyTexFilter == POLY_TEX_FILTER_BILINEAR) {
                                const U32 iV = (((mask + 0x100) & 0xFF00) | (mask & 0xFF)) &
                                               GTEX_RepMaskPatch;
                                const U32 iUV = ((iV & 0xFF00) | (iU & 0xFF)) & GTEX_RepMaskPatch;
                                const U8 aV = GTEX_PtrCLUT[gour | GTEX_PtrMapPatch[iV]];
                                const U8 bV = GTEX_PtrCLUT[gour | GTEX_PtrMapPatch[iUV]];
                                const U8 lower = POLY_BLEND(aV, bV, qu);
                                const U32 qv = ((decV_intZ >> 24) & 0xFF) >> 6;
                                outIdx = POLY_BLEND(outIdx, lower, qv);
                            }
                        }
                        GTEX_PtrLog[offset] = outIdx;
                    }

                    U8 carry = ((U64)decU + (U64)GTEX_DecMapU) > 0xFFFFFFFF;
                    decU += GTEX_DecMapU;

                    mask = (mask & 0xFFFFFF00) | (((GTEX_IntMapU & 0xFF) + carry + (mask & 0xFF)) & 0xFF);

                    carry = ((U64)decZ_gour + (U64)GTEX_DecZBuf_Gour) > 0xFFFFFFFF;
                    decZ_gour += GTEX_DecZBuf_Gour;

                    U8 carry2 = ((U64)decV_intZ + (U64)GTEX_DecMapV_IntZBuf + carry) > 0xFFFFFFFF;
                    decV_intZ += carry + GTEX_DecMapV_IntZBuf;

                    offset++;

                    mask = (mask & 0xFFFF00FF) | (((((mask >> 8) & 0xFF) + (GTEX_IntMapV & 0xFF) + carry2) & 0xFF) << 8);

                    ditherCol++;
                    colorIndex = (colorIndex & 0xFFFF00FF) |
                                 GTEX_ShadeRow(dither, decZ_gour, ditherCol, ditherRow);
                    mask &= GTEX_RepMaskPatch;
                    --diffX;
                } while (diffX);
            }
        }
        // @@EndScanLine:
        if (!--count)
            break;

        curOffLine += ScreenPitch;
        fillCurXMin += Fill_LeftSlope;
        fillCurXMax += Fill_RightSlope;
        u += Fill_MapU_LeftSlope;
        v += Fill_MapV_LeftSlope;
        Fill_CurGouraudMin += Fill_Gouraud_LeftSlope;
        Fill_CurZBufMin += Fill_ZBuf_LeftSlope;
    }

    Fill_CurXMin = fillCurXMin;
    Fill_CurXMax = fillCurXMax;
    Fill_CurOffLine = curOffLine;
    Fill_CurMapUMin = u;
    Fill_CurMapVMin = v;

    return Triangle_ReadNextEdge(NULL, NULL);
}

// Verified
S32 Filler_TextureGouraudChromaKeyZBuf(U32 nbLines, U32 fillCurXMin, U32 fillCurXMax) {
    U32 count = nbLines + 1;
    U8 *curOffLine = Fill_CurOffLine;
    U32 u = Fill_CurMapUMin;
    U32 v = Fill_CurMapVMin;
    Fill_CurY += count;
    U32 patch = Fill_Patch - 1;

    if (patch == 0) {
        Fill_Patch = patch;

        GTEX_PtrZBufferPatch = PtrZBuffer;
        GTEX_PtrZBuffer1 = PtrZBuffer;
        GTEX_PtrLog = (U8 *)Log;
        GTEX_PtrMapPatch = PtrMap;
        GTEX_PtrCLUT = PtrCLUTGouraud;
        GTEX_RepMaskPatch = RepMask;
        GTEX_DecMapU = Fill_MapU_XSlope << 16;
        GTEX_IntMapU = (Fill_MapU_XSlope >> 16) & 0xFF;
        GTEX_IntMapV = (Fill_MapV_XSlope >> 16) & 0xFF;
        GTEX_DecMapV_IntZBuf = (Fill_MapV_XSlope << 16) | ((U32)Fill_ZBuf_XSlope >> 8);
        GTEX_DecZBuf_Gour = (Fill_ZBuf_XSlope << 24) | ((Fill_Gouraud_XSlope >> 8) & 0xFFFF);
    } else {
        // @@Each_Line:
        curOffLine += ScreenPitch;
        fillCurXMin += Fill_LeftSlope;
        fillCurXMax += Fill_RightSlope;
        u += Fill_MapU_LeftSlope;
        v += Fill_MapV_LeftSlope;
        Fill_CurGouraudMin += Fill_Gouraud_LeftSlope;
        Fill_CurZBufMin += Fill_ZBuf_LeftSlope;
    }

    while (1) {
        U32 diffX = (fillCurXMax >> 16) - (fillCurXMin >> 16);
        if ((fillCurXMax >> 16) > (fillCurXMin >> 16)) {
            U8 *screen = (fillCurXMin >> 16) + curOffLine;
            U32 factor = (fillCurXMin & 0xFFFF) ^ 0xFFFF;
            U32 decZ_gour = Fill_CurGouraudMin;
            U32 decV_intZ = v;
            U32 decU = u;

            if (diffX > 16) {
                U64 addGouraud = ((S64)(S32)factor * (S64)(S32)Fill_Gouraud_XSlope);
                U32 addGouraudDec = (U32)(addGouraud >> 32);
                U32 addGouraudInt = (U32)(addGouraud & 0xFFFFFFFF);
                addGouraudDec = addGouraudDec << 16;
                addGouraudInt = addGouraudInt >> 16;
                addGouraudDec |= addGouraudInt;
                decZ_gour += addGouraudDec;

                U64 addU = ((S64)(S32)factor * (S64)(S32)Fill_MapU_XSlope);
                U32 addUDec = (U32)(addU >> 32);
                U32 addUInt = (U32)(addU & 0xFFFFFFFF);
                addUDec = addUDec << 16;
                addUInt = addUInt >> 16;
                addUDec |= addUInt;
                decU += addUDec;

                U64 addV = ((S64)(S32)factor * (S64)(S32)Fill_MapV_XSlope);
                U32 addVDec = (U32)(addV >> 32);
                U32 addVInt = (U32)(addV & 0xFFFFFFFF);
                addVDec = addVDec << 16;
                addVInt = addVInt >> 16;
                addVInt |= addVDec;
                decV_intZ += addVInt;

                // There was some @@Preload code here, but it did nothing other
                // than reading some bytes but not doing anything with it. It
                // also had the comment "Load dst in WB cache", which means nothing
                // to me. I'm guessing it was some kind of prefetching, but I'm
                // not sure. I'm leaving it out for now.
            }

            U32 offset = screen - (U8 *)Log; // edi
            /* Dither coordinates come from the framebuffer offset rather than
               Fill_CurY, which is advanced past the whole span before the loop
               starts and would give every scanline the same row. */
            const S32 dither = GfxDitherShading;
            const U32 ditherRow = offset / ScreenPitch;
            U32 ditherCol = offset - ditherRow * ScreenPitch;

            U32 mask = (decU >> 16); // eax
            mask = (mask & 0xFFFF00FF) | (((decV_intZ >> 16) & 0xFF) << 8);
            mask &= RepMask;

            decU <<= 16;      // esi
            decV_intZ <<= 16; // ebp
            decV_intZ |= Fill_CurZBufMin >> 8;

            decZ_gour = (decZ_gour >> 8) | (Fill_CurZBufMin << 24); // edx
            U32 colorIndex = 0;                                     // ebx
            colorIndex = (colorIndex & 0xFFFF00FF) |
                         GTEX_ShadeRow(dither, decZ_gour, ditherCol, ditherRow);

            do {
                U8 mapColor = GTEX_PtrMapPatch[mask];
                colorIndex = (colorIndex & 0xFFFFFF00) | mapColor;

                if (mapColor != 0 && GTEX_PtrZBufferPatch[offset] >= (decV_intZ & 0xFFFF)) {
                    GTEX_PtrZBuffer1[offset] = (decV_intZ & 0xFFFF);
                    colorIndex = (colorIndex & 0xFFFFFF00) | GTEX_PtrCLUT[colorIndex];
                    U8 outIdx = (U8)(colorIndex & 0xFF);
                    if (PolyTexFilter != POLY_TEX_FILTER_OFF) {
                        /* Only blend between opaque taps: mixing toward palette
                           entry 0 would bleed the key colour into the silhouette
                           instead of softening the texel. A transparent tap
                           therefore drops its axis rather than contributing. */
                        const U32 gour = colorIndex & 0xFF00;
                        const U32 qu = ((decU >> 24) & 0xFF) >> 6;
                        const U32 iU = ((mask & 0xFF00) | ((mask + 1) & 0xFF)) &
                                       GTEX_RepMaskPatch;
                        const U8 tU = GTEX_PtrMapPatch[iU];
                        if (tU != 0) {
                            outIdx = POLY_BLEND(outIdx, GTEX_PtrCLUT[gour | tU], qu);
                        }
                        if (PolyTexFilter == POLY_TEX_FILTER_BILINEAR) {
                            const U32 iV = (((mask + 0x100) & 0xFF00) | (mask & 0xFF)) &
                                           GTEX_RepMaskPatch;
                            const U32 iUV = ((iV & 0xFF00) | (iU & 0xFF)) &
                                            GTEX_RepMaskPatch;
                            const U8 tV = GTEX_PtrMapPatch[iV];
                            const U8 tUV = GTEX_PtrMapPatch[iUV];
                            if (tV != 0 && tUV != 0) {
                                const U8 lower = POLY_BLEND(GTEX_PtrCLUT[gour | tV],
                                                            GTEX_PtrCLUT[gour | tUV], qu);
                                const U32 qv = ((decV_intZ >> 24) & 0xFF) >> 6;
                                outIdx = POLY_BLEND(outIdx, lower, qv);
                            }
                        }
                    }
                    GTEX_PtrLog[offset] = outIdx;
                }

                U8 carry = ((U64)decU + (U64)GTEX_DecMapU) > 0xFFFFFFFF;
                decU += GTEX_DecMapU;

                mask = (mask & 0xFFFFFF00) | (((GTEX_IntMapU & 0xFF) + carry + (mask & 0xFF)) & 0xFF);

                carry = ((U64)decZ_gour + (U64)GTEX_DecZBuf_Gour) > 0xFFFFFFFF;
                decZ_gour += GTEX_DecZBuf_Gour;

                U8 carry2 = ((U64)decV_intZ + (U64)GTEX_DecMapV_IntZBuf + carry) > 0xFFFFFFFF;
                decV_intZ += carry + GTEX_DecMapV_IntZBuf;

                offset++;

                mask = (mask & 0xFFFF00FF) | (((((mask >> 8) & 0xFF) + (GTEX_IntMapV & 0xFF) + carry2) & 0xFF) << 8);

                ditherCol++;
                colorIndex = (colorIndex & 0xFFFF00FF) |
                             GTEX_ShadeRow(dither, decZ_gour, ditherCol, ditherRow);
                mask &= GTEX_RepMaskPatch;
                --diffX;
            } while (diffX);
        }
        // @@EndScanLine:
        if (!--count)
            break;

        curOffLine += ScreenPitch;
        fillCurXMin += Fill_LeftSlope;
        fillCurXMax += Fill_RightSlope;
        u += Fill_MapU_LeftSlope;
        v += Fill_MapV_LeftSlope;
        Fill_CurGouraudMin += Fill_Gouraud_LeftSlope;
        Fill_CurZBufMin += Fill_ZBuf_LeftSlope;
    }

    Fill_CurXMin = fillCurXMin;
    Fill_CurXMax = fillCurXMax;
    Fill_CurOffLine = curOffLine;
    Fill_CurMapUMin = u;
    Fill_CurMapVMin = v;

    return Triangle_ReadNextEdge(NULL, NULL);
}

// Verified
S32 Filler_TextureGouraudNZW(U32 nbLines, U32 fillCurXMin, U32 fillCurXMax) {
    U32 count = nbLines + 1;
    U8 *curOffLine = Fill_CurOffLine;
    U32 u = Fill_CurMapUMin;
    U32 v = Fill_CurMapVMin;
    Fill_CurY += count;
    U32 patch = Fill_Patch - 1;

    if (patch == 0) {
        Fill_Patch = patch;

        GTEX_PtrZBufferPatch = PtrZBuffer;
        GTEX_PtrLog = (U8 *)Log;
        GTEX_PtrMapPatch = PtrMap;
        GTEX_PtrCLUT = PtrCLUTGouraud;
        GTEX_RepMaskPatch = RepMask;
        GTEX_DecMapU = Fill_MapU_XSlope << 16;
        GTEX_IntMapU = (Fill_MapU_XSlope >> 16) & 0xFF;
        GTEX_IntMapV = (Fill_MapV_XSlope >> 16) & 0xFF;
        GTEX_DecMapV_IntZBuf = (Fill_MapV_XSlope << 16) | ((U32)Fill_ZBuf_XSlope >> 8);
        GTEX_DecZBuf_Gour = (Fill_ZBuf_XSlope << 24) | ((Fill_Gouraud_XSlope >> 8) & 0xFFFF);
    } else {
        // @@Each_Line:
        curOffLine += ScreenPitch;
        fillCurXMin += Fill_LeftSlope;
        fillCurXMax += Fill_RightSlope;
        u += Fill_MapU_LeftSlope;
        v += Fill_MapV_LeftSlope;
        Fill_CurGouraudMin += Fill_Gouraud_LeftSlope;
        Fill_CurZBufMin += Fill_ZBuf_LeftSlope;
    }

    while (1) {
        U32 diffX = (fillCurXMax >> 16) - (fillCurXMin >> 16);
        if ((fillCurXMax >> 16) > (fillCurXMin >> 16)) {
            U8 *screen = (fillCurXMin >> 16) + curOffLine;
            U32 factor = (fillCurXMin & 0xFFFF) ^ 0xFFFF;
            U32 decZ_gour = Fill_CurGouraudMin;
            U32 decV_intZ = v;
            U32 decU = u;

            if (diffX > 16) {
                U64 addGouraud = ((S64)(S32)factor * (S64)(S32)Fill_Gouraud_XSlope);
                U32 addGouraudDec = (U32)(addGouraud >> 32);
                U32 addGouraudInt = (U32)(addGouraud & 0xFFFFFFFF);
                addGouraudDec = addGouraudDec << 16;
                addGouraudInt = addGouraudInt >> 16;
                addGouraudDec |= addGouraudInt;
                decZ_gour += addGouraudDec;

                U64 addU = ((S64)(S32)factor * (S64)(S32)Fill_MapU_XSlope);
                U32 addUDec = (U32)(addU >> 32);
                U32 addUInt = (U32)(addU & 0xFFFFFFFF);
                addUDec = addUDec << 16;
                addUInt = addUInt >> 16;
                addUDec |= addUInt;
                decU += addUDec;

                U64 addV = ((S64)(S32)factor * (S64)(S32)Fill_MapV_XSlope);
                U32 addVDec = (U32)(addV >> 32);
                U32 addVInt = (U32)(addV & 0xFFFFFFFF);
                addVDec = addVDec << 16;
                addVInt = addVInt >> 16;
                addVInt |= addVDec;
                decV_intZ += addVInt;

                // There was some @@Preload code here, but it did nothing other
                // than reading some bytes but not doing anything with it. It
                // also had the comment "Load dst in WB cache", which means nothing
                // to me. I'm guessing it was some kind of prefetching, but I'm
                // not sure. I'm leaving it out for now.
            }

            U32 offset = screen - (U8 *)Log; // edi
            /* Dither coordinates come from the framebuffer offset rather than
               Fill_CurY, which is advanced past the whole span before the loop
               starts and would give every scanline the same row. */
            const S32 dither = GfxDitherShading;
            const U32 ditherRow = offset / ScreenPitch;
            U32 ditherCol = offset - ditherRow * ScreenPitch;

            U32 mask = (decU >> 16); // eax
            mask = (mask & 0xFFFF00FF) | (((decV_intZ >> 16) & 0xFF) << 8);
            mask &= RepMask;

            decU <<= 16;      // esi
            decV_intZ <<= 16; // ebp
            decV_intZ |= Fill_CurZBufMin >> 8;

            decZ_gour = (decZ_gour >> 8) | (Fill_CurZBufMin << 24); // edx
            U32 colorIndex = 0;                                     // ebx
            colorIndex = (colorIndex & 0xFFFF00FF) |
                         GTEX_ShadeRow(dither, decZ_gour, ditherCol, ditherRow);

            do {
                if (GTEX_PtrZBufferPatch[offset] >= (decV_intZ & 0xFFFF)) {
                    colorIndex = (colorIndex & 0xFFFFFF00) | (GTEX_PtrMapPatch[mask] & 0xFF);
                    colorIndex = (colorIndex & 0xFFFFFF00) | GTEX_PtrCLUT[colorIndex];
                    GTEX_PtrLog[offset] = colorIndex & 0xFF;
                }

                U8 carry = ((U64)decU + (U64)GTEX_DecMapU) > 0xFFFFFFFF;
                decU += GTEX_DecMapU;

                mask = (mask & 0xFFFFFF00) | (((GTEX_IntMapU & 0xFF) + carry + (mask & 0xFF)) & 0xFF);

                carry = ((U64)decZ_gour + (U64)GTEX_DecZBuf_Gour) > 0xFFFFFFFF;
                decZ_gour += GTEX_DecZBuf_Gour;

                U8 carry2 = ((U64)decV_intZ + (U64)GTEX_DecMapV_IntZBuf + carry) > 0xFFFFFFFF;
                decV_intZ += carry + GTEX_DecMapV_IntZBuf;

                offset++;

                mask = (mask & 0xFFFF00FF) | (((((mask >> 8) & 0xFF) + (GTEX_IntMapV & 0xFF) + carry2) & 0xFF) << 8);

                ditherCol++;
                colorIndex = (colorIndex & 0xFFFF00FF) |
                             GTEX_ShadeRow(dither, decZ_gour, ditherCol, ditherRow);
                mask &= GTEX_RepMaskPatch;
                --diffX;
            } while (diffX);
        }
        // @@EndScanLine:
        if (!--count)
            break;

        curOffLine += ScreenPitch;
        fillCurXMin += Fill_LeftSlope;
        fillCurXMax += Fill_RightSlope;
        u += Fill_MapU_LeftSlope;
        v += Fill_MapV_LeftSlope;
        Fill_CurGouraudMin += Fill_Gouraud_LeftSlope;
        Fill_CurZBufMin += Fill_ZBuf_LeftSlope;
    }

    Fill_CurXMin = fillCurXMin;
    Fill_CurXMax = fillCurXMax;
    Fill_CurOffLine = curOffLine;
    Fill_CurMapUMin = u;
    Fill_CurMapVMin = v;

    return Triangle_ReadNextEdge(NULL, NULL);
}

// Gouraud texture + chroma key + Z-buffer read (no Z-write).
// Same as Filler_TextureGouraudNZW but skips transparent texels.
S32 Filler_TextureGouraudChromaKeyNZW(U32 nbLines, U32 fillCurXMin, U32 fillCurXMax) {
    U32 count = nbLines + 1;
    U8 *curOffLine = Fill_CurOffLine;
    U32 u = Fill_CurMapUMin;
    U32 v = Fill_CurMapVMin;
    Fill_CurY += count;
    U32 patch = Fill_Patch - 1;

    if (patch == 0) {
        Fill_Patch = patch;

        GTEX_PtrZBufferPatch = PtrZBuffer;
        GTEX_PtrLog = (U8 *)Log;
        GTEX_PtrMapPatch = PtrMap;
        GTEX_PtrCLUT = PtrCLUTGouraud;
        GTEX_RepMaskPatch = RepMask;
        GTEX_DecMapU = Fill_MapU_XSlope << 16;
        GTEX_IntMapU = (Fill_MapU_XSlope >> 16) & 0xFF;
        GTEX_IntMapV = (Fill_MapV_XSlope >> 16) & 0xFF;
        GTEX_DecMapV_IntZBuf = (Fill_MapV_XSlope << 16) | ((U32)Fill_ZBuf_XSlope >> 8);
        GTEX_DecZBuf_Gour = (Fill_ZBuf_XSlope << 24) | ((Fill_Gouraud_XSlope >> 8) & 0xFFFF);
    } else {
        // @@Each_Line:
        curOffLine += ScreenPitch;
        fillCurXMin += Fill_LeftSlope;
        fillCurXMax += Fill_RightSlope;
        u += Fill_MapU_LeftSlope;
        v += Fill_MapV_LeftSlope;
        Fill_CurGouraudMin += Fill_Gouraud_LeftSlope;
        Fill_CurZBufMin += Fill_ZBuf_LeftSlope;
    }

    while (1) {
        U32 diffX = (fillCurXMax >> 16) - (fillCurXMin >> 16);
        if ((fillCurXMax >> 16) > (fillCurXMin >> 16)) {
            U8 *screen = (fillCurXMin >> 16) + curOffLine;
            U32 factor = (fillCurXMin & 0xFFFF) ^ 0xFFFF;
            U32 decZ_gour = Fill_CurGouraudMin;
            U32 decV_intZ = v;
            U32 decU = u;

            if (diffX > 16) {
                U64 addGouraud = ((S64)(S32)factor * (S64)(S32)Fill_Gouraud_XSlope);
                U32 addGouraudDec = (U32)(addGouraud >> 32);
                U32 addGouraudInt = (U32)(addGouraud & 0xFFFFFFFF);
                addGouraudDec = addGouraudDec << 16;
                addGouraudInt = addGouraudInt >> 16;
                addGouraudDec |= addGouraudInt;
                decZ_gour += addGouraudDec;

                U64 addU = ((S64)(S32)factor * (S64)(S32)Fill_MapU_XSlope);
                U32 addUDec = (U32)(addU >> 32);
                U32 addUInt = (U32)(addU & 0xFFFFFFFF);
                addUDec = addUDec << 16;
                addUInt = addUInt >> 16;
                addUDec |= addUInt;
                decU += addUDec;

                U64 addV = ((S64)(S32)factor * (S64)(S32)Fill_MapV_XSlope);
                U32 addVDec = (U32)(addV >> 32);
                U32 addVInt = (U32)(addV & 0xFFFFFFFF);
                addVDec = addVDec << 16;
                addVInt = addVInt >> 16;
                addVInt |= addVDec;
                decV_intZ += addVInt;
            }

            U32 offset = screen - (U8 *)Log; // edi
            /* Dither coordinates come from the framebuffer offset rather than
               Fill_CurY, which is advanced past the whole span before the loop
               starts and would give every scanline the same row. */
            const S32 dither = GfxDitherShading;
            const U32 ditherRow = offset / ScreenPitch;
            U32 ditherCol = offset - ditherRow * ScreenPitch;

            U32 mask = (decU >> 16); // eax
            mask = (mask & 0xFFFF00FF) | (((decV_intZ >> 16) & 0xFF) << 8);
            mask &= RepMask;

            decU <<= 16;      // esi
            decV_intZ <<= 16; // ebp
            decV_intZ |= Fill_CurZBufMin >> 8;

            decZ_gour = (decZ_gour >> 8) | (Fill_CurZBufMin << 24); // edx
            U32 colorIndex = 0;                                     // ebx
            colorIndex = (colorIndex & 0xFFFF00FF) |
                         GTEX_ShadeRow(dither, decZ_gour, ditherCol, ditherRow);

            do {
                U8 texel = GTEX_PtrMapPatch[mask];
                colorIndex = (colorIndex & 0xFFFFFF00) | texel;

                if (texel != 0 && GTEX_PtrZBufferPatch[offset] >= (decV_intZ & 0xFFFF)) {
                    colorIndex = (colorIndex & 0xFFFFFF00) | GTEX_PtrCLUT[colorIndex];
                    GTEX_PtrLog[offset] = colorIndex & 0xFF;
                }

                U8 carry = ((U64)decU + (U64)GTEX_DecMapU) > 0xFFFFFFFF;
                decU += GTEX_DecMapU;

                mask = (mask & 0xFFFFFF00) | (((GTEX_IntMapU & 0xFF) + carry + (mask & 0xFF)) & 0xFF);

                carry = ((U64)decZ_gour + (U64)GTEX_DecZBuf_Gour) > 0xFFFFFFFF;
                decZ_gour += GTEX_DecZBuf_Gour;

                U8 carry2 = ((U64)decV_intZ + (U64)GTEX_DecMapV_IntZBuf + carry) > 0xFFFFFFFF;
                decV_intZ += carry + GTEX_DecMapV_IntZBuf;

                offset++;

                mask = (mask & 0xFFFF00FF) | (((((mask >> 8) & 0xFF) + (GTEX_IntMapV & 0xFF) + carry2) & 0xFF) << 8);

                ditherCol++;
                colorIndex = (colorIndex & 0xFFFF00FF) |
                             GTEX_ShadeRow(dither, decZ_gour, ditherCol, ditherRow);
                mask &= GTEX_RepMaskPatch;
                --diffX;
            } while (diffX);
        }
        // @@EndScanLine:
        if (!--count)
            break;

        curOffLine += ScreenPitch;
        fillCurXMin += Fill_LeftSlope;
        fillCurXMax += Fill_RightSlope;
        u += Fill_MapU_LeftSlope;
        v += Fill_MapV_LeftSlope;
        Fill_CurGouraudMin += Fill_Gouraud_LeftSlope;
        Fill_CurZBufMin += Fill_ZBuf_LeftSlope;
    }

    Fill_CurXMin = fillCurXMin;
    Fill_CurXMax = fillCurXMax;
    Fill_CurOffLine = curOffLine;
    Fill_CurMapUMin = u;
    Fill_CurMapVMin = v;

    return Triangle_ReadNextEdge(NULL, NULL);
}
