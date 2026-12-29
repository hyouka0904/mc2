#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only
# End-to-end smoke test: launches the real game headless and checks that it
# reaches gameplay without crashing or getting stuck on a dialog.
#
#   scripts/smoke_test.sh <game_dir> [mission] [seconds]
#
#   game_dir  directory prepared by scripts/prepare_game_dir.sh
#   mission   mission to start directly (default: mc2_01)
#   seconds   seconds of mission the game must play (default: 60): counted
#             from the mission's first frame ([sim] lines, MC2_PROFILE_SIM),
#             after at most MC2_SMOKE_LOAD_SECONDS (default 90) of loading
#
# Runs under Xvfb with Mesa software OpenGL, so no GPU or display is needed.
# Writes smoke.log and smoke.png into $MC2_SMOKE_OUT (default: game_dir).
# Extra game arguments can be given in $MC2_SMOKE_ARGS (e.g. "-renderer gpu").
#
# The test fails if the game exits before the time is up (crash or quit),
# shows any message box, logs an OpenGL error, or renders an all-black frame.
set -uo pipefail
# message boxes must not wait for a click (the test fails on them anyway)
export MC2_NO_DIALOGS=1

game_dir=${1:?usage: smoke_test.sh <game_dir> [mission] [seconds]}
mission=${2:-mc2_01}
seconds=${3:-60}
out_dir=${MC2_SMOKE_OUT:-$game_dir}
mkdir -p "$out_dir"
# absolute paths: the script changes into the game directory below
game_dir=$(cd "$game_dir" && pwd)
out_dir=$(cd "$out_dir" && pwd)
log="$out_dir/smoke.log"
shot="$out_dir/smoke.png"

for tool in Xvfb xdpyinfo import convert; do
    command -v "$tool" >/dev/null || { echo "missing $tool (install xvfb x11-utils imagemagick)"; exit 2; }
done

cd "$game_dir"

display=:$(( 90 + RANDOM % 100 ))
Xvfb "$display" -screen 0 1024x768x24 -nolisten tcp >/dev/null 2>&1 &
xvfb_pid=$!
cleanup() { kill "$xvfb_pid" 2>/dev/null || true; }
trap cleanup EXIT
for _ in $(seq 50); do xdpyinfo -display "$display" >/dev/null 2>&1 && break; sleep 0.1; done

# a [sim] line each second of mission shows how far it has got
export DISPLAY=$display SDL_AUDIODRIVER=dummy LIBGL_ALWAYS_SOFTWARE=1 MC2_PROFILE_SIM=1

# A fresh user data directory: the game must start straight away and write
# its settings there (not into the game directory)
# (mixed case, like the real ~/.local/share/MechCommander2)
export MC2_USER_DIR="$out_dir/UserDir"
rm -rf "$MC2_USER_DIR"
# the log of an earlier run would count as seconds played until the game
# (started in the background) has emptied it
rm -f "$log" "$shot"
: > "$log"

echo "Running mission $mission for ${seconds}s on $display"
# shellcheck disable=SC2086 # word splitting of the extra arguments is intended
./mc2 -mission "$mission" ${MC2_SMOKE_ARGS:-} > "$log" 2>&1 &
game_pid=$!

# until the mission has played the seconds asked for (or loading took too
# long, or the game ended)
deadline=$(( SECONDS + ${MC2_SMOKE_LOAD_SECONDS:-90} + seconds ))
while kill -0 "$game_pid" 2>/dev/null && [ "$(grep -c '^\[sim\] ' "$log")" -lt "$seconds" ] \
        && [ $SECONDS -lt $deadline ]; do
    sleep 0.5
done
if ! kill -0 "$game_pid" 2>/dev/null; then
    wait "$game_pid"; status=$?
    echo "FAIL: game exited early with status $status"
    grep -v shader_builder "$log" | tail -30
    exit 1
fi

played=$(grep -c '^\[sim\] ' "$log")
import -display "$display" -window root "$shot"
kill -TERM "$game_pid" 2>/dev/null
for _ in $(seq 50); do kill -0 "$game_pid" 2>/dev/null || break; sleep 0.2; done
if kill -0 "$game_pid" 2>/dev/null; then
    echo "FAIL: game ignored SIGTERM"
    kill -KILL "$game_pid"
    exit 1
fi

failed=0
if [ "$played" -lt "$seconds" ]; then
    echo "FAIL: only $played of $seconds seconds of mission (still loading?)"; failed=1
fi
if [ ! -f "$MC2_USER_DIR/options.cfg" ]; then
    echo "FAIL: the game did not write options.cfg into the user data directory"; failed=1
fi
if grep -q '^MSGBOX:' "$log"; then
    echo "FAIL: game showed a message box:"; grep '^MSGBOX:' "$log" | head -5; failed=1
fi
if grep -qE 'OpenGL Error|Segmentation|Aborted|ASSERT:|VERIFY:' "$log"; then
    echo "FAIL: errors in log:"; grep -E 'OpenGL Error|Segmentation|Aborted|ASSERT:|VERIFY:' "$log" | head -5; failed=1
fi

# translated text used as a file name or overflowing its box (scripts/log_checks.py)
if grep -qE '\[l10n\] (non-ASCII game file path|text overflow)|\[pilot\] no picture' "$log"; then
    echo "FAIL: translation problems:"; grep -E '\[l10n\]|\[pilot\] no picture' "$log" | head -5; failed=1
fi

# Mean brightness 0..1; a black frame means nothing was rendered.
brightness=$(convert "$shot" -colorspace Gray -format '%[fx:mean]' info:)
if awk "BEGIN { exit !($brightness < 0.02) }"; then
    echo "FAIL: screenshot is black (mean brightness $brightness)"; failed=1
fi

if [ $failed -eq 0 ]; then
    echo "PASS: mission $mission played ${played}s, brightness $brightness, screenshot $shot"
fi
exit $failed
