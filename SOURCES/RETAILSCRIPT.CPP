#include "RETAILSCRIPT.H"

/* See RETAILSCRIPT.H. Each row's bytes are the instruction as the 1997 CD data
 * and the GOG release have it: the opcode (COMMON.H's LM_ and LF_ values),
 * then its operands. The US CD lacks one row's instruction (#749's, below). */
static const T_RETAIL_SCRIPT RetailScripts[] = {
    /* #749. Three Meca-Penguins found lying about take the item and then set the
       count to 1, SET_VAR_GAME FLAG_MECA_PINGOUIN 1, where every other penguin
       pickup in the game adds one: the Temple of Bu (scene 10), the bar's
       backstage on Otringal (134) and the Emperor's room on Island CX (181).
       The US CD has no penguin backstage: its scene 134 has another object
       list, so that row matches nothing there. */
    {10, 43, 25, RETAIL_FIX_PENGUIN_PICKUPS, RETAIL_SCRIPT_ADD, 0, 4, {36 /* LM_SET_VAR_GAME */, 14, 1, 0}},
    {134, 12, 25, RETAIL_FIX_PENGUIN_PICKUPS, RETAIL_SCRIPT_ADD, 0, 4, {36 /* LM_SET_VAR_GAME */, 14, 1, 0}},
    {181, 21, 25, RETAIL_FIX_PENGUIN_PICKUPS, RETAIL_SCRIPT_ADD, 0, 4, {36 /* LM_SET_VAR_GAME */, 14, 1, 0}},
    /* #750. The clover box in the Wannie mine, carried down by the crane (scene
       100, object 5), suicides at once when game variable 242 is 1, but its
       pickup, INC_CLOVER_BOX then two SAMPLEs, never sets it: nothing in the
       game does, so it is back each visit. Matched on the INC_CLOVER_BOX and the
       first SAMPLE's opcode and sample, 662. */
    {100, 5, 100, RETAIL_FIX_WANNIES_CLOVER, RETAIL_SCRIPT_SET_TOO, 242, 4, {66 /* LM_INC_CLOVER_BOX */, 122 /* LM_SAMPLE */, 0x96, 0x02}},
    /* #751. The clover box in the hideout under Celebration (scene 129, object
       6) and the one in Island CX's secret passage (180, 16) both keep game
       variable 244: either taken, the other is lost -- the hideout's gone, the
       passage's a plain bonus. The passage's reads and writes go to 247, which
       nothing in the game uses: the IF VAR_GAME at offset 7 and the
       SET_VAR_GAME 244 1 at 21. A save from before the fix that has 244 set
       can't say which box set it: the fix takes it as the hideout's, so if it
       was the passage's, the passage gives its box once more. */
    {180, 16, 7, RETAIL_FIX_SHARED_CLOVER, RETAIL_SCRIPT_VAR, 247, 3, {12 /* LM_IF */, 15 /* LF_VAR_GAME */, 244, 0}},
    {180, 16, 21, RETAIL_FIX_SHARED_CLOVER, RETAIL_SCRIPT_VAR, 247, 4, {36 /* LM_SET_VAR_GAME */, 244, 1, 0}},
    /* The holomap on the White Leaf Desert bazaar's stall (scene 36, object 4)
       is sold by the hero's script (object 0): 10 kashes, KILL_OBJ 4, then
       FOUND_OBJECT 0 at offset 233, and nothing more. Every other holomap in the
       game, in Twinsen's secret room (scene 1) and the Citadel shop (14),
       follows FOUND_OBJECT 0 with SET_VAR_GAME FLAG_HOLOMAP 1. Without it the
       holomap can't be opened, and the stall, which suicides when FLAG_HOLOMAP
       is 1, has it for sale again on the next visit. Matched on the
       FOUND_OBJECT and the ELSE after it. */
    {36, 0, 233, RETAIL_FIX_BAZAAR_HOLOMAP, RETAIL_SCRIPT_SET_TOO, 0 /* FLAG_HOLOMAP */, 4, {46 /* LM_FOUND_OBJECT */, 0, 15 /* LM_ELSE */, 0xF1}},
    /* #1056. The ferry's crossing plays BOAT2 and then one film more, which the
       hero's script picks by game variable 108: a SWITCH on it whose case 0
       holds a SWITCH on RND. Scenes 43 and 60 have that case last. In their
       copies in the attract reel, 197 and 200, it is first, and the cases after
       it, 1 to 6, have the one-byte value of a case of RND. A variable other
       than 0 never runs the inner SWITCH, so DoTest reads two bytes, the value
       and the next opcode, and none of the six matches: no second film, and the
       variable stays as it is. */
    {197, 0, 652, RETAIL_FIX_FERRY_FILM, RETAIL_SCRIPT_BYTE_CASE, 0, 5, {115 /* LM_CASE */, 0xB4, 0x02, 0 /* LT_EQUAL */, 1}},
    {197, 0, 692, RETAIL_FIX_FERRY_FILM, RETAIL_SCRIPT_BYTE_CASE, 0, 5, {115 /* LM_CASE */, 0xDC, 0x02, 0 /* LT_EQUAL */, 2}},
    {197, 0, 732, RETAIL_FIX_FERRY_FILM, RETAIL_SCRIPT_BYTE_CASE, 0, 5, {115 /* LM_CASE */, 0x04, 0x03, 0 /* LT_EQUAL */, 3}},
    {197, 0, 772, RETAIL_FIX_FERRY_FILM, RETAIL_SCRIPT_BYTE_CASE, 0, 5, {115 /* LM_CASE */, 0x17, 0x03, 0 /* LT_EQUAL */, 4}},
    {197, 0, 791, RETAIL_FIX_FERRY_FILM, RETAIL_SCRIPT_BYTE_CASE, 0, 5, {115 /* LM_CASE */, 0x2A, 0x03, 0 /* LT_EQUAL */, 5}},
    {197, 0, 810, RETAIL_FIX_FERRY_FILM, RETAIL_SCRIPT_BYTE_CASE, 0, 5, {115 /* LM_CASE */, 0x3D, 0x03, 0 /* LT_EQUAL */, 6}},
    {200, 0, 726, RETAIL_FIX_FERRY_FILM, RETAIL_SCRIPT_BYTE_CASE, 0, 5, {115 /* LM_CASE */, 0xFE, 0x02, 0 /* LT_EQUAL */, 1}},
    {200, 0, 766, RETAIL_FIX_FERRY_FILM, RETAIL_SCRIPT_BYTE_CASE, 0, 5, {115 /* LM_CASE */, 0x26, 0x03, 0 /* LT_EQUAL */, 2}},
    {200, 0, 806, RETAIL_FIX_FERRY_FILM, RETAIL_SCRIPT_BYTE_CASE, 0, 5, {115 /* LM_CASE */, 0x4E, 0x03, 0 /* LT_EQUAL */, 3}},
    {200, 0, 846, RETAIL_FIX_FERRY_FILM, RETAIL_SCRIPT_BYTE_CASE, 0, 5, {115 /* LM_CASE */, 0x61, 0x03, 0 /* LT_EQUAL */, 4}},
    {200, 0, 865, RETAIL_FIX_FERRY_FILM, RETAIL_SCRIPT_BYTE_CASE, 0, 5, {115 /* LM_CASE */, 0x74, 0x03, 0 /* LT_EQUAL */, 5}},
    {200, 0, 884, RETAIL_FIX_FERRY_FILM, RETAIL_SCRIPT_BYTE_CASE, 0, 5, {115 /* LM_CASE */, 0x87, 0x03, 0 /* LT_EQUAL */, 6}},
};
#define RETAIL_SCRIPT_COUNT ((S32)(sizeof(RetailScripts) / sizeof(RetailScripts[0])))

const T_RETAIL_SCRIPT *RetailScript_Find(S32 scene, S32 obj, S32 offset, const U8 *code) {
    S32 i, k;

    if (code == NULL)
        return NULL;
    for (i = 0; i < RETAIL_SCRIPT_COUNT; i++) {
        const T_RETAIL_SCRIPT *s = &RetailScripts[i];
        if (s->Scene != scene || s->Obj != obj || s->Offset != offset)
            continue;
        k = 0;
        while (k < s->Len && code[k] == s->Bytes[k])
            k++;
        if (k == s->Len)
            return s;
    }
    return NULL;
}

const T_RETAIL_SCRIPT *RetailScript_Table(S32 *count) {
    *count = RETAIL_SCRIPT_COUNT;
    return RetailScripts;
}
