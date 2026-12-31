#include <POLYGON/NEARCUT.H>

#include <3D/CAMERA.H>

#include <string.h>

// -----------------------------------------------------------------------------
#ifdef __cplusplus
extern "C" {
#endif

/* See NEARCUT.H. Integers throughout, so every platform draws the same. */

/* 4 corners, one more from each of the near cut, a strip's far cut and the four
 * sides, and room to spare. */
#define CUT_MAX 16

/* A corner is placed at most this many pixels from the middle: Struc_Point holds
 * 16 bits. */
#define CUT_REACH 16000

S32 NearCut = 0;

typedef enum {
    SIDE_NEAR, /* keeps Z >= at */
    SIDE_FAR,  /* keeps Z <= at */
    SIDE_RIGHT,
    SIDE_LEFT,
    SIDE_TOP,
    SIDE_BOTTOM,
    SIDE_COUNT
} T_CUT_SIDE;

/* n / d to nearest, ties to even, as the projections round. d > 0. */
static S32 DivNear(S64 n, S64 d) {
    S64 q = n / d;
    const S64 r = n % d;
    const S64 twice = r < 0 ? -2 * r : 2 * r;

    if (twice > d || (twice == d && (q & 1)))
        q += n < 0 ? -1 : 1;
    return (S32)q;
}

S32 NearCut_Faces(const T_CUT_CORNER *a, const T_CUT_CORNER *b, const T_CUT_CORNER *c) {
    return (S64)a->X * ((S64)b->Y * c->Z - (S64)b->Z * c->Y) -
               (S64)a->Y * ((S64)b->X * c->Z - (S64)b->Z * c->X) +
               (S64)a->Z * ((S64)b->X * c->Y - (S64)b->Y * c->X) >=
           0;
}

/* How far inside a side a corner is; negative outside. Linear along an edge. */
static S64 Inside(const T_CUT_CORNER *p, S32 side, S32 at) {
    const S64 reach = (S64)CUT_REACH * p->Z;

    switch (side) {
    case SIDE_NEAR:
        return (S64)p->Z - at;
    case SIDE_FAR:
        return (S64)at - p->Z;
    case SIDE_RIGHT:
        return reach - (S64)p->X * LFactorX;
    case SIDE_LEFT:
        return reach + (S64)p->X * LFactorX;
    case SIDE_TOP:
        return reach - (S64)p->Y * LFactorY;
    default:
        return reach + (S64)p->Y * LFactorY;
    }
}

/* Where the edge a-b crosses a side, `ia` and `ib` being how far inside each end
 * is. Counted from the further end whichever way round the edge comes, so the two
 * polygons that share it get the same corner. */
static void Crossing(T_CUT_CORNER *out, const T_CUT_CORNER *a, S64 ia, const T_CUT_CORNER *b, S64 ib) {
    S64 part, whole;

    if (b->Z > a->Z ||
        (b->Z == a->Z && (b->X > a->X || (b->X == a->X && b->Y > a->Y)))) {
        const T_CUT_CORNER *c = a;
        const S64 ic = ia;

        a = b;
        b = c;
        ia = ib;
        ib = ic;
    }
    part = ia < 0 ? -ia : ia;
    whole = ia > ib ? ia - ib : ib - ia;
    while (whole > 0x3FFFFFFF) {
        part >>= 1;
        whole >>= 1;
    }
    out->X = a->X + DivNear((S64)(b->X - a->X) * part, whole);
    out->Y = a->Y + DivNear((S64)(b->Y - a->Y) * part, whole);
    out->Z = a->Z + DivNear((S64)(b->Z - a->Z) * part, whole);
    out->U = a->U + DivNear((S64)(b->U - a->U) * part, whole);
    out->V = a->V + DivNear((S64)(b->V - a->V) * part, whole);
    out->Light = a->Light + DivNear((S64)(b->Light - a->Light) * part, whole);
    out->Placed = 0;
    out->XE = out->YE = 0;
}

/* The part of a convex polygon inside one side. */
static S32 Cut(T_CUT_CORNER *dst, const T_CUT_CORNER *src, S32 n, S32 side, S32 at) {
    const T_CUT_CORNER *last;
    S64 was;
    S32 i, k = 0;

    if (n < 3)
        return 0;
    last = &src[n - 1];
    was = Inside(last, side, at);
    for (i = 0; i < n; i++) {
        const S64 is = Inside(&src[i], side, at);

        if ((is >= 0) != (was >= 0) && k < CUT_MAX) {
            Crossing(&dst[k], &src[i], is, last, was);
            if (side == SIDE_NEAR || side == SIDE_FAR)
                dst[k].Z = at;
            k++;
        }
        if (is >= 0 && k < CUT_MAX)
            dst[k++] = src[i];
        last = &src[i];
        was = is;
    }
    return k;
}

/* Projects a piece whose corners are all in front of the eye, and draws it. */
static S32 Place(S32 type, S32 colour, S32 n, const T_CUT_CORNER *src, S32 wNorm, T_CUT_DRAW *draw) {
    T_CUT_CORNER held[2][CUT_MAX];
    Struc_Point points[CUT_MAX + 4]; /* a filler reads past the last corner */
    S32 i, side, wide = 0;

    if (n < 3)
        return 0;
    for (i = 0; i < n; i++) {
        for (side = SIDE_RIGHT; side < SIDE_COUNT && !src[i].Placed; side++)
            wide |= Inside(&src[i], side, 0) < 0;
    }
    if (wide) {
        S32 from = 0;

        memcpy(held[0], src, n * sizeof(*src));
        for (side = SIDE_RIGHT; side < SIDE_COUNT; side++) {
            n = Cut(held[1 - from], held[from], n, side, 0);
            from = 1 - from;
        }
        if (n < 3)
            return 0;
        src = held[from];
    }

    memset(points, 0, sizeof(points));
    for (i = 0; i < n; i++) {
        const T_CUT_CORNER *p = &src[i];

        if (p->Placed) {
            points[i].Pt_XE = (S16)p->XE;
            points[i].Pt_YE = (S16)p->YE;
        } else {
            points[i].Pt_XE = (S16)(XCentre + DivNear((S64)p->X * LFactorX, p->Z));
            points[i].Pt_YE = (S16)(YCentre + DivNear(-(S64)p->Y * LFactorY, p->Z));
        }
        points[i].Pt_MapU = (U16)p->U;
        points[i].Pt_MapV = (U16)p->V;
        points[i].Pt_Light = (U16)p->Light;
        points[i].Pt_ZO = GET_ZO(p->Z);
        points[i].Pt_W = wNorm / p->Z;
    }
    return draw(type, colour, n, points);
}

/* Whether all of it is off one side of the picture. The sides are planes through
 * the eye, so this holds for corners behind it too. */
static S32 OffPicture(S32 n, const T_CUT_CORNER *src) {
    const S32 w = XCentre + 2, h = YCentre + 2;
    S32 i, right = 0, left = 0, top = 0, bottom = 0;

    for (i = 0; i < n; i++) {
        const S64 x = (S64)src[i].X * LFactorX, xEdge = (S64)src[i].Z * w;
        const S64 y = (S64)src[i].Y * LFactorY, yEdge = (S64)src[i].Z * h;

        right += x > xEdge;
        left += x < -xEdge;
        top += y > yEdge;
        bottom += y < -yEdge;
    }
    return right == n || left == n || top == n || bottom == n;
}

S32 NearCut_Fill(S32 type, S32 colour, S32 n, const T_CUT_CORNER *corners, S32 wNorm, T_CUT_DRAW *draw) {
    T_CUT_CORNER rest[2][CUT_MAX], strip[CUT_MAX];
    S32 from = 0, at = NearCut, drew = 0, i;

    if (at <= 0 || OffPicture(n, corners))
        return 0;

    n = Cut(rest[0], corners, n, SIDE_NEAR, at);

    /* The fillers step the texture and the depth evenly across the picture, which
     * is right only for a polygon that is about as far away all over. Close to the
     * eye it is not, so it is drawn in strips, each a quarter further than the
     * last. The types that divide by depth keep the texture right by themselves. */
    while (n >= 3) {
        S32 beyond = 0;

        at += at / 4 + 1;
        if (at > NearClip)
            at = NearClip;
        for (i = 0; i < n; i++)
            beyond |= rest[from][i].Z > at;
        if (!beyond || type >= POLY_TEXTURE_Z)
            return drew | Place(type, colour, n, rest[from], wNorm, draw);

        drew |= Place(type, colour, Cut(strip, rest[from], n, SIDE_FAR, at), strip, wNorm, draw);
        n = Cut(rest[1 - from], rest[from], n, SIDE_NEAR, at);
        from = 1 - from;
        if (at >= NearClip)
            return drew | Place(type, colour, n, rest[from], wNorm, draw);
    }
    return drew;
}

// =============================================================================
#ifdef __cplusplus
}
#endif
