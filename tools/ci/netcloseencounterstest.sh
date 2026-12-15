#!/bin/bash
# netcloseencounterstest.sh - Close Encounters on a real host-plus-client pair: does every
# published-infected chr wear BODY_SKEDAR on BOTH machines?
#
# The reported bug was a subset of simulants staying human-bodied while the
# host's AI read them as infected (they punched each other with no damage).
# A single machine cannot show both halves of that, so this runs a listen host
# and one client on loopback with sims, both with --close-encounters-trace, and reads
# the mode's own log lines rather than guessing from the screen:
#
#   - host:   the roll line for each chr (role and worn body after the round's
#             rebuild loop), for the last round reached by each run
#   - client: the last rebuild line for each chr the host published as infected
#   - both:   no rebuild reports allocfail; the round actually rolled infected
#
# Env: OUT (build/netcloseencounters-out), PORT (27280), BIN (pd.x86_64), MODDIR,
#      SEEDS ("7 11"), BODIES ("0 20" - stock fade and a kept-body pool),
#      STAGE (0x32 Skedar), SIMS (4), TIMELIMIT (1 minute).
# Exit status: 0 all good, 1 a check failed, 2 a run failed to start.
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
BUILD=${BUILD:-$ROOT/build}
OUT=${OUT:-$BUILD/netcloseencounters-out}; PORT=${PORT:-27280}
MODDIR=${MODDIR:-mod_allinone}
STAGE=${STAGE:-0x32}; SIMS=${SIMS:-4}; TIMELIMIT=${TIMELIMIT:-1}
SEEDS=${SEEDS:-7 11}; BODIES=${BODIES:-0 20}
BIN=${1:-pd.x86_64}
case $BIN in /*) ;; */*) BIN=$(realpath "$BIN") ;; *) BIN=$BUILD/$BIN ;; esac
[ -x "$BIN" ] || { echo "no $BIN"; exit 2; }
mkdir -p "$OUT"; OUT=$(cd "$OUT" && pwd)
export SDL_VIDEODRIVER=${SDL_VIDEODRIVER:-offscreen} SDL_GAMECONTROLLER_IGNORE_DEVICES=0x054c/0x0ce6,0x045e/0x028e \
	SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT=0x0000/0x0000 SDL_JOYSTICK_HIDAPI=0

status=0
fail() { echo "FAIL $*"; status=1; }
pass() { echo "ok   $*"; }

game() {
	local label=$1 t=$2 bodies=$3; shift 3
	local save=$OUT/save-$label
	rm -rf "$save"; mkdir -p "$save"
	printf '[Mod]\nStartArmed=1\nBodies=%s\n' "$bodies" > "$save/pd.ini"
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

runcase() {
	local seed=$1 bodies=$2 name="s${seed}b${bodies}" port=$((PORT + ${#done_cases}))
	local frames=$((TIMELIMIT * 3600 + 900)) hostframes=$((TIMELIMIT * 3600 + 1400))
	rm -f "$OUT/$name-"*
	echo "== $name: scenario 9, $SIMS sims, seeds $seed, Mod.Bodies $bodies"

	game "$name-host" $((TIMELIMIT * 60 + 90)) "$bodies" --moddir "$MODDIR" --host "$port" \
		--net-test-host 1 --net-test-stage "$STAGE" --net-test-sims "$SIMS" \
		--net-test-scenario 9 --net-test-teams 0 --net-test-timelimit "$TIMELIMIT" \
		--rng-seed "$seed" --close-encounters-trace --exit-frame "$hostframes" &
	local host=$!
	waitfor "$OUT/$name-host.log" "net: hosting on UDP port" 60 || { echo "FAIL: host did not start"; kill -TERM $host; status=2; return; }

	game "$name-client" $((TIMELIMIT * 60 + 80)) "$bodies" --moddir "$MODDIR" --connect "127.0.0.1:$port" \
		--net-test-join --rng-seed "$seed" --close-encounters-trace --exit-frame "$frames" &
	local client=$!
	waitfor "$OUT/$name-client.log" "net: accepted by" 60 || { echo "FAIL: client did not connect"; kill -TERM $client; status=2; return; }
	waitfor "$OUT/$name-client.log" "net: match 1: GO" 120 || echo "     client did not reach GO in time"

	wait "$client"; local cx=$?
	for n in $(seq 15); do kill -0 "$host" 2>/dev/null || break; sleep 1; done
	kill -0 "$host" 2>/dev/null && kill -TERM "$host"
	wait "$host"; local hx=$?
	echo "$name-client exit $cx; $name-host exit $hx"
	[ "$cx" = 124 ] || [ "$cx" = 143 ] || [ "$cx" = 0 ] || fail "$name: client exit $cx"
	[ "$hx" = 143 ] || [ "$hx" = 0 ] || fail "$name: host exit $hx"
	for c in host client; do
		grep -qE "FATAL|Segmentation|Aborted" "$OUT/$name-$c.log" && fail "$name: $c crashed"
	done

	python3 - "$name" "$OUT/$name-host.log" "$OUT/$name-client.log" <<'PY' || status=1
import re, sys
name, hostlog, clientlog = sys.argv[1:4]
def read(p):
    try:
        return open(p, errors="replace").read().splitlines()
    except OSError:
        return []
def bad(m): print("FAIL %s: %s" % (name, m)); return 1
def ok(m): print("ok   %s: %s" % (name, m)); return 0
st = 0
roll = re.compile(r"closeencounters: roll round (\d+) idx (\d+) chrnum (\d+) role (\d+) body (\w+) bot (-?\d+)")
rebuild = re.compile(r"closeencounters: rebuild idx (\d+) chrnum (\d+) role (\d+) want (\w+) worn (\w+) (\w+)")
H, C = read(hostlog), read(clientlog)
if not any("closeencounters: round" in l for l in H):
    st |= bad("host has no round log line (wrong build?)")
rolls = [m for m in (roll.search(l) for l in H) if m]
if rolls:
    last = max(int(m.group(1)) for m in rolls)
    byidx = {int(m.group(2)): m for m in rolls if int(m.group(1)) == last}
    # Seats rebuild on the next tick through their bodystale mark, so at the
    # instant of the roll trace they can still be in the body they died in.
    # Only simulants are rebuilt inside closeEncountersStartRound()'s botSpawn loop.
    sims = {i: m for i, m in byidx.items() if m.group(6) != "-1"}
    infected = {i: m for i, m in sims.items() if m.group(4) == "1"}
    wrong = [(i, m.group(5)) for i, m in infected.items() if m.group(5) != "skedar"]
    survivor = [i for i, m in sims.items() if m.group(4) == "0" and m.group(5) == "skedar"]
    if not infected:
        st |= bad("no infected simulant in host's last roll")
    if wrong:
        st |= bad("host roll has infected sim in a human body: %s" % wrong)
    if survivor:
        st |= bad("host roll has survivor sims in Skedar bodies: %s" % survivor)
    ok("host round %d: %d infected sims, all Skedar; %d survivor sims, all human" % (last, len(infected), len(sims) - len(infected)))
else:
    st |= bad("host has no trace roll lines")
rb = [m for m in (rebuild.search(l) for l in C) if m]
if not rb:
    st |= bad("client has no rebuild trace lines")
else:
    # last line per chr is the body it is wearing now; a no-change state is
    # silence, so a chr with any line at all was last seen changing (or
    # failing to change), which is exactly what this checks
    final = {}
    for m in rb:
        final[int(m.group(1))] = m
    infected = {i: m for i, m in final.items() if m.group(3) == "1"}
    wrong = [(i, m.group(5), m.group(6)) for i, m in infected.items() if m.group(5) != "skedar"]
    if not infected:
        st |= bad("client never rebuilt a chr published as infected")
    if wrong:
        st |= bad("client has infected chr in a human body: %s" % wrong)
    done = sum(1 for m in rb if m.group(6) == "done")
    ok("client rebuilt %d chrs into Skedar (%d rebuild lines)" % (done, len(rb)))
veto = [l for l in H if "closeencounters: fetch refused" in l]
if not veto:
    st |= bad("host never refused a simulant fetch (bots still hunting drops?)")
else:
    # throttled at one line per 600 vetoes with anything to want, so the
    # count is a floor; the point is the veto speaking on the machine that
    # runs the bot AI, not how many times it spoke
    ok("host refused simulant fetches (%d trace lines, throttled)" % len(veto))
for side, lines in (("host", H), ("client", C)):
    allocfail = [l for l in lines if "closeencounters: rebuild" in l and l.endswith(" allocfail")]
    if allocfail:
        st |= bad("%s lost %d models to a failed allocation" % (side, len(allocfail)))
sys.exit(st)
PY
	done_cases="$done_cases $name"
}

done_cases=""
for seed in $SEEDS; do
	for bodies in $BODIES; do
		runcase "$seed" "$bodies"
	done
done

exit $status
