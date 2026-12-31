#include "RETAILFIX.H"
#include "SETTINGS.H"

/* See RETAILFIX.H. */

S32 RetailFixes = RETAIL_FIXES_YES;
static S32 RetailFixOn[RETAIL_FIX_COUNT] = {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1};

static void RetailFix_FixChanged(S32 value);

/* Row order is the cfg's key order. The per-fix rows come first, in enum order,
 * so row i is fix i. The master row is LAST: `settings_before fix_` applies rows
 * in table order, each fix switching the master to Custom on its way to 0, and
 * the master then ends on its own value from before, No.
 *
 * Every row is recorded, so a recording says which rules it ran under, and
 * every row says its value from before; scripts/ci/check-settings-before.py
 * holds a fix_ row to SETTING_BEFORE(v). */
static const T_SETTING RetailFixSettings[] = {
    /* #747. DoFoundObj (INVENT.CPP) leaves GenAnim naming the walk while the
       hero stands in the idle body. */
    {"RetailFixFoundObjWalk", NULL, "fix_found_obj_walk", &RetailFixOn[RETAIL_FIX_FOUND_OBJ_WALK], SETTING_TRUTHY,
     1, 0, 1, NULL, NULL, RetailFix_FixChanged, NULL,
     "Retail fix: a direction held through a found-item popup still moves Twinsen afterwards", SETTING_RECORDED,
     SETTING_BEFORE(0)},
    /* #144. The exterior terrain, sea and sky draw on the 1997 integer path
       instead of the float one, without the 1-unit nudge (TERRAIN.CPP). Recorded:
       rain splashes test the depths it draws and draw from the shared random
       stream. Added after the header carried every row, so a recording without
       it predates the fix and replays with it off. */
    {"RetailFixTerrainSeams", NULL, "fix_terrain_seams", &RetailFixOn[RETAIL_FIX_TERRAIN_SEAMS], SETTING_TRUTHY,
     1, 0, 1, NULL, NULL, RetailFix_FixChanged, NULL,
     "Retail fix: hairline seams show between the cubes of the outdoor ground", SETTING_RECORDED,
     SETTING_BEFORE(0), SETTING_ABSENT_BEFORE},
    /* #749. Three Meca-Penguin pickups' life scripts set the count to 1 where
       every other adds one (RETAILSCRIPT.CPP; GERELIFE.CPP's SET_VAR_GAME).
       Added after the header carried every row. */
    {"RetailFixPenguinPickups", NULL, "fix_penguin_pickups", &RetailFixOn[RETAIL_FIX_PENGUIN_PICKUPS], SETTING_TRUTHY,
     1, 0, 1, NULL, NULL, RetailFix_FixChanged, NULL,
     "Retail fix: three Meca-Penguins found lying about set your count to one instead of adding one",
     SETTING_RECORDED, SETTING_BEFORE(0), SETTING_ABSENT_BEFORE},
    /* #750. The clover box in the Wannie mine (scene 100, object 5) tests game
       variable 242 and never sets it (RETAILSCRIPT.CPP; GERELIFE.CPP's
       INC_CLOVER_BOX). Added after the header carried every row. */
    {"RetailFixWanniesClover", NULL, "fix_wannies_clover", &RetailFixOn[RETAIL_FIX_WANNIES_CLOVER], SETTING_TRUTHY,
     1, 0, 1, NULL, NULL, RetailFix_FixChanged, NULL,
     "Retail fix: the clover box in the Wannie mine comes back each visit (one taken with the fix on stays taken)",
     SETTING_RECORDED, SETTING_BEFORE(0), SETTING_ABSENT_BEFORE},
    /* #751. The clover boxes under Celebration (scene 129) and on Island CX
       (180) both keep game variable 244; the CX one moves to 247, which nothing
       else uses (RETAILSCRIPT.CPP; GERELIFE.CPP's VAR_GAME and SET_VAR_GAME).
       Added after the header carried every row. */
    {"RetailFixSharedClover", NULL, "fix_shared_clover", &RetailFixOn[RETAIL_FIX_SHARED_CLOVER], SETTING_TRUTHY,
     1, 0, 1, NULL, NULL, RetailFix_FixChanged, NULL,
     "Retail fix: Celebration's and Island CX's clover boxes share a flag (in an old save, a taken one counts as "
     "Celebration's)",
     SETTING_RECORDED, SETTING_BEFORE(0), SETTING_ABSENT_BEFORE},
    /* #748. Coming down from a height to its float level, the Super Jetpack plays
       GEN_ANIM_ARRIMAGE, and DoDir (OBJECT.CPP) returns before the turn for it.
       Added after the header carried every row. */
    {"RetailFixJetpackTurn", NULL, "fix_jetpack_turn", &RetailFixOn[RETAIL_FIX_JETPACK_TURN], SETTING_TRUTHY,
     1, 0, 1, NULL, NULL, RetailFix_FixChanged, NULL,
     "Retail fix: the Super Jetpack can't turn while it comes down from a height to its float level",
     SETTING_RECORDED, SETTING_BEFORE(0), SETTING_ABSENT_BEFORE},
    /* The holomap sold at the White Leaf Desert bazaar (scene 36): the hero's
       script plays FOUND_OBJECT for it and never sets FLAG_HOLOMAP, which every
       other holomap in the game does (RETAILSCRIPT.CPP; GERELIFE.CPP's
       FOUND_OBJECT). Added after the header carried every row. */
    {"RetailFixBazaarHolomap", NULL, "fix_bazaar_holomap", &RetailFixOn[RETAIL_FIX_BAZAAR_HOLOMAP], SETTING_TRUTHY,
     1, 0, 1, NULL, NULL, RetailFix_FixChanged, NULL,
     "Retail fix: the holomap bought at the Desert bazaar can't be used, and is for sale again on the next visit",
     SETTING_RECORDED, SETTING_BEFORE(0), SETTING_ABSENT_BEFORE},
    /* The 1997 near clip leaves out every polygon of the ground and the scenery with
       a corner nearer than CLIP_NEAR, and paints black where that took the ground
       (NEARSCENERY.H). Recorded: rain splashes test the depths it draws and draw
       from the shared random stream. Added after the header carried every row. */
    {"RetailFixNearScenery", NULL, "fix_near_scenery", &RetailFixOn[RETAIL_FIX_NEAR_SCENERY], SETTING_TRUTHY,
     1, 0, 1, NULL, NULL, RetailFix_FixChanged, NULL,
     "Retail fix: outdoor walls and ground close to the camera go missing or turn black",
     SETTING_RECORDED, SETTING_BEFORE(0), SETTING_ABSENT_BEFORE},
    /* #498. Putting a scene's objects back, from a clover leaf's snapshot, a save or a
       kept scene, drops the rest of the animation frame each object is in
       (KeepObjectFrame, OBJECT.CPP). Added after the header carried every row. */
    {"RetailFixFlightHeight", NULL, "fix_flight_height", &RetailFixOn[RETAIL_FIX_FLIGHT_HEIGHT], SETTING_TRUTHY,
     1, 0, 1, NULL, NULL, RetailFix_FixChanged, NULL,
     "Retail fix: a clover leaf used up, or a load, moves the height bats and other flying creatures fly at",
     SETTING_RECORDED, SETTING_BEFORE(0), SETTING_ABSENT_BEFORE},
    /* #746. A scene change and a load start Twinsen's run again at the frame it
       was on, and InitAnim (OBJECT.CPP) clears the foot a running jump takes off
       from. Added after the header carried every row. */
    {"RetailFixRunningJump", NULL, "fix_running_jump", &RetailFixOn[RETAIL_FIX_RUNNING_JUMP], SETTING_TRUTHY,
     1, 0, 1, NULL, NULL, RetailFix_FixChanged, NULL,
     "Retail fix: a Sporty run into another scene, or in a loaded save, gives the jump from a stand",
     SETTING_RECORDED, SETTING_BEFORE(0), SETTING_ABSENT_BEFORE},
    /* #818. DoAnim (OBJECT.CPP) slides along a wall only over empty cells, and a
       stairway's cells are slopes, so where his feet reach the wall itself Twinsen
       is held in place. Added after the header carried every row. */
    {"RetailFixStairWall", NULL, "fix_stair_wall", &RetailFixOn[RETAIL_FIX_STAIR_WALL], SETTING_TRUTHY,
     1, 0, 1, NULL, NULL, RetailFix_FixChanged, NULL,
     "Retail fix: between an indoor stairway and the wall, Twinsen gets stuck unless he faces along the wall",
     SETTING_RECORDED, SETTING_BEFORE(0), SETTING_ABSENT_BEFORE},
    /* #745. DoAnimExt (EXTFUNC.CPP) lets a step into a decor box at its corner,
       and refuses one that meets a third box, or that leaves one square of ground
       for the next along an edge of forbidden ground. Added after the header
       carried every row. */
    {"RetailFixOutdoorCorner", NULL, "fix_outdoor_corner", &RetailFixOn[RETAIL_FIX_OUTDOOR_CORNER], SETTING_TRUTHY,
     1, 0, 1, NULL, NULL, RetailFix_FixChanged, NULL,
     "Retail fix: outdoors, Twinsen catches on the corners of walls, cliffs and decor instead of sliding past",
     SETTING_RECORDED, SETTING_BEFORE(0), SETTING_ABSENT_BEFORE},
    /* #1057. Three slips of the life-script interpreter (GERELIFE.CPP):
       SET_DIR_OBJ to a dead object steps over the move and not its operand, and
       clears a wagon's flag on the wrong object; ASK_CHOICE and ASK_CHOICE_OBJ
       in a demo leave their operands to be read as instructions. Added after the
       header carried every row. */
    {"RetailFixScriptOrders", NULL, "fix_script_orders", &RetailFixOn[RETAIL_FIX_SCRIPT_ORDERS], SETTING_TRUTHY,
     1, 0, 1, NULL, NULL, RetailFix_FixChanged, NULL,
     "Retail fix: a script that orders a dead character to follow someone goes on from the wrong place",
     SETTING_RECORDED, SETTING_BEFORE(0), SETTING_ABSENT_BEFORE},
    {"RetailFixes", NULL, "fix_retail", &RetailFixes, SETTING_OR_DEFAULT, RETAIL_FIXES_YES, RETAIL_FIXES_NO,
     RETAIL_FIXES_CUSTOM, NULL, NULL, NULL, NULL,
     "Fix retail bugs: 0 no (the original's rules), 1 yes, 2 custom (each fix_ setting decides)", SETTING_RECORDED,
     SETTING_BEFORE(RETAIL_FIXES_NO)},
};
#define RETAIL_FIX_SETTING_COUNT ((S32)(sizeof(RetailFixSettings) / sizeof(RetailFixSettings[0])))
#define RETAIL_FIX_MASTER_ROW (&RetailFixSettings[RETAIL_FIX_COUNT])

/* One row per fix, then the master: a fix added to the enum without a row, or a
   row without an entry, would make RetailFix_On read the wrong value. */
typedef char RetailFixRowsMatchTheEnum[(RETAIL_FIX_SETTING_COUNT == RETAIL_FIX_COUNT + 1) ? 1 : -1];

/* A fix's row changed at runtime: under Yes or No the change would do nothing,
   so the master moves to Custom, where it does. A replay's borrow stands down
   (SETTINGS.H, Settings_Borrowing): the master is not borrowed, so moving it
   would outlast the replay and be written to the player's lba2.cfg. */
static void RetailFix_FixChanged(S32 value) {
    (void)value;
    if (Settings_Borrowing())
        return;
    if (RetailFixes != RETAIL_FIXES_CUSTOM)
        Settings_Apply(RETAIL_FIX_MASTER_ROW, RETAIL_FIXES_CUSTOM);
}

S32 RetailFix_On(T_RETAIL_FIX fix) {
    if ((S32)fix < 0 || fix >= RETAIL_FIX_COUNT)
        return 0;
    /* A replay of a recording made before this fix existed borrowed its value
       from before (SETTING_ABSENT_BEFORE): the build it was made on had no such
       fix, so the master row, which the recording may carry, does not decide. */
    if (Settings_BorrowedAbsent(&RetailFixSettings[fix]))
        return RetailFixOn[fix] ? 1 : 0;
    return RetailFix_Effective(RetailFixes, RetailFixOn[fix]);
}

S32 RetailFix_MenuNext(S32 dir) {
    S32 anyOff = 0;
    S32 i;

    for (i = 0; i < RETAIL_FIX_COUNT; i++) {
        if (*RetailFixSettings[i].value != RetailFixSettings[i].def)
            anyOff = 1;
    }
    return dir < 0 ? RetailFix_PrevMenuValue(RetailFixes, anyOff) : RetailFix_NextMenuValue(RetailFixes, anyOff);
}

void RetailFix_ReadConfig(void) {
    Settings_ReadConfig(RetailFixSettings, RETAIL_FIX_SETTING_COUNT);
}

void RetailFix_WriteConfig(void) {
    Settings_WriteConfig(RetailFixSettings, RETAIL_FIX_SETTING_COUNT);
}

void RetailFix_RegisterCvars(void) {
    Settings_RegisterCvars(RetailFixSettings, RETAIL_FIX_SETTING_COUNT);
}

const T_SETTING *RetailFix_Settings(S32 *count) {
    *count = RETAIL_FIX_SETTING_COUNT;
    return RetailFixSettings;
}
