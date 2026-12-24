#include "tuner.h"
#include "common/link/link_frame.h"
#include "common/link/link_uart.h"
#include "fwog_main.h"
#include "helix/mp3dec.h"
#include "jack.h"
#include "note_link.h"
#include "pico/stdlib.h"
#include <string.h>

#define FRAME_MOST 1500u                 /* an MP3 frame is at most 1441 bytes */
#define FIRST      12000u                /* bytes waiting before the first sound */

static uint8_t in[49152];                /* 3 seconds at 128 kbps */
static unsigned from, to;
static uint32_t received, eaten;
static HMP3Decoder mp3;
static uint8_t id;
static bool running, refused;
static uint32_t sent, want;              /* samples */
static uint32_t want_at;                 /* when the display last said so */
static unsigned frames, errors, waits, rate;

/* Decoded music waits here while the last lot is on its way: the display takes it only
 * between two drawings, and decoding must not stand still meanwhile. */
#define LOT 3456u                        /* three frames */
static int16_t pcm[LOT];
static unsigned pcm_count, pcm_rate;
static bool jack;                        /* the music goes to the I2S board */
static int jack_volume;

bool tuner_on(void) { return mp3 != 0; }

bool tuner_start(void) {
    tuner_stop();
    mp3 = MP3InitDecoder();
    if (!mp3) return false;
    if (!++id) id = 1;
    from = to = 0;
    received = eaten = sent = want = 0;
    pcm_count = 0;
    frames = errors = waits = rate = 0;
    running = refused = false;
    return true;
}

void tuner_stop(void) {
    if (mp3) MP3FreeDecoder(mp3);
    mp3 = 0;
    jack_stop();
}

void tuner_flush(void) {
    if (!mp3) return;
    MP3FreeDecoder(mp3);
    mp3 = MP3InitDecoder();
    if (!++id) id = 1;
    from = to = pcm_count = 0;
    eaten = received;
    sent = want = 0;
    running = false;
    jack_stop();
}

void tuner_jack(bool on, int volume) {
    jack_volume = volume;
    if (on == jack) return;
    jack = on;
    pcm_count = 0;
    refused = false;
    if (!++id) id = 1;                   /* the display starts afresh, or falls silent by itself */
    sent = want = 0;
    if (!on) jack_stop();
}

uint32_t tuner_allowed(void) { return eaten + sizeof in; }

uint32_t tuner_eaten(void) { return eaten; }

void tuner_bytes(const uint8_t *data, unsigned count) {
    if (!mp3) return;
    if (to + count > sizeof in) {
        memmove(in, in + from, to - from);
        to -= from;
        from = 0;
        if (count > sizeof in - to) { errors++; count = sizeof in - to; }
    }
    memcpy(in + to, data, count);
    to += count;
    received += count;
}

void tuner_want(const uint8_t *m) {
    if (m[1] != id) return;
    want_at = time_us_32();
    if (!m[2]) refused = true;
    else want = (uint32_t)m[3] | (uint32_t)m[4] << 8 | (uint32_t)m[5] << 16 | (uint32_t)m[6] << 24;
}

/* Both sides in one, for one speaker. Slow ones are doubled, to a speed the speaker's chip knows. */
static void keep(const short *out, const MP3FrameInfo *info) {
    const unsigned n = (unsigned)(info->outputSamps / info->nChans), twice = info->samprate < 32000 ? 2u : 1u;
    pcm_rate = (unsigned)info->samprate * twice;
    for (unsigned i = 0; i < n; i++) {
        const int v = info->nChans == 2 ? (out[2u * i] + out[2u * i + 1u]) / 2 : out[i];
        for (unsigned k = 0; k < twice; k++) pcm[pcm_count++] = (int16_t)v;
    }
}

static void send(void) {
    static uint8_t m[8u + 2u * 1152u], lot[3u * (sizeof m + FWOG_LINK_OVERHEAD)];
    if (!pcm_count || fwog_link_uart_busy()) return;
    if (sent && time_us_32() - want_at > 1000000u) {           /* it missed the start, or restarted */
        if (!++id) id = 1;
        sent = want = 0;
    }
    if (sent && (int32_t)(want - sent) < (int32_t)pcm_count) return;      /* the display has enough */
    if (!sent) want_at = time_us_32();
    size_t size = 0;
    for (unsigned at = 0; at < pcm_count;) {
        const unsigned count = pcm_count - at < 1152u ? pcm_count - at : 1152u;
        m[0] = MSG_MUSIC;
        m[1] = id;
        m[2] = (uint8_t)pcm_rate;
        m[3] = (uint8_t)(pcm_rate >> 8);
        for (unsigned k = 0; k < 4u; k++) m[4u + k] = (uint8_t)(sent >> (8u * k));
        memcpy(m + 8, pcm + at, 2u * count);
        size += fwog_link_encode(lot + size, sizeof lot - size, m, 8u + 2u * count);
        sent += count;
        at += count;
    }
    rate = pcm_rate;
    pcm_count = 0;
    fwog_link_uart_write_dma(lot, size);
}

bool tuner_poll(void) {
    static short out[2304];
    if (!mp3) return true;
    if (refused) return false;
    if (jack) jack_poll();
    if (!running) {
        if (to - from < FIRST) return true;
        running = true;
    }
    if (!jack) send();
    if (jack ? jack_on() && jack_room() < 2304u : pcm_count + 1152u > LOT) return true;      /* no room for another frame */
    if (to - from < FRAME_MOST) { running = false; waits++; return true; }
    unsigned char *p = in + from;
    int left = (int)(to - from);
    const int skip = MP3FindSyncWord(p, left);
    if (skip) {
        const unsigned n = skip > 0 ? (unsigned)skip : (unsigned)left - 1u;
        from += n;
        eaten += n;
        if (skip < 0 || left - skip < (int)FRAME_MOST) return true;
        p += n;
        left -= skip;
    }
    const int before = left, r = MP3Decode(mp3, &p, &left, out, 0);
    unsigned used = (unsigned)(before - left);
    if (r && !used) used = 1;
    from += used;
    eaten += used;
    MP3FrameInfo info;
    MP3GetLastFrameInfo(mp3, &info);
    if (r) errors++;
    else if (info.nChans >= 1 && info.nChans <= 2 && info.samprate >= 16000 && info.samprate <= 48000 && info.outputSamps > 0 && info.outputSamps <= 2304) {
        frames++;
        if (jack) {
            const unsigned twice = info.samprate < 32000 ? 2u : 1u;
            rate = (unsigned)info.samprate * twice;
            if (jack_start(rate)) jack_put(out, (unsigned)(info.outputSamps / info.nChans), (unsigned)info.nChans, twice, jack_volume);
            return true;
        }
        if (pcm_count && pcm_rate != (unsigned)info.samprate * (info.samprate < 32000 ? 2u : 1u)) pcm_count = 0;     /* another speed */
        keep(out, &info);
        send();
    }
    return true;
}

void tuner_say(void) {
    if (mp3 && jack) DIAG("[radio] on the I2S board: %u KB in, %u waiting, %u frames at %u Hz, %u errors, %u waits, %u gaps, %u free\n", (unsigned)(received / 1024u),
                          to - from, frames, rate, errors, waits, jack_gaps(), jack_room());
    else if (mp3) DIAG("[radio] %u KB in, %u waiting, %u frames at %u Hz, %u errors, %u waits, display holds %d\n", (unsigned)(received / 1024u), to - from, frames, rate,
                  errors, waits, (int)(16320 - (int32_t)(want - sent)));
}
