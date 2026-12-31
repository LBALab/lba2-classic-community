/* Host test for the LBA1 body loader (SOURCES/LBA1BODY.CPP) and the profile that hands it out
 * (SOURCES/GAMEPROFILE.CPP).
 *
 * The bodies here are made up: no data of the game is needed, and none is in the repo. They have
 * every kind of polygon LBA1 fills, polygons of 3 to 8 corners, lines, spheres, and bones that hang
 * on one another. Three things are asked of the loader:
 *
 *   - what it builds holds what the LBA1 body held, laid out as ObjectDisplay reads it;
 *   - ObjectDisplay draws that where and in the colours LBA1's rules give;
 *   - a body cut short, or damaged anywhere, is refused, or is one ObjectDisplay can draw. Every
 *     source is a block of its exact size and what is built has a guard behind it, so a build with
 *     a sanitizer sees a read past the one, and the test itself a write past the other.
 */

#include "GAMEPROFILE.H"
#include "LBA1BODY.H"

#include <3D/CAMERA.H>
#include <3D/LIGHT.H>
#include <3D/LPROJ.H>
#include <3D/PROJ.H>
#include <POLYGON/POLY.H>
#include <SVGA/CLIP.H>
#include <SVGA/SCREEN.H>
#include <SVGA/SCREENXY.H>
#include <SVGA/VIDEO.H>

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

// CHECK survives Release/NDEBUG, unlike <cassert>'s assert.
#define CHECK(cond)                                                     \
    do {                                                                \
        if (!(cond)) {                                                  \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, \
                         __LINE__, #cond);                              \
            std::abort();                                               \
        }                                                               \
    } while (0)

namespace {

typedef std::vector<U8> Bytes;

const int WIDTH = 640, HEIGHT = 480;

/* ---- An LBA1 body, put together section by section ------------------------------------------- */

void PutU16(Bytes &b, int v) {
    b.push_back((U8)v);
    b.push_back((U8)(v >> 8));
}

struct Corner {
    int normal; /* only written for the materials whose corners have one */
    int point;
};

struct Lba1Body {
    int info;
    Bytes zone, points, groups, normals, polys, lines, spheres;
    int nbPoints, nbGroups, nbNormals, nbPolys, nbLines, nbSpheres;
    int groupPoint, groupNormals; /* of the group that is open: its first point, its normals */

    Lba1Body() : info(3), nbPoints(0), nbGroups(0), nbNormals(0), nbPolys(0), nbLines(0),
                 nbSpheres(0), groupPoint(0), groupNormals(0) {}

    int Coord(int point, int axis) const {
        return (S16)(points[point * 6 + axis * 2] | points[point * 6 + axis * 2 + 1] << 8);
    }

    int Point(int x, int y, int z) {
        PutU16(points, x);
        PutU16(points, y);
        PutU16(points, z);
        return nbPoints++;
    }

    int Normal(int x, int y, int z, int range) {
        PutU16(normals, x);
        PutU16(normals, y);
        PutU16(normals, z);
        PutU16(normals, range);
        groupNormals++;
        return nbNormals++;
    }

    /* Closes the group that holds the points and the normals added since the last one. */
    void Group(int parent, int turnsAbout) {
        PutU16(groups, groupPoint * 6);
        PutU16(groups, nbPoints - groupPoint);
        PutU16(groups, parent < 0 ? 0 : turnsAbout * 6);
        PutU16(groups, parent < 0 ? 0xFFFF : parent * 38);
        for (int i = 0; i < 5; i++)
            PutU16(groups, 0); /* the type of its pose, its three angles, and a U16 nothing reads */
        PutU16(groups, groupNormals);
        for (int i = 0; i < 9; i++)
            PutU16(groups, 0x5A5A); /* its matrix: LBA1 works it out over what is on disk */
        nbGroups++;
        groupPoint = nbPoints;
        groupNormals = 0;
    }

    void Poly(int material, int colour, const std::vector<Corner> &corners, int normal) {
        polys.push_back((U8)material);
        polys.push_back((U8)corners.size());
        polys.push_back((U8)colour);
        polys.push_back((U8)(colour + 9)); /* a second colour, for marbre */
        if (material == 7 || material == 8)
            PutU16(polys, normal);
        for (size_t i = 0; i < corners.size(); i++) {
            if (material >= 9)
                PutU16(polys, corners[i].normal);
            PutU16(polys, corners[i].point * 6);
        }
        nbPolys++;
    }

    void Line(int colour, int p1, int p2) {
        lines.push_back(7); /* a material, which LBA1 never looks at */
        lines.push_back((U8)colour);
        PutU16(lines, 0);
        PutU16(lines, p1 * 6);
        PutU16(lines, p2 * 6);
        nbLines++;
    }

    void Sphere(int material, int colour, int radius, int point) {
        spheres.push_back((U8)material);
        spheres.push_back((U8)colour);
        PutU16(spheres, 0);
        PutU16(spheres, radius);
        PutU16(spheres, point * 6);
        nbSpheres++;
    }

    Bytes Pack() const {
        static const int bounds[6] = {-400, 401, -2, 1200, -300, 301};
        Bytes b;
        PutU16(b, info);
        for (int i = 0; i < 6; i++)
            PutU16(b, bounds[i]);
        PutU16(b, (int)zone.size());
        b.insert(b.end(), zone.begin(), zone.end());
        List(b, nbPoints, points);
        if (info & 2)
            List(b, nbGroups, groups);
        List(b, nbNormals, normals);
        List(b, nbPolys, polys);
        List(b, nbLines, lines);
        List(b, nbSpheres, spheres);
        return b;
    }

    static void List(Bytes &b, int count, const Bytes &records) {
        PutU16(b, count);
        b.insert(b.end(), records.begin(), records.end());
    }
};

/* The corners of a level polygon around (x, y, z), in the order that shows it from above. */
std::vector<Corner> Ring(Lba1Body &b, int corners, int x, int y, int z, int radius) {
    std::vector<Corner> ring;
    for (int i = 0; i < corners; i++) {
        const double a = 6.283185307 * i / corners;
        const Corner c = {0, b.Point(x + (int)std::floor(radius * std::cos(a) + 0.5), y,
                                     z - (int)std::floor(radius * std::sin(a) + 0.5))};
        ring.push_back(c);
    }
    return ring;
}

/* Where polygon m of Everything stands, and how many corners it has. */
int PolyX(int m) { return (m % 4) * 500 - 750; }
int PolyZ(int m) { return (m / 4) * 500 - 500; }
int PolyCorners(int m) { return 3 + m % 6; }
int PolyColour(int m) { return (m + 1) * 16 + 2; }

/* A polygon of each of the eleven materials side by side, two lines and two spheres, on three
   bones: the first has no normals, the second those of whole polygons, the third those of corners.
   The points of a bone are stored from the point it turns about. */
Lba1Body Everything() {
    Lba1Body b;
    int boneX = 0, boneZ = 0;
    b.zone.assign(6, 0xEE);
    for (int m = 0; m <= 10; m++) {
        std::vector<Corner> ring = Ring(b, PolyCorners(m), PolyX(m) - boneX, 0, PolyZ(m) - boneZ, 200);
        int normal = 0;
        if (m == 7 || m == 8)
            normal = b.Normal(0, 1000, 0, 3524); /* 37 * 1000 / 3524: 10.5 */
        if (m >= 9) {
            for (size_t i = 0; i < ring.size(); i++)
                ring[i].normal = b.Normal(0, 500, 0, 1762);
        }
        b.Poly(m, PolyColour(m), ring, normal);
        if (m == 6)
            b.Group(-1, 0);
        if (m == 8)
            b.Group(0, 3);
        if (m == 10)
            b.Group(1, 44);
        if (m == 6 || m == 8) {
            boneX += b.Coord(m == 6 ? 3 : 44, 0);
            boneZ += b.Coord(m == 6 ? 3 : 44, 2);
        }
    }
    b.Line(0xC4, 0, 20);
    b.Line(0xC5, 57, 1);
    b.Sphere(0, 0xD6, 60, 2);
    b.Sphere(5, 0xD7, 61, 57);
    return b;
}

/* ---- The loader, with walls around it --------------------------------------------------------- */

const int GUARD = 64;

struct Built {
    std::vector<S32> room; /* S32, for its alignment */
    S32 size;
    const char *why;

    const T_BODY_HEADER *Header() const { return (const T_BODY_HEADER *)&room[0]; }
    const U8 *At(S32 off) const { return (const U8 *)&room[0] + off; }
    U16 Word(S32 off, int i) const {
        U16 v;
        std::memcpy(&v, At(off) + i * 2, 2);
        return v;
    }
};

void Load(Built &out, const Bytes &body) {
    /* Not from the vector: a block as long as the body, so that nothing readable follows it. */
    U8 *src = (U8 *)std::malloc(body.size() ? body.size() : 1);
    CHECK(src != NULL);
    if (!body.empty())
        std::memcpy(src, &body[0], body.size());
    out.room.assign((LBA1_BODY_MAX_SIZE + GUARD + 3) / 4, (S32)0xA5A5A5A5);
    out.why = "never set";
    out.size = Lba1_LoadBody(src, (S32)body.size(), (U8 *)&out.room[0], LBA1_BODY_MAX_SIZE, &out.why);
    CHECK(body.empty() || std::memcmp(src, &body[0], body.size()) == 0);
    std::free(src);

    CHECK((out.size == 0) == (out.why != NULL));
    CHECK(out.size >= 0 && out.size <= LBA1_BODY_MAX_SIZE);
    for (S32 i = out.size; i < (S32)out.room.size() * 4; i++)
        CHECK(out.At(0)[i] == 0xA5);
}

struct Piece {
    int type, colour, light;
    bool quad;
    int p[4];
};

/* Walks what was built as ObjectDisplay does. Whatever the source was, every section lies where the
   last one ends, every index names something, and no run is empty. */
std::vector<Piece> Walk(const Built &b) {
    const T_BODY_HEADER *h = b.Header();
    std::vector<Piece> pieces;
    int points = 0, faces = 0;

    CHECK(h->SizeHeader == (S16)sizeof(T_BODY_HEADER) && h->OffGroupes == (S32)sizeof(T_BODY_HEADER));
    CHECK(h->NbGroupes >= 1 && h->NbGroupes <= MAX_NB_GROUPES);
    CHECK(h->OffPoints == h->OffGroupes + h->NbGroupes * 8);
    CHECK(h->NbPoints >= 1 && h->NbPoints <= MAX_NB_POINTS);
    CHECK(h->OffNormales == h->OffPoints + h->NbPoints * 8 && h->NbNormales == h->NbPoints);
    CHECK(h->OffNormFaces == h->OffNormales + h->NbNormales * 8);
    CHECK(h->NbNormFaces >= 0 && h->NbNormFaces <= MAX_NB_POLYS);
    CHECK(h->OffPolys == h->OffNormFaces + h->NbNormFaces * 8);
    CHECK(h->OffSpheres == h->OffLines + h->NbLines * 8);
    CHECK(h->OffTextures == h->OffSpheres + h->NbSpheres * 8 && h->NbTextures == 0);
    CHECK(b.size == h->OffTextures);
    CHECK(h->NbPolys + h->NbLines + h->NbSpheres <= MAX_NB_POLYS);

    for (int g = 0; g < h->NbGroupes; g++) {
        const S32 at = h->OffGroupes + g * 8;
        CHECK(g == 0 || (b.Word(at, 0) < g && b.Word(at, 1) < points));
        for (int i = 0; i < b.Word(at, 2); i++, points++) {
            CHECK(points < h->NbPoints);
            CHECK(b.Word(h->OffPoints + points * 8, 3) == g);
            CHECK(b.Word(h->OffNormales + points * 8, 3) == g);
        }
        for (int i = 0; i < b.Word(at, 3); i++, faces++) {
            CHECK(faces < h->NbNormFaces);
            CHECK(b.Word(h->OffNormFaces + faces * 8, 3) == g);
        }
    }
    CHECK(points == h->NbPoints && faces == h->NbNormFaces);

    S32 at = h->OffPolys;
    while (at != h->OffLines) {
        const int type = b.Word(at, 0), count = b.Word(at, 1);
        const bool quad = (type & 0x8000) != 0;
        U32 next;
        CHECK(at + 8 < h->OffLines);
        CHECK(count > 0 && (type & 0x7FFF) <= POLY_DITHER);
        std::memcpy(&next, b.At(at + 4), 4);
        CHECK(next == (U32)(8 + count * 12));
        at += 8;
        for (int i = 0; i < count; i++, at += 12) {
            Piece p;
            CHECK(at + 12 <= h->OffLines);
            p.type = type & 0x7FFF;
            p.quad = quad;
            p.colour = b.Word(at, 4);
            p.light = b.Word(at, 5);
            for (int c = 0; c < 4; c++) {
                p.p[c] = b.Word(at, c);
                CHECK(p.p[c] < h->NbPoints);
            }
            CHECK(p.type != POLY_FLAT || (p.light >= h->NbNormales && p.light < h->NbNormales + h->NbNormFaces));
            pieces.push_back(p);
        }
    }
    CHECK((int)pieces.size() == h->NbPolys);
    for (int i = 0; i < h->NbLines; i++)
        CHECK(b.Word(h->OffLines + i * 8, 2) < h->NbPoints && b.Word(h->OffLines + i * 8, 3) < h->NbPoints);
    for (int i = 0; i < h->NbSpheres; i++)
        CHECK(b.Word(h->OffSpheres + i * 8, 0) <= 1 && b.Word(h->OffSpheres + i * 8, 2) < h->NbPoints);
    return pieces;
}

/* ---- The renderer ------------------------------------------------------------------------------ */

void InitView() {
    GameProfile_Select("lba1");
    CHECK(CreateScreenMemory(WIDTH, HEIGHT));
    ModeResX = WIDTH;
    ModeResY = HEIGHT;
    SetClipWindow(0, 0, WIDTH - 1, HEIGHT - 1);
    SetClip(0, 0, WIDTH - 1, HEIGHT - 1);
    SetIsoProjection(WIDTH / 2, HEIGHT / 2);
    SetPosCamera(0, 0, 0);
    SetAngleCamera(0, 0, 0);
    SetLightVector(GameProfile_Get()->AlphaLight, GameProfile_Get()->BetaLight, 0);
    GameProfile_Select("lba2");
}

bool Draw(const Built &b, int beta) {
    T_OBJ_3D obj;
    std::memset(&obj, 0, sizeof(obj));
    obj.Beta = beta;
    obj.Body.Ptr = (void *)b.At(0);
    std::memset(Log, 0, WIDTH * HEIGHT);
    return ObjectDisplay(&obj) != 0;
}

/* The pixel a point of the world is drawn at. */
int PixelAt(int x, int y, int z) {
    CHECK(LongProjectPoint(x, y, z));
    CHECK(Xp >= 0 && Xp < WIDTH && Yp >= 0 && Yp < HEIGHT);
    return ((const U8 *)Log)[Yp * WIDTH + Xp];
}

/* ---- What a body becomes ---------------------------------------------------------------------- */

S32 PointWord(const Built &b, int point, int axis) {
    return (S16)b.Word(b.Header()->OffPoints + point * 8, axis);
}

/* Twice the area of a level polygon, positive when it shows from above. */
S32 Area(const Built &b, const int *p, int corners) {
    S32 sum = 0;
    for (int i = 0; i < corners; i++) {
        const int q = p[(i + 1) % corners];
        sum += PointWord(b, p[i], 2) * PointWord(b, q, 0) - PointWord(b, p[i], 0) * PointWord(b, q, 2);
    }
    return sum;
}

void TestEverything() {
    static const int types[11] = {POLY_SOLID, POLY_SOLID, POLY_SOLID, POLY_SOLID, POLY_SOLID,
                                  POLY_TRANS, POLY_TRAME, POLY_FLAT, POLY_FLAT, POLY_GOURAUD,
                                  POLY_DITHER};
    const Lba1Body src = Everything();
    Built b;
    Load(b, src.Pack());
    CHECK(b.why == NULL);
    const std::vector<Piece> pieces = Walk(b);
    const T_BODY_HEADER *h = b.Header();

    CHECK((h->Info & MASK_OBJECT_ANIMATED) && (h->Info & MASK_OBJECT_SORT_HEIGHT));
    CHECK(h->XMin == -400 && h->XMax == 401 && h->YMin == -2);
    CHECK(h->YMax == 1200 && h->ZMin == -300 && h->ZMax == 301);

    /* The bones: which each hangs on, the point it turns about, its points, its faces' normals. */
    CHECK(h->NbGroupes == 3 && h->NbPoints == src.nbPoints);
    CHECK(b.Word(h->OffGroupes, 2) == 36 && b.Word(h->OffGroupes, 3) == 0);
    CHECK(b.Word(h->OffGroupes + 8, 0) == 0 && b.Word(h->OffGroupes + 8, 1) == 3);
    CHECK(b.Word(h->OffGroupes + 8, 2) == 9 && b.Word(h->OffGroupes + 8, 3) == 2);
    CHECK(b.Word(h->OffGroupes + 16, 0) == 1 && b.Word(h->OffGroupes + 16, 1) == 44);
    CHECK(b.Word(h->OffGroupes + 16, 2) == 13 && b.Word(h->OffGroupes + 16, 3) == 0);
    for (int i = 0; i < src.nbPoints; i++) {
        for (int axis = 0; axis < 3; axis++)
            CHECK(PointWord(b, i, axis) == src.Coord(i, axis));
    }

    /* Each polygon as pieces that cover it: the same area, every piece turned the same way. */
    size_t at = 0;
    int first = 0;
    for (int m = 0; m <= 10; m++) {
        const int corners = PolyCorners(m);
        std::vector<int> ring;
        S32 area = 0;
        for (int c = 0; c < corners; c++)
            ring.push_back(first + c);
        for (int left = corners - 2; left > 0; left -= 2, at++) {
            const Piece &p = pieces[at];
            const S32 pieceArea = Area(b, p.p, p.quad ? 4 : 3);
            CHECK(p.type == types[m] && p.colour == PolyColour(m) && p.quad == (left >= 2));
            CHECK(pieceArea > 0);
            area += pieceArea;
            if (m == 7 || m == 8)
                CHECK(p.light == h->NbNormales + m - 7);
        }
        CHECK(area == Area(b, &ring[0], corners));
        first += corners;
    }
    CHECK(at == pieces.size());

    /* A normal for a point that is lit, none for one that isn't. */
    CHECK(b.Word(h->OffNormales + 44 * 8, 1) == 0 && b.Word(h->OffNormales + 45 * 8, 1) != 0);

    CHECK(h->NbLines == 2 && h->NbSpheres == 2);
    CHECK(b.Word(h->OffLines, 0) == 0 && b.Word(h->OffLines, 1) == 0xC4);
    CHECK(b.Word(h->OffLines, 2) == 0 && b.Word(h->OffLines, 3) == 20);
    CHECK(b.Word(h->OffSpheres, 0) == 0 && b.Word(h->OffSpheres, 1) == 0xD6);
    CHECK(b.Word(h->OffSpheres, 2) == 2 && b.Word(h->OffSpheres, 3) == 60);
    CHECK(b.Word(h->OffSpheres + 8, 0) == 1 && b.Word(h->OffSpheres + 8, 3) == 61);
}

void TestDrawn() {
    Lba1Body src = Everything();
    src.nbLines = src.nbSpheres = 0; /* they cross the polygons */
    src.lines.clear();
    src.spheres.clear();
    Built b;
    Load(b, src.Pack());
    CHECK(b.why == NULL && Draw(b, 0));

    for (int m = 0; m <= 10; m++) {
        const int c = PixelAt(PolyX(m), 0, PolyZ(m)), base = PolyColour(m);
        if (m < 5)
            CHECK(c == base);
        else if (m == 5) /* over black: its row, no light of its own */
            CHECK(c == (base & 0xF0));
        else if (m == 6) /* every other pixel */
            CHECK(c == base || c == 0);
        else if (m < 9) /* 10.5 of light, and LBA1 drops the half */
            CHECK(c == base + 10);
        else /* the light between the corners is rounded, and dithered */
            CHECK(c == base + 10 || c == base + 11);
    }

    /* From below it isn't there: LBA1 hides a polygon's back too. A line and spheres are. The line
       is one pixel wide, and may be a row above or below: a row is 17 units high. */
    Lba1Body back;
    std::vector<Corner> ring = Ring(back, 4, 0, 0, 0, 200);
    std::vector<Corner> turned(ring.rbegin(), ring.rend());
    back.Poly(0, 0x33, turned, 0);
    back.Line(0xC4, back.Point(300, 0, 0), back.Point(700, 0, 0));
    back.Sphere(0, 0xD6, 60, back.Point(-500, 0, 0));
    back.Sphere(5, 0xE7, 60, back.Point(0, 0, -500));
    back.Group(-1, 0);
    Load(b, back.Pack());
    CHECK(b.why == NULL && Draw(b, 0));
    CHECK(PixelAt(0, 0, 0) == 0);
    CHECK(PixelAt(500, 0, 0) == 0xC4 || PixelAt(500, 17, 0) == 0xC4 || PixelAt(500, -17, 0) == 0xC4);
    CHECK(PixelAt(-500, 0, 0) == 0xD6);
    CHECK(PixelAt(0, 0, -500) == 0xE0);
}

/* Of two level polygons one over the other LBA1 draws the higher last, whichever comes first. */
void TestHeightSorts() {
    for (int lowFirst = 0; lowFirst < 2; lowFirst++) {
        Lba1Body src;
        std::vector<Corner> low = Ring(src, 4, 0, 0, 0, 300);
        std::vector<Corner> high = Ring(src, 4, 0, 60, 0, 300);
        src.Poly(0, lowFirst ? 0x21 : 0x42, lowFirst ? low : high, 0);
        src.Poly(0, lowFirst ? 0x42 : 0x21, lowFirst ? high : low, 0);
        src.Group(-1, 0);
        Built b;
        Load(b, src.Pack());
        CHECK(b.why == NULL && Draw(b, 0));
        CHECK(PixelAt(0, 60, 0) == 0x42);
    }
}

/* A body with no bones is one group. */
void TestStatic() {
    Lba1Body src;
    src.info = 1;
    std::vector<Corner> ring = Ring(src, 5, 0, 0, 0, 300);
    src.Poly(7, 0x20, ring, src.Normal(0, 1000, 0, 3524));
    Built b;
    Load(b, src.Pack());
    CHECK(b.why == NULL && Walk(b).size() == 2);
    CHECK(!(b.Header()->Info & MASK_OBJECT_ANIMATED));
    CHECK(b.Header()->NbGroupes == 1 && b.Header()->NbNormFaces == 1);
    CHECK(Draw(b, 0) && PixelAt(0, 0, 0) == 0x2A);
}

/* ---- What is refused -------------------------------------------------------------------------- */

void Refused(const Lba1Body &body, const char *word) {
    Built b;
    Load(b, body.Pack());
    if (b.why == NULL || std::strstr(b.why, word) == NULL) {
        std::fprintf(stderr, "wanted a refusal with '%s', got '%s'\n", word, b.why ? b.why : "a body");
        std::abort();
    }
}

void Set16(Bytes &b, size_t at, int v) {
    b[at] = (U8)v;
    b[at + 1] = (U8)(v >> 8);
}

/* A level square whose corners are lit, on one bone. */
Lba1Body Square(int material) {
    Lba1Body b;
    std::vector<Corner> ring = Ring(b, 4, 0, 0, 0, 100);
    for (int i = 0; i < 4; i++)
        ring[i].normal = b.Normal(0, 500, 0, 1762);
    b.Poly(material, 0x20, ring, 0);
    b.Group(-1, 0);
    return b;
}

void TestRefused() {
    Lba1Body b = Square(9);
    Built built;
    Load(built, b.Pack());
    CHECK(built.why == NULL);

    b.polys[0] = 11;
    Refused(b, "no kind");
    b = Square(9);
    b.polys[1] = 2;
    Refused(b, "no kind");
    b = Square(9);
    Set16(b.polys, 6, 4 * 6);
    Refused(b, "point that isn't there");
    Set16(b.polys, 6, 7);
    Refused(b, "point that isn't there");
    b = Square(9);
    Set16(b.polys, 4, 4);
    Refused(b, "normal that isn't there");
    b = Square(7);
    Set16(b.polys, 4, 4);
    Refused(b, "normal that isn't there");
    b = Square(9);
    Set16(b.normals, 6, 0);
    Refused(b, "no range");
    b = Square(9);
    b.Line(1, 0, 4);
    Refused(b, "a line");
    b = Square(9);
    b.Sphere(0, 1, 10, 4);
    Refused(b, "a sphere");

    /* The renderer lights a point once: a corner that shares its point and not its normal. */
    b = Square(9);
    std::vector<Corner> again(3);
    for (int i = 0; i < 3; i++)
        again[i].point = i, again[i].normal = i;
    b.Poly(9, 0x30, again, 0);
    Load(built, b.Pack());
    CHECK(built.why == NULL);
    b = Square(9);
    again[2].normal = 3;
    b.Poly(9, 0x30, again, 0);
    Refused(b, "two normals");

    /* Bones: in order, one hanging on another before it, and all points and normals shared out. */
    b = Everything();
    Set16(b.groups, 38 + 6, 38);
    Refused(b, "isn't before it");
    b = Everything();
    Set16(b.groups, 38 + 4, 36 * 6);
    Refused(b, "isn't before it");
    b = Everything();
    Set16(b.groups, 38, 0);
    Refused(b, "share out its points");
    b = Everything();
    Set16(b.groups, 76 + 2, 12);
    Refused(b, "share out its points");
    b = Everything();
    Set16(b.groups, 76 + 18, 12);
    Refused(b, "share out its normals");
    b = Everything();
    b.nbGroups = 0;
    b.groups.clear();
    Refused(b, "groups");
    b = Square(9);
    b.points.clear();
    b.nbPoints = 0;
    Refused(b, "points");

    Bytes whole = Everything().Pack();
    U8 small[LBA1_BODY_MAX_SIZE];
    const char *why = NULL;
    CHECK(Lba1_LoadBody(&whole[0], (S32)whole.size(), small, LBA1_BODY_MAX_SIZE - 1, &why) == 0 && why);
}

/* A body as full as the renderer takes, laid out so that it needs the most room: every polygon is
   of another type than the one before it, and has a normal of its own. */
Lba1Body Full(int points, int groups, int polys) {
    Lba1Body b;
    for (int i = 0; i < points; i++) {
        b.Point(i % 30 * 20 - 300, i / 30 * 10, i % 7 * 20);
        if (i < groups - 1) {
            if (i == 0) {
                for (int n = 0; n < polys; n++)
                    b.Normal(0, 1000, n, 3524);
            }
            b.Group(i - 1, i - 1);
        }
    }
    b.Group(groups > 1 ? 0 : -1, 0);
    for (int i = 0; i < polys; i++) {
        std::vector<Corner> corners(3 + i % 2);
        for (size_t c = 0; c < corners.size(); c++)
            corners[c].point = (i + (int)c * 31) % points;
        b.Poly(7, i, corners, i);
    }
    return b;
}

void TestLimits() {
    Built b;
    Load(b, Full(MAX_NB_POINTS, MAX_NB_GROUPES, MAX_NB_POLYS).Pack());
    CHECK(b.why == NULL && b.size == LBA1_BODY_MAX_SIZE);
    CHECK(Walk(b).size() == MAX_NB_POLYS);
    CHECK(Draw(b, 0));

    Refused(Full(MAX_NB_POINTS + 1, MAX_NB_GROUPES, 10), "points");
    Refused(Full(MAX_NB_POINTS, MAX_NB_GROUPES + 1, 10), "groups");
    Refused(Full(MAX_NB_POINTS, MAX_NB_GROUPES, MAX_NB_POLYS + 1), "polygons");
    /* Lines and spheres are drawn off the same list. */
    Lba1Body more = Full(MAX_NB_POINTS, MAX_NB_GROUPES, MAX_NB_POLYS - 1);
    more.Line(1, 0, 1);
    Load(b, more.Pack());
    CHECK(b.why == NULL);
    more.Sphere(0, 1, 10, 0);
    Refused(more, "lines and spheres");
    /* It is the pieces that count: a polygon of 255 corners is 127 of them. */
    Lba1Body wide;
    std::vector<Corner> ring = Ring(wide, 255, 0, 0, 0, 900);
    wide.Group(-1, 0);
    for (int i = 0; i < 4; i++)
        wide.Poly(0, 0x31, ring, 0);
    Load(b, wide.Pack());
    CHECK(b.why == NULL && Walk(b).size() == 508 && Draw(b, 0));
    wide.Poly(0, 0x31, ring, 0);
    Refused(wide, "more polygons");
}

/* ---- Damage ----------------------------------------------------------------------------------- */

int s_refused, s_drawn;

/* Refused, or built whole and drawn. */
void Survives(const Bytes &body, int beta) {
    Built b;
    Load(b, body);
    if (b.why != NULL) {
        s_refused++;
        return;
    }
    Walk(b);
    Draw(b, beta);
    s_drawn++;
}

U32 Random() {
    static U32 state = 842;
    state = state * 1103515245u + 12345u;
    return state >> 16;
}

void TestDamage() {
    const Bytes whole = Everything().Pack();
    Built b;

    /* Cut short anywhere: refused, also with the rest of it still behind the end it is given. The
       two bytes the game's own bodies end in are left alone. */
    for (size_t size = 0; size < whole.size(); size++) {
        Load(b, Bytes(whole.begin(), whole.begin() + size));
        CHECK(b.why != NULL);
        CHECK(Lba1_LoadBody(&whole[0], (S32)size, (U8 *)&b.room[0], LBA1_BODY_MAX_SIZE, &b.why) == 0);
    }
    Bytes padded = whole;
    padded.push_back(0);
    padded.push_back(0);
    Load(b, padded);
    CHECK(b.why == NULL);

    static const int values[] = {0x00, 0xFF, 0x7F, 0x80, 0x01};
    for (size_t at = 0; at < whole.size(); at++) {
        for (size_t v = 0; v < sizeof(values) / sizeof(values[0]); v++) {
            Bytes hurt = whole;
            hurt[at] = (U8)values[v];
            Survives(hurt, (int)(at * 64 + v) & 4095);
        }
    }
    for (int run = 0; run < 4000; run++) {
        Bytes hurt = whole;
        for (U32 n = 1 + Random() % 6; n > 0; n--)
            hurt[Random() % hurt.size()] = (U8)Random();
        Survives(hurt, (int)Random() & 4095);
    }
    /* Both have to happen a lot, or this asks nothing. */
    CHECK(s_refused > 1000 && s_drawn > 1000);
    std::printf("damaged bodies: %d refused, %d drawn\n", s_refused, s_drawn);
}

/* ---- The profile ------------------------------------------------------------------------------- */

void TestProfile() {
    const T_GAME_PROFILE *p = GameProfile_Get();
    CHECK(p->Id == GAME_LBA2 && !std::strcmp(p->Name, "lba2"));
    CHECK(p->LoadBody == NULL && p->ResMarker == NULL && p->BodyHqr == NULL && p->PaletteHqr == NULL);

    CHECK(!GameProfile_Select("lba3") && !GameProfile_Select("") && !GameProfile_Select("LBA1"));
    CHECK(GameProfile_Get()->Id == GAME_LBA2);
    CHECK(GameProfile_Select("lba1"));
    p = GameProfile_Get();
    CHECK(p->Id == GAME_LBA1 && !std::strcmp(p->Name, "lba1"));
    CHECK(p->LoadBody == Lba1_LoadBody && p->BodyMaxSize == LBA1_BODY_MAX_SIZE);
    CHECK(p->ResMarker && p->BodyHqr && p->PaletteHqr);
    CHECK(!GameProfile_Select("lba3"));
    CHECK(GameProfile_Get()->Id == GAME_LBA1);

    /* The light LBA1 gives a body: (0, 0, 59) turned by its own 896 and 950. */
    SetLightVector(p->AlphaLight, p->BetaLight, 0);
    CHECK(std::abs(CameraXLight * 59 / LIB_NORMAL_UNIT + 26) <= 1);
    CHECK(std::abs(CameraYLight * 59 / LIB_NORMAL_UNIT - 37) <= 1);
    CHECK(std::abs(CameraZLight * 59 / LIB_NORMAL_UNIT - 37) <= 1);
    CHECK(GameProfile_Select("lba2"));
}

} // namespace

int main() {
    InitView();
    TestProfile();
    InitView();
    TestEverything();
    TestDrawn();
    TestHeightSorts();
    TestStatic();
    TestRefused();
    TestLimits();
    TestDamage();
    std::printf("test_lba1_body: PASS\n");
    return 0;
}
