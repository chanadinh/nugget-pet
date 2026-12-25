#!/usr/bin/env python3
"""Your own photos for the album, whole and unedited, only made small enough for the screen.

    pip install pillow av
    python3 gen_photos.py

Put .jpg files in photos/, and short .mp4 films in films/ if you like. "beach.jpg" is just a photo; one whose
name ends in a dash and an outfit, like "7-satin.jpg", is also the picture behind that outfit's Photo button.
They stay on your computer: Git ignores photos/, films/ and display/photos.*

Kept as JPEG: only the picture's own data, since all of them share the same tables. display/jpeg.c reads them."""
import io, pathlib, re, struct, sys
from PIL import Image, ImageOps
HERE = pathlib.Path(__file__).parent
QUALITY = 80
FILM_QUALITY, FILM_RATE, FILM_SOUND = 55, 12, 12000                    # pictures and sound samples a second
LONG = {}                                                              # name: (10, 200, 42) for long ones: pictures a second, most dots across, quality
ZIGZAG = sorted(range(64), key=lambda i: (i // 8 + i % 8, i // 8 if (i // 8 + i % 8) % 2 else i % 8))
defs, table, shared, total = [], [], None, 0
def packed(im, quality):
    """Its size, tables and data."""
    b = io.BytesIO()
    im.save(b, "JPEG", quality=quality, subsampling="4:2:0", optimize=False)
    b, at, quant, huff = b.getvalue(), 2, {}, {}
    while True:
        kind, size = b[at + 1], struct.unpack(">H", b[at + 2:at + 4])[0]
        body = b[at + 4:at + 2 + size]
        at += 2 + size
        while kind == 0xDB and body:
            assert body[0] < 16
            quant[body[0]], body = body[1:65], body[65:]
        while kind == 0xC4 and body:
            n = sum(body[1:17])
            huff[body[0]], body = (body[1:17], body[17:17 + n]), body[17 + n:]
        assert kind not in (0xC2, 0xDD)
        if kind == 0xDA:
            return b[at:-2], quant, huff


def tokens(data, huff, w, h):
    """The code symbols and the plain bits behind each: (table, symbol, bits, how many)."""
    look = {}
    for k, (count, value) in huff.items():
        t, code, at = [None] * 65536, 0, 0
        for n in range(16):
            for _ in range(count[n]):
                lo = code << (15 - n)
                t[lo:lo + (1 << (15 - n))] = [(n + 1, value[at])] * (1 << (15 - n))
                code, at = code + 1, at + 1
            code <<= 1
        look[k] = t
    data = data.replace(b"\xff\x00", b"\xff")
    all_, size, at, out = int.from_bytes(data + b"\xff" * 8, "big"), len(data) * 8 + 64, 0, []
    raw = data + b"\xff" * 8
    def peek(n):
        b = at >> 3
        return (int.from_bytes(raw[b:b + 5], "big") >> (40 - (at & 7) - n)) & ((1 << n) - 1)
    for _ in range(((w + 15) // 16) * ((h + 15) // 16)):
        for color in (0, 0, 0, 0, 1, 1):
            k = 0
            while k < 64:
                t = color | (0x10 if k else 0)
                n, s = look[t][peek(16)]
                at += n
                more = s & 15
                out.append((t, s, peek(more) if more else 0, more))
                at += more
                if not k: k = 1
                elif not more and s != 0xF0: break
                else: k += (s >> 4) + 1
    assert len(data) * 8 - 8 < at <= len(data) * 8
    return out


def best(many):
    """The shortest codes for how often each symbol comes, at most 16 bits (the way of the JPEG standard)."""
    freq, size, other = dict(many) | {256: 1}, {}, {}
    names = list(freq)
    size, other = dict.fromkeys(names, 0), dict.fromkeys(names)
    while len(freq) > 1:
        a = min(freq, key=lambda s: (freq[s], -s))
        n = freq.pop(a)
        b = min(freq, key=lambda s: (freq[s], -s))
        freq[a] = n + freq.pop(b)
        for start, tail in ((a, b), (b, None)):
            s = start
            while s is not None:
                size[s] += 1
                if other[s] is None:
                    other[s] = tail
                    break
                s = other[s]
    count = [0] * 64
    for s in names: count[size[s]] += 1
    for i in range(63, 16, -1):
        while count[i]:
            j = i - 2
            while not count[j]: j -= 1
            count[i] -= 2; count[i - 1] += 1; count[j + 1] += 2; count[j] -= 1
    i = 16
    while not count[i]: i -= 1
    count[i] -= 1
    return bytes(count[1:17]), bytes(sorted(many, key=lambda s: (size[s], s)))


def codes_for(lists):
    many = {0: {}, 1: {}, 0x10: {}, 0x11: {}}
    for one in lists:
        for t, s, _, _ in one: many[t][s] = many[t].get(s, 0) + 1
    return {t: best(m) for t, m in many.items()}


def written(one, huff):
    code = {}
    for t, (count, value) in huff.items():
        c = at = 0
        for n in range(16):
            for _ in range(count[n]): code[t, value[at]] = (c, n + 1); c += 1; at += 1
            c <<= 1
    out, hold, have = bytearray(), 0, 0
    for t, s, b, n in one:
        c, m = code[t, s]
        hold, have = hold << (m + n) | c << n | b, have + m + n
        while have >= 8:
            have -= 8
            v = hold >> have
            out.append(v)
            if v == 255: out.append(0)
            hold &= (1 << have) - 1
    if have:
        v = (hold << (8 - have) | (1 << (8 - have)) - 1) & 255
        out.append(v)
        if v == 255: out.append(0)
    return bytes(out)


LOOKS = set(re.findall(r"OUTFIT_(\w+)", (HERE / "display/pet.h").read_text()))


def look_of(f):
    end = f.stem.split("-")[-1].upper()
    return "OUTFIT_" + (end if "-" in f.stem and end in LOOKS else "NONE")


def in_order(f):
    """1, 2, 10 and not 1, 10, 2."""
    return [(0, int(p), "") if p.isdigit() else (1, 0, p) for p in re.split(r"(\d+)", f.name.lower()) if p]


PICTURES = sorted((f for f in (HERE / "photos").glob("*") if f.suffix.lower() in (".jpg", ".jpeg")), key=in_order)
if not PICTURES:
    sys.exit("no .jpg files in photos/")

saved, kept = 0, []
for i, f in enumerate(PICTURES):
    im = ImageOps.exif_transpose(Image.open(f)).convert("RGB")
    im.thumbnail((320, 240) if im.width > im.height else (240, 320), Image.LANCZOS)
    data, quant, huff = packed(im, QUALITY)
    saved += len(data)
    assert shared in (None, (quant, huff)) and set(huff) == {0, 1, 0x10, 0x11}
    shared = quant, huff
    kept.append(tokens(data, huff, im.width, im.height))
    table.append(f"    {{{im.width}, {im.height}, {look_of(f)}, sizeof c{i}, c{i}, 0}},")
quant, huff = shared
own = codes_for(kept)
for i, one in enumerate(kept):
    data = written(one, own)
    total += len(data)
    defs.append(f"static const uint8_t c{i}[] = {{{','.join(map(str, data))}}};")
print("photos", saved, "->", total, "bytes")
reels = []
nums = lambda v: "{" + ",".join(map(str, v)) + "}"
films, rough = [], None
for i, f in enumerate(sorted((HERE / "films").glob("*.mp4"))):         # moving ones, with sound
    import av
    box = av.open(str(f))
    rate, wide, quality = LONG.get(f.stem, (FILM_RATE, 320, FILM_QUALITY))
    rough = None
    each = round(box.streams.video[0].average_rate / rate)
    sound, tune, reel = av.AudioResampler("s16", "mono", FILM_SOUND), b"", []
    for k, im in enumerate(box.decode(box.streams.video[0])):
        if k % each:
            continue
        im = im.to_image()
        im.thumbnail((wide, min(wide, 240)), Image.LANCZOS)
        size = im.size
        d, q, h = packed(im, quality)
        assert h == huff
        assert rough in (None, (q[0], q[1]))
        rough = q[0], q[1]
        saved += len(d)
        reel.append(tokens(d, h, im.width, im.height))
    if box.streams.audio:
        box.seek(0)
        for a in box.decode(audio=0):
            tune += b"".join(bytes(r.planes[0])[:r.samples * 2] for r in sound.resample(a))
        tune += b"".join(bytes(r.planes[0])[:r.samples * 2] for r in sound.resample(None))
    tune = [v[0] for v in struct.iter_unpack("<h", tune)][:len(reel) * FILM_SOUND // rate]
    most = max(map(abs, tune), default=0) or 1
    tune = [v * 126 // most + 128 for v in tune]                       # 8 bits are enough for the small speaker
    reels.append((f, size, rate, tune, reel, rough))
film_huff = codes_for([one for r in reels for one in r[4]]) if reels else huff
for i, (f, size, rate, tune, reel, rough) in enumerate(reels):
    data, at = b"", [0]
    for one in reel:
        data += written(one, film_huff)
        at.append(len(data))
    total += len(data) + len(tune)
    defs += [f"static const uint8_t f{i}[] = {nums(data)};", f"static const uint32_t a{i}[] = {nums(at)};", f"static const uint8_t t{i}[] = {nums(tune or [0])};"]
    films.append(f"    {{{len(at) - 1}, {len(tune)}, a{i}, f{i}, t{i}, {rate}, {{{nums(rough[0])}, {nums(rough[1])}}}}},")
    table.append(f"    {{{size[0]}, {size[1]}, {look_of(f)}, {at[1]}, f{i}, {i + 1}}},")
    print("film", f.name, size, len(at) - 1, "frames,", len(data), "bytes, sound", len(tune))
code_table = lambda huff: "\n".join(f"    {{{nums(huff[k][0])}, {nums(huff[k][1])}}}," for k in (0, 0x10, 1, 0x11)) + "\n};\n"
tables = (f"const uint8_t jpeg_quant[2][64] = {{{nums(quant[0])}, {nums(quant[1])}}};\n"
          f"const uint8_t jpeg_zigzag[64] = {nums(ZIGZAG)};\nconst jpeg_code_t jpeg_code[4] = {{    /* Y DC, Y AC, colour DC, colour AC */\n"
          + code_table(own) + "const jpeg_code_t film_code[4] = {\n" + code_table(film_huff))
(HERE / "display/photos.h").write_text("/* Made by gen_photos.py. Private: Git ignores it. */\n#ifndef PHOTOS_H\n#define PHOTOS_H\n#include <stdint.h>\n#include \"jpeg.h\"\n"
    f"#define PHOTOS {len(table)}\n#define FILM_SOUND {FILM_SOUND}u\ntypedef struct {{ uint16_t w, h; uint8_t look; uint32_t size; const uint8_t *data; uint8_t film; }} photo_t;    /* film: 0, or which one + 1; then this is its first picture */\n"
    f"typedef struct {{ uint32_t frames, samples; const uint32_t *at; const uint8_t *data; const uint8_t *sound; uint8_t rate, quant[2][64]; }} film_t;    /* rate: pictures a second */\nextern const film_t films[];\nextern const jpeg_code_t film_code[4];\nextern const photo_t photos[PHOTOS];\n#endif\n")
(HERE / "display/photos.c").write_text('/* Made by gen_photos.py. Private: Git ignores it. */\n#include "photos.h"\n#include "jpeg.h"\n#include "pet.h"\n' + tables + "\n".join(defs) + "\nconst photo_t photos[PHOTOS] = {\n" + "\n".join(table) + "\n};\nconst film_t films[] = {\n" + "\n".join(films or ["    {0}"]) + "\n};\n")
print(len(table), "photos,", total, "bytes")
