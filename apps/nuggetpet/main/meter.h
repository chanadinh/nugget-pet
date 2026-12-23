/* The five output lights of a Maestro on the Orca connector: a music meter while the radio plays,
 * else her hearts; they run back and forth with the alarm. Without a Maestro nothing shows. */
#ifndef NUGGETPET_METER_H
#define NUGGETPET_METER_H
#include <stdbool.h>
#include <stdint.h>
enum { METER_OFF, METER_HEARTS, METER_MUSIC, METER_ALARM };
unsigned meter_lights(int what, unsigned value, uint32_t now);     /* every 20 ms; hearts 0 to 5 or loudness 0 to 255; one bit a light, the first is bit 0 */
void meter_show(int what, unsigned value, uint32_t now);           /* the same, on the pins */
void meter_rest(void);                   /* the pins as they are without a meter */
#endif
