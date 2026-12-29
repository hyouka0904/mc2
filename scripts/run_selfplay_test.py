#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Two scripted bots play one headless game, twice (M8 A7).

    run_selfplay_test.py <game_dir> [--mission mc2_01] [--seconds 300] [--out DIR] [--executable PATH]

Uses the Python package python/mc2gym: Mc2Env starts the game with
-headless (and without DISPLAY, so no X server is needed), and
mc2gym.selfplay.play_match drives team 0 (the player's 'Mechs) and team 1
(the mission's enemy) with a ScriptedPolicy each, each seeing only its
own side. Checks:

  - the game runs, the bots give orders and fighting happens (both
    sides lose armour, or one side is wiped out);
  - the second game with the same seed gives the same state hash after
    every step and the same result (deterministic games);
  - the game logs have no fatal lines.
"""

import argparse
import os
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "python", "mc2gym"))
sys.path.insert(0, HERE)
import mc2gym  # noqa: E402
from mc2gym.selfplay import play_match  # noqa: E402
from log_checks import SANITIZER_ERRORS, SCRIPT_ERRORS  # noqa: E402

FATAL = ("FATAL", "ASSERT", "MSGBOX", "Segmentation", "STOP: ") + SCRIPT_ERRORS + SANITIZER_ERRORS
SEED = 7


def run_once(args, name):
    work = os.path.join(args.out, name)
    env_vars = {"DISPLAY": "", "WAYLAND_DISPLAY": ""}
    env = mc2gym.Mc2Env(args.game_dir, mission=args.mission, executable=args.executable, work_dir=work,
                        extra_env=env_vars, timeout=args.timeout)
    try:
        policies = {0: mc2gym.policies.ScriptedPolicy(), 1: mc2gym.policies.ScriptedPolicy()}
        record = play_match(env, policies, seconds=args.seconds, seed=SEED)
    finally:
        env.close()
    with open(os.path.join(work, "game.log"), errors="replace") as f:
        log = f.read()
    record["fatal"] = [l.strip() for l in log.splitlines() if any(b in l for b in FATAL)]
    record["headless"] = "headless: video driver" in log
    return record


def summary(r):
    s, e = r["start"], r["end"]
    return "%.0f s, outcome %d, team 0 %d units %.0f -> %.0f, others %d units %.0f -> %.0f, hash %016x" % (
        e["scenario_time"], r["outcome"], e["own_units"], s["own_health"], e["own_health"], e["enemy_units"],
        s["enemy_health"], e["enemy_health"], r["hashes"][-1] if r["hashes"] else 0)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("game_dir")
    ap.add_argument("--mission", default="mc2_01")
    ap.add_argument("--seconds", type=int, default=300)
    ap.add_argument("--out", default="selfplay-out")
    ap.add_argument("--executable")
    ap.add_argument("--timeout", type=float, default=120.0)
    args = ap.parse_args()
    shutil.rmtree(args.out, ignore_errors=True)
    os.makedirs(args.out)
    problems = []
    runs = []
    for name in ("first", "second"):
        r = run_once(args, name)
        print("%s: %s" % (name, summary(r)))
        runs.append(r)
        for line in r["fatal"][:5]:
            problems.append("%s: %s" % (name, line))
        if not r["headless"]:
            problems.append("%s: no 'headless: video driver' line" % name)
    a, b = runs
    s, e = a["start"], a["end"]
    fought = (e["own_health"] < s["own_health"] and e["enemy_health"] < s["enemy_health"]) or \
        e["own_units"] == 0 or e["enemy_units"] == 0
    if not fought:
        problems.append("no fighting: %s" % summary(a))
    if len(a["hashes"]) < 10:
        problems.append("only %d steps" % len(a["hashes"]))
    if a["hashes"] != b["hashes"]:
        n = min(len(a["hashes"]), len(b["hashes"]))
        first = next((k for k in range(n) if a["hashes"][k] != b["hashes"][k]), n)
        problems.append("the second game differs from step %d of %d/%d" % (first, len(a["hashes"]), len(b["hashes"])))
    for key in ("outcome", "own_units", "enemy_units", "own_health", "enemy_health", "scenario_time"):
        if a["end"].get(key) != b["end"].get(key):
            problems.append("%s: %r vs %r" % (key, a["end"].get(key), b["end"].get(key)))
    for p in problems:
        print("FAIL: " + p)
    print("selfplay %s" % ("ok" if not problems else "FAILED"))
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
