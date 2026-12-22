/* Each slot: one 256-byte page of header, then the samples. The header is
 * written last, so a recording cut off by a power loss is simply not there and
 * its slot gets cleaned like any other used one. */
#include <math.h>
#include <stddef.h>
#include <string.h>
#include "common/crc.h"
#include "hardware/flash.h"
#include "hardware/sync.h"
#include "lcd/st7789.h"
#include "rec.h"

#define REC_OFFSET  0x400000u
#define SLOT_BYTES  0xF0000u             /* 240 sectors: header + 61 s */
#define SECTORS     (SLOT_BYTES / FLASH_SECTOR_SIZE)
#define MAGIC       0x43445631u          /* "CDV1" */
#define MAX_SAMPLES (REC_MAX_SECONDS * REC_RATE)
#define MIN_SAMPLES (REC_RATE / 2u)
_Static_assert(REC_OFFSET + REC_SLOTS * SLOT_BYTES <= PICO_FLASH_SIZE_BYTES - 2u * FLASH_SECTOR_SIZE,
               "recordings must stay clear of the saved pet");
_Static_assert(FLASH_PAGE_SIZE + MAX_SAMPLES * 2u <= SLOT_BYTES, "a full recording must fit");

typedef struct { uint32_t magic, seq, samples, crc; } header_t;
typedef enum { NOT_USABLE, USED, UNKNOWN, CLEAN } state_t;

extern char __flash_binary_end;
static state_t  state[REC_SLOTS];
static uint32_t seqs[REC_SLOTS];
static int      order[REC_SLOTS], count;
static unsigned cleaning;                /* next sector of the slot being cleaned */
static int      slot = -1;               /* being recorded */
static uint32_t length;
static float    envelope, gain;
static int      level, loudness;

static uint32_t offset_of(int s) { return REC_OFFSET + (uint32_t)s * SLOT_BYTES; }
static const uint8_t *flash_at(uint32_t offset) { return (const uint8_t *)(XIP_BASE + offset); }

static void flash_do(uint32_t offset, const uint8_t *page, size_t bytes) {
    st7789_dma_wait();
    const uint32_t irq = save_and_disable_interrupts();
    if (page) flash_range_program(offset, page, bytes);
    else flash_range_erase(offset, bytes);
    restore_interrupts(irq);
}

static bool read_header(int s, header_t *h) {
    memcpy(h, flash_at(offset_of(s)), sizeof *h);
    return h->magic == MAGIC && h->samples >= MIN_SAMPLES && h->samples <= MAX_SAMPLES &&
           h->crc == fwog_crc32((const uint8_t *)h, offsetof(header_t, crc));
}

static void sort(void) {
    count = 0;
    for (int s = 0; s < REC_SLOTS; s++) {
        if (state[s] != USED) continue;
        int i = count++;
        for (; i > 0 && seqs[order[i - 1]] > seqs[s]; i--) order[i] = order[i - 1];
        order[i] = s;
    }
}

void rec_init(void) {
    count = 0;
    slot = -1;
    if ((uintptr_t)&__flash_binary_end > XIP_BASE + REC_OFFSET) return;    /* never erase the program */
    for (int s = 0; s < REC_SLOTS; s++) {
        header_t h;
        state[s] = read_header(s, &h) ? USED : UNKNOWN;
        seqs[s] = h.seq;
    }
    cleaning = 0;
    sort();
}

int rec_count(void) { return count; }

const int16_t *rec_get(int n, uint32_t *samples) {
    header_t h;
    if (n < 0 || n >= count || !read_header(order[n], &h)) return NULL;
    *samples = h.samples;
    return (const int16_t *)(const void *)flash_at(offset_of(order[n]) + FLASH_PAGE_SIZE);
}

void rec_delete(int n) {
    if (n < 0 || n >= count || slot >= 0) return;
    const int s = order[n];
    flash_do(offset_of(s), NULL, FLASH_SECTOR_SIZE);
    state[s] = UNKNOWN;
    cleaning = 0;
    sort();
}

bool rec_clean(void) {
    if (slot >= 0) return false;
    for (int s = 0; s < REC_SLOTS; s++) {
        if (state[s] != UNKNOWN) continue;
        const uint32_t at = offset_of(s) + cleaning * FLASH_SECTOR_SIZE;
        const uint32_t *w = (const uint32_t *)(const void *)flash_at(at);
        for (unsigned i = 0; i < FLASH_SECTOR_SIZE / 4u; i++)
            if (w[i] != 0xFFFFFFFFu) {
                flash_do(at, NULL, FLASH_SECTOR_SIZE);
                return true;             /* look at it again next time */
            }
        if (++cleaning == SECTORS) { cleaning = 0; state[s] = CLEAN; }
        return true;
    }
    return false;
}

rec_room_t rec_room(void) {
    rec_room_t r = REC_FULL;
    for (int s = 0; s < REC_SLOTS; s++) {
        if (state[s] == CLEAN) return REC_READY;
        if (state[s] == UNKNOWN) r = REC_WAIT;
    }
    return r;
}

bool rec_begin(void) {
    if (slot >= 0) return false;
    for (int s = 0; s < REC_SLOTS; s++)
        if (state[s] == CLEAN) {
            slot = s;
            length = 0;
            level = 0;
            return true;
        }
    return false;
}

bool rec_active(void) { return slot >= 0; }
uint32_t rec_length(void) { return length; }
int rec_level(void) { return level; }
int rec_loudness(void) { return loudness; }

void rec_tidy(int16_t *block, bool first) {
    static int32_t dc_x, dc_y;           /* remove the microphone's constant offset */
    if (first) {
        dc_x = block[0];
        dc_y = 0;
        envelope = 600.0f;
        gain = 4.0f;
        level = 0;
    }
    float power = 0.0f;
    for (unsigned i = 0; i < REC_BLOCK; i++) {
        const int32_t x = block[i];
        dc_y = (x - dc_x) * 16 + dc_y - dc_y / 32;        /* high-pass at about 40 Hz */
        dc_x = x;
        const int32_t y = dc_y / 16;
        block[i] = (int16_t)(y > 32767 ? 32767 : y < -32768 ? -32768 : y);
        power += (float)block[i] * (float)block[i];
    }
    /* Bring voices to a steady loudness: down fast, up slowly, and leave
     * silence alone instead of turning up the hiss. */
    const float rms = sqrtf(power / (float)REC_BLOCK);
    envelope = rms > envelope ? rms : envelope * 0.985f + rms * 0.015f;
    if (envelope < 150.0f) envelope = 150.0f;
    float want = 6000.0f / envelope;
    if (want > 24.0f) want = 24.0f;
    const float step = (want - gain) / (float)REC_BLOCK;
    for (unsigned i = 0; i < REC_BLOCK; i++) {
        gain += step;
        const float v = (float)block[i] * gain;
        block[i] = (int16_t)(v > 30000.0f ? 30000.0f : v < -30000.0f ? -30000.0f : v);
    }
    const float loud = rms * gain / 60.0f;
    level = loud > 100.0f ? 100 : (int)loud;
    loudness = (int)rms;
}

bool rec_write(int16_t *block) {
    if (slot < 0 || length + REC_BLOCK > MAX_SAMPLES) return false;
    rec_tidy(block, length == 0);
    flash_do(offset_of(slot) + FLASH_PAGE_SIZE + length * 2u, (const uint8_t *)block, REC_BLOCK * 2u);
    length += REC_BLOCK;
    return length + REC_BLOCK <= MAX_SAMPLES;
}

bool rec_end(void) {
    if (slot < 0) return false;
    const int s = slot;
    slot = -1;
    if (length < MIN_SAMPLES) {
        state[s] = UNKNOWN;
        cleaning = 0;
        return false;
    }
    static union { header_t h; uint8_t bytes[FLASH_PAGE_SIZE]; } page;    /* must be in RAM */
    memset(&page, 0xFF, sizeof page);
    uint32_t newest = 0;
    for (int i = 0; i < count; i++)
        if (seqs[order[i]] > newest) newest = seqs[order[i]];
    page.h.magic = MAGIC;
    page.h.seq = newest + 1u;
    page.h.samples = length;
    page.h.crc = fwog_crc32(page.bytes, offsetof(header_t, crc));
    flash_do(offset_of(s), page.bytes, FLASH_PAGE_SIZE);
    header_t check;
    const bool ok = read_header(s, &check);
    state[s] = ok ? USED : UNKNOWN;
    seqs[s] = page.h.seq;
    cleaning = 0;
    sort();
    return ok;
}
