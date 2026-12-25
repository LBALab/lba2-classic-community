#include <POLYGON/CLIPPERZ.H>
#include <SYSTEM/DEBUG_TRACES.H>
#include <POLYGON/POLYREAL.H>

/* ASM Clipping_ZFPU sets the x87 FPU to chop (truncate-toward-zero) rounding
 * via fldcw [Status_Int] before computing, then restores round-to-nearest via
 * fldcw [Status_Float].  We replicate this with PolyTruncateScope
 * (POLYGON/POLYREAL.H) so that ALL intermediate POLY_REAL arithmetic (fdiv,
 * fmul, fadd) truncates, matching the ASM bit-for-bit. */
void Clipping_ZFPU(STRUC_CLIPVERTEX *current, STRUC_CLIPVERTEX *last, STRUC_CLIPVERTEX *dst, int zclip) {
    LIB386_TRACE_CPP("Clipping_ZFPU", "1", "cur=(%d,%d,%d) last=(%d,%d,%d) zclip=%d",
                     current->V_X0, current->V_Y0, current->V_Z0, last->V_X0, last->V_Y0, last->V_Z0, zclip);
    PolyTruncateScope truncate;

    S32 currentZ = current->V_Z0;
    S32 lastZ = last->V_Z0;
    volatile POLY_REAL factor = (POLY_REAL)(zclip - lastZ) / (POLY_REAL)(currentZ - lastZ);

    U32 currentMapU = *(U32 *)&current->V_MapU;
    U32 lastMapU = *(U32 *)&last->V_MapU;

    S32 currentU = currentMapU & 0xFFFF;
    S32 currentV = (currentMapU >> 16) & 0xFFFF;
    S32 lastU = lastMapU & 0xFFFF;
    S32 lastV = (lastMapU >> 16) & 0xFFFF;

    S32 diffU = currentU - lastU;
    S32 diffV = currentV - lastV;

    S32 currentLight = current->V_Light & 0xFFFF;
    S32 lastLight = last->V_Light & 0xFFFF;
    S32 diffLight = currentLight - lastLight;

    volatile POLY_REAL interpX = (POLY_REAL)last->V_X0 + (POLY_REAL)(current->V_X0 - last->V_X0) * factor;
    volatile POLY_REAL interpY = (POLY_REAL)last->V_Y0 + (POLY_REAL)(current->V_Y0 - last->V_Y0) * factor;
    volatile POLY_REAL interpU = (POLY_REAL)lastU + (POLY_REAL)diffU * factor;
    volatile POLY_REAL interpV = (POLY_REAL)lastV + (POLY_REAL)diffV * factor;
    volatile POLY_REAL interpLight = (POLY_REAL)lastLight + (POLY_REAL)diffLight * factor;

    dst->V_X0 = (S32)interpX;
    dst->V_Y0 = (S32)interpY;
    dst->V_Z0 = zclip;

    U32 finalU = ((S32)interpU) & 0xFFFF;
    U32 finalV = ((S32)interpV) & 0xFFFF;
    *(U32 *)&dst->V_MapU = finalU | (finalV << 16);

    dst->V_Light = (U16)((S32)interpLight);
    dst->V_Dummy = current->V_Dummy;
}

U32 ClipperZ(STRUC_CLIPVERTEX dst[], STRUC_CLIPVERTEX src[], U32 nbvertex, S32 zclip, S32 flag) {
    LIB386_TRACE_CPP("ClipperZ", "1", "dst=%p src=%p n=%d zclip=%d flag=%d", dst, src, nbvertex, zclip, flag);
    U32 newNbVertex = 0;
    STRUC_CLIPVERTEX *outVertex = dst;

    if (flag == 0) {
        STRUC_CLIPVERTEX *currentVertex = src - 1;
        STRUC_CLIPVERTEX *lastVertex = &src[nbvertex - 1];
        U8 lastVertexVisible = (lastVertex->V_Z0 < zclip) ? 1 : 0;

        while (1) {
            currentVertex++;

            if (currentVertex->V_Z0 >= zclip) {
                // Current vertex is in the good half-space
                if (lastVertexVisible) {
                    Clipping_ZFPU(currentVertex, lastVertex, outVertex, zclip);
                    outVertex++;
                    newNbVertex++;
                }
                outVertex->V_X0 = currentVertex->V_X0;
                outVertex->V_Y0 = currentVertex->V_Y0;
                outVertex->V_Z0 = currentVertex->V_Z0;
                outVertex->V_MapU = currentVertex->V_MapU;
                outVertex->V_MapV = currentVertex->V_MapV;
                outVertex->V_Light = currentVertex->V_Light;
                outVertex->V_Dummy = currentVertex->V_Dummy;
                newNbVertex++;
                outVertex++;
                lastVertexVisible = 0;
            } else {
                // Current vertex is in the wrong half-space
                if (!lastVertexVisible) {
                    Clipping_ZFPU(currentVertex, lastVertex, outVertex, zclip);
                    outVertex++;
                    newNbVertex++;
                    lastVertexVisible = 1;
                    if (currentVertex == lastVertex) {
                        return newNbVertex;
                    }
                }
            }

            lastVertex = currentVertex;
            if (currentVertex == &src[nbvertex - 1]) {
                return newNbVertex;
            }
        }
    } else // Negative half-space case
    {
        STRUC_CLIPVERTEX *currentVertex = src - 1;
        STRUC_CLIPVERTEX *lastVertex = &src[nbvertex - 1];
        U8 lastVertexVisible = (lastVertex->V_Z0 > zclip) ? 1 : 0;

        while (1) {
            currentVertex++;

            if (currentVertex->V_Z0 <= zclip) {
                // Current vertex is in the good half-space
                if (lastVertexVisible) {
                    Clipping_ZFPU(currentVertex, lastVertex, outVertex, zclip);
                    outVertex++;
                    newNbVertex++;
                }
                outVertex->V_X0 = currentVertex->V_X0;
                outVertex->V_Y0 = currentVertex->V_Y0;
                outVertex->V_Z0 = currentVertex->V_Z0;
                outVertex->V_MapU = currentVertex->V_MapU;
                outVertex->V_MapV = currentVertex->V_MapV;
                outVertex->V_Light = currentVertex->V_Light;
                outVertex->V_Dummy = currentVertex->V_Dummy;
                newNbVertex++;
                outVertex++;
                lastVertexVisible = 0;
            } else {
                // Current vertex is in the wrong half-space
                if (!lastVertexVisible) {
                    Clipping_ZFPU(currentVertex, lastVertex, outVertex, zclip);
                    outVertex++;
                    newNbVertex++;
                    lastVertexVisible = 1;
                    if (currentVertex == &src[nbvertex - 1]) {
                        return newNbVertex;
                    }
                }
            }

            lastVertex = currentVertex;
            if (currentVertex == &src[nbvertex - 1]) {
                return newNbVertex;
            }
        }
    }
}
