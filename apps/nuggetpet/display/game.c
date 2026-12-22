/* Flash from GAME_FLASH: one sector that describes the game, two copies of its
 * battery save used in turn, then the game itself. */
#include "game.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "common/crc.h"
#include "fwog_display.h"
#include "hardware/flash.h"
#include "hardware/sync.h"
#include "lcd/st7789.h"
#include "pico/stdlib.h"
#include "rec.h"
#ifndef HOST_TEST
#include "hardware/dma.h"
#include "hardware/spi.h"
#endif

#define SAVE_AT(k)  (GAME_FLASH + 0x1000u + (k) * 0x9000u)
#define ROM_AT      0xD80000u
#define ROM_MOST    0x200000u
#define RAM_MOST    0x8000u
#define GAME_MAGIC  0x47474443u          /* "CDGG" */
#define SAVE_MAGIC  0x53474443u          /* "CDGS" */
_Static_assert(ROM_AT + ROM_MOST <= PICO_FLASH_SIZE_BYTES - 2u * FLASH_SECTOR_SIZE, "clear of the saved pet");
_Static_assert(SAVE_AT(2) <= ROM_AT, "saves must fit");

typedef struct { uint32_t magic, size, rom_crc, crc; } game_t;
typedef struct { uint32_t magic, seq, rom_crc, size, ram_crc, crc; } save_t;

static const uint8_t *stored(uint32_t offset) { return (const uint8_t *)(XIP_BASE + offset); }
#define GAME_ROM ((const uint8_t *)(XIP_BASE + ROM_AT))

/* The busiest parts run from memory instead of flash. */
struct gb_s;
#ifndef HOST_TEST
#define FAST(name) __attribute__((section(".time_critical." #name)))
void FAST(gb_step) __gb_step_cpu(struct gb_s *gb);
void FAST(gb_line) __gb_draw_line(struct gb_s *gb);
uint8_t FAST(gb_read) __gb_read(struct gb_s *gb, uint16_t addr);
void FAST(gb_write) __gb_write(struct gb_s *gb, uint_fast16_t addr, uint8_t val);
uint8_t FAST(gb_cb) __gb_execute_cb(struct gb_s *gb);
#else
#define FAST(name)
#endif
#define AUDIO_SAMPLE_RATE 8000
#define MINIGB_APU_AUDIO_FORMAT_S16SYS
#include "minigb_apu.h"
static struct minigb_apu_ctx apu;
static uint8_t audio_read(const uint16_t a) { return minigb_apu_audio_read(&apu, a); }
static void audio_write(const uint16_t a, const uint8_t v) { minigb_apu_audio_write(&apu, a, v); }
#define ENABLE_SOUND 1
#define PEANUT_GB_12_COLOUR 0
#define PEANUT_GB_HIGH_LCD_ACCURACY 0
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wconversion"
#pragma GCC diagnostic ignored "-Wsign-conversion"
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wshadow"
#include "peanut_gb.h"
#pragma GCC diagnostic pop

typedef struct {
    struct gb_s gb;
    uint8_t ram[RAM_MOST];
    uint16_t line[2][240];
} work_t;
static work_t *w;
static uint32_t ram_size, dirty_at;
static bool dirty;
/* Pokémon draws in the first 8 KB of its 32 KB save memory all the time and keeps the real save in the rest, so
 * changes in only that part are stored now and then instead of at once. Leaving and powering off store everything. */
#define SCRATCH_EVERY_MS 120000u
static bool dirty_real;
static uint32_t stored_at;
static uint16_t shade[4];
static const char *problem;

/* ---- flash ---- */
static void flash_do(uint32_t offset, const uint8_t *data, size_t bytes) {      /* data must be in memory */
    st7789_dma_wait();
    const uint32_t irq = save_and_disable_interrupts();
    if (data) flash_range_program(offset, data, bytes);
    else flash_range_erase(offset, bytes);
    restore_interrupts(irq);
}

bool game_ready(void) {
    game_t g;
    memcpy(&g, stored(GAME_FLASH), sizeof g);
    return g.magic == GAME_MAGIC && g.size <= ROM_MOST && g.crc == fwog_crc32((const uint8_t *)&g, offsetof(game_t, crc));
}

static uint32_t rom_crc(void) { game_t g; memcpy(&g, stored(GAME_FLASH), sizeof g); return g.rom_crc; }

static bool save_read(unsigned k, save_t *s) {
    memcpy(s, stored(SAVE_AT(k)), sizeof *s);
    return s->magic == SAVE_MAGIC && s->crc == fwog_crc32((const uint8_t *)s, offsetof(save_t, crc)) &&
           s->rom_crc == rom_crc() && s->size == ram_size && s->ram_crc == fwog_crc32(stored(SAVE_AT(k) + FLASH_PAGE_SIZE), s->size);
}

static int save_newest(save_t *best) {
    int found = -1;
    save_t s;
    for (unsigned k = 0; k < 2; k++)
        if (save_read(k, &s) && (found < 0 || (int32_t)(s.seq - best->seq) > 0)) { *best = s; found = (int)k; }
    return found;
}

/* About 0.4 s. The older copy is replaced, so losing power costs this save at most. */
static void save_write(void) {
    dirty = dirty_real = false;
    stored_at = to_ms_since_boot(get_absolute_time());
    save_t last;
    const int newest = save_newest(&last);
    const uint32_t base = SAVE_AT(newest == 0 ? 1u : 0u);
    for (uint32_t o = 0; o < 0x9000u; o += FLASH_SECTOR_SIZE) flash_do(base + o, NULL, FLASH_SECTOR_SIZE);
    for (uint32_t o = 0; o < ram_size; o += FLASH_PAGE_SIZE) flash_do(base + FLASH_PAGE_SIZE + o, w->ram + o, FLASH_PAGE_SIZE);
    static union { save_t s; uint8_t bytes[FLASH_PAGE_SIZE]; } page;
    memset(&page, 0xFF, sizeof page);
    page.s = (save_t){ .magic = SAVE_MAGIC, .seq = newest < 0 ? 1u : last.seq + 1u, .rom_crc = rom_crc(), .size = ram_size,
                       .ram_crc = fwog_crc32(w->ram, ram_size) };
    page.s.crc = fwog_crc32(page.bytes, offsetof(save_t, crc));
    flash_do(base, page.bytes, FLASH_PAGE_SIZE);
    save_t check;
    DIAG("[game] saved %d\n", save_read(newest == 0 ? 1u : 0u, &check));
}

/* ---- what the emulator asks for ---- */
static uint8_t rom_read(struct gb_s *gb, const uint_fast32_t a) { (void)gb; return GAME_ROM[a]; }
static uint8_t FAST(ram_read) ram_read(struct gb_s *gb, const uint_fast32_t a) { (void)gb; return a < ram_size ? w->ram[a] : 0xFFu; }
static void FAST(ram_write) ram_write(struct gb_s *gb, const uint_fast32_t a, const uint8_t v) {
    (void)gb;
    if (a >= ram_size || w->ram[a] == v) return;
    w->ram[a] = v;
    dirty = true;
    if (a >= 0x2000u || ram_size <= 0x2000u) dirty_real = true;
    dirty_at = to_ms_since_boot(get_absolute_time());
}
static void on_error(struct gb_s *gb, const enum gb_error_e e, const uint16_t a) {
    (void)gb;
    if (e == GB_INVALID_OPCODE || !problem) DIAG("[game] error %d at %04x\n", (int)e, a);
    problem = "error";
}

/* ---- the picture: 160 x 144 dots, drawn 240 x 216 ---- */
#define LEFT 40u
#define TOP  12u
#ifdef HOST_TEST
static void picture_begin(void) {}
static void picture_end(void) {}
static void send_line(unsigned row, const uint16_t *px) { st7789_set_window(LEFT, (uint16_t)(TOP + row), 240, 1); st7789_blit(px, 240); }
#else
static int dma = -1;
static void picture_begin(void) {
    st7789_set_window(LEFT, TOP, 240, 216);
    gpio_put(PIN_LCD_CS, 0);
    gpio_put(PIN_LCD_DC, 0);
    const uint8_t c = 0x2C;                          /* the rest of the picture follows */
    spi_write_blocking(FWOG_LCD_SPI, &c, 1);
    gpio_put(PIN_LCD_DC, 1);
    spi_set_format(FWOG_LCD_SPI, 16, SPI_CPOL_0, SPI_CPHA_0, SPI_MSB_FIRST);
}
static void FAST(send_line) send_line(unsigned row, const uint16_t *px) {
    (void)row;
    dma_channel_wait_for_finish_blocking((uint)dma);
    dma_channel_transfer_from_buffer_now((uint)dma, px, 240);
}
static void picture_end(void) {
    dma_channel_wait_for_finish_blocking((uint)dma);
    while (spi_is_busy(FWOG_LCD_SPI)) tight_loop_contents();
    spi_set_format(FWOG_LCD_SPI, 8, SPI_CPOL_0, SPI_CPHA_0, SPI_MSB_FIRST);
    while (spi_is_readable(FWOG_LCD_SPI)) (void)spi_get_hw(FWOG_LCD_SPI)->dr;
    gpio_put(PIN_LCD_CS, 1);
}
#endif

static unsigned rows;                                /* sent so far in this picture */
static void FAST(on_line) on_line(struct gb_s *gb, const uint8_t *px, const uint_fast8_t y) {
    (void)gb;
    static unsigned which;
    const unsigned until = ((unsigned)y + 1u) * 3u / 2u;
#ifndef HOST_TEST
    dma_channel_wait_for_finish_blocking((uint)dma); /* the other line may still be read */
#endif
    uint16_t *line = w->line[which ^= 1u], *o = line;
    for (unsigned x = 0; x < 160; x += 2, o += 3) {
        const uint16_t a = shade[px[x] & 3u], b = shade[px[x + 1] & 3u];
        o[0] = a;
        o[1] = b;
        o[2] = b;
    }
    while (rows < until) send_line(rows++, line);
}

/* ---- the sound: written into a ring just ahead of what is playing ---- */
#define RING_LOG2 11u                                /* 1024 samples, 128 ms */
#define RING      (1u << (RING_LOG2 - 1u))
#define AHEAD     360u                               /* 45 ms */
static int16_t ring[RING] __attribute__((aligned(1u << RING_LOG2)));
static unsigned ring_put;
static int loud;                                     /* volume in 1/256ths; 0 is no sound at all */
static uint32_t sound_us;

static void sound_start(int volume) {
    loud = volume ? (int)(i2s_audio_volume_multiplier(volume, 1.0f) * 256.0f) : 0;
    memset(ring, 0, sizeof ring);
    ring_put = 0;
    if (loud && !i2s_audio_start_ring(ring, RING_LOG2)) loud = 0;
}

static void sound_more(void) {
    if (!loud) return;
    const uint32_t from = time_us_32();
    static int16_t piece[140];                         /* AUDIO_SAMPLES is 133 */
    for (int k = 0; k < 3; k++) {
        const unsigned playing = (unsigned)(i2s_audio_ring_at() - ring) % RING;
        unsigned ahead = (ring_put - playing) % RING;
        if (ahead > RING - 200u) { ring_put = (playing + 32u) % RING; ahead = 32; }      /* it overtook us */
        if (ahead >= AHEAD) break;
        minigb_apu_audio_callback(&apu, piece);
        static int32_t slow;
        for (unsigned i = 0; i < AUDIO_SAMPLES; i++) {
            slow += ((int32_t)piece[i] * 256 - slow) / 256;                              /* no constant offset */
            int32_t v = (piece[i] - (slow >> 8)) * loud >> 8;
            v = v > 32767 ? 32767 : v < -32768 ? -32768 : v;
            ring[ring_put] = (int16_t)v;
            ring_put = (ring_put + 1u) % RING;
        }
    }
    sound_us += time_us_32() - from;
}

static void sound_hush(void) { memset(ring, 0, sizeof ring); }      /* it would repeat while nothing else runs */

/* ---- tilting is the direction pad ---- */
static bool sensor_ok;
static int32_t mg[3];
static float level_x, level_y;                       /* how it was held at the start */
static unsigned settle;

static void feel(uint8_t *pad) {
    static lis3dh_sample_t raw;
    if (!sensor_ok || !lis3dh_process(LIS3DH_MOVE_THRESHOLD_DEFAULT, &raw, NULL)) return;
    const int16_t now[3] = { raw.x, raw.y, raw.z };
    for (int i = 0; i < 3; i++) {
        const int32_t v = lis3dh_raw_to_mg(now[i], LIS3DH_RANGE_4G);
        mg[i] = settle < 3u ? v : (mg[i] * 2 + v) / 3;
    }
    const float x = (float)mg[0], y = atan2f((float)mg[2], (float)-mg[1]) * 1000.0f;     /* right side down; leaning back */
    if (settle < 30u) {                              /* the first half second */
        settle++;
        level_x += (x - level_x) / (float)settle;
        level_y += (y - level_y) / (float)settle;
        return;
    }
    float dx = x - level_x, dy = y - level_y;
    if (dy > 3141.6f) dy -= 6283.2f;
    if (dy < -3141.6f) dy += 6283.2f;
    static uint8_t held;
    const float ax = fabsf(dx), ay = fabsf(dy);
    /* About 11 degrees starts a step, 7 keeps it; only one direction at a time. */
    const float need = held ? 120.0f : 190.0f;
    if (ax < need && ay < need) held = 0;
    else if (ax > ay * ((held & (JOYPAD_UP | JOYPAD_DOWN)) ? 1.4f : 1.0f)) held = dx > 0 ? JOYPAD_RIGHT : JOYPAD_LEFT;
    else held = dy > 0 ? JOYPAD_UP : JOYPAD_DOWN;
    *pad |= held;
}

bool game_play(void *memory, size_t size, bool gold, int volume, bool (*background)(int *phone)) {
    if (!game_ready() || size < sizeof(work_t)) return false;
    w = memory;
    memset(w, 0, sizeof *w);
    problem = NULL;
    static const uint16_t pink[4] = { 0xFF3C, 0xFC36, 0x9A8E, 0x3086 }, golden[4] = { 0xFF96, 0xF5E8, 0x9A84, 0x30C2 };
    memcpy(shade, gold ? golden : pink, sizeof shade);

    minigb_apu_audio_init(&apu);
    if (gb_init(&w->gb, rom_read, ram_read, ram_write, on_error, NULL) != GB_INIT_NO_ERROR) { DIAG("[game] cannot start\n"); return false; }
    size_t need = 0;
    if (gb_get_save_size_s(&w->gb, &need) != 0 || need > RAM_MOST) { DIAG("[game] save too big\n"); return false; }
    ram_size = (uint32_t)need;
    save_t s;
    const int k = ram_size ? save_newest(&s) : -1;
    if (k >= 0) memcpy(w->ram, stored(SAVE_AT((unsigned)k) + FLASH_PAGE_SIZE), ram_size);
    else memset(w->ram, 0xFF, ram_size);
    dirty = dirty_real = false;
    stored_at = to_ms_since_boot(get_absolute_time());
    gb_init_lcd(&w->gb, on_line);
    DIAG("[game] start, save memory %lu, save found %d\n", (unsigned long)ram_size, k >= 0);

#ifndef HOST_TEST
    dma = dma_claim_unused_channel(false);
    if (dma < 0) return false;
    dma_channel_config c = dma_channel_get_default_config((uint)dma);
    channel_config_set_transfer_data_size(&c, DMA_SIZE_16);
    channel_config_set_read_increment(&c, true);
    channel_config_set_write_increment(&c, false);
    channel_config_set_dreq(&c, spi_get_dreq(FWOG_LCD_SPI, true));
    dma_channel_configure((uint)dma, &c, &spi_get_hw(FWOG_LCD_SPI)->dr, NULL, 0, false);
#endif
    st7789_clear(0);
    st7789_dma_wait();
    lis3dh_init();
    sensor_ok = lis3dh_configure(LIS3DH_RANGE_4G);
    settle = 0;
    level_x = level_y = 0.0f;

    sound_start(volume);

    uint32_t due = time_us_32(), said = due, frames = 0, drawn = 0, busy = 0, skipped = 0;
    uint32_t red_at = 0;
    bool red_armed = false, leaving = false;
    uint8_t usb_pad = 0;
    uint32_t usb_until = 0;
    while (true) {
        const uint32_t now = to_ms_since_boot(get_absolute_time());
        const fwog_power_t power = fwog_power_poll(now);
        const uint8_t down = power.buttons.down;
        if (power.progress >= 40u) { leaving = true; break; }
        if (power.buttons.pressed & FWOG_BTN_BIT(FWOG_BTN_RED)) { red_at = now; red_armed = true; }
        if ((power.buttons.released & FWOG_BTN_BIT(FWOG_BTN_RED)) && red_armed) {
            red_armed = false;
            if (now - red_at < 800u) break;
        }
        int phone = -1;
        if (background && background(&phone)) break;
        uint8_t pad = 0;                             /* 1 = pressed here */
        if (down & FWOG_BTN_BIT(FWOG_BTN_BLUE))   pad |= JOYPAD_A;
        if (down & FWOG_BTN_BIT(FWOG_BTN_GREEN))  pad |= JOYPAD_B;
        if (down & FWOG_BTN_BIT(FWOG_BTN_YELLOW)) pad |= JOYPAD_START;
        if (down & FWOG_BTN_BIT(FWOG_BTN_GRAY))   pad |= JOYPAD_SELECT;
        if (phone >= 0) pad |= (uint8_t)phone;
        else feel(&pad);
        /* Testing over USB: b g y a, arrows as 4 6 8 2, r leaves. */
        const int key = getchar_timeout_us(0);
        if (key == 'r') break;
        static const char keys[] = "bgya6482";
        static const uint8_t what[] = { JOYPAD_A, JOYPAD_B, JOYPAD_START, JOYPAD_SELECT, JOYPAD_RIGHT, JOYPAD_LEFT, JOYPAD_UP, JOYPAD_DOWN };
        for (unsigned i = 0; key > 0 && i < 8; i++) if (key == keys[i]) { usb_pad = what[i]; usb_until = now + 150u; }
        if ((int32_t)(usb_until - now) > 0) pad |= usb_pad;
        w->gb.direct.joypad = (uint8_t)~pad;

        /* 59.7 pictures a second; when behind, the game goes on but the picture is left out. */
        const int32_t late = (int32_t)(time_us_32() - due);
        const bool draw = late < 4000 || skipped >= 3u;
        skipped = draw ? 0 : skipped + 1u;
        w->gb.display.lcd_draw_line = draw ? on_line : NULL;
        const uint32_t from = time_us_32();
        rows = 0;
        if (draw) picture_begin();
        gb_run_frame(&w->gb);
        if (draw) {
            static const uint16_t none[240];
            while (rows < 216u) send_line(rows++, none);         /* the game's screen was off */
            picture_end();
            drawn++;
        }
        sound_more();
        busy += time_us_32() - from;
        frames++;
        due += 16743u;
        if (late > 100000) due = time_us_32();       /* too slow: do not try to catch up */
        while ((int32_t)(due - time_us_32()) > 0) sleep_us(100);
        if (dirty && now - dirty_at > 1500u && (dirty_real || now - stored_at > SCRATCH_EVERY_MS)) { sound_hush(); save_write(); due = time_us_32(); }
        const uint32_t since = time_us_32() - said;
        if (since >= 5000000u) {
            DIAG("[game] %lu.%lu frames a second, %lu drawn, %lu us each, sound %lu us, tilt %d %d\n", (unsigned long)(frames * 1000000ull / since),
                 (unsigned long)(frames * 10000000ull / since % 10u), (unsigned long)(drawn * 1000000ull / since),
                 (unsigned long)(busy / frames), (unsigned long)(sound_us / frames), (int)mg[0], (int)mg[2]);
            said = time_us_32();
            frames = drawn = busy = sound_us = 0;
        }
    }
    if (loud) i2s_audio_stop();
    if (dirty) save_write();
#ifndef HOST_TEST
    dma_channel_unclaim((uint)dma);
#endif
    DIAG("[game] stop\n");
    return leaving;
}

/* ---- receiving a game ----
 * After the byte 0x02: size, CRC and inverted size (4 bytes each, low first), then
 * the game in 4096-byte pieces. Each step is answered with a line. */
static bool take(uint8_t *to, size_t n) {
    for (size_t i = 0; i < n; i++) {
        const int c = getchar_timeout_us(3000000);
        if (c < 0) return false;
        to[i] = (uint8_t)c;
    }
    return true;
}

bool game_receive(void *memory, size_t size) {
    uint8_t *piece = memory;
    uint32_t head[3];
    if (size < FLASH_SECTOR_SIZE) return false;
    DIAG("[game] ready\n");
    if (!take((uint8_t *)head, sizeof head) || head[0] != ~head[2] || head[0] < 0x8000u || head[0] > ROM_MOST ||
        head[0] % FLASH_SECTOR_SIZE) { DIAG("[game] refused: size\n"); return false; }
    /* Recordings used to reach into this space. */
    for (uint32_t o = GAME_FLASH; o < PICO_FLASH_SIZE_BYTES - 0x10000u; o += 0xF0000u)
        if (*(const uint32_t *)(const void *)stored(o) == 0x43445631u) { DIAG("[game] refused: a recording is there\n"); return false; }
    flash_do(GAME_FLASH, NULL, FLASH_SECTOR_SIZE);   /* no game until all of it is here */
    DIAG("[game] go\n");
    for (uint32_t o = 0; o < head[0]; o += FLASH_SECTOR_SIZE) {
        if (!take(piece, FLASH_SECTOR_SIZE)) { DIAG("[game] refused: stopped at %lu\n", (unsigned long)o); return false; }
        if (memcmp(piece, stored(ROM_AT + o), FLASH_SECTOR_SIZE) != 0) {
            flash_do(ROM_AT + o, NULL, FLASH_SECTOR_SIZE);
            flash_do(ROM_AT + o, piece, FLASH_SECTOR_SIZE);
        }
        DIAG("[game] got %lu\n", (unsigned long)(o + FLASH_SECTOR_SIZE));
    }
    if (fwog_crc32(GAME_ROM, head[0]) != head[1]) { DIAG("[game] refused: damaged\n"); return false; }
    memset(piece, 0xFF, FLASH_PAGE_SIZE);
    game_t g = { .magic = GAME_MAGIC, .size = head[0], .rom_crc = head[1] };
    g.crc = fwog_crc32((const uint8_t *)&g, offsetof(game_t, crc));
    memcpy(piece, &g, sizeof g);
    flash_do(GAME_FLASH, piece, FLASH_PAGE_SIZE);
    DIAG("[game] stored %d\n", game_ready());
    return game_ready();
}
