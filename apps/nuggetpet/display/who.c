#include <math.h>
#include <string.h>
#include "who.h"

#define FRAME 256u                       /* 32 ms at 8000 Hz */
#define HOP   128u
#define BANDS 20u
#define MOST  WHO_STEPS                        /* steps looked at, spread over the recording */
#define WHO_LOUD 30u                     /* % of the loudest step; the rest is pauses and hiss */

static int16_t wave[FRAME], window[FRAME];     /* a sine over the frame, Q15; Hann, Q15 */
static uint8_t band_of[BANDS + 2u];            /* edges of the bands, in FFT bins */
static float   turn[WHO_SIZES][BANDS];
static bool    ready;

static float mel(float f) { return 1127.0f * logf(1.0f + f / 700.0f); }

static void prepare(void) {
    if (ready) return;
    ready = true;
    for (unsigned i = 0; i < FRAME; i++) {
        wave[i] = (int16_t)lrintf(32767.0f * sinf(6.2831853f * (float)i / (float)FRAME));
        window[i] = (int16_t)lrintf(32767.0f * (0.5f - 0.5f * cosf(6.2831853f * (float)i / (float)FRAME)));
    }
    const float low = mel(180.0f), high = mel(3700.0f);
    for (unsigned b = 0; b < BANDS + 2u; b++) {
        const float m = low + (high - low) * (float)b / (float)(BANDS + 1u);
        band_of[b] = (uint8_t)lrintf(700.0f * (expf(m / 1127.0f) - 1.0f) * (float)FRAME / 8000.0f);
        if (b && band_of[b] <= band_of[b - 1u]) band_of[b] = (uint8_t)(band_of[b - 1u] + 1u);
    }
    for (unsigned c = 0; c < WHO_SIZES; c++)
        for (unsigned b = 0; b < BANDS; b++)
            turn[c][b] = cosf(3.1415927f * (float)(c + 1u) * ((float)b + 0.5f) / (float)BANDS);
}

/* In place, whole numbers only; the result is an eighth of the true one. */
static void fft(int32_t *re, int32_t *im) {
    for (unsigned i = 1, j = 0; i < FRAME; i++) {
        unsigned bit = FRAME >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) { const int32_t t = re[i]; re[i] = re[j]; re[j] = t; }     /* im is still all zero */
    }
    unsigned pass = 0;
    for (unsigned half = 1; half < FRAME; half <<= 1, pass++) {
        const unsigned skip = FRAME / (2u * half), down = pass < 3u ? 1u : 0u;
        for (unsigned k = 0; k < half; k++) {
            const int32_t c = wave[(k * skip + FRAME / 4u) % FRAME], s = -wave[k * skip];
            for (unsigned i = k; i < FRAME; i += 2u * half) {
                const unsigned j = i + half;
                /* 13 bits of turn keep the products inside 32 bits */
                const int32_t x = (re[j] >> 4) * (c >> 2) - (im[j] >> 4) * (s >> 2), y = (re[j] >> 4) * (s >> 2) + (im[j] >> 4) * (c >> 2);
                const int32_t tr = x >> 9, ti = y >> 9;
                re[j] = (re[i] - tr) >> down;
                im[j] = (im[i] - ti) >> down;
                re[i] = (re[i] + tr) >> down;
                im[i] = (im[i] + ti) >> down;
            }
        }
    }
}

/* ln Hz of a voiced frame, 0 for the rest: how well the frame matches itself a bit later. */
static float pitch_of(const int16_t *p) {
    static int32_t s[FRAME / 2u];        /* the stack is small */
    static float r[60];
    int32_t peak = 1;
    for (unsigned i = 0; i < FRAME / 2u; i++) {
        s[i] = (p[2u * i] + p[2u * i + 1u]) / 2;
        const int32_t a = s[i] < 0 ? -s[i] : s[i];
        if (a > peak) peak = a;
    }
    for (unsigned i = 0; i < FRAME / 2u; i++) s[i] = s[i] * 1000 / peak;
    int best = 0;
    for (int lag = 9; lag < 60; lag++) {                     /* 444 to 68 Hz */
        int32_t xy = 0, xx = 1, yy = 1;
        for (int i = 0; i + lag < (int)(FRAME / 2u); i++) { xy += s[i] * s[i + lag]; xx += s[i] * s[i]; yy += s[i + lag] * s[i + lag]; }
        r[lag] = xy <= 0 ? 0.0f : (float)xy / sqrtf((float)xx * (float)yy);
        if (!best || r[lag] > r[best]) best = lag;
    }
    if (r[best] < 0.7f) return 0.0f;
    for (int lag = 10; lag < best; lag++)                    /* the first good peak, not twice as long */
        if (r[lag] > 0.88f * r[best] && r[lag] >= r[lag - 1] && r[lag] >= r[lag + 1]) { best = lag; break; }
    return logf(4000.0f / (float)best);
}

static int features(const int16_t *pcm, unsigned samples, float (*out)[WHO_SIZES], int most, float *pitch) {
    prepare();
    *pitch = 0.0f;
    if (samples < FRAME) return 0;
    /* Only the louder steps are speech. */
    static uint16_t loud[400];
    unsigned steps = (samples - FRAME) / HOP + 1u;
    if (steps > 400u) steps = 400u;
    if (most > MOST) most = MOST;
    uint32_t top = 0;
    for (unsigned n = 0; n < steps; n++) {
        uint32_t sum = 0;
        for (unsigned i = 0; i < FRAME; i += 2u) { const int v = pcm[n * HOP + i]; sum += (uint32_t)(v < 0 ? -v : v); }
        loud[n] = (uint16_t)(sum / (FRAME / 2u));
        if (loud[n] > top) top = loud[n];
    }
    const uint32_t least = top * WHO_LOUD / 100u;
    unsigned speech = 0;
    for (unsigned n = 0; n < steps; n++) speech += loud[n] > least;
    if (!speech) return 0;
    int count = 0;
    static float tones[MOST];
    unsigned voiced = 0, seen = 0;
    static int32_t re[FRAME], im[FRAME];
    for (unsigned n = 0; n < steps && count < most; n++) {
        if (loud[n] <= least) continue;
        if (speech > (unsigned)most && seen++ * (unsigned)most / speech < (unsigned)count) continue;
        const int16_t *p = pcm + n * HOP;
        for (unsigned i = 0; i < FRAME; i++) {
            const int32_t v = p[i] - (i ? p[i - 1u] * 31 / 32 : 0);
            re[i] = (v * (window[i] >> 1)) >> 14;
            im[i] = 0;
        }
        fft(re, im);
        float band[BANDS];
        for (unsigned b = 0; b < BANDS; b++) {
            const unsigned a = band_of[b], m = band_of[b + 1u], z = band_of[b + 2u];
            float sum = 30.0f;
            for (unsigned k = a + 1u; k < z; k++) {
                const uint64_t e = (uint64_t)((int64_t)re[k] * re[k] + (int64_t)im[k] * im[k]);
                sum += (float)e * (k <= m ? (float)(k - a) / (float)(m - a) : (float)(z - k) / (float)(z - m));
            }
            band[b] = logf(sum);
        }
        for (unsigned c = 0; c < WHO_SIZES; c++) {
            float sum = 0.0f;
            for (unsigned b = 0; b < BANDS; b++) sum += turn[c][b] * band[b];
            out[count][c] = sum / 10.0f;
        }
        const float t = pitch_of(p);
        if (t > 0.0f) {                                      /* kept in order */
            unsigned i = voiced++;
            for (; i > 0 && tones[i - 1u] > t; i--) tones[i] = tones[i - 1u];
            tones[i] = t;
        }
        count++;
    }
    /* The microphone and the room colour every step alike, whoever speaks: take that away. */
    for (unsigned c = 0; c < WHO_SIZES; c++) {
        float sum = 0.0f;
        for (int i = 0; i < count; i++) sum += out[i][c];
        sum /= (float)count;
        for (int i = 0; i < count; i++) out[i][c] -= sum;
    }
    if (voiced >= 10u) *pitch = tones[voiced / 2u];
    return count;
}

void *who_room;
#define steps_of ((float (*)[WHO_SIZES])who_room)
#define rows     ((float (*)[MOST + 1])(void *)(steps_of + MOST))

bool who_listen(who_say_t *out, const int16_t *pcm, unsigned samples) {
    float tone;
    const int n = features(pcm, samples, steps_of, MOST, &tone);
    memset(out, 0, sizeof *out);
    out->steps = (uint16_t)n;
    out->pitch = tone;
    for (int i = 0; i < n; i++)
        for (unsigned c = 0; c < WHO_SIZES; c++) {
            const float v = steps_of[i][c] * WHO_FINE;
            out->sound[i][c] = (int8_t)lrintf(v > 127.0f ? 127.0f : v < -127.0f ? -127.0f : v);
        }
    return n >= WHO_LEAST;
}

/* How far apart two sayings are, step by step, letting either be slower here and faster there. */
float who_apart(const who_say_t *a, const who_say_t *b) {
    const int n = a->steps, m = b->steps, wide = m / 5;
    if (!n || !m) return 99.0f;
    for (int j = 0; j <= m; j++) rows[0][j] = 1e9f;
    rows[0][0] = 0.0f;
    for (int i = 0; i < n; i++) {
        const float *above = rows[i & 1];
        float *row = rows[(i + 1) & 1];
        for (int j = 0; j <= m; j++) row[j] = 1e9f;
        const int at = i * m / n, from = at > wide ? at - wide : 0, to = at + wide + 2 < m ? at + wide + 2 : m;
        for (int j = from; j < to; j++) {
            int32_t sum = 0;
            for (unsigned c = 0; c < WHO_SIZES; c++) { const int32_t e = a->sound[i][c] - b->sound[j][c]; sum += e * e; }
            const float d = sqrtf((float)sum);
            float best = above[j] + 2.0f * d;
            if (above[j + 1] + d < best) best = above[j + 1] + d;
            if (row[j] + d < best) best = row[j] + d;
            row[j + 1] = best;
        }
    }
    return rows[n & 1][m] / (float)(n + m) / WHO_FINE;
}

float who_spread(const who_say_t *const say[WHO_LESSONS]) {
    float sum = 0.0f;
    int pairs = 0;
    for (int i = 0; i < WHO_LESSONS; i++)
        for (int j = 0; j < i; j++, pairs++) sum += who_apart(say[i], say[j]);
    return sum / (float)pairs;
}

float who_differs(const who_say_t *const say[WHO_LESSONS], float spread, const who_say_t *heard) {
    float first = 99.0f, second = 99.0f, tone = 0.0f;
    int tones = 0;
    for (int i = 0; i < WHO_LESSONS; i++) {
        const float d = who_apart(say[i], heard);
        if (d < first) { second = first; first = d; } else if (d < second) second = d;
        if (say[i]->pitch > 0.0f) { tone += say[i]->pitch; tones++; }
    }
    float r = (first + second) / 2.0f - 0.5f * spread;
    if (tones && heard->pitch > 0.0f) {                      /* a higher or lower voice is someone else */
        const float off = fabsf(heard->pitch - tone / (float)tones) - 0.08f;
        if (off > 0.0f) r += off;
    }
    return r;
}
