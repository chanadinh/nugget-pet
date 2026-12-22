/* Listening only, for finding out what the antennas pick up. Never transmits. */
#ifndef NUGGETPET_RADIO_H
#define NUGGETPET_RADIO_H
#include <stdbool.h>
#include <stdint.h>
bool radio_listen(unsigned radio, uint32_t hz);          /* raw on-off signal on its pin from now on */
unsigned radio_pin(unsigned radio);
int radio_level(unsigned radio);                         /* dBm */
void radio_levels(void);                 /* signal strength on the usual bands, about 20 s */
void radio_sweep(unsigned seconds);      /* anything new between 300-348 and 387-464 MHz? */
void radio_hear(unsigned radio, uint32_t hz, unsigned seconds);  /* prints on-off keyed bursts */
#endif
