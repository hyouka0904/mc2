#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Two scripted policies play each other: team 0 (the player's 'Mechs) and
team 1 (the mission's enemy) of one mission, each seeing only its own
side (mc2gym example; the loop a self-play trainer would run).

    selfplay.py <game_dir> [--mission mc2_01] [--seconds 300] [--seed 1] [--runs 2]

With --runs 2 or more the same match is played again and every step's
state hash must be the same (deterministic games).
"""

import argparse
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import mc2gym  # noqa: E402
from mc2gym.selfplay import play_match  # noqa: E402


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("game_dir")
    ap.add_argument("--mission", default="mc2_01")
    ap.add_argument("--seconds", type=int, default=300)
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("--runs", type=int, default=1)
    ap.add_argument("--executable", help="the game binary (default: the one in game_dir)")
    args = ap.parse_args()
    records = []
    for run in range(args.runs):
        env = mc2gym.Mc2Env(args.game_dir, mission=args.mission, executable=args.executable)
        try:
            policies = {0: mc2gym.policies.ScriptedPolicy(), 1: mc2gym.policies.ScriptedPolicy()}
            r = play_match(env, policies, seconds=args.seconds, seed=args.seed)
        finally:
            env.close()
        e = r["end"]
        print("run %d: %.0f s, outcome %d, team 0: %d units (%.0f), others: %d units (%.0f), hash %016x" % (
            run + 1, e["scenario_time"], r["outcome"], e["own_units"], e["own_health"], e["enemy_units"],
            e["enemy_health"], r["hashes"][-1]))
        records.append(r)
    for i, r in enumerate(records[1:], 2):
        if r["hashes"] != records[0]["hashes"]:
            first = next(k for k, (a, b) in enumerate(zip(r["hashes"], records[0]["hashes"])) if a != b) \
                if len(r["hashes"]) == len(records[0]["hashes"]) else min(len(r["hashes"]), len(records[0]["hashes"]))
            print("run %d differs from run 1 from step %d" % (i, first))
            return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
