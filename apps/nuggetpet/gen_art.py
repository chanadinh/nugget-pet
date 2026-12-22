#!/usr/bin/env python3
"""Draws everything on screen: the pets, their props, the title and the love notes.

Edit TITLE and NOTES (any accents work), then run this and rebuild.
Writes display/art.c, display/art.h and a preview picture, art_preview.png.
"""
import math
import pathlib
from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

TITLE = "Hồng"
NOTES = [  # one per filled heart meter, up to 4 short lines each
    ["You are", "my sunshine"],
    ["Remember the day", "we met?"],
    ["I love", "your smile"],
    ["Write your", "own notes here!"],
]

S = 4                       # draw big, then shrink for smooth edges
INK = (70, 34, 10, 255)
PINK = (255, 120, 140, 255)
HERE = pathlib.Path(__file__).parent
FONT = str(HERE / "fonts/DejaVuSans-Bold.ttf")   # any bold font with Vietnamese letters


def canvas(w, h):
    img = Image.new("RGBA", (w * S, h * S), (0, 0, 0, 0))
    return img, ImageDraw.Draw(img)


def shrink(img):
    # premultiply so transparent black does not darken the edges
    r, g, b, a = img.split()
    rgb = [ImageChops.multiply(c, a) for c in (r, g, b)]
    size = (img.width // S, img.height // S)
    rgb = [c.resize(size, Image.LANCZOS) for c in rgb]
    a = a.resize(size, Image.LANCZOS)
    out = Image.merge("RGBA", (*rgb, a))
    px = out.load()
    for y in range(out.height):
        for x in range(out.width):
            r, g, b, al = px[x, y]
            if al:
                px[x, y] = tuple(min(255, c * 255 // al) for c in (r, g, b)) + (al,)
    return out


def ell(d, cx, cy, rx, ry, **kw):
    if "width" in kw:
        kw["width"] = int(kw["width"] * S)
    d.ellipse([(cx - rx) * S, (cy - ry) * S, (cx + rx) * S, (cy + ry) * S], **kw)


def line(d, pts, width=3.2, fill=INK):
    p = [(x * S, y * S) for x, y in pts]
    d.line(p, fill=fill, width=int(width * S), joint="curve")
    for x, y in (pts[0], pts[-1]):
        ell(d, x, y, width / 2, width / 2, fill=fill)


def arc(d, cx, cy, rx, ry, a0, a1, width=3.2, fill=INK):
    line(d, [(cx + rx * math.cos(math.radians(a)), cy + ry * math.sin(math.radians(a)))
             for a in range(a0, a1 + 1, 6)], width, fill)


# ---- the second character: a little gold nugget ----
W, H = 136, 116


def outline(cx, cy, rx, ry, n=180):
    pts = []
    for i in range(n):
        t = 2 * math.pi * i / n
        k = 1 + 0.045 * math.sin(3 * t + 0.6) + 0.035 * math.sin(5 * t + 2.1) + 0.02 * math.sin(8 * t)
        c, s = math.cos(t), math.sin(t)
        p = 0.86                             # a little boxier than an oval
        pts.append(((cx + rx * k * math.copysign(abs(c) ** p, c)) * S,
                    (cy + ry * k * math.copysign(abs(s) ** p, s)) * S))
    return pts


def body(puff=0, arms="down"):
    img, d = canvas(W, H)
    cx, cy, rx, ry = 68, 60, 50 + puff, 43
    for x in (50, 86):                       # feet
        ell(d, x, 105, 11, 7, fill=(214, 140, 20, 255), outline=INK, width=2.5)
    ax = {"down": ((15, 74), (121, 74)), "up": ((14, 40), (122, 40)), "hug": ((30, 82), (106, 82))}[arms]
    if arms != "hug":
        for x, y in ax:
            ell(d, x, y, 9, 12, fill=(240, 170, 30, 255), outline=INK, width=2.5)
    mask = Image.new("L", img.size, 0)
    ImageDraw.Draw(mask).polygon(outline(cx, cy, rx, ry), fill=255)
    rim = Image.new("L", img.size, 0)
    ImageDraw.Draw(rim).polygon(outline(cx, cy, rx + 2.8, ry + 2.8), fill=255)
    img.paste(INK, (0, 0), rim)
    shade = Image.new("RGBA", img.size, (250, 180, 30, 255))
    g = Image.new("RGBA", img.size, (0, 0, 0, 0))
    gd = ImageDraw.Draw(g)
    ell(gd, 76, 104, 66, 30, fill=(205, 118, 8, 235))
    ell(gd, 52, 34, 46, 30, fill=(255, 224, 90, 255))
    shade = Image.alpha_composite(shade, g.filter(ImageFilter.GaussianBlur(12 * S)))
    sd = ImageDraw.Draw(shade)
    for poly in ([(84, 18), (106, 28), (98, 40), (80, 32)], [(24, 66), (34, 60), (38, 76), (28, 84)],
                 [(92, 84), (108, 74), (106, 90), (94, 98)]):     # flat facets
        sd.polygon([(x * S, y * S) for x, y in poly], fill=(255, 206, 70, 255))
    ell(sd, 42, 29, 11, 5.5, fill=(255, 250, 205, 255))            # shine
    ell(sd, 58, 23.5, 3.5, 2.5, fill=(255, 250, 205, 255))
    img.paste(shade, (0, 0), mask)
    d = ImageDraw.Draw(img)
    if arms == "hug":
        for x, y in ax:
            ell(d, x, y, 12, 9, fill=(240, 170, 30, 255), outline=INK, width=2.5)
    return img, d


def cheeks(d, y=70, r=8, color=(255, 130, 110, 255)):
    for x in (36, 100):
        ell(d, x, y, r, r * 0.65, fill=color)


def eyes(d, dx=0, dy=0, r=8):
    for x in (50, 86):
        ell(d, x, 55, r, r * 1.25, fill=INK)
        ell(d, x - 2.4 + dx, 51 + dy, 3, 3.4, fill=(255, 255, 255, 255))
        ell(d, x + 2.6 + dx, 59 + dy, 1.5, 1.5, fill=(255, 255, 255, 255))


def smile(d):
    arc(d, 68, 66, 8, 7, 12, 168)


def f_happy():
    i, d = body(); cheeks(d); eyes(d); smile(d); return i


def f_blink():
    i, d = body(); cheeks(d)
    for x in (50, 86):
        arc(d, x, 53, 8, 5, 15, 165)
    smile(d); return i


def f_hungry():
    i, d = body(); eyes(d, dy=-2)
    for x, s in ((50, 1), (86, -1)):
        line(d, [(x - 8, 41 + 2 * s), (x + 8, 41 - 2 * s)], 2.6)
    ell(d, 68, 76, 7, 6, fill=(120, 30, 30, 255), outline=INK, width=2.4)
    ell(d, 76, 84, 2.6, 4.6, fill=(140, 215, 255, 255))
    return i


def f_sulky():
    i, d = body(puff=3); cheeks(d, 72, 12, (255, 110, 95, 255))
    for x, s in ((50, 1), (86, -1)):
        ell(d, x, 57, 7, 7, fill=INK)
        ell(d, x + 4, 56, 2.6, 2.6, fill=(255, 255, 255, 255))
        line(d, [(x - 9 * s, 43), (x + 8 * s, 50)], 3.6)
    arc(d, 68, 82, 7, 6, 200, 340); return i


def f_sleepy():
    i, d = body(); cheeks(d)
    for x in (50, 86):
        d.pieslice([(x - 8) * S, 49 * S, (x + 8) * S, 64 * S], 0, 180, fill=INK)
        line(d, [(x - 9, 56), (x + 9, 56)], 3)
    ell(d, 68, 75, 5, 4, fill=(120, 30, 30, 255), outline=INK, width=2); return i


def f_asleep():
    i, d = body(); cheeks(d)
    for x in (50, 86):
        arc(d, x, 54, 8, 5, 10, 170)
    ell(d, 68, 74, 3.4, 3.4, fill=(120, 30, 30, 255), outline=INK, width=2); return i


def f_eat():
    i, d = body(arms="up"); cheeks(d); eyes(d)
    ell(d, 68, 77, 12, 12, fill=(120, 30, 30, 255), outline=INK, width=2.8)
    ell(d, 68, 83, 7, 4, fill=PINK); return i


def f_chew():
    i, d = body(); cheeks(d, 73, 12)
    for x in (50, 86):
        arc(d, x, 58, 8, 7, 195, 345)
    line(d, [(60, 76), (64, 73), (68, 76), (72, 73), (76, 76)], 2.8); return i


def f_love():
    i, d = body(arms="hug"); cheeks(d, 69, 11, (255, 100, 115, 255))
    for x in (50, 86):
        arc(d, x, 59, 8, 8, 195, 345, 3.6)
    d.pieslice([59 * S, 60 * S, 77 * S, 80 * S], 0, 180, fill=(170, 40, 50, 255), outline=INK, width=int(2.4 * S)); return i


def f_play():
    i, d = body(arms="up"); cheeks(d, 70, 9); eyes(d, r=9)
    d.pieslice([56 * S, 60 * S, 80 * S, 86 * S], 0, 180, fill=(150, 35, 40, 255), outline=INK, width=int(2.6 * S))
    ell(d, 68, 82, 5, 2.6, fill=PINK); return i


def heart_shape(size, fill, rim):
    img, d = canvas(size, size)
    def draw(k, color):
        pts = []
        for a in range(0, 360, 4):
            t = math.radians(a)
            x = 16 * math.sin(t) ** 3
            y = 13 * math.cos(t) - 5 * math.cos(2 * t) - 2 * math.cos(3 * t) - math.cos(4 * t)
            pts.append(((size / 2 + x * k * size / 36) * S, (size / 2 - 0.05 * size - y * k * size / 36) * S))
        d.polygon(pts, fill=color)
    draw(1.0, rim); draw(0.78, fill)
    return img


def p_bowl():
    img, d = canvas(56, 46)
    for x, o in ((20, 0), (30, 2), (40, 0)):
        line(d, [(x, 13 - o), (x - 2, 9 - o), (x + 2, 5 - o), (x, 1.8)], 1.8, (255, 255, 255, 190))
    ell(d, 28, 21, 25, 7, fill=(255, 235, 170, 255), outline=INK, width=2.4)
    for x in range(10, 46, 6):
        arc(d, x + 2, 21, 4, 3, 180, 360, 1.6, (225, 165, 60, 255))
    d.pieslice([3 * S, -4 * S, 53 * S, 44 * S], 0, 180, fill=(225, 60, 70, 255), outline=INK, width=int(2.4 * S))
    ell(d, 28, 20, 24, 5, outline=INK, width=1.6)
    d.rectangle([20 * S, 40 * S, 36 * S, 45 * S], fill=(190, 40, 55, 255), outline=INK, width=2 * S)
    return img


def p_z():
    img, d = canvas(16, 16)
    line(d, [(3, 3), (13, 3), (3, 13), (13, 13)], 3, (200, 210, 255, 255)); return img


def p_note():
    img, d = canvas(18, 22)
    ell(d, 6, 17, 5, 3.8, fill=(120, 230, 255, 255))
    line(d, [(10, 16), (10, 3), (15, 7)], 2.6, (120, 230, 255, 255)); return img


def p_bolt():
    img, d = canvas(10, 14)
    d.polygon([(x * S, y * S) for x, y in ((6, 0), (1, 8), (4.6, 8), (3.6, 14), (9, 5.4), (5.4, 5.4))], fill=(255, 236, 120, 255))
    return img


def p_star():
    img, d = canvas(18, 18)
    d.polygon([((9 + (8 if k % 2 == 0 else 2.6) * math.sin(k * math.pi / 4)) * S,
                (9 - (8 if k % 2 == 0 else 2.6) * math.cos(k * math.pi / 4)) * S) for k in range(8)],
              fill=(255, 245, 170, 255))
    return img


# ---- the first character: the same nugget in pink. Draw your own here! ----
def pink(img):
    """Gold turned to pink, on the taller canvas the first character stands on."""
    h, s, v = img.convert("RGB").convert("HSV").split()
    h = h.point(lambda x: (x - 48) % 256)
    s = s.point(lambda x: int(x * 0.62))
    v = v.point(lambda x: min(255, int(x * 1.06)))
    out = Image.merge("HSV", (h, s, v)).convert("RGB").convert("RGBA")
    out.putalpha(img.getchannel("A"))
    tall = Image.new("RGBA", (img.width, 134), (0, 0, 0, 0))
    tall.paste(out, (0, 18))
    return tall


def welcome():
    big = pink(shrink(f_love())).crop((0, 18, 136, 134)).resize((150, 128), Image.LANCZOS)
    out = Image.new("RGBA", (150, 196), (0, 0, 0, 0))
    out.paste(big, (0, 40))
    return out


def text(lines, w, h, biggest, gap=1.18):
    img = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    for size in range(biggest, 9, -1):
        font = ImageFont.truetype(FONT, size)
        step = size * gap
        if max(d.textlength(t, font=font) for t in lines) <= w - 4 and step * len(lines) <= h:
            break
    y = (h - step * len(lines)) / 2 + step / 2
    for t in lines:
        d.text((w / 2, y), t, font=font, fill="white", anchor="mm")
        y += step
    return img


FACES = [("HAPPY", f_happy), ("BLINK", f_blink), ("HUNGRY", f_hungry), ("SULKY", f_sulky), ("SLEEPY", f_sleepy),
         ("ASLEEP", f_asleep), ("EAT", f_eat), ("CHEW", f_chew), ("LOVE", f_love), ("PLAY", f_play)]
art = [("FACE_" + n, pink(shrink(f()))) for n, f in FACES]
art += [("NUG_" + n, shrink(f())) for n, f in FACES]    # same order as FACES
art += [("HEART", shrink(heart_shape(22, (255, 70, 100, 255), (120, 10, 40, 255)))),
        ("HEART_EMPTY", shrink(heart_shape(22, (70, 24, 48, 255), (140, 70, 100, 255)))),
        ("BOWL", shrink(p_bowl())), ("Z", shrink(p_z())), ("MUSIC", shrink(p_note())), ("STAR", shrink(p_star())), ("WELCOME", welcome()), ("BOLT", shrink(p_bolt())),
        ("TITLE", text([TITLE], 150, 36, 30)), ("TITLE_GOLD", text(["Cục vàng"], 150, 36, 30)), ("TITLE_GOLD_EN", text(["Gold nugget"], 150, 36, 30))]
assert len(NOTES) == 4, "keep exactly four notes"
art += [(f"NOTE_{i + 1}", text(n, 300, 150, 40)) for i, n in enumerate(NOTES)]
art += [(f"D{i}", text([str(i)], 9, 16, 14)) for i in range(10)] + [("PERCENT", text(["%"], 13, 16, 13))]
art += [(f"N{i}", text([str(i)], 22, 40, 34)) for i in range(10)] + [("COLON", text([":"], 12, 40, 34)), ("SLASH", text(["/"], 9, 16, 14))]
LABELS = [  # name, words, width, height, largest letter size
    ("SLEEP", "Ngủ", 60, 24, 18), ("WAKE", "Dậy", 60, 24, 18), ("FEED", "Ăn", 60, 24, 18),
    ("HUG", "Ôm", 60, 24, 18), ("PLAY", "Chơi", 60, 24, 18), ("MENU", "Cài đặt", 60, 24, 18),
    ("QUIET", "Nhỏ", 60, 24, 18), ("LOUD", "To", 60, 24, 18), ("VOICE", "Ghi âm", 60, 24, 18),
    ("MORE", "Thêm", 60, 24, 18), ("WHO", "Nhân vật", 60, 24, 18), ("LANG", "Ngôn ngữ", 60, 24, 18),
    ("GAME", "Trò chơi", 60, 24, 18), ("LIGHT", "Màu đèn", 60, 24, 18), ("RADIO", "Đài", 60, 24, 18), ("PREV", "Trước", 60, 24, 18), ("RADIO_TITLE", "Đài phát thanh", 300, 44, 34), ("ALARM", "Báo thức", 60, 24, 18), ("HOUR", "Giờ", 60, 24, 18), ("MINUTE", "Phút", 60, 24, 18),
    ("TURN_ON", "Bật", 60, 24, 18), ("TURN_OFF", "Tắt", 60, 24, 18), ("TRY", "Thử", 60, 24, 18), ("SNOOZE", "+5 phút", 60, 24, 18), ("MUTE", "Tắt tiếng", 60, 24, 18), ("UNMUTE", "Bật tiếng", 60, 24, 18), ("BACK", "Về", 60, 24, 18),
    ("DELETE", "Xóa", 60, 24, 18), ("NEXT", "Tiếp", 60, 24, 18), ("RECORD", "Ghi", 60, 24, 18),
    ("STOP", "Dừng", 60, 24, 18), ("LISTEN", "Phát", 60, 24, 18),
    ("REC_TITLE", "Ghi âm", 170, 40, 30), ("REC_NONE", "Chưa có bản ghi", 170, 26, 18),
    ("REC_READY", "Sẵn sàng", 170, 26, 18), ("REC_ON", "Đang ghi...", 170, 26, 18),
    ("REC_PLAYING", "Đang phát...", 170, 26, 18), ("REC_WAIT", "Đợi chút...", 170, 26, 18),
    ("REC_FULL", "Đầy bộ nhớ", 170, 26, 18), ("REC_SURE", "Bấm Xóa lần nữa", 170, 26, 18),
    ("FULL", "No", 40, 18, 14), ("FUN", "Vui", 40, 18, 14), ("REST", "Khỏe", 40, 18, 14),
    ("HELLO", "Chào", 140, 40, 34), ("HELLO_NAME", "Nugget!", 140, 40, 34),
    ("SETTINGS", "Cài đặt", 300, 44, 34), ("MORE_TITLE", "Thêm", 300, 44, 34), ("VOLUME", "Âm lượng", 150, 30, 22), ("MUTED", "Đã tắt tiếng", 150, 30, 22),
    ("OFF_HINT", "Giữ nút đỏ 6 giây để tắt máy", 300, 26, 18), ("CLOSE", "Bấm nút bất kỳ để đóng", 300, 26, 16),
]
art += [("L_" + n, text([t], w, h, big)) for n, t, w, h, big in LABELS]
ENGLISH = {  # the same words in English, by name
    "SLEEP": "Sleep",
    "WAKE": "Wake",
    "FEED": "Feed",
    "HUG": "Hug",
    "PLAY": "Play",
    "MENU": "Settings",
    "QUIET": "Quieter",
    "LOUD": "Louder",
    "VOICE": "Voice",
    "MORE": "More",
    "WHO": "Swap",
    "LANG": "Language",
    "GAME": "Game", "LIGHT": "Lights", "RADIO": "Radio", "PREV": "Previous", "RADIO_TITLE": "Radio",
    "ALARM": "Alarm",
    "HOUR": "Hour",
    "MINUTE": "Minute",
    "TURN_ON": "On",
    "TURN_OFF": "Off",
    "TRY": "Test",
    "SNOOZE": "+5 min",
    "MUTE": "Mute",
    "UNMUTE": "Unmute",
    "BACK": "Back",
    "DELETE": "Delete",
    "NEXT": "Next",
    "RECORD": "Record",
    "STOP": "Stop",
    "LISTEN": "Listen",
    "REC_TITLE": "Recorder",
    "REC_NONE": "No recordings yet",
    "REC_READY": "Ready",
    "REC_ON": "Recording...",
    "REC_PLAYING": "Playing...",
    "REC_WAIT": "One moment...",
    "REC_FULL": "Memory is full",
    "REC_SURE": "Press Delete again",
    "FULL": "Food",
    "FUN": "Fun",
    "REST": "Rest",
    "HELLO": "Hello",
    "HELLO_NAME": "Nugget!",
    "SETTINGS": "Settings",
    "MORE_TITLE": "More",
    "VOLUME": "Volume",
    "MUTED": "Sound is off",
    "OFF_HINT": "Hold red for 6 seconds to switch off",
    "CLOSE": "Press any button to close",
}
art += [("E_" + n, text([ENGLISH[n]], w, h, big)) for n, t, w, h, big in LABELS]        # same order


def palette(im):
    """Up to 256 colours for a picture, and which one each pixel has. Saves half the space."""
    flat = Image.new("RGB", im.size, (128, 100, 90))
    solid = im.getchannel("A").point(lambda a: 255 if a > 8 else 0)
    flat.paste(im.convert("RGB"), (0, 0), solid)
    q = flat.quantize(256, method=Image.Quantize.MEDIANCUT, kmeans=4, dither=Image.Dither.NONE)
    at = list(q.tobytes())
    raw = q.getpalette()
    return [(raw[3 * i] >> 3) << 11 | (raw[3 * i + 1] >> 2) << 5 | raw[3 * i + 2] >> 3 for i in range(max(at) + 1)], at


defs, table, enum = [], [], []
for name, im in art:
    px = [im.getpixel((x, y)) for y in range(im.height) for x in range(im.width)]
    alpha = [(p[3] + 8) // 17 for p in px]
    alpha += [0] * (len(alpha) % 2)
    a = ",".join(str(alpha[i] | alpha[i + 1] << 4) for i in range(0, len(alpha), 2))
    low = name.lower()
    defs.append(f"static const uint8_t {low}_a[] = {{{a}}};")
    if name in ("TITLE", "TITLE_GOLD", "TITLE_GOLD_EN") or (name in ("PERCENT", "COLON", "SLASH", *(f"{k}{i}" for i in range(10) for k in "DN")) or name.startswith(("NOTE_", "L_", "E_"))):
        rgb = "0, 0"
    else:
        colors, at = palette(im)
        defs.append(f"static const uint16_t {low}_p[] = {{{','.join(map(str, colors))}}};")
        defs.append(f"static const uint8_t {low}_c[] = {{{','.join(map(str, at))}}};")
        rgb = f"{low}_c, {low}_p"
    table.append(f"    [ART_{name}] = {{{im.width}, {im.height}, {rgb}, {low}_a}},")
    enum.append(f"    ART_{name},")
out = HERE / "display"
(out / "art.h").write_text(
    "/* Generated by gen_art.py */\n#ifndef ART_H\n#define ART_H\n#include <stdint.h>\n"
    "typedef struct { uint16_t w, h; const uint8_t *index; const uint16_t *palette; const uint8_t *alpha; } art_t; /* index 0: one-colour text */\n"
    "enum {\n" + "\n".join(enum) + "\n    ART_COUNT\n};\nextern const art_t art[ART_COUNT];\n#endif\n")
(out / "art.c").write_text('/* Generated by gen_art.py */\n#include "art.h"\n' + "\n".join(defs)
                           + "\nconst art_t art[ART_COUNT] = {\n" + "\n".join(table) + "\n};\n")
sheet = Image.new("RGB", (5 * 146, 2 * 126 + 60 + 160), (52, 20, 48))
for i, (name, im) in enumerate(art[:10]):
    sheet.paste(im, (i % 5 * 146 + 5, i // 5 * 126 + 5), im)
x = 5
for name, im in [a for a in art[20:29] if a[0] != "WELCOME"]:
    sheet.paste(im, (x, 262), im); x += im.width + 14
pics = dict(art)
sheet.paste(pics["NOTE_1"], (5, 312), pics["NOTE_1"]); sheet.paste(pics["NOTE_2"], (320, 312), pics["NOTE_2"])
sheet.save(HERE / "art_preview.png")
print("art bytes:", sum(i.width * i.height // 2 for _, i in art) + sum(i.width * i.height + 512 for n, i in art if n.startswith(("FACE", "NUG", "WELCOME"))))
