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

static void test_a_day_together_counts_once(void) {
    grow_t g = { 0 };
    ASSERT_TRUE(grow_day(&g, 9000) && g.days == 1);
    ASSERT_TRUE(!grow_day(&g, 9000) && g.days == 1);
    ASSERT_TRUE(grow_day(&g, 20000) && g.days == 2);                /* years switched off are one day */
}

static void test_levels_have_a_daily_limit(void) {
    level_t l = { 0 };
    unsigned ups = 0;
    ASSERT_EQ(level_now(&l), 1);
    for (int i = 0; i < 500; i++) ups += level_earn(&l, EARN_HUG, 9000);
    ASSERT_EQ(l.points, LEVEL_A_DAY);
    ASSERT_EQ(ups, 2);
    ASSERT_TRUE(level_full(&l, 9000) && !level_full(&l, 9001));      /* a new day, and it can earn again */
    (void)level_earn(&l, EARN_FEED, 9001);
    ASSERT_EQ(l.points, LEVEL_A_DAY + EARN_FEED);
}

static void test_it_grows_up_with_its_level(void) {
    level_t l = { 0 };
    uint16_t child = 0, grown = 0;
    for (uint16_t d = 1; d < 3000; d++) {
        (void)level_earn(&l, 1000, d);
        if (!child && level_age(&l) == AGE_CHILD) child = d;
        if (!grown && level_age(&l) == AGE_GROWN) grown = d;
    }
    ASSERT_EQ(child, 2);
    ASSERT_EQ(grown, 5);
    ASSERT_EQ(level_now(&l), LEVEL_MOST);
    ASSERT_EQ(level_part(&l), 100);
}

static void test_a_pet_from_before_levels_keeps_its_age(void) {
    level_t l;
    level_from_days(&l, &(grow_t){ .days = 1 });
    ASSERT_EQ(level_age(&l), AGE_BABY);
    level_from_days(&l, &(grow_t){ .days = 4 });
    ASSERT_EQ(level_now(&l), LEVEL_CHILD);
    level_from_days(&l, &(grow_t){ .days = 12 });
    ASSERT_EQ(level_now(&l), LEVEL_GROWN);
}

static void test_every_outfit_comes_once(void) {
    int got[OUTFITS] = { 0 };
    for (int l = 2; l <= LEVEL_MOST; l++) got[outfit_new(l - 1, l)]++;
    for (int i = OUTFIT_NONE + 1; i < OUTFITS; i++) {
        ASSERT_EQ(got[i], 1);
        ASSERT_TRUE(outfit_level(i) != LEVEL_CHILD && outfit_level(i) != LEVEL_GROWN);    /* it evolves then */
    }
    ASSERT_EQ(outfit_new(1, LEVEL_MOST), OUTFIT_CROWN);          /* several at once: the last one */
    int o = OUTFIT_NONE, seen = 0, rarity = 0;
    while ((o = outfit_next(o, 1)) != OUTFIT_NONE && seen < 1000) {     /* rarer ones come later */
        ASSERT_TRUE((int)outfit_rarity(o) >= rarity);
        rarity = (int)outfit_rarity(o);
        seen++;
    }
    ASSERT_EQ(seen, OUTFITS - 1);
}

static void test_a_new_pet_has_no_outfit(void) {
    pet_t p;
    pet_new(&p);
    life_t l = { .wear = OUTFIT_CROWN };
    ASSERT_TRUE(life_valid(&l));
    life_again(&l, &p, 0);
    ASSERT_EQ(l.wear, OUTFIT_NONE);
    l.wear = OUTFITS;
    ASSERT_TRUE(!life_valid(&l));
}

int main(void) {
    test_needs_run_down_over_hours();
    test_left_alone_it_gets_sick_then_dies();
    test_one_visit_a_day_is_enough();
    test_care_makes_it_better();
    test_switched_off_it_never_dies();
    test_a_new_one_keeps_the_settings();
    test_a_day_together_counts_once();
    test_levels_have_a_daily_limit();
    test_it_grows_up_with_its_level();
    test_a_pet_from_before_levels_keeps_its_age();
    test_every_outfit_comes_once();
    test_a_new_pet_has_no_outfit();
    TEST_RETURN();
}
