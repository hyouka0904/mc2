#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Test mods made from the game's own files (used by run_flow_tests.py).

    test_mods.py script_functions|objective_types <mods dir> <game dir>

script_functions: scripts that call every function mission scripts can call.
The functions and their parameter types are read from the ABLi_addFunction
table of code/ablmc2.cpp, so a new function is tested without a change here.
Mission mc2_01's own script and one pilot's script are replaced: each update
makes one call, each function is called with several sets of values (its own
unit, an enemy, a building, nothing, numbers out of range), and the mission is
won once both scripts are through. Functions that end the caller (removed,
ejected, withdrawn) come last.

objective_types: mission mc2_16 with objectives of every condition and action
the game knows (the original missions use 16 of them); its script does to the
units and buildings what the conditions wait for, so the mission is won when
every condition and action works."""

import os
import re
import subprocess
import sys
import tempfile

from check_script_functions import BY_REFERENCE

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PILOT = "mc2_01_pat2"          # a script of mc2_01 that one enemy unit has
DONE = 40                      # global value that counts the scripts that are through

# Calls that would end the mission or the test itself
SKIP = {"setglobalvalue", "getmissionstatus"}
# Only a pilot's script may call these; a mission's script has no pilot
PILOT_ONLY = re.compile(
    r"execSelect(Warrior|Contact)|execGet(Id|Contact|Challenger|AlarmTriggers|FireRanges|Attacker|TimeWithoutOrders|"
    r"LastScan|WeaponsStatus|PilotState|NextPilotEvent|UnitMates|TacOrder|LastTacOrder|IntegerMemory|RealMemory)|"
    r"execIsContact|execOrder|execSet(Target|Challenger|IntegerMemory|RealMemory|AttackRadius|PilotState|MoveArea|"
    r"WillHelp|GoalPlanning|Eject|KeepMoving|Invulnerable)|execHasMove|execSortWeapons|execRequest|execClearTacOrder|"
    r"execGetEnemyCount|execGetWeapon|execGetVisualRange|execGetSensorsWorking")
LAST = ("setobjectactive", "coreeject", "orderwithdraw", "objectremove", "objectsuicide")

# Values the game reports as script errors ("STOP"): a building only, a real hit location
FIXED = {("objectchangesides", 0): "building", ("damageobject", 4): "0"}

# value sets: integers, reals. 0: the caller
INTS = ["me", "enemy", "building", "0", "1", "-1", "3", "9999"]
REALS = ["1.0", "0.0", "500.0", "-1.0"]


def functions():
    text = open(os.path.join(REPO, "code", "ablmc2.cpp"), encoding="latin-1").read()
    found = re.findall(r'ABLi_addFunction\("(\w+)", (true|false), (NULL|"[^"]*"), (NULL|"\w"), (\w+)\);', text)
    out = []
    for name, order, params, result, handler in found:
        out.append((name, order == "true", params.strip('"') if params != "NULL" else "",
                    None if result == "NULL" else result.strip('"'), handler))
    if len(out) < 200:
        sys.exit("test_mods.py: found only %d script functions" % len(out))
    return out


def calls(pilot):
    first, last = [], []
    for name, order, params, result, handler in functions():
        if name in SKIP or (not pilot and (order or PILOT_ONLY.match(handler))):
            continue
        variants = []
        for v in range(8 if "i" in params or "*" in params else 1):
            args, n = [], 0
            for at, p in enumerate(params):
                if (name, at) in FIXED:
                    args.append(FIXED[name, at])
                elif (name, p) in BY_REFERENCE:
                    args.append({"i": "x", "r": "r"}[p])
                elif p in "i*?":
                    # the first number is mostly an object, a later one a small number
                    # and with an array the length of what may be written to it
                    small = "I" in params and (n or args)
                    args.append(INTS[v] if n == 0 and not small else
                                INTS[(v + 3 + n) % 8] if v % 2 and not small else str((v + n) % 4))
                    n += 1
                elif p == "r":
                    args.append(REALS[(v + n) % 4])
                    n += 1
                elif p == "b":
                    args.append("TRUE" if v % 2 else "FALSE")
                else:
                    args.append({"I": "objs" if name == "getobjects" else "ints", "R": "reals", "C": '"none"'}[p])
            call = name + ("(%s)" % ", ".join(args) if args else "")
            if result:
                call = {"i": "x", "r": "r", "b": "b"}[result] + " = " + call
            if call not in variants:
                variants.append(call)
        (last if name in LAST else first).extend(variants)
        if name.startswith("select"):       # the calls after it are about the unit
            own = {"selectobject": "me", "selectwarrior": "pilot", "selectcontact": None}[name]
            if own:
                first.append("x = %s(%s)" % (name, own))
    if not pilot:   # what a tutorial points at: a map marker, the resource points, the unit bar, a button
        for what in ("-1, FALSE, FALSE", "21185, FALSE, FALSE", "31798, FALSE, FALSE", "5, TRUE, TRUE"):
            first += ["b = animationcallout(%s, 0.1, 1)" % what] * 25      # one a frame: the last must be over
    if pilot:   # some calls again, about a building
        first += ["x = selectobject(building)"] + [c for c in first if re.search(r"= (get|is|has|set)", c)] + \
                 ["x = selectobject(me)"]
    return first + last


# What the scripts of mc2_01's other pilots share with the mission's own script
SHARED = "PlayerForceDead ClanForceDead patrol1_triggered patrol2_triggered patrol3_triggered Starslayer_Trigger " \
         "Bandits_Equipped_Trigger HangarAttacked AttackMusicTrigger1 AttackMusicTrigger2 AttackMusicTrigger3"

SCRIPT = """module %(name)s : integer;
	var
		static integer me;
		static integer enemy;
		static integer building;
		static integer pilot;
		static integer step;
		integer x;
		real r;
		boolean b;
		integer turn;
		static integer[256] ints;
		static integer[9000] objs;		// getobjects lists every tree of the map
		static real[256] reals;
%(shared)s
function init;
	var
		integer x;
	code
		x = getObjects(2, objs);
		building = objs[0];
		x = getObjects(0, objs);
		me = %(me)s;
		pilot = %(pilot)s;
		enemy = objs[x - 1];
		step = 0;
endfunction;

%(parts)s
	code
		reals[0] = 100.0;
		reals[1] = 100.0;
		reals[2] = 0.0;
		ints[0] = 1;
		ints[1] = 1;
		if (getGlobalValue(%(done)d) >= %(before)d.0) then
		for turn = 1 to %(turns)d do
%(run)s
			step = step + 1;
			if (step == %(count)d) then
				setGlobalValue(%(done)d, getGlobalValue(%(done)d) + 1.0);%(through)s
			endif;
		endfor;
		endif;
		return(0);
endmodule.
"""


def script(name, pilot):
    todo = calls(pilot)
    parts, run = [], []
    for start in range(0, len(todo), 50):   # a function of 50 steps each
        lines = ["function part%d;" % (start // 50), "\tvar", "\t\tinteger x;", "\t\treal r;", "\t\tboolean b;",
                 "\tcode", "\t\tswitch (step)"]
        for i, c in enumerate(todo[start:start + 50]):
            lines += ["\t\t\tcase %d:" % (start + i), "\t\t\t\t%s;" % c, "\t\t\tendcase;"]
        lines += ["\t\tendswitch;", "endfunction;", ""]
        parts.append("\n".join(lines))
        run += ["\t\t\tif ((step >= %d) and (step < %d)) then" % (start, start + 50),
                "\t\t\t\tpart%d;" % (start // 50), "\t\t\tendif;"]
    # Both scripts are through: a sensor strike, which no other call makes, for the log
    through = "" if pilot else "\n\t\t\t\tcallStrike(2, 0, 0.0, 0.0, 0.0, TRUE);"
    return SCRIPT % {"name": name, "me": "getid" if pilot else "objs[0]",
                     "pilot": "selectwarrior(-1)" if pilot else "0",
                     "shared": "" if pilot else "".join("\t\teternal boolean %s;\n" % v for v in SHARED.split()),
                     "parts": "\n".join(parts), "run": "\n".join(run), "count": len(todo),
                     # The pilot's script goes first and makes all its calls at once
                     # (some take the pilot's own unit away); the mission's follows
                     # with one a frame, so that the game acts on each
                     "turns": len(todo) if pilot else 1, "before": 0 if pilot else 1, "done": DONE, "through": through}


# -- objective_types

OBJECTIVES_MISSION = "mc2_16"
TOOL = os.path.join(REPO, "build", "out", "tools", "mc2mod", "mc2mod")


def structures(fit):
    """Positions of the buildings the mission's own objectives are about."""
    found = []
    for block in fit.split("\n["):
        if re.search(r'SpeciesString = "\w+Structure"', block):
            at = tuple(re.search(r"f Position%s = (\S+)" % axis, block)[1] for axis in "XY")
            if at not in found:
                found.append(at)
    return found


def units(fit, player):
    found = []
    for block in fit.split("\n["):
        if re.match(r"Part\d+\]", block) and ("b PlayerPart = TRUE" in block) == player:
            found.append(tuple(re.search(r"f Position%s = (\S+)" % axis, block)[1] for axis in "XY"))
    return found


def objectives(fit):
    destroyed, removed, kept = structures(fit)[:3]
    own, enemies = units(fit, True), units(fit, False)
    at = lambda p: "f PositionX = %s\nf PositionY = %s" % p  # noqa: E731
    area = "f TargetCenterX = 0.0\nf TargetCenterY = 0.0\nf TargetRadius = 100000.0"
    flag = lambda name: 'st FlagID = "%s"\nb Value = TRUE' % name  # noqa: E731
    # No script call makes a unit or a building change sides, so the two
    # capture conditions are seen to fail
    # (title, priority, conditions, actions, failure conditions, failure actions)
    todo = [
        ("Destroy", 1,
         [("DestroyAllEnemyUnits", ""), ("DestroyNumberOfEnemyUnits", "ul Num = 3"),
          ("DestroySpecificEnemyUnit", at(enemies[0])), ("DestroySpecificStructure", at(destroyed))],
         [("SetBooleanFlag", flag("destroyed")), ("DisplayTextMessage", 'st Message = "objective one"')], [], []),
        ("Capture or destroy", 1,
         [("CaptureOrDestroyAllEnemyUnits", ""), ("CaptureOrDestroyNumberOfEnemyUnits", "ul Num = 3"),
          ("CaptureOrDestroySpecificEnemyUnit", at(enemies[0])), ("CaptureOrDestroySpecificStructure", at(destroyed))],
         [("SetBooleanFlag", flag("captured")), ("DisplayResourceTextMessage", "ul ResourceStringID = 50083")], [], []),
        ("Dead or fled", 1,
         [("DeadOrFledAllEnemyUnits", ""), ("DeadOrFledNumberOfEnemyUnits", "ul Num = 3"),
          ("DeadOrFledSpecificEnemyUnit", at(enemies[0]))],
         [("SetBooleanFlag", flag("fled")), ("PlayWAV", 'st WAVFileName = "none.wav"'),
          ("PlayBIK", 'st AVIFileName = "none.bik"')], [], []),
        ("Move", 1,
         [("MoveAnyUnitToArea", area), ("MoveAllUnitsToArea", area), ("MoveAllSurvivingUnitsToArea", area),
          ("MoveAllSurvivingMechsToArea", area)],
         [("SetBooleanFlag", flag("moved")),
          ("MakeNewTechnologyAvailable", 'st PurchaseFileName = "data\\missions\\PurBonus08.fit"')], [], []),
        ("Guard", 1, [("ElapsedMissionTime", "f Time = 12.0")],
         [("SetBooleanFlag", flag("guarded")), ("_RemoveStructure", at(removed))],
         [("GuardSpecificUnit", at(own[0])), ("GuardSpecificStructure", at(kept))], []),
        ("Fails", 2, [("BooleanFlagIsSet", flag("never"))], [], [("ElapsedMissionTime", "f Time = 1.0")],
         [("SetBooleanFlag", flag("failed"))]),
        ("Capture a lost unit", 2, [("CaptureSpecificUnit", at(enemies[0]))], [], [], []),
        ("Capture a lost building", 2, [("CaptureSpecificStructure", at(destroyed))], [], [], []),
        ("All", 1, [("BooleanFlagIsSet", flag(f)) for f in
                    ("destroyed", "captured", "fled", "moved", "guarded", "failed")], [], [], []),
    ]
    out = ["[Objectives Version]", "ul Version = 3", "", "[Team0Objectives]", "ul NumObjectives = %d" % len(todo)]
    for i, (title, priority, *lists) in enumerate(todo):
        out += ["", "[Team0Objective%d]" % i, 'st Title = "%s"' % title, "b TitleUseResourceString = FALSE",
                "ul TitleResourceStringID = 0", 'st Description = "%s"' % title,
                "b DescriptionUseResourceString = FALSE", "ul DescriptionResourceStringID = 0",
                "ul Priority = %d" % priority, "ul ResourcePoints = 100",
                "b PreviousPrimaryObjectiveMustBeComplete = FALSE",
                "b AllPreviousPrimaryObjectivesMustBeComplete = FALSE", "b DisplayMarker = TRUE",
                "f MarkerX = 0.0", "f MarkerY = %d.0" % (i * 100), "b HiddenTrigger = FALSE",
                "b ActivateOnFlag = FALSE", 'st ActivateFlagID = "0"', "b ResetStatusOnFlag = FALSE",
                'st ResetStatusFlagID = ""']
        kinds = ("Condition", "Action", "FailureCondition", "FailureAction")
        out += ["ul Num%ss = %d" % (kind, len(entries)) for kind, entries in zip(kinds, lists)]
        out += ['st ObjectiveModel = "D_SensorControl"', "l ModelType = 14", "l BaseColor = -1", "l HighlightColor = -1",
                "l HighlightColor2 = -1", "ul ModelID Version = 2", "l ModelID = 108", "f ModelScale = 0.800000"]
        for kind, entries in zip(kinds, lists):
            for n, (species, lines) in enumerate(entries):
                out += ["", "[Team0Objective%d%s%d]" % (i, kind, n), 'st %sSpeciesString = "%s"' % (kind, species)]
                out += [lines] if lines else []
    return "\n".join(out) + "\n\n", destroyed


OBJECTIVES_SCRIPT = """module %(name)s : integer;
	var
		static integer[9000] objs;
		static boolean done;
		static integer location;
		integer n;
		integer x;
		integer i;
		real[3] at;

	code
		// three seconds in, so that the conditions are first seen unmet
		if ((getTime > 3.0) and (not done)) then
			done = TRUE;
			n = getObjects(2, objs);
			for i = 0 to (n - 1) do
				at[0] = %(dx)s;
				at[1] = %(dy)s;
				at[2] = 0.0;
				if (distanceToPosition(objs[i], at) < 5.0) then
					setObjectDamage(objs[i], 100);
				endif;
			endfor;
		endif;
		if (done) then
			// a shot at each part of every enemy unit in turn
			location = location + 1;
			n = getObjects(0, objs);
			for i = 0 to (n - 1) do
				if ((objectSide(objs[i]) <> 0) and (objectStatus(objs[i]) == 0)) then
					x = damageObject(objs[i], objs[0], -1, 500.0, location mod 8, 0.0, 0.0);
				endif;
			endfor;
		endif;
		return(0);
endmodule.
"""


def objective_types(missions, game):
    with tempfile.TemporaryDirectory() as tmp:
        path = os.path.join(tmp, "mission.fit")
        subprocess.run([TOOL, "fst", "extract", game, "data/missions/%s.fit" % OBJECTIVES_MISSION, path],
                       check=True, stdout=subprocess.DEVNULL)
        with open(path, encoding="latin-1", newline="") as f:
            fit = f.read().replace("\r", "")
    text, destroyed = objectives(fit)
    # pilots without orders: their own scripts need the mission's own script
    fit = re.sub(r'st Brain = "[^"]*"', 'st Brain = "PBrain"', fit)
    fit = fit[:fit.index("[Objectives Version]")] + text + fit[fit.index("[Team1Objectives]"):]
    with open(os.path.join(missions, OBJECTIVES_MISSION + ".fit"), "w", encoding="latin-1", newline="") as f:
        f.write(fit.replace("\n", "\r\n"))
    with open(os.path.join(missions, OBJECTIVES_MISSION + ".abl"), "w") as f:
        f.write(OBJECTIVES_SCRIPT % {"name": OBJECTIVES_MISSION, "dx": destroyed[0], "dy": destroyed[1]})


def script_functions(missions, game):
    with open(os.path.join(missions, "warriors", PILOT + ".abl"), "w") as f:
        f.write(script(PILOT, True))
    with open(os.path.join(missions, "mc2_01.abl"), "w") as f:
        f.write(script("mc2_01", False))


MODS = {"script_functions": script_functions, "objective_types": objective_types}


def write_mod(name, mods, game):
    root = os.path.join(mods, name)
    missions = os.path.join(root, "content", "data", "missions")
    os.makedirs(os.path.join(missions, "warriors"))
    with open(os.path.join(root, "mod.ini"), "w") as f:
        f.write("[mod]\nid = %s\nname = %s (test)\nversion = 1.0.0\nauthor = MC2 tests\n"
                "description = Made by scripts/test_mods.py for the flow test of the same name\n" % (name, name))
    MODS[name](missions, os.path.abspath(game))


if __name__ == "__main__":
    if len(sys.argv) != 4 or sys.argv[1] not in MODS:
        sys.exit(__doc__)
    write_mod(*sys.argv[1:])
