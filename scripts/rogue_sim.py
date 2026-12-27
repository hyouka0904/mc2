#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Roguelike balance simulation (ROADMAP M6 R9): bot runs over all levels.

Plays N runs (different seeds) of a roguelike mode with the scripted bot
(scripts/run_coop_bot_test.py --rogue ... --levels 10) and reports how far
the runs got, the win rate of each level, the wall time per level and the
players' C-Bills after each level. A run stops at the first level it
loses, or where the bot test reports a problem (<out>/<seed>.txt says
which). The numbers are a guide for tuning data/coop/*.csv and rogue.fit
(balance table: doc/en/roadmap/m6.md R9), not a test: the bot plays one fixed way
(4 of the shop's top 'Mech, attack-move to each objective).

  timeout 7200 python3 scripts/rogue_sim.py game --mode assault --runs 4 --out sim
"""
import argparse
import json
import os
import subprocess
import sys
from collections import defaultdict

HERE = os.path.dirname(os.path.abspath(__file__))


def summarize(rows, levels):
    """Text table of the JSON-lines rows run_coop_bot_test.py wrote."""
    by_level = defaultdict(list)
    runs = defaultdict(list)
    for r in rows:
        by_level[r["level"]].append(r)
        runs[(r["seed"], r["players"])].append(r)
    lines = ["level  played  won  win%  avg s  avg C-Bills after"]
    for level in range(1, levels + 1):
        rs = by_level.get(level, [])
        if not rs:
            continue
        won = sum(1 for r in rs if r["result"] == "won")
        secs = sum(r["seconds"] for r in rs) / len(rs)
        money = [m for r in rs for m in r["money"]]
        avg = sum(money) / len(money) if money else 0
        lines.append("%5d  %6d  %3d  %3.0f%%  %5.0f  %10.0f" % (level, len(rs), won, 100.0 * won / len(rs), secs, avg))
    reached = [max(r["level"] for r in rs if r["result"] == "won") if any(r["result"] == "won" for r in rs) else 0
               for rs in runs.values()]
    full = sum(1 for x in reached if x >= levels)
    lines.append("runs: %d, cleared all %d levels: %d, levels won per run: %s" %
                 (len(runs), levels, full, sorted(reached)))
    return "\n".join(lines)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("game_dir")
    ap.add_argument("--mode", choices=("assault", "defense"), default="assault")
    ap.add_argument("--runs", type=int, default=3)
    ap.add_argument("--levels", type=int, default=10)
    ap.add_argument("--players", choices=("1", "2"), default="1")
    ap.add_argument("--out", default="rogue_sim_out")
    ap.add_argument("--port", type=int, default=32000)
    ap.add_argument("--timeout", type=int, default=900, help="seconds per level")
    ap.add_argument("--summary-only", action="store_true", help="only print the table of an earlier --out")
    args = ap.parse_args()
    out = os.path.abspath(args.out)
    os.makedirs(out, exist_ok=True)
    summary = os.path.join(out, "levels.jsonl")
    if not args.summary_only:
        if os.path.exists(summary):
            os.remove(summary)
        for i in range(args.runs):
            seed = "%08x" % (0x51a00001 + i * 0x1000193)
            print("run %d/%d, seed %s" % (i + 1, args.runs, seed), flush=True)
            # the bot test's report: why a run stopped on a level it won (a check failed)
            with open(os.path.join(out, seed + ".txt"), "w") as report:
                subprocess.call([sys.executable, os.path.join(HERE, "run_coop_bot_test.py"), args.game_dir,
                                 "--rogue", args.mode, "--levels", str(args.levels), "--players", args.players,
                                 "--seed", seed, "--summary", summary, "--timeout", str(args.timeout),
                                 "--out", os.path.join(out, seed), "--port", str(args.port)],
                                stdout=report, stderr=subprocess.STDOUT)
    rows = []
    if os.path.exists(summary):
        with open(summary) as f:
            rows = [json.loads(line) for line in f if line.strip()]
    text = summarize(rows, args.levels)
    print(text)
    with open(os.path.join(out, "summary.txt"), "w") as f:
        f.write(text + "\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
