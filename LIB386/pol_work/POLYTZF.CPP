#include <POLYGON/POLYTZF.H>
#include <POLYGON/POLYFILT.H>

#include <stdio.h>
#include <math.h>
#include <FILLER.H>
#include <POLYGON/POLY.H>
#include <SVGA/SCREEN.H>
#include <SYSTEM/UTILS.H>
#include <SYSTEM/DEBUG_TRACES.H>
#include <POLYGON/POLYREAL.H>

// External variables from POLY.CPP
extern U32 Fill_Fog_Factor;
extern U32 Fill_ScaledFogNear;

/* Local perspective state for Z-buffer fog smooth filler.
 * POLYTZF uses PERSP_VALUE=32 (shift=5) unlike POLYTEXZ's 16 (shift=4).
 * The FPU stack carries ZBuf/Z alongside U/Z and V/Z. */
static S32 POLYTZF_Cur_ZBufOverW;
static S32 POLYTZF_Next_ZBufOverW;
static S32 Fill_Next_ZBuf;

#define POLYTZF_PERSP_VALUE 32
#define POLYTZF_PERSP_SHIFT 5

/* Perspective inverse W — the ASM keeps it on the FPU stack; here it is a
 * POLY_REAL (POLYGON/POLYREAL.H). */
static volatile POLY_REAL POLYTZF_PerspInvW;

/* W queue for POLYTZF — ASM fills ascending on the hardware stack then
 * reads via pop (FIFO: first stored = first consumed).  We replicate this
 * with a simple queue: push appends, pop/top consume from the front. */
#define POLYTZF_MAX_STACK 64
static struct {
    S32 data[POLYTZF_MAX_STACK];
    U32 write_index;
    U32 read_index;
} POLYTZF_WStack;

static void POLYTZF_WStack_clear(void) {
    POLYTZF_WStack.write_index = 0;
    POLYTZF_WStack.read_index = 0;
}
static void POLYTZF_WStack_push(S32 v) {
    if (POLYTZF_WStack.write_index < POLYTZF_MAX_STACK)
        POLYTZF_WStack.data[POLYTZF_WStack.write_index++] = v;
}
static S32 POLYTZF_WStack_top(void) { return POLYTZF_WStack.read_index < POLYTZF_WStack.write_index ? POLYTZF_WStack.data[POLYTZF_WStack.read_index] : 0; }
static void POLYTZF_WStack_pop(void) {
    if (POLYTZF_WStack.read_index < POLYTZF_WStack.write_index)
        POLYTZF_WStack.read_index++;
}
static U32 POLYTZF_WStack_size(void) { return POLYTZF_WStack.write_index - POLYTZF_WStack.read_index; }

static S32 tzf_persp_eval(S32 val) {
    volatile POLY_REAL product = (POLY_REAL)val * POLYTZF_PerspInvW;
    return PolyFistp(product);
}

static S32 tzf_persp_eval_zbuf(S32 val) {
    volatile POLY_REAL product = (POLY_REAL)val * POLYTZF_PerspInvW * 256.0f;
    return PolyFistp(product);
}

static void POLYTZF_Init_Perspective(S32 lineU, S32 lineV, U32 fillWidth) {
    S32 w = Fill_Cur_W;
    if (w == 0 || w == -1 || w == 1) {
        w = 2;
        Fill_Cur_W = 2;
    }

    Fill_Cur_MapUOverW = lineU;
    Fill_Cur_MapVOverW = lineV;
    S32 wXSlope = Fill_W_XSlope << POLYTZF_PERSP_SHIFT;

    POLYTZF_PerspInvW = (POLY_REAL)256.0f / (POLY_REAL)w;

    POLYTZF_WStack_clear();
    U32 stackLength = fillWidth + POLYTZF_PERSP_VALUE - 1;
    stackLength >>= POLYTZF_PERSP_SHIFT;
    do {
        w += wXSlope;
        if (w == 0 || w == -1 || w == 1)
            w = 2;
        POLYTZF_WStack_push(w);
    } while (POLYTZF_WStack_size() < stackLength);

    Fill_Cur_W = POLYTZF_WStack_top();
    POLYTZF_WStack_pop();
    POLYTZF_Cur_ZBufOverW = Fill_CurZBufMin;

    Fill_Cur_MapU = tzf_persp_eval(Fill_Cur_MapUOverW);
    Fill_Cur_MapV = tzf_persp_eval(Fill_Cur_MapVOverW);
    Fill_CurZBuf = tzf_persp_eval_zbuf(POLYTZF_Cur_ZBufOverW);

    POLYTZF_PerspInvW = (POLY_REAL)256.0f / (POLY_REAL)Fill_Cur_W;
}

static void POLYTZF_Loop_Perspective(U32 fillWidth) {
    Fill_Next_MapUOverW = (Fill_MapU_XSlope << POLYTZF_PERSP_SHIFT) + Fill_Cur_MapUOverW;
    Fill_Next_MapVOverW = (Fill_MapV_XSlope << POLYTZF_PERSP_SHIFT) + Fill_Cur_MapVOverW;
    POLYTZF_Next_ZBufOverW = (Fill_ZBuf_XSlope << POLYTZF_PERSP_SHIFT) + POLYTZF_Cur_ZBufOverW;

    Fill_Next_MapU = tzf_persp_eval(Fill_Next_MapUOverW);
    Fill_Next_MapV = tzf_persp_eval(Fill_Next_MapVOverW);
    Fill_Next_ZBuf = tzf_persp_eval_zbuf(POLYTZF_Next_ZBufOverW);

    if (fillWidth > POLYTZF_PERSP_VALUE) {
        Fill_Next_W = POLYTZF_WStack_top();
        POLYTZF_WStack_pop();
        POLYTZF_PerspInvW = (POLY_REAL)256.0f / (POLY_REAL)Fill_Next_W;
    }
}

S32 Filler_TextureZFogSmooth(U32 nbLines, U32 fillCurXMin, U32 fillCurXMax) {
    LIB386_TRACE_CPP("Filler_TextureZFogSmooth", "1", "nbLines=%u xmin=0x%08x xmax=0x%08x", nbLines, fillCurXMin, fillCurXMax);
    LIB386_TRACE_CPP("Filler_TextureZFogSmooth", "1b", "LeftSlope=%d RightSlope=%d curY=%d",
                     Fill_LeftSlope, Fill_RightSlope, Fill_CurY);
    LIB386_TRACE_CPP("Filler_TextureZFogSmooth", "1c", "U_XS=%d V_XS=%d W_XS=%d ZBuf_XS=%d",
                     Fill_MapU_XSlope, Fill_MapV_XSlope, Fill_W_XSlope, Fill_ZBuf_XSlope);
    LIB386_TRACE_CPP("Filler_TextureZFogSmooth", "1d", "U_LS=%d V_LS=%d W_LS=%d ZBuf_LS=%d",
                     Fill_MapU_LeftSlope, Fill_MapV_LeftSlope, Fill_W_LeftSlope, Fill_ZBuf_LeftSlope);
    LIB386_TRACE_CPP("Filler_TextureZFogSmooth", "1e", "curU=%d curV=%d curW=%d curZBuf=%u patch=%u",
                     Fill_CurMapUMin, Fill_CurMapVMin, Fill_CurWMin, Fill_CurZBufMin, Fill_Patch);
    U32 diffY = nbLines + 1;
    Fill_CurY += diffY;
    S32 u = Fill_CurMapUMin;
    S32 v = Fill_CurMapVMin;
    S32 w = Fill_CurWMin;
    U32 patch = Fill_Patch - 1;

    static U32 POLYTZF_RepMaskPatch;
    static PTR_U8 POLYTZF_PtrMapPatch;
    static PTR_U8 POLYTZF_PtrCLUT;

    if (patch == 0) {
        Fill_Patch = patch;
        POLYTZF_RepMaskPatch = RepMask;
        POLYTZF_PtrMapPatch = PtrMap;
        POLYTZF_PtrCLUT = PtrCLUTFog + 12 * 256;
    } else {
        Fill_CurOffLine += ScreenPitch;
        fillCurXMin += Fill_LeftSlope;
        fillCurXMax += Fill_RightSlope;
        u += Fill_MapU_LeftSlope;
        v += Fill_MapV_LeftSlope;
        w += Fill_W_LeftSlope;
    }

    while (1) {
        PTR_U8 line = Fill_CurOffLine;
        U32 xStart = fillCurXMin >> 16;
        U32 xEnd = fillCurXMax >> 16;
        LIB386_TRACE_CPP("Filler_TextureZFogSmooth", "2", "scanline xS=%u xE=%u u=%d v=%d w=%d xmin=0x%08x xmax=0x%08x",
                         xStart, xEnd, u, v, w, fillCurXMin, fillCurXMax);
        if (xEnd > xStart) {
            U32 fillWidth = xEnd - xStart;
            line += xStart;

            /* Local copies for sub-pixel correction — do NOT modify outer u,v,w */
            S32 lineU = u;
            S32 lineV = v;

            Fill_CurWMin = w;
            Fill_Cur_W = w;

            /* Sub-pixel correction for wide scanlines.
       * Must match ASM's "imul / shl edx,16 / shr eax,16 / or" pattern. */
            U32 factor = (fillCurXMin & 0xFFFF) ^ 0xFFFF;
            if (fillWidth > 32) {
                {
                    S64 prod = (S64)(S32)factor * (S64)(S32)Fill_W_XSlope;
                    U32 lo = (U32)(prod & 0xFFFFFFFFu);
                    S32 hi = (S32)(prod >> 32);
                    S32 addW = (S32)(((U32)hi << 16) | (lo >> 16));
                    Fill_Cur_W = w + addW;
                }
                {
                    S64 prod = (S64)(S32)factor * (S64)(S32)Fill_MapU_XSlope;
                    U32 lo = (U32)(prod & 0xFFFFFFFFu);
                    S32 hi = (S32)(prod >> 32);
                    S32 addU = (S32)(((U32)hi << 16) | (lo >> 16));
                    lineU += addU;
                }
                {
                    S64 prod = (S64)(S32)factor * (S64)(S32)Fill_MapV_XSlope;
                    U32 lo = (U32)(prod & 0xFFFFFFFFu);
                    S32 hi = (S32)(prod >> 32);
                    S32 addV = (S32)(((U32)hi << 16) | (lo >> 16));
                    lineV += addV;
                }
            }

            POLYTZF_Init_Perspective(lineU, lineV, fillWidth);

            U32 remaining = fillWidth;
            while (1) {
                POLYTZF_Loop_Perspective(remaining);

                S32 curMapU = Fill_Cur_MapU;
                S32 nextMapU = Fill_Next_MapU;
                S32 curMapV = Fill_Cur_MapV;
                S32 nextMapV = Fill_Next_MapV;

                S32 incU = (nextMapU - curMapU) >> 5; /* SAR — signed shift */
                S32 incV = (nextMapV - curMapV) >> 5; /* SAR — signed shift */
                incU &= 0xFFFF;
                curMapU &= 0xFFFF;
                incV = (incV << 16) & (S32)0xFFFF0000u;
                curMapV = (curMapV << 16) & (S32)0xFFFF0000u;
                U32 uvInc = (U32)incV | (U32)incU;
                U32 uvCur = (U32)curMapV | (U32)curMapU;

                /* Fog computation from Z buffer value */
                S32 zBuf = Fill_CurZBuf >> 8;
                S32 fogDist = zBuf - (S32)Fill_ScaledFogNear;
                U32 fogRow;
                if (fogDist < 0) {
                    fogRow = 0;
                } else {
                    fogRow = ((U32)fogDist * Fill_Fog_Factor) >> 8;
                    fogRow &= 0xF000;
                }

                U32 spanLen = (remaining > 32) ? 32 : remaining;

                for (U32 px = 0; px < spanLen; px++) {
                    U32 U_int = (uvCur >> 8) & 0xFF;
                    U32 V_int = (uvCur >> 24) & 0xFF;
                    U32 mapIndex = (V_int << 8) | U_int;
                    mapIndex &= POLYTZF_RepMaskPatch;
                    U8 texel = POLYTZF_PtrMapPatch[mapIndex];
                    *line++ = POLYTZF_PtrCLUT[fogRow + texel];
                    uvCur += uvInc;
                }

                if (remaining <= 32)
                    break;

                Fill_Cur_MapU = Fill_Next_MapU;
                Fill_Cur_MapV = Fill_Next_MapV;
                Fill_Cur_MapUOverW = Fill_Next_MapUOverW;
                Fill_Cur_MapVOverW = Fill_Next_MapVOverW;
                Fill_Cur_W = Fill_Next_W;
                Fill_CurZBuf = Fill_Next_ZBuf;
                POLYTZF_Cur_ZBufOverW = POLYTZF_Next_ZBufOverW;
                remaining -= 32;
            }
        }

        if (--diffY == 0)
            break;

        Fill_CurOffLine += ScreenPitch;
        fillCurXMin += Fill_LeftSlope;
        fillCurXMax += Fill_RightSlope;
        u += Fill_MapU_LeftSlope;
        v += Fill_MapV_LeftSlope;
        w += Fill_W_LeftSlope;
        Fill_CurZBufMin += Fill_ZBuf_LeftSlope;
    }

    Fill_CurXMin = fillCurXMin;
    Fill_CurXMax = fillCurXMax;
    Fill_CurOffLine = (PTR_U8)Fill_CurOffLine;
    Fill_CurMapUMin = u;
    Fill_CurMapVMin = v;
    Fill_CurWMin = w;

    return Triangle_ReadNextEdge(NULL, NULL);
}

S32 Filler_TextureZFogSmoothZBuf(U32 nbLines, U32 fillCurXMin, U32 fillCurXMax) {
    LIB386_TRACE_CPP("Filler_TextureZFogSmoothZBuf", "1", "nbLines=%u xmin=0x%08x xmax=0x%08x", nbLines, fillCurXMin, fillCurXMax);
    LIB386_TRACE_CPP("Filler_TextureZFogSmoothZBuf", "1b", "LeftSlope=%d RightSlope=%d curY=%d",
                     Fill_LeftSlope, Fill_RightSlope, Fill_CurY);
    LIB386_TRACE_CPP("Filler_TextureZFogSmoothZBuf", "1c", "U_XS=%d V_XS=%d W_XS=%d ZBuf_XS=%d",
                     Fill_MapU_XSlope, Fill_MapV_XSlope, Fill_W_XSlope, Fill_ZBuf_XSlope);
    LIB386_TRACE_CPP("Filler_TextureZFogSmoothZBuf", "1d", "U_LS=%d V_LS=%d W_LS=%d ZBuf_LS=%d",
                     Fill_MapU_LeftSlope, Fill_MapV_LeftSlope, Fill_W_LeftSlope, Fill_ZBuf_LeftSlope);
    LIB386_TRACE_CPP("Filler_TextureZFogSmoothZBuf", "1e", "curU=%d curV=%d curW=%d curZBuf=%u patch=%u",
                     Fill_CurMapUMin, Fill_CurMapVMin, Fill_CurWMin, Fill_CurZBufMin, Fill_Patch);
    U32 diffY = nbLines + 1;
    Fill_CurY += diffY;
    S32 u = Fill_CurMapUMin;
    S32 v = Fill_CurMapVMin;
    S32 w = Fill_CurWMin;
    U32 patch = Fill_Patch - 1;

    static U32 ZBuf_RepMaskPatch;
    static PTR_U8 ZBuf_PtrMapPatch;
    static PTR_U8 ZBuf_PtrCLUT;
    static PTR_U8 ZBuf_PtrLog;
    static PTR_U16 ZBuf_PtrZBuf;
    static U32 ZBuf_DecZ;
    static U32 ZBuf_IntZ;

    if (patch == 0) {
        Fill_Patch = patch;
        ZBuf_PtrCLUT = PtrCLUTFog + 12 * 256;
        ZBuf_RepMaskPatch = RepMask;
        ZBuf_PtrMapPatch = PtrMap;
        ZBuf_PtrLog = (PTR_U8)Log;
        ZBuf_PtrZBuf = PtrZBuffer;
        ZBuf_DecZ = (U32)Fill_ZBuf_XSlope << 24;
        ZBuf_IntZ = ((U32)Fill_ZBuf_XSlope >> 8) & 0xFFFF;
    } else {
        Fill_CurOffLine += ScreenPitch;
        fillCurXMin += Fill_LeftSlope;
        fillCurXMax += Fill_RightSlope;
        u += Fill_MapU_LeftSlope;
        v += Fill_MapV_LeftSlope;
        w += Fill_W_LeftSlope;
        Fill_CurWMin = w;
        Fill_CurZBufMin += Fill_ZBuf_LeftSlope;
    }

    /* What a pixel needs, held in locals: a byte written to the screen can alias any of the statics, so the compiler would load
       each again after every pixel. */
    U16 *const zBuf = ZBuf_PtrZBuf;
    U8 *const log = ZBuf_PtrLog;
    const U8 *const map = ZBuf_PtrMapPatch;
    const U8 *const clut = ZBuf_PtrCLUT;
    const U32 repMask = ZBuf_RepMaskPatch, decZ = ZBuf_DecZ, intZ = ZBuf_IntZ;
    const S32 filter = PolyTexFilter;

    while (1) {
        PTR_U8 line = Fill_CurOffLine;
        U32 xStart = fillCurXMin >> 16;
        U32 xEnd = fillCurXMax >> 16;
        if (xEnd > xStart) {
            U32 fillWidth = xEnd - xStart;
            line += xStart;

            S32 lineU = u;
            S32 lineV = v;

            Fill_CurWMin = w;
            Fill_Cur_W = w;

            U32 factor = (fillCurXMin & 0xFFFF) ^ 0xFFFF;
            if (fillWidth > 32) {
                {
                    S64 prod = (S64)(S32)factor * (S64)(S32)Fill_W_XSlope;
                    U32 lo = (U32)(prod & 0xFFFFFFFFu);
                    S32 hi = (S32)(prod >> 32);
                    S32 addW = (S32)(((U32)hi << 16) | (lo >> 16));
                    Fill_Cur_W = w + addW;
                }
                {
                    S64 prod = (S64)(S32)factor * (S64)(S32)Fill_MapU_XSlope;
                    U32 lo = (U32)(prod & 0xFFFFFFFFu);
                    S32 hi = (S32)(prod >> 32);
                    S32 addU = (S32)(((U32)hi << 16) | (lo >> 16));
                    lineU += addU;
                }
                {
                    S64 prod = (S64)(S32)factor * (S64)(S32)Fill_MapV_XSlope;
                    U32 lo = (U32)(prod & 0xFFFFFFFFu);
                    S32 hi = (S32)(prod >> 32);
                    S32 addV = (S32)(((U32)hi << 16) | (lo >> 16));
                    lineV += addV;
                }
            }

            POLYTZF_Init_Perspective(lineU, lineV, fillWidth);

            U32 remaining = fillWidth;
            while (1) {
                POLYTZF_Loop_Perspective(remaining);

                S32 curMapU = Fill_Cur_MapU;
                S32 nextMapU = Fill_Next_MapU;
                S32 curMapV = Fill_Cur_MapV;
                S32 nextMapV = Fill_Next_MapV;

                S32 incU = (nextMapU - curMapU) >> 5;
                S32 incV = (nextMapV - curMapV) >> 5;
                incU &= 0xFFFF;
                curMapU &= 0xFFFF;
                incV = (incV << 16) & (S32)0xFFFF0000u;
                curMapV = (curMapV << 16) & (S32)0xFFFF0000u;
                U32 uvInc = (U32)incV | (U32)incU;
                U32 uvCur = (U32)curMapV | (U32)curMapU;

                S32 zBufVal = Fill_CurZBuf >> 8;
                S32 fogDist = zBufVal - (S32)Fill_ScaledFogNear;
                U32 fogRow;
                if (fogDist < 0) {
                    fogRow = 0;
                } else {
                    fogRow = ((U32)fogDist * Fill_Fog_Factor) >> 8;
                    fogRow &= 0xF000;
                }

                /* Z-buffer: rotated representation matching ASM's ror esi,8 */
                U32 zRot = ((U32)Fill_CurZBuf >> 8) | ((U32)Fill_CurZBuf << 24);

                U32 spanLen = (remaining > 32) ? 32 : remaining;
                U32 pixOfs = (U32)(line - log);

                for (U32 px = 0; px < spanLen; px++) {
                    U16 zComp = (U16)zRot;

                    if (zBuf[pixOfs] >= zComp) {
                        zBuf[pixOfs] = zComp;

                        U32 U_int = (uvCur >> 8) & 0xFF;
                        U32 V_int = (uvCur >> 24) & 0xFF;
                        U32 mapIndex = (V_int << 8) | U_int;
                        mapIndex &= repMask;
                        U8 outIdx = clut[fogRow + map[mapIndex]];
                        if (filter != POLY_TEX_FILTER_OFF) {
                            /* Sea and sky stretch one 128x128 page over a whole
                               world-sized quad, so their texels are the coarsest
                               in the renderer. Fog row is per-pixel here, so each
                               tap has to go through the CLUT before blending. */
                            const U32 uNext = (U_int + 1) & 0xFF;
                            const U32 qu = (uvCur & 0xFF) >> 6;
                            const U32 iU = ((V_int << 8) | uNext) & repMask;
                            const U8 bU = clut[fogRow + map[iU]];
                            outIdx = POLY_BLEND(outIdx, bU, qu);
                            if (filter == POLY_TEX_FILTER_BILINEAR) {
                                const U32 vNext = (V_int + 1) & 0xFF;
                                const U32 iV = ((vNext << 8) | U_int) & repMask;
                                const U32 iUV = ((vNext << 8) | uNext) & repMask;
                                const U8 aV = clut[fogRow + map[iV]];
                                const U8 bV = clut[fogRow + map[iUV]];
                                const U8 lower = POLY_BLEND(aV, bV, qu);
                                const U32 qv = ((uvCur >> 16) & 0xFF) >> 6;
                                outIdx = POLY_BLEND(outIdx, lower, qv);
                            }
                        }
                        log[pixOfs] = outIdx;
                    }

                    uvCur += uvInc;

                    /* Z interpolation: add/adc matching ASM */
                    U32 oldZ = zRot;
                    zRot += decZ;
                    U32 carry = (zRot < oldZ) ? 1 : 0;
                    zRot += intZ + carry;

                    pixOfs++;
                }

                line += spanLen;

                if (remaining <= 32)
                    break;

                Fill_Cur_MapU = Fill_Next_MapU;
                Fill_Cur_MapV = Fill_Next_MapV;
                Fill_Cur_MapUOverW = Fill_Next_MapUOverW;
                Fill_Cur_MapVOverW = Fill_Next_MapVOverW;
                Fill_Cur_W = Fill_Next_W;
                Fill_CurZBuf = Fill_Next_ZBuf;
                POLYTZF_Cur_ZBufOverW = POLYTZF_Next_ZBufOverW;
                remaining -= 32;
            }
        }

        if (--diffY == 0)
            break;

        Fill_CurOffLine += ScreenPitch;
        fillCurXMin += Fill_LeftSlope;
        fillCurXMax += Fill_RightSlope;
        u += Fill_MapU_LeftSlope;
        v += Fill_MapV_LeftSlope;
        w += Fill_W_LeftSlope;
        Fill_CurZBufMin += Fill_ZBuf_LeftSlope;
    }

    Fill_CurXMin = fillCurXMin;
    Fill_CurXMax = fillCurXMax;
    Fill_CurOffLine = (PTR_U8)Fill_CurOffLine;
    Fill_CurMapUMin = u;
    Fill_CurMapVMin = v;
    Fill_CurWMin = w;

    return Triangle_ReadNextEdge(NULL, NULL);
}

S32 Filler_TextureZFogSmoothNZW(U32 nbLines, U32 fillCurXMin, U32 fillCurXMax) {
    U32 diffY = nbLines + 1;
    Fill_CurY += diffY;
    S32 u = Fill_CurMapUMin;
    S32 v = Fill_CurMapVMin;
    S32 w = Fill_CurWMin;
    U32 patch = Fill_Patch - 1;

    static U32 NZW_RepMaskPatch;
    static PTR_U8 NZW_PtrMapPatch;
    static PTR_U8 NZW_PtrCLUT;
    static PTR_U8 NZW_PtrLog;
    static PTR_U16 NZW_PtrZBuf;
    static U32 NZW_DecZ;
    static U32 NZW_IntZ;

    if (patch == 0) {
        Fill_Patch = patch;
        NZW_PtrCLUT = PtrCLUTFog + 12 * 256;
        NZW_RepMaskPatch = RepMask;
        NZW_PtrMapPatch = PtrMap;
        NZW_PtrLog = (PTR_U8)Log;
        NZW_PtrZBuf = PtrZBuffer;
        NZW_DecZ = (U32)Fill_ZBuf_XSlope << 24;
        NZW_IntZ = ((U32)Fill_ZBuf_XSlope >> 8) & 0xFFFF;
    } else {
        Fill_CurOffLine += ScreenPitch;
        fillCurXMin += Fill_LeftSlope;
        fillCurXMax += Fill_RightSlope;
        u += Fill_MapU_LeftSlope;
        v += Fill_MapV_LeftSlope;
        w += Fill_W_LeftSlope;
        Fill_CurWMin = w;
        Fill_CurZBufMin += Fill_ZBuf_LeftSlope;
    }

    while (1) {
        PTR_U8 line = Fill_CurOffLine;
        U32 xStart = fillCurXMin >> 16;
        U32 xEnd = fillCurXMax >> 16;
        LIB386_TRACE_CPP("Filler_TextureZFogSmoothZBuf", "2", "scanline xS=%u xE=%u u=%d v=%d w=%d zb=%u",
                         xStart, xEnd, u, v, w, Fill_CurZBufMin);
        if (xEnd > xStart) {
            U32 fillWidth = xEnd - xStart;
            line += xStart;

            S32 lineU = u;
            S32 lineV = v;

            Fill_CurWMin = w;
            Fill_Cur_W = w;

            U32 factor = (fillCurXMin & 0xFFFF) ^ 0xFFFF;
            if (fillWidth > 32) {
                {
                    S64 prod = (S64)(S32)factor * (S64)(S32)Fill_W_XSlope;
                    U32 lo = (U32)(prod & 0xFFFFFFFFu);
                    S32 hi = (S32)(prod >> 32);
                    S32 addW = (S32)(((U32)hi << 16) | (lo >> 16));
                    Fill_Cur_W = w + addW;
                }
                {
                    S64 prod = (S64)(S32)factor * (S64)(S32)Fill_MapU_XSlope;
                    U32 lo = (U32)(prod & 0xFFFFFFFFu);
                    S32 hi = (S32)(prod >> 32);
                    S32 addU = (S32)(((U32)hi << 16) | (lo >> 16));
                    lineU += addU;
                }
                {
                    S64 prod = (S64)(S32)factor * (S64)(S32)Fill_MapV_XSlope;
                    U32 lo = (U32)(prod & 0xFFFFFFFFu);
                    S32 hi = (S32)(prod >> 32);
                    S32 addV = (S32)(((U32)hi << 16) | (lo >> 16));
                    lineV += addV;
                }
            }

            POLYTZF_Init_Perspective(lineU, lineV, fillWidth);

            U32 remaining = fillWidth;
            while (1) {
                POLYTZF_Loop_Perspective(remaining);

                S32 curMapU = Fill_Cur_MapU;
                S32 nextMapU = Fill_Next_MapU;
                S32 curMapV = Fill_Cur_MapV;
                S32 nextMapV = Fill_Next_MapV;

                S32 incU = (nextMapU - curMapU) >> 5;
                S32 incV = (nextMapV - curMapV) >> 5;
                incU &= 0xFFFF;
                curMapU &= 0xFFFF;
                incV = (incV << 16) & (S32)0xFFFF0000u;
                curMapV = (curMapV << 16) & (S32)0xFFFF0000u;
                U32 uvInc = (U32)incV | (U32)incU;
                U32 uvCur = (U32)curMapV | (U32)curMapU;

                S32 zBufVal = Fill_CurZBuf >> 8;
                S32 fogDist = zBufVal - (S32)Fill_ScaledFogNear;
                U32 fogRow;
                if (fogDist < 0) {
                    fogRow = 0;
                } else {
                    fogRow = ((U32)fogDist * Fill_Fog_Factor) >> 8;
                    fogRow &= 0xF000;
                }

                /* Z-buffer: rotated representation matching ASM's ror esi,8 */
                U32 zRot = ((U32)Fill_CurZBuf >> 8) | ((U32)Fill_CurZBuf << 24);

                U32 spanLen = (remaining > 32) ? 32 : remaining;
                U32 pixOfs = (U32)(line - NZW_PtrLog);

                for (U32 px = 0; px < spanLen; px++) {
                    U16 zComp = (U16)zRot;

                    if (NZW_PtrZBuf[pixOfs] >= zComp) {
                        /* NZW: NO Z-buffer write */
                        U32 U_int = (uvCur >> 8) & 0xFF;
                        U32 V_int = (uvCur >> 24) & 0xFF;
                        U32 mapIndex = (V_int << 8) | U_int;
                        mapIndex &= NZW_RepMaskPatch;
                        U8 texel = NZW_PtrMapPatch[mapIndex];
                        NZW_PtrLog[pixOfs] = NZW_PtrCLUT[fogRow + texel];
                    }

                    uvCur += uvInc;

                    /* Z interpolation: add/adc matching ASM */
                    U32 oldZ = zRot;
                    zRot += NZW_DecZ;
                    U32 carry = (zRot < oldZ) ? 1 : 0;
                    zRot += NZW_IntZ + carry;

                    pixOfs++;
                }

                line += spanLen;

                if (remaining <= 32)
                    break;

                Fill_Cur_MapU = Fill_Next_MapU;
                Fill_Cur_MapV = Fill_Next_MapV;
                Fill_Cur_MapUOverW = Fill_Next_MapUOverW;
                Fill_Cur_MapVOverW = Fill_Next_MapVOverW;
                Fill_Cur_W = Fill_Next_W;
                Fill_CurZBuf = Fill_Next_ZBuf;
                POLYTZF_Cur_ZBufOverW = POLYTZF_Next_ZBufOverW;
                remaining -= 32;
            }
        }

        if (--diffY == 0)
            break;

        Fill_CurOffLine += ScreenPitch;
        fillCurXMin += Fill_LeftSlope;
        fillCurXMax += Fill_RightSlope;
        u += Fill_MapU_LeftSlope;
        v += Fill_MapV_LeftSlope;
        w += Fill_W_LeftSlope;
        Fill_CurZBufMin += Fill_ZBuf_LeftSlope;
    }

    Fill_CurXMin = fillCurXMin;
    Fill_CurXMax = fillCurXMax;
    Fill_CurOffLine = (PTR_U8)Fill_CurOffLine;
    Fill_CurMapUMin = u;
    Fill_CurMapVMin = v;
    Fill_CurWMin = w;

    return Triangle_ReadNextEdge(NULL, NULL);
}
