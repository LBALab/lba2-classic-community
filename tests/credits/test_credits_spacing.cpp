/*
 * Host tests for credits_spacing (#422): the angle a walker of the end credits
 * comes in at, clear of the ones already on screen.
 *
 * See SOURCES/CREDITS_SPACING.{H,CPP}. CREDITS.CPP draws the angle and hands over
 * who is on screen; everything it decides from there is in this function.
 */
#include "CREDITS_SPACING.H"

#include <cmath>
#include <cstdio>
#include <vector>

static int g_failed = 0;

#define CHECK(cond, ...)                                                \
    do {                                                                \
        if (!(cond)) {                                                  \
            std::fprintf(stderr, "  FAIL %s:%d: ", __FILE__, __LINE__); \
            std::fprintf(stderr, __VA_ARGS__);                          \
            std::fprintf(stderr, "\n");                                 \
            g_failed = 1;                                               \
        }                                                               \
    } while (0)

typedef std::vector<T_CREDITS_OTHER> Others;

/* What the function keeps: 200 of the 4096 from a walker, 400 sideways from
   someone standing. */
static const S32 kWalkerGap = 200;
static const double kCrowdGap = 400;

static S32 Turn(S32 a, S32 b) {
    S32 d = ((a - b + 2048) & 4095) - 2048;
    return d < 0 ? -d : d;
}

static S32 OnArc(S32 off) { return (CREDITS_ARC_START + off) & 4095; }

static bool InHalfCircle(S32 angle) { return ((angle - CREDITS_ARC_START) & 4095) < CREDITS_ARC; }

/* 0 to n - 1, the same row of them on every platform. */
static S32 Draw(S32 n) {
    static U32 seed = 422;
    seed = seed * 1664525 + 1013904223;
    return (S32)((seed >> 16) % (U32)n);
}

/* How near the straight way in at `angle`, down to `stop`, comes to someone. */
static double WayDistance(S32 angle, S32 stop, const T_CREDITS_OTHER &o) {
    const double turn = Turn(angle, o.Angle) * 3.14159265358979 / 2048;
    const double along = o.Distance * std::cos(turn), aside = o.Distance * std::sin(turn);
    return along >= stop ? aside : std::sqrt(aside * aside + (stop - along) * (stop - along));
}

static S32 Ask(S32 angle, S32 stop, const Others &others) {
    return CreditsSpacing_Angle(angle, stop, others.empty() ? NULL : &others[0], (S32)others.size());
}

static T_CREDITS_OTHER Walker(S32 angle, S32 distance) {
    T_CREDITS_OTHER o = {angle, distance, 1};
    return o;
}

static T_CREDITS_OTHER Standing(S32 angle, S32 distance) {
    T_CREDITS_OTHER o = {angle, distance, 0};
    return o;
}

/* A way that is clear is the one drawn. */
static void ClearWayIsKept() {
    Others others;
    for (S32 off = 0; off < CREDITS_ARC; off++)
        CHECK(Ask(OnArc(off), 2000, others) == OnArc(off), "alone, %d moved", (int)off);
    others.push_back(Walker(OnArc(500), 5000));
    others.push_back(Standing(OnArc(1500), 2500));
    CHECK(Ask(OnArc(1000), 2000, others) == OnArc(1000), "a clear way moved");
}

/* Near a walker, it moves to the nearest clear way, all along the half circle, whose
   angles pass 4095 on the way. */
static void NearAWalkerItMovesAside() {
    for (S32 off = 0; off < CREDITS_ARC; off += 7) {
        Others others;
        others.push_back(Walker(OnArc(off), 5000));
        for (S32 by = -240; by <= 240; by += 5) {
            if (off + by < 0 || off + by >= CREDITS_ARC)
                continue;
            const S32 drawn = OnArc(off + by), got = Ask(drawn, 2000, others);
            CHECK(InHalfCircle(got), "walker at %d, drawn %d: %d is off the half circle", (int)off, (int)drawn, (int)got);
            CHECK(Turn(got, others[0].Angle) >= kWalkerGap, "walker at %d, drawn %d: %d is too near", (int)off,
                  (int)drawn, (int)got);
            /* No farther than the clear way needs, on the side that has room. */
            const S32 aside = by < 0 ? -by : by;
            const bool room = by < 0 ? off - kWalkerGap >= 16 : off + kWalkerGap < CREDITS_ARC - 16;
            if (aside < kWalkerGap && room)
                CHECK(Turn(got, drawn) < kWalkerGap - aside + 16, "walker at %d, drawn %d: %d is farther than it needs",
                      (int)off, (int)drawn, (int)got);
        }
    }
}

/* Someone standing is in the way only as far in as the walker goes. */
static void TheCrowdIsWalkedRound() {
    Others others;
    others.push_back(Standing(OnArc(1000), 3000));
    CHECK(Ask(OnArc(1000), 3500, others) == OnArc(1000), "someone standing farther in than the walker stops moved it");
    const S32 stops[] = {1500, 2500, 3000, 3200};
    for (size_t i = 0; i < sizeof stops / sizeof stops[0]; i++) {
        const S32 got = Ask(OnArc(1000), stops[i], others);
        CHECK(WayDistance(got, stops[i], others[0]) > kCrowdGap - 5, "a walker to %d passes %.0f from someone standing",
              (int)stops[i], WayDistance(got, stops[i], others[0]));
        CHECK(Turn(got, OnArc(1000)) < 120, "a walker to %d went %d round", (int)stops[i], (int)Turn(got, OnArc(1000)));
    }
}

/* No clear way: the one drawn, so the walker comes in all the same. */
static void WithNoClearWayTheDrawnOneStands() {
    Others others;
    for (S32 off = 0; off < CREDITS_ARC; off += 150)
        others.push_back(Walker(OnArc(off), 4000));
    for (S32 off = 0; off < CREDITS_ARC; off += 11)
        CHECK(Ask(OnArc(off), 2000, others) == OnArc(off), "no way is clear and %d moved", (int)off);
}

/* The credits as they run: 47 walkers, four at a time, the ring growing, over many
   draws. Two walkers never come in on one line, and most ways are the drawn ones: a
   crowd, not a clock face. */
static void AWholeRun() {
    int kept = 0, all = 0;

    for (int run = 0; run < 200; run++) {
        Others active, crowd;
        for (int n = 0; n < 47; n++) {
            if (active.size() == 4) {
                const S32 gone = Draw(4);
                active[gone].Active = 0;
                crowd.push_back(active[gone]);
                active.erase(active.begin() + gone);
            }
            const S32 drawn = OnArc(Draw(CREDITS_ARC));
            const S32 stop = 800 + n * 120 + Draw(1100) + 550;
            Others others = active;
            others.insert(others.end(), crowd.begin(), crowd.end());
            const S32 got = Ask(drawn, stop, others);
            kept += got == drawn;
            all++;
            for (size_t i = 0; i < active.size(); i++)
                CHECK(Turn(got, active[i].Angle) >= kWalkerGap, "run %d, walker %d: %d from another", run, n,
                      (int)Turn(got, active[i].Angle));
            active.push_back(Walker(got, stop));
        }
    }
    CHECK(kept * 5 > all * 2, "only %d of %d walkers come in as drawn", kept, all);
    std::printf("%d of %d walkers come in as drawn\n", kept, all);
}

int main() {
    ClearWayIsKept();
    NearAWalkerItMovesAside();
    TheCrowdIsWalkedRound();
    WithNoClearWayTheDrawnOneStands();
    AWholeRun();
    std::printf("%s\n", g_failed ? "FAILED" : "all passed");
    return g_failed;
}
