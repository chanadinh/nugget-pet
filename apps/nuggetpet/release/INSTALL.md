# Installing Nugget pet

> **Tested on our own FREE-WILi OG.** What runs there is the gift version: nearly the same code, plus its private voice, so not this exact file. Not yet tried for real: the learned battery run, switching off when empty, the secret sentence, headphones, songs without Wi-Fi, switching between several Wi-Fi networks, and setting the clock or the city from a phone. Back your board up first.

For the **FREE-WILi OG** only. This replaces the firmware the board came with.

You need a computer with Python 3, [picotool](https://github.com/raspberrypi/picotool) for the backup, and:

```bash
python3 -m pip install pyserial esptool
```

## 1. Back up what's on the board

Do one chip at a time, never both together. Keep the files private.

```bash
python3 tools/fw.py bootsel --cpu display
picotool save -a display-original.bin
picotool reboot
```

Wait for the board to come back, then:

```bash
python3 tools/fw.py bootsel --cpu main
picotool save -a main-original.bin
picotool reboot
```

If `bootsel` can't find a chip, stop and use the maker's own instructions for loading mode. We haven't tested putting these backups back.

## 2. The display bootloader, once per board

```bash
python3 tools/fw.py bootsel --cpu display
```

A drive called `RPI-RP2` appears. Copy **`display_bootloader.uf2`** to it, and nothing else.

## 3. The firmware

```bash
python3 tools/fw.py flash nuggetpet --uf2 nuggetpet_main.uf2
```

The main chip installs the display's program by itself. Leave the board plugged in for a minute or two, until the pet appears. If the command stops partway, main is already in loading mode: run `picotool load -v -x nuggetpet_main.uf2`.

## 4. The Wi-Fi module (for the phone page and radio)

This also replaces the module's own firmware, so save that first, through the module's own USB port:

```bash
esptool read-flash 0 0x400000 module-original.bin
```

Get MicroPython **v1.28.0** for `ESP32_GENERIC_C6` from [micropython.org](https://micropython.org/download/ESP32_GENERIC_C6/), then:

```bash
esptool write-flash 0x0 ESP32_GENERIC_C6.bin
```

Plug the module back into the board, connect the board, and from the `module` folder:

```bash
head -c 18560 ESP32_GENERIC_C6.bin > micropython-bootloader.bin
python3 load_gift.py
python3 wifi_password.py
```

Join the network **Nugget** and open `http://192.168.4.1`.

## 5. Your own songs (optional)

To play without Wi-Fi:

```bash
python3 -m pip install av numpy
python3 tools/load_songs.py songs_folder
```

This overwrites what the maker's firmware kept in that part of the main chip, so do step 1 first. Use only music you own.

## Tell us how it went

Working or not, please [open an issue](https://github.com/chanadinh/nugget-pet/issues) with what you saw.

The licences are in the `licences` folder. The board code may be used on FreeWili hardware only.
