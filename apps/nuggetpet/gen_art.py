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
    if SLEEVE:
        (a, b), (x, y) = pts[-2], pts[-1]
        long = math.hypot(x - a, y - b) or 1
        ux, uy = (x - a) / long, (y - b) / long
        wide = {"AODAI": 6.5, "HANFU": 10, "SHANGHAI": 9.5}[LOOK]
        for w, c in ((3.2, FUR_SHADE if LOOK == "SHANGHAI" else LINE), (0, SLEEVE)):
            curve(d, [pts[0], pts[1], (x - ux * 2, y - uy * 2)] if len(pts) > 2 else pts, 9 + w, wide * 2 + w, c)
        if LOOK == "SHANGHAI":                                         # tufts of fur
            for k in range(5):
                t = .2 + k * .19
                q = [(1 - t) ** 2 * p0 + 2 * t * (1 - t) * p1 + t * t * p2 for p0, p1, p2 in zip(pts[0], pts[1], (x, y))]
                line(d, [(q[0] - 3, q[1] - 2), (q[0] + 1, q[1] + 2.5)], 1.3, FUR_SHADE)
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
}


def dressed(look, picture):
    """The same picture, with one of the looks on."""
    global LOOK, SLEEVE, DRESS, DRESS_LIGHT, DRESS_DARK, GLOVE
    was = DRESS, DRESS_LIGHT, DRESS_DARK, GLOVE
    LOOK, (DRESS, DRESS_LIGHT, DRESS_DARK), GLOVE = look, CLOTH[look], SKIN
    SLEEVE = {'AODAI': CLOTH['AODAI'][0], 'HANFU': SAGE, 'SHANGHAI': WHITE_FUR}.get(look)
    img = picture()
    SLEEVE = None
    LOOK, (DRESS, DRESS_LIGHT, DRESS_DARK, GLOVE) = None, was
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


def look_behind(d):
    """Long loose hair instead of the bun, or something else."""
    if LOOK == "LACE":                                                 # the veil
        for w, c in ((5, (186, 180, 206, 255)), (0, (226, 224, 240, 255))):
            for s in (-1, 1):
                curve(d, [(68 + 14 * s, 14), (68 + 48 * s, 18), (68 + 42 * s, 84), (68 + 51 * s, 121)], 18 + w, 11 + w, c)
                curve(d, [(68 + 40 * s, 50), (68 + 44 * s, 90), (68 + 45 * s, 120)], 1.6, 1.2, (250, 249, 255, 255)) if not w else None
    if LOOK == "SHANGHAI":
        ell(d, 90, 14, 15, 11, fill=HAIR); ell(d, 74, 11, 14, 9, fill=HAIR)
        arc(d, 90, 14, 9, 6, 190, 330, 1.8, HAIR_LIGHT)
        return
    if LOOK == "HANFU":                                                # hair up in a wide crown
        ell(d, 68, 13, 22, 12, fill=HAIR); arc(d, 68, 14, 14, 7, 200, 340, 1.8, HAIR_LIGHT)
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


def look_dress(d):
    """What is different from the princess dress: straps, sleeves and patterns."""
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
    if LOOK in ("SATIN", "MINT"):
        fluffy_ears(d)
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
        line(d, [(42, 25), (94, 25)], 2.4, (24, 20, 32, 255))          # sunglasses, pushed up
        for x in (56, 80):
            d.rounded_rectangle([(x - 11) * S, 17 * S, (x + 11) * S, 31 * S], radius=5 * S, fill=(30, 24, 36, 255), outline=(120, 104, 140, 255), width=int(S))
            line(d, [(x - 6, 27), (x - 2, 20)], 2.4, (104, 94, 130, 255))
        petals(d, 32, 34, 12, (255, 104, 146, 255), (255, 214, 90, 255), (196, 40, 92, 255), 6)


def look_bag(d, pose):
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
    poly(d, [(56, 100), (46, 108), (39, 116)] + hem + [(97, 116), (90, 108), (80, 100)], DRESS, 2)
    for a, b in (((62, 104), (55, 115)), ((68, 104), (68, 116)), ((74, 104), (81, 115))):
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
    if LOOK:
        look_top(d)
        look_bag(d, pose)
    else:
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
        if not LOOK:
            wand(d, 112, 72, .35)
        hand(d, 24, 72, [(23, 80), (31, 77)]); hand(d, 112, 72)
        if LOOK:
            line(d, [(105, 77), (113, 80)], 3, AMBER)
    elif pose == "down":
        if not LOOK:
            wand(d, 29, 90, -.4)
        hand(d, 29, 90); hand(d, 102, 109, [(96, 104), (103, 101)])
        if LOOK:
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


def w_wings():
    img, d = canvas(172, 78)
    feathers = (((12, 46), (42, 0), (76, 9), 19), ((12, 50), (46, 18), (80, 27), 17), ((12, 54), (44, 38), (72, 45), 15), ((12, 58), (36, 54), (56, 62), 13), ((12, 62), (26, 66), (38, 72), 9))
    for s in (-1, 1):
        X = lambda v: 86 + v * s
        for big, col in ((3, (168, 150, 214, 255)), (0, (252, 250, 255, 255))):
            for a, b, c, w in feathers:
                curve(d, [(X(a[0]), a[1]), (X(b[0]), b[1]), (X(c[0]), c[1])], w + big, w * .55 + big, col)
        for a, b, c, w in feathers[:4]:
            curve(d, [(X(a[0] + 8), a[1] + w * .3), (X(b[0]), b[1] + w * .5), (X(c[0] - 5), c[1] + w * .2)], 1.3, .8, (200, 188, 232, 255))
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


def nug_look(look):
    """The nugget has no dresses, but it has the ears, the flower and the bags."""
    img, d = canvas(136, 130)                                          # 14 taller than the nugget
    if look in ("SATIN", "MINT"):
        fluffy_ears(d, 38, 100, 9, 28)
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
LOOKS = ("SATIN", "MINT", "FLORAL", "BEACH", "BROCADE", "AODAI", "HANFU", "SHANGHAI", "LACE")
OUTFITS = [("SANTA", w_santa), ("EARS", w_ears), ("SHADES", w_shades), ("FLOWERS", w_flowers), ("PHONES", w_phones),
           ("NONLA", w_nonla), ("WIZARD", w_wizard), ("WINGS", w_wings), ("CROWN", w_crown)] + [("N_" + n, lambda n=n: nug_look(n)) for n in LOOKS]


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


ICONS = [("WHO", icon((236, 84, 142), i_who)), ("WEAR", icon((176, 98, 220), i_wear)), ("KNOWN", icon((110, 104, 224), i_known)),
         ("RADIO", icon((226, 72, 92), i_radio)), ("OUT", icon((70, 140, 226), i_out)), ("VOLUME", icon((38, 164, 156), i_volume)), ("VOICE", icon((224, 96, 60), i_voice)),
         ("ALARM", icon((232, 154, 36), i_alarm)), ("GAME", icon((58, 160, 88), i_game)), ("LIGHTS", icon((214, 166, 30), i_lights)),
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
    ("GROUP", "Mục", 60, 24, 18),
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
    "GROUP": "Group", "RANDOM": "Random", "UP": "Up", "DOWN": "Down", "OPEN": "Open", "CHANGE": "Change",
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
    A row is runs: 2 bits what, 6 bits how many (less one). 0 nothing, 1 one colour, 2 colours, 3 colours then alphas."""
    text, table, total = [], [], 0
    for l in LOOKS:
        pics = [shrink(sticker(dressed(l, f))) for _, f in FACES]
        w, h = pics[0].size
        all_ = Image.new("RGBA", (w, h * len(pics)))
        for i, im in enumerate(pics):
            all_.paste(im, (0, i * h))
        colors, at = palette(all_)
        alpha = [(a + 8) // 17 for a in all_.getchannel("A").tobytes()]
        pool, seen, rows = bytearray(), {}, []
        for y in range(h * len(pics)):
            c, a, out, x = at[y * w:y * w + w], alpha[y * w:y * w + w], bytearray(), 0
            kind = lambda x: 0 if a[x] == 0 else 2 if a[x] == 15 else 3
            same = lambda x: next((k for k in range(1, min(64, w - x)) if not (a[x + k] == 15 and c[x + k] == c[x])), min(64, w - x))
            while x < w:
                k, n = kind(x), 1
                if k == 2 and same(x) >= 3:
                    n = same(x); out += bytes([64 | n - 1, c[x]])
                else:
                    while x + n < w and n < 64 and kind(x + n) == k and not (k == 2 and same(x + n) >= 3):
                        n += 1
                    out.append(k << 6 | n - 1)
                    if k: out += bytes(c[x:x + n])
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
        low = l.lower()
        text.append(f"static const uint16_t {low}_p[] = {{{','.join(map(str, colors))}}};\nstatic const uint16_t {low}_r[] = {{{','.join(map(str, rows))}}};\nstatic const uint8_t {low}_d[] = {{{','.join(map(str, pool))}}};")
        table.append(f"    {{{low}_p, {low}_r, {low}_d}},")
    out = HERE / "display"
    (out / "looks.h").write_text("/* Generated by gen_art.py */\n#ifndef LOOKS_H\n#define LOOKS_H\n#include <stdint.h>\n"
        f"#define LOOK_W {GW}\n#define LOOK_H {GH}\nenum {{ " + ", ".join("LOOK_" + l for l in LOOKS) + ", LOOKS };\nenum { " + ", ".join(f"ON_NUG_{l}_X = {x}, ON_NUG_{l}_Y = {y}" for l, (x, y) in TRIM.items()) + " };\n"
        "typedef struct { const uint16_t *palette, *row; const uint8_t *data; } look_t;    /* row: LOOK_H for each pose, in the order of ART_FACE_ */\nextern const look_t looks[LOOKS];\n#endif\n")
    (out / "looks.c").write_text('/* Generated by gen_art.py */\n#include "looks.h"\n' + "\n".join(text) + "\nconst look_t looks[LOOKS] = {\n" + "\n".join(table) + "\n};\n")
    print("looks:", total, "bytes")


pack_looks()
defs, table, enum = [], [], []
for name, im in art:
    px = [im.getpixel((x, y)) for y in range(im.height) for x in range(im.width)]
    alpha = [(p[3] + 8) // 17 for p in px]
    alpha += [0] * (len(alpha) % 2)
    a = ",".join(str(alpha[i] | alpha[i + 1] << 4) for i in range(0, len(alpha), 2))
    low = name.lower()
    defs.append(f"static const uint8_t {low}_a[] = {{{a}}};")
    if name.startswith("TAB_") or name in ("TITLE", "TITLE_EN", "TITLE_GOLD", "TITLE_GOLD_EN") or (name in ("PERCENT", "COLON", "SLASH", *(f"{k}{i}" for i in range(10) for k in "DN")) or name.startswith(("NOTE_", "L_", "E_"))):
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
print("art bytes:", sum(i.width * i.height // 2 for _, i in art) + sum(i.width * i.height + 512 for n, i in art if n.startswith(("FACE", "NUG", "CHIBI", "W_"))))
