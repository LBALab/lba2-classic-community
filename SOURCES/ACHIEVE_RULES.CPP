#include "ACHIEVE_RULES.H"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* See ACHIEVE_RULES.H. */

const T_ACH_DEF Achieve_Defs[ACH_COUNT] = {
    {"rainman", "Make the rain disappear"},
    {"dino_buddy", "Heal the Dino-Fly"},
    {"its_magic", "Become a wizard"},
    {"free_joe", "Free Joe from his clam in the cemetery of the School of Magic"},
    {"ball_of_sendell", "Acquire the Ball of Sendell"},
    {"moonlander", "Visit the Emerald Moon"},
    {"op", "Hold every item in the game"},
    {"super_upgrade", "Get Baldino to upgrade the jetpack"},
    {"protection", "Gain the Protection Spell on the island across the Hacienda"},
    {"ferryman_song", "Learn the Ferryman's Song"},
    {"gazogem_secrets", "Find one of the two secret rooms in the Gazogem factory"},
    {"island_cx", "Reach Island CX"},
    {"truth_seeker", "Complete the game"},
    {"crane_driver", "Control the crane in the gem mine"},
    {"prince_charming", "Kiss the frog on the island of the Wannies"},
    {"time_commando", "Beat Stanley Opar in the Emperor's palace"},
    {"dogs_out", "Jump through the hoop in the Otringal dog park"},
    {"on_track", "Follow the race car driver on Desert Island"},
    {"got_your_back", "Heal the bowler's back"},
    {"kash_cow", "Hold 500 Kashes"},
};

/* The scenes from here on are the attract reel's copies of the game's: they set the
   same variables, and nobody plays them. */
#define FIRST_DEMO_CUBE 193

/* The game variables the rules read, by the number the scripts know them by. */
enum {
    VAR_BOULE_SENDELL = 3, /* COMMON.H names these five FLAG_ */
    VAR_CHANSON = 18,
    VAR_PROTECTION = 39,
    VAR_CHAPTER = 253,
    VAR_THE_END = 157, /* and this one PLAY_THE_END */
    VAR_DINO_HEALED = 42,
    VAR_WIZARD = 81,
    VAR_JETPACK_UPGRADED = 117,
    VAR_BOWLER_HEALED = 118,
    VAR_GAZOGEM_SECRET = 120,
    VAR_PALACE_VISIT = 148,
    VAR_JOE = 161
};

S32 Achieve_Find(const char *id) {
    S32 i;

    for (i = 0; i < ACH_COUNT; i++) {
        if (!strcmp(Achieve_Defs[i].id, id))
            return i;
    }
    return -1;
}

S32 Achieve_Holds(S32 ach, const T_ACH_LOOK *look) {
    const S16 *var = look->VarGame;

    switch (ach) {
    case ACH_RAINMAN:
        return var[VAR_CHAPTER] >= 2;
    case ACH_DINO_BUDDY:
        return var[VAR_DINO_HEALED] == 1;
    case ACH_ITS_MAGIC: /* not the diploma: it is handed in later */
        return var[VAR_WIZARD] >= 1;
    case ACH_FREE_JOE: /* 1 is only having met him */
        return var[VAR_JOE] == 2;
    case ACH_BALL_OF_SENDELL:
        return var[VAR_BOULE_SENDELL] == 1;
    case ACH_MOONLANDER:
        return var[VAR_CHAPTER] >= 5;
    case ACH_SUPER_UPGRADE:
        return var[VAR_JETPACK_UPGRADED] == 1;
    case ACH_PROTECTION:
        return var[VAR_PROTECTION] == 1;
    case ACH_FERRYMAN_SONG:
        return var[VAR_CHANSON] == 1;
    case ACH_GAZOGEM_SECRETS: /* the variable is one room's; the other leaves nothing */
        return look->Cube == 145 || look->Cube == 146 || var[VAR_GAZOGEM_SECRET] == 1;
    case ACH_ISLAND_CX: /* chapter 8 starts in the passage, before the island */
        return (look->Cube >= 177 && look->Cube <= 182) || var[VAR_CHAPTER] >= 9;
    case ACH_TRUTH_SEEKER:
        return var[VAR_THE_END] >= 1;
    case ACH_CRANE_DRIVER: /* while he sits in the cabin */
        return look->Cube == 100 && look->VarCube[1] == 1;
    case ACH_PRINCE_CHARMING: /* while the kiss lasts */
        return look->Cube == 96 && look->VarCube[2] == 1;
    case ACH_TIME_COMMANDO: /* one of two scenes, by the visit; the other scene's Stanley is removed at once */
        return (look->Cube == 158 && var[VAR_PALACE_VISIT] > 2 && look->Actor6Life <= 0) ||
               (look->Cube == 159 && var[VAR_PALACE_VISIT] <= 2 && look->Actor9Life <= 0);
    case ACH_DOGS_OUT: /* the last label of the jump's track, where it stays */
        return look->Cube == 90 && look->HeroTrack == 41;
    case ACH_ON_TRACK: /* the driver pays whoever followed him all the way, once */
        return look->Cube == 57 && look->Actor4Paid;
    case ACH_GOT_YOUR_BACK:
        return var[VAR_BOWLER_HEALED] == 1;
    case ACH_KASH_COW:
        return look->Kashes >= 500;
    }
    return FALSE;
}

/* Take in whether a condition holds. TRUE when that earns it. */
static S32 See(U8 *state, S32 holds, S32 cheated, S32 *changed) {
    const U8 was = *state;

    if (was == ACH_DONE)
        return FALSE;
    if (!holds)
        *state = ACH_NOT_YET;
    else if (was == ACH_NOT_YET)
        *state = cheated ? ACH_CHEATED : ACH_DONE;
    if (*state != was)
        *changed = TRUE;
    return *state == ACH_DONE;
}

U32 Achieve_Step(T_ACH_PROGRESS *progress, const T_ACH_LOOK *look, S32 cheated, S32 *changed) {
    U32 earned = 0;
    S32 i, of;

    if (look->Cube < 0 || look->Cube >= FIRST_DEMO_CUBE)
        return 0;
    for (i = 0; i < ACH_ITEMS; i++) {
        if (i != ACH_ITEM_MONEY)
            See(&progress->Item[i], look->VarGame[i] != 0, cheated, changed);
    }
    for (i = 0; i < ACH_COUNT; i++) {
        const S32 holds = i == ACH_OP ? Achieve_ItemsHeld(progress, &of) == of : Achieve_Holds(i, look);
        if (See(&progress->Ach[i], holds, cheated, changed))
            earned |= (U32)1 << i;
    }
    return earned;
}

S32 Achieve_ItemsHeld(const T_ACH_PROGRESS *progress, S32 *of) {
    S32 i, held = 0;

    for (i = 0; i < ACH_ITEMS; i++) {
        if (progress->Item[i] == ACH_DONE)
            held++;
    }
    *of = ACH_ITEMS - 1; /* the money's slot is never set */
    return held;
}

/*──────────────────────────────────────────────────────────────────────────*/
/* The store file: a line that says what it is, then "<state> <id>" or
   "<state> item <slot>" a line for everything not ACH_NOT_YET. */

static const char HEADER[] = "achievements 1";
static const char *const STATE_WORDS[] = {NULL, "done", "cheated"}; /* by T_ACH_STATE */

/* `len` moves past what was written; a buffer that is full stays as it is. */
static void Add(char *out, size_t max, size_t *len, const char *line) {
    const size_t n = strlen(line);

    if (*len + n + 1 >= max)
        return;
    memcpy(out + *len, line, n);
    out[*len + n] = '\n';
    *len += n + 1;
}

S32 Achieve_WriteText(const T_ACH_PROGRESS *progress, char *out, size_t max) {
    char line[64];
    size_t len = 0;
    S32 i;

    Add(out, max, &len, HEADER);
    for (i = 0; i < ACH_COUNT; i++) {
        if (progress->Ach[i] != ACH_NOT_YET) {
            snprintf(line, sizeof line, "%s %s", STATE_WORDS[progress->Ach[i]], Achieve_Defs[i].id);
            Add(out, max, &len, line);
        }
    }
    for (i = 0; i < ACH_ITEMS; i++) {
        if (progress->Item[i] != ACH_NOT_YET) {
            snprintf(line, sizeof line, "%s item %d", STATE_WORDS[progress->Item[i]], (int)i);
            Add(out, max, &len, line);
        }
    }
    return (S32)len;
}

/* Take in one line. FALSE when it is not one of ours, with nothing done. */
static S32 ReadLine(T_ACH_PROGRESS *progress, const char *line) {
    char word[16], id[32];
    S32 ach, slot = -1, used = 0;
    U8 state;

    if (sscanf(line, "%15s %31s%n", word, id, &used) != 2)
        return FALSE;
    if (!strcmp(word, STATE_WORDS[ACH_DONE]))
        state = ACH_DONE;
    else if (!strcmp(word, STATE_WORDS[ACH_CHEATED]))
        state = ACH_CHEATED;
    else
        return FALSE;
    if (!strcmp(id, "item")) {
        sscanf(line, "%*s %*s %d%n", &slot, &used);
        if (slot < 0 || slot >= ACH_ITEMS || slot == ACH_ITEM_MONEY || line[used] != '\0')
            return FALSE;
        progress->Item[slot] = state;
        return TRUE;
    }
    ach = Achieve_Find(id);
    if (ach < 0 || line[used] != '\0')
        return FALSE;
    progress->Ach[ach] = state;
    return TRUE;
}

S32 Achieve_ReadText(T_ACH_PROGRESS *progress, const char *text, S32 size) {
    S32 at, end, bad = 0;

    memset(progress, 0, sizeof *progress);
    for (at = 0; at < size; at = end + 1) {
        char line[64] = "";
        S32 n;

        for (end = at; end < size && text[end] != '\n'; end++)
            ;
        n = end - at;
        if (n > 0 && text[at + n - 1] == '\r')
            n--;
        if (n < (S32)sizeof line) /* a longer one is none of ours: left empty, it is not read */
            memcpy(line, text + at, (size_t)n);
        if (at == 0) {
            if (strcmp(line, HEADER))
                return -1;
        } else if (n > 0 && !ReadLine(progress, line))
            bad++;
    }
    return size > 0 ? bad : -1;
}
