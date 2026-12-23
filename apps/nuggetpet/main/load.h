/* Where the main processor's time goes, for the stats page on the display. */
#ifndef NUGGETPET_LOAD_H
#define NUGGETPET_LOAD_H
#include <stdbool.h>
#include <stdint.h>
enum { LOAD_WIFI, LOAD_RADIO, LOAD_WEATHER, LOAD_IDLE, LOAD_KINDS };
void load_spent(int kind);               /* the time since the last call went to this */
bool load_second(uint8_t *stats, bool module, unsigned phones, bool radio);   /* once a second: fills in MSG_STATS */
#endif
