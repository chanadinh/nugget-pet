#include <math.h>
#include <string.h>
#include "steps.h"

#define UP    45.0f                      /* mg over the usual level, and under it */
#define DOWN  25.0f
#define QUICK 260u                       /* ms: faster is shaking or rattling */
#define SLOW  1400u

void walk_stop(walk_t *w) { w->run = 0; }
bool walk_going(const walk_t *w, uint32_t now) { return w->run >= STEPS_FIRST && now - w->step_at < 2500u; }

int walk_step(walk_t *w, const int32_t mg[3], uint32_t now) {
    const float x = (float)mg[0], y = (float)mg[1], z = (float)mg[2], pull = sqrtf(x * x + y * y + z * z);
    uint32_t dt = now - w->seen_at;
    w->seen_at = now;
    if (!w->ready || dt > 1000u) {                           /* new, or back from something else */
        *w = (walk_t){ .slow = pull, .fast = pull, .ready = true, .seen_at = now, .step_at = now };
        return 0;
    }
    w->fast += (pull - w->fast) * (float)dt / (float)(dt + 45u);
    w->slow += (pull - w->slow) * (float)dt / (float)(dt + 1000u);
    const float off = w->fast - w->slow;
    if (w->up) { if (off < -DOWN) w->up = false; return 0; }
    if (off < UP) return 0;
    w->up = true;

    const uint32_t gap = now - w->step_at;
    if (w->run && gap < QUICK) { w->run = w->run < STEPS_FIRST ? 0 : w->run; w->step_at = now; return 0; }
    w->step_at = now;
    if (!w->run || gap > SLOW) { w->run = 1; w->beat = 0; return 0; }
    if (w->run < STEPS_FIRST && w->beat && (gap * 10u < w->beat * 6u || gap * 10u > w->beat * 17u)) { w->run = 1; w->beat = 0; return 0; }
    w->beat = w->beat ? (w->beat * 3u + gap) / 4u : gap;
    if (w->run < STEPS_FIRST) return ++w->run == STEPS_FIRST ? STEPS_FIRST : 0;
    return 1;
}

static const uint16_t goals[] = { 3000, 6000, 8000, 10000 };
#define GOALS (sizeof goals / sizeof goals[0])

bool steps_valid(const steps_t *s) {
    for (unsigned i = 0; i < GOALS; i++) if (s->goal == goals[i]) return s->told <= 1;
    return false;
}
void steps_new(steps_t *s) { *s = (steps_t){ .goal = 6000 }; }
void steps_next_goal(steps_t *s) {
    unsigned i = 0;
    while (i < GOALS && goals[i] != s->goal) i++;
    s->goal = goals[(i + 1u) % GOALS];
}

void steps_day(steps_t *s, uint16_t day) {
    if (!day || day == s->day) return;
    const unsigned on = day > s->day ? day - s->day : 0u;    /* a clock that was put back keeps the count */
    if (s->day && on) {
        memmove(s->past + (on < 6u ? on : 6u), s->past, (on < 6u ? 6u - on : 0u) * sizeof s->past[0]);
        for (unsigned i = 0; i < on && i < 6u; i++) s->past[i] = 0;
        if (on <= 6u) s->past[on - 1u] = s->today;
        s->today = 0;
        s->told = 0;
    }
    s->day = day;
}

steps_got_t steps_add(steps_t *s, unsigned n) {
    const unsigned was = s->today, is = was + n > 65535u ? 65535u : was + n;
    s->today = (uint16_t)is;
    s->total += n;
    steps_got_t got = { is / STEPS_POINT - was / STEPS_POINT, is / STEPS_FUN - was / STEPS_FUN, is >= s->goal && !s->told };
    if (got.goal) s->told = 1;
    return got;
}
