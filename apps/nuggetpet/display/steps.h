/* Counting steps, from the motion sensor's readings. Plain C with no hardware. */
#ifndef STEPS_H
#define STEPS_H
#include <stdbool.h>
#include <stdint.h>
#define STEPS_FIRST 8                    /* so many regular ones in a row before any count */
typedef struct {
    float slow, fast;                    /* the pull in mg: its usual level, and without the rattling */
    bool ready, up;
    int run;                             /* steps in a row */
    uint32_t seen_at, step_at, beat;     /* beat: the usual time between two */
} walk_t;
/* Call with every reading in mg, about every 20 ms. Returns how many steps to add. */
int walk_step(walk_t *w, const int32_t mg[3], uint32_t now);
void walk_stop(walk_t *w);               /* that was no walking */
bool walk_going(const walk_t *w, uint32_t now);

typedef struct { uint32_t total; uint16_t today, day, goal, past[6]; uint8_t told, spare; } steps_t;   /* past[0]: yesterday */
enum { STEPS_POINT = 200, STEPS_FUN = 1000 };    /* a level point, and some fun, for each so many */
bool steps_valid(const steps_t *s);
void steps_new(steps_t *s);
void steps_day(steps_t *s, uint16_t day);        /* days since 2000; 0 while not known */
typedef struct { unsigned points, fun; bool goal; } steps_got_t;
steps_got_t steps_add(steps_t *s, unsigned n);
void steps_next_goal(steps_t *s);
#endif
