/* Test: ObjectInitAnim — initialize object animation from binary anim data */
#include "test_harness.h"
#include <ANIM/ANIM.H>
#include <ANIM/LIBINIT.H>
#include <ANIM/CLEAR.H>
#include <ANIM.H>
#include <OBJECT/AFF_OBJ.H>
#include "anim_test_fixture.h"
#include <string.h>
#include <stdio.h>

extern "C" void asm_ObjectInitAnim(T_OBJ_3D *obj, void *anim);

static U32 rng_state;
static U8 fake_texture_a[8];
static U8 fake_texture_b[8];

static void rng_seed(U32 s) { rng_state = s; }
static U32 rng_next(void) {
    rng_state = rng_state * 1103515245u + 12345u;
    return (rng_state >> 16) & 0x7FFF;
}

static U8 test_anim_data[512];

static void build_test_anim(void) {
    build_anim_header(test_anim_data, 3, 3, 1, 100);
    set_anim_group(test_anim_data, 3, 0, 1, 0, 100, 200, 300);
    set_anim_group(test_anim_data, 3, 0, 2, 0, 400, 500, 600);
    set_anim_group(test_anim_data, 3, 1, 1, 0, 110, 210, 310);
    set_anim_group(test_anim_data, 3, 1, 2, 0, 410, 510, 610);
    set_anim_group(test_anim_data, 3, 2, 1, 0, 120, 220, 320);
    set_anim_group(test_anim_data, 3, 2, 2, 0, 420, 520, 620);
}

static void test_cpp_init_basic(void) {
    T_OBJ_3D obj;
    build_test_anim();
    init_test_obj(&obj);
    init_anim_buffer();
    TransFctAnim = NULL;
    ObjectInitAnim(&obj, test_anim_data);
    ASSERT_EQ_UINT(3, obj.NbFrames);
    ASSERT_EQ_UINT(3, obj.NbGroups);
    ASSERT_EQ_INT(1, obj.LoopFrame);
    ASSERT_EQ_UINT(FLAG_FRAME, obj.Status);
    ASSERT_EQ_UINT((PTR_U32)test_anim_data, (PTR_U32)obj.Anim.Ptr);
}

static void test_cpp_same_anim_promotes_pending_visuals(void) {
    T_OBJ_3D obj;

    build_test_anim();
    init_test_obj(&obj);
    init_anim_buffer();
    TransFctAnim = NULL;
    ObjectInitAnim(&obj, test_anim_data);

    obj.Body.Num = 111;
    obj.NextBody.Num = 222;
    obj.Texture = fake_texture_a;
    obj.NextTexture = fake_texture_b;
    obj.Status = 0x13572468u;

    ObjectInitAnim(&obj, test_anim_data);

    ASSERT_EQ_INT(222, obj.Body.Num);
    ASSERT_EQ_UINT((PTR_U32)fake_texture_b, (PTR_U32)obj.Texture);
    ASSERT_EQ_UINT(0x13572468u, obj.Status);
    ASSERT_EQ_UINT((PTR_U32)test_anim_data, (PTR_U32)obj.Anim.Ptr);
}

static void test_cpp_currentframe(void) {
    T_OBJ_3D obj;
    build_test_anim();
    init_test_obj(&obj);
    init_anim_buffer();
    TransFctAnim = NULL;
    ObjectInitAnim(&obj, test_anim_data);
    ASSERT_EQ_INT(100, obj.CurrentFrame[0].Alpha);
    ASSERT_EQ_INT(200, obj.CurrentFrame[0].Beta);
    ASSERT_EQ_INT(300, obj.CurrentFrame[0].Gamma);
    ASSERT_EQ_INT(400, obj.CurrentFrame[1].Alpha);
}

static void test_cpp_single_frame(void) {
    U8 anim1[512];
    T_OBJ_3D obj;
    build_anim_header(anim1, 1, 2, 0, 50);
    set_anim_group(anim1, 2, 0, 1, 0, 42, 84, 126);
    init_test_obj(&obj);
    init_anim_buffer();
    TransFctAnim = NULL;
    ObjectInitAnim(&obj, anim1);
    ASSERT_EQ_UINT(1, obj.NbFrames);
    ASSERT_EQ_UINT(2, obj.NbGroups);
    ASSERT_EQ_INT(42, obj.CurrentFrame[0].Alpha);
}

static void test_asm_equiv(void) {
    T_OBJ_3D cpp_obj, asm_obj;
    build_test_anim();
    TransFctAnim = NULL;

    init_test_obj(&cpp_obj);
    init_anim_buffer();
    ObjectInitAnim(&cpp_obj, test_anim_data);

    init_test_obj(&asm_obj);
    init_anim_buffer();
    asm_ObjectInitAnim(&asm_obj, test_anim_data);

    ASSERT_ASM_CPP_MEM_EQ((U8 *)&asm_obj, (U8 *)&cpp_obj, sizeof(T_OBJ_3D),
                          "ObjectInitAnim first init object state");
}

static void test_asm_equiv_same_anim_promotes_pending_visuals(void) {
    T_OBJ_3D initial_obj;
    T_OBJ_3D cpp_obj;
    T_OBJ_3D asm_obj;

    build_test_anim();
    TransFctAnim = NULL;

    init_test_obj(&initial_obj);
    init_anim_buffer();
    asm_ObjectInitAnim(&initial_obj, test_anim_data);

    initial_obj.Body.Num = 111;
    initial_obj.NextBody.Num = 222;
    initial_obj.Texture = fake_texture_a;
    initial_obj.NextTexture = fake_texture_b;
    initial_obj.Status = 0x13572468u;

    memcpy(&cpp_obj, &initial_obj, sizeof(cpp_obj));
    memcpy(&asm_obj, &initial_obj, sizeof(asm_obj));

    ObjectInitAnim(&cpp_obj, test_anim_data);
    asm_ObjectInitAnim(&asm_obj, test_anim_data);

    ASSERT_ASM_CPP_MEM_EQ((U8 *)&asm_obj, (U8 *)&cpp_obj, sizeof(T_OBJ_3D),
                          "ObjectInitAnim same anim pending visuals");
}

/* An animation with 3 groups, then one with 6: the 3 added ones have no pose
 * to blend from, so the buffer takes theirs from the new animation's frame 0.
 * Both arrays go on in zeros past the animation, so a start taken from too far
 * on reads those and not another test's data. */
static U8 anim_fewer_groups[512];
static U8 anim_more_groups[512];

static void build_growing_anims(void) {
    memset(anim_fewer_groups, 0, sizeof(anim_fewer_groups));
    memset(anim_more_groups, 0, sizeof(anim_more_groups));
    build_anim_header(anim_fewer_groups, 2, 3, 0, 100);
    build_anim_header(anim_more_groups, 2, 6, 0, 100);
    for (U16 f = 0; f < 2; f++) {
        for (U16 g = 1; g < 3; g++)
            set_anim_group(anim_fewer_groups, 3, f, g, 0,
                           (S16)(100 * f + 10 * g + 1), (S16)(100 * f + 10 * g + 2), (S16)(100 * f + 10 * g + 3));
        for (U16 g = 1; g < 6; g++)
            set_anim_group(anim_more_groups, 6, f, g, 0,
                           (S16)(1000 + 100 * f + 10 * g + 1), (S16)(1000 + 100 * f + 10 * g + 2),
                           (S16)(1000 + 100 * f + 10 * g + 3));
    }
}

static void test_cpp_added_groups(void) {
    T_OBJ_3D obj;
    build_growing_anims();
    init_test_obj(&obj);
    init_anim_buffer();
    TransFctAnim = NULL;
    ObjectInitAnim(&obj, anim_fewer_groups);
    ObjectInitAnim(&obj, anim_more_groups);
    ASSERT_EQ_UINT(6, obj.NbGroups);

    /* The buffer: a 16-byte head, then groups 1 to 5. */
    const T_GROUP_INFO *stored = (const T_GROUP_INFO *)(g_anim_buffer + 16);
    ASSERT_EQ_INT(11, stored[0].Alpha); /* groups 1 and 2: the pose it had */
    ASSERT_EQ_INT(23, stored[1].Gamma);
    for (int g = 3; g < 6; g++) { /* groups 3 to 5: the new animation's frame 0 */
        ASSERT_EQ_INT(1000 + 10 * g + 1, stored[g - 1].Alpha);
        ASSERT_EQ_INT(1000 + 10 * g + 2, stored[g - 1].Beta);
        ASSERT_EQ_INT(1000 + 10 * g + 3, stored[g - 1].Gamma);
    }
}

static void test_asm_equiv_added_groups(void) {
    T_OBJ_3D cpp_obj, asm_obj;
    static U8 cpp_buffer[TEST_ANIM_BUFFER_SIZE];
    build_growing_anims();
    TransFctAnim = NULL;

    init_test_obj(&cpp_obj);
    init_anim_buffer();
    ObjectInitAnim(&cpp_obj, anim_fewer_groups);
    ObjectInitAnim(&cpp_obj, anim_more_groups);
    memcpy(cpp_buffer, g_anim_buffer, sizeof(cpp_buffer));

    init_test_obj(&asm_obj);
    init_anim_buffer();
    asm_ObjectInitAnim(&asm_obj, anim_fewer_groups);
    asm_ObjectInitAnim(&asm_obj, anim_more_groups);

    ASSERT_ASM_CPP_MEM_EQ((U8 *)&asm_obj, (U8 *)&cpp_obj, sizeof(T_OBJ_3D),
                          "ObjectInitAnim added groups object state");
    ASSERT_ASM_CPP_MEM_EQ(g_anim_buffer, cpp_buffer, TEST_ANIM_BUFFER_SIZE,
                          "ObjectInitAnim added groups anim buffer");
}

static void test_random_batch(void) {
    rng_seed(0xA01B0001);
    int prev = test_failures;
    for (int i = 0; i < 100 && test_failures == prev; i++) {
        U8 anim[1024];
        U16 nf = (U16)(rng_next() % 5) + 1;
        U16 ng = (U16)(rng_next() % 4) + 2;
        U16 lf = (U16)(rng_next() % nf);
        U16 dt = (U16)(rng_next() % 200) + 10;
        build_anim_header(anim, nf, ng, lf, dt);
        for (U16 f = 0; f < nf; f++)
            for (U16 g = 0; g < ng; g++)
                set_anim_group(anim, ng, f, g, 0,
                               (S16)(rng_next() % 4096), (S16)(rng_next() % 4096), (S16)(rng_next() % 4096));

        T_OBJ_3D cpp_obj, asm_obj;
        TransFctAnim = NULL;

        init_test_obj(&cpp_obj);
        init_anim_buffer();
        ObjectInitAnim(&cpp_obj, anim);

        init_test_obj(&asm_obj);
        init_anim_buffer();
        asm_ObjectInitAnim(&asm_obj, anim);

        char label[64];
        snprintf(label, sizeof(label), "InitAnim random #%d nf=%d ng=%d", i, nf, ng);
        ASSERT_ASM_CPP_MEM_EQ((U8 *)&asm_obj, (U8 *)&cpp_obj, sizeof(T_OBJ_3D), label);
    }
}

int main(void) {
    RUN_TEST(test_cpp_init_basic);
    RUN_TEST(test_cpp_same_anim_promotes_pending_visuals);
    RUN_TEST(test_cpp_currentframe);
    RUN_TEST(test_cpp_single_frame);
    RUN_TEST(test_asm_equiv);
    RUN_TEST(test_asm_equiv_same_anim_promotes_pending_visuals);
    RUN_TEST(test_cpp_added_groups);
    RUN_TEST(test_asm_equiv_added_groups);
    RUN_TEST(test_random_batch);
    TEST_SUMMARY();
    return test_failures != 0;
}
