#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The bot interface's client for the test scripts: the code lives in the
mc2gym package (python/mc2gym/mc2gym/client.py, M8 A6); this file only
makes `import mc2bot` and `mc2bot.py <port> <command>` keep working.
"""

import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "python", "mc2gym"))
from mc2gym.client import *  # noqa: E402,F401,F403
from mc2gym.client import main  # noqa: E402

if __name__ == "__main__":
    sys.exit(main())
