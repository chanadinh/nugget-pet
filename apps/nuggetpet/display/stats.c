#include "stats.h"
#include "learn.h"
#include "note_link.h"
#include <stdio.h>
#include <string.h>

static uint32_t spent[SPENT_KINDS], mark;
static bool marked;
static uint8_t share[SPENT_KINDS], busy, busy_most;

void stats_spent(int kind, uint32_t now_us) {
    if (marked) spent[kind] += now_us - mark;
    mark = now_us;
    marked = true;
}

bool stats_second(void) {
    uint32_t all = 0;
    for (int i = 0; i < SPENT_KINDS; i++) all += spent[i];
    if (all < 1000000u) return false;
    if (all < 3000000u) {                /* longer: a game or something else that has its own loop */
        for (int i = 0; i < SPENT_KINDS; i++) share[i] = (uint8_t)((spent[i] / 100u + all / 20000u) / (all / 10000u));
        busy = share[SPENT_IDLE] > 100u ? 0 : (uint8_t)(100u - share[SPENT_IDLE]);
        if (busy > busy_most) busy_most = busy;
    }
    memset(spent, 0, sizeof spent);
    return true;
}

#define ROW 32
#define STATS_ROWS 5
#define LEFT 12
#define RIGHT 308

static const stats_pen_t *pen;
static bool whole;

static void row(int n, const char *name, const char *value, int percent, int colour) {
    static char was[STATS_ROWS][40];     /* only what changed is drawn, so nothing flickers */
    static int was_percent[STATS_ROWS];
    const int y = 40 + n * ROW;
    if (whole) pen->text(LEFT, y - 8, name, STATS_ACCENT);
    if (whole || strcmp(was[n], value)) {
        const int from = LEFT + pen->width(name) + 4;
        pen->box(from, y - 7, RIGHT - from, percent < 0 ? 31 : 28, STATS_BACK);      /* some accents hang low */
        pen->text(RIGHT - pen->width(value), y - 8, value, STATS_WHITE);
        snprintf(was[n], sizeof was[n], "%s", value);
    } else if (percent == was_percent[n]) return;
    was_percent[n] = percent;
    if (percent < 0) return;
    const int wide = RIGHT - LEFT, w = (percent > 100 ? 100 : percent) * wide / 100;
    if (w) pen->box(LEFT, y + 21, w, 4, colour >= 0 ? colour : percent >= 90 ? STATS_RED : percent >= 70 ? STATS_YELLOW : STATS_GREEN);
    if (w < wide) pen->box(LEFT + w, y + 21, wide - w, 4, STATS_DIM);
}

static void of(char *out, size_t size, uint32_t kb, uint32_t all_kb) {
    if (all_kb >= 1024u) snprintf(out, size, "%u.%u / %u MB", (unsigned)(kb / 1024u), (unsigned)(kb % 1024u * 10u / 1024u), (unsigned)(all_kb / 1024u));
    else snprintf(out, size, "%u / %u KB", (unsigned)kb, (unsigned)all_kb);
}

static void hours(char *out, size_t size, uint32_t minutes, bool en) {
    snprintf(out, size, en ? "%u h %02u min" : "%u giờ %02u phút", (unsigned)(minutes / 60u), (unsigned)(minutes % 60u));
}

static unsigned two(const uint8_t *m) { return m[0] | (unsigned)m[1] << 8; }

void stats_draw(const stats_t *s, const stats_pen_t *with, int page, bool everything) {
    pen = with;
    whole = everything;
    const bool en = s->english;
    const uint8_t *m = s->main;
    char v[40];
    if (whole) {
        static const char *const title[2][STATS_PAGES] = {
            { "Chip  1/4", "Bộ nhớ  2/4", "Đang chạy  3/4", "Pin  4/4" }, { "Chips  1/4", "Memory  2/4", "Running  3/4", "Battery  4/4" } };
        pen->text(LEFT, 0, title[en][page], STATS_WHITE);
    }
    if (page == 0) {
        snprintf(v, sizeof v, "%u%%  max %u%%", busy, busy_most);
        row(0, en ? "Screen chip" : "Màn hình", v, busy, -1);
        if (m) snprintf(v, sizeof v, "%u%%  max %u%%", m[1], m[2]); else strcpy(v, "...");
        row(1, en ? "Main chip" : "Chip chính", v, m ? m[1] : 0, -1);
        snprintf(v, sizeof v, "~%d°C", s->degrees);
        row(2, en ? "Temperature" : "Nhiệt độ", v, -1, 0);
        const unsigned t = s->uptime_s;
        if (t < 3600u) snprintf(v, sizeof v, en ? "%u min %02u s" : "%u phút %02u s", t / 60u, t % 60u);
        else snprintf(v, sizeof v, en ? "%u h %02u min" : "%u giờ %02u phút", t / 3600u, t / 60u % 60u);
        row(3, en ? "Switched on" : "Đã bật", v, -1, 0);
        if (s->battery < 0) strcpy(v, "...");
        else snprintf(v, sizeof v, "%d%%  %d.%02d V%s", s->battery, s->cell_mv / 1000, s->cell_mv % 1000 / 10, s->charging ? " +" : "");
        row(4, en ? "Battery" : "Pin", v, s->battery < 0 ? 0 : s->battery,
            s->charging ? STATS_GREEN : s->battery <= 15 ? STATS_RED : STATS_ACCENT);
    } else if (page == 1) {
        of(v, sizeof v, s->flash_kb, 16384u);
        row(0, en ? "Screen storage" : "Flash màn hình", v, (int)(s->flash_kb / 164u), -1);
        if (m) of(v, sizeof v, two(m + 8), 16384u); else strcpy(v, "...");
        row(1, en ? "Main storage" : "Flash chính", v, m ? (int)(two(m + 8) / 164u) : 0, -1);
        of(v, sizeof v, s->ram_kb, 264u);
        row(2, en ? "Screen RAM" : "RAM màn hình", v, (int)(s->ram_kb * 100u / 264u), STATS_ACCENT);
        if (m) of(v, sizeof v, two(m + 6), 264u); else strcpy(v, "...");
        row(3, en ? "Main RAM" : "RAM chính", v, m ? (int)(two(m + 6) * 100u / 264u) : 0, STATS_ACCENT);
        snprintf(v, sizeof v, "%d / %d", s->recordings, s->recording_slots);
        row(4, en ? "Recordings" : "Ghi âm", v, s->recording_slots ? s->recordings * 100 / s->recording_slots : 0, -1);
    } else if (page == 3) {
        const uint32_t all = s->learn_minutes;
        if (s->battery < 0) strcpy(v, "...");
        else snprintf(v, sizeof v, "%d%%%s", s->battery, s->charging ? " +" : "");
        row(0, en ? "Battery" : "Pin", v, s->battery < 0 ? 0 : s->battery, s->charging ? STATS_GREEN : s->battery <= 15 ? STATS_RED : STATS_ACCENT);
        if (s->battery < 0) strcpy(v, "...");
        else snprintf(v, sizeof v, "%d.%02d V", s->cell_mv / 1000, s->cell_mv % 1000 / 10);
        row(1, en ? "Measured" : "Điện áp", v, -1, 0);
        if (!all || s->battery < 0) strcpy(v, "?"); else hours(v, sizeof v, all * (uint32_t)s->battery / 100u, en);
        row(2, en ? "Time left" : "Còn khoảng", v, -1, 0);
        if (!all) strcpy(v, en ? "not yet" : "chưa"); else hours(v, sizeof v, all, en);
        row(3, en ? "Learned" : "Đã học", v, -1, 0);
        if (s->learn_step == LEARN_RUNNING) hours(v, sizeof v, s->learn_so_far, en);
        else strcpy(v, s->learn_step == LEARN_UNPLUG ? (en ? "unplug, then use it" : "rút sạc rồi dùng") : en ? "charge to 100%" : "sạc đầy 100%");
        row(4, en ? "Learning" : "Học pin", v, -1, 0);
    } else {
        snprintf(v, sizeof v, "%u%%", share[SPENT_DRAWING]);
        row(0, en ? "Drawing" : "Vẽ màn hình", v, share[SPENT_DRAWING], STATS_ACCENT);
        const unsigned sound = share[SPENT_SOUND] + share[SPENT_MESSAGES];
        snprintf(v, sizeof v, s->sound_on ? "%u%%" : en ? "%u%%  quiet" : "%u%%  im lặng", sound);
        row(1, en ? "Sound, link" : "Âm thanh, kết nối", v, (int)sound, STATS_ACCENT);
        if (m && m[3] == 255u) strcpy(v, en ? "off" : "tắt");
        else if (m) snprintf(v, sizeof v, "%u%%", m[3]); else strcpy(v, "...");
        row(2, en ? "Radio music" : "Nhạc radio", v, m && m[3] != 255u ? m[3] : 0, STATS_ACCENT);
        if (!m) strcpy(v, "...");
        else if (!(m[10] & 1u)) strcpy(v, en ? "off" : "tắt");
        else snprintf(v, sizeof v, en ? "%u%%  %u phones" : "%u%%  %u máy", m[4], m[11]);
        if (m && (m[10] & 1u) && en && m[11] == 1u) snprintf(v, sizeof v, "%u%%  1 phone", m[4]);
        row(3, "Wi-Fi", v, m && (m[10] & 1u) ? m[4] : 0, STATS_ACCENT);
        if (m) snprintf(v, sizeof v, "%u%%", m[5]); else strcpy(v, "...");
        row(4, en ? "Weather radio" : "Thời tiết", v, m ? m[5] : 0, STATS_ACCENT);
    }
}
