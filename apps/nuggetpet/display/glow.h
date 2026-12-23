/* The lights while the radio plays: a hard flash on a beat, from one half of them to the other. */
#ifndef NUGGETPET_GLOW_H
#define NUGGETPET_GLOW_H
#define GLOW_MOST 300u
void glow_step(unsigned loudness);       /* every 20 ms, 0 to 255 */
unsigned glow_level(unsigned light);     /* 0 to GLOW_MOST; even lights and odd ones take turns */
#endif
