#!/bin/bash
# instagib.sh - the simulant's side of Instagib and Plasma Tag.
#
# The player's bottomless magazine is ticked in bgunTickGameplay(), which the
# human's tick alone reaches. A simulant needs the bot's own unlimited-ammo
# flag, set *after* its gun and reserve are handed out (giving ammo is a no-op
# under the flag, and an empty reserve is refused a reload even with it).
# Without that flag a simulant fires six shots, drops to unarmed and stays
# there, which in a one-hit-kill mode looks like it never spawned with a gun.
#
# Source pins hold the ordering and the Start Armed guard; the headless runs
# read the --bot-weapon-trace lines to check that the flag is on, the reserve
# never drains and the inventory never drops the Moonrailer or the Bowcaster.
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)

fail() { echo "instagib: $*"; exit 1; }
pass() { echo "instagib: ok - $*"; }
BUILD=${BUILD:-$ROOT/build}
BIN=${BIN:-$BUILD/pd.x86_64}
OUT=${OUT:-$BUILD/instagib-out}
SRC=$ROOT/src
PORT=$ROOT/port

[ -x "$BIN" ] || { echo "no $BIN"; exit 1; }

# --- source pins -------------------------------------------------------------
BOT=$SRC/game/bot.c
INV=$SRC/game/botinv.c
MPL=$SRC/game/mplayer/mplayer.c
PD=$PORT/src/pdmain.c

grep -q 'extern bool g_BotWeaponTrace' "$SRC/include/game/bot.h" || fail 'no trace flag declaration'
grep -q 'bool g_BotWeaponTrace = false' "$BOT" || fail 'no trace flag definition'
grep -qF 'sysArgCheck("--bot-weapon-trace")' "$PD" || fail '--bot-weapon-trace not read at boot'
grep -q 'bot: kit scenario' "$BOT" || fail 'no kit trace line'
grep -q 'forced-unarmed' "$BOT" || fail 'no trace on the silent unarmed equip'
grep -q 'bot: switch chrnum' "$INV" || fail 'no trace on an inventory weapon switch'

# Give, then flag, in each of the two scenario blocks.
for scen in MPSCENARIO_INSTAGIB MPSCENARIO_PLASMATAG; do
	awk -v scen="$scen" '
		index($0, "scenario == " scen ") {") { inblock=1 }
		inblock && /botactGiveAmmoByType/ && !give { give=NR }
		inblock && /flags \|= BOTFLAG_UNLIMITEDAMMO/ && !flag { flag=NR }
		inblock && flag && give && give < flag { ordered=1 }
		END { exit !ordered }
	' "$BOT" || fail "$scen: ammo hand-out and unlimited flag out of order"
done
[ "$(grep -c 'aibot->flags |= BOTFLAG_UNLIMITEDAMMO' "$BOT")" -eq 3 ] \
	|| fail 'every scenario kit must set the bot flag'

# Start Armed = Random must not hand these modes a second gun the player
# never gets (mpGetSpawnWeapon's early return already does this for Close Encounters).
awk '/^s32 mpGetSpawnWeapon\(void\)/,/^\s*if \(modGetSpawnWeapon/' "$MPL" \
	| grep -q 'MPSCENARIO_PLASMATAG' || fail 'Random still arms simulants in the one-gun modes'
awk '/^s32 mpGetSpawnWeapon\(void\)/,/^\s*if \(modGetSpawnWeapon/' "$MPL" \
	| grep -q 'MPSCENARIO_INSTAGIB' || fail 'Instagib not in the Start Armed guard'
grep -qF 'g_MpSetup.scenario == MPSCENARIO_PLASMATAG' "$SRC/game/propobj.c" || fail 'players can pick up dropped guns in plasma tag'
# Scores count kills per victim; killcounts[mpchrnum] alone is suicides (0-0 boards)
for inc in plasmaTag.inc instagib.inc; do
	awk '/CalculatePlayerScore/{on=1} on{print} on&&/^}/{exit}' "$SRC/game/mplayer/scenarios/$inc" \
		| grep -q 'killcounts\[i\]' || fail "$inc score does not sum kills per victim"
	if awk '/CalculatePlayerScore/{on=1} on{print} on&&/^}/{exit}' "$SRC/game/mplayer/scenarios/$inc" \
		| grep -qF 'numpoints + mpchr->killcounts[mpchrnum]'; then
		fail "$inc score is suicides only"
	fi
done
pass 'source pins'

# --- headless ---------------------------------------------------------------
rm -rf "$OUT"; mkdir -p "$OUT"

run_mode() {
	# Separate locals: bash expands every assignment in one `local` before
	# any of them take effect, so dir would see the for loop's last scenario.
	local scen=$1
	local seed=$2
	local frames=$3
	local dir=$OUT/s$scen

	mkdir -p "$dir"
	( cd "$BUILD" && SDL_VIDEODRIVER=${SDL_VIDEODRIVER:-offscreen} timeout -k 5 300 "$BIN" \
		--savedir "$dir" --skip-intro --no-sound --boot-stage 0x32 \
		--mpsims 4 --mp-scenario "$scen" --rng-seed "$seed" --bot-weapon-trace \
		--exit-frame "$frames" ) > "$dir/log" 2>&1 \
		|| fail "scenario $scen crashed"
	grep -q "exit-frame $frames reached" "$dir/log" || fail "scenario $scen did not finish"
}

run_mode 6 11 5400
grep -q 'bot: kit scenario 6 chrnum 0 weapon 135 ammo 33 reserve 5 flags 1' "$OUT/s6/log" \
	|| fail 'the Moonrailer kit did not set the bot flag'
grep -q 'bot: equip chrnum 0 weapon 135 model .* given ammo 6' "$OUT/s6/log" \
	|| fail 'the first magazine did not come from a full, unspent reserve'
! grep -q 'bot: switch' "$OUT/s6/log" || fail 'a simulant dropped its Moonrailer'
! grep -q 'forced-unarmed' "$OUT/s6/log" || fail 'a simulant was forced unarmed'
pass 'headless Instagib: 4 sims, no disarm over 90 seconds'

run_mode 8 11 5400
grep -q 'bot: kit scenario 8 chrnum 0 weapon 136 ammo 34 reserve 100 flags 1' "$OUT/s8/log" \
	|| fail 'the Bowcaster kit did not set the bot flag'
! grep -q 'bot: switch' "$OUT/s8/log" || fail 'a simulant dropped its Bowcaster'
! grep -q 'forced-unarmed' "$OUT/s8/log" || fail 'a simulant was forced unarmed'
pass 'headless Plasma Tag: 4 sims, no disarm over 90 seconds'

echo "instagib: all checks passed"
