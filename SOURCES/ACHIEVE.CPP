#include "ACHIEVE.H"
#include "CONSOLE/CONSOLE.H"
#include "DIRECTORIES.H" /* GetCfgPath */
#include "GAMEMENU.H"    /* GetLocalizedMenuLabel */
#include "SETTINGS.H"
#include <SYSTEM/FILES.H>
#include <SYSTEM/LIMITS.H> /* ADELINE_MAX_PATH */
#include <SYSTEM/LOG.H>
#include <SYSTEM/STRING.H> /* FormatUtf8ToCp850 */

#include <string.h>

/* See ACHIEVE.H. No C_EXTERN.H: the look at the engine's state is PERSO.CPP's. */

S32 Achievements = 0;

/* Not recorded: nothing in the game reads it. */
static const T_SETTING AchieveSettings[] = {
    {"Achievements", NULL, "achievements", &Achievements, SETTING_TRUTHY, 0, 0, 1, NULL, NULL, NULL, NULL,
     "Achievements, kept on this machine: 0 off, 1 on (`ach` lists them)", SETTING_NOT_RECORDED, SETTING_BEFORE(0)},
};
#define ACHIEVE_SETTING_COUNT ((S32)(sizeof(AchieveSettings) / sizeof(AchieveSettings[0])))

/* The names, in the menu's catalogue for its six languages. By T_ACHIEVEMENT. */
static const enum MenuLocalizedLabel NAMES[ACH_COUNT] = {
    MENU_LABEL_ACH_RAINMAN,
    MENU_LABEL_ACH_DINO_BUDDY,
    MENU_LABEL_ACH_ITS_MAGIC,
    MENU_LABEL_ACH_FREE_JOE,
    MENU_LABEL_ACH_BALL_OF_SENDELL,
    MENU_LABEL_ACH_MOONLANDER,
    MENU_LABEL_ACH_OP,
    MENU_LABEL_ACH_SUPER_UPGRADE,
    MENU_LABEL_ACH_PROTECTION,
    MENU_LABEL_ACH_FERRYMAN_SONG,
    MENU_LABEL_ACH_GAZOGEM_SECRETS,
    MENU_LABEL_ACH_ISLAND_CX,
    MENU_LABEL_ACH_TRUTH_SEEKER,
    MENU_LABEL_ACH_CRANE_DRIVER,
    MENU_LABEL_ACH_PRINCE_CHARMING,
    MENU_LABEL_ACH_TIME_COMMANDO,
    MENU_LABEL_ACH_DOGS_OUT,
    MENU_LABEL_ACH_ON_TRACK,
    MENU_LABEL_ACH_GOT_YOUR_BACK,
    MENU_LABEL_ACH_KASH_COW,
};

static T_ACH_PROGRESS s_progress;
static S32 s_loaded = FALSE;

/* Of the game being played. */
static S32 s_looked = FALSE;  /* it has been looked at */
static S32 s_cheated = FALSE; /* a cheat changed it */

/*──────────────────────────────────────────────────────────────────────────*/
/* The store file. */

#define STORE_NAME "achievements.txt"

/* Read once, when something first asks. No file is a player with none yet; one that
   can't be read, or is damaged, costs what it can't give and a line in the log. */
static void Load(void) {
    char path[ADELINE_MAX_PATH], text[ACH_STORE_MAX];
    S32 handle, size, bad;

    if (s_loaded)
        return;
    s_loaded = TRUE;
    GetCfgPath(path, ADELINE_MAX_PATH, STORE_NAME);
    if (!ExistsOnFilesystem(path)) {
        Log_Info("Achievements: none yet (no %s)", path);
        return;
    }
    handle = OpenRead(path);
    size = handle ? Read(handle, text, sizeof text) : 0;
    if (handle)
        Close(handle);
    bad = Achieve_ReadText(&s_progress, text, size);
    if (bad < 0)
        Log_Warn("Achievements: can't read %s, starting with none", path);
    else if (bad > 0)
        Log_Warn("Achievements: %s is damaged, %d line(s) left out", path, (int)bad);
}

static void Store(void) {
    char path[ADELINE_MAX_PATH], text[ACH_STORE_MAX];
    const S32 size = Achieve_WriteText(&s_progress, text, sizeof text);

    GetCfgPath(path, ADELINE_MAX_PATH, STORE_NAME);
    if (!WriteFileAtomic(path, text, (U32)size))
        Log_Warn("Achievements: can't write %s", path);
}

/*──────────────────────────────────────────────────────────────────────────*/
/* The notice: the engine draws it (OBJECT.CPP) from what is kept here, not from the
   scene's own overlays, which a save carries. */

#define NOTICE_MS 4000

static U32 s_unlocked = 0; /* a bit each, not shown yet */
static char s_notice[128] = "";
static U32 s_noticeFrom = 0;

const char *Achieve_Notice(U32 clock) {
    /* a load takes the clock back: the difference is then past any length */
    if (s_notice[0] && clock - s_noticeFrom >= NOTICE_MS)
        s_notice[0] = '\0';
    if (!s_notice[0] && s_unlocked) {
        S32 i, last = 0, count = 0;

        for (i = 0; i < ACH_COUNT; i++) {
            if (s_unlocked & ((U32)1 << i)) {
                last = i;
                count++;
            }
        }
        /* an older save can earn many at once: said in one */
        if (count == 1)
            FormatUtf8ToCp850(s_notice, sizeof s_notice, GetLocalizedMenuLabel(MENU_LABEL_ACHIEVEMENT),
                              GetLocalizedMenuLabel(NAMES[last]));
        else
            FormatUtf8ToCp850(s_notice, sizeof s_notice, GetLocalizedMenuLabel(MENU_LABEL_ACHIEVEMENTS), (int)count);
        s_unlocked = 0;
        s_noticeFrom = clock;
    }
    return s_notice[0] ? s_notice : NULL;
}

/*──────────────────────────────────────────────────────────────────────────*/

/* The one place an achievement is told of, however it was earned. */
static void Unlocked(S32 ach) {
    s_unlocked |= (U32)1 << ach;
    Log_Info("Achievement unlocked: %s", Achieve_Defs[ach].id);
}

void Achieve_Look(const T_ACH_LOOK *look, S32 cheating) {
    S32 i, changed = FALSE;
    U32 earned;

    if (!Achievements)
        return;
    /* The first look takes the game as it is, which a new game or a save made it. A
       cheat before it leaves nothing to tell its part by: wait for the next game. */
    if (!s_looked) {
        if (s_cheated)
            return;
        cheating = FALSE;
        s_looked = TRUE;
    }
    Load();
    earned = Achieve_Step(&s_progress, look, cheating || s_cheated, &changed);
    for (i = 0; earned && i < ACH_COUNT; i++) {
        if (earned & ((U32)1 << i))
            Unlocked(i);
    }
    if (changed)
        Store();
}

void Achieve_GameStarts(void) {
    s_looked = FALSE;
    s_cheated = FALSE;
}

void Achieve_NoteCheat(void) {
    s_cheated = TRUE;
}

/*──────────────────────────────────────────────────────────────────────────*/

static void List(void) {
    S32 i, held, of, done = 0;

    held = Achieve_ItemsHeld(&s_progress, &of);
    for (i = 0; i < ACH_COUNT; i++) {
        const U8 state = s_progress.Ach[i];

        done += state == ACH_DONE;
        Console_Print("  [%c] %-16s %s", state == ACH_DONE ? 'x' : state == ACH_CHEATED ? '-'
                                                                                        : ' ',
                      Achieve_Defs[i].id, Achieve_Defs[i].what);
        if (i == ACH_OP && state != ACH_DONE)
            Console_Print("      %-16s %d of %d held so far", "", (int)held, (int)of);
    }
    Console_Print("achievements: %d of %d%s", (int)done, ACH_COUNT, Achievements ? "" : " (off: `achievements 1`)");
    if (s_cheated)
        Console_Print("this game has been changed by a cheat, or replayed: what comes of it isn't earned, "
                      "until a game is loaded or started");
}

/* ach [list] | unlock <id> | reset [id]. Unlock and reset are the player's own say:
   they work with the setting off, and whatever has been cheated. */
static void cmd_ach(int argc, const char *argv[]) {
    const S32 ach = argc >= 3 ? Achieve_Find(argv[2]) : -1;

    Load();
    if (argc < 2 || !strcmp(argv[1], "list")) {
        List();
        return;
    }
    if (argc >= 3 && ach < 0) {
        Console_Print("ach: no achievement %s (`ach list` names them)", argv[2]);
        return;
    }
    if (!strcmp(argv[1], "unlock") && argc >= 3) {
        if (s_progress.Ach[ach] != ACH_DONE)
            Unlocked(ach);
        s_progress.Ach[ach] = ACH_DONE;
    } else if (!strcmp(argv[1], "reset") && argc >= 3) {
        s_progress.Ach[ach] = ACH_NOT_YET;
    } else if (!strcmp(argv[1], "reset")) {
        memset(&s_progress, 0, sizeof s_progress);
    } else {
        Console_Print("Usage: ach [list] | ach unlock <id> | ach reset [id]");
        return;
    }
    Store();
    Console_Print("ach %s: %s", argv[1], argc >= 3 ? argv[2] : "all");
}

void Achieve_RegisterCommands(void) {
    Console_RegisterCommandEx("ach", cmd_ach, "List the achievements, unlock one or take them back",
                              "ach [list] | ach unlock <id> | ach reset [id]",
                              "[x] is earned, [-] was brought about by a cheat and isn't. reset with no id takes "
                              "back all of them; what the game being played still shows is earned again at once.");
}

void Achieve_ReadConfig(void) {
    Settings_ReadConfig(AchieveSettings, ACHIEVE_SETTING_COUNT);
}

void Achieve_WriteConfig(void) {
    Settings_WriteConfig(AchieveSettings, ACHIEVE_SETTING_COUNT);
}

void Achieve_RegisterCvars(void) {
    Settings_RegisterCvars(AchieveSettings, ACHIEVE_SETTING_COUNT);
}

const T_SETTING *Achieve_Settings(S32 *count) {
    *count = ACHIEVE_SETTING_COUNT;
    return AchieveSettings;
}
