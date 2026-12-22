"""Choose the password of the gift's own Wi-Fi network, "Nugget".

Run it in Terminal with the gift plugged in. What you type is hidden, goes only
down the USB cable, and is not saved on this Mac.

    python3 wifi_password.py
"""
import getpass, sys, time
import serial
from serial.tools import list_ports


def main():
    port = next((p.device for p in list_ports.comports() if p.vid == 0x093C and p.pid == 0x2054), None)
    if not port:
        sys.exit("I can't see the gift. Plug it in with its USB cable and try again.")
    try:
        s = serial.Serial(port, 115200, timeout=0.1)
    except serial.SerialException:
        sys.exit("Something else is using the gift's USB port. Close it and try again.")

    def wait(text, seconds):
        end, got = time.time() + seconds, ""
        while time.time() < end:
            got += s.read(2000).decode("utf-8", "replace")
            if any(t in got for t in text):
                return got
        return ""

    print("Looking for the Wi-Fi module...")
    for _ in range(12):
        s.write(b"\nSTATUS\n")
        if wait(["status: module 1"], 2):
            break
    else:
        sys.exit("The gift is here, but its Wi-Fi module isn't answering.")
    print('\nChoose a password for the network "Nugget".')
    print("8 to 63 characters: plain letters, numbers and symbols, no spaces or accents.\n")
    while True:
        word = getpass.getpass("Password (hidden while you type): ")
        if not (8 <= len(word) <= 63 and all(32 < ord(c) < 127 for c in word)):
            print("That one won't work. 8 to 63 characters, no spaces or accents.")
        elif getpass.getpass("The same again: ") != word:
            print("Those two were different. Try again.")
        else:
            break
    s.write(b"PASSWORD " + word.encode().hex().encode() + b"\n")
    if "@W ok" in wait(["@W ok", "@W bad"], 8):
        print('\nDone. The network "Nugget" is on. The page is at http://192.168.4.1')
    else:
        print("\nThe gift didn't confirm. Try again.")


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        print("\nStopped.")
