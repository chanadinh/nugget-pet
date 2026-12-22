/* Unpacks a voice clip (IMA ADPCM, four bits a sample). Plain C with no hardware. */
#ifndef CLIP_H
#define CLIP_H
#include "voice.h"
unsigned clip_unpack(const clip_t *c, int16_t *out, unsigned cap);     /* returns the number of samples */
#endif
