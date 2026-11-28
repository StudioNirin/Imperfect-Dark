#!/bin/bash
# netinstagibtest.sh - Instagib on a real host-plus-client pair: do the sims
# keep their Moonrailer on BOTH machines?
#
# A single machine cannot show the whole report: the host owns the sims' AI,
# and the client draws their held guns from the host's chr records. This runs a
# listen host and one client on loopback with four sims, both with
# --bot-weapon-trace, and reads the mode's own log lines:
#
#   - host:  every kit hands out the rail with the bot's unlimited flag set,
#            no inventory switch ever drops it and no equip is forced unarmed
#   - client: no puppet reports its Moonrailer model missing from its hand
#   - both:  no crash, and the match actually starts
#
# Env: OUT (build/instagibnet-out), PORT (27290), BIN (pd.x86_64), MODDIR,
#      SEEDS ("7 11"), STAGE (0x32 Skedar), SIMS (4), TIMELIMIT (1 minute).
# Exit status: 0 all good, 1 a check failed, 2 a run failed to start.
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
BUILD=${BUILD:-$ROOT/build}
OUT=${OUT:-$BUILD/instagibnet-out}; PORT=${PORT:-27290}
MODDIR=${MODDIR:-mod_allinone}
STAGE=${STAGE:-0x32}; SIMS=${SIMS:-4}; TIMELIMIT=${TIMELIMIT:-1}
SEEDS=${SEEDS:-7 11}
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
	local label=$1 t=$2; shift 2
	local save=$OUT/save-$label
	rm -rf "$save"; mkdir -p "$save"
	printf '[Mod]\nStartArmed=1\n' > "$save/pd.ini"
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
	local seed=$1 name="s${seed}" port=$((PORT + ${#done_cases}))
	local frames=$((TIMELIMIT * 3600 + 900)) hostframes=$((TIMELIMIT * 3600 + 1400))
	rm -f "$OUT/$name-"*
	echo "== $name: scenario 6, $SIMS sims, seed $seed"

	game "$name-host" $((TIMELIMIT * 60 + 90)) --moddir "$MODDIR" --host "$port" \
		--net-test-host 1 --net-test-stage "$STAGE" --net-test-sims "$SIMS" \
		--net-test-scenario 6 --net-test-teams 0 --net-test-timelimit "$TIMELIMIT" \
		--rng-seed "$seed" --bot-weapon-trace --exit-frame "$hostframes" &
	local host=$!
	waitfor "$OUT/$name-host.log" "net: hosting on UDP port" 60 || { echo "FAIL: host did not start"; kill -TERM $host; status=2; return; }

	game "$name-client" $((TIMELIMIT * 60 + 80)) --moddir "$MODDIR" --connect "127.0.0.1:$port" \
		--net-test-join --rng-seed "$seed" --bot-weapon-trace --exit-frame "$frames" &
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
import sys
name, hostlog, clientlog = sys.argv[1:4]
def read(p):
    try:
        return open(p, errors="replace").read().splitlines()
    except OSError:
        return []
def bad(m): print("FAIL %s: %s" % (name, m)); return 1
def ok(m): print("ok   %s: %s" % (name, m)); return 0
st = 0
H, C = read(hostlog), read(clientlog)
kits = [l for l in H if "bot: kit scenario 6" in l]
if not kits:
    st |= bad("host has no kit trace lines (wrong build?)")
else:
    unflagged = [l for l in kits if not l.endswith("flags 1")]
    if unflagged:
        st |= bad("host handed out a Moonrailer without the bot's unlimited flag: %s" % unflagged[0])
    ok("host handed %d Moonrailers with the bot flag set" % len(kits))
equips = [l for l in H if "bot: equip" in l and "weapon 135" in l and "given" in l]
if not equips:
    st |= bad("no simulant was given its Moonrailer on the host")
else:
    ok("host gave the held model to %d simulants" % len(equips))
switches = [l for l in H if "bot: switch" in l]
if switches:
    st |= bad("a host simulant switched weapons: %s" % switches[0])
forced = [l for l in H if "forced-unarmed" in l]
if forced:
    st |= bad("a host simulant was forced unarmed: %s" % forced[0])
if not any("net: match 1: GO" in l for l in C):
    st |= bad("client never reached GO")
misses = [l for l in C if "net: puppets:" in l and "not made" in l]
if misses:
    st |= bad("a client simulant's held gun was not drawn: %s" % misses[0])
else:
    ok("client drew every host simulant's held gun")
sys.exit(st)
PY
	done_cases="$done_cases $name"
}

done_cases=""
for seed in $SEEDS; do
	runcase "$seed"
done

exit $status
