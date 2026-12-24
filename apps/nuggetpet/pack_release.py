"""Put the built firmware, the Wi-Fi module's files, install steps and licences in one zip.

    python3 pack_release.py <output folder> <version>

Build nuggetpet and bl_display first. GitHub runs this for every release.
"""
import hashlib, pathlib, re, sys, zipfile

APP = pathlib.Path(__file__).resolve().parent
ROOT = APP.parents[1]
SDK = pathlib.Path.home() / ".pico-sdk/sdk/2.3.0"
APACHE = pathlib.Path("/usr/share/common-licenses/Apache-2.0")     # on Ubuntu, where GitHub builds
MINE = re.compile(rb"/Users/|/home/[a-z]")                          # a builder's own folders


def first_comment(path):
    """The licence comment at the top of a file."""
    return "\n".join(re.findall(r"/\*.*?\*/", path.read_text(), re.S)[:2]) + "\n"


def main(out, version):
    files = {
        "nuggetpet_main.uf2": ROOT / "build/apps/nuggetpet/nuggetpet_main.uf2",
        "display_bootloader.uf2": ROOT / "build/apps/bl/bl_display.uf2",
        "tools/fw.py": ROOT / "tools/fw.py",
        "tools/load_songs.py": APP / "load_songs.py",
        "module/load_gift.py": APP / "module/load_gift.py",
        "module/wifi_password.py": APP / "module/wifi_password.py",
        "module/gift/main.py": APP / "module/gift/main.py",
        "module/gift/page.html": APP / "module/gift/page.html",
        "INSTALL.md": APP / "release/INSTALL.md",
        "licences/LICENSE-board-code.txt": ROOT / "LICENSE",
        "licences/NOTICE-board-code.txt": ROOT / "NOTICE",
        "licences/THIRD-PARTY-board-code.md": ROOT / "THIRD-PARTY-NOTICES.md",
        "licences/THIRD-PARTY-nugget-pet.md": APP / "THIRD-PARTY.md",
        "licences/Helix-MP3-RPSL.txt": APP / "main/helix/LICENSE-RPSL.txt",
        "licences/DejaVu-font.txt": APP / "fonts/LICENSE_DEJAVU",
        "licences/Pico-SDK.txt": SDK / "LICENSE.TXT",
        "licences/TinyUSB.txt": SDK / "lib/tinyusb/LICENSE",
        "licences/Apache-2.0.txt": APACHE,
    }
    data = {}
    for name, path in files.items():
        if path == APACHE and not path.exists():
            print("left out here: Apache-2.0.txt (GitHub's build has it)")
            continue
        data[name] = path.read_bytes()
    data["licences/Peanut-GB-and-minigb_apu-MIT.txt"] = (
        first_comment(APP / "display/peanut_gb.h") + "\n" + first_comment(APP / "display/minigb_apu.c")).encode()
    data["licences/SOURCE.txt"] = (
        f"The source of this version, with the changed Helix MP3 decoder (RPSL 1.0):\n"
        f"https://github.com/chanadinh/nugget-pet/tree/{version}\n"
        f"https://github.com/chanadinh/nugget-pet/tree/{version}/apps/nuggetpet/main/helix\n\n"
        "The C library is newlib: https://sourceware.org/newlib/COPYING.NEWLIB\n").encode()
    for name, b in data.items():
        if name.endswith(".uf2") and MINE.search(b"".join(b[i + 32:i + 288] for i in range(0, len(b), 512))):
            sys.exit(f"{name} has a folder name of the computer it was built on in it")
    data["SHA256SUMS"] = "".join(f"{hashlib.sha256(b).hexdigest()}  {n}\n" for n, b in sorted(data.items())).encode()

    folder = pathlib.Path(out)
    folder.mkdir(parents=True, exist_ok=True)
    zipped = folder / f"nugget-pet-{version}.zip"
    with zipfile.ZipFile(zipped, "w", zipfile.ZIP_DEFLATED) as z:
        for name, b in sorted(data.items()):
            z.writestr(f"nugget-pet-{version}/{name}", b)
    (folder / "SHA256SUMS").write_text(f"{hashlib.sha256(zipped.read_bytes()).hexdigest()}  {zipped.name}\n")
    print(zipped, zipped.stat().st_size, "bytes,", len(data), "files")


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    main(*sys.argv[1:])
