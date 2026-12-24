#!/usr/bin/env python3
"""Draws everything on screen: her, her props, the title and the love notes.

Edit TITLE and NOTES (any accents work), then run this and rebuild.
Writes display/art.c, display/art.h and a preview picture, art_preview.png.
"""
import math
import pathlib
from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

TITLE = "Công chúa"         # the pink character; in English below
NOTES = [  # one per filled heart meter, up to 4 short lines each
    ["Em là ánh nắng", "của anh"],
    ["Nhớ lần đầu", "mình gặp nhau", "không em?"],
    ["Anh thích", "nụ cười của em"],
    ["Anh yêu em,", "Cục dàng!"],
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


def p_pacifier():
    img, d = canvas(26, 22)
    ell(d, 13, 9, 11.5, 7.5, fill=(255, 238, 246, 255), outline=(196, 70, 120, 255), width=1.8)
    ell(d, 13, 14.5, 5, 5, outline=(196, 70, 120, 255), width=2.2)
    ell(d, 13, 9, 3.8, 3.4, fill=(255, 130, 180, 255), outline=(196, 70, 120, 255), width=1.4)
    return img


def p_star():
    img, d = canvas(18, 18)
    d.polygon([((9 + (8 if k % 2 == 0 else 2.6) * math.sin(k * math.pi / 4)) * S,
                (9 - (8 if k % 2 == 0 else 2.6) * math.cos(k * math.pi / 4)) * S) for k in range(8)],
              fill=(255, 245, 170, 255))
    return img


def curve(d, pts, w0, w1, fill):
    """A tapering lock of hair through three or four Bezier points."""
    for i in range(61):
        t = i / 60
        q = [tuple(p) for p in pts]
        while len(q) > 1:
            q = [((1 - t) * a[0] + t * b[0], (1 - t) * a[1] + t * b[1]) for a, b in zip(q, q[1:])]
        w = (w0 + (w1 - w0) * t) / 2
        ell(d, q[0][0], q[0][1], w, w, fill=fill)


def poly(d, pts, fill, width=2.4):
    p = [(x * S, y * S) for x, y in pts]
    d.polygon(p, fill=fill)
    if width:
        line(d, list(pts) + [pts[0]], width, LINE)


LINE = (92, 44, 62, 255)
HAIR, HAIR_LIGHT = (36, 28, 38, 255), (84, 68, 92, 255)
SKIN, SILVER, GEM = (255, 224, 204, 255), (226, 230, 244, 255), (255, 84, 150, 255)
DRESS, DRESS_LIGHT, DRESS_DARK, GLOVE = (255, 190, 214, 255), (255, 218, 232, 255), (244, 150, 186, 255), (255, 172, 204, 255)


def sparkle(d, x, y, r, fill=(255, 255, 255, 255)):
    d.polygon([((x + (r if k % 2 == 0 else r * .3) * math.sin(k * math.pi / 4)) * S,
                (y - (r if k % 2 == 0 else r * .3) * math.cos(k * math.pi / 4)) * S) for k in range(8)], fill=fill)


def gem(d, x, y, r):
    ell(d, x - r * .5, y - r * .25, r * .62, r * .62, fill=GEM)
    ell(d, x + r * .5, y - r * .25, r * .62, r * .62, fill=GEM)
    d.polygon([((x - r * 1.05) * S, y * S), ((x + r * 1.05) * S, y * S), (x * S, (y + r * 1.25) * S)], fill=GEM)
    ell(d, x - r * .5, y - r * .4, r * .22, r * .22, fill=(255, 220, 236, 255))


def p_chibi():
    img, d = canvas(150, 196)
    # hair behind the head
    ell(d, 76, 64, 46, 43, fill=HAIR)
    ell(d, 108, 86, 13, 15, fill=HAIR)                                  # low bun
    # legs and shoes
    for x in (65, 87):
        d.rectangle([(x - 5) * S, 168 * S, (x + 5) * S, 184 * S], fill=SKIN)
        ell(d, x, 187, 9, 6, fill=DRESS_DARK, outline=LINE, width=2.2)
    # skirt
    skirt = [(59, 134), (48, 148), (38, 164), (33, 176)]
    hem = [(33 + 86 * i / 24, 176 + 4 * abs(math.sin(i * math.pi / 4))) for i in range(25)]
    poly(d, skirt + hem + [(119, 176), (114, 164), (104, 148), (93, 134)], DRESS)
    for a, b in (((66, 138), (55, 174)), ((76, 138), (76, 176)), ((86, 138), (97, 174))):
        line(d, [a, b], 2, DRESS_DARK)
    for i in range(9):
        ell(d, 40 + i * 9, 170, 1.7, 1.7, fill=(255, 255, 255, 255))
    # neck, bodice, puffy sleeves
    d.rectangle([69 * S, 96 * S, 83 * S, 114 * S], fill=SKIN)
    poly(d, [(58, 110), (66, 107), (76, 111), (86, 107), (94, 110), (92, 136), (60, 136)], DRESS_LIGHT)
    for y in (117, 123, 129):
        ell(d, 76, y, 1.5, 1.5, fill=DRESS_DARK)
    for x0, x1 in ((66, 67), (86, 85)):
        line(d, [(x0, 112), (x1, 133)], 1.6, DRESS_DARK)
    line(d, [(60, 136), (92, 136)], 4, DRESS_DARK)
    # her right arm, up with the wand
    line(d, [(33, 116), (24, 58)], 3.4, LINE); line(d, [(33, 116), (24, 58)], 2, SILVER)
    line(d, [(56, 116), (43, 124), (35, 108)], 12.5, LINE); line(d, [(56, 116), (43, 124), (35, 108)], 8.5, GLOVE)
    ell(d, 33, 104, 7.5, 7.5, fill=GLOVE, outline=LINE, width=2)
    ell(d, 23, 47, 9, 12, outline=LINE, width=4.4); ell(d, 23, 47, 8.2, 11.2, outline=SILVER, width=2.6)
    gem(d, 23, 47, 5); ell(d, 21, 33, 3, 3, fill=GEM)
    # her left hand on her heart
    line(d, [(95, 116), (103, 127), (85, 124)], 12.5, LINE); line(d, [(95, 116), (103, 127), (85, 124)], 8.5, GLOVE)
    ell(d, 83, 122, 7, 6.5, fill=GLOVE, outline=LINE, width=2)
    ell(d, 56, 112, 9, 8, fill=DRESS, outline=LINE, width=2.2); ell(d, 96, 112, 9, 8, fill=DRESS, outline=LINE, width=2.2)
    for i in range(7):                                                   # pearls
        a = math.radians(20 + i * 140 / 6)
        ell(d, 76 - 10 * math.cos(a), 99 + 7 * math.sin(a), 1.8, 1.8, fill=(255, 255, 255, 255), outline=(214, 190, 204, 255), width=.5)
    # face
    ell(d, 76, 68, 37, 32, fill=SKIN, outline=LINE, width=2.2)
    for x in (52, 100):
        ell(d, x, 80, 8, 5, fill=(255, 168, 176, 255))
    for x, s in ((60, -1), (92, 1)):                                     # closed, happy eyes
        arc(d, x, 68, 8.5, 6.5, 12, 168, 3, HAIR)
        line(d, [(x + 8 * s, 70), (x + 11.5 * s, 72.5)], 2, HAIR)
        line(d, [(x + 5.5 * s, 73), (x + 8 * s, 76.5)], 2, HAIR)
        arc(d, x, 58, 7, 3, 205, 335, 1.8, (90, 66, 76, 255))
    arc(d, 76, 83, 7, 5, 15, 165, 2.8, (222, 82, 104, 255))
    ell(d, 76, 77, 1.3, 1, fill=(240, 172, 160, 255))
    # fringe and the loose strands
    top = Image.new("L", img.size, 0)
    t = ImageDraw.Draw(top)
    ell(t, 76, 62, 46, 42, fill=255)
    t.rectangle([0, 58 * S, 150 * S, 196 * S], fill=0)
    gap = Image.new("L", img.size, 0)
    ell(ImageDraw.Draw(gap), 80, 70, 31, 25, fill=255)
    img.paste(HAIR, (0, 0), ImageChops.subtract(top, gap))
    d = ImageDraw.Draw(img)
    curve(d, [(70, 26), (52, 34), (50, 48), (46, 60)], 14, 4, HAIR)
    curve(d, [(74, 28), (66, 40), (66, 50), (70, 60)], 11, 2, HAIR)
    curve(d, [(78, 28), (80, 40), (80, 48), (84, 57)], 10, 2, HAIR)
    curve(d, [(80, 26), (100, 34), (102, 48), (106, 62)], 15, 4, HAIR)
    curve(d, [(40, 48), (28, 74), (44, 88), (33, 108)], 9, 2, HAIR)
    curve(d, [(42, 60), (38, 80), (50, 92), (44, 104)], 5, 1.5, HAIR)
    curve(d, [(111, 48), (122, 74), (104, 88), (114, 108)], 9, 2, HAIR)
    curve(d, [(56, 32), (47, 40), (43, 50)], 3, 1, HAIR_LIGHT)
    curve(d, [(98, 33), (107, 42), (110, 52)], 3, 1, HAIR_LIGHT)
    # tiara
    base = [(54 + 44 * i / 12, 27 - 7 * math.sin(math.pi * i / 12)) for i in range(13)]
    for x, y, h in ((60, 24, 9), (68, 21, 13), (84, 21, 13), (92, 24, 9)):
        line(d, [(x - 5, y), (x, y - h), (x + 5, y)], 4, LINE)
    line(d, [(68, 20), (76, 3), (84, 20)], 4.4, LINE); line(d, base, 5.4, LINE)
    for x, y, h in ((60, 24, 9), (68, 21, 13), (84, 21, 13), (92, 24, 9)):
        line(d, [(x - 5, y), (x, y - h), (x + 5, y)], 2.2, SILVER); ell(d, x, y - h, 2.2, 2.2, fill=GEM)
    line(d, [(68, 20), (76, 3), (84, 20)], 2.6, SILVER); line(d, base, 3.2, SILVER)
    gem(d, 76, 13, 4.6)
    sparkle(d, 10, 28, 6); sparkle(d, 40, 26, 5); sparkle(d, 9, 66, 4, (255, 190, 220, 255)); sparkle(d, 136, 34, 6, (255, 190, 220, 255))
    return img


# ---- her: the pet ----
GW, GH = 136, 134
JADE, JEWEL = (110, 178, 140, 255), (248, 248, 255, 255)
IRIS, MOUTH = (92, 52, 40, 255), (150, 40, 62, 255)
LIP = (226, 84, 110, 255)


def limb(d, pts, bare=0):
    """An arm in a long pink glove; `bare` is where the glove starts along it."""
    line(d, pts, 11, LINE)
    line(d, pts, 7, GLOVE)


def hand(d, x, y, bracelet=None):
    ell(d, x, y, 6, 6, fill=GLOVE, outline=LINE, width=1.8)
    if bracelet:
        line(d, bracelet, 2.4, JADE)


def wand(d, x, y, tilt):
    tx, ty = x + 26 * math.sin(tilt), y - 26 * math.cos(tilt)
    line(d, [(x, y), (tx, ty)], 3.6, LINE)
    line(d, [(x, y), (tx, ty)], 2, SILVER)
    ell(d, tx, ty - 5, 7, 8.5, outline=LINE, width=3.6)
    ell(d, tx, ty - 5, 6.4, 7.9, outline=SILVER, width=2.2)
    gem(d, tx, ty - 5, 3.8)


def girl(pose="down", face=None, blush=(255, 168, 176, 255), blush_r=6.5):
    img, d = canvas(GW, GH)
    cx = 68
    ell(d, cx, 50, 42, 39, fill=HAIR)                                  # hair behind
    ell(d, 100, 20, 14, 13, fill=HAIR)                                 # the bun
    arc(d, 100, 20, 8, 7, 190, 330, 1.8, HAIR_LIGHT)
    for x in (59, 77):                                                 # legs, shoes with bows
        d.rectangle([(x - 4) * S, 116 * S, (x + 4) * S, 126 * S], fill=SKIN)
        ell(d, x, 127, 8, 5, fill=DRESS_LIGHT, outline=LINE, width=1.8)
        gem(d, x, 125, 2.2)
    if pose == "up":
        for a in ([(52, 92), (34, 88), (24, 74)], [(84, 92), (102, 88), (112, 74)]):
            limb(d, a)
    elif pose == "down":
        limb(d, [(52, 92), (38, 100), (30, 92)])
        limb(d, [(84, 92), (97, 99), (102, 108)])
    elif pose == "hips":
        limb(d, [(52, 92), (35, 99), (49, 108)])
        limb(d, [(84, 92), (101, 99), (87, 108)])
    # dress
    hem = [(39 + 58 * i / 20, 116 + 3 * abs(math.sin(i * math.pi / 4))) for i in range(21)]
    poly(d, [(56, 100), (46, 108), (39, 116)] + hem + [(97, 116), (90, 108), (80, 100)], DRESS, 2)
    for a, b in (((62, 104), (55, 115)), ((68, 104), (68, 116)), ((74, 104), (81, 115))):
        line(d, [a, b], 1.5, DRESS_DARK)
    for i in range(7):
        ell(d, 44 + i * 8, 112.5, 1.2, 1.2, fill=JEWEL)
    d.rectangle([63 * S, 78 * S, 73 * S, 90 * S], fill=SKIN)
    poly(d, [(54, 88), (61, 86), (68, 89), (75, 86), (82, 88), (81, 102), (55, 102)], DRESS_LIGHT, 2)
    line(d, [(55, 102), (81, 102)], 3, DRESS_DARK)
    for s in (-1, 1):                                                  # waist bow
        poly(d, [(68, 102), (68 + 8 * s, 98), (68 + 8 * s, 106)], GEM, 1.2)
    ell(d, 68, 102, 2, 2, fill=GEM, outline=LINE, width=1)
    for x in (53, 83):
        ell(d, x, 90, 7.5, 6.5, fill=DRESS, outline=LINE, width=1.8)
    # head
    ell(d, cx, 54, 35, 29.5, fill=SKIN, outline=LINE, width=1.8)
    for i in range(7):                                                 # necklace
        a = math.radians(25 + i * 130 / 6)
        ell(d, 68 - 8.5 * math.cos(a), 81.5 + 5.5 * math.sin(a), 1.4, 1.4, fill=JEWEL, outline=(198, 180, 196, 255), width=.5)
    for x in (36.5 + blush_r, 99.5 - blush_r):
        ell(d, x, 67, blush_r, blush_r * .62, fill=blush)
    ell(d, cx, 65, 1.1, .9, fill=(240, 168, 156, 255))
    if face:
        face(d)
    # fringe: hair cap minus a face opening, wisps, long loose strands
    cap = Image.new("L", img.size, 0)
    t = ImageDraw.Draw(cap)
    ell(t, cx, 50, 42, 39, fill=255)
    t.rectangle([0, 50 * S, GW * S, GH * S], fill=0)
    hole = Image.new("L", img.size, 0)
    ell(ImageDraw.Draw(hole), 70, 58, 30, 24, fill=255)
    img.paste(HAIR, (0, 0), ImageChops.subtract(cap, hole))
    d = ImageDraw.Draw(img)
    curve(d, [(64, 18), (48, 26), (44, 38), (40, 50)], 13, 3, HAIR)
    curve(d, [(66, 20), (58, 30), (58, 40), (61, 48)], 10, 1.6, HAIR)
    curve(d, [(70, 20), (70, 30), (71, 38), (75, 46)], 9, 1.6, HAIR)
    curve(d, [(72, 18), (90, 26), (94, 38), (97, 51)], 13, 3, HAIR)
    curve(d, [(34, 40), (24, 62), (39, 74), (29, 92)], 8, 1.4, HAIR)
    curve(d, [(36, 52), (33, 68), (43, 78), (38, 88)], 4, 1.2, HAIR)
    curve(d, [(101, 40), (112, 62), (97, 74), (107, 92)], 8, 1.4, HAIR)
    curve(d, [(48, 23), (39, 31), (35, 41)], 2.4, .8, HAIR_LIGHT)
    curve(d, [(84, 21), (93, 28), (98, 38)], 2.4, .8, HAIR_LIGHT)
    # tiara
    base = [(50 + 36 * i / 12, 18.5 - 5 * math.sin(math.pi * i / 12)) for i in range(13)]
    side = ((55, 16, 6), (62, 14, 8), (74, 14, 8), (81, 16, 6))
    for w, col in ((3.6, LINE), (1.9, SILVER)):
        for x, y, h in side:
            line(d, [(x - 4, y), (x, y - h), (x + 4, y)], w, col)
        line(d, [(62, 14), (68, 2.4), (74, 14)], w + .3, col)
        line(d, base, w + .8, col)
    for x, y, h in side:
        ell(d, x, y - h, 1.6, 1.6, fill=GEM)
    gem(d, 68, 9, 3.6)
    # hands go on last
    if pose == "up":
        wand(d, 112, 72, .35)
        hand(d, 24, 72, [(23, 80), (31, 77)]); hand(d, 112, 72)
    elif pose == "down":
        wand(d, 29, 90, -.4)
        hand(d, 29, 90); hand(d, 102, 109, [(96, 104), (103, 101)])
    elif pose == "hips":
        hand(d, 50, 108); hand(d, 86, 108)
    elif pose == "hug":
        limb(d, [(50, 93), (42, 92), (43, 77)]); limb(d, [(86, 93), (94, 92), (93, 77)])
        hand(d, 43, 75); hand(d, 93, 75, [(89, 83), (97, 83)])
    elif pose == "rest":
        limb(d, [(52, 93), (55, 101), (66, 97)]); limb(d, [(84, 93), (81, 101), (70, 97)])
        hand(d, 65, 96); hand(d, 71, 96)
    return img


def sticker(img):
    """A pale pink edge, so black hair shows up on a dark background."""
    edge = img.getchannel("A").filter(ImageFilter.GaussianBlur(1.6 * S)).point(lambda a: min(255, a * 5) if a > 12 else 0)
    out = Image.new("RGBA", img.size, (255, 176, 208, 0))
    out.putalpha(edge)
    return Image.alpha_composite(out, img)


def look(d, dx=0, dy=0, lid=0):
    """Open eyes; `lid` lowers the upper lids."""
    for x, s in ((53, -1), (83, 1)):
        ell(d, x, 56, 7.2, 8, fill=(255, 255, 255, 255))
        ell(d, x + dx, 56.5 + dy, 6, 7.4, fill=IRIS)
        ell(d, x + dx, 56.5 + dy, 3.6, 5, fill=(30, 18, 22, 255))
        ell(d, x + dx - 2, 53.4 + dy + lid / 2, 2.1, 2.3, fill=(255, 255, 255, 255))
        ell(d, x + dx + 2.2, 60 + dy, 1.2, 1.2, fill=(255, 255, 255, 255))
        top = 56 + lid
        if lid:
            d.rectangle([(x - 9) * S, 46 * S, (x + 9) * S, top * S], fill=SKIN)
            line(d, [(x - 8, top), (x + 8, top)], 2.8, HAIR)
            line(d, [(x + 8 * s, top), (x + 11 * s, top + 1)], 2, HAIR)
        else:
            arc(d, x, 56, 8, 8.4, 196, 344, 2.8, HAIR)
            line(d, [(x + 7.4 * s, 53), (x + 11 * s, 50.4)], 2, HAIR)


def closed(d, up=False):
    for x, s in ((53, -1), (83, 1)):
        if up:
            arc(d, x, 60, 7.5, 6.5, 195, 345, 2.8, HAIR)               # happy squeeze
        else:
            arc(d, x, 54, 7.5, 5.5, 12, 168, 2.8, HAIR)
            line(d, [(x + 6.8 * s, 56), (x + 10 * s, 58.2)], 1.8, HAIR)
            line(d, [(x + 4.4 * s, 58.6), (x + 6.4 * s, 61.6)], 1.8, HAIR)


def brows(d, inner, outer):
    for x, s in ((53, -1), (83, 1)):
        line(d, [(x - 6 * s, 44.5 + inner), (x + 6 * s, 44.5 + outer)], 2, (74, 52, 62, 255))


def grin(d, r=6):
    d.pieslice([(68 - r) * S, (71 - r) * S, (68 + r) * S, (71 + r) * S], 0, 180, fill=MOUTH, outline=LIP, width=int(1.6 * S))


def g_happy():
    return girl("down", lambda d: (look(d), arc(d, 68, 70, 5.5, 4, 15, 165, 2.4, LIP)))


def g_blink():
    return girl("down", lambda d: (closed(d), arc(d, 68, 70, 5.5, 4, 15, 165, 2.4, LIP)))


def g_hungry():
    return girl("rest", lambda d: (look(d, 0, -1), brows(d, -2, 2),
                                   ell(d, 68, 74, 4.2, 3.4, fill=MOUTH, outline=LIP, width=1.6),
                                   ell(d, 74, 78, 1.8, 3, fill=(130, 205, 255, 255))))


def g_sulky():
    return girl("hips", lambda d: (look(d, 2.4, 0, -3.4), brows(d, 3.4, -1),
                                   arc(d, 68, 77, 4.4, 4, 200, 340, 2.6, LIP)), (255, 128, 136, 255), 9)


def g_sleepy():
    return girl("rest", lambda d: (look(d, 0, 1, 1.5), ell(d, 68, 74, 3.6, 3, fill=MOUTH, outline=LIP, width=1.6)))


def g_asleep():
    return girl("rest", lambda d: (closed(d), ell(d, 68, 73, 2.3, 2.3, fill=MOUTH, outline=LIP, width=1.4)))


def g_eat():
    return girl("up", lambda d: (look(d), ell(d, 68, 74, 7.5, 7, fill=MOUTH, outline=LIP, width=1.8),
                                 ell(d, 68, 77.6, 4.4, 2.4, fill=PINK)))


def g_chew():
    return girl("down", lambda d: (closed(d, True), line(d, [(61, 73), (64.5, 71), (68, 73), (71.5, 71), (75, 73)], 2.2, LIP)),
                (255, 146, 156, 255), 9)


def g_love():
    return girl("hug", lambda d: (closed(d, True), grin(d)), (255, 128, 146, 255), 8)


def g_play():
    return girl("up", lambda d: (look(d), grin(d, 7)))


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


FACES = [("HAPPY", g_happy), ("BLINK", g_blink), ("HUNGRY", g_hungry), ("SULKY", g_sulky), ("SLEEPY", g_sleepy),
         ("ASLEEP", g_asleep), ("EAT", g_eat), ("CHEW", g_chew), ("LOVE", g_love), ("PLAY", g_play)]
art = [("FACE_" + n, shrink(sticker(f()))) for n, f in FACES]
art += [("NUG_" + n, shrink(f())) for n, f in (
    ("HAPPY", f_happy), ("BLINK", f_blink), ("HUNGRY", f_hungry), ("SULKY", f_sulky), ("SLEEPY", f_sleepy),
    ("ASLEEP", f_asleep), ("EAT", f_eat), ("CHEW", f_chew), ("LOVE", f_love), ("PLAY", f_play))]    # same order as FACES
art += [("HEART", shrink(heart_shape(22, (255, 70, 100, 255), (120, 10, 40, 255)))),
        ("HEART_EMPTY", shrink(heart_shape(22, (70, 24, 48, 255), (140, 70, 100, 255)))),
        ("BOWL", shrink(p_bowl())), ("Z", shrink(p_z())), ("MUSIC", shrink(p_note())), ("STAR", shrink(p_star())), ("PACIFIER", shrink(p_pacifier())), ("CHIBI", shrink(p_chibi())), ("BOLT", shrink(p_bolt())),
        ("TITLE", text([TITLE], 150, 36, 30)), ("TITLE_EN", text(["Princess"], 150, 36, 30)), ("TITLE_GOLD", text(["Cục vàng"], 150, 36, 30)), ("TITLE_GOLD_EN", text(["Gold nugget"], 150, 36, 30))]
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
    ("HELLO", "Chào", 140, 40, 34), ("HELLO_NAME", "Cục dàng!", 140, 40, 34),
    ("SETTINGS", "Cài đặt", 300, 44, 34), ("MORE_TITLE", "Thêm", 300, 44, 34), ("VOLUME", "Âm lượng", 150, 30, 22), ("MUTED", "Đã tắt tiếng", 150, 30, 22),
    ("OFF_HINT", "Giữ nút đỏ 6 giây để tắt máy", 300, 26, 18), ("CLOSE", "Bấm nút bất kỳ để đóng", 300, 26, 16),
    ("RANDOM", "Bất kỳ", 60, 24, 18), ("UP", "Lên", 60, 24, 18), ("DOWN", "Xuống", 60, 24, 18), ("OPEN", "Mở", 60, 24, 18), ("CHANGE", "Đổi", 60, 24, 18),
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
    "HELLO_NAME": "Cục dàng!",
    "SETTINGS": "Settings",
    "MORE_TITLE": "More",
    "VOLUME": "Volume",
    "MUTED": "Sound is off",
    "OFF_HINT": "Hold red for 6 seconds to switch off",
    "CLOSE": "Press any button to close",
    "RANDOM": "Random", "UP": "Up", "DOWN": "Down", "OPEN": "Open", "CHANGE": "Change",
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
    if name in ("TITLE", "TITLE_EN", "TITLE_GOLD", "TITLE_GOLD_EN") or (name in ("PERCENT", "COLON", "SLASH", *(f"{k}{i}" for i in range(10) for k in "DN")) or name.startswith(("NOTE_", "L_", "E_"))):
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
for name, im in [a for a in art[20:29] if a[0] != "CHIBI"]:
    sheet.paste(im, (x, 262), im); x += im.width + 14
pics = dict(art)
sheet.paste(pics["NOTE_1"], (5, 312), pics["NOTE_1"]); sheet.paste(pics["NOTE_2"], (320, 312), pics["NOTE_2"])
p_chibi().save(HERE / "chibi.png")
sheet.save(HERE / "art_preview.png")
print("art bytes:", sum(i.width * i.height // 2 for _, i in art) + sum(i.width * i.height + 512 for n, i in art if n.startswith(("FACE", "NUG", "CHIBI"))))
