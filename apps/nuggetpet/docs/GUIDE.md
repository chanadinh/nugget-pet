# Using it

![Asleep, with the alarm set for 07:00](../pictures/asleep.jpg)

## Buttons

The screen always shows what each button does. **Hold red for 6 seconds to switch off**, hold gray to switch on.

| Page | Gray | Yellow | Green | Blue | Red |
|---|---|---|---|---|---|
| **Pet** | Sleep / Wake | Feed | Hug | Play (hold to talk) | Settings |
| **Settings** | Next group, or Quieter on Volume | Up | Louder, Change or Open | Down | Back |
| **Stats** | | Previous page | | Next page | Back |
| **Radio** | Random station | Previous | Play / Stop | Next | Back |
| **Recorder** | Delete | Next | Record / Stop | Listen / Stop | Back |
| **Alarm** | Hour | Minute | On / Off | Test | Back |
| **Alarm ringing** | +5 min | +5 min | +5 min | +5 min | Off |
| **Game** | Select | Start | B | A | Leave (tap) |

## Settings

![The four groups of settings](../pictures/settings.png)

| Group | What's in it |
|---|---|
| **Pet** | Character, outfit, your photos if you added any, secret phrase |
| **Sound** | Radio, volume, voice recorder |
| **Extras** | Alarm, steps, game, light colour |
| **Device** | Language, stats, how to switch off |

Gray jumps to the next group, except on the volume, where it means quieter. Yellow and blue move through the rows and on into the next group. An arrow means the row opens another page. Settings opens where you left it, until the board is switched off. The bottom line shows the pet's Wi-Fi name and address.

## Looking after the pet

- **Food**, **Fun** and **Rest** slowly run down. From full, it's bored after about 4 hours, hungry after 5 and sleepy after 9. Food and fun stop at 10. Games pause it.
- Below 30 food it gets hungry, below 30 fun it sulks, below 20 rest it gets sleepy. At 0 rest it falls asleep.
- Asleep, it gains a point of rest every 3 seconds and wakes when full. Any care wakes it early.
- Care fills the **five hearts**. When they're full, a note opens and the hearts start again. There are four notes, in turn.
- **Tilt** to slide it, **shake** to make it dizzy.
- **Hold blue and talk** for up to 5 seconds: it repeats you in a squeakier voice. Nothing is saved.

It remembers everything when switched off.

### Day, night and little surprises

![Morning rain, a sunny day, an evening gift and a night with stars](../pictures/day.png)

There's a window on the wall. The sun or the moon moves across it, and it shows the weather once you've [set a city](#weather). The room changes colour in the morning (5:00), by day (10:00), in the evening (17:00) and at night (20:00). Without the right time there's no window.

Every 3 to 8 minutes while its page is open, a happy pet does something by itself:

- It finds a flower, dances, or meets a butterfly. After 17:00 it's fireflies.
- It puts up an umbrella when it rains and plays in the snow when it snows.
- It yawns between 22:00 and 5:00.
- About once a day it brings you a present, worth 10 points. Switching the board off and on can bring another; the daily limit still counts.

Any button ends it and does its usual job at once. It makes no sound from 20:00 to 5:00, and nothing happens when it's hungry, sulking, sick or asleep, when the radio plays or while you walk. To see them all, send `M` to the display chip's USB port, again for the next one.

### Levels and growing up

**Lv** and a small bar at the top left show its level and how far the next one is. Looking after it earns points:

| Care | Points |
|---|---|
| Food | 8 |
| Playing | 6 |
| A hug | 3, or 1 when it's already very happy |
| Talking to it | 8, or 2 when repeated right away |
| Making it better when it's sick | 20 |
| Each new day together | 15 |
| Every 200 steps | 1 |
| Reaching the step goal | 10 |
| A present it brings | 10 |

- A level takes **70 points**, and at most **200 points a day** count. After that, caring for it shows "XP full today". The limit starts again at midnight, so it needs the right date.
- Feeding only works, and only earns points, while food is below 90.
- It's a **baby** at first, a **child** from level 5 and **grown up** from level 15. The highest level is 120.
- If it grows while it's asleep, it waits and evolves after waking up.
- A pet from version 0.6 keeps its age: a child starts at level 5, a grown-up one at level 15. From older versions it starts as a baby at level 1. Love and settings stay.

The numbers are in `display/pet.h` (`LEVEL_…`, `EARN_…`). To see it evolve without growing, send `E` to the display chip's USB port from any serial terminal.

### Outfits

Levels unlock 112 things to wear, a new one at almost every level. Open **Settings > Pet > Outfit** and use yellow and blue to look through them. Green (**Wear**) puts one on. Locked ones are dark shapes with the level they need.

They come in four kinds, and the rarer ones need higher levels:

**Common, levels 2 to 41**

![38 common outfits](../pictures/outfits_common.png)

**Rare, levels 42 to 78**

![37 rare outfits](../pictures/outfits_rare.png)

**Very rare, levels 79 to 102**

![24 very rare outfits](../pictures/outfits_very_rare.png)

**Legendary, levels 103 to 115**

![13 legendary outfits](../pictures/outfits_legendary.png)

- The princess changes into the dresses. The gold nugget gets something that matches, such as a hat, a bag or a scarf.
- A new outfit is put on right away. Press any button to skip the show.
- A pet that already has a higher level has all the outfits up to it.
- **From version 0.9 or older:** many of the first 18 outfits now need a higher level, so some of them lock again until the pet gets there.
- A new pet after a star starts without any.

The levels are in `display/pet.c` (`outfit_level`), the drawings in `gen_art.py`. To see the show without changing anything, send `U` to the display chip's USB port from any serial terminal; each time brings the next outfit.

### Steps

Carry the board with you while it's on, and it counts your steps. **Settings > Extras > Steps** shows today and the six days before. Green changes the goal: 3,000, 6,000, 8,000 or 10,000.

- Every **200 steps** earn a point, every 1,000 make it happier, and reaching the goal earns 10 more points.
- It starts counting after eight regular steps, so picking the board up or shaking it doesn't count.

### Your own photos

There's a photo album for your own pictures. It appears in Settings once you've built the firmware with some:

1. Put `.jpg` files in `apps/nuggetpet/photos/`, and short `.mp4` films in `apps/nuggetpet/films/` if you like.
2. In `apps/nuggetpet`, run `pip install pillow av`, then `python3 gen_photos.py`.
3. Build and flash as usual.

Then open **Settings > Pet > Your photos**. Yellow and blue go through them, red goes back, and holding the board sideways turns them. A file name that ends in a dash and an outfit's code name, like `7-satin.jpg`, also puts the photo behind that outfit's **Photo** button. The code names are in `display/pet.h`.

There's room for about 30 photos at roughly 16 KB each. The build stops if they don't fit. Your photos stay on your computer, because Git ignores them. They are inside the `.uf2` file you build, though, so don't share that file.

### Getting sick, dying and starting again

- **Sick:** after 24 hours without care while food or fun is at its lowest. That's about 29 hours for a pet that was full.
- **Better:** four feeds or hugs, once food and fun are both at 30 or more. It's too weak to play.
- **A star:** after 24 more hours of being sick. The screen shows its level and the days you had together. A day counts when the board was on that day. Press green (**Hug**) to start a new pet.
- A new pet starts as a baby at level 1 with no love. The settings, alarm, Wi-Fi, recordings and the place in the love notes stay.
- Only time when the board is **on and the pet is awake** counts. Switched off for 3 days or more, it comes back sick, but never as a star.

**While it's off**, food and fun drop a point every 8 minutes, but not below 25, and it rests. After 20 hours or more it greets you with "I missed you!". This needs the clock, so if the time was lost, it happens once the clock is right again.

The limits are at the top of `display/pet.h` (`LIFE_EMPTY`, `LIFE_ILL`, `LIFE_AWAY`), in minutes.

## The phone page

1. Join the Wi-Fi network **Nugget** with the password you chose. The phone may warn that it has no internet. That's right: stay connected.
2. Open `http://192.168.4.1`.

You can look after the pet, press the gift's buttons, choose the lights, set or stop the alarm, control the radio, use a Game Boy pad, and send a note of up to 160 characters. Up to 8 unread notes are kept. The button at the top switches between English and Vietnamese.

## Radio

1. On the phone page, press **Add a Wi-Fi with internet** (**Thêm Wi-Fi có internet**), pick a 2.4 GHz network and type its password. The module stores it so you only do this once per place.
2. Press play on the phone or on the Radio page.

It remembers eight networks and joins one that's nearby, starting with the last one that worked. **Forget** on the phone page removes one. A phone's hotspot is added the same way. If it isn't in the list, choose **Other** and type its name. An iPhone's hotspot needs "Maximize Compatibility" switched on, because the module only knows 2.4 GHz, and its screen kept open until the music starts.

The lights flash with the music. It joins your Wi-Fi only while the radio is on. The alarm, a game, the recorder and the talk-back game stop the music, and it doesn't start again by itself.

## Weather

On the phone page, under **Weather** (**Thời tiết**), type a city and press **Save city**. Add the country or region after a comma if there are several, like `Paris, Texas`. The page shows which place was found. An empty name removes it.

The pet looks about once an hour. It joins a saved network for a few seconds when no phone is on its own network, or looks while the radio plays. So the first weather comes shortly after your phone leaves. It shows °C in Vietnamese and °F in English. Weather older than three hours disappears.

The data comes from [Open-Meteo](https://open-meteo.com) (CC BY 4.0), which is free for non-commercial use and needs no account. It gets the city's name, its position to about a kilometre and your internet address, over a connection that isn't encrypted. Nothing is sent until someone types a city.

## Songs without Wi-Fi

Put your own songs on the board, plugged in by USB:

```bash
python3 -m pip install av numpy pyserial
python3 load_songs.py songs_folder
```

It reads MP3, M4A, WAV and FLAC, but not songs locked to a streaming subscription. About 25 minutes fit, or 13 with `--better`, and at most 31 songs. `--check` only says whether they fit. Loading replaces the songs that were there, and **the first time also overwrites what the maker's firmware kept in that part of the main chip's memory**, so back it up first. Use only music you own.

The songs are a station called **Songs • No Wi-Fi**, just before the first one. Previous, Next and Random move between them, and going past either end returns to the radio. They also start by themselves when you press play and there's no Wi-Fi module, no saved network or none in reach. That last one takes 25 to 45 seconds.

## Alarm

One daily alarm. It gets louder even when the pet is muted, and the lights brighten. It rings up to 6 times, 5 minutes apart. **It can't ring when the board is switched off.**

The clock has to be right for this, and it sets itself:

- **From a phone:** opening the phone page gives the pet the phone's time and time zone, with the next two daylight saving changes.
- **From the internet:** once it knows a time zone and a Wi-Fi network, it asks `pool.ntp.org` when the clock was lost, and when the radio starts. It waits while a phone is on the pet's own network.
- **From a computer:** `python3 set_clock.py` still works.

A clock less than 20 seconds off is left alone.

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

Only useful once you've added your own voice clips. Open **Settings > Pet > Secret phrase** and say the same short sentence four times. From then on, the princess uses the clips only after she hears you say it: hold blue on the pet page and speak. She keeps them for 10 minutes.

Five buttons, pressed within five seconds on the pet page, end it early: feed, hug, play, hug, feed. That's the example in the code, so change it in `her_code()` in `display/main.c`.

The princess can say a phrase each time, so you know which one happened:

| | Vietnamese | English |
|---|---|---|
| **On**, then your clips | "Đúng mật mã rồi! Bất ngờ nè!" | "Secret unlocked! Surprise!" |
| **Off**, by the buttons | "Suỵt! Giữ bí mật nhé!" | "Shh! It's our secret!" |

To hear them, make her voice on a Mac with `python3 gen_princess.py say`, then build again. Change the words in `SIGNALS` in that file. Without her voice, on goes straight to your clips, and off plays her hello. When the 10 minutes run out she switches back quietly.

It compares the words and the sound of the voice. It's a toy, not a lock.

## The Maestro board

It uses the Orca connector, so it takes the Wi-Fi module's place there unless you wire it beside it. See [Hardware](HARDWARE.md#other-orca-modules).

## Recorder

10 recordings of up to 60 seconds, kept on the board.
