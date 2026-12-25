/* Counting steps: walking counts, single bumps and shaking do not. */
#include <math.h>
#include "steps.h"
#include "test_util.h"

static int shaken(float each_ms, float mg, int ms) {
    walk_t w = { 0 };
    int n = 0;
    for (int t = 0; t < ms; t += 20) {
        const int32_t pull[3] = { 0, 0, (int32_t)(1000.0f + mg * sinf(6.2831853f * (float)t / each_ms)) };
        n += walk_step(&w, pull, 1000u + (uint32_t)t);
    }
    return n;
}

static void test_walking_counts(void) {
    const int n = shaken(550.0f, 200.0f, 55000);                    /* 100 steps */
    ASSERT_TRUE(n >= 96 && n <= 101);
}

static void test_the_rest_does_not(void) {
    ASSERT_EQ(shaken(550.0f, 5.0f, 55000), 0);                      /* lying still */
    ASSERT_EQ(shaken(550.0f, 200.0f, 2500), 0);                     /* too few in a row */
    ASSERT_EQ(shaken(120.0f, 400.0f, 20000), 0);                    /* shaking */
}

static void test_a_new_day_starts_at_nothing(void) {
    steps_t s;
    steps_new(&s);
    ASSERT_TRUE(steps_valid(&s));
    steps_day(&s, 9000);
    ASSERT_EQ(steps_add(&s, 400).points, 400 / STEPS_POINT);
    steps_day(&s, 9001);
    ASSERT_EQ(s.today, 0);
    ASSERT_EQ(s.past[0], 400);
    ASSERT_EQ(s.total, 400);
}

static void test_the_goal_is_told_once(void) {
    steps_t s;
    steps_new(&s);
    steps_day(&s, 9000);
    ASSERT_TRUE(!steps_add(&s, s.goal - 1u).goal);
    ASSERT_TRUE(steps_add(&s, 1).goal);
    ASSERT_TRUE(!steps_add(&s, 1).goal);
}

int main(void) {
    test_walking_counts();
    test_the_rest_does_not();
    test_a_new_day_starts_at_nothing();
    test_the_goal_is_told_once();
    TEST_RETURN();
}
