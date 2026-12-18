#!/bin/bash
# kar98.sh - the KAR-98: one round to a press, four damage, the scope, three
# aliases, the built-in Moonrailer, and the stock sniper and AR34 still
# themselves
#
# This fork's seventh own gun is the GoldenEye XBLA sniper rifle's own mesh,
# built into the executable (model-packs/kar98, port/src/gemodels.c), with its
# own numbers: four damage a shot, no auto aim on the unscoped shot, a
# one-round magazine of its own pool (AMMOTYPE_KAR98, ten in reserve), and the
# DY357 Magnum's gunshot. Its one new rule is the DMR-392's: a held trigger
# never takes the next shot - a function carries FUNCFLAG_ONEPRESS and
# bondgun.c's ready gate skips its timed re-fire for it, leaving
# release-and-press as the only way back. --test-kar98 asks that gate itself,
# in five trigger states, with the stock sniper (same recoil timings, nothing
# gating them) and the AR34 (no such flag on its burst) as the controls, and
# reads the three aliases, the model state, the built-in meshes, the
# Moonrailer's built-in aliases, the simulant's scorer and both widths of a
# saved setup.
#
# What a self-test cannot see is the wiring. These source checks pin the gate in
# the engine, the secondary-function zoom in bondmove.c, the model state and the
# three alias hosts, the tables a new weapon number has to appear in, the
# embedded meshes and the two call sites that reinstall the aliases when a mod
# swap empties the file slots. Each is a thing whose absence is silent: a gun
# that machine-guns, a secondary that selects with the view never winding in, a
# body holding nothing, a mesh quietly falling back to the stock sniper's.
#
# --test-kar98 writes no files of its own: the run is on its own savedir.
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)

# An undefined fail() fails open, which is the one thing a gate must never do.
fail() { echo "kar98: $*"; exit 1; }
BUILD=${BUILD:-$ROOT/build}
BIN=${BIN:-$BUILD/pd.x86_64}
OUT=${OUT:-$BUILD/kar98-out}
LOG=$OUT/kar98.log

[ -x "$BIN" ] || { echo "no $BIN"; exit 1; }
[ -f "$BUILD/data/pd.ntsc-final.z64" ] || { echo "no $BUILD/data/pd.ntsc-final.z64"; exit 1; }

rm -rf "$OUT"
mkdir -p "$OUT/save"

( cd "$BUILD" && SDL_VIDEODRIVER=${SDL_VIDEODRIVER:-offscreen} timeout -k 5 120 "$BIN" \
	--savedir "$OUT/save" --skip-intro --no-sound --test-kar98 --exit-frame 120 \
	> "$LOG" 2>&1 )
rc=$?
[ $rc -eq 0 ] || { echo "run failed ($rc): see $LOG"; tail -20 "$LOG"; exit 2; }

grep -E "kar98 test" "$LOG" | sed 's/^.*kar98 test/kar98 test/'

FAILED=$(grep -c "kar98 test: FAIL" "$LOG")
if [ "$FAILED" -gt 0 ]; then
	echo "kar98: $FAILED check(s) failed"
	exit 1
fi

grep -q "kar98 test: all .* checks as expected" "$LOG" || {
	echo "kar98: the test never reported"
	exit 1
}

COUNT=$(grep -oE "kar98 test: all [0-9]+ checks" "$LOG" | sed -E 's/.*all ([0-9]+) checks/\1/')
if [ "${COUNT:-0}" -lt 42 ]; then
	echo "kar98: $COUNT checks ran, expected at least 42"
	exit 1
fi

grep -E "^ERROR" "$LOG" && {
	echo "kar98: an error line came out of a passing run"
	exit 1
}

# The meshes have to resolve with model packs off, out of the table the build
# compiled in - the same claim the AM-99's gate makes for its three.
grep -qF 'kar98 test: ok   all three meshes are built in and resolve without a model pack' "$LOG" \
	|| fail "the KAR-98's meshes did not resolve with model packs off"

# ---------------------------------------------------------------------------
# The firing rule: the flag, the gate that reads it, and the row that carries it.
# A missing piece here is a gun that keeps firing while the trigger is down.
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
[ "$(grep -c 'FUNCFLAG_ONEPRESS' "$ROOT/src/game/invitems.c")" -ge 6 ] \
	|| fail "only one of the KAR-98's two firing modes carries the one-press flag"

# Read the row itself, with its own explanation stripped: a burst flag on either
# mode would mean several rounds per press however the gate is written.
for fn in invfunc_kar98_single invfunc_kar98_scope; do
	ROW=$(awk "/^struct weaponfunc_shootsingle $fn = \{/,/^\};/" "$ROOT/src/game/invitems.c")
	[ -n "$ROW" ] || fail "$fn is missing from invitems.c"
	echo "$ROW" | sed 's://.*::' | grep -qE 'FUNCFLAG_BURST' \
		&& fail "$fn carries a burst flag: one pull would fire more than one round"
	echo "$ROW" | sed 's://.*::' | grep -qF 'INVENTORYFUNCTYPE_SHOOT_AUTOMATIC' \
		&& fail "$fn is the automatic function, which repeats on its own rpm"
	echo "$ROW" | grep -qF 'SFX_8066' \
		|| fail "$fn does not carry the DY357 Magnum's gunshot"
	echo "$ROW" | grep -qF 'SFX_8059' \
		&& fail "$fn still carries the AR34's shoot sound the KAR-98 is not meant to sound alike"
done

# The damage, the magazine and the cadence are the KAR-98's own numbers.
ROW=$(awk '/^struct weaponfunc_shootsingle invfunc_kar98_single = \{/,/^\};/' "$ROOT/src/game/invitems.c")
echo "$ROW" | sed 's://.*::' | grep -qE '^	4, *$' \
	|| fail "the KAR-98's shot is no longer four damage"
echo "$ROW" | sed 's://.*::' | grep -qE '^	16, *$' \
	|| fail "the KAR-98's recovery is no longer the sniper family's sixteen ticks"
grep -qF '1, // clip size: one round' "$ROOT/src/game/invitems.c" \
	|| fail "the KAR-98's magazine is no longer one round"

# ---------------------------------------------------------------------------
# The scope. The zoom lives on the secondary function, so the row and the
# condition that reads it both have to name this gun; the stock sniper's own
# zoom is the player's manual stepped one, which this gun must not inherit.
# ---------------------------------------------------------------------------
grep -qF '== WEAPON_KAR98' "$ROOT/src/game/bondmove.c" \
	|| fail "bondmove.c never winds the view in for the KAR-98's secondary: the scope is dead"
ROW=$(awk '/^struct invaimsettings invaimsettings_kar98 = \{/,/^\};/' "$ROOT/src/game/invitems.c")
[ -n "$ROW" ] || fail "invaimsettings_kar98 is missing from invitems.c"
echo "$ROW" | sed 's://.*::' | grep -qF 'INVAIMFLAG_MANUALZOOM' \
	&& fail "the KAR-98 carries the sniper's manual zoom instead of the AR34's fixed one"
echo "$ROW" | sed 's://.*::' | grep -qF 'INVAIMFLAG_AUTOAIM' \
	&& fail "the KAR-98's unscoped shot carries auto aim"
grep -qF 'WEAPONFLAG3_SNIPERSCOPE, // flags3' "$ROOT/src/game/invitems.c" \
	|| fail "the row lost the sniper's scope-part flag: its scope parts would sit still"

# ---------------------------------------------------------------------------
# The tables a new weapon number has to appear in. Every one of these answers
# "nothing" rather than crashing: no model in a hand, no bot that wants it, no
# row in the Combat Simulator, no name in the menus.
# ---------------------------------------------------------------------------
grep -qF '/*0x8F*/ WEAPON_KAR98,' "$ROOT/src/include/constants.h" \
	|| fail "WEAPON_KAR98 is not the number appended past the AM-99's"
grep -qF '[WEAPON_KAR98            ] = &invitem_kar98' "$ROOT/src/game/invitems.c" \
	|| fail "the weapon table has no KAR-98 row"
awk '/^struct weapon invitem_kar98 = \{/,/^\};/' "$ROOT/src/game/invitems.c" | grep -qF 'SFX_PICKUP_GUN, // pickup sound' \
	|| fail "the kar98 row's pickup sound is not SFX_PICKUP_GUN: with it unset the picker hears the keycard chirp (weaponPlayPickupSound's past-Psychosis fallback)"
awk '/case WEAPON_KAR98:/,/break;/' "$ROOT/src/game/playermgr.c" | grep -qF 'MODEL_PD_KAR98' \
	|| fail "a body holds the KAR-98 in no model at all"
grep -qF '[WEAPON_KAR98]' "$ROOT/src/game/botinv.c" \
	|| fail "a simulant has no preference row for the KAR-98"
grep -qF 'extern void kar98InitNames(void);' "$ROOT/src/game/mplayer/mplayer.c" \
	|| fail "mpInit() never installs the KAR-98's name: the menus would read the sniper's"
grep -qF 'g_Weapons[WEAPON_KAR98]->description = name;' "$ROOT/src/game/invitems.c" \
	|| fail "kar98InitNames() installs no description of its own"

# The clip is one round of the KAR-98's own pool, ten in reserve, and the guns
# it borrows from keep their own figures.
grep -qF '#define AMMOTYPE_KAR98        0x27' "$ROOT/src/include/constants.h" \
	|| fail "the KAR-98 has no ammunition pool of its own"
grep -qE '#define NUM_AMMOTYPES +\(AMMOTYPE_[A-Z0-9]+ \+ 1\)' "$ROOT/src/include/constants.h" \
	|| fail "NUM_AMMOTYPES is not derived from the newest ammunition type"
grep -qF '{ 10,           0, 0  }, // AMMOTYPE_KAR98' "$ROOT/src/game/bondgun.c" \
	|| fail "the KAR-98's pool does not hold ten rounds"
grep -qF '{ WEAPON_KAR98,             AMMOTYPE_KAR98,       10,' "$ROOT/src/game/mplayer/mplayer.c" \
	|| fail "the Combat Simulator's row does not hand out the ten-round reserve"
# The hand-out at a pickup: propobj.c's three quantity tables each start at one
# round, so a type they never named gave a single round per crate.
between=$(grep -Ec "case AMMOTYPE_KAR98 *: *qty = " "$ROOT/src/game/propobj.c")
if [ "$between" -lt 3 ]; then
	fail "the KAR-98's ammunition hand-out is missing from $((3 - between)) of its 3 quantity tables"
fi
grep -qF 'ammopickupRead(AMMOTYPE_KAR98, WEAPON_KAR98,' "$ROOT/port/src/gemodels.c" \
	|| fail "nothing asks what a KAR-98 pickup actually hands over, so a table row can go missing in silence"
grep -qF '#define MODEL_PD_KAR98              (MODEL_PD_AM99 + 1)' "$ROOT/src/include/constants.h" \
	|| fail "the model state is not the one after the AM-99's"
grep -qF '_Static_assert(MODEL_PD_KAR98 < MODEL_REMAKE_FIRST' "$ROOT/port/src/geguns.c" \
	|| fail "nothing keeps the KAR-98's model state below the remake's models"
grep -qF 'NUM_MPWEAPONS - MPWEAPON_RAILLASER == 10' "$ROOT/port/src/geguns.c" \
	|| fail "the assert on how many fork rows follow GoldenEye's did not follow the ninth"

# ---------------------------------------------------------------------------
# The saved setup and the wire. The curated list gains one bit, so both readers
# and the writer must weigh the new version or a file comes back shifted, and a
# peer reads the width before it reads the rows.
# ---------------------------------------------------------------------------
between=$(grep -cF 'version >= MPSETUP_VERSION_KAR98 ? NUM_MPWEAPONS' "$ROOT/src/game/mplayer/mplayer.c")
if [ "$between" -lt 2 ]; then
	fail "only $between of the 2 curated-list widths weigh the KAR-98's version, so a saved set is read shifted"
fi
grep -qF 'g_MpWeaponSetRandomFilters[MPWEAPON_KAR98] = 1;' "$ROOT/src/game/mplayer/mplayer.c" \
	|| fail "a setup file that predates the KAR-98 does not read its row back selected"
grep -qF '#define MPSETUP_VERSION_KAR98 14' "$ROOT/src/include/constants.h" \
	|| fail "there is no saved-setup version for the KAR-98's bit"
grep -qE '#define MPSETUP_VERSION_LATEST MPSETUP_VERSION_[A-Z0-9]+' "$ROOT/src/include/constants.h" \
	|| fail "a saved setup is not written at the newest width"
grep -qE '#define NUM_MPWEAPONS +\(MPWEAPON_[A-Z0-9]+ \+ 1\)' "$ROOT/src/include/constants.h" \
	|| fail "NUM_MPWEAPONS is not derived from the newest Combat Simulator row"
grep -qF '#define NET_PROTOCOL_VERSION 57' "$ROOT/port/include/net/netproto.h" \
	|| fail "the net protocol was not bumped for the new curated-list bit"
grep -qE '^#define NETLP_NUMAMMO +42' "$ROOT/port/include/net/netsnap.h" \
	|| fail "the local-player block does not carry every ammo type there is"

# ---------------------------------------------------------------------------
# The three aliases and the model state. One alias per space: the first-person
# mesh, the mesh under a body's hand node, and the LOD. A wrong host is worse
# than no alias at all, because the stock sniper then loses that file.
# ---------------------------------------------------------------------------
grep -qF 'romdataRegisterAliasFile(s_PdKar98Prop, FILE_GSNIPERRIFLE)' "$ROOT/port/src/gemodels.c" \
	|| fail "the viewmodel alias is not over FILE_GSNIPERRIFLE, so the stock sniper's file would move"
grep -qF 'romdataRegisterAliasFile(s_PdKar98ChrProp, FILE_PCHRSNIPERRIFLE)' "$ROOT/port/src/gemodels.c" \
	|| fail "the held alias is not over the chr sniper file - the hand's rest space would be lost"
grep -qF 'romdataRegisterAliasFile(s_PdKar98LodProp, FILE_GSNIPERLOD)' "$ROOT/port/src/gemodels.c" \
	|| fail "there is no alias over the sniper's LOD, so at range the stock mesh shows through"
grep -qF -- 'state->fileid = (u16) kar98chrfileid;' "$ROOT/port/src/gemodels.c" \
	|| fail "the held model state still reads a first-person file - the gun will point the wrong way in a hand"
grep -qF -- '->hi_model = (u16) kar98viewfileid;' "$ROOT/port/src/gemodels.c" \
	|| fail "the first-person row no longer uses the view alias"
grep -qF -- '->lo_model = (u16) kar98lodfileid;' "$ROOT/port/src/gemodels.c" \
	|| fail "the distant row no longer uses the LOD alias"
grep -qF 'state->scale = g_ModelStates[MODEL_CHRSNIPERRIFLE].scale;' "$ROOT/port/src/gemodels.c" \
	|| fail "the body is not drawn at the sniper's own scale"
grep -qF 'state->modeldef = NULL;' "$ROOT/port/src/gemodels.c" \
	|| fail "a new alias slot keeps the modeldef cached against the old file"

# ---------------------------------------------------------------------------
# The Moonrailer: its own built-in aliases over the GoldenEye files, so the
# gun draws with or without the GoldenEye XBLA release installed.
# ---------------------------------------------------------------------------
grep -qF 'romdataRegisterAliasFile(s_PdMoonrakerProp, FILE_GLASER)' "$ROOT/port/src/gemodels.c" \
	|| fail "the Moonrailer's viewmodel alias is not over FILE_GLASER"
grep -qF 'romdataRegisterAliasFile(s_PdMoonrakerLodProp, FILE_GLASERLOD)' "$ROOT/port/src/gemodels.c" \
	|| fail "the Moonrailer's LOD alias is not over FILE_GLASERLOD"
grep -qF -- '->hi_model = (u16)(moonrakeralias ? moonrakeralias : FILE_GLASER);' "$ROOT/port/src/gemodels.c" \
	|| fail "the Moonrailer's first-person row no longer uses the built-in alias"
grep -qF -- '->lo_model = (u16)(moonrakerlodalias ? moonrakerlodalias : FILE_GLASERLOD);' "$ROOT/port/src/gemodels.c" \
	|| fail "the Moonrailer's distant row no longer uses the built-in LOD alias"
grep -qF 'kar98 test: ok   the Moonrailer'"'"'s first-person row wears the built-in Moonraker alias' "$LOG" \
	|| fail "the Moonrailer's built-in aliases did not resolve"

# Both places that have to (re)install them: startup, and the mod swap that
# empties every file slot with the aliases in it.
grep -qF 'gemodelsRefresh();' "$ROOT/port/src/main.c" \
	|| fail "startup never registers the built-in GoldenEye meshes"
grep -qF 'gemodelsRefresh();' "$ROOT/port/src/mod.c" \
	|| fail "after a mod swap the guns draw whatever file their old alias pointed at"
grep -qF 'sysArgCheck("--test-kar98")' "$ROOT/port/src/main.c" \
	|| fail "there is no --test-kar98 to ask the engine's gate about"
grep -qF 'modelpackInitBuiltin();' "$ROOT/port/src/main.c" \
	|| fail "the built-in meshes are never mounted at startup"

# ---------------------------------------------------------------------------
# The meshes. The build compiles the pack folders into the executable, so no
# player installs anything; the folders are build inputs and the counts are
# what the group and material boundaries were mapped against.
# ---------------------------------------------------------------------------
grep -qF -- '--src ${CMAKE_SOURCE_DIR}/model-packs/kar98/xbla' "$ROOT/CMakeLists.txt" \
	|| fail "the build no longer compiles the KAR-98's meshes into the executable"
grep -qF -- '--src ${CMAKE_SOURCE_DIR}/model-packs/moonraker/xbla' "$ROOT/CMakeLists.txt" \
	|| fail "the build no longer compiles the Moonrailer's meshes into the executable"

PACK=$BUILD/model-packs/kar98/xbla
for name in PdKar98Z PdKar98Chr PdKar98Lod; do
	[ -f "$PACK/$name.obj" ] || fail "$name.obj is missing from $PACK"
	[ -f "$PACK/$name.mtl" ] || fail "$name.mtl is missing - the mesh would load untextured"
	grep -q "^mtllib $name.mtl\$" "$PACK/$name.obj" \
		|| fail "$name.obj does not name its own material file"
done
[ -f "$PACK/textures/00_0x0E677A65.png" ] || fail "the pack is missing textures/00_0x0E677A65.png, the body's picture"
# The held mesh is the GE chr dump fitted into PD's chr rest space
# (models-custom/kar98/make-pack.py), the DB-Shotgun pattern. It shipped as
# a verbatim PD dump until 2026-12-13 - a body held the stock PD sniper in
# third person while the first-person hand held the GE one - and a runtime
# resolve check cannot tell the two apart, so the face count has to:
# GE's mesh is 3550 faces, PD's own chr dump is 1632.
[ "$(grep -c '^f ' "$PACK/PdKar98Chr.obj")" -eq 3550 ] \
	|| fail "PdKar98Chr.obj is not the fitted GE chr mesh (3550 faces) - a body holding the KAR-98 wears the wrong gun in third person"
grep -qF 'slot 2141' "$PACK/PdKar98Chr.obj" \
	&& fail "PdKar98Chr.obj is the PD PchrsniperrifleZ dump again"

PACK=$BUILD/model-packs/moonraker/xbla
for name in PdMoonrakerZ PdMoonrakerLod; do
	[ -f "$PACK/$name.obj" ] || fail "$name.obj is missing from $PACK"
	[ -f "$PACK/$name.mtl" ] || fail "$name.mtl is missing - the mesh would load untextured"
	grep -q "^mtllib $name.mtl\$" "$PACK/$name.obj" \
		|| fail "$name.obj does not name its own material file"
done
[ -f "$PACK/textures/00_0x08491065.png" ] || fail "the pack is missing textures/00_0x08491065.png, the body's picture"

echo "kar98: $COUNT runtime checks, the one-press gate, the scope, the tables, both setup widths, the three aliases, the built-in Moonrailer and the built-in meshes as expected"