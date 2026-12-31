/* Host test for the achievements' rules (SOURCES/ACHIEVE_RULES.H): what the game's state has
 * to show for each, that each is earned once, that a cheat earns none, and the store file's
 * text, whole and damaged. Plain data, so nothing here boots the engine. */
#include "ACHIEVE_RULES.H"
#include "test_harness.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* A game just started: every variable 0, in a scene no rule names. */
static S16 s_game[256];
static U8 s_cube[80];
static T_ACH_LOOK s_look;

static void NewGame(void) {
    memset(s_game, 0, sizeof s_game);
    memset(s_cube, 0, sizeof s_cube);
    memset(&s_look, 0, sizeof s_look);
    s_look.VarGame = s_game;
    s_look.VarCube = s_cube;
    s_look.Cube = 1;
    s_look.HeroTrack = -1;
    s_look.Actor6Life = s_look.Actor9Life = 99;
}

static S32 HoldsNow(S32 ach) { return Achieve_Holds(ach, &s_look) ? 1 : 0; }

/* The achievements a new game with one variable set shows, a bit each. */
static U32 WithVar(S32 var, S16 value) {
    U32 got = 0;
    S32 i;

    NewGame();
    s_game[var] = value;
    for (i = 0; i < ACH_COUNT; i++)
        got |= (U32)HoldsNow(i) << i;
    return got;
}

#define BIT(ach) ((U32)1 << (ach))

static void test_a_new_game_shows_none(void) {
    ASSERT_EQ_INT(0, (int)WithVar(0, 0));
}

static void test_the_variables(void) {
    ASSERT_EQ_INT(0, (int)WithVar(253, 1));
    ASSERT_EQ_INT((int)BIT(ACH_RAINMAN), (int)WithVar(253, 2));
    ASSERT_EQ_INT((int)BIT(ACH_RAINMAN), (int)WithVar(253, 4));
    ASSERT_EQ_INT((int)(BIT(ACH_RAINMAN) | BIT(ACH_MOONLANDER)), (int)WithVar(253, 5));
    ASSERT_EQ_INT((int)(BIT(ACH_RAINMAN) | BIT(ACH_MOONLANDER)), (int)WithVar(253, 8));
    ASSERT_EQ_INT((int)(BIT(ACH_RAINMAN) | BIT(ACH_MOONLANDER) | BIT(ACH_ISLAND_CX)), (int)WithVar(253, 9));
    ASSERT_EQ_INT((int)BIT(ACH_DINO_BUDDY), (int)WithVar(42, 1));
    ASSERT_EQ_INT((int)BIT(ACH_ITS_MAGIC), (int)WithVar(81, 1));
    ASSERT_EQ_INT((int)BIT(ACH_ITS_MAGIC), (int)WithVar(81, 2)); /* later in the story */
    ASSERT_EQ_INT(0, (int)WithVar(161, 1));                      /* Joe met, still in his clam */
    ASSERT_EQ_INT((int)BIT(ACH_FREE_JOE), (int)WithVar(161, 2));
    ASSERT_EQ_INT((int)BIT(ACH_BALL_OF_SENDELL), (int)WithVar(3, 1));
    ASSERT_EQ_INT((int)BIT(ACH_SUPER_UPGRADE), (int)WithVar(117, 1));
    ASSERT_EQ_INT((int)BIT(ACH_PROTECTION), (int)WithVar(39, 1));
    ASSERT_EQ_INT((int)BIT(ACH_FERRYMAN_SONG), (int)WithVar(18, 1));
    ASSERT_EQ_INT((int)BIT(ACH_GAZOGEM_SECRETS), (int)WithVar(120, 1));
    ASSERT_EQ_INT((int)BIT(ACH_TRUTH_SEEKER), (int)WithVar(157, 1));
    ASSERT_EQ_INT((int)BIT(ACH_TRUTH_SEEKER), (int)WithVar(157, 2));
    ASSERT_EQ_INT((int)BIT(ACH_GOT_YOUR_BACK), (int)WithVar(118, 1));
}

/* A scene alone is enough for the two Gazogem rooms and Island CX, and for nothing else. */
static void test_the_scenes(void) {
    S32 cube, i;

    for (cube = 0; cube < 193; cube++) {
        NewGame();
        s_look.Cube = cube;
        for (i = 0; i < ACH_COUNT; i++) {
            const S32 want = (i == ACH_GAZOGEM_SECRETS && (cube == 145 || cube == 146)) ||
                             (i == ACH_ISLAND_CX && cube >= 177 && cube <= 182);
            ASSERT_EQ_INT(want, HoldsNow(i));
        }
    }
}

/* What leaves nothing behind shows in its own scene alone. */
static void test_the_moments(void) {
    NewGame();
    s_cube[1] = 1; /* he sits in the crane's cabin */
    ASSERT_EQ_INT(0, HoldsNow(ACH_CRANE_DRIVER));
    s_look.Cube = 100;
    ASSERT_EQ_INT(1, HoldsNow(ACH_CRANE_DRIVER));

    NewGame();
    s_cube[2] = 1; /* the frog's kiss */
    ASSERT_EQ_INT(0, HoldsNow(ACH_PRINCE_CHARMING));
    s_look.Cube = 96;
    ASSERT_EQ_INT(1, HoldsNow(ACH_PRINCE_CHARMING));
    s_cube[2] = 2; /* it is over */
    ASSERT_EQ_INT(0, HoldsNow(ACH_PRINCE_CHARMING));

    NewGame();
    s_look.HeroTrack = 41;
    ASSERT_EQ_INT(0, HoldsNow(ACH_DOGS_OUT));
    s_look.Cube = 90;
    ASSERT_EQ_INT(1, HoldsNow(ACH_DOGS_OUT));
    s_look.HeroTrack = 40; /* in the air */
    ASSERT_EQ_INT(0, HoldsNow(ACH_DOGS_OUT));

    NewGame();
    s_look.Actor4Paid = TRUE;
    ASSERT_EQ_INT(0, HoldsNow(ACH_ON_TRACK));
    s_look.Cube = 57;
    ASSERT_EQ_INT(1, HoldsNow(ACH_ON_TRACK));

    NewGame();
    s_look.Kashes = 499;
    ASSERT_EQ_INT(0, HoldsNow(ACH_KASH_COW));
    s_look.Kashes = 500;
    ASSERT_EQ_INT(1, HoldsNow(ACH_KASH_COW));
}

/* Stanley is in one of the palace's two scenes, by the visit; in the other he is removed as
   the scene starts, which beats nobody. */
static void test_stanley_opar(void) {
    S32 visit, cube;

    for (visit = 0; visit <= 4; visit++) {
        for (cube = 158; cube <= 159; cube++) {
            NewGame();
            s_game[148] = (S16)visit;
            s_look.Cube = cube;
            ASSERT_EQ_INT(0, HoldsNow(ACH_TIME_COMMANDO));
            s_look.Actor6Life = cube == 158 ? 0 : 99;
            s_look.Actor9Life = cube == 159 ? 0 : 99;
            ASSERT_EQ_INT((cube == 158) == (visit > 2), HoldsNow(ACH_TIME_COMMANDO));
        }
    }
}

static U32 Step(T_ACH_PROGRESS *p, S32 cheated, S32 want_changed) {
    S32 changed = FALSE;
    const U32 earned = Achieve_Step(p, &s_look, cheated, &changed);

    ASSERT_EQ_INT(want_changed, changed ? 1 : 0);
    return earned;
}

static void test_earned_once(void) {
    T_ACH_PROGRESS p;

    memset(&p, 0, sizeof p);
    NewGame();
    ASSERT_EQ_INT(0, (int)Step(&p, 0, 0));
    s_game[161] = 2;
    ASSERT_EQ_INT((int)BIT(ACH_FREE_JOE), (int)Step(&p, 0, 1));
    ASSERT_EQ_INT(0, (int)Step(&p, 0, 0));
    NewGame(); /* a load, a death or a new game takes the state back */
    ASSERT_EQ_INT(0, (int)Step(&p, 0, 0));
    ASSERT_EQ_INT(ACH_DONE, p.Ach[ACH_FREE_JOE]);
    s_game[161] = 2;
    ASSERT_EQ_INT(0, (int)Step(&p, 0, 0));
}

/* An older save shows what it has at the first look, all of it. */
static void test_an_older_save(void) {
    T_ACH_PROGRESS p;

    memset(&p, 0, sizeof p);
    NewGame();
    s_game[253] = 4;
    s_game[42] = s_game[81] = s_game[39] = 1;
    ASSERT_EQ_INT((int)(BIT(ACH_RAINMAN) | BIT(ACH_DINO_BUDDY) | BIT(ACH_ITS_MAGIC) | BIT(ACH_PROTECTION)),
                  (int)Step(&p, 0, 1));
}

/* What starts to hold under a cheat isn't earned, then or when the cheat is over; once it has
   been gone, playing earns it. What was earned before the cheat stays. */
static void test_a_cheat_earns_nothing(void) {
    T_ACH_PROGRESS p;

    memset(&p, 0, sizeof p);
    NewGame();
    s_game[253] = 2;
    ASSERT_EQ_INT((int)BIT(ACH_RAINMAN), (int)Step(&p, 0, 1));
    s_game[253] = 5;
    ASSERT_EQ_INT(0, (int)Step(&p, 1, 1));
    ASSERT_EQ_INT(ACH_DONE, p.Ach[ACH_RAINMAN]);
    ASSERT_EQ_INT(ACH_CHEATED, p.Ach[ACH_MOONLANDER]);
    ASSERT_EQ_INT(0, (int)Step(&p, 0, 0)); /* saved and loaded: the cheat is over, what it did holds */
    s_game[253] = 4;                       /* a game that never had it */
    ASSERT_EQ_INT(0, (int)Step(&p, 0, 1));
    s_game[253] = 5;
    ASSERT_EQ_INT((int)BIT(ACH_MOONLANDER), (int)Step(&p, 0, 1));
}

/* The inventory never holds everything at once: an item used up counts as held. */
static void test_op_takes_every_item(void) {
    T_ACH_PROGRESS p;
    S32 i, of = 0;

    memset(&p, 0, sizeof p);
    NewGame();
    for (i = 0; i < ACH_ITEMS; i++) {
        U32 earned;

        NewGame();
        s_game[i] = 1;
        if (i == ACH_ITEM_MONEY) { /* no item: money alone changes nothing */
            ASSERT_EQ_INT(0, (int)Step(&p, 0, 0));
            continue;
        }
        earned = Step(&p, 0, 1);
        ASSERT_EQ_INT(i == ACH_ITEMS - 1, (earned & BIT(ACH_OP)) != 0);
    }
    ASSERT_EQ_INT(ACH_ITEMS - 1, Achieve_ItemsHeld(&p, &of));
    ASSERT_EQ_INT(ACH_ITEMS - 1, of);

    /* the inventory cheat sets every slot: none counts */
    memset(&p, 0, sizeof p);
    NewGame();
    for (i = 0; i < ACH_ITEMS; i++)
        s_game[i] = 1;
    ASSERT_EQ_INT(0, (int)Step(&p, 1, 1));
    ASSERT_EQ_INT(0, Achieve_ItemsHeld(&p, &of));
    ASSERT_EQ_INT(0, (int)Step(&p, 0, 0));
}

/* The attract reel's scenes set the story's variables too. */
static void test_the_attract_reel_earns_nothing(void) {
    T_ACH_PROGRESS p;

    memset(&p, 0, sizeof p);
    NewGame();
    s_game[118] = s_game[3] = 1;
    s_look.Cube = 193;
    ASSERT_EQ_INT(0, (int)Step(&p, 0, 0));
    s_look.Cube = -1; /* no scene loaded */
    ASSERT_EQ_INT(0, (int)Step(&p, 0, 0));
    s_look.Cube = 192;
    ASSERT_TRUE(Step(&p, 0, 1) != 0);
}

static void test_the_ids(void) {
    S32 i;

    for (i = 0; i < ACH_COUNT; i++) {
        ASSERT_TRUE(Achieve_Defs[i].id != NULL && strlen(Achieve_Defs[i].id) < 32);
        ASSERT_TRUE(Achieve_Defs[i].what != NULL);
        ASSERT_EQ_INT(i, Achieve_Find(Achieve_Defs[i].id)); /* each its own */
    }
    ASSERT_EQ_INT(-1, Achieve_Find("nothing"));
}

/* Some of everything: a third not yet, a third done, a third cheated. */
static void Mixed(T_ACH_PROGRESS *p) {
    S32 i;

    memset(p, 0, sizeof *p);
    for (i = 0; i < ACH_COUNT; i++)
        p->Ach[i] = (U8)(i % 3);
    for (i = 0; i < ACH_ITEMS; i++)
        p->Item[i] = i == ACH_ITEM_MONEY ? ACH_NOT_YET : (U8)(i % 3);
}

static void test_the_file_comes_back(void) {
    T_ACH_PROGRESS p, back;
    char text[ACH_STORE_MAX], crlf[2 * ACH_STORE_MAX];
    S32 i, n, size;

    memset(&p, 0, sizeof p);
    size = Achieve_WriteText(&p, text, sizeof text);
    memset(&back, 0xFF, sizeof back);
    ASSERT_EQ_INT(0, Achieve_ReadText(&back, text, size));
    ASSERT_TRUE(!memcmp(&p, &back, sizeof p));

    Mixed(&p);
    size = Achieve_WriteText(&p, text, sizeof text);
    ASSERT_TRUE(size > 0 && size < ACH_STORE_MAX);
    ASSERT_EQ_INT(0, Achieve_ReadText(&back, text, size));
    ASSERT_TRUE(!memcmp(&p, &back, sizeof p));

    /* the longest there is, and one an editor saved with other line ends */
    memset(&p, ACH_CHEATED, sizeof p);
    p.Item[ACH_ITEM_MONEY] = ACH_NOT_YET;
    size = Achieve_WriteText(&p, text, sizeof text);
    for (i = n = 0; i < size; i++) {
        if (text[i] == '\n')
            crlf[n++] = '\r';
        crlf[n++] = text[i];
    }
    ASSERT_EQ_INT(0, Achieve_ReadText(&back, crlf, n));
    ASSERT_TRUE(!memcmp(&p, &back, sizeof p));
}

static S32 BadLines(const char *lines) {
    T_ACH_PROGRESS p;
    char text[256];

    snprintf(text, sizeof text, "achievements 1\n%s", lines);
    return Achieve_ReadText(&p, text, (S32)strlen(text));
}

static void test_a_file_that_is_not_ours(void) {
    T_ACH_PROGRESS p, none;
    char text[3000];

    memset(&none, 0, sizeof none);
    memset(&p, 0xFF, sizeof p);
    ASSERT_EQ_INT(-1, Achieve_ReadText(&p, "", 0));
    ASSERT_TRUE(!memcmp(&p, &none, sizeof p));
    ASSERT_EQ_INT(-1, Achieve_ReadText(&p, "done op\n", 8));
    ASSERT_TRUE(!memcmp(&p, &none, sizeof p));
    ASSERT_EQ_INT(-1, Achieve_ReadText(&p, "achievements 2\ndone op\n", 23));
    ASSERT_TRUE(!memcmp(&p, &none, sizeof p));

    ASSERT_EQ_INT(0, BadLines("done op\n\ndone item 39"));
    ASSERT_EQ_INT(1, BadLines("done"));
    ASSERT_EQ_INT(1, BadLines("done everything\n"));
    ASSERT_EQ_INT(1, BadLines("none op\n"));
    ASSERT_EQ_INT(1, BadLines("done op x\n"));
    ASSERT_EQ_INT(1, BadLines("done item\n"));
    ASSERT_EQ_INT(1, BadLines("done item 8\n"));
    ASSERT_EQ_INT(1, BadLines("done item 40\n"));
    ASSERT_EQ_INT(1, BadLines("done item -1\n"));
    ASSERT_EQ_INT(1, BadLines("done item 1x\n"));
    ASSERT_EQ_INT(1, BadLines("done item 99999999999999999999\n"));
    ASSERT_EQ_INT(1, BadLines("done oooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooop\n"));

    /* a line far longer than any, and the one after it */
    memset(text, 'o', sizeof text);
    memcpy(text, "achievements 1\n", 15);
    memcpy(text + sizeof text - 9, "\ndone op\n", 9);
    ASSERT_EQ_INT(1, Achieve_ReadText(&p, text, sizeof text));
    ASSERT_EQ_INT(ACH_DONE, p.Ach[ACH_OP]);
}

/* Cut short at any byte, a file gives what its whole lines say and nothing it did not hold. */
static void test_a_file_cut_short(void) {
    T_ACH_PROGRESS p, back;
    char text[ACH_STORE_MAX];
    S32 i, size, cut, wrong = 0;

    Mixed(&p);
    size = Achieve_WriteText(&p, text, sizeof text);
    for (cut = 0; cut < size; cut++) {
        const S32 bad = Achieve_ReadText(&back, text, cut);
        wrong += bad > 1; /* the line it was cut in, at most */
        for (i = 0; i < ACH_COUNT; i++)
            wrong += back.Ach[i] != ACH_NOT_YET && back.Ach[i] != p.Ach[i];
        for (i = 0; i < ACH_ITEMS; i++) /* "item 1" can be all that is left of "item 12" */
            wrong += back.Item[i] != ACH_NOT_YET && back.Item[i] != p.Item[i] && i >= 4;
    }
    ASSERT_EQ_INT(0, wrong);
}

/* Damaged anywhere, it is read to its end with only states there are. */
static void test_a_damaged_file(void) {
    T_ACH_PROGRESS p, back;
    char text[ACH_STORE_MAX], hurt[ACH_STORE_MAX];
    S32 i, k, size, round, wrong = 0;

    srand(585);
    Mixed(&p);
    size = Achieve_WriteText(&p, text, sizeof text);
    for (round = 0; round < 20000; round++) {
        memcpy(hurt, text, sizeof hurt);
        for (k = 0; k < 1 + round % 8; k++)
            hurt[rand() % size] = (char)(rand() & 0xFF);
        Achieve_ReadText(&back, hurt, size);
        for (i = 0; i < ACH_COUNT; i++)
            wrong += back.Ach[i] > ACH_CHEATED;
        for (i = 0; i < ACH_ITEMS; i++)
            wrong += back.Item[i] > ACH_CHEATED;
        wrong += back.Item[ACH_ITEM_MONEY] != ACH_NOT_YET;
    }
    ASSERT_EQ_INT(0, wrong);
}

int main(void) {
    RUN_TEST(test_a_new_game_shows_none);
    RUN_TEST(test_the_variables);
    RUN_TEST(test_the_scenes);
    RUN_TEST(test_the_moments);
    RUN_TEST(test_stanley_opar);
    RUN_TEST(test_earned_once);
    RUN_TEST(test_an_older_save);
    RUN_TEST(test_a_cheat_earns_nothing);
    RUN_TEST(test_op_takes_every_item);
    RUN_TEST(test_the_attract_reel_earns_nothing);
    RUN_TEST(test_the_ids);
    RUN_TEST(test_the_file_comes_back);
    RUN_TEST(test_a_file_that_is_not_ours);
    RUN_TEST(test_a_file_cut_short);
    RUN_TEST(test_a_damaged_file);
    TEST_SUMMARY();
    return test_failures != 0;
}
