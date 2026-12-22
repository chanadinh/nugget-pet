#include "notes.h"
#include "common/crc.h"
#include "hardware/flash.h"
#include "hardware/sync.h"
#include <string.h>

/* Two sectors used in turn, just below the saved network (0x7FF000), so losing
 * power during a write leaves the one before. */
#define OFFSET(slot) (0x7FD000u + (slot) * FLASH_SECTOR_SIZE)
#define MAGIC        0x4E4F5445u
#define KEEP         8u

typedef struct { uint32_t magic, turn; uint16_t last_id, count; note_t note[KEEP]; uint32_t crc; } box_t;
_Static_assert(sizeof(box_t) <= FLASH_SECTOR_SIZE, "all notes must fit one sector");
static union { box_t box; uint8_t bytes[FLASH_SECTOR_SIZE]; } ram;
#define box ram.box

static uint32_t box_crc(const box_t *b) { return fwog_crc32((const uint8_t *)b, offsetof(box_t, crc)); }

void notes_init(void) {
    const box_t *best = NULL;
    for (unsigned i = 0; i < 2; i++) {
        const box_t *b = (const box_t *)(XIP_BASE + OFFSET(i));
        if (b->magic == MAGIC && b->count <= KEEP && b->crc == box_crc(b) &&
            (!best || (int32_t)(b->turn - best->turn) > 0)) best = b;
    }
    memset(&ram, 0, sizeof ram);
    if (best) box = *best;
}

static bool store(void) {
    box.magic = MAGIC;
    box.turn++;
    box.crc = box_crc(&box);
    const uint32_t at = OFFSET(box.turn & 1u), ints = save_and_disable_interrupts();
    flash_range_erase(at, FLASH_SECTOR_SIZE);
    flash_range_program(at, ram.bytes, FLASH_SECTOR_SIZE);
    restore_interrupts(ints);
    return !memcmp((const void *)(XIP_BASE + at), &box, sizeof box);
}

unsigned notes_unread(void) { return box.count; }
bool notes_full(void) { return box.count >= KEEP; }
const note_t *notes_first(void) { return box.count ? &box.note[0] : NULL; }

bool notes_add(const char *text, size_t length) {
    if (!length || length > NOTE_TEXT || notes_full()) return false;
    note_t *n = &box.note[box.count];
    memset(n, 0, sizeof *n);
    if (++box.last_id == 0) box.last_id = 1;
    n->id = box.last_id;
    n->length = (uint16_t)length;
    memcpy(n->text, text, length);
    box.count++;
    if (store()) return true;
    box.count--;
    return false;
}

bool notes_seen(uint16_t id) {
    if (!box.count || box.note[0].id != id) return false;
    box.count--;
    memmove(&box.note[0], &box.note[1], box.count * sizeof box.note[0]);
    memset(&box.note[box.count], 0, sizeof box.note[0]);
    store();
    return true;
}
