# SPDX-License-Identifier: GPL-3.0-only
"""A Gymnasium-style environment over one game process (ROADMAP M8 A6).

    env = Mc2Env("/path/to/game", mission="mc2_01")
    obs, info = env.reset(seed=1)
    while True:
        obs, reward, terminated, truncated, info = env.step(policy(obs))
        if terminated or truncated:
            break
    env.close()

reset() starts the game (`mc2 -mission <name> -fixedstep 33 -seed <seed>
-bot-port <port> -headless`) in a fresh user folder and steps it until the
mission runs. step(action) gives the orders, runs `step_ticks` game logic
steps (30 = one game second) and returns what the team sees afterwards.

An action is a list of orders for the env's team (`mc2gym.client.order`),
or a dict {team: [orders]} to drive several teams of one game (two policies
playing each other: examples/selfplay.py). Observations are the dicts of
`Client.observe()`; `info` holds the tick, the state hash (equal runs give
equal hashes) and both teams' totals the reward functions use.

No dependency on gymnasium or a training framework: the class has the same
reset/step/close contract, so a thin wrapper makes it a `gymnasium.Env` if
wanted (spaces depend on how a policy encodes the dicts).
"""

import os
import random
import shutil
import subprocess
import sys
import tempfile
import time

from . import client as mc2
from . import rewards

STEP_MS = 33


def game_executable(game_dir):
    for name in ("mc2", "mc2.exe", os.path.join("mc2.app", "Contents", "MacOS", "mc2")):
        path = os.path.join(game_dir, name)
        if os.path.isfile(path):
            return path
    raise FileNotFoundError("no mc2 executable in %s" % game_dir)


def team_totals(obs, team):
    """Live units, and armour + internal structure left, per side of `team`
    (own) and everybody else (enemy), from an observation."""
    out = {"own_units": 0, "own_health": 0.0, "enemy_units": 0, "enemy_health": 0.0}
    for u in obs.get("units", []):
        if u.get("team", -1) < 0:
            continue
        side = "own" if u["team"] == team else "enemy"
        alive = not u.get("destroyed") and not u.get("disabled")
        if alive:
            out[side + "_units"] += 1
            out[side + "_health"] += u.get("armor", 0.0) + u.get("internal", 0.0)
    return out


class Mc2Env:
    def __init__(self, game_dir, mission="mc2_01", team=0, step_ticks=30, max_ticks=30 * 60 * 15,
                 reward=None, headless=True, port=None, extra_args=(), extra_env=None, grid=0,
                 work_dir=None, timeout=120.0, log=None, executable=None):
        self.game_dir = os.path.abspath(game_dir)
        self.executable = os.path.abspath(executable) if executable else None
        self.mission = mission
        self.team = team
        self.step_ticks = step_ticks
        self.max_ticks = max_ticks
        self.reward_fn = reward or rewards.default
        self.headless = headless
        self.port = port
        self.extra_args = list(extra_args)
        self.extra_env = dict(extra_env or {})
        self.grid = grid
        self.work_dir = work_dir
        self.timeout = timeout
        self.log = log
        self.proc = None
        self.client = None
        self._tmp = None
        self._log_file = None
        self.start_tick = 0
        self.last = None

    # ------------------------------------------------------------ process
    def _launch(self, seed):
        self.close()
        if self.work_dir:
            work = os.path.abspath(self.work_dir)
            shutil.rmtree(work, ignore_errors=True)
            os.makedirs(work)
        else:
            self._tmp = tempfile.mkdtemp(prefix="mc2gym-")
            work = self._tmp
        user_dir = os.path.join(work, "User Data", "MechCommander2")
        os.makedirs(user_dir, exist_ok=True)
        prefs = os.path.join(self.game_dir, "minprefs.cfg")
        if os.path.isfile(prefs):
            for cfg in ("options.cfg", "orgprefs.cfg"):
                shutil.copy(prefs, os.path.join(user_dir, cfg))
        port = self.port or random.randrange(16000, 20000)  # below the ephemeral ports, see Client
        env = dict(os.environ, MC2_NO_DIALOGS="1", MC2_NO_MOVIES="1", MC2_USER_DIR=user_dir)
        env.update(self.extra_env)
        cmd = [self.executable or game_executable(self.game_dir), "-mission", self.mission, "-fixedstep", str(STEP_MS),
               "-seed", str(seed), "-bot-port", str(port), "-noupdatecheck"]
        if self.headless:
            cmd.append("-headless")
        cmd += self.extra_args
        self._log_file = open(os.path.join(work, "game.log"), "w")
        self.proc = subprocess.Popen(cmd, cwd=self.game_dir, env=env, stdout=self._log_file,
                                     stderr=subprocess.STDOUT)
        deadline = time.time() + self.timeout
        while True:
            if self.proc.poll() is not None:
                raise RuntimeError("the game ended at start (status %s), see %s" %
                                   (self.proc.returncode, os.path.join(work, "game.log")))
            try:
                self.client = mc2.Client(port, timeout=self.timeout)
                break
            except OSError:
                if time.time() > deadline:
                    raise RuntimeError("no bot connection on port %d" % port)
                time.sleep(0.2)
        self.work = work

    def close(self, keep_files=False):
        quit_sent = False
        if self.client:
            try:
                self.client.quit()
                quit_sent = True
            except (OSError, mc2.Error):
                pass
            self.client.close()
            self.client = None
        if self.proc:
            try:
                self.proc.wait(30 if quit_sent else 0.1)
            except subprocess.TimeoutExpired:
                self.proc.kill()
                self.proc.wait()
            self.proc = None
        if self._log_file:
            self._log_file.close()
            self._log_file = None
        if self._tmp:
            if not keep_files:
                shutil.rmtree(self._tmp, ignore_errors=True)
            self._tmp = None

    def __enter__(self):
        return self

    def __exit__(self, *exc):
        self.close()

    def __del__(self):
        try:
            self.close()
        except Exception:
            pass

    # ------------------------------------------------------------ gym API
    def reset(self, seed=None, options=None):
        """Starts a new game; returns (observation, info)."""
        seed = 1 if seed is None else int(seed)
        try:
            self._launch(seed)
            deadline = time.time() + self.timeout
            while True:
                self.client.step(10)
                i = self.client.info()
                if i["in_mission"] and i["scenario_time"] > 0.5:
                    break
                if time.time() > deadline:
                    raise RuntimeError("the mission did not start")
        except BaseException:
            self.close(keep_files=True)  # no game left running; its log stays
            raise
        self.start_tick = i["tick"]
        obs = self.observe()
        info = self._info(obs, i)
        self.last = (obs, info)
        return obs, info

    def observe(self, team=None):
        return self.client.observe(team=self.team if team is None else team, grid=self.grid)

    def step(self, action):
        """Gives the action's orders and runs step_ticks steps; returns
        (observation, reward, terminated, truncated, info)."""
        errors = {}
        if isinstance(action, dict):
            for team, orders in action.items():
                if orders:
                    errors[team] = self.client.orders(orders, team=team)
        elif action:
            errors[self.team] = self.client.orders(action, team=self.team)
        self.client.step(self.step_ticks)
        i = self.client.info()
        obs = self.observe()
        info = self._info(obs, i)
        info["order_errors"] = errors
        terminated = info["outcome"] != 0 or not i["in_mission"]
        truncated = not terminated and i["tick"] - self.start_tick >= self.max_ticks
        reward = self.reward_fn(self.last[0], self.last[1], obs, info, self.team)
        self.last = (obs, info)
        return obs, reward, terminated, truncated, info

    def _info(self, obs, i):
        """Tick, state hash, both sides' totals (from an all-units view, so
        the reward does not depend on what the team can see) and the
        outcome: 1 won, -1 lost, 0 going on."""
        everything = self.client.observe(team=self.team, all_units=True)
        totals = team_totals(everything, self.team)
        primaries = [o for o in obs.get("objectives", []) if o.get("primary")]
        outcome = 0
        if primaries and all(o["status"] == 1 for o in primaries):
            outcome = 1
        elif any(o["status"] == 2 for o in primaries) or totals["own_units"] == 0:
            outcome = -1
        elif totals["enemy_units"] == 0 and not primaries:
            outcome = 1
        if obs.get("versus_mode") == 1 and obs.get("bars") and obs.get("bar_target"):
            bars = obs["bars"]
            if bars[self.team & 1] >= obs["bar_target"]:
                outcome = 1
            elif bars[(self.team & 1) ^ 1] >= obs["bar_target"]:
                outcome = -1
        if not i["in_mission"]:
            # the mission has ended (and is gone): the game says how
            outcome = i.get("mission_result", 0)
        out = {"tick": i["tick"], "scenario_time": i["scenario_time"], "state_hash": self.client.state_hash,
               "in_mission": i["in_mission"], "outcome": outcome}
        out.update(totals)
        return out


if __name__ == "__main__":
    print(__doc__)
    sys.exit(0)
