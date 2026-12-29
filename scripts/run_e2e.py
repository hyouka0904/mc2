#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Every end-to-end test of the game, run in parallel.

    run_e2e.py <game_dir> [--out DIR] [--renderers gl,gpu] [--jobs N]
               [--srcdata DIR] [--only PATTERN,...] [--shard I/N] [--list]

The suites are not listed by hand: every screenshot run, every UI flow
(run_flow_tests.FLOWS) and every LAN scenario (run_net_test.SCENARIOS) is
picked up, so a new flow or scenario runs here (and in CI) without further
changes:

  smoke-<r>        scripts/smoke_test.sh (real time, 10 s of mission mc2_01)
  shots-<r>        scripts/run_screenshot_tests.py (gpu: Vulkan validation)
  flows-<r>-<n>    scripts/run_flow_tests.py, in parts
  net-<scenario>   scripts/run_net_test.py (OpenGL; own UDP port each)
  net-<s>-lossy    the same with 100 ms lag and 3 % loss (LOSSY_SCENARIOS)
  bot, replay      scripts/run_bot_test.py, run_replay_test.py
  coop-bot         scripts/run_coop_bot_test.py (scripted players clear coop01)
  gen-bot[-defense] the same on generated maps (M4), alone and in pairs
  gen-bot-escort|salvage|recon  the M5 co-op missions on generated maps
  rogue-assault    a roguelike run (M6): two levels in a pair, money carried on
  rogue-defense    a defense run from a saved level 3: the host picks a curse
  versus-bot       two-player versus (M7): capture and annihilate, host bot wins
  versus-solo      versus alone (M7): the map's AI lance plays the empty side
  versus-hand      the hand-made versus maps pvp01 (capture), pvp02 (annihilate), two players
  selfplay         two mc2gym scripted bots, one per team, headless and
                   without a display, twice: same state hashes (M8 A7)
  modkit           a model, a texture and an animation edited outside and imported
                   with mc2mod show in a mission (F16)
  fx               effects, weapon looks and a picture sequence changed in mods
                   show in a mission (F17)
  shots-<code>     run_screenshot_tests.py --language <code> for each
                   language pack in the game directory (its own images)

for each renderer r of --renderers. gpu plays translated, gl in English,
and every LAN scenario has its client (or its only game) translated, with
the text not yet translated marked as well (MC2_L10N_MARK), so any shown
text used as a file name, and translated text that overflows its box,
fails a job (scripts/log_checks.py). The
translated jobs take the language packs in the game directory in turn
(none is named here), so each language runs some of them and more
languages add no jobs. A pack of the source tree missing from the game
directory (scripts/build_language_pack.py --all) is reported as skipped.
The jobs share --jobs CPUs (default:
all): a LAN scenario counts as two (host and client), a flow suite as
two; a job may start on one free CPU even if it counts as two. --srcdata (github.com/alariq/mc2srcdata) first writes the generated
maps that net-genmap and net-stress need (scripts/genmap_poc.py); without
it, those scenarios use maps already in the game directory or are
reported as skipped.

--only takes shell patterns (net-*, flows-gl-*). --shard I/N runs the I-th
of N parts (1-based, balanced by the usual run time) so that CI can spread
the jobs over machines. Each job writes <out>/<job>/ and <out>/<job>.log;
the summary lists every job with its time, and the exit status is 1 if any
job failed or was skipped for a missing map.
"""

import argparse
import fnmatch
import os
import subprocess
import sys
import tempfile
import threading
import time

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(REPO, "scripts"))
import run_net_test  # noqa: E402

# LAN scenarios also played with 100 ms lag and 3 % loss (T2)
LOSSY_SCENARIOS = ("battle", "coop", "reconnect")
from check_translations import languages as source_languages  # noqa: E402

PY = sys.executable

# Seconds each job usually takes on a CI runner (4 CPUs), to balance shards
# and start the long ones first. Unknown jobs count as 50.
TYPICAL = {"net-stress": 48, "coop-bot": 58, "gen-bot": 44, "versus-hand": 42, "rogue-assault": 41,
           "replay": 39, "net-reconnect-lossy": 38, "net-reconnect": 37, "flows-gl-1": 49,
           "flows-gl-2": 38, "flows-gl-3": 50, "flows-gpu-1": 50, "flows-gpu-2": 41, "flows-gpu-3": 62,
           "versus-bot": 35, "gen-bot-escort": 33, "net-ammo": 30, "net-battle": 30,
           "net-battle-lossy": 30, "net-mission": 30, "net-classic_ammo": 29, "net-groupspeed": 28,
           "net-hostlost": 28, "net-coop": 27, "net-coop-lossy": 27, "net-genmap": 27,
           "net-logistics": 26, "net-support": 26, "net-away": 25, "net-rejoin": 25, "versus-solo": 25,
           "gen-bot-recon": 23, "net-kick": 23, "net-abort": 22, "net-solo": 22, "fx": 21,
           "rogue-defense": 21, "selfplay": 19, "net-effects": 18, "net-gamemods": 17, "net-chat": 16, "net-boot": 14,
           "gen-bot-defense": 15, "gen-bot-salvage": 15, "net-tutorial": 15, "shots-gpu": 15,
           "smoke-gl": 13, "smoke-gpu": 13, "net-version": 11, "logic-steps": 10, "shots-gl": 9,
           "shots-zh-TW": 7, "bot": 6, "modkit": 5}


# The flows of a renderer are this many jobs, so that shards can share them
FLOW_PARTS = 3

# Mesa's software renderers start a thread per CPU in every game; one each
# keeps a job's CPU count true (the captures do not change)
JOB_ENV = dict(os.environ, LP_NUM_THREADS="1")


class Job:
    def __init__(self, name, cmd, cpus=1, needs_maps=False):
        self.name, self.cmd, self.cpus, self.needs_maps = name, cmd, cpus, needs_maps
        self.status = self.seconds = None

    @property
    def typical(self):
        return TYPICAL.get(self.name, 50)


def installed_languages(game_dir):
    """Language packs the game can use (as gos_ListLanguages: language.ini
    and strings.tsv), English left out."""
    base = os.path.join(game_dir, "localization")
    if not os.path.isdir(base):
        return []
    return sorted(c for c in os.listdir(base)
                  if all(os.path.isfile(os.path.join(base, c, f)) for f in ("language.ini", "strings.tsv")))


def all_jobs(game_dir, out, renderers, smoke_seconds, frame_pace=3):
    jobs = []
    packs = installed_languages(game_dir)
    turn = [0]

    def next_language():
        """The packs in turn, so every language plays some of the jobs."""
        if not packs:
            return None
        turn[0] += 1
        return packs[(turn[0] - 1) % len(packs)]

    script = lambda name: os.path.join(REPO, "scripts", name)  # noqa: E731
    for r in renderers:
        # gpu plays translated, gl in English: each flow once per language
        # kind, so translated text used as a file name shows up
        code = next_language() if r == "gpu" else None
        lang = ["MC2_LANGUAGE=" + code, "MC2_L10N_MARK=1"] if code else []
        jobs.append(Job("smoke-" + r, ["env"] + lang + ["MC2_SMOKE_OUT=" + os.path.join(out, "smoke-" + r),
                                       "MC2_SMOKE_ARGS=-renderer " + r,
                                       script("smoke_test.sh"), game_dir, "mc2_01", str(smoke_seconds)]))
        shots = [PY, script("run_screenshot_tests.py"), game_dir, os.path.join(out, "shots-" + r),
                 "--renderer", r, "--jobs", "2"]
        if r == "gpu":
            shots.append("--gpu-validation")
        jobs.append(Job("shots-" + r, shots, cpus=2))
        for part in range(1, FLOW_PARTS + 1):
            name = "flows-%s-%d" % (r, part)
            jobs.append(Job(name, [PY, script("run_flow_tests.py"), game_dir, "--renderer", r,
                                   "--part", "%d/%d" % (part, FLOW_PARTS),
                                   "--out", os.path.join(out, name), "--jobs", "2"] +
                            (["--language", code] if code else []), cpus=2))
    # drawing does not change the simulation (-logic-steps 1, 2, 3)
    jobs.append(Job("logic-steps", [PY, script("run_logic_steps_test.py"), game_dir,
                                    "--out", os.path.join(out, "logic-steps")]))
    jobs.append(Job("bot", [PY, script("run_bot_test.py"), game_dir, "--out", os.path.join(out, "bot")]))
    jobs.append(Job("replay", [PY, script("run_replay_test.py"), game_dir, "--out", os.path.join(out, "replay")]))
    jobs.append(Job("coop-bot", [PY, script("run_coop_bot_test.py"), game_dir, "--out", os.path.join(out, "coop-bot")]))
    # generated maps (M4): an assault map alone and in pairs (both machines make it), a defense map alone
    jobs.append(Job("gen-bot", [PY, script("run_coop_bot_test.py"), game_dir, "--map", "gen1_a00000099_02",
                                "--port", "29740", "--out", os.path.join(out, "gen-bot")]))
    jobs.append(Job("gen-bot-defense", [PY, script("run_coop_bot_test.py"), game_dir, "--map", "gen1_d00000007_02",
                                        "--players", "1", "--port", "29770",
                                        "--out", os.path.join(out, "gen-bot-defense")]))
    # M5: escort in a pair (host drives the convoy, the client sees it), salvage and recon alone
    for name, mapname, players, port in (("gen-bot-escort", "gen1_e00000002_03", "2", "29800"),
                                         ("gen-bot-salvage", "gen1_s00000002_03", "1", "29830"),
                                         ("gen-bot-recon", "gen1_r00000002_03", "1", "29860")):
        jobs.append(Job(name, [PY, script("run_coop_bot_test.py"), game_dir, "--map", mapname,
                               "--players", players, "--port", port, "--out", os.path.join(out, name)]))
    # M6: a run's levels one after another (the host's user folder carried over)
    jobs.append(Job("rogue-assault", [PY, script("run_coop_bot_test.py"), game_dir, "--rogue", "assault",
                                      "--players", "2", "--levels", "2", "--port", "30100",
                                      "--out", os.path.join(out, "rogue-assault")]))
    jobs.append(Job("rogue-defense", [PY, script("run_coop_bot_test.py"), game_dir, "--rogue", "defense",
                                      "--players", "1", "--levels", "1", "--start-level", "3", "--port", "30150",
                                      "--out", os.path.join(out, "rogue-defense")]))
    # M7: both versus modes; the machines must agree on the points and bars
    jobs.append(Job("versus-bot", [PY, script("run_versus_bot_test.py"), game_dir, "--port", "30200",
                                   "--out", os.path.join(out, "versus-bot")]))
    jobs.append(Job("versus-solo", [PY, script("run_versus_bot_test.py"), game_dir, "--solo", "--port", "30250",
                                    "--out", os.path.join(out, "versus-solo")]))
    jobs.append(Job("versus-hand", [PY, script("run_versus_bot_test.py"), game_dir, "--hand", "--port", "30300",
                                    "--out", os.path.join(out, "versus-hand")]))
    # M8 A7: a headless self-play game, played twice, must give the same hashes
    jobs.append(Job("selfplay", [PY, script("run_selfplay_test.py"), game_dir,
                                 "--out", os.path.join(out, "selfplay")]))
    # F16: files edited outside, imported into mods and played
    jobs.append(Job("modkit", [PY, script("run_modkit_test.py"), game_dir, "--out", os.path.join(out, "modkit")]))
    # F17: effects changed in mods, seen while the lance fires
    jobs.append(Job("fx", [PY, script("run_fx_test.py"), game_dir, "--out", os.path.join(out, "fx")], cpus=2))
    for code in packs:
        # each pack's own screens (tests/golden/l10n/<code>), as players see them
        jobs.append(Job("shots-" + code, [PY, script("run_screenshot_tests.py"), game_dir,
                                          os.path.join(out, "shots-" + code), "--language", code,
                                          "--jobs", "2"], cpus=2))
    # a slower frame pace (sanitizer builds) makes the LAN games longer
    net_timeout = 900 * max(1, frame_pace) // 3
    for s in run_net_test.SCENARIOS:
        jobs.append(Job("net-" + s, [PY, script("run_net_test.py"), game_dir, "--scenario", s,
                                     "--out", os.path.join(out, "net-" + s), "--timeout", str(net_timeout),
                                     "--frame-pace", str(frame_pace)] +
                                    (["--language", next_language()] if packs else []),
                        cpus=1 if s in ("effects", "genmap") else 2,
                        needs_maps=run_net_test.SCENARIOS[s].needs_generated_maps))
    # the same games on a slow, lossy network (T2)
    for s in LOSSY_SCENARIOS:
        jobs.append(Job("net-%s-lossy" % s, [PY, script("run_net_test.py"), game_dir, "--scenario", s,
                                             "--out", os.path.join(out, "net-%s-lossy" % s),
                                             "--timeout", str(net_timeout), "--frame-pace", str(frame_pace),
                                             "--net-lag", "100", "--net-loss", "3"], cpus=2))
    return jobs


def shard(jobs, index, count):
    """Greedy: most work (seconds x CPUs) first onto the least loaded shard."""
    work = lambda j: j.typical * j.cpus  # noqa: E731
    loads = [[0, []] for _ in range(count)]
    for j in sorted(jobs, key=lambda j: (-work(j), j.name)):
        least = min(loads, key=lambda l: l[0])
        least[0] += work(j)
        least[1].append(j)
    return loads[index - 1][1]


def run_all(jobs, out, cpus, make_maps=None):
    """make_maps (optional) runs on one CPU next to the other jobs; the jobs
    that need the generated maps wait for it, and are skipped (status
    "no maps") if it returns False."""
    jobs = sorted(jobs, key=lambda j: -j.typical)
    free = [cpus]
    cond = threading.Condition()
    pending = list(jobs)
    threads = []
    maps = {"ready": make_maps is None, "ok": make_maps is None}

    def build_maps():
        ok = make_maps()
        with cond:
            maps["ready"], maps["ok"] = True, ok
            free[0] += 1
            cond.notify_all()

    if make_maps is not None and any(j.needs_maps for j in jobs):
        free[0] -= 1
        t = threading.Thread(target=build_maps)
        t.start()
        threads.append(t)
    else:
        maps["ready"] = maps["ok"] = True

    def run(job):
        start = time.time()
        log_path = os.path.join(out, job.name + ".log")
        with open(log_path, "w") as log:
            try:
                job.status = subprocess.call(job.cmd, cwd=REPO, stdout=log, stderr=subprocess.STDOUT,
                                             timeout=1500, env=JOB_ENV)
            except subprocess.TimeoutExpired:
                job.status = "timeout"
        job.seconds = time.time() - start
        verdict = "ok" if job.status == 0 else "FAIL (%s)" % job.status
        with cond:
            free[0] += min(job.cpus, cpus)
            print("%-18s %-12s %5.0fs" % (job.name, verdict, job.seconds), flush=True)
            if job.status != 0:
                # the CI log is often all there is to go on
                lines = open(log_path, errors="replace").read().splitlines()
                for l in lines[-40:]:
                    print("    | " + l)
            cond.notify_all()

    with cond:
        while pending:
            if maps["ready"] and not maps["ok"]:
                for j in [j for j in pending if j.needs_maps]:
                    j.status = "no maps"
                    pending.remove(j)
                if not pending:
                    break
            startable = [j for j in pending if maps["ready"] or not j.needs_maps]
            # a job that needs more than is free still starts on one free
            # CPU (at most one CPU too many), so none stays idle
            job = next((j for j in startable if min(j.cpus, cpus) <= free[0]), None)
            if job is None and free[0] >= 1 and startable:
                job = startable[0]
            if job is None:
                cond.wait()
                continue
            pending.remove(job)
            free[0] -= min(job.cpus, cpus)
            t = threading.Thread(target=run, args=(job,))
            t.start()
            threads.append(t)
    for t in threads:
        t.join()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("game_dir")
    ap.add_argument("--out", help="results (default: temporary)")
    ap.add_argument("--renderers", default="gl,gpu")
    ap.add_argument("--jobs", type=int, default=os.cpu_count() or 2, help="CPUs to fill")
    ap.add_argument("--srcdata", help="mc2srcdata, to write the generated maps first")
    ap.add_argument("--only", help="comma separated job name patterns")
    ap.add_argument("--shard", default="1/1")
    ap.add_argument("--smoke-seconds", type=int, default=10,
                    help="seconds of mission each smoke run plays (from its first frame)")
    ap.add_argument("--frame-pace", type=int, default=3,
                    help="LAN tests: milliseconds each frame lasts at least (sanitizer builds: about 15)")
    ap.add_argument("--list", action="store_true", help="print the selected jobs and exit")
    args = ap.parse_args()

    game_dir = os.path.abspath(args.game_dir)
    out = os.path.abspath(args.out or tempfile.mkdtemp(prefix="mc2e2e-"))
    renderers = [r for r in args.renderers.split(",") if r]
    jobs = all_jobs(game_dir, out, renderers, args.smoke_seconds, args.frame_pace)
    if args.only:
        pats = args.only.split(",")
        jobs = [j for j in jobs if any(fnmatch.fnmatch(j.name, p) for p in pats)]
    index, count = (int(x) for x in args.shard.split("/"))
    if not 1 <= index <= count:
        sys.exit("--shard: expected I/N with 1 <= I <= N")
    jobs = shard(jobs, index, count)
    if args.list:
        for j in sorted(jobs, key=lambda j: j.name):
            print(j.name)
        return 0
    if not jobs:
        sys.exit("no jobs selected")
    os.makedirs(out, exist_ok=True)

    missions = os.path.join(game_dir, "data", "missions")

    def make_maps():
        if args.srcdata:
            status = subprocess.call([PY, os.path.join(REPO, "scripts", "genmap_poc.py"),
                                      os.path.abspath(args.srcdata), game_dir, "--stress", "120"],
                                     stdout=subprocess.DEVNULL)
            if status != 0:
                print("genmap_poc.py failed (%s)" % status, flush=True)
                return False
        return all(os.path.exists(os.path.join(missions, m + ".pak"))
                   for m in ("gen_poc", "gen_stress"))

    # a pack missing from the game directory goes untested
    missing_packs = sorted(set(source_languages()) - set(installed_languages(game_dir)))
    start = time.time()
    print("%d jobs on %d CPUs, results in %s" % (len(jobs), args.jobs, out), flush=True)
    run_all(jobs, out, max(1, args.jobs), make_maps)
    skipped = [j for j in jobs if j.status == "no maps"]
    jobs = [j for j in jobs if j.status != "no maps"]
    failed = [j.name for j in jobs if j.status != 0]
    for j in skipped:
        print("%-18s SKIPPED (no generated maps: pass --srcdata)" % j.name)
    for code in missing_packs:
        print("%-18s SKIPPED (not in the game directory: scripts/build_language_pack.py --all)" % code)
    print("%d jobs in %.0fs: %d failed%s" % (len(jobs), time.time() - start, len(failed),
                                            (" (" + ", ".join(failed) + ")") if failed else ""))
    return 1 if failed or skipped or missing_packs else 0


if __name__ == "__main__":
    sys.exit(main())
