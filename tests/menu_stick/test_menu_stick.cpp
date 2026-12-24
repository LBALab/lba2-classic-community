/* One push of the left stick is one arrow in the new menu. The springs and leans here are those of an
 * Xbox pad, from a recording of a player on Controls and camera, whose values changed under them. */
#include "OPTIONS_STICK.H"

#include <cstdio>
#include <string>
#include <vector>

struct Shown {
    U32 ways, ms;
};
enum { POLL_MS = 8 };

/* The arrows pressed, in order: a letter each time the menu's direction changes to one. */
static std::string Pressed(MenuStick &s, const std::vector<Shown> &moves, U32 now = 1000) {
    std::string out;
    U32 was = s.way;
    for (const Shown &m : moves)
        for (U32 t = 0; t < m.ms; t += POLL_MS, now += POLL_MS) {
            const U32 way = MenuStick_Read(&s, m.ways, now);
            if (way && way != was)
                out += way == STICK_UP ? 'U' : way == STICK_DOWN ? 'D'
                                           : way == STICK_LEFT   ? 'L'
                                                                 : 'R';
            was = way;
        }
    return out;
}

static int failures;
static void Want(const char *what, const std::vector<Shown> &moves, const char *want, U32 now = 1000) {
    MenuStick s = {};
    const std::string got = Pressed(s, moves, now);
    if (got != want) {
        printf("FAIL %s: pressed '%s', want '%s'\n", what, got.c_str(), want);
        failures++;
    }
}

int main() {
    const U32 U = STICK_UP, D = STICK_DOWN, L = STICK_LEFT, R = STICK_RIGHT;
    Want("a push right that springs back past the centre", {{R, 280}, {L, 24}, {0, 400}}, "R");
    Want("the same, seen at the centre on the way", {{R, 280}, {0, 8}, {L, 24}, {0, 400}}, "R");
    Want("a push down that leans left as it is let go", {{D, 440}, {D | L, 24}, {0, 400}}, "D");
    Want("the lean alone, once down has gone", {{D, 440}, {D | L, 24}, {L, 16}, {0, 400}}, "D");
    Want("a lean in the middle of a push", {{D, 200}, {D | L, 24}, {D, 200}}, "D");
    Want("a spring that comes back to the push", {{R, 280}, {L, 24}, {R, 8}, {0, 400}}, "R");
    Want("a dip to the centre in a held push", {{R, 200}, {0, 8}, {R, 200}, {0, 80}}, "R");
    Want("a flick straight to the other side", {{R, 90}, {0, 16}, {L, 90}, {0, 80}}, "RL");
    Want("a push that wavers as it turns", {{R, 90}, {L, 24}, {U | L, 16}, {L, 24}, {U | L, 24}, {0, 80}}, "RL");
    Want("two pushes the same way", {{R, 80}, {0, 80}, {R, 80}, {0, 80}}, "RR");
    Want("a push back the other way", {{R, 80}, {0, 80}, {L, 80}, {0, 80}}, "RL");
    Want("rolled round without the centre, and held there", {{D, 200}, {D | R, 40}, {R, 300}, {0, 80}}, "DR");
    Want("a push between two directions", {{D | R, 300}, {0, 80}}, "D");
    Want("across the clock's wrap", {{R, 280}, {L, 24}, {0, 80}, {U, 80}}, "RU", 0xFFFFFF00u);
    MenuStick s;
    MenuStick_Reset(&s, D);
    if (Pressed(s, {{D, 300}, {L, 24}, {0, 80}, {U, 80}}) != "U") {
        printf("FAIL a push from before the menu opened: it pressed, or the next one did not\n");
        failures++;
    }
    return failures != 0;
}
