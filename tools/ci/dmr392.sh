#!/bin/bash
# dmr392.sh - the DMR-392: one round to a press, the scope, three aliases, and
# the stock sniper and AR34 still themselves
#
# This fork's fifth own gun is the AR34's action in the edited Perfect Dark XBLA
# sniper rifle's body. Its one new rule is that a held trigger never takes the
# next shot: a function carries FUNCFLAG_ONEPRESS and bondgun.c's ready gate
# skips its timed re-fire for it, leaving release-and-press as the only way
# back. --test-dmr392 asks that gate itself, in five trigger states, with the
# stock sniper (same recoil timings, nothing gating them) and the AR34 (no such
# flag on its burst) as the controls, and reads the three aliases, the model
# state, the built-in meshes, the simulant's scorer and both widths of a saved
# setup.
#
# What a self-test cannot see is the wiring. These source checks pin the gate in
# the engine, the secondary-function zoom in bondmove.c, the model state and the
# three alias hosts, the tables a new weapon number has to appear in, the
# embedded meshes and the two call sites that reinstall the aliases when a mod
# swap empties the file slots. Each is a thing whose absence is silent: a gun
# that machine-guns, a secondary that selects with the view never winding in, a
# body holding nothing, a mesh quietly falling back to the stock sniper's.
#
# --test-dmr392 writes no files of its own: the run is on its own savedir.
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)

# An undefined fail() fails open, which is the one thing a gate must never do.
fail() { echo "dmr392: $*"; exit 1; }
BUILD=${BUILD:-$ROOT/build}
BIN=${BIN:-$BUILD/pd.x86_64}
OUT=${OUT:-$BUILD/dmr392-out}
LOG=$OUT/dmr392.log

[ -x "$BIN" ] || { echo "no $BIN"; exit 1; }
[ -f "$BUILD/data/pd.ntsc-final.z64" ] || { echo "no $BUILD/data/pd.ntsc-final.z64"; exit 1; }

rm -rf "$OUT"
mkdir -p "$OUT/save"

( cd "$BUILD" && SDL_VIDEODRIVER=${SDL_VIDEODRIVER:-offscreen} timeout -k 5 120 "$BIN" \
	--savedir "$OUT/save" --skip-intro --no-sound --test-dmr392 --exit-frame 120 \
	> "$LOG" 2>&1 )
rc=$?
[ $rc -eq 0 ] || { echo "run failed ($rc): see $LOG"; tail -20 "$LOG"; exit 2; }

grep -E "dmr392 test" "$LOG" | sed 's/^.*dmr392 test/dmr392 test/'

FAILED=$(grep -c "dmr392 test: FAIL" "$LOG")
if [ "$FAILED" -gt 0 ]; then
	echo "dmr392: $FAILED check(s) failed"
	exit 1
fi

grep -q "dmr392 test: all .* checks as expected" "$LOG" || {
	echo "dmr392: the test never reported"
	exit 1
}

# "392" is part of the tag's own name, so the count is read off the word after
# "all" rather than off the first run of digits in the line.
COUNT=$(grep -oE "dmr392 test: all [0-9]+ checks" "$LOG" | sed -E 's/.*all ([0-9]+) checks/\1/')
if [ "${COUNT:-0}" -lt 42 ]; then
	echo "dmr392: $COUNT checks ran, expected at least 42"
	exit 1
fi

grep -E "^ERROR" "$LOG" && {
	echo "dmr392: an error line came out of a passing run"
	exit 1
}

# The meshes have to resolve with model packs off, out of the table the build
# compiled in - the same claim the DB-Shotgun's gate makes for its two fits.
grep -qF 'dmr392 test: ok   all three meshes are built in and resolve without a model pack' "$LOG" \
	|| fail "the edited meshes did not resolve with model packs off"

# ---------------------------------------------------------------------------
# The firing rule: the flag, the gate that reads it, and the row that carries it.
# A missing piece here is a gun that keeps firing while the trigger is down, or
# a gun that has lost the AR34's cadence for every other gun too.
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
[ "$(grep -c 'FUNCFLAG_ONEPRESS' "$ROOT/src/game/invitems.c")" -ge 2 ] \
	|| fail "only one of the DMR-392's two firing modes carries the one-press flag"

# Read the row itself, with its own explanation stripped: a burst flag on either
# mode would mean several rounds per press however the gate is written.
for fn in invfunc_dmr392_single invfunc_dmr392_scope; do
	ROW=$(awk "/^struct weaponfunc_shootsingle $fn = \{/,/^\};/" "$ROOT/src/game/invitems.c")
	[ -n "$ROW" ] || fail "$fn is missing from invitems.c"
	echo "$ROW" | sed 's://.*::' | grep -qE 'FUNCFLAG_BURST' \
		&& fail "$fn carries a burst flag: one pull would fire more than one round"
	echo "$ROW" | sed 's://.*::' | grep -qF 'INVENTORYFUNCTYPE_SHOOT_AUTOMATIC' \
		&& fail "$fn is the automatic function, which repeats on its own rpm"
	echo "$ROW" | grep -qF 'SFX_8049' \
		|| fail "$fn does not carry the Dragon and Superdragon's gunshot"
	echo "$ROW" | grep -qF 'SFX_8059' \
		&& fail "$fn still carries the AR34's shoot sound the DMR-392 is not meant to sound alike"
done

# ---------------------------------------------------------------------------
# The scope. The zoom lives on the secondary function, so the row and the
# condition that reads it both have to name this gun; the stock sniper's own
# zoom is the player's manual stepped one, which this gun must not inherit.
# ---------------------------------------------------------------------------
grep -qF '== WEAPON_DMR392' "$ROOT/src/game/bondmove.c" \
	|| fail "bondmove.c never winds the view in for the DMR-392's secondary: the scope is dead"
ROW=$(awk '/^struct invaimsettings invaimsettings_dmr392 = \{/,/^\};/' "$ROOT/src/game/invitems.c")
[ -n "$ROW" ] || fail "invaimsettings_dmr392 is missing from invitems.c"
echo "$ROW" | sed 's://.*::' | grep -qF 'INVAIMFLAG_MANUALZOOM' \
	&& fail "the DMR-392 carries the sniper's manual zoom instead of the AR34's fixed one"
grep -qF 'WEAPONFLAG3_SNIPERSCOPE, // flags3' "$ROOT/src/game/invitems.c" \
	|| fail "the row lost the sniper's scope-part flag: its scope parts would sit still"

# ---------------------------------------------------------------------------
# The tables a new weapon number has to appear in. Every one of these answers
# "nothing" rather than crashing: no model in a hand, no bot that wants it, no
# row in the Combat Simulator, no name in the menus.
# ---------------------------------------------------------------------------
grep -qF '/*0x8D*/ WEAPON_DMR392,' "$ROOT/src/include/constants.h" \
	|| fail "WEAPON_DMR392 is not the number appended past the DB-Shotgun's"
grep -qF '[WEAPON_DMR392           ] = &invitem_dmr392' "$ROOT/src/game/invitems.c" \
	|| fail "the weapon table has no DMR-392 row"
awk '/^struct weapon invitem_dmr392 = \{/,/^\};/' "$ROOT/src/game/invitems.c" | grep -qF 'SFX_PICKUP_GUN, // pickup sound' \
	|| fail "the dmr392 row's pickup sound is not SFX_PICKUP_GUN: with it unset the picker hears the keycard chirp (weaponPlayPickupSound's past-Psychosis fallback)"
awk '/case WEAPON_DMR392:/,/break;/' "$ROOT/src/game/playermgr.c" | grep -qF 'MODEL_PD_DMR392' \
	|| fail "a body holds the DMR-392 in no model at all"
grep -qF '[WEAPON_DMR392]' "$ROOT/src/game/botinv.c" \
	|| fail "a simulant has no preference row for the DMR-392"
grep -qF 'extern void dmr392InitNames(void);' "$ROOT/src/game/mplayer/mplayer.c" \
	|| fail "mpInit() never installs the DMR-392's name: the menus would read the sniper's"
grep -qF 'g_Weapons[WEAPON_DMR392]->description = name;' "$ROOT/src/game/invitems.c" \
	|| fail "dmr392InitNames() installs no description of its own"

# The clip is fifteen rounds of the DMR-392's own pool, seventy-five in reserve,
# and the two guns it borrows from keep their own figures.
grep -qF '15, // clip size: fifteen rounds' "$ROOT/src/game/invitems.c" \
	|| fail "the DMR-392's magazine is no longer fifteen rounds"
grep -qF '#define AMMOTYPE_DMR          0x25' "$ROOT/src/include/constants.h" \
	|| fail "the DMR-392 has no ammunition pool of its own"
grep -qE '#define NUM_AMMOTYPES +\(AMMOTYPE_[A-Z0-9]+ \+ 1\)' "$ROOT/src/include/constants.h" \
	|| fail "NUM_AMMOTYPES is not derived from the newest ammunition type"
grep -qF '{ 75,           0, 0  }, // AMMOTYPE_DMR' "$ROOT/src/game/bondgun.c" \
	|| fail "the DMR-392's pool does not hold seventy-five rounds"
grep -qF '{ WEAPON_DMR392,            AMMOTYPE_DMR,         75,' "$ROOT/src/game/mplayer/mplayer.c" \
	|| fail "the Combat Simulator's row does not hand out the seventy-five-round reserve"
grep -qF '8, // clip size' "$ROOT/src/game/invitems.c" \
	|| fail "the stock sniper's eight-round clip was changed"
grep -qF '{ 400,          0, -2 }, // AMMOTYPE_RIFLE' "$ROOT/src/game/bondgun.c" \
	|| fail "the shared rifle pool was resized for the DMR-392"
grep -qF '#define MODEL_PD_DMR392             (MODEL_PD_GESHOTGUN + 1)' "$ROOT/src/include/constants.h" \
	|| fail "the model state is not the one after the DB-Shotgun's"
grep -qF '_Static_assert(MODEL_PD_DMR392 < MODEL_REMAKE_FIRST' "$ROOT/port/src/geguns.c" \
	|| fail "nothing keeps the DMR-392's model state below the remake's models"
grep -qF 'NUM_MPWEAPONS - MPWEAPON_RAILLASER == 10' "$ROOT/port/src/geguns.c" \
	|| fail "the assert on how many fork rows follow GoldenEye's did not follow the ninth"

# ---------------------------------------------------------------------------
# The saved setup and the wire. The curated list gains one bit, so both readers
# and the writer must weigh the new version or a file comes back shifted, and a
# peer reads the width before it reads the rows.
# ---------------------------------------------------------------------------
between=$(grep -cF 'version >= MPSETUP_VERSION_DMR392 ? NUM_MPWEAPONS' "$ROOT/src/game/mplayer/mplayer.c")
if [ "$between" -lt 2 ]; then
	fail "only $between of the 2 curated-list widths weigh the DMR-392's version, so a saved set is read shifted"
fi
grep -qF 'g_MpWeaponSetRandomFilters[MPWEAPON_DMR392] = 1;' "$ROOT/src/game/mplayer/mplayer.c" \
	|| fail "a setup file that predates the DMR-392 does not read its row back selected"
grep -qF '#define MPSETUP_VERSION_DMR392 12' "$ROOT/src/include/constants.h" \
	|| fail "there is no saved-setup version for the DMR-392's bit"
grep -qE '#define MPSETUP_VERSION_LATEST MPSETUP_VERSION_[A-Z0-9]+' "$ROOT/src/include/constants.h" \
	|| fail "a saved setup is not written at the newest width, which is the only one holding the DMR-392's row"
grep -qE '#define NUM_MPWEAPONS +\(MPWEAPON_[A-Z0-9]+ \+ 1\)' "$ROOT/src/include/constants.h" \
	|| fail "NUM_MPWEAPONS is not derived from the newest Combat Simulator row"
grep -qF '#define NET_PROTOCOL_VERSION 52' "$ROOT/port/include/net/netproto.h" \
	|| fail "the net protocol was not bumped for the new curated-list bit"

# ---------------------------------------------------------------------------
# The three aliases and the model state. One alias per space: the first-person
# mesh, the mesh under a body's hand node, and the LOD. A wrong host is worse
# than no alias at all, because the stock sniper then loses that file.
# ---------------------------------------------------------------------------
grep -qF 'romdataRegisterAliasFile(s_PdDmr392Prop, FILE_GSNIPERRIFLE)' "$ROOT/port/src/dmr392.c" \
	|| fail "the viewmodel alias is not over FILE_GSNIPERRIFLE, so the stock sniper's file would move"
grep -qF 'romdataRegisterAliasFile(s_PdDmr392ChrProp, FILE_PCHRSNIPERRIFLE)' "$ROOT/port/src/dmr392.c" \
	|| fail "the held alias is not over the chr sniper file - the hand's rest space would be lost"
grep -qF 'romdataRegisterAliasFile(s_PdDmr392LodProp, FILE_GSNIPERLOD)' "$ROOT/port/src/dmr392.c" \
	|| fail "there is no alias over the sniper's LOD, so at range the stock mesh shows through"
grep -qF -- 'state->fileid = (u16) chrfileid;' "$ROOT/port/src/dmr392.c" \
	|| fail "the held model state still reads a first-person file - the gun will point the wrong way in a hand"
grep -qF -- '->hi_model = (u16) viewfileid;' "$ROOT/port/src/dmr392.c" \
	|| fail "the first-person row no longer uses the view alias"
grep -qF -- '->lo_model = (u16) lodfileid;' "$ROOT/port/src/dmr392.c" \
	|| fail "the distant row no longer uses the LOD alias"
grep -qF 'state->scale = g_ModelStates[MODEL_CHRSNIPERRIFLE].scale;' "$ROOT/port/src/dmr392.c" \
	|| fail "the body is not drawn at the sniper's own scale"
grep -qF 'state->modeldef = NULL;' "$ROOT/port/src/dmr392.c" \
	|| fail "a new alias slot keeps the modeldef cached against the old file"

# Both places that have to (re)install them: startup, and the mod swap that
# empties every file slot with the aliases in it.
grep -qF 'dmr392ModelsRefresh();' "$ROOT/port/src/main.c" \
	|| fail "startup never registers the DMR-392's aliases"
grep -qF 'dmr392ModelsRefresh();' "$ROOT/port/src/mod.c" \
	|| fail "after a mod swap the DMR-392 draws whatever file its old alias pointed at"
grep -qF 'sysArgCheck("--test-dmr392")' "$ROOT/port/src/main.c" \
	|| fail "there is no --test-dmr392 to ask the engine's gate about"
grep -qF 'modelpackInitBuiltin();' "$ROOT/port/src/main.c" \
	|| fail "the built-in meshes are never mounted at startup"

# ---------------------------------------------------------------------------
# The meshes. The build compiles the pack folder into the executable, so no
# player installs anything; the folder is a build input and the counts are what
# the group and material boundaries were mapped against.
# ---------------------------------------------------------------------------
grep -qF -- '--src ${CMAKE_SOURCE_DIR}/model-packs/dmr392/xbla' "$ROOT/CMakeLists.txt" \
	|| fail "the build no longer compiles the DMR-392's meshes into the executable"

PACK=$BUILD/model-packs/dmr392/xbla
for name in PdDmr392Z PdDmr392Chr PdDmr392Lod; do
	[ -f "$PACK/$name.obj" ] || fail "$name.obj is missing from $PACK"
	[ -f "$PACK/$name.mtl" ] || fail "$name.mtl is missing - the mesh would load untextured"
	grep -q "^mtllib $name.mtl\$" "$PACK/$name.obj" \
		|| fail "$name.obj does not name its own material file"
done
[ -f "$PACK/textures/15d9.png" ] || fail "the pack is missing textures/15d9.png, the view and LOD body's picture"
[ -f "$PACK/textures/0fe3.png" ] || fail "the pack is missing textures/0fe3.png, the held mesh's picture"

faces() { grep -c '^f ' "$1"; }
# The view and LOD carry one group less than the dump: the sniper's spare
# magazine (part2) is a part the weapon's row keeps hidden, and a pack mesh has
# no per-part toggle to hide it with, so make-pack.py drops it. The counts are
# the dump's 1761 and 1632 less that group's 30 faces.
[ "$(faces "$PACK/PdDmr392Z.obj")" -eq 1731 ] \
	|| fail "the view mesh has $(faces "$PACK/PdDmr392Z.obj") faces, not 1731: the part groups are mapped by face index"
[ "$(faces "$PACK/PdDmr392Chr.obj")" -eq 1632 ] \
	|| fail "the held mesh has $(faces "$PACK/PdDmr392Chr.obj") faces, not the dump's 1632"
[ "$(faces "$PACK/PdDmr392Lod.obj")" -eq 1731 ] \
	|| fail "the LOD mesh has $(faces "$PACK/PdDmr392Lod.obj") faces, not 1731"
[ "$(grep -c '^g part' "$PACK/PdDmr392Z.obj")" -ge 2 ] \
	|| fail "the view mesh lost one of its part0 / part1 groups"
# The floating magazine must not come back: the group is the spare the reload
# animation shows, and the pack cannot switch it off the rest of the time.
grep -q '^g part2$' "$PACK/PdDmr392Z.obj" \
	&& fail "the view mesh carries part2 again: the spare magazine would float beside the gun"
grep -q '^g part2$' "$PACK/PdDmr392Lod.obj" \
	&& fail "the LOD mesh carries part2 again: the spare magazine would float at range"
# The working export and the .blend keep it, so the part is not lost.
grep -q '^g part2$' "$ROOT/models-custom/dmr392/DMR-392-view.obj" \
	|| fail "the working view export no longer has part2: the .blend's spare magazine was dropped upstream"

echo "dmr392: $COUNT runtime checks, the one-press gate, the scope, the tables, both setup widths, the three aliases and the built-in meshes as expected"

# ---------------------------------------------------------------------------
# The muzzle flash. The DMR wears the sniper's model, whose parts list carries
# none of the flash toggles and sprite positions the stock flash path reads, so
# the flash has to be drawn in code - in the hand's render path, gated on the
# same hand->flashon the model flash would use. The pins below keep the call,
# the gate, the muzzle constants and the code-drawn starburst from quietly
# going away.
# ---------------------------------------------------------------------------
grep -qF 'dmr392FlashRender(hand, &renderdata);' "$ROOT/src/game/bondgun.c" \
	|| fail "the DMR-392's muzzle flash is never drawn: the code-drawn starburst was removed from the hand render"
grep -qF 'hand->gset.weaponnum != WEAPON_DMR392' "$ROOT/port/src/dmr392flash.c" \
	|| fail "the DMR-392's flash is not gated to its own weapon: it would draw for every gun in the hand"
grep -qF '!hand->flashon' "$ROOT/port/src/dmr392flash.c" \
	|| fail "the DMR-392's flash is not gated on hand->flashon: it would draw every frame, not just the shot"
grep -qF 'DMR_FLASH_MUZZLE_Z' "$ROOT/port/src/dmr392flash.c" \
	|| fail "the DMR-392's flash no longer centres the burst on the muzzle tip"
grep -qF 'gSPTri4' "$ROOT/port/src/dmr392flash.c" \
	|| fail "the DMR-392's flash is no longer drawn as a code-drawn starburst"
