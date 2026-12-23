#include "jack.h"
#include "fwog_main.h"
#include "gpio/breakout.h"
#include "hardware/clocks.h"
#include "hardware/dma.h"
#include "hardware/pio.h"
#include "pico/stdlib.h"
#include <math.h>
#include <string.h>

#define PIN_DATA PIN_IO_SPI_CS           /* 13 */
#define PIN_BITS PIN_IO_SPI_SCLK         /* 14, and 15 must follow it */
#define PIN_SIDE PIN_IO_SPI_MOSI
_Static_assert(PIN_SIDE == PIN_BITS + 1, "one side-set drives both clocks");
#define FIRST (JACK_RING * 3u / 4u)      /* this much must be waiting before it plays */

/* Two steps a bit. A word is the right side (high half) and the left one, highest bit first; the
 * side changes one bit early, as I2S wants. The top bits set the clocks: 0x08 bit clock, 0x10 side. */
static const uint16_t code[] = {
    0x7001,         /* 0: out pins, 1    side 0b10 */
    0x1840,         /* 1: jmp x-- 0      side 0b11 */
    0x6001,         /* 2: out pins, 1    side 0b00 */
    0xe82e,         /* 3: set x, 14      side 0b01 */
    0x6001,         /* 4: out pins, 1    side 0b00 */
    0x0844,         /* 5: jmp x-- 4      side 0b01 */
    0x7001,         /* 6: out pins, 1    side 0b10 */
    0xf82e,         /* 7: set x, 14      side 0b11   starts here */
};
static const pio_program_t program = { .instructions = code, .length = 8, .origin = -1 };

static uint32_t ring[JACK_RING] __attribute__((aligned(JACK_RING * 4u)));      /* the DMA wraps by itself */
static int channel = -1, sm = -1;
static unsigned offset, rate, gaps, last;
static uint32_t written, played;         /* moments since the start */
static bool on, going;
#define PART 512u
static uint8_t loudness[JACK_RING / PART];                   /* of each part of the ring */

bool jack_on(void) { return on; }
unsigned jack_rate(void) { return on ? rate : 0; }
unsigned jack_gaps(void) { return gaps; }
unsigned jack_loudness(void) { return going ? loudness[last / PART] : 0; }

static void rest(uint pin, bool level) {
    gpio_put(pin, level);
    gpio_set_dir(pin, GPIO_OUT);
    gpio_set_function(pin, GPIO_FUNC_SIO);
}

static void halt(void) {
    if (!going) return;
    going = false;
    dma_channel_abort((uint)channel);
    pio_sm_set_enabled(pio0, (uint)sm, false);
}

static void empty(void) {
    halt();
    written = played = 0;
    last = 0;
}

void jack_stop(void) {
    if (!on) return;
    empty();
    on = false;
    rest(PIN_DATA, true);                                    /* the FPGA's chip select */
    rest(PIN_BITS, false);
    rest(PIN_SIDE, false);
}

bool jack_start(unsigned hz) {
    if (on && hz == rate) return true;
    /* These lines also reach the FPGA, which takes orders from them while its window is open. */
    if (fwog_io_config_state() != FWOG_IO_CONFIG_DISABLED) return false;
    if (channel < 0) channel = dma_claim_unused_channel(false);
    if (channel < 0) return false;
    if (sm < 0) {
        if (!pio_can_add_program(pio0, &program)) return false;
        sm = pio_claim_unused_sm(pio0, false);
        if (sm < 0) return false;
        offset = pio_add_program(pio0, &program);
    }
    empty();
    rate = hz;
    gaps = 0;
    on = true;
    return true;
}

static void go(void) {                   /* from the start of the ring */
    const uint32_t divider = (uint32_t)(((uint64_t)clock_get_hz(clk_sys) * 256u / 64u + rate / 2u) / rate);     /* 64 steps a moment */
    pio_sm_config c = pio_get_default_sm_config();
    sm_config_set_wrap(&c, offset, offset + 7u);
    sm_config_set_sideset(&c, 2, false, false);
    sm_config_set_sideset_pins(&c, PIN_BITS);
    sm_config_set_out_pins(&c, PIN_DATA, 1);
    sm_config_set_out_shift(&c, false, true, 32);
    sm_config_set_fifo_join(&c, PIO_FIFO_JOIN_TX);
    sm_config_set_clkdiv_int_frac(&c, (uint16_t)(divider >> 8), (uint8_t)divider);
    pio_sm_init(pio0, (uint)sm, offset + 7u, &c);
    const uint32_t pins = 7u << PIN_DATA;
    pio_sm_set_pins_with_mask(pio0, (uint)sm, 0, pins);
    pio_sm_set_pindirs_with_mask(pio0, (uint)sm, pins, pins);
    for (uint p = PIN_DATA; p <= PIN_SIDE; p++) pio_gpio_init(pio0, p);
    dma_channel_config d = dma_channel_get_default_config((uint)channel);
    channel_config_set_dreq(&d, pio_get_dreq(pio0, (uint)sm, true));
    channel_config_set_read_increment(&d, true);
    channel_config_set_write_increment(&d, false);
    channel_config_set_ring(&d, false, 15);
    _Static_assert(sizeof ring == 1u << 15, "the ring's size for the DMA");
    dma_channel_configure((uint)channel, &d, &pio0->txf[sm], ring, 0xFFFFFFFFu, true);
    pio_sm_set_enabled(pio0, (uint)sm, true);
    last = 0;
    going = true;
}

void jack_poll(void) {
    if (!going) return;
    const unsigned at = (unsigned)(dma_channel_hw_addr((uint)channel)->read_addr - (uintptr_t)ring) / 4u % JACK_RING;
    played += (at - last) % JACK_RING;
    last = at;
    if ((int32_t)(written - played) < 64 || !dma_channel_is_busy((uint)channel)) { gaps++; empty(); }     /* fills up again first */
}

unsigned jack_room(void) {
    jack_poll();
    const uint32_t waiting = written - played;
    return !on || waiting + 16u >= JACK_RING ? 0u : JACK_RING - 16u - waiting;
}

void jack_put(const int16_t *pcm, unsigned count, unsigned sides, unsigned twice, int volume) {
    static const uint16_t loud[11] = { 0, 3, 10, 23, 41, 64, 92, 125, 164, 207, 256 };      /* like the speaker's */
    if (!on || count * twice > jack_room()) return;
    const int by = loud[volume < 0 ? 0 : volume > 10 ? 10 : volume];
    for (unsigned i = 0; i < count; i++) {
        const int left = pcm[i * sides] * by / 256, right = pcm[i * sides + sides - 1u] * by / 256;
        if (i % 4u == 0) {                                   /* a few say enough; counted like the display's music.c */
            static unsigned sum, n;
            const int v = (pcm[i * sides] + pcm[i * sides + sides - 1u]) / 2;
            sum += (unsigned)(v < 0 ? -v : v) / 16u;
            if (++n == 16u) {
                uint8_t *l = &loudness[written % JACK_RING / PART];
                const unsigned now = sum / 32u > 255u ? 255u : sum / 32u;
                *l = (uint8_t)((3u * *l + now) / 4u);
                sum = n = 0;
            }
        }
        for (unsigned k = 0; k < twice; k++) ring[written++ % JACK_RING] = (uint32_t)(uint16_t)right << 16 | (uint16_t)left;
    }
    if (!going && written >= FIRST) go();
}

/* Rising edges on a pin in a hundredth of a second. */
static unsigned __not_in_flash_func(edges)(uint pin) {
    unsigned n = 0;
    uint32_t was = 1;
    const uint32_t from = time_us_32();
    while (time_us_32() - from < 10000u)
        for (unsigned i = 0; i < 64u; i++) {
            const uint32_t is = sio_hw->gpio_in >> pin & 1u;
            n += is & ~was;
            was = is;
        }
    return n;
}

void jack_test(void) {
    static const struct { uint8_t pin; const char *name; } pin[] = {
        { PIN_BITS, "14 bit clock, out" }, { PIN_SIDE, "15 left/right, out" }, { PIN_DATA, "13 data, out" },
        { PIN_IO_GPIO_IN, "26 in" }, { PIN_IO_SPI_MISO, "12 in" }, { PIN_IO_UART_CTS, "10 in" } };
    if (on || !jack_start(44100u)) { DIAG("[jack] busy: switch the radio off first\n"); return; }
    int16_t part[100];
    unsigned told = 0, at = 0;
    const uint32_t from = to_ms_since_boot(get_absolute_time());
    while (to_ms_since_boot(get_absolute_time()) - from < 2000u) {
        while (jack_room() >= 100u) {                        /* 441 Hz: a hundred moments a wave */
            for (unsigned i = 0; i < 100u; i++) part[i] = (int16_t)(8000.0f * sinf(6.2831853f * (float)i / 100.0f));
            jack_put(part, 100u, 1u, 1u, 5);
            at += 100u;
        }
        board_watchdog_kick();
        if (going && at > 2u * JACK_RING && told < sizeof pin / sizeof pin[0]) {
            const unsigned n = edges(pin[told].pin);
            DIAG("[jack] GPIO %s: %u00 a second\n", pin[told].name, n);
            told++;
        }
    }
    DIAG("[jack] wanted 1411200 and 44100; gaps %u\n", gaps);
    jack_stop();
}
