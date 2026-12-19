# SPDX-License-Identifier: GPL-3.0-only
"""mc2gym: play MechCommander 2 from Python (ROADMAP M8 A6).

- `mc2gym.client`: the bot protocol (proto/mc2api.proto) over local TCP:
  Client.step/observe/orders, `order(...)`, order kinds MOVE, ATTACK, ...
- `mc2gym.Mc2Env`: reset/step/close in the Gymnasium style over one game
  process (headless, fixed steps: same seed and actions, same game).
- `mc2gym.rewards`: built-in rewards (outcome, damage trade, capture
  points) and `combine` for your own mix.
- `mc2gym.policies`: a random and a scripted policy to start from.
- `mc2gym.selfplay.play_match`: two policies, one per team, in one game.

See README.md and examples/.
"""

from . import client, policies, rewards, selfplay  # noqa: F401
from .client import ATTACK, CAPTURE, JUMP, MOVE, STOP, Client, Error, order  # noqa: F401
from .env import Mc2Env, team_totals  # noqa: F401

__version__ = "0.1.0"
