/* Shaking and tilting, from the motion sensor's readings. Plain C with no hardware. */
#ifndef MOTION_H
#define MOTION_H
#include <stdbool.h>
#include <stdint.h>
#define SLIDE_MOST 56                    /* how far the character can slide, in dots */
typedef struct {
    int32_t rest[3];                     /* the slow part: which way is down, in 1/16 mg */
    bool ready;
    int axis, sign, swings;              /* of the last big jolt; how many went back and forth */
    uint32_t swing_at;
    float at, speed;                     /* where the character is, and how fast it slides */
} motion_t;
/* Call every 20 ms with a reading in mg. True once for each good shake. */
bool motion_step(motion_t *m, const int32_t mg[3], uint32_t now);
int motion_tilt(const motion_t *m);      /* mg towards the right of the screen */
#endif
