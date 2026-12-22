#include "music.h"
#include "fwog_display.h"
#include "common/link/link_uart.h"
#include "hardware/uart.h"
#include "note_link.h"
#include <string.h>

#define FIRST (MUSIC_RING * 3u / 4u)     /* this much must be waiting before it plays */
#define QUIET_MS 3000u                   /* the main processor stopped sending */

static int16_t *ring;
static uint8_t id, refused;              /* 0: none */
static bool playing;
static uint32_t base, written, read_at;  /* sample numbers, counted by the sender */
static unsigned last, rate, gaps;
static uint32_t heard_at, told_at;
static bool heard_new;
#define PART 512u
static uint8_t loudness[MUSIC_RING / PART];                  /* of each part of the ring, before the volume */

void music_init(int16_t *space, size_t bytes) {
    const uintptr_t size = MUSIC_RING * sizeof ring[0];
    const uintptr_t at = ((uintptr_t)space + size - 1u) & ~(size - 1u);
    if (at + size <= (uintptr_t)space + bytes) ring = (int16_t *)at;
}

bool music_on(void) { return id != 0; }
unsigned music_gaps(void) { return gaps; }
unsigned music_loudness(void) { return playing ? loudness[last / PART] : 0; }

static void silence(void) {
    if (playing) i2s_audio_stop();
    playing = false;
}

/* Fill up again before playing on. */
static void again(uint32_t from) {
    silence();
    base = written = read_at = from;
    last = 0;
}

void music_stop(void) {
    if (!id) return;
    silence();
    refused = id;
    id = 0;
}

void music_data(const uint8_t *m, size_t length, int volume) {
    if (!ring || length < 8u || (length & 1u) || !m[1] || m[1] == refused) return;
    const uint32_t at = (uint32_t)m[4] | (uint32_t)m[5] << 8 | (uint32_t)m[6] << 16 | (uint32_t)m[7] << 24;
    const unsigned hz = m[2] | (unsigned)m[3] << 8, count = (unsigned)(length - 8u) / 2u;
    if (hz < 8000u || hz > 48000u) return;
    heard_new = true;
    if (m[1] != id || hz != rate || at != written) {      /* a new radio, or a message was lost */
        if (id && m[1] == id && hz == rate) gaps++;
        if (!id) { i2s_audio_stop(); gaps = 0; }
        id = m[1];
        rate = hz;
        again(at);
    }
    if (written + count - read_at > MUSIC_RING) return;   /* more than we asked for */
    const int loud = volume > 0 ? (int)(i2s_audio_volume_multiplier(volume, 1.0f) * 256.0f) : 0;
    for (unsigned i = 0; i < count; i++) {
        const int16_t v = (int16_t)(m[8u + 2u * i] | m[9u + 2u * i] << 8);
        ring[(written - base + i) % MUSIC_RING] = (int16_t)(v * loud / 256);
    }
    for (unsigned i = 0; i + 64u <= count; i += 64u) {        /* a few samples say enough */
        unsigned sum = 0;
        for (unsigned k = 0; k < 64u; k += 4u) {
            const int v = (int16_t)(m[8u + 2u * (i + k)] | m[9u + 2u * (i + k)] << 8);
            sum += (unsigned)(v < 0 ? -v : v) / 16u;
        }
        uint8_t *l = &loudness[(written - base + i) % MUSIC_RING / PART];
        const unsigned now = sum / 32u > 255u ? 255u : sum / 32u;
        *l = (uint8_t)((3u * *l + now) / 4u);
    }
    written += count;
}

static void tell(uint32_t now) {
    if (now - told_at < 10u || (!id && !refused)) return;
    if (!id && now - told_at < 200u) return;
    if (!(uart_get_hw(FWOG_LINK_UART)->fr & UART_UARTFR_TXFE_BITS)) return;
    told_at = now;
    const uint32_t want = read_at + MUSIC_RING - 64u;     /* the first sample there is no room for */
    const uint8_t out[7] = { MSG_WANT, id ? id : refused, id != 0, (uint8_t)want, (uint8_t)(want >> 8), (uint8_t)(want >> 16), (uint8_t)(want >> 24) };
    fwog_link_uart_send_frame(out, sizeof out);
}

void music_poll(uint32_t now) {
    if (heard_new) { heard_new = false; heard_at = now; }
    if (id && now - heard_at > QUIET_MS) { silence(); id = 0; }
    if (!id && refused && now - heard_at > QUIET_MS) refused = 0;
    if (playing && i2s_audio_is_parked()) { playing = false; gaps++; again(written); }     /* another sound cut in */
    if (playing) {
        const unsigned at = (unsigned)(i2s_audio_ring_at() - ring) % MUSIC_RING;
        read_at += (at - last) % MUSIC_RING;
        last = at;
        if ((int32_t)(written - read_at) < 32) { gaps++; again(written); }
    } else if (id && written - read_at >= FIRST) {
        i2s_audio_set_rate(rate);
        last = 0;
        playing = i2s_audio_start_ring(ring, 15u);
    }
    tell(now);
}
