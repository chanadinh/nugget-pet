/* Two flash sectors at the very end of the 16 MB chip, used in turn, one 256-byte
 * page per save. The newest valid page wins and the other sector is only erased
 * once this one is full, so losing power mid-save costs one save at most. */
#include <string.h>
#include "common/crc.h"
#include "hardware/flash.h"
#include "hardware/sync.h"
#include "lcd/st7789.h"
#include "save.h"

#define PAGES_PER_SECTOR (FLASH_SECTOR_SIZE / FLASH_PAGE_SIZE)
#define PAGES            (2u * PAGES_PER_SECTOR)
#define SAVE_OFFSET      (PICO_FLASH_SIZE_BYTES - 2u * FLASH_SECTOR_SIZE)
#define MAGIC            0x43444731u        /* "CDG1" */

/* The alarm, `seen` (with its opposite) the life and the age came later and have their own checks, so older saves still load and older versions can read these. */
typedef struct { uint32_t magic, seq; pet_t pet; uint32_t crc; alarm_t alarm; uint32_t alarm_crc; uint32_t seen, seen_not; life_t life; uint32_t life_crc; grow_t grow; uint32_t grow_crc; level_t level; uint32_t level_crc; steps_t steps; uint32_t steps_crc; } record_t;
_Static_assert(sizeof(record_t) <= FLASH_PAGE_SIZE, "record must fit one page");

extern char __flash_binary_end;

static const uint8_t *page_at(unsigned page) {
    return (const uint8_t *)(XIP_BASE + SAVE_OFFSET + page * FLASH_PAGE_SIZE);
}

static uint32_t record_crc(const record_t *r) {
    return fwog_crc32((const uint8_t *)r, offsetof(record_t, crc));
}

static uint32_t life_crc(const life_t *l) { return fwog_crc32((const uint8_t *)l, sizeof *l) ^ MAGIC; }
static uint32_t grow_crc(const grow_t *g) { return fwog_crc32((const uint8_t *)g, sizeof *g) ^ MAGIC; }
static uint32_t level_crc(const level_t *l) { return fwog_crc32((const uint8_t *)l, sizeof *l) ^ MAGIC; }
static uint32_t steps_crc(const steps_t *s) { return fwog_crc32((const uint8_t *)s, sizeof *s) ^ MAGIC; }
static uint32_t alarm_crc(const alarm_t *a) { return fwog_crc32((const uint8_t *)a, sizeof *a) ^ MAGIC; }

static bool read_page(unsigned page, record_t *r) {
    memcpy(r, page_at(page), sizeof *r);
    return r->magic == MAGIC && r->crc == record_crc(r) && pet_valid(&r->pet);
}

static bool page_blank(unsigned page) {
    const uint8_t *b = page_at(page);
    for (unsigned i = 0; i < FLASH_PAGE_SIZE; i++)
        if (b[i] != 0xFFu) return false;
    return true;
}

static int newest(record_t *best) {
    int found = -1;
    record_t r;
    for (unsigned i = 0; i < PAGES; i++)
        if (read_page(i, &r) && (found < 0 || (int32_t)(r.seq - best->seq) > 0)) {
            *best = r;
            found = (int)i;
        }
    return found;
}

bool save_load(pet_t *out, alarm_t *alarm, uint32_t *seen, life_t *life, grow_t *grow, level_t *level, steps_t *steps) {
    record_t r;
    if (newest(&r) < 0) return false;
    *out = r.pet;
    if (r.alarm_crc == alarm_crc(&r.alarm) && alarm_valid(&r.alarm)) *alarm = r.alarm;
    if (r.life_crc == life_crc(&r.life) && life_valid(&r.life)) *life = r.life;
    if (r.grow_crc == grow_crc(&r.grow)) *grow = r.grow;
    if (r.level_crc == level_crc(&r.level)) *level = r.level; else level_from_days(level, grow);
    if (r.steps_crc == steps_crc(&r.steps) && steps_valid(&r.steps)) *steps = r.steps;
    *seen = r.seen_not == ~r.seen ? r.seen : 0;
    return true;
}

bool save_store(const pet_t *p, const alarm_t *alarm, uint32_t seen, const life_t *life, const grow_t *grow, const level_t *level, const steps_t *steps) {
    static union { record_t r; uint8_t bytes[FLASH_PAGE_SIZE]; } page;   /* must be in RAM */
    if ((uintptr_t)&__flash_binary_end > XIP_BASE + SAVE_OFFSET) return false;

    record_t last;
    const int at = newest(&last);
    unsigned next = at < 0 ? 0u : ((unsigned)at + 1u) % PAGES;
    /* A page spoiled by a power cut is not blank: move on to the next sector. */
    if (next % PAGES_PER_SECTOR != 0u && !page_blank(next))
        next = (next / PAGES_PER_SECTOR + 1u) * PAGES_PER_SECTOR % PAGES;

    memset(&page, 0xFF, sizeof page);
    memset(&page.r, 0, sizeof page.r);
    page.r.magic = MAGIC;
    page.r.seq = at < 0 ? 1u : last.seq + 1u;
    page.r.pet = *p;
    page.r.crc = record_crc(&page.r);
    page.r.alarm = *alarm;
    page.r.alarm_crc = alarm_crc(alarm);
    page.r.life = *life;
    page.r.life_crc = life_crc(life);
    page.r.grow = *grow;
    page.r.grow_crc = grow_crc(grow);
    page.r.level = *level;
    page.r.level_crc = level_crc(level);
    page.r.steps = *steps;
    page.r.steps_crc = steps_crc(steps);
    page.r.seen = seen;
    page.r.seen_not = ~seen;

    st7789_dma_wait();
    const uint32_t irq = save_and_disable_interrupts();
    if (next % PAGES_PER_SECTOR == 0u)
        flash_range_erase(SAVE_OFFSET + next * FLASH_PAGE_SIZE, FLASH_SECTOR_SIZE);
    flash_range_program(SAVE_OFFSET + next * FLASH_PAGE_SIZE, page.bytes, FLASH_PAGE_SIZE);
    restore_interrupts(irq);

    record_t check;
    return read_page(next, &check) && check.seq == page.r.seq;
}
