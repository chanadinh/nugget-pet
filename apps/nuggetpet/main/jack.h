/* Stereo sound on the Orca connector for an I2S board: 13 data, 14 bit clock, 15 left/right
 * clock (low: left), 16 bits a side, no master clock. */
#ifndef NUGGETPET_JACK_H
#define NUGGETPET_JACK_H
#include <stdbool.h>
#include <stdint.h>
#define JACK_RING 8192u                  /* moments (left and right), 0.19 s at 44.1 kHz */
bool jack_start(unsigned rate);          /* also when it is on at another rate; false: no hardware left */
void jack_stop(void);                    /* the pins go back to resting */
bool jack_on(void);
unsigned jack_rate(void);
unsigned jack_room(void);                /* moments that jack_put() may take now */
void jack_put(const int16_t *pcm, unsigned count, unsigned sides, unsigned twice, int volume);     /* volume 0 to 10; each moment `twice` times */
void jack_poll(void);                    /* often: silence instead of old sound when the music stops coming */
unsigned jack_gaps(void);
unsigned jack_loudness(void);            /* of what is playing right now, 0 to 255, before the volume */
void jack_test(void);                    /* two seconds of a quiet tone, and what the pins really do */
#endif
