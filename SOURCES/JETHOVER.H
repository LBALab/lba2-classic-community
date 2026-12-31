#ifndef JETHOVER_H
#define JETHOVER_H

#include <SYSTEM/ADELINE_TYPES.H>

struct T_SETTING; /* SETTINGS.H; a pointer to a table needs no more */

/* Hovering on the spot with the Protopack and the Super Jetpack (#366).
 *
 * In the original both packs fly only while Forward is held: let it go over
 * water, gas or lava and Twinsen falls in. With jetpack_hover on, the behaviour
 * action key (I_ACTION_M) pressed in flight switches hovering on, and pressed
 * again switches it off. While it is on and Forward is up, the flight goes on
 * as if Forward were held (DoDir), and what the animation moves him by
 * across the ground is left out (GereObjAnim); its height is kept, so he keeps
 * the level the pack flies at. Forward, Left and Right move and turn him as they
 * do in any flight. Switched off, the flight ends as it does when Forward is
 * let go.
 *
 * It lasts as long as the flight, over solid ground too: a hit, a fall or
 * another behaviour ends both. A load starts with it off; a scene flown into
 * keeps it.
 *
 * The press that switches it does nothing else until the key is let go. The
 * talk and search key (I_ACTION_ALWAYS) is not read here.
 *
 * An enhancement, not a retail fix: off by default (docs/plan/RETAIL_FIX_PLAN.md,
 * "Two code paths"). Off, Input and the movement are left alone. */

extern S32 JetpackHover;

/* DoDir, for Twinsen, before Input is acted on: whether he flies one of the packs
   by the keys, and TimerProto. */
extern void JetHover_Steer(S32 flying, S32 protoTimer);
/* GereObjAnim, for Twinsen: whether this step's flight stays over the same spot.
   One answer for each JetHover_Steer. */
extern S32 JetHover_OnTheSpot(void);
/* A load: not hovering, and a key already down is no press. */
extern void JetHover_Reset(void);

/* The cfg key, the console cvar and the table, for the surfaces that serve every
   setting (CONFIG_FILE.CPP, CONSOLE_CMD.CPP), as RETAILFIX.H's are. */
extern void JetHover_ReadConfig(void);
extern void JetHover_WriteConfig(void);
extern void JetHover_RegisterCvars(void);
extern const T_SETTING *JetHover_Settings(S32 *count);

#endif /* JETHOVER_H */
