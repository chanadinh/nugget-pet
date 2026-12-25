#include "moments.h"
#include "note_link.h"

part_t part_of_day(bool known, unsigned hour) {
    return !known || hour > 23u ? PART_NONE : hour < 5u || hour >= 20u ? PART_NIGHT : hour < 10u ? PART_MORNING : hour < 17u ? PART_DAY : PART_EVENING;
}

moment_t moment_pick(bool known, unsigned hour, unsigned sky, bool gift, moment_t last, uint32_t dice) {
    uint8_t from[12];
    unsigned n = 0;
#define MAYBE(what, times) for (unsigned i = 0; what != last && i < (times); i++) from[n++] = what
    MAYBE(MOMENT_FLOWER, 1u);
    MAYBE(MOMENT_DANCE, 1u);
    MAYBE(MOMENT_VISITOR, 1u);
    if (gift) MAYBE(MOMENT_GIFT, 1u);
    if (known && hour <= 23u && (hour >= 22u || hour < 5u)) MAYBE(MOMENT_YAWN, 3u);       /* it is late */
    if (sky == SKY_RAIN || sky == SKY_STORM) MAYBE(MOMENT_RAIN, 3u);
    if (sky == SKY_SNOW) MAYBE(MOMENT_SNOW, 3u);
#undef MAYBE
    return (moment_t)from[dice % n];     /* at least two of the first three are always there */
}

uint32_t moment_wait(uint32_t dice) { return MOMENT_SOONEST + dice % (MOMENT_LATEST - MOMENT_SOONEST + 1u); }
