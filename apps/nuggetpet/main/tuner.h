/* Internet radio: MP3 from the Wi-Fi module in, samples to the display out. */
#ifndef NUGGETPET_TUNER_H
#define NUGGETPET_TUNER_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
bool tuner_start(void);                  /* false: no memory */
void tuner_stop(void);
void tuner_flush(void);                  /* another station: forget what is waiting */
bool tuner_on(void);
uint32_t tuner_allowed(void);            /* bytes the module may have sent since the start */
uint32_t tuner_eaten(void);              /* bytes that have been played, or nearly */
void tuner_bytes(const uint8_t *data, unsigned count);
void tuner_want(const uint8_t *m);       /* the display's MSG_WANT */
void tuner_jack(bool jack, int volume);  /* play on the I2S board (jack.h) instead of the display's speaker */
bool tuner_poll(void);                   /* decodes at most one frame; false: the display wants it off */
void tuner_say(void);
#endif
