#include "load.h"
#include "note_link.h"
#include "pico/stdlib.h"
#include <malloc.h>
#include <string.h>

extern char __flash_binary_end, __bss_end__;
static uint32_t spent[LOAD_KINDS], mark;
static uint8_t most;

void load_spent(int kind) {
    const uint32_t now = time_us_32();
    spent[kind] += now - mark;
    mark = now;
}

bool load_second(uint8_t *stats, bool module, unsigned phones, bool radio) {
    uint32_t all = 0;
    for (int i = 0; i < LOAD_KINDS; i++) all += spent[i];
    if (all < 1000000u) return false;
    uint8_t share[LOAD_KINDS];
    for (int i = 0; i < LOAD_KINDS; i++) share[i] = (uint8_t)((spent[i] / 100u + all / 20000u) / (all / 10000u));
    memset(spent, 0, sizeof spent);
    const uint8_t busy = share[LOAD_IDLE] > 100u ? 0 : (uint8_t)(100u - share[LOAD_IDLE]);
    if (busy > most) most = busy;
    const uint32_t ram = ((uint32_t)&__bss_end__ - SRAM_BASE + mallinfo().uordblks + 2u * 4096u) / 1024u;   /* and the two stacks' banks */
    const uint32_t flash = ((uint32_t)&__flash_binary_end - XIP_BASE) / 1024u;
    const uint8_t out[STATS_SIZE] = { MSG_STATS, busy, most, radio ? share[LOAD_RADIO] : 255u, share[LOAD_WIFI], share[LOAD_WEATHER],
                                      (uint8_t)ram, (uint8_t)(ram >> 8), (uint8_t)flash, (uint8_t)(flash >> 8), module, (uint8_t)phones };
    memcpy(stats, out, sizeof out);
    return true;
}
