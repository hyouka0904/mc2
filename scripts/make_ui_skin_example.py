#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Draws the pictures of the example mod examples/mods/ui_skin.

    make_ui_skin_example.py [<mod folder>]

Rounded steel panels and buttons in double resolution (Scale 0.5 in their
.fit files): what an artist would paint, small enough to read here.
"""

import os
import struct
import sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def write_tga(path, size, pixel):
    """32 bit uncompressed TGA; pixel(x, y) gives (r, g, b, a)."""
    data = bytearray(struct.pack("<BBBHHBHHHHBB", 0, 0, 2, 0, 0, 0, 0, 0, size, size, 32, 0x28))
    for y in range(size):
        for x in range(size):
            r, g, b, a = (int(round(c)) for c in pixel(x, y))
            data += bytes((b, g, r, a))
    with open(path, "wb") as f:
        f.write(data)


def plate(size, radius, edge, rim, top, bottom, alpha):
    """A rounded plate: a rim of `edge` pixels around a top to bottom shade."""
    def pixel(x, y):
        half = size / 2.0
        dx = max(abs(x + 0.5 - half) - (half - radius), 0.0)
        dy = max(abs(y + 0.5 - half) - (half - radius), 0.0)
        inside = radius - (dx * dx + dy * dy) ** 0.5 if dx and dy else radius - max(dx, dy)
        cover = min(max(inside, 0.0), 1.0)
        t = y / (size - 1.0)
        face = [a + (b - a) * t for a, b in zip(top, bottom)]
        on_rim = min(max(edge - inside + 0.5, 0.0), 1.0)
        color = [f + (r - f) * on_rim for f, r in zip(face, rim)]
        return color + [cover * (alpha + (255 - alpha) * on_rim)]
    return pixel


def main():
    mod = sys.argv[1] if len(sys.argv) > 1 else os.path.join(REPO, "examples", "mods", "ui_skin")
    out = os.path.join(mod, "content", "data", "art", "ui")
    os.makedirs(out, exist_ok=True)
    pictures = {
        # size, corner, rim width, rim, top, bottom, alpha of the face
        "panel": (64, 20, 4, (120, 170, 210), (22, 38, 54), (8, 14, 22), 240),
        "button": (48, 14, 3, (90, 150, 190), (40, 70, 96), (18, 34, 50), 255),
        "button_hover": (48, 14, 3, (190, 235, 255), (66, 112, 148), (30, 56, 80), 255),
        "button_disabled": (48, 14, 3, (90, 96, 102), (44, 48, 52), (26, 28, 32), 255),
    }
    for name, (size, radius, edge, rim, top, bottom, alpha) in pictures.items():
        write_tga(os.path.join(out, name + ".tga"), size, plate(size, radius, edge, rim, top, bottom, alpha))


if __name__ == "__main__":
    main()
