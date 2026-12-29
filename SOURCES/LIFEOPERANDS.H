#ifndef LIFEOPERANDS_H
#define LIFEOPERANDS_H

#include "COMMON.H" /* MOVE_FOLLOW, ... */

/* How many operand bytes follow the move in LM_SET_DIR and LM_SET_DIR_OBJ: the object
 * to follow, or the track point to circle. AdjustDirObject (GERELIFE.CPP) reads them as
 * it starts the move, so an interpreter that doesn't start it has to step over them.
 * Free of engine state: a host test covers it. */
static inline S32 LifeOperands_AfterMove(S32 move) {
    switch (move) {
    case MOVE_FOLLOW:
    case MOVE_SAME_XZ:
    case MOVE_SAME_XZ_BETA:
    case MOVE_CIRCLE:
    case MOVE_CIRCLE2:
        return 1;
    default:
        return 0;
    }
}

#endif /* LIFEOPERANDS_H */
