#include "glow.h"
#include <stdbool.h>

#define APART 17                         /* steps from one flash to the next: never more than three a second, which is kind to eyes */
static float glow[2];
static unsigned side;

void glow_step(unsigned loudness) {
    static float low, high, usual;       /* the quietest and loudest of late, so soft songs move it too */
    static int since = APART;
    static bool ready = true;
    const float now = (float)loudness;
    high = now > high ? now : high + (now - high) * 0.008f;
    low = now < low ? now : low + (now - low) * 0.008f;
    usual += (now - usual) * 0.05f;
    const float range = high - low > 12.0f ? high - low : 12.0f, x = (now - low) / range;
    if (since < APART) since++;
    if (now <= usual) ready = true;
    glow[0] *= 0.80f;
    glow[1] *= 0.80f;
    if (ready && since >= APART && x > 0.35f && now > usual * 1.12f + 2.0f) {      /* a beat */
        ready = false;
        since = 0;
        side ^= 1u;
        glow[side] = 1.0f;
        glow[side ^ 1u] = 0.0f;
    }
    const float least = 0.10f * x;       /* between beats just a glimmer */
    for (unsigned k = 0; k < 2u; k++) if (glow[k] < least) glow[k] = least;
}

unsigned glow_level(unsigned light) { return (unsigned)((float)GLOW_MOST * glow[light & 1u]); }
