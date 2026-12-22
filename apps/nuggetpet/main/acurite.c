#include "acurite.h"

bool acurite_check(const uint8_t b[7], acurite_t *out) {
    uint8_t sum = 0, odd = 0;
    for (int i = 0; i < 6; i++) sum = (uint8_t)(sum + b[i]);
    for (int i = 2; i < 6; i++) odd ^= b[i];
    odd ^= (uint8_t)(odd >> 4); odd ^= (uint8_t)(odd >> 2); odd ^= (uint8_t)(odd >> 1);
    if (sum != b[6] || (odd & 1u) || (b[2] & 0x3Fu) != 0x04u) return false;
    const int tenths = ((b[4] & 0x7F) << 7 | (b[5] & 0x7F)) - 1000;
    const uint8_t humidity = b[3] & 0x7Fu;
    if (tenths < -400 || tenths > 700 || (humidity > 100u && humidity != 127u)) return false;
    *out = (acurite_t){ .id = (uint16_t)((b[0] & 0x3F) << 8 | b[1]), .tenths = (int16_t)tenths,
                        .humidity = humidity, .battery_low = !(b[2] & 0x40u) };
    return true;
}

bool acurite_edge(acurite_rx_t *rx, bool was_on, uint32_t us, acurite_t *out) {
    if (!was_on) {                                   /* a gap: 204, 392 or, in the sync, 596 us */
        if (us < 90u || us > 800u) rx->sync = rx->bits = 0;
        return false;
    }
    if (us >= 514u && us < 800u) {                   /* sync pulse */
        rx->bits = 0;
        if (rx->sync < 4u) rx->sync++;
        return false;
    }
    if (us < 100u || us >= 800u || rx->sync < 2u) {  /* noise, or a message that began without us */
        rx->sync = rx->bits = 0;
        return false;
    }
    const unsigned at = rx->bits++;
    rx->bytes[at / 8u] = (uint8_t)(rx->bytes[at / 8u] << 1 | (us >= 314u));
    if (rx->bits < 56u) return false;
    rx->sync = rx->bits = 0;
    return acurite_check(rx->bytes, out);
}
