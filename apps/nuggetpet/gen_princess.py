"""The Princess's own voice, made with this Mac's speech voices (Linh, Samantha), in display/princess.c.

    python gen_princess.py say     speaks the lines below into voice_princess/
    python gen_princess.py         packs voice_princess/*.wav

The recorded voice in voice_clips/ is only used after the gift has heard the voice it knows (who.c).
Needs macOS for the first and numpy for both.
"""
import concurrent.futures
import pathlib
import subprocess
import sys
import tempfile
import wave
import numpy as np
from gen_voice import ACTIONS, LONGEST, RATE, clip, pack, read

HERE = pathlib.Path(__file__).parent
FOLDER = HERE / "voice_princess"
HIGHER = 1.17                                    # a small princess
VOICES = {"vi": ("Linh", 165), "en": ("Samantha", 165)}
LINES = {
    "vi": {
        "HELLO": ["Chào bạn!", "A, bạn đây rồi!", "Mình là công chúa đây!"],
        "EAT": ["Ngon quá!", "Măm măm, cảm ơn bạn!", "Món này ngon ghê!"],
        "HUG": ["Ôm mình nữa đi!", "Ấm quá!", "Thích quá đi!"],
        "PLAY": ["Vui quá!", "Chơi nữa nha!", "Mình thắng rồi!", "Yeah! Hay quá!"],
        "SLEEP": ["Chúc ngủ ngon!", "Mình đi ngủ đây!"],
        "NO": ["Không đâu!", "Thôi mà!", "Hứ!"],
        "NEEDY": ["Bạn ơi, chơi với mình đi!", "Mình đói rồi!", "Bạn đâu rồi?"],
        "LOVE": ["Mình thương bạn lắm!", "Tim mình đầy rồi nè!"],
        "RANDOM": ["Hôm nay bạn thế nào?", "Nhớ uống nước nha!", "Mình đang nghĩ tới bánh kem.", "Vương miện của mình có đẹp không?",
                   "Bạn giỏi lắm!", "La la la!", "Cười lên nào!", "Hôm nay trời đẹp ghê!", "Nghỉ tay một chút đi!", "Mình thích màu hồng!"],
        "ALARM": ["Dậy đi bạn ơi! Sáng rồi!", "Tới giờ rồi! Dậy thôi!"]},
    "en": {
        "HELLO": ["Hello there!", "Oh, there you are!", "It's me, the princess!"],
        "EAT": ["Yummy!", "Mmm, thank you!", "That is so good!"],
        "HUG": ["Hug me again!", "So warm!", "I like that!"],
        "PLAY": ["That was fun!", "Let's play again!", "I won!", "Yay!"],
        "SLEEP": ["Good night!", "Time for my royal nap."],
        "NO": ["No thank you!", "Stop it!", "Hmph!"],
        "NEEDY": ["Come and play with me!", "I am hungry!", "Where are you?"],
        "LOVE": ["I like you so much!", "My heart is full!"],
        "RANDOM": ["How is your day?", "Don't forget to drink water!", "I am thinking about cake.", "Do you like my crown?",
                   "You are doing great!", "La la la!", "Smile for me!", "What a lovely day!", "Take a little break!", "Pink is my favourite colour!"],
        "ALARM": ["Wake up! It's morning!", "It's time! Wake up, wake up!"]},
}
# Said when the secret sentence was right, and when the secret buttons were.
SIGNALS = {"vi": ["Đúng mật mã rồi! Bất ngờ nè!", "Suỵt! Giữ bí mật nhé!"], "en": ["Secret unlocked! Surprise!", "Shh! It's our secret!"]}


def speak(job):
    path, voice, speed, text = job
    with tempfile.TemporaryDirectory() as d:
        subprocess.run(["say", "-v", voice, "-r", str(speed), "-o", f"{d}/a.wav", "--data-format=LEI16@22050", text], check=True)
        x, rate = read(f"{d}/a.wav")
    loud = np.flatnonzero(np.abs(x.astype(int)) > 400)
    rate = int(rate * HIGHER)                    # faster and higher together
    y = clip(x, rate, max(0, loud[0] / rate - 0.03), min(len(x), loud[-1]) / rate + 0.06)
    with wave.open(str(path), "wb") as w:
        w.setparams((1, 2, RATE, 0, "NONE", ""))
        w.writeframes(y.tobytes())


def main():
    if sys.argv[1:] == ["say"]:
        FOLDER.mkdir(exist_ok=True)
        jobs = [(FOLDER / f"{l}_{a.lower()}_{i:02}.wav", *VOICES[l], t) for l in LINES for a in ACTIONS for i, t in enumerate(LINES[l][a])]
        jobs += [(FOLDER / f"{l}_signal_{i:02}.wav", *VOICES[l], t) for l in LINES for i, t in enumerate(SIGNALS[l])]
        with concurrent.futures.ThreadPoolExecutor(6) as ex:
            list(ex.map(speak, jobs))
    defs, tables, counts, signals, total = [], [], [], [], 0
    for l in LINES:
        row = []
        for i in range(len(SIGNALS[l])):
            path = FOLDER / f"{l}_signal_{i:02}.wav"
            y, rate = read(path)
            assert rate == RATE and 0 < len(y) <= LONGEST, path
            total += len(y)
            defs.append(f"static const uint8_t {path.stem}[] = {{{','.join(map(str, pack(y)))}}};")
            row.append(f"{{{path.stem}, {len(y)}}}")
        signals.append(f"{{ {', '.join(row)} }}")
        rows, sizes = [], []
        for a in ACTIONS:
            row = []
            for i in range(len(LINES[l][a])):
                path = FOLDER / f"{l}_{a.lower()}_{i:02}.wav"
                y, rate = read(path)
                assert rate == RATE and 0 < len(y) <= LONGEST, path
                total += len(y)
                defs.append(f"static const uint8_t {path.stem}[] = {{{','.join(map(str, pack(y)))}}};")
                row.append(f"{{{path.stem}, {len(y)}}}")
            rows.append(f"        [SAY_{a}] = {{ {', '.join(row)} }},")
            sizes.append(len(row))
        tables.append("    {\n" + "\n".join(rows) + "\n    },")
        counts.append("{ " + ", ".join(map(str, sizes)) + " }")
    (HERE / "display/princess.h").write_text(
        "/* Generated by gen_princess.py: [0] Vietnamese, [1] English */\n#ifndef PRINCESS_H\n#define PRINCESS_H\n#include \"voice.h\"\n"
        "#define PRINCESS_MOST 10\nextern const clip_t princess_clip[2][SAY_COUNT][PRINCESS_MOST];\n"
        "extern const uint8_t princess_count[2][SAY_COUNT];\nextern const clip_t princess_signal[2][2];     /* the secret: on, off */\n#endif\n")
    (HERE / "display/princess.c").write_text(
        '/* Generated by gen_princess.py */\n#include "princess.h"\n' + "\n".join(defs)
        + "\nconst clip_t princess_clip[2][SAY_COUNT][PRINCESS_MOST] = {\n" + "\n".join(tables) + "\n};\n"
        + f"const uint8_t princess_count[2][SAY_COUNT] = {{ {', '.join(counts)} }};\n"
        + f"const clip_t princess_signal[2][2] = {{ {', '.join(signals)} }};\n")
    print(f"{len(defs)} clips, {total / RATE:.0f} s, {total // 2048} KB")


if __name__ == "__main__":
    main()
