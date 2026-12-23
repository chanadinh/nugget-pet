#ifndef BATTERY_H
#define BATTERY_H
#include <stdbool.h>
#include <stdint.h>
/* Estimated charge, 0..100, from the voltage of a resting single lithium cell. */
int battery_percent(int millivolts);


/* What learn.c found: millivolts from empty to full in steps of 5 %, or null; and what the radio takes off. */
#define BATTERY_STEPS 20
extern const uint16_t *battery_learned;
extern int battery_lift;
/* What the screen shows. Start with { .percent = -1 }: no number yet. */
typedef struct { int percent, mv, missed, blank, low; bool charging; } battery_t;
#define BATTERY_BLANK 2304               /* what the charger says before its first measurement */
/* One look at the charger. ok: it answered; mv: the cell; ma: into the cell. An empty cell is 0,
 * never "unknown": only a charger that stays silent for a minute takes the number away. */
void battery_look(battery_t *b, bool ok, int mv, int ma, bool charging, bool full);
/* True once the cell is empty: four readings in a row below 3 V, with nothing plugged in. */
#define BATTERY_EMPTY 3000
bool battery_empty(battery_t *b, bool ok, int mv, bool plugged);
#endif
