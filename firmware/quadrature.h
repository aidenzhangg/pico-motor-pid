// quadrature.h - The decoding rule for A/B encoder signals. No hardware calls,
// so it can be unit tested on a laptop.

#ifndef QUADRATURE_H
#define QUADRATURE_H

#include <stdint.h>

#define QUAD_INVALID 2   // A and B changed at once: an edge was missed

// Old and new state are A*2 + B (0..3). Returns +1, -1, 0 (no change) or
// QUAD_INVALID. Forward order: 0 -> 2 -> 3 -> 1 -> 0.
static inline int8_t quadrature_step(uint8_t old_state, uint8_t new_state) {
    static const int8_t STEP[4][4] = {
        //  to:          0             1             2             3
        {            0,           -1,           +1, QUAD_INVALID },   // from 0
        {           +1,            0, QUAD_INVALID,           -1 },   // from 1
        {           -1, QUAD_INVALID,            0,           +1 },   // from 2
        { QUAD_INVALID,           +1,           -1,            0 },   // from 3
    };
    return STEP[old_state & 3u][new_state & 3u];
}

#endif // QUADRATURE_H
