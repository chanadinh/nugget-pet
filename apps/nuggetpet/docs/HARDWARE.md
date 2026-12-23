# Hardware

![The board on a desk, singing, with its lights on](../pictures/singing.jpg)

## What you need

| Part | Needed for | Notes |
|---|---|---|
| **FREE-WILi OG** (also called FreeWili 1 or Classic) | everything | The licence of the board code allows FreeWili hardware only |
| **Bottlenose**, the maker's ESP32-C6 Wi-Fi "Orca" module | phone page, notes, radio | The pet, games, alarm and recorder work without it |
| USB-C cable | installing, charging | The board has one USB connection for both chips |
| AcuRite 06002M / 592TXR thermometer | outdoor temperature | Optional. **Not yet tried with a real sensor**, only with made-up signals |
| Antenna on the gold connector | the thermometer | For the board's own sub-GHz radios. It does nothing for Wi-Fi or the internet radio |

There is nothing to solder or print. The module pushes into the 20-pin connector on the side.

## What's on the board

| | Display processor | Main processor |
|---|---|---|
| Chip | RP2040, run at 200 MHz | RP2040, run at 200 MHz |
| Memory | 264 KB RAM, 16 MB flash | 264 KB RAM, 16 MB flash |
| Looks after | screen, five buttons, seven lights, speaker, microphone, motion sensor, clock, charger | Wi-Fi module, two sub-GHz radios, FPGA, the expansion connector |

| Part | Chip | Used here for |
|---|---|---|
| Screen | ST7789, 320×240 | everything you see |
| Lights | 7 × WS2812 | the pet's mood, or a colour you choose |
| Motion | LIS3DH | tilt to slide, shake to make dizzy, tilt as the game's arrows |
| Clock | MCP7940 | time, date and alarm |
| Charger | BQ25896 | battery estimate and switching off |
| Radios | 2 × CC1101 | listening for the thermometer. This firmware never transmits with them |
| Connector switch | iCE40 FPGA | routes the expansion connector's lines |

## Pins this app uses

Display side: screen SPI1 on 10/11 with CS 13, DC 12 and backlight 25; buttons gray 14, yellow 15, green 22, blue 23, red 24; lights 7; microphone 17/29; speaker 4/5/6; sensors on I2C1 26/27.

Main side: Wi-Fi module on UART1, TX 8 and RX 9; radios on SPI 4/6/7 with CS 5 and 18, and their raw signals on 20 and 21; `GUI_NRESET` 28 restarts the display processor.

Between the two processors: UART0 on 0/1 with flow control on 2/3, at 12.5 Mbaud.

On the ESP32-C6 module: UART TX 16 and RX 17.

The full, machine-checked list is in [docs/hardware/pinmap.md](../../../docs/hardware/pinmap.md).

## Hardware design

![Chips, buses and pins](../pictures/hardware.svg)

This is the FREE-WILi OG and its Wi-Fi module as this app uses them. We didn't design a circuit board or a case.

## Other Orca modules

- **Maestro** (debug board): its five output lights show the music while the radio plays, the hearts otherwise, and run back and forth with the alarm.
- **Headphones:** any I2S sound board. Data goes to GPIO 13, bit clock to 14, left/right clock to 15, with no master clock. `TONE` on the main USB port plays a test tone. We haven't listened to it with a real sound board yet.
- **Jambu** (sockets for LED strips) is not used by this app.
- Jambu uses the same connector as the Bottlenose, so only one fits at a time.

## Two hardware surprises

**The module crashed whenever its Wi-Fi was on.** Ours misread its own program memory at the normal 80 MHz flash clock. One crash report showed a value that didn't match what was really stored. Running the flash at 20 MHz stopped it: before, it froze within minutes; since, every run has been clean, the longest 23 minutes. That's the `_clock` function at the top of [`main.py`](../module/gift/main.py). Yours may not need it.

**The module always wakes in loading mode.** Its BOOT line reads low all the time, possibly a stuck button. So the main processor hands it a small start-up program after every reset, without writing to the module: see [`starter.c`](../main/starter.c). On a healthy module this step does nothing.

## What it can't do

- **FM radio:** the CC1101 radios don't cover 88–108 MHz. "Radio" here means internet radio.
- **Bluetooth headphones and USB sound:** not supported. The USB-C socket carries no sound, so a USB-C to AUX cable stays silent.
- **5 GHz Wi-Fi:** the module is 2.4 GHz only.
