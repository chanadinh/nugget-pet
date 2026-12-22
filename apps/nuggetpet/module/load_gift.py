"""Put gift/main.py and gift/page.html on the Wi-Fi module, which must already hold MicroPython
(see README). The gift is plugged in by its USB cable.
Needs a Python with esptool 5, for a module that is waiting in its loading mode.
The network's password on the module is kept.
"""
import contextlib, hashlib, io, pathlib, sys, time
import serial
from serial.tools import list_ports

HERE = pathlib.Path(__file__).resolve().parent
BOOT = HERE / "micropython-bootloader.bin"        # see README


def port():
    return next(p.device for p in list_ports.comports() if p.vid == 0x093C and p.pid == 0x2054)


def raw(s):
    """The console, ready for programs; False when nobody answers."""
    s.write(b"\r\n@Q\r\n"); time.sleep(1.2)
    s.write(b"\x03\x03\r\x02"); time.sleep(.4); s.read(9000)
    s.write(b"\x01"); time.sleep(.5)
    return b"raw REPL" in s.read(9000)


def console():
    s = serial.Serial(port(), 115200, timeout=.2, write_timeout=5)
    s.write(b"\nBRIDGE\n"); time.sleep(.6)
    if raw(s):
        return s
    s.close()
    from esptool.cmds import attach_flash, load_ram
    from esptool.targets import ESP32C6ROM
    with contextlib.redirect_stdout(io.StringIO()):
        e = ESP32C6ROM(port(), 115200); e.connect("no-reset", attempts=5)
        attach_flash(e); load_ram(e, str(BOOT)); e._port.close()
    time.sleep(4)
    s = serial.Serial(port(), 115200, timeout=.2, write_timeout=5)
    return s if raw(s) else sys.exit("The module doesn't answer.")


def ask(s, text, wait=15):
    b = text.encode()
    for i in range(0, len(b), 64):
        s.write(b[i:i + 64]); time.sleep(.007)
    s.write(b"\x04")
    end, got = time.time() + wait, b""
    while got.count(b"\x04") < 2 and time.time() < end:
        got += s.read(500)
    if b"Traceback" in got or got.count(b"\x04") < 2:
        sys.exit("The module said: " + got.decode(errors="replace"))
    return got.decode(errors="replace").split("\x04")[0].removeprefix("OK").removeprefix(">OK").strip()


if __name__ == "__main__":
    s = console()
    ask(s, "import binascii,hashlib,os,machine,gc")
    for name in ("page.html", "main.py"):
        data = (HERE / "gift" / name).read_bytes()
        ask(s, "f=open('/new','wb')")
        for i in range(0, len(data), 1024):
            ask(s, "n=f.write(binascii.unhexlify('%s'))" % data[i:i + 1024].hex())
        ask(s, "f.close()")
        if ask(s, "print(binascii.hexlify(hashlib.sha256(open('/new','rb').read()).digest()).decode())") != hashlib.sha256(data).hexdigest():
            sys.exit(name + " arrived damaged; nothing was changed. Run this again.")
        if name.endswith(".py"):
            ask(s, "gc.collect()\nc=compile(open('/new').read(),'main.py','exec')\ndel c")
        ask(s, "os.rename('/new','/%s')" % name)
        print(name, len(data), "bytes, checked")
    print("on the module:", ask(s, "print(os.listdir('/'))"))
    s.write(b"machine.reset()\n\x04"); time.sleep(.5)
    s.baudrate = 4800; time.sleep(.5)              # the main processor takes over again
    s.close()
