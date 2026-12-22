/* Made by gen_font.py. */
#ifndef NUGGETPET_FONT_H
#define NUGGETPET_FONT_H
#include <stdint.h>
#define FONT_HEIGHT 32
#define FONT_SPACE  6
#define FONT_COUNT  238
typedef struct { uint16_t code; uint32_t at; int8_t x; uint8_t y, w, h, step; } glyph_t;
extern const glyph_t font_glyph[FONT_COUNT];         /* in order of code */
extern const uint8_t font_alpha[];                   /* 4 bits a pixel, low half first */
#endif
