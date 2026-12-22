/* Live music from the main processor (its tuner.c), played as it arrives. */
#ifndef NUGGETPET_MUSIC_H
#define NUGGETPET_MUSIC_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#define MUSIC_RING 16384u                /* samples, a power of two: 0.37 s at 44.1 kHz */

/* `space` must hold two rings; it is borrowed while music_on(). */
void music_init(int16_t *space, size_t bytes);
void music_data(const uint8_t *m, size_t length, int volume);    /* MSG_MUSIC */
void music_poll(uint32_t now);
void music_stop(void);                   /* something else needs the speaker; that radio stays off */
bool music_on(void);
unsigned music_gaps(void);
unsigned music_loudness(void);           /* of what is playing right now, 0 to 255 */
#endif
