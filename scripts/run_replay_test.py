#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Replays give the same game (M8 A2).

    run_replay_test.py <game_dir> [--renderer gl|gpu] [--out DIR] [--timeout S]

Records missions with -record and plays them back with -replay -replay-check,
which quits with status 0 only when every state hash in the file matched:

  bot:      a bot (scripts/mc2bot.py) moves, attacks and stops units in
            fixed steps; the replay runs on its own. Every StepDone's state
            hash must also be the same in a second run with the same orders.
  battle:   whole lances attack buildings and units on mc2_10, mc2_02 and
            mc2_12 (turrets, targets that get their watch id by the order,
            hits, the end of the mission, on mc2_12 where units stop to see
            their target), drawn once per bot step when recorded
            and at every step when replayed.
  camera:   mc2_10 with MC2_SIM_OFFSCREEN (the simulation takes everything as
            off screen) and replayed with the camera held in a corner of the
            map: a read of the view that does not go through code/simview.*
            makes it diverge.
  gui:      the player clicks (tests/replay/orders.txt: select, move, queue
            waypoints with Ctrl, pause and go on, move the camera); the
            replay gets other clicks and camera moves
            (tests/replay/other_clicks.txt), which must not reach the game.
  realtime: the bot game without -fixedstep and -seed (logic steps of 1/60 s
            of real time, as players play).
  tampered: the gui recording with one order moved must report the step it
            diverged at and quit with status 3.
"""

import argparse
import os
import random
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mc2bot  # noqa: E402
from log_checks import SANITIZER_ERRORS, SCRIPT_ERRORS  # noqa: E402
from run_screenshot_tests import start_xvfb  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FIXED = ["-fixedstep", "33", "-seed", "1"]
COMMON = ["-windowed", "-draw-captures-only"]


def user_env(work, name, display):
    ud = os.path.join(work, name, "User Data", "MechCommander2")
    shutil.rmtree(os.path.join(work, name), ignore_errors=True)
    os.makedirs(ud)
    return ud


def env_for(ud, display, game_dir):
    for cfg in ("options.cfg", "orgprefs.cfg"):
        shutil.copy(os.path.join(game_dir, "minprefs.cfg"), os.path.join(ud, cfg))
    return dict(os.environ, DISPLAY=display, SDL_AUDIODRIVER="dummy", MC2_NO_DIALOGS="1",
                MC2_NO_MOVIES="1", MC2_USER_DIR=ud)


def check_log(path, problems, name):
    text = open(path, errors="replace").read()
    for bad in list(SCRIPT_ERRORS) + list(SANITIZER_ERRORS):
        if bad in text:
            problems.append("%s: log has %r" % (name, bad))
    return text


def dist(a, b):
    return (a["x"] - b["x"]) ** 2 + (a["y"] - b["y"]) ** 2


def battle_orders(obs):
    """Every third unit attacks the nearest enemy building, the others the nearest enemy."""
    alive = [u for u in obs["units"] if not u.get("destroyed") and not u.get("disabled")]
    foes = [u for u in alive if u["contact"] != mc2bot.CONTACT_OWN]
    buildings = [b for b in obs["buildings"] if b["team"] == 1 and not b.get("destroyed")]
    orders = []
    for i, u in enumerate(u for u in alive if u["contact"] == mc2bot.CONTACT_OWN):
        targets = foes if i % 3 else buildings or foes
        if targets:
            target = min(targets, key=lambda t: dist(u, t))
            orders.append(mc2bot.order([u["id"]], mc2bot.ATTACK, target=target["id"]))
    return orders


def play_battle(c, steps):
    """Plays until `steps` or the mission's end; returns the state hashes."""
    hashes, tick, last = [], 0, -1
    while last < tick < steps:
        if tick % 600 == 0:
            c.orders(battle_orders(c.observe()))
        last = tick
        try:
            tick, _ = c.step(min(150, steps - tick))
        except mc2bot.Error as e:
            if "the game has ended" not in str(e):
                raise
            break
        hashes.append((tick, c.state_hash))
    return hashes


def bot_game(game_dir, work, name, args, display, renderer, record, timeout, steps, battle=None):
    """Plays mc2_01 (or the mission `battle`) with bot orders; returns (problems, state hashes)."""
    problems, hashes = [], []
    port = random.randrange(26000, 28000)
    env = env_for(user_env(work, name, display), display, game_dir)
    cmd = [os.path.join(game_dir, "mc2"), "-mission", battle or "mc2_01"] + args + COMMON + \
          ["-renderer", renderer, "-bot-port", str(port)] + (["-record", record] if record else [])
    log = os.path.join(work, name + ".log")
    deadline = time.time() + timeout
    with open(log, "w") as out:
        proc = subprocess.Popen(cmd, cwd=game_dir, env=env, stdout=out, stderr=subprocess.STDOUT)
        try:
            c = None
            while time.time() < deadline and c is None:
                if proc.poll() is not None:
                    raise RuntimeError("the game ended (status %s)" % proc.returncode)
                try:
                    c = mc2bot.Client(port, timeout=60)
                except OSError:
                    time.sleep(0.2)
            plan = {steps // 3: "move", steps // 2: "attack", 2 * steps // 3: "stop"}
            tick, state = 0, {}
            if battle:
                hashes = play_battle(c, steps)
                tick = steps
            while tick < steps:
                nxt = min([t for t in plan if t > tick] + [steps])
                tick, _ = c.step(nxt - tick)
                hashes.append((tick, c.state_hash))
                what = plan.get(tick)
                if not what:
                    continue
                obs = c.observe()
                own = sorted((u for u in obs["units"] if u["contact"] == mc2bot.CONTACT_OWN), key=lambda u: u["id"])
                if what == "move":
                    state["a"], state["b"] = own[0]["id"], own[1]["id"]
                    o = mc2bot.order([own[0]["id"]], mc2bot.MOVE, own[0]["x"] + 700, own[0]["y"])
                elif what == "attack":
                    hangar = next(b for b in obs["buildings"] if b["team"] == 1)
                    o = mc2bot.order([state["b"]], mc2bot.ATTACK, target=hangar["id"])
                else:
                    o = mc2bot.order([state["a"]], mc2bot.STOP)
                errors = c.orders([o])
                if any(errors):
                    problems.append("%s: %s order: %r" % (name, what, errors))
            c.quit()
            c.close()
            proc.wait(timeout=max(5, deadline - time.time()))
        except Exception as e:  # noqa: BLE001
            problems.append("%s: %s" % (name, e))
        finally:
            if proc.poll() is None:
                proc.kill()
                proc.wait()
    check_log(log, problems, name)
    if not any(h for _, h in hashes):
        problems.append("%s: no state hashes in StepDone" % name)
    return problems, hashes


def gui_game(game_dir, work, name, args, display, renderer, record, script, timeout):
    problems = []
    env = env_for(user_env(work, name, display), display, game_dir)
    cmd = [os.path.join(game_dir, "mc2"), "-mission", "mc2_01"] + args + COMMON + \
          ["-renderer", renderer, "-input-script", script, "-record", record]
    log = os.path.join(work, name + ".log")
    with open(log, "w") as out:
        r = subprocess.run(cmd, cwd=game_dir, env=env, stdout=out, stderr=subprocess.STDOUT, timeout=timeout)
    if r.returncode != 0:
        problems.append("%s: exit status %s" % (name, r.returncode))
    check_log(log, problems, name)
    return problems


def replay(game_dir, work, name, args, display, renderer, record, timeout, want_status=0, script=None):
    problems = []
    env = env_for(user_env(work, name, display), display, game_dir)
    cmd = [os.path.join(game_dir, "mc2"), "-replay", record, "-replay-check"] + args + COMMON + \
          ["-renderer", renderer] + (["-input-script", script] if script else [])
    log = os.path.join(work, name + ".log")
    with open(log, "w") as out:
        r = subprocess.run(cmd, cwd=game_dir, env=env, stdout=out, stderr=subprocess.STDOUT, timeout=timeout)
    text = check_log(log, problems, name)
    result = [l for l in text.splitlines() if l.startswith("[replay] finished") or l.startswith("[replay] stopped")]
    if r.returncode != want_status:
        problems.append("%s: exit status %s, expected %s: %r" % (name, r.returncode, want_status, result))
    if want_status == 0 and not any("all matched" in l for l in result):
        problems.append("%s: %r" % (name, result))
    if want_status == 3 and "[replay] diverged at step" not in text:
        problems.append("%s: no divergence reported" % name)
    return problems, result


def hold_camera(path, out, x, y):
    """Writes the recording with the camera at x, y in every step instead of where the player had it."""
    def bits(v):
        return "%x" % struct.unpack("<I", struct.pack("<f", v))[0]
    # the fields of CameraPose (code/gamecam.h)
    pose = " ".join([bits(v) for v in (x, y, 500, 500, 0, 0, 0, 35, 1200, 1200, 1, 45, .92)] + ["0", "0"])
    held, steps = [], {}
    for l in open(path).read().splitlines():
        if not re.match(r"[a-z] \d+ ", l):
            held.append(l)  # the header
        elif l[0] != "c":
            steps.setdefault(int(l.split()[1]), []).append(l)
    for step in range(1, max(steps) + 1):
        now = steps.get(step, [])
        held += [l for l in now if l[0] not in "he"] + ["c %d %s" % (step, pose)] + [l for l in now if l[0] in "he"]
    open(out, "w").write("\n".join(held) + "\n")


def kinds(path):
    return {l.split()[0] for l in open(path) if l.strip()}


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("game_dir")
    ap.add_argument("--renderer", default="gl")
    ap.add_argument("--out", default=None)
    ap.add_argument("--timeout", type=int, default=300, help="seconds per game")
    args = ap.parse_args()
    out = os.path.abspath(args.out) if args.out else tempfile.mkdtemp(prefix="mc2replay-")
    os.makedirs(out, exist_ok=True)
    game_dir = os.path.abspath(args.game_dir)
    g = (game_dir, out)
    xvfb, display = start_xvfb("800x600")
    problems = []
    try:
        rec = os.path.join(out, "bot.mc2replay")
        p, h1 = bot_game(*g, "bot-record", FIXED, display, args.renderer, rec, args.timeout, 1500)
        problems += p
        p, h2 = bot_game(*g, "bot-again", FIXED, display, args.renderer, None, args.timeout, 1500)
        problems += p
        if h1 != h2:
            first = next((a, b) for a, b in zip(h1, h2) if a != b) if len(h1) == len(h2) else (len(h1), len(h2))
            problems.append("bot: state hashes differ between two runs: %r" % (first,))
        p, r = replay(*g, "bot-replay", FIXED, display, args.renderer, rec, args.timeout)
        problems += p
        print("bot: %s" % r)

        for mission, steps in (("mc2_10", 1200), ("mc2_02", 1200), ("mc2_12", 2700)):
            rec = os.path.join(out, mission + ".mc2replay")
            p, _ = bot_game(*g, mission + "-record", FIXED, display, args.renderer, rec, args.timeout, steps, mission)
            problems += p
            p, r = replay(*g, mission + "-replay", FIXED, display, args.renderer, rec, args.timeout)
            problems += p
            print("battle %s: %s" % (mission, r))
            # an older program did not write these: orders pointed at other targets
            if mission == "mc2_10" and "w" not in kinds(rec):
                problems.append("battle: no watch id lines in the recording")

        os.environ["MC2_SIM_OFFSCREEN"] = "1"
        rec, held = (os.path.join(out, n + ".mc2replay") for n in ("camera", "camera-held"))
        p, _ = bot_game(*g, "camera-record", FIXED, display, args.renderer, rec, args.timeout, 1200, "mc2_10")
        problems += p
        hold_camera(rec, held, -6000, 6000)
        p, r = replay(*g, "camera-replay", FIXED, display, args.renderer, held, args.timeout)
        problems += p
        print("camera: %s" % r)
        del os.environ["MC2_SIM_OFFSCREEN"]

        gui = os.path.join(out, "gui.mc2replay")
        problems += gui_game(*g, "gui-record", FIXED, display, args.renderer, gui,
                             os.path.join(ROOT, "tests", "replay", "orders.txt"), args.timeout)
        missing = {"o", "q", "x", "r", "c", "p", "h", "e"} - kinds(gui)
        if missing:
            problems.append("gui: the recording lacks %s lines" % sorted(missing))
        p, r = replay(*g, "gui-replay", FIXED, display, args.renderer, gui, args.timeout,
                      script=os.path.join(ROOT, "tests", "replay", "other_clicks.txt"))
        problems += p
        print("gui: %s" % r)

        tampered = os.path.join(out, "tampered.mc2replay")
        lines = open(gui).read().splitlines()
        i = next(n for n, l in enumerate(lines) if l.startswith("o "))
        words = lines[i].split()
        # the first way point's x (fields: kind tick wid priority queue, then the order's words)
        x = 5 + 8 + 2
        words[x] = "%x" % (int(words[x], 16) ^ 0x00100000)
        lines[i] = " ".join(words)
        open(tampered, "w").write("\n".join(lines) + "\n")
        p, r = replay(*g, "tampered-replay", FIXED, display, args.renderer, tampered, args.timeout, want_status=3)
        problems += p
        print("tampered: %s" % r)

        rt = os.path.join(out, "realtime.mc2replay")
        p, _ = bot_game(*g, "realtime-record", [], display, args.renderer, rt, args.timeout, 900)
        problems += p
        p, r = replay(*g, "realtime-replay", [], display, args.renderer, rt, args.timeout)
        problems += p
        print("realtime: %s" % r)
    except Exception as e:  # noqa: BLE001
        problems.append(str(e))
    finally:
        xvfb.kill()
    print("replay test (%s): logs in %s" % (args.renderer, out))
    for p in problems:
        print("  FAIL: " + p)
    print("PASS" if not problems else "FAILED")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
