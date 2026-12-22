#include "pet.h"

static void add(uint8_t *v, int by, int top) {
    int n = *v + by;
    *v = (uint8_t)(n < 0 ? 0 : n > top ? top : n);
}

void pet_new(pet_t *p) {
    *p = (pet_t){ .full = 60, .fun = 70, .rest = 90, .love = 0, .volume = 3 };
}

bool pet_valid(const pet_t *p) {
    return p->full <= 100 && p->fun <= 100 && p->rest <= 100 && p->love <= PET_LOVE_FULL &&
           p->next_note < PET_NOTES && p->asleep <= 1 && p->volume <= 10 && p->light <= 4 && p->spare == 0;
}

void pet_second(pet_t *p, uint32_t s) {
    if (p->asleep) {
        if (s % 3u == 0) add(&p->rest, 1, 100);
        if (s % 60u == 0) add(&p->full, -1, 100);
        if (p->rest >= 100) p->asleep = 0;                /* wakes up by itself */
        return;
    }
    if (s % 20u == 0) add(&p->full, -1, 100);
    if (s % 16u == 0) add(&p->fun, -1, 100);
    if (s % 30u == 0) add(&p->rest, -1, 100);
    if (s % 60u == 0 && pet_mood(p) == MOOD_HAPPY) add(&p->love, 1, PET_LOVE_FULL);
    if (p->rest == 0) p->asleep = 1;
}

mood_t pet_mood(const pet_t *p) {
    if (p->asleep)     return MOOD_ASLEEP;
    if (p->rest < 20)  return MOOD_SLEEPY;
    if (p->full < 30)  return MOOD_HUNGRY;
    if (p->fun < 30)   return MOOD_SULKY;
    return MOOD_HAPPY;
}

result_t pet_do(pet_t *p, action_t a) {
    if (p->asleep) {                                      /* any care wakes it */
        p->asleep = 0;
        return DID_WAKE;
    }
    switch (a) {
    case DO_FEED:
        if (p->full >= 90) return NOT_HUNGRY;
        add(&p->full, 25, 100);
        add(&p->love, 6, PET_LOVE_FULL);
        return DID_EAT;
    case DO_HUG:
        add(&p->love, p->fun < 95 ? 4 : 1, PET_LOVE_FULL); /* less for endless hugs */
        add(&p->fun, 12, 100);
        return DID_HUG;
    case DO_PLAY:
        if (p->rest < 15) return TOO_TIRED;
        add(&p->fun, 25, 100);
        add(&p->rest, -8, 100);
        add(&p->full, -5, 100);
        add(&p->love, 5, PET_LOVE_FULL);
        return DID_PLAY;
    case DO_SLEEP:
        p->asleep = 1;
        return DID_SLEEP;
    }
    return DID_NOTHING;
}

bool pet_shake(pet_t *p) {
    const bool woke = p->asleep;
    p->asleep = 0;
    add(&p->fun, 6, 100);
    add(&p->rest, -2, 100);
    return woke;
}

void pet_talk(pet_t *p, bool again) {
    add(&p->fun, again ? 3 : 10, 100);
    add(&p->love, again ? 1 : 6, PET_LOVE_FULL);
}

int pet_take_note(pet_t *p) {
    if (p->love < PET_LOVE_FULL) return -1;
    const int note = p->next_note;
    p->next_note = (uint8_t)((note + 1) % PET_NOTES);
    p->love = 0;
    return note;
}
