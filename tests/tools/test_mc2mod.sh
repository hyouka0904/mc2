#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only
# End-to-end test of the mc2mod tool on a scratch directory and on the
# example mods shipped in examples/.
#   test_mc2mod.sh <mc2mod binary> <repo dir>
set -u
tool=${1:?usage: test_mc2mod.sh <mc2mod> <repo_dir>}
repo=${2:?}
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
fail() { echo "FAIL: $*"; exit 1; }

# modding workflow: scaffold, add content, validate, resolve
"$tool" new "$work/mods" my_mod "My Mod" >/dev/null || fail "new"
[ -f "$work/mods/my_mod/mod.ini" ] || fail "mod.ini not created"
"$tool" new "$work/mods" my_mod >/dev/null && fail "new must refuse an existing mod"
"$tool" validate "$work/mods/my_mod" >/dev/null && fail "empty mod must not validate"
echo "pilot data" > "$work/mods/my_mod/content/data/objects/pilots.csv"
"$tool" validate "$work/mods/my_mod" | grep -q "ok: .*my_mod 0.1.0" || fail "validate"

"$tool" new "$work/mods" addon >/dev/null
# portable in-place edit (BSD sed has no plain -i and no \n in replacements)
awk '{ print } /^\[dependencies\]$/ { print "my_mod = ^0.1" }' "$work/mods/addon/mod.ini" > "$work/mod.ini.new" \
    && mv "$work/mod.ini.new" "$work/mods/addon/mod.ini"
echo "addon pilots" > "$work/mods/addon/content/data/objects/pilots.csv"
out=$("$tool" resolve "$work/mods") || fail "resolve: $out"
echo "$out" | grep -q "1. my_mod" || fail "dependency must load first: $out"
echo "$out" | grep -q "2. addon" || fail "dependent must load second: $out"
"$tool" which "$work/mods" "DATA/Objects/Pilots.csv" | grep -q "addon .*overrides my_mod" || fail "which"

"$tool" list "$work/mods" | grep -q "^addon" || fail "list"

# modpack with a missing mod is reported
"$tool" new-pack "$work/pack.ini" broken_pack my_mod ghost_mod=^1.0 >/dev/null || fail "new-pack"
"$tool" resolve "$work/mods" --pack "$work/pack.ini" | grep -q "'ghost_mod' is not installed" || fail "missing mod not reported"
"$tool" resolve "$work/mods" --pack "$work/pack.ini" >/dev/null && fail "broken pack must exit 1"

# shipped examples
"$tool" validate "$repo"/examples/mods/* >/dev/null || fail "example mods invalid"
"$tool" which "$repo/examples/mods" data/art/mcl_mm_1.tga | grep -q ": blue_main_menu" || fail "examples: blue should win"
"$tool" which "$repo/examples/mods" data/art/mcl_mm_1.tga --pack "$repo/examples/modpacks/red_menu_pack/modpack.ini" \
    | grep -q ": red_main_menu" || fail "examples: modpack should make red win"

# conversion commands (F2-F4) on files made from the example mods
tga=$(ls "$repo"/examples/mods/blue_main_menu/content/data/art/*.tga | head -1)
"$tool" texture export "$tga" "$work/menu.png" >/dev/null || fail "texture export"
"$tool" texture import "$work/menu.png" "$work/menu.tga" --like "$tga" >/dev/null || fail "texture import"
cmp -s "$tga" "$work/menu.tga" || fail "unchanged texture must convert back to the same file"
"$tool" texture import "$work/menu.png" "$work/tile.txm" >/dev/null || fail "texture import to .txm"
"$tool" texture export "$work/tile.txm" "$work/tile.png" >/dev/null || fail "texture export from .txm"
"$tool" texture import "$work/tile.png" "$work/tile2.tga" --like "$tga" >/dev/null || fail "texture import (txm pixels)"
cmp -s "$tga" "$work/tile2.tga" || fail "pixels must survive the .txm round trip"
mkdir -p "$work/game/data/art"
cp "$tga" "$work/game/data/art/menu.tga"
"$tool" fst list "$work/game" | grep -q "texture .*data/art/menu.tga" || fail "fst list"
"$tool" add "$work/game" "$work/mods/my_mod" data/art/menu.tga >/dev/null || fail "add"
[ -f "$work/mods/my_mod/content/data/art/menu.tga" ] || fail "add did not copy"
"$tool" check "$work/mods/my_mod" | grep -q "^ok:" || fail "check"
echo "terms" > "$work/game/EULA.txt"
"$tool" package "$work/mods/my_mod" "$work/my_mod.mc2mod" --game "$work/game" | grep -q "EULA" || fail "package"
[ -s "$work/my_mod.mc2mod" ] || fail "package wrote nothing"

# packages (F5): package -> install -> list / resolve like a folder
"$tool" validate "$work/my_mod.mc2mod" | grep -q "ok: .*my_mod 0.1.0" || fail "validate package"
"$tool" install "$work/my_mod.mc2mod" "$work/player_mods" | grep -q "installed my_mod" || fail "install"
[ -f "$work/player_mods/my_mod.mc2mod" ] || fail "install did not copy"
"$tool" list "$work/player_mods" | grep -q "^my_mod .*\[package\]" || fail "list package"
"$tool" which "$work/player_mods" data/art/menu.tga | grep -q ": my_mod" || fail "which package"
echo "not a zip" > "$work/bad.mc2mod"
"$tool" install "$work/bad.mc2mod" "$work/player_mods" >/dev/null && fail "install must refuse a bad package"
cp "$work/bad.mc2mod" "$work/player_mods/"
"$tool" list "$work/player_mods" | grep -q "error: .*bad.mc2mod: not a zip file" || fail "bad package not listed"
# the screenshot tests' packages are the example mods, packaged
for m in blue_main_menu red_main_menu; do
    "$tool" package "$repo/examples/mods/$m" "$work/$m.mc2mod" >/dev/null || fail "package $m"
    cmp -s "$work/$m.mc2mod" "$repo/tests/golden/mods/$m.mc2mod" ||
        fail "tests/golden/mods/$m.mc2mod is out of date: mc2mod package examples/mods/$m tests/golden/mods/$m.mc2mod"
done

# game text (F7): the test mod's bad entry is reported, the good ones counted
out=$("$tool" validate "$repo/tests/fixtures/mods/menu_text")
[ $? -eq 1 ] || fail "validate must report the bad text entry"
echo "$out" | grep -q "error: localization/en/strings.txt:3: IDS_MM_LOAD: placeholders \[%d\] differ" ||
    fail "bad text entry not reported: $out"
echo "$out" | grep -q "text: localization/zh-TW/strings.txt: 1 entries" || fail "text entries not counted: $out"
cp -r "$repo/tests/fixtures/mods/menu_text" "$work/menu_text"
printf 'IDS_MM_EXIT\tLEAVE BASE\nIDS_NO_SUCH_TEXT\tx\n' > "$work/menu_text/content/localization/en/strings.txt"
"$tool" check "$work/menu_text" | grep -q "IDS_NO_SUCH_TEXT is not a game text" || fail "check: unknown name"
printf 'IDS_MM_EXIT\tLEAVE BASE\n' > "$work/menu_text/content/localization/en/strings.txt"
"$tool" check "$work/menu_text" | grep -q "^ok:" || fail "check: good text refused"

# the sample mod "Mod Starter Kit" (F8): valid, one example of each kind,
# and a copy of it is a new mod that is turned on
kit="$repo/examples/mods/starter_kit"
out=$("$tool" validate "$kit") || fail "starter kit invalid: $out"
echo "$out" | grep -q "text: localization/zh-TW/strings.txt: 2 entries" || fail "starter kit text: $out"
for f in data/art/mcl_mm_1.tga data/objects/compbas.csv data/sound/music27.wav data/sound/support.pak \
         assets/graphics/agencyfb17.bmp assets/graphics/agencyfb17.glyph; do
    [ -f "$kit/content/$f" ] || fail "starter kit lacks $f"
done
grep -q "^143,.*,ER Laser,.*,9.90," "$kit/content/data/objects/compbas.csv" || fail "starter kit: ER Laser damage"
grep -q "^enabled = false" "$kit/mod.ini" || fail "the starter kit source must stay off (examples/mods tests)"
# client part / game part (F9): only the stats table must match in LAN games
for want in "part: client data/art/mcl_mm_1.tga" "part: client data/sound/support.pak" \
            "part: client data/sound/music27.wav" "part: client assets/graphics/agencyfb17.bmp" \
            "part: client localization/zh-tw/strings.txt" "part: game   data/objects/compbas.csv" \
            "parts: 7 client, 1 game"; do
    echo "$out" | grep -qF "$want" || fail "starter kit parts lack '$want': $out"
done
"$tool" validate "$repo/examples/mods/blue_main_menu" | grep -q "parts: 1 client, 0 game" || fail "texture mod parts"
"$tool" package "$kit" "$work/starter_kit.mc2mod" >/dev/null || fail "package starter kit"
"$tool" new-from "$work/kit_copies" "$work/starter_kit.mc2mod" my_kit "My Kit" >/dev/null || fail "new-from package"
"$tool" new-from "$work/kit_copies" "$kit" my_kit2 >/dev/null || fail "new-from folder"
"$tool" new-from "$work/kit_copies" "$kit" my_kit2 >/dev/null && fail "new-from must refuse an existing mod"
grep -q "^id = my_kit$" "$work/kit_copies/my_kit/mod.ini" || fail "new-from: id"
grep -q "^name = My Kit$" "$work/kit_copies/my_kit/mod.ini" || fail "new-from: name"
grep -q "^name\." "$work/kit_copies/my_kit/mod.ini" && fail "new-from: the kit's names in other languages stay"
grep -q "^enabled = true$" "$work/kit_copies/my_kit/mod.ini" || fail "new-from: enabled"
[ -f "$work/kit_copies/my_kit/guide/README.md" ] || fail "new-from: guide not copied"
cmp -s "$kit/content/data/sound/support.pak" "$work/kit_copies/my_kit/content/data/sound/support.pak" ||
    fail "new-from: content differs"
"$tool" validate "$work/kit_copies/my_kit" | grep -q "ok: .*my_kit 0.1.0" || fail "new-from: copy invalid"
"$tool" list "$work/kit_copies" | grep -q "^my_kit2" || fail "new-from: copy not listed"
"$tool" list "$work/kit_copies" | grep -q "^my_kit2 .*\[client 7, game 1\]" || fail "list: part counts"
"$tool" which "$work/kit_copies" data/objects/compbas.csv | grep -q "game part: unit, weapon" || fail "which: part"

"$tool" bogus >/dev/null 2>&1; [ $? -eq 2 ] || fail "unknown command must exit 2"
# models and animations (F16): a two-part model with a moving part, made here
gltf_model() { python3 "$repo/tests/tools/make_test_model.py" "$@"; }
if command -v python3 >/dev/null; then
    gltf_model "$work/new.gltf" joint_root weapon_box 0 || fail "test model"
    mkdir -p "$work/game/data/tgl"
    "$tool" model import "$work/new.gltf" "$work/game/data/tgl/crane.tgl" >/dev/null || fail "model import"
    "$tool" anim import "$work/new.gltf" "$work/game/data/tgl/cranemove.agl" --model "$work/game/data/tgl/crane.tgl" \
        | grep -q "4 frames" || fail "anim import"
    "$tool" model formats | grep -q "^.gltf" || fail "model formats"
    for f in $("$tool" model formats | awk '{ print $1 }'); do
        "$tool" model export data/tgl/crane.tgl "$work/out$f" --game "$work/game" >/dev/null || fail "model export $f"
        "$tool" model import "$work/out$f" "$work/back.tgl" --like "$work/game/data/tgl/crane.tgl" \
            | grep -q "same as the original" || fail "round trip $f"
    done
    "$tool" anim export data/tgl/cranemove.agl "$work/anim.glb" --game "$work/game" >/dev/null || fail "anim export"
    "$tool" anim import "$work/anim.glb" "$work/back.agl" --like data/tgl/cranemove.agl --game "$work/game" \
        | grep -q "same as the original" || fail "anim round trip"
    "$tool" anim export data/tgl/cranemove.agl "$work/anim.obj" --game "$work/game" >/dev/null && fail "OBJ holds no animation"
    # a replacement with other names: refused, listed, mapped
    gltf_model "$work/other.gltf" base arm 2
    out=$("$tool" model import "$work/other.gltf" "$work/mods/my_mod" --game "$work/game" --as data/tgl/crane.tgl \
          --no-auto-map --parts) && fail "missing parts must be refused: $out"
    echo "$out" | grep -q "part: weapon_box .*missing" || fail "missing part not listed: $out"
    "$tool" model import "$work/other.gltf" "$work/mods/my_mod" --game "$work/game" --as data/tgl/crane.tgl \
        --map base=joint_root --map arm=weapon_box >/dev/null || fail "--map"
    "$tool" anim import "$work/other.gltf" "$work/mods/my_mod" --game "$work/game" --as data/tgl/cranemove.agl \
        --map base=joint_root --map arm=weapon_box >/dev/null || fail "anim import with --map"
    [ -f "$work/mods/my_mod/content/data/tgl/crane.tgl" ] || fail "model not in the mod"
    cmp -s "$work/game/data/tgl/cranemove.agl" "$work/mods/my_mod/content/data/tgl/cranemove.agl" \
        && fail "the changed animation is the original"
    "$tool" check "$work/mods/my_mod" | grep -q "^ok:" || fail "check with a model and an animation"
fi

# effects (F17): a picture sequence is the test game's effect library
mkdir -p "$work/fxgame/data/effects" "$work/fxgame/data/objects"
printf 'n,flight,flash,hit,object,miss,label\r\n0,NONE,NONE,Boom,0,NONE,Red Laser\r\n1,NONE,NONE,NONE,0,Boom,Gun\r\n' \
    > "$work/fxgame/data/objects/effects.csv"
"$tool" new "$work/fxmods" boom >/dev/null || fail "new (effects)"
"$tool" fx sequence "$work/menu.png" "$work/fxmods/boom" --name Boom --grid 2x2 --seconds 1 >/dev/null || fail "fx sequence"
cp "$work/fxmods/boom/content/data/effects/boom.fx" "$work/fxgame/data/effects/mc2.fx"
mkdir -p "$work/fxgame/data/tgl/128"
cp "$work/fxmods/boom/content/data/tgl/128/fx_boom.tga" "$work/fxgame/data/tgl/128/"
"$tool" fx list --game "$work/fxgame" | grep -q "Boom" || fail "fx list"
"$tool" fx unpack "$work/fxall" --game "$work/fxgame" >/dev/null || fail "fx unpack"
"$tool" fx pack "$work/fxall" "$work/packed.fx" >/dev/null || fail "fx pack"
cmp -s "$work/packed.fx" "$work/fxgame/data/effects/mc2.fx" || fail "the effect library must pack to the same file"
"$tool" fx export Boom "$work/fx1" --game "$work/fxgame" >/dev/null || fail "fx export"
"$tool" fx curves export "$work/fx1" "$work/curves.csv" >/dev/null || fail "fx curves export"
"$tool" fx curves import "$work/curves.csv" "$work/fx1" >/dev/null || fail "fx curves import"
"$tool" new "$work/fxmods" same >/dev/null
"$tool" fx import "$work/fx1" "$work/fxmods/same" --game "$work/fxgame" >/dev/null || fail "fx import"
cmp -s "$work/fxmods/same/content/data/effects/boom.fx" "$work/packed.fx" || fail "an unchanged effect must stay the same"
[ ! -e "$work/fxmods/same/content/data/tgl" ] || fail "an unchanged picture must not be copied"
sed 's/^red = .*/red = 0.25/' "$work/fx1/effect.txt" > "$work/effect.new" && mv "$work/effect.new" "$work/fx1/effect.txt"
"$tool" fx import "$work/fx1" "$work/fxmods/same" --game "$work/fxgame" >/dev/null || fail "fx import (changed)"
cmp -s "$work/fxmods/same/content/data/effects/boom.fx" "$work/packed.fx" && fail "the change is lost"
"$tool" fx weapon "$work/fxmods/same" Gun Hit=Boom --game "$work/fxgame" >/dev/null || fail "fx weapon"
grep -q 'st Hit = "Boom"' "$work/fxmods/same/content/data/effects/weapon_1.fit" || fail "fx weapon: not written"
"$tool" fx weapon "$work/fxmods/same" Gun Hit=Nothing --game "$work/fxgame" >/dev/null && fail "fx weapon: unknown effect"
"$tool" check "$work/fxmods/same" | grep -q "^ok:" || fail "check with effects"
head -c 100 "$work/packed.fx" > "$work/fxmods/same/content/data/effects/cut.fx"
"$tool" check "$work/fxmods/same" | grep -q "cut.fx" || fail "check: a cut effect file is not reported"

echo "PASS: mc2mod"
