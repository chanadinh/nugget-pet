# Using it

![Asleep, with the alarm set for 07:00](../pictures/asleep.jpg)

## Buttons

The screen always shows what each button does. **Hold red for 6 seconds to switch off**, hold gray to switch on.

| Page | Gray | Yellow | Green | Blue | Red |
|---|---|---|---|---|---|
| **Pet** | Sleep / Wake | Feed | Hug | Play (hold to talk) | Settings |
| **Settings** | Quieter (on Volume) | Up | Louder, Change or Open | Down | Back |
| **Stats** | | Previous page | | Next page | Back |
| **Radio** | Random station | Previous | Play / Stop | Next | Back |
| **Recorder** | Delete | Next | Record / Stop | Listen / Stop | Back |
| **Alarm** | Hour | Minute | On / Off | Test | Back |
| **Alarm ringing** | +5 min | +5 min | +5 min | +5 min | Off |
| **Game** | Select | Start | B | A | Leave (tap) |

## Settings

One list: volume, radio, where the radio plays (speaker or headphones), alarm, game, recorder, light colour, character, secret sentence, language, stats, and how to switch off. The bottom line shows the pet's Wi-Fi name and address.

## Looking after the pet

- **Food**, **Fun** and **Rest** slowly run down: a point every 20, 16 and 30 seconds.
- Below 30 food it gets hungry, below 30 fun it sulks, below 20 rest it gets sleepy. At 0 rest it falls asleep.
- Asleep, it gains a point of rest every 3 seconds and wakes when full. Any care wakes it early.
- Care fills the **five hearts**. When they're full, a note opens and the hearts start again. There are four notes, in turn.
- **Tilt** to slide it, **shake** to make it dizzy.
- **Hold blue and talk** for up to 5 seconds: it repeats you in a squeakier voice. Nothing is saved.

It remembers everything when switched off.

## The phone page

1. Join the Wi-Fi network **Nugget** with the password you chose. The phone may warn that it has no internet. That's right: stay connected.
2. Open `http://192.168.4.1`.

You can look after the pet, press the gift's buttons, choose the lights, set or stop the alarm, control the radio, use a Game Boy pad, and send a note of up to 160 characters. Up to 8 unread notes are kept. The page is in Vietnamese for now.

## Radio

1. On the phone page, press **Chọn Wi-Fi có internet**, pick a 2.4 GHz network and type its password. The module stores it so you only do this once per place.
2. Press play on the phone or on the Radio page.

**No home Wi-Fi?** Save your phone's hotspot on the phone page too. It's tried when the home network isn't found. An iPhone's hotspot needs "Maximize Compatibility" switched on, because the module only knows 2.4 GHz.

The lights flash with the music. It joins your Wi-Fi only while the radio is on. The alarm, a game, the recorder and the talk-back game stop the music, and it doesn't start again by itself.

## Alarm

One daily alarm. It gets louder even when the pet is muted, and the lights brighten. It rings up to 6 times, 5 minutes apart. **It can't ring when the board is switched off.**

Set the clock first, from a computer: `python3 set_clock.py`. It doesn't change by itself for daylight saving.

## Game Boy

Load an original Game Boy game you own, up to 2 MB:

```bash
python3 load_game.py yourgame.gb
```

Tilt for the arrows, or use the phone's pad. Saves are kept. Game Boy Color-only and Advance games don't work, and a few others stay blank.

## Battery

The board has no battery gauge, so the percentage is worked out from the voltage. It can learn your battery: charge to 100%, unplug, and use it until it switches itself off. After that the percentage follows your own battery, and the stats page shows roughly how long is left. Charging for more than two minutes partway starts that over.

When the battery is empty it says so, saves everything and switches off. Plug it in to wake it.

## Secret sentence

Only useful once you've added your own voice clips. Open **Secret sentence** in Settings and say the same short sentence four times. From then on, the princess uses the clips only after she hears you say it: hold blue on the pet page and speak. She keeps them for 10 minutes.

Five buttons, pressed within five seconds on the pet page, end it early: feed, hug, play, hug, feed. That's the example in the code, so change it in `her_code()` in `display/main.c`.

The princess can say a phrase each time, so you know which one happened:

| | Vietnamese | English |
|---|---|---|
| **On**, then your clips | "Đúng mật mã rồi! Bất ngờ nè!" | "Secret unlocked! Surprise!" |
| **Off**, by the buttons | "Suỵt! Giữ bí mật nhé!" | "Shh! It's our secret!" |

To hear them, make her voice on a Mac with `python3 gen_princess.py say`, then build again. Change the words in `SIGNALS` in that file. Without her voice, on goes straight to your clips, and off plays her hello. When the 10 minutes run out she switches back quietly.

It compares the words and the sound of the voice. It's a toy, not a lock.

## Headphones and the Maestro board

Both use the Orca connector, so they take the Wi-Fi module's place there unless you wire them beside it. See [Hardware](HARDWARE.md#other-orca-modules).

## Recorder

10 recordings of up to 60 seconds, kept on the board.
