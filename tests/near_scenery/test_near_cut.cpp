/* Host test for NEARCUT.CPP: a polygon that reaches nearer than the near clip,
 * cut and drawn.
 *
 * What can go wrong there shows as a crack between two walls, a polygon thrown
 * across the picture, or a crash, each for a few views in thousands. So the cases
 * are random polygons that reach past the cut, some behind the eye, and what is
 * tested is what must hold for every one: two polygons that share an edge put the
 * same corners on it, every corner fits the picture's 16 bits, and nothing nearer
 * than the cut is drawn. */

#include <3D/CAMERA.H>
#include <POLYGON/NEARCUT.H>
#include <POLYGON/TESTVUE.H>

#include <cstdio>
#include <set>
#include <utility>

static int failures = 0;

static void Check(bool ok, const char *what, int i) {
    if (ok)
        return;
    if (failures < 20)
        std::printf("FAIL %s (case %d)\n", what, i);
    failures++;
}

static U32 rng_state = 0x5EA5C2E1u;
static S32 Range(S32 lo, S32 hi) {
    rng_state = rng_state * 1103515245u + 12345u;
    return lo + (S32)((rng_state >> 8) % (U32)(hi - lo + 1));
}

typedef std::pair<int, int> Place;
typedef std::set<Place> Places;

static Places onEdge; /* where the pieces' corners with no light are */
static S32 pieces, far_, nearest;

/* Stands for Fill_Poly. A corner with no light is on the shared edge, whose two
 * ends have none and the other corners some. */
static S32 Take(S32, S32, S32 n, Struc_Point *points) {
    pieces++;
    for (S32 i = 0; i < n; i++) {
        const S32 x = points[i].Pt_XE - XCentre, y = points[i].Pt_YE - YCentre;

        if (points[i].Pt_Light == 0)
            onEdge.insert(std::make_pair((int)points[i].Pt_XE, (int)points[i].Pt_YE));
        if (x > 16100 || x < -16100 || y > 16100 || y < -16100)
            far_++;
        if (points[i].Pt_ZO < nearest)
            nearest = points[i].Pt_ZO;
    }
    return 1;
}

static T_CUT_CORNER Corner(S32 x, S32 y, S32 z, S32 light) {
    T_CUT_CORNER c = {x, y, z, x & 0xFFFF, y & 0xFFFF, light, 0, 0, 0};
    if (z >= NearClip) { /* the usual path places it, as Fill_Poly's callers do */
        const double px = (double)x * LFactorX / z, py = -(double)y * LFactorY / z;
        c.Placed = px > -16000 && px < 16000 && py > -16000 && py < 16000;
        c.XE = XCentre + (S32)px;
        c.YE = YCentre + (S32)py;
    }
    return c;
}

static T_CUT_CORNER Any(S32 light) {
    return Corner(Range(-9000, 9000), Range(-9000, 9000), Range(-6000, 12000), light);
}

static void Fill(const T_CUT_CORNER *c, S32 n) {
    onEdge.clear();
    pieces = 0;
    far_ = 0;
    nearest = 0xFFFF;
    NearCut_Fill(POLY_TEXTURE, 0, n, c, 0, Take);
}

/* The projection for a picture `scale` times 640x480. */
static void Picture(S32 scale) {
    LFactorX = LFactorY = 600 * scale;
    XCentre = 320 * scale;
    YCentre = 240 * scale;
}

int main() {
    int drawn = 0, shared = 0;

    NearClip = 3000;
    Fill_ZBuffer_Factor = 65536; /* the depth is the distance */

    for (int i = 0; i < 200000; i++) {
        /* A large picture is where a corner close to the eye lands past 16 bits */
        Picture((i & 1) ? 5 : 1);
        const T_CUT_CORNER a = Any(0), b = Any(0);
        const T_CUT_CORNER one[3] = {a, b, Any(9000)};
        const T_CUT_CORNER two[3] = {b, a, Any(9000)}; /* the same edge, the other way round */
        Places first;

        NearCut = 1000;
        Fill(one, 3);
        first = onEdge;
        Check(far_ == 0, "a corner past the picture's 16 bits", i);
        Check(nearest >= 1000, "drawn nearer than the cut", i);
        drawn += pieces > 0;

        /* The sides of the picture cut each polygon by what else it holds, far
         * outside the picture; there the corners may differ. */
        Fill(two, 3);
        if (first.empty() || onEdge.empty())
            continue;
        bool same = true;
        for (Places::iterator p = first.begin(); p != first.end(); ++p) {
            if (p->first >= 0 && p->first < 2 * XCentre && p->second >= 0 && p->second < 2 * YCentre && !onEdge.count(*p))
                same = false;
        }
        shared++;
        Check(same, "two polygons that share an edge put different corners on it", i);
    }
    Check(drawn > 50000 && shared > 20000, "the cases reach the cut", drawn);

    Picture(1);

    /* The facing test is the projected corners' own, where they have places. */
    for (int i = 0; i < 100000; i++) {
        const T_CUT_CORNER a = Corner(Range(-3000, 3000), Range(-3000, 3000), Range(3000, 9000), 0);
        const T_CUT_CORNER b = Corner(Range(-3000, 3000), Range(-3000, 3000), Range(3000, 9000), 0);
        const T_CUT_CORNER c = Corner(Range(-3000, 3000), Range(-3000, 3000), Range(3000, 9000), 0);
        Struc_Point p[3];
        const T_CUT_CORNER *from[3] = {&a, &b, &c};
        for (int k = 0; k < 3; k++) {
            p[k].Pt_XE = (S16)from[k]->XE;
            p[k].Pt_YE = (S16)from[k]->YE;
        }
        const S32 area = (p[1].Pt_XE - p[0].Pt_XE) * (p[2].Pt_YE - p[0].Pt_YE) -
                         (p[2].Pt_XE - p[0].Pt_XE) * (p[1].Pt_YE - p[0].Pt_YE);
        if (area > 3000 || area < -3000) /* a sliver may round either way */
            Check((NearCut_Faces(&a, &b, &c) != 0) == (TestVuePoly(p) != 0), "faces the eye", i);
    }

    { /* level with the eye and behind it: no corner may be divided by its depth */
        const T_CUT_CORNER c[4] = {Corner(-500, 0, 0, 0), Corner(500, 0, 0, 0), Corner(500, 0, 5000, 0), Corner(-500, 0, 5000, 0)};
        Fill(c, 4);
        Check(pieces > 1, "a floor from under the eye is drawn, in strips", 0);
        NearCut = 0;
        Fill(c, 4);
        Check(pieces == 0, "nothing is cut with the fix off", 0);
    }

    if (failures) {
        std::printf("%d failure(s)\n", failures);
        return 1;
    }
    std::printf("near cut: %d polygons drawn, %d shared edges\n", drawn, shared);
    return 0;
}
