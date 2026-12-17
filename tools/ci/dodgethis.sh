#!/bin/bash
# dodgethis.sh - the Dodge This mode: one bullet, banked by kills, no floor
# guns or ammunition, one-hit kills, ordinary deathmatch scoring.
#
# The mode is a hybrid of the two fork precedents: Close Encounters' seeded slot 1
# with per-row greying for slots 2-6, and Gun Game's host-only kill hook.
# This gate pins the registration, the resolver, the spawn hand-out, the
# grant, the floor suppression and the NETSCEN mirror, then runs a headless
# match with simulants to prove the hand-out and the banking.
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)

fail() { echo "dodgethis: $*"; exit 1; }
pass() { echo "dodgethis: ok - $*"; }
BUILD=${BUILD:-$ROOT/build}
BIN=${BIN:-$BUILD/pd.x86_64}
OUT=${OUT:-$BUILD/dodgethis-out}
SRC=$ROOT/src
PORT=$ROOT/port

[ -x "$BIN" ] || { echo "no $BIN"; exit 1; }
[ -f "$BUILD/data/pd.ntsc-final.z64" ] || { echo "no $BUILD/data/pd.ntsc-final.z64"; exit 1; }

# --- scenario plumbing -------------------------------------------------------
grep -q '#define MPSCENARIO_DODGETHIS *11' "$SRC/include/constants.h" || fail 'missing scenario id 11'
grep -q '#define NUM_MPSCENARIOS *16' "$SRC/include/constants.h" || fail 'NUM_MPSCENARIOS not widened'
grep -q 'scenarios/dodgethis.inc' "$SRC/game/mplayer/scenarios.c" || fail 'dodgethis.inc not included'
grep -q 'dodgethisInitNames' "$SRC/game/mplayer/scenarios.c" || fail 'scenario name not patched'
grep -q 'MPSCENARIO_DODGETHIS,' "$SRC/game/mplayer/scenarios.c" || fail 'missing from menu order'
[ -f "$SRC/game/mplayer/scenarios/dodgethis.inc" ] || fail 'dodgethis.inc missing'
# Owns the loadout (snapshot/restore, tab open) but is NOT a fixed-loadout
# mode (that would lock the whole Weapons tab, slot 1 included).
awk '/static bool scenarioOwnsLoadout/,/^}/' "$SRC/game/mplayer/scenarios.c" \
	| grep -q 'MPSCENARIO_DODGETHIS' || fail 'dodge this does not own the loadout'
awk '/^bool mpScenarioHasFixedLoadout/,/^}/' "$SRC/game/mplayer/scenarios.c" \
	| grep -q 'MPSCENARIO_DODGETHIS' && fail 'dodge this locks the whole Weapons tab'
pass 'scenario plumbing'

# --- slot 1, greying and one-hit --------------------------------------------
INC=$SRC/game/mplayer/scenarios/dodgethis.inc
grep -qF 'mpLoadoutRowForWeapon(WEAPON_DMR392' "$INC" || fail 'slot 1 is not seeded to the DMR-392'
grep -qF 'MPSCENARIO_DODGETHIS && item->param3 >= 1' "$SRC/game/mplayer/setup.c" \
	|| fail 'slots 2-6 are not greyed for dodge this'
grep -qF 'MPOPTION_ONEHITKILLS' "$INC" || fail 'one-hit kills are not forced in init'
grep -q 'MPSCENARIO_DODGETHIS' "$SRC/game/mplayer/mplayer.c" || fail 'mpStartMatch/spawn guard not wired for dodge this'
pass 'slot 1, greying and one-hit'

# --- hand-out, grant and floor ----------------------------------------------
grep -q 'dodgeThisHandleKill' "$SRC/game/mpstats.c" || fail 'death hook not wired'
grep -q 'dodgeThisHandleKill' "$INC" || fail 'death hook not implemented'
grep -q 'MPSCENARIO_DODGETHIS' "$SRC/game/player.c" || fail 'player spawn not armed by the mode'
grep -q 'MPSCENARIO_DODGETHIS' "$SRC/game/bot.c" || fail 'bot spawn not armed by the mode'
grep -q 'MPSCENARIO_DODGETHIS' "$SRC/game/mpstats.c" || fail 'kill hook not gated on the scenario'
grep -q 'MPSCENARIO_DODGETHIS' "$SRC/game/setup.c" || fail 'floor placement not suppressed'
grep -q 'MPSCENARIO_DODGETHIS' "$SRC/game/propobj.c" || fail 'player pickup guard not wired'
# The disarm lockout: scorer refusal, both human readers, and the damage
# backstops (Close Encounters pattern, extended to every seat).
grep -qF 'g_MpSetup.scenario == MPSCENARIO_DODGETHIS' "$SRC/game/botinv.c" || fail 'simulants can still choose the disarm in dodge this'
[ "$(grep -c 'g_MpSetup.scenario == MPSCENARIO_DODGETHIS && weaponHost(weaponnum) == WEAPON_UNARMED' "$SRC/game/bondgun.c")" -eq 2 ] \
	|| fail 'a human fist hand can still select the disarm in dodge this'
[ "$(grep -c 'MPSCENARIO_DODGETHIS' "$SRC/game/chraction.c")" -ge 3 ] || fail 'chrDamage disarm backstops not wired for dodge this'
# Bots must not get the unlimited-ammo flag: reserve is the mode's-gold.
[ "$(grep -c 'aibot->flags |= BOTFLAG_UNLIMITEDAMMO' "$SRC/game/bot.c")" -eq 3 ] \
	|| fail 'a fourth mode sets the bot unlimited-ammo flag'
pass 'hand-out, grant and floor'

# --- netplay -----------------------------------------------------------------
NS=$PORT/src/net/netscen.c
grep -q '#define DT_BULLETS' "$NS" || fail 'NETSCEN overlay not defined'
grep -q 'DT_BULLETS + MAX_MPCHRS <= NETSCEN_SIZE' "$NS" || fail 'NETSCEN fit assert not extended'
[ "$(grep -c 'MPSCENARIO_DODGETHIS' "$NS")" -ge 2 ] || fail 'NETSCEN host/client cases missing'
grep -q 'Dodge This: u8 bullets\[92\]' "$PORT/include/net/netproto.h" || fail 'netproto.h does not document the overlay'
pass 'netplay'

# --- the self-test ------------------------------------------------------------
grep -qF -- '--test-dodgethis' "$PORT/src/main.c" || fail '--test-dodgethis flag not registered'
grep -qF 'dodgeThisSelfTest()' "$PORT/src/main.c" || fail 'self-test not called at boot'

mkdir -p "$OUT"

( cd "$BUILD" && SDL_VIDEODRIVER=${SDL_VIDEODRIVER:-offscreen} timeout -k 5 120 "$BIN" \
	--savedir "$OUT/test" --skip-intro --no-sound --test-dodgethis --exit-frame 120 \
	> "$OUT/test-log" 2>&1 )
grep -q "dodgethis test: all" "$OUT/test-log" || fail "self-test never reported"
COUNT=$(grep -oE "dodgethis test: all [0-9]+ checks" "$OUT/test-log" | grep -oE "[0-9]+")
if [ "${COUNT:-0}" -lt 7 ]; then
	echo "dodgethis: $COUNT checks ran, expected at least 7"
	exit 1
fi
pass 'self-test'

# --- headless -----------------------------------------------------------------
rm -rf "$OUT/s11"; mkdir -p "$OUT/s11"
( cd "$BUILD" && SDL_VIDEODRIVER=${SDL_VIDEODRIVER:-offscreen} timeout -k 5 300 "$BIN" \
	--savedir "$OUT/s11" --skip-intro --no-sound --boot-stage 0x32 \
	--mpsims 4 --mp-scenario 11 --rng-seed 11 --bot-weapon-trace \
	--exit-frame 3600 ) > "$OUT/s11/log" 2>&1 \
	|| fail "scenario 11 crashed"
grep -q "exit-frame 3600 reached" "$OUT/s11/log" || fail "scenario 11 did not finish"

# Every simulant starts on the DMR-392 (141) with one bullet and no flag.
grep -q 'bot: kit scenario 11 chrnum 0 weapon 141 ammo 1 reserve 1 flags 0' "$OUT/s11/log" \
	|| fail 'a simulant did not start on the DMR with exactly one bullet'
grep -q 'dodgethis: spawn seat 0 weapon 141 bullets 1' "$OUT/s11/log" \
	|| fail 'the local player did not start on the DMR with one bullet'
# A credited kill banks a bullet: totals above 1 appear once a seat kills
# while still chambered or after re-chambering.
grep -qE 'dodgethis: grant chr [0-9]+ bullets [0-9]+' "$OUT/s11/log" \
	|| fail 'no kill granted a bullet'
pass 'headless: 4 sims, one bullet each, kills bank bullets'

echo "dodgethis: all checks passed"
