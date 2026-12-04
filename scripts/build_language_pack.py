#!/usr/bin/env python3
"""Build a language pack into a prepared game directory.

    build_language_pack.py <game> <code> <font.ttf|otf|ttc> [--face-index N]
    build_language_pack.py <game> --all [--font-dir DIR ...]

Reads localization/<code>/ from the source tree (language.ini, strings.txt;
scripts/check_translations.py) and writes <game>/localization/<code>/:
language.ini, strings.tsv ("<number><TAB><text>") and fonts/, the game's
bitmap fonts with every character the translations use that the original
fonts lack (from the given TrueType/OpenType font, which must cover the
language). Nothing here is specific to one language.

--all builds every pack in the source tree. Each names its font in
language.ini ([build] font = <file name>, font_index = <face>), looked up
in --font-dir (default: the usual system font folders), so a new language
needs no change here or in CI beyond installing its font.
"""

import argparse
from pathlib import Path
import struct

from PIL import Image, ImageFont

import shutil

from check_translations import ROOT, load_translations


HEADER = struct.Struct("<5I")
GLYPH = struct.Struct("<I5i3I")


def bake_font(source, target, font_path, face_index, characters):
    original_metrics = source.read_bytes()
    count, _, _, ascent, line_height = HEADER.unpack_from(original_metrics)
    if len(original_metrics) != HEADER.size + count * (GLYPH.size - 4) or not line_height:
        raise ValueError(f"Expected original bitmap font metrics in {source}")

    font = ImageFont.truetype(str(font_path), max(7, line_height - 2), index=face_index)
    missing = bytes(font.getmask(chr(0x10FFFF)))
    # Small CJK glyphs have several strokes between solid pixels. Strengthen
    # their partial coverage without expanding their bounds or changing layout.
    coverage = [round(255 * (alpha / 255) ** 0.72) for alpha in range(256)]
    bitmaps = []
    for char in characters:
        mask = font.getmask(char)
        if bytes(mask) == missing or not mask.getbbox():
            raise ValueError(f"Missing glyph {char!r} (U+{ord(char):04X})")
        glyph = Image.frombytes("L", mask.size, bytes(mask))
        if line_height <= 20:
            glyph = glyph.point(coverage)
        left, top, right, bottom = font.getbbox(char, anchor="ls")
        advance = round(font.getlength(char))
        bitmaps.append((char, glyph, left, top, right, bottom, advance))

    if any(right - left != glyph.width or bottom - top != glyph.height
           for _, glyph, left, top, right, bottom, _ in bitmaps):
        raise ValueError(f"Rasterized glyph does not match metrics for {source}")

    with Image.open(source.with_suffix(".bmp")) as image:
        original = image.convert("RGBA")

    pitch_x = max(right - left for _, _, left, _, right, _, _ in bitmaps) + 2
    pitch_y = max(bottom - top for _, _, _, top, _, bottom, _ in bitmaps) + 2
    margin_x = max(2, max(left for _, _, left, _, _, _, _ in bitmaps))
    for atlas_width in (512, 1024, 2048):
        if atlas_width < original.width:
            continue
        columns = (atlas_width - margin_x) // pitch_x
        rows = (len(bitmaps) + columns - 1) // columns
        used_height = original.height + rows * pitch_y
        if used_height <= 2048:
            break
    else:
        raise ValueError(f"Font exceeds its single-page atlas limit: {source}")
    atlas_height = 1 << (used_height - 1).bit_length()

    atlas = Image.new("RGBA", (atlas_width, atlas_height))
    atlas.paste(original, (0, 0))
    metrics = bytearray(original_metrics)
    metrics.extend(struct.pack("<4sI", b"MCU1", len(bitmaps)))
    for index, (char, glyph, left, top, right, bottom, advance) in enumerate(bitmaps):
        # Place each glyph against the same baseline used by the original atlas.
        x = margin_x + (index % columns) * pitch_x
        y = original.height + (index // columns) * pitch_y
        # The game's text shader uses the red channel as the glyph mask.
        atlas.paste(Image.merge("RGBA", (glyph, glyph, glyph, glyph)), (x, y))
        metrics.extend(GLYPH.pack(ord(char), left, right, -bottom, -top, advance,
                                  1, x - left, y - ascent - top))

    atlas.save(target.with_suffix(".bmp"))
    target.write_bytes(metrics)


FONT_DIRS = ["/usr/share/fonts", "/usr/local/share/fonts", "/Library/Fonts", "/System/Library/Fonts",
             "C:/Windows/Fonts"]


def build_settings(code):
    """language.ini's [build] keys (font, font_index)."""
    settings, section = {}, ""
    for line in (ROOT / "localization" / code / "language.ini").read_text(encoding="utf-8-sig").splitlines():
        line = line.split(";", 1)[0].strip()
        if line.startswith("[") and line.endswith("]"):
            section = line[1:-1].strip()
        elif "=" in line and section == "build":
            key, value = (x.strip() for x in line.split("=", 1))
            settings[key] = value
    return settings


def find_font(name, dirs):
    for d in dirs:
        hits = sorted(Path(d).rglob(name)) if Path(d).is_dir() else []
        if hits:
            return hits[0]
    raise ValueError(f"font {name!r} not found in {', '.join(dirs)}")


def build(game, code, font, face_index):
    translations = load_translations(code)
    characters = sorted({char for text in translations.values() for char in text
                         if ord(char) >= 255})
    sources = sorted((game / "assets/graphics").glob("*.glyph"))
    if not sources:
        raise ValueError("No original fonts found under the game's assets/graphics")
    output = game / "localization" / code
    fonts = output / "fonts"
    fonts.mkdir(parents=True, exist_ok=True)
    if characters:
        if font is None:
            raise ValueError("the translations need a font: pass one, or name it in language.ini [build]")
        for source in sources:
            bake_font(source, fonts / source.name, font, face_index, characters)
    table = "".join(f"{number}\t{text}\n" for number, text in sorted(translations.items()))
    (output / "strings.tsv").write_text(table, encoding="utf-8")
    shutil.copyfile(ROOT / "localization" / code / "language.ini", output / "language.ini")
    print(f"{code}: built {len(translations)} translations and {len(characters)} glyphs in {len(sources)} fonts.")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("game", type=Path, help="Prepared game directory")
    parser.add_argument("code", nargs="?", help="Language code: the folder under localization/ (zh-TW)")
    parser.add_argument("font", type=Path, nargs="?",
                        help="TrueType/OpenType font (or collection) with the language's characters")
    parser.add_argument("--face-index", type=int, default=0, help="Face in a font collection")
    parser.add_argument("--all", action="store_true", help="every language pack, fonts from language.ini")
    parser.add_argument("--font-dir", action="append", help="where --all looks for fonts")
    args = parser.parse_args()
    if args.all == bool(args.code):
        parser.error("give a language code and font, or --all")

    from check_translations import languages
    jobs = []
    try:
        if args.all:
            for code in languages():
                settings = build_settings(code)
                font = find_font(settings["font"], args.font_dir or FONT_DIRS) if "font" in settings else None
                jobs.append((code, font, int(settings.get("font_index", 0))))
        else:
            jobs.append((args.code, args.font, args.face_index))
        for code, font, face in jobs:
            build(args.game, code, font, face)
    except (OSError, ValueError, KeyError) as error:
        parser.exit(1, f"Could not build the language pack: {error}\n")


if __name__ == "__main__":
    main()
