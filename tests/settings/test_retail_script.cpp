/* Host test for the life-script overrides of the retail fixes (SOURCES/RETAILSCRIPT.H):
 * each one is found by its scene, its object, its instruction's offset and that
 * instruction's bytes, and by nothing less. The table is plain data, so nothing here
 * boots the engine. */
#include "RETAILSCRIPT.H"
#include "test_harness.h"

/* Every row is found from its own bytes, and names a fix that exists. */
static void test_every_row_finds_itself(void) {
    S32 count = 0, i;
    const T_RETAIL_SCRIPT *t = RetailScript_Table(&count);
    ASSERT_TRUE(count > 0);
    for (i = 0; i < count; i++) {
        ASSERT_TRUE(t[i].Len > 0 && t[i].Len <= RETAIL_SCRIPT_BYTES);
        ASSERT_TRUE((S32)t[i].Fix >= 0 && t[i].Fix < RETAIL_FIX_COUNT);
        ASSERT_TRUE(RetailScript_Find(t[i].Scene, t[i].Obj, t[i].Offset, t[i].Bytes) == &t[i]);
    }
}

/* Another release's data, or another place: the instruction is left as it is. */
static void test_anything_else_is_left_alone(void) {
    S32 count = 0, i;
    const T_RETAIL_SCRIPT *t = RetailScript_Table(&count);
    for (i = 0; i < count; i++) {
        U8 bytes[RETAIL_SCRIPT_BYTES];
        S32 k;
        for (k = 0; k < RETAIL_SCRIPT_BYTES; k++)
            bytes[k] = t[i].Bytes[k];
        bytes[t[i].Len - 1] ^= 0x01;
        ASSERT_TRUE(RetailScript_Find(t[i].Scene, t[i].Obj, t[i].Offset, bytes) == NULL);
        ASSERT_TRUE(RetailScript_Find(t[i].Scene, t[i].Obj, t[i].Offset + 1, t[i].Bytes) == NULL);
        ASSERT_TRUE(RetailScript_Find(t[i].Scene, t[i].Obj + 1, t[i].Offset, t[i].Bytes) == NULL);
        ASSERT_TRUE(RetailScript_Find(t[i].Scene + 1, t[i].Obj, t[i].Offset, t[i].Bytes) == NULL);
    }
    ASSERT_TRUE(RetailScript_Find(t[0].Scene, t[0].Obj, t[0].Offset, NULL) == NULL);
}

/* #749: the three penguin pickups that set the count, SET_VAR_GAME FLAG_MECA_PINGOUIN 1,
   add instead. */
static void test_the_penguin_pickups_add(void) {
    static const S16 where[3][2] = {{10, 43}, {134, 12}, {181, 21}};
    static const U8 set14to1[4] = {36, 14, 1, 0};
    S32 i;
    for (i = 0; i < 3; i++) {
        const T_RETAIL_SCRIPT *s = RetailScript_Find(where[i][0], where[i][1], 25, set14to1);
        ASSERT_TRUE(s != NULL);
        ASSERT_EQ_INT(RETAIL_FIX_PENGUIN_PICKUPS, s->Fix);
        ASSERT_EQ_INT(RETAIL_SCRIPT_ADD, s->Action);
    }
}

/* #750: the Wannie mine's clover box sets the flag its script tests, 242, as it is taken. */
static void test_the_wannies_clover_box_sets_its_flag(void) {
    static const U8 take[4] = {66, 122, 0x96, 0x02};
    const T_RETAIL_SCRIPT *s = RetailScript_Find(100, 5, 100, take);
    ASSERT_TRUE(s != NULL);
    ASSERT_EQ_INT(RETAIL_FIX_WANNIES_CLOVER, s->Fix);
    ASSERT_EQ_INT(RETAIL_SCRIPT_SET_TOO, s->Action);
    ASSERT_EQ_INT(242, s->Var);
}

/* #751: the Island CX passage's clover box reads and writes 247, not the 244 it shared
   with the hideout's; the hideout's own script is left on 244. */
static void test_the_cx_clover_box_has_a_flag_of_its_own(void) {
    static const U8 test244[3] = {12, 15, 244};
    static const U8 set244[4] = {36, 244, 1, 0};
    const T_RETAIL_SCRIPT *read = RetailScript_Find(180, 16, 7, test244);
    const T_RETAIL_SCRIPT *write = RetailScript_Find(180, 16, 21, set244);
    ASSERT_TRUE(read != NULL && write != NULL);
    ASSERT_EQ_INT(RETAIL_FIX_SHARED_CLOVER, read->Fix);
    ASSERT_EQ_INT(RETAIL_SCRIPT_VAR, read->Action);
    ASSERT_EQ_INT(247, read->Var);
    ASSERT_EQ_INT(247, write->Var);
    ASSERT_TRUE(RetailScript_Find(129, 6, 27, set244) == NULL);
}

/* The Desert bazaar's holomap sets FLAG_HOLOMAP (0) as it is found. The same script's
   other purchases, which set their own variables, are left alone. */
static void test_the_bazaar_holomap_sets_its_flag(void) {
    static const U8 found0[4] = {46, 0, 15, 0xF1};
    static const S16 others[3] = {169, 293, 357};
    const T_RETAIL_SCRIPT *s = RetailScript_Find(36, 0, 233, found0);
    S32 i;
    ASSERT_TRUE(s != NULL);
    ASSERT_EQ_INT(RETAIL_FIX_BAZAAR_HOLOMAP, s->Fix);
    ASSERT_EQ_INT(RETAIL_SCRIPT_SET_TOO, s->Action);
    ASSERT_EQ_INT(0, s->Var);
    for (i = 0; i < 3; i++)
        ASSERT_TRUE(RetailScript_Find(36, 0, others[i], found0) == NULL);
}

/* #928: off Moya's back in the Desert's sea cave, MESSAGE 327, a text no language has,
   says 337. The same MESSAGE on her back, 337 itself, is left alone. */
static void test_the_cave_line_is_one_the_game_has(void) {
    static const U8 say327[4] = {25, 0x47, 0x01, 31};
    static const U8 say337[4] = {25, 0x51, 0x01, 15};
    const T_RETAIL_SCRIPT *s = RetailScript_Find(113, 0, 219, say327);
    ASSERT_TRUE(s != NULL);
    ASSERT_EQ_INT(RETAIL_FIX_CAVE_LINE, s->Fix);
    ASSERT_EQ_INT(RETAIL_SCRIPT_TEXT, s->Action);
    ASSERT_EQ_INT(337, s->Var);
    ASSERT_TRUE(RetailScript_Find(113, 0, 213, say337) == NULL);
}

int main(void) {
    RUN_TEST(test_every_row_finds_itself);
    RUN_TEST(test_anything_else_is_left_alone);
    RUN_TEST(test_the_penguin_pickups_add);
    RUN_TEST(test_the_wannies_clover_box_sets_its_flag);
    RUN_TEST(test_the_cx_clover_box_has_a_flag_of_its_own);
    RUN_TEST(test_the_bazaar_holomap_sets_its_flag);
    RUN_TEST(test_the_cave_line_is_one_the_game_has);
    TEST_SUMMARY();
    return test_failures != 0;
}
