#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Several games of the program on this machine, in one LAN room.

A Run starts the games (own display, user folder and room port), waits for
them, stops them and knows what each one left behind: Game.log (game.log),
Game.state() (MC2_NET_STATEFILE) and Game.user_file(). The input script
pieces walk from the main menu into a room, through preparation and the
start. scripts/run_net_test.py describes its scenarios with it; the bot
tests (run_coop_bot_test.py, run_versus_bot_test.py) start their games
with it.
"""

import os
import random
import re
import shutil
import subprocess
import sys
import time
from collections import defaultdict

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(REPO, "scripts"))
from log_checks import l10n_problems  # noqa: E402
from run_flow_tests import FORBIDDEN, MAIN_MENU_IDS, button, click, wait  # noqa: E402
from run_screenshot_tests import FAST_ARGS, start_xvfb  # noqa: E402

HOST_NAME_EDIT = (297, 219)   # host dialog
# GUI ids (input script 'button'): connection type and LAN panel
# (code/mpconnectiontype.cpp), the host dialog's accept (code/mphostgame.cpp)
LAN_ID, LAN_BROWSER_ID, HOST_GAME_ID, HOST_ACCEPT_ID = 1000012, 1000200, 1000201, 7
# GUI ids (input script 'button': it waits until the button is shown, then
# clicks its middle). Found with the log of a scripted click ("on button <id>")
NEXT_ID = 50                  # browser Join and logistics Next
START_GAME_ID = 50            # room: Start game
PREPARE_ID = 221              # room: Prepare
BACK_ID = 51                  # briefing: Back
AWAY_ID = 222                 # room: Away / I'm back
SYSTEM_ID = 57                # room: System menu
SYSTEM_CLOSE_ID = 94          # System menu: Close
MENU_MAIN_ID = 97             # System menu: Back to main menu
LEAVE_YES_ID = 7              # "Leave the room?" dialog: Yes
MAP_INFO_ID = 121             # room: Map Info
MAP_INFO_CLOSE_ID = 7         # Map Info dialog: Close
RP_UP_ID = 204                # room: resource points up arrow
RP_FOR_MECHS_ID = 220         # room: RP for 'Mechs check box (host)
UNLIMITED_AMMO_ID = 216       # room: Unlimited Ammo check box (host)
LOADOUT_VIEW_ID = 5000  # room, new modes: commander 0's first 'Mech in the team's drops (mproommode.cpp)
FOG_OF_WAR_ID = 223  # code/mpparameterscreen.cpp MP_FOG_OF_WAR (M4 G9: the original maps' option)
TUTORIAL_BUTTON_ID = 1000303  # room (new modes): Tutorial
TUTORIAL_YES_ID = 1000300     # new modes' tutorial question: Yes
TUTORIAL_NEVER_ID = 1000302   # ... Don't ask again
PURCHASE_TAB_ID = 54          # mech bay: purchase
BUY_ID = 52                   # purchase screen: buy
ADD_ID = 52                   # mech bay: add to deployment
ASSIGN_ID = 62                # pilot screen: assign
RUN_BUTTON_ID = 5             # mission: run
SUPPORT_TAB_ID = 14           # mission: control panel support tab
AIR_STRIKE_ID = 100           # support tab: air strike button
RECOVERY_ID = 106             # support tab: recovery team button
MINELAYER_ID = 105            # support tab: minelayer button

# Screen positions: list rows, terrain, and buttons whose id is shared
FIRST_ROOM = (200, 116)       # LAN browser list
START_GAME = (643, 488)       # room: Start game while disabled (must do nothing)
PAUSE_ABORT = (728, 207)      # in-mission pause menu, host in multiplayer: Abort (no quick save or load rows)
PAUSE_KICK = (728, 153)       # in-mission pause menu, host in multiplayer: Kick Player (F15)
DIALOG_YES = (474, 394)       # abort confirmation: Yes
DIALOG_YES_ID = 7             # ... and the same button by id
# the host has loaded the mission; the game starts once every player has
MISSION_STARTED = "[net] mission setup 4 from commander 0"
CONTACT_VISUAL = 5  # code/dcontact.h
ENEMY_TEAM = 7  # code/coop/coopmission.h


def host_room_script():
    s = button(600, MAIN_MENU_IDS["multiplayer"]) + button(800, LAN_ID) + button(900, HOST_GAME_ID)
    s += click(1000, *HOST_NAME_EDIT)
    s += ["1010 key R", "1014 key O", "1018 key O", "1022 key M"]
    return s + button(1050, HOST_ACCEPT_ID)


BROWSER_FILTER = (170, 438)   # LAN browser: room mode filter (F13)


def lan_browser(frame):
    """Main menu to the LAN browser, then hold until the host's room is listed."""
    return (button(frame, MAIN_MENU_IDS["multiplayer"]) + button(frame + 200, LAN_ID) +
            button(frame + 300, LAN_BROWSER_ID) + wait(frame + 340, "[browser] listing 1 of 1 rooms"))


def join_room_script(filter_clicks=0):
    """filter_clicks: select the room, click the room list's mode filter this
    often (Versus: the room disappears, and the selection with it; Co-op: it
    is back), then join."""
    s = lan_browser(600)
    if filter_clicks:
        s += click(1250, *FIRST_ROOM)
    for i in range(filter_clicks):
        s += click(1300 + 80 * i, *BROWSER_FILTER)
    return s + click(1400, *FIRST_ROOM) + button(1450, NEXT_ID)


def run_actions(frame, actions):
    """One action every 100 frames: a button id, or an (x, y) list row."""
    events = []
    for i, action in enumerate(actions):
        at = frame + 100 * i
        events += click(at, *action) if isinstance(action, tuple) else button(at, action)
    return events


def prepare_two_mechs(frame):
    """Buy an Atlas and a Bushwacker (top and fifth of the purchase list),
    deploy both and give each a pilot."""
    actions = (PREPARE_ID, NEXT_ID, PURCHASE_TAB_ID,         # briefing -> purchase
               (619, 104), BUY_ID, (619, 264), BUY_ID, NEXT_ID,
               (625, 104), ADD_ID, (625, 104), ADD_ID, NEXT_ID,  # deploy both
               (635, 105), ASSIGN_ID, (635, 105), ASSIGN_ID, NEXT_ID)  # two pilots
    return run_actions(frame, actions)


def prepare_mech(frame):
    actions = (PREPARE_ID, NEXT_ID,             # briefing -> mech bay
               PURCHASE_TAB_ID, (619, 104), BUY_ID, NEXT_ID,  # purchase a mech
               (625, 104), ADD_ID, NEXT_ID,             # add it to deployment
               (635, 105), ASSIGN_ID, NEXT_ID)          # assign a pilot, return
    return run_actions(frame, actions)


class State:
    """The state file (MC2_NET_STATEFILE): per second of the host's mission
    clock and unit, what this machine saw."""

    def __init__(self, path):
        self.units = defaultdict(dict)   # (x, y, destroyed, disabled, team)
        self.ammo = defaultdict(dict)
        self.armor = defaultdict(dict)   # armor and internal structure
        self.kills = {}                  # second: the kill and loss tallies
        self.seen = set()                # units that were visible to the player
        if not os.path.exists(path):
            return
        for line in open(path):
            f = line.split()
            if len(f) < 2 or f[1] == "dbg":
                continue
            second = int(f[0])
            if f[1] == "kills":
                self.kills[second] = f[2:]
                continue
            if len(f) < 6:
                continue
            unit = int(f[1])
            # f[6] team (ENEMY_TEAM: a co-op map's enemy force), f[7] the
            # local player's contact status
            self.units[second][unit] = (float(f[2]), float(f[3]), f[4] == "1", f[5] == "1",
                                        int(f[6]) if len(f) >= 7 else 0)
            if len(f) >= 8 and int(f[7]) == CONTACT_VISUAL:
                self.seen.add(unit)
            if len(f) >= 9:
                self.ammo[second][unit] = int(f[8])
            if len(f) >= 10:
                self.armor[second][unit] = int(f[9])


class Game:
    """One game of a run. status: its exit code, "timeout", or 0 when the
    test stopped it (stop) while it ran."""

    def __init__(self, name, proc, work):
        self.name, self.proc, self.work = name, proc, work
        self.status = None

    def path(self, *parts):
        return os.path.join(self.work, *parts)

    def user_file(self, name):
        return self.path("User Data", "MechCommander2", name)

    @property
    def log(self):
        return open(self.path("game.log"), errors="replace").read()

    def state(self):
        return State(self.path("state.txt"))

    def running(self):
        return self.proc.poll() is None

    def finish(self, deadline):
        """Wait until it exits by itself."""
        try:
            self.status = self.proc.wait(timeout=max(1, deadline - time.time()))
        except subprocess.TimeoutExpired:
            self.proc.kill()
            self.status = "timeout"

    def stop(self):
        """Kill it: the others see a crash, not a goodbye."""
        self.status = self.proc.poll() or 0
        self.proc.kill()
        self.proc.wait()

    def lacks(self, *lines):
        """A problem for each line its log does not have."""
        log = self.log
        return ["%s log lacks %r" % (self.name, line) for line in lines if line not in log]

    def exit_problems(self):
        """What is wrong with any game: its exit status, errors in the log."""
        log = self.log
        problems = ["%s exit status %s" % (self.name, self.status)] if self.status != 0 else []
        problems += ["%s log has %r" % (self.name, b) for b in FORBIDDEN if b in log]
        return problems + l10n_problems(log, self.name)


class Run:
    """The games of one test. language: this pack for the games whose name
    starts with one of language_games, their untranslated text marked."""

    def __init__(self, game_dir, out, renderer, timeout, port=0, args=FAST_ARGS, language=None,
                 language_games=()):
        self.game_dir, self.out, self.renderer = game_dir, out, renderer
        # each run uses its own UDP port, so several can go on at once
        self.port = port or random.randrange(28000, 29700, 2)
        self.ports = [self.port]
        self.args, self.language, self.language_games = args, language, language_games
        self.deadline = time.time() + timeout
        self.games = {}
        self.xvfb, self.display = start_xvfb("800x600")

    def __getitem__(self, name):
        return self.games[name]

    def other_port(self):
        """A room port no other game of this run uses, for a game that runs
        beside the others without meeting them."""
        while True:
            p = random.randrange(28000, 29700, 2)
            if p not in self.ports:
                self.ports.append(p)
                return p

    def start(self, name, script, frames, env=None, captures=None, tutorials=False, user_from=None,
              mods=(), user_text=None, port=None, extra_args=()):
        """Start a game. frames: it stops by itself then; captures: frames to
        save (the last but ten); tutorials: keep the new modes' tutorial
        question (off otherwise, it would cover the room); user_from: go on
        with the user data of an earlier game (a restart); mods: packages
        (tests/golden/mods) put in the player's mods folder; user_text:
        {relative path: text} written into the user folder (mods.cfg); port:
        see other_port; extra_args: more command line options (-bot-port)."""
        work = os.path.join(self.out, name)
        shutil.rmtree(work, ignore_errors=True)
        user_dir = os.path.join(work, "User Data", "MechCommander2")
        translated = self.language and name.startswith(tuple(self.language_games))
        if user_from:
            shutil.copytree(os.path.join(self.out, user_from, "User Data", "MechCommander2"), user_dir)
        else:
            os.makedirs(user_dir)
            with open(os.path.join(self.game_dir, "minprefs.cfg"), newline="") as f:
                prefs = f.read()
            if not tutorials:
                # every mode, M5 mission and M7 versus map
                prefs = prefs.replace("b Tutorials = TRUE\r\n",
                                      "b Tutorials = TRUE\r\nl ModeTutorialsOff = 1022\r\n")
            if translated:
                # pilots talk with their picture or video: the lookup by name runs
                prefs = re.sub(r"b PilotVideos = \w+", "b PilotVideos = true", prefs)
            for cfg in ("options.cfg", "orgprefs.cfg"):
                with open(os.path.join(user_dir, cfg), "w", newline="") as f:
                    f.write(prefs)
        for m in mods:
            os.makedirs(os.path.join(user_dir, "mods"), exist_ok=True)
            shutil.copy(os.path.join(REPO, "tests", "golden", "mods", m), os.path.join(user_dir, "mods"))
        for rel, text in (user_text or {}).items():
            with open(os.path.join(user_dir, rel), "w", newline="") as f:
                f.write(text)
        script_path = os.path.join(work, "input.txt")
        with open(script_path, "w") as f:
            f.write("\n".join(script) + "\n")
        env = dict(env or {})
        if "MC2_GAME_MODE" in env:
            # the M2 framework scenarios play on WetWork (no enemy force); a
            # mode's own map is chosen with MC2_NET_TEST_MAP
            env.setdefault("MC2_NET_TEST_MAP", "mc2_m01")
        env = dict(os.environ, DISPLAY=self.display, SDL_AUDIODRIVER="dummy", MC2_NO_DIALOGS="1",
                   MC2_NO_MOVIES="1", MC2_USER_DIR=user_dir,
                   MC2_NET_STATEFILE=os.path.join(work, "state.txt"),
                   MC2_NET_TEST_PORT=str(port or self.port), **env)
        if translated:
            env["MC2_LANGUAGE"] = self.language
            env["MC2_L10N_MARK"] = "1"  # untranslated text counts as translated
        cmd = ([os.path.join(self.game_dir, "mc2")] + self.args + list(extra_args) +
               ["-renderer", self.renderer, "-input-script", script_path, "-exit-after", str(frames),
                "-capture-frames", captures or "%d" % (frames - 10), "-capture-dir", work])
        log = open(os.path.join(work, "game.log"), "w")
        proc = subprocess.Popen(cmd, cwd=self.game_dir, env=env, stdout=log, stderr=subprocess.STDOUT)
        self.games[name] = Game(name, proc, work)
        return self.games[name]

    def wait_until(self, game, done):
        """Hold until done(), the game's end or the run's deadline."""
        while time.time() < self.deadline and game.running() and not done():
            time.sleep(0.5)

    def finish(self):
        """Wait for every game that still runs."""
        for game in self.games.values():
            if game.status is None:
                game.finish(self.deadline)

    def close(self):
        for game in self.games.values():
            if game.running():
                game.proc.kill()
        self.xvfb.kill()

    def exit_problems(self):
        return [p for game in self.games.values() for p in game.exit_problems()]
