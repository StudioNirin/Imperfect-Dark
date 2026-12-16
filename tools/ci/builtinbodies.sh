#!/bin/bash
# builtinbodies.sh — are the bundled PD Plus characters their own slots, and
# nobody else's?
#
# The patch put the Skedar in Pelagic Guard's MP body slot (55) and Dr
# Caroll in the Maian Soldier's (56), so every sim on those bodies - FistSim
# and GunslingerSim by profile default - spawned as the new character.
# modBuiltinInit restores the stock rows and gebeanPoolRefresh appends the
# patch's rows after Agent 4 instead. This gate boots a match under gdb
# (the customsims.sh pattern) and reads the lists back: stock slots stock,
# both new characters listed, the two profile defaults resolving to
# Pelagic Guard, and Challenge 03's sentinel resolving to the Skedar slot.
#
#   builtinbodies.sh [BIN]    BIN is a file in build/ or a path (default pd.x86_64)
#
# Env: BUILD (build), OUT (build/builtinbodies-out).
#
# Exit status: 0 as expected, 1 a wrong answer, 2 a run that failed.
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
BUILD=${BUILD:-$ROOT/build}
OUT=${OUT:-$BUILD/builtinbodies-out}
BIN=${1:-pd.x86_64}

fail() { echo "FAIL builtinbodies: $1"; exit 1; }
pin() {
	grep -q "$1" "$ROOT/$2" || fail "missing $1 in $2"
}

pin '#define MPBODY_BUILTIN_SKEDAR   0xff' src/include/constants.h
pin 'modBuiltinAppendBodies' port/src/mod.c
pin 'builtinAppendedRows\[0\] = g_MpBodies\[MPBODY_PELAGIC_GUARD\]' port/src/mod.c
pin 'modBuiltinAppendBodies();' port/src/gebean.c
pin 'mpPresetBodySlot' src/game/mplayer/mplayer.c
pin 'mpbodynum = mpPresetBodySlot' src/game/mplayer/mplayer.c
pin 'mpbodynum = mpPresetBodySlot' src/game/challenge.c
pin 'bodynum == modBuiltinSkedarBody' src/game/botmgr.c
pin 'headnum = -1' src/game/botmgr.c
pin 'bundled Skedar row (bodynum 132) is not in the body list' src/game/mplayer/mplayer.c

case $BIN in
	/*) ;; */*) BIN=$(realpath "$BIN") ;; *) BIN=$BUILD/$BIN ;;
esac
[ -x "$BIN" ] || { echo "no binary at $BIN"; exit 2; }
command -v gdb >/dev/null || fail "gdb not found (the lists are read through it)"

rm -rf "$OUT"; mkdir -p "$OUT/save"
log=$OUT/builtinbodies.log
( cd "$BUILD" && SDL_VIDEODRIVER=offscreen SDL_GAMECONTROLLER_IGNORE_DEVICES=0x054c/0x0ce6,0x045e/0x028e \
	SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT=0x0000/0x0000 SDL_JOYSTICK_HIDAPI=0 \
	timeout -k 5 600 gdb -q -batch -x "$ROOT/tools/ci/builtinbodies.gdb" --args "$BIN" \
	--savedir "$OUT/save" --skip-intro --no-sound --boot-stage 0x32 --mpsims 2 \
	--spectate --endless --rng-seed 7 --fixed-step --exit-frame 120 ) > "$log" 2>&1
[ $? -eq 0 ] || { echo "run failed (see $log)"; exit 2; }
grep -q "exit-frame 120 reached" "$log" || { echo "no exit-frame line (see $log)"; exit 2; }

line=$(grep -a 'BUILTINBODIES pelagic=' "$log" | head -1)
[ -n "$line" ] || fail "no BUILTINBODIES line (see $log)"
echo "$line"
num() { echo "$line" | sed -n "s/.*$1=\(-*[0-9]*\).*/\1/p"; }

[ "$(num pelagic)" != 132 ] || fail "Pelagic Guard slot is still the Skedar"
[ "$(num maian)" != 112 ] || fail "Maian Soldier slot is still Dr Caroll"
[ "$(num skedarslot)" -ge 61 ] || fail "no appended Skedar slot"
[ "$(num carollslot)" -ge 61 ] || fail "no appended Dr Caroll slot"
[ "$(num fistres)" != 132 ] || fail "FistSim default still resolves to the Skedar"
[ "$(num gunres)" != 132 ] || fail "GunslingerSim default still resolves to the Skedar"
[ "$(num sentinelres)" = 132 ] || fail "the preset sentinel does not resolve to the Skedar"

# The same read with a mod entered whose tables are not the stock counts
# (GE-X, when it is installed here): the pool refresh bails out of its
# appends there, and the bundled rows must still go on the end or the
# sentinel falls back to slot 55 - in that mod's table, a human guard
# (Challenge 03's sims spawning as mod characters, headless).
if [ -d "$BUILD/mods/GE-X_6a_01-19-25" ]; then
	mkdir -p "$OUT/save-mod"
	log=$OUT/builtinbodies-mod.log
	( cd "$BUILD" && SDL_VIDEODRIVER=offscreen SDL_GAMECONTROLLER_IGNORE_DEVICES=0x054c/0x0ce6,0x045e/0x028e \
		SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT=0x0000/0x0000 SDL_JOYSTICK_HIDAPI=0 \
		timeout -k 5 600 gdb -q -batch -x "$ROOT/tools/ci/builtinbodies.gdb" --args "$BIN" \
		--savedir "$OUT/save-mod" --skip-intro --no-sound --moddir "mods/GE-X_6a_01-19-25" \
		--boot-stage 0x32 --mpsims 2 --spectate --endless --rng-seed 7 --fixed-step --exit-frame 120 ) > "$log" 2>&1
	[ $? -eq 0 ] || { echo "mod run failed (see $log)"; exit 2; }
	line=$(grep -a 'BUILTINBODIES pelagic=' "$log" | head -1)
	[ -n "$line" ] || fail "no BUILTINBODIES line in the mod run (see $log)"
	echo "$line"
	[ "$(num skedarslot)" -ge 61 ] || fail "no appended Skedar slot under the entered mod"
	[ "$(num sentinelres)" = 132 ] || fail "the preset sentinel falls back under the entered mod"
fi

# And after a swap away and back to stock (PDPlus, when it is installed
# here): the swap empties every file slot and puts the stock tables back,
# bundled patch with them. Row 132 must be the patch row again (its file
# and own-head bit), or its model is the stock ROM's human torso for the
# rest of the session - Challenge 03's sims headless on that machine only.
if [ -d "$BUILD/mods/PDPlus" ]; then
	mkdir -p "$OUT/save-swap"
	log=$OUT/builtinbodies-swap.log
	( cd "$BUILD" && SDL_VIDEODRIVER=offscreen SDL_GAMECONTROLLER_IGNORE_DEVICES=0x054c/0x0ce6,0x045e/0x028e \
		SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT=0x0000/0x0000 SDL_JOYSTICK_HIDAPI=0 \
		timeout -k 5 600 gdb -q -batch -x "$ROOT/tools/ci/builtinbodies.gdb" --args "$BIN" \
		--savedir "$OUT/save-swap" --skip-intro --no-sound --mod-data-swap "PDPlus,none" \
		--boot-stage 0x32 --mpsims 2 --spectate --endless --rng-seed 7 --fixed-step --exit-frame 120 ) > "$log" 2>&1
	[ $? -eq 0 ] || { echo "swap run failed (see $log)"; exit 2; }
	line=$(grep -a 'BUILTINBODIES pelagic=' "$log" | head -1)
	[ -n "$line" ] || fail "no BUILTINBODIES line in the swap run (see $log)"
	echo "$line"
	[ "$(num sentinelres)" = 132 ] || fail "the preset sentinel does not resolve after the swap"
	[ "$(num file132)" = "$(num name132)" ] || fail "row 132 does not point at Cskedar2Z after the swap (file $(num file132), name slot $(num name132))"
	[ "$(num unk132)" = 1 ] || fail "row 132 lost its own-head bit after the swap"
fi

echo "PASS builtinbodies: stock slots restored, Skedar and Dr Caroll their own"
