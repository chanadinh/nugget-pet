> [!NOTE]
> **Tested on our own FREE-WILi OG.** What runs there is the gift version: nearly the same code, plus private things of its own, such as its voice and photos, so not this exact file. Not yet tried for real: growing up from real care (the animation itself has played on our board), the step counter on real walks, getting sick, dying and starting again (tested in a simulator), the learned battery run, switching off when empty, the secret sentence, songs without Wi-Fi, switching between several Wi-Fi networks, and setting the clock or the city from a phone. Back your board up first.

**Tidied up on the way to 1.0:**

- Removed the wireless thermometer and the headphone output. Both needed extra hardware and were never tried with it. The weather still comes from the internet.
- Removed their test commands and pictures that nothing used.

**Updating from 0.10:** the pet, its level, settings, recordings and songs stay. If the radio was set to headphones, it plays on the speaker again. The Wi-Fi module's files are the same as in 0.5.0; update them if yours are older.

Ready-made, no build tools needed. No recorded voices are included: the pets chirp.

- `nugget-pet-….zip`: the firmware for both chips, the display bootloader, the Wi-Fi module's files, and the licences. **Start with `INSTALL.md`.**
- `SHA256SUMS`: to check your download.

GitHub built these files from the tagged source.

For the **FREE-WILi OG** only. It replaces the firmware the board came with. The Wi-Fi module also needs MicroPython, which you download from its own site.

**Tried it?** Please [open an issue](https://github.com/chanadinh/nugget-pet/issues) and say what worked and what didn't.
