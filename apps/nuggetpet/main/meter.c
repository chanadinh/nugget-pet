#include "meter.h"
#ifndef METER_TEST
#include "fwog_main.h"
#include "gpio/breakout.h"
#include "pico/stdlib.h"
/* In the connector's order. The level is what the line rests at. */
static const struct { uint8_t pin; bool rest; } light[5] = {
    { PIN_IO_SPI_CS, true }, { PIN_IO_GPIO_OUT, false }, { PIN_IO_UART_RTS, true }, { PIN_IO_SPI_MOSI, false }, { PIN_IO_SPI_SCLK, false } };
static bool used;

static void put(unsigned i, bool on) {
    gpio_put(light[i].pin, on);
    gpio_set_dir(light[i].pin, GPIO_OUT);
    gpio_set_function(light[i].pin, GPIO_FUNC_SIO);
}

void meter_rest(void) {
    if (!used) return;
    used = false;
    for (unsigned i = 0; i < 5u; i++) put(i, light[i].rest);
}

void meter_show(int what, unsigned value, uint32_t now) {
    /* Three of the lines also reach the FPGA, which takes orders from them while its window is open. */
    if (!fwog_io_dir_last_fully_applied() || fwog_io_config_state() != FWOG_IO_CONFIG_DISABLED) return;
    const unsigned on = meter_lights(what, value, now);
    used = true;
    for (unsigned i = 0; i < 5u; i++) put(i, on >> i & 1u);
}
#endif

unsigned meter_lights(int what, unsigned value, uint32_t now) {
    static float low, high, level;       /* the quietest and loudest of late, so soft songs fill it too */
    if (what != METER_MUSIC) level = 0;
    if (what == METER_HEARTS) return (1u << (value > 5u ? 5u : value)) - 1u;
    if (what == METER_ALARM) {
        const unsigned k = now / 90u % 8u;
        return 1u << (k < 5u ? k : 8u - k);
    }
    if (what != METER_MUSIC) return 0;
    const float loud = (float)value;
    high = loud > high ? loud : high + (loud - high) * 0.008f;
    low = loud < low ? loud : low + (loud - low) * 0.008f;
    const float range = high - low > 12.0f ? high - low : 12.0f, to = value ? (loud - low) / range : 0.0f;
    level += (to - level) * (to > level ? 0.8f : 0.14f);
    const unsigned n = (unsigned)(level * 5.6f + 0.1f);
    return (1u << (n > 5u ? 5u : n)) - 1u;
}
