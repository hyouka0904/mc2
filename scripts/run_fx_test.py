#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Weapon effects changed in mods show up in the game (F17).

    run_fx_test.py <game_dir> [--tool build/out/tools/mc2mod/mc2mod]
                   [--renderer gl|gpu] [--out DIR] [--timeout S]

The lance of mc2_01 is ordered (bot interface) to attack a point on the
airfield while the camera looks at it, once without a mod and once with
each of these, made with mc2mod:

  laser   one weapon's look: the large laser's beam is green
  ppc     one effect: PPC_Miss exported, green and with more particles
  boom    a picture sequence plays where missiles land
  all     the three as separate mods

Each mod's colour must show up only with that mod and with "all", the units
must end where they end without mods (effects are only pictures), and the logs must stay clean.
"""

import argparse
import os
import random
import re
import shutil
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mc2bot  # noqa: E402
from log_checks import l10n_problems  # noqa: E402
from run_bot_test import connect  # noqa: E402
from run_screenshot_tests import FAST_ARGS, REPO, prepare_user_dir, start_xvfb  # noqa: E402

BAD_WORDS = ("STOP", "FATAL", "ASSERT", "MSGBOX", "Segmentation", "crash:")
ORDER_AT, END = 600, 1240
FRAMES = range(1040, 1236, 5)
TARGET = (2850.0, -900.0)
VIEW = (121, 528)  # of the target on the minimap
SCENE = (0, 100, 800, 390)  # without the interface
MODS = ("laser", "ppc", "boom")


def count(image, name):
    """Pixels of the green of laser and ppc, or the purple of boom."""
    n = 0
    data = image.tobytes()
    for r, g, b in zip(data[::3], data[1::3], data[2::3]):
        if name == "green":
            n += g > 200 and r < 170 and b < 170 and g - max(r, b) > 60
        else:
            n += r > 190 and b > 190 and g < 100
    return n


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("game_dir")
    ap.add_argument("--tool", default=os.path.join(REPO, "build", "out", "tools", "mc2mod", "mc2mod"))
    ap.add_argument("--renderer", default="gl")
    ap.add_argument("--out", default="fx_test")
    ap.add_argument("--timeout", type=int, default=240)
    args = ap.parse_args()
    try:
        from PIL import Image, ImageDraw
    except ImportError:
        print("SKIP: Pillow is not installed")
        return 0
    game, out = os.path.abspath(args.game_dir), os.path.abspath(args.out)
    shutil.rmtree(out, ignore_errors=True)
    os.makedirs(out)
    problems = []

    def tool(*a):
        r = subprocess.run([args.tool] + list(a), stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        if r.returncode:
            raise SystemExit("FAIL: mc2mod %s: %s" % (" ".join(a), r.stdout))
        return r.stdout

    # -- the whole library unpacked and packed is the same file
    tool("fx", "unpack", os.path.join(out, "unpacked"), "--game", game)
    tool("fx", "pack", os.path.join(out, "unpacked"), os.path.join(out, "mc2.fx"))
    tool("fst", "extract", game, "data/effects/mc2.fx", os.path.join(out, "original.fx"))
    with open(os.path.join(out, "mc2.fx"), "rb") as a, open(os.path.join(out, "original.fx"), "rb") as b:
        if a.read() != b.read():
            problems.append("mc2.fx unpacked and packed is not the same")

    # -- the mods
    for name in MODS:
        tool("new", os.path.join(out, "mods-" + name), name)
    mods = {name: os.path.join(out, "mods-" + name, name) for name in MODS}
    tool("fx", "weapon", mods["laser"], "Large Laser", "MiddleRGB=0x00ff00", "MidEdgeRGB=0x00ff00", "BulgeWidth=8",
         "--game", game)

    work = os.path.join(out, "edit")
    tool("fx", "export", "PPC_Miss", work, "--game", game)
    path = os.path.join(work, "effect.txt")
    with open(path) as f:
        text = f.read()
    blocks = re.split(r"(?m)^(?=\[)", text)
    for i, block in enumerate(blocks):
        if block.startswith(("[Flare]", "[Fireball]", "[Dirt_Clods]")):
            block = re.sub(r"(?m)^(red|blue) = .*$", r"\1 = 0", block)
            block = re.sub(r"(?m)^green = .*$", "green = 1", block)
            blocks[i] = re.sub(r"(?m)^(start_count|max_count) = .*$", r"\1 = 60", block)
    with open(path, "w") as f:
        f.write("".join(blocks))
    tool("fx", "import", work, mods["ppc"], "--game", game)

    pictures = os.path.join(out, "pictures")  # as a render of an explosion, one per frame
    os.makedirs(pictures)
    for i in range(16):
        im = Image.new("RGBA", (128, 128), (0, 0, 0, 0))
        r = 8 + 3 * i
        ImageDraw.Draw(im).ellipse((64 - r, 64 - r, 64 + r, 64 + r), fill=(255, 0, 255, 255 - 8 * i))
        im.save(os.path.join(pictures, "boom_%04d.png" % i))
    tool("fx", "sequence", pictures, mods["boom"], "--name", "Test_Boom", "--fps", "16", "--height", "50",
         "--game", game, "--weapon", "LRM", "--as", "miss")

    for name in MODS:
        tool("check", mods[name])
        shutil.copytree(mods[name], os.path.join(out, "mods-all", name))
    files = sorted(os.path.relpath(os.path.join(d, f), mods["ppc"]).replace(os.sep, "/")
                   for d, _, fs in os.walk(os.path.join(mods["ppc"], "content")) for f in fs)
    if files != ["content/data/effects/ppc_miss.fx"]:
        problems.append("the changed effect's mod holds %s" % files)

    # -- play
    xvfb, display = start_xvfb("800x600")
    script = os.path.join(out, "input.txt")
    with open(script, "w") as f:
        f.write("1 move 405 302\n700 move %d %d\n704 click left\n720 move 405 302\n" % VIEW)
    names = ("base",) + MODS + ("all",)
    ends = {}

    def play(name):
        shots = os.path.join(out, name)
        os.makedirs(shots)
        port = random.randrange(38000, 42000) // 8 * 8 + names.index(name)
        user = prepare_user_dir(game, os.path.join(out, "UserDir", name))
        for cfg in ("options.cfg", "orgprefs.cfg"):  # the lowest settings leave out hits on the ground
            with open(os.path.join(user, cfg), newline="") as f:
                text = f.read()
            with open(os.path.join(user, cfg), "w", newline="") as f:
                f.write(re.sub(r"(UseNonWeaponEffects = )\w+", r"\1TRUE", text))
        env = dict(os.environ, DISPLAY=display, SDL_AUDIODRIVER="dummy", LIBGL_ALWAYS_SOFTWARE="1",
                   MC2_NO_DIALOGS="1", MC2_NO_MOVIES="1",
                   MC2_USER_DIR=user)
        cmd = ["./mc2", "-mission", "mc2_01"] + FAST_ARGS + \
              ["-renderer", args.renderer, "-input-script", script, "-bot-port", str(port),
               "-capture-frames", ",".join(map(str, FRAMES)), "-capture-dir", shots, "-exit-after", "100000"]
        if name != "base":
            cmd += ["-mods", os.path.join(out, "mods-" + name)]
        bad = []
        log_path = os.path.join(out, name + ".log")
        with open(log_path, "w") as log:
            proc = subprocess.Popen(cmd, cwd=game, env=env, stdout=log, stderr=subprocess.STDOUT)
            try:
                c = connect(port, proc, time.time() + args.timeout)
                tick = 0
                while tick < END:
                    n = 20 if tick < FRAMES[0] - 20 else 5  # one picture per step
                    c.step(n)
                    tick += n
                    if tick == ORDER_AT:
                        own = [u["id"] for u in c.observe()["units"] if u["contact"] == mc2bot.CONTACT_OWN]
                        answer = c.orders([mc2bot.order(own, mc2bot.ATTACK_POINT, *TARGET)])
                        if any(answer):
                            bad.append("%s: order refused: %s" % (name, answer))
                ends[name] = [(u["id"], u["x"], u["y"]) for u in c.observe()["units"]]
                c.quit()
                proc.wait(timeout=60)
            except Exception as e:  # noqa: BLE001 - every failure is reported with the log
                bad.append("%s: %s: %s" % (name, type(e).__name__, e))
            finally:
                if proc.poll() is None:
                    proc.kill()
                    proc.wait()
        with open(log_path, errors="replace") as f:
            text = f.read()
        bad += ["%s: log has %s" % (name, w) for w in BAD_WORDS if w in text]
        bad += ["%s: %s" % (name, p) for p in l10n_problems(text)]
        bad += ["%s: %s" % (name, line) for line in text.splitlines() if "[mods]" in line and "skipped" in line]
        for want, who in (("effect replaced: data/effects/ppc_miss.fx", "ppc"),
                          ("effect added: data/effects/test_boom.fx", "boom")):
            if (want in text) != (name in (who, "all")):
                bad.append("%s: '%s' %s in the log" % (name, want, "is" if want in text else "is not"))
        return bad

    try:
        with ThreadPoolExecutor(max_workers=2) as pool:
            for bad in pool.map(play, names):
                problems += bad
    finally:
        xvfb.kill()

    if not problems:
        def seen(name, colour):
            total = 0
            for frame in FRAMES:
                path = os.path.join(out, name, "capture_%06d.png" % frame)
                if not os.path.exists(path):
                    problems.append("%s: no capture of frame %d" % (name, frame))
                    return 0
                total += count(Image.open(path).convert("RGB").crop(SCENE), colour)
            return total

        for colour, by in (("green", ("laser", "ppc")), ("purple", ("boom",))):
            n = {name: seen(name, colour) for name in names}
            print("%-6s pixels %s" % (colour, n))
            for name in names[1:]:
                n[name] -= n["base"]  # health bars are green too
            for name in names[1:]:
                has = name == "all" or name in by
                if has and n[name] < 200:
                    problems.append("%s: only %d changed pixels" % (name, n[name]))
                if not has and abs(n[name]) > 60:
                    problems.append("%s: %d pixels of a mod that is not loaded" % (name, n[name]))
            if colour == "green" and n["all"] <= max(n["laser"], n["ppc"]):
                problems.append("laser and ppc do not add up")
        for name in names:
            if ends[name] != ends["base"]:
                problems.append("%s: the units are not where they are without the mod" % name)
    for p in problems:
        print("FAIL: " + p)
    if not problems:
        print("PASS: changed effects, a picture sequence and weapon looks show in the game")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
