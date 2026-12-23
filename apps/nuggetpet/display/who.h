/* Knows one short sentence said by one voice. It is said a few times to teach it; afterwards
 * who_differs() tells how unlike another saying is, in its words and its sound.
 * Good for a toy, not for a lock. Plain C with no hardware, so it can be tested on a computer. */
#ifndef WHO_H
#define WHO_H
#include <stdbool.h>
#include <stdint.h>
#define WHO_SIZES   12                   /* numbers that describe the sound of 32 ms */
#define WHO_STEPS   160                  /* of 16 ms, without the pauses */
#define WHO_LESSONS 4
#define WHO_LEAST   40                   /* steps that a sentence needs */
#define WHO_FINE    16.0f
#define WHO_SAME    0.78f                /* who_differs() below this: the same voice and sentence */
#define WHO_ALIKE   1.50f                /* who_apart() of two lessons above this: not the same sentence */

typedef struct { uint16_t steps, spare; float pitch; int8_t sound[WHO_STEPS][WHO_SIZES]; } who_say_t;    /* pitch: ln Hz, 0 when unsure */

#define WHO_ROOM (WHO_STEPS * WHO_SIZES * sizeof(float) + 2u * (WHO_STEPS + 1u) * sizeof(float))
extern void *who_room;                   /* this many bytes to work in, aligned for floats */
bool  who_listen(who_say_t *out, const int16_t *pcm, unsigned samples);       /* 8000 Hz; false: too short */
float who_apart(const who_say_t *a, const who_say_t *b);
float who_spread(const who_say_t *const say[WHO_LESSONS]);
float who_differs(const who_say_t *const say[WHO_LESSONS], float spread, const who_say_t *heard);
#endif
