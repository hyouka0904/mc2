#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Scripted UI flows through every screen of the game.

    run_flow_tests.py <game_dir> [--renderer gl|gpu] [--out DIR] [--timeout S]
                      [--only NAME,...] [--jobs N] [--draw-every-frame]
                      [--language CODE] [--capture-every N]

Each flow plays the real game headless (Xvfb 800x600, fixed time step,
scripted mouse and keys) with a fresh user data directory whose path has
upper case letters and a space (as ~/.local/share/MechCommander2 or
"Application Support" do), and must finish before the timeout without a
STOP, assertion or crash in the log, nor a translated file name
(scripts/log_checks.py). --language <code> plays them all in that
language pack (zh-TW, ...):

  options        main menu -> Options: every tab, Accept keeps the resolution
  bug_report     Options > Graphics > Make a bug report, then mc2 -report:
                 both zips hold the log, the settings and system.txt
  encyclopedia   every section, Close
  exit           Exit -> Yes quits
  campaign       new campaign, win the first mission (debug key), results,
                 briefing, 'mech bay, pilots, launch of the second mission
  main_menu      System -> Back to main menu -> Save in the 'mech bay saves
                 the campaign (Autosave) and goes to the title menu
  load_game      Load Game lists the campaign save and loads it
  salvage        that save: mission 2 won, the salvage screen, pilot review
                 and promotion (a skill), the after-mission save
  load_after_leaving  main_menu, then Load Game, briefing, 'mech bay, pilots
                 (the bay kept the mech of the game it had left)
  solo_mission   Solo Mission lists the completed mission; briefing, 'mech bay
                 and pilot screens of that mission
  quick_save     quick load before any save, quick save, quick load (keys)
  mech_designs   'Mech Designs: modify a 'mech, save the design, back to the menu
  mech_swap      'Mech lab: drag a weapon onto one of the same shape to swap
  mp_connection_back  Multiplayer connection type: Back, and System -> Back to
                 main menu without the leave-room question
  mp_mode          host a room alone, pick co-op in the room's mode list;
                 LOAD MAP then lists only co-op maps
  mp_player_prefs  host a room alone, Player Preferences: name, base and
                 stripe colours, insignia, Accept; options.cfg keeps them
  mp_player_prefs_ime  the player name typed with an input method (Chinese)
  mission_commands  in mc2_01: box selection, move orders, run, guard and
                 stop buttons, info tabs, minimap, camera keys; a unit
                 must move (MC2_TRACK_UNITS)
  hotkeys        in mc2_01 with the lance selected: hotkey list, tabs,
                 compass, objectives, camera keys, zoom, guard, power down
                 and up, run, jump, info, nav marker, force groups, hold,
                 attack modes, aimed shot; guard, power and attack point
                 orders must reach a unit
  objective_types   every condition and action of mission objectives (test_mods.py)
  script_functions  every function mission scripts can call (test_mods.py)
  rain_mission   mc2_10 (rain): the weather runs, quick save and load
  group_speed    mc2_01: the lance runs to one point; the faster Werewolf
                 keeps to the Bushwackers' speed
  group_speed_alone  the same with only the Werewolf: it runs faster
  support_repair  mc2_01: a lance mech is damaged (debug key Alt+6), a repair
                 truck flies in and gets the repair order
  support_recovery  mc2_01: a lance mech is disabled (Alt+0), the recovery
                 team puts it back under a new pilot
  airstrike      mc2_01: support palette air strike and sensor probe; the
                 strike is called and hits
  update_notice  a newer release on a local server: the main menu notice
                 opens the update dialog, Later closes it
  update_install the same in a tar.gz install: Download, Install; the files
                 are replaced and the game would restart
  update_bad_package  a package that fails its SHA-256: the failure dialog,
                 the installation is unchanged
  pause_menu     after a box selection: pause menu Quick Save, Quick Load,
                 Options -> Accept, Exit -> Yes
  mods_tab       Options > Mods with two packages in the player's mods
                 folder: untick, Accept asks (Go back keeps the ticks),
                 Apply -> No keeps them, Cancel -> Discard, ticking back
                 leaves without asking, Apply -> Yes saves mods.cfg and
                 restarts
  mods_after_restart  the next start uses the saved choice

  old_campaign_save  Load Game with the campaign save of every release in
                 tests/saves (the oldest format must keep loading)
  old_quick_save     quick load of a release's in-mission save
  foreign_quick_save quick load of a save from another build: refused with a
                 message, the mission goes on

Flows run in parallel (--jobs, default: the number of CPUs); a flow that
uses another's saves or files (seed_from) starts once that one is done. Only the
captured frames are drawn (-draw-captures-only) unless --draw-every-frame.

load_game and solo_mission use the save the campaign flow leaves. A
capture every 300 frames (--capture-every; capture_NNNNNN.png) and
game.log are kept in
<out>/<flow>.
"""

import argparse
import glob
import hashlib
import io
import math
import os
import random
import re
import shutil
import subprocess
import sys
import time
import zipfile
import tarfile
import tempfile
import threading
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from collections import OrderedDict
from concurrent.futures import ThreadPoolExecutor

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(REPO, "scripts"))
import test_mods  # noqa: E402
from run_screenshot_tests import FAST_ARGS, FIXED_ARGS, start_xvfb  # noqa: E402
from log_checks import L10N_ERRORS, SANITIZER_ERRORS, SCRIPT_ERRORS  # noqa: E402


def combo(frame, key):
    """Ctrl+Alt+Shift+<key> (the in-mission quick save / load shortcuts)."""
    mods = ["Left Ctrl", "Left Alt", "Left Shift"]
    lines = ["%d keydown %s" % (frame, m) for m in mods]
    lines.append("%d keydown %s" % (frame + 2, key))
    lines.append("%d keyup %s" % (frame + 6, key))
    lines += ["%d keyup %s" % (frame + 6, m) for m in reversed(mods)]
    return lines


def click(frame, x, y, button="left"):
    return ["%d move %d %d" % (frame - 10, x, y), "%d click %s" % (frame, button)]


def drag(frame, x0, y0, x1, y1):
    """Drag from x0, y0 to x1, y1. The first moves are small: a drag starts
    after a few pixels, and the mouse must still be over the dragged thing."""
    path = [(x0 - d, y0) for d in (5, 15, 20)]
    path += [(x0 + (x1 - x0) * i // 5, y0 + (y1 - y0) * i // 5) for i in range(1, 6)]
    return (["%d move %d %d" % (frame, x0, y0), "%d down left" % (frame + 10)] +
            ["%d move %d %d" % (frame + 12 + 3 * i, x, y) for i, (x, y) in enumerate(path)] +
            ["%d up left" % (frame + 42)])


def key(frame, name, mods=()):
    """Press <name> with the modifier keys <mods> held."""
    lines = ["%d keydown %s" % (frame, m) for m in mods]
    lines += ["%d keydown %s" % (frame + 2, name), "%d keyup %s" % (frame + 6, name)]
    return lines + ["%d keyup %s" % (frame + 8, m) for m in reversed(mods)]


def button(frame, button_id):
    """Click the button with that GUI id, pressed at `frame` like click().
    The script holds until the button is shown, and later events move back
    by as many frames (input script 'button')."""
    return ["%d button %d" % (frame - 10, button_id)]


def optional_button(frame, button_id):
    """Like button(), but given up after a while when the button does not
    come (input script 'button?'): a fourth 'Mech that does not fit."""
    return ["%d button? %d" % (frame - 10, button_id)]


def wait(frame, text):
    """Hold the script at `frame` until the game prints a line with text."""
    return ["%d wait %s" % (frame, text)]


# Window coordinates (800x600) of the buttons the flows use
MAIN_MENU = {"campaign": (402, 138), "load": (402, 180), "solo": (402, 306),
             "options": (402, 349), "encyclopedia": (402, 391), "exit": (402, 476)}
# GUI ids of the main menu buttons (input script 'button'; code/mainmenu.cpp)
MAIN_MENU_IDS = {"campaign": 90, "load": 91, "multiplayer": 93, "options": 95,
                 "encyclopedia": 96, "exit": 97, "solo": 98}
DIALOG_YES = (474, 394)      # quit / abort confirmation (its id is shared)
NEXT = (730, 564)            # logistics screens: Next / Launch
PAUSE = {"quick_save": (728, 156), "quick_load": (728, 182), "options": (728, 208),
         "abort": (728, 234), "exit": (728, 262)}
MODS_ROW_BOX = [(114, 197), (114, 215)]  # check boxes of the first rows
MODS_APPLY = (632, 432)
OK_DIALOG = {"cancel": (300, 398), "ok": (498, 398)}  # QuestionBox::ask (ids shared)
# GUI ids (input script 'button'), found with the log of a scripted click
# ("[input] click 0 at x,y on button <id>"). NEXT is button 50 except on
# the salvage and pilot review screens, where its id is shared
NEXT_ID = 50
OPTIONS_ACCEPT_ID = 7
OPTIONS_CANCEL_ID = 8
OPTIONS_TAB_IDS = {"mods": 204}
SYSTEM_BUTTON_ID = 57        # logistics screens: top right System button
SYSTEM_MENU_IDS = {"save": 92, "main": 97, "close": 94}
LEAVE_DIALOG_YES_ID = 7
LOAD_ACCEPT_ID = 7           # Load Game list / campaign start: Load, Accept


def menu(frame, name):
    return button(frame, MAIN_MENU_IDS[name])


FLOWS = OrderedDict()

# Options: every tab, then Accept without changes back to the main menu
# (the list item wrapping used to hang on long graphics card names; Accept
# used to change the resolution because SDL reports 24 bit modes)
FLOWS["options"] = {
    "args": [],
    "script": menu(600, "options") + click(700, 300, 144) + click(800, 480, 144) +
              click(900, 580, 144) + click(1000, 166, 144) + button(1100, OPTIONS_ACCEPT_ID),
    "frames": 1200,
    "expect_cfg": {"ResolutionX": "800", "ResolutionY": "600"},
}
# Options > Hotkeys: the gamepad buttons under the list (F10): off, cursor
# speed one step up, Accept
FLOWS["gamepad_options"] = {
    "args": [],
    "script": menu(600, "options") + click(700, 510, 144) + click(800, 200, 423) +
              click(860, 400, 423) + button(910, OPTIONS_ACCEPT_ID),
    "frames": 1000,
    "expect_cfg": {"UseGamepad": "FALSE", "GamepadCursorSpeed": "150"},
}
# Options > Hotkeys: Control + Y for Medium-Range Attack, then for Long-Range
# Attack too: the question, Yes, and the first one gets its default back
FLOWS["hotkey_change"] = {
    "args": [],
    "script": menu(600, "options") + click(700, 510, 144) + click(760, 300, 220) + key(790, "Y", ["Left Ctrl"]) +
              click(840, 300, 240) + key(870, "Y", ["Left Ctrl"]) + click(1000, 498, 398) +
              click(1150, 300, 380) + key(1180, "Y") + button(1250, OPTIONS_ACCEPT_ID),
    "frames": 1500,
    "expect_cfg": {"Key1": "77", "Key2": str(0x10000000 | 89), "Key10": "89"},   # M, Control + Y, Y
}
# The Default button on the Hotkeys tab and on the Gameplay tab takes back
# what was changed there; a change made after it stays
OPTIONS_DEFAULT_ID = 309
FLOWS["options_default"] = {
    "args": [],
    "script": menu(600, "options") + click(700, 510, 144) + click(760, 300, 220) + key(790, "Y", ["Left Ctrl"]) +
              button(850, OPTIONS_DEFAULT_ID) + click(950, 390, 144) +
              click(1000, 354, 176) + click(1050, 115, 257) +          # unlimited ammo off, Elite
              button(1100, OPTIONS_DEFAULT_ID) + click(1200, 115, 237) +   # Veteran
              button(1250, OPTIONS_ACCEPT_ID),
    "frames": 1450,
    "expect_cfg": {"Key1": "77", "UnlimitedAmmo": "TRUE", "Difficulty": "2"},
}


def genmap_command(exe, game_dir, env):
    """mc2 -genmap writes a map's files, and refuses bad arguments."""
    out_dir = env["MC2_REPORT_DIR"]
    env = dict(env, MC2_USER_DIR=os.path.join(out_dir, "genmap_user"))
    good, bad = [subprocess.run([exe, "-genmap", seed, "20", "assault", out_dir], cwd=game_dir, env=env,
                                capture_output=True, text=True, timeout=60) for seed in ("7", "x")]
    files = sorted(f for _, _, names in os.walk(out_dir) for f in names if f.startswith("gen1_a00000007_20."))
    want = ["gen1_a00000007_20." + e for e in ("burnin.tga", "fit", "pak", "pass", "preview.tga")]
    problems = [] if good.returncode == 0 and files == want else ["mc2 -genmap: exit %d, files %s" % (good.returncode, files)]
    if bad.returncode != 2 or "usage: mc2 -genmap" not in bad.stderr:
        problems.append("mc2 -genmap with a bad seed: exit %d" % bad.returncode)
    return problems


# Internet (Direct TCP/IP) with nobody at the address: the search gives up
# after 20 seconds with a dialog, and the next address can be typed. Then
# `mc2 -genmap` makes a map from the command line.
# A ticket of a LAN game whose host is gone: the main menu offers to go back in;
# a minute without an answer ends the tries. Then the same, with No
REJOIN_TICKET = "token=77\ncommander=1\naddress=127.0.0.1\nsession=Gone\nsaved=%d\n" % time.time()
FLOWS["rejoin_failed"] = {
    "args": [],
    "env": {"MC2_NET_TEST_PORT": "0"},
    "user_text": {"rejoin.cfg": REJOIN_TICKET},
    "script": wait(400, "mp: rejoin dialog") + click(500, *OK_DIALOG["ok"]) + wait(520, "mp: rejoin failed") +
              click(600, 400, 398) + menu(700, "multiplayer"),
    "frames": 2900,
    "expect": ["mp: rejoin dialog (game start), commander 1", "mp: rejoining", "mp: rejoin failed"],
}
FLOWS["rejoin_declined"] = {
    "args": [],
    "env": {"MC2_NET_TEST_PORT": "0"},
    "user_text": {"rejoin.cfg": REJOIN_TICKET},
    "script": wait(400, "mp: rejoin dialog") + click(500, *OK_DIALOG["cancel"]) + menu(700, "multiplayer"),
    "frames": 1000,
    "expect": ["mp: rejoin declined"],
}
FLOWS["mp_direct_ip_nobody"] = {
    "args": [],
    "env": {"MC2_NET_TEST_PORT": "0", "MC2_REPORT_DIR": "work"},
    "script": menu(600, "multiplayer") + button(800, 1000013) + click(900, 590, 351) +
              ["%d key %s" % (920 + 5 * i, k) for i, k in enumerate("127.0.0.1")] +
              button(1000, 1000300) + wait(1020, "mp: direct address: no game found") + click(1080, 498, 398),
    "frames": 1300,
    "after": genmap_command,
}
# Options > Graphics > Make a bug report (T1): a zip with the run's log,
# the settings and the system, named in the button. Then `mc2 -report`
# makes another from the command line, with both runs' logs.
REPORT_BUTTON = (250, 426)


def report_entries(path):
    """The names in a bug report zip, or a problem."""
    try:
        with zipfile.ZipFile(path) as z:
            if z.testzip() is not None:
                return None, "%s is damaged" % path
            names = z.namelist()
            system = z.read("system.txt").decode("utf-8", "replace") if "system.txt" in names else ""
    except (OSError, zipfile.BadZipFile, KeyError) as e:
        return None, "%s: %s" % (path, e)
    if "MechCommander 2" not in system:
        return None, "%s: system.txt lacks the version line" % path
    return names, None


def report_check(text):
    m = re.search(r"\[report\] saved (.+\.zip)", text)
    if not m:
        return ["no [report] saved line"]
    names, problem = report_entries(m.group(1).strip())
    if problem:
        return [problem]
    want = ["system.txt", "settings/options.cfg"]
    problems = ["the bundle lacks %s (has %s)" % (w, names) for w in want if w not in names]
    if len([n for n in names if n.startswith("logs/mc2-")]) != 1:
        problems.append("the bundle should hold this run's log: %s" % names)
    return problems


def report_command(exe, game_dir, env):
    """mc2 -report: prints the bundle's path, takes both logs, makes no log."""
    out = subprocess.run([exe, "-report"], cwd=game_dir, env=env, capture_output=True,
                         text=True, timeout=60)
    m = re.search(r"Bug report: (.+\.zip)", out.stdout)
    if out.returncode != 0 or not m:
        return ["mc2 -report: exit %d, output %r" % (out.returncode, (out.stdout + out.stderr)[-300:])]
    names, problem = report_entries(m.group(1).strip())
    if problem:
        return [problem]
    logs = [n for n in names if n.startswith("logs/mc2-")]
    problems = [] if len(logs) == 1 else ["mc2 -report should take the one log there: %s" % names]
    # the button's bundle is still there (same second: another name)
    made = glob.glob(os.path.join(env["MC2_REPORT_DIR"], "mc2-report-*.zip"))
    if len(made) != 2:
        problems.append("expected two bundles, found %s" % made)
    return problems


FLOWS["bug_report"] = {
    "args": [],
    "script": menu(600, "options") + click(700, *REPORT_BUTTON) + button(800, OPTIONS_CANCEL_ID),
    "frames": 900,
    "env": {"MC2_REPORT_DIR": "work"},
    "expect": ["[report] saved "],
    "check": report_check,
    "after": report_command,
}
# Encyclopedia: every section, then Close
FLOWS["encyclopedia"] = {
    "args": [],
    "script": menu(600, "encyclopedia") + click(700, 156, 110) + click(800, 252, 110) +
              click(900, 60, 200) + click(1000, 156, 200) + click(1100, 252, 200) +
              click(1200, 700, 566),
    "frames": 1300,
}
# A 1600x1200 window: a language pack's text uses its twice-as-big fonts
# (<font>.x2), English keeps its only fonts
FLOWS["big_window_text"] = {
    "args": [],
    "cfg_lines": ["l ResolutionX = 1600", "l ResolutionY = 1200"],
    "script": menu(600, "encyclopedia"),
    "frames": 900,
    "by_language": {
        "en": {"forbid": ["[font] big glyphs"]},
        "zh-TW": {"expect": ["[font] big glyphs: agencyfb"]},
    },
}
# Exit -> Yes quits the game well before the frame limit
FLOWS["exit"] = {
    "args": [],
    "script": menu(600, "exit") + click(700, *DIALOG_YES),
    "frames": 900,
    "quits": True,
}
# New campaign: first mission, won with the debug key, results, the
# logistics screens (briefing, 'mech bay, pilots) and the launch of the
# second mission. Leaves the campaign save the next two flows use.
# 'Mech Designs (the title menu's former Return to game button): modify the
# Atlas, save it as "test", back to the title menu; the design is a file in
# the user folder
FLOWS["mech_designs"] = {
    "args": [],
    "script": click(600, 402, 433) + click(1300, 605, 500) + click(1610, 85, 270) +
              click(1660, 440, 126) + click(1910, 729, 566) + click(2060, 290, 221) +
              ["2080 key T", "2084 key E", "2088 key S", "2092 key T"] +
              click(2160, 546, 437) + click(2410, 65, 566),
    "frames": 2800,
    "expect_files": ["designs/test.var"],
}

# Mech lab: select the Atlas's ER laser and drag it onto the LRM rack below;
# components of the same shape trade places
FLOWS["mech_swap"] = {
    "args": [],
    "script": click(600, 402, 433) + click(1300, 605, 500) + click(1610, 85, 270) +
              click(1700, 205, 230) +
              ["1750 down left", "1754 move 190 240", "1758 move 170 255", "1762 move 157 262",
               "1770 up left"],
    "frames": 1900,
    "expect": ["mech lab: swapped"],
}

# 'Mech designs a second time: the parts shown are the new copy's (the old
# ones are gone). Another part by dragging and by the Add button, the saved
# design deleted from the save dialog, everything else cancelled
FLOWS["mech_designs_again"] = {
    "args": [],
    "script": FLOWS["mech_designs"]["script"] +
              click(3000, 402, 433) + click(3700, 605, 500) + click(4010, 85, 270) +
              click(4060, 440, 126) + drag(4100, 600, 392, 95, 270) +            # remove, drag another in
              click(4200, 440, 126) + click(4240, 600, 392) + click(4280, 448, 80) +  # the same with Add
              click(4350, 729, 566) + click(4550, 300, 256) + click(4650, 560, 218) +  # save dialog: Delete
              click(4900, 498, 398) + click(5150, 243, 437) + click(5300, 65, 566) + click(5500, 65, 566),
    "frames": 5900,
    "expect": ["[designs] saved ", "[designs] deleted test"],
    "absent_files": ["designs/test.var"],
}

FLOWS["campaign"] = {
    "args": [],
    "script": menu(600, "campaign") + button(710, LOAD_ACCEPT_ID) + combo(1300, "W") +
              click(1700, 710, 536) + button(1910, NEXT_ID) + button(2110, NEXT_ID) +
              button(2310, NEXT_ID) + button(2510, NEXT_ID),
    "frames": 3000,
    "expect_files": ["savegame/After_Mission_mc2_01.fit"],
}
# System menu in the 'mech bay: Back to main menu, Save -> the campaign is
# saved and the title menu shows
FLOWS["main_menu"] = {
    "args": [],
    "script": menu(600, "campaign") + button(710, LOAD_ACCEPT_ID) + combo(1300, "W") +
              click(1700, 710, 536) + button(1910, NEXT_ID) + button(2110, NEXT_ID) +
              button(2210, SYSTEM_BUTTON_ID) + button(2310, SYSTEM_MENU_IDS["main"]) +
              button(2420, LEAVE_DIALOG_YES_ID),
    "frames": 2700,
    "expect_files": ["savegame/Autosave.fit"],
}
# Load game with that save: the list shows it, Load opens the logistics
FLOWS["load_game"] = {
    "args": [],
    "seed_from": "campaign",
    "script": menu(600, "load") + button(710, LOAD_ACCEPT_ID) + button(910, NEXT_ID),
    "frames": 1200,
}
# Back to the main menu from the 'mech bay, then Load Game and on to the 'mech
# bay again: it used to draw the mech of the game it had left (freed memory)
FLOWS["load_after_leaving"] = dict(FLOWS["main_menu"], frames=4100,
    script=FLOWS["main_menu"]["script"] + menu(2800, "load") + button(3000, LOAD_ACCEPT_ID) +
           button(3200, NEXT_ID) + button(3400, NEXT_ID) + button(3600, NEXT_ID) + button(3800, NEXT_ID),
    expect_files=[])
# Mission 2 from the campaign save, won: the salvage screen (mission 2 is
# the first with salvage), pilot review, a promotion with a specialty
# skill, and the campaign saves after the mission
FLOWS["salvage"] = {
    "args": [],
    "seed_from": "campaign",
    "script": menu(600, "load") + button(710, LOAD_ACCEPT_ID) + button(910, NEXT_ID) +
              button(1110, NEXT_ID) + button(1310, NEXT_ID) + button(1510, NEXT_ID) + combo(1900, "W") +
              click(2300, 710, 536) + click(2500, *NEXT) + click(2700, *NEXT) +
              click(2900, 418, 266) + click(3000, 704, 490) + click(3200, 704, 544),
    "frames": 3600,
    "expect_files": ["savegame/After_Mission_mc2_02.fit"],
}


def one_player_mech(text):
    """[track] lines: the player has the one 'Mech the script bought."""
    units = {f[2] for f in (l.split() for l in text.splitlines()) if len(f) > 6 and f[0] == "[track]" and f[3] == "0"}
    return [] if len(units) == 1 else ["%d player units in the mission (expected 1)" % len(units)]


# Solo mission lists the completed campaign mission; Accept opens its
# briefing. The lance is empty: buy a 'Mech, add it to the deployment, give
# it a pilot, launch
FLOWS["solo_mission"] = {
    "args": [],
    "seed_from": "campaign",
    "env": {"MC2_TRACK_UNITS": "1"},
    "script": menu(600, "solo") + click(710, 720, 560) + button(1010, NEXT_ID) +
              button(1200, 54) + button(1400, 52) + button(1500, NEXT_ID) +   # buy, Accept
              button(1700, 52) + button(1800, NEXT_ID) +                      # add
              button(2000, 62) + button(2100, NEXT_ID),                       # assign, Launch
    "frames": 2900,
    "check": one_player_mech,
}
# Multiplayer connection type: Back returns to the main menu; System > Back
# to main menu goes straight there (no room to leave yet)
FLOWS["mp_connection_back"] = {
    "args": [],
    "script": menu(600, "multiplayer") + button(900, 51) + menu(1300, "multiplayer") +
              button(1600, SYSTEM_BUTTON_ID) + button(1800, SYSTEM_MENU_IDS["main"]),
    "frames": 2200,
    "expect": ["mp: connection type: back to the main menu",
               "menu: back to the main menu (nothing to leave)"],
}
# Hosting a LAN room alone (no client): main menu -> Multiplayer -> Local
# network -> Host game "ROOM" (the room shows from about frame 1100)
def host_room(frame=600):
    s = (menu(frame, "multiplayer") + button(frame + 200, 1000012) +   # Local network
         button(frame + 300, 1000201))                                  # Host game
    s += click(frame + 400, 297, 219)                                   # room name
    s += ["%d key %s" % (frame + 410 + 4 * i, k) for i, k in enumerate("ROOM")]
    return s + button(frame + 450, 7)                                   # Accept


ROOM_PLAYER_PREFS_ID = 120   # room: player preferences
MSG_MAINMENU_ID = 57         # player preferences: Main Menu
INFO_COMMAND_ID = 9          # mission: the Info command
MODIFY_MECH_ID = 55          # mech bay: Modify Mech
FLOWS["mp_player_prefs"] = {
    "args": [],
    "env": {"MC2_NET_TEST_PORT": "0"},
    "script": host_room() + button(1300, ROOM_PLAYER_PREFS_ID) +
              click(1500, 250, 108) + ["1505 key End"] +
              ["%d key Backspace" % (1510 + 5 * i) for i in range(16)] +
              ["%d key %s" % (1595 + 5 * i, k) for i, k in enumerate("TESTER")] +
              # keypad: no digit while Num Lock is off, digits once it is on
              ["1624 key Keypad 7", "1628 key Numlock", "1632 key Keypad 4", "1636 key Keypad 2",
               "1640 key Return"] +
              click(1644, 250, 166) + ["%d key %s" % (1647 + 3 * i, k) for i, k in enumerate("LANCE")] +   # unit name
              click(1665, 418, 315) +                       # base colour: blue
              click(1700, 215, 450) + click(1740, 395, 315) +  # stripe colour: cyan
              click(1780, 350, 232) + click(1830, 250, 290) +  # insignia list, another one
              click(1900, 730, 566) +                       # Accept
              button(2200, ROOM_PLAYER_PREFS_ID) + ["2350 buttons"] + button(2400, MSG_MAINMENU_ID),   # opened again, Main Menu
    "frames": 2600,
    # saved in options.cfg (the colours are the palette's blue and cyan)
    "expect_cfg": {"PlayerName0": "tester42", "UnitName0": "lance", "BaseColor": "4281282792",
                   "Highlightcolor": "4281395176", "InsigniaFile": "icon054.tga"},
}

# The same name box with an input method: keys give "tester", the input
# method commits Chinese (ASCII in a commit is left to the keys); the name
# is saved as UTF-8, and a commit that does not fit whole is refused
FLOWS["mp_player_prefs_ime"] = {
    "args": [],
    "env": {"MC2_NET_TEST_PORT": "0"},
    "script": host_room() + button(1300, ROOM_PLAYER_PREFS_ID) +
              click(1500, 250, 108) + ["1505 key End"] +
              ["%d key Backspace" % (1510 + 5 * i) for i in range(16)] +
              ["%d key %s" % (1595 + 5 * i, k) for i, k in enumerate("TESTER")] +
              ["1630 text \u6e2c\u8a66x\u54e1", "1640 text \u6e2c\u8a66\u54e1\u6e2c\u8a66\u54e1",
               "1650 key Return"] +
              click(1900, 730, 566),                        # Accept
    "frames": 2000,
    # 24 bytes at most: 6 + 9 + 9 fits, the next three characters do not
    "expect_cfg": {"PlayerName0": "tester\u6e2c\u8a66\u54e1\u6e2c\u8a66\u54e1"},
}

def lance_moved(text):
    """[track] lines (MC2_TRACK_UNITS): a player unit got a move order (2)
    and ended at least 150 units from where it started."""
    first, last, moved_order = {}, {}, False
    for line in text.splitlines():
        f = line.split()
        if len(f) >= 7 and f[0] == "[track]" and f[3] == "0":
            pos = (float(f[4]), float(f[5]))
            first.setdefault(f[2], pos)
            last[f[2]] = pos
            moved_order |= f[7] == "2"
    far = [u for u in last if math.hypot(last[u][0] - first[u][0], last[u][1] - first[u][1]) >= 150]
    problems = [] if moved_order else ["no player unit got a move order"]
    return problems + ([] if far else ["no player unit moved 150 units (%d tracked)" % len(last)])


# In a mission: box-select the lance, order a move, use the command buttons
# (run, guard, stop), the info tabs, the minimap and the camera keys
FLOWS["mission_commands"] = {
    "args": ["-mission", "mc2_01"],
    "env": {"MC2_TRACK_UNITS": "5"},
    "script": ["1 move 300 200", "600 down left", "603 move 400 300", "606 move 560 420",
               "610 up left"] +
              click(700, 600, 120) +                 # move there
              click(760, 720, 492) +                 # run
              click(800, 640, 100) +                 # move again
              click(900, 18, 405) + click(950, 78, 405) + click(1000, 138, 405) +  # tabs
              click(1100, 718, 535) +                # guard
              click(1200, 60, 470) +                 # minimap: look elsewhere
              ["1300 keydown Left", "1340 keyup Left", "1350 keydown Up", "1390 keyup Up"] +
              click(1500, 770, 535),                 # stop
    "frames": 1800,
    "check": lance_moved,
}

def group_speed(text):
    """[track] lines: units ordered together got a speed cap; capped they
    went about as fast as the uncapped (slowest) units of the order, and
    slower than when they moved uncapped (if they did)."""
    rows = {}
    for line in text.splitlines():
        f = line.split()
        if len(f) >= 12 and f[0] == "[track]" and f[3] == "0" and f[10] == "cap":
            rows.setdefault(f[2], []).append((float(f[1]), float(f[4]), float(f[5]), f[7], float(f[11])))

    def speeds(r, keep):
        return [math.hypot(b[1] - a[1], b[2] - a[2]) / (b[0] - a[0])
                for a, b in zip(r, r[1:]) if b[0] > a[0] and keep(a, b)]

    capped = [u for u in rows if any(x[4] > 0 for x in rows[u])]
    if not capped:
        return ["no unit was capped"]
    times = {x[0] for u in capped for x in rows[u] if x[4] > 0}
    t0, t1 = min(times), max(times)
    problems, fastest_capped = [], 0.0
    for u in capped:
        vc = speeds(rows[u], lambda a, b: a[4] > 0 and b[4] > 0)
        vu = speeds(rows[u], lambda a, b: a[4] == 0 and b[4] == 0 and a[3] == b[3] == "2")
        if not vc:
            problems.append("unit %s: no capped movement" % u)
            continue
        fastest_capped = max(fastest_capped, max(vc))
        if vu and max(vc) > 0.9 * max(vu):
            problems.append("unit %s not slower capped: %.0f vs %.0f" % (u, max(vc), max(vu)))
    # the slowest unit: moving on the same order at the same time, never capped
    lead = [max(speeds(rows[u], lambda a, b: t0 <= a[0] and b[0] <= t1 and a[3] == "2"), default=0)
            for u in rows if u not in capped]
    lead = max(lead, default=0)
    if not lead:
        problems.append("no uncapped unit moved alongside the capped ones")
    elif abs(fastest_capped - lead) > 0.15 * lead:
        problems.append("capped units %.0f, slowest unit %.0f" % (fastest_capped, lead))
    return problems


def werewolf_speed(text):
    """Fastest per-second move of unit 0 (the Werewolf) and whether it was
    ever capped, from the [track] lines."""
    rows = [l.split() for l in text.splitlines() if l.startswith("[track]")]
    rows = [(float(f[1]), float(f[4]), float(f[5]), float(f[11])) for f in rows
            if len(f) >= 12 and f[2] == "0" and f[3] == "0"]
    v = [math.hypot(b[1] - a[1], b[2] - a[2]) / (b[0] - a[0]) for a, b in zip(rows, rows[1:]) if b[0] > a[0]]
    return max(v, default=0), any(r[3] > 0 for r in rows)


# Running alone the Werewolf is faster than with the lance (about 138 world
# units a second against the Bushwackers' 118)
WEREWOLF_ALONE_MIN = 128

def group_speed_check(text):
    v, _ = werewolf_speed(text)
    return group_speed(text) + ([] if v < WEREWOLF_ALONE_MIN else
                                ["the Werewolf ran %.0f with the lance" % v])


def werewolf_alone(text):
    v, capped = werewolf_speed(text)
    return ((["the Werewolf was capped running alone"] if capped else []) +
            ([] if v >= WEREWOLF_ALONE_MIN else ["the Werewolf ran only %.0f alone" % v]))


# The lance (a Werewolf and two Bushwackers) runs to one point: the Werewolf
# runs faster, so it keeps to the Bushwackers' speed (group speed cap in the
# [track] lines) until they arrive
FLOWS["group_speed"] = {
    "args": ["-mission", "mc2_01"],
    "env": {"MC2_TRACK_UNITS": "1"},
    "script": ["1 move 300 200", "600 down left", "603 move 400 300", "606 move 560 420",
               "610 up left"] +
              click(700, 720, 492) +                 # run
              click(760, 600, 120),                  # move there
    "frames": 1500,
    "check": group_speed_check,
}

# The same run with only the Werewolf selected: no cap, full speed
FLOWS["group_speed_alone"] = {
    "args": ["-mission", "mc2_01"],
    "env": {"MC2_TRACK_UNITS": "1"},
    "script": ["1 move 300 200"] + click(600, 444, 272) +   # the Werewolf
              click(700, 720, 492) +                 # run
              click(760, 600, 120),                  # move there
    "frames": 1500,
    "check": werewolf_alone,
}

def held_click(frame, name, x, y, button="left"):
    """Click at x, y with <name> held (the order modifiers G, J, Space...)."""
    return (["%d move %d %d" % (frame - 10, x, y), "%d keydown %s" % (frame - 4, name),
             "%d click %s" % (frame, button), "%d keyup %s" % (frame + 6, name)])


def orders_seen(*codes):
    """[track] lines: some player unit had each tactical order code."""
    def check(text):
        seen = set()
        for line in text.splitlines():
            f = line.split()
            if len(f) >= 8 and f[0] == "[track]" and f[3] == "0":
                seen.add(int(f[7]))
        return ["no player unit had order %d" % c for c in codes if c not in seen]
    return check


def point_click(frame, what, button="left"):
    """Click a unit wherever it stands: <what> is "unit <number>" ([track]
    line) or "enemy". The script waits until it is in view."""
    return ["%d point %s" % (frame, what), "%d click %s" % (frame + 10, button)]


def tracks(text):
    """{unit number: [{"time", "team", "x", "y", "order", "aim", ...}]} of the
    [track] lines (MC2_TRACK_UNITS)."""
    units = {}
    for line in text.splitlines():
        f = line.split()
        if len(f) >= 28 and f[0] == "[track]":
            row = {"time": float(f[1]), "team": int(f[3]), "x": float(f[4]), "y": float(f[5])}
            row.update((f[i], float(f[i + 1])) for i in (6, 14, 16, 18, 20, 22, 24, 26))
            units.setdefault(int(f[2]), []).append(row)
    return units


def ordered(unit, code):
    """[track] lines: the unit had the tactical order code."""
    def check(text):
        got = sorted({int(r["order"]) for r in tracks(text).get(unit, [])})
        return [] if code in got else ["unit %d never had order %d, only %s" % (unit, code, got)]
    return check


def never_ordered(unit, code):
    """[track] lines: the unit is there and never had the tactical order code."""
    def check(text):
        got = {int(r["order"]) for r in tracks(text).get(unit, [])}
        return [] if got and code not in got else ["unit %d had orders %s" % (unit, sorted(got))]
    return check


def armor_drops(unit, least):
    """[track] lines: the unit lost at least that much armor (or is gone)."""
    def check(text):
        rows = tracks(text)
        armor = [r["armor"] for r in rows.get(unit, [])]
        if not armor:
            return ["unit %d is not in the mission" % unit]
        gone = rows[unit][-1]["time"] < max(r[-1]["time"] for r in rows.values())
        lost = armor[0] - min(armor)
        return [] if gone or lost >= least else ["unit %d lost %.0f armor (expected %d)" % (unit, lost, least)]
    return check


def all_of(*checks):
    return lambda text: [p for check in checks for p in check(text)]


# The mouse as new players have it: left button selects, right button orders
# (the test user folder has the original's other scheme)
RIGHT_BUTTON = {"useLeftRightMouseProfile": "TRUE"}


# In a mission with the lance selected: the player hotkeys of the F1 list
FLOWS["hotkeys"] = {
    "args": ["-mission", "mc2_01"],
    "env": {"MC2_TRACK_UNITS": "1"},
    "script": ["1 move 300 200", "600 down left", "603 move 400 300", "606 move 560 420",
               "610 up left"] +
              key(650, "F1") + key(700, "F1") +            # hotkey list
              key(720, "Tab") + key(740, "Tab", ["Left Shift"]) +
              key(760, "\\") + key(780, "\\") +           # compass
              key(800, "F9") + key(850, "F9") +            # objectives
              key(870, "F3") + key(880, "F4") + key(890, "F5") + key(900, "F2") +
              key(910, "F3", ["Left Ctrl"]) + key(920, "Home") +
              key(930, "Keypad +") + key(940, "Keypad -") +
              key(950, "Left", ["Left Shift"]) + key(960, "Up", ["Left Shift"]) +
              held_click(1000, "G", 600, 120) +            # guard there
              key(1150, "PageDown") +                      # power down
              key(1350, "PageUp") +                        # power up
              held_click(1500, "Space", 640, 100) +        # run there
              held_click(1550, "J", 620, 140) +            # jump (if it can)
              key(1600, "I") + key(1620, "N") + key(1640, "Backspace") +
              key(1660, "1", ["Left Ctrl"]) + key(1680, "E") + key(1700, "1") +
              key(1720, "H") +
              held_click(1800, "F", 560, 150) +            # force fire at the ground
              held_click(1900, "S", 580, 130) + held_click(1950, "L", 590, 140) +
              held_click(2000, "C", 600, 160) + held_click(2050, "Keypad 2", 600, 160) +
              held_click(2150, "End", 400, 300),           # eject cursor
    "frames": 2400,
    "check": orders_seen(10, 12, 13, 17),   # TACTICAL_ORDER_GUARD, _POWERUP, _POWERDOWN, _ATTACK_POINT
}


class Pad:
    """Gamepad input (F10): the left stick moves the cursor from where it is
    (the scripted cursor starts at 0,0). Full deflection crosses the 600
    pixel screen height in a second, 19.8 pixels a frame at -fixedstep 33;
    past the 0.2 dead zone the response is squared (GameOS utils/gamepad_map)."""
    FULL = 600 * 0.033

    def __init__(self):
        self.x, self.y = 0.0, 0.0

    def move(self, frame, x, y):
        dx, dy = x - self.x, y - self.y
        n = max(1, math.ceil(max(abs(dx), abs(dy)) / self.FULL))

        def axis(d):
            if d == 0:
                return 0.0
            return math.copysign(0.2 + 0.8 * math.sqrt(abs(d) / n / self.FULL), d)
        self.x, self.y = float(x), float(y)
        return ["%d padaxis leftx %.6f" % (frame, axis(dx)), "%d padaxis lefty %.6f" % (frame, axis(dy)),
                "%d padaxis leftx 0" % (frame + n), "%d padaxis lefty 0" % (frame + n)]

    def press(self, frame, x, y, button="a", held=None):
        """Move to x, y (at most 40 frames before <frame>) and press <button>,
        with the pad button <held> held around it."""
        lines = self.move(frame - 40, x, y)
        if held:
            lines += ["%d paddown %s" % (frame - 4, held), "%d padup %s" % (frame + 6, held)]
        return lines + ["%d pad %s" % (frame, button)]


def gamepad_script():
    pad = Pad()
    return (pad.press(600, *MAIN_MENU["campaign"]) + pad.press(710, 550, 436) +   # first mission
            ["1500 pad rb"] +                                       # select the lance
            pad.press(1600, 600, 120) +                             # move there
            pad.press(1700, 640, 100, held="up") +                  # guard there
            pad.press(1800, 560, 150, held="left") +                # force fire at the ground
            ["1850 padaxis righty -1", "1880 padaxis righty 0",     # scroll, zoom
             "1890 padaxis rt 1", "1900 padaxis rt 0", "1910 padaxis lt 1", "1920 padaxis lt 0"] +
            ["1950 pad back", "2000 pad back"] +                    # pause, resume
            ["2050 pad start"] +                                    # menu
            pad.press(2150, *PAUSE["abort"]) + pad.press(2250, *DIALOG_YES))


def gamepad_check(text):
    return lance_moved(text) + orders_seen(10, 17)(text)


# Gamepad only (F10): the main menu, the first campaign mission, select the
# lance, move, guard, force fire, scroll and zoom, pause, the menu and abort
FLOWS["gamepad"] = {
    "args": [],
    "env": {"MC2_TRACK_UNITS": "1"},
    "script": gamepad_script(),
    "frames": 2600,
    "check": gamepad_check,
}


# Support palette vehicles in mc2_01: a lance mech is damaged (the debug key
# Alt+6 hits the unit under the cursor), a repair truck flies in and is sent
# to it
FLOWS["support_repair"] = {
    "args": ["-mission", "mc2_01"],
    "env": {"MC2_TRACK_UNITS": "1"},
    "script": ["1 move 300 200", "600 move 330 262"] + key(620, "6", ["Left Alt"]) + key(720, "6", ["Left Alt"]) +
              click(900, 78, 405) +                  # support tab
              click(950, 144, 458) + click(1000, 400, 180) +   # repair truck there
              click(1600, 400, 180) + click(1650, 330, 262),   # select it, repair the mech
    "frames": 2200,
    "expect": ["[support] vehicle 182 called", "[support] vehicle 182 arrived"],
    "check": orders_seen(22),   # TACTICAL_ORDER_REFIT
}


# A lance mech is disabled (debug key Alt+0 on the unit under the cursor) and
# the recovery team's Karnov puts it back under a pilot
FLOWS["support_recovery"] = {
    "args": ["-mission", "mc2_01"],
    "script": ["1 move 300 200", "600 move 330 262"] + key(620, "0", ["Left Alt"]) +
              click(800, 78, 405) +                  # support tab
              click(850, 104, 510) + click(900, 330, 262),     # recovery team, the mech
    "frames": 2400,
    "expect": ["[support] vehicle 147 called", "[support] mech recovered"],
}


# Support palette: an air strike and a sensor probe on terrain the lance cannot
# see yet (an unseen air strike falls back to the small, scattered one), and
# the strike hits
FLOWS["airstrike"] = {
    "args": ["-mission", "mc2_01"],
    "script": click(600, 78, 405) +                 # support tab
              click(700, 24, 458) + click(760, 400, 250) +   # air strike
              click(900, 104, 458) + click(960, 300, 300),   # sensor probe
    "frames": 1300,
    "expect": ["[artillery] small strike called (out of sight)",
               "[artillery] sensor strike called", "[artillery] strike hit"],
}

# The rest of the support palette, one after another (the transport must have
# left): fixed artillery, scout 'copter, minelayer, then an air strike the
# lance can see, on the artillery piece
FLOWS["support_units"] = {
    "args": ["-mission", "mc2_01"],
    "script": ["1 move 300 200"] + click(600, 78, 405) +           # support tab
              click(660, 64, 458) + click(700, 250, 330) +
              click(1200, 24, 510) + click(1250, 420, 200) +
              click(1750, 64, 510) + click(1800, 520, 330) +
              click(2300, 24, 458) + click(2350, 330, 330),
    "frames": 2800,
    "expect": ["[support] vehicle %d %s" % (v, what) for v in (415, 393, 120) for what in ("called", "arrived")] +
              ["[artillery] large strike called\n", "[artillery] strike hit"],
}

# The minelayer lays mines on its way (V: it moves to the click laying mines);
# a 'Mech sent across them sets one off and is damaged
FLOWS["minelayer"] = {
    "args": ["-mission", "mc2_01"],
    "env": {"MC2_TRACK_UNITS": "1"},
    "script": ["1 move 300 200"] + click(600, 78, 405) + click(660, 64, 510) + click(700, 250, 330) +
              wait(720, "[support] vehicle 120 arrived") +
              click(1160, 250, 330) + key(1200, "V") + click(1230, 200, 150) +
              point_click(1500, "unit 1") + click(1560, 180, 260),
    "frames": 2300,
    "expect": ["[mine] laid at cell ", "[mine] unit of team 0 set one off"],
    "check": armor_drops(1, 5),
}

# The artillery piece shells a point: V and a click. The target is the
# player's own 'Mech, sent there first (no enemy comes this close)
FLOWS["fixed_artillery"] = {
    "args": ["-mission", "mc2_01"],
    "env": {"MC2_TRACK_UNITS": "1"},
    "script": ["1 move 300 200"] + click(600, 78, 405) + click(660, 64, 458) + click(700, 120, 360) +
              point_click(730, "unit 0") + held_click(780, "Space", 560, 60) +
              wait(800, "[support] vehicle 415 arrived") +
              point_click(1200, "unit 157") + key(1230, "V") +
              ["1260 point unit 0", "1270 move 540 80", "1280 click left"],
    "frames": 2600,
    "check": all_of(ordered(157, 17), armor_drops(0, 40)),   # TACTICAL_ORDER_ATTACK_POINT
}

# With the default mouse buttons: select with left, move with right, jump
# (J), eject one pilot (End over the 'Mech), call both strikes by key
FLOWS["right_button_orders"] = {
    "args": ["-mission", "mc2_01"],
    "prefs": RIGHT_BUTTON,
    "env": {"MC2_TRACK_UNITS": "1"},
    "script": ["1 move 300 200"] + point_click(600, "unit 0") +
              held_click(660, "J", 400, 200, "right") + click(900, 330, 280, "right") +
              ["1100 point unit 1", "1102 keydown End", "1114 click right", "1120 keyup End"] +
              held_click(1200, "Keypad *", 300, 200, "right") + held_click(1300, "Keypad /", 200, 150, "right") +
              click(1400, 60, 470, "right"),
    "frames": 1700,
    "check": all_of(ordered(0, 4), ordered(0, 2), ordered(1, 15)),   # _JUMPTO_POINT, _MOVETO_POINT, _EJECT
    "expect": ["[artillery] large strike called\n", "[artillery] strike hit", "[artillery] sensor strike called"],
}

# The panel left: Q and Shift+Q change its tab, the unit info window scrolls
# by its buttons, by a click under the thumb and by dragging the thumb
# (what it shows: screenshot info_window)
FLOWS["info_window"] = {
    "args": ["-mission", "mc2_01"],
    "script": ["1 move 300 200"] + point_click(600, "unit 0") + click(700, 138, 405) +
              click(740, 150, 586) + click(760, 150, 480) + click(780, 150, 570) + drag(820, 150, 540, 150, 500) +
              point_click(900, "unit 1") + key(950, "Q", ["Left Shift"]) + key(1000, "Q") +
              # debug keys: damage it, repair it
              ["1030 point unit 1"] + key(1050, "6", ["Left Alt"]) + key(1090, "4", ["Left Alt"]) +
              # the Info command, given up by a click on the ground
              button(1120, INFO_COMMAND_ID) + click(1150, 400, 150),
    "frames": 1300,
    "expect": ["[ui] control panel tab -1\n", "[ui] control panel tab +1"],
}

# The bar of units at the bottom: left click selects, right click takes the
# camera there, a double click selects the unit's whole group (Ctrl+1)
UNIT_BAR = [(206 + 63 * i, 512) for i in range(3)]
FLOWS["unit_bar"] = {
    "args": ["-mission", "mc2_01"],
    "env": {"MC2_TRACK_UNITS": "1"},
    "script": ["1 move 300 200"] + click(600, *UNIT_BAR[0]) + ["630 keydown Left Shift"] + click(640, *UNIT_BAR[1]) +
              ["660 keyup Left Shift"] + key(670, "1", ["Left Ctrl"]) +
              click(700, *UNIT_BAR[2]) + click(740, *UNIT_BAR[2], "right") + click(800, *UNIT_BAR[0]) + ["804 click left"] +
              click(900, 330, 280),
    "frames": 1100,
    "check": all_of(ordered(0, 2), ordered(1, 2), never_ordered(2, 2)),   # _MOVETO_POINT
    "expect": ["[ui] camera to Longshot"],
}

# Ctrl+F2..F5 save camera views, F2/F3 go back to them; arrows with and
# without Shift
FLOWS["camera_keys"] = {
    "args": ["-mission", "mc2_01"],
    "script": ["1 move 300 200"] +
              key(620, "F3", ["Left Ctrl"]) + key(640, "F2", ["Left Ctrl"]) +
              key(660, "F4", ["Left Ctrl"]) + key(680, "F5", ["Left Ctrl"]) +
              ["700 keydown Down", "720 keyup Down", "730 keydown Right", "750 keyup Right",
               "760 keydown Left Shift", "762 keydown Right", "790 keyup Right",
               "800 keydown Down", "830 keyup Down", "832 keyup Left Shift"] +
              key(900, "F3") + key(1000, "F2") +
              ["%d wheel %d" % (1050 + 10 * i, 1 if i < 5 else -1) for i in range(12)],
    "frames": 1200,
}


def called_shots_check(text):
    """The lance aimed at the head (0), an arm (4) and a leg (6), at medium
    (1) and short (0) range, saving ammo (type 3) and without pursuit."""
    rows = [r for unit in tracks(text).values() for r in unit if r["team"] == 0 and r["order"] == 16]
    problems = []
    for name, values in (("aim", (0, 4, 6)), ("range", (0, 1)), ("type", (1, 3)), ("pursue", (0, 1))):
        got = sorted({int(r[name]) for r in rows})
        problems += ["no attack order with %s %d, only %s" % (name, v, got) for v in values if v not in got]
    return problems


# Enemies attack the lance: the attack keys, each with a click on an enemy
FLOWS["called_shots"] = {
    "args": ["-mission", "mc2_17"],
    "prefs": RIGHT_BUTTON,
    "env": {"MC2_TRACK_UNITS": "0.2"},
    "script": ["1 move 300 200", "100 key Escape"] + key(400, "E") +
              sum((["%d point enemy" % f, "%d keydown %s" % (f + 10, k), "%d point enemy" % (f + 22),
                    "%d click right" % (f + 24), "%d keyup %s" % (f + 30, k)]
                   for f, k in ((700, "Keypad 5"), (760, "Keypad 8"), (820, "Keypad 2"),
                                (880, "M"), (940, "S"), (1000, "A"), (1060, "C"))), []),
    "frames": 1300,
    "check": called_shots_check,
}

# The lance captures a building (a primary objective of mc2_02)
FLOWS["capture_building"] = {
    "args": ["-mission", "mc2_02"],
    "prefs": RIGHT_BUTTON,
    "env": {"MC2_TRACK_UNITS": "1"},
    "script": ["1 move 300 200"] + key(300, "E") + click(360, 620, 30, "right"),
    "frames": 1300,
    "check": orders_seen(21),   # TACTICAL_ORDER_CAPTURE
}


def repaired(text):
    """Unit 0, damaged to 121 armor of 139, got the repair order and is whole again."""
    rows = tracks(text).get(0, [])
    after = [r["armor"] for r in rows if r["time"] > max([q["time"] for q in rows if q["order"] == 23] or [1e9])]
    low = min([r["armor"] for r in rows] or [0])
    return [] if after and after[-1] > low else ["not repaired: lowest armor %.0f, after the bay %s" % (low, after[-1:])]


# A damaged 'Mech captures a repair bay, then is sent into it
FLOWS["repair_bay"] = {
    "args": ["-mission", "mc2_06"],
    "env": {"MC2_TRACK_UNITS": "1"},
    "script": ["1 move 300 200", "300 point unit 0"] + key(312, "6", ["Left Alt"]) + key(330, "6", ["Left Alt"]) +
              ["360 click left"] + click(400, 71, 574) + click(460, 470, 290) + click(2600, 470, 290),
    "frames": 3800,
    "check": all_of(ordered(0, 21), ordered(0, 23), repaired),   # _CAPTURE, _GETFIXED
}


def logistics_steps(*want):
    """The [logistics] lines (stored, deployed, with a pilot) in order."""
    def check(text):
        got = [tuple(int(n) for n in m) for m in
               re.findall(r"'mechs: (\d+) stored, (\d+) deployed, (\d+) with a pilot", text)]
        return [] if got == list(want) else ["'Mechs stored, deployed, piloted: %s (expected %s)" % (got, list(want))]
    return check


# Between two missions of a campaign: save under a name of one's own from the
# System menu, save again over it, leave without the autosave, load it
FLOWS["campaign_save"] = {
    "args": [],
    "seed_from": "campaign",
    "script": menu(600, "load") + button(710, LOAD_ACCEPT_ID) + button(910, NEXT_ID) +
              button(1110, SYSTEM_BUTTON_ID) + button(1210, SYSTEM_MENU_IDS["save"]) + ["1300 buttons", "1301 key End"] +
              ["%d key Backspace" % (1305 + 3 * i) for i in range(20)] +
              ["%d key %s" % (1370 + 5 * i, k) for i, k in enumerate("ALPHA")] +
              button(1420, LOAD_ACCEPT_ID) + button(1550, NEXT_ID) +                 # saved: on to the 'Mech bay
              button(1700, SYSTEM_BUTTON_ID) + button(1800, SYSTEM_MENU_IDS["save"]) +
              click(1900, 200, 252) + button(1950, LOAD_ACCEPT_ID) + click(2050, 498, 398) +   # over a save: Yes
              button(2200, SYSTEM_BUTTON_ID) + button(2300, SYSTEM_MENU_IDS["save"]) +
              ["2400 key Escape"] + button(2500, SYSTEM_MENU_IDS["main"]) +          # cancelled: the menu again
              button(2600, 8) + menu(2900, "load") + click(3020, 200, 263) + button(3080, LOAD_ACCEPT_ID),
    "frames": 3300,
    "expect": ["campaign saved: alpha\n", "campaign saved: After_Mission_mc2_01\n"],
    "expect_in_files": {"savegame/alpha.fit": "MissionName"},
    "absent_files": ["savegame/Autosave.fit"],
}
# Between two missions of a campaign: take a weapon out in the 'Mech lab, save
# the variant under a new name, and leave with a save that holds it
FLOWS["campaign_variant"] = {
    "args": [],
    "seed_from": "campaign",
    "script": menu(600, "load") + button(710, LOAD_ACCEPT_ID) + button(910, NEXT_ID) +
              button(1110, NEXT_ID) + button(1310, MODIFY_MECH_ID) + button(1500, 53) +      # Remove
              button(1600, NEXT_ID) + ["1750 buttons"] +
              ["%d key %s" % (1760 + 5 * i, k) for i, k in enumerate("GOLF")] +
              click(1800, 553, 437) + button(1950, MODIFY_MECH_ID) + click(2100, 169, 99) +   # the variant list
              ["2150 key Escape"] + button(2200, 51) +
              button(2300, SYSTEM_BUTTON_ID) + button(2400, SYSTEM_MENU_IDS["main"]) +
              button(2500, LEAVE_DIALOG_YES_ID),
    "frames": 2700,
    "expect_in_files": {"savegame/Autosave.fit": 'Variant = "golf"'},
}
# Another resolution chosen between two missions: the second one builds its
# unit bar pictures for the new size
FLOWS["resolution_between"] = {
    "args": [],
    "seed_from": "campaign",
    "script": menu(600, "load") + button(710, LOAD_ACCEPT_ID) + button(910, NEXT_ID) +
              button(1110, NEXT_ID) + button(1310, NEXT_ID) + button(1510, NEXT_ID) + combo(1900, "L") +
              button(2150, SYSTEM_BUTTON_ID) + button(2250, 95) + click(2380, 374, 361) + click(2470, 180, 380) +
              button(2550, OPTIONS_ACCEPT_ID) + click(2750, 816, 797) +      # its notice, at the new size
              button(2850, SYSTEM_MENU_IDS["close"]) + button(2950, NEXT_ID) + button(3100, NEXT_ID) + button(3250, NEXT_ID),
    "frames": 3700,
    "expect_cfg": {"ResolutionX": "1600", "ResolutionY": "1200"},
}
# Losing a mission goes back to its briefing, and from there on to the drop;
# on the way the mech lab is left by Accept with nothing changed
FLOWS["mission_lost"] = {
    "args": [],
    "seed_from": "campaign",
    "script": menu(600, "load") + button(710, LOAD_ACCEPT_ID) + button(910, NEXT_ID) +
              button(1110, NEXT_ID) + button(1310, NEXT_ID) + button(1510, NEXT_ID) + combo(1900, "L") +
              button(2150, NEXT_ID) + button(2300, MODIFY_MECH_ID) + button(2500, NEXT_ID) +
              button(2700, NEXT_ID) + button(2850, NEXT_ID) + button(3000, INFO_COMMAND_ID),
    "frames": 3050,
}

# Buying, selling, deploying and giving pilots, each by dragging and by the
# buttons, and each taken back
FLOWS["trade_and_drag"] = {
    "args": [],
    "seed_from": "campaign",
    "script": menu(600, "solo") + click(710, 720, 560) + button(1010, NEXT_ID) + button(1200, 54) +
              drag(1400, 600, 180, 160, 220) + drag(1480, 160, 105, 600, 240) +           # buy, sell
              button(1560, 52) + click(1620, 160, 105) + button(1660, 53) +
              button(1720, 52) + button(1780, NEXT_ID) +
              drag(1960, 640, 105, 60, 115) + drag(2040, 60, 115, 640, 200) +             # deploy, take back
              button(2120, 52) + button(2180, 53) + button(2240, 52) + button(2300, NEXT_ID) +
              drag(2480, 640, 140, 70, 125) + drag(2560, 70, 125, 640, 260) +             # pilot in, pilot out
              button(2640, 62) + button(2700, 63) + button(2760, 62) + button(2820, NEXT_ID),
    "frames": 3000,
    "check": logistics_steps((0, 0, 0), (0, 0, 0), (1, 0, 0), (0, 0, 0), (1, 0, 0), (0, 0, 0), (1, 0, 0),
                             (0, 1, 0), (1, 0, 0), (0, 1, 0), (1, 0, 0), (0, 1, 0),
                             (0, 1, 1), (0, 1, 0), (0, 1, 1), (0, 1, 0), (0, 1, 1)),
}

# Two enemy 'Mechs disabled (debug keys: the lance teleports next to each),
# so the salvage list has both: take the first one, it costs C-Bills
FLOWS["salvage_list"] = {
    "args": [],
    "seed_from": "campaign",
    "script": menu(600, "load") + button(710, LOAD_ACCEPT_ID) + button(910, NEXT_ID) +
              button(1110, NEXT_ID) + button(1310, NEXT_ID) + button(1510, NEXT_ID) +
              key(1900, "E") + click(1940, 73, 527) + ["1980 move 400 100"] + key(1990, "T", ["Left Alt"]) +
              ["2009 keydown Left Alt", "2010 point unit 0", "2012 keydown 0", "2015 keyup 0", "2020 keyup Left Alt"] +
              click(2040, 78, 533) + ["2060 move 400 200"] + key(2070, "T", ["Left Alt"]) +
              ["2089 keydown Left Alt", "2090 point unit 1", "2092 keydown 0", "2095 keyup 0",
               "2140 keyup Left Alt"] + combo(2200, "W") +
              button(2600, 200) + click(2810, 690, 551),
    "frames": 4300,
    "expect": ["[logistics] 'mechs: 1 stored, 3 deployed, 3 with a pilot; 53040 C-Bills"],
}

# A pilot with five wounds (test mod) is ordered to eject and dies: the
# review after the mission lists them
FLOWS["pilot_killed"] = {
    "args": ["-mods", os.path.join(REPO, "tests", "fixtures", "mods_pilot")],
    "seed_from": "campaign",
    "script": menu(600, "load") + button(710, LOAD_ACCEPT_ID) + button(910, NEXT_ID) +
              button(1110, NEXT_ID) + button(1310, NEXT_ID) + button(1510, NEXT_ID) +
              ["1900 point unit 11", "1902 keydown End", "1914 click left", "1918 keyup End"] +
              combo(2100, "W") + click(2560, 690, 551),
    "frames": 3000,
    "expect": ["[pilots] killed in action: pmwlongshot"],
}

# The only campaign mission with weather (rain from the start), with a quick
# save and load while it rains
FLOWS["rain_mission"] = {
    "args": ["-mission", "mc2_10"],
    "prefs": {"UseNonWeaponEffects": "TRUE"},
    "script": ["1 move 512 300"] + combo(500, "X") + combo(700, "Z"),
    "frames": 1000,
    "expect": ["[weather] active: rain level 3.0", "Saved game", "Loaded game"],
}

# Every condition and action of mission objectives (a mission made for it by
# test_mods.py), saved and loaded before they are met
FLOWS["objective_types"] = {
    "args": ["-mission", "mc2_16"],
    "make_mod": "objective_types",
    "script": ["1 move 512 300"] + combo(60, "X") + combo(110, "Z"),
    "frames": 900,
    "expect": ["Saved game", "Loaded game", "[objective] Destroy: done", "[objective] Capture or destroy: done",
               "[objective] Dead or fled: done", "[objective] Move: done", "[objective] Guard: done",
               "[objective] Fails: failed", "[objective] Capture a lost unit: failed",
               "[objective] Capture a lost building: failed", "[objective] All: done"],
}

# Every function mission scripts can call, with sensible and with wrong values
# (test_mods.py); a sensor strike tells that all calls are through
FLOWS["script_functions"] = {
    "args": ["-mission", "mc2_01"],
    "make_mod": "script_functions",
    "script": ["1 move 512 300"],
    "frames": 1500,
    "expect": ["[artillery] sensor strike called"],
}

# A newer release on a local server (MC2_UPDATE_URL): the main menu shows
# the notice; clicking it opens the update dialog, Later closes it
UPDATE_NOTICE = (117, 500)
# the notice shows once the update check (a thread) has answered, which under
# load can come after frame 1200: wait for its line before the click
NOTICE_SHOWN = wait(1190, "update check: version 9.9.9 is available")
DIALOG_NO_ID = 8
FLOWS["update_notice"] = {
    "args": [],
    "update_release": "9.9.9",
    "script": NOTICE_SHOWN + click(1200, *UPDATE_NOTICE) + button(1400, DIALOG_NO_ID),
    "frames": 1600,
    "expect": ["update check: version 9.9.9 is available", "[update] dialog 1 for 9.9.9",
               "[update] dialog 1: no"],
}

# The same notice in a tar.gz install: Download, the package is checked
# against SHA256SUMS.txt, Install replaces the files and would restart the
# game (MC2_TEST_NO_RELAUNCH); a campaign save is still there afterwards
DIALOG_YES_LEFT = (474, 394)


def installed_update(root):
    def read(rel):
        p = os.path.join(root, rel)
        return open(p).read() if os.path.exists(p) else None
    problems = []
    if read("update-marker.txt") != "9.9.9\n":
        problems.append("update-marker.txt not installed")
    if read("README.txt") != "new\n":
        problems.append("README.txt not replaced (%r)" % read("README.txt"))
    if read("README.txt.mc2old") != "old\n":
        problems.append("the old README.txt is not kept as README.txt.mc2old")
    return problems


FLOWS["update_install"] = {
    "args": [],
    "update_release": "9.9.9",
    "update_package": True,
    "quits": True,  # the new version starts by itself
    "script": NOTICE_SHOWN + click(1200, *UPDATE_NOTICE) + click(1400, *DIALOG_YES_LEFT) +
              click(1900, *DIALOG_YES_LEFT),
    "frames": 2400,
    "expect": ["[update] dialog 1: yes", "[update] dialog 2 for 9.9.9", "[update] dialog 2: yes",
               "update: installing", "restart: would start"],
    "expect_install": installed_update,
    # the player's saves live in the user folder: an update leaves them alone
    "seed_dir": "*/After_Mission_mc2_01.fit",
    "expect_files": ["savegame/After_Mission_mc2_01.fit"],
}

# The same update from Options > Gameplay: the button downloads it (no
# question), and back in the title menu it is offered for installing
UPDATE_BUTTON = (500, 294)
FLOWS["update_options"] = {
    "args": [],
    "update_release": "9.9.9",
    "update_package": True,
    "quits": True,
    "script": NOTICE_SHOWN + menu(1200, "options") + click(1300, 390, 144) + click(1400, *UPDATE_BUTTON) +
              button(1700, OPTIONS_CANCEL_ID) + click(1900, *DIALOG_YES_LEFT),
    "frames": 2400,
    "expect": ["[update] dialog 2 for 9.9.9", "[update] dialog 2: yes", "update: installing", "restart: would start"],
    "forbid": ["[update] dialog 1"],
    "expect_install": installed_update,
}

# A package that does not match SHA256SUMS.txt: the failure dialog, and
# nothing in the installation changes
def untouched_install(root):
    problems = []
    if os.path.exists(os.path.join(root, "update-marker.txt")):
        problems.append("update-marker.txt was installed")
    if open(os.path.join(root, "README.txt")).read() != "old\n":
        problems.append("README.txt was replaced")
    return problems


FLOWS["update_bad_package"] = {
    "args": [],
    "update_release": "9.9.9",
    "update_package": True,
    "bad_sum": True,
    "script": NOTICE_SHOWN + click(1200, *UPDATE_NOTICE) + click(1400, *DIALOG_YES_LEFT) +
              button(1900, DIALOG_NO_ID),
    "frames": 2100,
    "expect": ["[update] dialog 1: yes", "checksum does not match", "[update] dialog 3 for 9.9.9",
               "[update] dialog 3: no"],
    "forbid": ["update: installing", "restart:"],
    "expect_install": untouched_install,
}

# Saves written by released versions (tests/saves/<version>/) must keep
# loading. The quick save is a Linux x86_64 one: its layout is per platform.
SAVES = os.path.join(REPO, "tests", "saves")
FLOWS["old_campaign_save"] = {
    "args": [],
    "seed_dir": "*/After_Mission_mc2_01.fit",
    "script": menu(600, "load") + button(710, LOAD_ACCEPT_ID) + button(910, NEXT_ID),
    "frames": 1200,
    "expect": ["[save] campaign save loaded (format 10004): ", " 3 mechs, 80000 C-Bills"],
    "forbid": ["[save] save game:"],
}
FLOWS["old_quick_save"] = {
    "args": ["-mission", "mc2_01"],
    "seed_dir": "0.1.0/testgame.ims",
    "script": ["1 move 512 300"] + combo(300, "Z"),
    "frames": 500,
    "expect": ["Loaded game"],
}
FLOWS["foreign_quick_save"] = {
    "args": ["-mission", "mc2_01"],
    "seed_dir": "0.1.0/testgame.ims",
    "foreign": True,
    "script": ["1 move 512 300"] + combo(300, "Z"),
    "frames": 500,
    "expect": ["[save] quick save", "is from another build (00.06.01.0615)"],
    "forbid": ["Loaded game"],
}
# Quick save / load shortcuts; a quick load before any save must not
# leave the mouse off (lower-casing the user directory used to make every
# save write fail)
FLOWS["quick_save"] = {
    "args": ["-mission", "mc2_01"],
    "script": ["1 move 512 300"] + combo(300, "Z") + combo(400, "X") + combo(600, "Z"),
    "frames": 700,
    "expect": ["Saved game", "Loaded game"],
}
def load_restores(text):
    """After Loaded game every unit is where it was at that second before,
    with the same team and armor ([track] lines)."""
    parts = re.split(r"^(?:Saved|Loaded) game.*$", text, flags=re.M)
    if len(parts) < 3:
        return ["no save and load"]
    before, after = [{(int(r["time"]), u): r for u, rows in tracks(p).items() for r in rows} for p in parts[1:3]]
    common = sorted({t for t, u in before} & {t for t, u in after})
    if not common:
        return ["no second of the mission seen both before and after the load"]
    problems = []
    for (t, u), r in before.items():
        if t != common[0]:
            continue
        q = after.get((t, u))
        if not q or q["armor"] != r["armor"] or abs(q["x"] - r["x"]) + abs(q["y"] - r["y"]) > 60:
            problems.append("unit %d at %d s: %s before the load, %s after" % (u, t, r, q))
    return problems[:3]


def mines_go_on(text):
    """After Loaded game the minelayer goes on with the mines it had."""
    left = [[int(n) for n in re.findall(r"\[mine\] laid at cell .*, (\d+) left", part)]
            for part in (text.partition("Saved game")[0], text.partition("Loaded game")[2])]
    if not left[0] or not left[1] or left[1][0] != left[0][-1] - 1:
        return ["mines left before the save %s, after the load %s" % (left[0][-2:], left[1][:3])]
    return []


# Saved with mines on the ground, the minelayer at work and an air strike on
# its way; after the load the strike hits, more mines are laid and they go off
FLOWS["save_in_action"] = {
    "args": ["-mission", "mc2_01"],
    "env": {"MC2_TRACK_UNITS": "1"},
    "script": ["1 move 300 200"] + click(600, 78, 405) + click(660, 64, 510) + click(700, 250, 330) +
              wait(720, "[support] vehicle 120 arrived") +
              click(1160, 250, 330) + key(1200, "V") + click(1230, 200, 150) +
              click(1500, 24, 458) + click(1550, 480, 330) + combo(1600, "X") + combo(1680, "Z") +
              point_click(2000, "unit 1") + click(2060, 180, 260),
    "frames": 2900,
    "check": all_of(load_restores, mines_go_on, armor_drops(1, 5)),
}


def arrives_on_time(text):
    """The vehicle comes at the same second of the mission in both runs, the
    one that saved and the one after the load ([track] lines tell the time)."""
    seconds, now = [], 0
    for line in text.splitlines():
        if line.startswith("[track] "):
            now = float(line.split()[1])
        elif line.startswith("[support] vehicle 120 arrived"):
            seconds.append(now)
    if len(seconds) != 2 or abs(seconds[0] - seconds[1]) > 1:
        return ["the vehicle arrived at %s s, expected twice the same" % seconds]
    return []


# Quick Save while the transport is still on its way in, Quick Load after it
# dropped the minelayer: it goes on from where it was at the save
FLOWS["save_transport"] = {
    "args": ["-mission", "mc2_01"],
    "env": {"MC2_TRACK_UNITS": "1"},
    "script": ["1 move 300 200"] + click(600, 78, 405) + click(660, 64, 510) + click(700, 250, 330) +
              combo(800, "X") + combo(880, "Z"),
    "frames": 1200,
    "check": all_of(load_restores, arrives_on_time),
}


def leaves_after_load(text):
    """The transport flies off once in each run and its vehicle came once."""
    before, _, after = text.partition("Loaded game")
    gone = "[support] transport of commander 0 gone"
    counts = (text.count("[support] vehicle 120 arrived"), before.count(gone), after.count(gone))
    return [] if counts == (1, 1, 1) else ["vehicles arrived, transports gone before and after the load: %s" % (counts,)]


# Quick Save after the drop, while the transport is still flying off
FLOWS["save_transport_leaving"] = {
    "args": ["-mission", "mc2_01"],
    "env": {"MC2_TRACK_UNITS": "1"},
    "script": ["1 move 300 200"] + click(600, 78, 405) + click(660, 64, 510) + click(700, 250, 330) +
              combo(930, "X") + combo(1100, "Z"),
    "frames": 1300,
    "check": all_of(load_restores, leaves_after_load),
}


# Quick Load on a map with the last of the 21 skies
FLOWS["load_sky"] = {
    "args": ["-mission", "tut_01"],
    "script": combo(600, "X") + combo(700, "Z"),
    "frames": 900,
    "expect": ["Loaded game"],
    "check": lambda text: [] if re.findall(r"\[camera\] sky (\d+)", text) == ["21", "21"] else
             ["skies %s, expected 21 before and after the load" % re.findall(r"\[camera\] sky (\d+)", text)],
}


# Quick Load on a map that borrows its ground texture from another map
FLOWS["load_borrowed_ground"] = {
    "args": ["-mission", "mc2_m02a"],
    "script": combo(200, "X") + combo(300, "Z"),
    "frames": 480,
    "expect": ["Loaded game"],
    "check": lambda text: [] if re.findall(r"\[terrain\] ground (\S+)", text) == ["mc2_m02"] * 2 else
             ["ground textures %s, expected mc2_m02 before and after the load" %
              re.findall(r"\[terrain\] ground (.*)", text)],
}


def one_gate_falls(text):
    """The strike takes the gate down once; the one after the load finds it down."""
    n = text.count("[gate] destroyed at 64 -3904")
    order = [text.find(t) for t in ("[gate] destroyed", "Saved game", "Loaded game")]
    if n != 1 or -1 in order or order != sorted(order):
        return ["the gate fell %d times, order of fall, save, load %s" % (n, order)]
    return []


# The minimap to the east gate of the player's base, an air strike on it,
# Quick Save and Load, and the same strike again
FLOWS["gate_destroyed"] = {
    "args": ["-mission", "mc2_06"],
    "script": ["1 move 300 200"] + click(530, 20, 405) + click(570, 83, 565) + button(600, 14) +
              button(640, 100) + click(680, 578, 300) + ["700 move 300 200"] +
              combo(1100, "X") + combo(1200, "Z") +
              click(1350, 83, 565) + button(1400, 14) + button(1440, 100) + click(1480, 578, 300) +
              ["1500 move 300 200"],
    "frames": 1900,
    "check": one_gate_falls,
}
# Without MC2_DEBUG_KEYS (as players run the game) the debug keys do
# nothing, as in the original's release build
FLOWS["debug_keys_off"] = {
    "args": ["-mission", "mc2_01"],
    "env": {"MC2_DEBUG_KEYS": "0"},
    "script": ["1 move 512 300"] + combo(300, "X") + combo(400, "Z") + combo(500, "W"),
    "frames": 700,
    "forbid": ["Saved game", "Loaded game", "[debug] cheat win"],
}
# Room game mode list (F13): the host opens it in the map name row, picks
# co-op (the last mode), the room loads the mode's first map (No to the
# mode's tutorial question), and LOAD MAP lists that mode's maps only
# (coop01 and the three generated M5 missions)
FLOWS["mp_mode"] = {
    "args": [],
    "env": {"MC2_NET_TEST_PORT": "0"},
    "script": host_room() + click(1300, 755, 72) + ["1340 move 755 205"] + click(1400, 755, 205) +
              click(1500, 399, 338) + click(1600, 700, 120),
    "frames": 1900,
    "expect": ["[room] mode 60155 map coop01", "[room] map list: 1 headings",
               "[gen] made gen1_e00000002_03", "[gen] made gen1_r00000002_03"],
}
# Hold-Tab match stats panel (F12): shown while Tab is held, gone on release;
# Q switches the control panel tab (it was Tab)
FLOWS["match_stats"] = {
    "args": ["-mission", "mc2_01"],
    "script": ["1 move 512 300", "750 keydown Tab", "830 keyup Tab", "900 keydown Q", "906 keyup Q"],
    "frames": 1000,
    "expect": ["[stats] panel shown", "[stats] panel hidden", "[ui] control panel tab"],
}
# Pause menu after a box selection: Quick Save, Quick Load, Options ->
# Accept, Exit -> Yes (the first click after a drag was ignored, and
# Options -> Accept crashed in a mission started with -mission)
FLOWS["pause_menu"] = {
    "args": ["-mission", "mc2_01"],
    "script": ["1 move 300 200", "600 down left", "603 move 350 250", "606 move 450 400",
               "610 up left", "700 key Escape"] +
              click(750, *PAUSE["quick_save"]) + click(850, *PAUSE["quick_load"]) +
              ["1000 key Escape"] + click(1050, *PAUSE["options"]) +
              button(1200, OPTIONS_ACCEPT_ID) + ["1300 key Escape"] +
              click(1350, *PAUSE["exit"]) + click(1450, *DIALOG_YES),
    "frames": 1700,
    "expect": ["Saved game", "Loaded game"],
    "quits": True,
}

# Options > Mods (F6): the player's mods folder holds the example mods as
# packages (both on by default, blue wins)
MODS_PACKAGES = {"mods/" + n: os.path.join(REPO, "tests", "golden", "mods", n)
                 for n in ("blue_main_menu.mc2mod", "red_main_menu.mc2mod")}


def mods_tab_checks(text):
    asked = text.count("[mods] unapplied changes: asking before leaving")
    return [] if asked == 2 else ["asked %d times before leaving (expected 2)" % asked]


FLOWS["mods_tab"] = {
    "args": [],
    "user_files": MODS_PACKAGES,
    "env": {"MC2_TEST_NO_RELAUNCH": "1"},
    "script": menu(600, "options") + button(700, OPTIONS_TAB_IDS["mods"]) +
              click(800, *MODS_ROW_BOX[0]) + button(900, OPTIONS_ACCEPT_ID) +   # asks
              click(1000, *OK_DIALOG["cancel"]) +                           # go back
              click(1100, *MODS_APPLY) + click(1200, *OK_DIALOG["cancel"]) +  # not now
              button(1300, OPTIONS_CANCEL_ID) + click(1400, *OK_DIALOG["ok"]) +  # discard
              menu(1500, "options") + button(1600, OPTIONS_TAB_IDS["mods"]) +
              click(1700, *MODS_ROW_BOX[0]) + click(1800, *MODS_ROW_BOX[0]) +  # off, on again
              button(1900, OPTIONS_ACCEPT_ID) +                                # no question
              menu(2000, "options") + button(2100, OPTIONS_TAB_IDS["mods"]) +
              click(2200, *MODS_ROW_BOX[0]) + click(2300, *MODS_APPLY) +
              click(2400, *OK_DIALOG["ok"]),                                 # restart
    "frames": 2600,
    "quits": True,
    # (the game's own mods folder adds "starter_kit=off" to the lists)
    "expect": ["[mods] back to the mods (pending: blue_main_menu=off red_main_menu=on",
               "[mods] apply: not now (pending: blue_main_menu=off red_main_menu=on",
               "[mods] changes discarded", "options: cancelled", "options: saved",
               "[mods] saved: blue_main_menu=off red_main_menu=on", "restart: would start"],
    "check": mods_tab_checks,
    "expect_text": {"mods.cfg": "blue_main_menu = off"},
}

# Mod text (F7): tests/fixtures/mods/menu_text changes the main menu EXIT button
# in English and Traditional Chinese; each language shows its own version,
# and the mod's bad entry is skipped with a report. Without the mod the
# original text is back.
MENU_TEXT_MOD = os.path.join(REPO, "tests", "fixtures", "mods")
FLOWS["mod_text"] = {
    "args": ["-mods", MENU_TEXT_MOD],
    "script": [],
    "frames": 800,
    "expect": ["[mods] text skipped: ", "IDS_MM_LOAD: placeholders [%d] differ from the English []"],
    "by_language": {
        "en": {"env": {"MC2_TEST_SHOW_TEXT": "LEAVE BASE"},
               "expect": ["[text] shown: LEAVE BASE"]},
        "zh-TW": {"env": {"MC2_TEST_SHOW_TEXT": "\u96e2\u958b\u57fa\u5730"},
                  "expect": ["[text] shown: \u96e2\u958b\u57fa\u5730"]},
    },
}
FLOWS["mod_text_off"] = {
    "args": [],
    "script": [],
    "frames": 800,
    "by_language": {
        "en": {"env": {"MC2_TEST_SHOW_TEXT": "EXIT"}, "expect": ["[text] shown: EXIT"]},
        "zh-TW": {"env": {"MC2_TEST_SHOW_TEXT": "\u96e2\u958b"},
                  "expect": ["[text] shown: \u96e2\u958b"]},
    },
    "forbid": ["LEAVE BASE", "\u96e2\u958b\u57fa\u5730"],
}

# The sample mod "Mod Starter Kit" (F8) ships off in <game>/mods; mods.cfg
# turns it on. Each of its six files is really opened, its text shows in
# both languages, and the mech lab shows its ER Laser damage (2.5 -> 9.9).
STARTER_KIT_ON = {"mods.cfg": "[mods]\nstarter_kit = on\n"}
STARTER_KIT_FILES = ["data/art/mcl_mm_1.tga", "data/objects/compbas.csv", "data/sound/music27.wav",
                     "data/sound/support.pak", "assets/graphics/agencyfb17.bmp",
                     "assets/graphics/agencyfb17.glyph"]
FLOWS["starter_kit"] = {
    "args": [],
    "user_text": STARTER_KIT_ON,
    "env": {"MC2_TEST_MOD_FILES": "1"},
    "script": [],
    "frames": 800,
    "expect": ["1. starter_kit 1.0.0"] +
              ["[mods] file: %s from starter_kit" % f for f in STARTER_KIT_FILES if "agencyfb17" not in f],
    "by_language": {
        # the zh-TW pack has its own fonts: the kit's font is used in English only
        "en": {"env": {"MC2_TEST_SHOW_TEXT": "ENCYCLOPEDIA (MOD)"},
               "expect": ["[text] shown: ENCYCLOPEDIA (MOD)"] +
                         ["[mods] file: %s from starter_kit" % f for f in STARTER_KIT_FILES if "agencyfb17" in f]},
        "zh-TW": {"env": {"MC2_TEST_SHOW_TEXT": "\u767e\u79d1\u5168\u66f8\uff08Mod\uff09"},
                  "expect": ["[text] shown: \u767e\u79d1\u5168\u66f8\uff08Mod\uff09"]},
    },
}
FLOWS["starter_kit_stats"] = {
    "args": [],
    "user_text": STARTER_KIT_ON,
    "script": FLOWS["mech_swap"]["script"][:-5],  # select the Atlas's ER laser
    "frames": 1800,
    # the damage bar's number, and the help line (a game text the kit changes too)
    "expect": ["[text] shown: 9.9\n"],
    "by_language": {
        "en": {"env": {"MC2_TEST_SHOW_TEXT": "=9.9|Damage:  9.9"},
               "expect": ["[text] shown: ER LASER     Damage:  9.9"]},
        "zh-TW": {"env": {"MC2_TEST_SHOW_TEXT": "=9.9|\u50b7\u5bb3\uff1a9.9"},
                  "expect": ["\u50b7\u5bb3\uff1a9.9"]},
    },
}
# Installed but off (the default): nothing of it is used
FLOWS["starter_kit_off"] = {
    "args": [],
    "env": {"MC2_TEST_MOD_FILES": "1"},
    "script": [],
    "frames": 800,
    "forbid": ["from starter_kit", "(MOD)", "\uff08Mod\uff09"],
}

FLOWS["mods_after_restart"] = {
    "args": [],
    "user_files": MODS_PACKAGES,
    "seed_from": "mods_tab",
    "seed_files": ["mods.cfg"],
    "script": [],
    "frames": 300,
    "expect": ["MODS: Load order (1 mods, last wins)", "1. red_main_menu 1.0.0"],
}

# Memory over repeated play: the game prints the allocated bytes each time
# the main menu begins (MC2_MEM_REPORT). The first rounds fill caches; from
# the second round on the amount must stay flat (leaks of 70-440 KB a round
# were fixed: load screen, tactical map, chat window, results screen...).
def memory_flat(skip=2, per_round=64 * 1024):
    def check(text):
        values = [int(l.split()[3]) for l in text.splitlines() if l.startswith("[mem] main menu:")]
        if not values:
            return ["no [mem] lines (gos_AllocatedBytes is 0 on this platform?)"]
        if len(values) < skip + 3:
            return ["only %d [mem] lines: the rounds did not all return to the main menu" % len(values)]
        grown = values[-1] - values[skip]
        rounds = len(values) - 1 - skip
        if grown > per_round * rounds:
            return ["memory grew %d bytes over the last %d rounds (%s)" % (grown, rounds, values)]
        return []
    return check


def campaign_round(t):
    """New campaign, win the first mission, results, back to the main menu."""
    return (menu(t + 600, "campaign") + button(t + 710, LOAD_ACCEPT_ID) + combo(t + 1300, "W") +
            click(t + 1700, 710, 536) + button(t + 1910, NEXT_ID) + button(t + 2110, NEXT_ID) +
            button(t + 2210, SYSTEM_BUTTON_ID) + button(t + 2310, SYSTEM_MENU_IDS["main"]) +
            button(t + 2420, LEAVE_DIALOG_YES_ID))


def room_round(t):
    """Host a LAN room, then System > Back to main menu > Yes."""
    return (host_room(t + 600) + button(t + 1300, SYSTEM_BUTTON_ID) +
            button(t + 1400, SYSTEM_MENU_IDS["main"]) + button(t + 1500, LEAVE_DIALOG_YES_ID))


# The memory flows run on the GL renderer only: SDL's Vulkan backend grows its
# descriptor-set pools for a while (a driver cache, not a game leak).
FLOWS["memory_missions"] = {
    "renderers": ["gl"],
    "args": [],
    "env": {"MC2_MEM_REPORT": "1"},
    "script": sum((campaign_round(i * 2000) for i in range(5)), []),
    "frames": 5 * 2000 + 800,
    "check": memory_flat(),
}
FLOWS["memory_rooms"] = {
    "renderers": ["gl"],
    "args": [],
    "env": {"MC2_MEM_REPORT": "1", "MC2_NET_TEST_PORT": "0"},
    "script": sum((room_round(i * 1100) for i in range(6)), []),
    "frames": 6 * 1100 + 800,
    "check": memory_flat(),
}

# --language <code> plays every flow in that language pack (other fonts,
# wider text, the localized resource strings): run_e2e.py does that with
# one renderer, so each flow runs once in English and once translated.
# Needs the pack in the game directory (scripts/build_language_pack.py).

# a misspelt key in a script would silently test nothing
FORBIDDEN = ["STOP: ", "FATAL", "ASSERT:", "VERIFY:", "MSGBOX:", "Segmentation",
             "input script: unknown key"] + list(L10N_ERRORS) + list(SCRIPT_ERRORS) + list(SANITIZER_ERRORS)


def print_thumbnails(work):
    """Small JPEGs of some captures as base64 lines, for CI runs whose
    artifacts cannot be downloaded (decode: base64 -d > x.jpg)."""
    try:
        import base64, io
        from PIL import Image
    except ImportError:
        return
    caps = sorted(f for f in os.listdir(work) if f.startswith("capture_"))
    for name in caps[::2] + caps[-1:]:
        img = Image.open(os.path.join(work, name)).convert("RGB").resize((240, 180))
        buf = io.BytesIO()
        img.save(buf, "JPEG", quality=60)
        print("THUMB %s %s" % (name, base64.b64encode(buf.getvalue()).decode()), flush=True)


def check_cfg(path, expected):
    values = {}
    if os.path.exists(path):
        for line in open(path, encoding="utf-8", errors="replace"):
            parts = line.split("=", 1)
            if len(parts) == 2 and len(parts[0].split()) == 2:
                values[parts[0].split()[1]] = parts[1].strip().strip('"')
    return ["options.cfg has %s = %s, not %s" % (k, values.get(k), v)
            for k, v in expected.items() if values.get(k) != v]


def release_server(version, files=None):
    """A local stand-in for GitHub's latest-release answer. files: asset
    name -> bytes, listed in the release and served at /<name>."""
    files = files or {}
    server = ThreadingHTTPServer(("127.0.0.1", 0), None)
    base = "http://127.0.0.1:%d/" % server.server_address[1]
    assets = ", ".join('{"name": "%s", "browser_download_url": "%s%s", "size": %d}' % (n, base, n, len(b))
                       for n, b in files.items())
    body = ('{"tag_name": "v%s", "name": "MechCommander 2 %s", "draft": false, '
            '"prerelease": false, "html_url": "https://example.invalid/v%s", '
            '"assets": [%s], "body": "test"}' % (version, version, version, assets)).encode()

    class Handler(BaseHTTPRequestHandler):
        def do_GET(self):
            data = files.get(self.path.lstrip("/"), body)
            self.send_response(200)
            self.send_header("Content-Type", "application/json" if data is body else "application/octet-stream")
            self.send_header("Content-Length", str(len(data)))
            self.end_headers()
            self.wfile.write(data)

        def log_message(self, *args):
            pass

    server.RequestHandlerClass = Handler
    threading.Thread(target=server.serve_forever, daemon=True).start()
    return server


def tarball_install(work, game_dir, version, bad_sum=False):
    """The Linux tar.gz layout (<root>/mc2, usr/bin/mc2, usr/share/
    mechcommander2) around this game, and an update package for it: a new
    file, and README.txt replaced (the old one is kept as .mc2old)."""
    root = os.path.join(work, "install")
    bindir = os.path.join(root, "usr", "bin")
    os.makedirs(bindir)
    os.makedirs(os.path.join(root, "usr", "share"))
    os.symlink(game_dir, os.path.join(root, "usr", "share", "mechcommander2"))
    for name, src in (("mc2", "mc2"), ("libmc2res.so", "libmc2res.so")):
        try:
            os.link(os.path.join(game_dir, src), os.path.join(bindir, name))
        except OSError:
            shutil.copy2(os.path.join(game_dir, src), os.path.join(bindir, name))
    with open(os.path.join(root, "mc2"), "w") as f:
        f.write("#!/bin/sh\n")
    with open(os.path.join(root, "README.txt"), "w") as f:
        f.write("old\n")
    top = "MechCommander2-%s-linux-x86_64" % version
    buf = io.BytesIO()
    with tarfile.open(fileobj=buf, mode="w:gz") as tar:
        for rel, text in (("README.txt", b"new\n"), ("update-marker.txt", b"9.9.9\n")):
            info = tarfile.TarInfo(top + "/" + rel)
            info.size = len(text)
            info.mode = 0o644
            tar.addfile(info, io.BytesIO(text))
    package = buf.getvalue()
    digest = hashlib.sha256(package + (b"x" if bad_sum else b"")).hexdigest()
    sums = ("%s  %s.tar.gz\n" % (digest, top)).encode()
    return root, {top + ".tar.gz": package, "SHA256SUMS.txt": sums}


def run_flow(name, flow, game_dir, out, renderer, display, timeout, fixed_args=FAST_ARGS,
             language=None, capture_every=300):
    work = os.path.join(out, name)
    shutil.rmtree(work, ignore_errors=True)
    user_dir = os.path.join(work, "User Data", "MechCommander2")
    os.makedirs(user_dir)
    for cfg in ("options.cfg", "orgprefs.cfg"):
        shutil.copy(os.path.join(game_dir, "minprefs.cfg"), os.path.join(user_dir, cfg))
    prefs = dict(flow.get("prefs", {}))
    if language:
        # pilots talk with their picture or video: the lookup by name runs
        prefs.setdefault("PilotVideos", "true")
    for key, value in prefs.items():
        # "b UseNonWeaponEffects = false" -> value; the game reads options.cfg
        path = os.path.join(user_dir, "options.cfg")
        lines = open(path, errors="replace").read().splitlines()
        lines = [l.split("=")[0] + "= " + value if l.split("=")[0].split()[-1:] == [key] else l
                 for l in lines]
        open(path, "w").write("\n".join(lines) + "\n")
    if flow.get("cfg_lines"):
        # options.cfg lines minprefs.cfg lacks, e.g. "l ResolutionX = 1600"
        path = os.path.join(user_dir, "options.cfg")
        text = open(path, errors="replace").read()
        text = text.replace("[MechCommander2]\n", "[MechCommander2]\n" + "\n".join(flow["cfg_lines"]) + "\n", 1)
        open(path, "w").write(text)
    for rel, src in flow.get("user_files", {}).items():
        dest = os.path.join(user_dir, rel)
        os.makedirs(os.path.dirname(dest), exist_ok=True)
        shutil.copy(src, dest)
    for rel, content in flow.get("user_text", {}).items():
        with open(os.path.join(user_dir, rel), "w") as f:
            f.write(content)
    for rel in flow.get("seed_files", []):
        src = os.path.join(out, flow["seed_from"], "User Data", "MechCommander2", rel)
        if not os.path.exists(src):
            return ["needs %s of flow %r (run it first)" % (rel, flow["seed_from"])]
        shutil.copy(src, os.path.join(user_dir, rel))
    if "seed_from" in flow and "seed_files" not in flow:
        saves = os.path.join(out, flow["seed_from"], "User Data", "MechCommander2", "savegame")
        if not os.path.isdir(saves):
            return ["needs the saves of flow %r (run it first)" % flow["seed_from"]]
        shutil.copytree(saves, os.path.join(user_dir, "savegame"))
    if "seed_dir" in flow:
        dest = os.path.join(user_dir, "savegame")
        os.makedirs(dest, exist_ok=True)
        found = sorted(glob.glob(os.path.join(SAVES, flow["seed_dir"])))
        if not found:
            return ["no saves match tests/saves/%s" % flow["seed_dir"]]
        for src in found:
            shutil.copy(src, dest)
        if flow.get("foreign"):
            # another build's stamp (same length, so the packet table stays)
            path = os.path.join(dest, "testgame.ims")
            data = open(path, "rb").read()
            old = b"00.06.01.0614\0"
            if data.count(old) != 1:
                return ["%s has no single version stamp" % path]
            data = data.replace(old, b"00.06.01.0615\0")
            open(path, "wb").write(data)
    args = list(flow["args"])
    if "make_mod" in flow:
        mods = os.path.join(work, "mods")
        test_mods.write_mod(flow["make_mod"], mods, game_dir)
        args += ["-mods", mods]
    script = os.path.join(work, "input.txt")
    with open(script, "w") as f:
        f.write("\n".join(flow["script"]) + "\n")
    frames = flow["frames"]
    # a capture every few hundred frames shows where a flow went wrong (each
    # one is drawn and encoded: at every 100 frames they were a third of the
    # time); the last one shows the run got to the end
    captures = sorted(set(range(capture_every, frames + 1, capture_every)) | {frames})
    per_language = flow.get("by_language", {}).get(language or "en", {})
    # MC2_DEBUG_KEYS: the original's debug keys (quick save, damage) that
    # flows use; players do not have them
    env = dict(os.environ, DISPLAY=display, SDL_AUDIODRIVER="dummy", MC2_NO_DIALOGS="1",
               MC2_NO_MOVIES="1", MC2_USER_DIR=user_dir, MC2_DEBUG_KEYS="1")
    env.update(flow.get("env", {}))
    env.update(per_language.get("env", {}))
    if env.get("MC2_REPORT_DIR") == "work":
        # bug report bundles in the flow's folder, not on the desktop
        env["MC2_REPORT_DIR"] = os.path.join(work, "reports")
    if env.get("MC2_NET_TEST_PORT") == "0":
        # rooms of flows running at the same time must not share a port
        # (net tests use 28000-32000, screenshots 32000-36000)
        env["MC2_NET_TEST_PORT"] = str(random.randrange(24000, 28000, 2))
    expect = list(flow.get("expect", [])) + list(per_language.get("expect", []))
    if language:
        if not os.path.exists(os.path.join(game_dir, "localization", language, "strings.tsv")):
            return ["no %s language pack in the game directory (scripts/build_language_pack.py)" % language]
        env["MC2_LANGUAGE"] = language
        env["MC2_L10N_MARK"] = "1"  # untranslated text counts as translated
        expect.append("language: " + language)
    exe = os.path.join(game_dir, "mc2")
    package_files = None
    if flow.get("update_package"):
        install, package_files = tarball_install(work, game_dir, flow["update_release"],
                                                 flow.get("bad_sum", False))
        exe = os.path.join(install, "usr", "bin", "mc2")
        env["MC2_TEST_NO_RELAUNCH"] = "1"
    cmd = ([exe] + args + fixed_args +
           ["-renderer", renderer, "-input-script", script, "-exit-after", str(frames),
            "-capture-frames", ",".join(map(str, captures)), "-capture-dir", work])
    server = None
    if "update_release" in flow:
        server = release_server(flow["update_release"], package_files)
        env.pop("MC2_NO_UPDATE_CHECK", None)
        env["MC2_UPDATE_URL"] = "http://127.0.0.1:%d/latest" % server.server_address[1]
    log_path = os.path.join(work, "game.log")
    with open(log_path, "w") as log:
        try:
            status = subprocess.call(cmd, cwd=game_dir, env=env, stdout=log,
                                     stderr=subprocess.STDOUT, timeout=timeout)
        except subprocess.TimeoutExpired:
            status = "timeout (the game hung)"
    if server:
        server.shutdown()
    text = open(log_path, errors="replace").read()
    problems = []
    if status != 0:
        problems.append("exit status %s" % status)
    last = os.path.exists(os.path.join(work, "capture_%06d.png" % frames))
    if flow.get("quits"):
        if last:
            problems.append("still running at frame %d (should have quit)" % frames)
    elif not last:
        problems.append("no capture of frame %d" % frames)
    problems += ["log lacks %r" % e for e in expect if e not in text]
    problems += ["log has %r" % b for b in FORBIDDEN if b in text]
    if "check" in flow:
        problems += flow["check"](text)
    if "after" in flow:
        # a second run of the game, after the flow (with its user folder)
        problems += flow["after"](exe, game_dir, env)
    problems += ["log has %r" % b for b in list(flow.get("forbid", [])) + list(per_language.get("forbid", []))
                 if b in text]
    for f in flow.get("expect_files", []):
        if not os.path.exists(os.path.join(user_dir, f)):
            where = os.path.dirname(os.path.join(user_dir, f))
            found = sorted(os.listdir(where)) if os.path.isdir(where) else "no folder"
            problems.append("no %s (found: %s)" % (f, found))
    for f, want in flow.get("expect_in_files", {}).items():
        path = os.path.join(user_dir, f)
        if not os.path.exists(path) or want not in open(path, encoding="latin-1").read():
            problems.append("no %r in %s" % (want, f))
    problems += ["%s is still there" % f for f in flow.get("absent_files", [])
                 if os.path.exists(os.path.join(user_dir, f))]
    # Every run keeps a copy of its output in <user dir>/logs
    logs = glob.glob(os.path.join(user_dir, "logs", "mc2-*.log"))
    if len(logs) != 1:
        problems.append("expected one log in logs/, found %d" % len(logs))
    elif "MechCommander 2" not in open(logs[0], errors="replace").read():
        problems.append("%s lacks the start line" % logs[0])
    if problems and os.path.exists(log_path):
        with open(log_path, errors="replace") as fh:
            problems += [l.strip() for l in fh if l.startswith(("[designs]", "[input]", "Display "))]
    if problems and os.environ.get("GITHUB_ACTIONS"):
        print_thumbnails(work)
    if "expect_install" in flow:
        problems += flow["expect_install"](os.path.join(work, "install"))
    if "expect_cfg" in flow:
        problems += check_cfg(os.path.join(user_dir, "options.cfg"), flow["expect_cfg"])
    for rel, want in flow.get("expect_text", {}).items():
        path = os.path.join(user_dir, rel)
        got = open(path, errors="replace").read() if os.path.exists(path) else None
        if got is None or want not in got:
            problems.append("%s lacks %r (%s)" % (rel, want, "missing" if got is None else got.strip()))
    return problems


def part_of(names, index, count):
    """The index-th of count parts of the flows. Flows that go on from one
    another (seed_from) stay together; chains go round in order of length."""
    chains = OrderedDict()
    for n in names:
        root = n
        while FLOWS[root].get("seed_from") in names:
            root = FLOWS[root]["seed_from"]
        chains.setdefault(root, []).append(n)
    parts = [[] for _ in range(count)]
    for chain in sorted(chains.values(), key=lambda c: -sum(FLOWS[n]["frames"] for n in c)):
        min(parts, key=lambda p: sum(FLOWS[n]["frames"] for n in p)).extend(chain)
    return parts[index - 1]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("game_dir")
    ap.add_argument("--renderer", default="gl")
    ap.add_argument("--out", default=None, help="logs and captures (default: temporary)")
    ap.add_argument("--timeout", type=int, default=300, help="seconds per flow")
    ap.add_argument("--only", help="comma separated flow names")
    ap.add_argument("--part", default="1/1", help="I/N: the I-th of N parts of the flows")
    ap.add_argument("--jobs", type=int, default=os.cpu_count() or 2, help="flows at a time")
    ap.add_argument("--draw-every-frame", action="store_true",
                    help="draw the frames that are not captured too (slower)")
    ap.add_argument("--capture-every", type=int, default=300,
                    help="frames between captures (100 to see a failure closely)")
    ap.add_argument("--language", help="play every flow in this language pack (zh-TW, ...)")
    args = ap.parse_args()

    game_dir = os.path.abspath(args.game_dir)
    out = os.path.abspath(args.out or tempfile.mkdtemp(prefix="mc2flows"))
    os.makedirs(out, exist_ok=True)
    names = args.only.split(",") if args.only else list(FLOWS)
    unknown = [n for n in names if n not in FLOWS]
    if unknown:
        sys.exit("unknown flows: %s (known: %s)" % (", ".join(unknown), ", ".join(FLOWS)))
    names = [n for n in names if args.renderer in FLOWS[n].get("renderers", [args.renderer])]
    names = part_of(names, *(int(x) for x in args.part.split("/")))
    fixed_args = FIXED_ARGS if args.draw_every_frame else FAST_ARGS
    # room for big_window_text's 1600x1200 window (others are 800x600)
    xvfb, display = start_xvfb("1600x1200")
    failed = []
    done = {n: threading.Event() for n in FLOWS}
    lock = threading.Lock()

    def job(name):
        flow = FLOWS[name]
        began = time.time()
        try:
            dep = flow.get("seed_from")
            if dep in names:
                done[dep].wait()
            began = time.time()
            problems = run_flow(name, flow, game_dir, out, args.renderer, display,
                                args.timeout, fixed_args, args.language, args.capture_every)
        except Exception as e:  # report, never leave a dependant waiting
            problems = ["test script error: %r" % e]
        finally:
            done[name].set()
        with lock:
            print("%-18s %-4s %3.0fs%s" % (name, "ok" if not problems else "FAIL", time.time() - began,
                                          "" if not problems else ": " + "; ".join(problems)),
                  flush=True)
            if problems:
                failed.append(name)

    try:
        # flows others depend on first, so their dependants are not left waiting
        order = sorted(names, key=lambda n: 0 if any(FLOWS[m].get("seed_from") == n for m in names)
                       else 1 if "seed_from" not in FLOWS[n] else 2)
        with ThreadPoolExecutor(max_workers=max(1, args.jobs)) as pool:
            list(pool.map(job, order))
    finally:
        xvfb.kill()
    print("logs and captures in", out)
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
