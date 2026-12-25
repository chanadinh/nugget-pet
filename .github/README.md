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

![Six of its screens: singing to the radio, playing, sleeping, the radio page, settings and the welcome](../apps/nuggetpet/pictures/screens.png)

## New in version 0.10

![Twelve of the 112 outfits, from pajamas at level 9 to a gold crown at level 115](../apps/nuggetpet/pictures/outfits.png)

- **112 outfits** instead of 18: common, rare, very rare and legendary. [See them all](../apps/nuggetpet/docs/GUIDE.md#outfits). Look through them freely, then press **Wear** for the one you like.
- **It counts your steps.** Walking earns points, and there's a daily goal and a week at a glance.
- **More levels.** They now go to 120, and 200 points a day count instead of 100. It says so when the day's points are full.
- **An album for your own photos and short films.** You add them when you build it, and they stay on your computer.

![The steps page, the new Wear button, and the pet saying that today's points are full](../apps/nuggetpet/pictures/steps_wear_xp.png)

## New in version 0.9

![The four groups of settings: Pet, Sound, Extras and Device](../apps/nuggetpet/pictures/settings.png)

- **New settings.** Four groups with icons instead of one long list, so nothing scrolls. Gray jumps to the next group, and the volume is a row of bars.

## New in version 0.8

- **Outfits to unlock** with levels, for both characters. Choose one under **Settings > Outfit**; the ones still locked are dark shapes.
- **Levels arrive with a show.** A star drops in with the new number, and when there's something new to wear, a present falls down, shakes and bursts open.

![A star with the new level, a present, and the pet in a new outfit](../apps/nuggetpet/pictures/level_up.gif)

## New in version 0.7

![It turns into light, flickers between two shapes, and bursts into a bigger one with rings, hearts and confetti](../apps/nuggetpet/pictures/evolution.gif)

- **It evolves.** Growing up is now a six-second show, with a rising tune and flickering lights.
- **Levels.** Feeding, hugs, playing and talking earn points. It becomes a child at level 5 and grown up at level 15, and levels go on to 99. With good daily care that's about 4 days and 2 weeks.

![A baby, a child and grown up, with their levels](../apps/nuggetpet/pictures/growing.png)

## New in version 0.6

- **It grows up,** from a baby with a pacifier to a child to the grown-up character. After a star, a new baby starts again.
- **The nugget really rolls** when you tilt the board, staying on the ground and turning as far as it travels.

## New in version 0.5

![Sick, a star, and back after a day away](../apps/nuggetpet/pictures/life.png)

- **It lives and dies, like a real virtual pet.** Left alone for about a day, it gets sick. Feed it and hug it to make it better. After another day without help it becomes a star, and Hug starts a new life. One visit a day keeps it well.
- **It can't die while the board is off.** It's a bit hungry when you come back, and after about a day away it says it missed you.
- **Calmer needs.** From full, it takes about five hours to get hungry. Before, it was less than half an hour.

## New in version 0.4

- **The clock sets itself**, from a phone that opens the page or from the internet, daylight saving included. Before, switching the board fully off could lose the time until a computer set it again.
- **Today's weather over Wi-Fi.** Type a city on the phone page, and the temperature and sky appear under the date.

## New in version 0.3

- **Your own songs, without Wi-Fi.** About 25 minutes of your music, or 13 in better quality, stored on the board. It's a station like the others, and it takes over when there's no Wi-Fi.
- **It remembers eight Wi-Fi networks** with their passwords and joins one that's nearby. A phone's hotspot is one of them.
- **The phone page speaks English** as well as Vietnamese. Each phone keeps its own choice.
- **The opening also plays when you switch on with gray.** Holding the button used to skip it.

## New in version 0.2

![The opening, the princess, one list of settings, the stats page, the battery page, and the gold nugget's colours](../apps/nuggetpet/pictures/new.png)

- **The princess** is here: the character the gift was made with, next to the gold nugget. The settings and the phone page take on the colour of whoever you pick.
- **An opening** with stars, hearts, lights and a little tune.
- **Thirty radio stations** and a random button. The seven lights flash with the beat.
- **Your phone's hotspot as a backup** when the home Wi-Fi isn't there.
- **A battery that learns itself.** It measures one run from full to empty, then gives a better percentage and the time left. It saves and switches off by itself when empty.
- **A stats page:** how busy each chip is, memory, storage, Wi-Fi and battery.
- **All settings in one list.**
- **A secret sentence** you teach it. Your own recorded voice clips play only after it hears you say it.
- **Headphones** through an I2S sound board, and **a music meter** on the Maestro board's lights.

## What it does

- **A pet with feelings.** It grows from a baby as you look after it. It gets hungry, bored and sleepy, and sick if nobody comes. Feed it, hug it, play with it. Tilt the board and it slides; shake it and it gets dizzy.
- **Internet radio.** Thirty stations, from lofi and K-pop to Vietnamese ballads and Christmas songs. The pet sings, and the song name scrolls underneath.
- **Its own Wi-Fi network and phone page.** Join it from a phone to care for the pet, send a note to its screen, pick a station or change the lights. No app and no account.
- **Game Boy.** Load a game you own, and use the phone as the controller.
- **Step counter.** Carry it on a walk and the pet earns points too.
- **Alarm clock, voice recorder, talk-back game**, date and time, and the weather from the internet or an AcuRite wireless thermometer.
- **Two characters, two languages** (English and Vietnamese), on the screen and on the phone page.

## The firmware

This replaces everything the board came with. There are three programs, one per processor:

| Chip | Runs | Does |
|---|---|---|
| Display RP2040 | our C firmware | the pet, screens, sound, games, alarm, recorder |
| Main RP2040 | our C firmware, with the display program inside | MP3 decoding, thermometer, messages, updating the display chip |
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

- It's a hobby project, tried on one board. The newest parts have had the least use: the step counter on real walks, levels and growing up, getting sick and dying, the learned battery, switching off when empty, the secret sentence, headphones, songs without Wi-Fi, switching between several Wi-Fi networks and some of the new stations haven't been proven in real use yet. The wireless thermometer part has only been tested with made-up signals. The radio has been listened to for minutes at a time, not days.
- No games are included. Use only games you own.
- The stations belong to their broadcasters, and their addresses can change.

## Licences

The board code comes from [freewili/wiliOGbsp](https://github.com/freewili/wiliOGbsp), whose licence covers **FreeWili hardware only** and is not an open-source licence: see [`LICENSE`](../LICENSE) and the [original README](../README.md). The parts that came from elsewhere are listed in [`apps/nuggetpet/THIRD-PARTY.md`](../apps/nuggetpet/THIRD-PARTY.md).

Made with [Claude Code](https://claude.com/claude-code).
