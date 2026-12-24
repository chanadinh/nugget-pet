# How it works

![Architecture](../pictures/architecture.svg)

## Who does what

| Processor | Program | Main files |
|---|---|---|
| Display RP2040 | the pet, screens, sound, games, alarm, recorder | `display/main.c`, `pet.c`, `music.c`, `game.c`, `rec.c`, `motion.c`, `learn.c`, `stats.c`, `who.c`, `glow.c` |
| Main RP2040 | MP3 decoder, thermometer, and passing messages to and from the module | `main/bottlenose.c`, `tuner.c`, `songs.c`, `weather.c`, `notes.c`, `jack.c`, `meter.c` |
| ESP32-C6 | Wi-Fi, web page, radio stations | `module/gift/main.py`, `page.html` |

The display program is carried inside the main one, which installs it over the link between them.

## The path of a song

1. The module connects to the station over plain HTTP and reads the MP3 stream. It picks the song name out of the stream's ICY metadata.
2. It sends blocks of up to 254 MP3 bytes, each with a checksum, at 460800 baud. The main processor says how much room it has, so nothing overflows.
3. The main processor keeps 48 KB of music waiting and decodes it with the Helix decoder.
4. It mixes to mono and sends the samples over the 12.5 Mbaud link.
5. The display processor plays them from a 16,384-sample ring at 44.1 kHz, about a third of a second, and reports how far it has got.
6. The pet's mouth follows the loudness of the part being played right now.

Measured on the board: 128 kbps stereo needs 38.3 frames a second and takes about 55% of the main processor.

### Three things that made it work

- **A faster multiply.** MP3 decoding is full of 32×32→64-bit multiplies, which the Cortex-M0+ doesn't have. `main/helix/assembly.h` does them from 16-bit pieces, and the busiest functions run from RAM.
- **Not letting drawing block sound.** At first it sounded slightly off. While the display processor drew, it stopped reading the link, and the main one stood still waiting. Now the sound is sent in the background by DMA, so decoding carries on.
- **Waiting a moment mid-message.** The display side used to give up on a message as soon as its 32-byte buffer ran dry. It now waits 300 µs for the rest.

## The pet

`pet.c` is plain C with no hardware in it, so its rules can be run on a computer. The same goes for `alarm.c`, `motion.c` and `acurite.c`.

Every picture and word is drawn by `gen_art.py` into 256-colour images in `art.c`. The nugget's sounds are made from tones in `nugget.c`. Voice clips, if you add any, are packed four to one by `gen_voice.py`.

## Messages

**Between the processors:** small framed messages, types `0x30` to `0x3A`, listed in [`note_link.h`](../note_link.h). Anything that matters, such as a note or a button press, is repeated until the other side confirms it.

**With the module:** lines of text starting with `@`, listed at the top of [`main.py`](../module/gift/main.py). The music blocks travel between the lines.

## Checking and testing over USB

Commands for the **main** processor's USB port, each followed by Enter:

| Command | Does |
|---|---|
| `STATUS` | says whether the module, network and phones are there |
| `RADIO 1` / `RADIO 0` / `RADIO` | plays / stops / describes the radio |
| `SONGS`, `SONGS 1`, `SONGS 0` | lists / plays / stops the stored songs |
| `WEATHER` | what the thermometer listener has heard |
| `WEATHER 215 45` | shows a made-up 21.5 °C and 45% for 20 seconds |
| `LEVELS`, `SWEEP <s>`, `HEAR <0 or 1> <hertz> <s>` | listen with the sub-GHz radios |
| `TONE` | plays a test tone on the headphone pins |
| `PROBE` | what's on the expansion connector |
| `BRIDGE` | connects USB straight to the module |

On the **display** processor's port, the letters `a y g b r` press gray, yellow, green, blue and red, and `L` prints the battery log.

## Privacy and security

- The pet's network has a password you choose, and the page is only reachable on that network. Anyone who has joined can control the pet, without a further login.
- Wi-Fi passwords are stored unencrypted on the module. Clear it before giving the board to someone else.
- The page is plain HTTP, and so are the radio streams.
- Recordings stay on the board. The secret sentence is kept as numbers about its sound.

## Where things are kept

| What | Where |
|---|---|
| Pet, settings, alarm, recordings, secret sentence, battery log, game and its save | display processor's flash |
| Unread notes and your songs | main processor's flash |
| Wi-Fi passwords and last station | the module's file system |
