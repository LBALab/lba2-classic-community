/* Host-only tests for SOURCES/SAVEGAME_LOAD_BOUNDS.CPP (issue #62 helpers). */

#undef NDEBUG /* the checks are asserts, in a Release build too */
#include <cassert>
#include <cstring>
#include <vector>

#include <SYSTEM/ADELINE_TYPES.H>
#include <SYSTEM/LZ.H>

#include "SAVEGAME_LOAD_BOUNDS.H"

int main() {
    /* Screen-sized scratch buffer */
    const U32 cap = SaveLoadScreenBufferBytes();
    std::vector<U8> buf(cap, 0);
    U8 *base = &buf[0];

    /* Valid minimal staging: compressed starts at base+0, sizefile small, tail fits */
    {
        S32 sizefile = 10;
        U8 *cmp = base;
        U32 compressed = 4;
        memset(cmp + (U32)sizefile + (U32)RECOVER_AREA, 0xAB, compressed);
        S32 ok = SaveLoadValidateCompressedStaging(base, cap, cmp, compressed, sizefile);
        assert(ok == TRUE);
    }

    /* Negative sizefile rejected */
    assert(SaveLoadValidateCompressedStaging(base, cap, base, 4, -1) == FALSE);

    /* Oversize decompressed vs buffer */
    {
        S32 sizefile = (S32)(cap + 1u);
        assert(SaveLoadValidateCompressedStaging(base, cap, base, 0, sizefile) == FALSE);
    }

    /* Expanding a packed save: two plain bytes, then a block that repeats them */
    {
        static const U8 packed[] = {0x03, 'a', 'b', 0x12, 0x00};
        U8 out[8] = "-------";

        assert(SaveLoadExpandLZ(out, 6, packed, sizeof(packed)) == TRUE);
        assert(!memcmp(out, "ababab-", 7)); /* and nothing past the size asked for */

        for (U32 n = 0; n < sizeof(packed); n++) /* cut short */
            assert(SaveLoadExpandLZ(out, 6, packed, n) == FALSE);
        assert(SaveLoadExpandLZ(out, 7, packed, sizeof(packed)) == FALSE); /* too little in it */
    }
    {
        static const U8 before[] = {0x01, 'a', 0x10, 0x00}; /* 2 back, with 1 written */
        U8 out[8];

        assert(SaveLoadExpandLZ(out, 3, before, sizeof(before)) == FALSE);
    }

    /* The per-object stride-sniff tests that used to live here were removed with
     * SaveLoadGuessObjectWireStride: the reader is now canonical-first (32-bit
     * wire, native fallback on validation failure), so there is no first-guess
     * heuristic to unit-test. The wire layout is locked by tests/save_wire/ and
     * the SAVEGAME_WIRE.H size asserts; the read path is exercised by the corpus
     * harness (tests/savegame/corpus). */

    return 0;
}
