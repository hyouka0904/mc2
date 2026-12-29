#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Two scripted players play a versus map (ROADMAP M7) and the machines
must agree on how it went.

    run_versus_bot_test.py <game_dir> [--mode capture|annihilate|both]
                           [--renderer gl|gpu] [--out DIR] [--timeout S]
                           [--capture FRAMES] [--solo] [--hand]

A versus room (MC2_GAME_MODE=versus) on the generated map
gen1_v00000001_03 (capture) or gen1_w00000001_03 (annihilate), host and
client with -bot-port (lockstep) as in run_coop_bot_test.py. The host
buys four Catapults, the client one, and stays at its base:

  capture     the host's bot takes the neutral points one by one (fighting
              the pirates there) and then holds them: its victory bar must
              fill and win the game ("[versus] result: winner 0").
  annihilate  the host's bot plays its objective (destroy the other side's
              headquarters, fighting what is close): it must win.

--solo: the host alone; the map's AI lance plays side 1 (it heads for
the centre or the host's headquarters). The host's bot must still win,
and the host log must show the lance loaded. The sides are even (the bot
wins about 6 of 10 capture games), so it gets another game with the next
seed (SOLO_SEEDS) after a lost one; everything else must hold in each.

--hand: the hand-made maps pvp01 (capture, on the original CapBase
Classic) and pvp02 (annihilation, on Northpoint Station), built by
scripts/build_coop_maps.py from scripts/coop_maps/pvp0*.json.

Checks: both machines made the same map (GUID), both logged the same
points taken by the same sides in the same order (only the host steps
the bars: the client only takes them, MCMSG_VERSUS), the client saw the
bar fill with the host's numbers, the two machines' objectives, buildings
and units agree every game minute, and no log has a STOP, assertion,
crash or translated file name.
"""

import argparse
import math
import os
import re
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import coop_bot  # noqa: E402
import mc2bot  # noqa: E402
import lan_games as lan  # noqa: E402
import run_coop_bot_test as cb  # noqa: E402
from log_checks import l10n_problems  # noqa: E402

MAPS = {"capture": "gen1_v00000001_03", "annihilate": "gen1_w00000001_03"}
HAND_MAPS = {"capture": "pvp01", "annihilate": "pvp02"}  # scripts/coop_maps/pvp0*.json
MAX_GAME_S = 1200
SOLO_SEEDS = range(1, 5)
LOST = "the host did not beat the AI side"
HOLD_RANGE = 250.0   # the capture bot stands this close to a point's centre


def log_text(out, name):
    try:
        return open(os.path.join(out, name, "game.log"), errors="replace").read()
    except OSError:
        return ""


class CaptureBot(coop_bot.CoopBot):
    """Takes the neutral points (read from the host's log) nearest first,
    then stands on the last one; fights what comes close."""

    def __init__(self, client, commander, log, out, name):
        super().__init__(client, commander, log=log, step_chunk=cb.CHUNK)
        self.out = out
        self.name = name
        self.points = {}    # letter -> (x, y, base)
        self.owner = {}     # letter -> side

    def read_log(self):
        text = log_text(self.out, self.name)
        for letter, x, y, base in re.findall(r"\[versus\] point ([A-H]) at (-?\d+) (-?\d+) base (-?\d+)", text):
            self.points[letter] = (float(x), float(y), int(base))
        for letter, side in re.findall(r"\[versus\] point ([A-H]) taken by side (-?\d+)", text):
            self.owner[letter] = int(side)

    def think(self, obs):
        if self.team is None:
            self.team = obs["team"]
        units = self.mine(obs)
        if not units:
            return False
        self.read_log()
        tick = obs.get("tick", 0)
        center = (sum(u["x"] for u in units) / len(units), sum(u["y"] for u in units) / len(units))
        foes = [e for e in self.enemies(obs)
                if min(math.hypot(e["x"] - u["x"], e["y"] - u["y"]) for u in units) < coop_bot.FIGHT_RANGE]
        if foes:
            e = min(foes, key=lambda e: math.hypot(e["x"] - center[0], e["y"] - center[1]))
            self.give(units, mc2bot.ATTACK, target=e["id"], tick=tick)
            return True
        neutral = [(k, p) for k, p in sorted(self.points.items()) if p[2] < 0]
        todo = [(k, p) for k, p in neutral if self.owner.get(k) != self.team]
        goal = None
        if todo:
            goal = min(todo, key=lambda kp: math.hypot(kp[1][0] - center[0], kp[1][1] - center[1]))[1]
        elif neutral:
            goal = neutral[-1][1]
        if goal:
            self.give(units, mc2bot.MOVE, point=(goal[0], goal[1]), tick=tick)
        return True


class IdleBot:
    """The client: looks, gives no orders."""

    def __init__(self, client, commander):
        self.c = client
        self.commander = commander

    def think(self, obs):
        return True


def play(host, client, hbot, cbot, deadline, problems):
    players = [host, client]

    def to_mission(p):
        while True:
            if time.time() > deadline:
                raise RuntimeError("the mission did not start")
            p.client.step(5)
            i = p.client.info()
            if i["in_mission"] and i["scenario_time"] > 1:
                return
    cb.in_parallel(players, to_mission)
    next_compare = cb.COMPARE_EVERY_S
    suspect = []

    def chunk(p):
        p.client.step(cb.CHUNK)
        p.info = p.client.info()
        if p.info["in_mission"]:
            p.played = max(p.played, p.info["scenario_time"])
    while True:
        if time.time() > deadline:
            raise RuntimeError("timed out while playing")
        cb.in_parallel(players, chunk)
        if not host.info["in_mission"]:
            return
        if host.info["scenario_time"] > MAX_GAME_S:
            problems.append("mission still running after %d game seconds" % MAX_GAME_S)
            return
        obs = {}
        for p, bot in ((host, hbot), (client, cbot)):
            if p.info["in_mission"]:
                obs[p.name] = p.client.observe()
                bot.think(obs[p.name])
        if host.info["scenario_time"] >= next_compare and len(obs) == 2:
            found = cb.compare(obs[host.name], obs[client.name], "%.0f s" % host.info["scenario_time"])
            if found and suspect:
                problems += suspect + found
            suspect = found
            next_compare += cb.COMPARE_EVERY_S


def play_solo(host, hbot, deadline, problems):
    while True:
        if time.time() > deadline:
            raise RuntimeError("the mission did not start")
        host.client.step(5)
        i = host.client.info()
        if i["in_mission"] and i["scenario_time"] > 1:
            break
    while True:
        if time.time() > deadline:
            raise RuntimeError("timed out while playing")
        host.client.step(cb.CHUNK)
        host.info = host.client.info()
        if not host.info["in_mission"]:
            return
        host.played = max(host.played, host.info["scenario_time"])
        if host.info["scenario_time"] > MAX_GAME_S:
            problems.append("mission still running after %d game seconds" % MAX_GAME_S)
            return
        hbot.think(host.client.observe())


def check_logs(out, names, mode, solo=False):
    problems = []
    logs = {n: log_text(out, n) for n in names}
    if solo:
        host = logs[names[0]]
        problems += ["host log has %r" % b for b in lan.FORBIDDEN if b in host]
        problems += l10n_problems(host, names[0])
        if not re.search(r"\[versus\] AI lance plays side 1 \([1-9]\d* units\)", host):
            problems.append("the AI lance did not load for the empty side")
        # annihilate pays for neutral kills (the host's bot fights the pirates on its way)
        if mode == "annihilate" and not re.search(r"\[versus\] bounty \d+ RP to commander 0", host):
            problems.append("no bounty for killing neutral units")
        result = re.findall(r"\[versus\] result: winner (-?\d+)", host)
        if not result:
            problems.append("host log has no versus result")
        elif result[-1] != "0":
            problems.append("%s: %r" % (LOST, result))
        return problems
    guids = {}
    for n, text in logs.items():
        problems += ["%s log has %r" % (n, b) for b in lan.FORBIDDEN if b in text]
        problems += l10n_problems(text, n)
        if MAPS[mode].startswith("gen1_"):
            made = re.findall(r"\[gen\] made %s: .* guid ([0-9a-f]{32})" % MAPS[mode], text)
            guids[n] = made[-1] if made else None
        if "[versus] %s:" % mode not in text:
            problems.append("%s did not load the versus map (%s)" % (n, mode))
    if guids and (None in guids.values() or len(set(guids.values())) > 1):
        problems.append("the machines made different maps: %r" % guids)
    host, client = logs[names[0]], logs[names[1]]
    result = re.findall(r"\[versus\] result: winner (-?\d+) at \d+ s, bars (\d+) (\d+)", host)
    if not result:
        problems.append("host log has no versus result")
    elif result[-1][0] != "0":
        problems.append("the host's side did not win: %r" % (result[-1],))
    if "[net] mission over, winning team 0" not in host:
        problems.append("host log lacks the mission end for team 0")
    if mode == "capture":
        taken = [re.findall(r"\[versus\] point ([A-H]) taken by side (-?\d+)", t) for t in (host, client)]
        if not taken[0]:
            problems.append("no point was taken")
        # the client may miss the last change if the game ended at once
        elif taken[1] != taken[0][:len(taken[1])] or len(taken[0]) - len(taken[1]) > 1:
            problems.append("the machines saw different points taken: host %r, client %r" % tuple(taken))
        full = [re.findall(r"\[versus\] bar full at \d+ s: bars (\d+) (\d+)", t) for t in (host, client)]
        if not full[0] or full[0][-1][0] != "300":
            problems.append("the host's victory bar did not fill: %r" % full[0])
        elif not full[1] or full[1][-1] != full[0][-1]:
            problems.append("the client's bars differ from the host's: host %r, client %r" % (full[0], full[1]))
    return problems


def run_mode(args, game_dir, mode, port, seed=1):
    out = os.path.abspath(os.path.join(args.out, mode))
    os.makedirs(out, exist_ok=True)
    names = ["host", "client"]
    problems = []
    run = lan.Run(game_dir, out, args.renderer, args.timeout, port)
    clients = []
    deadline = run.deadline
    env = {"MC2_GAME_MODE": "versus", "MC2_NET_TEST_MAP": MAPS[mode]}
    try:
        host_prep, host_end = cb.prepare_mechs(1700, 4)
        start_at = host_end + 200
        host_script = lan.host_room_script() + host_prep
        if not args.solo:
            host_script += lan.wait(start_at - 10, "[net] commander 1 ready")
        host_script += lan.button(start_at, lan.START_GAME_ID)
        game = run.start(names[0], host_script, 10 ** 7, env, extra_args=["-bot-port", str(port + 1), "-seed", str(seed)],
                         captures=args.capture or "99999999")
        clients.append(cb.connect(port + 1, game.proc, deadline))
        if args.solo:
            say0 = lambda m: print("  [host] %s" % m, flush=True)  # noqa: E731
            host = cb.Player(names[0], 0, clients[0], say0)
            hbot = CaptureBot(clients[0], 0, say0, out, names[0]) if mode == "capture" else host.bot
            t0 = time.time()
            play_solo(host, hbot, deadline, problems)
            print("  %s solo: played %.0f game seconds in %.0f s" % (mode, host.played, time.time() - t0), flush=True)
            raise StopIteration
        client_prep, _ = cb.prepare_mechs(2200, 1)
        game = run.start(names[1], lan.join_room_script() + client_prep, 10 ** 7,
                         extra_args=["-bot-port", str(port + 2)], captures=args.capture or "99999999")
        clients.append(cb.connect(port + 2, game.proc, deadline))
        say = [lambda m, n=n: print("  [%s] %s" % (n, m), flush=True) for n in names]
        host = cb.Player(names[0], 0, clients[0], say[0])
        client = cb.Player(names[1], 1, clients[1], say[1])
        if mode == "capture":
            hbot = CaptureBot(clients[0], 0, say[0], out, names[0])
        else:
            hbot = host.bot
        t0 = time.time()
        play(host, client, hbot, IdleBot(clients[1], 1), deadline, problems)
        print("  %s: played %.0f game seconds in %.0f s" % (mode, host.played, time.time() - t0), flush=True)
    except StopIteration:
        pass
    except (RuntimeError, mc2bot.Error) as e:
        problems.append(str(e))
    finally:
        cb.quit_games(run, clients)
    if not problems:
        problems += check_logs(out, names, mode, args.solo)
    return problems


def run_solo(args, game_dir, mode, port):
    for seed in SOLO_SEEDS:
        problems = run_mode(args, game_dir, mode, port, seed)
        if len(problems) != 1 or not problems[0].startswith(LOST):
            break
        print("  seed %d: the AI side won" % seed, flush=True)
    return problems


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("game_dir")
    ap.add_argument("--mode", default="both", choices=("capture", "annihilate", "both"))
    ap.add_argument("--renderer", default="gl")
    ap.add_argument("--out", default="versus_bot_out")
    ap.add_argument("--timeout", type=int, default=600, help="seconds per game")
    ap.add_argument("--capture", help="frames to screenshot (comma separated), into each game's folder")
    ap.add_argument("--port", type=int, default=29900, help="room port (bot ports follow it)")
    ap.add_argument("--solo", action="store_true", help="the host alone against the map's AI lance")
    ap.add_argument("--hand", action="store_true", help="the hand-made maps (pvp01, pvp02) instead of generated ones")
    args = ap.parse_args()
    if args.hand:
        MAPS.update(HAND_MAPS)
    game_dir = os.path.abspath(args.game_dir)
    failed = False
    modes = ("capture", "annihilate") if args.mode == "both" else (args.mode,)
    for i, mode in enumerate(modes):
        problems = (run_solo if args.solo else run_mode)(args, game_dir, mode, args.port + 10 * i)
        for p in problems:
            print("  FAIL %s" % p)
        print("%s: %s" % (mode, "FAIL" if problems else "ok"), flush=True)
        failed = failed or bool(problems)
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
