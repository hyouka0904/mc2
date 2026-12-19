# SPDX-License-Identifier: GPL-3.0-only
"""Two policies play each other in one game (ROADMAP M8 A6/A7).

play_match(env, {0: policy_a, 1: policy_b}, seconds) drives each team with
its own policy, each seeing only its own team's observation, and returns
the match record: the state hash after every step (the same seed and
policies must give the same hashes: A7 checks it), both sides' totals at
the start and the end, and the outcome for the env's team.
"""


def play_match(env, policies, seconds=300, seed=1):
    obs, info = env.reset(seed=seed)
    start = dict(info)
    hashes = []
    views = {team: (obs if team == env.team else env.observe(team)) for team in policies}
    while True:
        action = {team: policy(views[team]) for team, policy in policies.items()}
        obs, reward, terminated, truncated, info = env.step(action)
        hashes.append(info["state_hash"])
        if terminated or truncated or info["scenario_time"] - start["scenario_time"] >= seconds:
            break
        views = {team: (obs if team == env.team else env.observe(team)) for team in policies}
    return {"hashes": hashes, "start": start, "end": info, "outcome": info["outcome"]}
