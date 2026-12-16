#!/bin/bash
# huntingrifle.sh - the hunting rifle: one round to a press, two damage, the
# ADS zoom, three aliases, the code-drawn flash, and the stock sniper and AR34
# still themselves
#
# This fork's eighth own gun is the scope-less GoldenEye XBLA sniper rifle's
# own mesh, built into the executable (model-packs/hunting-rifle,
# port/src/gemodels.c), with its own numbers: two damage a shot, no auto aim on
# the unscoped shot, a five-round magazine of its own pool (AMMOTYPE_HUNTINGRIFLE,
# fifteen in reserve), a 45-tick one-press window (0.75 s), the DMR-392's
# gunshot, and a slight 1.5x ADS on the secondary. Its one new rule is the
# DMR-392's: a held trigger never takes the next shot. --test-huntingrifle asks
# that gate itself, in five trigger states, with the stock sniper (same recoil
# timings, nothing gating them) and the AR34 (no such flag on its burst) as the
# controls, and reads the three aliases, the model state, the built-in meshes,
# the simulant's scorer and both widths of a saved setup.
#
# What a self-test cannot see is the wiring. These source checks pin the gate in
# the engine, the secondary-function zoom in bondmove.c, the model state and the
# three alias hosts, the tables a new weapon number has to appear in, the
# embedded meshes and the two call sites that reinstall the aliases when a mod
# swap empties the file slots.
#
# --test-huntingrifle writes no files of its own: the run is on its own savedir.
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)

# An undefined fail() fails open, which is the one thing a gate must never do.
fail() { echo "huntingrifle: $*"; exit 1; }
BUILD=${BUILD:-$ROOT/build}
BIN=${BIN:-$BUILD/pd.x86_64}
OUT=${OUT:-$BUILD/huntingrifle-out}
LOG=$OUT/huntingrifle.log

[ -x "$BIN" ] || { echo "no $BIN"; exit 1; }
[ -f "$BUILD/data/pd.ntsc-final.z64" ] || { echo "no $BUILD/data/pd.ntsc-final.z64"; exit 1; }

rm -rf "$OUT"
mkdir -p "$OUT/save"

( cd "$BUILD" && SDL_VIDEODRIVER=${SDL_VIDEODRIVER:-offscreen} timeout -k 5 120 "$BIN" \
	--savedir "$OUT/save" --skip-intro --no-sound --test-huntingrifle --exit-frame 120 \
	> "$LOG" 2>&1 )
rc=$?
[ $rc -eq 0 ] || { echo "run failed ($rc): see $LOG"; tail -20 "$LOG"; exit 2; }

grep -E "huntingrifle test" "$LOG" | sed 's/^.*huntingrifle test/huntingrifle test/'

FAILED=$(grep -c "huntingrifle test: FAIL" "$LOG")
if [ "$FAILED" -gt 0 ]; then
	echo "huntingrifle: $FAILED check(s) failed"
	exit 1
fi

grep -q "huntingrifle test: all .* checks as expected" "$LOG" || {
	echo "huntingrifle: the test never reported"
	exit 1
}

COUNT=$(grep -oE "huntingrifle test: all [0-9]+ checks" "$LOG" | sed -E 's/.*all ([0-9]+) checks/\1/')
if [ "${COUNT:-0}" -lt 42 ]; then
	echo "huntingrifle: $COUNT checks ran, expected at least 42"
	exit 1
fi

grep -E "^ERROR" "$LOG" && {
	echo "huntingrifle: an error line came out of a passing run"
	exit 1
}

# The view mesh has to resolve with model packs off, out of the table the build
# compiled in.
grep -qF 'huntingrifle test: ok   all three meshes are built in and resolve without a model pack' "$LOG" \
	|| fail "the hunting rifle's meshes did not resolve with model packs off"

# ---------------------------------------------------------------------------
# The firing rule: the flag, the gate that reads it, and the row that carries it.
# ---------------------------------------------------------------------------
grep -qE '#define FUNCFLAG_ONEPRESS +0x01000000' "$ROOT/src/include/constants.h" \
	|| fail "FUNCFLAG_ONEPRESS is missing or has taken a bit another flag already uses"
grep -qF '} else if (func->base.flags & FUNCFLAG_ONEPRESS) {' "$ROOT/src/game/bondgun.c" \
	|| fail "the one-press release branch is gone: the hand would be stuck in ATTACK after every shot"
grep -qF 'if (hand->triggerreleased) {' "$ROOT/src/game/bondgun.c" \
	|| fail "the one-press release branch no longer ends the attack on the trigger's release"
grep -qF 'if (unk27 >= 0 && hand->triggerreleased && hand->triggeron) {' "$ROOT/src/game/bondgun.c" \
	|| fail "the press branch of the ready gate is gone, so no gun can re-fire after a release"
grep -qF 'if (sum <= frames) {' "$ROOT/src/game/bondgun.c" \
	|| fail "the timed re-fire no longer gates inside the frame count: a one-press gun would fire on a timer"
grep -qF '} else if (sum + recoverytime60 <= frames) {' "$ROOT/src/game/bondgun.c" \
	|| fail "the timed re-fire was rewired for a one-press function: a held trigger would fire"
grep -qF 'func->flags & FUNCFLAG_ONEPRESS) && hand->lastshootframe60 > 0' "$ROOT/src/game/bondgun.c" \
	|| fail "the one-press gun's shot is never held out of the first minor state: a tapped trigger would fire"
grep -qF 'u24 + u25 + r60' "$ROOT/src/game/bondgun.c" \
	|| fail "the one-press rate limit is not the round's recovery window"
grep -qF '{ "onepress",      FUNCFLAG_ONEPRESS },' "$ROOT/port/src/mod.c" \
	|| fail "a mod cannot set or clear the one-press flag: it is not in the flag name table"
[ "$(grep -c 'FUNCFLAG_ONEPRESS' "$ROOT/src/game/invitems.c")" -ge 8 ] \
	|| fail "only one of the hunting rifle's two firing modes carries the one-press flag"

# Read the row itself, with its own explanation stripped.
for fn in invfunc_huntingrifle_single invfunc_huntingrifle_scope; do
	ROW=$(awk "/^struct weaponfunc_shootsingle $fn = \{/,/^\};/" "$ROOT/src/game/invitems.c")
	[ -n "$ROW" ] || fail "$fn is missing from invitems.c"
	echo "$ROW" | sed 's://.*::' | grep -qE 'FUNCFLAG_BURST' \
		&& fail "$fn carries a burst flag: one pull would fire more than one round"
	echo "$ROW" | sed 's://.*::' | grep -qF 'INVENTORYFUNCTYPE_SHOOT_AUTOMATIC' \
		&& fail "$fn is the automatic function, which repeats on its own rpm"
	echo "$ROW" | grep -qF 'SFX_8049' \
		|| fail "$fn does not carry the Dragon and Superdragon's gunshot, as the DMR-392's"
	echo "$ROW" | grep -qF 'SFX_8059' \
		&& fail "$fn still carries the AR34's shoot sound the hunting rifle is not meant to sound alike"
done

# The damage, the magazine and the cadence are the hunting rifle's own numbers.
ROW=$(awk '/^struct weaponfunc_shootsingle invfunc_huntingrifle_single = \{/,/^\};/' "$ROOT/src/game/invitems.c")
echo "$ROW" | sed 's://.*::' | grep -qE '^	2, *$' \
	|| fail "the hunting rifle's shot is no longer two damage"
echo "$ROW" | sed 's://.*::' | grep -qE '^	29, *$' \
	|| fail "the hunting rifle's recovery is no longer 29 ticks (6 + 10 + 29 = 45)"
grep -qF '5, // clip size: five rounds' "$ROOT/src/game/invitems.c" \
	|| fail "the hunting rifle's magazine is no longer five rounds"

# ---------------------------------------------------------------------------
# The ADS. The zoom lives on the secondary function, so the row and the
# condition that reads it both have to name this gun; the secondary is named
# ADS rather than the ROM's Use Scope.
# ---------------------------------------------------------------------------
grep -qF '== WEAPON_HUNTINGRIFLE' "$ROOT/src/game/bondmove.c" \
	|| fail "bondmove.c never winds the view in for the hunting rifle's secondary: the ADS is dead"
ROW=$(awk '/^struct invaimsettings invaimsettings_huntingrifle = \{/,/^\};/' "$ROOT/src/game/invitems.c")
[ -n "$ROW" ] || fail "invaimsettings_huntingrifle is missing from invitems.c"
echo "$ROW" | sed 's://.*::' | grep -qF 'INVAIMFLAG_MANUALZOOM' \
	&& fail "the hunting rifle carries the sniper's manual zoom instead of the fixed ADS"
echo "$ROW" | sed 's://.*::' | grep -qF 'INVAIMFLAG_AUTOAIM' \
	&& fail "the hunting rifle's unscoped shot carries auto aim"
echo "$ROW" | sed 's://.*::' | grep -qE '^	40, *$' \
	|| fail "the ADS is no longer a slight 1.5x (zoomfov 40)"
grep -qF 'name = langAddPortText("ADS");' "$ROOT/src/game/invitems.c" \
	|| fail "the secondary is no longer named ADS"

# ---------------------------------------------------------------------------
# The tables a new weapon number has to appear in.
# ---------------------------------------------------------------------------
grep -qF '/*0x90*/ WEAPON_HUNTINGRIFLE,' "$ROOT/src/include/constants.h" \
	|| fail "WEAPON_HUNTINGRIFLE is not the number appended past the KAR-98's"
grep -qF '[WEAPON_HUNTINGRIFLE     ] = &invitem_huntingrifle' "$ROOT/src/game/invitems.c" \
	|| fail "the weapon table has no hunting rifle row"
awk '/^struct weapon invitem_huntingrifle = \{/,/^\};/' "$ROOT/src/game/invitems.c" | grep -qF 'SFX_PICKUP_GUN, // pickup sound' \
	|| fail "the huntingrifle row's pickup sound is not SFX_PICKUP_GUN: with it unset the picker hears the keycard chirp (weaponPlayPickupSound's past-Psychosis fallback)"
awk '/case WEAPON_HUNTINGRIFLE:/,/break;/' "$ROOT/src/game/playermgr.c" | grep -qF 'MODEL_PD_HUNTINGRIFLE' \
	|| fail "a body holds the hunting rifle in no model at all"
grep -qF '[WEAPON_HUNTINGRIFLE]' "$ROOT/src/game/botinv.c" \
	|| fail "a simulant has no preference row for the hunting rifle"
grep -qF 'extern void huntingrifleInitNames(void);' "$ROOT/src/game/mplayer/mplayer.c" \
	|| fail "mpInit() never installs the hunting rifle's name"
grep -qF 'g_Weapons[WEAPON_HUNTINGRIFLE]->description = name;' "$ROOT/src/game/invitems.c" \
	|| fail "huntingrifleInitNames() installs no description of its own"

# The clip is five rounds of the hunting rifle's own pool, fifteen in reserve.
grep -qF '#define AMMOTYPE_HUNTINGRIFLE 0x28' "$ROOT/src/include/constants.h" \
	|| fail "the hunting rifle has no ammunition pool of its own"
grep -qE '#define NUM_AMMOTYPES +\(AMMOTYPE_[A-Z0-9]+ \+ 1\)' "$ROOT/src/include/constants.h" \
	|| fail "NUM_AMMOTYPES is not derived from the newest ammunition type"
grep -qF '{ 15,           0, 0  }, // AMMOTYPE_HUNTINGRIFLE' "$ROOT/src/game/bondgun.c" \
	|| fail "the hunting rifle's pool does not hold fifteen rounds"
grep -qF '{ WEAPON_HUNTINGRIFLE,      AMMOTYPE_HUNTINGRIFLE, 15,' "$ROOT/src/game/mplayer/mplayer.c" \
	|| fail "the Combat Simulator's row does not hand out the fifteen-round reserve"
# The hand-out at a pickup, which is a different thing again: propobj.c's three
# quantity tables each start at one round and name only the types they know, so a
# type added after the ROM's gives a single round per crate until it is named in
# all three. That is exactly how this gun shipped.
between=$(grep -Ec "case AMMOTYPE_HUNTINGRIFLE *: *qty = " "$ROOT/src/game/propobj.c")
if [ "$between" -lt 3 ]; then
	fail "the hunting rifle's ammunition hand-out is missing from $((3 - between)) of its 3 quantity tables"
fi
grep -qF 'ammopickupRead(AMMOTYPE_HUNTINGRIFLE, WEAPON_HUNTINGRIFLE,' "$ROOT/port/src/gemodels.c" \
	|| fail "nothing asks what a hunting-rifle pickup actually hands over, so a table row can go missing in silence"
grep -qF '#define MODEL_PD_HUNTINGRIFLE       (MODEL_PD_KAR98 + 1)' "$ROOT/src/include/constants.h" \
	|| fail "the model state is not the one after the KAR-98's"
grep -qF '_Static_assert(MODEL_PD_HUNTINGRIFLE < MODEL_REMAKE_FIRST' "$ROOT/port/src/geguns.c" \
	|| fail "nothing keeps the hunting rifle's model state below the remake's models"
grep -qF 'NUM_MPWEAPONS - MPWEAPON_RAILLASER == 10' "$ROOT/port/src/geguns.c" \
	|| fail "the assert on how many fork rows follow GoldenEye's did not follow the ninth"

# ---------------------------------------------------------------------------
# The saved setup and the wire.
# ---------------------------------------------------------------------------
between=$(grep -cF 'version >= MPSETUP_VERSION_HUNTINGRIFLE ? NUM_MPWEAPONS' "$ROOT/src/game/mplayer/mplayer.c")
if [ "$between" -lt 2 ]; then
	fail "only $between of the 2 curated-list widths weigh the hunting rifle's version, so a saved set is read shifted"
fi
grep -qF 'g_MpWeaponSetRandomFilters[MPWEAPON_HUNTINGRIFLE] = 1;' "$ROOT/src/game/mplayer/mplayer.c" \
	|| fail "a setup file that predates the hunting rifle does not read its row back selected"
grep -qF '#define MPSETUP_VERSION_HUNTINGRIFLE 15' "$ROOT/src/include/constants.h" \
	|| fail "there is no saved-setup version for the hunting rifle's bit"
grep -qE '#define MPSETUP_VERSION_LATEST MPSETUP_VERSION_[A-Z0-9]+' "$ROOT/src/include/constants.h" \
	|| fail "a saved setup is not written at the newest width"
grep -qE '#define NUM_MPWEAPONS +\(MPWEAPON_[A-Z0-9]+ \+ 1\)' "$ROOT/src/include/constants.h" \
	|| fail "NUM_MPWEAPONS is not derived from the newest Combat Simulator row"
grep -qF '#define NET_PROTOCOL_VERSION 53' "$ROOT/port/include/net/netproto.h" \
	|| fail "the net protocol was not bumped for the new curated-list bit"
grep -qE '^#define NETLP_NUMAMMO +42' "$ROOT/port/include/net/netsnap.h" \
	|| fail "the local-player block does not carry every ammo type there is"

# ---------------------------------------------------------------------------
# The three aliases and the model state.
# ---------------------------------------------------------------------------
grep -qF 'romdataRegisterAliasFile(s_PdHuntingRifleProp, FILE_GSNIPERRIFLE)' "$ROOT/port/src/gemodels.c" \
	|| fail "the viewmodel alias is not over FILE_GSNIPERRIFLE"
grep -qF 'romdataRegisterAliasFile(s_PdHuntingRifleChrProp, FILE_PCHRSNIPERRIFLE)' "$ROOT/port/src/gemodels.c" \
	|| fail "the held alias is not over the chr sniper file"
grep -qF 'romdataRegisterAliasFile(s_PdHuntingRifleLodProp, FILE_GSNIPERLOD)' "$ROOT/port/src/gemodels.c" \
	|| fail "there is no alias over the sniper's LOD"
grep -qF -- '->hi_model = (u16) huntingrifleviewfileid;' "$ROOT/port/src/gemodels.c" \
	|| fail "the first-person row no longer uses the view alias"
grep -qF -- '->lo_model = (u16) huntingriflelodfileid;' "$ROOT/port/src/gemodels.c" \
	|| fail "the distant row no longer uses the LOD alias"
grep -qF 'huntingriflestate->scale = g_ModelStates[MODEL_CHRSNIPERRIFLE].scale;' "$ROOT/port/src/gemodels.c" \
	|| fail "the body is not drawn at the sniper's own scale"
grep -qF 'gemodelsRefresh();' "$ROOT/port/src/main.c" \
	|| fail "startup never registers the built-in GoldenEye meshes"
grep -qF 'gemodelsRefresh();' "$ROOT/port/src/mod.c" \
	|| fail "after a mod swap the guns draw whatever file their old alias pointed at"
grep -qF 'sysArgCheck("--test-huntingrifle")' "$ROOT/port/src/main.c" \
	|| fail "there is no --test-huntingrifle to ask the engine's gate about"

# ---------------------------------------------------------------------------
# The meshes and the code-drawn flash.
# ---------------------------------------------------------------------------
grep -qF -- '--src ${CMAKE_SOURCE_DIR}/model-packs/hunting-rifle/xbla' "$ROOT/CMakeLists.txt" \
	|| fail "the build no longer compiles the hunting rifle's meshes into the executable"
PACK=$BUILD/model-packs/hunting-rifle/xbla
# All three spaces ship: the held and LOD meshes are the edited view mesh
# fitted into their rest spaces (models-custom/hunting-rifle/make-chr.py).
# Until 2026-12-13 only the view mesh shipped and the held alias resolved
# to the stock PD sniper - a body held the wrong gun in third person.
for name in PdHuntingRifleZ PdHuntingRifleChr PdHuntingRifleLod; do
	[ -f "$PACK/$name.obj" ] || fail "$name.obj is missing from $PACK"
	[ -f "$PACK/$name.mtl" ] || fail "$name.mtl is missing - the mesh would load untextured"
	grep -q "^mtllib $name.mtl\$" "$PACK/$name.obj" \
		|| fail "$name.obj does not name its own material file"
done
[ -f "$PACK/textures/00_0x0E677A65.png" ] || fail "the pack is missing textures/00_0x0E677A65.png"
grep -qF 'huntingrifleFlashRender(hand, &renderdata);' "$ROOT/src/game/bondgun.c" \
	|| fail "the hunting rifle's code-drawn muzzle flash is never drawn"
grep -qF 'hand->gset.weaponnum != WEAPON_HUNTINGRIFLE' "$ROOT/port/src/huntingrifleflash.c" \
	|| fail "the hunting rifle's flash is not gated to its own weapon"
grep -qF 'HUNTINGRIFLE_FLASH_MUZZLE_Z' "$ROOT/port/src/huntingrifleflash.c" \
	|| fail "the hunting rifle's flash no longer centres on the muzzle tip"

echo "huntingrifle: $COUNT runtime checks, the one-press gate, the ADS, the tables, both setup widths, the three aliases, the built-in meshes and the code-drawn flash as expected"