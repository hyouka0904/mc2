# SPDX-License-Identifier: GPL-3.0-only
"""Two simple policies to start from (ROADMAP M8 A6).

A policy is any callable obs -> list of orders (mc2gym.client.order). Both
here only use what the observing team can see.

- RandomPolicy: now and then sends each unit to a random point of the map,
  or at a random enemy in sight. Seeded: the same seed gives the same game.
- ScriptedPolicy: every unit attacks the nearest enemy unit in sight; with
  none in sight they attack the nearest enemy building, else walk to the
  first open objective marker, else they hold.
"""

import math
import random

from . import client as mc2


def own_units(obs):
    return [u for u in obs.get("units", []) if u.get("contact") == mc2.CONTACT_OWN and
            u.get("team") == obs.get("team") and not u.get("destroyed") and not u.get("disabled")]


def enemies_in_sight(obs):
    return [u for u in obs.get("units", []) if u.get("team", -1) not in (obs.get("team"), -1) and
            u.get("contact") in (mc2.CONTACT_SENSOR, mc2.CONTACT_VISUAL) and
            not u.get("destroyed") and not u.get("disabled")]


class RandomPolicy:
    def __init__(self, seed=0, every=5):
        self.rng = random.Random(seed)
        self.every = every
        self.calls = 0

    def __call__(self, obs):
        self.calls += 1
        if self.calls % self.every != 1:
            return []
        orders = []
        foes = enemies_in_sight(obs)
        x0, y0, size = obs.get("map_x0", 0.0), obs.get("map_y0", 0.0), obs.get("map_size", 0.0)
        for u in own_units(obs):
            if foes and self.rng.random() < 0.5:
                orders.append(mc2.order([u["id"]], mc2.ATTACK, target=self.rng.choice(foes)["id"]))
            elif size > 0:
                # the map's y runs down from its top left corner
                x = x0 + self.rng.random() * size
                y = y0 - self.rng.random() * size
                orders.append(mc2.order([u["id"]], mc2.MOVE, x, y))
        return orders


class ScriptedPolicy:
    def __init__(self, reissue=10):
        self.reissue = reissue   # calls between repeating an unchanged order
        self.given = {}          # unit id -> (order key, call)
        self.calls = 0

    def _give(self, orders, unit, kind, x=0.0, y=0.0, target=0):
        key = (kind, target, round(x), round(y))
        old = self.given.get(unit["id"])
        if old and old[0] == key and self.calls - old[1] < self.reissue:
            return
        self.given[unit["id"]] = (key, self.calls)
        orders.append(mc2.order([unit["id"]], kind, x, y, target))

    def __call__(self, obs):
        self.calls += 1
        orders = []
        units = own_units(obs)
        foes = enemies_in_sight(obs)
        buildings = [b for b in obs.get("buildings", []) if not b.get("destroyed") and
                     b.get("team", -1) not in (obs.get("team"), -1)]
        marker = next((o for o in obs.get("objectives", [])
                       if o.get("primary") and o.get("status") == 0 and o.get("has_marker")), None)
        for u in units:
            def dist(p):
                return math.hypot(p["x"] - u["x"], p["y"] - u["y"])
            if foes:
                self._give(orders, u, mc2.ATTACK, target=min(foes, key=dist)["id"])
            elif buildings:
                # attack it (a move to its centre finds no path: buildings are not passable)
                self._give(orders, u, mc2.ATTACK, target=min(buildings, key=dist)["id"])
            elif marker:
                self._give(orders, u, mc2.MOVE, marker["marker_x"], marker["marker_y"])
        return orders
