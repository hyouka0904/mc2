# SPDX-License-Identifier: GPL-3.0-only
"""Log lines every end-to-end test fails on, whatever it plays.

Translated text must never become a file name: game data is named in
ASCII, so a translated game would not find the file (the zh-TW pilot
pictures were once looked up by the Chinese name, and the game quit).
The game reports every such lookup (gos_CheckGamePath); the suites run
part of their games in the installed language packs so that it shows up.

Translated text must also fit the box it is drawn in: in those games
(MC2_L10N_MARK) the game reports a translated text with a word wider than
its region or more lines than the region holds ("[l10n] text overflow",
gosRenderer::drawText).
"""

L10N_ERRORS = ("[l10n] non-ASCII game file path", "[pilot] no picture", "[l10n] text overflow")

# An input script whose wait or button was never met tested nothing after it
SCRIPT_ERRORS = ("input script: still held",)

# The game stopped, crashed or asked for something in a dialog; a misspelt key
# in an input script would silently test nothing
FATAL_ERRORS = ("STOP: ", "FATAL", "ASSERT", "VERIFY:", "MSGBOX:", "Segmentation", "*** crash",
                "input script: unknown key")

# Sanitizer builds (-DMC2_ENABLE_ASAN=ON, UBSan flags): any report fails the test
SANITIZER_ERRORS = ("ERROR: AddressSanitizer", "ERROR: LeakSanitizer", ": runtime error: ")


ERRORS = FATAL_ERRORS + SCRIPT_ERRORS + SANITIZER_ERRORS + L10N_ERRORS


def log_problems(text, who=""):
    """One problem per offending log line (at most five)."""
    lines = [l.strip() for l in text.splitlines() if any(e in l for e in ERRORS)]
    prefix = who + ": " if who else ""
    return [prefix + "log has " + l for l in lines[:5]]
