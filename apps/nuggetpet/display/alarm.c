#include "alarm.h"

#define DAY 1440
#define LATE 10                                  /* minutes: something else kept us busy, still ring */
static int last = -1;

bool alarm_valid(const alarm_t *a) { return a->on <= 1u && a->hour < 24u && a->min < 60u && a->spare == 0u; }

void alarm_restart(void) { last = -1; }

bool alarm_due(const alarm_t *a, int hour, int min) {
    const int now = hour * 60 + min, from = last;
    last = now;
    if (!a->on || from < 0) return false;
    const int went = (now - from + DAY) % DAY, until = (a->hour * 60 + a->min - from + DAY) % DAY;
    return went <= LATE && until > 0 && until <= went;      /* a bigger jump is the clock being set */
}

void alarm_step(alarm_t *a, int hours, int minutes) {
    a->hour = (uint8_t)((a->hour + hours) % 24);
    a->min = (uint8_t)((a->min + minutes) % 60);
}
