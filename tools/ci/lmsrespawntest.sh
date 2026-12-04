#!/bin/bash
# lmsrespawntest.sh - One Shall Stand... takes the death screen away itself.
#
# The report (2026-11-29): in lives mode a killed player can sit on the black
# "Press START" screen indefinitely while the match goes on without them.
# Challenge already had the answer - player.c's deadtimer forces the new life
# after its wait and mplayer.c prints the wait as a whole-second countdown -
# so LMS now uses the same clock with three seconds, but only while the
# player still has a life. An eliminated player keeps the death screen and
# the spectator camera.
#
# Two loopback pairs, no lobby server: a host's --net-test-kill drops slot 1
# at tick 600 and --net-test-deathlog logs each death and respawn on both
# machines. With three lives the respawn must come ~3s later (plus the fall
# and fade before the countdown starts); with one the death is elimination
# and there must be no respawn at all.
#
#   lmsrespawntest.sh [BIN]   BIN a file name in build/ (pd.x86_64) or a path
#
# Env: OUT (build/lmsrespawn-out), PORT (27510), MODDIR (mod_allinone).
# Exit status: 0 all good, 1 a check failed, 2 a run failed to start.
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
BUILD=${BUILD:-$ROOT/build}
OUT=${OUT:-$BUILD/lmsrespawn-out}
PORT=${PORT:-27510}
MODDIR=${MODDIR:-mod_allinone}
BIN=${1:-pd.x86_64}
case $BIN in /*) ;; */*) BIN=$(realpath "$BIN") ;; *) BIN=$BUILD/$BIN ;; esac
[ -x "$BIN" ] || { echo "FAIL: no game at $BIN"; exit 2; }

status=0
fail() { echo "FAIL $*"; status=1; }
pass() { echo "ok   $*"; }

waitfor() {
	local log=$1 pattern=$2 n=$3
	while [ "$n" -gt 0 ]; do
		grep -q -- "$pattern" "$log" 2>/dev/null && return 0
		n=$((n - 1))
		sleep 1
	done
	return 1
}

game() {
	local label=$1 t=$2; shift 2
	local save=$OUT/save-$label
	rm -rf "$save"; mkdir -p "$save"
	cd "$BUILD" || exit 2
	exec timeout -k 5 "$t" stdbuf -oL -eL "$BIN" --savedir "$save" \
		--skip-intro --no-sound --moddir "$MODDIR" "$@" > "$OUT/$label.log" 2>&1
}

run_case() {
	local name=$1 lives=$2
	game "$name-host" 240 --host "$PORT" --net-test-host 1 --net-test-stage 0x32 \
		--net-test-scenario 7 --net-test-lives "$lives" --net-test-sims 0 --rng-seed 1 \
		--net-test-kill 1,600 --net-test-deathlog --exit-frame 1600 --log &
	local host=$!
	waitfor "$OUT/$name-host.log" 'net: hosting on UDP port' 60 || {
		fail "$name: the host did not start"; kill -TERM "$host" 2>/dev/null; wait "$host" 2>/dev/null; return; }

	game "$name-client" 230 --connect "127.0.0.1:$PORT" --net-test-join \
		--net-test-deathlog --exit-frame 1600 --log &
	local client=$!
	wait "$client"
	kill -TERM "$host" 2>/dev/null
	wait "$host" 2>/dev/null
}

rm -rf "$OUT"; mkdir -p "$OUT"
export SDL_VIDEODRIVER=${SDL_VIDEODRIVER:-offscreen} \
	SDL_GAMECONTROLLER_IGNORE_DEVICES=0x054c/0x0ce6,0x045e/0x028e \
	SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT=0x0000/0x0000 SDL_JOYSTICK_HIDAPI=0

run_case lives3 3
run_case lives1 1

H=$OUT/lives3-host.log; C=$OUT/lives3-client.log
for side in "$H" "$C"; do
	grep -q 'FATAL\|Segmentation\|Aborted' "$side" && fail "lives3: $(basename "$side") crashed"
done
hd=$(sed -n 's/.*deathlog: slot 1 died at tick \([0-9]*\).*/\1/p' "$H" | head -1)
hr=$(sed -n 's/.*deathlog: slot 1 respawned at tick \([0-9]*\).*/\1/p' "$H" | head -1)
cd=$(sed -n 's/.*deathlog: slot 1 died at tick \([0-9]*\).*/\1/p' "$C" | head -1)
cr=$(sed -n 's/.*deathlog: slot 1 respawned at tick \([0-9]*\).*/\1/p' "$C" | head -1)
cs=$(sed -n 's/.*lms: death clock started chrnum [0-9]* delay [0-9]* frame \([0-9]*\).*/\1/p' "$H" | head -1)
echo "     lives3: host died $hd clock $cs respawned $hr; client died $cd respawned $cr"
# The fall, blood and fade come before the clock: asserting death-to-respawn
# would measure those, not the fix. The clock's own start line is the zero.
[ "$(grep -c 'lms: death clock expired' "$H")" -ge 1 ] && pass "lives3: the host's death clock ran out" \
	|| fail "lives3: the host's death clock never ran out"
if [ -n "$cs" ] && [ -n "$hr" ] && [ "$((hr - cs))" -ge 150 ] && [ "$((hr - cs))" -le 300 ]; then
	pass "lives3: the death screen let go itself $((hr - cs)) ticks after the clock started (three seconds)"
else
	fail "lives3: no forced respawn in the three-second window after the clock started"
fi
if [ "$(grep -c 'lms: death clock started' "$C")" = 1 ]; then
	pass "lives3: the client's clock started once and did not re-arm"
else
	fail "lives3: the client's clock re-armed (or never started): it should start once per life"
fi

if [ -n "$hd" ] && [ -n "$cd" ] && [ -n "$hr" ] && [ -n "$cr" ] \
		&& [ "$((cd - hd))" -le 30 ] && [ "$((hd - cd))" -le 30 ] \
		&& [ "$((cr - hr))" -le 30 ] && [ "$((hr - cr))" -le 30 ]; then
	pass "lives3: host and client agree on both ticks"
else
	fail "lives3: the death or respawn did not cross at the same tick"
fi

H=$OUT/lives1-host.log; C=$OUT/lives1-client.log
[ "$(grep -c 'deathlog: slot 1 died' "$H")" -ge 1 ] && pass "lives1: the last life was spent" \
	|| fail "lives1: no death was logged"
[ "$(grep -c 'lms: death clock started' "$H")" = 0 ] && pass "lives1: no death clock for the eliminated player" \
	|| fail "lives1: the host started a clock with no lives left"
[ "$(grep -c 'deathlog: slot 1 respawned' "$H")" = 0 ] && pass "lives1: an eliminated player is not forced back in (host)" \
	|| fail "lives1: the host forced a respawn with no lives left"
[ "$(grep -c 'deathlog: slot 1 respawned' "$C")" = 0 ] && pass "lives1: an eliminated player is not forced back in (client)" \
	|| fail "lives1: the client respawned with no lives left"
[ "$(grep -c 'lms: death clock started' "$C")" = 0 ] && pass "lives1: the client started no death clock" \
	|| fail "lives1: the client started a clock with no lives left"

# Source pins: the clock is LMS's when lives remain, the countdown is still
# the shared whole-second renderer, and a new life clears the clock.
S=$ROOT/src/game/player.c
awk '/The death screen.s own clock/,/^						}/' "$S" | grep -q 'TICKS(180)' \
	|| fail 'LMS lost its three-second death clock'
awk '/The death screen.s own clock/,/^						}/' "$S" | grep -q 'lmsLivesSpent(chr)' \
	|| fail 'the death clock can force an eliminated player back in'
grep -qF 'deadtimer = -1' "$S" && grep -qF 'deadtimer = -1' "$ROOT/src/game/playermgr.c" \
	|| fail 'a new life can inherit the old death clock'
grep -qF 'deadtimer + TICKS(60) - 1' "$ROOT/src/game/mplayer/mplayer.c" \
	|| fail 'the death screen lost its whole-second countdown'
pass 'death clock, veto, reset and countdown pinned'

exit $status
