/* The daily alarm: when it is due. Plain C with no hardware, so it can be tested on a computer. */
#ifndef ALARM_H
#define ALARM_H
#include <stdbool.h>
#include <stdint.h>
typedef struct { uint8_t on, hour, min, spare; } alarm_t;
bool alarm_valid(const alarm_t *a);
void alarm_restart(void);                        /* after changing it: only times still to come count */
bool alarm_due(const alarm_t *a, int hour, int min);      /* call often; true once when its minute comes */
void alarm_step(alarm_t *a, int hours, int minutes);      /* minutes do not carry into the hour */
#endif
