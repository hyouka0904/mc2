# mc2gym

Python bots for this MechCommander 2 port (ROADMAP M8): a client for the
game's bot interface (`proto/mc2api.proto`, local TCP) and a
Gymnasium-style environment on top of it. No dependencies besides Python 3.8+;
no training framework is assumed.

```bash
pip install -e python/mc2gym          # or: PYTHONPATH=python/mc2gym
python3 python/mc2gym/examples/scripted_bot.py <game_dir>
python3 python/mc2gym/examples/selfplay.py <game_dir> --runs 2
```

`<game_dir>` is a prepared game directory (see the main README); the game
must be a build with the bot interface (`mc2 -bot-port`).

## Environment

```python
import mc2gym

env = mc2gym.Mc2Env("game", mission="mc2_01", team=0)
obs, info = env.reset(seed=1)
policy = mc2gym.policies.ScriptedPolicy()
while True:
    obs, reward, terminated, truncated, info = env.step(policy(obs))
    if terminated or truncated:
        break
env.close()
```

- `reset(seed)` starts the game with `-headless -fixedstep 33 -seed <seed>
  -bot-port <port>` in a fresh user folder and runs until the mission is
  loaded. The same seed and the same actions give the same game:
  `info["state_hash"]` after every step is the check.
- `step(action)` gives the orders, then runs `step_ticks` logic steps (30 =
  one second of game time). An action is a list of orders for the env's
  team, or a dict `{team: [orders]}` to drive several teams (self-play).
  Orders are made with `mc2gym.order(unit_ids, kind, x, y, target)`, kind
  one of `MOVE`, `ATTACK`, `STOP`, `JUMP`, `CAPTURE`. Errors per order are
  in `info["order_errors"]`.
- An observation (`env.observe(team)`) holds what that team can see: units
  (own weapons, enemies' damage when in sight, radar positions), buildings,
  objectives, map size, an optional height grid (`grid=N`) and, in versus
  games, capture points and victory bars.
- `info`: `tick`, `scenario_time`, `state_hash`, `outcome` (1 won, -1 lost,
  0 going on), and both sides' unit counts and armour (`own_units`,
  `own_health`, `enemy_units`, `enemy_health`) counted over every unit, so a
  reward does not depend on what the team sees.
- `terminated` when the outcome is decided or the mission ended;
  `truncated` after `max_ticks`.

## Rewards

`mc2gym.rewards` has `outcome` (±1 when decided), `damage_trade` (armour
taken from the other side minus armour lost) and `points` (capture points
gained and lost, plus the victory bar, in versus games). The default is
`combine((outcome, 10), (damage_trade, 0.1), (points, 1))`. A reward is any
`f(prev_obs, prev_info, obs, info, team) -> float`; pass it as
`Mc2Env(..., reward=f)`.

## Policies and self-play

`mc2gym.policies.RandomPolicy` and `ScriptedPolicy` (attack what is in
sight, else the nearest enemy building, else go to the next objective) are
starting points. `mc2gym.selfplay.play_match(env, {0: a, 1: b}, seconds)`
lets two policies play each other in one game, each seeing only its own
team, and returns the state hashes and both sides' totals.
`scripts/run_selfplay_test.py` plays such a game twice and requires the same
hashes (CI job `selfplay`).

## Low level

`mc2gym.client.Client(port)` speaks the protocol directly: `ping`, `info`,
`step(n)`, `observe`, `orders`, `resume`, `quit`.
`python3 -m mc2gym.client <port> info|step [n]|observe [all]` (or
`scripts/mc2bot.py`) is a small command-line client.
