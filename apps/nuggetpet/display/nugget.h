/* The nugget's own voice: little chirps, hums and squeaks made up on the spot,
 * so they take no room. Plain C with no hardware. */
#ifndef NUGGET_H
#define NUGGET_H
#include <stdint.h>
#include "voice.h"
extern const uint8_t nugget_count[SAY_COUNT];            /* how many different ones there are */
/* Fills `out` (8000 Hz) and returns the number of samples. `mood` shifts the pitch a little. */
unsigned nugget_sound(say_t what, unsigned which, uint32_t mood, int16_t *out, unsigned cap);
#endif
