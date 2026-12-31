#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""LAN multiplayer end to end: several games of the program on this machine.

    run_net_test.py <game_dir> [--scenario NAME] [--renderer gl|gpu]
                    [--out DIR] [--timeout S] [--language CODE]

The games run headless (Xvfb, fixed time step, scripted mouse and keys),
each with its own user data directory, and talk over 127.0.0.1. Usually

  host    main menu -> Multiplayer -> Local network -> Host game "ROOM",
          prepares a mech and pilot, launches once the client is ready
  client  main menu -> Multiplayer -> Local network -> LAN browser, picks
          the room, joins and prepares a mech and pilot

and both load WetWork (mc2_m01) with their prepared mechs.

A scenario is one class below: what it tests (its text), what each game
does (host, client; play when the games start or stop in another way) and
what must have happened (check). The base class is the plain run, so a
scenario only says what is different. A new class with @scenario runs in
scripts/run_e2e.py (and in CI) without further changes. Starting games and
reading what they left behind is scripts/lan_games.py.

Every game of every scenario must exit cleanly (or run until the test
stops it) and log no STOP, assertion or crash, nor a translated file name
(scripts/log_checks.py). --language <code> plays the client in that
language pack (the host where there is no client).
"""

import argparse
import math
import os
import re
import sys
import tempfile
import time
from collections import defaultdict

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from lan_games import (  # noqa: E402
    AIR_STRIKE_ID, AWAY_ID, BACK_ID, DIALOG_YES, DIALOG_YES_ID, ENEMY_TEAM,
    FIRST_ROOM, FOG_OF_WAR_ID, LEAVE_YES_ID, LOADOUT_VIEW_ID, MAP_INFO_CLOSE_ID, MAP_INFO_ID,
    MENU_MAIN_ID, MINELAYER_ID, MISSION_STARTED, NEXT_ID, PAUSE_ABORT, PAUSE_KICK, PREPARE_ID,
    RECOVERY_ID, REPO, RP_FOR_MECHS_ID, RP_UP_ID, RUN_BUTTON_ID, Run, START_GAME, START_GAME_ID,
    SUPPORT_TAB_ID, SYSTEM_CLOSE_ID, SYSTEM_ID, TUTORIAL_BUTTON_ID, TUTORIAL_NEVER_ID,
    TUTORIAL_YES_ID, UNLIMITED_AMMO_ID, host_room_script, join_room_script, lan_browser,
    prepare_mech, prepare_two_mechs)
from run_flow_tests import MAIN_MENU_IDS, button, click, key, wait  # noqa: E402
from run_screenshot_tests import FAST_ARGS, FIXED_ARGS  # noqa: E402

CLIENT_MOVE_TO = (300, 200)   # mission: terrain up and left of the screen centre
CLIENT_STRIKE_AT = (400, 250)  # mission: where the client's air strike lands
START_AT = 3000               # the usual host presses Start here, once the client is ready

SCENARIOS = {}  # name: class; scripts/run_e2e.py runs them all


def scenario(name):
    def add(cls):
        cls.name = name
        SCENARIOS[name] = cls
        return cls
    return add


class Play:
    """What one game does: its input script, the frame it stops at if
    nothing ended it before, and the other arguments of Run.start."""

    def __init__(self, script, frames, **options):
        self.script, self.frames, self.options = script, frames, options


# --- the usual host and client ----------------------------------------------

def prepared_host(ready=("ready",), room=()):
    """Host a room, change its settings (room), prepare a mech, wait for the
    client to be seen in each state of ready, press Start."""
    # Try starting before preparation (a click on the disabled button), then
    # start: 'button' holds until Start is enabled, that is until both
    # players are ready; the new modes may start alone, so wait for the client
    return (host_room_script() + list(room) + click(1500, *START_GAME) + prepare_mech(1700) +
            [e for i, state in enumerate(ready) for e in wait(START_AT - 50 + i, "[net] commander 1 %s" % state)] +
            button(START_AT, START_GAME_ID))


def leave_after_client(frame=START_AT + 100):
    """The client's goodbye ends the host's run (the frame count is a limit)."""
    return wait(frame, "[net] peer 0 disconnected") + ["%d quit" % (frame + 30)]


def join_and_prepare(filter_clicks=0):
    return join_room_script(filter_clicks) + prepare_mech(2200)


def join_by_address():
    """Internet, Direct TCP/IP: type this machine's address and join."""
    return (button(600, MAIN_MENU_IDS["multiplayer"]) + button(800, INTERNET_ID) + click(900, 590, 351) +
            ["%d key %s" % (920 + 5 * i, k) for i, k in enumerate("127.0.0.1")] + button(1000, JOIN_ADDRESS_ID))


def ten_addresses(game_dir):
    """options.cfg with a full list of addresses joined before."""
    with open(os.path.join(game_dir, "minprefs.cfg"), newline="") as f:
        prefs = f.read()
    prefs = prefs.replace("b Tutorials = TRUE\r\n", "b Tutorials = TRUE\r\nl ModeTutorialsOff = 1022\r\n")
    return re.sub(r'(IPAddress(\d) = )""', r'\1"10.0.0.\2"', prefs)


def play_mission(frame, frames, actions=()):
    """Client: hold at frame until its mission started, then the actions
    (frame offsets from then) and leave after so many frames of mission."""
    return (wait(frame, MISSION_STARTED) + ["%d %s" % (frame + offset, action) for offset, action in actions] +
            ["%d quit" % (frame + frames)])


# --- checks several scenarios share -----------------------------------------

def check_loaded(run):
    """The client found and joined the room, both machines passed every step
    of the loading handshake and loaded the two prepared mechs."""
    host_log, client_log = run["host"].log, run["client"].log
    problems = []
    for game in (run["host"], run["client"]):
        for step, cids in ((6, (0,)), (0, (0,)), (1, (0, 1)), (2, (0, 1)), (4, (0, 1))):
            problems += game.lacks(*["[net] mission setup %d from commander %d" % (step, cid) for cid in cids])
    problems += run["client"].lacks("[net] found room \"room\"", "[net] joined as commander 1")
    if "joined as commander 1" not in host_log:
        problems.append("host log lacks the join")
    if "mp: the host's game mods differ" in client_log:
        problems.append("client was told about other game mods without any")
    h_units, c_units = run["host"].state().units, run["client"].state().units
    common = sorted(set(h_units) & set(c_units))
    if (not common or h_units[common[0]] != c_units[common[0]]
            or len([u for u in h_units[common[0]].values() if u[4] != ENEMY_TEAM]) != 2):
        problems.append("both players must load the two prepared mechs")
    return problems


def check_spawn_zones(run):
    """Random spawn zones away from neutral turrets (the battle keeps the
    first zones so that the two sides meet in time)."""
    return [] if "[mp] spawn zones" in run["host"].log else ["host log lacks the spawn zone choice"]


def readiness_seen_by_host(run, pattern):
    """The client's states in the host's log, repeats left out."""
    states = ["".join(m) if isinstance(m, tuple) else m for m in re.findall(pattern, run["host"].log)]
    return [s for i, s in enumerate(states) if i == 0 or s != states[i - 1]]


def returned_to_room(log):
    """The room screen shows again after the mission's end."""
    end = max(log.find("[net] mission ended"), log.find("[net] mission over"))
    return end != -1 and "[net] room screen" in log[end:]


def lasting_difference(h_units, c_units, seconds):
    """Destroyed and disabled units may differ for two seconds (a lag)."""
    lagging = 0
    for s in seconds:
        diff = [i for i in h_units[s] if i in c_units[s] and h_units[s][i][2:4] != c_units[s][i][2:4]]
        lagging = lagging + 1 if diff else 0
        if lagging > 2:
            return ["destroyed or disabled units differ for 3 seconds at %d: %s" % (s, diff)]
    return []


def furthest_apart(h_units, c_units, seconds):
    """(distance, problems): positions of live units, at seconds both
    machines also recorded the second before: a machine that stalled (a
    loaded CI runner) writes the position it had before the stall first and
    catches up a moment later."""
    worst = (0.0, None, None)
    for s in seconds:
        if s - 1 not in h_units or s - 1 not in c_units:
            continue
        for i, (x, y, destroyed, disabled, _team) in h_units[s].items():
            if destroyed or disabled or i not in c_units[s] or any(c_units[s][i][2:4]):
                continue
            d = math.hypot(x - c_units[s][i][0], y - c_units[s][i][1])
            if d > worst[0]:
                worst = (d, s, i)
    if worst[0] > 300.0:  # a couple of map cells
        return worst[0], ["unit %s is %.0f apart at second %s" % (worst[2], worst[0], worst[1])]
    return worst[0], []


def check_long_mission(run):
    seconds = set(run["host"].state().units) & set(run["client"].state().units)
    return [] if len(seconds) >= 30 else ["only %d seconds of mission on both machines" % len(seconds)]


def check_same_fight(run, losses=True):
    """There was a fight, and both machines agree on it. losses False: the
    destroyed units leave the roster, so nobody counts them here."""
    problems = check_long_mission(run)
    if problems:
        return problems
    host, client = run["host"].state(), run["client"].state()
    common = sorted(set(host.units) & set(client.units))
    # Each player must see the other's mech on screen once they meet.
    if not host.seen or not client.seen:
        problems.append("enemy mech never visible (host saw %s, client saw %s)"
                        % (sorted(host.seen), sorted(client.seen)))
    knocked_out = sum(1 for u in host.units[common[-1]].values() if u[2] or u[3])
    if knocked_out == 0 and losses:
        problems.append("no unit was destroyed or disabled (no fight?)")
    problems += lasting_difference(host.units, client.units, common)
    distance, apart = furthest_apart(host.units, client.units, common)
    problems += apart
    tallies = sorted(set(host.kills) & set(client.kills))
    if tallies and host.kills[tallies[-1]] != client.kills[tallies[-1]]:
        problems.append("kills differ at %d: host %s client %s" %
                        (tallies[-1], host.kills[tallies[-1]], client.kills[tallies[-1]]))
    print("  %d seconds compared, %d units knocked out, max distance %.0f, kills %s" %
          (len(common), knocked_out, distance, " ".join(host.kills.get(common[-1], [])[:2])))
    return problems


def check_room_mode(run, mode):
    """The room list learns the room's game mode from the host's answer (F13):
    coop::GameMode, 0 for the original game, 1 for co-op."""
    found = re.findall(r'\[net\] room "[^"]*" mode (\d+) type (\d+)', run["client"].log)
    if not found:
        return ["client: the room list did not get the room's game mode"]
    if int(found[-1][0]) != mode:
        return ["client: the room list shows game mode %s, expected %d" % (found[-1][0], mode)]
    return []


# --- the scenarios ----------------------------------------------------------

class Scenario:
    """The plain run: the host's units attack the client's, the client leaves
    a set time after its mission started and the host once the client has
    gone (frame counts are only limits)."""
    name = None
    language_games = ("client",)   # who plays the language pack of --language
    needs_generated_maps = False   # the maps scripts/genmap_poc.py writes (--stress 120)
    # MC2_NET_TEST_CHARGE: after 10 seconds the host's units attack
    host_env = {"MC2_NET_TEST_CHARGE": "1"}
    client_env = {}
    mission_frames = 4000          # the client plays this long

    def host(self):
        return Play(prepared_host() + leave_after_client(), 15000, env=self.host_env, captures="1350")

    def client(self):
        return Play(join_and_prepare() + play_mission(3500, self.mission_frames), 9500, env=self.client_env)

    def start(self, run, name, play):
        return run.start(name, play.script, play.frames, **play.options)

    def start_host(self, run):
        host = self.start(run, "host", self.host())
        run.wait_until(host, lambda: "[net] hosting" in host.log)
        return host

    def play(self, run):
        """Start the games; the runner waits for those that still run."""
        self.start_host(run)
        self.start(run, "client", self.client())

    def check(self, run):
        """Problems beyond Game.exit_problems, which every game is held to."""
        return check_loaded(run) + check_same_fight(run)


class Alone(Scenario):
    """The host plays alone."""
    language_games = ("host",)

    def play(self, run):
        self.start_host(run)


@scenario("battle")
class Battle(Scenario):
    """The host's units attack the client's after 10 seconds. The client
    orders its units across the terrain, presses Pause (multiplayer has none),
    calls an air strike and holds Tab for the match stats (F12). Both machines
    must agree on destroyed and disabled units, the kill tallies and, within
    a couple of map cells, on where the live units are."""

    def host(self):
        # resource points for the client's air strike (+1000 a click)
        points = [e for f in range(1150, 1350, 10) for e in button(f, RP_UP_ID)]
        return Play(prepared_host(room=points) + leave_after_client(), 15000, env=self.host_env, captures="1350")

    def client(self):
        # hold until the client's mission has started, then act at once:
        # depending on who hits first the battle can end within a few
        # hundred frames. E selects the units (all on screen); the air strike
        # lands after the battle ends.
        return Play(join_and_prepare() + play_mission(3500, self.mission_frames, (
            (100, "key E"), (120, "move %d %d" % CLIENT_MOVE_TO), (130, "click left"),
            (140, "key Pause"), (180, "key Pause"),
            (190, "button %d" % SUPPORT_TAB_ID), (210, "button %d" % AIR_STRIKE_ID),
            (230, "move %d %d" % CLIENT_STRIKE_AT), (240, "click left"),
            (260, "keydown Tab"), (300, "keyup Tab"))), 9500)

    def check(self, run):
        problems = check_loaded(run) + check_same_fight(run)
        if not check_long_mission(run):
            problems += self.check_client_orders(run)
        return problems + self.check_match_stats(run["client"].log) + check_room_mode(run, 0)

    def check_client_orders(self, run):
        problems = []
        host_log, h_units = run["host"].log, run["host"].state().units
        common = sorted(set(h_units) & set(run["client"].state().units))
        # the client's own order goes through the host (sendPlayerOrder,
        # handlePlayerOrder) and its units move on both machines
        if "[net] order " not in host_log or " from commander 1 " not in host_log:
            problems.append("host never got an order from the client")
        mine, last = {i: u for i, u in h_units[common[0]].items() if u[4] == 1}, h_units[common[-1]]
        if not any(i in last and math.dist(last[i][:2], mine[i][:2]) >= 100 for i in mine):
            problems.append("the client's units did not move (%d tracked)" % len(mine))
        # multiplayer has no pause: the client's Pause key changes nothing
        if "[net] paused" in host_log or "[net] paused" in run["client"].log:
            problems.append("the battle was paused")
        # the client's air strike (sendPlayerArtillery) is decided by the host
        # (the battle ends before it lands; flow airstrike checks the hit)
        if "[net] artillery 1 from commander 1" not in host_log:   # 1: ARTILLERY_LARGE
            problems.append("host never got the client's air strike")
        return problems

    def check_match_stats(self, log):
        """Hold-Tab stats panel (F12) on the client: it opens and closes with Tab
        and lists both players with the numbers the host sent."""
        if "[stats] panel shown" not in log or "[stats] panel hidden" not in log:
            return ["client: the stats panel did not open and close with Tab"]
        rows = re.findall(r"\[stats\] player (\d+) kills -?\d+ mech kills -?\d+ losses -?\d+ dealt (\d+) taken (\d+) ping (\d+)", log)
        if len(rows) < 2:
            return ["client: stats panel lists %d players" % len(rows)]
        # (the two can differ: hits on and from turrets have no player)
        print("  stats panel: " + ", ".join("player %s dealt %s taken %s ping %s" % r for r in rows))
        return []


@scenario("logistics")
class Logistics(Scenario):
    """Each player buys a mech, assigns a pilot and returns to the room. The
    client reopens preparation, backs out (still ready: its drop has a piloted
    mech), then goes through preparation again. The host must observe ready,
    unready, ready, unready and ready before launching. Both games must load
    the two prepared mechs."""
    mission_frames = 600           # this checks the room, not the battle
    host_env = {"MC2_NET_LOG": "2"}
    filter_clicks = 0
    look_first = ()                # what the client does before it prepares again

    def host(self):
        return Play(prepared_host(("ready", "not ready", "ready", "not ready", "ready")) + leave_after_client(),
                    11500, env=self.host_env, captures="1480,1770,2470,2770,2870")

    def client(self):
        return Play(join_and_prepare(self.filter_clicks) + list(self.look_first) +
                    button(3850, PREPARE_ID) + button(4200, BACK_ID) +
                    button(4700, PREPARE_ID) + button(5000, NEXT_ID) + button(5300, NEXT_ID) + button(5600, NEXT_ID) +
                    play_mission(5700, self.mission_frames), 10500, captures="2180,3600,3650,4490,5500,5900")

    def check(self, run):
        problems = check_loaded(run) + check_spawn_zones(run)
        seen = "".join(readiness_seen_by_host(run, r"player update from commander 1: ready ([01])"))
        if not seen.endswith("10101"):
            problems.append("client readiness seen by the host: %s (expected ...10101: Prepare "
                            "unreadies, Back and Next ready again)" % seen)
        return problems


@scenario("version")
class Version(Scenario):
    """The host pretends to be release 9.9.9 with another network protocol.
    The client must list the room as incompatible, show the version dialog
    when Join is pressed and never connect. Captures: the client's 1380 (room
    list) and 1560 (dialog)."""

    def host(self):
        return Play(host_room_script(), 15000,
                    env={"MC2_NET_TEST_VERSION": "9.9.9", "MC2_NET_TEST_PROTOCOL": "MC2NET-T"})

    def client(self):
        return Play(join_room_script(), 1600, captures="1380,1560")

    def play(self, run):
        super().play(run)
        run["client"].finish(run.deadline)
        run["host"].stop()  # it kept its room open until the client was done

    def check(self, run):
        problems = run["client"].lacks('[net] found room "room"',
                                       '[net] room "room" is not compatible (version 9.9.9')
        if "[net] joining" in run["client"].log:
            problems.append("client tried to join an incompatible room")
        if re.search(r"\[net\] peer \d+ connected", run["host"].log):
            problems.append("a client connected to the host")
        for frame in (1380, 1560):
            if not os.path.exists(run["client"].path("capture_%06d.png" % frame)):
                problems.append("client frame %d was not captured" % frame)
        return problems


@scenario("away")
class Away(Scenario):
    """After preparing, the client opens and closes Map Info (players stay
    visible behind it, capture 3500), steps away (Away), comes back (I'm
    back), opens the System menu and closes it. The host tries to start while
    the client is away. The host must see ready, away, ready, unready, ready,
    and the game must only start after that. The host uses a mod (the blue
    main menu package, a texture: client part only): the client must not be
    told about other mods (F9)."""
    mission_frames = 600

    def host(self):
        # the first Start falls while the client is away and must do
        # nothing; the second once the client is back from its System menu
        script = (host_room_script() + prepare_mech(1700) +
                  wait(2950, "[net] commander 1 ready") + wait(2951, "[net] commander 1 not ready") +
                  click(3050, *START_GAME) + wait(3100, "[net] commander 1 ready") +
                  wait(3101, "[net] commander 1 not ready") + wait(3102, "[net] commander 1 ready") +
                  button(3200, START_GAME_ID) + leave_after_client(3300))
        return Play(script, 12000, env={"MC2_NET_LOG": "2"}, captures="3060", mods=("blue_main_menu.mc2mod",))

    def client(self):
        # the host tries to start about 100 frames into the away time
        script = (join_and_prepare() + button(3400, MAP_INFO_ID) + button(3550, MAP_INFO_CLOSE_ID) +
                  button(3700, AWAY_ID) + button(4400, AWAY_ID) +
                  button(4800, SYSTEM_ID) + button(5100, SYSTEM_CLOSE_ID) + play_mission(5300, self.mission_frames))
        return Play(script, 11000, captures="3500,3600,3900,4600,5000")

    def check(self, run):
        problems = check_loaded(run) + check_spawn_zones(run)
        problems += run["host"].lacks("1. blue_main_menu 1.0.0", "Game part (must match in LAN games): none")
        # (ready, away) pairs: ready, away, ready, System menu, ready
        update = "player update from commander 1: ready "
        seen = readiness_seen_by_host(run, update + r"([01]) away ([01])")
        if "".join(seen[-5:]) != "1001100010":
            problems.append("client states seen by the host: %s (expected ... 10 01 10 00 10)" % " ".join(seen))
        setup = run["host"].log.find("[net] mission setup")
        if setup != -1 and setup < run["host"].log.rfind(update + "1 away 0"):
            problems.append("the game started before the client was back and ready")
        return problems


@scenario("rejoin")
class Rejoin(Scenario):
    """The client opens preparation, leaves the room from the briefing's
    System menu, joins again and prepares (this used to reuse the old
    preparation and lose the mission). Both games must load the two prepared
    mechs."""
    mission_frames = 600

    def host(self):
        return Play(prepared_host() + leave_after_client(), 11500, env={"MC2_NET_LOG": "2"},
                    captures="1480,1770,2470,2770,2870")

    def client(self):
        # leave from the briefing, join again at 2600, prepare at 3800
        script = (join_room_script() + button(1600, PREPARE_ID) + button(1900, SYSTEM_ID) +
                  button(2000, MENU_MAIN_ID) + button(2150, LEAVE_YES_ID) +
                  lan_browser(2600) + click(3400, *FIRST_ROOM) + button(3450, NEXT_ID) +
                  prepare_mech(3800) + play_mission(5000, self.mission_frames))
        return Play(script, 10500, captures="1960,2060,3500,3900")

    def check(self, run):
        problems = check_loaded(run) + check_spawn_zones(run)
        if run["client"].log.count("[net] joined as commander") != 2:
            problems.append("client must join the room twice")
        return problems


@scenario("abort")
class Abort(Scenario):
    """The host opens the pause menu, ends the mission for everyone (Abort ->
    Yes), and both players go from the stats screen back to the room."""

    def host(self):
        # 600 frames after both loaded the mission; the host stays until the
        # client has gone, so that the client's return to the room is not cut
        # short by its goodbye
        f = START_AT + 100
        script = (prepared_host() + wait(f, "[net] mission setup 4 from commander 1") +
                  ["%d key Escape" % (f + 600)] + click(f + 700, *PAUSE_ABORT) +
                  click(f + 800, *DIALOG_YES) + button(f + 1800, NEXT_ID) + leave_after_client(f + 1900))
        return Play(script, 15000)

    def client(self):
        # Next on the stats screen, then leave once back in the room
        script = (join_and_prepare() + wait(3400, MISSION_STARTED) +
                  wait(3401, "[net] mission over") + button(3600, NEXT_ID) +
                  wait(3700, "[net] room screen") + ["3800 quit"])
        return Play(script, 12800)

    def check(self, run):
        host_log, client_log = run["host"].log, run["client"].log
        problems = check_loaded(run) + check_spawn_zones(run)
        if "[net] mission ended by the host" not in host_log:
            problems.append("host did not end the mission")
        if "[net] mission over, winning team -1" not in client_log:
            problems.append("client did not get the end of the mission")
        problems += ["%s did not return to the room" % what
                     for what, log in (("host", host_log), ("client", client_log)) if not returned_to_room(log)]
        if "[net] mission setup" in client_log[client_log.rfind("[net] mission over"):]:
            problems.append("client loaded the mission again from the room")
        return problems


@scenario("hostlost")
class HostLost(Scenario):
    """The host's game is killed during the mission. The client must leave
    the mission by itself and offer to reconnect on the main menu (F14;
    client/capture_*.png)."""

    def host(self):
        return Play(prepared_host(), 20000)

    def client(self):
        script = (join_and_prepare() + wait(3400, MISSION_STARTED) +
                  wait(3401, "mp: host lost dialog") + ["3500 quit"])
        return Play(script, 14000)

    def play(self, run):
        super().play(run)
        host = run["host"]
        run.wait_until(host, lambda: host.state().units)
        time.sleep(5)
        host.stop()

    def check(self, run):
        return run["client"].lacks(MISSION_STARTED, "mp: lost the connection to the host",
                                   "mp: host lost dialog (reconnect offered)")


@scenario("solo")
class Solo(Alone):
    """The host opens a co-op room and starts alone, with no client at all.
    It takes the room's tutorial (Yes, Enter through six cards) and sees its
    three mission cards: one moves on by time, one by Tab (stats), one by K
    (supply). The mission must keep running (one team is not "last team
    standing"); after about 80 seconds the host ends it from the pause menu
    and returns to the room from the stats screen. Meanwhile an original-game
    room (another game on its own port) tries the same: Start must do nothing
    with one player."""

    def host(self):
        # the mission's cards (M2 S6): the first moves on after 12 s, the
        # second when Tab shows the stats, the third when K asks for a supply
        # drop; the mission ends some 2000 frames (80 s) after it started
        script = (host_room_script() + button(1450, TUTORIAL_YES_ID) +
                  ["%d key Return" % f for f in range(1500, 1630, 25)] +
                  prepare_mech(1700) + button(3200, START_GAME_ID) +
                  wait(3300, MISSION_STARTED) +
                  wait(3310, "[tutorial] coop mission step 2/3") + ["3330 keydown Tab", "3370 keyup Tab"] +
                  wait(3400, "[tutorial] coop mission step 3/3") + ["3420 key K"] +
                  ["5300 key Escape"] + click(5400, *PAUSE_ABORT) +
                  click(5500, *DIALOG_YES) + button(5600, NEXT_ID) +
                  wait(5700, "[net] room screen") + ["5800 quit"])
        return Play(script, 11000, env={"MC2_GAME_MODE": "coop"}, captures="3300,6000", tutorials=True)

    def play(self, run):
        run.start("classic", host_room_script() + prepare_mech(1700) + click(3200, *START_GAME), 3700,
                  captures="3400", port=run.other_port())
        super().play(run)

    def check(self, run):
        log = run["host"].log
        problems = run["host"].lacks("[net] game mode coop", "[coop] budget 1500000 per player (1 players)",
                                     MISSION_STARTED, "[net] mission ended by the host")
        # the tutorial: six room cards, then three in the mission (time, Tab, K)
        tut = [l.strip() for l in log.splitlines() if l.startswith("[tutorial]")]
        want = (["[tutorial] ask coop"] + ["[tutorial] coop step %d/6" % i for i in range(1, 7)] +
                ["[tutorial] coop done", "[tutorial] coop mission step 1/3", "[tutorial] coop mission step 2/3 (time)",
                 "[tutorial] coop mission step 3/3 (stats)", "[tutorial] coop mission done"])
        if tut != want:
            problems.append("tutorial log %s, expected %s" % (tut, want))
        if "[net] mission over" in log:
            problems.append("the mission ended by itself: %s" %
                            re.search(r"\[net\] mission over[^\n]*", log).group(0))
        end = log.find("[net] mission ended by the host")
        if end != -1 and "[net] room screen" not in log[end:]:
            problems.append("host did not return to the room")
        units = run["host"].state().units
        if len(units) < 60:
            problems.append("only %d seconds of mission" % len(units))
        else:
            print("  %d seconds of mission alone" % len(units))
        classic_log = run["classic"].log
        if "[net] mission setup" in classic_log:
            problems.append("an original-game room started with one player")
        if "[tutorial]" in classic_log:
            problems.append("an original-game room offered a tutorial")
        return problems


@scenario("effects")
class Effects(Alone):
    """As solo, but MC2_COOP_TEST_BURN=1 sets the host's units on fire (a
    damage-over-time status effect) 20 seconds in. They must burn down and the
    mission must end by itself with nobody winning."""

    def host(self):
        # then Next on the stats screen ('button' holds until it is shown)
        script = (host_room_script() + prepare_mech(1700) + button(3200, START_GAME_ID) +
                  wait(3300, "[net] mission over") + button(3400, NEXT_ID) +
                  wait(3500, "[net] room screen") + ["3600 quit"])
        return Play(script, 12000, captures="6000",
                    env={"MC2_GAME_MODE": "coop", "MC2_COOP_TEST_BURN": "1",
                         # eight results cards (two rows) from the one player
                         "MC2_RESULTS_TEST_PLAYERS": "8"})

    def check(self, run):
        problems = []
        log = run["host"].log
        m = re.search(r"\[coop\] test burn on (\d+) units", log)
        if not m or int(m.group(1)) < 1:
            problems.append("no unit was set on fire")
        if "[net] mission over, winning team -1" not in log:
            problems.append("the mission did not end with the units burnt down")
        end = log.find("[net] mission over")
        if end != -1 and "[net] room screen" not in log[end:]:
            problems.append("host did not return to the room")
        # new modes end on their own results screen: one card per player, each
        # with an award (the host lost its only mech to the fire). The host's card
        # is copied to eight (MC2_RESULTS_TEST_PLAYERS) with growing numbers: the
        # two-row layout, and every award once (Wingman for the rest)
        cards = re.findall(r"\[results\] player (\d+) kills (\d+) mech kills (\d+) losses (\d+) "
                           r"dealt (\d+) taken (\d+) award (\w+)", log)
        if "[results] shown: lost, 8 players" not in log:
            problems.append("the new-mode results screen was not shown with eight cards")
        elif len(cards) != 8 or cards[0][0] != "0" or int(cards[0][3]) < 1:
            problems.append("results cards: %s" % cards)
        else:
            awards = sorted(c[6] for c in cards)
            if awards != sorted(["kills", "mech_kills", "dealt", "taken", "survivor", "wingman", "wingman", "wingman"]):
                problems.append("results awards: %s" % awards)
        return problems


@scenario("coop")
class Coop(Logistics):
    """As logistics, in a co-op room. Both players get the two-player budget
    (data/coop/budget.csv) and each machine receives the other's drop
    (NetLoadout), again after the client prepares a second time. Before
    joining, the client selects the room and switches the room list's filter
    to Versus and on to Co-op; it opens the host's 'Mech from the team's drops
    (read only) and closes it with Esc."""
    host_env = {"MC2_NET_LOG": "2", "MC2_GAME_MODE": "coop"}
    filter_clicks = 2
    look_first = (wait(3500, "[coop] loadout of commander 0: 1 mechs") + button(3550, LOADOUT_VIEW_ID) +
                  ["3700 key Escape"])

    def check(self, run):
        return (super().check(run) + self.check_drops(run) + check_room_mode(run, 1) +
                self.check_browser_filter(run["client"].log))

    def check_drops(self, run):
        problems = []
        host_log = run["host"].log
        client_log = run["client"].log
        if "[coop] budget 900000 per player (2 players)" not in host_log:
            problems.append("host did not set the two-player budget")
        else:
            # the host prepared alone (1500000): the smaller two-player budget
            # still pays for its drop, which stays with what is left moved by
            # the difference
            before, after = host_log.split("[coop] budget 900000 per player (2 players)", 1)
            mine = r"\[coop\] loadout of commander 0: (\d+) mechs, \d+ tons, (\d+) C-Bills left"
            was, now = re.findall(mine, before), re.findall(mine, after)
            # (a slow host may prepare only after the client has joined)
            if was and int(was[-1][0]) >= 1 and (not now or int(now[-1][0]) != int(was[-1][0]) or \
                    int(now[-1][1]) != int(was[-1][1]) - 600000):
                problems.append("host's drop did not follow the smaller budget: %s -> %s"
                                % (was[-1], now[-1] if now else None))
        got = re.findall(r"\[coop\] loadout of commander 1: (\d+) mechs", host_log)
        if not got or int(got[-1]) < 1:
            problems.append("host never received the client's drop")
        elif len(got) < 2:
            problems.append("host did not receive the client's changed drop")
        got = re.findall(r"\[coop\] loadout of commander 0: (\d+) mechs", client_log)
        if not got or int(got[-1]) < 1:
            problems.append("client never received the host's drop")
        if not re.search(r"\[room\] loadout view: commander 0 mech 0 \(.+, [1-9]\d* components\)", client_log):
            problems.append("the client could not open the host's 'Mech from the team's drops")
        return problems

    def check_browser_filter(self, log):
        """Room list mode filter (F13): Versus hides the co-op room, Co-op shows it."""
        problems = []
        if not re.search(r"\[browser\] listing 0 of 1 rooms \(filter 1\)", log):
            problems.append("client: the Versus filter did not hide the co-op room")
        if not re.search(r"\[browser\] listing 1 of 1 rooms \(filter 2\)", log):
            problems.append("client: the Co-op filter did not list the co-op room")
        # the selection follows the room, not its row
        sel = re.findall(r"\[browser\] selected (.*)", log)
        if len(sel) < 3 or sel[0] == "none" or sel[1] != "none" or sel[2] == "none":
            problems.append("client: room selection %s, expected the room, none (hidden), the room" % sel)
        return problems


@scenario("ammo")
class Ammo(Scenario):
    """As battle, in a co-op room: ammo is limited, so the fight uses it up;
    SUPPLY_S seconds in the host refills every unit (the fight starts at about
    50), and at CALL_S each player calls in a supply drop at its first unit
    (the host pays the resource points and takes half the ammo at 65, the
    client's call goes through MCMSG_RESUPPLY_CALL); the units next to the
    crates refill. Both machines must agree on each unit's ammo (once a second
    the host sends it) and the refill must show on both."""
    SUPPLY_S, CALL_S = 60, 70
    host_env = {"MC2_NET_TEST_CHARGE": "1", "MC2_GAME_MODE": "coop", "MC2_COOP_TEST_SUPPLY": str(SUPPLY_S),
                "MC2_COOP_TEST_CALL_SUPPLY": str(CALL_S)}
    client_env = {"MC2_COOP_TEST_CALL_SUPPLY": str(CALL_S)}

    def check(self, run):
        return super().check(run) + self.check_ammo(run)

    def check_ammo(self, run):
        problems = []
        host_log = run["host"].log
        if not re.search(r"\[coop\] test supply refilled [1-9]", host_log):
            problems.append("the test supply refilled no unit")
        # the called-in drops (MC2_COOP_TEST_CALL_SUPPLY): the host's own and the
        # client's through MCMSG_RESUPPLY_CALL, both shown on the client
        client_log = run["client"].log
        for cid in (0, 1):
            if not re.search(r"\[resupply\] commander %d called a drop at" % cid, host_log):
                problems.append("the host took no supply drop call of commander %d" % cid)
        if "[resupply] asked the host for a drop" not in client_log:
            problems.append("the client did not send its supply drop call")
        if len(re.findall(r"\[resupply\] crate \d+ \(called\)", client_log)) < 2:
            problems.append("the client did not see both called-in crates")
        if not re.search(r"\[resupply\] crate \d+ refilled unit", host_log):
            problems.append("no unit refilled at a called-in crate")
        h = run["host"].state().ammo
        c = run["client"].state().ammo
        common = sorted(set(h) & set(c))
        if not common:
            return problems + ["no ammo lines in the state files"]
        first = h[common[0]]
        used = any(h[s].get(u, v) < v for s in common for u, v in first.items())
        if not used:
            problems.append("no unit used ammo (unlimited ammo?)")
        # the client shows what the host had at most four seconds before (the
        # host sends ammo once a second, between the state file's samples)
        for s in common:
            def recent(u):
                values = [h[t][u] for t in range(s - 4, s + 1) if t in h and u in h[t]]
                # a few rounds of slack: shots between two samples
                return min(values) - 10 <= c[s][u] <= max(values) if values else True
            diff = [u for u in c[s] if u in h[s] and not recent(u)]
            if diff:
                problems.append("client ammo at %d is no recent host value: %s" %
                                (s, ["%d: client %d, host %d" % (u, c[s][u], h[s][u]) for u in diff]))
                break
        # the refill (MC2_COOP_TEST_SUPPLY): some unit has more ammo a few
        # seconds afterwards, on the client, than just before on the host
        before = [s for s in common if s < self.SUPPLY_S]
        after = [s for s in common if s >= self.SUPPLY_S + 2]
        if before and after:
            b, a = h[before[-1]], c[after[0]]
            if not any(a.get(u, 0) > v for u, v in b.items()):
                problems.append("no unit had more ammo after the refill (client view)")
        return problems


@scenario("classic_ammo")
class ClassicAmmo(Scenario):
    """As battle in an original-game room, but the host unticks Unlimited
    Ammo in the room. Ammo must run down on both machines, whatever the
    players' own Options say (they default to unlimited ammo). The host also
    ticks Fog of War (both machines must play with it) and RP for 'Mechs."""

    def host(self):
        settings = button(1300, UNLIMITED_AMMO_ID) + button(1320, FOG_OF_WAR_ID) + button(1340, RP_FOR_MECHS_ID)
        return Play(prepared_host(room=settings) + leave_after_client(), 15000, env=self.host_env, captures="1350")

    def check(self, run):
        problems = super().check(run)
        for what in ("host", "client"):
            a = run[what].state().ammo
            secs = sorted(a)
            if not secs:
                problems.append("%s: no ammo lines" % what)
                continue
            first = a[secs[0]]
            if not any(a[s].get(u, v) < v for s in secs for u, v in first.items()):
                problems.append("%s: ammo never ran down (unlimited ammo despite the room setting)" % what)
            # the room's fog of war option on an original map reaches both machines
            if "[fog] on:" not in run[what].log:
                problems.append("%s: no fog of war although the room turned it on" % what)
        host_log = run["host"].log
        if not re.search(r"\[net\] commander \d gains \d+ resource points", host_log):
            problems.append("host: nobody got resource points for a 'Mech")
        if "[room] fog of war on" not in host_log:
            problems.append("host: the fog of war check box did not toggle")
        return problems


@scenario("tutorial")
class Tutorial(Scenario):
    """The co-op room's tutorial (M2 S6), alone in four game runs:
    a: the question, Yes, cards (Enter, a click), Esc skips; the Tutorial
       button starts it again, Esc
    b: the question, Don't ask again (kept in options.cfg)
    c: b's user data, a restart: no question
    d: a co-op room on a generated escort map (M5 K4): the escort mission's
       own cards, Yes, Enter through all four"""
    language_games = ("tutorial",)

    def play(self, run):
        coop = {"MC2_GAME_MODE": "coop"}
        ask_yes = host_room_script() + button(1450, TUTORIAL_YES_ID)
        # a and b side by side, c once b is done, d beside it
        run.start("tutorial_a", ask_yes + ["1600 key Return"] + click(1700, 400, 300) + ["1800 key Escape"] +
                  button(1900, TUTORIAL_BUTTON_ID) + ["2000 key Escape"], 2200, coop,
                  captures="1400,1550,1650,1750,1850,1950,2100", tutorials=True)
        run.start("tutorial_b", host_room_script() + button(1450, TUTORIAL_NEVER_ID), 1700, coop,
                  captures="1400,1550", tutorials=True, port=run.other_port())
        run.finish()
        run.start("tutorial_c", host_room_script(), 1700, coop, captures="1550", tutorials=True,
                  user_from="tutorial_b")
        run.start("tutorial_d", ask_yes + ["%d key Return" % f for f in (1600, 1650, 1700, 1750)], 1900,
                  dict(coop, MC2_NET_TEST_MAP="gen1_e00000002_03"), captures="1550", tutorials=True,
                  port=run.other_port())

    def check(self, run):
        steps = ["[tutorial] coop step %d/6" % i for i in (1, 2, 3)]
        want = {"tutorial_a": ["[tutorial] ask coop"] + steps + ["[tutorial] coop skipped", steps[0],
                                                                "[tutorial] coop skipped"],
                "tutorial_b": ["[tutorial] ask coop", "[tutorial] coop never ask again"],
                "tutorial_c": [],
                "tutorial_d": ["[tutorial] ask escort"] + ["[tutorial] escort step %d/4" % i for i in range(1, 5)] +
                              ["[tutorial] escort done"]}
        problems = []
        for name, lines in want.items():
            got = [l.strip() for l in run[name].log.splitlines() if l.startswith("[tutorial]")]
            if got != lines:
                problems.append("%s: tutorial log %s, expected %s" % (name, got, lines))
        cfg = open(run["tutorial_b"].user_file("options.cfg"), errors="replace").read()
        if not re.search(r"ModeTutorialsOff = 2\b", cfg):
            problems.append("tutorial_b: options.cfg lacks ModeTutorialsOff = 2")
        return problems


@scenario("mission")
class Mission(Scenario):
    """As battle, in a co-op room on the co-op map (coop01): the map's enemy
    force loads on both machines (scaled for two players), the host's units
    charge it, and both machines must agree on the fight. The host completes a
    primary objective every 20 seconds, and the resupply objective with the
    first: the phases must follow in order, the first reinforcements must set
    out, both machines must see the resupply crate land in the northwest base
    and the players win after the extraction, with the co-op result
    (objectives 5/5, optional 1/2, rating A)."""
    host_env = {"MC2_NET_TEST_CHARGE": "1", "MC2_GAME_MODE": "coop", "MC2_NET_TEST_MAP": "coop01",
                "MC2_COOP_TEST_OBJECTIVES": "20"}

    def check(self, run):
        return check_loaded(run) + check_same_fight(run, losses=False) + self.check_objectives(run)

    def check_objectives(self, run):
        problems = []
        for what in ("host", "client"):
            log = run[what].log
            got = re.findall(r"\[coop\] enemy force: (\d+) mechs, (\d+) vehicles for (\d+) players", log)
            if not got:
                problems.append("%s loaded no enemy force" % what)
            elif got[-1][2] != "2":
                problems.append("%s loaded the enemy force for %s players" % (what, got[-1][2]))
        h_units = run["host"].state().units
        c_units = run["client"].state().units
        common = sorted(set(h_units) & set(c_units))
        if not common:
            return problems + ["no common seconds in the state files"]
        alive = lambda units: [i for i, u in units.items() if u[4] == ENEMY_TEAM and not (u[2] or u[3])]
        first, last = alive(h_units[common[0]]), alive(h_units[common[-1]])
        # every unit of the enemy force is there at the start: the players'
        # mechs must not take the slots of the enemy mechs loaded before them
        h_log = run["host"].log
        force = re.findall(r"\[coop\] enemy force: (\d+) mechs, (\d+) vehicles", h_log)
        if force and len(first) != int(force[-1][0]) + int(force[-1][1]):
            problems.append("%d enemy units at the start, the force has %s mechs and %s vehicles" %
                            (len(first), force[-1][0], force[-1][1]))
        # destroyed enemies leave the roster; both machines must agree on who is left
        if len(last) >= len(first):
            problems.append("no enemy unit was destroyed (%d at the start, %d at the end)" % (len(first), len(last)))
        lagging = 0
        for sec in common:
            diff = set(alive(h_units[sec])) ^ set(alive(c_units[sec]))
            lagging = lagging + 1 if diff else 0
            if lagging > 2:
                problems.append("live enemy units differ for 3 seconds at %d: %s" % (sec, sorted(diff)))
                break
        print("  enemy units: %d at the start, %d at the end" % (len(first), len(last)))
        # the phases: the host completes one primary objective every 20 seconds
        # (MC2_COOP_TEST_OBJECTIVES); the hidden phase 3 trigger (3) follows by
        # itself, then the command center (4) and the extraction (5) win
        host_log = run["host"].log
        client_log = run["client"].log
        done = [int(n) for n in re.findall(r"\[coop\] test: objective (\d+) done", host_log)]
        if done != [0, 1, 2, 4, 5]:
            problems.append("objectives completed in the order %s (expected [0, 1, 2, 4, 5])" % done)
        for what, text in (("host", host_log), ("client", client_log)):
            if "[net] mission over, winning team 0" not in text:
                problems.append("%s did not see the players win" % what)
            # the results screen's co-op lines (MCMSG_COOP_RESULT on the client)
            if "[coop] result: success, objectives 5/5, optional 1/2, rating A" not in text:
                problems.append("%s lacks the co-op result (success, 5/5, 1/2, A)" % what)
            # the resupply objective (done with the first step) drops its crate
            # in the northwest base (ResupplyDropX/Y), shown on both machines
            if not re.search(r"\[resupply\] crate \d+ \(airdrop\) at \(-4459, 3221\)", text):
                problems.append("%s did not see the resupply objective's crate" % what)
            # the new-mode results screen: a card for each of the two players
            if "[results] shown: success, 2 players" not in text:
                problems.append("%s did not show the results screen with two players" % what)
        # both machines show the same cards: numbers and awards; each award once
        # (Wingman excepted), and the host's kills win it the kills award
        card = r"\[results\] player (\d+) kills (\d+) mech kills (\d+) losses (\d+) dealt (\d+) taken (\d+) award (\w+)"
        h_cards, c_cards = re.findall(card, host_log), re.findall(card, client_log)
        if sorted(c[0] for c in h_cards) != ["0", "1"]:
            problems.append("host results cards are for players %s" % [c[0] for c in h_cards])
        elif h_cards != c_cards:
            problems.append("results cards differ: host %s, client %s" % (h_cards, c_cards))
        else:
            awards = [c[6] for c in h_cards if c[6] != "wingman"]
            if len(awards) != len(set(awards)):
                problems.append("an award went to two players: %s" % h_cards)
            kills = {c[0]: int(c[1]) for c in h_cards}
            if kills["0"] > kills["1"] and dict((c[0], c[6]) for c in h_cards)["0"] != "kills":
                problems.append("player 0 has the most kills but not the kills award: %s" % h_cards)
        # the first reinforcements leave their staging point (6300, -1100) once
        # objective 0 is done
        start = h_units[common[0]]
        staged = [i for i, u in start.items() if u[4] == ENEMY_TEAM and math.hypot(u[0] - 6300, u[1] + 1100) < 300]
        moved = [i for i in staged for sec in common[-5:]
                 if i in h_units[sec] and math.hypot(h_units[sec][i][0] - 6300, h_units[sec][i][1] + 1100) > 500]
        if not staged:
            problems.append("no reinforcements at the first staging point")
        elif not moved:
            problems.append("the first reinforcements never left their staging point")
        return problems


@scenario("genmap")
class GenMap(Alone):
    """Alone on the generated map gen_poc (M4 G0, scripts/genmap_poc.py): it
    loads, its movement data is built from the heights, and the enemy mech
    goes round the ridge to its target."""
    needs_generated_maps = True
    PLAY = 4400   # frames; the enemy mech arrives about 110 s, some 3300 frames, into the mission

    def host(self):
        script = (host_room_script() + prepare_mech(1700) + button(3200, START_GAME_ID) +
                  play_mission(3300, self.PLAY))
        return Play(script, 12000, captures="6000,%d" % (3300 + self.PLAY - 10),
                    env={"MC2_GAME_MODE": "coop", "MC2_NET_TEST_MAP": "gen_poc", "MC2_TRACK_UNITS": "5"})

    def check(self, run):
        import genmap_poc as g
        problems = []
        log = run["host"].log
        built = re.search(r"\[gen\] move data built: (\d+)x\d+ cells, (\d+) blocked, (\d+) areas", log)
        if not built:
            problems.append("host log lacks the movement data of the generated map")
        else:
            print("  move data: %s cells a side, %s blocked, %s areas" % built.groups())
        if "[coop] enemy force: 1 mechs" not in log:
            problems.append("the enemy mech did not load")
        track = [tuple(float(v) for v in m.groups()) for m in
                 re.finditer(r"\[track\] (\d+) \d+ %d (-?\d+) (-?\d+)" % g.ENEMY, log)]
        if len(track) < 10:
            problems.append("only %d positions of the enemy mech" % len(track))
            return problems
        x0, y0 = track[0][1:]
        xe, ye = track[-1][1:]
        if math.hypot(x0 - g.START[0], y0 - g.START[1]) > 200:
            problems.append("the enemy mech started at %.0f, %.0f" % (x0, y0))
        on_ridge = [(t, x, y) for t, x, y in track if abs(x) < g.RIDGE_WIDTH * 0.8 and y < g.RIDGE_END]
        if on_ridge:
            problems.append("the enemy mech crossed the ridge at %.0f, %.0f (second %.0f)" %
                            (on_ridge[0][1], on_ridge[0][2], on_ridge[0][0]))
        north = max(y for _, _, y in track)
        if north < g.RIDGE_END:
            problems.append("the enemy mech never went north of the ridge (furthest y %.0f)" % north)
        arrived = [t for t, x, y in track if math.hypot(x - g.TARGET[0], y - g.TARGET[1]) < 400]
        if not arrived:
            problems.append("the enemy mech did not reach its target (ended at %.0f, %.0f)" % (xe, ye))
        else:
            walked = sum(math.hypot(b[1] - a[1], b[2] - a[2]) for a, b in zip(track, track[1:]))
            print("  the enemy mech reached its target after %.0f s, walking %.0f (straight %.0f), "
                  "furthest north %.0f" % (arrived[0] - track[0][0], walked,
                                           math.hypot(g.TARGET[0] - g.START[0], g.TARGET[1] - g.START[1]), north))
        return problems


def message_names():
    """MCMSG_* names by number, from the enum in code/multplyr.h."""
    text = open(os.path.join(REPO, "code", "multplyr.h"), errors="replace").read()
    body = text[text.index("MCMSG_GENERIC"):]
    body = body[:body.index("}")]
    names = re.findall(r"\b(MCMSG_[A-Z0-9_]+)\b", body)
    return {i: n[len("MCMSG_"):] for i, n in enumerate(names)}


def traffic(log):
    """[traffic] lines: (time, span, peers, live movers, wire B/s, payload
    B/s, {type: (B/s, messages/s)})."""
    rows = []
    for line in log.splitlines():
        if line.startswith("[traffic] "):
            f = line.split()[1:]
            types = {int(a): (float(b), float(c)) for a, b, c in (t.split(":") for t in f[6:])}
            rows.append((float(f[0]), float(f[1]), int(f[2]), int(f[3]), float(f[4]), float(f[5]), types))
    return rows


@scenario("stress")
class Stress(Scenario):
    """The generated map gen_stress (scripts/genmap_poc.py --stress 120) with
    a team's limit of enemy mechs; the roster starts at index 130 on both
    machines, so the units use net indices above 127 (8 bits in the chunks)."""
    needs_generated_maps = True
    ENEMIES, ROSTER_START = 120, 130
    client_env = {"MC2_NET_TEST_ROSTER_START": str(ROSTER_START), "MC2_NET_TRAFFIC": "10", "MC2_PROFILE_SIM": "10"}
    host_env = dict(client_env, MC2_NET_TEST_CHARGE="1", MC2_GAME_MODE="coop", MC2_NET_TEST_MAP="gen_stress")

    def host(self):
        return Play(prepared_host() + leave_after_client(), 16000, env=self.host_env, captures="1350")

    def client(self):
        return Play(join_and_prepare() + play_mission(3500, 9500), 15400, env=self.client_env)

    def check(self, run):
        return check_loaded(run) + check_same_fight(run, losses=False) + self.check_enemies(run)

    def check_enemies(self, run):
        problems = []
        logs = {}
        for what in ("host", "client"):
            logs[what] = run[what].log
            got = re.findall(r"\[coop\] enemy force: (\d+) mechs", logs[what])
            if not got or int(got[-1]) != self.ENEMIES:
                problems.append("%s loaded %s enemy mechs, not %d" % (what, got[-1] if got else "no", self.ENEMIES))
        h_units = run["host"].state().units
        c_units = run["client"].state().units
        common = sorted(set(h_units) & set(c_units))
        if not common:
            return problems + ["no common seconds in the state files"]
        indices = sorted(h_units[common[0]])
        if not indices or indices[0] < 128 or len(indices) < self.ENEMIES + 2:
            problems.append("roster indices %s..%s for %d units (expected %d.. for %d)" %
                            (indices[0] if indices else "-", indices[-1] if indices else "-", len(indices),
                             self.ROSTER_START, self.ENEMIES + 2))
        if set(c_units[common[0]]) != set(indices):
            problems.append("the client's roster differs from the host's")
        # every enemy moved: their orders and positions reach the client
        moved = [i for i in indices if h_units[common[0]][i][4] == ENEMY_TEAM and i in c_units[common[-1]]
                 and math.hypot(c_units[common[-1]][i][0] - c_units[common[0]][i][0],
                                c_units[common[-1]][i][1] - c_units[common[0]][i][1]) > 200]
        enemies = [i for i in indices if h_units[common[0]][i][4] == ENEMY_TEAM]
        if len(moved) < len(enemies) * 0.9:
            problems.append("only %d of %d enemy mechs moved on the client" % (len(moved), len(enemies)))
        names = message_names()
        for what in ("host", "client"):
            rows = traffic(logs[what])
            if not rows:
                problems.append("%s logged no traffic" % what)
                continue
            wire = [r[4] for r in rows]
            print("  %s sends %.1f KB/s on average, %.1f KB/s at most (%d peers, %d live units at the start)" %
                  (what, sum(wire) / len(wire) / 1024, max(wire) / 1024, rows[0][2], rows[0][3]))
            total = defaultdict(float)
            for r in rows:
                for t, (b, _) in r[6].items():
                    total[t] += b / len(rows)
            top = sorted(total.items(), key=lambda kv: -kv[1])[:5]
            print("    payload by message: " + ", ".join("%s %.1f KB/s" % (names.get(t, t), b / 1024) for t, b in top))
        # the simulation's cost per frame (MC2_PROFILE_SIM): mean and worst ms
        for what in ("host", "client"):
            rows = [l.split()[1:] for l in logs[what].splitlines() if l.startswith("[sim] ")]
            if not rows:
                continue
            parts = {}
            for r in rows:
                for k in range(5, len(r) - 1, 2):
                    mean, worst = (float(v) for v in r[k + 1].split("/"))
                    p = parts.setdefault(r[k], [0.0, 0.0])
                    p[0] += mean / len(rows)
                    p[1] = max(p[1], worst)
            print("  %s simulation per frame (mean/worst ms): " % what +
                  ", ".join("%s %.2f/%.1f" % (k, v[0], v[1]) for k, v in parts.items()))
        return problems


@scenario("gamemods")
class GameMods(Scenario):
    """The host turns on the Mod Starter Kit (mods.cfg), whose weapon table is
    game part (F9); the client has no mods. The client joins and is told the
    host's game mods differ, the host is told the client's do, both prepare,
    and the host's two Start clicks must do nothing (a message says why): no
    mission may start."""

    def host(self):
        # both Start clicks fall after both players prepared (Start stays
        # disabled: clicks by position); the host leaves once both were refused
        script = (host_room_script() + prepare_mech(1700) + wait(2950, "[net] commander 1 ready") +
                  click(3050, *START_GAME) + click(3150, *START_GAME) +
                  wait(3200, "mp: start blocked: game mods differ") +
                  wait(3201, "mp: start blocked: game mods differ") + ["3300 quit"])
        return Play(script, 6500, env={"MC2_NET_LOG": "2"}, captures="3250",
                    user_text={"mods.cfg": "[mods]\nstarter_kit = on\n"})

    def client(self):
        return Play(join_and_prepare() + wait(3400, "mp: host lost dialog") + ["3500 quit"], 6000,
                    captures="2100,3450")

    def check(self, run):
        problems = ["%s started a mission with other game mods" % what for what in ("host", "client")
                    if "[net] mission setup" in run[what].log]
        problems += run["host"].lacks("Game part (must match in LAN games): starter_kit",
                                      "mp: commander 1 has other game mods", "mp: start blocked: game mods differ")
        return problems + run["client"].lacks("[net] joined as commander 1",
                                              "mp: the host's game mods differ (host: starter_kit")


def track_rows(log_text, commander):
    """{unit: [(second, x, y, order, cap)]} of one commander's units from the
    [track] lines (MC2_TRACK_UNITS)."""
    rows = {}
    for line in log_text.splitlines():
        f = line.split()
        if len(f) >= 14 and f[0] == "[track]" and f[12] == "cmd" and f[13] == str(commander):
            rows.setdefault(f[2], []).append((float(f[1]), float(f[4]), float(f[5]), f[7], float(f[11])))
    return rows


@scenario("groupspeed")
class GroupSpeed(Scenario):
    """In a co-op room the client buys two mechs that run at different speeds
    (an Atlas and a faster Bushwacker), selects both and orders a run (F11).
    The host must cap the Bushwacker at the Atlas's speed, send the cap to the
    client, and both mechs must move at the same speed on both machines
    ([track] lines, MC2_TRACK_UNITS)."""

    def host(self):
        return Play(prepared_host() + leave_after_client(), 9200, captures="1350",
                    env={"MC2_GAME_MODE": "coop", "MC2_TRACK_UNITS": "1"})

    def client(self):
        # once the mission runs: select both mechs, run
        script = (join_room_script() + prepare_two_mechs(2200) +
                  play_mission(4100, 3200, ((1900, "key E"), (1920, "button %d" % RUN_BUTTON_ID),
                                            (1950, "move %d %d" % CLIENT_MOVE_TO), (1960, "click left"))))
        return Play(script, 8600, env={"MC2_TRACK_UNITS": "1"})

    def check(self, run):
        problems = []
        caps = {}
        for what in ("host", "client"):
            text = run[what].log
            rows = track_rows(text, 1)
            if len(rows) != 2:
                problems.append("%s: the client has %d mechs, not 2" % (what, len(rows)))
                continue
            capped = [u for u in rows if any(r[4] > 0 for r in rows[u])]
            if len(capped) != 1:
                problems.append("%s: %d of the client's mechs were capped, not 1" % (what, len(capped)))
                continue
            lead = [u for u in rows if u not in capped][0]
            window = [r[0] for r in rows[capped[0]] if r[4] > 0]
            t0, t1 = min(window), max(window)

            # path length over the capped seconds: a client's units catch up
            # with the host in steps, so single seconds can be fast or slow
            def speed(r):
                pts = [x for x in r if t0 <= x[0] <= t1]
                if len(pts) < 3 or pts[-1][0] <= pts[0][0]:
                    return 0
                path = sum(math.hypot(b[1] - a[1], b[2] - a[2]) for a, b in zip(pts, pts[1:]))
                return path / (pts[-1][0] - pts[0][0])
            v_capped = speed(rows[capped[0]])
            v_lead = speed(rows[lead])
            if not v_capped or not v_lead or abs(v_capped - v_lead) > 0.2 * v_lead:
                problems.append("%s: capped mech %.0f, slowest mech %.0f a second" % (what, v_capped, v_lead))
            caps[what] = sorted({r[4] for r in rows[capped[0]] if r[4] > 0})
            print("  %s: capped %.0f, slowest %.0f a second, cap %s" % (what, v_capped, v_lead, caps[what]))
        if len(caps) == 2 and caps["host"] != caps["client"]:
            problems.append("caps differ: host %s, client %s" % (caps["host"], caps["client"]))
        return problems


@scenario("reconnect")
class Reconnect(Scenario):
    """F14: the client is killed in the mission and started again; it goes
    back to the game from the main menu's question and must see the host's
    world."""
    PLAY = 1500   # frames the restarted client plays once it is back

    def host(self):
        # the co-op map with its enemy force, the host's units charging:
        # damage to sync. The host plays on a while after the client is back.
        script = (prepared_host() + wait(START_AT + 100, "[net] commander 1 is back in command") +
                  ["%d quit" % (START_AT + 100 + self.PLAY + 400)])
        return Play(script, 40000, env={"MC2_GAME_MODE": "coop", "MC2_NET_TEST_MAP": "coop01",
                                        "MC2_NET_TEST_CHARGE": "1"})

    def client(self):
        return Play(join_and_prepare() + wait(3400, MISSION_STARTED), 30000)

    def play(self, run):
        super().play(run)
        host, client = run["host"], run["client"]
        # a crash, 20 seconds into the mission
        run.wait_until(client, lambda: any(20 <= s < 30 for s in client.state().units))
        client.stop()
        # start again (with its user folder: the rejoin ticket) only once the
        # host has timed the old connection out, as after a real network drop:
        # the new connection then reuses the old one's number on the host
        run.wait_until(host, lambda: "[net] peer 0 disconnected" in host.log)
        script = (wait(500, "mp: rejoin dialog") + button(600, DIALOG_YES_ID) +
                  wait(700, "[net] rejoin: back in command") + ["%d quit" % (700 + self.PLAY)])
        run.start("client2", script, 30000, user_from="client", captures="620")

    def check(self, run):
        problems = run["host"].lacks("[net] commander 1 is coming back", "[net] commander 1 loaded the mission again",
                                     "[net] commander 1 is back in command")
        problems += run["client2"].lacks("mp: rejoin dialog (game start)", "mp: rejoin accepted (mission)",
                                         "[net] rejoin: host time", "[net] rejoin: back in command")
        if problems:
            return problems
        m = re.search(r"\[net\] rejoin: back in command at ([0-9.]+)", run["client2"].log)
        synced = int(float(m.group(1))) + 3
        host_state, client_state = run["host"].state(), run["client2"].state()
        h_units, c_units = host_state.units, client_state.units
        h_armor, c_armor = host_state.armor, client_state.armor
        common = [s for s in sorted(set(h_units) & set(c_units)) if s >= synced]
        if len(common) < 15:
            return problems + ["only %d seconds compared after the sync (from %d)" % (len(common), synced)]
        # the same units in the same net roster slots
        for s in common[:3]:
            if set(h_units[s]) != set(c_units[s]):
                problems.append("units differ at %d: host only %s, client only %s" %
                                (s, sorted(set(h_units[s]) - set(c_units[s])), sorted(set(c_units[s]) - set(h_units[s]))))
                break
        problems += lasting_difference(h_units, c_units, common)
        distance, apart = furthest_apart(h_units, c_units, common)
        problems += apart
        # armor as on the host around that second: hits arrive between samples, and
        # the client's second is the host clock of the last update, so its line can
        # fall between two of the host's
        damaged = 0
        bad = []
        for s in common:
            for u, v in c_armor.get(s, {}).items():
                values = [h_armor[t][u] for t in range(s - 3, s + 2) if t in h_armor and u in h_armor[t]]
                if values and not (min(values) - 2 <= v <= max(values) + 2):
                    bad.append((s, u, v, values))
        first = min(h_armor) if h_armor else None
        if first is not None and common[0] in h_armor:
            damaged = sum(1 for u, v in h_armor[common[0]].items() if u in h_armor[first] and v < h_armor[first][u])
        if bad:
            problems.append("armor differs for %d unit-seconds, first %s" % (len(bad), bad[0]))
        print("  reconnect: %d seconds compared from %d, %d units damaged before the sync, max distance %.0f" %
              (len(common), synced, damaged, distance))
        return problems


@scenario("kick")
class Kick(Scenario):
    """The host opens the pause menu, presses Kick Player (the Quick Save
    button in multiplayer) and confirms (F15). The client must leave the
    mission with the kicked dialog and no reconnect offer or ticket; the host
    plays on."""

    def host(self):
        # 300 frames after both loaded the mission; then the client's units
        # are under the AI
        f = START_AT + 100
        script = (prepared_host() + wait(f, "[net] mission setup 4 from commander 1") +
                  ["%d key Escape" % (f + 300)] + click(f + 400, *PAUSE_KICK) +
                  wait(f + 450, "mp: kick prompt for commander 1") + click(f + 500, *DIALOG_YES) +
                  wait(f + 850, "[net] booted commander 1") + ["%d quit" % (f + 1700)])
        return Play(script, 15000, env=self.host_env, captures="%d" % (f + 460))

    def client(self):
        return Play(join_and_prepare() + wait(3400, MISSION_STARTED) +
                    wait(3401, "mp: kicked dialog") + ["3500 quit"], 14000, captures="3450")

    def check(self, run):
        host, client = run["host"], run["client"]
        problems = host.lacks("mp: kick prompt for commander 1", "[net] booted commander 1 from the mission")
        problems += client.lacks(MISSION_STARTED, "mp: kicked dialog")
        if "rejoin dialog" in client.log or "reconnect offered" in client.log:
            problems.append("the kicked client was offered to reconnect")
        if os.path.exists(client.user_file("rejoin.cfg")):
            problems.append("the kicked client kept its rejoin ticket")
        # the host plays on after the kick, the client's units still in its roster
        units = host.state().units
        if units and max(units) - min(units) < 15:
            problems.append("the host's mission ran only %d seconds" % (max(units) - min(units)))
        if units and len(units[max(units)]) < len(units[min(units)]):
            problems.append("units left the host's roster after the kick")
        return problems


INTERNET_ID, JOIN_ADDRESS_ID = 1000013, 1000300   # Direct TCP/IP: its panel, Join Game
# Room: the chat line's recipient box (code/chatwindow.cpp audienceRect), and
# in its open list the row above it: the last player
CHAT_TO = (520, 591)
CHAT_TO_PLAYER = (520, 574)
CHAT_TO_ALL = (520, 557)
LOCK_ROOM_ID, BOOT_ID = 210, 211   # room: lock, remove the selected player
SECOND_PLAYER = (150, 144)    # room: the second row of the player list
ONE_BUTTON_OK = (400, 394)    # a message box with only OK
ROOM_PREFS_ID = 120           # room: Player prefs


def say(frame, text):
    """Enter into the chat line, the text, Enter to send it."""
    return (["%d key Return" % frame] + ["%d key %s" % (frame + 10 + 5 * i, c) for i, c in enumerate(text)] +
            ["%d key Return" % (frame + 20 + 5 * len(text))])


def whisper(frame, text):
    """Pick the other player in the recipient list, then type and send."""
    return (click(frame, *CHAT_TO) + click(frame + 40, *CHAT_TO_PLAYER) +
            ["%d key %s" % (frame + 70 + 5 * i, c) for i, c in enumerate(text)] +
            ["%d key Return" % (frame + 80 + 5 * len(text))])


@scenario("chat")
class Chat(Scenario):
    """The client joins by address; in the room it takes another base color,
    says something to all and whispers to the host; the host whispers back,
    says something to all and leaves the room. The messages must arrive in
    order on both sides, the client's new color too, and the host's leaving
    must be told to the client. The client's list of addresses is full: the
    new one goes to its front and the oldest one is dropped."""

    def play(self, run):
        self.start_host(run)
        client = self.client()
        client.options["user_text"] = {"options.cfg": ten_addresses(run.game_dir)}
        self.start(run, "client", client)

    def host(self):
        # answer the whisper, say something to all, leave by the System menu
        script = (host_room_script() + wait(1500, "[chat] commander 1 (not to all)") + whisper(1600, "AYE") +
                  click(1800, *CHAT_TO) + click(1840, *CHAT_TO_ALL) + ["1860 key B", "1865 key Y", "1880 key Return"] +
                  button(2000, SYSTEM_ID) + button(2100, MENU_MAIN_ID) + button(2250, LEAVE_YES_ID) + ["2500 quit"])
        return Play(script, 12000, env={"MC2_NET_LOG": "2"}, captures="1590,1650,1850,1990")

    def client(self):
        # a new base color (blue), a message to all, a whisper to the host
        script = (join_by_address() + button(1700, ROOM_PREFS_ID) + click(1800, 418, 315) +
                  click(1900, 730, 566) + say(2100, "HELLO") + whisper(2200, "PSST") +
                  wait(2400, "mp: host lost dialog") + ["2500 quit"])
        return Play(script, 12000, captures="1890,2080,2230,2390,2450")

    def check(self, run):
        problems = []
        want = [(1, False), (1, True), (0, True), (0, False)]
        for name in ("host", "client"):
            got = [(int(c), bool(p)) for c, p in
                   re.findall(r"\[chat\] commander (\d+)( \(not to all\))?,", run[name].log)]
            if got != want:
                problems.append("%s: messages %s, expected %s (commander, whispered)" % (name, got, want))
        colors = re.findall(r"\[net\] commander 1 asks for color (\d+), gets (\d+)", run["host"].log)
        shown = re.findall(r"\[prefs\] 'mech in colors (\d+),", run["client"].log)
        if not colors or colors[-1][0] != colors[-1][1] or shown[-1:] != [colors[-1][1]]:
            problems.append("the client's color: asked for and given %s, 'Mech in Player prefs shown in %s" %
                            (colors, shown))
        if "mp: host lost dialog" not in run["client"].log:
            problems.append("client: no dialog when the host left")
        options = open(run["client"].user_file("options.cfg"), errors="replace").read()
        known = re.findall(r'IPAddress\d = "(.*?)"', options)
        if known != ["127.0.0.1"] + ["10.0.0.%d" % i for i in range(9)]:
            problems.append("client: the address joined was not remembered: %s" % known)
        return problems


@scenario("support")
class Support(Scenario):
    """On coop01, both on one team, the client's minelayer lays mines on its
    way (every one is told to the client), and its recovery team takes over
    the host's fallen 'Mech, which then follows the client's order. In the
    mission it says something to all (Enter) and to its team (Shift+Enter)."""
    HOST_UNIT = 11                # the host's 'Mech (track number)

    def host(self):
        # its 'Mech falls (debug key Alt+0) for the client's recovery team
        points = [e for f in range(1150, 1350, 10) for e in button(f, RP_UP_ID)]
        f = START_AT + 100
        script = (prepared_host(room=points) + wait(f, "[mine] laid") +
                  ["%d point unit %d" % (f + 50, self.HOST_UNIT)] + key(f + 70, "0", ["Left Alt"]) +
                  leave_after_client(f + 100))
        return Play(script, 15000, captures="1350",
                    env={"MC2_GAME_MODE": "coop", "MC2_NET_TEST_MAP": "coop01", "MC2_TRACK_UNITS": "1",
                         "MC2_DEBUG_KEYS": "1"})

    def client(self):
        # a minelayer beside the lance lays mines (V) on its way across; the
        # host's 'Mech falls, a recovery team puts it under this player's
        # command, and it takes an order
        point = "point unit %d" % self.HOST_UNIT
        return Play(join_and_prepare() + play_mission(3500, 2600, (
            (110, "button %d" % SUPPORT_TAB_ID), (130, "button %d" % MINELAYER_ID),
            (150, "move 330 330"), (160, "click left"), (190, "move 300 200"),
            (1000, "move 330 330"), (1010, "click left"), (1040, "key V"),
            (1060, "move 640 330"), (1070, "click left"),
            (1500, "move 20 405"), (1510, "click left"), (1540, "move 58 580"), (1550, "click left"),
            (1590, "button %d" % SUPPORT_TAB_ID), (1610, "button %d" % RECOVERY_ID),
            (1630, point), (1645, "click left"), (1670, "move 300 200"),
            (2160, point), (2175, "click left"),
            (2200, "move 300 200"), (2215, "click left"), (2300, "key H"),
            # chat in the mission: Enter to all, Shift+Enter to the team
            (2320, "key Return"), (2330, "key H"), (2335, "key I"), (2340, "key Return"),
            (2360, "keydown Left Shift"), (2362, "key Return"), (2366, "keyup Left Shift"),
            (2375, "key Y"), (2380, "key O"), (2385, "key Return"))), 9500,
            env={"MC2_TRACK_UNITS": "1"}, captures="5200,5400,5600,5700,5800,6050")

    def check(self, run):
        # (nobody meets an enemy: no fight to compare)
        return check_loaded(run) + check_long_mission(run) + self.check_support_units(run)

    def check_support_units(self, run):
        logs = {name: run[name].log for name in ("host", "client")}
        laid = re.findall(r"\[mine\] laid at cell (\d+ \d+)", logs["host"])
        got = re.findall(r"\[mine\] from the host: cell (\d+ \d+), state 1", logs["client"])
        problems = []
        if len(laid) < 3 or got != laid:
            problems.append("mines laid on the host %s, told to the client %s" % (laid, got))
        for name in logs:
            if logs[name].count("[support] mech recovered") != 1:
                problems.append("%s: the recovery team recovered %d 'Mechs, expected 1" %
                                (name, logs[name].count("[support] mech recovered")))
            track = re.findall(r"\[track\] \d+ %d \d+ (-?\d+) (-?\d+) .* cmd (\d+)" % self.HOST_UNIT, logs[name])
            if not track or track[0][2] != "0" or track[-1][2] != "1":
                problems.append("%s: the host's 'Mech did not change to commander 1" % name)
            elif math.dist([int(v) for v in track[0][:2]], [int(v) for v in track[-1][:2]]) < 100:
                problems.append("%s: the recovered 'Mech did not take the client's order" % name)
            chat = [bool(c) for c in re.findall(r"\[chat\] commander 1( \(not to all\))?, 2 characters", logs[name])]
            if chat != [False, True]:
                problems.append("%s: chat in the mission %s, expected one to all, one to the team" % (name, chat))
            ranges = re.findall(r"\[track\] \d+ %d .* range (-?\d+)" % self.HOST_UNIT, logs[name])
            if not ranges or ranges[0] == ranges[-1]:
                problems.append("%s: Hold position (H) changed nothing (attack range %s)" % (name, ranges[-1:]))
        print("  support: %d mines laid, %d on the client" % (len(laid), len(got)))
        return problems


@scenario("boot")
class Boot(Scenario):
    """The host locks its room, so the client (joining by address) is refused;
    the host unlocks it, the client joins, and the host removes it from the
    room. The client must be told both times."""

    def host(self):
        script = (host_room_script() + button(1300, LOCK_ROOM_ID) +
                  wait(1400, "[net] refused join from peer") + button(1450, LOCK_ROOM_ID) +
                  wait(1500, "joined as commander 1") + click(1600, *SECOND_PLAYER) +
                  button(1650, BOOT_ID) + click(1750, *DIALOG_YES) +
                  wait(1800, "[net] peer 0 disconnected") + ["1900 quit"])
        return Play(script, 12000, env={"MC2_NET_LOG": "1"}, captures="1390")

    def client(self):
        # joins the locked room: refused; OK, and the same again
        script = (join_by_address() + wait(1100, "[net] join failed") + click(1200, *ONE_BUTTON_OK) +
                  button(1400, JOIN_ADDRESS_ID) + wait(1500, "mp: kicked dialog") + ["1600 quit"])
        return Play(script, 12000, env={"MC2_NET_LOG": "1"}, captures="1150")

    def check(self, run):
        problems = []
        for name, lines in (("host", ("[net] refused join from peer 0", "joined as commander 1")),
                            ("client", ("[net] join failed", "[net] joined as commander 1", "mp: kicked dialog"))):
            log = run[name].log
            for line in lines:
                times = log.count(line) - log.count("[input] waited for '%s'" % line)
                if times != 1:
                    problems.append("%s: '%s' %d times, expected once" % (name, line, times))
        return problems


def print_logs(run):
    """The CI job output is often all there is to go on."""
    for name, game in run.games.items():
        text = [l.rstrip() for l in game.log.splitlines()]
        lines = [l for l in text if re.search(
            r"\[(net|coop)\]|FATAL|ASSERT|STOP|Segmentation|\*\*\* crash|X connection|XIO|X Error", l)]
        print("  --- %s log (%d lines, last 60) ---" % (name, len(lines)))
        for l in lines[-60:]:
            print("    " + l)
        # how the game ended (an early exit says why only at the end)
        print("  --- %s log, last 12 lines ---" % name)
        for l in text[-12:]:
            print("    " + l)


def main():
    scenarios = "\n".join("  %-13s %s" % (n, re.sub(r"\n\s*", "\n" + " " * 16, c.__doc__))
                          for n, c in SCENARIOS.items())
    ap = argparse.ArgumentParser(description=__doc__, epilog="scenarios:\n" + scenarios,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("game_dir")
    ap.add_argument("--renderer", default="gl")
    ap.add_argument("--out", default=None, help="logs, state files and captures (default: temporary)")
    ap.add_argument("--timeout", type=int, default=900, help="seconds for the whole test")
    ap.add_argument("--scenario", choices=list(SCENARIOS), default="battle")
    ap.add_argument("--frame-pace", type=int, default=3,
                    help="milliseconds each frame lasts at least, so both games keep in step; "
                         "sanitizer builds need more (about 15)")
    ap.add_argument("--port", type=int, default=0,
                    help="UDP port of the room (default: a random one from 28000)")
    ap.add_argument("--draw-every-frame", action="store_true",
                    help="draw the frames that are not captured too (slower)")
    ap.add_argument("--language", help="the client (the host where there is none) plays in "
                    "this language pack: a mixed room, and translated text in a mission")
    ap.add_argument("--net-lag", type=int, default=0,
                    help="milliseconds every LAN message is held (MC2_NET_SIM_LAG_MS), as on a slow network")
    ap.add_argument("--net-loss", type=int, default=0,
                    help="percent of received LAN datagrams dropped (MC2_NET_SIM_LOSS)")
    args = ap.parse_args()
    if args.net_lag or args.net_loss:
        # every game this test starts inherits them
        os.environ["MC2_NET_SIM_LAG_MS"] = str(args.net_lag)
        os.environ["MC2_NET_SIM_LOSS"] = str(args.net_loss)
    if args.language and not os.path.exists(os.path.join(args.game_dir, "localization", args.language,
                                                         "strings.tsv")):
        sys.exit("no %s language pack in the game directory (scripts/build_language_pack.py)" % args.language)
    out = os.path.abspath(args.out) if args.out else tempfile.mkdtemp(prefix="mc2net-")
    os.makedirs(out, exist_ok=True)

    test = SCENARIOS[args.scenario]()
    # The games follow frame-numbered scripts: they must keep the same pace
    # even when other jobs load the machine (a frame needs about 1.5 ms)
    run = Run(os.path.abspath(args.game_dir), out, args.renderer, args.timeout, args.port,
              FIXED_ARGS if args.draw_every_frame else FAST_ARGS + ["-frame-pace", str(args.frame_pace)],
              args.language, test.language_games)
    try:
        test.play(run)
        run.finish()
    finally:
        run.close()
    print("net test (%s, %s): logs in %s" % (args.scenario, args.renderer, out))
    problems = run.exit_problems() + test.check(run)
    for p in problems:
        print("  FAIL: " + p)
    if problems:
        print_logs(run)
    print("PASS" if not problems else "FAILED")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
