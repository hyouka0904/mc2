#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The bot interface works and holds the game in lockstep (M8 A3-A5).

    run_bot_test.py <game_dir> [--renderer gl|gpu] [--out DIR] [--timeout S]

Starts mc2_01 with -bot-port twice and drives it with scripts/mc2bot.py:

  run "big":   Step in chunks of 100 until tick TOTAL
  run "small": Step 1 at a time until tick TOTAL

Each run checks: Ping, GetInfo (version, api 3, lockstep from the start),
that a Step of n raises the tick by exactly n and the mission time by n
steps, that the game logic stands still between Steps, that the mission
is loaded, and that Quit ends the game. Both runs must print the same unit
tracks ([track] lines): how the bot slices the steps (and so how often the
screen is drawn) does not change the simulation. The "small" run also asks
for an observation every few steps (M8 A4), so reading the game must not
change it either, and checks what the observations hold. Both runs give
the same orders at the same ticks (M8 A5): a unit is sent away and must get
closer to the point, then stopped; another attacks an enemy building and
must close in; orders for foreign, unknown or no units, an attack on a
friend or on an enemy out of sight must come back with an error. The "big" run then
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


OBSERVE_EVERY = 5


def check_observations(c):
    """What mc2_01 shows the player's team (0) a few seconds in."""
    problems = []
    obs = c.observe(grid=16)
    if obs["team"] != 0:
        problems.append("observation of team %d, expected the player's team 0" % obs["team"])
    if obs["map_size"] <= 0 or len(obs["heights"]) != 16 * 16 or obs["grid"] != 16:
        problems.append("no map: size %r, %d heights" % (obs["map_size"], len(obs["heights"])))
    elif max(obs["heights"]) <= min(obs["heights"]):
        problems.append("flat height map")
    own = [u for u in obs["units"] if u["contact"] == mc2bot.CONTACT_OWN]
    if len(own) < 2:
        problems.append("only %d own units" % len(own))
    for u in own:
        if u["team"] != 0 or not u["name"] or u["armor_max"] <= 0 or not u["weapons"]:
            problems.append("own unit incomplete: %r" % u)
            break
        if not all(w["name"] and w["range"] > 0 for w in u["weapons"]):
            problems.append("weapon incomplete: %r" % u["weapons"])
            break
    for u in obs["units"]:
        if u["contact"] == mc2bot.CONTACT_NONE:
            problems.append("unit the team cannot see: %r" % u)
            break
        if u["contact"] == mc2bot.CONTACT_SENSOR and (u["name"] or u["weapons"]):
            problems.append("sensor contact shows more than a position: %r" % u)
            break
        if u["contact"] != mc2bot.CONTACT_OWN and u["weapons"]:
            problems.append("enemy weapons shown: %r" % u)
            break
    if not any(o["primary"] and o["title"] for o in obs["objectives"]):
        problems.append("no primary objective: %r" % obs["objectives"])
    every = c.observe(all_units=True)
    if len(every["units"]) <= len(obs["units"]) or not any(u["team"] == 1 for u in every["units"]):
        problems.append("all: %d units, the team's view %d" % (len(every["units"]), len(obs["units"])))
    ids = [u["id"] for u in every["units"]]
    if len(set(ids)) != len(ids):
        problems.append("unit ids repeat")
    enemy = c.observe(team=1)
    if enemy["team"] != 1 or not any(u["contact"] == mc2bot.CONTACT_OWN and u["team"] == 1 for u in enemy["units"]):
        problems.append("team 1's view: %r" % [(u["team"], u["contact"]) for u in enemy["units"]][:5])
    return problems


def order_steps(c, tick, state):
    """Orders both runs give at ticks 600, 900 and 1200 (multiples of the big
    run's chunk, so both runs stop there); returns problems."""
    problems = []
    if tick == 600:
        obs = c.observe()
        own = sorted((u for u in obs["units"] if u["contact"] == mc2bot.CONTACT_OWN), key=lambda u: u["id"])
        if len(own) < 2:
            return ["orders: %d own units" % len(own)]
        a = own[0]
        lo_x, hi_x = obs["map_x0"] + 300, obs["map_x0"] + obs["map_size"] - 300
        hi_y, lo_y = obs["map_y0"] - 300, obs["map_y0"] - obs["map_size"] + 300
        gx = a["x"] + 700 if a["x"] + 700 < hi_x else a["x"] - 700
        gy = min(max(a["y"], lo_y), hi_y)
        state.update(mover=a["id"], goal=(gx, gy), start=(a["x"], a["y"]), other=own[1]["id"])
        every = c.observe(all_units=True)
        seen = {u["id"] for u in obs["units"]}
        foreign = next(u["id"] for u in every["units"] if u["team"] != 0)
        hidden = next(u["id"] for u in every["units"] if u["team"] != 0 and u["id"] not in seen)
        bad = [mc2bot.order([foreign], mc2bot.MOVE, gx, gy),
               mc2bot.order([987654], mc2bot.STOP),
               mc2bot.order([], mc2bot.STOP),
               mc2bot.order([a["id"]], mc2bot.ATTACK, target=own[1]["id"]),
               mc2bot.order([a["id"]], mc2bot.CAPTURE, target=987654),
               mc2bot.order([a["id"]], mc2bot.ATTACK, target=hidden)]
        hangar = next((b for b in obs["buildings"] if b["team"] == 1 and not b["destroyed"]), None)
        if not hangar:
            problems.append("no enemy building: %r" % obs["buildings"])
        else:
            state["hangar"] = hangar
        errors = c.orders([mc2bot.order([a["id"]], mc2bot.MOVE, gx, gy)] + bad)
        if len(errors) != 1 + len(bad) or errors[0]:
            problems.append("move order: %r" % errors)
        elif not all(errors[1:]):
            problems.append("a bad order was taken: %r" % errors)
        else:
            state["errors"] = errors[1:]
    elif tick == 900 and "mover" in state:
        obs = c.observe(all_units=True)
        units = {u["id"]: u for u in obs["units"]}
        a = units.get(state["mover"])
        gx, gy = state["goal"]
        sx, sy = state["start"]
        before = ((sx - gx) ** 2 + (sy - gy) ** 2) ** 0.5
        after = ((a["x"] - gx) ** 2 + (a["y"] - gy) ** 2) ** 0.5 if a else before
        if after > before * 0.6:
            problems.append("ordered unit only got from %.0f to %.0f from its goal" % (before, after))
        state["stop_at"] = (a["x"], a["y"]) if a else None
        orders = [mc2bot.order([state["mover"]], mc2bot.STOP)]
        b = units.get(state["other"])
        h = state.get("hangar")
        if b and h:
            orders.append(mc2bot.order([b["id"]], mc2bot.ATTACK, target=h["id"]))
            state["attacker_from"] = ((b["x"] - h["x"]) ** 2 + (b["y"] - h["y"]) ** 2) ** 0.5
        errors = c.orders(orders)
        if any(errors) or len(errors) != len(orders):
            problems.append("stop/attack orders: %r" % errors)
        state["attack"] = len(orders) > 1
    elif tick == 1200 and state.get("stop_at"):
        a = next((u for u in c.observe()["units"] if u["id"] == state["mover"]), None)
        if a:
            sx, sy = state["stop_at"]
            moved = ((a["x"] - sx) ** 2 + (a["y"] - sy) ** 2) ** 0.5
            if moved > 250:
                problems.append("stopped unit went on %.0f units" % moved)
        h = state.get("hangar")
        b = next((u for u in c.observe()["units"] if u["id"] == state["other"]), None)
        if h and b and state.get("attacker_from"):
            now = ((b["x"] - h["x"]) ** 2 + (b["y"] - h["y"]) ** 2) ** 0.5
            if now > state["attacker_from"] * 0.85:
                problems.append("attacker went from %.0f to %.0f from its target" % (state["attacker_from"], now))
    return problems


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
            tick, last_t, checked, state = 0, None, False, {}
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
                if chunk == 1 and tick % OBSERVE_EVERY == 0:
                    c.observe(all_units=True, grid=8)  # reading never changes the game
                if not checked and tick >= 600:
                    # the logic stands still between Steps
                    checked = True
                    time.sleep(0.3)
                    still = c.info()
                    if still["tick"] != tick:
                        problems.append("tick moved from %d to %d without a Step" % (tick, still["tick"]))
                    if not still["in_mission"] or still["mission"].lower() != "mc2_01":
                        problems.append("mission not loaded by tick %d: %r" % (tick, still))
                    problems += check_observations(c)
                problems += order_steps(c, tick, state)
            if not state.get("errors"):
                problems.append("orders not checked")
            else:
                print("%s: order errors %r, attack given %s" % (name, state["errors"], state.get("attack")))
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
