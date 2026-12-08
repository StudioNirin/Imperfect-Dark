#!/bin/bash
# gungame.sh - the Gun Game mode: its ladder, its progression hook, its win
# rule and its netstate.
#
# The ladder itself is a const table in scenarios.c (the one place the weapon
# order lives); this gate pins its shape, the mode's registration, the kill
# hook and the match-over rule, and runs a headless match with simulants to
# prove the hand-out and the advance.
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)

fail() { echo "gungame: $*"; exit 1; }
pass() { echo "gungame: ok - $*"; }
BUILD=${BUILD:-$ROOT/build}
BIN=${BIN:-$BUILD/pd.x86_64}
OUT=${OUT:-$BUILD/gungame-out}
SRC=$ROOT/src
PORT=$ROOT/port

[ -x "$BIN" ] || { echo "no $BIN"; exit 1; }
[ -f "$BUILD/data/pd.ntsc-final.z64" ] || { echo "no $BUILD/data/pd.ntsc-final.z64"; exit 1; }

# --- scenario plumbing -------------------------------------------------------
grep -q '#define MPSCENARIO_GUNGAME *10' "$SRC/include/constants.h" || fail 'missing scenario id 10'
grep -q '#define NUM_MPSCENARIOS *12' "$SRC/include/constants.h" || fail 'NUM_MPSCENARIOS not widened'
grep -q 'scenarios/gungame.inc' "$SRC/game/mplayer/scenarios.c" || fail 'gungame.inc not included'
grep -q 'gungameInitNames' "$SRC/game/mplayer/scenarios.c" || fail 'scenario name not patched'
grep -q 'MPSCENARIO_GUNGAME,' "$SRC/game/mplayer/scenarios.c" || fail 'missing from menu order'
[ -f "$SRC/game/mplayer/scenarios/gungame.inc" ] || fail 'gungame.inc missing'
grep -q 'struct scenariodata_gungame' "$SRC/include/types.h" || fail 'scenario state not added to the union'
pass 'scenario plumbing'

# --- the ladder --------------------------------------------------------------
INC=$SRC/game/mplayer/scenarios/gungame.inc
grep -q 'const u8 g_GunGameLadder\[\]' "$SRC/game/mplayer/scenarios.c" || fail 'ladder not in scenarios.c'
# The ladder must END on the unarmed punch, and every row must be a WEAPON_
python3 - "$SRC/game/mplayer/scenarios.c" <<'PY'
import re, sys
src = open(sys.argv[1]).read()
m = re.search(r"const u8 g_GunGameLadder\[\] = \{(.*?)\};", src, re.S)
assert m, "ladder not found"
body = m.group(1)
rows = re.findall(r"WEAPON_[A-Z0-9_]+", body)
assert len(rows) >= 2, "ladder has no rungs"
assert rows[-1] == "WEAPON_UNARMED", f"last rung is {rows[-1]}, not the unarmed punch"
assert rows[0] == "WEAPON_FALCON2", f"first rung is {rows[0]}, not the Falcon 2"
PY
grep -q 'static const u8 g_GunGameLadder' "$SRC/game/mplayer/scenarios.c" || fail 'ladder must be file-local'
pass 'ladder'

# --- hand-out and progression -----------------------------------------------
grep -qF 'scenario == MPSCENARIO_GUNGAME' "$SRC/game/mplayer/scenarios.c" || fail 'gun game not in the fixed-loadout predicate'
grep -q 'mpScenarioHasFixedLoadout' "$SRC/game/mplayer/setup.c" || fail 'fixed loadout not wired to the Weapons tab'
grep -q 'mpScenarioHasFixedLoadout' "$SRC/game/setup.c" || fail 'fixed loadout not wired to floor pickups'
grep -q 'MPSCENARIO_GUNGAME' "$SRC/game/lv.c" || fail 'score limits not suppressed'
grep -q 'gungameMatchOver()' "$SRC/game/lv.c" || fail 'match end not polled'
grep -q 'gungameHandleKill' "$SRC/game/mpstats.c" || fail 'death hook not wired'
grep -q 'gungameHandleKill' "$INC" || fail 'death hook not implemented'
grep -q 'the death is' "$INC" || fail 'the kill rule is not stated in the mode'
! grep -q 'killfeedDeathWeapon' "$INC" || fail 'the kill rule still checks a weapon name (excludes gadget kills)'
grep -q 'gungameHandleSuicide' "$SRC/game/mpstats.c" || fail 'suicide hook not wired'
grep -qF 'i == gungameWinner()' "$SRC/game/mplayer/mplayer.c" || fail 'the winner is not ranked first'
grep -q 'MPSCENARIO_GUNGAME' "$SRC/game/player.c" || fail 'player spawn not armed by the ladder'
grep -q 'MPSCENARIO_GUNGAME' "$SRC/game/bot.c" || fail 'bot spawn not armed by the ladder'
grep -q 'BOTFLAG_UNLIMITEDAMMO' "$SRC/game/bot.c" || fail 'bots not given unlimited ammo'
grep -qF 'g_MpSetup.scenario == MPSCENARIO_GUNGAME' "$SRC/game/propobj.c" || fail 'players can pick up dropped guns in gun game'
grep -qF 'MPSCENARIO_GUNGAME || g_MpSetup.scenario == MPSCENARIO_PLASMATEST' "$SRC/game/bot.c" || fail 'simulants can pick up dropped guns in gun game'
grep -q 'MPSCENARIO_GUNGAME' "$SRC/game/bondgun.c" || fail 'no ammo top-up tick'
grep -q 'MPSCENARIO_GUNGAME' "$SRC/game/mplayer/mplayer.c" || fail 'ranking tie-break not wired'
pass 'hand-out and progression'

# --- netplay -----------------------------------------------------------------
NS=$PORT/src/net/netscen.c
grep -q '#define GG_LEVEL' "$NS" || fail 'NETSCEN overlay not defined'
grep -q 'GG_WINNER + 1 <= NETSCEN_SIZE' "$NS" || fail 'NETSCEN fit assert not extended'
[ "$(grep -c 'MPSCENARIO_GUNGAME' "$NS")" -ge 2 ] || fail 'NETSCEN host/client cases missing'
grep -q 'Gun Game: u8 level\[92\]' "$PORT/include/net/netproto.h" || fail 'netproto.h does not document the overlay'
pass 'netplay'

# --- the self-test ------------------------------------------------------------
[ -f "$SRC/game/mplayer/scenarios/gungame.inc" ] || fail 'gungame.inc missing'
grep -q 'gungameSelfTest' "$SRC/game/mplayer/scenarios/gungame.inc" || fail 'self-test not implemented'
grep -qF -- '--test-gungame' "$PORT/src/main.c" || fail '--test-gungame flag not registered'
grep -qF 'gungameSelfTest()' "$PORT/src/main.c" || fail 'self-test not called at boot'

# --- headless -----------------------------------------------------------------
rm -rf "$OUT"; mkdir -p "$OUT"

run_mode() {
	mkdir -p "$OUT/s$1"
	( cd "$BUILD" && SDL_VIDEODRIVER=${SDL_VIDEODRIVER:-offscreen} timeout -k 5 300 "$BIN" \
		--savedir "$OUT/s$1" --skip-intro --no-sound --boot-stage 0x32 \
		--mpsims 4 --mp-scenario "$1" --rng-seed 11 --bot-weapon-trace \
		--exit-frame 1800 ) > "$OUT/s$1/log" 2>&1 \
		|| fail "scenario $1 crashed"
	grep -q "exit-frame 1800 reached" "$OUT/s$1/log" || fail "scenario $1 did not finish"
}

# the test's verdict: at least 26 checks ran
( cd "$BUILD" && SDL_VIDEODRIVER=${SDL_VIDEODRIVER:-offscreen} timeout -k 5 120 "$BIN" \
	--savedir "$OUT/test" --skip-intro --no-sound --test-gungame --exit-frame 120 \
	> "$OUT/test-log" 2>&1 )
grep -q "gungame test: all" "$OUT/test-log" || fail "self-test never reported"
COUNT=$(grep -oE "gungame test: all [0-9]+ checks" "$OUT/test-log" | grep -oE "[0-9]+")
if [ "${COUNT:-0}" -lt 26 ]; then
	echo "gungame: $COUNT checks ran, expected at least 26"
	exit 1
fi
pass 'self-test'

# headless: 4 sims, all start on the first rung (WEAPON_FALCON2 = 2)
run_mode 10
grep -q "bot: kit scenario 10 chrnum 0 weapon 2 flags 1" "$OUT/s10/log" \
	|| fail "a simulant did not start on the Falcon 2 with the unlimited-ammo flag"
# a kill advances exactly one rung: the ladder is now at 1 (weapon 5)
grep -qE "gungame: advance chr [0-9]+ 0 -> 1 \(weapon 145\)" "$OUT/s10/log" \
	|| fail "a kill did not advance the seat one rung to the Plasma Pistol"
grep -qE "gungame: bot equip chrnum [0-9]+ -> 1 weapon 145" "$OUT/s10/log" \
	|| fail "a sim did not swap to the next gun in hand mid-match"
pass 'headless: 4 sims, hand-out and advance'

echo "gungame: all checks passed"
