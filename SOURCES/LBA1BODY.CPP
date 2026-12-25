#include "LBA1BODY.H"

#include <3D/LIGHT.H>
#include <POLYGON/POLY.H>
#include <SYSTEM/LE.H>

#include <stddef.h>
#include <string.h>

/* The records of an LBA1 body, all little-endian. A point is named by its byte offset in the list
   of points, a group by its byte offset in the list of groups. */
#define LBA1_INFO_ANIM 2 /* the body has groups */
#define LBA1_HEADER_SIZE 16
#define LBA1_POINT_SIZE 6
#define LBA1_GROUP_SIZE 38
#define LBA1_NORMAL_SIZE 8
#define LBA1_POLY_SIZE 4 /* and its corners */
#define LBA1_LINE_SIZE 8
#define LBA1_SPHERE_SIZE 8

/* A polygon's material: how it is filled. Up to 6 it isn't lit, 7 and 8 have one normal, and from
   9 every corner has its own. */
#define LBA1_MAT_FLAT 7
#define LBA1_MAT_GOURAUD 9
#define LBA1_MAT_MAX 10
#define LBA1_MAT_TRANS 5

/* The engine's nearest filler to each. It has none for four of LBA1's effects: tele (1, noise),
   copper and bopper (2 and 3, bands down the polygon) and marbre (4, from one colour to a second
   across it) are filled with the polygon's first colour, and 8, tele with a light, as 7 is. */
static const U8 PolyTypes[LBA1_MAT_MAX + 1] = {
    POLY_SOLID,   /* 0 triste */
    POLY_SOLID,   /* 1 tele */
    POLY_SOLID,   /* 2 copper */
    POLY_SOLID,   /* 3 bopper */
    POLY_SOLID,   /* 4 marbre */
    POLY_TRANS,   /* 5 trans */
    POLY_TRAME,   /* 6 trame */
    POLY_FLAT,    /* 7 flat */
    POLY_FLAT,    /* 8 flat tele */
    POLY_GOURAUD, /* 9 gouraud */
    POLY_DITHER   /* 10 dither */
};

#define QUAD_BIT 0x8000 /* in a run's type: quadrilaterals */

/* Every point and every polygon has a normal of its own, and no body uses more. */
#define MAX_NORMALS (MAX_NB_POINTS + MAX_NB_POLYS)

/* LBA1 lights a normal N with floor((N . L) / range), L being 59 long (NORMAL_UNIT - 5). The
   engine lights it with (N' . L') / 65536, L' being LIB_NORMAL_UNIT long, and shades in 256ths of
   a colour. So N' = N * LIGHT_SCALE / range for the same light. */
#define LIGHT_SCALE (59 * 256 * 65536 / LIB_NORMAL_UNIT)

typedef struct {
    const U8 *Data;
    S32 Size;
    S32 Pos;
} T_READER;

/* An LBA1 body that ReadBody has been through: every count, offset and index below is good. */
typedef struct {
    S32 Animated;
    const U8 *Bounds;
    const U8 *Groups; /* NULL without groups: the points are one */
    const U8 *Points;
    const U8 *Normals;
    const U8 *Polys;
    const U8 *Lines;
    const U8 *Spheres;
    S32 NbGroups;
    S32 NbPoints;
    S32 NbNormals;
    S32 NbPolys;
    S32 NbPieces; /* of the polygons, once cut into triangles and quadrilaterals */
    S32 NbLines;
    S32 NbSpheres;
    S32 NbFaces; /* normals that light a whole polygon */
    U8 PointGroup[MAX_NB_POINTS];
    U8 NormalGroup[MAX_NORMALS];
    S16 PointNormal[MAX_NB_POINTS]; /* the normal its corners are lit by, or -1 */
    S16 FaceOf[MAX_NORMALS];        /* place in the list of the faces' normals, or -1 */
} T_LBA1_BODY;

/*--------------------------------------------------------------------------*/
/* The next n bytes, or NULL when they aren't there. */
static const U8 *Take(T_READER *r, S32 n) {
    const U8 *p = r->Data + r->Pos;

    if (n > r->Size - r->Pos)
        return NULL;
    r->Pos += n;
    return p;
}

/* A U16 count, or -1 when it isn't there. */
static S32 TakeCount(T_READER *r) {
    const U8 *p = Take(r, 2);

    return p ? ReadLE_U16(p) : -1;
}

/* A count and its records, or NULL when they aren't there or are more than max. */
static const U8 *TakeList(T_READER *r, S32 recSize, S32 max, S32 *count) {
    *count = TakeCount(r);
    if (*count < 0 || *count > max)
        return NULL;
    return Take(r, *count * recSize);
}

/* The point an offset in the list of points names, or -1. */
static S32 PointAt(const T_LBA1_BODY *b, const U8 *p) {
    const S32 off = ReadLE_U16(p);

    if (off % LBA1_POINT_SIZE != 0 || off / LBA1_POINT_SIZE >= b->NbPoints)
        return -1;
    return off / LBA1_POINT_SIZE;
}

/* A corner is a point, after its normal when the corners have one each. */
static S32 CornerSize(S32 material) {
    return material >= LBA1_MAT_GOURAUD ? 4 : 2;
}

/* The corners follow the polygon, and its normal when it has one of its own. */
static S32 CornersAt(S32 material) {
    return material >= LBA1_MAT_FLAT && material < LBA1_MAT_GOURAUD ? 2 : 0;
}

/* The pieces a polygon is cut into: quadrilaterals around its first corner, and a triangle for
   what is left over. */
static S32 PieceCount(S32 nbCorners) {
    return (nbCorners - 1) / 2;
}

/*--------------------------------------------------------------------------*/
static const char *ReadGroups(T_LBA1_BODY *b, T_READER *r, S32 *nbNormals) {
    S32 nbPoints = 0;
    S32 g, i;

    *nbNormals = 0;
    b->Groups = TakeList(r, LBA1_GROUP_SIZE, MAX_NB_GROUPES, &b->NbGroups);
    if (!b->Groups || b->NbGroups == 0)
        return "its groups are cut short, or more than the renderer holds";

    for (g = 0; g < b->NbGroups; g++) {
        const U8 *group = b->Groups + g * LBA1_GROUP_SIZE;
        const S32 points = ReadLE_U16(group + 2);
        const S32 normals = ReadLE_U16(group + 18);

        /* The groups share out the points in their order, and the normals. */
        if (ReadLE_U16(group) != nbPoints * LBA1_POINT_SIZE || points > b->NbPoints - nbPoints ||
            normals > MAX_NORMALS - *nbNormals)
            return "its groups don't share out its points";

        /* A group turns about a point of a group before it. */
        if (g > 0 && (ReadLE_U16(group + 4) % LBA1_POINT_SIZE != 0 ||
                      ReadLE_U16(group + 4) / LBA1_POINT_SIZE >= nbPoints ||
                      ReadLE_U16(group + 6) % LBA1_GROUP_SIZE != 0 ||
                      ReadLE_U16(group + 6) / LBA1_GROUP_SIZE >= g))
            return "a group hangs on one that isn't before it";

        for (i = 0; i < points; i++)
            b->PointGroup[nbPoints + i] = (U8)g;
        for (i = 0; i < normals; i++)
            b->NormalGroup[*nbNormals + i] = (U8)g;
        nbPoints += points;
        *nbNormals += normals;
    }
    return nbPoints == b->NbPoints ? NULL : "its groups don't share out its points";
}

/* Checks the polygons, and finds what each normal lights. */
static const char *ReadPolys(T_LBA1_BODY *b, T_READER *r) {
    S32 i, c;

    b->NbPolys = TakeCount(r);
    b->Polys = r->Data + r->Pos;
    for (i = 0; i < b->NbPolys; i++) {
        const U8 *poly = Take(r, LBA1_POLY_SIZE);
        const U8 *corners;
        S32 material, nbCorners;

        if (!poly)
            return "its polygons are cut short";
        material = poly[0];
        nbCorners = poly[1];
        if (material > LBA1_MAT_MAX || nbCorners < 3)
            return "a polygon is of no kind LBA1 has";
        b->NbPieces += PieceCount(nbCorners);
        if (b->NbPieces > MAX_NB_POLYS)
            return "it has more polygons than the renderer holds";

        corners = Take(r, CornersAt(material) + nbCorners * CornerSize(material));
        if (!corners)
            return "its polygons are cut short";
        if (CornersAt(material) != 0) {
            const S32 normal = ReadLE_U16(corners);

            if (normal >= b->NbNormals)
                return "a polygon has a normal that isn't there";
            b->FaceOf[normal] = 0; /* numbered below, once all are known */
            corners += CornersAt(material);
        }
        for (c = 0; c < nbCorners; c++) {
            const U8 *corner = corners + c * CornerSize(material);
            const S32 point = PointAt(b, corner + CornerSize(material) - 2);

            if (point < 0)
                return "a polygon has a point that isn't there";
            if (material >= LBA1_MAT_GOURAUD) {
                const S32 normal = ReadLE_U16(corner);

                if (normal >= b->NbNormals)
                    return "a polygon has a normal that isn't there";
                /* ObjectDisplay has one normal for a point, and turns it with the point's group.
                   No body of the retail game asks for more. */
                if (b->NormalGroup[normal] != b->PointGroup[point] ||
                    (b->PointNormal[point] >= 0 && b->PointNormal[point] != normal))
                    return "a point has two normals, or one of another group";
                b->PointNormal[point] = (S16)normal;
            }
        }
    }
    if (b->NbPolys < 0)
        return "its polygons are cut short";

    /* In the order of the normals, which is the order of the groups. */
    for (i = 0; i < b->NbNormals; i++) {
        if (b->FaceOf[i] >= 0)
            b->FaceOf[i] = (S16)b->NbFaces++;
    }
    return NULL;
}

/* Goes through the whole body and fills b, or says what is wrong with it. */
static const char *ReadBody(T_LBA1_BODY *b, const U8 *src, S32 srcSize) {
    T_READER r;
    const U8 *header;
    const char *why;
    S32 groupNormals = -1;
    S32 i;

    r.Data = src;
    r.Size = srcSize;
    r.Pos = 0;
    memset(b, 0, sizeof(*b));
    memset(b->PointNormal, 0xFF, sizeof(b->PointNormal));
    memset(b->FaceOf, 0xFF, sizeof(b->FaceOf));

    /* U16 info, six S16 of bounds, the size of a zone nothing reads, the zone. */
    header = Take(&r, LBA1_HEADER_SIZE);
    if (!header || !Take(&r, ReadLE_U16(header + 14)))
        return "its header is cut short";
    b->Animated = (ReadLE_U16(header) & LBA1_INFO_ANIM) != 0;
    b->Bounds = header + 2;

    b->Points = TakeList(&r, LBA1_POINT_SIZE, MAX_NB_POINTS, &b->NbPoints);
    if (!b->Points || b->NbPoints == 0)
        return "its points are cut short, or more than the renderer holds";

    b->NbGroups = 1;
    if (b->Animated) {
        why = ReadGroups(b, &r, &groupNormals);
        if (why)
            return why;
    }

    b->Normals = TakeList(&r, LBA1_NORMAL_SIZE, MAX_NORMALS, &b->NbNormals);
    if (!b->Normals)
        return "its normals are cut short, or more than the renderer holds";
    if (b->Animated && b->NbNormals != groupNormals)
        return "its groups don't share out its normals";
    for (i = 0; i < b->NbNormals; i++) {
        if (ReadLE_S16(b->Normals + i * LBA1_NORMAL_SIZE + 6) <= 0)
            return "a normal has no range";
    }

    why = ReadPolys(b, &r);
    if (why)
        return why;

    b->Lines = TakeList(&r, LBA1_LINE_SIZE, MAX_NB_POLYS, &b->NbLines);
    if (!b->Lines)
        return "its lines are cut short, or more than the renderer holds";
    for (i = 0; i < b->NbLines; i++) {
        const U8 *line = b->Lines + i * LBA1_LINE_SIZE;

        if (PointAt(b, line + 4) < 0 || PointAt(b, line + 6) < 0)
            return "a line has a point that isn't there";
    }

    b->Spheres = TakeList(&r, LBA1_SPHERE_SIZE, MAX_NB_POLYS, &b->NbSpheres);
    if (!b->Spheres)
        return "its spheres are cut short, or more than the renderer holds";
    for (i = 0; i < b->NbSpheres; i++) {
        if (PointAt(b, b->Spheres + i * LBA1_SPHERE_SIZE + 6) < 0)
            return "a sphere has a point that isn't there";
    }

    if (b->NbPieces + b->NbLines + b->NbSpheres > MAX_NB_POLYS)
        return "it has more polygons, lines and spheres than the renderer holds";
    return NULL;
}

/*--------------------------------------------------------------------------*/
/* Four U16 in the CPU's byte order: what groups, points, normals, lines and spheres are made of. */
static U8 *Put4(U8 *p, S32 a, S32 b, S32 c, S32 d) {
    U16 words[4];

    words[0] = (U16)a;
    words[1] = (U16)b;
    words[2] = (U16)c;
    words[3] = (U16)d;
    memcpy(p, words, sizeof(words));
    return p + sizeof(words);
}

static S16 ScaledForLight(S32 v, S32 range) {
    const S32 scaled = v * LIGHT_SCALE / range;

    return (S16)(scaled > 32767 ? 32767 : scaled < -32767 ? -32767
                                                          : scaled);
}

static U8 *PutNormal(U8 *p, const T_LBA1_BODY *b, S32 normal, S32 group) {
    const U8 *n = b->Normals + normal * LBA1_NORMAL_SIZE;
    const S32 range = ReadLE_S16(n + 6);

    return Put4(p, ScaledForLight(ReadLE_S16(n), range), ScaledForLight(ReadLE_S16(n + 2), range),
                ScaledForLight(ReadLE_S16(n + 4), range), group);
}

/* The polygons, cut into pieces, in the order they come in: a new run each time the type changes. */
static U8 *PutPolys(U8 *p, const T_LBA1_BODY *b) {
    const U8 *poly = b->Polys;
    U8 *run = NULL; /* the run's header: type, number of pieces, bytes to the next run */
    S32 runType = -1;
    S32 runCount = 0;
    S32 i, piece;

    for (i = 0; i < b->NbPolys; i++) {
        const S32 material = poly[0];
        const S32 nbCorners = poly[1];
        const S32 size = CornerSize(material);
        const U8 *corners = poly + LBA1_POLY_SIZE + CornersAt(material);
        const S32 light = CornersAt(material) != 0
                              ? b->NbPoints + b->FaceOf[ReadLE_U16(poly + LBA1_POLY_SIZE)]
                              : 0;

        for (piece = 0; piece < PieceCount(nbCorners); piece++) {
            const S32 second = 1 + piece * 2;
            const S32 quad = second + 2 < nbCorners;
            const S32 type = PolyTypes[material] | (quad ? QUAD_BIT : 0);
            S32 p1, p2, p3, p4;

            if (type != runType) {
                run = p;
                runType = type;
                runCount = 0;
                p += 8;
            }
            runCount++;
            p1 = PointAt(b, corners + size - 2);
            p2 = PointAt(b, corners + second * size + size - 2);
            p3 = PointAt(b, corners + (second + 1) * size + size - 2);
            p4 = quad ? PointAt(b, corners + (second + 2) * size + size - 2) : 0;
            p = Put4(p, p1, p2, p3, p4);
            {
                U16 words[2];

                words[0] = poly[2]; /* the first of its two colours */
                words[1] = (U16)light;
                memcpy(p, words, sizeof(words));
                p += sizeof(words);
            }
            {
                const U32 next = (U32)(p - run);

                Put4(run, runType, runCount, 0, 0);
                memcpy(run + 4, &next, sizeof(next));
            }
        }
        poly = corners + nbCorners * size;
    }
    return p;
}

/* Builds the LBA2 body of a body ReadBody accepts, and returns its size. */
static S32 WriteBody(const T_LBA1_BODY *b, U8 *dst) {
    T_BODY_HEADER *h = (T_BODY_HEADER *)dst;
    U8 *p = dst + sizeof(*h);
    S32 i, g;

    memset(h, 0, sizeof(*h));
    h->Info = 1 | MASK_OBJECT_SORT_HEIGHT | (b->Animated ? MASK_OBJECT_ANIMATED : 0);
    h->SizeHeader = (S16)sizeof(*h);
    h->XMin = ReadLE_S16(b->Bounds);
    h->XMax = ReadLE_S16(b->Bounds + 2);
    h->YMin = ReadLE_S16(b->Bounds + 4);
    h->YMax = ReadLE_S16(b->Bounds + 6);
    h->ZMin = ReadLE_S16(b->Bounds + 8);
    h->ZMax = ReadLE_S16(b->Bounds + 10);

    /* A group's angles are left behind: they are zero in every body, and LBA1 writes the pose of
       the moment there. The engine's pose comes with the object. */
    h->NbGroupes = b->NbGroups;
    h->OffGroupes = (S32)(p - dst);
    for (g = 0; g < b->NbGroups; g++) {
        const U8 *group = b->Groups ? b->Groups + g * LBA1_GROUP_SIZE : NULL;
        S32 nbFaces = 0;

        for (i = 0; i < b->NbNormals; i++) {
            if (b->NormalGroup[i] == g && b->FaceOf[i] >= 0)
                nbFaces++;
        }
        p = Put4(p, g > 0 ? ReadLE_U16(group + 6) / LBA1_GROUP_SIZE : 0,
                 g > 0 ? ReadLE_U16(group + 4) / LBA1_POINT_SIZE : 0,
                 group ? ReadLE_U16(group + 2) : b->NbPoints, nbFaces);
    }

    h->NbPoints = b->NbPoints;
    h->OffPoints = (S32)(p - dst);
    for (i = 0; i < b->NbPoints; i++) {
        const U8 *point = b->Points + i * LBA1_POINT_SIZE;

        p = Put4(p, ReadLE_S16(point), ReadLE_S16(point + 2), ReadLE_S16(point + 4), b->PointGroup[i]);
    }

    /* One for every point, a null one where no light falls on its corners. */
    h->NbNormales = b->NbPoints;
    h->OffNormales = (S32)(p - dst);
    for (i = 0; i < b->NbPoints; i++) {
        if (b->PointNormal[i] >= 0)
            p = PutNormal(p, b, b->PointNormal[i], b->PointGroup[i]);
        else
            p = Put4(p, 0, 0, 0, b->PointGroup[i]);
    }

    h->NbNormFaces = b->NbFaces;
    h->OffNormFaces = (S32)(p - dst);
    for (i = 0; i < b->NbNormals; i++) {
        if (b->FaceOf[i] >= 0)
            p = PutNormal(p, b, i, b->NormalGroup[i]);
    }

    h->NbPolys = b->NbPieces;
    h->OffPolys = (S32)(p - dst);
    p = PutPolys(p, b);

    /* A line's colour, and a sphere's, is the second byte: the first is a material. LBA1 has one
       kind of line and fills a sphere as it does a polygon. */
    h->NbLines = b->NbLines;
    h->OffLines = (S32)(p - dst);
    for (i = 0; i < b->NbLines; i++) {
        const U8 *line = b->Lines + i * LBA1_LINE_SIZE;

        p = Put4(p, 0, line[1], PointAt(b, line + 4), PointAt(b, line + 6));
    }

    h->NbSpheres = b->NbSpheres;
    h->OffSpheres = (S32)(p - dst);
    for (i = 0; i < b->NbSpheres; i++) {
        const U8 *sphere = b->Spheres + i * LBA1_SPHERE_SIZE;

        p = Put4(p, sphere[0] == LBA1_MAT_TRANS ? 1 : 0, sphere[1], PointAt(b, sphere + 6),
                 ReadLE_U16(sphere + 4));
    }

    h->NbTextures = 0;
    h->OffTextures = (S32)(p - dst);
    return h->OffTextures;
}

/*--------------------------------------------------------------------------*/
S32 Lba1_LoadBody(const U8 *src, S32 srcSize, U8 *dst, S32 dstMax, const char **why) {
    T_LBA1_BODY body;

    *why = dstMax < LBA1_BODY_MAX_SIZE ? "there is no room for it" : ReadBody(&body, src, srcSize);
    return *why ? 0 : WriteBody(&body, dst);
}
