#!/bin/bash
# disarmtest.sh - a player holding a fork gun can be disarmed again.
#
# bgunDisarm (bondgun.c) admitted a victim's gun by
# weaponHost(weaponnum) <= WEAPON_RCP45, the end of the stock table. A fork
# gun hosts itself (data.h: weaponHost only remaps GoldenEye guns and the
# Bowcaster), at numbers past that end, so every fork gun but the Bowcaster
# failed the gate: the disarm swing dizzied its victim and left the gun in
# their hands. The gate now admits WEAPON_IS_FORK beside the stock bound.
#
# The runtime half (disarmtest.gdb) arms the local player with a DMR-392
# (141) in a live seeded match, calls bgunDisarm as chrDamage does on a
# player victim, and checks the hand is unarmed once the queued switch
# lands, with a stock Falcon 2 as the control. Needs the ROM in build/data
# and gdb, like customsims.sh.
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
BUILD=${BUILD:-$ROOT/build}
BIN=${BIN:-$BUILD/pd.x86_64}
OUT=${OUT:-$BUILD/disarm-out}
LOG=$OUT/disarmtest.log
SRC=$ROOT/src/game/bondgun.c

fail() { echo "FAIL disarm: $*"; exit 1; }

[ -x "$BIN" ] || { echo "no $BIN"; exit 1; }
[ -f "$BUILD/data/pd.ntsc-final.z64" ] || { echo "no $BUILD/data/pd.ntsc-final.z64"; exit 1; }

# The gate admits fork guns beside the stock bound, and still refuses the
# undroppable (unarmed and mission pieces keep their WEAPONFLAG check).
grep -qF 'weaponHost(weaponnum) <= WEAPON_RCP45 || WEAPON_IS_FORK(weaponnum)' "$SRC" \
	|| fail 'bgunDisarm does not admit fork guns past the stock bound'
grep -qF '!weaponHasFlag(weaponnum, WEAPONFLAG_UNDROPPABLE)' "$SRC" \
	|| fail 'bgunDisarm lost its undroppable refusal'

rm -rf "$OUT"
mkdir -p "$OUT/save"

( cd "$BUILD" && SDL_VIDEODRIVER=${SDL_VIDEODRIVER:-offscreen} timeout -k 5 300 gdb -q -batch -x "$ROOT/tools/ci/disarmtest.gdb" --args "$BIN" \
	--savedir "$OUT/save" --skip-intro --no-sound --boot-stage 0x32 --mpsims 4 \
	--endless --rng-seed 7 --fixed-step --exit-frame 480 \
	> "$LOG" 2>&1 )
rc=$?
[ $rc -eq 0 ] || { echo "run failed ($rc): see $LOG"; exit 2; }

grep -q "exit-frame 480 reached" "$LOG" || fail "game did not exit cleanly (see $LOG)"

# The equip landed (141 is WEAPON_DMR392, 2 the Falcon 2, 1 unarmed), the
# disarm queued the switch to unarmed, and the hand read unarmed once the
# switch had landed - for the fork gun and for the stock control alike.
grep -q "DISARMTEST f180 before weapon=141 switchto=-1" "$LOG" \
	|| fail 'the DMR-392 was never in hand (see LOG)'
grep -q "DISARMTEST f180 disarmed DMR switchto=1" "$LOG" \
	|| fail 'disarming the DMR-392 did not queue the switch to unarmed'
grep -q "DISARMTEST f240 after DMR weapon=1 gunctrl=1" "$LOG" \
	|| fail 'the DMR-392 holder was still armed after the disarm'
grep -q "DISARMTEST f360 before weapon=2 switchto=-1" "$LOG" \
	|| fail 'the Falcon 2 was never in hand (see LOG)'
grep -q "DISARMTEST f420 after FALCON2 weapon=1 gunctrl=1" "$LOG" \
	|| fail 'the Falcon 2 holder was still armed after the disarm'

echo "disarm: as expected"
