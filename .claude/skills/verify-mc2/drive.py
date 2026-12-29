#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Drive the real game for a check and keep the evidence.

  drive.py setup [--srcdata DIR]    build, make or refresh game/, language packs
  drive.py doctor                   read only: is build/ + game/ worth driving?
  drive.py flow                     list the flows of scripts/run_flow_tests.py
  drive.py flow NAME... [options]   play those, with a capture every 100 frames
  drive.py run RECIPE [options]     play one input script, headless
  drive.py clean                    stop what crashed runs left, drop user folders

flow options: --every N, --renderer gl|gpu, --language CODE. Flows that go on
from another one's saves bring it along.

run options (each can also stand in the recipe as a line "#: option value"):
  --name NAME        evidence folder build/verify/NAME (default: the recipe's name)
  --frames N         last frame, 30 frames = 1 s of game time (default 1200)
  --every N          a capture every N frames (default 100)
  --mission NAME     start in this mission instead of the main menu
  --user-from NAME   start with the user folder (saves, settings) another run left
  --mods DIR         turn on every mod in this folder (mc2 -mods)
  --language CODE    play in that language pack without choosing it in the game
  --renderer gl|gpu  (default gl)
  --env K=V          repeatable
  --expect TEXT      repeatable: the log must have it
  --expect-file F    repeatable: the user folder must have it (savegame/x.fit)
  --quits            the script ends the game before the last frame

Evidence in build/verify/NAME: capture_NNNNNN.png, sheet.png (all of them in
one labelled picture), game.log, input.txt, result.json, "User Data/".
Exit status 0: the run is clean and every expectation was met.
"""

import argparse
import filecmp
import glob
import json
import os
import random
import shlex
import shutil
import signal
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
BUILD, GAME = os.path.join(REPO, "build"), os.path.join(REPO, "game")
OUT = os.path.join(BUILD, "verify")
STAMP = os.path.join(OUT, ".setup")  # written before the last good build
# built file -> its names in the game folder (the game loads libmc2res.so)
BINARIES = {"mc2": ["mc2"], "out/res/libmc2res_64.so": ["libmc2res.so", "libmc2res_64.so"]}
sys.path.insert(0, os.path.join(REPO, "scripts"))
from log_checks import L10N_ERRORS, SANITIZER_ERRORS, SCRIPT_ERRORS  # noqa: E402
from run_flow_tests import FLOWS  # noqa: E402
from run_screenshot_tests import FAST_ARGS, prepare_user_dir, start_xvfb  # noqa: E402

BAD = ("STOP [", "FATAL", "ASSERT:", "VERIFY:", "MSGBOX:", "Segmentation", "input script: unknown key",
       "[input] no button") + L10N_ERRORS + SCRIPT_ERRORS + SANITIZER_ERRORS


def user_dir(name):
    return os.path.join(OUT, name, "User Data", "MechCommander2")


def stale():
    return [(b, g) for b, names in BINARIES.items() for g in names
            if not os.path.exists(os.path.join(GAME, g)) or
            not filecmp.cmp(os.path.join(BUILD, b), os.path.join(GAME, g), shallow=False)]


def changed_since_build():
    """Sources newer than the last setup or the program. (ninja -n cannot
    tell: it always wants to look at the globbed folders again.)"""
    built = max(os.path.getmtime(f) for f in (STAMP, os.path.join(BUILD, "mc2")) if os.path.exists(f))
    files = subprocess.run(["git", "ls-files", "-co", "--exclude-standard", "CMakeLists.txt", "cmake", "code", "gui",
                            "mclib", "GameOS", "res", "shaders", "data", "localization"],
                           cwd=REPO, capture_output=True, text=True).stdout.splitlines()
    return [f for f in files if os.path.exists(os.path.join(REPO, f)) and
            os.path.getmtime(os.path.join(REPO, f)) > built]


def setup(args):
    def sh(*cmd, **env):
        print("+", " ".join(cmd), flush=True)
        subprocess.check_call(cmd, cwd=REPO, env=dict(os.environ, **env))
    begin = time.time()  # what changes during the build counts as newer
    sh("cmake", "-S", ".", "-B", "build")
    sh("cmake", "--build", "build", "-j", str(os.cpu_count()))
    if not os.path.exists(os.path.join(GAME, "mission.fst")):
        if not os.path.isdir(args.srcdata):
            sys.exit("no game data: GIT_LFS_SKIP_SMUDGE=1 git clone --depth 1 "
                     "https://github.com/alariq/mc2srcdata %s" % args.srcdata)
        sh("scripts/prepare_game_dir.sh", "build", args.srcdata, "game", MC2_PLACEHOLDER_MOVIES="1")
    for built, name in stale():
        # a new file, not a write into one a running game has mapped
        shutil.copy2(os.path.join(BUILD, built), os.path.join(GAME, name + ".new"))
        os.replace(os.path.join(GAME, name + ".new"), os.path.join(GAME, name))
    sh(sys.executable, "scripts/build_language_pack.py", "game", "--all")
    os.makedirs(OUT, exist_ok=True)
    with open(STAMP, "w"):
        pass
    os.utime(STAMP, (begin, begin))
    return doctor(args)


def doctor(_args):
    problems = []

    def check(what, ok, fix):
        print("%-4s %s%s" % ("ok" if ok else "BAD", what, "" if ok else "  -> " + fix))
        if not ok:
            problems.append(what)
    for tool, package in (("Xvfb", "xvfb"), ("xdpyinfo", "x11-utils")):
        check(tool, shutil.which(tool), "apt-get install " + package)
    try:
        import PIL  # noqa: F401
        check("python PIL", True, "")
    except ImportError:
        check("python PIL", False, "apt-get install python3-pil")
    built = all(os.path.exists(os.path.join(BUILD, b)) for b in BINARIES)
    check("build/mc2 exists", built, "drive.py setup")
    if built:
        newer = changed_since_build()
        check("build/ is up to date with the sources", not newer, "drive.py setup (changed: %s)" % ", ".join(newer[:3]))
        check("game/ has the built program and library", not stale(), "drive.py setup")
    check("game data", os.path.exists(os.path.join(GAME, "mission.fst")), "drive.py setup")
    for code in sorted(os.listdir(os.path.join(REPO, "localization"))):
        if os.path.exists(os.path.join(REPO, "localization", code, "language.ini")):
            check("language pack " + code, os.path.exists(os.path.join(GAME, "localization", code, "strings.tsv")),
                  "drive.py setup")
    if built and not problems:
        v = subprocess.run([os.path.join(GAME, "mc2"), "-version"], cwd=GAME, capture_output=True, text=True, timeout=30)
        check("starts: " + v.stdout.strip(), v.returncode == 0, "run game/mc2 -version")
    print("worth driving" if not problems else "NOT worth driving: %d problem(s)" % len(problems))
    return 1 if problems else 0


def parse_run(argv):
    ap = argparse.ArgumentParser(prog="drive.py run")
    ap.add_argument("recipe")
    ap.add_argument("--name")
    ap.add_argument("--frames", type=int, default=1200)
    ap.add_argument("--every", type=int, default=100)
    ap.add_argument("--mission")
    ap.add_argument("--user-from")
    ap.add_argument("--language")
    ap.add_argument("--mods")
    ap.add_argument("--renderer", choices=("gl", "gpu"), default="gl")
    ap.add_argument("--env", action="append", default=[])
    ap.add_argument("--expect", action="append", default=[])
    ap.add_argument("--expect-file", action="append", default=[])
    ap.add_argument("--quits", action="store_true")
    ap.add_argument("--timeout", type=int, default=240)
    path = ap.parse_args(argv).recipe
    if not os.path.exists(path):
        path = os.path.join(HERE, "recipes", path + ("" if path.endswith(".txt") else ".txt"))
    inside = []
    with open(path) as f:
        for line in f:
            if line.startswith("#:"):
                words = shlex.split(line[2:])
                inside += ["--" + words[0]] + words[1:]
    args = ap.parse_args(inside + argv)  # the command line wins
    args.recipe = path
    args.name = args.name or os.path.splitext(os.path.basename(path))[0]
    return args


def started(pid):
    """When the process started; None when it is gone. A pid alone may be reused."""
    try:
        with open("/proc/%d/stat" % pid) as f:
            return f.read().rsplit(")", 1)[1].split()[19]
    except OSError:
        return None


def sheet(work):
    from PIL import Image, ImageDraw
    shots, last = [], None
    for name in sorted(f for f in os.listdir(work) if f.startswith("capture_")):
        image = Image.open(os.path.join(work, name)).convert("RGB")
        if image.tobytes() != last:  # a still screen once
            last = image.tobytes()
            shots.append((name[8:14].lstrip("0"), image.resize((400, 300))))
    if shots:
        out = Image.new("RGB", (4 * 404, (len(shots) + 3) // 4 * 316), "white")
        for i, (label, image) in enumerate(shots):
            x, y = i % 4 * 404, i // 4 * 316
            out.paste(image, (x, y + 14))
            ImageDraw.Draw(out).text((x + 4, y + 1), "frame " + label, fill="black")
        out.save(os.path.join(work, "sheet.png"))


def run(argv):
    args = parse_run(argv)
    if stale():
        sys.exit("game/ does not have the program in build/: drive.py setup")
    work, user = os.path.join(OUT, args.name), user_dir(args.name)
    if args.user_from == args.name:
        sys.exit("--user-from needs another run's name: this one's folder is replaced")
    shutil.rmtree(work, ignore_errors=True)
    if args.user_from:
        if not os.path.isdir(user_dir(args.user_from)):
            sys.exit("no user folder of %r: run that recipe first" % args.user_from)
        shutil.copytree(user_dir(args.user_from), user)
    else:
        prepare_user_dir(GAME, user)
    script = shutil.copy(args.recipe, os.path.join(work, "input.txt"))
    env = dict(os.environ, SDL_AUDIODRIVER="dummy", MC2_NO_DIALOGS="1", MC2_NO_MOVIES="1", MC2_USER_DIR=user,
               MC2_NO_UPDATE_CHECK="1", MC2_TEST_NO_RELAUNCH="1",
               MC2_NET_TEST_PORT=str(random.randrange(40000, 44000, 2)))  # beside other tests and games
    if args.language:
        env["MC2_LANGUAGE"] = args.language
    env.update(e.split("=", 1) for e in args.env)
    frames = sorted(set(range(args.every, args.frames + 1, args.every)) | {args.frames})
    cmd = [os.path.join(GAME, "mc2")] + (["-mission", args.mission] if args.mission else []) + (
        ["-mods", os.path.abspath(args.mods)] if args.mods else []) + FAST_ARGS + [
        "-renderer", args.renderer, "-input-script", script, "-exit-after", str(args.frames),
        "-capture-frames", ",".join(map(str, frames)), "-capture-dir", work]
    xvfb, env["DISPLAY"] = start_xvfb("800x600")
    log_path, begin, pids = os.path.join(work, "game.log"), time.time(), os.path.join(work, "pids.json")
    try:
        with open(log_path, "w") as log:
            game = subprocess.Popen(cmd, cwd=GAME, env=env, stdout=log, stderr=subprocess.STDOUT)
            with open(pids, "w") as f:
                json.dump([[p.pid, started(p.pid)] for p in (game, xvfb)], f)
            try:
                status = game.wait(args.timeout)
            except subprocess.TimeoutExpired:
                status = "timeout"
            finally:
                if game.poll() is None:
                    game.kill()
                    game.wait()
    finally:
        xvfb.kill()
        xvfb.wait()
    os.remove(pids)
    with open(log_path, errors="replace") as f:
        text = f.read()
    problems = [] if status == 0 else ["exit status %s" % status]
    ended = os.path.exists(os.path.join(work, "capture_%06d.png" % args.frames))
    if ended == args.quits:
        problems.append("still running at frame %d" % args.frames if ended else "no capture of frame %d" % args.frames)
    problems += ["log lacks %r" % e for e in args.expect if e not in text]
    problems += ["log has " + l.strip() for l in text.splitlines() if any(b in l for b in BAD)][:8]
    problems += ["no %s in the user folder" % f for f in args.expect_file if not os.path.exists(os.path.join(user, f))]
    sheet(work)
    head = subprocess.run(["git", "describe", "--always", "--dirty"], cwd=REPO, capture_output=True, text=True).stdout.strip()
    with open(os.path.join(work, "result.json"), "w") as f:
        json.dump({"ok": not problems, "problems": problems, "commit": head, "command": cmd,
                   "expected": args.expect + args.expect_file, "seconds": round(time.time() - begin, 1)}, f, indent=1)
    for p in problems:
        print("  " + p)
    if problems:
        print("".join("  | %s\n" % l for l in text.splitlines() if l.startswith("[input]"))[-1500:], end="")
    print("%s %s (%.0f s): %s" % ("ok" if not problems else "FAILED", args.name, time.time() - begin, work))
    return 1 if problems else 0


def flow(argv):
    ap = argparse.ArgumentParser(prog="drive.py flow")
    ap.add_argument("names", nargs="*")
    ap.add_argument("--every", type=int, default=100)
    ap.add_argument("--renderer", choices=("gl", "gpu"), default="gl")
    ap.add_argument("--language")
    args = ap.parse_args(argv)
    if not args.names:
        print("\n".join(FLOWS))
        return 0
    unknown = [n for n in args.names if n not in FLOWS]
    if unknown:
        sys.exit("unknown flows: %s (drive.py flow lists them)" % ", ".join(unknown))
    if stale():
        sys.exit("game/ does not have the program in build/: drive.py setup")
    names = list(args.names)
    for n in names:  # grows: a flow's saves may come from one that needs another
        source = FLOWS[n].get("seed_from")
        if source and source not in names:
            names.append(source)
    os.makedirs(OUT, exist_ok=True)
    cmd = [sys.executable, os.path.join(REPO, "scripts", "run_flow_tests.py"), GAME, "--out", OUT,
           "--only", ",".join(names), "--capture-every", str(args.every), "--renderer", args.renderer] + (
        ["--language", args.language] if args.language else [])
    # its own process group: clean can end the display and games with it
    tests = subprocess.Popen(cmd, cwd=REPO, start_new_session=True)
    pids = os.path.join(OUT, ".flows-%d.json" % tests.pid)
    with open(pids, "w") as f:
        json.dump([tests.pid, started(tests.pid)], f)
    try:
        status = tests.wait()
    except KeyboardInterrupt:
        os.killpg(tests.pid, signal.SIGKILL)
        tests.wait()
        status = 130
    os.remove(pids)
    for n in names:
        if os.path.isdir(os.path.join(OUT, n)):
            sheet(os.path.join(OUT, n))
            print(os.path.join(OUT, n, "sheet.png"))
    return status


def clean(_args):
    for pids in glob.glob(os.path.join(OUT, ".flows-*.json")):
        with open(pids) as f:
            pid, start = json.load(f)
        if start and started(pid) == start:
            os.killpg(pid, signal.SIGKILL)
            print("stopped flow tests", pid)
        os.remove(pids)
    for name in sorted(n for n in os.listdir(OUT) if n[0] != ".") if os.path.isdir(OUT) else []:
        pids = os.path.join(OUT, name, "pids.json")
        if os.path.exists(pids):
            with open(pids) as f:
                for pid, start in json.load(f):
                    if start and started(pid) == start:
                        os.kill(pid, signal.SIGKILL)
                        print("stopped", pid, "of", name)
            os.remove(pids)
        for folder, folders, _files in os.walk(os.path.join(OUT, name)):  # net tests have one per game
            if "User Data" in folders:
                folders.remove("User Data")
                shutil.rmtree(os.path.join(folder, "User Data"), ignore_errors=True)
    print("evidence stays in", OUT)
    return 0


def main():
    if len(sys.argv) > 2 and sys.argv[1] == "run" and "-h" not in sys.argv:
        return run(sys.argv[2:])
    if len(sys.argv) > 1 and sys.argv[1] == "flow" and "-h" not in sys.argv:
        return flow(sys.argv[2:])
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("command", choices=("setup", "doctor", "clean"))
    ap.add_argument("--srcdata", default=os.path.join(os.path.dirname(REPO), "mc2srcdata"))
    args = ap.parse_args()
    return {"setup": setup, "doctor": doctor, "clean": clean}[args.command](args)


if __name__ == "__main__":
    sys.exit(main())
