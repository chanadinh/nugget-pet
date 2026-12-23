#include "battery.h"
#include <stddef.h>

const uint16_t *battery_learned;
int battery_lift;

int battery_percent(int mv) {
    static const struct { short mv, pct; } p[] = {
        {3300, 0}, {3500, 5}, {3610, 10}, {3690, 20}, {3750, 30}, {3790, 40}, {3830, 50},
        {3870, 60}, {3930, 70}, {4000, 80}, {4080, 90}, {4120, 100},
    };
    if (battery_learned) {
        const uint16_t *t = battery_learned;
        if (mv <= t[0]) return 0;
        for (int i = 1; i <= BATTERY_STEPS; i++)
            if (mv < t[i]) return (i - 1) * 5 + (mv - t[i - 1]) * 5 / (t[i] - t[i - 1]);
        return 100;
    }
    const int n = sizeof p / sizeof p[0];
    if (mv <= p[0].mv) return 0;
    for (int i = 1; i < n; i++)
        if (mv < p[i].mv)
            return p[i - 1].pct + (mv - p[i - 1].mv) * (p[i].pct - p[i - 1].pct) / (p[i].mv - p[i - 1].mv);
    return 100;
}

void battery_look(battery_t *b, bool ok, int mv, int ma, bool charging, bool full) {
    if (!ok) {
        if (++b->missed >= 12) b->percent = -1;
        return;
    }
    b->missed = 0;
    b->charging = charging;
    if (mv <= BATTERY_BLANK && ++b->blank < 3) return;
    if (mv > BATTERY_BLANK) b->blank = 0;
    if (charging) mv -= ma * 15 / 100;                  /* charging pushes the voltage up a little */
    /* Slowly, except from a cell that measured as nothing. */
    b->mv = b->mv > 2800 ? (b->mv * 7 + mv) / 8 : mv;
    const int now = full ? 100 : battery_percent(b->mv), off = now - b->percent;
    if (b->percent < 0 || off >= 2 || off <= -2 || now == 0 || now == 100) b->percent = now;    /* no flicker */
    if (charging && b->percent > 99) b->percent = 99;
}

bool battery_empty(battery_t *b, bool ok, int mv, bool plugged) {
    if (!ok || mv <= BATTERY_BLANK) return false;       /* no measurement: neither yes nor no */
    b->low = mv < BATTERY_EMPTY && !plugged ? b->low + 1 : 0;
    return b->low >= 4;
}
