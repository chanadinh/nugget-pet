#!/usr/bin/env python3
"""Sets the gift's clock to this computer's time. Needs pyserial and the USB cable."""
import datetime
import sys
import time

import serial
from serial.tools import list_ports

port = next((p.device for p in list_ports.comports() if (p.vid, p.pid) == (0x093C, 0x2055)), None)
if not port:
    sys.exit("The gift isn't on USB.")
with serial.Serial(port, 115200, timeout=0.2) as s:
    now = datetime.datetime.now()
    time.sleep(1 - now.microsecond / 1e6)          # start on a whole second
    now = datetime.datetime.now()
    for c in now.strftime("@%y%m%d%H%M%S") + str(now.isoweekday()):
        s.write(c.encode())
    end, text = time.time() + 12, b""
    while time.time() < end and b"[clock] ok 1" not in text.split(b"[clock] set")[-1]:
        text += s.read(500)
for line in text.decode(errors="replace").splitlines():
    if line.startswith("[clock]"):
        print(line)
print("Computer:", datetime.datetime.now().strftime("%Y-%m-%d %H:%M:%S"))
