<div align="center">

# Nugget pet 🟡🩷

**A pocket pet that sings along to internet radio.**

[![Host tests](https://github.com/chanadinh/nugget-pet/actions/workflows/tests.yml/badge.svg?branch=main)](https://github.com/chanadinh/nugget-pet/actions/workflows/tests.yml)
[![Firmware](https://github.com/chanadinh/nugget-pet/actions/workflows/firmware.yml/badge.svg?branch=main)](https://github.com/chanadinh/nugget-pet/actions/workflows/firmware.yml)
[![Release](https://img.shields.io/github/v/release/chanadinh/nugget-pet?include_prereleases&color=ff8fc0)](https://github.com/chanadinh/nugget-pet/releases)
[![Languages: C and MicroPython](https://img.shields.io/badge/language-C%20%7C%20MicroPython-6b8fe0)](../apps/nuggetpet/docs/HOW-IT-WORKS.md)
[![Chips: 2 x RP2040 and ESP32-C6](https://img.shields.io/badge/chips-2%C3%97%20RP2040%20%2B%20ESP32--C6-c51a4a?logo=raspberrypi&logoColor=white)](../apps/nuggetpet/docs/HARDWARE.md)
[![Board: FREE-WILi OG](https://img.shields.io/badge/board-FREE--WILi%20OG-f0a500)](https://freewili.com)
[![Watch on Instagram](https://img.shields.io/badge/watch-Instagram-e4405f)](https://www.instagram.com/reel/DhRObcxtP9W/)
[![Stage: it sings](https://img.shields.io/badge/stage-it%20sings%20%F0%9F%8E%B6-46a0dc)](https://github.com/chanadinh/nugget-pet/releases/latest)

**[The story](../apps/nuggetpet/docs/STORY.md)** · **[Firmware](../apps/nuggetpet/docs/FIRMWARE.md)** · **[Hardware](../apps/nuggetpet/docs/HARDWARE.md)** · **[Using it](../apps/nuggetpet/docs/GUIDE.md)** · **[How it works](../apps/nuggetpet/docs/HOW-IT-WORKS.md)** · **[Build it](#build-it)**

<a href="https://www.instagram.com/reel/DhRObcxtP9W/"><img src="../apps/nuggetpet/pictures/reel.webp" width="360" alt="The gold nugget singing, being fed, hugged and played with, and falling asleep"></a>

**[▶ Watch it with sound on Instagram](https://www.instagram.com/reel/DhRObcxtP9W/)**

</div>

Custom firmware for the [FREE-WILi OG](https://freewili.com), a five-button gadget with two RP2040 chips and a Wi-Fi module.

It started as a handmade gift. This is the same firmware, without the recorded voice, which stays private. Draw your own character, record your own voice, write your own notes, and give it to someone.

![Six of its screens: being fed, being hugged, sleeping, the princess in a sun hat, the outfits and the steps](../apps/nuggetpet/pictures/screens.png)

## New in version 0.10

![Twelve of the 112 outfits, from pajamas at level 9 to a gold crown at level 115](../apps/nuggetpet/pictures/outfits.png)

- **112 outfits** instead of 18: common, rare, very rare and legendary. [See them all](../apps/nuggetpet/docs/GUIDE.md#outfits). Look through them freely, then press **Wear** for the one you like.
- **It counts your steps.** Walking earns points, and there's a daily goal and a week at a glance.
- **More levels.** They now go to 120, and 200 points a day count instead of 100. It says so when the day's points are full.
- **An album for your own photos and short films.** You add them when you build it, and they stay on your computer.

![The steps page, the new Wear button, and the pet saying that today's points are full](../apps/nuggetpet/pictures/steps_wear_xp.png)

Older versions are in the [changelog](../apps/nuggetpet/CHANGELOG.md).

## What it does

- **A pet with feelings.** It grows from a baby as you look after it. It gets hungry, bored and sleepy, and sick if nobody comes. Feed it, hug it, play with it. Tilt the board and it slides; shake it and it gets dizzy.
- **Day and night.** A window shows the sun, the moon and the weather. Now and then the pet surprises you: it finds a flower, dances, puts up an umbrella in the rain or brings you a present.
- **Internet radio.** Thirty stations, from lofi and K-pop to Vietnamese ballads and Christmas songs. The pet sings, and the song name scrolls underneath.
- **Its own Wi-Fi network and phone page.** Join it from a phone to care for the pet, send a note to its screen, pick a station or change the lights. No app and no account.
- **Game Boy.** Load a game you own, and use the phone as the controller.
- **Step counter.** Carry it on a walk and the pet earns points too.
- **Alarm clock, voice recorder, talk-back game**, date and time, and the weather from the internet.
- **Two characters, two languages** (English and Vietnamese), on the screen and on the phone page.

## The firmware

This replaces everything the board came with. There are three programs, one per processor:

| Chip | Runs | Does |
|---|---|---|
| Display RP2040 | our C firmware | the pet, screens, sound, games, alarm, recorder |
| Main RP2040 | our C firmware, with the display program inside | MP3 decoding, messages, updating the display chip |
| ESP32-C6 | our MicroPython program | Wi-Fi, the phone page, radio stations |

Start-up, memory layout, updating, backups and recovery are in [The firmware](../apps/nuggetpet/docs/FIRMWARE.md). How it all came together, wrong turns included, is in [The story](../apps/nuggetpet/docs/STORY.md).

## Architecture

![How the phone, station, Wi-Fi module and two processors fit together](../apps/nuggetpet/pictures/architecture.svg)

The chips, buses and pins are in the [hardware design](../apps/nuggetpet/docs/HARDWARE.md#hardware-design).

## The fun technical bits

- MP3 decoding on a Cortex-M0+: 128 kbps stereo takes about 55% of one RP2040 at 200 MHz, with a hand-written multiply because the M0+ has no 32×32→64 instruction.
- The two RP2040s share one 12.5 Mbaud serial link. One decodes the music and the other draws, sings and plays the sound at the same time.
- The ESP32-C6 module runs MicroPython: it's the access point, web server, radio tuner, clock setter and weather reader in one 36 KB file.
- Every picture is drawn by a Python script, [`gen_art.py`](../apps/nuggetpet/gen_art.py). No image files.

## Install it without building

[Releases](https://github.com/chanadinh/nugget-pet/releases) has a zip with the firmware and an `INSTALL.md`. **Tested on our own FREE-WILi OG.** What runs there is the gift version: nearly the same code, plus its private voice, so not this exact file. Back yours up first, and tell us how it went.

GitHub builds the firmware and runs the tests on every change. A version tag puts the files on a release, and the same zip on [GitHub Packages](https://github.com/chanadinh/nugget-pet/pkgs/container/nugget-pet) for people who use [ORAS](https://oras.land): `oras pull ghcr.io/chanadinh/nugget-pet:latest`.

## Build it

You need a FREE-WILi OG, its ESP32-C6 (Bottlenose) Wi-Fi module for the phone page and radio, the Pico SDK with its Arm compiler, and Python 3 with `pyserial`, `esptool`, `Pillow` and `numpy`.

> **This replaces the firmware your board came with.** Back it up first, and read the warnings in [`AGENTS.md`](../AGENTS.md). Never copy a display `.uf2` straight onto the display chip.

```bash
python3 tools/fw.py build nuggetpet
python3 tools/fw.py bootloader          # once per board
python3 tools/fw.py flash nuggetpet     # installs both chips
```

If `flash` stops partway on a Mac, the board is waiting as a drive or in BOOTSEL: run `picotool load -v -x build/apps/nuggetpet/nuggetpet_main.uf2`.

**The Wi-Fi module.** Get MicroPython v1.28.0 for `ESP32_GENERIC_C6` from [micropython.org](https://micropython.org/download/ESP32_GENERIC_C6/) and write it to the module at `0x0` with esptool, through the module's own USB port. This also replaces its firmware. Then, from `apps/nuggetpet/module`:

```bash
head -c 18560 ESP32_GENERIC_C6.bin > micropython-bootloader.bin   # your downloaded file
python3 load_gift.py          # board plugged in by USB
python3 wifi_password.py      # choose the pet's Wi-Fi password
```

Join the network called **Nugget** and open `http://192.168.4.1`. For radio, pick a Wi-Fi network with internet on that page.

## Make it yours

| To change | Edit | Then run |
|---|---|---|
| Characters, names, notes, words | `gen_art.py` | `python3 gen_art.py` |
| The voice | put clips in `voice_clips/` | `python3 gen_voice.py` |
| Radio stations | `STATIONS` in `module/gift/main.py` | `python3 module/load_gift.py` |
| Photos and short films | put them in `photos/` and `films/` | `python3 gen_photos.py`, then build |
| Songs for playing without Wi-Fi | your own files | `python3 load_songs.py songs_folder` |
| The phone page | `module/gift/page.html` | `python3 module/load_gift.py` |

No photos or voice clips are included, so there is no album and the pets chirp. The clips you add, and the code made from them, are git-ignored, so they stay on your computer. On a Mac, `gen_princess.py say` makes the princess a voice from the Mac's own voices, for yourself only. If you record a real person, ask them first.

## Good to know

- It's a hobby project, tried on one board. The newest parts have had the least use: the step counter on real walks, levels and growing up, getting sick and dying, the learned battery, switching off when empty, the secret sentence, songs without Wi-Fi, switching between several Wi-Fi networks and some of the new stations haven't been proven in real use yet. The radio has been listened to for minutes at a time, not days.
- No games are included. Use only games you own.
- The stations belong to their broadcasters, and their addresses can change.

## Licences

The board code comes from [freewili/wiliOGbsp](https://github.com/freewili/wiliOGbsp), whose licence covers **FreeWili hardware only** and is not an open-source licence: see [`LICENSE`](../LICENSE) and the [original README](../README.md). The parts that came from elsewhere are listed in [`apps/nuggetpet/THIRD-PARTY.md`](../apps/nuggetpet/THIRD-PARTY.md).

Made with [Claude Code](https://claude.com/claude-code).
