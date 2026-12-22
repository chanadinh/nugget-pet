#include "weather.h"
#include <string.h>
#include "acurite.h"
#include "fwog_main.h"
#include "hardware/gpio.h"
#include "hardware/sync.h"
#include "note_link.h"
#include "pico/stdlib.h"
#include "radio.h"

#define SENSOR_HZ  433920000u
#define TOO_OLD    (15u * 60u * 1000u)       /* a reading this old is no longer shown */
#define RETUNE     (2u * 60u * 1000u)        /* nothing heard for this long: set the radios up again */

static acurite_rx_t rx[2];
static uint32_t edge_at[2];
static volatile uint32_t edges[2], messages[2];
static volatile bool fresh;                  /* `heard` waits for weather_poll */
static acurite_t heard;
static volatile uint8_t heard_by;

static bool listening, known, pretending;
static uint32_t tuned_at, known_at, told_at;
static acurite_t now_out;
static int strength;                         /* of the sensor being followed, dBm */

static void on_edge(uint pin, uint32_t events) {
    const uint32_t t = time_us_32();
    const unsigned r = pin == radio_pin(1);
    const bool on = gpio_get(pin);
    const uint32_t us = t - edge_at[r];
    edge_at[r] = t;
    edges[r]++;
    if (events == (GPIO_IRQ_EDGE_RISE | GPIO_IRQ_EDGE_FALL)) {      /* two changes at once: a blip */
        rx[r].sync = rx[r].bits = 0;
        return;
    }
    acurite_t m;
    if (!acurite_edge(&rx[r], !on, us, &m)) return;
    messages[r]++;
    if (!fresh) { heard = m; heard_by = (uint8_t)r; fresh = true; }
}

void weather_pause(void) {
    for (unsigned r = 0; r < 2 && listening; r++)
        gpio_set_irq_enabled(radio_pin(r), GPIO_IRQ_EDGE_RISE | GPIO_IRQ_EDGE_FALL, false);
    listening = false;
}

static void listen(uint32_t now) {
    weather_pause();
    tuned_at = now;
    bool any = false;
    for (unsigned r = 0; r < 2; r++) {
        if (!radio_listen(r, SENSOR_HZ)) continue;
        memset(&rx[r], 0, sizeof rx[r]);
        edge_at[r] = time_us_32();
        gpio_set_irq_enabled_with_callback(radio_pin(r), GPIO_IRQ_EDGE_RISE | GPIO_IRQ_EDGE_FALL, true, on_edge);
        any = true;
    }
    listening = any;
}

static void tell(uint32_t now) {
    told_at = now;
    const uint8_t out[5] = { MSG_WEATHER, (uint8_t)now_out.tenths, (uint8_t)((uint16_t)now_out.tenths >> 8),
                             now_out.humidity, now_out.battery_low };
    fwog_link_uart_send_frame(out, sizeof out);
}

void weather_poll(uint32_t now) {
    static int best;
    static uint32_t fresh_at;
    static bool measuring;
    if (!listening ? now - tuned_at >= 5000u || !tuned_at
                   : now - tuned_at >= RETUNE && (!known || now - known_at >= RETUNE)) listen(now);

    /* The message is repeated twice more just after, long enough to see how strong it is. */
    if (fresh && !measuring) { measuring = true; fresh_at = now; best = -200; }
    if (measuring) {
        const int v = listening ? radio_level(heard_by) : -200;
        if (v > best) best = v;
        if (now - fresh_at >= 40u) {
            const acurite_t m = heard;
            const unsigned by = heard_by;
            measuring = false;
            __dmb();
            fresh = false;
            DIAG("[weather] sensor %04x on radio %u: %d.%d C, %u%%, %d dBm%s\n", m.id, by, m.tenths / 10,
                 (m.tenths < 0 ? -m.tenths : m.tenths) % 10, m.humidity, best, m.battery_low ? ", battery low" : "");
            /* A neighbour may have one too: change over only for a clearly stronger one, or when ours is gone. */
            if (!known || pretending || m.id == now_out.id || best > strength + 8 || now - known_at >= TOO_OLD) {
                now_out = m;
                strength = best;
                known = true;
                pretending = false;
                known_at = now;
                tell(now);
            }
        }
    }
    if (known && now - known_at >= (pretending ? 20000u : TOO_OLD)) known = pretending = false;
    if (known && now - told_at >= 5000u) tell(now);      /* repeated; the display forgets it after 20 s */
}

void weather_say(void) {
    DIAG("[weather] listening %d edges %lu %lu messages %lu %lu known %d", listening, (unsigned long)edges[0],
         (unsigned long)edges[1], (unsigned long)messages[0], (unsigned long)messages[1], known);
    if (known) DIAG(" tenths %d humidity %u%s", now_out.tenths, now_out.humidity, pretending ? " (made up)" : "");
    DIAG("\n");
}

void weather_pretend(int tenths, unsigned humidity) {
    now_out = (acurite_t){ .id = 0xFFFF, .tenths = (int16_t)tenths, .humidity = (uint8_t)humidity };
    known = pretending = true;
    known_at = to_ms_since_boot(get_absolute_time());
    tell(known_at);
}
