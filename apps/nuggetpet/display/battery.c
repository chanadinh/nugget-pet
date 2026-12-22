#include "battery.h"

int battery_percent(int mv) {
    static const struct { short mv, pct; } p[] = {
        {3300, 0}, {3500, 5}, {3610, 10}, {3690, 20}, {3750, 30}, {3790, 40}, {3830, 50},
        {3870, 60}, {3930, 70}, {4000, 80}, {4080, 90}, {4170, 100},
    };
    const int n = sizeof p / sizeof p[0];
    if (mv <= p[0].mv) return 0;
    for (int i = 1; i < n; i++)
        if (mv < p[i].mv)
            return p[i - 1].pct + (mv - p[i - 1].mv) * (p[i].pct - p[i - 1].pct) / (p[i].mv - p[i - 1].mv);
    return 100;
}
