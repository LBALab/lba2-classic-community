#ifndef OPTIONS_STICK_H
#define OPTIONS_STICK_H

// The left stick as the new menu's arrows: one push is one direction.
//
// A stick let go springs past its centre, and leans to a side on the way there. Taken as arrows
// those are presses: a value stepped right went back left, and a push down changed the value of the
// row it came to. So the direction a push began with is the only one until the stick has rested at
// the centre, or has been held another way long enough that it is no spring.

#include <SYSTEM/ADELINE_TYPES.H>

enum {
    STICK_UP = 1 << 0,
    STICK_DOWN = 1 << 1,
    STICK_LEFT = 1 << 2,
    STICK_RIGHT = 1 << 3
};

// An Xbox pad's springs and leans were recorded at 8 to 17 ms, its player's shortest push at 91.
enum { STICK_REST_MS = 40,   // at the centre this long, the push is over
       STICK_TURN_MS = 50 }; // held another way this long, it is a push of its own

struct MenuStick {
    U32 way;      // the direction this push is, 0 with none
    bool strayed; // the stick shows something else now: a spring, or the push's end
    bool centred; // that is the centre, not another direction
    U32 since;    // when it began to
};

// The one direction the stick means now (0: none), from the directions it shows and the time.
// While it strays the push goes on, so its coming back is no new press; it is not to repeat
// meanwhile (MenuStick::strayed).
U32 MenuStick_Read(MenuStick *stick, U32 shows, U32 nowMs);

// The menu opens with the stick showing this: the push it is part of is not the menu's.
void MenuStick_Reset(MenuStick *stick, U32 shows);

#endif
