/* Without clips: the Princess chirps. gen_princess.py makes her a voice on a Mac, in princess.c;
 * that voice is not included, because the Mac's voices may not be passed on. */
#include "princess.h"
const clip_t princess_clip[2][SAY_COUNT][PRINCESS_MOST];
const uint8_t princess_count[2][SAY_COUNT];
const clip_t princess_signal[2][2];
