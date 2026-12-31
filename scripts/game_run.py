# SPDX-License-Identifier: GPL-3.0-only
"""Starts the game for a test: no screen, no sound, no dialogs, a fresh user
folder, ports of its own. Every end-to-end suite goes through here; what a
log must not hold is in log_checks.py.

    xvfb, display = start_xvfb("800x600")
    env = game_env(display, prepare_user_dir(game_dir, folder), MC2_DEBUG_KEYS="1")
    status = play(game_dir, args, env, log_path, timeout)      # to its end
    with running(game_dir, args, env, log_path) as proc:       # beside the test
        client = connect_bot(port, proc, deadline)
    problems += log_problems(log text)
"""

import os
import random
import shutil
import socket
import subprocess
import sys
import time
from contextlib import contextmanager

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(REPO, "scripts"))
import mc2bot  # noqa: E402

FIXED_ARGS = ["-fixedstep", "33", "-seed", "1", "-windowed"]
# Frames that are not captured run all of the game's code but are not drawn:
# software rendering is most of a headless run's time, and every frame is
# drawn from scratch, so captures look the same either way.
FAST_ARGS = FIXED_ARGS + ["-draw-captures-only"]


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


def free_port():
    """A port nobody uses, with the next one, for UDP (rooms) and TCP (bots).
    Below the range the system hands out by itself."""
    while True:
        port = random.randrange(16000, 31000, 2)
        try:
            for kind in (socket.SOCK_DGRAM, socket.SOCK_STREAM):
                for p in (port, port + 1):
                    with socket.socket(socket.AF_INET, kind) as s:
                        s.bind(("0.0.0.0", p))
            return port
        except OSError:
            continue


def game_env(display, user_dir, **more):
    """The environment of a game under test; `more` wins. Movies are off, so
    frames do not depend on the movie files. Rooms get a port of their own:
    games of tests running side by side must not meet."""
    env = dict(os.environ, DISPLAY=display, SDL_AUDIODRIVER="dummy", LIBGL_ALWAYS_SOFTWARE="1",
               MC2_NO_DIALOGS="1", MC2_NO_MOVIES="1", MC2_USER_DIR=user_dir)
    env.setdefault("MC2_NET_TEST_PORT", str(free_port()))
    env.update(more)
    return env


@contextmanager
def running(game_dir, args, env, log_path, exe=None):
    """The game beside the test; killed when the block ends and it still runs."""
    with open(log_path, "w") as log:
        proc = subprocess.Popen([exe or os.path.join(game_dir, "mc2")] + list(args), cwd=game_dir, env=env,
                                stdout=log, stderr=subprocess.STDOUT)
    try:
        yield proc
    finally:
        if proc.poll() is None:
            proc.kill()
            proc.wait()


def play(game_dir, args, env, log_path, timeout, exe=None):
    """Runs the game to its end; its exit status, or "timeout (the game hung)"."""
    with running(game_dir, args, env, log_path, exe) as proc:
        try:
            return proc.wait(timeout)
        except subprocess.TimeoutExpired:
            return "timeout (the game hung)"


def connect_bot(port, proc, deadline):
    """The bot connection of a game started with -bot-port."""
    while time.time() < deadline:
        if proc.poll() is not None:
            raise RuntimeError("the game ended before the bot connected (status %s)" % proc.returncode)
        try:
            return mc2bot.Client(port, timeout=60)
        except OSError:
            time.sleep(0.2)
    raise RuntimeError("could not connect to 127.0.0.1:%d" % port)
