#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""LAN multiplayer end to end: two game instances on this machine.

    run_net_test.py <game_dir> [--renderer gl|gpu] [--out DIR] [--timeout S]
                    [--scenario battle|logistics|version|away|rejoin|reconnect|kick|abort|hostlost|solo|effects|coop|ammo|classic_ammo|tutorial|mission|genmap|stress|gamemods|groupspeed|chat|support|boot]
                    [--language CODE]

Both instances run headless (Xvfb, fixed time step, scripted mouse and
keys), each with its own user data directory, and talk over 127.0.0.1:

  host    main menu -> Multiplayer -> Local network -> Host game "ROOM",
          prepares a mech and pilot, launches once the client is ready
  client  main menu -> Multiplayer -> Local network -> LAN browser, picks
          the room, joins and prepares a mech and pilot

Both load WetWork (mc2_m01) with their prepared mechs. The host gets
MC2_NET_TEST_CHARGE=1, so after 10 seconds its units attack the client's.
Both write MC2_NET_STATEFILE (unit positions and states every second of the
host's mission clock). Both instances must exit cleanly.

Checks: the client found and joined the room, both machines passed every
step of the loading handshake, there was a fight (units knocked out, kills
counted), both machines agree on destroyed and disabled units and on the
kill/loss tallies, live units are within a couple of map cells of each
other, and neither game logged a STOP, assertion or crash, nor a translated
file name (scripts/log_checks.py; any scenario). --language <code> plays the
client in that language pack (the host where there is no client).

--scenario logistics: each player buys a mech, assigns a pilot and returns
to the room. The client reopens preparation, backs out (still ready: its
drop has a piloted mech), then goes through preparation again. The host
must observe ready, unready, ready, unready and ready before launching.
Both games must load the two prepared mechs.

--scenario away: after preparing, the client opens and closes Map Info (players stay
visible behind it, capture 3500), steps away (Away), comes back
(I'm back), opens the System menu and closes it. The host tries to start
while the client is away. The host must see ready, away, ready, unready,
ready, and the game must only start after that. The host uses a mod (the
blue main menu package, a texture: client part only): the client must not
be told about other mods (F9).

--scenario gamemods: the host turns on the Mod Starter Kit (mods.cfg), whose
weapon table is game part (F9); the client has no mods. The client joins and
is told the host's game mods differ, the host is told the client's do, both
prepare, and the host's two Start clicks must do nothing (a message says
why): no mission may start.

--scenario rejoin: the client opens preparation, leaves the room from the
briefing's System menu, joins again and prepares (this used to reuse the
old preparation and lose the mission). Then as --scenario logistics: both
games must load the two prepared mechs.

--scenario abort: as battle, then the host opens the pause menu, ends the
mission for everyone (Abort -> Yes), and both players go from the stats
screen back to the room.
--scenario hostlost: as battle, then the host's game is killed during the
mission. The client must leave the mission by itself and offer to reconnect
on the main menu (F14; client/capture_*.png).
--scenario kick: as battle; the host opens the pause menu, presses Kick
Player (the Quick Save button in multiplayer) and confirms (F15). The client
must leave the mission with the kicked dialog and no reconnect offer or
ticket; the host plays on.
--scenario solo: the host opens a co-op room (MC2_GAME_MODE=coop, a new
mode with no menu entry yet) and starts alone, with no client at all. It
takes the room's tutorial (Yes, Enter through six cards) and sees its three
mission cards: one moves on by time, one by Tab (stats), one by K (supply). The
mission must keep running (one team is not "last team standing"); after
about 80 seconds the host ends it from the pause menu and returns to the
room from the stats screen. Meanwhile an original-game room (another game on
its own port) tries the same: Start must do nothing with one player.
--scenario effects: as solo, but MC2_COOP_TEST_BURN=1 sets the host's units
on fire (a damage-over-time status effect) 20 seconds in. They must burn
down and the mission must end by itself with nobody winning.
--scenario coop: as logistics, in a co-op room (MC2_GAME_MODE=coop). Both
players get the two-player budget (data/coop/budget.csv) and each machine
receives the other's drop (NetLoadout), again after the client prepares a
second time.
--scenario ammo: as battle, in a co-op room (MC2_GAME_MODE=coop): ammo is
limited, so the fight uses it up; MC2_COOP_TEST_SUPPLY=60 refills every unit
60 seconds in (the fight starts at about 50), and at 70 each player calls in a
supply drop at its first unit (MC2_COOP_TEST_CALL_SUPPLY: the host pays the
resource points and takes half the ammo at 65, the client's call goes through
MCMSG_RESUPPLY_CALL); the units next to the crates refill. Both machines must agree on each unit's ammo (once a second
the host sends it) and the refill must show on both.
--scenario mission: as battle, in a co-op room on the co-op map (coop01):
the map's enemy force loads on both machines (scaled for two players), the
host's units charge it, and both machines must agree on the fight. The host
completes a primary objective every 20 seconds (MC2_COOP_TEST_OBJECTIVES),
and the resupply objective with the first: the phases must follow in order,
the first reinforcements must set out, both machines must see the
resupply crate land in the northwest base and the players win after the
extraction, with the co-op result (objectives 5/5, optional 1/2, rating A).
--scenario classic_ammo: as battle in an original-game room, but the host
unticks Unlimited Ammo in the room. Ammo must run down on both machines,
whatever the players' own Options say (they default to unlimited ammo).
The host also ticks Fog of War: both machines must play with fog of war.
--scenario groupspeed: in a co-op room the client buys two mechs that run at
different speeds (an Atlas and a faster Bushwacker), selects both and orders
a run (F11). The host must cap the Bushwacker at the Atlas's speed, send the
cap to the client, and both mechs must move at the same speed on both
machines ([track] lines, MC2_TRACK_UNITS).
--scenario chat: the client joins by address; in the room it takes another base color, says
something to all and whispers to the host; the host whispers back, says
something to all and leaves the room.
--scenario support: on coop01, both on one team, the client's minelayer lays
mines on its way, and its recovery team takes over the host's fallen 'Mech. In the
mission it says something to all (Enter) and to its team (Shift+Enter).
--scenario boot: the host locks its room, so the client (joining by address)
is refused; the host unlocks it, the client joins, and the host removes it
from the room. The client must be told both times.
--scenario version: the host pretends to be release 9.9.9 with another
network protocol (MC2_NET_TEST_VERSION / MC2_NET_TEST_PROTOCOL). The client
must list the room as incompatible, show the version dialog when Join is
pressed and never connect. Captures: client/capture_001380.png (room list)
and client/capture_001560.png (dialog).
"""

import argparse
import glob
import math
import random
import re
import os
import shutil
import subprocess
import sys
import tempfile
import time
from collections import defaultdict

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(REPO, "scripts"))
from run_screenshot_tests import FAST_ARGS, FIXED_ARGS, start_xvfb  # noqa: E402
from run_flow_tests import FORBIDDEN, MAIN_MENU_IDS, button, click, key, wait  # noqa: E402
from log_checks import l10n_problems  # noqa: E402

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
HOST_UNIT = 11                # support: the host's 'Mech on coop01 (track number)
RECOVERY_ID = 106             # support tab: recovery team button
MINELAYER_ID = 105            # support tab: minelayer button

# Screen positions: list rows, terrain, and buttons whose id is shared
FIRST_ROOM = (200, 116)       # LAN browser list
CLIENT_MOVE_TO = (300, 200)   # mission: terrain up and left of the screen centre
CLIENT_STRIKE_AT = (400, 250)  # mission: where the client's air strike lands
START_GAME = (643, 488)       # room: Start game while disabled (must do nothing)
PAUSE_ABORT = (728, 207)      # in-mission pause menu, host in multiplayer: Abort (no quick save or load rows)
PAUSE_KICK = (728, 153)       # in-mission pause menu, host in multiplayer: Kick Player (F15)
DIALOG_YES = (474, 394)       # abort confirmation: Yes

# Set in main(): each run uses its own UDP port (MC2_NET_TEST_PORT), so
# several scenarios can run on one machine at once; only captured frames are
# drawn unless --draw-every-frame, and each frame takes at least 3 ms
RUN = {"port": 27015, "args": FAST_ARGS, "language": None, "language_games": ()}

# Every scenario; scripts/run_e2e.py runs them all
SCENARIOS = ("battle", "logistics", "version", "away", "rejoin", "abort", "hostlost", "solo",
             "effects", "coop", "ammo", "classic_ammo", "tutorial", "mission", "genmap", "stress",
             "gamemods", "groupspeed", "reconnect", "kick", "chat", "support", "boot")
# the maps scripts/genmap_poc.py writes (--stress 120)
NEEDS_GENERATED_MAPS = ("genmap", "stress")

HOST_FRAMES = 15000
# reconnect (F14): frames the restarted client plays once it is back in the
# mission; the main menu's question about the running game: Yes
RECONNECT_PLAY = 1500
DIALOG_YES_ID = 7
# the host has loaded the mission; the game starts once every player has
MISSION_STARTED = "[net] mission setup 4 from commander 0"
GROUPSPEED_FRAMES = 8600
CLIENT_FRAMES = 9500
# In the two-player scenarios the host starts once the client is ready (the
# logs say so), the client leaves a set time after its mission started (or
# once the scenario's last thing happened) and the host once the client has
# gone; the frame counts above are only limits
# frames of mission the client plays (they used to run from about frame 5500
# to the end of the run)
MISSION_PLAY_FRAMES = {"stress": 9500, "groupspeed": 3200, "support": 2600,
                       # these check the room, not the battle: a short mission
                       "away": 600, "logistics": 600, "coop": 600, "rejoin": 600}


def play_mission(frame, scenario, actions=()):
    """Client: hold at frame until its mission started, then the actions
    (frame offsets from then) and leave after the scenario's mission time."""
    return (wait(frame, MISSION_STARTED) + ["%d %s" % (frame + offset, action) for offset, action in actions] +
            ["%d quit" % (frame + MISSION_PLAY_FRAMES.get(scenario, 4000))])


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


def join_room_script():
    s = lan_browser(600)
    # the co-op scenario selects the room, switches the room list filter to
    # Versus (its room disappears, and the selection with it) and on to
    # Co-op (it is back) before joining
    if RUN.get("browser_filter_clicks"):
        s += click(1250, *FIRST_ROOM)
    for i in range(RUN.get("browser_filter_clicks", 0)):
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


def start(name, script, frames, game_dir, out, renderer, display, extra_env, captures=None,
          tutorials=False, user_from=None, mods=(), user_text=None, port=None, extra_args=()):
    """tutorials: keep the new modes' tutorial question (off for the other
    scenarios, it would cover the room); user_from: start with the user data
    of an earlier run (a restart); mods: packages (tests/golden/mods) put in
    the player's mods folder; user_text: {relative path: text} written into
    the user folder (mods.cfg); port: another room port, for a game that runs
    beside this run's other games without meeting them; extra_args: more
    command line options (-bot-port)."""
    work = os.path.join(out, name)
    shutil.rmtree(work, ignore_errors=True)
    user_dir = os.path.join(work, "User Data", "MechCommander2")
    if user_from:
        shutil.copytree(os.path.join(out, user_from, "User Data", "MechCommander2"), user_dir)
    else:
        os.makedirs(user_dir)
        with open(os.path.join(game_dir, "minprefs.cfg"), newline="") as f:
            prefs = f.read()
        if not tutorials:
            prefs = prefs.replace("b Tutorials = TRUE\r\n", "b Tutorials = TRUE\r\nl ModeTutorialsOff = 1022\r\n")  # every mode, M5 mission and M7 versus map
        if RUN["language"] and name.startswith(RUN["language_games"]):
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
    extra_env = dict(extra_env)
    if "MC2_GAME_MODE" in extra_env:
        # the M2 framework scenarios play on WetWork (no enemy force); a
        # mode's own map is chosen with MC2_NET_TEST_MAP
        extra_env.setdefault("MC2_NET_TEST_MAP", "mc2_m01")
    env = dict(os.environ, DISPLAY=display, SDL_AUDIODRIVER="dummy", MC2_NO_DIALOGS="1",
               MC2_NO_MOVIES="1", MC2_USER_DIR=user_dir,
               MC2_NET_STATEFILE=os.path.join(work, "state.txt"),
               MC2_NET_TEST_PORT=str(port or RUN["port"]), **extra_env)
    if RUN["language"] and name.startswith(RUN["language_games"]):
        env["MC2_LANGUAGE"] = RUN["language"]
        env["MC2_L10N_MARK"] = "1"  # untranslated text counts as translated
    cmd = ([os.path.join(game_dir, "mc2")] + RUN["args"] + list(extra_args) +
           ["-renderer", renderer, "-input-script", script_path, "-exit-after", str(frames),
            "-capture-frames", captures or "%d" % (frames - 10), "-capture-dir", work])
    log = open(os.path.join(work, "game.log"), "w")
    proc = subprocess.Popen(cmd, cwd=game_dir, env=env, stdout=log, stderr=subprocess.STDOUT)
    return proc, work


def check_browser_filter(client_dir):
    """Room list mode filter (F13): Versus hides the co-op room, Co-op shows it."""
    log = open(os.path.join(client_dir, "game.log"), errors="replace").read()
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


def check_room_mode(client_dir, mode):
    """The room list learns the room's game mode from the host's answer (F13):
    coop::GameMode, 0 for the original game, 1 for co-op."""
    log = open(os.path.join(client_dir, "game.log"), errors="replace").read()
    found = re.findall(r'\[net\] room "[^"]*" mode (\d+) type (\d+)', log)
    if not found:
        return ["client: the room list did not get the room's game mode"]
    if int(found[-1][0]) != mode:
        return ["client: the room list shows game mode %s, expected %d" % (found[-1][0], mode)]
    return []


def check_match_stats(client_dir):
    """Hold-Tab stats panel (F12) on the client: it opens and closes with Tab
    and lists both players with the numbers the host sent."""
    log = open(os.path.join(client_dir, "game.log"), errors="replace").read()
    if "[stats] panel shown" not in log or "[stats] panel hidden" not in log:
        return ["client: the stats panel did not open and close with Tab"]
    rows = re.findall(r"\[stats\] player (\d+) kills -?\d+ mech kills -?\d+ losses -?\d+ dealt (\d+) taken (\d+) ping (\d+)", log)
    if len(rows) < 2:
        return ["client: stats panel lists %d players" % len(rows)]
    # (the two can differ: hits on and from turrets have no player)
    print("  stats panel: " + ", ".join("player %s dealt %s taken %s ping %s" % r for r in rows))
    return []


CONTACT_VISUAL = 5  # code/dcontact.h


ENEMY_TEAM = 7  # code/coop/coopmission.h


def l10n_problems_in(out):
    """Translated file names in any game of the run (scripts/log_checks.py)."""
    problems = []
    for log in sorted(glob.glob(os.path.join(out, "*", "game.log"))):
        problems += l10n_problems(open(log, errors="replace").read(),
                                  os.path.basename(os.path.dirname(log)))
    return problems


def load_state(path):
    """Units per second, kills per second, and the units this machine saw."""
    units = defaultdict(dict)
    kills = {}
    seen = set()
    if not os.path.exists(path):
        return units, kills, seen
    for line in open(path):
        f = line.split()
        if len(f) < 2:
            continue
        if f[1] == "kills":
            kills[int(f[0])] = f[2:]
        elif f[1] != "dbg" and len(f) >= 6:
            # f[6] team (ENEMY_TEAM: a co-op map's enemy force), f[7] the
            # local player's contact status
            team = int(f[6]) if len(f) >= 7 else 0
            units[int(f[0])][int(f[1])] = (float(f[2]), float(f[3]), f[4] == "1", f[5] == "1", team)
            if len(f) >= 8 and int(f[7]) == CONTACT_VISUAL:
                seen.add(int(f[1]))
    return units, kills, seen


def check(host_dir, client_dir, host_status, client_status, logistics=False, away=False, rejoin=False,
          abort=False, mission=False, client_order=False, allies=False):
    problems = []
    host_log = open(os.path.join(host_dir, "game.log"), errors="replace").read()
    client_log = open(os.path.join(client_dir, "game.log"), errors="replace").read()
    if host_status != 0:
        problems.append("host exit status %s" % host_status)
    if client_status != 0:
        problems.append("client exit status %s" % client_status)
    for what, text in (("host", host_log), ("client", client_log)):
        problems += ["%s log has %r" % (what, b) for b in FORBIDDEN if b in text]
        steps = [(6, (0,)), (0, (0,)), (1, (0, 1)), (2, (0, 1)), (4, (0, 1))]
        for step, cids in steps:
            for cid in cids:
                line = "[net] mission setup %d from commander %d" % (step, cid)
                if line not in text:
                    problems.append("%s log lacks %r" % (what, line))
    for expect in ("[net] found room \"room\"", "[net] joined as commander 1"):
        if expect not in client_log:
            problems.append("client log lacks %r" % expect)
    if "joined as commander 1" not in host_log:
        problems.append("host log lacks the join")
    # Random spawn zones away from neutral turrets (the battle keeps the first
    # zones so that the two sides meet in time)
    if (logistics or away or rejoin or abort) and "[mp] spawn zones" not in host_log:
        problems.append("host log lacks the spawn zone choice")
    # away: the host plays with a texture mod, the client without: only the
    # client part differs, so nobody is told and the game starts (F9)
    if away:
        for line in ("1. blue_main_menu 1.0.0", "Game part (must match in LAN games): none"):
            if line not in host_log:
                problems.append("host log lacks %r" % line)
    if "mp: the host's game mods differ" in client_log:
        problems.append("client was told about other game mods without any")

    h_units, h_kills, h_seen = load_state(os.path.join(host_dir, "state.txt"))
    c_units, c_kills, c_seen = load_state(os.path.join(client_dir, "state.txt"))
    common = sorted(set(h_units) & set(c_units))
    players = lambda units: {i: u for i, u in units.items() if u[4] != ENEMY_TEAM}
    if (not common or h_units[common[0]] != c_units[common[0]]
            or len(players(h_units[common[0]])) != 2):
        problems.append("both players must load the two prepared mechs")
    if away:
        updates = re.findall(r"player update from commander 1: ready ([01]) away ([01])", host_log)
        states = [r + a for r, a in updates]
        transitions = [st for i, st in enumerate(states) if i == 0 or st != states[i - 1]]
        # ready, away (not ready), ready, System menu (not ready), ready
        if "".join(t[0] + t[1] for t in transitions[-5:]) != "1001100010":
            problems.append("client states seen by the host: %s (expected ... 10 01 10 00 10)"
                            % " ".join(transitions))
        last_ready = host_log.rfind("player update from commander 1: ready 1 away 0")
        setup = host_log.find("[net] mission setup")
        if setup != -1 and setup < last_ready:
            problems.append("the game started before the client was back and ready")
        return problems
    if abort:
        if "[net] mission ended by the host" not in host_log:
            problems.append("host did not end the mission")
        if "[net] mission over, winning team -1" not in client_log:
            problems.append("client did not get the end of the mission")
        for what, text in (("host", host_log), ("client", client_log)):
            # back in the room after the stats screen
            end = max(text.find("[net] mission ended"), text.find("[net] mission over"))
            if end == -1 or "[net] room screen" not in text[end:]:
                problems.append("%s did not return to the room" % what)
            elif what == "client" and "[net] mission setup" in text[end:]:
                problems.append("client loaded the mission again from the room")
        return problems
    if rejoin:
        if client_log.count("[net] joined as commander") != 2:
            problems.append("client must join the room twice")
        return problems
    if logistics:
        ready_updates = re.findall(r"player update from commander 1: ready ([01])", host_log)
        transitions = "".join(state for i, state in enumerate(ready_updates)
                              if i == 0 or state != ready_updates[i - 1])
        if not transitions.endswith("10101"):
            problems.append("client readiness seen by the host: %s (expected ...10101: Prepare "
                            "unreadies, Back and Next ready again)" % transitions)
        return problems
    if len(common) < 30:
        problems.append("only %d seconds of mission on both machines" % len(common))
        return problems
    if allies:
        return problems  # nobody meets an enemy
    # Each player must see the other's mech on screen once they meet.
    if not h_seen or not c_seen:
        problems.append("enemy mech never visible (host saw %s, client saw %s)"
                        % (sorted(h_seen), sorted(c_seen)))
    last = common[-1]
    knocked_out = sum(1 for u in h_units[last].values() if u[2] or u[3])
    if knocked_out == 0 and not mission:  # (mission: destroyed enemies leave the roster)
        problems.append("no unit was destroyed or disabled (no fight?)")
    # Allow a short lag in destroyed and disabled state.
    lagging = 0
    for s in common:
        diff = [i for i in h_units[s] if i in c_units[s] and h_units[s][i][2:4] != c_units[s][i][2:4]]
        lagging = lagging + 1 if diff else 0
        if lagging > 2:
            problems.append("destroyed or disabled units differ for 3 seconds at %d: %s" % (s, diff))
            break
    # positions of live units, at seconds both machines also recorded the
    # second before: a machine that stalled (a loaded CI runner) writes the
    # position it had before the stall first and catches up a moment later.
    worst = (0.0, None, None)
    for s in common:
        if s - 1 not in h_units or s - 1 not in c_units:
            continue
        for i, (x, y, destroyed, disabled, _team) in h_units[s].items():
            if destroyed or disabled or i not in c_units[s] or any(c_units[s][i][2:4]):
                continue
            d = math.hypot(x - c_units[s][i][0], y - c_units[s][i][1])
            if d > worst[0]:
                worst = (d, s, i)
    if worst[0] > 300.0:
        problems.append("unit %s is %.0f apart at second %s" % (worst[2], worst[0], worst[1]))
    # kills / losses
    k_common = sorted(set(h_kills) & set(c_kills))
    if k_common and h_kills[k_common[-1]] != c_kills[k_common[-1]]:
        problems.append("kills differ at %d: host %s client %s" %
                        (k_common[-1], h_kills[k_common[-1]], c_kills[k_common[-1]]))
    if client_order:
        # the client's own order goes through the host (sendPlayerOrder,
        # handlePlayerOrder) and its units move on both machines
        if "[net] order " not in host_log or " from commander 1 " not in host_log:
            problems.append("host never got an order from the client")
        client_team = {i: u for i, u in h_units[common[0]].items() if u[4] == 1}
        moved = [i for i in client_team
                 if i in h_units[last] and math.hypot(h_units[last][i][0] - client_team[i][0],
                                                      h_units[last][i][1] - client_team[i][1]) >= 100]
        if not moved:
            problems.append("the client's units did not move (%d tracked)" % len(client_team))
        # multiplayer has no pause: the client's Pause key changes nothing
        if "[net] paused" in host_log or "[net] paused" in client_log:
            problems.append("the battle was paused")
        # the client's air strike (sendPlayerArtillery) is decided by the host
        # (the battle ends before it lands; flow airstrike checks the hit)
        if "[net] artillery 1 from commander 1" not in host_log:   # 1: ARTILLERY_LARGE
            problems.append("host never got the client's air strike")
    print("  %d seconds compared, %d units knocked out, max distance %.0f, kills %s" %
          (len(common), knocked_out, worst[0], " ".join(h_kills.get(last, [])[:2])))
    return problems


def track_rows(log_text, commander):
    """{unit: [(second, x, y, order, cap)]} of one commander's units from the
    [track] lines (MC2_TRACK_UNITS)."""
    rows = {}
    for line in log_text.splitlines():
        f = line.split()
        if len(f) >= 14 and f[0] == "[track]" and f[12] == "cmd" and f[13] == str(commander):
            rows.setdefault(f[2], []).append((float(f[1]), float(f[4]), float(f[5]), f[7], float(f[11])))
    return rows


def check_groupspeed(host_dir, client_dir, host_status, client_status):
    """The client's run order to its Atlas and Bushwacker: one of them (the
    Bushwacker) capped, on both machines, and both moving as fast."""
    problems = []
    caps = {}
    for what, status in (("host", host_status), ("client", client_status)):
        if status != 0:
            problems.append("%s exit status %s" % (what, status))
    for what, d in (("host", host_dir), ("client", client_dir)):
        text = open(os.path.join(d, "game.log"), errors="replace").read()
        problems += ["%s log has %r" % (what, b) for b in FORBIDDEN if b in text]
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


def check_gamemods(host_dir, client_dir, host_status, client_status):
    """The game part of the host's mods differs: join yes, start no (F9)."""
    problems = []
    host_log = open(os.path.join(host_dir, "game.log"), errors="replace").read()
    client_log = open(os.path.join(client_dir, "game.log"), errors="replace").read()
    for what, status in (("host", host_status), ("client", client_status)):
        if status != 0:
            problems.append("%s exit status %s" % (what, status))
    for what, text in (("host", host_log), ("client", client_log)):
        problems += ["%s log has %r" % (what, b) for b in FORBIDDEN if b in text]
        if "[net] mission setup" in text:
            problems.append("%s started a mission with other game mods" % what)
    for what, text, line in (
            ("host", host_log, "Game part (must match in LAN games): starter_kit"),
            ("host", host_log, "mp: commander 1 has other game mods"),
            ("host", host_log, "mp: start blocked: game mods differ"),
            ("client", client_log, "[net] joined as commander 1"),
            ("client", client_log, "mp: the host's game mods differ (host: starter_kit")):
        if line not in text:
            problems.append("%s log lacks %r" % (what, line))
    return problems


def check_version(host_dir, client_dir, host_status, client_status):
    problems = []
    host_log = open(os.path.join(host_dir, "game.log"), errors="replace").read()
    client_log = open(os.path.join(client_dir, "game.log"), errors="replace").read()
    for what, status in (("host", host_status), ("client", client_status)):
        if status != 0:
            problems.append("%s exit status %s" % (what, status))
    for what, text in (("host", host_log), ("client", client_log)):
        problems += ["%s log has %r" % (what, b) for b in FORBIDDEN if b in text]
    for expect in ('[net] found room "room"', '[net] room "room" is not compatible (version 9.9.9'):
        if expect not in client_log:
            problems.append("client log lacks %r" % expect)
    if "[net] joining" in client_log:
        problems.append("client tried to join an incompatible room")
    if re.search(r"\[net\] peer \d+ connected", host_log):
        problems.append("a client connected to the host")
    for frame in (1380, 1560):
        if not os.path.exists(os.path.join(client_dir, "capture_%06d.png" % frame)):
            problems.append("client frame %d was not captured" % frame)
    return problems


def load_armor(path):
    """Armor and internal structure per second and unit (the 10th field)."""
    armor = defaultdict(dict)
    if os.path.exists(path):
        for line in open(path):
            f = line.split()
            if len(f) >= 10 and f[1] not in ("kills", "dbg"):
                armor[int(f[0])][int(f[1])] = int(f[9])
    return armor


def check_reconnect(host_dir, client2_dir, host_status, client2_status):
    """F14: the client was killed in the mission and started again; it went
    back to the game from the main menu and must see the host's world."""
    problems = []
    host_log = open(os.path.join(host_dir, "game.log"), errors="replace").read()
    log = open(os.path.join(client2_dir, "game.log"), errors="replace").read()
    if host_status != 0:
        problems.append("host exit status %s" % host_status)
    if client2_status != 0:
        problems.append("restarted client exit status %s" % client2_status)
    for what, text in (("host", host_log), ("restarted client", log)):
        problems += ["%s log has %r" % (what, b) for b in FORBIDDEN if b in text]
    for line in ("[net] commander 1 is coming back", "[net] commander 1 loaded the mission again",
                 "[net] commander 1 is back in command"):
        if line not in host_log:
            problems.append("host log lacks %r" % line)
    for line in ("mp: rejoin dialog (game start)", "mp: rejoin accepted (mission)", "[net] rejoin: host time",
                 "[net] rejoin: back in command"):
        if line not in log:
            problems.append("restarted client log lacks %r" % line)
    if problems:
        return problems
    m = re.search(r"\[net\] rejoin: back in command at ([0-9.]+)", log)
    synced = int(float(m.group(1))) + 3
    h_units, _, _ = load_state(os.path.join(host_dir, "state.txt"))
    c_units, _, _ = load_state(os.path.join(client2_dir, "state.txt"))
    h_armor = load_armor(os.path.join(host_dir, "state.txt"))
    c_armor = load_armor(os.path.join(client2_dir, "state.txt"))
    common = [s for s in sorted(set(h_units) & set(c_units)) if s >= synced]
    if len(common) < 15:
        return problems + ["only %d seconds compared after the sync (from %d)" % (len(common), synced)]
    # the same units in the same net roster slots
    for s in common[:3]:
        if set(h_units[s]) != set(c_units[s]):
            problems.append("units differ at %d: host only %s, client only %s" %
                            (s, sorted(set(h_units[s]) - set(c_units[s])), sorted(set(c_units[s]) - set(h_units[s]))))
            break
    lagging = 0
    worst = (0.0, None, None)
    for s in common:
        diff = [i for i in h_units[s] if i in c_units[s] and h_units[s][i][2:4] != c_units[s][i][2:4]]
        lagging = lagging + 1 if diff else 0
        if lagging > 2:
            problems.append("destroyed or disabled units differ for 3 seconds at %d: %s" % (s, diff))
            break
        for i, (x, y, destroyed, disabled, _team) in h_units[s].items():
            if destroyed or disabled or i not in c_units[s] or any(c_units[s][i][2:4]) or s - 1 not in h_units:
                continue
            d = math.hypot(x - c_units[s][i][0], y - c_units[s][i][1])
            if d > worst[0]:
                worst = (d, s, i)
    if worst[0] > 300.0:
        problems.append("unit %s is %.0f apart at second %s" % (worst[2], worst[0], worst[1]))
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
          (len(common), synced, damaged, worst[0]))
    return problems


def check_hostlost(client_dir, client_status):
    problems = []
    log = open(os.path.join(client_dir, "game.log"), errors="replace").read()
    if client_status != 0:
        problems.append("client exit status %s" % client_status)
    problems += ["client log has %r" % b for b in FORBIDDEN if b in log]
    for expect in ("[net] mission setup 4 from commander 0", "mp: lost the connection to the host",
                   "mp: host lost dialog (reconnect offered)"):
        if expect not in log:
            problems.append("client log lacks %r" % expect)
    return problems


def check_kick(host_dir, client_dir, host_status, client_status):
    problems = []
    logs = {}
    for name, d, status in (("host", host_dir, host_status), ("client", client_dir, client_status)):
        logs[name] = open(os.path.join(d, "game.log"), errors="replace").read()
        if status != 0:
            problems.append("%s exit status %s" % (name, status))
        problems += ["%s log has %r" % (name, b) for b in FORBIDDEN if b in logs[name]]
    for expect in ("mp: kick prompt for commander 1", "[net] booted commander 1 from the mission"):
        if expect not in logs["host"]:
            problems.append("host log lacks %r" % expect)
    for expect in ("[net] mission setup 4 from commander 0", "mp: kicked dialog"):
        if expect not in logs["client"]:
            problems.append("client log lacks %r" % expect)
    if "rejoin dialog" in logs["client"] or "reconnect offered" in logs["client"]:
        problems.append("the kicked client was offered to reconnect")
    if os.path.exists(os.path.join(client_dir, "User Data", "MechCommander2", "rejoin.cfg")):
        problems.append("the kicked client kept its rejoin ticket")
    # the host plays on after the kick, the client's units still in its roster
    seconds = {}
    for line in open(os.path.join(host_dir, "state.txt"), errors="replace"):
        parts = line.split()
        if len(parts) >= 2 and parts[0].isdigit():
            seconds.setdefault(int(parts[0]), set()).add(parts[1])
    if seconds and max(seconds) - min(seconds) < 15:
        problems.append("the host's mission ran only %d seconds" % (max(seconds) - min(seconds)))
    if seconds and len(seconds[max(seconds)]) < len(seconds[min(seconds)]):
        problems.append("units left the host's roster after the kick")
    return problems


# Room: the chat line's recipient box (code/chatwindow.cpp audienceRect), and
# in its open list the row above it: the last player
INTERNET_ID, JOIN_ADDRESS_ID = 1000013, 1000300   # Direct TCP/IP: its panel, Join Game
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


def check_chat(host_dir, client_dir, host_status, client_status):
    """Messages to everyone and whispers arrive in order on both sides, the
    client's new color too, and the host's leaving is told to the client."""
    problems = []
    logs = {}
    for name, d, status in (("host", host_dir, host_status), ("client", client_dir, client_status)):
        logs[name] = open(os.path.join(d, "game.log"), errors="replace").read()
        if status != 0:
            problems.append("%s exit status %s" % (name, status))
        problems += ["%s log has %r" % (name, b) for b in FORBIDDEN if b in logs[name]]
        got = [(int(c), bool(p)) for c, p in re.findall(r"\[chat\] commander (\d+)( \(not to all\))?,", logs[name])]
        want = [(1, False), (1, True), (0, True), (0, False)]
        if got != want:
            problems.append("%s: messages %s, expected %s (commander, whispered)" % (name, got, want))
    colors = re.findall(r"\[net\] commander 1 asks for color (\d+), gets (\d+)", logs["host"])
    shown = re.findall(r"\[prefs\] 'mech in colors (\d+),", logs["client"])
    if not colors or colors[-1][0] != colors[-1][1] or shown[-1:] != [colors[-1][1]]:
        problems.append("the client's color: asked for and given %s, 'Mech in Player prefs shown in %s" % (colors, shown))
    if "mp: host lost dialog" not in logs["client"]:
        problems.append("client: no dialog when the host left")
    cfg = os.path.join(client_dir, "User Data", "MechCommander2", "options.cfg")
    if '"127.0.0.1"' not in open(cfg, errors="replace").read():
        problems.append("client: the address joined was not remembered")
    return problems


def check_boot(host_dir, client_dir, host_status, client_status):
    """The locked room refuses the client, the open one takes it, and the
    host's removal is told to the client (its script waits for the dialog)."""
    problems = []
    for name, d, status in (("host", host_dir, host_status), ("client", client_dir, client_status)):
        log = open(os.path.join(d, "game.log"), errors="replace").read()
        if status != 0:
            problems.append("%s exit status %s" % (name, status))
        problems += ["%s log has %r" % (name, b) for b in FORBIDDEN if b in log]
        for expect in (("[net] refused join from peer 0", "joined as commander 1") if name == "host" else
                       ("[net] join failed", "[net] joined as commander 1", "mp: kicked dialog")):
            times = log.count(expect) - log.count("[input] waited for '%s'" % expect)
            if times != 1:
                problems.append("%s: '%s' %d times, expected once" % (name, expect, times))
    return problems


def check_support(host_dir, client_dir):
    """The client's minelayer lays its mines on the host and every one is told
    to the client; the client's recovery team takes the host's fallen 'Mech
    on both machines, and the host moves it by the client's order."""
    logs = {name: open(os.path.join(d, "game.log"), errors="replace").read()
            for name, d in (("host", host_dir), ("client", client_dir))}
    laid = re.findall(r"\[mine\] laid at cell (\d+ \d+)", logs["host"])
    got = re.findall(r"\[mine\] from the host: cell (\d+ \d+), state 1", logs["client"])
    problems = []
    if len(laid) < 3 or got != laid:
        problems.append("mines laid on the host %s, told to the client %s" % (laid, got))
    for name in logs:
        if logs[name].count("[support] mech recovered") != 1:
            problems.append("%s: the recovery team recovered %d 'Mechs, expected 1" %
                            (name, logs[name].count("[support] mech recovered")))
        track = re.findall(r"\[track\] \d+ %d \d+ (-?\d+) (-?\d+) .* cmd (\d+)" % HOST_UNIT, logs[name])
        if not track or track[0][2] != "0" or track[-1][2] != "1":
            problems.append("%s: the host's 'Mech did not change to commander 1" % name)
        elif math.dist([int(v) for v in track[0][:2]], [int(v) for v in track[-1][:2]]) < 100:
            problems.append("%s: the recovered 'Mech did not take the client's order" % name)
        chat = [bool(c) for c in re.findall(r"\[chat\] commander 1( \(not to all\))?, 2 characters", logs[name])]
        if chat != [False, True]:
            problems.append("%s: chat in the mission %s, expected one to all, one to the team" % (name, chat))
        ranges = re.findall(r"\[track\] \d+ %d .* range (-?\d+)" % HOST_UNIT, logs[name])
        if not ranges or ranges[0] == ranges[-1]:
            problems.append("%s: Hold position (H) changed nothing (attack range %s)" % (name, ranges[-1:]))
    print("  support: %d mines laid, %d on the client" % (len(laid), len(got)))
    return problems


def check_solo(host_dir, host_status):
    problems = []
    log = open(os.path.join(host_dir, "game.log"), errors="replace").read()
    if host_status != 0:
        problems.append("host exit status %s" % host_status)
    problems += ["host log has %r" % b for b in FORBIDDEN if b in log]
    for expect in ("[net] game mode coop", "[coop] budget 1500000 per player (1 players)",
                   "[net] mission setup 4 from commander 0",
                   "[net] mission ended by the host"):
        if expect not in log:
            problems.append("host log lacks %r" % expect)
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
    units, _, _ = load_state(os.path.join(host_dir, "state.txt"))
    if len(units) < 60:
        problems.append("only %d seconds of mission" % len(units))
    else:
        print("  %d seconds of mission alone" % len(units))
    return problems


GENMAP_FRAMES = 12000
GENMAP_PLAY = 4400


def check_genmap(host_dir, host_status):
    """M4 G0: the generated map loads, its movement data is built from the
    heights, and the enemy mech goes round the ridge to its target."""
    import genmap_poc as g
    problems = []
    log = open(os.path.join(host_dir, "game.log"), errors="replace").read()
    if host_status != 0:
        problems.append("host exit status %s" % host_status)
    problems += ["host log has %r" % b for b in FORBIDDEN if b in log]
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


def check_effects(host_dir, host_status):
    problems = []
    log = open(os.path.join(host_dir, "game.log"), errors="replace").read()
    if host_status != 0:
        problems.append("host exit status %s" % host_status)
    problems += ["host log has %r" % b for b in FORBIDDEN if b in log]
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


def check_coop(host_dir, client_dir):
    problems = []
    host_log = open(os.path.join(host_dir, "game.log"), errors="replace").read()
    client_log = open(os.path.join(client_dir, "game.log"), errors="replace").read()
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


TEST_SUPPLY_S = 60  # mission second of the ammo scenario's refill
TEST_CALL_S = 70    # ... and of both players' called-in supply drops

def load_ammo(path):
    """Ammo per second and unit (the 9th field of the state file)."""
    ammo = defaultdict(dict)
    if os.path.exists(path):
        for line in open(path):
            f = line.split()
            if len(f) >= 9 and f[1] not in ("kills", "dbg"):
                ammo[int(f[0])][int(f[1])] = int(f[8])
    return ammo


def check_ammo(host_dir, client_dir):
    problems = []
    host_log = open(os.path.join(host_dir, "game.log"), errors="replace").read()
    if not re.search(r"\[coop\] test supply refilled [1-9]", host_log):
        problems.append("the test supply refilled no unit")
    # the called-in drops (MC2_COOP_TEST_CALL_SUPPLY): the host's own and the
    # client's through MCMSG_RESUPPLY_CALL, both shown on the client
    client_log = open(os.path.join(client_dir, "game.log"), errors="replace").read()
    for cid in (0, 1):
        if not re.search(r"\[resupply\] commander %d called a drop at" % cid, host_log):
            problems.append("the host took no supply drop call of commander %d" % cid)
    if "[resupply] asked the host for a drop" not in client_log:
        problems.append("the client did not send its supply drop call")
    if len(re.findall(r"\[resupply\] crate \d+ \(called\)", client_log)) < 2:
        problems.append("the client did not see both called-in crates")
    if not re.search(r"\[resupply\] crate \d+ refilled unit", host_log):
        problems.append("no unit refilled at a called-in crate")
    h = load_ammo(os.path.join(host_dir, "state.txt"))
    c = load_ammo(os.path.join(client_dir, "state.txt"))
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
    before = [s for s in common if s < TEST_SUPPLY_S]
    after = [s for s in common if s >= TEST_SUPPLY_S + 2]
    if before and after:
        b, a = h[before[-1]], c[after[0]]
        if not any(a.get(u, 0) > v for u, v in b.items()):
            problems.append("no unit had more ammo after the refill (client view)")
    return problems


# stress: the generated map gen_stress (scripts/genmap_poc.py --stress 120)
# with a team's limit of enemy mechs; the roster starts at index 130 on both
# machines, so the units use net indices above 127 (8 bits in the chunks)
STRESS_ENEMIES = 120
STRESS_ROSTER_START = 130
STRESS_ENV = {"MC2_NET_TEST_ROSTER_START": str(STRESS_ROSTER_START), "MC2_NET_TRAFFIC": "10",
              "MC2_PROFILE_SIM": "10"}
STRESS_HOST_FRAMES = 16000
STRESS_CLIENT_FRAMES = 15400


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


def check_stress(host_dir, client_dir):
    problems = []
    logs = {}
    for what, d in (("host", host_dir), ("client", client_dir)):
        logs[what] = open(os.path.join(d, "game.log"), errors="replace").read()
        got = re.findall(r"\[coop\] enemy force: (\d+) mechs", logs[what])
        if not got or int(got[-1]) != STRESS_ENEMIES:
            problems.append("%s loaded %s enemy mechs, not %d" % (what, got[-1] if got else "no", STRESS_ENEMIES))
    h_units = load_state(os.path.join(host_dir, "state.txt"))[0]
    c_units = load_state(os.path.join(client_dir, "state.txt"))[0]
    common = sorted(set(h_units) & set(c_units))
    if not common:
        return problems + ["no common seconds in the state files"]
    indices = sorted(h_units[common[0]])
    if not indices or indices[0] < 128 or len(indices) < STRESS_ENEMIES + 2:
        problems.append("roster indices %s..%s for %d units (expected %d.. for %d)" %
                        (indices[0] if indices else "-", indices[-1] if indices else "-", len(indices),
                         STRESS_ROSTER_START, STRESS_ENEMIES + 2))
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


def check_mission(host_dir, client_dir):
    problems = []
    for what, d in (("host", host_dir), ("client", client_dir)):
        log = open(os.path.join(d, "game.log"), errors="replace").read()
        got = re.findall(r"\[coop\] enemy force: (\d+) mechs, (\d+) vehicles for (\d+) players", log)
        if not got:
            problems.append("%s loaded no enemy force" % what)
        elif got[-1][2] != "2":
            problems.append("%s loaded the enemy force for %s players" % (what, got[-1][2]))
    h_units, h_kills, _ = load_state(os.path.join(host_dir, "state.txt"))
    c_units = load_state(os.path.join(client_dir, "state.txt"))[0]
    common = sorted(set(h_units) & set(c_units))
    if not common:
        return problems + ["no common seconds in the state files"]
    alive = lambda units: [i for i, u in units.items() if u[4] == ENEMY_TEAM and not (u[2] or u[3])]
    first, last = alive(h_units[common[0]]), alive(h_units[common[-1]])
    # every unit of the enemy force is there at the start: the players'
    # mechs must not take the slots of the enemy mechs loaded before them
    h_log = open(os.path.join(host_dir, "game.log"), errors="replace").read()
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
    host_log = open(os.path.join(host_dir, "game.log"), errors="replace").read()
    client_log = open(os.path.join(client_dir, "game.log"), errors="replace").read()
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


def check_classic_ammo(host_dir, client_dir):
    problems = []
    for what, d in (("host", host_dir), ("client", client_dir)):
        a = load_ammo(os.path.join(d, "state.txt"))
        secs = sorted(a)
        if not secs:
            problems.append("%s: no ammo lines" % what)
            continue
        first = a[secs[0]]
        if not any(a[s].get(u, v) < v for s in secs for u, v in first.items()):
            problems.append("%s: ammo never ran down (unlimited ammo despite the room setting)" % what)
        # the room's fog of war option on an original map reaches both machines
        if "[fog] on:" not in open(os.path.join(d, "game.log"), errors="replace").read():
            problems.append("%s: no fog of war although the room turned it on" % what)
    host_log = open(os.path.join(host_dir, "game.log"), errors="replace").read()
    if not re.search(r"\[net\] commander \d gains \d+ resource points", host_log):
        problems.append("host: nobody got resource points for a 'Mech")
    if "[room] fog of war on" not in host_log:
        problems.append("host: the fog of war check box did not toggle")
    return problems


def other_port():
    """A room port no other game of this run uses."""
    while True:
        p = random.randrange(28000, 29700, 2)
        if p not in RUN["ports"]:
            RUN["ports"].append(p)
            return p


def run_tutorial(game_dir, out, renderer, display, deadline):
    """The co-op room's tutorial (M2 S6), alone in three game runs:
    a: the question, Yes, cards (Enter, a click), Esc skips; the Tutorial
       button starts it again, Esc
    b: the question, Don't ask again (kept in options.cfg)
    c: b's user data, a restart: no question
    d: a co-op room on a generated escort map (M5 K4): the escort mission's
       own cards, Yes, Enter through all four"""
    problems = []
    env = {"MC2_GAME_MODE": "coop"}
    runs = (
        ("tutorial_a", host_room_script() + button(1450, TUTORIAL_YES_ID) + ["1600 key Return"] +
         click(1700, 400, 300) + ["1800 key Escape"] + button(1900, TUTORIAL_BUTTON_ID) +
         ["2000 key Escape"], 2200, "1400,1550,1650,1750,1850,1950,2100", None),
        ("tutorial_b", host_room_script() + button(1450, TUTORIAL_NEVER_ID), 1700, "1400,1550", None),
        ("tutorial_c", host_room_script(), 1700, "1550", "tutorial_b"),
        ("tutorial_d", host_room_script() + button(1450, TUTORIAL_YES_ID) +
         ["%d key Return" % f for f in (1600, 1650, 1700, 1750)], 1900, "1550", None),
    )
    logs = {}

    def finish(name, proc, work):
        try:
            status = proc.wait(timeout=max(1, deadline - time.time()))
        except subprocess.TimeoutExpired:
            proc.kill()
            status = "timeout"
        if status != 0:
            problems.append("%s exit status %s" % (name, status))
        logs[name] = [l.strip() for l in open(os.path.join(work, "game.log"), errors="replace")
                      if l.startswith("[tutorial]")]

    # a and b side by side (each on its own port), c once b is done
    started = []
    for name, script, frames, captures, user_from in runs:
        if user_from:
            for run in started:
                finish(*run)
            started = []
        run_env = dict(env, MC2_NET_TEST_MAP="gen1_e00000002_03") if name == "tutorial_d" else env
        proc, work = start(name, script, frames, game_dir, out, renderer, display, run_env,
                           captures=captures, tutorials=True, user_from=user_from,
                           port=other_port() if started else None)
        started.append((name, proc, work))
    for run in started:
        finish(*run)
    want = ["[tutorial] ask coop", "[tutorial] coop step 1/6", "[tutorial] coop step 2/6",
            "[tutorial] coop step 3/6", "[tutorial] coop skipped", "[tutorial] coop step 1/6",
            "[tutorial] coop skipped"]
    if logs["tutorial_a"] != want:
        problems.append("run a: tutorial log %s, expected %s" % (logs["tutorial_a"], want))
    want_d = ["[tutorial] ask escort"] + ["[tutorial] escort step %d/4" % i for i in range(1, 5)] + \
        ["[tutorial] escort done"]
    if logs["tutorial_d"] != want_d:
        problems.append("run d: tutorial log %s, expected %s" % (logs["tutorial_d"], want_d))
    if logs["tutorial_b"] != ["[tutorial] ask coop", "[tutorial] coop never ask again"]:
        problems.append("run b: tutorial log %s" % logs["tutorial_b"])
    cfg = open(os.path.join(out, "tutorial_b", "User Data", "MechCommander2", "options.cfg"),
               errors="replace").read()
    if not re.search(r"ModeTutorialsOff = 2\b", cfg):
        problems.append("run b: options.cfg lacks ModeTutorialsOff = 2")
    if logs["tutorial_c"]:
        problems.append("run c (restart): tutorial log %s, expected nothing" % logs["tutorial_c"])
    return problems


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("game_dir")
    ap.add_argument("--renderer", default="gl")
    ap.add_argument("--out", default=None, help="logs, state files and captures (default: temporary)")
    ap.add_argument("--timeout", type=int, default=900, help="seconds for the whole test")
    ap.add_argument("--scenario", choices=SCENARIOS, default="battle")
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
    if args.language:
        if not os.path.exists(os.path.join(args.game_dir, "localization", args.language, "strings.tsv")):
            sys.exit("no %s language pack in the game directory (scripts/build_language_pack.py)" % args.language)
        RUN["language"] = args.language
        RUN["language_games"] = (("host", "tutorial") if args.scenario in ("effects", "genmap", "solo", "tutorial")
                                 else ("client",))
    RUN["port"] = args.port or random.randrange(28000, 29700, 2)
    RUN["ports"] = [RUN["port"]]
    # Both games follow frame-numbered scripts: they must keep the same pace
    # even when other jobs load the machine (a frame needs about 1.5 ms)
    RUN["args"] = FIXED_ARGS if args.draw_every_frame else FAST_ARGS + ["-frame-pace", str(args.frame_pace)]
    game_dir = os.path.abspath(args.game_dir)
    out = os.path.abspath(args.out) if args.out else tempfile.mkdtemp(prefix="mc2net-")
    os.makedirs(out, exist_ok=True)

    xvfb, display = start_xvfb("800x600")
    deadline = time.time() + args.timeout
    if args.scenario == "tutorial":
        try:
            problems = run_tutorial(game_dir, out, args.renderer, display, deadline)
        finally:
            xvfb.kill()
        print("net test (tutorial, %s): logs in %s" % (args.renderer, out))
        problems += l10n_problems_in(out)
        for p in problems:
            print("  FAIL: " + p)
        print("PASS" if not problems else "FAILED")
        return 1 if problems else 0
    host = client = classic = client2 = None
    client2_dir = None
    host_dir = client_dir = None
    try:
        version_test = args.scenario == "version"
        rejoin = args.scenario == "rejoin"
        coop = args.scenario == "coop"
        if coop:
            RUN["browser_filter_clicks"] = 2
        logistics = args.scenario in ("logistics", "rejoin", "coop")
        away = args.scenario == "away"
        abort = args.scenario == "abort"
        hostlost = args.scenario == "hostlost"
        reconnect = args.scenario == "reconnect"
        kick = args.scenario == "kick"
        solo = args.scenario == "solo"
        effects = args.scenario == "effects"
        genmap = args.scenario == "genmap"
        gamemods = args.scenario == "gamemods"
        # Try starting before preparation (a click on the disabled button),
        # then start: 'button' holds until Start is enabled, that is until
        # both players are ready. Scenarios whose client changes its state
        # on a timeline keep a fixed start.
        prepare_at = 1700
        start_frame = prepare_at + 1300
        # the client's readiness the host waits for before Start (logistics:
        # prepared, Prepare again, Back, Prepare, Next; the new modes may
        # start alone, so every scenario waits for the client)
        readiness = (("ready", "not ready", "ready", "not ready", "ready") if args.scenario in ("logistics", "coop")
                     else ("ready",))
        # battle, support: resource points for the client's air strike (+1000 a click)
        rp_clicks = ([e for f in range(1150, 1350, 10) for e in button(f, RP_UP_ID)]
                     if args.scenario in ("battle", "support") else [])
        # (the new modes may start alone: wait for the client to be ready)
        host_preparation = (host_room_script() + rp_clicks + click(1500, *START_GAME) +
                            prepare_mech(prepare_at) +
                            [e for i, state in enumerate(readiness)
                             for e in wait(start_frame - 50 + i, "[net] commander 1 %s" % state)] +
                            button(start_frame, START_GAME_ID))
        # the client's goodbye ends the host's run (the frame count is a limit)
        leave_after_client = wait(start_frame + 100, "[net] peer 0 disconnected") + ["%d quit" % (start_frame + 130)]
        if effects:
            # alone with burning units: the mission ends by itself, then Next
            # on the stats screen ('button' holds until it is shown)
            script = (host_room_script() + prepare_mech(1700) + button(3200, START_GAME_ID) +
                      wait(3300, "[net] mission over") + button(3400, NEXT_ID) +
                      wait(3500, "[net] room screen") + ["3600 quit"])
            host, host_dir = start("host", script, 12000, game_dir, out, args.renderer, display,
                                   {"MC2_GAME_MODE": "coop", "MC2_COOP_TEST_BURN": "1",
                                    # eight results cards (two rows) from the one player
                                    "MC2_RESULTS_TEST_PLAYERS": "8"},
                                   captures="6000")
        elif genmap:
            # alone on the generated map (scripts/genmap_poc.py): the enemy
            # mech walks round the ridge (it arrives about 110 s, some 3300
            # frames, into the mission); the game quits GENMAP_PLAY frames in
            script = (host_room_script() + prepare_mech(1700) + button(3200, START_GAME_ID) +
                      wait(3300, MISSION_STARTED) + ["%d quit" % (3300 + GENMAP_PLAY)])
            host, host_dir = start("host", script, GENMAP_FRAMES, game_dir, out, args.renderer, display,
                                   {"MC2_GAME_MODE": "coop", "MC2_NET_TEST_MAP": "gen_poc",
                                    "MC2_TRACK_UNITS": "5"},
                                   captures="6000,%d" % (3300 + GENMAP_PLAY - 10))
        elif solo:
            # alone: prepare, start at 3200, end the mission some 2000 frames
            # (80 s) after it started, leave the stats screen, quit in the room
            # The room asks about the tutorial: Yes, Enter through the room's
            # six cards; in the mission its three cards (M2 S6): the first
            # moves on after 12 s, the second when Tab shows the stats, the
            # third when K asks for a supply drop.
            script = (host_room_script() + button(1450, TUTORIAL_YES_ID) +
                      ["%d key Return" % f for f in range(1500, 1630, 25)] +
                      prepare_mech(1700) + button(3200, START_GAME_ID) +
                      wait(3300, MISSION_STARTED) +
                      wait(3310, "[tutorial] coop mission step 2/3") + ["3330 keydown Tab", "3370 keyup Tab"] +
                      wait(3400, "[tutorial] coop mission step 3/3") + ["3420 key K"] +
                      ["5300 key Escape"] + click(5400, *PAUSE_ABORT) +
                      click(5500, *DIALOG_YES) + button(5600, NEXT_ID) +
                      wait(5700, "[net] room screen") + ["5800 quit"])
            host, host_dir = start("host", script, 11000, game_dir, out, args.renderer, display,
                                   {"MC2_GAME_MODE": "coop"}, captures="3300,6000", tutorials=True)
            # the original game keeps its two-player rule (beside the solo
            # run, on its own port)
            classic, classic_dir = start("classic", host_room_script() + prepare_mech(1700) +
                                         click(3200, *START_GAME), 3700, game_dir, out, args.renderer,
                                         display, {}, captures="3400", port=other_port())
        elif gamemods:
            # both Start clicks fall after both players prepared and must do
            # nothing (Start stays disabled: clicks by position); the host
            # leaves once both were refused
            script = (host_room_script() + prepare_mech(1700) + wait(2950, "[net] commander 1 ready") +
                      click(3050, *START_GAME) + click(3150, *START_GAME) +
                      wait(3200, "mp: start blocked: game mods differ") +
                      wait(3201, "mp: start blocked: game mods differ") + ["3300 quit"])
            host, host_dir = start("host", script, 6500, game_dir, out, args.renderer, display,
                                   {"MC2_NET_LOG": "2"}, captures="3250",
                                   user_text={"mods.cfg": "[mods]\nstarter_kit = on\n"})
        elif away:
            # the first Start falls while the client is away and must do
            # nothing; the second once the client is back from its System
            # menu (ready, away, ready, System menu, ready)
            script = (host_room_script() + prepare_mech(1700) +
                      wait(2950, "[net] commander 1 ready") + wait(2951, "[net] commander 1 not ready") +
                      click(3050, *START_GAME) + wait(3100, "[net] commander 1 ready") +
                      wait(3101, "[net] commander 1 not ready") + wait(3102, "[net] commander 1 ready") +
                      button(3200, START_GAME_ID) + wait(3300, "[net] peer 0 disconnected") + ["3330 quit"])
            host, host_dir = start("host", script, 12000, game_dir, out, args.renderer, display,
                                   {"MC2_NET_LOG": "2"}, captures="3060",
                                   mods=("blue_main_menu.mc2mod",))
        elif logistics:
            env = {"MC2_NET_LOG": "2"}
            if coop:
                env["MC2_GAME_MODE"] = "coop"
            host, host_dir = start("host", host_preparation + leave_after_client, 11500, game_dir, out,
                                   args.renderer, display, env, captures="1480,1770,2470,2770,2870")
        elif abort:
            # end the mission 600 frames after both loaded it, Next on the
            # stats screen; the host stays until the client has gone, so that
            # the client's return to the room is not cut short by its goodbye
            f = start_frame + 100
            script = (host_preparation + wait(f, "[net] mission setup 4 from commander 1") +
                      ["%d key Escape" % (f + 600)] + click(f + 700, *PAUSE_ABORT) +
                      click(f + 800, *DIALOG_YES) + button(f + 1800, NEXT_ID) +
                      wait(f + 1900, "[net] peer 0 disconnected") + ["%d quit" % (f + 1930)])
            host, host_dir = start("host", script, 15000, game_dir, out, args.renderer, display, {})
        elif kick:
            # kick the client 300 frames after both loaded the mission, then
            # play on with its units under the AI
            f = start_frame + 100
            script = (host_preparation + wait(f, "[net] mission setup 4 from commander 1") +
                      ["%d key Escape" % (f + 300)] + click(f + 400, *PAUSE_KICK) +
                      wait(f + 450, "mp: kick prompt for commander 1") + click(f + 500, *DIALOG_YES) +
                      wait(f + 850, "[net] booted commander 1") + ["%d quit" % (f + 1700)])
            host, host_dir = start("host", script, 15000, game_dir, out, args.renderer, display,
                                   {"MC2_NET_TEST_CHARGE": "1"}, captures="%d" % (f + 460))
        elif args.scenario == "boot":
            script = (host_room_script() + button(1300, LOCK_ROOM_ID) +
                      wait(1400, "[net] refused join from peer") + button(1450, LOCK_ROOM_ID) +
                      wait(1500, "joined as commander 1") + click(1600, *SECOND_PLAYER) +
                      button(1650, BOOT_ID) + click(1750, *DIALOG_YES) +
                      wait(1800, "[net] peer 0 disconnected") + ["1900 quit"])
            host, host_dir = start("host", script, 12000, game_dir, out, args.renderer, display, {"MC2_NET_LOG": "1"},
                                   captures="1390")
        elif args.scenario == "chat":
            # answer the client's whisper, say something to all, then leave
            # the room by the System menu
            script = (host_room_script() + wait(1500, "[chat] commander 1 (not to all)") + whisper(1600, "AYE") +
                      click(1800, *CHAT_TO) + click(1840, *CHAT_TO_ALL) + ["1860 key B", "1865 key Y", "1880 key Return"] +
                      button(2000, SYSTEM_ID) + button(2100, MENU_MAIN_ID) + button(2250, LEAVE_YES_ID) + ["2500 quit"])
            host, host_dir = start("host", script, 12000, game_dir, out, args.renderer, display, {"MC2_NET_LOG": "2"},
                                   captures="1590,1650,1850,1990")
        elif hostlost:
            # killed below once its mission runs (from about frame 9200)
            host, host_dir = start("host", host_preparation, 20000, game_dir, out, args.renderer, display, {})
        elif reconnect:
            # the co-op map with its enemy force, the host's units charging:
            # damage to sync. The host plays on a while after the client is back.
            script = host_preparation + wait(start_frame + 100, "[net] commander 1 is back in command") + \
                ["%d quit" % (start_frame + 100 + RECONNECT_PLAY + 400)]
            host, host_dir = start("host", script, 40000, game_dir, out, args.renderer, display,
                                   {"MC2_GAME_MODE": "coop", "MC2_NET_TEST_MAP": "coop01", "MC2_NET_TEST_CHARGE": "1"})
        elif version_test:
            # The host keeps its room open until the client is done (stopped below)
            host, host_dir = start("host", host_room_script(), HOST_FRAMES, game_dir, out, args.renderer, display,
                                   {"MC2_NET_TEST_VERSION": "9.9.9", "MC2_NET_TEST_PROTOCOL": "MC2NET-T"})
        else:
            env = {"MC2_NET_TEST_CHARGE": "1"}
            if args.scenario == "support":
                env = {"MC2_GAME_MODE": "coop", "MC2_NET_TEST_MAP": "coop01", "MC2_TRACK_UNITS": "1", "MC2_DEBUG_KEYS": "1"}
            if args.scenario == "ammo":
                env.update({"MC2_GAME_MODE": "coop", "MC2_COOP_TEST_SUPPLY": str(TEST_SUPPLY_S),
                            "MC2_COOP_TEST_CALL_SUPPLY": str(TEST_CALL_S)})
            if args.scenario == "groupspeed":
                env = {"MC2_GAME_MODE": "coop", "MC2_TRACK_UNITS": "1"}
            if args.scenario == "mission":
                env.update({"MC2_GAME_MODE": "coop", "MC2_NET_TEST_MAP": "coop01",
                            "MC2_COOP_TEST_OBJECTIVES": "20"})
            frames = HOST_FRAMES
            if args.scenario == "groupspeed":
                frames = GROUPSPEED_FRAMES + 600
            if args.scenario == "stress":
                env.update({"MC2_GAME_MODE": "coop", "MC2_NET_TEST_MAP": "gen_stress"})
                env.update(STRESS_ENV)
                frames = STRESS_HOST_FRAMES
            script = host_preparation + leave_after_client
            if args.scenario == "support":
                # the host's 'Mech falls (debug key Alt+0) for the client's recovery team
                f = start_frame + 100
                script = (host_preparation + wait(f, "[mine] laid") +
                          ["%d point unit %d" % (f + 50, HOST_UNIT)] + key(f + 70, "0", ["Left Alt"]) +
                          wait(f + 100, "[net] peer 0 disconnected") + ["%d quit" % (f + 130)])
            if args.scenario == "classic_ammo":
                script = (host_room_script() + button(1300, UNLIMITED_AMMO_ID) + button(1320, FOG_OF_WAR_ID) +
                          button(1340, RP_FOR_MECHS_ID) +
                          script[len(host_room_script()):])
            host, host_dir = start("host", script, frames, game_dir, out, args.renderer,
                                   display, env, captures="1350")
        host_log = os.path.join(host_dir, "game.log")
        while time.time() < deadline and host.poll() is None:
            if "[net] hosting" in open(host_log, errors="replace").read():
                break
            time.sleep(0.5)
        statuses = {}
        if effects or genmap:
            statuses["host"] = host.wait(timeout=max(1, deadline - time.time()))
        elif solo:
            statuses["host"] = host.wait(timeout=max(1, deadline - time.time()))
            statuses["classic"] = classic.wait(timeout=max(1, deadline - time.time()))
        elif version_test:
            client, client_dir = start("client", join_room_script(), 1600, game_dir, out,
                                       args.renderer, display, {}, captures="1380,1560")
        elif gamemods:
            # the client leaves once the host has gone
            client, client_dir = start("client", join_room_script() + prepare_mech(2200) +
                                       wait(3400, "mp: host lost dialog") + ["3500 quit"], 6000, game_dir, out,
                                       args.renderer, display, {}, captures="2100,3450")
        elif away:
            # Map Info keeps the players visible behind it (capture 3500);
            # the host tries to start about 100 frames into the away time
            script = (join_room_script() + prepare_mech(2200) +
                      button(3400, MAP_INFO_ID) + button(3550, MAP_INFO_CLOSE_ID) +
                      button(3700, AWAY_ID) + button(4400, AWAY_ID) +
                      button(4800, SYSTEM_ID) + button(5100, SYSTEM_CLOSE_ID) + play_mission(5300, "away"))
            client, client_dir = start("client", script, 11000, game_dir, out, args.renderer, display, {},
                                       captures="3500,3600,3900,4600,5000")
        elif args.scenario == "boot":
            # joins the locked room: refused; OK, and the same again
            script = (button(600, MAIN_MENU_IDS["multiplayer"]) + button(800, INTERNET_ID) + click(900, 590, 351) +
                      ["%d key %s" % (920 + 5 * i, k) for i, k in enumerate("127.0.0.1")] +
                      button(1000, JOIN_ADDRESS_ID) + wait(1100, "[net] join failed") + click(1200, *ONE_BUTTON_OK) +
                      button(1400, JOIN_ADDRESS_ID) + wait(1500, "mp: kicked dialog") + ["1600 quit"])
            client, client_dir = start("client", script, 12000, game_dir, out, args.renderer, display,
                                       {"MC2_NET_LOG": "1"}, captures="1150")
        elif args.scenario == "chat":
            # a new base color (blue), a message to all, a whisper to the host
            # the room is joined by its address (Internet, Direct TCP/IP)
            script = (button(600, MAIN_MENU_IDS["multiplayer"]) + button(800, INTERNET_ID) + click(900, 590, 351) +
                      ["%d key %s" % (920 + 5 * i, k) for i, k in enumerate("127.0.0.1")] +
                      button(1000, JOIN_ADDRESS_ID) + button(1700, ROOM_PREFS_ID) + click(1800, 418, 315) +
                      click(1900, 730, 566) + say(2100, "HELLO") + whisper(2200, "PSST") +
                      wait(2400, "mp: host lost dialog") + ["2500 quit"])
            client, client_dir = start("client", script, 12000, game_dir, out, args.renderer, display, {},
                                       captures="1890,2080,2230,2390,2450")
        elif abort:
            # Next on the stats screen once the host ended the mission, then
            # leave once back in the room
            script = (join_room_script() + prepare_mech(2200) + wait(3400, MISSION_STARTED) +
                      wait(3401, "[net] mission over") + button(3600, NEXT_ID) +
                      wait(3700, "[net] room screen") + ["3800 quit"])
            client, client_dir = start("client", script, 12800, game_dir, out, args.renderer, display, {})
        elif reconnect:
            # killed below some seconds into the mission
            script = join_room_script() + prepare_mech(2200) + wait(3400, MISSION_STARTED)
            client, client_dir = start("client", script, 30000, game_dir, out, args.renderer, display, {})
        elif kick:
            # leave once the kicked dialog is shown
            script = (join_room_script() + prepare_mech(2200) + wait(3400, MISSION_STARTED) +
                      wait(3401, "mp: kicked dialog") + ["3500 quit"])
            client, client_dir = start("client", script, 14000, game_dir, out, args.renderer, display, {},
                                       captures="3450")
        elif hostlost:
            # leave once the lost host's dialog is shown
            script = (join_room_script() + prepare_mech(2200) + wait(3400, MISSION_STARTED) +
                      wait(3401, "mp: host lost dialog") + ["3500 quit"])
            client, client_dir = start("client", script, 14000, game_dir, out, args.renderer, display, {})
        elif rejoin:
            # leave from the briefing, join again at 2600, prepare at 3800
            script = (join_room_script() + button(1600, PREPARE_ID) + button(1900, SYSTEM_ID) +
                      button(2000, MENU_MAIN_ID) + button(2150, LEAVE_YES_ID) +
                      lan_browser(2600) + click(3400, *FIRST_ROOM) + button(3450, NEXT_ID) +
                      prepare_mech(3800) + play_mission(5000, "rejoin"))
            client, client_dir = start("client", script, 10500, game_dir, out, args.renderer, display, {},
                                       captures="1960,2060,3500,3900")
        elif logistics:
            script = join_room_script() + prepare_mech(2200)
            if coop:
                # open the host's 'Mech from the team's drops (read only), close it with Esc
                script += (wait(3500, "[coop] loadout of commander 0: 1 mechs") + button(3550, LOADOUT_VIEW_ID) +
                           ["3700 key Escape"])
            script += (button(3850, PREPARE_ID) + button(4200, BACK_ID) +
                      button(4700, PREPARE_ID) + button(5000, NEXT_ID) +
                       button(5300, NEXT_ID) + button(5600, NEXT_ID) + play_mission(5700, args.scenario))
            # the host starts once the client is ready again after the last Next
            client, client_dir = start("client", script, 10500, game_dir, out, args.renderer, display, {},
                                       captures="2180,3600,3650,4490,5500,5900")
        elif args.scenario == "groupspeed":
            # once the mission runs: select both mechs, run
            script = (join_room_script() + prepare_two_mechs(2200) +
                      play_mission(4100, "groupspeed", ((1900, "key E"), (1920, "button %d" % RUN_BUTTON_ID),
                                                        (1950, "move %d %d" % CLIENT_MOVE_TO),
                                                        (1960, "click left"))))
            client, client_dir = start("client", script, GROUPSPEED_FRAMES, game_dir, out, args.renderer,
                                       display, {"MC2_TRACK_UNITS": "1"})
        elif args.scenario == "stress":
            client, client_dir = start("client", join_room_script() + prepare_mech(2200) +
                                       play_mission(3500, "stress"), STRESS_CLIENT_FRAMES,
                                       game_dir, out, args.renderer, display, dict(STRESS_ENV))
        else:
            script = join_room_script() + prepare_mech(2200)
            if args.scenario == "battle":
                # hold until the client's mission has started, then act at once:
                # depending on who hits first the battle can end within a few
                # hundred frames. Select the units (E: all on screen) and send
                # them across the terrain, press Pause twice (multiplayer has
                # no pause: nothing happens), call an air strike from
                # the support tab (it lands after the battle ends) and hold
                # Tab: the match stats panel (F12) with the host's numbers.
                script += play_mission(3500, "battle", (
                    (100, "key E"), (120, "move %d %d" % CLIENT_MOVE_TO), (130, "click left"),
                    (140, "key Pause"), (180, "key Pause"),
                    (190, "button %d" % SUPPORT_TAB_ID), (210, "button %d" % AIR_STRIKE_ID),
                    (230, "move %d %d" % CLIENT_STRIKE_AT), (240, "click left"),
                    (260, "keydown Tab"), (300, "keyup Tab")))
            elif args.scenario == "support":
                # a minelayer beside the lance lays mines (V) on its way
                # across; the host's 'Mech (unit 11) falls, a recovery team
                # puts it under this player's command, and it takes an order
                script += play_mission(3500, "support", (
                    (110, "button %d" % SUPPORT_TAB_ID), (130, "button %d" % MINELAYER_ID),
                    (150, "move 330 330"), (160, "click left"), (190, "move 300 200"),
                    (1000, "move 330 330"), (1010, "click left"), (1040, "key V"),
                    (1060, "move 640 330"), (1070, "click left"),
                    (1500, "move 20 405"), (1510, "click left"), (1540, "move 58 580"), (1550, "click left"),
                    (1590, "button %d" % SUPPORT_TAB_ID), (1610, "button %d" % RECOVERY_ID),
                    (1630, "point unit %d" % HOST_UNIT), (1645, "click left"), (1670, "move 300 200"),
                    (2160, "point unit %d" % HOST_UNIT), (2175, "click left"),
                    (2200, "move 300 200"), (2215, "click left"), (2300, "key H"),
                    # chat in the mission: Enter to all, Shift+Enter to the team
                    (2320, "key Return"), (2330, "key H"), (2335, "key I"), (2340, "key Return"),
                    (2360, "keydown Left Shift"), (2362, "key Return"), (2366, "keyup Left Shift"),
                    (2375, "key Y"), (2380, "key O"), (2385, "key Return")))
            else:
                script += play_mission(3500, args.scenario)
            env = {"ammo": {"MC2_COOP_TEST_CALL_SUPPLY": str(TEST_CALL_S)},
                   "support": {"MC2_TRACK_UNITS": "1"}}.get(args.scenario, {})
            client, client_dir = start("client", script, CLIENT_FRAMES, game_dir, out, args.renderer, display, env,
                                       captures="5200,5400,5600,5700,5800,6050" if args.scenario == "support" else None)
        if hostlost:
            # a crash, not a goodbye: the client only notices the silence
            state = os.path.join(host_dir, "state.txt")
            while time.time() < deadline and host.poll() is None:
                if os.path.exists(state) and os.path.getsize(state) > 0:
                    break
                time.sleep(0.5)
            time.sleep(5)
            host.kill()
            host.wait()
            statuses["host"] = 0
        if reconnect:
            # a crash: kill the client 20 seconds into the mission, start it
            # again with its user folder once the host noticed (the rejoin ticket); it answers the
            # main menu's question, loads the mission and plays a while
            state = os.path.join(client_dir, "state.txt")
            while time.time() < deadline and client.poll() is None:
                if os.path.exists(state) and re.search(r"^2\d \d", open(state).read(), re.M):
                    break
                time.sleep(0.5)
            client.kill()
            client.wait()
            statuses["client"] = 0
            # start again only once the host has timed the old connection out,
            # as after a real network drop: the new connection then reuses the
            # old one's number on the host
            host_log = os.path.join(host_dir, "game.log")
            while time.time() < deadline and host.poll() is None:
                if "[net] peer 0 disconnected" in open(host_log, errors="replace").read():
                    break
                time.sleep(0.5)
            script = (wait(500, "mp: rejoin dialog") + button(600, DIALOG_YES_ID) +
                      wait(700, "[net] rejoin: back in command") + ["%d quit" % (700 + RECONNECT_PLAY)])
            client2, client2_dir = start("client2", script, 30000, game_dir, out, args.renderer, display, {},
                                         user_from="client", captures="620")
            try:
                statuses["client2"] = client2.wait(timeout=max(1, deadline - time.time()))
            except subprocess.TimeoutExpired:
                client2.kill()
                statuses["client2"] = "timeout"
        if version_test:
            try:
                statuses["client"] = client.wait(timeout=max(1, deadline - time.time()))
            except subprocess.TimeoutExpired:
                client.kill()
                statuses["client"] = "timeout"
            statuses["host"] = host.poll() if host.poll() not in (None, 0) else 0
            host.kill()
        for name, proc in (("client", client), ("host", host)):
            if name in statuses or proc is None:
                continue
            try:
                statuses[name] = proc.wait(timeout=max(1, deadline - time.time()))
            except subprocess.TimeoutExpired:
                proc.kill()
                statuses[name] = "timeout"
    finally:
        for proc in (host, client, classic, client2):
            if proc and proc.poll() is None:
                proc.kill()
        xvfb.kill()

    print("net test (%s, %s): logs in %s" % (args.scenario, args.renderer, out))
    if effects:
        problems = check_effects(host_dir, statuses["host"])
    elif genmap:
        problems = check_genmap(host_dir, statuses["host"])
    elif solo:
        problems = check_solo(host_dir, statuses["host"])
        classic_log = open(os.path.join(classic_dir, "game.log"), errors="replace").read()
        if statuses["classic"] != 0:
            problems.append("classic host exit status %s" % statuses["classic"])
        if "[net] mission setup" in classic_log:
            problems.append("an original-game room started with one player")
        if "[tutorial]" in classic_log:
            problems.append("an original-game room offered a tutorial")
    elif gamemods:
        problems = check_gamemods(host_dir, client_dir, statuses["host"], statuses["client"])
    elif version_test:
        problems = check_version(host_dir, client_dir, statuses["host"], statuses["client"])
    elif hostlost:
        problems = check_hostlost(client_dir, statuses["client"])
    elif args.scenario == "boot":
        problems = check_boot(host_dir, client_dir, statuses["host"], statuses["client"])
    elif args.scenario == "chat":
        problems = check_chat(host_dir, client_dir, statuses["host"], statuses["client"])
    elif args.scenario == "kick":
        problems = check_kick(host_dir, client_dir, statuses["host"], statuses["client"])
    elif args.scenario == "reconnect":
        problems = check_reconnect(host_dir, client2_dir, statuses["host"], statuses["client2"])
    elif args.scenario == "groupspeed":
        problems = check_groupspeed(host_dir, client_dir, statuses["host"], statuses["client"])
    else:
        problems = check(host_dir, client_dir, statuses["host"], statuses["client"], logistics, away, rejoin,
                         abort, args.scenario in ("mission", "stress"), args.scenario == "battle", args.scenario == "support")
        if args.scenario == "battle":
            problems += check_match_stats(client_dir) + check_room_mode(client_dir, 0)
        if coop:
            problems += (check_coop(host_dir, client_dir) + check_room_mode(client_dir, 1) +
                         check_browser_filter(client_dir))
        if args.scenario == "ammo":
            problems += check_ammo(host_dir, client_dir)
        if args.scenario == "classic_ammo":
            problems += check_classic_ammo(host_dir, client_dir)
        if args.scenario == "support":
            problems += check_support(host_dir, client_dir)
        if args.scenario == "mission":
            problems += check_mission(host_dir, client_dir)
        if args.scenario == "stress":
            problems += check_stress(host_dir, client_dir)
    problems += l10n_problems_in(out)
    for p in problems:
        print("  FAIL: " + p)
    if problems:
        # the CI job output is often all there is to go on
        for name, d in (("host", host_dir), ("client", client_dir), ("client2", client2_dir)):
            path = os.path.join(d, "game.log") if d else None
            if path and os.path.exists(path):
                lines = [l.rstrip() for l in open(path, errors="replace")
                         if re.search(r"\[(net|coop)\]|FATAL|ASSERT|STOP|Segmentation|\*\*\* crash|X connection|XIO|X Error", l)]
                print("  --- %s log (%d lines, last 60) ---" % (name, len(lines)))
                for l in lines[-60:]:
                    print("    " + l)
                # how the game ended (an early exit says why only at the end)
                tail = [l.rstrip() for l in open(path, errors="replace")][-12:]
                print("  --- %s log, last 12 lines ---" % name)
                for l in tail:
                    print("    " + l)
    print("PASS" if not problems else "FAILED")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
