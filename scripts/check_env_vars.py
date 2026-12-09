#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Every MC2_* environment variable the game reads is listed once, in
GameOS/include/gos_env.h (GOS_ENV_LIST), and read through gos_Env().

    check_env_vars.py [repo]

Fails when
- game code reads an MC2_* variable with getenv / SDL_getenv instead of
  gos_Env (the resource library and the separate tools are exempt: they do
  not include GameOS),
- a test script, workflow or document sets a game variable that is not in
  the list (build options and script-only variables are listed below).
"""

import os
import re
import sys

REPO = os.path.abspath(sys.argv[1]) if len(sys.argv) > 1 else os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# MC2_* names that are not variables the game reads: CMake options and
# variables, and variables only the test scripts read.
NOT_THE_GAMES = {
    "MC2_BUILD_MODSTUDIO", "MC2_BUILD_TESTS", "MC2_ENABLE_ASAN", "MC2_ENABLE_OPENGL",
    "MC2_SDL3_SOURCE", "MC2_SHADER_REQUIRE", "MC2_MODSTUDIO_SHADERS", "MC2_SOURCE_DIR",
    "MC2_VERSION", "MC2_GAMEOS_DIR",
    "MC2_EXE", "MC2_PLACEHOLDER_MOVIES", "MC2_SMOKE_ARGS", "MC2_SMOKE_OUT", "MC2_SMOKE_LOAD_SECONDS",
}
CODE_DIRS = ("code", "GameOS", "mclib", "gui")
EXEMPT = (os.path.join("res", ""), os.path.join("tools", ""))
USE_DIRS = ("scripts", ".github", "doc", "tests")


def listed():
    text = open(os.path.join(REPO, "GameOS", "include", "gos_env.h"), encoding="utf-8").read()
    return {"MC2_" + n for n in re.findall(r"^\s*X\(([A-Z0-9_]+),", text, re.M)}


def walk(dirs, exts):
    for d in dirs:
        for root, _, files in os.walk(os.path.join(REPO, d)):
            for f in files:
                if f.endswith(exts):
                    yield os.path.join(root, f)


def main():
    names = listed()
    problems = []
    direct = re.compile(r'getenv\(\s*"(MC2_[A-Z0-9_]+)"')
    for path in walk(CODE_DIRS, (".cpp", ".h", ".hpp", ".c")):
        rel = os.path.relpath(path, REPO)
        if rel.startswith(EXEMPT) or rel.endswith("gos_env.h"):
            continue
        for n, line in enumerate(open(path, encoding="utf-8", errors="replace"), 1):
            m = direct.search(line)
            if m:
                problems.append("%s:%d reads %s with getenv: use gos_Env(GosEnv::%s)" % (rel, n, m.group(1), m.group(1)[4:]))
    used = re.compile(r'"(MC2_[A-Z0-9_]+)"|\b(MC2_[A-Z0-9_]+)=')
    for path in walk(USE_DIRS, (".py", ".yml", ".yaml", ".md", ".sh", ".txt")):
        rel = os.path.relpath(path, REPO)
        for n, line in enumerate(open(path, encoding="utf-8", errors="replace"), 1):
            for m in used.finditer(line):
                name = m.group(1) or m.group(2)
                if name not in names and name not in NOT_THE_GAMES:
                    problems.append("%s:%d uses %s, which GameOS/include/gos_env.h does not list" % (rel, n, name))
    for p in problems:
        print("FAIL: " + p)
    print("%d environment variables listed, %d problems" % (len(names), len(problems)))
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
