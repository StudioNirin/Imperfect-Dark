#!/bin/bash
# vip.sh - the VIP mode: one protected player per team, points only for
# killing the enemy VIP, succession by respawn, shield + slot-1 gun for the
# VIP, and disarm immunity for the VIP.
#
# A loopback host boots scenario 14 with 2 teams and 4 sims. The host log
# carries the assignment and spawn lines for every seat (the host runs all
# seats' spawns), so both teams' initial VIPs are asserted there. No ptrace:
# assertions are off the logs. Kill-point credit is pinned at the source
# (the hook and its team test), the same honesty level as the other modes'
# gates; the playtest covers the feel.
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)

fail() { echo "vip: $*"; exit 1; }
pass() { echo "vip: ok - $*"; }
BUILD=${BUILD:-$ROOT/build}
BIN=${BIN:-$BUILD/pd.x86_64}
OUT=${OUT:-$BUILD/vip-out}
PORT=${PORT:-27980}
SRC=$ROOT/src
PORTSRC=$ROOT/port

[ -x "$BIN" ] || { echo "no $BIN"; exit 1; }
[ -f "$BUILD/data/pd.ntsc-final.z64" ] || { echo "no $BUILD/data/pd.ntsc-final.z64"; exit 1; }

# --- scenario plumbing -------------------------------------------------------
grep -q '#define MPSCENARIO_VIP *14' "$SRC/include/constants.h" || fail 'missing scenario id 14'
grep -q '#define NUM_MPSCENARIOS *16' "$SRC/include/constants.h" || fail 'NUM_MPSCENARIOS not widened'
grep -q 'scenarios/vip.inc' "$SRC/game/mplayer/scenarios.c" || fail 'vip.inc not included'
grep -q 'vipInitNames' "$SRC/game/mplayer/scenarios.c" || fail 'scenario name not patched'
grep -q 'MPSCENARIO_VIP,' "$SRC/game/mplayer/scenarios.c" || fail 'missing from menu order'
[ -f "$SRC/game/mplayer/scenarios/vip.inc" ] || fail 'vip.inc missing'
grep -qF 'struct scenariodata_vip' "$SRC/include/types.h" || fail 'scenario state not in the union'
pass 'scenario plumbing'

# --- succession, shield, gun and disarm immunity -----------------------------
INC=$SRC/game/mplayer/scenarios/vip.inc
grep -qF 'g_MpSetup.options |= MPOPTION_TEAMSENABLED' "$INC" || fail 'teams are not forced on'
grep -q 'vipAssignIfVacant' "$SRC/game/player.c" || fail 'player spawn does not assign the VIP'
grep -q 'vipAssignIfVacant' "$SRC/game/bot.c" || fail 'bot spawn does not assign the VIP'
grep -qF 'chrSetShield(chr, 8)' "$SRC/game/player.c" || fail 'the VIP player does not spawn with a shield bar'
grep -qF 'chrSetShield(chr, 8)' "$SRC/game/bot.c" || fail 'the VIP simulant does not spawn with a shield bar'
# The Dr Caroll body: spawn override for humans, prepare-swap for sims,
# bodystale rebuilds on both flips, and the builtin body helper.
grep -qF 'modBuiltinDrCarollBody' "$PORTSRC/src/mod.c" || fail 'no Dr Caroll body helper'
grep -q 'vipNotifyChrSpawn' "$SRC/game/player.c" || fail 'human body override not wired'
grep -q 'vipPrepareBotSpawn' "$SRC/game/bot.c" || fail 'simulant body swap not wired'
grep -q 'vipBodyStaleTake' "$SRC/game/player.c" || fail 'body rebuild mark not consumed for humans'
grep -q 'vipHandleDeath' "$SRC/game/mpstats.c" || fail 'death hook not wired'
grep -q 'vipIsVipChr' "$SRC/game/chraction.c" || fail 'disarm immunity not wired in chrDamage'
[ "$(grep -c 'MPSCENARIO_VIP && vipIsVipChr(chr)' "$SRC/game/chraction.c")" -ge 3 ] \
	|| fail 'a disarm site does not spare the VIP'
grep -qF 'MPSCENARIO_VIP' "$SRC/game/mplayer/mplayer.c" || fail 'ranking branches not wired'
pass 'succession, shield, gun and disarm immunity'

# --- netplay ------------------------------------------------------------------
NS=$PORTSRC/src/net/netscen.c
grep -q '#define VIP_WHO' "$NS" || fail 'NETSCEN overlay not defined'
grep -q 'VIP_POINTS + MAX_TEAMS \* 2 <= NETSCEN_SIZE' "$NS" || fail 'NETSCEN fit assert not extended'
[ "$(grep -c 'MPSCENARIO_VIP' "$NS")" -ge 2 ] || fail 'NETSCEN host/client cases missing'
grep -q 'VIP: u8 vipslot\[8\]' "$PORTSRC/include/net/netproto.h" || fail 'netproto.h does not document the overlay'
# The dialog title is a literal string and needs the dialog flag, not the
# item one (the CounterStrike crash).
grep -qF 'MENUDIALOGFLAG_MPLOCKABLE | MENUDIALOGFLAG_LITERAL_TEXT' "$INC" \
	|| fail 'options dialog title is not flagged literal (crashes on open)'
# A client never runs vipInit (netRulesPut writes the scenario straight), so the
# mirror and the home-body bookkeeping start zero-initialized - and 0 is a live
# chr index, not the vacant -1. The first NETSCEN block has to reset them, or it
# diffs against a phantom chr-0 outgoing VIP and the home-body save (`< 0`) never
# fires, stranding Dr Caroll on every simulant a team's succession passed through
# (late-join report, 2026-12-18).
grep -qF 'vipStageReset()' "$NS" || fail 'client VIP netsync does not reset the zero-init state on the first block'
pass 'netplay'

# --- the self-test ------------------------------------------------------------
grep -qF -- '--test-vip' "$PORTSRC/src/main.c" || fail '--test-vip flag not registered'
grep -qF 'vipSelfTest()' "$PORTSRC/src/main.c" || fail 'self-test not called at boot'

# Fresh, not merely present: everything below greps OUT - the self-test's
# test-log, and the loopback's host.log and client.log, whose VIP-grant lines
# say nothing about which run wrote them. juggernaut.sh and gungame.sh already
# clear OUT for the same reason.
rm -rf "$OUT"; mkdir -p "$OUT"
( cd "$BUILD" && SDL_VIDEODRIVER=${SDL_VIDEODRIVER:-offscreen} timeout -k 5 120 "$BIN" \
	--savedir "$OUT/test" --skip-intro --no-sound --test-vip --exit-frame 120 \
	> "$OUT/test-log" 2>&1 )
grep -q "vip test: all" "$OUT/test-log" || fail "self-test never reported"
COUNT=$(grep -oE "vip test: all [0-9]+ checks" "$OUT/test-log" | grep -oE "[0-9]+")
if [ "${COUNT:-0}" -lt 9 ]; then
	echo "vip: $COUNT checks ran, expected at least 9 (6 gun resolver + 3 succession gating)"
	exit 1
fi
pass 'self-test'

# --- loopback boot ------------------------------------------------------------
status=0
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

H=$OUT/host.log; C=$OUT/client.log
game host 200 --host "$PORT" --net-test-host 1 --net-test-end-frame 720 --rng-seed 7 \
	--net-test-scenario 14 --net-test-teams 2 --net-test-sims 4 &
host=$!
waitfor "$H" "net: hosting on UDP port" 90 || { fail "host did not start"; kill -TERM "$host"; wait "$host" 2>/dev/null; exit 2; }
game client 190 --connect "127.0.0.1:$PORT" --net-test-join &
client=$!
waitfor "$C" "net: match 1: GO" 150 || fail "client never got GO"
waitfor "$H" "net: match 1 ended; scores and awards sent" 120 || fail "host never ended the match"
sleep 2
for p in $(pgrep -x "$(basename "$BIN" | cut -c1-15)" 2>/dev/null); do
	tr '\0' ' ' < "/proc/$p/cmdline" 2>/dev/null | grep -q -- "--savedir $OUT/save-" && kill -TERM "$p" 2>/dev/null
done
wait "$host" 2>/dev/null
wait "$client" 2>/dev/null

grep -q 'vip: team 0 vip chr' "$H" || fail 'team 0 never got a VIP on the host'
grep -q 'vip: team 1 vip chr' "$H" || fail 'team 1 never got a VIP on the host'
[ "$(grep -c 'vip: spawn seat' "$H")" -ge 2 ] || fail 'fewer than two VIP spawns on the host'
grep -q 'scenario 14' "$H" || fail 'host log does not name the scenario'
# The Dr Caroll override fired for real, not just wired: the host's own seat
# and the client's own seat are the two initial VIPs, so each machine's log
# carries its seat's body override.
grep -q 'vip: seat 0 body -> 112' "$H" || fail 'host VIP seat never wore the Dr Caroll body'
grep -q 'vip: seat 1 body -> 112' "$C" || fail 'client VIP seat never wore the Dr Caroll body'
pass 'loopback: both teams field a VIP with the spawn grant'

exit $status
