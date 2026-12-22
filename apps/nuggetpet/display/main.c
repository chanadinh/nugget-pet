/* Nugget pet: a little pet that lives on the FREE-WILi OG. Display side.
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
#include "clip.h"
#include "font.h"
#include "fwog_display.h"
#include "hardware/pio.h"
#include "note_link.h"
#include "hardware/uart.h"
#include "pet.h"
#include "pico/stdlib.h"
#include "rec.h"
#include "save.h"
#include "sensors/mcp7940.h"
#include "voice.h"
#include "nugget.h"
#include "music.h"
#include "motion.h"
#include "game.h"

FWOG_POWER_DEFAULT();

#define RGB(r, g, b) ((uint16_t)(((r) >> 3) << 11 | ((g) >> 2) << 5 | (b) >> 3))
#define WHITE RGB(255, 255, 255)
#define INK   RGB(50, 20, 10)

typedef enum { ON_WELCOME, ON_PET, ON_SETTINGS, ON_MORE, ON_NOTE, ON_VOICE, ON_LETTER, ON_EXTRA, ON_ALARM_SET, ON_ALARM, ON_RADIO = SCREEN_GAME + 1 } screen_t;

static pet_t pet;
static screen_t screen = ON_WELCOME;
static bool screen_ok, leds_ok, audio_ok;
static alarm_t alarm_set = { 0, 7, 0, 0 };
static bool night;                       /* colours currently on screen */

/* Pink for her, gold for the nugget. */
static uint16_t accent(void) { return pet.nugget ? RGB(255, 196, 60) : RGB(255, 130, 180); }
static uint16_t dim(void)    { return pet.nugget ? RGB(94, 68, 40) : RGB(96, 48, 86); }

static uint16_t wall(void)  { return night ? RGB(16, 16, 44) : RGB(62, 24, 60); }
static uint16_t ground(void) { return night ? RGB(28, 28, 66) : RGB(92, 40, 80); }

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
TUNE(snd_love)  = { {523, 130}, {659, 130}, {784, 130}, {1047, 220}, {784, 130}, {1047, 460} };
/* The alarm: a music box, four phrases. */
TUNE(ring_1) = { {523, 170}, {659, 170}, {784, 170}, {1047, 340}, {784, 170}, {0, 250} };
TUNE(ring_2) = { {587, 170}, {698, 170}, {880, 170}, {1175, 340}, {880, 170}, {0, 250} };
TUNE(ring_3) = { {659, 170}, {784, 170}, {988, 170}, {1319, 340}, {1175, 170}, {0, 250} };
TUNE(ring_4) = { {1047, 170}, {988, 170}, {784, 170}, {1047, 500}, {0, 250} };
#define PLAY(name) play(name, sizeof name / sizeof name[0])

#define SAMPLE_RATE 8000u
static int16_t pcm[SAMPLE_RATE * 13u / 10u];         /* 1.3 seconds */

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

/* Her own voice if there is a clip for this, taking turns; otherwise the tune. */
static uint32_t say_or(say_t what, const note_t *notes, unsigned count) {
    if (pet.nugget) return chirp(what);
    static uint8_t turn[SAY_COUNT];
    if (!voice_count[what]) {                          /* no clips: the made-up chirps, or the tune */
        if (nugget_count[what]) return chirp(what);
        play(notes, count);
        return 0;
    }
    const clip_t *c = &voice_clip[what][turn[what]];
    turn[what] = (uint8_t)((turn[what] + 1u) % voice_count[what]);
    return speak(c);
}

/* Any clip of `also` or the random pool, but none of the last few again. */
static uint32_t say_random(int also) {
    if (pet.nugget) return chirp(also >= 0 && roll() % 2u ? (say_t)also : SAY_RANDOM);
    static const clip_t *recent[6];
    static unsigned at;
    const unsigned own = also < 0 ? 0u : voice_count[also], pool = voice_count[SAY_RANDOM];
    if (!own && !pool) return chirp(SAY_RANDOM);
    const clip_t *c = NULL;
    for (int tries = 0; tries < 20; tries++) {
        const bool from_own = own && (!pool || roll() % 2u);          /* half of the time its own clips */
        c = from_own ? &voice_clip[also][roll() % own] : &voice_clip[SAY_RANDOM][roll() % pool];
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

static unsigned alpha_at(const art_t *p, unsigned i) {
    return i & 1u ? p->alpha[i >> 1] >> 4 : p->alpha[i >> 1] & 15u;
}

/* Straight to the screen, on a plain background. */
static void put(int id, unsigned x, unsigned y, uint16_t fg, uint16_t bg) {
    static uint16_t row[ST7789_W];
    if (pet.english && id >= ART_L_SLEEP && id < ART_E_SLEEP) id += ART_E_SLEEP - ART_L_SLEEP;
    if (pet.nugget && id >= ART_FACE_HAPPY && id < ART_NUG_HAPPY) id += ART_NUG_HAPPY - ART_FACE_HAPPY;
    const art_t *p = &art[id];
    for (unsigned j = 0; j < p->h; j++) {
        for (unsigned i = 0; i < p->w; i++) {
            const unsigned k = j * p->w + i;
            row[i] = blend(bg, p->index ? p->palette[p->index[k]] : fg, alpha_at(p, k));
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
        const unsigned src = (unsigned)(((uint32_t)y * sy) >> 16) * p->w;
        uint16_t *dst = &scene[(y0 + y) * SCENE_W];
        for (int x = 0; x < dw; x++) {
            if (x0 + x < 0 || x0 + x >= SCENE_W) continue;
            const unsigned k = src + (unsigned)(((uint32_t)x * sx) >> 16);
            const unsigned a = alpha_at(p, k);
            if (a) dst[x0 + x] = blend(dst[x0 + x], p->palette[p->index[k]], a);
        }
    }
}

/* The same at its own size, turned by `angle` (radians) about its middle. */
static void stamp_turned(int id, int cx, int bottom, float angle) {
    const art_t *p = &art[id];
    const int cy = bottom - p->h / 2, reach = (p->w + p->h) * 36 / 100 + 1;
    const int32_t c = (int32_t)(cosf(angle) * 65536.0f), s = (int32_t)(sinf(angle) * 65536.0f);
    for (int y = -reach; y <= reach; y++) {
        if (cy + y < 0 || cy + y >= SCENE_H) continue;
        uint16_t *dst = &scene[(cy + y) * SCENE_W];
        for (int x = -reach; x <= reach; x++) {
            if (cx + x < 0 || cx + x >= SCENE_W) continue;
            const int u = ((c * x + s * y) >> 16) + p->w / 2, v = ((c * y - s * x) >> 16) + p->h / 2;
            if (u < 0 || u >= p->w || v < 0 || v >= p->h) continue;
            const unsigned k = (unsigned)(v * p->w + u), a = alpha_at(p, k);
            if (a) dst[cx + x] = blend(dst[cx + x], p->palette[p->index[k]], a);
        }
    }
}

static void stamp1(int id, int cx, int bottom) { stamp(id, cx, bottom, art[id].w, art[id].h); }

static void shadow(int cx, int half) {
    const uint16_t c = night ? RGB(18, 18, 48) : RGB(66, 26, 60);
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

/* Outside, from the thermometer: Celsius in Vietnamese, Fahrenheit in English. */
static int outside_tenths;
static uint8_t outside_humidity;
static uint32_t outside_at;                 /* 0: nothing heard */

static void draw_outside(void) {
    if (!outside_at || to_ms_since_boot(get_absolute_time()) - outside_at > 20000u) return;
    char s[16];
    const int t = pet.english ? outside_tenths * 9 / 5 + 320 : outside_tenths;
    snprintf(s, sizeof s, "%d°%c", (t + (t < 0 ? -5 : 5)) / 10, pet.english ? 'F' : 'C');
    scene_text(250, 75, s, RGB(130, 215, 255));
    if (outside_humidity > 100u) return;
    snprintf(s, sizeof s, "%u%%", outside_humidity);
    scene_text(250, 100, s, RGB(130, 215, 255));
}

static void draw_clock(void) {
    draw_outside();
    if (!clock_ok) return;
    char s[16];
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
typedef enum { R_NONE, R_EAT, R_HUG, R_PLAY, R_NO, R_TIRED, R_WAKE, R_DIZZY } react_t;
static react_t react;
static uint32_t react_at, react_ms;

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

static motion_t motion;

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
#define BAND 25                          /* the song's strip at the bottom of the scene */

/* What is playing, along the bottom; it runs past when it is long. */
static void draw_song(uint32_t now) {
    const char *s = song[0] ? song : station;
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

static void draw_scene(uint32_t now) {
    const uint16_t w = wall(), g = ground();
    for (unsigned i = 0; i < SCENE_W * GROUND_Y; i++) scene[i] = w;
    for (unsigned i = SCENE_W * GROUND_Y; i < SCENE_W * SCENE_H; i++) scene[i] = g;
    if (!pet.asleep && talk != TALK_LISTEN) draw_clock();

    const uint32_t t = now - react_at;
    const mood_t mood = pet_mood(&pet);
    int face = ART_FACE_HAPPY, x = 128, lift = 0;
    float breath = 0.014f * sinf((float)(now % 100000u) / (mood == MOOD_ASLEEP ? 620.0f : 330.0f));

    switch (mood) {
    case MOOD_HAPPY:  face = now % 3700u < 160u ? ART_FACE_BLINK : ART_FACE_HAPPY; break;
    case MOOD_HUNGRY: face = ART_FACE_HUNGRY; break;
    case MOOD_SULKY:  face = ART_FACE_SULKY;  break;
    case MOOD_SLEEPY: face = ART_FACE_SLEEPY; break;
    case MOOD_ASLEEP: face = ART_FACE_ASLEEP; break;
    }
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
                     : react == R_NONE && !pet.asleep ? motion.at * (pet.nugget ? 0.036f : 0.004f) + (sings ? 0.07f * sinf((float)(now % 100000u) / 420.0f) : 0.0f) : 0.0f;    /* the nugget rolls, she leans */

    if (talk == TALK_LISTEN) face = ART_FACE_HAPPY;
    if (talk == TALK_SPEAK) {
        const bool open = mouth_open(now);
        face = open ? ART_FACE_EAT : ART_FACE_HAPPY;
        breath = open ? 0.03f : 0.0f;
    }
    if (pet.nugget) face += ART_NUG_HAPPY - ART_FACE_HAPPY;
    if (!sings) shadow(x, 42 - lift);
    const int dw = (int)((float)art[face].w * (1.0f - breath)), dh = (int)((float)art[face].h * (1.0f + breath));
    const int head = pet.nugget ? 52 : 34;
    if (react == R_DIZZY) dizzy_stars(x, head, t, false);
    if (fabsf(turn) > 0.03f) stamp_turned(face, x, 150 - lift, turn);
    else stamp(face, x, 150 - lift, dw, dh);
    if (react == R_DIZZY) dizzy_stars(x, head, t, true);

    if (react == R_EAT) stamp1(ART_BOWL, 224, 156);
    if (sings) floaters(ART_MUSIC, now, 4);
    if (react == R_HUG) floaters(ART_HEART, t, 6);
    if (react == R_PLAY) { floaters(ART_MUSIC, t, 4); floaters(ART_STAR, t + 700u, 5); }
    if (react == R_NONE && mood == MOOD_ASLEEP)
        for (uint32_t i = 0; i < 3; i++) {
            const uint32_t age = (now + i * 900u) % 2700u;
            const int size = 8 + (int)(age * 14u / 2700u);
            stamp(ART_Z, 192 + (int)(age / 60u), 62 - (int)(age / 50u), size, size);
        }
    if (talk == TALK_LISTEN) caption(pet.english ? "Listening..." : "Đang nghe...");
    if (screen == ON_ALARM) scene_text(SCENE_W - 6, 124, pet.english ? "Time to wake up!" : "Dậy thôi nào!", WHITE);
    else if (snooze_at || pet.asleep) draw_alarm_time(now);
    else if (react == R_PLAY && !talked) {                /* until it has been tried once */
        scene_text(SCENE_W - 6, 132, pet.english ? "Hold Play to talk" : "Giữ Chơi để nói", WHITE);
    }
    if (sings) draw_song(now);
    if (pet.asleep) draw_clock();                    /* the Zs would cover it all night */

    st7789_set_window(SCENE_X, SCENE_Y, SCENE_W, SCENE_H);
    st7789_blit(scene, SCENE_W * SCENE_H);
}

/* Shown for a moment when the board is switched on. */
static void draw_welcome(void) {
    const uint16_t bg = pet.nugget ? RGB(255, 232, 170) : RGB(255, 208, 224);
    st7789_clear(bg);
    if (pet.nugget) put(ART_FACE_HAPPY, 18, 66, 0, bg);
    else put(ART_WELCOME, 6, 22, 0, bg);
    put(ART_L_HELLO, 168, 72, pet.nugget ? RGB(110, 60, 10) : RGB(120, 30, 80), bg);
    put(ART_L_HELLO_NAME, 168, 114, pet.nugget ? RGB(196, 116, 0) : RGB(226, 40, 110), bg);
    for (unsigned i = 0; i < 3; i++) put(ART_HEART, 199u + i * 28u, 164, 0, bg);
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
            px[k] = blend(wall(), p->palette[p->index[k]], alpha_at(p, k));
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
static bool charger_ok, charging;
static int battery = -1;                 /* percent, or -1 while unknown */
static int cell_mv;

static void read_battery(void) {
    bq25896_telemetry_t t;
    if (!charger_ok || !bq25896_read_all(&t) || t.vbat_mv < 2800u) { battery = -1; return; }
    charging = t.chg_stat == BQ25896_CHG_PRE_CHARGE || t.chg_stat == BQ25896_CHG_FAST_CHARGE;
    /* Charging pushes the voltage up a little; take that back out. */
    const int mv = (int)t.vbat_mv - (charging ? (int)t.ichg_ma * 15 / 100 : 0);
    cell_mv = cell_mv ? (cell_mv * 7 + mv) / 8 : mv;
    const int now_pct = battery_percent(cell_mv);
    if (t.chg_stat == BQ25896_CHG_DONE) battery = 100;
    else if (battery < 0 || abs(now_pct - battery) >= 2) battery = now_pct;       /* no flicker */
    if (charging && battery > 99) battery = 99;
}

static void draw_battery(unsigned x, unsigned y, uint16_t bg) {
    st7789_fill_rect((uint16_t)x, (uint16_t)y, 62, 16, bg);
    if (battery < 0) return;
    const uint16_t w = (uint16_t)((battery * 14 + 99) / 100);
    st7789_fill_rect((uint16_t)x, (uint16_t)(y + 3u), 18, 10, WHITE);
    st7789_fill_rect((uint16_t)(x + 18u), (uint16_t)(y + 6u), 2, 4, WHITE);
    st7789_fill_rect((uint16_t)(x + 1u), (uint16_t)(y + 4u), 16, 8, bg);
    st7789_fill_rect((uint16_t)(x + 2u), (uint16_t)(y + 5u), w, 6,
                     charging ? RGB(90, 210, 110) : battery <= 15 ? RGB(255, 70, 60) : accent());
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
    put(!pet.nugget ? ART_TITLE : pet.english ? ART_TITLE_GOLD_EN : ART_TITLE_GOLD, 6, 4, accent(), wall());
    put(ART_L_FULL, 10, 50, WHITE, wall());
    put(ART_L_FUN, 10, 88, WHITE, wall());
    put(ART_L_REST, 10, 126, WHITE, wall());
    draw_hearts();
    draw_meters();
    draw_pet_battery();
    draw_buttons(pet.asleep ? ART_L_WAKE : ART_L_SLEEP, ART_L_FEED, ART_L_HUG, ART_L_PLAY, ART_L_MENU);
}

static void draw_address(void) {
    st7789_fill_rect(0, 170, ST7789_W, FONT_HEIGHT, wall());
    const char *end = web_address + strlen(web_address);
    put_text(((int)ST7789_W - (int)text_width(web_address, end)) / 2, 170, web_address, end, accent(), wall());
}

static void draw_volume(void) {
    st7789_fill_rect(0, 62, ST7789_W, 32, wall());
    put(pet.muted ? ART_L_MUTED : ART_L_VOLUME, 85, 63, WHITE, wall());
    for (unsigned i = 0; i < 10; i++)
        st7789_fill_rect((uint16_t)(16u + i * 29u), 100, 26, 34, !pet.muted && i < pet.volume ? accent() : dim());
}

static void draw_settings_screen(void) {
    st7789_clear(wall());
    put(ART_L_SETTINGS, 10, 10, accent(), wall());
    draw_settings_battery();
    draw_volume();
    put(ART_L_OFF_HINT, 10, 142, WHITE, wall());
    draw_address();
    draw_buttons(ART_L_MORE, ART_L_QUIET, ART_L_VOICE, ART_L_LOUD, ART_L_BACK);
}

/* Second page of the settings: who is on screen, the language, and silence. */
static void say_line(int y, const char *s, uint16_t fg) { put_text(152, y, s, s + strlen(s), fg, wall()); }

static void draw_more_screen(void) {
    st7789_clear(wall());
    put(ART_L_MORE_TITLE, 10, 6, accent(), wall());
    put(ART_FACE_HAPPY, 8, pet.nugget ? 72 : 60, 0, wall());
    const bool en = pet.english;
    say_line(42, en ? "Character" : "Nhân vật", accent());
    say_line(66, pet.nugget ? (en ? "Gold nugget" : "Cục vàng") : "Hồng", WHITE);
    say_line(92, en ? "Language" : "Ngôn ngữ", accent());
    say_line(116, en ? "English" : "Tiếng Việt", WHITE);
    say_line(142, en ? "Sound" : "Âm thanh", accent());
    say_line(166, pet.muted ? (en ? "Off" : "Tắt") : (en ? "On" : "Bật"), WHITE);
    draw_buttons(ART_L_WHO, ART_L_LANG, pet.muted ? ART_L_UNMUTE : ART_L_MUTE, ART_L_MORE, ART_L_BACK);
}

/* Third page: the alarm and the game. */
static void draw_light(void) {
    static const char *const name[2][5] = { { "Tâm trạng", "Xanh", "Vàng", "Đỏ", "Tắt" }, { "Her mood", "Green", "Yellow", "Red", "Off" } };
    static const uint16_t colour[5] = { WHITE, RGB(90, 220, 110), RGB(255, 210, 60), RGB(255, 90, 90), RGB(170, 150, 170) };
    st7789_fill_rect(152, 170, ST7789_W - 152, FONT_HEIGHT, wall());
    say_line(148, pet.english ? "Lights" : "Màu đèn", accent());
    say_line(170, pet.english && pet.nugget && !pet.light ? "Its mood" : name[pet.english][pet.light], colour[pet.light]);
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
        radio_new = true;
    }
    if (!tune_from) return;
    if (now - tune_from > 2000u) { tune_from = 0; return; }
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
    radio_text(58, station[0] ? station : en ? "One moment..." : "Chờ chút nhé...", WHITE, 1);
    const char *say = "";
    switch (radio_does) {
    case RADIO_JOINING:    say = en ? "Joining Wi-Fi..." : "Đang vào Wi-Fi..."; break;
    case RADIO_CALLING:    say = en ? "Calling the station..." : "Đang gọi đài..."; break;
    case RADIO_PLAYING:    say = song[0] ? song : en ? "Playing" : "Đang phát"; break;
    case RADIO_NO_WIFI:    say = en ? "Could not join the Wi-Fi" : "Không vào được Wi-Fi"; break;
    case RADIO_NO_STATION: say = en ? "The station does not answer" : "Đài không trả lời"; break;
    case RADIO_NO_HOME:    say = en ? "Choose a Wi-Fi on the phone page first" : "Chọn Wi-Fi trên trang điện thoại trước nhé"; break;
    default: break;
    }
    radio_text(108, say, accent(), 2);
    draw_buttons(-1, ART_L_PREV, radio_does > 0 && radio_does != 99 ? ART_L_STOP : ART_L_LISTEN, ART_L_NEXT, ART_L_BACK);
}

static void draw_radio_screen(void) {
    st7789_clear(wall());
    put(ART_L_RADIO_TITLE, 10, 6, accent(), wall());
    draw_radio();
}

static void draw_extra_screen(void) {
    st7789_clear(wall());
    put(ART_L_MORE_TITLE, 10, 6, accent(), wall());
    put(pet.nugget ? ART_NUG_HAPPY : ART_FACE_HAPPY, 8, pet.nugget ? 72 : 60, 0, wall());
    const bool en = pet.english;
    char s[16];
    snprintf(s, sizeof s, "%02u:%02u", alarm_set.hour, alarm_set.min);
    say_line(42, en ? "Alarm" : "Báo thức", accent());
    say_line(63, alarm_set.on ? s : (en ? "Off" : "Tắt"), WHITE);
    say_line(95, en ? "Game" : "Trò chơi", accent());
    say_line(116, game_ready() ? (en ? "Ready" : "Sẵn sàng") : (en ? "None yet" : "Chưa có"), WHITE);
    draw_light();
    draw_buttons(ART_L_RADIO, ART_L_LIGHT, ART_L_ALARM, game_ready() ? ART_L_GAME : -1, ART_L_BACK);
}

static void centre_line(int y, const char *s, uint16_t fg) {
    st7789_fill_rect(0, (uint16_t)y, ST7789_W, FONT_HEIGHT, wall());
    const char *end = s + strlen(s);
    put_text(((int)ST7789_W - (int)text_width(s, end)) / 2, y, s, end, fg, wall());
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
static bool mic_ok, playing, motion_ok;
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
static bool     in_game;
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
static void tell_state(void) {
    static uint8_t told[STATE_SIZE];
    static uint32_t told_at;
    const uint32_t now = to_ms_since_boot(get_absolute_time());
    if (!state_due && now - told_at < 100u) return;
    if (!(uart_get_hw(FWOG_LINK_UART)->fr & UART_UARTFR_TXFE_BITS)) return;
    const uint8_t out[STATE_SIZE] = {
        MSG_STATE, remote_done, pet.full, pet.fun, pet.rest, pet.love,
        (uint8_t)((pet.asleep ? FLAG_ASLEEP : 0) | (game_ready() ? FLAG_GAME : 0) | (snooze_at ? FLAG_SNOOZE : 0) | (pet.nugget ? FLAG_NUGGET : 0)),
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
    } else if (length == 5u && m[0] == MSG_WEATHER) {
        outside_tenths = (int16_t)(m[1] | m[2] << 8);
        outside_humidity = m[3];
        outside_at = to_ms_since_boot(get_absolute_time()) | 1u;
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
    } else if (pet.asleep) {
        t = now % 4000u;
        level = t < 2000u ? t / 10u : (4000u - t) / 10u;
    }
    if (status_now && (int32_t)(now - status_at) > 30000) status_now = 0;
    const char light = pet.light ? LIGHTS[pet.light] : status_now;         /* the setting wins over the computer */
    if (light && screen != ON_ALARM && screen != ON_NOTE && screen != ON_LETTER && react != R_HUG) {
        static const uint8_t green[3] = { 0, 55, 6 }, red[3] = { 60, 0, 0 }, yellow[3] = { 55, 30, 0 }, off[3] = { 0, 0, 0 };
        c = light == 'A' ? green : light == 'B' ? red : light == 'W' ? yellow : off;
        t = now % 3000u;
        if ((int32_t)(now - status_new) < 3000) level = t % 400u < 200u ? 200u : 0u;         /* just changed: quick flashes */
        else level = 40u + (t < 1500u ? t : 3000u - t) * 120u / 1500u;             /* then it breathes */
    }
    for (unsigned i = 0; i < FWOG_LED_COUNT; i++)
        ws2812_set_color(i, (uint8_t)(c[0] * level / 200u), (uint8_t)(c[1] * level / 200u), (uint8_t)(c[2] * level / 200u));
    ws2812_process();
}

/* ------------------------------------------------------- talk-back game -- */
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
    pet_talk(&pet, earned_at && now - earned_at < 20000u);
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
    switch (pet_do(&pet, a)) {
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
static uint8_t usb_buttons(void) {
    static const char keys[] = "aygbr";
    const int c = getchar_timeout_us(0);
    if (clock_input(c)) return 0;
    if (c == 'A' || c == 'B' || c == 'W' || c == 'X' || c == 'N') status_heard((char)c);
    if (c == 't') usb_talk = !usb_talk;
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
        if (!pet.nugget && voice_count[SAY_ALARM]) SAY(SAY_ALARM, snd_hello);      /* a real "wake up" */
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
    if (alarm_from_phone()) alarm_unsaved = true;
    if (phone_pad_at && (int32_t)(now - phone_pad_at) < 200) *phone = phone_pad;
    else if (phone_pad_at && (int32_t)(now - phone_pad_at) < 10000) *phone = 0;          /* no tilting between two presses */
    return ring_now || remote_leave;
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

int main(void) {
    board_init();
    pet_new(&pet);
    const bool remembered = save_load(&pet, &alarm_set);

    screen_ok = screen_init();
    leds_ok = ws2812_init(pio0, 0u);
    audio_ok = i2s_audio_init(pio0, 2u);
    charger_ok = bq25896_start_charging();           /* also starts the voltage readings */
    mic_ok = pdm_mic_init(pio0, 1u);
    lis3dh_init();
    motion_ok = lis3dh_configure(LIS3DH_RANGE_4G);
    rec_init();
    night = pet.asleep;
    if (screen_ok) draw_welcome();
    SAY(SAY_HELLO, snd_hello);

    pet_t saved = pet, shown = pet;
    alarm_t alarm_saved = alarm_set;
    uint32_t start = to_ms_since_boot(get_absolute_time());
    uint32_t second_at = start, frame_at = start, led_at = start, saved_at = start, press_at = start, needy_at = start;
    uint32_t seconds = 0, red_at = 0, saves = 0;
    bool red_armed = false, save_now = false;
    int light = -1, shown_battery = -1;
    bool shown_charging = false;
    uint32_t battery_at = start - 3000u;             /* first reading after two seconds */

    link_up = fwog_link_uart_init(FWOG_LINK_BAUD);
    fwog_link_rx_init(&link_rx);
    if (audio_ok) music_init(heard, sizeof heard);
    while (true) {
        if (music_on() && (screen == ON_VOICE || screen == ON_ALARM || talk != TALK_OFF || rec_active())) music_stop();
        if (link_poll() && screen == ON_SETTINGS && screen_ok) draw_address();
        const uint32_t now = to_ms_since_boot(get_absolute_time());
        const fwog_power_t power = fwog_power_poll(now);     /* also switches the board off */
        const uint8_t usb = usb_buttons();
        uint8_t pressed = power.buttons.pressed | usb;
        i2s_audio_process();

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
        if (pressed || red_tap)
            DIAG("[button] board %02x usb %02x red %d screen %d mic %d room %d recordings %d\n",
                 power.buttons.pressed, usb, red_tap, screen, mic_ok, rec_room(), rec_count());

        while (now - second_at >= 1000u) {
            second_at += 1000u;
            read_clock();
            alarm_look(now);
            if (seconds % 5u == 0 && !rec_active())
                DIAG("[motion] ok %d x %d y %d z %d slide %d\n", motion_ok, (int)(motion.rest[0] / 16), (int)(motion.rest[1] / 16),
                     (int)(motion.rest[2] / 16), (int)motion.at);
            if (seconds % 5u == 0 && !rec_active())
                DIAG("[clock] ok %d 20%02u-%02u-%02u %02u:%02u:%02u day %u running %d lost power %d\n", clock_ok, today.year,
                     today.month, today.date, today.hour, today.min, today.sec, today.wkday, today.osc_running, today.pwrfail);
            if (screen == ON_PET) pet_second(&pet, ++seconds);
            if (seconds % 5u == 0 && !rec_active())
                DIAG("[nuggetpet] screen %d leds %d audio %d on %d full %u fun %u rest %u love %u note %u asleep %u vol %u mute %u remembered %d saves %lu battery %d%% %d mV charging %d music %d gaps %u\n",
                     screen_ok, leds_ok, audio_ok, screen, pet.full, pet.fun, pet.rest, pet.love, pet.next_note,
                     pet.asleep, pet.volume, pet.muted, remembered, (unsigned long)saves, battery, cell_mv, charging, music_on(), music_gaps());
        }
        if (!rec_active() && talk != TALK_LISTEN && now - battery_at >= 5000u) { battery_at = now; read_battery(); }
        if (react != R_NONE && now - react_at >= react_ms) react = R_NONE;

        bool redraw = false;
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
        }
        if (light_told) {
            light_told = false;
            save_now = true;
            if (screen == ON_EXTRA && screen_ok) draw_light();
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
            if (pressed || red_tap || now - start >= 3500u) { screen = ON_PET; redraw = true; }
            break;
        case ON_PET: {
            if (red_tap) { talk_stop(); screen = ON_SETTINGS; redraw = true; break; }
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
            static uint32_t motion_at;
            if (motion_ok && now - motion_at >= 20u) {
                motion_at = now;
                static lis3dh_sample_t raw;                     /* keeps the last one when there is nothing new */
                if (lis3dh_process(LIS3DH_MOVE_THRESHOLD_DEFAULT, &raw, NULL)) {
                    const int32_t mg[3] = { lis3dh_raw_to_mg(raw.x, LIS3DH_RANGE_4G), lis3dh_raw_to_mg(raw.y, LIS3DH_RANGE_4G),
                                            lis3dh_raw_to_mg(raw.z, LIS3DH_RANGE_4G) };
                    if (motion_step(&motion, mg, now) && (react == R_NONE || (react != R_DIZZY && now - react_at >= 1500u))) {
                        press_at = now;
                        DIAG("[motion] shaken\n");
                        pet_shake(&pet);
                        start_react(R_DIZZY, 3200, now);
                        SAY(SAY_NO, snd_no);
                    }
                }
            }
            const mood_t mood = pet_mood(&pet);
            if (mood != MOOD_HUNGRY && mood != MOOD_SULKY) needy_at = now;
            else if (now - needy_at >= 120000u) { needy_at = now; SAY(SAY_NEEDY, snd_needy); }
            /* Now and then she says something by herself. */
            static uint32_t chat_at;
            if (pressed || mood == MOOD_ASLEEP || !chat_at) chat_at = now + 60000u + dice % 90000u;
            else if ((int32_t)(now - chat_at) >= 0) {
                chat_at = 0;
                if (react == R_NONE && (!audio_ok || i2s_audio_is_idle())) say_random(-1);
            }
            redraw = redraw || night != (bool)pet.asleep;
            break;
        }
        case ON_SETTINGS: {
            const pet_t was = pet;
            if (red_tap) { screen = ON_PET; redraw = true; save_now = true; break; }
            if (pressed & FWOG_BTN_BIT(FWOG_BTN_GRAY)) {
                screen = ON_MORE;
                if (screen_ok) draw_more_screen();
                break;
            }
            if ((pressed & FWOG_BTN_BIT(FWOG_BTN_YELLOW))) { pet.muted = 0; if (pet.volume > 0) pet.volume--; }
            if ((pressed & FWOG_BTN_BIT(FWOG_BTN_BLUE)))   { pet.muted = 0; if (pet.volume < 10) pet.volume++; }
            if (was.volume != pet.volume || was.muted != pet.muted) {
                if (screen_ok) draw_volume();
                if (audio_ok && (pet.muted || pet.volume == 0)) i2s_audio_stop();
                PLAY(snd_beep);
            }
            if (pressed & FWOG_BTN_BIT(FWOG_BTN_GREEN)) {
                if (audio_ok) i2s_audio_stop();
                screen = ON_VOICE;
                save_now = true;
                sure_at = 0;
                voice = rec_count() ? rec_count() - 1 : 0;
                if (screen_ok) draw_voice_screen();
            }
            break;
        }
        case ON_MORE: {
            const pet_t was = pet;
            if (red_tap) { screen = ON_SETTINGS; redraw = true; save_now = true; break; }
            if (pressed & FWOG_BTN_BIT(FWOG_BTN_BLUE)) {
                screen = ON_EXTRA;
                if (screen_ok) draw_extra_screen();
                break;
            }
            if (pressed & FWOG_BTN_BIT(FWOG_BTN_GRAY))   pet.nugget = !pet.nugget;
            if (pressed & FWOG_BTN_BIT(FWOG_BTN_YELLOW)) pet.english = !pet.english;
            if (pressed & FWOG_BTN_BIT(FWOG_BTN_GREEN))  pet.muted = !pet.muted;
            if (memcmp(&was, &pet, sizeof pet) != 0) {
                if (screen_ok) draw_more_screen();
                if (audio_ok && pet.muted) i2s_audio_stop();
                if (was.nugget != pet.nugget) SAY(SAY_HELLO, snd_hello);          /* says hello in its own voice */
                else PLAY(snd_beep);
            }
            break;
        }
        case ON_RADIO:
            if (red_tap) { screen = ON_EXTRA; if (screen_ok) draw_extra_screen(); break; }
            if (pressed & FWOG_BTN_BIT(FWOG_BTN_GREEN)) radio_press(radio_does > 0 && radio_does != 99 ? TUNE_OFF : TUNE_ON, now);
            else if (pressed & FWOG_BTN_BIT(FWOG_BTN_BLUE)) radio_press(TUNE_NEXT, now);
            else if (pressed & FWOG_BTN_BIT(FWOG_BTN_YELLOW)) radio_press(TUNE_PREVIOUS, now);
            if (radio_new && screen_ok) draw_radio();
            radio_new = false;
            break;
        case ON_EXTRA:
            if (red_tap) { screen = ON_MORE; if (screen_ok) draw_more_screen(); break; }
            if (pressed & FWOG_BTN_BIT(FWOG_BTN_GRAY)) { screen = ON_RADIO; radio_new = false; if (screen_ok) draw_radio_screen(); break; }
            if ((pressed & FWOG_BTN_BIT(FWOG_BTN_BLUE)) && game_ready()) {
                play_game();
                const uint32_t then = to_ms_since_boot(get_absolute_time());
                second_at = press_at = then;
                light = -1;
                if (screen_ok) draw_extra_screen();
            } else if (pressed & FWOG_BTN_BIT(FWOG_BTN_GREEN)) {
                screen = ON_ALARM_SET;
                if (screen_ok) draw_alarm_set_screen();
            } else if (pressed & FWOG_BTN_BIT(FWOG_BTN_YELLOW)) {
                pet.light = (pet.light + 1u) % (sizeof LIGHTS - 1u);
                status_new = now;
                save_now = true;
                if (screen_ok) draw_light();
            }
            break;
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
            if (red_tap) { screen = ON_EXTRA; save_now = true; if (screen_ok) draw_extra_screen(); break; }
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
        case ON_NOTE:
            if (pressed || red_tap) { screen = ON_PET; redraw = true; }
            break;
        }

        if (screen_ok) {
            if (redraw) {
                night = pet.asleep;
                if (screen == ON_PET) draw_pet_screen(); else draw_settings_screen();
                shown = pet;
            }
            if (screen == ON_ALARM && now - frame_at >= 40u) { frame_at = now; draw_scene(now); }
            if (screen == ON_PET && talk != TALK_LISTEN && now - frame_at >= 40u) {
                frame_at = now;
                draw_scene(now);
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
            const int want = pet.asleep && screen != ON_LETTER ? 60 : now - press_at > 120000u ? 90 : 255;    /* save the battery */
            if (want != light) board_backlight((uint8_t)(light = want));
        }

        /* The switch-off countdown borrows the LEDs while red is held. */
        if (leds_ok && !power.armed && now - led_at >= 20u) {
            led_at = now;
            draw_leds(now);
        }

        /* Save once a minute, after settings and notes, and just before switching off. */
        const bool leaving = power.progress >= 40u;
        if (leaving && screen == ON_VOICE) voice_stop();
        if (leaving) talk_stop();
        if (leaving && audio_ok) i2s_audio_stop();
        if (!rec_active() && talk == TALK_OFF && (memcmp(&saved, &pet, sizeof pet) != 0 || memcmp(&alarm_saved, &alarm_set, sizeof alarm_set) != 0) && (save_now || leaving || now - saved_at >= 60000u) &&
            (!audio_ok || i2s_audio_is_idle())) {
            save_now = false;
            saved_at = now;
            if (save_store(&pet, &alarm_set)) { saved = pet; alarm_saved = alarm_set; saves++; }
            else DIAG("[nuggetpet] save failed\n");
        }
        sleep_ms(2);
    }
}
