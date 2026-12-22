#!/usr/bin/env python3
"""Draws the letters for notes sent from a phone: writes display/font.c and font.h.

English and every Vietnamese letter, plus a heart. The page on the module
(module/gift/page.html) only lets these through; keep its list the same.
"""
import pathlib
import unicodedata
from PIL import Image, ImageDraw, ImageFont
import gen_art

SIZE, HEIGHT, BASE = 18, 32, 24          # HEIGHT is one line, BASE where letters stand
letters = {chr(c) for c in range(33, 127)} | set("“”‘’…–—•♥Đđ°")
for base in "aăâeêioôơuưy":
    for tone in ("", "\u0300", "\u0301", "\u0303", "\u0309", "\u0323"):
        one = unicodedata.normalize("NFC", base + tone)
        assert len(one) == 1, one
        letters |= {one, one.upper()}
letters = sorted(letters)
font = ImageFont.truetype(gen_art.FONT, SIZE)
data, table = bytearray(), []
for ch in letters:
    img = Image.new("L", (48, HEIGHT), 0)
    if ch == "♥":
        heart = gen_art.shrink(gen_art.heart_shape(22, (255,) * 4, (255,) * 4)).getchannel("A")
        img.paste(heart, (1, 6))
        step = 24
    else:
        ImageDraw.Draw(img).text((4, BASE), ch, font=font, fill=255, anchor="ls")
        step = round(font.getlength(ch))
    x0, y0, x1, y1 = img.getbbox()
    assert 0 < y0 and y1 < HEIGHT and x1 < 48, ch
    px = [round(v / 17) for v in img.crop((x0, y0, x1, y1)).tobytes()]
    px += [0] * (len(px) % 2)
    table.append((ord(ch), len(data), x0 - (1 if ch == "♥" else 4) , y0, x1 - x0, y1 - y0, step))
    data += bytes(a | b << 4 for a, b in zip(px[::2], px[1::2]))
out = pathlib.Path(__file__).parent / "display"
(out / "font.h").write_text(f"""/* Made by gen_font.py. */
#ifndef NUGGETPET_FONT_H
#define NUGGETPET_FONT_H
#include <stdint.h>
#define FONT_HEIGHT {HEIGHT}
#define FONT_SPACE  {round(font.getlength(" "))}
#define FONT_COUNT  {len(table)}
typedef struct {{ uint16_t code; uint32_t at; int8_t x; uint8_t y, w, h, step; }} glyph_t;
extern const glyph_t font_glyph[FONT_COUNT];         /* in order of code */
extern const uint8_t font_alpha[];                   /* 4 bits a pixel, low half first */
#endif
""")
rows = ",\n    ".join("{ 0x%04X, %d, %d, %d, %d, %d, %d }" % t for t in table)
body = ",\n    ".join(",".join(map(str, data[i:i + 24])) for i in range(0, len(data), 24))
(out / "font.c").write_text(f'/* Made by gen_font.py. */\n#include "font.h"\nconst glyph_t font_glyph[FONT_COUNT] = {{\n    {rows}\n}};\nconst uint8_t font_alpha[] = {{\n    {body}\n}};\n')
print(len(table), "letters,", len(data), "bytes")
