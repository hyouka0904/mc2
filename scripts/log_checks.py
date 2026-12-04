# SPDX-License-Identifier: GPL-3.0-only
"""Log lines every end-to-end test fails on, whatever it plays.

Translated text must never become a file name: game data is named in
ASCII, so a translated game would not find the file (the zh-TW pilot
pictures were once looked up by the Chinese name, and the game quit).
The game reports every such lookup (gos_CheckGamePath); the suites run
part of their games in the installed language packs so that it shows up.
"""

L10N_ERRORS = ("[l10n] non-ASCII game file path", "[pilot] no picture")


def l10n_problems(text, who=""):
    """One problem per offending log line (at most five)."""
    lines = [l.strip() for l in text.splitlines() if any(e in l for e in L10N_ERRORS)]
    prefix = who + ": " if who else ""
    return [prefix + "log has " + l for l in lines[:5]]
