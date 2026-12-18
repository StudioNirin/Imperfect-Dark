#!/bin/bash
# gearmourtest.sh — does Disable GE Armour keep GoldenEye's body armour off
# the floor of its arenas, and only there?
#
# The option is the MPOPTION_NOGEARMOUR bit (0x10000000) on every scenario's
# Options page, next to Spartan Shield, and it is on by default since
# 2026-12-18: a plain boot carries it. setupCreateProps is where the armour
# records are laid, so the off case unticks the bit there under gdb (the
# customsims.sh pattern) and the run's own log line is the evidence:
# "GE body armour at pad N not spawned (Disable GE Armour)".
#
# Three runs: the GoldenEye Arenas Complex with the default must suppress
# (at least one line), the same map with the bit unticked must not, and a
# Perfect Dark arena (0x32) with the default must not either - PD shields
# are MODEL_CHRSHIELD weapon-set pickups, which the option deliberately
# leaves alone. The GE runs need the ROM in build/data, converted on the
# first run; with no conversion the GE cases skip, as replaytest.sh's do.
#
#   gearmourtest.sh [BIN]    BIN is a file in build/ or a path (default pd.x86_64)
#
# Env: BUILD (build), OUT (build/gearmour-out), FRAMES (600: the stage has
# loaded long before the exit frame), GEARMOUR_SKIP_GE=1 to skip the GE
# cases on a box with no GoldenEye ROM to convert.
#
# Exit status: 0 as expected (or GE skipped), 1 a wrong answer, 2 a run failed.
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
BUILD=${BUILD:-$ROOT/build}
OUT=${OUT:-$BUILD/gearmour-out}
FRAMES=${FRAMES:-600}
BIN=${1:-pd.x86_64}

fail() { echo "FAIL gearmour: $1"; exit 1; }
pin() {
	grep -q "$1" "$ROOT/$2" || fail "missing $1 in $2"
}

# The bit, its save version, and the three places that keep old setups and
# old files from reading it as asked-for.
pin '#define MPOPTION_NOGEARMOUR             0x10000000' src/include/constants.h
pin '#define MPSETUP_VERSION_NOGEARMOUR 18' src/include/constants.h
# Loose on purpose (the majority style): the version the format stands at
# moves with every feature, and what matters here is only that LATEST names
# one - 18 and up all store bit 28 as Disable GE Armour. (grep -qE: the pin
# helper is BRE, where + is a literal.)
grep -qE '#define MPSETUP_VERSION_LATEST MPSETUP_VERSION_[A-Z0-9]+' "$ROOT/src/include/constants.h" \
	|| fail 'MPSETUP_VERSION_LATEST does not name a version'
pin 'g_MpSetup.options &= ~MPOPTION_NOGEARMOUR' src/game/mplayer/mplayer.c
pin '(g_MpSetup.options & MPOPTION_NOGEARMOUR)' port/src/mpsetups.c
# The default: a fresh setup carries the bit (mpInit, 2026-12-18).
pin 'Disable GE Armour is on by default' src/game/mplayer/mplayer.c
pin 'obj->modelnum != MODEL_CHRSHIELD' src/game/setup.c
pin 'not spawned (Disable GE Armour)' src/game/setup.c

# The row, next to Spartan Shield where that row exists and after No
# Auto-Aim where it does not (GunGame, Dodge This), on every scenario's own
# Options page. Juggernaut has none of its own (scenarios.c: it wears the
# Combat dialog), so its .inc carries no row and is skipped here.
for inc in "$ROOT"/src/game/mplayer/scenarios/*.inc; do
	[ "$(basename "$inc")" = juggernaut.inc ] && continue
	grep -q '"Disable GE Armour"' "$inc" \
		|| fail "no Disable GE Armour row in $(basename "$inc")"
	grep -A2 '"Disable GE Armour"' "$inc" | grep -q 'MPOPTION_NOGEARMOUR' \
		|| fail "Disable GE Armour row in $(basename "$inc") carries no MPOPTION_NOGEARMOUR"
done
n=$(grep -l '"Disable GE Armour"' "$ROOT"/src/game/mplayer/scenarios/*.inc | wc -l)
[ "$n" -eq 15 ] || fail "Disable GE Armour on $n scenario pages, expected 15"

case $BIN in
	/*) ;; */*) BIN=$(realpath "$BIN") ;; *) BIN=$BUILD/$BIN ;;
esac
[ -x "$BIN" ] || { echo "no binary at $BIN"; exit 2; }
command -v gdb >/dev/null || fail "gdb not found (the bit is set through it)"

export SDL_VIDEODRIVER=offscreen SDL_GAMECONTROLLER_IGNORE_DEVICES=0x054c/0x0ce6,0x045e/0x028e \
	SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT=0x0000/0x0000 SDL_JOYSTICK_HIDAPI=0

rm -rf "$OUT"; mkdir -p "$OUT"
lines() { grep -c 'GE body armour at pad' "$1" || true; }

# run LABEL GDBX -- <args...>: returns 3 when the GE map is not there (the
# binary then sits on the title until the timeout, replaytest.sh's known
# behaviour, so the skip is read out of the log before the exit code).
run() {
	local label=$1 gdbx=$2; shift 2
	local log=$OUT/$label.log save=$OUT/save-$label
	rm -rf "$save"; mkdir -p "$save"
	printf '[Mod]\nModDir=\nMapMods=GoldenEye Arenas\nXblaMeshes=0\n' > "$save/pd.ini"
	if [ -n "$gdbx" ]; then
		( cd "$BUILD" && timeout -k 5 900 gdb -q -batch -x "$gdbx" --args "$BIN" \
			--savedir "$save" --skip-intro --no-sound "$@" \
			--rng-seed 7 --fixed-step --exit-frame "$FRAMES" ) > "$log" 2>&1
	else
		( cd "$BUILD" && timeout -k 5 900 "$BIN" \
			--savedir "$save" --skip-intro --no-sound "$@" \
			--rng-seed 7 --fixed-step --exit-frame "$FRAMES" ) > "$log" 2>&1
	fi
	local rc=$?
	if grep -q "boot map .*no such map" "$log"; then
		echo "skip $label: GoldenEye not converted here (see $log)"
		return 3
	fi
	[ $rc -eq 0 ] || { echo "run $label failed (see $log)"; exit 2; }
	grep -q "exit-frame $FRAMES reached" "$log" \
		|| { echo "run $label: no exit-frame line (see $log)"; exit 2; }
	echo "ran $label: $(lines "$log") suppressed"
}

GDB="$ROOT/tools/ci/gearmour.gdb"
GEARGS="--boot-map Complex --mpsims 16 --spectate --endless"
skipge=0

# GEARMOUR_SKIP_GE=1: do not pay a conversion (or a timeout) for the GE
# cases on a box with no GoldenEye ROM; the PD control and the pins stand.
# The default is ticked, so the plain Complex boot is the on case and the
# gdb script unticks for the off one.
if [ "${GEARMOUR_SKIP_GE:-0}" = 1 ]; then
	skipge=1
	echo "skip GE cases (GEARMOUR_SKIP_GE=1)"
elif run geon "" $GEARGS; then
	[ "$(lines "$OUT/geon.log")" -ge 1 ] \
		|| fail "no armour suppressed on Complex with the default on (see $OUT/geon.log)"
else
	case $? in
	3) skipge=1 ;;
	*) exit 2 ;;
	esac
fi

if [ $skipge -eq 0 ]; then
	run geoff "$GDB" $GEARGS || exit 2
	grep -q 'GEARMOUR bit cleared at setupCreateProps' "$OUT/geoff.log" \
		|| fail "gdb never cleared the bit (see $OUT/geoff.log)"
	[ "$(lines "$OUT/geoff.log")" -eq 0 ] \
		|| fail "armour suppressed with the option off (see $OUT/geoff.log)"
fi

run pdon "" --boot-stage 0x32 --mpsims 4 --spectate --endless || exit 2
[ "$(lines "$OUT/pdon.log")" -eq 0 ] \
	|| fail "armour suppressed on a Perfect Dark map (see $OUT/pdon.log)"

if [ $skipge -eq 1 ]; then
	echo "PASS gearmour: static pins and PD control hold; GE cases skipped"
else
	echo "PASS gearmour: suppressed on Complex by the default, untouched when unticked or a PD map"
fi
