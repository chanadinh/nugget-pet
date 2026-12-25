/* The time of day, and the little things the pet does by itself. Plain C with no hardware. */
#ifndef MOMENTS_H
#define MOMENTS_H
#include <stdbool.h>
#include <stdint.h>
typedef enum { PART_NONE, PART_MORNING, PART_DAY, PART_EVENING, PART_NIGHT } part_t;      /* none: the time is not known */
part_t part_of_day(bool known, unsigned hour);
typedef enum { MOMENT_NONE, MOMENT_FLOWER, MOMENT_DANCE, MOMENT_VISITOR, MOMENT_GIFT, MOMENT_YAWN, MOMENT_RAIN, MOMENT_SNOW, MOMENTS } moment_t;
/* What to do now; never the same twice in a row. sky: SKY_* or 0. gift: it has not brought one today. */
moment_t moment_pick(bool known, unsigned hour, unsigned sky, bool gift, moment_t last, uint32_t dice);
#define MOMENT_SOONEST 180000u           /* 3 to 8 minutes between them */
#define MOMENT_LATEST  480000u
uint32_t moment_wait(uint32_t dice);     /* milliseconds */
#endif
