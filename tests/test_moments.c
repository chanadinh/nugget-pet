/* The time of day, and what the pet does by itself. */
#include "moments.h"
#include "note_link.h"
#include "test_util.h"

static void test_parts_of_the_day(void) {
    static const part_t want[24] = { 4, 4, 4, 4, 4, 1, 1, 1, 1, 1, 2, 2, 2, 2, 2, 2, 2, 3, 3, 3, 4, 4, 4, 4 };
    for (unsigned h = 0; h < 24u; h++) ASSERT_EQ(part_of_day(true, h), want[h]);
    ASSERT_EQ(part_of_day(false, 12), PART_NONE);
    ASSERT_EQ(part_of_day(true, 24), PART_NONE);
}

static unsigned seen(bool known, unsigned hour, unsigned sky, bool gift, moment_t last) {      /* one bit for each that can come */
    unsigned bits = 0;
    for (uint32_t dice = 0; dice < 5000u; dice++) bits |= 1u << moment_pick(known, hour, sky, gift, last, dice);
    return bits;
}
#define BIT(m) (1u << (m))
#define USUAL (BIT(MOMENT_FLOWER) | BIT(MOMENT_DANCE) | BIT(MOMENT_VISITOR))

static void test_what_can_come(void) {
    ASSERT_EQ(seen(true, 12, 0, false, MOMENT_NONE), USUAL);
    ASSERT_EQ(seen(true, 12, 0, true, MOMENT_NONE), USUAL | BIT(MOMENT_GIFT));
    ASSERT_EQ(seen(true, 23, 0, false, MOMENT_NONE), USUAL | BIT(MOMENT_YAWN));
    ASSERT_EQ(seen(true, 21, 0, false, MOMENT_NONE), USUAL);                     /* not late yet */
    ASSERT_EQ(seen(false, 0, 0, false, MOMENT_NONE), USUAL);                     /* no idea how late it is */
    ASSERT_EQ(seen(true, 12, SKY_RAIN, false, MOMENT_NONE), USUAL | BIT(MOMENT_RAIN));
    ASSERT_EQ(seen(true, 12, SKY_STORM, false, MOMENT_NONE), USUAL | BIT(MOMENT_RAIN));
    ASSERT_EQ(seen(true, 12, SKY_SNOW, false, MOMENT_NONE), USUAL | BIT(MOMENT_SNOW));
}

static void test_never_twice_in_a_row(void) {
    for (int last = 0; last < MOMENTS; last++)
        for (unsigned hour = 0; hour < 24u; hour++)
            for (unsigned sky = 0; sky <= SKY_STORM; sky++) {
                const unsigned bits = seen(true, hour, sky, true, (moment_t)last);
                ASSERT_TRUE(bits && !(bits & 1u) && bits < BIT(MOMENTS) && (!last || !(bits & BIT(last))));
            }
}

static void test_the_wait(void) {
    ASSERT_EQ(moment_wait(0), MOMENT_SOONEST);
    for (uint32_t d = 1; d; d = d * 3u + (d < 1000000000u ? 1u : 0u)) {
        const uint32_t w = moment_wait(d);
        ASSERT_TRUE(w >= MOMENT_SOONEST && w <= MOMENT_LATEST);
        if (d > 1400000000u) break;
    }
}

int main(void) {
    test_parts_of_the_day();
    test_what_can_come();
    test_never_twice_in_a_row();
    test_the_wait();
    TEST_RETURN();
}
