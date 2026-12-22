#include "radio.h"
#include <stdlib.h>
#include "fwog_main.h"
#include "pico/stdlib.h"

static cc1101_t radio[2];

static bool tune(unsigned r, uint32_t hz) {
    static bool bus;
    if (!bus) {
        bus = true;
        cc1101_bus_init(1000000u);
        cc1101_bind(&radio[0], CC1101_RADIO_CS0);
        cc1101_bind(&radio[1], CC1101_RADIO_CS1);
    }
    cc1101_t *c = &radio[r];
    bool ok = cc1101_bringup(c) && cc1101_probe(c) && cc1101_set_frequency(c, hz) &&
              cc1101_set_modulation(c, CC1101_MOD_ASK) && cc1101_set_rx_bandwidth(c, 270.0f) &&
              cc1101_set_data_rate(c, 8.0f) && cc1101_set_sync_mode(c, 0) &&
              cc1101_set_pkt_format(c, 3) && cc1101_set_length_config(c, 2) &&      /* raw signal on GDO0 */
              cc1101_write_reg(c, CC1101_REG_IOCFG0, 0x0D) &&
              cc1101_write_reg(c, 0x1B, 0x07) && cc1101_write_reg(c, 0x1C, 0x00) &&  /* gain control for on-off keying */
              cc1101_write_reg(c, 0x1D, 0x91);
    return ok && cc1101_rx(c);
}

static int level(unsigned r) {
    uint8_t v = 0;
    return cc1101_read_status(&radio[r], CC1101_STATUS_RSSI, &v) ? cc1101_rssi_dbm((int8_t)v) : -200;
}

bool radio_listen(unsigned r, uint32_t hz) { return tune(r, hz); }
unsigned radio_pin(unsigned r) { return radio[r].gdo0_pin; }
int radio_level(unsigned r) { return level(r); }

void radio_levels(void) {
    static const uint32_t bands[] = { 315000000u, 433920000u, 868350000u, 915000000u };
    for (unsigned r = 0; r < 2; r++) {
        for (unsigned b = 0; b < 4; b++) {
            board_watchdog_kick();
            if (!tune(r, bands[b])) { DIAG("[radio] %u: %lu no answer\n", r, (unsigned long)bands[b]); continue; }
            sleep_ms(20);
            int low = 0, high = -200;
            long sum = 0;
            unsigned n = 0, strong = 0;
            const absolute_time_t end = make_timeout_time_ms(2400);
            while (!time_reached(end)) {
                const int v = level(r);
                low = v < low ? v : low;
                high = v > high ? v : high;
                sum += v;
                n++;
                strong += v > -75;
                sleep_us(500);
                if (n % 512u == 0) board_watchdog_kick();
            }
            DIAG("[radio] %u: %lu lowest %d average %ld highest %d strong %u of %u\n", r, (unsigned long)bands[b],
                 low, sum / (long)n, high, strong, n);
        }
        cc1101_idle(&radio[r]);
    }
    DIAG("[radio] done\n");
}

void radio_hear(unsigned r, uint32_t hz, unsigned seconds) {
    static uint16_t pulse[1200];
    board_watchdog_kick();
    if (r > 1u || !cc1101_freq_in_band(hz) || !tune(r, hz)) { DIAG("[radio] cannot listen there\n"); return; }
    DIAG("[radio] %u: listening on %lu for %u s\n", r, (unsigned long)hz, seconds);
    unsigned n = 0, shown = 0, bursts = 0;
    int best = -200;
    bool was = gpio_get(radio[r].gdo0_pin);
    uint32_t since = time_us_32(), kick = since;
    const uint32_t from = to_ms_since_boot(get_absolute_time());
    while (to_ms_since_boot(get_absolute_time()) - from < seconds * 1000u) {
        const uint32_t now = time_us_32();
        if (now - kick > 100000u) { kick = now; board_watchdog_kick(); }
        const bool is = gpio_get(radio[r].gdo0_pin);
        const uint32_t lasted = now - since;
        if (is != was) {
            /* A short blip is noise: it starts the burst again. */
            if (lasted < 120u) n = 0;
            else if (n < sizeof pulse / sizeof pulse[0]) pulse[n++] = (uint16_t)(lasted > 65535u ? 65535u : lasted);
            was = is;
            since = now;
            if (n == 24u) best = level(r);
        } else if (n && lasted > 15000u) {
            if (n >= 40u) {
                bursts++;
                if (shown < 12u) {
                    shown++;
                    DIAG("[radio] burst at %lu ms, %d dBm, %u pulses:", (unsigned long)(to_ms_since_boot(get_absolute_time()) - from), best, n);
                    for (unsigned i = 0; i < n && i < 160u; i++) DIAG(" %u", pulse[i]);
                    DIAG("\n");
                    board_watchdog_kick();
                }
            }
            n = 0;
        }
    }
    cc1101_idle(&radio[r]);
    DIAG("[radio] done, %u bursts\n", bursts);
}

/* Radio 0 sweeps 300-348 MHz and radio 1 387-464 MHz, over and over. The first
 * four rounds learn what is always there; after that anything well above it is printed. */
#define SWEEP_STEP 250000u
void radio_sweep(unsigned seconds) {
    static const uint32_t from[2] = { 300000000u, 387000000u }, count[2] = { 193u, 309u };
    static int8_t usual[2][309];
    board_watchdog_kick();
    if (!tune(0, 315000000u) || !tune(1, 433920000u)) { DIAG("[radio] cannot listen there\n"); return; }
    for (unsigned i = 0; i < 309u; i++) usual[0][i] = usual[1][i] = -120;
    const uint32_t start = to_ms_since_boot(get_absolute_time());
    unsigned round = 0, hits = 0, late = 0;
    for (; to_ms_since_boot(get_absolute_time()) - start < seconds * 1000u; round++) {
        int best[2] = { 0, 0 };
        unsigned where[2] = { 0, 0 };
        for (unsigned i = 0; i < 309u; i++) {
            board_watchdog_kick();
            for (unsigned r = 0; r < 2; r++) {
                if (i >= count[r]) continue;
                uint8_t f[3];
                cc1101_freq_word(from[r] + i * SWEEP_STEP, CC1101_CRYSTAL_HZ, &f[0], &f[1], &f[2]);
                cc1101_idle(&radio[r]);
                for (uint8_t k = 0; k < 3; k++) cc1101_write_reg(&radio[r], (uint8_t)(0x0Du + k), f[k]);
                cc1101_strobe(&radio[r], 0x34);      /* receive; it calibrates first, about 0.8 ms */
            }
            sleep_us(2000);
            for (unsigned r = 0; r < 2; r++) {
                if (i >= count[r]) continue;
                late += cc1101_strobe(&radio[r], CC1101_STROBE_SNOP).state != CC1101_STATE_RX;
                const int v = level(r);
                if (round < 4u) { if (v > usual[r][i]) usual[r][i] = (int8_t)v; }
                else if (v - usual[r][i] > best[r]) { best[r] = v - usual[r][i]; where[r] = i; }
            }
        }
        if (round == 3u) {
            for (unsigned r = 0; r < 2; r++) {
                int high = -120, low = 0;
                for (unsigned i = 0; i < count[r]; i++) {
                    if (usual[r][i] > high) high = usual[r][i];
                    if (usual[r][i] < low) low = usual[r][i];
                }
                DIAG("[radio] %u: usual level %d to %d dBm\n", r, low, high);
            }
            DIAG("[radio] ready, %u not in time\n", late);
        }
        for (unsigned r = 0; r < 2 && round >= 4u; r++) {
            if (best[r] < 12) continue;
            hits++;
            DIAG("[radio] signal near %lu kHz, %d dBm, %d above usual, round %u\n",
                 (unsigned long)((from[r] + where[r] * SWEEP_STEP) / 1000u), usual[r][where[r]] + best[r], best[r], round);
        }
    }
    cc1101_idle(&radio[0]);
    cc1101_idle(&radio[1]);
    DIAG("[radio] done, %u rounds, %u signals\n", round, hits);
}
