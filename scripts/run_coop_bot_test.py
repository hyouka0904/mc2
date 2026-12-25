#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Scripted players clear a co-op mission: coop01 (roadmap T3) or a
generated map (M4 G8, --map gen1_<a|d><seed>_<level>).

    run_coop_bot_test.py <game_dir> [--renderer gl|gpu] [--out DIR] [--timeout S]
                         [--players 1|2|both] [--map coop01|gen1_...]
                         [--rogue assault|defense [--levels N] [--start-level L]]

--rogue plays a roguelike run (M6) instead: the room takes its map from the
host's run, level after level (one game each, the host's user folder carried
over), and the host must log each level won and the C-Bills carried on.
--start-level starts from a saved run on that level with a curse choice due
(MC2_RUN_PICK picks the first pair).

Each game runs with -bot-port (lockstep): the menus are played by the input
script as in run_net_test.py (host a co-op room, buy four Catapults, give
them pilots; a second player joins and does the same), then a CoopBot
(scripts/coop_bot.py) per player reads the objectives and plays them out:
both turret generators, the power plants and the supply depot, the command
centre, then extraction.

  1 player   the host alone
  2 players  host and client, each bot ordering only its own commander's
             units (the client's orders go through the host, as a player's)

Checks: every primary objective is completed (coop01: in order; a
generated assault map: extraction last) and the host logs "[coop] result:
success" with all of them; each machine's bot saw the same objectives
done. On a generated map every machine made the map itself: they must
log the same GUID for it ("[gen] made ..."). With two players the machines are compared every
game minute while they play (host-authoritative state must agree):
objective states, destroyed buildings, which units are destroyed, and the
live units' positions within a few map cells. No game may log a STOP,
assertion, crash or translated file name.
"""

import argparse
import json
import math
import os
import re
import sys
import threading
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import coop_bot  # noqa: E402
import mc2bot  # noqa: E402
import run_net_test as rn  # noqa: E402
from log_checks import SANITIZER_ERRORS, l10n_problems  # noqa: E402
from run_screenshot_tests import start_xvfb  # noqa: E402
from run_flow_tests import optional_button  # noqa: E402

FORBIDDEN = ["STOP [", "FATAL", "ASSERT:", "VERIFY:", "MSGBOX:", "Segmentation"] + list(SANITIZER_ERRORS)
MECHS = 4                   # Catapults each player buys
MAX_GAME_S = 1500           # the mission must be over by then (game seconds)
COMPARE_EVERY_S = 60        # two players: compare the machines this often
POSITION_TOLERANCE = 400.0  # a live unit's place on both machines (a few cells)
EXPLORED_TOLERANCE = 15     # fog of war: thousandths (the client is up to half a second behind)
CHUNK = 30                  # logic steps between the bots' looks


def prepare_mechs(frame, n):
    """Briefing -> buy n of the top 'mech -> deploy all -> a pilot each.
    Only the first of each is sure: a roguelike shop's top 'Mech may be so
    heavy that fewer fit the drop (the others are given up, 'button?')."""
    actions = [rn.PREPARE_ID, rn.NEXT_ID, rn.PURCHASE_TAB_ID]
    actions += [(619, 104), rn.BUY_ID] + [(619, 104), ("?", rn.BUY_ID)] * (n - 1) + [rn.NEXT_ID]
    actions += [(625, 104), rn.ADD_ID] + [(625, 104), ("?", rn.ADD_ID)] * (n - 1) + [rn.NEXT_ID]
    actions += [(635, 105), rn.ASSIGN_ID] + [(635, 105), ("?", rn.ASSIGN_ID)] * (n - 1) + [rn.NEXT_ID]
    events = []
    for i, action in enumerate(actions):
        at = frame + 100 * i
        if isinstance(action, tuple) and action[0] == "?":
            events += optional_button(at, action[1])
        else:
            events += rn.run_actions(at, (action,))
    return events, frame + 100 * len(actions)


def connect(port, proc, deadline):
    while time.time() < deadline:
        if proc.poll() is not None:
            raise RuntimeError("game on bot port %d exited (%s)" % (port, proc.returncode))
        try:
            return mc2bot.Client(port)
        except OSError:
            time.sleep(0.2)
    raise RuntimeError("no bot connection on port %d" % port)


def compare(host_obs, client_obs, when):
    """Differences between the host's and the client's view of the game."""
    problems = []
    # objectives and fog are a team's own: compared only when both play on
    # one team (in versus each side has its own)
    if host_obs["team"] == client_obs["team"]:
        ho = {o["title"]: o["status"] for o in host_obs["objectives"]}
        co = {o["title"]: o["status"] for o in client_obs["objectives"]}
        if ho != co:
            problems.append("%s: objectives differ: host %r, client %r" % (when, ho, co))
        he, ce = host_obs.get("explored", 0), client_obs.get("explored", 0)
        if abs(he - ce) > EXPLORED_TOLERANCE:
            problems.append("%s: explored %d/1000 on the host, %d/1000 on the client" % (when, he, ce))
    # a building's id is its watch id when it has one, and watch ids are
    # handed out on first use, so each side can number the same building
    # differently: match buildings by name and position instead
    def bkey(b):
        return (b["name"], round(b["x"]), round(b["y"]))
    hb = {bkey(b): b for b in host_obs["buildings"]}
    cb = {bkey(b): b for b in client_obs["buildings"]}
    for k in sorted(set(hb) & set(cb)):
        if hb[k]["destroyed"] != cb[k]["destroyed"]:
            problems.append("%s: building %s at %d,%d destroyed on host %s, client %s" %
                            (when, k[0], k[1], k[2], hb[k]["destroyed"], cb[k]["destroyed"]))
    hu = {u["id"]: u for u in host_obs["units"]}
    cu = {u["id"]: u for u in client_obs["units"]}
    for i in sorted(set(hu) & set(cu)):
        h, c = hu[i], cu[i]
        if h["destroyed"] != c["destroyed"]:
            problems.append("%s: unit %s (%s) destroyed on host %s, client %s" %
                            (when, i, h["name"], h["destroyed"], c["destroyed"]))
        elif not h["destroyed"] and h["team"] == host_obs["team"]:
            d = math.hypot(h["x"] - c["x"], h["y"] - c["y"])
            if d > POSITION_TOLERANCE:
                problems.append("%s: unit %s (%s) %.0f apart on the two machines" % (when, i, h["name"], d))
    return problems[:8]


class Player:
    def __init__(self, name, commander, client, log):
        self.name = name
        self.client = client
        self.bot = coop_bot.CoopBot(client, commander, log=log, step_chunk=CHUNK)
        self.done_order = []     # primary objectives in the order they were completed
        self.primaries = set()   # every primary objective seen
        self.info = None
        self.played = 0.0        # game seconds of the mission seen

    def note(self, obs):
        for o in obs.get("objectives", []):
            if o["primary"]:
                self.primaries.add(o["title"])
            if o["primary"] and o["status"] == 1 and o["title"] not in self.done_order:
                self.done_order.append(o["title"])


def in_parallel(players, fn):
    """fn(player) for every player at once, one thread each. The games
    must not wait for each other's Step: joining a room and the loading
    handshake wait inside one frame until the other machine answers."""
    errors = []

    def run(p):
        try:
            fn(p)
        except Exception as e:  # noqa: BLE001 - reported below
            errors.append("%s: %s" % (p.name, e))
    threads = [threading.Thread(target=run, args=(p,)) for p in players]
    for t in threads:
        t.start()
    for t in threads:
        t.join()
    if errors:
        raise RuntimeError("; ".join(errors))


def play(players, deadline, problems):
    """Steps every game on its own until each has reached its mission, then
    lets the bots play, the games side by side a chunk at a time, until the
    mission ends on the host."""
    host = players[0]

    def to_mission(p):
        # the input scripts hold on log lines: step until the mission runs
        while True:
            if time.time() > deadline:
                raise RuntimeError("the mission did not start")
            p.client.step(5)
            i = p.client.info()
            if i["in_mission"] and i["scenario_time"] > 1:
                return
    in_parallel(players, to_mission)
    next_compare = COMPARE_EVERY_S
    suspect = []
    last_obs = {}
    lost_at = None  # game time the host's units were all lost: the host ends the mission a moment later

    def chunk(p):
        p.client.step(CHUNK)
        p.info = p.client.info()
        if p.info["in_mission"]:
            p.played = max(p.played, p.info["scenario_time"])
    while True:
        if time.time() > deadline:
            raise RuntimeError("timed out while playing")
        in_parallel(players, chunk)
        if not host.info["in_mission"]:
            return
        if host.info["scenario_time"] > MAX_GAME_S:
            problems.append("mission still running after %d game seconds" % MAX_GAME_S)
            return
        if lost_at is not None:
            # the end check runs every half second of real time: let it see the loss
            if host.info["scenario_time"] - lost_at > 120:
                problems.append("all the host's units were lost, and the mission went on")
                return
            continue
        for p in players:
            if not p.info["in_mission"]:
                continue
            obs = p.client.observe()
            last_obs[p.name] = obs
            p.note(obs)
            if not p.bot.think(obs) and p is host and len(players) == 1:
                problems.append("all the host's units were lost")
                lost_at = host.info["scenario_time"]
        if len(players) > 1 and host.info["scenario_time"] >= next_compare and len(last_obs) == len(players):
            # the two observations are a few frames apart: a change on its way
            # (an objective done in between) shows once; a real difference stays
            found = compare(last_obs[players[0].name], last_obs[players[1].name],
                            "%.0f s" % host.info["scenario_time"])
            if found and suspect:
                problems += suspect + found
            suspect = found
            next_compare += COMPARE_EVERY_S


def made_map(out, name):
    """The generated map the game played (the last one it made)."""
    log = open(os.path.join(out, name, "game.log"), errors="replace").read()
    room = re.findall(r"\[run\] room map (gen1_\w+)", log)	# a roguelike room makes both runs' maps
    if room:
        return room[-1]
    made = re.findall(r"\[gen\] made (gen1_[a-z][0-9a-f]{8}_\d\d):", log)
    return made[-1] if made else None


def check_logs(out, names, nplayers, map_name, primaries):
    problems = []
    guids = {}
    for name in names:
        log = open(os.path.join(out, name, "game.log"), errors="replace").read()
        problems += ["%s log has %r" % (name, b) for b in FORBIDDEN if b in log]
        problems += l10n_problems(log, name)
        made = re.findall(r"\[gen\] made %s: .* guid ([0-9a-f]{32})" % re.escape(map_name), log)
        guids[name] = made[-1] if made else None
    if map_name.startswith("gen1_"):
        if None in guids.values():
            problems.append("a machine did not make the map: %r" % guids)
        elif len(set(guids.values())) > 1:
            problems.append("the machines made different maps: %r" % guids)
        # fog of war: on, something explored, the same on every machine
        ends = {}
        for name in names:
            log = open(os.path.join(out, name, "game.log"), errors="replace").read()
            m = re.findall(r"\[fog\] mission end: explored (\d+)\.(\d)%", log)
            ends[name] = int(m[-1][0]) * 10 + int(m[-1][1]) if m else None
        if None in ends.values() or not all(ends.values()):
            problems.append("fog of war: explored at the end %r" % ends)
        elif max(ends.values()) - min(ends.values()) > EXPLORED_TOLERANCE:
            problems.append("fog of war: the machines explored different shares %r" % ends)
    host_log = open(os.path.join(out, names[0], "game.log"), errors="replace").read()
    want = ["[coop] enemy force:", "for %d players" % nplayers,
            "[coop] result: success, objectives %d/%d" % (primaries, primaries)]
    # M5 missions: the host decided the flag-driven primary itself
    flag = {"gen1_e": "[coop] flag convoy_done", "gen1_s": "[coop] flag salvage_done",
            "gen1_r": "[coop] flag scout_done"}.get(map_name[:6])
    if flag:
        want.append(flag)
    problems += ["host log lacks %r" % w for w in want if w not in host_log]
    return problems


def run_game(game_dir, out, renderer, nplayers, map_name, port, timeout, capture=None, env=None, names=None,
             user_from=None, user_text=None, mechs=MECHS):
    """One game; returns problems. map_name None: the room picks it (a
    roguelike run; the played map is read from the log)."""
    problems = []
    primaries = 0
    xvfb, display = start_xvfb("800x600")
    procs = []
    clients = []
    names = names or ["host"] + (["client"] if nplayers > 1 else [])
    rn.RUN["port"] = port
    deadline = time.time() + timeout
    try:
        host_prep, host_end = prepare_mechs(1700, mechs)
        host_script = rn.host_room_script() + host_prep
        start_at = host_end + 200
        if nplayers > 1:
            host_script += rn.wait(start_at - 10, "[net] commander 1 ready")
        host_script += rn.button(start_at, rn.START_GAME_ID)
        env = env or {"MC2_GAME_MODE": "coop", "MC2_NET_TEST_MAP": map_name}
        host, _ = rn.start(names[0], host_script, 10 ** 7, game_dir, out, renderer, display, env,
                           extra_args=["-bot-port", str(port + 1)], captures=capture or "99999999",
                           user_from=user_from, user_text=user_text)
        procs.append(host)
        clients.append(connect(port + 1, host, deadline))
        if nplayers > 1:
            client_prep, _ = prepare_mechs(2200, mechs)
            client, _ = rn.start(names[1], rn.join_room_script() + client_prep, 10 ** 7, game_dir, out,
                                 renderer, display, {k: ("2" if v == "1" else v) for k, v in (env or {}).items()
                                                     if k == "MC2_RUN_MOD"},  # R3: the client rerolls its shop
                                 extra_args=["-bot-port", str(port + 2)],
                                 captures=capture or "99999999")
            procs.append(client)
            clients.append(connect(port + 2, client, deadline))
        players = []
        for i, (name, c) in enumerate(zip(names, clients)):
            players.append(Player(name, i, c, lambda m, name=name: print("  [%s] %s" % (name, m), flush=True)))
        t0 = time.time()
        play(players, deadline, problems)
        print("  %d player(s): played %.0f game seconds in %.0f s" %
              (nplayers, players[0].played, time.time() - t0), flush=True)
        orders = [p.done_order for p in players]
        primaries = len(players[0].primaries)
        for p in players:
            missing = sorted(players[0].primaries - set(p.done_order))
            if missing or not primaries:
                problems.append("%s: primary objectives not done: %r (done %r)" % (p.name, missing, p.done_order))
            if map_name == "coop01":
                numbers = [t.split(".")[0] for t in p.done_order]
                # 2 and 3 run side by side; the others in order
                if numbers and (numbers[0] != "1" or numbers[-2:] != ["4", "5"]):
                    problems.append("%s: objectives done out of order: %r" % (p.name, numbers))
            elif (map_name or made_map(out, names[0]) or "")[5:6] in ("a", "x") and p.done_order and not p.done_order[-1].startswith("Extraction"):
                problems.append("%s: extraction was not the last objective: %r" % (p.name, p.done_order))
        if len(orders) > 1 and sorted(orders[0]) != sorted(orders[1]):
            problems.append("the machines saw different objectives done: %r / %r" % tuple(orders))
    except (RuntimeError, mc2bot.Error) as e:
        problems.append(str(e))
    finally:
        for c in clients:
            try:
                c.quit()
            except (OSError, mc2bot.Error):
                pass  # the game already went away; its log says why
        for p in procs:
            try:
                p.wait(60)
            except Exception:
                p.kill()
        xvfb.terminate()
    if not problems:
        problems += check_logs(out, names, nplayers, map_name or made_map(out, names[0]) or "?", primaries)
    return problems


def run_file(mode, seed, level, players):
    """A saved run on `level` with a curse choice due (code/coop/run.cpp RunSave)."""
    text = "FITini\n[Run]\nl Mode = %d\nul Seed = %d\nl Level = %d\nl Choosing = 1\n" % (mode, seed, level)
    text += "l Offer0 = %d\nl Offer1 = %d\nl Offer2 = %d\nl Picks = 0\n" % (5 * 256 + 4, 0 * 256 + 2, 6 * 256 + 1)
    for i, (name, money) in enumerate(players):
        text += "\n[Player%d]\nst Name = \"%s\"\nl Money = %d\n" % (i, name, money)
    return text + "\nFITend\n"


def run_rogue(args, game_dir, n):
    """A roguelike run over args.levels levels; returns problems."""
    mode = {"assault": 2, "defense": 3}[args.rogue]
    seed = int(args.seed, 16)
    out = os.path.abspath(os.path.join(args.out, "%dp" % n))
    os.makedirs(out, exist_ok=True)
    # MC2_RUN_MOD: every player unlocks the level's first mod and fits it on their first 'Mech (R5)
    env = {"MC2_GAME_MODE": "rogue_" + args.rogue, "MC2_RUN_SEED": "%08x" % seed, "MC2_RUN_PICK": "0",
           "MC2_RUN_MOD": "1",
           # R5: every player 'Mech's first weapon class marks what it hits and splashes
           "MC2_RUN_TEST_HIT": "mark=0.1:5;splash=0.2:60"}
    user_from = None
    user_text = None
    first = args.start_level or 1
    if first > 1:
        # the players' names come from the prefs the test writes: unknown
        # here, so the saved run has nobody yet (all join with the budget)
        user_text = {"rogue_%s.run" % args.rogue: run_file(mode, seed, first, [])}
    problems = []
    for level in range(first, first + args.levels):
        names = ["host%d" % level] + (["client%d" % level] if n > 1 else [])
        print("level %d" % level, flush=True)
        started = time.time()
        p = run_game(game_dir, out, args.renderer, n, None, args.port + 10 * n, args.timeout, args.capture,
                     env=env, names=names, user_from=user_from, user_text=user_text)
        log = open(os.path.join(out, names[0], "game.log"), errors="replace").read()
        # R4: the host works out each player's synergy as their units appear
        want = ["[run] level %d won" % level, "[run] synergy of commander 0:",
                # R5: weapon-class hit effects reach the host's hits
                "[run] test hit effects on ", "[run] hit effect mark: unit "]
        # R5: each player's unlock and fit reach the host, and the host gives the unit the mod
        players = set(re.findall(r"\[run\] (.+?) (?:joins the run with|brings) \d+ C-Bills", log))
        if len(players) != n:
            p.append("the run has players %r" % sorted(players))
        for name in sorted(players):
            # a mod stays unlocked: later levels may offer it again
            want += ["[run] %s fits mod " % name, " of %s\n" % name]
            if level == first:
                want.append("[run] %s unlocks mod " % name)
        if n > 1:
            # R3: the client rerolls its shop; its preparation uses its own shop (salt 0x11:
            # second player, one reroll), the host's the level's own
            if not re.search(r"\[run\] .+ rerolls the shop for 20000 C-Bills \(reroll 1, gen1_\w+shop11\)", log):
                p.append("the host did not sell the client a reroll")
            clog = open(os.path.join(out, names[1], "game.log"), errors="replace").read()
            if not re.search(r"\[run\] my shop gen1_[xz][0-9a-f]{8}_\d\dshop11\n", clog):
                p.append("the client did not prepare with its own rerolled shop")
            hlog_shop = re.search(r"\[run\] my shop gen1_[xz][0-9a-f]{8}_\d\dshop\n", log)
            if not hlog_shop:
                p.append("the host did not prepare with the level's shop")
        if level == first and first > 1:
            # hit chance -8% for the players (the host gives the units their multipliers); the
            # enemy's blessing makes the level a step harder: the room changes to that map at once
            want += ["[run] picked curse 5, enemy blessing 4 (1 curses)", "[run] curses on "]
            if not re.search(r"\[run\] room map gen1_[xz][0-9a-f]{8}_%02d\n" % (first + 1), log):
                p.append("the room did not change to the harder map after the curse choice")
        if level > first:
            want += ["[run] rogue_%s: carrying on, seed %08x, level %d" % (args.rogue, seed, level)]
            # every player brings what the last level left them
            last = open(os.path.join(out, user_from, "game.log"), errors="replace").read()
            ends = re.findall(r"\[run\] level %d won((?:, [^,\n]+ \d+)+)" % (level - 1), last)
            for name, money in re.findall(r", ([^,\n]+) (\d+)", ends[-1] if ends else ""):
                want.append("[run] %s brings %s C-Bills" % (name, money))
        p += ["host log lacks %r" % w for w in want if w not in log]
        if args.summary:
            ends = re.findall(r"\[run\] level %d (won|lost)((?:, [^,\n]+ \d+)+)" % level, log)
            money = [int(m) for m in re.findall(r" (\d+)(?=,|$)", ends[-1][1])] if ends else []
            with open(args.summary, "a") as f:
                f.write(json.dumps({"seed": args.seed, "players": n, "level": level,
                                    "result": ends[-1][0] if ends else "none", "money": money,
                                    "seconds": round(time.time() - started), "map": made_map(out, names[0])}) + "\n")
        if n > 1:
            clog = open(os.path.join(out, names[1], "game.log"), errors="replace").read()
            if "[run] host's run: level %d" % level not in clog:
                p.append("the client did not see the host's run on level %d" % level)
        problems += ["level %d: %s" % (level, x) for x in p]
        if p:
            break
        user_from = names[0]
        user_text = None
    return problems


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("game_dir")
    ap.add_argument("--renderer", default="gl")
    ap.add_argument("--out", default="coop_bot_out")
    ap.add_argument("--timeout", type=int, default=600, help="seconds per game")
    ap.add_argument("--players", default="both", choices=("1", "2", "both"))
    ap.add_argument("--map", default="coop01")
    ap.add_argument("--capture", help="frames to screenshot (comma separated), into each game's folder")
    ap.add_argument("--port", type=int, default=29700, help="room port (bot ports follow it)")
    ap.add_argument("--rogue", choices=("assault", "defense"), help="play a roguelike run instead of --map")
    ap.add_argument("--levels", type=int, default=2, help="--rogue: levels to play")
    ap.add_argument("--start-level", type=int, help="--rogue: start from a saved run on this level")
    ap.add_argument("--seed", default="5eed0001", help="--rogue: the run's seed (hex)")
    ap.add_argument("--summary", help="--rogue: write each level's result here (JSON lines, scripts/rogue_sim.py)")
    args = ap.parse_args()
    game_dir = os.path.abspath(args.game_dir)
    counts = (1, 2) if args.players == "both" else (int(args.players),)
    failed = False
    for n in counts:
        if args.rogue:
            problems = run_rogue(args, game_dir, n)
            for p in problems:
                print("  FAIL %s" % p)
            print("%d player(s): %s" % (n, "FAIL" if problems else "ok"), flush=True)
            failed = failed or bool(problems)
            continue
        out = os.path.abspath(os.path.join(args.out, "%dp" % n))
        os.makedirs(out, exist_ok=True)
        problems = run_game(game_dir, out, args.renderer, n, args.map, args.port + 10 * n, args.timeout,
                            args.capture)
        for p in problems:
            print("  FAIL %s" % p)
        print("%d player(s): %s" % (n, "FAIL" if problems else "ok"), flush=True)
        failed = failed or bool(problems)
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
