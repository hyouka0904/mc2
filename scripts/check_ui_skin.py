#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Interface elements that take pictures: the code and the modding page agree.

    check_ui_skin.py <source_dir>

Fails when an element of gui/uiskin_elements.h is missing in the element
tables of doc/en/modding.md or doc/zh-TW/modding.md, when a table names one
that does not exist, and when a file of examples/mods/ui_skin belongs to no
element (the game would never look for it).
"""

import os
import re
import sys

ROW = re.compile(r'^\tX\(\w+,\s*"(\w+)"', re.M)
HEADING = '<a id="interface-pictures"></a>'


def read(*path):
    with open(os.path.join(*path), encoding="utf-8") as f:
        return f.read()


def main():
    src = sys.argv[1]
    elements = ROW.findall(read(src, "gui", "uiskin_elements.h"))
    problems = [] if elements else ["no elements found in gui/uiskin_elements.h"]
    if len(set(elements)) != len(elements):
        problems.append("an element name is used twice")
    for lang in ("en", "zh-TW"):
        page = "doc/%s/modding.md" % lang
        text = read(src, page)
        if HEADING not in text:
            problems.append("%s: no %s" % (page, HEADING))
            continue
        section = text.split(HEADING, 1)[1].split("\n## ", 2)[1]
        rows = [line for line in section.splitlines() if line.startswith("| `")]
        listed = [n for line in rows for n in re.findall(r"`(\w+)`", line.split("|")[1])]
        problems += ["%s: `%s` is missing" % (page, n) for n in elements if n not in listed]
        problems += ["%s: `%s` is no element" % (page, n) for n in listed if n not in elements]
    example = os.path.join(src, "examples", "mods", "ui_skin", "content", "data", "art", "ui")
    problems += ["examples/mods/ui_skin: %s belongs to no element" % f for f in sorted(os.listdir(example))
                 if os.path.splitext(f)[0] not in elements]
    print("\n".join(problems) if problems else "%d elements, ok" % len(elements))
    sys.exit(1 if problems else 0)


if __name__ == "__main__":
    main()
