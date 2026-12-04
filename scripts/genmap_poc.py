#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""M4 G0 (ROADMAP section 6): a map made by a program instead of the editor.

    genmap_poc.py <mc2srcdata_dir> <game_dir> [--seed N] [--stress N]

Writes <game_dir>/data/missions/gen_poc.fit and .pak and the colour map
<game_dir>/data/textures/gen_poc.burnin.tga. The map is flat ground with
low hills and a ridge across the middle that is open only at its north
end. It is a co-op map: one enemy mech starts west of the ridge and heads
for a point east of it (brain gotarget.abl); the players drop in the
south-west corner.

The .pak carries no movement data: [MissionSettings] b GeneratedMap = TRUE
makes the game build it from the heights when the mission loads
(code/gen/genmap.cpp). Run the mission with MC2_TRACK_UNITS=<seconds> to
log where the units are.

--stress N also writes the map gen_stress: the same ground with N enemy
mechs (at most 120, a team's limit) that start in a block west of the
ridge and head for the players' drop zones, fighting what they meet. The
net test's stress scenario uses it for many units at once.
"""
import math
import os
import random
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from build_coop_maps import (STORAGE_RAW, STORAGE_NUL, read_pak, packet_bytes,  # noqa: E402
                             zlib_packet, write_pak, split_blocks, set_key)

NAME = "gen_poc"
SIDE = 120                      # vertices per side, as most original maps
WORLD_PER_VERTEX = 128.0
HALF = SIDE * WORLD_PER_VERTEX / 2.0
COLORMAP = 1536                 # pixels per side (12.8 per vertex, as the originals)
TERRAIN_TYPE = 2                # the most common type of the original maps
BASE = 200.0

# the ridge: x = 0, from the south edge to RIDGE_END (y); the pass is north of it
RIDGE_END = -1000.0
RIDGE_HEIGHT = 900.0
RIDGE_WIDTH = 320.0
START = (-1500.0, -3000.0)      # the enemy mech
TARGET = (1500.0, -3000.0)      # where it goes
PLAYER = (-6200.0, -6200.0)      # the players' drop zones
ENEMY = 7                       # the co-op enemy force (code/coop/coopmission.h)


def heightfield(seed):
    rnd = random.Random(seed)
    hills = [(rnd.uniform(-HALF, HALF), rnd.uniform(-HALF, HALF), rnd.uniform(60, 180),
              rnd.uniform(600, 1400)) for _ in range(14)]
    heights = []
    for r in range(SIDE):
        for c in range(SIDE):
            x = -HALF + c * WORLD_PER_VERTEX
            y = HALF - r * WORLD_PER_VERTEX
            h = BASE
            for hx, hy, hh, hr in hills:
                d2 = ((x - hx) ** 2 + (y - hy) ** 2) / (hr * hr)
                h += hh * math.exp(-d2)
            # the ridge, rounded off at its north end
            along = max(0.0, y - RIDGE_END)
            d2 = (x * x + along * along) / (RIDGE_WIDTH * RIDGE_WIDTH)
            h += RIDGE_HEIGHT * math.exp(-d2)
            heights.append(h)
    return heights


def terrain_packet(heights):
    out = bytearray()
    for h in heights:
        # normal, elevation, textureData, localRGBLight, terrainType,
        # selected, water, shadow, highlighted (mclib/vertex.h)
        out += struct.pack("<4fIII4B", 0.0, 0.0, 1.0, h, 0xffff0000 | TERRAIN_TYPE, 0,
                           TERRAIN_TYPE, 0, 0, 0, 0)
    return out


def sample(heights, x, y):
    fc = (x + HALF) / WORLD_PER_VERTEX
    fr = (HALF - y) / WORLD_PER_VERTEX
    c0 = max(0, min(SIDE - 2, int(fc)))
    r0 = max(0, min(SIDE - 2, int(fr)))
    tc, tr = min(max(fc - c0, 0.0), 1.0), min(max(fr - r0, 0.0), 1.0)
    h = lambda r, c: heights[r * SIDE + c]
    top = h(r0, c0) * (1 - tc) + h(r0, c0 + 1) * tc
    bottom = h(r0 + 1, c0) * (1 - tc) + h(r0 + 1, c0 + 1) * tc
    return top * (1 - tr) + bottom * tr


def colour(heights, x, y, step):
    h = sample(heights, x, y)
    gx = (sample(heights, x + step, y) - sample(heights, x - step, y)) / (2 * step)
    gy = (sample(heights, x, y + step) - sample(heights, x, y - step)) / (2 * step)
    slope = math.hypot(gx, gy)
    rock = min(1.0, max(0.0, (slope - 0.35) / 0.4))
    t = min(1.0, max(0.0, (h - BASE) / 700.0))
    grass = (70 + 30 * t, 96 + 20 * t, 52 + 10 * t)
    stone = (120, 112, 100)
    shade = 0.75 + 0.25 * max(-1.0, min(1.0, (gx - gy) * 1.5))
    return tuple(int(max(0, min(255, (g * (1 - rock) + s * rock) * shade)))
                 for g, s in zip(grass, stone))


def tga(width, height, pixels, bpp):
    """pixels: rows top to bottom of (r, g, b); 24 or 32 bits, top-left origin."""
    head = struct.pack("<BBBHHBHHHHBB", 0, 0, 2, 0, 0, 0, 0, 0, width, height, bpp,
                       0x20 | (8 if bpp == 32 else 0))
    body = bytearray()
    for r, g, b in pixels:
        body += bytes((b, g, r, 255)) if bpp == 32 else bytes((b, g, r))
    return head + body


def colour_map(heights):
    step = 2 * HALF / COLORMAP
    px = []
    for row in range(COLORMAP):
        y = HALF - (row + 0.5) * step
        for col in range(COLORMAP):
            px.append(colour(heights, -HALF + (col + 0.5) * step, y, WORLD_PER_VERTEX / 2))
    return tga(COLORMAP, COLORMAP, px, 24)


def tac_map(heights):
    step = 2 * HALF / 128
    px = []
    for row in range(128):
        y = HALF - (row + 0.5) * step
        for col in range(128):
            px.append(colour(heights, -HALF + (col + 0.5) * step, y, WORLD_PER_VERTEX))
    return tga(128, 128, px, 32)


STRESS_NAME = "gen_stress"
STRESS_MAX = 120                # MAX_MOVERS_PER_TEAM (code/dteam.h)
STRESS_SPACING = 160.0


def stress_positions(count):
    """count enemy start points in a block of rows of 12 around START."""
    cols = 12
    rows = (count + cols - 1) // cols
    return [(START[0] + (i % cols - (cols - 1) / 2.0) * STRESS_SPACING,
             START[1] + (i // cols - (rows - 1) / 2.0) * STRESS_SPACING) for i in range(count)]


def mission_fit(srcdata, map_name=NAME, stress=0):
    """A co-op map ([MissionSettings] GameMode coop) on mc2_m01's settings:
    the players' four drop zones in the south-west, one enemy mech (the
    co-op enemy force, commander 7, run by the host) west of the ridge."""
    text = open(os.path.join(srcdata, "missions", "mc2_m01.fit"), encoding="latin-1").read()
    keep = ("Warriors", "Parts", "NavMarkers")
    drop = ("Warrior", "Part", "Forest", "NavMarker", "Commander")
    blocks = []
    for name, lines in split_blocks(text):
        if name.startswith(drop) and name not in keep:
            continue
        if name.startswith("Team") and "Objective" in name and not name.endswith("Objectives"):
            continue
        blocks.append([name, list(lines)])
    get = lambda n: next(lines for name, lines in blocks if name == n)
    set_key(get("Cameras"), "PositionX", "f", "%f" % PLAYER[0])
    set_key(get("Cameras"), "PositionY", "f", "%f" % PLAYER[1])
    set_key(get("Water"), "Elevation", "f", "-1000.000000")
    set_key(get("Terrain"), "TerrainMinX", "f", "%f" % -HALF)
    set_key(get("Terrain"), "TerrainMinY", "f", "%f" % HALF)
    settings = get("MissionSettings")
    set_key(settings, "MissionName", "st", '"%s"' % map_name)
    set_key(settings, "MissionNameUseResourceString", "b", "FALSE")
    set_key(settings, "Blurb", "st", '"Generated map (M4 G0)"' if not stress else
            '"Generated map, %d enemy mechs (stress test)"' % stress)
    set_key(settings, "BlurbUseResourceString", "b", "FALSE")
    set_key(settings, "MaximumNumberOfTeams", "ul", "1")
    set_key(settings, "MaximumNumberOfPlayers", "ul", "4")
    set_key(settings, "NumRandomRPbuildings", "ul", "0")
    set_key(settings, "ResourceBuildingsEnabledDefault", "b", "FALSE")
    set_key(settings, "GameMode", "st", '"coop"')
    set_key(settings, "GeneratedMap", "b", "TRUE")
    for name, lines in blocks:
        if name.endswith("Objectives"):
            set_key(lines, "NumObjectives", "ul", "0")
        if name.startswith("Player"):
            set_key(lines, "DefaultTeam", "ul", "0")
    set_key(get("NavMarkers"), "NumNavMarkers", "ul", "0")
    blocks.append(["ColorMap", ['st ColorMapName = "%s"' % map_name]])

    def part(commander, team, player, x, y, rotation, colour):
        return [("ul", "ObjectNumber", 45), ("ul", "ControlType", 2),
                ("b", "PlayerPart", "TRUE" if player else "FALSE"), ("c", "MyIcon", 0),
                ("c", "TeamID", team), ("c", "CommanderID", commander),
                ("f", "PositionX", "%f" % x), ("f", "PositionY", "%f" % y),
                ("f", "Rotation", "%f" % rotation), ("l", "CoopTier", 1),
                ("ul", "BaseColor", colour), ("ul", "HighlightColor1", colour),
                ("ul", "HighlightColor2", colour), ("ul", "ControlDataType", 1),
                ("st", "ObjectProfile", '"PM207300"'), ("st", "CSVFile", '"Werewolf"')]

    units = []
    for i in range(4):          # the players' drop zones
        units.append(dict(profile="pmp_chopper", brain="PBrain", cells=[], statics=[],
                          part=part(i, i, True, PLAYER[0] + 256.0 * i, PLAYER[1], 0.0, -16711936)))
    if not stress:
        units.append(dict(profile="PMWRegular", brain="gotarget",
                          cells=[(2, 1, 10.0), (9, 0, 1.0), (28, 0, 0.0)],
                          statics=[(1, "TargetX", TARGET[0]), (1, "TargetY", TARGET[1])],
                          part=part(ENEMY, ENEMY, False, START[0], START[1], 90.0, -65536)))
    for x, y in stress_positions(stress):
        # engage radius 500: they fight the players' mechs they meet
        units.append(dict(profile="PMWRegular", brain="gotarget",
                          cells=[(2, 1, 500.0), (9, 0, 1.0), (28, 0, 0.0)],
                          statics=[(1, "TargetX", PLAYER[0] + 384.0), (1, "TargetY", PLAYER[1] + 300.0)],
                          part=part(ENEMY, ENEMY, False, x, y, 225.0, -65536)))
    set_key(get("Warriors"), "NumWarriors", "ul", str(len(units)))
    set_key(get("Parts"), "NumParts", "ul", str(len(units)))

    out = ["FITini", ""]
    for name, lines in blocks:
        out += ["[%s]" % name] + lines + [""]
        if name == "Parts":
            for i, u in enumerate(units, 1):
                out += ["[Warrior%d]" % i, 'st Profile = "%s"' % u["profile"],
                        'st Brain = "%s"' % u["brain"], "l NumCells = %d" % len(u["cells"]),
                        "l NumStaticVars = %d" % len(u["statics"]), ""]
                for j, (cell, mem, value) in enumerate(u["cells"]):
                    out += ["[Warrior%dCell%d]" % (i, j), "l Cell = %d" % cell,
                            "l MemType = %d" % mem,
                            ("f Value = %f" % value) if mem == 1 else ("l Value = %d" % value), ""]
                for j, (typ, name2, value) in enumerate(u["statics"]):
                    out += ["[Warrior%dStatic%d]" % (i, j), "l type = %d" % typ,
                            'st Name = "%s"' % name2,
                            ("f Value = %f" % value) if typ == 1 else ("l Value = %d" % value), ""]
                out += ["[Part%d]" % i] + ["%s %s = %s" % p for p in u["part"]]
                out += ["ul Pilot = %d" % i, "l Active = 1", "l Exists = 1", "f Damage = 0.000000",
                        "ul SelfRepairBehavior = 1", "ul VariantNumber = 0", "ul SquadNum = %d" % i,
                        "ul NumAlternatives = 0", "ul AlternativeStartIndex = 0",
                        "l[15] IndicesOfAlternatives = " + "-1," * 15, ""]
    for i in range(4):
        out += ["[Commander%dGroup:0]" % i,
                "l[12] Mates = %d,0,0,0,0,0,0,0,0,0,0,0," % (i + 1), ""]
    enemies = list(range(5, len(units) + 1))
    for n, k in enumerate(range(0, len(enemies), 12)):
        mates = enemies[k:k + 12]
        out += ["[Commander%dGroup:%d]" % (ENEMY, n),
                "l[12] Mates = " + "".join("%d," % m for m in mates + [0] * (12 - len(mates))), ""]
    out += ["FITend", ""]
    return "\r\n".join(out)


def main():
    args = sys.argv[1:]
    seed, stress = 1, 0
    for flag in ("--seed", "--stress"):
        if flag in args:
            i = args.index(flag)
            value = int(args[i + 1])
            del args[i:i + 2]
            if flag == "--seed":
                seed = value
            else:
                stress = value
    if len(args) != 2 or not 0 <= stress <= STRESS_MAX:
        raise SystemExit(__doc__)
    srcdata, game = args
    heights = heightfield(seed)
    missions = os.path.join(game, "data", "missions")
    textures = os.path.join(game, "data", "textures")
    os.makedirs(missions, exist_ok=True)
    os.makedirs(textures, exist_ok=True)
    maps = [(NAME, 0)] + ([(STRESS_NAME, stress)] if stress else [])
    for k, (name, enemies) in enumerate(maps):
        guid = random.Random(seed if k == 0 else (seed << 8) + k).getrandbits(128).to_bytes(16, "little")
        packets = [
            zlib_packet(terrain_packet(heights)),       # 0 terrain
            zlib_packet(struct.pack("<I", 0)),          # 1 objects: none
            (STORAGE_RAW, struct.pack("<I", 0)),        # 2 tactical map buildings: none
            zlib_packet(tac_map(heights)),              # 3 tactical map
            (STORAGE_NUL, b""),                         # 4 movement data: built at load
            (STORAGE_RAW, guid),                        # last: the map's GUID
        ]
        write_pak(os.path.join(missions, name + ".pak"), packets)
        with open(os.path.join(missions, name + ".fit"), "w", encoding="latin-1", newline="") as f:
            f.write(mission_fit(srcdata, name, enemies))
        with open(os.path.join(textures, name + ".burnin.tga"), "wb") as f:
            f.write(colour_map(heights))
        print("%s: %dx%d vertices, seed %d, ridge to y=%.0f, %d enemy mechs" %
              (name, SIDE, SIDE, seed, RIDGE_END, enemies or 1))

if __name__ == "__main__":
    main()
