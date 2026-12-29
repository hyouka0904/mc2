#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Deterministic screenshot tests.

    run_screenshot_tests.py <game_dir> <out_dir> [--update] [--only NAME...]
                            [--renderer gl|gpu] [--gpu-validation] [--language CODE]
                            [--jobs N]

Runs the game headless (Xvfb, Mesa software GL, dummy audio) in fixed-step
mode for every row of tests/golden/manifest.txt, saves the captured frames
to <out_dir>, then compares them with the golden images in tests/golden
(see compare_screenshots.py for thresholds). Heat maps of failing images go
to <out_dir>/diff.

--update          copy the new captures over the golden images instead of comparing
--only            restrict to the named images
--renderer        graphics backend passed to the game (default gl). The golden
                  images come from the OpenGL backend; the SDL3 GPU backend
                  (Vulkan on Mesa lavapipe) is compared against the same images.
--gpu-validation  run the SDL3 GPU backend with the Vulkan validation layers
                  and fail if any validation message is logged
--language CODE   the rows of tests/golden/l10n/manifest.txt in that language
                  pack (MC2_LANGUAGE), compared with tests/golden/l10n/CODE
--jobs N          game runs at a time (default: the number of CPUs); each run
                  starts from its own fresh user folder

Exit status: 0 pass, 1 mismatch or capture failure, 2 setup error.
"""

import argparse
import os
import random
import re
import shlex
import shutil
import subprocess
import sys
import tempfile
import time
from collections import OrderedDict
from concurrent.futures import ThreadPoolExecutor

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
GOLDEN = os.path.join(REPO, "tests", "golden")
sys.path.insert(0, os.path.join(REPO, "scripts"))
import compare_screenshots  # noqa: E402
from log_checks import l10n_problems  # noqa: E402

FIXED_ARGS = ["-fixedstep", "33", "-seed", "1", "-windowed"]
# Frames that are not captured run all of the game's code but are not drawn:
# software rendering is most of a headless run's time, and every frame is
# drawn from scratch, so captures look the same either way.
FAST_ARGS = FIXED_ARGS + ["-draw-captures-only"]


# Colours the project draws itself (drawRect, the untextured gos_vertex
# path), checked pixel by pixel: the screens are written in ARGB, and a
# shader or code that swaps red and blue (the gos_vertex.frag bug, or BGR
# constants written to hide it) fails here even when --update would take it.
# Also small spots the whole-image comparison would let pass.
# image: [((x, y), (r, g, b), what)]
PIXEL_CHECKS = {
    "tutorial_card": [((21, 90), (255, 208, 0), "tutorial frame, ARGB 0xffffd000 (yellow)"),
                      ((100, 136), (255, 148, 30), "tutorial card border, ARGB 0xffff941e (orange)")],
    # (too small for the whole-image comparison)
    "info_window": [((16, 493), (110, 124, 0), "second line of the first weapon's name"),
                    ((17, 501), (110, 124, 0), "the next weapon right under it"),
                    ((22, 554), (194, 155, 0), "Jump Jets first in the equipment (not \"undefined\")"),
                    ((16, 571), (194, 155, 0), "Sensor second")],
    "options_color": [((489, 353), (187, 187, 187), "grey metal of the preview 'mech, lit white")],
}


def pixel_problems(name, path):
    checks = PIXEL_CHECKS.get(name)
    if not checks:
        return []
    with compare_screenshots.Image.open(path) as img:
        img = img.convert("RGB")
        problems = []
        for (x, y), want, what in checks:
            got = img.getpixel((x, y))
            if max(abs(a - b) for a, b in zip(got, want)) > 8:
                problems.append("%s: pixel %d,%d is %s, expected %s (%s)" % (name, x, y, got, want, what))
        return problems


def prepare_user_dir(game_dir, user_dir):
    """A fresh user data directory (MC2_USER_DIR) with the low settings
    preset, which the golden images were made with; a first launch without
    options.cfg would start with the high preset. Callers give it a name
    with upper case letters, like the real ~/.local/share/MechCommander2."""
    shutil.rmtree(user_dir, ignore_errors=True)
    os.makedirs(user_dir)
    for name in ("options.cfg", "orgprefs.cfg"):
        shutil.copy(os.path.join(game_dir, "minprefs.cfg"), os.path.join(user_dir, name))
    return user_dir


def read_manifest(path):
    rows = []
    with open(path) as f:
        for line_no, line in enumerate(f, 1):
            line = line.split("#", 1)[0].strip()
            if not line:
                continue
            parts = shlex.split(line)
            if len(parts) < 2 or not parts[1].isdigit():
                raise SystemExit("%s:%d: expected '<name> <frame> [args]'" % (path, line_no))
            rest = parts[2:]
            # leading NAME=value words are environment variables of that run
            env = []
            while rest and re.match(r"^[A-Z][A-Z0-9_]*=", rest[0]):
                env.append(rest.pop(0))
            args = [os.path.join(GOLDEN, a[1:]) if a.startswith("@") else a for a in rest]
            rows.append((parts[0], int(parts[1]), env + args))
    return rows


def start_xvfb(screen):
    """A private Xvfb on a display number the server picks itself (-displayfd).

    Picking a random number and probing it with xdpyinfo raced with parallel
    test runs: when the number was taken, our Xvfb quit, the probe reached
    the other run's server, and the game died with it (Xlib exits with 1 on
    a lost connection) when that run finished."""
    for _ in range(3):
        read_fd, write_fd = os.pipe()
        proc = subprocess.Popen(["Xvfb", "-displayfd", str(write_fd), "-screen", "0", screen + "x24",
                                 "-nolisten", "tcp", "-noreset"], pass_fds=(write_fd,),
                                stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        os.close(write_fd)
        with os.fdopen(read_fd) as f:
            number = f.readline().strip()  # empty when the server quits
        if number.isdigit():
            display = ":" + number
            if subprocess.call(["xdpyinfo", "-display", display],
                               stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL) == 0:
                return proc, display
        proc.kill()
        proc.wait()
    raise SystemExit("could not start Xvfb")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("game_dir")
    ap.add_argument("out_dir")
    ap.add_argument("--update", action="store_true")
    ap.add_argument("--only", nargs="*")
    ap.add_argument("--timeout", type=int, default=900)
    ap.add_argument("--jobs", type=int, default=os.cpu_count() or 2, help="game runs at a time")
    # The game window is 800x600; a screen of the same size keeps captures
    # identical whether or not the window manager honours fullscreen.
    ap.add_argument("--screen", default="800x600")
    ap.add_argument("--renderer", choices=["gl", "gpu"], default="gl")
    ap.add_argument("--gpu-validation", action="store_true")
    ap.add_argument("--draw-every-frame", action="store_true",
                    help="draw the frames that are not captured too (slower)")
    ap.add_argument("--language", metavar="CODE",
                    help="the language pack's rows (golden/l10n/manifest.txt) against golden/l10n/CODE")
    ap.add_argument("--gpu-shapes", action="store_true",
                    help="draw 3D models with the GPU path (-gpu-shapes)")
    args = ap.parse_args()

    for tool in ("Xvfb", "xdpyinfo"):
        if not shutil.which(tool):
            print("missing %s (install xvfb x11-utils)" % tool)
            return 2

    game_dir = os.path.abspath(args.game_dir)
    out_dir = os.path.abspath(args.out_dir)
    os.makedirs(out_dir, exist_ok=True)

    golden_dir = GOLDEN
    manifest = os.path.join(GOLDEN, "manifest.txt")
    if args.language:
        if not os.path.isfile(os.path.join(game_dir, "localization", args.language, "strings.tsv")):
            print("language pack %s is not in the game directory (scripts/build_language_pack.py)" % args.language)
            return 2
        golden_dir = os.path.join(GOLDEN, "l10n", args.language)
        manifest = os.path.join(GOLDEN, "l10n", "manifest.txt")
        os.makedirs(golden_dir, exist_ok=True)
    rows = read_manifest(manifest)
    if args.only:
        rows = [r for r in rows if r[0] in args.only]

    runs = OrderedDict()  # args tuple -> [(name, frame)]
    for name, frame, game_args in rows:
        runs.setdefault(tuple(game_args), []).append((name, frame))

    xvfb, display = start_xvfb(args.screen)
    shutil.rmtree(os.path.join(out_dir, "UserDir"), ignore_errors=True)
    env = dict(os.environ, DISPLAY=display, SDL_AUDIODRIVER="dummy", LIBGL_ALWAYS_SOFTWARE="1",
               MC2_NO_DIALOGS="1", MC2_NO_MOVIES="1",  # frames independent of the movie files
               MC2_DEBUG_KEYS="1")  # campaign_screens wins its mission with Ctrl+Alt+Shift+W
    # the tutorial rows host a LAN room: a port of its own, so that runs in
    # parallel (run_e2e.py: gl and gpu) do not meet on the default one
    env.setdefault("MC2_NET_TEST_PORT", str(random.randrange(20000, 24000, 2)))
    if args.gpu_validation:
        env["MC2_GPU_DEBUG"] = "1"
    if args.language:
        env["MC2_LANGUAGE"] = args.language
    fixed_args = (FIXED_ARGS if args.draw_every_frame else FAST_ARGS) + ["-renderer", args.renderer]
    if args.gpu_shapes:
        fixed_args.append("-gpu-shapes")
    def run_one(run_index, game_args, shots):
        """One game run; returns (failed, report lines)."""
        lines, bad = [], False
        frames = ",".join(str(f) for _, f in shots)
        label = " ".join(game_args) or "(no arguments)"
        lines.append("run %d/%d: %s  frames %s" % (run_index + 1, len(runs), label, frames))
        tmp = tempfile.mkdtemp(prefix="mc2cap")
        # each run starts from its own copy of the user folder (runs go side
        # by side)
        run_env = dict(env, MC2_USER_DIR=prepare_user_dir(
            game_dir, os.path.join(out_dir, "UserDir", "Run%02d" % (run_index + 1))))
        run_args = []
        for a in game_args:
            if re.match(r"^[A-Z][A-Z0-9_]*=", a):
                name, value = a.split("=", 1)
                run_env[name] = value
            else:
                run_args.append(a)
        cmd = ["./mc2"] + run_args + fixed_args + ["-capture-frames", frames, "-capture-dir", tmp]
        log_path = os.path.join(out_dir, "run%02d.log" % (run_index + 1))
        with open(log_path, "w") as log:
            try:
                status = subprocess.call(cmd, cwd=game_dir, env=run_env, stdout=log,
                                         stderr=subprocess.STDOUT, timeout=args.timeout)
            except subprocess.TimeoutExpired:
                status = "timeout"
        if status != 0:
            lines.append("  FAIL: game exited with %s (log: %s)" % (status, log_path))
            bad = True
        for p in l10n_problems(open(log_path, errors="replace").read()):
            lines.append("  FAIL: " + p)
            bad = True
        if args.gpu_validation:
            with open(log_path, errors="replace") as log:
                messages = [l.strip() for l in log if "Validation" in l or "VUID-" in l]
            if messages:
                lines.append("  FAIL: %d Vulkan validation messages, first: %s" % (len(messages), messages[0][:300]))
                bad = True
        for name, frame in shots:
            src = os.path.join(tmp, "capture_%06d.png" % frame)
            if os.path.exists(src):
                shutil.move(src, os.path.join(out_dir, name + ".png"))
                for p in pixel_problems(name, os.path.join(out_dir, name + ".png")):
                    lines.append("  FAIL: " + p)
                    bad = True
            else:
                lines.append("  FAIL: %s (frame %d) was not captured" % (name, frame))
                bad = True
        shutil.rmtree(tmp, ignore_errors=True)
        return bad, lines

    failed = False
    try:
        with ThreadPoolExecutor(max_workers=max(1, args.jobs)) as pool:
            results = list(pool.map(lambda item: run_one(item[0], *item[1]), enumerate(runs.items())))
        for bad, lines in results:
            print("\n".join(lines))
            failed = failed or bad
    finally:
        xvfb.kill()

    names = [r[0] for r in rows]
    if args.update:
        for name in names:
            src = os.path.join(out_dir, name + ".png")
            if os.path.exists(src):
                shutil.copy(src, os.path.join(golden_dir, name + ".png"))
        print("updated %d golden images in %s" % (len(names), golden_dir))
        return 1 if failed else 0

    # compare only the selected images
    with tempfile.TemporaryDirectory() as sel:
        for name in names:
            g = os.path.join(golden_dir, name + ".png")
            if os.path.exists(g):
                os.symlink(g, os.path.join(sel, name + ".png"))
            else:
                print("MISSING golden image %s.png (run with --update)" % name)
                failed = True
        result = compare_screenshots.main([sel, out_dir, "--diff-dir", os.path.join(out_dir, "diff")])
    return 1 if (failed or result) else 0


if __name__ == "__main__":
    sys.exit(main())
