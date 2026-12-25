#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Builds the co-op maps (ROADMAP M3) from an original map and a layout.

    build_coop_maps.py <mc2srcdata_dir> <game_dir> [layout.json ...]

Each layout (default: every scripts/coop_maps/*.json) names an original
multiplayer map. Its terrain, water, cameras and scenery stay; the layout
adds buildings and turrets, swaps some of the map's own buildings for other
types, places the enemy force and the players' drop zones, and writes the
objectives. The result is <game_dir>/data/missions/<name>.fit and .pak.

A versus layout (ROADMAP M7) has a "versus" block (mode capture or
annihilate, the capture points with the side whose base each one is),
objects and swaps with "team" 0 or 1 for each side's base, objectives with
a "team", and units with "rival": <side> for the AI lance that plays a side
nobody took (brain VersusRival, walking to "target"). Drop zone slot k is
side k % 2.

The game marks the added buildings impassable when it loads a co-op map
(the original maps carry the footprints of their own buildings only).

Layout coordinates are world units (the map is centred on 0, 0; y grows
north). "at": "<anchor>" with "dx"/"dy" places relative to an anchor.
"""
import json
import os
import struct
import sys
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
PAK_VERSION = 0xFEEDFACE
TYPE_SHIFT = 29
OFFSET_MASK = (1 << TYPE_SHIFT) - 1
STORAGE_RAW, STORAGE_LZD, STORAGE_ZLIB, STORAGE_NUL = 0, 2, 4, 7
WORLD_PER_VERTEX = 128.0
CELLS_PER_VERTEX = 3
ENEMY_COMMANDER = 7  # code/coop/coopmission.h
ENEMY_TEAM = 7
RIVAL_COMMANDER = 5  # M7: a versus side's AI lance (code/coop/coopmission.h kRivalCommander)


# --- packet files ------------------------------------------------------------

def read_pak(path):
    data = open(path, "rb").read()
    version, first = struct.unpack_from("<II", data, 0)
    if version != PAK_VERSION:
        raise SystemExit("%s: not a packet file" % path)
    n = first // 4 - 2
    table = struct.unpack_from("<%dI" % n, data, 8)
    packets = []
    for i, entry in enumerate(table):
        kind = entry >> TYPE_SHIFT
        start = entry & OFFSET_MASK
        end = (table[i + 1] & OFFSET_MASK) if i + 1 < n else len(data)
        packets.append((kind, data[start:end]))
    return packets


def packet_bytes(packet):
    kind, stored = packet
    if kind in (STORAGE_LZD, STORAGE_ZLIB):
        size = struct.unpack_from("<I", stored, 0)[0]
        out = zlib.decompress(stored[4:])
        if len(out) != size:
            raise SystemExit("damaged packet")
        return out
    if kind == STORAGE_NUL:
        return b""
    return stored


def zlib_packet(raw):
    return (STORAGE_ZLIB, struct.pack("<I", len(raw)) + zlib.compress(raw, 9))


def write_pak(path, packets):
    first = (len(packets) + 2) * 4
    out = bytearray(struct.pack("<II", PAK_VERSION, first))
    offset = first
    for kind, stored in packets:
        out += struct.pack("<I", offset | (kind << TYPE_SHIFT))
        offset += len(stored)
    for _, stored in packets:
        out += stored
    with open(path, "wb") as f:
        f.write(out)


# --- terrain -----------------------------------------------------------------

class Terrain:
    """Heights of the map (packet 0: 32 bytes per vertex, elevation at +12)."""

    def __init__(self, raw):
        n = int(round((len(raw) // 32) ** 0.5))
        if n * n * 32 != len(raw):
            raise SystemExit("unexpected terrain packet size %d" % len(raw))
        self.side = n
        self.half = n * WORLD_PER_VERTEX / 2.0
        self.cell = WORLD_PER_VERTEX / CELLS_PER_VERTEX
        self.heights = [struct.unpack_from("<f", raw, i * 32 + 12)[0] for i in range(n * n)]

    def height(self, x, y):
        fc = (x + self.half) / WORLD_PER_VERTEX
        fr = (self.half - y) / WORLD_PER_VERTEX
        c0 = max(0, min(self.side - 2, int(fc)))
        r0 = max(0, min(self.side - 2, int(fr)))
        tc, tr = min(max(fc - c0, 0.0), 1.0), min(max(fr - r0, 0.0), 1.0)
        h = lambda r, c: self.heights[r * self.side + c]
        top = h(r0, c0) * (1 - tc) + h(r0, c0 + 1) * tc
        bottom = h(r0 + 1, c0) * (1 - tc) + h(r0 + 1, c0 + 1) * tc
        return top * (1 - tr) + bottom * tr

    def cell_of(self, x, y):
        return int((self.half - y) / self.cell), int((x + self.half) / self.cell)

    def cell_centre(self, x, y):
        """Snaps a point to the centre of its cell (objects sit on cell centres)."""
        r, c = self.cell_of(x, y)
        return (-self.half + (c + 0.5) * self.cell, self.half - (r + 0.5) * self.cell)


# --- the mission file --------------------------------------------------------

def split_blocks(text):
    """[name] -> list of lines, in order (FITini header and FITend apart)."""
    blocks = []
    cur = None
    for line in text.replace("\r\n", "\n").split("\n"):
        s = line.strip()
        if s.startswith("[") and s.endswith("]"):
            cur = [s[1:-1], []]
            blocks.append(cur)
        elif cur is not None and s and s != "FITend":
            cur[1].append(line)
    return blocks


def set_key(lines, key, typ, value):
    for i, line in enumerate(lines):
        parts = line.split(None, 2)
        if len(parts) >= 2 and parts[1] == key:
            lines[i] = "%s %s = %s" % (typ, key, value)
            return
    lines.append("%s %s = %s" % (typ, key, value))


def fit_value(v):
    if isinstance(v, bool):
        return "b", "TRUE" if v else "FALSE"
    if isinstance(v, int):
        return "l", str(v)
    if isinstance(v, float):
        return "f", "%f" % v
    return "st", '"%s"' % v


class Builder:
    def __init__(self, layout, srcdata):
        self.layout = layout
        base = layout["base"]
        missions = os.path.join(srcdata, "missions")
        self.base_fit = open(os.path.join(missions, base + ".fit"), encoding="latin-1").read()
        self.packets = read_pak(os.path.join(missions, base + ".pak"))
        self.terrain = Terrain(packet_bytes(self.packets[0]))
        self.anchors = layout.get("anchors", {})
        self.objects = []  # [type, x, y, z, rot, damage, team, parent, 0, 0]
        raw = packet_bytes(self.packets[1])
        count = struct.unpack_from("<i", raw, 0)[0]
        for i in range(count):
            self.objects.append(list(struct.unpack_from("<iffffiiiii", raw, 4 + 40 * i)))
        self.base_count = count
        self.named = {}  # layout id -> object index

    def point(self, spec):
        if isinstance(spec, str):  # an anchor's name
            spec = {"at": spec}
        x, y = spec.get("x", 0.0), spec.get("y", 0.0)
        if "at" in spec:
            ax, ay = self.anchors[spec["at"]]
            x, y = ax + spec.get("dx", 0.0), ay + spec.get("dy", 0.0)
        return float(x), float(y)

    # objects --------------------------------------------------------------
    def build_objects(self):
        for swap in self.layout.get("swaps", []):
            o = self.objects[swap["index"]]
            if "expect_type" in swap and o[0] != swap["expect_type"]:
                raise SystemExit("swap %s: object %d is type %d, not %d" %
                                 (swap.get("id"), swap["index"], o[0], swap["expect_type"]))
            o[0] = swap["type"]
            if "team" in swap:
                o[6] = swap["team"]
            if "id" in swap:
                self.named[swap["id"]] = swap["index"]
        # a versus side's own defences: the map's turrets and gates near its
        # base and the buildings that control them (unowned turrets would
        # shoot at everybody, the side's own drop zone included)
        for claim in self.layout.get("claims", []):
            cx, cy = self.point(claim)
            radius = float(claim.get("radius", 1500.0))
            cells = {}
            for i, o in enumerate(self.objects[:self.base_count]):
                r, c = self.terrain.cell_of(o[1], o[2])
                cells.setdefault((r << 16) | c, []).append(i)
            for o in self.objects[:self.base_count]:
                if o[7] != -1 and o[6] == -1 and (o[1] - cx) ** 2 + (o[2] - cy) ** 2 <= radius * radius:
                    o[6] = claim["team"]
                    for j in cells.get(o[7], []):
                        self.objects[j][6] = claim["team"]
        for spec in self.layout.get("objects", []):
            x, y = self.terrain.cell_centre(*self.point(spec))
            z = self.terrain.height(x, y)
            o = [spec["type"], x, y, z, float(spec.get("rot", 0.0)), 0, spec.get("team", ENEMY_TEAM), -1, 0, 0]
            if spec.get("id"):
                if spec["id"] in self.named:
                    raise SystemExit("duplicate object id %s" % spec["id"])
                self.named[spec["id"]] = len(self.objects)
            o.append(spec.get("parent"))
            self.objects.append(o)
        # parents: the cell of the controlling building
        for o in self.objects[self.base_count:]:
            parent = o.pop()
            if parent:
                p = self.objects[self.named[parent]]
                r, c = self.terrain.cell_of(p[1], p[2])
                o[7] = (r << 16) | c

    def object_packet(self):
        raw = bytearray(struct.pack("<i", len(self.objects)))
        for o in self.objects:
            raw += struct.pack("<iffffiiiii", *o[:10])
        return zlib_packet(bytes(raw))

    def position_of(self, ref):
        o = self.objects[self.named[ref]]
        return o[1], o[2]

    # parts ----------------------------------------------------------------
    def build_parts(self):
        warriors, parts, groups = [], [], {}
        for i, (x, y) in enumerate(self.layout["drop_zones"]):
            parts.append({"player": True, "commander": i, "team": i, "x": x, "y": y, "rot": 0.0,
                          "object": 45, "csv": "Werewolf", "profile": "PM207300", "tier": 1, "rival": -1})
            warriors.append({"profile": "pmp_chopper", "brain": "PBrain", "cells": [], "statics": []})
        for u in self.layout["units"]:
            x, y = self.point(u)
            rival = int(u.get("rival", -1))
            parts.append({"player": False, "commander": RIVAL_COMMANDER if rival >= 0 else ENEMY_COMMANDER,
                          "team": rival if rival >= 0 else ENEMY_TEAM,
                          "x": x, "y": y, "rot": float(u.get("rot", 0.0)), "object": u["object"],
                          "csv": u["csv"], "profile": u.get("profile", "PM101100"), "tier": u.get("tier", 1),
                          "rival": rival})
            cells = [(2, 1, float(u.get("radius", 450.0))), (9, 0, 1 if u.get("fast", True) else 0),
                     (28, 0, int(u.get("tactic", 0)))]
            statics = []
            brain = u.get("brain", "VersusRival" if rival >= 0 else "CoopGuard")
            if brain == "CoopWave":
                tx, ty = self.point(u["target"])
                statics = [("Trigger", 0, int(self.objective_index(u["trigger"]))),
                           ("TargetX", 1, tx), ("TargetY", 1, ty)]
            elif brain == "VersusRival":
                tx, ty = self.point(u["target"])
                statics = [("TargetX", 1, tx), ("TargetY", 1, ty)]
            warriors.append({"profile": u.get("pilot", "PMWRegular"), "brain": brain,
                             "cells": cells, "statics": statics})
            commander = RIVAL_COMMANDER if rival >= 0 else ENEMY_COMMANDER
            groups.setdefault((commander, u.get("group", "default")), []).append(len(parts))
        self.warriors, self.parts, self.groups = warriors, parts, groups

    def objective_index(self, ref):
        team0 = [o for o in self.layout["objectives"] if o.get("team", 0) == 0]
        for i, o in enumerate(team0):
            if o["id"] == ref:
                return i
        raise SystemExit("unknown objective %s" % ref)

    # output ---------------------------------------------------------------
    def write_fit(self, path):
        out = ["FITini", ""]
        keep_drop = ("Warrior", "Part", "Commander", "Team", "Player", "Objectives Version",
                     "Script", "ColorMap", "CoopMission")
        lay = self.layout
        for name, lines in split_blocks(self.base_fit):
            if name in ("Warriors", "Parts", "Teams") or any(name.startswith(p) for p in keep_drop):
                if name == "Warriors":
                    out += self.warrior_blocks()
                elif name == "Parts":
                    out += self.part_blocks()
                elif name == "Teams":
                    out += ["[Teams]", ""] + self.group_blocks()
                continue
            if name == "MissionSettings":
                for k, v in lay["settings"].items():
                    t, val = fit_value(v)
                    if k in ("IsSinglePlayer", "MaximumNumberOfTeams", "MaximumNumberOfPlayers", "MissionType",
                             "MissionNameResourceStringID", "BlurbResourceStringID", "Blurb2ResourceStringID",
                             "NumRandomRPbuildings"):
                        t = "ul"
                    set_key(lines, k, t, val)
            out.append("[%s]" % name)
            out += lines
            out.append("")
        out += ["[ColorMap]", 'st ColorMapName = "%s"' % lay.get("color_map", lay["base"]), ""]
        versus = lay.get("versus")
        if versus:
            # code/coop/versus_game.cpp
            out += ["[Versus]", 'st Mode = "%s"' % versus["mode"], "l NumPoints = %d" % len(versus["points"])]
            for i, p in enumerate(versus["points"]):
                x, y = self.point(p)
                out += ["f Point%dX = %f" % (i, x), "f Point%dY = %f" % (i, y), "l Point%dBase = %d" % (i, p.get("base", -1))]
            out.append("")
        else:
            out += ["[CoopMission]"]
            for k, v in lay.get("coop", {}).items():
                if k == "ResupplyDrop":
                    # where the resupply objective's crate lands (code/coop/resupply_game.cpp)
                    x, y = self.point(v)
                    out += ["f ResupplyDropX = %f" % x, "f ResupplyDropY = %f" % y]
                    continue
                if isinstance(v, str) and v in [o["id"] for o in lay["objectives"]]:
                    v = self.objective_index(v)
                t, val = fit_value(v)
                out.append("%s %s = %s" % (t, k, val))
            out.append("")
        out += self.objective_blocks()
        for i in range(8):
            out += ["[Player%d]" % i, "ul DefaultTeam = %d" % (i % 2 if versus else 0), ""]
        out += ["[Script]", 'st ScenarioScript = "%s"' % lay.get("script", "multiplayer"), "FITend", ""]
        with open(path, "w", encoding="latin-1", newline="") as f:
            f.write("\r\n".join(out))

    def warrior_blocks(self):
        out = ["[Warriors]", "ul NumWarriors = %d" % len(self.warriors), ""]
        for i, w in enumerate(self.warriors, 1):
            out += ["[Warrior%d]" % i, 'st Profile = "%s"' % w["profile"], 'st Brain = "%s"' % w["brain"],
                    "l NumCells = %d" % len(w["cells"]), "l NumStaticVars = %d" % len(w["statics"]), ""]
            for j, (cell, mem, value) in enumerate(w["cells"]):
                out += ["[Warrior%dCell%d]" % (i, j), "l Cell = %d" % cell, "l MemType = %d" % mem,
                        ("f Value = %f" % value) if mem == 1 else ("l Value = %d" % value), ""]
            for j, (name, typ, value) in enumerate(w["statics"]):
                out += ["[Warrior%dStatic%d]" % (i, j), "l type = %d" % typ, 'st Name = "%s"' % name,
                        ("f Value = %f" % value) if typ == 1 else ("l Value = %d" % value), ""]
        return out

    def part_blocks(self):
        out = ["[Parts]", "ul NumParts = %d" % len(self.parts), ""]
        for i, p in enumerate(self.parts, 1):
            color = -16711936 if p["player"] else -65536
            out += ["[Part%d]" % i, "ul ObjectNumber = %d" % p["object"], "ul ControlType = 2",
                    "b PlayerPart = %s" % ("TRUE" if p["player"] else "FALSE"), "c MyIcon = 0",
                    "c TeamID = %d" % p["team"], "c CommanderID = %d" % p["commander"], "ul Pilot = %d" % i,
                    "f PositionX = %f" % p["x"], "f PositionY = %f" % p["y"], "f Rotation = %f" % p["rot"],
                    "l Active = 1", "l Exists = 1", "l CoopTier = %d" % p["tier"], "f Damage = 0.000000",
                    "ul BaseColor = %d" % color, "ul HighlightColor1 = %d" % color,
                    "ul HighlightColor2 = %d" % color, "ul SelfRepairBehavior = 1", "ul ControlDataType = 1"]
            if p["rival"] >= 0:
                out.append("l VersusRival = %d" % p["rival"])
            out += [
                    'st ObjectProfile = "%s"' % p["profile"], 'st CSVFile = "%s"' % p["csv"],
                    "ul VariantNumber = 0", "ul SquadNum = %d" % i, "ul NumAlternatives = 0",
                    "ul AlternativeStartIndex = 0",
                    "l[15] IndicesOfAlternatives = " + "-1," * 15, ""]
        return out

    def group_blocks(self):
        out = []
        for i in range(len(self.layout["drop_zones"])):
            out += ["[Commander%dGroup:0]" % i, "l[12] Mates = %d,%s" % (i + 1, "0," * 11), ""]
        count = {}
        for (commander, _), members in self.groups.items():
            for k in range(0, len(members), 12):
                chunk = members[k:k + 12]
                mates = ",".join(str(m) for m in chunk + [0] * (12 - len(chunk))) + ","
                n = count.get(commander, 0)
                out += ["[Commander%dGroup:%d]" % (commander, n), "l[12] Mates = %s" % mates, ""]
                count[commander] = n + 1
        return out

    def objective_blocks(self):
        objs = self.layout["objectives"]
        out = ["[Objectives Version]", "ul Version = 3", ""]
        for team in range(8):
            mine = [o for o in objs if o.get("team", 0) == team]
            out += ["[Team%dObjectives]" % team, "ul NumObjectives = %d" % len(mine), ""]
            for i, o in enumerate(mine):
                out += self.objective_block(team, i, o)
        return out

    def objective_block(self, team, i, o):
        head = "Team%dObjective%d" % (team, i)
        conds = [self.condition(c) for c in o["conditions"]]
        actions = [self.action(a) for a in o.get("actions", [])]
        mx, my = self.point(o["marker"]) if "marker" in o else (0.0, 0.0)
        if "marker" in o and "ref" in o["marker"]:
            mx, my = self.position_of(o["marker"]["ref"])
        sid = o.get("string", 0)
        out = ["[%s]" % head, 'st Title = "%s"' % o["id"], "b TitleUseResourceString = %s" % ("TRUE" if sid else "FALSE"),
               "ul TitleResourceStringID = %d" % sid, 'st Description = "%s"' % o["id"],
               "b DescriptionUseResourceString = %s" % ("TRUE" if sid else "FALSE"),
               "ul DescriptionResourceStringID = %d" % sid, "ul Priority = %d" % o.get("priority", 1),
               "ul ResourcePoints = %d" % o.get("points", 0),
               "b PreviousPrimaryObjectiveMustBeComplete = FALSE",
               "b AllPreviousPrimaryObjectivesMustBeComplete = %s" % ("TRUE" if o.get("after_all") else "FALSE"),
               "b DisplayMarker = %s" % ("TRUE" if "marker" in o else "FALSE"),
               "f MarkerX = %f" % mx, "f MarkerY = %f" % my,
               "b HiddenTrigger = %s" % ("TRUE" if o.get("hidden") else "FALSE"),
               "b ActivateOnFlag = %s" % ("TRUE" if o.get("flag") else "FALSE"),
               'st ActivateFlagID = "%s"' % o.get("flag", "0"),
               "b ResetStatusOnFlag = FALSE", 'st ResetStatusFlagID = ""',
               "ul NumConditions = %d" % len(conds), "ul NumActions = %d" % len(actions),
               "ul NumFailureConditions = 0", "ul NumFailureActions = 0"]
        # the briefing shows the objective's model (appearance name, type)
        model, model_id = o.get("model", ["", 0])
        out += ['st ObjectiveModel = "%s"' % model, "l ModelType = %d" % (14 if model else 0),
                "l BaseColor = -1", "l HighlightColor = -1", "l HighlightColor2 = -1",
                "ul ModelID Version = 2", "l ModelID = %d" % model_id,
                "f ModelScale = %f" % float(o.get("model_scale", 0.4)), ""]
        for j, c in enumerate(conds):
            out += ["[%sCondition%d]" % (head, j)] + c + [""]
        for j, a in enumerate(actions):
            out += ["[%sAction%d]" % (head, j)] + a + [""]
        return out

    def condition(self, c):
        kind = c["type"]
        if kind in ("DestroySpecificStructure", "CaptureSpecificStructure"):
            x, y = self.position_of(c["ref"])
            r, col = self.terrain.cell_of(x, y)
            return ['st ConditionSpeciesString = "%s"' % kind, "f PositionX = %f" % x, "f PositionY = %f" % y,
                    "ul CellX = %d" % r, "ul CellY = %d" % col, "ul Commander = -1"]
        if kind in ("MoveAnyUnitToArea", "MoveAllSurvivingMechsToArea"):
            x, y = self.point(c)
            return ['st ConditionSpeciesString = "%s"' % kind, "f TargetCenterX = %f" % x,
                    "f TargetCenterY = %f" % y, "f TargetRadius = %f" % float(c.get("radius", 400.0))]
        if kind == "BooleanFlagIsSet":
            return ['st ConditionSpeciesString = "%s"' % kind, 'st FlagID = "%s"' % c["flag"]]
        raise SystemExit("unknown condition %s" % kind)

    def action(self, a):
        kind = a["type"]
        if kind == "SetBooleanFlag":
            return ['st ActionSpeciesString = "%s"' % kind, 'st FlagID = "%s"' % a["flag"], "b Value = TRUE"]
        if kind == "DisplayResourceTextMessage":
            return ['st ActionSpeciesString = "%s"' % kind, "ul ResourceStringID = %d" % a["string"]]
        raise SystemExit("unknown action %s" % kind)

    def build(self, out_dir):
        self.build_objects()
        self.build_parts()
        name = self.layout["name"]
        packets = list(self.packets)
        packets[1] = self.object_packet()
        write_pak(os.path.join(out_dir, name + ".pak"), packets)
        self.write_fit(os.path.join(out_dir, name + ".fit"))
        tiers = [sum(1 for p in self.parts if not p["player"] and p["rival"] < 0 and p["tier"] <= n)
                 for n in range(1, 5)]
        rivals = sum(1 for p in self.parts if p["rival"] >= 0)
        print("%s: %d objects added, %d swapped, enemy units for 1-4 players %s, %d AI lance units, %d objectives" %
              (name, len(self.objects) - self.base_count, len(self.layout.get("swaps", [])),
               "/".join(map(str, tiers)), rivals, len(self.layout["objectives"])))


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    srcdata, game = sys.argv[1], sys.argv[2]
    layouts = sys.argv[3:] or sorted(os.path.join(HERE, "coop_maps", f)
                                      for f in os.listdir(os.path.join(HERE, "coop_maps")) if f.endswith(".json"))
    out_dir = os.path.join(game, "data", "missions")
    os.makedirs(out_dir, exist_ok=True)
    for path in layouts:
        with open(path, encoding="utf-8") as f:
            Builder(json.load(f), srcdata).build(out_dir)


if __name__ == "__main__":
    main()
