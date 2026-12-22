/* Listens for the outdoor thermometer in the background and tells the display. */
#ifndef NUGGETPET_WEATHER_H
#define NUGGETPET_WEATHER_H
#include <stdbool.h>
#include <stdint.h>
void weather_poll(uint32_t now);         /* call all the time */
void weather_pause(void);                /* before using the radios for anything else; it starts again by itself */
void weather_say(void);                  /* what was heard, on the USB port */
void weather_pretend(int tenths, unsigned humidity);     /* shows a made-up reading for 20 s, to check the screen */
#endif
