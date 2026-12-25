/* Nugget pet: a little chibi princess, or a gold nugget, who lives on the FREE-WILi OG. Display side.
 *
 *   Gray sleep/wake   Yellow feed   Green hug   Blue play   Red settings
 *   Settings, then green: voice recorder. Settings, More, More: alarm and game.
 *   A note sent from a phone (font.c, note_link.h) opens by itself; any button closes it.
 *   Hold red for 6 seconds to switch the board off.
 *
 * Pictures and words come from gen_art.py, feelings from pet.c, saving from save.c.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "alarm.h"
#include "art.h"
#include "battery.h"
#include "learn.h"
#include "stats.h"
#include "steps.h"
#include "hardware/adc.h"
#include <malloc.h>
#include "clip.h"
#include "known.h"
#include "princess.h"
#include "font.h"
#include "fwog_display.h"
#include "hardware/pio.h"
#include "when.h"
#include "note_link.h"
#include "hardware/uart.h"
#include "pet.h"
#include "pico/stdlib.h"
#include "rec.h"
#include "save.h"
#include "sensors/mcp7940.h"
#include "voice.h"
#include "nugget.h"
#include "glow.h"
#include "music.h"
#include "moments.h"
#include "motion.h"
#include "game.h"
#include "looks.h"
#if __has_include("photos.h")
#include "jpeg.h"
#include "photos.h"              /* your own pictures: gen_photos.py makes it, and Git ignores it */
#else
#define PHOTOS 0
#endif

FWOG_POWER_DEFAULT();

#define RGB(r, g, b) ((uint16_t)(((r) >> 3) << 11 | ((g) >> 2) << 5 | (b) >> 3))
#define WHITE RGB(255, 255, 255)
#define INK   RGB(50, 20, 10)

/* The phone page knows these numbers. ON_MORE and ON_EXTRA are no longer used. */
typedef enum { ON_WELCOME, ON_PET, ON_SETTINGS, ON_MORE, ON_NOTE, ON_VOICE, ON_LETTER, ON_EXTRA, ON_ALARM_SET, ON_ALARM, ON_RADIO = SCREEN_GAME + 1, ON_STATS = SCREEN_STATS, ON_KNOWN, ON_LOW, ON_WEAR, ON_PHOTO, ON_STEPS } screen_t;

static pet_t pet;
static screen_t screen = ON_WELCOME;
static bool screen_ok, leds_ok, audio_ok;
static alarm_t alarm_set = { 0, 7, 0, 0 };
static bool night;                       /* colours currently on screen */

/* Pink for her, gold for the nugget. */
static uint16_t accent(void) { return pet.nugget ? RGB(255, 196, 60) : RGB(255, 130, 180); }
static uint16_t dim(void)    { return pet.nugget ? RGB(94, 68, 40) : RGB(96, 48, 86); }

/* Awake, its room follows the day; the other pages stay as they are. Dark enough for white letters. */
static part_t part, part_shown;          /* now, and the one its page is drawn with */
static uint16_t wall(void)  {
    static const uint16_t of[] = { RGB(62, 24, 60), RGB(100, 50, 76), RGB(78, 32, 82), RGB(74, 28, 54), RGB(32, 18, 56) };
    return night ? RGB(16, 16, 44) : of[screen == ON_PET ? part_shown : PART_NONE];
}
static uint16_t ground(void) {
    static const uint16_t of[] = { RGB(92, 40, 80), RGB(144, 82, 92), RGB(112, 54, 106), RGB(126, 60, 56), RGB(52, 32, 84) };
    return night ? RGB(28, 28, 66) : of[screen == ON_PET ? part_shown : PART_NONE];
}

/* ------------------------------------------------------------------ sound -- */
typedef struct { uint16_t hz, ms; } note_t;          /* hz 0 is a rest; keep under 2500 */
#define TUNE(name) static const note_t name[]
TUNE(snd_hello) = { {523, 120}, {659, 120}, {784, 120}, {1047, 300} };
TUNE(snd_eat)   = { {392, 90}, {0, 110}, {440, 90}, {0, 110}, {392, 90}, {0, 110}, {523, 200} };
TUNE(snd_hug)   = { {659, 160}, {784, 160}, {988, 320} };
TUNE(snd_play)  = { {523, 90}, {659, 90}, {784, 90}, {659, 90}, {784, 90}, {1047, 220} };
TUNE(snd_sleep) = { {784, 200}, {659, 200}, {523, 380} };
TUNE(snd_no)    = { {294, 120}, {0, 40}, {262, 200} };
TUNE(snd_needy) = { {587, 110}, {0, 60}, {494, 180} };
TUNE(snd_beep)  = { {784, 70} };
TUNE(snd_level) = { {784, 70}, {988, 70}, {1175, 70}, {1568, 260} };
TUNE(snd_gift)  = { {659, 80}, {784, 80}, {1047, 80}, {1319, 160}, {1047, 80}, {1319, 80}, {1568, 380} };
TUNE(snd_find)  = { {784, 80}, {988, 80}, {1319, 200} };
TUNE(snd_love)  = { {523, 130}, {659, 130}, {784, 130}, {1047, 220}, {784, 130}, {1047, 460} };
/* The alarm: a music box, four phrases. */
TUNE(ring_1) = { {523, 170}, {659, 170}, {784, 170}, {1047, 340}, {784, 170}, {0, 250} };
TUNE(ring_2) = { {587, 170}, {698, 170}, {880, 170}, {1175, 340}, {880, 170}, {0, 250} };
TUNE(ring_3) = { {659, 170}, {784, 170}, {988, 170}, {1319, 340}, {1175, 170}, {0, 250} };
TUNE(ring_4) = { {1047, 170}, {988, 170}, {784, 170}, {1047, 500}, {0, 250} };
#define PLAY(name) play(name, sizeof name / sizeof name[0])

#define SAMPLE_RATE 8000u
static int16_t pcm[SAMPLE_RATE * 13u / 10u] __attribute__((aligned(8)));         /* 1.3 seconds */

/* While the alarm rings it has its own volume, even when she is muted. */
static uint8_t ring_volume;
static int volume_now(void) { return ring_volume ? ring_volume : pet.muted || music_on() ? 0 : pet.volume; }

static void play(const note_t *notes, unsigned count) {
    if (!audio_ok || !volume_now()) return;
    i2s_audio_stop();                                /* before reusing its buffer */
    unsigned n = 0;
    const unsigned cap = sizeof pcm / sizeof pcm[0];
    for (unsigned i = 0; i < count; i++) {
        const unsigned len = notes[i].ms * SAMPLE_RATE / 1000u;
        const float step = 6.2831853f * (float)notes[i].hz * (pet.nugget ? 1.4f : 1.0f) / (float)SAMPLE_RATE;
        for (unsigned k = 0; k < len && n < cap; k++) {
            const float attack = k < 40u ? (float)k / 40.0f : 1.0f;
            const float fade = 1.0f - (float)k / (float)len;
            pcm[n++] = notes[i].hz ? (int16_t)(16000.0f * attack * fade * sinf(step * (float)k)) : 0;
        }
    }
    i2s_audio_set_volume(volume_now());
    i2s_audio_start(pcm, n, true, false);
}

/* Voice clips are unpacked here, a game borrows it, and the talk-back game records into it.
 * Only one of them ever goes on at a time. */
#define TALK_BLOCKS (5u * REC_RATE / REC_BLOCK)              /* five seconds */
static int16_t heard[VOICE_LONGEST] __attribute__((aligned(8)));
_Static_assert(VOICE_LONGEST >= TALK_BLOCKS * REC_BLOCK, "the talk-back game needs five seconds");

static uint32_t speak(const clip_t *c) {             /* returns milliseconds */
    if (audio_ok && volume_now()) {
        i2s_audio_stop();
        i2s_audio_set_volume(volume_now());
        i2s_audio_start(heard, clip_unpack(c, heard, VOICE_LONGEST), true, false);
    }
    return c->samples / 8u;
}

static uint32_t dice = 1;
static uint32_t roll(void) {
    dice = dice * 1664525u + 1013904223u + time_us_32();
    return dice >> 8;
}

/* The nugget makes its own sounds. */
static uint32_t chirp(say_t what) {
    if (!audio_ok || !volume_now()) return 0;
    static unsigned last;
    unsigned which = roll() % nugget_count[what];
    if (which + 1u == last) which = (which + 1u) % nugget_count[what];     /* not the same twice */
    last = which + 1u;
    i2s_audio_stop();                                /* before reusing its buffer */
    const unsigned n = nugget_sound(what, which, roll(), pcm, sizeof pcm / sizeof pcm[0]);
    i2s_audio_set_volume(volume_now());
    i2s_audio_start(pcm, n, true, false);
    return n / 8u;
}

/* The recorded voice comes only for a while after the gift has heard its secret sentence, said by
 * the voice that taught it. Otherwise the Princess has her own. */
#define HER_VOICE_MS 600000u
static int       lessons;                /* below WHO_LESSONS: not learned (yet) */
static float     spread;                 /* how much the lessons differ */
static who_say_t said_now;
static uint32_t  her_from;               /* 0: not now */
static uint32_t  her_next;               /* when she speaks after the signal; 0: not waiting */
static void known_ready(void) {
    lessons = known_load();
    const who_say_t *const all[WHO_LESSONS] = { known_say(0), known_say(1), known_say(2), known_say(3) };
    if (lessons == WHO_LESSONS) spread = who_spread(all);
}
/* The way back before the time is up: a secret row of five buttons within five seconds. This one is only
 * an example, and anybody can read it here: feed, hug, play, hug, feed. Choose your own. */
static bool her_code(uint8_t pressed, uint32_t now) {
    static const uint8_t code[5] = { FWOG_BTN_BIT(FWOG_BTN_YELLOW), FWOG_BTN_BIT(FWOG_BTN_GREEN), FWOG_BTN_BIT(FWOG_BTN_BLUE),
                                     FWOG_BTN_BIT(FWOG_BTN_GREEN), FWOG_BTN_BIT(FWOG_BTN_YELLOW) };
    static uint8_t last[5];
    static uint32_t at[5];
    for (unsigned i = 0; i < 4u; i++) { last[i] = last[i + 1u]; at[i] = at[i + 1u]; }
    last[4] = pressed;
    at[4] = now;
    if (memcmp(last, code, sizeof code) != 0 || now - at[0] > 5000u) return false;
    memset(last, 0, sizeof last);
    return her_from != 0;
}
static const clip_t *clips(say_t what, unsigned *count) {
    if (her_from && (int32_t)(to_ms_since_boot(get_absolute_time()) - her_from) > (int32_t)HER_VOICE_MS) her_from = 0;     /* her_from can be 1 ms ahead */
    if ((her_from || lessons < WHO_LESSONS) && voice_count[what]) {     /* no secret sentence yet: always */
        *count = voice_count[what];
        return voice_clip[what];
    }
    *count = princess_count[pet.english][what];
    return princess_clip[pet.english][what];
}

/* The secret was right: 0 for the sentence, 1 for the buttons. */
static uint32_t her_signal(int which) { return princess_signal[pet.english][which].samples ? speak(&princess_signal[pet.english][which]) : 0u; }

/* A clip for this if there is one, taking turns; otherwise the tune. */
static uint32_t say_or(say_t what, const note_t *notes, unsigned count) {
    if (pet.nugget) return chirp(what);
    static uint8_t turn[SAY_COUNT];
    unsigned n;
    const clip_t *c = clips(what, &n);
    if (!n) {                                          /* no clips: the made-up chirps, or the tune */
        if (nugget_count[what]) return chirp(what);
        play(notes, count);
        return 0;
    }
    turn[what] = (uint8_t)((turn[what] + 1u) % n);
    return speak(&c[turn[what]]);
}

/* Any clip of `also` or the random pool, but none of the last few again. */
static uint32_t say_random(int also) {
    if (pet.nugget) return chirp(also >= 0 && roll() % 2u ? (say_t)also : SAY_RANDOM);
    static const clip_t *recent[6];
    static unsigned at;
    unsigned own = 0, pool;
    const clip_t *mine = also < 0 ? NULL : clips((say_t)also, &own), *any = clips(SAY_RANDOM, &pool);
    if (!own && !pool) return chirp(SAY_RANDOM);
    const clip_t *c = NULL;
    for (int tries = 0; tries < 20; tries++) {
        const bool from_own = own && (!pool || roll() % 2u);          /* half of the time its own clips */
        c = from_own ? &mine[roll() % own] : &any[roll() % pool];
        bool again = false;
        for (unsigned i = 0; i < 6; i++) again = again || recent[i] == c;
        if (!again) break;
    }
    recent[at++ % 6u] = c;
    return speak(c);
}
#define SAY(what, name) say_or(what, name, sizeof name / sizeof name[0])

/* --------------------------------------------------------------- drawing -- */
static uint16_t blend(uint16_t bg, uint16_t fg, unsigned a15) {
    if (a15 == 0u) return bg;
    if (a15 >= 15u) return fg;
    const uint32_t mask = 0x07E0F81Fu, a = a15 * 2u + 1u;
    const uint32_t b = (bg | (uint32_t)bg << 16) & mask, f = (fg | (uint32_t)fg << 16) & mask;
    const uint32_t c = ((f * a + b * (32u - a)) >> 5) & mask;
    return (uint16_t)(c | c >> 16);
}

/* One pixel: how solid it is, 0..15, and its colour when it is there at all. Pictures are in squares of 4 x 4. */
static inline unsigned art_at(const art_t *p, unsigned x, unsigned y, uint16_t *color) {
    if (!p->tile) { const unsigned i = y * p->w + x; return i & 1u ? p->data[i >> 1] >> 4 : p->data[i >> 1] & 15u; }
    const unsigned at = p->tile[(y >> 2) * ((p->w + 3u) >> 2) + (x >> 2)], i = (y & 3u) << 2 | (x & 3u);
    if (at == 0xFFFFu) return 0;
    const uint8_t *d = p->data + (at & 0x7FFFu);
    *color = p->palette[d[i]];
    return at & 0x8000u ? 15u : i & 1u ? d[16u + (i >> 1)] >> 4 : d[16u + (i >> 1)] & 15u;
}

/* Straight to the screen, on a plain background. */
static void put(int id, unsigned x, unsigned y, uint16_t fg, uint16_t bg) {
    static uint16_t row[ST7789_W];
    if (pet.english && id >= ART_L_SLEEP && id < ART_E_SLEEP) id += ART_E_SLEEP - ART_L_SLEEP;
    if (pet.nugget && id >= ART_FACE_HAPPY && id < ART_NUG_HAPPY) id += ART_NUG_HAPPY - ART_FACE_HAPPY;
    const art_t *p = &art[id];
    for (unsigned j = 0; j < p->h; j++) {
        for (unsigned i = 0; i < p->w; i++) {
            uint16_t c = fg;
            const unsigned a = art_at(p, i, j, &c);
            row[i] = blend(bg, c, a);
        }
        st7789_set_window((uint16_t)x, (uint16_t)(y + j), p->w, 1);
        st7789_blit(row, p->w);
    }
}

static char web_address[48];             /* her network and page; empty when it is off */

/* ---- any text, from font.c ---- */
static const glyph_t *glyph(unsigned code) {
    int lo = 0, hi = FONT_COUNT - 1;
    while (lo <= hi) {
        const int mid = (lo + hi) / 2;
        if (font_glyph[mid].code == code) return &font_glyph[mid];
        if (font_glyph[mid].code < code) lo = mid + 1; else hi = mid - 1;
    }
    return NULL;
}

static unsigned next_code(const char **at, const char *end) {      /* UTF-8, up to three bytes */
    const uint8_t *b = (const uint8_t *)*at;
    const unsigned left = (unsigned)(end - *at);
    if (b[0] < 0x80u) { *at += 1; return b[0]; }
    if ((b[0] & 0xE0u) == 0xC0u && left >= 2u) { *at += 2; return (b[0] & 31u) << 6 | (b[1] & 63u); }
    if ((b[0] & 0xF0u) == 0xE0u && left >= 3u) { *at += 3; return (b[0] & 15u) << 12 | (b[1] & 63u) << 6 | (b[2] & 63u); }
    *at += 1;
    return 0;                                         /* broken or not ours: skipped */
}

static unsigned text_width(const char *p, const char *end) {
    unsigned w = 0;
    while (p < end) {
        const unsigned c = next_code(&p, end);
        const glyph_t *g = glyph(c);
        w += g ? g->step : c == ' ' ? FONT_SPACE : 0u;
    }
    return w;
}

static void put_text(int x, int y, const char *p, const char *end, uint16_t fg, uint16_t bg) {
    static uint16_t row[48];
    while (p < end) {
        const unsigned c = next_code(&p, end);
        const glyph_t *g = glyph(c);
        if (!g) { x += c == ' ' ? FONT_SPACE : 0; continue; }
        const int left = x + g->x < 0 ? 0 : x + g->x;
        if (left + g->w > (int)ST7789_W) return;
        const uint16_t ink = c == 0x2665u ? RGB(255, 90, 140) : fg;
        for (unsigned j = 0; j < g->h; j++) {
            for (unsigned i = 0; i < g->w; i++) {
                const unsigned k = j * g->w + i, two = font_alpha[g->at + (k >> 1)];
                row[i] = blend(bg, ink, k & 1u ? two >> 4 : two & 15u);
            }
            st7789_set_window((uint16_t)left, (uint16_t)(y + g->y + (int)j), g->w, 1);
            st7789_blit(row, g->w);
        }
        x += g->step;
    }
}

/* The moving part of the screen is painted here first, so it never flickers. */
#define SCENE_X 64
#define SCENE_Y 44
#define SCENE_W 256
#define SCENE_H 160
#define GROUND_Y 128
static uint16_t scene[SCENE_W * SCENE_H];

/* Centre x and bottom y in the scene, stretched to dw x dh. */
static void stamp(int id, int cx, int bottom, int dw, int dh) {
    const art_t *p = &art[id];
    if (dw <= 0 || dh <= 0) return;
    const int x0 = cx - dw / 2, y0 = bottom - dh;
    const uint32_t sx = ((uint32_t)p->w << 16) / (uint32_t)dw, sy = ((uint32_t)p->h << 16) / (uint32_t)dh;
    for (int y = 0; y < dh; y++) {
        if (y0 + y < 0 || y0 + y >= SCENE_H) continue;
        const unsigned src = (unsigned)(((uint32_t)y * sy) >> 16);
        uint16_t *dst = &scene[(y0 + y) * SCENE_W];
        for (int x = 0; x < dw; x++) {
            if (x0 + x < 0 || x0 + x >= SCENE_W) continue;
            uint16_t c = 0;
            const unsigned a = art_at(p, (unsigned)(((uint32_t)x * sx) >> 16), src, &c);
            if (a) dst[x0 + x] = blend(dst[x0 + x], c, a);
        }
    }
}

/* Her, or the nugget, as old as it is: a baby is mostly head. `turn` is in radians, clockwise. */
static grow_t  grow;
static level_t level;
static bool   grew;                      /* it just did, and has not shown it yet: it still looks as before */
static int    age_shown = -1;            /* in the middle of growing */
static unsigned white;                   /* 0..15: how much of it is only light */
static age_t age_now(void) { return age_shown >= 0 ? (age_t)age_shown : level_age(&level) - (grew && level_age(&level) > AGE_BABY ? 1 : 0); }
static float  tall(void) { static const float t[2][3] = { { 0.60f, 0.80f, 1.0f }, { 0.58f, 0.79f, 1.0f } }; return t[pet.nugget][age_now()]; }
/* What it wears. She changes into her dresses; everything else is a picture on top of (or behind) every pose. */
typedef struct { const char *name[2]; int16_t look, id[2]; struct { int8_t x, y; uint8_t size; } at[2]; bool behind; } wear_t;     /* [1]: the nugget; size in % */
static const wear_t wardrobe[OUTFITS] = {
    [OUTFIT_NONE] = { { "Đồ thường", "No outfit" }, -1, { -1, -1 }, { { 0, 0, 100 }, { 0, 0, 100 } }, false },
    [OUTFIT_SANTA] = { { "Mũ Noel", "Santa hat" }, -1, { ART_W_SANTA, ART_W_SANTA }, { { 19, -17, 100 }, { 17, -18, 104 } }, false },
    [OUTFIT_EARS] = { { "Tai hồng", "Pink ears" }, -1, { ART_W_EARS, ART_W_EARS }, { { 19, -2, 100 }, { 20, -9, 100 } }, false },
    [OUTFIT_SATIN] = { { "Đầm satin", "Satin dress" }, LOOK_SATIN, { -1, ART_W_N_SATIN }, { { 0, 0, 100 }, { ON_NUG_SATIN_X, ON_NUG_SATIN_Y, 100 } }, false },
    [OUTFIT_SHADES] = { { "Kính râm", "Sunglasses" }, -1, { ART_W_SHADES, ART_W_SHADES }, { { 30, 41, 100 }, { 25, 38, 113 } }, false },
    [OUTFIT_BROCADE] = { { "Đầm gấm hoa", "Blossom dress" }, LOOK_BROCADE, { -1, ART_W_N_BROCADE }, { { 0, 0, 100 }, { ON_NUG_BROCADE_X, ON_NUG_BROCADE_Y, 100 } }, false },
    [OUTFIT_MINT] = { { "Đầm voan xanh", "Mint dress" }, LOOK_MINT, { -1, ART_W_N_MINT }, { { 0, 0, 100 }, { ON_NUG_MINT_X, ON_NUG_MINT_Y, 100 } }, false },
    [OUTFIT_FLOWERS] = { { "Vòng hoa", "Flower crown" }, -1, { ART_W_FLOWERS, ART_W_FLOWERS }, { { 20, 5, 100 }, { 20, 8, 100 } }, false },
    [OUTFIT_FLORAL] = { { "Đầm hoa", "Floral dress" }, LOOK_FLORAL, { -1, ART_W_N_FLORAL }, { { 0, 0, 100 }, { ON_NUG_FLORAL_X, ON_NUG_FLORAL_Y, 100 } }, false },
    [OUTFIT_PHONES] = { { "Tai nghe", "Headphones" }, -1, { ART_W_PHONES, ART_W_PHONES }, { { 14, 3, 100 }, { 5, 0, 117 } }, false },
    [OUTFIT_AODAI] = { { "Áo dài tím", "Lilac áo dài" }, LOOK_AODAI, { -1, ART_W_N_AODAI }, { { 0, 0, 100 }, { ON_NUG_AODAI_X, ON_NUG_AODAI_Y, 100 } }, false },
    [OUTFIT_NONLA] = { { "Nón lá", "Nón lá" }, -1, { ART_W_NONLA, ART_W_NONLA }, { { 6, -14, 100 }, { 6, -13, 100 } }, false },
    [OUTFIT_BEACH] = { { "Đi biển", "Beach day" }, LOOK_BEACH, { -1, ART_W_N_BEACH }, { { 0, 0, 100 }, { ON_NUG_BEACH_X, ON_NUG_BEACH_Y, 100 } }, false },
    [OUTFIT_HANFU] = { { "Cổ trang", "Hanfu" }, LOOK_HANFU, { -1, ART_W_N_HANFU }, { { 0, 0, 100 }, { ON_NUG_HANFU_X, ON_NUG_HANFU_Y, 100 } }, false },
    [OUTFIT_WIZARD] = { { "Mũ phù thủy", "Wizard hat" }, -1, { ART_W_WIZARD, ART_W_WIZARD }, { { 14, -25, 96 }, { 12, -26, 100 } }, false },
    [OUTFIT_SHANGHAI] = { { "Áo lông trắng", "White fur coat" }, LOOK_SHANGHAI, { -1, ART_W_N_SHANGHAI }, { { 0, 0, 100 }, { ON_NUG_SHANGHAI_X, ON_NUG_SHANGHAI_Y, 100 } }, false },
    [OUTFIT_WINGS] = { { "Cánh thiên thần", "Angel wings" }, LOOK_ANGEL, { ART_W_WINGS, ART_W_WINGS }, { { -18, 28, 100 }, { -23, 7, 106 } }, true },
    [OUTFIT_LACE] = { { "Khăn voan ren", "Lace veil" }, LOOK_LACE, { -1, ART_W_N_LACE }, { { 0, 0, 100 }, { ON_NUG_LACE_X, ON_NUG_LACE_Y, 100 } }, false },
    [OUTFIT_CROWN] = { { "Vương miện", "Gold crown" }, -1, { ART_W_CROWN, ART_W_CROWN }, { { 32, -13, 100 }, { 32, -12, 100 } }, false },
    [OUTFIT_BEAR] = { { "Áo gấu nhỏ", "Teddy top" }, LOOK_BEAR, { -1, ART_W_N_BEAR }, { { 0, 0, 100 }, { ON_NUG_BEAR_X, ON_NUG_BEAR_Y, 100 } }, false },
    [OUTFIT_BUNNY] = { { "Mũ tai thỏ", "Bunny hat" }, -1, { ART_W_BUNNY, ART_W_BUNNY }, { { 12, -18, 100 }, { 12, -18, 100 } }, false },
    [OUTFIT_RUFFLE] = { { "Đầm ren bèo", "Ruffle dress" }, LOOK_RUFFLE, { -1, ART_W_N_RUFFLE }, { { 0, 0, 100 }, { ON_NUG_RUFFLE_X, ON_NUG_RUFFLE_Y, 100 } }, false },
    [OUTFIT_PALM] = { { "Đầm đi dạo", "Straw bag dress" }, LOOK_PALM, { -1, ART_W_N_PALM }, { { 0, 0, 100 }, { ON_NUG_PALM_X, ON_NUG_PALM_Y, 100 } }, false },
    [OUTFIT_BRONZE] = { { "Đầm nâu satin", "Bronze dress" }, LOOK_BRONZE, { -1, ART_W_N_BRONZE }, { { 0, 0, 100 }, { ON_NUG_BRONZE_X, ON_NUG_BRONZE_Y, 100 } }, false },
    [OUTFIT_ROSE] = { { "Áo hồng trễ vai", "Pink top" }, LOOK_ROSE, { -1, ART_W_N_ROSE }, { { 0, 0, 100 }, { ON_NUG_ROSE_X, ON_NUG_ROSE_Y, 100 } }, false },
    [OUTFIT_NOIR] = { { "Đầm ren đen", "Black lace dress" }, LOOK_NOIR, { -1, ART_W_N_NOIR }, { { 0, 0, 100 }, { ON_NUG_NOIR_X, ON_NUG_NOIR_Y, 100 } }, false },
    [OUTFIT_ORCHID] = { { "Áo yếm hoa lan", "Orchid top" }, LOOK_ORCHID, { -1, ART_W_N_ORCHID }, { { 0, 0, 100 }, { ON_NUG_ORCHID_X, ON_NUG_ORCHID_Y, 100 } }, false },
    [OUTFIT_CAT] = { { "Mèo đen", "Black cat" }, LOOK_CAT, { -1, ART_W_N_CAT }, { { 0, 0, 100 }, { ON_NUG_CAT_X, ON_NUG_CAT_Y, 100 } }, false },
    [OUTFIT_COZY] = { { "Dạo phố", "City walk" }, LOOK_COZY, { -1, ART_W_N_COZY }, { { 0, 0, 100 }, { ON_NUG_COZY_X, ON_NUG_COZY_Y, 100 } }, false },
    [OUTFIT_NAVY] = { { "Đầm hoa xanh đậm", "Navy flower dress" }, LOOK_NAVY, { -1, ART_W_N_NAVY }, { { 0, 0, 100 }, { ON_NUG_NAVY_X, ON_NUG_NAVY_Y, 100 } }, false },
    [OUTFIT_TET] = { { "Áo dài hồng", "Pink áo dài" }, LOOK_TET, { -1, ART_W_N_TET }, { { 0, 0, 100 }, { ON_NUG_TET_X, ON_NUG_TET_Y, 100 } }, false },
    [OUTFIT_JADE] = { { "Áo dài xanh", "Green áo dài" }, LOOK_JADE, { -1, ART_W_N_JADE }, { { 0, 0, 100 }, { ON_NUG_JADE_X, ON_NUG_JADE_Y, 100 } }, false },
    [OUTFIT_DOTS] = { { "Chấm bi", "Polka dots" }, LOOK_DOTS, { -1, ART_W_N_DOTS }, { { 0, 0, 100 }, { ON_NUG_DOTS_X, ON_NUG_DOTS_Y, 100 } }, false },
    [OUTFIT_GRAD] = { { "Tốt nghiệp", "Graduation" }, LOOK_GRAD, { -1, ART_W_N_GRAD }, { { 0, 0, 100 }, { ON_NUG_GRAD_X, ON_NUG_GRAD_Y, 100 } }, false },
    [OUTFIT_CRUISE] = { { "Du thuyền", "Cruise" }, LOOK_CRUISE, { -1, ART_W_N_CRUISE }, { { 0, 0, 100 }, { ON_NUG_CRUISE_X, ON_NUG_CRUISE_Y, 100 } }, false },
    [OUTFIT_NHATBINH] = { { "Áo Nhật bình", "Áo Nhật bình" }, LOOK_NHATBINH, { -1, ART_W_N_NHATBINH }, { { 0, 0, 100 }, { ON_NUG_NHATBINH_X, ON_NUG_NHATBINH_Y, 100 } }, false },
    [OUTFIT_SCHOOL] = { { "Áo dài trắng", "White áo dài" }, LOOK_SCHOOL, { -1, ART_W_N_SCHOOL }, { { 0, 0, 100 }, { ON_NUG_SCHOOL_X, ON_NUG_SCHOOL_Y, 100 } }, false },
    [OUTFIT_PAJAMA] = { { "Đồ ngủ", "Pajamas" }, LOOK_PAJAMA, { -1, ART_W_N_PAJAMA }, { { 0, 0, 100 }, { ON_NUG_PAJAMA_X, ON_NUG_PAJAMA_Y, 100 } }, false },
    [OUTFIT_CHOIR] = { { "Ca đoàn", "Choir robe" }, LOOK_CHOIR, { -1, ART_W_N_CHOIR }, { { 0, 0, 100 }, { ON_NUG_CHOIR_X, ON_NUG_CHOIR_Y, 100 } }, false },
    [OUTFIT_PURPLE] = { { "Tóc tím", "Purple hair" }, LOOK_PURPLE, { -1, ART_W_N_PURPLE }, { { 0, 0, 100 }, { ON_NUG_PURPLE_X, ON_NUG_PURPLE_Y, 100 } }, false },
    [OUTFIT_NIGHT] = { { "Công chúa đêm", "Night princess" }, LOOK_NIGHT, { -1, ART_W_N_NIGHT }, { { 0, 0, 100 }, { ON_NUG_NIGHT_X, ON_NUG_NIGHT_Y, 100 } }, false },
    [OUTFIT_QIPAO] = { { "Sườn xám xanh", "Mint qipao" }, LOOK_QIPAO, { -1, ART_W_N_QIPAO }, { { 0, 0, 100 }, { ON_NUG_QIPAO_X, ON_NUG_QIPAO_Y, 100 } }, false },
    [OUTFIT_TRENCH] = { { "Áo măng tô", "Trench coat" }, LOOK_TRENCH, { -1, ART_W_N_TRENCH }, { { 0, 0, 100 }, { ON_NUG_TRENCH_X, ON_NUG_TRENCH_Y, 100 } }, false },
    [OUTFIT_RED] = { { "Đầm đỏ", "Red dress" }, LOOK_RED, { -1, ART_W_N_RED }, { { 0, 0, 100 }, { ON_NUG_RED_X, ON_NUG_RED_Y, 100 } }, false },
    [OUTFIT_PARADE] = { { "Đi xem diễu binh", "Parade day" }, LOOK_PARADE, { -1, ART_W_N_PARADE }, { { 0, 0, 100 }, { ON_NUG_PARADE_X, ON_NUG_PARADE_Y, 100 } }, false },
    [OUTFIT_SHELL] = { { "Vòng vỏ sò", "Seashells" }, LOOK_SHELL, { -1, ART_W_N_SHELL }, { { 0, 0, 100 }, { ON_NUG_SHELL_X, ON_NUG_SHELL_Y, 100 } }, false },
    [OUTFIT_BERET] = { { "Mũ nồi trắng", "White beret" }, LOOK_BERET, { -1, ART_W_N_BERET }, { { 0, 0, 100 }, { ON_NUG_BERET_X, ON_NUG_BERET_Y, 100 } }, false },
    [OUTFIT_DINO] = { { "Khủng long", "Dino park" }, LOOK_DINO, { -1, ART_W_N_DINO }, { { 0, 0, 100 }, { ON_NUG_DINO_X, ON_NUG_DINO_Y, 100 } }, false },
    [OUTFIT_OFFICE] = { { "Sơ mi trắng", "White shirt" }, LOOK_OFFICE, { -1, ART_W_N_OFFICE }, { { 0, 0, 100 }, { ON_NUG_OFFICE_X, ON_NUG_OFFICE_Y, 100 } }, false },
    [OUTFIT_CALL] = { { "Gọi video", "Video call" }, LOOK_CALL, { -1, ART_W_N_CALL }, { { 0, 0, 100 }, { ON_NUG_CALL_X, ON_NUG_CALL_Y, 100 } }, false },
    [OUTFIT_BDAY] = { { "Hoa sinh nhật", "Birthday roses" }, LOOK_BDAY, { -1, ART_W_N_BDAY }, { { 0, 0, 100 }, { ON_NUG_BDAY_X, ON_NUG_BDAY_Y, 100 } }, false },
    [OUTFIT_GALLERY] = { { "Phòng tranh", "Gallery night" }, LOOK_GALLERY, { -1, ART_W_N_GALLERY }, { { 0, 0, 100 }, { ON_NUG_GALLERY_X, ON_NUG_GALLERY_Y, 100 } }, false },
    [OUTFIT_PILATES] = { { "Tập Pilates", "Pilates" }, LOOK_PILATES, { -1, ART_W_N_PILATES }, { { 0, 0, 100 }, { ON_NUG_PILATES_X, ON_NUG_PILATES_Y, 100 } }, false },
    [OUTFIT_LEATHER] = { { "Đồ da đen", "Black leather" }, LOOK_LEATHER, { -1, ART_W_N_LEATHER }, { { 0, 0, 100 }, { ON_NUG_LEATHER_X, ON_NUG_LEATHER_Y, 100 } }, false },
    [OUTFIT_PIANO] = { { "Đàn piano", "Piano" }, LOOK_PIANO, { -1, ART_W_N_PIANO }, { { 0, 0, 100 }, { ON_NUG_PIANO_X, ON_NUG_PIANO_Y, 100 } }, false },
    [OUTFIT_SWAN] = { { "Tay phồng trắng", "Puff sleeves" }, LOOK_SWAN, { -1, ART_W_N_SWAN }, { { 0, 0, 100 }, { ON_NUG_SWAN_X, ON_NUG_SWAN_Y, 100 } }, false },
    [OUTFIT_DEER] = { { "Tuần lộc Noel", "Reindeer" }, LOOK_DEER, { -1, ART_W_N_DEER }, { { 0, 0, 100 }, { ON_NUG_DEER_X, ON_NUG_DEER_Y, 100 } }, false },
    [OUTFIT_BLONDE] = { { "Tóc vàng", "Blonde hair" }, LOOK_BLONDE, { -1, ART_W_N_BLONDE }, { { 0, 0, 100 }, { ON_NUG_BLONDE_X, ON_NUG_BLONDE_Y, 100 } }, false },
    [OUTFIT_LEOPARD] = { { "Áo da báo", "Leopard shirt" }, LOOK_LEOPARD, { -1, ART_W_N_LEOPARD }, { { 0, 0, 100 }, { ON_NUG_LEOPARD_X, ON_NUG_LEOPARD_Y, 100 } }, false },
    [OUTFIT_BUTTERFLY] = { { "Bướm và hoa", "Butterfly" }, LOOK_BUTTERFLY, { -1, ART_W_N_BUTTERFLY }, { { 0, 0, 100 }, { ON_NUG_BUTTERFLY_X, ON_NUG_BUTTERFLY_Y, 100 } }, false },
    [OUTFIT_ROBE] = { { "Áo choàng tắm", "Bathrobe" }, LOOK_ROBE, { -1, ART_W_N_ROBE }, { { 0, 0, 100 }, { ON_NUG_ROBE_X, ON_NUG_ROBE_Y, 100 } }, false },
    [OUTFIT_SPICY] = { { "Lẩu Thái", "Tom yum night" }, LOOK_SPICY, { -1, ART_W_N_SPICY }, { { 0, 0, 100 }, { ON_NUG_SPICY_X, ON_NUG_SPICY_Y, 100 } }, false },
    [OUTFIT_REDHAIR] = { { "Tóc đỏ", "Red hair" }, LOOK_REDHAIR, { -1, ART_W_N_REDHAIR }, { { 0, 0, 100 }, { ON_NUG_REDHAIR_X, ON_NUG_REDHAIR_Y, 100 } }, false },
    [OUTFIT_JEWEL] = { { "Thác nước", "Waterfall" }, LOOK_JEWEL, { -1, ART_W_N_JEWEL }, { { 0, 0, 100 }, { ON_NUG_JEWEL_X, ON_NUG_JEWEL_Y, 100 } }, false },
    [OUTFIT_SHAWL] = { { "Khăn choàng trắng", "White shawl" }, LOOK_SHAWL, { -1, ART_W_N_SHAWL }, { { 0, 0, 100 }, { ON_NUG_SHAWL_X, ON_NUG_SHAWL_Y, 100 } }, false },
    [OUTFIT_VARSITY] = { { "Áo varsity", "Varsity jacket" }, LOOK_VARSITY, { -1, ART_W_N_VARSITY }, { { 0, 0, 100 }, { ON_NUG_VARSITY_X, ON_NUG_VARSITY_Y, 100 } }, false },
    [OUTFIT_KITTY] = { { "Ôm mèo", "Kitten cuddle" }, LOOK_KITTY, { -1, ART_W_N_KITTY }, { { 0, 0, 100 }, { ON_NUG_KITTY_X, ON_NUG_KITTY_Y, 100 } }, false },
    [OUTFIT_MARKET] = { { "Đi siêu thị", "Supermarket" }, LOOK_MARKET, { -1, ART_W_N_MARKET }, { { 0, 0, 100 }, { ON_NUG_MARKET_X, ON_NUG_MARKET_Y, 100 } }, false },
    [OUTFIT_SCARF] = { { "Khăn đỏ", "Red scarf" }, LOOK_SCARF, { -1, ART_W_N_SCARF }, { { 0, 0, 100 }, { ON_NUG_SCARF_X, ON_NUG_SCARF_Y, 100 } }, false },
    [OUTFIT_KHANRAN] = { { "Khăn rằn", "Checked scarf" }, LOOK_KHANRAN, { -1, ART_W_N_KHANRAN }, { { 0, 0, 100 }, { ON_NUG_KHANRAN_X, ON_NUG_KHANRAN_Y, 100 } }, false },
    [OUTFIT_PALO] = { { "Áo nỉ rộng", "Big sweatshirt" }, LOOK_PALO, { -1, ART_W_N_PALO }, { { 0, 0, 100 }, { ON_NUG_PALO_X, ON_NUG_PALO_Y, 100 } }, false },
    [OUTFIT_CREAM] = { { "Áo hai dây kem", "Cream top" }, LOOK_CREAM, { -1, ART_W_N_CREAM }, { { 0, 0, 100 }, { ON_NUG_CREAM_X, ON_NUG_CREAM_Y, 100 } }, false },
    [OUTFIT_RAINBOW] = { { "Áo cầu vồng", "Rainbow tee" }, LOOK_RAINBOW, { -1, ART_W_N_RAINBOW }, { { 0, 0, 100 }, { ON_NUG_RAINBOW_X, ON_NUG_RAINBOW_Y, 100 } }, false },
    [OUTFIT_PLAID] = { { "Đồng phục", "School uniform" }, LOOK_PLAID, { -1, ART_W_N_PLAID }, { { 0, 0, 100 }, { ON_NUG_PLAID_X, ON_NUG_PLAID_Y, 100 } }, false },
    [OUTFIT_COCO] = { { "Áo trái dừa", "Coconut tee" }, LOOK_COCO, { -1, ART_W_N_COCO }, { { 0, 0, 100 }, { ON_NUG_COCO_X, ON_NUG_COCO_Y, 100 } }, false },
    [OUTFIT_STRIPES] = { { "Sơ mi sọc", "Striped shirt" }, LOOK_STRIPES, { -1, ART_W_N_STRIPES }, { { 0, 0, 100 }, { ON_NUG_STRIPES_X, ON_NUG_STRIPES_Y, 100 } }, false },
    [OUTFIT_SHORTHAIR] = { { "Tóc ngắn", "Short hair" }, LOOK_SHORTHAIR, { -1, ART_W_N_SHORTHAIR }, { { 0, 0, 100 }, { ON_NUG_SHORTHAIR_X, ON_NUG_SHORTHAIR_Y, 100 } }, false },
    [OUTFIT_UMBRELLA] = { { "Ô tím", "Purple umbrella" }, LOOK_UMBRELLA, { -1, ART_W_N_UMBRELLA }, { { 0, 0, 100 }, { ON_NUG_UMBRELLA_X, ON_NUG_UMBRELLA_Y, 100 } }, false },
    [OUTFIT_STRAW] = { { "Mũ cói", "Straw hat" }, LOOK_STRAW, { -1, ART_W_N_STRAW }, { { 0, 0, 100 }, { ON_NUG_STRAW_X, ON_NUG_STRAW_Y, 100 } }, false },
    [OUTFIT_SILK] = { { "Khăn lụa", "Silk scarf" }, LOOK_SILK, { -1, ART_W_N_SILK }, { { 0, 0, 100 }, { ON_NUG_SILK_X, ON_NUG_SILK_Y, 100 } }, false },
    [OUTFIT_TEADRESS] = { { "Váy hoa hồng", "Pink flower dress" }, LOOK_TEADRESS, { -1, ART_W_N_TEADRESS }, { { 0, 0, 100 }, { ON_NUG_TEADRESS_X, ON_NUG_TEADRESS_Y, 100 } }, false },
    [OUTFIT_CHURCH] = { { "Đi lễ", "Church day" }, LOOK_CHURCH, { -1, ART_W_N_CHURCH }, { { 0, 0, 100 }, { ON_NUG_CHURCH_X, ON_NUG_CHURCH_Y, 100 } }, false },
    [OUTFIT_FURSCARF] = { { "Áo da khăn lông", "Leather and fur" }, LOOK_FURSCARF, { -1, ART_W_N_FURSCARF }, { { 0, 0, 100 }, { ON_NUG_FURSCARF_X, ON_NUG_FURSCARF_Y, 100 } }, false },
    [OUTFIT_GREY] = { { "Đồ xám", "Cozy grey" }, LOOK_GREY, { -1, ART_W_N_GREY }, { { 0, 0, 100 }, { ON_NUG_GREY_X, ON_NUG_GREY_Y, 100 } }, false },
    [OUTFIT_COCOA] = { { "Váy nâu ren", "Brown lace dress" }, LOOK_COCOA, { -1, ART_W_N_COCOA }, { { 0, 0, 100 }, { ON_NUG_COCOA_X, ON_NUG_COCOA_Y, 100 } }, false },
    [OUTFIT_NEWSBOY] = { { "Mũ da", "Leather cap" }, LOOK_NEWSBOY, { -1, ART_W_N_NEWSBOY }, { { 0, 0, 100 }, { ON_NUG_NEWSBOY_X, ON_NUG_NEWSBOY_Y, 100 } }, false },
    [OUTFIT_EARMUFFS] = { { "Bịt tai lông", "Fluffy earmuffs" }, LOOK_EARMUFFS, { -1, ART_W_N_EARMUFFS }, { { 0, 0, 100 }, { ON_NUG_EARMUFFS_X, ON_NUG_EARMUFFS_Y, 100 } }, false },
    [OUTFIT_BOWS] = { { "Áo dài nơ trắng", "White bow áo dài" }, LOOK_BOWS, { -1, ART_W_N_BOWS }, { { 0, 0, 100 }, { ON_NUG_BOWS_X, ON_NUG_BOWS_Y, 100 } }, false },
    [OUTFIT_WHARF] = { { "Dạo bến cảng", "Harbor walk" }, LOOK_WHARF, { -1, ART_W_N_WHARF }, { { 0, 0, 100 }, { ON_NUG_WHARF_X, ON_NUG_WHARF_Y, 100 } }, false },
    [OUTFIT_DAISY] = { { "Váy hoa cúc", "Daisy skirt" }, LOOK_DAISY, { -1, ART_W_N_DAISY }, { { 0, 0, 100 }, { ON_NUG_DAISY_X, ON_NUG_DAISY_Y, 100 } }, false },
    [OUTFIT_CITY] = { { "Đêm thành phố", "City night" }, LOOK_CITY, { -1, ART_W_N_CITY }, { { 0, 0, 100 }, { ON_NUG_CITY_X, ON_NUG_CITY_Y, 100 } }, false },
    [OUTFIT_CORAL] = { { "Áo sọc cam", "Coral stripes" }, LOOK_CORAL, { -1, ART_W_N_CORAL }, { { 0, 0, 100 }, { ON_NUG_CORAL_X, ON_NUG_CORAL_Y, 100 } }, false },
    [OUTFIT_EMBROID] = { { "Quần hoa thêu", "Flower denim" }, LOOK_EMBROID, { -1, ART_W_N_EMBROID }, { { 0, 0, 100 }, { ON_NUG_EMBROID_X, ON_NUG_EMBROID_Y, 100 } }, false },
    [OUTFIT_TEAL] = { { "Tóc xanh túi đỏ", "Teal hair, red bag" }, LOOK_TEAL, { -1, ART_W_N_TEAL }, { { 0, 0, 100 }, { ON_NUG_TEAL_X, ON_NUG_TEAL_Y, 100 } }, false },
    [OUTFIT_PINSTRIPE] = { { "Váy sọc navy", "Navy stripe dress" }, LOOK_PINSTRIPE, { -1, ART_W_N_PINSTRIPE }, { { 0, 0, 100 }, { ON_NUG_PINSTRIPE_X, ON_NUG_PINSTRIPE_Y, 100 } }, false },
    [OUTFIT_GARDEN] = { { "Chân váy hoa", "Flower skirt" }, LOOK_GARDEN, { -1, ART_W_N_GARDEN }, { { 0, 0, 100 }, { ON_NUG_GARDEN_X, ON_NUG_GARDEN_Y, 100 } }, false },
    [OUTFIT_THAI] = { { "Đồ Thái", "Thai dress" }, LOOK_THAI, { -1, ART_W_N_THAI }, { { 0, 0, 100 }, { ON_NUG_THAI_X, ON_NUG_THAI_Y, 100 } }, false },
    [OUTFIT_LIGHTS] = { { "Phố đèn vàng", "Fairy lights" }, LOOK_LIGHTS, { -1, ART_W_N_LIGHTS }, { { 0, 0, 100 }, { ON_NUG_LIGHTS_X, ON_NUG_LIGHTS_Y, 100 } }, false },
    [OUTFIT_DENIM] = { { "Áo khoác bò", "Denim jacket" }, LOOK_DENIM, { -1, ART_W_N_DENIM }, { { 0, 0, 100 }, { ON_NUG_DENIM_X, ON_NUG_DENIM_Y, 100 } }, false },
    [OUTFIT_PICNIC] = { { "Dã ngoại", "Picnic day" }, LOOK_PICNIC, { -1, ART_W_N_PICNIC }, { { 0, 0, 100 }, { ON_NUG_PICNIC_X, ON_NUG_PICNIC_Y, 100 } }, false },
    [OUTFIT_SWEATER] = { { "Áo len hồng", "Pink sweater" }, LOOK_SWEATER, { -1, ART_W_N_SWEATER }, { { 0, 0, 100 }, { ON_NUG_SWEATER_X, ON_NUG_SWEATER_Y, 100 } }, false },
    [OUTFIT_OCEAN] = { { "Đầm xanh biển", "Ocean dress" }, LOOK_OCEAN, { -1, ART_W_N_OCEAN }, { { 0, 0, 100 }, { ON_NUG_OCEAN_X, ON_NUG_OCEAN_Y, 100 } }, false },
    [OUTFIT_KNIT] = { { "Áo len gi-lê", "Cable knit vest" }, LOOK_KNIT, { -1, ART_W_N_KNIT }, { { 0, 0, 100 }, { ON_NUG_KNIT_X, ON_NUG_KNIT_Y, 100 } }, false },
    [OUTFIT_SIAM] = { { "Đồ Thái xanh", "Blue Thai dress" }, LOOK_SIAM, { -1, ART_W_N_SIAM }, { { 0, 0, 100 }, { ON_NUG_SIAM_X, ON_NUG_SIAM_Y, 100 } }, false },
    [OUTFIT_CROCHET] = { { "Đầm móc đi biển", "Crochet beach" }, LOOK_CROCHET, { -1, ART_W_N_CROCHET }, { { 0, 0, 100 }, { ON_NUG_CROCHET_X, ON_NUG_CROCHET_Y, 100 } }, false },
    [OUTFIT_SILKPJ] = { { "Đồ ngủ chấm bi", "Dotted pajamas" }, LOOK_SILKPJ, { -1, ART_W_N_SILKPJ }, { { 0, 0, 100 }, { ON_NUG_SILKPJ_X, ON_NUG_SILKPJ_Y, 100 } }, false },
    [OUTFIT_STORE] = { { "Quần sọc", "Striped trousers" }, LOOK_STORE, { -1, ART_W_N_STORE }, { { 0, 0, 100 }, { ON_NUG_STORE_X, ON_NUG_STORE_Y, 100 } }, false },
    [OUTFIT_HEARTS] = { { "Áo len trái tim", "Heart sweater" }, LOOK_HEARTS, { -1, ART_W_N_HEARTS }, { { 0, 0, 100 }, { ON_NUG_HEARTS_X, ON_NUG_HEARTS_Y, 100 } }, false },
    [OUTFIT_BOAT] = { { "Đi thuyền", "Boat trip" }, LOOK_BOAT, { -1, ART_W_N_BOAT }, { { 0, 0, 100 }, { ON_NUG_BOAT_X, ON_NUG_BOAT_Y, 100 } }, false },
    [OUTFIT_LILY] = { { "Áo hoa ly", "Lily top" }, LOOK_LILY, { -1, ART_W_N_LILY }, { { 0, 0, 100 }, { ON_NUG_LILY_X, ON_NUG_LILY_Y, 100 } }, false },
    [OUTFIT_RIBBON] = { { "Nơ chấm bi", "Dotted ribbon" }, LOOK_RIBBON, { -1, ART_W_N_RIBBON }, { { 0, 0, 100 }, { ON_NUG_RIBBON_X, ON_NUG_RIBBON_Y, 100 } }, false },
    [OUTFIT_SUNHAT] = { { "Mũ cói ren", "Lace sun hat" }, LOOK_SUNHAT, { -1, ART_W_N_SUNHAT }, { { 0, 0, 100 }, { ON_NUG_SUNHAT_X, ON_NUG_SUNHAT_Y, 100 } }, false },
    [OUTFIT_SNOWY] = { { "Khăn len trắng", "White scarf" }, LOOK_SNOWY, { -1, ART_W_N_SNOWY }, { { 0, 0, 100 }, { ON_NUG_SNOWY_X, ON_NUG_SNOWY_Y, 100 } }, false },
};
static life_t   life;
static int      try_on = -1;             /* shown for now instead of what it really wears */
static uint16_t light_color = WHITE;     /* what `white` turns it into */
static int      wear_room = 148;         /* how tall it may be with a hat on */
/* One row of one of her dresses: first what they share, then what is its own. */
static void look_row(const look_t *l, int pose, int y, uint16_t *color, uint8_t *alpha) {
    for (const look_t *from = &looks[LOOKS]; ; from = l) {
        const uint8_t *d = from->data + from->row[pose * LOOK_H + y];
        for (int x = 0; x < LOOK_W;) {
            const unsigned what = *d >> 6, shared = !what && (*d & 32u), n = (*d & (what ? 63u : 31u)) + 1u;
            d++;
            if (x + (int)n > LOOK_W) return;
            if (!shared) memset(alpha + x, what ? 15 : 0, n);
            if (what == 1u) { for (unsigned i = 0; i < n; i++) color[x + i] = from->palette[*d]; d++; }
            if (what >= 2u) { for (unsigned i = 0; i < n; i++) color[x + i] = from->palette[d[i]]; d += n; }
            if (what == 3u) { for (unsigned i = 0; i < n; i++) alpha[x + i] = i & 1u ? d[i >> 1] >> 4 : d[i >> 1] & 15u; d += (n + 1u) / 2u; }
            x += (int)n;
        }
        if (from == l) return;
    }
}
static int wearing(void) { return try_on >= 0 ? try_on : life.wear < OUTFITS ? life.wear : OUTFIT_NONE; }

#define HER_ROWS 220
static void stamp_her(int face, int cx, int bottom, float wide, float high, float turn, bool dummy) {
    const wear_t *const on = &wardrobe[wearing()];
    const look_t *const look = !pet.nugget && on->look >= 0 && face >= ART_FACE_HAPPY && face < ART_FACE_HAPPY + 10 ? &looks[on->look] : NULL;
    const art_t *p = &art[face], *d = &art[ART_PACIFIER], *w = on->id[pet.nugget] >= 0 ? &art[on->id[pet.nugget]] : NULL;
    const art_t *const front = pet.nugget && wearing() == OUTFIT_WINGS ? &art[ART_W_N_ANGEL] : NULL;         /* lace, over the nugget; the wings are behind it */
    const int wx = on->at[pet.nugget].x, wy = on->at[pet.nugget].y, size = on->at[pet.nugget].size;
    const int over = w && wy < 0 ? -wy : 0, beside = w && wx < 0 ? -wx : 0;         /* how far it sticks out of the picture */
    const age_t age = age_now();
    static const float heads[3] = { 0.76f, 0.88f, 1.0f }, bodies[3] = { 0.42f, 0.68f, 1.0f };
    const int neck = pet.nugget ? p->h : 84;                 /* the row under her chin */
    float head = pet.nugget ? tall() : heads[age], low = pet.nugget ? head : bodies[age];
    const float full = (float)(neck + over) * head + (float)(p->h - neck) * low;
    if (full > (float)wear_room) { head *= (float)wear_room / full; low *= (float)wear_room / full; }
    const int top = (int)((float)neck * head * high), all = top + (int)((float)(p->h - neck) * low * high), above = (int)((float)over * head * high);
    static int16_t  rows[HER_ROWS];                          /* for each row on screen, from the top of a hat: the one in the picture, */
    static uint16_t steps[HER_ROWS];                         /* and how far a step to the side goes in it, in 1/256 */
    if (all + above > HER_ROWS || top <= 0) return;
    for (int y = -above; y < all; y++) {
        const int row = y < 0 ? -((-y) * neck / top) - 1 : y < top ? y * neck / top : neck + (y - top) * (p->h - neck) / (all - top);
        const float past = y < top ? 0.0f : (float)(y - top) / 5.0f;                 /* the neck, not a step */
        rows[y + above] = (int16_t)(row < p->h ? row : p->h - 1);
        steps[y + above] = (uint16_t)(256.0f / ((past >= 1.0f ? low : head + (low - head) * past) * wide));
    }
    const float cosine = cosf(turn), sine = sinf(turn);
    int cy = bottom - all / 2;
    if (pet.nugget) {                                        /* its lowest point stays on the ground: the round body or a foot */
        const float body = 2.0f * cosine + sqrtf(53.0f * 53.0f * sine * sine + 46.0f * 46.0f * cosine * cosine);
        const float foot = 27.0f * fabsf(sine) + 54.0f * cosine;
        cy = bottom - (int)((body > foot ? body : foot) * head * high) - 2;
    }
    if (look) {                                              /* in a dress she sways instead of turning: then a row stays a row */
        static uint16_t color[LOOK_W];
        static uint8_t alpha[LOOK_W];
        const int reach = (int)((float)(LOOK_W / 2 + beside) * head * wide) + 1;
        int is = -1;
        for (int v = 0; v < all; v++) {
            const int y = bottom - all + v;
            if (y < 0 || y >= SCENE_H) continue;
            if (rows[v + above] != is) { is = rows[v + above]; look_row(look, face - ART_FACE_HAPPY, is, color, alpha); }
            uint16_t *dst = &scene[y * SCENE_W];
            const int mid = cx - (int)(turn * (float)(v - all / 2));
            for (int x = -reach; x <= reach; x++) {
                const int u = (x * (int)steps[v + above] >> 8) + LOOK_W / 2;
                if (mid + x < 0 || mid + x >= SCENE_W) continue;
                uint16_t c = 0;
                if (w && on->behind && u >= wx && u - wx < w->w && is >= wy && is - wy < w->h) {      /* wings, behind the dress */
                    const unsigned wa = art_at(w, (unsigned)(u - wx), (unsigned)(is - wy), &c);
                    if (wa) dst[mid + x] = blend(dst[mid + x], white ? blend(c, light_color, white) : c, wa);
                }
                if (u < 0 || u >= LOOK_W) continue;
                c = color[u];
                if (alpha[u]) dst[mid + x] = blend(dst[mid + x], white ? blend(c, light_color, white) : c, alpha[u]);
                const int du = u - (LOOK_W - d->w) / 2, dv = is - 63;
                if (!dummy || age != AGE_BABY || du < 0 || du >= d->w || dv < 0 || dv >= d->h) continue;
                const unsigned da = art_at(d, (unsigned)du, (unsigned)dv, &c);
                if (da) dst[mid + x] = blend(dst[mid + x], c, da);
            }
        }
        return;
    }
    const int half = (int)((float)(p->w / 2 + beside) * head * wide) + 1, tallest = all / 2 + above + 1;
    const bool turned = fabsf(turn) > 0.01f;
    const int corner = turned ? (int)sqrtf((float)(half * half + tallest * tallest)) + 1 : 0;
    const int rx = turned ? corner : half, up = turned ? corner : tallest, down = turned ? corner : all / 2 + 1;
    const int32_t c = (int32_t)(cosine * 65536.0f), n = (int32_t)(sine * 65536.0f);
    const int x0 = cx - rx < 0 ? -cx : -rx, x1 = cx + rx >= SCENE_W ? SCENE_W - 1 - cx : rx;
    for (int y = -up; y <= down; y++) {
        if (cy + y < 0 || cy + y >= SCENE_H) continue;
        uint16_t *dst = &scene[(cy + y) * SCENE_W];
        for (int x = x0; x <= x1; x++) {
            const int v = ((c * y - n * x) >> 16) + all / 2;
            if (v < -above || v >= all) continue;
            const int u = ((((c * x + n * y) >> 8) * (int)steps[v + above]) >> 16) + p->w / 2, row = rows[v + above];
            uint16_t under = dst[cx + x], worn = 0;
            unsigned wa = 0;
            if (w && u >= wx && row >= wy) {
                const int du = size == 100 ? u - wx : (u - wx) * 100 / size, dv = size == 100 ? row - wy : (row - wy) * 100 / size;
                if (du < w->w && dv < w->h) {
                    wa = art_at(w, (unsigned)du, (unsigned)dv, &worn);
                    if (wa && white) worn = blend(worn, light_color, white);
                }
            }
            if (wa && on->behind) under = blend(under, worn, wa);
            if (u >= 0 && u < p->w && row >= 0) {
                uint16_t c1 = 0;
                const unsigned a = art_at(p, (unsigned)u, (unsigned)row, &c1);
                if (a) under = blend(under, white ? blend(c1, light_color, white) : c1, a);
                if (dummy && age == AGE_BABY) {
                    const int du = u - (p->w - d->w) / 2, dv = row - 63;
                    if (du >= 0 && du < d->w && dv >= 0 && dv < d->h) {
                        const unsigned da = art_at(d, (unsigned)du, (unsigned)dv, &c1);
                        if (da) under = blend(under, c1, da);
                    }
                }
            }
            if (wa && !on->behind) under = blend(under, worn, wa);
            if (front && u >= ON_NUG_ANGEL_X && u - ON_NUG_ANGEL_X < front->w && row >= ON_NUG_ANGEL_Y && row - ON_NUG_ANGEL_Y < front->h) {
                wa = art_at(front, (unsigned)(u - ON_NUG_ANGEL_X), (unsigned)(row - ON_NUG_ANGEL_Y), &worn);
                if (wa) under = blend(under, white ? blend(worn, light_color, white) : worn, wa);
            }
            dst[cx + x] = under;
        }
    }
}

static void stamp1(int id, int cx, int bottom) { stamp(id, cx, bottom, art[id].w, art[id].h); }

static void shadow(int cx, int half) {
    const uint16_t c = screen == ON_WELCOME ? (pet.nugget ? RGB(44, 18, 4) : RGB(36, 10, 42)) : night ? RGB(18, 18, 48) : screen == ON_PET && part_shown ? blend(ground(), 0, 5) : RGB(66, 26, 60);
    if (half < 8) half = 8;
    for (int y = -6; y <= 6; y++) {
        const int w = (int)(sqrtf(1.0f - (float)(y * y) / 42.0f) * (float)half);
        for (int x = cx - w; x <= cx + w; x++)
            if (x >= 0 && x < SCENE_W) scene[(148 + y) * SCENE_W + x] = c;
    }
}

/* ----------------------------------------------------------------- clock -- */
/* The board's own clock chip. Set over USB: set_clock.py sends
 * @YYMMDDhhmmssW, W being 1 for Monday to 7 for Sunday. Hidden until set. */
static mcp7940_time_t today;
static bool clock_ok;

static void read_clock(void) {
    clock_ok = mcp7940_read_time(&today) && mcp7940_is_configured(&today) && mcp7940_is_oscillating(&today) &&
               today.year >= 26u && today.wkday >= 1u && today.wkday <= 7u;
}

/* The time from a phone or the internet. The chip keeps its own unless it is really wrong. */
/* How long it was switched off is only known once the clock is right again, which can take a while. */
static uint32_t last_seen;                  /* from before it was switched on */
static bool     away_known;                 /* and it has been counted */
static steps_t steps;                    /* hers, not the pet's: a new pet leaves them alone */
static uint32_t clock_seconds(void) { return (uint32_t)when_seconds(today.year, today.month, today.date, today.hour, today.min, today.sec); }
static uint32_t seen_now(void) { return away_known && clock_ok ? clock_seconds() : last_seen; }

static void clock_told(const uint8_t *m) {
    mcp7940_time_t t;
    memset(&t, 0, sizeof t);
    t.year = m[1]; t.month = m[2]; t.date = m[3]; t.hour = m[4]; t.min = m[5]; t.sec = m[6]; t.wkday = m[7];
    if (t.year < 26u) return;
    read_clock();
    if (clock_ok) {
        const long off = when_seconds(t.year, t.month, t.date, t.hour, t.min, t.sec) -
                         when_seconds(today.year, today.month, today.date, today.hour, today.min, today.sec);
        if (off > -20 && off < 20 && t.wkday == today.wkday) return;
        t.trim = today.trim;
    }
    DIAG("[clock] told the time: %s\n", mcp7940_write_time(&t) ? "set" : "NOT set");
}

static bool clock_input(int c) {         /* true when the character was for the clock */
    static char in[13];
    static unsigned n = sizeof in;
    if (c == '@') { n = 0; return true; }
    if (n >= sizeof in || c < '0' || c > '9') return false;
    in[n++] = (char)(c - '0');
    if (n < sizeof in) return true;
    mcp7940_time_t t;
    const bool known = mcp7940_read_time(&t);
    const uint8_t trim = known ? t.trim : 0u;
    memset(&t, 0, sizeof t);
#define TWO(i) (uint8_t)(in[i] * 10 + in[(i) + 1])
    t.year = TWO(0); t.month = TWO(2); t.date = TWO(4);
    t.hour = TWO(6); t.min = TWO(8); t.sec = TWO(10);
#undef TWO
    t.wkday = (uint8_t)in[12];
    t.trim = trim;
    DIAG("[clock] %s\n", mcp7940_write_time(&t) ? "set" : "NOT set");
    return true;
}

/* A line of text in the scene, ending at `right`; whatever is drawn later covers it. */
static void scene_text(int right, int y, const char *s, uint16_t fg) {
    const char *end = s + strlen(s);
    int x = right - (int)text_width(s, end);
    while (s < end) {
        const unsigned c = next_code(&s, end);
        const glyph_t *g = glyph(c);
        if (!g) { x += c == ' ' ? FONT_SPACE : 0; continue; }
        for (int j = 0; j < g->h; j++) {
            for (int i = 0; i < g->w; i++) {
                const int px = x + g->x + i, py = y + g->y + j;
                if (px < 0 || px >= SCENE_W || py < 0 || py >= SCENE_H) continue;
                const unsigned k = (unsigned)(j * g->w + i), two = font_alpha[g->at + (k >> 1)];
                uint16_t *d = &scene[py * SCENE_W + px];
                *d = blend(*d, fg, k & 1u ? two >> 4 : two & 15u);
            }
        }
        x += g->step;
    }
}

/* The weather from the internet: Celsius in Vietnamese, Fahrenheit in English. */
static int sky_tenths;
static uint8_t sky_kind;                 /* SKY_* */
static uint32_t sky_at;                  /* 0: nothing heard */

static void draw_outside(void) {
    const uint32_t now = to_ms_since_boot(get_absolute_time());
    if (!sky_at || (int32_t)(now - sky_at) > 200000) return;
    static const char *const words[2][7] = { { "Nắng", "Quang", "Mây", "Sương", "Mưa", "Tuyết", "Dông" },
                                             { "Sunny", "Clear", "Cloudy", "Fog", "Rain", "Snow", "Storm" } };
    char s[16];
    const int t = pet.english ? sky_tenths * 9 / 5 + 320 : sky_tenths;
    snprintf(s, sizeof s, "%d°%c", (t + (t < 0 ? -5 : 5)) / 10, pet.english ? 'F' : 'C');
    scene_text(250, 75, s, RGB(130, 215, 255));
    scene_text(250, 100, words[pet.english ? 1 : 0][sky_kind - 1u], RGB(130, 215, 255));
}

/* A window on the wall: the sky at this time of day, with the weather when it is known. */
#define WINDOW_X 5
#define WINDOW_Y 45
#define WINDOW_W 50
#define WINDOW_H 46
static void window_dot(int x, int y, int w, int h, uint16_t c) {         /* inside the window only */
    for (int j = y < 0 ? 0 : y; j < y + h && j < WINDOW_H; j++)
        for (int i = x < 0 ? 0 : x; i < x + w && i < WINDOW_W; i++) scene[(WINDOW_Y + j) * SCENE_W + WINDOW_X + i] = c;
}
static void draw_window(uint32_t now) {
    if (!part || !clock_ok) return;
    static const uint16_t top[] = { 0, RGB(120, 186, 240), RGB(76, 160, 240), RGB(92, 64, 140), RGB(12, 16, 52) };
    static const uint16_t low[] = { 0, RGB(255, 214, 178), RGB(186, 226, 255), RGB(255, 150, 90), RGB(44, 46, 104) };
    const uint16_t frame = night ? RGB(70, 62, 96) : RGB(236, 206, 190);
    const unsigned kind = sky_at && (int32_t)(now - sky_at) <= 200000 ? sky_kind : 0u;
    const bool dark = part == PART_NIGHT, grey = kind >= SKY_CLOUDS, wet = kind == SKY_RAIN || kind == SKY_STORM;
    const bool flash = kind == SKY_STORM && now % 5200u < 120u;
    for (int y = -3; y < WINDOW_H + 3; y++)
        for (int x = -3; x < WINDOW_W + 3; x++) scene[(WINDOW_Y + y) * SCENE_W + WINDOW_X + x] = frame;
    for (int y = 0; y < WINDOW_H; y++) {
        uint16_t c = blend(top[part], low[part], (unsigned)y * 15u / (WINDOW_H - 1u));
        if (grey) c = blend(c, dark ? RGB(38, 40, 62) : RGB(150, 160, 178), wet ? 11u : 8u);
        if (flash) c = blend(c, WHITE, 10);
        window_dot(0, y, WINDOW_W, 1, c);
    }
    if (dark && !grey)
        for (uint32_t i = 0; i < 9u; i++) {                              /* they twinkle */
            const int size = (now / 700u + i * 5u) % 9u ? 1 : 2;
            window_dot((int)(i * 23u % 47u) + 1, (int)(i * 17u % 39u) + 2, size, size, RGB(255, 244, 200));
        }
    /* The sun goes over from five to eight, the moon through the night. */
    const int minute = today.hour * 60 + today.min, since = dark ? (minute + 240) % 1440 : minute - 300, all = dark ? 540 : 900;
    const int x = 11 + since * (WINDOW_W - 22) / all, up = (int)(18.0f * sinf(3.14159f * (float)since / (float)all));
    if (!grey) stamp1(dark ? ART_MOON : ART_SUN, WINDOW_X + x, WINDOW_Y + 38 - up);
    if (grey) {
        const int drift = (int)(6.0f * sinf((float)(now % 100000u) * 6.2831853f / 25000.0f));
        stamp1(ART_CLOUD, WINDOW_X + 20 + drift, WINDOW_Y + 19);
        stamp1(ART_CLOUD, WINDOW_X + 31 - drift, WINDOW_Y + 28);
    }
    for (uint32_t i = 0; i < 9u; i++) {
        const int at = (int)(i * 19u % 47u) + 1;
        if (wet) window_dot(at, (int)((now / 12u + i * 29u) % 60u) - 8, 1, 6, RGB(150, 200, 255));
        if (kind == SKY_SNOW) window_dot(at + (int)(2.0f * sinf((float)(now % 100000u) / 500.0f + (float)i)), (int)((now / 60u + i * 29u) % 52u) - 3, 2, 2, WHITE);
    }
    if (kind == SKY_FOG) for (int y = 14; y < WINDOW_H; y += 9) window_dot(0, y, WINDOW_W, 4, blend(low[part], RGB(210, 214, 224), dark ? 5u : 11u));
    if (night) for (int y = 0; y < WINDOW_H; y++)                        /* asleep: the room is dark, and so is the window */
        for (int i = 0; i < WINDOW_W; i++) { uint16_t *p = &scene[(WINDOW_Y + y) * SCENE_W + WINDOW_X + i]; *p = blend(*p, RGB(16, 16, 44), 6); }
    window_dot(WINDOW_W / 2 - 1, 0, 2, WINDOW_H, frame);
    window_dot(0, WINDOW_H / 2 - 1, WINDOW_W, 2, frame);
    for (int y = 0; y < 4; y++)                                           /* and a sill */
        for (int i = -5; i < WINDOW_W + 5; i++) scene[(WINDOW_Y + WINDOW_H + 2 + y) * SCENE_W + WINDOW_X + i] = blend(frame, 0, y == 3 ? 5u : 1u);
}

static void draw_clock(void) {
    draw_outside();
    char s[16];
    snprintf(s, sizeof s, "Lv %d", level_now(&level));                   /* and a bar to the next one */
    scene_text(4 + (int)text_width(s, s + strlen(s)), 0, s, accent());
    const int part = (int)level_part(&level) * 52 / 100;
    for (int y = 30; y < 35; y++)
        for (int x = 0; x < 52; x++) scene[y * SCENE_W + 4 + x] = x < part ? accent() : dim();
    if (!clock_ok) return;
    snprintf(s, sizeof s, "%02u:%02u", today.hour, today.min);
    scene_text(250, 0, s, WHITE);
    static const char *const days[] = { "Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun" };
    if (pet.english) snprintf(s, sizeof s, "%s", days[today.wkday - 1u]);
    else if (today.wkday == 7u) snprintf(s, sizeof s, "CN");
    else snprintf(s, sizeof s, "Thứ %u", today.wkday + 1u);
    scene_text(250, 25, s, accent());
    if (pet.english) snprintf(s, sizeof s, "%u/%u", today.month, today.date);
    else snprintf(s, sizeof s, "%u/%u", today.date, today.month);
    scene_text(250, 50, s, accent());
}

/* ------------------------------------------------------------- reactions -- */
typedef enum { R_NONE, R_EAT, R_HUG, R_PLAY, R_NO, R_TIRED, R_WAKE, R_DIZZY, R_MOMENT } react_t;
static react_t react;
static uint32_t react_at, react_ms;
static moment_t doing;                   /* with R_MOMENT: what it does by itself */
static bool     brought;                 /* and that present was worth something */

static void start_react(react_t r, uint32_t ms, uint32_t now) {
    react = r;
    react_at = now;
    react_ms = ms;
}

/* Little things floating up around her. */
static void floaters(int id, uint32_t t, int count) {
    for (int i = 0; i < count; i++) {
        const uint32_t life = 1500u, age = (t + (uint32_t)i * life / (uint32_t)count) % life;
        const int side = i & 1 ? 1 : -1;
        const int x = 128 + side * (62 + (i * 17) % 34) + (int)(6.0f * sinf((float)age / 170.0f + (float)i));
        const int size = age < 200u ? (int)(art[id].w * age / 200u) : art[id].w;
        stamp(id, x, 120 - (int)(age * 90u / life), size, size * art[id].h / art[id].w);
    }
}

#define MOMENT_MS 6000u
#define MOMENT_OPENS 2300u               /* the present */
static const char *moment_says(uint32_t t) {
    static const char *const says[MOMENTS][2] = { [MOMENT_FLOWER] = { "Có bông hoa nè! ♥", "I found a flower! ♥" }, [MOMENT_DANCE] = { "Nhảy cùng nhé!", "Dance with me!" },
        [MOMENT_VISITOR] = { "Bướm kìa!", "A butterfly!" }, [MOMENT_YAWN] = { "Khuya rồi đó...", "It's getting late..." }, [MOMENT_RAIN] = { "Mưa rồi nè!", "It's raining!" }, [MOMENT_SNOW] = { "Tuyết rơi nè!", "It's snowing!" } };
    if (doing == MOMENT_GIFT) return t < MOMENT_OPENS ? (pet.english ? "This is for you..." : "Tặng nè...") : brought ? (pet.english ? "A little gift! +10 XP" : "Quà nhỏ! +10 XP") : pet.english ? "A little gift! ♥" : "Quà nhỏ nè! ♥";
    if (doing == MOMENT_VISITOR && part >= PART_EVENING) return pet.english ? "Fireflies!" : "Đom đóm kìa!";
    return says[doing][pet.english ? 1 : 0];
}

static void scene_dot(int x, int y, int w, int h, uint16_t c, unsigned a) {
    for (int j = y < 0 ? 0 : y; j < y + h && j < SCENE_H; j++)
        for (int i = x < 0 ? 0 : x; i < x + w && i < SCENE_W; i++) scene[j * SCENE_W + i] = blend(scene[j * SCENE_W + i], c, a);
}

/* What belongs to it; `x` is the middle of the pet and `top` the top of its head. */
static void moment_behind(uint32_t t, int x, int top) {
    const int high = t < 350u ? (int)(t * 66u / 350u) : t > MOMENT_MS - 350u && t < MOMENT_MS ? (int)((MOMENT_MS - t) * 66u / 350u) : 66;
    if (doing != MOMENT_RAIN) return;
    int roof = top + 10;                                     /* where the umbrella ends */
    if (roof < 38) roof = 38;
    for (uint32_t i = 0; i < 26u; i++) {
        const int rx = (int)(i * 61u % SCENE_W), ry = (int)((t / 4u + i * 47u) % 176u) - 12;
        if (rx > x - 52 && rx < x + 52 && ry > roof - 34) continue;                 /* dry under it */
        scene_dot(rx, ry, 2, 9, RGB(140, 190, 255), 9);
    }
    if (high > 4) stamp(ART_UMBRELLA, x, roof + 28, 108 * high / 66, high);
}

static void moment_front(uint32_t t, int x, int floor) {
    if (doing == MOMENT_FLOWER) {
        const int high = t < 500u ? (int)(t * 44u / 500u) : 44;
        if (high > 2) stamp(ART_FLOWER, x - 66 + (int)(2.0f * sinf((float)t / 300.0f)), floor, 30 * high / 44, high);
    } else if (doing == MOMENT_DANCE) { floaters(ART_MUSIC, t, 5); floaters(ART_STAR, t + 700u, 3); }
    else if (doing == MOMENT_VISITOR && part >= PART_EVENING) {
        for (uint32_t i = 0; i < 7u; i++) {
            const float a = (float)t / (900.0f + 90.0f * (float)i) + (float)i * 1.7f;
            const int fx = 128 + (int)((40.0f + 11.0f * (float)i) * cosf(a)), fy = 62 + (int)(40.0f * sinf(a * 1.3f));
            const unsigned glow = (unsigned)(7.0f + 6.0f * sinf((float)t / 260.0f + (float)i * 2.0f));
            scene_dot(fx - 3, fy - 3, 8, 8, RGB(190, 230, 90), glow / 3u);
            scene_dot(fx - 1, fy - 1, 4, 4, RGB(240, 255, 150), glow);
        }
    } else if (doing == MOMENT_VISITOR) {                    /* in from the left, round it, and away */
        const float p = (float)t / (float)MOMENT_MS;
        const int bx = (int)(-20.0f + 296.0f * p + 34.0f * sinf(p * 12.6f)), by = 46 + (int)(24.0f * sinf(p * 17.0f)) + (int)(3.0f * sinf((float)t / 70.0f));
        stamp(ART_BUTTERFLY, bx, by, 8 + (int)(18.0f * fabsf(sinf((float)t / 85.0f))), 22);
    } else if (doing == MOMENT_GIFT) {
        const int gx = x < 104 ? 26 : x - 78;
        const int drop = t < 400u ? (int)((400u - t) * 120u / 400u) : 0;
        if (t < MOMENT_OPENS) stamp1(ART_GIFT, gx + (t > 1300u ? (int)(3.0f * sinf((float)t / 28.0f)) : 0), floor + 3 - drop);
        else { floaters(ART_HEART, t, 5); floaters(ART_STAR, t + 400u, 5); }
    } else if (doing == MOMENT_SNOW) {
        for (uint32_t i = 0; i < 30u; i++) {
            const int size = 2 + (int)(i % 3u);
            scene_dot((int)(i * 61u % SCENE_W) + (int)(6.0f * sinf((float)t / 600.0f + (float)i)), (int)((t / (14u + i % 3u * 5u) + i * 47u) % 168u) - 6, size, size, WHITE, 12);
        }
    }
}

static motion_t motion;
static bool     motion_ok;

/* Stars going round the head; half of them are behind it at any time. */
static void dizzy_stars(int cx, int cy, uint32_t t, bool front) {
    for (int i = 0; i < 4; i++) {
        const float a = (float)t / 170.0f + (float)i * 1.5708f, s = sinf(a);
        if ((s > 0) == front) stamp1(ART_STAR, cx + (int)(58.0f * cosf(a)), cy + (int)(11.0f * s));
    }
}

/* The talk-back game: hold blue, say something, let go, and it is said back. */
typedef enum { TALK_OFF, TALK_LISTEN, TALK_SPEAK } talk_t;
static talk_t   talk;
static unsigned heard_blocks, heard_size;
static int      heard_loudest;
static uint32_t talk_at;
static bool     talked;                  /* she knows about holding the button */

static uint32_t grew_at;
static int      level_shown = 1;         /* the last one that was celebrated */
static bool     leveled;                 /* a new level, not shown yet */

static bool mouth_open(uint32_t now) {
    const uint32_t from = (now - talk_at) * 8u;
    if (from + 240u > heard_size) return false;
    int32_t sum = 0;
    for (unsigned i = 0; i < 240u; i += 4) sum += abs(heard[from + i]);
    return sum / 60 > 1500;
}

static void caption(const char *s) { scene_text(SCENE_W - 6, 0, s, WHITE); }

static uint32_t snooze_at;               /* when it rings again; 0: not snoozing */

/* When she sleeps or it is snoozed: the time it will ring. */
static void draw_alarm_time(uint32_t now) {
    char s[48];
    if (snooze_at) {
        const unsigned left = ((uint32_t)(snooze_at - now) + 59999u) / 60000u;
        snprintf(s, sizeof s, pet.english ? "Again in %u min" : "Báo lại sau %u phút", left);
    } else if (pet.asleep && alarm_set.on) {
        snprintf(s, sizeof s, pet.english ? "Alarm %02u:%02u" : "Báo thức %02u:%02u", alarm_set.hour, alarm_set.min);
    } else return;
    scene_text(SCENE_W - 6, 124, s, WHITE);
}

/* What the radio says; the rest of it is further down. */
static int      radio_does = 99;         /* RADIO_*; 99: the Wi-Fi module has not said */
static char     station[NAME_TEXT + 1u], song[SONG_TEXT + 1u];
static bool     songs_inside;            /* the songs kept on the gift, not a station */
static const char *station_name(void) { return songs_inside ? (pet.english ? "Songs • No Wi-Fi" : "Nhạc • Không cần Wi-Fi") : station; }
#define BAND 25                          /* the song's strip at the bottom of the scene */

/* What is playing, along the bottom; it runs past when it is long. */
static void draw_song(uint32_t now) {
    const char *s = song[0] ? song : station_name();
    for (unsigned i = SCENE_W * (SCENE_H - BAND); i < SCENE_W * SCENE_H; i++) scene[i] = wall();
    static uint32_t since;
    static char shown_song[sizeof song];
    if (strcmp(shown_song, s)) { strcpy(shown_song, s); since = now; }
    const int width = (int)text_width(s, s + strlen(s)), y = SCENE_H - BAND - 3;
    if (width <= SCENE_W - 12) { scene_text((SCENE_W + width) / 2, y, s, WHITE); return; }
    const int all = width + 48, gone = now - since < 2000u ? 0 : (int)((now - since - 2000u) / 22u) % all;
    scene_text(6 + width - gone, y, s, WHITE);
    scene_text(6 + width - gone + all, y, s, WHITE);
}

/* A line along the bottom: glad for a while, or sick until it is better. */
#define MISSED_MS 6000u
static bool     longed;
static uint32_t missed_at, better_at, full_at;         /* full_at: cared for, but no more points today */
static void centered(int y, const char *s, uint16_t c) { scene_text((SCENE_W + (int)text_width(s, s + strlen(s))) / 2, y, s, c); }
static void draw_strip(uint32_t now) {
    uint32_t *const all[] = { &missed_at, &better_at, &grew_at, &full_at };
    for (int i = 0; i < 4; i++)
        if (*all[i] && (int32_t)(now - *all[i]) >= (int32_t)MISSED_MS) *all[i] = 0;    /* they can be 1 ms ahead */
    const char *const say = react == R_MOMENT ? moment_says(now - react_at)
                          : grew_at ? (level_age(&level) == AGE_GROWN ? (pet.english ? "All grown up! ♥" : "Lớn thật rồi! ♥") : pet.english ? "I'm bigger now! ♥" : "Lớn hơn rồi nè! ♥")
                          : better_at ? (pet.english ? "All better! ♥" : "Khỏe lại rồi! ♥")
                          : missed_at ? (pet.english ? "I missed you! ♥" : "Nhớ quá đi! ♥")
                          : life.sick ? (pet.english ? "Sick: feed and hug me" : "Ốm rồi, ăn và ôm nhé")
                          : full_at ? (pet.english ? "XP full today! ♥" : "Hôm nay đủ XP rồi! ♥") : NULL;
    if (!say) return;
    for (unsigned i = SCENE_W * (SCENE_H - BAND); i < SCENE_W * SCENE_H; i++) scene[i] = wall();
    centered(SCENE_H - BAND - 6, say, WHITE);
}

/* It died: a star, how long they were together, and how to begin again. */
static void draw_star(uint32_t now, unsigned days) {
    for (unsigned i = 0; i < SCENE_W * SCENE_H; i++) scene[i] = wall();
    static const uint8_t at[7][2] = { {22, 30}, {54, 60}, {206, 26}, {236, 60}, {84, 48}, {180, 54}, {92, 18} };
    for (uint32_t i = 0; i < 7; i++) {
        const int size = 5 + (int)(4.0f * (1.0f + sinf((float)(now % 100000u) / 500.0f + (float)i * 1.9f)));
        stamp(ART_STAR, at[i][0], at[i][1], size, size);
    }
    const int size = 50 + (int)(4.0f * sinf((float)(now % 100000u) / 700.0f));
    stamp(ART_STAR, 128, 40 + size / 2, size, size);
    centered(68, pet.english ? "Became a star" : "Đã thành ngôi sao", WHITE);
    char s[48];
    if (!days) snprintf(s, sizeof s, "Lv %d", level_now(&level));
    else snprintf(s, sizeof s, pet.english ? "Lv %d • %u day%s" : "Lv %d • %u ngày", level_now(&level), days, days == 1u ? "" : "s");
    centered(94, s, accent());
    centered(SCENE_H - BAND - 6, pet.english ? "Press Hug to restart" : "Bấm Ôm để bắt đầu lại", WHITE);
    st7789_set_window(SCENE_X, SCENE_Y, SCENE_W, SCENE_H);
    st7789_blit(scene, SCENE_W * SCENE_H);
}

static void draw_scene(uint32_t now) {
    const uint16_t w = wall(), g = ground();
    for (unsigned i = 0; i < SCENE_W * GROUND_Y; i++) scene[i] = w;
    for (unsigned i = SCENE_W * GROUND_Y; i < SCENE_W * SCENE_H; i++) scene[i] = g;
    if (screen == ON_PET) draw_window(now);
    if (!pet.asleep && talk != TALK_LISTEN) draw_clock();

    const uint32_t t = now - react_at;
    const mood_t mood = pet_mood(&pet);
    const int home = wearing() == OUTFIT_WINGS ? 97 : wearing() == OUTFIT_SUNHAT ? 112 : 128;  /* wide ones leave room for the clock */
    int face = ART_FACE_HAPPY, x = home, lift = 0;
    float breath = 0.014f * sinf((float)(now % 100000u) / (mood == MOOD_ASLEEP ? 620.0f : 330.0f));

    switch (mood) {
    case MOOD_HAPPY:  face = now % 3700u < 160u ? ART_FACE_BLINK : ART_FACE_HAPPY; break;
    case MOOD_HUNGRY: face = ART_FACE_HUNGRY; break;
    case MOOD_SULKY:  face = ART_FACE_SULKY;  break;
    case MOOD_SLEEPY: face = ART_FACE_SLEEPY; break;
    case MOOD_ASLEEP: face = ART_FACE_ASLEEP; break;
    }
    if (life.sick && !pet.asleep) { face = ART_FACE_SLEEPY; x += (int)(2.0f * sinf((float)(now % 100000u) / 60.0f)); }      /* it shivers */
    switch (react) {
    case R_EAT:   face = t / 300u % 2u ? ART_FACE_CHEW : ART_FACE_EAT; break;
    case R_HUG:   face = ART_FACE_LOVE; x += (int)(5.0f * sinf((float)t / 160.0f)); break;
    case R_PLAY:  face = ART_FACE_PLAY;
                  lift = (int)(14.0f * fabsf(sinf((float)t / 190.0f)));
                  breath = lift < 3 ? -0.05f : 0.0f; break;
    case R_NO:    face = ART_FACE_CHEW;   x += (int)(8.0f * sinf((float)t / 45.0f)); break;
    case R_TIRED: face = ART_FACE_SLEEPY; x += (int)(6.0f * sinf((float)t / 60.0f)); break;
    case R_WAKE:  face = ART_FACE_HAPPY;  breath = 0.05f * sinf((float)t / 90.0f); break;
    case R_DIZZY: face = ART_FACE_SLEEPY; x += (int)(9.0f * sinf((float)t / 190.0f)); break;
    case R_MOMENT:
        x += (int)motion.at;
        if (doing == MOMENT_DANCE) {
            face = t / 900u % 2u ? ART_FACE_PLAY : ART_FACE_HAPPY;
            x += (int)(13.0f * sinf((float)t / 230.0f));
            lift = (int)(7.0f * fabsf(sinf((float)t / 230.0f)));
        } else if (doing == MOMENT_YAWN) {
            const bool open = t % 3000u > 900u && t % 3000u < 2100u;                 /* a long one, twice */
            face = open ? ART_FACE_EAT : ART_FACE_SLEEPY;
            breath = open ? 0.04f : 0.0f;
        } else if (doing == MOMENT_GIFT) face = t < MOMENT_OPENS ? ART_FACE_HAPPY : ART_FACE_LOVE;
        else if (doing == MOMENT_FLOWER) face = t < 500u ? ART_FACE_HAPPY : ART_FACE_LOVE;
        else face = t < 900u ? ART_FACE_EAT : ART_FACE_PLAY;                         /* oh! */
        break;
    case R_NONE:
        if (pet.asleep) break;
        x += (int)motion.at;
        if (fabsf(motion.speed) > 1.6f) face = ART_FACE_PLAY;            /* wheee */
        break;
    }
    /* The radio is on: she sings along. The mouth opens when it is louder than it was on average. */
    const bool sings = music_on() && react == R_NONE && !pet.asleep && talk == TALK_OFF && screen == ON_PET;
    if (sings) {
        static float usual;
        static bool open;
        static uint32_t moved_at;
        const float loud = (float)music_loudness();
        usual += (loud - usual) * 0.06f;
        if (now - moved_at >= 110u && (loud > 3.0f && loud > usual * 0.95f) != open) { open = !open; moved_at = now; }
        if (open && now - moved_at > 520u) { open = false; moved_at = now; }        /* a breath in between */
        face = open ? ART_FACE_EAT : now % 5300u < 1500u ? ART_FACE_PLAY : ART_FACE_HAPPY;
        breath = open ? 0.02f : 0.0f;
        lift = 13;                                       /* room for the song's name */
        x += (int)(7.0f * sinf((float)(now % 100000u) / 420.0f));
    }
    const float turn = react == R_DIZZY ? 0.16f * sinf((float)t / 190.0f)
                     : (react == R_NONE || react == R_MOMENT) && !pet.asleep ? motion.at * (pet.nugget ? 1.0f / (48.0f * tall()) : 0.004f) + (sings ? 0.07f * sinf((float)(now % 100000u) / 420.0f) : react == R_MOMENT && doing == MOMENT_DANCE ? 0.09f * sinf((float)t / 230.0f) : 0.0f) : 0.0f;    /* the nugget rolls, she leans */

    if (talk == TALK_LISTEN) face = ART_FACE_HAPPY;
    if (talk == TALK_SPEAK) {
        const bool open = mouth_open(now);
        face = open ? ART_FACE_EAT : ART_FACE_HAPPY;
        breath = open ? 0.03f : 0.0f;
    }
    if (pet.nugget) face += ART_NUG_HAPPY - ART_FACE_HAPPY;
    const bool small = age_now() != AGE_GROWN;
    const bool strip = !sings && (life.sick || missed_at || better_at || grew_at || full_at || react == R_MOMENT);
    if (strip) lift += 13;                               /* room for the words */
    if (!sings && !strip) shadow(x, (int)(42.0f * (small ? tall() * 0.86f : 1.0f)) - lift);
    const int dw = (int)((float)art[face].w * (1.0f - breath)), dh = (int)((float)art[face].h * (1.0f + breath));
    const int head = 150 - (int)((float)(150 - (pet.nugget ? 52 : 34)) * tall());
    if (react == R_DIZZY) dizzy_stars(x, head, t, false);
    if (react == R_MOMENT) moment_behind(t, x, 150 - lift - (int)((float)art[face].h * tall()));
    if (small || wearing() || fabsf(turn) > 0.03f) {
        const bool quiet = talk != TALK_SPEAK && !sings && (react == R_NONE || react == R_DIZZY) && mood != MOOD_HUNGRY && mood != MOOD_SULKY;
        stamp_her(face, x, 150 - lift, 1.0f - breath, 1.0f + breath, turn, quiet);
    }
    else stamp(face, x, 150 - lift, dw, dh);
    if (react == R_DIZZY) dizzy_stars(x, head, t, true);

    if (react == R_MOMENT) moment_front(t, x, 137);
    if (react == R_EAT) stamp1(ART_BOWL, home + 96, 156);
    if (sings) floaters(ART_MUSIC, now, 4);
    if (react == R_HUG) floaters(ART_HEART, t, 6);
    if (react == R_PLAY) { floaters(ART_MUSIC, t, 4); floaters(ART_STAR, t + 700u, 5); }
    if (react == R_NONE && mood == MOOD_ASLEEP)
        for (uint32_t i = 0; i < 3; i++) {
            const uint32_t age = (now + i * 900u) % 2700u;
            const int size = 8 + (int)(age * 14u / 2700u);
            const int in = (int)(70.0f * (1.0f - tall()));      /* nearer to a small one */
            stamp(ART_Z, 192 - in + (int)(age / 60u), 62 + in - (int)(age / 50u), size, size);
        }
    if (talk == TALK_LISTEN) caption(pet.english ? "Listening..." : "Đang nghe...");
    if (screen == ON_ALARM) scene_text(SCENE_W - 6, 124, pet.english ? "Time to wake up!" : "Dậy thôi nào!", WHITE);
    else if (snooze_at || pet.asleep) draw_alarm_time(now);
    else if (react == R_PLAY && !talked) {                /* until it has been tried once */
        scene_text(SCENE_W - 6, 132, pet.english ? "Hold Play to talk" : "Giữ Chơi để nói", WHITE);
    }
    if (sings) draw_song(now); else draw_strip(now);
    if (pet.asleep) draw_clock();                    /* the Zs would cover it all night */

    st7789_set_window(SCENE_X, SCENE_Y, SCENE_W, SCENE_H);
    st7789_blit(scene, SCENE_W * SCENE_H);
}

/* Shown for a moment when the board is switched on. */
/* The opening: a starry sky, she drops in and bounces, hearts and stars burst out, then hello. */
#define OPENING_MS 4200u
#define LANDS_MS   950u
static uint32_t opening_at;
static bool opening_said;
static uint16_t sky(void) { return pet.nugget ? RGB(74, 34, 8) : RGB(58, 18, 66); }

/* Its music: a music box while the stars come out, a slide down with the fall, a bounce, then sparkles.
 * All of it is made here. Deeper and rounder for the nugget. */
#define JINGLE_MS 1750u
_Static_assert(sizeof heard / sizeof heard[0] >= JINGLE_MS * SAMPLE_RATE / 1000u, "the music fits");
static void ding(float hz, uint32_t at_ms, float loud, float long_ms) {
    const unsigned cap = sizeof heard / sizeof heard[0], from = at_ms * SAMPLE_RATE / 1000u, end = JINGLE_MS * SAMPLE_RATE / 1000u;
    if (pet.nugget) hz *= 0.6674f;
    const float turn = 6.2831853f / (float)SAMPLE_RATE, fall = expf(-1000.0f / (long_ms * (float)SAMPLE_RATE));
    float a = loud;
    for (unsigned i = from, k = 0; i < end && i < cap && a > 40.0f; i++, k++, a *= fall) {
        const float w = turn * hz * (float)k, in = k < 16u ? (float)k / 16.0f : 1.0f, out = end - i < 400u ? (float)(end - i) / 400.0f : 1.0f;
        const float bell = pet.nugget ? sinf(w) + 0.18f * sinf(4.0f * w) : sinf(w) + 0.30f * sinf(3.0f * w);
        int32_t v = heard[i] + (int32_t)(a * in * out * bell);
        heard[i] = (int16_t)(v > 32000 ? 32000 : v < -32000 ? -32000 : v);
    }
}
static void jingle(void) {
    static const uint16_t stars[6] = { 784, 988, 1175, 1319, 1568, 1976 }, sparkle[5] = { 1047, 1319, 1568, 2093, 2637 };
    if (!audio_ok || !volume_now()) return;
    i2s_audio_stop();
    memset(heard, 0, JINGLE_MS * SAMPLE_RATE / 1000u * sizeof heard[0]);
    for (uint32_t i = 0; i < 6u; i++) ding((float)stars[i], i * 80u, 5200.0f, 130.0f);
    float w = 0.0f;                                                      /* down with the fall */
    for (unsigned i = 0; i < 400u * SAMPLE_RATE / 1000u; i++) {
        const float p = (float)i / (400.0f * (float)SAMPLE_RATE / 1000.0f);
        w += 6.2831853f * (pet.nugget ? 620.0f : 930.0f) * (1.0f - 0.62f * p) / (float)SAMPLE_RATE;
        heard[i + 540u * SAMPLE_RATE / 1000u] += (int16_t)(3600.0f * sinf(3.14159f * p) * sinf(w));
    }
    ding(262.0f, LANDS_MS, 11000.0f, 70.0f);                             /* lands, and once more, softer */
    ding(330.0f, LANDS_MS + 330u, 4500.0f, 60.0f);
    for (uint32_t i = 0; i < 5u; i++) ding((float)sparkle[i], LANDS_MS + 60u + i * 75u, 5600.0f, 170.0f);
    i2s_audio_set_volume(volume_now());
    i2s_audio_start(heard, JINGLE_MS * SAMPLE_RATE / 1000u, true, false);
}

/* ---------------------------------------------------------------- growing -- */
/* It turns into light, flickers between its old and new shape, faster and faster, and bursts into the new one. */
#define EVOLVE_LIGHT 700u
#define EVOLVE_BURST 3300u
#define EVOLVE_MS    6200u
#define EVOLVE_Y     92                  /* the middle of the light */
static uint32_t evolve_at;
static int      evolve_to;
static bool     evolve_only_shown;       /* a look at it over USB; nothing really grows */

static float evolve_turns(uint32_t t) {  /* how often it has changed shape */
    if (t <= EVOLVE_LIGHT) return 0.0f;
    const float p = (float)(t - EVOLVE_LIGHT) / (float)(EVOLVE_BURST - EVOLVE_LIGHT);
    return 3.0f * p + 12.0f * p * p;
}

/* ding() with a table: this tune is long, and has to be ready before the next picture. */
#define EVOLVE_TUNE 4600u
static void evolve_bell(float hz, uint32_t at_ms, float loud, float long_ms) {
    static int16_t wave[256];
    if (!wave[64]) for (int i = 0; i < 256; i++) wave[i] = (int16_t)(32767.0f * sinf((float)i * 6.2831853f / 256.0f));
    if (pet.nugget) hz *= 0.6674f;
    const uint32_t step = (uint32_t)(hz * (4294967296.0f / (float)SAMPLE_RATE)), end = EVOLVE_TUNE * SAMPLE_RATE / 1000u;
    const float fall = expf(-16000.0f / (long_ms * (float)SAMPLE_RATE));             /* for every 16 samples */
    uint32_t at = 0;
    for (uint32_t i = at_ms * SAMPLE_RATE / 1000u, k = 0; i < end && loud > 40.0f; loud *= fall) {
        const int32_t a = (int32_t)(k ? loud : loud * 0.5f);
        for (unsigned m = 0; m < 16u && i < end; m++, i++, k++, at += step) {
            const int32_t v = heard[i] + ((wave[at >> 24] + (wave[(at * 3u) >> 24] * 77 >> 8)) * a >> 15);
            heard[i] = (int16_t)(v > 32000 ? 32000 : v < -32000 ? -32000 : v);
        }
    }
}

static void evolve_sound(void) {
    static const uint16_t steps[8] = { 392, 440, 494, 523, 587, 659, 698, 784 }, win[6] = { 1047, 1319, 1568, 2093, 1568, 2093 };
    if (!audio_ok || !volume_now()) return;
    i2s_audio_stop();
    _Static_assert(EVOLVE_TUNE * SAMPLE_RATE / 1000u <= sizeof heard / sizeof heard[0], "the tune has to fit");
    memset(heard, 0, EVOLVE_TUNE * SAMPLE_RATE / 1000u * sizeof heard[0]);
    evolve_bell(196.0f, 0, 5000.0f, 420.0f);
    int before = 0;
    for (uint32_t t = EVOLVE_LIGHT; t < EVOLVE_BURST; t += 5u) {         /* a note for every change of shape */
        const int turn = (int)evolve_turns(t);
        if (turn == before) continue;
        before = turn;
        evolve_bell((float)steps[turn / 2 > 7 ? 7 : turn / 2] * (turn % 2 ? 1.5f : 1.0f), t, 4200.0f, 90.0f);
    }
    static const uint16_t chord[3] = { 523, 659, 784 };
    for (unsigned i = 0; i < 3u; i++) evolve_bell((float)chord[i], EVOLVE_BURST, 5200.0f, 420.0f);
    for (uint32_t i = 0; i < 6u; i++) evolve_bell((float)win[i], EVOLVE_BURST + 40u + i * 95u, 4600.0f, 190.0f);
    i2s_audio_set_volume(volume_now());
    i2s_audio_start(heard, EVOLVE_TUNE * SAMPLE_RATE / 1000u, true, false);
}

static void evolve_begin(int to, bool only_shown, uint32_t now) {
    evolve_to = to;
    evolve_only_shown = only_shown;
    evolve_at = now | 1u;
    DIAG("[pet] growing\n");
    evolve_sound();
}

static void evolve_span(int y, float from, float to, uint16_t c) {
    int a = from < 0.0f ? 0 : from > SCENE_W ? SCENE_W : (int)from, b = to < 0.0f ? 0 : to > SCENE_W ? SCENE_W : (int)to;
    for (uint16_t *d = &scene[y * SCENE_W]; a < b; a++) d[a] = c;
}

/* Beams of light turning behind it, eight of them. Row by row, so there is no angle to find for every dot. */
static void evolve_rays(float turn, float wide, uint16_t on_wall, uint16_t on_ground) {
    const float pi = 3.14159265f;
    for (int i = 0; i < 8; i++) {
        float a = turn + (float)i * pi / 4.0f;
        a -= 2.0f * pi * floorf(a / (2.0f * pi));
        for (int below = 0; below < 2; below++)
            for (int again = 0; again < 2; again++) {        /* a beam can lie across the end of the circle */
                const float mid = a - (below ? 0.0f : pi) - (again ? 2.0f * pi : 0.0f);
                const float from = mid - wide < 0.004f ? 0.004f : mid - wide, to = mid + wide > pi - 0.004f ? pi - 0.004f : mid + wide;
                if (from >= to) continue;
                const float left = cosf(to) / sinf(to), right = cosf(from) / sinf(from);
                for (int k = 1; below ? EVOLVE_Y + k < SCENE_H : EVOLVE_Y - k >= 0; k++) {
                    const int y = below ? EVOLVE_Y + k : EVOLVE_Y - k;
                    const uint16_t c = y < GROUND_Y ? on_wall : on_ground;
                    if (below) evolve_span(y, 128.0f + (float)k * left, 128.0f + (float)k * right, c);
                    else       evolve_span(y, 128.0f - (float)k * right, 128.0f - (float)k * left, c);
                }
            }
    }
    memcpy(&scene[EVOLVE_Y * SCENE_W], &scene[(EVOLVE_Y + 1) * SCENE_W], SCENE_W * sizeof scene[0]);
}

/* A ring of light, seen a little from above. */
static void evolve_ring(float radius, float thick, unsigned light) {
    for (int y = 0; y < SCENE_H; y++) {
        const float dy = (float)(y - EVOLVE_Y) / 0.62f, out = radius * radius - dy * dy, in = (radius - thick) * (radius - thick) - dy * dy;
        if (out <= 0.0f) continue;
        const int b = (int)sqrtf(out), a = in > 0.0f && radius > thick ? (int)sqrtf(in) : 0;
        for (int x = a; x <= b; x++) {
            if (128 + x < SCENE_W) scene[y * SCENE_W + 128 + x] = blend(scene[y * SCENE_W + 128 + x], WHITE, light);
            if (x && 128 - x >= 0) scene[y * SCENE_W + 128 - x] = blend(scene[y * SCENE_W + 128 - x], WHITE, light);
        }
    }
}

static void evolve_box(int x, int y, int w, int h, uint16_t c, unsigned a) {
    for (int j = y; j < y + h; j++)
        for (int i = x; i < x + w; i++)
            if (i >= 0 && i < SCENE_W && j >= 0 && j < SCENE_H) scene[j * SCENE_W + i] = blend(scene[j * SCENE_W + i], c, a);
}

static void draw_evolve(uint32_t now) {
    const uint32_t t = now - evolve_at;
    const bool done = t >= EVOLVE_BURST;
    const unsigned dark = t < EVOLVE_LIGHT ? t * 12u / EVOLVE_LIGHT : done ? (t - EVOLVE_BURST >= 1200u ? 0u : 12u - (t - EVOLVE_BURST) / 100u) : 12u;
    const uint16_t night_sky = pet.nugget ? RGB(26, 12, 4) : RGB(20, 6, 34), w = blend(wall(), night_sky, dark), g = blend(ground(), night_sky, dark);
    for (unsigned i = 0; i < SCENE_W * SCENE_H; i++) scene[i] = i < SCENE_W * GROUND_Y ? w : g;

    const uint16_t beam = pet.nugget ? RGB(255, 200, 70) : RGB(255, 140, 210);
    const unsigned shine = t < 500u ? 0u : !done ? 2u + (t - 500u) * 4u / (EVOLVE_BURST - 500u) : t < EVOLVE_MS - 900u ? 6u : t >= EVOLVE_MS ? 0u : (EVOLVE_MS - t) * 6u / 900u;
    if (shine) {
        const float up = (float)t / 1000.0f;                             /* turns faster and faster, then calmly */
        const float turn = done ? 5.4f + (up - 3.3f) * 0.5f : 0.5f * up * up;
        evolve_rays(turn, done ? 0.21f : 0.06f + 0.10f * (float)t / (float)EVOLVE_BURST, blend(w, beam, shine), blend(g, beam, shine));
    }
    if (!done && t > 200u)                                               /* sparks rise from the ground */
        for (uint32_t i = 0; i < 18u; i++) {
            const uint32_t age = (t * (2u + i % 3u) / 3u + i * 137u) % 900u;
            const int x = 128 + (int)((i * 53u) % 150u) - 75, y = 150 - (int)(age * 140u / 900u);
            evolve_box(x, y, 2, 5 + (int)(i % 4u) * 3, i % 3u ? beam : WHITE, 13u - age * 12u / 900u);
        }
    if (!done && t > 300u)                                               /* light gathers into it */
        for (uint32_t i = 0; i < 14u; i++) {
            const uint32_t age = (t + i * 171u) % 800u;
            const float near = 1.0f - (float)age / 800.0f, a = (float)i * 2.4f + (float)t / 1400.0f;
            const int size = 5 + (int)(9.0f * (1.0f - near));
            stamp(ART_STAR, 128 + (int)(120.0f * near * cosf(a)), 96 + (int)(78.0f * near * sinf(a)) + size / 2, size, size);
        }
    if (done && t < EVOLVE_BURST + 1000u) {                              /* and bursts out again */
        const float p = (float)(t - EVOLVE_BURST) / 1000.0f, far = 124.0f * (1.0f - (1.0f - p) * (1.0f - p));
        const int size = (int)(30.0f * (1.0f - p));
        for (int i = 0; i < 16 && size > 2; i++) {
            const float a = (float)i * 0.3927f + p * 0.6f;
            stamp(i % 2 ? ART_STAR : ART_HEART, 128 + (int)(far * cosf(a)), 86 + (int)(far * 0.62f * sinf(a)) + size / 2, size, size);
        }
    }
    if (done && t < EVOLVE_BURST + 900u) {                              /* two rings, one after the other */
        const float p = (float)(t - EVOLVE_BURST) / 900.0f;
        evolve_ring(20.0f + 190.0f * p, 14.0f * (1.0f - p) + 2.0f, (unsigned)(13.0f * (1.0f - p)) + 1u);
        if (p > 0.2f) evolve_ring(10.0f + 170.0f * (p - 0.2f), 8.0f * (1.0f - p) + 1.0f, (unsigned)(10.0f * (1.0f - p)) + 1u);
    }
    const bool bigger = done || ((int)evolve_turns(t) & 1);
    age_shown = bigger ? evolve_to : evolve_to - 1;
    white = done ? (t - EVOLVE_BURST >= 600u ? 0u : 15u - (t - EVOLVE_BURST) / 40u) : t < EVOLVE_LIGHT ? t * 15u / EVOLVE_LIGHT : 15u;
    const int happy = done ? ART_FACE_PLAY : ART_FACE_HAPPY;
    const int x = 128 + (t > 200u && !done ? (int)(2.0f * sinf((float)t / 18.0f)) : 0);
    const float hop = done && t < EVOLVE_BURST + 900u ? fabsf(sinf((float)(t - EVOLVE_BURST) / 143.0f)) * (1.0f - (float)(t - EVOLVE_BURST) / 900.0f) : 0.0f;
    if (white && !done) {                                                /* its light on the ground */
        for (int k = 0; k < 7; k++) evolve_box(128 - 50 + k * 4, 144 + k, 100 - k * 8, 13 - 2 * k, beam, 2u + white / 8u);
    } else shadow(x, (int)(38.0f * tall()));
    stamp_her(pet.nugget ? happy + ART_NUG_HAPPY - ART_FACE_HAPPY : happy, x, 150 - (int)(16.0f * hop), 1.0f, 1.0f, 0.0f, !done && !white);
    age_shown = -1;
    white = 0;
    if (done && t > EVOLVE_BURST + 250u) {                               /* confetti, turning as it falls */
        static const uint16_t paper[6] = { RGB(255, 110, 160), RGB(255, 210, 80), RGB(120, 220, 255), RGB(150, 235, 140), RGB(200, 150, 255), RGB(255, 255, 255) };
        const uint32_t fall = t - EVOLVE_BURST - 250u;
        for (uint32_t i = 0; i < 34u; i++) {
            const int y = (int)(fall * (46u + i * 7u % 40u) / 1000u) - (int)(i * 29u % 90u) + 8;
            if (y < 0) continue;
            const float sway = sinf((float)fall / (170.0f + (float)(i * 13u % 90u)) + (float)i);
            const int wide = 1 + (int)(5.0f * fabsf(sinf((float)fall / 120.0f + (float)i * 1.3f)));
            evolve_box((int)(i * 71u % 250u) + (int)(9.0f * sway), y, wide, 4, paper[i % 6u], t > EVOLVE_MS - 600u ? (EVOLVE_MS - (t < EVOLVE_MS ? t : EVOLVE_MS)) * 15u / 600u : 15u);
        }
    }
    if (done && t < EVOLVE_BURST + 420u) {                               /* a flash over everything */
        const unsigned flash = 14u - (t - EVOLVE_BURST) / 30u;
        for (unsigned i = 0; i < SCENE_W * SCENE_H; i++) scene[i] = blend(scene[i], WHITE, flash);
    }
    if (t < EVOLVE_LIGHT + 900u) caption(pet.english ? "Huh?! What's this?" : "Ơ, gì thế này?!");
    st7789_set_window(SCENE_X, SCENE_Y, SCENE_W, SCENE_H);
    st7789_blit(scene, SCENE_W * SCENE_H);
}

/* ---------------------------------------------------------- a new level -- */
/* A star drops in with the new number and it jumps for joy. When the level brings something to wear,
 * a present falls down, shakes, and bursts open. */
#define UP_MS      2900u
#define UP_FALLS   2100u
#define UP_SHAKES  2600u
#define UP_OPENS   3700u
#define UP_GIFT_MS 7200u
static uint32_t up_at;
static int      up_level, up_gift;       /* up_gift: an outfit_t */
static bool     up_only_shown, up_opened;

static void up_begin(int to, int gift, bool only_shown, uint32_t now) {
    up_level = to;
    up_gift = gift;
    up_only_shown = only_shown;
    up_opened = false;
    up_at = now | 1u;
    play(snd_level, sizeof snd_level / sizeof snd_level[0]);
}

static void draw_up(uint32_t now) {
    const uint32_t t = now - up_at, end = up_gift ? UP_GIFT_MS : UP_MS;
    const bool open = up_gift && t >= UP_OPENS;
    const uint32_t since = open ? t - UP_OPENS : t;                      /* from the last burst */
    const uint16_t gold = RGB(255, 200, 80), beam = open ? (pet.nugget ? gold : RGB(255, 140, 210)) : gold;
    const uint16_t w = wall(), g = ground();
    for (unsigned i = 0; i < SCENE_W * SCENE_H; i++) scene[i] = i < SCENE_W * GROUND_Y ? w : g;
    const uint32_t left = t < end ? end - t : 0u;
    const unsigned shine = left < 600u ? left * 4u / 600u : since < 300u ? 1u + since / 100u : 4u;
    if (shine) evolve_rays((float)t / 1500.0f, 0.17f, blend(w, beam, shine), blend(g, beam, shine));
    if (since < 700u) {
        const float p = (float)since / 700.0f;
        evolve_ring(16.0f + 190.0f * p, 12.0f * (1.0f - p) + 2.0f, (unsigned)(11.0f * (1.0f - p)) + 1u);
    }
    for (uint32_t i = 0; i < 12u; i++) {                                 /* little lights going up */
        const uint32_t age = (t + i * 173u) % 1300u;
        const int size = 4 + (int)(i % 3u) * 4;
        stamp(open && i % 2u ? ART_HEART : ART_STAR, (int)((i * 67u + 20u) % 240u) + 8, 140 - (int)(age * 150u / 1300u), size, size);
    }

    const float hop = since < 1000u ? fabsf(sinf((float)since / 159.0f)) * (1.0f - (float)since / 1100.0f) : 0.0f;
    const bool waits = up_gift && t >= UP_FALLS && !open;                /* it looks at the present */
    const int x = open ? 128 + (int)(6.0f * sinf((float)since / 210.0f)) : 164, lift = 14 + (int)(18.0f * hop);
    int face = waits ? ART_FACE_HAPPY : open && since > 2000u ? ART_FACE_LOVE : ART_FACE_PLAY;
    if (pet.nugget) face += ART_NUG_HAPPY - ART_FACE_HAPPY;
    if (up_gift) try_on = open ? up_gift : up_only_shown ? OUTFIT_NONE : life.wear;
    white = open && since < 480u ? 15u - since / 32u : 0u;
    stamp_her(face, x, 150 - lift, 1.0f - 0.04f * hop, 1.0f + 0.04f * hop, 0.0f, waits);
    white = 0;
    try_on = -1;

    if (!open && (!up_gift || t < UP_FALLS + 200u)) {                    /* the star with the number */
        const float p = t < 260u ? (float)t / 260.0f : 1.0f, wobble = t < 900u ? sinf((float)t / 60.0f) * (900.0f - (float)t) / 900.0f : 0.0f;
        const float away = up_gift && t > UP_FALLS ? 1.0f - (float)(t - UP_FALLS) / 200.0f : left < 200u ? (float)left / 200.0f : 1.0f;
        const int wide = (int)((92.0f + 14.0f * wobble) * p * away), high = (int)((92.0f - 14.0f * wobble) * p * away);
        stamp(ART_BADGE, 54, 74 + high / 2, wide, high);
        char n[8];
        snprintf(n, sizeof n, "%d", up_level);
        if (p * away > 0.9f) scene_text(54 + (int)text_width(n, n + strlen(n)) / 2, 60, n, RGB(120, 50, 20));
    }
    if (waits) {
        const float f = t < UP_SHAKES ? (float)(t - UP_FALLS) / (float)(UP_SHAKES - UP_FALLS) : 1.0f, shake = t > UP_SHAKES ? (float)(t - UP_SHAKES) / (float)(UP_OPENS - UP_SHAKES) : 0.0f;
        const int sway = (int)(7.0f * shake * sinf((float)t / 22.0f)), grow_by = (int)(14.0f * shake * fabsf(sinf((float)t / 90.0f)));
        if (f >= 1.0f) shadow(62, 30);
        stamp(ART_GIFT, 62 + sway, (int)(-10.0f + 146.0f * f * f), 58 + grow_by, 60 - grow_by / 2);
    }
    if (open && since < 900u) {                                          /* what flies out of it */
        const float p = (float)since / 900.0f, far = 130.0f * (1.0f - (1.0f - p) * (1.0f - p));
        const int size = (int)(26.0f * (1.0f - p));
        for (int i = 0; i < 14 && size > 2; i++) {
            const float a = (float)i * 0.4488f + p * 0.5f;
            stamp(i % 2 ? ART_STAR : ART_HEART, 128 + (int)(far * cosf(a)), 84 + (int)(far * 0.62f * sinf(a)) + size / 2, size, size);
        }
    }
    if (open && since < 330u) {
        const unsigned flash = 12u - since / 30u;
        for (unsigned i = 0; i < SCENE_W * SCENE_H; i++) scene[i] = blend(scene[i], WHITE, flash);
    }
    for (unsigned i = SCENE_W * (SCENE_H - BAND); i < SCENE_W * SCENE_H; i++) scene[i] = w;
    char words[56];
    if (open) snprintf(words, sizeof words, pet.english ? "New: %s! ♥" : "Mới: %s! ♥", wardrobe[up_gift].name[pet.english]);
    else if (waits) snprintf(words, sizeof words, "%s", pet.english ? "A present?!" : "Ơ, có quà?!");
    else snprintf(words, sizeof words, pet.english ? "Level %d! ♥" : "Lên cấp %d! ♥", up_level);
    centered(SCENE_H - BAND - 6, words, WHITE);
    st7789_set_window(SCENE_X, SCENE_Y, SCENE_W, SCENE_H);
    st7789_blit(scene, SCENE_W * SCENE_H);
}

static void draw_welcome(void) {         /* the empty sky; draw_opening does the rest */
    st7789_clear(sky());
    opening_at = to_ms_since_boot(get_absolute_time());
    opening_said = false;
}

static const char *hello_text(void) {
    const int h = clock_ok ? today.hour : -1;
    if (h < 0) return pet.english ? "Hello," : "Chào em,";
    if (h >= 4 && h < 11) return pet.english ? "Good morning," : "Chào buổi sáng,";
    if (h >= 11 && h < 18) return pet.english ? "Good afternoon," : "Chào buổi chiều,";
    return pet.english ? "Good evening," : "Chào buổi tối,";
}

static void draw_opening(uint32_t now) {
    static const uint8_t star[18][2] = { {14, 20}, {40, 62}, {30, 118}, {62, 12}, {76, 90}, {58, 138}, {98, 30}, {118, 8}, {150, 22},
        {172, 56}, {188, 10}, {206, 84}, {222, 34}, {240, 66}, {236, 124}, {200, 140}, {246, 14}, {10, 86} };
    const uint32_t t = now - opening_at;
    const uint16_t bg = sky();
    for (unsigned i = 0; i < SCENE_W * SCENE_H; i++) scene[i] = bg;
    for (unsigned i = 0; i < 18; i++) {                                  /* they come one by one and twinkle */
        if (t < i * 45u) break;
        const int glow = 9 + (int)(6.0f * sinf((float)t / 240.0f + (float)i * 1.7f));
        const int x = star[i][0], y = star[i][1];
        for (int d = -2; d <= 2; d++) {
            const unsigned a = (unsigned)(d ? glow / (d < 0 ? -d : d) : 14);
            uint16_t *p = &scene[y * SCENE_W + x + d], *q = &scene[(y + d) * SCENE_W + x];
            *p = blend(*p, RGB(255, 240, 200), a);
            if (d) *q = blend(*q, RGB(255, 240, 200), a);
        }
    }
    if (t >= LANDS_MS && t < LANDS_MS + 900u) {                          /* the burst, behind her */
        const float p = (float)(t - LANDS_MS) / 900.0f, far = 118.0f * (1.0f - (1.0f - p) * (1.0f - p));
        const int size = (int)(26.0f * (p < 0.2f ? p * 5.0f : 1.0f - (p - 0.2f) * 1.1f));
        for (int i = 0; i < 12 && size > 2; i++) {
            const float a = (float)i * 0.5236f + p * 0.5f;
            stamp(i % 2 ? ART_STAR : ART_HEART, 128 + (int)(far * cosf(a)), 82 + (int)(far * 0.56f * sinf(a)) + size / 2, size, size);
        }
    }
    if (t >= LANDS_MS - 480u) {
        float lift = 0.0f, squash = 0.0f;
        int face = pet.nugget ? ART_NUG_PLAY : ART_FACE_PLAY;
        if (t < LANDS_MS) {
            const float p = (float)(LANDS_MS - t) / 480.0f;              /* falling: 1 at the top */
            lift = 190.0f * (1.0f - (1.0f - p) * (1.0f - p));
            squash = -0.05f;
        } else {
            const float s = (float)(t - LANDS_MS), left = s < 900.0f ? 1.0f - s / 900.0f : 0.0f;
            lift = 26.0f * left * left * fabsf(sinf(s / 105.0f));
            squash = left * (lift < 3.0f ? 0.13f : -0.03f) + 0.014f * sinf(s / 330.0f);
            if (t > LANDS_MS + 1000u) face = t % 1500u < 160u ? (pet.nugget ? ART_NUG_BLINK : ART_FACE_BLINK) : t > 3100u ? (pet.nugget ? ART_NUG_LOVE : ART_FACE_LOVE) : pet.nugget ? ART_NUG_HAPPY : ART_FACE_HAPPY;
        }
        if (t >= LANDS_MS) shadow(128, (int)(42.0f * tall()) - (int)lift);
        if (age_now() != AGE_GROWN || wearing()) stamp_her(face, 128, 150 - (int)lift, 1.0f + squash, 1.0f - squash, 0.0f, face == (pet.nugget ? ART_NUG_HAPPY : ART_FACE_HAPPY) || face == (pet.nugget ? ART_NUG_BLINK : ART_FACE_BLINK));
        else stamp(face, 128, 150 - (int)lift, (int)((float)art[face].w * (1.0f + squash)), (int)((float)art[face].h * (1.0f - squash)));
        if (t > 2300u) floaters(ART_HEART, t - 2300u, 5);
    }
    st7789_set_window(32, 0, SCENE_W, SCENE_H);
    st7789_blit(scene, SCENE_W * SCENE_H);

    static unsigned shown;                                               /* the words, each drawn once */
    if (t < 1500u) shown = 0;
    if (shown == 0 && t >= 1500u) {
        const char *const h = hello_text(), *const end = h + strlen(h);
        put_text(((int)ST7789_W - (int)text_width(h, end)) / 2, 164, h, end, WHITE, bg);
        shown = 1;
    }
    if (shown == 1 && t >= 1900u) {
        const int name = pet.english ? ART_E_HELLO_NAME : ART_L_HELLO_NAME;
        put(name, (ST7789_W - art[name].w) / 2u, 194, pet.nugget ? RGB(255, 196, 60) : RGB(255, 130, 180), bg);
        shown = 2;
    }
    if (shown >= 2 && shown < 6 && t >= 2300u + (shown - 2u) * 180u) {   /* two hearts on each side */
        static const uint16_t at[4] = { 14, 282, 46, 250 };
        put(ART_HEART, at[shown - 2u], 200, 0, bg);
        shown++;
    }
}

/* The lights fill up from one end while it opens, then beat once. */
static void opening_leds(uint32_t now) {
    const uint32_t t = now - opening_at;
    for (unsigned i = 0; i < FWOG_LED_COUNT; i++) {
        const int lit = (int)(t / 4u) - (int)(i * 1000u / 4u * 3u / FWOG_LED_COUNT / 1u);
        unsigned level = lit < 0 ? 0u : lit > 200 ? 200u : (unsigned)lit;
        if (t > 3000u) level = 200u - (t - 3000u > 1200u ? 1200u : t - 3000u) / 8u;
        ws2812_set_color(i, (uint8_t)(60u * level / 200u), (uint8_t)((pet.nugget ? 32u : 0u) * level / 200u), (uint8_t)((pet.nugget ? 0u : 20u) * level / 200u));
    }
    ws2812_process();
}

/* ---- the still parts ---- */
static void draw_buttons(int gray, int yellow, int green, int blue, int red) {
    static const uint16_t color[5] = { RGB(104, 104, 116), RGB(240, 186, 30), RGB(36, 150, 76),
                                       RGB(48, 100, 220), RGB(206, 48, 62) };
    const int label[5] = { gray, yellow, green, blue, red };
    st7789_fill_rect(0, 204, ST7789_W, 36, wall());
    for (unsigned i = 0; i < 5; i++) {
        st7789_fill_rect((uint16_t)(i * 64u + 1u), 209, 62, 30, color[i]);
        if (label[i] >= 0) put(label[i], i * 64u + 2u, 212, i == 1u ? INK : WHITE, color[i]);
    }
}

static void draw_hearts(void) {
    static uint16_t px[22 * 22];
    const art_t *on = &art[ART_HEART], *off = &art[ART_HEART_EMPTY];
    for (unsigned h = 0; h < PET_HEARTS; h++) {
        int part = (int)pet.love - (int)h * PET_LOVE_PER_HEART;
        part = part < 0 ? 0 : part > PET_LOVE_PER_HEART ? PET_LOVE_PER_HEART : part;
        const unsigned filled = on->h * (unsigned)part / PET_LOVE_PER_HEART;    /* from the bottom */
        for (unsigned k = 0; k < on->w * on->h; k++) {
            const art_t *p = k / on->w >= on->h - filled ? on : off;
            uint16_t c = 0;
            const unsigned a = art_at(p, k % on->w, k / on->w, &c);
            px[k] = blend(wall(), c, a);
        }
        st7789_set_window((uint16_t)(176u + h * 28u), 11, on->w, on->h);
        st7789_blit(px, on->w * on->h);
    }
}

static void draw_meter(unsigned y, unsigned value) {
    const uint16_t c = value < 30u ? RGB(255, 80, 70) : value < 60u ? RGB(255, 180, 50) : RGB(90, 210, 110);
    const uint16_t w = (uint16_t)(value * 48u / 100u);
    st7789_fill_rect(8, (uint16_t)y, w, 7, c);
    st7789_fill_rect((uint16_t)(8u + w), (uint16_t)y, (uint16_t)(48u - w), 7, dim());
}

static void draw_meters(void) {
    draw_meter(70, pet.full);
    draw_meter(108, pet.fun);
    draw_meter(146, pet.rest);
}

/* ---- battery ---- */
static uint32_t press_at;                /* the last button */
static bool charger_ok, charging;
static int battery = -1;                 /* percent, or -1 while unknown */
static int cell_mv;
static bool in_game;
static bool battery_dead;                /* the gift has to switch itself off */
static bool battery_low, battery_told;   /* time to ask for the charger, and done so */

static void read_battery(void) {
    static battery_t b = { .percent = -1 };
    const bool radio = music_on();
    bq25896_telemetry_t t = {0};
    if (!charger_ok) charger_ok = bq25896_start_charging();
    const bool ok = charger_ok && bq25896_read_all(&t);
    battery_look(&b, ok, t.vbat_mv > BATTERY_BLANK && radio ? t.vbat_mv + battery_lift : t.vbat_mv, t.ichg_ma, t.chg_stat == BQ25896_CHG_PRE_CHARGE || t.chg_stat == BQ25896_CHG_FAST_CHARGE,
                 t.chg_stat == BQ25896_CHG_DONE);
    battery = b.percent;
    charging = b.charging;
    cell_mv = b.mv;
    const bool plugged = t.vbus_attached || charging || t.chg_stat == BQ25896_CHG_DONE;
    if (battery_empty(&b, ok, t.vbat_mv, plugged)) battery_dead = true;
    if (!ok || t.vbat_mv <= BATTERY_BLANK) return;
    if (plugged) battery_low = battery_told = battery_dead = false;
    else if (cell_mv < 3300) battery_low = true;
    const uint32_t now = to_ms_since_boot(get_absolute_time());
    learn_look(t.vbat_mv, (radio ? LOAD_MUSIC : 0u) | (in_game || now - press_at < 120000u ? LOAD_BRIGHT : 0u) | (in_game ? LOAD_GAME : 0u),
               plugged, t.chg_stat == BQ25896_CHG_DONE, !in_game && talk == TALK_OFF && (!audio_ok || i2s_audio_is_idle()), now);
}

static void draw_battery(unsigned x, unsigned y, uint16_t bg) {
    st7789_fill_rect((uint16_t)x, (uint16_t)y, 62, 16, bg);
    const uint16_t w = battery < 0 ? 0 : (uint16_t)((battery * 14 + 99) / 100);
    st7789_fill_rect((uint16_t)x, (uint16_t)(y + 3u), 18, 10, WHITE);
    st7789_fill_rect((uint16_t)(x + 18u), (uint16_t)(y + 6u), 2, 4, WHITE);
    st7789_fill_rect((uint16_t)(x + 1u), (uint16_t)(y + 4u), 16, 8, bg);
    if (w) st7789_fill_rect((uint16_t)(x + 2u), (uint16_t)(y + 5u), w, 6,
                     charging ? RGB(90, 210, 110) : battery <= 15 ? RGB(255, 70, 60) : accent());
    if (battery < 0) return;             /* the sign stays, without a number */
    char digits[8];
    snprintf(digits, sizeof digits, "%d", battery);
    unsigned at = x + 22u;
    if (charging) { put(ART_BOLT, at - 1u, y + 1u, 0, bg); at += 8u; }
    for (const char *c = digits; *c; c++, at += 8u) put(ART_D0 + (*c - '0'), at, y, WHITE, bg);
    if (at + 13u <= x + 62u) put(ART_PERCENT, at, y, WHITE, bg);
}

static void draw_pet_battery(void)      { draw_battery(2, 180, ground()); }
static void draw_settings_battery(void) { draw_battery(254, 6, wall()); }

static void draw_pet_screen(void) {
    st7789_clear(wall());
    st7789_fill_rect(0, SCENE_Y + GROUND_Y, SCENE_X, SCENE_H - GROUND_Y, ground());
    put(!pet.nugget ? (pet.english ? ART_TITLE_EN : ART_TITLE) : pet.english ? ART_TITLE_GOLD_EN : ART_TITLE_GOLD, 6, 4, accent(), wall());
    put(ART_L_FULL, 10, 50, WHITE, wall());
    put(ART_L_FUN, 10, 88, WHITE, wall());
    put(ART_L_REST, 10, 126, WHITE, wall());
    draw_hearts();
    draw_meters();
    draw_pet_battery();
    if (life.dead) { draw_buttons(-1, -1, ART_L_HUG, -1, ART_L_MENU); return; }
    draw_buttons(pet.asleep ? ART_L_WAKE : ART_L_SLEEP, ART_L_FEED, ART_L_HUG, ART_L_PLAY, ART_L_MENU);
}

/* ---------------------------------------------------------------- radio -- */
static uint8_t  tune_id, tune_what;      /* a press on its way to the main processor */
static uint32_t tune_sent, tune_from;    /* tune_from 0: nothing is */
static bool     radio_new;

static void radio_press(uint8_t what, uint32_t now) {
    if (tune_from) return;               /* one at a time */
    if (!++tune_id) tune_id = 1;
    tune_what = what;
    tune_from = now | 1u;
    tune_sent = now - 100u;
}

static uint32_t song_at;
static void radio_poll(uint32_t now) {
    if (radio_does != 99 && now - song_at > 10000u) {       /* the Wi-Fi module is gone */
        radio_does = 99;
        station[0] = song[0] = 0;
        songs_inside = false;
        radio_new = true;
    }
    if (!tune_from) return;
    if ((int32_t)(now - tune_from) > 2000) { tune_from = 0; return; }
    if (now - tune_sent < 80u || !(uart_get_hw(FWOG_LINK_UART)->fr & UART_UARTFR_TXFE_BITS)) return;
    tune_sent = now;
    const uint8_t out[3] = { MSG_TUNE, tune_id, tune_what };
    fwog_link_uart_send_frame(out, sizeof out);
}

static void on_song(const uint8_t *m, size_t length) {
    if (m[4] > NAME_TEXT || length < 5u + (size_t)m[4] || length > 5u + (size_t)m[4] + SONG_TEXT) return;
    if (tune_from && m[1] == tune_id) tune_from = 0;
    song_at = to_ms_since_boot(get_absolute_time());
    static uint8_t last[5u + NAME_TEXT + SONG_TEXT];
    static size_t last_size;
    if (length == last_size && !memcmp(last + 2, m + 2, length - 2u)) return;
    memcpy(last, m, length);
    last_size = length;
    radio_does = (int8_t)m[2];
    songs_inside = m[3] == SONGS_STATION;
    memcpy(station, m + 5, m[4]);
    station[m[4]] = 0;
    memcpy(song, m + 5 + m[4], length - 5u - m[4]);
    song[length - 5u - m[4]] = 0;
    radio_new = true;
}

/* As much of s as fits, in the middle, on one or two lines. */
static void radio_text(int y, const char *s, uint16_t fg, int lines) {
    st7789_fill_rect(0, (uint16_t)y, ST7789_W, (uint16_t)(24 * lines + 8), wall());
    const char *end = s + strlen(s);
    for (int i = 0; i < lines && s < end; i++, y += 24) {
        const char *fit = s, *space = 0;
        for (const char *p = s; p < end;) {
            const char *q = p;
            const unsigned c = next_code(&q, end);
            if (text_width(s, q) > ST7789_W - 24) break;
            if (c == ' ') space = p;
            p = fit = q;
        }
        if (fit < end && space && i + 1 < lines) fit = space;
        put_text((ST7789_W - (int)text_width(s, fit)) / 2, y, s, fit, fg, wall());
        for (s = fit; s < end && *s == ' ';) s++;
    }
}

static void draw_radio(void) {
    const bool en = pet.english;
    radio_text(58, station_name()[0] ? station_name() : en ? "One moment..." : "Chờ chút nhé...", WHITE, 1);
    const char *say = "";
    switch (radio_does) {
    case RADIO_JOINING:    say = en ? "Joining Wi-Fi..." : "Đang vào Wi-Fi..."; break;
    case RADIO_CALLING:    say = en ? "Calling the station..." : "Đang gọi đài..."; break;
    case RADIO_PLAYING:    say = song[0] ? song : en ? "Playing" : "Đang phát"; break;
    case RADIO_NO_WIFI:    say = en ? "Could not join the Wi-Fi" : "Không vào được Wi-Fi"; break;
    case RADIO_NO_STATION: say = en ? "The station does not answer" : "Đài không trả lời"; break;
    case RADIO_NO_HOME:    say = en ? "Choose a Wi-Fi on the phone page first" : "Chọn Wi-Fi trên trang điện thoại trước nhé"; break;
    case RADIO_OFF:        if (songs_inside) say = song; break;
    default: break;
    }
    radio_text(108, say, accent(), 2);
    draw_buttons(ART_L_RANDOM, ART_L_PREV, radio_does > 0 && radio_does != 99 ? ART_L_STOP : ART_L_LISTEN, ART_L_NEXT, ART_L_BACK);
}

static void draw_radio_screen(void) {
    st7789_clear(wall());
    put(ART_L_RADIO_TITLE, 10, 6, accent(), wall());
    draw_radio();
}

/* ---------------------------------------------------------------- stats -- */
static uint8_t  main_stats[STATS_SIZE];
static uint32_t main_stats_at;           /* 0: never */
static int      stats_page;

static uint16_t stats_colour(int c) {
    switch (c) {
    case STATS_BACK:   return wall();
    case STATS_ACCENT: return accent();
    case STATS_DIM:    return dim();
    case STATS_GREEN:  return RGB(90, 210, 110);
    case STATS_YELLOW: return RGB(255, 180, 50);
    case STATS_RED:    return RGB(255, 80, 70);
    default:           return WHITE;
    }
}
static void stats_text(int x, int y, const char *s, int c) { put_text(x, y, s, s + strlen(s), stats_colour(c), wall()); }
static void stats_box(int x, int y, int w, int h, int c) {
    if (w > 0) st7789_fill_rect((uint16_t)x, (uint16_t)y, (uint16_t)w, (uint16_t)h, stats_colour(c));
}
static int stats_width(const char *s) { return (int)text_width(s, s + strlen(s)); }

static int chip_degrees(void) {          /* the processor's own sensor, good to a few degrees */
    static bool ready;
    if (!ready) { adc_init(); adc_set_temp_sensor_enabled(true); adc_select_input(4); ready = true; sleep_ms(1); }
    uint32_t sum = 0;
    for (int i = 0; i < 16; i++) sum += adc_read();
    return (int)(27.0f - ((float)sum / 16.0f * 3.3f / 4096.0f - 0.706f) / 0.001721f + 0.5f);
}

static void draw_stats(bool everything) {
    extern char __flash_binary_end, __bss_end__;
    static const stats_pen_t pen = { stats_text, stats_box, stats_width };
    const uint32_t now = to_ms_since_boot(get_absolute_time());
    const uint32_t program = (uint32_t)&__flash_binary_end - XIP_BASE;
    const stats_t s = {
        .english = pet.english, .battery = battery, .cell_mv = cell_mv, .charging = charging,
        .degrees = chip_degrees(), .uptime_s = now / 1000u,
        .flash_kb = program / 1024u + (uint32_t)rec_count() * 960u + (game_ready() ? 2048u : 0u),       /* whole places */
        .ram_kb = ((uint32_t)&__bss_end__ - SRAM_BASE + mallinfo().uordblks + 2u * 4096u) / 1024u,        /* and the stacks' banks */
        .recordings = rec_count(), .recording_slots = REC_SLOTS, .game = game_ready(),
        .sound_on = music_on() || !i2s_audio_is_idle(),
        .learn_step = (int)learn_step(), .learn_so_far = learn_so_far(), .learn_minutes = learn_minutes(),
        .main = main_stats_at && (int32_t)(now - main_stats_at) < 5000 ? main_stats : NULL };
    if (everything) {
        st7789_clear(wall());
        draw_buttons(-1, ART_L_PREV, -1, ART_L_NEXT, ART_L_BACK);
    }
    stats_draw(&s, &pen, stats_page, everything);
}

/* ------------------------------------------------------------- settings -- */
/* Four groups of at most four rows. Yellow and blue move, also into the next group; green opens or changes;
 * gray goes to the next group, and is "less" on the volume. That is why no group starts with the volume. */
enum { ROW_WHO, ROW_WEAR,
#if PHOTOS
       ROW_PHOTO,
#endif
       ROW_KNOWN,
       ROW_RADIO, ROW_VOLUME, ROW_VOICE,
       ROW_ALARM, ROW_STEPS, ROW_GAME, ROW_LIGHTS,
       ROW_LANGUAGE, ROW_STATS, ROW_OFF, ROWS };
enum { GROUPS = 4 };
static const uint8_t group_from[GROUPS + 1] = { ROW_WHO, ROW_RADIO, ROW_ALARM, ROW_LANGUAGE, ROWS };
#define ROWS_SEEN 4
#define ROW_Y(k)  (36 + (k) * 36)
#define ROW_X     6
#define ROW_WIDE  308
#define ROW_HIGH  34
static int row_at;                       /* the chosen one */
static int group_of(int row) { int g = 0; while (row >= group_from[g + 1]) g++; return g; }

/* A box with round corners. What is outside them stays as it is. */
static void round_box(int x, int y, int w, int h, uint16_t c) {
    static const uint8_t in[7] = { 7, 5, 3, 2, 1, 1, 0 };
    for (int k = 0; k < 7; k++) {
        st7789_fill_rect((uint16_t)(x + in[k]), (uint16_t)(y + k), (uint16_t)(w - 2 * in[k]), 1, c);
        st7789_fill_rect((uint16_t)(x + in[k]), (uint16_t)(y + h - 1 - k), (uint16_t)(w - 2 * in[k]), 1, c);
    }
    st7789_fill_rect((uint16_t)x, (uint16_t)(y + 7), (uint16_t)w, (uint16_t)(h - 14), c);
}
static uint16_t card(void) { return blend(wall(), WHITE, 1); }

static uint16_t row_value(int row, char *v, size_t size) {
    static const char *const light[2][5] = { { "Tâm trạng", "Xanh", "Vàng", "Đỏ", "Tắt" }, { "Her mood", "Green", "Yellow", "Red", "Off" } };
    static const uint16_t colour[5] = { WHITE, RGB(90, 220, 110), RGB(255, 210, 60), RGB(255, 90, 90), RGB(170, 150, 170) };
    const bool en = pet.english;
    const char *t = "";
    switch (row) {
    case ROW_VOLUME:
        if (pet.muted || !pet.volume) t = en ? "Off" : "Tắt";
        else { snprintf(v, size, "%u / 10", pet.volume); return WHITE; }
        break;
    case ROW_RADIO: t = radio_does > 0 && radio_does != 99 ? (en ? "On" : "Đang bật") : ""; break;
    case ROW_ALARM:
        if (alarm_set.on) { snprintf(v, size, "%02u:%02u", alarm_set.hour, alarm_set.min); return WHITE; }
        t = en ? "Off" : "Tắt";
        break;
    case ROW_STEPS:    snprintf(v, size, "%u", steps.today); return WHITE;
    case ROW_GAME:     t = game_ready() ? "" : en ? "None yet" : "Chưa có"; break;
    case ROW_VOICE:    snprintf(v, size, "%d / %d", rec_count(), REC_SLOTS); return WHITE;
    case ROW_LIGHTS:
        snprintf(v, size, "%s", en && pet.nugget && !pet.light ? "Its mood" : light[en][pet.light]);
        return colour[pet.light];
    case ROW_WHO:      t = !pet.nugget ? (en ? "Princess" : "Công chúa") : en ? "Gold nugget" : "Cục vàng"; break;
    case ROW_WEAR:
        if (level_now(&level) < outfit_level(OUTFIT_SANTA)) t = en ? "From Lv 2" : "Từ Lv 2";
        else { snprintf(v, size, "%s", wardrobe[wearing()].name[en]); return WHITE; }
        break;
#if PHOTOS
    case ROW_PHOTO:    snprintf(v, size, "%d", PHOTOS); return WHITE;
#endif
    case ROW_KNOWN:    t = lessons == WHO_LESSONS ? (en ? "Set" : "Đã nhớ") : en ? "None" : "Chưa có"; break;
    case ROW_LANGUAGE: t = en ? "English" : "Tiếng Việt"; break;
    case ROW_STATS:    break;
    case ROW_OFF:      t = en ? "Hold red 6 s" : "Giữ đỏ 6 giây"; break;
    }
    snprintf(v, size, "%s", t);
    return WHITE;
}

static bool row_opens(int row) {         /* to a screen of its own */
    return row == ROW_WEAR || row == ROW_KNOWN || row == ROW_RADIO || row == ROW_VOICE || row == ROW_ALARM || row == ROW_STEPS || row == ROW_STATS || (row == ROW_GAME && game_ready())
#if PHOTOS
        || row == ROW_PHOTO
#endif
        ;
}

static void draw_row(int row) {
    static const struct { const char *name[2]; int icon; } what[ROWS] = {
        [ROW_WHO]      = { { "Nhân vật", "Character" }, ART_I_WHO },
        [ROW_WEAR]     = { { "Đồ mặc", "Outfit" }, ART_I_WEAR },
#if PHOTOS
        [ROW_PHOTO]    = { { "Ảnh của em", "Your photos" }, ART_I_PHOTO },
#endif
        [ROW_KNOWN]    = { { "Câu bí mật", "Secret phrase" }, ART_I_KNOWN },
        [ROW_RADIO]    = { { "Nghe đài", "Radio" }, ART_I_RADIO },
        [ROW_VOLUME]   = { { "Âm lượng", "Volume" }, ART_I_VOLUME },
        [ROW_VOICE]    = { { "Ghi âm", "Voice recorder" }, ART_I_VOICE },
        [ROW_ALARM]    = { { "Báo thức", "Alarm" }, ART_I_ALARM },
        [ROW_STEPS]    = { { "Bước chân", "Steps" }, ART_I_STEPS },
        [ROW_GAME]     = { { "Trò chơi", "Game" }, ART_I_GAME },
        [ROW_LIGHTS]   = { { "Màu đèn", "Lights" }, ART_I_LIGHTS },
        [ROW_LANGUAGE] = { { "Ngôn ngữ", "Language" }, ART_I_LANGUAGE },
        [ROW_STATS]    = { { "Thông số máy", "Device stats" }, ART_I_STATS },
        [ROW_OFF]      = { { "Tắt máy", "Switch off" }, ART_I_OFF },
    };
    const int group = group_of(row_at);
    if (group_of(row) != group) return;
    const int y = ROW_Y(row - group_from[group]);
    const bool chosen = row == row_at;
    const uint16_t bg = chosen ? dim() : card();
    if (chosen) {
        round_box(ROW_X, y, ROW_WIDE, ROW_HIGH, accent());
        round_box(ROW_X + 2, y + 2, ROW_WIDE - 4, ROW_HIGH - 4, bg);
    } else round_box(ROW_X, y, ROW_WIDE, ROW_HIGH, bg);
    put(what[row].icon, ROW_X + 6, (unsigned)y + 3, 0, bg);
    const char *n = what[row].name[pet.english];
    put_text(ROW_X + 42, y - 1, n, n + strlen(n), WHITE, bg);
    int right = ROW_X + ROW_WIDE - 10;
    if (row_opens(row)) {                                    /* an arrow */
        for (int k = 0; k < 6; k++) {
            st7789_fill_rect((uint16_t)(right - 6 + k), (uint16_t)(y + 11 + k), 2, 2, accent());
            st7789_fill_rect((uint16_t)(right - 6 + k), (uint16_t)(y + 21 - k), 2, 2, accent());
        }
        right -= 14;
    }
    if (row == ROW_VOLUME && pet.volume && !pet.muted) {     /* ten bars, growing */
        for (int k = 0; k < 10; k++) {
            const int h = 5 + k * 3 / 2;
            st7789_fill_rect((uint16_t)(right - 98 + k * 10), (uint16_t)(y + 26 - h), 7, (uint16_t)h, k < pet.volume ? accent() : blend(bg, WHITE, 3));
        }
        return;
    }
    char v[48];
    uint16_t c = row_value(row, v, sizeof v - 4u);
    if (c == WHITE) c = chosen ? WHITE : RGB(224, 200, 222);
    const int room = right - (ROW_X + 42 + (int)text_width(n, n + strlen(n))) - 10;
    if ((int)text_width(v, v + strlen(v)) > room) {          /* too long: the end goes */
        size_t e = strlen(v);
        do {
            do e--; while (e && ((uint8_t)v[e] & 0xC0u) == 0x80u);
            while (e && v[e - 1] == ' ') e--;
            memcpy(v + e, "…", sizeof "…");
        } while (e && (int)text_width(v, v + strlen(v)) > room);
    }
    put_text(right - (int)text_width(v, v + strlen(v)), y - 1, v, v + strlen(v), c, bg);
}

static void draw_address(void) {
    st7789_fill_rect(0, 180, ST7789_W, 24, wall());
    const char *from = web_address, *end = web_address + strlen(web_address);
    if (text_width(from, end) > ST7789_W - 8 && !strncmp(from, "Wi-Fi ", 6)) from += 6;
    put_text(((int)ST7789_W - (int)text_width(from, end)) / 2, 175, from, end, accent(), wall());
}

static void draw_row_buttons(void) {
    int less = ART_L_GROUP, act = ART_L_OPEN;
    if (row_at == ROW_VOLUME) { less = ART_L_QUIET; act = ART_L_LOUD; }
    else if (row_at == ROW_LIGHTS || row_at == ROW_WHO || row_at == ROW_LANGUAGE) act = ART_L_CHANGE;
    else if (row_at == ROW_OFF || (row_at == ROW_GAME && !game_ready())) act = -1;
    draw_buttons(less, ART_L_UP, act, ART_L_DOWN, ART_L_BACK);
}

/* ---- the wardrobe ---- */
static int wear_at;                      /* the outfit on show */
static uint32_t wear_since;
static bool has_it(int outfit) { return level_now(&level) >= outfit_level(outfit); }
static int wear_photo(void) {            /* a real picture of it, or -1 */
#if PHOTOS
    if (has_it(wear_at)) for (int i = 0; i < PHOTOS; i++) if (photos[i].look == wear_at) return i;
#endif
    return -1;
}

static void draw_wear_buttons(void) { draw_buttons(wear_photo() >= 0 ? ART_L_PHOTO : -1, ART_L_PREV, !has_it(wear_at) ? -1 : life.wear == wear_at ? ART_L_WORN : ART_L_WEAR, ART_L_NEXT, ART_L_BACK); }

static void draw_wear(uint32_t now) {
    for (unsigned i = 0; i < SCENE_W * SCENE_H; i++) scene[i] = wall();
    const bool mine = has_it(wear_at);
    const uint32_t t = now - wear_since;
    const float pop = t < 360u ? 0.09f * sinf((float)t / 57.0f) * (1.0f - (float)t / 360.0f) : 0.0f, breath = pop + 0.012f * sinf((float)(now % 100000u) / 330.0f);
    for (int y = -7; y <= 7; y++) {                                      /* a little stage */
        const int half = (int)(sqrtf(1.0f - (float)(y * y) / 56.0f) * 74.0f);
        for (int x = 128 - half; x <= 128 + half; x++) scene[(126 + y) * SCENE_W + x] = ground();
    }
    try_on = wear_at;
    wear_room = 122;
    if (!mine) { white = 15; light_color = RGB(24, 10, 26); }
    const int face = now % 3700u < 160u ? ART_FACE_BLINK : ART_FACE_HAPPY;
    stamp_her(pet.nugget ? face + ART_NUG_HAPPY - ART_FACE_HAPPY : face, 128, 128, 1.0f - breath, 1.0f + breath, 0.0f, mine);
    white = 0;
    light_color = WHITE;
    wear_room = 148;
    try_on = -1;
    if (mine && wear_at && t < 1100u) floaters(ART_STAR, t, 4);
    char v[48];
    if (mine) snprintf(v, sizeof v, "%s", wear_at || pet.nugget ? wardrobe[wear_at].name[pet.english] : pet.english ? "Princess dress" : "Váy công chúa");
    else snprintf(v, sizeof v, pet.english ? "Unlocks at Lv %d" : "Mở ở Lv %d", outfit_level(wear_at));
    centered(SCENE_H - BAND - 4, v, mine ? WHITE : accent());
    st7789_set_window(32, SCENE_Y, SCENE_W, SCENE_H);
    st7789_blit(scene, SCENE_W * SCENE_H);
}

/* How rare it is, in stars and a word, and how many there are already. */
static void draw_wear_title(void) {
    static const char *const word[2][4] = { { "Thường", "Hiếm", "Cực hiếm", "Huyền thoại" }, { "Common", "Rare", "Very rare", "Legendary" } };
    static const uint16_t tint[4] = { RGB(206, 200, 216), RGB(110, 190, 255), RGB(214, 140, 255), RGB(255, 206, 84) };
    st7789_fill_rect(0, 0, ST7789_W, SCENE_Y, wall());
    int x = 5;
    const char *name = pet.english ? "Outfits" : "Trang phục";
    uint16_t c = WHITE;
    if (wear_at) {
        const int rare = outfit_rarity(wear_at);
        for (int i = 0; i <= rare; i++, x += 17) put(ART_STAR, (unsigned)x, 12, 0, wall());
        x += 4; name = word[pet.english][rare]; c = tint[rare];
    }
    put_text(x, 4, name, name + strlen(name), c, wall());
    int have = 0;
    for (int i = 1; i < OUTFITS; i++) have += has_it(i);
    char v[16];
    snprintf(v, sizeof v, "%d/%d", have, OUTFITS - 1);
    put_text((int)ST7789_W - 5 - (int)text_width(v, v + strlen(v)), 4, v, v + strlen(v), WHITE, wall());
}

static void draw_wear_screen(void) {
    st7789_clear(wall());
    draw_wear_title();
    draw_wear_buttons();
}

/* ---- real pictures, whole ---- */
static int      photo_at;
static screen_t photo_back;
static bool     photo_new;               /* just opened */
static int      photo_turn;              /* held sideways: 1 with the right side down, -1 with the left, 0 as usual */
#if PHOTOS
static bool     film_on;                 /* a film plays, with its sound */
static int      film_seen = -1;          /* the one that was started */
static uint32_t film_from, film_frame, film_drawn, film_slow;

/* A picture is kept as big as fits one way of holding the board, and drawn at 3/4 the other way. */
typedef struct { int w, h, left, top, turn; bool less; } photo_place_t;

static void photo_block(void *with, int x, int y, const uint8_t rgb[16 * 16 * 3]) {
    static const uint8_t mesh[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };    /* hides the steps between shades */
    static uint8_t half[16 * 12 * 3], less[12 * 12 * 3];
    static uint16_t dots[16 * 16];
    const photo_place_t *const p = with;
    int side = 16;
    if (film_on && !x) i2s_audio_process();                  /* its sound cannot wait for a whole picture */
    if (p->less) {                                           /* four dots become three, both ways */
        for (int j = 0; j < 16; j++)
            for (int g = 0; g < 4; g++)
                for (int k = 0; k < 3; k++) {
                    const uint8_t *a = rgb + (j * 16 + g * 4) * 3 + k;
                    uint8_t *o = half + (j * 12 + g * 3) * 3 + k;
                    o[0] = (uint8_t)((a[0] * 3 + a[3] + 2) / 4); o[3] = (uint8_t)((a[3] + a[6] + 1) / 2); o[6] = (uint8_t)((a[6] + a[9] * 3 + 2) / 4);
                }
        for (int i = 0; i < 12 * 3; i++)
            for (int g = 0; g < 4; g++) {
                const uint8_t *a = half + g * 4 * 36 + i;
                uint8_t *o = less + g * 3 * 36 + i;
                o[0] = (uint8_t)((a[0] * 3 + a[36] + 2) / 4); o[36] = (uint8_t)((a[36] + a[72] + 1) / 2); o[72] = (uint8_t)((a[72] + a[108] * 3 + 2) / 4);
            }
        rgb = less;
        side = 12;
        x = x / 4 * 3;
        y = y / 4 * 3;
    }
    const int w = p->w - x < side ? p->w - x : side, h = p->h - y < side ? p->h - y : side;
    if (w <= 0 || h <= 0) return;
    const int across = p->turn ? h : w, down = p->turn ? w : h;
    const int sx = !p->turn ? p->left + x : p->turn > 0 ? p->top + y : (int)ST7789_W - p->top - y - h;
    const int sy = !p->turn ? p->top + y : p->turn > 0 ? (int)ST7789_H - p->left - x - w : p->left + x;
    for (int j = 0; j < down; j++)
        for (int i = 0; i < across; i++) {
            const int u = !p->turn ? i : p->turn > 0 ? w - 1 - j : j, v = !p->turn ? j : p->turn > 0 ? i : h - 1 - i;
            const uint8_t *c = rgb + (v * side + u) * 3;
            const int m = mesh[(sy + j) & 3][(sx + i) & 3], r = c[0] + m / 2, g = c[1] + m / 4, b = c[2] + m / 2;
            dots[j * across + i] = RGB(r > 255 ? 255 : r, g > 255 ? 255 : g, b > 255 ? 255 : b);
        }
    st7789_set_window((uint16_t)sx, (uint16_t)sy, (uint16_t)across, (uint16_t)down);
    st7789_blit(dots, (size_t)(across * down));
}
#endif

static void draw_photo(bool around) {
#if PHOTOS
    const photo_t *const f = &photos[photo_at];
    const int wide = photo_turn ? (int)ST7789_H : (int)ST7789_W, high = photo_turn ? (int)ST7789_W : (int)ST7789_H;
    photo_place_t p = { .turn = photo_turn, .less = f->w > wide || f->h > high };
    p.w = p.less ? f->w * 3 / 4 : f->w;
    p.h = p.less ? f->h * 3 / 4 : f->h;
    p.left = (wide - p.w) / 2;
    p.top = (high - p.h) / 2;
    const uint16_t edge = RGB(24, 10, 26);                   /* around it, as the screen lies */
    const int x = !photo_turn ? p.left : photo_turn > 0 ? p.top : high - p.top - p.h, y = !photo_turn ? p.top : photo_turn > 0 ? wide - p.left - p.w : p.left;
    const int w = photo_turn ? p.h : p.w, h = photo_turn ? p.w : p.h;
    if (around) {
    if (y > 0) st7789_fill_rect(0, 0, ST7789_W, (uint16_t)y, edge);
    if (y + h < (int)ST7789_H) st7789_fill_rect(0, (uint16_t)(y + h), ST7789_W, (uint16_t)((int)ST7789_H - y - h), edge);
    if (x > 0) st7789_fill_rect(0, (uint16_t)y, (uint16_t)x, (uint16_t)h, edge);
    if (x + w < (int)ST7789_W) st7789_fill_rect((uint16_t)(x + w), (uint16_t)y, (uint16_t)((int)ST7789_W - x - w), (uint16_t)h, edge);
    }
    const uint32_t began = time_us_32();
    const uint8_t *data = f->data;
    uint32_t size = f->size;
    if (f->film) {
        const film_t *const m = &films[f->film - 1];
        data = m->data + m->at[film_frame];
        size = m->at[film_frame + 1u] - m->at[film_frame];
    }
    jpeg_rough(f->film ? films[f->film - 1].quant : NULL, f->film ? film_code : NULL);
    const bool whole = jpeg_read(data, size, f->w, f->h, photo_block, &p);
    if (film_on) {
        const uint32_t took = (time_us_32() - began) / 1000u;
        film_drawn++;
        if (took > film_slow) film_slow = took;
        if (whole) return;
    }
    DIAG("[photo] %d whole %d in %lu ms\n", photo_at, whole, (unsigned long)((time_us_32() - began) / 1000u));
#endif
}

#if PHOTOS
#define FILM_GAIN (30000.0f / 6300.0f)    /* the driver plays 8 bits at a fifth of 16 */
static void film_stop(void) {
    if (!film_on) return;
    film_on = false;
    if (audio_ok) i2s_audio_stop();
    DIAG("[film] %lu of %lu pictures, slowest %lu ms\n", (unsigned long)film_drawn, (unsigned long)film_frame + 1u, (unsigned long)film_slow);
}

static void film_start(uint32_t now) {
    film_seen = photo_at;
    film_frame = film_drawn = film_slow = 0;
    if (!photos[photo_at].film) return;
    const film_t *const m = &films[photos[photo_at].film - 1];
    if (music_on()) music_stop();
    if (audio_ok) i2s_audio_stop();
    if (audio_ok && volume_now() && m->samples) {
        i2s_audio_set_volume(volume_now());
        i2s_audio_set_rate(FILM_SOUND);
        i2s_audio_set_asset_gain(FILM_GAIN);          /* until it stops */
        i2s_audio_start(m->sound, m->samples, true, true);
    }
    film_on = true;
    film_from = now;
}

/* Shows the picture that belongs to this moment; when one takes too long the next are left out. */
static void film_step(uint32_t now) {
    if (film_seen != photo_at) { film_stop(); film_start(to_ms_since_boot(get_absolute_time())); return; }
    if (!film_on) return;
    press_at = now;
    const uint32_t at = (to_ms_since_boot(get_absolute_time()) - film_from) * films[photos[photo_at].film - 1].rate / 1000u;
    if (at >= films[photos[photo_at].film - 1].frames) { film_stop(); return; }
    if (at == film_frame) return;
    film_frame = at;
    if (screen_ok) draw_photo(false);
}
#endif

/* Turns the picture when the board is held sideways, and back when it stands again. Lying flat changes nothing. */
static void photo_tilt(uint32_t now, bool moved, const int32_t mg[3]) {
    static motion_t held;
    if (photo_new) held.ready = photo_new = false;
    if (!moved) return;
    (void)motion_step(&held, mg, now);
    const int tilt = motion_tilt(&held), turn = tilt > 780 ? 1 : tilt < -780 ? -1 : abs(tilt) < 500 && labs((long)held.rest[1] / 16) > 700 ? 0 : photo_turn;
    if (turn == photo_turn) return;
    photo_turn = turn;
    DIAG("[photo] turn %d\n", turn);
    if (screen_ok) draw_photo(true);
}

/* The groups along the top; the open one also shows its name. */
static void draw_tabs(void) {
    static const char *const name[GROUPS][2] = { { "Bé cưng", "Pet" }, { "Âm thanh", "Sound" }, { "Tiện ích", "Extras" }, { "Máy", "Device" } };
    st7789_fill_rect(0, 0, 252, 34, wall());
    const int group = group_of(row_at);
    int x = 4;
    for (int g = 0; g < GROUPS; g++) {
        const bool open = g == group;
        const char *n = name[g][pet.english];
        const int w = open ? 36 + (int)text_width(n, n + strlen(n)) : 32;
        const uint16_t bg = open ? accent() : card(), ink = !open ? RGB(224, 200, 222) : pet.nugget ? INK : WHITE;
        round_box(x, 3, w, 28, bg);
        put(ART_TAB_PET + g, (unsigned)x + 2u, 3, ink, bg);
        if (open) put_text(x + 28, 0, n, n + strlen(n), ink, bg);
        x += w + 3;
    }
}

static void draw_rows(void) {
    const int group = group_of(row_at), count = group_from[group + 1] - group_from[group];
    draw_tabs();
    for (int i = 0; i < ROWS_SEEN; i++) {
        if (i < count) draw_row(group_from[group] + i);
        else st7789_fill_rect(0, (uint16_t)ROW_Y(i), ST7789_W, 36, wall());
    }
    draw_row_buttons();
}

static void draw_settings_screen(void) {
    st7789_clear(wall());
    draw_settings_battery();
    draw_rows();
    draw_address();
}

static void row_go(int to) {
    const int was = row_at;
    row_at = to;
    if (!screen_ok) return;
    if (group_of(was) != group_of(to)) draw_rows();
    else { draw_row(was); draw_row(row_at); draw_row_buttons(); }
}
static void row_move(int by) { row_go((row_at + by + ROWS) % ROWS); }
static void group_next(void) { row_go(group_from[(group_of(row_at) + 1) % GROUPS]); }

static void centre_line(int y, const char *s, uint16_t fg) {
    st7789_fill_rect(0, (uint16_t)y, ST7789_W, FONT_HEIGHT, wall());
    const char *end = s + strlen(s);
    put_text(((int)ST7789_W - (int)text_width(s, end)) / 2, y, s, end, fg, wall());
}

/* Today's steps, how far the goal is, and the week. */
static void draw_steps(void) {
    const bool en = pet.english, there = steps.today >= steps.goal;
    int digits = 1;
    for (unsigned n = steps.today; n >= 10; n /= 10) digits++;
    st7789_fill_rect(90, 34, 140, 36, wall());
    unsigned n = steps.today;
    for (int i = digits - 1; i >= 0; i--, n /= 10) put(ART_N0 + (int)(n % 10), (unsigned)(160 - digits * 11 + i * 22), 36, there ? accent() : WHITE, wall());
    char v[48];
    if (there) snprintf(v, sizeof v, "%s", en ? "Goal reached!" : "Đủ mục tiêu rồi!");
    else snprintf(v, sizeof v, en ? "%u to go" : "Còn %u bước", steps.goal - steps.today);
    centre_line(66, v, accent());
    const int full = there ? 260 : (int)(260u * steps.today / steps.goal);
    round_box(30, 96, 260, 14, dim());
    if (full >= 14) round_box(30, 96, full, 14, accent());
    static const char *const name[2][7] = { { "T7", "CN", "T2", "T3", "T4", "T5", "T6" }, { "Sa", "Su", "Mo", "Tu", "We", "Th", "Fr" } };   /* 2000 began on a Saturday */
    unsigned most = steps.goal;
    for (int i = 0; i < 6; i++) if (steps.past[i] > most) most = steps.past[i];
    if (steps.today > most) most = steps.today;
    st7789_fill_rect(0, 118, ST7789_W, 90, wall());
    for (int i = 0; i < 7; i++) {                            /* the last one is today */
        const unsigned count = i == 6 ? steps.today : steps.past[5 - i];
        const int h = 3 + (int)(55u * count / most), x = 34 + i * 38;
        st7789_fill_rect((uint16_t)x, (uint16_t)(180 - h), 24, (uint16_t)h, count >= steps.goal ? accent() : i == 6 ? WHITE : blend(wall(), WHITE, 5));
        if (!steps.day) continue;
        const char *d = name[en][(steps.day + 1u + (unsigned)i) % 7u];
        put_text(x + 12 - (int)text_width(d, d + strlen(d)) / 2, 180, d, d + strlen(d), i == 6 ? WHITE : accent(), wall());
    }
}

static void draw_steps_screen(void) {
    st7789_clear(wall());
    centre_line(2, pet.english ? "Steps today" : "Bước chân hôm nay", WHITE);
    draw_steps();
    draw_buttons(-1, -1, ART_L_GOAL, -1, ART_L_BACK);
}

static void draw_alarm_set(void) {
    const uint16_t c = alarm_set.on ? WHITE : RGB(150, 130, 150);
    const bool en = pet.english;
    put(ART_N0 + alarm_set.hour / 10, 112, 62, c, wall());
    put(ART_N0 + alarm_set.hour % 10, 134, 62, c, wall());
    put(ART_COLON, 156, 62, c, wall());
    put(ART_N0 + alarm_set.min / 10, 168, 62, c, wall());
    put(ART_N0 + alarm_set.min % 10, 190, 62, c, wall());
    centre_line(108, alarm_set.on ? (en ? "On, every day" : "Đang bật, mỗi ngày") : (en ? "Off" : "Đang tắt"), accent());
    centre_line(144, !clock_ok ? (en ? "The clock is not set" : "Chưa đặt đồng hồ")
                               : (en ? "Keep me switched on" : "Nhớ đừng tắt máy nhé"), WHITE);
    draw_buttons(ART_L_HOUR, ART_L_MINUTE, alarm_set.on ? ART_L_TURN_OFF : ART_L_TURN_ON, ART_L_TRY, ART_L_BACK);
}

static void draw_alarm_set_screen(void) {
    st7789_clear(wall());
    centre_line(14, pet.english ? "Alarm" : "Báo thức", accent());
    draw_alarm_set();
}

/* Ringing: she jumps in the scene, which draw_scene() keeps drawing. */
static void draw_alarm_screen(void) {
    st7789_clear(wall());
    st7789_fill_rect(0, SCENE_Y + GROUND_Y, SCENE_X, SCENE_H - GROUND_Y, ground());
    centre_line(8, pet.english ? "Good morning!" : "Chào buổi sáng!", accent());
    draw_buttons(ART_L_SNOOZE, ART_L_SNOOZE, ART_L_SNOOZE, ART_L_SNOOZE, ART_L_TURN_OFF);
}

/* ---- voice recorder ---- */
static bool mic_ok, playing;
static int voice;                        /* which recording is chosen */
static uint32_t play_at, sure_at;        /* sure_at: when Delete was first pressed */
static int skip;                         /* microphone blocks to drop: the click of the button */
static int missed;

static void draw_big_time(uint32_t seconds) {
    const unsigned d[3] = { seconds / 60u % 10u, seconds / 10u % 6u, seconds % 10u };
    put(ART_N0 + (int)d[0], 186, 82, WHITE, wall());
    put(ART_COLON, 208, 82, WHITE, wall());
    put(ART_N0 + (int)d[1], 220, 82, WHITE, wall());
    put(ART_N0 + (int)d[2], 242, 82, WHITE, wall());
}

static unsigned put_number(unsigned x, unsigned y, int n) {
    if (n >= 10) { put(ART_D0 + n / 10, x, y, WHITE, wall()); x += 9u; }
    put(ART_D0 + n % 10, x, y, WHITE, wall());
    return x + 9u;
}

static void draw_level(int percent) {
    for (int i = 0; i < 12; i++)
        st7789_fill_rect((uint16_t)(150 + i * 13), 160, 10, 14, percent * 12 > i * 100 ? accent() : dim());
}

static int voice_status(void) {
    if (rec_active()) return ART_L_REC_ON;
    if (playing) return ART_L_REC_PLAYING;
    if (sure_at) return ART_L_REC_SURE;
    if (rec_room() == REC_WAIT) return ART_L_REC_WAIT;
    if (rec_room() == REC_FULL) return ART_L_REC_FULL;
    return rec_count() ? ART_L_REC_READY : ART_L_REC_NONE;
}

static uint32_t voice_seconds(void) {
    uint32_t n = 0;
    if (rec_active()) n = rec_length();
    else rec_get(voice, &n);
    return n / REC_RATE;
}

/* Everything that changes with what the recorder is doing. */
static void draw_voice(void) {
    const uint16_t w = wall();
    put(rec_active() ? ART_FACE_EAT : playing ? ART_FACE_LOVE : ART_FACE_HAPPY, 4, 56, 0, w);
    st7789_fill_rect(240, 56, 72, 16, w);
    if (rec_count() && !rec_active()) {
        unsigned x = put_number(202, 56, voice + 1);
        st7789_fill_rect(148, 56, 54, 16, w);
        put(ART_SLASH, x, 56, WHITE, w);
        put_number(x + 9u, 56, rec_count());
    } else {
        st7789_fill_rect(148, 56, 92, 16, w);
    }
    draw_big_time(voice_seconds());
    put(voice_status(), 145, 128, rec_active() ? RGB(255, 90, 100) : WHITE, w);
    draw_level(0);
    draw_buttons(ART_L_DELETE, ART_L_NEXT, rec_active() ? ART_L_STOP : ART_L_RECORD,
                 playing ? ART_L_STOP : ART_L_LISTEN, ART_L_BACK);
}

static void draw_voice_screen(void) {
    st7789_clear(wall());
    put(ART_L_REC_TITLE, 145, 8, accent(), wall());
    draw_voice();
}

static void voice_stop(void) {           /* whatever it is doing */
    if (rec_active()) {
        const uint32_t n = rec_length();
        const bool kept = rec_end();
        voice = rec_count() ? rec_count() - 1 : 0;
        DIAG("[voice] recorded %lu samples, kept %d, missed %d blocks, count %d\n",
             (unsigned long)n, kept, missed, rec_count());
    }
    if (playing) { playing = false; i2s_audio_stop(); }
}

/* Called on every pass while recording; the microphone fills a block every 32 ms. */
/* The next 32 ms from the microphone, if there are any. */
static bool mic_block(int16_t *block, uint32_t now) {
    static fwog_cic_t cic;
    static uint32_t last;
    const uint8_t *raw;
    size_t len;
    if (!pdm_mic_take_raw_buffer(&raw, &len)) return false;
    if (skip == 8) fwog_cic_init(&cic);
    if (pdm_mic_decode(&cic, raw, len, block) != REC_BLOCK) return false;
    if (skip) { skip--; last = now; return false; }
    if (now - last > 48u) missed++;
    last = now;
    return true;
}

static void voice_listen(uint32_t now) {
    static int16_t block[REC_BLOCK];
    if (mic_block(block, now) && !rec_write(block)) voice_stop();
}

static void draw_note_screen(int note) {
    static const uint16_t bg[PET_NOTES] = { RGB(150, 88, 0), RGB(0, 92, 56), RGB(16, 48, 130), RGB(150, 10, 50) };
    st7789_clear(bg[note]);
    for (unsigned i = 0; i < 9; i++) put(ART_HEART, 10u + i * 34u, 8, 0, bg[note]);
    put(ART_NOTE_1 + note, 10, 42, WHITE, bg[note]);
    put(ART_L_CLOSE, 10, 206, WHITE, bg[note]);
}

/* ---- a note from a phone ---- */
#define LETTER_W     300u
#define LETTER_LINES 5u
static char letter[NOTE_TEXT];
static unsigned letter_size, letter_at;  /* letter_at: where this page starts */
static uint16_t letter_id, letter_done;  /* 0: none */
static bool letter_waiting;              /* arrived, not on screen yet */

/* The end of the line starting at p; *next is where the following one starts. */
static const char *line_end(const char *p, const char *end, const char **next) {
    const char *space = NULL;
    unsigned w = 0;
    for (const char *q = p; q < end;) {
        const char *here = q;
        const unsigned c = next_code(&q, end);
        if (c == '\n') { *next = q; return here; }
        const glyph_t *g = glyph(c);
        w += g ? g->step : c == ' ' ? FONT_SPACE : 0u;
        if (c == ' ') { space = here; continue; }
        if (w > LETTER_W) {
            if (space) { *next = space + 1; return space; }
            if (here > p) { *next = here; return here; }      /* one very long word */
        }
    }
    *next = end;
    return end;
}

/* Draws one page and returns where the next one starts, or 0 after the last. */
static unsigned draw_letter(void) {
    const uint16_t bg = RGB(120, 16, 66);
    const char *const end = letter + letter_size, *p = letter + letter_at;
    const char *from[LETTER_LINES], *to[LETTER_LINES];
    unsigned lines = 0;
    while (p < end && lines < LETTER_LINES) {
        from[lines] = p;
        to[lines] = line_end(p, end, &p);
        lines++;
    }
    if (screen_ok) {
        const char *more = pet.english ? "Press a button for more" : "Bấm nút để xem tiếp…";
        st7789_clear(bg);
        for (unsigned i = 0; i < 9; i++) put(ART_HEART, 10u + i * 34u, 8, 0, bg);
        int y = 36 + (int)((LETTER_LINES - lines) * FONT_HEIGHT / 2u);
        for (unsigned i = 0; i < lines; i++, y += FONT_HEIGHT)
            put_text(((int)ST7789_W - (int)text_width(from[i], to[i])) / 2, y, from[i], to[i], WHITE, bg);
        if (p < end) put_text(((int)ST7789_W - (int)text_width(more, more + strlen(more))) / 2, 202,
                              more, more + strlen(more), RGB(255, 170, 205), bg);
        else put(ART_L_CLOSE, 10, 206, RGB(255, 170, 205), bg);
    }
    return p < end ? (unsigned)(p - letter) : 0u;
}

static void letter_seen(uint16_t id) {
    const uint8_t out[3] = { MSG_NOTE_SEEN, (uint8_t)id, (uint8_t)(id >> 8) };
    fwog_link_uart_send_frame(out, sizeof out);
}

/* ---- the remote control on the phone page (note_link.h) ---- */
static uint8_t  remote_done;             /* the last press carried out */
static uint8_t  remote_pet;              /* 1 + button: something for the pet */
static uint8_t  remote_buttons;          /* as if pressed here, red too */
static bool     remote_play, remote_leave, alarm_told, state_due;
static uint8_t  phone_pad;
static uint32_t phone_pad_at;            /* 0: never */
static bool     light_told;              /* a colour was just chosen on the phone */
static uint32_t status_new;              /* when the lights last got another colour */

static void on_remote(const uint8_t *m) {
    state_due = true;                    /* the answer, also when it is a repeat */
    if (m[1] == remote_done) return;
    remote_done = m[1];
    const uint8_t v = m[3];
    if (m[2] == REMOTE_PET && v < 4u) remote_pet = (uint8_t)(v + 1u);
    else if (m[2] == REMOTE_BUTTON && v < 5u) {
        if (!in_game) remote_buttons |= (uint8_t)FWOG_BTN_BIT(v);
        else if (v == FWOG_BTN_RED) remote_leave = true;
    } else if (m[2] == REMOTE_GAME) { if (v && !in_game) remote_play = true; else if (!v && in_game) remote_leave = true; }
    else if (m[2] == REMOTE_RING && screen == ON_ALARM)
        remote_buttons |= (uint8_t)FWOG_BTN_BIT(v ? FWOG_BTN_GRAY : FWOG_BTN_RED);
    else if (m[2] == REMOTE_ALARM) {
        const alarm_t a = { m[3], m[4], m[5], 0 };
        if (alarm_valid(&a)) { alarm_set = a; alarm_told = true; }
    }
    else if (m[2] == REMOTE_LIGHT && v < sizeof LIGHTS - 1u) {
        pet.light = v;
        light_told = true;
        status_new = to_ms_since_boot(get_absolute_time());
    }
    DIAG("[remote] %u: %u %u %u %u\n", m[1], m[2], m[3], m[4], m[5]);
}

/* What the phone page shows. Sent when it changes, and every two seconds. Only when the
 * wire is free: it then all fits the UART, so a main processor that is busy cannot hold us up. */
/* For the meter on the main processor's side. */
static void tell_beat(uint32_t now) {
    static uint32_t at;
    if (!music_on() || now - at < 40u || !(uart_get_hw(FWOG_LINK_UART)->fr & UART_UARTFR_TXFE_BITS)) return;
    at = now;
    const uint8_t out[2] = { MSG_BEAT, (uint8_t)music_loudness() };
    fwog_link_uart_send_frame(out, sizeof out);
}

static void tell_state(void) {
    static uint8_t told[STATE_SIZE];
    static uint32_t told_at;
    const uint32_t now = to_ms_since_boot(get_absolute_time());
    if (!state_due && now - told_at < 100u) return;
    if (!(uart_get_hw(FWOG_LINK_UART)->fr & UART_UARTFR_TXFE_BITS)) return;
    const uint8_t out[STATE_SIZE] = {
        MSG_STATE, remote_done, pet.full, pet.fun, pet.rest, pet.love,
        (uint8_t)((pet.asleep ? FLAG_ASLEEP : 0) | (game_ready() ? FLAG_GAME : 0) | (snooze_at ? FLAG_SNOOZE : 0) | (pet.nugget ? FLAG_NUGGET : 0) | (clock_ok ? 0 : FLAG_NO_CLOCK) | (life.sick ? FLAG_SICK : 0) | (life.dead ? FLAG_DEAD : 0)),
        in_game ? SCREEN_GAME : (uint8_t)screen, alarm_set.on, alarm_set.hour, alarm_set.min, pet.light };
    if (!state_due && now - told_at < 2000u && !memcmp(out, told, sizeof out)) return;
    state_due = false;
    told_at = now;
    memcpy(told, out, sizeof out);
    fwog_link_uart_send_frame(out, sizeof out);
}

/* From the main processor; returns true when the address changed. */
static bool from_main(const uint8_t *m, size_t length) {
    if (length > 3u && length <= 3u + NOTE_TEXT && m[0] == MSG_NOTE) {
        const uint16_t id = (uint16_t)(m[1] | m[2] << 8);
        if (id == letter_done) letter_seen(id);               /* it missed our answer */
        else if (id != letter_id) {
            if (screen == ON_LETTER) return false;            /* reading; it will be sent again */
            letter_id = id;
            letter_size = (unsigned)length - 3u;
            letter_at = 0;
            memcpy(letter, m + 3, letter_size);
            letter_waiting = true;
            DIAG("[note] %u arrived, %u bytes\n", id, letter_size);
        }
    } else if (length == 4u && m[0] == MSG_SKY && m[3] >= SKY_CLEAR && m[3] <= SKY_STORM) {
        sky_tenths = (int16_t)(m[1] | m[2] << 8);
        sky_kind = m[3];
        sky_at = to_ms_since_boot(get_absolute_time()) | 1u;
    } else if (length == 8u && m[0] == MSG_TIME) clock_told(m);
    else if (length == STATS_SIZE && m[0] == MSG_STATS) {
        memcpy(main_stats, m, STATS_SIZE);
        main_stats_at = to_ms_since_boot(get_absolute_time()) | 1u;
    } else if (length >= 5u && m[0] == MSG_SONG) on_song(m, length);
    else if (length >= 8u && m[0] == MSG_MUSIC) {
        if (!in_game && screen != ON_ALARM && screen != ON_VOICE) music_data(m, length, pet.muted ? 0 : pet.volume);
    } else if (length == 6u && m[0] == MSG_REMOTE) on_remote(m);
    else if (length == 2u && m[0] == MSG_PAD) {
        phone_pad = m[1];
        phone_pad_at = to_ms_since_boot(get_absolute_time()) | 1u;
    } else if (length == 5u && m[0] == MSG_ADDRESS) {
        char now[sizeof web_address] = "";
        if (m[1]) snprintf(now, sizeof now, "Wi-Fi Nugget • %u.%u.%u.%u", m[1], m[2], m[3], m[4]);
        if (!strcmp(now, web_address)) return false;
        strcpy(web_address, now);
        return true;
    }
    return false;
}

/* ---------------------------------------------------------------- lights -- */
/* The owner's Teams status, from teams_lights.py on a computer: one letter on the USB port,
 * repeated. Not heard for 30 seconds, the lights go back to her mood. */
static char     status_now;              /* A available, B busy, W away, X offline, 0 none */
static uint32_t status_at;
static void status_heard(char c) {
    const uint32_t now = to_ms_since_boot(get_absolute_time());
    if (c != status_now) { status_new = now; DIAG("[status] %c\n", c); }
    status_now = c == 'N' ? 0 : c;
    status_at = now;
}

static void draw_leds(uint32_t now) {
    static const uint8_t color[5][3] = { {55, 8, 24}, {50, 14, 0}, {0, 10, 50}, {24, 8, 34}, {5, 3, 14} };
    static const uint8_t pink[3] = { 60, 0, 18 };
    static const uint8_t gold[3] = { 60, 32, 0 }, gold_hungry[3] = { 55, 6, 0 };
    const mood_t mood = pet_mood(&pet);
    const uint8_t *c = !pet.nugget ? color[mood] : mood == MOOD_HAPPY ? gold : mood == MOOD_HUNGRY ? gold_hungry : color[mood];
    uint32_t t = now % 1500u;
    unsigned level = t < 200u ? 200u - t : t >= 300u && t < 500u ? 500u - t : 0u;    /* two beats, rest */
    if (screen == ON_ALARM) {                                       /* a slow sunrise over 30 seconds */
        const uint32_t up = now - react_at;
        c = pet.nugget ? gold : pink;
        level = up >= 30000u ? 140u + (now % 800u < 400u ? 60u : 0u) : 10u + up * 190u / 30000u;
    } else if (screen == ON_NOTE || screen == ON_LETTER || react == R_HUG) {
        c = pet.nugget && react == R_HUG ? gold : pink;             /* love notes stay pink */
        t = now % 700u;
        level = t < 350u ? t * 200u / 350u : (700u - t) * 200u / 350u;
    } else if (pet.asleep || life.dead) {
        c = color[MOOD_ASLEEP];
        t = now % 4000u;
        level = t < 2000u ? t / 10u : (4000u - t) / 10u;
    }
    static const uint8_t bright[3] = { 50, 44, 50 };
    const bool ups = up_at && !evolve_at && screen == ON_PET, grows = (evolve_at || up_at) && screen == ON_PET;
    if (ups) {
        const uint32_t up = now - up_at;
        const bool out = up_gift && up >= UP_OPENS;
        c = out && !pet.nugget ? pink : gold;
        level = up_gift && up >= UP_SHAKES && !out ? (up / 70u % 2u ? 180u : 30u) : 60u + 140u * (900u - up % 900u) / 900u;
    } else if (grows) {                                                    /* they flicker with it, then flash */
        const uint32_t up = now - evolve_at;
        c = up < EVOLVE_BURST ? bright : pet.nugget ? gold : pink;
        level = up < EVOLVE_LIGHT ? up * 100u / EVOLVE_LIGHT : up < EVOLVE_BURST ? ((int)evolve_turns(up) & 1 ? 200u : 50u) : up < EVOLVE_BURST + 1000u ? 200u : 120u;
    }
    if (status_now && (int32_t)(now - status_at) > 30000) status_now = 0;
    const char light = pet.light ? LIGHTS[pet.light] : status_now;         /* the setting wins over the computer */
    if (light && !grows && screen != ON_ALARM && screen != ON_NOTE && screen != ON_LETTER && react != R_HUG) {
        static const uint8_t green[3] = { 0, 55, 6 }, red[3] = { 60, 0, 0 }, yellow[3] = { 55, 30, 0 }, off[3] = { 0, 0, 0 };
        c = light == 'A' ? green : light == 'B' ? red : light == 'W' ? yellow : off;
        t = now % 3000u;
        if ((int32_t)(now - status_new) < 3000) level = t % 400u < 200u ? 200u : 0u;         /* just changed: quick flashes */
        else level = 40u + (t < 1500u ? t : 3000u - t) * 120u / 1500u;             /* then it breathes */
    }
    const bool dances = !grows && music_on() && !pet.asleep && screen != ON_ALARM && screen != ON_NOTE && screen != ON_LETTER && react != R_HUG;
    const bool beats = dances && !(light && (int32_t)(now - status_new) < 3000);      /* with the radio, in whatever colour it is */
    if (beats) glow_step(music_loudness());
    for (unsigned i = 0; i < FWOG_LED_COUNT; i++) {
        if (beats) level = glow_level(i);
        ws2812_set_color(i, (uint8_t)(c[0] * level / 200u), (uint8_t)(c[1] * level / 200u), (uint8_t)(c[2] * level / 200u));
    }
    ws2812_process();
}

/* ------------------------------------------------------- talk-back game -- */
static void earn(unsigned points) {
    const age_t was = level_age(&level);
    if (!level_earn(&level, points, clock_ok ? (uint16_t)(clock_seconds() / 86400u) : 0u)) return;
    DIAG("[pet] level %d\n", level_now(&level));
    leveled = true;
    if (level_age(&level) != was) grew = true;
}

/* ---- the motion sensor: read on every page, for the steps ---- */
static walk_t walk;
static int32_t pull[3];                  /* mg */
static bool    goal_told;                /* reached, and not celebrated yet */

static bool read_motion(uint32_t now) {  /* true with a reading, about every 20 ms */
    static uint32_t read_at;
    static lis3dh_sample_t raw;          /* keeps the last one when there is nothing new */
    if (!motion_ok || rec_active() || now - read_at < 20u) return false;
    read_at = now;
    if (!lis3dh_process(LIS3DH_MOVE_THRESHOLD_DEFAULT, &raw, NULL)) return false;
    pull[0] = lis3dh_raw_to_mg(raw.x, LIS3DH_RANGE_4G);
    pull[1] = lis3dh_raw_to_mg(raw.y, LIS3DH_RANGE_4G);
    pull[2] = lis3dh_raw_to_mg(raw.z, LIS3DH_RANGE_4G);
    return true;
}

static void count_steps(uint32_t now) {
    const int n = walk_step(&walk, pull, now);
    if (!n) return;
    if (clock_ok) steps_day(&steps, (uint16_t)(clock_seconds() / 86400u));
    const steps_got_t got = steps_add(&steps, (unsigned)n);
    if (got.goal) goal_told = true;
    if (life.dead) return;
    if (got.points || got.goal) earn(got.points + (got.goal ? EARN_GOAL : 0u));
    const unsigned fun = pet.fun + got.fun * 3u;
    pet.fun = (uint8_t)(fun > 100u ? 100u : fun);
}

static void tell_full(void) {            /* after some care: says why the bar stays where it is */
    if (level_full(&level, clock_ok ? (uint16_t)(clock_seconds() / 86400u) : 0u)) full_at = to_ms_since_boot(get_absolute_time()) | 1u;
}

static void talked_to(bool again) {
    pet_talk(&pet, again);
    earn(again ? EARN_TALK_AGAIN : EARN_TALK);
    tell_full();
}

static void talk_begin(uint32_t now) {
    if (audio_ok) i2s_audio_stop();
    react = R_NONE;
    talk = TALK_LISTEN;
    talk_at = now;
    heard_blocks = 0;
    heard_loudest = 0;
    skip = 8;
    missed = 0;
}

/* Bars beside the character. Only these are drawn while listening: the microphone
 * must be emptied every 32 ms, and a whole scene could take longer. */
static void draw_ear(int percent) {
    for (int i = 0; i < 8; i++)
        st7789_fill_rect(80, (uint16_t)(152 - i * 13), 26, 9, percent * 8 > i * 100 ? accent() : dim());
}

static void talk_listen(uint32_t now) {
    const int was = skip;
    static int16_t block[REC_BLOCK];
    if (heard_blocks >= TALK_BLOCKS || !mic_block(block, now)) {
        if (was && !skip && screen_ok) draw_scene(now);      /* ready: "listening" */
        return;
    }
    rec_tidy(block, heard_blocks == 0);
    if (rec_loudness() > heard_loudest) heard_loudest = rec_loudness();
    memcpy(heard + heard_blocks * REC_BLOCK, block, sizeof block);
    heard_blocks++;
    if (screen_ok && heard_blocks % 2u == 0) draw_ear(rec_level());
}

/* Let go: say it back, higher (the nugget much higher). */
static void talk_answer(uint32_t now) {
    static uint32_t earned_at;
    unsigned n = heard_blocks * REC_BLOCK;
    n = n > 960u ? n - 960u : 0u;                            /* the click of letting go */
    DIAG("[talk] heard %u samples, loudest %d, missed %d\n", n, heard_loudest, missed);
    talk = TALK_OFF;
    if (n < REC_RATE * 2u / 5u || heard_loudest < 120) {     /* too short, or nobody spoke */
        start_react(R_NO, 800, now);
        SAY(SAY_NO, snd_no);
        return;
    }
    if (!pet.nugget && lessons == WHO_LESSONS) {
        const uint32_t from = time_us_32();
        const who_say_t *const all[WHO_LESSONS] = { known_say(0), known_say(1), known_say(2), known_say(3) };
        const float off = who_listen(&said_now, heard, n) ? who_differs(all, spread, &said_now) : 99.0f;
        DIAG("[known] differs %d/100, spread %d/100, steps %u, %lu ms\n", (int)(off * 100.0f), (int)(spread * 100.0f), said_now.steps,
             (unsigned long)((time_us_32() - from) / 1000u));
        now = to_ms_since_boot(get_absolute_time());
        if (off < WHO_SAME) {                                /* answers, instead of saying it back */
            her_from = now | 1u;
            talked = true;
            talked_to(earned_at && now - earned_at < 20000u);
            earned_at = now;
            start_react(R_HUG, 2200, now);
            const uint32_t said = her_signal(0);             /* first the signal, then the real voice */
            her_next = said ? (now + said + 250u) | 1u : 0u;
            if (!said) say_random(SAY_LOVE);
            if (said > react_ms) react_ms = said;
            return;
        }
    }
    const uint32_t step = pet.nugget ? 358u : 294u;          /* 1.4 and 1.15, in 1/256ths */
    unsigned out = 0;
    for (uint32_t at = 0; (at >> 8) + 2u < n; at += step) {
        const int16_t *p = heard + (at >> 8);
        const int32_t f = (int32_t)(at & 255u);
        heard[out++] = (int16_t)((p[0] * (256 - f) + p[1] * 256 + p[2] * f) / 512);
    }
    heard_size = out;
    talk = TALK_SPEAK;
    talk_at = now;
    talked = true;
    talked_to(earned_at && now - earned_at < 20000u);
    earned_at = now;
    if (audio_ok && volume_now()) {
        i2s_audio_set_volume(pet.volume);
        i2s_audio_start(heard, heard_size, true, false);
    }
}

static void talk_stop(void) {
    if (talk == TALK_SPEAK && audio_ok) i2s_audio_stop();
    talk = TALK_OFF;
}

/* --------------------------------------------------------- known voice -- */
/* One sentence, said four times, teaches the gift a voice. Green starts and ends each. */
static int      known_tell;              /* 0 how it works, 1 too short, 2 not kept, 3 sure to forget?, 4 other words */
static uint32_t known_sure;

static void draw_known(void) {
    const bool en = pet.english, done = lessons == WHO_LESSONS, on = talk == TALK_LISTEN;
    char s[60];
    const char *t = s;
    if (done) t = en ? "I know it by heart" : "Mình thuộc rồi";
    else if (on) t = en ? "Listening..." : "Đang nghe...";
    else if (known_tell == 1) t = en ? "Too short, once more" : "Ngắn quá, nói lại nhé";
    else if (known_tell == 2) t = en ? "Could not save it" : "Chưa lưu được";
    else if (known_tell == 4) t = en ? "Same sentence, please" : "Nói đúng câu đó nhé";
    else snprintf(s, sizeof s, en ? "Time %d of %d" : "Lần %d / %d", lessons + 1, WHO_LESSONS);
    centre_line(48, t, on ? RGB(255, 90, 100) : accent());
    st7789_fill_rect(0, 84, ST7789_W, 110, wall());
    radio_text(92, known_tell == 3 ? (en ? "Forget it? Press Delete again." : "Quên câu này? Bấm Xóa lần nữa.")
                 : done ? (en ? "Hold Play and say it to hear a special voice." : "Giữ Chơi và nói câu đó để nghe giọng đặc biệt.")
                 : lessons ? (en ? "Say the same sentence again, the same way." : "Nói lại đúng câu đó, giống như lần trước.")
                           : (en ? "Pick a secret sentence of 2 to 3 seconds and say it 4 times." : "Chọn một câu bí mật dài 2 đến 3 giây rồi nói 4 lần."), WHITE, 3);
    draw_buttons(lessons && !on ? ART_L_DELETE : -1, -1, done ? -1 : on ? ART_L_STOP : ART_L_RECORD, -1, ART_L_BACK);
}

static void draw_known_screen(void) {
    st7789_clear(wall());
    centre_line(8, pet.english ? "Secret sentence" : "Câu bí mật", accent());
    draw_known();
}

static void known_end(void) {            /* one sentence is over */
    unsigned n = heard_blocks * REC_BLOCK;
    n = n > 960u ? n - 960u : 0u;                            /* the click of the button */
    talk = TALK_OFF;
    const uint32_t from = time_us_32();
    known_tell = heard_loudest >= 120 && who_listen(&said_now, heard, n) ? 0 : 1;
    const float off = known_tell || !lessons ? 0.0f : who_apart(known_say(0), &said_now);
    if (off > WHO_ALIKE) known_tell = 4;
    if (!known_tell && !known_store(lessons, &said_now)) known_tell = 2;
    known_ready();
    DIAG("[known] lesson %d, %u samples, loudest %d, steps %u, off %d/100, told %d, spread %d/100, %lu ms\n", lessons, n, heard_loudest,
         said_now.steps, (int)(off * 100.0f), known_tell, (int)(spread * 100.0f), (unsigned long)((time_us_32() - from) / 1000u));
    if (lessons == WHO_LESSONS) SAY(SAY_HELLO, snd_hello);
}

static void known_step(uint8_t pressed, uint32_t now) {
    const bool green = pressed & FWOG_BTN_BIT(FWOG_BTN_GREEN);
    if (talk == TALK_LISTEN) {
        static int16_t block[REC_BLOCK];
        if (heard_blocks < TALK_BLOCKS && mic_block(block, now)) {
            rec_tidy(block, heard_blocks == 0);
            if (rec_loudness() > heard_loudest) heard_loudest = rec_loudness();
            memcpy(heard + heard_blocks++ * REC_BLOCK, block, sizeof block);
        }
        if (green || heard_blocks >= TALK_BLOCKS) { known_end(); if (screen_ok) draw_known(); }
        return;
    }
    if (known_tell == 3 && now - known_sure > 3000u) { known_tell = 0; if (screen_ok) draw_known(); }
    if (green && mic_ok && lessons < WHO_LESSONS) {
        talk_begin(now);
        known_tell = 0;
        if (screen_ok) draw_known();
    } else if ((pressed & FWOG_BTN_BIT(FWOG_BTN_GRAY)) && lessons) {
        if (known_tell != 3) { known_tell = 3; known_sure = now; }
        else {
            if (audio_ok) i2s_audio_stop();
            known_forget();
            known_ready();
            known_tell = 0;
            her_from = 0;
        }
        if (screen_ok) draw_known();
    }
}

/* --------------------------------------------------------------- program -- */
static bool screen_init(void) {
    st7789_init_begin();
    const absolute_time_t deadline = make_timeout_time_ms(500);
    while (!st7789_ready() && !time_reached(deadline)) {
        st7789_init_step();
        sleep_ms(1);
    }
    return st7789_ready();
}

static void care(action_t a, uint32_t now) {
    uint32_t said = 0;
    if (life.sick && !pet.asleep && a == DO_PLAY) { start_react(R_TIRED, 1000, now); SAY(SAY_NO, snd_no); return; }
    const bool again = pet.fun >= 95u;                   /* endless hugs earn little */
    const result_t did = pet_do(&pet, a);
    earn(did == DID_EAT ? EARN_FEED : did == DID_HUG ? (again ? EARN_HUG_AGAIN : EARN_HUG) : did == DID_PLAY ? EARN_PLAY : 0u);
    if (life_care(&life, &pet, did)) { better_at = now | 1u; earn(EARN_CURE); }
    if (did == DID_EAT || did == DID_HUG || did == DID_PLAY) tell_full();
    switch (did) {
    case DID_EAT:    start_react(R_EAT, 2400, now);  said = SAY(SAY_EAT, snd_eat);   break;
    case DID_HUG:    start_react(R_HUG, 2200, now);  said = SAY(SAY_HUG, snd_hug);   break;
    case DID_PLAY:   start_react(R_PLAY, 2400, now); said = say_random(SAY_PLAY);  break;
    case NOT_HUNGRY: start_react(R_NO, 800, now);    said = SAY(SAY_NO, snd_no);    break;
    case TOO_TIRED:  start_react(R_TIRED, 1000, now); said = SAY(SAY_NO, snd_no);   break;
    case DID_WAKE:   start_react(R_WAKE, 900, now);  said = SAY(SAY_HELLO, snd_hello); break;
    case DID_SLEEP:  said = SAY(SAY_SLEEP, snd_sleep); break;
    case DID_NOTHING: break;
    }
    if (react != R_NONE && said > react_ms) react_ms = said;
}

/* Testing over USB: a y g b r press gray yellow green blue red. */
static bool usb_talk;                    /* t: holds blue until the next t */
static moment_t moment_last;
static uint16_t gift_day = 0xFFFFu;      /* it brings one a day; not saved, as the points have their own limit */
static uint16_t day_now(void) { return clock_ok ? (uint16_t)(clock_seconds() / 86400u) : 0u; }
static void moment_begin(moment_t what, bool shown, uint32_t now) {
    doing = moment_last = what;
    start_react(R_MOMENT, MOMENT_MS, now);
    DIAG("[pet] by itself: %d\n", what);
    brought = false;
    if (what == MOMENT_GIFT && !shown) {
        gift_day = day_now();
        const unsigned had = level.points;
        earn(EARN_GIFT);
        brought = level.points != had;                       /* not on a full day, or at the last level */
    }
    if (part == PART_NIGHT) return;                          /* no noise at night */
    if (what == MOMENT_GIFT) PLAY(snd_gift);
    else if (what == MOMENT_DANCE) PLAY(snd_play);
    else PLAY(snd_find);
}

static bool up_ask;                      /* U: shows a new level with a present; nothing really changes */
static bool evolve_ask;                  /* E: shows how it grows */
static bool moment_ask;                  /* M: the next little surprise, now */
static uint8_t usb_buttons(void) {
    static const char keys[] = "aygbr";
    const int c = getchar_timeout_us(0);
    if (clock_input(c)) return 0;
    if (c == 'A' || c == 'B' || c == 'W' || c == 'X' || c == 'N') status_heard((char)c);
    if (c == 't') usb_talk = !usb_talk;
    if (c == 'E') evolve_ask = true;
    if (c == 'U') up_ask = true;
    if (c == 'M') moment_ask = true;
    if (c == 'L') learn_tell();
    if (c == 2 && !rec_active() && talk == TALK_OFF) {       /* load_game.py */
        music_stop();
        if (audio_ok) i2s_audio_stop();
        game_receive(heard, sizeof heard);
    }
    for (unsigned i = 0; i < 5; i++)
        if (c == keys[i]) return (uint8_t)FWOG_BTN_BIT(i);
    return 0;
}

static fwog_link_rx_t link_rx;           /* main asks for connector directions here */
static bool link_up;
/* The next byte. The wire holds only 32, so in the middle of a message this waits for more:
 * coming back after a drawing for every 32 bytes would hold up the main processor. */
static bool link_byte(uint8_t *b) {
    if (fwog_link_uart_read(b)) return true;
    if (link_rx.state == FWOG_LINK_ST_SOF) return false;
    const uint32_t from = time_us_32();
    while (time_us_32() - from < 300u) if (fwog_link_uart_read(b)) return true;
    return false;
}

static bool link_poll(void) {            /* true when the web address changed */
    bool changed = false;
    uint8_t b;
    while (link_up && link_byte(&b)) {
        size_t length = 0;
        if (fwog_link_rx_byte(&link_rx, b, &length) && !fwog_ioexp_link_handle(link_rx.buf, length))
            changed = from_main(link_rx.buf, length) || changed;
    }
    if (link_up) {
        tell_state();
        tell_beat(to_ms_since_boot(get_absolute_time()));
        music_poll(to_ms_since_boot(get_absolute_time()));
        radio_poll(to_ms_since_boot(get_absolute_time()));
    }
    return changed;
}

/* ---------------------------------------------------------------- alarm -- */
#define RING_MS   120000u                /* then it snoozes by itself, */
#define SNOOZE_MS 300000u
#define RINGS     6u                     /* and gives up after this many */
static bool     ring_now;                /* due; the main loop starts it */
static bool     ring_test, ring_slept;
static unsigned rings, ring_phrase;
static uint32_t ring_at;

static void alarm_look(uint32_t now) {   /* after reading the clock */
    if (clock_ok && alarm_due(&alarm_set, today.hour, today.min)) { ring_now = true; rings = 0; snooze_at = 0; }
    if (snooze_at && (int32_t)(now - snooze_at) >= 0) { ring_now = true; snooze_at = 0; }
}

static bool alarm_from_phone(void) {     /* true when it was just set there */
    if (!alarm_told) return false;
    alarm_told = false;
    alarm_restart();
    snooze_at = 0;
    if (screen != ON_ALARM) rings = 0;
    return true;
}

static void ring_begin(uint32_t now, bool test) {
    voice_stop();
    talk_stop();
    music_stop();
    if (audio_ok) i2s_audio_stop();
    if (screen == ON_LETTER) letter_waiting = true;          /* shown again afterwards */
    ring_now = false;
    ring_test = test;
    ring_slept = pet.asleep;
    if (pet.asleep) (void)pet_do(&pet, DO_SLEEP);            /* wakes her */
    night = false;
    rings++;
    ring_phrase = 0;
    ring_at = now;
    screen = ON_ALARM;
    start_react(R_PLAY, RING_MS * 2u, now);
    DIAG("[alarm] ringing, time %u, test %d\n", rings, test);
    if (screen_ok) draw_alarm_screen();
}

static void ring_sound(void) {
    if (!audio_ok || !i2s_audio_is_idle()) return;
    const unsigned loudest = pet.volume > 8u ? pet.volume : 8u, v = 3u + ring_phrase / 3u;
    ring_volume = (uint8_t)(v < loudest ? v : loudest);
    switch (ring_phrase++ % 6u) {
    case 0: PLAY(ring_1); break;
    case 1: PLAY(ring_2); break;
    case 2: PLAY(ring_3); break;
    case 3: PLAY(ring_4); break;
    case 4:
        if (!pet.nugget) SAY(SAY_ALARM, snd_hello);      /* a real "wake up" */
        else SAY(SAY_HELLO, snd_hello);
        break;
    default: say_random(SAY_PLAY); break;
    }
}

static void ring_end(uint32_t now, bool again) {
    if (audio_ok) i2s_audio_stop();
    ring_volume = 0;
    react = R_NONE;
    again = again && rings < RINGS;
    if (ring_test) rings = 0;
    else if (again) {
        snooze_at = (now + SNOOZE_MS) | 1u;
        pet.asleep = ring_slept;
    } else rings = 0;
    screen = ring_test ? ON_ALARM_SET : ON_PET;
    if (!ring_test && !again) start_react(R_WAKE, 900, now);
    DIAG("[alarm] %s\n", ring_test ? "test over" : again ? "snoozed" : "off");
}

static bool alarm_unsaved;               /* set from the phone during a game */
static bool game_background(int *phone) {        /* true: leave the game */
    static uint32_t looked_at;
    const uint32_t now = to_ms_since_boot(get_absolute_time());
    (void)link_poll();
    if (now - looked_at >= 1000u) { looked_at = now; read_clock(); alarm_look(now); }
    static uint32_t measured_at;
    if (now - measured_at >= 15000u) { measured_at = now; read_battery(); }
    if (alarm_from_phone()) alarm_unsaved = true;
    if (phone_pad_at && (int32_t)(now - phone_pad_at) < 200) *phone = phone_pad;
    else if (phone_pad_at && (int32_t)(now - phone_pad_at) < 10000) *phone = 0;          /* no tilting between two presses */
    return ring_now || remote_leave || battery_dead;
}

static void middle(int y, const char *s, uint16_t fg) {
    const char *const end = s + strlen(s);
    put_text(((int)ST7789_W - (int)text_width(s, end)) / 2, y, s, end, fg, RGB(60, 8, 20));
}
/* An empty battery outline, and what to do about it. */
static void draw_low(bool leaving) {
    const bool en = pet.english;
    if (!screen_ok) return;
    st7789_clear(RGB(60, 8, 20));
    st7789_fill_rect(120, 34, 72, 40, WHITE);
    st7789_fill_rect(192, 46, 8, 16, WHITE);
    st7789_fill_rect(124, 38, 64, 32, RGB(60, 8, 20));
    st7789_fill_rect(128, 42, 8, 24, RGB(255, 70, 60));
    middle(98, en ? "The battery is almost empty" : "Sắp hết pin rồi", WHITE);
    middle(130, leaving ? (en ? "Everything is saved" : "Đã lưu hết rồi nhé") : en ? "Please charge me" : "Cắm sạc giúp nhé", WHITE);
    if (leaving) middle(162, en ? "Switching off now" : "Đang tắt máy", RGB(255, 170, 205));
    else put(ART_L_CLOSE, 10, 206, RGB(255, 170, 205), RGB(60, 8, 20));
}

/* Like the maker's own firmware, the gift does not run its battery below 3 V. */
static bool switch_off_empty(void) {
    music_stop();
    voice_stop();
    talk_stop();
    if (audio_ok) i2s_audio_stop();
    for (unsigned i = 0; leds_ok && i < FWOG_LED_COUNT; i++) ws2812_set_color(i, 0, 0, 0);
    if (leds_ok) ws2812_process();
    const bool saved = save_store(&pet, &alarm_set, seen_now(), &life, &grow, &level, &steps);
    learn_empty();
    DIAG("[battery] empty at %d mV, saved %d, switching off\n", cell_mv, saved);
    draw_low(true);
    sleep_ms(4000);
    read_battery();                      /* somebody may have plugged it in */
    if (battery_dead) { (void)fwog_ship_enter(); sleep_ms(1000); }
    battery_dead = false;                /* still here: it tries again if the battery stays empty */
    return saved;
}

/* Everything else waits while a game is played, and she does not get hungry. */
static void play_game(void) {
    music_stop();
    if (audio_ok) i2s_audio_stop();
    for (unsigned i = 0; leds_ok && i < FWOG_LED_COUNT; i++) ws2812_set_color(i, 0, 0, 0);
    if (leds_ok) ws2812_process();
    board_backlight(255);
    in_game = true;
    remote_leave = false;
    game_play(heard, sizeof heard, pet.nugget, audio_ok && !pet.muted ? pet.volume : 0, game_background);
    in_game = remote_leave = remote_play = false;
    remote_buttons = remote_pet = 0;
}

/* The minutes only count for this when half an hour of them is new, to spare the memory. */
static bool life_changed(const life_t *was) {
    return life.sick != was->sick || life.dead != was->dead || life.cared != was->cared || life.born != was->born ||
           life.empty / 30u != was->empty / 30u || life.ill / 30u != was->ill / 30u;
}

int main(void) {
    board_init();
    pet_new(&pet);
    steps_new(&steps);
    const bool remembered = save_load(&pet, &alarm_set, &last_seen, &life, &grow, &level, &steps);

    screen_ok = screen_init();
    leds_ok = ws2812_init(pio0, 0u);
    audio_ok = i2s_audio_init(pio0, 2u);
    charger_ok = bq25896_start_charging();           /* also starts the voltage readings */
    mic_ok = pdm_mic_init(pio0, 1u);
    lis3dh_init();
    motion_ok = lis3dh_configure(LIS3DH_RANGE_4G);
    rec_init();
    _Static_assert(sizeof pcm >= WHO_ROOM, "the voice match works in it");
    who_room = pcm;                                  /* nothing plays while it listens */
    known_ready();
    learn_init();
    night = pet.asleep;
    read_clock();
    if (screen_ok) draw_welcome();
    jingle();

    pet_t saved = pet, shown = pet;
    alarm_t alarm_saved = alarm_set;
    life_t life_saved = life;
    uint32_t steps_saved = steps.total;
    uint16_t goal_saved = steps.goal;
    uint16_t days_saved = grow.days, points_saved = level.points;
    level_shown = level_now(&level);
    uint32_t start = to_ms_since_boot(get_absolute_time());
    press_at = start;
    uint32_t second_at = start, frame_at = start, led_at = start, saved_at = start, needy_at = start;
    uint32_t seconds = 0, red_at = 0, saves = 0;
    bool red_armed = false, save_now = false;
    int light = -1, shown_battery = -1;
    uint32_t low_at = 0;
    bool shown_charging = false;
    uint32_t battery_at = start - 3000u;             /* first reading after two seconds */

    link_up = fwog_link_uart_init(FWOG_LINK_BAUD);
    fwog_link_rx_init(&link_rx);
    if (audio_ok) music_init(heard, sizeof heard);
    while (true) {
        if (music_on() && (screen == ON_VOICE || screen == ON_ALARM || talk != TALK_OFF || rec_active())) music_stop();
        if (link_poll() && screen == ON_SETTINGS && screen_ok) draw_address();
        stats_spent(SPENT_MESSAGES, time_us_32());
        const uint32_t now = to_ms_since_boot(get_absolute_time());
        const fwog_power_t power = fwog_power_poll(now);     /* also switches the board off */
        const uint8_t usb = usb_buttons();
        uint8_t pressed = power.buttons.pressed | usb;
        stats_spent(SPENT_REST, time_us_32());
        i2s_audio_process();
        stats_spent(SPENT_SOUND, time_us_32());
        const bool stats_new = stats_second();

        /* Red acts on a short tap, because holding it switches the board off. */
        const uint8_t RED = FWOG_BTN_BIT(FWOG_BTN_RED);
        bool red_tap = (usb & RED) != 0;
        if (power.buttons.pressed & RED) { red_at = now; red_armed = true; }
        if ((power.buttons.released & RED) && red_armed) { red_armed = false; red_tap = red_tap || now - red_at < 800u; }
        pressed &= (uint8_t)~RED;
        /* On the pet screen blue plays when tapped and talks when held. */
        const uint8_t BLUE = FWOG_BTN_BIT(FWOG_BTN_BLUE);
        static uint32_t blue_at;
        static bool blue_armed;
        if (screen != ON_PET || pet.asleep) blue_armed = false;
        else if (power.buttons.pressed & BLUE) { blue_at = now; blue_armed = true; pressed &= (uint8_t)~BLUE; }
        const bool blue_held = (power.buttons.down & BLUE) || usb_talk;
        if (blue_armed && (power.buttons.released & BLUE)) { blue_armed = false; pressed |= BLUE; }
        const bool want_talk = usb_talk || (blue_armed && blue_held && now - blue_at >= 350u);
        pressed |= remote_buttons & (uint8_t)~RED;
        red_tap = red_tap || (remote_buttons & RED);
        remote_buttons = 0;
        if (pressed || red_tap || talk != TALK_OFF) press_at = now;
        if (screen == ON_PET && pressed && her_code(pressed, now)) {     /* her own voice goes away at once */
            her_from = 0;
            pressed = 0;
            start_react(R_WAKE, 900, now);
            her_next = 0;
            if (!her_signal(1)) SAY(SAY_HELLO, snd_hello);               /* so it can be heard that it did */
        }
        if (pressed || red_tap)
            DIAG("[button] board %02x usb %02x red %d screen %d mic %d room %d recordings %d\n",
                 power.buttons.pressed, usb, red_tap, screen, mic_ok, rec_room(), rec_count());

        const bool moved = read_motion(now);
        if (moved) count_steps(now);

        while (now - second_at >= 1000u) {
            second_at += 1000u;
            read_clock();
            part = part_of_day(clock_ok, today.hour);
            if (clock_ok) steps_day(&steps, (uint16_t)(clock_seconds() / 86400u));
            if (seconds % 5u == 0 && !rec_active())
                DIAG("[steps] today %u total %lu goal %u day %u in a row %d\n", steps.today, (unsigned long)steps.total, steps.goal, steps.day, walk.run);
            alarm_look(now);
            if (seconds % 5u == 0 && !rec_active())
                DIAG("[motion] ok %d x %d y %d z %d slide %d\n", motion_ok, (int)(motion.rest[0] / 16), (int)(motion.rest[1] / 16),
                     (int)(motion.rest[2] / 16), (int)motion.at);
            if (seconds % 5u == 0 && !rec_active())
                DIAG("[clock] ok %d 20%02u-%02u-%02u %02u:%02u:%02u day %u running %d lost power %d\n", clock_ok, today.year,
                     today.month, today.date, today.hour, today.min, today.sec, today.wkday, today.osc_running, today.pwrfail);
            ++seconds;
            if (screen != ON_WELCOME && screen != ON_ALARM) {
                const uint8_t slept = pet.asleep;
                if (!life.dead) pet_second(&pet, seconds);
                const life_event_t event = seconds % 60u == 0 ? life_minute(&life, &pet) : LIFE_SAME;
                if (event != LIFE_SAME) {
                    DIAG("[pet] %s\n", event == LIFE_DIED ? "died" : "sick");
                    save_now = true;
                    if (event == LIFE_DIED) { talk_stop(); react = R_NONE; longed = false; }
                }
                if (screen != ON_PET) pet.asleep = slept;            /* that waits until she can be seen */
            }
            if (!life.born && clock_ok) life.born = clock_seconds();
            if (away_known && clock_ok && !life.dead && grow_day(&grow, (uint16_t)(clock_seconds() / 86400u))) {
                DIAG("[pet] day %u\n", grow.days);
                earn(EARN_DAY);
                save_now = true;
            }
            if (!away_known && clock_ok) {
                const int32_t gone = last_seen ? (int32_t)(clock_seconds() - last_seen) - (int32_t)(now / 1000u) : 0;
                away_known = save_now = true;
                last_seen = 0;
                if (gone >= 60 && !life.dead) {
                    longed = pet_away(&pet, (uint32_t)gone / 60u);
                    life_away(&life, (uint32_t)gone / 60u);
                    DIAG("[pet] was off for %ld minutes\n", (long)(gone / 60));
                }
            }
            if (seconds % 5u == 0 && !rec_active())
                DIAG("[nuggetpet] screen %d leds %d audio %d on %d full %u fun %u rest %u love %u note %u asleep %u vol %u mute %u remembered %d saves %lu battery %d%% %d mV charging %d music %d gaps %u\n",
                     screen_ok, leds_ok, audio_ok, screen, pet.full, pet.fun, pet.rest, pet.love, pet.next_note,
                     pet.asleep, pet.volume, pet.muted, remembered, (unsigned long)saves, battery, cell_mv, charging, music_on(), music_gaps());
        }
        if (!rec_active() && talk != TALK_LISTEN && now - battery_at >= 5000u) { battery_at = now; read_battery(); }
        if (react != R_NONE && now - react_at >= react_ms) react = R_NONE;
        if (her_next && (int32_t)(now - her_next) >= 0) {
            her_next = 0;
            if (screen == ON_PET && talk == TALK_OFF && !pet.asleep && !life.dead) { start_react(R_HUG, 2200, now); const uint32_t said = say_random(SAY_LOVE); if (said > react_ms) react_ms = said; }
        }

        bool redraw = false;
        if (battery_dead && !rec_active()) {
            if (switch_off_empty()) { saved = pet; alarm_saved = alarm_set; life_saved = life; days_saved = grow.days; points_saved = level.points; steps_saved = steps.total; goal_saved = steps.goal; saves++; }
            screen = ON_PET;
            redraw = true;
            light = -1;
            press_at = to_ms_since_boot(get_absolute_time());
            pressed = 0;
            red_tap = false;
        }
        if (battery_low && !battery_told && react == R_NONE && talk == TALK_OFF && (screen == ON_PET || screen == ON_SETTINGS || screen == ON_RADIO)) {
            battery_told = true;
            save_now = true;
            screen = ON_LOW;
            low_at = now;
            pressed = 0;
            red_tap = false;
            draw_low(false);
        }
        static unsigned letter_next;
        if (ring_now) {
            save_now = true;
            ring_begin(now, false);
            pressed = 0;
            red_tap = false;
        }
        if (letter_waiting && react == R_NONE && talk == TALK_OFF && (screen == ON_PET || screen == ON_SETTINGS)) {
            letter_waiting = false;
            save_now = save_now || screen == ON_SETTINGS;
            screen = ON_LETTER;
            pressed = 0;                                      /* that press was for the other screen */
            red_tap = false;
            press_at = now;
            letter_next = draw_letter();
            if (!pet.asleep) SAY(SAY_LOVE, snd_love);         /* quietly while she sleeps */
        }
        if (alarm_from_phone() || alarm_unsaved) {
            alarm_unsaved = false;
            save_now = true;
            if (screen == ON_ALARM_SET && screen_ok) draw_alarm_set();
            if (screen == ON_SETTINGS && screen_ok) draw_row(ROW_ALARM);
        }
        if (light_told) {
            light_told = false;
            save_now = true;
            if (screen == ON_SETTINGS && screen_ok) draw_row(ROW_LIGHTS);
        }
        if ((remote_pet || remote_play) && screen != ON_ALARM && screen != ON_LETTER && screen != ON_NOTE) {
            voice_stop();
            talk_stop();
            press_at = now;
            if (remote_play && game_ready()) {
                play_game();
                second_at = press_at = to_ms_since_boot(get_absolute_time());
                light = -1;
                screen = ON_WELCOME;                          /* long over, so the pet screen comes next */
                continue;
            }
            if (screen != ON_PET) { screen = ON_PET; redraw = save_now = true; }
            if (remote_pet) pressed = (uint8_t)FWOG_BTN_BIT(remote_pet - 1u);
        }
        remote_pet = 0;
        remote_play = false;
        switch (screen) {
        case ON_WELCOME:
            if (!opening_said && now - start >= JINGLE_MS + 60u) { opening_said = true; SAY(SAY_HELLO, snd_hello); }
            /* Not by gray: it is what switches the board on, so it is still held down now. */
            if ((pressed & (uint8_t)~FWOG_BTN_BIT(FWOG_BTN_GRAY)) || red_tap || now - start >= OPENING_MS) { screen = ON_PET; redraw = true; }
            break;
        case ON_PET: {
            if (red_tap) { talk_stop(); screen = ON_SETTINGS; redraw = true; break; }
            static uint32_t star_at;                             /* a press meant for something else does not count */
            if (!life.dead) star_at = 0;
            else {
                if (!star_at) { star_at = now | 1u; redraw = true; }
                if (now - star_at >= 2000u && (pressed & FWOG_BTN_BIT(FWOG_BTN_GREEN))) {
                    life_again(&life, &pet, clock_ok ? clock_seconds() : 0);
                    grow = (grow_t){ 0 };
                    level = (level_t){ 0 };
                    grew = leveled = false;
                    level_shown = 1;
                    DIAG("[pet] a new one\n");
                    redraw = save_now = true;
                    needy_at = now;
                    start_react(R_WAKE, 900, now);
                    SAY(SAY_HELLO, snd_hello);
                }
                break;
            }
            if (evolve_at) {
                press_at = now;                                  /* the screen stays bright */
                if (now - evolve_at < EVOLVE_MS) break;
                evolve_at = 0;
                if (evolve_only_shown) break;
                grew_at = now | 1u;
                start_react(R_PLAY, MISSED_MS, now);
                SAY(SAY_LOVE, snd_love);
                break;
            }
            if (evolve_ask) {
                evolve_ask = false;
                static int show;
                if (!pet.asleep && react == R_NONE && talk == TALK_OFF) { evolve_begin(1 + show, true, now); show ^= 1; break; }
            }
            if (up_at) {
                press_at = now;
                const uint32_t up = now - up_at;
                if (up_gift && !up_opened && up >= UP_OPENS) { up_opened = true; play(snd_gift, sizeof snd_gift / sizeof snd_gift[0]); }
                if (up < (up_gift ? UP_GIFT_MS : UP_MS) && !(pressed && up > 700u)) break;
                up_at = 0;
                if (up_only_shown || !up_gift) break;
                life.wear = (uint8_t)up_gift;                    /* it keeps the new one on */
                save_now = true;
                SAY(SAY_LOVE, snd_love);
#if PHOTOS
                for (int i = 0; i < PHOTOS; i++)
                    if (photos[i].look == up_gift) { photo_at = i; photo_back = ON_PET; photo_turn = 0; photo_new = true; screen = ON_PHOTO; if (screen_ok) draw_photo(true); break; }
#endif
                break;
            }
            if (up_ask) {
                up_ask = false;
                static int show;
                if (!pet.asleep && react == R_NONE && talk == TALK_OFF) { show = show % (OUTFITS - 1) + 1; up_begin(outfit_level(show), show, true, now); break; }
            }
            /* Any press comes first, and so does the radio. */
            if (react == R_MOMENT && (pressed || blue_armed || want_talk || music_on() || pet.asleep || life.sick)) react = R_NONE;
            if (moment_ask) {
                moment_ask = false;
                static int show;
                if (!pet.asleep && react == R_NONE && talk == TALK_OFF) { show = show % (MOMENTS - 1) + 1; moment_begin((moment_t)show, true, now); break; }
            }
            if (talk == TALK_OFF && want_talk && mic_ok && !pet.asleep) { blue_armed = false; talk_begin(now); }
            if (talk == TALK_LISTEN) {
                talk_listen(now);
                if (!blue_held || heard_blocks >= TALK_BLOCKS) talk_answer(now);
                break;
            }
            if (talk == TALK_SPEAK) {
                if (now - talk_at < heard_size / 8u + 150u) break;
                talk = TALK_OFF;
                start_react(R_HUG, 1200, now);               /* hearts */
            }
            if (grew && !walk_going(&walk, now) && react == R_NONE && !pet.asleep && !missed_at) {
                evolve_begin(level_age(&level), false, now);
                grew = false;
                leveled = outfit_new(level_shown, level_now(&level)) != OUTFIT_NONE;     /* one it got on the way */
                if (!leveled) level_shown = level_now(&level);
                break;
            }
            if (leveled && !grew && !walk_going(&walk, now) && react == R_NONE && !pet.asleep && !missed_at && !better_at) {
                leveled = false;
                up_begin(level_now(&level), outfit_new(level_shown, level_now(&level)), false, now);
                level_shown = level_now(&level);
                break;
            }
            if (goal_told && !walk_going(&walk, now) && react == R_NONE && !pet.asleep && !missed_at && !better_at) {
                goal_told = false;
                start_react(R_HUG, 2600, now);
                SAY(SAY_LOVE, snd_love);
                break;
            }
            if (longed && react == R_NONE && !pet.asleep) {
                longed = false;
                missed_at = now | 1u;
                start_react(R_HUG, MISSED_MS, now);
                SAY(SAY_LOVE, snd_love);
                break;
            }
            if (react == R_NONE && pet.love >= PET_LOVE_FULL) {
                const int note = pet_take_note(&pet);
                screen = ON_NOTE;
                save_now = true;
                if (screen_ok) draw_note_screen(note);
                SAY(SAY_LOVE, snd_love);
                break;
            }
            if (react == R_NONE || now - react_at >= 1500u) {     /* a long sentence can be interrupted */
                if (pressed & FWOG_BTN_BIT(FWOG_BTN_GRAY))        care(DO_SLEEP, now);
                else if (pressed & FWOG_BTN_BIT(FWOG_BTN_YELLOW)) care(DO_FEED, now);
                else if (pressed & FWOG_BTN_BIT(FWOG_BTN_GREEN))  care(DO_HUG, now);
                else if (pressed & FWOG_BTN_BIT(FWOG_BTN_BLUE))   care(DO_PLAY, now);
            }
            if (moved && motion_step(&motion, pull, now) && !walk_going(&walk, now) && (react == R_NONE || (react != R_DIZZY && now - react_at >= 1500u))) {
                press_at = now;
                DIAG("[motion] shaken\n");
                walk_stop(&walk);
                pet_shake(&pet);
                start_react(R_DIZZY, 3200, now);
                SAY(SAY_NO, snd_no);
            }
            const mood_t mood = pet_mood(&pet);
            if ((mood != MOOD_HUNGRY && mood != MOOD_SULKY && !life.sick) || mood == MOOD_ASLEEP) needy_at = now;
            else if (now - needy_at >= 600000u) { needy_at = now; SAY(SAY_NEEDY, snd_needy); }
            /* Now and then she says something by herself. */
            static uint32_t chat_at;
            if (pressed || mood == MOOD_ASLEEP || !chat_at) chat_at = now + 60000u + dice % 90000u;
            else if ((int32_t)(now - chat_at) >= 0) {
                chat_at = 0;
                if (react == R_NONE && (!audio_ok || i2s_audio_is_idle())) say_random(-1);
            }
            static uint32_t moment_at;
            if (!moment_at) moment_at = (now + moment_wait(roll())) | 1u;
            else if ((pressed || react != R_NONE || talk != TALK_OFF) && (int32_t)(moment_at - now) < 20000) moment_at = (now + 20000u) | 1u;
            else if ((int32_t)(now - moment_at) >= 0) {
                moment_at = 0;
                if ((mood == MOOD_HAPPY || mood == MOOD_SLEEPY) && !life.sick && !music_on() && !snooze_at && !walk_going(&walk, now) &&
                    !missed_at && !better_at && !grew_at && !full_at && (!audio_ok || i2s_audio_is_idle()))
                    moment_begin(moment_pick(clock_ok, today.hour, sky_at && (int32_t)(now - sky_at) <= 200000 ? sky_kind : 0u, gift_day != day_now(), moment_last, roll()), false, now);
            }
            redraw = redraw || night != (bool)pet.asleep || part != part_shown;
            break;
        }
        case ON_SETTINGS: {
            const pet_t was = pet;
            const uint8_t GREEN = FWOG_BTN_BIT(FWOG_BTN_GREEN);
            if (red_tap) { screen = ON_PET; redraw = true; save_now = true; break; }
            if (radio_new) { radio_new = false; if (screen_ok) draw_row(ROW_RADIO); }
            if (pressed & FWOG_BTN_BIT(FWOG_BTN_YELLOW)) { row_move(-1); break; }
            if (pressed & FWOG_BTN_BIT(FWOG_BTN_BLUE))   { row_move(1); break; }
            if ((pressed & FWOG_BTN_BIT(FWOG_BTN_GRAY)) && row_at != ROW_VOLUME) { group_next(); break; }
            if (row_at == ROW_VOLUME) {
                if (pressed & FWOG_BTN_BIT(FWOG_BTN_GRAY)) { if (pet.muted) pet.volume = 0; else if (pet.volume > 0) pet.volume--; pet.muted = 0; }
                if (pressed & GREEN)                       { pet.muted = 0; if (pet.volume < 10) pet.volume++; }
                if (was.volume != pet.volume || was.muted != pet.muted) {
                    if (screen_ok) draw_row(ROW_VOLUME);
                    if (audio_ok && pet.volume == 0) i2s_audio_stop();
                    PLAY(snd_beep);
                }
                break;
            }
            if (!(pressed & GREEN)) break;
            switch (row_at) {
            case ROW_RADIO: screen = ON_RADIO;     radio_new = false; save_now = true; if (screen_ok) draw_radio_screen(); break;
            case ROW_ALARM: screen = ON_ALARM_SET; save_now = true; if (screen_ok) draw_alarm_set_screen(); break;
            case ROW_KNOWN: screen = ON_KNOWN;     save_now = true; known_tell = 0; if (audio_ok) i2s_audio_stop(); if (screen_ok) draw_known_screen(); break;
            case ROW_STEPS: screen = ON_STEPS;     save_now = true; if (screen_ok) draw_steps_screen(); break;
            case ROW_STATS: screen = ON_STATS;     save_now = true; stats_page = 0; if (screen_ok) draw_stats(true); break;
            case ROW_GAME:
                if (!game_ready()) break;
                play_game();
                second_at = press_at = to_ms_since_boot(get_absolute_time());
                light = -1;
                redraw = true;
                break;
            case ROW_VOICE:
                if (audio_ok) i2s_audio_stop();
                screen = ON_VOICE;
                save_now = true;
                sure_at = 0;
                voice = rec_count() ? rec_count() - 1 : 0;
                if (screen_ok) draw_voice_screen();
                break;
            case ROW_LIGHTS:
                pet.light = (pet.light + 1u) % (sizeof LIGHTS - 1u);
                status_new = now;
                save_now = true;
                if (screen_ok) draw_row(ROW_LIGHTS);
                break;
            case ROW_WHO:
                pet.nugget = !pet.nugget;
                redraw = true;
                SAY(SAY_HELLO, snd_hello);                    /* says hello in its own voice */
                break;
            case ROW_WEAR:
                screen = ON_WEAR;
                save_now = true;
                wear_at = wearing();
                wear_since = now;
                if (screen_ok) draw_wear_screen();
                break;
#if PHOTOS
            case ROW_PHOTO: photo_turn = 0; photo_new = true; screen = ON_PHOTO; save_now = true; photo_back = ON_SETTINGS; photo_at = 0; if (screen_ok) draw_photo(true); break;
#endif
            case ROW_LANGUAGE:
                pet.english = !pet.english;
                redraw = true;
                PLAY(snd_beep);
                break;
            }
            break;
        }
        case ON_RADIO:
            if (red_tap) { screen = ON_SETTINGS; redraw = true; break; }
            if (pressed & FWOG_BTN_BIT(FWOG_BTN_GREEN)) radio_press(radio_does > 0 && radio_does != 99 ? TUNE_OFF : TUNE_ON, now);
            else if (pressed & FWOG_BTN_BIT(FWOG_BTN_BLUE)) radio_press(TUNE_NEXT, now);
            else if (pressed & FWOG_BTN_BIT(FWOG_BTN_YELLOW)) radio_press(TUNE_PREVIOUS, now);
            else if (pressed & FWOG_BTN_BIT(FWOG_BTN_GRAY)) radio_press(TUNE_RANDOM, now);
            if (radio_new && screen_ok) draw_radio();
            radio_new = false;
            break;
        case ON_WEAR: {
            if (red_tap) { screen = ON_SETTINGS; redraw = save_now = true; break; }
            const int step = pressed & FWOG_BTN_BIT(FWOG_BTN_BLUE) ? 1 : pressed & FWOG_BTN_BIT(FWOG_BTN_YELLOW) ? -1 : 0;
            if (step) {
                wear_at = outfit_next(wear_at, step);
                wear_since = now;
                if (screen_ok) { draw_wear_title(); draw_wear_buttons(); }
            } else if ((pressed & FWOG_BTN_BIT(FWOG_BTN_GREEN)) && has_it(wear_at) && life.wear != wear_at) {
                life.wear = (uint8_t)wear_at;                /* only now, not by looking */
                wear_since = now;
                save_now = true;
                PLAY(snd_beep);
                if (screen_ok) draw_wear_buttons();
            } else if ((pressed & FWOG_BTN_BIT(FWOG_BTN_GRAY)) && wear_photo() >= 0) {
                photo_at = wear_photo();
                photo_back = ON_WEAR;
                photo_turn = 0; photo_new = true; screen = ON_PHOTO;
                if (screen_ok) draw_photo(true);
            }
            break;
        }
        case ON_PHOTO:
#if PHOTOS
            photo_tilt(now, moved, pull);
            if (pressed & (FWOG_BTN_BIT(FWOG_BTN_BLUE) | FWOG_BTN_BIT(FWOG_BTN_YELLOW))) {
                film_stop();
                film_frame = 0;
                photo_at = (photo_at + (pressed & FWOG_BTN_BIT(FWOG_BTN_BLUE) ? 1 : PHOTOS - 1)) % PHOTOS;
                if (screen_ok) draw_photo(true);
                break;
            }
            if ((pressed & FWOG_BTN_BIT(FWOG_BTN_GREEN)) && photos[photo_at].film) {     /* once more */
                film_stop();
                film_seen = -1;
            }
            else if (!pressed && !red_tap) { film_step(now); break; }
            else film_stop();
            if (film_seen < 0) break;
            film_seen = -1;
            film_frame = 0;
#endif
            if (!pressed && !red_tap) break;
            screen = photo_back;
            if (screen == ON_WEAR) { if (screen_ok) draw_wear_screen(); }
            else redraw = true;
            break;
        case ON_KNOWN:
            if (red_tap) { talk_stop(); screen = ON_SETTINGS; redraw = true; break; }
            known_step(pressed, now);
            break;
        case ON_STEPS: {
            static uint16_t shown_steps, shown_day;
            if (red_tap) { screen = ON_SETTINGS; redraw = save_now = true; break; }
            const bool change = (pressed & FWOG_BTN_BIT(FWOG_BTN_GREEN)) != 0;
            if (change) { steps_next_goal(&steps); PLAY(snd_beep); }
            if (screen_ok && (change || shown_steps != steps.today || shown_day != steps.day)) { shown_steps = steps.today; shown_day = steps.day; draw_steps(); }
            break;
        }
        case ON_STATS: {
            if (red_tap) { screen = ON_SETTINGS; redraw = true; break; }
            const int was = stats_page;
            if (pressed & FWOG_BTN_BIT(FWOG_BTN_BLUE)) stats_page = (stats_page + 1) % STATS_PAGES;
            else if (pressed & FWOG_BTN_BIT(FWOG_BTN_YELLOW)) stats_page = (stats_page + STATS_PAGES - 1) % STATS_PAGES;
            if (screen_ok && (was != stats_page || stats_new)) draw_stats(was != stats_page);
            break;
        }
        case ON_ALARM_SET: {
            const uint8_t GRAY = FWOG_BTN_BIT(FWOG_BTN_GRAY), YELLOW = FWOG_BTN_BIT(FWOG_BTN_YELLOW);
            static uint32_t again_at;
            uint8_t step = pressed & (GRAY | YELLOW);
            if (step) again_at = now + 500u;                  /* held down: keeps counting */
            else if ((power.buttons.down & (GRAY | YELLOW)) && (int32_t)(now - again_at) >= 0) {
                step = power.buttons.down & (GRAY | YELLOW);
                again_at = now + 120u;
                press_at = now;
            }
            if (red_tap) { screen = ON_SETTINGS; redraw = save_now = true; break; }
            if (pressed & FWOG_BTN_BIT(FWOG_BTN_BLUE)) { ring_begin(now, true); break; }
            if (step) { alarm_step(&alarm_set, (step & GRAY) != 0, (step & YELLOW) != 0); alarm_set.on = 1; }
            if (pressed & FWOG_BTN_BIT(FWOG_BTN_GREEN)) { alarm_set.on = !alarm_set.on; PLAY(snd_beep); }
            if (step || (pressed & FWOG_BTN_BIT(FWOG_BTN_GREEN))) {
                alarm_restart();
                snooze_at = 0;
                rings = 0;
                if (screen_ok) draw_alarm_set();
            }
            break;
        }
        case ON_ALARM:
            press_at = now;                                   /* bright */
            if (red_tap) ring_end(now, false);
            else if (pressed || now - ring_at >= RING_MS) ring_end(now, true);
            else { if (!power.armed) ring_sound(); break; }
            if (screen == ON_PET) redraw = true;
            else if (screen_ok) draw_alarm_set_screen();
            break;
        case ON_VOICE: {
            static int drew_status;
            static uint32_t drew_seconds, level_at;
            const bool busy = rec_active() || playing;
            bool change = false;
            press_at = now;                                   /* keep the screen bright */
            if (rec_active()) { voice_listen(now); change = !rec_active(); }
            if (playing && i2s_audio_is_idle()) { playing = false; change = true; }
            if (sure_at && now - sure_at > 3000u) sure_at = 0;
            if (red_tap) {
                voice_stop();
                screen = ON_SETTINGS;
                redraw = true;
                break;
            }
            if (busy && (pressed & (FWOG_BTN_BIT(FWOG_BTN_GREEN) | FWOG_BTN_BIT(FWOG_BTN_BLUE)))) {
                voice_stop();
                change = true;
            } else if (!busy && (pressed & FWOG_BTN_BIT(FWOG_BTN_GREEN))) {
                sure_at = 0;
                if (mic_ok && rec_begin()) { skip = 8; missed = 0; change = true; }
            } else if (!busy && (pressed & FWOG_BTN_BIT(FWOG_BTN_BLUE))) {
                uint32_t n = 0;
                const int16_t *sound = rec_get(voice, &n);
                sure_at = 0;
                if (audio_ok && sound) {
                    i2s_audio_stop();
                    i2s_audio_set_volume(pet.muted ? 0 : pet.volume);
                    playing = i2s_audio_start(sound, n, true, false);
                    play_at = now;
                    change = true;
                }
            } else if (!busy && rec_count() && (pressed & FWOG_BTN_BIT(FWOG_BTN_YELLOW))) {
                voice = (voice + 1) % rec_count();
                sure_at = 0;
                change = true;
            } else if (!busy && rec_count() && (pressed & FWOG_BTN_BIT(FWOG_BTN_GRAY))) {
                if (!sure_at) sure_at = now ? now : 1u;
                else {
                    sure_at = 0;
                    rec_delete(voice);
                    if (voice >= rec_count()) voice = rec_count() ? rec_count() - 1 : 0;
                    DIAG("[voice] deleted, count %d\n", rec_count());
                    change = true;
                }
            }
            if (!rec_active() && !playing && !change) rec_clean();
            const uint32_t seconds = playing ? (now - play_at) / 1000u : voice_seconds();
            if (!screen_ok) break;
            if (change || drew_status != voice_status()) { drew_status = voice_status(); draw_voice(); drew_seconds = seconds; }
            else if (drew_seconds != seconds) { drew_seconds = seconds; draw_big_time(seconds); }
            else if (rec_active() && now - level_at >= 60u) { level_at = now; draw_level(rec_level()); }
            break;
        }
        case ON_LETTER:
            if (!pressed && !red_tap) break;
            if (letter_next) { letter_at = letter_next; letter_next = draw_letter(); break; }
            letter_done = letter_id;
            letter_seen(letter_id);
            screen = ON_PET;
            redraw = true;
            break;
        case ON_LOW:
            if (pressed || red_tap || now - low_at >= 10000u) { screen = ON_PET; redraw = true; }
            break;
        case ON_NOTE:
            if (pressed || red_tap) { screen = ON_PET; redraw = true; }
            break;
        }

        stats_spent(screen == ON_STATS ? SPENT_DRAWING : SPENT_REST, time_us_32());
        if (screen_ok) {
            if (redraw) {
                night = pet.asleep;
                part_shown = part;
                if (screen == ON_PET) draw_pet_screen(); else draw_settings_screen();
                shown = pet;
            }
            if (screen == ON_WELCOME && now - frame_at >= 40u) { frame_at = now; draw_opening(now); }
            if (screen == ON_WEAR && now - frame_at >= 40u) { frame_at = now; draw_wear(now); }
            if (screen == ON_ALARM && now - frame_at >= 40u) { frame_at = now; draw_scene(now); }
            if (screen == ON_PET && talk != TALK_LISTEN && now - frame_at >= 40u) {
                frame_at = now;
                if (life.dead) draw_star(now, grow.days);
                else if (evolve_at) draw_evolve(now);
                else if (up_at) draw_up(now);
                else draw_scene(now);
                if (shown.love != pet.love) draw_hearts();
                if (shown.full != pet.full || shown.fun != pet.fun || shown.rest != pet.rest) draw_meters();
                shown = pet;
            }
            if (shown_battery != battery || shown_charging != charging) {
                shown_battery = battery;
                shown_charging = charging;
                if (screen == ON_PET) draw_pet_battery();
                if (screen == ON_SETTINGS) draw_settings_battery();
            }
            const int want = pet.asleep && screen != ON_LETTER ? 60 : now - press_at > 120000u ? (walk_going(&walk, now) ? 20 : 90) : 255;    /* save the battery */
            if (want != light) board_backlight((uint8_t)(light = want));
        }

        stats_spent(SPENT_DRAWING, time_us_32());

        /* The switch-off countdown borrows the LEDs while red is held. */
        if (leds_ok && !power.armed && now - led_at >= 20u) {
            led_at = now;
            if (screen == ON_WELCOME) opening_leds(now); else draw_leds(now);
        }

        /* Save once a minute, after settings and notes, and just before switching off. */
        const bool leaving = power.progress >= 40u;
        static bool left;                                    /* saved for this one, also when only the time is new */
        if (!leaving) left = false;
        const bool time_due = away_known && clock_ok && ((leaving && !left) || now - saved_at >= 1800000u);
        if (leaving && screen == ON_VOICE) voice_stop();
        if (leaving) talk_stop();
#if PHOTOS
        if (leaving || screen != ON_PHOTO) film_stop();
        if (screen != ON_PHOTO) { film_seen = -1; film_frame = 0; }
#endif
        if (leaving && audio_ok) i2s_audio_stop();
        if (leaving && !rec_active()) learn_save();
        if (!rec_active() && talk == TALK_OFF && (memcmp(&saved, &pet, sizeof pet) != 0 || memcmp(&alarm_saved, &alarm_set, sizeof alarm_set) != 0 || time_due || life_changed(&life_saved) || days_saved != grow.days || points_saved != level.points || goal_saved != steps.goal || (steps_saved != steps.total && (leaving || save_now || now - saved_at >= 300000u))) && (save_now || leaving || now - saved_at >= 60000u) &&
            (!audio_ok || i2s_audio_is_idle())) {
            save_now = false;
            left = leaving;
            saved_at = now;
            if (save_store(&pet, &alarm_set, seen_now(), &life, &grow, &level, &steps)) { saved = pet; alarm_saved = alarm_set; life_saved = life; days_saved = grow.days; points_saved = level.points; steps_saved = steps.total; goal_saved = steps.goal; saves++; }
            else DIAG("[nuggetpet] save failed\n");
        }
        stats_spent(SPENT_REST, time_us_32());
        sleep_ms(2);
        stats_spent(SPENT_IDLE, time_us_32());
    }
}
