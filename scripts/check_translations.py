#!/usr/bin/env python3
"""Check every language pack's strings.txt against the English string table.

A language pack is a folder localization/<code>/ with language.ini (code,
name, english_name; see GameOS/include/gos_language.h) and strings.txt.
Every line is "IDS_NAME<TAB>translation". The check fails when language.ini
is missing or names another code, when a name is not
in res/strings/strings.res.h, has no English text in strings.res.cpp, is
translated twice (by name or number), when its printf placeholders differ
from the English text (the game would format garbage or crash), or when an
English text that names a file (a font such as "AgencyFB11.d3f") is
translated to anything but another ASCII file name: game files are named
in ASCII, so the translated game would not find it.
Runs in ctest (translations); build_language_pack.py uses the result.

    check_translations.py [CODE...]    (default: every language pack)
    check_translations.py --list       print the codes, one per line
"""

from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[1]
FILE_NAME = re.compile(r"^[A-Za-z0-9_./\\-]+\.[A-Za-z0-9]{2,4}$")
PRINTF_TOKEN = re.compile(r"%%|%[-+#0 ]*(?:\d+|\*)?(?:\.(?:\d+|\*))?(?:hh|ll|[hljztL])?[diouxXfFeEgGaAcspn]")


def languages(root=ROOT):
    """The codes of every language pack in the source tree."""
    base = root / "localization"
    return sorted(p.name for p in base.iterdir() if (p / "strings.txt").exists()) if base.is_dir() else []


def language_info(code, root=ROOT):
    """language.ini's [language] keys; raise ValueError if it does not fit the folder."""
    path = root / "localization" / code / "language.ini"
    if not path.exists():
        raise ValueError(f"{path}: missing (code, name, english_name)")
    info, section = {}, ""
    for line in path.read_text(encoding="utf-8-sig").splitlines():
        line = re.split(r"[;#]", line, maxsplit=1)[0].strip()
        if line.startswith("[") and line.endswith("]"):
            section = line[1:-1].strip()
        elif "=" in line and section == "language":
            key, value = (x.strip() for x in line.split("=", 1))
            info[key] = value
    if info.get("code") != code:
        raise ValueError(f"{path}: code {info.get('code')!r} is not the folder name {code!r}")
    if not re.fullmatch(r"[A-Za-z0-9-]{1,16}", code):
        raise ValueError(f"{path}: a code is letters, digits and '-' (it is a folder name)")
    return info


def load_translations(code, root=ROOT):
    """Return {string number: translation}; raise ValueError listing every problem."""
    language_info(code, root)
    symbols = dict(re.findall(
        r"^\s*(IDS_\w+)\s*=\s*(\d+)\s*,",
        (root / "res/strings/strings.res.h").read_text(),
        re.MULTILINE,
    ))
    originals = dict(re.findall(
        r'\{\s*(IDS_\w+)\s*,\s*"((?:\\.|[^"\\])*)"\s*\}',
        (root / "res/strings/strings.res.cpp").read_text(encoding="utf-8"),
    ))
    path = root / "localization" / code / "strings.txt"
    entries, names, errors = {}, set(), []
    for lineno, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        where = f"{code}/{path.name}:{lineno}"
        if "\t" not in line:
            errors.append(f"{where}: expected IDS_NAME<TAB>text")
            continue
        symbol, translation = line.split("\t", 1)
        if symbol not in symbols:
            errors.append(f"{where}: {symbol} is not in strings.res.h")
            continue
        if symbol not in originals:
            errors.append(f"{where}: {symbol} has no English text in strings.res.cpp")
            continue
        number = int(symbols[symbol])
        if symbol in names or number in entries:
            errors.append(f"{where}: {symbol} ({number}) is translated twice")
            continue
        if not translation.strip():
            errors.append(f"{where}: {symbol} has an empty translation")
            continue
        if PRINTF_TOKEN.findall(originals[symbol]) != PRINTF_TOKEN.findall(translation):
            errors.append(f"{where}: {symbol} placeholders {PRINTF_TOKEN.findall(translation)} "
                          f"differ from the English {PRINTF_TOKEN.findall(originals[symbol])}")
            continue
        if FILE_NAME.match(originals[symbol]) and not FILE_NAME.match(translation):
            errors.append(f"{where}: {symbol} names the file {originals[symbol]!r}; its translation "
                          f"{translation!r} is not a file name (game files are named in ASCII)")
            continue
        names.add(symbol)
        entries[number] = translation
    if errors:
        raise ValueError("\n".join(errors))
    return entries


def main():
    if sys.argv[1:] == ["--list"]:
        print("\n".join(languages()))
        return 0
    codes = sys.argv[1:] or languages()
    failed = False
    for code in codes:
        try:
            entries = load_translations(code)
        except (OSError, ValueError) as error:
            print(error, file=sys.stderr)
            failed = True
            continue
        print(f"{code}: {len(entries)} translations OK")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
