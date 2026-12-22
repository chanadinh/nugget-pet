#include "starter.h"
#include <string.h>

enum { MEM_BEGIN = 0x05, MEM_END = 0x06, MEM_DATA = 0x07, SYNC = 0x08, WRITE_REG = 0x09, READ_REG = 0x0A, SPI_ATTACH = 0x0D };
#define END   0xC0u
#define ESC   0xDBu
#define BLOCK 1024u

static uint32_t word_at(const uint8_t *p) {
    return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static void put_escaped(const starter_io_t *io, uint8_t b) {
    if (b == END) { io->put(ESC); io->put(0xDC); }
    else if (b == ESC) { io->put(ESC); io->put(0xDD); }
    else io->put(b);
}

static void put_word(const starter_io_t *io, uint32_t w) {
    for (int i = 0; i < 4; i++, w >>= 8) put_escaped(io, (uint8_t)w);
}

/* One request: some words, then maybe data. */
static void ask(const starter_io_t *io, uint8_t op, const uint32_t *words, unsigned count,
                const uint8_t *data, size_t size) {
    uint32_t sum = 0;
    if (data) {
        sum = 0xEF;
        for (size_t i = 0; i < size; i++) sum ^= data[i];
    }
    const size_t length = count * 4u + size;
    io->put(END);
    put_escaped(io, 0);
    put_escaped(io, op);
    put_escaped(io, (uint8_t)length);
    put_escaped(io, (uint8_t)(length >> 8));
    put_word(io, sum);
    for (unsigned i = 0; i < count; i++) put_word(io, words[i]);
    for (size_t i = 0; i < size; i++) put_escaped(io, data[i]);
    io->put(END);
}

/* Waits for the answer to `op`, and its value; other answers are left-overs. */
static bool answered_with(const starter_io_t *io, uint8_t op, uint32_t wait_ms, uint32_t *value) {
    uint8_t p[16];
    size_t n = 0;
    bool in = false, escaped = false;
    const uint32_t from = io->ms();
    while (io->ms() - from < wait_ms) {
        const int c = io->get();
        if (c < 0) continue;
        if (c == (int)END) {
            if (in && n >= 10u && p[0] == 1u && p[1] == op) {
                if (value) *value = word_at(p + 4);
                return p[8] == 0u;          /* 0: it went well */
            }
            in = true;
            escaped = false;
            n = 0;
            continue;
        }
        if (!in) continue;
        uint8_t b = (uint8_t)c;
        if (escaped) { b = b == 0xDCu ? END : ESC; escaped = false; }
        else if (b == ESC) { escaped = true; continue; }
        if (n < sizeof p) p[n] = b;
        n++;
    }
    return false;
}

static bool answered(const starter_io_t *io, uint8_t op, uint32_t wait_ms) {
    return answered_with(io, op, wait_ms, NULL);
}

static bool read_reg(const starter_io_t *io, uint32_t address, uint32_t *value) {
    ask(io, READ_REG, &address, 1, NULL, 0);
    return answered_with(io, READ_REG, 1000, value);
}

static bool write_reg(const starter_io_t *io, uint32_t address, uint32_t value) {
    const uint32_t words[4] = { address, value, 0xFFFFFFFFu, 0 };
    ask(io, WRITE_REG, words, 4, NULL, 0);
    return answered(io, WRITE_REG, 1000);
}

/* One bare command byte to the module's flash chip, as esptool does it. */
#define SPI_CMD  0x60003000u
#define SPI_USR  0x60003018u
#define SPI_USR2 0x60003020u
#define SPI_W0   0x60003058u
static bool flash_command(const starter_io_t *io, uint8_t command) {
    uint32_t usr, usr2, busy = 1u << 18;
    if (!read_reg(io, SPI_USR, &usr) || !read_reg(io, SPI_USR2, &usr2)) return false;
    if (!write_reg(io, SPI_USR, 1u << 31) || !write_reg(io, SPI_USR2, 7u << 28 | command) ||
        !write_reg(io, SPI_W0, 0) || !write_reg(io, SPI_CMD, 1u << 18)) return false;
    for (int i = 0; i < 10 && (busy & 1u << 18); i++)
        if (!read_reg(io, SPI_CMD, &busy)) return false;
    return !(busy & 1u << 18) && write_reg(io, SPI_USR, usr) && write_reg(io, SPI_USR2, usr2);
}

starter_result_t starter_run(const starter_io_t *io, const uint8_t *image, size_t size) {
    static const uint8_t hello[36] = {
        0x07, 0x07, 0x12, 0x20, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55,
        0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55 };
    bool here = false;
    for (int i = 0; i < 5 && !here; i++) {
        uint32_t words[9];
        memcpy(words, hello, sizeof hello);
        ask(io, SYNC, words, 9, NULL, 0);
        here = answered(io, SYNC, 100);
    }
    if (!here) return STARTER_NOBODY;

    const uint32_t usual[2] = { 0, 0 };
    ask(io, SPI_ATTACH, usual, 2, NULL, 0);
    if (!answered(io, SPI_ATTACH, 3000)) return STARTER_FAILED;

    /* The reset button does not reset the flash chip, which may still be in a mode
     * the last run left it in. Reset it (0x66, 0x99); its contents stay. */
    if (!flash_command(io, 0x66) || !flash_command(io, 0x99)) return STARTER_FAILED;
    for (const uint32_t from = io->ms(); io->ms() - from < 3u;) {}

    if (size < 24u || image[0] != 0xE9u) return STARTER_FAILED;
    size_t at = 24;                         /* after the header: address, length, bytes; again */
    for (unsigned s = 0; s < image[1]; s++) {
        if (size - at < 8u) return STARTER_FAILED;
        const uint32_t address = word_at(image + at), length = word_at(image + at + 4u);
        at += 8u;
        if (length > size - at) return STARTER_FAILED;
        const uint32_t begin[4] = { length, (length + BLOCK - 1u) / BLOCK, BLOCK, address };
        ask(io, MEM_BEGIN, begin, 4, NULL, 0);
        if (!answered(io, MEM_BEGIN, 3000)) return STARTER_FAILED;
        for (uint32_t done = 0, number = 0; done < length; done += BLOCK, number++) {
            const uint32_t n = length - done < BLOCK ? length - done : BLOCK;
            const uint32_t block[4] = { n, number, 0, 0 };
            ask(io, MEM_DATA, block, 4, image + at + done, n);
            if (!answered(io, MEM_DATA, 3000)) return STARTER_FAILED;
        }
        at += length;
    }
    const uint32_t go[2] = { 0, word_at(image + 4) };
    ask(io, MEM_END, go, 2, NULL, 0);
    answered(io, MEM_END, 200);             /* it may start before answering */
    return STARTER_DONE;
}
