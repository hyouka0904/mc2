#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The bot interface works and holds the game in lockstep (M8 A3).

    run_bot_test.py <game_dir> [--renderer gl|gpu] [--out DIR] [--timeout S]

Starts mc2_01 with -bot-port twice and drives it with scripts/mc2bot.py:

  run "big":   Step in chunks of 100 until tick TOTAL
  run "small": Step 1 at a time until tick TOTAL

Each run checks: Ping, GetInfo (version, api 1, lockstep from the start),
that a Step of n raises the tick by exactly n and the mission time by n
steps, that the game logic stands still between Steps, that the mission
is loaded, and that Quit ends the game. Both runs must print the same unit
tracks ([track] lines): how the bot slices the steps (and so how often the
screen is drawn) does not change the simulation. The "big" run then
Resumes and the tick must keep moving on its own before it quits.
"""

import argparse
import os
import random
import shutil
import subprocess
import sys
import tempfile
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mc2bot  # noqa: E402
from log_checks import SANITIZER_ERRORS, SCRIPT_ERRORS  # noqa: E402
from run_screenshot_tests import FAST_ARGS, start_xvfb  # noqa: E402

TOTAL = 1500  # logic steps of 33 ms: the mission is loaded and units move
STEP_S = 0.033


def connect(port, proc, deadline):
    while time.time() < deadline:
        if proc.poll() is not None:
            raise RuntimeError("the game ended before the bot connected (status %s)" % proc.returncode)
        try:
            return mc2bot.Client(port, timeout=60)
        except OSError:
            time.sleep(0.2)
    raise RuntimeError("could not connect to 127.0.0.1:%d" % port)


def run(name, chunk, game_dir, out, renderer, display, timeout):
    work = os.path.join(out, name)
    shutil.rmtree(work, ignore_errors=True)
    user_dir = os.path.join(work, "User Data", "MechCommander2")
    os.makedirs(user_dir)
    for cfg in ("options.cfg", "orgprefs.cfg"):
        shutil.copy(os.path.join(game_dir, "minprefs.cfg"), os.path.join(user_dir, cfg))
    port = random.randrange(44000, 46000)
    env = dict(os.environ, DISPLAY=display, SDL_AUDIODRIVER="dummy", MC2_NO_DIALOGS="1",
               MC2_NO_MOVIES="1", MC2_USER_DIR=user_dir, MC2_TRACK_UNITS="5")
    cmd = [os.path.join(game_dir, "mc2"), "-mission", "mc2_01"] + FAST_ARGS + \
          ["-renderer", renderer, "-bot-port", str(port)]
    log_path = os.path.join(work, "game.log")
    problems = []
    deadline = time.time() + timeout
    with open(log_path, "w") as log:
        proc = subprocess.Popen(cmd, cwd=game_dir, env=env, stdout=log, stderr=subprocess.STDOUT)
        try:
            c = connect(port, proc, deadline)
            if not c.ping():
                problems.append("no Pong")
            info = c.info()
            if info["api_version"] != mc2bot.API_VERSION:
                problems.append("api_version %r" % info["api_version"])
            if not info["version"]:
                problems.append("no version")
            if not info["lockstep"]:
                problems.append("not in lockstep at the start")
            if info["tick"] != 0:
                problems.append("tick %d before the first Step (should wait)" % info["tick"])
            if info["step_ms"] != 33:
                problems.append("step_ms %r" % info["step_ms"])
            tick, last_t, checked = 0, None, False
            while tick < TOTAL and time.time() < deadline:
                n = min(chunk, TOTAL - tick)
                new_tick, t = c.step(n)
                if new_tick != tick + n:
                    problems.append("Step %d at tick %d ended at tick %d" % (n, tick, new_tick))
                    break
                if last_t and t > 0 and abs((t - last_t) - n * STEP_S) > 0.002 * n + 0.01:
                    problems.append("Step %d moved the mission time by %.3f s" % (n, t - last_t))
                last_t = t if t > 0 else None
                tick = new_tick
                if not checked and tick >= 600:
                    # the logic stands still between Steps
                    checked = True
                    time.sleep(0.3)
                    still = c.info()
                    if still["tick"] != tick:
                        problems.append("tick moved from %d to %d without a Step" % (tick, still["tick"]))
                    if not still["in_mission"] or still["mission"].lower() != "mc2_01":
                        problems.append("mission not loaded by tick %d: %r" % (tick, still))
            if tick != TOTAL:
                problems.append("only got to tick %d" % tick)
            if not last_t:
                problems.append("no mission time at tick %d" % tick)
            if name == "big" and not problems:
                c.resume()
                time.sleep(1.0)
                after = c.info()
                if after["lockstep"] or after["tick"] <= TOTAL:
                    problems.append("Resume: still held at tick %d (lockstep %s)" % (after["tick"], after["lockstep"]))
            c.quit()
            c.close()
            proc.wait(timeout=max(5, deadline - time.time()))
            if proc.returncode != 0:
                problems.append("exit status %s" % proc.returncode)
        except Exception as e:  # noqa: BLE001
            problems.append(str(e))
        finally:
            if proc.poll() is None:
                proc.kill()
                proc.wait()
    text = open(log_path, errors="replace").read()
    for bad in list(SCRIPT_ERRORS) + list(SANITIZER_ERRORS):
        if bad in text:
            problems.append("log has %r" % bad)
    for want in ("[bot] listening on", "[bot] client connected", "[bot] quit requested"):
        if want not in text:
            problems.append("log lacks %r" % want)
    tracks = [l.rstrip("\n") for l in text.splitlines() if l.startswith("[track] ")]
    return problems, tracks, text


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("game_dir")
    ap.add_argument("--renderer", default="gl")
    ap.add_argument("--out", default=None)
    ap.add_argument("--timeout", type=int, default=300, help="seconds per run")
    args = ap.parse_args()
    out = os.path.abspath(args.out) if args.out else tempfile.mkdtemp(prefix="mc2bot-")
    os.makedirs(out, exist_ok=True)
    game_dir = os.path.abspath(args.game_dir)

    xvfb, display = start_xvfb("800x600")
    problems = []
    try:
        p_small, t_small, _ = run("small", 1, game_dir, out, args.renderer, display, args.timeout)
        p_big, t_big, _ = run("big", 100, game_dir, out, args.renderer, display, args.timeout)
    finally:
        xvfb.kill()
    problems += ["small: " + p for p in p_small] + ["big: " + p for p in p_big]
    if not t_small:
        problems.append("no [track] lines")
    elif t_big[:len(t_small)] != t_small:  # after Resume the big run printed more
        first = next((i for i, (a, b) in enumerate(zip(t_small, t_big)) if a != b), min(len(t_small), len(t_big)))
        problems.append("tracks differ at line %d: %r / %r" % (
            first + 1, t_small[first] if first < len(t_small) else None, t_big[first] if first < len(t_big) else None))
    print("bot test (%s): %d track lines, logs in %s" % (args.renderer, len(t_small), out))
    for p in problems:
        print("  FAIL: " + p)
    print("PASS" if not problems else "FAILED")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
