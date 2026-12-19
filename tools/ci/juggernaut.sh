#!/bin/bash
# juggernaut.sh - the Juggernaut mode: one holder at a time, a random starter,
# the only way to hold it is to kill the current one (the kill scores nothing),
# and only the holder scores (1 point per kill it makes). The kit (health,
# shield, ammo, speed) goes with the role, and the NETSCEN block carries the
# slot to clients.
#
# A headless match with 4 sims proves the assignment, the kit, the survival
# points and the kill transfer off the mode's own trace lines; a loopback
# host and client prove the slot crosses in NETSCEN. No ptrace: assertions are
# off the logs, the same honesty level as the other modes' gates.
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)

fail() { echo "juggernaut: $*"; exit 1; }
pass() { echo "juggernaut: ok - $*"; }
BUILD=${BUILD:-$ROOT/build}
BIN=${BIN:-$BUILD/pd.x86_64}
OUT=${OUT:-$BUILD/juggernaut-out}
NPORT=${NPORT:-27982}
SRC=$ROOT/src
PORT=$ROOT/port

[ -x "$BIN" ] || { echo "no $BIN"; exit 1; }
[ -f "$BUILD/data/pd.ntsc-final.z64" ] || { echo "no $BUILD/data/pd.ntsc-final.z64"; exit 1; }

# --- scenario plumbing -------------------------------------------------------
grep -q '#define MPSCENARIO_JUGGERNAUT *15' "$SRC/include/constants.h" || fail 'missing scenario id 15'
grep -q '#define NUM_MPSCENARIOS *16' "$SRC/include/constants.h" || fail 'NUM_MPSCENARIOS not widened'
grep -q 'scenarios/juggernaut.inc' "$SRC/game/mplayer/scenarios.c" || fail 'juggernaut.inc not included'
grep -q 'juggernautInitNames' "$SRC/game/mplayer/scenarios.c" || fail 'scenario name not patched'
grep -q 'MPSCENARIO_JUGGERNAUT,' "$SRC/game/mplayer/scenarios.c" || fail 'missing from menu order'
# The menu's "-Teamwork-" header starts at the first team game's row, and every
# row after it is under it - a free-for-all mode appended past the team games
# lands under the header anyway (Juggernaut, 2026-12-17). It must sit before
# the first teamonly row of the order.
python3 - "$SRC/game/mplayer/scenarios.c" <<'PY'
import sys
src = open(sys.argv[1]).read()
start = src.index("static const s8 g_ScenarioListOrder[]")
end = src.index("};", start)
body = src[start:end]
jugg = body.index("MPSCENARIO_JUGGERNAUT")
team = [body.index(name) for name in ("MPSCENARIO_KINGOFTHEHILL", "MPSCENARIO_CAPTURETHECASE",
        "MPSCENARIO_ATTRITION", "MPSCENARIO_COUNTERSTRIKE", "MPSCENARIO_VIP") if name in body]
assert team and jugg < min(team), "Juggernaut is under the Teamwork header"
PY
[ -f "$SRC/game/mplayer/scenarios/juggernaut.inc" ] || fail 'juggernaut.inc missing'
grep -qF 'struct scenariodata_juggernaut' "$SRC/include/types.h" || fail 'scenario state not in the union'
pass 'scenario plumbing'

# --- the mode's mechanics -----------------------------------------------------
INC=$SRC/game/mplayer/scenarios/juggernaut.inc
grep -q 'juggernautHandleKill' "$SRC/game/mpstats.c" || fail 'kill hook not wired'
grep -q 'juggernautHandleSuicide' "$SRC/game/mpstats.c" || fail 'suicide hook not wired'
grep -q 'JUGGERNAUT_SPEED_MULT' "$SRC/game/bondwalk.c" || fail 'player speed boost not wired'
grep -q 'juggernautIsJuggChr' "$SRC/game/bot.c" || fail 'simulant speed boost not wired'
grep -qF 'JUGGERNAUT_SPEED_MULT  1.5f' "$SRC/include/constants.h" || fail 'speed boost is not 1.5x'
grep -q 'juggernautSeatIsJugg' "$SRC/include/game/mplayer/scenarios.h" || fail 'seat reader not declared'
grep -q 'juggernautHighlightProp' "$SRC/game/mplayer/scenarios/juggernaut.inc" || fail 'the purple glow is not defined'
grep -q 'juggernautHighlightProp' "$SRC/game/mplayer/scenarios.c" || fail 'the purple glow is not wired into the scenario table'
# The holder is blind on radar (2026-12-19): radarRender bails for the current
# player while they hold the slot.
grep -qF 'juggernautSeatIsJugg(g_Vars.currentplayernum)' "$SRC/game/radar.c" || fail 'the Juggernaut holder is not blind on radar'
# The role lands on someone new (2026-12-19): the chr that just died out of the
# slot is skipped by the random reassign, so a vacancy cannot land back on it.
grep -qF 'recentjugg' "$SRC/include/types.h" || fail 'the recent-holder exclusion is not in the scenario state'
grep -qF 'i != data->recentjugg' "$INC" || fail 'the random reassign does not skip the chr that just died'
# The shields are slower (2026-12-19): the Juggernaut's refill is doubled to
# 12 seconds, and the lull before any recharge is 6 seconds, stock and
# Juggernaut alike.
grep -qF 'JUGGERNAUT_SHIELDDELAY   360.0f' "$INC" || fail 'the Juggernaut shield delay is not 6 seconds'
grep -qF 'JUGGERNAUT_SHIELDREFILL  720.0f' "$INC" || fail 'the Juggernaut shield refill is not 12 seconds'
grep -qF 'SPARTANSHIELD_DELAY  360.0f' "$SRC/game/spartanshield.c" || fail 'the Spartan shield delay is not 6 seconds'
pass 'mode mechanics'

# --- netplay ------------------------------------------------------------------
NS=$PORT/src/net/netscen.c
grep -q '#define JUGG_WHO' "$NS" || fail 'NETSCEN overlay not defined'
grep -q 'JUGG_WHO + 1 <= NETSCEN_SIZE' "$NS" || fail 'NETSCEN fit assert not extended'
[ "$(grep -c 'MPSCENARIO_JUGGERNAUT' "$NS")" -ge 2 ] || fail 'NETSCEN host/client cases missing'
grep -q 'Juggernaut: s8 juggslot' "$PORT/include/net/netproto.h" || fail 'netproto.h does not document the overlay'
pass 'netplay'

# --- the self-test ------------------------------------------------------------
grep -qF -- '--test-juggernaut' "$PORT/src/main.c" || fail '--test-juggernaut flag not registered'
grep -qF 'juggernautSelfTest()' "$PORT/src/main.c" || fail 'self-test not called at boot'

rm -rf "$OUT"; mkdir -p "$OUT"
( cd "$BUILD" && SDL_VIDEODRIVER=${SDL_VIDEODRIVER:-offscreen} timeout -k 5 120 "$BIN" \
	--savedir "$OUT/test" --skip-intro --no-sound --test-juggernaut --exit-frame 120 \
	> "$OUT/test-log" 2>&1 )
grep -q "juggernaut test: 10 checks, 0 failed" "$OUT/test-log" || fail "self-test did not pass"
pass 'self-test'

# --- headless: assignment, kit, Juggernaut scoring, transfer ------------------
# --fixed-step: the sim AI's frame pacing is the clock's otherwise, and the
# kill that transfers the role lands at a different frame run to run; the
# seed plus a fixed step is what makes the match comparable (performance.md).
( cd "$BUILD" && SDL_VIDEODRIVER=${SDL_VIDEODRIVER:-offscreen} timeout -k 5 300 "$BIN" \
	--savedir "$OUT/match" --skip-intro --no-sound --boot-stage 0x32 \
	--mpsims 4 --mp-scenario 15 --rng-seed 11 --fixed-step --exit-frame 5400 \
	> "$OUT/match-log" 2>&1 ) || fail 'the headless match crashed'
grep -q "exit-frame 5400 reached" "$OUT/match-log" || fail 'the headless match did not finish'
grep -qE "jugg: chr [0-9]+ is the juggernaut" "$OUT/match-log" || fail 'no Juggernaut was assigned'
grep -qE "jugg: chr [0-9]+ kitted \(health 0, shield 8\)" "$OUT/match-log" || fail 'the Juggernaut was not kitted'
grep -qE "jugg: chr [0-9]+ kitted, first reserve [0-9]+" "$OUT/match-log" || fail 'the simulant kit did not refill ammunition'
grep -qE "jugg: chr [0-9]+ \+1 for the kill" "$OUT/match-log" || fail 'the Juggernaut scored no points for its kills'
[ "$(grep -cE 'jugg: chr [0-9]+ is the juggernaut' "$OUT/match-log")" -ge 2 ] \
	|| fail 'the role never transferred to a killer'
# Only the Juggernaut scores: the kill that takes the role scores nothing.
! grep -qE "jugg: chr [0-9]+ \+2 for the kill" "$OUT/match-log" \
	|| fail 'the kill that takes the role still scores'
pass 'headless: assignment, kit, Juggernaut scoring, transfer'

# --- loopback: the slot crosses in NETSCEN --------------------------------------
status=0
export SDL_VIDEODRIVER=${SDL_VIDEODRIVER:-offscreen} SDL_GAMECONTROLLER_IGNORE_DEVICES=0x054c/0x0ce6,0x045e/0x028e \
	SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT=0x0000/0x0000 SDL_JOYSTICK_HIDAPI=0
INI='[Mod]\nLoadModels=0\nXblaMeshes=0\nStartArmed=1\n'

jugg_game() {
	local label=$1 t=$2; shift 2
	local save=$OUT/save-$label
	rm -rf "$save"; mkdir -p "$save"
	printf '%b' "$INI" > "$save/pd.ini"
	cd "$BUILD" || exit 2
	exec timeout -k 5 "$t" stdbuf -oL -eL "$BIN" --savedir "$save" --skip-intro --no-sound "$@" > "$OUT/$label.log" 2>&1
}

jugg_waitfor() {
	local log=$1 pattern=$2 n=$3
	while [ "$n" -gt 0 ]; do
		grep -q -- "$pattern" "$log" 2>/dev/null && return 0
		sleep 1; n=$((n - 1))
	done
	return 1
}

GH=$OUT/host.log; GC=$OUT/client.log
jugg_game host 200 --host "$NPORT" --net-test-host 1 --net-test-end-frame 720 --rng-seed 7 \
	--net-test-scenario 15 --net-test-sims 4 &
host=$!
jugg_waitfor "$GH" "net: hosting on UDP port" 90 || { fail "host did not start"; kill -TERM "$host"; wait "$host" 2>/dev/null; exit 2; }
jugg_game client 190 --connect "127.0.0.1:$NPORT" --net-test-join &
client=$!
jugg_waitfor "$GC" "net: match 1: GO" 150 || fail "client never got GO"
jugg_waitfor "$GH" "net: match 1 ended; scores and awards sent" 120 || fail "host never ended the match"
sleep 2
for p in $(pgrep -x "$(basename "$BIN" | cut -c1-15)" 2>/dev/null); do
	tr '\0' ' ' < "/proc/$p/cmdline" 2>/dev/null | grep -q -- "--savedir $OUT/save-" && kill -TERM "$p" 2>/dev/null
done
wait "$host" 2>/dev/null
wait "$client" 2>/dev/null

grep -qE "jugg: chr [0-9]+ is the juggernaut" "$GH" || fail 'the host never assigned a Juggernaut'
grep -q 'netscen: juggernaut slot' "$GC" || fail 'the client never applied the Juggernaut slot'
pass 'loopback: the slot crosses in NETSCEN'

echo "juggernaut: all checks passed"
