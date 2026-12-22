#include "nugget.h"
#include <math.h>

/* One syllable: the pitch glides from -> middle -> to, and the mouth goes from
 * `shut` to `open` (0 = "oo", 15 = "ah"). Pitch 0 is a pause. */
typedef struct { uint16_t from, middle, to, ms; uint8_t shut, open, wobble; } bit_t;
#define MOST 7
#define REST(ms) { 0, 0, 0, ms, 0, 0, 0 }
#define KINDS 8
static const bit_t sounds[SAY_COUNT][KINDS][MOST] = {
    [SAY_HELLO] = {
        { { 520, 760, 700, 130, 2, 12, 0 }, REST(35), { 760, 1020, 860, 260, 4, 15, 1 } },               /* pi-yaa! */
        { { 600, 820, 640, 200, 0, 14, 0 }, REST(50), { 640, 880, 980, 170, 2, 12, 0 } },
        { { 700, 720, 900, 90, 0, 6, 0 }, REST(25), { 700, 720, 900, 90, 0, 6, 0 }, REST(25), { 800, 1080, 900, 260, 3, 15, 1 } } },
    [SAY_EAT] = {
        { { 480, 620, 400, 100, 0, 13, 0 }, REST(60), { 480, 620, 400, 100, 0, 13, 0 }, REST(60), { 500, 720, 560, 330, 0, 3, 1 } },     /* nyam nyam mmm */
        { { 420, 560, 380, 90, 0, 15, 0 }, REST(50), { 460, 600, 400, 90, 0, 15, 0 }, REST(50), { 500, 640, 420, 90, 0, 15, 0 }, REST(90), { 640, 900, 820, 170, 2, 10, 0 } } },
    [SAY_HUG] = {
        { { 560, 740, 500, 520, 0, 6, 1 } },                                                             /* mmm~ */
        { { 620, 860, 720, 240, 0, 4, 1 }, REST(40), { 700, 780, 540, 420, 0, 8, 1 } },
        { { 780, 900, 700, 130, 1, 9, 0 }, REST(30), { 760, 840, 560, 480, 0, 5, 1 } } },
    [SAY_PLAY] = {
        { { 700, 980, 900, 80, 3, 14, 0 }, REST(35), { 760, 1060, 960, 80, 3, 14, 0 }, REST(35), { 820, 1160, 1000, 80, 3, 14, 0 }, REST(35), { 900, 1240, 1000, 230, 4, 15, 1 } },    /* he-he-he-hee */
        { { 500, 900, 1200, 260, 0, 13, 0 }, REST(40), { 1100, 1000, 700, 200, 13, 3, 1 } },             /* wheee-oo */
        { { 800, 1000, 760, 90, 2, 12, 0 }, REST(40), { 640, 820, 620, 90, 2, 12, 0 }, REST(40), { 860, 1180, 1060, 240, 3, 15, 1 } } },
    [SAY_SLEEP] = {
        { { 420, 640, 380, 620, 1, 15, 0 }, REST(120), { 420, 400, 340, 380, 0, 2, 0 } },                /* yawn, mm */
        { { 500, 560, 360, 560, 0, 10, 1 }, REST(140), { 380, 400, 320, 420, 0, 1, 0 } } },
    [SAY_NO] = {
        { { 620, 600, 480, 130, 0, 3, 0 }, REST(60), { 520, 500, 380, 220, 0, 3, 0 } },                  /* nn-nn */
        { { 540, 700, 420, 300, 2, 9, 1 } } },
    [SAY_NEEDY] = {
        { { 560, 820, 980, 380, 0, 7, 1 } },                                                             /* mmm? */
        { { 700, 860, 620, 240, 0, 8, 1 }, REST(70), { 680, 840, 560, 360, 0, 8, 1 } },                  /* whimper */
        { { 520, 540, 760, 140, 0, 5, 0 }, REST(80), { 560, 600, 900, 240, 0, 6, 1 } } },
    [SAY_LOVE] = {
        { { 600, 900, 780, 200, 1, 10, 0 }, REST(30), { 780, 1100, 940, 200, 2, 13, 0 }, REST(30), { 940, 1040, 640, 480, 2, 14, 1 } },
        { { 660, 960, 700, 620, 0, 9, 1 } } },
    [SAY_RANDOM] = {
        { { 560, 640, 860, 220, 0, 6, 0 } },                                                             /* hm? */
        { { 760, 980, 840, 90, 2, 12, 0 }, REST(50), { 840, 1040, 900, 90, 2, 12, 0 } },                 /* pip pip */
        { { 520, 560, 480, 240, 0, 2, 0 }, { 480, 640, 700, 260, 0, 4, 1 }, { 700, 620, 520, 260, 0, 2, 1 } },    /* humming */
        { { 640, 900, 620, 170, 1, 14, 0 } },                                                            /* ah! */
        { { 880, 900, 660, 130, 3, 9, 0 }, REST(40), { 660, 700, 980, 180, 2, 12, 0 } },
        { { 500, 760, 1040, 160, 0, 9, 0 } },                                                            /* oop! */
        { { 600, 700, 600, 110, 0, 8, 0 }, REST(45), { 700, 800, 700, 110, 0, 8, 0 }, REST(45), { 800, 940, 660, 280, 1, 11, 1 } },
        { { 460, 520, 400, 420, 0, 3, 1 } } },                                                           /* hmm */
};
const uint8_t nugget_count[SAY_COUNT] = { [SAY_HELLO] = 3, [SAY_EAT] = 2, [SAY_HUG] = 3, [SAY_PLAY] = 3, [SAY_SLEEP] = 2,
                                          [SAY_NO] = 2, [SAY_NEEDY] = 3, [SAY_LOVE] = 2, [SAY_RANDOM] = KINDS };

static int16_t oo[256], ah[256];
static void waves(void) {
    if (ah[64]) return;
    for (int i = 0; i < 256; i++) {
        const float a = 6.2831853f * (float)i / 256.0f;
        oo[i] = (int16_t)(9000.0f * (sinf(a) + 0.16f * sinf(2 * a)));
        ah[i] = (int16_t)(7600.0f * (sinf(a) + 0.62f * sinf(2 * a) + 0.30f * sinf(3 * a)));     /* below 4000 Hz */
    }
}

unsigned nugget_sound(say_t what, unsigned which, uint32_t mood, int16_t *out, unsigned cap) {
    waves();
    const int key = 960 + (int)(mood % 129u);                   /* up to 6 % lower or higher, in 1/1024ths */
    const bit_t *b = sounds[what][which % nugget_count[what]];
    unsigned n = 0;
    uint32_t phase = 0;
    for (unsigned i = 0; i < MOST && b[i].ms; i++) {
        const int len = b[i].ms * 8;
        for (int k = 0; k < len && n < cap; k++) {
            if (!b[i].from) { out[n++] = 0; continue; }
            const int half = len / 2, up = k < half;
            const int a = up ? b[i].from : b[i].middle, z = up ? b[i].middle : b[i].to;
            int hz = a + (z - a) * (up ? k : k - half) / (len - half);
            if (b[i].wobble) hz += hz * oo[(k * 6 * 256 / 8000) & 255] / (9000 * 40);      /* 6 times a second, 2.5 % */
            phase += (uint32_t)(hz * key / 1024) * 536871u;                                /* 2^32 / 8000 */
            const unsigned at = phase >> 24;
            const int open = b[i].shut * 64 + (b[i].open - b[i].shut) * 64 * (up ? k : len - k) / half;    /* opens, then closes */
            int v = (oo[at] * (960 - open) + ah[at] * open) / 960;
            const int in = k < 120 ? k : 120, tail = len - k < 400 ? len - k : 400;        /* no clicks */
            v = v * in / 120 * tail / 400;
            out[n++] = (int16_t)(v * 5 / 4);
        }
    }
    return n;
}
