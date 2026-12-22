# Using it

![Asleep, with the alarm set for 07:00](../pictures/asleep.jpg)

## Buttons

The screen always shows what each button does. **Hold red for 6 seconds to switch off**, hold gray to switch on.

| Page | Gray | Yellow | Green | Blue | Red |
|---|---|---|---|---|---|
| **Pet** | Sleep / Wake | Feed | Hug | Play (hold to talk) | Settings |
| **Settings** | More | Quieter | Voice recorder | Louder | Back |
| **More** | Swap character | Language | Mute | More | Back |
| **More, second page** | Radio | Light colour | Alarm | Game | Back |
| **Radio** | | Previous | Play / Stop | Next | Back |
| **Recorder** | Delete | Next | Record / Stop | Listen / Stop | Back |
| **Alarm** | Hour | Minute | On / Off | Test | Back |
| **Alarm ringing** | +5 min | +5 min | +5 min | +5 min | Off |
| **Game** | Select | Start | B | A | Leave (tap) |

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

It joins your Wi-Fi only while the radio is on. The alarm, a game, the recorder and the talk-back game stop the music, and it doesn't start again by itself.

## Alarm

One daily alarm. It gets louder even when the pet is muted, and the lights brighten. It rings up to 6 times, 5 minutes apart. **It can't ring when the board is switched off.**

Set the clock first, from a computer: `python3 set_clock.py`. It doesn't change by itself for daylight saving.

## Game Boy

Load an original Game Boy game you own, up to 2 MB:

```bash
python3 load_game.py yourgame.gb
```

Tilt for the arrows, or use the phone's pad. Saves are kept. Game Boy Color-only and Advance games don't work, and a few others stay blank.

## Recorder

10 recordings of up to 60 seconds, kept on the board.
