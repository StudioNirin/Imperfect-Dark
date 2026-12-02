#!/bin/bash
# boltduel.sh - a Bowcaster bolt must be stopped by the player it is aimed at.
#
# Two seats, stage 0x32, each given a Bowcaster, each walked to within 160
# units of the other and holding fire across the wire - the reported case: a
# small room, players visible and near, bolts passing clean through bodies
# with no damage, no blood and no spend (src/game/propobj.c func0f06c28c: a
# body hit deeper than one tick's segment was thrown away, and the bolt died
# bouncing off the body's clip cylinder).
#
# What proves the window, not the aim: --bolt-trace logs a BOLT winaccept
# line for every body hit whose face sits past one tick's segment - only the
# fixed window can own those, and code with the old window cannot log one at
# all, whatever the duel does. The assertion sums them over two duels (each
# seat pair twice, own ports and saves), with the body hits and the seats'
# replicated tallies checked weakly alongside.
#
# Honest note on the harness: its aim tracks the victim's feet from the
# shooter's eye height with gain 0.5, so delivery to the body is a run-to-run
# lottery - some duels land a dozen bolts, some land none on no arrival at
# all. Summing two duels absorbs it: every sample of the fixed window has
# owned four or more hits across the pair. If this gate ever goes red with a
# green fix, read the per-duel ledger before believing it.
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
BUILD=${BUILD:-$ROOT/build}
BIN=${BIN:-$BUILD/pd.x86_64}
OUT=${OUT:-$BUILD/boltduel-out}
case "$OUT" in /*) ;; *) OUT=$ROOT/$OUT ;; esac
PORT=${PORT:-27812}
[ -x "$BIN" ] || { echo "no $BIN"; exit 1; }
[ -f "$BUILD/data/pd.ntsc-final.z64" ] || { echo "no $BUILD/data/pd.ntsc-final.z64"; exit 1; }
status=0
fail() { echo "FAIL $*"; status=1; }
pass() { echo "ok   $*"; }
export SDL_VIDEODRIVER=${SDL_VIDEODRIVER:-offscreen} SDL_GAMECONTROLLER_IGNORE_DEVICES=0x054c/0x0ce6,0x045e/0x028e \
	SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT=0x0000/0x0000 SDL_JOYSTICK_HIDAPI=0

INI="[Mod]\nLoadModels=0\nXblaMeshes=${XBLAMESHES:-0}\nXblaMeshPose=${XBLAMESHES:-0}\nStartArmed=0\n"
# hold fire from frame 200 to 2000: ~40 bolts per seat.
printf '200 2000 0x2000 0 0 0 0 0 0\n' > /tmp/boltduel-fire.$$.script
FIRE=/tmp/boltduel-fire.$$.script

game() {
	local label=$1 t=$2; shift 2
	local save=$OUT/save-$label
	rm -rf "$save"; mkdir -p "$save"
	printf '%b' "$INI" > "$save/pd.ini"
	cd "$BUILD" || exit 2
	exec timeout -k 5 "$t" stdbuf -oL -eL "$BIN" --savedir "$save" --skip-intro --no-sound "$@" > "$OUT/$label.log" 2>&1
}

waitfor() {
	local log=$1 pattern=$2 n=$3
	while [ "$n" -gt 0 ]; do
		grep -q -- "$pattern" "$log" 2>/dev/null && return 0
		sleep 1; n=$((n - 1))
	done
	return 1
}

winacceptsum=0
hitsum=0

# one duel: same stage, same seed, same script; the pair walk toward each
# other to 160 units - aimat args: seat, pitch offset, aim gain, stop distance
duel() {
	local n=$1
	local port=$((PORT + n)) out=$OUT/d$n
	local H=$OUT/d$n-host.log C=$OUT/d$n-client.log
	rm -rf "$out"; mkdir -p "$out"
	local fire=$out/fire.script
	cp "$FIRE" "$fire"

	game "d$n-host" 200 --host "$port" --net-test-host 1 --net-test-stage 0x32 --net-test-end-frame 2200 \
		--net-test-input "$fire" --net-test-aimat "1,0,0.5,160" \
		--rng-seed 7 --net-test-give 200,0x88 --net-test-give-host --bolt-trace --log &
	local host=$!
	waitfor "$H" "net: hosting on UDP port" 90 || { echo "no host on duel $n"; kill -TERM "$host" 2>/dev/null; wait "$host" 2>/dev/null; return 1; }
	game "d$n-client" 190 --connect "127.0.0.1:$port" --net-test-join --net-test-input "$fire" \
		--net-test-aimat "0,0,0.5,160" --bolt-trace --log &
	local client=$!

	waitfor "$C" "net: match 1: GO" 150 || fail "duel $n: client never got GO"
	waitfor "$H" "net: match 1 ended; scores and awards sent" 150 || fail "duel $n: host never ended the match"
	sleep 3

	for p in $(pgrep -x "$(basename "$BIN" | cut -c1-15)" 2>/dev/null); do
		tr '\0' ' ' < "/proc/$p/cmdline" 2>/dev/null | grep -q -- "--savedir $OUT/save-d$n-" && kill -TERM "$p" 2>/dev/null
	done
	wait "$host" 2>/dev/null
	wait "$client" 2>/dev/null

	local w h
	w=$(grep -c 'BOLT winaccept' "$H")
	h=$(grep -cE 'BOLT hit .*hitprop 6' "$H")
	printf 'duel %d: window-owned hits %d, body hits %d\n' "$n" "$w" "$h"
	grep -h '^netstats ' "$H" | sed -n 's/.*\(netstats [0-9].*\)/\1/p' | sort -u
	winacceptsum=$((winacceptsum + w))
	hitsum=$((hitsum + h))
}

rm -rf "$OUT"
mkdir -p "$OUT"
duel 1 || true
duel 2 || true
rm -f "$FIRE"

printf 'window-owned hits across the pair: %d\n' "$winacceptsum"
printf 'body hits across the pair: %d\n' "$hitsum"

if [ "$winacceptsum" -lt 4 ]; then
	fail "only $winacceptsum body hits landed beyond one tick's segment across both duels - the widened window is not carrying hits, and bolts pass through bodies again"
else
	pass "$winacceptsum body hits landed beyond one tick's segment"
fi

if [ "$hitsum" -lt 2 ]; then
	fail "only $hitsum bolts hit a player's body outright across both duels"
else
	pass "$hitsum bolts hit a player's body across the wire"
fi

# The seats' own tallies must see their shots count as hits online - the
# report's symptom was hits that never registered anywhere. Summed over both
# duels and both seats: a seat killed early can end its own tally at nought.
total=0
found=0
for H in "$OUT/d1-host.log" "$OUT/d2-host.log"; do
	[ -f "$H" ] || continue
	for slot in 0 1; do
		hits=$(grep -oE "^netstats $slot shots [0-9]+ hits [0-9]+" "$H" | head -1 | grep -oE 'hits [0-9]+' | grep -oE '[0-9]+')
		[ -n "$hits" ] && { total=$((total + hits)); found=$((found + 1)); }
	done
done
[ "$found" -ge 2 ] || fail "the duels logged no seat hit tallies"
if [ "$total" -lt 2 ]; then
	fail "the seats' tallies saw only $total hits between them - hits are not registering online"
else
	pass "the seats' tallies saw $total hits online"
fi

exit $status
