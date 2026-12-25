#pragma once

/*
 * The arithmetic of the polygon fillers' setup, and the truncation it runs
 * under.
 *
 * The 1997 fillers compute a triangle's slopes and a span's 1/W on the x87,
 * between fldcw [Status_Int] and fldcw [Status_Float], and store them with
 * fistp.
 *
 * On 64-bit x86 they are computed in double, with SSE2: POLY_REAL is double,
 * PolyFistp is cvtsd2si, which rounds by MXCSR as fistp does by the x87's
 * control word (and gives 0x80000000 out of range, as fistp does), and
 * PolyTruncateScope changes MXCSR alone. Every other target takes the 3D
 * routines' X87_REAL (3D/X87REAL.H) and the C library's rounding mode, 32-bit
 * x86 among them, which the ASM equivalence tests run on. POLYREAL_PORTABLE
 * takes that branch on 64-bit x86 too: tests/polyreal draws with both and
 * compares.
 *
 * A compiler does not know that a sum or a conversion depends on the rounding
 * mode: it may reuse one made outside the scope, or fold one of constants. The
 * operands and the results are volatile in the fillers, which keeps them in it.
 */

#include <3D/X87REAL.H>

#if !defined(POLYREAL_PORTABLE) && (defined(_M_X64) || (defined(__x86_64__) && defined(__SSE2__)))

#include <emmintrin.h>

typedef double POLY_REAL;

static inline S32 PolyFistp(POLY_REAL v) {
    return _mm_cvtsd_si32(_mm_set_sd(v));
}

class PolyTruncateScope {
  public:
    PolyTruncateScope() : Saved(_mm_getcsr()) { _mm_setcsr(Saved | _MM_ROUND_TOWARD_ZERO); }
    ~PolyTruncateScope() { _mm_setcsr(Saved); }

  private:
    unsigned int Saved;
    PolyTruncateScope(const PolyTruncateScope &);
    PolyTruncateScope &operator=(const PolyTruncateScope &);
};

#else

#include <fenv.h>

typedef X87_REAL POLY_REAL;

static inline S32 PolyFistp(POLY_REAL v) {
    return X87Fistp(v);
}

class PolyTruncateScope {
  public:
    PolyTruncateScope() : Saved(fegetround()) { fesetround(FE_TOWARDZERO); }
    ~PolyTruncateScope() { fesetround(Saved); }

  private:
    int Saved;
    PolyTruncateScope(const PolyTruncateScope &);
    PolyTruncateScope &operator=(const PolyTruncateScope &);
};

#endif
