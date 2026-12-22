#!/usr/bin/env python3
"""Puts an original Game Boy game you own on the gift: load_game.py <file.gb>
Needs pyserial and the USB cable. It replaces the game that is there now."""
import struct
import sys
import time
import zlib

import serial
from serial.tools import list_ports

if len(sys.argv) != 2:
    sys.exit(__doc__)
rom = open(sys.argv[1], "rb").read()
if not 0x8000 <= len(rom) <= 0x200000 or len(rom) % 0x4000 or len(rom) != 0x8000 << min(rom[0x148], 8):
    sys.exit("This isn't a whole Game Boy game of at most 2 MB.")
if (-sum(rom[0x134:0x14D]) - 25) & 0xFF != rom[0x14D]:
    sys.exit("The file's header is damaged.")
if rom[0x143] == 0xC0:
    sys.exit("This one needs a Game Boy Color, which the gift can't imitate.")
if rom[0x149] not in (0, 1, 2, 3):
    sys.exit("This game's save memory is too big for the gift.")
port = next((p.device for p in list_ports.comports() if (p.vid, p.pid) == (0x093C, 0x2055)), None)
if not port:
    sys.exit("The gift isn't on USB.")

with serial.Serial(port, 115200, timeout=0.05) as s:
    seen = b""

    def wait(word, seconds):
        global seen
        end = time.time() + seconds
        while time.time() < end:
            seen += s.read(max(1, s.in_waiting))
            *lines, seen = seen.split(b"\n")
            for line in lines:
                if line.startswith(b"[game] refused"):
                    sys.exit("The gift said: " + line.decode(errors="replace").strip())
                if line.startswith(word):
                    return line.decode(errors="replace").strip()
        sys.exit("The gift stopped answering. Go to its main screen and try again.")

    s.write(b"\x02")
    wait(b"[game] ready", 5)
    s.write(struct.pack("<III", len(rom), zlib.crc32(rom), len(rom) ^ 0xFFFFFFFF))
    wait(b"[game] go", 5)
    began = time.time()
    for at in range(0, len(rom), 4096):
        s.write(rom[at:at + 4096])
        wait(b"[game] got", 5)
        print(f"\r{(at + 4096) * 100 // len(rom)} %", end="", flush=True)
    print(f"\n{wait(b'[game] stored', 10)} in {time.time() - began:.0f} s")
