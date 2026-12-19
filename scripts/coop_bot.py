#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""A scripted player for co-op missions (roadmap T3), on the bot interface
(scripts/mc2bot.py). It knows no map: it reads the objectives from the
observation and plays them in order, like a careful player.

Each second (step_chunk game logic steps) it looks at what its team sees:

- enemy units near its own units are fought first (the nearest one, all
  units on it, so they die one at a time; it stays the target until it
  is dead or well away);
- else the first open primary objective with a marker: when the game
  names what the objective is about (targets, api 5), the nearest live
  one of those: an enemy unit or building is attacked, a building that
  can be captured is captured, an own building (hold it) is a place to
  stand by; otherwise the building nearest the marker is the objective's
  building (its name is kept per objective); an enemy one is attacked,
  one that can be captured is captured by one mech while the others stand
  by; when it is gone and the
  objective is still open, the enemy's other buildings with that name are
  next ("destroy both turret generators" marks only one); a marker with no
  building is a place to go to (extraction);
- with every primary done or none open, the units gather at the last marker.

Use: CoopBot(client, commander).play(until) from a test script; the bot
only gives orders to its own commander's units.
"""

import math
import os

import mc2bot

NEAR_MARKER = 700.0      # a building this close to an objective marker belongs to it
FIGHT_RANGE = 650.0      # enemy units this close to one of ours are fought
KEEP_FIGHT_RANGE = 1000.0  # ... and the one being fought until it is this far
REISSUE_STEPS = 300      # a move order is given again after this many steps
VERBOSE = bool(os.environ.get("COOP_BOT_VERBOSE"))  # log every order


def dist(a, b):
    return math.hypot(a[0] - b[0], a[1] - b[1])


class CoopBot:
    def __init__(self, client, commander, log=print, step_chunk=30):
        self.c = client
        self.commander = commander
        self.log = log
        self.step_chunk = step_chunk
        self.team = None
        self.given = {}          # unit id -> (kind, target or point, tick)
        self.objective_building = {}  # objective title -> name of the building it is about
        self.last_marker = None
        self.objectives_seen = {}
        self.fight_target = None  # id of the enemy unit being fought

    # ------------------------------------------------------------ looking
    def mine(self, obs):
        return [u for u in obs["units"] if u.get("commander", -1) == self.commander and
                u.get("team", -1) == obs["team"] and not u.get("destroyed") and not u.get("disabled")]

    def enemies(self, obs):
        return [u for u in obs["units"] if u.get("team", -1) not in (obs["team"], -1) and
                u.get("contact", 0) in (mc2bot.CONTACT_SENSOR, mc2bot.CONTACT_VISUAL) and
                not u.get("destroyed") and not u.get("disabled")]

    def note_objectives(self, obs):
        for o in obs.get("objectives", []):
            st = o.get("status", 0)
            if self.objectives_seen.get(o["title"]) != st:
                self.objectives_seen[o["title"]] = st
                self.log("[bot %d] objective %s: %s" % (self.commander, ["open", "done", "failed"][min(st, 2)],
                                                         o["title"]))

    # ------------------------------------------------------------ orders
    def give(self, units, kind, target=0, point=(0.0, 0.0), tick=0):
        """Orders units, skipping those that already have this order (a
        move is given again now and then: a blocked path is tried anew)."""
        todo = []
        for u in units:
            key = (kind, target if kind in (mc2bot.ATTACK, mc2bot.CAPTURE) else (round(point[0]), round(point[1])))
            old = self.given.get(u["id"])
            if old and old[0] == key and (kind != mc2bot.MOVE or tick - old[1] < REISSUE_STEPS):
                continue
            self.given[u["id"]] = (key, tick)
            todo.append(u["id"])
        if not todo:
            return
        if VERBOSE:
            self.log("[bot %d] tick %d: %s %s target %s at (%.0f, %.0f)" % (
                self.commander, tick, ["move", "attack", "attack point", "stop", "jump", "capture"][kind],
                todo, target, point[0], point[1]))
        errors = self.c.orders([mc2bot.order(todo, kind, point[0], point[1], target)])
        if errors and errors[0]:
            self.log("[bot %d] order refused: %s" % (self.commander, errors[0]))
            for i in todo:
                self.given.pop(i, None)

    def objective_target(self, obs, units):
        """(kind, target id, point) for the first open primary objective.

        The building nearest the marker is the objective's building; its
        name is remembered per objective, so when it is gone and the
        objective is still open its namesakes are next."""
        center = (sum(u["x"] for u in units) / len(units), sum(u["y"] for u in units) / len(units))
        enemy_buildings = [b for b in obs.get("buildings", []) if not b.get("destroyed") and
                           b.get("team", -1) != obs["team"]]
        for o in obs.get("objectives", []):
            if not o.get("primary") or o.get("status", 0) != 0 or not o.get("has_marker"):
                continue
            marker = (o["marker_x"], o["marker_y"])
            self.last_marker = marker
            goal = self.target_of(obs, o, center)
            if goal:
                return goal
            name = self.objective_building.get(o["title"])
            if name is None:
                every = [b for b in obs.get("buildings", []) if b.get("kind") == 1 and
                         dist((b["x"], b["y"]), marker) < NEAR_MARKER]
                if every:
                    b = min(every, key=lambda b: dist((b["x"], b["y"]), marker))
                    name = b["name"]
                    self.objective_building[o["title"]] = name
            same = [b for b in enemy_buildings if name and b["name"] == name and b.get("kind") == 1]
            if same:
                b = min(same, key=lambda b: dist((b["x"], b["y"]), marker) if dist((b["x"], b["y"]), marker) < NEAR_MARKER
                        else NEAR_MARKER + dist((b["x"], b["y"]), center))
                if b.get("capturable"):
                    return mc2bot.CAPTURE, b["id"], (b["x"], b["y"])
                return mc2bot.ATTACK, b["id"], (b["x"], b["y"])
            return mc2bot.MOVE, 0, marker
        return (mc2bot.MOVE, 0, self.last_marker) if self.last_marker else None

    def target_of(self, obs, o, center):
        """(kind, id, point) from the objective's own targets, or None."""
        if not o.get("targets"):
            return None
        units = {u["id"]: u for u in obs["units"]}
        buildings = {b["id"]: b for b in obs.get("buildings", [])}
        live = []
        for t in o["targets"]:
            u = units.get(t)
            if u and not u.get("destroyed") and not u.get("disabled"):
                live.append((mc2bot.ATTACK, t, (u["x"], u["y"])))
                continue
            b = buildings.get(t)
            if b and not b.get("destroyed"):
                if b.get("team", -1) == obs["team"]:
                    live.append((mc2bot.MOVE, 0, (b["x"], b["y"])))
                elif b.get("capturable"):
                    live.append((mc2bot.CAPTURE, t, (b["x"], b["y"])))
                else:
                    live.append((mc2bot.ATTACK, t, (b["x"], b["y"])))
        if not live:
            # a unit the team cannot see: go to where the marker is
            return (mc2bot.MOVE, 0, (o["marker_x"], o["marker_y"])) if any(t not in buildings for t in o["targets"]) else None
        return min(live, key=lambda g: dist(g[2], center))

    # ------------------------------------------------------------ playing
    def think(self, obs):
        if self.team is None:
            self.team = obs["team"]
        self.note_objectives(obs)
        units = self.mine(obs)
        if not units:
            return False
        tick = obs.get("tick", 0)
        foes = self.enemies(obs)
        def nearest_own(e):
            return min(dist((e["x"], e["y"]), (u["x"], u["y"])) for u in units)
        # the enemy being fought stays the target while it is a bit farther
        # than FIGHT_RANGE: switching back and forth stops the shooting
        held = [e for e in foes if e["id"] == self.fight_target and nearest_own(e) < KEEP_FIGHT_RANGE]
        close = held or [e for e in foes if nearest_own(e) < FIGHT_RANGE]
        if close:
            center = (sum(u["x"] for u in units) / len(units), sum(u["y"] for u in units) / len(units))
            e = min(close, key=lambda e: dist((e["x"], e["y"]), center))
            self.fight_target = e["id"]
            self.give(units, mc2bot.ATTACK, target=e["id"], tick=tick)
            return True
        self.fight_target = None
        goal = self.objective_target(obs, units)
        if goal is None:
            return True
        kind, target, point = goal
        if kind == mc2bot.CAPTURE:
            # one unit captures (mechs only can), the others stand by it
            mechs = [u for u in units if u.get("kind") == 1] or units
            self.give(mechs[:1], kind, target=target, point=point, tick=tick)
            if len(units) > 1:
                self.give([u for u in units if u is not mechs[0]], mc2bot.MOVE, point=point, tick=tick)
        else:
            self.give(units, kind, target=target, point=point, tick=tick)
        return True

    def play(self, max_steps, done=lambda info: False):
        """Steps the game and thinks once a chunk until done(info) or
        max_steps; returns the last info."""
        steps = 0
        info = self.c.info()
        while steps < max_steps:
            self.c.step(self.step_chunk)
            steps += self.step_chunk
            info = self.c.info()
            if done(info) or not info["in_mission"]:
                break
            if not self.think(self.c.observe()):
                self.log("[bot %d] no units left" % self.commander)
                break
        return info
