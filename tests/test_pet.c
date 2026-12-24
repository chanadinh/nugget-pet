/* Host tests for the nugget pet's needs, and its getting sick, dying and starting again. */
#include "pet.h"
#include "test_util.h"
#include <stdbool.h>

#define HOUR 3600u

static void test_needs_run_down_over_hours(void) {
    pet_t p;
    uint32_t hungry = 0, bored = 0;
    pet_new(&p);
    p.full = p.fun = p.rest = 100;
    for (uint32_t s = 1; s < 10u * HOUR; s++) {
        pet_second(&p, s);
        if (!hungry && p.full < 30) hungry = s;
        if (!bored && p.fun < 30) bored = s;
    }
    ASSERT_TRUE(hungry > 4u * HOUR && hungry < 6u * HOUR);
    ASSERT_TRUE(bored > 3u * HOUR && bored < 5u * HOUR);
    ASSERT_TRUE(p.full >= 10 && p.fun >= 10);
}

static void test_left_alone_it_gets_sick_then_dies(void) {
    pet_t p;
    life_t l = { 0 };
    uint32_t sick = 0, dead = 0;
    pet_new(&p);
    p.full = p.fun = p.rest = 100;
    for (uint32_t s = 1; s < 80u * HOUR && !dead; s++) {
        pet_second(&p, s);
        if (s % 60u) continue;
        const life_event_t e = life_minute(&l, &p);
        if (e == LIFE_SICK) sick = s;
        if (e == LIFE_DIED) dead = s;
    }
    ASSERT_TRUE(sick > 27u * HOUR && sick < 32u * HOUR);
    ASSERT_TRUE(dead >= sick + 24u * HOUR && dead < sick + 26u * HOUR);
    ASSERT_TRUE(life_valid(&l) && l.dead && !l.sick);
}

static void test_one_visit_a_day_is_enough(void) {
    pet_t p;
    life_t l = { 0 };
    unsigned events = 0;
    pet_new(&p);
    for (uint32_t s = 1; s < 60u * 24u * HOUR; s++) {
        pet_second(&p, s);
        if (s % 60u == 0 && life_minute(&l, &p) != LIFE_SAME) events++;
        if (s % (24u * HOUR) == 0)
            for (int k = 0; k < 6; k++) (void)life_care(&l, &p, pet_do(&p, k < 3 ? DO_FEED : DO_PLAY));
    }
    ASSERT_EQ(events, 0);
}

static void test_care_makes_it_better(void) {
    pet_t p;
    life_t l = { .sick = 1 };
    int n = 0;
    pet_new(&p);
    p.full = p.fun = 10;
    while (l.sick && n < 20) { (void)life_care(&l, &p, pet_do(&p, n % 2 ? DO_HUG : DO_FEED)); n++; }
    ASSERT_EQ(n, 4);
    l = (life_t){ .sick = 1 };                            /* hugs alone do not help a hungry one */
    p.full = 10;
    for (n = 0; n < 9; n++) (void)life_care(&l, &p, pet_do(&p, DO_HUG));
    ASSERT_TRUE(l.sick);
}

static void test_switched_off_it_never_dies(void) {
    pet_t p;
    life_t l = { 0 };
    pet_new(&p);
    p.full = 100;
    ASSERT_TRUE(!pet_away(&p, 8u * 60u));
    ASSERT_EQ(p.full, 40);
    ASSERT_TRUE(pet_away(&p, 4000000u));
    ASSERT_EQ(p.full, 25);
    life_away(&l, LIFE_AWAY - 1u);
    ASSERT_TRUE(!l.sick);
    life_away(&l, 4000000u);
    ASSERT_TRUE(l.sick && !l.dead);
}

static void test_a_new_one_keeps_the_settings(void) {
    pet_t p;
    life_t l = { .dead = 1 };
    pet_new(&p);
    p.love = 70; p.volume = 7; p.nugget = 1; p.english = 1; p.light = 2; p.next_note = 3;
    life_again(&l, &p, 1234u);
    ASSERT_EQ(p.love, 0);
    ASSERT_EQ(p.volume, 7);
    ASSERT_TRUE(p.nugget && p.english && p.light == 2 && p.next_note == 3);
    ASSERT_TRUE(!l.dead && l.born == 1234u && pet_valid(&p) && life_valid(&l));
}

static void test_it_grows_up_with_the_days(void) {
    grow_t g = { 0 };
    bool older;
    ASSERT_TRUE(grow_day(&g, 9000, &older) && !older && g.days == 1);
    ASSERT_TRUE(!grow_day(&g, 9000, &older) && g.days == 1);        /* the same day */
    ASSERT_EQ(grow_age(&g), AGE_BABY);
    for (uint16_t d = 9001; d < 9020; d++) {
        (void)grow_day(&g, d, &older);
        ASSERT_EQ(older, g.days == AGE_CHILD_DAY || g.days == AGE_GROWN_DAY);
    }
    ASSERT_EQ(grow_age(&g), AGE_GROWN);
    ASSERT_EQ(g.days, 20);
    (void)grow_day(&g, 20000, &older);                              /* years switched off are one day */
    ASSERT_EQ(g.days, 21);
}

int main(void) {
    test_needs_run_down_over_hours();
    test_left_alone_it_gets_sick_then_dies();
    test_one_visit_a_day_is_enough();
    test_care_makes_it_better();
    test_switched_off_it_never_dies();
    test_a_new_one_keeps_the_settings();
    test_it_grows_up_with_the_days();
    TEST_RETURN();
}
