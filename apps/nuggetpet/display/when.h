/* Seconds since 2000, to compare two times of the clock. Years 2000 to 2067. */
#ifndef NUGGETPET_WHEN_H
#define NUGGETPET_WHEN_H
static inline long when_seconds(unsigned year, unsigned month, unsigned day, unsigned hour, unsigned minute, unsigned second) {
    static const unsigned short before[12] = { 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334 };
    const unsigned m = month >= 1u && month <= 12u ? month - 1u : 0u;
    const long days = (long)(year * 365u + (year + 3u) / 4u + before[m] + (m > 1u && year % 4u == 0) + day) - 1;
    return days * 86400L + (long)(hour * 3600u + minute * 60u + second);
}
#endif
