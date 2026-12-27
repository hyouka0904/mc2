#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only
# Smoke test of the mod studio without a display: opens a tiny game folder
# and a mod, selects a texture and saves a screenshot of the interface.
#   test_modstudio.sh <mc2modstudio> <mc2mod> <repo dir>
set -u
studio=${1:?usage: test_modstudio.sh <mc2modstudio> <mc2mod> <repo_dir>}
tool=${2:?}
repo=${3:?}
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
fail() { echo "FAIL: $*"; exit 1; }

tga=$(ls "$repo"/examples/mods/blue_main_menu/content/data/art/*.tga | head -1)
mkdir -p "$work/game/data/art" "$work/user"
cp "$tga" "$work/game/data/art/menu.tga"
"$tool" new "$work/mods" smoke "Smoke test" >/dev/null || fail "mc2mod new"

# SDL's offscreen video driver needs EGL, which macOS does not have
if [ "$(uname -s)" = "Darwin" ]; then
    "$studio" --version | grep -q "mod studio" || fail "--version"
    echo "PASS: mc2modstudio (--version only: no offscreen video driver on macOS)"
    exit 0
fi
export SDL_VIDEO_DRIVER=offscreen SDL_RENDER_DRIVER=software SDL_AUDIO_DRIVER=dummy MC2_USER_DIR="$work/user"
for lang in en zh; do
    out=$("$studio" --game "$work/game" --mods "$work/mods" --open smoke --select data/art/menu.tga \
          --lang $lang --screenshot "$work/shot_$lang.png" 2>&1) || fail "studio ($lang) exited with an error: $out"
    [ -s "$work/shot_$lang.png" ] || fail "no screenshot ($lang): $out"
done
# The interface language: from the system (Chinese, or English for all others), a chosen one
# stays, and the file of an older version counts as chosen only where it differs from the system
if [ "$(uname -s)" = "Linux" ]; then
    lang_is() { # <expected> <LANG> <modstudio.json or ""> [options...]
        want=$1; sys=$2; json=$3; shift 3
        rm -rf "$work/luser"; mkdir -p "$work/luser"
        [ -z "$json" ] || printf '%s' "$json" > "$work/luser/modstudio.json"
        out=$(env -u LANGUAGE -u LC_ALL LANG="$sys" MC2_USER_DIR="$work/luser" "$studio" --game "$work/game" \
              --mods "$work/mods" --screenshot "$work/lang.png" "$@" 2>&1) || fail "studio ($sys $json) exited: $out"
        echo "$out" | grep -q "^interface language: $want$" || fail "language $want expected for $sys $json $*: $out"
    }
    lang_is en es_ES.UTF-8 ""
    lang_is en en_US.UTF-8 ""
    lang_is en C ""
    lang_is en ja_JP.UTF-8 '{"language": "auto"}'
    lang_is en zh_TW.UTF-8 '{"language": "en"}'
    lang_is en zh_TW.UTF-8 '{"lang": "en"}'
    lang_is en es_ES.UTF-8 '{"language": "xx"}'
    lang_is en zh_TW.UTF-8 "" --lang es
    # the same with Chinese, where a font for it is installed
    if "$studio" --game "$work/game" --mods "$work/mods" --lang zh-TW --screenshot "$work/lang.png" 2>&1 |
            grep -q "^interface language: zh-TW$"; then
        lang_is zh-TW zh_TW.UTF-8 ""
        lang_is zh-TW zh_TW.UTF-8 '{"lang": "zh"}'
        lang_is zh-TW es_ES.UTF-8 '{"lang": "zh"}'
        lang_is zh-TW es_ES.UTF-8 '{"language": "zh-TW"}'
        lang_is zh-TW zh_TW.UTF-8 '{"language": "en"}' --lang auto
        lang_is zh-TW zh_HK.UTF-8 '{broken'
    fi
fi
# Game text (F7): search, change one text in the mod, refuse a bad one
out=$("$studio" --game "$work/game" --mods "$work/mods" --open smoke --text en --text-search exit \
      --set-text "IDS_MM_EXIT=LEAVE BASE" --lang en --screenshot "$work/shot_text.png" 2>&1) ||
    fail "studio (text) exited with an error: $out"
[ -s "$work/shot_text.png" ] || fail "no screenshot (text): $out"
grep -q "^IDS_MM_EXIT	LEAVE BASE$" "$work/mods/smoke/content/localization/en/strings.txt" ||
    fail "the text was not saved into the mod: $out"
"$studio" --game "$work/game" --mods "$work/mods" --open smoke --text zh-TW --set-text "IDS_MM_LOAD=%d" \
    --lang en --screenshot "$work/shot_text2.png" >/dev/null 2>&1
[ ! -e "$work/mods/smoke/content/localization/zh-TW/strings.txt" ] || fail "a text with other placeholders was saved"
"$tool" check "$work/mods/smoke" | grep -q "^ok:" || fail "mc2mod check refuses the saved text"

# New mod from the Mod Starter Kit (F8): the game ships it as mods/starter_kit.mc2mod
mkdir -p "$work/game/mods"
"$tool" package "$repo/examples/mods/starter_kit" "$work/game/mods/starter_kit.mc2mod" >/dev/null || fail "package kit"
out=$("$studio" --game "$work/game" --mods "$work/mods" --new-from-kit learn --lang zh \
      --screenshot "$work/shot_kit.png" 2>&1) || fail "studio (kit) exited with an error: $out"
grep -q "^id = learn$" "$work/mods/learn/mod.ini" || fail "no mod made from the starter kit: $out"
[ -f "$work/mods/learn/content/data/sound/support.pak" ] || fail "starter kit content not copied: $out"

# Models and animations (F16): a game model shown in one frame of its animation,
# and a file with other part names dropped on it opens the import panel
if command -v python3 >/dev/null; then
    mkdir -p "$work/game/data/tgl"
    python3 "$repo/tests/tools/make_test_model.py" "$work/new.gltf" joint_root weapon_box 0
    python3 "$repo/tests/tools/make_test_model.py" "$work/other.gltf" base arm 2
    "$tool" model import "$work/new.gltf" "$work/game/data/tgl/crane.tgl" >/dev/null || fail "model import"
    "$tool" anim import "$work/new.gltf" "$work/game/data/tgl/cranemove.agl" --model "$work/game/data/tgl/crane.tgl" \
        >/dev/null || fail "anim import"
    shot() { # <name> <options...>
        name=$1; shift
        out=$("$studio" --game "$work/game" --mods "$work/mods" --open smoke --lang en --screenshot "$work/$name.png" \
              "$@" 2>&1) || fail "studio ($name) exited with an error: $out"
        [ -s "$work/$name.png" ] || fail "no screenshot ($name): $out"
    }
    shot frame0 --select data/tgl/cranemove.agl --frame 0
    shot frame3 --select data/tgl/cranemove.agl --frame 3
    cmp -s "$work/frame0.png" "$work/frame3.png" && fail "the animation does not move the preview"
    shot same --select data/tgl/crane.tgl --import "$work/new.gltf"
    [ -f "$work/mods/smoke/content/data/tgl/crane.tgl" ] || fail "a model with the same parts is imported at once: $out"
    rm "$work/mods/smoke/content/data/tgl/crane.tgl"
    shot panel --select data/tgl/crane.tgl --import "$work/other.gltf"
    [ ! -f "$work/mods/smoke/content/data/tgl/crane.tgl" ] || fail "a model with other parts must ask first"
    shot anim --select data/tgl/cranemove.agl --import "$work/new.gltf"
    [ -f "$work/mods/smoke/content/data/tgl/cranemove.agl" ] || fail "animation not imported: $out"
fi

# Effects (F17): the preview plays an effect, a folder and pictures; paused at two times it differs
mkdir -p "$work/game/data/effects" "$work/game/data/objects" "$work/game/data/tgl/128" "$work/pictures"
printf 'n,flight,flash,hit,object,miss,label\r\n0,NONE,NONE,Boom,0,NONE,Red Laser\r\n' > "$work/game/data/objects/effects.csv"
"$tool" new "$work/fxmods" boom >/dev/null
"$tool" texture export "$tga" "$work/sheet.png" >/dev/null || fail "texture export"
"$tool" fx sequence "$work/sheet.png" "$work/fxmods/boom" --name Boom --grid 4x4 --seconds 2 >/dev/null || fail "fx sequence"
cp "$work/fxmods/boom/content/data/effects/boom.fx" "$work/game/data/effects/mc2.fx"
cp "$work/fxmods/boom/content/data/tgl/128/fx_boom.tga" "$work/game/data/tgl/128/"
"$tool" fx export Boom "$work/fxdir" --game "$work/game" >/dev/null || fail "fx export"
cp "$work/sheet.png" "$work/pictures/1.png"
cp "$work/sheet.png" "$work/pictures/2.png"
fxshot() { # <name> <options...>
    name=$1; shift
    out=$("$studio" --game "$work/game" --mods "$work/mods" --open smoke --lang en --screenshot "$work/$name.png" \
          "$@" 2>&1) || fail "studio ($name) exited with an error: $out"
    [ -s "$work/$name.png" ] || fail "no screenshot ($name): $out"
}
fxshot fx0 --fx Boom --fx-time 0.1
fxshot fx1 --fx Boom --fx-time 1.1
cmp -s "$work/fx0.png" "$work/fx1.png" && fail "the effect preview does not play"
fxshot fx0b --fx Boom --fx-time 0.1
cmp -s "$work/fx0.png" "$work/fx0b.png" || fail "the effect preview is not the same twice"
fxshot fxdir --import "$work/fxdir" --fx-time 0.1
fxshot fxpics --import "$work/pictures" --fx-time 0.01

"$studio" --version | grep -q "mod studio" || fail "--version"
echo "PASS: mc2modstudio"
