#include "bottlenose.h"
#include "jack.h"
#include "load.h"
#include "meter.h"
#include "common/i2c_bus.h"
#include "common/link/link_frame.h"
#include "common/link/link_uart.h"
#include "fwog_main.h"
#include "hardware/irq.h"
#include "notes.h"
#include "radio.h"
#include "weather.h"
#include "songs.h"
#include "starter.h"
#include "tuner.h"
#include "pico/stdio_usb.h"
#include "pico/stdlib.h"
#include "tusb.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BAUD 115200u                       /* MicroPython's console */
#define FAST 460800u                       /* while the radio is on */

/* An interrupt empties the 32-byte FIFO, which fills in 0.7 ms. */
static uint8_t ring[16384];
static volatile unsigned head;
static unsigned tail;
static char line[800];                     /* a note is up to 720 characters of hex */
static unsigned line_size;
static bool found, network_up;
static unsigned phones, module_free;
static uint32_t beat_at, wires_at;
static fwog_link_rx_t from_display;

/* ---- the link ---- */
static void on_rx(void) {
    while (uart_is_readable(uart1)) ring[head++ % sizeof ring] = (uint8_t)uart_get_hw(uart1)->dr;
}

/* The connector's lines pass through the FPGA and level shifters, whose
 * directions are only right once set; the display has to be running for that. */
static void set_wires(uint32_t now) {
    wires_at = now;
    jack_stop();                         /* its pins are set again too */
    fwog_io_cfg_t c;
    fwog_io_cfg_default(&c);
    const fwog_io_result_t r = fwog_io_dir_apply(&c);
    gpio_set_function(PIN_IO_UART_TX, GPIO_FUNC_UART);
    gpio_set_function(PIN_IO_UART_RX, GPIO_FUNC_UART);
    if (r != FWOG_IO_OK) DIAG("[wifi] wires: result %d\n", (int)r);
}

void bottlenose_init(void) {
    notes_init();
    songs_init();
    fwog_link_rx_init(&from_display);
    uart_init(uart1, BAUD);
    irq_set_exclusive_handler(UART1_IRQ, on_rx);
    irq_set_enabled(UART1_IRQ, true);
    uart_set_irq_enables(uart1, true, false);
    set_wires(to_ms_since_boot(get_absolute_time()));
}

/* ---- a module that woke in its loading mode ---- */
static void start_put(uint8_t b) { uart_putc_raw(uart1, (char)b); }
static int start_get(void) { return tail != head ? ring[tail++ % sizeof ring] : -1; }
static uint32_t start_ms(void) {
    board_watchdog_kick();
    return to_ms_since_boot(get_absolute_time());
}

static bool start_module(void) {
    static const starter_io_t io = { start_put, start_get, start_ms };
    tail = head;
    const starter_result_t r = starter_run(&io, starter_image, starter_image_size);
    line_size = 0;
    if (r != STARTER_NOBODY) DIAG("[wifi] the module was in loading mode; starting it %s\n", r == STARTER_DONE ? "worked" : "FAILED");
    return r == STARTER_DONE;
}

/* USB <-> module, byte for byte, so esptool on a computer can load the module.
 * Typing BRIDGE and Enter on the USB port starts it; ten quiet minutes, or a
 * port speed of 4800, end it.
 * Nothing may print meanwhile, which is why this has its own loop. */
#define BRIDGE_IDLE_MS 600000u
static void bridge(void) {
    DIAG("[wifi] bridge on\n");
    stdio_flush();
    stdio_set_translate_crlf(&stdio_usb, false);
    uint32_t baud = 115200u, last = to_ms_since_boot(get_absolute_time());
    uart_set_baudrate(uart1, baud);
    tail = head;
    while (to_ms_since_boot(get_absolute_time()) - last < BRIDGE_IDLE_MS) {
        board_watchdog_kick();
        cdc_line_coding_t line;                 /* follow the computer's speed */
        tud_cdc_get_line_coding(&line);
        if (line.bit_rate == 4800u) break;      /* the computer says it is done */
        if (line.bit_rate != baud && line.bit_rate >= 9600u && line.bit_rate <= 2000000u) {
            uart_tx_wait_blocking(uart1);
            baud = line.bit_rate;
            uart_set_baudrate(uart1, baud);
        }
        for (unsigned i = 0; i < 64u && uart_is_writable(uart1); i++) {
            const int c = getchar_timeout_us(0);
            if (c < 0) break;
            uart_putc_raw(uart1, (char)c);
            last = to_ms_since_boot(get_absolute_time());
        }
        char out[64];
        int n = 0;
        while (n < (int)sizeof out && tail != head) out[n++] = (char)ring[tail++ % sizeof ring];
        if (n) stdio_put_string(out, n, false, false);
    }
    stdio_set_translate_crlf(&stdio_usb, true);
    uart_set_baudrate(uart1, BAUD);
    line_size = 0;
    found = false;
    DIAG("[wifi] bridge off\n");
}

/* What is on the Orca connector? Listens only, apart from ordinary I2C
 * address reads, so it is safe with any module plugged in. */
static void probe(void) {
    static const struct { uint8_t pin; const char *name; } in[] = {
        { PIN_IO_UART_RX, "uart rx" }, { PIN_IO_UART_CTS, "uart cts" }, { PIN_IO_SPI_MISO, "spi miso" },
        { PIN_IO_GPIO_IN, "gpio in" }, { PIN_IO_I2C_SDA, "i2c sda" }, { PIN_IO_I2C_SCL, "i2c scl" },
    };
    for (unsigned i = 0; i < sizeof in / sizeof in[0]; i++) {
        unsigned high = 0, changes = 0;
        bool was = gpio_get(in[i].pin);
        for (unsigned k = 0; k < 20000u; k++) {
            const bool is = gpio_get(in[i].pin);
            high += is;
            changes += is != was;
            was = is;
            sleep_us(10);
        }
        board_watchdog_kick();
        DIAG("[probe] %-8s high %u%%, %u changes\n", in[i].name, high / 200u, changes);
    }
    uint8_t at[16];
    const size_t n = fwog_i2c_scan(at, sizeof at);
    board_watchdog_kick();
    DIAG("[probe] i2c devices: %u\n", (unsigned)n);
    for (size_t i = 0; i < n && i < sizeof at; i++) DIAG("[probe] i2c address 0x%02x\n", at[i]);
    DIAG("[probe] done\n");
}

/* ---- presses on the phone, for the display ---- */
typedef struct { uint8_t what, value[3]; } press_t;
static press_t press[8];                   /* waiting; the first is being sent */
static unsigned press_count;
static uint8_t press_id;                   /* 0: the first has not been sent yet */
static uint32_t press_since, press_sent;
static uint8_t state[STATE_SIZE];          /* the display's last; [0] is 0 before that */
static uint32_t state_told;
static bool state_new;
static uint8_t pad;
static uint32_t pad_at, pad_sent;          /* pad_at 0: no phone is holding anything */

static void press_add(unsigned what, unsigned a, unsigned b, unsigned c) {
    if (press_count >= sizeof press / sizeof press[0]) return;
    press[press_count++] = (press_t){ (uint8_t)what, { (uint8_t)a, (uint8_t)b, (uint8_t)c } };
}

static void press_over(bool done) {
    if (press[0].what == REMOTE_ALARM) uart_puts(uart1, done ? "@K\n" : "@X\n");
    memmove(press, press + 1, --press_count * sizeof press[0]);
    press_id = 0;
}

static void presses_poll(uint32_t now) {
    if (press_count && state[0]) {
        if (!press_id) {
            press_id = (uint8_t)(state[1] + 1u);
            if (!press_id) press_id = 1;
            press_since = now;
            press_sent = now - 60u;
        }
        if (now - press_since > 1500u) press_over(false);
        else if (now - press_sent >= 60u) {
            press_sent = now;
            const uint8_t out[6] = { MSG_REMOTE, press_id, press[0].what, press[0].value[0], press[0].value[1], press[0].value[2] };
            fwog_link_uart_send_frame(out, sizeof out);
        }
    }
    if (pad_at && (int32_t)(now - pad_at) > 400) pad_at = 0;           /* the phone went away: let go */
    if (pad_at && now - pad_sent >= 40u) {
        pad_sent = now;
        const uint8_t out[2] = { MSG_PAD, pad };
        fwog_link_uart_send_frame(out, sizeof out);
    }
    if (found && state[0] && (now - state_told >= 2000u || (state_new && now - state_told >= 50u))) {
        char text[64];
        state_told = now;
        state_new = false;
        snprintf(text, sizeof text, "@S %u %u %u %u %u %u %u %u %u %u %u\n", state[2], state[3], state[4], state[5], state[6],
                 state[7], state[8], state[9], state[10], notes_unread(), state[11]);
        uart_puts(uart1, text);
    }
}

/* What the radio does, for the display. */
static uint8_t song[5u + NAME_TEXT + SONG_TEXT];
static unsigned song_size;               /* 0: the module has not said */
static uint8_t tuned;                    /* the display's last press that was passed on */
static uint32_t song_at;

/* ---- the radio ----
 * "@R 1" asks the module for it. It answers "@R ok", and from then on both ends use the faster
 * speed, and music comes between the lines as blocks: 1, 254, length low, high, their sum
 * inverted, then the bytes. The module sends no more than "@C total" allows. "@R off" is the
 * module's last word at the faster speed. */
static bool fast, radio_wanted;
static uint32_t asked_at, allowed_at, allowed_told, said_at;

/* Typing PINS: each output of the connector blinks three times, which the lights on a Maestro
 * show, and then flickers while the inputs listen, so a wire from an output to an input is found.
 * Only lines that are outputs anyway, and not the module's own. */
static void pins_test(void) {
    static const struct { uint8_t pin; const char *name; } out[] = {
        { PIN_IO_SPI_CS, "13 spi cs" }, { PIN_IO_SPI_SCLK, "14 spi sclk" }, { PIN_IO_SPI_MOSI, "15 spi tx" },
        { PIN_IO_GPIO_OUT, "27" }, { PIN_IO_UART_RTS, "11 uart rts" },
    }, in[] = { { PIN_IO_UART_CTS, "10 uart cts" }, { PIN_IO_SPI_MISO, "12 spi rx" }, { PIN_IO_GPIO_IN, "26" } };
    if (fast || radio_wanted) { DIAG("[pins] switch the radio off first\n"); return; }
    if (!fwog_io_dir_last_fully_applied()) { DIAG("[pins] the connector is not ready\n"); return; }
    for (unsigned i = 0; i < sizeof out / sizeof out[0]; i++) {
        const uint8_t pin = out[i].pin;
        const gpio_function_t was = gpio_get_function(pin);
        const bool level = gpio_get_out_level(pin), drove = gpio_get_dir(pin) == GPIO_OUT;
        DIAG("[pins] blinking GPIO %s\n", out[i].name);
        gpio_put(pin, false);
        gpio_set_dir(pin, GPIO_OUT);
        gpio_set_function(pin, GPIO_FUNC_SIO);
        for (unsigned k = 0; k < 6u; k++) {
            gpio_put(pin, !(k & 1u));
            sleep_ms(250);
            board_watchdog_kick();
        }
        unsigned own = 0, same[sizeof in / sizeof in[0]] = { 0 };
        for (unsigned k = 0; k < 400u; k++) {
            const bool on = (k * 7u >> 2) & 1u;              /* not an even beat */
            gpio_put(pin, on);
            sleep_us(20);
            own += gpio_get(pin) == on;
            for (unsigned j = 0; j < sizeof in / sizeof in[0]; j++) same[j] += gpio_get(in[j].pin) == on;
        }
        DIAG("[pins] GPIO %s: %s\n", out[i].name, own == 400u ? "follows" : "DOES NOT FOLLOW");
        for (unsigned j = 0; j < sizeof in / sizeof in[0]; j++)
            if (same[j] == 400u) DIAG("[pins]   a wire leads to GPIO %s\n", in[j].name);
        gpio_put(pin, level);
        gpio_set_dir(pin, drove);
        gpio_set_function(pin, was);
    }
    DIAG("[pins] done\n");
}

/* The songs kept on the gift are a station too, before the first one of the module. They also
 * take over when the radio cannot get on a Wi-Fi network. */
static bool songs_here;                  /* that station is chosen */
static bool songs_for_now;               /* only because there is no module */
static bool songs_wanted;                /* they play, or will once the module has let go */
static bool hoping;                      /* the radio was asked for and has not played yet */
static uint32_t songs_tried;

static void songs_choose(bool here, bool play) {
    songs_here = here;
    songs_for_now = false;
    songs_wanted = here && play;
    if (!songs_wanted) songs_stop();
}

static void radio_ask(bool on, uint32_t now) {
    if (on) songs_choose(false, false);
    hoping = on;
    radio_wanted = on;
    asked_at = now;
    uart_puts(uart1, on ? "@R 1\n" : "@R 0\n");
}

static void set_speed(bool now_fast) {
    uart_tx_wait_blocking(uart1);
    fast = now_fast;
    uart_set_baudrate(uart1, fast ? FAST : BAUD);
}

static void tune(const uint8_t *m, uint32_t now) {      /* a press on the gift */
    song_at = now - 1000u;               /* the answer, also when it is a repeat */
    if (m[1] == tuned) return;
    tuned = m[1];
    if (songs_count() && !songs_here && (!found || (m[2] == TUNE_PREVIOUS && song_size && !song[3]))) {
        const bool plays = fast || radio_wanted;            /* on to the songs */
        if (plays) radio_ask(false, now);
        songs_choose(true, plays || m[2] == TUNE_ON || m[2] == TUNE_RANDOM);
        songs_go(m[2] == TUNE_RANDOM ? (int)(time_us_32() % songs_count()) : 0);
    } else if (songs_here) {
        const unsigned at = songs_at(), all = songs_count();
        if (m[2] == TUNE_ON || m[2] == TUNE_OFF) songs_choose(true, m[2] == TUNE_ON);
        else if (m[2] == TUNE_RANDOM) {                     /* another one of them, and it plays */
            songs_go((int)(all > 1u ? (at + 1u + time_us_32() % (all - 1u)) % all : 0u));
            songs_choose(true, true);
        } else if (!songs_go(m[2] == TUNE_NEXT ? (int)at + 1 : (int)at - 1)) {
            songs_go(m[2] == TUNE_NEXT ? 0 : (int)all - 1);          /* also where they go on without Wi-Fi */
            if (!found) return;
            if (songs_wanted) radio_ask(true, now);    /* past the end: back to the radio */
            else songs_choose(false, false);
        }
    } else if (m[2] == TUNE_ON || m[2] == TUNE_OFF) radio_ask(m[2] == TUNE_ON, now);
    else if (m[2] == TUNE_RANDOM) {      /* any station, and it plays */
        uart_puts(uart1, "@R 4\n");
        if (!fast) radio_ask(true, now);
    } else uart_puts(uart1, m[2] == TUNE_NEXT ? "@R 2\n" : "@R 3\n");
}

static bool from_hex(const char *hex, char *out, size_t size);
static void take_song(const char *text, uint32_t now) {      /* "state station name song" */
    static char name_hex[2u * NAME_TEXT + 2u], song_hex[2u * SONG_TEXT + 2u], name[NAME_TEXT + 1u], title[SONG_TEXT + 1u];
    int what = 0;
    unsigned station = 0;
    if (sscanf(text, "%d %u %81s %241s", &what, &station, name_hex, song_hex) != 4) return;
    if (!from_hex(name_hex, name, sizeof name)) name[0] = 0;
    if (song_hex[0] == '-' || !from_hex(song_hex, title, sizeof title)) title[0] = 0;
    const size_t n = strlen(name), t = strlen(title);
    static uint8_t next[sizeof song];
    next[0] = MSG_SONG;
    next[1] = tuned;
    next[2] = (uint8_t)(int8_t)what;
    next[3] = (uint8_t)station;
    next[4] = (uint8_t)n;
    memcpy(next + 5, name, n);
    memcpy(next + 5 + n, title, t);
    if (song_size != 5u + n + t || memcmp(song + 2, next + 2, song_size - 2u)) {
        song_at = now - 1000u;
        DIAG("[radio] state %d, station %u, %u letters of song\n", what, station, (unsigned)t);
    }
    song_size = (unsigned)(5u + n + t);
    memcpy(song, next, song_size);
    if (what == RADIO_PLAYING) hoping = false;
    if (hoping && now - asked_at > 300u && ((what == RADIO_NO_WIFI && fast) || what == RADIO_NO_HOME)) {
        hoping = false;
        if (songs_count()) {
            DIAG("[songs] no Wi-Fi: playing these instead\n");
            radio_wanted = false;        /* the module lets go by itself */
            asked_at = now;
            songs_choose(true, true);
        }
    }
}

static void radio_over(void) {
    if (fast) set_speed(false);
    if (!songs_on()) tuner_stop();
    radio_wanted = false;
}

static void say_beat(uint32_t now) {     /* the display's lights and her mouth follow it */
    static uint32_t beat_told;
    if (jack_on() && now - beat_told >= 40u && !fwog_link_uart_busy()) {
        beat_told = now;
        const uint8_t out[2] = { MSG_BEAT, (uint8_t)jack_loudness() };
        fwog_link_uart_send_frame(out, sizeof out);
    }
    if (now - said_at >= 5000u) { said_at = now; tuner_say(); }
}

static void songs_poll(uint32_t now) {
    if (!found && !fast && !songs_here && songs_count()) { songs_here = songs_for_now = true; }
    if (found && songs_for_now) songs_choose(false, false);
    if (songs_wanted && !songs_on() && !fast && !radio_wanted && now - songs_tried >= 200u) {
        songs_tried = now;
        songs_play();
    }
    if (songs_on()) {
        load_spent(LOAD_WIFI);
        songs_feed();
        const bool plays = tuner_poll();
        load_spent(LOAD_RADIO);
        if (!plays) {
            DIAG("[songs] stopped by the display\n");
            songs_choose(true, false);
        } else say_beat(now);
    }
    static unsigned told;
    const unsigned is = songs_here ? 1u + 2u * songs_at() + 64u * songs_wanted : 0u;
    if (is != told) { told = is; song_at = now - 1000u; }
    if (songs_here && now - song_at >= 1000u && !fwog_link_uart_busy()) {
        static uint8_t out[5u + SONG_TEXT];
        const size_t n = strlen(songs_title());
        song_at = now;
        out[0] = MSG_SONG;
        out[1] = tuned;
        out[2] = songs_wanted ? RADIO_PLAYING : RADIO_OFF;
        out[3] = SONGS_STATION;
        out[4] = 0;
        memcpy(out + 5, songs_title(), n);
        fwog_link_uart_send_frame(out, 5u + n);
    }
}

static void radio_poll(uint32_t now) {
    songs_poll(now);
    if (!songs_here && song_size && now - song_at >= 1000u && !fwog_link_uart_busy()) {
        song_at = now;
        song[1] = tuned;
        fwog_link_uart_send_frame(song, song_size);
    }
    if (!fast) {
        if (radio_wanted && now - asked_at > 3000u) radio_wanted = false;
        return;
    }
    load_spent(LOAD_WIFI);
    const bool plays = !radio_wanted || tuner_poll();
    load_spent(LOAD_RADIO);
    if (!plays) {                                           /* the display needs its speaker */
        DIAG("[radio] stopped by the display\n");
        radio_ask(false, now);
    }
    if (!radio_wanted && now - asked_at > 3000u) {          /* no goodbye: both ends give up by themselves */
        radio_over();
        return;
    }
    const uint32_t allowed = tuner_allowed();
    if (tuner_on() && (allowed - allowed_told >= 2048u || now - allowed_at >= 1000u)) {
        char text[24];
        allowed_told = allowed;
        allowed_at = now;
        snprintf(text, sizeof text, "@C %u\n", (unsigned)allowed);
        uart_puts(uart1, text);
    }
    say_beat(now);
}

/* ---- the display ---- */
static uint32_t note_at, told_at;
static uint8_t loud;                     /* how loud the display plays the radio right now */
static uint32_t loud_at;

static void meter_poll(uint32_t now) {
    static uint32_t at;
    if (now - at < 20u) return;
    at = now;
    if (jack_on()) return;                                  /* the sound needs the lines */
    if (!found || !state[0]) { meter_rest(); return; }      /* a module that starts looks at its lines */
    if (state[7] == SCREEN_ALARM) meter_show(METER_ALARM, 0, now);
    else if ((state[6] & FLAG_ASLEEP) || state[11] == sizeof LIGHTS - 2u) meter_show(METER_OFF, 0, now);       /* asleep, or all lights off in the settings */
    else if (loud_at && now - loud_at < 400u) meter_show(METER_MUSIC, loud, now);
    else meter_show(METER_HEARTS, state[5] / 20u, now);
}

static void display_poll(uint32_t now) {
    uint8_t b;
    while (fwog_link_uart_read(&b)) {
        size_t length = 0;
        const uint8_t *m = from_display.buf;
        if (!fwog_link_rx_byte(&from_display, b, &length)) continue;
        if (length == 3u && m[0] == MSG_NOTE_SEEN) {
            if (!notes_seen((uint16_t)(m[1] | m[2] << 8))) continue;
            state_new = true;
            DIAG("[note] seen, %u unread\n", notes_unread());
            note_at = now - 1500u;          /* the next one after a short pause */
        } else if (length == 7u && m[0] == MSG_WANT) tuner_want(m);
        else if (length == 3u && m[0] == MSG_TUNE) tune(m, now);
        else if (length == 2u && m[0] == MSG_BEAT) { loud = m[1]; loud_at = now ? now : 1u; }
        else if (length == STATE_SIZE && m[0] == MSG_STATE) {
            if (memcmp(state + 2, m + 2, STATE_SIZE - 2u)) state_new = true;
            memcpy(state, m, STATE_SIZE);
            tuner_jack(state[12] & 0x80u, state[12] & 15u);
            /* On the speaker the display does this itself. */
            if ((state[12] & 0x80u) && tuner_on() && radio_wanted && (state[7] == SCREEN_ALARM || state[7] == SCREEN_GAME)) radio_ask(false, now);
            if ((state[12] & 0x80u) && songs_on() && (state[7] == SCREEN_ALARM || state[7] == SCREEN_GAME)) songs_choose(true, false);
            if (press_count && press_id && state[1] == press_id) press_over(true);
        }
    }
    /* Both are repeated: the display may be busy, or have just started. */
    const note_t *n = notes_first();
    if (n && now - note_at >= 2000u) {
        static uint8_t out[3u + NOTE_TEXT];
        note_at = now;
        out[0] = MSG_NOTE;
        out[1] = (uint8_t)n->id;
        out[2] = (uint8_t)(n->id >> 8);
        memcpy(out + 3, n->text, n->length);
        fwog_link_uart_send_frame(out, 3u + n->length);
    }
    if (now - told_at >= 3000u) {
        told_at = now;
        const bool on = found && network_up;
        const uint8_t out[5] = { MSG_ADDRESS, on ? 192 : 0, on ? 168 : 0, on ? 4 : 0, on ? 1 : 0 };
        fwog_link_uart_send_frame(out, sizeof out);
    }
}

/* ---- lines from the module (see module/gift/main.py) ---- */
static bool from_hex(const char *hex, char *out, size_t size) {     /* zero-terminated, no zeros inside */
    size_t n = 0;
    for (; hex[0] && hex[0] != ' '; hex += 2, n++) {
        unsigned v = 0;
        for (int i = 0; i < 2; i++) {
            const char c = hex[i];
            if (c >= '0' && c <= '9') v = v << 4 | (unsigned)(c - '0');
            else if (c >= 'a' && c <= 'f') v = v << 4 | (unsigned)(c - 'a' + 10);
            else return false;
        }
        if (!v || n + 1u >= size) return false;
        out[n] = (char)v;
    }
    out[n] = 0;
    return true;
}

static void take_note(const char *hex, uint32_t now) {
    static char text[NOTE_TEXT + 1u];
    const unsigned before = notes_unread();
    if (!from_hex(hex, text, sizeof text)) uart_puts(uart1, "@X\n");
    else if (notes_full()) uart_puts(uart1, "@F\n");
    else if (notes_add(text, strlen(text))) uart_puts(uart1, "@K\n");
    else uart_puts(uart1, "@X\n");
    if (notes_unread() > before) {
        DIAG("[note] new, %u unread\n", notes_unread());
        state_new = true;
        if (!before) note_at = now - 2000u;
    }
}

static void on_line(uint32_t now) {
    unsigned a = 0, b = 0, c = 0;
    if (line[0] != '@') {                   /* an error message, or the module starting */
        if (fast) return;                   /* music that lost its place */
        for (char *p = line; *p; p++) if (*p < 32 || *p > 126) *p = '.';
        if (line[0]) DIAG("[module] %.120s\n", line);
        return;
    }
    if (sscanf(line, "@B %u %u %u", &a, &b, &c) == 3) {
        beat_at = now;
        if (!found) DIAG("[wifi] module running, network %s\n", b ? "on" : "off: no password yet");
        if (found && a != phones) DIAG("[wifi] %u phones\n", a);
        if (!found || network_up != (b != 0)) told_at = now - 3000u;
        found = true;
        phones = a;
        network_up = b != 0;
        module_free = c;
    } else if (!strcmp(line, "@R ok")) {
        songs_choose(false, false);
        if (!fast && tuner_start()) { allowed_told = 0; allowed_at = now - 1000u; said_at = now; set_speed(true); }
        DIAG("[radio] on, waiting for music\n");
    } else if (!strcmp(line, "@R new")) { if (fast) tuner_flush(); }
    else if (!strncmp(line, "@J ", 3)) take_song(line + 3, now);
    else if (!strcmp(line, "@R off")) {
        radio_over();
        DIAG("[radio] off\n");
    } else if (sscanf(line, "@M %u", &a) == 1) {      /* pressed on the phone */
        if (!a && songs_here) songs_choose(true, false);
        else radio_ask(a != 0, now);
    }
    else if (!strncmp(line, "@N ", 3)) take_note(line + 3, now);
    else if (!strncmp(line, "@T ", 3) && strlen(line) == 16u && strspn(line + 3, "0123456789") == 13u) {
        uint8_t out[8] = { MSG_TIME };
        for (unsigned i = 0; i < 6u; i++) out[1u + i] = (uint8_t)((line[3u + 2u * i] - '0') * 10 + line[4u + 2u * i] - '0');
        out[7] = (uint8_t)(line[15] - '0');
        fwog_link_uart_send_frame(out, sizeof out);
    }
    else if (!strncmp(line, "@O ", 3)) {
        int tenths = 0;
        if (sscanf(line + 3, "%d %u", &tenths, &a) == 2 && tenths > -900 && tenths < 700 && a >= SKY_CLEAR && a <= SKY_STORM) {
            const uint8_t out[4] = { MSG_SKY, (uint8_t)tenths, (uint8_t)((uint16_t)tenths >> 8), (uint8_t)a };
            fwog_link_uart_send_frame(out, sizeof out);
        }
    }
    else if (sscanf(line, "@A %u %u %u", &a, &b, &c) == 3) press_add(REMOTE_ALARM, a, b, c);
    else if (sscanf(line, "@P %u %u", &a, &b) == 2 && ((a >= REMOTE_PET && a <= REMOTE_RING) || a == REMOTE_LIGHT)) press_add(a, b, 0, 0);
    else if (sscanf(line, "@G %u", &a) == 1) {
        if (!pad_at || pad != (uint8_t)a) pad_sent = now - 40u;
        pad = (uint8_t)a;
        pad_at = now | 1u;
    } else DIAG("[module] %.120s\n", line);
}

/* ---- commands on the USB port, one per line ---- */
static void say_status(void) {
    DIAG("[wifi] status: module %d network %d phones %u free %u unread %u display %d screen %u\n", found, network_up, phones, module_free,
         notes_unread(), state[0] != 0, state[7]);
}

static void check_for_command(uint32_t now) {
    static char word[240];
    static unsigned at;
    int c;
    while ((c = getchar_timeout_us(0)) >= 0) {
        if (c != '\n') {
            if (at < sizeof word - 1u) word[at] = (char)c;
            at++;
            continue;
        }
        word[at < sizeof word ? at : 0u] = 0;
        at = 0;
        if (!strcmp(word, "BRIDGE")) bridge();
        else if (!strcmp(word, "PROBE")) probe();
        else if (!strcmp(word, "PINS")) pins_test();
        else if (!strcmp(word, "TONE")) jack_test();
        else if (!strcmp(word, "STATUS")) say_status();
        else if (!strcmp(word, "RADIO 1")) radio_ask(true, now);
        else if (!strcmp(word, "RADIO 0")) radio_ask(false, now);
        else if (!strcmp(word, "RADIO")) tuner_say();
        else if (!strcmp(word, "SONGS")) songs_say();
        else if (!strcmp(word, "SONGS 1") || !strcmp(word, "SONGS 0")) {
            if (word[6] == '1' && (fast || radio_wanted)) radio_ask(false, now);
            if (songs_count() && (songs_here || word[6] == '1')) songs_choose(true, word[6] == '1');
        }
        else if (!strncmp(word, "SONGS PUT ", 10)) {        /* SONGS PUT <bytes>: see load_songs.py */
            if (fast || radio_wanted) DIAG("[songs] refused: the radio is on\n");
            else {
                songs_choose(false, false);
                songs_store(strtoul(word + 10, NULL, 10));
                tail = head;                                /* what the module said meanwhile */
                line_size = 0;
                beat_at = to_ms_since_boot(get_absolute_time());
            }
        }
        else if (!strcmp(word, "LEVELS")) { weather_pause(); radio_levels(); }
        else if (!strncmp(word, "SWEEP ", 6)) { weather_pause(); radio_sweep((unsigned)strtoul(word + 6, NULL, 10) % 601u); }
        else if (!strcmp(word, "WEATHER")) weather_say();
        else if (!strncmp(word, "WEATHER ", 8)) {           /* WEATHER <tenths of C> <humidity>: made up, for 20 s */
            char *p = word + 8;
            const int tenths = (int)strtol(p, &p, 10);
            weather_pretend(tenths, (unsigned)strtoul(p, &p, 10));
        }
        else if (!strncmp(word, "HEAR ", 5)) {              /* HEAR <0|1> <hertz> <seconds> */
            char *p = word + 5;
            const unsigned r = (unsigned)strtoul(p, &p, 10);
            const uint32_t hz = strtoul(p, &p, 10);
            const unsigned s = (unsigned)strtoul(p, &p, 10);
            weather_pause();
            radio_hear(r, hz, s > 120u ? 120u : s);
        }
        else if (!strncmp(word, "PASSWORD ", 9)) {          /* PASSWORD <hex>: for the gift's own network. Never printed back. */
            if (!found) DIAG("[wifi] the module is not running\n");
            else {
                uart_puts(uart1, "@W ");
                uart_puts(uart1, word + 9);
                uart_puts(uart1, "\n");
            }
        }
        memset(word, 0, sizeof word);
    }
}

void bottlenose_poll(void) {
    const uint32_t now = to_ms_since_boot(get_absolute_time());
    check_for_command(now);
    while (tail != head) {
        const char c = (char)ring[tail++ % sizeof ring];
        static uint8_t block[1024], top[5];
        static unsigned top_size, block_size, block_got;
        if (!fast) top_size = block_size = 0;
        else if (block_size) {
            block[block_got++] = (uint8_t)c;
            if (block_got == block_size) { tuner_bytes(block, block_size); block_size = 0; }
            continue;
        } else if (top_size || (c == 1 && !line_size)) {
            top[top_size++] = (uint8_t)c;
            if (top_size == 2u && top[1] != 254u) top_size = 0;
            else if (top_size == 5u) {
                const unsigned n = top[2] | (unsigned)top[3] << 8;
                top_size = block_got = 0;
                if (n && n <= sizeof block && top[4] == (uint8_t)~(top[2] + top[3])) block_size = n;
            }
            continue;
        }
        if (c == '\r') continue;
        if (c != '\n') {
            if (line_size < sizeof line) line[line_size++] = c;
            continue;
        }
        if (line_size < sizeof line) { line[line_size] = 0; on_line(now); }
        line_size = 0;
    }
    display_poll(now);
    meter_poll(now);
    presses_poll(now);
    radio_poll(now);
    static uint8_t stats[STATS_SIZE];
    static bool stats_due;
    if (load_second(stats, found, phones, tuner_on())) stats_due = true;
    if (stats_due && state[7] == SCREEN_STATS && !fwog_link_uart_busy()) {
        stats_due = false;
        fwog_link_uart_send_frame(stats, sizeof stats);
    }
    if (found && now - beat_at > 8000u) {
        radio_over();
        song_size = 0;
        found = network_up = false;
        DIAG("[wifi] the module went quiet\n");
    }
    /* Not heard for a while: perhaps the display was not ready to set the wires, or the
     * module is waiting in its loading mode. One just started needs a few seconds. */
    static uint32_t patience = 3000u;
    if (!found && !songs_on() && now - wires_at >= patience) {
        set_wires(now);
        patience = start_module() ? 12000u : 3000u;
        wires_at = to_ms_since_boot(get_absolute_time());
    }
}
