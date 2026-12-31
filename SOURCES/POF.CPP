#include "C_EXTERN.H"
#include "EXTFOV.H" /* ExtFov_StrokeNow */

#include <SYSTEM/LE.H>

//***************************************************************************
S32 PofDisplay3DExt(S32 x, S32 y, S32 z, S32 num_pof, S32 scale, S32 rotation) {
    S32 coul, n;
    S32 x0, y0, scale3d;
    S32 xpc, ypc;
    S16 *ptr_point;
    U8 *ptrw; // the POF's points: X and Z as S16 LE pairs, at any offset
    U8 p;
    U8 *ptr_pof;

    //	ptr_pof = (U8*)HQR_Get( HQR_Pof, num_pof ) ;

    ptr_pof = BufferPof + ReadLE_U32(BufferPof + num_pof * 4);

    LongWorldRotatePoint(x, y, z);
    x0 = Z0;

    if (!LongProjectPoint(X0, Y0 + 1000, Z0))
        return FALSE;
    y0 = Yp;

    if (!LongProjectPoint(X0, Y0, Z0))
        return FALSE;
    xpc = Xp * 65536 + 32768;
    ypc = Yp * 65536 + 32768;

    scale3d = ((Yp - y0) * 65536 + scale / 2) / scale;

    coul = *ptr_pof++; // couleur

    n = *ptr_pof++; // nb point

    ClearScreenMinMax();

    if (rotation != 0) {
        ptrw = ptr_pof;
        ptr_point = (S16 *)Obj_ListRotatedPoints;

        for (p = 0; p < n; p++) {
            Rotate(ReadLE_S16(ptrw), ReadLE_S16(ptrw + 2), rotation);

            Xp = (xpc + X0 * scale3d) / 65536;
            Yp = (ypc + Z0 * scale3d) / 65536;

            AdjustScreenMinMax();

            *ptr_point++ = (S16)Xp;
            *ptr_point++ = (S16)Yp;
            ptrw += 4;
        }

        ptr_pof = ptrw;
    } else {
        ptrw = ptr_pof;
        ptr_point = (S16 *)Obj_ListRotatedPoints;

        for (p = 0; p < n; p++) {
            Xp = (xpc + ReadLE_S16(ptrw) * scale3d) / 65536;
            Yp = (ypc + ReadLE_S16(ptrw + 2) * scale3d) / 65536;
            ptrw += 4;

            AdjustScreenMinMax();

            *ptr_point++ = (S16)Xp;
            *ptr_point++ = (S16)Yp;
        }

        ptr_pof = ptrw;
    }

    const S32 width = ExtFov_StrokeNow(1);
    ScreenXMin -= width / 2, ScreenYMin -= width / 2;
    ScreenXMax += width / 2, ScreenYMax += width / 2;

    n = *ptr_pof++; // nb line
    while (n > 0) {
        p = *ptr_pof++;

        ptr_point = (S16 *)Obj_ListRotatedPoints + p * 2;

        x0 = *ptr_point++;
        y0 = *ptr_point;

        p = *ptr_pof++;

        ptr_point = (S16 *)Obj_ListRotatedPoints + p * 2;

        Xp = *ptr_point++;
        Yp = *ptr_point;

        // As wide as a 1997 pixel is now, across the way the line runs.
        for (S32 w = 0; w < width; w++) {
            const S32 by = w - (width - 1) / 2;
            const S32 dx = abs(Yp - y0) >= abs(Xp - x0) ? by : 0, dy = dx || !by ? 0 : by;
            Line(x0 + dx, y0 + dy, Xp + dx, Yp + dy, coul);
        }

        n--;
    }

    return (TRUE);
}
