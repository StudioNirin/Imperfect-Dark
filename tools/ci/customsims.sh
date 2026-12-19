#!/bin/bash
# customsims.sh - pin the wiring of Boomstick, Vulture, Surge, Marksman,
# Stormtrooper, Comeback, Objective and Gunslinger, then play a short seeded
# match with the first three patched in. Needs the ROM in build/data and gdb.
#
#   tools/ci/customsims.sh [bin]
#
# BIN=pd.x86_64 (a name in build/, or a path), SEED=7, FRAMES=1800,
# BUILD=<dir> can override the build directory. This gate is standalone: run
# it by hand after touching the simulant roster or the bot AI.
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
BUILD=${BUILD:-$ROOT/build}
BIN=${1:-${BIN:-pd.x86_64}}
SEED=${SEED:-7}
FRAMES=${FRAMES:-1800}
OUT=$BUILD/customsims-out
mkdir -p "$OUT"
rm -rf "$OUT/save"; mkdir -p "$OUT/save"

fail() { echo "FAIL customsims: $1"; exit 1; }
pin() {
	grep -q "$1" "$ROOT/$2" || fail "missing $1 in $2"
}

# The parts a new BOTTYPE does not get for free.
pin '#define NUM_BOTDIFFS          10' src/include/constants.h
pin '#define BOTDIFF_CASUAL' src/include/constants.h
pin '#define BOTDIFF_NOVICE' src/include/constants.h
pin '#define BOTDIFF_INTERMEDIATE' src/include/constants.h
pin '#define BOTDIFF_ELITE' src/include/constants.h
pin '#define MPSETUP_VERSION_WIDEDIFFICULTY 11' src/include/constants.h
pin '#define NET_PROTOCOL_VERSION 57' port/include/net/netproto.h
pin 'mpNeedsWideDifficulty' port/src/mpsetups.c
[ "$(grep -c 'botBehaviorDifficulty(' "$ROOT/src/game/bot.c")" -ge 10 ] \
	|| fail 'new difficulty tiers not mapped onto stock behaviour'
[ "$(grep -c 'botBehaviorDifficulty(' "$ROOT/src/game/botinv.c")" -ge 10 ] \
	|| fail 'new difficulty tiers not mapped in the weapon AI'
pin '#define BOTTYPE_BOOMSTICK' src/include/constants.h
pin '#define BOTTYPE_VULTURE' src/include/constants.h
pin '#define BOTTYPE_SURGE' src/include/constants.h
pin '#define BOTTYPE_MARKSMAN' src/include/constants.h
pin '#define BOTTYPE_STORMTROOPER' src/include/constants.h
pin '#define BOTTYPE_COMEBACK' src/include/constants.h
pin '#define BOTTYPE_OBJECTIVE' src/include/constants.h
pin '#define BOTTYPE_GUNSLINGER' src/include/constants.h
pin '#define BOTTYPE_PREDATOR' src/include/constants.h
pin '#define BOTTYPE_SPARTAN' src/include/constants.h
pin 'g_BotProfiles\[32\]' src/include/data.h
pin 'BOTTYPE_BOOMSTICK.*MPBODY' src/game/mplayer/mplayer.c
pin 'BOTTYPE_VULTURE.*MPBODY' src/game/mplayer/mplayer.c
pin 'BOTTYPE_SURGE.*MPBODY' src/game/mplayer/mplayer.c
pin 'BOTTYPE_MARKSMAN.*MPBODY' src/game/mplayer/mplayer.c
pin 'BOTTYPE_STORMTROOPER.*MPBODY' src/game/mplayer/mplayer.c
pin 'BOTTYPE_COMEBACK.*MPBODY' src/game/mplayer/mplayer.c
pin 'BOTTYPE_OBJECTIVE.*MPBODY' src/game/mplayer/mplayer.c
pin 'BOTTYPE_GUNSLINGER.*MPBODY' src/game/mplayer/mplayer.c
pin 'BOTTYPE_PREDATOR.*MPBODY' src/game/mplayer/mplayer.c
pin 'BOTTYPE_SPARTAN.*MPBODY' src/game/mplayer/mplayer.c
pin 'BOTTYPE_PREDATOR' src/game/bot.c
pin 'BOTTYPE_PREDATOR' src/game/chr.c
pin 'BOTTYPE_SPARTAN' src/game/bot.c
pin 'BOTTYPE_SPARTAN' src/game/botcmd.c
pin 'spartanshieldAppliesTo' src/game/spartanshield.c
pin 'BOTTYPE_SPARTAN' src/game/spartanshield.c
pin 'mpInitSimulantText' src/game/mplayer/mplayer.c
pin 'g_BotProfiles\[g_Menus\[g_MpPlayerNum\].mpsetup.unke24\].description' src/game/mplayer/setup.c
pin 'sim->type > BOTTYPE_SPARTAN' port/src/net/netrules.c
pin 'BOTTYPE_BOOMSTICK' src/game/botinv.c
pin 'BOTTYPE_MARKSMAN' src/game/botinv.c
pin 'BOTTYPE_GUNSLINGER' src/game/botinv.c
pin 'botinvIsPistolWeapon' src/game/botinv.c
pin 'botinvIsRangedWeapon' src/game/botcmd.c
pin 'botUpdateComebackMood' src/game/bot.c
[ "$(grep -c 'botUpdateComebackMood(chr)' "$ROOT/src/game/bot.c")" -ge 2 ] \
	|| fail 'comeback strength not recomputed every tick'
pin 'botGetEasySkillValue' src/game/bot.c
pin 'botFindNearestTeammate' src/game/bot.c
pin 'botactGetShootInterval60(struct chrdata \*chr' src/game/botact.c
[ "$(grep -c 'botPassesObjectiveCheck(botchr' "$ROOT/src/game/bot.c")" -ge 3 ] \
	|| fail 'objective target check not wired into all three selection sites'
# Port text ids sit in the 0x7f bank and wrap to negatives in s16. The menu
# crashed in textRender() when it rendered those rows, so pin the field type.
profile=$(grep -A8 'struct botprofile {' "$ROOT/src/include/types.h")
printf '%s\n' "$profile" | grep -q 'u16 name;' || fail 'botprofile.name must be u16'
printf '%s\n' "$profile" | grep -q 'u16 description;' || fail 'botprofile.description must be u16'
[ "$(grep -c 'botPassesVultureCheck(botchr' "$ROOT/src/game/bot.c")" -ge 3 ] \
	|| fail 'vulture target check not wired into all three selection sites'
[ "$(grep -c 'botGetSkillValue(chr' "$ROOT/src/game/bot.c")" -ge 6 ] \
	|| fail 'surge skill values not wired into all aim and reaction reads'

case $BIN in
	/*) ;;
	*/*) BIN=$(realpath "$BIN") ;;
	*) BIN=$BUILD/$BIN ;;
esac

log=$OUT/customsims.log
( cd "$BUILD" && SDL_VIDEODRIVER=offscreen SDL_GAMECONTROLLER_IGNORE_DEVICES=0x054c/0x0ce6,0x045e/0x028e \
	SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT=0x0000/0x0000 SDL_JOYSTICK_HIDAPI=0 \
	timeout -k 5 900 gdb -q -batch -x "$ROOT/tools/ci/customsims.gdb" --args "$BIN" \
	--savedir "$OUT/save" --skip-intro --no-sound --boot-stage 0x32 --mpsims 4 \
	--spectate --endless --rng-seed "$SEED" --fixed-step --exit-frame "$FRAMES" ) > "$log" 2>&1

grep -q 'CUSTOMSIM types 13 14 15' "$log" || fail "types not patched (see $log)"
grep -q 'CUSTOMSIM text .*ptrs=1,1,1' "$log" || fail "new simulant names do not resolve (see $log)"
grep -q 'CUSTOMSIM tiers=75,45,23,8/1 label=Casual' "$log" \
	|| fail "new difficulty tiers are not wired (see $log)"
grep -q 'CUSTOMSIM2 marksman=45' "$log" || fail "marksman delay not applied (see $log)"
grep -q 'CUSTOMSIM2 stormtrooper=15' "$log" || fail "stormtrooper delay not applied (see $log)"
grep -q 'CUSTOMSIM2 comeback0=30' "$log" || fail "comeback base delay wrong (see $log)"
grep -q 'CUSTOMSIM2 comeback1=0' "$log" || fail "comeback full-mood delay wrong (see $log)"
grep -q 'CUSTOMSIM2 gunpistol=30 falconinterval=2' "$log" || fail "gunslinger pistol tap cadence wrong (see $log)"
grep -q 'CUSTOMSIM2 gunother=40' "$log" || fail "gunslinger non-pistol penalty wrong (see $log)"
grep -q 'CUSTOMSIM2 names=1,1,1,1,1' "$log" || fail "the five new names do not resolve (see $log)"
grep -q 'CUSTOMSIM2 predator=30 cloakammo=18000 predname=1' "$log" || fail "predator stats or cloak kit wrong (see $log)"
grep -q 'CUSTOMSIM2 predcloak=1 ammo=18000' "$log" || fail "predator cloak drained or dropped (see $log)"
grep -q 'CUSTOMSIM2 spartan=30 shield=8 fullpass=1 spartanname=1 applies=1' "$log" || fail "spartan always-on shield wrong (see $log)"
grep -q 'CUSTOMSIM2 spartanbrokenpass=0' "$log" || fail "spartan broken-shield refusal wrong (see $log)"
grep -q 'CUSTOMSIM2 spartanonehit=0' "$log" || fail "spartan one-hit opt-out wrong (see $log)"
grep -q 'CUSTOMSIM2 surgespeedstart=0.60 surgedamage=1.00 surgeaimstart=60' "$log" \
	|| fail "surge easy-to-picked ramp wrong (see $log)"
grep -q 'CUSTOMSIM2 comebacklive=0.00' "$log" || fail "comeback strength not recomputed live (see $log)"
# The periodic line logs the Elite Surge's speed scale: it must have left its
# 0.60 Easy start but not reached the 1.00 picked-difficulty top yet.
ramp=$(grep -o "CUSTOMSIM f600 .*surgespeed=[0-9.]*" "$log" | grep -o 'surgespeed=[0-9.]*' | cut -d= -f2)
[ -n "$ramp" ] || fail "no periodic surge speed (see $log)"
awk -v v="$ramp" 'BEGIN { if (v > 0.60 && v <= 1.0) exit 0; exit 1 }' \
	|| fail "surge speed ramp out of range: $ramp (see $log)"
latest=$(grep -oE 'MPSETUP_VERSION_[A-Z0-9_]+ [0-9]+' "$ROOT/src/include/constants.h" | sort -t' ' -k2 -n | tail -1 | awk '{print $2}')
grep -q "version=$latest" "$log" || fail "the saved setup is not at the newest version $latest (see $log)"
# The exit-frame check happens before lvTick at that frame, so the last
# periodic line is earlier than FRAMES; ask for one comfortably inside it.
grep -q "CUSTOMSIM f$((FRAMES / 3))" "$log" || fail "no periodic simulant log (see $log)"
grep -q "exit-frame $FRAMES reached" "$log" || fail "game did not exit cleanly (see $log)"

echo "PASS customsims: custom types played to frame $FRAMES"
