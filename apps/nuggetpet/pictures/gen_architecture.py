#!/usr/bin/env python3
"""Draws architecture.svg (how the parts fit together) and hardware.svg (chips and pins)."""
import html
import pathlib

W = 1400
INK, SOFT = "#fff4fa", "#d9b8cf"
out = []


def text(x, y, words, size=17, fill=INK, bold=False, anchor="start"):
    out.append(f'<text x="{x}" y="{y}" font-size="{size}" fill="{fill}" text-anchor="{anchor}"'
               f'{" font-weight=\"700\"" if bold else ""}>{html.escape(words)}</text>')


def box(x, y, w, h, edge, title, lines, under=""):
    out.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="16" fill="#4a2247" stroke="{edge}" stroke-width="3"/>')
    text(x + 18, y + 32, title, 20, edge, True)
    y += 32
    if under:
        y += 24
        text(x + 18, y, under, 15, SOFT)
    for i, l in enumerate(lines):
        text(x + 18, y + 32 + i * 27, l, 16)


def arrow(x1, y1, x2, y2, color, both=False):
    out.append(f'<line x1="{x1}" y1="{y1}" x2="{x2}" y2="{y2}" stroke="{color}" stroke-width="4" marker-end="url(#a)"'
               f'{" marker-start=\"url(#a)\"" if both else ""}/>')


def save(name, h, label):
    (pathlib.Path(__file__).parent / name).write_text(
        f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W} {h}" width="{W}" height="{h}" role="img" aria-label="{label}" '
        'font-family="-apple-system, Segoe UI, Helvetica, Arial, sans-serif">'
        '<defs><marker id="a" viewBox="0 0 10 10" refX="7" refY="5" markerWidth="4.5" markerHeight="4.5" orient="auto-start-reverse">'
        f'<path d="M0 0 10 5 0 10z" fill="{INK}"/></marker></defs>'
        f'<rect width="{W}" height="{h}" rx="24" fill="#2c1029"/>' + "\n".join(out) + "</svg>\n")


GOLD, PINK, GREEN, BLUE = "#ffc83c", "#ff8fc0", "#6fdc82", "#7cc4ff"
text(40, 54, "Nugget pet: how the parts fit together", 30, INK, True)
text(40, 104, "OUTSIDE", 15, SOFT, True)
text(390, 104, "WI-FI MODULE", 15, SOFT, True)
text(760, 104, "FREE-WILi OG BOARD", 15, SOFT, True)

box(40, 124, 230, 122, BLUE, "Phone", ["Page in the browser,", "no app needed"])
box(40, 290, 230, 122, BLUE, "Radio station", ["MP3 stream and", "song names"])
box(40, 620, 230, 122, GREEN, "Thermometer", ["Optional, outdoors.", "Not tried for real yet"])

box(390, 124, 250, 288, PINK, "ESP32-C6", ["Its own Wi-Fi network", "Web page and controls", "Joins your Wi-Fi for radio", "Fetches the MP3 stream", "Reads the song names", "Stores Wi-Fi passwords"], "MicroPython: main.py")

box(760, 124, 250, 288, GOLD, "Main RP2040", ["Decodes MP3 (Helix)", "Keeps 48 KB of music ready", "Keeps unread notes", "Passes messages on", "Installs the display program", "Starts the module"], "C, 200 MHz: main/")
box(760, 620, 250, 122, GREEN, "2 × CC1101 radios", ["Listen only,", "never transmit"])

box(1130, 124, 230, 288, GOLD, "Display RP2040", ["The pet and its moods", "Every screen", "Plays the sound", "Game Boy player", "Alarm and recorder", "Saves everything"], "C, 200 MHz: display/")
box(1130, 494, 230, 248, PINK, "What you touch", ["Screen, 320 × 240", "Five buttons", "Seven lights", "Speaker, microphone", "Tilt sensor, clock", "Battery charger"])

arrow(282, 185, 378, 185, BLUE, True)
text(330, 172, "Wi-Fi", 15, SOFT, anchor="middle")
arrow(282, 351, 378, 351, BLUE)
text(330, 338, "internet", 15, SOFT, anchor="middle")
arrow(652, 268, 748, 268, PINK, True)
text(700, 224, "serial", 15, SOFT, anchor="middle")
text(700, 246, "460800", 15, SOFT, anchor="middle")
arrow(1022, 268, 1118, 268, GOLD, True)
text(1070, 224, "serial", 15, SOFT, anchor="middle")
text(1070, 246, "12.5 M", 15, SOFT, anchor="middle")
arrow(282, 681, 748, 681, GREEN)
text(515, 668, "433.92 MHz", 15, SOFT, anchor="middle")
arrow(900, 608, 900, 424, GREEN)
arrow(1245, 424, 1245, 482, PINK, True)

out.append(f'<rect x="40" y="456" width="780" height="118" rx="16" fill="none" stroke="{SOFT}" stroke-width="2" stroke-dasharray="7 7"/>')
text(60, 488, "The path of a song", 18, INK, True)
text(60, 518, "station  →  MP3 blocks with checksums  →  decoded on the main chip  →  44.1 kHz sound  →  speaker", 16)
text(60, 548, "The pet's mouth follows the loudness of the part being played right now.", 16, SOFT)

save("architecture.svg", 800, "Phone, radio station and thermometer connect through the Wi-Fi module and radios to the two processors")

def hardware():
    """The chips and the pins between them. From docs/hardware/pinmap.md."""
    out.clear()
    text(40, 54, "Hardware design: chips, buses and pins", 30, INK, True)
    text(40, 84, "Numbers are RP2040 GPIO pins. Both processors have 264 KB RAM and 16 MB flash.", 16, SOFT)

    def chip(x, y, w, name, what, edge):
        out.append(f'<rect x="{x}" y="{y}" width="{w}" height="62" rx="12" fill="#4a2247" stroke="{edge}" stroke-width="2.5"/>')
        text(x + 14, y + 26, name, 17, edge, True)
        text(x + 14, y + 49, what, 14.5)

    def wire(x1, x2, y, bus, pins, color, both=True):
        arrow(x1, y, x2, y, color, both)
        mid = (x1 + x2) / 2
        text(mid, y - 11, bus, 14.5, INK, anchor="middle")
        text(mid, y + 23, pins, 14, SOFT, anchor="middle")

    def cpu(x, name, under):
        out.append(f'<rect x="{x}" y="120" width="170" height="790" rx="16" fill="#5a2a2f" stroke="{GOLD}" stroke-width="3"/>')
        text(x + 85, 480, name, 22, GOLD, True, "middle")
        text(x + 85, 508, "RP2040", 18, INK, True, "middle")
        text(x + 85, 534, "200 MHz", 15, SOFT, anchor="middle")
        text(x + 85, 558, under, 15, SOFT, anchor="middle")

    cpu(430, "Main", "own USB serial port")
    cpu(800, "Display", "own USB serial port")
    rows = [("ESP32-C6 module", "Wi-Fi, 2.4 GHz only", PINK, "UART1", "TX 8, RX 9", True),
            ("iCE40 FPGA", "routes the connector", PINK, "control", "23, 24, 29", True),
            ("CC1101 radio 0", "sub-GHz, listen only", GREEN, "SPI + signal", "4, 6, 7, CS 5, 20", True),
            ("CC1101 radio 1", "sub-GHz, listen only", GREEN, "SPI + signal", "4, 6, 7, CS 18, 21", True)]
    for i, (n, w, c, b, p, both) in enumerate(rows):
        y = 140 + i * 100
        chip(40, y, 210, n, w, c)
        wire(262, 418, y + 31, b, p, c, both)
    out.append(f'<rect x="40" y="580" width="378" height="330" rx="16" fill="none" stroke="{SOFT}" stroke-width="2" stroke-dasharray="7 7"/>')
    text(58, 614, "20-pin expansion connector", 18, INK, True)
    for i, l in enumerate(["The Wi-Fi module plugs in here.", "Lines pass through the FPGA and level shifters.", "",
                           "UART1:  8, 9, flow control 10, 11", "SPI1:  12, 13, 14, 15", "I2C0:  16, 17", "GPIO:  in 26, out 27", "",
                           "This app uses only the UART."]):
        text(58, 646 + i * 28, l, 15.5, SOFT if i in (0, 1, 8) else INK)

    wire(612, 788, 300, "UART0, 12.5 Mbaud", "0, 1, flow 2, 3", GOLD)
    wire(612, 788, 400, "restart", "main pin 28", GOLD, False)
    arrow(788, 640, 612, 640, GOLD)
    text(700, 629, "loading-mode lock", 14.5, INK, anchor="middle")
    text(700, 663, "display pin 8", 14, SOFT, anchor="middle")

    right = [("ST7789 screen", "320 × 240 colour", PINK, "SPI1", "10, 11, CS 13, DC 12, light 25", False),
             ("Speaker", "MAX98357A amp", PINK, "I2S", "4, 5, 6", False),
             ("Microphone", "digital", PINK, "PDM", "17, 29", True),
             ("Seven lights", "WS2812", PINK, "one wire", "7", False),
             ("LIS3DH", "tilt and shake", BLUE, "I2C1, 0x19", "26, 27", True),
             ("MCP7940", "clock and date", BLUE, "I2C1, 0x6F", "26, 27", True),
             ("BQ25896", "battery charger", BLUE, "I2C1, 0x6B", "26, 27", True)]
    for i, (n, w, c, b, p, both) in enumerate(right):
        y = 130 + i * 98
        chip(1220, y, 150, n, w, c)
        wire(982, 1208, y + 31, b, p, c, both)
    chip(1220, 816, 150, "Five buttons", "gray to red", GREEN)
    arrow(1208, 847, 982, 847, GREEN)
    text(1095, 836, "active low", 14.5, INK, anchor="middle")
    text(1095, 870, "14, 15, 22, 23, 24", 14, SOFT, anchor="middle")
    save("hardware.svg", 950, "The chips on the board, the buses between them and the pins they use")


hardware()
