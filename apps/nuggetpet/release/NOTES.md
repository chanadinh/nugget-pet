> [!NOTE]
> **Tested on our own FREE-WILi OG.** What runs there is the gift version: nearly the same code, plus its private voice, so not this exact file. Not yet tried for real: getting sick, dying and starting again (tested in a simulator), the learned battery run, switching off when empty, the secret sentence, headphones, songs without Wi-Fi, switching between several Wi-Fi networks, and setting the clock or the city from a phone. Back your board up first.

**New:** the pet can get sick and die, and Hug starts a new one. Its needs run down over hours, not minutes. It can't die while the board is off, and it says it missed you after about a day. Your pet carries over from older versions. Update the Wi-Fi module's `page.html` too, so the phone page can show when it's sick.

Ready-made, no build tools needed. No recorded voices are included: the pets chirp.

- `nugget-pet-….zip`: the firmware for both chips, the display bootloader, the Wi-Fi module's files, and the licences. **Start with `INSTALL.md`.**
- `SHA256SUMS`: to check your download.

GitHub built these files from the tagged source.

For the **FREE-WILi OG** only. It replaces the firmware the board came with. The Wi-Fi module also needs MicroPython, which you download from its own site.

**Tried it?** Please [open an issue](https://github.com/chanadinh/nugget-pet/issues) and say what worked and what didn't.
