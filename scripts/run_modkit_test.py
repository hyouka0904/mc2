#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Models, textures and animations changed outside show up in the game (F16).

    run_modkit_test.py <game_dir> [--tool build/out/tools/mc2mod/mc2mod]
                       [--renderer gl|gpu] [--out DIR] [--timeout S]

mc2_01 starts with two Bushwackers and a Werewolf in view. The script exports
the Bushwacker with mc2mod, edits the glTF files as an editor would (CI has no
Blender), imports them into mods and plays the mission with each:

  base       no mod
  model      a "new" model: every part has another name and the file another
             unit; mapped back with --map and --fit, some parts twice as wide
  texture    the 'Mech's texture replaced by a JPEG of another size
  animation  the walk with the whole body raised

The capture of standing 'Mechs must differ from the base only where the mod
changes them (the Werewolf stays the same), the walking one only with the
animation mod or a changed model, and the game's log must stay clean.
"""

import argparse
import json
import os
import shutil
import struct
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from log_checks import l10n_problems  # noqa: E402
from run_screenshot_tests import FAST_ARGS, REPO, prepare_user_dir, start_xvfb  # noqa: E402

STAND, WALK = 600, 780
MODEL = "data/tgl/bushwacker.tgl"
ANIM = "data/tgl/bushwackerwalk.agl"
TEXTURE = "data/tgl/128/bushwackerrgb.tga"
# parts of the body the new model has twice as wide
WIDER = ("bw_torso", "bw_hip")
# where the Werewolf stands in the 800x600 capture
WEREWOLF = (432, 243, 452, 290)
BAD_WORDS = ("STOP", "FATAL", "ASSERT", "MSGBOX", "Segmentation")


class Gltf:
    """The .gltf + .bin of an export, for edits."""

    def __init__(self, path):
        self.path = path
        with open(path) as f:
            self.j = json.load(f)
        self.bin_path = os.path.join(os.path.dirname(path), self.j["buffers"][0]["uri"])
        with open(self.bin_path, "rb") as f:
            self.bin = bytearray(f.read())

    def node(self, name):
        return next(n for n in self.j["nodes"] if n["name"].lower() == name.lower())

    def floats(self, accessor, change):
        a = self.j["accessors"][accessor]
        v = self.j["bufferViews"][a["bufferView"]]
        comps = {"SCALAR": 1, "VEC3": 3, "VEC4": 4}[a["type"]]
        stride = v.get("byteStride", comps * 4)
        at = v.get("byteOffset", 0) + a.get("byteOffset", 0)
        for i in range(a["count"]):
            values = struct.unpack_from("<%df" % comps, self.bin, at + i * stride)
            struct.pack_into("<%df" % comps, self.bin, at + i * stride, *change(values))
        a.pop("min", None)
        a.pop("max", None)

    def save(self):
        with open(self.path, "w") as f:
            json.dump(self.j, f)
        with open(self.bin_path, "wb") as f:
            f.write(self.bin)


def strip_extras(node):
    """What the exporter keeps for itself and an editor does not."""
    if isinstance(node, dict):
        node.pop("extras", None)
        node.pop("_MC2_VERTEX", None)
        node = list(node.values())
    if isinstance(node, list):
        for v in node:
            strip_extras(v)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("game_dir")
    ap.add_argument("--tool", default=os.path.join(REPO, "build", "out", "tools", "mc2mod", "mc2mod"))
    ap.add_argument("--renderer", default="gl")
    ap.add_argument("--out", default="modkit-test")
    ap.add_argument("--timeout", type=float, default=300)
    args = ap.parse_args()
    from PIL import Image, ImageChops
    game = os.path.abspath(args.game_dir)
    out = os.path.abspath(args.out)
    shutil.rmtree(out, ignore_errors=True)
    os.makedirs(out)
    problems = []

    def tool(*cmd):
        r = subprocess.run([args.tool] + list(cmd), stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        print("mc2mod %s\n  %s" % (" ".join(cmd[:2]), r.stdout.strip().replace("\n", "\n  ")))
        if r.returncode:
            raise SystemExit("FAIL: mc2mod %s" % " ".join(cmd))
        return r.stdout

    def new_mod(name):
        mods = os.path.join(out, "mods-" + name)
        tool("new", mods, name)
        return os.path.join(mods, name)

    # -- a new model with other part names, in another unit
    mod = new_mod("model")
    work = os.path.join(out, "edit-model")
    tool("model", "export", MODEL, work, "--game", game)
    g = Gltf(os.path.join(work, "bushwacker.gltf"))
    strip_extras(g.j)
    big = {p["attributes"]["POSITION"] for n in g.j["nodes"] if "mesh" in n and n["name"].lower() in WIDER
           for p in g.j["meshes"][n["mesh"]]["primitives"]}
    if not big:
        raise SystemExit("FAIL: the Bushwacker has none of the parts %s" % (WIDER,))
    for a in big:
        g.floats(a, lambda v: [v[0] * 2, v[1], v[2] * 2])
    with open(os.path.join(work, "map.txt"), "w") as f:
        for i, n in enumerate(g.j["nodes"]):
            f.write("obj%03d=%s\n" % (i, n["name"]))
            n["name"] = "obj%03d" % i
    for root in g.j["scenes"][g.j.get("scene", 0)]["nodes"]:
        g.j["nodes"][root]["scale"] = [0.4] * 3
        if "translation" in g.j["nodes"][root]:
            g.j["nodes"][root]["translation"] = [x * 0.4 for x in g.j["nodes"][root]["translation"]]
    g.save()
    text = tool("model", "import", g.path, mod, "--game", game, "--as", MODEL, "--fit", "--parts",
                "--map", os.path.join(work, "map.txt"))
    if "same as the original" in text:
        problems.append("the changed model came back as the original")
    if text.count("also written: ") != 2:  # the game draws bushwackerl1 at this distance
        problems.append("the far and shadow models were not written")
    tool("check", mod)

    # -- a texture painted elsewhere: JPEG, other size
    mod = new_mod("texture")
    work = os.path.join(out, "edit-texture")
    os.makedirs(work)
    tool("texture", "export", TEXTURE, os.path.join(work, "t.png"), "--game", game)
    original = os.path.join(work, "t.tga")
    tool("fst", "extract", game, TEXTURE, original)
    Image.new("RGB", (300, 200), (255, 255, 255)).save(os.path.join(work, "t.jpg"), quality=95)
    target = os.path.join(mod, "content", *TEXTURE.split("/"))
    os.makedirs(os.path.dirname(target))
    text = tool("texture", "import", os.path.join(work, "t.jpg"), target, "--like", original)
    if "300x200" not in text:
        problems.append("no note about the changed texture size")
    tool("check", mod)

    # -- the walk with the body raised
    mod = new_mod("animation")
    work = os.path.join(out, "edit-anim")
    tool("anim", "export", ANIM, work, "--game", game)
    g = Gltf(os.path.join(work, "bushwackerwalk.gltf"))
    strip_extras(g.j)
    root = next(i for i, n in enumerate(g.j["nodes"]) if n["name"].lower() == "joint_root")
    anim = g.j["animations"][0]
    for ch in anim["channels"]:
        if ch["target"] == {"node": root, "path": "translation"}:
            g.floats(anim["samplers"][ch["sampler"]]["output"], lambda v: [v[0], v[1] + 40, v[2]])
    g.save()
    text = tool("anim", "import", g.path, mod, "--game", game, "--as", ANIM)
    if "same as the original" in text or "warning" in text:
        problems.append("unexpected animation import: " + text)
    tool("check", mod)

    # -- play
    xvfb, display = start_xvfb("800x600")
    script = os.path.join(out, "input.txt")
    with open(script, "w") as f:  # the lance is selected: walk up the hill
        f.write("1 move 405 302\n620 move 400 130\n622 click left\n640 move 60 380\n")

    def play(name):
        shots = os.path.join(out, name)
        os.makedirs(shots)
        env = dict(os.environ, DISPLAY=display, SDL_AUDIODRIVER="dummy", LIBGL_ALWAYS_SOFTWARE="1",
                   MC2_NO_DIALOGS="1", MC2_NO_MOVIES="1",
                   MC2_USER_DIR=prepare_user_dir(game, os.path.join(out, "UserDir", name)))
        cmd = ["./mc2", "-mission", "mc2_01"] + FAST_ARGS + ["-renderer", args.renderer, "-input-script", script,
               "-capture-frames", "%d,%d" % (STAND, WALK), "-capture-dir", shots]
        if name != "base":
            cmd += ["-mods", os.path.join(out, "mods-" + name)]
        with open(os.path.join(out, name + ".log"), "w") as log:
            try:
                status = subprocess.call(cmd, cwd=game, env=env, stdout=log, stderr=subprocess.STDOUT,
                                         timeout=args.timeout)
            except subprocess.TimeoutExpired:
                status = "timeout"
        text = open(os.path.join(out, name + ".log"), errors="replace").read()
        bad = ["%s: log has %s" % (name, w) for w in BAD_WORDS if w in text]
        bad += ["%s: %s" % (name, p) for p in l10n_problems(text)]
        if status != 0:
            bad.append("%s: the game exited with %s" % (name, status))
        return bad

    names = ("base", "model", "texture", "animation")
    try:
        with ThreadPoolExecutor(max_workers=2) as pool:
            for bad in pool.map(play, names):
                problems += bad
    finally:
        xvfb.kill()

    def shot(name, frame):
        return Image.open(os.path.join(out, name, "capture_%06d.png" % frame)).convert("RGB")

    def changed(name, frame, box=None):
        a, b = shot("base", frame), shot(name, frame)
        if box:
            a, b = a.crop(box), b.crop(box)
        d = ImageChops.difference(a, b).convert("L").point(lambda v: 255 if v > 24 else 0)
        return d.histogram()[255], d.getbbox()

    if not problems:
        for name, frame, least in (("model", STAND, 150), ("model", WALK, 150), ("texture", STAND, 150),
                                   ("animation", WALK, 150)):
            n, box = changed(name, frame)
            print("%-10s frame %d: %d pixels differ, %s" % (name, frame, n, box))
            if n < least:
                problems.append("%s: only %d pixels changed at frame %d" % (name, n, frame))
            if n > 20000:
                problems.append("%s: %d pixels changed at frame %d, more than the 'Mechs" % (name, n, frame))
        for name, frame, box in (("model", STAND, WEREWOLF), ("texture", STAND, WEREWOLF),
                                 ("animation", STAND, None)):
            n, where = changed(name, frame, box)
            if n > 20:
                problems.append("%s: %d pixels changed at frame %d where nothing should (%s)" % (name, n, frame, where))
    for p in problems:
        print("FAIL: " + p)
    if not problems:
        print("PASS: changed model, texture and animation show in the game")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
