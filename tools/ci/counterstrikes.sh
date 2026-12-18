#!/bin/bash
# counterstrikes.sh - the CounterStrike mode: best-of rounds, one life each,
# Loadout's kit by scenario, timed rounds with a last-death double-kill rule.
#
# The round machine is Close Encounters' soft reset; the elimination and
# spectating are Attrition's gates; the weapons are Loadout's, keyed by
# scenario at the four existing sites. This gate pins that wiring and runs a
# headless match: with every simulant on team 0 the rounds are forfeit at
# the first fight tick, which still proves the start/over cycle, the kit
# hand-out, and the majority end (the majority arithmetic itself is in
# --test-counterstrike).
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)

fail() { echo "counterstrike: $*"; exit 1; }
pass() { echo "counterstrike: ok - $*"; }
BUILD=${BUILD:-$ROOT/build}
BIN=${BIN:-$BUILD/pd.x86_64}
OUT=${OUT:-$BUILD/counterstrike-out}
SRC=$ROOT/src
PORT=$ROOT/port

[ -x "$BIN" ] || { echo "no $BIN"; exit 1; }
[ -f "$BUILD/data/pd.ntsc-final.z64" ] || { echo "no $BUILD/data/pd.ntsc-final.z64"; exit 1; }

# --- scenario plumbing -------------------------------------------------------
grep -q '#define MPSCENARIO_COUNTERSTRIKE *13' "$SRC/include/constants.h" || fail 'missing scenario id 13'
grep -q '#define NUM_MPSCENARIOS *16' "$SRC/include/constants.h" || fail 'NUM_MPSCENARIOS not widened'
grep -q 'scenarios/counterstrike.inc' "$SRC/game/mplayer/scenarios.c" || fail 'counterstrike.inc not included'
grep -q 'counterStrikeInitNames' "$SRC/game/mplayer/scenarios.c" || fail 'scenario name not patched'
grep -q 'MPSCENARIO_COUNTERSTRIKE,' "$SRC/game/mplayer/scenarios.c" || fail 'missing from menu order'
[ -f "$SRC/game/mplayer/scenarios/counterstrike.inc" ] || fail 'counterstrike.inc missing'
awk '/^bool mpScenarioHasFixedLoadout/,/^}/' "$SRC/game/mplayer/scenarios.c" \
	| grep -q 'MPSCENARIO_COUNTERSTRIKE' && fail 'counterstrike locks the whole Weapons tab'
grep -qF 'struct scenariodata_counterstrike' "$SRC/include/types.h" || fail 'scenario state not in the union'
# The dialog title is a literal string: with MENUITEMFLAG_LITERAL_TEXT in
# place of MENUDIALOGFLAG_LITERAL_TEXT the menu engine calls the title
# pointer as a function and the game crashes opening Options.
grep -qF 'MENUDIALOGFLAG_MPLOCKABLE | MENUDIALOGFLAG_LITERAL_TEXT' "$SRC/game/mplayer/scenarios/counterstrike.inc" \
	|| fail 'options dialog title is not flagged literal (crashes on open)'
pass 'scenario plumbing'

# --- loadout by scenario -----------------------------------------------------
grep -qF 'g_MpSetup.scenario == MPSCENARIO_COUNTERSTRIKE' "$SRC/game/player.c" || fail 'player kit not handed out by scenario'
grep -qF 'g_MpSetup.scenario == MPSCENARIO_COUNTERSTRIKE' "$SRC/game/bot.c" || fail 'bot kit not handed out by scenario'
grep -qF 'g_MpSetup.scenario != MPSCENARIO_COUNTERSTRIKE' "$SRC/game/setup.c" || fail 'kit guns not culled from the floor'
grep -qF 'g_MpSetup.scenario == MPSCENARIO_COUNTERSTRIKE' "$SRC/game/prop.c" || fail 'floor pickups do not get the long regen'
pass 'loadout by scenario'

# --- rounds, elimination and freeze ------------------------------------------
INC=$SRC/game/mplayer/scenarios/counterstrike.inc
grep -q 'counterStrikeHandleDeath' "$SRC/game/mpstats.c" || fail 'death hook not wired'
grep -q 'counterStrikeHandleDeath' "$INC" || fail 'death hook not implemented'
[ "$(grep -c 'counterStrikeHandleDeath' "$SRC/game/mpstats.c")" -ge 2 ] || fail 'death hook missing from a branch'
grep -q 'counterStrikeRoundSpent' "$SRC/game/player.c" || fail 'player respawn gate not wired'
grep -q 'counterStrikeRoundSpent' "$SRC/game/chraction.c" || fail 'simulant respawn gate not wired'
grep -q 'counterStrikeRoundSpent' "$SRC/game/modbodies.c" || fail 'kept-body respawn gate not wired'
grep -q 'counterStrikeCountdownActive' "$SRC/game/player.c" || fail 'human freeze gate not wired'
grep -q 'counterStrikeCountdownActive' "$SRC/game/bot.c" || fail 'simulant freeze gate not wired'
grep -q 'counterStrikeCountdownActive' "$SRC/game/chraction.c" || fail 'simulant step freeze gate not wired'
grep -q 'counterStrikeRoundInProgress' "$SRC/game/chraction.c" || fail 'damage freeze gate not wired'
grep -q 'counterStrikeMatchOver()' "$SRC/game/lv.c" || fail 'match end not polled'
grep -q 'g_MpSetup.scenario != MPSCENARIO_COUNTERSTRIKE' "$SRC/game/lv.c" || fail 'engine clock or score limits not suppressed'
grep -qF 'scenario == MPSCENARIO_COUNTERSTRIKE' "$SRC/game/mplayer/mplayer.c" || fail 'team score branch not wired'
pass 'rounds, elimination and freeze'

# --- netplay -----------------------------------------------------------------
NS=$PORT/src/net/netscen.c
grep -q '#define CST_WINS' "$NS" || fail 'NETSCEN overlay not defined'
grep -q 'CST_WINNER + 1 <= NETSCEN_SIZE' "$NS" || fail 'NETSCEN fit assert not extended'
[ "$(grep -c 'MPSCENARIO_COUNTERSTRIKE' "$NS")" -ge 2 ] || fail 'NETSCEN host/client cases missing'
grep -q 'CounterStrike: u8 roundswon\[8\]' "$PORT/include/net/netproto.h" || fail 'netproto.h does not document the overlay'
pass 'netplay'

# --- the self-test ------------------------------------------------------------
grep -qF -- '--test-counterstrike' "$PORT/src/main.c" || fail '--test-counterstrike flag not registered'
grep -qF 'counterStrikeSelfTest()' "$PORT/src/main.c" || fail 'self-test not called at boot'

mkdir -p "$OUT"
( cd "$BUILD" && SDL_VIDEODRIVER=${SDL_VIDEODRIVER:-offscreen} timeout -k 5 120 "$BIN" \
	--savedir "$OUT/test" --skip-intro --no-sound --test-counterstrike --exit-frame 120 \
	> "$OUT/test-log" 2>&1 )
grep -q "counterstrike test: all" "$OUT/test-log" || fail "self-test never reported"
COUNT=$(grep -oE "counterstrike test: all [0-9]+ checks" "$OUT/test-log" | grep -oE "[0-9]+")
if [ "${COUNT:-0}" -lt 8 ]; then
	echo "counterstrike: $COUNT checks ran, expected at least 8"
	exit 1
fi
pass 'self-test'

# --- headless -----------------------------------------------------------------
rm -rf "$OUT/s13"; mkdir -p "$OUT/s13"
( cd "$BUILD" && SDL_VIDEODRIVER=${SDL_VIDEODRIVER:-offscreen} timeout -k 5 300 "$BIN" \
	--savedir "$OUT/s13" --skip-intro --no-sound --boot-stage 0x32 \
	--mpsims 4 --mp-scenario 13 --rng-seed 11 --bot-weapon-trace \
	--exit-frame 1200 ) > "$OUT/s13/log" 2>&1 \
	|| fail "scenario 13 crashed"
grep -q "exit-frame 1200 reached" "$OUT/s13/log" || fail "scenario 13 did not finish"

grep -q 'counterstrike: round 1 started' "$OUT/s13/log" || fail 'round 1 did not start'
grep -q 'counterstrike: round 1 over, winner team 0' "$OUT/s13/log" || fail 'round 1 was not decided'
grep -q 'counterstrike: round 2 started' "$OUT/s13/log" || fail 'round 2 did not start after round 1'
grep -q 'bot: equip chrnum 0 weapon' "$OUT/s13/log" || fail 'simulants did not equip their kit guns'
pass 'headless: rounds cycle with kit hand-outs'

# headless teams: two teams, the boot player among them. A round must end
# the moment a team is truly wiped - the death record, not the chr's state:
# a dead human's chr stays ACT_STAND (seen 2026-12-18), and the chr-state
# test read it as alive, so a wipe masked by dead humans dragged the round
# on until a respawn trip ended it. Seeded and fixed-step, so the winners
# are deterministic: round 1 goes to the team that truly wipes the other.
rm -rf "$OUT/s13t"; mkdir -p "$OUT/s13t"
( cd "$BUILD" && SDL_VIDEODRIVER=${SDL_VIDEODRIVER:-offscreen} timeout -k 5 300 "$BIN" \
	--savedir "$OUT/s13t" --skip-intro --no-sound --boot-stage 0x32 \
	--mpsims 4 --mp-teams 2 --mp-scenario 13 --rng-seed 11 --fixed-step \
	--exit-frame 5400 ) > "$OUT/s13t/log" 2>&1 \
	|| fail 'the team match crashed'
grep -q "exit-frame 5400 reached" "$OUT/s13t/log" || fail 'the team match did not finish'
grep -q 'counterstrike: round 1 over, winner team 1' "$OUT/s13t/log" \
	|| fail 'round 1 did not go to the team that truly wiped the other'
grep -q 'counterstrike: round 2 over, winner team 0' "$OUT/s13t/log" \
	|| fail 'round 2 did not go to the other team'
# The dead human watches instead of sitting on the death screen: the spent
# gate is the watch trigger, and the round's fresh lives end the watch.
grep -q 'net: counterstrike: player 0 is out' "$OUT/s13t/log" \
	|| fail 'the dead human did not drop into the spectator camera'
pass 'headless: teams - a true wipe ends the round, the dead watch'

echo "counterstrike: all checks passed"
