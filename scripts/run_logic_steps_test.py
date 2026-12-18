#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Drawing does not change the simulation (M8 A0).

    run_logic_steps_test.py <game_dir> [--renderer gl|gpu] [--out DIR] [--timeout S]

Plays the flow mission_commands (box select, move, run, guard, stop, camera
keys) three times with 1, 2 and 3 game logic steps per drawn frame
(-logic-steps, as a slow machine catches up in real time). The script's
frame numbers count logic steps, so every run gives the same orders at the
same simulation time: the units' tracks ([track] lines) must be identical.
"""

import argparse
import os
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from run_flow_tests import FLOWS, run_flow  # noqa: E402
from run_screenshot_tests import start_xvfb  # noqa: E402

STEPS = (1, 2, 3)


def tracks(path):
    with open(path, errors="replace") as f:
        return [line.rstrip("\n") for line in f if line.startswith("[track] ")]


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("game_dir")
    ap.add_argument("--renderer", default="gl")
    ap.add_argument("--out", default=None)
    ap.add_argument("--timeout", type=int, default=300, help="seconds per run")
    args = ap.parse_args()
    out = os.path.abspath(args.out) if args.out else tempfile.mkdtemp(prefix="mc2steps-")
    os.makedirs(out, exist_ok=True)

    xvfb, display = start_xvfb("800x600")
    problems, runs = [], {}
    try:
        for k in STEPS:
            flow = dict(FLOWS["mission_commands"])
            flow["args"] = list(flow["args"]) + ["-logic-steps", str(k)]
            name = "steps%d" % k
            problems += ["%s: %s" % (name, p) for p in
                         run_flow(name, flow, os.path.abspath(args.game_dir), out, args.renderer, display,
                                  args.timeout)]
            runs[k] = tracks(os.path.join(out, name, "game.log"))
    finally:
        xvfb.kill()

    base = runs.get(STEPS[0], [])
    if not base:
        problems.append("no [track] lines with 1 step per frame")
    for k in STEPS[1:]:
        other = runs.get(k, [])
        if other != base:
            first = next((i for i, (a, b) in enumerate(zip(base, other)) if a != b), min(len(base), len(other)))
            problems.append("%d steps per frame: tracks differ from 1 step at line %d (%d vs %d lines): %r / %r"
                            % (k, first + 1, len(other), len(base),
                               other[first] if first < len(other) else None,
                               base[first] if first < len(base) else None))
    print("logic steps test (%s): %d track lines per run, logs in %s" % (args.renderer, len(base), out))
    for p in problems:
        print("  FAIL: " + p)
    print("PASS" if not problems else "FAILED")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
