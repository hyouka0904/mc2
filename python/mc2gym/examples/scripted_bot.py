#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""A scripted policy (attack the nearest enemy, else go for its buildings) plays a mission (mc2gym example).

    scripted_bot.py <game_dir> [--mission mc2_01] [--seconds 120] [--seed 1]
"""

import argparse
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import mc2gym  # noqa: E402


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("game_dir")
    ap.add_argument("--mission", default="mc2_01")
    ap.add_argument("--seconds", type=int, default=120, help="game seconds to play")
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("--executable", help="the game binary (default: the one in game_dir)")
    args = ap.parse_args()
    env = mc2gym.Mc2Env(args.game_dir, mission=args.mission, max_ticks=args.seconds * 30,
                        executable=args.executable)
    policy = mc2gym.policies.ScriptedPolicy()
    try:
        obs, info = env.reset(seed=args.seed)
        total = 0.0
        while True:
            obs, reward, terminated, truncated, info = env.step(policy(obs))
            total += reward
            if terminated or truncated:
                break
        print("%.0f s, reward %.2f, outcome %d, own units %d, enemy units %d" %
              (info["scenario_time"], total, info["outcome"], info["own_units"], info["enemy_units"]))
    finally:
        env.close()
    return 0


if __name__ == "__main__":
    sys.exit(main())
