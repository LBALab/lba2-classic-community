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
    /* #928. In the sea cave Moya takes Twinsen to (scene 113), his script (object
       0) has a line for the first Action near her: 337 ("I didn't know about this
       cave.") on her back, 327 off it. The Desert's texts have no 327 in any
       language, so MESSAGE shows nothing, and the SET_VAR_CUBE 4 1 after it counts
       the line as said. 337 is the only line the Desert's texts have for him
       there, so he says it off her back too. Matched on the MESSAGE and the
       SET_VAR_CUBE's opcode. */
    {113, 0, 219, RETAIL_FIX_CAVE_LINE, RETAIL_SCRIPT_TEXT, 337, 4, {25 /* LM_MESSAGE */, 0x47, 0x01, 31 /* LM_SET_VAR_CUBE */}},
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
