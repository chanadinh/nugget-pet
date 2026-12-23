#include <stddef.h>
#include <string.h>
#include "battery.h"
#include "common/crc.h"
#include "common/diag.h"
#include "hardware/flash.h"
#include "hardware/sync.h"
#include "lcd/st7789.h"
#include "learn.h"

/* Between the secret sentence and the saved pet: two sectors used in turn for what is known,
 * then the minutes, one word each. */
#define KNOWS_AT   0xFF2000u
#define KNOWS      32u                   /* pages in those two sectors */
#define IN_SECTOR  16u
#define MINUTES_AT 0xFF4000u
#define MOST       10240u                /* a week */
#define MAGIC      0x314E5242u           /* "BRN1" */
_Static_assert(MINUTES_AT + MOST * 4u == PICO_FLASH_SIZE_BYTES - 2u * FLASH_SECTOR_SIZE, "clear of the saved pet");

typedef struct {
    uint32_t magic, seq, run, running;
    uint32_t minutes;                    /* of the learned run, 0 when there is none */
    int32_t  lift;                       /* how far the radio pulls the voltage down */
    uint16_t mv[BATTERY_STEPS + 1];      /* from empty to full */
    uint32_t crc;
} knows_t;
_Static_assert(sizeof(knows_t) <= FLASH_PAGE_SIZE, "one page");

static knows_t  knows;
static bool     dirty, was_full;
static uint32_t stored;                  /* minutes in flash */
static uint32_t wait[64];                /* and those still to be written */
static unsigned waiting;
static int      last_mv;                 /* of the last minute */
static bool     fresh;                   /* after switching on, until its first minute */
static uint32_t minute_at, plugged_at;
static int32_t  sum;
static unsigned count, music, bright, game;

static const void *at(uint32_t offset) { return (const void *)(XIP_BASE + offset); }

static void flash_do(uint32_t offset, const uint8_t *page) {
    st7789_dma_wait();
    const uint32_t irq = save_and_disable_interrupts();
    if (page) flash_range_program(offset, page, FLASH_PAGE_SIZE);
    else flash_range_erase(offset, FLASH_SECTOR_SIZE);
    restore_interrupts(irq);
}

static uint32_t crc_of(const knows_t *k) { return fwog_crc32((const uint8_t *)k, offsetof(knows_t, crc)); }
static bool blank(uint32_t offset, uint32_t bytes) {
    const uint32_t *w = at(offset);
    for (uint32_t i = 0; i < bytes / 4u; i++) if (w[i] != 0xFFFFFFFFu) return false;
    return true;
}

/* A minute: millivolts, what was on, the run it belongs to and a check. */
static uint32_t pack(int mv, unsigned loads) {
    const uint32_t v = ((uint32_t)mv & 0x1FFFu) | (loads & 7u) << 13 | (knows.run & 255u) << 16;
    return v | (~(v ^ v >> 8 ^ v >> 16) & 255u) << 24;
}
static bool minute(uint32_t n, int *mv, unsigned *loads) {
    const uint32_t v = ((const uint32_t *)at(MINUTES_AT))[n];
    if ((~(v ^ v >> 8 ^ v >> 16) & 255u) != v >> 24 || (v >> 16 & 255u) != (knows.run & 255u)) return false;
    *mv = (int)(v & 0x1FFFu);
    *loads = v >> 13 & 7u;
    return true;
}

static void use(void) {
    battery_learned = knows.minutes ? knows.mv : NULL;
    battery_lift = knows.minutes ? (int)knows.lift : 0;
}

static int newest(knows_t *best) {
    int found = -1;
    for (unsigned i = 0; i < KNOWS; i++) {
        knows_t k;
        memcpy(&k, at(KNOWS_AT + i * FLASH_PAGE_SIZE), sizeof k);
        if (k.magic == MAGIC && k.crc == crc_of(&k) && (found < 0 || (int32_t)(k.seq - best->seq) > 0)) { *best = k; found = (int)i; }
    }
    return found;
}

void learn_init(void) {
    int mv; unsigned loads;
    if (newest(&knows) < 0) memset(&knows, 0, sizeof knows);
    stored = waiting = 0;
    dirty = was_full = false;
    minute_at = plugged_at = 0;
    count = 0;
    if (knows.running) while (stored < MOST && minute(stored, &mv, &loads)) { stored++; last_mv = mv; }
    fresh = knows.running != 0;
    use();
}

static void write_knows(void) {
    static union { knows_t k; uint8_t bytes[FLASH_PAGE_SIZE]; } page;      /* must be in RAM */
    knows_t last;
    const int from = newest(&last);
    unsigned next = from < 0 ? 0u : ((unsigned)from + 1u) % KNOWS;
    if (next % IN_SECTOR && !blank(KNOWS_AT + next * FLASH_PAGE_SIZE, FLASH_PAGE_SIZE)) next = (next / IN_SECTOR + 1u) * IN_SECTOR % KNOWS;
    knows.magic = MAGIC;
    knows.seq = from < 0 ? 1u : last.seq + 1u;
    knows.crc = crc_of(&knows);
    memset(&page, 0xFF, sizeof page);
    page.k = knows;
    if (next % IN_SECTOR == 0u) flash_do(KNOWS_AT + next * FLASH_PAGE_SIZE, NULL);
    flash_do(KNOWS_AT + next * FLASH_PAGE_SIZE, page.bytes);
    dirty = false;
}

static void write_all(void) {
    static uint32_t page[FLASH_PAGE_SIZE / 4u];
    if (dirty) write_knows();
    for (unsigned done = 0; done < waiting;) {
        const uint32_t offset = MINUTES_AT + stored * 4u, in = stored % (FLASH_PAGE_SIZE / 4u);
        if (offset % FLASH_SECTOR_SIZE == 0u) flash_do(offset, NULL);
        memset(page, 0xFF, sizeof page);
        for (uint32_t i = in; i < FLASH_PAGE_SIZE / 4u && done < waiting; i++, stored++) page[i] = wait[done++];
        flash_do(offset - in * 4u, (const uint8_t *)page);
    }
    waiting = 0;
}

static void begin(void) {
    knows.run = (knows.run + 1u) & 0xFFFFu;
    knows.running = 1u;
    dirty = true;
    fresh = false;
    stored = waiting = 0;
}
static void give_up(void) { knows.running = 0; dirty = true; waiting = 0; }

/* The run is complete: what the voltage was with each 5 % of its time to go. */
static void finish(void) {
    write_all();
    const uint32_t n = stored;
    int mv, before = 0; unsigned loads, had = 0;
    int32_t pulled = 0; unsigned changes = 0;
    knows.running = 0;
    dirty = true;
    for (uint32_t i = 0; i < n; i++, had = loads, before = mv) {
        if (!minute(i, &mv, &loads)) break;
        if (i && (loads ^ had) == LOAD_MUSIC) { pulled += loads & LOAD_MUSIC ? before - mv : mv - before; changes++; }
    }
    int lift = changes >= 4u ? (int)(pulled / (int32_t)changes) : 0;
    lift = lift < 0 ? 0 : lift > 150 ? 150 : lift;
    uint16_t table[BATTERY_STEPS + 1];
    int least = 9999;
    if (n >= 60u)
        for (int s = BATTERY_STEPS; s >= 0; s--) {
            const uint32_t middle = (n - 1u) * (uint32_t)(BATTERY_STEPS - s) / BATTERY_STEPS;
            const uint32_t near = s == 0 || n < 200u ? 1u : 5u;
            int32_t all = 0; int of = 0;
            for (uint32_t i = middle > near ? middle - near : 0; i <= middle + near && i < n; i++)
                if (minute(i, &mv, &loads)) { all += mv + (loads & LOAD_MUSIC ? lift : 0); of++; }
            const int here = of ? (int)(all / of) : 9999;
            if (here < least) least = here;
            table[s] = (uint16_t)least;
        }
    if (n >= 60u && table[BATTERY_STEPS] >= 4000u && table[BATTERY_STEPS] < 4400u && table[0] > 2500u && table[0] <= 3250u) {
        memcpy(knows.mv, table, sizeof table);
        knows.lift = lift;
        knows.minutes = n;
        use();
    }
    DIAG("[learn] over: %lu minutes, radio %d mV, %s\n", (unsigned long)n, lift, knows.minutes == n ? "learned" : "not used");
    write_all();
}

void learn_look(int mv, unsigned loads, bool plugged, bool full, bool quiet, uint32_t now) {
    if (plugged) {
        was_full = was_full || full;
        if (!plugged_at) plugged_at = now ? now : 1u;
        if (knows.running && now - plugged_at > 120000u) {            /* so this run ends here */
            if (last_mv && last_mv <= 3150 && stored + waiting >= 60u) finish(); else give_up();
        }
        minute_at = 0;
    } else {
        plugged_at = 0;
        if (was_full && !knows.running) begin();
        was_full = false;
        if (!minute_at) { minute_at = now ? now : 1u; sum = 0; count = music = bright = game = 0; }
        sum += mv;
        count++;
        music += loads & LOAD_MUSIC ? 1u : 0u;
        bright += loads & LOAD_BRIGHT ? 1u : 0u;
        game += loads & LOAD_GAME ? 1u : 0u;
        const uint32_t gone = (now - minute_at) / 60000u;     /* more than one after something long */
        if (gone && count >= 3u) {
            const int mean = (int)(sum / (int32_t)count);
            const unsigned on = (music * 2u > count ? LOAD_MUSIC : 0u) | (bright * 2u > count ? LOAD_BRIGHT : 0u) | (game * 2u > count ? LOAD_GAME : 0u);
            if (fresh && last_mv && mean > last_mv + 80) give_up();   /* charged while nobody looked */
            fresh = false;
            if (!knows.running && mean >= 4090) begin();
            for (uint32_t i = 0; i < gone && i < 10u && knows.running; i++) {
                if (stored + waiting >= MOST) { give_up(); break; }
                if (waiting == 64u) write_all();
                wait[waiting++] = pack(mean, on);
            }
            last_mv = mean;
            minute_at += gone * 60000u;                               /* no time gets lost between minutes */
            sum = 0;
            count = music = bright = game = 0;
        }
    }
    if ((dirty || waiting) && (quiet || waiting >= 60u)) write_all();
}

void learn_empty(void) { if (knows.running) finish(); else if (dirty) write_all(); }
void learn_save(void) { if (dirty || waiting) write_all(); }
learn_step_t learn_step(void) { return knows.running ? LEARN_RUNNING : was_full ? LEARN_UNPLUG : LEARN_CHARGE; }
uint32_t learn_so_far(void) { return knows.running ? stored + waiting : 0u; }
uint32_t learn_minutes(void) { return knows.minutes; }

void learn_tell(void) {
    int mv; unsigned loads;
    DIAG("[learn] run %lu running %lu stored %lu waiting %u learned %lu min, radio %ld mV:", (unsigned long)knows.run,
         (unsigned long)knows.running, (unsigned long)stored, waiting, (unsigned long)knows.minutes, (long)knows.lift);
    for (int i = 0; i <= BATTERY_STEPS; i++) DIAG(" %u", knows.mv[i]);
    DIAG("\n");
    for (uint32_t i = 0; i < MOST && minute(i, &mv, &loads); i++) DIAG(i % 16u == 15u ? " %d/%u\n" : i % 16u ? " %d/%u" : "[minutes] %d/%u", mv, loads);
    DIAG("\n[learn] end\n");
}
