#!/usr/bin/env python3
import os, sys
for name, start in zip(sys.argv[1::2], sys.argv[2::2]):
    end = os.path.getsize(name) + int(start, 0)
    print(f"{os.path.basename(name)}: {(0x400000 - end) // 1024} KB left before 4 MB")
    if end > 0x400000:
        sys.exit("too big: it would run into the recordings or songs")
