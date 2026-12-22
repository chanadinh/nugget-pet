#!/usr/bin/env python3
"""MicroPython's start-up program for the Bottlenose as C: writes starter_image.c.

    python3 gen_starter.py ../module/micropython-bootloader.bin
"""
import pathlib
import sys

data = pathlib.Path(sys.argv[1]).read_bytes()
assert data[0] == 0xE9, "not an ESP32 image"
body = ",\n    ".join(",".join(map(str, data[i:i + 24])) for i in range(0, len(data), 24))
(pathlib.Path(__file__).parent / "starter_image.c").write_text(
    f'/* Made by gen_starter.py from the MicroPython bootloader (ESP32_GENERIC_C6 v1.28.0). */\n#include "starter.h"\n'
    f"const uint8_t starter_image[] = {{\n    {body}\n}};\nconst size_t starter_image_size = sizeof starter_image;\n")
print(len(data), "bytes")
