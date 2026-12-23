#include <stddef.h>
#include <string.h>
#include "common/crc.h"
#include "hardware/flash.h"
#include "hardware/sync.h"
#include "known.h"
#include "lcd/st7789.h"

/* Two sectors between the game and the saved pet, two lessons in each. */
#define KNOWN_AT 0xFF0000u
#define PLACE    0x800u
#define MAGIC    0x324F484Bu             /* "KHO2" */
typedef struct { uint32_t magic, crc; who_say_t say; } record_t;
_Static_assert(sizeof(record_t) <= PLACE, "a lesson must fit");
_Static_assert(KNOWN_AT >= 0xD80000u + 0x200000u && KNOWN_AT + WHO_LESSONS * PLACE <= PICO_FLASH_SIZE_BYTES - 2u * FLASH_SECTOR_SIZE, "clear of the others");

static const record_t *stored(int n) { return (const record_t *)(XIP_BASE + KNOWN_AT + (uint32_t)n * PLACE); }
static uint32_t crc(const who_say_t *s) { return fwog_crc32((const uint8_t *)s, sizeof *s) ^ MAGIC; }
const who_say_t *known_say(int n) { return &stored(n)->say; }

int known_load(void) {
    int n = 0;
    while (n < WHO_LESSONS && stored(n)->magic == MAGIC && stored(n)->crc == crc(known_say(n)) && stored(n)->say.steps <= WHO_STEPS) n++;
    return n;
}

static void flash_do(uint32_t offset, const uint8_t *page) {
    st7789_dma_wait();
    const uint32_t irq = save_and_disable_interrupts();
    if (page) flash_range_program(offset, page, FLASH_PAGE_SIZE);
    else flash_range_erase(offset, FLASH_SECTOR_SIZE);
    restore_interrupts(irq);
}

void known_forget(void) {
    for (uint32_t o = 0; o < WHO_LESSONS * PLACE; o += FLASH_SECTOR_SIZE) flash_do(KNOWN_AT + o, NULL);
}

bool known_store(int n, const who_say_t *s) {
    if (n < 0 || n >= WHO_LESSONS) return false;
    if (n == 0) known_forget();
    static uint8_t page[FLASH_PAGE_SIZE];                    /* must be in RAM */
    const uint32_t head[2] = { MAGIC, crc(s) };
    for (uint32_t o = 0; o < sizeof(record_t); o += FLASH_PAGE_SIZE) {
        memset(page, 0xFF, sizeof page);
        for (uint32_t i = 0; i < FLASH_PAGE_SIZE && o + i < sizeof(record_t); i++)
            page[i] = o + i < sizeof head ? ((const uint8_t *)head)[o + i] : ((const uint8_t *)s)[o + i - sizeof head];
        flash_do(KNOWN_AT + (uint32_t)n * PLACE + o, page);
    }
    return known_load() > n;
}
