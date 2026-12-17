#!/bin/bash
# gungameladders.sh - the Gun Game ladders a player saves, and the editor page
# that saves them
#
# The store (port/src/gungameladders.c) keeps a saved ladder as its rungs in
# WEAPON_* ids, as the live ladder holds them - not the editor's dropdown
# indices, which move with the weapon table a mod imports (the reason
# mpweaponsets.c keeps weapon numbers for the same reason). The store is the
# live ladder's mirror and joins no list: the editor tracks which saved ladder
# it stands on, and a rung, length or reset edit retires the mark.
#
# --test-gungameladders (main.c, mpGunGameLaddersSelfTest) runs the checks at
# startup against $S/gungameladders-test.bin, so a run never touches a player's
# own ladders. The game exits after a second of frames and the log is judged.
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
BUILD=${BUILD:-$ROOT/build}
BIN=${BIN:-$BUILD/pd.x86_64}
OUT=${OUT:-$BUILD/gungameladders-out}
LOG=$OUT/gungameladders.log

[ -x "$BIN" ] || { echo "no $BIN"; exit 1; }
[ -f "$BUILD/data/pd.ntsc-final.z64" ] || { echo "no $BUILD/data/pd.ntsc-final.z64"; exit 1; }

rm -rf "$OUT"
mkdir -p "$OUT/save"

( cd "$BUILD" && SDL_VIDEODRIVER=${SDL_VIDEODRIVER:-offscreen} timeout -k 5 240 "$BIN" \
	--savedir "$OUT/save" --skip-intro --no-sound --test-gungameladders --exit-frame 120 \
	> "$LOG" 2>&1 )
rc=$?
[ $rc -eq 0 ] || { echo "run failed ($rc): see $LOG"; tail -20 "$LOG"; exit 2; }

grep -E "gungameladders" "$LOG" | sed 's/^.*gungameladders/gungameladders/'

FAILED=$(grep -c "gungameladders test: FAIL" "$LOG")
if [ "$FAILED" -gt 0 ]; then
	echo "gungameladders: $FAILED check(s) failed"
	exit 1
fi

grep -q "gungameladders test: all .* checks as expected" "$LOG" || {
	echo "gungameladders: the test never reported"
	exit 1
}

test ! -e "$OUT/save/gungameladders-test.bin" || {
	echo "gungameladders: the scratch file outlived the test"
	exit 1
}

# The store, the flag and the editor page: the same wiring the weapon sets'
# store has, minus the list placement (a ladder is not a floor set).
G=$ROOT/port/src/gungameladders.c
H=$ROOT/port/include/gungameladders.h
INC=$ROOT/src/game/mplayer/scenarios/gungame.inc
MAIN=$ROOT/port/src/main.c

[ -f "$G" ] && [ -f "$H" ] || { echo "gungameladders: the store is missing"; exit 1; }
grep -qF -- '--test-gungameladders' "$MAIN" || { echo "gungameladders: the flag is not registered"; exit 1; }
grep -qF 'mpGunGameLaddersInit()' "$MAIN" || { echo "gungameladders: the store is not read at startup"; exit 1; }
grep -qF 'mpGunGameLaddersSelfTest()' "$MAIN" || { echo "gungameladders: the self-test is not called at boot"; exit 1; }
grep -qF 'mpGunGameLaddersSave(' "$INC" || { echo "gungameladders: the editor does not save"; exit 1; }
grep -qF 'menuhandlerMpGunGameLadderSet' "$INC" || { echo "gungameladders: the editor has no Set row"; exit 1; }
grep -qF 'g_GunGameLadderSetNameMenuDialog' "$INC" || { echo "gungameladders: the name page is missing"; exit 1; }

# The wire: RULES carries the ladder by weapon id, and the client applies it
NS=$ROOT/port/src/net/netrules.c
grep -qF 'protocol 54) the Gun Game ladder' "$NS" || { echo "gungameladders: RULES does not carry the ladder"; exit 1; }
grep -qF 'gungameLadderNormalize()' "$NS" || { echo "gungameladders: the arriving ladder is not normalised"; exit 1; }

echo "gungameladders: as expected"