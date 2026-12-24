#pragma once

/*
 * The arithmetic of the polygon fillers' setup, and the truncation it runs
 * under.
 *
 * The 1997 fillers compute a triangle's slopes and a span's 1/W on the x87,
 * between fldcw [Status_Int] and fldcw [Status_Float], and store them with
 * fistp. POLY_REAL is the 3D routines' X87_REAL (3D/X87REAL.H), PolyFistp
 * rounds it by the current mode as fistp does, and PolyTruncateScope is the
 * pair of fldcw.
 */

#include <3D/X87REAL.H>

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
