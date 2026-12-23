/* The stats page: how busy the chips are, what is stored, and what is running. */
#ifndef STATS_H
#define STATS_H
#include <stdbool.h>
#include <stdint.h>
/* Where this processor's time goes. Call stats_spent() after each part with a microsecond clock. */
enum { SPENT_DRAWING, SPENT_MESSAGES, SPENT_SOUND, SPENT_REST, SPENT_IDLE, SPENT_KINDS };
void stats_spent(int kind, uint32_t now_us);
bool stats_second(void);                 /* true once a second: new numbers are ready */

#define STATS_PAGES 4
typedef struct {
    bool english;
    int  battery, cell_mv;               /* battery -1: unknown */
    bool charging;
    int  learn_step;                     /* learn_step_t */
    uint32_t learn_so_far, learn_minutes;
    int  degrees;
    uint32_t uptime_s;
    uint32_t flash_kb, ram_kb;           /* in use on this processor */
    int  recordings, recording_slots;
    bool game;
    bool sound_on;
    const uint8_t *main;                 /* the last MSG_STATS, or null when there is none */
} stats_t;

/* How it draws: text at x, or ending at -x; a filled box. Colours by name. */
enum { STATS_BACK, STATS_WHITE, STATS_ACCENT, STATS_DIM, STATS_GREEN, STATS_YELLOW, STATS_RED };
typedef struct {
    void (*text)(int x, int y, const char *s, int colour);
    void (*box)(int x, int y, int w, int h, int colour);
    int  (*width)(const char *s);
} stats_pen_t;
void stats_draw(const stats_t *s, const stats_pen_t *pen, int page, bool everything);
#endif
