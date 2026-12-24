# The firmware

Nugget pet is not an app that runs on the board's own software. It **replaces all of it**: three programs, one for each processor.

| Chip | Came with | Now runs | Size |
|---|---|---|---|
| Main RP2040 | FREE-WILi's firmware (ours was V73) | `nuggetpet_main`, C | about 1.2 MB, with the display program inside |
| Display RP2040 | FREE-WILi's display firmware (ours was v55) | a small bootloader, then `nuggetpet_display`, C | about 1 MB, mostly pictures |
| ESP32-C6 module | the maker's Wi-Fi program | MicroPython 1.28 with `main.py` and `page.html` | about 42 KB on top of MicroPython |

It's built on [wiliOGbsp](https://github.com/freewili/wiliOGbsp), the maker's board support package. That supplies the drivers for the screen, lights, sound, radios and sensors, the link between the chips, and the display bootloader.

**What you give up:** the maker's menus, scripting, WASM apps and the computer tools that talk to them. You get them back by putting the original firmware back.

## How it starts

1. The **main** processor starts and holds the display processor in reset.
2. It compares a checksum of the display program it carries with the one installed. If they differ, it sends the new one over the link, and the screen shows the progress. The larger the program, the longer this takes.
3. The **display** bootloader checks its program and runs it. The pet's saved state is read from flash.
4. Main sets up the expansion connector and looks for the **Wi-Fi module**. If the module is waiting in loading mode, main starts it.
5. The module turns on the pet's network, if a password has been set.

So there is only ever **one file to install**, on the main processor. Never copy a display `.uf2` to the board: it won't start, and the display chip has no recovery button.

## The main loops

Neither RP2040 runs an operating system. Each has one loop that must never wait long.

- **Display:** buttons, messages, motion every 20 ms, lights every 20 ms, the pet's rules once a second, then drawing whatever changed. Sound plays by DMA from a ring, so a slow drawing doesn't break it.
- **Main:** messages from both sides, a slice of MP3 decoding, the thermometer listener. It also resets a watchdog timer. If the program ever hangs, the board restarts by itself after about 8 seconds.
- **Module:** one MicroPython loop serves the web page, the live connection to the phone and the radio stream, with its own 15-second watchdog.

## Where everything is in flash

**Display processor, 16 MB**

| Address | What |
|---|---|
| `0x000000` | bootloader, 128 KB |
| `0x020000` | details of the installed program |
| `0x021000` | the program, up to `0x400000` |
| `0x400000` | voice recordings: 10 of up to 60 s |
| `0xD60000` | game save and details |
| `0xD80000` | the game, up to 2 MB |
| `0xFF0000` | the secret sentence, as numbers rather than sound, 8 KB |
| `0xFF2000` | what it has learned about the battery, 48 KB |
| last 8 KB | the pet, settings and alarm, in two copies |

**Main processor:** the program at the start, unread notes from `0x7FD000`, and your songs from `0x800000` to the end, then from `0x400000` to `0x7F0000`.

The pet is stored in two places in turn, so losing power while saving can't lose it.

## Build and install

The commands are on the [front page](../../../.github/README.md#build-it). What they do:

- `fw.py build nuggetpet` builds the display program, puts it inside the main one, and writes `nuggetpet_main.uf2`.
- `fw.py bootloader` puts the bootloader on the display chip. Once per board.
- `fw.py flash nuggetpet` restarts the main chip in loading mode over USB, no button needed, and copies the file.

After changing the code, raise the three-digit `VERSION` of the side you changed in [`CMakeLists.txt`](../CMakeLists.txt). The board reports it over USB as `FWOG main nuggetpet 003`.

## Back up the original first

Do this **before** installing. Put one chip at a time in loading mode, never both, and save its whole memory:

```bash
picotool save -a main-original.bin
picotool save -a display-original.bin
```

Keep the files private: they are the maker's firmware, plus anything you had stored on the board. For the Wi-Fi module, esptool's `read_flash 0 0x400000 module-original.bin` does the same.

To go back, load the same files, display first and main last. **We made these backups but haven't tested restoring them.** The maker's own installer is the safer way.

## If something goes wrong

| What you see | Try |
|---|---|
| Main seems stuck | wait 10 seconds, the watchdog restarts it |
| `fw.py flash` stops with "Device not configured" | main is already in loading mode: `picotool load -v -x build/apps/nuggetpet/nuggetpet_main.uf2` |
| Screen dark after an update | give it a minute or two: the display program may still be arriving |
| No Wi-Fi network | `STATUS` on the main USB port. `module 0` means the module isn't answering |
