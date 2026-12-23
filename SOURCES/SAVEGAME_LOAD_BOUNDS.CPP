/* The predictive per-object stride sniff (SaveLoadGuessObjectWireStride /
 * SaveLoadSniffNbPatchesAtStride) was retired when SaveContexte began writing the
 * canonical 32-bit wire on every host: the reader now tries that layout first and
 * only falls back to the legacy native stride on validation failure, so it no
 * longer needs a heuristic to pick a first guess. See SAVEGAME.CPP LoadContexte
 * and docs/plan/SAVE_WIRE_PLAN.md. What remains here is the compressed-staging bounds
 * validation, which is orthogonal. */

#include "SAVEGAME_LOAD_BOUNDS.H"

#include <SYSTEM/LZ.H>

#include <stdlib.h>
#include <string.h>

U32 SaveLoadScreenBufferBytes(void) {
    return (U32)(640UL * 480UL + (U32)RECOVER_AREA);
}

U32 SaveLoadSubbufferBytesFromLeadingSkip(U32 leading_skip) {
    U32 cap = SaveLoadScreenBufferBytes();
    if (leading_skip >= cap)
        return 0;
    return cap - leading_skip;
}

S32 SaveLoadValidateCompressedStaging(const U8 *screen_base, U32 screen_cap,
                                      const U8 *compressed_ptr, U32 compressed_size,
                                      S32 sizefile) {
    if (!screen_base || screen_cap == 0)
        return FALSE;
    if (sizefile < 0)
        return FALSE;
    if ((U32)sizefile > screen_cap)
        return FALSE;
    if (compressed_ptr < screen_base)
        return FALSE;
    if (compressed_ptr >= screen_base + screen_cap)
        return FALSE;
    /* ExpandLZ output occupies [compressed_ptr, compressed_ptr + (U32)sizefile) */
    if ((U32)sizefile > (U32)(screen_base + screen_cap - compressed_ptr))
        return FALSE;
    {
        const U8 *ptrdecomp = compressed_ptr + (U32)sizefile + (U32)RECOVER_AREA;
        if (ptrdecomp < compressed_ptr)
            return FALSE; /* overflow */
        if (ptrdecomp > screen_base + screen_cap)
            return FALSE;
        if (compressed_size > (U32)(screen_base + screen_cap - ptrdecomp))
            return FALSE;
    }
    return TRUE;
}

/* ExpandLZ (LIB386/SYSTEM/LZ.CPP) with blocks of 2 and up, for data that may be
 * cut short or damaged: it stops where the input ends, and at a block that
 * points before the output. */
S32 SaveLoadExpandLZ(U8 *dst, U32 dst_size, const U8 *src, U32 src_size) {
    U32 in = 0;
    U32 out = 0;

    while (out < dst_size) {
        U8 flag;
        S32 bit;

        if (in >= src_size)
            return FALSE;
        flag = src[in++];

        for (bit = 0; bit < 8 && out < dst_size; bit++, flag >>= 1) {
            if (flag & 1) {
                if (in >= src_size)
                    return FALSE;
                dst[out++] = src[in++];
            } else {
                U32 length, back;

                if (src_size - in < 2)
                    return FALSE;
                length = (U32)(src[in] & 0x0f) + 2;
                back = (((U32)src[in + 1] << 4) | (src[in] >> 4)) + 1;
                in += 2;
                if (back > out)
                    return FALSE;
                for (; length && out < dst_size; length--, out++)
                    dst[out] = dst[out - back];
            }
        }
    }
    return TRUE;
}
