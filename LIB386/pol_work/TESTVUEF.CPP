#include <POLYGON/TESTVUE.H>

#include <SYSTEM/UTILS.H>
#include <SYSTEM/DEBUG_TRACES.H>
#include <POLYGON/POLYREAL.H>

// ╔═════════════════════════════════════════════════════════════════╗
// ║ TestVisible : Tests the visibility of a poly                    ║
// ╟─────────────────────────────────────────────────────────────────╢
// ║ Call: ESI = Pointer on an array of STRUC_POINT                  ║
// ╟─────────────────────────────────────────────────────────────────╢
// ║ Return: EAX = TRUE if polygon visible                           ║
// ║                                                                 ║
// ╚═════════════════════════════════════════════════════════════════╝
S32 TestVuePoly(Struc_Point *ptr) {
    LIB386_TRACE_CPP("TestVuePolyF", "1", "input=%p", (void *)ptr);
    Struc_Point *ptr2 = ptr + 1;
    Struc_Point *ptr3 = ptr + 2;

    POLY_REAL result = ((POLY_REAL)ptr2->Pt_XE - (POLY_REAL)ptr->Pt_XE) * ((POLY_REAL)ptr->Pt_YE - (POLY_REAL)ptr3->Pt_YE) - ((POLY_REAL)ptr->Pt_XE - (POLY_REAL)ptr3->Pt_XE) * ((POLY_REAL)ptr2->Pt_YE - (POLY_REAL)ptr->Pt_YE);
    return ROUND(result) >= 0.0;
}
