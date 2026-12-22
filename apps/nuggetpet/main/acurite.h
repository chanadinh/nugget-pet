/* Reads the messages of an AcuRite 592TXR / 06002M outdoor thermometer from the
 * lengths of the radio pulses. Plain C with no hardware, so it can be tested on
 * a computer. Format: rtl_433's acurite.c.
 *
 * A message is four long "sync" pulses (about 620 us) and then 56 bits, each a
 * pulse of about 220 us (0) or 408 us (1). The sensor sends it three times. */
#ifndef NUGGETPET_ACURITE_H
#define NUGGETPET_ACURITE_H
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint16_t id;                 /* 14 bits, made up by the sensor when its batteries go in */
    int16_t tenths;              /* tenths of a degree Celsius */
    uint8_t humidity;            /* percent, 127 when the sensor has none */
    bool battery_low;
} acurite_t;

typedef struct { uint8_t bytes[7], bits, sync; } acurite_rx_t;

bool acurite_check(const uint8_t bytes[7], acurite_t *out);
/* Call at every change: was the signal on, and for how long. True when that completed a message. */
bool acurite_edge(acurite_rx_t *rx, bool was_on, uint32_t us, acurite_t *out);
#endif
