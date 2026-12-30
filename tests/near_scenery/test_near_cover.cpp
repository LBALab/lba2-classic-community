/* Host test for NEARSCENERY_COVER.H: what of the hero a polygon stands in front of. */

#include "NEARSCENERY_COVER.H"

#include <cstdio>

static int failures = 0;

static void Want(const char *what, S32 got, S32 want) {
    if (got == want)
        return;
    std::printf("FAIL %s: got %d, want %d\n", what, (int)got, (int)want);
    failures++;
}

static T_NEAR_HERO hero;

/* An upright panel facing the eye at one distance, as the hero's own size and
 * place seen from it: 100 is his whole width or height. */
static void Cover(U8 *covered, S32 from, S32 to, S32 z, bool away) {
    const S32 left = (from * 600 / 100 - 300) * z / 10000, right = (to * 600 / 100 - 300) * z / 10000;
    const S32 low = -1100 * z / 10000, high = 700 * z / 10000;
    const T_NEAR_PLACE p[4] = {{left, low, z}, {left, high, z}, {right, high, z}, {right, low, z}};
    const T_NEAR_PLACE q[4] = {p[3], p[2], p[1], p[0]};

    NearCover_Polygon(&hero, covered, away ? q : p, 4);
}

static S32 Panel(S32 from, S32 to, S32 z, bool away) {
    U8 covered[NEAR_COVER_SPOTS];

    memset(covered, 0, sizeof(covered));
    Cover(covered, from, to, z, away);
    return NearCover_Count(covered);
}

int main() {
    const T_NEAR_PLACE feet = {0, -1000, 10000}, head = {0, 600, 10000};
    bool away = false;

    NearCover_Hero(&hero, &feet, &head, 300, 1000);
    Want("he is in front of the eye", hero.Usable, 1);
    if (Panel(-10, 110, 2500, away) == 0)
        away = true; /* whichever way round faces the eye; the other must not count */

    Want("a panel in front of all of him", Panel(-10, 110, 2500, away), NEAR_COVER_SPOTS);
    Want("one that faces away", Panel(-10, 110, 2500, !away), 0);
    Want("half of him", Panel(-10, 50, 2500, away), NEAR_COVER_SPOTS / 2);
    Want("beside him", Panel(101, 200, 2500, away), 0);
    Want("behind him", Panel(-10, 110, 12000, away), 0);
    Want("nearer than what is drawn", Panel(-10, 110, 900, away), 0);

    { /* a wall that runs past the eye on the right, from behind it to beyond him */
        const T_NEAR_PLACE wall[4] = {{800, -2000, -4000}, {800, 2000, -4000}, {800, 2000, 20000}, {800, -2000, 20000}};
        Want("a wall past the eye misses him", NearCover_Misses(&hero, wall, 4), 1);
    }

    Want("hides from half of him", NearCover_Hides(18, 0), 1);
    Want("not from less", NearCover_Hides(17, 0), 0);
    Want("still hides", NearCover_Hides(6, 1), 1);
    Want("no longer hides", NearCover_Hides(5, 1), 0);

    { /* two that each leave more than half of him, and hide him together */
        U8 all[NEAR_COVER_SPOTS];
        const S32 left = Panel(-10, 40, 2500, away), right = Panel(60, 110, 2500, away);

        Want("neither hides him alone", NearCover_Hides(left, 0) + NearCover_Hides(right, 0), 0);
        memset(all, 0, sizeof(all));
        Cover(all, -10, 40, 2500, away);
        Cover(all, 60, 110, 2500, away);
        Want("together they do", NearCover_Hides(NearCover_Count(all), 0), 1);
        Want("each is one of them", NearCover_Shares(left, 0) + NearCover_Shares(right, 0), 2);
    }
    Want("one at his edge is not", NearCover_Shares(2, 0), 0);
    Want("until it no longer touches him", NearCover_Shares(1, 1) + NearCover_Shares(0, 1), 1);

    if (failures)
        return 1;
    std::printf("near cover: ok\n");
    return 0;
}
