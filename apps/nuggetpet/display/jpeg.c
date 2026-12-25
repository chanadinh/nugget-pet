#include <string.h>
#include "jpeg.h"

typedef struct { const uint8_t *at, *end; uint32_t bits; int have; bool bad; } in_t;
static struct { int32_t last[16], first[16]; } fast[4];   /* for each length: the last code (or -1), and value index minus code */
static uint8_t luma[256], blue[64], red[64], rgb[16 * 16 * 3];

static const uint8_t (*table)[64] = jpeg_quant;
static const jpeg_code_t *codes = jpeg_code;
void jpeg_rough(const uint8_t quant[2][64], const jpeg_code_t code[4]) { table = quant ? quant : jpeg_quant; codes = code ? code : jpeg_code; }

static int bit(in_t *in) {
    if (!in->have) {
        if (in->at >= in->end) { in->bad = true; return 0; }
        in->bits = *in->at++;
        if (in->bits == 0xFFu && in->at < in->end && *in->at == 0) in->at++;
        in->have = 8;
    }
    return (int)(in->bits >> --in->have) & 1;
}

static int bits(in_t *in, int n) {
    int v = 0;
    while (n) {
        if (!in->have) { v = v << 1 | bit(in); n--; continue; }
        const int k = n < in->have ? n : in->have;
        in->have -= k;
        v = v << k | (int)(in->bits >> in->have & ((1u << k) - 1u));
        n -= k;
    }
    return v;
}

static int value(in_t *in, int size) {       /* JPEG's way to store a sign */
    if (!size) return 0;
    const int v = bits(in, size);
    return v < 1 << (size - 1) ? v - (1 << size) + 1 : v;
}

static int symbol(in_t *in, int table) {
    int32_t code = 0;
    for (int n = 0; n < 16; n++) {
        code = code << 1 | bit(in);
        if (code <= fast[table].last[n]) return codes[table].value[code + fast[table].first[n]];
    }
    in->bad = true;
    return 0;
}

/* One line of the inverse cosine transform, in 1/4096. */
#define F(x) ((int32_t)((x) * 4096 + ((x) < 0 ? -0.5 : 0.5)))
static void line8(const int32_t s[8], int32_t round, int shift, int32_t out[8]) {
    int32_t p = (s[2] + s[6]) * F(0.5411961);
    const int32_t t2 = p + s[6] * F(-1.847759065), t3 = p + s[2] * F(0.765366865);
    const int32_t t0 = (s[0] + s[4]) * 4096, t1 = (s[0] - s[4]) * 4096;
    const int32_t x0 = t0 + t3 + round, x3 = t0 - t3 + round, x1 = t1 + t2 + round, x2 = t1 - t2 + round;
    const int32_t a = s[7], b = s[5], c = s[3], d = s[1];
    p = (a + c + b + d) * F(1.175875602);
    const int32_t p1 = p + (a + d) * F(-0.899976223), p2 = p + (b + c) * F(-2.562915447), p3 = (a + c) * F(-1.961570560), p4 = (b + d) * F(-0.390180644);
    const int32_t y3 = d * F(1.501321110) + p1 + p4, y2 = c * F(3.072711026) + p2 + p3, y1 = b * F(2.053119869) + p2 + p4, y0 = a * F(0.298631336) + p1 + p3;
    out[0] = (x0 + y3) >> shift; out[7] = (x0 - y3) >> shift;
    out[1] = (x1 + y2) >> shift; out[6] = (x1 - y2) >> shift;
    out[2] = (x2 + y1) >> shift; out[5] = (x2 - y1) >> shift;
    out[3] = (x3 + y0) >> shift; out[4] = (x3 - y0) >> shift;
}

static uint8_t clip(int32_t v) { return (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v); }

static void block8(in_t *in, int color, int *dc, uint8_t *to, int step) {
    static int32_t c[64];
    int32_t s[8], o[8];
    const uint8_t *const quant = table[color];
    memset(c, 0, sizeof c);
    *dc += value(in, symbol(in, color * 2) & 15);
    c[0] = *dc * quant[0];
    int most = 0;
    for (int k = 1; k < 64; k++) {
        const int v = symbol(in, color * 2 + 1), size = v & 15;
        if (!size) { if (v != 0xF0) break; k += 15; continue; }
        k += v >> 4;
        if (k > 63) { in->bad = true; return; }
        c[jpeg_zigzag[k]] = value(in, size) * quant[k];
        most = k;
    }
    if (!most) {                                             /* all one shade */
        const uint8_t v = clip(((c[0] + 4) >> 3) + 128);
        for (int y = 0; y < 8; y++) memset(to + y * step, v, 8);
        return;
    }
    for (int x = 0; x < 8; x++) {
        for (int y = 0; y < 8; y++) s[y] = c[y * 8 + x];
        line8(s, 512, 10, o);
        for (int y = 0; y < 8; y++) c[y * 8 + x] = o[y];
    }
    for (int y = 0; y < 8; y++) {
        line8(c + y * 8, 65536 + (128 << 17), 17, o);
        for (int x = 0; x < 8; x++) to[y * step + x] = clip(o[x]);
    }
}

bool jpeg_read(const uint8_t *data, uint32_t size, int w, int h, jpeg_block_t block, void *with) {
    for (int t = 0; t < 4; t++) {
        int32_t code = 0;
        int index = 0;
        for (int n = 0; n < 16; n++) {
            const int many = codes[t].count[n];
            fast[t].first[n] = index - code;
            fast[t].last[n] = many ? code + many - 1 : -1;
            index += many;
            code = (code + many) << 1;
        }
    }
    in_t in = { .at = data, .end = data + size };
    int dc[3] = { 0 };
    for (int y = 0; y < h; y += 16)
        for (int x = 0; x < w; x += 16) {
            for (int k = 0; k < 4; k++) block8(&in, 0, &dc[0], luma + (k >> 1) * 128 + (k & 1) * 8, 16);
            block8(&in, 1, &dc[1], blue, 8);
            block8(&in, 1, &dc[2], red, 8);
            if (in.bad) return false;
            uint8_t *o = rgb;
            for (int j = 0; j < 16; j++)
                for (int i = 0; i < 16; i++) {
                    const int32_t l = luma[j * 16 + i] * 1024 + 512, b = blue[j / 2 * 8 + i / 2] - 128, r = red[j / 2 * 8 + i / 2] - 128;
                    *o++ = clip((l + 1436 * r) >> 10);
                    *o++ = clip((l - 352 * b - 731 * r) >> 10);
                    *o++ = clip((l + 1815 * b) >> 10);
                }
            block(with, x, y, rgb);
        }
    return true;
}
