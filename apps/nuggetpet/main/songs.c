#include "songs.h"
#include "common/crc.h"
#include "fwog_main.h"
#include "hardware/flash.h"
#include "hardware/sync.h"
#include "pico/stdlib.h"
#include "tuner.h"
#include <stdlib.h>
#include <string.h>

/* The upper half of the flash first, then what is free above the program. The last 64 KB of the
 * lower half are left alone: unread notes live there, and whole 64 KB blocks are erased here. */
#define HIGH_AT   0x800000u
#define HIGH_SIZE 0x800000u
#define LOW_AT    0x400000u
#define LOW_SIZE  0x3F0000u
#define ROOM      (HIGH_SIZE + LOW_SIZE)
#define BLOCK     0x10000u
#define MAGIC     0x474E4F53u            /* "SONG" */
_Static_assert(HIGH_AT + HIGH_SIZE <= PICO_FLASH_SIZE_BYTES, "the flash is 16 MB");

/* The first sector says what is there. It is erased first and written last. */
typedef struct {
    uint32_t magic, count, total;
    struct { uint32_t at, size; char title[SONGS_TITLE]; } song[SONGS_MOST];
    uint32_t crc;
} list_t;
_Static_assert(sizeof(list_t) <= FLASH_SECTOR_SIZE, "the list must fit one sector");

static const list_t *const list = (const list_t *)(XIP_BASE + HIGH_AT);
static unsigned count;
static unsigned heard;                   /* the song that is heard */
static bool on;
static unsigned feeding, feed_at;        /* the song that is read, up to a few seconds ahead */
static uint32_t fed, turn;               /* bytes given to the tuner; where the next song starts in them */
static bool turning;

static uint32_t place(uint32_t at) { return at < HIGH_SIZE ? HIGH_AT + at : LOW_AT + (at - HIGH_SIZE); }

void songs_init(void) {
    count = heard = 0;
    if (list->magic != MAGIC || !list->count || list->count > SONGS_MOST || list->total > ROOM ||
        list->crc != fwog_crc32((const uint8_t *)list, offsetof(list_t, crc))) return;
    for (unsigned i = 0; i < list->count; i++) {
        const uint32_t at = list->song[i].at, size = list->song[i].size;
        if (at < FLASH_SECTOR_SIZE || at > list->total || !size || size > list->total - at || list->song[i].title[SONGS_TITLE - 1u]) return;
    }
    count = list->count;
}

unsigned songs_count(void) { return count; }
unsigned songs_at(void) { return heard; }
const char *songs_title(void) { return count ? list->song[heard].title : ""; }
bool songs_on(void) { return on; }

static void from_start(void) {
    feeding = heard;
    feed_at = 0;
    turning = false;
}

bool songs_go(int n) {
    if (n < 0 || n >= (int)count) return false;
    heard = (unsigned)n;
    if (on) tuner_flush();
    from_start();
    return true;
}

bool songs_play(void) {
    if (!count || !tuner_start()) return false;
    on = true;
    fed = 0;
    from_start();
    return true;
}

void songs_stop(void) {
    if (!on) return;
    on = false;
    tuner_stop();
}

void songs_feed(void) {
    if (!on) return;
    if (turning && (int32_t)(tuner_eaten() - turn) >= 0) {
        turning = false;
        heard = feeding;
    }
    static uint8_t part[1024];
    unsigned n = list->song[feeding].size - feed_at;
    if (!n) {                            /* the next one follows without a gap; after the last comes the first */
        if (turning) return;
        feeding = (feeding + 1u) % count;
        feed_at = 0;
        turn = fed;
        turning = true;
        return;
    }
    if (n > sizeof part) n = sizeof part;
    if (tuner_allowed() - fed < n) return;
    const uint32_t at = list->song[feeding].at + feed_at;
    const unsigned first = at < HIGH_SIZE && at + n > HIGH_SIZE ? HIGH_SIZE - at : n;      /* across the two halves */
    memcpy(part, (const void *)(XIP_BASE + place(at)), first);
    if (first < n) memcpy(part + first, (const void *)(XIP_BASE + place(at + first)), n - first);
    tuner_bytes(part, n);
    feed_at += n;
    fed += n;
}

/* ---- from USB ----
 * The computer sends 4 KB and waits for "got" before the next. The list comes first and is
 * kept in memory until everything else is there. */
static bool put(uint32_t at, const uint8_t *sector) {
    const uint32_t to = place(at), ints = save_and_disable_interrupts();
    if (!(at % BLOCK)) flash_range_erase(to, BLOCK);
    if (at) flash_range_program(to, sector, FLASH_SECTOR_SIZE);
    restore_interrupts(ints);
    return !at || !memcmp((const void *)(XIP_BASE + to), sector, FLASH_SECTOR_SIZE);
}

void songs_store(uint32_t total) {
    songs_stop();
    extern char __flash_binary_end;
    if ((uint32_t)&__flash_binary_end - XIP_BASE > LOW_AT) { DIAG("[songs] refused: the program is too big\n"); return; }
    if (total <= FLASH_SECTOR_SIZE || total > ROOM || total % FLASH_SECTOR_SIZE) { DIAG("[songs] refused: %u bytes, there is room for %u\n", (unsigned)total, ROOM); return; }
    uint8_t *const ram = malloc(2u * FLASH_SECTOR_SIZE), *const top = ram, *const sector = ram + FLASH_SECTOR_SIZE;
    if (!ram) { DIAG("[songs] refused: no memory\n"); return; }
    DIAG("[songs] ready\n");
    const char *wrong = NULL;
    bool touched = false;
    for (uint32_t at = 0; at < total && !wrong; at += FLASH_SECTOR_SIZE) {
        uint8_t *const to = at ? sector : top;
        uint32_t last = to_ms_since_boot(get_absolute_time());
        for (unsigned n = 0; n < FLASH_SECTOR_SIZE;) {
            const int c = getchar_timeout_us(0);
            board_watchdog_kick();
            if (c >= 0) { to[n++] = (uint8_t)c; last = to_ms_since_boot(get_absolute_time()); }
            else if (to_ms_since_boot(get_absolute_time()) - last > 5000u) { wrong = "the computer stopped"; break; }
        }
        if (wrong) break;
        const list_t *const l = (const list_t *)top;
        if (!at && (l->magic != MAGIC || l->total != total || l->crc != fwog_crc32(top, offsetof(list_t, crc)))) { wrong = "not a list of songs"; break; }
        touched = true;
        if (!put(at, to)) wrong = "the flash did not take it";
        else DIAG("[songs] got %u\n", (unsigned)(at + FLASH_SECTOR_SIZE));
    }
    if (!wrong) {
        const uint32_t ints = save_and_disable_interrupts();
        flash_range_program(HIGH_AT, top, FLASH_SECTOR_SIZE);
        restore_interrupts(ints);
    }
    free(ram);
    songs_init();
    if (wrong) DIAG("[songs] failed: %s%s\n", wrong, touched ? "; there are no songs now" : "");
    else DIAG("[songs] stored %u\n", count);
}

void songs_say(void) {
    DIAG("[songs] %u, %s, at %u: %s; room for %u KB\n", count, on ? "playing" : "silent", heard + 1u, songs_title(), ROOM / 1024u);
    for (unsigned i = 0; i < count; i++) DIAG("[songs] %u %u KB %s\n", i + 1u, (unsigned)(list->song[i].size / 1024u), list->song[i].title);
}
