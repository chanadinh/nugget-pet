# Changelog

## 0.12

![Morning rain, a sunny day, an evening gift and a night with stars](pictures/day.png)

- **Day and night.** A window shows the sun, the moon and the weather, and the room changes colour from morning to night.
- **Little surprises.** Now and then the pet finds a flower, dances, meets a butterfly or fireflies, puts up an umbrella in the rain, plays in the snow, yawns when it's late, or brings you a present.

## 0.11

A tidy-up on the way to 1.0. Removed:

- **The wireless thermometer.** It needed a separate sensor and was only ever tested with made-up signals. The weather comes from the internet, as before.
- **Headphones through an I2S sound board.** It was never tried with a real one. The radio plays on the speaker.
- **The test commands** `WEATHER`, `LEVELS`, `SWEEP`, `HEAR` and `TONE` on the main chip's USB port.
- **Pictures that nothing used,** about 85 KB.

Saved pets still load. If the radio was set to headphones, it now plays on the speaker.

## 0.10

![Twelve of the 112 outfits, from pajamas at level 9 to a gold crown at level 115](pictures/outfits.png)

- **112 outfits** instead of 18: common, rare, very rare and legendary. [See them all](docs/GUIDE.md#outfits). Look through them freely, then press **Wear** for the one you like.
- **It counts your steps.** Walking earns points, and there's a daily goal and a week at a glance.
- **More levels.** They now go to 120, and 200 points a day count instead of 100. It says so when the day's points are full.
- **An album for your own photos and short films.** You add them when you build it, and they stay on your computer.

![The steps page, the new Wear button, and the pet saying that today's points are full](pictures/steps_wear_xp.png)

## 0.9

![The four groups of settings: Pet, Sound, Extras and Device](pictures/settings.png)

- **New settings.** Four groups with icons instead of one long list, so nothing scrolls. Gray jumps to the next group, and the volume is a row of bars.

## 0.8

- **Outfits to unlock** with levels, for both characters. Choose one under **Settings > Outfit**; the ones still locked are dark shapes.
- **Levels arrive with a show.** A star drops in with the new number, and when there's something new to wear, a present falls down, shakes and bursts open.

![A star with the new level, a present, and the pet in a new outfit](pictures/level_up.gif)

## 0.7

![It turns into light, flickers between two shapes, and bursts into a bigger one with rings, hearts and confetti](pictures/evolution.gif)

- **It evolves.** Growing up is now a six-second show, with a rising tune and flickering lights.
- **Levels.** Feeding, hugs, playing and talking earn points. It becomes a child at level 5 and grown up at level 15, and levels go on to 99. With good daily care that's about 4 days and 2 weeks.

![A baby, a child and grown up, with their levels](pictures/growing.png)

## 0.6

- **It grows up,** from a baby with a pacifier to a child to the grown-up character. After a star, a new baby starts again.
- **The nugget really rolls** when you tilt the board, staying on the ground and turning as far as it travels.

## 0.5

![Sick, a star, and back after a day away](pictures/life.png)

- **It lives and dies, like a real virtual pet.** Left alone for about a day, it gets sick. Feed it and hug it to make it better. After another day without help it becomes a star, and Hug starts a new life. One visit a day keeps it well.
- **It can't die while the board is off.** It's a bit hungry when you come back, and after about a day away it says it missed you.
- **Calmer needs.** From full, it takes about five hours to get hungry. Before, it was less than half an hour.

## 0.4

- **The clock sets itself**, from a phone that opens the page or from the internet, daylight saving included. Before, switching the board fully off could lose the time until a computer set it again.
- **Today's weather over Wi-Fi.** Type a city on the phone page, and the temperature and sky appear under the date.

## 0.3

- **Your own songs, without Wi-Fi.** About 25 minutes of your music, or 13 in better quality, stored on the board. It's a station like the others, and it takes over when there's no Wi-Fi.
- **It remembers eight Wi-Fi networks** with their passwords and joins one that's nearby. A phone's hotspot is one of them.
- **The phone page speaks English** as well as Vietnamese. Each phone keeps its own choice.
- **The opening also plays when you switch on with gray.** Holding the button used to skip it.

## 0.2

![The opening, the princess, one list of settings, the stats page, the battery page, and the gold nugget's colours](pictures/new.png)

- **The princess** is here: the character the gift was made with, next to the gold nugget. The settings and the phone page take on the colour of whoever you pick.
- **An opening** with stars, hearts, lights and a little tune.
- **Thirty radio stations** and a random button. The seven lights flash with the beat.
- **Your phone's hotspot as a backup** when the home Wi-Fi isn't there.
- **A battery that learns itself.** It measures one run from full to empty, then gives a better percentage and the time left. It saves and switches off by itself when empty.
- **A stats page:** how busy each chip is, memory, storage, Wi-Fi and battery.
- **All settings in one list.**
- **A secret sentence** you teach it. Your own recorded voice clips play only after it hears you say it.
- **Headphones** through an I2S sound board, and **a music meter** on the Maestro board's lights.
