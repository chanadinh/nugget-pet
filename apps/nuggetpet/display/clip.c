#include "clip.h"

static const int16_t steps[89] = {
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767
};

unsigned clip_unpack(const clip_t *c, int16_t *out, unsigned cap) {
    const unsigned n = c->samples < cap ? c->samples : cap;
    int value = 0, index = 0;
    for (unsigned i = 0; i < n; i++) {
        const unsigned code = i & 1u ? c->packed[i >> 1] >> 4 : c->packed[i >> 1] & 15u;
        const int step = steps[index];
        int change = step >> 3;
        if (code & 4u) change += step;
        if (code & 2u) change += step >> 1;
        if (code & 1u) change += step >> 2;
        value = code & 8u ? value - change : value + change;
        value = value > 32767 ? 32767 : value < -32768 ? -32768 : value;
        index += code & 4u ? 2 * (int)(code & 7u) - 6 : -1;
        index = index < 0 ? 0 : index > 88 ? 88 : index;
        out[i] = (int16_t)value;
    }
    return n;
}
