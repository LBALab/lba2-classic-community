#include "GAMEPROFILE.H"

#include "LBA1BODY.H"

#include <stddef.h>
#include <string.h>

static const T_GAME_PROFILE Profiles[] = {
    {GAME_LBA2, "lba2", NULL, NULL, NULL, 0, NULL, 0, 0, 0},
    /* RESS.HQR and BODY.HQR are in both games under the same names; FILE3D.HQR is LBA1's only.
       The light is LBA1's 896 and 950, 1024 to a turn, which it makes (-26, 37, 37) of: it turns
       the vector the other way round from SetLightVector, and these are SetLightVector's angles
       for the same one. */
    {GAME_LBA1, "lba1", "FILE3D.HQR", "BODY.HQR", Lba1_LoadBody, LBA1_BODY_MAX_SIZE, "RESS.HQR", 0,
     447, 399},
};

static const T_GAME_PROFILE *Current = &Profiles[GAME_LBA2];

const T_GAME_PROFILE *GameProfile_Get(void) { return Current; }

S32 GameProfile_Select(const char *name) {
    U32 i;

    for (i = 0; i < sizeof(Profiles) / sizeof(Profiles[0]); i++) {
        if (!strcmp(Profiles[i].Name, name)) {
            Current = &Profiles[i];
            return TRUE;
        }
    }
    return FALSE;
}
