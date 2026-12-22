#include "motion.h"
#include <stdlib.h>

/* Which reading points along the screen, and whether "right side down" is positive. */
#define ACROSS      0
#define ACROSS_SIGN 1

#define JOLT      600                    /* mg away from resting */
#define SWINGS    4
#define SWING_GAP 350u                   /* ms */
#define LEVEL     110                    /* mg: about 6 degrees still counts as level */
#define FULL      450                    /* mg: about 27 degrees slides all the way */

int motion_tilt(const motion_t *m) { return (int)(m->rest[ACROSS] / 16) * ACROSS_SIGN; }

bool motion_step(motion_t *m, const int32_t mg[3], uint32_t now) {
    int most = 0, axis = 0, sign = 1;
    for (int i = 0; i < 3; i++) {
        if (!m->ready) m->rest[i] = mg[i] * 16;
        const int off = (int)(mg[i] - m->rest[i] / 16);
        m->rest[i] += mg[i] - m->rest[i] / 16;               /* settles in about a third of a second */
        if (abs(off) > most) { most = abs(off); axis = i; sign = off < 0 ? -1 : 1; }
    }
    m->ready = true;

    const int tilt = motion_tilt(m), over = abs(tilt) - LEVEL;
    float want = over <= 0 ? 0.0f : over >= FULL - LEVEL ? SLIDE_MOST : (float)(SLIDE_MOST * over) / (FULL - LEVEL);
    if (tilt < 0) want = -want;
    m->speed = (m->speed + (want - m->at) * 0.035f) * 0.80f;
    m->at += m->speed;
    if (m->at > SLIDE_MOST) { m->at = SLIDE_MOST; m->speed = 0; }
    if (m->at < -SLIDE_MOST) { m->at = -SLIDE_MOST; m->speed = 0; }

    if (m->swings && now - m->swing_at > SWING_GAP) m->swings = 0;
    if (most < JOLT || (m->swings && axis == m->axis && sign == m->sign)) return false;
    m->swings = m->swings && axis == m->axis ? m->swings + 1 : 1;
    m->axis = axis;
    m->sign = sign;
    m->swing_at = now;
    if (m->swings < SWINGS) return false;
    m->swings = 0;
    return true;
}
