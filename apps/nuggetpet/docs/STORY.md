# From the first test to a singing pet

This was built with [Claude Code](https://claude.com/claude-code), in many small versions, each tried on the real board. Here is how it went, including what didn't work.

## 1. Making the board ours

It began with a plain question: is the board connected? The first apps were small ones running on the maker's firmware. They worked, but a gift should switch on and simply *be* the gift, with no menus around it.

So we went for full custom firmware, on the maker's published board code. First came a complete copy of both chips' memory. Then a test program to prove the screen, sound, lights, buttons and power-off. Only then the pet.

## 2. A pet

The first pet was a gold nugget with three needs, five hearts and a handful of faces, drawn entirely by a Python script. Then Vietnamese, with every accent, and notes that open when the hearts fill up.

Later it got a second character. Each has its own colour, lights and sounds. The nugget's voice is made from tones, 28 of them.

## 3. Voice and recorder

The microphone and speaker made a voice recorder possible, and then the talk-back game: hold a button, speak, and it repeats you, squeakier. Voice clips are packed four to one, because uncompressed they nearly filled the space for the program.

## 4. Clock, motion and radio waves

The board has a clock chip, a motion sensor and two radios. The clock brought the date and an alarm. The motion sensor brought sliding and dizziness.

The radios were harder to put to use. We listened for anything at all, and heard nothing until someone held a car key next to the board and pressed it: ten clear signals. That proved the antenna worked, so we wrote a receiver for a garden thermometer. No real one ever came, the weather arrived over Wi-Fi instead, and we took the receiver out on the way to 1.0.

## 5. Game Boy

[Peanut-GB](https://github.com/deltabeard/Peanut-GB) runs original Game Boy games at 59.7 frames a second, with sound. Tilting the board is the arrow pad. Real games showed two stutters that the test ones hadn't. One came from a game that uses its save memory as scratch paper, which had us writing to flash constantly.

## 6. The Wi-Fi module that kept freezing

This took the longest. The module joined Wi-Fi, served a page, and froze, sometimes after seconds and sometimes after minutes.

What we tried that **didn't** fix it: waiting longer before joining, resetting its flash chip first, and cutting the power completely. It also always woke in loading mode, so we taught the main processor to start it.

The answer came from a crash report. The chip had tried to run an instruction that wasn't what its memory really held. It was **misreading its own flash while the radio was on**. Slowing the flash from 80 to 20 MHz stopped the crashes.

With MicroPython on it, the pet got its own network, and a phone page for care, notes, lights, the alarm and a game pad.

## 7. Radio

The first idea was a video player. Music turned out to be the better one.

- **Could it decode MP3?** The chip has no hardware for it. With a faster multiply, it takes 55% of one processor.
- **Could the module send fast enough?** Yes: 180 test blocks out of 180 arrived intact at 460800 baud.
- **First listen:** it played, but "a bit off". The display chip was dropping the ends of messages.
- **Second listen:** better, still a bit off. The main chip was standing still whenever the other one drew.
- **Third listen:** right.

Then the pet learned to sing along, and the song name, six stations and a radio page followed.

## 8. Sharing it

The original was made for one person. This is the same firmware with one thing left out: the recorded voice, which is private. There are places to put your own. See [Make it yours](../../../.github/README.md#make-it-yours).

## Ideas we dropped

- **FM radio:** the board's radios can't tune to it.
- **A language model on the module:** far too little memory.
- **Showing a work chat status on the lights:** it needed software or permissions on the work computer. The lights got colours you pick by hand instead.
- **USB headset:** a detour we stopped before building.

## Still open

- Hours-long radio listening
- Installing the exact release file on a second board
