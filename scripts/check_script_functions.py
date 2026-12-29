#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Checks the functions mission scripts can call (code/ablmc2.cpp): each one
takes as many parameters, of the types, and gives a result as declared in its
ABLi_addFunction line. A function that leaves a parameter in place makes the
interpreter lose its position in the script.

    check_script_functions.py [source dir]     (ctest: script_functions)"""

import os
import re
import sys

TAKES = {"i": "Integer", "r": "Real", "b": "Boolean|Integer", "C": "CharPtr", "I": "IntegerPtr", "R": "RealPtr",
         "*": "IntegerReal"}
GIVES = {"i": "Integer", "r": "Real", "b": "Boolean|Integer"}
# Declared as plain values since the original, but they write to the variable
# the script passes, which must be a variable and not a number
BY_REFERENCE = {("getcontactrelativeposition", "r"), ("gettacorder", "r"), ("getlasttacorder", "r"), ("getmessage", "i")}


def check(text):
    errors = []
    bodies = {name: re.sub(r"//.*", "", body) for name, body in
              re.findall(r"^void (exec\w+) ?\((?:void)?\)\s*\{(.*?)^\}", text, re.S | re.M)}
    table = re.findall(r'ABLi_addFunction\("(\w+)", (?:true|false), (?:NULL|"([^"]*)"), (?:NULL|"(\w)"), (\w+)\);', text)
    for name, params, result, handler in table:
        if params == "?":
            continue        # mcprint reads its one value itself
        if handler not in bodies:
            errors.append("%s: no function %s" % (name, handler))
            continue
        body = bodies[handler]
        takes = re.findall(r"ABLi_(pop|peek)(\w+) ?\(", body)
        gives = re.findall(r"ABLi_(push|poke)(\w+) ?\(", body)
        # peek leaves the value on the stack, poke writes the result over it
        peeks = sum(how == "peek" for how, _ in takes)
        pushes = sum(how == "push" for how, _ in gives)
        if "tos->" in body:
            errors.append("%s: reads the stack directly" % name)
        if len(takes) != len(params):
            errors.append("%s: declared with %d parameters, takes %d" % (name, len(params), len(takes)))
        else:
            for i, (p, (_, kind)) in enumerate(zip(params, takes)):
                if not re.fullmatch(TAKES[p], kind) and \
                        not ((name, p) in BY_REFERENCE and kind == TAKES[p.upper()]):
                    errors.append("%s: parameter %d is declared '%s', taken as %s" % (name, i + 1, p, kind))
        if peeks > 1 or (peeks and not result):
            errors.append("%s: leaves a parameter on the stack" % name)
        if result and not peeks and not pushes:
            errors.append("%s: gives no result" % name)
        if not result and gives:
            errors.append("%s: gives a result it does not declare" % name)
        for _, kind in gives if result else []:
            if not re.fullmatch(GIVES[result], kind):
                errors.append("%s: result is declared '%s', given as %s" % (name, result, kind))
    return errors, len(table)


def main():
    source = sys.argv[1] if len(sys.argv) > 1 else os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    with open(os.path.join(source, "code", "ablmc2.cpp"), encoding="latin-1") as f:
        text = f.read()
    errors, count = check(text)
    if count < 200:
        errors.append("found only %d script functions" % count)
    # The check itself: a parameter that is not taken must be noticed
    if not check(text.replace("long objectNum = ABLi_popInteger();", "long objectNum = 0;"))[0]:
        errors.append("self test: a missing parameter was not noticed")
    for e in errors:
        print("script function " + e)
    print("%d script functions, %d problems" % (count, len(errors)))
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
