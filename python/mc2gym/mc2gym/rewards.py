# SPDX-License-Identifier: GPL-3.0-only
"""Reward functions for Mc2Env (ROADMAP M8 A6).

Each takes (prev_obs, prev_info, obs, info, team) and returns a float;
`combine` adds weighted ones. Mc2Env uses `default` unless given another:

- outcome: +1 when the team wins, -1 when it loses (once, at the end);
- damage_trade: armour + internal structure the enemy lost minus what the
  team lost, per 100 points (from an all-units view, so seeing more does
  not change the reward);
- points: versus maps (M7): +1 for each capture point the team took, -1 for
  each it lost, plus the change of its victory bar over the bar's target.
"""


def outcome(prev_obs, prev_info, obs, info, team):
    return float(info.get("outcome", 0)) if prev_info.get("outcome", 0) == 0 else 0.0


def damage_trade(prev_obs, prev_info, obs, info, team):
    dealt = prev_info.get("enemy_health", 0.0) - info.get("enemy_health", 0.0)
    taken = prev_info.get("own_health", 0.0) - info.get("own_health", 0.0)
    return (dealt - taken) / 100.0


def _owned(obs, side):
    return sum(1 for p in obs.get("points", []) if p.get("owner") == side)


def points(prev_obs, prev_info, obs, info, team):
    if not obs.get("versus_mode"):
        return 0.0
    side = team & 1
    r = float(_owned(obs, side) - _owned(prev_obs, side))
    r -= float(_owned(obs, side ^ 1) - _owned(prev_obs, side ^ 1))
    bars, before, target = obs.get("bars") or [], prev_obs.get("bars") or [], obs.get("bar_target") or 0
    if target and len(bars) > side and len(before) > side:
        r += (bars[side] - before[side]) / float(target)
    return r


def combine(*weighted):
    """combine((fn, weight), ...) -> one reward function."""
    def reward(prev_obs, prev_info, obs, info, team):
        return sum(w * fn(prev_obs, prev_info, obs, info, team) for fn, w in weighted)
    return reward


default = combine((outcome, 10.0), (damage_trade, 0.1), (points, 1.0))
