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
    if LOOK == "NIGHT":                                                # bare shoulders, then long gloves with bands
        line(d, [pts[0], tuple(p + (q - p) * .4 for p, q in zip(pts[0], pts[1]))], 7, SKIN)
        for t in (.5, .86):
            x, y = (p + (q - p) * t for p, q in zip(pts[0], pts[1]))
            ell(d, x, y, 3.7, 3.7, fill=DRESS_DARK)
    if LOOK == "QIPAO":                                                # bare arms, the fur stole over them, short black gloves
        a, b = pts[0], pts[1]
        at = lambda t: tuple(p + (q - p) * t for p, q in zip(a, b))
        line(d, [a, b], 7, SKIN)
        for w, c in ((3, LINE), (0, (204, 158, 104, 255))):
            curve(d, [at(-.1), at(.4), at(.9)], 10 + w, 13 + w, c)
            for k in range(6):                                         # shaggy edges
                x, y = at(.02 + k * .17)
                ell(d, x + (3 if k % 2 else -3), y + 4.4, 3.6 + w / 2, 4.4 + w / 2, fill=c)
        for t, c in ((.05, (142, 94, 56, 255)), (.22, (250, 226, 186, 255)), (.4, (142, 94, 56, 255)), (.58, (250, 226, 186, 255)), (.76, (142, 94, 56, 255))):
            x, y = at(t)
            line(d, [(x - 1, y - 3), (x, y + 5)], 1.5, c)
    if SLEEVE:
        (a, b), (x, y) = pts[-2], pts[-1]
        long = math.hypot(x - a, y - b) or 1
        ux, uy = (x - a) / long, (y - b) / long
        wide = {"AODAI": 6.5, "HANFU": 10, "SHANGHAI": 9.5, "ROSE": 4.8, "NOIR": 7, "NAVY": 8.5, "TET": 7.5, "JADE": 7.5, "GRAD": 9.5, "NHATBINH": 11, "SCHOOL": 5.4, "CHOIR": 10, "PURPLE": 5, "TRENCH": 7.5, "OFFICE": 7, "PILATES": 4.8, "DEER": 7.5, "BLONDE": 7.5, "LEOPARD": 8, "ROBE": 8.5, "SPICY": 6.5, "JEWEL": 7.5, "VARSITY": 8, "KITTY": 7.5, "MARKET": 7.5, "SCARF": 7.5, "KHANRAN": 7, "PALO": 8.5, "STRIPES": 8, "UMBRELLA": 8, "CHURCH": 8, "FURSCARF": 8.5, "NEWSBOY": 8.5, "BOWS": 9.5, "WHARF": 7, "DAISY": 8, "EMBROID": 9.5, "TEAL": 7, "GARDEN": 7.5, "LIGHTS": 9, "DENIM": 8.5, "SWEATER": 8.5, "HEARTS": 9, "SNOWY": 10}[LOOK]
        for w, c in ((3.2, FUR_SHADE if LOOK == "SHANGHAI" else LINE), (0, SLEEVE)):
            curve(d, [pts[0], pts[1], (x - ux * 2, y - uy * 2)] if len(pts) > 2 else pts, 9 + w, wide * 2 + w, c)
        if LOOK == "SHANGHAI":                                         # tufts of fur
            for k in range(5):
                t = .2 + k * .19
                q = [(1 - t) ** 2 * p0 + 2 * t * (1 - t) * p1 + t * t * p2 for p0, p1, p2 in zip(pts[0], pts[1], (x, y))]
                line(d, [(q[0] - 3, q[1] - 2), (q[0] + 1, q[1] + 2.5)], 1.3, FUR_SHADE)
        elif LOOK in ("ROSE", "GRAD", "SCHOOL", "CHOIR", "PURPLE", "TRENCH", "OFFICE", "PILATES", "DEER", "BLONDE", "ROBE", "JEWEL", "KITTY", "MARKET", "SCARF", "KHANRAN", "PALO", "STRIPES", "UMBRELLA", "CHURCH", "FURSCARF", "NEWSBOY", "BOWS", "WHARF", "EMBROID", "TEAL", "GARDEN", "LIGHTS", "SWEATER", "HEARTS", "SNOWY"):
            pass
        elif LOOK == "DENIM":                                          # turned-up cuffs
            line(d, [(x - uy * 6.4 - ux * 2, y + ux * 6.4 - uy * 2), (x + uy * 6.4 - ux * 2, y - ux * 6.4 - uy * 2)], 2.8, (176, 206, 238, 255))
        elif LOOK == "DAISY":                                          # navy cuffs
            line(d, [(x - uy * 6 - ux * 2, y + ux * 6 - uy * 2), (x + uy * 6 - ux * 2, y - ux * 6 - uy * 2)], 2.4, (48, 62, 114, 255))
        elif LOOK == "LEOPARD":
            for t in (.3, .6, .85):
                ell(d, pts[0][0] + (x - pts[0][0]) * t, pts[0][1] + (y - pts[0][1]) * t + (2 if t == .6 else -1), 2, 1.7, fill=CLOTH["LEOPARD"][2])
        elif LOOK in ("SPICY", "VARSITY"):                             # white cuffs
            line(d, [(x - uy * 5 - ux * 2, y + ux * 5 - uy * 2), (x + uy * 5 - ux * 2, y - ux * 5 - uy * 2)], 2, (250, 248, 250, 255))
        elif LOOK in ("NAVY", "TET", "JADE"):
            for q in ((x - ux * 5, y - uy * 5), ((a + pts[0][0]) / 2, (b + pts[0][1]) / 2)):
                bloom(d, *q, 2.8)
        elif LOOK == "NOIR":
            petals(d, x - ux * 5, y - uy * 5, 2.4, (146, 128, 160, 255), SLEEVE, SLEEVE); petals(d, (a + pts[0][0]) / 2, (b + pts[0][1]) / 2, 2.2, (146, 128, 160, 255), SLEEVE, SLEEVE)
        elif LOOK == "AODAI":
            ell(d, x - ux * 5, y - uy * 5, 1.8, 1.8, fill=(240, 140, 118, 255)); ell(d, (a + pts[0][0]) / 2, (b + pts[0][1]) / 2, 1.6, 1.6, fill=(240, 140, 118, 255))
        else:
            line(d, [(x - uy * 9 - ux * 2, y + ux * 9 - uy * 2), (x + uy * 9 - ux * 2, y - ux * 9 - uy * 2)], 1.6, (244, 170, 186, 255))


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


# ---- whole looks: other dresses ----
LOOK, SLEEVE = None, None
SAGE, WHITE_FUR, FUR_SHADE = (196, 216, 194, 255), (246, 242, 242, 255), (204, 194, 200, 255)
AMBER, FUR, FUR_IN = (176, 74, 30, 255), (250, 214, 210, 255), (246, 168, 172, 255)
CLOTH = {                                                              # dress, light, dark
    "SATIN": ((236, 212, 160, 255), (252, 238, 204, 255), (206, 172, 112, 255)),
    "MINT": ((190, 226, 208, 255), (222, 244, 232, 255), (140, 192, 170, 255)),
    "FLORAL": ((160, 206, 206, 255), (190, 226, 224, 255), (112, 166, 170, 255)),
    "BEACH": ((255, 246, 240, 255), (255, 250, 246, 255), (236, 134, 170, 255)),
    "BROCADE": ((250, 238, 232, 255), (255, 247, 242, 255), (222, 170, 178, 255)),
    "AODAI": ((200, 186, 222, 255), (218, 206, 236, 255), (158, 140, 190, 255)),
    "HANFU": ((250, 214, 218, 255), (255, 242, 238, 255), (232, 128, 142, 255)),
    "SHANGHAI": ((240, 216, 198, 255), (252, 234, 220, 255), (204, 166, 142, 255)),
    "LACE": ((248, 246, 252, 255), (255, 255, 255, 255), (200, 194, 216, 255)),
    "BEAR": ((140, 32, 54, 255), (158, 42, 66, 255), (100, 18, 38, 255)),
    "RUFFLE": ((250, 240, 214, 255), (255, 249, 232, 255), (214, 196, 156, 255)),
    "PALM": ((252, 244, 224, 255), (255, 251, 240, 255), (216, 200, 168, 255)),
    "ROSE": ((52, 44, 58, 255), (250, 210, 228, 255), (222, 160, 190, 255)),
    "NOIR": ((52, 42, 60, 255), (74, 60, 84, 255), (30, 22, 36, 255)),
    "ORCHID": ((52, 44, 58, 255), (255, 248, 236, 255), (222, 206, 184, 255)),
    "CAT": ((52, 44, 58, 255), (255, 252, 248, 255), (208, 200, 212, 255)),
    "COZY": ((214, 214, 220, 255), (58, 52, 64, 255), (166, 166, 178, 255)),
    "NAVY": ((44, 48, 100, 255), (60, 66, 126, 255), (28, 30, 70, 255)),
    "TET": ((250, 200, 210, 255), (255, 220, 226, 255), (222, 146, 168, 255)),
    "JADE": ((160, 200, 122, 255), (182, 216, 146, 255), (112, 156, 82, 255)),
    "DOTS": ((50, 42, 56, 255), (62, 54, 70, 255), (28, 22, 34, 255)),
    "GRAD": ((56, 50, 66, 255), (74, 66, 86, 255), (34, 28, 42, 255)),
    "CRUISE": ((62, 72, 108, 255), (255, 254, 252, 255), (206, 206, 218, 255)),
    "NHATBINH": ((250, 204, 206, 255), (255, 224, 222, 255), (224, 150, 160, 255)),
    "SCHOOL": ((250, 250, 255, 255), (255, 255, 255, 255), (196, 200, 222, 255)),
    "PAJAMA": ((255, 236, 236, 255), (255, 244, 240, 255), (226, 178, 196, 255)),
    "CHOIR": ((176, 28, 62, 255), (206, 48, 82, 255), (120, 12, 40, 255)),
    "PURPLE": ((78, 104, 156, 255), (46, 42, 54, 255), (84, 78, 98, 255)),
    "NIGHT": ((40, 40, 74, 255), (56, 56, 98, 255), (176, 30, 112, 255)),
    "QIPAO": ((168, 222, 198, 255), (196, 238, 220, 255), (244, 178, 212, 255)),
    "TRENCH": ((112, 56, 50, 255), (136, 72, 64, 255), (70, 32, 32, 255)),
    "RED": ((206, 28, 62, 255), (228, 58, 88, 255), (146, 12, 40, 255)),
    "PARADE": ((86, 124, 176, 255), (208, 30, 48, 255), (140, 12, 30, 255)),
    "SHELL": ((104, 136, 184, 255), (255, 255, 255, 255), (206, 206, 222, 255)),
    "BERET": ((248, 248, 252, 255), (44, 38, 56, 255), (92, 82, 108, 255)),
    "DINO": ((164, 108, 72, 255), (255, 246, 216, 255), (112, 68, 42, 255)),
    "OFFICE": ((44, 40, 60, 255), (252, 251, 255, 255), (198, 196, 216, 255)),
    "CALL": ((206, 204, 222, 255), (46, 42, 58, 255), (160, 156, 184, 255)),
    "BDAY": ((178, 184, 196, 255), (202, 208, 218, 255), (134, 140, 156, 255)),
    "GALLERY": ((50, 42, 58, 255), (70, 58, 80, 255), (120, 104, 134, 255)),
    "PILATES": ((172, 172, 168, 255), (234, 236, 248, 255), (178, 184, 212, 255)),
    "LEATHER": ((58, 52, 66, 255), (44, 38, 52, 255), (120, 112, 134, 255)),
    "PIANO": ((84, 120, 176, 255), (66, 66, 80, 255), (188, 190, 204, 255)),
    "SWAN": ((246, 242, 236, 255), (255, 253, 248, 255), (212, 202, 192, 255)),
    "DEER": ((216, 36, 48, 255), (255, 253, 250, 255), (214, 208, 214, 255)),
    "BLONDE": ((104, 136, 184, 255), (255, 253, 255, 255), (244, 96, 128, 255)),
    "LEOPARD": ((52, 44, 58, 255), (226, 182, 160, 255), (54, 46, 72, 255)),
    "BUTTERFLY": ((52, 44, 58, 255), (255, 255, 255, 255), (198, 200, 220, 255)),
    "ROBE": ((250, 246, 238, 255), (255, 253, 247, 255), (212, 202, 188, 255)),
    "SPICY": ((250, 248, 250, 255), (46, 42, 58, 255), (198, 192, 206, 255)),
    "REDHAIR": ((58, 52, 66, 255), (44, 38, 52, 255), (120, 112, 134, 255)),
    "JEWEL": ((40, 36, 50, 255), (46, 42, 56, 255), (104, 98, 122, 255)),
    "SHAWL": ((40, 36, 48, 255), (252, 248, 236, 255), (208, 200, 184, 255)),
    "VARSITY": ((48, 42, 58, 255), (44, 38, 52, 255), (112, 104, 130, 255)),
    "KITTY": ((52, 46, 60, 255), (236, 216, 192, 255), (198, 172, 146, 255)),
    "MARKET": ((46, 42, 62, 255), (255, 253, 252, 255), (206, 200, 216, 255)),
    "SCARF": ((48, 88, 82, 255), (255, 253, 252, 255), (204, 26, 48, 255)),
    "KHANRAN": ((44, 104, 68, 255), (52, 122, 78, 255), (30, 74, 50, 255)),
    "PALO": ((46, 42, 62, 255), (255, 253, 252, 255), (186, 28, 66, 255)),
    "CREAM": ((76, 100, 150, 255), (252, 246, 226, 255), (212, 200, 172, 255)),
    "RAINBOW": ((64, 58, 76, 255), (255, 253, 252, 255), (206, 200, 216, 255)),
    "PLAID": ((176, 36, 52, 255), (255, 253, 255, 255), (206, 200, 218, 255)),
    "COCO": ((246, 172, 166, 255), (255, 253, 248, 255), (214, 204, 200, 255)),
    "STRIPES": ((48, 58, 92, 255), (190, 214, 242, 255), (112, 152, 206, 255)),
    "SHORTHAIR": ((76, 100, 150, 255), (44, 38, 52, 255), (106, 98, 122, 255)),
    "UMBRELLA": ((46, 42, 58, 255), (190, 214, 242, 255), (112, 152, 206, 255)),
    "STRAW": ((92, 96, 74, 255), (106, 58, 54, 255), (72, 36, 36, 255)),
    "SILK": ((92, 96, 74, 255), (253, 246, 246, 255), (190, 116, 108, 255)),
    "SILKPJ": ((246, 238, 226, 255), (252, 246, 236, 255), (40, 36, 48, 255)),
    "STORE": ((46, 42, 62, 255), (44, 40, 52, 255), (240, 232, 236, 255)),
    "HEARTS": ((74, 96, 140, 255), (254, 246, 230, 255), (116, 166, 226, 255)),
    "BOAT": ((84, 124, 176, 255), (58, 146, 206, 255), (150, 214, 232, 255)),
    "LILY": ((92, 122, 168, 255), (255, 248, 232, 255), (240, 110, 158, 255)),
    "RIBBON": ((58, 64, 90, 255), (250, 250, 252, 255), (34, 30, 42, 255)),
    "SUNHAT": ((74, 168, 206, 255), (44, 40, 52, 255), (168, 222, 236, 255)),
    "SNOWY": ((56, 56, 74, 255), (250, 246, 242, 255), (150, 28, 56, 255)),
    "OCEAN": ((92, 146, 212, 255), (126, 176, 232, 255), (54, 98, 168, 255)),
    "CROCHET": ((250, 236, 212, 255), (252, 242, 222, 255), (204, 160, 128, 255)),
    "KNIT": ((255, 246, 244, 255), (250, 242, 208, 255), (210, 192, 146, 255)),
    "SIAM": ((252, 250, 246, 255), (174, 214, 228, 255), (98, 156, 180, 255)),
    "ANGEL": ((250, 242, 228, 255), (252, 232, 224, 255), (206, 184, 170, 255)),
    "PINSTRIPE": ((46, 54, 96, 255), (54, 64, 110, 255), (250, 246, 244, 255)),
    "GARDEN": ((190, 224, 216, 255), (44, 38, 52, 255), (104, 96, 122, 255)),
    "THAI": ((206, 92, 116, 255), (240, 160, 184, 255), (160, 56, 84, 255)),
    "LIGHTS": ((118, 122, 140, 255), (40, 34, 46, 255), (128, 118, 144, 255)),
    "DENIM": ((44, 44, 72, 255), (104, 152, 208, 255), (62, 100, 156, 255)),
    "PICNIC": ((44, 38, 52, 255), (253, 252, 255, 255), (204, 200, 218, 255)),
    "SWEATER": ((70, 60, 84, 255), (228, 162, 156, 255), (184, 114, 114, 255)),
    "DAISY": ((40, 36, 50, 255), (58, 74, 132, 255), (250, 249, 253, 255)),
    "CITY": ((38, 32, 44, 255), (50, 44, 60, 255), (106, 98, 122, 255)),
    "CORAL": ((250, 244, 236, 255), (232, 112, 88, 255), (255, 214, 196, 255)),
    "EMBROID": ((54, 54, 72, 255), (252, 251, 255, 255), (204, 200, 220, 255)),
    "TEAL": ((92, 126, 176, 255), (254, 253, 255, 255), (206, 200, 218, 255)),
    "BOWS": ((248, 214, 212, 255), (254, 228, 226, 255), (214, 160, 164, 255)),
    "WHARF": ((204, 208, 226, 255), (44, 38, 52, 255), (150, 154, 180, 255)),
    "TEADRESS": ((226, 160, 170, 255), (240, 184, 190, 255), (190, 118, 132, 255)),
    "CHURCH": ((255, 253, 252, 255), (44, 38, 52, 255), (104, 96, 122, 255)),
    "FURSCARF": ((44, 38, 52, 255), (52, 46, 60, 255), (118, 110, 136, 255)),
    "GREY": ((206, 212, 224, 255), (186, 192, 204, 255), (146, 152, 168, 255)),
    "COCOA": ((84, 56, 50, 255), (98, 66, 58, 255), (58, 36, 34, 255)),
    "NEWSBOY": ((118, 50, 60, 255), (98, 78, 62, 255), (66, 50, 40, 255)),
    "EARMUFFS": ((82, 46, 50, 255), (96, 56, 60, 255), (56, 28, 34, 255)),
    "BRONZE": ((146, 96, 46, 255), (182, 128, 70, 255), (102, 62, 26, 255)),
}


def dressed(look, picture):
    """The same picture, with one of the looks on."""
    global LOOK, SLEEVE, DRESS, DRESS_LIGHT, DRESS_DARK, GLOVE, HAIR, HAIR_LIGHT
    was, hair = (DRESS, DRESS_LIGHT, DRESS_DARK, GLOVE), (HAIR, HAIR_LIGHT)
    LOOK, (DRESS, DRESS_LIGHT, DRESS_DARK), GLOVE = look, CLOTH[look], SKIN
    if look == 'PURPLE':
        HAIR, HAIR_LIGHT = (164, 116, 200, 255), (212, 176, 238, 255)
    elif look == 'BLONDE':
        HAIR, HAIR_LIGHT = (206, 178, 136, 255), (240, 220, 184, 255)
    elif look == 'VARSITY':
        HAIR, HAIR_LIGHT = (134, 58, 40, 255), (196, 108, 78, 255)
    elif look == 'REDHAIR':
        HAIR, HAIR_LIGHT = (142, 24, 36, 255), (206, 68, 74, 255)
    elif look == 'THAI':
        HAIR, HAIR_LIGHT = (124, 62, 38, 255), (204, 124, 78, 255)
    elif look == 'CITY':
        HAIR, HAIR_LIGHT = (132, 84, 48, 255), (214, 158, 92, 255)
    elif look == 'TEAL':
        HAIR, HAIR_LIGHT = (24, 70, 80, 255), (72, 148, 156, 255)
    elif look == 'QIPAO':
        GLOVE = (40, 34, 46, 255)
    elif look == 'NIGHT':
        GLOVE = CLOTH[look][0]
    SLEEVE = {'HEARTS': CLOTH['HEARTS'][1], 'SNOWY': CLOTH['SNOWY'][1], 'GARDEN': CLOTH['GARDEN'][1], 'LIGHTS': CLOTH['LIGHTS'][1], 'DENIM': CLOTH['DENIM'][1], 'SWEATER': CLOTH['SWEATER'][1], 'DAISY': CLOTH['DAISY'][2], 'EMBROID': CLOTH['EMBROID'][1], 'TEAL': CLOTH['TEAL'][1], 'BOWS': CLOTH['BOWS'][1], 'WHARF': CLOTH['WHARF'][1], 'CHURCH': CLOTH['CHURCH'][1], 'FURSCARF': CLOTH['FURSCARF'][1], 'NEWSBOY': CLOTH['NEWSBOY'][1], 'STRIPES': CLOTH['STRIPES'][1], 'UMBRELLA': CLOTH['UMBRELLA'][1], 'VARSITY': CLOTH['VARSITY'][1], 'KITTY': CLOTH['KITTY'][1], 'MARKET': CLOTH['MARKET'][1], 'SCARF': CLOTH['SCARF'][1], 'KHANRAN': CLOTH['KHANRAN'][1], 'PALO': CLOTH['PALO'][1], 'JEWEL': CLOTH['JEWEL'][1], 'DEER': CLOTH['DEER'][1], 'BLONDE': CLOTH['BLONDE'][1], 'LEOPARD': CLOTH['LEOPARD'][1], 'ROBE': CLOTH['ROBE'][1], 'SPICY': CLOTH['SPICY'][1], 'PILATES': CLOTH['PILATES'][1], 'OFFICE': CLOTH['OFFICE'][1], 'TRENCH': CLOTH['TRENCH'][0], 'SCHOOL': CLOTH['SCHOOL'][0], 'CHOIR': CLOTH['CHOIR'][0], 'PURPLE': CLOTH['PURPLE'][1], 'AODAI': CLOTH['AODAI'][0], 'HANFU': SAGE, 'SHANGHAI': WHITE_FUR, 'ROSE': CLOTH['ROSE'][1], 'NOIR': CLOTH['NOIR'][0], 'NAVY': CLOTH['NAVY'][0], 'TET': CLOTH['TET'][0], 'JADE': CLOTH['JADE'][0], 'GRAD': CLOTH['GRAD'][0], 'NHATBINH': CLOTH['NHATBINH'][0]}.get(look)
    img = picture()
    SLEEVE = None
    LOOK, (DRESS, DRESS_LIGHT, DRESS_DARK, GLOVE), (HAIR, HAIR_LIGHT) = None, was, hair
    return img


def petals(d, x, y, r, fill, middle, rim=(150, 70, 110, 255), n=5):
    for k in range(n):
        a = k * 2 * math.pi / n - math.pi / 2
        ell(d, x + r * .62 * math.cos(a), y + r * .62 * math.sin(a), r * .52, r * .52, fill=fill, outline=rim, width=r / 9)
    ell(d, x, y, r * .34, r * .34, fill=middle)


def fluffy_ears(d, x0=38, x1=98, top=7, band=24):
    """Soft pink ears on a band, with a lilac flower at one of them."""
    mid, rim = (x0 + x1) / 2, (206, 130, 142, 255)
    pts = [(x0 - 4 + (x1 - x0 + 8) * i / 12, band + 3 - 12 * math.sin(math.pi * i / 12)) for i in range(13)]
    line(d, pts, 8, rim); line(d, pts, 5.6, FUR)
    for x, s in ((x0, -1), (x1, 1)):
        ear = [(x - 13 * s, band - 7), (x - 5 * s, top + 1), (x + 5 * s, top - 2), (x + 10 * s, top + 4), (x + 11 * s, band + 3)]
        for w, c in ((8, rim), (5, FUR)):
            d.polygon([(p * S, q * S) for p, q in ear], fill=c); line(d, ear + [ear[0]], w, c)
        poly(d, [(x + 5 * s, top + 3), (x + 8 * s, band - 1), (x - 5 * s, band - 5)], FUR_IN, 0)
    petals(d, x0 + 6, band - 1, 8.4, (206, 176, 230, 255), (250, 200, 50, 255), (150, 116, 186, 255))


def handbag(d, x, y, kind):
    if kind == "MINT":                                                 # pink stripes, two handles, a heart
        arc(d, x - 2, y - 7, 6, 9, 180, 360, 2.2, (236, 150, 178, 255)); arc(d, x + 3, y - 7, 6, 9, 180, 360, 1.6, (244, 176, 198, 255))
        d.rounded_rectangle([(x - 11) * S, (y - 7) * S, (x + 11) * S, (y + 8) * S], radius=4 * S, fill=(255, 214, 226, 255), outline=LINE, width=int(1.5 * S))
        for k in (-7, -2, 3, 8):
            line(d, [(x + k - 2, y + 6), (x + k + 1, y - 5)], 2, (246, 162, 190, 255))
        d.ellipse([(x - 5) * S, (y + 3) * S, (x + 1) * S, (y + 11) * S], fill=(255, 190, 210, 255), outline=LINE, width=int(S))
    else:
        d.rounded_rectangle([(x - 9) * S, (y - 6) * S, (x + 9) * S, (y + 7) * S], radius=3 * S, fill=(84, 48, 42, 255), outline=(44, 24, 26, 255), width=int(1.5 * S))
        line(d, [(x - 8, y), (x + 8, y)], 1.2, (122, 78, 66, 255)); ell(d, x, y + 1, 2.4, 2.2, outline=(255, 208, 96, 255), width=1.4)


def bloom(d, x, y, r, k=0):
    """A flower from the cloth of the look."""
    fill, middle, rim = {"NAVY": ((255, 250, 236, 255), (240, 190, 60, 255), (28, 30, 70, 255)),
                         "TET": (((255, 246, 250, 255), (226, 110, 140, 255), (176, 186, 226, 255))[k % 3], (130, 92, 150, 255), (206, 130, 156, 255)),
                         "JADE": ((226, 140, 170, 255), (190, 90, 130, 255), (160, 150, 110, 255)),
                         "ORCHID": ((244, 170, 200, 255), (196, 70, 120, 255), (190, 120, 150, 255))}[LOOK or BLOOM]
    petals(d, x, y, r, fill, middle, rim)


BLOOM = None


def camera(d, x, y, k=1.0, c=(206, 34, 62, 255)):
    d.rounded_rectangle([(x - 8 * k) * S, (y - 5 * k) * S, (x + 8 * k) * S, (y + 5 * k) * S], radius=1.8 * k * S, fill=c, outline=LINE, width=int(1.4 * S))
    d.rectangle([(x - 6 * k) * S, (y - 4 * k) * S, (x - 2.6 * k) * S, (y - 2.2 * k) * S], fill=(255, 236, 200, 255))
    ell(d, x + 1.6 * k, y + .4 * k, 3.8 * k, 3.8 * k, fill=(212, 216, 226, 255), outline=(96, 96, 112, 255), width=1)
    ell(d, x + 1.6 * k, y + .4 * k, 1.9 * k, 1.9 * k, fill=(34, 34, 50, 255)); ell(d, x + 1 * k, y - .3 * k, .6 * k, .6 * k, fill=(255, 255, 255, 255))


def black_cat(d, x, y, k=1.0):
    """Sitting, with a fluffy chest and yellow eyes."""
    fur, rim, light = (54, 44, 52, 255), (120, 102, 122, 255), (92, 76, 88, 255)
    curve(d, [(x + 7 * k, y + 7 * k), (x + 18 * k, y + 6 * k), (x + 13 * k, y - 7 * k)], 6 * k, 5 * k, rim)
    curve(d, [(x + 7 * k, y + 7 * k), (x + 18 * k, y + 6 * k), (x + 13 * k, y - 7 * k)], 4.4 * k, 3.4 * k, fur)
    ell(d, x, y + 3 * k, 9 * k, 9 * k, fill=fur, outline=rim, width=1)
    for s in (-1, 1):
        ear = [(x + 2 * k * s, y - 15 * k), (x + 8 * k * s, y - 21 * k), (x + 9 * k * s, y - 10 * k)]
        d.polygon([(p * S, q * S) for p, q in ear], fill=fur); line(d, ear, 1, rim)
        d.polygon([((x + 5 * k * s) * S, (y - 15 * k) * S), ((x + 7.4 * k * s) * S, (y - 18 * k) * S), ((x + 7.8 * k * s) * S, (y - 12 * k) * S)], fill=(206, 130, 150, 255))
        ell(d, x + 4.4 * k * s, y + 11 * k, 3.4 * k, 2.2 * k, fill=fur, outline=rim, width=.9)
    ell(d, x, y - 9 * k, 10 * k, 8.2 * k, fill=fur, outline=rim, width=1)
    ell(d, x, y - 9 * k, 9 * k, 7.2 * k, fill=fur)
    for s in (-1, 1):
        ell(d, x + 4 * k * s, y - 9.6 * k, 2.4 * k, 2.6 * k, fill=(250, 206, 72, 255)); ell(d, x + 4 * k * s, y - 9.6 * k, 1 * k, 2 * k, fill=(20, 16, 22, 255))
        line(d, [(x + 5 * k * s, y - 5.4 * k), (x + 11 * k * s, y - 4.6 * k)], .7, rim)
    ell(d, x, y - 6.4 * k, 1.1 * k, .8 * k, fill=(236, 150, 168, 255))
    for i in (-2, 0, 2):
        line(d, [(x + i * k, y), (x + i * .6 * k, y + 4 * k)], 1.2, light)


def sunflower(d, x, y, r):
    for k in range(10):
        a = k * math.pi / 5
        ell(d, x + r * .66 * math.cos(a), y + r * .66 * math.sin(a), r * .38, r * .38, fill=(255, 190, 32, 255), outline=(206, 124, 16, 255), width=.7)
    ell(d, x, y, r * .46, r * .46, fill=(98, 58, 34, 255))


def bouquet(d, x, y, k=1.0):
    poly(d, [(x - 13 * k, y - 5 * k), (x + 13 * k, y - 5 * k), (x + 3 * k, y + 14 * k), (x - 3 * k, y + 14 * k)], (255, 246, 232, 255), 1.4)
    for p, q in ((-10, -7), (0, -12), (10, -7), (-5, -11), (6, -11)):
        ell(d, x + p * k, y + q * k, 4.4 * k, 3.6 * k, fill=(112, 160, 82, 255))
    for p, q in ((-6.6, -5), (6.6, -5), (0, -9), (0, -1)):
        sunflower(d, x + p * k, y + q * k, 6 * k)
    line(d, [(x - 4.4 * k, y + 8.6 * k), (x + 4.4 * k, y + 8.6 * k)], 2, (222, 60, 84, 255))


def grad_cap(d, x, y, k=1.0):
    black, rim = (48, 42, 58, 255), (128, 112, 146, 255)
    poly(d, [(x - 25 * k, y + 2 * k), (x + 25 * k, y + 2 * k), (x + 28 * k, y + 15 * k), (x, y + 10 * k), (x - 28 * k, y + 15 * k)], black, 1.6)
    top = [(x - 43 * k, y), (x, y - 9.4 * k), (x + 43 * k, y), (x, y + 9.4 * k)]
    poly(d, top, black, 0); line(d, top + top[:1], 1.4, rim)
    curve(d, [(x, y), (x + 22 * k, y + 1 * k), (x + 34 * k, y + 5 * k), (x + 34 * k, y + 17 * k)], 1.8, 1.8, (226, 50, 66, 255))
    line(d, [(x + 34 * k, y + 16 * k), (x + 34 * k, y + 26 * k)], 5, (150, 24, 44, 255)); line(d, [(x + 34 * k, y + 16 * k), (x + 34 * k, y + 26 * k)], 3.4, (226, 50, 66, 255))
    ell(d, x, y, 2, 1.4, fill=(226, 50, 66, 255))


TURBAN, TURBAN_LIGHT, TURBAN_DARK = (52, 62, 204, 255), (104, 116, 240, 255), (30, 34, 130, 255)


def turban(d, x, y, rx, ry):
    """The wide blue turban worn with the ao Nhat Binh: rolls of cloth, seen from the front."""
    ell(d, x, y, rx, ry, fill=TURBAN, outline=TURBAN_DARK, width=1.6)
    for k in (.92, .84, .76, .68, .6):
        ell(d, x, y, rx * k, ry * k, outline=TURBAN_LIGHT if k in (.84, .68) else TURBAN_DARK, width=1)


def shades_on(d, y=55, left=53, right=83, r=13):
    line(d, [(left, y - 3), (right, y - 3)], 2.6, (24, 20, 32, 255))
    for x in (left, right):
        d.rounded_rectangle([(x - r) * S, (y - r * .72) * S, (x + r) * S, (y + r * .72) * S], radius=5 * S, fill=(30, 24, 36, 255), outline=(120, 104, 140, 255), width=int(S))
        line(d, [(x - r * .5, y + r * .4), (x - r * .1, y - r * .4)], 2.6, (104, 94, 130, 255))


def striped_bag(d, x, y, k=1.0):
    """A pink striped bag with a heart on it."""
    arc(d, x, y - 5 * k, 5.6 * k, 8 * k, 180, 360, 2, (214, 120, 154, 255))
    d.rounded_rectangle([(x - 11 * k) * S, (y - 6 * k) * S, (x + 11 * k) * S, (y + 9 * k) * S], radius=3 * k * S, fill=(255, 206, 222, 255), outline=LINE, width=int(1.5 * S))
    for i in (-2, -1, 0, 1):
        line(d, [(x + (i * 4.6 + 4) * k, y - 4 * k), (x + i * 4.6 * k, y + 7 * k)], 1.7 * k, (255, 240, 246, 255))
    for s in (-1, 1):
        ell(d, x + (5 + 1.9 * s) * k, y + 3 * k, 2.5 * k, 2.5 * k, fill=(244, 112, 158, 255))
    d.polygon([((x + .9 * k) * S, (y + 4.2 * k) * S), ((x + 9.1 * k) * S, (y + 4.2 * k) * S), ((x + 5 * k) * S, (y + 8.6 * k) * S)], fill=(244, 112, 158, 255))


def anchor(d, x, y, k=1.0, c=(126, 132, 156, 255)):
    ell(d, x, y - 4 * k, 1.3 * k, 1.3 * k, outline=c, width=.9)
    line(d, [(x, y - 2.6 * k), (x, y + 4 * k)], 1.2 * k, c); line(d, [(x - 2.4 * k, y - 1.2 * k), (x + 2.4 * k, y - 1.2 * k)], 1.1 * k, c)
    arc(d, x, y + .6 * k, 4 * k, 3.6 * k, 10, 170, 1.2 * k, c)


def shades_up(d, y=24):
    line(d, [(42, y + 1), (94, y + 1)], 2.4, (24, 20, 32, 255))
    for x in (56, 80):
        d.rounded_rectangle([(x - 11) * S, (y - 7) * S, (x + 11) * S, (y + 7) * S], radius=5 * S, fill=(30, 24, 36, 255), outline=(120, 104, 140, 255), width=int(S))
        line(d, [(x - 6, y + 3), (x - 2, y - 4)], 2.4, (104, 94, 130, 255))


def cat_eyes(d, y=55, left=53, right=83, r=13):
    """Her black glasses, pointing up at the sides."""
    black = (26, 20, 28, 255)
    line(d, [(left + r - 2, y - 3), ((left + right) / 2, y - 5), (right - r + 2, y - 3)], 2.2, black)
    for x, s in ((left, -1), (right, 1)):
        ell(d, x, y, r, r * .86, outline=black, width=2.2)
        poly(d, [(x + s * r * .35, y - r * .86), (x + s * (r + 5), y - r * .98), (x + s * (r + .4), y - r * .1), (x + s * r * .82, y - r * .5)], black, 0)
        ell(d, x + s * (r + 1), y - r * .72, 1, 1, fill=(236, 226, 236, 255))


def teddy(d, x, y, r):
    brown, light = (170, 108, 60, 255), (244, 214, 176, 255)
    for s in (-1, 1):
        ell(d, x + s * r * .75, y - r * .7, r * .45, r * .45, fill=brown, outline=LINE, width=r / 8)
    ell(d, x, y, r * 1.1, r, fill=brown, outline=LINE, width=r / 8)
    ell(d, x, y + r * .35, r * .55, r * .42, fill=light)
    for s in (-1, 1):
        ell(d, x + s * r * .42, y - r * .15, r * .15, r * .16, fill=(40, 24, 24, 255))
    ell(d, x, y + r * .2, r * .17, r * .13, fill=(40, 24, 24, 255))


def straw_bag(d, x, y, k=1.0):
    straw, dark = (222, 186, 120, 255), (178, 136, 74, 255)
    arc(d, x, y - 7 * k, 7 * k, 11 * k, 180, 360, 2, dark)
    poly(d, [(x - 13 * k, y - 7 * k), (x + 13 * k, y - 7 * k), (x + 11 * k, y + 9 * k), (x - 11 * k, y + 9 * k)], straw, 1.6)
    for j in range(4):
        for i in range(6):
            if (i + j) % 2:
                line(d, [(x + (i * 4 - 10) * k, y + (j * 4 - 4.4) * k), (x + (i * 4 - 8) * k, y + (j * 4 - 4.4) * k)], 1.5, dark)
    d.rectangle([(x - 5 * k) * S, (y - 4 * k) * S, (x + 5 * k) * S, (y + 5 * k) * S], fill=(255, 253, 246, 255))
    for a in (-.8, -.4, 0, .4, .8):                                    # a little palm leaf
        line(d, [(x, y + 3 * k), (x + 4.4 * k * math.sin(a), y + 3 * k - 5.4 * k * math.cos(a))], .9, (120, 92, 60, 255))


def nonla_behind(d, x, y, rx, ry):
    for r, c in ((1, LINE), (.965, (238, 208, 140, 255))):
        ell(d, x, y, rx * r, ry * r, fill=c)
    for k in (.92, .84, .76, .68):
        ell(d, x, y, rx * k, ry * k, outline=(198, 158, 88, 255), width=1)


def look_behind(d):
    """Long loose hair instead of the bun, or something else."""
    if LOOK == "PALM":                                                 # the palm-leaf hat, on her back
        nonla_behind(d, 68, 49, 62, 47)
    if LOOK == "LACE":                                                 # the veil
        for w, c in ((5, (186, 180, 206, 255)), (0, (226, 224, 240, 255))):
            for s in (-1, 1):
                curve(d, [(68 + 14 * s, 14), (68 + 48 * s, 18), (68 + 42 * s, 84), (68 + 51 * s, 121)], 18 + w, 11 + w, c)
                curve(d, [(68 + 40 * s, 50), (68 + 44 * s, 90), (68 + 45 * s, 120)], 1.6, 1.2, (250, 249, 255, 255)) if not w else None
    if LOOK == "SHANGHAI":
        ell(d, 90, 14, 15, 11, fill=HAIR); ell(d, 74, 11, 14, 9, fill=HAIR)
        arc(d, 90, 14, 9, 6, 190, 330, 1.8, HAIR_LIGHT)
        return
    if LOOK == "NHATBINH":                                             # hair up, inside the turban
        turban(d, 68, 35.5, 60, 31.5)
        return
    if LOOK == "HANFU":                                                # hair up in a wide crown
        ell(d, 68, 13, 22, 12, fill=HAIR); arc(d, 68, 14, 14, 7, 200, 340, 1.8, HAIR_LIGHT)
        return
    if LOOK in ("KNIT", "SILKPJ"):                                     # tied back
        return
    if LOOK == "SIAM":                                                 # up in a bun, with a silver and turquoise crown
        for w, c in ((3.6, (120, 130, 146, 255)), (2.2, (236, 240, 246, 255))):
            for k in range(6):
                a = math.radians(120 + k * 17); line(d, [(62, 22), (62 + 31 * math.cos(a), 26 - 27 * math.sin(a))], w, c)
        for k in range(6):
            a = math.radians(120 + k * 17); ell(d, 62 + 31 * math.cos(a), 26 - 27 * math.sin(a), 3, 3, fill=(64, 190, 200, 255), outline=(226, 232, 240, 255), width=1.1)
        ell(d, 78, 13, 15, 11, fill=HAIR); arc(d, 78, 13, 9, 6, 190, 330, 1.8, HAIR_LIGHT); arc(d, 80, 15, 12, 8, 20, 120, 1.6, HAIR_LIGHT)
        return
    if LOOK == "ANGEL":                                                # full at the top; one side behind her shoulder, the other comes forward in look_top
        ell(d, 66, 44, 45, 38, fill=HAIR)
        curve(d, [(96, 40), (118, 56), (94, 72), (104, 88)], 24, 11, HAIR)
        for x, y, q in ((110, 58, 7.4), (103, 75, 5), (107, 86, 6.6)): ell(d, x, y, q, q, fill=HAIR)
        curve(d, [(38, 42), (12, 62), (40, 80), (26, 102)], 24, 11, HAIR)
        for x, y, q in ((23, 63, 8.6), (30, 78, 6), (24, 92, 8.4)): ell(d, x, y, q, q, fill=HAIR)
        curve(d, [(24, 92), (22, 102), (36, 104), (31, 116)], 15, 3, HAIR); curve(d, [(107, 86), (110, 93), (101, 95), (104, 103)], 12, 2.6, HAIR)
        for p in ([(104, 48), (118, 62), (98, 74), (109, 90)], [(32, 50), (13, 66), (37, 80), (21, 98)]): curve(d, p, 2.2, .8, HAIR_LIGHT)
        return
    if LOOK in ("PINSTRIPE", "PICNIC", "SWEATER", "STORE"):            # a straight bob
        for s in (-1, 1):
            curve(d, [(68 + 26 * s, 38), (68 + 46 * s, 54), (68 + 40 * s, 72), (68 + 37 * s, 84)], 27, 21, HAIR)
            curve(d, [(68 + 38 * s, 46), (68 + 47 * s, 60), (68 + 45 * s, 72), (68 + 43 * s, 86)], 2.2, .8, HAIR_LIGHT)
        return
    if LOOK in ("SHORTHAIR", "DAISY"):                                 # down to her chin, in waves
        for s in (-1, 1):
            curve(d, [(68 + 26 * s, 36), (68 + 52 * s, 54), (68 + 32 * s, 72), (68 + 50 * s, 88)], 27, 12, HAIR)
            for x, y in ((44, 60), (47, 72), (45, 84), (36, 88)):
                ell(d, 68 + x * s, y, 6, 6, fill=HAIR)
            curve(d, [(68 + 40 * s, 48), (68 + 51 * s, 62), (68 + 40 * s, 74), (68 + 48 * s, 86)], 2.2, .8, HAIR_LIGHT)
        return
    if LOOK == "BROCADE":                                              # shorter
        for s in (-1, 1):
            curve(d, [(68 + 28 * s, 44), (68 + 48 * s, 62), (68 + 30 * s, 84)], 24, 8, HAIR)
        return
    for s in (-1, 1):
        X = lambda v: 68 + v * s
        curve(d, [(X(26), 40), (X(50), 62), (X(30), 86), (X(42), 112)], 26, 7, HAIR)
        curve(d, [(X(22), 44), (X(34), 72), (X(22), 90), (X(30), 108)], 22, 7, HAIR)
        curve(d, [(X(34), 46), (X(46), 66), (X(34), 86), (X(41), 104)], 2.2, .8, HAIR_LIGHT)
        if LOOK == "LIGHTS":                                           # lighter curls at the ends
            for p, w0, w1 in (([(22, 44), (34, 72), (22, 90), (30, 108)], 22, 9), ([(26, 40), (50, 62), (30, 86), (42, 112)], 26, 10)):
                for i in range(41):
                    t = .45 + .55 * i / 40; u = 1 - t; k = min(1, i / 26)
                    x, y = (u ** 3 * p[0][j] + 3 * u * u * t * p[1][j] + 3 * u * t * t * p[2][j] + t ** 3 * p[3][j] for j in (0, 1))
                    r = (w0 + (w1 - w0) * t) / 2
                    ell(d, X(x), y, r, r, fill=tuple(int(m + (n - m) * k) for m, n in zip(HAIR[:3], (222, 192, 144))) + (255,))
            curve(d, [(X(38), 82), (X(33), 92), (X(37), 102), (X(41), 110)], 1.8, .8, (250, 230, 192, 255))


def leopard(d, x, y, k=1.0):
    """Her big leopard bag."""
    poly(d, [(x - 8 * k, y - 8 * k), (x + 8 * k, y - 8 * k), (x + 11 * k, y + 5 * k), (x + 6 * k, y + 10 * k), (x - 6 * k, y + 10 * k), (x - 11 * k, y + 5 * k)], (216, 174, 138, 255), 1.5)
    for p, q in ((-5, -4), (1, -5), (5, -1), (-7, 3), (-1, 1), (3, 5), (-3, 7), (8, 4)):
        ell(d, x + p * k, y + q * k, 1.9 * k, 1.6 * k, fill=(52, 34, 34, 255)); ell(d, x + p * k, y + q * k, .8 * k, .7 * k, fill=(176, 122, 86, 255))


def starfish(d, x, y, r):
    sparkle(d, x, y, r, (236, 180, 70, 255))
    pts = [(x + (r if i % 2 == 0 else r * .42) * math.sin(i * math.pi / 5), y - (r if i % 2 == 0 else r * .42) * math.cos(i * math.pi / 5)) for i in range(10)]
    poly(d, pts, (240, 188, 84, 255), 1)


def flag(d, x, y, k=1.0):
    """A little red flag with a yellow star, on a stick."""
    line(d, [(x, y), (x + 5 * k, y - 26 * k)], 3.4, LINE); line(d, [(x, y), (x + 5 * k, y - 26 * k)], 1.9, (236, 214, 180, 255))
    poly(d, [(x + 5 * k, y - 26 * k), (x + 23 * k, y - 23 * k), (x + 21 * k, y - 10 * k), (x + 2.6 * k, y - 13 * k)], (222, 32, 44, 255), 1.4)
    cx, cy, r = x + 12.8 * k, y - 18 * k, 4.8 * k
    d.polygon([((cx + (r if i % 2 == 0 else r * .42) * math.sin(i * math.pi / 5)) * S, (cy - (r if i % 2 == 0 else r * .42) * math.cos(i * math.pi / 5)) * S) for i in range(10)], fill=(255, 220, 60, 255))


def beret(d, x, y, k=1.0):
    ell(d, x + 2 * k, y, 41 * k, 15 * k, fill=(252, 250, 252, 255), outline=LINE, width=2)
    arc(d, x + 4 * k, y + 3 * k, 32 * k, 11 * k, 200, 320, 1.6, (206, 200, 218, 255))
    line(d, [(x + 2 * k, y - 14 * k), (x + 4 * k, y - 19 * k)], 3, LINE)


def cap(d, x, y, k=1.0):
    """A beige cap; x, y is the middle of its edge."""
    d.pieslice([(x - 40 * k) * S, (y - 25 * k) * S, (x + 40 * k) * S, (y + 25 * k) * S], 180, 360, fill=(222, 190, 142, 255), outline=LINE, width=int(1.8 * S))
    poly(d, [(x - 21 * k, y - 4 * k), (x + 21 * k, y - 4 * k), (x + 25 * k, y + 4 * k), (x, y + 7 * k), (x - 25 * k, y + 4 * k)], (204, 168, 118, 255), 1.8)
    line(d, [(x, y - 24 * k), (x, y - 6 * k)], 1.2, (176, 140, 92, 255))
    ell(d, x, y - 14 * k, 5 * k, 4 * k, fill=(120, 78, 50, 255))


def phone(d, x, y, k=1.0):
    """A phone in a video call: a heart on its screen."""
    d.rounded_rectangle([(x - 6.4 * k) * S, (y - 11 * k) * S, (x + 6.4 * k) * S, (y + 11 * k) * S], radius=2.6 * k * S, fill=(44, 38, 56, 255), outline=LINE, width=int(1.3 * S))
    d.rounded_rectangle([(x - 4.8 * k) * S, (y - 9 * k) * S, (x + 4.8 * k) * S, (y + 9 * k) * S], radius=1.4 * k * S, fill=(255, 214, 230, 255))
    for s in (-1, 1):
        ell(d, x + 1.7 * s * k, y - 2.6 * k, 2.2 * k, 2.2 * k, fill=(240, 74, 122, 255))
    d.polygon([((x - 3.7 * k) * S, (y - 1.8 * k) * S), ((x + 3.7 * k) * S, (y - 1.8 * k) * S), (x * S, (y + 2.6 * k) * S)], fill=(240, 74, 122, 255))
    ell(d, x, y + 6.4 * k, 1.5 * k, 1.5 * k, fill=(230, 48, 58, 255))


def roses(d, x, y, k=1.0):
    """A big round bouquet of pink roses, with a card."""
    poly(d, [(x - 15 * k, y - 25 * k), (x - 5 * k, y - 29 * k), (x - 3 * k, y - 20 * k), (x - 13 * k, y - 16 * k)], (222, 206, 240, 255), 1.1)
    line(d, [(x - 11 * k, y - 22 * k), (x - 6 * k, y - 24 * k)], 1, (190, 70, 120, 255))
    poly(d, [(x - 14 * k, y - 6 * k), (x + 14 * k, y - 6 * k), (x + 4 * k, y + 14 * k), (x - 4 * k, y + 14 * k)], (255, 248, 250, 255), 1.4)
    ell(d, x, y - 8 * k, 15 * k, 12.6 * k, fill=(122, 168, 116, 255), outline=LINE, width=1.4)
    for i, (p, q) in enumerate(((-9, -11), (0, -15), (9, -11), (-10, -3), (0, -6), (10, -3), (-4, 1), (6, 1))):
        c, e = (((250, 132, 176, 255), (206, 60, 116, 255)), ((255, 226, 230, 255), (240, 150, 176, 255)), ((242, 86, 118, 255), (180, 30, 76, 255)))[i % 3]
        ell(d, x + p * k, y + q * k, 4.7 * k, 4.4 * k, fill=c, outline=e, width=.9); arc(d, x + p * k, y + q * k, 2 * k, 1.8 * k, 20, 300, 1, e)
    ell(d, x, y + 8 * k, 3 * k, 2 * k, fill=(246, 130, 172, 255), outline=LINE, width=.9)


def buckle(d, x, y, k=1.0):
    d.rounded_rectangle([(x - 5 * k) * S, (y - 4 * k) * S, (x + 5 * k) * S, (y + 4 * k) * S], radius=k * S, outline=SILVER, width=int(1.7 * k * S))
    line(d, [(x - 4 * k, y), (x + 1.4 * k, y)], 1.2 * k, SILVER)


def antlers(d, x, y, k=1.0):
    """A red headband with reindeer antlers."""
    curve(d, [(x - 41 * k, y + 14 * k), (x - 30 * k, y - 7 * k), (x + 30 * k, y - 7 * k), (x + 41 * k, y + 14 * k)], 5, 5, LINE)
    curve(d, [(x - 41 * k, y + 14 * k), (x - 30 * k, y - 7 * k), (x + 30 * k, y - 7 * k), (x + 41 * k, y + 14 * k)], 3, 3, (222, 36, 48, 255))
    for w, c in ((8, LINE), (5, (226, 44, 54, 255))):
        for s in (-1, 1):
            line(d, [(x + 16 * s * k, y - 1 * k), (x + 23 * s * k, y - 14 * k)], w, c)
            line(d, [(x + 20 * s * k, y - 7 * k), (x + 31 * s * k, y - 10 * k)], w, c)
            line(d, [(x + 19 * s * k, y - 7 * k), (x + 13 * s * k, y - 14 * k)], w, c)
    for p in (-8, -3, 3, 8):
        ell(d, x + p * k, y - 1.4 * k, 4 * k, 3.4 * k, fill=(255, 252, 250, 255))


def keys(d, x, y, k=1.0):
    """A little piano keyboard."""
    d.rounded_rectangle([(x - 14 * k) * S, (y - 6 * k) * S, (x + 14 * k) * S, (y + 7 * k) * S], radius=2 * k * S, fill=(186, 112, 66, 255), outline=LINE, width=int(1.4 * S))
    d.rectangle([(x - 12 * k) * S, (y - 3 * k) * S, (x + 12 * k) * S, (y + 5 * k) * S], fill=(255, 253, 246, 255))
    for i in range(1, 7):
        px = x - 12 * k + i * 24 * k / 7
        line(d, [(px, y - 3 * k), (px, y + 5 * k)], .6, (150, 140, 150, 255))
        if i != 3:
            d.rectangle([(px - 1.1 * k) * S, (y - 3 * k) * S, (px + 1.1 * k) * S, (y + 1.4 * k) * S], fill=(34, 28, 40, 255))


def tomyum(d, x, y, k=1.0):
    """A steel bowl of hot soup: prawns, eggs, lime and herbs."""
    d.pieslice([(x - 15 * k) * S, (y - 12 * k) * S, (x + 15 * k) * S, (y + 11 * k) * S], 0, 180, fill=(196, 202, 214, 255), outline=LINE, width=int(1.4 * S))
    ell(d, x, y - .5 * k, 15 * k, 6 * k, fill=(222, 226, 234, 255), outline=LINE, width=1.4); ell(d, x, y - .5 * k, 12.4 * k, 4.4 * k, fill=(224, 72, 32, 255))
    for p in (-2, 2.4):
        ell(d, x + p * k, y - 1.6 * k, 2.2 * k, 1.5 * k, fill=(255, 196, 40, 255))
    for p, q in ((-8, 0), (-5, 1.8)):
        arc(d, x + p * k, y + q * k, 2 * k, 1.4 * k, 150, 380, 1.7, (255, 214, 200, 255))
    for p, q in ((7, -1.6), (9, .4), (6, 1)):
        ell(d, x + p * k, y + q * k, 1.5 * k, 1 * k, fill=(82, 172, 72, 255))
    for p in (-5, 3):
        curve(d, [(x + p * k, y - 7 * k), (x + (p + 3) * k, y - 10 * k), (x + (p - 2) * k, y - 13 * k), (x + p * k, y - 16 * k)], 1.6, .8, (236, 230, 244, 255))


def flower_bag(d, x, y, k=1.0):
    """A fluffy pink bag, its strap made of crochet flowers."""
    for w, c in ((3, (196, 110, 146, 255)), (0, (252, 184, 206, 255))):
        for p, q, r in ((-5, 1, 6), (5, 1, 6), (0, 5, 6.6), (0, -1, 6)):
            ell(d, x + p * k, y + q * k, r * k + w / 2, r * k + w / 2, fill=c)
    for i, c in enumerate(((250, 120, 150, 255), (110, 160, 240, 255), (252, 104, 92, 255), (150, 206, 70, 255))):
        petals(d, x + (-5 + i * 3.4) * k, y - (8 + (0, 5, 5, 0)[i]) * k, 3 * k, c, (255, 244, 170, 255), (120, 90, 120, 255))


def butterfly(d, x, y, k=1.0):
    for s in (-1, 1):
        ell(d, x + 2.2 * s * k, y - 1 * k, 2.3 * k, 2 * k, fill=(236, 240, 252, 255), outline=(126, 126, 160, 255), width=.7); ell(d, x + 1.7 * s * k, y + 1.7 * k, 1.5 * k, 1.5 * k, fill=(236, 240, 252, 255), outline=(126, 126, 160, 255), width=.7)


def tote(d, x, y, k=1.0):
    """A cream bag with brown handles, a little fluffy friend hanging from it."""
    for c, w in ((LINE, 3.4), ((166, 92, 58, 255), 1.9)):
        curve(d, [(x - 5 * k, y - 6 * k), (x - 4 * k, y - 15 * k), (x + 4 * k, y - 15 * k), (x + 5 * k, y - 6 * k)], w, w, c)
    poly(d, [(x - 7 * k, y - 7 * k), (x + 7 * k, y - 7 * k), (x + 10 * k, y + 7 * k), (x - 10 * k, y + 7 * k)], (238, 222, 206, 255), 1.5)
    line(d, [(x - 6 * k, y - 4.6 * k), (x + 6 * k, y - 4.6 * k)], 1, (204, 182, 164, 255)); ell(d, x, y - 6 * k, 1.8 * k, 1.4 * k, fill=(166, 92, 58, 255))
    ell(d, x + 8 * k, y - 1 * k, 3 * k, 3 * k, fill=(255, 246, 214, 255), outline=(170, 140, 110, 255), width=.8); ell(d, x + 8 * k, y + .6 * k, .8 * k, .6 * k, fill=(240, 150, 60, 255))


def heart(d, x, y, r):
    for c, w in ((LINE, 1.4), ((255, 96, 140, 255), 0)):
        for s in (-1, 1):
            ell(d, x + .48 * r * s, y - .3 * r, .56 * r + w, .54 * r + w, fill=c)
        d.polygon([((x + p * (r + w * 1.1)) * S, (y + q * (r + w * 1.2)) * S) for p, q in ((-.98, -.1), (.98, -.1), (0, 1))], fill=c)
    ell(d, x - .5 * r, y - .4 * r, .18 * r, .16 * r, fill=(255, 220, 230, 255))


def fur(d, p, w, light=(220, 192, 132, 255), dark=(128, 94, 54, 255)):
    """A fluffy strip along four points, with darker hairs."""
    pts = []
    for i in range(25):
        t = i / 24; u = 1 - t
        pts.append(tuple(u ** 3 * p[0][j] + 3 * u * u * t * p[1][j] + 3 * u * t * t * p[2][j] + t ** 3 * p[3][j] for j in (0, 1)))
    rim = tuple(v * 6 // 10 for v in dark[:3]) + (255,)
    for r, c in ((w / 2 + 1.5, rim), (w / 2, light)):
        for i, (x, y) in enumerate(pts): ell(d, x + (i * 7 % 5 - 2) * .35, y + (i * 5 % 3 - 1) * .5, r, r, fill=c)
    for i, (x, y) in enumerate(pts):
        a = i * 2.4
        for m in (0, 2.1, 4.2):
            q, s = x + w * .3 * math.sin(a + m), y + w * .3 * math.cos(a + m)
            line(d, [(q, q * 0 + s - 1.4), (q + .8, s + 1.4)], .9, dark if (i + int(m)) % 3 else (250, 236, 200, 255))


def daisy(d, x, y, r):
    petals(d, x, y, r, (255, 255, 255, 255), (250, 206, 84, 255), (222, 216, 230, 255), 6)


def pink_phone(d, x, y):
    d.rounded_rectangle([(x - 4.4) * S, (y - 9) * S, (x + 4.4) * S, (y + 7) * S], radius=2 * S, fill=(255, 160, 194, 255), outline=LINE, width=int(1.3 * S))
    for q in (-6, -2.8): ell(d, x - 1.6, y + q, 1.2, 1.2, fill=(120, 60, 92, 255))


def bulbs(d, p):
    """A string of warm lights along the points."""
    line(d, p, 1.2, (120, 104, 96, 255))
    for x, y in p: ell(d, x, y + 2, 3.2, 3.4, fill=(255, 196, 84, 255)); ell(d, x - .4, y + 1.4, 1.5, 1.6, fill=(255, 246, 204, 255))


def bear_and_bunny(d, x, y, k=1.0):
    d.rectangle([(x - 8 * k) * S, (y - 6.6 * k) * S, (x + 3 * k) * S, (y - 3 * k) * S], fill=(38, 160, 96, 255))
    for m in (-1, 1): ell(d, x - 3.6 * k + 1.5 * k * m, y - .6 * k, 1 * k, 3 * k, fill=(255, 255, 255, 255), outline=(150, 110, 130, 255), width=.7)
    ell(d, x - 3.6 * k, y + 3.4 * k, 3.6 * k, 3.2 * k, fill=(255, 255, 255, 255), outline=(150, 110, 130, 255), width=.8)
    teddy(d, x + 4.4 * k, y + 1.8 * k, 4 * k)


def orange_shades(d, y=55, left=53, right=83, r=13):
    for x in (left, right):
        d.rounded_rectangle([(x - r) * S, (y - r * .6) * S, (x + r) * S, (y + r * .62) * S], radius=4 * S, fill=(250, 122, 64, 255), outline=(232, 236, 244, 255), width=int(1.8 * S))
        line(d, [(x - r * .5, y + 3.6), (x, y - 4)], 2.2, (255, 180, 130, 255))
    line(d, [(left + r, y - 2), (right - r, y - 2)], 2, (232, 236, 244, 255))


def trousers(d, fill, seam, wide=17):
    for s in (-1, 1):
        poly(d, [(68, 103), (68 + 14 * s, 103), (68 + wide * s, 122), (68 + 2.6 * s, 122), (68, 111)], fill, 1.8)
        line(d, [(68 + 8 * s, 107), (68 + 10 * s, 120)], 1.2, seam)


def round_glasses(d, glass, rim, y=55, left=53, right=83, r=12):
    line(d, [(left, y - 2), (right, y - 2)], 2, rim)
    for x in (left, right):
        ell(d, x, y, r, r * .8, fill=glass, outline=rim, width=2); line(d, [(x - r * .5, y + r * .3), (x - r * .1, y - r * .4)], 2.2, tuple(min(255, c + 56) for c in glass[:3]) + (255,))


def sun_hat(d, x, y, k=1.0):
    """A wide straw hat with a lace edge."""
    straw, light, dark, lace = (238, 212, 158, 255), (250, 232, 190, 255), (196, 156, 98, 255), (255, 248, 230, 255)
    ell(d, x, y - 9 * k, 30 * k, 15 * k, fill=straw, outline=LINE, width=1.8)
    rim = [(x + 56 * k * math.cos(a), y + (2 * math.sin(a * 3) + 11 * math.sin(a)) * k) for a in [i * math.pi / 18 for i in range(36)]]
    for p, q in rim: ell(d, p, q, 4.4 * k, 3.6 * k, fill=lace, outline=dark, width=1)
    d.polygon([(p * S, q * S) for p, q in rim], fill=straw)
    for r in (.82, .6): arc(d, x, y, 56 * k * r, 11 * k * r, 10, 170, 1.4, dark)
    arc(d, x, y - 7 * k, 28 * k, 9 * k, 15, 165, 3, light); arc(d, x, y - 12 * k, 20 * k, 8 * k, 200, 320, 1.6, light)


def berry_tea(d, x, y, k=1.0):
    """A cup of iced berry tea."""
    line(d, [(x + 1, y - 7 * k), (x + 3 * k, y - 15 * k)], 1.8, (246, 246, 252, 255))
    poly(d, [(x - 6 * k, y - 8 * k), (x + 6 * k, y - 8 * k), (x + 4.6 * k, y + 8 * k), (x - 4.6 * k, y + 8 * k)], (240, 110, 92, 255), 1.4)
    poly(d, [(x - 5.6 * k, y - 4 * k), (x + 5.6 * k, y - 4 * k), (x + 5 * k, y + 3 * k), (x - 5 * k, y + 3 * k)], (255, 253, 252, 255), 0)
    line(d, [(x - 6.6 * k, y - 8 * k), (x + 6.6 * k, y - 8 * k)], 2, (236, 238, 248, 255))


def silver_bag(d, x, y, k=1.0):
    curve(d, [(x - 7 * k, y - 5 * k), (x - 5 * k, y - 16 * k), (x + 5 * k, y - 16 * k), (x + 7 * k, y - 5 * k)], 1.8, 1.8, (150, 146, 166, 255))
    d.rounded_rectangle([(x - 12 * k) * S, (y - 6 * k) * S, (x + 12 * k) * S, (y + 7 * k) * S], radius=5 * k * S, fill=(224, 228, 240, 255), outline=LINE, width=int(1.4 * S))
    line(d, [(x - 10 * k, y), (x + 10 * k, y)], 1.2, (156, 158, 180, 255))
    for p in (-6, 0, 6): line(d, [(x + p * k, y - 4.4 * k), (x + p * k, y + 5.4 * k)], .9, (182, 184, 204, 255))


def red_bag(d, x, y, k=1.0):
    red, dark = (222, 38, 40, 255), (158, 18, 30, 255)
    for w, c in ((4.6, LINE), (3, red)): curve(d, [(x - 8 * k, y - 5 * k), (x - 6 * k, y - 18 * k), (x + 6 * k, y - 18 * k), (x + 8 * k, y - 5 * k)], w, w, c)
    d.rounded_rectangle([(x - 11 * k) * S, (y - 7 * k) * S, (x + 11 * k) * S, (y + 9 * k) * S], radius=2.4 * k * S, fill=red, outline=LINE, width=int(1.4 * S))
    curve(d, [(x - 10 * k, y - 1 * k), (x - 6 * k, y + 2.6 * k), (x + 6 * k, y + 2.6 * k), (x + 10 * k, y - 1 * k)], 1.3, 1.3, dark)


def ribbon(d, x, y, k=1.0, tilt=.5):
    """A small white bow with two tails."""
    white = (255, 255, 255, 255)
    c, s = math.cos(tilt), math.sin(tilt)
    at = lambda p, q: (x + (p * c - q * s) * k, y + (p * s + q * c) * k)
    for m in (-1, 1): line(d, [at(0, 0), at(2.4 * m, 5)], 1.5 * k, white)
    for m in (-1, 1): poly(d, [at(0, 0), at(5 * m, -2.8), at(5 * m, 2.8)], white, .8)
    ell(d, x, y, 1.3 * k, 1.3 * k, fill=(244, 232, 240, 255))


def woven(d, spots, c):
    """Woven roses, only a little darker than the cloth."""
    for x, y, r in spots: petals(d, x, y, r * .8, c, (255, 236, 232, 255), c)


def brown_bag(d, x, y, k=1.0):
    gold = (222, 180, 96, 255)
    curve(d, [(x - 7 * k, y - 5 * k), (x - 5 * k, y - 17 * k), (x + 5 * k, y - 17 * k), (x + 7 * k, y - 5 * k)], 1.8, 1.8, gold)
    d.rounded_rectangle([(x - 10 * k) * S, (y - 6 * k) * S, (x + 10 * k) * S, (y + 7 * k) * S], radius=3 * k * S, fill=(104, 64, 52, 255), outline=LINE, width=int(1.4 * S))
    line(d, [(x - 9 * k, y - 1 * k), (x + 9 * k, y - 1 * k)], 1, (70, 42, 36, 255)); ell(d, x, y, 1.6 * k, 1.4 * k, fill=gold)


def big_wheel(d, x, y, r):
    """The Ferris wheel by the water."""
    steel = (226, 228, 240, 255)
    for m in (-1, 1): line(d, [(x, y), (x + r * .6 * m, y + r * 1.42)], 2.6, LINE); line(d, [(x, y), (x + r * .6 * m, y + r * 1.42)], 1.4, steel)
    ell(d, x, y, r, r, outline=LINE, width=3); ell(d, x, y, r - .6, r - .6, outline=steel, width=1.6)
    for i in range(8):
        a = i * math.pi / 4
        line(d, [(x, y), (x + r * math.sin(a), y - r * math.cos(a))], .9, steel)
    for i in range(8):
        a = i * math.pi / 4
        ell(d, x + r * math.sin(a), y - r * math.cos(a), 2.7, 2.7, fill=((96, 190, 226, 255), (255, 150, 180, 255), (255, 212, 110, 255), (130, 214, 170, 255))[i % 4], outline=LINE, width=.9)
    ell(d, x, y, 2, 2, fill=(255, 150, 180, 255))


def pink_purse(d, x, y, k=1.0):
    curve(d, [(x - 5 * k, y - 7 * k), (x - 4 * k, y - 15 * k), (x + 4 * k, y - 15 * k), (x + 5 * k, y - 7 * k)], 1.8, 1.8, (236, 150, 176, 255))
    d.rounded_rectangle([(x - 8 * k) * S, (y - 8 * k) * S, (x + 8 * k) * S, (y + 8 * k) * S], radius=2 * k * S, fill=(255, 176, 196, 255), outline=LINE, width=int(1.4 * S))
    for q in (-3.4, 0, 3.4): line(d, [(x - 6.4 * k, y + q * k), (x + 6.4 * k, y + q * k)], 1, (232, 128, 158, 255))
    ell(d, x, y + 4.6 * k, 1.8 * k, 1.4 * k, fill=(244, 206, 110, 255))


def navy_tote(d, x, y, k=1.0):
    tan = (190, 106, 62, 255)
    for c, w in ((LINE, 3.2), (tan, 1.8)):
        curve(d, [(x - 6 * k, y - 6 * k), (x - 5 * k, y - 17 * k), (x + 5 * k, y - 17 * k), (x + 6 * k, y - 6 * k)], w, w, c)
    poly(d, [(x - 13 * k, y - 7 * k), (x + 13 * k, y - 7 * k), (x + 10 * k, y + 9 * k), (x - 10 * k, y + 9 * k)], (48, 58, 104, 255), 1.5)
    for q, c in ((-1.7, (255, 253, 252, 255)), (.3, (222, 48, 62, 255)), (2.2, (255, 253, 252, 255))):
        line(d, [(x + (q + 3) * k, y - 6 * k), (x + (q - 1) * k, y + 8 * k)], 1.8 * k, c)


def baker_cap(d, x, y, k=1.0):
    """A soft black leather cap with small stars; x, y is the middle of its band."""
    black, shine = (42, 36, 48, 255), (118, 108, 134, 255)
    ell(d, x, y - 11 * k, 44 * k, 16 * k, fill=black, outline=LINE, width=1.8)
    for p, q in ((-24, -30), (0, 0), (24, 30)): curve(d, [(x, y - 26 * k), (x + p * .5 * k, y - 23 * k), (x + p * k, y - 15 * k), (x + q * k, y - 5 * k)], 1.2, 1.2, shine)
    poly(d, [(x - 37 * k, y - 7 * k), (x, y - 2 * k), (x + 37 * k, y - 7 * k), (x + 37 * k, y), (x, y + 5 * k), (x - 37 * k, y)], (58, 50, 66, 255), 1.4)
    d.chord([(x - 28 * k) * S, (y - 6 * k) * S, (x + 28 * k) * S, (y + 12 * k) * S], 0, 180, fill=black, outline=LINE, width=int(1.4 * S))
    arc(d, x, y + 3 * k, 23 * k, 6 * k, 30, 100, 1.4, shine)
    for p in (-16, 0, 16): sparkle(d, x + p * k, y - (0 if p == 0 else 2) * k, 2.6 * k, (226, 226, 238, 255))
    curve(d, [(x - 32 * k, y - 16 * k), (x - 24 * k, y - 22 * k), (x - 14 * k, y - 24 * k), (x - 8 * k, y - 24 * k)], 2.2, .8, shine)


def earmuffs(d, x, y, rx, top):
    for w, c in ((6, LINE), (3.6, (76, 68, 92, 255))):
        curve(d, [(x - rx, y), (x - rx * .9, top), (x + rx * .9, top), (x + rx, y)], w, w, c)
    for s in (-1, 1): fur(d, [(x + rx * s, y - 5), (x + (rx + 3) * s, y), (x + (rx + 3) * s, y + 6), (x + rx * s, y + 11)], 14)


def plush(d, x, y, k, fur):
    """A small fluffy toy on a bag: long ears, a pale face."""
    rim = tuple(v * 6 // 10 for v in fur[:3]) + (255,)
    for s in (-1, 1):
        ell(d, x + 1.9 * k * s, y - 6 * k, 1.5 * k, 3.2 * k, fill=fur, outline=rim, width=.7); ell(d, x + 1.8 * k * s, y + 6.4 * k, 1.5 * k, 1.8 * k, fill=fur, outline=rim, width=.7)
    ell(d, x, y + 3.2 * k, 3.4 * k, 3.6 * k, fill=fur, outline=rim, width=.7); ell(d, x, y - 1.6 * k, 4 * k, 3.6 * k, fill=fur, outline=rim, width=.7)
    ell(d, x, y - 1.2 * k, 2.8 * k, 2.3 * k, fill=(255, 226, 208, 255))
    for s in (-1, 1): ell(d, x + 1.2 * k * s, y - 1.6 * k, .7 * k, .8 * k, fill=(40, 28, 32, 255))


def big_tote(d, x, y, k=1.0, toys=False):
    """Her big brown bag with tan handles."""
    tan, brown = (190, 116, 66, 255), (98, 72, 64, 255)
    for c, w in ((LINE, 3.2), (tan, 1.8)):
        curve(d, [(x - 6 * k, y - 6 * k), (x - 5 * k, y - 17 * k), (x + 5 * k, y - 17 * k), (x + 6 * k, y - 6 * k)], w, w, c)
    poly(d, [(x - 13 * k, y - 7 * k), (x + 13 * k, y - 7 * k), (x + 11 * k, y + 8 * k), (x - 11 * k, y + 8 * k)], brown, 1.5)
    for j in range(3):
        for i in range(5):
            ell(d, x + (i * 4.6 - 9.2 + j % 2 * 1.6) * k, y + (j * 4 - 2.4) * k, .8, .8, fill=(136, 106, 94, 255))
    line(d, [(x - 12.4 * k, y - 6.4 * k), (x + 12.4 * k, y - 6.4 * k)], 2, tan)
    if toys:
        plush(d, x - 4.4 * k, y + 2 * k, .95 * k, (164, 206, 178, 255)); plush(d, x + 4.6 * k, y + 2.6 * k, .95 * k, (176, 172, 184, 255))
    else:
        line(d, [(x - 7 * k, y - 6 * k), (x - 7 * k, y - 1 * k)], 1.2, tan); ell(d, x - 7 * k, y + 1 * k, 2 * k, 2 * k, outline=(240, 200, 100, 255), width=1.1)


def umbrella(d, x, y, k=1.0):
    """See-through and purple; x, y is the hand."""
    line(d, [(x, y + 5 * k), (x, y - 32 * k)], 2.8, LINE); line(d, [(x, y + 5 * k), (x, y - 32 * k)], 1.5, (120, 100, 150, 255))
    curve(d, [(x, y + 4 * k), (x, y + 10 * k), (x + 6 * k, y + 10 * k), (x + 6 * k, y + 5 * k)], 2.6, 2.6, (176, 104, 226, 255))
    top, low, r = y - 38 * k, y - 21 * k, 19 * k
    d.pieslice([(x - r) * S, top * S, (x + r) * S, (2 * low - top) * S], 180, 360, fill=(206, 192, 250, 255), outline=(112, 88, 180, 255), width=int(1.4 * S))
    for p in (-1, 0, 1):
        ell(d, x + p * r * .667, low, r * .333, 2.6 * k, fill=(206, 192, 250, 255), outline=(112, 88, 180, 255), width=1)
    for p in (-.333, .333):
        curve(d, [(x, top + .8), (x + p * r * .8, top + 3 * k), (x + p * r, low - 4 * k), (x + p * r, low)], 1.1, 1.1, (150, 124, 214, 255))
    curve(d, [(x - r * .74, low - 5 * k), (x - r * .6, top + 5 * k), (x - r * .44, top + 4 * k), (x - r * .36, top + 3 * k)], 1.8, .8, (244, 240, 255, 255))
    line(d, [(x, top), (x, top - 4 * k)], 2, (176, 104, 226, 255))


def boater(d, x, y, k=1.0):
    """A straw hat with a flat top; x, y is the middle of its brim."""
    straw, dark = (240, 206, 134, 255), (204, 160, 88, 255)
    ell(d, x, y, 50 * k, 9.4 * k, fill=straw, outline=LINE, width=1.8)
    arc(d, x, y - 1 * k, 43 * k, 6.4 * k, 10, 170, 1.1, dark)
    poly(d, [(x - 27 * k, y - 1 * k), (x - 24 * k, y - 18 * k), (x + 24 * k, y - 18 * k), (x + 27 * k, y - 1 * k), (x, y + 3 * k)], straw, 1.8)
    ell(d, x, y - 18 * k, 24 * k, 4 * k, fill=(248, 220, 156, 255), outline=LINE, width=1.5)
    poly(d, [(x - 26 * k, y - 8 * k), (x, y - 4 * k), (x + 26 * k, y - 8 * k), (x + 27 * k, y - 1 * k), (x, y + 3 * k), (x - 27 * k, y - 1 * k)], (255, 246, 226, 255), 1.3)


def silk_flower(d, x, y, r):
    for k in range(7):
        a = k * math.pi / 3.5
        line(d, [(x, y), (x + r * math.sin(a), y - r * math.cos(a))], 1.5, (150, 130, 146, 255))
    ell(d, x, y, r * .3, r * .3, fill=(224, 158, 144, 255))


def kitty(d, x, y, k=1.0):
    """A white kitten with black ears, held up: long arms, a bell."""
    fur, rim, dark = (255, 252, 248, 255), (120, 104, 118, 255), (52, 44, 52, 255)
    curve(d, [(x + 3 * k, y + 13 * k), (x + 11 * k, y + 15 * k), (x + 11 * k, y + 7 * k)], 4 * k, 3 * k, rim); curve(d, [(x + 3 * k, y + 13 * k), (x + 11 * k, y + 15 * k), (x + 11 * k, y + 7 * k)], 2.6 * k, 1.8 * k, dark)
    ell(d, x, y + 8 * k, 6.4 * k, 9 * k, fill=fur, outline=rim, width=1)
    for s in (-1, 1):
        ell(d, x + 3.6 * s * k, y + 16 * k, 2.8 * k, 2.2 * k, fill=fur, outline=rim, width=.9); ell(d, x + 6.4 * s * k, y + 6 * k, 2.2 * k, 3.6 * k, fill=fur, outline=rim, width=.9)
        ear = [(x + 1.6 * k * s, y - 11 * k), (x + 7.4 * k * s, y - 17 * k), (x + 8.4 * k * s, y - 7 * k)]
        d.polygon([(p * S, q * S) for p, q in ear], fill=dark); line(d, ear, 1, rim)
    ell(d, x, y - 5 * k, 9 * k, 7.4 * k, fill=fur, outline=rim, width=1)
    for s in (-1, 1):
        d.pieslice([(x + 4.8 * s * k - 3.6 * k) * S, (y - 11.4 * k) * S, (x + 4.8 * s * k + 3.6 * k) * S, (y - 4.6 * k) * S], 180, 360, fill=dark)
        ell(d, x + 3.8 * k * s, y - 5 * k, 2 * k, 2.2 * k, fill=(246, 188, 72, 255)); ell(d, x + 3.8 * k * s, y - 5 * k, 1 * k, 1.8 * k, fill=(20, 16, 22, 255))
    ell(d, x, y - 2.4 * k, 1.2 * k, .9 * k, fill=(240, 130, 150, 255)); ell(d, x - 1.4 * k, y - .6 * k, 1.3 * k, .9 * k, fill=dark)
    ell(d, x, y + 3.4 * k, 1.7 * k, 1.7 * k, fill=(250, 206, 80, 255), outline=rim, width=.7)


def basket(d, x, y, k=1.0):
    """A red shopping basket, with snacks."""
    for w, c in ((3.2, LINE), (1.7, (222, 44, 52, 255))):
        curve(d, [(x - 9 * k, y - 3 * k), (x - 7 * k, y - 14 * k), (x + 7 * k, y - 14 * k), (x + 9 * k, y - 3 * k)], w, w, c)
    for p, c in ((-5, (255, 200, 60, 255)), (0, (90, 180, 230, 255)), (5, (120, 200, 90, 255))):
        d.rounded_rectangle([(x + (p - 2.8) * k) * S, (y - 9 * k) * S, (x + (p + 2.8) * k) * S, (y + 1 * k) * S], radius=1 * k * S, fill=c, outline=LINE, width=int(1 * S))
    poly(d, [(x - 11 * k, y - 4 * k), (x + 11 * k, y - 4 * k), (x + 9 * k, y + 7 * k), (x - 9 * k, y + 7 * k)], (222, 44, 52, 255), 1.4)
    for p in (-6, -2, 2, 6):
        line(d, [(x + p * k, y - 2 * k), (x + p * .86 * k, y + 5 * k)], .9, (255, 150, 150, 255))
    line(d, [(x - 9.6 * k, y + 1.6 * k), (x + 9.6 * k, y + 1.6 * k)], .9, (255, 150, 150, 255))


def coconut(d, x, y, k=1.0):
    """A green coconut with a straw and a hibiscus."""
    line(d, [(x + 2 * k, y - 6 * k), (x + 7 * k, y - 16 * k)], 2.6, LINE); line(d, [(x + 2 * k, y - 6 * k), (x + 7 * k, y - 16 * k)], 1.4, (255, 120, 150, 255))
    ell(d, x, y, 9 * k, 8.6 * k, fill=(116, 178, 78, 255), outline=LINE, width=1.4); ell(d, x - 3 * k, y + 1 * k, 2 * k, 3.4 * k, fill=(160, 210, 116, 255))
    ell(d, x, y - 6 * k, 5.6 * k, 2.4 * k, fill=(255, 252, 240, 255), outline=(150, 120, 90, 255), width=1)
    petals(d, x - 6 * k, y - 5 * k, 3.6 * k, (240, 70, 110, 255), (255, 220, 90, 255), (150, 30, 70, 255))


def quilted(d, x, y, k=1.0):
    """A shiny black bag on a gold chain."""
    curve(d, [(x - 8 * k, y - 4 * k), (x - 5 * k, y - 14 * k), (x + 5 * k, y - 14 * k), (x + 8 * k, y - 4 * k)], 1.8, 1.8, (226, 186, 96, 255))
    d.rounded_rectangle([(x - 11 * k) * S, (y - 5 * k) * S, (x + 11 * k) * S, (y + 7 * k) * S], radius=2.4 * k * S, fill=(40, 34, 48, 255), outline=(150, 136, 160, 255), width=int(1.1 * S))
    for p in (-6, 0, 6):
        line(d, [(x + (p - 3) * k, y - 3 * k), (x + (p + 3) * k, y + 5.4 * k)], .8, (122, 110, 140, 255)); line(d, [(x + (p + 3) * k, y - 3 * k), (x + (p - 3) * k, y + 5.4 * k)], .8, (122, 110, 140, 255))
    ell(d, x, y, 1.9 * k, 1.5 * k, fill=(240, 204, 110, 255))


def checks(d, x, y, w, h, n=2.4):
    """The black and white check of a khan ran."""
    d.rectangle([x * S, y * S, (x + w) * S, (y + h) * S], fill=(250, 248, 250, 255), outline=LINE, width=int(1 * S))
    j = 0
    while j * n < h - .4:
        i = j % 2
        while i * n < w - .4:
            d.rectangle([(x + i * n) * S, (y + j * n) * S, min(x + w, x + (i + 1) * n) * S, min(y + h, y + (j + 1) * n) * S], fill=(44, 38, 52, 255)); i += 2
        j += 1


def tartan(d, p, q, r, s):
    d.rectangle([p * S, q * S, r * S, s * S], fill=(186, 36, 52, 255), outline=LINE, width=int(1 * S))
    for i in range(1, 4):
        x = p + (r - p) * i / 4; line(d, [(x, q + .6), (x, s - .6)], .9, (52, 32, 50, 255) if i % 2 else (250, 230, 224, 255))
    line(d, [(p + .6, (q + s) / 2), (r - .6, (q + s) / 2)], .9, (52, 32, 50, 255))


def look_dress(d):
    """What is different from the princess dress: straps, sleeves and patterns."""
    if LOOK == "BDAY":                                                 # soft gray top and long skirt
        poly(d, [(56, 101), (80, 101), (85, 122.6), (51, 122.6)], DRESS, 1.8)
        for a, b in (((60, 107), (58, 120)), ((76, 107), (78, 120))):
            line(d, [a, b], 1.3, DRESS_DARK)
        poly(d, [(52, 90), (57, 86), (79, 86), (84, 90), (82, 95), (54, 95)], SKIN, 1.6)
        poly(d, [(62, 85), (68, 89.6), (74, 85), (81, 94), (81, 104), (55, 104), (55, 94)], DRESS_LIGHT, 1.8)
        line(d, [(56, 102), (80, 102)], 1.3, DRESS_DARK)
        return
    if LOOK == "GALLERY":                                              # a black dress off the shoulders, with a ribbon
        poly(d, [(56, 102), (80, 102), (88, 117), (81, 122), (74, 117), (68, 122), (61, 117), (54, 122), (48, 117)], DRESS, 1.8)
        poly(d, [(52, 90), (57, 86), (79, 86), (84, 90), (82, 95), (54, 95)], SKIN, 1.6)
        for s in (-1, 1):
            ell(d, 68 + 15.4 * s, 93, 6.4, 4.8, fill=DRESS, outline=LINE, width=1.6)
        poly(d, [(55, 92), (68, 94), (81, 92), (80, 105), (56, 105)], DRESS_LIGHT, 1.8)
        for x in (59.4, 63, 73, 76.6):
            line(d, [(x, 96), (x, 103.4)], 1, DRESS_DARK)
        for s in (-1, 1):
            ell(d, 68 + 2.6 * s, 95.4, 2.4, 1.7, fill=(30, 24, 36, 255), outline=DRESS_DARK, width=.7); line(d, [(68, 96), (68 + 2 * s, 101)], 1.1, (30, 24, 36, 255))
        line(d, [(61, 87.4), (68, 90.4), (75, 87.4)], 1.2, (240, 196, 96, 255))
        return
    if LOOK == "PILATES":                                              # a gray set, a white wrap top with a bow
        for s in (-1, 1):
            poly(d, [(68, 103), (68 + 13 * s, 103), (68 + 14 * s, 123), (68 + 3 * s, 123), (68, 111)], DRESS, 1.8)
        poly(d, [(55, 88), (62, 85), (74, 85), (81, 88), (81, 104), (55, 104)], DRESS_LIGHT, 1.8)
        poly(d, [(62.4, 85), (73.6, 85), (68, 96)], (188, 188, 184, 255), 1)
        poly(d, [(64.6, 84), (71.4, 84), (68, 89.4)], SKIN, 0)
        line(d, [(62, 86), (69, 97), (75, 101)], 1.3, DRESS_DARK); line(d, [(74, 86), (68, 96)], 1.3, DRESS_DARK)
        for s in (-1, 1):
            ell(d, 74 + 3 * s, 102, 2.9, 2, fill=DRESS_LIGHT, outline=LINE, width=1); line(d, [(74, 102.6), (74 + 2.4 * s, 110)], 1.8, DRESS_LIGHT)
        return
    if LOOK in ("PIANO", "BLONDE", "LEOPARD", "BUTTERFLY"):            # trousers for these four
        for s in (-1, 1):
            poly(d, [(68, 104), (68 + 14 * s, 103), (68 + 17 * s, 123), (68 + 2.4 * s, 123), (68, 111)], DRESS, 1.8)
            line(d, [(68 + 8 * s, 112), (68 + 10 * s, 121)], 1.8, (142, 174, 216, 255) if LOOK in ("PIANO", "BLONDE") else (92, 86, 116, 255))
    if LOOK in ("STORE", "BOAT", "SUNHAT"):                            # a black top with thin straps
        if LOOK == "STORE":
            for s in (-1, 1):
                poly(d, [(68, 103), (68 + 13 * s, 103), (68 + 19 * s, 122), (68 + 2.4 * s, 122), (68, 110)], DRESS, 1.8)
                for a, b, c in ((4.4, 5.4, DRESS_DARK), (8, 10, (214, 74, 96, 255)), (11.4, 14.4, DRESS_DARK)): line(d, [(68 + a * s, 105.4), (68 + b * s, 120.4)], 1.3, c)
        elif LOOK == "BOAT":                                           # a denim skirt
            poly(d, [(56, 101), (80, 101), (87, 119), (49, 119)], DRESS, 1.8); line(d, [(68, 104), (68, 117)], 1.2, (54, 88, 136, 255)); line(d, [(51, 116.4), (85, 116.4)], 1.1, (178, 204, 234, 255))
            for s in (-1, 1): line(d, [(68 + 5 * s, 106), (68 + 11 * s, 107.6)], 1.2, (178, 204, 234, 255))
        else:                                                          # a long blue wrap skirt, tied at the side
            poly(d, [(56, 101), (80, 101), (89, 123), (47, 123)], DRESS, 1.8)
            for a, b in (((58, 105), (52, 121)), ((64, 105), (62, 121)), ((77, 105), (74, 121))): line(d, [a, b], 1.5, DRESS_DARK)
            for x, y in ((57, 114), (68, 112), (69, 119), (81, 115)): petals(d, x, y, 2.6, (236, 250, 252, 255), (255, 226, 130, 255), (120, 190, 214, 255))
            for q in ((86, 113), (90, 107)): poly(d, [(79, 103), (q[0] - 3, q[1] + 1), (q[0] + 1, q[1] - 2)], DRESS_DARK, 1.2)
        poly(d, [(52, 90), (57, 86), (79, 86), (84, 90), (82, 95), (54, 95)], SKIN, 1.6)
        for s in (-1, 1) if LOOK == "STORE" else (): line(d, [(68 + 10 * s, 85.6), (68 + 11 * s, 92)], 1.8, DRESS_LIGHT)
        if LOOK != "STORE": line(d, [(61, 85.4), (76, 92)], 2.4, (44, 40, 52, 255))
        poly(d, [(55, 91), (81, 91), (80.4, 104), (55.6, 104)], (44, 40, 52, 255), 1.8); curve(d, [(58, 95), (68, 97.6), (78, 95)], 1.2, 1, (98, 90, 114, 255))
        if LOOK == "STORE": line(d, [(57, 87), (80, 104)], 1.7, (214, 208, 226, 255))
        if LOOK == "BOAT":                                             # a big beach towel round her shoulders
            for s in (-1, 1):
                p = [(68 + 9 * s, 84.4), (68 + 17 * s, 86), (68 + 25 * s, 96), (68 + 27 * s, 116), (68 + 15 * s, 117), (68 + 11 * s, 98)]
                poly(d, p, DRESS_LIGHT, 1.8)
                line(d, [(68 + 10.4 * s, 88), (68 + 12.6 * s, 98), (68 + 16.4 * s, 115)], 1.8, (226, 244, 250, 255))
                for x, y, r in ((18, 93, 3), (22, 102, 3.4), (18.6, 109, 2.8)): ell(d, 68 + x * s, y, r, r * .8, fill=DRESS_DARK)
        return
    if LOOK == "SILKPJ":                                               # cream satin pajamas, black dots and piping
        trousers(d, DRESS, (214, 200, 184, 255), 18)
        for x, y in ((58, 109), (62, 117), (76, 110), (80, 117), (54, 116)): ell(d, x, y, 1.1, 1.1, fill=DRESS_DARK)
        for s in (-1, 1):
            ell(d, 68 + 16 * s, 91.6, 8.4, 6.8, fill=DRESS_LIGHT, outline=LINE, width=1.8); curve(d, [(68 + 20 * s, 86.6), (68 + 22 * s, 91), (68 + 20 * s, 96.6)], 1.3, 1.3, DRESS_DARK)
            ell(d, 68 + 15 * s, 90, 1.1, 1.1, fill=DRESS_DARK)
        poly(d, [(54, 88), (61, 85), (75, 85), (82, 88), (83, 108), (53, 108)], DRESS_LIGHT, 1.8)
        for x, y in ((58, 94), (62, 101), (57, 104.6), (74, 104.6), (80, 101.6)): ell(d, x, y, 1.2, 1.2, fill=DRESS_DARK)
        poly(d, [(63, 84), (73, 84), (68, 92)], SKIN, 0)
        for s in (-1, 1): poly(d, [(68, 93), (68 + 4 * s, 84), (68 + 10.4 * s, 86), (68 + 8 * s, 92)], DRESS_LIGHT, 0); line(d, [(68, 93), (68 + 8 * s, 92), (68 + 10.4 * s, 86)], 1.3, DRESS_DARK)
        line(d, [(68, 94), (68, 107)], 1, (206, 190, 174, 255))
        for y in (97, 102.6): ell(d, 68, y, 1, 1, fill=(178, 140, 116, 255))
        line(d, [(73, 96), (73, 101), (79, 101), (79, 96)], 1.2, DRESS_DARK)
        return
    if LOOK == "HEARTS":                                               # a big cream jumper with small blue hearts
        trousers(d, DRESS, (124, 146, 188, 255))
        poly(d, [(52, 88), (61, 85), (75, 85), (84, 88), (85, 109), (51, 109)], DRESS_LIGHT, 1.8); line(d, [(52, 105.4), (84, 105.4)], 1.3, (222, 206, 180, 255))
        curve(d, [(61, 86), (68, 89.6), (75, 86)], 2.6, 2.6, (236, 222, 198, 255))
        for x, y in ((59, 95), (68, 94), (77, 95), (63.4, 101), (72.6, 101)):
            for s in (-1, 1): ell(d, x + .9 * s, y, 1.25, 1.2, fill=DRESS_DARK)
            d.polygon([((x - 2) * S, (y + .3) * S), ((x + 2) * S, (y + .3) * S), (x * S, (y + 2.9) * S)], fill=DRESS_DARK)
        return
    if LOOK in ("LILY", "RIBBON"):                                     # a halter top tied at the neck, jeans
        trousers(d, DRESS, (150, 176, 214, 255) if LOOK == "LILY" else (112, 120, 152, 255), 18)
        poly(d, [(52, 90), (57, 86), (79, 86), (84, 90), (82, 95), (54, 95)], SKIN, 1.6)
        poly(d, [(62, 84), (74, 84), (81, 95), (82, 107), (54, 107), (55, 95)], DRESS_LIGHT, 1.8)
        if LOOK == "LILY":
            for a, b in (((60, 105), (66, 96)), ((66, 96), (74, 92)), ((76, 105), (72, 98))): line(d, [a, b], 1.2, (142, 172, 146, 255))
            for x, y, r in ((60, 101, 4.4), (76, 102, 4.6), (68, 104, 3.6), (63, 94, 2.8)): petals(d, x, y, r, (250, 150, 186, 255), (255, 232, 190, 255), DRESS_DARK, 6)
            for s in (-1, 1): line(d, [(76, 87), (78 + 2.4 * s, 97)], 1.9, (196, 180, 160, 255)); line(d, [(76, 87), (78 + 2.4 * s, 96.6)], 1.1, (255, 252, 242, 255))
            for s in (-1, 1): poly(d, [(76, 86.6), (76 + 6 * s, 83.6), (76 + 6 * s, 89.4)], (255, 252, 242, 255), 1)
        else:
            for x, y in ((60, 93), (67, 91), (58, 99.6), (65, 98), (62, 104.4), (70, 104)): ell(d, x, y, 1.7, 1.7, fill=DRESS_DARK)
            poly(d, [(71, 85), (78, 85), (79, 111), (72.4, 109)], DRESS_LIGHT, 1.4)
            for y in (89, 95, 101, 106.6): ell(d, 75.4 + (y % 2) * .6, y, 1.6, 1.6, fill=DRESS_DARK)
        return
    if LOOK == "SNOWY":                                                # a fluffy white jacket over dark red, black cargo trousers
        trousers(d, DRESS, (110, 110, 136, 255), 19)
        for s in (-1, 1): d.rectangle([(68 + 11.6 * s - 3) * S, 111 * S, (68 + 11.6 * s + 3) * S, 116 * S], fill=(80, 80, 102, 255))
        poly(d, [(59, 86), (77, 86), (78, 104), (58, 104)], DRESS_DARK, 1.4)
        for s in (-1, 1):
            poly(d, [(68 + 6 * s, 84), (68 + 14 * s, 86), (68 + 19 * s, 107), (68 + 9 * s, 107)], DRESS_LIGHT, 1.8)
            for x, y in ((12, 92), (14, 98), (13, 103)): arc(d, 68 + x * s, y, 2.4, 1.8, 20, 160, 1.1, (214, 204, 206, 255))
        return
    if LOOK == "OCEAN":                                                # a blue dress like water, thin straps, folds at the top
        poly(d, [(56, 101), (80, 101), (90, 121), (46, 121)], DRESS, 1.8)
        for x, y, r in ((56, 111, 4), (66, 116, 4.4), (78, 111, 4), (84, 117, 3), (54, 117.6, 2.6)): ell(d, x, y, r, r * .55, fill=(168, 206, 244, 255))
        for x, y, r in ((62, 107, 3.4), (74, 106, 3), (74, 118, 3.6), (59, 114.6, 2)): ell(d, x, y, r, r * .5, fill=DRESS_DARK)
        poly(d, [(52, 90), (57, 86), (79, 86), (84, 90), (82, 95), (54, 95)], SKIN, 1.6)
        for s in (-1, 1): line(d, [(68 + 10 * s, 85.4), (68 + 11.6 * s, 92)], 1.8, DRESS)
        poly(d, [(55, 91.4), (68, 93.6), (81, 91.4), (80.4, 103), (55.6, 103)], DRESS_LIGHT, 1.8)
        for y, q in ((93, 3), (95.4, 3.4), (98, 3.2)): curve(d, [(57, y), (68, y + q), (79, y)], 1.2, 1.2, (186, 216, 248, 255) if y < 95 else DRESS_DARK)
        ell(d, 62, 100.6, 3, 1.4, fill=(168, 206, 244, 255)); ell(d, 75, 100, 2.6, 1.3, fill=DRESS_DARK)
        return
    if LOOK == "CROCHET":                                              # a beach dress of crochet, a colour for each row
        rows = ((232, 128, 104, 255), (238, 190, 92, 255), (140, 176, 140, 255), (178, 150, 206, 255))
        poly(d, [(56, 100), (80, 100), (90, 120), (46, 120)], DRESS, 1.8)
        for i, y in enumerate((104, 108.4, 112.8, 117.2)):
            half = 11.4 + (y - 100) * .5; n = round(half / 2.2)
            line(d, [(68 - half + 2 * half * k / (2 * n), y + (1.1 if k % 2 else -1.1)) for k in range(2 * n + 1)], 1.9, rows[i])
        for k in range(10): ell(d, 47.6 + k * 4.55, 120.4, 2.6, 2.2, fill=DRESS_LIGHT, outline=DRESS_DARK, width=.9)
        poly(d, [(52, 90), (57, 86), (79, 86), (84, 90), (82, 95), (54, 95)], SKIN, 1.6)
        for s in (-1, 1): line(d, [(68 + 7 * s, 84.6), (68 + 10.6 * s, 91)], 2, (196, 172, 214, 255))
        poly(d, [(55, 90.6), (81, 90.6), (80.4, 102), (55.6, 102)], DRESS_LIGHT, 1.8)
        for i, y in enumerate((93.4, 97.4)): line(d, [(57 + k * 2.2, y + (1 if k % 2 else -1)) for k in range(11)], 1.8, rows[(i + 2) % 4])
        line(d, [(55.6, 101.6), (80.4, 101.6)], 2, (178, 150, 206, 255))
        for s in (-1, 1): curve(d, [(79, 102), (79 + 5 * s, 104), (79 + 3 * s, 111)], 1.5, 1.2, (178, 150, 206, 255))
        return
    if LOOK == "KNIT":                                                 # a cream cable vest, a white pleated skirt, white socks
        for x in (59, 77): d.rectangle([(x - 4) * S, 118.6 * S, (x + 4) * S, 124 * S], fill=(255, 255, 255, 255)); line(d, [(x - 3, 127), (x + 1, 125)], 1.3, (70, 74, 100, 255)); line(d, [(x, 128.4), (x + 4, 126.2)], 1.3, (70, 74, 100, 255))
        poly(d, [(56, 104), (80, 104), (89, 118), (47, 118)], DRESS, 1.8)
        for x in (54, 61, 68, 75, 82): line(d, [(68 + (x - 68) * .78, 109), (x, 116.6)], 1.2, (222, 204, 206, 255))
        poly(d, [(55, 87.4), (61, 85), (75, 85), (81, 87.4), (82, 108), (54, 108)], DRESS_LIGHT, 1.8)
        for x in (59, 68, 77):                                         # cables
            for k in range(5 if x != 68 else 3):
                y = (90 if x != 68 else 96) + k * 3.2
                line(d, [(x - 1.7, y), (x + 1.7, y + 2.6)], 1.2, DRESS_DARK); line(d, [(x + 1.7, y), (x + .5, y + 1)], 1, DRESS_DARK)
        line(d, [(55, 105.4), (81, 105.4)], 1.2, DRESS_DARK)
        poly(d, [(63, 84), (73, 84), (68, 91.4)], SKIN, 0); line(d, [(62.4, 85), (68, 92.4), (73.6, 85)], 1.7, (232, 216, 170, 255))
        ell(d, 75, 91.6, 1, 1.3, fill=(44, 56, 104, 255))
        return
    if LOOK == "SIAM":                                                 # white silk, a sparkling pale blue sash, silver belt and chains
        silver, dark = (226, 230, 238, 255), (140, 146, 164, 255)
        poly(d, [(56, 102), (80, 102), (86, 123), (50, 123)], DRESS, 1.8)
        for a, b in (((64, 106), (60, 120)), ((68, 106), (68, 121)), ((72, 106), (77, 120))): line(d, [a, b], 1.2, (208, 204, 212, 255))
        for x, y in ((56, 113), (64, 115), (73, 112), (80, 117), (57, 119.4), (72, 119)): ell(d, x, y, 1, .8, fill=(224, 216, 208, 255))
        poly(d, [(52, 90), (57, 86), (79, 86), (84, 90), (82, 95), (54, 95)], SKIN, 1.6)
        ell(d, 84, 92.6, 7, 6, fill=(255, 252, 250, 255), outline=LINE, width=1.6)
        poly(d, [(55, 95), (72, 84.6), (83, 87), (81, 104), (55, 104)], DRESS_LIGHT, 1.8)
        poly(d, [(78, 86), (87, 89), (95, 120), (85, 117)], DRESS_LIGHT, 1.6)
        for x, y in ((62, 95.6), (69, 91.6), (76, 88.6), (61, 101), (68, 98), (75, 95), (76, 101), (84, 95), (86, 101.6), (88, 108), (90, 114)):
            for s in (-1, 1): line(d, [(x - 1.6, y - 1.6 * s), (x + 1.6, y + 1.6 * s)], .9, (246, 252, 255, 255))
        line(d, [(87, 91), (93.6, 118)], 1, DRESS_DARK)
        for w, c in ((1.8, dark), (1, silver)): line(d, [(76, 86), (71, 95), (62, 104)], w, c)
        for w, c in ((1.6, dark), (.9, silver)): line(d, [(62, 85), (67, 95), (73, 85)], w, c)
        petals(d, 67, 96.4, 2.9, silver, (255, 244, 206, 255), dark)
        line(d, [(54.6, 104), (81.4, 104)], 4.8, dark); line(d, [(55, 104), (81, 104)], 3.2, silver)
        for x in (58, 62, 74, 78): ell(d, x, 104, .9, .9, fill=dark)
        petals(d, 68, 104.4, 4, silver, (255, 255, 255, 255), dark, 6)
        return
    if LOOK == "ANGEL":                                                # ivory lace with pearls, a draped skirt with a lace flounce
        lace, rim, pearl = (255, 252, 246, 255), (204, 184, 172, 255), (255, 253, 248, 255)
        for x in (59, 77): ell(d, x, 127, 8, 5, fill=(214, 218, 230, 255), outline=LINE, width=1.8); sparkle(d, x + 2, 125.6, 2.4)
        for s in (-1, 1):                                              # lace falling at the sides
            for k in range(4): ell(d, 68 + (20 + k % 2 * 2) * s, 109 + k * 4, 4.4, 3.4, fill=lace, outline=rim, width=.9)
        poly(d, [(55, 101), (81, 101), (90, 115), (46, 115)], DRESS, 1.8)
        for row, n, a, b in ((119.4, 9, 45, 91), (115.4, 8, 47, 89)):
            for k in range(n): ell(d, a + (b - a) * k / (n - 1), row, 3.9, 3.4, fill=lace, outline=rim, width=.9)
        for y, q in ((105, 1.6), (108.6, 2), (112, 2)): curve(d, [(54 - (y - 104) * .6, y - 1), (68, y + q * 2), (82 + (y - 104) * .6, y - 1)], 1.1, 1.1, rim)
        poly(d, [(52, 90), (57, 86), (79, 86), (84, 90), (82, 95), (54, 95)], SKIN, 1.6)
        for s in (-1, 1): line(d, [(68 + 11.6 * s, 85.6), (68 + 12 * s, 92)], 2.6, lace)
        poly(d, [(54.6, 91), (61, 88.6), (68, 91), (75, 88.6), (81.4, 91), (80.4, 103), (55.6, 103)], DRESS_LIGHT, 1.8)
        for x, y in ((60, 99.6), (76, 99.6), (68, 100.4)): petals(d, x, y, 2.4, lace, (244, 222, 210, 255), (228, 206, 196, 255))
        line(d, [(55.4, 91.4), (61, 89.4), (68, 91.8), (75, 89.4), (80.6, 91.4)], 1.8, lace)
        for s in (-1, 1):                                              # strings of pearls
            for k in range(6):
                a = math.pi * k / 5
                ell(d, 68 + (6.2 + 5.6 * math.cos(a)) * s, 92.4 + 4.4 * math.sin(a), 1.25, 1.25, fill=pearl, outline=(190, 168, 158, 255), width=.5)
        ell(d, 68, 94.6, 1.7, 1.9, fill=pearl, outline=(190, 168, 158, 255), width=.6)
        return
    if LOOK == "PINSTRIPE":                                            # a navy dress with stripes, a flounce at the hem
        poly(d, [(57, 101), (79, 101), (85, 113), (51, 113)], DRESS, 1.8)
        poly(d, [(51, 112), (85, 112), (92, 121), (44, 121)], DRESS_LIGHT, 1.8)
        for x in (55, 61.6, 74.4, 81): line(d, [(68 + (x - 68) * .84, 103), (x, 111.4)], 1.2, DRESS_DARK)
        for x in (50, 56, 62, 68, 74, 80, 86): line(d, [(68 + (x - 68) * .86, 113.6), (x, 119.8)], 1.2, DRESS_DARK)
        for s in (-1, 1):
            ell(d, 68 + 16 * s, 92, 8.4, 6.8, fill=DRESS_LIGHT, outline=LINE, width=1.8)
            for q in (13.4, 18.4): line(d, [(68 + q * s, 87.4), (68 + (q + 1) * s, 96.6)], 1.1, DRESS_DARK)
        poly(d, [(55, 88), (61, 85), (75, 85), (81, 88), (80, 103), (56, 103)], DRESS_LIGHT, 1.8)
        for x in (59, 63.4, 72.6, 77): line(d, [(x, 88), (x, 101)], 1.2, DRESS_DARK)
        poly(d, [(62, 84), (74, 84), (68, 94)], SKIN, 0); line(d, [(62, 85), (68, 94.4), (74, 85)], 1.2, DRESS_DARK); line(d, [(56.6, 102.4), (79.4, 102.4)], 2, (34, 40, 74, 255))
        return
    if LOOK == "GARDEN":                                               # a black jacket, a pale green skirt with flowers
        poly(d, [(57, 102), (79, 102), (86, 122), (50, 122)], DRESS, 1.8)
        for x, y in ((56, 110), (64, 115), (72, 109.6), (80, 116), (57, 119), (72, 119)): petals(d, x, y, 2.7, (250, 150, 134, 255), (255, 226, 160, 255), (206, 96, 92, 255)); ell(d, x + 3.4, y + 1.8, 1.3, .9, fill=(98, 150, 112, 255))
        poly(d, [(54, 88), (61, 85), (75, 85), (82, 88), (82, 105), (54, 105)], DRESS_LIGHT, 1.8)
        poly(d, [(63, 84), (73, 84), (72, 87.4), (64, 87.4)], SKIN, 0)
        for x, y in ((62, 93), (74, 93), (62, 100), (74, 100)): ell(d, x, y, 1.4, 1.4, fill=(236, 236, 246, 255))
        return
    if LOOK == "THAI":                                                 # a Thai dress: silk over one shoulder, a gold belt
        gold, shine = (232, 188, 88, 255), (255, 232, 160, 255)
        poly(d, [(56, 102), (80, 102), (85, 123), (51, 123)], DRESS, 1.8)
        for y in (110, 115, 120):
            for x in (56, 61, 77, 82):
                if abs(x - 68) < 12 + (y - 102) * .22: ell(d, x, y, 1, 1, fill=(244, 170, 150, 255))
        for x in (65, 68, 71): line(d, [(68 + (x - 68) * .6, 106), (x, 121)], 1.2, DRESS_DARK)
        poly(d, [(52, 90), (57, 86), (79, 86), (84, 90), (82, 95), (54, 95)], SKIN, 1.6)
        poly(d, [(55, 94), (73, 84.6), (82, 87), (81, 104), (55, 104)], DRESS_LIGHT, 1.8)
        for a, b in (((57, 98), (76, 87)), ((58, 102), (80, 90)), ((66, 103), (80, 96))): line(d, [a, b], 1.1, (206, 110, 144, 255))
        poly(d, [(80, 87), (85, 90), (90, 116), (83, 112)], (222, 122, 154, 255), 1.5)
        line(d, [(54.6, 104), (81.4, 104)], 4.6, LINE); line(d, [(55, 104), (81, 104)], 3.2, gold); ell(d, 68, 104, 3.4, 3, fill=shine, outline=(176, 126, 50, 255), width=1)
        line(d, [(61, 86), (67, 96), (74, 86)], 1.2, gold); ell(d, 67, 97, 2.6, 2.6, fill=gold, outline=(176, 126, 50, 255), width=.9)
        return
    if LOOK == "LIGHTS":                                               # an open black leather jacket, a soft grey skirt
        poly(d, [(57, 101), (79, 101), (85, 121), (51, 121)], DRESS, 1.8); line(d, [(66, 104), (65, 114)], 1.1, (222, 222, 232, 255)); line(d, [(70, 104), (71, 116)], 1.1, (222, 222, 232, 255))
        poly(d, [(60, 86), (76, 86), (77, 103), (59, 103)], (62, 54, 72, 255), 1.4); poly(d, [(62, 84), (74, 84), (73, 89), (63, 89)], SKIN, 0)
        line(d, [(63, 86), (68, 94), (73, 86)], 1, (206, 206, 220, 255))
        for s in (-1, 1): poly(d, [(68, 95), (68 + 4.4 * s, 92.6), (68 + 2 * s, 97)], (226, 226, 238, 255), 0)
        for s in (-1, 1):
            poly(d, [(68 + 6 * s, 84), (68 + 13 * s, 87), (68 + 18 * s, 111), (68 + 7 * s, 111)], DRESS_LIGHT, 1.8)
            curve(d, [(68 + 12 * s, 92), (68 + 13 * s, 97), (68 + 12 * s, 101), (68 + 14 * s, 106)], 1.8, .8, DRESS_DARK); line(d, [(68 + 7 * s, 88), (68 + 8 * s, 108)], .9, DRESS_DARK)
        return
    if LOOK == "DENIM":                                                # a denim jacket, a long checked skirt
        poly(d, [(57, 101), (79, 101), (88, 122), (48, 122)], DRESS, 1.8)
        for y in (109, 116): line(d, [(68 - 11 - (y - 101) * .4, y), (68 + 11 + (y - 101) * .4, y)], 1.5, (76, 88, 176, 255))
        for x in (53, 63, 73, 83): line(d, [(68 + (x - 68) * .66, 103), (x, 120.6)], 1.1, (240, 238, 248, 255))
        poly(d, [(60, 85), (76, 85), (77, 103), (59, 103)], (40, 34, 46, 255), 1.4)
        for s in (-1, 1):
            poly(d, [(68 + 6 * s, 84), (68 + 13 * s, 87), (68 + 17 * s, 109), (68 + 7 * s, 109)], DRESS_LIGHT, 1.8)
            line(d, [(68 + 8 * s, 95), (68 + 14 * s, 95)], 1.1, DRESS_DARK); line(d, [(68 + 7.6 * s, 106.6), (68 + 16 * s, 106.6)], 1.1, DRESS_DARK)
            for y in (90, 97.6, 103): ell(d, 68 + 8.2 * s, y, 1, 1, fill=(52, 48, 70, 255))
        return
    if LOOK == "PICNIC":                                               # a white tee with two friends on it, wide black trousers
        for s in (-1, 1):
            poly(d, [(68, 103), (68 + 14 * s, 103), (68 + 19 * s, 121), (68 + 3 * s, 121), (68, 111)], DRESS, 1.8)
            ell(d, 68 + 16 * s, 91.6, 8, 6.6, fill=DRESS_LIGHT, outline=LINE, width=1.8)
        poly(d, [(54, 88), (61, 85), (75, 85), (82, 88), (82, 107), (54, 107)], DRESS_LIGHT, 1.8)
        poly(d, [(62, 84), (74, 84), (72, 87.6), (64, 87.6)], SKIN, 0); bear_and_bunny(d, 68, 98, 1.05)
        return
    if LOOK == "SWEATER":                                              # a dusty pink jumper over a white collar
        poly(d, [(57, 103), (79, 103), (87, 120), (49, 120)], DRESS, 1.8)
        for x in (56, 64, 72, 80): line(d, [(68 + (x - 68) * .8, 109), (x, 118.4)], 1.1, (112, 100, 128, 255))
        poly(d, [(53, 88), (61, 85), (75, 85), (83, 88), (84, 109), (52, 109)], DRESS_LIGHT, 1.8); line(d, [(53, 105.4), (83, 105.4)], 1.3, DRESS_DARK)
        for x in (58, 63, 68, 73, 78): line(d, [(x, 106.4), (x, 108)], 1, DRESS_DARK)
        poly(d, [(64, 84), (72, 84), (68, 91)], SKIN, 0)
        for s in (-1, 1): poly(d, [(68, 92), (68 + 3.4 * s, 84), (68 + 10 * s, 85.6), (68 + 8 * s, 95)], (255, 255, 255, 255), 1.3)
        return
    if LOOK == "DAISY":                                                # a navy jacket with white sleeves, a daisy skirt, sneakers
        for s in (-1, 1): ell(d, 68 + 9 * s, 127, 8.2, 5, fill=(255, 255, 255, 255), outline=LINE, width=1.6); line(d, [(68 + 6.6 * s, 125), (68 + 11.4 * s, 125)], 1.1, (96, 170, 132, 255))
        poly(d, [(57, 102), (79, 102), (87, 120), (49, 120)], DRESS, 1.8)
        for x, y in ((55, 115), (62, 111), (69, 116), (75, 111), (82, 116)): daisy(d, x, y, 2.9)
        poly(d, [(60, 86), (76, 86), (77, 104), (59, 104)], (30, 26, 38, 255), 1.4); poly(d, [(62, 84), (74, 84), (73, 89), (63, 89)], SKIN, 0)
        for s in (-1, 1):
            poly(d, [(68 + 6 * s, 84), (68 + 13 * s, 87), (68 + 16 * s, 107), (68 + 6 * s, 107)], DRESS_LIGHT, 1.8)
            line(d, [(68 + 7 * s, 105), (68 + 15 * s, 105)], 1.3, (250, 248, 250, 255))
            for y in (91, 96, 101): ell(d, 68 + 7.6 * s, y, 1, 1, fill=(236, 236, 246, 255))
        return
    if LOOK == "CITY":                                                 # a long black dress, a silver pendant
        poly(d, [(57, 101), (79, 101), (84, 122), (52, 122)], DRESS, 1.8); curve(d, [(76, 106), (78, 112), (77, 116), (79, 120)], 2, .9, DRESS_DARK)
        poly(d, [(52, 90), (57, 86), (79, 86), (84, 90), (82, 95), (54, 95)], SKIN, 1.6)
        poly(d, [(56, 91), (80, 91), (81, 104), (55, 104)], DRESS_LIGHT, 1.8)
        for y in (96, 100): curve(d, [(58, y), (64, y + 1.6), (72, y + 1.6), (78, y)], 1, 1, DRESS_DARK)
        line(d, [(62, 86), (68, 94), (74, 86)], 1, (190, 188, 206, 255)); d.rectangle([66.4 * S, 93 * S, 69.6 * S, 97 * S], fill=(214, 214, 228, 255))
        return
    if LOOK == "CORAL":                                                # a coral top with thin white stripes, a cream skirt
        poly(d, [(57, 102), (79, 102), (89, 120), (47, 120)], DRESS, 1.8)
        for x in (55, 62, 74, 81): line(d, [(68 + (x - 68) * .8, 107), (x, 118)], 1.2, (220, 206, 198, 255))
        poly(d, [(52, 90), (57, 86), (79, 86), (84, 90), (82, 95), (54, 95)], SKIN, 1.6)
        for s in (-1, 1): line(d, [(68 + 9 * s, 93), (68 + 8 * s, 85.6)], 2.6, DRESS_LIGHT)
        poly(d, [(56, 91), (80, 91), (81, 105), (55, 105)], DRESS_LIGHT, 1.8)
        for x in (59.4, 63.6, 72.4, 76.6): line(d, [(x, 92.6), (x + (x - 68) * .06, 103.6)], 1.1, (255, 236, 226, 255))
        line(d, [(68, 92), (68, 104)], 1.2, (186, 74, 60, 255))
        return
    if LOOK == "EMBROID":                                              # a loose white blouse, dark denim shorts with flowers
        for s in (-1, 1):
            poly(d, [(68, 104), (68 + 15 * s, 104), (68 + 18 * s, 119), (68 + 2.4 * s, 119), (68, 112)], DRESS, 1.8)
            line(d, [(68 + 3.4 * s, 117), (68 + 16.6 * s, 117)], 1, (112, 112, 140, 255))
            petals(d, 68 + 12.4 * s, 113, 2.7, (246, 120, 78, 255), (255, 216, 110, 255), (170, 60, 50, 255)); ell(d, 68 + 7 * s, 114.6, 1.2, 1.2, fill=(246, 120, 78, 255))
        poly(d, [(53, 88), (60, 85), (76, 85), (83, 88), (85, 109), (51, 109)], DRESS_LIGHT, 1.8)
        poly(d, [(60, 84), (76, 84), (74, 88.6), (62, 88.6)], SKIN, 0); line(d, [(60.6, 85), (62, 89), (74, 89), (75.4, 85)], 1.2, DRESS_DARK)
        for a, b in ((60, 58), (68, 68), (76, 78)): line(d, [(a, 95), (b, 106)], 1.1, DRESS_DARK)
        return
    if LOOK == "TEAL":                                                 # a white top knotted in front, blue jeans
        for s in (-1, 1):
            poly(d, [(68, 101), (68 + 14 * s, 101), (68 + 18 * s, 123), (68 + 2.4 * s, 123), (68, 110)], DRESS, 1.8)
            line(d, [(68 + 8 * s, 109), (68 + 10 * s, 121)], 1.6, (142, 174, 216, 255))
        poly(d, [(54, 88), (60, 85), (76, 85), (82, 88), (81, 105), (55, 105)], DRESS_LIGHT, 1.8)
        poly(d, [(61, 84), (75, 84), (68, 91)], SKIN, 0); line(d, [(61, 85), (68, 91.6), (75, 85)], 1.2, DRESS_DARK)
        for a in ([(57, 96), (66, 100)], [(79, 96), (70, 100)], [(58, 102), (66, 101.6)], [(78, 102), (70, 101.6)]): line(d, a, 1.2, DRESS_DARK)
        for s in (-1, 1): poly(d, [(68, 101), (68 + 6 * s, 98), (68 + 6 * s, 104)], DRESS_LIGHT, 1.1)
        return
    if LOOK == "BOWS":                                                 # a blush ao dai with woven roses, three white bows
        for s in (-1, 1):
            poly(d, [(68 + 2 * s, 106), (68 + 15 * s, 106), (68 + 18 * s, 123.5), (68 + 3 * s, 123.5)], (238, 200, 194, 255), 1.6)
        poly(d, [(56, 87), (62, 85), (74, 85), (80, 87), (82, 102), (54, 102)], DRESS_LIGHT, 1.8)
        poly(d, [(54, 102), (82, 102), (88, 121), (48, 121)], DRESS, 1.8)
        line(d, [(55, 102), (81, 102)], 2.4, DRESS)
        poly(d, [(62, 82), (74, 82), (75, 87), (61, 87)], DRESS_LIGHT, 1.4)
        woven(d, ((75, 93, 2.6), (68, 101, 2.4), (57, 108, 2.6), (72, 111, 2.8), (81, 105, 2.2), (62, 117, 2.6), (81, 116, 2.4)), (238, 190, 192, 255))
        for x, y in ((64, 88.5), (60.4, 93), (57.4, 98)): ribbon(d, x, y, .82)
        return
    if LOOK == "WHARF":                                                # a black top, soft light trousers, canvas shoes
        for s in (-1, 1):
            x = 68 + 9 * s
            ell(d, x, 126.4, 8.4, 5.4, fill=(44, 38, 52, 255), outline=LINE, width=1.6)
            d.chord([(x - 7) * S, 125 * S, (x + 7) * S, 131.4 * S], 0, 180, fill=(255, 253, 250, 255)); ell(d, x, 128, 4, 2.6, fill=(255, 253, 250, 255))
            for q in (123.6, 125.4): line(d, [(x - 2.4, q), (x + 2.4, q)], 1, (255, 253, 250, 255))
        for s in (-1, 1):
            poly(d, [(68, 101), (68 + 14 * s, 101), (68 + 18 * s, 122), (68 + 2.4 * s, 122), (68, 110)], DRESS, 1.8)
            line(d, [(68 + 9 * s, 107), (68 + 11 * s, 119)], 1.1, DRESS_DARK)
        poly(d, [(54, 88), (60, 85), (76, 85), (82, 88), (82, 105), (54, 105)], DRESS_LIGHT, 1.8)
        poly(d, [(60, 84), (76, 84), (75, 89), (61, 89)], SKIN, 0); line(d, [(60.6, 85), (61.4, 89.2), (74.6, 89.2), (75.4, 85)], 1.2, (104, 96, 122, 255))
        curve(d, [(57, 95), (59, 98), (58, 101), (59, 103)], 1.6, .8, (96, 88, 112, 255)); curve(d, [(79, 95), (77, 98), (78, 101), (77, 103)], 1.6, .8, (96, 88, 112, 255))
        return
    if LOOK == "TEADRESS":                                             # pink with white flowers, ruffles at the shoulders
        poly(d, [(57, 102), (79, 102), (90, 121), (46, 121)], DRESS, 1.8)
        poly(d, [(54, 88), (61, 86), (75, 86), (82, 88), (80, 103), (56, 103)], DRESS_LIGHT, 1.8)
        poly(d, [(61, 84), (75, 84), (74, 90), (62, 90)], SKIN, 0); line(d, [(61, 85), (62, 90.4), (74, 90.4), (75, 85)], 1.5, (255, 250, 246, 255))
        for s in (-1, 1):
            for y in (86, 90, 94): ell(d, 68 + (13 + (y - 86) * .3) * s, y, 3.4, 3, fill=DRESS_LIGHT, outline=(255, 250, 246, 255), width=1.2)
        line(d, [(56.4, 102.6), (79.6, 102.6)], 2, DRESS_DARK)
        for x, y in ((63, 96), (73, 97), (68, 100), (55, 113), (64, 110), (73, 114), (81, 111), (60, 118), (69, 119), (83, 118)):
            petals(d, x, y, 1.9, (255, 250, 246, 255), (250, 214, 130, 255), (236, 196, 200, 255))
        return
    if LOOK == "CHURCH":                                               # a white skirt, a short black jacket with silver buttons
        poly(d, [(57, 102), (79, 102), (89, 120), (47, 120)], DRESS, 1.8)
        for x in (54, 61, 68, 75, 82): line(d, [(68 + (x - 68) * .8, 106), (x, 118)], 1.2, (212, 206, 220, 255))
        poly(d, [(54, 88), (61, 85), (75, 85), (82, 88), (82, 105), (54, 105)], DRESS_LIGHT, 1.8)
        line(d, [(68, 88), (68, 104)], 1.1, DRESS_DARK)
        for s in (-1, 1): line(d, [(68 + 5 * s, 94), (68 + 11 * s, 94)], 1.4, DRESS_DARK); ell(d, 68 + 8 * s, 95.6, 1.2, 1.2, fill=(226, 226, 238, 255))
        for y in (90, 95.6, 101): ell(d, 68, y, 1.3, 1.3, fill=(226, 226, 238, 255))
        return
    if LOOK == "FURSCARF":                                             # a black leather coat, the fur over one shoulder
        poly(d, [(54, 88), (61, 85), (75, 85), (82, 88), (87, 119), (49, 119)], DRESS_LIGHT, 1.8)
        line(d, [(68, 90), (68, 118)], 1.2, DRESS_DARK); line(d, [(53.6, 104), (83, 104)], 2.6, DRESS_DARK)
        curve(d, [(56, 92), (57, 97), (56, 100), (57, 102)], 1.8, .8, (170, 162, 186, 255)); curve(d, [(55, 108), (54, 112), (54, 115), (53, 117)], 1.8, .8, (170, 162, 186, 255))
        fur(d, [(58, 87), (66, 92), (76, 90), (80, 88)], 9); fur(d, [(79, 89), (81, 96), (78, 104), (80, 111)], 11)
        return
    if LOOK == "GREY":                                                 # a grey halter top, soft trousers
        for s in (-1, 1):
            poly(d, [(68, 104), (68 + 14 * s, 103), (68 + 18 * s, 123), (68 + 2.4 * s, 123), (68, 111)], DRESS, 1.8)
        poly(d, [(52, 90), (57, 86), (79, 86), (84, 90), (82, 95), (54, 95)], SKIN, 1.6)
        for s in (-1, 1): line(d, [(68 + 9 * s, 93), (68 + 5 * s, 84)], 3.2, DRESS_LIGHT)
        poly(d, [(56, 91.4), (80, 91.4), (82, 107), (54, 107)], DRESS_LIGHT, 1.8)
        for y in (96, 100, 104): line(d, [(57, y), (63, y + .8)], 1, DRESS_DARK); line(d, [(79, y), (73, y + .8)], 1, DRESS_DARK)
        for s in (-1, 1): line(d, [(68, 106), (68 + 3 * s, 112)], 1.2, (250, 250, 252, 255))
        return
    if LOOK == "COCOA":                                                # a brown halter dress, white lace along it
        lace = (255, 251, 246, 255)
        poly(d, [(57, 98), (79, 98), (89, 119), (47, 119)], DRESS, 1.8)
        for i in range(10): ell(d, 49 + i * 4.24, 119.4, 2.5, 2.7, fill=lace, outline=(196, 180, 180, 255), width=.8)
        poly(d, [(52, 90), (57, 86), (79, 86), (84, 90), (82, 95), (54, 95)], SKIN, 1.6)
        for s in (-1, 1): line(d, [(68 + 8 * s, 92), (68 + 5 * s, 84)], 2, DRESS_DARK)
        poly(d, [(56, 91), (80, 91), (80, 102), (56, 102)], DRESS_LIGHT, 1.8); line(d, [(57, 91.6), (79, 91.6)], 2, lace); line(d, [(57, 102), (79, 102)], 1.2, DRESS_DARK)
        for x in (56, 64, 72, 80): line(d, [(68 + (x - 68) * .8, 104), (x, 115)], 1.2, DRESS_DARK)
        return
    if LOOK == "NEWSBOY":                                              # a brown jacket with a wide grey fur collar
        poly(d, [(56, 104), (80, 104), (82, 118), (54, 118)], DRESS, 1.8)
        poly(d, [(53, 88), (61, 85), (75, 85), (83, 88), (85, 110), (51, 110)], DRESS_LIGHT, 1.8)
        line(d, [(68, 98), (68, 109.4)], 1.3, (206, 186, 140, 255)); curve(d, [(55, 98), (56, 102), (55, 105), (55, 108)], 1.8, .8, (152, 128, 106, 255))
        for s in (-1, 1): fur(d, [(68 + 13 * s, 86), (68 + 12 * s, 91), (68 + 6 * s, 96), (68 + 2 * s, 101)], 8, (150, 140, 138, 255), (92, 82, 84, 255))
        return
    if LOOK == "EARMUFFS":                                             # a long dark dress, the big fur scarf
        poly(d, [(56, 98), (80, 98), (84, 122), (52, 122)], DRESS, 1.8)
        poly(d, [(52, 90), (57, 86), (79, 86), (84, 90), (82, 95), (54, 95)], SKIN, 1.6)
        poly(d, [(56, 91), (80, 91), (80, 104), (56, 104)], DRESS_LIGHT, 1.6); line(d, [(57, 103), (79, 103)], 1.2, DRESS_DARK)
        fur(d, [(54, 87), (62, 93), (74, 93), (82, 87)], 9.5); fur(d, [(78, 90), (81, 98), (78, 107), (80, 115)], 10)
        return
    if LOOK in ("STRIPES", "UMBRELLA"):                                # an open shirt with blue stripes
        if LOOK == "STRIPES":
            poly(d, [(57, 102), (79, 102), (86, 118), (50, 118)], DRESS, 1.8)
            for x in (59, 68, 77):
                line(d, [(68 + (x - 68) * .8, 106), (x, 117)], 1.2, (84, 98, 142, 255))
        else:
            for s in (-1, 1):
                poly(d, [(68, 103), (68 + 13 * s, 102), (68 + 15 * s, 116), (68 + 2 * s, 116), (68, 111)], DRESS, 1.8)
        poly(d, [(58, 88), (62, 85), (74, 85), (78, 88), (78, 105), (58, 105)], (254, 246, 218, 255) if LOOK == "STRIPES" else (36, 32, 44, 255), 1.5)
        poly(d, [(63, 84), (73, 84), (71, 89), (65, 89)], SKIN, 0)
        if LOOK == "STRIPES":
            for y in (94, 99, 104):                                    # ruffles
                for x in (61, 65.6, 70.4, 75): arc(d, x, y - 1.6, 2.5, 2.4, 0, 180, 1.2, (216, 196, 150, 255))
        else:                                                          # a cord with a silver pendant
            line(d, [(63, 87), (68, 95), (73, 87)], 1.1, (150, 140, 160, 255)); ell(d, 68, 97, 1.7, 2, fill=(226, 228, 238, 255))
        for s in (-1, 1):
            poly(d, [(68 + 6 * s, 84), (68 + 13 * s, 87), (68 + 18 * s, 112), (68 + 8.4 * s, 112)], DRESS_LIGHT, 1.8)
            for x in (9.4, 12, 14.6):
                line(d, [(68 + (x - 1) * s, 90), (68 + x * s, 110.6)], 1.1, DRESS_DARK)
        return
    if LOOK == "SHORTHAIR":                                            # a black top with thin straps, jeans
        for s in (-1, 1):
            poly(d, [(68, 104), (68 + 14 * s, 103), (68 + 17 * s, 123), (68 + 2.4 * s, 123), (68, 111)], DRESS, 1.8)
            line(d, [(68 + 8 * s, 112), (68 + 10 * s, 121)], 1.6, (136, 162, 206, 255))
        poly(d, [(52, 90), (57, 86), (79, 86), (84, 90), (82, 95), (54, 95)], SKIN, 1.6)
        for s in (-1, 1): line(d, [(68 + 10 * s, 93), (68 + 9 * s, 85.6)], 2, DRESS_LIGHT)
        poly(d, [(56, 91.4), (80, 91.4), (82, 107), (54, 107)], DRESS_LIGHT, 1.8); line(d, [(57, 94), (79, 94)], 1, DRESS_DARK)
        return
    if LOOK in ("STRAW", "SILK"):                                      # a long olive skirt, the silk scarf
        poly(d, [(56, 102), (80, 102), (83, 122), (53, 122)], DRESS, 1.8); line(d, [(76, 106), (78, 120)], 1.2, (62, 66, 50, 255))
        poly(d, [(52, 90), (57, 86), (79, 86), (84, 90), (82, 95), (54, 95)], SKIN, 1.6)
        poly(d, [(56, 90.6), (80, 90.6), (81, 105), (55, 105)], (106, 58, 54, 255), 1.8)
        silk, edge = (253, 246, 246, 255), (190, 116, 108, 255)
        if LOOK == "STRAW":                                            # knotted, one long end
            for s in (-1, 1):
                poly(d, [(68 + 11 * s, 84), (68 + 14 * s, 88), (68 + 2 * s, 95), (68, 91)], edge, 1.4); line(d, [(68 + 11 * s, 86.4), (68 + 3 * s, 92)], 1.6, silk)
            poly(d, [(66, 94), (71, 94), (77, 113), (70, 118), (65, 111)], silk, 1.4)
            line(d, [(70.4, 96), (75.6, 112.6), (70, 116.6), (66, 110.6)], 1.8, edge); silk_flower(d, 69.6, 106, 3); ell(d, 68, 93.6, 3, 2.6, fill=edge, outline=LINE, width=1.2)
        else:                                                          # round both shoulders
            for s in (-1, 1):
                poly(d, [(68 + 5 * s, 83), (68 + 14 * s, 85), (68 + 24 * s, 98), (68 + 21 * s, 110), (68 + 11 * s, 108), (68 + 4 * s, 95)], silk, 1.8)
                line(d, [(68 + 23 * s, 99), (68 + 20.4 * s, 108.4), (68 + 11.6 * s, 106.4), (68 + 5.4 * s, 95)], 2.4, edge)
                silk_flower(d, 68 + 13 * s, 93, 4); silk_flower(d, 68 + 17.4 * s, 102, 3)
        return
    if LOOK in ("MARKET", "SCARF", "KHANRAN", "CREAM"):                # trousers
        for s in (-1, 1):
            poly(d, [(68, 104), (68 + 14 * s, 103), (68 + 17 * s, 123), (68 + 2.4 * s, 123), (68, 111)], DRESS, 1.8)
            if LOOK == "MARKET": line(d, [(68 + 13 * s, 106), (68 + 15 * s, 121)], 2.4, (255, 253, 252, 255))
            elif LOOK == "CREAM": line(d, [(68 + 8 * s, 112), (68 + 10 * s, 121)], 1.6, (136, 162, 206, 255))
    if LOOK in ("PALO", "RAINBOW"):                                    # loose shorts
        for s in (-1, 1):
            poly(d, [(68, 104), (68 + 14 * s, 103), (68 + 17 * s, 116), (68 + 2 * s, 116), (68, 111)], (250, 248, 250, 255) if LOOK == "RAINBOW" else DRESS, 1.8)
            if LOOK == "RAINBOW":
                for i in range(3):
                    for j in range(2):
                        if (i + j) % 2 == 0: d.rectangle([(68 + s * 8 + (i - 1.5) * 4) * S, (108.4 + j * 3.4) * S, (68 + s * 8 + (i - .5) * 4) * S, (111.8 + j * 3.4) * S], fill=(52, 46, 62, 255))
    if LOOK in ("MARKET", "PALO", "SCARF"):                            # big white sweatshirts
        poly(d, [(53, 88), (61, 85), (75, 85), (83, 88), (85, 109), (51, 109)], DRESS_LIGHT, 1.8)
        line(d, [(62, 86), (68, 88.4), (74, 86)], 1.4, (206, 200, 216, 255)); line(d, [(53, 106), (83, 106)], 1.1, (206, 200, 216, 255))
        if LOOK == "PALO":
            for i, x in enumerate((59, 65, 71, 77)):
                line(d, [(x, 92.4 - (1 if i in (1, 2) else 0)), (x, 95.4 - (1 if i in (1, 2) else 0))], 2.6, DRESS_DARK); line(d, [(x, 101.4), (x, 104.2)], 2.6, DRESS_DARK)
            d.rectangle([62.6 * S, 96 * S, 73.4 * S, 99.8 * S], fill=DRESS_DARK); line(d, [(66, 98), (70, 98)], 1.2, (255, 250, 250, 255))
        elif LOOK == "MARKET":
            line(d, [(60, 92), (76, 92)], 1.5, (60, 54, 70, 255)); ell(d, 68, 98.6, 4.2, 3.8, fill=(196, 190, 204, 255), outline=(60, 54, 70, 255), width=.9)
        else:                                                          # a red shawl, its fringe on one side
            poly(d, [(50, 86), (60, 83), (76, 83), (86, 86), (87, 97), (72, 103), (62, 101), (49, 96)], DRESS_DARK, 1.7)
            for a, b in (((56, 88), (74, 99)), ((62, 86), (82, 95)), ((52, 93), (62, 99))):
                line(d, [a, b], 1.1, (246, 96, 106, 255))
            poly(d, [(51, 94), (61, 97), (59, 110), (50, 108)], DRESS_DARK, 1.4)
            for x in (51, 53.4, 55.8, 58.2):
                line(d, [(x, 109), (x - .6, 114)], 1.2, DRESS_DARK)
        return
    if LOOK == "VARSITY":                                              # an open black jacket, a sequin skirt
        poly(d, [(57, 102), (79, 102), (84, 116), (52, 116)], DRESS, 1.8)
        for i in range(12):
            ell(d, 56 + (i * 7) % 25, 106 + (i * 5) % 9, .9, .9, fill=(190, 182, 210, 255))
        poly(d, [(60, 86), (76, 86), (77, 104), (59, 104)], (30, 26, 38, 255), 1.4); poly(d, [(62, 84), (74, 84), (73, 90), (63, 90)], SKIN, 0)
        for s in (-1, 1):
            poly(d, [(68 + 6 * s, 84), (68 + 13 * s, 87), (68 + 16 * s, 107), (68 + 7 * s, 107)], DRESS_LIGHT, 1.8)
            line(d, [(68 + 6.6 * s, 85), (68 + 8.4 * s, 91)], 1.6, (250, 248, 250, 255)); line(d, [(68 + 8 * s, 105), (68 + 15 * s, 105)], 1.3, (250, 248, 250, 255))
        for a in ([(76.6, 92.6), (76.6, 96), (79, 96), (79, 92.6)], [(56, 96), (59, 93.4), (59.6, 97)]):
            line(d, a, 1.3, (250, 248, 250, 255))
        for i in range(5):
            ell(d, 68, 88 + i * 2.2, .9, .9, fill=(240, 200, 96, 255) if i % 2 == 0 else (220, 50, 60, 255))
        return
    if LOOK == "KITTY":                                                # a black dress, a soft beige cardigan
        poly(d, [(57, 100), (79, 100), (86, 121), (50, 121)], DRESS, 1.8)
        poly(d, [(60, 87), (76, 87), (78, 104), (58, 104)], DRESS, 1.4); poly(d, [(63, 84), (73, 84), (71, 90), (65, 90)], SKIN, 0)
        for s in (-1, 1):
            poly(d, [(68 + 6 * s, 84), (68 + 13 * s, 87), (68 + 18 * s, 113), (68 + 9 * s, 113)], DRESS_LIGHT, 1.8)
            for x in (9.4, 12.6):
                line(d, [(68 + x * s, 91), (68 + (x + 2.4) * s, 111)], 1, DRESS_DARK)
        return
    if LOOK == "KHANRAN":                                              # a green shirt, a red belt, a checked scarf
        poly(d, [(54, 88), (61, 85), (75, 85), (82, 88), (83, 109), (53, 109)], DRESS_LIGHT, 1.8)
        line(d, [(68, 88), (68, 108)], 1.1, DRESS_DARK)
        for s in (-1, 1):
            d.rounded_rectangle([(68 + 8 * s - 3.6) * S, 93 * S, (68 + 8 * s + 3.6) * S, 98.6 * S], radius=S, outline=DRESS_DARK, width=int(1 * S))
        d.rectangle([54 * S, 101.6 * S, 82 * S, 104.8 * S], fill=(178, 44, 50, 255), outline=LINE, width=int(.9 * S)); ell(d, 68, 103.2, 2, 1.7, fill=(246, 208, 100, 255))
        checks(d, 57, 85, 22, 6.6, 3.2); checks(d, 58, 91, 7.4, 19, 3.2); checks(d, 70, 91, 7.4, 13, 3.2)
        return
    if LOOK == "CREAM":                                                # a cream top with straps
        poly(d, [(52, 90), (57, 86), (79, 86), (84, 90), (82, 95), (54, 95)], SKIN, 1.6)
        for s in (-1, 1):
            line(d, [(68 + 10 * s, 93), (68 + 9 * s, 85.6)], 2.4, DRESS_LIGHT)
        poly(d, [(56, 91.4), (80, 91.4), (82, 107), (54, 107)], DRESS_LIGHT, 1.8)
        line(d, [(57, 94), (79, 94)], 1, DRESS_DARK); line(d, [(58, 101), (63, 103)], 1, DRESS_DARK); line(d, [(78, 101), (73, 103)], 1, DRESS_DARK)
        return
    if LOOK in ("RAINBOW", "PLAID", "COCO"):                           # white tops with short sleeves
        if LOOK == "PLAID":                                            # the school one: a long tartan skirt and tie
            poly(d, [(56, 102), (80, 102), (87, 121), (49, 121)], DRESS, 1.8)
            for x in (54, 61, 68, 75, 82):
                line(d, [(68 + (x - 68) * .8, 105), (x, 120)], 1.2, (56, 34, 52, 255))
            for y in (109, 115):
                line(d, [(68 - (y - 96) * .8, y), (68 + (y - 96) * .8, y)], 1.1, (250, 226, 220, 255))
        if LOOK == "COCO":
            poly(d, [(56, 104), (80, 104), (87, 118), (49, 118)], DRESS, 1.8)
            for x in (54, 61, 68, 75, 82):
                line(d, [(68 + (x - 68) * .8, 107), (x, 117)], 2, (255, 226, 218, 255))
            line(d, [(52, 113), (84, 113)], 2, (255, 226, 218, 255))
        for s in (-1, 1):
            ell(d, 68 + 15 * s, 91, 7, 6.2, fill=DRESS_LIGHT, outline=LINE, width=1.8)
            if LOOK == "PLAID": tartan(d, 68 + 17 * s - 4.4, 93, 68 + 17 * s + 4.4, 97)
        poly(d, [(54, 88), (61, 85), (75, 85), (82, 88), (82, 108), (54, 108)] if LOOK != "PLAID" else [(54, 88), (61, 85), (75, 85), (82, 88), (80, 104), (56, 104)], DRESS_LIGHT, 1.8)
        if LOOK == "RAINBOW":
            line(d, [(62, 86), (68, 88.4), (74, 86)], 1.4, DRESS_DARK)
            for i, c in enumerate(((236, 72, 120, 255), (250, 146, 60, 255), (252, 214, 80, 255), (92, 88, 180, 255))):
                line(d, [(55.4, 92 + i * 2), (68, 95.4 + i * 2), (80.6, 92 + i * 2)], 2.1, c)
        elif LOOK == "COCO":
            line(d, [(62, 86), (68, 88.4), (74, 86)], 1.4, DRESS_DARK)
            ell(d, 72, 97.4, 4.6, 5, fill=(116, 178, 78, 255), outline=(66, 116, 50, 255), width=.8)
            petals(d, 64, 94.6, 3.2, (240, 70, 110, 255), (255, 220, 90, 255), (150, 30, 70, 255))
            ell(d, 64, 100.6, 3.4, 2.6, fill=(255, 250, 238, 255), outline=(150, 110, 80, 255), width=1.1); line(d, [(62, 105), (74, 105)], 1.3, (66, 140, 74, 255))
        else:
            for s in (-1, 1):
                poly(d, [(68, 90.6), (68 + 3 * s, 83.6), (68 + 10 * s, 86), (68 + 6 * s, 91.6)], DRESS_LIGHT, 1.2)
            tartan(d, 65.6, 91, 70.4, 102)
        return
    if LOOK == "JEWEL":                                                # a big black sweatshirt, a pleated skirt
        poly(d, [(56, 104), (80, 104), (87, 119), (49, 119)], DRESS, 1.8)
        for a, b in (((60, 108), (55, 118)), ((64, 108), (61.6, 118)), ((68, 108), (68, 118)), ((72, 108), (74.4, 118)), ((76, 108), (81, 118))):
            line(d, [a, b], 1.1, DRESS_DARK)
        poly(d, [(53, 88), (61, 85), (75, 85), (83, 88), (84, 108), (52, 108)], DRESS_LIGHT, 1.8)
        line(d, [(62, 86), (68, 88.4), (74, 86)], 1.3, DRESS_DARK); line(d, [(54, 105), (82, 105)], 1.1, DRESS_DARK)
        line(d, [(74, 92.4), (78.6, 92.4)], 1.4, (250, 248, 250, 255))
        camera(d, 68, 98.6, .72)
        return
    if LOOK == "SHAWL":                                                # a black dress, a cream shawl across it
        poly(d, [(56, 101), (80, 101), (86, 119), (50, 119)], DRESS, 1.8)
        line(d, [(72, 104), (76, 118)], 1.2, DRESS_DARK)
        poly(d, [(52, 90), (57, 86), (79, 86), (84, 90), (82, 96), (54, 96)], SKIN, 1.6)
        poly(d, [(55, 94), (81, 91), (80, 103), (56, 103)], DRESS, 1.6)
        poly(d, [(49, 97), (57, 97), (55, 118), (45, 118)], DRESS_LIGHT, 1.5)
        line(d, [(52, 101), (49.4, 116)], 1, DRESS_DARK)
        poly(d, [(48, 93), (62, 92), (79, 84.6), (84, 88.4), (64, 98.4), (49, 99)], DRESS_LIGHT, 1.6)
        line(d, [(52, 95.6), (63, 95), (80, 87)], 1, DRESS_DARK)
        ell(d, 50, 96, 3.4, 3.2, fill=DRESS_LIGHT, outline=LINE, width=1.3)
        return
    if LOOK == "PIANO":                                                # a striped blouse, tied at the waist
        for s in (-1, 1):
            ell(d, 68 + 15 * s, 91, 7, 6, fill=DRESS_LIGHT, outline=LINE, width=1.8)
        poly(d, [(54, 88), (61, 85), (75, 85), (82, 88), (79, 101), (84, 108), (52, 108), (57, 101)], DRESS_LIGHT, 1.8)
        for x in (57.4, 60.4, 63.4, 66.4, 69.6, 72.6, 75.6, 78.6):
            line(d, [(x, 89), (68 + (x - 68) * .86, 101), (68 + (x - 68) * 1.2, 107)], .8, DRESS_DARK)
        for s in (-1, 1):
            poly(d, [(68, 91), (68 + 3 * s, 83.6), (68 + 10 * s, 86), (68 + 6 * s, 91.4)], DRESS_LIGHT, 1.2)
            ell(d, 68 + 2.6 * s, 101.4, 2.4, 1.6, fill=DRESS_LIGHT, outline=DRESS_DARK, width=.8)
        ell(d, 68, 93.4, 1.3, 1.3, fill=(24, 20, 30, 255)); ell(d, 68, 97, 1.3, 1.3, fill=(24, 20, 30, 255))
        return
    if LOOK == "BLONDE":                                               # a big white sweatshirt with pink letters
        poly(d, [(53, 88), (61, 85), (75, 85), (83, 88), (85, 111), (51, 111)], DRESS_LIGHT, 1.8)
        line(d, [(62, 86), (68, 88.4), (74, 86)], 1.4, (206, 200, 216, 255))
        for i, x in enumerate((57.4, 62.6, 67.8, 73, 78.2)):
            line(d, [(x, 93), (x, 98.6)], 3, DRESS_DARK); line(d, [(x - 1.5, 95.8), (x + 1.5, 95.8)], .8, DRESS_LIGHT)
        line(d, [(53, 107.4), (83, 107.4)], 1.2, (206, 200, 216, 255))
        return
    if LOOK == "LEOPARD":                                              # an open leopard shirt over black
        poly(d, [(58, 87), (78, 87), (78, 105), (58, 105)], (44, 38, 52, 255), 1.4); poly(d, [(64, 84), (72, 84), (68, 90)], SKIN, 0)
        for s in (-1, 1):
            poly(d, [(68 + 5 * s, 84), (68 + 13 * s, 87), (68 + 17 * s, 112), (68 + 5 * s, 112), (68 + 4 * s, 96)], DRESS_LIGHT, 1.7)
            for x, y in ((8, 89), (11.6, 93), (7, 96.4), (12.6, 100), (8, 103.4), (13.6, 107), (8.4, 109)):
                ell(d, 68 + x * s, y, 1.8, 1.5, fill=DRESS_DARK); ell(d, 68 + x * s, y, .7, .6, fill=(190, 128, 100, 255))
        return
    if LOOK == "BUTTERFLY":                                            # a white top with lace and a bow
        poly(d, [(52, 90), (57, 86), (79, 86), (84, 90), (82, 95), (54, 95)], SKIN, 1.6)
        for s in (-1, 1):
            line(d, [(68 + 11 * s, 93), (68 + 10 * s, 86)], 1.8, DRESS_LIGHT)
        poly(d, [(55, 93), (81, 93), (82, 105), (54, 105)], DRESS_LIGHT, 1.8)
        for x in range(56, 82, 4):
            ell(d, x, 93.4, 1.9, 1.5, fill=DRESS_LIGHT, outline=DRESS_DARK, width=.7); ell(d, x, 105, 1.9, 1.5, fill=DRESS_LIGHT, outline=DRESS_DARK, width=.7)
        for y in (97, 100, 103):
            line(d, [(65.6, y - 1.2), (70.4, y + 1.2)], .9, DRESS_DARK); line(d, [(70.4, y - 1.2), (65.6, y + 1.2)], .9, DRESS_DARK)
        for s in (-1, 1):
            ell(d, 68 + 2.8 * s, 95.6, 2.6, 1.7, fill=DRESS_LIGHT, outline=DRESS_DARK, width=.9)
        butterfly(d, 68, 89.4)
        return
    if LOOK == "SWAN":                                                 # white, with big puffed sleeves
        poly(d, [(56, 101), (80, 101), (88, 122), (48, 122)], DRESS, 1.8)
        for a, b in (((60, 106), (56, 119)), ((68, 106), (68, 120)), ((76, 106), (80, 119))):
            line(d, [a, b], 1.3, DRESS_DARK)
        poly(d, [(52, 90), (57, 86), (79, 86), (84, 90), (82, 95), (54, 95)], SKIN, 1.6)
        poly(d, [(55, 93), (81, 93), (80, 103), (56, 103)], DRESS_LIGHT, 1.8)
        for y in (96, 98.6, 101.2):
            line(d, [(58, y), (78, y)], .9, DRESS_DARK)
        for s in (-1, 1):
            for x, y, r in ((17, 91, 7.6), (24, 97, 6.6)):
                ell(d, 68 + x * s, y, r, r * .9, fill=DRESS_LIGHT, outline=LINE, width=1.6)
            line(d, [(68 + 18.6 * s, 97.4), (68 + 23 * s, 90.6)], 1.5, DRESS_DARK)
        for x in (59, 62, 65, 68, 71, 74, 77):
            ell(d, x, 89.4 - abs(x - 68) * .34, 1.4, 1.4, fill=JEWEL, outline=(176, 168, 190, 255), width=.5)
        return
    if LOOK == "DEER":                                                 # a fluffy white jacket, a red skirt
        poly(d, [(55, 102), (81, 102), (87, 120), (49, 120)], DRESS, 1.8)
        line(d, [(67, 104), (66, 111)], 1, (255, 240, 240, 255)); line(d, [(69, 104), (70.4, 110)], 1, (255, 240, 240, 255))
        poly(d, [(60, 85), (76, 85), (77, 104), (59, 104)], (250, 246, 246, 255), 1.4)
        for s in (-1, 1):
            poly(d, [(68 + 5 * s, 84), (68 + 13 * s, 87), (68 + 16 * s, 108), (68 + 7 * s, 108)], DRESS_LIGHT, 1.8)
            for x, y in ((9, 91), (12, 96), (9.6, 101), (13, 104.6)):
                arc(d, 68 + x * s, y, 1.8, 1.4, 0, 230, 1, DRESS_DARK)
        line(d, [(77.6, 90.4), (77.6, 96.4)], 1.5, (30, 26, 36, 255))
        for y in (91.8, 95):
            ell(d, 79, y, 1.6, 1.5, outline=(30, 26, 36, 255), width=1.2)
        return
    if LOOK == "ROBE":                                                 # a white bathrobe, tied, and slippers
        poly(d, [(54, 88), (61, 85), (75, 85), (82, 88), (80, 103), (86, 121), (50, 121), (56, 103)], DRESS, 1.8)
        poly(d, [(64, 84), (72, 84), (68, 93)], SKIN, 0)
        for a, b in (((62, 84.6), (71, 101)), ((74, 84.6), (66, 98))):
            line(d, [a, b], 5, DRESS_DARK); line(d, [a, b], 3.4, DRESS_LIGHT)
        line(d, [(69, 104), (71, 120)], 1.3, DRESS_DARK)
        poly(d, [(55.6, 101), (80.4, 101), (80.8, 105), (55.2, 105)], DRESS_LIGHT, 1.2)
        for s in (-1, 1):
            ell(d, 68 + 3 * s, 103, 3, 2, fill=DRESS_LIGHT, outline=LINE, width=1); line(d, [(68, 104), (68 + 2.6 * s, 113)], 2, DRESS_DARK)
        return
    if LOOK == "SPICY":                                                # a black cardigan with stripes, a white lace skirt
        poly(d, [(56, 102), (80, 102), (86, 117), (50, 117)], DRESS, 1.8)
        for x in range(53, 86, 5):
            ell(d, x, 117, 2.6, 2, fill=DRESS, outline=DRESS_DARK, width=.9); ell(d, 68 + (x - 68) * .84, 110, 1, 1, fill=DRESS_DARK)
        poly(d, [(60, 86), (76, 86), (77, 104), (59, 104)], (36, 32, 46, 255), 1.4); poly(d, [(62, 84), (74, 84), (73, 91), (63, 91)], SKIN, 0)
        for s in (-1, 1):
            poly(d, [(68 + 6 * s, 84), (68 + 13 * s, 87), (68 + 16 * s, 110), (68 + 8 * s, 110)], DRESS_LIGHT, 1.8)
            line(d, [(68 + 7 * s, 86), (68 + 9.4 * s, 108.6)], 1.1, (250, 248, 250, 255)); line(d, [(68 + 9 * s, 86.6), (68 + 11.4 * s, 108.6)], 1.1, (250, 248, 250, 255))
        line(d, [(68, 87), (68, 95)], 1.5, SILVER); line(d, [(65.6, 90), (70.4, 90)], 1.5, SILVER)
        return
    if LOOK in ("LEATHER", "REDHAIR"):                                 # a black top with silver hooks, a skirt with big buckles
        poly(d, [(55, 103), (81, 103), (86, 118), (50, 118)], DRESS, 1.8)
        line(d, [(57, 106), (62, 105)], 1.6, DRESS_DARK); line(d, [(80, 114), (83, 113.4)], 1.6, DRESS_DARK)
        for s in (-1, 1):
            ell(d, 68 + 14.6 * s, 90, 5.4, 4.6, fill=DRESS_LIGHT, outline=LINE, width=1.6)
        poly(d, [(55, 88), (62, 85), (74, 85), (81, 88), (81, 104), (55, 104)], DRESS_LIGHT, 1.8)
        poly(d, [(62, 81), (74, 81), (75, 87), (61, 87)], DRESS_LIGHT, 1.4)
        for y in range(84, 104, 3):
            ell(d, 68, y, .9, .9, fill=SILVER)
        line(d, [(73.4, 92), (73.4, 98.4)], 1.4, SILVER); line(d, [(71.4, 94.2), (75.4, 94.2)], 1.4, SILVER)
        buckle(d, 61, 108.6, .95); buckle(d, 73, 112.6, .95)
        return
    if LOOK == "OFFICE":                                               # a white shirt, wide black trousers
        for s in (-1, 1):
            poly(d, [(68, 103), (68 + 13 * s, 103), (68 + 19 * s, 123.4), (68 + 2 * s, 123.4), (68, 111)], DRESS, 1.8)
            line(d, [(68 + 8 * s, 108), (68 + 11 * s, 121)], 1.3, (92, 86, 116, 255))
        poly(d, [(54, 88), (61, 85), (75, 85), (82, 88), (81, 104), (55, 104)], DRESS_LIGHT, 1.8)
        poly(d, [(64.4, 84), (71.6, 84), (68, 92)], SKIN, 0)
        for s in (-1, 1):
            poly(d, [(68, 93), (68 + 4 * s, 83.6), (68 + 10 * s, 86), (68 + 6 * s, 92)], (255, 255, 255, 255), 1.2)
        line(d, [(68, 93), (68, 103)], 1.1, DRESS_DARK)
        for y in (95.6, 99.6):
            ell(d, 68, y, 1, 1, fill=DRESS_DARK)
        d.rectangle([72.4 * S, 94 * S, 77.6 * S, 99 * S], outline=DRESS_DARK, width=int(S))
        return
    if LOOK == "CALL":                                                 # at home: a black top, soft gray shorts
        for s in (-1, 1):
            poly(d, [(68, 103), (68 + 14 * s, 103), (68 + 17 * s, 117), (68 + 2 * s, 117), (68, 110)], DRESS, 1.8)
            line(d, [(68 + 6 * s, 107), (68 + 7 * s, 114)], 1.2, DRESS_DARK)
        poly(d, [(56, 87), (62, 85), (74, 85), (80, 87), (82, 104), (54, 104)], DRESS_LIGHT, 1.8)
        line(d, [(58, 100), (66, 101)], 1.2, (92, 86, 112, 255))
        line(d, [(55, 105), (81, 105)], 1.6, DRESS_DARK)
        return
    if LOOK == "QIPAO":                                                # mint silk, a pink collar and flowers
        poly(d, [(54, 88), (61, 85), (75, 85), (82, 88), (81, 101), (85, 122.6), (51, 122.6), (55, 101)], DRESS, 1.8)
        for s in (-1, 1):
            ell(d, 68 + 14.6 * s, 90, 5.4, 4.6, fill=DRESS_LIGHT, outline=LINE, width=1.6)
        for x, y in ((60, 98), (75, 101), (63, 109), (77, 113), (58, 117), (69, 118)):
            petals(d, x, y, 2.7, (228, 176, 214, 255), (250, 226, 240, 255), (186, 150, 190, 255))
        poly(d, [(61.6, 80.6), (74.4, 80.6), (75.4, 87), (60.6, 87)], DRESS_DARK, 1.4)
        curve(d, [(68, 87), (70, 93), (80, 96)], 2, 2, DRESS_DARK)
        for x, y in ((68.4, 88.6), (71.4, 92.4), (77, 95)):
            ell(d, x, y, 1.4, 1.4, fill=(255, 206, 230, 255), outline=(176, 100, 146, 255), width=.6)
        return
    if LOOK == "TRENCH":                                               # a long brown coat, tied
        poly(d, [(54, 88), (61, 85), (75, 85), (82, 88), (80, 103), (87, 122.6), (49, 122.6), (56, 103)], DRESS, 1.8)
        line(d, [(68, 95), (69, 121)], 1.4, DRESS_DARK)
        for s in (-1, 1):
            poly(d, [(68, 97), (68 + 4 * s, 84), (68 + 13 * s, 87), (68 + 9 * s, 95)], DRESS_LIGHT, 1.3)
            line(d, [(68 + 9 * s, 110), (68 + 13 * s, 111.6)], 1.5, DRESS_DARK)
        poly(d, [(64.6, 84), (71.4, 84), (68, 92)], SKIN, 0)
        poly(d, [(55, 101), (81, 101), (81.4, 105.6), (54.6, 105.6)], DRESS_DARK, 1)
        line(d, [(67, 104), (62, 115)], 3.4, DRESS_DARK); line(d, [(69, 104), (73, 113)], 3.4, DRESS_DARK); ell(d, 68, 103.4, 3, 2.6, fill=DRESS_LIGHT, outline=LINE, width=1)
        for x, y in ((63, 98.4), (74, 98.4), (74.6, 109)):
            ell(d, x, y, 1.3, 1.3, fill=(30, 22, 28, 255))
        return
    if LOOK == "RED":                                                  # a plain red dress
        poly(d, [(52, 90), (57, 86), (79, 86), (84, 90), (82, 95), (54, 95)], SKIN, 1.6)
        poly(d, [(54.6, 91.6), (81.4, 91.6), (80, 103), (86.6, 121), (49.4, 121), (56, 103)], DRESS, 1.8)
        line(d, [(56, 93.4), (80, 93.4)], 1.5, DRESS_LIGHT)
        for a, b in (((57, 102), (66, 100.6)), ((79, 105), (69, 104)), ((55, 110), (65, 108.4)), ((82, 114), (72, 113))):
            line(d, [a, b], 1.4, DRESS_DARK)
        return
    if LOOK in ("PARADE", "SHELL"):                                    # a tee and jeans
        for s in (-1, 1):
            poly(d, [(68, 104), (68 + 14 * s, 103), (68 + 17 * s, 123), (68 + 2.4 * s, 123), (68, 111)], DRESS, 1.8)
            line(d, [(68 + 8 * s, 110), (68 + 10 * s, 120)], 2, (142, 174, 216, 255))
            ell(d, 68 + 15.4 * s, 91.6, 7.6, 6.4, fill=DRESS_LIGHT, outline=LINE, width=1.8)
        poly(d, [(54, 88), (61, 85), (75, 85), (82, 88), (82, 106), (54, 106)], DRESS_LIGHT, 1.8)
        if LOOK == "PARADE":                                           # with a checked scarf
            poly(d, [(62.6, 84), (73.4, 84), (68, 91)], SKIN, 0)
            for s in (-1, 1):
                poly(d, [(68 + 5 * s, 84), (68 + 11 * s, 85), (68 + 11.6 * s, 109), (68 + 5.4 * s, 109)], (250, 250, 252, 255), 1.2)
                for r in range(8):
                    for c in range(2):
                        if (r + c) % 2:
                            x, y = 68 + (7 + 2.6 * c) * s, 87.4 + r * 2.8
                            d.rectangle([(x - 1.2) * S, (y - 1.3) * S, (x + 1.2) * S, (y + 1.3) * S], fill=(48, 46, 62, 255))
        else:                                                          # shells and a gold starfish
            line(d, [(58, 97.6), (78, 97.6)], 0.1, DRESS_DARK)
            for i, (x, y) in enumerate(((60.6, 87.6), (63.4, 90.6), (67, 92), (71, 91))):
                ell(d, x, y, 2, 1.8, fill=(255, 238, 214, 255), outline=(176, 138, 104, 255), width=.8)
            line(d, [(73, 89.4), (75.6, 86)], 1.4, (226, 178, 70, 255)); starfish(d, 73.4, 94, 4.6)
            for k, x in enumerate((59.6, 63.8, 68, 72.2, 76.4)):
                line(d, [(x - 1.4, 101.6), (x + 1.4, 101.6)], 2.6, (166, 104, 160, 255))
        return
    if LOOK == "BERET":                                                # a loose black top, white trousers
        for s in (-1, 1):
            poly(d, [(68, 108), (68 + 15 * s, 108), (68 + 17 * s, 123), (68 + 2.4 * s, 123), (68, 114)], DRESS, 1.8)
        poly(d, [(52, 90), (57, 86), (79, 86), (84, 90), (82, 95), (54, 95)], SKIN, 1.6)
        poly(d, [(55, 93), (81, 93), (87, 111), (49, 111)], DRESS_LIGHT, 1.8)
        poly(d, [(55, 92), (81, 92), (81.4, 97), (54.6, 97)], (30, 26, 42, 255), 1.3)
        for s in (-1, 1):
            line(d, [(68 + 10 * s, 92), (68 + 9 * s, 86)], 1.6, (30, 26, 42, 255))
            for x in (4, 10):
                line(d, [(68 + x * s, 99), (68 + x * 1.35 * s, 109)], 1.3, DRESS_DARK)
        line(d, [(68, 87), (68, 95)], 1.6, SILVER); line(d, [(65.4, 90), (70.6, 90)], 1.6, SILVER)
        return
    if LOOK == "DINO":                                                 # a cream tee with blue bears, brown shorts, white socks
        for s in (-1, 1):
            d.rectangle([(68 + 9 * s - 4) * S, 114 * S, (68 + 9 * s + 4) * S, 124 * S], fill=(255, 255, 255, 255), outline=LINE, width=int(1.2 * S))
            poly(d, [(68, 104), (68 + 14 * s, 103), (68 + 17 * s, 116), (68 + 2 * s, 116), (68, 110)], DRESS, 1.8)
            ell(d, 68 + 15.4 * s, 91.6, 7.6, 6.4, fill=DRESS_LIGHT, outline=LINE, width=1.8)
        poly(d, [(54, 88), (61, 85), (75, 85), (82, 88), (82, 106), (54, 106)], DRESS_LIGHT, 1.8)
        for x in (64.6, 72.6):
            for p in (-2, 2):
                ell(d, x + p, 93.4, 1.3, 1.3, fill=(54, 76, 176, 255))
            ell(d, x, 95.4, 2.9, 2.6, fill=(54, 76, 176, 255)); ell(d, x, 100, 2.6, 2.7, fill=(54, 76, 176, 255))
        line(d, [(57, 87), (80, 106)], 3.4, (88, 58, 46, 255)); line(d, [(57, 87), (80, 106)], 1.8, (216, 174, 138, 255))
        return
    if LOOK == "AODAI":                                                # high collar, long panel over white trousers
        poly(d, [(56, 87), (62, 85), (74, 85), (80, 87), (82, 102), (54, 102)], DRESS, 1.8)
        poly(d, [(62, 81), (74, 81), (75, 87), (61, 87)], DRESS_LIGHT, 1.4)
        poly(d, [(54, 102), (82, 102), (88, 121), (48, 121)], DRESS, 1.8)
        line(d, [(54, 103), (49, 119)], 1.6, DRESS_DARK); line(d, [(82, 103), (87, 119)], 1.6, DRESS_DARK)
        for x, y in ((60, 94), (75, 92), (68, 101), (57, 111), (71, 112), (81, 115), (64, 118)):
            for k in (-1, 0, 1):
                ell(d, x + 2 * k, y - abs(k) * 1.4, 1.5, 1.4, fill=(240, 140, 118, 255))
        return
    if LOOK == "HANFU":
        poly(d, [(54, 92), (82, 92), (92, 122), (44, 122)], DRESS_LIGHT, 1.8)
        for x, c in ((55, (250, 190, 200, 255)), (62, (196, 226, 226, 255)), (74, (196, 226, 226, 255)), (81, (250, 190, 200, 255))):
            poly(d, [(68 + (x - 68) * .8 - 1.6, 97), (68 + (x - 68) * .8 + 1.6, 97), (68 + (x - 68) * 1.45 + 2.4, 120.6), (68 + (x - 68) * 1.45 - 2.4, 120.6)], c, 0)
        line(d, [(55, 94), (81, 94)], 4.6, (232, 96, 118, 255)); line(d, [(56, 94), (80, 94)], 1.4, (255, 226, 190, 255))
        for x, y in ((53, 113), (68, 109), (84, 114), (69, 118)):
            petals(d, x, y, 3.4, (240, 104, 126, 255), (255, 220, 120, 255), (190, 60, 90, 255))
        for s in (-1, 1):                                              # the open robe
            poly(d, [(68 + 9 * s, 84), (68 + 17 * s, 86), (68 + 19 * s, 102), (68 + 31 * s, 121), (68 + 22 * s, 122), (68 + 13 * s, 100)], SAGE, 1.6)
            line(d, [(68 + 9 * s, 85), (68 + 13.4 * s, 100), (68 + 21 * s, 120)], 2, (250, 244, 226, 255))
        poly(d, [(61, 84), (75, 84), (79, 91), (57, 91)], SKIN, 0)
        return
    if LOOK == "BEAR":                                                 # a striped top with a teddy, and jeans
        jeans, seam = (62, 72, 104, 255), (38, 44, 70, 255)
        for s in (-1, 1):
            poly(d, [(68, 104), (68 + 14 * s, 103), (68 + 17 * s, 123), (68 + 2.4 * s, 123), (68, 111)], jeans, 1.8)
            line(d, [(68 + 9 * s, 108), (68 + 10.5 * s, 120)], 2.2, (94, 106, 142, 255))
        line(d, [(55, 105), (81, 105)], 3, seam); ell(d, 68, 105.4, 1.3, 1.3, fill=(236, 214, 150, 255))
        poly(d, [(53, 88), (61, 85), (75, 85), (83, 88), (83, 103), (53, 103)], DRESS, 1.8)
        for y in (91, 98):
            for k in (0, 2.4):
                line(d, [(54.6, y + k), (81.4, y + k)], 1.2, (250, 242, 240, 255))
        for s in (-1, 1):
            ell(d, 68 + 16 * s, 91, 7.4, 6.4, fill=DRESS, outline=LINE, width=1.8)
            line(d, [(68 + 11 * s, 91.6), (68 + 21 * s, 91.6)], 1.3, (250, 242, 240, 255))
        teddy(d, 75, 94.5, 4.6)
        return
    if LOOK == "SCHOOL":                                               # the white ao dai from school
        for s in (-1, 1):
            poly(d, [(68 + 2 * s, 106), (68 + 15 * s, 106), (68 + 18 * s, 123.5), (68 + 3 * s, 123.5)], DRESS_LIGHT, 1.6)
        poly(d, [(56, 87), (62, 85), (74, 85), (80, 87), (81, 102), (55, 102)], DRESS, 1.8)
        poly(d, [(55, 102), (81, 102), (87, 122), (49, 122)], DRESS, 1.8)
        poly(d, [(62, 81), (74, 81), (75, 87), (61, 87)], DRESS_LIGHT, 1.4)
        for a, b in (((55, 103), (50.4, 120)), ((81, 103), (85.6, 120)), ((63, 106), (61, 119)), ((73, 106), (75, 119)), ((58, 100), (63, 98.4)), ((78, 100), (73, 98.4))):
            line(d, [a, b], 1.3, DRESS_DARK)
        d.rectangle([58.6 * S, 90.6 * S, 65.4 * S, 95.4 * S], fill=(255, 255, 255, 255), outline=(48, 72, 160, 255), width=int(.7 * S))
        line(d, [(60, 92.2), (64, 92.2)], .8, (48, 72, 160, 255)); line(d, [(60, 94), (64, 94)], .8, (214, 48, 60, 255))
        return
    if LOOK == "PAJAMA":                                               # satin, with cakes and flags, and slippers
        for s in (-1, 1):
            poly(d, [(68, 103), (68 + 14 * s, 103), (68 + 18 * s, 117), (68 + 2.6 * s, 117), (68, 110)], DRESS, 1.8)
            line(d, [(68 + 3.4 * s, 115.4), (68 + 17 * s, 115.4)], 1.2, DRESS_DARK)
            ell(d, 68 + 9 * s, 127, 8.4, 5, fill=(255, 190, 212, 255), outline=LINE, width=1.8); ell(d, 68 + 9 * s, 125, 3.2, 2.4, fill=(255, 250, 252, 255))
            ell(d, 68 + 16 * s, 91.4, 8, 6.8, fill=DRESS, outline=LINE, width=1.8)
        poly(d, [(54, 88), (61, 85), (75, 85), (82, 88), (83, 107), (53, 107)], DRESS_LIGHT, 1.8)
        for i, (x, y) in enumerate(((58, 95), (62, 103), (76, 94), (79, 102), (57, 111), (78, 111), (52, 91), (84, 91))):
            c = ((240, 122, 172, 255), (110, 190, 214, 255), (246, 200, 90, 255))[i % 3]
            d.polygon([((x - 1.9) * S, (y + 1.6) * S), ((x + 1.9) * S, (y + 1.6) * S), (x * S, (y - 2.2) * S)], fill=c)
        for s in (-1, 1):
            poly(d, [(68, 95), (68 + 4 * s, 84), (68 + 9.4 * s, 86), (68 + 6 * s, 92)], (255, 250, 248, 255), 1.2)
        poly(d, [(64.4, 84), (71.6, 84), (68, 93)], SKIN, 0)
        line(d, [(68, 95), (68, 106)], 1, DRESS_DARK)
        for y in (98, 102.4):
            ell(d, 68, y, 1.2, 1.2, fill=(255, 255, 255, 255), outline=DRESS_DARK, width=.6)
        return
    if LOOK == "CHOIR":                                                # a crimson robe, a white and gold collar
        poly(d, [(54, 88), (61, 85), (75, 85), (82, 88), (91, 122.6), (45, 122.6)], DRESS, 1.8)
        for a, b in (((59, 106), (54, 121)), ((77, 106), (82, 121)), ((68, 108), (68, 121))):
            line(d, [a, b], 1.5, DRESS_DARK)
        poly(d, [(53, 87), (60, 84), (76, 84), (83, 87), (68, 107)], (255, 255, 255, 255), 1.4)
        for s in (-1, 1):
            line(d, [(68 + 12.4 * s, 87.6), (68, 103.4)], 2.8, (240, 176, 62, 255))
        line(d, [(68, 88.4), (68, 95.6)], 1.3, (188, 28, 58, 255)); line(d, [(65.8, 90.8), (70.2, 90.8)], 1.3, (188, 28, 58, 255))
        return
    if LOOK == "PURPLE":                                               # a ribbed black turtleneck and jeans
        for s in (-1, 1):
            poly(d, [(68, 104), (68 + 14 * s, 103), (68 + 17 * s, 123), (68 + 2.4 * s, 123), (68, 111)], DRESS, 1.8)
            line(d, [(68 + 8 * s, 109), (68 + 10 * s, 120)], 2, (126, 152, 202, 255))
        poly(d, [(54, 88), (61, 85), (75, 85), (82, 88), (82, 105), (54, 105)], DRESS_LIGHT, 1.8)
        for x in (58, 61.4, 64.8, 68, 71.2, 74.6, 78):
            line(d, [(x, 90), (x, 103.4)], .9, DRESS_DARK)
        poly(d, [(61, 80), (75, 80), (75.6, 87), (60.4, 87)], DRESS_LIGHT, 1.4)
        return
    if LOOK == "NIGHT":                                                # midnight satin with magenta edges
        for x in (59, 77):
            d.rectangle([(x - 4) * S, 116 * S, (x + 4) * S, 123 * S], fill=DRESS); d.rectangle([(x - 4) * S, 117.6 * S, (x + 4) * S, 119.8 * S], fill=DRESS_DARK)
        poly(d, [(55, 100), (81, 100), (89, 116.6), (47, 116.6)], DRESS, 1.8)
        poly(d, [(52, 90), (57, 86), (79, 86), (84, 90), (82, 95), (54, 95)], SKIN, 1.6)
        poly(d, [(54, 92), (61, 90.4), (68, 93.4), (75, 90.4), (82, 92), (81, 102), (55, 102)], DRESS, 1.8)
        line(d, [(54.6, 92.4), (61, 91), (68, 94), (75, 91), (81.4, 92.4)], 2.4, DRESS_DARK)
        for a, b in (((57, 101), (66, 99)), ((79, 104), (68, 106)), ((54, 109), (64, 107)), ((84, 112), (74, 113.4))):
            line(d, [a, b], 1.3, (98, 98, 152, 255))
        return
    if LOOK == "CRUISE":                                               # a white tee and dark jeans
        for s in (-1, 1):
            poly(d, [(68, 104), (68 + 14 * s, 103), (68 + 17 * s, 123), (68 + 2.4 * s, 123), (68, 111)], DRESS, 1.8)
            for y in (110, 115):
                line(d, [(68 + 6 * s, y), (68 + 11 * s, y - 1.6)], 1.3, (128, 140, 178, 255))
        for s in (-1, 1):
            ell(d, 68 + 16 * s, 91.4, 8, 6.8, fill=DRESS_LIGHT, outline=LINE, width=1.8)
        poly(d, [(54, 88), (61, 85), (75, 85), (82, 88), (83, 106), (53, 106)], DRESS_LIGHT, 1.8)
        line(d, [(56, 101), (60, 103)], 1.2, DRESS_DARK); line(d, [(80, 101), (76, 103)], 1.2, DRESS_DARK)
        anchor(d, 68, 97)
        return
    if LOOK == "NHATBINH":                                             # a pink robe, a pearl collar, a pleated skirt
        pleats = (246, 246, 252, 255)
        poly(d, [(55, 98), (81, 98), (90, 123), (46, 123)], pleats, 1.8)
        for i in range(-4, 5):
            line(d, [(68 + i * 2.6, 101), (68 + i * 4.8, 121.6)], 1.1, (198, 198, 216, 255))
        for s in (-1, 1):
            poly(d, [(68 + 5 * s, 85), (68 + 16 * s, 87), (68 + 18 * s, 102), (68 + 28 * s, 121), (68 + 11 * s, 121), (68 + 5 * s, 104)], DRESS, 1.8)
            line(d, [(68 + 15 * s, 103), (68 + 21 * s, 118)], 1.4, DRESS_DARK)
        poly(d, [(58, 84), (78, 84), (77, 106), (59, 106)], (250, 240, 206, 255), 1.4)
        poly(d, [(64, 83), (72, 83), (69, 95), (67, 95)], SKIN, 0)
        for s in (-1, 1):
            for k in range(6):
                ell(d, 68 + 7.6 * s, 87 + k * 3.4, 1, 1, fill=(255, 255, 255, 255), outline=(188, 168, 140, 255), width=.5)
            line(d, [(68 + 4.6 * s, 88), (68 + 3 * s, 95), (68 + 3.6 * s, 103)], 1.1, (222, 164, 110, 255))
        petals(d, 68, 97.4, 3.8, (255, 250, 240, 255), (226, 176, 90, 255), (190, 150, 110, 255), 8)
        return
    if LOOK in ("TET", "JADE"):                                        # more ao dai: high collar, long panel, trousers
        under = {"TET": (252, 184, 200, 255), "JADE": (226, 150, 176, 255)}[LOOK]
        for s in (-1, 1):
            poly(d, [(68 + 2 * s, 106), (68 + 15 * s, 106), (68 + 18 * s, 123.5), (68 + 3 * s, 123.5)], under, 1.6)
        long = 124 if LOOK == "JADE" else 121
        poly(d, [(56, 87), (62, 85), (74, 85), (80, 87), (82, 102), (54, 102)], DRESS, 1.8)
        poly(d, [(54, 102), (82, 102), (89, long), (47, long)], DRESS, 1.8)
        poly(d, [(62, 81), (74, 81), (75, 87), (61, 87)], DRESS_LIGHT, 1.4)
        line(d, [(54, 103), (49, long - 2)], 1.6, DRESS_DARK); line(d, [(82, 103), (87, long - 2)], 1.6, DRESS_DARK)
        for i, (x, y) in enumerate(((60, 93), (75, 91), (68, 100), (56, 109), (70, 111), (81, 109), (61, 118), (78, 118))):
            bloom(d, x, y, 4 if LOOK == "TET" else 3.6, i)
        return
    if LOOK == "GRAD":                                                 # the gown, open sleeves and a red sash
        poly(d, [(53, 88), (61, 85), (75, 85), (83, 88), (92, 122), (44, 122)], DRESS, 1.8)
        for a, b in (((58, 104), (52, 120)), ((78, 104), (84, 120)), ((68, 100), (68, 120))):
            line(d, [a, b], 1.6, DRESS_DARK)
        poly(d, [(62, 85), (74, 85), (68, 97)], (255, 255, 255, 255), 0); poly(d, [(66, 88), (70, 88), (71, 97), (68, 100), (65, 97)], (176, 34, 54, 255), 0)
        for s in (-1, 1):
            poly(d, [(68 + 6 * s, 85), (68 + 13 * s, 87), (68 + 11 * s, 113), (68 + 7 * s, 116), (68 + 3.4 * s, 113), (68 + 3 * s, 98)], (188, 32, 58, 255), 1.4)
            for y in (99, 103.4, 107.8):
                line(d, [(68 + 5.6 * s, y), (68 + 9 * s, y)], 1.5, (255, 212, 84, 255))
        return
    if LOOK == "COZY":                                                 # a black tee, soft grey shorts, trainers
        for s in (-1, 1):
            x = 68 + 9 * s
            d.rectangle([(x - 4.4) * S, 117 * S, (x + 4.4) * S, 123 * S], fill=(255, 255, 255, 255))
            ell(d, x, 127, 8.6, 5, fill=(255, 255, 255, 255), outline=LINE, width=1.8)
            for k in (-2, 1, 4):
                line(d, [(x + k * s, 124.6), (x + (k + 1.6) * s, 128.6)], 1.1, (50, 44, 60, 255))
            poly(d, [(68, 103), (68 + 14 * s, 103), (68 + 18 * s, 115.5), (68 + 2.6 * s, 115.5), (68, 109)], DRESS, 1.8)
        line(d, [(55, 103.6), (81, 103.6)], 3.6, (240, 240, 244, 255)); line(d, [(67, 104), (65.6, 110)], 1.1, (250, 250, 252, 255)); line(d, [(69, 104), (70.4, 110)], 1.1, (250, 250, 252, 255))
        poly(d, [(53, 88), (61, 85), (75, 85), (83, 88), (82, 101), (54, 101)], DRESS_LIGHT, 1.8)
        for s in (-1, 1):
            ell(d, 68 + 16 * s, 91, 7.4, 6.2, fill=DRESS_LIGHT, outline=LINE, width=1.8)
        curve(d, [(58, 98), (64, 96), (72, 98.6), (78, 96)], 1.3, 1.3, (92, 84, 104, 255))
        return
    if LOOK == "NAVY":                                                 # white and yellow flowers all over
        poly(d, [(53, 88), (61, 85), (75, 85), (83, 88), (81, 102), (55, 102)], DRESS_LIGHT, 1.8)
        line(d, [(55, 102), (81, 102)], 2, DRESS_DARK)
        for x, y in ((47, 112), (56, 107), (64, 112.5), (73, 107.5), (82, 112.5), (89, 108.5), (59, 97), (76, 96), (68, 99)):
            bloom(d, x, y, 3.5)
        for s in (-1, 1):                                              # tied at the neck
            curve(d, [(68, 88), (68 + 4 * s, 92), (68 + 3 * s, 98)], 1.6, 1.2, (240, 236, 250, 255)); ell(d, 68 + 3.4 * s, 87.4, 3, 2, outline=(240, 236, 250, 255), width=1.2)
        return
    if LOOK == "ORCHID":                                               # a halter top with painted orchids, a black skirt
        poly(d, [(52, 90), (57, 86), (79, 86), (84, 90), (83, 95), (53, 95)], SKIN, 1.6)
        poly(d, [(62, 84), (74, 84), (80, 95), (81, 103), (55, 103), (56, 95)], DRESS_LIGHT, 1.8)
        ell(d, 68, 91.5, 2.2, 3.2, fill=SKIN, outline=DRESS_DARK, width=.9)
        for a, b in (((58, 101), (64, 95)), ((72, 95), (78, 100))):
            line(d, [a, b], 1.1, (150, 166, 120, 255))
        for x, y, r in ((60, 98.5, 4), (75.4, 97.4, 4.2), (68, 100.6, 3)):
            bloom(d, x, y, r)
        for i in range(-3, 4):
            line(d, [(68 + i * 4.4, 105), (68 + i * 7.6, 115)], 1.4, (92, 80, 102, 255))
        return
    if LOOK in ("CAT", "DOTS"):
        poly(d, [(52, 90), (57, 86), (79, 86), (84, 90), (83, 95), (53, 95)], SKIN, 1.6)
        for x in (57, 79):
            line(d, [(x, 86), (x, 94)], 1.8 if LOOK == "CAT" else 3.4, DRESS_DARK if LOOK == "CAT" else DRESS)
        if LOOK == "CAT":                                              # white lace over a black skirt
            for i in range(-3, 4):
                line(d, [(68 + i * 4.4, 106), (68 + i * 7.6, 115)], 1.4, (92, 80, 102, 255))
            poly(d, [(54, 93), (61, 91.4), (68, 94), (75, 91.4), (82, 93), (84, 105), (52, 105)], DRESS_LIGHT, 1.8)
            for i in range(8):
                ell(d, 53.6 + i * 4.1, 105.4, 2.5, 2, fill=DRESS_LIGHT, outline=DRESS_DARK, width=.9)
            for x, y in ((59, 98), (68, 100), (77, 98)):
                petals(d, x, y, 2.6, (238, 232, 242, 255), DRESS_DARK, DRESS_DARK)
        else:                                                          # polka dots with a lace edge below
            for i in range(9):
                ell(d, 41 + i * 6.75, 118, 3.4, 2.8, fill=(255, 252, 246, 255), outline=(206, 198, 208, 255), width=.9)
            poly(d, [(55, 100), (45, 108), (40, 115), (54, 117), (68, 115.4), (82, 117), (96, 115), (91, 108), (81, 100)], DRESS, 1.6)
            poly(d, [(54, 92), (60, 90), (68, 98), (76, 90), (82, 92), (81, 102), (55, 102)], DRESS_LIGHT, 1.8)
            line(d, [(55, 102), (81, 102)], 1.8, DRESS_DARK)
            for x, y in ((58, 96), (64, 99), (72, 99.4), (78, 96), (50, 108), (57, 112), (62, 106.4), (68, 111), (74, 106.4), (80, 112), (87, 108.6), (47, 113), (91, 113)):
                ell(d, x, y, 1.25, 1.25, fill=(255, 255, 255, 255))
            line(d, [(62, 86), (68, 99), (74, 86)], 1, (30, 24, 34, 255)); line(d, [(68, 98), (68, 103)], 1.2, (200, 200, 214, 255)); line(d, [(66, 100), (70, 100)], 1.2, (200, 200, 214, 255))
        return
    if LOOK == "ROSE":                                                 # a pink ribbed top off one shoulder, a black skirt
        for i in range(-3, 4):
            line(d, [(68 + i * 4.4, 104), (68 + i * 7.6, 115)], 1.4, (92, 80, 102, 255))
        poly(d, [(52, 90), (57, 86), (79, 86), (84, 90), (83, 95), (53, 95)], SKIN, 1.6)
        poly(d, [(53, 87), (59, 86), (67, 91), (76, 92), (84, 90), (82, 103), (54, 103)], DRESS_LIGHT, 1.8)
        for x in (58, 63, 73, 78):
            line(d, [(x, 93), (x, 101)], .9, DRESS_DARK)
        ell(d, 53, 91, 6.6, 6, fill=DRESS_LIGHT, outline=LINE, width=1.8); ell(d, 84, 94, 6, 5, fill=DRESS_LIGHT, outline=LINE, width=1.8)
        curve(d, [(60, 97), (65, 93.6), (67, 100), (72, 94), (77, 97.4)], 1.5, 1.5, (150, 130, 160, 255))    # the sparkling name
        for x, y in ((61, 95.6), (68, 97.4), (75, 95.4)):
            sparkle(d, x, y, 2.3)
        return
    if LOOK == "NOIR":                                                 # black lace
        lace = (146, 128, 160, 255)
        poly(d, [(53, 88), (61, 85), (75, 85), (83, 88), (81, 103), (55, 103)], DRESS_LIGHT, 1.8)
        poly(d, [(61, 84.6), (75, 84.6), (68, 94)], SKIN, 0)
        for k in range(5):
            for s in (-1, 1):
                ell(d, 68 + s * 1.75 * k, 95 - 2.5 * k, 1.5, 1.4, fill=DRESS_LIGHT, outline=lace, width=.7)
        for s in (-1, 1):
            ell(d, 68 + 16 * s, 91, 7, 6.2, fill=DRESS, outline=LINE, width=1.8); petals(d, 68 + 16 * s, 91, 2.8, lace, DRESS, DRESS_LIGHT)
        for i in range(9):                                             # its lace edge
            ell(d, 41 + i * 6.75, 116, 3.4, 2.7, fill=DRESS, outline=lace, width=1)
        for x, y in ((50, 111), (60, 108.5), (68, 112), (76, 108.5), (86, 111), (60, 99), (76, 99)):
            petals(d, x, y, 2.9, lace, DRESS, DRESS_LIGHT)
        line(d, [(55, 103), (81, 103)], 2, DRESS_DARK)
        return
    if LOOK == "BRONZE":                                               # satin down to her feet, a V at the neck, small sleeves
        poly(d, [(55, 100), (81, 100), (88, 112), (90, 123), (46, 123), (48, 112)], DRESS, 1.8)
        for pts in ([(60, 103), (54, 112), (52, 121)], [(70, 103), (72, 113), (68, 121)], [(78, 104), (83, 113), (84, 121)]):
            curve(d, pts, 2.6, 1.6, DRESS_DARK)
        for pts in ([(64, 103), (61, 112), (60, 121)], [(75, 104), (78, 113), (77, 121)]):
            curve(d, pts, 3, 2, (212, 160, 98, 255))
        poly(d, [(53, 88), (61, 85), (75, 85), (83, 88), (81, 101), (55, 101)], DRESS_LIGHT, 1.8)
        poly(d, [(62, 84.6), (74, 84.6), (68, 95)], SKIN, 0); line(d, [(61, 85), (68, 95.6), (75, 85)], 1.6, DRESS_DARK)
        curve(d, [(56, 97), (63, 95), (67, 97)], 1.4, 1, DRESS_DARK); curve(d, [(80, 97), (73, 95), (69, 97)], 1.4, 1, DRESS_DARK)
        for s in (-1, 1):
            ell(d, 68 + 16.5 * s, 90.5, 8, 6.4, fill=DRESS, outline=LINE, width=1.8)
            curve(d, [(68 + 13 * s, 88), (68 + 18 * s, 87), (68 + 21 * s, 91)], 1.8, 1.2, (212, 160, 98, 255))
        return
    poly(d, [(52, 90), (57, 86), (79, 86), (84, 90), (83, 95), (53, 95)], SKIN, 1.6)
    top = [(54, 93), (61, 91), (68, 94), (75, 91), (82, 93), (81, 102), (55, 102)]
    if LOOK == "FLORAL":
        poly(d, [(56, 94), (70, 85), (80, 92), (81, 102), (55, 102)], DRESS_LIGHT, 1.8)
        line(d, [(70, 86), (76, 82)], 2.4, DRESS_DARK)
    else:
        for x in (57, 79) if LOOK != "BROCADE" else ():
            line(d, [(x, 86), (x, 93)], 1.6, DRESS_DARK)
        poly(d, top, DRESS_LIGHT, 1.8)
    line(d, [(55, 102), (81, 102)], 2, DRESS_DARK)
    if LOOK == "FLORAL":
        for i, (x, y) in enumerate(((49, 110), (58, 107), (66, 113), (76, 108), (86, 112), (62, 97), (74, 96))):
            line(d, [(x - 3.4, y + 1.6), (x + 3.4, y + 1.6)], 1.6, (76, 118, 92, 255))
            ell(d, x, y, 2.7, 2.5, fill=((240, 122, 104, 255), (255, 240, 236, 255), (250, 166, 150, 255))[i % 3])
            ell(d, x, y, 1, .9, fill=(200, 72, 72, 255) if i % 3 != 1 else (244, 190, 90, 255))
    elif LOOK == "BROCADE":                                            # blossom branches with a little gold
        for a, b in (((47, 113), (60, 106)), ((70, 114), (84, 107)), ((58, 99), (68, 95)), ((72, 100), (79, 96))):
            line(d, [a, b], 1.1, (196, 164, 110, 255))
        for i, (x, y) in enumerate(((49, 111), (57, 107), (65, 112), (74, 111), (82, 108), (89, 113), (61, 97), (75, 98))):
            petals(d, x, y, 3, ((226, 128, 146, 255), (246, 186, 194, 255))[i % 2], (214, 176, 96, 255), (176, 84, 106, 255))
    elif LOOK == "SHANGHAI":                                           # sequins in a diamond pattern, a feather collar
        for i in range(-3, 4):
            line(d, [(68 + i * 6, 104), (68 + i * 8 + 5, 115)], .9, DRESS_DARK); line(d, [(68 + i * 6 + 3, 104), (68 + i * 8 - 4, 115)], .9, DRESS_DARK)
        for x, y in ((50, 111), (60, 108), (68, 113), (77, 107), (87, 112), (62, 98), (74, 98)):
            sparkle(d, x, y, 2.4)
        for y in (95, 99):
            ell(d, 68, y, .9, .9, fill=(110, 84, 80, 255))
        for s in (-1, 1):                                              # the coat, off the shoulders
            for w, c in ((3, FUR_SHADE), (0, WHITE_FUR)):
                curve(d, [(68 + 17 * s, 92), (68 + 25 * s, 100), (68 + 27 * s, 114)], 11 + w, 13 + w, c)
            for x, y in ((21, 97), (25, 104), (28, 111), (24, 114)):
                line(d, [(68 + x * s - 2, y - 2), (68 + x * s + 1, y + 2)], 1.2, FUR_SHADE)
            for k in range(5):
                a = .3 + k * .32
                line(d, [(68 + 7 * s, 87), (68 + s * (7 + 13 * math.cos(a - .5)), 87 - 7 * math.sin(a - .9))], 3, (238, 226, 212, 255))
    elif LOOK == "LACE":
        for i in range(8):                                             # a lace edge
            ell(d, 43 + i * 7.2, 115, 2.8, 2.2, fill=(255, 255, 255, 255), outline=(196, 190, 214, 255), width=.8)
        for x, y in ((52, 109), (68, 110), (84, 109)):
            petals(d, x, y, 3.2, (255, 255, 255, 255), (226, 220, 240, 255), (190, 184, 210, 255))
        for y in (95, 98.5):
            line(d, [(66, y), (70, y + 3)], .9, (170, 162, 190, 255)); line(d, [(70, y), (66, y + 3)], .9, (170, 162, 190, 255))
        ell(d, 68, 92, 1.7, 1.9, fill=(222, 150, 96, 255))
    elif LOOK == "RUFFLE":                                             # rows of lace, a long silver necklace
        for y, a, b in ((116, 41, 95), (109.5, 46, 90), (103.5, 53, 83)):
            n = round((b - a) / 6)
            for i in range(n + 1):
                ell(d, a + (b - a) * i / n, y, 3.6, 3.1, fill=DRESS_LIGHT, outline=DRESS_DARK, width=1)
            poly(d, [(a + 2, y - 5.4), (b - 2, y - 5.4), (b, y - .6), (a, y - .6)], DRESS_LIGHT, 0)
            for i in range(n):
                ell(d, a + (b - a) * (i + .5) / n, y - 2, .8, .8, fill=DRESS_DARK)
        for i in range(6):
            ell(d, 55.5 + i * 5, 95.6, 3, 2.5, fill=DRESS_LIGHT, outline=DRESS_DARK, width=.9)
        line(d, [(62, 86), (68, 99), (74, 86)], 1, (150, 150, 168, 255)); d.rectangle([66 * S, 98 * S, 70 * S, 102 * S], fill=(96, 96, 112, 255))
    elif LOOK == "PALM":                                               # pleats and a frilly edge
        for i in range(-2, 3):
            line(d, [(68 + i * 4.6, 95.5), (68 + i * 3.8, 101)], 1, DRESS_DARK)
        for i in range(7):
            ell(d, 55 + i * 4.35, 93.2, 2.5, 1.9, fill=DRESS_LIGHT, outline=DRESS_DARK, width=.8)
        for x in (57, 79):                                             # tied with a bit of rope
            for s in (-1, 1):
                ell(d, x + 2.6 * s, 87.4, 2.5, 1.7, outline=(196, 156, 96, 255), width=1.2)
    elif LOOK == "MINT":
        curve(d, [(47, 109), (68, 112), (89, 109)], 1.8, 1.8, DRESS_DARK)
        poly(d, [(68, 97), (62, 94), (62, 100)], DRESS, 1); poly(d, [(68, 97), (74, 94), (74, 100)], DRESS, 1)
        for x, s in ((51, -1), (85, 1)):                               # bows on the sleeves, with long ends
            curve(d, [(x, 95), (x + 7 * s, 100), (x + 6 * s, 111)], 6, 4.4, LINE); curve(d, [(x, 95), (x + 7 * s, 100), (x + 6 * s, 111)], 4, 2.6, DRESS)
            ell(d, x, 95, 6.4, 4.6, fill=DRESS_LIGHT, outline=LINE, width=1.5); ell(d, x + 3 * s, 95, 1.7, 2, fill=DRESS_DARK)
    elif LOOK == "BEACH":
        for i in range(-3, 4):
            line(d, [(68 + i * 4.4, 103), (68 + i * 7.8, 115.4)], 2.8, DRESS_DARK)
        for i in (-2, 0, 2):
            line(d, [(68 + i * 4.6, 95.4), (68 + i * 4.6, 101)], 2.8, DRESS_DARK)
    else:                                                              # satin folds, soft white flowers
        for x in (52, 84):
            ell(d, x, 94, 5.6, 4, fill=DRESS_LIGHT, outline=LINE, width=1.5)
        curve(d, [(57, 95), (68, 101), (79, 95)], 1.4, 1.4, DRESS_DARK)
        for x, y in ((51, 111), (63, 109), (75, 112), (86, 110)):
            petals(d, x, y, 3, (255, 250, 236, 255), DRESS_DARK, (230, 208, 160, 255))


def look_top(d):
    if LOOK in ("SATIN", "MINT", "OCEAN"):
        fluffy_ears(d)
    elif LOOK in ("BEAR", "RUFFLE", "CAT", "DOTS", "RED", "SHELL", "OFFICE", "CALL", "BDAY", "PIANO", "JEWEL", "PALO", "CREAM"):
        cat_eyes(d)
    elif LOOK == "SCARF":                                              # the shawl goes over her hair
        for w, c in ((23, LINE), (19.6, CLOTH["SCARF"][2])):
            for s in (-1, 1):
                curve(d, [(68, 18), (68 + 32 * s, 13), (68 + 49 * s, 46), (68 + 40 * s, 84)], w * .9, w * .5, c)
        for s in (-1, 1):
            curve(d, [(68 + 8 * s, 13), (68 + 34 * s, 14), (68 + 51 * s, 46), (68 + 42 * s, 80)], 1.4, 1.2, (246, 96, 106, 255)); curve(d, [(68 + 10 * s, 22), (68 + 28 * s, 21), (68 + 43 * s, 48), (68 + 37 * s, 76)], 1.2, 1, (160, 14, 36, 255))
    elif LOOK == "DEER":
        antlers(d, 68, 22)
    elif LOOK == "STRAW":
        boater(d, 68, 27)
    elif LOOK == "NEWSBOY":
        baker_cap(d, 68, 30)
    elif LOOK == "EARMUFFS":
        earmuffs(d, 68, 52, 42, 2); cat_eyes(d)
    elif LOOK == "WHARF":
        cat_eyes(d)
    elif LOOK == "SILK":                                               # brown sunglasses with gold sides
        for x in (53, 83):
            d.rounded_rectangle([(x - 13) * S, 47 * S, (x + 13) * S, 63 * S], radius=5 * S, fill=(150, 74, 62, 255), outline=(236, 194, 110, 255), width=int(1.6 * S))
            line(d, [(x - 7, 59), (x - 2, 51)], 2.4, (214, 142, 120, 255))
        line(d, [(66, 52), (70, 52)], 2, (236, 194, 110, 255))
    elif LOOK in ("TRENCH", "DAISY", "KNIT"):
        shades_on(d)
    elif LOOK == "PICNIC":
        orange_shades(d)
    elif LOOK == "SILKPJ":                                             # her glasses, pushed up
        for x in (56, 80): ell(d, x, 25, 12, 10.6, fill=(176, 166, 196, 255)); ell(d, x, 25, 10, 8.4, fill=(196, 208, 228, 255)); line(d, [(x - 5, 28), (x - 1, 21)], 2, (246, 250, 255, 255))
        cat_eyes(d, 25, 56, 80, 10.4)
    elif LOOK == "STORE":
        round_glasses(d, (196, 74, 78, 255), (222, 190, 130, 255))
    elif LOOK == "RIBBON":
        round_glasses(d, (164, 100, 52, 255), (30, 24, 34, 255)); poly(d, [(60, 82.6), (76, 82.6), (78, 88), (58, 88)], (250, 250, 252, 255), 1.4)
        for x in (63, 69, 75): ell(d, x, 85.4, 1.3, 1.3, fill=(34, 30, 42, 255))
    elif LOOK == "SUNHAT":                                             # tied under her chin with lace
        lace, rim = (255, 248, 230, 255), (204, 176, 134, 255)
        for s in (-1, 1): curve(d, [(68 + 35 * s, 34), (68 + 38 * s, 60), (68 + 26 * s, 80), (69, 86)], 4.2, 4.2, rim); curve(d, [(68 + 35 * s, 34), (68 + 38 * s, 60), (68 + 26 * s, 80), (69, 86)], 2.9, 2.9, lace)
        for a, b in (((69, 86), (62, 108)), ((69, 86), (75, 107))): line(d, [a, b], 5, rim); line(d, [a, b], 3.6, lace); [ell(d, a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, .8, .8, fill=rim) for t in (.3, .5, .7, .9)]
        for s in (-1, 1): poly(d, [(69, 86), (69 + 8 * s, 82), (69 + 8 * s, 90)], lace, 1.2)
        sun_hat(d, 68, 27)
    elif LOOK == "SNOWY":                                              # a white beret, a long soft scarf
        beret(d, 68, 22)
        for w, c in ((3, LINE), (0, (255, 252, 248, 255))): curve(d, [(58, 87), (54, 96), (57, 106), (54, 117)], 9 + w, 10 + w, c); curve(d, [(48, 82), (58, 92), (78, 92), (88, 82)], 10 + w, 10 + w, c)
        for p in ([(51, 84), (60, 91), (76, 91), (85, 84)], [(55, 93), (54, 100), (57, 106), (55, 114)]): curve(d, p, 1.4, 1.2, (216, 206, 210, 255))
    elif LOOK == "ANGEL":                                              # a lace band round her neck, a wave of hair over one shoulder
        curve(d, [(59, 83.4), (68, 87), (77, 83.4)], 5.6, 5.6, (196, 176, 170, 255)); curve(d, [(59, 83.4), (68, 87), (77, 83.4)], 4, 4, (255, 252, 246, 255))
        for x, y in ((62, 84.8), (66, 85.6), (70, 85.6), (74, 84.8)): ell(d, x, y, .8, .8, fill=(222, 202, 194, 255))
        for w, c in ((1.8, HAIR_LIGHT), (0, HAIR)):                    # big waves over one shoulder
            curve(d, [(33, 58), (24, 78), (54, 82), (40, 99)], 12 + w, 12 + w, c); curve(d, [(40, 97), (34, 107), (52, 107), (47, 118)], 12 + w, 4 + w, c)
        curve(d, [(30, 56), (22, 77), (51, 82), (37, 99)], 1.7, 1.2, HAIR_LIGHT); curve(d, [(35, 58), (29, 75), (57, 82), (43, 99)], 1.5, 1, HAIR_LIGHT); curve(d, [(39, 101), (35, 107), (50, 108), (47, 115)], 1.4, .7, HAIR_LIGHT)
    elif LOOK == "THAI":                                               # white flowers in her hair, gold earrings
        for x, y in ((98, 27), (104, 35), (93, 20)): petals(d, x, y, 5, (255, 252, 246, 255), (250, 206, 92, 255), (214, 190, 196, 255))
        for s in (-1, 1): line(d, [(68 + 34 * s, 66), (68 + 34 * s, 73)], 2.2, (232, 188, 88, 255)); ell(d, 68 + 34 * s, 74.6, 2.2, 2.2, fill=(255, 222, 130, 255))
    elif LOOK == "BERET":
        beret(d, 68, 22)
    elif LOOK == "DINO":
        cap(d, 68, 29)
    elif LOOK == "GRAD":
        grad_cap(d, 68, 11.5)
    elif LOOK == "CRUISE":
        shades_on(d)
    elif LOOK == "NIGHT":                                              # a choker with a buckle
        curve(d, [(59, 83.6), (68, 87), (77, 83.6)], 5, 5, LINE); curve(d, [(59, 83.6), (68, 87), (77, 83.6)], 3.4, 3.4, DRESS_DARK)
        d.rectangle([66.2 * S, 83.4 * S, 69.8 * S, 87 * S], outline=SILVER, width=int(.9 * S))
    elif LOOK == "PAJAMA":                                             # a sleeping mask, pushed up
        d.rounded_rectangle([46 * S, 17 * S, 90 * S, 31 * S], radius=7 * S, fill=(250, 170, 200, 255), outline=LINE, width=int(1.5 * S))
        for x in (57, 79):
            arc(d, x, 22, 5, 4, 10, 170, 1.7, (120, 50, 90, 255))
    elif LOOK == "NHATBINH":                                           # the turban's front roll, over her hair
        for w, c in ((3, TURBAN_DARK), (0, TURBAN)):
            curve(d, [(31, 36), (40, 9), (96, 9), (105, 36)], 9 + w, 9 + w, c)
        for k, c in ((-2.6, TURBAN_LIGHT), (.4, TURBAN_DARK), (3, TURBAN_LIGHT)):
            curve(d, [(31 + k, 36), (40, 9 + k), (96, 9 + k), (105 - k, 36)], 1, 1, c)
        for x, h in ((107, 14), (111, 19)):                            # a hairpin with blue drops
            line(d, [(x, 44), (x, 44 + h)], 1.1, (214, 208, 226, 255)); ell(d, x, 45 + h, 1.9, 2.3, fill=(110, 200, 226, 255))
        petals(d, 108, 42, 4.4, (240, 244, 248, 255), (110, 200, 226, 255), (150, 150, 170, 255))
    elif LOOK == "COZY":
        shades_up(d)
    elif LOOK == "NOIR":                                               # a scarf tied close round her neck, with one long end
        band = [(58, 83.4), (68, 86.6), (78, 83.4)]
        curve(d, band, 5.4, 5.4, (112, 96, 126, 255)); curve(d, band, 4, 4, (30, 22, 36, 255))
        for w, c in ((4.6, (112, 96, 126, 255)), (3.2, (30, 22, 36, 255))):
            curve(d, [(60, 85), (55, 94), (57, 103), (53, 112)], w, w, c)
    elif LOOK == "LACE":                                               # the veil's edge round her face, with flowers
        for s in (-1, 1):
            edge = [(68, 9), (68 + 44 * s, 10), (68 + 44 * s, 56), (68 + 40 * s, 92)]
            curve(d, edge, 9, 7, (196, 190, 214, 255)); curve(d, edge, 6.4, 4.8, (250, 249, 255, 255))
            for x, y in ((14, 12), (30, 24), (38, 42), (41, 60), (41, 78)):
                petals(d, 68 + x * s, y, 4, (255, 255, 255, 255), (222, 214, 238, 255), (182, 174, 206, 255))
    elif LOOK == "HANFU":
        for s in (-1, 1):                                              # pearls, silver flowers, long tassels
            for k in range(6):
                a = math.radians(20 + k * 17)
                ell(d, 68 + s * 40 * math.cos(a), 46 - 36 * math.sin(a), 2, 2, fill=JEWEL, outline=(176, 168, 190, 255), width=.7)
            for dx, h in ((34, 20), (38, 24), (42, 18)):
                line(d, [(68 + dx * s, 38), (68 + dx * s, 38 + h)], 1.2, (214, 208, 226, 255)); ell(d, 68 + dx * s, 39 + h, 1.8, 2.2, fill=JEWEL)
            petals(d, 68 + 37 * s, 36, 5, (232, 236, 240, 255), (255, 214, 120, 255), (150, 150, 170, 255))
        petals(d, 68, 13, 7, (236, 240, 236, 255), (255, 214, 120, 255), (150, 160, 160, 255))
    elif LOOK == "SHANGHAI":
        for x, y in ((56, 14), (88, 24)):
            petals(d, x, y, 4, (232, 60, 84, 255), (255, 214, 120, 255), (150, 24, 50, 255))
    elif LOOK == "BEACH":
        shades_on(d)
        petals(d, 32, 34, 12, (255, 104, 146, 255), (255, 214, 90, 255), (196, 40, 92, 255), 6)


def look_bag(d, pose):
    if LOOK == "PALM":
        if pose in ("down", "up"):
            straw_bag(d, *((103, 120, .92) if pose == "down" else (113, 88, .92)))
        return
    if LOOK in ("RUFFLE", "BRONZE", "ROSE", "NOIR", "ORCHID"):
        return
    if LOOK == "CAT":
        black_cat(d, 113, 119, .92)
        return
    at = {"down": (103, 119), "up": (114, 86)}.get(pose)
    if LOOK == "CROCHET":
        if at: camera(d, at[0] + 3, at[1] + (-1 if pose == "down" else -11), 1.15, (52, 48, 60, 255))
        return
    if LOOK == "DOTS":
        if at: camera(d, at[0] - 1, at[1] - (4 if pose == "down" else 8))
        return
    if LOOK in ("PURPLE", "NIGHT", "QIPAO", "RED", "SHELL", "OFFICE", "LEATHER", "SWAN", "DEER", "BLONDE", "LEOPARD", "ROBE", "REDHAIR", "SHAWL", "SCARF", "KHANRAN", "PALO", "RAINBOW", "PLAID"):
        return
    if LOOK in ("SHORTHAIR", "TEADRESS", "FURSCARF", "GREY", "COCOA", "EARMUFFS"):
        return
    if LOOK in ("CORAL", "EMBROID", "PINSTRIPE", "THAI", "LIGHTS", "DENIM", "SWEATER", "ANGEL", "OCEAN", "SIAM", "SILKPJ", "BOAT", "LILY", "RIBBON"):
        return
    if LOOK in ("STORE", "HEARTS", "SUNHAT", "SNOWY"):
        if LOOK == "STORE":
            d.rounded_rectangle([74 * S, 101 * S, 90 * S, 114 * S], radius=5 * S, fill=(40, 34, 46, 255), outline=(150, 140, 164, 255), width=int(1.2 * S))
            for x in (78, 82, 86):
                for y in (105, 109): ell(d, x, y, .9, .9, fill=(120, 110, 136, 255))
        elif at:
            if LOOK == "HEARTS": black_cat(d, 113, 120, .72)
            elif LOOK == "SUNHAT": coconut(d, at[0] + 4, at[1] - 1, .95)
            else: poly(d, [(at[0] - 6, at[1] - 3), (at[0] + 8, at[1] - 3), (at[0] + 11, at[1] + 10), (at[0] - 8, at[1] + 10)], (62, 50, 74, 255), 1.5); line(d, [(at[0] - 5, at[1]), (at[0] + 8, at[1])], 1.1, (126, 108, 142, 255))
        return
    if LOOK in ("GARDEN", "PICNIC", "KNIT"):
        if at:
            if LOOK == "KNIT": handbag(d, at[0] + 1, at[1] + 1, "MINT"); return
            if LOOK == "GARDEN": pink_phone(d, at[0] + 1, at[1] - 2)
            else: basket(d, at[0] + 2, at[1] + 1, .84)
        return
    if LOOK in ("DAISY", "CITY", "TEAL"):
        if at:
            if LOOK == "DAISY": berry_tea(d, at[0] + 1, at[1] - 2)
            else: (silver_bag if LOOK == "CITY" else red_bag)(d, at[0] + 2, at[1], .9)
        return
    if LOOK in ("BOWS", "WHARF"):
        if at: brown_bag(d, at[0] + 1, at[1], .9)
        return
    if LOOK in ("CHURCH", "NEWSBOY"):
        if at:
            if LOOK == "CHURCH": pink_purse(d, at[0] + 1, at[1] - 1, .9)
            else: navy_tote(d, at[0] + 6, at[1] + 1, .9)
        return
    if LOOK in ("STRIPES", "UMBRELLA", "STRAW", "SILK"):
        if at:
            x, y = at
            if LOOK == "UMBRELLA": umbrella(d, x + 1, y - (4 if pose == "down" else 6), .84)
            else: big_tote(d, x + 6, y + 1, .84 if LOOK == "STRIPES" else .96, LOOK != "STRIPES")
        return
    if LOOK in ("VARSITY", "KITTY", "MARKET", "CREAM", "COCO"):
        if at:
            x, y = at
            if LOOK == "VARSITY": quilted(d, x + 1, y - 1, .8)
            elif LOOK == "KITTY": kitty(d, x + 4, y - 15, 1.2)
            elif LOOK == "MARKET": basket(d, x + 2, y + 1, .84)
            elif LOOK == "COCO": coconut(d, x + 2, y - 2, .9)
            else: heart(d, x + 3, y - 4, 7)
        return
    if LOOK == "JEWEL":
        if at: tote(d, at[0] + 2, at[1] + 2, .82)
        return
    if LOOK == "PIANO":
        if at: keys(d, at[0] + 1, at[1] - 2, .9)
        return
    if LOOK == "SPICY":
        if at: tomyum(d, at[0] + 2, at[1] - 1, .95)
        return
    if LOOK == "BUTTERFLY":
        if at: flower_bag(d, at[0] + 1, at[1], .9)
        return
    if LOOK == "BDAY":
        if at: roses(d, *((108, 108, .92) if pose == "down" else (117, 72, .9)))
        return
    if LOOK == "PILATES":
        if at:                                                         # a rolled mat
            x, y = at[0] + 1, at[1] - 2
            poly(d, [(x - 12, y - 5), (x + 8, y - 5), (x + 8, y + 5), (x - 12, y + 5)], (206, 178, 232, 255), 1.5)
            ell(d, x + 8, y, 3.4, 5, fill=(226, 206, 244, 255), outline=LINE, width=1.4); arc(d, x + 8, y, 1.6, 2.6, 0, 300, 1, (150, 116, 184, 255))
            for k in (-7, 2):
                line(d, [(x + k, y - 4.4), (x + k, y + 4.4)], 1.8, (150, 116, 184, 255))
        return
    if LOOK == "GALLERY":                                              # a brown bag on a gold chain
        chain = [(54, 88), (44, 98), (39, 104)]
        line(d, chain, 2.6, (120, 80, 30, 255)); line(d, chain, 1.2, (255, 214, 110, 255)); handbag(d, 38, 110, "SATIN")
        return
    if LOOK == "CALL":
        if at: phone(d, at[0] + 2, at[1] - (8 if pose == "down" else 12))
        return
    if LOOK == "PARADE":
        if at: flag(d, *((103, 112) if pose == "down" else (111, 80)), .95)
        return
    if LOOK in ("BERET", "DINO"):
        if at: leopard(d, at[0] + 1, at[1] - 1, .95)
        return
    if LOOK == "TRENCH":
        if at:                                                         # a navy tote with a striped ribbon
            x, y = at
            arc(d, x, y - 5, 6, 11, 180, 360, 2.2, (184, 116, 66, 255))
            poly(d, [(x - 12, y - 6), (x + 12, y - 6), (x + 9, y + 9), (x - 9, y + 9)], (38, 42, 70, 255), 1.5)
            for k, c in ((-1.8, (240, 240, 246, 255)), (0, (214, 40, 58, 255)), (1.8, (240, 240, 246, 255))):
                line(d, [(x + k, y - 5), (x + k, y + 8)], 1.6, c)
        return
    if LOOK == "SCHOOL":
        if at:                                                         # a school notebook
            x, y = at[0], at[1] - 3
            d.rounded_rectangle([(x - 8) * S, (y - 8) * S, (x + 8) * S, (y + 9) * S], radius=1.6 * S, fill=(120, 178, 232, 255), outline=LINE, width=int(1.5 * S))
            d.rectangle([(x - 8) * S, (y - 7.4) * S, (x - 5) * S, (y + 8.4) * S], fill=(214, 72, 84, 255))
            d.rectangle([(x - 3) * S, (y - 4) * S, (x + 6) * S, (y + 2) * S], fill=(255, 255, 255, 255)); line(d, [(x - 1.4, y - 1), (x + 4.4, y - 1)], .9, (90, 100, 160, 255))
        return
    if LOOK == "PAJAMA":
        if at: teddy(d, at[0] + 3, at[1] - 1, 8)
        return
    if LOOK == "CHOIR":
        if at:                                                         # a song sheet
            x, y = at[0] + 1, at[1] - 3
            poly(d, [(x - 9, y - 7), (x + 8, y - 9), (x + 10, y + 7), (x - 7, y + 9)], (255, 252, 242, 255), 1.5)
            for k in (-3.6, 0, 3.6):
                line(d, [(x - 6, y + k + .6), (x + 7, y + k - .8)], .8, (190, 176, 170, 255))
            for p, q in ((-3, 1), (3, -1.6)):
                ell(d, x + p, y + q + 2, 1.7, 1.3, fill=(60, 44, 70, 255)); line(d, [(x + p + 1.4, y + q + 2), (x + p + 1.4, y + q - 3.6)], 1, (60, 44, 70, 255))
        return
    if LOOK == "NHATBINH":
        if at:                                                         # a folded wooden fan
            x, y = (at[0], at[1] - 8) if pose == "down" else (at[0], at[1] - 12)
            poly(d, [(x - 2, y - 3), (x + 14, y - 9), (x + 16, y - 3), (x, y + 2)], (232, 194, 138, 255), 1.4)
            for k in (4, 8, 12):
                line(d, [(x + k - 1, y - 3.4 - k * .3), (x + k, y - .8 - k * .3)], 1, (176, 128, 78, 255))
        return
    if LOOK == "CRUISE":
        if at: striped_bag(d, *at)
        return
    if LOOK == "GRAD":
        if at: bouquet(d, *((106, 108, 1) if pose == "down" else (118, 66, 1)))
        return
    if LOOK == "TET":
        if at:                                                         # a small white bag
            x, y = at
            arc(d, x, y - 6, 5, 8, 180, 360, 1.8, (206, 170, 96, 255))
            d.rounded_rectangle([(x - 9) * S, (y - 5) * S, (x + 9) * S, (y + 8) * S], radius=3 * S, fill=(255, 251, 244, 255), outline=LINE, width=int(1.5 * S))
            line(d, [(x - 8, y), (x + 8, y)], 1, (214, 204, 200, 255)); ell(d, x, y + 1, 1.7, 1.5, fill=(230, 184, 84, 255))
        return
    if LOOK == "COZY":
        if at:                                                         # a brown tote with a teddy on it
            x, y = at
            arc(d, x, y - 5, 6, 10, 180, 360, 2, (206, 150, 96, 255))
            poly(d, [(x - 11, y - 6), (x + 11, y - 6), (x + 9, y + 9), (x - 9, y + 9)], (122, 84, 62, 255), 1.5)
            for p, q in ((-6, -2), (0, 3), (6, -2), (-5, 6), (5, 6)):
                ell(d, x + p, y + q, .9, .9, fill=(206, 164, 110, 255))
            teddy(d, x + 6, y + 1, 4)
        return
    if LOOK in ("BEACH", "AODAI", "LACE", "HANFU"):
        if LOOK == "HANFU" and pose in ("down", "up"):                 # the round fan
            x, y = (28, 78) if pose == "down" else (112, 60)
            line(d, [(x, y), (x + 1, y + 16)], 2.4, (196, 160, 100, 255))
            for k in range(6):
                a = k * math.pi / 3
                ell(d, x + 6 * math.cos(a), y - 4 + 5.4 * math.sin(a), 6, 5.6, fill=LINE)
            for k in range(6):
                a = k * math.pi / 3
                ell(d, x + 6 * math.cos(a), y - 4 + 5.4 * math.sin(a), 4.8, 4.4, fill=(242, 246, 238, 255))
            petals(d, x, y - 4, 4.4, (240, 130, 148, 255), (255, 220, 120, 255), (190, 70, 96, 255))
        if LOOK == "LACE" and pose in ("down", "up"):                  # the starfish on her arm
            x, y = (42, 97) if pose == "down" else (38, 88)
            sparkle(d, x, y, 5.4, (224, 160, 84, 255)); ell(d, x, y, 1.6, 1.6, fill=(255, 220, 150, 255))
        return
    if LOOK == "MINT":
        if pose == "down":
            handbag(d, 104, 121, "MINT")
        elif pose == "up":
            handbag(d, 113, 88, "MINT")
        return
    chain = [(54, 88), (44, 98), (39, 104)]
    line(d, chain, 2.6, (120, 80, 30, 255)); line(d, chain, 1.2, (255, 214, 110, 255))
    handbag(d, 38, 110, "SATIN")
    if LOOK == "BEAR":                                                 # with a fluffy pink charm
        for x, y, r in ((45, 113, 4.4), (45, 119, 3.6)):
            ell(d, x, y, r, r, fill=(250, 184, 200, 255), outline=(206, 126, 150, 255), width=1)


NO_FOLDS = ("BEAR", "BRONZE", "RUFFLE", "ROSE", "NOIR", "ORCHID", "CAT", "COZY", "NAVY", "TET", "JADE", "DOTS", "GRAD", "CRUISE", "NHATBINH", "SCHOOL", "PAJAMA", "CHOIR", "PURPLE", "NIGHT", "QIPAO", "TRENCH", "RED", "PARADE", "SHELL", "BERET", "DINO", "OFFICE", "CALL", "BDAY", "GALLERY", "PILATES", "LEATHER", "PIANO", "SWAN", "DEER", "BLONDE", "LEOPARD", "BUTTERFLY", "ROBE", "SPICY", "REDHAIR", "JEWEL", "SHAWL", "VARSITY", "KITTY", "MARKET", "SCARF", "KHANRAN", "PALO", "CREAM", "RAINBOW", "PLAID", "COCO", "STRIPES", "SHORTHAIR", "UMBRELLA", "STRAW", "SILK", "TEADRESS", "CHURCH", "FURSCARF", "GREY", "COCOA", "NEWSBOY", "EARMUFFS", "BOWS", "WHARF", "DAISY", "CITY", "CORAL", "EMBROID", "TEAL", "PINSTRIPE", "GARDEN", "THAI", "LIGHTS", "DENIM", "PICNIC", "SWEATER", "ANGEL", "OCEAN", "KNIT", "SIAM", "CROCHET", "SILKPJ", "STORE", "HEARTS", "BOAT", "LILY", "RIBBON", "SUNHAT", "SNOWY")


def girl(pose="down", face=None, blush=(255, 168, 176, 255), blush_r=6.5):
    img, d = canvas(GW, GH)
    cx = 68
    ell(d, cx, 50, 42, 39, fill=HAIR)                                  # hair behind
    if LOOK:
        look_behind(d)
    else:
        ell(d, 100, 20, 14, 13, fill=HAIR)                             # the bun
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
    if LOOK not in ("BEAR", "BRONZE", "TET", "JADE", "GRAD", "COZY", "CRUISE", "NHATBINH", "SCHOOL", "PAJAMA", "CHOIR", "PURPLE", "NIGHT", "QIPAO", "TRENCH", "RED", "PARADE", "SHELL", "BERET", "DINO", "OFFICE", "CALL", "BDAY", "GALLERY", "PILATES", "LEATHER", "PIANO", "SWAN", "DEER", "BLONDE", "LEOPARD", "BUTTERFLY", "ROBE", "SPICY", "REDHAIR", "JEWEL", "SHAWL", "VARSITY", "KITTY", "MARKET", "SCARF", "KHANRAN", "PALO", "CREAM", "RAINBOW", "PLAID", "COCO", "STRIPES", "SHORTHAIR", "UMBRELLA", "STRAW", "SILK", "TEADRESS", "CHURCH", "FURSCARF", "GREY", "COCOA", "NEWSBOY", "EARMUFFS", "BOWS", "WHARF", "DAISY", "CITY", "CORAL", "EMBROID", "TEAL", "PINSTRIPE", "GARDEN", "THAI", "LIGHTS", "DENIM", "PICNIC", "SWEATER", "ANGEL", "OCEAN", "KNIT", "SIAM", "CROCHET", "SILKPJ", "STORE", "HEARTS", "BOAT", "LILY", "RIBBON", "SUNHAT", "SNOWY"):
        poly(d, [(56, 100), (46, 108), (39, 116)] + hem + [(97, 116), (90, 108), (80, 100)], DRESS, 2)
    for a, b in () if LOOK in NO_FOLDS else (((62, 104), (55, 115)), ((68, 104), (68, 116)), ((74, 104), (81, 115))):
        line(d, [a, b], 1.5, DRESS_DARK)
    for i in range(0 if LOOK else 7):
        ell(d, 44 + i * 8, 112.5, 1.2, 1.2, fill=JEWEL)
    d.rectangle([63 * S, 78 * S, 73 * S, 90 * S], fill=SKIN)
    if LOOK:
        look_dress(d)
    else:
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
    if LOOK == "ANGEL":                                                # her forehead shows
        ell(ImageDraw.Draw(hole), 69, 56, 31, 28.5, fill=255); ImageDraw.Draw(hole).polygon([(p * S, q * S) for p, q in ((60, 31), (75, 23.4), (86, 33))], fill=255)
    else:
        ell(ImageDraw.Draw(hole), 70, 58, 30, 24, fill=255)
    img.paste(HAIR, (0, 0), ImageChops.subtract(cap, hole))
    d = ImageDraw.Draw(img)
    if LOOK == "ANGEL":                                                # parted at the side, swept back from her face
        curve(d, [(74, 17.6), (54, 20), (42, 32), (36, 52)], 11, 7, HAIR); curve(d, [(37, 44), (32, 54), (32, 62), (29, 72)], 8, 8, HAIR)
        curve(d, [(77, 17.6), (91, 21), (98, 34), (102, 54)], 10, 7, HAIR); curve(d, [(100, 48), (105, 60), (101, 70), (104, 80)], 7, 5, HAIR)
        for p in ([(75, 13), (56, 13), (40, 25), (33, 46)], [(76, 17), (58, 19), (45, 29), (38, 48)], [(78, 13), (92, 16), (101, 27), (105, 44)], [(78, 17), (89, 21), (96, 31), (101, 46)]):
            curve(d, p, 1.7, .8, HAIR_LIGHT)
    else:
        curve(d, [(64, 18), (48, 26), (44, 38), (40, 50)], 13, 3, HAIR)
        curve(d, [(66, 20), (58, 30), (58, 40), (61, 48)], 10, 1.6, HAIR)
        curve(d, [(70, 20), (70, 30), (71, 38), (75, 46)], 9, 1.6, HAIR)
        curve(d, [(72, 18), (90, 26), (94, 38), (97, 51)], 13, 3, HAIR)
        curve(d, [(34, 40), (24, 62), (39, 74), (29, 92)], 8, 1.4, HAIR)
        curve(d, [(36, 52), (33, 68), (43, 78), (38, 88)], 4, 1.2, HAIR)
        curve(d, [(101, 40), (112, 62), (97, 74), (107, 92)], 8, 1.4, HAIR)
        curve(d, [(48, 23), (39, 31), (35, 41)], 2.4, .8, HAIR_LIGHT)
        curve(d, [(84, 21), (93, 28), (98, 38)], 2.4, .8, HAIR_LIGHT)
    if LOOK:
        look_top(d)
        look_bag(d, pose)
    if LOOK in (None, "NIGHT", "SWAN"):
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
        if LOOK in (None, "NIGHT"):
            wand(d, 112, 72, .35)
        hand(d, 24, 72, [(23, 80), (31, 77)]); hand(d, 112, 72)
        if LOOK and LOOK != "NIGHT":
            line(d, [(105, 77), (113, 80)], 3, AMBER)
    elif pose == "down":
        if LOOK in (None, "NIGHT"):
            wand(d, 29, 90, -.4)
        hand(d, 29, 90); hand(d, 102, 109, [(96, 104), (103, 101)])
        if LOOK and LOOK != "NIGHT":
            line(d, [(35, 93), (32, 100)], 3, AMBER)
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
            arc(d, x, 60, 7.5, 6.5, 195, 345, 2.8, (LINE if LOOK == "BLONDE" else HAIR))               # happy squeeze
        else:
            arc(d, x, 54, 7.5, 5.5, 12, 168, 2.8, (LINE if LOOK == "BLONDE" else HAIR))
            line(d, [(x + 6.8 * s, 56), (x + 10 * s, 58.2)], 1.8, (LINE if LOOK == "BLONDE" else HAIR))
            line(d, [(x + 4.4 * s, 58.6), (x + 6.4 * s, 61.6)], 1.8, (LINE if LOOK == "BLONDE" else HAIR))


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


# ---- outfits, worn over the character ----
def w_santa():
    img, d = canvas(98, 62)
    red, dark, fur = (226, 44, 58, 255), (170, 24, 44, 255), (255, 250, 248, 255)
    curve(d, [(56, 8), (34, 0), (14, 12), (10, 36)], 25, 9, LINE)
    poly(d, [(16, 48), (24, 26), (40, 9), (56, 5), (72, 14), (82, 32), (86, 48)], red, 2)
    curve(d, [(56, 10), (34, 3), (15, 14), (10, 34)], 20, 6, red)
    curve(d, [(34, 20), (42, 26), (46, 34)], 2.4, 1, dark)
    curve(d, [(60, 12), (72, 24), (76, 38)], 3, 1, (246, 96, 100, 255))
    ell(d, 10, 39, 8, 8, fill=fur, outline=(206, 186, 206, 255), width=1.4)
    line(d, [(13, 50), (50, 45), (87, 50)], 15, (206, 186, 206, 255))
    line(d, [(13, 50), (50, 45), (87, 50)], 12, fur)
    return img


def w_shades():
    img, d = canvas(76, 28)
    line(d, [(3, 8), (73, 8)], 3, (24, 20, 32, 255))
    for x in (23, 53):
        d.rounded_rectangle([(x - 13.5) * S, 4 * S, (x + 13.5) * S, 25 * S], radius=9 * S, fill=(255, 196, 70, 255))
        d.rounded_rectangle([(x - 11.8) * S, 5.6 * S, (x + 11.8) * S, 23.4 * S], radius=8 * S, fill=(30, 24, 44, 255))
        poly(d, [(x - 7, 8), (x - 2, 8), (x - 7, 19), (x - 10, 16)], (92, 84, 132, 255), 0)
    return img


def w_ears():
    img, d = canvas(98, 36)
    fluffy_ears(d, 19, 79, 5, 22)
    return img


def w_flowers():
    img, d = canvas(96, 34)
    pts = [(9 + 78 * i / 8, 25 - 15 * math.sin(math.pi * i / 8)) for i in range(9)]
    line(d, pts, 3, (74, 150, 84, 255))
    for i, (x, y) in enumerate(pts):
        if i % 2:
            ell(d, x - 3, y + 3, 4, 2.4, fill=(98, 184, 104, 255)); ell(d, x + 3, y - 3, 4, 2.4, fill=(98, 184, 104, 255))
            continue
        col = ((255, 132, 170, 255), (255, 244, 250, 255), (255, 208, 92, 255))[i // 2 % 3]
        for k in range(5):
            a = k * 2 * math.pi / 5 - math.pi / 2
            ell(d, x + 4.6 * math.cos(a), y + 4.6 * math.sin(a), 4, 4, fill=col, outline=(150, 60, 96, 255), width=.7)
        ell(d, x, y, 2.8, 2.8, fill=(255, 176, 40, 255) if col[2] > 100 else (240, 110, 60, 255))
    return img


def w_phones():
    img, d = canvas(108, 72)
    arc(d, 54, 52, 44, 46, 184, 356, 9, (40, 34, 58, 255)); arc(d, 54, 52, 44, 46, 190, 350, 4.5, (120, 226, 230, 255))
    for x, s in ((11, 1), (97, -1)):
        ell(d, x, 52, 9.5, 15, fill=(40, 34, 58, 255)); ell(d, x + 1.5 * s, 52, 6.4, 11, fill=(120, 226, 230, 255))
        ell(d, x + 1.5 * s, 52, 3, 5.5, fill=(255, 255, 255, 255))
    return img


def w_nonla():
    img, d = canvas(124, 50)
    pts = [(62, 2), (120, 38)] + [(120 - 116 * i / 16, 38 + 8 * math.sin(math.pi * i / 16)) for i in range(17)] + [(4, 38)]
    poly(d, pts, (240, 214, 150, 255), 2.2)
    poly(d, [(62, 3), (30, 24), (8, 38), (34, 43)], (252, 234, 184, 255), 0)
    for k in (.3, .5, .7, .88):
        arc(d, 62, 2 + 36 * k, 58 * k, 8 * k, 6, 174, 1, (196, 160, 92, 255))
    return img


def w_wizard():
    img, d = canvas(112, 70)
    poly(d, [(24, 56), (40, 34), (50, 14), (70, 2), (64, 18), (74, 36), (88, 56)], (104, 74, 196, 255), 2.2)
    poly(d, [(30, 55), (43, 35), (52, 17), (60, 9), (52, 34), (48, 56)], (134, 104, 226, 255), 0)
    ell(d, 56, 57, 53, 10.5, fill=(84, 56, 170, 255), outline=LINE, width=2)
    line(d, [(26, 53), (56, 58), (87, 53)], 5.5, (255, 200, 74, 255))
    for x, y, r in ((52, 38, 5.5), (67, 26, 4), (72, 44, 4)):
        sparkle(d, x, y, r, (255, 224, 110, 255))
    return img


def feather(d, a, b, w, fill=(252, 250, 255, 255), rim=(158, 144, 202, 255)):
    """One feather from a to b, widest past the middle, with a soft point."""
    (x, y), (p, q) = a, b
    long = math.hypot(p - x, q - y) or 1
    ux, uy = (p - x) / long, (q - y) / long
    side = ((0, .3), (.25, .8), (.55, 1), (.8, .8), (.93, .42), (1, 0))
    pts = [(x + ux * long * t - uy * w * k / 2, y + uy * long * t + ux * w * k / 2) for t, k in side]
    pts += [(x + ux * long * t + uy * w * k / 2, y + uy * long * t - ux * w * k / 2) for t, k in side[-2::-1]]
    poly(d, pts, fill, 1.1); line(d, pts + pts[:1], 1.1, rim)
    line(d, [(x + ux * long * .3, y + uy * long * .3), (x + ux * long * .84, y + uy * long * .84)], .7, (212, 204, 234, 255))


def w_wings():
    """Tall folded wings: a round top beside her head, long feathers hanging down to the ground."""
    img, d = canvas(172, 98)
    top = lambda t: tuple((1 - t) ** 3 * a + 3 * t * (1 - t) ** 2 * b + 3 * t * t * (1 - t) * c + t ** 3 * e for a, b, c, e in ((18, 34, 66, 79), (56, -8, -6, 34)))
    for s in (-1, 1):
        P = lambda p: (86 + p[0] * s, p[1])
        poly(d, [P(top(k / 12)) for k in range(13)] + [P((74, 66)), P((44, 78)), P((20, 74))], (240, 236, 250, 255), 0)
        for n, w, reach in ((8, 10.5, ((24, 82), (40, 100), (64, 104), (83, 74))), (8, 10, ((22, 70), (38, 80), (62, 82), (82, 58))), (8, 9.5, ((22, 60), (38, 60), (60, 60), (80, 46)))):
            for k in range(n - 1, -1, -1):                             # the outer ones lie under the inner ones
                t = k / (n - 1); u = 1 - t
                tip = tuple(u ** 3 * a + 3 * t * u * u * b + 3 * t * t * u * c + t ** 3 * e for a, b, c, e in zip(*reach))
                x, y = top(.1 + .84 * t)
                low = {82: .42, 70: .3, 60: .12}[reach[0][1]]
                feather(d, P((x + (tip[0] - x) * low, y + (tip[1] - y) * low)), P(tip), w)
        for k in range(9):                                             # small down along the top
            x, y = top(.08 + k * .105); ell(d, *P((x - 1, y + 5)), 6, 6.4, fill=(252, 250, 255, 255), outline=(204, 194, 230, 255), width=.8)
        rim = [P(top(k / 24)) for k in range(25)]
        line(d, [(x, y + 1) for x, y in rim], 6.4, (158, 144, 202, 255)); line(d, [(x, y + 1.4) for x, y in rim], 4.6, (255, 255, 255, 255))
    return img


def w_crown():
    img, d = canvas(72, 42)
    gold, light = (255, 196, 44, 255), (255, 232, 134, 255)
    poly(d, [(7, 36), (3, 12), (18, 22), (24, 6), (36, 1.5), (48, 6), (54, 22), (69, 12), (65, 36)] if 0 else
         [(7, 36), (3, 11), (19, 23), (36, 3), (53, 23), (69, 11), (65, 36)], gold, 2.4)
    poly(d, [(10, 32), (7, 17), (19, 27), (28, 17), (24, 32)], light, 0)
    line(d, [(8, 36), (64, 36)], 6, (226, 150, 20, 255)); line(d, [(8, 35), (64, 35)], 3, gold)
    for x, y in ((3.6, 10), (36, 4), (68.4, 10)):
        ell(d, x, y, 3.2, 3.2, fill=GEM, outline=LINE, width=1)
    for x, c in ((20, (88, 200, 255, 255)), (36, GEM), (52, (88, 200, 255, 255))):
        ell(d, x, 29, 3.8, 4.2, fill=c, outline=LINE, width=1)
    return img


def w_bunny():
    """A blue bucket hat with soft bunny ears."""
    img, d = canvas(112, 66)
    blue, light, dark = (122, 152, 204, 255), (160, 186, 226, 255), (84, 110, 164, 255)
    for s in (-1, 1):
        ear = [(56 + 17 * s, 32), (56 + 25 * s, 10), (56 + 34 * s, 5)]
        curve(d, ear, 17, 13, LINE); curve(d, ear, 13.6, 9.6, (206, 202, 214, 255)); curve(d, ear, 6.4, 4.4, (248, 186, 202, 255))
    poly(d, [(24, 50), (28, 30), (38, 20), (56, 17), (74, 20), (84, 30), (88, 50)], blue, 2.2)
    curve(d, [(34, 42), (35, 28), (48, 23)], 4, 2, light)
    ell(d, 56, 52, 53, 11.5, fill=blue, outline=LINE, width=2.2)
    curve(d, [(9, 53), (56, 66), (103, 53)], 1.4, 1.4, light)
    curve(d, [(25, 47), (56, 55), (87, 47)], 3.4, 3.4, dark)
    return img


NEW_LOOKS = ("ORCHID", "CAT", "COZY", "NAVY", "TET", "JADE", "DOTS", "GRAD", "CRUISE", "NHATBINH", "SCHOOL", "PAJAMA", "CHOIR", "PURPLE", "NIGHT", "QIPAO", "TRENCH", "RED", "PARADE", "SHELL", "BERET", "DINO", "OFFICE", "CALL", "BDAY", "GALLERY", "PILATES", "LEATHER", "PIANO", "SWAN", "DEER", "BLONDE", "LEOPARD", "BUTTERFLY", "ROBE", "SPICY", "REDHAIR", "JEWEL", "SHAWL", "VARSITY", "KITTY", "MARKET", "SCARF", "KHANRAN", "PALO", "CREAM", "RAINBOW", "PLAID", "COCO", "STRIPES", "SHORTHAIR", "UMBRELLA", "STRAW", "SILK", "TEADRESS", "CHURCH", "FURSCARF", "GREY", "COCOA", "NEWSBOY", "EARMUFFS", "BOWS", "WHARF", "DAISY", "CITY", "CORAL", "EMBROID", "TEAL", "PINSTRIPE", "GARDEN", "THAI", "LIGHTS", "DENIM", "PICNIC", "SWEATER", "ANGEL", "OCEAN", "KNIT", "SIAM", "CROCHET", "SILKPJ", "STORE", "HEARTS", "BOAT", "LILY", "RIBBON", "SUNHAT", "SNOWY")


def nug_look(look):
    """The nugget has no dresses, but it has the ears, the flower and the bags."""
    img, d = canvas(136, 130)                                          # 14 taller than the nugget
    if look in ("SATIN", "MINT", "OCEAN"):
        fluffy_ears(d, 38, 100, 9, 28)
    if look in ("BEAR", "RUFFLE", "CAT", "DOTS", "RED", "SHELL", "OFFICE", "CALL", "BDAY", "PIANO", "JEWEL", "PALO", "CREAM"):
        cat_eyes(d, 68, 51, 85, 15)
    if look in ("BEAR", "RUFFLE", "BRONZE", "PALM", "ROSE", "NOIR") + NEW_LOOKS:                   # a scarf of the same cloth
        scarf = [(24 + 88 * k / 12, 102 + 10 * math.sin(math.pi * k / 12)) for k in range(13)]
        line(d, scarf, 14, LINE); line(d, scarf, 11, CLOTH[look][look in ("ROSE", "ORCHID", "CAT", "COZY", "CRUISE", "PURPLE", "PARADE", "SHELL", "BERET", "DINO", "OFFICE", "CALL", "BDAY", "PILATES", "LEATHER", "PIANO", "BLONDE", "LEOPARD", "BUTTERFLY", "SPICY", "REDHAIR", "JEWEL", "SHAWL", "VARSITY", "KITTY", "MARKET", "SCARF", "KHANRAN", "PALO", "CREAM", "RAINBOW", "PLAID", "COCO", "STRIPES", "SHORTHAIR", "UMBRELLA", "STRAW", "SILK", "TEADRESS", "CHURCH", "FURSCARF", "GREY", "COCOA", "NEWSBOY", "EARMUFFS", "BOWS", "WHARF", "DAISY", "CITY", "CORAL", "EMBROID", "TEAL", "PINSTRIPE", "GARDEN", "THAI", "LIGHTS", "DENIM", "PICNIC", "SWEATER", "ANGEL", "OCEAN", "KNIT", "SIAM", "CROCHET", "SILKPJ", "STORE", "HEARTS", "BOAT", "LILY", "RIBBON", "SUNHAT", "SNOWY")] if look != "GRAD" else (188, 32, 58, 255))
        global BLOOM
        BLOOM = look
        if look in ("ORCHID", "NAVY", "TET", "JADE"):
            for i, (x, y) in enumerate(scarf[1:-1:2]):
                bloom(d, x, y, 5, i)
            if look == "TET":
                bloom(d, 102, 33, 11, 1)
            elif look == "JADE":
                bloom(d, 102, 33, 11)
            elif look == "ORCHID":
                bloom(d, 100, 33, 11); bloom(d, 114, 44, 8)
        elif look == "CAT":
            for x, y in scarf[1:-1:2]:
                petals(d, x, y, 3.6, (238, 232, 242, 255), CLOTH[look][2], CLOTH[look][2])
            black_cat(d, 114, 114, 1.05)
        elif look == "DOTS":
            for i, (x, y) in enumerate(scarf[1:-1]):
                ell(d, x, y + (2 if i % 2 else -2), 1.6, 1.6, fill=(255, 255, 255, 255))
            camera(d, 118, 104, 1.15)
        elif look == "COZY":
            shades_up(d, 33); teddy(d, 96, 108, 8)
        elif look == "SCHOOL":
            for x, y in scarf[1:-1:2]:
                line(d, [(x, y - 3.4), (x, y + 3.4)], 1.1, CLOTH[look][2])
            d.rectangle([61 * S, 107.6 * S, 75 * S, 116 * S], fill=(255, 255, 255, 255), outline=(48, 72, 160, 255), width=int(1.2 * S))
            line(d, [(64, 110.4), (72, 110.4)], 1.1, (48, 72, 160, 255)); line(d, [(64, 113.2), (72, 113.2)], 1.1, (214, 48, 60, 255))
            petals(d, 102, 33, 11, (240, 70, 62, 255), (255, 214, 90, 255), (170, 30, 40, 255))
        elif look == "BDAY":
            roses(d, 113, 108, 1.05)
        elif look == "GALLERY":
            for s in (-1, 1):
                ell(d, 68 + 6 * s, 112, 5.6, 4, fill=CLOTH[look][1], outline=CLOTH[look][2], width=1.2); line(d, [(68, 113), (68 + 4 * s, 123)], 2.4, CLOTH[look][2])
            ell(d, 68, 112, 2.4, 2.4, fill=CLOTH[look][2]); handbag(d, 118, 108, "SATIN")
        elif look == "PILATES":
            line(d, [(39, 41), (54, 33), (82, 33), (97, 41)], 8, LINE); line(d, [(39, 41), (54, 33), (82, 33), (97, 41)], 5.4, CLOTH[look][1])
            for s in (-1, 1):
                ell(d, 82 + 5 * s, 112, 4.6, 3.2, fill=CLOTH[look][1], outline=LINE, width=1.2); line(d, [(82, 113), (82 + 4 * s, 123)], 2.6, CLOTH[look][2])
        elif look == "VARSITY":
            for x, y in scarf[2:-2:2]:
                line(d, [(x, y - 3), (x, y + 3)], 1.6, (250, 248, 250, 255))
            quilted(d, 114, 113, 1)
        elif look == "KITTY":
            kitty(d, 112, 105, 1.1)
        elif look == "MARKET":
            basket(d, 113, 113, 1)
        elif look == "SCARF":
            line(d, scarf, 11, CLOTH[look][2]); line(d, scarf, 1.2, (246, 96, 106, 255))
            for w, c in ((19, LINE), (15.6, CLOTH[look][2])):
                curve(d, [(28, 62), (38, 26), (92, 20), (108, 60)], w, w, c)
            curve(d, [(34, 50), (44, 24), (90, 20), (104, 48)], 1.4, 1.4, (246, 96, 106, 255))
            for x in (96, 99, 102, 105):
                line(d, [(x, 114), (x + .6, 124)], 1.8, CLOTH[look][2])
        elif look == "KHANRAN":
            for i, (x, y) in enumerate(scarf[:-1]):
                for j in (-1, 0, 1):
                    if (i + j) % 2 == 0: ell(d, x + 3, y + j * 3.6, 2.6, 1.8, fill=(250, 248, 250, 255))
            checks(d, 92, 110, 9, 14, 3)
        elif look == "PALO":
            for x, y in scarf[3:-3]:
                line(d, [(x, y - 3), (x, y + 3)], 3, CLOTH[look][2])
        elif look == "CREAM":
            line(d, scarf, 11, CLOTH[look][1]); heart(d, 114, 108, 8)
        elif look == "RAINBOW":
            line(d, scarf, 11, CLOTH[look][1])
            for i, c in enumerate(((236, 72, 120, 255), (250, 146, 60, 255), (252, 214, 80, 255), (92, 88, 180, 255))):
                line(d, [(x, y - 3.4 + i * 2.2) for x, y in scarf], 2.2, c)
        elif look == "PLAID":
            line(d, scarf, 11, CLOTH[look][1]); tartan(d, 64, 108, 72, 122)
        elif look in ("SILKPJ", "RIBBON"):
            line(d, scarf, 11, CLOTH[look][1])
            for i, (x, y) in enumerate(scarf[:-1]): ell(d, x + 3.6, y + (2.4 if i % 2 else -2.2), *((1.3, 1.3) if look == "SILKPJ" else (2, 2)), fill=CLOTH[look][2])
            if look == "SILKPJ": line(d, [(x, y - 5) for x, y in scarf], 1.4, CLOTH[look][2]); cat_eyes(d, 34, 56, 84, 11)
            else: round_glasses(d, (164, 100, 52, 255), (30, 24, 34, 255), 67, 50, 86, 14); poly(d, [(100, 104), (109, 102), (113, 124), (103, 125)], CLOTH[look][1], 1.5); ell(d, 106, 110, 1.9, 1.9, fill=CLOTH[look][2]); ell(d, 108.4, 118, 1.9, 1.9, fill=CLOTH[look][2])
        elif look == "STORE":
            line(d, scarf, 11, CLOTH[look][0])
            for i, (x, y) in enumerate(scarf[1:-1]): line(d, [(x, y - 4.8), (x, y + 4.8)], 1.5, CLOTH[look][2] if i % 2 else (214, 74, 96, 255))
            round_glasses(d, (196, 74, 78, 255), (222, 190, 130, 255), 67, 50, 86, 14)
        elif look == "HEARTS":
            line(d, scarf, 13, CLOTH[look][1])
            for x, y in scarf[1:-1:2]:
                for s in (-1, 1): ell(d, x + 1.4 * s, y - 1, 1.9, 1.8, fill=CLOTH[look][2])
                d.polygon([((x - 3.1) * S, (y - .4) * S), ((x + 3.1) * S, (y - .4) * S), (x * S, (y + 3.8) * S)], fill=CLOTH[look][2])
            black_cat(d, 114, 114, 1.05)
        elif look == "BOAT":
            line(d, scarf, 13, CLOTH[look][1])
            for x, y in scarf[1:-1:2]: ell(d, x, y, 4, 3, fill=CLOTH[look][2])
            line(d, [(x, y - 5.4) for x, y in scarf], 1.6, (226, 244, 250, 255))
            poly(d, [(96, 104), (110, 101), (114, 126), (100, 127)], CLOTH[look][1], 1.6); ell(d, 106, 112, 3.4, 2.8, fill=CLOTH[look][2]); line(d, [(100.6, 123), (113, 122)], 1.6, (226, 244, 250, 255))
        elif look == "LILY":
            line(d, scarf, 11, CLOTH[look][1])
            for x, y in scarf[1:-1:2]: petals(d, x, y, 4.2, (250, 150, 186, 255), (255, 232, 190, 255), CLOTH[look][2], 6)
            petals(d, 100, 31, 9, (250, 150, 186, 255), (255, 232, 190, 255), CLOTH[look][2], 6)
        elif look == "SUNHAT":
            line(d, scarf, 11, CLOTH[look][0])
            for x, y in scarf[1:-1:2]: petals(d, x, y, 3.6, (236, 250, 252, 255), (255, 226, 130, 255), (120, 190, 214, 255))
            sun_hat(d, 68, 34, .96); coconut(d, 116, 112, 1.05)
        elif look == "SNOWY":
            line(d, scarf, 14, (255, 252, 248, 255)); line(d, [(x, y + 1) for x, y in scarf], 1.4, (216, 206, 210, 255))
            for w, c in ((3, LINE), (0, (255, 252, 248, 255))): line(d, [(104, 105), (108, 126)], 11 + w, c)
            beret(d, 68, 33, .95)
        elif look == "OCEAN":
            line(d, scarf, 11, CLOTH[look][0])
            for i, (x, y) in enumerate(scarf[:-1]): ell(d, x + 3, y + (2 if i % 2 else -2), 3.8, 1.9, fill=(168, 206, 244, 255) if i % 2 else CLOTH[look][2])
        elif look == "CROCHET":
            line(d, scarf, 13, CLOTH[look][1])
            for q, c in ((-3.4, (232, 128, 104, 255)), (0, (238, 190, 92, 255)), (3.4, (178, 150, 206, 255))):
                line(d, [(24 + 88 * k / 32, 102 + 10 * math.sin(math.pi * k / 32) + q + (1 if k % 2 else -1)) for k in range(33)], 1.8, c)
            camera(d, 117, 108, 1.1, (52, 48, 60, 255))
        elif look == "KNIT":
            line(d, scarf, 13, CLOTH[look][1])
            for x, y in scarf[:-1]:
                line(d, [(x + 1, y - 4), (x + 6, y + 3)], 1.6, CLOTH[look][2]); line(d, [(x + 6, y - 4), (x + 4.6, y - 2)], 1.4, CLOTH[look][2])
            shades_on(d, 67, 50, 86, 15); handbag(d, 118, 110, "MINT")
        elif look == "SIAM":
            line(d, scarf, 11, CLOTH[look][1])
            for x, y in scarf[1:-1]:
                for s in (-1, 1): line(d, [(x - 2, y - 2 * s), (x + 2, y + 2 * s)], 1.1, (246, 252, 255, 255))
            line(d, [(x, y + 5) for x, y in scarf], 3, (140, 146, 164, 255)); line(d, [(x, y + 5) for x, y in scarf], 1.8, (232, 236, 244, 255))
            petals(d, *scarf[6], 6.4, (232, 236, 244, 255), (255, 255, 255, 255), (140, 146, 164, 255), 6)
            for k in range(5):                                         # the crown
                a = math.radians(50 + k * 20); p = (68 + 40 * math.cos(a), 50 - 38 * math.sin(a))
                for w, c in ((4, (120, 130, 146, 255)), (2.6, (236, 240, 246, 255))): line(d, [(68 + 26 * math.cos(a), 49 - 24 * math.sin(a)), p], w, c)
                ell(d, *p, 3.6, 3.6, fill=(64, 190, 200, 255), outline=(236, 240, 246, 255), width=1.3)
        elif look == "ANGEL":                                          # lace and pearls
            line(d, scarf, 11, CLOTH[look][0])
            for x, y in scarf: ell(d, x, y + 6.4, 4.6, 3.8, fill=(255, 252, 246, 255), outline=(204, 184, 172, 255), width=1)
            line(d, [(x, y - .6) for x, y in scarf], 6, CLOTH[look][1])
            for k in range(25):
                x = 24 + 88 * k / 24
                ell(d, x, 100.4 + 10 * math.sin(math.pi * k / 24) + 2.6 * abs(math.sin(math.pi * k / 4)), 1.9, 1.9, fill=(255, 253, 248, 255), outline=(180, 156, 148, 255), width=.7)
        elif look == "PINSTRIPE":
            line(d, scarf, 11, CLOTH[look][1])
            for x, y in scarf[1:-1]: line(d, [(x, y - 4.8), (x, y + 4.8)], 1.5, CLOTH[look][2])
            ribbon(d, 100, 31, 2.2, .4)
        elif look == "GARDEN":
            line(d, scarf, 11, CLOTH[look][0])
            for x, y in scarf[1:-1:2]: petals(d, x, y, 4, (250, 150, 134, 255), (255, 226, 160, 255), (206, 96, 92, 255))
            for x, y, r in ((98, 30, 8), (110, 39, 6)): petals(d, x, y, r, (255, 220, 80, 255), (240, 150, 50, 255), (206, 150, 40, 255))
        elif look == "THAI":
            line(d, scarf, 11, CLOTH[look][1]); line(d, [(x, y + 3) for x, y in scarf], 3, (232, 188, 88, 255)); ell(d, *scarf[6], 6, 5.4, fill=(255, 226, 144, 255), outline=(176, 126, 50, 255), width=1.4)
            for x, y, r in ((94, 26, 7), (104, 33, 7), (111, 43, 6)): petals(d, x, y, r, (255, 252, 246, 255), (250, 206, 92, 255), (214, 190, 196, 255))
        elif look == "LIGHTS":
            line(d, scarf, 11, CLOTH[look][1]); bulbs(d, [(x, y - 1.6) for x, y in scarf[1:-1]])
        elif look == "DENIM":
            line(d, scarf, 11, CLOTH[look][1])
            for q in (-3.4, 3.4): line(d, [(x, y + q) for x, y in scarf], 1.2, (222, 232, 246, 255))
            for x, y in scarf[2:-2:2]: ell(d, x, y, 1.7, 1.7, fill=(238, 196, 104, 255))
        elif look == "PICNIC":
            line(d, scarf, 11, CLOTH[look][1])
            for i, (x, y) in enumerate(scarf[:-1]): line(d, [(x + 3.4, y - 4.6), (x + 3.4, y + 4.6)], 3, (240, 100, 96, 255)) if i % 2 else None
            orange_shades(d, 67, 50, 86, 14); basket(d, 114, 113, .95)
        elif look == "SWEATER":
            line(d, scarf, 13, CLOTH[look][1])
            for x, y in scarf: line(d, [(x - 1.6, y - 4), (x, y), (x - 1.6, y + 4)], 1.2, CLOTH[look][2])
            for s in (-1, 1): poly(d, [(68, 107), (68 + 14 * s, 103), (68 + 12 * s, 116)], (255, 255, 255, 255), 1.4)
        elif look == "DAISY":
            line(d, scarf, 11, CLOTH[look][0])
            for x, y in scarf[1:-1:2]: daisy(d, x, y, 4)
            shades_on(d, 66, 50, 86, 14); berry_tea(d, 115, 106, 1.1)
        elif look in ("CITY", "TEAL"):
            hair, light = {"CITY": ((132, 84, 48, 255), (214, 158, 92, 255)), "TEAL": ((24, 70, 80, 255), (72, 148, 156, 255))}[look]
            for w, c in ((4, LINE), (0, hair)):                       # hair of its own
                for s in (-1, 1): curve(d, [(68, 21), (68 + 36 * s, 18), (68 + 58 * s, 48), (68 + 52 * s, 88)], 17 + w, 8 + w, c)
            for s in (-1, 1): curve(d, [(68 + 10 * s, 19), (68 + 38 * s, 24), (68 + 54 * s, 50), (68 + 51 * s, 80)], 2, 1.2, light)
            (silver_bag if look == "CITY" else red_bag)(d, 112, 114, 1)
        elif look == "CORAL":
            line(d, scarf, 11, CLOTH[look][1])
            for x, y in scarf[1:-1]: line(d, [(x, y - 4.6), (x, y + 4.6)], 1.2, (255, 236, 226, 255))
        elif look == "EMBROID":
            line(d, scarf, 11, CLOTH[look][1]); line(d, [(x, y + 4.4) for x, y in scarf], 1.4, CLOTH[look][2])
            for x, y in scarf[1:-1:3]: petals(d, x, y, 4, (246, 120, 78, 255), (255, 216, 110, 255), (170, 60, 50, 255))
            petals(d, 100, 32, 9, (246, 120, 78, 255), (255, 216, 110, 255), (170, 60, 50, 255))
        elif look == "BOWS":
            line(d, scarf, 11, CLOTH[look][1]); woven(d, [(x, y, 3) for x, y in scarf[1:-1:2]], (238, 190, 192, 255))
            ribbon(d, 101, 110, 2.1, .25); ribbon(d, 98, 30, 2.3, .5)
        elif look == "WHARF":
            line(d, scarf, 11, CLOTH[look][1]); line(d, [(x, y + 3.6) for x, y in scarf], 1.8, CLOTH[look][0])
            big_wheel(d, 113, 101, 14); cat_eyes(d, 68, 50, 86, 14)
        elif look == "TEADRESS":
            line(d, scarf, 11, CLOTH[look][0]); line(d, [(x, y - 4.6) for x, y in scarf], 1.6, (255, 250, 246, 255))
            for x, y in scarf[1:-1:2]: petals(d, x, y + .6, 2.4, (255, 250, 246, 255), (250, 214, 130, 255), (220, 170, 180, 255))
        elif look == "CHURCH":
            line(d, scarf, 11, CLOTH[look][1])
            for x, y in scarf[2:-2:3]: ell(d, x, y, 1.8, 1.8, fill=(226, 226, 238, 255))
            pink_purse(d, 114, 112, 1)
        elif look in ("FURSCARF", "EARMUFFS"):
            fur(d, [scarf[0], scarf[len(scarf) // 3], scarf[2 * len(scarf) // 3], scarf[-1]], 14); fur(d, [(98, 108), (101, 113), (99, 118), (101, 122)], 11)
            if look == "EARMUFFS": earmuffs(d, 68, 56, 46, 6); cat_eyes(d, 68, 50, 86, 14)
        elif look == "GREY":
            line(d, scarf, 11, CLOTH[look][1]); line(d, [(x, y + 3) for x, y in scarf], 1.4, CLOTH[look][2]); line(d, [(x, y - 3) for x, y in scarf], 1.4, CLOTH[look][2])
        elif look == "COCOA":
            line(d, scarf, 11, CLOTH[look][1])
            for x, y in scarf: ell(d, x, y + 5.4, 2.6, 2.4, fill=(255, 251, 246, 255), outline=(196, 180, 180, 255), width=.8)
        elif look == "NEWSBOY":
            fur(d, [scarf[0], scarf[len(scarf) // 3], scarf[2 * len(scarf) // 3], scarf[-1]], 12, (150, 140, 138, 255), (92, 82, 84, 255))
            baker_cap(d, 68, 38, .92); navy_tote(d, 112, 113, .95)
        elif look in ("STRIPES", "UMBRELLA"):
            line(d, scarf, 11, CLOTH[look][1])
            for x, y in scarf[1:-1]:
                line(d, [(x, y - 4), (x, y + 4)], 1.5, CLOTH[look][2])
            if look == "STRIPES": big_tote(d, 112, 112, .95)
            else: umbrella(d, 114, 112, .95)
        elif look == "SHORTHAIR":                                      # wavy hair of its own
            for s in (-1, 1):
                curve(d, [(68, 26), (68 + 34 * s, 20), (68 + 47 * s, 48), (68 + 42 * s, 74)], 17, 13, (112, 100, 120, 255)); 
            for s in (-1, 1):
                curve(d, [(68, 26), (68 + 34 * s, 20), (68 + 47 * s, 48), (68 + 42 * s, 74)], 15, 11, HAIR)
                for y in (56, 68, 78): ell(d, 68 + 45 * s, y, 6, 6, fill=HAIR)
                curve(d, [(68 + 14 * s, 23), (68 + 34 * s, 24), (68 + 44 * s, 46), (68 + 42 * s, 70)], 1.8, .8, HAIR_LIGHT)
            line(d, scarf, 11, CLOTH[look][1])
        elif look in ("STRAW", "SILK"):
            line(d, scarf, 11, (253, 246, 246, 255)); line(d, [(x, y + 3.4) for x, y in scarf], 3, (190, 116, 108, 255))
            for x, y in scarf[2:-2:4]: silk_flower(d, x, y - 1.4, 3.2)
            big_tote(d, 112, 113, .95, True)
            if look == "STRAW": boater(d, 68, 34, .84)
            else:
                for x in (50, 86):
                    d.rounded_rectangle([(x - 14) * S, 60 * S, (x + 14) * S, 77 * S], radius=5 * S, fill=(150, 74, 62, 255), outline=(236, 194, 110, 255), width=int(1.6 * S))
                    line(d, [(x - 7, 73), (x - 2, 64)], 2.4, (214, 142, 120, 255))
                line(d, [(64, 66), (72, 66)], 2, (236, 194, 110, 255))
        elif look == "COCO":
            line(d, scarf, 11, CLOTH[look][1]); coconut(d, 113, 112, 1.05)
        elif look == "JEWEL":
            tote(d, 114, 112, 1.05); camera(d, 68, 113, 1)
        elif look == "SHAWL":
            line(d, scarf, 11, CLOTH[look][1])
            line(d, scarf, 1.2, CLOTH[look][2])
            for p, q in ((-1, 0), (1, 5)):
                poly(d, [(96 + p, 108), (104 + p, 107), (108 + p, 122 + q / 2), (99 + p, 124 + q / 2)], CLOTH[look][1], 1.5)
            ell(d, 99, 109, 4.6, 4.2, fill=CLOTH[look][1], outline=LINE, width=1.4)
        elif look == "PIANO":
            for x, y in scarf[1:-1]:
                line(d, [(x, y - 4), (x, y + 4)], 1, CLOTH[look][2])
            keys(d, 114, 112, 1.05)
        elif look == "SWAN":
            for x, y in scarf[1:-1]:
                ell(d, x, y, 2.4, 2.4, fill=JEWEL, outline=(176, 168, 190, 255), width=.8)
            base = [(48 + 40 * i / 12, 30 - 4 * math.sin(math.pi * i / 12)) for i in range(13)]
            for w, c in ((4, LINE), (2.1, SILVER)):
                for x, y, h in ((53, 28, 7), (60, 26, 9), (76, 26, 9), (83, 28, 7)):
                    line(d, [(x - 4, y), (x, y - h), (x + 4, y)], w, c)
                line(d, [(61, 26), (68, 12), (75, 26)], w + .3, c); line(d, base, w + .8, c)
            gem(d, 68, 20, 4)
        elif look == "DEER":
            line(d, scarf, 11, CLOTH[look][0])
            for x, y in scarf[1:-1:2]:
                ell(d, x, y, 1.8, 1.8, fill=(255, 250, 250, 255))
            antlers(d, 68, 34, .95)
        elif look == "BLONDE":
            for x, y in scarf[3:-3]:
                line(d, [(x, y - 3), (x, y + 3)], 3, CLOTH[look][2])
        elif look == "LEOPARD":
            line(d, scarf, 11, CLOTH[look][1])
            for i, (x, y) in enumerate(scarf[1:-1]):
                ell(d, x, y + (2 if i % 2 else -2), 2.4, 2, fill=CLOTH[look][2]); ell(d, x, y + (2 if i % 2 else -2), 1, .8, fill=(190, 128, 100, 255))
        elif look == "BUTTERFLY":
            line(d, scarf, 11, CLOTH[look][1])
            butterfly(d, 68, 112, 2); flower_bag(d, 115, 112, 1.05)
        elif look == "ROBE":                                           # with a towel round its head
            for w, c in ((4, LINE), (0, (255, 253, 247, 255))):
                curve(d, [(38, 40), (50, 22), (86, 22), (98, 40)], 15 + w, 15 + w, c); ell(d, 68, 17, 13 + w / 2, 8 + w / 2, fill=c)
            curve(d, [(58, 20), (66, 12), (74, 14), (80, 20)], 1.4, 1.4, CLOTH[look][2]); curve(d, [(42, 38), (54, 28), (80, 26), (94, 38)], 1.4, 1.4, CLOTH[look][2])
        elif look == "SPICY":
            line(d, scarf, 11, CLOTH[look][1])
            for k in (-2, 2):
                line(d, [(x, y + k) for x, y in scarf], 1.4, (250, 248, 250, 255))
            tomyum(d, 113, 112, 1.05)
        elif look == "REDHAIR":
            for s in (-1, 1):                                          # a red wig
                for w, c in ((4, LINE), (0, (142, 24, 36, 255))):
                    curve(d, [(68, 21), (68 + 36 * s, 18), (68 + 58 * s, 48), (68 + 52 * s, 88)], 17 + w, 8 + w, c)
            for s in (-1, 1):
                curve(d, [(68 + 10 * s, 19), (68 + 38 * s, 24), (68 + 54 * s, 50), (68 + 51 * s, 80)], 2, 1.2, (206, 68, 74, 255))
            buckle(d, 68, 112, 1.3)
        elif look == "LEATHER":
            for x, y in scarf[1:-1]:
                ell(d, x, y - 4, 1.1, 1.1, fill=SILVER)
            buckle(d, 60, 112, 1.3); buckle(d, 79, 112, 1.3)
        elif look == "OFFICE":
            for s in (-1, 1):
                poly(d, [(68, 112), (68 + 6 * s, 104), (68 + 17 * s, 107), (68 + 9 * s, 116)], (255, 255, 255, 255), 1.4)
            ell(d, 68, 114, 1.6, 1.6, fill=CLOTH[look][2])
        elif look == "CALL":
            phone(d, 118, 102, 1.1)
        elif look == "QIPAO":
            for x, y in scarf[1:-1:2]:
                petals(d, x, y, 3.6, (228, 176, 214, 255), (250, 226, 240, 255), (186, 150, 190, 255))
            for k in (-5, 5):
                line(d, [(x, y + k) for x, y in scarf], 1.8, CLOTH[look][2])
            petals(d, 102, 33, 11, (246, 184, 216, 255), (255, 232, 160, 255), (176, 100, 146, 255))
        elif look == "TRENCH":
            line(d, [(64, 112), (58, 124)], 6, LINE); line(d, [(64, 112), (58, 124)], 4, CLOTH[look][1])
            line(d, [(72, 112), (77, 123)], 6, LINE); line(d, [(72, 112), (77, 123)], 4, CLOTH[look][1])
            ell(d, 68, 112, 5, 4.4, fill=CLOTH[look][1], outline=LINE, width=1.4); shades_on(d, 68, 51, 85, 15)
        elif look == "RED":
            for x, y in scarf[1:-1:2]:
                line(d, [(x - 3, y + 1.6), (x + 3, y - 1)], 1.4, CLOTH[look][2])
        elif look == "PARADE":
            line(d, scarf, 11, (250, 250, 252, 255))
            for k, (x, y) in enumerate(scarf[:-1]):
                for r in range(3):
                    if (k + r) % 2:
                        d.rectangle([(x + 1) * S, (y - 4.4 + r * 3.2) * S, (x + 6) * S, (y - 1.4 + r * 3.2) * S], fill=(48, 46, 62, 255))
            flag(d, 114, 108, 1.05)
        elif look == "SHELL":
            for x, y in scarf[1:-1:2]:
                ell(d, x, y, 3.4, 3, fill=(255, 232, 204, 255), outline=(176, 138, 104, 255), width=1)
            starfish(d, 68, 119, 7)
        elif look == "BERET":
            beret(d, 68, 33, .95); leopard(d, 114, 112, 1.05)
        elif look == "DINO":
            cap(d, 68, 40, 1.05); leopard(d, 114, 112, 1.05)
        elif look == "PAJAMA":
            for i, (x, y) in enumerate(scarf[1:-1]):
                c = ((240, 122, 172, 255), (110, 190, 214, 255), (246, 200, 90, 255))[i % 3]
                d.polygon([((x - 2.4) * S, (y + 2.2) * S), ((x + 2.4) * S, (y + 2.2) * S), (x * S, (y - 2.8) * S)], fill=c)
            line(d, [(39, 40), (99, 40)], 3, (226, 130, 168, 255))
            d.rounded_rectangle([42 * S, 31 * S, 94 * S, 48 * S], radius=8 * S, fill=(250, 170, 200, 255), outline=LINE, width=int(1.6 * S))
            for x in (55, 81):
                arc(d, x, 37, 6, 5, 10, 170, 2, (120, 50, 90, 255))
            teddy(d, 116, 108, 10)
        elif look == "CHOIR":
            poly(d, [(40, 104), (96, 104), (68, 125)], (255, 255, 255, 255), 1.6)
            for s in (-1, 1):
                line(d, [(68 + 22 * s, 107.4), (68, 121)], 3, (240, 176, 62, 255))
            line(d, [(68, 105.6), (68, 114)], 1.7, (188, 28, 58, 255)); line(d, [(65, 108.4), (71, 108.4)], 1.7, (188, 28, 58, 255))
        elif look == "PURPLE":
            for x, y in scarf[1:-1]:
                line(d, [(x, y - 3.8), (x, y + 3.8)], 1.1, CLOTH[look][2])
            for s in (-1, 1):                                          # a purple wig
                for w, c in ((4, LINE), (0, (164, 116, 200, 255))):
                    curve(d, [(68, 21), (68 + 36 * s, 18), (68 + 58 * s, 48), (68 + 52 * s, 88)], 17 + w, 8 + w, c)
            for s in (-1, 1):
                curve(d, [(68 + 10 * s, 19), (68 + 38 * s, 24), (68 + 54 * s, 50), (68 + 51 * s, 80)], 2, 1.2, (212, 176, 238, 255))
        elif look == "NIGHT":
            for k in (-4, 4):
                line(d, [(x, y + k) for x, y in scarf], 2.2, CLOTH[look][2])
            base = [(48 + 40 * i / 12, 30 - 4 * math.sin(math.pi * i / 12)) for i in range(13)]
            for w, c in ((4, LINE), (2.1, SILVER)):
                for x, y, h in ((53, 28, 7), (60, 26, 9), (76, 26, 9), (83, 28, 7)):
                    line(d, [(x - 4, y), (x, y - h), (x + 4, y)], w, c)
                line(d, [(61, 26), (68, 12), (75, 26)], w + .3, c); line(d, base, w + .8, c)
            gem(d, 68, 20, 4); wand(d, 120, 98, .15)
        elif look == "CRUISE":
            shades_on(d, 63, 51, 85, 15); anchor(d, 68, 111, 1.1); striped_bag(d, 119, 106, 1.1)
        elif look == "NHATBINH":
            for x, y in scarf[1:-1]:
                ell(d, x, y - 2.6, 1.4, 1.4, fill=(255, 255, 255, 255), outline=(200, 170, 150, 255), width=.5)
            petals(d, 68, 112, 7, (255, 250, 240, 255), (226, 176, 90, 255), (190, 150, 110, 255), 8)
            for w, c in ((3, TURBAN_DARK), (0, TURBAN)):
                curve(d, [(26, 46), (38, 4), (98, 4), (110, 46)], 14 + w, 14 + w, c)
            for k, c in ((-4, TURBAN_LIGHT), (-1.4, TURBAN_DARK), (1.4, TURBAN_LIGHT), (4, TURBAN_DARK)):
                curve(d, [(26 + k, 46), (38 + k * .5, 4 + k), (98 - k * .5, 4 + k), (110 - k, 46)], 1.1, 1.1, c)
        elif look == "GRAD":
            for x, y in scarf[2:-2:2]:
                line(d, [(x, y - 3), (x, y + 3)], 2, (255, 212, 84, 255))
            grad_cap(d, 69, 24, 1.05); bouquet(d, 119, 102, 1.1)
        elif look == "ROSE":
            for x, y in scarf[2:-1:2]:
                sparkle(d, x, y, 4.6)
            petals(d, 104, 33, 10, (250, 210, 228, 255), (255, 240, 200, 255), (206, 130, 166, 255))
        elif look == "NOIR":
            for x, y in scarf[1:-1:2]:
                petals(d, x, y, 4.2, (146, 128, 160, 255), CLOTH[look][0], CLOTH[look][1])
            for w, c in ((9, LINE), (6.4, CLOTH[look][0])):
                curve(d, [(38, 108), (30, 116), (34, 126)], w, w, c)
            for s in (-1, 1):                                          # a black bow on its head
                poly(d, [(92, 35), (92 + 13 * s, 26), (92 + 13 * s, 44)], (112, 94, 128, 255), 1.8)
            ell(d, 92, 35, 4, 4.4, fill=CLOTH[look][0], outline=(146, 128, 160, 255), width=1.2)
        elif look == "BEAR":
            for k in (-2.4, 1.6):
                line(d, [(x, y + k) for x, y in scarf], 1.4, (250, 242, 240, 255))
            teddy(d, 96, 108, 8)
        elif look == "RUFFLE":
            for x, y in scarf:
                ell(d, x, y + 5, 4.4, 3.6, fill=CLOTH[look][1], outline=CLOTH[look][2], width=1)
            for x, y in scarf[1:-1:2]:
                ell(d, x, y - 1, 1.2, 1.2, fill=CLOTH[look][2])
        elif look == "BRONZE":
            line(d, [(x, y - 2) for x, y in scarf[1:-1]], 2.2, (212, 160, 98, 255))
            for s in (-1, 1):
                poly(d, [(68, 112), (68 + 14 * s, 104), (68 + 14 * s, 121)], CLOTH[look][1], 1.8)
                line(d, [(68 + 4 * s, 112), (68 + 11 * s, 109)], 1.6, CLOTH[look][2])
            ell(d, 68, 112, 4.4, 4.6, fill=CLOTH[look][0], outline=LINE, width=1.5)
        else:
            for x, y in scarf[1:-1:2]:
                line(d, [(x, y - 3.4), (x, y + 3.4)], 1.2, CLOTH[look][2])
            straw_bag(d, 119, 106, 1.05)
    if look == "MINT":
        handbag(d, 122, 104, "MINT")
        for s in (-1, 1):
            poly(d, [(68, 112), (68 + 12 * s, 105), (68 + 12 * s, 119)], CLOTH["MINT"][0], 1.8)
        ell(d, 68, 112, 4, 4, fill=CLOTH["MINT"][1], outline=LINE, width=1.4)
    elif look == "SATIN":
        chain = [(28, 62), (18, 84), (15, 96)]
        line(d, chain, 3, (120, 80, 30, 255)); line(d, chain, 1.4, (255, 226, 130, 255)); handbag(d, 15, 104, "SATIN")
    elif look == "FLORAL":
        chain = [(28, 62), (18, 84), (15, 96)]
        line(d, chain, 3, (120, 80, 30, 255)); line(d, chain, 1.4, (255, 226, 130, 255)); handbag(d, 15, 104, "SATIN")
        scarf = [(24 + 88 * k / 12, 102 + 10 * math.sin(math.pi * k / 12)) for k in range(13)]
        line(d, scarf, 13, LINE); line(d, scarf, 10, CLOTH["FLORAL"][0])
        for k, (x, y) in enumerate(scarf[1::2]):
            ell(d, x, y, 3.2, 3, fill=((240, 122, 104, 255), (255, 240, 236, 255))[k % 2]); ell(d, x, y, 1.2, 1.1, fill=(200, 72, 72, 255))
    elif look in ("BROCADE", "AODAI"):
        flower = (226, 128, 146, 255) if look == "BROCADE" else (240, 140, 118, 255)
        scarf = [(24 + 88 * k / 12, 102 + 10 * math.sin(math.pi * k / 12)) for k in range(13)]
        line(d, scarf, 13, LINE); line(d, scarf, 10, CLOTH[look][0])
        for x, y in scarf[1::2]:
            petals(d, x, y, 4, flower, (255, 214, 120, 255), (170, 80, 96, 255))
        if look == "AODAI":
            petals(d, 104, 34, 10, (240, 160, 140, 255), (255, 220, 120, 255), (180, 86, 80, 255))
        else:
            chain = [(28, 62), (18, 84), (15, 96)]
            line(d, chain, 3, (120, 80, 30, 255)); line(d, chain, 1.4, (255, 226, 130, 255)); handbag(d, 15, 104, "SATIN")
    elif look == "HANFU":
        petals(d, 68, 18, 9, (236, 240, 236, 255), (255, 214, 120, 255), (150, 160, 160, 255))
        for s in (-1, 1):
            petals(d, 68 + 30 * s, 27, 7, (240, 130, 148, 255), (255, 220, 120, 255), (190, 70, 96, 255))
            for k, h in ((32, 26), (38, 32), (44, 24)):
                line(d, [(68 + k * s, 32), (68 + k * s, 32 + h)], 1.6, (232, 228, 244, 255)); ell(d, 68 + k * s, 33 + h, 2.2, 2.6, fill=JEWEL)
        x, y = 122, 82
        line(d, [(x, y), (x - 1, y + 20)], 3, (196, 160, 100, 255))
        for rr, c in ((7.6, LINE), (6.2, (242, 246, 238, 255))):
            for k in range(6):
                a = k * math.pi / 3
                ell(d, min(x + 6 * math.cos(a), 135 - rr), y + 6 * math.sin(a), rr, rr, fill=c)
        petals(d, x - 1, y, 6, (240, 130, 148, 255), (255, 220, 120, 255), (190, 70, 96, 255))
    elif look == "SHANGHAI":                                           # a thick fur scarf
        scarf = [(16 + 104 * k / 12, 90 + 20 * math.sin(math.pi * k / 12)) for k in range(13)]
        line(d, scarf, 21, FUR_SHADE); line(d, scarf, 18, WHITE_FUR)
        for k, (x, y) in enumerate(scarf[1:-1]):
            line(d, [(x - 3, y - 5 + k % 3 * 3), (x + 1, y + k % 3 * 3)], 1.5, FUR_SHADE)
        petals(d, 100, 34, 8, (232, 60, 84, 255), (255, 214, 120, 255), (150, 24, 50, 255))
    elif look == "LACE":
        for s in (-1, 1):
            edge = [(68, 16), (68 + 46 * s, 12), (68 + 60 * s, 60), (68 + 62 * s, 122)]
            curve(d, edge, 13, 11, (190, 184, 210, 255)); curve(d, edge, 10, 8, (244, 242, 250, 255))
            for x, y in ((0, 17), (22, 20), (40, 34), (50, 54), (56, 76), (59, 98)):
                petals(d, 68 + x * s, y, 5, (255, 255, 255, 255), (222, 214, 238, 255), (182, 174, 206, 255))
    elif look == "BEACH":
        line(d, [(40, 34), (98, 34)], 2.6, (24, 20, 32, 255))
        for x in (56, 82):
            d.rounded_rectangle([(x - 12) * S, 25 * S, (x + 12) * S, 40 * S], radius=5 * S, fill=(30, 24, 36, 255), outline=(120, 104, 140, 255), width=int(S))
            line(d, [(x - 6, 36), (x - 2, 28)], 2.4, (104, 94, 130, 255))
        petals(d, 30, 38, 13, (255, 104, 146, 255), (255, 214, 90, 255), (196, 40, 92, 255), 6)
    return img


def p_badge():
    img, d = canvas(92, 90)
    star = lambda k: [((46 + k * (1 if i % 2 == 0 else .6) * math.sin(i * math.pi / 5)) * S, (48 - k * (1 if i % 2 == 0 else .6) * math.cos(i * math.pi / 5)) * S) for i in range(10)]
    for k, w, c in ((36, 14, (150, 84, 20, 255)), (36, 9, (255, 196, 56, 255)), (28, 8, (255, 222, 116, 255))):      # round corners
        p = star(k); d.polygon(p, fill=c); line(d, [(x / S, y / S) for x, y in p + p[:1]], w, c)
    curve(d, [(30, 30), (36, 22), (42, 17)], 3, 1.4, (255, 248, 214, 255))
    return img


def p_gift():
    img, d = canvas(48, 50)
    d.rounded_rectangle([5 * S, 22 * S, 43 * S, 47 * S], radius=3 * S, fill=(255, 122, 170, 255), outline=LINE, width=int(2 * S))
    d.rounded_rectangle([2 * S, 15 * S, 46 * S, 25 * S], radius=3 * S, fill=(255, 150, 190, 255), outline=LINE, width=int(2 * S))
    d.rectangle([20 * S, 16 * S, 28 * S, 46 * S], fill=(255, 214, 96, 255))
    for s in (-1, 1):
        ell(d, 24 + 8 * s, 9, 7.5, 5.5, fill=(255, 214, 96, 255), outline=LINE, width=1.8); ell(d, 24 + 8 * s, 9, 3, 1.8, fill=(214, 150, 40, 255))
    ell(d, 24, 13, 4, 3.6, fill=(255, 230, 140, 255), outline=LINE, width=1.4)
    return img


TRIM = {}
LOOKS = ("SATIN", "MINT", "FLORAL", "BEACH", "BROCADE", "AODAI", "HANFU", "SHANGHAI", "LACE", "BEAR", "RUFFLE", "PALM", "BRONZE", "ROSE", "NOIR") + NEW_LOOKS
OUTFITS = [("SANTA", w_santa), ("EARS", w_ears), ("SHADES", w_shades), ("FLOWERS", w_flowers), ("PHONES", w_phones),
           ("NONLA", w_nonla), ("WIZARD", w_wizard), ("WINGS", w_wings), ("CROWN", w_crown), ("BUNNY", w_bunny)] + [("N_" + n, lambda n=n: nug_look(n)) for n in LOOKS]


# ---- the icons in Settings ----
IW = (255, 255, 255, 255)


def icon(color, draw):
    """A coloured tile with a white sign on it."""
    def make():
        img, d = canvas(28, 28)
        d.rounded_rectangle([S, S, 27 * S - 1, 27 * S - 1], radius=8 * S, fill=color + (255,))
        d.rounded_rectangle([3 * S, 2 * S, 25 * S, 9 * S], radius=5 * S, fill=tuple(min(255, c + 22) for c in color) + (255,))
        draw(d, color + (255,))
        return img
    return make


def sign(draw):
    def make():
        img, d = canvas(28, 28)
        draw(d, (0, 0, 0, 0))
        return img
    return make


def i_heart(d, bg):
    for x in (10.2, 17.8):
        ell(d, x, 11.4, 4.6, 4.6, fill=IW)
    d.polygon([(6 * S, 13.4 * S), (22 * S, 13.4 * S), (14 * S, 22.4 * S)], fill=IW)


def i_who(d, bg):
    ell(d, 14, 10, 4.4, 4.6, fill=IW); d.pieslice([6 * S, 15.4 * S, 22 * S, 29 * S], 180, 360, fill=IW)


def i_wear(d, bg):
    d.polygon([(p * S, q * S) for p, q in ((10, 6), (12, 8.4), (16, 8.4), (18, 6), (19, 11), (17, 13.4), (22, 22), (6, 22), (11, 13.4), (9, 11))], fill=IW)


def i_photo(d, bg):
    d.rounded_rectangle([5.5 * S, 7 * S, 22.5 * S, 21 * S], radius=2.5 * S, outline=IW, width=int(2 * S))
    ell(d, 10.4, 11.6, 1.8, 1.8, fill=IW); d.polygon([(p * S, q * S) for p, q in ((7, 19.6), (12, 14.6), (14.4, 16.8), (17.4, 12.6), (21, 19.6))], fill=IW)


def i_known(d, bg):
    arc(d, 14, 11.6, 4, 5, 180, 360, 2.2, IW); d.rounded_rectangle([7.5 * S, 12 * S, 20.5 * S, 22 * S], radius=2.4 * S, fill=IW)
    ell(d, 14, 16, 1.6, 1.6, fill=bg); line(d, [(14, 16), (14, 19)], 1.6, bg)


def i_note(d, bg):
    ell(d, 9.6, 19, 3.2, 2.6, fill=IW); ell(d, 18.6, 17.4, 3.2, 2.6, fill=IW)
    line(d, [(11.8, 19), (11.8, 8.6)], 2, IW); line(d, [(20.8, 17.4), (20.8, 7)], 2, IW); line(d, [(11.8, 8.6), (20.8, 7)], 3.4, IW)


def i_radio(d, bg):
    line(d, [(9, 9.4), (18, 5)], 1.6, IW); d.rounded_rectangle([5 * S, 9.6 * S, 23 * S, 21.6 * S], radius=2.4 * S, fill=IW)
    ell(d, 10.4, 15.6, 3.2, 3.2, fill=bg); line(d, [(16, 13.4), (20.4, 13.4)], 1.7, bg); line(d, [(16, 17.6), (20.4, 17.6)], 1.7, bg)


def i_out(d, bg):
    arc(d, 14, 15, 7.4, 8, 180, 360, 2.2, IW)
    for x in (7.4, 20.6):
        d.rounded_rectangle([(x - 2.4) * S, 14.4 * S, (x + 2.4) * S, 21.6 * S], radius=2 * S, fill=IW)


def i_volume(d, bg):
    d.polygon([(p * S, q * S) for p, q in ((5.4, 11.4), (8.6, 11.4), (13, 7), (13, 21), (8.6, 16.6), (5.4, 16.6))], fill=IW)
    arc(d, 13.6, 14, 4, 4.4, 305, 415, 2, IW); arc(d, 13.6, 14, 8, 8, 305, 415, 2, IW)


def i_voice(d, bg):
    d.rounded_rectangle([10.8 * S, 5 * S, 17.2 * S, 16 * S], radius=3.2 * S, fill=IW)
    arc(d, 14, 13, 6.4, 5.6, 0, 180, 1.9, IW); line(d, [(14, 18.6), (14, 21.6)], 1.9, IW); line(d, [(10.6, 22), (17.4, 22)], 1.9, IW)


def i_alarm(d, bg):
    line(d, [(6.4, 9.6), (9.4, 6.6)], 2.4, IW); line(d, [(21.6, 9.6), (18.6, 6.6)], 2.4, IW)
    ell(d, 14, 15, 7.4, 7.4, fill=IW); line(d, [(14, 15), (14, 10.8)], 1.8, bg); line(d, [(14, 15), (17, 16.6)], 1.8, bg)


def i_steps(d, bg):
    for x, y in ((9.6, 16.4), (18.4, 10.6)):                 # two feet
        ell(d, x, y, 3.1, 4.4, fill=IW)
        ell(d, x, y + 6.6, 2.3, 1.9, fill=IW)


def i_game(d, bg):
    d.rounded_rectangle([4.4 * S, 9 * S, 23.6 * S, 20 * S], radius=5 * S, fill=IW)
    line(d, [(9.4, 12), (9.4, 17)], 1.9, bg); line(d, [(6.9, 14.5), (11.9, 14.5)], 1.9, bg); ell(d, 17, 16, 1.5, 1.5, fill=bg); ell(d, 20, 13, 1.5, 1.5, fill=bg)


def i_lights(d, bg):
    ell(d, 14, 11.6, 5.8, 5.8, fill=IW); d.rectangle([11.4 * S, 15 * S, 16.6 * S, 18.4 * S], fill=IW)
    line(d, [(11.6, 20), (16.4, 20)], 1.6, IW); line(d, [(12.6, 22.4), (15.4, 22.4)], 1.6, IW)


def i_language(d, bg):
    ell(d, 14, 14, 8, 8, outline=IW, width=1.9); ell(d, 14, 14, 3.6, 8, outline=IW, width=1.6); line(d, [(6.4, 14), (21.6, 14)], 1.6, IW)


def i_stats(d, bg):
    for x, h in ((8, 6), (14, 14), (20, 10)):
        d.rounded_rectangle([(x - 2.1) * S, (21.4 - h) * S, (x + 2.1) * S, 21.4 * S], radius=1.2 * S, fill=IW)


def i_off(d, bg):
    arc(d, 14, 15, 7, 7, 305, 595, 2.4, IW); line(d, [(14, 6.4), (14, 14)], 2.4, IW)


def i_star(d, bg):
    d.polygon([((14 + (9 if i % 2 == 0 else 4.2) * math.sin(i * math.pi / 5)) * S, (15 - (9 if i % 2 == 0 else 4.2) * math.cos(i * math.pi / 5)) * S) for i in range(10)], fill=IW)


def i_gear(d, bg):
    for k in range(8):
        a = k * math.pi / 4
        line(d, [(14 + 5 * math.cos(a), 14 + 5 * math.sin(a)), (14 + 8.4 * math.cos(a), 14 + 8.4 * math.sin(a))], 3.6, IW)
    ell(d, 14, 14, 6.4, 6.4, fill=IW); ell(d, 14, 14, 2.6, 2.6, fill=bg)


ICONS = [("WHO", icon((236, 84, 142), i_who)), ("WEAR", icon((176, 98, 220), i_wear)), ("PHOTO", icon((240, 128, 84), i_photo)), ("KNOWN", icon((110, 104, 224), i_known)),
         ("RADIO", icon((226, 72, 92), i_radio)), ("OUT", icon((70, 140, 226), i_out)), ("VOLUME", icon((38, 164, 156), i_volume)), ("VOICE", icon((224, 96, 60), i_voice)),
         ("ALARM", icon((232, 154, 36), i_alarm)), ("STEPS", icon((44, 150, 190), i_steps)), ("GAME", icon((58, 160, 88), i_game)), ("LIGHTS", icon((214, 166, 30), i_lights)),
         ("LANGUAGE", icon((60, 124, 214), i_language)), ("STATS", icon((86, 150, 110), i_stats)), ("OFF", icon((196, 52, 66), i_off)),
         ("TAB_PET", sign(i_heart)), ("TAB_SOUND", sign(i_note)), ("TAB_MORE", sign(i_star)), ("TAB_DEVICE", sign(i_gear))]


FACES = [("HAPPY", g_happy), ("BLINK", g_blink), ("HUNGRY", g_hungry), ("SULKY", g_sulky), ("SLEEPY", g_sleepy),
         ("ASLEEP", g_asleep), ("EAT", g_eat), ("CHEW", g_chew), ("LOVE", g_love), ("PLAY", g_play)]
art = [("FACE_" + n, shrink(sticker(f()))) for n, f in FACES]
art += [("NUG_" + n, shrink(f())) for n, f in (
    ("HAPPY", f_happy), ("BLINK", f_blink), ("HUNGRY", f_hungry), ("SULKY", f_sulky), ("SLEEPY", f_sleepy),
    ("ASLEEP", f_asleep), ("EAT", f_eat), ("CHEW", f_chew), ("LOVE", f_love), ("PLAY", f_play))]    # same order as FACES
worn = [("W_" + n, shrink(f())) for n, f in OUTFITS]
for i, (n, im) in enumerate(worn):                                     # no empty edges
    if n.startswith("W_N_"):
        box = im.getchannel("A").point(lambda v: 255 if v > 8 else 0).getbbox()
        TRIM[n[4:]] = box[0], box[1] - 14
        worn[i] = n, im.crop(box)
art += worn + [("GIFT", shrink(p_gift())), ("BADGE", shrink(p_badge()))]
art += [(n if n.startswith("TAB_") else "I_" + n, shrink(f())) for n, f in ICONS]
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
    ("PHOTO", "Ảnh", 60, 24, 18),
    ("GROUP", "Mục", 60, 24, 18), ("GOAL", "Mục tiêu", 60, 24, 18),
    ("RANDOM", "Bất kỳ", 60, 24, 18), ("UP", "Lên", 60, 24, 18), ("DOWN", "Xuống", 60, 24, 18), ("OPEN", "Mở", 60, 24, 18), ("CHANGE", "Đổi", 60, 24, 18), ("WEAR", "Mặc", 60, 24, 18), ("WORN", "Đã mặc", 60, 24, 18),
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
    "PHOTO": "Photo", "GROUP": "Group", "GOAL": "Goal", "RANDOM": "Random", "UP": "Up", "DOWN": "Down", "OPEN": "Open", "CHANGE": "Change", "WEAR": "Wear", "WORN": "Worn",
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


def pack_looks():
    """Her dresses: ten poses each, too big to store as they are. Every row on its own, so the screen can be
    drawn without room for a whole picture; rows that are the same are kept once.
    What most of them share, her face and hair, is one more of these at the end; the others say where to take it from there.
    A row is runs: 2 bits what, 6 bits how many (less one). 0 nothing (with 32 added: as in the shared one, up to 32),
    1 one colour, 2 colours, 3 colours then alphas."""
    from collections import Counter
    text, table, total, whole = [], [], 0, {}
    for l in LOOKS:
        pics = [shrink(sticker(dressed(l, f))) for _, f in FACES]
        w, h = pics[0].size
        all_ = Image.new("RGBA", (w, h * len(pics)))
        for i, im in enumerate(pics):
            all_.paste(im, (0, i * h))
        whole[l] = all_
    flat = [list(zip(*[iter(im.tobytes())] * 4)) for im in whole.values()]
    base = [Counter(p).most_common(1)[0][0] for p in zip(*flat)]
    shared = Image.new("RGBA", all_.size)
    shared.putdata(base)
    whole[None] = shared
    for l, all_ in whole.items():
        like = [l is not None and p == q and p[3] > 8 for p, q in zip(zip(*[iter(all_.tobytes())] * 4), base)]
        own = all_.copy()                                    # the palette is only for what is its own
        own.putdata([(0, 0, 0, 0) if s else p for p, s in zip(zip(*[iter(all_.tobytes())] * 4), like)])
        colors, at = palette(own)
        alpha = [(a + 8) // 17 for a in all_.getchannel("A").tobytes()]
        pool, seen, rows = bytearray(), {}, []
        for y in range(h * len(pics)):
            c, a, b, out, x = at[y * w:y * w + w], alpha[y * w:y * w + w], like[y * w:y * w + w], bytearray(), 0
            kind = lambda x: 0 if a[x] == 0 else 4 if b[x] else 2 if a[x] == 15 else 3
            same = lambda x: next((k for k in range(1, min(64, w - x)) if not (kind(x + k) == 2 and c[x + k] == c[x])), min(64, w - x))
            while x < w:
                k, n = kind(x), 1
                if k == 2 and same(x) >= 3:
                    n = same(x); out += bytes([64 | n - 1, c[x]])
                else:
                    while x + n < w and n < (64 if k in (2, 3) else 32) and kind(x + n) == k and not (k == 2 and same(x + n) >= 3):
                        n += 1
                    out.append(32 | n - 1 if k == 4 else k << 6 | n - 1)
                    if k in (2, 3): out += bytes(c[x:x + n])
                    if k == 3:
                        v = a[x:x + n] + [0]
                        out += bytes(v[i] | v[i + 1] << 4 for i in range(0, n, 2))
                x += n
            out = bytes(out)
            if out not in seen:
                seen[out] = len(pool); pool += out
            rows.append(seen[out])
        assert len(pool) < 65536 and (w, h) == (GW, GH), l
        total += len(pool) + 2 * len(rows)
        low = l.lower() if l else "shared"
        text.append(f"static const uint16_t {low}_p[] = {{{','.join(map(str, colors))}}};\nstatic const uint16_t {low}_r[] = {{{','.join(map(str, rows))}}};\nstatic const uint8_t {low}_d[] = {{{','.join(map(str, pool))}}};")
        table.append(f"    {{{low}_p, {low}_r, {low}_d}},")
    out = HERE / "display"
    (out / "looks.h").write_text("/* Generated by gen_art.py */\n#ifndef LOOKS_H\n#define LOOKS_H\n#include <stdint.h>\n"
        f"#define LOOK_W {GW}\n#define LOOK_H {GH}\nenum {{ " + ", ".join("LOOK_" + l for l in LOOKS) + ", LOOKS };\nenum { " + ", ".join(f"ON_NUG_{l}_X = {x}, ON_NUG_{l}_Y = {y}" for l, (x, y) in TRIM.items()) + " };\n"
        "typedef struct { const uint16_t *palette, *row; const uint8_t *data; } look_t;    /* row: LOOK_H for each pose, in the order of ART_FACE_ */\nextern const look_t looks[LOOKS + 1];      /* the last: what they share */\n#endif\n")
    (out / "looks.c").write_text('/* Generated by gen_art.py */\n#include "looks.h"\n' + "\n".join(text) + "\nconst look_t looks[LOOKS + 1] = {\n" + "\n".join(table) + "\n};\n")
    print("looks:", total, "bytes")


T = 4                                      # pixels each way


def tiles(w, h, at, alpha):
    """A picture in little squares, so any pixel can still be found at once. Empty ones cost nothing, solid
    ones need no alphas (bit 15 of where they are), and squares that are the same are kept once."""
    where, pool, seen = [], bytearray(), {}
    get = lambda x, y: (at[y * w + x], alpha[y * w + x]) if x < w and y < h else (0, 0)
    for y in range(0, h, T):
        for x in range(0, w, T):
            sq = [get(x + i, y + j) for j in range(T) for i in range(T)]
            if not any(a for _, a in sq):
                where.append(0xFFFF); continue
            solid = all(a == 15 for _, a in sq)
            b = bytes(c if a else 0 for c, a in sq) + (b"" if solid else bytes(sq[i][1] | sq[i + 1][1] << 4 for i in range(0, T * T, 2)))
            if (b, solid) not in seen:
                seen[b, solid] = len(pool) | (0x8000 if solid else 0); pool += b
            where.append(seen[b, solid])
    assert len(pool) < 0x7FFF
    return where, pool


pack_looks()
packed = 0
defs, table, enum = [], [], []
for name, im in art:
    px = [im.getpixel((x, y)) for y in range(im.height) for x in range(im.width)]
    alpha = [(p[3] + 8) // 17 for p in px]
    alpha += [0] * (len(alpha) % 2)
    a = ",".join(str(alpha[i] | alpha[i + 1] << 4) for i in range(0, len(alpha), 2))
    low = name.lower()
    letters = False
    if name.startswith("TAB_") or name in ("TITLE", "TITLE_EN", "TITLE_GOLD", "TITLE_GOLD_EN") or (name in ("PERCENT", "COLON", "SLASH", *(f"{k}{i}" for i in range(10) for k in "DN")) or name.startswith(("NOTE_", "L_", "E_"))):
        rgb, letters = "0, 0", True
        defs.append(f"static const uint8_t {low}_a[] = {{{a}}};")
        packed += len(alpha) // 2
    else:
        colors, at = palette(im)
        defs.append(f"static const uint16_t {low}_p[] = {{{','.join(map(str, colors))}}};")
        where, pool = tiles(im.width, im.height, at, alpha)
        defs.append(f"static const uint16_t {low}_t[] = {{{','.join(map(str, where))}}};")
        defs.append(f"static const uint8_t {low}_c[] = {{{','.join(map(str, pool))}}};")
        rgb = f"{low}_t, {low}_p"
        packed += 2 * len(where) + len(pool) + 2 * len(colors)
    table.append(f"    [ART_{name}] = {{{im.width}, {im.height}, {rgb}, {low}_{'a' if letters else 'c'}}},")
    enum.append(f"    ART_{name},")
out = HERE / "display"
(out / "art.h").write_text(
    "/* Generated by gen_art.py */\n#ifndef ART_H\n#define ART_H\n#include <stdint.h>\n"
    "typedef struct { uint16_t w, h; const uint16_t *tile, *palette; const uint8_t *data; } art_t; /* tile 0: one-colour text, data is its alphas; else see tiles() */\n"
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
print("art bytes:", packed)
