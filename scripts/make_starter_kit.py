#!/usr/bin/env python3
"""Rebuild the changed game files of the sample mod "Mod Starter Kit".

    make_starter_kit.py <game_dir> [--tool build/out/tools/mc2mod/mc2mod]

examples/mods/starter_kit/ is a mod players open to learn modding (see its
guide/ folder); every kind of change has one small example. This script
makes the example files from the original game files in <game_dir>, with
the mc2mod tool, so they can be made again the same way:

  content/data/art/mcl_mm_1.tga         main menu art with a "MOD STARTER KIT" stamp
  content/data/objects/compbas.csv      ER Laser damage 2.5 -> 9.9
  content/data/sound/music27.wav        main menu music replaced by a short tune
  content/data/sound/support.pak        packet 0 (a support sound) replaced by a beep
  content/assets/graphics/agencyfb17.*  the main menu button font in bold

The text example (content/localization/*/strings.txt) and the guides are
written by hand. tests/tools/test_mc2mod.sh checks the package against
these files.
"""

import argparse
import math
import os
import shutil
import struct
import subprocess
import sys
import tempfile
import wave

from PIL import Image, ImageDraw, ImageFont

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
KIT = os.path.join(REPO, "examples", "mods", "starter_kit")
CONTENT = os.path.join(KIT, "content")


def tool_run(tool, *args):
    subprocess.run([tool] + list(args), check=True, stdout=subprocess.DEVNULL)


def extract(tool, game, game_path, out):
    """A game file, loose or from an .fst archive."""
    loose = os.path.join(game, game_path)
    os.makedirs(os.path.dirname(out), exist_ok=True)
    if os.path.exists(loose):
        shutil.copyfile(loose, out)
    else:
        tool_run(tool, "fst", "extract", game, game_path, out)


def texture(tool, game, tmp):
    src = os.path.join(tmp, "mcl_mm_1.tga")
    extract(tool, game, "data/art/mcl_mm_1.tga", src)
    png = os.path.join(tmp, "mcl_mm_1.png")
    tool_run(tool, "texture", "export", src, png)
    img = Image.open(png).convert("RGBA")
    draw = ImageDraw.Draw(img)
    font = ImageFont.load_default(size=22)
    text = "MOD STARTER KIT"
    left, top, right, bottom = draw.textbbox((0, 0), text, font=font)
    x, y = (img.width - (right - left)) // 2, img.height - 48
    draw.rectangle((x - 8, y - 4, x + right - left + 8, y + bottom - top + 10), fill=(20, 20, 20, 255),
                   outline=(255, 190, 60, 255), width=2)
    draw.text((x - left, y - top + 2), text, font=font, fill=(255, 190, 60, 255))
    img.save(png)
    out = os.path.join(CONTENT, "data", "art", "mcl_mm_1.tga")
    os.makedirs(os.path.dirname(out), exist_ok=True)
    tool_run(tool, "texture", "import", png, out, "--like", src)


def stats(tool, game, tmp):
    src = os.path.join(tmp, "compbas.csv")
    extract(tool, game, "data/objects/compbas.csv", src)
    lines = open(src, newline="").read().split("\n")
    changed = 0
    for i, line in enumerate(lines):
        cols = line.split(",")
        if len(cols) > 7 and cols[0] == "143" and cols[2] == "ER Laser":
            cols[7] = "9.90"  # Damage
            lines[i] = ",".join(cols)
            changed += 1
    if changed != 1:
        sys.exit("compbas.csv: the ER Laser row (143) was not found")
    out = os.path.join(CONTENT, "data", "objects", "compbas.csv")
    os.makedirs(os.path.dirname(out), exist_ok=True)
    open(out, "w", newline="").write("\n".join(lines))


def tone(path, notes, rate=22050, volume=0.35):
    """A mono 16-bit WAV of (frequency, seconds) notes with soft edges."""
    frames = bytearray()
    for freq, seconds in notes:
        n = int(rate * seconds)
        for i in range(n):
            env = min(1.0, i / (0.01 * rate), (n - i) / (0.05 * rate))
            v = 0.0 if freq == 0 else math.sin(2 * math.pi * freq * i / rate)
            v += 0.0 if freq == 0 else 0.3 * math.sin(4 * math.pi * freq * i / rate)
            frames += struct.pack("<h", int(32767 * volume * env * v / 1.3))
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(rate)
        w.writeframes(bytes(frames))


def sound(tool, game, tmp):
    # a calm arpeggio, looped by the game like the original music
    melody = []
    for root in (220.0, 174.6, 196.0, 164.8):
        for step in (1.0, 1.25, 1.5, 2.0, 1.5, 1.25):
            melody.append((root * step, 0.25))
    tone(os.path.join(CONTENT, "data", "sound", "music27.wav"), melody)


def pak(tool, game, tmp):
    src = os.path.join(tmp, "support")
    tool_run(tool, "pak", "unpack", os.path.join(game, "data", "sound", "support.pak"), src)
    tone(os.path.join(tmp, "beep.wav"), [(880.0, 0.15), (0, 0.05), (1320.0, 0.3)], rate=11025, volume=0.5)
    shutil.copyfile(os.path.join(tmp, "beep.wav"), os.path.join(src, "packet_0.wav"))
    out = os.path.join(CONTENT, "data", "sound", "support.pak")
    tool_run(tool, "pak", "pack", src, out)


def font(tool, game, tmp):
    out_dir = os.path.join(CONTENT, "assets", "graphics")
    os.makedirs(out_dir, exist_ok=True)
    shutil.copyfile(os.path.join(game, "assets", "graphics", "agencyfb17.glyph"),
                    os.path.join(out_dir, "agencyfb17.glyph"))
    # bold: every glyph pixel also covers the pixel to its right (the game
    # draws the glyph pictures with the metrics of agencyfb17.glyph, which
    # stays). The pixels are changed in place so the file keeps the
    # original BMP layout (32 bits with an alpha mask).
    data = bytearray(open(os.path.join(game, "assets", "graphics", "agencyfb17.bmp"), "rb").read())
    offset, = struct.unpack_from("<I", data, 10)
    width, height = struct.unpack_from("<ii", data, 18)
    bits, = struct.unpack_from("<H", data, 28)
    masks = struct.unpack_from("<4I", data, 54)  # red, green, blue, alpha
    if bits != 32 or not masks[3]:
        sys.exit("agencyfb17.bmp: expected 32-bit pixels with alpha")
    ashift = (masks[3] & -masks[3]).bit_length() - 1
    rgb = masks[0] | masks[1] | masks[2]
    src = bytes(data)
    for row in range(abs(height)):
        base = offset + row * width * 4
        for x in range(width - 1, 0, -1):
            here, = struct.unpack_from("<I", src, base + x * 4)
            left, = struct.unpack_from("<I", src, base + (x - 1) * 4)
            a = max((here & masks[3]) >> ashift, ((left & masks[3]) >> ashift) * 3 // 4)
            if a:
                struct.pack_into("<I", data, base + x * 4, rgb | (a << ashift))
    open(os.path.join(out_dir, "agencyfb17.bmp"), "wb").write(data)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("game_dir")
    ap.add_argument("--tool", default=os.path.join(REPO, "build", "out", "tools", "mc2mod", "mc2mod"))
    a = ap.parse_args()
    with tempfile.TemporaryDirectory() as tmp:
        for step in (texture, stats, sound, pak, font):
            step(a.tool, a.game_dir, tmp)
            print("made", step.__name__)
    return 0


if __name__ == "__main__":
    sys.exit(main())
