#!/usr/bin/env python3
"""Puts your own songs on the gift, to play without Wi-Fi.

    python3 load_songs.py songs_folder            or a few files, in the order they should play
    python3 load_songs.py --better files...       twice the quality, half the time
    python3 load_songs.py --check files...        only says whether they fit

Reads MP3, M4A, WAV, FLAC and the like, but not songs locked to a streaming subscription. About
25 minutes fit, or 13 with --better, and at most 31 songs. They replace the ones that are there now.
Needs av, numpy and pyserial, and the USB cable. Use only music you own."""
import pathlib, struct, sys, time, unicodedata, zlib
import av
import numpy as np

SECTOR, ROOM, MOST, TITLE = 4096, 0x800000 + 0x3F0000, 31, 120       # as in main/songs.c
KINDS = {".mp3", ".m4a", ".aac", ".wav", ".flac", ".ogg", ".opus", ".aif", ".aiff"}


def title(path, tags):
    tags = {k.lower(): v.strip() for k, v in tags.items()}
    t = " - ".join(x for x in (tags.get("artist"), tags.get("title")) if x) if tags.get("title") else path.stem
    t = " ".join(unicodedata.normalize("NFC", t).split())
    while len(t.encode()) >= TITLE:
        t = t[:-1]
    return t or "?"


def read(path):
    """(title, samples: both sides, 44100 Hz, as loud as the others)"""
    with av.open(str(path)) as f:
        if not f.streams.audio:
            raise ValueError("there is no sound in it")
        s, tags = f.streams.audio[0], {}
        tags.update(s.metadata); tags.update(f.metadata)
        r = av.AudioResampler("fltp", "stereo", 44100)
        parts = [o.to_ndarray() for x in f.decode(s) for o in r.resample(x)] + [o.to_ndarray() for o in r.resample(None)]
    x = np.concatenate(parts, axis=1)
    loud = np.sqrt(np.mean(x ** 2)) or 1
    x = x * min(4, 0.16 / loud)
    over = np.abs(x) > 0.7                                   # only the peaks are bent
    x[over] = np.sign(x[over]) * (0.7 + 0.29 * np.tanh((np.abs(x[over]) - 0.7) / 0.29))
    return title(path, tags), x.astype(np.float32)


def pack(x, better):
    """Bare MP3 frames, without the tags a file has."""
    c = av.CodecContext.create("libmp3lame", "w")
    c.sample_rate, c.layout, c.format, c.bit_rate = 44100, "stereo" if better else "mono", "fltp", 128000 if better else 64000
    c.open()
    x = np.ascontiguousarray(x if better else x.mean(axis=0, keepdims=True))
    out = []
    for i in range(0, x.shape[1], 1152):
        f = av.AudioFrame.from_ndarray(np.ascontiguousarray(x[:, i:i + 1152]), "fltp", c.layout.name)
        f.sample_rate, f.pts = 44100, i
        out += [bytes(p) for p in c.encode(f)]
    return b"".join(out + [bytes(p) for p in c.encode(None)])


def image(songs):
    """What goes into the flash: a sector that says what is there, then the songs."""
    at, rows, data = SECTOR, b"", b""
    for t, b in songs:
        rows += struct.pack(f"<II{TITLE}s", at + len(data), len(b), t.encode())
        data += b
    data += b"\xff" * (-len(data) % SECTOR)
    top = struct.pack("<III", 0x474E4F53, len(songs), SECTOR + len(data)) + rows.ljust(MOST * (8 + TITLE), b"\0")
    return (top + struct.pack("<I", zlib.crc32(top))).ljust(SECTOR, b"\xff") + data


def send(b):
    import serial
    from serial.tools import list_ports
    port = next((p.device for p in list_ports.comports() if (p.vid, p.pid) == (0x093C, 0x2054)), None)
    if not port:
        sys.exit("The gift isn't on USB.")
    with serial.Serial(port, 115200, timeout=0.05) as s:
        seen = b""

        def wait(word, seconds):
            nonlocal seen
            end = time.time() + seconds
            while time.time() < end:
                seen += s.read(max(1, s.in_waiting))
                *lines, seen = seen.split(b"\n")
                for line in lines:
                    if line.startswith((b"[songs] refused", b"[songs] failed")):
                        sys.exit("The gift said: " + line.decode(errors="replace").strip())
                    if line.strip() == word:
                        return
            sys.exit("The gift stopped answering. Unplug it, plug it in and try again.")

        s.write(b"\nRADIO 0\n")
        time.sleep(4)                                        # the radio needs a moment to let go
        s.write(b"SONGS PUT %d\n" % len(b))
        wait(b"[songs] ready", 5)
        for at in range(0, len(b), SECTOR):
            s.write(b[at:at + SECTOR])
            wait(b"[songs] got %d" % (at + SECTOR), 8)
            print(f"\r{(at + SECTOR) * 100 // len(b)} %", end="", flush=True)
        wait(b"[songs] stored %d" % struct.unpack_from("<I", b, 4)[0], 5)
        print("\nDone. They're under Radio, before the first station.")


def main(args):
    better, check = "--better" in args, "--check" in args
    paths = []
    for a in (pathlib.Path(a).expanduser() for a in args if a not in ("--better", "--check")):
        paths += sorted(p for p in a.iterdir() if p.suffix.lower() in KINDS and not p.name.startswith(".")) if a.is_dir() else [a]
    if not paths:
        sys.exit(__doc__)
    songs, left = [], ROOM - SECTOR
    for p in paths:
        try:
            t, x = read(p)
        except (av.error.FFmpegError, ValueError, OSError) as e:
            print(f"  skipped  {p.name}: {e}")
            continue
        size = int(x.shape[1] / 44100 * (16000 if better else 8000)) + 1000
        if size > left or len(songs) == MOST:
            print(f"  NO ROOM  {t}")
            continue
        songs.append((t, pack(x, better)))
        left -= len(songs[-1][1])
        print(f"  {x.shape[1] // 44100 // 60}:{x.shape[1] // 44100 % 60:02}  {t}")
    if not songs:
        sys.exit("Nothing to load.")
    b = image(songs)
    print(f"{len(songs)} songs, {len(b) / 1e6:.1f} of {ROOM / 1e6:.1f} MB")
    if not check:
        send(b)


if __name__ == "__main__":
    main(sys.argv[1:])
