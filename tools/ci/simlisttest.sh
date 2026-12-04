#!/bin/bash
# simlisttest.sh - the Add/Change Simulant list reads the difficulty tiers in
# difficulty order, not in the order their saved numbers were appended in.
#
# The four mid-point tiers keep the numbers 6-9 (files and net packets carry
# those), so g_BotProfiles[] lists them after Dark. The simulants list used to
# walk that table directly: Meat, Easy, Normal, Hard, Perfect, Dark, then
# Casual, Novice, Intermediate, Elite - an afterthought at the foot of the
# section. It now walks the same interleaved order as the difficulty dropdown,
# and maps list positions back to profile numbers so focus, selection and the
# description page still name the simulant the player picked.
#
# --test-simlist (main.c, mpSimListSelfTest in setup.c) checks both directions
# of that mapping on an isolated savedir, without opening a menu.
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
BUILD=${BUILD:-$ROOT/build}
BIN=${BIN:-$BUILD/pd.x86_64}
OUT=${OUT:-$BUILD/simlist-out}
LOG=$OUT/simlisttest.log
SRC=$ROOT/src/game/mplayer/setup.c

[ -x "$BIN" ] || { echo "no $BIN"; exit 1; }
[ -f "$BUILD/data/pd.ntsc-final.z64" ] || { echo "no $BUILD/data/pd.ntsc-final.z64"; exit 1; }

# The list must ask the difficulty order for the first group, not walk the
# profile table in enum order.
awk '/static s32 mpSimListProfileAt\(/,/^}/' "$SRC" \
	| grep -qF 'mpGetDifficultyFromOrderIndex(i)' \
	|| { echo "simlist: the list still walks the profile table in enum order"; exit 1; }
grep -qF 'mpSimListProfileAt(data->list.value)' "$SRC" \
	|| { echo "simlist: rows are not translated to profile numbers"; exit 1; }
grep -qF 'mpSimListPositionOf(profilenum)' "$SRC" \
	|| { echo "simlist: an existing simulant does not reopen on its own row"; exit 1; }

rm -rf "$OUT"
mkdir -p "$OUT/save"

( cd "$BUILD" && SDL_VIDEODRIVER=${SDL_VIDEODRIVER:-offscreen} timeout -k 5 120 "$BIN" \
	--savedir "$OUT/save" --skip-intro --no-sound --test-simlist --exit-frame 120 \
	> "$LOG" 2>&1 )
rc=$?
[ $rc -eq 0 ] || { echo "run failed ($rc): see $LOG"; tail -20 "$LOG"; exit 2; }

grep -E "simlist test" "$LOG" | sed 's/^.*simlist test/simlist test/'

FAILED=$(grep -c "simlist test: FAIL" "$LOG")
if [ "$FAILED" -gt 0 ]; then
	echo "simlist: $FAILED check(s) failed"
	exit 1
fi

grep -q "simlist test: [0-9]* of [0-9]* checks as expected" "$LOG" || {
	echo "simlist: the test never reported"
	exit 1
}

COUNT=$(grep -oE "simlist test: [0-9]+ of [0-9]+ checks" "$LOG" | grep -oE "of [0-9]+" | grep -oE "[0-9]+")
if [ "${COUNT:-0}" -lt 20 ]; then
	echo "simlist: $COUNT checks ran, expected at least 20"
	exit 1
fi

echo "simlist: as expected"
