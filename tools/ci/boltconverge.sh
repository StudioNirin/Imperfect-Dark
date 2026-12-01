#!/bin/bash
# boltconverge.sh - a Bowcaster bolt or Shock orb must fly AT the crosshair,
# not merely along its direction.
#
# The bug (src/game/bondgun.c bgunCreateFiredProjectile): these two are powered,
# straight shots that leave out FUNCFLAG_CALCULATETRAJECTORY, so they skipped the
# one block that makes a bolt CONVERGE onto the point the crosshair is on. A bolt
# that only travels ALONG the crosshair direction, from a muzzle sat to the side
# of the eye, kept that sideways gap at every range and passed clean through the
# body auto-aim was locked onto.
#
# What proves the fix, not the aim: --bolt-trace logs a BOLT dotmiss line for
# every straight bolt fired at a target, with the distance its flight line passes
# from that target before the fix (pre, the muzzle gap, ~18) and after it (post).
# post is owned only by the convergence - code without it cannot log a small post
# whatever the duel does - so the check is deterministic and needs no luck
# delivering a bolt into a body (boltduel.sh owns the collision window; its notes
# say body delivery here is a per-run lottery). Summing over one duel: every
# bolt with an aim point must have converged (post < 1).
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
BUILD=${BUILD:-$ROOT/build}
BIN=${BIN:-$BUILD/pd.x86_64}
OUT=${OUT:-$BUILD/boltconverge-out}
case "$OUT" in /*) ;; *) OUT=$ROOT/$OUT ;; esac
PORT=${PORT:-27862}
[ -x "$BIN" ] || { echo "no $BIN"; exit 1; }
[ -f "$BUILD/data/pd.ntsc-final.z64" ] || { echo "no $BUILD/data/pd.ntsc-final.z64"; exit 1; }
status=0
fail() { echo "FAIL $*"; status=1; }
pass() { echo "ok   $*"; }
export SDL_VIDEODRIVER=${SDL_VIDEODRIVER:-offscreen} SDL_GAMECONTROLLER_IGNORE_DEVICES=0x054c/0x0ce6,0x045e/0x028e \
	SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT=0x0000/0x0000 SDL_JOYSTICK_HIDAPI=0

INI='[Mod]\nLoadModels=0\nXblaMeshes=0\nStartArmed=0\n'
# hold fire from frame 200 to 1100: a run of bolts per seat, plenty of aim points
printf '200 1100 0x2000 0 0 0 0 0 0\n' > /tmp/boltconverge-fire.$$.script
FIRE=/tmp/boltconverge-fire.$$.script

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

rm -rf "$OUT"
mkdir -p "$OUT"
H=$OUT/host.log

game host 150 --host "$PORT" --net-test-host 1 --net-test-stage 0x32 --net-test-end-frame 1200 \
	--net-test-input "$FIRE" --net-test-aimat "1,60,1.0,160" \
	--rng-seed 7 --net-test-give 200,0x88 --net-test-give-host --bolt-trace --log &
host=$!
waitfor "$H" "net: hosting on UDP port" 90 || { echo "no host"; kill -TERM "$host" 2>/dev/null; exit 1; }
game client 140 --connect "127.0.0.1:$PORT" --net-test-join --net-test-input "$FIRE" \
	--net-test-aimat "0,60,1.0,160" --bolt-trace --log &
client=$!

waitfor "$H" "net: match 1 ended; scores and awards sent" 140 || fail "host never ended the match"
sleep 3
for p in $(pgrep -x "$(basename "$BIN" | cut -c1-15)" 2>/dev/null); do
	tr '\0' ' ' < "/proc/$p/cmdline" 2>/dev/null | grep -q -- "--savedir $OUT/save-" && kill -TERM "$p" 2>/dev/null
done
wait "$host" 2>/dev/null
wait "$client" 2>/dev/null
rm -f "$FIRE"

# count straight bolts that had an aim point, and how many failed to converge
read -r total bad worst bestpre <<<"$(awk '
	/BOLT dotmiss/ {
		for (i = 1; i <= NF; i++) {
			if ($i == "post") p = $(i + 1) + 0;
			else if ($i == "pre") pr = $(i + 1) + 0;
		}
		n++;
		if (p >= 1.0) { bad++; if (p > worst) worst = p; }
		if (pr > bestpre) bestpre = pr;
	}
	END { printf "%d %d %d %d\n", n + 0, bad + 0, worst + 0, bestpre + 0 }
' "$H")"

echo "straight bolts with an aim point: $total"
echo "worst post-convergence miss: $bad bolt(s), max ${worst:-0} units"
echo "largest pre-fix (muzzle) gap: ${bestpre:-0} units"

if [ "$total" -lt 3 ]; then
	fail "only $total straight bolts logged an aim point - the gate measured nothing"
elif [ "$bad" -ne 0 ]; then
	fail "$bad of $total bolts flew ${worst} units off the point it was aimed at - straight bolts are not converging on the crosshair again"
else
	pass "$total bolts all flew through the point the crosshair was on (the old ~${bestpre}-unit miss is gone)"
fi

exit $status
