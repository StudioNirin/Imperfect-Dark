#!/bin/bash
# popacaptest.sh - Pop a Cap's victim order: with teams on it cycles teams
# (reshuffled each pass) so no two consecutive victims share a team while
# another team still has an unvisited player; with teams off it stays the
# plain shuffled permutation.
#
# A loopback host boots scenario 3 with --net-test-teams 3 and 6 sims. The
# The host deals teams by slot (netsession.c) and sims are allocated in
# random config order, so chr -> team cannot be assumed from indices: the
# mode's own order line carries chr:team pairs, and the assertions read
# those. The last order line in the log is the match's (the first-victim
# regeneration wins over the stage-load reset). No ptrace: off the log.
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
BUILD=${BUILD:-$ROOT/build}
BIN=${BIN:-$BUILD/pd.x86_64}
OUT=${OUT:-$BUILD/popacap-out}
PORT=${PORT:-27880}

[ -x "$BIN" ] || { echo "no $BIN"; exit 1; }
[ -f "$BUILD/data/pd.ntsc-final.z64" ] || { echo "no $BUILD/data/pd.ntsc-final.z64"; exit 1; }

status=0
fail() { echo "FAIL $*"; status=1; }
pass() { echo "ok   $*"; }

ROOTSRC=$ROOT/src
grep -qF 'buckets[MAX_TEAMS][MAX_MPCHRS]' "$ROOTSRC/game/mplayer/scenarios/popacap.inc" \
	|| fail 'the team-cycle order is not built in pacReset'

rm -rf "$OUT"
mkdir -p "$OUT"
export SDL_VIDEODRIVER=${SDL_VIDEODRIVER:-offscreen} SDL_GAMECONTROLLER_IGNORE_DEVICES=0x054c/0x0ce6,0x045e/0x028e \
	SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT=0x0000/0x0000 SDL_JOYSTICK_HIDAPI=0

INI='[Mod]\nLoadModels=0\nXblaMeshes=0\nStartArmed=1\n'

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

killruns() {
	for p in $(pgrep -x "$(basename "$BIN" | cut -c1-15)" 2>/dev/null); do
		tr '\0' ' ' < "/proc/$p/cmdline" 2>/dev/null | grep -q -- "--savedir $OUT/save-" && kill -TERM "$p" 2>/dev/null
	done
}

# --- teams on: 3 teams, 8 chrs ------------------------------------------------
H=$OUT/host.log; C=$OUT/client.log
game host 200 --host "$PORT" --net-test-host 1 --net-test-end-frame 720 --rng-seed 7 \
	--net-test-scenario 3 --net-test-teams 3 --net-test-sims 6 &
host=$!
waitfor "$H" "net: hosting on UDP port" 90 || { fail "host did not start"; kill -TERM "$host"; wait "$host" 2>/dev/null; exit 2; }
game client 190 --connect "127.0.0.1:$PORT" --net-test-join &
client=$!
waitfor "$C" "net: match 1: GO" 150 || fail "client never got GO"
waitfor "$H" "net: match 1 ended; scores and awards sent" 120 || fail "host never ended the match"
sleep 2
killruns
wait "$host" 2>/dev/null
wait "$client" 2>/dev/null

python3 - "$H" <<'PY'
import re, sys
log = open(sys.argv[1]).read().splitlines()
# The last listing: pacReset runs at least twice (init + initprops).
order = []
pairs = []
for line in log:
    m = re.search(r"popacap: order ((?:\d+:\d+ ?)+)\s*$", line)
    if m:
        pairs = [tuple(int(y) for y in p.split(":")) for p in m.group(1).split()]
order = [c for c, t in pairs]

failures = []
if sorted(order) != list(range(8)):
    failures.append(f"victim order is not a permutation of 8 chrs: {order}")

# Teams ride along in the log line (chr:team), so the assertion needs no
# assumption about the harness's chr ordering.
teamof = {c: t for c, t in pairs}
remaining = {t: list(teamof.values()).count(t) for t in set(teamof.values())}
for a, b in zip(order, order[1:]):
    remaining[teamof[a]] -= 1
    live = [t for t, n in remaining.items() if n > 0]
    if teamof[b] == teamof[a] and len(live) > 1:
        failures.append(f"consecutive victims share team {teamof[a]} while {live} still had players")
        break

if failures:
    print("FAIL " + "; ".join(failures))
    sys.exit(1)
print(f"ok   teams order cycles teams: {order}")
PY
[ $? -eq 0 ] || status=1

# --- teams off: plain permutation, unchanged ----------------------------------
H2=$OUT/ffahost.log; C2=$OUT/ffaclient.log
game ffahost 160 --host "$((PORT + 1))" --net-test-host 1 --net-test-end-frame 720 --rng-seed 7 \
	--net-test-scenario 3 --net-test-sims 6 &
host=$!
waitfor "$H2" "net: hosting on UDP port" 90 || { fail "ffa host did not start"; kill -TERM "$host"; wait "$host" 2>/dev/null; exit 2; }
game ffaclient 150 --connect "127.0.0.1:$((PORT + 1))" --net-test-join &
client=$!
waitfor "$C2" "net: match 1: GO" 150 || fail "ffa client never got GO"
waitfor "$H2" "net: match 1 ended; scores and awards sent" 120 || fail "ffa host never ended the match"
sleep 2
killruns
wait "$host" 2>/dev/null
wait "$client" 2>/dev/null

python3 - "$H2" <<'PY'
import re, sys
log = open(sys.argv[1]).read().splitlines()
order = []
pairs = []
for line in log:
    m = re.search(r"popacap: order ((?:\d+:\d+ ?)+)\s*$", line)
    if m:
        pairs = [tuple(int(y) for y in p.split(":")) for p in m.group(1).split()]
order = [c for c, t in pairs]
if sorted(order) != list(range(8)):
    print(f"FAIL ffa victim order is not a permutation of 8 chrs: {order}")
    sys.exit(1)
print(f"ok   ffa order stays a plain permutation: {order}")
PY
[ $? -eq 0 ] || status=1

exit $status
